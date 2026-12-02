#include <doctest.h>
#include <cstring>
#include "Game/RoundStatsPolicy.h"

using namespace Game::RoundStats;

namespace
{
constexpr uint8_t Kills = 2, DamageDealt = 3;
}

TEST_CASE("Rundenwerte: der Client übernimmt nur abweichende und fehlende Werte des Hosts")
{
    const std::vector<Entry> Local = {{1, 0, Kills, GlobalPlayer, 4}, {1, 0, DamageDealt, GlobalPlayer, 900}};
    const std::vector<Entry> Host = {{1, 0, Kills, GlobalPlayer, 4}, {1, 0, DamageDealt, GlobalPlayer, 1500}, {1, 0, Kills, 1, 2}};
    const auto Writes = PlanWrites(Local, Host);
    REQUIRE(Writes.size() == 2);
    CHECK(Writes[0] == Entry{1, 0, DamageDealt, GlobalPlayer, 1500});
    CHECK(Writes[1] == Entry{1, 0, Kills, 1, 2});
}

TEST_CASE("Rundenwerte: eigene Werte, die der Host nicht hat, werden 0")
{
    // Etwa Zählungen aus einem früheren Run oder eigene Treffer des Clients an einem Tag, den der Host anders führt.
    const std::vector<Entry> Local = {{3, 0, Kills, GlobalPlayer, 7}, {3, 0, DamageDealt, 0, 0}};
    const std::vector<Entry> Host = {{1, 0, Kills, GlobalPlayer, 5}};
    const auto Writes = PlanWrites(Local, Host);
    REQUIRE(Writes.size() == 2);
    CHECK(Writes[0] == Entry{1, 0, Kills, GlobalPlayer, 5});
    CHECK(Writes[1] == Entry{3, 0, Kills, GlobalPlayer, 0});
}

TEST_CASE("Rundenwerte: hat der Host gekürzt, bleiben eigene Werte vor seinem ältesten Tag")
{
    std::vector<Entry> Host;
    for (size_t i = 0; i < MaxEntries; ++i)
        Host.push_back({static_cast<int32_t>(10 + i / TypeCount), 0, static_cast<uint8_t>(i % TypeCount), GlobalPlayer, 1});
    const std::vector<Entry> Local = {{2, 0, Kills, GlobalPlayer, 9}, {500, 0, Kills, 1, 4}};
    const auto Writes = PlanWrites(Local, Host);
    CHECK(std::find(Writes.begin(), Writes.end(), Entry{2, 0, Kills, GlobalPlayer, 0}) == Writes.end());
    CHECK(std::find(Writes.begin(), Writes.end(), Entry{500, 0, Kills, 1, 0}) != Writes.end());
}

TEST_CASE("Rundenwerte: gleiche Stände brauchen keine Schreibzugriffe")
{
    const std::vector<Entry> Same = {{1, 0, Kills, GlobalPlayer, 4}, {2, 1, 0, 0, 3}};
    CHECK(PlanWrites(Same, Same).empty());
}

TEST_CASE("Rundenwerte: Gesamtwert und Spielerwerte desselben Tags sind verschiedene Schlüssel")
{
    const std::vector<Entry> Values = {{1, 0, Kills, GlobalPlayer, 6}, {1, 0, Kills, 0, 4}, {1, 0, Kills, 1, 2}};
    CHECK(Valid(Values));
    CHECK_FALSE(Valid(std::vector<Entry>{{1, 0, Kills, 0, 4}, {1, 0, Kills, 0, 5}}));
}

TEST_CASE("Rundenwerte: unbekannte Typen, Spieler und Tage sind ungültig")
{
    CHECK(Valid(Entry{8, 0, TypeCount - 1, MaxPlayer, -5}));
    CHECK_FALSE(Valid(Entry{1, 0, TypeCount, GlobalPlayer, 0}));
    CHECK_FALSE(Valid(Entry{1, 0, Kills, -2, 0}));
    CHECK_FALSE(Valid(Entry{1, 0, Kills, MaxPlayer + 1, 0}));
    CHECK(Valid(Entry{1, -1, Kills, GlobalPlayer, 0}));
    CHECK_FALSE(Valid(Entry{-2, 0, Kills, GlobalPlayer, 0}));
    CHECK_FALSE(Valid(Entry{1, -2, Kills, GlobalPlayer, 0}));
    CHECK_FALSE(Valid(Entry{1, MaxSubMission + 1, Kills, GlobalPlayer, 0}));
}

