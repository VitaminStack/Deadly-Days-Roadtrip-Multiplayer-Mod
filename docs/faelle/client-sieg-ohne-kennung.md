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
- [Belegt, opt-ergebnis-werte] „Zurück zur Basis“ lässt den Client allein in seine MetaBase reisen; nur `KeepRunWinContinueOnly` verhinderte das, und nur mit `RunWon`.

## Hypothesen

- [Vermutung] Den Folgerun übersprangen beide Spieler selbst über einen Knopf der Übersicht (Client nach 6 s, Host nach 7 s). Prüfidee: im nächsten Live-Test die neuen Host-Zeilen `Run-Ende: Host Rundenwechsel mit Grund …` und `Rundenende: an den Client gesendet (…, Ausgang …)`.
- [Vermutung] Ob der Folgerun-Zweig läuft, hängt vom Meta-Fortschritt ab (freigeschaltete Folgeruns). Ein frischer Test-Spielstand nimmt dann den direkten Sieg-Zweig.

## Fix

- **Host:** `TriggerEndRoundHook` liest nach jedem Aufruf `LastRoundChangeReason` (nicht das Argument) und meldet bei `Win` den Sieg (`NoteHostRunWon`). Das deckt alle drei Aufrufer ab.
  Das geänderte Rundenende schickt `TickHostRoundEnd` sofort erneut, gleiches Format, keine neue Mod-Version.
- **Client, später Sieg:** `FollowLateRunWin` schaltet ein schon als Tagesende nachgezogenes Rundenende derselben Id einmal auf den Sieg um (`ClientMayApplyLateRunWin`): Run-Ende-Bildschirm, nur „Fortsetzen“, Summen-Merker.
- **Client, unabhängig vom Host:** `TickRoundEndGuard` merkt sich nach jedem nachgezogenen Rundenende die Übersicht (`FindRoundStatsPanel`, höchstens 30 Suchen je Welt) und stellt sie jede Sekunde auf „Fortsetzen“ zurück, sobald der Blueprint „Zurück zur Basis“ oder den Endlosmodus zeigt.
- Regeln in `src/Game/PatchPolicy.h`, Tests in `tests/GameTests/PatchTests.cpp`.

## Grenzen

- Beim späten Sieg bleiben Route und Tagesend-Buchung des Clients die des Tagesendes. Die Summen aller Tage zeigt die Übersicht nur, wenn sie ihre Werte danach neu erzeugt.
- Den Folgerun selbst (spielen oder überspringen) entscheidet weiter jede Seite für sich.

## Nächster Schritt

Spieltest auf einem PC (`Run-Route.ps1 -Start -Days 1 -StayLast -Godmode`):
1. Host `!finish`; Host-Log `Grund 1, gesetzt 1`, Client folgt als Tagesende.
2. Client `!shop call SpecialRunSubsystem SkipActiveSpecialRunAndTriggerWin` (lokaler Sieg wie im Live-Test); zeigt seine Übersicht „Zurück zur Basis“, muss die Knopfsperre greifen (Bild per `Game-Input.ps1 Client shot`).
3. Host dieselbe Funktion: Host-Log `Host meldet dem Client den Sieg`, `Ausgang 2`; Client-Log `Sieg-Kennung des Hosts kam nach dem Rundenende` und `Client zeigt den Ergebnisbildschirm (Sieg)`.
4. Client „Fortsetzen“, Host „Zurück zur Basis“ (`!shop callat <n> WP_Round_Stats_C …BackToBaseButton…`); Client kommt mit `Spieler=2` in der MetaBase an.

Danach live am Boss-Tag mit Folgerun.

## Abnahme

Offen.
