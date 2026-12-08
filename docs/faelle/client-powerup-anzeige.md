# client-powerup-anzeige: Power-up-Slot im HUD des Clients bleibt leer

Im Code behoben, Spieltest offen. Gefunden im Live-Test zu zweit am 08.12.2026 (Build `26786272`, Mod-Version 34, `main` `4d4e132`).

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
  PlayerState, wartet sie auf eine Meldung des Controllers, die nur `InitPlayerState` sendet.
- [Belegt, Code] `ADDPlayerController::InitPlayerState` bindet die Power-up-Tasten und sendet danach diese Meldung. Beim Netz-Client läuft
  `InitPlayerState` nicht (dieselbe Ursache wie bei der Taste in #418).
- [Belegt, Code] Neu gebunden wird die Leiste sonst nur über `OnCoopPlayerJoined(Index, Controller)` des `LocalCoopSubsystem`, bei
  gleichem Index. Jede Bindung löst vorher die alte (Inventar, Controller, Eingaben) und leert den Container; doppelt gebunden wird nie.
- [Belegt, Log und Tester, derselbe Live-Test] Beim ersten Beitritt, nach der Reise in die Mission und nach den Reisen in Tag 2 und 3
  stand `Tasten beim Client nachgebunden (true)`, und der HUD-Slot blieb leer. Nach einem Wiederbeitritt in die laufende Mission (kurzer
  Internetausfall, neuer Weltwechsel im selben Prozess) fehlte diese Zeile, das Spiel hatte also selbst gebunden, und der HUD zeigte das
  nächste Power-up. Der leere Slot tritt genau dann auf, wenn das Spiel die Taste nicht selbst bindet.
- [Vermutung] Die Leiste entsteht beim Netz-Client, bevor sein PlayerController samt PlayerState bereit ist, und die Beitrittsmeldung
  für Index 0 kam davor oder gar nicht. Beim Wiederbeitritt sind Controller und PlayerState wohl schon da, wenn HUD und Inventar
  entstehen. Die Reihenfolge ist nicht gemessen, für den Fix ohne Belang: Er prüft den Zustand der Leiste, nicht die Reihenfolge.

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
  ohne Controller gelassen`.
- `DDCOOP_POWERUPS_NATIVE=1` schaltet auch das ab.
- Getestet in `tests/GameTests/PowerUpPolicyTests.cpp`.

## Nächster Schritt

Spieltest auf einem PC mit zwei Instanzen, dann zu zweit: Slot im HUD des Clients nach dem Aufnehmen sichtbar, nach dem Auslösen leer,
auch nach Reise und Wiederbeitritt.

## Abnahme

Der Client sieht ein aufgenommenes Power-up im HUD-Slot, nach dem Auslösen ist der Slot leer, auch nach einer Reise und einem
Wiederbeitritt.
