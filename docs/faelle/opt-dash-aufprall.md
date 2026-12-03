# opt-dash-aufprall: Client hört keinen Aufprall, wenn er mit dem Dash gegen ein Objekt prallt

## Reproduktion

Gemeldet im Live-Test vom 07.11.2026 ([Client-Darstellung](../archive/GAME_ANALYSIS.md#client-darstellung-im-live-spiel-am-07112026-todo-client-optik)),
ohne Angabe des Objekts. Nachgestellt am 28.11.2026, Build `26786272`, ein PC mit zwei Instanzen (`Start-Session.ps1 -Mod -Tunnel Lobby
-Godmode`), Mission Tag 1 über die Routenkarte ohne Eingaben. Dodges ohne Eingabegerät über die neue Testhilfe `!shop dash <x> <y>`,
Ton der Spielprozesse aus, **gezählt, nicht gehört** (`!fx`, `!fx events <Klasse>`, `!fx stack destruct`).

## Belege

- [Belegt, Speicher] `GA_Dash` selbst spielt keinen Ton und hat keine Trefferlogik. `player_dash` kommt aus dem GameplayCue
  `GCN_DashParticles_C` (Dash-Start). Ein Ton beim Aufprall entsteht nur am getroffenen Objekt: zerstörbare Hindernisse
  (`ChaosDestructibleActor`, Feld `BreakSoundEvent`, etwa `destruct_Wood`) und Power-up-Kisten.
- [Belegt, Disassembly] Der native Bruch (`HandleChaosBreakEvent`) spielt `BreakSoundEvent` nur, wenn das Objekt in dieser Instanz gerade
  gerendert wurde (`WasRecentlyRendered`). Außerhalb der gemeinsamen Kamera bleibt ein Bruch auf jeder Seite stumm, auch ohne Mod.
- [Belegt] Hindernisse, beide Figuren im Bild: Ein leichtes Hindernis zerbricht beim Dash des Clients und beim Dash des Hosts auf beiden
  Seiten, `destruct_Wood` je 1 / 1 (Host / Client). Ein schweres Hindernis beim Dash des Clients ebenso 1 / 1. Hier fehlt nichts.
- [Belegt] Power-up-Kisten (`BP_PowerUpCrate_C` mit angehängter `BP_ChaosDestructable_PowerUp_C`): **Vorher**, Dash des Clients in zwei
  Kisten: Host 2 / Client 0 je Kiste. Dash des Hosts in eine Kiste: Host 2 / Client 0. Der Host spielt zwei Starts zugleich, den Ton aus dem
  Kisten-Graphen und den nativen Bruchton.
- [Belegt, Bytecode und Ereignisse] Im Kisten-Graphen bucht `ReceiveAnyDamage` hinter `HasAuthority` Ton und Beute. Der zuverlässige
  Multicast `ShowEffect` wendet Punktschaden auf `DestructablePowerUp` an, das löst Bruch und nativen Bruchton aus. Beim Client kommt
  `ShowEffect` je Kiste genau einmal an, `DestructablePowerUp` ist dort aber leer.
- [Belegt] Ursache für die leere Referenz ist die Mod selbst: `BeginDeferredSpawnHook` in `src/Game/ClientPatches.cpp` unterdrückt die
  lokale Kopie der zerstörbaren Kiste, weil dieselbe vom Host repliziert ankommt. Die Referenz auf die replizierte Kopie von Hand gesetzt
  (Testinstanz): kein Punktschaden, kein Bruch, kein Ton beim Client. Der native Weg hilft also nicht.

## Fix

`src/Game/CrateSoundPatches.cpp`, nur beim Client: Ein Beobachter am vorhandenen ProcessEvent-Hook erkennt das empfangene
`BP_PowerUpCrate_C.ShowEffect` und spielt den `BreakSoundEvent` der zerstörbaren Kiste (aus ihrem Klassen-Defaultobjekt) einmal am Ort der
Kiste, wie der Graph des Hosts. Regeln `CrateBreakSoundLocal` und `CrateBreakSoundRepeated` in `src/Game/PatchPolicy.h`, Tests in
`tests/GameTests/PatchTests.cpp`. Keine Nachricht, kein neuer Hook, keine `ModVersion`-Erhöhung. Schaden, Beute und Bruch bleiben beim Host.
Die Beobachterliste in `WidgetPatches.cpp` hat jetzt 8 statt 6 Plätze.

**Nachher** (gleicher Aufbau): Dash des Clients in drei Kisten: Host 2, 3, 2 / Client 1, 1, 1. Dash des Hosts in eine Kiste: Host 4 /
Client 1. Mit `-NetProfile Internet` zwei Kisten: Host 2 / Client 1, obwohl die Client-Figur die Box lokal 10- und 14-mal traf. Je Kiste
eine Logzeile „Kiste: Client spielt den Bruchton einer Power-up-Kiste lokal (destruct_Wood)“. Die zusätzlichen Starts des Hosts tragen in
`!fx stack destruct` die Aufrufkette des nativen Bruchs (`HandleChaosBreakEvent`), nicht die der Mod; im Host-Log steht keine
„Kiste:“-Zeile. Die Mod spielt beim Host also nichts zusätzlich. Gegentest mit dem Endstand (Suche mit wachsendem Abstand, Event als `Objects::Ref`): Client-Dash in eine
Kiste, Client 1 mit Logzeile, alle Starts des Hosts mit nativer Aufrufkette.

## Hypothesen

- **[Vermutung]** Das im Live-Test gemeldete Objekt war eine Power-up-Kiste. Bei Hindernissen war auf dem aktuellen Stand keine Lücke messbar.
- Der Client hört einen Ton (der Host zwei gleichzeitige Starts desselben Ereignisses), und die Kiste verschwindet beim Client ohne Bruchstücke.
  Den Bruch selbst nachzustellen wäre eine eigene Aufgabe.

## Nebenbefunde, nicht behoben

- Beim eigenen Dash zählte der Client `player_dash` in vielen Messfenstern zweimal, der Host einmal (nicht ausgezählt, nicht untersucht).
- Dash des Hosts durch ein schweres Hindernis: Es zerbrach nur beim Client, beim Host blieb es stehen.
- Bei zwei Kisten-Versuchen zählte der Host einen oder zwei native Bruchtöne mehr, die der Client nicht hatte. **[Vermutung]** Weitere
  zerstörbare Objekte im Weg, die nur beim Host zerbrachen; nicht geklärt.

## Nächster Schritt

Bestätigungstest auf zwei PCs (siehe [Bestätigungstests ausstehend](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues?q=is%3Aissue+label%3Aspieltest-offen)): Der Client dasht in drei
Power-up-Kisten und hört den Bruchton je Kiste einmal, der Host unverändert. Zum Vergleich ein Dash in ein Hindernis.

## Abnahme

Der Client hört beim Aufprall seines Dashes auf eine Power-up-Kiste den Bruchton genau einmal, der Host unverändert. Auf einem PC belegt (siehe
oben); offen ist der Bestätigungstest auf zwei PCs.
