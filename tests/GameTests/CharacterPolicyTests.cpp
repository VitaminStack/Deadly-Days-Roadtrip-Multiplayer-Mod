#include <doctest.h>

#include "Game/CharacterPolicy.h"

using namespace Game;

TEST_CASE("client-raumanzug: Anfrage des Clients vor dem Schritt des Hosts legt den Rucksack aus seiner Wahl an")
{
    // Gemessen 01.12.2026: CreateDefaultBackpack des Clients kam beim Host mit Flag 0 vor dessen Schritt mit CD_Astronaut an.
    CHECK(RedirectClientBackpack(true, false, false, true, true));
}

TEST_CASE("client-raumanzug: alles andere bleibt nativ")
{
    CHECK_FALSE(RedirectClientBackpack(false, false, false, true, true)); // beim Client geht das RPC nur an den Host
    CHECK_FALSE(RedirectClientBackpack(true, true, false, true, true));   // innerhalb des Schritts, Vorgaben schon gesetzt
    CHECK_FALSE(RedirectClientBackpack(true, false, true, true, true));   // Rucksack schon da, nichts doppelt anlegen
    CHECK_FALSE(RedirectClientBackpack(true, false, false, false, true)); // eigene Figur des Hosts
    CHECK_FALSE(RedirectClientBackpack(true, false, false, true, false)); // Wahl noch nicht da
}
