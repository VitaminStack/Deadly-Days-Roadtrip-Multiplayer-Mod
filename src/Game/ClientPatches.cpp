// Client: Stellen, die Objekte erwarten, die es nur beim Host gibt oder die noch nicht repliziert sind. Dazu lokale
// Kopien replizierter PowerUp-Objekte. Aus Spike Client.cpp und MapObjects.cpp.
#include <windows.h>

#include <atomic>
#include <format>
#include <string>

#include "Core/Hooks.h"
#include "Core/Log.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchPolicy.h"
#include "Game/PatchRuntime.h"
#include "Game/Reflection.h"
#include "Game/RewardAdapter.h"
#include "Game/TestFlow.h"

namespace Game::Patches
{
namespace
{
constexpr uintptr_t ClientRefreshCallSite = 0x5A7B75B;
constexpr uintptr_t ClientRefreshFunction = 0x5A941D0;
constexpr uintptr_t AttributeLookupCallSite = 0x59BED47;
constexpr uintptr_t AttributeLookupFunction = 0x4B68BE0;
constexpr uintptr_t AttributeTickExit = 0x59BF4BA;
constexpr uintptr_t MapGenHostObjectRead = 0x59E78AA;
constexpr uintptr_t MapGenHostObjectExit = 0x59E7957;
constexpr uintptr_t ComponentControllerRead = 0x583C03C;
constexpr uintptr_t ComponentControllerExit = 0x583C1B0;
constexpr uintptr_t ThreatFreezeBranch = 0x5943B53;
constexpr uintptr_t ExpAggregate = 0x58B61A0;
constexpr uintptr_t GetPlayerCharacters = 0x5B11480;
constexpr uintptr_t FreeArray = 0x12F85E0;
constexpr uintptr_t BlockadeLoadingFinished = 0x58BD200;
constexpr uintptr_t NetGuidExpiry = 0x2CF37FE;
constexpr uintptr_t NetGuidNext = 0x2CF3E08;
constexpr uintptr_t SneakSameTarget = 0x58A7736;
constexpr uintptr_t SneakRetry = 0x58A773C;
constexpr uintptr_t SneakReady = 0x58A77DD;
constexpr uintptr_t BeginDeferredActorSpawnFromClass = 0x2A67AC0;
constexpr uintptr_t CanBusTakeOff = 0x59CAD40;
constexpr uintptr_t FinishMission = 0x58EC080;
constexpr uintptr_t FuelMeterBeginPlay = 0x58DCD30;        // UFuelMeter::BeginPlay (VTable +0x3E8)
constexpr uintptr_t FuelMeterOnRepCurrentFuel = 0x58FC320; // UFuelMeter::OnRep_CurrentFuel, nativ
constexpr uintptr_t FuelMeterCurrent = 0xF8;               // UFuelMeter.CurrentFuel, docs/OFFSETS.md
constexpr uintptr_t FuelMeterChangeEvent = 0xC0;           // UFuelMeter.CurrentFuelChangeEvent
constexpr uintptr_t FuelMeterFullAnnounced = 0xF0;         // UFuelMeter: FuelFullEvent schon gemeldet (bool, ohne Reflexion)
constexpr uintptr_t TriggerEndRound = 0x5909FE0;
constexpr uintptr_t RunSaveRoundChanged = 0x5938CF0; // URunPersistencyManager::OnRoundChanged
constexpr uintptr_t RunSaveResave = 0x5940CB0;       // URunPersistencyManager::ResavePersistable
// UReaperComponent::BeginPlay: GameMode in +188h, danach Bindungen an GameMode+340h/+350h ohne Null-Prüfung.
constexpr uintptr_t ReaperGameModeStore = 0x5872149;
constexpr uintptr_t ReaperBindContinue = 0x5872150;
constexpr uintptr_t ReaperBindSkip = 0x587219B;
constexpr uintptr_t ReaperSpawn = 0x58C9E20; // AReaperSpawner: Sensenmann erzeugen (Ablauf des Zeitgebers)
// UDDBossAttackComponent::BeginPlay: meldet den Debug-Befehl DD.ToggleBossAttackWeightLogging an, wenn +318h leer ist (jne).
constexpr uintptr_t BossAttackCommandBranch = 0x5870C03;
constexpr uintptr_t NightThreatTick = 0x5932890; // UNightModeComponent: Gefahr der Nacht erhöhen (Zeitgeber, Abstand NightThreatIncreaseInterval)
constexpr uint32_t RfBeginDestroyed = 0x8000, RfFinishDestroyed = 0x10000; // EObjectFlags

constexpr uintptr_t CharacterAttributeSet = 0x7D8;
constexpr uintptr_t ExpHandlerResult = 0x314;

// Nur zur Kontrolle im Log, damit ein Lauf zeigt, welche Schutzstellen griffen.
void NoteOnce(std::atomic<int>& Counter, const char* Text)
{
    if (Counter.fetch_add(1) < 3)
        Core::Log::Info("{}", Text);
}

using BlockadeLoadingFinishedFn = void(__fastcall*)(uintptr_t);
BlockadeLoadingFinishedFn OriginalBlockadeLoadingFinished = nullptr;
std::atomic<int> BlockadeSkipped = 0;

// OnLoadingFinished plant nur den verzögerten Start der Blockade, der Ziele anlegt und über einen Host-GameMode Gegner
// spawnt. Das darf nur der Host, Anzeige und Komponenten bleiben beim Client unberührt.
void __fastcall BlockadeLoadingFinishedHook(uintptr_t Component)
{
    const NetRole Role = CurrentRole();
    if (!BlockadeMayStart(CurrentWorld() != 0, Role != NetRole::Standalone, Role == NetRole::Client))
    {
        NoteOnce(BlockadeSkipped, "Blockade: Ablauf des Hosts beim Client unterdrückt");
        return;
    }
    OriginalBlockadeLoadingFinished(Component);
}

using CanBusTakeOffFn = bool(__fastcall*)(uintptr_t, uint8_t*);
CanBusTakeOffFn OriginalCanBusTakeOff = nullptr;
std::atomic<int> BusTakeOffSkipped = 0;

// ExtractionPointBase.CanBusTakeOff, nativ aus CheckTakeOffCondition und aus dem Bus-Blueprint. Beim Client immer nein,
// Grund None, damit keine falsche Meldung erscheint. Abfahrt und Rundenende erreichen ihn über den Host.
// Das Original läuft beim Client trotzdem: Bei vollem Tank setzt es die Freigabe (+0x371) und meldet sie an
// OnClearedExtractionCondition, daran hängt der Buspfeil (client-buspfeil). Danach liest es nur; Antwort und Grund verwirft der Hook.
bool __fastcall CanBusTakeOffHook(uintptr_t ExtractionPoint, uint8_t* OutReason)
{
    const bool IsNetClient = CurrentRole() == NetRole::Client;
    if (BusTakeOffMayDecide(IsNetClient))
        return OriginalCanBusTakeOff(ExtractionPoint, OutReason);
    uint8_t LocalReason = 0;
    const bool NativeAnswer = OriginalCanBusTakeOff(ExtractionPoint, &LocalReason);
    NoteOnce(BusTakeOffSkipped, "Bus: Abfahrtsprüfung beim Client nur für die Freigabe (Buspfeil), der Host entscheidet");
    if (OutReason)
        *OutReason = 0;
    return BusTakeOffAnswer(IsNetClient, NativeAnswer);
}

using FuelMeterFn = void(__fastcall*)(uintptr_t);
FuelMeterFn OriginalFuelMeterBeginPlay = nullptr;

// Nachmeldung an die Tankanzeige nach einem Wiederbeitritt, nur Game Thread.
struct FuelAnnouncement
{
    uintptr_t Meter = 0, World = 0;
    ULONGLONG Since = 0, LastChange = 0;
};
FuelAnnouncement PendingFuelAnnouncement;

int32_t FuelListeners(uintptr_t Meter)
{
    return Memory::Read<int32_t>(Meter + FuelMeterChangeEvent + 8).value_or(0); // TMulticastInlineDelegate: Num nach dem Zeiger
}

// UFuelMeter::BeginPlay: Basis, dann CurrentFuel (+0xF8) = 0. Beim Beitritt in eine laufende Zone hat der Client den Tank des Hosts
// dann schon repliziert (OnRep_CurrentFuel kam 3 ms vorher); der Client behält ihn (client-buspfeil). Die Anzeigen der HUD binden
// sich erst danach (die HUD wartet auf den GameState), darum meldet TickFuelAnnouncement den Tank noch einmal, sobald sie hängen.
// Allein und beim Host unverändert.
void __fastcall FuelMeterBeginPlayHook(uintptr_t Meter)
{
    const float Received = Memory::Read<float>(Meter + FuelMeterCurrent).value_or(0.0f);
    OriginalFuelMeterBeginPlay(Meter);
    const uintptr_t Owner = Memory::ReadPointer(Meter + Offsets::UObject::Outer).value_or(0);
    if (!FuelMeterKeepsReceivedFuel(CurrentRole() == NetRole::Client, Owner && IsA(Owner, "DDMissionGameState"), Received) ||
        !Memory::WriteBytes(Meter + FuelMeterCurrent, &Received, sizeof(Received)))
        return;
    const ULONGLONG Now = GetTickCount64();
    PendingFuelAnnouncement = {Meter, CurrentWorld(), Now, Now};
    Core::Log::Info("Tank: Client behält den empfangenen Tank des Hosts ({:.0f}) über den Start der Anzeige", Received);
}

using ReaperSpawnFn = void(__fastcall*)(uintptr_t);
ReaperSpawnFn OriginalReaperSpawn = nullptr;
std::atomic<int> ReaperSpawnSkipped = 0;

// AReaperSpawner, Ablauf des Zeitgebers: erzeugt den Sensenmann und stellt bei Misserfolg einen neuen Versuch. Beim Client
// nichts davon, sonst stünde dort ein zweiter Sensenmann, den der Host nicht kennt.
void __fastcall ReaperSpawnHook(uintptr_t Spawner)
{
    if (!ReaperMaySpawn(CurrentRole() == NetRole::Client))
    {
        NoteOnce(ReaperSpawnSkipped, "Sensenmann: Spawn beim Client unterdrückt, der Host entscheidet");
        return;
    }
    OriginalReaperSpawn(Spawner);
}

using NightThreatTickFn = void(__fastcall*)(uintptr_t);
NightThreatTickFn OriginalNightThreatTick = nullptr;
uintptr_t NightThreatWorld = 0; // nur Game Thread

// Nacht-Takt der NightModeComponent: erhöht die Gefahr an ThreatLevel und stellt sich neu. Der Beginn der Nacht ruft ihn sofort einmal,
// danach der Zeitgeber. Beim Client nichts davon, die Gefahr bucht der Host und meldet die Stufe (0xC00); der Zeitgeber läuft weiter,
// sein Takt tut dort nichts. Der erste Takt je Welt steht im Log: Er markiert den Beginn der Nacht beim Client.
void __fastcall NightThreatTickHook(uintptr_t NightMode)
{
    if (!NightThreatMayTick(CurrentRole() == NetRole::Client))
    {
        if (const uintptr_t World = CurrentWorld(); World != NightThreatWorld)
        {
            NightThreatWorld = World;
            Core::Log::Info("Nacht Client: Nacht begonnen, Gefahr-Takt beim Client unterdrückt, die Gefahr bucht der Host");
        }
        return;
    }
    OriginalNightThreatTick(NightMode);
}

using FinishMissionFn = void(__fastcall*)(uintptr_t, bool);
FinishMissionFn OriginalFinishMission = nullptr;
std::atomic<int> FinishMissionSkipped = 0;

bool FollowingHost = false; // nur Game Thread

// run-ende: TriggerEndRound schreibt den Grund des Rundenwechsels nach LastRoundChangeReason. 0 ohne GameInstance oder Feld.
uint8_t LastRoundChangeReason(uintptr_t GameInstance)
{
    constexpr Reflection::FieldSpec Reason{"/Script/DDSurvivors", "DDMissionGameInstance", "LastRoundChangeReason", "EnumProperty", 1};
    const auto Field = Reflection::Property(Reason);
    return GameInstance && Field ? Memory::Read<uint8_t>(GameInstance + Field->Offset).value_or(0) : 0;
}

// run-ende: FinishMission ruft TriggerEndRound mit dem Tagesende; am letzten Tag wird daraus dort Sieg, sonst bleibt das Tagesende.
bool LastRoundWasWin()
{
    const uintptr_t World = CurrentWorld();
    const uintptr_t GameInstance = World ? Memory::ReadPointer(World + Offsets::UWorld::OwningGameInstance).value_or(0) : 0;
    return LastRoundChangeReason(GameInstance) == RoundChangeWin;
}

// DDMissionGameState.FinishMission(IsLoading). Zweite Sperre für jeden anderen lokalen Weg zum Rundenende beim Client. Der
// Host meldet sein Rundenende dem Client, der es dann mit FollowHostRoundEnd lokal nachzieht (rundenende-client).
void __fastcall FinishMissionHook(uintptr_t GameState, bool IsLoading)
{
    const NetRole Role = CurrentRole();
    if (!MissionFinishAllowed(Role == NetRole::Client, IsLoading || FollowingHost))
    {
        NoteOnce(FinishMissionSkipped, "Rundenende: FinishMission beim Client unterdrückt, der Host entscheidet");
        return;
    }
    if (Role == NetRole::Host && !IsLoading)
        NoteHostRoundEnd();
    OriginalFinishMission(GameState, IsLoading);
    if (Role == NetRole::Host && !IsLoading && LastRoundWasWin())
        NoteHostRunWon();
}

using TriggerEndRoundFn = void(__fastcall*)(uintptr_t, uint8_t);
TriggerEndRoundFn OriginalTriggerEndRound = nullptr;
std::atomic<int> RunLossSkipped = 0;

// run-ende: DDMissionGameInstance.TriggerEndRound. Stirbt der letzte Spieler, ruft das Spiel es mit Niederlage auf. Der Host meldet
// das dem Client. Beim Client läuft die Niederlage nie selbst: Im Test änderte sie seinen Meta-Stand und öffnete keinen Bildschirm.
// client-sieg-ohne-kennung: Den Sieg liest der Host nach jedem Aufruf aus dem gespeicherten Grund, nicht aus dem Argument. Am letzten Tag
// macht TriggerEndRound aus dem Tagesende von FinishMission selbst einen Sieg, oder es startet einen Boss-Folgerun und bleibt beim
// Tagesende; dann kommt der Sieg erst später über SkipActiveSpecialRunAndTriggerWin, nachdem das Rundenende schon gesendet ist.
void __fastcall TriggerEndRoundHook(uintptr_t GameInstance, uint8_t Reason)
{
    const NetRole Role = CurrentRole();
    if (!RunLossAllowed(Role == NetRole::Client, Reason))
    {
        NoteOnce(RunLossSkipped, "Run-Ende: Niederlage beim Client unterdrückt, der Host entscheidet");
        return;
    }
    if (Role == NetRole::Host && Reason == RoundChangeLose)
        NoteHostRoundEnd(true);
    OriginalTriggerEndRound(GameInstance, Reason);
    if (Role != NetRole::Host)
        return;
    const uint8_t Stored = LastRoundChangeReason(GameInstance);
    Core::Log::Info("Run-Ende: Host Rundenwechsel mit Grund {}, gesetzt {}", Reason, Stored);
    if (Stored == RoundChangeWin)
        NoteHostRunWon();
}

// client-runstand-abbruch: Der Run-Stand gehört dem, der den Run hostet (RunSaveChangeAllowed). Zwei Stellen schreiben ihn:
// OnRoundChanged (NewDay: Container neu, EndOfDay, alle Persistables, speichern; Win und Lose: leeren und speichern) und
// ResavePersistable (eine Komponente in einen offenen Run schreiben und speichern, etwa GameStats am Tagesende). Beim Netz-Client
// laufen beide nicht: Sonst stünde der Run des Hosts in seinem Stand, oder ein eigener offener Run würde überschrieben oder geleert.
using RunSaveRoundChangedFn = void(__fastcall*)(uintptr_t, uint8_t);
using RunSaveResaveFn = void(__fastcall*)(uintptr_t, uintptr_t);
RunSaveRoundChangedFn OriginalRunSaveRoundChanged = nullptr;
RunSaveResaveFn OriginalRunSaveResave = nullptr;
std::atomic<int> RunSaveRoundSkipped = 0, RunSaveResaveSkipped = 0;

// Diagnose: Mit DDCOOP_RUN_SAVE_NATIVE=1 schreibt der Client seinen Run-Stand wie das Spiel, zum Vergleich vorher/nachher.
bool RunSaveNative()
{
    static const bool Native = []
    {
        char Value[4]{};
        return GetEnvironmentVariableA("DDCOOP_RUN_SAVE_NATIVE", Value, sizeof(Value)) == 1 && Value[0] == '1';
    }();
    return Native;
}

void __fastcall RunSaveRoundChangedHook(uintptr_t Manager, uint8_t Reason)
{
    // wiedereintritt-inventar: Sieg oder Niederlage beendet den Run, ein gemerktes Inventar gehört nicht in den nächsten.
    if (Reason == RoundChangeWin || Reason == RoundChangeLose)
        Game::Rewards::ForgetRejoin("Run-Ende");
    if (RunSaveChangeAllowed(CurrentRole() == NetRole::Client) || RunSaveNative())
        return OriginalRunSaveRoundChanged(Manager, Reason);
    if (RunSaveRoundSkipped.fetch_add(1) < 20)
        Core::Log::Info("Run-Stand: Client lässt seinen eigenen Run-Stand unberührt (Rundenwechsel, Grund {}), der Run gehört dem Host", Reason);
}

void __fastcall RunSaveResaveHook(uintptr_t Manager, uintptr_t Persistable)
{
    if (RunSaveChangeAllowed(CurrentRole() == NetRole::Client) || RunSaveNative())
        return OriginalRunSaveResave(Manager, Persistable);
    NoteOnce(RunSaveResaveSkipped, "Run-Stand: Client schreibt keine einzelne Komponente in seinen eigenen Run-Stand");
}

using ExpAggregateFn = float(__fastcall*)(uintptr_t);
ExpAggregateFn OriginalExpAggregate = nullptr;
std::atomic<int> ExpPending = 0;

struct CharacterArray
{
    uintptr_t* Data;
    int32_t Num;
    int32_t Max;
};

// Das Original liest [Figur+7D8h]+80h für jede Figur. Ohne AttributeSet stürzte das ab, beim Host genauso.
float __fastcall ExpAggregateHook(uintptr_t Handler)
{
    CharacterArray Characters{};
    using CharactersFn = CharacterArray*(__fastcall*)(CharacterArray*, uintptr_t);
    reinterpret_cast<CharactersFn>(At(GetPlayerCharacters))(&Characters, Handler);
    const bool Complete = (!Characters.Num || Characters.Data) &&
                          AttributesComplete(Characters.Num, Characters.Max, [&](int32_t Index) { return Characters.Data[Index]; },
                                             [](uintptr_t Character) { return Memory::ReadPointer(Character + CharacterAttributeSet).has_value(); });
    if (Characters.Data)
        reinterpret_cast<void(__fastcall*)(void*)>(At(FreeArray))(Characters.Data);
    // Der Handler fragt bei jedem Update erneut, eine fehlende Figur kommt also von selbst nach.
    if (!Complete)
    {
        NoteOnce(ExpPending, "Exp: warte auf das AttributeSet einer Figur");
        return PendingAttributeValue(Memory::Read<float>(Handler + ExpHandlerResult).value_or(0.0f));
    }
    return OriginalExpAggregate(Handler);
}

using BeginDeferredSpawnFn = uintptr_t(__fastcall*)(uintptr_t, uintptr_t*, const void*, uint8_t, uintptr_t, uint8_t);
BeginDeferredSpawnFn OriginalBeginDeferredSpawn = nullptr;
std::atomic<int> PowerUpSkipped = 0;

// BP_PowerUpCrate_C spawnt in BeginPlay ohne Autoritätsprüfung seine BP_ChaosDestructable_PowerUp_C. Beim Client
// kommt dieselbe vom Host repliziert an, die lokale wäre doppelt.
uintptr_t __fastcall BeginDeferredSpawnHook(uintptr_t WorldContext, uintptr_t* ActorClass, const void* Transform, uint8_t Collision,
                                            uintptr_t Owner, uint8_t ScaleMethod)
{
    if (WorldContext && ActorClass && *ActorClass && CurrentRole() == NetRole::Client &&
        Memory::NameOf(*ActorClass) == "BP_ChaosDestructable_PowerUp_C" && IsA(WorldContext, "BP_PowerUpCrate_C"))
    {
        NoteOnce(PowerUpSkipped, "PowerUp: lokale Kopie beim Client unterdrückt");
        return 0;
    }
    return OriginalBeginDeferredSpawn(WorldContext, ActorClass, Transform, Collision, Owner, ScaleMethod);
}

bool CheckClientRefresh()
{
    return ExpectBranch(At(ClientRefreshCallSite), CallRel32, ClientRefreshFunction, "im Client-Refresh");
}

// Die Funktion erwartet ein Objekt in this+370h, das beim Client fehlt. Dann den Aufruf auslassen.
bool ApplyClientRefresh(Code::Writer& Code)
{
    const uintptr_t Site = At(ClientRefreshCallSite);
    uint8_t* Cave = Code.Here();
    Code.Emit({0x48, 0x83, 0xB9, 0x70, 0x03, 0x00, 0x00, 0x00}); // cmp qword ptr [rcx+370h],0
    Code.Emit({0x74, 0x05});                                     // je zurück
    Code.Emit({0xE8});                                           // call original
    Code.EmitRel(At(ClientRefreshFunction));
    Code.Emit({0xE9});
    Code.EmitRel(Site + 5);
    return !Code.Failed() && Code::WriteJump(Site, Cave);
}

bool CheckAttributeTick()
{
    return ExpectBranch(At(AttributeLookupCallSite), CallRel32, AttributeLookupFunction, "im Attribut-Tick");
}

// Der Tick sucht das AbilitySystem, bevor der PlayerState da ist. Dann den Rest des Ticks auslassen.
bool ApplyAttributeTick(Code::Writer& Code)
{
    const uintptr_t Site = At(AttributeLookupCallSite);
    uint8_t* Cave = Code.Here();
    Code.Emit({0x48, 0x85, 0xC9}); // test rcx,rcx
    Code.Emit({0x0F, 0x84});       // je Ausgang
    Code.EmitRel(At(AttributeTickExit));
    Code.Emit({0xE8});
    Code.EmitRel(At(AttributeLookupFunction));
    Code.Emit({0xE9});
    Code.EmitRel(Site + 5);
    return !Code.Failed() && Code::WriteJump(Site, Cave);
}

bool CheckAttributeLookup()
{
    const uintptr_t Site = At(AttributeLookupFunction);
    return Code::Expect(Site, {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18}, "Anfang der AttributeSet-Suche") &&
           Code::Expect(Site + 0x15, {0x48, 0x8B, 0x99, 0x80, 0x10, 0x00, 0x00}, "Lesen der AttributeSets");
}

// Die AttributeSet-Suche selbst liest [rcx+1080h] ohne Prüfung, über 30 Aufrufer reichen beim Client nach einem
// Kartenwechsel null herein. Dann null zurück wie für ein fehlendes Set, das prüfen die Aufrufer schon.
bool ApplyAttributeLookup(Code::Writer& Code)
{
    const uintptr_t Site = At(AttributeLookupFunction);
    uint8_t* Cave = Code.Here();
    Code.Emit({0x48, 0x85, 0xC9});             // test rcx,rcx
    Code.Emit({0x75, 0x03});                   // jne original
    Code.Emit({0x31, 0xC0, 0xC3});             // xor eax,eax; ret
    Code.Emit({0x48, 0x89, 0x5C, 0x24, 0x10}); // mov [rsp+10h],rbx
    Code.Emit({0xE9});
    Code.EmitRel(Site + 5);
    return !Code.Failed() && Code::WriteJump(Site, Cave);
}

bool CheckMapGenHostObject()
{
    return Code::Expect(At(MapGenHostObjectRead), {0x49, 0x8B, 0x9E, 0xC8, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x03}, "im Kartengenerator-Schritt") &&
           Code::Expect(At(MapGenHostObjectExit), {0x0F, 0x28, 0xB4, 0x24, 0x80, 0x00, 0x00, 0x00}, "Ende des Kartengenerator-Schritts");
}

// Ein Kartengenerator-Schritt nutzt +C8h, das nur beim Host existiert. Ohne den Wert ans Funktionsende.
bool ApplyMapGenHostObject(Code::Writer& Code)
{
    const uintptr_t Site = At(MapGenHostObjectRead);
    uint8_t* Cave = Code.Here();
    Code.Emit({0x49, 0x8B, 0x9E, 0xC8, 0x00, 0x00, 0x00}); // mov rbx,[r14+C8h]
    Code.Emit({0x48, 0x85, 0xDB});                         // test rbx,rbx
    Code.Emit({0x0F, 0x84});
    Code.EmitRel(At(MapGenHostObjectExit));
    Code.Emit({0xE9});
    Code.EmitRel(Site + 7);
    return !Code.Failed() && Code::WriteJump(Site, Cave);
}

bool CheckComponentController()
{
    return Code::Expect(At(ComponentControllerRead), {0x48, 0x8B, 0x07, 0x48, 0x8D, 0x54, 0x24, 0x60}, "in der Figurenkomponente");
}

// Eine Figurenkomponente holt im Tick den Controller. Die fremde Figur hat beim Client keinen.
bool ApplyComponentController(Code::Writer& Code)
{
    const uintptr_t Site = At(ComponentControllerRead);
    uint8_t* Cave = Code.Here();
    Code.Emit({0x48, 0x85, 0xFF}); // test rdi,rdi
    Code.Emit({0x0F, 0x84});
    Code.EmitRel(At(ComponentControllerExit));
    Code.Emit({0x48, 0x8B, 0x07, 0x48, 0x8D, 0x54, 0x24, 0x60}); // mov rax,[rdi]; lea rdx,[rsp+60h]
    Code.Emit({0xE9});
    Code.EmitRel(Site + 8);
    return !Code.Failed() && Code::WriteJump(Site, Cave);
}

bool CheckThreatLevel()
{
    return Code::Expect(At(ThreatFreezeBranch), {0x74, 0x15}, "in ThreatLevel");
}

// FreezeThreatLevelManager gibt es nur beim Host, das Aufräumen der Welt nutzt ihn trotzdem. Das vorhandene je
// springt dann direkt ans Funktionsende.
bool ApplyThreatLevel(Code::Writer&)
{
    const uint8_t Displacement = 0x6A;
    return Code::WriteCode(At(ThreatFreezeBranch) + 1, &Displacement, 1);
}

bool CheckExp()
{
    return Code::Expect(At(ExpAggregate), {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40}, "Exp-Aggregation") &&
           Code::Expect(At(GetPlayerCharacters), {0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20}, "Figurenliste") &&
           Code::Expect(At(0x58B61DB), {0x48, 0x8B, 0x89, 0xD8, 0x07, 0x00, 0x00}, "AttributeSet in der Exp-Aggregation") &&
           ExpectBranch(At(0x58A8530), CallRel32, ExpAggregate, "Exp-Aggregation aus BeginPlay") &&
           ExpectBranch(At(0x58B31AE), CallRel32, ExpAggregate, "Exp-Aggregation aus dem Update");
}

bool ApplyExp(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(ExpAggregate)), reinterpret_cast<void*>(&ExpAggregateHook),
                                reinterpret_cast<void**>(&OriginalExpAggregate));
}

