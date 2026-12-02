#include <doctest.h>

#include <cmath>
#include <set>

#include "Game/JoinSpotPolicy.h"

using namespace Game::Patches;

TEST_CASE("Beitritt: nur eine Registrierung eines Remote-Controllers lange nach der eigenen Karte gilt")
{
    // Reise und Missionsstart: Registrierung vor der Karte (Host-Log 01.12.2026), also ohne Karte dieser Welt.
    CHECK_FALSE(HotJoinRegistration(true, false, 0));
    // Kurz nach der Karte noch nicht, etwa eine Registrierung im selben Ladeablauf.
    CHECK_FALSE(HotJoinRegistration(true, true, JoinAfterMapMs - 1));
    CHECK(HotJoinRegistration(true, true, JoinAfterMapMs));
    CHECK(HotJoinRegistration(true, true, 20 * 60 * 1000)); // Hot Join nach 20 Minuten Mission
    // Lokaler Controller des Hosts nie.
    CHECK_FALSE(HotJoinRegistration(false, true, 20 * 60 * 1000));
}

TEST_CASE("Beitritt: Plätze liegen im Kreis um die Host-Figur, jeder einmal, auf ihrer Höhe")
{
    const JoinPoint Host{3809, 6865, 90};
    std::set<std::pair<long, long>> Seen;
    for (int Index = 0; Index < JoinRingCandidates; ++Index)
    {
        const JoinPoint C = JoinCandidate(Host, Index);
        CHECK(std::hypot(C.X - Host.X, C.Y - Host.Y) == doctest::Approx(JoinRingRadius));
        CHECK(C.Z == Host.Z);
        Seen.insert({std::lround(C.X), std::lround(C.Y)});
    }
    CHECK(Seen.size() == static_cast<size_t>(JoinRingCandidates));
    // Außerhalb des Bereichs wiederholt sich der Kreis statt ins Leere zu greifen.
    CHECK(JoinCandidate(Host, JoinRingCandidates).X == doctest::Approx(JoinCandidate(Host, 0).X));
    CHECK(JoinCandidate(Host, -1).Y == doctest::Approx(JoinCandidate(Host, JoinRingCandidates - 1).Y));
}

TEST_CASE("Beitritt: Boden zählt nur unter der Kapselmitte des Hosts, nicht in einer Wand und nicht auf einer tieferen Ebene")
{
    // Host-Figur steht mit der Kapselmitte bei Z 90, ihr Boden bei Z 0.
    CHECK(JoinFloorUsable(true, 90, 0));
    CHECK(JoinFloorUsable(true, 90, 90 - JoinFloorMaxBelow));
    CHECK_FALSE(JoinFloorUsable(false, 90, 0));
    // Sweep beginnt in einer Wand und trifft gleich am Start, 150 über der Kapselmitte.
    CHECK_FALSE(JoinFloorUsable(true, 90, 240));
    CHECK_FALSE(JoinFloorUsable(true, 90, 90 - JoinFloorMinBelow + 1));
    // Kante: unter dem Platz geht es tief hinunter.
    CHECK_FALSE(JoinFloorUsable(true, 90, 89 - JoinFloorMaxBelow));
}

TEST_CASE("Beitritt: Host schickt den Platz, bis die Client-Figur bei ihm steht oder die Zeit um ist")
{
    CHECK(NextJoinStep(0, false, 0) == JoinStep::Send);
    // Am Startpunkt zufällig neben dem Host: zu früh, weiter senden.
    CHECK(NextJoinStep(JoinMinPendingMs - 1, true, 100) == JoinStep::Send);
    CHECK(NextJoinStep(JoinMinPendingMs, true, JoinArrivedRange) == JoinStep::Arrived);
    // Live 02.12.2026: Client-Figur am eigenen Bus, 23 km vom Host.
    CHECK(NextJoinStep(16000, true, 23000) == JoinStep::Send);
    CHECK(NextJoinStep(JoinGiveUpMs, true, 23000) == JoinStep::GiveUp);
    CHECK(NextJoinStep(JoinGiveUpMs, false, 0) == JoinStep::GiveUp);
}

TEST_CASE("Beitritt: Client nimmt einen Platz nur für die Karte dieser Welt und jeden nur einmal")
{
    CHECK(JoinSpotForMap(7, 100, 100, 0));
    CHECK_FALSE(JoinSpotForMap(7, 100, 100, 7));    // schon angewandt
    CHECK(JoinSpotForMap(8, 100, 100, 7));          // Wiederbeitritt in dieselbe Mission: neuer Platz
    CHECK_FALSE(JoinSpotForMap(7, 100, 200, 0));    // nach der Reise: andere Karte
    CHECK_FALSE(JoinSpotForMap(7, 100, 0, 0));      // Karte des Hosts in dieser Welt noch nicht übernommen
    CHECK_FALSE(JoinSpotForMap(0, 100, 100, 0));
}
