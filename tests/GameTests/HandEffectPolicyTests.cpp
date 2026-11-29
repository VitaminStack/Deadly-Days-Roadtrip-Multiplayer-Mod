#include <doctest.h>

#include "Game/HandEffectPolicy.h"

using namespace Game::HandEffect;

namespace
{
constexpr uintptr_t HostInventory = 0x1000, ClientInventory = 0x2000;
}

TEST_CASE("opt-haende-vorschau-items: Abzug je Feld ist die Summe der Hantel-Wirkungen auf dieses Feld")
{
    // Gemessen beim Host: Hantel auf (1,1)/(2,2) gibt Abzug 1 auf ihre Selektorfelder (0,1) und (1,0), nur im eigenen Rucksack.
    const std::vector<Reducer> Reducers{{ClientInventory, {{0, 1}, {1, 0}}, 1}, {ClientInventory, {{1, 0}}, 1}, {HostInventory, {{1, 0}}, 1}};
    const auto Target = TargetReductions(Reducers);
    CHECK(Target.size() == 3);
    CHECK(Target.at({ClientInventory, 0, 1}) == 1);
    CHECK(Target.at({ClientInventory, 1, 0}) == 2); // Hantel und Hand des Blutes auf dasselbe Feld
    CHECK(Target.at({HostInventory, 1, 0}) == 1);
    CHECK(TargetReductions({{ClientInventory, {{0, 0}}, 0}}).empty()); // ohne Wirkung kein Eintrag
}

TEST_CASE("opt-haende-vorschau-items: Abgleich setzt nur die Differenz zum Stand im Subsystem")
{
    const std::map<TileKey, int32_t> Target{{{ClientInventory, 0, 1}, 1}, {{ClientInventory, 1, 0}, 2}};
    // Stand: (1,0) hat schon 1, (2,2) ist veraltet (Hantel verschoben), (0,1) fehlt.
    const std::map<TileKey, int32_t> Current{{{ClientInventory, 1, 0}, 1}, {{ClientInventory, 2, 2}, 1}};
    const auto Steps = ReductionSteps(Target, Current);
    REQUIRE(Steps.size() == 3);
    CHECK(Steps[0].At == TileKey{ClientInventory, 0, 1});
    CHECK(Steps[0].Amount == 1);
    CHECK(Steps[1].At == TileKey{ClientInventory, 1, 0});
    CHECK(Steps[1].Amount == 1);
    CHECK(Steps[2].At == TileKey{ClientInventory, 2, 2});
    CHECK(Steps[2].Amount == -1);
    // Zweiter Durchlauf mit erreichtem Ziel: nichts zu tun, auch kein doppelter Abzug.
    CHECK(ReductionSteps(Target, Target).empty());
}

TEST_CASE("opt-haende-vorschau-items: Plasmahand gibt jedem anderen Item in allen Rucksäcken den Buff")
{
    // Gemessen beim Host: Plasmahand im Rucksack des Clients, Buff "Hände ignorieren" 1 auf den Schrotflinten beider Spieler.
    constexpr uintptr_t Plasma = 0x10, ClientShotgun = 0x11, HostShotgun = 0x12;
    const auto Target = TargetBuffs({Plasma, ClientShotgun, HostShotgun}, {{Plasma, 1.0f}});
    CHECK(Target.size() == 2);
    CHECK(Target.at(ClientShotgun) == 1.0f);
    CHECK(Target.at(HostShotgun) == 1.0f);
    CHECK_FALSE(Target.contains(Plasma)); // nicht auf sich selbst
    // Zwei Quellen: jede wirkt auf die andere, auf den übrigen Items zählen beide.
    constexpr uintptr_t Second = 0x13;
    const auto Both = TargetBuffs({Plasma, Second, ClientShotgun}, {{Plasma, 1.0f}, {Second, 1.0f}});
    CHECK(Both.at(ClientShotgun) == 2.0f);
    CHECK(Both.at(Plasma) == 1.0f);
    CHECK(Both.at(Second) == 1.0f);
    CHECK(TargetBuffs({ClientShotgun}, {}).empty());
}

TEST_CASE("opt-haende-vorschau-items: Buff-Abgleich setzt neue Werte und nimmt alte zurück")
{
    const std::map<uintptr_t, float> Target{{0x11, 1.0f}, {0x12, 2.0f}};
    const std::map<uintptr_t, float> Owned{{0x12, 1.0f}, {0x13, 1.0f}};
    const auto Steps = BuffSteps(Target, Owned);
    REQUIRE(Steps.size() == 3);
    CHECK(Steps[0].Item == 0x11);
    CHECK(Steps[0].Value == 1.0f);
    CHECK(Steps[1].Item == 0x12);
    CHECK(Steps[1].Value == 2.0f);
    CHECK(Steps[2].Item == 0x13);
    CHECK(Steps[2].Value == 0.0f); // 0 heißt zurücknehmen
    CHECK(BuffSteps(Target, Target).empty());
}