bool CheckBlockade()
{
    return Code::Expect(At(BlockadeLoadingFinished), {0x40, 0x53, 0x48, 0x81, 0xEC, 0xB0, 0x00, 0x00, 0x00}, "Blockade OnLoadingFinished") &&
           ExpectBranch(At(0x5667FB5), JumpRel32, BlockadeLoadingFinished, "Blockade, reflektierter Einsprung") &&
           Code::Expect(At(0x58ACDF0), {0x48, 0x8B, 0x09, 0x48, 0x8B, 0x01, 0x48, 0xFF, 0xA0, 0xE8, 0x04, 0x00, 0x00}, "verzögerter Blockadenstart");
}

bool ApplyBlockade(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(BlockadeLoadingFinished)), reinterpret_cast<void*>(&BlockadeLoadingFinishedHook),
                                reinterpret_cast<void**>(&OriginalBlockadeLoadingFinished));
}

bool CheckNetGuid()
{
    return Code::Expect(At(NetGuidExpiry), {0x0F, 0x28, 0xC6, 0xF2, 0x0F, 0x5C, 0xC1}, "Ablauf im NetGUID-Cache") &&
           Code::Expect(At(NetGuidExpiry, 7), {0x66, 0x0F, 0x2F, 0xC7}, "Vergleich im NetGUID-Cache");
}

