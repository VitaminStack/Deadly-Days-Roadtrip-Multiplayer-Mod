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
- [Belegt, ein PC, `-NetProfile Internet`, Dev-Build, mit Fix] 8 Client-Dodges vom Menschen (5 einzeln, 3 in Ketten; ab dem dritten
  Dodge einer Kette lehnt die Ausdauer ab, 6 Ablehnungen im Client-Log), alle beim Host mit „Schub der Aufgabe 0“. Die Kopie der
  Client-Figur beim Host lief im Dodge-Abschnitt (24 s) höchstens mit Tempo 1000 (vorher 6500), ohne Rücksprung ab 50 Einheiten
  (`camera_jitter.py --back 50`); der Blickort kehrte nie um. Zwei Host-Dodges liefen normal. Eine Reparatur „Dodge der Client-Figur
  beim Host abgebrochen“ nach einem 230 ms verspäteten Start, wie vorgesehen.
- [Belegt, ebenda] Außerhalb der Dodges sprang die stehende Kopie alle ~24 s um 110 bis 215 Einheiten (Tempo um 5000 ohne Eingabe):
  eigene Ursache, `opt-kopie-ruhe-ruecksprung` (#459).

## Hypothesen

- [Belegt, Messung oben] Doppelter Schub: eigener `GA_Dash` beim Host plus übernommene Client-Orte (`bServerAcceptClientAuthoritativePosition`
  in `src/Game/PlayerPatches.cpp`). Über zwei PCs mit echter Latenz läuft die Kopie weiter voraus.
- [Belegt, Code] `GA_Dash_C` schiebt über `UAbilityTask_ApplyRootMotionConstantForce`; die Stärke liest es beim Start aus dem
  reflektierten Feld `DashStrength` (`0x3F0`) seiner Instanz (eine Instanz je Ausführung).

## Umsetzung

Beim Host startet jeder Client-Dodge über `StartRemoteDash` (`src/Game/MovementPatches.cpp`), auch wenn die Richtung schon da ist:
Eingabe eintragen, `DashStrength` per `HostDashStrength` auf 0, dann `K2_ActivateAbility` nativ. Kosten, Unverwundbarkeit, Reibung,
Schwerkraft und Ende laufen unverändert, nur die Kopie schiebt nicht mehr selbst. Die Host-Figur bleibt unberührt
(`RemoteController` ist 0). Das Log meldet die ersten 20 Starts mit der Stärke der Aufgabe („ohne eigenen Schub gestartet (Schub
der Aufgabe 0 …)“); steht dort nicht 0, liest das Blueprint die Stärke anders und die Hypothese ist so nicht geprüft.

## Nächster Schritt

In der nächsten Live-Sitzung zu zweit (beide Seiten Dev-Build, F9) fragen, ob beim Dash des Clients noch ein Ruck der Host-Kamera zu
sehen ist. Bleibt er aus, Fallakte löschen; die Themen-Datei ist schon aktuell.

## Abnahme

Die Kopie der Client-Figur beim Host folgt bei Dodge-Ketten ohne Rücksprung über 50 Einheiten, auf einem PC mit `-NetProfile Internet`
gemessen; der Mensch sieht beim Dash des Clients keinen Ruck der Kamera.
