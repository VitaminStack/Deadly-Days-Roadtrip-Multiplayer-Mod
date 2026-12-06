#include "Game/AirdropAdapter.h"

#include <chrono>
#include <cmath>
#include <cwchar>
#include <map>
#include <string_view>
#include <unordered_map>
#include <set>
#include "Core/Dispatcher.h"
#include "Core/Log.h"
#include "Game/AirdropPolicy.h"
#include "Game/FmodSound.h"
#include "Game/GameThread.h"
#include "Game/InventoryEditPlan.h"
#include "Game/Memory.h"
#include "Game/NetworkObjects.h"
#include "Game/ObjectSweepPolicy.h"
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
// Teilmenge der Netzobjekte für beide Seiten: nur nach Klasse, den Zustand prüfen Airdrop und MapCrate bei jedem Abgleich.
bool AnyCrate(uintptr_t Object)
{
    return Objects::IsA(Object, "Crate") || Objects::IsA(Object, "BP_Airdrop_Lootable_C");
}
bool Call(uintptr_t Object, const char* Owner, const char* Name, void* Params = nullptr);

// client-truhe-fehlt: Felder der Kartenkisten per Reflexion.
constexpr Reflection::FieldSpec CrateOpenSound{"/Script/DDSurvivors", "Crate", "OpenSoundEvent", "ObjectProperty", 8};
constexpr Reflection::FieldSpec CrateChestLootSpot{"/Game/DDSurvivors/Blueprints/Loot/Crates/BP_MAIN_lootbox2", "BP_MAIN_lootbox2_C",
                                                  "ChestLootSpot", "ObjectProperty", 8};
constexpr Reflection::FieldSpec CrateLootGlow{"/Game/DDSurvivors/Blueprints/Loot/Crates/BP_MAIN_lootbox2", "BP_MAIN_lootbox2_C",
                                             "NS_LtBoxSquare_Opened_Common", "ObjectProperty", 8};
constexpr Reflection::FieldSpec CrateTimeline{"/Game/DDSurvivors/Blueprints/Loot/Crates/BP_MAIN_lootbox2", "BP_MAIN_lootbox2_C", "Timeline",
                                              "ObjectProperty", 8};
constexpr Reflection::FieldSpec CrateLidTrack{"/Game/DDSurvivors/Blueprints/Loot/Crates/BP_MAIN_lootbox2", "BP_MAIN_lootbox2_C",
                                              "Timeline_MovementBounceLid_625118CA4D836062BB93109B1B69E5ED", "FloatProperty", 4};
constexpr Reflection::FieldSpec CrateBurstThreshold{"/Game/DDSurvivors/Blueprints/Loot/Crates/BP_MAIN_lootbox2", "BP_MAIN_lootbox2_C",
                                                    "SpawnLootProgressThreshold", "DoubleProperty", 8};
// Ausstoß, den SpawnLoot beim Host am Ort der Kiste startet (Literal im Blueprint-Graphen).
constexpr std::string_view CrateBurstPath = "/Game/Vefects/Loot_Box/Shared/Particles/NS_LtBox_Open.NS_LtBox_Open";
constexpr Reflection::FieldSpec NiagaraAsset{"/Script/Niagara", "NiagaraComponent", "Asset", "ObjectProperty", 8};
constexpr Reflection::FieldSpec RarityColor{"/Script/DDSurvivors", "Rarity", "RarityColor", "StructProperty", 16};
constexpr Reflection::FieldSpec ChildActorOf{"/Script/Engine", "ChildActorComponent", "ChildActor", "ObjectProperty", 8};
constexpr Reflection::FieldSpec LootSpotRarity{"/Script/DDSurvivors", "LootSpot", "HighestContainedVisualRarity", "ObjectProperty", 8};
constexpr const char* CrateBlueprint = "BP_MAIN_lootbox2_C"; // Elternklasse aller BP_INST_loot*-Varianten

