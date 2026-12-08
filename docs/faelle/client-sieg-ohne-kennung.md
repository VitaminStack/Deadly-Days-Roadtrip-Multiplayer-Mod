# client-sieg-ohne-kennung: Nach einem natürlichen Sieg am Boss-Tag kommt das Rundenende beim Client ohne Sieg-Kennung an

## Reproduktion

Live-Test 08.12.2026, zwei PCs, Build `26786272`, Stand `4d4e132`. Sieg an Tag 8 gegen den Spike-Boss, ohne Cheats.
Der Client zog das Rundenende des Hosts als Tagesende nach, zeigte „Zurück zur Basis“, reiste allein in seine MetaBase und verlor nach 30 s die Verbindung.
Der lokale Nachbau mit `DD_SetCurrentDay 8` und `!finish` (opt-ergebnis-werte) zeigt den Fehler nicht, siehe Belege.

## Belege

- [Belegt, Client-Log des Live-Tests] Am Rundenende schrieb der Client wie an jedem Tag `Rundenwechsel, Grund 1` (eigenes `FinishMission`), danach keine Zeile `Run-Ende: Client zeigt den Ergebnisbildschirm`.
  Rund 6 s später schrieb er selbst `Rundenwechsel, Grund 2`, 14 s danach `Rolle=allein`, `Spieler=1` in der MetaBase.
  Die Zeile mit Grund 2 stammt aus dem eigenen Hook des Clients (`RunSaveRoundChangedHook`); sie sagt nichts darüber, wann der Host den Sieg setzte.
