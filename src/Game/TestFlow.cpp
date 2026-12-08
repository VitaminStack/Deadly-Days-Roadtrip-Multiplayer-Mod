#include "Game/TestFlow.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <string_view>
#include <utility>
#include <vector>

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
constexpr std::string_view GamePackage = "/Script/DDSurvivors";
// EObjectFlags: Klassen-Defaultobjekt, Archetyp (Vorlage im WidgetTree eines Pakets), im Abbau.
constexpr uint32_t DeadFlags = Offsets::UObject::ClassDefaultObjectFlag | 0x20 | 0x8000 | 0x10000;
constexpr int MaxWidgetDepth = 64;
constexpr int MaxButtons = 400;

constexpr Reflection::FieldSpec ButtonParentPanel{GamePackage, "DefaultFocusableButton", "ParentPanel", "ObjectProperty", 8};
constexpr Reflection::FieldSpec ButtonComponent{GamePackage, "DefaultFocusableButton", "ButtonComponent", "ObjectProperty", 8};
constexpr Reflection::FieldSpec ButtonOnClicked{"/Script/UMG", "Button", "OnClicked", "MulticastInlineDelegateProperty", 16};
constexpr Reflection::FieldSpec PoiPanelClass{GamePackage, "WorldspacePOI", "PanelClass", "ClassProperty", 8};

uintptr_t Pointer(uintptr_t Address)
{
    return Memory::ReadPointer(Address).value_or(0);
}

bool Alive(uintptr_t Object)
{
    const auto Flags = Object ? Memory::Read<uint32_t>(Object + Offsets::UObject::Flags) : std::nullopt;
    return Flags && !(*Flags & DeadFlags);
}

std::string ClassNameOf(uintptr_t Object)
{
    const uintptr_t Class = Pointer(Object + Offsets::UObject::Class);
    return Class ? Memory::NameOf(Class) : std::string();
}

// UFunction Name in der Klasse Outer, einmal gesucht, auch wenn sie fehlt. Alle gesuchten Klassen sind nativ und ab dem Start da.
// Ein Fehlschlag muss gemerkt werden: IsInViewport fehlt auf Build 26786272, und eine neue Suche über das ganze Objekt-Array je
// Knopf hielt jede Abfrage des Spielablaufs vier bis fünf Sekunden auf (start-run-routenkarte).
struct FunctionRef
{
    uintptr_t Address = 0;
    bool Searched = false;
};

uintptr_t Function(FunctionRef& Ref, std::string_view Name, std::string_view Outer)
{
    if (!Ref.Searched)
    {
        Ref.Address = Objects::FindObject(Name, Outer);
        Ref.Searched = true;
    }
    return Ref.Address;
}

bool CallBool(uintptr_t Object, uintptr_t Func)
{
    if (!Func)
        return false;
    struct
    {
        bool Value;
        uint8_t Pad[7];
    } Params{};
    Objects::ProcessEvent(Object, Func, &Params);
    return Params.Value;
}

uintptr_t CallPointer(uintptr_t Object, uintptr_t Func)
{
    if (!Func)
        return 0;
    struct
    {
        uintptr_t Value;
    } Params{};
    Objects::ProcessEvent(Object, Func, &Params);
    return Params.Value;
}

// Sichtbar auf dem Bildschirm: das Widget und alle Eltern sind sichtbar, ein WidgetSwitcher zeigt gerade diesen Zweig, und das
// oberste UserWidget hängt im Viewport, soweit die Engine das verrät. Vorlagen in Paketen haben kein Slate-Widget und fallen
// schon bei IsVisible heraus.
// Diagnose fuer ui buttons: warum Knoepfe nicht als sichtbar gelten.
struct ScreenStats
{
    int Hidden = 0, Switched = 0, Orphan = 0, OffViewport = 0, Deep = 0, Missing = 0;
    std::string LastTop;
};
ScreenStats Stats;

