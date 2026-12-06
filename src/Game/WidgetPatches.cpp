// Client: Die HUD wartet, bis der GameState angekommen ist, Währungsanzeigen bis zu ihrer Währung. Dazu die Beobachter nach jedem
// ProcessEvent. Aus Spike Widgets.cpp.
#include <windows.h>

#include <array>
#include <atomic>
#include <vector>

#include "Core/Hooks.h"
#include "Core/Log.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchPolicy.h"
#include "Game/PatchRuntime.h"

namespace Game::Patches
{
namespace
{
using ProcessEventFn = void(__fastcall*)(uintptr_t, uintptr_t, void*);
ProcessEventFn OriginalProcessEvent = nullptr;

// FName-Index von Construct und PreConstruct, -1 bis der Tick sie gefunden hat. Bis dahin hält der Hook nichts zurück.
std::atomic<int32_t> ConstructName = -1;
std::atomic<int32_t> PreConstructName = -1;

struct DeferredEvent
{
    uintptr_t World;
    uintptr_t Object;
    uintptr_t Function;
    uint64_t Params;
};
// Nur Game Thread.
std::vector<DeferredEvent> Deferred;

std::array<std::atomic<EventObserver>, 8> Observers{};

// client-ladeende: UCurrencyDisplay (Meta, seltene Meta, Reroll), gemeinsam für alle drei Anzeigen, docs/OFFSETS.md.
constexpr uintptr_t CurrencyDisplayConstruct = 0x5A79750; // NativeConstruct (VTable +0x350)
constexpr uintptr_t CurrencyDisplayDestruct = 0x5A7C250;  // NativeDestruct (VTable +0x358)
constexpr uintptr_t CurrencyDisplayGetCurrency = 0x4D8;   // VTable: Währung der Anzeige, aus GameState oder PlayerState
constexpr uintptr_t CurrencyDisplayGetCurrencyCall = 0x4D; // Aufruf davon in NativeConstruct

// UDDObjectiveWidget ordnet seine Markierungen im nächsten Tick an und merkt sich dafür nur einen rohen Zeiger auf sich.
// In angehaltener Weltzeit läuft der Zeitgeber nicht und überlebt den Weltwechsel; im Hauptmenü las er das zerstörte Widget.
// Argument: Adresse des gemerkten Zeigers.
constexpr uintptr_t ObjectiveMarkersNextTick = 0x5A5D190;

using WidgetFn = void(__fastcall*)(uintptr_t);
using ObjectiveMarkersFn = void(__fastcall*)(const uintptr_t*);
ObjectiveMarkersFn OriginalObjectiveMarkers = nullptr;
using CurrencyFn = uintptr_t(__fastcall*)(uintptr_t);
WidgetFn OriginalCurrencyConstruct = nullptr;
WidgetFn OriginalCurrencyDestruct = nullptr;

struct PendingDisplay
{
    uintptr_t World;
    Objects::Ref Display;
    ULONGLONG Since;
};
// Nur Game Thread.
std::vector<PendingDisplay> PendingDisplays;

bool HasGameState()
{
    const uintptr_t World = CurrentWorld();
    return World && Memory::ReadPointer(World + Offsets::UWorld::GameState);
}

// Haupt-UI (WP_UI_C) oder ein Widget in ihrem Baum (Outer-Kette WidgetTree < WP_UI_C, auch verschachtelt).
bool InHud(uintptr_t Object)
{
    for (int Depth = 0; Object && Depth < 8; ++Depth)
    {
        if (Memory::NameOf(Memory::ReadPointer(Object + Offsets::UObject::Class).value_or(0)) == "WP_UI_C")
            return true;
        Object = Memory::ReadPointer(Object + Offsets::UObject::Outer).value_or(0);
    }
    return false;
}

// Währung, an die sich die Anzeige binden würde, über denselben virtuellen Getter wie NativeConstruct. 0 ohne GameState oder Spieler.
uintptr_t DisplayCurrency(uintptr_t Display)
{
    const uintptr_t Table = Memory::ReadPointer(Display).value_or(0);
    const uintptr_t Getter = Table ? Memory::ReadPointer(Table + CurrencyDisplayGetCurrency).value_or(0) : 0;
    return Getter ? reinterpret_cast<CurrencyFn>(Getter)(Display) : 0;
}

// Beim Client entsteht die Anzeige oft vor GameState oder PlayerState. NativeConstruct bände sich dann an keine Währung, die Anzeige
// bliebe für die ganze Welt leer. Der ganze Aufbau wartet deshalb, auch der Aufruf von Construct darin (client-ladeende).
void __fastcall CurrencyConstructHook(uintptr_t Display)
{
    // Allein und beim Host ruft der Hook den Getter nicht, nur das Original.
    const bool Client = CurrentRole() == NetRole::Client;
    if (CurrencyDisplayWaits(Client, Client && DisplayCurrency(Display) != 0))
    {
        if (PendingDisplays.empty())
            Core::Log::Info("Währungsanzeige: wartet auf ihre Währung");
        PendingDisplays.push_back({CurrentWorld(), Objects::RefTo(Display), GetTickCount64()});
        return;
    }
    OriginalCurrencyConstruct(Display);
}

// Abbau einer noch wartenden Anzeige: Ihr Aufbau lief nie, also auch kein Abbau. Sonst wie das Spiel.
void __fastcall CurrencyDestructHook(uintptr_t Display)
{
    for (auto It = PendingDisplays.begin(); It != PendingDisplays.end(); ++It)
        if (It->Display.Object == Display)
        {
            PendingDisplays.erase(It);
            return;
        }
    OriginalCurrencyDestruct(Display);
}

void ReleaseCurrencyDisplays()
{
    if (PendingDisplays.empty())
        return;
    const uintptr_t World = CurrentWorld();
    const ULONGLONG Now = GetTickCount64();
    size_t Released = 0, Late = 0, Dropped = 0;
    // Der Aufbau kann weitere Anzeigen anlegen und damit die Liste ändern, darum erst entscheiden, dann aufbauen.
    std::vector<uintptr_t> Ready;
    for (auto It = PendingDisplays.begin(); It != PendingDisplays.end();)
    {
        const bool Live = Objects::IsLive(It->Display);
        const bool HasCurrency = Live && It->World == World && DisplayCurrency(It->Display.Object) != 0;
        switch (NextCurrencyDisplayStep(It->World == World, Live, HasCurrency, Now - It->Since))
        {
        case CurrencyDisplayStep::Wait:
            ++It;
            continue;
        case CurrencyDisplayStep::Drop:
            ++Dropped;
            break;
        case CurrencyDisplayStep::Release:
            Ready.push_back(It->Display.Object);
            HasCurrency ? ++Released : ++Late;
            break;
        }
        It = PendingDisplays.erase(It);
    }
    for (const uintptr_t Display : Ready)
        OriginalCurrencyConstruct(Display);
    if (Released + Late + Dropped)
        Core::Log::Info("Währungsanzeige: {} mit Währung aufgebaut, {} ohne nach {} s, {} verworfen", Released, Late,
                        CurrencyDisplayWaitMs / 1000, Dropped);
}

// WP_UI wartet in PreConstruct in einer Schleife auf den GameState. Nach dem zweiten Kartenwechsel entsteht die HUD
// vor ihm, und in der Schleife kann er nie ankommen. Beide Ereignisse warten deshalb, bis er da ist. Ebenso die Widgets in ihrem
// Baum: Die Stoppuhr bindet sich in Construct an Nacht und Gefahr des GameState; ohne ihn blieb sie beim Client ungebunden und
// zeigte nachts Tag (coop-nacht-fehlt).
void __fastcall ProcessEventHook(uintptr_t Object, uintptr_t Function, void* Params)
{
    TraceInventoryEvent(Object, Function, Params);
    PrepareItemAbilities(Function, Params);
    PrepareRemoteAbilityState(Object, Function);
    if (PrepareRemoteDash(Object, Function, Params))
        return;
    if (FilterRewardEvent(Object, Function, Params))
        return;
    if (FilterRemotePoiOverlap(Function, Params))
        return;
    if (FilterLootSoundEvent(Object, Function))
        return;
    const int32_t Name = Memory::Read<int32_t>(Function + Offsets::UObject::Name).value_or(-1);
    if (Name >= 0 && (Name == ConstructName.load(std::memory_order_relaxed) || Name == PreConstructName.load(std::memory_order_relaxed)) &&
        CurrentRole() == NetRole::Client && !HasGameState() && InHud(Object))
    {
        // Construct und PreConstruct haben höchstens ein bool als Parameter, 8 Byte reichen.
        if (Deferred.empty())
            Core::Log::Info("HUD: zurückgehalten, bis der GameState da ist");
        Deferred.push_back({CurrentWorld(), Object, Function, Params ? Memory::Read<uint64_t>(reinterpret_cast<uintptr_t>(Params)).value_or(0) : 0});
        return;
    }
    OriginalProcessEvent(Object, Function, Params);
    NotifyEventObservers(Object, Function, Params);
}

void __fastcall ObjectiveMarkersHook(const uintptr_t* Widget)
{
    const uintptr_t Object = Memory::ReadPointer(reinterpret_cast<uintptr_t>(Widget)).value_or(0);
    if (!Objects::IsLive(Objects::RefTo(Object)) || !Objects::IsA(Object, "DDObjectiveWidget"))
    {
        Core::Log::Info("Zielanzeige: Markierungen eines zerstörten Widgets ausgelassen");
        return;
    }
    OriginalObjectiveMarkers(Widget);
}

bool CheckProcessEvent()
{
    return Code::Expect(At(Offsets::ProcessEvent), {0x40, 0x55, 0x56, 0x57, 0x41, 0x54}, "in ProcessEvent");
}

bool ApplyProcessEvent(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(Offsets::ProcessEvent)), reinterpret_cast<void*>(&ProcessEventHook),
                                reinterpret_cast<void**>(&OriginalProcessEvent));
}

