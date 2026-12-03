// charakter-wahl: Figur der Gegenseite mit deren Wahl zeigen und, beim Host, mit deren Definition spielen.
//
// Native Regel (Build 26786272): UCharacterDefinitionApplier nimmt den Spielerindex aus Pawn.Controller.Player, also nur von
// einem LocalPlayer. Ohne LocalPlayer gilt Index 0. Beim Host ist das die Figur des Clients, beim Client der Proxy des Hosts:
// Beide trugen darum die eigene Wahl der jeweiligen Seite. CharacterSelectionChanged erreicht eine solche Figur nie.
//
// Was lokal bleibt: Auswahlpanel, Wahl im eigenen CharacterSelectionManager, Optik der eigenen Figur, alles nativ.
// Geteilt wird nur der Name der eigenen Definition je PlayerId (Sync/Players/CharacterSync.cpp). Jede Seite entscheidet über
// ihre eigene Figur; die Spielwerte der Client-Figuren rechnet wie bisher der Host, mit der Definition jedes Clients.
// Anwenden: dieselbe interne Funktion, die CharacterSelectionChanged aufruft. ApplyInitialCharacterDefinition einer
// Remote-Figur nimmt beim Spawn gleich die Wahl der Gegenseite, ein Sekunden-Abgleich folgt Änderungen in der MetaBase.
//
// client-raumanzug: Rucksackform und Startausrüstung legt der Ausrüstungsschritt des Appliers einmal an (Server-RPC
// CreateDefaultBackpack, danach HasCreatedDefaultBackpack). Der eigene Schritt des Clients schickt dieses RPC ohne Parameter an
// den Host, der es mit den Vorgaben ausführt, die das Inventar dort gerade hat. Kommt es vor dem Schritt des Hosts an, sind das
// die Klassen-Vorgaben (4 Felder, Pistole), und der Astronaut verliert seinen Anzug. Der Host führt dann stattdessen den
// Ausrüstungsschritt mit der Wahl dieses Spielers aus. Fehlt die Wahl noch (Hot Join, neue PlayerId), wartet der Schritt auf
// sie, höchstens ChoiceWaitMs; sonst bekäme die Figur die Ausrüstung des Hosts. Kommt die Anfrage erst nach dem Schritt des Hosts,
// lässt der Host sie aus: Der native Rumpf baute nur die Wirkungen neu auf. Regeln in CharacterPolicy.h.
#include <windows.h>

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Core/Hooks.h"
#include "Core/Log.h"
#include "Game/CharacterAdapter.h"
#include "Game/CharacterPolicy.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchRuntime.h"
#include "Game/PauseAdapter.h"
#include "Game/Reflection.h"

