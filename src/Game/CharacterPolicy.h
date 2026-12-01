#pragma once

// client-raumanzug: Wer den Rucksack einer Client-Figur anlegt, ohne Spielzugriff und damit testbar.
// Der Ausrüstungsschritt des Appliers schreibt Rucksackform und Startausrüstung der Definition als Vorgaben ins Inventar und ruft
// das Server-RPC CreateDefaultBackpack; das legt beides einmal an und setzt HasCreatedDefaultBackpack. Der eigene Schritt des
// Clients schickt das RPC ohne Vorgaben an den Host. Kommt es dort vor dem Schritt des Hosts an, entstünde der Rucksack aus den
// Klassen-Vorgaben (4 Felder, Pistole) statt aus der Charakterwahl.
namespace Game
{
// Wahr, wenn der Host einen CreateDefaultBackpack-Aufruf durch den Ausrüstungsschritt mit der Wahl des Spielers ersetzt:
// nur beim Host, nur für die Figur eines anderen Spielers, nur solange noch kein Rucksack angelegt ist, nicht innerhalb eines
// Ausrüstungsschritts (der hat die Vorgaben schon gesetzt) und nur mit bekannter Wahl (sonst bleibt es nativ).
constexpr bool RedirectClientBackpack(bool Host, bool InEquipmentStep, bool Created, bool RemoteFigure, bool ChoiceKnown)
{
    return Host && !InEquipmentStep && !Created && RemoteFigure && ChoiceKnown;
}
}
