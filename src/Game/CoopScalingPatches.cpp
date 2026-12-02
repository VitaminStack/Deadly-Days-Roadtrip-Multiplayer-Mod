// coop-schwierigkeit: Schwierigkeit nach Spielerzahl beim Host (CoopScalingPolicy.h, docs/themen/GEGNER_UND_BOSSE.md).
// Ein Hook an UDDBlueprintFunctions::GetSharedPlayerCount ersetzt den Wert nur an den Aufrufstellen der Gefahrstufe und der
// XP-Schwelle, erkannt an der Rücksprungadresse. Loot und Inventarraster rufen dieselbe Funktion und behalten den Wert des Spiels.
// Den Aufschlag ab drei Spielern setzt der Tick über die native ThreatLevel.AddAdditionalModifier, die auch die Neuberechnung
// einplant, sobald sich die Spielerzahl ändert. Am Tagesende bucht das Spiel „Max. Gefahrenlevel“ aus der aktuellen Stufe; der Host
// gibt dort das Maximum des Tages, damit ein Abgang kurz vor Schluss den Wert nicht senkt.
#include <windows.h>

#include <array>
#include <atomic>
#include <intrin.h>

#include "Core/Hooks.h"
#include "Game/CodeCave.h"
#include "Core/Log.h"
#include "Game/CoopScalingPolicy.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchRuntime.h"
#include "Game/Reflection.h"
#include "Game/RemotePlayers.h"
#include "Game/ThreatAdapter.h"