// Der Server nutzt bestätigte statische Pfad-GUIDs über die Reisen hinweg weiter. Laufen sie beim Client ab, geht diese
// Identität verloren. Nur diese Pfadeinträge bleiben, bis der Cache der Verbindung endet; der Zeitstempel bleibt.
bool ApplyNetGuid(Code::Writer& Code)
{
    const uintptr_t Site = At(NetGuidExpiry);
    const auto Original = reinterpret_cast<uintptr_t>(Code.Here());
    Code.Emit({0x0F, 0x28, 0xC6, 0xF2, 0x0F, 0x5C, 0xC1}); // movaps xmm0,xmm6; subsd xmm0,xmm1
    Code.Emit({0xE9});
    Code.EmitRel(Site + 7);
    uint8_t* Guard = Code.Here();
    EmitNetGuidExpiryGuard(Code, Original, At(NetGuidNext));
    return !Code.Failed() && Code::WriteJump(Site, Guard);
}

bool CheckSneak()
{
    return Code::Expect(At(SneakSameTarget) - 3, {0x48, 0x3B, 0xC3, 0x0F, 0x84, 0xA1, 0x00, 0x00, 0x00}, "SneakApproach, gleiches Ziel") &&
           Code::Expect(At(0x58A77CE), {0x48, 0x83, 0xBF, 0xE8, 0x00, 0x00, 0x00, 0x00}, "SneakApproach, Prüfung der Abhängigkeiten");
}

