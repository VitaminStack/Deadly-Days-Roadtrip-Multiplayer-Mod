#include <doctest.h>
#include "Game/RejoinPolicy.h"

using namespace Game::Rejoin;

namespace
{
constexpr uint64_t Alice = 0x1111, Bob = 0x2222;
constexpr uint64_t OldInventory = 10, NewInventory = 20, ThirdInventory = 30;

Snapshot Played()
{
    Snapshot S;
    S.Items.push_back({"ItemData_Revolver", "Rarity_2_Rare", false, true, false, 1, {0, 0}, {{0, 0}, {1, 0}}});
    S.Items.push_back({"ItemData_Pistol", "Rarity_0_Common", true, false, false, 0, {}, {}});
    S.Items.push_back({"ItemData_AstronautSuit", "Rarity_0_Common", false, true, false, 0, {0, 1}, {{0, 1}}});
    S.Slots = {{0, 0}, {0, 1}, {1, 0}, {1, 1}, {2, 0}};
    return S;
}

Snapshot Start()
{
    Snapshot S;
    S.Items.push_back({"ItemData_Pistol", "Rarity_0_Common", false, true, false, 0, {0, 0}, {{0, 0}}});
    S.Slots = {{0, 0}, {0, 1}, {1, 0}, {1, 1}};
    return S;
}

// Der Client spielt mit OldInventory, trennt sich und kommt mit NewInventory (Startinventar) zurück; Zeit ab T. Nur Key ist verbunden.
std::optional<Restore> Rejoin(Ledger& L, uint64_t Key, uint64_t Inventory, uint64_t& T)
{
    std::optional<Restore> Result;
    const uint64_t Keys[] = {Key};
    for (uint64_t Waited = 0; Waited <= SettleMs + StableMs && !Result; Waited += 500)
    {
        L.Connected(Keys);
        Result = L.Tick(Key, Inventory, Start(), false, T += 500);
    }
    return Result;
}

void Disconnect(Ledger& L)
{
    L.Connected(std::span<const uint64_t>{});
}
}

TEST_CASE("wiedereintritt-inventar: Host gibt dem neuen PlayerState nach einer Trennung das gemerkte Inventar genau einmal zurück")
{
    Ledger L;
    uint64_t T = 1000;
    CHECK_FALSE(L.Tick(Alice, OldInventory, Start(), false, T));
    CHECK_FALSE(L.Tick(Alice, OldInventory, Played(), false, T += 500)); // erspieltes Inventar wird nachgeführt
    CHECK(L.Saved(Alice) == Played());
    Disconnect(L); // Trennung
    CHECK(L.HasLeft(Alice));
    CHECK(L.Saved(Alice) == Played());

    // Neuer PlayerState mit Startinventar: nicht sofort, erst wenn es SettleMs da und StableMs unverändert ist.
    CHECK_FALSE(L.Tick(Alice, NewInventory, Start(), false, T += 500));
    CHECK(L.Saved(Alice) == Played()); // das Startinventar überschreibt das Bild nicht
    const auto R = Rejoin(L, Alice, NewInventory, T);
    REQUIRE(R);
    CHECK(R->Inventory == NewInventory);
    CHECK(R->Saved == Played());
    L.Done(Alice, true);
    CHECK_FALSE(L.HasLeft(Alice));
    // Kein zweiter Restore für dasselbe Inventar, das Bild folgt ihm wieder.
    for (int i = 0; i < 40; ++i)
        CHECK_FALSE(L.Tick(Alice, NewInventory, Played(), false, T += 500));
    Snapshot Later = Played();
    Later.Items.pop_back();
    CHECK_FALSE(L.Tick(Alice, NewInventory, Later, false, T += 500));
    CHECK(L.Saved(Alice) == Later);
}

TEST_CASE("wiedereintritt-inventar: Reise, neuer Tag und kurzer Ausfall des Kontrollkanals geben nichts doppelt")
{
    Ledger L;
    uint64_t T = 0;
    L.Tick(Alice, OldInventory, Played(), false, T += 500);
    // Reise ohne Trennung: neuer PlayerState, das Spiel trägt das Inventar selbst hinüber.
    CHECK_FALSE(Rejoin(L, Alice, NewInventory, T));
    CHECK(L.Saved(Alice) == Start());
    // Kurzer Ausfall des Kontrollkanals, dasselbe Inventar lebt weiter.
    L.Tick(Alice, NewInventory, Played(), false, T += 500);
    Disconnect(L);
    CHECK(L.HasLeft(Alice));
    CHECK_FALSE(Rejoin(L, Alice, NewInventory, T));
    CHECK_FALSE(L.HasLeft(Alice));
}

