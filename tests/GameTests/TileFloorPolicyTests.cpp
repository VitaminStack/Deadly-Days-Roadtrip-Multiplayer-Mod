#include <doctest.h>

#include "Game/TileFloorPolicy.h"

using namespace Game::Patches;

TEST_CASE("Kacheln der Karte und der MetaBase gelten als Boden, andere Actors nicht")
{
    CHECK(TileActor("BP_Street_Mixed_3_NENE_C", true, false));
    CHECK(TileActor("MetaBase_Tile_S0_04_C", false, false));
    CHECK_FALSE(TileActor("BP_DD_Character_C", false, false));
    CHECK_FALSE(TileActor("BP_Street_Mixed_3_NENE_C", true, true)); // repliziert: der Host kennt die Unterlage
}

TEST_CASE("Nur bewegliche Mesh-Bauteile der Kachel selbst werden statisch")
{
    CHECK(PrepareTilePart(TileMobilityMovable, true, "StaticMeshComponent"));
    CHECK_FALSE(PrepareTilePart(TileMobilityStatic, true, "StaticMeshComponent"));
    CHECK_FALSE(PrepareTilePart(1, true, "StaticMeshComponent")); // Stationary sendet schon Weltorte
    CHECK_FALSE(PrepareTilePart(TileMobilityMovable, false, "StaticMeshComponent")); // Kind-Actor, gehört nicht der Kachel
    CHECK_FALSE(PrepareTilePart(TileMobilityMovable, true, "SkeletalMeshComponent"));
    CHECK_FALSE(PrepareTilePart(TileMobilityMovable, true, "ChildActorComponent"));
}
