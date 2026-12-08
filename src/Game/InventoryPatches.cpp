// Beide Seiten: Inventar-Unterobjekte über den klassischen Replikationspfad, dazu zwei Lebensdauer-Fixes aus der Reise
// auf Tag 3 (Timer des Achievement-Detektors, Schritt eines alten Kartengenerators). Aus Spike Inventory.cpp.
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <map>
#include <vector>

#include "Core/Log.h"
#include "Core/Hooks.h"
#include "Game/Memory.h"
#include "Game/PatchPolicy.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchRuntime.h"
#include "Game/PauseAdapter.h"
#include "Game/PowerUpPolicy.h"

namespace Game::Patches
{
namespace
{
constexpr uintptr_t InventoryVtable = 0x94C5D00;
constexpr uintptr_t SlotVtable = 0x93A7EF8;
constexpr uintptr_t ItemVtable = 0x94BFFF0;
constexpr uintptr_t SupportedForNetworkingSlot = 0x200;
constexpr uintptr_t ReadyForReplicationSlot = 0x3D8;
constexpr uintptr_t DefaultNetworkingSupport = 0x1512430;
constexpr uintptr_t InventoryReadyForReplication = 0x59702D0;
constexpr uintptr_t ComponentReplicationFlags = 0x98;
constexpr uint8_t UseRegisteredSubobjectList = 0x40;

// AItemLoot::Loot bekommt das ILootableInterface-Teilobjekt, nicht den Actor.
// Auch Blueprint-Aufrufe erreichen diesen virtuellen nativen Pfad.
constexpr uintptr_t ItemLoot = 0x59B1F50;
constexpr uintptr_t LootableInterface = 0x2A8;
using ItemLootFn = void(__fastcall*)(uintptr_t, uintptr_t);
ItemLootFn OriginalItemLoot = nullptr;
std::atomic<unsigned> ClientItemLootAttempts = 0;

// opt-schrott-anzeige: AScrapLoot::Loot_Implementation schreibt ScrapAmount ohne Rollenprüfung per AbstractCurrency.AddAmount
// (0x586C400) gut und springt dann in ALootBase::Loot_Implementation (Klang, Delegate). Gleiche Signatur wie ItemLoot.
constexpr uintptr_t ScrapLoot = 0x59B23B0;
constexpr uintptr_t LootBaseLoot = 0x59B2140;
ItemLootFn OriginalScrapLoot = nullptr;
std::atomic<unsigned> ClientScrapLootAttempts = 0;

// opt-powerups-client: APowerUpLoot::Loot_Implementation legt das Power-up ohne Rollenprüfung in einen Slot des Power-up-Inventars
// der Figur oder löst es sofort aus (UPowerupSlot::TryActivateSlot), dann die Basis. Gleiche Signatur wie ItemLoot.
constexpr uintptr_t PowerUpLoot = 0x59B2250;
ItemLootFn OriginalPowerUpLoot = nullptr;
std::atomic<unsigned> ClientPowerUpLootAttempts = 0;

// UInventoryComponent.MyItems, UInventoryItemInstance.ItemData/Broken/Rarity, UInventoryComponent.OwningPlayerState
constexpr uintptr_t InventoryItems = 0x120;
constexpr uintptr_t ItemDataOffset = 0xE0, ItemBroken = 0x110, ItemRarity = 0x118;
constexpr uintptr_t InventoryPlayerState = 0x228;
constexpr uint32_t GarbageOrUnreachable = 0x30;

bool Alive(uintptr_t Object)
{
    return Object && !(Memory::Read<uint32_t>(Object + Offsets::UObject::Flags).value_or(GarbageOrUnreachable) & GarbageOrUnreachable);
}

std::vector<uintptr_t> ItemsOf(uintptr_t Inventory)
{
    std::vector<uintptr_t> Items;
    const uintptr_t Data = Memory::ReadPointer(Inventory + InventoryItems).value_or(0);
    const int32_t Count = Memory::Read<int32_t>(Inventory + InventoryItems + 8).value_or(0);
    for (int32_t i = 0; Data && i < Count && Count <= 4096; ++i)
        if (const uintptr_t Item = Memory::ReadPointer(Data + 8 * i).value_or(0))
            Items.push_back(Item);
    return Items;
}

// Inventare aller Spieler der aktuellen Welt, über die PlayerStates der PlayerArray. Gemerkt, solange sie leben und
// zum selben PlayerState gehören, sonst einmal neu über das Objekt-Array gesucht.
std::vector<uintptr_t> PlayerInventories()
{
    static std::vector<std::pair<uintptr_t, uintptr_t>> Cache; // PlayerState, Inventar
    const uintptr_t World = CurrentWorld();
    const uintptr_t State = World ? Memory::ReadPointer(World + Offsets::UWorld::GameState).value_or(0) : 0;
    const uintptr_t Array = State ? Memory::ReadPointer(State + Offsets::AGameStateBase::PlayerArray).value_or(0) : 0;
    const int32_t Count = State ? Memory::Read<int32_t>(State + Offsets::AGameStateBase::PlayerArray + 8).value_or(0) : 0;
    std::vector<uintptr_t> States;
    for (int32_t i = 0; Array && i < Count && i < 8; ++i)
        if (const uintptr_t PlayerState = Memory::ReadPointer(Array + 8 * i).value_or(0))
            States.push_back(PlayerState);
    std::erase_if(Cache, [](const std::pair<uintptr_t, uintptr_t>& Entry)
                  { return !Alive(Entry.second) || Memory::ReadPointer(Entry.second + InventoryPlayerState).value_or(0) != Entry.first; });
    const auto Cached = [](uintptr_t PlayerState)
    { return std::any_of(Cache.begin(), Cache.end(), [&](const auto& Entry) { return Entry.first == PlayerState; }); };
    if (!std::all_of(States.begin(), States.end(), Cached))
    {
        const int32_t Total = Objects::Count();
        for (int32_t i = 0; i < Total; ++i)
        {
            const uintptr_t Object = Objects::At(i);
            const uintptr_t Owner = Object ? Memory::ReadPointer(Object + InventoryPlayerState).value_or(0) : 0;
            if (Owner && std::find(States.begin(), States.end(), Owner) != States.end() && !Cached(Owner) && Alive(Object) &&
                IsA(Object, "InventoryComponent"))
                Cache.emplace_back(Owner, Object);
        }
    }
    std::vector<uintptr_t> Result;
    for (const uintptr_t PlayerState : States)
        for (const auto& [Owner, Inventory] : Cache)
            if (Owner == PlayerState)
                Result.push_back(Inventory);
    return Result;
}

// Wie ClaimForClient der Airdrop-Auswahl: UInventoryComponent.CreateAndAddItem beim Host, das Item repliziert.
bool AddCopy(uintptr_t Inventory, uintptr_t Source)
{
    static uintptr_t Create = 0;
    if (!Create)
        Create = Objects::FindObject("CreateAndAddItem", "InventoryComponent");
    const uintptr_t Data = Memory::ReadPointer(Source + ItemDataOffset).value_or(0);
    if (!Create || !Data)
        return false;
    struct
    {
        uintptr_t Data, Rarity;
        bool Broken, FlagAsNew, SystemAdd;
        uint8_t Pad;
        int32_t Position;
        bool AllowP2Reserve;
        uint8_t Pad2[7];
        uintptr_t Result;
    } Add{Data, Memory::ReadPointer(Source + ItemRarity).value_or(0), Memory::Read<uint8_t>(Source + ItemBroken).value_or(0) != 0, true, true, 0, -1, false,
          {}, 0};
    static_assert(sizeof(Add) == 0x28);
    Objects::ProcessEvent(Inventory, Create, &Add);
    return Add.Result != 0;
}

// Host: Nach der nativen Vergabe an den Sammler bekommt jeder andere Spieler dieselben neuen Items.
void ShareLoot(const std::vector<uintptr_t>& Inventories, const std::vector<std::vector<uintptr_t>>& Before)
{
    std::vector<uintptr_t> Gained;
    size_t Looter = 0, GainedInventories = 0;
    for (size_t i = 0; i < Inventories.size(); ++i)
    {
        std::vector<uintptr_t> New;
        for (const uintptr_t Item : ItemsOf(Inventories[i]))
            if (std::find(Before[i].begin(), Before[i].end(), Item) == Before[i].end())
                New.push_back(Item);
        if (!New.empty())
        {
            ++GainedInventories;
            Looter = i;
            Gained = std::move(New);
        }
    }
    if (!ShareItemLoot(CurrentRole(), Inventories.size(), GainedInventories))
        return;
    for (size_t i = 0; i < Inventories.size(); ++i)
        if (i != Looter)
            for (const uintptr_t Item : Gained)
            {
                const bool Added = AddCopy(Inventories[i], Item);
                Core::Log::Info("Itemsack: {} auch an Spieler {} vergeben, angelegt={}",
                                Memory::NameOf(Memory::ReadPointer(Item + ItemDataOffset).value_or(0)), i, Added);
            }
}

void __fastcall LootBaseHook(uintptr_t Interface, uintptr_t Looter);

void __fastcall ItemLootHook(uintptr_t Interface, uintptr_t Looter)
{
    const uintptr_t Actor = Interface >= LootableInterface ? Interface - LootableInterface : 0;
    const uint8_t Role = Actor ? Memory::Read<uint8_t>(Actor + 0x168).value_or(0) : 0;
    if (!ItemLootMayGrant(Role, CurrentRole()))
    {
        if (ClientItemLootAttempts.fetch_add(1) < 3)
            Core::Log::Info("Itemsack: lokale Item-Vergabe ausgelassen; Vergabe bleibt beim Host");
        // opt-item-sound: Klang und Delegates der Basis wie bei Schrott je Sack einmal, die Vergabe bleibt beim Host.
        if (CurrentRole() == NetRole::Client)
            LootBaseHook(Interface, Looter);
        return;
    }
    const std::vector<uintptr_t> Inventories = CurrentRole() == NetRole::Host ? PlayerInventories() : std::vector<uintptr_t>{};
    std::vector<std::vector<uintptr_t>> Before;
    for (const uintptr_t Inventory : Inventories)
        Before.push_back(ItemsOf(Inventory));
    OriginalItemLoot(Interface, Looter);
    if (Inventories.size() > 1)
        ShareLoot(Inventories, Before);
}

bool CheckItemLoot()
{
    return Code::Expect(At(ItemLoot), {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10}, "ItemLoot.Loot");
}

bool ApplyItemLoot(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(ItemLoot)), reinterpret_cast<void*>(&ItemLootHook),
                                reinterpret_cast<void**>(&OriginalItemLoot));
}

