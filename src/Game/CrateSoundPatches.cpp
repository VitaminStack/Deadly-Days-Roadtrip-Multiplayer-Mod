// opt-dash-aufprall, Client: Bruchton der Power-up-Kiste. BP_PowerUpCrate_C erzeugt in BeginPlay seine zerstörbare Kiste
// BP_ChaosDestructable_PowerUp_C und merkt sie in DestructablePowerUp. Beim Client unterdrückt die Mod diese lokale Kopie, weil
// dieselbe vom Host repliziert ankommt (ClientPatches.cpp), die Referenz bleibt dort leer. Trifft eine Figur die Kiste, bucht der Host
// Schaden und Beute und spielt den Ton; der zuverlässige Multicast ShowEffect kommt beim Client an, sein Punktschaden auf die
// leere Referenz bewirkt nichts: kein Bruch, kein Ton. Lokal zuerst: Der Client spielt bei jedem empfangenen ShowEffect den
// BreakSoundEvent der zerstörbaren Kiste einmal am Ort der Kiste, wie der Graph des Hosts (PlayEventAtLocation am Kistenort). Keine
// Nachricht, kein neuer Hook; Schaden, Beute und Bruch bleiben beim Host. Befund: docs/faelle/opt-dash-aufprall.md
#include <windows.h>

#include <array>
#include <atomic>
#include <string>

#include "Core/Log.h"
#include "Game/FmodSound.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchPolicy.h"
#include "Game/PatchRuntime.h"
#include "Game/Reflection.h"

namespace Game::Patches
{
namespace
{
constexpr const char* CrateClass = "BP_PowerUpCrate_C";
constexpr const char* DestructibleDefaults = "Default__BP_ChaosDestructable_PowerUp_C";
constexpr size_t MaxRecent = 8;
constexpr int MaxLogged = 20;

struct Recent
{
    uintptr_t Crate = 0;
    ULONGLONG At = 0;
};

// Alles nur auf dem Game Thread: ProcessEvent und Patches::Tick laufen dort.
std::atomic<uintptr_t> ShowEffectFunction = 0;
Objects::Ref SoundEvent; // UFMODEvent aus dem Klassen-Defaultobjekt der zerstörbaren Kiste
std::array<Recent, MaxRecent> Played{};
size_t PlayedNext = 0;
uintptr_t LastWorld = 0;
ULONGLONG NextResolve = 0;
// Fehlt die Kiste auf einer Karte, wird die Suche (rund 10 ms) immer seltener, höchstens alle 60 s.
ULONGLONG RetryMs = 2000;
bool Observing = false;
int Logged = 0;

void ForgetAll()
{
    ShowEffectFunction.store(0, std::memory_order_relaxed);
    SoundEvent = {};
    Played = {};
    NextResolve = 0;
    RetryMs = 2000;
}

bool Repeated(uintptr_t Crate, ULONGLONG Now)
{
    for (const Recent& Entry : Played)
        if (CrateBreakSoundRepeated(Entry.Crate == Crate, Now - Entry.At))
            return true;
    return false;
}

void ObserveShowEffect(uintptr_t Object, uintptr_t Function, void*)
{
    if (!Function || Function != ShowEffectFunction.load(std::memory_order_relaxed) || !Object)
        return;
    if (!CrateBreakSoundLocal(CurrentRole()))
        return;
    const ULONGLONG Now = GetTickCount64();
    if (Repeated(Object, Now))
        return;
    Played[PlayedNext] = {Object, Now};
    PlayedNext = (PlayedNext + 1) % MaxRecent;
    const bool Done = Objects::IsLive(SoundEvent) && FmodSound::PlayAtActor(Object, SoundEvent.Object);
    if (Logged < MaxLogged && ++Logged)
        Core::Log::Info("Kiste: Client spielt den Bruchton einer Power-up-Kiste lokal ({}){}", Done ? Memory::NameOf(SoundEvent.Object) : std::string("kein Ton"),
                        Logged == MaxLogged ? ", weitere ohne Log" : "");
}

// Kiste und zerstörbare Kiste werden mit der Karte geladen, ihre UFunction gilt nur für diese Welt.
void Resolve(uintptr_t World, ULONGLONG Now)
{
    if (ShowEffectFunction.load(std::memory_order_relaxed) || Now < NextResolve)
        return;
    NextResolve = Now + RetryMs;
    // Die Kisten gibt es nur in Missionen, sonst nicht das Objekt-Array durchsuchen.
    const uintptr_t State = Memory::ReadPointer(World + Offsets::UWorld::GameState).value_or(0);
    if (!State || !Objects::IsA(State, "DDMissionGameState"))
        return;
    const auto BreakSound =
        Reflection::Property({"/Script/DDSurvivors", "ChaosDestructibleActor", "BreakSoundEvent", "ObjectProperty", 8});
    const uintptr_t Show = Objects::FindObject("ShowEffect", CrateClass);
    const uintptr_t Defaults = Objects::FindNamed(DestructibleDefaults);
    if (!BreakSound || !Show || !Defaults)
    {
        RetryMs = RetryMs < 30000 ? RetryMs * 2 : 60000;
        return;
    }
    const uintptr_t Event = Memory::ReadPointer(Defaults + BreakSound->Offset).value_or(0);
    if (!Event)
        return;
    SoundEvent = Objects::RefTo(Event);
    ShowEffectFunction.store(Show, std::memory_order_relaxed);
    Core::Log::Info("Kiste: Client spielt den Bruchton der Power-up-Kisten selbst ({})", Memory::NameOf(Event));
}
}

void TickCrateSound(NetRole Role)
{
    if (!Observing)
        Observing = AddEventObserver(&ObserveShowEffect);
    if (!CrateBreakSoundLocal(Role))
    {
        if (ShowEffectFunction.load(std::memory_order_relaxed))
            ForgetAll();
        return;
    }
    const uintptr_t World = CurrentWorld();
    if (World != LastWorld)
    {
        ForgetAll();
        LastWorld = World;
    }
    if (World)
        Resolve(World, GetTickCount64());
}
}
