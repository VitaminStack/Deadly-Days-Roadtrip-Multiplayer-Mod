#include <doctest.h>

#include "Game/DevPolicy.h"

using Game::DevAction;
namespace DevPolicy = Game::DevPolicy;

TEST_CASE("Dev threat buttons step by five and never go below zero")
{
    CHECK(DevPolicy::NextThreatLevel(10, true) == 15);
    CHECK(DevPolicy::NextThreatLevel(10, false) == 5);
    CHECK(DevPolicy::NextThreatLevel(3, false) == 0);
    CHECK(DevPolicy::NextThreatLevel(-1, true) == 5);
    CHECK(DevPolicy::NextThreatLevel(-1, false) == 0);
    CHECK(DevPolicy::NextThreatLevel(DevPolicy::MaxThreat, true) == DevPolicy::MaxThreat);
}

TEST_CASE("Dev threat actions run only on the host")
{
    CHECK(DevPolicy::HostOnly(DevAction::ThreatUp));
    CHECK(DevPolicy::HostOnly(DevAction::ThreatDown));
    CHECK_FALSE(DevPolicy::HostOnly(DevAction::ToggleGodmode));
    CHECK_FALSE(DevPolicy::HostOnly(DevAction::SpawnZombies));
}

TEST_CASE("Dev godmode mark follows own toggles and resets with a new figure")
{
    DevPolicy::GodmodeMark Mark;
    Mark.Toggle();
    CHECK_FALSE(Mark.On); // ohne Figur nichts zu schalten
    Mark.Observe(0x1000);
    Mark.Toggle();
    CHECK(Mark.On);
    Mark.Observe(0x1000);
    CHECK(Mark.On);
    Mark.Toggle();
    CHECK_FALSE(Mark.On);
    Mark.Toggle();
    Mark.Observe(0x2000); // Reise: neue Figur ohne Unverwundbarkeit
    CHECK_FALSE(Mark.On);
    Mark.Observe(0);
    CHECK_FALSE(Mark.On);
}