namespace Game::Patches
{
namespace
{
constexpr uintptr_t ApplyInitial = 0x5838370;    // UCharacterDefinitionApplier::ApplyInitialCharacterDefinition (Rumpf)
constexpr uintptr_t ApplyDefinition = 0x5841F40; // intern: wendet eine Definition an, aus CharacterSelectionChanged
constexpr uintptr_t StartEquipment = 0x5838450;  // intern, nach dem Laden der Definition: Vorgaben ins Inventar, CreateDefaultBackpack
constexpr uintptr_t CreateBackpack = 0x595FA80;  // UInventoryComponent::CreateDefaultBackpack, Rumpf (vtable +0x530)

// Engine: UActorComponent.Owner, APawn.PlayerState und Controller, APlayerController.Player.
constexpr uintptr_t ComponentOwner = 0xA8;
constexpr uintptr_t PawnPlayerState = 0x2C8;
constexpr uintptr_t PawnController = 0x2D8;
constexpr uintptr_t ControllerPlayer = 0x348;
// TSoftObjectPtr: schwacher Verweis 8 Byte, dann FTopLevelAssetPath (PackageName, AssetName).
constexpr uintptr_t SoftAssetName = 0x10;
constexpr uint32_t GarbageOrUnreachableFlags = 0x30;

constexpr Reflection::FieldSpec AppliedSpec{"/Script/DDSurvivors", "CharacterDefinitionApplier", "AppliedCharacterDefinition",
                                            "SoftObjectProperty", 0x28};
// ADDCharacter hält seine Applier-Komponente direkt (SDK 0x840), das erspart die Suche in GObjects.
constexpr Reflection::FieldSpec ApplierSpec{"/Script/DDSurvivors", "DDCharacter", "CharacterDefinitionApplier", "ObjectProperty", 8};
constexpr Reflection::FieldSpec DefinitionsSpec{"/Script/DDSurvivors", "CharacterSelectionManager", "CharacterDefinitions",
                                                "ArrayProperty", 0x10};
// Repliziert, auf allen Seiten gleich: ordnet die Wahl der Figur zu.
constexpr Reflection::FieldSpec PlayerIdSpec{"/Script/Engine", "PlayerState", "PlayerId", "IntProperty", 4};
constexpr uintptr_t PlayerStateOwner = 0x158; // AActor.Owner des PlayerState: sein Controller
constexpr Reflection::FieldSpec PawnSpec{"/Script/Engine", "PlayerState", "PawnPrivate", "ObjectProperty", 8};
constexpr Reflection::FieldSpec BackpackCreatedSpec{"/Script/DDSurvivors", "InventoryComponent", "HasCreatedDefaultBackpack", "BoolProperty", 1};

using ApplyInitialFn = void(__fastcall*)(uintptr_t);
using ApplyDefinitionFn = void(__fastcall*)(uintptr_t, uintptr_t);
ApplyInitialFn OriginalApplyInitial = nullptr;
ApplyDefinitionFn OriginalStartEquipment = nullptr;
ApplyDefinitionFn OriginalCreateBackpack = nullptr; // (Inventar, FFrame aus dem Thunk), der Rumpf nutzt nur das Inventar

// Benannte Typen außerhalb der Zustandsstruktur: Als Typen in einer unbenannten Struktur scheitert std::map im Debug-Build
// (MSVC C2084, _Verify_range der Iterator-Prüfung doppelt definiert).
// Eigener Auftrag: welche Wahl, was damals angewendet war, wann.
struct ChoiceRequest
{
    std::string Name, AppliedThen;
    uint64_t Since = 0;
};

// Given: Definition des aufgeschobenen Schritts, 0 wenn nur die Anfrage des Clients (CreateDefaultBackpack) kam.
struct WaitingStep
{
    Objects::Ref Applier;
    uintptr_t Given = 0;
    uint64_t Since = 0;
};

struct PausedFigure
{
    Objects::Ref Applier;
    uint64_t Since = 0;
    bool Checked = false;
};

struct
{
    std::map<int32_t, std::string> Choices; // PlayerId der anderen Spieler, gewählter Name
    uintptr_t Manager = 0;
    uintptr_t Pawn = 0, Applier = 0;
    uint64_t Applied = 0;
    bool InEquipmentStep = false; // ein Ausrüstungsschritt dieser Instanz läuft gerade
    uint64_t Redirected = 0;
    // Eigene Aufträge je Applier, gegen erneutes Anwenden in der Pause.
    std::map<uintptr_t, ChoiceRequest> Requests;
    // Ausrüstungsschritte, die auf die Wahl ihres Spielers warten.
    std::vector<WaitingStep> Waits;
    // Applier, deren nächster Ausrüstungsschritt ohne Wahl nativ laufen darf (Wartezeit abgelaufen).
    std::vector<uintptr_t> Native;
    // Host: Applier von Client-Figuren, deren Rucksack der eigene Ausrüstungsschritt schon angelegt hat.
    std::vector<Objects::Ref> Equipped;
    // Host in der Pause: Client-Figuren ohne eigenen Ausrüstungsschritt, seit wann gesehen.
    std::vector<PausedFigure> Paused;
    uint64_t Skipped = 0;
} C;

uintptr_t Pointer(uintptr_t Address)
{
    return Memory::ReadPointer(Address).value_or(0);
}

bool Alive(uintptr_t Object)
{
    return Object && !(Memory::Read<uint32_t>(Object + Offsets::UObject::Flags).value_or(GarbageOrUnreachableFlags) & GarbageOrUnreachableFlags);
}

uintptr_t Manager()
{
    if (!Alive(C.Manager) || !Objects::IsA(C.Manager, "CharacterSelectionManager"))
        C.Manager = Objects::FindInstance("CharacterSelectionManager");
    return C.Manager;
}

// Definition mit diesem Namen aus der Liste des eigenen Managers, 0 wenn sie fehlt.
uintptr_t Definition(const std::string& Name)
{
    const auto Field = Reflection::Property(DefinitionsSpec);
    const uintptr_t Owner = Manager();
    if (!Field || !Owner)
        return 0;
    const uintptr_t Data = Pointer(Owner + Field->Offset);
    const int32_t Count = Memory::Read<int32_t>(Owner + Field->Offset + 8).value_or(0);
    for (int32_t i = 0; Data && i < Count && i < 256; ++i)
        if (const uintptr_t Entry = Pointer(Data + 8 * i); Entry && Memory::NameOf(Entry) == Name)
            return Entry;
    return 0;
}

std::string AppliedName(uintptr_t Applier)
{
    const auto Field = Reflection::Property(AppliedSpec);
    if (!Field)
        return {};
    const auto Index = Memory::Read<int32_t>(Applier + Field->Offset + SoftAssetName);
    return Index && *Index > 0 ? Memory::NameFromIndex(*Index) : std::string{};
}

// Spielerfigur ohne LocalPlayer: beim Host die Figur des Clients, beim Client der Proxy des Hosts.
bool RemoteFigure(uintptr_t Pawn)
{
    if (!Pawn || !Pointer(Pawn + PawnPlayerState) || !Objects::IsA(Pawn, "DDCharacter"))
        return false;
    const uintptr_t Controller = Pointer(Pawn + PawnController);
    return !Controller || !Objects::IsA(Pointer(Controller + ControllerPlayer), "LocalPlayer");
}

bool Networked()
{
    return CurrentRole() != NetRole::Standalone;
}

std::optional<int32_t> PlayerIdOfState(uintptr_t PlayerState)
{
    const auto Field = Reflection::Property(PlayerIdSpec);
    if (!Field || !Alive(PlayerState))
        return std::nullopt;
    return Memory::Read<int32_t>(PlayerState + Field->Offset);
}

// Gewünschter Name für die Remote-Figur, über die PlayerId ihres PlayerState. nullptr ohne Wahl.
const std::string* WantedFor(uintptr_t Pawn)
{
    const auto Id = PlayerIdOfState(Pointer(Pawn + PawnPlayerState));
    const auto Found = Id ? C.Choices.find(*Id) : C.Choices.end();
    return Found == C.Choices.end() ? nullptr : &Found->second;
}

void Apply(uintptr_t Applier, uintptr_t Definition, const char* Why)
{
    C.Requests[Applier] = {Memory::NameOf(Definition), AppliedName(Applier), GetTickCount64()};
    reinterpret_cast<ApplyDefinitionFn>(At(ApplyDefinition))(Applier, Definition);
    if (++C.Applied <= 20)
        Core::Log::Info("Charakterwahl: {} eines anderen Spielers angewendet ({})", Memory::NameOf(Definition), Why);
}

void __fastcall ApplyInitialHook(uintptr_t Applier)
{
    const uintptr_t Pawn = Pointer(Applier + ComponentOwner);
    if (Networked() && !C.Choices.empty() && RemoteFigure(Pawn))
        if (const std::string* Name = WantedFor(Pawn))
            if (const uintptr_t Wanted = Definition(*Name))
            {
                Apply(Applier, Wanted, "beim Spawn");
                return;
            }
    OriginalApplyInitial(Applier);
}

uintptr_t ApplierOf(uintptr_t Pawn);

bool HostEquipped(uintptr_t Applier)
{
    std::erase_if(C.Equipped, [](const Objects::Ref& Held) { return !Objects::IsLive(Held); });
    return std::any_of(C.Equipped.begin(), C.Equipped.end(), [Applier](const Objects::Ref& Held) { return Held.Object == Applier; });
}

void RunEquipmentStep(uintptr_t Applier, uintptr_t Definition)
{
    const bool Outer = std::exchange(C.InEquipmentStep, true);
    OriginalStartEquipment(Applier, Definition);
    C.InEquipmentStep = Outer;
    // Der Schritt ruft CreateDefaultBackpack selbst; danach steht der Rucksack der Client-Figur mit ihren Wirkungen.
    if (CurrentRole() == NetRole::Host && RemoteFigure(Pointer(Applier + ComponentOwner)) && !HostEquipped(Applier) && C.Equipped.size() < 32)
        if (const Objects::Ref Held = Objects::RefTo(Applier); Held.Object)
            C.Equipped.push_back(Held);
}

// Merkt einen Ausrüstungsschritt, der auf die Wahl wartet. Je Applier ein Eintrag, eine bekannte Definition bleibt erhalten.
// Falsch, wenn er sich nicht merken lässt; der Aufrufer führt den Schritt dann nativ aus, damit keiner verloren geht.
bool WaitForChoice(uintptr_t Applier, uintptr_t Given, const char* What)
{
    for (auto& Wait : C.Waits)
        if (Wait.Applier.Object == Applier && Objects::IsLive(Wait.Applier))
        {
            if (Given)
                Wait.Given = Given;
            return true;
        }
    const Objects::Ref Held = Objects::RefTo(Applier);
    if (!Held.Object || C.Waits.size() >= 16)
        return false;
    C.Waits.push_back({Held, Given, GetTickCount64()});
    Core::Log::Info("Charakterwahl: {} der Client-Figur wartet auf die Wahl ihres Spielers", What);
    return true;
}

void __fastcall StartEquipmentHook(uintptr_t Applier, uintptr_t Given)
{
    if (std::erase(C.Native, Applier))
    {
        RunEquipmentStep(Applier, Given);
        return;
    }
    const uintptr_t Pawn = Pointer(Applier + ComponentOwner);
    const bool Remote = RemoteFigure(Pawn);
    const std::string* Name = Remote ? WantedFor(Pawn) : nullptr;
    switch (ChooseEquipmentStep(CurrentRole() == NetRole::Host, Remote, Name ? *Name : std::string{}, Memory::NameOf(Given)))
    {
    case EquipmentStep::Wait:
        if (WaitForChoice(Applier, Given, "Ausrüstungsschritt"))
            return;
        break;
    case EquipmentStep::Wanted:
        if (const uintptr_t Wanted = Definition(*Name))
        {
            if (++C.Redirected <= 20)
                Core::Log::Info("Charakterwahl: Ausrüstung des Clients aus {} statt {}", *Name, Memory::NameOf(Given));
            RunEquipmentStep(Applier, Wanted);
            return;
        }
        break;
    case EquipmentStep::Given:
        break;
    }
    RunEquipmentStep(Applier, Given);
}

// Figur, der dieses Inventar gehört: Owner der Komponente ist der PlayerState, dessen PawnPrivate die Figur.
uintptr_t PawnOfInventory(uintptr_t Inventory)
{
    const auto Field = Reflection::Property(PawnSpec);
    const uintptr_t PlayerState = Pointer(Inventory + ComponentOwner);
    return Field && Alive(PlayerState) && Objects::IsA(PlayerState, "PlayerState") ? Pointer(PlayerState + Field->Offset) : 0;
}

void __fastcall CreateBackpackHook(uintptr_t Inventory, uintptr_t Frame)
{
    const auto Created = Reflection::Property(BackpackCreatedSpec);
    const uintptr_t Pawn = Created ? PawnOfInventory(Inventory) : 0;
    const bool Remote = RemoteFigure(Pawn);
    const std::string* Name = Remote ? WantedFor(Pawn) : nullptr;
    const uintptr_t Applier = Remote ? ApplierOf(Pawn) : 0;
    if (Created && Applier)
        switch (ClientBackpackRequest(CurrentRole() == NetRole::Host, C.InEquipmentStep,
                                      Memory::Read<uint8_t>(Inventory + Created->Offset).value_or(1) != 0, Remote, Name != nullptr,
                                      HostEquipped(Applier)))
        {
        case BackpackRequest::Skip:
            if (++C.Skipped <= 20)
                Core::Log::Info("Charakterwahl: Rucksack-Anfrage des Clients nach dem Schritt des Hosts ausgelassen, Wirkungen bleiben");
            return;
        case BackpackRequest::WithChoice:
            if (const uintptr_t Wanted = Definition(*Name))
            {
                if (++C.Redirected <= 20)
                    Core::Log::Info("Charakterwahl: Rucksack des Clients aus {} angelegt, nicht aus den Vorgaben (Anfrage vor dem Schritt des Hosts)", *Name);
                RunEquipmentStep(Applier, Wanted);
                return;
            }
            break;
        case BackpackRequest::Wait:
            if (WaitForChoice(Applier, 0, "Rucksack-Anfrage"))
                return;
            break;
        case BackpackRequest::Native:
            break;
        }
    OriginalCreateBackpack(Inventory, Frame);
}

// Aufgeschobene Ausrüstungsschritte: Sobald die Wahl da ist, wendet der Host sie ganz neu an, nach ChoiceWaitMs die native
// Definition. Nicht nur den Schritt nachholen: Das Spiel füllt die Rüstung der Startausrüstung erst in den Schritten danach
// (gemessen: nur der Schritt ließ sie bei 0 von 3).
void TickWaits()
{
    if (C.Waits.empty())
        return;
    const uint64_t Now = GetTickCount64();
    std::vector<std::pair<uintptr_t, uintptr_t>> Ready; // Applier, Definition; erst nach dem Aufräumen anwenden
    std::erase_if(C.Waits, [&](const auto& Wait)
    {
        if (!Objects::IsLive(Wait.Applier))
            return true;
        const uintptr_t Applier = Wait.Applier.Object;
        const std::string* Name = WantedFor(Pointer(Applier + ComponentOwner));
        if (const uintptr_t Wanted = Name ? Definition(*Name) : 0)
        {
            Core::Log::Info("Charakterwahl: Wahl {} des Clients da, {} ms nach dem Ausrüstungsschritt", *Name, Now - Wait.Since);
            Ready.emplace_back(Applier, Wanted);
            return true;
        }
        if (!ChoiceWaitOver(Wait.Since, Now))
            return false;
        const uintptr_t Given = Alive(Wait.Given) ? Wait.Given : Definition(AppliedName(Applier));
        Core::Log::Warn("Charakterwahl: keine Wahl des Clients nach {} ms, Ausrüstung nativ aus {}", Now - Wait.Since, Given ? Memory::NameOf(Given) : "-");
        if (Given)
        {
            C.Native.push_back(Applier);
            Ready.emplace_back(Applier, Given);
        }
        return true;
    });
    for (const auto& [Applier, Chosen] : Ready)
        Apply(Applier, Chosen, "nach dem Warten");
    if (C.Native.size() > 32)
        C.Native.clear();
}

// Applier-Komponente der Figur, direkt aus ADDCharacter.CharacterDefinitionApplier. Eine volle GObjects-Suche hielt den Frame
// 10 bis 11 ms auf (opt-charakter-takt); sie bleibt nur als Rückfall, falls das Feld fehlt, und dann einmal je Figur.
bool IsApplierOf(uintptr_t Applier, uintptr_t Pawn)
{
    return Alive(Applier) && Pointer(Applier + ComponentOwner) == Pawn && Objects::IsA(Applier, "CharacterDefinitionApplier");
}

uintptr_t ApplierOf(uintptr_t Pawn)
{
    if (const auto Field = Reflection::Property(ApplierSpec))
    {
        const uintptr_t Applier = Pointer(Pawn + Field->Offset);
        return IsApplierOf(Applier, Pawn) ? Applier : 0;
    }
    if (Pawn == C.Pawn)
        return IsApplierOf(C.Applier, Pawn) ? C.Applier : 0;
    static bool Warned = false;
    if (!std::exchange(Warned, true))
        Core::Log::Warn("Charakterwahl: Feld DDCharacter.CharacterDefinitionApplier fehlt, Suche in GObjects je Figur");
    C.Pawn = Pawn;
    C.Applier = 0;
    for (int32_t i = 0, Count = Objects::Count(); i < Count; ++i)
        if (const uintptr_t Object = Objects::At(i); Object && IsApplierOf(Object, Pawn))
        {
            C.Applier = Object;
            break;
        }
    return C.Applier;
}

template <class VisitT> void ForEachRemoteFigure(VisitT Visit)
{
    const uintptr_t World = CurrentWorld();
    const uintptr_t Level = World ? Pointer(World + Offsets::UWorld::PersistentLevel) : 0;
    if (Level)
        Objects::ForEachLevelActor(Level, [&](uintptr_t Actor)
        {
            if (RemoteFigure(Actor))
                Visit(Actor);
        });
}

// Rucksack dieser Figur fehlt noch. Sucht in GObjects, darum nur einmal je Figur und Pause aufrufen.
bool BackpackMissing(uintptr_t Pawn)
{
    const auto Created = Reflection::Property(BackpackCreatedSpec);
    for (int32_t i = 0, Count = Created ? Objects::Count() : 0; i < Count; ++i)
        if (const uintptr_t Object = Objects::At(i); Object && Pointer(Object + ComponentOwner) == Pointer(Pawn + PawnPlayerState) &&
                                                     Alive(Object) && Objects::IsA(Object, "InventoryComponent"))
            return Memory::Read<uint8_t>(Object + Created->Offset).value_or(1) == 0;
    return false;
}

// Host: Ausrüstungsschritt einer Client-Figur, die in eine Pause hinein beigetreten ist (Regel EquipInPause).
void TickPausedFigure(uintptr_t Pawn, uintptr_t Applier, const std::string& Name, bool Paused, uint64_t Now)
{
    std::erase_if(C.Paused, [Paused](const PausedFigure& Held) { return !Paused || !Objects::IsLive(Held.Applier); });
    if (!Paused)
        return;
    const auto Found = std::find_if(C.Paused.begin(), C.Paused.end(), [Applier](const PausedFigure& Held) { return Held.Applier.Object == Applier; });
    if (Found == C.Paused.end())
    {
        if (const Objects::Ref Held = Objects::RefTo(Applier); Held.Object && C.Paused.size() < 32)
            C.Paused.push_back({Held, Now});
        return;
    }
    if (Found->Checked || !EquipInPause(CurrentRole() == NetRole::Host, Paused, HostEquipped(Applier), Found->Since, Now))
        return;
    Found->Checked = true;
    const uintptr_t Wanted = BackpackMissing(Pawn) ? Definition(Name) : 0;
    if (!Wanted)
        return;
    Core::Log::Info("Charakterwahl: Rucksack des Clients in der Pause aus {} angelegt, seine Anfrage blieb aus", Name);
    RunEquipmentStep(Applier, Wanted);
}

bool CheckApplyInitial()
{
    return Code::Expect(At(ApplyInitial), {0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0x10, 0x01}, "ApplyInitialCharacterDefinition") &&
           Code::Expect(At(ApplyDefinition), {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18}, "Definition anwenden");
}

bool ApplyApplyInitial(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(ApplyInitial)), reinterpret_cast<void*>(&ApplyInitialHook),
                                reinterpret_cast<void**>(&OriginalApplyInitial));
}

