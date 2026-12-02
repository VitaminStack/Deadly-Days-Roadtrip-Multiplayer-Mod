#include "Game/NetworkObjects.h"

#include <windows.h>

#include <algorithm>
#include <cstdlib>
#include <map>

#include "Core/Dispatcher.h"
#include "Core/Log.h"
#include "Game/Memory.h"
#include "Game/NetworkObjectsPolicy.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"

namespace Game
{
namespace
{
using namespace NetworkObjectsPolicy;

// Testschalter DDCOOP_TEST_GUID_SLOT_LIMIT=<n>: senkt die Obergrenze, um die Meldung "Lesen abgebrochen" ohne kaputten Cache zu
// prüfen.
int32_t SlotLimit()
{
    static const int32_t Limit = []
    {
        char Text[16]{};
        const DWORD Size = GetEnvironmentVariableA("DDCOOP_TEST_GUID_SLOT_LIMIT", Text, sizeof(Text));
        const long Value = Size > 0 && Size < sizeof(Text) ? std::strtol(Text, nullptr, 10) : 0;
        return Value > 0 && Value < MaxSlots ? static_cast<int32_t>(Value) : MaxSlots;
    }();
    return Limit;
}

// Testschalter DDCOOP_TEST_GUID_TIMING=1: alle 10 s eine Zeile mit Tabellengröße, Abfragen, Durchläufen und deren Dauer.
bool TimingOn()
{
    static const bool On = []
    {
        char Value[4]{};
        return GetEnvironmentVariableA("DDCOOP_TEST_GUID_TIMING", Value, sizeof(Value)) == 1 && Value[0] == '1';
    }();
    return On;
}

// Kopf der Tabelle: TSparseArray in FNetGUIDCache ab +8 (docs/OFFSETS.md).
struct Header
{
    uintptr_t Cache = 0, Data = 0, Bits = 0;
    int32_t Num = 0, Max = 0, FirstFree = 0, NumFree = 0;

