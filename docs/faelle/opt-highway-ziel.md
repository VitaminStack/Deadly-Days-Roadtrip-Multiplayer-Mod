# opt-highway-ziel: Im Event „Räume den Highway!“ kein Benzin, Ziel 2/10

Ergebnis: kein Zählfehler. Das Ziel zählt nur beim Host, der Client zeigt denselben Stand, auch wenn die Client-Figur räumt.
Benzin gibt es in dieser Zone nativ erst als Belohnung nach dem Abschluss. Offen ist nur die Prüfung zu zweit bis zum Rundenende.

## Reproduktion

Ein PC, zwei Instanzen. In PowerShell
`DDCOOP_TEST_MAP_PROFILE=/Game/Map_Generation/Blueprints/MapEvents/HighwayBlockage/MGP_HighwayBlockage.MGP_HighwayBlockage` setzen, dann
`Start-Session.ps1 -Build -Mod -Tunnel Lobby -Godmode -Map /Game/Maps/DDDynamic_Map -Brief`.
Trümmer per `!shop to <x> <y>` an der Client-Figur anfahren, siehe [TESTING](../TESTING.md) („Blockade-Zonen ohne Eingaben“).

## Belege

- [Gemeldet] Live-Test 13.11.2026 (zwei PCs, Build `26495302`, Mod-Version 12): kein Benzin, Bild „2/10“; die Runde endete 22 s nach
  Dev-Aktionen des Hosts. Mod 12 kannte `0xD00` noch nicht, der Client hatte damals keine Zielleiste.
- [Belegt, SDK] Das Ziel gehört zu `HighwayBlockageEventComponent` (erbt von `BlockadeEventComponent`) und zählt geräumte Trümmer
  (`OnDebrisWasDestroyed`). Die Trümmer sind `BP_DestroyableDebris_*_C`, Unterklassen von `BP_EnvironmentObjectLootspot_C`.
- [Belegt, Code] Beim Client unterdrückt `ClientPatches.cpp` (`BlockadeLoadingFinishedHook`) den Blockadenstart, der Ziel und Gegner anlegt.
  Der Host meldet jedes laufende Nicht-Boss-Ziel als `0xD00`, der Client nimmt die Klasse aus `BlockadeEventComponent.ObjectiveClass`.
- [Belegt, Spiel, 06.12.2026, `26786272`, ein PC, zwei Instanzen] Die Trümmer stehen beim Host mit Rolle Authority und repliziert,
  beim Client dieselben drei mit Rolle SimulatedProxy (`objects.py --list LootSpot`). Ziel auf beiden Seiten „0 von 3“.
- [Belegt, Spiel] Die Client-Figur räumte allein zwei Trümmer, die Host-Figur stand rund 2000 Einheiten entfernt. Host-Log
  „Zonenziel Host: BP_HighwayDestroyObjective_C 2 von 3“, Client-Log 0,5 s später „Zonenziel: 2 von 3“; der Trümmer verschwand auf
  beiden Seiten. Nach dem dritten: Host „kein laufendes Ziel mehr“, Client „Leiste entfernt (Host meldet kein Ziel mehr)“.
- [Belegt, Spiel] Erst mit dem Abschluss spawnt der Host neun `BP_FuelLoot_C`. Die Client-Figur sammelte alle, Tank danach auf beiden
  Seiten 190 von 120 (`day_state.py`).
- [Belegt, Spiel] Anzeigefehler daneben: Beim Client stehen die neun Kanister auf einem Punkt an der Figur und sind im Bild nicht zu
  sehen, beim Host liegen sie verstreut. Eigenes Issue #458 (`benzin-ausstoss-client`).

## Hypothesen

- [Widerlegt] Der Client zählt Trümmer anders als der Host: Es gibt nur die Trümmer und das Ziel des Hosts.
- [Widerlegt] Kein Benzin ist ein Fehler der Mod: Benzin ist die Belohnung des Ziels, vorher gibt es keins.
- [Vermutung] Rundenende danach regulär (Tank voll, Busflucht). Prüfidee: zu zweit bis zum Bus spielen. Auf einem PC blockierte die
  Belohnungsauswahl nach dem Stufenaufstieg den weiteren Lauf ohne echte Eingaben.

## Nächster Schritt

Spieltest zu zweit: Highway-Zone räumen, Benzin sammeln, Runde über den Bus beenden.

## Abnahme

Zu zweit zählt das Ziel bei Host und Client gleich, das Benzin kommt nach dem Abschluss, die Runde endet regulär.