bool CheckBackpack()
{
    return Code::Expect(At(StartEquipment), {0x48, 0x89, 0x5C, 0x24, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55}, "Ausrüstungsschritt des Appliers") &&
           Code::Expect(At(CreateBackpack), {0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x80, 0xB9, 0xC8, 0x00, 0x00, 0x00}, "CreateDefaultBackpack");
}

bool ApplyBackpack(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(StartEquipment)), reinterpret_cast<void*>(&StartEquipmentHook),
                                reinterpret_cast<void**>(&OriginalStartEquipment)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(CreateBackpack)), reinterpret_cast<void*>(&CreateBackpackHook),
                                reinterpret_cast<void**>(&OriginalCreateBackpack));
}

// Je Patch die benutzten Adressen der Signaturtabelle, erzeugt von tools/patch_signatures.py sites.
constexpr uintptr_t ApplyInitialSites[] = {ApplyInitial, ApplyDefinition};
constexpr uintptr_t BackpackSites[] = {StartEquipment, CreateBackpack};
const Patch List[] = {
    {"Figur der Gegenseite mit deren Charakterwahl", CheckApplyInitial, ApplyApplyInitial, ApplyInitialSites},
    {"Rucksack des Clients aus seiner Charakterwahl", CheckBackpack, ApplyBackpack, BackpackSites},
};
}

