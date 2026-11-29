// Client: gemeinsame Kamera ohne GameMode, Bodenfix für die Bewegung und die Kamera als ViewTarget. Aus Spike Camera.cpp.
#include <windows.h>

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "Core/Hooks.h"
#include "Core/Log.h"
#include "Game/FlightRecorder.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchPolicy.h"
#include "Game/PatchRuntime.h"
#include "Game/Reflection.h"
#include "Game/TileFloorPolicy.h"

namespace Game::Patches
{
namespace
{
constexpr uintptr_t CameraPlayersFunction = 0x5A144D0;
constexpr uintptr_t ArrayResizeGrow = 0x1272700;
constexpr uintptr_t CameraGameMode = 0x318;
constexpr uintptr_t PlayerStatePawn = 0x320;
constexpr uintptr_t CharacterMovementBase = 0x350;
constexpr uintptr_t ComponentMobility = 0x1AB;
constexpr uint8_t MobilityStatic = 0;
constexpr uint8_t MobilityMovable = 2;
constexpr uintptr_t ActorReplicatesBits = 0x5B;
constexpr uint8_t ReplicatesBit = 0x08;
constexpr uintptr_t ControllerPlayer = 0x348;
constexpr uintptr_t ControllerCameraManager = 0x360;
constexpr uintptr_t CameraManagerViewTarget = 0x340;
// UInViewportMovementRestrictor::PreProcessMovementInput: PlayerArray.Num über MissionGameState ohne Null-Prüfung.
constexpr uintptr_t RestrictorCountSite = 0x5A1E76C;
constexpr uintptr_t RestrictorSkip = 0x5A1E828;
constexpr uintptr_t RestrictorContinue = 0x5A1E779;
constexpr uintptr_t RestrictorMissionGameState = 0x110;

struct PointerArray
{
    uintptr_t* Data;
    int32_t Num;
    int32_t Max;
};

using CameraPlayersFn = PointerArray*(__fastcall*)(uintptr_t, PointerArray*);
CameraPlayersFn OriginalCameraPlayers = nullptr;

// Späte Umstellungen je Besitzerklasse, nur die erste ins Log (opt-kamera-ruck).
std::unordered_map<std::string, uint32_t> LateFloors;

// Bewegliche Böden lassen den Client relativ zum Boden senden. Die Bodenkacheln sind nicht repliziert, der Host liest
// die Werte als Weltposition. Static erzwingt Weltkoordinaten.
void MakeFloorStatic(uintptr_t Pawn)
{
    const auto Floor = Memory::ReadPointer(Pawn + CharacterMovementBase);
    const auto Owner = Floor ? Memory::ReadPointer(*Floor + Offsets::UObject::Outer) : std::nullopt;
    if (!Owner || Memory::Read<uint8_t>(*Floor + ComponentMobility) != MobilityMovable)
        return;
    if (Memory::Read<uint8_t>(*Owner + ActorReplicatesBits).value_or(ReplicatesBit) & ReplicatesBit)
        return;
    Memory::WriteBytes(*Floor + ComponentMobility, &MobilityStatic, 1);
    const std::string OwnerClass = Memory::NameOf(Memory::ReadPointer(*Owner + Offsets::UObject::Class).value_or(0));
    if (LateFloors.size() < 256 && ++LateFloors[OwnerClass] == 1)
        Core::Log::Info("Kamera: Boden erst unter der Figur statisch gemacht, {} ({}), Bauteil {}, MapTile {}", OwnerClass,
                        Memory::NameOf(*Owner), Memory::NameOf(Memory::ReadPointer(*Floor + Offsets::UObject::Class).value_or(0)),
                        Objects::IsA(*Owner, "MapTile"));
}

const Reflection::FieldSpec RootComponentSpec{"/Script/Engine", "Actor", "RootComponent", "ObjectProperty", 8};
const Reflection::FieldSpec AttachChildrenSpec{"/Script/Engine", "SceneComponent", "AttachChildren", "ArrayProperty", 16};
constexpr size_t TilePartLimit = 4096;

// Kacheln der aktuellen Welt, die schon vorbereitet sind.
struct PreparedTiles
{
    uintptr_t World = 0;
    std::unordered_set<uintptr_t> Done;
    std::unordered_map<uintptr_t, bool> TileClasses; // Urteil je Klasse, damit nicht jeder Actor jede Sekunde einen Namen kostet
};
PreparedTiles Tiles;

// Mesh-Bauteile einer Kachel statisch, vom RootComponent über AttachChildren, nur solche mit der Kachel als Outer.
// Liefert die Zahl der umgestellten Bauteile.
size_t PrepareTile(uintptr_t Tile)
{
    const auto Root = Reflection::Property(RootComponentSpec);
    const auto Children = Reflection::Property(AttachChildrenSpec);
    const uintptr_t First = Root ? Memory::ReadPointer(Tile + Root->Offset).value_or(0) : 0;
    if (!First || !Children)
        return 0;
    size_t Changed = 0;
    std::vector<uintptr_t> Open{First};
    for (size_t i = 0; i < Open.size(); ++i)
    {
        const uintptr_t Node = Open[i];
        const bool Own = Memory::ReadPointer(Node + Offsets::UObject::Outer).value_or(0) == Tile;
        const uint8_t Mobility = Memory::Read<uint8_t>(Node + ComponentMobility).value_or(MobilityStatic);
        if (PrepareTilePart(Mobility, Own, Memory::NameOf(Memory::ReadPointer(Node + Offsets::UObject::Class).value_or(0))) &&
            Memory::WriteBytes(Node + ComponentMobility, &MobilityStatic, 1))
            ++Changed;
        if (!Own)
            continue; // Bauteile eines Kind-Actors bleiben, wie sie sind
        const uintptr_t Data = Memory::ReadPointer(Node + Children->Offset).value_or(0);
        const int32_t Num = Memory::Read<int32_t>(Node + Children->Offset + 8).value_or(0);
        for (int32_t c = 0; Data && c < Num && Open.size() < TilePartLimit; ++c)
            if (const uintptr_t Child = Memory::ReadPointer(Data + 8 * c).value_or(0))
                Open.push_back(Child);
    }
    return Changed;
}

// Client, jede Sekunde: neue Kacheln der Welt vorbereiten, bevor eine Figur sie betritt. MakeFloorStatic bleibt als
// Rückfall für andere Böden und für Kacheln, die schon vor dem ersten Durchlauf betreten wurden.
void PrepareTiles(uintptr_t World, uintptr_t Level)
{
    if (Tiles.World != World)
        Tiles = {World, {}, {}};
    size_t NewTiles = 0, Parts = 0;
    Objects::ForEachLevelActor(Level, [&](uintptr_t Actor)
    {
        if (Tiles.Done.contains(Actor))
            return;
        const uintptr_t Class = Memory::ReadPointer(Actor + Offsets::UObject::Class).value_or(0);
        auto Known = Tiles.TileClasses.find(Class);
        if (Known == Tiles.TileClasses.end())
            Known = Tiles.TileClasses.emplace(Class, TileActor(Memory::NameOf(Class), Objects::IsA(Actor, "MapTile"), false)).first;
        const bool Replicates = Memory::Read<uint8_t>(Actor + ActorReplicatesBits).value_or(ReplicatesBit) & ReplicatesBit;
        if (!Known->second || Replicates)
            return;
        Tiles.Done.insert(Actor);
        ++NewTiles;
        Parts += PrepareTile(Actor);
    });
    if (NewTiles)
        Core::Log::Info("Kamera: {} Kacheln vorab statisch gemacht, {} Bauteile (zusammen {} Kacheln in dieser Welt)", NewTiles,
                        Parts, Tiles.Done.size());
}

// Die Kamera holt ihre Spieler aus GameMode->SpawnedPlayers. Der Client hat keinen GameMode, also kommen sie aus der
// replizierten PlayerArray.
PointerArray* __fastcall CameraPlayersHook(uintptr_t Camera, PointerArray* Out)
{
    if (Memory::ReadPointer(Camera + CameraGameMode))
    {
        PointerArray* Players = OriginalCameraPlayers(Camera, Out);
        FlightRecorder::OnCameraPlayers(Camera, true, Players->Data, Players->Num, Players->Num);
        return Players;
    }
    Out->Data = nullptr;
    Out->Num = 0;
    Out->Max = 0;
    const uintptr_t World = CurrentWorld();
    // Erster Durchlauf gleich im ersten Bild der Welt: Die Figur steht schon beim Start auf einer Kachel, der Sekundentakt
    // käme bis zu 1 s zu spät.
    if (World && Tiles.World != World)
        if (const uintptr_t Level = Memory::ReadPointer(World + Offsets::UWorld::PersistentLevel).value_or(0))
            PrepareTiles(World, Level);
    const uintptr_t GameState = World ? Memory::ReadPointer(World + Offsets::UWorld::GameState).value_or(0) : 0;
    if (!GameState)
    {
        FlightRecorder::OnCameraPlayers(Camera, false, Out->Data, Out->Num, -1);
        return Out;
    }
    using ResizeGrowFn = int32_t(__fastcall*)(uint32_t, PointerArray*, int32_t*);
    const auto ResizeGrow = reinterpret_cast<ResizeGrowFn>(At(ArrayResizeGrow));
    const uintptr_t States = Memory::ReadPointer(GameState + Offsets::AGameStateBase::PlayerArray).value_or(0);
    const int32_t Count = Memory::Read<int32_t>(GameState + Offsets::AGameStateBase::PlayerArray + 8).value_or(0);
    for (int32_t i = 0; States && i < Count && i < 16; ++i)
    {
        const auto State = Memory::ReadPointer(States + 8 * i);
        const auto Pawn = State ? Memory::ReadPointer(*State + PlayerStatePawn) : std::nullopt;
        if (!Pawn)
            continue;
        MakeFloorStatic(*Pawn);
        const int32_t Index = Out->Num == Out->Max ? ResizeGrow(0x808, Out, &Out->Max) : Out->Num;
        Out->Num = Index + 1;
        Out->Data[Index] = *Pawn;
    }
    FlightRecorder::OnCameraPlayers(Camera, false, Out->Data, Out->Num, Count);
    return Out;
}

bool CheckCamera()
{
    return Code::Expect(At(CameraPlayersFunction), {0x48, 0x89, 0x5C, 0x24, 0x18}, "in der Kamera");
}

bool ApplyCamera(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(CameraPlayersFunction)), reinterpret_cast<void*>(&CameraPlayersHook),
                                reinterpret_cast<void**>(&OriginalCameraPlayers));
}