    bool SameTable(const Header& Other) const
    {
        return Cache == Other.Cache && Data == Other.Data && Num == Other.Num && Max == Other.Max && FirstFree == Other.FirstFree &&
               NumFree == Other.NumFree;
    }
};

struct Watch
{
    NetworkMatch Match = nullptr;
    uint64_t Epoch = 0;
    std::map<int32_t, SlotKey> Members; // nach Platz, wie ein Durchlauf der Tabelle
};

// Nur auf dem Game Thread benutzt.
struct State
{
    Index Table;
    Header Seen; // Kopf beim letzten Durchlauf
    bool Scanned = false;
    bool FreeTrusted = false;
    ULONGLONG ScanMs = 0;
    TableProblem Reported = TableProblem::None;
    std::vector<uint8_t> Bits;
    std::vector<Slot> Block;
    int32_t Peak = -1; // Slot-Höchststand, für das Log
    std::vector<Watch> Watches;
    // Messzeile
    unsigned Lookups = 0, Misses = 0, Scans = 0;
    double ScanSumMs = 0, ScanMaxMs = 0;
    ULONGLONG NextTiming = 0;
} S;

// Ein Grund einmal, nicht je Takt: Die meisten Aufrufer behandeln "keine NetGUID" still.
void Note(TableProblem Problem, const Header& Head)
{
    const Report Kind = ReportFor(S.Reported, Problem);
    S.Reported = Problem;
    if (Kind == Report::Problem)
        Core::Log::Warn("Netz-GUIDs: Lesen abgebrochen ({}), Slots {} von {}, Grenze {}. Abgleiche über NetGUIDs ruhen (Airdrop-Kisten, "
                        "Schadenszahlen, Warnanzeigen, Nachladesound, Spieler im Desync-Melder)",
                        Describe(Problem), Head.Num, Head.Max, SlotLimit());
    else if (Kind == Report::Recovered)
        Core::Log::Info("Netz-GUIDs: Lesen wieder in Ordnung, Slots {}", Head.Num);
}

// Der Slot-Höchststand wächst mit jedem replizierten Objekt: geloggt je 65 536 Slots und wenn er fällt (neue Verbindung oder Welt).
void NotePeak(int32_t Slots)
{
    if (S.Peak < 0 || Slots < S.Peak)
        Core::Log::Info("Netz-GUIDs: Slots im Cache {} (vorher hoechstens {})", Slots, S.Peak);
    else if (Slots / 65536 > S.Peak / 65536)
        Core::Log::Info("Netz-GUIDs: Slots im Cache {} (Grenze {})", Slots, SlotLimit());
    S.Peak = S.Peak < 0 || Slots < S.Peak ? Slots : std::max(S.Peak, Slots);
}

// Cache des NetDrivers der Welt mit geprüftem Rückverweis.
TableProblem FindCache(uintptr_t& Cache)
{
    const auto World = Memory::ReadPointer(Memory::CachedRva<Offsets::GWorld>());
    const auto Driver = World ? Memory::ReadPointer(*World + Offsets::UWorld::NetDriver) : std::nullopt;
    if (!Driver)
        return TableProblem::NoDriver;
    const auto Found = Memory::ReadPointer(*Driver + 0x1C8);
    if (!Found)
        return TableProblem::NoCache;
    if (Memory::ReadPointer(*Found + 0x150) != Driver)
        return TableProblem::ForeignCache;
    Cache = *Found;
    return TableProblem::None;
}

TableProblem ReadHeader(Header& Head)
{
    uintptr_t Cache = 0;
    if (const TableProblem Problem = FindCache(Cache); Problem != TableProblem::None)
        return Problem;
    struct Raw
    {
        uintptr_t Data;
        int32_t Num, Max;
        uint32_t InlineBits[4];
        uintptr_t Bits;
        int32_t NumBits, MaxBits, FirstFree, NumFree;
    };
    static_assert(sizeof(Raw) == 0x38);
    const auto Value = Memory::Read<Raw>(Cache + 8);
    if (!Value)
        return TableProblem::HeaderUnreadable;
    Head = {Cache, Value->Data, Value->Bits ? Value->Bits : Cache + 0x18, Value->Num, Value->Max, Value->FirstFree, Value->NumFree};
    return CheckHeader(Value->Num, Value->Max, Value->Data != 0, SlotLimit());
}

// Lebendes Objekt zum Weak-Pointer eines Platzes, 0 wenn abgebaut.
uintptr_t ObjectOf(SlotKey Key)
{
    if (!Key || Key.Index >= Objects::Count())
        return 0;
    const auto Chunks = Memory::ReadPointer(Memory::CachedRva<Offsets::GObjects>());
    const auto Chunk = Chunks ? Memory::ReadPointer(*Chunks + 8 * (Key.Index >> 16)) : std::nullopt;
    const uintptr_t Item = Chunk ? *Chunk + (Key.Index & 0xffff) * 0x18 : 0;
    if (!Item || Memory::Read<int32_t>(Item + 0x10) != Key.Serial)
        return 0;
    return Memory::ReadPointer(Item + 8).value_or(0);
}

// Aktueller Stand eines Platzes im Spiel, leer wenn frei oder nicht lesbar.
SlotKey ReadSlot(const Header& Head, int32_t Slot)
{
    if (Slot < 0 || Slot >= Head.Num)
        return {};
    const auto Bit = Memory::Read<uint8_t>(Head.Bits + (Slot >> 3));
    struct Entry { uint64_t Guid; int32_t Index, Serial; };
    const auto Value = Memory::Read<Entry>(Head.Data + static_cast<size_t>(Slot) * sizeof(NetworkObjectsPolicy::Slot));
    if (!Bit || !Value)
        return {};
    return KeyOf({Value->Guid, Value->Index, Value->Serial, {}}, SlotAllocated(&*Bit, Slot & 7));
}

void Consider(Watch& Subset, int32_t Slot)
{
    const SlotKey Key = S.Table.At(Slot);
    const uintptr_t Object = ObjectOf(Key);
    if (Object && Subset.Match(Object))
        Subset.Members[Slot] = Key;
    else
        Subset.Members.erase(Slot);
}

// Geänderte Plätze an die Teilmengen geben. Die Klasse eines Objekts ändert sich nicht, darum reicht eine Frage je Eintrag.
void FeedWatches()
{
    const std::vector<int32_t> Changed = S.Table.Take();
    for (Watch& Subset : S.Watches)
    {
        if (Subset.Epoch != S.Table.Epoch())
        {
            Subset.Epoch = S.Table.Epoch();
            Subset.Members.clear();
            for (int32_t Slot = 0, Count = S.Table.Slots(); Slot < Count; ++Slot)
                if (S.Table.At(Slot))
                    Consider(Subset, Slot);
            continue;
        }
        for (const int32_t Slot : Changed)
            Consider(Subset, Slot);
    }
}

// Neuer Cache (neue Verbindung): Abbild verwerfen.
void Bind(const Header& Head)
{
    if (S.Seen.Cache == Head.Cache)
        return;
    S.Table.Clear();
    S.Seen = {};
    S.Seen.Cache = Head.Cache;
    S.Scanned = false;
}

// Ein Durchlauf: Belegt-Bitfeld in einem Stück und Einträge blockweise lesen und mit dem Abbild vergleichen. Nur geänderte Slots
// ändern die Suche.
TableProblem ScanTable(const Header& Head)
{
    static_assert(ChunkSlots % 8 == 0);
    S.Bits.resize(static_cast<size_t>(Head.Num + 7) / 8);
    if (!S.Bits.empty() && !Memory::ReadBytes(Head.Bits, S.Bits.data(), S.Bits.size()))
        return TableProblem::BitsUnreadable;
    S.Table.Resize(Head.Num);
    S.Block.resize(ChunkSlots);
    int32_t Allocated = 0;
    for (int32_t Base = 0; Base < Head.Num; Base += ChunkSlots)
    {
        const int32_t Count = std::min(ChunkSlots, Head.Num - Base);
        const auto First = S.Bits.begin() + (Base >> 3), Last = S.Bits.begin() + ((Base + Count + 7) >> 3);
        const bool Any = std::any_of(First, Last, [](uint8_t Byte) { return Byte != 0; });
        if (Any && !Memory::ReadBytes(Head.Data + static_cast<size_t>(Base) * sizeof(Slot), S.Block.data(), static_cast<size_t>(Count) * sizeof(Slot)))
            return TableProblem::SlotsUnreadable;
        for (int32_t Offset = 0; Offset < Count; ++Offset)
        {
            const bool Used = SlotAllocated(S.Bits.data(), Base + Offset);
            Allocated += Used;
            S.Table.Set(Base + Offset, Used ? KeyOf(S.Block[static_cast<size_t>(Offset)], true) : SlotKey{});
        }
    }
    S.Seen = Head;
    S.Scanned = true;
    S.ScanMs = GetTickCount64();
    S.FreeTrusted = FreeCountMatches(Head.Num, Head.NumFree, Allocated);
    NotePeak(Head.Num);
    FeedWatches();
    return TableProblem::None;
}

void LogTiming(const Header& Head)
{
    const ULONGLONG Now = GetTickCount64();
    if (!S.NextTiming)
        S.NextTiming = Now + 10000;
    if (Now < S.NextTiming)
        return;
    Core::Log::Info("Netz-GUIDs: Messung, Slots {} von {}, Einträge {}, in 10 s {} Abfragen ({} ohne Treffer), {} Durchläufe, {:.2f} ms im Mittel, "
                    "{:.2f} ms max, Kopf zählt frei {}",
                    Head.Num, Head.Max, S.Table.Entries(), S.Lookups, S.Misses, S.Scans, S.Scans ? S.ScanSumMs / S.Scans : 0.0, S.ScanMaxMs,
                    S.FreeTrusted ? "richtig" : "falsch");
    S.Lookups = S.Misses = S.Scans = 0;
    S.ScanSumMs = S.ScanMaxMs = 0;
    S.NextTiming = Now + 10000;
}

TableProblem Scan(const Header& Head)
{
    if (!TimingOn())
        return ScanTable(Head);
    LARGE_INTEGER Start{}, End{}, Frequency{};
    QueryPerformanceCounter(&Start);
    const TableProblem Problem = ScanTable(Head);
    QueryPerformanceCounter(&End);
    QueryPerformanceFrequency(&Frequency);
    const double Ms = static_cast<double>(End.QuadPart - Start.QuadPart) * 1000.0 / static_cast<double>(Frequency.QuadPart);
    ++S.Scans;
    S.ScanSumMs += Ms;
    S.ScanMaxMs = std::max(S.ScanMaxMs, Ms);
    return Problem;
}

// Treffer prüfen nur ihren Platz im Spiel. Erst ein Fehltreffer liest die Tabelle neu, höchstens einmal je Takt (RescanOnMiss).
template <typename Find> SlotKey Lookup(Find&& FindSlot)
{
    if (!Core::GameThread().IsDrainThread())
        return {};
    Header Head;
    if (const TableProblem Problem = ReadHeader(Head); Problem != TableProblem::None)
    {
        Note(Problem, Head);
        return {};
    }
    Bind(Head);
    if (TimingOn())
    {
        ++S.Lookups;
        LogTiming(Head);
    }
    bool Rescanned = false;
    for (int Attempt = 0; Attempt < 3; ++Attempt)
    {
        if (const int32_t Slot = FindSlot(); Slot >= 0)
        {
            const SlotKey Now = ReadSlot(Head, Slot);
            if (Now == S.Table.At(Slot))
            {
                Note(TableProblem::None, Head);
                return Now;
            }
            S.Table.Set(Slot, Now); // am Ort geändert oder frei geworden
            continue;
        }
        if (Rescanned || !RescanOnMiss(S.Scanned, !S.FreeTrusted || !Head.SameTable(S.Seen), GetTickCount64() - S.ScanMs))
            break;
        Rescanned = true;
        if (const TableProblem Problem = Scan(Head); Problem != TableProblem::None)
        {
            Note(Problem, Head);
            return {};
        }
    }
    S.Misses += TimingOn();
    Note(TableProblem::None, Head);
    return {};
}
}

uint64_t NetworkGuidFor(uintptr_t Object)
{
    const Objects::Ref Held = Object ? Objects::RefTo(Object) : Objects::Ref{};
    if (!Held.Object)
        return 0;
    return Lookup([&Held] { return S.Table.SlotOfObject(Held.Index, static_cast<int32_t>(Held.Serial)); }).Guid;
}

uintptr_t NetworkObjectFor(uint64_t Guid)
{
    return Guid ? ObjectOf(Lookup([Guid] { return S.Table.SlotOfGuid(Guid); })) : 0;
}

uintptr_t NetworkGuidCache()
{
    uintptr_t Cache = 0;
    return Core::GameThread().IsDrainThread() && FindCache(Cache) == TableProblem::None ? Cache : 0;
}

std::optional<std::vector<NetworkObject>> WatchNetworkObjects(NetworkMatch Match)
{
    if (!Match || !Core::GameThread().IsDrainThread())
        return std::nullopt;
    Header Head;
    if (const TableProblem Problem = ReadHeader(Head); Problem != TableProblem::None)
    {
        Note(Problem, Head);
        return std::nullopt;
    }
    Bind(Head);
    auto Subset = std::find_if(S.Watches.begin(), S.Watches.end(), [Match](const Watch& Entry) { return Entry.Match == Match; });
    if (Subset == S.Watches.end())
        Subset = S.Watches.insert(S.Watches.end(), Watch{Match});
    // Vollständigkeit zählt hier, darum je Aufruf ein Durchlauf, außer es gab im selben Takt schon einen.
    if (!S.Scanned || GetTickCount64() - S.ScanMs >= MinRescanMs)
    {
        if (const TableProblem Problem = Scan(Head); Problem != TableProblem::None)
        {
            Note(Problem, Head);
            return std::nullopt;
        }
    }
    else
        FeedWatches();
    Note(TableProblem::None, Head);
    std::vector<NetworkObject> Result;
    for (const auto& [Slot, Key] : Subset->Members)
        if (const uintptr_t Object = ObjectOf(Key))
            Result.push_back({Key.Guid, Object});
    return Result;
}
}
