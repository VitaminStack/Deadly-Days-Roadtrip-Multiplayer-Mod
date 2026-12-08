#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

#include "Game/WorldAdapter.h"

// Reine Logik der Patches, ohne Spielzugriff, damit tests/GameTests sie prüfen kann. Herkunft der Regeln: Spike-Dateien
// unter research/spikes/a-connect, Belege in docs/archive/GAME_ANALYSIS.md.
namespace Game::Patches
{
// Client-Proxies haben keine ItemData; auch lokale Authority-Kopien dürfen keine Items vergeben.
constexpr bool ItemLootMayGrant(uint8_t ActorRole, NetRole WorldRole)
{
    return ActorRole == 3 && WorldRole != NetRole::Client;
}

// opt-itemsack-flug, benzin-ausstoss-client: Den Ausstoß-Bogen eines Itemsacks oder Benzinkanisters bewegt nur der Host, der Actor
// repliziert nativ ohne Bewegung. Der Host schaltet darum je eigenem Actor beim Spawn die native Bewegungsreplikation ein; der Client
// zeigt dann Flug und Landeort des Hosts.
constexpr bool LootFlightReplicates(NetRole WorldRole, uint8_t ActorRole, bool ReplicatesMovement)
{
    return WorldRole == NetRole::Host && ActorRole == 3 && !ReplicatesMovement;
}

// opt-schrott-anzeige: Schrott aus einem Haufen bucht nur, wer das Konto führt. Beim Client kommt der Stand vom Host (0x309).
constexpr bool ScrapLootMayCredit(NetRole WorldRole)
{
    return WorldRole != NetRole::Client;
}

// opt-item-sound: Die Basis ALootBase::Loot_Implementation (Klang, Delegates) läuft je Objekt nur dort einmal gebremst, wo das
// Aufsammeln das Objekt nicht selbst wegnimmt: beim Client. Host und Einzelspieler geben es an den Pool zurück.
constexpr bool LootSoundOncePerObject(NetRole WorldRole)
{
    return WorldRole == NetRole::Client;
}

// opt-levelup-sound, opt-item-sound: Beim Client ruft der Blueprint Loot jeden Takt erneut auf, solange das Objekt (Schrott, Benzin,
// Itemsack, Power-up) an der Figur hängt; nur der Host gibt es an den Pool zurück. Es fliegt dabei zur Figur, sein Ort taugt nicht
// als Merkmal. Der Client spielt Klang und Delegates je Objekt einmal: Wiederholungen innerhalb von QuietMs nach dem letzten Aufruf
// bleiben stumm und verlängern die Ruhe. Ein später aus dem Pool wiederverwendetes Objekt klingt wieder. Zuletzt berührte bleiben vorne.
class LootedPiles
{
public:
    static constexpr size_t Capacity = 64;
    static constexpr uint64_t QuietMs = 2000;

    // true beim ersten Aufsammeln dieses Haufens oder nach mindestens QuietMs Ruhe, sonst false.
    bool FirstLoot(uintptr_t Actor, uint64_t NowMs)
    {
        for (size_t i = 0; i < Count; ++i)
        {
            if (Entries[i].Actor != Actor)
                continue;
            const bool Quiet = NowMs - Entries[i].LastMs >= QuietMs;
            MoveToFront(i, {Actor, NowMs});
            return Quiet;
        }
        if (Count < Capacity)
            ++Count;
        MoveToFront(Count - 1, {Actor, NowMs});
        return true;
    }

    void Clear() { Count = 0; }
    size_t Size() const { return Count; }

private:
    struct Entry
    {
        uintptr_t Actor;
        uint64_t LastMs;
    };

    void MoveToFront(size_t Index, Entry Value)
    {
        for (size_t i = Index; i > 0; --i)
            Entries[i] = Entries[i - 1];
        Entries[0] = Value;
    }

    Entry Entries[Capacity]{};
    size_t Count = 0;
};

// opt-loot-aufnahme-client: Uhr, die nur läuft, solange die Weltzeit läuft. Bei offenem Airdrop-Panel oder Rundenende steht die
// Welt, der Host kann dann kein Loot wegnehmen; die Frist von FinishedLoot darf in der Zeit nicht ablaufen. Ein einzelner Schritt
// zählt höchstens MaxStepMs, damit ein Hänger oder Ladebild nicht als Spielzeit gilt.
class WorldRunClock
{
public:
    static constexpr uint64_t MaxStepMs = 250;

