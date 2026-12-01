#include <doctest.h>

#include "Game/ProgressPolicy.h"

TEST_CASE("Levelzahl im HUD: angezeigter Text gegen Host-Level")
{
    CHECK(Game::LevelTextShows(u"29", 29));
    CHECK(Game::LevelTextShows(u"1", 1));
    CHECK(Game::LevelTextShows(u"100000", 100000));
    // Lokales Levelsystem des Clients nach Hot Join: Spiel zeigt 1, Host hat 29.
    CHECK_FALSE(Game::LevelTextShows(u"1", 29));
    CHECK_FALSE(Game::LevelTextShows(u"", 29));
    CHECK_FALSE(Game::LevelTextShows(u"290", 29));
    CHECK_FALSE(Game::LevelTextShows(u"9", 29));
    CHECK_FALSE(Game::LevelTextShows(u"-1", -1));
}