bool OnScreen(uintptr_t Widget)
{
    static FunctionRef IsVisibleRef, GetParentRef, IsInViewportRef, GetActiveWidgetRef;
    // Beide optional: IsInViewport ist auf Build 26786272 nicht als UFunction zu finden, dann gilt das oberste UserWidget als sichtbar.
    const uintptr_t IsInViewport = Function(IsInViewportRef, "IsInViewport", "UserWidget");
    const uintptr_t GetActiveWidget = Function(GetActiveWidgetRef, "GetActiveWidget", "WidgetSwitcher");
    const uintptr_t IsVisible = Function(IsVisibleRef, "IsVisible", "Widget");
    const uintptr_t GetParent = Function(GetParentRef, "GetParent", "Widget");
    if (!IsVisible || !GetParent)
    {
        ++Stats.Missing;
        return false;
    }
    for (int Depth = 0; Depth < MaxWidgetDepth; ++Depth)
    {
        if (!Alive(Widget) || !CallBool(Widget, IsVisible))
        {
            ++Stats.Hidden;
            return false;
        }
        if (const uintptr_t Parent = CallPointer(Widget, GetParent))
        {
            if (GetActiveWidget && Objects::IsA(Parent, "WidgetSwitcher") && CallPointer(Parent, GetActiveWidget) != Widget)
            {
                ++Stats.Switched;
                return false;
            }
            Widget = Parent;
            continue;
        }
        const uintptr_t Outer = Pointer(Widget + Offsets::UObject::Outer);
        if (Outer && Objects::IsA(Outer, "WidgetTree"))
        {
            const uintptr_t Owner = Pointer(Outer + Offsets::UObject::Outer);
            if (!Owner || !Objects::IsA(Owner, "UserWidget"))
            {
                ++Stats.Orphan;
                return false;
            }
            Widget = Owner;
            continue;
        }
        if (Objects::IsA(Widget, "UserWidget") && (!IsInViewport || CallBool(Widget, IsInViewport)))
            return true;
        ++Stats.OffViewport;
        Stats.LastTop = ClassNameOf(Widget) + " in " + ClassNameOf(Outer);
        return false;
    }
    ++Stats.Deep;
    return false;
}

struct Button
{
    uintptr_t Object = 0;
    std::string Name, Class, Owner, OwnerClass;
    uintptr_t Panel = 0; // DefaultFocusableButton.ParentPanel
    bool Enabled = false;
    bool Placed = false; // Lage bekannt
    double X = 0, Y = 0, Width = 0, Height = 0; // Mitte und Größe in Pixeln des Fensterinhalts
};

// Lage eines Widgets im Viewport: GetCachedGeometry, dann SlateBlueprintLibrary.GetLocalSize und LocalToViewport für die
// linke obere und rechte untere Ecke. Layouts wie im SDK (FGeometry 0x38, FVector2D aus double).
bool Place(Button& Item)
{
    static FunctionRef GetGeometryRef, GetLocalSizeRef, LocalToViewportRef;
    static uintptr_t Library = 0;
    if (!Library)
        Library = Objects::FindObject("Default__SlateBlueprintLibrary", "");
    const uintptr_t GetGeometry = Function(GetGeometryRef, "GetCachedGeometry", "Widget");
    const uintptr_t GetLocalSize = Function(GetLocalSizeRef, "GetLocalSize", "SlateBlueprintLibrary");
    const uintptr_t LocalToViewport = Function(LocalToViewportRef, "LocalToViewport", "SlateBlueprintLibrary");
    const uintptr_t World = Patches::CurrentWorld();
    if (!World || !Library || !GetGeometry || !GetLocalSize || !LocalToViewport)
        return false;
    struct Vector2
    {
        double X, Y;
    };
    struct
    {
        uint8_t Geometry[0x38];
    } Cached{};
    Objects::ProcessEvent(Item.Object, GetGeometry, &Cached);
    struct
    {
        uint8_t Geometry[0x38];
        Vector2 Size;
    } Local{};
    memcpy(Local.Geometry, Cached.Geometry, sizeof(Local.Geometry));
    Objects::ProcessEvent(Library, GetLocalSize, &Local);
    const auto ToViewport = [&](Vector2 Point) {
        struct
        {
            uintptr_t WorldContext;
            uint8_t Geometry[0x38];
            Vector2 LocalCoordinate, Pixel, Viewport;
        } Params{};
        static_assert(sizeof(Params) == 0x70);
        Params.WorldContext = World;
        memcpy(Params.Geometry, Cached.Geometry, sizeof(Params.Geometry));
        Params.LocalCoordinate = Point;
        Objects::ProcessEvent(Library, LocalToViewport, &Params);
        return Params.Pixel;
    };
    const Vector2 TopLeft = ToViewport({0, 0}), BottomRight = ToViewport(Local.Size);
    if (!std::isfinite(TopLeft.X) || !std::isfinite(TopLeft.Y) || !std::isfinite(BottomRight.X) || !std::isfinite(BottomRight.Y))
        return false;
    Item.Width = std::abs(BottomRight.X - TopLeft.X);
    Item.Height = std::abs(BottomRight.Y - TopLeft.Y);
    Item.X = (TopLeft.X + BottomRight.X) / 2;
    Item.Y = (TopLeft.Y + BottomRight.Y) / 2;
    return Item.Placed = Item.Width >= 1 && Item.Height >= 1;
}

