// Lokale Inventarbearbeitung des Clients (inventar-lokal), siehe src/Game/README-AUSWAHL.md#inventar-lokal-bearbeiten.
//
// Solange der Client sein Inventar-Panel bearbeitet, laufen dessen Inventar-RPCs (Ablegen, Feldbelegung, Rucksackausbau,
// Pivot, Belohnungs- und Lagerflags) mit der nativen Implementierung lokal statt als Server-RPC. Beim Bestätigen wird
// daraus ein Edit, den der Host mit denselben Funktionen übernimmt. Bis zur Antwort bleibt der Ausgangsstand gemerkt.
#include <windows.h>

#include <algorithm>
#include <cstring>
#include <mutex>
#include <optional>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>

#include "Core/Log.h"
#include "Game/HandEffects.h"
#include "Game/HandPreview.h"
#include "Game/InventoryEditRuntime.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchRuntime.h"

namespace Game::InventoryEdit
{
namespace
{
using Patches::CurrentRole;

// UInventoryComponent.Slots/MyItems, UBackpackSlot.Coordinates/Occupier
constexpr uintptr_t InventorySlots = 0x100, InventoryItems = 0x120;
constexpr uintptr_t SlotCoordinates = 0x28, SlotOccupier = 0x30;
// UInventoryItemInstance
constexpr uintptr_t ItemPivot = 0x28, ItemTurns = 0xD8, ItemData = 0xE0, ItemBroken = 0x110;
constexpr uintptr_t ItemInBackpack = 0x180, ItemIsTrash = 0x184;
constexpr uintptr_t FunctionFlags = 0xB0;
constexpr uint32_t FuncNet = 0x40, FuncNetServer = 0x200000, GarbageOrUnreachable = 0x30;
// EBackpackEffectRemovalStyle
constexpr uint8_t ForceRemoveAllEffects = 0, RetainEffects = 2;

// waffe-client-auswahl: wie das native Panel. Bleibt das Item im Rucksack (verschieben), behält es seine Wirkung (RetainEffects);
// verlässt es ihn, endet sie (ForceRemoveAllEffects). Vorher war es vertauscht: Herausgenommene Waffen feuerten weiter, verschobene
// verloren ihre Wirkung und wurden nicht wieder ausgerüstet.
constexpr uint8_t RemovalStyle(bool StaysInBackpack)
{
    return StaysInBackpack ? RetainEffects : ForceRemoveAllEffects;
}

struct Array
{
    void* Data;
    int32_t Count, Max;
};

uintptr_t Pointer(uintptr_t Address)
{
    return Memory::ReadPointer(Address).value_or(0);
}

bool Alive(uintptr_t Object)
{
    return Object && !(Memory::Read<uint32_t>(Object + Offsets::UObject::Flags).value_or(GarbageOrUnreachable) & GarbageOrUnreachable);
}

uintptr_t Function(uintptr_t& Cache, const char* Name, const char* Outer)
{
    if (!Cache)
        Cache = Objects::FindObject(Name, Outer);
    return Cache;
}

// Server-RPCs beim Client lokal, sonst normal.
void Call(uintptr_t Object, uintptr_t Fn, void* Params, bool Local)
{
    if (Local && (Memory::Read<uint32_t>(Fn + FunctionFlags).value_or(0) & FuncNet))
        Patches::ProcessEventLocal(Object, Fn, Params);
    else
        Objects::ProcessEvent(Object, Fn, Params);
}

std::vector<uintptr_t> SlotPointers(uintptr_t Inventory)
{
    const Array Slots = Memory::Read<Array>(Inventory + InventorySlots).value_or(Array{});
    std::vector<uintptr_t> Result;
    if (!Slots.Data || Slots.Count <= 0 || Slots.Count > 4096)
        return Result;
    for (int32_t i = 0; i < Slots.Count; ++i)
        Result.push_back(Pointer(reinterpret_cast<uintptr_t>(Slots.Data) + i * sizeof(uintptr_t)));
    return Result;
}

// Die Feld-Widgets des Panels hängen an einem nativen Delegate, den nur OnRep_Slots auslöst, beim Client also nur die
// Replikation vom Host. Nach lokal angelegten oder entfernten Feldern ruft der Client es selbst mit dem alten Stand auf,
// sonst erscheinen die Felder erst, wenn der Host später etwas repliziert (ausruestung-felder).
void NotifySlots(uintptr_t Inventory, const std::vector<uintptr_t>& Old)
{
    static uintptr_t OnRepSlots = 0;
    if (!Function(OnRepSlots, "OnRep_Slots", "InventoryComponent") || !Alive(Inventory))
        return;
    if (Old == SlotPointers(Inventory))
        return;
    std::vector<uintptr_t> Copy = Old;
    Array Params{Copy.data(), static_cast<int32_t>(Copy.size()), static_cast<int32_t>(Copy.size())};
    Objects::ProcessEvent(Inventory, OnRepSlots, &Params);
    Core::Log::Info("Inventar lokal: Felder neu angezeigt, {} statt {}", SlotPointers(Inventory).size(), Old.size());
}

std::string ItemLabel(uintptr_t Item)
{
    return Item ? Memory::NameOf(Pointer(Item + ItemData)) : std::string("?");
}

// Inventar-RPCs, die während der Bearbeitung lokal laufen. ApplyAddToBackpackEffect merkt sich der Client nur, der Host löst ihn
// beim Übernehmen aus. Alle anderen Server-RPCs, auch die anderer Klassen (Ausrüsten, Waffen), verwirft der Client, bis der Host
// geantwortet hat: Sie nennen oft Objekte, die es nur beim Client gibt, der Host läse Nullzeiger. Nur Bewegung geht weiter.
enum class Kind : uint8_t
{
    Other,
    InventoryRpc,
    RemoveFromInventory,
    ItemRpc,
    AddEffect,
    Repair,   // InventoryComponent.RepairItem (lager-handel-client)
    Foreign,  // Server-RPC einer anderen Klasse
    Movement, // geht immer an den Host
};

struct Known
{
    Kind Type = Kind::Other;
    std::string Name;
};

const Known& Classify(uintptr_t Fn)
{
    // Mit Sperre: Seit opt-rucksack-ueberlappung fragt auch der ProcessEvent-Filter im Rundenende, nicht nur eine laufende Bearbeitung.
    // Verweise auf Einträge bleiben beim Einfügen gültig.
    static std::unordered_map<uintptr_t, Known> Cache;
    static std::mutex Lock;
    const std::lock_guard Guard(Lock);
    if (const auto It = Cache.find(Fn); It != Cache.end())
        return It->second;
    Known Value;
    // Nur Server-RPCs (FUNC_NetServer): Client-RPCs und Multicasts vom Host laufen beim Client ganz normal.
    if (Memory::Read<uint32_t>(Fn + FunctionFlags).value_or(0) & FuncNetServer)
    {
        const std::string Owner = Memory::NameOf(Pointer(Fn + Offsets::UObject::Outer));
        Value.Name = Memory::NameOf(Fn);
        static const char* const InventoryNames[] = {"AddToBackpack",         "AddToInventory",      "OccupyBackpackSlots",
                                                     "UnoccupyBackpackSlots", "RemoveFromBackpack", "Server_CreateSlotsFromBagItem"};
        static const char* const ItemNames[] = {"SetZeroPivotTile", "UpdateIsInBackpack", "UpdateIsInStash", "UpdateIsReward", "UpdateIsTrash"};
        if (Owner == "InventoryComponent")
        {
            if (Value.Name == "RemoveFromInventory")
                Value.Type = Kind::RemoveFromInventory;
            else if (Value.Name == "ApplyAddToBackpackEffect")
                Value.Type = Kind::AddEffect;
            else if (Value.Name == "RepairItem")
                Value.Type = Kind::Repair;
            else if (std::find(std::begin(InventoryNames), std::end(InventoryNames), Value.Name) != std::end(InventoryNames))
                Value.Type = Kind::InventoryRpc;
        }
        else if (Owner == "InventoryItemInstance" && std::find(std::begin(ItemNames), std::end(ItemNames), Value.Name) != std::end(ItemNames))
            Value.Type = Kind::ItemRpc;
        if (Owner != "InventoryComponent" && Owner != "InventoryItemInstance")
            Value.Type = AlwaysToHost(Value.Name) ? Kind::Movement : Kind::Foreign;
        Value.Name = Owner + "." + Value.Name;
    }
    return Cache.emplace(Fn, std::move(Value)).first->second;
}

enum class Phase : uint8_t
{
    Idle,
    Editing,
    Committed, // Edit gesendet, Antwort des Hosts steht aus
    Reverting, // Ausgangsstand wird lokal wiederhergestellt
};

struct
{
    Phase State = Phase::Idle;
    uintptr_t World = 0;            // Welt, in der die Bearbeitung begann
    uintptr_t Inventory = 0;
    std::vector<uintptr_t> Items;   // Ausgangsstand MyItems
    std::vector<ItemState> States;  // je Item, Source = Index
    std::vector<Loose> Raw;         // lager-edit-stabil: rohe Lage je Item beim Beginn, auch außerhalb des Rucksacks
    std::vector<std::string> Labels; // lager-rezepte-client: Daten, Seltenheit und Zustand je Item beim Beginn, fürs Log des Edits
    std::vector<Tile> Slots;        // Ausgangsfelder
    std::vector<uintptr_t> Choices; // lokale Anzeige-Instanzen
    std::unordered_map<uintptr_t, uint8_t> RemoveContext;
    std::vector<uintptr_t> Effects; // Items mit ApplyAddToBackpackEffect
    std::vector<uintptr_t> Repaired; // lokal reparierte Items (RepairItem)
    std::vector<std::string> Dropped; // schon gemeldete verworfene RPCs
    struct Recorded
    {
        std::vector<uintptr_t> Inputs;
        uintptr_t Output = 0;
        std::string Data, Rarity;
        std::vector<uint32_t> InputHashes; // DataHash je Eingabe beim Aufzeichnen, die Instanz kann danach gelöscht sein
    };
    std::vector<Recorded> Upgrades; // lokal gelaufene Aufwertungen (werkbank-client)
    struct Bought
    {
        uintptr_t Item = 0;
        std::string Data, Rarity;
        int32_t Cost = 0;
    };
    std::vector<Bought> Purchases; // lokal gekaufte Items (opt-haendler-client)
    struct Copied
    {
        uintptr_t Item = 0, Original = 0;
        int32_t Cost = 0;
    };
    std::vector<Copied> Copies; // lokal kopierte Items (opt-kopierladen)
    unsigned Logged = 0;
    uint64_t NextId = 0;
} Session;

// Lokale Instanzen des zuletzt übernommenen Edits, bis die Replikation sie ersetzt hat (ClientSettling).
struct
{
    uintptr_t Inventory = 0;
    std::vector<uintptr_t> Items;
    ULONGLONG Until = 0;
} Settling;

bool Contains(const std::vector<uintptr_t>& List, uintptr_t Value)
{
    return Value && std::find(List.begin(), List.end(), Value) != List.end();
}

bool IsUpgradeOutput(uintptr_t Item)
{
    return Item && std::any_of(Session.Upgrades.begin(), Session.Upgrades.end(), [&](const auto& Next) { return Next.Output == Item; });
}

// opt-airdrop-edit-ungueltig: Eingabe einer schon aufgezeichneten Aufwertung.
bool IsConsumedInput(uintptr_t Item)
{
    return Item && std::any_of(Session.Upgrades.begin(), Session.Upgrades.end(), [&](const auto& Next) { return Contains(Next.Inputs, Item); });
}

bool IsPurchase(uintptr_t Item)
{
    return Item && std::any_of(Session.Purchases.begin(), Session.Purchases.end(), [&](const auto& Next) { return Next.Item == Item; });
}

bool IsCopy(uintptr_t Item)
{
    return Item && std::any_of(Session.Copies.begin(), Session.Copies.end(), [&](const auto& Next) { return Next.Item == Item; });
}

bool BelongsToSession(uintptr_t Item)
{
    return Contains(Session.Items, Item) || Contains(Session.Choices, Item) || IsUpgradeOutput(Item) || IsPurchase(Item) || IsCopy(Item) ||
           Contains(ItemsOf(Session.Inventory), Item);
}

// Endstand eines Items, das während der Bearbeitung entstanden ist oder verbraucht wurde.
ItemState FinalState(uintptr_t Item, const std::vector<uintptr_t>& Now, const std::vector<SlotInfo>& Slots, uint16_t Source)
{
    ItemState State = ReadItem(Item, Slots, Source);
    State.Present = Contains(Now, Item);
    State.AddEffect = State.Present && State.InBackpack && Contains(Session.Effects, Item);
    if (!State.Present)
    {
        State.InBackpack = State.Trash = false;
        State.Tiles.clear();
        const auto It = Session.RemoveContext.find(Item);
        State.RemoveContext = It != Session.RemoveContext.end() ? It->second : 0;
    }
    return State;
}

// Höchstens 200 Zeilen je Bearbeitung. lager-rezepte-client: Wichtige Zeilen (Always, etwa eine Reparatur) zählen nicht mit und stehen
// immer im Log, und eine Zeile, die die vorige wiederholt, zählt nicht. Beim Ziehen eines Items schreibt das Panel den Pivot viele Male;
// im Live-Test am 01.12.2026 war die Grenze in jeder langen Lager-Bearbeitung nach 17 bis 60 s erreicht, spätere Reparaturen fehlten im
// Log, und der Host schien mehr Reparaturen zu buchen, als der Client ausgelöst hatte.
void LogOp(const std::string& Text, bool Always = false)
{
    static std::string Last;
    if (Always)
    {
        Core::Log::Info("Inventar lokal: {}", Text);
        return;
    }
    if (Text == Last && Session.Logged != 0)
        return;
    Last = Text;
    if (++Session.Logged <= 200)
        Core::Log::Info("Inventar lokal: {}", Text);
    else if (Session.Logged == 201)
        Core::Log::Info("Inventar lokal: weitere Züge dieser Bearbeitung stehen nicht mehr einzeln im Log, Reparaturen und Aufwertungen weiterhin");
}

Loose ReadLoose(uintptr_t Item, const std::vector<uintptr_t>& Now)
{
    Loose State;
    State.Present = Contains(Now, Item);
    State.InBackpack = Memory::Read<uint8_t>(Item + ItemInBackpack).value_or(0) != 0;
    State.Turns = Memory::Read<int32_t>(Item + ItemTurns).value_or(0);
    State.Pivot = {Memory::Read<int32_t>(Item + ItemPivot).value_or(0), Memory::Read<int32_t>(Item + ItemPivot + 4).value_or(0)};
    return State;
}

// lager-edit-stabil: Beim Zurückrollen Pivot und Drehung der Ausgangs-Items, die außerhalb des Rucksacks liegen, auf den Stand beim
// Beginn. Der Host hat sie nie geändert; so ist der Ausgangsstand auch für den Desync-Melder vollständig. Drehung über das native
// SetTurns (keine Netzfunktion), der Pivot direkt: SetZeroPivotTile ist ein Server-RPC. Nach einem übernommenen Edit bleibt die Lage
// im Lager, wie der Spieler sie gelegt hat; der Desync-Melder zählt sie seit opt-desync-pivot außerhalb des Rucksacks nicht mehr.
void RestoreLoose(const char* When)
{
    static uintptr_t SetTurns = 0;
    if (!Function(SetTurns, "SetTurns", "InventoryItemInstance") || Session.Raw.size() != Session.Items.size())
        return;
    const std::vector<uintptr_t> Now = ItemsOf(Session.Inventory);
    size_t Restored = 0;
    for (size_t i = 0; i < Session.Items.size(); ++i)
    {
        const uintptr_t Item = Session.Items[i];
        if (!Alive(Item) || !NeedsLooseRestore(Session.Raw[i], ReadLoose(Item, Now)))
            continue;
        const Loose& Start = Session.Raw[i];
        struct
        {
            int32_t Turns;
            bool Instant;
            uint8_t Pad[3];
        } Turns{Start.Turns, true, {}};
        Objects::ProcessEvent(Item, SetTurns, &Turns);
        const int32_t Pivot[2]{Start.Pivot.first, Start.Pivot.second};
        Memory::WriteBytes(Item + ItemPivot, Pivot, sizeof(Pivot));
        ++Restored;
    }
    if (Restored)
        Core::Log::Info("Inventar lokal: Pivot und Drehung von {} Item(s) außerhalb des Rucksacks auf den Ausgangsstand ({})", Restored, When);
}
}

namespace
{
// lager-rezepte-client: MyItems nach dem Zurückrollen wieder in die Reihenfolge vom Beginn der Bearbeitung bringen (RestoredOrder). Das
// Zurückrollen legt entfernte Items mit AddToInventory vorn an, der Host behält seine Reihenfolge und repliziert das Array nicht neu;
// die Quellen des nächsten Edits und die Seltenheiten des Hosts (0x308) nennen aber Plätze. Schreibt nur die Zeiger des lokalen Arrays um,
// ohne Zahl und Inhalt zu ändern.
void RestoreOrder(const char* When)
{
    const uintptr_t Data = Alive(Session.Inventory) ? Pointer(Session.Inventory + InventoryItems) : 0;
    const int32_t Count = Data ? Memory::Read<int32_t>(Session.Inventory + InventoryItems + 8).value_or(0) : 0;
    const std::vector<uintptr_t> Now = ItemsOf(Session.Inventory);
    if (!Data || Count <= 0 || static_cast<size_t>(Count) != Now.size())
        return;
    const std::vector<uintptr_t> Want = RestoredOrder(Session.Items, Now);
    if (Want == Now || Want.size() != Now.size())
        return;
    const bool Written = Memory::WriteBytes(Data, Want.data(), Want.size() * sizeof(uintptr_t));
    Core::Log::Info("Inventar lokal: Reihenfolge von {} Items auf den Ausgangsstand ({}), geschrieben={}", Want.size(), When, Written);
}
}

std::vector<uintptr_t> ItemsOf(uintptr_t Inventory)
{
    std::vector<uintptr_t> Items;
    const uintptr_t Data = Alive(Inventory) ? Pointer(Inventory + InventoryItems) : 0;
    const int32_t Count = Data ? Memory::Read<int32_t>(Inventory + InventoryItems + 8).value_or(0) : 0;
    for (int32_t i = 0; i < Count && Count <= 4096; ++i)
        if (const uintptr_t Item = Pointer(Data + 8 * i))
            Items.push_back(Item);
    return Items;
}

std::vector<SlotInfo> SlotsOf(uintptr_t Inventory)
{
    std::vector<SlotInfo> Slots;
    const uintptr_t Data = Alive(Inventory) ? Pointer(Inventory + InventorySlots) : 0;
    const int32_t Count = Data ? Memory::Read<int32_t>(Inventory + InventorySlots + 8).value_or(0) : 0;
    for (int32_t i = 0; i < Count && Count <= 1024; ++i)
    {
        const uintptr_t Slot = Pointer(Data + 8 * i);
        if (!Alive(Slot))
            continue;
        SlotInfo Info;
        Info.Slot = Slot;
        Info.At = {Memory::Read<int32_t>(Slot + SlotCoordinates).value_or(0), Memory::Read<int32_t>(Slot + SlotCoordinates + 4).value_or(0)};
        Info.Occupier = Pointer(Slot + SlotOccupier);
        Slots.push_back(Info);
    }
    return Slots;
}

uint32_t DataHashOf(uintptr_t Item)
{
    const uintptr_t Data = Item ? Pointer(Item + ItemData) : 0;
    return Data ? NameHash(Memory::NameOf(Data)) : 0;
}

ItemState ReadItem(uintptr_t Item, const std::vector<SlotInfo>& Slots, uint16_t Source)
{
    ItemState State;
    State.Source = Source;
    State.DataHash = DataHashOf(Item);
    State.InBackpack = Memory::Read<uint8_t>(Item + ItemInBackpack).value_or(0) != 0;
    State.Trash = Memory::Read<uint8_t>(Item + ItemIsTrash).value_or(0) != 0;
    State.Broken = Memory::Read<uint8_t>(Item + ItemBroken).value_or(0) != 0;
    if (State.InBackpack)
    {
        State.Turns = Memory::Read<int32_t>(Item + ItemTurns).value_or(0);
        State.Pivot = {Memory::Read<int32_t>(Item + ItemPivot).value_or(0), Memory::Read<int32_t>(Item + ItemPivot + 4).value_or(0)};
        for (const SlotInfo& Slot : Slots)
            if (Slot.Occupier == Item)
                State.Tiles.push_back(Slot.At);
        State.Tiles = Sorted(std::move(State.Tiles));
    }
    return State;
}

void RefreshEffects(uintptr_t Inventory)
{
    static uintptr_t GetEffectManager = 0, RefreshItemEffects = 0;
    if (!Function(GetEffectManager, "GetEffectManager", "InventoryComponent") || !Function(RefreshItemEffects, "RefreshItemEffects", "InventoryComponent") ||
        !Alive(Inventory))
    {
        Core::Log::Warn("Inventar lokal: Wirkungen nicht aufgefrischt, Funktion oder Inventar fehlt");
        return;
    }
    uintptr_t Manager = 0;
    Objects::ProcessEvent(Inventory, GetEffectManager, &Manager);
    if (!Alive(Manager))
    {
        Core::Log::Warn("Inventar lokal: Wirkungen nicht aufgefrischt, kein EffectManager");
        return;
    }
    // InventoryComponent_RefreshItemEffects: bool IncludeBackpackEffects (+0), UCharacterEffectManager* (+8).
    struct
    {
        bool IncludeBackpackEffects;
        uint8_t Pad[7];
        uintptr_t EffectManager;
    } Params{false, {}, Manager};
    static_assert(sizeof(Params) == 0x10);
    Objects::ProcessEvent(Inventory, RefreshItemEffects, &Params);
}

bool Apply(uintptr_t Inventory, const std::vector<uintptr_t>& Items, const std::vector<ItemState>& Current, const std::vector<ItemState>& Target,
           const std::vector<Tile>& Create, const std::vector<uintptr_t>& Destroy, bool Local)
{
    static uintptr_t Unoccupy = 0, RemoveFromBackpack = 0, RemoveFromInventory = 0, AddToInventory = 0, DestroySlot = 0, CreateSlots = 0,
                     TryGetSlot = 0, AddToBackpack = 0, Occupy = 0, SetTurns = 0, SetPivot = 0, UpdateTrash = 0, Repair = 0;
    if (!Function(Unoccupy, "UnoccupyBackpackSlots", "InventoryComponent") || !Function(RemoveFromBackpack, "RemoveFromBackpack", "InventoryComponent") ||
        !Function(RemoveFromInventory, "RemoveFromInventory", "InventoryComponent") || !Function(AddToInventory, "AddToInventory", "InventoryComponent") ||
        !Function(DestroySlot, "DestroySlotInstance", "InventoryComponent") || !Function(CreateSlots, "Server_CreateSlotsFromBagItem", "InventoryComponent") ||
        !Function(TryGetSlot, "TryGetSlotWithCoordinates", "InventoryComponent") || !Function(AddToBackpack, "AddToBackpack", "InventoryComponent") ||
        !Function(Occupy, "OccupyBackpackSlots", "InventoryComponent") || !Function(SetTurns, "SetTurns", "InventoryItemInstance") ||
        !Function(SetPivot, "SetZeroPivotTile", "InventoryItemInstance") || !Function(UpdateTrash, "UpdateIsTrash", "InventoryItemInstance") ||
        !Function(Repair, "RepairItem", "InventoryComponent"))
    {
        Core::Log::Warn("Inventar lokal: native Inventarfunktionen nicht gefunden");
        return false;
    }
    if (!Alive(Inventory) || Items.size() != Current.size() || Items.size() != Target.size())
        return false;
    bool Ok = true;
    const std::vector<uintptr_t> OldSlots = Local ? SlotPointers(Inventory) : std::vector<uintptr_t>{};
    for (const Step& Next : Plan(Current, Target, !Create.empty(), !Destroy.empty()))
    {
        const uintptr_t Item = Next.Item < Items.size() ? Items[Next.Item] : 0;
        if (Next.Kind != StepKind::CreateSlots && Next.Kind != StepKind::DestroySlots && !Alive(Item))
        {
            Ok = false;
            continue;
        }
        switch (Next.Kind)
        {
        case StepKind::Repair:
        {
            // lager-handel-client: natives RepairItem, beim Host autoritativ. Den Schrott bucht der Host getrennt (BookTrade).
            uintptr_t Params = Item;
            Call(Inventory, Repair, &Params, Local);
            break;
        }
        case StepKind::Break:
        {
            // Nur beim Zurückrollen des Clients: Seine lokale Reparatur zurücknehmen. Beim Host kommt das nie vor (geprüft).
            if (!Local)
            {
                Ok = false;
                break;
            }
            const uint8_t Broken = 1;
            Memory::WriteBytes(Item + ItemBroken, &Broken, sizeof(Broken));
            break;
        }
        case StepKind::Unplace:
        {
            uintptr_t Params = Item;
            Call(Inventory, Unoccupy, &Params, Local);
            struct
            {
                uintptr_t Item;
                uint8_t Style, Pad[7];
            } Remove{Item, RemovalStyle(Target[Next.Item].Present && Target[Next.Item].InBackpack), {}};
            Call(Inventory, RemoveFromBackpack, &Remove, Local);
            break;
        }
        case StepKind::Remove:
        {
            struct
            {
                uintptr_t Item;
                uint8_t Context;
                bool Destroy;
                uint8_t Pad[6];
            } Params{Item, Target[Next.Item].RemoveContext, !Local, {}};
            static_assert(sizeof(Params) == 0x10);
            Call(Inventory, RemoveFromInventory, &Params, Local);
            break;
        }
        case StepKind::Add:
        {
            struct
            {
                uintptr_t Item;
                bool SystemAdd;
                uint8_t Pad[3];
                int32_t Position;
                bool AllowP2Reserve;
                uint8_t Pad2[7];
            } Params{Item, true, {}, -1, false, {}};
            static_assert(sizeof(Params) == 0x18);
            Call(Inventory, AddToInventory, &Params, Local);
            break;
        }
        case StepKind::DestroySlots:
            for (const uintptr_t Slot : Destroy)
            {
                uintptr_t Params = Slot;
                Call(Inventory, DestroySlot, &Params, Local);
            }
            break;
        case StepKind::CreateSlots:
        {
            std::vector<int32_t> Coordinates;
            for (const auto& [X, Y] : Create)
            {
                Coordinates.push_back(X);
                Coordinates.push_back(Y);
            }
            Array Params{Coordinates.data(), static_cast<int32_t>(Create.size()), static_cast<int32_t>(Create.size())};
            Call(Inventory, CreateSlots, &Params, Local);
            break;
        }
        case StepKind::Place:
        {
            const ItemState& Goal = Target[Next.Item];
            std::vector<uintptr_t> Slots;
            for (const auto& [X, Y] : Goal.Tiles)
            {
                struct
                {
                    int32_t X, Y;
                    uintptr_t Slot;
                    bool Found;
                    uint8_t Pad[7];
                } Params{X, Y, 0, false, {}};
                static_assert(sizeof(Params) == 0x18);
                Objects::ProcessEvent(Inventory, TryGetSlot, &Params);
                if (!Params.Found || !Params.Slot)
                    break;
                Slots.push_back(Params.Slot);
            }
            if (Slots.size() != Goal.Tiles.size())
            {
                Core::Log::Warn("Inventar lokal: Feld für {} fehlt, bleibt im Lager", ItemLabel(Item));
                Ok = false;
                break;
            }
            struct
            {
                int32_t Turns;
                bool Instant;
                uint8_t Pad[3];
            } Turns{Goal.Turns, true, {}};
            Objects::ProcessEvent(Item, SetTurns, &Turns);
            int32_t Pivot[2]{Goal.Pivot.first, Goal.Pivot.second};
            Call(Item, SetPivot, Pivot, Local);
            uintptr_t Add = Item;
            Call(Inventory, AddToBackpack, &Add, Local);
            struct
            {
                uintptr_t Item;
                Array Slots;
            } Params{Item, {Slots.data(), static_cast<int32_t>(Slots.size()), static_cast<int32_t>(Slots.size())}};
            static_assert(sizeof(Params) == 0x18);
            // AddToBackpack ruft ApplyAddToBackpackEffect beim Host selbst auf (Trace). Ein zweiter Aufruf
            // würde die Rucksackwirkung doppelt anlegen. Die Itemwirkungen setzt RefreshEffects danach neu.
            Call(Inventory, Occupy, &Params, Local);
            break;
        }
        case StepKind::Trash:
        {
            struct
            {
                bool Trash;
                uint8_t Pad[7];
            } Params{Target[Next.Item].Trash, {}};
            Call(Item, UpdateTrash, &Params, Local);
            break;
        }
        }
    }
    if (Local)
        NotifySlots(Inventory, OldSlots);
    // Ergebnis gegen das Ziel prüfen.
    const std::vector<SlotInfo> Slots = SlotsOf(Inventory);
    const std::vector<uintptr_t> Now = ItemsOf(Inventory);
    for (size_t i = 0; i < Items.size(); ++i)
    {
        ItemState Reached = Contains(Now, Items[i]) && Alive(Items[i]) ? ReadItem(Items[i], Slots, Target[i].Source) : ItemState{};
        if (!Contains(Now, Items[i]) || !Alive(Items[i]))
            Reached.Present = false;
        Reached.DataHash = Target[i].DataHash;
        Reached.RemoveContext = Target[i].RemoveContext;
        Reached.AddEffect = Target[i].AddEffect;
        if (!SameState(Reached, Target[i]))
        {
            // lager-edit-ablehnung: Ist und Soll vollständig, damit ein unvollständiges Übernehmen oder Zurückrollen aus dem Log lesbar ist.
            const ItemState& Want = Target[i];
            Core::Log::Warn("Inventar lokal: {} danach abweichend: vorhanden {}/{}, im Rucksack {}/{}, Drehung {}/{}, Pivot ({}, {})/({}, {}), Felder "
                            "{}/{}, Papierkorb {}/{}, kaputt {}/{} (ist/soll)",
                            ItemLabel(Items[i]), Reached.Present, Want.Present, Reached.InBackpack, Want.InBackpack, Reached.Turns, Want.Turns,
                            Reached.Pivot.first, Reached.Pivot.second, Want.Pivot.first, Want.Pivot.second, Reached.Tiles.size(), Want.Tiles.size(),
                            Reached.Trash, Want.Trash, Reached.Broken, Want.Broken);
            Ok = false;
        }
    }
    return Ok;
}

// waffe-client-auswahl: Hände-Vorschau beim Client. Die Itemwirkungen (auch belegte Hände, UDDCharacterAttributeSet.OccupiedHands)
// setzt nur der Host, beim Client verwirft RouteClientRpc die Wirkungs-RPCs. Ohne Vorschau gibt ein abgelegtes Waffenitem
// während der Bearbeitung keinen Waffenslot frei, und das Panel lässt keine neue Waffe zu. Der Client rechnet darum
// lokal nach: Ausgangswert + (Hände der Rucksackitems jetzt - beim Start). Verbindlich bleibt der Host: Nach dem Übernehmen
// kommt sein Wert über die native Replikation, bei Ablehnung stellt RevertClient den Ausgangswert wieder her.
constexpr uintptr_t AttributeOccupiedHands = 0x110, AttributeBase = 0x8, AttributeCurrent = 0xC;
// client-roboterarm: Zusätzliche Hände (UDDCharacterAttributeSet.ExtraHands) rechnet der Client genauso vor. Der Roboterarm gibt
// sie als GameplayEffect, den nur der Host beim Übernehmen anlegt; ohne Vorschau lehnt das Panel die Waffe ab, für die der
// Spieler den Arm in derselben Bearbeitung abgelegt hat. Quelle sind die Item-Daten, siehe HandPreview.h.
constexpr uintptr_t AttributeExtraHands = 0x100;
constexpr uintptr_t ItemRarity = 0x118; // UInventoryItemInstance.Rarity
// FItemEffectWrapper: Type, GameplayEffect, ForceGameplayEffectLevel, ForceScalingGameplayEffectLevel, GameplayEffectLevel,
// ScalingGameplayEffectLevel (UFloatData).
constexpr uintptr_t DataEffectWrappers = 0x118, WrapperSize = 0xB0, WrapperType = 0x00, WrapperEffect = 0x20;
constexpr uintptr_t WrapperForceLevel = 0x28, WrapperForceScalingLevel = 0x29, WrapperLevel = 0x2C, WrapperScalingLevel = 0x30;
constexpr uint8_t WrapperTypeGameplayEffect = 1; // EItemEffectType
constexpr uintptr_t ScalingUsesPlayerLevel = 0x50; // URarityScalingFloatData.UsePlayerLevelScaling
constexpr uintptr_t ClassDefaultObject = 0x118;
// UGameplayEffect.Modifiers, FGameplayModifierInfo: Attribute.AttributeName (FString), ModifierOp, ModifierMagnitude mit
// MagnitudeCalculationType, ScalableFloatMagnitude.Value und .Curve (CurveTable, RowName).
constexpr uintptr_t EffectModifiers = 0x428, ModifierSize = 0x338, ModifierOp = 0x38, ModifierCalculation = 0x40;
constexpr uintptr_t ModifierValue = 0x48, ModifierCurveTable = 0x50, ModifierCurveRow = 0x58;
constexpr int32_t MaxWrappers = 32, MaxModifiers = 16;

struct
{
    uintptr_t Character = 0, Set = 0;
    float Base = 0, Current = 0;
    int32_t Start = 0;
    float ExtraBase = 0, ExtraCurrent = 0, ExtraStart = 0;
} Hands;

// Das Attributset der Figur gehört dem PlayerState, nicht der Figur. AController.PlayerState / .Pawn.
constexpr uintptr_t ControllerPlayerState = 0x2B0, ControllerPawn = 0x2E8;

uintptr_t AttributeSetOf(uintptr_t PlayerState)
{
    if (!PlayerState)
        return 0;
    for (int32_t i = 0, Count = Objects::Count(); i < Count; ++i)
        if (const uintptr_t Object = Objects::At(i);
            Object && Pointer(Object + Offsets::UObject::Outer) == PlayerState && Objects::IsA(Object, "DDCharacterAttributeSet") && Alive(Object))
            return Object;
    return 0;
}

int32_t HandsInBackpack(uintptr_t Inventory, uintptr_t Character)
{
    static uintptr_t Required = 0, Library = 0;
    if (!Function(Required, "GetHandsRequiredForItem", "InventoryEffectHelperLibrary") || !Function(Library, "Default__InventoryEffectHelperLibrary", ""))
        return 0;
    int32_t Total = 0;
    for (const uintptr_t Item : ItemsOf(Inventory))
    {
        if (!Alive(Item) || !Memory::Read<uint8_t>(Item + ItemInBackpack).value_or(0))
            continue;
        // InventoryEffectHelperLibrary_GetHandsRequiredForItem
        struct
        {
            uintptr_t Character, Item, Inventory;
            Array AdditionalSlots;
            bool IgnoreModifier;
            uint8_t Pad[3];
            int32_t ReturnValue;
        } Params{Character, Item, Inventory, {}, false, {}, 0};
        static_assert(sizeof(Params) == 0x30);
        Objects::ProcessEvent(Library, Required, &Params);
        Total += Params.ReturnValue;
    }
    return Total;
}

bool ExtraHandsPreviewOff()
{
    // Diagnose: Mit DDCOOP_HANDS_PREVIEW_NATIVE=1 bleibt ExtraHands beim Client bis zur Antwort des Hosts, zum Vergleich vorher/nachher.
    static const bool Off = []
    {
        char Value[4]{};
        return GetEnvironmentVariableA("DDCOOP_HANDS_PREVIEW_NATIVE", Value, sizeof(Value)) == 1 && Value[0] == '1';
    }();
    return Off;
}

// Stufe des Effekts aus den Item-Daten, mit den Funktionen des Spiels (UFloatData.GetContextualValueForRarity).
std::optional<float> EffectLevelOf(uintptr_t Wrapper, uintptr_t Rarity)
{
    const bool ForceScaling = Memory::Read<uint8_t>(Wrapper + WrapperForceScalingLevel).value_or(0) != 0;
    const bool ForceFixed = Memory::Read<uint8_t>(Wrapper + WrapperForceLevel).value_or(0) != 0;
    std::optional<float> Scaling;
    static uintptr_t ForRarity = 0;
    if (const uintptr_t Data = Pointer(Wrapper + WrapperScalingLevel);
        ForceScaling && Data && Objects::IsA(Data, "FloatData") && Function(ForRarity, "GetContextualValueForRarity", "FloatData") &&
        // Werte, die an der Spielerstufe hängen, kennt nur der Host sicher.
        !(Objects::IsA(Data, "RarityScalingFloatData") && Memory::Read<uint8_t>(Data + ScalingUsesPlayerLevel).value_or(1)))
    {
        struct
        {
            uintptr_t Rarity;
            int32_t PlayerLevel;
            float ReturnValue;
        } Params{Rarity, 1, 0};
        static_assert(sizeof(Params) == 0x10);
        Objects::ProcessEvent(Data, ForRarity, &Params);
        Scaling = Params.ReturnValue;
    }
    return HandPreview::EffectLevel(ForceScaling, Scaling, ForceFixed, Memory::Read<int32_t>(Wrapper + WrapperLevel).value_or(0));
}

// Wert der Kurve des Modifikators für die Stufe (UDataTableFunctionLibrary.EvaluateCurveTableRow), 1 ohne Kurve.
std::optional<float> CurveFactor(uintptr_t Modifier, std::optional<float> Level)
{
    const uintptr_t Table = Pointer(Modifier + ModifierCurveTable);
    if (!Table)
        return 1.0f;
    static uintptr_t Evaluate = 0, Library = 0;
    if (!Level || !Objects::IsA(Table, "CurveTable") || !Function(Evaluate, "EvaluateCurveTableRow", "DataTableFunctionLibrary") ||
        !Function(Library, "Default__DataTableFunctionLibrary", ""))
        return std::nullopt;
    struct
    {
        uintptr_t Table;
        uint64_t Row; // FName
        float In;
        uint8_t Result, Pad[3];
        float Out;
        uint8_t Pad2[4];
        Array Context; // FString, leer
    } Params{Table, Memory::Read<uint64_t>(Modifier + ModifierCurveRow).value_or(0), *Level, 1, {}, 0, {}, {}};
    static_assert(sizeof(Params) == 0x30);
    Objects::ProcessEvent(Library, Evaluate, &Params);
    return Params.Result == 0 ? std::optional<float>(Params.Out) : std::nullopt; // EEvaluateCurveTableResult::RowFound
}

// Hände, die die Wirkungen dieses Items sicher geben. Je Item-Daten und Seltenheit einmal gelesen; die Assets bleiben geladen.
float ExtraHandsOfItem(uintptr_t Item)
{
    const uintptr_t Data = Pointer(Item + ItemData), Rarity = Pointer(Item + ItemRarity);
    if (!Data)
        return 0;
    static std::vector<std::tuple<uintptr_t, uintptr_t, float>> Known;
    for (const auto& [KnownData, KnownRarity, Granted] : Known)
        if (KnownData == Data && KnownRarity == Rarity)
            return Granted;
    float Total = 0;
    const uintptr_t Wrappers = Pointer(Data + DataEffectWrappers);
    const int32_t Count = Memory::Read<int32_t>(Data + DataEffectWrappers + 8).value_or(0);
    for (int32_t i = 0; Wrappers && i < Count && Count <= MaxWrappers; ++i)
    {
        const uintptr_t Wrapper = Wrappers + i * WrapperSize;
        const uintptr_t Class = Pointer(Wrapper + WrapperEffect);
        if (Memory::Read<uint8_t>(Wrapper + WrapperType).value_or(0xFF) != WrapperTypeGameplayEffect || !Class || !Objects::IsA(Class, "Class"))
            continue;
        const uintptr_t Default = Pointer(Class + ClassDefaultObject);
        if (!Default || !Objects::IsA(Default, "GameplayEffect"))
            continue;
        const uintptr_t Modifiers = Pointer(Default + EffectModifiers);
        const int32_t ModifierCount = Memory::Read<int32_t>(Default + EffectModifiers + 8).value_or(0);
        for (int32_t k = 0; Modifiers && k < ModifierCount && ModifierCount <= MaxModifiers; ++k)
        {
            const uintptr_t Modifier = Modifiers + k * ModifierSize;
            // FString: Zeiger auf UTF-16 und Länge mit Nullzeichen. Attributnamen sind ASCII.
            const uintptr_t Text = Pointer(Modifier);
            const int32_t Length = Memory::Read<int32_t>(Modifier + 8).value_or(0);
            std::string Name;
            for (int32_t c = 0; Text && c + 1 < Length && Length <= 64; ++c)
                Name.push_back(static_cast<char>(Memory::Read<uint16_t>(Text + c * 2).value_or(0)));
            if (Name != "ExtraHands")
                continue;
            Total += HandPreview::ExtraHandsOfModifier(Name, Memory::Read<uint8_t>(Modifier + ModifierOp).value_or(0xFF),
                                                       Memory::Read<uint8_t>(Modifier + ModifierCalculation).value_or(0xFF),
                                                       Memory::Read<float>(Modifier + ModifierValue).value_or(0),
                                                       CurveFactor(Modifier, EffectLevelOf(Wrapper, Rarity)));
        }
    }
    if (Total > 0)
        Core::Log::Info("Inventar lokal: {} ({}) gibt {} zusätzliche Hand/Hände (aus den Item-Daten)", Memory::NameOf(Data),
                        Rarity ? Memory::NameOf(Rarity) : std::string("-"), Total);
    if (Known.size() < 256)
        Known.emplace_back(Data, Rarity, Total);
    return Total;
}

float ExtraHandsInBackpack(uintptr_t Inventory)
{
    float Total = 0;
    for (const uintptr_t Item : ItemsOf(Inventory))
        if (Alive(Item) && Memory::Read<uint8_t>(Item + ItemInBackpack).value_or(0))
            Total += ExtraHandsOfItem(Item);
    return Total;
}

// Anzeige setzen. Kein OnRep_OccupiedHands: Das ließe das ASC den Wert aus seinen Modifikatoren neu berechnen und die Vorschau
// sofort überschreiben. RefreshHandsBar zeichnet den Balken nicht neu (im Spiel geprüft), darum UpdateCurrentHandsBar mit dem
// Wert, den sonst die Attributänderung liefert. Der Client zeigt den Balken HandBarSinglePlayer mit CachedCharacter = eigene Figur.
// MaxHands >= 0 setzt zuerst die Länge des Balkens (UpdateMaxHandsBar), wenn sich die zusätzlichen Hände geändert haben.
void ShowHands(int32_t Occupied, int32_t MaxHands = -1)
{
    constexpr uintptr_t HandBarCharacter = 0x348; // UHandBarDisplay.CachedCharacter
    static uintptr_t Update = 0, UpdateMax = 0;
    if (!Function(Update, "UpdateCurrentHandsBar", "HandBarDisplay") || !Function(UpdateMax, "UpdateMaxHandsBar", "HandBarDisplay"))
        return;
    for (int32_t i = 0, Count = Objects::Count(); i < Count; ++i)
        if (const uintptr_t Object = Objects::At(i); Object && Pointer(Object + HandBarCharacter) == Hands.Character &&
                                                     Objects::IsA(Object, "HandBarDisplay") && Alive(Object))
        {
            if (MaxHands >= 0)
            {
                int32_t Limit = MaxHands;
                Objects::ProcessEvent(Object, UpdateMax, &Limit);
            }
            int32_t Params = Occupied;
            Objects::ProcessEvent(Object, Update, &Params);
        }
}

// Freie Hände, wie sie das Spiel für die Figur rechnet (InventoryEffectHelperLibrary.GetFreeHands), -1 ohne Funktion.
int32_t FreeHands(uintptr_t Character)
{
    static uintptr_t Free = 0, Library = 0;
    if (!Character || !Function(Free, "GetFreeHands", "InventoryEffectHelperLibrary") ||
        !Function(Library, "Default__InventoryEffectHelperLibrary", ""))
        return -1;
    struct
    {
        uintptr_t Character;
        int32_t ReturnValue;
        uint8_t Pad[4];
    } Params{Character, -1, {}};
    static_assert(sizeof(Params) == 0x10);
    Objects::ProcessEvent(Library, Free, &Params);
    return Params.ReturnValue;
}

void WriteHands(float Base, float Current, float ExtraBase, float ExtraCurrent)
{
    const float OldBase = Memory::Read<float>(Hands.Set + AttributeOccupiedHands + AttributeBase).value_or(0);
    const float OldCurrent = Memory::Read<float>(Hands.Set + AttributeOccupiedHands + AttributeCurrent).value_or(0);
    const float OldExtraBase = Memory::Read<float>(Hands.Set + AttributeExtraHands + AttributeBase).value_or(0);
    const float OldExtra = Memory::Read<float>(Hands.Set + AttributeExtraHands + AttributeCurrent).value_or(0);
    const bool Occupied = OldBase != Base || OldCurrent != Current, Extra = OldExtraBase != ExtraBase || OldExtra != ExtraCurrent;
    if (!Occupied && !Extra)
        return;
    Memory::WriteBytes(Hands.Set + AttributeOccupiedHands + AttributeBase, &Base, sizeof(Base));
    Memory::WriteBytes(Hands.Set + AttributeOccupiedHands + AttributeCurrent, &Current, sizeof(Current));
    int32_t MaxHands = -1;
    if (Extra)
    {
        Memory::WriteBytes(Hands.Set + AttributeExtraHands + AttributeBase, &ExtraBase, sizeof(ExtraBase));
        Memory::WriteBytes(Hands.Set + AttributeExtraHands + AttributeCurrent, &ExtraCurrent, sizeof(ExtraCurrent));
        // Länge des Balkens aus der Rechnung des Spiels: frei + belegt.
        const int32_t Free = FreeHands(Hands.Character);
        if (Free >= 0)
            MaxHands = Free + static_cast<int32_t>(Current);
        Core::Log::Info("Inventar lokal: Hände-Vorschau zusätzlich {} statt {}, frei {}", ExtraCurrent, OldExtra, Free);
    }
    ShowHands(static_cast<int32_t>(Current), MaxHands);
    if (Occupied)
        Core::Log::Info("Inventar lokal: Hände-Vorschau {} statt {}", Current, OldCurrent);
}

void BeginHands(uintptr_t Inventory, uintptr_t Controller)
{
    Hands = {};
    const uintptr_t Character = Pointer(Controller + ControllerPawn), PlayerState = Pointer(Controller + ControllerPlayerState);
    Hands.Set = AttributeSetOf(PlayerState);
    if (!Hands.Set)
    {
        Core::Log::Warn("Inventar lokal: Attributset nicht gefunden (PlayerState {:#x}, Figur {:#x}), keine Hände-Vorschau", PlayerState, Character);
        return;
    }
    Hands.Character = Character;
    // opt-haende-vorschau-items: Abzug und Buffs von Hantel, Hand des Blutes und Plasmahand zuerst angleichen, sonst zählt der
    // Ausgangswert die Waffen ungesenkt.
    HandEffect::Reconcile(true);
    Hands.Base = Memory::Read<float>(Hands.Set + AttributeOccupiedHands + AttributeBase).value_or(0);
    Hands.Current = Memory::Read<float>(Hands.Set + AttributeOccupiedHands + AttributeCurrent).value_or(0);
    Hands.Start = HandsInBackpack(Inventory, Character);
    Hands.ExtraBase = Memory::Read<float>(Hands.Set + AttributeExtraHands + AttributeBase).value_or(0);
    Hands.ExtraCurrent = Memory::Read<float>(Hands.Set + AttributeExtraHands + AttributeCurrent).value_or(0);
    Hands.ExtraStart = ExtraHandsInBackpack(Inventory);
    Core::Log::Info("Inventar lokal: Hände belegt {}, Rucksack braucht {}, zusätzlich {} (Rucksack gibt {}), frei {}", Hands.Current, Hands.Start,
                    Hands.ExtraCurrent, Hands.ExtraStart, FreeHands(Character));
}

void PreviewHands()
{
    if (!Hands.Set || !Alive(Hands.Set) || !Alive(Hands.Character))
        return;
    // opt-haende-vorschau-items: Lage im Rucksack hat sich geändert, Abzug je Feld und Buffs folgen ihr vor dem Zählen.
    HandEffect::Reconcile();
    const float Delta = static_cast<float>(HandsInBackpack(Session.Inventory, Hands.Character) - Hands.Start);
    const float Extra = ExtraHandsPreviewOff()
                            ? Hands.ExtraCurrent
                            : HandPreview::Preview(Hands.ExtraCurrent, Hands.ExtraStart, ExtraHandsInBackpack(Session.Inventory));
    // Basis und aktueller Wert gehen gemeinsam: Der Effekt des Hosts ändert nur den aktuellen Wert, die Basis bleibt.
    WriteHands(Hands.Base, std::max(0.0f, Hands.Current + Delta), Hands.ExtraBase, Extra);
}

// Ablehnung oder Abbruch: Ausgangswert wieder setzen. Nach dem Übernehmen nichts schreiben, dann gilt der replizierte Wert.
void EndHands(bool Restore)
{
    if (Restore && Hands.Set && Alive(Hands.Set))
        WriteHands(Hands.Base, Hands.Current, Hands.ExtraBase, Hands.ExtraCurrent);
    Hands = {};
}

void BeginClient(uintptr_t Inventory, const std::vector<uintptr_t>& Choices, uintptr_t Controller)
{
    if (Session.State == Phase::Editing)
        RevertClient("neue Bearbeitung");
    if (Session.State == Phase::Committed)
        Core::Log::Warn("Inventar lokal: neue Bearbeitung, obwohl die Antwort zur letzten fehlt");
    const uint64_t NextId = Session.NextId;
    Session = {};
    Session.NextId = NextId;
    Session.State = Phase::Editing;
    Session.World = Patches::CurrentWorld();
    Session.Inventory = Inventory;
    Session.Items = ItemsOf(Inventory);
    Session.Choices = Choices;
    const std::vector<SlotInfo> Slots = SlotsOf(Inventory);
    for (size_t i = 0; i < Session.Items.size(); ++i)
    {
        Session.States.push_back(ReadItem(Session.Items[i], Slots, static_cast<uint16_t>(i)));
        Session.Raw.push_back(ReadLoose(Session.Items[i], Session.Items));
        const uintptr_t Rarity = Pointer(Session.Items[i] + ItemRarity);
        // lager-rezepte-client: Zustand zu Beginn, damit der Host unter Instanzen gleicher Daten die gemeinte findet (ResolveSources).
        Session.States.back().BaseRarity = Rarity ? NameHash(Memory::NameOf(Rarity)) : 0u;
        Session.States.back().BaseBroken = Session.States.back().Broken;
        Session.Labels.push_back(std::format("{} {}, {}", ItemLabel(Session.Items[i]), Rarity ? Memory::NameOf(Rarity) : std::string("ohne Seltenheit"),
                                             Session.States.back().Broken ? "kaputt" : "heil"));
    }
    for (const SlotInfo& Slot : Slots)
        Session.Slots.push_back(Slot.At);
    Core::Log::Info("Inventar lokal: Bearbeitung beginnt, {} Items, {} Felder, {} Belohnungen", Session.Items.size(), Session.Slots.size(), Choices.size());
    BeginHands(Inventory, Controller);
}

bool ClientEditing()
{
    return Session.State == Phase::Editing;
}

bool ClientIdle()
{
    return Session.State == Phase::Idle;
}

bool ClientOutlivedWorld()
{
    return OutlivedWorld(Session.State == Phase::Idle, Session.World, Patches::CurrentWorld());
}

bool ClientEditingInventory(uintptr_t Inventory)
{
    return Session.State == Phase::Editing && Inventory && Session.Inventory == Inventory;
}

namespace
{
size_t RemoveConsumedInputs();
}

void RecordUpgrade(const std::vector<uintptr_t>& Inputs, uintptr_t Output, uintptr_t Data, uintptr_t Rarity)
{
    if (Session.State != Phase::Editing || !Output)
        return;
    std::vector<uint32_t> Hashes;
    for (const uintptr_t Input : Inputs)
        Hashes.push_back(DataHashOf(Input));
    Session.Upgrades.push_back(
        {Inputs, Output, Data ? Memory::NameOf(Data) : std::string{}, Rarity ? Memory::NameOf(Rarity) : std::string{}, std::move(Hashes)});
    // lager-rezepte-client: Ohne Seltenheit im Aufruf (Werkbank, Rezept ohne Vorgabe) wählt das Spiel sie selbst; das Log nennt beide.
    const uintptr_t Given = Pointer(Output + ItemRarity);
    Core::Log::Info("Inventar lokal: Aufwertung {} lokal, {} Eingaben, Ausgabe {} {} (Spiel gab {})", Session.Upgrades.size(), Inputs.size(),
                    Session.Upgrades.back().Data, Session.Upgrades.back().Rarity.empty() ? "ohne Seltenheit" : Session.Upgrades.back().Rarity,
                    Given ? Memory::NameOf(Given) : std::string("keine"));
    // opt-airdrop-edit-ungueltig, Nutzerentscheidung 13.11.2026: Liegt eine Eingabe nach UpgradeItems noch im Inventar (im Live-Test
    // am Abend des 13.11. rund 2,5 Minuten als Klon sichtbar), geht sie sofort lokal hinaus, nicht erst beim Bestätigen.
    if (const size_t Removed = RemoveConsumedInputs())
        Core::Log::Warn("Inventar lokal: {} Eingabe(n) lagen nach der Aufwertung noch im Inventar, sofort entfernt", Removed);
}

bool ClientConsumedInput(uintptr_t Item)
{
    return Session.State == Phase::Editing && IsConsumedInput(Item);
}

namespace
{
// Client: Eingaben aufgezeichneter Aufwertungen, die wieder im Inventar liegen, lokal entfernen. Liefert ihre Anzahl.
size_t RemoveConsumedInputs()
{
    const std::vector<uintptr_t> Now = ItemsOf(Session.Inventory);
    const std::vector<SlotInfo> Slots = SlotsOf(Session.Inventory);
    std::vector<uintptr_t> Items;
    std::vector<ItemState> Current, Target;
    for (const auto& Recorded : Session.Upgrades)
        for (const uintptr_t Input : Recorded.Inputs)
            if (Alive(Input) && Contains(Now, Input) && !Contains(Items, Input))
            {
                Items.push_back(Input);
                Current.push_back(ReadItem(Input, Slots, ChoiceSource));
                ItemState Gone;
                Gone.Source = ChoiceSource;
                Gone.Present = false;
                Target.push_back(Gone);
            }
    if (Items.empty())
        return 0;
    // Wie beim Zurückrollen: verschachtelte RPCs nur lokal, ohne Vormerken oder Aufzeichnen.
    Session.State = Phase::Reverting;
    const bool Ok = Apply(Session.Inventory, Items, Current, Target, {}, {}, true);
    Session.State = Phase::Editing;
    if (!Ok)
        Core::Log::Warn("Inventar lokal: erneut aufgenommene Eingabe nicht vollständig entfernt");
    return Items.size();
}
}

void RecordPurchase(uintptr_t Item, uintptr_t Data, uintptr_t Rarity, int32_t Cost)
{
    if (Session.State != Phase::Editing || !Item || IsPurchase(Item))
        return;
    Session.Purchases.push_back({Item, Data ? Memory::NameOf(Data) : std::string{}, Rarity ? Memory::NameOf(Rarity) : std::string{}, Cost});
    Core::Log::Info("Inventar lokal: Kauf {} lokal, {} {} für {}", Session.Purchases.size(), Session.Purchases.back().Data, Session.Purchases.back().Rarity,
                    Cost);
}

bool ClientBaseItem(uintptr_t Item)
{
    return Session.State == Phase::Editing && Contains(Session.Items, Item);
}

void RecordCopy(uintptr_t Item, uintptr_t Original, int32_t Cost)
{
    if (Session.State != Phase::Editing || !Item || IsCopy(Item) || !Contains(Session.Items, Original))
        return;
    Session.Copies.push_back({Item, Original, Cost});
    Core::Log::Info("Inventar lokal: Kopie {} lokal, {} für {}", Session.Copies.size(), ItemLabel(Item), Cost);
}

namespace
{
bool FinishReverted = false;
}

bool ClientFinishReverted()
{
    return FinishReverted;
}

std::optional<Edit> FinishClient(uint64_t SessionId, uint64_t Revision, std::optional<uint8_t> Choice, uintptr_t ChoiceItem)
{
    FinishReverted = false;
    if (Session.State != Phase::Editing)
        return std::nullopt;
    // opt-airdrop-edit-ungueltig: Die Belohnungsanzeige behält eine Instanz, die eine Aufwertung schon verbraucht hat. Nimmt der
    // Spieler sie dort erneut auf, liegt sie wieder im Inventar und wäre zugleich Eingabe der Aufwertung: Der Edit galt als
    // ungültig, die ganze Bearbeitung wurde zurückgenommen. Die Aufwertung gilt; die erneut aufgenommene Eingabe geht lokal
    // wieder hinaus, wie es UpgradeItems schon getan hatte.
    if (const size_t Removed = RemoveConsumedInputs())
        Core::Log::Warn("Inventar lokal: {} schon aufgewertete Eingabe(n) erneut aufgenommen, wieder entfernt; die Aufwertung bleibt", Removed);
    const std::vector<uintptr_t> Now = ItemsOf(Session.Inventory);
    const std::vector<SlotInfo> Slots = SlotsOf(Session.Inventory);
    std::vector<ItemState> Final;
    for (size_t i = 0; i < Session.Items.size(); ++i)
    {
        if (Contains(Now, Session.Items[i]))
        {
            Final.push_back(ReadItem(Session.Items[i], Slots, static_cast<uint16_t>(i)));
            Final.back().AddEffect = Final.back().InBackpack && Contains(Session.Effects, Session.Items[i]);
            Final.back().BaseRarity = Session.States[i].BaseRarity;
            Final.back().BaseBroken = Session.States[i].BaseBroken;
            continue;
        }
        ItemState Gone = Session.States[i];
        Gone.Present = false;
        Gone.InBackpack = Gone.Trash = false;
        Gone.Tiles.clear();
        const auto It = Session.RemoveContext.find(Session.Items[i]);
        Gone.RemoveContext = It != Session.RemoveContext.end() ? It->second : 0;
        // inventar-client-abweichung: Gone trägt den Ausgangszustand. Eine erst lokal reparierte, dann aufgewertete Eingabe
        // gilt als repariert, damit der Host die Reparatur vor der Aufwertung bucht und ausführt.
        if (Contains(Session.Repaired, Session.Items[i]))
            Gone.Broken = false;
        Final.push_back(std::move(Gone));
    }
    if (Choice && ChoiceItem)
    {
        // airdrop-belohnung-aufwertung: Eine als Eingabe verbrauchte Belohnung ist weg; ihre Instanz kann schon gelöscht sein und wird
        // dann nicht mehr gelesen. Der Host prüft sie über die Daten der Wahl, nicht über DataHash.
        if (IsConsumedInput(ChoiceItem) && !Alive(ChoiceItem))
        {
            ItemState Gone;
            Gone.Source = ChoiceSource;
            Gone.Present = false;
            for (const auto& Recorded : Session.Upgrades)
                for (size_t i = 0; i < Recorded.Inputs.size() && i < Recorded.InputHashes.size(); ++i)
                    if (Recorded.Inputs[i] == ChoiceItem)
                        Gone.DataHash = Recorded.InputHashes[i];
            Final.push_back(Gone);
        }
        else
            Final.push_back(FinalState(ChoiceItem, Now, Slots, ChoiceSource));
        if (IsConsumedInput(ChoiceItem))
            Core::Log::Info("Inventar lokal: Belohnung {} ist Eingabe einer Aufwertung, vorhanden {}", *Choice, Final.back().Present);
    }
    // opt-station-zug: Ein Item, das seit Beginn der Bearbeitung dazugekommen ist und weder Belohnung, Ausgabe einer Aufwertung, Kauf
    // noch Kopie ist, steht nicht im Edit. Lokal entstanden fehlt es beim Host; vom Host repliziert (etwa ein Itemsack) ist es dort
    // schon vorhanden. Die Zeile unterscheidet das nicht.
    for (const uintptr_t Item : Now)
        if (!Contains(Session.Items, Item) && !Contains(Session.Choices, Item) && !IsUpgradeOutput(Item) && !IsPurchase(Item) && !IsCopy(Item))
            Core::Log::Warn("Inventar lokal: {} kam während der Bearbeitung dazu und steht nicht im Edit", ItemLabel(Item));
    std::vector<Tile> FinalSlots;
    for (const SlotInfo& Slot : Slots)
        FinalSlots.push_back(Slot.At);
    Edit Result = Diff(Session.States, Final, Session.Slots, FinalSlots);
    if (Choice && ChoiceItem)
    {
        Result.Session = SessionId;
        Result.Revision = Revision;
        Result.Choice = Choice;
    }
    // Aufwertungen: Eingaben als Sources (Ausgangs-Item, Wahl oder frühere Ausgabe), Ausgabe mit Endstand.
    std::unordered_map<uintptr_t, uint16_t> SourceOf;
    for (size_t i = 0; i < Session.Items.size(); ++i)
        SourceOf.emplace(Session.Items[i], static_cast<uint16_t>(i));
    if (Choice && ChoiceItem)
        SourceOf.emplace(ChoiceItem, ChoiceSource);
    // Käufe: das gekaufte Item mit eigener Quelle und Endstand, als Eingabe einer Aufwertung nicht mehr vorhanden.
    for (size_t K = 0; K < Session.Purchases.size() && K < MaxPurchases; ++K)
    {
        const auto& Bought = Session.Purchases[K];
        Purchase Next;
        Next.Data = Bought.Data;
        Next.Rarity = Bought.Rarity;
        Next.Cost = Bought.Cost;
        Next.Output = FinalState(Bought.Item, Now, Slots, PurchaseSource(K));
        Next.Output.DataHash = NameHash(Next.Data);
        SourceOf.emplace(Bought.Item, PurchaseSource(K));
        Result.Purchases.push_back(std::move(Next));
    }
    // opt-kopierladen: die Kopie mit eigener Quelle, Original als Quelle im Ausgangsbild, Prüfsumme der Daten des Originals.
    for (size_t K = 0; K < Session.Copies.size() && K < MaxCopies; ++K)
    {
        const auto& Made = Session.Copies[K];
        Copy Next;
        Next.Original = SourceOf.at(Made.Original);
        Next.Cost = Made.Cost;
        Next.Output = FinalState(Made.Item, Now, Slots, CopySource(K));
        Next.Output.DataHash = Session.States[Next.Original].DataHash;
        SourceOf.emplace(Made.Item, CopySource(K));
        Result.Copies.push_back(std::move(Next));
    }
    for (size_t K = 0; K < Session.Upgrades.size(); ++K)
    {
        const auto& Recorded = Session.Upgrades[K];
        Upgrade Next;
        for (const uintptr_t Input : Recorded.Inputs)
        {
            const auto It = SourceOf.find(Input);
            if (It == SourceOf.end())
            {
                Core::Log::Warn("Inventar lokal: Eingabe {} der Aufwertung {} unbekannt, Bearbeitung zurückgenommen", ItemLabel(Input), K + 1);
                RevertClient("Aufwertung nicht zuordenbar");
                FinishReverted = true;
                return std::nullopt;
            }
            Next.Inputs.push_back(It->second);
        }
        Next.Data = Recorded.Data;
        Next.Rarity = Recorded.Rarity;
        Next.Output = FinalState(Recorded.Output, Now, Slots, UpgradeSource(K));
        Next.Output.DataHash = NameHash(Next.Data);
        SourceOf[Recorded.Output] = UpgradeSource(K);
        Result.Upgrades.push_back(std::move(Next));
    }
    if (const char* Why = Malformed(Result))
    {
        Core::Log::Warn("Inventar lokal: Edit mit {} Items, {} Aufwertungen, {} Käufen und {} Kopien ungültig ({}), Bearbeitung zurückgenommen",
                        Result.Items.size(), Result.Upgrades.size(), Result.Purchases.size(), Result.Copies.size(), Why);
        RevertClient("Edit ungültig");
        FinishReverted = true;
        return std::nullopt;
    }
    if (Result.Items.empty() && Result.NewSlots.empty() && Result.Purchases.empty() && Result.Copies.empty())
    {
        Core::Log::Info("Inventar lokal: Bearbeitung ohne Änderung beendet");
        Session.State = Phase::Idle;
        return std::nullopt;
    }
    if (!Session.NextId)
        Session.NextId = (uint64_t(GetTickCount64()) << 16) | 1;
    Result.Id = ++Session.NextId;
    Session.State = Phase::Committed;
    Core::Log::Info("Inventar lokal: Edit {} mit {} Items, {} neuen Feldern, {} Aufwertungen, {} Käufen, {} Kopien{}", Result.Id, Result.Items.size(),
                    Result.NewSlots.size(), Result.Upgrades.size(), Result.Purchases.size(), Result.Copies.size(),
                    Result.Choice ? ", Belohnung " + std::to_string(*Result.Choice) : std::string{});
    // lager-rezepte-client: je Quelle auch Daten, Seltenheit und Zustand beim Beginn, damit sich die Zeile mit der Auflösung im Log des
    // Hosts vergleichen lässt (Live-Test 01.12.2026: Der Host löste Quellen auf andere Instanzen gleicher Daten auf).
    for (const ItemState& Item : Result.Items)
        Core::Log::Info("Inventar lokal:   Quelle {} ({}) vorhanden {} Rucksack {} Drehung {} Pivot ({}, {}) {} Felder{}{}", Item.Source,
                        Item.Source < Session.Labels.size() ? Session.Labels[Item.Source] : std::string("Belohnung"), Item.Present, Item.InBackpack,
                        Item.Turns, Item.Pivot.first, Item.Pivot.second, Item.Tiles.size(), Item.Broken ? ", kaputt" : "",
                        IsSold(Item) ? ", verkauft" : "");
    for (size_t K = 0; K < Result.Upgrades.size(); ++K)
    {
        std::string Inputs;
        for (const uint16_t Source : Result.Upgrades[K].Inputs)
            Inputs += std::format(" {}", Source);
        Core::Log::Info("Inventar lokal:   Aufwertung {} aus Quellen{} zu {} {}", K + 1, Inputs, Result.Upgrades[K].Data,
                        Result.Upgrades[K].Rarity.empty() ? "ohne Seltenheit" : Result.Upgrades[K].Rarity);
    }
    return Result;
}

void RevertClient(const char* Why)
{
    if (Session.State == Phase::Idle)
        return;
    if (ClientOutlivedWorld())
    {
        Core::Log::Info("Inventar lokal: Bearbeitung einer alten Welt beendet ({})", Why);
        Session.State = Phase::Idle;
        ForgetClient();
        return;
    }
    // inventar-client-abweichung: Während Apply weiter abfangen. Die nativen Inventarfunktionen rufen verschachtelt Server-RPCs
    // anderer Klassen (CharacterEffectManager), die lokale Aufwertungs-Ausgaben nennen; beim Host gab das einen Nullzeiger-Absturz.
    Session.State = Phase::Reverting;
    EndHands(true);
    // lager-edit-ablehnung: Im Live-Test am 10.11.2026 blieb das Zurückrollen eines großen Lager-Edits unvollständig. Der Plan
    // rechnet nur aus Ist und Soll; gelingt ein Schritt im ersten Durchgang nicht (etwa ein Feld noch belegt), liest ein zweiter
    // Durchgang den Stand neu und holt den Rest nach. Die Ursache vom 10.11. ist damit nicht belegt, das Log nennt jetzt Ist und Soll.
    bool Ok = false;
    for (int Pass = 0; Pass < 2 && !Ok; ++Pass)
    {
        const std::vector<uintptr_t> Now = ItemsOf(Session.Inventory);
        const std::vector<SlotInfo> Slots = SlotsOf(Session.Inventory);
        std::vector<uintptr_t> Items;
        std::vector<ItemState> Current, Target;
        for (size_t i = 0; i < Session.Items.size(); ++i)
        {
            if (!Alive(Session.Items[i]))
                continue;
            ItemState State = ReadItem(Session.Items[i], Slots, static_cast<uint16_t>(i));
            State.Present = Contains(Now, Session.Items[i]);
            if (!State.Present)
                State.InBackpack = false;
            Items.push_back(Session.Items[i]);
            Current.push_back(std::move(State));
            Target.push_back(Session.States[i]);
        }
        // Lokale Belohnungen und Ausgaben lokaler Aufwertungen wieder hinaus.
        std::vector<uintptr_t> Local = Session.Choices;
        for (const auto& Next : Session.Upgrades)
            Local.push_back(Next.Output);
        for (const auto& Next : Session.Purchases)
            Local.push_back(Next.Item);
        for (const auto& Next : Session.Copies)
            Local.push_back(Next.Item);
        for (const uintptr_t Choice : Local)
            if (Alive(Choice) && Contains(Now, Choice) && std::count(Items.begin(), Items.end(), Choice) == 0)
            {
                Items.push_back(Choice);
                Current.push_back(ReadItem(Choice, Slots, ChoiceSource));
                ItemState Gone;
                Gone.Source = ChoiceSource;
                Gone.Present = false;
                Target.push_back(Gone);
            }
        std::vector<uintptr_t> Destroy;
        for (const SlotInfo& Slot : Slots)
            if (std::find(Session.Slots.begin(), Session.Slots.end(), Slot.At) == Session.Slots.end())
                Destroy.push_back(Slot.Slot);
        if (Pass == 1)
            Core::Log::Warn("Inventar lokal: Ausgangsstand nach dem ersten Durchgang unvollständig, zweiter Durchgang");
        Ok = Apply(Session.Inventory, Items, Current, Target, {}, Destroy, true);
    }
    RestoreLoose(Why);
    RestoreOrder(Why);
    Session.State = Phase::Idle;
    Core::Log::Info("Inventar lokal: Ausgangsstand wiederhergestellt ({}), vollständig={}", Why, Ok);
}

bool ClientSettling()
{
    if (Settling.Items.empty())
        return false;
    const std::vector<uintptr_t> Now = GetTickCount64() < Settling.Until ? ItemsOf(Settling.Inventory) : std::vector<uintptr_t>{};
    if (std::none_of(Settling.Items.begin(), Settling.Items.end(), [&](uintptr_t Item) { return Contains(Now, Item); }))
    {
        Settling = {};
        return false;
    }
    return true;
}

void ForgetClient()
{
    if (Session.State == Phase::Committed)
    {
        Core::Log::Info("Inventar lokal: Host hat übernommen");
        Settling = {Session.Inventory, Session.Choices, GetTickCount64() + 3000};
        for (const auto& Next : Session.Upgrades)
            Settling.Items.push_back(Next.Output);
        for (const auto& Next : Session.Purchases)
            Settling.Items.push_back(Next.Item);
        for (const auto& Next : Session.Copies)
            Settling.Items.push_back(Next.Item);
    }
    Session.State = Phase::Idle;
    Session.Items.clear();
    Session.Choices.clear();
    Session.Upgrades.clear();
    Session.Purchases.clear();
    Session.Copies.clear();
    EndHands(false);
}

bool MayChangeInventory(uintptr_t Fn)
{
    if (!Fn)
        return false;
    const Kind Type = Classify(Fn).Type;
    return Type == Kind::InventoryRpc || Type == Kind::RemoveFromInventory || Type == Kind::AddEffect || Type == Kind::ItemRpc;
}

bool ChangesInventory(uintptr_t Object, uintptr_t Fn, uintptr_t Inventory)
{
    if (!Object || !Fn || !Inventory)
        return false;
    switch (Classify(Fn).Type)
    {
    case Kind::InventoryRpc:
    case Kind::RemoveFromInventory:
    case Kind::AddEffect:
        return Object == Inventory;
    case Kind::ItemRpc:
        return Contains(ItemsOf(Inventory), Object);
    default:
        return false;
    }
}

bool RouteClientRpc(uintptr_t Object, uintptr_t Fn, void* Params)
{
    if (Session.State == Phase::Idle || !Fn || CurrentRole() != NetRole::Client)
        return false;
    const Known& Info = Classify(Fn);
    if (Info.Name.empty() || Info.Type == Kind::Movement)
        return false;
    // Jede verworfene Funktion einmal je Bearbeitung nennen, damit Ziehen und Drehen die Zeilen nicht verbrauchen.
    const auto Drop = [&]
    {
        if (std::find(Session.Dropped.begin(), Session.Dropped.end(), Info.Name) == Session.Dropped.end())
        {
            Session.Dropped.push_back(Info.Name);
            Core::Log::Info("Inventar lokal: {} während der Bearbeitung verworfen", Info.Name);
        }
        return true;
    };
    if (Info.Type == Kind::Foreign)
        return Drop();
    const uintptr_t Item = Info.Type == Kind::ItemRpc ? Object : Params ? Memory::Read<uintptr_t>(reinterpret_cast<uintptr_t>(Params)).value_or(0) : 0;
    const bool Ours = Info.Type == Kind::ItemRpc ? BelongsToSession(Object) : Object == Session.Inventory;
    if (!Ours || Info.Type == Kind::Other)
        return Drop();
    if (Session.State == Phase::Reverting)
    {
        // Verschachtelte RPCs des eigenen Inventars aus Apply nur lokal, ohne Vormerken oder Aufzeichnen.
        Patches::ProcessEventLocal(Object, Fn, Params);
        return true;
    }
    if (Session.State == Phase::Committed)
    {
        LogOp(Info.Name + " nach dem Bestätigen verworfen");
        return true;
    }
    // opt-airdrop-edit-ungueltig, Nutzerentscheidung 13.11.2026: Eine schon aufgewertete Eingabe darf nicht wieder sichtbar im Inventar
    // liegen (Klon). Die Belohnungsanzeige behält ihre Instanz; nimmt der Spieler sie erneut auf, läuft der Aufruf nicht mehr lokal.
    // Liegt die Eingabe doch noch im Inventar, laufen ihre Aufrufe weiter, sonst käme sie nicht mehr hinaus (FinishClient räumt auf).
    if (const uintptr_t Subject = Info.Type == Kind::ItemRpc ? Object : Item;
        IsConsumedInput(Subject) && !Contains(ItemsOf(Session.Inventory), Subject))
    {
        LogOp(Info.Name + " für schon aufgewertete Eingabe verworfen, " + ItemLabel(Subject));
        return true;
    }
    if (Info.Type == Kind::Repair && !Contains(ItemsOf(Session.Inventory), Item))
        return Drop();
    if (Info.Type == Kind::Repair && !Contains(Session.Repaired, Item))
        Session.Repaired.push_back(Item);
    if (Info.Type == Kind::AddEffect)
    {
        if (Item && !Contains(Session.Effects, Item))
            Session.Effects.push_back(Item);
        LogOp(Info.Name + " vorgemerkt, " + ItemLabel(Item));
        return true;
    }
    if (Info.Type == Kind::RemoveFromInventory && Params)
    {
        // Ausgangs-Items nicht zerstören: Bei Ablehnung kommen sie zurück, beim Übernehmen zerstört sie der Host.
        const uintptr_t At = reinterpret_cast<uintptr_t>(Params);
        Session.RemoveContext[Item] = Memory::Read<uint8_t>(At + 8).value_or(0);
        const bool Keep = false;
        Memory::WriteBytes(At + 9, &Keep, sizeof(Keep));
    }
    const bool Slots = Info.Name.ends_with("CreateSlotsFromBagItem");
    LogOp(Info.Name + " lokal, " +
              (Slots ? std::to_string(Params ? Memory::Read<int32_t>(reinterpret_cast<uintptr_t>(Params) + 8).value_or(0) : 0) + " Felder"
                     : ItemLabel(Info.Type == Kind::ItemRpc ? Object : Item)),
          Info.Type == Kind::Repair);
    const std::vector<uintptr_t> OldSlots = Slots ? SlotPointers(Object) : std::vector<uintptr_t>{};
    Patches::ProcessEventLocal(Object, Fn, Params);
    if (Slots)
        NotifySlots(Object, OldSlots);
    if (Info.Type == Kind::InventoryRpc)
        PreviewHands();
    return true;
}
}
