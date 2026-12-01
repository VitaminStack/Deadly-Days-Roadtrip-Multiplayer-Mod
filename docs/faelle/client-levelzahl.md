# client-levelzahl: Levelzahl im HUD des Clients fehlt nach Hot Join

Behoben ohne neue Nachricht, `ModVersion` bleibt 29. Die Mod prüft beim Client jetzt jeden Takt den Text der Levelzahl
(`WP_PlayerOverlay_C.DisplayLevel`) gegen den Host-Level und setzt ihn neu, wenn das Spiel ihn selbst überschrieben hat. Auf einem PC mit zwei
Instanzen geprüft, der Test zu zweit steht aus. Den Auslöser im Live-Test kennen wir nicht sicher, siehe Offen.

## Reproduktion

Ein PC, zwei Instanzen: `Start-Session.ps1 -Build -Mod -Tunnel Lobby -Map /Game/Maps/DDDynamic_Map -Godmode -Brief`, beim Host
`Send-GameConsole <host-pid> '!cheats'` und `'DD_CheatAddExperience 25000'` (Level 22), dann Hot Join mit `Restart-Instance.ps1 -Brief`.
Der Hot Join allein zeigte die Zahl auch ohne Fix richtig (Level 8, 34, 63; auch während der Belohnungswahl des Hosts). Den Fehler zeigt
erst ein natives Überschreiben der Zahl beim Client nach dem Einstieg, im Test nachgestellt, indem `DisplayLevel` in der Testinstanz auf „1“
gesetzt wurde (das schreibt `UpdateLevel(1)` des Spiels aus dem lokalen Levelsystem).

## Belege

- [Gemeldet] Live-Test 01.12.2026, zwei PCs, Mod-Version 29: Nach Neustart und Hot Join direkt in `DDDynamic_Map` (Tag 5, Nacht, Labyrinth-Karte)
  waren Inventar und XP-Leiste da, die Levelzahl im HUD fehlte („mein level war weg“). Das Client-Log meldet 0,5 s nach dem Einstieg
  `XP-Anzeige: Host-Level 29 … 1 HUD(s)`, 70 s später 30 bis 33.
- [Belegt, SDK und Spiel] Die Zahl ist `LevelText` (`UDynamicTextBlock`) im `WP_PlayerOverlay_C`. Ihr `TextDelegate` hängt an einem
  `TextBinding` mit Quelle `WP_PlayerOverlay_C` und Pfad `DisplayLevel` (FString). Was in `DisplayLevel` steht, zeigt das HUD.
- [Belegt, Kismet-Leser] `UpdateLevel(NewLevel)` setzt nur `DisplayLevel = Conv_IntToString(NewLevel)`. `SetupLevel` liest
  `GetSharedLevelSystemForContext` → `GetCurrentLevel` und setzt ebenso `DisplayLevel`. Die Mod ruft `UpdateLevel` mit dem Host-Level.
- [Belegt, Spiel] Das lokale Levelsystem des Clients (`ADDMissionGameState.LevelSystem`) steht nach dem Hot Join auf Level 1 (Host 63).
  Bei einem Client nach einer Route stand es auf Level 1 mit 30 lokalen XP; woher diese XP kamen, ist offen.
- [Belegt, Spiel] Zeitverlauf beim Hot Join (alle 20 ms gelesen): Das Overlay entsteht mit `DisplayLevel` leer, 20 ms später setzt das
  Spiel „1“, rund 200 ms später setzt die Mod den Host-Level. Ohne weiteres Überschreiben bleibt der Wert.
- [Belegt, Spiel, alter Stand] Wird `DisplayLevel` danach auf „1“ gesetzt, bleibt die Zahl so: Die Mod rief `UpdateLevel` nur, wenn sich der
  Host-Level gegenüber ihrem letzten Aufruf änderte (`WidgetRef::Level`).
- [Belegt, Spiel, mit Fix] Hot Join bei Host-Level 22: Client und Host zeigen 22 (PrintWindow). Danach `DisplayLevel` beim Client auf „1“
  gesetzt: 140 ms später wieder 22, Log `XP-Anzeige: Levelzahl im HUD zeigte '1' statt 22, neu gesetzt`.
- [Vermutung] Im Live-Test hat ein nativer Ablauf beim Client nach dem ersten Abgleich die Zahl aus dem lokalen Levelsystem neu gesetzt (etwa
  `SetupLevel` nach `CheckPlayerState` oder `OnLevelChanged` des lokalen Levelsystems). Auf einem PC nicht ausgelöst: weder durch Hot Join
  noch durch Belohnungswahl oder Nachtbeginn.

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

- Test zu zweit. Erscheint dort die Korrekturzeile, nennt sie den Wert, den das Spiel gesetzt hatte. Fehlt die Zahl trotz richtigem
  `DisplayLevel`, ist die Ursache eine andere (Sichtbarkeit oder ein anderes Widget).
- Herkunft der lokalen XP des Clients.
