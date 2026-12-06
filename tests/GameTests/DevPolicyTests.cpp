#include <doctest.h>

#include <limits>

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

TEST_CASE("Dev godmode mark follows own toggles and asks to re-apply it for a new figure")
{
    DevPolicy::ToggleMark Mark;
    Mark.Toggle();
    CHECK_FALSE(Mark.On); // ohne Figur nichts zu schalten
    CHECK_FALSE(Mark.Observe(0x1000));
    Mark.Toggle();
    CHECK(Mark.On);
    CHECK_FALSE(Mark.Observe(0x1000));
    CHECK(Mark.On);
    CHECK_FALSE(Mark.Observe(0)); // Weltwechsel ohne Figur: Stand bleibt
    CHECK(Mark.On);
    CHECK(Mark.Observe(0x2000)); // neue Runde: neue Figur ohne Unverwundbarkeit, erneut ausloesen
    CHECK_FALSE(Mark.On);
    Mark.Toggle();
    CHECK(Mark.On);
    Mark.Toggle();
    CHECK_FALSE(Mark.Observe(0x3000)); // aus bleibt aus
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

TEST_CASE("Dev stat values stay finite and in range")
{
    using DevPolicy::Stat;
    const auto Id = [](Stat Which) { return static_cast<uint8_t>(Which); };
    CHECK(DevPolicy::ValidStatValue(Id(Stat::FireRate), 2.5f));
    CHECK(DevPolicy::ValidStatValue(Id(Stat::CritChance), 0.f));
    CHECK_FALSE(DevPolicy::ValidStatValue(Id(Stat::Damage), -1.f));
    CHECK_FALSE(DevPolicy::ValidStatValue(Id(Stat::Damage), std::numeric_limits<float>::infinity()));
    CHECK_FALSE(DevPolicy::ValidStatValue(Id(Stat::Damage), std::numeric_limits<float>::quiet_NaN()));
    CHECK_FALSE(DevPolicy::ValidStatValue(Id(Stat::LootRadius), DevPolicy::MaxStatValue * 2));
    CHECK(DevPolicy::ValidStatValue(Id(Stat::Projectiles), 5.f));
    CHECK_FALSE(DevPolicy::ValidStatValue(Id(Stat::Projectiles), 0.f));
    CHECK_FALSE(DevPolicy::ValidStatValue(Id(Stat::Projectiles), 2.5f));
    CHECK_FALSE(DevPolicy::ValidStatValue(Id(Stat::Projectiles), 65.f));
    CHECK(DevPolicy::ValidStatValue(Id(Stat::ClipSize), 300.f));
    CHECK_FALSE(DevPolicy::ValidStatValue(Id(Stat::ClipSize), 0.f));
    CHECK(DevPolicy::ValidStatValue(Id(Stat::WeaponSlots), 0.f));
    CHECK(DevPolicy::ValidStatValue(Id(Stat::WeaponSlots), 5.f));
    CHECK_FALSE(DevPolicy::ValidStatValue(Id(Stat::WeaponSlots), 1.5f));
    CHECK_FALSE(DevPolicy::ValidStatValue(Id(Stat::WeaponSlots), 17.f));
    CHECK_FALSE(DevPolicy::ValidStatValue(DevPolicy::StatCount, 1.f));
}

TEST_CASE("Dev stat text marks unreadable values")
{
    CHECK(DevPolicy::StatText(2.f) == "2");
    CHECK(DevPolicy::StatText(0.25f) == "0.25");
    CHECK(DevPolicy::StatText(std::nullopt) == "?");
}

TEST_CASE("Dev stat health and max health need at least 1")
{
    using DevPolicy::Stat;
    const auto Id = [](Stat Which) { return static_cast<uint8_t>(Which); };
    CHECK(DevPolicy::ValidStatValue(Id(Stat::Health), 1.f));
    CHECK(DevPolicy::ValidStatValue(Id(Stat::Health), 250.5f));
    CHECK_FALSE(DevPolicy::ValidStatValue(Id(Stat::Health), 0.f));
    CHECK_FALSE(DevPolicy::ValidStatValue(Id(Stat::MaxHealth), 0.5f));
    CHECK(DevPolicy::ValidStatValue(Id(Stat::MaxHealth), 1000.f));
    CHECK_FALSE(DevPolicy::ValidStatValue(Id(Stat::MaxHealth), DevPolicy::MaxStatValue * 2));
}

TEST_CASE("Dev revive heals by the figure's revival share, a missing share means full health")
{
    CHECK(DevPolicy::ReviveShare(0.f) == 1.f);
    CHECK(DevPolicy::ReviveShare(-0.5f) == 1.f);
    CHECK(DevPolicy::ReviveShare(std::numeric_limits<float>::quiet_NaN()) == 1.f);
    CHECK(DevPolicy::ReviveShare(std::numeric_limits<float>::infinity()) == 1.f);
    CHECK(DevPolicy::ReviveShare(2.f) == 1.f);
    CHECK(DevPolicy::ReviveShare(0.5f) == 0.5f);
    CHECK(DevPolicy::ReviveShare(1.f) == 1.f);
}

TEST_CASE("Dev revive reports success only with live health and a cleared downed state")
{
    CHECK(DevPolicy::ReviveSucceeded(100.f, false));
    CHECK_FALSE(DevPolicy::ReviveSucceeded(100.f, true));
    CHECK_FALSE(DevPolicy::ReviveSucceeded(100.f, std::nullopt));
    CHECK_FALSE(DevPolicy::ReviveSucceeded(0.f, false));
    CHECK_FALSE(DevPolicy::ReviveSucceeded(std::nullopt, false));
    CHECK_FALSE(DevPolicy::ReviveSucceeded(std::numeric_limits<float>::infinity(), false));
}
