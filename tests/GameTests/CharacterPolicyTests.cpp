#include <doctest.h>

#include "Game/CharacterPolicy.h"

using namespace Game;

TEST_CASE("client-raumanzug: Anfrage des Clients vor dem Schritt des Hosts legt den Rucksack aus seiner Wahl an")
{
    // Gemessen 01.12.2026: CreateDefaultBackpack des Clients kam beim Host mit Flag 0 vor dessen Schritt mit CD_Astronaut an.
    CHECK(ClientBackpackRequest(true, false, false, true, true, false) == BackpackRequest::WithChoice);
    // Hot Join: neue PlayerId, die Wahl kommt rund 0,3 s nach dem Spawn. Nichts aus den Klassen-Vorgaben anlegen.
    CHECK(ClientBackpackRequest(true, false, false, true, false, false) == BackpackRequest::Wait);
}

TEST_CASE("client-raumanzug: Anfrage des Clients nach dem Schritt des Hosts baut die Wirkungen nicht noch einmal auf")
{
    // Gemessen 01.12.2026, Wiedereinstieg mit -NetProfile Internet: Die Anfrage kam rund 0,5 s nach dem Schritt des Hosts, der native
    // Rumpf legte die Anzug-Wirkungen neu an. In 2 von 10 Runden behielt der Client danach den alten Satz zusätzlich (Maximum 8 statt 5).
    CHECK(ClientBackpackRequest(true, false, true, true, true, true) == BackpackRequest::Skip);
    CHECK(ClientBackpackRequest(true, false, true, true, false, true) == BackpackRequest::Skip);
    // Schritt des Hosts für diese Figur noch nicht gelaufen (etwa neue Figur nach der Reise, alter Rucksack): wie bisher nativ.
    CHECK(ClientBackpackRequest(true, false, true, true, true, false) == BackpackRequest::Native);
}

TEST_CASE("client-raumanzug: jede andere Anfrage bleibt nativ")
{
    CHECK(ClientBackpackRequest(false, false, false, true, true, true) == BackpackRequest::Native); // beim Client geht das RPC nur an den Host
    CHECK(ClientBackpackRequest(true, true, false, true, true, true) == BackpackRequest::Native);   // innerhalb des Schritts, Vorgaben gesetzt
    CHECK(ClientBackpackRequest(true, true, true, true, true, true) == BackpackRequest::Native);    // eigener Schritt des Hosts, Rucksack schon da
    CHECK(ClientBackpackRequest(true, false, false, false, true, true) == BackpackRequest::Native); // eigene Figur des Hosts
}

TEST_CASE("client-raumanzug: Ausrüstungsschritt der Client-Figur beim Host nimmt die Wahl des Clients")
{
    // Wiedereinstieg 01.12.2026: Die neue Figur bekam ohne Wahl die Ausrüstung des Hosts (CD_Sherrif, 2 Items, 4 Felder).
    CHECK(ChooseEquipmentStep(true, true, "", "CD_Sherrif") == EquipmentStep::Wait);
    CHECK(ChooseEquipmentStep(true, true, "CD_Astronaut", "CD_Sherrif") == EquipmentStep::Wanted);
    CHECK(ChooseEquipmentStep(true, true, "CD_Astronaut", "CD_Astronaut") == EquipmentStep::Given);
    CHECK(ChooseEquipmentStep(true, false, "", "CD_Sherrif") == EquipmentStep::Given);             // eigene Figur des Hosts
    CHECK(ChooseEquipmentStep(false, true, "CD_Sherrif", "CD_Astronaut") == EquipmentStep::Given); // Proxy beim Client
}

TEST_CASE("client-raumanzug: ohne Wahl läuft der Schritt nach der Wartezeit nativ")
{
    CHECK_FALSE(ChoiceWaitOver(1000, 1000 + ChoiceWaitMs - 1));
    CHECK(ChoiceWaitOver(1000, 1000 + ChoiceWaitMs));
    CHECK_FALSE(ChoiceWaitOver(1000, 500)); // Uhr vor dem Beginn: nicht abbrechen
}

TEST_CASE("client-raumanzug: der Abgleich wendet eine ausstehende Wahl nicht jede Sekunde neu an")
{
    // Host auf der Routenkarte (Pause): Der Zeitgeber des Spiels steht, das Anwenden kam jede Sekunde erneut.
    CHECK(ApplyChoiceNow(false, false, false, true, 0, 1000));                           // erster Auftrag, auch in der Pause
    CHECK_FALSE(ApplyChoiceNow(false, true, false, false, 1000, 2000));                  // steht noch aus
    CHECK(ApplyChoiceNow(false, true, true, true, 1000, 2000));                          // jemand anderes hat inzwischen angewendet
    CHECK(ApplyChoiceNow(false, true, false, false, 1000, 1000 + ReapplyAfterMs));       // Auftrag ging verloren
    CHECK_FALSE(ApplyChoiceNow(false, true, false, true, 1000, 1000 + ReapplyAfterMs));  // in der Pause kann er nicht ankommen
    CHECK_FALSE(ApplyChoiceNow(true, true, false, false, 1000, 1000 + ReapplyAfterMs));
}

TEST_CASE("loopback-wiederbeitritt-offene-auswahl: Beitritt in die Pause, Host legt den Rucksack selbst an, wenn die Anfrage ausbleibt")
{
    CHECK(EquipInPause(true, true, false, 1000, 1000 + PausedBackpackMs));
    CHECK_FALSE(EquipInPause(true, true, false, 1000, 999 + PausedBackpackMs)); // die Anfrage des Clients hat Vortritt
    CHECK_FALSE(EquipInPause(true, false, false, 1000, 60000));                 // ohne Pause läuft der Zeitgeber des Spiels
    CHECK_FALSE(EquipInPause(true, true, true, 1000, 60000));                   // der Schritt lief schon
    CHECK_FALSE(EquipInPause(false, true, false, 1000, 60000));                 // nur der Host
}
