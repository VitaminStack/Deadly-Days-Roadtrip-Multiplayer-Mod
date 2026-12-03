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
    using Game::MapCrateOpen;
    bool SeenClosed = false;
    CHECK(Game::MapCrateOpenAction(SeenClosed, false, false, 1) == MapCrateOpen::None); // Host noch zu: nichts erfinden
    CHECK(SeenClosed);
    CHECK(Game::MapCrateOpenAction(SeenClosed, true, false, 1) == MapCrateOpen::Play);  // live geöffnet: Animation und Ton
    CHECK(Game::MapCrateOpenAction(SeenClosed, true, true, 1) == MapCrateOpen::None);   // schon offen, nicht doppelt
    CHECK(Game::MapCrateOpenAction(SeenClosed, false, true, 1) == MapCrateOpen::None);  // nie zurück schließen

    bool Late = false; // Beitritt, Reise oder spät in Reichweite: Kiste schon offen
    CHECK(Game::MapCrateOpenAction(Late, true, false, 1) == MapCrateOpen::Snap);
    CHECK_FALSE(Late);

    constexpr uint8_t NotCopies[] = {0, 3};
    for (const uint8_t Role : NotCopies) // nur Kopien (Simulated, Autonomous), nie ein Actor mit Autorität
    {
        bool Seen = true;
        CHECK(Game::MapCrateOpenAction(Seen, true, false, Role) == MapCrateOpen::None);
    }
}

TEST_CASE("client-truhe-fehlt: Seltenheit nur an geschlossener Kopie, einmal je Wert")
{
    CHECK(Game::MapCrateApplyRarity(7, 0, false));
    CHECK_FALSE(Game::MapCrateApplyRarity(7, 0, true));  // offen: Effekt ist beim Host weg
    CHECK_FALSE(Game::MapCrateApplyRarity(7, 7, false)); // schon gesetzt
    CHECK_FALSE(Game::MapCrateApplyRarity(0, 0, false)); // keine Seltenheit
    CHECK(Game::MapCrateApplyRarity(9, 7, false));       // geänderter Inhalt
}

TEST_CASE("client-truhe-fehlt: Ausstoß und Ende der Deckel-Animation an derselben Schwelle wie beim Host")
{
    CHECK_FALSE(Game::MapCrateBurstDue(0.1f, 0.5, true));
    CHECK(Game::MapCrateBurstDue(0.5f, 0.5, true));  // Schwelle erreicht, wie GreaterEqual im Blueprint
    CHECK(Game::MapCrateBurstDue(0.9f, 0.5, true));
    CHECK(Game::MapCrateBurstDue(0.1f, 0.5, false)); // Timeline steht schon (Bild kam spät): trotzdem einmal nachholen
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

TEST_CASE("wiedereintritt-airdrop-pause: wer waehrend einer offenen Auswahl verbindet, haelt das Bestaetigen des Hosts nicht")
{
    // Vor jeder Auswahl oder zwischen zwei Auswahlen verbunden: sitzt, sobald er eine Figur hat.
    CHECK(Game::SeatInChoice(true, 0, 3));
    CHECK(Game::SeatInChoice(true, 2, 3)); // in Sitzung 2 verbunden, Sitzung 3 ist neu
    // Waehrend genau dieser Auswahl verbunden (Wiedereintritt nach Absturz, Hot Join): auf ihn wartet niemand.
    CHECK_FALSE(Game::SeatInChoice(true, 3, 3));
    // Ohne Figur (laedt noch, Reise) sitzt niemand.
    CHECK_FALSE(Game::SeatInChoice(false, 0, 3));
    CHECK_FALSE(Game::SeatInChoice(false, 2, 3));
    // Die Sitzung beim Verbinden ist 0, wenn keine Auswahl offen war.
    CHECK(Game::SessionAtConnect(false, 7) == 0);
    CHECK(Game::SessionAtConnect(true, 7) == 7);
}

TEST_CASE("Airdrop: Wiedereinsteiger darf bestaetigen, ohne den Host aufzuhalten")
{
    CHECK(Game::ReleaseAirdropConfirm(false, true, true));
    CHECK_FALSE(Game::ReleaseAirdropConfirm(false, true, false));
    CHECK_FALSE(Game::ReleaseAirdropConfirm(false, false, true));
    CHECK(Game::ReleaseAirdropConfirm(true, false, true));
    CHECK_FALSE(Game::ReleaseAirdropConfirm(true, false, false));
}
