// opt-ergebnis-werte: Werte der Rundenübersicht. Das UDDGameStatsSubsystem führt sie in zwei Containern direkt hinter
// CurrentGameData: gesamt eine TMultiMap<FMissionTimeIdentifier, FGameStat>, je Spieler eine TMap<int32, gleicher Container>. Die
// Übersicht zeigt den Tag aus CurrentGameData.TimeIdentifier. Der Host liest seinen Stand, der Client setzt seinen darauf, bevor er
// das Rundenende des Hosts nachzieht, und noch einmal nach seiner eigenen Tagesend-Buchung (OnRoundChanged -> StopTracking).
// Geschrieben wird über die nativen Helfer des Spiels zum Suchen und Anlegen, nicht über IncrementGameStat: Das meldet jede
// Änderung an Erfolge, Ziele und Item-Effekte weiter.
#include "Game/RoundStatsAdapter.h"

#include <atomic>
#include <cstring>
#include <utility>

#include "Core/Hooks.h"
#include "Core/Log.h"
#include "Game/CodeCave.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchRuntime.h"
#include "Game/Patches.h"
#include "Game/Reflection.h"

namespace Game::RoundStats
{
namespace
{
const Snapshot* HeldHost = nullptr; // nur Game Thread, siehe HoldForRoundChange
int Reapplied = 0;
uintptr_t RunEndedWorld = 0; // Client: Welt, in der der Host den Run beendet hat, siehe NoteRunEnded
Objects::Ref FollowedWorld;  // Client: Welt, in der er einem Rundenende des Hosts folgt, siehe NoteRoundEndFollowed
bool FollowedLost = false;

bool FollowsHostEndHere()
{
    return FollowedWorld.Object && FollowedWorld.Object == Game::Patches::CurrentWorld() && Objects::IsLive(FollowedWorld);
}
}
}

