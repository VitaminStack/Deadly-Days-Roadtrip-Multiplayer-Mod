#include "Game/HandEffects.h"

#include <windows.h>

#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "Core/Log.h"
#include "Game/HandEffectPolicy.h"
#include "Game/InventoryEditRuntime.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchRuntime.h"
#include "Game/Reflection.h"

// opt-haende-vorschau-items. Hantel, Hand des Blutes und Plasmahand senken beim Host die Hände einer Waffe: sein CharacterEffectManager
// führt die Itemwirkungen aus und legt dabei einen Abzug je Rucksackfeld (HandReductionTileSubsystem) und einen Buff an den anderen
// Items an. Beides repliziert nicht, und der Client führt Itemwirkungen nicht aus. Ohne Spiegel rechnete GetHandsRequiredForItem beim
// Client ungesenkt: im Panel (Hände-Anzeige am Item, Prüfung beim Ablegen), in der Hände-Vorschau der Bearbeitung und danach im Run.
// Der Spiegel setzt nur diese beiden Nebenwirkungen, aus dem Rucksack-Stand aller Spieler, mit den Funktionen des Spiels. Keine
// GameplayEffects, keine Nachricht: Die belegten Hände bucht weiter der Host, sein Wert kommt über die Replikation.
namespace Game::HandEffect
{
namespace
{
constexpr std::string_view Package = "/Script/DDSurvivors";
constexpr uintptr_t ClassDefaultObject = Offsets::UClass::ClassDefaultObject;
constexpr uintptr_t WrapperSize = Offsets::FItemEffectWrapper::Size;
constexpr int32_t MaxPlayers = 8, MaxWrappers = 32, MaxTiles = 64;
constexpr uint32_t GarbageOrUnreachable = 0x30;

struct Array
{
    uintptr_t Data;
    int32_t Count, Max;
};

// Was ein Item für die Hände der anderen tut, je Item-Daten einmal bestimmt.
struct DataEffect
{
    int32_t Reduction = 0;     // Abzug je Selektorfeld (ItemEffectReduceRequiredHands)
    float IgnoreHands = 0;     // Buff "Hände ignorieren" (BP_Effect_BuffOtherItems_IgnoreHandRequirements_C)
};

struct
{
    uintptr_t World = 0, Subsystem = 0;
    size_t Signature = 0;
    bool Warned = false;
    std::map<TileKey, int32_t> Target; // zuletzt gesetztes Ziel, für den Abbau
    std::map<uintptr_t, float> Buffs;  // zuletzt gesetzte Buffs je Item
    uintptr_t Requestor = 0;           // Auslöser der Buffs: Klassen-Defaultobjekt der Plasmahand-Wirkung
    uint64_t BuffTag = 0;              // FGameplayTag (FName) BuffType derselben Klasse
    std::map<uintptr_t, DataEffect> Known;
} State;

uintptr_t Pointer(uintptr_t Address)
{
    return Memory::ReadPointer(Address).value_or(0);
}

bool Alive(uintptr_t Object)
{
    return Object && !(Memory::Read<uint32_t>(Object + Offsets::UObject::Flags).value_or(GarbageOrUnreachable) & GarbageOrUnreachable);
}

uintptr_t Library()
{
    static uintptr_t Object = 0;
    if (!Object)
        Object = Objects::FindNamed("Default__InventoryEffectHelperLibrary");
    return Object;
}

uintptr_t Subsystem(uintptr_t World)
{
    for (int32_t i = 0, Count = Objects::Count(); i < Count; ++i)
        if (const uintptr_t Object = Objects::At(i);
            Object && Pointer(Object + Offsets::UObject::Outer) == World && Objects::IsA(Object, "HandReductionTileSubsystem") && Alive(Object))
            return Object;
    return 0;
}

// Wert einer FloatData. Nur die einfache Klasse (fester Wert, gemessen: "1Absolute"); Werte mit Seltenheit, Stufe oder Spielwelt
// kennt sicher nur der Host, dann keine Wirkung im Spiegel.
std::optional<float> PlainValue(uintptr_t Data)
{
    static const uintptr_t GetValue = Reflection::Function(Package, "FloatData", "GetValue");
    if (!Data || !GetValue || Memory::NameOf(Pointer(Data + Offsets::UObject::Class)) != "FloatData")
        return std::nullopt;
    float Value = 0;
    Objects::ProcessEvent(Data, GetValue, &Value);
    return Value;
}

// BuffType der Plasmahand-Wirkung, Felder der Blueprint-Klasse über die Reflexion am Klassenzeiger.
bool ReadBuffType(uintptr_t Class, uintptr_t Default)
{
    const auto Tag = Reflection::FindField(Class, {"", "", "BuffType", "StructProperty", 8}, Reflection::DefaultNames);
    const auto Invert = Reflection::FindField(Class, {"", "", "InvertValue", "BoolProperty", 1}, Reflection::DefaultNames);
    const auto Scale = Reflection::FindField(Class, {"", "", "ScaleWithDistance", "BoolProperty", 1}, Reflection::DefaultNames);
    if (!Tag || !Invert || !Scale || Memory::Read<uint8_t>(Default + Invert->Offset).value_or(1) ||
        Memory::Read<uint8_t>(Default + Scale->Offset).value_or(1))
    {
        if (!State.Warned)
            Core::Log::Warn("Hände-Wirkungen: Plasmahand-Wirkung mit unbekannten Feldern oder Skalierung, kein Buff im Spiegel");
        State.Warned = true;
        return false;
    }
    State.Requestor = Default;
    State.BuffTag = Memory::Read<uint64_t>(Default + Tag->Offset).value_or(0);
    return State.BuffTag != 0;
}

DataEffect EffectOf(uintptr_t Data)
{
    if (const auto It = State.Known.find(Data); It != State.Known.end())
        return It->second;
    static const auto Wrappers = Reflection::Property({Package, "InventoryItemData", "ItemEffectWrappers", "ArrayProperty", 16});
    static const auto Template = Reflection::Property({Package, "ItemEffectWrapperBase", "StandardEffectTemplate", "ClassProperty", 8});
    static const auto Generic = Reflection::Property({Package, "ItemEffectWrapperBase", "GenericData", "ObjectProperty", 8});
    DataEffect Effect;
    if (!Wrappers || !Template || !Generic)
        return Effect;
    const Array List = Memory::Read<Array>(Data + Wrappers->Offset).value_or(Array{});
    for (int32_t i = 0; List.Data && i < List.Count && List.Count <= MaxWrappers; ++i)
    {
        const uintptr_t Wrapper = List.Data + i * WrapperSize;
        const uintptr_t Class = Pointer(Wrapper + Template->Offset);
        const uintptr_t Default = Class ? Pointer(Class + ClassDefaultObject) : 0;
        if (!Default)
            continue;
        const std::optional<float> Value = PlainValue(Pointer(Wrapper + Generic->Offset));
        if (Objects::IsA(Default, "ItemEffectReduceRequiredHands") && Value && *Value > 0 && *Value <= 16)
            Effect.Reduction += static_cast<int32_t>(*Value + 0.5f);
        else if (Objects::IsA(Default, "BP_Effect_BuffOtherItems_IgnoreHandRequirements_C") && Value && *Value > 0 &&
                 (State.Requestor == Default || ReadBuffType(Class, Default)))
            Effect.IgnoreHands += *Value;
    }
    if (Effect.Reduction || Effect.IgnoreHands)
        Core::Log::Info("Hände-Wirkungen: {} senkt Hände (Abzug je Feld {}, Buff {})", Memory::NameOf(Data), Effect.Reduction, Effect.IgnoreHands);
    if (State.Known.size() < 512)
        State.Known.emplace(Data, Effect);
    return Effect;
}

// Rucksäcke aller Spieler (PlayerArray, InventoryEffectHelperLibrary.GetInventoryComponent).
std::vector<uintptr_t> Inventories(uintptr_t World)
{
    static const uintptr_t GetInventory = Reflection::Function(Package, "InventoryEffectHelperLibrary", "GetInventoryComponent");
    std::vector<uintptr_t> Result;
    const uintptr_t GameState = Pointer(World + Offsets::UWorld::GameState);
    const Array States = GameState ? Memory::Read<Array>(GameState + Offsets::AGameStateBase::PlayerArray).value_or(Array{}) : Array{};
    for (int32_t i = 0; GetInventory && Library() && States.Data && i < States.Count && i < MaxPlayers; ++i)
    {
        struct
        {
            uintptr_t PlayerState, ReturnValue;
        } Params{Pointer(States.Data + 8 * i), 0};
        if (!Alive(Params.PlayerState))
            continue;
        Objects::ProcessEvent(Library(), GetInventory, &Params);
        if (Alive(Params.ReturnValue))
            Result.push_back(Params.ReturnValue);
    }
    return Result;
}

std::optional<Reflection::Field> ItemField(std::string_view Name, std::string_view Type, int32_t Size)
{
    return Reflection::Property({Package, "InventoryItemInstance", Name, Type, Size});
}

// Selektorfelder eines Items (InventoryEffectHelperLibrary.GetSelectorTilePositions). Die Engine weist das Ergebnis dem Rückgabe-
// Array zu; es bleibt darum über alle Aufrufe dasselbe, und höchstens eine Allokation lebt weiter.
std::vector<std::pair<int32_t, int32_t>> SelectorTiles(uintptr_t Item, uintptr_t Inventory)
{
    static const uintptr_t Selector = Reflection::Function(Package, "InventoryEffectHelperLibrary", "GetSelectorTilePositions");
    static struct
    {
        uintptr_t Item, Inventory;
        Array ReturnValue;
    } Params{};
    static_assert(sizeof(Params) == 0x20);
    std::vector<std::pair<int32_t, int32_t>> Tiles;
    if (!Selector || !Library())
        return Tiles;
    Params.Item = Item;
    Params.Inventory = Inventory;
    Objects::ProcessEvent(Library(), Selector, &Params);
    for (int32_t t = 0; Params.ReturnValue.Data && t < Params.ReturnValue.Count && t < MaxTiles; ++t)
        Tiles.emplace_back(Memory::Read<int32_t>(Params.ReturnValue.Data + 8 * t).value_or(0),
                           Memory::Read<int32_t>(Params.ReturnValue.Data + 8 * t + 4).value_or(0));
    return Tiles;
}

int32_t ReductionAt(const TileKey& At)
{
    static const uintptr_t Get = Reflection::Function(Package, "HandReductionTileSubsystem", "GetReductionForTile");
    struct
    {
        uintptr_t Inventory;
        int32_t X, Y, ReturnValue;
        uint8_t Pad[4];
    } Params{At.Inventory, At.X, At.Y, 0, {}};
    static_assert(sizeof(Params) == 0x18);
    if (!Get || !Alive(At.Inventory))
        return 0;
    Objects::ProcessEvent(State.Subsystem, Get, &Params);
    return Params.ReturnValue;
}

void ChangeReduction(const ReductionStep& Step)
{
    static const uintptr_t Add = Reflection::Function(Package, "HandReductionTileSubsystem", "AddReductionToTile");
    static const uintptr_t Remove = Reflection::Function(Package, "HandReductionTileSubsystem", "RemoveReductionFromTile");
    struct
    {
        uintptr_t Inventory;
        int32_t X, Y, Amount;
        uint8_t Pad[4];
    } Params{Step.At.Inventory, Step.At.X, Step.At.Y, Step.Amount > 0 ? Step.Amount : -Step.Amount, {}};
    static_assert(sizeof(Params) == 0x18);
    if (const uintptr_t Fn = Step.Amount > 0 ? Add : Remove; Fn && Alive(Step.At.Inventory))
        Objects::ProcessEvent(State.Subsystem, Fn, &Params);
}

void ChangeBuff(const BuffStep& Step)
{
    static const uintptr_t Add = Reflection::Function(Package, "InventoryItemInstance", "AddBuff");
    static const uintptr_t Remove = Reflection::Function(Package, "InventoryItemInstance", "RemoveBuff");
    if (!Add || !Remove || !State.Requestor || !State.BuffTag || !Alive(Step.Item))
        return;
    // Ein Auslöser je Item: erst den alten Wert abnehmen, dann den neuen setzen.
    struct
    {
        uintptr_t Requestor;
        uint64_t Tag;
    } Out{State.Requestor, State.BuffTag};
    Objects::ProcessEvent(Step.Item, Remove, &Out);
    if (Step.Value <= 0)
        return;
    struct
    {
        uintptr_t Requestor;
        uint64_t Tag;
        float Value;
        uint8_t Pad[4];
    } In{State.Requestor, State.BuffTag, Step.Value, {}};
    static_assert(sizeof(In) == 0x18);
    Objects::ProcessEvent(Step.Item, Add, &In);
}

// Diagnose: Mit DDCOOP_HAND_EFFECTS_NATIVE=1 bleibt der Client ohne Spiegel (Verhalten vorher), zum Vergleich.
bool NativeOnly()
{
    static const bool Off = []
    {
        char Value[4]{};
        return GetEnvironmentVariableA("DDCOOP_HAND_EFFECTS_NATIVE", Value, sizeof(Value)) == 1 && Value[0] == '1';
    }();
    return Off;
}

void Clear()
{
    State.World = State.Subsystem = 0;
    State.Signature = 0;
    State.Target.clear();
    State.Buffs.clear();
}
}

void Reconcile(bool Force)
{
    if (Patches::CurrentRole() != NetRole::Client || NativeOnly())
    {
        if (State.World)
            Clear();
        return;
    }
    const uintptr_t World = Patches::CurrentWorld();
    if (!World)
        return;
    if (World != State.World || !Alive(State.Subsystem))
    {
        // Neue Welt: neues Subsystem ohne Abzug; die Buffs hängen an den Items und werden unten gegen den alten Stand abgeglichen.
        State.World = World;
        State.Subsystem = Subsystem(World);
        State.Target.clear();
        State.Signature = 0;
        if (!State.Subsystem)
            return;
    }
    static const auto Data = ItemField("ItemData", "ObjectProperty", 8);
    static const auto InBackpack = ItemField("IsInBackpack", "BoolProperty", 1);
    static const auto Pivot = ItemField("ZeroPivotTile", "StructProperty", 8);
    static const auto Turns = ItemField("Turns", "IntProperty", 4);
    if (!Data || !InBackpack || !Pivot || !Turns)
        return;
    // Rucksack-Stand aller Spieler: Item, Daten, Lage, Drehung. Ändert er sich nicht, bleibt alles, wie es ist.
    struct Entry
    {
        uintptr_t Inventory, Item, ItemData;
    };
    std::vector<Entry> Backpack;
    size_t Signature = 1469598103934665603ull;
    const auto Mix = [&](uint64_t Value) { Signature = (Signature ^ Value) * 1099511628211ull; };
    for (const uintptr_t Inventory : Inventories(World))
    {
        Mix(Inventory);
        // Auch die Felder: Selektorfelder gibt es nur, wo ein Rucksackfeld liegt, und Felder kommen nach Reise, Beitritt oder einer
        // Tasche im Rucksack auch nach den Items an oder gehen wieder.
        for (const InventoryEdit::SlotInfo& Slot : InventoryEdit::SlotsOf(Inventory))
            Mix((static_cast<uint64_t>(static_cast<uint32_t>(Slot.At.first)) << 32) | static_cast<uint32_t>(Slot.At.second));
        for (const uintptr_t Item : InventoryEdit::ItemsOf(Inventory))
        {
            if (!Alive(Item) || !Memory::Read<uint8_t>(Item + InBackpack->Offset).value_or(0))
                continue;
            const uintptr_t ItemData = Pointer(Item + Data->Offset);
            Backpack.push_back({Inventory, Item, ItemData});
            Mix(Item);
            Mix(ItemData);
            Mix(Memory::Read<uint64_t>(Item + Pivot->Offset).value_or(0));
            Mix(static_cast<uint32_t>(Memory::Read<int32_t>(Item + Turns->Offset).value_or(0)));
        }
    }
    if (!Force && Signature == State.Signature)
        return;
    State.Signature = Signature;

    std::vector<Reducer> Reducers;
    std::vector<uintptr_t> Items;
    std::vector<std::pair<uintptr_t, float>> Sources;
    for (const Entry& Next : Backpack)
    {
        Items.push_back(Next.Item);
        const DataEffect Effect = Next.ItemData ? EffectOf(Next.ItemData) : DataEffect{};
        if (Effect.Reduction > 0)
            Reducers.push_back({Next.Inventory, SelectorTiles(Next.Item, Next.Inventory), Effect.Reduction});
        if (Effect.IgnoreHands > 0)
            Sources.emplace_back(Next.Item, Effect.IgnoreHands);
    }
    const std::map<TileKey, int32_t> Target = TargetReductions(Reducers);
    std::map<TileKey, int32_t> Current;
    for (const auto& [At, Amount] : Target)
        Current[At] = ReductionAt(At);
    for (const auto& [At, Amount] : State.Target)
        if (!Current.contains(At))
            Current[At] = ReductionAt(At);
    const std::vector<ReductionStep> Steps = ReductionSteps(Target, Current);
    for (const ReductionStep& Step : Steps)
        ChangeReduction(Step);
    State.Target = Target;

    std::erase_if(State.Buffs, [](const auto& Owned) { return !Alive(Owned.first); });
    const std::map<uintptr_t, float> Buffs = TargetBuffs(Items, Sources);
    const std::vector<BuffStep> BuffChanges = BuffSteps(Buffs, State.Buffs);
    for (const BuffStep& Step : BuffChanges)
        ChangeBuff(Step);
    State.Buffs = Buffs;
    if (!Steps.empty() || !BuffChanges.empty())
        Core::Log::Info("Hände-Wirkungen: Abzug auf {} Feld(ern) ({} Änderungen), Buff auf {} Item(s) ({} Änderungen)", Target.size(), Steps.size(),
                        Buffs.size(), BuffChanges.size());
}
}

namespace Game::Patches
{
void TickHandEffects(NetRole Role, bool Second)
{
    if (Role == NetRole::Client && Second)
        HandEffect::Reconcile();
}
}