    uint64_t Advance(uint64_t NowMs, bool WorldPaused)
    {
        if (Started && !WorldPaused && NowMs > LastMs)
            RunMs += NowMs - LastMs < MaxStepMs ? NowMs - LastMs : MaxStepMs;
        LastMs = NowMs;
        Started = true;
        return RunMs;
    }
    uint64_t Now() const { return RunMs; }

private:
    uint64_t RunMs = 0, LastMs = 0;
    bool Started = false;
};

// opt-loot-aufnahme-client: Die Kopie eines Loot-Objekts bleibt beim Client nach dem Aufsammeln an der Figur hängen, bis der Host
// sein Objekt wegnimmt. Der Ort repliziert nach dem Spawn nicht, der Host hat sein Objekt also oft woanders und nimmt es später
// oder gar nicht; solange zappelt die Kopie an der Figur und der Attraktor ruft Loot jeden Takt. Der Client beendet das Aufsammeln
// darum selbst, rein in der Darstellung: Nach dem ersten Loot wird die Kopie im nächsten Takt versteckt und aus dem Anziehen
// genommen (Hide). Nimmt der Host sein Objekt weg, verschwindet die Kopie wie bisher. Bleibt das länger als RestoreMs aus, hat der
// Host das Objekt noch: Die Kopie wird einmal wieder gezeigt (Show) und danach nicht erneut versteckt, damit sie nicht pulsiert.
// Die Zeiten kommen von WorldRunClock, zählen also nur laufende Weltzeit.
// Gebucht wird weiter nur beim Host. Handle ist beim Spiel ein Objects::Ref, im Test eine Zahl.
template <class Handle> class FinishedLoot
{
public:
    static constexpr size_t Capacity = 128;
    static constexpr uint64_t RestoreMs = 6000;

    struct Counters
    {
        unsigned Finished = 0;  // lokal beendet (versteckt)
        unsigned Removed = 0;   // danach vom Host weggenommen
        unsigned Restored = 0;  // nach RestoreMs wieder gezeigt, der Host hatte das Objekt noch
        unsigned Refused = 0;   // kein Platz, Objekt bleibt wie vor dem Fix sichtbar
        uint64_t WaitSumMs = 0; // Zeit vom Verstecken bis zum Wegnehmen
        uint64_t WaitMaxMs = 0;
    };

    // Beim ersten Loot eines Objekts. Same(Handle) sagt, ob ein schon gemerkter Eintrag mit diesem Schlüssel noch dasselbe Objekt
    // ist (die Adresse kann nach dem Abbau neu vergeben sein). false: schon gemerkt oder kein Platz.
    template <class SameFn> bool Add(uintptr_t Key, const Handle& Loot, const Handle& Looter, uint64_t NowMs, SameFn&& Same)
    {
        for (size_t i = 0; i < Count; ++i)
            if (Entries[i].Key == Key)
            {
                if (Same(Entries[i].Loot))
                    return false;
                Entries[i] = {Key, Loot, Looter, NowMs, State::Pending};
                return true;
            }
        if (Count == Capacity && !DropOneRestored())
        {
            ++Stats.Refused;
            return false;
        }
        Entries[Count++] = {Key, Loot, Looter, NowMs, State::Pending};
        return true;
    }

    // Jeden Takt. Live(Loot): Objekt gibt es noch. Hide(Loot, Looter) versteckt und beendet das Anziehen, Show(Loot) zeigt wieder.
    template <class LiveFn, class HideFn, class ShowFn> void Tick(uint64_t NowMs, LiveFn&& Live, HideFn&& Hide, ShowFn&& Show)
    {
        for (size_t i = 0; i < Count;)
        {
            Entry& Item = Entries[i];
            if (!Live(Item.Loot))
            {
                if (Item.Phase == State::Hidden)
                {
                    const uint64_t Wait = NowMs - Item.SinceMs;
                    ++Stats.Removed;
                    Stats.WaitSumMs += Wait;
                    if (Wait > Stats.WaitMaxMs)
                        Stats.WaitMaxMs = Wait;
                }
                Entries[i] = Entries[--Count];
                continue;
            }
            if (Item.Phase == State::Pending)
            {
                Hide(Item.Loot, Item.Looter);
                Item.Phase = State::Hidden;
                Item.SinceMs = NowMs;
                ++Stats.Finished;
            }
            else if (Item.Phase == State::Hidden && NowMs - Item.SinceMs >= RestoreMs)
            {
                Show(Item.Loot);
                Item.Phase = State::Restored;
                ++Stats.Restored;
            }
            ++i;
        }
    }

    // Weltwechsel: Die Objekte der alten Welt sind weg, nichts mehr an ihnen aufrufen.
    void Clear() { Count = 0; }
    size_t Size() const { return Count; }
    const Counters& Stat() const { return Stats; }
    // Summe der Zähler, um Änderungen für das Log zu erkennen.
    unsigned Events() const { return Stats.Finished + Stats.Removed + Stats.Restored + Stats.Refused; }

private:
    enum class State : uint8_t
    {
        Pending,
        Hidden,
        Restored
    };
    struct Entry
    {
        uintptr_t Key;
        Handle Loot;
        Handle Looter;
        uint64_t SinceMs;
        State Phase;
    };

    // Wieder gezeigte Einträge sind sichtbar und brauchen den Platz nur, um nicht erneut versteckt zu werden.
    bool DropOneRestored()
    {
        for (size_t i = 0; i < Count; ++i)
            if (Entries[i].Phase == State::Restored)
            {
                Entries[i] = Entries[--Count];
                return true;
            }
        return false;
    }

    Entry Entries[Capacity]{};
    size_t Count = 0;
    Counters Stats;
};

// Nutzervorgabe 06.11.2026: Ein Itemsack zählt wie ein Airdrop für alle. Der Host gibt jedem anderen Spieler eine Kopie
// jedes neuen Items, aber nur, wenn genau ein Inventar beim Aufsammeln etwas bekommen hat.
constexpr bool ShareItemLoot(NetRole WorldRole, size_t Inventories, size_t GainedInventories)
{
    return WorldRole == NetRole::Host && Inventories > 1 && GainedInventories == 1;
}

// ADDMissionGameMode::SpawnedPlayers, ein TSet<APlayerController*>. Layout aus Build 26187885, der Speicher gehört dem Spiel.
struct ControllerSetEntry
{
    uintptr_t Controller;
    int32_t HashNext;
    int32_t HashIndex;
};

struct ControllerSet
{
    ControllerSetEntry* Data;
    int32_t Num;
    int32_t Max;
    uint32_t InlineBits[4];
    uint32_t* SecondaryBits;
    int32_t NumBits;
    int32_t MaxBits;
    int32_t FirstFree;
    int32_t NumFree;
    int32_t InlineHash[2];
    int32_t* SecondaryHash;
    int32_t HashSize;

    bool Allocated(int32_t Index) const
    {
        const auto* Bits = SecondaryBits ? SecondaryBits : InlineBits;
        return Index >= 0 && Index < Num && (Bits[Index / 32] & (1u << (Index % 32)));
    }

    // Prüft alle belegten Plätze und alle Hash-Ketten, bevor etwas geändert wird. Ein vom GC genullter Schlüssel belegt
    // seinen Platz weiter und behält seinen alten Bucket.
    bool Valid() const
    {
        if (Num < 0 || Num > 4096 || Max < Num || NumBits != Num || MaxBits < NumBits || NumFree < 0 || NumFree > Num ||
            (Num && !Data) || (!SecondaryBits && NumBits > 128) || HashSize < 0 || HashSize > 8192 ||
            (HashSize && (HashSize & (HashSize - 1))) || (!SecondaryHash && HashSize > 2))
            return false;
        int32_t Live = 0;
        for (int32_t i = 0; i < Num; ++i)
            Live += Allocated(i);
        if (Live != Num - NumFree || (Live && !HashSize))
            return false;
        const auto* Hash = SecondaryHash ? SecondaryHash : InlineHash;
        int32_t Linked = 0;
        for (int32_t Bucket = 0; Bucket < HashSize; ++Bucket)
        {
            int32_t Steps = 0;
            for (int32_t i = Hash[Bucket]; i != -1; i = Data[i].HashNext)
            {
                if (!Allocated(i) || ++Steps > Live || Data[i].HashIndex != Bucket)
                    return false;
                ++Linked;
            }
        }
        return Linked == Live;
    }

    bool Contains(uintptr_t Controller) const
    {
        for (int32_t i = 0; i < Num; ++i)
            if (Allocated(i) && Data[i].Controller == Controller)
                return true;
        return false;
    }