TEST_CASE("Rundenwerte: zu viele Werte behalten die jüngsten Tage")
{
    std::vector<Entry> Values;
    for (int32_t Day = 0; Day < 400; ++Day)
        for (uint8_t Type = 0; Type < TypeCount; ++Type)
            Values.push_back({Day, 0, Type, GlobalPlayer, Day});
    Values.push_back({5, 0, TypeCount, GlobalPlayer, 1}); // ungültig, fällt weg
    const auto Kept = Limit(Values);
    REQUIRE(Kept.size() == MaxEntries);
    CHECK(Valid(Kept));
    int32_t Oldest = MaxDay;
    for (const auto& Value : Kept)
        Oldest = std::min(Oldest, Value.Day);
    CHECK(Oldest == 400 - int32_t(MaxEntries / TypeCount) - 1);
    CHECK(std::find(Kept.begin(), Kept.end(), Entry{399, 0, Kills, GlobalPlayer, 399}) != Kept.end());
}

TEST_CASE("Rundenwerte: doppelte Schlüssel vom Speicher bleiben einmal")
{
    const auto Kept = Limit({{1, 0, Kills, GlobalPlayer, 3}, {1, 0, Kills, GlobalPlayer, 3}});
    CHECK(Kept.size() == 1);
}

TEST_CASE("Rundenwerte: die Übersicht wartet auf die Werte zu diesem Ende, höchstens MaxWaitMs")
{
    CHECK(ClientMayOpenRoundEnd(7, 7, 0));
    CHECK_FALSE(ClientMayOpenRoundEnd(7, 0, 0));
    CHECK_FALSE(ClientMayOpenRoundEnd(7, 6, MaxWaitMs - 1)); // Werte eines alten Endes zählen nicht
    CHECK(ClientMayOpenRoundEnd(7, 6, MaxWaitMs));
    CHECK(ClientMayOpenRoundEnd(0, 0, 0));
}

TEST_CASE("Rundenwerte: Kopf und Element des Containers wie im Spiel")
{
    SetHeader Set{};
    Set.Num = 3;
    Set.Max = 4;
    Set.NumBits = 3;
    Set.MaxBits = 128;
    Set.NumFree = 1;
    Set.Data = 0x1000;
    Set.InlineBits[0] = 0b101;
    CHECK(Plausible(Set));
    CHECK(Allocated(Set.InlineBits, 4, 0));
    CHECK_FALSE(Allocated(Set.InlineBits, 4, 1));
    CHECK(Allocated(Set.InlineBits, 4, 2));
    CHECK_FALSE(Allocated(Set.InlineBits, 4, 200));
    Set.Num = Set.NumBits = 200; // mehr als die Inline-Bits, ohne zweiten Speicher
    Set.Max = Set.MaxBits = 256;
    CHECK_FALSE(Plausible(Set));
    Set.Num = 2;
    CHECK_FALSE(Plausible(Set)); // NumBits passt nicht zu Num

    uint8_t Element[StatElementSize] = {};
    const int32_t Day = 4, Sub = 1;
    const int64_t Value = -1234567890123;
    std::memcpy(Element, &Day, 4);
    std::memcpy(Element + 4, &Sub, 4);
    Element[8] = DamageDealt;
    std::memcpy(Element + 16, &Value, 8);
    CHECK(DecodeStatElement(Element, 2) == Entry{4, 1, DamageDealt, 2, Value});
}

TEST_CASE("Rundenwerte: am Run-Ende zeigt die Übersicht die Summen aller Tage")
{
    CHECK(PanelShowsRunTotals(true, false));   // letzte Mission, wie im Spiel
    CHECK(PanelShowsRunTotals(false, true));   // Client: Host hat den Run in dieser Welt beendet
    CHECK_FALSE(PanelShowsRunTotals(false, false)); // Tagesende: nur der Tag
}

TEST_CASE("Rundenstempel: der Client stempelt nach einem Rundenende des Hosts den Tag, nie ein Event")
{
    CHECK_FALSE(PanelEventStamp(true, true, true));  // Client, eigene Route -1/0 nach dem ersten Rundenende
    CHECK_FALSE(PanelEventStamp(false, true, true)); // Client ab Tag 2: 0/0, bleibt Tagesstempel
    CHECK(PanelEventStamp(true, false, true));       // Host: Entscheidung des Spiels
    CHECK_FALSE(PanelEventStamp(false, false, true));
    CHECK(PanelEventStamp(true, false, false));      // Solo
    CHECK(PanelEventStamp(true, true, false));       // Client ohne Rundenende des Hosts in dieser Welt: Spiel
}

TEST_CASE("Rundenstempel: alle tot heißt beim Client Niederlage des Hosts")
{
    CHECK(PanelAllDead(false, true, true, true));        // Niederlage: Figuren des Clients gelten nicht als tot
    CHECK_FALSE(PanelAllDead(true, true, true, false));  // Tagesende des Hosts: Siegstempel, auch wenn lokal alle tot wirken
    CHECK_FALSE(PanelAllDead(false, true, true, false));
    CHECK(PanelAllDead(true, false, true, false));       // Host: Wert des Spiels
    CHECK_FALSE(PanelAllDead(false, false, true, true));
    CHECK(PanelAllDead(true, false, false, false));      // Solo
    CHECK_FALSE(PanelAllDead(false, true, false, true)); // Client ohne Rundenende des Hosts in dieser Welt: Spiel
}