// Alle Spielknöpfe (DefaultFocusableButton und Unterklassen), die gerade auf dem Bildschirm sind. Ein Durchlauf über das
// Objekt-Array, nur auf Anfrage des Testkanals.
std::vector<Button> VisibleButtons()
{
    static FunctionRef GetIsEnabledRef;
    const uintptr_t GetIsEnabled = Function(GetIsEnabledRef, "GetIsEnabled", "Widget");
    const auto ParentPanel = Reflection::Property(ButtonParentPanel);
    std::vector<Button> Result;
    const int32_t Total = Objects::Count();
    for (int32_t Index = 0; Index < Total && Result.size() < MaxButtons; ++Index)
    {
        const uintptr_t Object = Objects::At(Index);
        if (!Object || !Objects::IsA(Object, "DefaultFocusableButton") || !Alive(Object) || !OnScreen(Object))
            continue;
        Button Item;
        Item.Object = Object;
        Item.Name = Memory::NameOf(Object);
        Item.Class = ClassNameOf(Object);
        const uintptr_t Tree = Pointer(Object + Offsets::UObject::Outer);
        const uintptr_t Owner = Tree ? Pointer(Tree + Offsets::UObject::Outer) : 0;
        if (Owner)
        {
            Item.Owner = Memory::NameOf(Owner);
            Item.OwnerClass = ClassNameOf(Owner);
        }
        Item.Panel = ParentPanel ? Pointer(Object + ParentPanel->Offset) : 0;
        Item.Enabled = CallBool(Object, GetIsEnabled);
        Place(Item);
        Result.push_back(std::move(Item));
    }
    return Result;
}

std::string Json(std::string_view Text)
{
    std::string Out = "\"";
    for (const char Character : Text)
    {
        if (Character == '"' || Character == '\\')
            Out.push_back('\\');
        Out.push_back(static_cast<unsigned char>(Character) < 0x20 ? '?' : Character);
    }
    return Out + "\"";
}

long Round(double Value)
{
    return std::lround(Value);
}

std::string RuntimeName(int32_t Index, int32_t Number)
{
    std::string Name = Memory::NameFromIndex(Index);
    if (!Name.empty() && Number > 0)
        Name += "_" + std::to_string(Number - 1);
    return Name;
}

// Ruft alle Empfaenger eines Blueprint-Multicast-Delegates, wie Broadcast: TArray aus FScriptDelegate (schwacher Objektzeiger
// aus Index und Serial, dann der Funktionsname). Liefert die Zahl der gerufenen Empfaenger.
int Broadcast(uintptr_t Delegate)
{
    struct Entry
    {
        int32_t ObjectIndex, Serial, NameIndex, NameNumber;
    };
    const uintptr_t Data = Pointer(Delegate);
    const int32_t Count = Memory::Read<int32_t>(Delegate + 8).value_or(0);
    if (!Data || Count <= 0 || Count > 16)
        return 0;
    // Erst kopieren: Ein Empfaenger darf die Liste aendern, etwa wenn er das Panel schliesst.
    std::vector<Entry> Entries;
    for (int32_t Index = 0; Index < Count; ++Index)
        if (const auto Item = Memory::Read<Entry>(Data + Index * sizeof(Entry)))
            Entries.push_back(*Item);
    int Called = 0;
    for (const Entry& Item : Entries)
    {
        const uintptr_t Object = Objects::At(Item.ObjectIndex);
        if (!Alive(Object) || Objects::RefTo(Object).Serial != static_cast<uint32_t>(Item.Serial))
            continue;
        const uintptr_t Func = Reflection::FindFunction(Pointer(Object + Offsets::UObject::Class), RuntimeName(Item.NameIndex, Item.NameNumber), &RuntimeName);
        if (!Func)
            continue;
        Objects::ProcessEvent(Object, Func, nullptr);
        ++Called;
    }
    return Called;
}