// opt-schrott-anzeige: Der Client sammelt replizierte Schrotthaufen mit seinem lokalen Attraktor ein und buchte sie bisher selbst,
// teils mehrfach, bis das Zerstören des Hosts ankam. Der Host korrigierte das alle 0,5 s (Anzeige sprang). Jetzt bucht nur der Host,
// der Client bekommt den Stand über 0x309 (ApplyScrap). Klang und Delegates der Basis laufen beim Client weiter lokal.
// opt-levelup-sound, opt-item-sound: ALootBase::Loot_Implementation (Klang, Delegates) ist die gemeinsame
// Basis von Schrott, Benzin, Itemsack und Power-up. Beim Client verschwindet das Objekt dadurch nicht, erst das Zerstören des Hosts
// nimmt es weg. Bis dahin hängt es an der Figur und der Blueprint ruft Loot jeden Takt erneut: ScrapPickup lief 65- bis 170-mal je
// Sekunde, Benzin stotterte beim Einsammeln. Der Client lässt die Basis darum je Objekt nur einmal laufen (LootedPiles), gleich
// welche Unterklasse sie aufruft. Host und Einzelspieler unverändert. Nur Game Thread.
ItemLootFn OriginalLootBase = nullptr;
LootedPiles ClientPiles;
// Beleg im Log, je Minute bei Änderung: lokal gespielte Objekte, ausgelassene Wiederholungen, Client_PlaySound des Hosts.
struct
{
    unsigned Played = 0, Repeats = 0, Rpc = 0, RpcDouble = 0;
    unsigned Sum() const { return Played + Repeats + Rpc; }
} LootCount;
// LootBase.Client_PlaySound (NetClient). Beim Client ruft ihn auch das eigene Loot_Implementation lokal auf; nur ein vom Host
// empfangener Aufruf läuft außerhalb von LootBaseHook.
std::atomic<uintptr_t> ClientPlaySound = 0;
bool InLocalLoot = false;

