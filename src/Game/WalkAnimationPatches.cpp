// opt-laufanimation-client, Host: Laufanimation (Wackeln) der Client-Figur. Das Wackeln (UWobbleAnimationComponent) nimmt sein Tempo
// vom UPlayerAnimationVelocityProvider. Der liefert ohne Schalter das CMC-Tempo der Figur, und das bleibt beim Host für die
// Client-Figur fast 0, weil der Host ihre Position nur übernimmt (bewegung). Lokal zuerst: Der Host schaltet den nativen Modus
// „manuell“ des Providers ein, der das Tempo selbst aus der Ortsänderung misst. Befund:
// docs/archive/GAME_ANALYSIS.md#laufanimation-beim-client-opt-laufanimation-client
// opt-schuss-animation: Der native Modus misst je Bild, der Ort kommt aber nur paketweise; das Tempo springt zwischen 0 und dem
// Doppelten, die Figur zittert und wirkt doppelt. Ein Hook auf GetVelocity ersetzt für diese Provider das Ergebnis durch das Tempo
// über die letzten Ortswechsel (WalkVelocityPolicy.h). Nur Darstellung beim Host: keine Nachricht, Ort und CMC bleiben unberührt.
// Befund: docs/faelle/opt-schuss-animation.md
// beitritt-absturz-0x150, alle Rollen: Die Suche der Anim-Instanz von UPaperZDTo3DAnimationComponent läuft ohne
// PaperZDAnimationComponent nicht (PaperZdAnimInstanceLookupMayRun). Befund: docs/faelle/beitritt-absturz-0x150.md
#include <windows.h>

#include <array>
#include <chrono>
#include <cstddef>

#include "Core/Hooks.h"
#include "Core/Log.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchPolicy.h"
#include "Game/PatchRuntime.h"
#include "Game/Reflection.h"
#include "Game/WalkVelocityPolicy.h"

#ifdef DDCOOP_WITH_SDK
#pragma warning(push, 0)
#include <SDK/BP_DD_Character_classes.hpp>
#pragma warning(pop)
static_assert(offsetof(SDK::ABP_DD_Character_C, PlayerAnimationVelocityProvider) == 0x910);
static_assert(sizeof(SDK::UPlayerAnimationVelocityProvider) == 0xF8);
#endif

