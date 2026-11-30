// opt-gegner-spawnverzug, Host: Netzrate je Client anheben. Unter Last ist die Verbindung mit dem Unreal-Standard von
// 100000 B/s gesättigt; neue Gegner erscheinen beim Client Sekunden später, Ortsupdates kommen alle 4 bis 5 s. Native
// Replikation bleibt, nur ihr Budget wächst: MaxClientRate und MaxInternetClientRate des NetDrivers begrenzen, was ein Client
// aushandeln darf, CurrentNetSpeed jeder Client-Verbindung ist das Budget, nach dem der Host je Takt sendet. Eine spätere
// Aushandlung kann die Verbindung zurücksetzen, darum jede Sekunde. Keine Nachricht, kein Hook. Messung:
// docs/themen/NETZWERK.md, Abschnitt Senderate
#include <windows.h>

#include <cstdlib>
#include <optional>

#include "Core/Log.h"
#include "Game/Memory.h"
#include "Game/NetRatePolicy.h"
#include "Game/Offsets.h"
#include "Game/PatchRuntime.h"
#include "Game/Reflection.h"

namespace Game::Patches
{
namespace
{
constexpr int32_t MaxConnections = 64;

// DDCOOP_TEST_NET_RATE=<B/s>: 0 lässt die Werte der Engine stehen, ein positiver Wert ersetzt die Koop-Rate. Nur zum Messen.
std::optional<int32_t> TestRate()
{
    static const std::optional<int32_t> Rate = []() -> std::optional<int32_t>
    {
        char Value[16]{};
        const DWORD Length = GetEnvironmentVariableA("DDCOOP_TEST_NET_RATE", Value, sizeof(Value));
        if (Length == 0 || Length >= sizeof(Value))
            return std::nullopt;
        return atoi(Value);
    }();
    return Rate;
}

// Schreibt Rate an Object+Offset, wenn der Wert abweicht. Wahr bei einer Änderung.
bool Raise(uintptr_t Object, int32_t Offset, int32_t Rate)
{
    const auto Current = Memory::Read<int32_t>(Object + Offset);
    if (!Current || *Current == Rate)
        return false;
    return Memory::WriteBytes(Object + Offset, &Rate, sizeof(Rate));
}
}

void TickNetRate(NetRole Role, bool Second)
{
    if (!Second)
        return;
    const auto Rate = NetRate::Target(Role, TestRate());
    if (!Rate)
        return;
    // Reflection cacht selbst und sucht erneut, solange die Klasse fehlt.
    const auto MaxClientRate = Reflection::Property({"/Script/Engine", "NetDriver", "MaxClientRate", "IntProperty", 4});
    const auto MaxInternetClientRate = Reflection::Property({"/Script/Engine", "NetDriver", "MaxInternetClientRate", "IntProperty", 4});
    const auto CurrentNetSpeed = Reflection::Property({"/Script/Engine", "Player", "CurrentNetSpeed", "IntProperty", 4});
    if (!MaxClientRate || !MaxInternetClientRate || !CurrentNetSpeed)
        return;

    const auto World = Memory::ReadPointer(Memory::Rva(Offsets::GWorld));
    const auto Driver = World ? Memory::ReadPointer(*World + Offsets::UWorld::NetDriver) : std::nullopt;
    if (!Driver)
        return;
    int Changed = 0;
    Changed += Raise(*Driver, MaxClientRate->Offset, *Rate);
    Changed += Raise(*Driver, MaxInternetClientRate->Offset, *Rate);
    // ClientConnections ist ein TArray: Daten, dann Anzahl.
    const auto Data = Memory::ReadPointer(*Driver + Offsets::UNetDriver::ClientConnections);
    const auto Count = Memory::Read<int32_t>(*Driver + Offsets::UNetDriver::ClientConnections + 8);
    if (Data && Count && *Count > 0 && *Count <= MaxConnections)
        for (int32_t Index = 0; Index < *Count; ++Index)
            if (const auto Connection = Memory::ReadPointer(*Data + Index * sizeof(uintptr_t)))
                Changed += Raise(*Connection, CurrentNetSpeed->Offset, *Rate);
    if (Changed > 0)
        Core::Log::Info("Netzrate (Host): {} B/s je Client gesetzt, {} Felder geändert", *Rate, Changed);
}
}
