#pragma once

#include <cstdint>
#include <string_view>

// client-raumanzug: Wer den Rucksack einer Client-Figur anlegt und wann der Host eine Wahl anwendet, ohne Spielzugriff und damit
// testbar. Der Ausrüstungsschritt des Appliers schreibt Rucksackform und Startausrüstung der Definition als Vorgaben ins Inventar
// und ruft das Server-RPC CreateDefaultBackpack; das legt beides einmal an und setzt HasCreatedDefaultBackpack. Wer zuerst
// anlegt, bestimmt die Ausrüstung, jede spätere Definition ändert nur noch die Optik.
namespace Game
{
// Ausrüstungsschritt einer Figur beim Host.
enum class EquipmentStep
{
    Given,  // nativ, mit der Definition des Aufrufs
    Wanted, // mit der Wahl des Spielers, dem die Figur gehört
    Wait,   // noch nicht: die Wahl dieses Spielers fehlt (Hot Join, neue PlayerId), der Schritt folgt mit ihr
};

// Die Figur eines anderen Spielers hat keinen LocalPlayer, das Spiel nimmt für sie Index 0, also die Wahl des Hosts. Darum
// bekommt sie beim Host im Ausrüstungsschritt immer die Wahl ihres Spielers; fehlt die noch, wartet der Schritt. Beim Client
// und für die eigene Figur bleibt alles nativ.
constexpr EquipmentStep ChooseEquipmentStep(bool Host, bool RemoteFigure, std::string_view Wanted, std::string_view Given)
{
    if (!Host || !RemoteFigure)
        return EquipmentStep::Given;
    if (Wanted.empty())
        return EquipmentStep::Wait;
    return Wanted == Given ? EquipmentStep::Given : EquipmentStep::Wanted;
}

// CreateDefaultBackpack außerhalb eines Ausrüstungsschritts ist beim Host die Anfrage des Clients: Sein eigener Schritt schickt
// das RPC ohne Vorgaben. Nativ entstünde der Rucksack dann aus den Klassen-Vorgaben (4 Felder, Pistole).
enum class BackpackRequest
{
    Native,     // unverändert ausführen
    WithChoice, // stattdessen den Ausrüstungsschritt mit der Wahl des Spielers
    Wait,       // Wahl fehlt noch: nichts anlegen, der Schritt folgt mit ihr
};

constexpr BackpackRequest ClientBackpackRequest(bool Host, bool InEquipmentStep, bool Created, bool RemoteFigure, bool ChoiceKnown)
{
    if (!Host || InEquipmentStep || Created || !RemoteFigure)
        return BackpackRequest::Native;
    return ChoiceKnown ? BackpackRequest::WithChoice : BackpackRequest::Wait;
}

// So lange wartet ein Ausrüstungsschritt höchstens auf die Wahl. Danach läuft er nativ, damit keine Figur ohne Rucksack bleibt.
inline constexpr uint64_t ChoiceWaitMs = 5000;

constexpr bool ChoiceWaitOver(uint64_t SinceMs, uint64_t NowMs)
{
    return NowMs >= SinceMs && NowMs - SinceMs >= ChoiceWaitMs;
}

// Das Spiel wendet eine Definition über einen Zeitgeber im nächsten Bild an; in der Pause (Laden, Routenkarte) steht er.
// Jedes erneute Anwenden bricht den wartenden Auftrag ab und stellt ihn neu. Darum nicht jede Sekunde neu anwenden, solange der
// eigene Auftrag für diese Wahl noch aussteht: in der Pause gar nicht, sonst erst nach dieser Zeit (Auftrag ging verloren).
inline constexpr uint64_t ReapplyAfterMs = 10000;

// Wahr, wenn der Sekunden-Abgleich die Wahl jetzt anwenden soll. RequestedThis: Für diesen Applier steht schon ein eigener
// Auftrag mit genau dieser Wahl aus. AppliedChanged: Seit dem Auftrag hat jemand anderes eine andere Definition angewendet.
constexpr bool ApplyChoiceNow(bool AppliedIsWanted, bool RequestedThis, bool AppliedChanged, bool Paused, uint64_t SinceMs, uint64_t NowMs)
{
    if (AppliedIsWanted)
        return false;
    if (!RequestedThis || AppliedChanged)
        return true;
    return !Paused && NowMs >= SinceMs && NowMs - SinceMs >= ReapplyAfterMs;
}
}
