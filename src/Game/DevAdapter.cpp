#include "Game/DevAdapter.h"

#include "Game/DevPolicy.h"
#include "Game/ThreatAdapter.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cmath>
#include <map>
#include <random>
#include <string_view>
#include <vector>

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
using Vector = DevPosition;

bool Call(uintptr_t Object, const char* Owner, const char* Name, void* Params)
{
    if (!Object)
        return false;
    static std::map<std::pair<std::string_view, std::string_view>, uintptr_t> Functions;
    auto& Function = Functions[{Owner, Name}];
    if (!Function)
        Function = Objects::FindObject(Name, Owner);
    if (!Function)
        return false;
    Objects::ProcessEvent(Object, Function, Params);
    return true;
}

uintptr_t MissionState()
{
    const uintptr_t World = Patches::CurrentWorld();
    const uintptr_t State = World ? Memory::ReadPointer(World + Offsets::UWorld::GameState).value_or(0) : 0;
    return State && Objects::IsA(State, "DDMissionGameState") ? State : 0;
}

// Figur des Controllers, 0 steht für den eigenen lokalen Spieler. 0 ohne Figur.
uintptr_t PlayerPawn(uintptr_t Controller)
{
    const uintptr_t World = Patches::CurrentWorld();
    if (!World || !MissionState())
        return 0;
    if (!Controller)
    {
        struct { uintptr_t WorldContext; int32_t PlayerIndex; uint32_t Padding; uintptr_t ReturnValue; } Get{World, 0, 0, 0};
        if (!Call(Objects::FindNamed("Default__GameplayStatics"), "GameplayStatics", "GetPlayerController", &Get))
            return 0;
        Controller = Get.ReturnValue;
    }
    uintptr_t Pawn = 0;
    return Call(Controller, "Controller", "K2_GetPawn", &Pawn) && Objects::IsA(Pawn, "DDCharacter") ? Pawn : 0;
}

bool SpawnXp(uintptr_t Player)
{
    const uintptr_t Pawn = PlayerPawn(Player);
    Vector Position{};
    if (!Pawn || !Call(Pawn, "Actor", "K2_GetActorLocation", &Position))
        return false;
    // Parameterlayout wie im Spike (research/spikes/client-visuell/VisualProbe.cpp).
    struct { int32_t Amount; uint32_t Padding; Vector Position; } Request{200, 0, Position};
    static_assert(sizeof(Request) == 32);
    return Call(Objects::FindInstance("ExpSubsystem"), "ExpSubsystem", "RequestExpSpawning", &Request);
}

// Der Schalter wechselt bei jedem Aufruf (Exec-Funktion der Figur, im Spike als Testhilfe belegt, docs/OFFSETS.md).
bool ToggleGodmode(uintptr_t Player)
{
    return Call(PlayerPawn(Player), "DDCharacter", "DD_ToggleInvincible", nullptr);
}

DevPolicy::BlockedPawns PickupBlocked;

uint64_t PawnLife(uintptr_t Pawn)
{
    const auto Held = Objects::RefTo(Pawn);
    return Held.Object ? (uint64_t(Held.Serial) << 32) | static_cast<uint32_t>(Held.Index) : 0;
}

bool ToggleAirdropPickup(uintptr_t Player)
{
    const uintptr_t Pawn = PlayerPawn(Player);
    const uint64_t Life = Pawn ? PawnLife(Pawn) : 0;
    if (!Life)
        return false;
    const bool Blocked = PickupBlocked.Toggle(Pawn, Life);
    Core::Log::Info("Dev: Airdrop-Aufnahme fuer {} {}", Player ? "einen Client" : "den eigenen Spieler", Blocked ? "gesperrt" : "wieder an");
    return true;
}

