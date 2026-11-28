// opt-gegner-indikatoren: Warnanzeigen der Gegnerangriffe beim Client. Die Angriffsfähigkeiten laufen nur beim Host, ihre
// Niagara-Anzeigen entstehen dort lokal und replizieren nicht (kein Net-Feld, kein RPC). Lokal zuerst: Der Host meldet über
// TakeEnemyTelegraphs nur den Auslöser, der Client baut die Anzeige mit dem nativen Niagara-System selbst auf:
// - Kreis (UEnemyAttackAbility::SpawnCircleTelegraph, Spucken; vermutlich auch Sprünge, Bosse): dasselbe System am selben Ort mit denselben
//   Parametern über UNiagaraFunctionLibrary::SpawnSystemAtLocation.
// - Strich (UTackleAbilityExecution, Sprinter): die eigene Komponente des Gegners beim Client, über ihre nativen Funktionen
//   ActivateLineTelegraph und CalculateLineTelegraphEndPoint; Farbwechsel und Länge rechnet sie selbst. Aus: Deactivate.
// - Anzeigen aus der Niagara-Bibliothek (gegner-warnkreise-client): Legt der Blueprint einer Gegnerfähigkeit oder eines
//   Gegnerprojektils ein Warnsystem selbst über SpawnSystemAtLocation oder SpawnSystemAttached an (Kreis unter der Note des
//   Yodlers, Strich des Bauern, Kreise von Jumpy, Schirm, Feuer-Zombie, Putzroboter, Blob-Ball), meldet der Host System, Ort oder
//   Anhängepunkt (Actor als NetGUID, Komponente, Socket), die gesetzten Parameter, Verschiebungen und das Ende. Der Client legt
//   dasselbe System über dieselbe Bibliothek an, setzt dieselben Parameter und blendet es mit DeactivateNiagaraImmediately aus.
//   Befund: docs/faelle/gegner-warnkreise-client.md
// Schaden, Ziel, Zeitpunkt und Sprint bleiben beim Host. Befund: docs/archive/GAME_ANALYSIS.md#warnanzeigen-der-gegner-beim-client-opt-gegner-indikatoren
#include <windows.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "Core/Dispatcher.h"
#include "Core/Hooks.h"
#include "Core/Log.h"
#include "Game/CodeCave.h"
#include "Game/Memory.h"
#include "Game/NetworkObjects.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchRuntime.h"
#include "Game/Reflection.h"
#include "Game/TelegraphAdapter.h"
#include "Game/TelegraphPolicy.h"

