#pragma once

#include <cstdint>
#include <string>

// Nur für den Testkanal (test-ohne-eingabe): bedient den Spielablauf ohne Maus, Tastatur und Fensterfokus. Statt Koordinaten im
// Fenster zu klicken, ruft die Mod den Einstieg des Spiels selbst auf: die Empfänger von UButton.OnClicked im Spielknopf
// (dieselbe Liste, die Slate bei einem Mausklick ruft) und WorldspacePOI.TriggerCollisionActionForPlayer (Startring der MetaBase).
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
// Auch außerhalb des Testkanals (client-sieg-ohne-kennung): Wahr, wenn das Widget und alle Eltern bis zum obersten UserWidget sichtbar
// sind und in einem WidgetSwitcher das aktive Kind. Nur Game Thread.
bool WidgetOnScreen(uintptr_t Widget);
}