// Spielerwerte (Tab "Stats"). Die Attribute stehen am PlayerState in den Attributsets der GAS; geschrieben wird roh wie in
// tools/spike/extra_hands.py, Basis- und aktueller Wert zusammen. Kein Spielweg setzt sie: es gibt keinen Setter als UFunction.
// Der Host bucht Schuss und Schaden, die Attribute replizieren zum Client. Sie halten bis zum naechsten Kartenwechsel; ein
// Spieleffekt auf demselben Attribut kann sie vorher zuruecksetzen.
constexpr Reflection::FieldSpec PawnState{"/Script/Engine", "Pawn", "PlayerState", "ObjectProperty", 8};
constexpr Reflection::FieldSpec CommonSet{"/Script/DDSurvivors", "DDPlayerState", "HealthAttributeSet", "ObjectProperty", 8};
constexpr Reflection::FieldSpec CharacterSet{"/Script/DDSurvivors", "DDPlayerState", "CharacterAttributeSet", "ObjectProperty", 8};
constexpr Reflection::FieldSpec Equipped{"/Script/DDSurvivors", "DDCharacter", "EquippedWeapons", "ArrayProperty", 16};
constexpr Reflection::FieldSpec WeaponDataOf{"/Script/DDSurvivors", "WeaponInstanceBase", "WeaponData", "ObjectProperty", 8};
constexpr Reflection::FieldSpec ProjectileCount{"/Script/DDSurvivors", "WeaponData", "ProjectileCount", "IntProperty", 4};
constexpr Reflection::FieldSpec ClipSize{"/Script/DDSurvivors", "WeaponData", "ClipSize", "IntProperty", 4};
// FGameplayAttributeData: BaseValue +0x8, CurrentValue +0xC (hinter der vtable).
constexpr uintptr_t AttributeBase = 0x8, AttributeCurrent = 0xC;

// Attribut je DevPolicy::Stat (Projektile und Magazin sind keins); AttackSpeedBuff, Health und MaxHealth liegen im CommonAttributeSet.
constexpr Reflection::FieldSpec Character(std::string_view Name)
{
    return {"/Script/DDSurvivors", "DDCharacterAttributeSet", Name, "StructProperty", 16};
}
constexpr Reflection::FieldSpec StatFields[DevPolicy::StatCount] = {
    {"/Script/DDSurvivors", "CommonAttributeSet", "AttackSpeedBuff", "StructProperty", 16},
    Character("RangedDamageMultiplier"), {}, Character("CritDamageChance"), Character("CritDamageMultiplier"),
    Character("ReloadDurationBuff"), Character("MeleeDamageMultiplier"), Character("MeleeAttackSpeedBuff"),
    Character("ExperienceGainMultiplier"), Character("LootRadius"), Character("AdditionalAttractionSpeed"),
    Character("ScrapGainMultiplier"), Character("Luck"), Character("PowerupCooldownSpeed"), {}, Character("ExtraHands"),
    {"/Script/DDSurvivors", "CommonAttributeSet", "Health", "StructProperty", 16},
    {"/Script/DDSurvivors", "CommonAttributeSet", "MaxHealth", "StructProperty", 16}};

// Adresse des Attributs der Figur, 0 wenn ein Glied fehlt.
uintptr_t AttributeOf(uintptr_t Pawn, DevPolicy::Stat Which)
{
    const auto Index = static_cast<size_t>(Which);
    if (DevPolicy::WeaponStat(Which) || Index >= DevPolicy::StatCount)
        return 0;
    const bool Common = Which == DevPolicy::Stat::FireRate || DevPolicy::HealthStat(Which);
    const auto State = Reflection::Property(PawnState);
    const auto Set = Reflection::Property(Common ? CommonSet : CharacterSet);
    const auto Value = Reflection::Property(StatFields[Index]);
    const uintptr_t Player = Pawn && State ? Memory::ReadPointer(Pawn + State->Offset).value_or(0) : 0;
    const uintptr_t Attributes = Player && Set ? Memory::ReadPointer(Player + Set->Offset).value_or(0) : 0;
    return Attributes && Value && Objects::IsA(Attributes, Common ? "CommonAttributeSet" : "DDCharacterAttributeSet")
        ? Attributes + Value->Offset : 0;
}

