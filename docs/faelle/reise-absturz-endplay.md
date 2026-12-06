# reise-absturz-endplay: Absturz beim Verlassen einer Welt im EndPlay einer Boss-Komponente

## Reproduktion

Nicht gezielt reproduziert. Gesehen bei der zweiten direkten Reise über den Testkanal `travel` (`DDDynamic_Map` nach `DDDynamic_Map`) beim Host, beim Client kurz danach beim Trennen, und einmal beim Verlassen eines Clients mit offener Airdrop-Auswahl ([wiedereintritt-airdrop-pause](wiedereintritt-airdrop-pause.md)).
Stack (RVA): `12c7517 12c753d 12df24b 5878973 25e3758 580c6ce 580ca98`, Lesen `0x30` (Host) und `0xffffffffffffffff` (Client).

## Belege

- [Belegt, statisch] `0x5878930` ist `UDDBossAttackComponent::EndPlay` (Vtable `0x93FD7E0`, Slot `+0x3F0`). Die Klasse steht im SDK mit `EnemyOwner` bei `+0x310` und einem nicht reflektierten Feld bei `+0x318`; der Konstruktor `0x5683C20` setzt dieselbe Vtable.
- [Belegt, statisch] Die Komponente gehört zu einem Gegner, nicht zu einer Spielerfigur: `25e3758` ist die Schleife in `AActor::EndPlay` über die Komponenten (`call [rax+3F0h]`), `580c6ce` und `580ca98` das EndPlay des Gegner-Actors.
- [Belegt, statisch] `UDDBossAttackComponent::BeginPlay` (`0x5870B90`) meldet bei leerem `+0x318` den Konsolenbefehl `DD.ToggleBossAttackWeightLogging` über `IConsoleManager::RegisterConsoleCommand` (Vtable `+0xC8`, `0x12D4F30`) an und merkt den Rückgabewert in `+0x318`. Nur diese Stelle verweist auf den Namen.
- [Belegt, statisch] EndPlay meldet `+0x318` über `UnregisterConsoleObject` (Vtable `+0xD8`, `0x12DF200`) ab. Dessen Namenssuche `0x12C73B0` vergleicht den Zeiger mit den Einträgen der Befehlsliste; fehlt er dort, ruft sie eine virtuelle Methode des Objekts (`call [rax+30h]` bei `0x12C7517`), die Absturzstelle.
- [Belegt, statisch] `AddConsoleObject` (`0x12BF080`) ersetzt bei gleichem Namen einen vorhandenen Befehl: neuer Eintrag in die Liste, der alte wird freigegeben (`call [rax+0A0h]` bei `0x12BF378`).
- [Belegt, statisch] Folge: Meldet eine zweite Boss-Komponente den Befehl an, solange die erste lebt, zeigt `+0x318` der ersten auf freigegebenen Speicher. Ihr EndPlay findet ihn nicht in der Liste und ruft die Vtable des freien Blocks. Das stürzt nur ab, wenn der Block schon neu belegt oder genullt ist; das passt zu 1 Absturz in 12 Reisen.
- [Belegt, Code] Kein Mod-Pfad erzeugt oder verdoppelt Bosse, und kein Mod-Code nutzt den Befehl.

## Hypothesen

- [Vermutung] Auslöser sind zwei gleichzeitig lebende Gegner mit `UDDBossAttackComponent` in einem Prozess, also ein Fehler des Spiels, unabhängig von der Mod. Prüfidee: im Spiel die Anzahl der Komponenten beim Kartenwechsel zählen; mit dem Fix nicht mehr nötig.
- [Widerlegt] Das Nachbinden der Power-up-Taste (#418) lässt `+0x318` ungültig: Es berührt weder die Komponente noch den Konsolen-Manager.

## Umsetzung

- [Belegt, Code] `ClientPatches.cpp`, Patch „Boss-Komponente ohne Debug-Befehl“: Der bedingte Sprung `jne` bei `0x5870C03` wird zu `nop; jmp` auf dasselbe Ziel. BeginPlay meldet den Befehl nie an, `+0x318` bleibt leer, EndPlay prüft das selbst und lässt das Abmelden aus. Gilt beim Host und beim Client.
- Verloren geht nur der Diagnosebefehl der Angriffsgewichte, den die Konsole im Shipping-Build sonst anböte.
- Kein Unit-Test: Der Patch ist ein fester Sprung ohne Logik. Die Prüfbytes stehen in `PatchSignatures.inc`, `CheckBossAttackCommand` prüft Sprungziel und Folgebefehl.

## Nächster Schritt

Im Spiel prüfen: `tools/spike/Run-Route.ps1 -Start -Days 4 -Godmode` und danach mehrere direkte Reisen über den Testkanal `travel` sowie Trennen des Clients; im Log `Patches: Liste Client gesetzt`, kein Absturz mit `12c7517` im Stack.

## Abnahme

Der Patch ist im Spiel angewendet, und wiederholte Reisen und Trennen laufen ohne Absturz mit diesem Stack.
