#include <doctest.h>

#include "Game/CoopScalingPolicy.h"

using namespace Game;
using namespace Game::CoopScaling;

TEST_CASE("coop-schwierigkeit: XP-Schwelle x2 ab zwei Spielern, solo unverändert")
{
    CHECK(XpFactor(1) == 1);
    CHECK(XpFactor(2) == 2);
    CHECK(XpFactor(3) == 2);
    CHECK(XpFactor(4) == 2);
    CHECK(XpFactor(0) == 1);
    CHECK(XpFactor(9) == 2);
}

TEST_CASE("coop-schwierigkeit: Spielerzahl für die native Gefahrstufe, 1 bis 4")
{
    CHECK(ThreatPlayers(0) == 1);
    CHECK(ThreatPlayers(1) == 1);
    CHECK(ThreatPlayers(3) == 3);
    CHECK(ThreatPlayers(4) == 4);
    CHECK(ThreatPlayers(7) == 4);
}

TEST_CASE("coop-schwierigkeit: Aufschlag +10 % je Spieler über zwei, gerundet")
{
    CHECK(ThreatSurcharge(26, 1) == 0);
    CHECK(ThreatSurcharge(26, 2) == 0);
    CHECK(ThreatSurcharge(26, 3) == 3);  // 2,6
    CHECK(ThreatSurcharge(26, 4) == 5);  // 5,2
    CHECK(ThreatSurcharge(25, 3) == 3);  // 2,5 rundet auf
    CHECK(ThreatSurcharge(0, 4) == 0);
    CHECK(ThreatSurcharge(-5, 4) == 0);
    CHECK(ThreatSurcharge(100, 9) == 20); // höchstens vier Spieler
}

TEST_CASE("coop-schwierigkeit: Wert an der Aufrufstelle, nur beim Host")
{
    CHECK(SharedPlayerCount(Site::Threat, NetRole::Host, 3, 1) == 3);
    CHECK(SharedPlayerCount(Site::Xp, NetRole::Host, 3, 1) == 2);
    CHECK(SharedPlayerCount(Site::Xp, NetRole::Host, 2, 1) == 2);
    // Alleine, als Client, solo oder an anderen Stellen bleibt der Wert des Spiels.
    CHECK(SharedPlayerCount(Site::Threat, NetRole::Host, 1, 1) == 1);
    CHECK(SharedPlayerCount(Site::Threat, NetRole::Client, 3, 1) == 1);
    CHECK(SharedPlayerCount(Site::Threat, NetRole::Standalone, 3, 1) == 1);
    CHECK(SharedPlayerCount(Site::None, NetRole::Host, 3, 1) == 1);
    CHECK(SharedPlayerCount(Site::Xp, NetRole::Host, 1, 2) == 2);
}

TEST_CASE("coop-schwierigkeit: Max. Gefahrenlevel bucht das Tagesmaximum")
{
    CHECK(DayEndThreat(NetRole::Host, 4, true, 6) == 6);
    CHECK(DayEndThreat(NetRole::Host, 7, true, 6) == 7);
    CHECK(DayEndThreat(NetRole::Host, 4, false, 6) == 4); // anderer Tag
    CHECK(DayEndThreat(NetRole::Client, 4, true, 6) == 4);
    CHECK(DayEndThreat(NetRole::Standalone, 4, true, 6) == 4);
}

TEST_CASE("coop-schwierigkeit: Beitritt sofort, Verlassen nach 10 s")
{
    PlayerHold Hold;
    CHECK(HeldPlayers(Hold, 1, 0) == 1);
    CHECK(HeldPlayers(Hold, 3, 1000) == 3);
    CHECK(HeldPlayers(Hold, 2, 2000) == 3);
    CHECK(HeldPlayers(Hold, 2, 11999) == 3);
    CHECK(HeldPlayers(Hold, 2, 12000) == 2);
    // Kurz weg und wieder da: kein Absinken, die Frist beginnt neu.
    CHECK(HeldPlayers(Hold, 1, 13000) == 2);
    CHECK(HeldPlayers(Hold, 2, 14000) == 2);
    CHECK(HeldPlayers(Hold, 1, 15000) == 2);
    CHECK(HeldPlayers(Hold, 1, 24999) == 2);
    CHECK(HeldPlayers(Hold, 1, 25000) == 1);
    // Zwei Abgänge nacheinander: jeder zählt 10 s nach seinem Abgang.
    CHECK(HeldPlayers(Hold, 4, 30000) == 4);
    CHECK(HeldPlayers(Hold, 3, 31000) == 4);
    CHECK(HeldPlayers(Hold, 2, 35000) == 4);
    CHECK(HeldPlayers(Hold, 2, 41000) == 3);
    CHECK(HeldPlayers(Hold, 2, 44999) == 3);
    CHECK(HeldPlayers(Hold, 2, 45000) == 2);
    CHECK(HeldPlayers(Hold, 9, 52000) == 4);
    CHECK(HeldPlayers(Hold, 0, 53000) == 4);
}