// opt-loot-aufnahme-client: Kopien, deren Aufsammeln der Client lokal beendet hat (FinishedLoot in PatchPolicy.h). Die Aufrufe am
// Objekt laufen erst im nächsten Takt (TickLootSoundImpl), nicht im Hook: Der Attraktor geht dort gerade seine Liste durch.
FinishedLoot<Objects::Ref> ClientFinished;
WorldRunClock LootClock;

void CallBool(uintptr_t Object, uintptr_t Function, bool Value)
{
    if (!Function)
        return;
    struct
    {
        bool Value;
    } Params{Value};
    Objects::ProcessEvent(Object, Function, &Params);
}

void HideFinishedLoot(const Objects::Ref& Loot, const Objects::Ref& Looter)
{
    static const uintptr_t SetHidden = Objects::FindObject("SetActorHiddenInGame", "Actor");
    static const uintptr_t SetCollision = Objects::FindObject("SetActorEnableCollision", "Actor");
    static const uintptr_t Remove = Objects::FindObject("RemoveAttractedLoot", "LootAttractor");
    CallBool(Loot.Object, SetHidden, true);
    CallBool(Loot.Object, SetCollision, false);
    if (Remove && Objects::IsLive(Looter))
    {
        uintptr_t Param = Loot.Object;
        Objects::ProcessEvent(Looter.Object, Remove, &Param);
    }
}

void ShowFinishedLoot(const Objects::Ref& Loot)
{
    static const uintptr_t SetHidden = Objects::FindObject("SetActorHiddenInGame", "Actor");
    CallBool(Loot.Object, SetHidden, false);
}

void __fastcall LootBaseHook(uintptr_t Interface, uintptr_t Looter)
{
    const uintptr_t Actor = Interface >= LootableInterface ? Interface - LootableInterface : 0;
    // Ohne eigenen Hook (Teilinstallation) direkt in die Basis, wie bisher aus dem Schrott-Hook.
    const ItemLootFn Base = OriginalLootBase ? OriginalLootBase : reinterpret_cast<ItemLootFn>(At(LootBaseLoot));
    if (!LootSoundOncePerObject(CurrentRole()) || !Actor)
        return Base(Interface, Looter);
    if (!ClientPiles.FirstLoot(Actor, GetTickCount64()))
    {
        ++LootCount.Repeats;
        return;
    }
    if (LootCount.Played++ < 3)
        Core::Log::Info("Loot: Client spielt das Aufsammeln von {} einmal",
                        Memory::NameOf(Memory::ReadPointer(Actor + Offsets::UObject::Class).value_or(0)));
    const bool Outer = InLocalLoot;
    InLocalLoot = true;
    Base(Interface, Looter);
    InLocalLoot = Outer;
    // Klang und Delegates sind gelaufen; die Kopie verschwindet im nächsten Takt, statt bis zum Wegnehmen des Hosts an der Figur
    // zu hängen. Looter ist der ULootAttractor.
    if (const Objects::Ref Loot = Objects::RefTo(Actor); Loot.Object)
        ClientFinished.Add(Actor, Loot, Objects::RefTo(Looter), LootClock.Now(), [&](const Objects::Ref& Known)
                           { return Known.Index == Loot.Index && Known.Serial == Loot.Serial && Objects::IsLive(Known); });
}

