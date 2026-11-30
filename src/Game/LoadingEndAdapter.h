#pragma once

#include "Game/WorldAdapter.h"

// client-ladeende: Der Client durchläuft den Ladeablauf des Spiels nicht, OnLoadingFinished seines LoadingSubSystem kommt nie.
// Einmal je Welt, rund 2 s nach der Ankunft mit GameState, ruft der Client die Handler der noch gebundenen Empfänger, die nur
// lokal darstellen (Positivliste ClientLoadingEndReceivers in PatchPolicy.h). Kein Hook und keine Nachricht, nur ProcessEvent.
// Befund: docs/faelle/client-ladeende.md. Nur Game Thread.
namespace Game
{
void TickClientLoadingEnd(NetRole Role);
}
