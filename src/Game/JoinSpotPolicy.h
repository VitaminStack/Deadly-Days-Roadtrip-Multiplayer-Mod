#pragma once

#include <cmath>
#include <cstdint>
#include <numbers>

// hotjoin-spawn-host: Tritt ein Client einer laufenden Mission bei (Hot Join oder Wiederbeitritt), setzt der Host dessen Figur neben
// die eigene statt an den Bus. Der Host erkennt den Beitritt an der Registrierung eines Remote-Controllers nach seiner Karte, sucht
// neben seiner Figur einen freien Platz mit Boden und schickt ihn (0x404). Der Client lässt die Freiräumung an seinem Bus aus und
// setzt seine Figur nach seiner Kartenerzeugung dorthin. Regeln ohne Spiel, getestet in tests/GameTests.
namespace Game::Patches
{
// Bei Reise und Missionsstart registriert der Host die Controller vor seiner Karte (Host-Log 01.12.2026: 30 bis 60 ms davor). Erst
// eine Registrierung so lange nach der Karte gilt als Beitritt in die laufende Mission.
constexpr uint64_t JoinAfterMapMs = 3000;

inline bool HotJoinRegistration(bool Remote, bool MapPublished, uint64_t SinceMapMs)
{
    return Remote && MapPublished && SinceMapMs >= JoinAfterMapMs;
}

constexpr double JoinRingRadius = 220; // Abstand der Plätze zur Host-Figur, Kapselradius der Figur rund 40
constexpr int JoinRingCandidates = 8;  // Plätze im Kreis um die Host-Figur, der erste mit Boden gilt

struct JoinPoint
{
    double X = 0, Y = 0, Z = 0;
};

// Platz Index (0 bis JoinRingCandidates - 1) im Kreis um die Host-Figur, gleiche Höhe. Reihenfolge rechts, links, hinten, vorn,
// dann die Diagonalen, damit der erste freie Platz möglichst nahe an der Blickachse des Hosts liegt.
inline JoinPoint JoinCandidate(const JoinPoint& Host, int Index)
{
    constexpr int Order[JoinRingCandidates] = {2, 6, 4, 0, 1, 3, 5, 7};
    const double Angle = Order[((Index % JoinRingCandidates) + JoinRingCandidates) % JoinRingCandidates] * std::numbers::pi / 4;
    return {Host.X + JoinRingRadius * std::cos(Angle), Host.Y + JoinRingRadius * std::sin(Angle), Host.Z};
}

// Boden für einen Platz neben der Host-Figur, so wie die Bewegungskomponente ihn prüft (Sweep von 150 über der Kapselmitte nach unten).
// Der Treffer muss unter der Kapselmitte liegen: Ein Sweep, der in einer Wand beginnt, trifft schon am Start und gilt nicht.
constexpr double JoinFloorMinBelow = 20;
constexpr double JoinFloorMaxBelow = 300;

inline bool JoinFloorUsable(bool Hit, double HostZ, double ImpactZ)
{
    return Hit && ImpactZ <= HostZ - JoinFloorMinBelow && ImpactZ >= HostZ - JoinFloorMaxBelow;
}

// Host, je Beitritt: senden, bis die Client-Figur bei der Host-Figur steht oder die Zeit um ist. Vor JoinMinPendingMs zählt die
// Nähe nicht, die Figur kann zufällig am Startpunkt neben dem Host stehen.
constexpr double JoinArrivedRange = 1500;
constexpr uint64_t JoinMinPendingMs = 5000;
constexpr uint64_t JoinGiveUpMs = 180000; // Kartenerzeugung des Clients lief live 16 s, mit Pausen länger

enum class JoinStep
{
    Send,    // Platz weiter schicken, jede Sekunde neu neben der Host-Figur
    Arrived, // Client-Figur steht bei der Host-Figur
    GiveUp,  // Zeit um
};

inline JoinStep NextJoinStep(uint64_t PendingMs, bool Distance, double DistanceToHost)
{
    if (PendingMs >= JoinMinPendingMs && Distance && DistanceToHost <= JoinArrivedRange)
        return JoinStep::Arrived;
    return PendingMs >= JoinGiveUpMs ? JoinStep::GiveUp : JoinStep::Send;
}

// Client: Platz des Hosts gilt nur für die Karte, die er in dieser Welt vom Host übernommen hat, und jeder Platz nur einmal.
inline bool JoinSpotForMap(uint64_t SpotId, uint64_t SpotMapId, uint64_t UsedMapId, uint64_t AppliedSpotId)
{
    return SpotId && SpotMapId && SpotMapId == UsedMapId && SpotId != AppliedSpotId;
}
}