namespace Game::Patches
{
namespace
{
constexpr uintptr_t StatIncrement = 0x58F45A0;    // Container suchen oder anlegen und erhöhen (Typ 0 und 4: Maximum), ohne Meldung
constexpr uintptr_t StatFind = 0x58EBFD0;         // Container: FGameStat* zu Typ und Tag, 0 ohne Eintrag
constexpr uintptr_t PlayerFindOrAdd = 0x58D56F0;  // TMap<int32, Container>::FindOrAdd, liefert den Container
constexpr uintptr_t IncrementImpl = 0x58F4420;    // UDDGameStatsSubsystem::IncrementGameStat
constexpr uintptr_t IncrementPlayer = 0x58F4520;  // dessen Teil je Spieler
constexpr uintptr_t GetGameStatImpl = 0x58EF260;  // UDDGameStatsSubsystem::GetGameStat
constexpr uintptr_t RoundChanged = 0x58FC4B0;     // UDDGameStatsSubsystem::OnRoundChanged(Reason): StopTracking, dann Sieg und Ratables
constexpr uintptr_t RoundChangedThunk = 0x56C6B4B; // Aufruf im Exec-Thunk, dem einzigen Aufrufer
constexpr uintptr_t WasFinalMission = 0x590D930;   // UDDGameStatsSubsystem::WasFinalMission
constexpr uintptr_t GenerateStats = 0x5AE3510;     // URoundEndPanel::GenerateStats
// In GenerateStats: Summen aller Tage, wenn WasFinalMission oder alle Figuren tot sind, sonst der Tag aus TimeIdentifier.
constexpr uintptr_t GenerateStatsFinalCall = 0x5AE367D;
// opt-rundenstempel, in GenerateStats: Merker „alle Figuren tot“ (mov [rsp+41h],bl; mov rcx,r13, Sprungziel der Figurenschleife)
// und Vergleich CurrentMissionIndex gegen CachedCurrentMissionIndex der Route (cmp edx,ecx; setne r12b), danach je ein Aufruf.
constexpr uintptr_t StampAllDeadStore = 0x5AE3676;
constexpr uintptr_t StampEventCompare = 0x5AE3D84;
// werte-je-spieler: Sperren vor dem Buchen je Spieler, je cmp byte ptr [rax+180h],0 (bCoopEnabled des ULocalCoopSubsystem) und
// je; danach geht es weiter zum Buchen oder springt darüber. Im Teil je Spieler von IncrementGameStat und im Kill-Pfad.
constexpr uintptr_t PlayerBookGate = 0x58F4553;
constexpr uintptr_t PlayerBookGateBook = 0x58F455C;
constexpr uintptr_t PlayerBookGateSkip = 0x58F4585;
constexpr uintptr_t KillBookGate = 0x58FABC0;
constexpr uintptr_t KillBookGateBook = 0x58FABC9;
constexpr uintptr_t KillBookGateSkip = 0x58FABF4;
// Listen, die GenerateStats in der Ansicht für einen Spieler zeigt: Tag (Subsystem, Out, Tag*, Ausnahmen), alle Tage und
// Höchstwerte (Subsystem, Out, Ausnahmen); dazu die Listen je Spieler der Koop-Ansicht (Subsystem, Out, Spieler[, Tag*]).
constexpr uintptr_t GetDayStats = 0x58ECDB0;
constexpr uintptr_t GetAllDaysStats = 0x58ECF80;
constexpr uintptr_t GetMaxStats = 0x58EF9B0;
constexpr uintptr_t GetPlayerDayStats = 0x58ED230;
constexpr uintptr_t GetPlayerAllDaysStats = 0x58ED2F0;
constexpr uintptr_t PanelDayCall = 0x5AE36A2;
constexpr uintptr_t PanelAllDaysCall = 0x5AE36DC;
constexpr uintptr_t PanelMaxCall = 0x5AE394B;
constexpr uintptr_t StatsMemoryFree = 0x12F85E0; // FMemory::Free, für die Liste je Spieler

bool CheckRoundStats()
{
    return Code::Expect(At(StatIncrement), {0x4C, 0x8B, 0xDC, 0x49, 0x89, 0x5B, 0x10, 0x4D, 0x89, 0x43, 0x18}, "Statistik erhöhen") &&
           Code::Expect(At(StatFind), {0x4C, 0x89, 0x44, 0x24, 0x18, 0x53, 0x48, 0x83, 0xEC, 0x50, 0x0F, 0xB6, 0xDA}, "Statistik suchen") &&
           Code::Expect(At(PlayerFindOrAdd), {0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x8B, 0x41, 0x08}, "Statistik je Spieler anlegen") &&
           Code::Expect(At(RoundChanged), {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x0F, 0xB6, 0xDA, 0x48, 0x8B, 0xF9},
                        "OnRoundChanged der Statistik") &&
           ExpectBranch(At(IncrementImpl, 0x27), CallRel32, StatIncrement, "Gesamtwert in IncrementGameStat") &&
           ExpectBranch(At(IncrementPlayer, 0x4C), CallRel32, PlayerFindOrAdd, "Spieler-Container in IncrementGameStat") &&
           ExpectBranch(At(IncrementPlayer, 0x60), CallRel32, StatIncrement, "Spielerwert in IncrementGameStat") &&
           ExpectBranch(At(GetGameStatImpl, 0x0B), CallRel32, StatFind, "Suche in GetGameStat") &&
           ExpectBranch(At(RoundChangedThunk), CallRel32, RoundChanged, "OnRoundChanged im Exec-Thunk") &&
           Code::Expect(At(WasFinalMission), {0x48, 0x83, 0xEC, 0x38, 0x48, 0x8D, 0x44, 0x24, 0x48}, "WasFinalMission") &&
           Code::Expect(At(GenerateStats), {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48, 0x89, 0x70, 0x18}, "GenerateStats") &&
           Code::Expect(At(GenerateStatsFinalCall, 5), {0x84, 0xC0, 0x75}, "Prüfung nach WasFinalMission in GenerateStats") &&
           ExpectBranch(At(GenerateStatsFinalCall), CallRel32, WasFinalMission, "WasFinalMission in GenerateStats");
}

std::atomic<bool> RoundStatsReady = false;
using RoundChangedFn = void(__fastcall*)(uintptr_t, uint8_t);
RoundChangedFn OriginalRoundChanged = nullptr;

// Beim Client bucht das Spiel am Tagesende selbst (Dauer, DPS, Leben) unter seiner Tageskennung. Gilt gerade ein Stand des Hosts,
// wird er danach noch einmal gesetzt, bevor die Übersicht ihn liest. Sonst unverändert.
void __fastcall RoundChangedHook(uintptr_t Subsystem, uint8_t Reason)
{
    OriginalRoundChanged(Subsystem, Reason);
    if (RoundStats::HeldHost && RoundStats::ApplyHost(*RoundStats::HeldHost))
        ++RoundStats::Reapplied;
}

// Nur der Aufruf in GenerateStats: Beim Client entscheidet der Host über das Run-Ende. Seine Übersicht zeigt dann die Summen aller
// Tage (bei der Niederlage, weil alle Figuren tot sind), die des Clients sähe nur den letzten Tag, weil dort nicht alle Figuren tot
// gemeldet sind. Ratables und der Exec-Thunk rufen WasFinalMission unverändert.
using WasFinalFn = bool(__fastcall*)(uintptr_t);
bool __fastcall WasFinalForPanel(uintptr_t Subsystem)
{
    const bool Final = reinterpret_cast<WasFinalFn>(At(WasFinalMission))(Subsystem);
    return RoundStats::PanelShowsRunTotals(
        Final, CurrentRole() == NetRole::Client && RoundStats::RunEndedWorld && RoundStats::RunEndedWorld == CurrentWorld());
}

bool ApplyRoundStats(Code::Writer& Code)
{
    // Der CALL bleibt, nur sein Ziel ändert sich. So stimmt die Rücksprungadresse.
    uint8_t* Stub = Code.EmitAbsoluteJump(reinterpret_cast<uintptr_t>(&WasFinalForPanel));
    const auto Delta = Code::Rel32(At(GenerateStatsFinalCall) + 5, reinterpret_cast<uintptr_t>(Stub));
    if (Code.Failed() || !Delta)
        return false;
    if (!Core::Hooks::Install(reinterpret_cast<void*>(At(RoundChanged)), reinterpret_cast<void*>(&RoundChangedHook),
                              reinterpret_cast<void**>(&OriginalRoundChanged)) ||
        !Code::WriteCode(At(GenerateStatsFinalCall) + 1, &*Delta, sizeof(*Delta)))
        return false;
    RoundStatsReady = true;
    return true;
}

bool CheckRoundStamps()
{
    return Code::Expect(At(StampAllDeadStore), {0x88, 0x5C, 0x24, 0x41, 0x49, 0x8B, 0xCD}, "Merker alle tot in GenerateStats") &&
           Code::Expect(At(StampEventCompare), {0x3B, 0xD1, 0x41, 0x0F, 0x95, 0xC4, 0x49, 0x8B, 0xCE}, "Routenvergleich in GenerateStats");
}

// Beide Stellen stehen direkt vor einem Aufruf: flüchtige Register und Flags sind dort frei, rsp ist 16-Byte-ausgerichtet
// (fünf push nach dem Eintritt, sub rsp,220h). Die Höhle ruft die Regel mit dem Wert des Spiels in ecx und schreibt das Ergebnis
// an dessen Stelle.
uint8_t __fastcall AllDeadForPanel(uint8_t Native)
{
    return RoundStats::PanelAllDead(Native != 0, CurrentRole() == NetRole::Client, RoundStats::FollowsHostEndHere(), RoundStats::FollowedLost);
}

uint8_t __fastcall EventStampForPanel(uint8_t Native)
{
    return RoundStats::PanelEventStamp(Native != 0, CurrentRole() == NetRole::Client, RoundStats::FollowsHostEndHere());
}

void EmitRuleCall(Code::Writer& Code, uintptr_t Rule)
{
    Code.Emit({0x48, 0x83, 0xEC, 0x20}); // sub rsp,20h
    Code.Emit({0x48, 0xB8});             // mov rax,Rule
    const uint8_t* Bytes = reinterpret_cast<const uint8_t*>(&Rule);
    Code.Emit({Bytes[0], Bytes[1], Bytes[2], Bytes[3], Bytes[4], Bytes[5], Bytes[6], Bytes[7]});
    Code.Emit({0xFF, 0xD0});             // call rax
    Code.Emit({0x48, 0x83, 0xC4, 0x20}); // add rsp,20h
}

bool ApplyRoundStamps(Code::Writer& Code)
{
    // Alle tot: bl geht in die Regel, das Ergebnis zurück in bl und den Merker, danach weiter beim Aufruf von WasFinalMission.
    uint8_t* DeadCave = Code.Here();
    Code.Emit({0x0F, 0xB6, 0xCB}); // movzx ecx,bl
    EmitRuleCall(Code, reinterpret_cast<uintptr_t>(&AllDeadForPanel));
    Code.Emit({0x88, 0xC3});                   // mov bl,al
    Code.Emit({0x88, 0x5C, 0x24, 0x41});       // mov [rsp+41h],bl
    Code.Emit({0x49, 0x8B, 0xCD});             // mov rcx,r13
    Code.Emit({0xE9});
    Code.EmitRel(At(StampAllDeadStore) + 7);
    // Event: Ergebnis des Vergleichs in die Regel, r12 ist vorher genullt (xor r12d,r12d), setne setzt nur r12b.
    uint8_t* EventCave = Code.Here();
    Code.Emit({0x3B, 0xD1});             // cmp edx,ecx
    Code.Emit({0x0F, 0x95, 0xC1});       // setne cl
    Code.Emit({0x0F, 0xB6, 0xC9});       // movzx ecx,cl
    EmitRuleCall(Code, reinterpret_cast<uintptr_t>(&EventStampForPanel));
    Code.Emit({0x44, 0x0F, 0xB6, 0xE0}); // movzx r12d,al
    Code.Emit({0xE9});
    Code.EmitRel(At(StampEventCompare) + 6);
    return !Code.Failed() && Code::WriteJump(At(StampAllDeadStore), DeadCave) && Code::WriteJump(At(StampEventCompare), EventCave);
}

bool CheckPlayerStats()
{
    return Code::Expect(At(PlayerBookGate), {0x80, 0xB8, 0x80, 0x01, 0x00, 0x00, 0x00, 0x74, 0x29}, "Koop-Sperre in IncrementGameStat") &&
           Code::Expect(At(KillBookGate), {0x80, 0xB8, 0x80, 0x01, 0x00, 0x00, 0x00, 0x74, 0x2B}, "Koop-Sperre im Kill-Pfad") &&
           Code::Expect(At(GetDayStats), {0x4C, 0x8B, 0xDC, 0x4D, 0x89, 0x4B, 0x20, 0x4D, 0x89, 0x43, 0x18}, "Werte eines Tags") &&
           Code::Expect(At(GetAllDaysStats), {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x54, 0x24, 0x10, 0x56, 0x57}, "Werte aller Tage") &&
           Code::Expect(At(GetMaxStats), {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x18}, "Höchstwerte") &&
           Code::Expect(At(GetPlayerDayStats), {0x4C, 0x89, 0x4C, 0x24, 0x20, 0x48, 0x89, 0x54, 0x24, 0x10, 0x53}, "Werte eines Tags je Spieler") &&
           Code::Expect(At(GetPlayerAllDaysStats), {0x48, 0x89, 0x5C, 0x24, 0x20, 0x55, 0x56, 0x57, 0x41, 0x54}, "Werte aller Tage je Spieler") &&
           Code::Expect(At(StatsMemoryFree), {0x48, 0x85, 0xC9, 0x74, 0x2E, 0x53, 0x48, 0x83, 0xEC, 0x20}, "FMemory::Free") &&
           ExpectBranch(At(PanelDayCall), CallRel32, GetDayStats, "Werte eines Tags in GenerateStats") &&
           ExpectBranch(At(PanelAllDaysCall), CallRel32, GetAllDaysStats, "Werte aller Tage in GenerateStats") &&
           ExpectBranch(At(PanelMaxCall), CallRel32, GetMaxStats, "Höchstwerte in GenerateStats");
}

// Liest die Höhle vor dem Buchen je Spieler, gesetzt im Takt (TickPerPlayer). Ein Byte, damit die Höhle ohne Aufruf auskommt.
volatile uint8_t BookPerPlayerFlag = 0;

struct StatArray
{
    RoundStats::Stat* Data;
    int32_t Num;
    int32_t Max;
};
using DayStatsFn = StatArray*(__fastcall*)(uintptr_t Subsystem, StatArray* Out, const void* Day, const void* Exclude);
using AllStatsFn = StatArray*(__fastcall*)(uintptr_t Subsystem, StatArray* Out, const void* Exclude);
using PlayerDayStatsFn = StatArray*(__fastcall*)(uintptr_t Subsystem, StatArray* Out, int32_t Player, const void* Day);
using PlayerAllStatsFn = StatArray*(__fastcall*)(uintptr_t Subsystem, StatArray* Out, int32_t Player);
using FreeFn = void(__fastcall*)(void*);

// Spieler der Sitzung laut PlayerArray des GameState.
int32_t SessionPlayers()
{
    const uintptr_t State = Memory::ReadPointer(CurrentWorld() + Offsets::UWorld::GameState).value_or(0);
    return State ? Memory::Read<int32_t>(State + Offsets::AGameStateBase::PlayerArray + 8).value_or(0) : 0;
}

// Eigener Spielerindex für die Übersicht, GlobalPlayer, wenn sie wie bisher die Gesamtwerte zeigt. Hat der Stand keine eigenen
// Werte (Host ohne Patch, Client ohne Stand des Hosts), bleibt es bei den Gesamtwerten statt Nullen.
std::pair<int32_t, std::optional<RoundStats::Snapshot>> PanelPlayer()
{
    const NetRole Role = CurrentRole();
    if (Role != NetRole::Host && Role != NetRole::Client)
        return {RoundStats::GlobalPlayer, std::nullopt};
    const int32_t Player = RoundStats::OwnPlayer(Role == NetRole::Host, SessionPlayers());
    auto Values = Player == RoundStats::GlobalPlayer ? std::nullopt : RoundStats::ReadLocal();
    if (!Values || !RoundStats::HasOwnValues(Values->Entries, Player))
        return {RoundStats::GlobalPlayer, std::nullopt};
    return {Player, std::move(Values)};
}

void UseOwnList(StatArray* Out, StatArray Own)
{
    if (Out && Out->Data && Out->Num > 0)
        RoundStats::UseOwnValues({Out->Data, size_t(Out->Num)}, {Own.Data, size_t(std::max(Own.Num, 0))});
    if (Own.Data)
        reinterpret_cast<FreeFn>(At(StatsMemoryFree))(Own.Data);
}

StatArray* __fastcall DayStatsForPanel(uintptr_t Subsystem, StatArray* Out, const void* Day, const void* Exclude)
{
    reinterpret_cast<DayStatsFn>(At(GetDayStats))(Subsystem, Out, Day, Exclude);
    if (const int32_t Player = PanelPlayer().first; Player != RoundStats::GlobalPlayer)
    {
        StatArray Own{};
        reinterpret_cast<PlayerDayStatsFn>(At(GetPlayerDayStats))(Subsystem, &Own, Player, Day);
        UseOwnList(Out, Own);
    }
    return Out;
}

StatArray* __fastcall AllDaysStatsForPanel(uintptr_t Subsystem, StatArray* Out, const void* Exclude)
{
    reinterpret_cast<AllStatsFn>(At(GetAllDaysStats))(Subsystem, Out, Exclude);
    if (const int32_t Player = PanelPlayer().first; Player != RoundStats::GlobalPlayer)
    {
        StatArray Own{};
        reinterpret_cast<PlayerAllStatsFn>(At(GetPlayerAllDaysStats))(Subsystem, &Own, Player);
        UseOwnList(Out, Own);
    }
    return Out;
}

StatArray* __fastcall MaxStatsForPanel(uintptr_t Subsystem, StatArray* Out, const void* Exclude)
{
    reinterpret_cast<AllStatsFn>(At(GetMaxStats))(Subsystem, Out, Exclude);
    const auto [Player, Values] = PanelPlayer();
    for (int32_t i = 0; Values && Out && Out->Data && i < Out->Num; ++i)
        if (RoundStats::PlayerStat(Out->Data[i].Type))
            Out->Data[i].Value = RoundStats::OwnMax(Values->Entries, Player, Out->Data[i].Type);
    return Out;
}

// Höhle für eine Sperre: nativ im Koop-Modus buchen wie bisher, sonst nur mit gesetztem BookPerPlayerFlag.
uint8_t* EmitBookGate(Code::Writer& Code, uintptr_t Book, uintptr_t Skip)
{
    uint8_t* Cave = Code.Here();
    Code.Emit({0x80, 0xB8, 0x80, 0x01, 0x00, 0x00, 0x00}); // cmp byte ptr [rax+180h],0
    Code.Emit({0x0F, 0x85});                               // jne Book
    Code.EmitRel(Book);
    const auto Flag = reinterpret_cast<uintptr_t>(&BookPerPlayerFlag);
    const uint8_t* Bytes = reinterpret_cast<const uint8_t*>(&Flag);
    Code.Emit({0x49, 0xBB}); // mov r11,&BookPerPlayerFlag (r11 ist nach dem vorherigen Aufruf frei)
    Code.Emit({Bytes[0], Bytes[1], Bytes[2], Bytes[3], Bytes[4], Bytes[5], Bytes[6], Bytes[7]});
    Code.Emit({0x41, 0x80, 0x3B, 0x00}); // cmp byte ptr [r11],0
    Code.Emit({0x0F, 0x84});             // je Skip
    Code.EmitRel(Skip);
    Code.Emit({0xE9}); // jmp Book
    Code.EmitRel(Book);
    return Cave;
}

bool RedirectCall(Code::Writer& Code, uintptr_t Site, uintptr_t Target)
{
    // Der CALL bleibt, nur sein Ziel ändert sich. So stimmt die Rücksprungadresse.
    uint8_t* Stub = Code.EmitAbsoluteJump(Target);
    const auto Delta = Code::Rel32(At(Site) + 5, reinterpret_cast<uintptr_t>(Stub));
    return !Code.Failed() && Delta && Code::WriteCode(At(Site) + 1, &*Delta, sizeof(*Delta));
}

bool ApplyPlayerStats(Code::Writer& Code)
{
    uint8_t* PlayerCave = EmitBookGate(Code, At(PlayerBookGateBook), At(PlayerBookGateSkip));
    uint8_t* KillCave = EmitBookGate(Code, At(KillBookGateBook), At(KillBookGateSkip));
    return !Code.Failed() && RedirectCall(Code, PanelDayCall, reinterpret_cast<uintptr_t>(&DayStatsForPanel)) &&
           RedirectCall(Code, PanelAllDaysCall, reinterpret_cast<uintptr_t>(&AllDaysStatsForPanel)) &&
           RedirectCall(Code, PanelMaxCall, reinterpret_cast<uintptr_t>(&MaxStatsForPanel)) &&
           Code::WriteJump(At(PlayerBookGate), PlayerCave) && Code::WriteJump(At(KillBookGate), KillCave);
}

// TickMap braucht keine der Stellen.
constexpr uintptr_t PanelTickOptional[] = {StatIncrement, StatFind, PlayerFindOrAdd, IncrementImpl, IncrementPlayer, GetGameStatImpl, RoundChanged, RoundChangedThunk, WasFinalMission, GenerateStats, GenerateStatsFinalCall, StampAllDeadStore, StampEventCompare,
                                           PlayerBookGate, KillBookGate, GetDayStats, GetAllDaysStats, GetMaxStats, GetPlayerDayStats, GetPlayerAllDaysStats, PanelDayCall, PanelAllDaysCall, PanelMaxCall, StatsMemoryFree};
// Je Patch die benutzten Adressen der Signaturtabelle, erzeugt von tools/patch_signatures.py sites.
constexpr uintptr_t RoundStatsSites[] = {RoundChangedThunk, PlayerFindOrAdd, StatFind, GetGameStatImpl, IncrementImpl, IncrementPlayer, StatIncrement, RoundChanged, WasFinalMission, GenerateStats, GenerateStatsFinalCall};
constexpr uintptr_t RoundStampsSites[] = {WasFinalMission, GenerateStats, StampAllDeadStore, StampEventCompare};
constexpr uintptr_t PlayerStatsSites[] = {PlayerBookGate, KillBookGate, GetDayStats, GetAllDaysStats, GetMaxStats, GetPlayerDayStats, GetPlayerAllDaysStats, PanelDayCall, PanelAllDaysCall, PanelMaxCall, StatsMemoryFree};
// Stehen in der Liste Map (MapPatches.cpp), hier nur für die Werkzeuge der Signaturtabelle.
const Patch List[] = {
    {"Werte der Rundenübersicht vom Host", &CheckRoundStats, &ApplyRoundStats, RoundStatsSites},
    {"Tagesstempel der Rundenübersicht beim Client", &CheckRoundStamps, &ApplyRoundStamps, RoundStampsSites},
    {"Eigene Werte je Spieler in der Rundenübersicht", &CheckPlayerStats, &ApplyPlayerStats, PlayerStatsSites},
};
}

Patch RoundStatsPatch()
{
    return List[0];
}

Patch RoundStampsPatch()
{
    return List[1];
}

Patch PlayerStatsPatch()
{
    return List[2];
}

void TickPlayerStats(NetRole Role)
{
    const bool Book = RoundStats::BookPerPlayer(Role == NetRole::Host, Role == NetRole::Host && RemoteP2Bound());
    if (Book != (BookPerPlayerFlag != 0))
        Core::Log::Info("Rundenwerte: Werte je Spieler {}", Book ? "werden gebucht" : "aus");
    BookPerPlayerFlag = Book ? 1 : 0;
}

std::span<const uintptr_t> RoundStatsTickOptionalSites()
{
    return PanelTickOptional;
}
}