// Waffendaten der ausgeruesteten Fernwaffen, jede einmal. Sie gelten fuer jeden mit derselben Waffe; die Liste hat nur der Host.
std::vector<uintptr_t> RangedWeaponData(uintptr_t Pawn)
{
    const auto List = Reflection::Property(Equipped);
    const auto Data = Reflection::Property(WeaponDataOf);
    const uintptr_t Array = Pawn && List ? Memory::ReadPointer(Pawn + List->Offset).value_or(0) : 0;
    const int32_t Count = Array ? Memory::Read<int32_t>(Pawn + List->Offset + 8).value_or(0) : 0;
    std::vector<uintptr_t> Out;
    for (int32_t Index = 0; Data && Index < Count && Index < 16; ++Index)
    {
        const uintptr_t Weapon = Memory::ReadPointer(Array + Index * 8).value_or(0);
        const uintptr_t Asset = Weapon && Objects::IsA(Weapon, "RangedWeaponInstance")
            ? Memory::ReadPointer(Weapon + Data->Offset).value_or(0) : 0;
        if (Asset && Objects::IsA(Asset, "WeaponData") && std::find(Out.begin(), Out.end(), Asset) == Out.end())
            Out.push_back(Asset);
    }
    return Out;
}

bool SetStat(uintptr_t Player, std::optional<DevStatValue> Value)
{
    if (!Value || !DevPolicy::ValidStatValue(Value->Stat, Value->Value))
        return false;
    const uintptr_t Pawn = PlayerPawn(Player);
    const auto Which = static_cast<DevPolicy::Stat>(Value->Stat);
    if (DevPolicy::WeaponStat(Which))
    {
        // Ein neues Magazin greift erst beim naechsten Nachladen.
        const bool Projectiles = Which == DevPolicy::Stat::Projectiles;
        const auto Field = Reflection::Property(Projectiles ? ProjectileCount : ClipSize);
        const int32_t Count = static_cast<int32_t>(Value->Value);
        int Changed = 0;
        for (const uintptr_t Asset : Field ? RangedWeaponData(Pawn) : std::vector<uintptr_t>{})
            if (Memory::WriteBytes(Asset + Field->Offset, &Count, sizeof(Count)))
            {
                ++Changed;
                Core::Log::Info("Dev: {} {} {}", Memory::NameOf(Asset), Projectiles ? "Projektile" : "Magazin", Count);
            }
        return Changed > 0;
    }
    const uintptr_t Attribute = AttributeOf(Pawn, Which);
    const float Values[2] = {Value->Value, Value->Value};
    return Attribute && Memory::WriteBytes(Attribute + AttributeBase, Values, sizeof(Values));
}

// Feld von BP_DD_Character_C. Das Paket des Blueprints steht nicht fest im Code, es ist der Outer der geladenen Klasse.
std::optional<Reflection::Field> CharacterField(std::string_view Name, std::string_view Type, int32_t Size)
{
    static std::string Package;
    if (Package.empty())
    {
        const uintptr_t Class = Objects::FindObject("BP_DD_Character_C", {});
        const uintptr_t Outer = Class ? Memory::ReadPointer(Class + Offsets::UObject::Outer).value_or(0) : 0;
        if (!Outer)
            return std::nullopt;
        Package = Memory::NameOf(Outer);
    }
    return Reflection::Property({Package, "BP_DD_Character_C", Name, Type, Size});
}

std::string Health(uintptr_t Attribute)
{
    const auto Base = Attribute ? Memory::Read<float>(Attribute + AttributeBase) : std::nullopt;
    const auto Current = Attribute ? Memory::Read<float>(Attribute + AttributeCurrent) : std::nullopt;
    return DevPolicy::StatText(Base) + "/" + DevPolicy::StatText(Current);
}