// opt-item-sound: Sammelt beim Host die Client-Figur ein Objekt ein, schickt der Host dem Client LootBase.Client_PlaySound. Der
// Client hat dasselbe Objekt meist schon lokal gespielt (gezählt: 23 Collect_fuel für 15 Kanister, davon 8 über den RPC). Der
// empfangene RPC teilt sich darum die Liste mit dem lokalen Aufsammeln: je Objekt ein Klang, gleich welcher Weg zuerst kommt.
bool FilterLootSound(uintptr_t Object, uintptr_t Function)
{
    if (!Function || InLocalLoot || Function != ClientPlaySound.load(std::memory_order_relaxed) || CurrentRole() != NetRole::Client)
        return false;
    ++LootCount.Rpc;
    if (ClientPiles.FirstLoot(Object, GetTickCount64()))
        return false;
    ++LootCount.RpcDouble;
    return true;
}
void __fastcall ScrapLootHook(uintptr_t Interface, uintptr_t Looter)
{
    if (ScrapLootMayCredit(CurrentRole()))
        return OriginalScrapLoot(Interface, Looter);
    if (ClientScrapLootAttempts.fetch_add(1) < 3)
        Core::Log::Info("Schrott: Aufsammeln beim Client nur angezeigt, der Host bucht");
    LootBaseHook(Interface, Looter);
}

// opt-powerups-client: Die Slots der Figuren führt der Host, der Client zeigt seinen Stand (PowerUpPatches.cpp). Beim Client
// füllte das lokale Aufsammeln einen zweiten, eigenen Slot und löste Sofortwirkungen ohne Autorität aus. Jetzt laufen dort nur
// Klang und Darstellung der Basis wie beim Schrott.
void __fastcall PowerUpLootHook(uintptr_t Interface, uintptr_t Looter)
{
    if (PowerUp::LootMayBook(CurrentRole()))
        return OriginalPowerUpLoot(Interface, Looter);
    if (ClientPowerUpLootAttempts.fetch_add(1) < 3)
        Core::Log::Info("Power-up: Aufsammeln beim Client nur angezeigt, der Host bucht");
    LootBaseHook(Interface, Looter);
}

bool CheckPowerUpLoot()
{
    return Code::Expect(At(PowerUpLoot), {0x48, 0x85, 0xD2, 0x0F, 0x84},
                        "PowerUpLoot.Loot");
}

bool ApplyPowerUpLoot(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(PowerUpLoot)), reinterpret_cast<void*>(&PowerUpLootHook),
                                reinterpret_cast<void**>(&OriginalPowerUpLoot));
}

bool CheckScrapLoot()
{
    return Code::Expect(At(ScrapLoot), {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57},
                        "ScrapLoot.Loot");
}

bool ApplyScrapLoot(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(ScrapLoot)), reinterpret_cast<void*>(&ScrapLootHook),
                                reinterpret_cast<void**>(&OriginalScrapLoot));
}

bool CheckLootBase()
{
    return Code::Expect(At(LootBaseLoot), {0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x92, 0xA8, 0x00, 0x00, 0x00},
                        "LootBase.Loot");
}

bool ApplyLootBase(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(LootBaseLoot)), reinterpret_cast<void*>(&LootBaseHook),
                                reinterpret_cast<void**>(&OriginalLootBase));
}

// opt-itemsack-flug, Host: Der Ausstoß-Bogen eines Itemsacks (Lootstelle, SpawnSpecificItemLoot) läuft nur beim Host, der Sack
// repliziert ohne Bewegung. Der Client sah ihn still am Spawnort, bis ihn ein Attraktor zur Figur zog. Gleich nach dem Spawn ruft
// das Spiel SetData (BlueprintNativeEvent, über ProcessEvent); dort schaltet der Host die native Bewegungsreplikation des Sacks ein.
// Keine Nachricht, Vergabe und Aufsammeln unverändert. Nur Game Thread, der Vergleich im Beobachter ist ein Zeigervergleich.
// benzin-ausstoss-client: Benzinkanister (DropRequiredFuel, Highway-Belohnung, Lootstellen) fliegen ebenso nur beim Host aus. Sie
// haben kein SetData, und an ihnen läuft beim Spawn kein ProcessEvent (gemessen: erst GetLootClaimer, SetLootClaimer, Loot). Der Host
// prüft darum je Takt die neu an die Actor-Liste des Levels angehängten Einträge auf den Klassenzeiger von BP_FuelLoot_C.
std::atomic<uintptr_t> SetDataNative = 0, SetDataBlueprint = 0;
uintptr_t FuelLootClass = 0;
unsigned ItemFlightsReplicated = 0, FuelFlightsReplicated = 0;

void ReplicateLootFlight(uintptr_t Actor, bool Item)
{
    const uint8_t ActorRole = Memory::Read<uint8_t>(Actor + 0x168).value_or(0);           // AActor.Role
    const bool Replicating = (Memory::Read<uint8_t>(Actor + 0x58).value_or(0x10) & 0x10) != 0; // AActor.bReplicateMovement
    if (!LootFlightReplicates(CurrentRole(), ActorRole, Replicating))
        return;
    static const uintptr_t SetReplicateMovement = Objects::FindObject("SetReplicateMovement", "Actor");
    static const uintptr_t ForceNetUpdate = Objects::FindObject("ForceNetUpdate", "Actor");
    CallBool(Actor, SetReplicateMovement, true);
    if (ForceNetUpdate)
        Objects::ProcessEvent(Actor, ForceNetUpdate, nullptr);
    if ((Item ? ItemFlightsReplicated : FuelFlightsReplicated)++ < 3)
        Core::Log::Info("{}: Flug repliziert, Bewegungsreplikation für {} eingeschaltet", Item ? "Itemsack" : "Benzin",
                        Memory::NameOf(Actor));
}

