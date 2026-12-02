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
    CHECK_FALSE(DevPolicy::HostOnly(DevAction::ToggleAirdropPickup));
}

TEST_CASE("Dev godmode mark follows own toggles and resets with a new figure")
{
    DevPolicy::ToggleMark Mark;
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

TEST_CASE("Dev airdrop pickup block holds per figure and ends with a new figure at the same address")
{
    DevPolicy::BlockedPawns Blocked;
    CHECK_FALSE(Blocked.Toggle(0, 7)); // ohne Figur nichts zu sperren
    CHECK_FALSE(Blocked.Toggle(0x1000, 0));
    CHECK(Blocked.Toggle(0x1000, 7));
    CHECK(Blocked.Contains(0x1000, 7));
    CHECK_FALSE(Blocked.Contains(0x2000, 9)); // andere Figur nimmt weiter auf
    CHECK(Blocked.Toggle(0x2000, 9));
    CHECK_FALSE(Blocked.Toggle(0x1000, 7));
    CHECK_FALSE(Blocked.Contains(0x1000, 7));
    CHECK(Blocked.Contains(0x2000, 9));
    CHECK_FALSE(Blocked.Contains(0x2000, 10)); // Reise: neue Figur an derselben Adresse
    CHECK(Blocked.Toggle(0x2000, 10)); // ersetzt den alten Eintrag
    CHECK(Blocked.Entries.size() == 1);
    CHECK_FALSE(Blocked.Contains(0, 0));
}

TEST_CASE("Dev stat actions map to a stat and a direction")
{
    CHECK_FALSE(DevPolicy::StatOf(DevAction::ToggleAirdropPickup));
    const auto First = DevPolicy::StatOf(DevAction::FireRateUp);
    REQUIRE(First);
    CHECK(First->Which == DevPolicy::Stat::FireRate);
    CHECK(First->Up);
    const auto Projectiles = DevPolicy::StatOf(DevAction::ProjectilesDown);
    REQUIRE(Projectiles);
    CHECK(Projectiles->Which == DevPolicy::Stat::Projectiles);
    CHECK_FALSE(Projectiles->Up);
    const auto Last = DevPolicy::StatOf(DevAction::LootRadiusDown);
    REQUIRE(Last);
    CHECK(Last->Which == DevPolicy::Stat::LootRadius);
    CHECK_FALSE(DevPolicy::StatOf(static_cast<DevAction>(19)));
}

TEST_CASE("Dev stat values double or halve within bounds")
{
    CHECK(DevPolicy::NextStatValue(1.f, true) == 2.f);
    CHECK(DevPolicy::NextStatValue(450.f, false) == 225.f);
    CHECK_FALSE(DevPolicy::NextStatValue(0.f, true));
    CHECK_FALSE(DevPolicy::NextStatValue(DevPolicy::MinStatFactor, false));
    CHECK_FALSE(DevPolicy::NextStatValue(DevPolicy::MaxStatValue, true));
    CHECK(DevPolicy::NextProjectileCount(1, true) == 2);
    CHECK_FALSE(DevPolicy::NextProjectileCount(1, false));
    CHECK_FALSE(DevPolicy::NextProjectileCount(DevPolicy::MaxProjectiles, true));
    CHECK_FALSE(DevPolicy::NextProjectileCount(0, true));
}

TEST_CASE("Dev stats text marks unreadable values")
{
    CHECK(DevPolicy::StatsText(2.f, 1.f, std::nullopt, 0.5f, 450.f) ==
          "Fire rate x2, damage x1, projectiles ?, XP x0.5, loot radius 450");
}
