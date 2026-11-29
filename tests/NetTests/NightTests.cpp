#include <doctest.h>
#include <limits>
#include <vector>
#include "Sync/World/NightState.h"

using namespace Sync::Night;
using namespace Game;

TEST_CASE("Nacht: genau 13 Byte, verlustfrei, ungültige Stände abgelehnt")
{
    const NightView Views[] = {{1, NightPhase::Day, 0, 0}, {3, NightPhase::Transition, 147.25f, 150}, {12, NightPhase::Night, 0, 135}};
    for (const NightView& View : Views)
    {
        const auto Bytes = Encode(View);
        REQUIRE(Bytes.size() == PayloadSize);
        CHECK(Decode(Bytes) == View);
    }
    const auto Bytes = Encode({2, NightPhase::Transition, 1.0f, 150});
    CHECK(std::vector<uint8_t>(Bytes.begin(), Bytes.begin() + 5) == std::vector<uint8_t>{2, 0, 0, 0, 1});
    CHECK(Encode({-1, NightPhase::Day, 0, 0}).empty());
    CHECK(Encode({1, NightPhase::Transition, -1, 150}).empty());               // Zeitgeber nicht lesbar
    CHECK(Encode({1, NightPhase::Night, 5, 150}).empty());                     // Restzeit nur im Übergang
    CHECK(Encode({1, NightPhase::Transition, 1, NightSecondsMax + 1}).empty());
    CHECK(Encode({1, NightPhase::Transition, std::numeric_limits<float>::quiet_NaN(), 150}).empty());
    CHECK_FALSE(Decode(std::vector<uint8_t>(12, 0)));
    CHECK_FALSE(Decode(std::vector<uint8_t>(14, 0)));
    auto BadPhase = Encode({1, NightPhase::Day, 0, 0});
    BadPhase[4] = 3;
    CHECK_FALSE(Decode(BadPhase));
}

TEST_CASE("Nacht: Host sendet bei neuem Tag, neuer Phase oder Startzeit und als Wiederholung, nicht bei jeder Restzeit")
{
    const NightView Day{1, NightPhase::Day, 0, 0};
    const NightView Going{1, NightPhase::Transition, 140, 150};
    CHECK(NightSendDue(false, Day, Day, 0, 1000));
    CHECK(NightSendDue(true, Day, Going, 1000, 1001));
    CHECK_FALSE(NightSendDue(true, Going, NightView{1, NightPhase::Transition, 139, 150}, 1000, 1000 + NightRepeatMs - 1));
    CHECK(NightSendDue(true, Going, NightView{1, NightPhase::Transition, 139, 150}, 1000, 1000 + NightRepeatMs));
    CHECK(NightSendDue(true, Going, NightView{1, NightPhase::Transition, 139, 120}, 1000, 1001)); // Startzeit geändert
    CHECK(NightSendDue(true, Going, NightView{2, NightPhase::Transition, 139, 150}, 1000, 1001)); // neuer Tag
    CHECK(NightSendDue(true, Going, Going, 5000, 1000)); // Uhr zurück
}

TEST_CASE("Nacht beim Client: Übergang mit der Restzeit des Hosts, je Stand höchstens eine Aktion")
{
    const NightView Going{4, NightPhase::Transition, 120.5f, 150};
    CHECK(ClientNightStep(Going, 4, NightPhase::Day) == NightStep{NightAction::StartTransition, 120.5f});
    CHECK(ClientNightStep(Going, 4, NightPhase::Transition) == NightStep{}); // Wiederholung: eigener Zeitgeber läuft schon
    CHECK(ClientNightStep(Going, 4, NightPhase::Night) == NightStep{});
    // Beitritt in der Nacht: sofort, mit dem kleinsten Zeitgeber
    CHECK(ClientNightStep({4, NightPhase::Night, 0, 150}, 4, NightPhase::Day) == NightStep{NightAction::StartTransition, NightMinDelay});
    CHECK(ClientNightStep({4, NightPhase::Transition, 0.01f, 150}, 4, NightPhase::Day) ==
          NightStep{NightAction::StartTransition, NightMinDelay});
    // Host schon Nacht, eigener Übergang läuft: warten, kein zweiter Start
    CHECK(ClientNightStep({4, NightPhase::Night, 0, 150}, 4, NightPhase::Transition) == NightStep{});
    // Host Tag, Client nicht: beenden
    CHECK(ClientNightStep({4, NightPhase::Day, 0, 0}, 4, NightPhase::Night) == NightStep{NightAction::Stop, 0});
    CHECK(ClientNightStep({4, NightPhase::Day, 0, 0}, 4, NightPhase::Transition) == NightStep{NightAction::Stop, 0});
    CHECK(ClientNightStep({4, NightPhase::Day, 0, 0}, 4, NightPhase::Day) == NightStep{});
}

TEST_CASE("Nacht beim Client: Stand eines anderen Tags oder ungültig wird verworfen")
{
    CHECK(ClientNightStep({3, NightPhase::Night, 0, 150}, 4, NightPhase::Day) == NightStep{}); // aus der alten Welt
    CHECK(ClientNightStep({3, NightPhase::Day, 0, 0}, 4, NightPhase::Night) == NightStep{});
    CHECK(ClientNightStep({4, NightPhase::Transition, -1, 150}, 4, NightPhase::Day) == NightStep{});
}

TEST_CASE("Nacht beim Client: weicht der eigene Übergang mehr als NightDriftMax ab, stellt er ihn neu")
{
    const NightView Going{4, NightPhase::Transition, 100, 150};
    CHECK(ClientNightStep(Going, 4, NightPhase::Transition, 100.4f) == NightStep{});          // Laufzeit des Pakets
    CHECK(ClientNightStep(Going, 4, NightPhase::Transition, 99.2f) == NightStep{});
    CHECK(ClientNightStep(Going, 4, NightPhase::Transition, 130) == NightStep{NightAction::Restart, 100}); // zu spät
    CHECK(ClientNightStep(Going, 4, NightPhase::Transition, 60) == NightStep{NightAction::Restart, 100});  // zu früh
    CHECK(ClientNightStep(Going, 4, NightPhase::Transition, -1) == NightStep{});              // eigene Restzeit unbekannt
    // Host hat schon Nacht: Ein Rest unter NightDriftMax läuft aus, ein größerer startet die Nacht sofort.
    CHECK(ClientNightStep({4, NightPhase::Night, 0, 150}, 4, NightPhase::Transition, 0.5f) == NightStep{});
    CHECK(ClientNightStep({4, NightPhase::Night, 0, 150}, 4, NightPhase::Transition, 40) == NightStep{NightAction::Restart, NightMinDelay});
    CHECK(ClientNightStep({4, NightPhase::Night, 0, 150}, 4, NightPhase::Night, -1) == NightStep{});
}