- [Belegt, Host-Log desselben Tests, Kommentar in #474] Der Host schickte das Rundenende direkt aus `FinishMission`. Rund 7 s später lief bei ihm `OnRoundChanged` mit Sieg oder Niederlage (Zeile `gemerkte Inventare verworfen (Run-Ende)`), danach reiste er allein in die MetaBase.
  Der Sieg kam beim Host also wie beim Client erst nach dem Rundenende.
- [Belegt, Disassembly] `FinishMission` (`0x58EC080`) ruft `TriggerEndRound` immer mit `NewDay`.
  `TriggerEndRound` (`0x5909FE0`) macht am Ende der Route daraus selbst `Win`, oder es aktiviert einen Boss-Folgerun (`0x5942D70`, wenn das `SpecialRunSubsystem` einen für den Tag hat) und bleibt bei `NewDay`.
- [Belegt, Disassembly] Einziger Aufrufer mit festem `Win` ist `SpecialRunSubsystem.SkipActiveSpecialRunAndTriggerWin` (`0x5945530`, Thunk `0x57B7560`, parameterlos); daneben gibt es `CanSkipActiveSpecialRun`.
  Der Sieg kommt in diesem Zweig also erst, wenn jemand den Folgerun überspringt, Sekunden nach dem Rundenende.
- [Belegt, Code `4d4e132`] Der Host meldete den Sieg nur direkt nach `FinishMission`. Im Folgerun-Zweig stand dort `NewDay`, das Rundenende ging mit `RunOutcome::None` hinaus und blieb so.
- [Belegt, Code] Auch ein späteres `Won` mit derselben Id hätte der Client verworfen: `FollowRoundEnd` folgt jeder Id nur einmal.
- [Belegt, Spiel 08.12.2026, ein PC] An jedem normalen Tagesende steht die Box `SizeBox-Endlessmode` des Clients auf sichtbar und ist samt Eltern zu sehen, ihr Knopf darin nicht; `ui buttons` zeigt dort nur „Fortsetzen“. Die Box allein ist darum kein Zeichen für das Run-Ende.
- [Belegt, opt-ergebnis-werte] „Zurück zur Basis“ lässt den Client allein in seine MetaBase reisen; nur `KeepRunWinContinueOnly` verhinderte das, und nur mit `RunWon`.

## Hypothesen

- [Vermutung] Den Folgerun übersprangen beide Spieler selbst über einen Knopf der Übersicht (Client nach 6 s, Host nach 7 s). Prüfidee: im nächsten Live-Test die neuen Host-Zeilen `Run-Ende: Host Rundenwechsel mit Grund …` und `Rundenende: an den Client gesendet (…, Ausgang …)`.
- [Vermutung] Ob der Folgerun-Zweig läuft, hängt vom Meta-Fortschritt ab (freigeschaltete Folgeruns). Ein frischer Test-Spielstand nimmt dann den direkten Sieg-Zweig.

## Fix

- **Host:** `TriggerEndRoundHook` liest nach jedem Aufruf `LastRoundChangeReason` (nicht das Argument) und meldet bei `Win` den Sieg (`NoteHostRunWon`). Das deckt alle drei Aufrufer ab.
  Das geänderte Rundenende schickt `TickHostRoundEnd` sofort erneut, gleiches Format, keine neue Mod-Version.
- **Client, später Sieg:** `FollowLateRunWin` schaltet ein schon als Tagesende nachgezogenes Rundenende derselben Id einmal auf den Sieg um (`ClientMayApplyLateRunWin`): Run-Ende-Bildschirm, nur „Fortsetzen“, Summen-Merker.
- **Client, unabhängig vom Host:** `TickRoundEndGuard` merkt sich nach jedem nachgezogenen Rundenende die Übersicht (`FindRoundStatsPanel`, höchstens 30 Suchen je Welt) und stellt sie jede Sekunde auf „Fortsetzen“ zurück, sobald „Zurück zur Basis“ zu sehen ist.
- **Zu sehen** heißt für beide Wege: Box, alle Eltern und Übersicht sind sichtbar (`WidgetOnScreen`, dieselbe Prüfung wie `ui buttons`). Den Endlosmodus blendet der Client erst aus, wenn an derselben Übersicht schon „Zurück zur Basis“ zu sehen war.
- Regeln in `src/Game/PatchPolicy.h`, Tests in `tests/GameTests/PatchTests.cpp`.

## Grenzen

- Beim späten Sieg bleiben Route und Tagesend-Buchung des Clients die des Tagesendes. Die Summen aller Tage zeigt die Übersicht nur, wenn sie ihre Werte danach neu erzeugt.
- Den Folgerun selbst (spielen oder überspringen) entscheidet weiter jede Seite für sich: #481.
- Die Knopfsperre ohne Sieg-Kennung lief im Spiel nur still (normale Tagesenden). Ein Run-Ende mit „Zurück zur Basis“, aber ohne Sieg-Kennung des Hosts, ließ sich lokal nicht herstellen.
- Der echte Boss-Tag mit Folgerun ist nur live prüfbar: Der Zweig braucht freigeschaltete Folgeruns, ein frischer Test-Spielstand nimmt den direkten Sieg.

## Nächster Schritt

Live-Test am Boss-Tag mit Folgerun: beim Host nach dem Überspringen `Grund 2, gesetzt 2` und `Ausgang 2`, beim Client `Sieg-Kennung des Hosts kam nach dem Rundenende`, nur „Fortsetzen“, `Spieler=2` in der MetaBase.

## Abnahme

Spiel 08.12.2026, ein PC, Host und Client, Mod über die Lobby, nur Spike-Befehle und Testkanal, drei Sitzungen:

- **Später Sieg:** Tag 1, Host `!finish`: Host `Grund 1, gesetzt 1`, `Ausgang 0`, Client folgt als Tagesende. Client `!shop call SpecialRunSubsystem SkipActiveSpecialRunAndTriggerWin`: nur sein eigener Rundenwechsel mit Grund 2.
  Host dieselbe Funktion: `Grund 2, gesetzt 2`, `Host meldet dem Client den Sieg`, `Ausgang 2`. Client: `Sieg-Kennung des Hosts kam nach dem Rundenende`, `Client zeigt den Ergebnisbildschirm (Sieg)`. Host „Zurück zur Basis“: Client als Client mit 2 Spielern in der MetaBase.
- **Sieg an Tag 8** (`DD_SetCurrentDay 8`, `!finish`, Endstand): Host `Grund 1, gesetzt 2`, `Ausgang 2`. Client zeigt „Du hast gewonnen“; „Zurück zur Basis“ und Endlosmodus laut `ui buttons` unter 1 s zu sehen, danach nur „Fortsetzen“. Host „Zurück zur Basis“ (`ui press`): Client mit 2 Spielern in der MetaBase.
- **Normales Tagesende** (Endstand): keine Meldung der Knopfsperre. Der erste Stand meldete an jedem Tagesende fälschlich, ausgelöst von der Box des Endlosmodus (siehe Belege).
- `Signaturen: 200 Adressen geprüft`, `Patches: 86 gesetzt` bei beiden, kein Absturz.
