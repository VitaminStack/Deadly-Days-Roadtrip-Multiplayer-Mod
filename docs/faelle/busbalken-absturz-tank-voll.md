# busbalken-absturz-tank-voll: Client stürzt bei vollem Tank im Busbalken ab

## Reproduktion

Ein PC, zwei Instanzen: `Start-Session.ps1 -Build -Mod -Tunnel Lobby -Godmode -Map /Game/Maps/DDDynamic_Map -Brief`.
Beim Host den Tank mit `!fx fuel 0` füllen (120/120), beide Figuren an den Bus.
Gefunden auf dem Branch `task/458-benzin-ausstoss-client`; dreimal nachgestellt, zweimal mit Absturz.

## Belege

- [Belegt] Client-Log direkt vor dem Absturz: `Busbalken: Abfahrt beim Client abgeleitet (Tank voll, 41473 von 2 Figuren im Bereich)`, bei der Wiederholung `35457 von 2`. Die Zahl ist `PlayersInBusRange.Num` am gemerkten Bus-Zeiger; bei zwei Spielern kann sie höchstens im einstelligen Bereich liegen.
- [Belegt] Absturz `EXCEPTION_ACCESS_VIOLATION` mit Ausführung an `exe+87E8160` (kein Code), Stack `Objects::ProcessEvent` (`Objects.cpp:268`) aus `TickBusBar`, Aufruf `SetShown` auf `Bus + BusCountDownWidget`.
- [Belegt] Code (`BusBarPatches.cpp` vor dem Fix): Bus, Tank und Widget wurden als rohe Zeiger über Frames gehalten, `Alive()` las nur die Objekt-Flags am alten Speicher. Zurückgesetzt wurde nur, wenn der GameState kein `DDMissionGameState` war.
- [Belegt] Dasselbe Muster zeigte schon `lager-bestaetigen-absturz` (Kommentar zu `HeldObjectLive` in `src/Game/PatchPolicy.h`): Flags am freigegebenen Speicher melden kein Müll-Bit.

## Hypothesen

- [Vermutung] Der gemerkte Bus wurde freigegeben (Bus beim Client neu erzeugt oder Weltwechsel zwischen zwei Missionswelten ohne Reset), und der Speicher enthielt danach anderes. Prüfidee: Nach dem Fix im Client-Log die Meldung „Abfahrt beim Client abgeleitet“ mit plausibler Zahl; steht davor `Busbalken: gemerkter Bus nicht mehr im Objekt-Array, suche neu`, ist die Vermutung bestätigt.
- [Vermutung] Die Zeilennummer `BusBarPatches.cpp:165` aus dem Issue gehört zum Build des Branches `task/458`; auf `main` steht `SetShown` in derselben Funktion weiter oben. Für die Ursache ohne Belang.

## Nächster Schritt

Spieltest nach der Reproduktion oben, je einmal mit und ohne vorherigen Tageswechsel: kein Absturz, Balken erscheint und läuft beim Client, Zahl der Figuren im Log plausibel.

## Abnahme

Bus, Tank und Widget sind `Objects::Ref` und werden mit `Objects::IsLive` geprüft (Platz im Objekt-Array und Serial), `SetShown` und der Balken laufen nur mit Komponente.
`BusBarActive` lehnt Zählungen über `BusBarMaxInRange` ab (Test in `tests/GameTests/PatchTests.cpp`).
Offen ist nur der Spieltest (Label `spieltest-offen`).