void ObserveItemLootSpawn(uintptr_t Object, uintptr_t Function, void*)
{
    if (Function && Object &&
        (Function == SetDataBlueprint.load(std::memory_order_relaxed) || Function == SetDataNative.load(std::memory_order_relaxed)))
        ReplicateLootFlight(Object, true);
}

// Neue Actors hängt das Spiel hinten an ULevel.Actors an, ein zerstörter hinterlässt eine Lücke. Geprüft werden nur die Einträge
// seit dem letzten Takt; schrumpft die Liste, beginnt die Prüfung von vorn (die Regel verhindert ein zweites Einschalten).
void ScanFuelSpawns(uintptr_t World, bool WorldChanged)
{
    static int32_t Seen = 0;
    if (WorldChanged)
        Seen = 0;
    const uintptr_t Level = World ? Memory::ReadPointer(World + Offsets::UWorld::PersistentLevel).value_or(0) : 0;
    const uintptr_t Data = Level ? Memory::ReadPointer(Level + Offsets::ULevel::Actors).value_or(0) : 0;
    const int32_t Total = Data ? Memory::Read<int32_t>(Level + Offsets::ULevel::Actors + 8).value_or(-1) : -1;
    if (!FuelLootClass || Total < 0 || Total > Offsets::ULevel::MaxActors)
        return;
    if (Total < Seen)
        Seen = 0;
    for (int32_t Index = Seen; Index < Total; ++Index)
        if (const uintptr_t Actor = Memory::ReadPointer(Data + Index * sizeof(uintptr_t)).value_or(0);
            Actor && Memory::ReadPointer(Actor + Offsets::UObject::Class).value_or(0) == FuelLootClass)
            ReplicateLootFlight(Actor, false);
    Seen = Total;
}

void TickLootFlight(NetRole Role, bool WorldChanged, ULONGLONG Now)
{
    static bool Observing = false;
    static ULONGLONG NextResolve = 0;
    if (!Observing)
        Observing = AddEventObserver(&ObserveItemLootSpawn);
    if (WorldChanged || Role != NetRole::Host)
    {
        SetDataBlueprint.store(0, std::memory_order_relaxed);
        FuelLootClass = 0;
        NextResolve = 0;
    }
    if (Role != NetRole::Host)
        return;
    const uintptr_t World = CurrentWorld();
    ScanFuelSpawns(World, WorldChanged);
    if (Now < NextResolve || (SetDataBlueprint.load(std::memory_order_relaxed) && FuelLootClass))
        return;
    NextResolve = Now + 2000;
    // Säcke und Kanister gibt es nur in Missionen, sonst nicht das Objekt-Array durchsuchen.
    const uintptr_t State = World ? Memory::ReadPointer(World + Offsets::UWorld::GameState).value_or(0) : 0;
    if (!State || !Objects::IsA(State, "DDMissionGameState"))
        return;
    if (!SetDataNative.load(std::memory_order_relaxed))
        SetDataNative.store(Objects::FindObject("SetData", "ItemLoot"), std::memory_order_relaxed);
    // Die Blueprint-Klassen von Sack und Kanister laden erst mit einer Mission; die Überschreibung des Sacks ist die Funktion, die
    // ProcessEvent bekommt.
    if (!SetDataBlueprint.load(std::memory_order_relaxed))
        SetDataBlueprint.store(Objects::FindObject("SetData", "BP_ItemLoot_C"), std::memory_order_relaxed);
    if (!FuelLootClass)
        FuelLootClass = Objects::FindObject("BP_FuelLoot_C", {});
}

// opt-item-sound: Liste beim Weltwechsel leeren und die Zähler je Minute melden, wenn sie sich geändert haben.
void TickLootSoundImpl(NetRole Role)
{
    static uintptr_t LastWorld = 0;
    static ULONGLONG NextSummary = 0;
    static unsigned Logged = 0;
    const uintptr_t World = CurrentWorld();
    const bool WorldChanged = World != LastWorld;
    if (WorldChanged)
    {
        LastWorld = World;
        ClientPiles.Clear();
        ClientFinished.Clear();
    }
    const ULONGLONG Now = GetTickCount64();
    TickLootFlight(Role, WorldChanged, Now);
    // Steht die Weltzeit (Airdrop-Panel, Rundenende), nimmt der Host nichts weg; die Frist läuft dann nicht.
    const auto Time = Pause::ReadWorldTime();
    const uint64_t RunNow = LootClock.Advance(Now, !Time || Time->Pauser || Time->Dilation < 0.01f);
    if (Role == NetRole::Client)
        ClientFinished.Tick(
            RunNow, [](const Objects::Ref& Loot) { return Objects::IsLive(Loot); }, &HideFinishedLoot, &ShowFinishedLoot);
    else
        ClientFinished.Clear();
    static ULONGLONG NextResolve = 0;
    if (Role == NetRole::Client && !ClientPlaySound.load(std::memory_order_relaxed) && Now >= NextResolve)
    {
        NextResolve = Now + 2000;
        ClientPlaySound.store(Objects::FindObject("Client_PlaySound", "LootBase"), std::memory_order_relaxed);
    }
    if (Now < NextSummary)
        return;
    NextSummary = Now + 60000;
    if (LootCount.Sum() + ClientFinished.Events() == Logged)
        return;
    Logged = LootCount.Sum() + ClientFinished.Events();
    Core::Log::Info("Loot beim Client: {} Objekte je einmal gespielt, {} Wiederholungen ausgelassen, Client_PlaySound des Hosts {} "
                    "empfangen, davon {} doppelt ausgelassen",
                    LootCount.Played, LootCount.Repeats, LootCount.Rpc, LootCount.RpcDouble);
    const auto& Done = ClientFinished.Stat();
    Core::Log::Info("Loot beim Client: {} lokal beendet, {} danach vom Host weggenommen (im Mittel {} ms, höchstens {} ms laufende Weltzeit), {} nach {} ms "
                    "wieder gezeigt, {} ohne Platz, {} offen",
                    Done.Finished, Done.Removed, Done.Removed ? Done.WaitSumMs / Done.Removed : 0, Done.WaitMaxMs, Done.Restored,
                    FinishedLoot<Objects::Ref>::RestoreMs, Done.Refused, ClientFinished.Size());
}