void ResolveNames()
{
    if (ConstructName >= 0 && PreConstructName >= 0)
        return;
    static ULONGLONG NextTry = 0;
    if (GetTickCount64() < NextTry)
        return;
    NextTry = GetTickCount64() + 2000;
    const uintptr_t Construct = Objects::FindObject("Construct", "UserWidget");
    const uintptr_t PreConstruct = Objects::FindObject("PreConstruct", "UserWidget");
    if (!Construct || !PreConstruct)
        return;
    ConstructName = Memory::Read<int32_t>(Construct + Offsets::UObject::Name).value_or(-1);
    PreConstructName = Memory::Read<int32_t>(PreConstruct + Offsets::UObject::Name).value_or(-1);
}

bool CheckCurrencyDisplay()
{
    return Code::Expect(At(CurrencyDisplayConstruct), {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x40},
                        "CurrencyDisplay.NativeConstruct") &&
           Code::Expect(At(CurrencyDisplayConstruct, CurrencyDisplayGetCurrencyCall), {0xFF, 0x90, 0xD8, 0x04, 0x00, 0x00},
                        "CurrencyDisplay.NativeConstruct holt die Währung") &&
           Code::Expect(At(CurrencyDisplayDestruct), {0x40, 0x56, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0xF1}, "CurrencyDisplay.NativeDestruct");
}

