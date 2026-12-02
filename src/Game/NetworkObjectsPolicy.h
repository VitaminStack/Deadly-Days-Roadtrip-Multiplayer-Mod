#pragma once

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

// Reine Auswertung des NetGUID-Caches (FNetGUIDCache::ObjectLookup, ein TSparseArray, Layout in docs/OFFSETS.md), getestet in
// tests/GameTests/NetworkObjectsPolicyTests.cpp. Den Speicher liest NetworkObjects.cpp blockweise.
namespace Game::NetworkObjectsPolicy
{
// Höchstzahl der Slots: 2^24, die Einträge allein wären dann 1 GiB. Die Grenze schützt nicht vor Abstürzen (jedes Lesen ist
// abgesichert, der Cache über seinen Rückverweis auf den NetDriver geprüft), sie weist nur Zählerstände ab, die kein Cache sein
// können. Der Slot-Höchststand wächst mit jedem replizierten Objekt und fällt nie: 117 504 nach 62 Minuten zu zweit (Live-Test
// 01.12.2026, zuletzt rund 1900 je Minute), 65 536 nach etwa 20 Minuten im Lasttest vom 02.12.2026 (rund 5000 je Minute). Die erste
// Grenze von 65 536 legte darum alle Abgleiche über NetGUIDs still; 2^20 wären unter Last nach dreieinhalb Stunden erreicht.
inline constexpr int32_t MaxSlots = 1 << 24;
// Slots je Lesevorgang (256 KB).
inline constexpr int32_t ChunkSlots = 4096;

// Ein Element von ObjectLookup: FNetworkGUID, dann der schwache Objektzeiger (Platz und Serial im Objekt-Array).
struct Slot
{
    uint64_t Guid;
    int32_t Index, Serial;
    uint8_t Rest[0x30];
};
static_assert(sizeof(Slot) == 0x40);

enum class TableProblem : uint8_t
{
    None,
    NoDriver,          // keine Netzsitzung, kein Fehler
    NoCache,
    ForeignCache,      // Rückverweis des Caches zeigt nicht auf den NetDriver der Welt
    HeaderUnreadable,
    NegativeCount,
    CountOverCapacity,
    TooLarge,
    NoData,
    BitsUnreadable,
    SlotsUnreadable,
};

// Prüft den Kopf (Daten, Num, Max): Num innerhalb von Max und der Grenze, Daten vorhanden, sobald es Slots gibt.
constexpr TableProblem CheckHeader(int32_t Num, int32_t Max, bool HasData, int32_t Limit = MaxSlots)
{
    if (Num < 0)
        return TableProblem::NegativeCount;
    if (Max < Num)
        return TableProblem::CountOverCapacity;
    if (Num > Limit)
        return TableProblem::TooLarge;
    if (Num && !HasData)
        return TableProblem::NoData;
    return TableProblem::None;
}

constexpr const char* Describe(TableProblem Problem)
{
    switch (Problem)
    {
    case TableProblem::None: return "lesbar";
    case TableProblem::NoDriver: return "kein NetDriver";
    case TableProblem::NoCache: return "NetDriver ohne GUID-Cache";
    case TableProblem::ForeignCache: return "GUID-Cache gehört nicht zum NetDriver der Welt";
    case TableProblem::HeaderUnreadable: return "Kopf der Tabelle nicht lesbar";
    case TableProblem::NegativeCount: return "negative Zahl der Plätze";
    case TableProblem::CountOverCapacity: return "mehr Plätze als Kapazität";
    case TableProblem::TooLarge: return "mehr Plätze als die Obergrenze";
    case TableProblem::NoData: return "Plätze ohne Daten";
    case TableProblem::BitsUnreadable: return "Belegungsbits nicht lesbar";
    case TableProblem::SlotsUnreadable: return "Plätze nicht lesbar";
    }
    return "unbekannt";
}

// Ohne NetDriver (Einzelspieler, Menü) gibt es nichts zu melden.
constexpr bool Reportable(TableProblem Problem)
{
    return Problem != TableProblem::None && Problem != TableProblem::NoDriver;
}

// Meldung nur bei Änderung: ein Grund einmal, die Erholung nur nach einem gemeldeten Grund.
enum class Report : uint8_t { Nothing, Problem, Recovered };
constexpr Report ReportFor(TableProblem Last, TableProblem Now)
{
    if (Now == Last)
        return Report::Nothing;
    if (Reportable(Now))
        return Report::Problem;
    return Now == TableProblem::None && Reportable(Last) ? Report::Recovered : Report::Nothing;
}

constexpr bool ValidHeader(int32_t Num, int32_t Max, bool HasData)
{
    return CheckHeader(Num, Max, HasData) == TableProblem::None;
}

// Belegter Slot mit brauchbarem Eintrag: Platz im Objekt-Array, Serial, GUID ungleich 0 und hoechstens 54 Bit.
constexpr bool UsableSlot(const Slot& Value, int32_t ObjectCount)
{
    return Value.Index > 0 && Value.Index < ObjectCount && Value.Serial && Value.Guid && Value.Guid <= 0x3FFFFFFFFFFFFFull;
}

// Ein belegter Platz: NetGUID und Weak-Pointer (Index und Serial im Objekt-Array). Leer = frei oder ohne brauchbares Objekt.
struct SlotKey
{
    uint64_t Guid = 0;
    int32_t Index = 0;
    int32_t Serial = 0;
    constexpr bool operator==(const SlotKey&) const = default;
    constexpr explicit operator bool() const { return Guid != 0; }
};

// Stand eines Slots für das Abbild. Leer bei freiem Slot, ohne Objekt (Platz oder Serial 0) oder ungültiger GUID. Ob das Objekt
// noch lebt, prüft erst die Abfrage.
constexpr SlotKey KeyOf(const Slot& Value, bool Allocated)
{
    return Allocated && UsableSlot(Value, INT32_MAX) ? SlotKey{Value.Guid, Value.Index, Value.Serial} : SlotKey{};
}

constexpr bool SlotAllocated(const uint8_t* Bits, int32_t Slot)
{
    return (Bits[Slot >> 3] & (1u << (Slot & 7))) != 0;
}

constexpr uint64_t ObjectKey(int32_t Index, int32_t Serial)
{
    return (uint64_t(uint32_t(Serial)) << 32) | uint32_t(Index);
}

// Abbild der Tabelle mit Suche in beide Richtungen. Ein Durchlauf meldet jeden Platz mit Set; nur geänderte Plätze kosten mehr als
// einen Vergleich. Changed sammelt die geänderten Plätze für Teilmengen (Watch), bis Take sie abholt.
class Index
{
public:
    void Clear()
    {
        Keys.clear();
        ByGuid.clear();
        ByObject.clear();
        Dirty.clear();
        Used = 0;
        ++Generation;
    }

