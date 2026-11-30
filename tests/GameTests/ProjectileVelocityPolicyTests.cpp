#include <doctest.h>

#include "Game/ProjectileVelocityPolicy.h"

using Game::ProjectileVelocity::ShouldAdopt;
using Game::ProjectileVelocity::Vector;

TEST_CASE("opt-schuss-animation: Client übernimmt das replizierte Tempo eines Projektils in die Bewegungskomponente")
{
    // Pool-Projektil beim Client: die Komponente fliegt noch mit dem Tempo des vorigen Schusses.
    const Vector Stale{-380, -510, 0};
    const Vector Replicated{620, 150, 0};
    CHECK(ShouldAdopt(true, true, Replicated, Stale));
}

TEST_CASE("opt-schuss-animation: Host, andere Actor, Tempo 0 und gleiches Tempo bleiben unberührt")
{
    const Vector Stale{-380, -510, 0};
    const Vector Replicated{620, 150, 0};
    CHECK_FALSE(ShouldAdopt(false, true, Replicated, Stale)); // Host simuliert selbst
    CHECK_FALSE(ShouldAdopt(true, false, Replicated, Stale)); // gleiche native OnRep, aber kein Projektil
    CHECK_FALSE(ShouldAdopt(true, true, Vector{}, Stale));    // geparkt im Pool: altes Tempo nicht löschen
    CHECK_FALSE(ShouldAdopt(true, true, Replicated, Replicated));
}
