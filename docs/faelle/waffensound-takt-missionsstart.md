# waffensound-takt-missionsstart: Der Takt Waffensound hält beim Missionsstart Frames über 8 ms auf

## Reproduktion

`tools/spike/Run-Route.ps1 -Start -Days 1 -StayLast` (Seed `20795`, Tag 1), danach in beiden Mod-Logs `Takt: Waffensound` suchen.

## Belege

- [Belegt] Build `26786272`, Spieltest zu #422 (Seed `20795`, Chinatown-Tag): `Waffensound` 11,0–12,4 ms am Host und 12,7–14,8 ms am Client, zwei Messpunkte um den Missionsstart (Issue #451).
- [Belegt] Code: Der Scope `Waffensound` (`Patches.cpp`) umfasst nur `TickWeaponSounds`. Bei jedem Weltwechsel setzte `ForgetAll` die aufgelösten Funktionen zurück; danach liefen im selben Takt drei `FindObject` und ein `FindNamed` über das Objekt-Array, mit `NameOf` je Objekt bis zum Treffer.
- [Belegt] Code: `CurrentWorld`, `Summary` und `AddEventObserver` lesen nur einzelne Zeiger oder Zähler.

## Hypothesen

- [Vermutung] Die vier Namenssuchen je Weltwechsel sind die gemessenen 11–15 ms. Prüfung: mit dem Fix über mehrere Läufe derselben Route keine `Takt: Waffensound`-Meldung mehr.
- [Vermutung] `ScanWeaponData` (Klassenzeiger je Objekt, beim ersten Schuss je Welt) läuft im Beobachter oder in `Sync-Waffensound`, nicht in diesem Scope. Prüfung: Taktmeldungen `Sync-Waffensound` in denselben Läufen.

## Nächster Schritt

Spieltest: Seed `20795`, Tag 1, mehrere Läufe, Logs auf `Takt:` und die Zähler `Waffensound:` prüfen.

## Abnahme

Über mehrere Läufe von Seed `20795` keine `Takt: Waffensound`-Meldung an Host und Client; die Zähler zeigen beim Client Schüsse mit Sound und gespielte Nachladesounds, beim Host gesendete Nachladesounds. Hörbarkeit zu zweit bleibt `spieltest-offen`.
