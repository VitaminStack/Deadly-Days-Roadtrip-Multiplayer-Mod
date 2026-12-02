// Host und Client (busplatz-ohne-boden): Boden unter der eigenen Figur am Busplatz. Die Kartenerzeugung setzt die Figur an den
// Bus, während noch Generatoren laufen, seit dem nativen Ladeablauf beim Host auch in der Ladepause. Die Mod prüft dort den Boden
// so, wie die Bewegungskomponente der Figur ihn sieht (K2_ComputeFloorDist, mit Kanal und Antworten ihrer Kapsel), schreibt Ort,
// Modus, Fallgeschwindigkeit und Boden der ersten Frames ins Log und hält die Figur am Busort, solange die Weltzeit steht oder
// dort kein Boden ist. Dann setzt sie die Figur über den Boden und fängt sie auf, falls sie trotzdem durchfällt. Jede Seite nur
// ihre eigene Figur, lokal, ohne Nachricht. Regeln in BusFloorPolicy.h.
#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <format>
#include <functional>
#include <optional>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

#include "Core/Log.h"
#include "Game/BusFloorPolicy.h"
#include "Game/JoinSpotPolicy.h"
#include "Game/MapAdapter.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchPolicy.h"
#include "Game/PatchRuntime.h"
#include "Game/PauseAdapter.h"
#include "Game/RemotePlayers.h"
#include "Game/Reflection.h"
#include "Game/WorldAdapter.h"

