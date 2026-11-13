#pragma once

#include <string>

// Nur für den Testkanal (test-ohne-eingabe): bedient den Spielablauf ohne Maus, Tastatur und Fensterfokus. Statt Koordinaten im
// Fenster zu klicken, ruft die Mod den Einstieg des Spiels selbst auf: DefaultFocusableButton.OnButtonClicked (dieselbe Funktion,
// die der Klick auf einen Spielknopf auslöst) und WorldspacePOI.TriggerCollisionActionForPlayer (der Startring der MetaBase).
// Alles lokal in dieser Instanz, keine neue Nachricht und kein neuer Sync-Pfad; ohne -ddcoop_control nie erreichbar.
namespace Game
{
struct FlowResult
{
    bool Ok = false;
    // Bei Ok JSON-Felder ohne äußere Klammern, sonst die Begründung.
    std::string Text;
};

// Sichtbare Phase: Knöpfe Fortsetzen (Rundenübersicht) und Bestätigen (Lager), Routenkarte mit Knoten, POIs der MetaBase.
FlowResult FlowState();
// Startring der MetaBase: öffnet das Panel des Bus-POI für den lokalen Spieler, wie das Hineinlaufen.
FlowResult FlowStartRun();
// Routenknoten Index aus FlowState (nodes[].i).
FlowResult FlowChooseNode(int Index);
// Rundenübersicht: Fortsetzen.
FlowResult FlowContinue();
// Lager: Bestätigen.
FlowResult FlowConfirm();
// Alle sichtbaren Spielknöpfe mit Name, Klasse, Besitzer, Lage im Fenster.
FlowResult FlowButtons();
// Drückt den sichtbaren, aktiven Spielknopf an diesem Punkt des Fensterinhalts (Pixel), ohne Cursor und Slate-Eingabe.
FlowResult FlowPress(int X, int Y);
}
