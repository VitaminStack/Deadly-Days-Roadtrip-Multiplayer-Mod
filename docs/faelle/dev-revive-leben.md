# dev-revive-leben: Dev-Knopf „Revive“ meldet Erfolg, das Leben bleibt 0

## Reproduktion

Ein PC, zwei Instanzen, Build `26786272`. `!cheats` beim Host, `DD_DamagePlayerAtIndex 1000 1` legt die Client-Figur hin. Beim Client
den Dev-Knopf „Revive“ (Numpad 9) drücken. `py tools/spike/health.py <host-pid> <client-pid>` zeigt Basis und aktuellen Wert von HP.
Vor dem Fix: Host-Log `Dev: Figur des Clients wiederbelebt=true`, HP bleibt auf beiden Seiten 0.

## Belege

- [Belegt, Spiel] Issue #422 (Mod-Version 34): Nach „Revive“ blieb das aktuelle Leben 0, beim Host und beim Client. Nach
  `DD_SetAttribute Health 100 1` stand die Basis auf 100, der aktuelle Wert weiter auf 0. Erst die nächste Reise brachte 100 Leben.
- [Belegt, SDK] `BP_DD_Character_C` hat `RevivalPercentage` (float), `MaxHealthOnDeath` (double) und `IsDowned` (bool, ohne Net-Flag).
  `Ressurect` ist ein reines `BlueprintEvent` ohne Net-Flags: Der Aufruf wirkt nur auf der Maschine, die ihn ausführt.
- [Belegt, SDK] Der Ubergraph von `BP_DD_Character_C` ruft `HasRevivalRequest` und `ExecuteHighestPriorityRevivalRequestor`
  (`UCharacterRevivalComponent`, Ausgabe `RevivalHealthPercentage`). Er setzt `MaxHealthOnDeath` und heilt mit einem
  `GameplayEffect`, dessen `SetByCaller`-Betrag aus einer Multiplikation zweier Gleitkommawerte kommt (`Multiply_DoubleDouble`).
  Er entfernt dabei Effekte und Tags des Liegens (`RemoveActiveEffectsWithGrantedTags`, `RemoveGameplayTags`).
- [Belegt, Code] `Call()` in `DevAdapter.cpp` meldet true, sobald die UFunction existiert. `wiederbelebt=true` sagt nichts über die Heilung.
- [Belegt, SDK] Das Spiel überschreibt nur `BPImpl_OnDieServerLogic`, nicht `BPImpl_OnDieClientEffects`. Liegen und Wiederbeleben laufen
  im Blueprint beim Host. `CommonAttributeSet.Health` ist `Net, RepNotify` und repliziert zum Client.

## Hypothesen

- [Vermutung] `Ressurect` heilt um `RevivalPercentage` × `MaxHealthOnDeath`. Den Anteil setzt nur der Weg über ein
  Wiederbelebungs-Item (`ExecuteHighestPriorityRevivalRequestor`). Beim Dev-Aufruf war er 0, darum heilte der Effekt um 0.
  Prüfidee: Das neue Host-Log `Anteil 1 von <MaxHealthOnDeath>, Leben danach <HP>` zeigt HP > 0. Mit `health.py` vergleichen.
- [Vermutung] Den aktuellen Wert hält beim Liegen ein aktiver Effekt oder eine Klammer auf 0 (darum blieb nach `DD_SetAttribute` der
  aktuelle Wert 0). `Ressurect` entfernt ihn mit den Effekten des Liegens. Prüfidee: `health.py` nach „Revive“ zeigt Basis und aktuellen
  Wert gleich, ein späteres `DD_SetAttribute Health 50 1` wirkt auf beide.
- [Vermutung] Der Client braucht keine eigene Nachricht. Das Leben repliziert, das Liegen ist Host-Zustand im Blueprint. Prüfidee: Die
  Client-Figur bewegt sich und schießt nach „Revive“. Wenn nicht, beim Client den lokalen Zustand der Figur lesen
  (`IsDowned`, Tags), bevor ein Sync-Pfad entsteht.

- [Vermutung] Alternative zum Einstieg `OnRevived_Event`: `Ressurect` (vor dem Fix benutzt) oder `RemoveDownedState`. Prüfidee: Log `liegt danach true` oder Leben 0 nach dem Knopf.

## Nächster Schritt

Spieltest nach der Reproduktion oben, einmal für die Client-Figur und einmal für die Host-Figur. Host-Log und `health.py` vergleichen.

## Abnahme

Eine liegende Figur lebt nach dem Knopf wieder und kann handeln, beim Host und beim Client: HP > 0 auf beiden Seiten (`health.py`),
Bewegen und Schießen gehen. Gilt für die Host-Figur (Knopf beim Host) und die Client-Figur (Knopf beim Client).
