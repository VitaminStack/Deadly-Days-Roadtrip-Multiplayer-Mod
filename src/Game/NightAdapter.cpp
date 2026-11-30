// coop-nacht-fehlt, siehe NightAdapter.h. Kein Hook: Der Host liest den Zustand über die nativen Funktionen der NightModeComponent,
// der Client ruft TriggerNightModeTransition seines aktiven Controllers auf, wie es beim Host der Ladeablauf tut.
#include "Game/NightAdapter.h"

#include <windows.h>

#include <cstring>

#include "Core/Dispatcher.h"
#include "Core/Log.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchRuntime.h"
#include "Game/Reflection.h"

namespace Game
{
namespace
{
constexpr std::string_view Package = "/Script/DDSurvivors";
constexpr ULONGLONG ReadEveryMs = 250;

bool Ready(NetRole Role)
{
    return Core::GameThread().IsDrainThread() && Patches::CurrentState() == Patches::State::Active && Patches::CurrentRole() == Role;
}

// Mission der aktuellen Welt: GameState (DDMissionGameState), Tag und NightModeComponent. Leer außerhalb einer Mission.
struct Mission
{
    uintptr_t Night = 0;
    int32_t Day = 0;
};

std::optional<Mission> CurrentMission()
{
    static const auto NightField = Reflection::Property({Package, "DDMissionGameState", "NightMode", "ObjectProperty", 8});
    static const auto DayField = Reflection::Property({Package, "DDMissionGameState", "DayNum", "IntProperty", 4});
    const uintptr_t World = Patches::CurrentWorld();
    const uintptr_t State = World ? Memory::ReadPointer(World + Offsets::UWorld::GameState).value_or(0) : 0;
    if (!NightField || !DayField || !State || !Objects::IsA(State, "DDMissionGameState"))
        return std::nullopt;
    const uintptr_t Night = Memory::ReadPointer(State + NightField->Offset).value_or(0);
    const auto Day = Memory::Read<int32_t>(State + DayField->Offset);
    if (!Night || !Day)
        return std::nullopt;
    return Mission{Night, *Day};
}

// Native Felder hinter den reflektierten der Komponente (docs/OFFSETS.md). Nur nutzen, wenn die Klasse groß genug ist.
bool NativeFieldsFit(uintptr_t Night)
{
    const uintptr_t Class = Memory::ReadPointer(Night + Offsets::UObject::Class).value_or(0);
    const int32_t Size = Class ? Memory::Read<int32_t>(Class + Offsets::UStruct::PropertiesSize).value_or(0) : 0;
    return Size >= static_cast<int32_t>(Offsets::UNightModeComponent::NativeEnd);
}

// Rückgabe einer Getter-Funktion ohne Parameter (bool oder float). Der Puffer ist größer, falls die Funktion mehr schreibt.
template <typename T>
std::optional<T> CallGetter(uintptr_t Object, std::string_view Name)
{
    const uintptr_t Function = Reflection::Function(Package, "NightModeComponent", Name);
    if (!Function)
        return std::nullopt;
    alignas(16) uint8_t Result[16]{};
    Objects::ProcessEvent(Object, Function, Result);
    T Value{};
    std::memcpy(&Value, Result, sizeof(T));
    return Value;
}

std::optional<NightPhase> PhaseOf(uintptr_t Night)
{
    const auto Active = CallGetter<bool>(Night, "GetIsNightModeActive");
    const auto Transition = CallGetter<bool>(Night, "GetIsTransitioningToNight");
    if (!Active || !Transition)
        return std::nullopt;
    return *Active ? NightPhase::Night : *Transition ? NightPhase::Transition : NightPhase::Day;
}

// Aufruf von KismetSystemLibrary::K2_GetTimerRemainingTimeHandle, erst nach vollständiger Auflösung gemerkt. Schlägt die Suche fehl,
// sucht der nächste Aufruf neu, statt den Host für die ganze Sitzung ohne Restzeit zu lassen.
struct TimerCall
{
    uintptr_t Library = 0;
    uintptr_t Function = 0;
    int32_t Handle = 0;
    int32_t Return = 0;
};

std::optional<TimerCall> ResolveTimerCall()
{
    static std::optional<TimerCall> Resolved;
    static bool Reported = false;
    if (Resolved)
        return Resolved;
    TimerCall Call;
    Call.Library = Objects::FindNamed("Default__KismetSystemLibrary");
    Call.Function = Reflection::Function("/Script/Engine", "KismetSystemLibrary", "K2_GetTimerRemainingTimeHandle");
    std::optional<Reflection::Field> Handle, Return;
    if (Call.Function)
    {
        Handle = Reflection::Parameter(Call.Function, {"", "", "Handle", "StructProperty", 8});
        Return = Reflection::Parameter(Call.Function, {"", "", "ReturnValue", "FloatProperty", 4});
    }
    if (!Call.Library || !Handle || !Return || Handle->Offset + 8 > 32 || Return->Offset + 4 > 32)
    {
        if (!Reported)
        {
            Reported = true;
            Core::Log::Warn("Nacht: K2_GetTimerRemainingTimeHandle nicht aufrufbar (Bibliothek {}, Funktion {}, Handle {}, Rückgabe {}), neuer "
                            "Versuch beim nächsten Lesen",
                            Call.Library != 0, Call.Function != 0, Handle ? Handle->Offset : -1, Return ? Return->Offset : -1);
        }
        return std::nullopt;
    }
    Call.Handle = Handle->Offset;
    Call.Return = Return->Offset;
    Resolved = Call;
    return Resolved;
}

// Restzeit des Zeitgebers, den TriggerNightModeTransition an der Komponente stellt (KismetSystemLibrary, Weltkontext Komponente).
std::optional<float> TransitionRemaining(uintptr_t Night)
{
    const auto Call = ResolveTimerCall();
    if (!Call || !NativeFieldsFit(Night))
        return std::nullopt;
    const auto Timer = Memory::Read<uint64_t>(Night + Offsets::UNightModeComponent::TransitionTimer);
    if (!Timer)
        return std::nullopt;
    alignas(16) uint8_t Params[32]{};
    std::memcpy(Params, &Night, sizeof(Night)); // WorldContextObject zuerst
    std::memcpy(Params + Call->Handle, &*Timer, sizeof(uint64_t));
    Objects::ProcessEvent(Call->Library, Call->Function, Params);
    float Seconds = -1;
    std::memcpy(&Seconds, Params + Call->Return, sizeof(Seconds));
    return Seconds;
}

// ---- Host ----
uintptr_t HostWorld = 0;
std::optional<NightView> HostView;
ULONGLONG NextRead = 0;
bool ReportedTimer = false;

// ---- Client ----
uintptr_t ClientWorld = 0;
bool ReportedStart = false, ReportedFields = false;
}

std::optional<NightView> ReadHostNight()
{
    if (!Ready(NetRole::Host))
        return std::nullopt;
    const uintptr_t World = Patches::CurrentWorld();
    if (World != HostWorld)
    {
        HostWorld = World;
        HostView.reset();
        NextRead = 0;
    }
    const ULONGLONG Now = GetTickCount64();
    if (Now < NextRead)
        return HostView;
    NextRead = Now + ReadEveryMs;
    const auto Current = CurrentMission();
    const auto Phase = Current ? PhaseOf(Current->Night) : std::nullopt;
    if (!Phase)
        return HostView = std::nullopt;
    NightView View{Current->Day, *Phase, 0, 0};
    if (*Phase != NightPhase::Day)
    {
        // Im Übergang und in der Nacht ist die Startzeit schon berechnet und gecacht, der Aufruf ändert nichts.
        View.StartSeconds = CallGetter<float>(Current->Night, "GetNightStartAfterSeconds").value_or(-1);
        if (*Phase == NightPhase::Transition)
        {
            const auto Remaining = TransitionRemaining(Current->Night);
            View.Remaining = Remaining.value_or(-1);
        }
    }
    if (!NightViewValid(View))
    {
        if (!ReportedTimer)
        {
            ReportedTimer = true;
            Core::Log::Warn("Nacht Host: Stand nicht lesbar (Phase {}, Rest {}, Start {}), der Client bekommt keinen", static_cast<int>(View.Phase),
                            View.Remaining, View.StartSeconds);
        }
        return HostView = std::nullopt;
    }
    if (!HostView || HostView->Phase != View.Phase || HostView->Day != View.Day)
        Core::Log::Info("Nacht Host: Tag {}, Phase {}, Rest {:.1f} s, Start nach {:.0f} s", View.Day, static_cast<int>(View.Phase), View.Remaining,
                        View.StartSeconds);
    return HostView = View;
}

void ApplyHostNight(const NightView& View)
{
    if (!Ready(NetRole::Client))
        return;
    const uintptr_t World = Patches::CurrentWorld();
    if (World != ClientWorld)
    {
        ClientWorld = World;
        ReportedStart = false;
    }
    const auto Current = CurrentMission();
    const auto Phase = Current ? PhaseOf(Current->Night) : std::nullopt;
    if (!Phase || Current->Day != View.Day)
        return; // noch keine Mission oder ein Stand der alten Welt: Der Host wiederholt den Stand.
    const float LocalRemaining = *Phase == NightPhase::Transition ? TransitionRemaining(Current->Night).value_or(-1) : -1;
    const NightStep Step = ClientNightStep(View, Current->Day, *Phase, LocalRemaining);
    if (Step.Action == NightAction::None)
        return;
    static const auto ControllerField = Reflection::Property({Package, "NightModeComponent", "ActiveNightController", "ObjectProperty", 8});
    const uintptr_t Controller = ControllerField ? Memory::ReadPointer(Current->Night + ControllerField->Offset).value_or(0) : 0;
    if (!Controller)
        return;
    if (Step.Action == NightAction::Stop || Step.Action == NightAction::Restart)
    {
        const uintptr_t Stop = Reflection::Function(Package, "ManualNightController", "StopNightMode");
        if (!Stop)
            return;
        alignas(16) uint8_t Params[16]{};
        Objects::ProcessEvent(Controller, Stop, Params);
        if (Step.Action == NightAction::Stop)
        {
            Core::Log::Info("Nacht Client: Host hat Tag, eigene Nacht beendet (Tag {})", View.Day);
            return;
        }
        Core::Log::Info("Nacht Client: eigener Übergang wich ab (Rest {:.1f} s, Host Phase {} Rest {:.1f} s), neu gestellt", LocalRemaining,
                        static_cast<int>(View.Phase), View.Remaining);
    }
    const uintptr_t Trigger = Reflection::Function(Package, "ManualNightController", "TriggerNightModeTransition");
    if (!Trigger)
        return;
    if (!NativeFieldsFit(Current->Night))
    {
        if (!ReportedFields)
        {
            ReportedFields = true;
            Core::Log::Warn("Nacht Client: NightModeComponent hat ein anderes Layout, keine Nacht beim Client");
        }
        return;
    }
    // Der Übergang stellt seinen Zeitgeber auf GetNightStartAfterSeconds, das den Cache zurückgibt, wenn er gesetzt ist. Für den
    // Start steht dort die Restzeit des Hosts, danach seine Startzeit; die liest der Beginn der Nacht für NightmodeStartedSeconds.
    const uintptr_t Cache = Current->Night + Offsets::UNightModeComponent::StartSecondsCache;
    const float Start = View.StartSeconds > 0 ? View.StartSeconds : -1.0f;
    Memory::WriteBytes(Cache, &Step.Delay, sizeof(Step.Delay));
    alignas(16) uint8_t Params[16]{};
    Objects::ProcessEvent(Controller, Trigger, Params);
    Memory::WriteBytes(Cache, &Start, sizeof(Start));
    const auto After = PhaseOf(Current->Night);
    if (After && *After != NightPhase::Day)
    {
        Core::Log::Info("Nacht Client: Übergang gestartet, Nacht in {:.1f} s (Host Phase {}, Tag {}, Start nach {:.0f} s)", Step.Delay,
                        static_cast<int>(View.Phase), View.Day, View.StartSeconds);
        return;
    }
    if (!ReportedStart)
    {
        ReportedStart = true;
        Core::Log::Warn("Nacht Client: Übergang nicht gestartet (Controller gesperrt oder nicht aktiv), Tag {}", View.Day);
    }
}
}
