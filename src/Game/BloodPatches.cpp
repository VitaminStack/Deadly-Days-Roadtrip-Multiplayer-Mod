// opt-blut, Client: Blut und Fleisch beim Tod eines Gegners. Der Host spielt sie in UEnemyDyingAbility über
// AEnemyBase::ActivateDeathVFX, die Ability läuft nur bei ihm. Der Host sendet aber für jeden Tod den nativen zuverlässigen
// Multicast DDCharacterBase.Multi_OnDie, der beim Client heute in einem leeren Blueprint-Ereignis endet. Lokal zuerst: Kommt er
// für einen Gegner an, ruft der Client dessen natives ActivateDeathVFX selbst auf. Keine Nachricht, Schaden, Tod und Drops
// bleiben beim Host. Befund: docs/archive/GAME_ANALYSIS.md#blut-beim-client-opt-blut
//
// client-treffer-blut: Blut bei Treffern. Beim Host spawnt es nur der Treffer-Override von AEnemyBase (OnDamageReceived_Server,
// läuft nur beim Host) über den nativen VFX-Spawner (Gegner, HitVfx, &HitVfxSettings, Skala). Ein Hook am Spawner markiert beim
// Host den eben gemerkten Treffer der Schadenszahl-Nachricht 0xA00 samt Skala; der Client ruft für markierte Treffer denselben
// Spawner an seiner Kopie des Gegners. Die Skala schreibt er auch in das Feld, aus dem ActivateDeathVFX die Todeseffekte
// skaliert, wie der Host. Befund: docs/faelle/client-treffer-blut.md
#include <windows.h>

#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <unordered_map>
#include <vector>

#include "Core/Hooks.h"
#include "Core/Log.h"
#include "Game/BloodAdapter.h"
#include "Game/BloodPolicy.h"
#include "Game/CodeCave.h"
#include "Game/DamageNumberAdapter.h"
#include "Game/Memory.h"
#include "Game/NetworkObjects.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchRuntime.h"
#include "Game/Reflection.h"

