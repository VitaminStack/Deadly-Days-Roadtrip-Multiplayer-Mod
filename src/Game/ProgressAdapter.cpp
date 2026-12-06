#include "Game/ProgressAdapter.h"

#include <algorithm>
#include <cmath>
#include <chrono>
#include <optional>
#include <string>
#include <vector>
#include "Core/Dispatcher.h"
#include "Core/Log.h"
#include "Game/GameThread.h"
#include "Game/Memory.h"
#include "Game/NetworkObjects.h"
#include "Game/NetworkObjectsPolicy.h"
#include "Game/ObjectSweepPolicy.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchRuntime.h"
#include "Game/ProgressPolicy.h"
#include "Game/Reflection.h"
#include "Game/RemoteP2Policy.h"

#ifdef DDCOOP_WITH_SDK
#pragma warning(push, 0)
#include <SDK/DDSurvivors_classes.hpp>
#include <SDK/WP_PlayerOverlay_classes.hpp>
#pragma warning(pop)
static_assert(offsetof(SDK::ADDMissionGameState, DayNum) == 0x390);
static_assert(offsetof(SDK::ADDMissionGameState, LevelSystem) == 0x3B8);
static_assert(offsetof(SDK::UDDWidgetController, PlayerState) == 0x30);
static_assert(offsetof(SDK::UWP_PlayerOverlay_C, OverlayWidgetController) == 0x418);
static_assert(offsetof(SDK::UWP_PlayerOverlay_C, ExperienceProgressBar) == 0x3D0);
static_assert(offsetof(SDK::UWP_PlayerOverlay_C, ExperienceProgress) == 0x3E8);
static_assert(offsetof(SDK::UWP_PlayerOverlay_C, TargetExpProgress) == 0x3F0);
#endif