    // Zahl der Plätze auf Num bringen; abgeschnittene Plätze verlieren ihre Einträge.
    void Resize(int32_t Num)
    {
        const size_t Size = Num > 0 ? size_t(Num) : 0;
        for (size_t Slot = Keys.size(); Slot > Size; --Slot)
            Set(int32_t(Slot - 1), {});
        Keys.resize(Size);
    }

    // Trägt den Stand eines Platzes ein. Wahr, wenn er sich geändert hat.
    bool Set(int32_t Slot, SlotKey Key)
    {
        if (Slot < 0 || size_t(Slot) >= Keys.size() || Keys[size_t(Slot)] == Key)
            return false;
        SlotKey& Held = Keys[size_t(Slot)];
        if (Held)
        {
            // Nur austragen, was noch auf diesen Platz zeigt: Eine GUID kann zwischen zwei Durchläufen den Platz gewechselt haben.
            if (const auto Found = ByGuid.find(Held.Guid); Found != ByGuid.end() && Found->second == Slot)
                ByGuid.erase(Found);
            if (const auto Found = ByObject.find(ObjectKey(Held.Index, Held.Serial)); Found != ByObject.end() && Found->second == Slot)
                ByObject.erase(Found);
            --Used;
        }
        Held = Key;
        if (Key)
        {
            ByGuid[Key.Guid] = Slot;
            ByObject[ObjectKey(Key.Index, Key.Serial)] = Slot;
            ++Used;
        }
        Dirty.push_back(Slot);
        return true;
    }