namespace Game::Patches
{
namespace
{
// Native Implementierungen (Build 26786272), über die Exec-Thunks der UFunctions gefunden, siehe docs/OFFSETS.md.
constexpr uintptr_t SpawnCircleTelegraph = 0x5891B00;
constexpr uintptr_t ActivateLineTelegraph = 0x58A5090;
constexpr uintptr_t CalculateLineTelegraphEndPoint = 0x58AB000;
constexpr uintptr_t EndTackle = 0x58B25E0;
constexpr uintptr_t ExecuteTackle = 0x58B33B0;
// Exec-Thunks der Blueprint-Funktionen NiagaraFunctionLibrary.SpawnSystemAtLocation und .SpawnSystemAttached (UFunction::Func).
// Native Aufrufer wie SpawnCircleTelegraph gehen an ihnen vorbei, darum keine doppelte Meldung mit dem Kreis-Hook.
constexpr uintptr_t SpawnAtLocationThunk = 0x4A502E0;
constexpr uintptr_t SpawnAttachedThunk = 0x4A50940;
// Native UNiagaraFunctionLibrary::SpawnSystemAtLocation(WorldContext, System, …): native Fähigkeiten wie der Stampfer
// (ShockwaveAttackAbility) legen ihre Anzeige hier an. SpawnCircleTelegraph ruft sie auch; der Kreis-Hook sperrt das.
constexpr uintptr_t SpawnAtLocationNative = 0x4A4A6A0;
// UNiagaraComponent::SetVariableFloat, -Int, -LinearColor, -Position, -Vec3, aus ihren Thunks (und SetNiagaraVariable*).
constexpr uintptr_t SetFloatParameter = 0x4941A90;
constexpr uintptr_t SetIntParameter = 0x4941B90;
constexpr uintptr_t SetColorParameter = 0x4941C90;
constexpr uintptr_t SetPositionParameter = 0x49420C0;
constexpr uintptr_t SetVec3Parameter = 0x49425C0;
// FFrame::Object: das Blueprint-Objekt, das die Bibliothek aufruft (Fähigkeit oder Projektil).
constexpr uintptr_t FrameObject = 0x18;

// UEnemyAttackAbility: Namen der Niagara-Parameter (FName).
constexpr uintptr_t AbilitySizeName = 0x440;
constexpr uintptr_t AbilityLifetimeName = 0x448;
constexpr uintptr_t AbilityDelayName = 0x450;
// UTackleAbilityExecution.
constexpr uintptr_t LineTelegraph = 0x238;     // UNiagaraComponent*
constexpr uintptr_t TackleBlocked = 0x268;     // bool aus der Disassembly: gesetzt, rechnet CalculateLineTelegraphEndPoint nichts
// UActorComponent::OwnerPrivate (ohne Reflexionsdaten), aus der Disassembly von ActivateLineTelegraph.
constexpr uintptr_t ComponentOwner = 0xA8;
constexpr uint32_t GarbageOrUnreachable = 0x30;
// UNiagaraComponent: virtuelle Funktion, mit der ExecuteTackle den Strich ausblendet (Disassembly, `0x58B33D4`).
constexpr uintptr_t LineHideVirtual = 0xAD0;
// Größe der Exe im Speicher reicht bis knapp 0xB000000; nur als Plausibilitätsgrenze für den vtable-Eintrag.
constexpr uintptr_t ImageSpan = 0x10000000;

// Ein Blob-Ball-Angriff legt rund 20 Anzeigen auf einmal an, jede mit Start und Ende.
constexpr size_t MaxQueued = 256;
// Der Host ruft CalculateLineTelegraphEndPoint jeden Frame; 20 je Sekunde reichen für die Anzeige.
constexpr ULONGLONG LineUpdateMs = 50;
// Client: ohne Nachricht so lange nach dem letzten Stand blendet er den Strich selbst aus (Verlust, Tod, Weltwechsel).
constexpr ULONGLONG LineTimeoutMs = 3000;
// Client: Kreise, die das System nicht selbst beendet, nach Delay + Lifetime + Rand ausblenden.
constexpr ULONGLONG CircleGraceMs = 1000;

using CircleFn = uintptr_t(__fastcall*)(uintptr_t Ability, uintptr_t System, const double* Location, float Delay, float Lifetime,
                                         float Size, bool AutoDestroy, uint8_t Pool, bool Attached);
using LineFn = void(__fastcall*)(uintptr_t Execution);
using EndPointFn = void(__fastcall*)(uintptr_t Execution, const double* Target, float Percentage);
using EndTackleFn = void(__fastcall*)(uintptr_t Execution, bool Cancelled);
using ExecuteTackleFn = void(__fastcall*)(uintptr_t Execution, float Damage);
CircleFn OriginalCircle = nullptr;
LineFn OriginalActivateLine = nullptr;
EndPointFn OriginalEndPoint = nullptr;
EndTackleFn OriginalEndTackle = nullptr;
ExecuteTackleFn OriginalExecuteTackle = nullptr;
using ThunkFn = void(__fastcall*)(uintptr_t Context, uintptr_t Stack, void* Result);
using SetFloatFn = void(__fastcall*)(uintptr_t Component, uint64_t Name, float Value);
using SetIntFn = void(__fastcall*)(uintptr_t Component, uint64_t Name, int32_t Value);
// Farbe als float[4], Position und Vec3 als double[3], beide als Zeiger (Disassembly der Thunks).
using SetPointerFn = void(__fastcall*)(uintptr_t Component, uint64_t Name, const void* Value);
ThunkFn OriginalSpawnAtLocation = nullptr;
ThunkFn OriginalSpawnAttached = nullptr;
using NativeSpawnFn = uintptr_t(__fastcall*)(uintptr_t Context, uintptr_t System, const void* Location, const void* Rotation,
                                             const void* Scale, bool AutoDestroy, bool AutoActivate, uint8_t Pool, bool PreCull);
NativeSpawnFn OriginalSpawnAtLocationNative = nullptr;
// Gesetzt, solange SpawnCircleTelegraph läuft: dessen Kreis verfolgt der Kreis-Hook selbst, mit den drei Startwerten.
int InCircleTelegraph = 0;
void TrackHostEffect(uintptr_t Component, const std::string& CallerClass, const std::string& System, const char* How,
                     std::vector<TelegraphParam> Initial);
SetFloatFn OriginalSetFloat = nullptr;
SetIntFn OriginalSetInt = nullptr;
SetPointerFn OriginalSetColor = nullptr;
SetPointerFn OriginalSetPosition = nullptr;
SetPointerFn OriginalSetVec3 = nullptr;

// Gemerktes Objekt, geprüft über seinen Platz im Objekt-Array und seine Klasse; freigegebener Speicher wird nie benutzt.
struct Known
{
    uintptr_t Object = 0;
    uintptr_t Class = 0;
    int32_t Index = -1;
};

Known Remember(uintptr_t Object)
{
    const int32_t Index = Memory::Read<int32_t>(Object + Offsets::UObject::InternalIndex).value_or(-1);
    const uintptr_t Class = Memory::ReadPointer(Object + Offsets::UObject::Class).value_or(0);
    if (!Class || Objects::At(Index) != Object)
        return {};
    return {Object, Class, Index};
}

bool StillThere(const Known& Entry)
{
    if (!Entry.Object || Objects::At(Entry.Index) != Entry.Object)
        return false;
    if (Memory::ReadPointer(Entry.Object + Offsets::UObject::Class).value_or(0) != Entry.Class)
        return false;
    return !(Memory::Read<uint32_t>(Entry.Object + Offsets::UObject::Flags).value_or(GarbageOrUnreachable) & GarbageOrUnreachable);
}

// FName als Text samt Nummer, der Index gilt nur je Prozess.
std::string NameText(uintptr_t Address)
{
    const auto Index = Memory::Read<int32_t>(Address);
    if (!Index || *Index <= 0)
        return {};
    const int32_t Number = Memory::Read<int32_t>(Address + 4).value_or(0);
    return Memory::NameFromIndex(*Index) + (Number > 0 ? "_" + std::to_string(Number - 1) : "");
}

// „/Game/…/NS_X.NS_X“: Paket (Outer) und Objektname.
std::string PathOf(uintptr_t Object)
{
    const uintptr_t Package = Memory::ReadPointer(Object + Offsets::UObject::Outer).value_or(0);
    const std::string Outer = Package ? Memory::NameOf(Package) : std::string{};
    const std::string Name = Memory::NameOf(Object);
    return Outer.empty() || Name.empty() ? std::string{} : Outer + "." + Name;
}

// ---- Host ----

// Nur Game Thread: die Fähigkeiten laufen dort.
std::deque<EnemyTelegraph> Queue;
struct HostLine
{
    uintptr_t Execution = 0;
    uint64_t Enemy = 0;
    ULONGLONG LastSent = 0;
};
std::array<HostLine, 32> HostLines{};
uintptr_t HostWorld = 0;

// Zähler für die Logzeile je 30 s, damit Host und Client im Test vergleichbar sind.
struct Counts
{
    unsigned Circles = 0, Lines = 0, Effects = 0, Skipped = 0;
    // Anzeigen je System (Kreise und Anzeigen aus der Bibliothek), für den Vergleich je Gegner im Test.
    std::map<std::string, unsigned> Systems;
    bool operator==(const Counts&) const = default;
};
Counts Counted, Logged;
ULONGLONG NextCountLog = 0;

// Objektname ohne Paket, für die Zählung je System.
std::string ShortName(const std::string& Path)
{
    const size_t Dot = Path.rfind('.');
    return Dot == std::string::npos ? Path : Path.substr(Dot + 1);
}

void LogCounts(const char* Side)
{
    const ULONGLONG Now = GetTickCount64();
    if (Now < NextCountLog || Counted == Logged)
        return;
    NextCountLog = Now + 30000;
    Logged = Counted;
    Core::Log::Info("Warnanzeigen: {} bisher {} Kreise, {} Sprint-Striche, {} weitere Anzeigen, {} übersprungen", Side, Counted.Circles,
                    Counted.Lines, Counted.Effects, Counted.Skipped);
    std::string Systems;
    for (const auto& [System, Count] : Counted.Systems)
        Systems += (Systems.empty() ? "" : ", ") + System + " " + std::to_string(Count);
    if (!Systems.empty())
        Core::Log::Info("Warnanzeigen: {} je System: {}", Side, Systems);
}

// Je Schlüssel eine Logzeile, statt eines gemeinsamen Zählers für alle Arten.
bool FirstTime(const std::string& Key)
{
    static std::set<std::string> Seen;
    return Seen.size() < 256 && Seen.insert(Key).second;
}

bool Publishing()
{
    return CurrentRole() == NetRole::Host;
}

void Push(EnemyTelegraph Value)
{
    if (Queue.size() >= MaxQueued)
        Queue.pop_front();
    Queue.push_back(std::move(Value));
}

HostLine* FindHostLine(uintptr_t Execution, bool Create)
{
    const uintptr_t World = CurrentWorld();
    if (World != HostWorld)
    {
        HostLines.fill({});
        HostWorld = World;
    }
    for (HostLine& Line : HostLines)
        if (Line.Execution == Execution)
            return &Line;
    if (!Create)
        return nullptr;
    // Ohne NetGUID (Gegner noch nicht repliziert) bleibt Enemy 0: gemerkt, damit nicht jeder Frame neu sucht, aber nie gemeldet.
    const uintptr_t Enemy = Memory::ReadPointer(Execution + Offsets::UObject::Outer).value_or(0);
    const uint64_t Guid = Enemy ? NetworkGuidFor(Enemy) : 0;
    HostLine* Slot = &HostLines[0];
    for (HostLine& Line : HostLines)
        if (!Line.Execution || Line.LastSent < Slot->LastSent)
            Slot = &Line;
    *Slot = {Execution, Guid, 0};
    return Slot;
}

void PushLine(TelegraphKind Kind, const HostLine& Line, const double* Target = nullptr, float Percentage = 0)
{
    if (!Line.Enemy)
        return;
    EnemyTelegraph Value;
    Value.Kind = Kind;
    Value.Enemy = Line.Enemy;
    if (Target)
    {
        Value.X = Target[0];
        Value.Y = Target[1];
        Value.Z = Target[2];
    }
    Value.Percentage = Percentage;
    Push(std::move(Value));
}

uintptr_t __fastcall CircleHook(uintptr_t Ability, uintptr_t System, const double* Location, float Delay, float Lifetime, float Size,
                                bool AutoDestroy, uint8_t Pool, bool Attached)
{
    ++InCircleTelegraph;
    const uintptr_t Component = OriginalCircle(Ability, System, Location, Delay, Lifetime, Size, AutoDestroy, Pool, Attached);
    --InCircleTelegraph;
    if (!Component || !System || !Location || !Publishing() || !Core::GameThread().IsDrainThread())
        return Component;
    // gegner-warnkreise-client: Auch Strich-Systeme (NS_LineTelegraph_Timed…) kommen hier an, und Blueprints setzen danach weitere
    // Parameter und eine Drehung. Darum verfolgt der Host die Komponente wie eine Anzeige aus der Bibliothek, mit den drei Werten,
    // die SpawnCircleTelegraph selbst setzt, als Startparametern. Die Art 1 schickt dieser Host nicht mehr.
    std::vector<TelegraphParam> Initial;
    for (const auto& [NameOffset, Value] : {std::pair{AbilitySizeName, Size}, std::pair{AbilityLifetimeName, Lifetime},
                                            std::pair{AbilityDelayName, Delay}})
        if (const std::string Name = NameText(Ability + NameOffset); !Name.empty() && std::isfinite(Value))
            Initial.push_back({TelegraphParamType::Float, Name, {Value}});
    const std::string AbilityClass = Memory::NameOf(Memory::ReadPointer(Ability + Offsets::UObject::Class).value_or(0));
    const std::string Name = Memory::NameOf(System);
    if (FirstTime("Kreis " + Name + AbilityClass))
        Core::Log::Info("Warnanzeigen: Host meldet Kreis {} ({}, {} s){}", Name, AbilityClass, Lifetime, Attached ? ", angehängt" : "");
    TrackHostEffect(Component, AbilityClass, Name, "SpawnCircleTelegraph", std::move(Initial));
    return Component;
}

void __fastcall ActivateLineHook(uintptr_t Execution)
{
    OriginalActivateLine(Execution);
    if (!Publishing())
        return;
    if (HostLine* Line = FindHostLine(Execution, true); Line && Line->Enemy)
    {
        Line->LastSent = 0;
        ++Counted.Lines;
        PushLine(TelegraphKind::LineStart, *Line);
        const std::string EnemyClass = Memory::NameOf(
            Memory::ReadPointer(Memory::ReadPointer(Execution + Offsets::UObject::Outer).value_or(0) + Offsets::UObject::Class).value_or(0));
        if (FirstTime("Strich " + EnemyClass))
            Core::Log::Info("Warnanzeigen: Host meldet Sprint-Strich von {}", EnemyClass);
    }
}

void __fastcall EndPointHook(uintptr_t Execution, const double* Target, float Percentage)
{
    OriginalEndPoint(Execution, Target, Percentage);
    if (!Target || !Publishing())
        return;
    if (!FindHostLine(Execution, false) && FirstTime("Stand ohne Start"))
        Core::Log::Info("Warnanzeigen: Host bekommt einen Strich-Stand ohne laufenden Strich (nach dem Ende oder vor dem Start)");
    HostLine* Line = FindHostLine(Execution, true);
    const ULONGLONG Now = GetTickCount64();
    if (!Line || (Now - Line->LastSent < LineUpdateMs && Percentage < 1.0f))
        return;
    Line->LastSent = Now;
    PushLine(TelegraphKind::LineUpdate, *Line, Target, Percentage);
}

void EndLine(uintptr_t Execution)
{
    if (!Publishing())
        return;
    if (HostLine* Line = FindHostLine(Execution, false))
    {
        PushLine(TelegraphKind::LineEnd, *Line);
        *Line = {};
    }
}

void __fastcall EndTackleHook(uintptr_t Execution, bool Cancelled)
{
    OriginalEndTackle(Execution, Cancelled);
    EndLine(Execution);
}

void __fastcall ExecuteTackleHook(uintptr_t Execution, float Damage)
{
    OriginalExecuteTackle(Execution, Damage);
    EndLine(Execution);
}

// ---- Host: Anzeigen aus der Niagara-Bibliothek ----

using Reflection::FieldSpec;
const FieldSpec AssetSpec{"/Script/Niagara", "NiagaraComponent", "Asset", "ObjectProperty", 8};
const FieldSpec AttachParentSpec{"/Script/Engine", "SceneComponent", "AttachParent", "ObjectProperty", 8};
const FieldSpec AttachSocketSpec{"/Script/Engine", "SceneComponent", "AttachSocketName", "NameProperty", 8};
const FieldSpec AttachChildrenSpec{"/Script/Engine", "SceneComponent", "AttachChildren", "ArrayProperty", 16};
const FieldSpec RelativeLocationSpec{"/Script/Engine", "SceneComponent", "RelativeLocation", "StructProperty", 24};
const FieldSpec RelativeRotationSpec{"/Script/Engine", "SceneComponent", "RelativeRotation", "StructProperty", 24};
const FieldSpec RootComponentSpec{"/Script/Engine", "Actor", "RootComponent", "ObjectProperty", 8};
const FieldSpec InstigatorSpec{"/Script/Engine", "Actor", "Instigator", "ObjectProperty", 8};

uintptr_t ReadObjectField(uintptr_t Object, const FieldSpec& Spec)
{
    const auto Field = Reflection::Property(Spec);
    return Field && Object ? Memory::ReadPointer(Object + Field->Offset).value_or(0) : 0;
}

bool ReadVector(uintptr_t Object, const FieldSpec& Spec, double (&Out)[3])
{
    const auto Field = Reflection::Property(Spec);
    return Field && Memory::ReadBytes(Object + Field->Offset, Out, sizeof(Out));
}

// bIsActive ist ein Bitfeld, das die Reflexion nicht liefert; darum die Blueprint-Funktion.
bool ComponentActive(uintptr_t Component)
{
    static const uintptr_t Function = Objects::FindObject("IsActive", "ActorComponent");
    if (!Function)
        return false;
    struct
    {
        bool ReturnValue;
    } Params{false};
    Objects::ProcessEvent(Component, Function, &Params);
    return Params.ReturnValue;
}

// Weltort einer Szenen-Komponente über ihre Blueprint-Funktion.
bool ComponentLocation(uintptr_t Component, double (&Out)[3], float (&Rotation)[3])
{
    static const uintptr_t GetLocation = Objects::FindObject("K2_GetComponentLocation", "SceneComponent");
    static const uintptr_t GetRotation = Objects::FindObject("K2_GetComponentRotation", "SceneComponent");
    if (!GetLocation || !GetRotation)
        return false;
    struct
    {
        double Value[3];
    } Location{}, Turn{};
    Objects::ProcessEvent(Component, GetLocation, &Location);
    Objects::ProcessEvent(Component, GetRotation, &Turn);
    for (int i = 0; i < 3; ++i)
    {
        Out[i] = Location.Value[i];
        Rotation[i] = static_cast<float>(Turn.Value[i]);
    }
    return true;
}

// FName aus Index und Nummer als Text, wie NameText.
std::string NameValueText(uint64_t Name)
{
    const int32_t Index = static_cast<int32_t>(Name & 0xFFFFFFFF);
    const int32_t Number = static_cast<int32_t>(Name >> 32);
    if (Index <= 0)
        return {};
    return Memory::NameFromIndex(Index) + (Number > 0 ? "_" + std::to_string(Number - 1) : "");
}

struct HostEffect
{
    Known Component;
    uint32_t Id = 0;
    std::string Caller;
    ULONGLONG Since = 0;
    bool Started = false, Attached = false;
    double Last[3] = {};
    float LastTurn[3] = {};
    std::vector<TelegraphParam> Params, Pending;
};
std::vector<HostEffect> HostEffects;
uintptr_t EffectWorld = 0;
uint32_t NextEffectId = 0;

// Nur Anzeigen von Gegnern: eine Angriffsfähigkeit oder ein Projektil, das nicht von einer Spielerfigur kommt.
bool EnemySource(uintptr_t Caller)
{
    if (!Caller)
        return false;
    if (Objects::IsA(Caller, "EnemyAttackAbility"))
        return true;
    if (!Objects::IsA(Caller, "Projectile"))
        return false;
    const uintptr_t Instigator = ReadObjectField(Caller, InstigatorSpec);
    return !Instigator || !Objects::IsA(Instigator, "DDCharacter");
}

void PushEffectEnd(uint32_t Id)
{
    EnemyTelegraph Value;
    Value.Kind = TelegraphKind::EffectEnd;
    Value.Id = Id;
    Push(std::move(Value));
}

// Client: Quellen (Klasse und System), deren Anzeige der Client selbst anlegt, etwa weil der Blueprint eines replizierten
// Projektils auch bei ihm läuft. Deren Meldungen des Hosts zeigt er nicht noch einmal.
std::set<std::string> LocalSources;
// Client: Quellen, deren Meldung er schon gezeigt hat, ohne dass er sie selbst anlegte.
std::set<std::string> RemoteSources;

std::string SourceKey(const std::string& Source, const std::string& System)
{
    return Source + "|" + System;
}

enum class SpawnPath
{
    AtLocation,
    Attached,
    Native
};

void NoteLibrarySpawn(uintptr_t Caller, uintptr_t Component, SpawnPath Path)
{
    if (!Component || !Core::GameThread().IsDrainThread())
        return;
    const NetRole Role = CurrentRole();
    if (Role != NetRole::Host && Role != NetRole::Client)
        return;
    const std::string System = Memory::NameOf(ReadObjectField(Component, AssetSpec));
    if (!IsLibraryTelegraph(System))
        return;
    const std::string CallerClass = Caller ? Memory::NameOf(Memory::ReadPointer(Caller + Offsets::UObject::Class).value_or(0)) : "?";
    const char* How = Path == SpawnPath::Attached ? "SpawnSystemAttached" : Path == SpawnPath::Native ? "nativem SpawnSystemAtLocation"
                                                                                                    : "SpawnSystemAtLocation";
    if (Role == NetRole::Client)
    {
        // Eigene Aufrufe der Mod beim Client laufen über ProcessEvent an der Bibliothek, alles andere legt der Client selbst an.
        if (CallerClass == "NiagaraFunctionLibrary")
            return;
        const std::string Key = SourceKey(CallerClass, System);
        if (LocalSources.insert(Key).second)
        {
            Core::Log::Info("Warnanzeigen: Client legt {} von {} selbst an, Meldungen des Hosts dazu entfallen", System, CallerClass);
            if (RemoteSources.contains(Key))
                Core::Log::Warn("Warnanzeigen: {} von {} lief beim Client schon nach Meldung des Hosts (doppelt)", System, CallerClass);
        }
        return;
    }
    // Native Fähigkeiten wie der Stampfer (ShockwaveAttackAbility) übergeben die Welt als Kontext.
    const bool WorldContext = Path == SpawnPath::Native && Caller && Objects::IsA(Caller, "World");
    if (!WorldContext && !EnemySource(Caller))
    {
        if (FirstTime("fremd " + System + CallerClass))
            Core::Log::Info("Warnanzeigen: Host lässt {} aus {} von {} aus (keine Gegnerfähigkeit, kein Gegnerprojektil)", System, How,
                            CallerClass);
        return;
    }
    TrackHostEffect(Component, CallerClass, System, How, {});
}

// Host: Komponente verfolgen; Startwerte sind Parameter, die schon vor der Rückkehr gesetzt wurden (SpawnCircleTelegraph).
void TrackHostEffect(uintptr_t Component, const std::string& CallerClass, const std::string& System, const char* How,
                     std::vector<TelegraphParam> Initial)
{
    const uintptr_t World = CurrentWorld();
    if (World != EffectWorld)
    {
        HostEffects.clear();
        EffectWorld = World;
    }
    // Aus dem Pool wiederverwendet: die alte Anzeige ist zu Ende.
    std::erase_if(HostEffects, [Component](const HostEffect& Effect) {
        if (Effect.Component.Object != Component)
            return false;
        if (Effect.Started)
            PushEffectEnd(Effect.Id);
        return true;
    });
    const Known Entry = Remember(Component);
    if (!Entry.Object || HostEffects.size() >= TelegraphEffectMax)
    {
        ++Counted.Skipped;
        return;
    }
    HostEffect Effect;
    Effect.Component = Entry;
    Effect.Id = ++NextEffectId ? NextEffectId : ++NextEffectId;
    Effect.Caller = CallerClass;
    Effect.Since = GetTickCount64();
    Effect.Params = std::move(Initial);
    HostEffects.push_back(std::move(Effect));
    if (FirstTime("Aufruf " + System + CallerClass))
        Core::Log::Info("Warnanzeigen: Host sieht {} aus {} von {}", System, How, CallerClass);
}

uintptr_t ResultComponent(const void* Result)
{
    return Result ? *static_cast<const uintptr_t*>(Result) : 0;
}

void __fastcall SpawnAtLocationHook(uintptr_t Context, uintptr_t Stack, void* Result)
{
    const uintptr_t Caller = Stack ? Memory::ReadPointer(Stack + FrameObject).value_or(0) : 0;
    OriginalSpawnAtLocation(Context, Stack, Result);
    NoteLibrarySpawn(Caller, ResultComponent(Result), SpawnPath::AtLocation);
}

void __fastcall SpawnAttachedHook(uintptr_t Context, uintptr_t Stack, void* Result)
{
    const uintptr_t Caller = Stack ? Memory::ReadPointer(Stack + FrameObject).value_or(0) : 0;
    OriginalSpawnAttached(Context, Stack, Result);
    NoteLibrarySpawn(Caller, ResultComponent(Result), SpawnPath::Attached);
}

// Native Aufrufer: als Quelle gilt der WorldContext; bei Fähigkeiten ist das die Fähigkeit selbst (Logzeile „Host sieht …“).
uintptr_t __fastcall SpawnAtLocationNativeHook(uintptr_t Context, uintptr_t System, const void* Location, const void* Rotation,
                                               const void* Scale, bool AutoDestroy, bool AutoActivate, uint8_t Pool, bool PreCull)
{
    const uintptr_t Component =
        OriginalSpawnAtLocationNative(Context, System, Location, Rotation, Scale, AutoDestroy, AutoActivate, Pool, PreCull);
    if (!InCircleTelegraph)
        NoteLibrarySpawn(Context, Component, SpawnPath::Native);
    return Component;
}

// Setter: nur für verfolgte Komponenten, sonst sofort zurück (sie laufen für jedes Niagara-System).
void NoteParam(uintptr_t Component, uint64_t Name, TelegraphParamType Type, const double* Values, unsigned Count)
{
    if (HostEffects.empty() || !Core::GameThread().IsDrainThread())
        return;
    for (HostEffect& Effect : HostEffects)
    {
        if (Effect.Component.Object != Component)
            continue;
        TelegraphParam Param;
        Param.Type = Type;
        Param.Name = NameValueText(Name);
        for (unsigned i = 0; i < Count && i < 4; ++i)
            Param.Value[i] = Values[i];
        if (!Param.Name.empty() && UpsertTelegraphParam(Effect.Params, Param, TelegraphEffectParamsMax))
            UpsertTelegraphParam(Effect.Pending, Param, TelegraphEffectParamsMax);
        return;
    }
}

void __fastcall SetFloatHook(uintptr_t Component, uint64_t Name, float Value)
{
    OriginalSetFloat(Component, Name, Value);
    const double Values[] = {Value};
    NoteParam(Component, Name, TelegraphParamType::Float, Values, 1);
}

void __fastcall SetIntHook(uintptr_t Component, uint64_t Name, int32_t Value)
{
    OriginalSetInt(Component, Name, Value);
    const double Values[] = {static_cast<double>(Value)};
    NoteParam(Component, Name, TelegraphParamType::Int, Values, 1);
}

void __fastcall SetColorHook(uintptr_t Component, uint64_t Name, const void* Value)
{
    OriginalSetColor(Component, Name, Value);
    if (!Value || HostEffects.empty())
        return;
    const float* Color = static_cast<const float*>(Value);
    const double Values[] = {Color[0], Color[1], Color[2], Color[3]};
    NoteParam(Component, Name, TelegraphParamType::Color, Values, 4);
}

void __fastcall SetPositionHook(uintptr_t Component, uint64_t Name, const void* Value)
{
    OriginalSetPosition(Component, Name, Value);
    if (Value && !HostEffects.empty())
        NoteParam(Component, Name, TelegraphParamType::Position, static_cast<const double*>(Value), 3);
}

void __fastcall SetVec3Hook(uintptr_t Component, uint64_t Name, const void* Value)
{
    OriginalSetVec3(Component, Name, Value);
    if (Value && !HostEffects.empty())
        NoteParam(Component, Name, TelegraphParamType::Vec3, static_cast<const double*>(Value), 3);
}

// Anzeige an: System, Ort oder Anhängepunkt, alle bisher gesetzten Parameter. Kann sie nicht gemeldet werden, false.
bool StartHostEffect(HostEffect& Effect)
{
    const uintptr_t Component = Effect.Component.Object;
    EnemyTelegraph Value;
    Value.Kind = TelegraphKind::EffectStart;
    Value.Id = Effect.Id;
    Value.System = PathOf(ReadObjectField(Component, AssetSpec));
    if (Value.System.empty())
        return false;
    const uintptr_t Parent = ReadObjectField(Component, AttachParentSpec);
    const uintptr_t Owner = Parent ? Memory::ReadPointer(Parent + ComponentOwner).value_or(0) : 0;
    const uint64_t Guid = Owner ? NetworkGuidFor(Owner) : 0;
    double Rotation[3] = {};
    if (Guid && ReadVector(Component, RelativeLocationSpec, Effect.Last) && ReadVector(Component, RelativeRotationSpec, Rotation))
    {
        // Angehängt: Abstand und Drehung zum Anhängepunkt, wie KeepRelativeOffset.
        Value.Attached = true;
        Value.Enemy = Guid;
        Value.Component = NameText(Parent + Offsets::UObject::Name);
        if (const auto Socket = Reflection::Property(AttachSocketSpec))
            Value.Socket = NameText(Component + Socket->Offset);
        Value.X = Effect.Last[0];
        Value.Y = Effect.Last[1];
        Value.Z = Effect.Last[2];
        Value.Pitch = static_cast<float>(Rotation[0]);
        Value.Yaw = static_cast<float>(Rotation[1]);
        Value.Roll = static_cast<float>(Rotation[2]);
    }
    else
    {
        // Frei oder an einem Actor ohne NetGUID: am Weltort.
        float Turn[3] = {};
        if (!ComponentLocation(Component, Effect.Last, Turn))
            return false;
        for (int i = 0; i < 3; ++i)
            Effect.LastTurn[i] = Turn[i];
        Value.X = Effect.Last[0];
        Value.Y = Effect.Last[1];
        Value.Z = Effect.Last[2];
        Value.Pitch = Turn[0];
        Value.Yaw = Turn[1];
        Value.Roll = Turn[2];
    }
    Value.Source = Effect.Caller;
    Value.Params = Effect.Params;
    Effect.Pending.clear();
    Effect.Started = true;
    Effect.Attached = Value.Attached;
    const std::string Short = ShortName(Value.System);
    if (FirstTime("Anzeige " + Short + Effect.Caller + (Value.Attached ? "a" : "f")))
        Core::Log::Info("Warnanzeigen: Host meldet Anzeige {} von {}{}, {} Parameter", Short, Effect.Caller,
                        Value.Attached ? " angehängt an " + Value.Component + " von " +
                                             Memory::NameOf(Memory::ReadPointer(Owner + Offsets::UObject::Class).value_or(0))
                                       : std::string(" am Weltort"),
                        Value.Params.size());
    ++Counted.Effects;
    ++Counted.Systems[Short];
    Push(std::move(Value));
    return true;
}

// Neue Parameter, bei freien Anzeigen auch ein neuer Ort.
void UpdateHostEffect(HostEffect& Effect)
{
    EnemyTelegraph Value;
    Value.Kind = TelegraphKind::EffectUpdate;
    Value.Id = Effect.Id;
    if (!Effect.Attached)
    {
        double Location[3] = {};
        float Turn[3] = {};
        if (ComponentLocation(Effect.Component.Object, Location, Turn) &&
            (TelegraphMoved(Effect.Last, Location) || TelegraphTurned(Effect.LastTurn, Turn)))
        {
            Value.Moved = true;
            Value.X = Location[0];
            Value.Y = Location[1];
            Value.Z = Location[2];
            Value.Pitch = Turn[0];
            Value.Yaw = Turn[1];
            Value.Roll = Turn[2];
            for (int i = 0; i < 3; ++i)
            {
                Effect.Last[i] = Location[i];
                Effect.LastTurn[i] = Turn[i];
            }
        }
    }
    if (!Value.Moved && Effect.Pending.empty())
        return;
    Value.Params = std::move(Effect.Pending);
    Effect.Pending.clear();
    Push(std::move(Value));
}

// Einmal je Takt vor dem Senden: neue Anzeigen melden (dann sind die Parameter desselben Frames gesetzt), geänderte nachziehen,
// beendete abmelden.
void FlushHostEffects()
{
    if (HostEffects.empty())
        return;
    if (CurrentWorld() != EffectWorld)
    {
        HostEffects.clear();
        return;
    }
    const ULONGLONG Now = GetTickCount64();
    std::erase_if(HostEffects, [Now](HostEffect& Effect) {
        const bool There = StillThere(Effect.Component);
        const bool Active = There && ComponentActive(Effect.Component.Object);
        if (!Effect.Started)
        {
            if (!There)
                return true;
            if (!Active)
                return Now - Effect.Since > TelegraphEffectStartMs;
            if (!StartHostEffect(Effect))
            {
                ++Counted.Skipped;
                return true;
            }
            return false;
        }
        if (!Active || Now - Effect.Since > TelegraphEffectMaxMs)
        {
            PushEffectEnd(Effect.Id);
            return true;
        }
        UpdateHostEffect(Effect);
        return false;
    });
}

// ---- Client ----

struct ClientState
{
    uintptr_t World = 0;
    // Gegner-NetGUID -> eigene UTackleAbilityExecution des Gegners beim Client.
    struct Line
    {
        uint64_t Enemy = 0;
        Known Execution;
        ULONGLONG LastSeen = 0;
        bool Active = false;
        // Nach „Strich aus“ bis zum nächsten Start: späte Strich-Stände schalten ihn nicht wieder ein.
        bool Ended = false;
    };
    std::vector<Line> Lines;
    struct Circle
    {
        Known Component;
        ULONGLONG Until = 0;
    };
    std::vector<Circle> Circles;
    std::unordered_map<std::string, Known> Systems;
    std::unordered_map<std::string, ULONGLONG> MissingSystems;
    std::unordered_map<std::string, uint64_t> Names;
    // Gegner-Actor -> seine UTackleAbilityExecution, aus der letzten Suche über das Objekt-Array.
    std::unordered_map<uintptr_t, Known> Tackles;
    ULONGLONG NextTackleScan = 0;
    uintptr_t TackleClass = 0;
    int Reported = 0;
    // Anzeigen aus der Niagara-Bibliothek, nach Kennung des Hosts.
    struct Effect
    {
        uint32_t Id = 0;
        Known Component;
        ULONGLONG LastSeen = 0;
    };
    std::vector<Effect> Effects;
    // Angehängte Anzeigen, deren Actor beim Client noch fehlt (Projektil frisch aus dem Pool).
    struct Waiting
    {
        EnemyTelegraph Value;
        ULONGLONG Since = 0;
    };
    std::vector<Waiting> Waits;
} C;

void ResetClient(uintptr_t World)
{
    // Die Komponenten gehören zur alten Welt und sind mit ihr verschwunden, nichts mehr anfassen.
    C.World = World;
    C.Lines.clear();
    C.Circles.clear();
    // Niagara-Systeme sind Assets und überleben den Weltwechsel; FindSystem prüft jeden Eintrag vor der Nutzung.
    C.MissingSystems.clear();
    C.Tackles.clear();
    C.NextTackleScan = 0;
    C.Effects.clear();
    C.Waits.clear();
}

uint64_t MakeName(const std::string& Text)
{
    if (Text.empty())
        return 0;
    if (const auto It = C.Names.find(Text); It != C.Names.end())
        return It->second;
    const uintptr_t Library = Objects::FindNamed("Default__KismetStringLibrary");
    static const uintptr_t Function = Objects::FindObject("Conv_StringToName", "KismetStringLibrary");
    if (!Library || !Function)
        return 0;
    struct FString
    {
        const wchar_t* Data;
        int32_t Num;
        int32_t Max;
    };
    const std::wstring Wide(Text.begin(), Text.end());
    struct
    {
        FString InString;
        uint64_t ReturnValue;
    } Params{{Wide.c_str(), static_cast<int32_t>(Wide.size() + 1), static_cast<int32_t>(Wide.size() + 1)}, 0};
    Objects::ProcessEvent(Library, Function, &Params);
    if (Params.ReturnValue)
        C.Names.emplace(Text, Params.ReturnValue);
    return Params.ReturnValue;
}

uintptr_t FindSystem(const std::string& Path, ULONGLONG Now)
{
    if (const auto It = C.Systems.find(Path); It != C.Systems.end() && StillThere(It->second))
        return It->second.Object;
    if (const auto It = C.MissingSystems.find(Path); It != C.MissingSystems.end() && Now < It->second)
        return 0;
    const size_t Dot = Path.rfind('.');
    uintptr_t System = Dot == std::string::npos ? 0 : Objects::FindObject(Path.substr(Dot + 1), Path.substr(0, Dot));
    if (!System)
        System = Objects::LoadAsset(Path);
    const Known Entry = System && Objects::IsA(System, "NiagaraSystem") ? Remember(System) : Known{};
    if (!Entry.Object)
    {
        C.MissingSystems[Path] = Now + 10000;
        Core::Log::Warn("Warnanzeigen: Niagara-System {} beim Client nicht gefunden", Path);
        return 0;
    }
    C.Systems[Path] = Entry;
    return Entry.Object;
}

void SetFloat(uintptr_t Component, const std::string& Name, float Value)
{
    static const uintptr_t Function = Objects::FindObject("SetVariableFloat", "NiagaraComponent");
    const uint64_t Key = MakeName(Name);
    if (!Function || !Key)
        return;
    struct
    {
        uint64_t Name;
        float Value;
        uint8_t Pad[4];
    } Params{Key, Value, {}};
    Objects::ProcessEvent(Component, Function, &Params);
}

void ShowCircle(const EnemyTelegraph& Value, ULONGLONG Now)
{
    static const uintptr_t Function = Objects::FindObject("SpawnSystemAtLocation", "NiagaraFunctionLibrary");
    const uintptr_t Library = Objects::FindNamed("Default__NiagaraFunctionLibrary");
    const uintptr_t System = FindSystem(Value.System, Now);
    if (!Function || !Library || !System)
    {
        ++Counted.Skipped;
        return;
    }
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
    } Params{C.World, System, {Value.X, Value.Y, Value.Z}, {0, 0, 0}, {1, 1, 1}, true, true, 0, false, {}, 0};
    static_assert(sizeof(Params) == 0x68);
    Objects::ProcessEvent(Library, Function, &Params);
    if (!Params.ReturnValue)
    {
        ++Counted.Skipped;
        return;
    }
    ++Counted.Circles;
    ++Counted.Systems[ShortName(Value.System)];
    // Reihenfolge wie beim Host: Size, Lifetime, Delay.
    SetFloat(Params.ReturnValue, Value.SizeName, Value.Size);
    SetFloat(Params.ReturnValue, Value.LifetimeName, Value.Lifetime);
    SetFloat(Params.ReturnValue, Value.DelayName, Value.Delay);
    if (const Known Entry = Remember(Params.ReturnValue); Entry.Object && C.Circles.size() < 128)
        C.Circles.push_back({Entry, Now + static_cast<ULONGLONG>((Value.Delay + Value.Lifetime) * 1000.0f) + CircleGraceMs});
    if (FirstTime("Kreis " + Value.System))
        Core::Log::Info("Warnanzeigen: Client zeigt Kreis {} ({} s)", Value.System, Value.Lifetime);
}

void Deactivate(uintptr_t Component)
{
    static const uintptr_t Function = Objects::FindObject("Deactivate", "ActorComponent");
    if (Function && Component)
        Objects::ProcessEvent(Component, Function, nullptr);
}

// Eigene UTackleAbilityExecution des Gegners beim Client: Default-Subobjekt mit dem Gegner als Outer.
Known FindExecution(uint64_t Enemy)
{
    const auto Entries = ReadNetworkObjects();
    uintptr_t Actor = 0;
    if (Entries)
        for (const NetworkObject& Entry : *Entries)
            if (Entry.Guid == Enemy)
                Actor = Entry.Object;
    if (!Actor || !Objects::IsA(Actor, "EnemyBase"))
        return {};
    const auto Cached = [Actor]() -> Known {
        const auto It = C.Tackles.find(Actor);
        if (It == C.Tackles.end() || !StillThere(It->second) ||
            Memory::ReadPointer(It->second.Object + Offsets::UObject::Outer).value_or(0) != Actor)
            return {};
        return It->second;
    };
    if (const Known Entry = Cached(); Entry.Object)
        return Entry;
    // Eine Suche über das ganze Objekt-Array kostet rund 10 ms, darum höchstens vier je Sekunde für alle Gegner zugleich.
    const ULONGLONG Now = GetTickCount64();
    if (Now < C.NextTackleScan)
        return {};
    C.NextTackleScan = Now + 250;
    if (!C.TackleClass)
        C.TackleClass = Objects::FindObject("TackleAbilityExecution", "/Script/DDSurvivors");
    if (!C.TackleClass)
        return {};
    C.Tackles.clear();
    const int32_t Count = Objects::Count();
    for (int32_t Index = 0; Index < Count; ++Index)
    {
        const uintptr_t Object = Objects::At(Index);
        if (!Object || Memory::ReadPointer(Object + Offsets::UObject::Class).value_or(0) != C.TackleClass)
            continue;
        if (const uintptr_t Outer = Memory::ReadPointer(Object + Offsets::UObject::Outer).value_or(0); Outer && C.Tackles.size() < 256)
            if (const Known Entry = Remember(Object); Entry.Object)
                C.Tackles[Outer] = Entry;
    }
    return Cached();
}

// Vorbedingungen der nativen Funktionen, sonst greifen sie ins Leere: Niagara-Komponente und Besitzer gesetzt.
bool LineReady(const Known& Execution)
{
    return StillThere(Execution) && Memory::ReadPointer(Execution.Object + LineTelegraph).value_or(0) &&
           Memory::ReadPointer(Execution.Object + ComponentOwner).value_or(0);
}

ClientState::Line* ClientLine(uint64_t Enemy, bool Create, ULONGLONG Now)
{
    for (auto& Line : C.Lines)
        if (Line.Enemy == Enemy)
            return &Line;
    if (!Create || C.Lines.size() >= 32)
        return nullptr;
    const Known Execution = FindExecution(Enemy);
    if (!Execution.Object)
    {
        if (C.Reported < 8 && ++C.Reported)
            Core::Log::Warn("Warnanzeigen: Sprint-Strich ohne Gegner oder Komponente beim Client");
        return nullptr;
    }
    C.Lines.push_back({Enemy, Execution, Now, false});
    return &C.Lines.back();
}

// Wie ExecuteTackle beim Host: virtuelle Funktion +0xAD0 der Niagara-Komponente, nur mit der Komponente als Argument. Liegt der
// Eintrag nicht in der Exe, bleibt es beim allgemeinen Deactivate.
void HideLineComponent(uintptr_t Component)
{
    const uintptr_t Table = Memory::ReadPointer(Component).value_or(0);
    const uintptr_t Function = Table ? Memory::ReadPointer(Table + LineHideVirtual).value_or(0) : 0;
    const uintptr_t Image = Memory::ImageBase();
    if (Function && Image && Function > Image && Function < Image + ImageSpan)
    {
        reinterpret_cast<void(__fastcall*)(uintptr_t)>(Function)(Component);
        return;
    }
    Deactivate(Component);
}

void HideLine(ClientState::Line& Line)
{
    if (Line.Active && StillThere(Line.Execution))
        if (const uintptr_t Component = Memory::ReadPointer(Line.Execution.Object + LineTelegraph).value_or(0))
            HideLineComponent(Component);
    Line.Active = false;
}

void ApplyLine(const EnemyTelegraph& Value, ULONGLONG Now)
{
    ClientState::Line* Line = ClientLine(Value.Enemy, Value.Kind != TelegraphKind::LineEnd, Now);
    if (!Line)
    {
        if (Value.Kind == TelegraphKind::LineStart)
            ++Counted.Skipped;
        return;
    }
    Line->LastSeen = Now;
    if (Value.Kind == TelegraphKind::LineEnd)
    {
        HideLine(*Line);
        Line->Ended = true;
        return;
    }
    // Kommt nach „aus“ noch ein Strich-Stand (CalculateLineTelegraphEndPoint nach ExecuteTackle), bleibt der Strich des Hosts aus.
    if (Value.Kind == TelegraphKind::LineStart)
        Line->Ended = false;
    else if (Line->Ended)
        return;
    if (!LineReady(Line->Execution))
    {
        if (C.Reported < 8 && ++C.Reported)
            Core::Log::Warn("Warnanzeigen: Sprint-Strich beim Client nicht vorbereitet (LineTelegraph fehlt)");
        return;
    }
    if (Value.Kind == TelegraphKind::LineStart || !Line->Active)
    {
        static const uintptr_t Activate = Objects::FindObject("ActivateLineTelegraph", "TackleAbilityExecution");
        if (!Activate)
            return;
        Objects::ProcessEvent(Line->Execution.Object, Activate, nullptr);
        Line->Active = true;
        ++Counted.Lines;
        if (C.Reported < 8 && ++C.Reported)
            Core::Log::Info("Warnanzeigen: Client zeigt Sprint-Strich");
    }
    if (Value.Kind != TelegraphKind::LineUpdate || Memory::Read<uint8_t>(Line->Execution.Object + TackleBlocked).value_or(1))
        return;
    static const uintptr_t EndPoint = Objects::FindObject("CalculateLineTelegraphEndPoint", "TackleAbilityExecution");
    if (!EndPoint)
        return;
    struct
    {
        double Target[3];
        float Percentage;
        uint8_t Pad[4];
    } Params{{Value.X, Value.Y, Value.Z}, Value.Percentage, {}};
    Objects::ProcessEvent(Line->Execution.Object, EndPoint, &Params);
}

// ---- Client: Anzeigen aus der Niagara-Bibliothek ----

uintptr_t NiagaraLibrary()
{
    static uintptr_t Library = 0;
    if (!Library)
        Library = Objects::FindNamed("Default__NiagaraFunctionLibrary");
    return Library;
}

// Komponente eines Actors nach Name, vom RootComponent über AttachChildren, höchstens 64 Komponenten.
uintptr_t FindSceneComponent(uintptr_t Actor, const std::string& Name)
{
    const uintptr_t Root = ReadObjectField(Actor, RootComponentSpec);
    const auto Children = Reflection::Property(AttachChildrenSpec);
    if (!Root || !Children)
        return 0;
    std::vector<uintptr_t> Open{Root};
    for (size_t i = 0; i < Open.size() && i < 64; ++i)
    {
        const uintptr_t Node = Open[i];
        if (NameText(Node + Offsets::UObject::Name) == Name)
            return Node;
        const uintptr_t Data = Memory::ReadPointer(Node + Children->Offset).value_or(0);
        const int32_t Num = Memory::Read<int32_t>(Node + Children->Offset + 8).value_or(0);
        for (int32_t c = 0; Data && c < Num && c < 32 && Open.size() < 64; ++c)
            if (const uintptr_t Child = Memory::ReadPointer(Data + 8 * c).value_or(0))
                Open.push_back(Child);
    }
    return 0;
}

uintptr_t ActorFor(uint64_t Guid)
{
    const auto Entries = ReadNetworkObjects();
    if (Entries)
        for (const NetworkObject& Entry : *Entries)
            if (Entry.Guid == Guid)
                return Entry.Object;
    return 0;
}

void SetEffectParam(uintptr_t Component, const TelegraphParam& Param)
{
    const uint64_t Key = MakeName(Param.Name);
    if (!Key)
        return;
    switch (Param.Type)
    {
    case TelegraphParamType::Float:
        SetFloat(Component, Param.Name, static_cast<float>(Param.Value[0]));
        return;
    case TelegraphParamType::Int:
    {
        static const uintptr_t Function = Objects::FindObject("SetVariableInt", "NiagaraComponent");
        struct
        {
            uint64_t Name;
            int32_t Value;
            uint8_t Pad[4];
        } Params{Key, static_cast<int32_t>(Param.Value[0]), {}};
        if (Function)
            Objects::ProcessEvent(Component, Function, &Params);
        return;
    }
    case TelegraphParamType::Color:
    {
        static const uintptr_t Function = Objects::FindObject("SetVariableLinearColor", "NiagaraComponent");
        struct
        {
            uint64_t Name;
            float Value[4];
        } Params{Key, {static_cast<float>(Param.Value[0]), static_cast<float>(Param.Value[1]), static_cast<float>(Param.Value[2]),
                       static_cast<float>(Param.Value[3])}};
        static_assert(sizeof(Params) == 0x18);
        if (Function)
            Objects::ProcessEvent(Component, Function, &Params);
        return;
    }
    case TelegraphParamType::Vec3:
    case TelegraphParamType::Position:
    {
        static const uintptr_t Vec3 = Objects::FindObject("SetVariableVec3", "NiagaraComponent");
        static const uintptr_t Position = Objects::FindObject("SetVariablePosition", "NiagaraComponent");
        struct
        {
            uint64_t Name;
            double Value[3];
        } Params{Key, {Param.Value[0], Param.Value[1], Param.Value[2]}};
        static_assert(sizeof(Params) == 0x20);
        if (const uintptr_t Function = Param.Type == TelegraphParamType::Vec3 ? Vec3 : Position)
            Objects::ProcessEvent(Component, Function, &Params);
        return;
    }
    }
}

// Freie Anzeige an einen neuen Ort mit neuer Drehung, wie K2_SetWorldLocation(AndRotation) im Blueprint des Hosts.
void MoveEffect(uintptr_t Component, const EnemyTelegraph& Value)
{
    static const uintptr_t Function = Objects::FindObject("K2_SetWorldLocationAndRotation", "SceneComponent");
    if (!Function)
        return;
    static const auto Location = Reflection::Parameter(Function, {"", "", "NewLocation", "StructProperty", 24});
    static const auto Rotation = Reflection::Parameter(Function, {"", "", "NewRotation", "StructProperty", 24});
    static const auto Teleport = Reflection::Parameter(Function, {"", "", "bTeleport", "BoolProperty", 1});
    if (!Location || !Rotation || !Teleport || Location->Offset + 24 > 0x200 || Rotation->Offset + 24 > 0x200 || Teleport->Offset >= 0x200)
        return;
    alignas(16) uint8_t Params[0x200] = {};
    const double Target[3] = {Value.X, Value.Y, Value.Z};
    const double Turn[3] = {Value.Pitch, Value.Yaw, Value.Roll};
    memcpy(Params + Location->Offset, Target, sizeof(Target));
    memcpy(Params + Rotation->Offset, Turn, sizeof(Turn));
    Params[Teleport->Offset] = Teleport->BoolMask ? Teleport->BoolMask : 1;
    Objects::ProcessEvent(Component, Function, Params);
}

void DeactivateEffect(uintptr_t Component)
{
    static const uintptr_t Function = Objects::FindObject("DeactivateNiagaraImmediately", "DDBlueprintHelperFunctions");
    static uintptr_t Helpers = 0;
    if (!Helpers)
        Helpers = Objects::FindNamed("Default__DDBlueprintHelperFunctions");
    if (Function && Helpers)
    {
        struct
        {
            uintptr_t Component;
        } Params{Component};
        Objects::ProcessEvent(Helpers, Function, &Params);
        return;
    }
    Deactivate(Component);
}

enum class EffectResult
{
    Shown,
    Wait,
    Failed
};

EffectResult ShowEffect(const EnemyTelegraph& Value, ULONGLONG Now, bool LastTry)
{
    const uintptr_t System = FindSystem(Value.System, Now);
    const uintptr_t Library = NiagaraLibrary();
    if (!System || !Library)
        return EffectResult::Failed;
    uintptr_t Component = 0;
    if (Value.Attached)
    {
        const uintptr_t Actor = ActorFor(Value.Enemy);
        if (!Actor)
            return LastTry ? EffectResult::Failed : EffectResult::Wait;
        uintptr_t Target = FindSceneComponent(Actor, Value.Component);
        if (!Target && !LastTry)
            return EffectResult::Wait;
        // Fehlt die Komponente auch zuletzt, nimmt der Client den RootComponent des Actors.
        if (!Target)
            Target = ReadObjectField(Actor, RootComponentSpec);
        if (!Target)
            return EffectResult::Failed;
        static const uintptr_t Attach = Objects::FindObject("SpawnSystemAttached", "NiagaraFunctionLibrary");
        if (!Attach)
            return EffectResult::Failed;
        struct
        {
            uintptr_t System;
            uintptr_t AttachTo;
            uint64_t Socket;
            double Location[3];
            double Rotation[3];
            uint8_t LocationType;
            bool AutoDestroy, AutoActivate;
            uint8_t Pool;
            bool PreCull;
            uint8_t Pad[3];
            uintptr_t ReturnValue;
        } Params{System, Target, Value.Socket.empty() ? 0 : MakeName(Value.Socket), {Value.X, Value.Y, Value.Z},
                 {Value.Pitch, Value.Yaw, Value.Roll}, 0, true, true, 0, false, {}, 0};
        static_assert(sizeof(Params) == 0x58);
        Objects::ProcessEvent(Library, Attach, &Params);
        Component = Params.ReturnValue;
    }
    else
    {
        static const uintptr_t AtLocation = Objects::FindObject("SpawnSystemAtLocation", "NiagaraFunctionLibrary");
        if (!AtLocation)
            return EffectResult::Failed;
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
        } Params{C.World, System, {Value.X, Value.Y, Value.Z}, {Value.Pitch, Value.Yaw, Value.Roll}, {1, 1, 1}, true, true, 0, false, {}, 0};
        static_assert(sizeof(Params) == 0x68);
        Objects::ProcessEvent(Library, AtLocation, &Params);
        Component = Params.ReturnValue;
    }
    if (!Component)
        return EffectResult::Failed;
    for (const auto& Param : Value.Params)
        SetEffectParam(Component, Param);
    const std::string Short = ShortName(Value.System);
    ++Counted.Effects;
    ++Counted.Systems[Short];
    if (const Known Entry = Remember(Component); Entry.Object && C.Effects.size() < TelegraphEffectMax)
        C.Effects.push_back({Value.Id, Entry, Now});
    if (FirstTime("Anzeige " + Short))
        Core::Log::Info("Warnanzeigen: Client zeigt Anzeige {}{}, {} Parameter", Short,
                        Value.Attached ? " angehängt an " + Value.Component : std::string(" am Weltort"), Value.Params.size());
    return EffectResult::Shown;
}