namespace Game::Patches
{
namespace
{
constexpr uintptr_t ObjectClass = 0x10;
constexpr uintptr_t ActorRole = 0x168;
constexpr uintptr_t ActorRemoteRole = 0x60;
constexpr uintptr_t ComponentOwner = 0xA8;
constexpr uintptr_t ActorDestroyFlags = 0x5D; // AActor, Bit 0x02 = bActorIsBeingDestroyed (wie BossBarAdapter.cpp)
constexpr uint8_t ActorBeingDestroyed = 0x02;
constexpr uint8_t RoleAutonomousProxy = 2, RoleAuthority = 3;
constexpr uint8_t ModeNone = 0, ModeWalking = 1, ModeFalling = 3;

constexpr Reflection::FieldSpec CharacterMovementField{"/Script/Engine", "Character", "CharacterMovement", "ObjectProperty", 8};
constexpr Reflection::FieldSpec CapsuleField{"/Script/Engine", "Character", "CapsuleComponent", "ObjectProperty", 8};
constexpr Reflection::FieldSpec HalfHeightField{"/Script/Engine", "CapsuleComponent", "CapsuleHalfHeight", "FloatProperty", 4};
constexpr Reflection::FieldSpec RadiusField{"/Script/Engine", "CapsuleComponent", "CapsuleRadius", "FloatProperty", 4};
constexpr Reflection::FieldSpec MovementModeField{"/Script/Engine", "CharacterMovementComponent", "MovementMode", "ByteProperty", 1};
constexpr Reflection::FieldSpec VelocityField{"/Script/Engine", "MovementComponent", "Velocity", "StructProperty", 24};
constexpr Reflection::FieldSpec FloorHitField{"/Script/Engine", "FindFloorResult", "HitResult", "StructProperty", 0};
constexpr Reflection::FieldSpec ImpactPointField{"/Script/Engine", "HitResult", "ImpactPoint", "StructProperty", 24};
constexpr Reflection::FieldSpec HitComponentField{"/Script/Engine", "HitResult", "Component", "WeakObjectProperty", 8};

struct Vector
{
    double X = 0, Y = 0, Z = 0;
};

// Parameterpuffer für ProcessEvent, groß genug für jede hier gerufene Funktion samt FHitResult.
constexpr size_t ParamsCapacity = 0x400;
struct alignas(16) Params
{
    std::array<uint8_t, ParamsCapacity> Bytes{};
    template <typename T> void Set(int32_t Offset, T Value) { std::memcpy(Bytes.data() + Offset, &Value, sizeof(T)); }
    template <typename T> T Get(int32_t Offset) const
    {
        T Value{};
        std::memcpy(&Value, Bytes.data() + Offset, sizeof(T));
        return Value;
    }
};

int32_t ParamsSize(uintptr_t Function)
{
    return Memory::Read<int32_t>(Function + Offsets::UStruct::PropertiesSize).value_or(-1);
}

// K2_ComputeFloorDist und die Felder des Ergebnisses, einmal je Start aufgelöst.
struct ProbeLayout
{
    uintptr_t Function = 0;
    int32_t Location = 0, Line = 0, Sweep = 0, Radius = 0, Result = 0, Impact = 0, Component = 0;
};

const std::optional<ProbeLayout>& FloorProbeLayout()
{
    static const std::optional<ProbeLayout> Layout = []() -> std::optional<ProbeLayout>
    {
        ProbeLayout L;
        L.Function = Reflection::Function("/Script/Engine", "CharacterMovementComponent", "K2_ComputeFloorDist");
        if (!L.Function)
            return std::nullopt;
        const auto Param = [&](std::string_view Name, std::string_view Type, int32_t Size)
        { return Reflection::Parameter(L.Function, {"", "", Name, Type, Size}); };
        const auto Location = Param("CapsuleLocation", "StructProperty", 24);
        const auto Line = Param("LineDistance", "FloatProperty", 4);
        const auto Sweep = Param("SweepDistance", "FloatProperty", 4);
        const auto Radius = Param("SweepRadius", "FloatProperty", 4);
        const auto Result = Param("FloorResult", "StructProperty", 0);
        const auto Hit = Reflection::Property(FloorHitField);
        const auto Impact = Reflection::Property(ImpactPointField);
        const auto Component = Reflection::Property(HitComponentField);
        const int32_t Size = ParamsSize(L.Function);
        if (!Location || !Line || !Sweep || !Radius || !Result || !Hit || !Impact || !Component || Size <= 0 ||
            Size > static_cast<int32_t>(ParamsCapacity))
        {
            Core::Log::Error("Busboden: Bodenprüfung ohne passendes Layout, Busplatz bleibt wie ohne Mod");
            return std::nullopt;
        }
        L.Location = Location->Offset, L.Line = Line->Offset, L.Sweep = Sweep->Offset, L.Radius = Radius->Offset;
        L.Result = Result->Offset;
        L.Impact = Result->Offset + Hit->Offset + Impact->Offset, L.Component = Result->Offset + Hit->Offset + Component->Offset;
        return L;
    }();
    return Layout;
}

struct Floor
{
    bool Valid = false; // Prüfung lief
    bool Hit = false;
    double ImpactZ = 0;
    uintptr_t Component = 0;
};

// Objekt hinter einem FWeakObjectPtr (Index, Seriennummer), 0 wenn es nicht mehr lebt.
uintptr_t Resolve(uint64_t Weak)
{
    const int32_t Index = static_cast<int32_t>(Weak & 0xFFFFFFFF);
    const uint32_t Serial = static_cast<uint32_t>(Weak >> 32);
    const uintptr_t Object = Index > 0 ? Objects::At(Index) : 0;
    const Objects::Ref Held = Objects::RefTo(Object);
    return Held.Object && Held.Serial == Serial && Objects::IsLive(Held) ? Object : 0;
}

// Sweep der Kapsel nach unten am Ort Bus, mit dem Kanal und den Antworten der Figur.
Floor ProbeFloor(uintptr_t Movement, const Vector& Bus)
{
    const auto& L = FloorProbeLayout();
    if (!L || !Movement)
        return {};
    Params P;
    P.Set(L->Location, Vector{Bus.X, Bus.Y, Bus.Z + BusFloorProbeAbove});
    const float Distance = static_cast<float>(BusFloorProbeAbove + BusFloorProbeBelow);
    P.Set(L->Line, Distance);
    P.Set(L->Sweep, Distance);
    P.Set(L->Radius, 20.f);
    Objects::ProcessEvent(Movement, L->Function, P.Bytes.data());
    Floor Result;
    Result.Valid = true;
    Result.Component = Resolve(P.Get<uint64_t>(L->Component));
    Result.Hit = Result.Component != 0;
    Result.ImpactZ = P.Get<Vector>(L->Impact).Z;
    return Result;
}

std::optional<Vector> ActorLocation(uintptr_t Actor)
{
    static const uintptr_t Function = Objects::FindObject("K2_GetActorLocation", "Actor");
    if (!Actor || !Function)
        return std::nullopt;
    Vector Value;
    Objects::ProcessEvent(Actor, Function, &Value);
    return Value;
}

// Teleport ohne Sweep, Parameter über die Reflexion.
bool Teleport(uintptr_t Actor, const Vector& To)
{
    static const uintptr_t Function = Objects::FindObject("K2_SetActorLocation", "Actor");
    static const auto Location = Function ? Reflection::Parameter(Function, {"", "", "NewLocation", "StructProperty", 24}) : std::nullopt;
    static const auto Flag = Function ? Reflection::Parameter(Function, {"", "", "bTeleport", "BoolProperty", 1}) : std::nullopt;
    if (!Actor || !Location || !Flag || ParamsSize(Function) > static_cast<int32_t>(ParamsCapacity))
        return false;
    Params P;
    P.Set(Location->Offset, To);
    P.Set<uint8_t>(Flag->Offset, 1);
    Objects::ProcessEvent(Actor, Function, P.Bytes.data());
    return true;
}

void SetMode(uintptr_t Movement, uint8_t Mode)
{
    static const uintptr_t Function = Objects::FindObject("SetMovementMode", "CharacterMovementComponent");
    if (!Movement || !Function)
        return;
    struct
    {
        uint8_t Mode;
        uint8_t Custom;
        uint8_t Pad[6];
    } Args{Mode, 0, {}};
    Objects::ProcessEvent(Movement, Function, &Args);
}

std::string OwnerText(uintptr_t Component)
{
    if (!Component)
        return "-";
    const uintptr_t Owner = Memory::ReadPointer(Component + ComponentOwner).value_or(0);
    return Memory::NameOf(Component) + " von " + (Owner ? Memory::NameOf(Owner) : std::string("-"));
}

std::string FloorText(const Floor& F)
{
    if (!F.Valid)
        return "nicht geprüft";
    if (!F.Hit)
        return "kein Boden";
    return std::format("Boden bei Z {:.0f} ({})", F.ImpactZ, OwnerText(F.Component));
}

// ---- Was die Freiräumung räumt ----

// ClearSpawnArea (0x5998940) räumt um jeden geschonten Actor: unter anderem eine Kugel auf dem Kanal Visibility mit Radius
// |BoxExtent| seiner kollidierenden Bounds mal 0,5 (im Spiel gemessen), Mitte um den Radius über seinem Ort.
constexpr double ClearSphereFactor = 0.5;

struct Bounds
{
    Vector Origin, Extent;
};

std::optional<Bounds> CollidingBounds(uintptr_t Actor)
{
    static const uintptr_t Function = Objects::FindObject("GetActorBounds", "Actor");
    static const auto Only = Function ? Reflection::Parameter(Function, {"", "", "bOnlyCollidingComponents", "BoolProperty", 1}) : std::nullopt;
    static const auto Origin = Function ? Reflection::Parameter(Function, {"", "", "Origin", "StructProperty", 24}) : std::nullopt;
    static const auto Extent = Function ? Reflection::Parameter(Function, {"", "", "BoxExtent", "StructProperty", 24}) : std::nullopt;
    if (!Actor || !Function || !Only || !Origin || !Extent || ParamsSize(Function) > static_cast<int32_t>(ParamsCapacity))
        return std::nullopt;
    Params P;
    P.Set<uint8_t>(Only->Offset, 1);
    Objects::ProcessEvent(Actor, Function, P.Bytes.data());
    return Bounds{P.Get<Vector>(Origin->Offset), P.Get<Vector>(Extent->Offset)};
}

std::string SphereText(uintptr_t Actor)
{
    const auto At_ = ActorLocation(Actor);
    const auto B = CollidingBounds(Actor);
    if (!At_ || !B)
        return "Kugel nicht lesbar";
    const Vector& E = B->Extent;
    const double Radius = std::sqrt(E.X * E.X + E.Y * E.Y + E.Z * E.Z) * ClearSphereFactor;
    return std::format("bei ({:.0f}, {:.0f}, {:.0f}), Kugel Radius {:.0f}", At_->X, At_->Y, At_->Z, Radius);
}

// Actors des Levels vor der Freiräumung, um danach zu zählen, was sie zerstört hat.
std::vector<Objects::Ref> LevelBefore;

void ForEachCurrentActor(const std::function<void(uintptr_t)>& Visit)
{
    const uintptr_t World = CurrentWorld();
    Objects::ForEachLevelActor(World ? Memory::ReadPointer(World + Offsets::UWorld::PersistentLevel).value_or(0) : 0, Visit);
}

// ---- Testschalter ----

// DDCOOP_TEST_BUS_ALL_FIGURES=1: alle Spielerfiguren auf die Schonliste der Freiräumung, auch ferne, wie vor busplatz-ohne-boden.
// Für den Gegentest, gilt bei Host und Client.
bool TestAllFigures()
{
    static const bool On = []
    {
        char Value[4]{};
        return GetEnvironmentVariableA("DDCOOP_TEST_BUS_ALL_FIGURES", Value, sizeof(Value)) == 1 && Value[0] == '1';
    }();
    return On;
}

// DDCOOP_TEST_CLIENT_FLOOR_DELAY_MS=<ms>: Beim Busplatz des Clients schaltet die Mod die Kollision der Komponenten unter dem
// Busort ab und nach so vielen Millisekunden wieder ein, wie bei einem Boden, der spät kommt. Ohne die Variable 0.
ULONGLONG TestFloorDelay()
{
    static const ULONGLONG Delay = []
    {
        char Value[16]{};
        const DWORD Length = GetEnvironmentVariableA("DDCOOP_TEST_CLIENT_FLOOR_DELAY_MS", Value, sizeof(Value));
        return Length > 0 && Length < sizeof(Value) ? static_cast<ULONGLONG>(std::max(0, atoi(Value))) : 0ull;
    }();
    return Delay;
}

// DDCOOP_TEST_CLIENT_BUS_HOLD_OFF=1: die Figur nicht halten, nur messen. Für den Gegentest mit dem Schalter oben.
bool TestHoldOff()
{
    static const bool Off = []
    {
        char Value[4]{};
        return GetEnvironmentVariableA("DDCOOP_TEST_CLIENT_BUS_HOLD_OFF", Value, sizeof(Value)) == 1 && Value[0] == '1';
    }();
    return Off;
}

struct Disabled
{
    Objects::Ref Component;
    uint8_t Previous = 0;
};

struct
{
    std::vector<Disabled> Components;
    uintptr_t World = 0;
    ULONGLONG Until = 0;
} Delay;

uint8_t CollisionOf(uintptr_t Component)
{
    static const uintptr_t Function = Objects::FindObject("GetCollisionEnabled", "PrimitiveComponent");
    struct
    {
        uint8_t Value;
        uint8_t Pad[7];
    } Args{};
    if (Function)
        Objects::ProcessEvent(Component, Function, &Args);
    return Args.Value;
}

void SetCollision(uintptr_t Component, uint8_t Value)
{
    static const uintptr_t Function = Objects::FindObject("SetCollisionEnabled", "PrimitiveComponent");
    struct
    {
        uint8_t Value;
        uint8_t Pad[7];
    } Args{Value, {}};
    if (Function)
        Objects::ProcessEvent(Component, Function, &Args);
}

void DelayFloor(uintptr_t Movement, const Vector& Bus)
{
    if (!TestFloorDelay())
        return;
    // Unter dem Busort können mehrere Komponenten liegen (Kachel, Bodenplatte). Höchstens acht, bis keine mehr trifft.
    for (int Round = 0; Round < 8; ++Round)
    {
        const Floor F = ProbeFloor(Movement, Bus);
        if (!F.Hit)
            break;
        Delay.Components.push_back({Objects::RefTo(F.Component), CollisionOf(F.Component)});
        SetCollision(F.Component, 0); // ECollisionEnabled::NoCollision
        Core::Log::Warn("Busboden: Testschalter DDCOOP_TEST_CLIENT_FLOOR_DELAY_MS, Kollision von {} für {} ms aus", OwnerText(F.Component),
                        TestFloorDelay());
    }
    Delay.World = CurrentWorld();
    Delay.Until = GetTickCount64() + TestFloorDelay();
}

void TickFloorDelay()
{
    if (Delay.Components.empty() || (Delay.World == CurrentWorld() && GetTickCount64() < Delay.Until))
        return;
    int Restored = 0;
    for (const Disabled& Entry : Delay.Components)
        if (Delay.World == CurrentWorld() && Objects::IsLive(Entry.Component))
        {
            SetCollision(Entry.Component.Object, Entry.Previous);
            ++Restored;
        }
    Core::Log::Warn("Busboden: Testschalter, Kollision von {} Komponenten wieder an", Restored);
    Delay.Components.clear();
}

// ---- Messung und Halten ----

struct
{
    uintptr_t World = 0;
    Objects::Ref Figure;
    uintptr_t Movement = 0;
    Vector Bus;
    ULONGLONG Since = 0;
    uint64_t SinceRun = 0, ReleasedRun = 0; // laufende Weltzeit (Clock) beim Busplatz und beim Loslassen
    double StandZ = 0;                      // Mitte der Kapsel auf dem Boden am Bus, nach dem Loslassen
    Objects::Ref FloorBefore, FloorOwnerBefore; // Boden am Bus vor der Freiräumung und sein Actor
    bool Tracing = false, Deciding = false, Holding = false, LastHit = false;
    uint8_t LastMode = 0xFF;
    int Frames = 0, Steady = 0, Catches = BusFloorMaxCatches;
} Bus;

WorldRunClock Clock; // läuft nur, solange die Weltzeit läuft

constexpr int BusFloorEveryFrames = 10;

bool WorldRunning()
{
    const auto Time = Pause::ReadWorldTime();
    return Time && !Time->Pauser && Time->Dilation >= 0.01f;
}

// Eigene Figur: beim Client die autonome, beim Host die mit Autorität, die kein Client steuert.
bool IsOwnFigure(uintptr_t Object, NetRole Role)
{
    const uint8_t Local = Memory::Read<uint8_t>(Object + ActorRole).value_or(0);
    if (Role == NetRole::Client)
        return Local == RoleAutonomousProxy;
    return Local == RoleAuthority && Memory::Read<uint8_t>(Object + ActorRemoteRole).value_or(0) != RoleAutonomousProxy;
}

uintptr_t OwnFigure(NetRole Role)
{
    const uintptr_t World = CurrentWorld();
    const uintptr_t Level = World ? Memory::ReadPointer(World + Offsets::UWorld::PersistentLevel).value_or(0) : 0;
    uintptr_t Found = 0;
    Objects::ForEachLevelActor(Level, [&](uintptr_t Object)
    {
        if (!Found && Memory::NameOf(Memory::ReadPointer(Object + ObjectClass).value_or(0)) == "BP_DD_Character_C" &&
            IsOwnFigure(Object, Role))
            Found = Object;
    });
    return Found;
}

// Bus der aktuellen Welt: BP_SpawnAndLeaveBus_C mit Countdown-Widget (die gleichnamige Vorlage hat keines, BusBarPatches.cpp).
constexpr uintptr_t BusCountDownWidget = 0x3B8;
uintptr_t FindBus()
{
    const uintptr_t World = CurrentWorld();
    const uintptr_t Level = World ? Memory::ReadPointer(World + Offsets::UWorld::PersistentLevel).value_or(0) : 0;
    uintptr_t Found = 0;
    Objects::ForEachLevelActor(Level, [&](uintptr_t Object)
    {
        if (!Found && Objects::IsA(Object, "BP_SpawnAndLeaveBus_C") && Memory::ReadPointer(Object + BusCountDownWidget).value_or(0))
            Found = Object;
    });
    return Found;
}

uintptr_t MovementOf(uintptr_t Figure)
{
    const auto Field = Reflection::Property(CharacterMovementField);
    return Field && Figure ? Memory::ReadPointer(Figure + Field->Offset).value_or(0) : 0;
}

uint8_t ModeOf(uintptr_t Movement)
{
    const auto Field = Reflection::Property(MovementModeField);
    return Field ? Memory::Read<uint8_t>(Movement + Field->Offset).value_or(0xFF) : 0xFF;
}

Vector VelocityOf(uintptr_t Movement)
{
    const auto Field = Reflection::Property(VelocityField);
    return Field ? Memory::Read<Vector>(Movement + Field->Offset).value_or(Vector{}) : Vector{};
}

void StopFigure(uintptr_t Movement)
{
    if (const auto Field = Reflection::Property(VelocityField))
    {
        const Vector Zero;
        Memory::WriteBytes(Movement + Field->Offset, &Zero, sizeof(Zero));
    }
}

std::optional<double> HalfHeightOf(uintptr_t Figure)
{
    const auto Capsule = Reflection::Property(CapsuleField);
    const auto Half = Reflection::Property(HalfHeightField);
    const uintptr_t Component = Capsule ? Memory::ReadPointer(Figure + Capsule->Offset).value_or(0) : 0;
    const auto Value = Component && Half ? Memory::Read<float>(Component + Half->Offset) : std::nullopt;
    return Value && *Value > 0 ? std::optional<double>(*Value) : std::nullopt;
}

std::string CapsuleText(uintptr_t Figure)
{
    const auto Capsule = Reflection::Property(CapsuleField);
    const auto Half = Reflection::Property(HalfHeightField);
    const auto Radius = Reflection::Property(RadiusField);
    const uintptr_t Component = Capsule ? Memory::ReadPointer(Figure + Capsule->Offset).value_or(0) : 0;
    if (!Component || !Half || !Radius)
        return "Kapsel unbekannt";
    return std::format("Kapsel halbe Höhe {:.0f}, Radius {:.0f}", Memory::Read<float>(Component + Half->Offset).value_or(0),
                       Memory::Read<float>(Component + Radius->Offset).value_or(0));
}

// Hält, lässt los oder gibt auf. Wahr, solange weiter entschieden werden muss.
bool Decide(const Floor& F, ULONGLONG Now)
{
    const bool Ground = F.Valid && FloorAtBus(F.Hit, Bus.Bus.Z, F.ImpactZ);
    const bool Running = WorldRunning();
    const uint64_t Run = Clock.Now();
    const BusHold Next = NextBusHold(Bus.Holding, Ground, Running, Run - Bus.SinceRun);
    const auto Half = HalfHeightOf(Bus.Figure.Object);
    // Stand über dem Boden; ohne Boden oder Kapsel bleibt der Busort.
    const Vector Stand{Bus.Bus.X, Bus.Bus.Y, Ground && Half ? BusStandZ(F.ImpactZ, *Half) : Bus.Bus.Z};
    switch (Next)
    {
    case BusHold::Hold:
        if (!Bus.Holding)
            Core::Log::Warn("Busboden: {} am Bus bei ({:.0f}, {:.0f}, {:.0f}), eigene Figur wird gehalten",
                            Running ? "kein Boden" : "Weltzeit steht", Bus.Bus.X, Bus.Bus.Y, Bus.Bus.Z);
        Bus.Holding = true;
        SetMode(Bus.Movement, ModeNone);
        StopFigure(Bus.Movement);
        Teleport(Bus.Figure.Object, Bus.Bus);
        return true;
    case BusHold::Done:
        // Nie gehalten: Figur bleibt, wo das Spiel sie hingesetzt hat. Auffangen gilt trotzdem.
        Bus.StandZ = Stand.Z;
        Bus.ReleasedRun = Run;
        Bus.Catches = Ground && Half ? Bus.Catches : BusFloorMaxCatches;
        return false;
    case BusHold::Release:
    case BusHold::GiveUp:
        break;
    }
    Teleport(Bus.Figure.Object, Stand);
    StopFigure(Bus.Movement);
    SetMode(Bus.Movement, ModeFalling);
    Bus.Holding = false;
    Bus.StandZ = Stand.Z;
    Bus.ReleasedRun = Run;
    Bus.Steady = 0;
    if (Next == BusHold::Release)
        Core::Log::Info("Busboden: Boden am Bus nach {} ms ({} ms laufende Weltzeit) da, eigene Figur bei Z {:.0f} losgelassen", Now - Bus.Since,
                        Run - Bus.SinceRun, Stand.Z);
    else
    {
        Bus.Catches = BusFloorMaxCatches;
        Core::Log::Warn("Busboden: nach {} ms laufender Weltzeit kein Boden am Bus, eigene Figur losgelassen wie ohne Mod", Run - Bus.SinceRun);
    }
    return false;
}

// ---- Beitritt in die laufende Mission (hotjoin-spawn-host) ----

constexpr Reflection::FieldSpec ControllerPawnField{"/Script/Engine", "Controller", "Pawn", "ObjectProperty", 8};

// Navigationssystem des Spiels über seine Blueprint-Funktionen. Fehlt es oder hat die Karte kein Navmesh, sucht der Host nur über den
// Boden.
struct NavLayout
{
    uintptr_t Defaults = 0, Project = 0, Raycast = 0;
    int32_t ProjectContext = 0, ProjectPoint = 0, ProjectOut = 0, ProjectExtent = 0, ProjectReturn = 0;
    int32_t RayContext = 0, RayStart = 0, RayEnd = 0, RayReturn = 0;
};

const std::optional<NavLayout>& Navigation()
{
    static std::optional<NavLayout> Layout;
    static bool Tried = false;
    if (Tried)
        return Layout;
    NavLayout L;
    L.Defaults = Objects::FindNamed("Default__NavigationSystemV1");
    L.Project = Reflection::Function("/Script/NavigationSystem", "NavigationSystemV1", "K2_ProjectPointToNavigation");
    L.Raycast = Reflection::Function("/Script/NavigationSystem", "NavigationSystemV1", "NavigationRaycast");
    if (!L.Defaults || !L.Project || !L.Raycast)
    {
        Tried = L.Project || L.Raycast; // Klasse noch nicht geladen: später neu suchen
        if (Tried)
            Core::Log::Warn("Beitritt: Navigationssystem unvollständig, Platz nur über den Boden");
        return Layout;
    }
    Tried = true;
    const auto Param = [](uintptr_t Function, std::string_view Name, std::string_view Type, int32_t Size)
    { return Reflection::Parameter(Function, {"", "", Name, Type, Size}); };
    const auto PContext = Param(L.Project, "WorldContextObject", "ObjectProperty", 8);
    const auto PPoint = Param(L.Project, "Point", "StructProperty", 24);
    const auto POut = Param(L.Project, "ProjectedLocation", "StructProperty", 24);
    const auto PExtent = Param(L.Project, "QueryExtent", "StructProperty", 24);
    const auto PReturn = Param(L.Project, "ReturnValue", "BoolProperty", 1);
    const auto RContext = Param(L.Raycast, "WorldContextObject", "ObjectProperty", 8);
    const auto RStart = Param(L.Raycast, "RayStart", "StructProperty", 24);
    const auto REnd = Param(L.Raycast, "RayEnd", "StructProperty", 24);
    const auto RReturn = Param(L.Raycast, "ReturnValue", "BoolProperty", 1);
    if (!PContext || !PPoint || !POut || !PExtent || !PReturn || !RContext || !RStart || !REnd || !RReturn ||
        ParamsSize(L.Project) > static_cast<int32_t>(ParamsCapacity) || ParamsSize(L.Raycast) > static_cast<int32_t>(ParamsCapacity))
    {
        Core::Log::Warn("Beitritt: Navigationssystem ohne passendes Layout, Platz nur über den Boden");
        return Layout;
    }
    L.ProjectContext = PContext->Offset, L.ProjectPoint = PPoint->Offset, L.ProjectOut = POut->Offset, L.ProjectExtent = PExtent->Offset;
    L.ProjectReturn = PReturn->Offset;
    L.RayContext = RContext->Offset, L.RayStart = RStart->Offset, L.RayEnd = REnd->Offset, L.RayReturn = RReturn->Offset;
    Layout = L;
    return Layout;
}

std::optional<Vector> ProjectToNav(const NavLayout& L, uintptr_t Context, const Vector& Point)
{
    Params P;
    P.Set(L.ProjectContext, Context);
    P.Set(L.ProjectPoint, Point);
    P.Set(L.ProjectExtent, Vector{60, 60, 300});
    Objects::ProcessEvent(L.Defaults, L.Project, P.Bytes.data());
    return P.Get<uint8_t>(L.ProjectReturn) ? std::optional<Vector>(P.Get<Vector>(L.ProjectOut)) : std::nullopt;
}

// Wahr, wenn zwischen den Punkten auf dem Navmesh ein Hindernis liegt.
bool NavBlocked(const NavLayout& L, uintptr_t Context, const Vector& From, const Vector& To)
{
    Params P;
    P.Set(L.RayContext, Context);
    P.Set(L.RayStart, From);
    P.Set(L.RayEnd, To);
    Objects::ProcessEvent(L.Defaults, L.Raycast, P.Bytes.data());
    return P.Get<uint8_t>(L.RayReturn) != 0;
}

// Host: freier Platz mit Boden neben der eigenen Figur, Kapselmitte knapp über dem Boden. Ohne Treffer der Ort der Host-Figur selbst,
// dort steht sie gerade.
std::optional<Vector> FindJoinSpot(uintptr_t HostFigure, std::string& How)
{
    const auto At = ActorLocation(HostFigure);
    const uintptr_t Movement = MovementOf(HostFigure);
    const auto Half = HalfHeightOf(HostFigure);
    if (!At || !Movement || !Half)
        return std::nullopt;
    const auto& Nav = Navigation();
    const auto HostNav = Nav ? ProjectToNav(*Nav, HostFigure, *At) : std::nullopt;
    for (int Index = 0; Index < JoinRingCandidates; ++Index)
    {
        const JoinPoint C = JoinCandidate({At->X, At->Y, At->Z}, Index);
        Vector Probe{C.X, C.Y, At->Z};
        if (HostNav)
        {
            const auto OnNav = ProjectToNav(*Nav, HostFigure, Probe);
            if (!OnNav || NavBlocked(*Nav, HostFigure, *HostNav, *OnNav))
                continue;
            Probe.X = OnNav->X, Probe.Y = OnNav->Y;
        }
        const Floor F = ProbeFloor(Movement, Probe);
        if (!JoinFloorUsable(F.Hit, At->Z, F.ImpactZ))
            continue;
        How = std::format("{}Platz {}, Boden bei Z {:.0f} ({})", HostNav ? "Navmesh, " : "ohne Navmesh, ", Index, F.ImpactZ, OwnerText(F.Component));
        return Vector{Probe.X, Probe.Y, BusStandZ(F.ImpactZ, *Half)};
    }
    How = HostNav ? "kein freier Platz im Kreis, Ort der Host-Figur" : "ohne Navmesh kein Platz mit Boden, Ort der Host-Figur";
    return *At;
}

// Host: je Beitritt der Remote-Controller, die Karte und seit wann.
struct HostJoin
{
    Objects::Ref Controller;
    uint64_t Id = 0, MapId = 0;
    uintptr_t World = 0;
    ULONGLONG Since = 0;
};
std::vector<HostJoin> HostJoins;

// Client: neuester Platz des Hosts und der zuletzt angewandte.
struct
{
    std::optional<Map::JoinSpot> Received;
    uint64_t Applied = 0;
} ClientJoin;

bool ClientJoinPending()
{
    return ClientJoin.Received &&
           JoinSpotForMap(ClientJoin.Received->Id, ClientJoin.Received->MapId, ClientUsedMapId(), ClientJoin.Applied);
}

double Distance(const Vector& A, const Vector& B)
{
    return std::sqrt((A.X - B.X) * (A.X - B.X) + (A.Y - B.Y) * (A.Y - B.Y) + (A.Z - B.Z) * (A.Z - B.Z));
}

// Client: Figur an den Platz des Hosts setzen und dort halten, bis die Weltzeit läuft und Boden da ist. Halten, Loslassen und
// Auffangen laufen wie am Busplatz, nur mit dem Platz als Busort.
void ApplyJoinSpot(const Map::JoinSpot& Spot)
{
    ClientJoin.Applied = Spot.Id;
    const uintptr_t Figure = OwnFigure(NetRole::Client);
    const uintptr_t Movement = MovementOf(Figure);
    const auto From = ActorLocation(Figure);
    if (!Figure || !Movement || !From)
    {
        Core::Log::Warn("Beitritt: Platz des Hosts da, aber keine eigene Figur, sie bleibt, wo die Erzeugung sie hingesetzt hat");
        return;
    }
    const Vector To{static_cast<double>(Spot.X), static_cast<double>(Spot.Y), static_cast<double>(Spot.Z)};
    const ULONGLONG Now = GetTickCount64();
    Bus = {};
    Bus.World = CurrentWorld();
    Bus.Figure = Objects::RefTo(Figure);
    Bus.Movement = Movement;
    Bus.Bus = To;
    Bus.Since = Now;
    Bus.SinceRun = Clock.Advance(Now, !WorldRunning());
    Bus.Catches = 0;
    Bus.Tracing = true;
    Bus.Deciding = true;
    Bus.Holding = true; // ein Frame gehalten, damit Loslassen die Figur über den Boden setzt
    SetMode(Movement, ModeNone);
    StopFigure(Movement);
    Teleport(Figure, To);
    Core::Log::Info("Beitritt: eigene Figur von ({:.0f}, {:.0f}, {:.0f}) neben den Host nach ({}, {}, {}) gesetzt, {:.0f} Einheiten", From->X,
                    From->Y, From->Z, Spot.X, Spot.Y, Spot.Z, Distance(*From, To));
}
}

void NoteBusKeep(const uintptr_t* Keep, int32_t Num, bool GameState)
{
    if (CurrentRole() != NetRole::Client)
        return;
    std::string Text;
    for (int32_t Index = 0; Keep && Index < std::min(Num, 8); ++Index)
    {
        const auto At = ActorLocation(Keep[Index]);
        Text += std::format("{}{} ({:.0f}, {:.0f}, {:.0f})", Index ? ", " : "", Memory::NameOf(Memory::ReadPointer(Keep[Index] + ObjectClass).value_or(0)),
                            At ? At->X : 0, At ? At->Y : 0, At ? At->Z : 0);
    }
    const auto BusAt = ActorLocation(FindBus());
    Core::Log::Info("Busort: Freiräumung des Clients, {} geschont{}: {}; Bus {}", Num, GameState ? "" : ", ohne GameState", Text.empty() ? "-" : Text,
                    BusAt ? std::format("bei ({:.0f}, {:.0f}, {:.0f})", BusAt->X, BusAt->Y, BusAt->Z) : std::string("nicht gefunden"));
}

void NoteBusFloor(bool AfterClear)
{
    const NetRole Role = CurrentRole();
    if (Role == NetRole::Standalone)
        return;
    const bool Client = Role == NetRole::Client;
    const ULONGLONG Now = GetTickCount64();
    if (!AfterClear)
    {
        const uintptr_t Figure = OwnFigure(Role);
        const uintptr_t Movement = MovementOf(Figure);
        const auto At = ActorLocation(Figure);
        if (!Figure || !Movement || !At)
        {
            Core::Log::Warn("Busboden: Busplatz ({}) ohne eigene Figur, keine Bodenprüfung", Client ? "Client" : "Host");
            Bus = {};
            return;
        }
        Bus = {};
        Bus.World = CurrentWorld();
        Bus.Figure = Objects::RefTo(Figure);
        Bus.Movement = Movement;
        Bus.Bus = *At;
        Bus.Since = Now;
        Bus.SinceRun = Clock.Advance(Now, !WorldRunning());
        Bus.Catches = 0;
        Bus.Tracing = true;
        // Die Testschalter gelten wie bisher nur beim Client.
        Bus.Deciding = !(Client && TestHoldOff());
        if (!Bus.Deciding)
            Core::Log::Warn("Busboden: Testschalter DDCOOP_TEST_CLIENT_BUS_HOLD_OFF, eigene Figur wird nicht gehalten");
        if (Client)
            DelayFloor(Movement, Bus.Bus);
    }
    else if (!Bus.Tracing || Bus.World != CurrentWorld() || !Objects::IsLive(Bus.Figure))
        return;
    const Floor F = ProbeFloor(Bus.Movement, Bus.Bus);
    if (!AfterClear && F.Hit)
    {
        Bus.FloorBefore = Objects::RefTo(F.Component);
        Bus.FloorOwnerBefore = Objects::RefTo(Memory::ReadPointer(F.Component + ComponentOwner).value_or(0));
    }
    // Boden vor der Freiräumung da, danach nicht: lebt er noch, und hat er Kollision?
    if (AfterClear && !F.Hit && Bus.FloorBefore.Object)
        Core::Log::Warn("Busboden: Boden nach der Freiräumung weg, Komponente lebt {}, Kollision {}, Actor lebt {}", Objects::IsLive(Bus.FloorBefore),
                        Objects::IsLive(Bus.FloorBefore) ? static_cast<int>(CollisionOf(Bus.FloorBefore.Object)) : -1,
                        Objects::IsLive(Bus.FloorOwnerBefore));
    const auto At = ActorLocation(Bus.Figure.Object);
    Core::Log::Info("Busboden: {} ({}) Modus {} bei ({:.0f}, {:.0f}, {:.0f}), Tempo Z {:.0f}, {}, {}, Weltzeit {}",
                    AfterClear ? "nach der Freiräumung" : "Busplatz,", Client ? "Client" : "Host", ModeOf(Bus.Movement), At ? At->X : 0,
                    At ? At->Y : 0, At ? At->Z : 0, VelocityOf(Bus.Movement).Z, FloorText(F), CapsuleText(Bus.Figure.Object),
                    WorldRunning() ? "läuft" : "steht");
    if (Bus.Deciding)
        Bus.Deciding = Decide(F, Now);
}

bool FigureNearBusKeep(uintptr_t Figure, const uintptr_t* Keep, int32_t Num)
{
    const auto At_ = ActorLocation(Figure);
    if (!At_ || TestAllFigures())
        return true; // Ort nicht lesbar: schonen wie bisher
    for (int32_t Index = 0; Index < Num; ++Index)
    {
        if (Keep[Index] == Figure)
            return true;
        if (const auto Other = ActorLocation(Keep[Index]); Other && KeepFigureAtBus(At_->X - Other->X, At_->Y - Other->Y, At_->Z - Other->Z))
            return true;
    }
    Core::Log::Info("Busplatz: Spielerfigur bei ({:.0f}, {:.0f}, {:.0f}) fern vom Bus, nicht auf der Schonliste", At_->X, At_->Y, At_->Z);
    return false;
}

void NoteBusClearStart(const uintptr_t* Keep, size_t Num)
{
    for (size_t Index = 0; Keep && Index < std::min<size_t>(Num, 4); ++Index)
        Core::Log::Info("Busplatz: geschont {} {}", Memory::NameOf(Memory::ReadPointer(Keep[Index] + ObjectClass).value_or(0)), SphereText(Keep[Index]));
    LevelBefore.clear();
    ForEachCurrentActor([](uintptr_t Actor) { LevelBefore.push_back(Objects::RefTo(Actor)); });
}

void NoteBusClearEnd()
{
    std::unordered_map<std::string, int> Gone;
    int Total = 0;
    for (const Objects::Ref& Actor : LevelBefore)
        if (!Objects::IsLive(Actor) || (Memory::Read<uint8_t>(Actor.Object + ActorDestroyFlags).value_or(0) & ActorBeingDestroyed))
        {
            ++Total;
            ++Gone[Memory::NameOf(Memory::ReadPointer(Actor.Object + ObjectClass).value_or(0))];
        }
    std::string Text;
    for (const auto& [Name, Count] : Gone)
        if (Text.size() < 400)
            Text += std::format("{}{} {}", Text.empty() ? ": " : ", ", Count, Name);
    Core::Log::Info("Busplatz: Freiräumung zerstörte {} von {} Actors{}", Total, LevelBefore.size(), Text);
    LevelBefore.clear();
}

void NoteRemoteRegistration(uintptr_t Controller)
{
    const auto Age = HostMapAgeMs();
    const auto Current = Map::CurrentHostMap();
    if (!HotJoinRegistration(true, Age && Current, Age.value_or(0)))
        return;
    std::erase_if(HostJoins, [](const HostJoin& J) { return J.World != CurrentWorld() || !Objects::IsLive(J.Controller); });
    for (const HostJoin& J : HostJoins)
        if (J.Controller.Object == Controller)
            return;
    std::random_device Random;
    HostJoins.push_back({Objects::RefTo(Controller), ((uint64_t(Random()) << 32) | Random()) | 1, Current->Id, CurrentWorld(), GetTickCount64()});
    Core::Log::Info("Beitritt: Remote-Controller {} s nach der eigenen Karte registriert, Client tritt der laufenden Mission bei", *Age / 1000);
}

bool SkipBusClearForJoin()
{
    return CurrentRole() == NetRole::Client && ClientJoinPending();
}

void TickBusFloor(NetRole Role)
{
    if (Role == NetRole::Standalone)
        return;
    const ULONGLONG Now = GetTickCount64();
    const uint64_t Run = Clock.Advance(Now, !WorldRunning());
    if (Role == NetRole::Client)
        TickFloorDelay();
    // hotjoin-spawn-host: Platz des Hosts erst nach der eigenen Erzeugung, sonst setzt der Busplatz die Figur wieder an den Bus.
    if (Role == NetRole::Client && ClientJoinPending() && ClientMapReady())
        ApplyJoinSpot(*ClientJoin.Received);
    if (!Bus.Tracing && !Bus.Deciding)
        return;
    if (Bus.World != CurrentWorld() || !Objects::IsLive(Bus.Figure))
    {
        Bus = {};
        return;
    }
    const Floor F = ProbeFloor(Bus.Movement, Bus.Bus);
    if (Bus.Deciding)
        Bus.Deciding = Decide(F, Now);
    if (!Bus.Tracing)
        return;
    const uint8_t Mode = ModeOf(Bus.Movement);
    const auto At = ActorLocation(Bus.Figure.Object);
    // Nach dem Loslassen doch durchgefallen: zurück an den Bus und wieder halten, bis Boden da ist.
    if (!Bus.Deciding && At && CatchAtBus(true, Bus.Catches, Run - Bus.ReleasedRun) && BusFellThrough(At->Z, Bus.StandZ))
    {
        ++Bus.Catches;
        Core::Log::Warn("Busboden: eigene Figur nach dem Loslassen bei Z {:.0f} durchgefallen (Stand Z {:.0f}), wieder am Bus gehalten ({}. Mal)",
                        At->Z, Bus.StandZ, Bus.Catches);
        Bus.Holding = false;
        Bus.SinceRun = Run;
        Bus.Deciding = Decide(Floor{}, Now); // ohne Boden: halten
        return;
    }
    // Steter Gang zählt erst nach dem Loslassen; die Messung endet frühestens dann.
    Bus.Steady = !Bus.Deciding && Mode == ModeWalking && F.Hit ? Bus.Steady + 1 : 0;
    const bool Over = !Bus.Deciding && BusFloorTraceOver(Bus.Steady, Run - Bus.ReleasedRun);
    // Jeder der ersten Frames, danach nur bei Änderung von Modus oder Boden und am Ende.
    const bool Changed = Mode != Bus.LastMode || F.Hit != Bus.LastHit;
    Bus.LastMode = Mode, Bus.LastHit = F.Hit;
    if (++Bus.Frames <= BusFloorEveryFrames || Changed || Over)
        Core::Log::Info("Busboden: Frame {}, +{} ms, Modus {}, Z {:.0f}, Tempo Z {:.0f}, {}{}", Bus.Frames, Now - Bus.Since, Mode, At ? At->Z : 0,
                        VelocityOf(Bus.Movement).Z, FloorText(F), Bus.Deciding ? ", gehalten" : "");
    if (Over)
        Bus.Tracing = false;
}
}