    // Hängt den Eintrag über den gespeicherten Bucket aus, nicht über den Hash des Zeigers: Der GC kann den Schlüssel
    // genullt haben. Belegungsbits und Freiliste pflegt das native TSparseArray::RemoveAt.
    using RemoveSparseFn = void (*)(ControllerSet*, int32_t, int32_t);
    bool Remove(int32_t Index, RemoveSparseFn RemoveSparse)
    {
        if (!Valid() || !Allocated(Index))
            return false;
        auto* Hash = SecondaryHash ? SecondaryHash : InlineHash;
        auto* Link = &Hash[Data[Index].HashIndex];
        while (*Link != Index)
            Link = &Data[*Link].HashNext;
        *Link = Data[Index].HashNext;
        RemoveSparse(this, Index, 1);
        return true;
    }
};
static_assert(offsetof(ControllerSet, SecondaryBits) == 0x20);
static_assert(offsetof(ControllerSet, NumFree) == 0x34);
static_assert(offsetof(ControllerSet, SecondaryHash) == 0x40);
static_assert(offsetof(ControllerSet, HashSize) == 0x48);
static_assert(sizeof(ControllerSet) == 0x50);
static_assert(sizeof(ControllerSetEntry) == 0x10);

// Ein abgeleiteter Wert über alle Figuren gilt erst, wenn jede beteiligte Figur ihr AttributeSet hat. Null-Figuren
// ignoriert schon das Original.
template <class CharacterAt, class HasAttributes>
bool AttributesComplete(int32_t Count, int32_t Capacity, CharacterAt At, HasAttributes Ready)
{
    if (Count < 0 || Capacity < Count || Count > 4096)
        return false;
    for (int32_t i = 0; i < Count; ++i)
    {
        const uintptr_t Character = At(i);
        if (Character && !Ready(Character))
            return false;
    }
    return true;
}

// Wert, solange noch eine Figur fehlt: der letzte vollständige, sonst 0 wie bei leerer Liste. -1 ist der
// Startwert des Handlers.
inline float PendingAttributeValue(float LastComplete)
{
    return std::isfinite(LastComplete) && LastComplete >= 0.0f ? LastComplete : 0.0f;
}

// Ein Netzwerk-Client darf Ziele und Gegner einer Blockade nicht selbst planen, allein spielt man sie wie bisher.
constexpr bool BlockadeMayStart(bool HasWorld, bool HasDriver, bool HasServerConnection)
{
    return HasWorld && (!HasDriver || !HasServerConnection);
}

// Die Busabfahrt entscheidet nur der Host. Dem Client fehlt der GameMode, seine Prüfung „alle Spieler am Bus“ schlug
// mit nur einer Figur an und beendete die Runde allein beim Client (bus-ende).
constexpr bool BusTakeOffMayDecide(bool IsNetClient)
{
    return !IsNetClient;
}

// Die native Prüfung läuft trotzdem auch beim Client: Ist die Bedingung erfüllt (Tank voll), setzt sie die Freigabe des Busses
// und meldet sie an OnClearedExtractionCondition, daran fordern die Figuren den Buspfeil an (client-buspfeil). Ihre Antwort gilt
// beim Client nie, abfahren lässt nur der Host.
constexpr bool BusTakeOffAnswer(bool IsNetClient, bool NativeAnswer)
{
    return BusTakeOffMayDecide(IsNetClient) && NativeAnswer;
}

// UFuelMeter::BeginPlay setzt CurrentFuel auf 0. Beim Beitritt kommt der Tank des Hosts beim Client schon vorher über die
// Replikation an und ginge bis zur nächsten Änderung verloren, mit ihm Freigabe und Buspfeil (client-buspfeil). Der Client
// behält den empfangenen Wert; allein und beim Host bleibt der native Start. Nur der Gruppentank am GameState: Die Tanks am
// PlayerState sind ungenutzt, ihre Vorlage hat CurrentFuel 3000, das wäre kein empfangener Wert.
inline bool FuelMeterKeepsReceivedFuel(bool IsNetClient, bool IsGroupTank, float Received)
{
    return IsNetClient && IsGroupTank && std::isfinite(Received) && Received > 0.0f;
}

// Nach dem behaltenen Tank: erneut melden, sobald Anzeigen gebunden sind und eine Sekunde lang keine weitere dazukam (die HUD bindet
// Leiste und zwei Tankanzeigen nacheinander, erst wenn der GameState da ist). Nach 30 s ohne Anzeige aufgeben.
enum class FuelAnnounceStep { Wait, Announce, GiveUp };
constexpr FuelAnnounceStep NextFuelAnnounceStep(int32_t Listeners, uint64_t SinceStartMs, uint64_t SinceChangeMs)
{
    if (Listeners > 0 && SinceChangeMs >= 1000)
        return FuelAnnounceStep::Announce;
    return SinceStartMs > 30000 ? FuelAnnounceStep::GiveUp : FuelAnnounceStep::Wait;
}

// Den Sensenmann erzeugt nur der Host. Der AReaperSpawner des Clients hat denselben Zeitgeber und legte ohne Autoritätsprüfung
// einen zweiten, nur lokalen Sensenmann an (karte-nach-labyrinth-absturz). Der des Hosts kommt über die Replikation.
constexpr bool ReaperMaySpawn(bool IsNetClient)
{
    return !IsNetClient;
}

// coop-nacht-fehlt: Der Nacht-Takt der NightModeComponent erhöht die Gefahr und verkürzt in der Kickout-Phase seinen Abstand. Die
// Gefahr bucht nur der Host; beim Client läuft die Nacht für Darstellung und Ereignisse, ihr Takt bleibt aus.
constexpr bool NightThreatMayTick(bool IsNetClient)
{
    return !IsNetClient;
}

// client-ladeende: UCurrencyDisplay::NativeConstruct holt seine Währung (GameState oder PlayerState) und bindet sich nur dann an
// sie: Betrag, Änderungsmeldung und InRunDisplayWidget. Beim Client entstehen HUD und Inventar oft vor dem GameState, die Anzeige
// blieb dann für die ganze Welt leer (Reroll zeigte 140000 statt 4). Der Client hält den ganzen nativen Aufbau zurück, bis die
// Währung da ist, höchstens CurrencyDisplayWaitMs; danach läuft er wie bisher. Allein und beim Host unverändert.
inline constexpr uint64_t CurrencyDisplayWaitMs = 10000;
constexpr bool CurrencyDisplayWaits(bool IsNetClient, bool HasCurrency)
{
    return IsNetClient && !HasCurrency;
}
enum class CurrencyDisplayStep { Wait, Release, Drop };
// Für eine zurückgehaltene Anzeige: verwerfen, wenn sie zu einer anderen Welt gehört oder nicht mehr lebt, freigeben mit Währung
// oder nach Ablauf der Wartezeit.
constexpr CurrencyDisplayStep NextCurrencyDisplayStep(bool SameWorld, bool Live, bool HasCurrency, uint64_t WaitedMs)
{
    if (!SameWorld || !Live)
        return CurrencyDisplayStep::Drop;
    return HasCurrency || WaitedMs >= CurrencyDisplayWaitMs ? CurrencyDisplayStep::Release : CurrencyDisplayStep::Wait;
}

// client-ladeende: Der Client durchläuft den Ladeablauf des Spiels nicht, OnLoadingFinished seines LoadingSubSystem kommt nie.
// Nachgeholt werden nur Empfänger mit lokaler Darstellung, deren fehlende Wirkung belegt ist: Die Levelmusik startet ihre Musik
// (sonst bleibt die der MetaBase), ihr FMOD-Parameterbaustein gibt seine Parameter frei. Beide melden sich danach selbst ab.
// Alles andere bleibt aus: Gegner, Sensenmann, Airdrop, GameMode, Bus und Schwierigkeit bucht der Host, das Haustier repliziert
// vom Host, die Nacht stellt NightAdapter nach dem Stand des Hosts. Klasse ist die, die die Funktion deklariert.
struct LoadingEndReceiver
{
    std::string_view Class;
    std::string_view Function;
};
inline constexpr LoadingEndReceiver ClientLoadingEndReceivers[] = {
    {"LevelMusic", "OnLoadingFinished"},
    {"FMODAudioParameterComponent", "OnLoadingFinished"},
};
constexpr bool ClientRunsLoadingEnd(std::string_view Class, std::string_view Function)
{
    for (const LoadingEndReceiver& Receiver : ClientLoadingEndReceivers)
        if (Receiver.Class == Class && Receiver.Function == Function)
            return true;
    return false;
}
// Wie beim Host rund 2 s nach der Ankunft (Ende des Ladens plus 0,5 s Zeitgeber), gezählt ab dem GameState: Erst mit ihm sind
// die Actors der Welt da und gebunden. Einmal je Welt.
inline constexpr uint64_t ClientLoadingEndDelayMs = 2000;
constexpr bool ClientLoadingEndDue(bool IsNetClient, bool HasGameState, uint64_t SinceGameStateMs, bool DoneForWorld)
{
    return IsNetClient && HasGameState && !DoneForWorld && SinceGameStateMs >= ClientLoadingEndDelayMs;
}

// opt-busbalken: Der Client zeigt die Abfahrt, wenn der Tank voll ist und alle Figuren im Busbereich stehen, wie die Bedingungen
// des Hosts. Ohne Figuren oder Tank gibt es keine Abfahrt. busbalken-absturz-tank-voll: Eine Anzahl über BusBarMaxInRange ist
// kein Bus mehr, sondern fremder Speicher (gemessen 35457 und 41473 bei zwei Spielern); dann gilt die Abfahrt nicht.
inline constexpr int32_t BusBarMaxInRange = 64;
constexpr bool BusBarActive(bool FuelFull, int32_t PlayersInRange, int32_t Players)
{
    return FuelFull && Players > 0 && PlayersInRange >= Players && PlayersInRange <= BusBarMaxInRange;
}

// Neue verstrichene Zeit des Balkens: läuft bis zur Dauer, ohne Abfahrt zurück auf 0.
constexpr double BusBarElapsed(bool Active, double Elapsed, double Required, double Delta)
{
    if (!Active || !(Required > 0))
        return 0.0;
    const double Next = Elapsed + (Delta > 0 ? Delta : 0.0);
    return Next < Required ? Next : Required;
}

// opt-lootbalken: Replizierter Fortschritt einer Lootstelle ist brauchbar (schließt auch NaN aus).
constexpr bool LootBarValidProgress(double Progress)
{
    return Progress >= 0.0 && Progress <= 1.5;
}

// Das Widget nur bei einer sichtbaren Änderung neu setzen.
constexpr bool LootBarNeedsUpdate(double Shown, double Target)
{
    return Target - Shown > 0.001 || Shown - Target > 0.001;
}

// Eine Lootstelle ist fertig verfolgt, wenn sie nicht mehr durchsucht wird, der Wert angezeigt ist und eine Sekunde stillsteht.
constexpr bool LootBarDone(bool Looting, double Target, double Shown, double StalledSeconds)
{
    return !Looting && !LootBarNeedsUpdate(Shown, Target) && StalledSeconds >= 1.0;
}

// opt-dash-aufprall: Den Bruchton einer Power-up-Kiste spielt nur der Client selbst nach. Der Host hört ihn nativ, beim Client
// fehlt die zerstörbare Kiste im Graphen (lokale Kopie unterdrückt), also auch ihr Ton.
constexpr bool CrateBreakSoundLocal(NetRole WorldRole)
{
    return WorldRole == NetRole::Client;
}

// ShowEffect ist ein zuverlässiger Multicast und kommt je Bruch einmal. Dieselbe Kiste binnen 2 s gilt trotzdem als Wiederholung.
constexpr bool CrateBreakSoundRepeated(bool SameCrate, uint64_t MillisecondsSinceLast)
{
    return SameCrate && MillisecondsSinceLast < 2000;
}

// opt-koerperteile: Derselbe Gegner meldet seinen Tod innerhalb einer Sekunde nur einmal. Gepoolte Gegner sterben später erneut.
constexpr bool BodyPartsRepeated(double SecondsSinceLast)
{
    return SecondsSinceLast >= 0.0 && SecondsSinceLast < 1.0;
}

// Höchstens so viele Zerfälle je Frame beim Client, Wellen bringen viele Tode in einem Paket.
inline constexpr int32_t BodyPartsPerFrame = 8;
constexpr bool BodyPartsMayShow(int32_t ShownThisFrame)
{
    return ShownThisFrame >= 0 && ShownThisFrame < BodyPartsPerFrame;
}

// opt-waffen-sound: Der Client startet je ankommendem TriggerWeaponShotFX einen Schusssound. Mehrere Aufrufe derselben Waffe im
// selben Frame (unter 10 ms) gelten als ein Schuss, der Host startet je Schuss auch nur einen Sound. Die schnellste Waffe schießt
// langsamer.
inline constexpr uint64_t WeaponShotRepeatMs = 10;
constexpr bool WeaponShotRepeated(uint64_t MsSinceLastShot)
{
    return MsSinceLastShot < WeaponShotRepeatMs;
}

// opt-blickrichtung-client: Gierwinkel in Grad (-180 bis 180) aus der Weltdrehung (FQuat, X Y Z W) des Hände-Actors. NaN, wenn
// das Quaternion unbrauchbar ist (nicht endlich oder nicht normiert), dann bleibt der alte Wert stehen.
inline float FacingYawFromQuat(double X, double Y, double Z, double W)
{
    const double Norm = X * X + Y * Y + Z * Z + W * W;
    if (!std::isfinite(Norm) || Norm < 0.81 || Norm > 1.21)
        return std::numeric_limits<float>::quiet_NaN();
    constexpr double Degrees = 57.29577951308232;
    return static_cast<float>(std::atan2(2.0 * (W * Z + X * Y), 1.0 - 2.0 * (Y * Y + Z * Z)) * Degrees);
}

// Den Winkel nur bei einer sichtbaren Änderung schreiben; ein unbrauchbarer Zielwert wird nie geschrieben.
inline bool FacingNeedsWrite(float Current, float Target)
{
    if (!std::isfinite(Target))
        return false;
    return !std::isfinite(Current) || std::fabs(Current - Target) > 0.01f;
}

// opt-laufanimation-client: Beim Host misst der Animations-Tempogeber einer Client-Figur das Tempo selbst aus ihrem Ort, weil ihr
// CMC-Tempo dort wegen der übernommenen Client-Position fast 0 bleibt. Nur Host, nur fremd gesteuerte Figuren, nur wenn noch aus.
constexpr bool WalkAnimationNeedsManualTracking(bool IsHost, bool RemoteControlled, bool ManualActive)
{
    return IsHost && RemoteControlled && !ManualActive;
}

// FinishMission beendet die Runde. Beim Client nur der Aufruf beim Laden, das Rundenende selbst kommt vom Host.
constexpr bool MissionFinishAllowed(bool IsNetClient, bool IsLoading)
{
    return !IsNetClient || IsLoading;
}

// rundenende-client: Der Client beendet seine Runde lokal, wenn der Host sie in derselben Mission beendet hat (gleiche
// Karten-Id, nie 0), und nur einmal je Rundenende. Ohne passende Karte bleibt er wie bisher in der Mission und folgt der Reise.
constexpr bool ClientMayFollowRoundEnd(uint64_t HostMapId, uint64_t ClientMapId, bool AlreadyFollowed)
{
    return HostMapId != 0 && HostMapId == ClientMapId && !AlreadyFollowed;
}

// client-sieg-ohne-kennung: Am Boss-Tag meldet der Host den Sieg teils erst, nachdem der Client dasselbe Rundenende (gleiche Id) schon
// als Tagesende nachgezogen hat. Dann schaltet der Client nachträglich auf das Run-Ende um: nur für das nachgezogene Ende, solange er
// noch in dessen Welt ist, und nur einmal je Ende.
constexpr bool ClientMayApplyLateRunWin(bool HostWon, uint64_t HostEndId, bool FollowedHere, uint64_t AppliedEndId)
{
    return HostWon && HostEndId != 0 && FollowedHere && AppliedEndId != HostEndId;
}

// client-sieg-ohne-kennung, Client nach einem Rundenende: Die offene Rundenübersicht suchen, solange keine gemerkt ist, höchstens
// MaxScans-mal je Rundenende (je eine Suche durch die Objektliste).
constexpr bool ShouldScanRoundStats(bool PanelKnown, int Scans, int MaxScans)
{
    return !PanelKnown && Scans < MaxScans;
}

// run-ende: Werte von ERoundChangeReason, Argument von DDMissionGameInstance.TriggerEndRound und LastRoundChangeReason.
inline constexpr uint8_t RoundChangeWin = 2, RoundChangeLose = 3;

// run-ende: Eine Niederlage entscheidet der Host. Beim Client läuft sie nie selbst, sie würde seinen Meta-Stand ändern. Der Client
// zeigt das Ende nur an, siehe FollowRunLoss. Die anderen Gründe laufen unverändert, das Tagesende sperrt schon MissionFinishAllowed.
constexpr bool RunLossAllowed(bool IsNetClient, uint8_t Reason)
{
    return !IsNetClient || Reason != RoundChangeLose;
}

// client-runstand-abbruch: Der Run-Stand (URunPersistencyManager, Run-Container im Speicher und im Run-Slot) gehört dem, der den Run
// hostet. Ein Netz-Client führt darum weder OnRoundChanged aus (NewDay schriebe den Run des Hosts als EndOfDay in den eigenen Stand,
// Win und Lose leerten einen eigenen offenen Run) noch ResavePersistable (schriebe einzelne Komponenten des Host-Runs in einen eigenen
// offenen Run). So bleibt der Stand des Clients, wie er vor dem Beitritt war, auch wenn er den Run über das Pausemenü, durch einen
// Absturz oder durch das Ende des Hosts verlässt. Host und Solo laufen nativ.
constexpr bool RunSaveChangeAllowed(bool IsNetClient)
{
    return !IsNetClient;
}

// run-ende, Client: Den Bildschirm der Niederlage nur für eine Weile nach dem Ende versuchen, er kommt sonst nie.
constexpr bool ShouldRetryLossPanel(int Attempts, int MaxAttempts)
{
    return Attempts < MaxAttempts;
}

// Der Client startet keine eigene Reise in eine Mission oder die Basis, etwa über seine Routenkarte. Das Ziel wählt der Host,
// der Client folgt über servertravel. Ins Hauptmenü darf er weiter.
constexpr bool ClientMayStartTravel(bool IsNetClient, std::string_view Target)
{
    return !IsNetClient || Target.find("MainMenu") != std::string_view::npos;
}

// bestaetigen-rundenende: Bestätigen im Lager am Rundenende. Ids sind Game::Map::RoundEnd::Id, 0 heißt keins.
// Host: Sein Bestätigen wartet nur, wenn ein Client mit der Mod verbunden ist, dieses Rundenende selbst geöffnet hat und
// noch nicht bereit ist. Hat der Client die Runde nicht nachgezogen (andere Karte, kein GameState), wartet niemand.
constexpr bool HostHoldsRoundEndConfirm(uint64_t End, uint64_t Done, bool RemoteConnected, uint64_t ClientIn, uint64_t ClientReady)
{
    return End != 0 && End != Done && RemoteConnected && ClientIn == End && ClientReady != End;
}

// wiedereintritt-airdrop-pause: AWeapon::TriggerWeaponShotFX liest MuzzlePosition ohne Prüfung, sobald ein Mündungsfeuer-Effekt
// läuft oder Hülsen gesetzt sind. Ein Client ohne GameState (Wiedereintritt in der Pause) bekommt den Multicast für Waffen-Actors,
// deren BeginPlay noch nicht lief; MuzzlePosition ist dann leer (Absturz beim Lesen von 0x210). Nur Effekte, nichts Gebuchtes.
constexpr bool WeaponShotFxMayRun(bool FieldKnown, uintptr_t MuzzlePosition)
{
    return !FieldKnown || MuzzlePosition != 0;
}

// beitritt-absturz-0x150: UPaperZDTo3DAnimationComponent sucht seine Anim-Instanz (Cache +0x170) über PaperZDAnimationComponent
// (+0x168) ohne Prüfung. Das Feld setzt erst BeginPlay der Komponente; ruft ein Blueprint vorher SetDefaultPlayRate, liest das
// Spiel 0x150. Ohne Komponente bleibt der Cache leer, wie wenn die Anim-Instanz fehlt; beide Aufrufer prüfen das. Nur Darstellung.
constexpr bool PaperZdAnimInstanceLookupMayRun(bool FieldKnown, uintptr_t AnimationComponent)
{
    return !FieldKnown || AnimationComponent != 0;
}

// Client: Sein Bestätigen wartet nur, wenn der Host gerade dasselbe Rundenende meldet. Ohne frischen Stand des Hosts läuft
// es nativ wie bisher.
constexpr bool ClientHoldsRoundEndConfirm(uint64_t End, uint64_t Done, uint64_t HostStatusId)
{
    return End != 0 && End != Done && HostStatusId == End;
}

// opt-station-zug: Client, ein Inventar-RPC am eigenen Inventar (Ablegen, Feldbelegung, Pivot, Lagerflags, Entfernen). Als nativer
// Server-RPC kommt so ein Zug beim Host ohne Pivot und Drehung an (im Lager gemessen, opt-rucksack-ueberlappung). Darum beginnt der
// erste Zug eine lokale Bearbeitung: im Lager am Rundenende bis zum Bestätigen, sonst in einer Mission als Stations-Bearbeitung,
// die nur mit offenem Inventar-Panel zustande kommt. Läuft schon eine Bearbeitung, wartet ein Edit auf Antwort oder ist eine
// Airdrop-Auswahl offen, entscheidet deren eigener Weg. Außerhalb einer Mission (MetaBase, Menü) bleibt alles nativ.
enum class ClientMove : uint8_t
{
    Native,       // nichts beginnen
    BeginLager,   // Bearbeitung im Lager dieses Rundenendes
    BeginStation, // Stations-Bearbeitung, falls ein Inventar-Panel offen ist
};

constexpr ClientMove ClientMoveBegins(bool Editing, bool Pending, bool OfferShown, uint64_t End, uint64_t Done, bool HeldConfirm, bool InMission)
{
    if (Editing || Pending || OfferShown)
        return ClientMove::Native;
    if (End != 0)
        return End != Done && !HeldConfirm ? ClientMove::BeginLager : ClientMove::Native;
    return InMission ? ClientMove::BeginStation : ClientMove::Native;
}

// opt-kopierladen: Client, UCopyShopPanel::FinalizeCopyItem. Nativ legt es die Kopie lokal an, schickt AddToInventory mit dieser Instanz
// als Server-RPC (beim Host ein Nullzeiger, verworfen) und zieht den Preis lokal ab. Für das eigene Inventar läuft es darum nur in einer
// lokalen Bearbeitung, deren Edit die Kopie meldet (Record). Kommt keine Bearbeitung zustande (ein Edit wartet auf Antwort, der Stand des
// letzten Edits ist noch nicht repliziert) oder ist das Original kein Item des Ausgangsbilds, kopiert der Client nicht (Refuse), statt eine
// Kopie anzulegen, die es nur bei ihm gäbe. Beim Host und für ein fremdes Inventar bleibt es nativ.
enum class ClientCopy : uint8_t
{
    Native, // nativ ausführen
    Record, // lokal ausführen, Kopie im Edit melden
    Refuse, // nicht kopieren, Panel wie beim nativen Fehlschlag zurücksetzen
};

constexpr ClientCopy ClientCopyStep(bool Client, bool OwnInventory, bool Editing, bool OriginalInBase)
{
    if (!Client || !OwnInventory)
        return ClientCopy::Native;
    return Editing && OriginalInBase ? ClientCopy::Record : ClientCopy::Refuse;
}

// lager-edit-stabil: Client hat im Lager bestätigt und wartet auf den Host (Bestätigen gehalten, Knopf gelb). Wertet er danach auf,
// verkauft oder repariert er (Explicit, nur echte Spielerzüge, kein Ziehen), nimmt das sein Bereit zurück und beginnt eine neue
// Bearbeitung. Vorher lief eine solche Aufwertung nativ am Host vorbei (Live-Test 14.11.2026, Mod-Version 13): Der Host verlor die
// Eingaben, die Ausgabe gab es nur beim Client, der nächste Edit wurde abgelehnt. Ist das Bestätigen schon nativ gelaufen oder wartet
// ein Edit auf Antwort, bleibt es dabei.
constexpr bool ClientReopensLager(uint64_t End, uint64_t Done, bool HeldConfirm, bool Pending, bool Explicit)
{
    return End != 0 && End != Done && HeldConfirm && !Pending && Explicit;
}

// Client: zurückgehaltenes Bestätigen auslösen, wenn beide bereit sind oder der Stand des Hosts fehlt oder nicht mehr zu
// diesem Rundenende passt; so bleibt das Lager nie hängen.
constexpr bool ClientMayReleaseRoundEnd(uint64_t End, uint64_t HostStatusId, bool HostReady, bool ClientReadyEcho)
{
    return HostStatusId != End || (HostReady && ClientReadyEcho);
}

// lager-bestaetigen-absturz: Ein gemerktes Objekt (zurückgehaltenes Panel, gelber Knopf) lebt nur, wenn sein Platz im
// Objekt-Array noch auf genau diese Adresse zeigt, die Serial gleich blieb und weder interne noch Objekt-Flags es als
// Müll, unerreichbar oder im Abbau melden. Flags am alten Speicher allein reichen nicht: Nach der Reise des Hosts lag dort
// noch der Kopf des freigegebenen Panels. Serial 0 beim Merken heißt, das Spiel hatte noch keine vergeben.
inline constexpr uint32_t GarbageOrUnreachableInternalFlags = 0x00200000u | 0x10000000u;
inline constexpr uint32_t DeadObjectFlags = 0x30u | 0x8000u | 0x10000u; // wie Alive, dazu BeginDestroyed, FinishDestroyed
constexpr bool HeldObjectLive(uintptr_t Held, uintptr_t InSlot, uint32_t SerialThen, uint32_t SerialNow, uint32_t InternalFlags,
                              uint32_t ObjectFlags)
{
    return Held != 0 && InSlot == Held && (SerialThen == 0 || SerialNow == SerialThen) &&
           !(InternalFlags & GarbageOrUnreachableInternalFlags) && !(ObjectFlags & DeadObjectFlags);
}

// Ein zurückgehaltenes Bestätigen nur in der Welt nachholen, in der es gedrückt wurde. Während der Reise ist die Welt 0.
constexpr bool MayReplayHeldConfirm(bool PanelLive, uintptr_t HeldWorld, uintptr_t World)
{
    return PanelLive && HeldWorld != 0 && HeldWorld == World;
}

// Beim Client bleiben ablaufende statische Pfad-GUIDs erhalten, keine dynamischen, NoLoad- oder kaputten Einträge.
constexpr bool RetainNetGuidPath(bool CurrentClientCache, uint64_t Guid, uint32_t PathName, uint8_t Flags)
{
    constexpr uint8_t NoLoadOrBroken = 0x01 | 0x08;
    return CurrentClientCache && Guid > 1 && (Guid & 1) && PathName && !(Flags & NoLoadOrBroken);
}

// Code an der geprüften Ablaufstelle in FNetGUIDCache::CleanReferences: rdi = Wert im Cache (Schlüssel bei rdi-8),
// [rsp+68h] = durchlaufene ObjectLookup. Nur rax wird benutzt, keine Aufrufe, keine Schreibzugriffe. Original läuft
// den normalen Ablauf, Next überspringt das Löschen. Entspricht RetainNetGuidPath.
template <typename WriterT> void EmitNetGuidExpiryGuard(WriterT& Code, uintptr_t Original, uintptr_t Next)
{
    Code.Emit({0x48, 0x83, 0x7F, 0xF8, 0x01, 0x0F, 0x86}); // Schlüssel <= 1
    Code.EmitRel(Original);
    Code.Emit({0xF6, 0x47, 0xF8, 0x01, 0x0F, 0x84}); // dynamische GUID
    Code.EmitRel(Original);
    Code.Emit({0xF6, 0x47, 0x28, 0x09, 0x0F, 0x85}); // NoLoad oder Broken
    Code.EmitRel(Original);
    Code.Emit({0x83, 0x7F, 0x10, 0x00, 0x0F, 0x84}); // kein Pfad
    Code.EmitRel(Original);
    // GWorld ist beim GC während der Reise null, deshalb der NetDriver des Caches selbst, dann der Rückverweis.
    Code.Emit({0x48, 0x8B, 0x44, 0x24, 0x68}); // ObjectLookup = Cache+8
    Code.Emit({0x48, 0x85, 0xC0, 0x0F, 0x84});
    Code.EmitRel(Original);
    Code.Emit({0x48, 0x8B, 0x80, 0x48, 0x01, 0x00, 0x00, 0x48, 0x85, 0xC0, 0x0F, 0x84}); // Cache+150h NetDriver
    Code.EmitRel(Original);
    Code.Emit({0x48, 0x83, 0xB8, 0x00, 0x01, 0x00, 0x00, 0x00, 0x0F, 0x84}); // ServerConnection
    Code.EmitRel(Original);
    Code.Emit({0x48, 0x8B, 0x80, 0xC8, 0x01, 0x00, 0x00, 0x48, 0x85, 0xC0, 0x0F, 0x84}); // GUID-Cache des Treibers
    Code.EmitRel(Original);
    Code.Emit({0x48, 0x83, 0xC0, 0x08, 0x48, 0x3B, 0x44, 0x24, 0x68, 0x0F, 0x85}); // dieselbe ObjectLookup
    Code.EmitRel(Original);
    Code.Emit({0xE9});
    Code.EmitRel(Next);
}

// SneakApproach nutzt ein schon gewähltes Ziel erst wieder, wenn dessen Mesh und PlayerState da sind.
constexpr bool ReuseSneakTarget(bool SameTarget, bool HasMesh, bool HasPlayerState)
{
    return SameTarget && HasMesh && HasPlayerState;
}

// Code an der Vergleichsstelle: Flags des Originalvergleichs und rdi = Komponente sind gültig. Keine Schreibzugriffe.
// Entspricht ReuseSneakTarget: Ready bei Wiederverwendung, sonst Retry (normale Initialisierung).
template <typename WriterT> void EmitSneakTargetGuard(WriterT& Code, uintptr_t Retry, uintptr_t Ready)
{
    Code.Emit({0x0F, 0x85}); // anderes Ziel
    Code.EmitRel(Retry);
    Code.Emit({0x48, 0x83, 0xBF, 0xE8, 0x00, 0x00, 0x00, 0x00, 0x0F, 0x84}); // kein Mesh
    Code.EmitRel(Retry);
    Code.Emit({0x48, 0x83, 0xBF, 0xD8, 0x00, 0x00, 0x00, 0x00, 0x0F, 0x84}); // kein PlayerState
    Code.EmitRel(Retry);
    Code.Emit({0xE9});
    Code.EmitRel(Ready);
}

// Der Host leitet die lokale Reise des Spiels in servertravel um, damit der Client mitkommt. Allein und ins Hauptmenü
// reist das Spiel wie gewohnt, ebenso bei einer URL, die schon einen Listen-Server öffnet.
bool ShouldRedirectTravel(NetRole Role, std::string_view Target);

// Busplatz: Liste der geschonten Actors um die Spielerfiguren ergänzen. Schreibt nach Out (Platz Capacity) und liefert
// die neue Länge; Added zählt die ergänzten Figuren. Doppelte und Null-Figuren kommen nicht dazu.
size_t MergeKeepList(const uintptr_t* Keep, size_t KeepCount, const uintptr_t* Pawns, size_t PawnCount, uintptr_t* Out,
                     size_t Capacity, size_t& Added);
// UWorld::PlayerControllerList beim Host: Platz des ersten lokalen Controllers, wenn ein anderer davor steht, sonst
// Count. Natives GetFirstPlayerController nimmt Platz 0; nach der Reise steht dort sonst der noch nicht getauschte
// Controller eines Clients, der später lädt (host-absturz-start).
size_t LocalControllerBehindFront(const bool* Local, size_t Count);
// UInViewportMovementRestrictor::PreProcessMovementInput liest PlayerArray.Num über MissionGameState (RAX) ohne
// Null-Prüfung. Ohne GameState gilt dasselbe wie bei einem Spieler: keine Bremse (Skip). Sonst das Original
// cmp dword [rax+2C8h],1; jle Skip, danach weiter bei Continue.
template <typename WriterT> void EmitRestrictorGuard(WriterT& Code, uintptr_t Skip, uintptr_t Continue)
{
    Code.Emit({0x48, 0x85, 0xC0}); // test rax,rax
    Code.Emit({0x0F, 0x84});       // je Skip
    Code.EmitRel(Skip);
    Code.Emit({0x83, 0xB8, 0xC8, 0x02, 0x00, 0x00, 0x01}); // cmp dword [rax+2C8h],1
    Code.Emit({0x0F, 0x8E});                               // jle Skip
    Code.EmitRel(Skip);
    Code.Emit({0xE9}); // jmp Continue
    Code.EmitRel(Continue);
}

// UReaperComponent::BeginPlay merkt sich den GameMode (RBX) in +188h und bindet danach OnNewPlayerSpawned und
// OnPlayerDespawned an GameMode+340h/+350h ohne Null-Prüfung. Der Client hat keinen GameMode: das Feld wie im Original
// schreiben, ohne GameMode beide Bindungen auslassen (Skip), sonst weiter bei Continue. EndPlay prüft das Feld selbst.
template <typename WriterT> void EmitReaperGameModeGuard(WriterT& Code, uintptr_t Skip, uintptr_t Continue)
{
    Code.Emit({0x48, 0x89, 0x9F, 0x88, 0x01, 0x00, 0x00}); // mov [rdi+188h],rbx
    Code.Emit({0x48, 0x85, 0xDB});                         // test rbx,rbx
    Code.Emit({0x0F, 0x84});                               // je Skip
    Code.EmitRel(Skip);
    Code.Emit({0xE9}); // jmp Continue
    Code.EmitRel(Continue);
}

// airdrop-dodge-absturz, airdrop-auswahl-absturz: InventoryPanel.SetupInventory und ForceUpdateFromComponent lesen das Inventar
// des Panels (+0x370) ohne Prüfung. Ohne Panel oder Inventar gibt es nichts aufzubauen; der Aufruf entfällt, ein späterer mit
// Inventar baut das Panel auf.
constexpr bool PanelMayRebuild(uintptr_t Panel, uintptr_t Inventory)
{
    return Panel != 0 && Inventory != 0;
}

enum class PanelRewardStep { Discard, Wait, Replay };

constexpr PanelRewardStep HeldPanelRewardStep(bool PanelLive, bool ItemsLive, uintptr_t HeldWorld, uintptr_t World, bool InventoryReady)
{
    if (!MayReplayHeldConfirm(PanelLive, HeldWorld, World) || !ItemsLive)
        return PanelRewardStep::Discard;
    return InventoryReady ? PanelRewardStep::Replay : PanelRewardStep::Wait;
}

// airdrop-rucksack-absturz: InventoryPanel.SnapRepresentationToTile (0x5A9AB50) castet den Slot der Anzeige auf CanvasPanelSlot
// und schreibt ohne Prüfung hinein; hängt die Anzeige in einem Slot einer anderen Klasse (etwa der Reserve, VerticalBox), liest es bei
// 0x80. Die Mod richtet darum nur Anzeigen aus, deren Slot im Rucksack-Container (GetBackpackContainer) hängt.
constexpr bool SnapsIntoContainer(uintptr_t SlotParent, uintptr_t Container)
{
    return Container != 0 && SlotParent == Container;
}

// airdrop-auswahl-je-spieler: SeedModifier für die eigene Airdrop-Auswahl eines Clients. Der native Generator würfelt aus Run-Seed,
// Stufe, Reroll und SeedModifier, gleiche Werte geben dieselben Items. Je Client ein fester, anderer Wert als beim Host; derselbe Peer
// bekommt nach einem Wiedereintritt dieselbe Auswahl.
constexpr int32_t ClientRewardSeed(int32_t HostSeed, uint64_t Peer)
{
    return static_cast<int32_t>(static_cast<uint32_t>(HostSeed) + 1u + static_cast<uint32_t>(Peer % 100003u));
}

// airdrop-auswahl-absturz: Die native Init des Inventar-Panels holt das Inventar einmal aus dem PlayerState des lokalen
// Controllers und markiert das Panel danach als initialisiert, auch wenn es fehlte. Beim Client kann sie laufen, bevor PlayerState
// und Inventar repliziert sind; das Panel bliebe ohne Inventar, bis das Spiel es abbaut. Darum wartet die Init beim Client, bis
// das Inventar auflösbar ist, und läuft dann einmal vollständig.
constexpr bool PanelInitWaits(NetRole Role, bool InventoryResolvable)
{
    return Role == NetRole::Client && !InventoryResolvable;
}

// Panels, deren Aufbau ohne Inventar ausgelassen wurde. Skip meldet den ersten Ausfall je Panel (für das Log), Rebuilt genau
// einmal, wenn dasselbe Panel danach mit Inventar aufgebaut wird. Der Schlüssel ist die Adresse; ein später an derselben
// Adresse neu angelegtes Panel kann eine Meldung erben, das betrifft nur das Log.
class PanelsWithoutInventory
{
public:
    static constexpr size_t Capacity = 16;

    bool Skip(uintptr_t Panel)
    {
        if (!Panel)
            return Total++ == 0;
        ++Total;
        for (size_t i = 0; i < Count; ++i)
            if (Panels[i] == Panel)
                return false;
        if (Count < Capacity)
            Panels[Count++] = Panel;
        else
        {
            for (size_t i = 1; i < Capacity; ++i)
                Panels[i - 1] = Panels[i];
            Panels[Capacity - 1] = Panel;
        }
        return true;
    }

    bool Rebuilt(uintptr_t Panel)
    {
        for (size_t i = 0; i < Count; ++i)
        {
            if (Panels[i] != Panel)
                continue;
            for (size_t k = i + 1; k < Count; ++k)
                Panels[k - 1] = Panels[k];
            --Count;
            return true;
        }
        return false;
    }

    size_t Waiting() const { return Count; }
    uint64_t Skipped() const { return Total; }

private:
    uintptr_t Panels[Capacity]{};
    size_t Count = 0;
    uint64_t Total = 0;
};
}