// Beim Client landet die gemeinsame Kamera nicht als ViewTarget, er schaut sonst aus der eigenen Figur. Nur der lokale
// Controller (mit LocalPlayer) und die Kamera der aktuellen Welt zählen, alte Objekte leben nach der Reise noch.
void ViewThroughSharedCamera(uintptr_t Camera, uintptr_t Controller)
{
    const uintptr_t Manager = Controller ? Memory::ReadPointer(Controller + ControllerCameraManager).value_or(0) : 0;
    if (!Camera || !Manager)
        return;
    const uintptr_t Current = Memory::ReadPointer(Manager + CameraManagerViewTarget).value_or(0);
    if (Current == Camera)
        return;
    static const uintptr_t Function = Objects::FindObject("SetViewTargetWithBlend", "PlayerController");
    if (!Function)
        return;
    struct
    {
        uintptr_t Target;
        float BlendTime;
        uint8_t BlendFunction;
        float BlendExponent;
        bool LockOutgoing;
    } Params{Camera, 0.f, 0, 0.f, false};
    Objects::ProcessEvent(Controller, Function, &Params);
    Core::Log::Info("Kamera: gemeinsame Kamera gesetzt, vorher {}", Current ? Memory::NameOf(Current) : std::string("keine"));
}

bool CheckRestrictor()
{
    return Code::Expect(At(RestrictorCountSite), {0x83, 0xB8, 0xC8, 0x02, 0x00, 0x00, 0x01, 0x0F, 0x8E, 0xAF, 0x00, 0x00, 0x00},
                        "im Bewegungs-Restrictor");
}