namespace Game::Map
{
std::optional<JoinSpot> HostJoinSpot(uint64_t Peer)
{
    using namespace Patches;
    if (CurrentRole() != NetRole::Host)
    {
        HostJoins.clear();
        return std::nullopt;
    }
    std::erase_if(HostJoins, [](const HostJoin& J) { return J.World != CurrentWorld() || !Objects::IsLive(J.Controller); });
    const uintptr_t Controller = Game::PeerController(Peer);
    const auto Found = std::find_if(HostJoins.begin(), HostJoins.end(), [Controller](const HostJoin& J) { return Controller && J.Controller.Object == Controller; });
    if (Found == HostJoins.end())
        return std::nullopt;
    const ULONGLONG Now = GetTickCount64();
    const uintptr_t HostFigure = OwnFigure(NetRole::Host);
    const auto HostAt = ActorLocation(HostFigure);
    const auto PawnField = Reflection::Property(ControllerPawnField);
    const uintptr_t ClientFigure = PawnField ? Memory::ReadPointer(Controller + PawnField->Offset).value_or(0) : 0;
    const auto ClientAt = ClientFigure ? ActorLocation(ClientFigure) : std::nullopt;
    const double Apart = HostAt && ClientAt ? Distance(*HostAt, *ClientAt) : 0;
    switch (NextJoinStep(Now - Found->Since, HostAt && ClientAt, Apart))
    {
    case JoinStep::Arrived:
        Core::Log::Info("Beitritt: Client-Figur steht nach {} s bei der Host-Figur ({:.0f} Einheiten)", (Now - Found->Since) / 1000, Apart);
        HostJoins.erase(Found);
        return std::nullopt;
    case JoinStep::GiveUp:
        Core::Log::Warn("Beitritt: Client-Figur nach {} s nicht bei der Host-Figur ({:.0f} Einheiten), Host schickt keinen Platz mehr",
                        JoinGiveUpMs / 1000, Apart);
        HostJoins.erase(Found);
        return std::nullopt;
    case JoinStep::Send:
        break;
    }
    std::string How;
    const auto Spot = HostFigure ? FindJoinSpot(HostFigure, How) : std::nullopt;
    if (!Spot)
        return std::nullopt;
    static uint64_t Logged = 0;
    if (Logged != Found->Id)
        Core::Log::Info("Beitritt: Platz neben der Host-Figur bei ({:.0f}, {:.0f}, {:.0f}): {}", Spot->X, Spot->Y, Spot->Z, How);
    Logged = Found->Id;
    return JoinSpot{Found->Id, Found->MapId, static_cast<int32_t>(std::lround(Spot->X)), static_cast<int32_t>(std::lround(Spot->Y)),
                    static_cast<int32_t>(std::lround(Spot->Z))};
}

void SetHostJoinSpot(std::optional<JoinSpot> Value)
{
    using namespace Patches;
    if (Value && (!ClientJoin.Received || ClientJoin.Received->Id != Value->Id))
        Core::Log::Info("Beitritt: Host schickt Platz neben seiner Figur ({}, {}, {}) für Karte {}", Value->X, Value->Y, Value->Z,
                        Value->MapId == ClientUsedMapId() || !ClientUsedMapId() ? "dieser Mission" : "einer anderen Mission");
    ClientJoin.Received = Value;
}
}