// Druck auf einen Spielknopf wie ein Mausklick, nur ohne Maus: Slate meldet einen Klick ueber UButton.OnClicked an alle
// gebundenen Empfaenger (die native OnButtonClicked des Spielknopfs und die Blueprint-Ereignisse). Genau diese Liste ruft die Mod.
// OnButtonClicked allein reichte nicht: Am Knopf der Seite "So wird gespielt" blieb es ohne Wirkung (29.11.2026).
FlowResult Press(const Button& Item, std::string_view What)
{
    if (!Item.Enabled)
        return {false, std::format("{}: Knopf {} ist deaktiviert", What, Item.Name)};
    const auto Component = Reflection::Property(ButtonComponent);
    const auto OnClicked = Reflection::Property(ButtonOnClicked);
    const uintptr_t Inner = Component ? Pointer(Item.Object + Component->Offset) : 0;
    int Called = 0;
    if (Alive(Inner) && OnClicked)
        Called = Broadcast(Inner + OnClicked->Offset);
    if (!Called)
    {
        // Knopf ohne inneren UButton oder ohne Empfaenger: der native Einstieg des Spielknopfs.
        static FunctionRef OnButtonClickedRef;
        const uintptr_t OnButtonClicked = Function(OnButtonClickedRef, "OnButtonClicked", "DefaultFocusableButton");
        if (!OnButtonClicked)
            return {false, "weder UButton.OnClicked noch DefaultFocusableButton.OnButtonClicked gefunden"};
        Objects::ProcessEvent(Item.Object, OnButtonClicked, nullptr);
    }
    Core::Log::Info("Testkanal: {} ueber Knopf {} ({}) in {}, {} Empfaenger von OnClicked", What, Item.Name, Item.Class, Item.Owner, Called);
    return {true, std::format("\"pressed\":{},\"class\":{},\"owner\":{},\"listeners\":{}", Json(Item.Name), Json(Item.Class), Json(Item.Owner), Called)};
}

bool IsContinue(const Button& Item)
{
    return Item.Name == "ContinueButton" && Objects::IsA(Pointer(Pointer(Item.Object + Offsets::UObject::Outer) + Offsets::UObject::Outer), "RoundEndPanel");
}

bool IsConfirm(const Button& Item)
{
    return Item.Name == "MainButton" && Item.Panel && Objects::IsA(Item.Panel, "InventoryPanel");
}

// Routenknoten in fester Reihenfolge: von links nach rechts, dann von oben nach unten.
std::vector<Button> RouteNodes(const std::vector<Button>& Buttons)
{
    std::vector<Button> Nodes;
    for (const auto& Item : Buttons)
        if (Objects::IsA(Item.Object, "MissionChoiceElement"))
            Nodes.push_back(Item);
    std::ranges::sort(Nodes, [](const Button& A, const Button& B) { return Round(A.X) != Round(B.X) ? A.X < B.X : A.Y < B.Y; });
    return Nodes;
}

struct Poi
{
    uintptr_t Component = 0;
    std::string Actor, Panel;
    bool Usable = false, Active = false;
};

