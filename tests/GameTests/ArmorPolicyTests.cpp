#include <doctest.h>

#include <limits>

#include "Game/ArmorPolicy.h"

using namespace Game;

TEST_CASE("client-raumanzug: Host baut die Schild-Symbole nach, wenn die Leiste eine Zahl, aber kein Symbol hat")
{
    CHECK(RebuildShieldBar(3, 0)); // gemessen 01.12.2026: CurrentShieldNumber 3, ShieldChildren leer
    CHECK_FALSE(RebuildShieldBar(3, 3));
    CHECK_FALSE(RebuildShieldBar(0, 0));  // Figur ohne Rüstung
    CHECK_FALSE(RebuildShieldBar(3, -1)); // nicht lesbar
    CHECK_FALSE(RebuildShieldBar(1000, 0));
}

TEST_CASE("client-raumanzug: Rüstung nach dem Wiedereinstieg wie beim Trennen, höchstens das Maximum")
{
    CHECK(ArmorToGive(4, 3, 5) == 1); // gemessen 01.12.2026: 4 von 5 beim Trennen, neue Figur 3 von 3, Rückgabe hebt das Maximum auf 5
    CHECK(ArmorToGive(3, 0, 3) == 3);
    CHECK(ArmorToGive(2, 0, 3) == 2); // vorher ein Treffer
    CHECK(ArmorToGive(3, 1, 3) == 2);
    CHECK(ArmorToGive(7, 0, 3) == 3); // Maximum inzwischen kleiner
    CHECK(ArmorToGive(3, 3, 3) == 0);
    CHECK(ArmorToGive(2, 3, 3) == 0); // nimmt nichts weg
    CHECK(ArmorToGive(0, 0, 3) == 0); // ohne Rüstung getrennt
    CHECK(ArmorToGive(3, 0, 0) == 0); // Anzug nicht zurück
    CHECK(ArmorToGive(1000, 0, 1000) == MaxArmorGiven);
    CHECK(ArmorToGive(std::numeric_limits<float>::quiet_NaN(), 0, 3) == 0);
}