// Der Host erkennt den Liegezustand am Gameplay-Tag. IsDowned war auf Build 26786272 auch bei lebenden Figuren gesetzt.
// Der Host setzt den Heilanteil, falls das Spiel noch keinen gesetzt hat. Das Leben repliziert zum Client.
bool Revive(uintptr_t Player)
{
    const char* Who = Player ? "die Figur des Clients" : "die eigene Figur";
    const uintptr_t Pawn = PlayerPawn(Player);
    const bool Character = Pawn && Objects::IsA(Pawn, "BP_DD_Character_C");
    constexpr Reflection::FieldSpec AbilitySystem{"/Script/DDSurvivors", "DDCharacterBase", "AbilitySystemComponent", "ObjectProperty", 8};
    const auto Field = Character ? Reflection::Property(AbilitySystem) : std::nullopt;
    const uintptr_t Component = Field ? Memory::ReadPointer(Pawn + Field->Offset).value_or(0) : 0;
    const auto IsDowned = [&] { return Reflection::HasExplicitGameplayTag(Component, "State.Dying.Downed"); };
    if (IsDowned() != true)
    {
        Core::Log::Info("Dev: Wiederbeleben ausgelassen, {} liegt nicht", Who);
        return false;
    }
    const auto Share = CharacterField("RevivalPercentage", "FloatProperty", 4);
    const auto Found = Share ? Memory::Read<float>(Pawn + Share->Offset) : std::nullopt;
    const float Wanted = DevPolicy::ReviveShare(Found.value_or(0));
    if (!Found || !Memory::WriteBytes(Pawn + Share->Offset, &Wanted, sizeof(Wanted)))
    {
        Core::Log::Warn("Dev: Wiederbeleben ausgelassen, Anteil RevivalPercentage fuer {} nicht schreibbar", Who);
        return false;
    }
    const auto MaxField = CharacterField("MaxHealthOnDeath", "DoubleProperty", 8);
    const auto MaxOnDeath = MaxField ? Memory::Read<double>(Pawn + MaxField->Offset) : std::nullopt;
    const uintptr_t Life = AttributeOf(Pawn, DevPolicy::Stat::Health);
    const std::string Before = Health(Life);
    const bool Healed = Call(Pawn, "BP_DD_Character_C", "OnRevived_Event", nullptr);
    const auto ReadLife = [&] { return Life ? Memory::Read<float>(Life + AttributeCurrent) : std::nullopt; };
    const bool Cleared = Healed && IsDowned() == true && ReadLife().value_or(0) > 0 &&
                         Call(Pawn, "BP_DD_Character_C", "RemoveDownedState", nullptr);
    const auto StillDown = IsDowned();
    Core::Log::Info("Dev: {} OnRevived_Event={}, RemoveDownedState={}, Anteil {} (vorher {}) von {}, Leben {} -> {}, liegt danach {}",
                    Who, Healed, Cleared, Wanted, *Found, MaxOnDeath.value_or(-1), Before, Health(Life),
                    StillDown ? (*StillDown ? "true" : "false") : "?");
    return Healed && DevPolicy::ReviveSucceeded(ReadLife(), StillDown);
}

bool FillTank()
{
    const uintptr_t State = MissionState();
    if (!State)
        return false;
    // UFuelMeter (MaxRequiredFuel +0xF4, CurrentFuel +0xF8, docs/OFFSETS.md) mit dem GameState als Outer: der Gruppenwert.
    // Der Spike schreibt den Wert ebenso (tools/spike/fuel.py); die Replikation zum Client ist dort belegt.
    bool Done = false;
    for (int32_t Index = 0, Total = Objects::Count(); Index < Total; ++Index)
    {
        const uintptr_t Meter = Objects::At(Index);
        if (!Meter || Memory::ReadPointer(Meter + Offsets::UObject::Outer).value_or(0) != State ||
            !Objects::IsA(Meter, "FuelMeter"))
            continue;
        const float Max = Memory::Read<float>(Meter + 0xF4).value_or(0);
        if (!(std::isfinite(Max) && Max > 0 && Max < 100000))
            continue;
        Done |= Memory::WriteBytes(Meter + 0xF8, &Max, sizeof(Max));
    }
    return Done;
}

bool Finite(const Vector& Position)
{
    return std::isfinite(Position.X) && std::isfinite(Position.Y) && std::isfinite(Position.Z);
}

// Gegnertyp fuer den Dev-Spawn: der Ersatztyp der Spawner-Auswahl (AEnemySpawner::SelectionComponent +0x3E8,
// FallbackEnemyType +0xE0), sonst der Typ eines lebenden Gegners (AEnemyBase::Type +0x9B0).
uintptr_t ZombieType(uintptr_t Spawner)
{
    const uintptr_t Selection = Memory::ReadPointer(Spawner + 0x3E8).value_or(0);
    if (const uintptr_t Fallback = Selection ? Memory::ReadPointer(Selection + 0xE0).value_or(0) : 0)
        return Fallback;
    const uintptr_t Enemy = Objects::FindInstance("EnemyBase");
    return Enemy ? Memory::ReadPointer(Enemy + 0x9B0).value_or(0) : 0;
}