namespace Game::Patches
{
namespace
{
constexpr uintptr_t CharacterVelocityProvider = 0x910; // BP_DD_Character_C.PlayerAnimationVelocityProvider
constexpr uintptr_t ProviderManualTracking = 0xC0;     // bool, nativ gesetzt von SetManualTrackingActive, gelesen von GetVelocity
constexpr uintptr_t ProviderLastLocation = 0xE0;       // FVector (Doubles), Ort des Owners beim letzten Tick im manuellen Modus
// UPlayerAnimationVelocityProvider::GetVelocity(FVector* Out): manuell +0xC8, sonst Owner->GetVelocity(). Gerufen vom Wackeln,
// vom Richtungs-Mesh und vom Exec-Thunk.
constexpr uintptr_t ProviderGetVelocity = 0x58495A0;
constexpr uintptr_t PawnController = 0x2D8;
constexpr uintptr_t ActorRemoteRole = 0x60;
constexpr uint8_t RoleAutonomousProxy = 2;
constexpr uint32_t GarbageOrUnreachable = 0x30;
constexpr uint64_t LogLimit = 8;
// UPaperZDTo3DAnimationComponent: füllt den Cache PaperZDAnimInstance (+0x170) aus PaperZDAnimationComponent (+0x168), ohne
// dieses zu prüfen. Aufrufer 0x5836C40 (unter anderem aus SetDefaultPlayRate) und 0x585D900, beide prüfen danach den Cache.
constexpr uintptr_t ResolveAnimInstance = 0x5845380;
constexpr Reflection::FieldSpec PaperZdAnimationComponent{"/Script/DDSurvivors", "PaperZDTo3DAnimationComponent", "PaperZDAnimationComponent",
                                                          "ObjectProperty", 8};
using ResolveAnimInstanceFn = void(__fastcall*)(uintptr_t Component);
ResolveAnimInstanceFn OriginalResolveAnimInstance = nullptr;

uint64_t Switched = 0;

struct Smoothed
{
    uintptr_t Provider = 0;
    WalkVelocity::State Value;
};

// Provider der fremd gesteuerten Figuren beim Host, jede Sekunde vom Takt neu bestimmt. Takt und Hook laufen auf dem Game Thread.
constexpr size_t MaxSmoothed = 8;
std::array<Smoothed, MaxSmoothed> Tracked{};
size_t TrackedCount = 0;
uintptr_t TrackedWorld = 0;
bool Reported = false;

using GetVelocityFn = WalkVelocity::Vector*(__fastcall*)(uintptr_t, WalkVelocity::Vector*);
GetVelocityFn OriginalGetVelocity = nullptr;

double NowSeconds()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

WalkVelocity::Vector* __fastcall GetVelocityHook(uintptr_t Provider, WalkVelocity::Vector* Out)
{
    WalkVelocity::Vector* Result = OriginalGetVelocity(Provider, Out);
    for (size_t Index = 0; Index < TrackedCount; ++Index)
    {
        Smoothed& Entry = Tracked[Index];
        if (Entry.Provider != Provider)
            continue;
        const auto Location = Memory::Read<WalkVelocity::Vector>(Provider + ProviderLastLocation);
        if (Location && Result)
        {
            *Result = WalkVelocity::Sample(Entry.Value, NowSeconds(), *Location, {});
            if (!Reported)
            {
                Reported = true;
                Core::Log::Info("Laufanimation: Tempo der Client-Figur beim Host geglättet");
            }
        }
        break;
    }
    return Result;
}

// Nur Game Thread: Aufrufer sind Blueprint-Funktionen und Ticks der Komponente.
void __fastcall ResolveAnimInstanceHook(uintptr_t Component)
{
    static const auto Field = Reflection::Property(PaperZdAnimationComponent);
    static uint64_t Skipped = 0;
    const uintptr_t Animation = Field && Component ? Memory::Read<uintptr_t>(Component + Field->Offset).value_or(0) : 0;
    if (!PaperZdAnimInstanceLookupMayRun(Field.has_value() && Component, Animation))
    {
        if (++Skipped == 1 || Skipped % 100 == 0)
            Core::Log::Warn("Animation: Anim-Instanz ohne PaperZD-Komponente nicht gesucht ({:#x} {}), bisher {}", Component,
                            Memory::NameOf(Component), Skipped);
        return;
    }
    OriginalResolveAnimInstance(Component);
}

// Übernimmt den Zustand bekannter Provider, neue beginnen leer. Bei Kartenwechsel alles neu.
void Track(const std::array<uintptr_t, MaxSmoothed>& Providers, size_t Count, uintptr_t World)
{
    std::array<Smoothed, MaxSmoothed> Next{};
    for (size_t Index = 0; Index < Count; ++Index)
    {
        Next[Index].Provider = Providers[Index];
        if (World != TrackedWorld)
            continue;
        for (size_t Old = 0; Old < TrackedCount; ++Old)
            if (Tracked[Old].Provider == Providers[Index])
                Next[Index] = Tracked[Old];
    }
    Tracked = Next;
    TrackedCount = Count;
    TrackedWorld = World;
}

bool Alive(uintptr_t Object)
{
    return Object && !(Memory::Read<uint32_t>(Object + Offsets::UObject::Flags).value_or(GarbageOrUnreachable) & GarbageOrUnreachable);
}

// Die Figur gehört einem Client: ihr Controller ist beim Host vorhanden und auf der Gegenseite autonom.
bool RemoteControlled(uintptr_t Character)
{
    const uintptr_t Controller = Memory::ReadPointer(Character + PawnController).value_or(0);
    return Alive(Controller) && Memory::Read<uint8_t>(Controller + ActorRemoteRole).value_or(0) == RoleAutonomousProxy;
}

void SetManualTracking(uintptr_t Provider)
{
    // Native UFunction der C++-Klasse, gilt für den ganzen Prozess.
    static const uintptr_t Function = Objects::FindObject("SetManualTrackingActive", "PlayerAnimationVelocityProvider");
    if (!Function)
        return;
    struct
    {
        bool Active;
    } Params{true};
    Objects::ProcessEvent(Provider, Function, &Params);
    if (++Switched <= LogLimit)
        Core::Log::Info("Laufanimation: Tempo der Client-Figur misst der Host aus ihrem Ort ({}. Mal)", Switched);
}
}

void TickWalkAnimation(NetRole Role, bool Second)
{
    // Jede Sekunde neu aus der aktuellen Welt: keine gemerkten Zeiger, Kartenwechsel und freigegebene Figuren brauchen nichts.
    if (!Second)
        return;
    const uintptr_t World = Role == NetRole::Host ? CurrentWorld() : 0;
    const uintptr_t Level = World ? Memory::ReadPointer(World + Offsets::UWorld::PersistentLevel).value_or(0) : 0;
    std::array<uintptr_t, MaxSmoothed> Providers{};
    size_t Count = 0;
    if (Level)
    {
        Objects::ForEachLevelActor(Level, [&](uintptr_t Character)
        {
            if (!Alive(Character) || Memory::NameOf(Memory::ReadPointer(Character + Offsets::UObject::Class).value_or(0)) != "BP_DD_Character_C")
                return;
            const uintptr_t Provider = Memory::ReadPointer(Character + CharacterVelocityProvider).value_or(0);
            if (!Alive(Provider) || !Objects::IsA(Provider, "PlayerAnimationVelocityProvider"))
                return;
            const bool Remote = RemoteControlled(Character);
            const bool Manual = Memory::Read<uint8_t>(Provider + ProviderManualTracking).value_or(1) != 0;
            if (WalkAnimationNeedsManualTracking(true, Remote, Manual))
                SetManualTracking(Provider);
            if (Remote && Count < MaxSmoothed)
                Providers[Count++] = Provider;
        });
    }
    Track(Providers, Count, World);
}

namespace
{
bool CheckVelocity()
{
    return Code::Expect(At(ProviderGetVelocity), {0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x80, 0xB9, 0xC0, 0x00, 0x00, 0x00, 0x00},
                        "im Tempogeber der Laufanimation");
}

bool ApplyVelocity(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(ProviderGetVelocity)), reinterpret_cast<void*>(&GetVelocityHook),
                                reinterpret_cast<void**>(&OriginalGetVelocity));
}

bool CheckResolveAnimInstance()
{
    return Code::Expect(At(ResolveAnimInstance), {0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x83, 0xB9, 0x70, 0x01, 0x00, 0x00, 0x00},
                        "PaperZDTo3DAnimation sucht Anim-Instanz");
}

bool ApplyResolveAnimInstance(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(ResolveAnimInstance)), reinterpret_cast<void*>(&ResolveAnimInstanceHook),
                                reinterpret_cast<void**>(&OriginalResolveAnimInstance));
}

constexpr uintptr_t VelocitySites[] = {ProviderGetVelocity};
constexpr uintptr_t ResolveAnimInstanceSites[] = {ResolveAnimInstance};
const Patch List[] = {
    {"Laufanimation glättet Tempo der Client-Figur", &CheckVelocity, &ApplyVelocity, VelocitySites},
    {"Anim-Instanz ohne PaperZD-Komponente nicht suchen", &CheckResolveAnimInstance, &ApplyResolveAnimInstance, ResolveAnimInstanceSites},
};
}

std::span<const Patch> WalkAnimationPatches()
{
    return List;
}
}