// Anzeige an, außer der Client legt dieselbe Quelle selbst an (in allen Messungen nie; dann ab dem zweiten Mal ohne Doppelung).
void StartEffect(const EnemyTelegraph& Value, ULONGLONG Now)
{
    const std::string Key = SourceKey(Value.Source, ShortName(Value.System));
    if (LocalSources.contains(Key))
        return;
    RemoteSources.insert(Key);
    switch (ShowEffect(Value, Now, false))
    {
    case EffectResult::Shown:
        return;
    case EffectResult::Wait:
        if (C.Waits.size() < 64)
        {
            C.Waits.push_back({Value, Now});
            return;
        }
        break;
    case EffectResult::Failed:
        break;
    }
    ++Counted.Skipped;
}

void ApplyEffect(const EnemyTelegraph& Value, ULONGLONG Now)
{
    const auto Held = std::find_if(C.Waits.begin(), C.Waits.end(), [&Value](const auto& Wait) { return Wait.Value.Id == Value.Id; });
    const auto Shown = std::find_if(C.Effects.begin(), C.Effects.end(), [&Value](const auto& Effect) { return Effect.Id == Value.Id; });
    switch (Value.Kind)
    {
    case TelegraphKind::EffectStart:
        // Dieselbe Kennung neu (Weltwechsel beim Host ohne Ende): die alte Anzeige aus.
        if (Shown != C.Effects.end())
        {
            if (StillThere(Shown->Component))
                DeactivateEffect(Shown->Component.Object);
            C.Effects.erase(Shown);
        }
        StartEffect(Value, Now);
        return;
    case TelegraphKind::EffectUpdate:
        if (Held != C.Waits.end())
        {
            for (const auto& Param : Value.Params)
                UpsertTelegraphParam(Held->Value.Params, Param, TelegraphEffectParamsMax);
            return;
        }
        if (Shown == C.Effects.end() || !StillThere(Shown->Component))
            return;
        Shown->LastSeen = Now;
        for (const auto& Param : Value.Params)
            SetEffectParam(Shown->Component.Object, Param);
        if (Value.Moved)
            MoveEffect(Shown->Component.Object, Value);
        return;
    case TelegraphKind::EffectEnd:
        if (Held != C.Waits.end())
            C.Waits.erase(Held);
        if (Shown != C.Effects.end())
        {
            if (StillThere(Shown->Component))
                DeactivateEffect(Shown->Component.Object);
            C.Effects.erase(Shown);
        }
        return;
    default:
        return;
    }
}