// SneakApproach merkt sich die Figur, bevor ihr Mesh und PlayerState repliziert sind, und las danach das leere Mesh.
bool ApplySneak(Code::Writer& Code)
{
    uint8_t* Guard = Code.Here();
    EmitSneakTargetGuard(Code, At(SneakRetry), At(SneakReady));
    return !Code.Failed() && Code::WriteJump(At(SneakSameTarget), Guard);
}

bool CheckBusTakeOff()
{
    return Code::Expect(At(CanBusTakeOff), {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x20, 0x55, 0x57, 0x41, 0x56},
                        "ExtractionPointBase.CanBusTakeOff") &&
           Code::Expect(At(0x59CB87F), {0xE8, 0xBC, 0xF4, 0xFF, 0xFF}, "CanBusTakeOff aus CheckTakeOffCondition") &&
           Code::Expect(At(FinishMission), {0x48, 0x89, 0x5C, 0x24, 0x20, 0x55, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x30}, "DDMissionGameState.FinishMission");
}

bool CheckFuelMeterStart()
{
    return Code::Expect(At(FuelMeterBeginPlay), {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8}, "FuelMeter.BeginPlay") &&
           Code::Expect(At(FuelMeterBeginPlay, 0xE), {0xC7, 0x83, 0xF8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
                        "FuelMeter.BeginPlay setzt CurrentFuel") &&
           Code::Expect(At(FuelMeterOnRepCurrentFuel), {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0xF3, 0x0F, 0x10, 0x81, 0xF8, 0x00, 0x00, 0x00},
                        "FuelMeter.OnRep_CurrentFuel");
}

bool ApplyFuelMeterStart(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(FuelMeterBeginPlay)), reinterpret_cast<void*>(&FuelMeterBeginPlayHook),
                                reinterpret_cast<void**>(&OriginalFuelMeterBeginPlay));
}