TEST_CASE("wiedereintritt-inventar: Schlüssel ist die Steam-Identität, ein anderes Konto bekommt das Startinventar")
{
    Ledger L;
    uint64_t T = 0;
    L.Tick(Alice, OldInventory, Played(), false, T += 500);
    Disconnect(L);
    // Bob tritt bei: kein Restore, sein Inventar wird eigens gemerkt.
    CHECK_FALSE(Rejoin(L, Bob, NewInventory, T));
    CHECK(L.Saved(Bob) == Start());
    // Alice kommt nach Bob wieder, Bob ist nicht mehr verbunden.
    const auto R = Rejoin(L, Alice, ThirdInventory, T);
    REQUIRE(R);
    CHECK(R->Saved == Played());
    CHECK(L.HasLeft(Bob));
    // Ohne Peer gibt es nichts zu entscheiden.
    CHECK_FALSE(L.Tick(0, NewInventory, Start(), false, T += 500));
}

TEST_CASE("wiedereintritt-inventar: offene Auswahl verschiebt, Fehlschlag bucht nicht doppelt, Run-Ende verwirft")
{
    Ledger L;
    uint64_t T = 0;
    L.Tick(Alice, OldInventory, Played(), false, T += 500);
    Disconnect(L);
    // Während einer Airdrop-Auswahl oder im Lager kein Ersetzen.
    for (int i = 0; i < 40; ++i)
        CHECK_FALSE(L.Tick(Alice, NewInventory, Start(), true, T += 500));
    // Startinventar ändert sich noch (Startausrüstung kommt nach): StableMs ab der letzten Änderung.
    Snapshot Growing = Start();
    Growing.Items.push_back({"ItemData_Knife", "Rarity_0_Common", false, false, false, 0, {}, {}});
    CHECK_FALSE(L.Tick(Alice, NewInventory, Growing, false, T += 500));
    CHECK_FALSE(L.Tick(Alice, NewInventory, Growing, false, T += StableMs - 500));
    auto R = L.Tick(Alice, NewInventory, Growing, false, T += 500);
    REQUIRE(R);
    // Fehlgeschlagen: dieses Inventar nie wieder, Bild bleibt eingefroren für den nächsten Wiederbeitritt.
    L.Done(Alice, false);
    for (int i = 0; i < 40; ++i)
        CHECK_FALSE(L.Tick(Alice, NewInventory, Start(), false, T += 500));
    CHECK(L.Saved(Alice) == Played());
    Disconnect(L);
    R = Rejoin(L, Alice, ThirdInventory, T);
    REQUIRE(R);
    CHECK(R->Saved == Played());
    L.Done(Alice, true);

    // Run-Ende: nichts mehr zurückgeben.
    Disconnect(L);
    CHECK(L.Forget());
    CHECK_FALSE(L.Forget());
    CHECK_FALSE(Rejoin(L, Alice, NewInventory + 100, T));
    CHECK(L.Saved(Alice) == Start());
}

TEST_CASE("wiedereintritt-inventar: mehrere Clients, nur wer sich getrennt hat, bekommt sein Inventar zurück")
{
    Ledger L;
    uint64_t T = 0;
    const uint64_t Both[] = {Alice, Bob}, OnlyBob[] = {Bob};
    L.Connected(Both);
    L.Tick(Alice, OldInventory, Played(), false, T += 500);
    L.Tick(Bob, ThirdInventory, Start(), false, T += 500);
    L.Connected(OnlyBob); // Alice trennt sich, Bob spielt weiter
    CHECK(L.HasLeft(Alice));
    CHECK_FALSE(L.HasLeft(Bob));
    L.Tick(Bob, ThirdInventory, Played(), false, T += 500);
    CHECK(L.Saved(Bob) == Played());
    std::optional<Restore> R;
    for (uint64_t Waited = 0; Waited <= SettleMs + StableMs && !R; Waited += 500)
    {
        L.Connected(Both);
        CHECK_FALSE(L.Tick(Bob, ThirdInventory, Played(), false, T += 500));
        R = L.Tick(Alice, NewInventory, Start(), false, T);
    }
    REQUIRE(R);
    CHECK(R->Inventory == NewInventory);
    CHECK(R->Saved == Played());
    L.Done(Bob, false); // kein offener Restore für Bob, ohne Wirkung
    L.Done(Alice, true);
    CHECK_FALSE(L.HasLeft(Alice));
    CHECK_FALSE(L.HasLeft(Bob));
}