// Wartende Anzeigen erneut versuchen, verlorene Enden nach der Frist selbst ausblenden.
void TickClientEffects(ULONGLONG Now)
{
    std::erase_if(C.Waits, [Now](const ClientState::Waiting& Wait) {
        const bool LastTry = Now - Wait.Since > TelegraphEffectWaitMs;
        const EffectResult Result = ShowEffect(Wait.Value, Now, LastTry);
        if (Result == EffectResult::Wait)
            return false;
        if (Result == EffectResult::Failed)
        {
            ++Counted.Skipped;
            if (FirstTime("ohne Actor " + ShortName(Wait.Value.System)))
                Core::Log::Warn("Warnanzeigen: Client fand den Actor von {} nicht ({} ms gewartet)", ShortName(Wait.Value.System),
                                Now - Wait.Since);
        }
        return true;
    });
    std::erase_if(C.Effects, [Now](const ClientState::Effect& Effect) {
        if (!StillThere(Effect.Component))
            return true;
        if (Now - Effect.LastSeen < TelegraphEffectTimeoutMs)
            return false;
        DeactivateEffect(Effect.Component.Object);
        return true;
    });
}

bool CheckEnemyTelegraphs()
{
    return Code::Expect(At(SpawnCircleTelegraph), {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x70, 0x18, 0x57}, "SpawnCircleTelegraph") &&
           Code::Expect(At(ActivateLineTelegraph), {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x70}, "ActivateLineTelegraph") &&
           Code::Expect(At(CalculateLineTelegraphEndPoint), {0x40, 0x53, 0x48, 0x81, 0xEC, 0xD0, 0x00, 0x00, 0x00}, "CalculateLineTelegraphEndPoint") &&
           Code::Expect(At(EndTackle), {0x40, 0x53, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x80, 0xB9, 0x69, 0x02, 0x00, 0x00, 0x00}, "EndTackle") &&
           Code::Expect(At(ExecuteTackle), {0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x60}, "ExecuteTackle") &&
           Code::Expect(At(SpawnAtLocationThunk), {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54}, "SpawnSystemAtLocation-Thunk") &&
           Code::Expect(At(SpawnAttachedThunk), {0x48, 0x89, 0x5C, 0x24, 0x08, 0x55, 0x56, 0x57, 0x41, 0x56, 0x41, 0x57}, "SpawnSystemAttached-Thunk") &&
           Code::Expect(At(SpawnAtLocationNative), {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18, 0x55}, "SpawnSystemAtLocation") &&
           Code::Expect(At(SetFloatParameter), {0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x8B, 0xDA}, "SetVariableFloat") &&
           Code::Expect(At(SetIntParameter), {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x50}, "SetVariableInt") &&
           Code::Expect(At(SetColorParameter), {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x60}, "SetVariableLinearColor") &&
           Code::Expect(At(SetPositionParameter), {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x57}, "SetVariablePosition") &&
           Code::Expect(At(SetVec3Parameter), {0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x55, 0x56, 0x57}, "SetVariableVec3");
}