bool ApplyBusTakeOff(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(CanBusTakeOff)), reinterpret_cast<void*>(&CanBusTakeOffHook),
                                reinterpret_cast<void**>(&OriginalCanBusTakeOff)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(FinishMission)), reinterpret_cast<void*>(&FinishMissionHook),
                                reinterpret_cast<void**>(&OriginalFinishMission));
}

bool CheckRunLoss()
{
    return Code::Expect(At(TriggerEndRound), {0x48, 0x89, 0x5C, 0x24, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55}, "DDMissionGameInstance.TriggerEndRound");
}

bool ApplyRunLoss(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(TriggerEndRound)), reinterpret_cast<void*>(&TriggerEndRoundHook),
                                reinterpret_cast<void**>(&OriginalTriggerEndRound));
}

bool CheckRunSave()
{
    return Code::Expect(At(RunSaveRoundChanged), {0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF9, 0x80, 0xFA, 0x01}, "URunPersistencyManager.OnRoundChanged") &&
           Code::Expect(At(RunSaveResave), {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x83, 0x3A, 0x00, 0x48, 0x8B, 0xD9}, "URunPersistencyManager.ResavePersistable");
}

bool ApplyRunSave(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(RunSaveRoundChanged)), reinterpret_cast<void*>(&RunSaveRoundChangedHook),
                                reinterpret_cast<void**>(&OriginalRunSaveRoundChanged)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(RunSaveResave)), reinterpret_cast<void*>(&RunSaveResaveHook),
                                reinterpret_cast<void**>(&OriginalRunSaveResave));
}