namespace Game::RoundStats
{
namespace
{
using namespace Game::Patches;
using IncrementFn = int64_t(__fastcall*)(uintptr_t Container, uint8_t Type, uint64_t Day, int64_t Increment);
using FindFn = uintptr_t(__fastcall*)(uintptr_t Container, uint8_t Type, uint64_t Day);
using PlayerFn = uintptr_t(__fastcall*)(uintptr_t Map, int32_t Player, const int32_t* Key);

constexpr Reflection::FieldSpec CurrentGameData{"/Script/DDSurvivors", "DDGameStatsSubsystem", "CurrentGameData", "StructProperty", 0xC8};
constexpr uintptr_t FGameStatValue = 8;

Objects::Ref Held; // nur Game Thread

// CurrentGameData des Subsystems; TimeIdentifier ist sein erstes Feld, der Gesamtcontainer folgt direkt dahinter, der Container je
// Spieler mit 0x50 Byte Abstand.
uintptr_t GameData()
{
    if (!RoundStatsReady)
        return 0;
    if (!Objects::IsLive(Held))
    {
        const uintptr_t Found = Objects::FindInstance("DDGameStatsSubsystem");
        Held = Found ? Objects::RefTo(Found) : Objects::Ref{};
    }
    const auto Field = Reflection::Property(CurrentGameData);
    return Held.Object && Field ? Held.Object + Field->Offset : 0;
}

uintptr_t GlobalContainer(uintptr_t Data)
{
    return Data ? Data + CurrentGameData.Size : 0;
}

std::optional<SetHeader> ReadHeader(uintptr_t Address)
{
    SetHeader Set{};
    if (!Address || !Memory::ReadBytes(Address, &Set, sizeof(Set)) || !Plausible(Set))
        return std::nullopt;
    return Set;
}

// Belegte Elemente eines Sets, je Element Stride Byte; Bits liegen inline oder im zweiten Speicher.
bool ReadElements(const SetHeader& Set, size_t Stride, std::vector<uint8_t>& Data, std::vector<uint32_t>& Bits)
{
    const size_t Words = (size_t(Set.Num) + 31) / 32;
    Data.resize(size_t(Set.Num) * Stride);
    Bits.assign(Set.InlineBits, Set.InlineBits + 4);
    if (Set.SecondaryBits)
    {
        Bits.resize(Words);
        if (Words && !Memory::ReadBytes(Set.SecondaryBits, Bits.data(), Words * sizeof(uint32_t)))
            return false;
    }
    return !Set.Num || Memory::ReadBytes(Set.Data, Data.data(), Data.size());
}

bool ReadContainer(const SetHeader& Set, int32_t Player, std::vector<Entry>& Out)
{
    std::vector<uint8_t> Data;
    std::vector<uint32_t> Bits;
    if (!ReadElements(Set, StatElementSize, Data, Bits))
        return false;
    for (int32_t Index = 0; Index < Set.Num; ++Index)
        if (Allocated(Bits.data(), Bits.size(), Index))
            Out.push_back(DecodeStatElement(Data.data() + size_t(Index) * StatElementSize, Player));
    return true;
}

uint64_t PackDay(int32_t Day, int32_t SubMission)
{
    return uint64_t(uint32_t(Day)) | uint64_t(uint32_t(SubMission)) << 32;
}
}

std::optional<Snapshot> ReadLocal()
{
    const uintptr_t Data = GameData();
    const uintptr_t Global = GlobalContainer(Data);
    const std::optional<uint64_t> Time = Data ? Memory::Read<uint64_t>(Data) : std::optional<uint64_t>{};
    const auto GlobalSet = ReadHeader(Global);
    const auto PlayerSet = ReadHeader(Global ? Global + sizeof(SetHeader) : 0);
    if (!Time || !GlobalSet || !PlayerSet)
        return std::nullopt;
    Snapshot Value{static_cast<int32_t>(uint32_t(*Time)), static_cast<int32_t>(uint32_t(*Time >> 32))};
    if (!ReadContainer(*GlobalSet, GlobalPlayer, Value.Entries))
        return std::nullopt;
    std::vector<uint8_t> Elements;
    std::vector<uint32_t> Bits;
    if (!ReadElements(*PlayerSet, PlayerElementSize, Elements, Bits))
        return std::nullopt;
    for (int32_t Index = 0; Index < PlayerSet->Num; ++Index)
    {
        if (!Allocated(Bits.data(), Bits.size(), Index))
            continue;
        const uint8_t* Element = Elements.data() + size_t(Index) * PlayerElementSize;
        int32_t Player = 0;
        SetHeader Inner{};
        std::memcpy(&Player, Element, sizeof(Player));
        std::memcpy(&Inner, Element + PlayerContainerOffset, sizeof(Inner));
        if (Player < 0 || Player > MaxPlayer || !Plausible(Inner) || !ReadContainer(Inner, Player, Value.Entries))
            return std::nullopt;
    }
    return Value;
}

std::optional<size_t> ApplyHost(const Snapshot& Host)
{
    auto Local = ReadLocal();
    if (Local && StaleRun(*Local, Host.Day, Host.SubMission))
    {
        // Wie beim Host zu Beginn eines Runs: leert CurrentGameData, beide Container und das Siegflag.
        static const uintptr_t RunStarted = Reflection::Function("/Script/DDSurvivors", "DDGameStatsSubsystem", "OnRunStarted");
        if (!RunStarted)
            return std::nullopt;
        Core::Log::Info("Rundenwerte: eigener Stand bis Tag {}.{} stammt aus einem früheren Run, Subsystem zurückgesetzt", Local->Day,
                        Local->SubMission);
        Objects::ProcessEvent(Held.Object, RunStarted, nullptr);
        Local = ReadLocal();
    }
    const uintptr_t Data = GameData();
    const uintptr_t Global = GlobalContainer(Data);
    if (!Local || !Global || !ValidTime(Host.Day, Host.SubMission))
        return std::nullopt;
    const auto Increment = reinterpret_cast<IncrementFn>(At(StatIncrement));
    const auto Find = reinterpret_cast<FindFn>(At(StatFind));
    const auto PlayerContainer = reinterpret_cast<PlayerFn>(At(PlayerFindOrAdd));
    if (!Increment || !Find || !PlayerContainer)
        return std::nullopt;
    const uint64_t Time = PackDay(Host.Day, Host.SubMission);
    if (!Memory::WriteBytes(Data, &Time, sizeof(Time)))
        return std::nullopt;
    size_t Written = 0;
    for (const Entry& Value : PlanWrites(Local->Entries, Host.Entries))
    {
        const uintptr_t Container = Value.Player == GlobalPlayer ? Global : PlayerContainer(Global + sizeof(SetHeader), Value.Player, &Value.Player);
        if (!Container)
            continue;
        // Mit 0 erhöhen legt einen fehlenden Eintrag an und ändert keinen vorhandenen, danach steht der Wert des Hosts im Eintrag.
        Increment(Container, Value.Type, PackDay(Value.Day, Value.SubMission), 0);
        const uintptr_t Stat = Find(Container, Value.Type, PackDay(Value.Day, Value.SubMission));
        if (Stat && Memory::WriteBytes(Stat + FGameStatValue, &Value.Value, sizeof(Value.Value)))
            ++Written;
    }
    return Written;
}

void HoldForRoundChange(const Snapshot* Host)
{
    HeldHost = Host;
}

void NoteRunEnded(uintptr_t World)
{
    RunEndedWorld = World;
}

void NoteRoundEndFollowed(bool HostLost)
{
    const uintptr_t World = Game::Patches::CurrentWorld();
    FollowedWorld = World ? Objects::RefTo(World) : Objects::Ref{};
    FollowedLost = HostLost;
}

int TakeReapplied()
{
    return std::exchange(Reapplied, 0);
}
}
