#include <doctest.h>
#include <limits>
#include <vector>
#include "Sync/World/NightState.h"

using namespace Sync::Night;
using namespace Game;

TEST_CASE("Nacht: genau 14 Byte, verlustfrei, ungültige Stände abgelehnt")
{
    const NightView Views[] = {{1, NightPhase::Day, 0, 0, false}, {1, NightPhase::Day, 0, 0, true},
                               {3, NightPhase::Transition, 147.25f, 150, true}, {12, NightPhase::Night, 0, 135, false}};
    for (const NightView& View : Views)
    {
        const auto Bytes = Encode(View);
        REQUIRE(Bytes.size() == PayloadSize);
        CHECK(Decode(Bytes) == View);
    }
    const auto Bytes = Encode({2, NightPhase::Transition, 1.0f, 150, true});
    CHECK(std::vector<uint8_t>(Bytes.begin(), Bytes.begin() + 5) == std::vector<uint8_t>{2, 0, 0, 0, 1});
    CHECK(Bytes.back() == 1);
    CHECK(Encode({-1, NightPhase::Day, 0, 0, true}).empty());
    CHECK(Encode({1, NightPhase::Transition, -1, 150, true}).empty());               // Zeitgeber nicht lesbar
    CHECK(Encode({1, NightPhase::Night, 5, 150, true}).empty());                     // Restzeit nur im Übergang
    CHECK(Encode({1, NightPhase::Transition, 1, NightSecondsMax + 1, true}).empty());
    CHECK(Encode({1, NightPhase::Transition, std::numeric_limits<float>::quiet_NaN(), 150, true}).empty());
    CHECK_FALSE(Decode(std::vector<uint8_t>(13, 0)));
    CHECK_FALSE(Decode(std::vector<uint8_t>(15, 0)));
    auto BadPhase = Encode({1, NightPhase::Day, 0, 0, true});
    BadPhase[4] = 3;
    CHECK_FALSE(Decode(BadPhase));
    auto BadLoaded = Encode({1, NightPhase::Day, 0, 0, true});
    BadLoaded[13] = 2;
    CHECK_FALSE(Decode(BadLoaded));
}

TEST_CASE("Nacht: Host sendet bei neuem Tag, neuer Phase, Startzeit oder Ladezustand und als Wiederholung, nicht bei jeder Restzeit")
{
    const NightView Day{1, NightPhase::Day, 0, 0, true};
    const NightView Going{1, NightPhase::Transition, 140, 150, true};
    CHECK(NightSendDue(false, Day, Day, 0, 1000));
    CHECK(NightSendDue(true, Day, Going, 1000, 1001));
    CHECK_FALSE(NightSendDue(true, Going, NightView{1, NightPhase::Transition, 139, 150, true}, 1000, 1000 + NightRepeatMs - 1));
    CHECK(NightSendDue(true, Going, NightView{1, NightPhase::Transition, 139, 150, true}, 1000, 1000 + NightRepeatMs));
    CHECK(NightSendDue(true, Going, NightView{1, NightPhase::Transition, 139, 120, true}, 1000, 1001)); // Startzeit geändert
    CHECK(NightSendDue(true, Going, NightView{2, NightPhase::Transition, 139, 150, true}, 1000, 1001)); // neuer Tag
    CHECK(NightSendDue(true, NightView{0, NightPhase::Day, 0, 0, false}, NightView{0, NightPhase::Day, 0, 0, true}, 1000, 1001));
    CHECK(NightSendDue(true, Going, Going, 5000, 1000)); // Uhr zurück
}

TEST_CASE("Nacht beim Client: Übergang mit der Restzeit des Hosts, je Stand höchstens eine Aktion")
{
    const NightView Going{4, NightPhase::Transition, 120.5f, 150, true};
    CHECK(ClientNightStep(Going, 4, NightPhase::Day) == NightStep{NightAction::StartTransition, 120.5f});
    CHECK(ClientNightStep(Going, 4, NightPhase::Transition) == NightStep{}); // Wiederholung: eigener Zeitgeber läuft schon
    CHECK(ClientNightStep(Going, 4, NightPhase::Night) == NightStep{});
    // Beitritt in der Nacht: sofort, mit dem kleinsten Zeitgeber
    CHECK(ClientNightStep({4, NightPhase::Night, 0, 150, true}, 4, NightPhase::Day) == NightStep{NightAction::StartTransition, NightMinDelay});
    CHECK(ClientNightStep({4, NightPhase::Transition, 0.01f, 150, true}, 4, NightPhase::Day) ==
          NightStep{NightAction::StartTransition, NightMinDelay});
    // Host schon Nacht, eigener Übergang läuft: warten, kein zweiter Start
    CHECK(ClientNightStep({4, NightPhase::Night, 0, 150, true}, 4, NightPhase::Transition) == NightStep{});
    // Host Tag, Client nicht: beenden
    CHECK(ClientNightStep({4, NightPhase::Day, 0, 0, true}, 4, NightPhase::Night) == NightStep{NightAction::Stop, 0});
    CHECK(ClientNightStep({4, NightPhase::Day, 0, 0, true}, 4, NightPhase::Transition) == NightStep{NightAction::Stop, 0});
    CHECK(ClientNightStep({4, NightPhase::Day, 0, 0, true}, 4, NightPhase::Day) == NightStep{});
}

TEST_CASE("Nacht beim Client: Stand eines anderen Tags oder ungültig wird verworfen")
{
    CHECK(ClientNightStep({3, NightPhase::Night, 0, 150, true}, 4, NightPhase::Day) == NightStep{}); // aus der alten Welt
    CHECK(ClientNightStep({3, NightPhase::Day, 0, 0, true}, 4, NightPhase::Night) == NightStep{});
    CHECK(ClientNightStep({4, NightPhase::Transition, -1, 150, true}, 4, NightPhase::Day) == NightStep{});
}

TEST_CASE("Nacht beim Client: Haupt-UI meldet Laden fertig erst nach dem Ladeablauf des Hosts, einmal je Welt")
{
    // Kurz nach der Ankunft: beide Tag 0, der Host lädt noch. Gemessen ohne diese Regel: Währungsanzeigen des Clients fehlten.
    CHECK_FALSE(ClientUiLoadingDue({0, NightPhase::Day, 0, 0, false}, 0, false));
    CHECK(ClientUiLoadingDue({1, NightPhase::Day, 0, 0, true}, 1, false));
    CHECK(ClientUiLoadingDue({1, NightPhase::Transition, 140, 150, true}, 1, false));
    CHECK(ClientUiLoadingDue({0, NightPhase::Day, 0, 0, true}, 0, false)); // MetaBase
    CHECK_FALSE(ClientUiLoadingDue({1, NightPhase::Day, 0, 0, true}, 1, true)); // schon für diese Welt
    CHECK_FALSE(ClientUiLoadingDue({1, NightPhase::Day, 0, 0, true}, 0, false)); // Tag des Clients noch nicht repliziert
}
