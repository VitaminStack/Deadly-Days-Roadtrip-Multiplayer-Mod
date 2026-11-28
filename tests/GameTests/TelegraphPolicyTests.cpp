#include <doctest.h>

#include "Game/TelegraphPolicy.h"

using namespace Game;

TEST_CASE("Warnanzeigen aus der Niagara-Bibliothek: nur gemessene Warnsysteme")
{
    // Gemessen beim Host, Client vorher ohne Anzeige (docs/faelle/gegner-warnkreise-client.md).
    for (const char* System : {"Telegraph_Circle_Local", "Telegraph_Circle", "Telegraph_Circle_ExplosiveEnemy",
                               "Telegraph_Circle_Projectiles_TimeThreshold", "Telegraph_BlobBallProjectile", "NS_LineTelegraph_Timed",
                               "NS_LineTelegraph_Timed_Local", "NS_Franky_LineTelegraph", "NS_LaserTelegraph"})
        CHECK(IsLibraryTelegraph(System));
    // Treffer- und Laufeffekte und der Sprint-Strich mit eigenem Weg.
    for (const char* System : {"LineTelegraph", "NS_Pushback_Ground_Custom_Yodler_Note", "NS_JumpyJetpack", "NS_DustImpact",
                               "NS_BlobExplosion", "NS_ScalingCircle", "NS_FlameThrower_Pixel", "", "telegraph_circle"})
        CHECK_FALSE(IsLibraryTelegraph(System));
}

TEST_CASE("Warnanzeigen aus der Niagara-Bibliothek: Parameter werden je Name und Typ gemerkt")
{
    std::vector<TelegraphParam> Params;
    CHECK(UpsertTelegraphParam(Params, {TelegraphParamType::Float, "Size", {100.0}}, 4));
    CHECK_FALSE(UpsertTelegraphParam(Params, {TelegraphParamType::Float, "Size", {100.0}}, 4));
    CHECK(UpsertTelegraphParam(Params, {TelegraphParamType::Float, "Size", {120.0}}, 4));
    CHECK(UpsertTelegraphParam(Params, {TelegraphParamType::Int, "Size", {3.0}}, 4));
    REQUIRE(Params.size() == 2);
    CHECK(Params[0].Value[0] == 120.0);
    CHECK(UpsertTelegraphParam(Params, {TelegraphParamType::Color, "Color", {1, 0, 0, 1}}, 3));
    CHECK_FALSE(UpsertTelegraphParam(Params, {TelegraphParamType::Float, "Lifetime", {2.0}}, 3));
    CHECK(Params.size() == 3);
}

TEST_CASE("Warnanzeigen aus der Niagara-Bibliothek: kleine Bewegung wird nicht gemeldet")
{
    const double Last[3] = {100.0, 200.0, 0.0};
    const double Small[3] = {100.5, 200.5, 0.0};
    const double Far[3] = {102.0, 200.0, 0.0};
    CHECK_FALSE(TelegraphMoved(Last, Small));
    CHECK(TelegraphMoved(Last, Far));
    const float Turn[3] = {0.0f, 179.8f, 0.0f};
    const float Slight[3] = {0.0f, 180.1f, 0.2f};
    const float Wrapped[3] = {0.0f, -180.0f, 0.0f};
    const float Turned[3] = {0.0f, 170.0f, 0.0f};
    CHECK_FALSE(TelegraphTurned(Turn, Slight));
    CHECK_FALSE(TelegraphTurned(Turn, Wrapped));
    CHECK(TelegraphTurned(Turn, Turned));
}