// Die Hooks melden nur beim Host. Beim Client laufen die Fähigkeiten nicht; ruft die Mod dort selbst ActivateLineTelegraph
// oder CalculateLineTelegraphEndPoint, entsteht keine Meldung.
bool ApplyEnemyTelegraphs(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(SpawnCircleTelegraph)), reinterpret_cast<void*>(&CircleHook),
                                reinterpret_cast<void**>(&OriginalCircle)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(ActivateLineTelegraph)), reinterpret_cast<void*>(&ActivateLineHook),
                                reinterpret_cast<void**>(&OriginalActivateLine)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(CalculateLineTelegraphEndPoint)), reinterpret_cast<void*>(&EndPointHook),
                                reinterpret_cast<void**>(&OriginalEndPoint)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(EndTackle)), reinterpret_cast<void*>(&EndTackleHook),
                                reinterpret_cast<void**>(&OriginalEndTackle)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(ExecuteTackle)), reinterpret_cast<void*>(&ExecuteTackleHook),
                                reinterpret_cast<void**>(&OriginalExecuteTackle)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(SpawnAtLocationThunk)), reinterpret_cast<void*>(&SpawnAtLocationHook),
                                reinterpret_cast<void**>(&OriginalSpawnAtLocation)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(SpawnAttachedThunk)), reinterpret_cast<void*>(&SpawnAttachedHook),
                                reinterpret_cast<void**>(&OriginalSpawnAttached)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(SpawnAtLocationNative)), reinterpret_cast<void*>(&SpawnAtLocationNativeHook),
                                reinterpret_cast<void**>(&OriginalSpawnAtLocationNative)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(SetFloatParameter)), reinterpret_cast<void*>(&SetFloatHook),
                                reinterpret_cast<void**>(&OriginalSetFloat)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(SetIntParameter)), reinterpret_cast<void*>(&SetIntHook),
                                reinterpret_cast<void**>(&OriginalSetInt)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(SetColorParameter)), reinterpret_cast<void*>(&SetColorHook),
                                reinterpret_cast<void**>(&OriginalSetColor)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(SetPositionParameter)), reinterpret_cast<void*>(&SetPositionHook),
                                reinterpret_cast<void**>(&OriginalSetPosition)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(SetVec3Parameter)), reinterpret_cast<void*>(&SetVec3Hook),
                                reinterpret_cast<void**>(&OriginalSetVec3));
}