// Fuenf Gegner im Kreis um Target ueber den Spawner des Spiels, Stufe und Effekte wie beim normalen Spawn.
// (TrySpawnFreshEnemy lieferte im Test an Tag 1 immer false.) Gegner sind native replizierte Actors, der Client
// sieht sie ohne eigene Nachricht.
bool SpawnZombies(std::optional<Vector> Target)
{
    const uintptr_t Spawner = Objects::FindInstance("EnemySpawner");
    const uintptr_t Type = Spawner ? ZombieType(Spawner) : 0;
    if (!Type || !Target || !Finite(*Target))
        return false;
    int Spawned = 0;
    for (int Index = 0; Index < 5; ++Index)
    {
        const double Angle = Index * 1.2566370614359172; // 2 Pi / 5
        // FTransform mit Doubles: Rotation (Quat) +0x00, Translation +0x20, Scale3D +0x40, je auf 16 Byte ausgerichtet.
        struct alignas(16) Transform { double Rotation[4]; Vector Translation; double Pad1; Vector Scale; double Pad2; };
        struct
        {
            uintptr_t EnemyType, Instigator;
            Transform SpawnTransform;
            int32_t OverrideThreatLevel, OverrideBaseThreatLevel;
            bool ApplySpawnerGameplayEffects, ClampLocationToSpawnExtends; uint8_t Padding[6];
            uintptr_t ForcedSpawnBounds, ReturnValue;
        } Params{Type, 0,
            {{0, 0, 0, 1}, {Target->X + 80 * std::cos(Angle), Target->Y + 80 * std::sin(Angle), Target->Z}, 0, {1, 1, 1}, 0},
            -1, -1, true, false, {}, 0, 0};
        static_assert(sizeof(Params) == 0x90 && offsetof(decltype(Params), ReturnValue) == 0x88); // EnemySpawner_SpawnSpecificEnemy
        if (Call(Spawner, "EnemySpawner", "SpawnSpecificEnemy", &Params) && Params.ReturnValue)
            ++Spawned;
    }
    Core::Log::Info("Dev: {} von 5 Gegnern bei ({:.0f}, {:.0f}, {:.0f})", Spawned, Target->X, Target->Y, Target->Z);
    return Spawned > 0;
}

// Eigener CheatManager fuer DD_SetThreatLevel: Im Shipping-Build bleibt APlayerController::CheatManager leer. Angelegt wie von
// der Engine (GameplayStatics.SpawnObject, Outer der eigene Controller), aber nicht in den Controller geschrieben; die Konsole
// bleibt ohne Cheats. Gehalten als Ref und nach Reise oder Speicherbereinigung neu angelegt.
Objects::Ref CheatManager;

uintptr_t OwnCheatManager()
{
    if (Objects::IsLive(CheatManager))
        return CheatManager.Object;
    const uintptr_t World = Patches::CurrentWorld();
    struct { uintptr_t WorldContext; int32_t PlayerIndex; uint32_t Padding; uintptr_t ReturnValue; } Get{World, 0, 0, 0};
    if (!World || !Call(Objects::FindNamed("Default__GameplayStatics"), "GameplayStatics", "GetPlayerController", &Get) ||
        !Get.ReturnValue)
        return 0;
    const uintptr_t Class = Objects::FindObject("DDCheatManager", "/Script/DDSurvivors");
    struct { uintptr_t ObjectClass, Outer, ReturnValue; } Spawn{Class, Get.ReturnValue, 0};
    static_assert(sizeof(Spawn) == 24); // GameplayStatics_SpawnObject
    if (!Class || !Call(Objects::FindNamed("Default__GameplayStatics"), "GameplayStatics", "SpawnObject", &Spawn) ||
        !Spawn.ReturnValue)
        return 0;
    CheatManager = Objects::RefTo(Spawn.ReturnValue);
    return Spawn.ReturnValue;
}

// Stufe ueber die Cheat-Funktion des Spiels: sie meldet die Aenderung an Spawner, Stoppuhr und Ton wie ein normaler Anstieg.
bool StepThreat(bool Up)
{
    const int32_t Current = ReadHostThreatLevel().value_or(-1);
    int32_t Level = DevPolicy::NextThreatLevel(Current, Up);
    if (!Call(OwnCheatManager(), "DDCheatManager", "DD_SetThreatLevel", &Level))
        return false;
    Core::Log::Info("Dev: Bedrohungsstufe {} -> {}", Current, Level);
    return true;
}

