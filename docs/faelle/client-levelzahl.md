# client-levelzahl: Levelzahl im HUD des Clients fehlt nach Hot Join

Abgesichert ohne neue Nachricht, `ModVersion` bleibt 29; der Auslöser im Live-Test ist nicht nachgestellt. Die Mod prüft beim Client jetzt jeden Takt den Text der Levelzahl
(`WP_PlayerOverlay_C.DisplayLevel`) gegen den Host-Level und setzt ihn neu, wenn das Spiel ihn selbst überschrieben hat. Auf einem PC mit zwei
Instanzen geprüft, der Test zu zweit steht aus.

## Reproduktion

Ein PC, zwei Instanzen: `Start-Session.ps1 -Build -Mod -Tunnel Lobby -Map /Game/Maps/DDDynamic_Map -Godmode -Brief`, beim Host
`Send-GameConsole <host-pid> '!cheats'` und `'DD_CheatAddExperience 25000'` (Level 22), dann Hot Join mit `Restart-Instance.ps1 -Brief`.
Der Hot Join allein zeigte die Zahl auch ohne Fix richtig (Level 8, 34, 63; bei 34 mit offener Belohnungswahl). Den Fehler zeigt
erst ein natives Überschreiben der Zahl beim Client nach dem Einstieg, im Test nachgestellt, indem `DisplayLevel` in der Testinstanz auf „1“
gesetzt wurde (das schreibt `UpdateLevel(1)` des Spiels aus dem lokalen Levelsystem).

## Belege

- [Gemeldet] Live-Test 01.12.2026, zwei PCs, Mod-Version 29: Nach Neustart und Hot Join direkt in `DDDynamic_Map` (Tag 5, Nacht, Labyrinth-Karte)
  waren Inventar und XP-Leiste da, die Levelzahl im HUD war weg („mein level war weg“). Nachfrage beim Nutzer am selben Tag:
  Das HUD zeigte nicht gar keine Zahl, sondern eine falsche, nämlich 1. Das Client-Log meldet 0,5 s nach dem Einstieg
  `XP-Anzeige: Host-Level 29 … 1 HUD(s)`, 70 s später 30 bis 33. Danach öffneten und schlossen sich beim Client mehrere
  Belohnungspanels (Airdrop-Auswahl Sitzung 28, 29, 30 …) ohne weiteren Levelwechsel.
- [Belegt, SDK und Spiel] Die Zahl ist `LevelText` (`UDynamicTextBlock`) im `WP_PlayerOverlay_C`. Ihr `TextDelegate` hängt an einem
  `TextBinding` mit Quelle `WP_PlayerOverlay_C` und Pfad `DisplayLevel` (FString). Was in `DisplayLevel` steht, zeigt das HUD.
- [Belegt, Kismet-Leser] `UpdateLevel` (3 Anweisungen) ruft nur `Conv_IntToString`, `SetupLevel` ruft `GetSharedLevelSystemForContext`,
  `GetCurrentLevel` und `Conv_IntToString`. [Vermutung, aus Aufrufliste und Messung] Beide schreiben `DisplayLevel`: Nach `UpdateLevel` der Mod
  steht dort der Host-Level, beim Aufbau des Overlays setzt das Spiel „1“. Die Mod ruft `UpdateLevel` mit dem Host-Level.
- [Belegt, Spiel] Das lokale Levelsystem des Clients (`ADDMissionGameState.LevelSystem`) steht nach dem Hot Join auf Level 1 (Host 63).
  Bei einem Client nach einer Route stand es auf Level 1 mit 30 lokalen XP; woher diese XP kamen, ist offen.
- [Belegt, Spiel] Zeitverlauf beim Hot Join (alle 20 ms gelesen): Das Overlay entsteht mit `DisplayLevel` leer, 20 ms später setzt das
  Spiel „1“, rund 200 ms später setzt die Mod den Host-Level. Ohne weiteres Überschreiben bleibt der Wert.
- [Belegt, Spiel, alter Stand] Wird `DisplayLevel` danach auf „1“ gesetzt, bleibt die Zahl so: Die Mod rief `UpdateLevel` nur, wenn sich der
  Host-Level gegenüber ihrem letzten Aufruf änderte (`WidgetRef::Level`).
- [Belegt, Spiel, mit Fix] Hot Join bei Host-Level 22: Client und Host zeigen 22 (PrintWindow). Danach `DisplayLevel` beim Client auf „1“
  gesetzt: 140 ms später wieder 22, Log `XP-Anzeige: Levelzahl im HUD zeigte '1' statt 22, neu gesetzt`.
- [Gemeldet, passt zum Befund] Die angezeigte 1 ist genau der Level des lokalen Levelsystems beim Client. Die Zahl war also nicht
  verdeckt, sondern `DisplayLevel` stand auf „1“; diesen Fall korrigiert der Fix.
- [Vermutung] Im Live-Test hat ein nativer Ablauf beim Client nach dem ersten Abgleich die Zahl aus dem lokalen Levelsystem neu gesetzt (etwa
  `SetupLevel` nach `CheckPlayerState`, das Schließen eines Belohnungspanels oder `OnLevelChanged` des lokalen Levelsystems). Auf einem PC
  nicht ausgelöst durch Hot Join (Level 8, 34, 63) und Hot Join mit offenem Belohnungspanel. Nicht geprüft: Schließen des Panels beim Client,
  Nachtbeginn (die Uhr stand hinter dem Panel), Astronaut als Figur des Clients, Start ohne Spike.

## Prüfliste ([ARCHITECTURE.md](../ARCHITECTURE.md#verbindliches-architekturprinzip-lokal-zuerst-minimal-synchronisieren))

- **Was bleibt lokal?** Das HUD des Clients und sein natives `UpdateLevel`. Das lokale Levelsystem des Clients bleibt unberührt.
- **Was wird geteilt?** Nichts Neues. Der Host-Level kommt wie bisher im Fortschritts-Snapshot.
- **Wer entscheidet?** Der Host über den Level. Der Client zeigt nur an.
- **Welcher Weg wird wiederverwendet?** `ShowSharedProgress` in `src/Game/ProgressAdapter.cpp`, derselbe Aufruf `UpdateLevel`.

## Umsetzung

`ShowSharedProgress` liest je Takt `DisplayLevel` über `Reflection::Property` (StrProperty, beim Build `26786272` bei `0x3F8`) und ruft
`UpdateLevel`, wenn der Text nicht genau den Host-Level zeigt (`LevelTextShows` in `src/Game/ProgressPolicy.h`, getestet in
`tests/GameTests/ProgressPolicyTests.cpp`). Ist das Feld nicht lesbar, bleibt das alte Verhalten (Aufruf nur bei Levelwechsel). Eine
Korrektur nach einem schon gesetzten Wert schreibt höchstens fünfmal je Prozess die Logzeile
„XP-Anzeige: Levelzahl im HUD zeigte '…' statt N, neu gesetzt“.

## Offen

- Test zu zweit, am besten mit Levelaufstiegen und Belohnungswahl nach dem Hot Join. Erwartet: die Korrekturzeile mit '1' und danach
  die Zahl des Hosts im HUD.
- Herkunft der lokalen XP des Clients.