// Der Callback nach der Reise auf Tag 3 gehört nicht zum Inventar: Der Achievement-Detektor legt in BeginPlay einen
// Timer mit rohem this an und löscht ihn in EndPlay nicht.
constexpr uintptr_t DetectorVtable = 0x94CD068;
constexpr uintptr_t DetectorEndPlay = 0x57D1DA0;
constexpr uintptr_t EndPlaySlot = 0x3F0;
constexpr uintptr_t ScheduleCall = 0x57CC665;
constexpr uintptr_t SetNextTick = 0x314D6A0;
constexpr uintptr_t FindTimer = 0x3147390;
constexpr uintptr_t ClearTimer = 0x314D280;
constexpr uintptr_t DelegateCapturedThis = 0x18;

// Lambda des Kartengenerators: roher Generator bei +18h, &CurrentGenData bei +20h, ruft den Schritt 0x59E0BE0 ohne
// Prüfung. Nach der Reise auf Tag 3 feuerte er für den Generator der alten Karte.
constexpr uintptr_t MapGenLambdaVtable = 0x961FFC0;
constexpr uintptr_t MapGenLambdaExecute = 0x59D2920;
constexpr uintptr_t MapGenLambdaExecuteIfSafe = 0x59D2AD0;
constexpr uintptr_t LambdaGenerator = 0x18;

// lager-absturz-client: Größe eines Item-Widgets (UItemRepresentation) aus der Itemform, Breite und Höhe je 66 px minus 3.
// Liest ItemInstance (+0xA38), davon ItemData (+0xE0) und dessen Form (+0xE8) ohne Prüfung. Verliert das Widget sein Item, etwa
// beim Verbindungsabbau im Lager, stürzte der Client hier ab (Build 26187885, Lesen bei +0x1A). Ohne Item bleibt die alte Größe stehen.
constexpr uintptr_t RepresentationSize = 0x5ABD6C0;
constexpr uintptr_t RepresentationItem = 0xA38; // UItemRepresentation.ItemInstance (bis Patch 1.0.2 0xA28)
constexpr uintptr_t ItemInstanceData = 0xE0;
constexpr uintptr_t ItemDataShape = 0xE8;
using RepresentationSizeFn = void(__fastcall*)(uintptr_t);
RepresentationSizeFn OriginalRepresentationSize = nullptr;
std::atomic<unsigned> RepresentationSkips = 0;

void __fastcall RepresentationSizeHook(uintptr_t Representation)
{
    const uintptr_t Item = Memory::Read<uintptr_t>(Representation + RepresentationItem).value_or(0);
    const uintptr_t Data = Item ? Memory::Read<uintptr_t>(Item + ItemInstanceData).value_or(0) : 0;
    const uintptr_t Shape = Data ? Memory::Read<uintptr_t>(Data + ItemDataShape).value_or(0) : 0;
    if (Shape)
    {
        OriginalRepresentationSize(Representation);
        return;
    }
    if (RepresentationSkips.fetch_add(1) < 5)
        Core::Log::Warn("Inventar: Item-Widget ohne {}, Größe nicht neu gesetzt", Item ? (Data ? "Form" : "ItemData") : "Item");
}

struct PendingTimer
{
    uintptr_t Manager;
    uint64_t Handle;
};
// Nur Game Thread, Einträge gehen beim EndPlay.
std::map<uintptr_t, PendingTimer> DetectorTimers;

uint64_t* __fastcall ScheduleDetectorTimer(uintptr_t Manager, uint64_t* Handle, uintptr_t Delegate)
{
    // Diese Stelle baut eine TFunction mit rohem this bei +18h. Gemerkt wird der Handle der Engine, nie ein Objektzeiger,
    // der später schon freigegeben sein kann.
    const uintptr_t Detector = Memory::Read<uintptr_t>(Delegate + DelegateCapturedThis).value_or(0);
    using ScheduleFn = uint64_t*(__fastcall*)(uintptr_t, uint64_t*, uintptr_t);
    uint64_t* Result = reinterpret_cast<ScheduleFn>(At(SetNextTick))(Manager, Handle, Delegate);
    if (Detector && Handle)
        DetectorTimers[Detector] = {Manager, *Handle};
    return Result;
}

void __fastcall DetectorEndPlayHook(uintptr_t Detector, uint8_t Reason)
{
    if (const auto It = DetectorTimers.find(Detector); It != DetectorTimers.end())
    {
        const PendingTimer Timer = It->second;
        DetectorTimers.erase(It);
        // Wie K2_ClearTimerHandle: erst den vollständigen Handle prüfen.
        using FindFn = uintptr_t(__fastcall*)(uintptr_t, const uint64_t*);
        if (reinterpret_cast<FindFn>(At(FindTimer))(Timer.Manager, &Timer.Handle))
            reinterpret_cast<void(__fastcall*)(uintptr_t, uint64_t)>(At(ClearTimer))(Timer.Manager, Timer.Handle);
    }
    reinterpret_cast<void(__fastcall*)(uintptr_t, uint8_t)>(At(DetectorEndPlay))(Detector, Reason);
}