bool ApplyCurrencyDisplay(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(CurrencyDisplayConstruct)), reinterpret_cast<void*>(&CurrencyConstructHook),
                                reinterpret_cast<void**>(&OriginalCurrencyConstruct)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(CurrencyDisplayDestruct)), reinterpret_cast<void*>(&CurrencyDestructHook),
                                reinterpret_cast<void**>(&OriginalCurrencyDestruct));
}

bool CheckObjectiveMarkers()
{
    return Code::Expect(At(ObjectiveMarkersNextTick),
                        {0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0x19, 0x48, 0x83, 0xBB, 0x48, 0x03, 0x00, 0x00, 0x00},
                        "DDObjectiveWidget: Markierungen im nächsten Tick");
}

bool ApplyObjectiveMarkers(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(ObjectiveMarkersNextTick)), reinterpret_cast<void*>(&ObjectiveMarkersHook),
                                reinterpret_cast<void**>(&OriginalObjectiveMarkers));
}

// Je Patch die benutzten Adressen der Signaturtabelle, erzeugt von tools/patch_signatures.py sites.
constexpr uintptr_t CurrencyDisplaySites[] = {CurrencyDisplayConstruct, CurrencyDisplayDestruct};
constexpr uintptr_t ObjectiveMarkersSites[] = {ObjectiveMarkersNextTick};
const Patch List[] = {
    {"HUD wartet auf den GameState", &CheckProcessEvent, &ApplyProcessEvent},
    {"Währungsanzeige wartet auf ihre Währung", &CheckCurrencyDisplay, &ApplyCurrencyDisplay, CurrencyDisplaySites},
    {"Zielanzeige: Markierungen nur am lebenden Widget", &CheckObjectiveMarkers, &ApplyObjectiveMarkers, ObjectiveMarkersSites},
};
}

