#include "Game/AirdropAdapter.h"

#include <chrono>
#include <cmath>
#include <map>
#include <string_view>
#include <set>
#include "Core/Dispatcher.h"
#include "Core/Log.h"
#include "Game/AirdropPolicy.h"
#include "Game/FmodSound.h"
#include "Game/InventoryEditPlan.h"
#include "Game/Memory.h"
#include "Game/NetworkObjects.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchRuntime.h"
#include "Game/Reflection.h"

#ifdef DDCOOP_WITH_SDK
#pragma warning(push, 0)
#include <SDK/DDSurvivors_classes.hpp>
#include <SDK/BP_Airdrop_Lootable_classes.hpp>
#pragma warning(pop)
static_assert(offsetof(SDK::ACrate, bIsOpened) == 0x2A8);
static_assert(offsetof(SDK::ACrate, bMapLootDistributionReady) == 0x2A9);
static_assert(offsetof(SDK::ARewardChest, CanBeOpened) == 0x2E1);
static_assert(offsetof(SDK::ABP_Airdrop_Lootable_C, SK_AirDropAnimMerged) == 0x358);
static_assert(offsetof(SDK::ABP_Airdrop_Lootable_C, LootableReady) == 0x360);
#endif

namespace Game
{
namespace
{
bool Ready(NetRole Role)
{
    return Core::GameThread().IsDrainThread() && Patches::CurrentState() == Patches::State::Active && Patches::CurrentRole() == Role;
}
bool Airdrop(uintptr_t Actor)
{
    const uintptr_t World = Patches::CurrentWorld();
    const auto Level = World ? Memory::ReadPointer(World + Offsets::UWorld::PersistentLevel) : std::nullopt;
    const auto Flags = Memory::Read<uint32_t>(Actor + Offsets::UObject::Flags);
    return Level && Flags && !(*Flags & 0x30) && Memory::ReadPointer(Actor + Offsets::UObject::Outer) == Level &&
           !(Memory::Read<uint8_t>(Actor + 0x5D).value_or(2) & 2) && Objects::IsA(Actor, "BP_Airdrop_Lootable_C");
}
// client-truhe-fehlt: Kartenkiste (ACrate ohne RewardChest), lebend, im Level der Welt.
bool MapCrate(uintptr_t Actor)
{
    const uintptr_t World = Patches::CurrentWorld();
    const auto Level = World ? Memory::ReadPointer(World + Offsets::UWorld::PersistentLevel) : std::nullopt;
    const auto Flags = Memory::Read<uint32_t>(Actor + Offsets::UObject::Flags);
    return Level && Flags && !(*Flags & 0x30) && !(*Flags & 0x18000) && Memory::ReadPointer(Actor + Offsets::UObject::Outer) == Level &&
           Objects::IsA(Actor, "Crate") && !Objects::IsA(Actor, "RewardChest");
}
bool Call(uintptr_t Object, const char* Owner, const char* Name, void* Params = nullptr);

// client-truhe-fehlt: Felder der Kartenkisten per Reflexion.
constexpr Reflection::FieldSpec CrateOpenSound{"/Script/DDSurvivors", "Crate", "OpenSoundEvent", "ObjectProperty", 8};
constexpr Reflection::FieldSpec ActorChildren{"/Script/Engine", "Actor", "Children", "ArrayProperty", 16};
constexpr Reflection::FieldSpec LootSpotRarity{"/Script/DDSurvivors", "LootSpot", "HighestContainedVisualRarity", "ObjectProperty", 8};
constexpr const char* CrateBlueprint = "BP_MAIN_lootbox2_C"; // Elternklasse aller BP_INST_loot*-Varianten

// Host: Seltenheit, die die Kiste zeigt. Sie steht an ihrem Child Actor BP_ChestLootSpot_C (ALootSpot); 0 = keine.
uint32_t MapCrateRarity(uintptr_t Crate)
{
    const auto Children = Reflection::Property(ActorChildren);
    const auto Rarity = Reflection::Property(LootSpotRarity);
    if (!Children || !Rarity)
        return 0;
    const uintptr_t Data = Memory::ReadPointer(Crate + Children->Offset).value_or(0);
    const int32_t Count = Memory::Read<int32_t>(Crate + Children->Offset + 8).value_or(0);
    for (int32_t i = 0; Data && i < Count && i < 16; ++i)
        if (const uintptr_t Child = Memory::ReadPointer(Data + i * sizeof(uintptr_t)).value_or(0); Child && Objects::IsA(Child, "LootSpot"))
            if (const uintptr_t Value = Memory::ReadPointer(Child + Rarity->Offset).value_or(0); Value && Objects::IsA(Value, "Rarity"))
                return InventoryEdit::NameHash(Memory::NameOf(Value));
    return 0;
}

// Client: URarity zum Namens-Hash. Die Assets sind auf beiden Seiten geladen; bei einem Fehltreffer höchstens alle 30 s neu suchen.
uintptr_t RarityByHash(uint32_t Hash)
{
    static std::map<uint32_t, uintptr_t> Known;
    static auto NextScan = std::chrono::steady_clock::time_point{};
    auto Found = Known.find(Hash);
    if (Found != Known.end() && Objects::IsA(Found->second, "Rarity") && InventoryEdit::NameHash(Memory::NameOf(Found->second)) == Hash)
        return Found->second;
    if (std::chrono::steady_clock::now() < NextScan)
        return 0;
    NextScan = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    Known.clear();
    for (int32_t i = 0, Count = Objects::Count(); i < Count; ++i)
        if (const uintptr_t Object = Objects::At(i); Object && !(Memory::Read<uint32_t>(Object + Offsets::UObject::Flags).value_or(0x10) & 0x30) &&
            Objects::IsA(Object, "Rarity"))
            Known[InventoryEdit::NameHash(Memory::NameOf(Object))] = Object;
    Found = Known.find(Hash);
    return Found != Known.end() ? Found->second : 0;
}

bool Call(uintptr_t Object, const char* Owner, const char* Name, void* Params)
{
    if (!Object)
        return false;
    const auto Flags = Memory::Read<uint32_t>(Object + Offsets::UObject::Flags);
    if (!Flags || (*Flags & 0x18000))
        return false;
    static std::map<std::pair<std::string_view, std::string_view>, uintptr_t> Functions;
    auto& Function = Functions[{Owner, Name}];
    if (!Function)
        Function = Objects::FindObject(Name, Owner); // Ausschliesslich native, mit ihren Klassen geladene UFunctions.
    if (!Function)
        return false;
    Objects::ProcessEvent(Object, Function, Params);
    return true;
}
bool SingleAnimation(uintptr_t Mesh)
{
    uint8_t Mode = 255;
    return Call(Mesh, "SkeletalMeshComponent", "GetAnimationMode", &Mode) && Mode == 1;
}

// opt-airdrop-sound: Der Sound steht als Literal im Graphen von BP_Airdrop_Lootable_C, darum über seinen Pfad.
constexpr std::string_view LandingSoundPath = "/Game/FMOD/Events/SFX/Environment_FX/PlaceAirdrop.PlaceAirdrop";

void PlayLandingSound(uintptr_t Crate, const AirdropView& Value)
{
    static Objects::Ref Event;
    static unsigned Played = 0, Silent = 0;
    if (!Objects::IsLive(Event))
    {
        const uintptr_t Loaded = Objects::LoadAsset(LandingSoundPath);
        Event = Loaded && Objects::IsA(Loaded, "FMODEvent") ? Objects::RefTo(Loaded) : Objects::Ref{};
    }
    const bool Ok = Event.Object && FmodSound::PlayAtActor(Crate, Event.Object);
    ++(Ok ? Played : Silent);
    Core::Log::Info("Airdrop-Landesound: Client {} (Animation {}, Position {:.2f}, bereit {}), bisher gespielt {}, ohne Sound {}",
                    Ok ? "spielt PlaceAirdrop lokal" : "konnte PlaceAirdrop nicht starten", Value.HasAnimation, Value.Position,
                    Value.Ready, Played, Silent);
}
}

void PrepareAirdropReplication()
{
    if (!Ready(NetRole::Host))
        return;
    static auto Next = std::chrono::steady_clock::now();
    if (std::chrono::steady_clock::now() < Next)
        return;
    Next = std::chrono::steady_clock::now() + std::chrono::seconds(1);
    // Airdrops liegen im Level der Welt; dessen Actor-Liste statt des ganzen Objekt-Arrays (host-lagspike).
    const uintptr_t World = Patches::CurrentWorld();
    const uintptr_t Level = World ? Memory::ReadPointer(World + Offsets::UWorld::PersistentLevel).value_or(0) : 0;
    static unsigned CratesReplicated = 0;
    Objects::ForEachLevelActor(Level, [](uintptr_t Actor)
    {
        // client-truhe-fehlt: Kartenkisten nur mit Actor-Replikation. Ihr Ort kommt mit dem Spawn beim Client an, sie stehen still.
        if (MapCrate(Actor))
        {
            if (!MapCrateNeedsReplication(true, false, Memory::Read<uint8_t>(Actor + 0x168).value_or(0), true,
                                          (Memory::Read<uint8_t>(Actor + 0x5B).value_or(8) & 8) != 0))
                return;
            bool Enabled = true;
            if (Call(Actor, "Actor", "SetReplicates", &Enabled))
            {
                Call(Actor, "Actor", "ForceNetUpdate");
                Core::Log::Info("Kartenkiste: Actor-Replikation aktiviert ({} in dieser Sitzung)", ++CratesReplicated);
            }
            return;
        }
        if (!Airdrop(Actor) || Memory::Read<uint8_t>(Actor + 0x168).value_or(0) != 3)
            return;
        bool Enabled = true, Changed = false;
        if (!(Memory::Read<uint8_t>(Actor + 0x5B).value_or(0) & 8))
            Changed |= Call(Actor, "Actor", "SetReplicates", &Enabled);
        if (!(Memory::Read<uint8_t>(Actor + 0x58).value_or(0) & 0x10))
            Changed |= Call(Actor, "Actor", "SetReplicateMovement", &Enabled);
        if (Changed)
        {
            Call(Actor, "Actor", "FlushNetDormancy");
            Call(Actor, "Actor", "ForceNetUpdate");
            Core::Log::Info("Airdrop: Actor- und Bewegungsreplikation aktiviert");
        }
    });
}

std::optional<std::vector<AirdropView>> ReadAirdropViews()
{
    if (!Ready(NetRole::Host))
        return std::nullopt;
    const auto Entries = ReadNetworkObjects();
    if (!Entries)
        return std::nullopt;
    std::vector<AirdropView> Values;
    for (const auto& Entry : *Entries)
    {
        if (MapCrate(Entry.Object))
        {
            // client-truhe-fehlt: nur der Öffnungszustand. Felder hinter ACrate gehören bei Kartenkisten zu anderen Daten.
            const auto Opened = Memory::Read<uint8_t>(Entry.Object + 0x2A8);
            if (!Opened || Values.size() >= 64)
                return std::nullopt;
            AirdropView Value{Entry.Guid, *Opened != 0};
            Value.MapCrate = true;
            Value.Rarity = MapCrateRarity(Entry.Object);
            Values.push_back(Value);
            continue;
        }
        if (!Airdrop(Entry.Object))
            continue;
        const auto Opened = Memory::Read<uint8_t>(Entry.Object + 0x2A8);
        const auto Lootable = Memory::Read<uint8_t>(Entry.Object + 0x360);
        const auto Flags = Memory::Read<uint8_t>(Entry.Object + 0x58);
        if (!Opened || !Lootable || !Flags || Values.size() >= 64)
            return std::nullopt;
        AirdropView Value{Entry.Guid, *Opened != 0, *Lootable != 0};
        Value.Hidden = (*Flags & 0x80) != 0;
        const uintptr_t Mesh = Memory::ReadPointer(Entry.Object + 0x358).value_or(0);
        if (SingleAnimation(Mesh))
        {
            bool Playing = false;
            float Position = 0;
            if (Call(Mesh, "SkeletalMeshComponent", "GetPosition", &Position) &&
                Call(Mesh, "SkeletalMeshComponent", "IsPlaying", &Playing) && std::isfinite(Position) && Position >= 0 && Position < 36000)
            {
                Value.HasAnimation = true;
                Value.Playing = Playing;
                Value.Position = Position;
            }
        }
        Values.push_back(Value);
    }
    return Values;
}

namespace
{
// client-truhe-fehlt, Client: Kopie einer Kartenkiste nach dem Bild des Hosts. Nie OpenCrate; den Inhalt erzeugt und bucht der Host.
void ShowMapCrate(uintptr_t Crate, const AirdropView& Value, bool& SeenClosed, uint32_t& AppliedRarity)
{
    const bool Blueprint = Objects::IsA(Crate, CrateBlueprint);
    if (Value.Rarity && Value.Rarity != AppliedRarity && Blueprint)
        if (uintptr_t Rarity = RarityByHash(Value.Rarity); Rarity && Call(Crate, CrateBlueprint, "SetMapLootContainedRarity", &Rarity))
        {
            AppliedRarity = Value.Rarity;
            Core::Log::Info("Kartenkiste: Seltenheit {} vom Host übernommen", Memory::NameOf(Rarity));
        }
    const auto Action = MapCrateOpenAction(SeenClosed, Value.Opened, Memory::Read<uint8_t>(Crate + 0x2A8).value_or(1) != 0,
                                           Memory::Read<uint8_t>(Crate + 0x168).value_or(3));
    if (Action == MapCrateOpen::Play && Blueprint)
    {
        // Deckel-Animation wie beim Host; der Blueprint ruft SpawnLoot nur mit Autorität. Dann der Ton, den beim Host OpenCrate startet.
        uintptr_t Character = 0;
        Call(Crate, CrateBlueprint, "OnPlayCrateOpenImpl", &Character);
        const auto Sound = Reflection::Property(CrateOpenSound);
        const bool Played = Sound && FmodSound::PlayAtActor(Crate, Memory::ReadPointer(Crate + Sound->Offset).value_or(0));
        const uint8_t Opened = 1; // nur der Zustand; SetIsOpened würde die laufende Animation ans Ende setzen
        Memory::WriteBytes(Crate + 0x2A8, &Opened, 1);
        Core::Log::Info("Kartenkiste: vom Host geöffnet, Kopie des Clients öffnet mit Animation, Ton {}", Played ? "gespielt" : "fehlt");
    }
    else if (Action != MapCrateOpen::None && Call(Crate, "Crate", "SetIsOpened"))
        Core::Log::Info("Kartenkiste: schon offen angetroffen, Kopie des Clients zeigt sie offen");
}
}

unsigned ShowAirdropViews(const std::vector<AirdropView>& Values, uint64_t LocalGeneration)
{
    if (!Ready(NetRole::Client) || Values.size() > 64 || !LocalGeneration)
        return 0;
    const auto Entries = ReadNetworkObjects();
    if (!Entries)
        return 0;
    static uint64_t Generation = 0;
    static std::set<uint64_t> Controlled;
    static std::map<uint64_t, AirdropLanding> Landings;
    static std::map<uint64_t, bool> CratesSeenClosed;
    static std::map<uint64_t, uint32_t> CrateRarities;
    if (Generation != LocalGeneration)
    {
        Controlled.clear();
        Landings.clear();
        CratesSeenClosed.clear();
        CrateRarities.clear();
        Generation = LocalGeneration;
    }
    std::set<uint64_t> Present;
    for (const auto& Value : Values)
    {
        Present.insert(Value.Guid);
        Controlled.insert(Value.Guid);
    }
    // Ein Host-Airdrop kann beim Oeffnen bereits vor dem naechsten Snapshot verschwinden.
    // Nur zuvor zugeordnete Kopien ausblenden; keine Oeffnung/Belohnung aus Abwesenheit erfinden.
    for (const auto& Entry : *Entries)
        if (Controlled.contains(Entry.Guid) && !Present.contains(Entry.Guid) && Airdrop(Entry.Object))
        {
            bool Hidden = true, Collision = false;
            Call(Entry.Object, "Actor", "SetActorHiddenInGame", &Hidden);
            Call(Entry.Object, "Actor", "SetActorEnableCollision", &Collision);
        }
    unsigned Shown = 0;
    for (const auto& Value : Values)
        for (const auto& Entry : *Entries)
        {
            if (Entry.Guid == Value.Guid && MapCrate(Entry.Object))
            {
                ShowMapCrate(Entry.Object, Value, CratesSeenClosed[Value.Guid], CrateRarities[Value.Guid]);
                ++Shown;
                break;
            }
            if (Entry.Guid != Value.Guid || !Airdrop(Entry.Object) || Memory::Read<uint8_t>(Entry.Object + 0x168).value_or(3) == 3)
                continue;
            const bool NotReadyForGameplay = false;
            bool Hidden = Value.Hidden, Collision = false;
            Call(Entry.Object, "Actor", "SetActorHiddenInGame", &Hidden);
            Call(Entry.Object, "Actor", "SetActorEnableCollision", &Collision);
            Memory::WriteBytes(Entry.Object + 0x2A9, &NotReadyForGameplay, 1);
            Memory::WriteBytes(Entry.Object + 0x2E1, &NotReadyForGameplay, 1);
            Memory::WriteBytes(Entry.Object + 0x360, &Value.Ready, 1);
            if (Value.Opened && !Memory::Read<uint8_t>(Entry.Object + 0x2A8).value_or(1))
                Call(Entry.Object, "Crate", "SetIsOpened"); // Nur Synchronisations-/Anzeigeweg, nicht OpenCrate/Choices.
            if (!Airdrop(Entry.Object))
                continue;
            const uintptr_t Mesh = Memory::ReadPointer(Entry.Object + 0x358).value_or(0);
            if (Value.HasAnimation && std::isfinite(Value.Position) && Value.Position >= 0 && Value.Position < 36000 && SingleAnimation(Mesh))
            {
                bool Playing = false;
                Call(Mesh, "SkeletalMeshComponent", "IsPlaying", &Playing);
                if (Playing != Value.Playing)
                {
                    bool Loop = false;
                    Call(Mesh, "SkeletalMeshComponent", Value.Playing ? "Play" : "Stop", Value.Playing ? &Loop : nullptr);
                }
                struct Params { float Position; bool FireNotifies = false; uint8_t Pad[3]{}; } Position{Value.Position};
                Call(Mesh, "SkeletalMeshComponent", "SetPosition", &Position); // Keine Animation-Notifies nachspielen.
            }
            // opt-airdrop-sound: erst nach dem Abgleich, damit die Kopie am Ort der Kiste steht und sichtbar ist.
            if (AirdropLandingSound(Landings[Value.Guid], Value.Ready, Value.HasAnimation, Value.Position) && !Value.Hidden)
                PlayLandingSound(Entry.Object, Value);
            ++Shown;
            break;
        }
    return Shown;
}
}
