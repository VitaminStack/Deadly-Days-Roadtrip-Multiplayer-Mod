#include <doctest.h>

#include "Game/NetRatePolicy.h"

using Game::NetRole;
namespace NetRate = Game::NetRate;

TEST_CASE("Net rate is raised only by the host")
{
    CHECK(NetRate::Target(NetRole::Host, std::nullopt) == NetRate::CoopBytesPerSecond);
    CHECK_FALSE(NetRate::Target(NetRole::Client, std::nullopt));
    CHECK_FALSE(NetRate::Target(NetRole::Standalone, std::nullopt));
}

TEST_CASE("Net rate test switch: 0 keeps the engine values, a positive value replaces the coop rate")
{
    CHECK_FALSE(NetRate::Target(NetRole::Host, 0));
    CHECK(NetRate::Target(NetRole::Host, 250000) == 250000);
    CHECK_FALSE(NetRate::Target(NetRole::Client, 250000));
    CHECK(NetRate::Target(NetRole::Host, -5) == NetRate::CoopBytesPerSecond);
}

TEST_CASE("Coop rate lies above the engine default of 100000 bytes per second")
{
    CHECK(NetRate::CoopBytesPerSecond > 100000);
}