// Host: Seltenheit, die die Kiste zeigt. Sie steht an ihrem Child Actor BP_ChestLootSpot_C (ALootSpot); 0 = keine.
uint32_t MapCrateRarity(uintptr_t Crate)
{
    if (!Objects::IsA(Crate, CrateBlueprint))
        return 0;
    const auto Component = Reflection::Property(CrateChestLootSpot);
    const auto Child = Reflection::Property(ChildActorOf);
    const auto Rarity = Reflection::Property(LootSpotRarity);
    if (!Component || !Child || !Rarity)
        return 0;
    const uintptr_t Spot = Memory::ReadPointer(Crate + Component->Offset).value_or(0);
    const uintptr_t Actor = Spot ? Memory::ReadPointer(Spot + Child->Offset).value_or(0) : 0;
    const uintptr_t Value = Actor && Objects::IsA(Actor, "LootSpot") ? Memory::ReadPointer(Actor + Rarity->Offset).value_or(0) : 0;
    return Value && Objects::IsA(Value, "Rarity") ? InventoryEdit::NameHash(Memory::NameOf(Value)) : 0;
}

// Client: Die Kisten fordern einen Durchlauf an; der Frame-Takt arbeitet ihn einmal für alle Kisten ab.
std::map<uint32_t, Objects::Ref> Rarities;
ObjectSweep RaritySweep;
bool RarityScanRequested = false;

uintptr_t RarityByHash(uint32_t Hash)
{
    const auto Found = Rarities.find(Hash);
    if (Found != Rarities.end() && Objects::IsLive(Found->second))
        return Found->second.Object;
    RarityScanRequested = true;
    return 0;
}

void TickRarityScan()
{
    const auto Now = std::chrono::steady_clock::now().time_since_epoch();
    const auto Step = StepSweep(RaritySweep, Objects::Count(), 16, std::chrono::duration_cast<std::chrono::milliseconds>(Now).count(), 30000);
    if (Step.First)
        std::erase_if(Rarities, [](const auto& Entry) { return !Objects::IsLive(Entry.second); });
    for (int32_t i = Step.Begin; i < Step.End; ++i)
        if (const uintptr_t Object = Objects::At(i); Object && !(Memory::Read<uint32_t>(Object + Offsets::UObject::Flags).value_or(0x10) & 0x30) &&
            Objects::IsA(Object, "Rarity"))
            Rarities[InventoryEdit::NameHash(Memory::NameOf(Object))] = Objects::RefTo(Object);
    if (Step.Last)
        RarityScanRequested = false;
}