std::span<const Patch> WidgetPatches()
{
    return List;
}

void ProcessEventLocal(uintptr_t Object, uintptr_t Function, void* Params)
{
    // UFunction.FunctionFlags, FUNC_Net. Ohne das Bit liefert GetFunctionCallspace Local, das native _Implementation
    // läuft direkt. Danach den alten Wert zurück, auch bei verschachtelten Aufrufen derselben Funktion.
    constexpr uintptr_t FunctionFlags = 0xB0;
    constexpr uint32_t FuncNet = 0x40;
    const uint32_t Flags = Memory::Read<uint32_t>(Function + FunctionFlags).value_or(0);
    const uint32_t Local = Flags & ~FuncNet;
    if (Flags != Local)
        Memory::WriteBytes(Function + FunctionFlags, &Local, sizeof(Local));
    OriginalProcessEvent(Object, Function, Params);
    if (Flags != Local)
        Memory::WriteBytes(Function + FunctionFlags, &Flags, sizeof(Flags));
}

void NotifyEventObservers(uintptr_t Object, uintptr_t Function, void* Params)
{
    for (auto& Slot : Observers)
        if (const EventObserver Observer = Slot.load(std::memory_order_acquire))
            Observer(Object, Function, Params);
}

bool AddEventObserver(EventObserver Observer)
{
    if (!Observer)
        return false;
    for (auto& Slot : Observers)
    {
        EventObserver Empty = nullptr;
        if (Slot.load() == Observer || Slot.compare_exchange_strong(Empty, Observer))
            return true;
    }
    return false;
}

namespace
{
void ReleaseHudEvents(NetRole Role)
{
    if (Deferred.empty() || Role != NetRole::Client || !HasGameState())
        return;
    const std::vector<DeferredEvent> Events = std::move(Deferred);
    Deferred.clear();
    // Ereignisse einer alten Welt gehören zu einer HUD, die es nicht mehr gibt.
    const uintptr_t World = CurrentWorld();
    size_t Released = 0;
    for (DeferredEvent Event : Events)
        if (Event.World == World)
        {
            OriginalProcessEvent(Event.Object, Event.Function, &Event.Params);
            ++Released;
        }
    Core::Log::Info("HUD: {} Ereignisse nachgeholt, {} einer alten Welt verworfen", Released, Events.size() - Released);
}
}

// Erst die Ereignisse der HUD, dann die Währungsanzeigen in ihr: Ihr Aufbau ruft Construct, das darf nicht mehr warten.
void TickWidgets(NetRole Role)
{
    ResolveNames();
    ReleaseHudEvents(Role);
    ReleaseCurrencyDisplays();
}
}