namespace Game
{
namespace
{
// Native UFunctions bleiben mit ihren Klassen geladen; keine Blueprint-Funktionszeiger ueber Reisen cachen.
uintptr_t NativeFunction(const char* Name, const char* Owner, uintptr_t& Cached)
{
    if (!Cached)
        Cached = Objects::FindObject(Name, Owner);
    return Cached;
}
uint64_t Lifetime(uintptr_t Object)
{
    const auto Index = Memory::Read<int32_t>(Object + 0xC);
    if (!Index || *Index < 0 || *Index >= Objects::Count() || Objects::At(*Index) != Object)
        return 0;
    const auto Chunks = Memory::ReadPointer(Memory::CachedRva<Offsets::GObjects>());
    const auto Chunk = Chunks ? Memory::ReadPointer(*Chunks + 8 * (*Index >> 16)) : std::nullopt;
    const auto Serial = Chunk ? Memory::Read<uint32_t>(*Chunk + (*Index & 0xffff) * 0x18 + 0x10) : std::nullopt;
    return Serial ? (uint64_t(*Serial) << 32) | static_cast<uint32_t>(*Index) : 0;
}

uintptr_t MissionState()
{
    const auto World = Memory::ReadPointer(Memory::Rva(Offsets::GWorld));
    const uintptr_t State = World ? Memory::ReadPointer(*World + Offsets::UWorld::GameState).value_or(0) : 0;
    return Objects::IsA(State, "DDMissionGameState") ? State : 0;
}

bool Live(uintptr_t Object)
{
    const auto Flags = Memory::Read<uint32_t>(Object + Offsets::UObject::Flags);
    return Flags && !(*Flags & 0x30);
}

// Text, an den LevelText gebunden ist. Ihn setzt auch das Spiel beim Client (lokales Levelsystem, dort Level 1).
constexpr Reflection::FieldSpec OverlayDisplayLevel{"/Game/DDSurvivors/Widgets/WP_PlayerOverlay", "WP_PlayerOverlay_C", "DisplayLevel",
                                                    "StrProperty", 0x10};

// DisplayLevel ohne Nullzeichen, leer ohne Text; nullopt, wenn das Feld nicht lesbar ist.
std::optional<std::u16string> ReadDisplayLevel(uintptr_t Widget, int32_t Offset)
{
    const auto Data = Memory::ReadPointer(Widget + Offset);
    const auto Count = Memory::Read<int32_t>(Widget + Offset + 8);
    if (!Data || !Count || *Count < 0 || *Count > 16)
        return std::nullopt;
    if (!*Data || *Count == 0)
        return std::u16string{};
    std::u16string Text(size_t(*Count), u'\0');
    if (!Memory::ReadBytes(*Data, Text.data(), Text.size() * sizeof(char16_t)))
        return std::nullopt;
    while (!Text.empty() && Text.back() == u'\0')
        Text.pop_back();
    return Text;
}

uint64_t NowMs()
{
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

std::string Narrow(const std::u16string& Text)
{
    std::string Result;
    for (const char16_t Char : Text)
        Result += Char < 0x80 ? char(Char) : '?';
    return Result;
}

struct WidgetRef { uintptr_t Object; uint64_t Life; int32_t Level = -1; };
std::vector<WidgetRef> Widgets;
uint64_t WidgetState = 0;
ObjectSweep WidgetSweep;
}

void TickProgressWidgetScan()
{
    const uint64_t Now = NowMs();
    if (!WidgetState || SweepResting(WidgetSweep, Now, 1000))
        return;
    if (Lifetime(MissionState()) != WidgetState)
    {
        WidgetState = 0;
        Widgets.clear();
        WidgetSweep = {};
        return;
    }
    const auto Step = StepSweep(WidgetSweep, Objects::Count(), 16, Now, 1000);
    if (Step.First)
        std::erase_if(Widgets, [](const auto& Ref) { return Lifetime(Ref.Object) != Ref.Life || !Live(Ref.Object); });
    for (int32_t Index = Step.Begin; Index < Step.End; ++Index)
    {
        const uintptr_t Object = Objects::At(Index);
        if (!Object || !Live(Object) || !Objects::IsA(Object, "WP_PlayerOverlay_C"))
            continue;
        const uint64_t Life = Lifetime(Object);
        if (Life && std::ranges::none_of(Widgets, [Object, Life](const auto& Ref) { return Ref.Object == Object && Ref.Life == Life; }))
            Widgets.push_back({Object, Life});
    }
}

std::optional<ProgressContext> ReadProgressContext()
{
    if (!Core::GameThread().IsDrainThread())
        return std::nullopt;
    const GameThread::SlowScope Watch("Fortschrittskontext");
    // Diagnose: warum Fortschritt und Airdrops ohne Kontext bleiben, nur bei Wechsel. Ohne Mission ist das normal.
    static const char* LastMiss = "";
    const auto Miss = [](const char* Reason)
    {
        if (Reason != LastMiss)
        {
            LastMiss = Reason;
            if (Reason)
                Core::Log::Info("Fortschritt: kein Kontext ({})", Reason);
            else
                Core::Log::Info("Fortschritt: Kontext da");
        }
        return std::nullopt;
    };
    const uintptr_t World = Patches::CurrentWorld();
    const uintptr_t State = MissionState();
    if (!World || !State || !Live(State))
        return Miss("keine Mission");
    const auto Day = Memory::Read<int32_t>(State + 0x390);
    const uint64_t WorldLife = Lifetime(World), StateLife = Lifetime(State);
    if (!WorldLife || !StateLife || !Day || *Day < 0 || *Day > 100000)
        return Miss("Welt oder Tag unlesbar");
    // Die NetGUID des GameState je Cache und Zustand einmal suchen und merken, nicht in jedem Takt.
    static NetworkObjectsPolicy::GuidMemo StateGuid;
    const uintptr_t Cache = NetworkGuidCache();
    uint64_t Guid = StateGuid.Get(Cache, StateLife);
    if (!Guid)
    {
        Guid = NetworkGuidFor(State);
        StateGuid.Put(Cache, StateLife, Guid);
    }
    if (!Guid)
        return Miss("GameState ohne Netz-GUID"); // Erst nach UE-Replikationsidentitaet an diese Welt binden.
    Miss(nullptr);
    return ProgressContext{WorldLife, StateLife, Guid, Memory::NameOf(World), *Day, Patches::CurrentRole()};
}

std::optional<SharedProgress> ReadSharedProgress()
{
    if (!Core::GameThread().IsDrainThread() || Patches::CurrentRole() != NetRole::Host)
        return std::nullopt;
    const uintptr_t State = MissionState();
    const uintptr_t Level = State ? Memory::ReadPointer(State + 0x3B8).value_or(0) : 0;
    static uintptr_t LevelFunction = 0, FractionFunction = 0;
    const uintptr_t GetLevel = NativeFunction("GetCurrentLevel", "LevelSystemComponent", LevelFunction);
    const uintptr_t GetFraction = NativeFunction("GetExperiencePercentage", "LevelSystemComponent", FractionFunction);
    if (!Objects::IsA(Level, "LevelSystemComponent") || !GetLevel || !GetFraction)
        return std::nullopt;
    SharedProgress Value;
    Objects::ProcessEvent(Level, GetLevel, &Value.Level);
    Objects::ProcessEvent(Level, GetFraction, &Value.Fraction);
    const bool Valid = Value.Level >= 1 && Value.Level <= 100000 && std::isfinite(Value.Fraction) && Value.Fraction >= 0 && Value.Fraction <= 1;
    static bool WasValid = true;
    if (Valid != WasValid)
    {
        WasValid = Valid;
        if (Valid)
            Core::Log::Info("Fortschritt Host: Level und Anteil wieder gueltig, Level {}, Anteil {}", Value.Level, Value.Fraction);
        else
            Core::Log::Warn("Fortschritt Host: Level {} oder Anteil {} ungueltig, kein Snapshot", Value.Level, Value.Fraction);
    }
    return Valid ? std::optional(Value) : std::nullopt;
}

unsigned ShowSharedProgress(const SharedProgress& Value)
{
    if (!Core::GameThread().IsDrainThread() || Patches::CurrentRole() != NetRole::Client ||
        Value.Level < 1 || Value.Level > 100000 || !std::isfinite(Value.Fraction) || Value.Fraction < 0 || Value.Fraction > 1)
        return 0;
    const uintptr_t State = MissionState();
    const uintptr_t Players = State ? Memory::ReadPointer(State + Offsets::AGameStateBase::PlayerArray).value_or(0) : 0;
    const int32_t Count = State ? Memory::Read<int32_t>(State + Offsets::AGameStateBase::PlayerArray + 8).value_or(-1) : -1;
    // SetPercent ist nativ. UpdateLevel gehört zur konkreten Widget-Klasse und wird am Widget aufgelöst.
    static uintptr_t SetPercent = 0;
    const uint64_t CurrentState = Lifetime(State);
    if (WidgetState != CurrentState)
    {
        Widgets.clear();
        WidgetState = CurrentState;
        WidgetSweep = {};
    }
    if (!Players || Count < 1 || Count > MaxPlayers)
        return 0;
    const GameThread::SlowScope Watch("XP-Anzeige");
    unsigned Shown = 0;
    for (auto& Ref : Widgets)
    {
        const uintptr_t Widget = Ref.Object;
        if (Lifetime(Widget) != Ref.Life || !Live(Widget))
            continue;
        const uintptr_t Controller = Memory::ReadPointer(Widget + 0x418).value_or(0);
        const uintptr_t PlayerState = Controller ? Memory::ReadPointer(Controller + 0x30).value_or(0) : 0;
        bool Current = false;
        for (int32_t Player = 0; Player < Count; ++Player)
            Current |= PlayerState && Memory::ReadPointer(Players + 8 * Player).value_or(0) == PlayerState;
        const uintptr_t Bar = Memory::ReadPointer(Widget + 0x3D0).value_or(0);
        if (!Current || !Objects::IsA(Bar, "ProgressBar"))
            continue; // Keine HUD einer alten Welt anfassen.
        const auto WidgetClass = Memory::ReadPointer(Widget + Offsets::UObject::Class);
        const auto BarClass = Memory::ReadPointer(Bar + Offsets::UObject::Class);
        if (!SetPercent && BarClass)
            SetPercent = Reflection::FindFunction(*BarClass, "SetPercent", Reflection::DefaultNames);
        if (!WidgetClass || !SetPercent)
            continue;
        const uintptr_t UpdateLevel = Reflection::FindFunction(*WidgetClass, "UpdateLevel", Reflection::DefaultNames);
        if (!UpdateLevel)
            continue;
        const auto Text = Reflection::FindField(*WidgetClass, OverlayDisplayLevel, Reflection::DefaultNames);
        const double Fraction = Value.Fraction;
        Memory::WriteBytes(Widget + 0x3E8, &Fraction, sizeof(Fraction));
        Memory::WriteBytes(Widget + 0x3F0, &Fraction, sizeof(Fraction));
        float Percent = Value.Fraction;
        int32_t Level = Value.Level;
        Objects::ProcessEvent(Bar, SetPercent, &Percent);
        // Das Spiel setzt die Zahl beim Client auch selbst (SetupLevel, OnLevelChanged seines lokalen Levelsystems). Darum den
        // angezeigten Text pruefen; nur wenn er nicht lesbar ist, wie bisher nach dem zuletzt gesetzten Wert gehen.
        const auto Display = Text ? ReadDisplayLevel(Widget, Text->Offset) : std::nullopt;
        if (Display ? !LevelTextShows(*Display, Level) : Ref.Level != Level)
        {
            if (Display && Ref.Level == Level)
            {
                static unsigned Repairs = 0;
                if (Repairs++ < 5)
                    Core::Log::Info("XP-Anzeige: Levelzahl im HUD zeigte '{}' statt {}, neu gesetzt", Narrow(*Display), Level);
            }
            Objects::ProcessEvent(Widget, UpdateLevel, &Level);
            Ref.Level = Level;
        }
        ++Shown;
    }
    return Shown;
}
}
