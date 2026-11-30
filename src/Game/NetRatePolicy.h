#pragma once

#include <cstdint>
#include <optional>

#include "Game/WorldAdapter.h"

// opt-gegner-spawnverzug: Netzrate des Hosts je Client. Der Unreal-Standard von 100000 B/s ist bei etwa 300 Gegnern gesättigt,
// neue Gegner und Ortsupdates warten dann Sekunden. Der Host hebt darum MaxClientRate, MaxInternetClientRate und die Rate
// jeder Client-Verbindung an; der Client sendet wenig und bleibt beim Standard. Reine Logik, getestet in
// tests/GameTests/NetRatePolicyTests.cpp.
namespace Game::NetRate
{
// Bytes je Sekunde und Client, gleich der Senderate des Steam-Tunnels (SendRateMin und SendRateMax). Unter Last kamen damit 76 % der Ortsänderungen beim Client an,
// mit 500000 nur 56 % (docs/themen/NETZWERK.md, Senderate).
inline constexpr int32_t CoopBytesPerSecond = 1000000;

// Zielrate oder keine, wenn nichts zu schreiben ist. TestOverride kommt aus DDCOOP_TEST_NET_RATE: 0 lässt die Werte der
// Engine stehen (Vergleichsmessung), ein positiver Wert ersetzt die Koop-Rate, fehlend oder negativ gilt die Koop-Rate.
constexpr std::optional<int32_t> Target(NetRole Role, std::optional<int32_t> TestOverride)
{
    if (Role != NetRole::Host)
        return std::nullopt;
    if (TestOverride && *TestOverride == 0)
        return std::nullopt;
    if (TestOverride && *TestOverride > 0)
        return *TestOverride;
    return CoopBytesPerSecond;
}
}
