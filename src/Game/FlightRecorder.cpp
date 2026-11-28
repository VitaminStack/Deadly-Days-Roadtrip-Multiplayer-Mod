// dev-flugschreiber: Aufzeichnung für Live-Sitzungen, siehe Game/FlightRecorder.h. Nur im Dev-Build übersetzt, im Release
// bleibt die Datei leer.
#include "Game/FlightRecorder.h"

#if defined(DDCOOP_DIAGNOSTICS)

#include <windows.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <climits>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <format>
#include <fstream>
#include <iterator>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>

#include "Core/Log.h"
#include "Game/FlightRecorderPolicy.h"
#include "Game/GameThread.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchRuntime.h"
#include "Game/Reflection.h"

namespace Game::FlightRecorder
{
namespace
{
constexpr Reflection::FieldSpec RootComponentField{"/Script/Engine", "Actor", "RootComponent", "ObjectProperty", 8};
constexpr Reflection::FieldSpec RoleField{"/Script/Engine", "Actor", "Role", "ByteProperty", 1};
constexpr Reflection::FieldSpec LocationField{"/Script/Engine", "SceneComponent", "RelativeLocation", "StructProperty", 24};
constexpr Reflection::FieldSpec CharacterMovementField{"/Script/Engine", "Character", "CharacterMovement", "ObjectProperty", 8};
constexpr Reflection::FieldSpec VelocityField{"/Script/Engine", "MovementComponent", "Velocity", "StructProperty", 24};
constexpr Reflection::FieldSpec BasedMovementField{"/Script/Engine", "Character", "BasedMovement", "StructProperty", 0};
constexpr Reflection::FieldSpec MovementBaseField{"/Script/Engine", "BasedMovementInfo", "MovementBase", "ObjectProperty", 8};

constexpr int Slots = 4;
constexpr double SummaryMs = 60000;
constexpr auto FlushInterval = std::chrono::milliseconds(500);
// Hängt der Schreiber, verwirft die Aufzeichnung statt den Speicher zu füllen.
constexpr size_t MaxPending = 16u << 20;
constexpr int32_t ParamsCapacity = 64;

struct Vector
{
    double X = 0, Y = 0, Z = 0;
};

// Einmal je Start auf dem Game Thread aufgelöst; -1 oder 0 heißt: fehlt, der Wert bleibt in der Aufzeichnung leer.
struct Layout
{
    int32_t Root = -1, Role = -1, Location = -1, Movement = -1, Velocity = -1, Base = -1;
    uintptr_t ServerTime = 0;
    int32_t ServerTimeValue = -1;
};

const Layout& Fields()
{
    static const Layout Resolved = []
    {
        Layout L;
        const auto Offset = [](const Reflection::FieldSpec& Spec)
        {
            const auto Found = Reflection::Property(Spec);
            return Found ? Found->Offset : -1;
        };
        L.Root = Offset(RootComponentField);
        L.Role = Offset(RoleField);
        L.Location = Offset(LocationField);
        L.Movement = Offset(CharacterMovementField);
        L.Velocity = Offset(VelocityField);
        const int32_t Based = Offset(BasedMovementField), Base = Offset(MovementBaseField);
        L.Base = Based >= 0 && Base >= 0 ? Based + Base : -1;
        L.ServerTime = Reflection::Function("/Script/Engine", "GameStateBase", "GetServerWorldTimeSeconds");
        if (L.ServerTime)
        {
            const auto Value = Reflection::Parameter(L.ServerTime, {"", "", "ReturnValue", "DoubleProperty", 8});
            const int32_t Size = Memory::Read<int32_t>(L.ServerTime + Offsets::UStruct::PropertiesSize).value_or(-1);
            if (Value && Size > 0 && Size <= ParamsCapacity && Value->Offset + 8 <= Size)
                L.ServerTimeValue = Value->Offset;
            else
                L.ServerTime = 0;
        }
        const bool Complete = L.Root >= 0 && L.Role >= 0 && L.Location >= 0 && L.Movement >= 0 && L.Velocity >= 0 &&
                              L.Base >= 0 && L.ServerTime;
        Core::Log::Info("Flugschreiber: Felder {}", Complete ? "vollständig" : "unvollständig, fehlende Werte bleiben leer");
        return L;
    }();
    return Resolved;
}

// Übergabe an den Schreib-Thread. Nie zerstört, damit beim Beenden des Prozesses keine Reihenfolge der Destruktoren zählt.
struct Output
{
    std::mutex Lock;
    std::condition_variable Wake;
    std::string Pending;
    uint64_t DroppedBytes = 0;
    std::ofstream File;
};

Output& Out()
{
    static Output* Instance = new Output;
    return *Instance;
}

struct Slot
{
    uintptr_t Pawn = 0;
    Track Figure;
    uintptr_t Base = 0;
};

struct Summary
{
    double StartMs = 0;
    uint64_t Ticks = 0, Calls = 0, Events = 0, Gaps = 0;
    int MinCalls = INT_MAX, MaxCalls = 0;
    double SelfTotalMs = 0, SelfMaxMs = 0;
};

// Nur der Game Thread fasst den Zustand an.
struct Recorder
{
    bool Running = false;
    LARGE_INTEGER Frequency{}, Origin{};
    std::string Rows;
    std::array<Slot, Slots> Figures{};
    Track View;
    int32_t LastCount = -1, LastMissing = 0, Ping = INT_MIN;
    int CameraCalls = 0;
    bool Host = false;
    uintptr_t World = 0;
    double LastTickMs = -1, SelfMs = 0;
    EventBudget Budget;
    Summary Stats;
};

Recorder& R()
{
    static Recorder* Instance = new Recorder;
    return *Instance;
}

double NowMs()
{
    LARGE_INTEGER Counter;
    QueryPerformanceCounter(&Counter);
    return static_cast<double>(Counter.QuadPart - R().Origin.QuadPart) * 1000.0 / static_cast<double>(R().Frequency.QuadPart);
}

template <typename... Args> void Row(std::format_string<Args...> Format, Args&&... Arguments)
{
    std::format_to(std::back_inserter(R().Rows), Format, std::forward<Args>(Arguments)...);
}

void Event(double Ms, std::string_view Kind, int Index, double Value, std::string_view Detail = {})
{
    Row("E,{:.2f},{},{},{:.1f},{}\n", Ms, Kind, Index, Value, Detail);
    ++R().Stats.Events;
    if (R().Budget.Take(static_cast<uint64_t>(Ms)))
        Core::Log::Info("Flugschreiber: Ereignis {} (Platz {}, Wert {:.0f}{}{}) bei {:.0f} ms", Kind, Index, Value,
                        Detail.empty() ? "" : ", ", Detail, Ms);
}

std::optional<Vector> LocationOf(uintptr_t Actor, const Layout& L)
{
    if (!Actor || L.Root < 0 || L.Location < 0)
        return std::nullopt;
    const auto Root = Memory::ReadPointer(Actor + L.Root);
    return Root && *Root ? Memory::Read<Vector>(*Root + L.Location) : std::nullopt;
}

double Distance(const Track& State, Point Now)
{
    return State.HasLast ? std::hypot(Now.X - State.Last.X, Now.Y - State.Last.Y) : 0;
}

// Ordnet einen Ort ein und meldet Rücksprung oder großen Sprung als Ereignis.
void Follow(Track& State, Point Now, const Limits& Limit, double Ms, int Index, std::string_view BackKind,
            std::string_view LargeKind)
{
    const double Size = Distance(State, Now);
    switch (Step(State, Now, Limit))
    {
    case StepKind::Back:
        Event(Ms, BackKind, Index, Size);
        break;
    case StepKind::Large:
        Event(Ms, LargeKind, Index, Size);
        break;
    default:
        break;
    }
}

// Jede Welt hat ihre eigene Serverzeit ab 0 und eigene Figuren. Beim Wechsel eine W-Zeile, Spuren und Plätze neu.
void FollowWorld(double Ms)
{
    auto& Rec = R();
    const uintptr_t Now = Patches::CurrentWorld();
    if (Now == Rec.World)
        return;
    Rec.World = Now;
    Rec.Figures = {};
    Rec.View = {};
    Rec.LastCount = -1;
    Rec.LastMissing = 0;
    Row("W,{:.2f},{}\n", Ms, Now ? Memory::NameOf(Now) : std::string("keine"));
}

std::optional<double> ServerSeconds(const Layout& L)
{
    if (!L.ServerTime)
        return std::nullopt;
    const uintptr_t World = Patches::CurrentWorld();
    const uintptr_t GameState = World ? Memory::ReadPointer(World + Offsets::UWorld::GameState).value_or(0) : 0;
    if (!GameState)
        return std::nullopt;
    alignas(16) std::array<uint8_t, ParamsCapacity> Params{};
    Objects::ProcessEvent(GameState, L.ServerTime, Params.data());
    double Value = 0;
    std::memcpy(&Value, Params.data() + L.ServerTimeValue, sizeof(Value));
    return Value;
}

void Hand()
{
    auto& O = Out();
    {
        const std::lock_guard Guard(O.Lock);
        if (O.Pending.size() + R().Rows.size() <= MaxPending)
            O.Pending += R().Rows;
        else
            O.DroppedBytes += R().Rows.size();
    }
    R().Rows.clear();
    O.Wake.notify_one();
}

void WriterLoop()
{
    auto& O = Out();
    std::string Chunk;
    for (;;)
    {
        {
            std::unique_lock Guard(O.Lock);
            O.Wake.wait_for(Guard, FlushInterval);
            Chunk.swap(O.Pending);
        }
        if (Chunk.empty())
            continue;
        O.File.write(Chunk.data(), static_cast<std::streamsize>(Chunk.size()));
        O.File.flush();
        Chunk.clear();
    }
}

void LogSummary(double Now)
{
    auto& S = R().Stats;
    if (S.Ticks)
    {
        uint64_t Dropped = 0;
        {
            const std::lock_guard Guard(Out().Lock);
            Dropped = Out().DroppedBytes;
        }
        Core::Log::Info("Flugschreiber: {:.0f} s, {} Takte, Kamera-Aufrufe je Takt {} bis {} (Mittel {:.2f}), eigene Zeit je Takt "
                        "Mittel {:.3f} ms, höchstens {:.3f} ms, {} Ereignisse ({} nicht im Log), {} Lücken, {} Bytes verworfen",
                        (Now - S.StartMs) / 1000, S.Ticks, S.MinCalls, S.MaxCalls,
                        static_cast<double>(S.Calls) / static_cast<double>(S.Ticks), S.SelfTotalMs / static_cast<double>(S.Ticks),
                        S.SelfMaxMs, S.Events, R().Budget.Dropped, S.Gaps, Dropped);
    }
    S = Summary{};
    S.StartMs = Now;
    R().Budget.Dropped = 0;
}

void RecordFigures(double Ms, const Layout& L)
{
    auto& Rec = R();
    for (int i = 0; i < Slots && i < Rec.LastCount; ++i)
    {
        auto& Figure = Rec.Figures[i];
        if (!Figure.Pawn)
            continue;
        const int Role = L.Role >= 0 ? Memory::Read<uint8_t>(Figure.Pawn + L.Role).value_or(0xFF) : 0xFF;
        const uintptr_t Movement = L.Movement >= 0 ? Memory::ReadPointer(Figure.Pawn + L.Movement).value_or(0) : 0;
        const auto Velocity = Movement && L.Velocity >= 0 ? Memory::Read<Vector>(Movement + L.Velocity) : std::nullopt;
        if (Velocity)
            Row("F,{:.2f},{},{},{:.1f},{:.1f}\n", Ms, i, Role, Velocity->X, Velocity->Y);
        else
            Row("F,{:.2f},{},{},,\n", Ms, i, Role);
        const uintptr_t Base = L.Base >= 0 ? Memory::ReadPointer(Figure.Pawn + L.Base).value_or(0) : 0;
        if (Base == Figure.Base)
            continue;
        Figure.Base = Base;
        const uintptr_t Owner = Base ? Memory::ReadPointer(Base + Offsets::UObject::Outer).value_or(0) : 0;
        Event(Ms, "base", i, 0, Owner ? Memory::NameOf(Owner) : std::string("keine"));
    }
}

void Tick()
{
    auto& Rec = R();
    const double Start = NowMs();
    const double Interval = Rec.LastTickMs < 0 ? 0 : Start - Rec.LastTickMs;
    Rec.LastTickMs = Start;
    const double Self = Rec.SelfMs;
    Rec.SelfMs = 0;
    const int Calls = Rec.CameraCalls;
    Rec.CameraCalls = 0;
    const auto& L = Fields();
    FollowWorld(Start);
    if (IsGap(Interval))
    {
        ++Rec.Stats.Gaps;
        Event(Start, "gap", -1, Interval);
    }
    if (const auto Server = ServerSeconds(L))
        Row("T,{:.2f},{:.4f},{:.2f},{},{},{:.4f}\n", Start, *Server, Interval, Calls, Rec.Host ? 1 : 0, Self);
    else
        Row("T,{:.2f},,{:.2f},{},{},{:.4f}\n", Start, Interval, Calls, Rec.Host ? 1 : 0, Self);
    RecordFigures(Start, L);

    auto& S = Rec.Stats;
    ++S.Ticks;
    S.Calls += static_cast<uint64_t>(Calls);
    S.MinCalls = std::min(S.MinCalls, Calls);
    S.MaxCalls = std::max(S.MaxCalls, Calls);
    S.SelfTotalMs += Self;
    S.SelfMaxMs = std::max(S.SelfMaxMs, Self);
    if (Start - S.StartMs >= SummaryMs)
        LogSummary(Start);
    Hand();
    Rec.SelfMs += NowMs() - Start;
}
}

void Start(const std::filesystem::path& Directory)
{
    auto& Rec = R();
    QueryPerformanceFrequency(&Rec.Frequency);
    QueryPerformanceCounter(&Rec.Origin);
    std::error_code Ignored;
    std::filesystem::create_directories(Directory, Ignored);
    const auto Name = std::format("ddcoop-{}.rec.csv", GetCurrentProcessId());
    auto& O = Out();
    O.File.open(Directory / Name, std::ios::binary | std::ios::trunc);
    if (!O.File)
    {
        Core::Log::Warn("Flugschreiber: {} lässt sich nicht anlegen, Aufzeichnung bleibt aus", Name);
        return;
    }
    const auto Utc = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    Row("# DDCoop Flugschreiber pid={} start_utc={:%Y-%m-%dT%H:%M:%SZ}\n", GetCurrentProcessId(), Utc);
    Row("# T,ms,server_s,interval_ms,camera_calls,host,self_ms\n");
    Row("# H,ms,view_x,view_y,view_z,count,listed,x0,y0,x1,y1,...\n");
    Row("# F,ms,slot,role,vx,vy\n");
    Row("# E,ms,kind,slot,value,detail\n");
    Row("# M,ms,mark\n");
    Row("# P,ms,ping_ms\n");
    Row("# W,ms,world\n");
    Rec.Stats.StartMs = 0;
    Rec.Running = true;
    std::thread(WriterLoop).detach();
    GameThread::AddTick(Tick, "Flugschreiber");
    Core::Log::Info("Flugschreiber: Dev-Build, Aufzeichnung nach logs/{}", Name);
}

void OnCameraPlayers(uintptr_t Camera, bool Host, const uintptr_t* Pawns, int32_t Count, int32_t Listed)
{
    auto& Rec = R();
    if (!Rec.Running)
        return;
    const double Start = NowMs();
    const auto& L = Fields();
    FollowWorld(Start);
    Rec.Host = Host;
    ++Rec.CameraCalls;
    const int32_t Shown = Pawns ? Count : 0;
    const auto View = LocationOf(Camera, L);
    if (View)
        Row("H,{:.2f},{:.1f},{:.1f},{:.1f},{},{}", Start, View->X, View->Y, View->Z, Shown, Listed);
    else
        Row("H,{:.2f},,,,{},{}", Start, Shown, Listed);
    const int Tracked = std::min<int>(Shown, Slots);
    std::array<std::optional<Vector>, Slots> Locations{};
    for (int i = 0; i < Tracked; ++i)
    {
        Locations[i] = LocationOf(Pawns[i], L);
        if (Locations[i])
            Row(",{:.1f},{:.1f}", Locations[i]->X, Locations[i]->Y);
        else
            Row(",,");
    }
    Rec.Rows += '\n';
    for (int i = 0; i < Tracked; ++i)
    {
        auto& Figure = Rec.Figures[i];
        if (Pawns[i] != Figure.Pawn)
        {
            Figure = Slot{};
            Figure.Pawn = Pawns[i];
            Event(Start, "pawn", i, 0, Memory::NameOf(Pawns[i]));
        }
        if (Locations[i])
            Follow(Figure.Figure, {Locations[i]->X, Locations[i]->Y}, FigureLimits, Start, i, "back", "large");
    }
    if (View)
        Follow(Rec.View, {View->X, View->Y}, ViewLimits, Start, -1, "view_back", "view_large");
    if (Shown != Rec.LastCount)
    {
        Event(Start, "set", -1, Shown);
        Rec.LastCount = Shown;
    }
    const int32_t Missing = Listed > Shown ? Listed - Shown : 0;
    if (Missing != Rec.LastMissing)
    {
        Event(Start, "missing", -1, Missing);
        Rec.LastMissing = Missing;
    }
    Rec.SelfMs += NowMs() - Start;
}

void Mark(uint64_t Number)
{
    if (R().Running)
        Row("M,{:.2f},{}\n", NowMs(), Number);
}

void SetPing(int32_t Ms)
{
    auto& Rec = R();
    if (!Rec.Running || Ms == Rec.Ping)
        return;
    Rec.Ping = Ms;
    Row("P,{:.2f},{}\n", NowMs(), Ms);
}
}

#endif