bool CheckPowerUp()
{
    return Code::Expect(At(BeginDeferredActorSpawnFromClass), {0x40, 0x53, 0x55, 0x57, 0x41, 0x54}, "in BeginDeferredActorSpawnFromClass");
}

bool ApplyPowerUp(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(BeginDeferredActorSpawnFromClass)), reinterpret_cast<void*>(&BeginDeferredSpawnHook),
                                reinterpret_cast<void**>(&OriginalBeginDeferredSpawn));
}

bool CheckReaper()
{
    return Code::Expect(At(ReaperGameModeStore), {0x48, 0x89, 0x9F, 0x88, 0x01, 0x00, 0x00, 0x48, 0x8D, 0x15}, "in ReaperComponent.BeginPlay") &&
           Code::Expect(At(ReaperBindSkip), {0x48, 0x8B, 0x87, 0xB0, 0x00, 0x00, 0x00, 0x48, 0x85, 0xC0}, "hinter den GameMode-Bindungen des Sensenmanns");
}

// Der Sensenmann des Hosts repliziert zum Client, dort gibt es keinen GameMode: BeginPlay las GameMode+348h über einen
// Nullzeiger (karte-nach-labyrinth-absturz). Ton, Farbwechsel und Tempo des Bausteins laufen beim Client lokal weiter.
bool ApplyReaper(Code::Writer& Code)
{
    uint8_t* Guard = Code.Here();
    EmitReaperGameModeGuard(Code, At(ReaperBindSkip), At(ReaperBindContinue));
    return !Code.Failed() && Code::WriteJump(At(ReaperGameModeStore), Guard);
}

bool CheckReaperSpawn()
{
    return Code::Expect(At(ReaperSpawn), {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48, 0x89, 0x70, 0x18}, "in ReaperSpawner, Sensenmann erzeugen") &&
           Code::Expect(At(ReaperSpawn) + 0x4C, {0x80, 0xB9, 0x28, 0x05, 0x00, 0x00, 0x00}, "ReaperSpawner, ShouldSpawnReaper");
}

bool ApplyReaperSpawn(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(ReaperSpawn)), reinterpret_cast<void*>(&ReaperSpawnHook),
                                reinterpret_cast<void**>(&OriginalReaperSpawn));
}

bool CheckBossAttackCommand()
{
    return Code::Expect(At(BossAttackCommandBranch), {0x0F, 0x85, 0xF4, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x1D},
                        "in BossAttackComponent.BeginPlay, Debug-Befehl anmelden");
}

// reise-absturz-endplay: Jede Boss-Komponente meldet denselben Konsolenbefehl an und merkt ihn in +318h. Der Konsolen-Manager
// ersetzt dabei den Befehl der älteren Komponente und gibt ihn frei; deren EndPlay meldet den freien Zeiger ab und stürzt ab,
// sobald der Speicher neu belegt ist. Ohne Anmeldung bleibt +318h leer, EndPlay prüft das selbst. Der Befehl dient nur der
// Diagnose der Angriffsgewichte.
bool ApplyBossAttackCommand(Code::Writer&)
{
    const uint8_t Jump[] = {0x90, 0xE9}; // nop; jmp mit derselben rel32, endet an derselben Stelle wie jne
    return Code::WriteCode(At(BossAttackCommandBranch), Jump, sizeof(Jump));
}

bool CheckNightThreat()
{
    return Code::Expect(At(NightThreatTick), {0x4C, 0x8B, 0xDC, 0x49, 0x89, 0x5B, 0x20, 0x57, 0x48, 0x83, 0xEC, 0x30}, "NightModeComponent, Gefahr-Takt") &&
           Code::Expect(At(NightThreatTick, 0x1F), {0x80, 0xB9, 0x62, 0x01, 0x00, 0x00, 0x00}, "NightModeComponent, Gefahr in der Nacht");
}

bool ApplyNightThreat(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(NightThreatTick)), reinterpret_cast<void*>(&NightThreatTickHook),
                                reinterpret_cast<void**>(&OriginalNightThreatTick));
}

// Je Patch die benutzten Adressen der Signaturtabelle, erzeugt von tools/patch_signatures.py sites.
constexpr uintptr_t ReaperSites[] = {ReaperGameModeStore, ReaperBindContinue, ReaperBindSkip};
constexpr uintptr_t ReaperSpawnSites[] = {ReaperSpawn};
constexpr uintptr_t NightThreatSites[] = {NightThreatTick};
constexpr uintptr_t BossAttackCommandSites[] = {BossAttackCommandBranch};
constexpr uintptr_t ClientRefreshSites[] = {ClientRefreshCallSite, ClientRefreshFunction};
constexpr uintptr_t AttributeTickSites[] = {AttributeLookupFunction, AttributeLookupCallSite, AttributeTickExit};
constexpr uintptr_t AttributeLookupSites[] = {AttributeLookupFunction};
constexpr uintptr_t MapGenHostObjectSites[] = {MapGenHostObjectRead, MapGenHostObjectExit};
constexpr uintptr_t ComponentControllerSites[] = {ComponentControllerRead, ComponentControllerExit};
constexpr uintptr_t ThreatLevelSites[] = {ThreatFreezeBranch};
constexpr uintptr_t ExpSites[] = {FreeArray, 0x58A8530, 0x58B31AE, ExpAggregate, 0x58B61DB, GetPlayerCharacters};
constexpr uintptr_t BlockadeSites[] = {0x5667FB5, 0x58ACDF0, BlockadeLoadingFinished};
constexpr uintptr_t NetGuidSites[] = {NetGuidExpiry, NetGuidNext};
constexpr uintptr_t SneakSites[] = {SneakSameTarget, SneakRetry, 0x58A77CE, SneakReady};
constexpr uintptr_t PowerUpSites[] = {BeginDeferredActorSpawnFromClass};
constexpr uintptr_t BusTakeOffSites[] = {FinishMission, CanBusTakeOff, 0x59CB87F};
constexpr uintptr_t FuelMeterSites[] = {FuelMeterBeginPlay, FuelMeterOnRepCurrentFuel};
constexpr uintptr_t RunLossSites[] = {TriggerEndRound};
constexpr uintptr_t RunSaveSites[] = {RunSaveRoundChanged, RunSaveResave};
const Patch List[] = {
    {"Client-Refresh ohne Host-Objekt", &CheckClientRefresh, &ApplyClientRefresh, ClientRefreshSites},
    {"Attribut-Tick ohne PlayerState", &CheckAttributeTick, &ApplyAttributeTick, AttributeTickSites},
    {"AttributeSet-Suche ohne AbilitySystem", &CheckAttributeLookup, &ApplyAttributeLookup, AttributeLookupSites},
    {"Kartengenerator ohne Host-Objekt", &CheckMapGenHostObject, &ApplyMapGenHostObject, MapGenHostObjectSites},
    {"Figurenkomponente ohne Controller", &CheckComponentController, &ApplyComponentController, ComponentControllerSites},
    {"ThreatLevel ohne Freeze-Manager", &CheckThreatLevel, &ApplyThreatLevel, ThreatLevelSites},
    {"Exp-Aggregation wartet auf AttributeSets", &CheckExp, &ApplyExp, ExpSites},
    {"Blockade nur beim Host", &CheckBlockade, &ApplyBlockade, BlockadeSites},
    {"NetGUID-Pfade bleiben beim Client", &CheckNetGuid, &ApplyNetGuid, NetGuidSites},
    {"SneakApproach wartet auf Mesh und PlayerState", &CheckSneak, &ApplySneak, SneakSites},
    {"PowerUp ohne lokale Kopie", &CheckPowerUp, &ApplyPowerUp, PowerUpSites},
    {"Busabfahrt und Rundenende nur beim Host", &CheckBusTakeOff, &ApplyBusTakeOff, BusTakeOffSites},
    {"Tank des Hosts übersteht den Start beim Client", &CheckFuelMeterStart, &ApplyFuelMeterStart, FuelMeterSites},
    {"Niederlage entscheidet der Host", &CheckRunLoss, &ApplyRunLoss, RunLossSites},
    {"Run-Stand gehört dem Host", &CheckRunSave, &ApplyRunSave, RunSaveSites},
    {"Sensenmann ohne GameMode", &CheckReaper, &ApplyReaper, ReaperSites},
    {"Sensenmann erzeugt nur der Host", &CheckReaperSpawn, &ApplyReaperSpawn, ReaperSpawnSites},
    {"Gefahr der Nacht bucht nur der Host", &CheckNightThreat, &ApplyNightThreat, NightThreatSites},
    {"Boss-Komponente ohne Debug-Befehl", &CheckBossAttackCommand, &ApplyBossAttackCommand, BossAttackCommandSites},
};
}