// POIs der aktuellen Welt (MetaBase): Komponente WorldspacePOI mit dem Panel, das sie öffnet.
std::vector<Poi> WorldPois()
{
    static FunctionRef IsUsableRef, HasActivePanelRef;
    const uintptr_t GetIsUsable = Function(IsUsableRef, "GetIsUsable", "WorldspacePOI");
    const uintptr_t HasActivePanel = Function(HasActivePanelRef, "HasActivePanel", "WorldspacePOI");
    std::vector<Poi> Result;
    const auto PanelClass = Reflection::Property(PoiPanelClass);
    const uintptr_t World = Patches::CurrentWorld();
    if (!PanelClass || !World)
        return Result;
    const int32_t Total = Objects::Count();
    for (int32_t Index = 0; Index < Total && Result.size() < 64; ++Index)
    {
        const uintptr_t Object = Objects::At(Index);
        if (!Object || !Objects::IsA(Object, "WorldspacePOI") || !Alive(Object))
            continue;
        // Komponente -> Actor -> Level -> World. Reste einer früheren Welt zählen nicht.
        const uintptr_t Actor = Pointer(Object + Offsets::UObject::Outer);
        const uintptr_t Level = Actor ? Pointer(Actor + Offsets::UObject::Outer) : 0;
        if (!Level || Pointer(Level + Offsets::UObject::Outer) != World)
            continue;
        Poi Item;
        Item.Component = Object;
        Item.Actor = Memory::NameOf(Actor);
        const uintptr_t Class = Pointer(Object + PanelClass->Offset);
        Item.Panel = Class ? Memory::NameOf(Class) : std::string();
        Item.Usable = CallBool(Object, GetIsUsable);
        Item.Active = CallBool(Object, HasActivePanel);
        Result.push_back(std::move(Item));
    }
    return Result;
}

uintptr_t LocalController()
{
    static FunctionRef GetPlayerControllerRef;
    static uintptr_t Statics = 0;
    if (!Statics)
        Statics = Objects::FindObject("Default__GameplayStatics", "");
    const uintptr_t GetPlayerController = Function(GetPlayerControllerRef, "GetPlayerController", "GameplayStatics");
    const uintptr_t World = Patches::CurrentWorld();
    if (!World || !Statics || !GetPlayerController)
        return 0;
    struct
    {
        uintptr_t WorldContext;
        int32_t Index;
        uint32_t Pad;
        uintptr_t Controller;
    } Params{World, 0, 0, 0};
    Objects::ProcessEvent(Statics, GetPlayerController, &Params);
    return Params.Controller;
}

std::string DescribeButton(const Button& Item)
{
    return std::format("{{\"name\":{},\"class\":{},\"owner\":{},\"ownerClass\":{},\"enabled\":{},\"x\":{},\"y\":{},\"w\":{},\"h\":{}}}", Json(Item.Name),
                       Json(Item.Class), Json(Item.Owner), Json(Item.OwnerClass), Item.Enabled, Round(Item.X), Round(Item.Y), Round(Item.Width),
                       Round(Item.Height));
}
}

bool WidgetOnScreen(uintptr_t Widget)
{
    return OnScreen(Widget);
}

FlowResult FlowState()
{
    const auto Buttons = VisibleButtons();
    const auto Nodes = RouteNodes(Buttons);
    bool Continue = false, Confirm = false;
    for (const auto& Item : Buttons)
    {
        Continue = Continue || (IsContinue(Item) && Item.Enabled);
        Confirm = Confirm || (IsConfirm(Item) && Item.Enabled);
    }
    std::string Text = std::format("\"buttons\":{},\"continue\":{},\"confirm\":{},\"route\":{},\"nodes\":[", Buttons.size(), Continue, Confirm, !Nodes.empty());
    for (size_t Index = 0; Index < Nodes.size(); ++Index)
        Text += std::format("{}{{\"i\":{},\"x\":{},\"y\":{},\"enabled\":{}}}", Index ? "," : "", Index, Round(Nodes[Index].X), Round(Nodes[Index].Y),
                            Nodes[Index].Enabled);
    Text += "],\"pois\":[";
    bool First = true;
    for (const auto& Item : WorldPois())
    {
        Text += std::format("{}{{\"actor\":{},\"panel\":{},\"usable\":{},\"active\":{}}}", First ? "" : ",", Json(Item.Actor), Json(Item.Panel), Item.Usable,
                            Item.Active);
        First = false;
    }
    return {true, Text + "]"};
}

