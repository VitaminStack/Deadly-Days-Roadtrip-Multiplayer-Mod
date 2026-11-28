#include <doctest.h>
#include "Game/AirdropPolicy.h"

TEST_CASE("Airdrop-Rewards laufen nur auf Autoritaetsactor des Hosts, nicht auf Client-Kopien")
{
    for (uint8_t Role = 0; Role < 4; ++Role)
    {
        CHECK_FALSE(Game::AirdropMayRunGameplay(true, Role, true));
        CHECK(Game::AirdropMayRunGameplay(true, Role, false) == (Role == 3));
        CHECK(Game::AirdropMayRunGameplay(false, Role, true)); // Fremde Kistentypen nicht veraendern.
    }
}

TEST_CASE("client-truhe-fehlt: nur der Host schaltet die Replikation seiner Kartenkisten ein, Airdrops haben ihren eigenen Weg")
{
    for (uint8_t Role = 0; Role < 4; ++Role)
    {
        CHECK(Game::MapCrateNeedsReplication(true, false, Role, true, false) == (Role == 3));
        CHECK_FALSE(Game::MapCrateNeedsReplication(true, false, Role, false, false)); // Client: Kopien nie selbst replizieren
        CHECK_FALSE(Game::MapCrateNeedsReplication(true, true, Role, true, false));   // Airdrop (RewardChest)
        CHECK_FALSE(Game::MapCrateNeedsReplication(false, false, Role, true, false)); // keine Kiste
        CHECK_FALSE(Game::MapCrateNeedsReplication(true, false, Role, true, true));   // schon repliziert
    }
}

TEST_CASE("client-truhe-fehlt: Client öffnet seine Kopie nur nach dem Host, nur von geschlossen nach offen")
{
    CHECK(Game::MapCrateShowOpened(true, false, 1));
    CHECK_FALSE(Game::MapCrateShowOpened(false, false, 1)); // Host noch zu: nichts erfinden
    CHECK_FALSE(Game::MapCrateShowOpened(true, true, 1));   // schon offen, nicht doppelt
    CHECK_FALSE(Game::MapCrateShowOpened(false, true, 1));  // nie zurück schließen
    CHECK_FALSE(Game::MapCrateShowOpened(true, false, 3));  // eigener Actor mit Autorität ist keine Host-Kopie
    CHECK_FALSE(Game::MapCrateShowOpened(true, false, 0));
}

TEST_CASE("opt-airdrop-sound: Landesound genau einmal, wenn die Fallanimation die Landung erreicht")
{
    Game::AirdropLanding Crate;
    CHECK_FALSE(Game::AirdropLandingSound(Crate, false, true, 0.4f)); // erste Beobachtung, Kiste fällt noch
    CHECK_FALSE(Game::AirdropLandingSound(Crate, false, true, 1.9f));
    CHECK_FALSE(Game::AirdropLandingSound(Crate, false, true, Game::AirdropLandSeconds - 0.01f));
    CHECK(Game::AirdropLandingSound(Crate, false, true, Game::AirdropLandSeconds));
    CHECK_FALSE(Game::AirdropLandingSound(Crate, false, true, 3.2f)); // nie doppelt
    CHECK_FALSE(Game::AirdropLandingSound(Crate, true, true, 4.5f));
    CHECK_FALSE(Game::AirdropLandingSound(Crate, true, false, 0.f));
}

TEST_CASE("opt-airdrop-sound: schon gelandete Kisten bleiben stumm (Beitritt, Reise, spät repliziert)")
{
    Game::AirdropLanding Ready;
    CHECK_FALSE(Game::AirdropLandingSound(Ready, true, false, 0.f));
    CHECK_FALSE(Game::AirdropLandingSound(Ready, true, true, 9.f));
    Game::AirdropLanding Late;
    CHECK_FALSE(Game::AirdropLandingSound(Late, false, true, 3.f)); // Animation schon hinter der Landung
    CHECK_FALSE(Game::AirdropLandingSound(Late, true, true, 4.6f));
}

TEST_CASE("opt-airdrop-sound: ohne Animationsposition spielt der Sound ersatzweise beim Bereitwerden")
{
    Game::AirdropLanding Crate;
    CHECK_FALSE(Game::AirdropLandingSound(Crate, false, false, 0.f));
    CHECK_FALSE(Game::AirdropLandingSound(Crate, false, false, 0.f));
    CHECK(Game::AirdropLandingSound(Crate, true, false, 0.f));
    CHECK_FALSE(Game::AirdropLandingSound(Crate, true, false, 0.f));
}