// Je Patch die benutzten Adressen der Signaturtabelle, erzeugt von tools/patch_signatures.py sites.
constexpr uintptr_t EnemyTelegraphsSites[] = {SpawnCircleTelegraph, ActivateLineTelegraph, CalculateLineTelegraphEndPoint, EndTackle, ExecuteTackle,
                                              SpawnAtLocationThunk, SpawnAttachedThunk, SpawnAtLocationNative, SetFloatParameter, SetIntParameter, SetColorParameter,
                                              SetPositionParameter, SetVec3Parameter};
const Patch List[] = {
    {"Warnanzeigen der Gegner beim Client", &CheckEnemyTelegraphs, &ApplyEnemyTelegraphs, EnemyTelegraphsSites},
};
}

std::span<const Patch> EnemyTelegraphPatches()
{
    return List;
}

// Client: Striche ohne Nachricht und abgelaufene Kreise ausblenden, Weltwechsel vergisst alles. Host: nichts.
void TickEnemyTelegraphs(NetRole Role)
{
    if (Role != NetRole::Host)
        HostEffects.clear();
    if (Role != NetRole::Client)
    {
        if (!C.Lines.empty() || !C.Circles.empty() || !C.Effects.empty() || !C.Waits.empty())
            ResetClient(0);
        if (Role == NetRole::Host)
            LogCounts("Host meldete");
        return;
    }
    LogCounts("Client zeigte");
    const uintptr_t World = CurrentWorld();
    if (World != C.World)
        ResetClient(World);
    const ULONGLONG Now = GetTickCount64();
    std::erase_if(C.Lines, [Now](ClientState::Line& Line) {
        if (!StillThere(Line.Execution))
            return true;
        if (Line.Active && Now - Line.LastSeen > LineTimeoutMs)
            HideLine(Line);
        return false;
    });
    std::erase_if(C.Circles, [Now](const ClientState::Circle& Circle) {
        if (!StillThere(Circle.Component))
            return true;
        if (Now < Circle.Until)
            return false;
        Deactivate(Circle.Component.Object);
        return true;
    });
    TickClientEffects(Now);
}
}

namespace Game
{
std::vector<EnemyTelegraph> TakeEnemyTelegraphs()
{
    if (Patches::Publishing())
        Patches::FlushHostEffects();
    std::vector<EnemyTelegraph> Result(Patches::Queue.begin(), Patches::Queue.end());
    Patches::Queue.clear();
    return Result;
}

void ReceiveEnemyTelegraph(const EnemyTelegraph& Value)
{
    // Kommt eine Anzeige während des Weltwechsels oder vor der Client-Rolle an, zählt sie als übersprungen.
    const uintptr_t World = Patches::CurrentWorld();
    if (Patches::CurrentRole() != NetRole::Client || !World)
    {
        ++Patches::Counted.Skipped;
        return;
    }
    if (World != Patches::C.World)
        Patches::ResetClient(World);
    const ULONGLONG Now = GetTickCount64();
    if (Value.Kind == TelegraphKind::Circle)
        Patches::ShowCircle(Value, Now);
    else if (Value.Kind >= TelegraphKind::EffectStart)
        Patches::ApplyEffect(Value, Now);
    else
        Patches::ApplyLine(Value, Now);
}
}