bool Call(uintptr_t Object, const char* Owner, const char* Name, void* Params)
{
    if (!Object)
        return false;
    const auto Flags = Memory::Read<uint32_t>(Object + Offsets::UObject::Flags);
    if (!Flags || (*Flags & 0x18000))
        return false;
    // client-truhe-fehlt: Auch Blueprint-Funktionen (BP_MAIN_lootbox2_C). Deren Klasse lädt das Spiel nach einem Weltwechsel über das
    // Hauptmenü neu; ein gemerkter Zeiger zeigte dann auf eine abgebaute UFunction ohne Outer (Absturz beim Wiederbeitritt). Darum
    // jeden gemerkten Eintrag vor dem Aufruf prüfen und sonst neu suchen.
    static std::map<std::pair<std::string_view, std::string_view>, Objects::Ref> Functions;
    auto& Function = Functions[{Owner, Name}];
    if (!Objects::IsLive(Function))
    {
        const uintptr_t Class = Reflection::ClassInChain(Object, Owner);
        Function = Objects::RefTo(Reflection::FindFunction(Class, Name, Reflection::DefaultNames));
    }
    if (!Objects::IsLive(Function))
        return false;
    Objects::ProcessEvent(Object, Function.Object, Params);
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
    const auto Entries = WatchNetworkObjects(AnyCrate);
    if (!Entries)
        return std::nullopt;
    std::vector<AirdropView> Values;
    for (const auto& Entry : *Entries)
    {
        if (MapCrate(Entry.Object))
        {
            // client-truhe-fehlt: nur der Öffnungszustand. Felder hinter ACrate gehören bei Kartenkisten zu anderen Daten.
            const auto Opened = Memory::Read<uint8_t>(Entry.Object + 0x2A8);
            if (!Opened || Values.size() >= MaxAirdropViews)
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
        if (!Opened || !Lootable || !Flags || Values.size() >= MaxAirdropViews)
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
struct MapCrateCopy
{
    bool SeenClosed = false;
    bool Opening = false; // Deckel-Animation läuft, Ausstoß und SetIsOpened stehen noch aus
    uint32_t AppliedRarity = 0;
};

// Wie SpawnLoot beim Host, ohne Inhalt: NS_LtBox_Open am Ort der Kiste.
bool PlayBurst(uintptr_t Crate)
{
    static Objects::Ref System;
    if (!Objects::IsLive(System))
    {
        const uintptr_t Loaded = Objects::LoadAsset(CrateBurstPath);
        System = Loaded && Objects::IsA(Loaded, "NiagaraSystem") ? Objects::RefTo(Loaded) : Objects::Ref{};
    }
    const uintptr_t Library = Objects::FindNamed("Default__NiagaraFunctionLibrary");
    double Location[3]{};
    if (!System.Object || !Library || !Call(Crate, "Actor", "K2_GetActorLocation", Location))
        return false;
    struct
    {
        uintptr_t WorldContext;
        uintptr_t System;
        double Location[3];
        double Rotation[3];
        double Scale[3];
        bool AutoDestroy, AutoActivate;
        uint8_t Pool;
        bool PreCull;
        uint8_t Pad[4];
        uintptr_t ReturnValue;
    } Params{Crate, System.Object, {Location[0], Location[1], Location[2]}, {0, 0, 0}, {1, 1, 1}, true, true, 0, true, {}, 0};
    static_assert(sizeof(Params) == 0x68);
    return Call(Library, "NiagaraFunctionLibrary", "SpawnSystemAtLocation", &Params) && Params.ReturnValue;
}

// Niagara-Komponente lebt und hat ihr System; sonst gibt es nichts zu färben.
bool GlowReady(uintptr_t Effect)
{
    const auto Asset = Reflection::Property(NiagaraAsset);
    const auto Flags = Effect ? Memory::Read<uint32_t>(Effect + Offsets::UObject::Flags) : std::nullopt;
    return Asset && Flags && !(*Flags & 0x40018000) && Memory::ReadPointer(Effect + Asset->Offset).value_or(0) != 0;
}

// FName zu einem Text über KismetStringLibrary.Conv_StringToName, wie die Warnanzeigen; 0, wenn es nicht geht.
uint64_t NameOf(const wchar_t* Text)
{
    const uintptr_t Library = Objects::FindNamed("Default__KismetStringLibrary");
    if (!Library)
        return 0;
    struct
    {
        const wchar_t* Data;
        int32_t Num, Max;
        uint64_t ReturnValue = 0;
    } Params{Text, static_cast<int32_t>(wcslen(Text) + 1), static_cast<int32_t>(wcslen(Text) + 1)};
    return Call(Library, "KismetStringLibrary", "Conv_StringToName", &Params) ? Params.ReturnValue : 0;
}

// Wie der Blueprint in SetMapLootContainedRarity: Niagara-Parameter RarityColor auf Rarity.RarityColor, dann ResetSystem. Der
// Blueprint-Aufruf an der Kopie ließ den Parameter beim Client auf dem Standardgelb (gemessen), darum die nativen Aufrufe direkt.
bool SetGlowColor(uintptr_t Effect, uintptr_t Rarity)
{
    const auto Color = Reflection::Property(RarityColor);
    static const uint64_t Name = NameOf(L"RarityColor");
    if (!Color || !Name)
        return false;
    struct
    {
        uint64_t Name;
        float Value[4];
    } Params{Name, {}};
    if (!Memory::ReadBytes(Rarity + Color->Offset, Params.Value, sizeof(Params.Value)) ||
        !Call(Effect, "NiagaraComponent", "SetVariableLinearColor", &Params))
        return false;
    Call(Effect, "NiagaraComponent", "ResetSystem");
    return true;
}

bool TimelinePlaying(uintptr_t Crate)
{
    const auto Timeline = Reflection::Property(CrateTimeline);
    bool Playing = false;
    if (const uintptr_t Lid = Timeline ? Memory::ReadPointer(Crate + Timeline->Offset).value_or(0) : 0; Lid)
        Call(Lid, "TimelineComponent", "IsPlaying", &Playing);
    return Playing;
}

// Laufende Öffnung: an der Schwelle wie beim Host Ausstoß, dann SetIsOpened, das die Timeline ans Ende setzt. Wahr, wenn erledigt.
bool FinishOpening(uintptr_t Crate, MapCrateCopy& Copy)
{
    if (!Copy.Opening)
        return true;
    const auto Track = Reflection::Property(CrateLidTrack);
    const auto Threshold = Reflection::Property(CrateBurstThreshold);
    const float Lid = Track ? Memory::Read<float>(Crate + Track->Offset).value_or(0.f) : 1.f;
    const double At = Threshold ? Memory::Read<double>(Crate + Threshold->Offset).value_or(0.0) : 0.0;
    if (!MapCrateBurstDue(Lid, At, TimelinePlaying(Crate)))
        return false;
    Copy.Opening = false;
    const bool Burst = PlayBurst(Crate);
    Call(Crate, "Crate", "SetIsOpened");
    Core::Log::Info("Kartenkiste: Ausstoß beim Client {} (Deckel {:.2f}, Schwelle {:.2f})", Burst ? "gestartet" : "fehlt", Lid, At);
    return true;
}

// Kopien und laufende Öffnungen der aktuellen Lebensdauer; der Frame-Takt prüft die Schwelle jedes Bild (Sync nur alle 250 ms).
std::map<uint64_t, MapCrateCopy> CrateCopies;
std::vector<std::pair<Objects::Ref, uint64_t>> Openings;

// client-truhe-fehlt, Client: Kopie einer Kartenkiste nach dem Bild des Hosts. Nie OpenCrate; den Inhalt erzeugt und bucht der Host.
void ShowMapCrate(uintptr_t Crate, const AirdropView& Value, MapCrateCopy& Copy)
{
    const bool Blueprint = Objects::IsA(Crate, CrateBlueprint);
    const auto Glow = Reflection::Property(CrateLootGlow);
    const uintptr_t Effect = Blueprint && Glow ? Memory::ReadPointer(Crate + Glow->Offset).value_or(0) : 0;
    if (Blueprint && MapCrateApplyRarity(Value.Rarity, Copy.AppliedRarity, Value.Opened) && GlowReady(Effect))
        if (const uintptr_t Rarity = RarityByHash(Value.Rarity); Rarity && SetGlowColor(Effect, Rarity))
        {
            Copy.AppliedRarity = Value.Rarity;
            Core::Log::Info("Kartenkiste: Seltenheit {} vom Host übernommen", Memory::NameOf(Rarity));
        }
    const auto Action = Copy.Opening ? MapCrateOpen::None
                                     : MapCrateOpenAction(Copy.SeenClosed, Value.Opened, Memory::Read<uint8_t>(Crate + 0x2A8).value_or(1) != 0,
                                                          Memory::Read<uint8_t>(Crate + 0x168).value_or(3));
    if (Action == MapCrateOpen::Play && Blueprint)
    {
        // Deckel-Animation wie beim Host; der Blueprint ruft SpawnLoot nur mit Autorität. Dann der Ton, den beim Host OpenCrate startet.
        uintptr_t Character = 0;
        Call(Crate, CrateBlueprint, "OnPlayCrateOpenImpl", &Character);
        const auto Sound = Reflection::Property(CrateOpenSound);
        const bool Played = Sound && FmodSound::PlayAtActor(Crate, Memory::ReadPointer(Crate + Sound->Offset).value_or(0));
        Copy.Opening = true;
        if (Openings.size() < 16)
            Openings.push_back({Objects::RefTo(Crate), Value.Guid});
        Core::Log::Info("Kartenkiste: vom Host geöffnet, Kopie des Clients öffnet mit Animation, Ton {}", Played ? "gespielt" : "fehlt");
        return;
    }
    if (Action != MapCrateOpen::None && Call(Crate, "Crate", "SetIsOpened"))
        Core::Log::Info("Kartenkiste: schon offen angetroffen, Kopie des Clients zeigt sie offen");
    if (!FinishOpening(Crate, Copy))
        return;
    // Den leuchtenden Inhalt (Niagara) zerstört beim Host der Blueprint nur mit Autorität, wenn die Deckel-Timeline endet. Der
    // Client nimmt ihn an seiner offenen Kopie weg, sobald seine Timeline steht.
    if (!Blueprint || !Effect || !Memory::Read<uint8_t>(Crate + 0x2A8).value_or(0) || TimelinePlaying(Crate))
        return;
    const bool Gone = (Memory::Read<uint32_t>(Effect + Offsets::UObject::Flags).value_or(0x40000000) & 0x40018000) != 0; // bis zur GC
    uintptr_t Self = Effect;
    if (!Gone && Call(Effect, "ActorComponent", "K2_DestroyComponent", &Self))
        Core::Log::Info("Kartenkiste: leuchtenden Inhalt der offenen Kopie entfernt");
}
}

void TickMapCrateOpenings()
{
    if (Openings.empty() && !RarityScanRequested)
        return;
    if (!Ready(NetRole::Client))
    {
        RaritySweep = {};
        RarityScanRequested = false;
        return;
    }
    if (RarityScanRequested)
        TickRarityScan();
    std::erase_if(Openings, [](const auto& Entry)
    {
        const auto Copy = CrateCopies.find(Entry.second);
        return !Objects::IsLive(Entry.first) || Copy == CrateCopies.end() || FinishOpening(Entry.first.Object, Copy->second);
    });
}

unsigned ShowAirdropViews(const std::vector<AirdropView>& Values, uint64_t LocalGeneration)
{
    if (!Ready(NetRole::Client) || Values.size() > MaxAirdropViews || !LocalGeneration)
        return 0;
    const GameThread::SlowScope Watch("Airdrop-Anzeige");
    static uint64_t Generation = 0;
    static std::set<uint64_t> Controlled;
    static std::map<uint64_t, AirdropLanding> Landings;
    if (Generation != LocalGeneration)
    {
        Controlled.clear();
        Landings.clear();
        CrateCopies.clear();
        Openings.clear();
        Generation = LocalGeneration;
    }
    if (Values.empty() && Controlled.empty())
        return 0;
    const auto Entries = WatchNetworkObjects(AnyCrate);
    if (!Entries)
        return 0;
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
    // Bis zu 255 Kisten: einmal nach GUID ordnen statt je Kiste alle Kisten zu durchlaufen.
    std::unordered_multimap<uint64_t, uintptr_t> ObjectsByGuid;
    ObjectsByGuid.reserve(Values.size() * 2);
    for (const auto& Entry : *Entries)
        if (Present.contains(Entry.Guid))
            ObjectsByGuid.emplace(Entry.Guid, Entry.Object);
    unsigned Shown = 0;
    for (const auto& Value : Values)
        for (auto [Match, End] = ObjectsByGuid.equal_range(Value.Guid); Match != End; ++Match)
        {
            const NetworkObject Entry{Match->first, Match->second};
            if (Value.MapCrate && MapCrate(Entry.Object))
            {
                ShowMapCrate(Entry.Object, Value, CrateCopies[Value.Guid]);
                ++Shown;
                break;
            }
            if (!Airdrop(Entry.Object) || Memory::Read<uint8_t>(Entry.Object + 0x168).value_or(3) == 3)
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