TEST_CASE("Rundenwerte: Werte nach der Tageskennung des Hosts stammen aus einem früheren Run")
{
    Snapshot Local{8, 0, {{1, 0, Kills, GlobalPlayer, 11}, {8, 0, Kills, GlobalPlayer, 1}}};
    CHECK(StaleRun(Local, 1, 0));                 // neuer Run beim Host, Client steht noch auf Tag 8
    CHECK_FALSE(StaleRun(Local, 8, 0));           // derselbe Stand
    CHECK_FALSE(StaleRun(Local, 9, 0));           // nächster Tag
    CHECK(StaleRun(Snapshot{0, 0, {{3, 0, Kills, 0, 2}}}, 2, 0)); // nur ein Spielerwert liegt danach
    CHECK(StaleRun(Snapshot{2, 1, {}}, 2, 0));    // eigene Tageskennung danach, Teilmission zählt mit
    CHECK_FALSE(StaleRun(Snapshot{0, 0, {}}, 1, 0)); // frischer Client
}

TEST_CASE("Werte je Spieler: eigener Index nur zu zweit, Host 0, Client 1")
{
    CHECK(OwnPlayer(true, 2) == 0);
    CHECK(OwnPlayer(false, 2) == 1);
    CHECK(OwnPlayer(true, 1) == GlobalPlayer); // Solo
    CHECK(OwnPlayer(true, 3) == GlobalPlayer); // das Spiel kennt nur die Spieler 0 und 1
    CHECK(OwnPlayer(false, 4) == GlobalPlayer);
}

TEST_CASE("Werte je Spieler: nur Kills, Schaden, DPS, Items und Leben gehören einem Spieler")
{
    // Level-ups bucht das Spiel nur gesamt (gemessen: gesamt 1, je Spieler keiner), das Level gehört dem Team.
    for (uint8_t Type = 0; Type < TypeCount; ++Type)
        CHECK(PlayerStat(Type) == (Type >= 2 && Type <= 7 && Type != 5));
}

TEST_CASE("Werte je Spieler: eigene Werte ersetzen die Gesamtwerte, gemeinsame bleiben")
{
    constexpr uint8_t Duration = 1, LevelUps = 5;
    constexpr uint8_t ItemsLooted = 6;
    std::vector<Stat> Shown = {{Duration, 79}, {Kills, 21}, {DamageDealt, 1050}, {LevelUps, 2}, {ItemsLooted, 3}};
    const std::vector<Stat> Own = {{Kills, 7}, {DamageDealt, 350}};
    UseOwnValues(Shown, Own);
    CHECK(Shown[0].Value == 79);   // Dauer gemeinsam
    CHECK(Shown[1].Value == 7);
    CHECK(Shown[2].Value == 350);
    CHECK(Shown[3].Value == 2);    // Level-ups gemeinsam
    CHECK(Shown[4].Value == 0);    // eigener Wert fehlt: 0, nicht die Summe des Teams
}

TEST_CASE("Werte je Spieler: eigene Werte gibt es nur, wenn der Stand welche für diesen Spieler hat")
{
    const std::vector<Entry> Values = {{1, 0, Kills, GlobalPlayer, 21}, {1, 0, Kills, 1, 7}};
    CHECK(HasOwnValues(Values, 1));
    CHECK_FALSE(HasOwnValues(Values, 0));
    CHECK_FALSE(HasOwnValues(Values, GlobalPlayer));
}

TEST_CASE("Werte je Spieler: Höchstwert über alle Tage nur aus den eigenen Werten")
{
    const std::vector<Entry> Values = {{1, 0, Kills, 1, 7}, {2, 0, Kills, 1, 12}, {2, 0, Kills, 0, 30}, {2, 0, Kills, GlobalPlayer, 42}};
    CHECK(OwnMax(Values, 1, Kills) == 12);
    CHECK(OwnMax(Values, 0, Kills) == 30);
    CHECK(OwnMax(Values, 1, DamageDealt) == 0);
}

TEST_CASE("Werte je Spieler: der Host bucht je Spieler nur zu zweit")
{
    CHECK(BookPerPlayer(true, true));
    CHECK_FALSE(BookPerPlayer(true, false)); // kein Remote als P2 gebunden (Solo oder mehr als zwei Spieler)
    CHECK_FALSE(BookPerPlayer(false, true)); // Client bucht nie selbst, er übernimmt den Stand des Hosts
}