std::span<const Patch> ClientPatches()
{
    return List;
}

void TickFuelAnnouncement(NetRole Role)
{
    FuelAnnouncement& Pending = PendingFuelAnnouncement;
    if (!Pending.Meter)
        return;
    if (Role != NetRole::Client || CurrentWorld() != Pending.World || !OriginalFuelMeterBeginPlay)
    {
        Pending = {};
        return;
    }
    const ULONGLONG Now = GetTickCount64();
    const int32_t Listeners = FuelListeners(Pending.Meter);
    static int32_t LastListeners = 0;
    if (Listeners != LastListeners)
        Pending.LastChange = Now;
    LastListeners = Listeners;
    switch (NextFuelAnnounceStep(Listeners, Now - Pending.Since, Now - Pending.LastChange))
    {
    case FuelAnnounceStep::Wait:
        return;
    case FuelAnnounceStep::GiveUp:
        Core::Log::Info("Tank: keine Anzeige am Tank des Clients gebunden, keine Nachmeldung");
        break;
    case FuelAnnounceStep::Announce:
    {
        // Wie OnRep_CurrentFuel: Wert an die Anzeigen, bei vollem Tank FuelFullEvent. Das kam beim Beitritt schon vor dem Binden,
        // darum die Marke „gemeldet“ zurücksetzen; das native OnRep setzt sie wieder.
        const uint8_t NotAnnounced = 0;
        Memory::WriteBytes(Pending.Meter + FuelMeterFullAnnounced, &NotAnnounced, sizeof(NotAnnounced));
        reinterpret_cast<FuelMeterFn>(At(FuelMeterOnRepCurrentFuel))(Pending.Meter);
        Core::Log::Info("Tank: Tank des Hosts an {} gebundene Anzeigen des Clients nachgemeldet", Listeners);
        break;
    }
    }
    Pending = {};
}

bool FollowHostRoundEnd()
{
    const uintptr_t World = CurrentWorld();
    const uintptr_t GameState = World ? Memory::ReadPointer(World + Offsets::UWorld::GameState).value_or(0) : 0;
    if (!OriginalFinishMission || !GameState || !IsA(GameState, "DDMissionGameState"))
        return false;
    FollowingHost = true;
    OriginalFinishMission(GameState, false);
    FollowingHost = false;
    return true;
}

namespace
{
bool OwnedByGameInstance(uintptr_t Object)
{
    constexpr int MaxOuterDepth = 8;
    uintptr_t Outer = Memory::ReadPointer(Object + Offsets::UObject::Outer).value_or(0);
    for (int Depth = 0; Outer && Depth < MaxOuterDepth; ++Depth)
    {
        if (IsA(Outer, "DDMissionGameInstance"))
            return true;
        Outer = Memory::ReadPointer(Outer + Offsets::UObject::Outer).value_or(0);
    }
    return false;
}
}

namespace
{
constexpr std::string_view GamePackage = "/Script/DDSurvivors";
constexpr Reflection::FieldSpec StandardHeading{GamePackage, "RoundEndPanel", "StandardHeadingContainer", "ObjectProperty", 8};
constexpr Reflection::FieldSpec FinishedHeading{GamePackage, "RoundEndPanel", "RunFinishedHeading", "ObjectProperty", 8};
constexpr uint8_t SlateCollapsed = 1, SlateSelfHitTestInvisible = 4; // ESlateVisibility

// opt-ergebnis-werte: Knopf „Zurück zur Basis“ des Blueprints (Feldname mit Bindestrich, das SDK schreibt „SizeBox_BackToBase“). Mit der Tageskennung des Hosts hält das Spiel den Client am Sieg für das
// Ende der Route und zeigt ihn samt Endlosmodus; beide lassen den Client allein handeln. Er bekommt wie bisher nur „Fortsetzen“.
constexpr Reflection::FieldSpec BackToBaseBox{"/Game/DDSurvivors/Widgets/WP_Round_Stats", "WP_Round_Stats_C", "SizeBox-BackToBase",
                                              "ObjectProperty", 8};
constexpr Reflection::FieldSpec EndlessBox{"/Game/DDSurvivors/Widgets/WP_Round_Stats", "WP_Round_Stats_C", "SizeBox-Endlessmode",
                                           "ObjectProperty", 8};

struct
{
    int32_t Index = -1;
    uintptr_t Object = 0;
    bool SawBackToBase = false; // WinPanel: „Zurück zur Basis“ war schon zu sehen, siehe KeepRunWinContinueOnly
} LossPanel, WinPanel; // nur Game Thread

void SetWidgetVisibility(uintptr_t Panel, const Reflection::FieldSpec& Spec, uint8_t Visibility)
{
    static const uintptr_t Function = Reflection::Function("/Script/UMG", "Widget", "SetVisibility");
    const auto Field = Reflection::Property(Spec);
    const uintptr_t Widget = Field ? Memory::ReadPointer(Panel + Field->Offset).value_or(0) : 0;
    if (!Function || !Widget)
        return;
    struct
    {
        uint8_t Visibility;
    } Params{Visibility};
    Objects::ProcessEvent(Widget, Function, &Params);
}

void HideLossPanelButtons(uintptr_t Panel)
{
    static const uintptr_t SetButtons = Objects::FindObject("SetButtonsVisibility", "RoundEndPanel");
    if (!SetButtons)
        return;
    struct
    {
        bool Visible;
    } Params{false};
    Objects::ProcessEvent(Panel, SetButtons, &Params);
}
}