// Ohne MissionGameState stürzt die erste Bewegungseingabe ab. Mit dem Wächter bremst der Restrictor dann nicht, bis die Mod den
// GameState nachgetragen hat (TickClientCamera).
bool ApplyRestrictor(Code::Writer& Code)
{
    uint8_t* Cave = Code.Here();
    EmitRestrictorGuard(Code, At(RestrictorSkip), At(RestrictorContinue));
    return !Code.Failed() && Code::WriteJump(At(RestrictorCountSite), Cave);
}

// Restrictor der aktuellen Welt, damit nicht jede Sekunde danach gesucht wird. Gilt, solange Welt und Platz im Objekt-Array passen.
struct RestrictorCache
{
    uintptr_t World = 0;
    uintptr_t Object = 0;
    int32_t Index = -1;
    // Welt ohne Restrictor (etwa MetaBase): erst nach ein paar Sekunden erneut suchen.
    ULONGLONG RetryAt = 0;
} Restrictor;

bool RestrictorKnown(uintptr_t World)
{
    return Restrictor.World == World && Restrictor.Index >= 0 && Objects::At(Restrictor.Index) == Restrictor.Object;
}

// Client: Der Restrictor liest den GameState nur in BeginPlay. Kam der GameState später, trägt die Mod ihn nach, sobald er da
// ist, damit die Kamera-Bremse wieder greift. Bis dahin bremst er dank des Wächters nicht.
// Das Feld ist ein TObjectPtr. Der rohe Schreibzugriff ist hier unbedenklich, weil die Welt denselben GameState ohnehin hält
// und die Speicherbereinigung ihn deshalb nie über dieses Feld allein am Leben halten muss.
void RepairRestrictor(uintptr_t GameState)
{
    if (!Restrictor.Object || !GameState || !IsA(GameState, "DDMissionGameState"))
        return;
    const uintptr_t Current = Memory::ReadPointer(Restrictor.Object + RestrictorMissionGameState).value_or(0);
    if (Current == GameState)
        return;
    if (Memory::WriteBytes(Restrictor.Object + RestrictorMissionGameState, &GameState, sizeof(GameState)))
        Core::Log::Info("Restrictor: MissionGameState nachgetragen, vorher {}", Current ? "veraltet" : "leer");
}