TEST_CASE("wiedereintritt-inventar: leeres Bild eines abgebauten Inventars überschreibt das volle nicht")
{
    Ledger L;
    uint64_t T = 0;
    L.Tick(Alice, OldInventory, Played(), false, T += 500);
    L.Tick(Alice, OldInventory, Snapshot{{}, Played().Slots}, false, T += 500);
    CHECK(L.Saved(Alice) == Played());
}

TEST_CASE("wiedereintritt-inventar: Rucksackfelder angleichen")
{
    const auto [Create, Destroy] = SlotChanges(Start().Slots, Played().Slots);
    CHECK(Create == std::vector<Tile>{{2, 0}});
    CHECK(Destroy.empty());
    const auto [Again, Remove] = SlotChanges({{0, 0}, {5, 5}}, {{0, 0}});
    CHECK(Again.empty());
    CHECK(Remove == std::vector<Tile>{{5, 5}});
}

TEST_CASE("client-raumanzug: Rüstung gehört zum Bild, startet die Ruhezeit aber nicht neu")
{
    Ledger L;
    const uint64_t Keys[] = {Alice};
    Snapshot Before = Played();
    Before.Armor = 4;
    L.Connected(Keys);
    CHECK_FALSE(L.Tick(Alice, OldInventory, Before, false, 0));
    L.Connected({});
    L.Connected(Keys);
    // Neues Inventar; die Rüstung ändert sich laufend (Treffer), das Inventar nicht.
    uint64_t T = 1000;
    Snapshot Now = Start();
    std::optional<Restore> Result;
    for (; T <= 1000 + SettleMs && !Result; T += 500)
    {
        Now.Armor = static_cast<float>(T % 3);
        Result = L.Tick(Alice, NewInventory, Now, false, T);
    }
    REQUIRE(Result);
    CHECK(Result->Saved.Armor == 4);
}

TEST_CASE("client-raumanzug: neue Figur mit genau dem gemerkten Inventar bekommt keinen Tausch")
{
    Ledger L;
    const uint64_t Keys[] = {Alice};
    L.Connected(Keys);
    CHECK_FALSE(L.Tick(Alice, OldInventory, Played(), false, 0));
    L.Connected({});
    L.Connected(Keys);
    // Dieselben Items in anderer Reihenfolge, etwa die Startausrüstung der eigenen Wahl.
    Snapshot Same = Played();
    std::swap(Same.Items[0], Same.Items[2]);
    CHECK(SameContent(Same, Played()));
    for (uint64_t T = 1000; T <= 1000 + SettleMs + StableMs; T += 500)
        CHECK_FALSE(L.Tick(Alice, NewInventory, Same, false, T));
    CHECK_FALSE(L.HasLeft(Alice));
    // Danach folgt das Bild dem neuen Inventar; eine weitere Trennung gibt wieder zurück.
    L.Connected({});
    L.Connected(Keys);
    std::optional<Restore> Result;
    for (uint64_t T = 30000; T <= 30000 + SettleMs + StableMs && !Result; T += 500)
        Result = L.Tick(Alice, ThirdInventory, Start(), false, T);
    CHECK(Result);
}

TEST_CASE("loopback-wiederbeitritt-offene-auswahl: Wiedereinsteiger bekommt erst sein Inventar, dann die offene Auswahl")
{
    Ledger L;
    uint64_t T = 1000;
    CHECK_FALSE(L.Returning(Alice, 0)); // unbekannt
    L.Tick(Alice, OldInventory, Played(), false, T);
    CHECK_FALSE(L.Returning(Alice, OldInventory));
    Disconnect(L);
    CHECK(L.Returning(Alice, 0)); // lädt noch
    CHECK(L.Returning(Alice, NewInventory));
    REQUIRE(Rejoin(L, Alice, NewInventory, T));
    L.Done(Alice, true);
    CHECK_FALSE(L.Returning(Alice, NewInventory));

    // Nach einer gescheiterten Rückgabe wartet niemand mehr, auch der Host nicht.
    Disconnect(L);
    REQUIRE(Rejoin(L, Alice, ThirdInventory, T));
    L.Done(Alice, false);
    CHECK_FALSE(L.Returning(Alice, ThirdInventory));

    CHECK(HoldOffer(true, 1000, 1000));
    CHECK_FALSE(HoldOffer(false, 1000, 1000));
    CHECK_FALSE(HoldOffer(true, 1000, 1000 + HoldOfferMs)); // nie endlos
}