void KeepRunLossButtonsHidden()
{
    if (LossPanel.Object && Objects::At(LossPanel.Index) == LossPanel.Object)
        HideLossPanelButtons(LossPanel.Object);
}

namespace
{
// Wirklich zu sehen: die Box, alle Eltern und die Übersicht selbst (WidgetOnScreen), nicht nur die eigene Sichtbarkeit der Box.
// Ohne Feld oder Widget gilt sie als nicht sichtbar.
bool BoxShown(uintptr_t Panel, const Reflection::FieldSpec& Spec)
{
    const auto Box = Reflection::Property(Spec);
    const uintptr_t Widget = Box ? Memory::ReadPointer(Panel + Box->Offset).value_or(0) : 0;
    return Widget && WidgetOnScreen(Widget);
}
}

namespace
{
// Eine Rundenübersicht des laufenden Spiels: keine Vorlage, nicht im Abbau. Die offene hängt, teils über das WI_BusScreen, an der
// GameInstance. Die Vorlage im Paket hat keinen Besitzer und stürzt ab.
bool IsOpenRoundStats(uintptr_t Object)
{
    if (!Object || !IsA(Object, "WP_Round_Stats_C"))
        return false;
    if (Memory::Read<uint32_t>(Object + Offsets::UObject::Flags).value_or(Offsets::UObject::ClassDefaultObjectFlag) &
        (Offsets::UObject::ClassDefaultObjectFlag | RfBeginDestroyed | RfFinishDestroyed))
        return false;
    return OwnedByGameInstance(Object);
}
}

bool RoundStatsPanelKnown()
{
    return WinPanel.Object && Objects::At(WinPanel.Index) == WinPanel.Object;
}

bool FindRoundStatsPanel()
{
    WinPanel = {};
    const int32_t Count = Objects::Count();
    for (int32_t Index = 0; Index < Count; ++Index)
    {
        const uintptr_t Object = Objects::At(Index);
        if (!IsOpenRoundStats(Object))
            continue;
        WinPanel.Index = Index;
        WinPanel.Object = Object;
        return true;
    }
    return false;
}

std::string RunWinButtonsText()
{
    if (!RoundStatsPanelKnown())
        return "keine Übersicht";
    constexpr Reflection::FieldSpec Visibility{"/Script/UMG", "Widget", "Visibility", "EnumProperty", 1};
    const auto Field = Reflection::Property(Visibility);
    const auto Describe = [&Field](const Reflection::FieldSpec& Spec) {
        const auto Box = Reflection::Property(Spec);
        const uintptr_t Widget = Box ? Memory::ReadPointer(WinPanel.Object + Box->Offset).value_or(0) : 0;
        if (!Widget)
            return std::string("fehlt");
        const int Own = Field ? Memory::Read<uint8_t>(Widget + Field->Offset).value_or(255) : 255;
        return std::format("eigene {}, zu sehen {}", Own, WidgetOnScreen(Widget) ? "ja" : "nein");
    };
    return std::format("Übersicht zu sehen {}, Zurück zur Basis {}, Endlosmodus {}", WidgetOnScreen(WinPanel.Object) ? "ja" : "nein",
                       Describe(BackToBaseBox), Describe(EndlessBox));
}

bool KeepRunWinContinueOnly()
{
    static const uintptr_t SetContinue = Objects::FindObject("SetContinueButton", "WP_Round_Stats_C");
    if (!SetContinue || !WinPanel.Object || Objects::At(WinPanel.Index) != WinPanel.Object)
        return false;
    const bool BackToBase = BoxShown(WinPanel.Object, BackToBaseBox);
    WinPanel.SawBackToBase = WinPanel.SawBackToBase || BackToBase;
    // client-sieg-ohne-kennung: Die Box des Endlosmodus ist auch an jedem normalen Tagesende zu sehen, nur ihr Knopf darin nicht
    // (Test 08.12.2026). Sie zählt darum erst, wenn an dieser Übersicht schon „Zurück zur Basis“ zu sehen war.
    const bool Endless = WinPanel.SawBackToBase && BoxShown(WinPanel.Object, EndlessBox);
    if (BackToBase)
        Objects::ProcessEvent(WinPanel.Object, SetContinue, nullptr);
    // SetContinueButton lässt den Endlosmodus stehen; dessen Dialog würde ihn beim Client allein starten.
    if (Endless)
        SetWidgetVisibility(WinPanel.Object, EndlessBox, SlateCollapsed);
    return BackToBase || Endless;
}

bool ShowRunEndPanel(bool Won)
{
    static const uintptr_t Refresh = Objects::FindObject("RefreshAsGameOver", "RoundEndPanel");
    static const uintptr_t NegativeText = Objects::FindObject("SetNegativeText", "RoundEndPanel");
    static const uintptr_t PositiveText = Objects::FindObject("SetPositiveText", "RoundEndPanel");
    static const uintptr_t FinishedAnimation = Objects::FindObject("PlayRunFinishedAnimation", "WP_Round_Stats_C");
    if (!Refresh || !NegativeText || !PositiveText)
        return false;
    LossPanel = {};
    WinPanel = {};
    int Panels = 0;
    const int32_t Count = Objects::Count();
    for (int32_t Index = 0; Index < Count; ++Index)
    {
        const uintptr_t Object = Objects::At(Index);
        if (!IsOpenRoundStats(Object))
            continue;
        // Beim Sieg ohne RefreshAsGameOver: Der Knopf Fortsetzen muss für den Endlosmodus unverändert bleiben.
        if (!Won)
            Objects::ProcessEvent(Object, Refresh, nullptr);
        Objects::ProcessEvent(Object, Won ? PositiveText : NegativeText, nullptr);
        SetWidgetVisibility(Object, StandardHeading, SlateCollapsed);
        SetWidgetVisibility(Object, FinishedHeading, SlateSelfHitTestInvisible);
        if (FinishedAnimation)
        {
            struct
            {
                double FirstDelayTimeScale;
            } Params{1.0};
            Objects::ProcessEvent(Object, FinishedAnimation, &Params);
        }
        if (!Won)
        {
            HideLossPanelButtons(Object);
            LossPanel.Index = Index;
            LossPanel.Object = Object;
        }
        else
        {
            WinPanel.Index = Index;
            WinPanel.Object = Object;
        }
        ++Panels;
    }
    return Panels > 0;
}
}
