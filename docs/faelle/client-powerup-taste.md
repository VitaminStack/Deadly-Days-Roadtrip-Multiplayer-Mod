# client-powerup-taste: Power-ups beim Client nach dem ersten nicht mehr aufnehmbar

Behoben im Code am 02.12.2026, ohne Laufzeitprüfung; Bestätigung auf zwei PCs offen. Gefunden im Live-Test am 02.12.2026 (zwei PCs,
Build `26786272`, Mod-Version 30, `main` `7f7ae99`), Meldung des Clients: „power ups sind client seitig nicht aufnehmbar“.

## Reproduktion

Zwei PCs, Client nimmt bei vollem Leben ein Dosenessen auf. Es geht in den einzigen Slot. Danach bleiben Staubsauger, Energy Drink,
Dynamit und jedes weitere Dosenessen bei vollem Leben an der Client-Figur liegen. Die Power-up-Taste des Clients bewirkt nichts.

## Belege

- [Belegt, Log] Erster Live-Test, Client-Log: Um 18:41:32 UTC legt der Host `POD_Heal` in den Slot des Clients. Danach steht bis zum Ende
  weder `beim Client ausgelöst` noch `aus dem Slot genommen`, der Slot wurde also nie frei. Das zweite `POD_Heal … gelegt` um 18:44:37 ist
  kein neues Power-up: 3 s vorher endete eine Reise, die Slots des Clients sind in der neuen Welt leer, und der Host zeigt seinen Stand neu.
- [Belegt, Log] Zweiter Live-Test am selben Abend (Mod-Version 32): dasselbe Muster. Nach dem ersten `POD_Heal` um 19:48:14 folgt jede der
  sechs weiteren `gelegt`-Zeilen unmittelbar auf eine Reise, und der Slot wird wieder nie frei.
- [Belegt, Code] Dass nach 18:41:31 keine `Aufsammeln`-Zeile mehr erscheint, beweist nichts: Die Zeile steht nur bei den ersten drei
  Aufrufen je Prozess (`PowerUpLootHook` in `src/Game/InventoryPatches.cpp`). Die drei Zeilen kamen im Abstand von je 7 ms; ob von
  einem oder mehreren Objekten, zeigt das Log nicht.
- [Belegt, Messung, nur lesend im laufenden Client] Die Client-Figur hat Leben 130 von 130. Ihr Inventar hat einen Slot, darin
  `POD_Heal`. Ein weiteres `BP_PowerUpHealth_C` mit Sofortwirkung liegt 330 Einheiten neben ihr, innerhalb des Loot-Radius 675.
- [Belegt, Messung] Am Inventar der eigenen Figur ist `BoundInputComponent` leer, die Liste der Bindungen auch. Der PlayerController
  des Clients hat einen PlayerState, dieser ist Besitzer des Inventars, und ein InputComponent ist da. Automatisches Benutzen ist an
  diesem Inventar aus (beide Schalter 0). Ob das die Einstellung des Spielers ist oder nie gesetzt wurde, ist nicht geklärt.
- [Belegt, Code] Natives Verhalten bei vollem Slot (`APowerUpLoot::Loot_Implementation`): Sofort aktivieren, wenn die Definition es
  will und die Blueprint-Prüfung zustimmt; sonst `TryAddPowerup` in einen freien Slot; sonst bleibt das Power-up liegen und bekommt
  `CantBeLootedCooldown`. Ein voller Slot sperrt also auch ohne Mod jedes Slot-Power-up und jedes Dosenessen, das nicht sofort wirkt.
  Frei wird der Slot über die Taste oder das automatische Benutzen. `TryActivateSlot` prüft dabei kein Leben, nur Sperr-Tag,
  Gamepad und Abklingzeit.
- [Belegt, Code] Die Taste bindet `UActivePowerupInventory` an das InputComponent des PlayerControllers, dem der PlayerState gehört.
  Das geschieht nur in drei Fällen: in `InitPlayerState` des Controllers, das beim Netz-Client sofort endet; in `BeginPlay` des Inventars,
  wenn der Besitzer des PlayerStates schon diesen PlayerState führt; und in `SetupInputComponent`, wenn der PlayerState schon da ist. Beim
  Netz-Client kommt der PlayerState per Replikation, oft nach beiden Zeitpunkten. Dann wird nie gebunden. Gelöst wird die Bindung nur
  in `EndPlay`.
- [Belegt, Log] Im Live-Test vom 28.11.2026 meldete der Client `beim Client ausgelöst`. Die Bindung gelang dort, es ist also eine
  Reihenfolgefrage und kein fester Fehler.

## Hypothesen

- [Belegt] Ursache: Die Taste ist beim Client ungebunden. Der Slot mit dem Dosenessen bleibt darum voll, und ohne Mod würde ein
  ebenso voller Slot alles Weitere sperren. Ohne Mod tritt das nicht auf, weil das Spiel nur lokalen Coop kennt und dort immer bindet.
- [Widerlegt] Der Host bucht das Aufsammeln der Client-Figur nicht mehr: Er hat ihren Slot wie der Client mit `POD_Heal` voll und
  lehnt nach der nativen Regel ab.
- [Offen] Die Host-Figur stand mit Leben 105 von 130 rund 180 Einheiten neben demselben Dosenessen, ohne es aufzunehmen. Gelesen wurde
  nur die Sicht des Clients, das Host-Log fehlt. Nicht Teil dieses Falls.

## Umsetzung

Prüfliste aus `docs/ARCHITECTURE.md`:

- Lokal bleibt beim Client: die native Bindung der Tasten und das native Auslösen (`TryActivateSlot`) mit Klang, Anzeige und Leeren des
  Slots, gemeldet wie bisher über `0xE01`.
- Geteilt wird nichts Neues; keine neue Nachricht, keine neue Mod-Version.
- Der Client ruft die native Bindung (`0x5A18210`, Inventar und PlayerController) selbst auf, wenn das Spiel es nicht getan hat
  (`BindOwnPowerUpInput` in `src/Game/PowerUpPatches.cpp`, Regel `PowerUp::InputNeedsBinding` in `src/Game/PowerUpPolicy.h`). Er prüft
  alle 500 ms: eigenes Inventar da, der Besitzer seines PlayerStates ist der Controller und führt diesen PlayerState, InputComponent da,
  Inventar noch ungebunden. Die Zeile `Power-up: Tasten beim Client nachgebunden (true)` steht einmal je Inventar im Log.
- `DDCOOP_POWERUPS_NATIVE=1` schaltet das Nachbinden mit ab. Passt die Signatur nicht, bleibt nur das Nachbinden aus.
- Getestet in `tests/GameTests/PowerUpPolicyTests.cpp`.

## Nächster Schritt

Test auf zwei PCs mit echter Taste. Der Client nimmt bei vollem Leben ein Dosenessen auf, drückt die Power-up-Taste und nimmt danach
einen Staubsauger auf. Im Client-Log stehen `Tasten beim Client nachgebunden (true)` und `beim Client ausgelöst`.

## Abnahme

Der Client kann seinen Slot mit der Taste leeren und danach weitere Power-ups aufnehmen. Zwei PCs.