// Item-Daten, die normal als Loot vorkommen: kein Klassen-Defaultobjekt, nicht versteckt, kein Rucksack, mit Seltenheit.
std::vector<uintptr_t> DroppableItems()
{
    std::vector<uintptr_t> Items;
    for (int32_t Index = 0, Total = Objects::Count(); Index < Total; ++Index)
    {
        const uintptr_t Item = Objects::At(Index);
        const auto Flags = Item ? Memory::Read<uint32_t>(Item + Offsets::UObject::Flags) : std::nullopt;
        if (!Flags || (*Flags & Offsets::UObject::ClassDefaultObjectFlag) || !Objects::IsA(Item, "InventoryItemData"))
            continue;
        // UInventoryItemData: MinimumItemRarity +0xF0, IsBag +0x178, IsHiddenItem +0x190 (docs/OFFSETS.md).
        if (Memory::ReadPointer(Item + 0xF0).value_or(0) && !Memory::Read<bool>(Item + 0x178).value_or(true) &&
            !Memory::Read<bool>(Item + 0x190).value_or(true))
            Items.push_back(Item);
    }
    return Items;
}

// Vorlage des Itemsacks wie beim Pluendern: ALootSpot::ItemLootTemplate (+0x2E0) einer Lootstelle der Mission.
uintptr_t ItemLootTemplate()
{
    const uintptr_t Spot = Objects::FindInstance("LootSpot");
    return Spot ? Memory::ReadPointer(Spot + 0x2E0).value_or(0) : 0;
}

// Ein Itemsack mit einem zufaelligen Item neben der Figur. Das Aufsammeln laeuft ueber den vorhandenen Lootpfad.
bool SpawnRandomItem(uintptr_t Player)
{
    const uintptr_t Pawn = PlayerPawn(Player);
    Vector Position{};
    if (!Pawn || !Call(Pawn, "Actor", "K2_GetActorLocation", &Position))
        return false;
    const auto Items = DroppableItems(); // Jedes Mal neu: nach Travel koennen alte Zeiger ungueltig sein.
    const uintptr_t Template = ItemLootTemplate();
    if (Items.empty() || !Template)
    {
        Core::Log::Warn("Dev: kein Item ({}) oder keine Itemsack-Vorlage", Items.size());
        return false;
    }
    static std::mt19937 Random{std::random_device{}()};
    const uintptr_t Item = Items[std::uniform_int_distribution<size_t>(0, Items.size() - 1)(Random)];
    struct
    {
        uintptr_t WorldContext, ItemData;
        bool Broken; uint8_t Padding[7];
        Vector Location;
        int32_t NumberOfItems; float Radius;
        uintptr_t SpawnTemplate;
        float ArcHeight; uint32_t Padding2;
        uintptr_t ReturnValue;
    } Params{Pawn, Item, false, {}, Position, 1, 150.f, Template, 100.f, 0, 0};
    static_assert(sizeof(Params) == 0x50); // LootBlueprintFunctionLibrary_SpawnSpecificItemLoot
    return Call(Objects::FindNamed("Default__LootBlueprintFunctionLibrary"), "LootBlueprintFunctionLibrary",
               "SpawnSpecificItemLoot", &Params) && Params.ReturnValue;
}
}