FlowResult FlowStartRun()
{
    static FunctionRef TriggerRef;
    const uintptr_t Trigger = Function(TriggerRef, "TriggerCollisionActionForPlayer", "WorldspacePOI");
    if (!Trigger)
        return {false, "WorldspacePOI.TriggerCollisionActionForPlayer nicht gefunden"};
    const uintptr_t Controller = LocalController();
    if (!Controller)
        return {false, "kein lokaler PlayerController"};
    for (const auto& Item : WorldPois())
    {
        // Der Startring neben dem Bus öffnet die Missionswahl mit der Routenkarte (WP_MissionSelectMetaBaseWrapper_C).
        if (Item.Panel.find("MissionSelect") == std::string::npos)
            continue;
        if (!Item.Usable)
            return {false, std::format("Bus-POI {} ist nicht benutzbar", Item.Actor)};
        if (Item.Active)
            return {false, std::format("Bus-POI {} hat schon ein offenes Panel", Item.Actor)};
        Core::Log::Info("Testkanal: Run-Start ueber POI {} ({})", Item.Actor, Item.Panel);
        struct
        {
            uintptr_t Player;
        } Params{Controller};
        Objects::ProcessEvent(Item.Component, Trigger, &Params);
        return {true, std::format("\"poi\":{},\"panel\":{}", Json(Item.Actor), Json(Item.Panel))};
    }
    return {false, "kein Bus-POI in dieser Welt (nicht in der MetaBase?)"};
}

FlowResult FlowChooseNode(int Index)
{
    const auto Nodes = RouteNodes(VisibleButtons());
    if (Nodes.empty())
        return {false, "Routenkarte nicht offen"};
    if (Index < 0 || Index >= static_cast<int>(Nodes.size()))
        return {false, std::format("Knoten {} gibt es nicht, sichtbar sind {}", Index, Nodes.size())};
    return Press(Nodes[Index], std::format("Routenknoten {}", Index));
}

FlowResult FlowContinue()
{
    for (const auto& Item : VisibleButtons())
        if (IsContinue(Item))
            return Press(Item, "Fortsetzen");
    return {false, "Rundenuebersicht mit Fortsetzen nicht sichtbar"};
}

FlowResult FlowConfirm()
{
    for (const auto& Item : VisibleButtons())
        if (IsConfirm(Item))
            return Press(Item, "Bestaetigen");
    return {false, "Lager mit Bestaetigen nicht sichtbar"};
}

FlowResult FlowButtons()
{
    Stats = {};
    std::string Text = "\"buttons\":[";
    bool First = true;
    for (const auto& Item : VisibleButtons())
    {
        Text += (First ? "" : ",") + DescribeButton(Item);
        First = false;
    }
    // Wie viele Knoepfe woran scheiterten: selbst oder ein Elternteil unsichtbar, anderer Zweig eines Umschalters, Vorlage ohne
    // Besitzer, oberstes Widget nicht im Viewport (mit dessen Klasse), Kette zu tief, Engine-Funktion fehlt.
    Text += std::format("],\"skipped\":{{\"hidden\":{},\"switched\":{},\"orphan\":{},\"offViewport\":{},\"deep\":{},\"missing\":{},\"lastTop\":{}}}", Stats.Hidden,
                        Stats.Switched, Stats.Orphan, Stats.OffViewport, Stats.Deep, Stats.Missing, Json(Stats.LastTop));
    return {true, Text};
}

FlowResult FlowPress(int X, int Y)
{
    const auto Buttons = VisibleButtons();
    const Button* Best = nullptr;
    for (const auto& Item : Buttons)
    {
        if (!Item.Placed || !Item.Enabled || std::abs(X - Item.X) > Item.Width / 2 || std::abs(Y - Item.Y) > Item.Height / 2)
            continue;
        // Liegen Knöpfe ineinander, zählt der kleinste, wie beim Klick das innerste Widget.
        if (!Best || Item.Width * Item.Height < Best->Width * Best->Height)
            Best = &Item;
    }
    if (!Best)
        return {false, std::format("kein aktiver Spielknopf bei ({}, {})", X, Y)};
    return Press(*Best, std::format("Druck bei ({}, {})", X, Y));
}
}