// Ein Durchlauf über das Objekt-Array je Sekunde: Kamera und lokaler Controller liegen direkt im PersistentLevel, der Restrictor
// ist eine Komponente eines Actors dort. Den Klassennamen holt die Schleife erst nach der billigen Outer-Prüfung, den
// Restrictor sucht sie nur, solange er für diese Welt noch nicht bekannt ist.
void TickClientCamera()
{
    const uintptr_t World = CurrentWorld();
    const uintptr_t Level = World ? Memory::ReadPointer(World + Offsets::UWorld::PersistentLevel).value_or(0) : 0;
    if (!Level)
        return;
    bool FindRestrictor = !RestrictorKnown(World) && (Restrictor.World != World || GetTickCount64() >= Restrictor.RetryAt);
    if (FindRestrictor)
        Restrictor = {World, 0, -1, GetTickCount64() + 5000};
    uintptr_t Camera = 0, Controller = 0;
    // Kamera und Controller sind Actors des Levels, dessen Liste ist viel kürzer als das Objekt-Array (host-lagspike).
    Objects::ForEachLevelActor(Level, [&](uintptr_t Object)
    {
        if (Camera && Controller)
            return;
        const std::string Class = Memory::NameOf(Memory::ReadPointer(Object + Offsets::UObject::Class).value_or(0));
        if (!Camera && Class == "BP_PlayerCameraActor_C")
            Camera = Object;
        else if (!Controller && Class == "BP_DDPlayerController_C" && Memory::ReadPointer(Object + ControllerPlayer))
            Controller = Object;
    });
    // Der Begrenzer ist eine Komponente, kein Actor: nur suchen, solange er fehlt, höchstens alle 5 s.
    const int32_t Total = FindRestrictor ? Objects::Count() : 0;
    for (int32_t i = 0; i < Total && FindRestrictor; ++i)
    {
        const uintptr_t Object = Objects::At(i);
        const uintptr_t Outer = Object ? Memory::ReadPointer(Object + Offsets::UObject::Outer).value_or(0) : 0;
        if (!Outer || Outer == Level)
            continue;
        if (Memory::ReadPointer(Outer + Offsets::UObject::Outer).value_or(0) == Level &&
            !(Memory::Read<uint32_t>(Object + Offsets::UObject::Flags).value_or(0) & Offsets::UObject::ClassDefaultObjectFlag) &&
            Memory::NameOf(Memory::ReadPointer(Object + Offsets::UObject::Class).value_or(0)) == "InViewportMovementRestrictor")
        {
            Restrictor = {World, Object, i, 0};
            FindRestrictor = false;
        }
    }
    PrepareTiles(World, Level);
    ViewThroughSharedCamera(Camera, Controller);
    RepairRestrictor(Memory::ReadPointer(World + Offsets::UWorld::GameState).value_or(0));
}

// Je Patch die benutzten Adressen der Signaturtabelle, erzeugt von tools/patch_signatures.py sites.
constexpr uintptr_t CameraSites[] = {ArrayResizeGrow, CameraPlayersFunction};
constexpr uintptr_t RestrictorSites[] = {RestrictorCountSite, RestrictorContinue, RestrictorSkip};
const Patch List[] = {
    {"Kamera ohne GameMode", &CheckCamera, &ApplyCamera, CameraSites},
    {"Bewegungs-Restrictor ohne GameState", &CheckRestrictor, &ApplyRestrictor, RestrictorSites},
};
}

std::span<const Patch> CameraPatches()
{
    return List;
}

void TickCamera(NetRole Role, bool Second)
{
    // Das Spiel setzt das ViewTarget beim Possess wieder auf die Figur, deshalb jede Sekunde.
    if (Role == NetRole::Client && Second)
        TickClientCamera();
}
}
