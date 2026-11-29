# dev-flugschreiber-korrekturen: Flugschreiber ordnet Sprünge keiner Ursache zu

## Reproduktion

Live-Sitzung 28.11.2026, zwei PCs, Host mit Dev-Build (`tools/Install-Dev.cmd`), Auswertung der Host-Aufzeichnung mit
`tools/live_analyze.py` und `tools/spike/rec_excursions.py`. Befunde dazu in [opt-dash-ruecksprung-host](opt-dash-ruecksprung-host.md).

## Belege

- [Belegt] Harte Korrekturen des Servers (`ClientAdjustPosition` und Verwandte) fehlen in der Aufzeichnung; Rücksprünge
  (`back`, 3120 in der Sitzung) lassen sich darum nicht von Korrekturen trennen.
- [Belegt] Orte der Figuren und des Kamera-Actors stammen aus `SceneComponent.RelativeLocation` (`src/Game/FlightRecorder.cpp`,
  `LocationField`). Das ist bei angehängten Actors relativ zum Elternteil ([OFFSETS.md](../OFFSETS.md)); die Weltposition steht
  in `ComponentToWorld.Translation` (`0x210`). Die Ausflüge nahe dem Weltursprung aus `opt-kamera-ruck` waren echt (sie verschwanden mit dem Fix); bei anderen Sprüngen lässt sich ein
  Messartefakt so nicht ausschließen.
- [Belegt] Der Blickort kommt aus dem Kamera-Actor, nicht aus dem `PlayerCameraManager`.
- [Belegt] `live_analyze.py` erkennt kurze Ausflüge (Sprung über 2000, Rückkehr binnen 300 ms) nicht getrennt von Rücksprüngen und
  ordnet sie keiner Unterlage (Ereignis `base`) zu; das leistet bisher nur `tools/spike/rec_excursions.py`.
- [Belegt] Die Ausgabe von `live_analyze.py` bricht auf der Windows-Konsole (cp1252) beim Zeichen `×`; lesbar erst mit
  `PYTHONIOENCODING=utf-8`.
- [Belegt] Eigenzeit des Flugschreibers im Mittel 0,029 ms je Takt, einzelne Takte 6,7 bis 7,7 ms. Ursache offen.
- [Belegt] Das Ereignis `base` nennt nur die Klasse der Unterlage, nicht die Instanz; ob ein Versatz je Kachel gleich bleibt,
  lässt sich so nicht prüfen.
- [Belegt] In der Sitzung gibt es keine F9-Marke, Client-Log und Client-Aufzeichnung liegen nicht vor; `tools/Install-Dev.cmd` nennt F9 und
  `Collect-Logs.ps1`, aber nicht, dass beide Seiten den Dev-Build brauchen und ihre Sammlung schicken.

## Nächster Schritt

1. `FlightRecorder.cpp`: Weltposition statt `RelativeLocation` für Figuren und Kamera, harte Korrekturen als Ereignis mit Figur
   und Abstand, Blickort aus dem `PlayerCameraManager`, Unterlage mit Instanz und Weltort.
2. `live_analyze.py`: Ausflüge je Seite und Unterlage zählen (aus `tools/spike/rec_excursions.py` übernehmen), harte Korrekturen neben Rücksprüngen zeigen, Ausgabe nur in
   Zeichen, die cp1252 kann (Test in `tests/`).
3. Eigenzeit-Spitzen mit Zeitstempeln der Spitzen gegen `gap` und Weltwechsel abgleichen.
4. Hinweise in `tools/Install-Dev.cmd` und `docs/TESTING.md`: beide Seiten Dev-Build, F9 beim Fehler, danach `Collect-Logs.ps1`
   auf beiden PCs.

## Abnahme

Alle Punkte oben erledigt; ein Test mit zwei Instanzen und `-NetProfile Schlecht` belegt harte Korrekturen beim Dodge des Clients,
`live_analyze.py` zeigt sie je Seite neben Rücksprüngen und Ausflügen.
