# opt-dash-ruecksprung-host: Client-Figur springt beim Host nach ihrem Dodge zurück

## Reproduktion

Abgespalten aus `opt-kamera-ruck` (Meldung 28.11.2026: „Dasht der Client, wird die Kameralage manchmal ruckartig angepasst statt
weich“). Der Ausflug der Client-Figur beim Kachelwechsel ist dort behoben; der Rücksprung nach dem Dodge ist eine eigene Ursache.

Auf einem PC: `Start-Session.ps1 -Mod -Tunnel Lobby -NetProfile Internet -Godmode`, `Run-Route.ps1 -Days 1 -StayLast`, Client läuft
und dasht (`Game-Input.ps1 Client key Space`). Messen mit dem Dev-Build (`-Configuration Dev`) und `py tools/live_analyze.py`
oder `py tools/spike/camera_jitter.py <host-pid> <client-pid> --seconds N`.

## Belege

- [Belegt, Live-Sitzung 28.11.2026, Host-Aufzeichnung] Während des Dash der Client-Figur (Tempo 6500) springt ihre Kopie beim Host
  etwa alle 30 ms um 30 bis 210 Einheiten zurück, 3120 Ereignisse `back` in rund 63 Minuten.
- [Belegt, ebenda] 116 Sekunden mit mindestens 10 Rücksprüngen je Sekunde (bis 39), alle in Sekunden mit Dash-Tempo; Sprünge
  37 bis 1146 Einheiten. Die doppelte Client-Figur beim Host trat auch beim Laufen auf, Ursache dort in `opt-schuss-animation`.
- [Belegt, ein PC, `-NetProfile Internet`] Der Host lässt die Client-Figur den Dodge selbst ausführen (Tempo −6500) und setzt sie
  danach auf die verspäteten Orte vom Client zurück: Rücksprung um 244 und 234 Einheiten in zwei von zwei Läufen. Beim Client läuft
  derselbe Dodge glatt. Im Host-Log `Client-Dodge (Schluessel 1) mit gemeldeter Richtung …`.
- [Belegt, ein PC] Der Blickort des Hosts glättet diese Sprünge stark, er kehrt nicht um. Ob der Mensch sie als Ruck sieht, ist offen.

## Hypothesen

- [Vermutung] Doppelter Schub: eigener `GA_Dash` beim Host plus übernommene Client-Orte (`bServerAcceptClientAuthoritativePosition`
  in `src/Game/PlayerPatches.cpp`). Über zwei PCs mit echter Latenz läuft die Kopie weiter voraus. Prüfidee: beim Host den Schub des
  eigenen `GA_Dash` für die Client-Figur abschalten oder dämpfen und den Rücksprung erneut messen.

## Nächster Schritt

Nach dem Fix für den Kachelwechsel in der nächsten Live-Sitzung fragen, ob beim Dash des Clients noch ein Ruck zu sehen ist; F9
drücken, beide Seiten mit Dev-Build. Ist er sichtbar, die Hypothese oben prüfen.

## Abnahme

Die Kopie der Client-Figur beim Host folgt bei Dodge-Ketten ohne Rücksprung über 50 Einheiten, auf einem PC mit `-NetProfile Internet`
gemessen; der Mensch sieht beim Dash des Clients keinen Ruck der Kamera.