bool __fastcall SupportsInventoryNetworking(uintptr_t)
{
    return true;
}

std::atomic<int> InventoryReady = 0;

void __fastcall InventoryReadyForReplicationHook(uintptr_t Inventory)
{
    // Auch beim Kopieren über Kartenwechsel, dort laufen die Factories für Items und Slots nicht. ReplicateSubobjects
    // der Spielklasse sendet beide Arrays schon, mit der registrierten Liste wird es aber ausgelassen.
    if (const auto Flags = Memory::Read<uint8_t>(Inventory + ComponentReplicationFlags))
    {
        const uint8_t Value = *Flags & static_cast<uint8_t>(~UseRegisteredSubobjectList);
        Memory::WriteBytes(Inventory + ComponentReplicationFlags, &Value, 1);
    }
    reinterpret_cast<void(__fastcall*)(uintptr_t)>(At(InventoryReadyForReplication))(Inventory);
    if (InventoryReady.fetch_add(1) == 0)
        Core::Log::Info("Inventar: klassische Replikation der Unterobjekte bereit");
}

// Wahr, solange der Generator im Objekt-Array steht und zur aktuellen Welt gehört (Outer = Level, dessen Outer = Welt).
bool IsGeneratorInCurrentWorld(uintptr_t Generator)
{
    const auto Index = Memory::Read<int32_t>(Generator + 0xC);
    const int32_t Count = Memory::Read<int32_t>(At(Offsets::GObjects) + Offsets::ObjectArray::NumElements).value_or(0);
    if (!Generator || !Index || *Index < 0 || *Index >= Count)
        return false;
    const auto Chunks = Memory::ReadPointer(At(Offsets::GObjects));
    const auto Chunk = Chunks ? Memory::ReadPointer(*Chunks + 8 * (*Index / Offsets::ObjectArray::ElementsPerChunk)) : std::nullopt;
    const uintptr_t Item = Chunk ? *Chunk + (*Index % Offsets::ObjectArray::ElementsPerChunk) * Offsets::ObjectArray::ItemSize : 0;
    if (!Item || Memory::Read<uintptr_t>(Item + Offsets::ObjectArray::ItemObject) != Generator)
        return false;
    const auto Level = Memory::ReadPointer(Generator + Offsets::UObject::Outer);
    return Level && Memory::ReadPointer(*Level + Offsets::UObject::Outer).value_or(0) == CurrentWorld();
}

std::atomic<int> StaleSteps = 0;

bool SkipStaleMapGenStep(uintptr_t Lambda)
{
    if (IsGeneratorInCurrentWorld(Memory::Read<uintptr_t>(Lambda + LambdaGenerator).value_or(0)))
        return false;
    if (StaleSteps.fetch_add(1) < 3)
        Core::Log::Info("Kartengenerator: Schritt für eine alte Welt ausgelassen");
    return true;
}

void __fastcall MapGenLambdaExecuteHook(uintptr_t Lambda)
{
    if (!SkipStaleMapGenStep(Lambda))
        reinterpret_cast<void(__fastcall*)(uintptr_t)>(At(MapGenLambdaExecute))(Lambda);
}

bool __fastcall MapGenLambdaExecuteIfSafeHook(uintptr_t Lambda)
{
    return !SkipStaleMapGenStep(Lambda) && reinterpret_cast<bool(__fastcall*)(uintptr_t)>(At(MapGenLambdaExecuteIfSafe))(Lambda);
}

bool CheckInventory()
{
    return Code::ExpectVirtual(At(SlotVtable, SupportedForNetworkingSlot), At(DefaultNetworkingSupport), "Slot IsSupportedForNetworking") &&
           Code::ExpectVirtual(At(ItemVtable, SupportedForNetworkingSlot), At(DefaultNetworkingSupport), "Item IsSupportedForNetworking") &&
           Code::ExpectVirtual(At(InventoryVtable, ReadyForReplicationSlot), At(InventoryReadyForReplication), "Inventar ReadyForReplication");
}

// Nur diese drei Klassen, kein globaler UObject- oder ActorComponent-Patch.
bool ApplyInventory(Code::Writer&)
{
    return Code::WriteVirtual(At(SlotVtable, SupportedForNetworkingSlot), reinterpret_cast<uintptr_t>(&SupportsInventoryNetworking)) &&
           Code::WriteVirtual(At(ItemVtable, SupportedForNetworkingSlot), reinterpret_cast<uintptr_t>(&SupportsInventoryNetworking)) &&
           Code::WriteVirtual(At(InventoryVtable, ReadyForReplicationSlot), reinterpret_cast<uintptr_t>(&InventoryReadyForReplicationHook));
}

bool CheckDetector()
{
    // Aufrufziel statt rel32-Bytes, die sich mit jedem Build verschieben.
    return Code::ExpectVirtual(At(DetectorVtable, EndPlaySlot), At(DetectorEndPlay), "EndPlay des Achievement-Detektors") &&
           ExpectBranch(At(ScheduleCall), CallRel32, SetNextTick, "Timer des Achievement-Detektors") &&
           Code::Expect(At(SetNextTick), {0x40, 0x55, 0x53, 0x48, 0x8D, 0x6C, 0x24, 0xB1}, "SetTimerForNextTick") &&
           Code::Expect(At(FindTimer), {0x4C, 0x8B, 0x0A, 0x4C, 0x8B, 0xD1}, "FindTimer") &&
           Code::Expect(At(ClearTimer), {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x54, 0x24, 0x10}, "ClearTimer");
}

