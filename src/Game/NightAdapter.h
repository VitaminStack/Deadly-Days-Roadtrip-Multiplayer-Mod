#pragma once

#include <optional>

#include "Game/NightPolicy.h"

// coop-nacht-fehlt: Nacht beim Client. Der Zustand der NightModeComponent repliziert nicht, ihren Übergang zur Nacht startet nativ
// der Ladeablauf (OnLoadingFinished des AutoNightController). Den durchläuft nur der Host. Der Host meldet seinen Stand (0xF00), der
// Client startet damit den nativen Übergang seiner eigenen Komponente, mit der Restzeit des Hosts. Befund: docs/faelle/coop-nacht-fehlt.md.
// Nur Game Thread.
namespace Game
{
// Host in einer Mission: Tag, Phase, Restzeit und Startzeit der Nacht, höchstens viermal je Sekunde neu gelesen. Leer ohne Mission,
// als Client oder wenn Komponente oder Funktionen fehlen.
std::optional<NightView> ReadHostNight();
// Client: Stand des Hosts auf die eigene Komponente anwenden. Ohne passende Mission passiert nichts, der Host wiederholt den Stand.
void ApplyHostNight(const NightView& View);
}