namespace Game::Patches
{
namespace
{
constexpr uint32_t GarbageOrUnreachable = 0x30;
constexpr size_t RecentSize = 64;

// Build 26786272.
// AEnemyBase: Partikel einer Niagara-Liste um den Gegner spawnen (rcx Gegner, rdx UNiagaraSystem*, r8 FVfxSettings*, xmm3 Skala).
// Aufrufer: ActivateDeathVFX (BloodVfx, FleshVfx) und der Treffer-Override von OnDamageReceived_Server (HitVfx).
constexpr uintptr_t VfxSpawn = 0x581ED50;
// In ActivateDeathVFX: lea rdi,[rbx+0x9E4], belegt das Feld der Effekt-Skala (kein UPROPERTY). Der Treffer-Override schreibt es
// je Treffer, ActivateDeathVFX liest es für Blut und Fleisch und setzt es danach auf 1.
constexpr uintptr_t DeathVfxScaleSite = 0x57FEA24;
constexpr uintptr_t EnemyVfxScale = 0x9E4;
constexpr Reflection::FieldSpec HitVfxSpec{"/Script/DDSurvivors", "EnemyBase", "HitVfx", "ObjectProperty", 8};
constexpr Reflection::FieldSpec HitVfxSettingsSpec{"/Script/DDSurvivors", "EnemyBase", "HitVfxSettings", "StructProperty", 0x38};
constexpr Reflection::FieldSpec BloodVfxSettingsSpec{"/Script/DDSurvivors", "EnemyBase", "BloodVfxSettings", "StructProperty", 0x38};

using VfxSpawnFn = void(__fastcall*)(uintptr_t Enemy, uintptr_t System, const void* Settings, float Scale);
VfxSpawnFn OriginalVfxSpawn = nullptr;
std::atomic<bool> SpawnHooked = false;

struct Recent
{
    uintptr_t Object = 0;
    ULONGLONG Ms = 0;
};

// Beide UFunctions gehören nativen Klassen und bleiben bis zum Spielende gültig, darum nur einmal auflösen.
std::atomic<uintptr_t> DieFunction = 0;   // DDCharacterBase.Multi_OnDie
std::atomic<uintptr_t> VfxFunction = 0;   // EnemyBase.ActivateDeathVFX
std::atomic<bool> ClientActive = false;
std::atomic<DWORD> GameThreadId = 0;
std::array<std::atomic<EnemyDeathListener>, 2> Listeners{};

// Ab hier nur Game Thread: der Beobachter prüft die Thread-Id, bevor er etwas davon anfasst.
std::array<Recent, RecentSize> RecentDeaths{};
size_t RecentNext = 0;
int PlayedThisTick = 0;
uintptr_t LastWorld = 0;
ULONGLONG NextResolve = 0;
bool Observing = false;
bool ReportedNoSlot = false;
bool ReportedFirst = false;
// Zähler für den Spieltest, alle 10 Sekunden ins Log, wenn sich etwas geändert hat.
uint64_t Seen = 0, Played = 0, Repeated = 0, Skipped = 0, Logged = 0;
ULONGLONG NextLog = 0;

// client-treffer-blut, nur Game Thread. Host: Spawner-Aufrufe je Art, Skala-Bereich der Treffer. Client: gespielt und Gründe
// fürs Auslassen.
struct HitCounters
{
    uint64_t HostHits = 0, HostDeaths = 0, HostOther = 0;                                        // Host
    uint64_t Played = 0, NoEnemy = 0, Dead = 0, NoVfx = 0, Limit = 0, Native = 0, BadScale = 0, AfterDeath = 0; // Client
    float MinScale = 0, MaxScale = 0;
    bool operator==(const HitCounters&) const = default;
} Hit, HitLogged;
ULONGLONG NextHitLog = 0;
int HitPlayedThisTick = 0;

// Testschalter DDCOOP_TEST_BLOOD_TIMING=1: je Tod und je Treffer-Blut eine Logzeile mit NetGUID und Uhrzeit (steady_clock, auf
// einem PC in beiden Prozessen dieselbe Uhr). Nur für die Messung der Verzögerung, im normalen Spiel aus.
struct TimedEvent
{
    uintptr_t Object = 0;
    const char* Event = "";
    double Ms = 0;
};
std::vector<TimedEvent> Timed;

bool EnvironmentFlag(const char* Name)
{
    char Value[4]{};
    return GetEnvironmentVariableA(Name, Value, sizeof(Value)) == 1 && Value[0] == '1';
}

bool TimingOn()
{
    static const bool On = EnvironmentFlag("DDCOOP_TEST_BLOOD_TIMING");
    return On;
}

// Gegentest: DDCOOP_HIT_BLOOD_NATIVE=1 lässt beim Client das Treffer-Blut aus wie vor client-treffer-blut.
bool HitBloodNative()
{
    static const bool Off = EnvironmentFlag("DDCOOP_HIT_BLOOD_NATIVE");
    return Off;
}

void NoteTimed(uintptr_t Object, const char* Event)
{
    if (!TimingOn() || Timed.size() >= 512)
        return;
    const auto Now = std::chrono::steady_clock::now().time_since_epoch();
    Timed.push_back({Object, Event, std::chrono::duration<double, std::milli>(Now).count()});
}

void FlushTimed(bool Client)
{
    if (Timed.empty())
        return;
    std::unordered_map<uintptr_t, uint64_t> Guids;
    if (const auto Entries = ReadNetworkObjects())
        for (const auto& Entry : *Entries)
            Guids.emplace(Entry.Object, Entry.Guid);
    for (const auto& Entry : Timed)
    {
        const auto Guid = Guids.find(Entry.Object);
        Core::Log::Info("Blutzeit: {} {} {} {:.1f}", Client ? "Client" : "Host", Entry.Event,
                        Guid == Guids.end() ? uint64_t{0} : Guid->second, Entry.Ms);
    }
    Timed.clear();
}

uintptr_t FieldOffset(const Reflection::FieldSpec& Spec)
{
    const auto Field = Reflection::Property(Spec);
    return Field ? static_cast<uintptr_t>(Field->Offset) : 0;
}

// Host: Spawner-Aufrufe zuordnen. Original zuerst, der Hook ändert nichts an den Effekten des Hosts.
void __fastcall VfxSpawnHook(uintptr_t Enemy, uintptr_t System, const void* Settings, float Scale)
{
    OriginalVfxSpawn(Enemy, System, Settings, Scale);
    if (!Enemy || CurrentRole() != NetRole::Host)
        return;
    static const uintptr_t HitSettings = FieldOffset(HitVfxSettingsSpec);
    static const uintptr_t BloodSettings = FieldOffset(BloodVfxSettingsSpec);
    const uintptr_t Where = reinterpret_cast<uintptr_t>(Settings);
    if (HitSettings && Where == Enemy + HitSettings)
    {
        ++Hit.HostHits;
        if (Hit.HostHits == 1 || Scale < Hit.MinScale)
            Hit.MinScale = Scale;
        if (Hit.HostHits == 1 || Scale > Hit.MaxScale)
            Hit.MaxScale = Scale;
        NoteHostHitBlood(Enemy, Scale);
        NoteTimed(Enemy, "Treffer-Blut");
    }
    else if (BloodSettings && Where == Enemy + BloodSettings)
    {
        ++Hit.HostDeaths;
        NoteTimed(Enemy, "Tod-Blut");
    }
    else
        ++Hit.HostOther;
}

void LogHitCounters(bool Client)
{
    const ULONGLONG Now = GetTickCount64();
    if (Now < NextHitLog || Hit == HitLogged)
        return;
    NextHitLog = Now + 10000;
    HitLogged = Hit;
    if (Client)
        Core::Log::Info("Treffer-Blut Client: gespielt {}, Ziel kein Gegner {}, Ziel weg {}, ohne HitVfx {}, Obergrenze {}, "
                        "Skala ungültig {}, Gegentest aus {}, nach Multi_OnDie {}",
                        Hit.Played, Hit.NoEnemy, Hit.Dead, Hit.NoVfx, Hit.Limit, Hit.BadScale, Hit.Native, Hit.AfterDeath);
    else
        Core::Log::Info("Treffer-Blut Host: Treffer-Spawns {} (Skala {:.2f} bis {:.2f}), Tod-Blut {}, andere Spawns {}", Hit.HostHits,
                        Hit.MinScale, Hit.MaxScale, Hit.HostDeaths, Hit.HostOther);
}

bool Alive(uintptr_t Object)
{
    const int32_t Index = Memory::Read<int32_t>(Object + Offsets::UObject::InternalIndex).value_or(-1);
    if (Objects::At(Index) != Object)
        return false;
    return !(Memory::Read<uint32_t>(Object + Offsets::UObject::Flags).value_or(GarbageOrUnreachable) & GarbageOrUnreachable);
}

// Letzte Effekte für dieses Objekt; trägt es mit Now neu ein. Wiederholt zählt, ob der Gegner in dieser Welt schon einmal starb
// (Pool), solange er im kleinen Ringpuffer steht.
ULONGLONG Remember(uintptr_t Object, ULONGLONG Now, bool& SeenBefore)
{
    SeenBefore = false;
    ULONGLONG Last = 0;
    for (auto& Entry : RecentDeaths)
        if (Entry.Object == Object)
        {
            SeenBefore = true;
            Last = Entry.Ms;
            Entry.Object = 0;
        }
    RecentDeaths[RecentNext] = Recent{Object, Now};
    RecentNext = (RecentNext + 1) % RecentSize;
    return Last;
}

// Wahr, wenn für Object eben Multi_OnDie ankam (Ringpuffer, BloodRepeatMs).
bool DiedRecently(uintptr_t Object, ULONGLONG Now)
{
    for (const auto& Entry : RecentDeaths)
        if (Entry.Object == Object)
            return BloodRecent(Entry.Ms, Now);
    return false;
}

void ObserveDeath(uintptr_t Object, uintptr_t Function, void*)
{
    // Läuft nach jedem ProcessEvent: der schnelle Weg ist ein Vergleich.
    if (!Function || Function != DieFunction.load(std::memory_order_relaxed))
        return;
    if (GetCurrentThreadId() != GameThreadId.load(std::memory_order_relaxed))
        return;
    if (!ClientActive.load(std::memory_order_relaxed))
    {
        // Host: Multi_OnDie läuft auch lokal; nur für die Messung der Verzögerung.
        if (TimingOn() && Object && Objects::IsA(Object, "EnemyBase"))
            NoteTimed(Object, "Multi_OnDie");
        return;
    }
    if (!Object || !Objects::IsA(Object, "EnemyBase"))
        return;
    NoteTimed(Object, "Multi_OnDie");
    ++Seen;
    const ULONGLONG Now = GetTickCount64();
    bool SeenBefore = false;
    const ULONGLONG Last = Remember(Object, Now, SeenBefore);
    if (SeenBefore)
        ++Repeated;
    const uintptr_t Vfx = VfxFunction.load(std::memory_order_relaxed);
    if (!Vfx || !BloodShouldPlay(true, true, Alive(Object), BloodRecent(Last, Now), PlayedThisTick))
    {
        ++Skipped;
        return;
    }
    ++PlayedThisTick;
    ++Played;
    // ActivateDeathVFX hat keine Parameter; ein genullter Puffer statt nullptr, falls ProcessEvent ihn trotzdem liest.
    alignas(16) uint8_t NoParams[16]{};
    Objects::ProcessEvent(Object, Vfx, NoParams);
    for (auto& Slot : Listeners)
        if (const EnemyDeathListener Listener = Slot.load(std::memory_order_acquire))
            Listener(Object);
    if (!ReportedFirst)
    {
        ReportedFirst = true;
        Core::Log::Info("Blut: Client spielt die nativen Tod-Effekte eines Gegners aus Multi_OnDie");
    }
}

bool ResolveFunctions(ULONGLONG Now)
{
    if (DieFunction.load(std::memory_order_relaxed))
        return true;
    if (Now < NextResolve)
        return false;
    NextResolve = Now + 5000;
    const uintptr_t Vfx = Objects::FindObject("ActivateDeathVFX", "EnemyBase");
    const uintptr_t Die = Objects::FindObject("Multi_OnDie", "DDCharacterBase");
    if (!Vfx || !Die)
        return false;
    VfxFunction.store(Vfx, std::memory_order_relaxed);
    DieFunction.store(Die, std::memory_order_relaxed);
    return true;
}

void LogCounters(ULONGLONG Now)
{
    if (Now < NextLog || Seen == Logged)
        return;
    NextLog = Now + 10000;
    Logged = Seen;
    Core::Log::Info("Blut: Client sah {} Gegnertode (Multi_OnDie), spielte {} Tod-Effekte, {} uebersprungen, {} erneut gestorben",
                    Seen, Played, Skipped, Repeated);
}
}

bool AddEnemyDeathListener(EnemyDeathListener Listener)
{
    if (!Listener)
        return false;
    for (auto& Slot : Listeners)
    {
        EnemyDeathListener Empty = nullptr;
        if (Slot.load() == Listener || Slot.compare_exchange_strong(Empty, Listener))
            return true;
    }
    return false;
}

void TickBlood(NetRole Role)
{
    GameThreadId.store(GetCurrentThreadId(), std::memory_order_relaxed);
    PlayedThisTick = 0;
    if (!Observing)
    {
        Observing = AddEventObserver(&ObserveDeath);
        if (!Observing && !ReportedNoSlot)
        {
            ReportedNoSlot = true;
            Core::Log::Warn("Blut: kein freier ProcessEvent-Beobachter, Tod-Effekte beim Client bleiben aus");
        }
    }
    HitPlayedThisTick = 0;
    const bool Client = Role == NetRole::Client;
    const ULONGLONG Now = GetTickCount64();
    if (Role == NetRole::Standalone)
        Timed.clear();
    else
    {
        FlushTimed(Client);
        LogHitCounters(Client);
    }
    // Beim Host nur für die Messung der Verzögerung (DDCOOP_TEST_BLOOD_TIMING).
    if ((Client || TimingOn()) && !ResolveFunctions(Now))
    {
        ClientActive.store(false, std::memory_order_relaxed);
        return;
    }
    ClientActive.store(Client, std::memory_order_relaxed);
    const uintptr_t World = CurrentWorld();
    if (World != LastWorld)
    {
        RecentDeaths.fill(Recent{});
        LastWorld = World;
    }
    if (Client)
        LogCounters(Now);
}

namespace
{
bool CheckHitBlood()
{
    return Code::Expect(At(VfxSpawn), {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x68, 0x10, 0x48, 0x89, 0x70, 0x18, 0x57},
                        "EnemyBase-VFX-Spawner") &&
           Code::Expect(At(DeathVfxScaleSite), {0x48, 0x8D, 0xBB, 0xE4, 0x09, 0x00, 0x00}, "Skala der Tod-Effekte (+0x9E4)");
}

bool ApplyHitBlood(Code::Writer&)
{
    const bool Ok = Core::Hooks::Install(reinterpret_cast<void*>(At(VfxSpawn)), reinterpret_cast<void*>(&VfxSpawnHook),
                                         reinterpret_cast<void**>(&OriginalVfxSpawn));
    SpawnHooked.store(Ok, std::memory_order_relaxed);
    return Ok;
}

constexpr uintptr_t HitBloodSites[] = {VfxSpawn, DeathVfxScaleSite};
const Patch List[] = {
    {"Treffer-Blut beim Client", &CheckHitBlood, &ApplyHitBlood, HitBloodSites},
};
}

Patch HitBloodPatch()
{
    return List[0];
}

std::span<const uintptr_t> HitBloodTickOptionalSites()
{
    return HitBloodSites;
}
}