bool ApplyDetector(Code::Writer& Code)
{
    // Der CALL bleibt, nur sein Ziel ändert sich. So stimmt die Rücksprungadresse.
    uint8_t* Stub = Code.EmitAbsoluteJump(reinterpret_cast<uintptr_t>(&ScheduleDetectorTimer));
    const auto Delta = Code::Rel32(At(ScheduleCall) + 5, reinterpret_cast<uintptr_t>(Stub));
    if (Code.Failed() || !Delta)
        return false;
    return Code::WriteCode(At(ScheduleCall) + 1, &*Delta, sizeof(*Delta)) &&
           Code::WriteVirtual(At(DetectorVtable, EndPlaySlot), reinterpret_cast<uintptr_t>(&DetectorEndPlayHook));
}

bool CheckMapGenLambda()
{
    return Code::ExpectVirtual(At(MapGenLambdaVtable), At(MapGenLambdaExecute), "Lambda des Kartengenerators, Execute") &&
           Code::ExpectVirtual(At(MapGenLambdaVtable, 8), At(MapGenLambdaExecuteIfSafe), "Lambda des Kartengenerators, ExecuteIfSafe") &&
           Code::Expect(At(MapGenLambdaExecute), {0x48, 0x8B, 0x51, 0x20, 0x48, 0x8B, 0x49, 0x18, 0xE9}, "Lambda des Kartengenerators");
}

bool ApplyMapGenLambda(Code::Writer&)
{
    return Code::WriteVirtual(At(MapGenLambdaVtable), reinterpret_cast<uintptr_t>(&MapGenLambdaExecuteHook)) &&
           Code::WriteVirtual(At(MapGenLambdaVtable, 8), reinterpret_cast<uintptr_t>(&MapGenLambdaExecuteIfSafeHook));
}

// Die Funktion prüft zuerst den Slot (+0x30) und liest das Item danach ohne Prüfung (mov rax,[rsi+0A38h] bei +0x41).
bool CheckRepresentationSize()
{
    static_assert(RepresentationItem == 0xA38, "Prüfbytes unten anpassen");
    return Code::Expect(At(RepresentationSize), {0x48, 0x89, 0x5C, 0x24, 0x10, 0x56, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x83, 0x79, 0x30, 0x00},
                        "Größe des Item-Widgets") &&
           Code::Expect(At(RepresentationSize, 0x41), {0x48, 0x8B, 0x86, 0x38, 0x0A, 0x00, 0x00}, "Größe des Item-Widgets, Item-Feld");
}

bool ApplyRepresentationSize(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(RepresentationSize)), reinterpret_cast<void*>(&RepresentationSizeHook),
                                reinterpret_cast<void**>(&OriginalRepresentationSize));
}

// Je Patch die benutzten Adressen der Signaturtabelle, erzeugt von tools/patch_signatures.py sites.
constexpr uintptr_t ItemLootSites[] = {ItemLoot, LootBaseLoot};
constexpr uintptr_t ScrapLootSites[] = {LootBaseLoot, ScrapLoot};
constexpr uintptr_t PowerUpLootSites[] = {LootBaseLoot, PowerUpLoot};
constexpr uintptr_t LootBaseSites[] = {LootBaseLoot};
constexpr uintptr_t RepresentationSizeSites[] = {RepresentationSize};
constexpr uintptr_t InventorySites[] = {DefaultNetworkingSupport, InventoryReadyForReplication};
constexpr uintptr_t DetectorSites[] = {FindTimer, ClearTimer, SetNextTick, ScheduleCall, DetectorEndPlay};
constexpr uintptr_t MapGenLambdaSites[] = {MapGenLambdaExecute, MapGenLambdaExecuteIfSafe};
const Patch List[] = {
    {"Itemsack-Vergabe nur beim Host, für alle Spieler", &CheckItemLoot, &ApplyItemLoot, ItemLootSites},
    {"Schrott beim Aufsammeln nur beim Host buchen", &CheckScrapLoot, &ApplyScrapLoot, ScrapLootSites},
    {"Power-ups beim Aufsammeln nur beim Host buchen", &CheckPowerUpLoot, &ApplyPowerUpLoot, PowerUpLootSites},
    PowerUpSlotPatch(),
    PowerUpInputPatch(),
    {"Aufsammelklang beim Client je Objekt einmal", &CheckLootBase, &ApplyLootBase, LootBaseSites},
    {"Item-Widget ohne Item: Größe nicht setzen", &CheckRepresentationSize, &ApplyRepresentationSize, RepresentationSizeSites},
    {"Inventar-Unterobjekte replizieren", &CheckInventory, &ApplyInventory, InventorySites},
    {"Timer des Achievement-Detektors beim EndPlay löschen", &CheckDetector, &ApplyDetector, DetectorSites},
    {"Kartengenerator-Schritt nur für die aktuelle Welt", &CheckMapGenLambda, &ApplyMapGenLambda, MapGenLambdaSites},
};
}

std::span<const Patch> InventoryPatches()
{
    return List;
}

bool FilterLootSoundEvent(uintptr_t Object, uintptr_t Function)
{
    return FilterLootSound(Object, Function);
}

void TickLootSound(NetRole Role)
{
    TickLootSoundImpl(Role);
}
}
