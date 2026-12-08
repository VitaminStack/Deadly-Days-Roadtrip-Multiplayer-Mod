# client-powerup-anzeige: Power-up-Slot im HUD des Clients bleibt leer

Im Code behoben, auf einem PC mit zwei Instanzen belegt (08.12.2026); die Bestätigung zu zweit ist offen. Gefunden im Live-Test zu zweit am 08.12.2026 (Build `26786272`, Mod-Version 34, `main` `4d4e132`).

## Reproduktion

Zwei PCs. Der Client nimmt ein Power-up auf. Der Host legt es in den Slot des Clients (`Power-up: POD_Explosive vom Host in den Slot des
Clients gelegt (true)`), die Taste löst es aus (`beim Client ausgelöst, der Host bucht die Wirkung`). Der Slot unten links im HUD des
Clients bleibt aber leer, schon beim ersten Power-up. Davor steht `Power-up: Tasten beim Client nachgebunden (true)` (#418).

Ein PC, zwei Instanzen, ohne echte Eingaben: wie in der [Fallakte zur Taste](client-powerup-taste.md#reproduktion). `powerups.py <client-pid>`
zeigt je Slot-Leiste Controller, PlayerState und ob ihr Inventar zum eigenen passt.

## Belege

- [Belegt, Messung, nur lesend im laufenden Client des Live-Tests] Die eigene Figur hat einen Slot mit `POD_Heal`, die Tasten sind
  gebunden (7 Bindungen). Es gibt eine Slot-Leiste `WP_ActivePowerUpBar_C` (Index 0, Outer die GameInstance, Container da). Sie hat
  **keinen Controller** und kein Inventar. Das `LocalCoopSubsystem` führt unter Index 0 den jetzigen PlayerController des Clients, dieser
  hat seinen PlayerState mit Inventar.
- [Belegt, Code] Die Leiste bindet sich beim Aufbau: Controller ihres Index über das `LocalCoopSubsystem` (bei Index -1 der besitzende
  Spieler), muss ein `DDPlayerController` sein; dann dessen PlayerState, dessen `ActivePowerupInventory`; sie hört auf
  `OnPowerupSlotsChanged` und baut die Slots auf. Fehlt der Controller, bleibt die Leiste leer, ohne Wiederholung. Fehlt nur der
  PlayerState, wartet sie auf eine Meldung des Controllers. Im Spielcode sendet sie nur `InitPlayerState`; die Leiste meldet sich dort nur
  an und ab.
- [Belegt, Code] `ADDPlayerController::InitPlayerState` bindet die Power-up-Tasten und sendet danach diese Meldung. Beim Netz-Client läuft
  `InitPlayerState` nicht (dieselbe Ursache wie bei der Taste in #418).
- [Belegt, Code] Neu gebunden wird die Leiste sonst nur über `OnCoopPlayerJoined(Index, Controller)` des `LocalCoopSubsystem`, bei
  gleichem Index. Jede Bindung löst vorher die alte (Inventar, Controller, Eingaben) und leert den Container; doppelt gebunden wird nie.
- [Belegt, Log und Tester, derselbe Live-Test] Beim ersten Beitritt, nach der Reise in die Mission und nach den Reisen in Tag 2 und 3
  stand `Tasten beim Client nachgebunden (true)`, und der HUD-Slot blieb leer. Nach einem Wiederbeitritt in die laufende Mission (kurzer
  Internetausfall, neuer Weltwechsel im selben Prozess) fehlte diese Zeile, das Spiel hatte also selbst gebunden, und der HUD zeigte das
  nächste Power-up. Der leere Slot tritt genau dann auf, wenn das Spiel die Taste nicht selbst bindet.
- [Belegt, Spiel, ein PC, Logzeile mit Grund] Beim Beitritt in der MetaBase, nach der Reise über die Routenkarte in Tag 1 und Tag 2 hatte
  die Leiste den **eigenen Controller, aber nicht dessen Inventar**: Sie wurde gebaut, bevor der PlayerState da war, und wartete auf die
  Meldung aus `InitPlayerState`. In Tag 2 hatte das Spiel die Taste selbst gebunden, die Leiste trotzdem nicht. Der leere Slot hängt also
  nicht nur am fehlenden Binden der Taste.
- [Offen] Warum die Leiste im Live-Test gar keinen Controller hatte (Lookup über das `LocalCoopSubsystem` schlug beim Aufbau fehl), ist
  nicht gemessen. Der Fix deckt beide Fälle ab, er prüft den Zustand der Leiste, nicht die Reihenfolge.

## Umsetzung

Prüfliste aus `docs/ARCHITECTURE.md`:

- Lokal bleibt beim Client: die native Leiste mit ihrer Bindung, ihrem Aufbau und ihren Änderungsmeldungen. Gefüllt und geleert wird der
  Slot weiter wie bisher (Slot-Stand des Hosts `0xE00`, Auslösen `0xE01`); die Leiste folgt dem lokalen Inventar.
- Geteilt wird nichts Neues; keine neue Nachricht, keine neue Mod-Version, keine neue RVA.
- Der Client meldet der Leiste den Beitritt selbst nach (`OnCoopPlayerJoined` per ProcessEvent, mit ihrem Index und seinem Controller),
  wenn Controller, PlayerState und Inventar da sind und die Leiste nicht das eigene Inventar zeigt (`BindOwnPowerUps` in
  `src/Game/PowerUpPatches.cpp`, Regel `PowerUp::BarNeedsBinding` in `src/Game/PowerUpPolicy.h`). Nur Leisten mit Index 0 oder -1 und ohne
  anderen lebenden Controller. Prüfung alle 500 ms; die Leisten sucht eine über 16 Takte verteilte Suche, neu bei jedem neuen Inventar
  (Reise, Wiederbeitritt) und alle 3 s, solange keine gefunden ist. Misslingt das Binden, frühestens nach 5 s wieder.
- Log einmal je Leiste und neuem Inventar: `Power-up: Slot-Leiste beim Client an das eigene Inventar gebunden (true), das Spiel hatte sie
  ohne Controller gelassen` (oder `an den eigenen Controller ohne dessen Inventar gebunden`, `an einen anderen, nicht mehr lebenden
  Controller gebunden`).
- `DDCOOP_POWERUPS_NATIVE=1` schaltet auch das ab.
- Getestet in `tests/GameTests/PowerUpPolicyTests.cpp`.

## Spieltest auf einem PC

Zwei Sitzungen: `Start-Session.ps1 -Mod -Tunnel Lobby -Godmode -Map /Game/Maps/DDDynamic_Map -Brief` mit direkter Reise (`travel`) und
`Test-Rejoin.ps1 -Rounds 2`; dann `Start-Session.ps1 -Mod -Tunnel Lobby -Godmode -Brief`, `Start-Run.ps1 -Seed 20795`, Reise über die
Routenkarte in Tag 1 und Tag 2 (`Travel-Day.ps1 … -Stay`, dazwischen `Complete-RoundEnd`) und `Test-Rejoin.ps1 -Rounds 1`. Power-up per
`!shop powerup BP_PowerupVaccuum_C 1 150` (Host), Auslösen per `!shop powerup key 0` (Client), Bilder per `Game-Input.ps1 Client shot`.

- Nach jedem Beitritt, jeder Reise und jedem Wiederbeitritt zeigt die Leiste das eigene Inventar (`powerups.py`: „Inventar passt“). Sechsmal
  band der Client nach, bei zwei Wiederbeitritten band das Spiel selbst.
- Der HUD-Slot des Clients zeigt den Staubsauger mit Taste 1: nach Beitritt, direkter Reise und Wiederbeitritt sowie in Tag 1 und, mit
  vollem Slot über die Routenkarte mitgenommen, in Tag 2. Nach dem Auslösen ist er leer, der Host bucht.
- Ein Wiederbeitritt leert den Slot auf beiden Seiten; Power-ups gibt der Host beim Wiederbeitritt bekanntlich nicht zurück
  (`wiedereintritt-inventar`), nicht Teil dieses Falls.
- Keine Fehler im Log. Die Takt-Warnungen „Sync hielt den Frame ~10 ms auf“ alle 5 s stehen ebenso in Logs vom 03.12.2026, also vor dieser
  Änderung.

## Nächster Schritt

Test zu zweit mit echter Taste: Slot im HUD des Clients nach dem Aufnehmen sichtbar, nach dem Auslösen leer, auch nach Reise und
Wiederbeitritt. Im Client-Log steht dann `Slot-Leiste beim Client an das eigene Inventar gebunden (true)`.

## Abnahme

Der Client sieht ein aufgenommenes Power-up im HUD-Slot, nach dem Auslösen ist der Slot leer, auch nach einer Reise und einem
Wiederbeitritt.