std::optional<DevPosition> CursorGroundPosition()
{
    static std::optional<DevPosition> Last;
    static auto Next = std::chrono::steady_clock::time_point{};
    const auto Now = std::chrono::steady_clock::now();
    if (Now < Next || !Core::GameThread().IsDrainThread())
        return Last;
    Next = Now + std::chrono::milliseconds(50);
    const uintptr_t World = Patches::CurrentWorld();
    if (!World || !MissionState())
        return Last = std::nullopt;
    // Erster lokaler Controller: beim Host der eigene, beim Client seiner. Nur er hat einen Viewport zum Projizieren.
    struct { uintptr_t WorldContext; int32_t PlayerIndex; uint32_t Padding; uintptr_t ReturnValue; } Get{World, 0, 0, 0};
    if (!Call(Objects::FindNamed("Default__GameplayStatics"), "GameplayStatics", "GetPlayerController", &Get) ||
        !Get.ReturnValue)
        return Last;
    struct { Vector Origin, Direction; bool ReturnValue; uint8_t Padding[7]; } Ray{};
    static_assert(sizeof(Ray) == 56); // PlayerController_DeprojectMousePositionToWorld
    uintptr_t Pawn = 0;
    Vector Feet{};
    if (!Call(Get.ReturnValue, "PlayerController", "DeprojectMousePositionToWorld", &Ray) || !Ray.ReturnValue ||
        !Call(Get.ReturnValue, "Controller", "K2_GetPawn", &Pawn) || !Pawn ||
        !Call(Pawn, "Actor", "K2_GetActorLocation", &Feet) || std::abs(Ray.Direction.Z) < 1e-3)
        return Last;
    // Strahl mit der Ebene auf Hoehe der Figur schneiden: die Kamera schaut schraeg von oben auf flachen Boden.
    const double Distance = (Feet.Z - Ray.Origin.Z) / Ray.Direction.Z;
    const Vector Hit{Ray.Origin.X + Distance * Ray.Direction.X, Ray.Origin.Y + Distance * Ray.Direction.Y, Feet.Z};
    if (Distance > 0 && Finite(Hit))
        Last = Hit;
    return Last;
}

bool AirdropPickupBlocked(uintptr_t Character)
{
    return Character && !PickupBlocked.Entries.empty() && Core::GameThread().IsDrainThread() &&
           PickupBlocked.Contains(Character, PawnLife(Character));
}

std::vector<std::optional<float>> ReadOwnStats()
{
    std::vector<std::optional<float>> Out(DevPolicy::StatCount);
    if (!Core::GameThread().IsDrainThread())
        return Out;
    const uintptr_t Pawn = PlayerPawn(0);
    for (uint8_t Index = 0; Pawn && Index < DevPolicy::StatCount; ++Index)
        if (const uintptr_t Attribute = AttributeOf(Pawn, static_cast<DevPolicy::Stat>(Index)))
            Out[Index] = Memory::Read<float>(Attribute + AttributeCurrent);
    const auto Weapons = RangedWeaponData(Pawn);
    for (const auto Which : {DevPolicy::Stat::Projectiles, DevPolicy::Stat::ClipSize})
    {
        const auto Field = Reflection::Property(Which == DevPolicy::Stat::Projectiles ? ProjectileCount : ClipSize);
        if (const auto Count = Weapons.empty() || !Field ? std::nullopt : Memory::Read<int32_t>(Weapons.front() + Field->Offset))
            Out[static_cast<size_t>(Which)] = static_cast<float>(*Count);
    }
    return Out;
}

uintptr_t OwnPawn()
{
    return Core::GameThread().IsDrainThread() ? PlayerPawn(0) : 0;
}

bool RunDevAction(DevAction Action, uintptr_t Player, std::optional<DevPosition> Target, std::optional<DevStatValue> Value)
{
    if (!Core::GameThread().IsDrainThread() || Patches::CurrentRole() == NetRole::Client || !MissionState())
        return false;
    bool Done = false;
    switch (Action)
    {
    case DevAction::SpawnXp: Done = SpawnXp(Player); break;
    case DevAction::FullTank: Done = FillTank(); break;
    case DevAction::ToggleGodmode: Done = ToggleGodmode(Player); break;
    case DevAction::SpawnZombies: Done = SpawnZombies(Target); break;
    case DevAction::SpawnRandomItem: Done = SpawnRandomItem(Player); break;
    case DevAction::ThreatUp: Done = !Player && StepThreat(true); break;
    case DevAction::ThreatDown: Done = !Player && StepThreat(false); break;
    case DevAction::ToggleAirdropPickup: Done = ToggleAirdropPickup(Player); break;
    case DevAction::SetStat: Done = SetStat(Player, Value); break;
    case DevAction::Revive: Done = Revive(Player); break;
    }
    Core::Log::Info("Dev: Aktion {} fuer {} {}", static_cast<int>(Action), Player ? "einen Client" : "den eigenen Spieler",
                    Done ? "ausgefuehrt" : "fehlgeschlagen");
    return Done;
}
}