namespace Game
{
namespace
{
using namespace CoopScaling;

constexpr uintptr_t GetSharedPlayerCount = 0x5B15D30; // UDDBlueprintFunctions, hinter dem exec-Thunk
// Aufrufstellen `call GetSharedPlayerCount`, der Rücksprung liegt 5 Byte dahinter.
constexpr uintptr_t ThreatPlayerCount = 0x59261DE; // UThreatLevel-Rechnung, Levelanteil mal N^0,4975
constexpr uintptr_t XpLevelUpCheck = 0x5835B6B;    // Level-System: XP-Schwelle beim Aufstieg
constexpr uintptr_t XpLevelUpNext = 0x5835BBE;     // dieselbe Schleife, nächstes Level
constexpr uintptr_t XpRequired = 0x584763C;        // benötigte XP je Level (GetExperiencePercentage)
constexpr uintptr_t XpSubtract = 0x584AFB9;        // XP nach dem Aufstieg abziehen
constexpr size_t CallCount = 5;
constexpr std::array<uintptr_t, CallCount> Calls = {ThreatPlayerCount, XpLevelUpCheck, XpLevelUpNext, XpRequired, XpSubtract};
constexpr std::array<Site, CallCount> Kinds = {Site::Threat, Site::Xp, Site::Xp, Site::Xp, Site::Xp};
constexpr std::array<const char*, CallCount> Names = {"Gefahrstufe", "XP-Aufstieg", "XP-Aufstieg weiter", "XP-Anzeige", "XP-Abzug"};
constexpr std::string_view Package = "/Script/DDSurvivors";
constexpr ULONGLONG SettleMs = 1000; // nach AddAdditionalModifier: Neuberechnung abwarten, bevor die Stufe wieder zählt

using SharedFn = int32_t(__fastcall*)(uintptr_t);
SharedFn OriginalShared = nullptr;
std::array<uintptr_t, CallCount> Returns{};
std::atomic<int32_t> HeldCount = 1;
std::array<std::atomic<int32_t>, CallCount> LastValue{};

int32_t __fastcall SharedHook(uintptr_t WorldContext)
{
    const int32_t Native = OriginalShared(WorldContext);
    const uintptr_t Return = reinterpret_cast<uintptr_t>(_ReturnAddress());
    for (size_t Index = 0; Index < CallCount; ++Index)
    {
        if (Return != Returns[Index])
            continue;
        const int32_t Value = SharedPlayerCount(Kinds[Index], Patches::CurrentRole(), HeldCount.load(), Native);
        if (LastValue[Index].exchange(Value) != Value)
            Core::Log::Info("Koop-Schwierigkeit: {} rechnet mit {} (Spiel {})", Names[Index], Value, Native);
        return Value;
    }
    return Native;
}

bool CheckShared()
{
    // Die Stellen hier ausgeschrieben, damit tools/patch_signatures.py sites sie dem Patch zuordnet; Reihenfolge wie Calls.
    constexpr uintptr_t Checked[] = {ThreatPlayerCount, XpLevelUpCheck, XpLevelUpNext, XpRequired, XpSubtract};
    static_assert(std::size(Checked) == CallCount);
    bool Ok = Code::Expect(Patches::At(GetSharedPlayerCount), {0x48, 0x83, 0xEC, 0x28, 0x48, 0x85, 0xC9, 0x74}, "GetSharedPlayerCount");
    for (size_t Index = 0; Index < CallCount; ++Index)
        Ok = Calls[Index] == Checked[Index] &&
             Patches::ExpectBranch(Patches::At(Checked[Index]), Patches::CallRel32, GetSharedPlayerCount, Names[Index]) && Ok;
    return Ok;
}

bool ApplyShared(Code::Writer&)
{
    for (size_t Index = 0; Index < CallCount; ++Index)
        Returns[Index] = Patches::At(Calls[Index], 5);
    return Core::Hooks::Install(reinterpret_cast<void*>(Patches::At(GetSharedPlayerCount)), reinterpret_cast<void*>(&SharedHook),
                                reinterpret_cast<void**>(&OriginalShared));
}

constexpr uintptr_t SharedSites[] = {GetSharedPlayerCount, ThreatPlayerCount, XpLevelUpCheck, XpLevelUpNext, XpRequired, XpSubtract};

// ---- Max. Gefahrenlevel des Tages ----
constexpr uintptr_t GetCurrentThreatLevelImpl = 0x592C9B0; // UThreatLevel::GetCurrentThreatLevel
constexpr uintptr_t DayEndThreatCall = 0x5909151;          // Tagesend-Buchung der Stats (StopTracking): Stufe für MaxThreatLevel
using ThreatFn = int32_t(__fastcall*)(uintptr_t);
std::atomic<uintptr_t> DayComponent = 0; // Komponente, zu der DayMax gehört
std::atomic<int32_t> DayMax = 0;

int32_t __fastcall DayEndThreatHook(uintptr_t Component)
{
    const int32_t Current = reinterpret_cast<ThreatFn>(Patches::At(GetCurrentThreatLevelImpl))(Component);
    const int32_t Value = DayEndThreat(Patches::CurrentRole(), Current, Component && Component == DayComponent.load(), DayMax.load());
    if (Value != Current)
        Core::Log::Info("Koop-Schwierigkeit: Max. Gefahrenlevel des Tages {} statt Stufe {} am Tagesende", Value, Current);
    return Value;
}

bool CheckDayEnd()
{
    return Patches::ExpectBranch(Patches::At(DayEndThreatCall), Patches::CallRel32, GetCurrentThreatLevelImpl, "Stufe der Tagesend-Buchung");
}

bool ApplyDayEnd(Code::Writer& Code)
{
    // Der CALL bleibt, nur sein Ziel ändert sich. So stimmt die Rücksprungadresse.
    uint8_t* Stub = Code.EmitAbsoluteJump(reinterpret_cast<uintptr_t>(&DayEndThreatHook));
    const auto Delta = Code::Rel32(Patches::At(DayEndThreatCall, 5), reinterpret_cast<uintptr_t>(Stub));
    return !Code.Failed() && Delta && Code::WriteCode(Patches::At(DayEndThreatCall, 1), &*Delta, sizeof(*Delta));
}

constexpr uintptr_t DayEndSites[] = {DayEndThreatCall, GetCurrentThreatLevelImpl};
const Patches::Patch List[] = {
    {"Koop-Schwierigkeit: Spielerzahl für Gefahrstufe und XP-Schwelle", CheckShared, ApplyShared, SharedSites},
    {"Koop-Schwierigkeit: Max. Gefahrenlevel als Tagesmaximum", CheckDayEnd, ApplyDayEnd, DayEndSites},
};

// ---- Aufschlag (nur Host, Game Thread) ----
PlayerHold Hold;
uintptr_t SurchargeComponent = 0;
int32_t Surcharge = 0, SurchargePlayers = 1;
ULONGLONG SettleUntil = 0;
bool ReportedLayout = false;

struct ModifierParams
{
    uintptr_t Key;
    int32_t Value;
    int32_t Pad;
};

// Setzt den Wert der Mod in ThreatLevel.AdditionalModifiers (Schlüssel: die Komponente selbst) und plant die Neuberechnung ein.
bool SetModifier(uintptr_t Component, int32_t Value)
{
    const uintptr_t Function = Reflection::Function(Package, "ThreatLevel", "AddAdditionalModifier");
    const int32_t Size = Function ? Memory::Read<int32_t>(Function + Offsets::UStruct::PropertiesSize).value_or(0) : 0;
    if (Size < 12 || Size > static_cast<int32_t>(sizeof(ModifierParams)))
    {
        if (!ReportedLayout)
        {
            ReportedLayout = true;
            Core::Log::Warn("Koop-Schwierigkeit: ThreatLevel.AddAdditionalModifier fehlt oder hat ein anderes Layout ({} Byte), Gefahrstufe bleibt", Size);
        }
        return false;
    }
    ModifierParams Params{Component, Value, 0};
    Objects::ProcessEvent(Component, Function, &Params);
    return true;
}

// Remote-Spieler mit eigener Figur: Controller mit Pawn.
int32_t RemotesWithFigure()
{
    static const auto Pawn = Reflection::Property({"/Script/Engine", "Controller", "Pawn", "ObjectProperty", 8});
    int32_t Count = 0;
    for (const uintptr_t Controller : RemoteControllers())
        if (Pawn && Memory::ReadPointer(Controller + Pawn->Offset).value_or(0))
            ++Count;
    return Count;
}

void TickSurcharge(int32_t Players)
{
    const uintptr_t Component = HostThreatComponent();
    if (Component != SurchargeComponent)
    {
        // Neue Welt: Die Komponente kennt den Wert der Mod nicht. Ihre Stufe kann noch mit einer alten Spielerzahl gerechnet sein,
        // darum zu zweit oder mehr einmal neu rechnen lassen. Solo bleibt die Komponente unberührt.
        SurchargeComponent = Component;
        Surcharge = 0;
        SurchargePlayers = 1;
        SettleUntil = 0;
    }
    const auto Level = ReadHostThreatLevel();
    if (Component && Level)
    {
        if (DayComponent.exchange(Component) != Component)
            DayMax = *Level;
        else if (*Level > DayMax.load())
            DayMax = *Level;
    }
    const ULONGLONG Now = GetTickCount64();
    if (!Component || !Level || Now < SettleUntil)
        return;
    // shortcut: Die Stufe ohne Aufschlag ist Stufe minus Aufschlag. Verrechnet das Spiel AdditionalModifiers mit einem Faktor, ist der
    // Aufschlag nur ungefähr +10 %; genauer wäre eine eigene Messung des Grundwerts, falls sich das im Spiel als zu ungenau zeigt.
    const int32_t Target = ThreatSurcharge(*Level - Surcharge, Players);
    if (Target == Surcharge && Players == SurchargePlayers)
        return;
    if (!SetModifier(Component, Target))
        return;
    Core::Log::Info("Koop-Schwierigkeit: {} Spieler, Gefahrstufe {} mit Aufschlag {} (vorher {}), wird neu berechnet", Players,
                    *Level - Surcharge, Target, Surcharge);
    Surcharge = Target;
    SurchargePlayers = Players;
    SettleUntil = Now + SettleMs;
}
}

namespace Patches
{
Patch CoopScalingPatch()
{
    return List[0];
}

Patch DayEndThreatPatch()
{
    return List[1];
}

void TickCoopScaling(NetRole Role, bool Second)
{
    if (Role != NetRole::Host)
    {
        Hold = {};
        HeldCount = 1;
        return;
    }
    if (!Second)
        return;
    const int32_t Seen = 1 + RemotesWithFigure();
    const int32_t Players = HeldPlayers(Hold, Seen, GetTickCount64());
    if (HeldCount.exchange(Players) != Players)
        Core::Log::Info("Koop-Schwierigkeit: Spielerzahl {} (gesehen {})", Players, Seen);
    TickSurcharge(Players);
}
}
}