std::span<const Patch> CharacterPatches()
{
    return List;
}

// Sekunden-Abgleich: Änderungen der Gegenseite in der MetaBase und Figuren, die vor der ersten Nachricht entstanden.
void TickCharacters(NetRole Role, bool Second)
{
    // Auch ohne Rolle (beim Laden kurz „allein“): Ein aufgeschobener Schritt geht nie verloren, er läuft spätestens nach
    // ChoiceWaitMs nativ.
    TickWaits();
    if (Role == NetRole::Standalone)
    {
        C.Requests.clear();
        return;
    }
    if (!Second)
        return;
    std::erase_if(C.Requests, [](const auto& Entry) { return !Alive(Entry.first) || !Objects::IsA(Entry.first, "CharacterDefinitionApplier"); });
    if (C.Choices.empty())
        return;
    const uint64_t Now = GetTickCount64();
    const auto Time = Game::Pause::ReadWorldTime();
    const bool Paused = Time && (Time->Pauser || Time->Dilation < 0.01f);
    ForEachRemoteFigure([Now, Paused](uintptr_t Pawn)
    {
        const std::string* Name = WantedFor(Pawn);
        const uintptr_t Applier = Name ? ApplierOf(Pawn) : 0;
        if (!Applier)
            return;
        TickPausedFigure(Pawn, Applier, *Name, Paused, Now);
        const std::string Applied = AppliedName(Applier);
        const auto Request = C.Requests.find(Applier);
        const bool RequestedThis = Request != C.Requests.end() && Request->second.Name == *Name;
        if (!ApplyChoiceNow(Applied == *Name, RequestedThis, RequestedThis && Request->second.AppliedThen != Applied, Paused,
                            RequestedThis ? Request->second.Since : 0, Now))
            return;
        if (const uintptr_t Wanted = Definition(*Name))
            Apply(Applier, Wanted, "Änderung");
    });
}
}