    SlotKey At(int32_t Slot) const { return Slot >= 0 && size_t(Slot) < Keys.size() ? Keys[size_t(Slot)] : SlotKey{}; }
    int32_t SlotOfGuid(uint64_t Guid) const
    {
        const auto Found = ByGuid.find(Guid);
        return Found == ByGuid.end() ? -1 : Found->second;
    }
    int32_t SlotOfObject(int32_t ObjectIndex, int32_t Serial) const
    {
        const auto Found = ByObject.find(ObjectKey(ObjectIndex, Serial));
        return Found == ByObject.end() ? -1 : Found->second;
    }
    int32_t Slots() const { return int32_t(Keys.size()); }
    int32_t Entries() const { return Used; }

    // Steigt mit jedem Clear: Wer Plätze über Take verfolgt, fängt dann neu an.
    uint64_t Epoch() const { return Generation; }
    // Seit dem letzten Take geänderte Plätze, mehrfach genannte möglich.
    std::vector<int32_t> Take()
    {
        std::vector<int32_t> Result;
        Result.swap(Dirty);
        return Result;
    }

private:
    std::vector<SlotKey> Keys;
    std::unordered_map<uint64_t, int32_t> ByGuid, ByObject;
    std::vector<int32_t> Dirty;
    int32_t Used = 0;
    uint64_t Generation = 1;
};

// Fehltreffer: Wann die Tabelle neu durchlaufen wird. Treffer brauchen keinen Durchlauf, sie prüfen nur ihren Platz.
// Hat sich der Kopf der Tabelle geändert (neue oder freie Plätze), höchstens einmal je Takt; sonst spätestens nach MaxAgeMs,
// weil ein Platz auch ohne Änderung am Kopf neu belegt worden sein kann.
constexpr uint64_t MinRescanMs = 16;
constexpr uint64_t MaxAgeMs = 250;
constexpr bool RescanOnMiss(bool Scanned, bool HeaderChanged, uint64_t SinceMs)
{
    return !Scanned || SinceMs >= MaxAgeMs || (HeaderChanged && SinceMs >= MinRescanMs);
}

// Zahl der freien Plätze aus dem Kopf (TSparseArray::NumFreeIndices) gegen die gezählten Belegungsbits. Stimmt sie nicht, taugt der
// Kopf nicht als Zeichen für Änderungen und jeder Fehltreffer gilt als geändert.
constexpr bool FreeCountMatches(int32_t Num, int32_t NumFree, int32_t AllocatedBits)
{
    return NumFree >= 0 && NumFree <= Num && Num - NumFree == AllocatedBits;
}

// Merker für die GUID eines Objekts, das je Welt einmal gesucht wird (GameState). Gilt nur für denselben Cache und dasselbe Objekt;
// 0 wird nie gemerkt, bis zur ersten GUID sucht jeder Aufruf neu.
struct GuidMemo
{
    uint64_t Cache = 0, Object = 0, Guid = 0;

    constexpr uint64_t Get(uint64_t CurrentCache, uint64_t CurrentObject) const
    {
        return Guid && CurrentCache && Cache == CurrentCache && Object == CurrentObject ? Guid : 0;
    }
    constexpr void Put(uint64_t CurrentCache, uint64_t CurrentObject, uint64_t Value)
    {
        if (Value && CurrentCache && CurrentObject)
            *this = {CurrentCache, CurrentObject, Value};
    }
};
}