TEST_CASE("loopback-wiederbeitritt-inventar: neues Inventar in derselben Mission ohne beobachtete Trennung gilt als Wiederbeitritt")
{
    // Nach disconnect und open bleibt der Kontrollkanal verbunden, Connected meldet keine Trennung. Die Welt des Hosts bleibt dieselbe.
    constexpr uint64_t Mission = 7, NextDay = 8;
    Ledger L;
    uint64_t T = 1000;
    const uint64_t Keys[] = {Alice};
    L.Connected(Keys);
    L.Tick(Alice, OldInventory, Played(), false, T += 500, Mission);
    std::optional<Restore> R;
    for (uint64_t Waited = 0; Waited <= SettleMs + StableMs && !R; Waited += 500)
    {
        L.Connected(Keys);
        R = L.Tick(Alice, NewInventory, Start(), false, T += 500, Mission);
        CHECK(L.HasLeft(Alice));
        CHECK(L.Returning(Alice, NewInventory));
    }
    REQUIRE(R);
    CHECK(R->Inventory == NewInventory);
    CHECK(R->Saved == Played());
    L.Done(Alice, true);
    CHECK_FALSE(L.HasLeft(Alice));

    // Gleich danach noch einmal: Auch nach einer Rückgabe gehört das Inventar zu dieser Mission.
    L.Tick(Alice, NewInventory, Played(), false, T += 500, Mission);
    R.reset();
    for (uint64_t Waited = 0; Waited <= SettleMs + StableMs && !R; Waited += 500)
        R = L.Tick(Alice, ThirdInventory, Start(), false, T += 500, Mission);
    REQUIRE(R);
    CHECK(R->Saved == Played());
    L.Done(Alice, true);

    // Reise in den nächsten Tag ohne Trennung: neue Welt, das Spiel trägt das Inventar selbst hinüber, keine Rückgabe.
    for (uint64_t Waited = 0; Waited <= 2 * (SettleMs + StableMs); Waited += 500)
        CHECK_FALSE(L.Tick(Alice, ThirdInventory + 1, Start(), false, T += 500, NextDay));
    CHECK_FALSE(L.HasLeft(Alice));
    CHECK(L.Saved(Alice) == Start());
}

TEST_CASE("loopback-wiederbeitritt-inventar: altes Inventar noch in der neuen Welt lesbar macht die Reise nicht zum Wiederbeitritt")
{
    constexpr uint64_t Mission = 7, NextDay = 8;
    Ledger L;
    uint64_t T = 0;
    L.Tick(Alice, OldInventory, Played(), false, T += 500, Mission);
    // Nach der Reise ist das alte Inventar ein paar Takte lang noch zu sehen, schon unter der neuen Welt.
    L.Tick(Alice, OldInventory, Played(), false, T += 500, NextDay);
    for (uint64_t Waited = 0; Waited <= 2 * (SettleMs + StableMs); Waited += 500)
        CHECK_FALSE(L.Tick(Alice, NewInventory, Start(), false, T += 500, NextDay));
    CHECK_FALSE(L.HasLeft(Alice));

    // Unbekannte Welt (0): wie bisher nur nach beobachteter Trennung.
    for (uint64_t Waited = 0; Waited <= 2 * (SettleMs + StableMs); Waited += 500)
        CHECK_FALSE(L.Tick(Alice, ThirdInventory, Start(), false, T += 500));
}

TEST_CASE("loopback-wiederbeitritt-inventar: Hot Join nach einer Reise, danach Wiederbeitritt in derselben Mission")
{
    constexpr uint64_t Mission = 7, NextDay = 8;
    Ledger L;
    uint64_t T = 0;
    L.Tick(Alice, OldInventory, Played(), false, T += 500, Mission);
    Disconnect(L); // Client weg, Host reist
    std::optional<Restore> R;
    const uint64_t Keys[] = {Alice};
    for (uint64_t Waited = 0; Waited <= SettleMs + StableMs && !R; Waited += 500)
    {
        L.Connected(Keys);
        R = L.Tick(Alice, NewInventory, Start(), false, T += 500, NextDay);
    }
    REQUIRE(R);
    L.Done(Alice, true);
    L.Tick(Alice, NewInventory, Played(), false, T += 500, NextDay);
    R.reset();
    for (uint64_t Waited = 0; Waited <= SettleMs + StableMs && !R; Waited += 500)
        R = L.Tick(Alice, ThirdInventory, Start(), false, T += 500, NextDay);
    REQUIRE(R);
    CHECK(R->Saved == Played());
}
