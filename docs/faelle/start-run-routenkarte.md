# start-run-routenkarte: Spike-Testlauf öffnet die Routenkarte nicht

Ergebnis: Zwei Ursachen im Testweg, keine im Spiel. Jede Abfrage des Spielablaufs hielt den Game Thread vier bis fünf Sekunden auf,
und `Start-Run.ps1` konnte die Routenkarte im kurzen Moment vor „So wird gespielt“ für offen halten. Beides ist behoben.
Der ursprüngliche Abbruch aus dem Test zu #446 ließ sich nicht direkt nachstellen; der Lauf vor der Änderung kam nach 75 s an.

## Reproduktion

Ein PC, zwei Instanzen, frischer Test-Spielstand:
`Start-Session.ps1 -Build -Mod -Tunnel Lobby -Brief`, dann `Start-Run.ps1 -Seed 20795 -Brief`.
Zeiten pro Abfrage mit `Invoke-ModControl <host-pid> 'ui buttons'` und `Get-RunState <host-pid>` aus `Common.ps1`.

## Belege

- [Belegt, Spiel, 07.12.2026, `26786272`, vor der Änderung] `Start-Run.ps1 -Seed 20795` kam an, brauchte aber 75 s.
  Host-Log: `Run-Start ueber POI` um 20:29:28, danach zehnmal `Takt: Aufgaben hielt den Frame` 4,0 bis 7,2 s, der Druck auf „So wird gespielt“ erst 59 s später.
- [Belegt, Spiel, vor der Änderung] Schon vor dem Run-Start hielt eine einzelne `run state`-Abfrage den Frame 3938 ms auf.
  Auf der Routenkarte: `ui buttons` 3576 ms, `run state` 3588 ms, 22 sichtbare und 235 verdeckte Knöpfe, also rund 14 ms je Knopf.
- [Belegt, Code] `TestFlow.cpp` merkte sich nur gefundene UFunctions. `UserWidget.IsInViewport` fehlt auf diesem Build, also suchte `OnScreen` für jeden Knopf erneut das ganze Objekt-Array ab.
- [Belegt, Spiel, nach der Änderung] Dieselben Abfragen: `ui buttons` 21 bis 77 ms, `run state` 68 ms, dieselben 22 Knöpfe der Routenkarte. Kein Aufgaben-Frame über 131 ms.
- [Belegt, Spiel, nach der Änderung] Schnelle Abfragen direkt nach `run start` bei frischem Spielstand: nach 94 ms `route=True` mit `WI_MissionChoicePanel`, ab 296 ms `route=False` mit `WP_Instructions_v2_C`.
  Das alte `Wait-RouteMap` prüfte sofort und nahm diesen Moment als offene Karte; die Endprüfung danach hätte „Routenkarte nicht offen“ geworfen.
- [Belegt, Spiel, nach beiden Änderungen] Frische Sitzung, frischer Spielstand: `Start-Run.ps1 -Seed 20795 -Brief` meldet „Routenkarte offen“ nach 12 s, Druck auf „So wird gespielt“ im ersten Anlauf, 3 s später weiter `route=True` mit 20 Knoten, keine Abstürze.
- [Belegt, Spiel] Nebenbefund: Nach `ui press 402 425` (Zurück auf der Routenkarte) blieb der Bus-POI 20 s lang „nicht benutzbar“; ein zweiter `run start` in derselben Sitzung ging nicht.

## Hypothesen

- [Vermutung] Der Abbruch beim Test zu #446: `run state` antwortet als `$null`, wenn die Antwort länger als 10 s braucht oder die Pipe beim Verbinden (2 s) noch die vorige Anfrage bedient; `Test-RouteMap` meldet dann „nicht offen“.
  Prüfidee entfällt, die Abfrage dauert jetzt unter 0,1 s.
- [Vermutung] Der Bus-POI bleibt nach „Zurück“ belegt, weil `run start` den Ring ohne Figur auslöst und das Verlassen nie kommt. Prüfidee: Figur einmal aus dem Ring und zurück laufen lassen.

## Nächster Schritt

Kein Spieltest nötig, der Testweg ist mit zwei lokalen Instanzen geprüft.

## Abnahme

Ein frischer Spike-Testlauf mit zwei lokalen Instanzen kommt über `Start-Run.ps1` bis zur Routenkarte; Testweg in [TESTING](../TESTING.md).
