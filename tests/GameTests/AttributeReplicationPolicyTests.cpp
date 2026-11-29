#include <doctest.h>

#include <limits>

#include "Game/AttributeReplicationPolicy.h"

using namespace Game::Patches;

TEST_CASE("lager-hp-abweichung: nur die Figur, die der Client nicht selbst steuert, gilt als fremd")
{
    CHECK(ForeignAttributeOwner(true, 1));  // SimulatedProxy: Figur des Hosts beim Client
    CHECK(ForeignAttributeOwner(true, 0));  // Figur fehlt noch
    CHECK_FALSE(ForeignAttributeOwner(true, AttributeRoleAutonomousProxy)); // eigene Figur
    CHECK_FALSE(ForeignAttributeOwner(false, 1)); // Gegner und andere Besitzer bleiben nativ
}

TEST_CASE("lager-hp-abweichung: der Client behält das replizierte MaxHealth der fremden Figur")
{
    // Gemessen 29.11.2026: Host 200 (GE_MultiplyMaxHealth_C), nach dem nativen OnRep beim Client 100.
    CHECK(ReplicatedValueToKeep(true, true, false, 200.0f, 100.0f) == 200.0f);
    CHECK(ReplicatedValueToKeep(true, true, false, 100.0f, 210.0f) == 100.0f); // auch wenn der Wert sinkt
    CHECK_FALSE(ReplicatedValueToKeep(true, true, false, 200.0f, 200.0f).has_value()); // nichts überschrieben
    CHECK_FALSE(ReplicatedValueToKeep(true, false, false, 200.0f, 100.0f).has_value()); // eigene Figur: Effekte bekannt
    CHECK_FALSE(ReplicatedValueToKeep(false, true, false, 200.0f, 100.0f).has_value()); // Host
    CHECK_FALSE(ReplicatedValueToKeep(true, true, true, 200.0f, 100.0f).has_value());  // Gegentest nativ
    CHECK_FALSE(ReplicatedValueToKeep(true, true, false, std::nullopt, 100.0f).has_value());
    CHECK_FALSE(ReplicatedValueToKeep(true, true, false, 200.0f, std::nullopt).has_value());
    CHECK_FALSE(ReplicatedValueToKeep(true, true, false, std::numeric_limits<float>::quiet_NaN(), 100.0f).has_value());
    CHECK_FALSE(ReplicatedValueToKeep(true, true, false, -1.0f, 100.0f).has_value());
    CHECK_FALSE(ReplicatedValueToKeep(true, true, false, 1e9f, 100.0f).has_value()); // unlesbarer Speicher
}

TEST_CASE("lager-hp-abweichung: im OnRep der fremden Figur klemmt der Client ihre HP nicht selbst")
{
    CHECK(SkipClampDuringForeignOnRep(true, true, false));
    CHECK_FALSE(SkipClampDuringForeignOnRep(true, false, false)); // sonst klemmt das Spiel wie bisher
    CHECK_FALSE(SkipClampDuringForeignOnRep(false, true, false));
    CHECK_FALSE(SkipClampDuringForeignOnRep(true, true, true));
}