namespace Game::Characters
{
std::optional<std::string> OwnChoice()
{
    const uintptr_t Owner = Patches::Manager();
    const uintptr_t Function = Owner ? Reflection::Function("/Script/DDSurvivors", "CharacterSelectionManager", "GetSelectedCharacter") : 0;
    if (!Function)
        return std::nullopt;
    struct
    {
        int32_t PlayerIndex = 0;
        int32_t Pad = 0;
        uintptr_t ReturnValue = 0;
    } Params;
    Objects::ProcessEvent(Owner, Function, &Params);
    if (!Params.ReturnValue)
        return std::nullopt;
    return Memory::NameOf(Params.ReturnValue);
}

std::optional<int32_t> PlayerIdOf(uintptr_t Controller)
{
    if (!Patches::Alive(Controller))
        return std::nullopt;
    const auto Field = Reflection::Property({"/Script/Engine", "Controller", "PlayerState", "ObjectProperty", 8});
    return Field ? Patches::PlayerIdOfState(Patches::Pointer(Controller + Field->Offset)) : std::nullopt;
}

std::optional<int32_t> LocalPlayerId()
{
    const uintptr_t World = Patches::CurrentWorld();
    const uintptr_t State = World ? Patches::Pointer(World + Offsets::UWorld::GameState) : 0;
    const uintptr_t Array = State ? Patches::Pointer(State + Offsets::AGameStateBase::PlayerArray) : 0;
    const int32_t Count = State ? Memory::Read<int32_t>(State + Offsets::AGameStateBase::PlayerArray + 8).value_or(0) : 0;
    for (int32_t i = 0; Array && i < Count && i < 16; ++i)
    {
        const uintptr_t PlayerState = Patches::Pointer(Array + 8 * i);
        const uintptr_t Controller = PlayerState ? Patches::Pointer(PlayerState + Patches::PlayerStateOwner) : 0;
        if (Controller && Objects::IsA(Patches::Pointer(Controller + Patches::ControllerPlayer), "LocalPlayer"))
            return Patches::PlayerIdOfState(PlayerState);
    }
    return std::nullopt;
}

void SetPeerChoices(std::span<const PlayerChoice> Choices)
{
    std::map<int32_t, std::string> Next;
    for (const auto& Choice : Choices)
        Next[Choice.PlayerId] = Choice.Name;
    if (Patches::C.Choices == Next)
        return;
    for (const auto& [Id, Name] : Next)
        if (const auto Old = Patches::C.Choices.find(Id); Old == Patches::C.Choices.end() || Old->second != Name)
            Core::Log::Info("Charakterwahl: Spieler {} wählt {}", Id, Name);
    Patches::C.Choices = std::move(Next);
}
}