namespace Game
{
void PlayHitBlood(uintptr_t Enemy, float Scale)
{
    using namespace Patches;
    if (!SpawnHooked.load(std::memory_order_relaxed) || !OriginalVfxSpawn)
        return;
    if (HitBloodNative())
    {
        ++Hit.Native;
        return;
    }
    if (!HitBloodScaleValid(Scale))
    {
        ++Hit.BadScale;
        return;
    }
    if (!Enemy)
    {
        ++Hit.Dead; // Ziel beim Client unbekannt oder schon abgebaut
        return;
    }
    static const uintptr_t HitVfx = FieldOffset(HitVfxSpec);
    static const uintptr_t HitSettings = FieldOffset(HitVfxSettingsSpec);
    const bool IsEnemy = Enemy && Objects::IsA(Enemy, "EnemyBase");
    const bool Living = IsEnemy && Alive(Enemy);
    const uintptr_t System = Living && HitVfx ? Memory::ReadPointer(Enemy + HitVfx).value_or(0) : 0;
    if (!HitBloodShouldPlay(CurrentRole() == NetRole::Client, true, IsEnemy, Living, System && HitSettings, HitPlayedThisTick))
    {
        if (!IsEnemy)
            ++Hit.NoEnemy;
        else if (!Living)
            ++Hit.Dead;
        else if (!System || !HitSettings)
            ++Hit.NoVfx;
        else
            ++Hit.Limit;
        return;
    }
    ++HitPlayedThisTick;
    ++Hit.Played;
    // Wie der Treffer-Override des Hosts: die Skala ins Feld, aus dem auch ActivateDeathVFX liest, dann der Spawner. Der tödliche
    // Treffer kommt beim Client nach Multi_OnDie an (0xA00 ist langsamer); dann ist das Feld schon gelesen und zurückgesetzt, ein
    // Schreiben bliebe am gepoolten Gegner bis zu seinem nächsten Leben hängen.
    if (DiedRecently(Enemy, GetTickCount64()))
        ++Hit.AfterDeath;
    else
        Memory::WriteBytes(Enemy + EnemyVfxScale, &Scale, sizeof(Scale));
    OriginalVfxSpawn(Enemy, System, reinterpret_cast<const void*>(Enemy + HitSettings), Scale);
    NoteTimed(Enemy, "Treffer-Blut");
}
}
