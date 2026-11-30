# client-buspfeil: Beim Client fehlt der Richtungspfeil zum Bus

Behoben ohne neue Nachricht (`ModVersion` bleibt 28). Der Client führt die native Abfahrtsprüfung jetzt aus und verwirft nur ihre
Antwort; dabei setzt das Spiel die Freigabe des Busses, an der der Pfeil hängt. Nach einem Wiederbeitritt behält der Client außerdem
den Tank des Hosts, den `UFuelMeter::BeginPlay` auf 0 setzte, und meldet ihn an die HUD, sobald sie gebunden ist. Auf einem PC mit
zwei Instanzen geprüft, der Test zu zweit steht aus.

## Reproduktion

Ein PC, zwei Instanzen: `Start-Session.ps1 -Build -Mod -Tunnel Lobby -Godmode -Brief`, dann `Run-Route.ps1 -Days 1 -StayLast -Godmode`.
Beide Figuren mit `!shop to <x> <y>` rund 3000 Einheiten vom Bus wegstellen, beim Host `!fx fuel 0` (Kanister an der Figur des Hosts,
der Tank wird voll). `py tools/spike/bus_indicator.py <host-pid> <client-pid>` zeigt je Seite Freigabe, Tank und Pfeil-Anforderungen.
Ohne Fix: Host Freigabe 1 und zwei Anforderungen, Client Freigabe 0 und keine. Für den Wiederbeitritt danach `Test-Rejoin.ps1 -Rounds 1`.
`fuel.py --fill` schrieb bis zu diesem Fix auch den Tank der Vorlage `Default__GS_DDMissionState_C`; ein Wiederbeitritt danach
zeigte beim Client einen falschen Wert. Jetzt lässt es Unterobjekte von Vorlagen aus.

## Belege

- [Gemeldet] Live-Test 28.11.2026 (zwei PCs): Dem Client fehlt der Pfeil zum Bus, der Host sieht ihn, laut Tester seit längerem.
- [Belegt, SDK und Spiel, `26786272`] In den Bildern zeigt der Pfeil je Figur eine gelbe Bus-Markierung nahe der Figur. `BP_DD_Character` trägt
  `BusTargetIndicatorRequestor` (`UExtractionPointTargetIndicatorRequestor`) und `WorldSpaceTargetIndicator` (`UTargetIndicatorUpdater`,
  Widget `WBP_TargetIndicator_C`). Angefordert wird er beim `PlayerTargetIndicatorRequestManager` der Welt. Allein eine Markierung,
  im Coop zwei (je Figur eine), auf beiden Seiten gleich.
- [Belegt, Disassembly] `OnLoadingFinished` des Requestors (`0x5A1BDD0`) sammelt die Ausstiegspunkte und bindet sich an deren
  `OnClearedExtractionCondition` (`+0x320`), oder ruft bei schon gesetzter Freigabe (`+0x371`) sofort `OnClearedExtractionCondition`
  (`0x5A1B390`). Erst das stellt die Anforderung (`RequestIndicator`, `ActiveIndicatorRequests` `+0x38`).
- [Belegt, Disassembly] Die Freigabe entsteht nur in `CanBusTakeOff` (`0x59CAD40`): nicht im Laden, Startverzögerung vorbei (`+0x2F8`),
  aktiv (`+0x2D4`), Zusatzbedingung erfüllt, dann `+0x371` = 1 und Meldung an `+0x320`. Die Zusatzbedingung des Busses (`0x59CB430`)
  ist der volle Tank (`FuelMeter` `+0x378`). Danach zählt die Funktion nur Spieler im Bereich, ohne Schreibzugriff außer dem Grund.
- [Belegt, Spiel, vor dem Fix] Beim Client sind Requestor und Bindung da (je Figur ein Ausstiegspunkt, zwei Empfänger an `+0x320`),
  der Tank stimmt (repliziert, 120/120). Nach vollem Tank: Host `+0x371` = 1, Bindungen gelöst, zwei Anforderungen; Client `+0x371` = 0,
  Bindungen offen, keine Anforderung. Bild: beim Host zwei gelbe Bus-Markierungen, beim Client keine.
- [Belegt, Code] `CanBusTakeOffHook` (`ClientPatches.cpp`, seit `bus-ende` vom 06.11.2026) gab beim Client sofort „nein“ zurück und rief das
  Original nie. Der Client ruft die Prüfung etwa jede Sekunde, auch fern vom Bus.
- [Belegt, Spiel, mit dem ersten Fix] Wiederbeitritt bei vollem Tank: Client Tank 0, Host 120 (`day_state.py`: Abweichung), also keine
  Freigabe und kein Pfeil. Spätere Änderungen am Tank des Hosts kommen an.
- [Belegt, Spiel und Disassembly] Beim Wiederbeitritt kommt der Tank des Hosts beim Client an (`OnRep_CurrentFuel`, Wert 120) und steht
  3 ms später auf 0. `UFuelMeter::BeginPlay` (`0x58DCD30`, VTable `+0x3E8`) ruft die Basis und setzt dann `CurrentFuel` (`+0xF8`) fest
  auf 0. Beim Host und allein läuft es vor dem ersten Kanister, beim Beitritt in eine laufende Zone erst nach der Replikation.
- [Belegt, Spiel und Bild, mit dem zweiten Fix ohne Nachmeldung] Nach dem Wiederbeitritt hatte der Client den Tank (120), aber seine
  Tankanzeige stand auf leer und die grüne Lampe war aus, auch 6 s später; beim Host voll. Die HUD bindet `WP_UI_C.OnFuelChanged`, zwei
  `WBP_FuelIndicator_C.OnFuelUpdate` und `OnFuelFull` erst, wenn der GameState da ist, also nach `BeginPlay`. `OnRep_CurrentFuel` kam
  davor, und die Marke „Voll gemeldet“ (`+0xF0`) stand schon auf 1.
- [Belegt, Spiel] Die Tanks am `BP_DDPlayerState_C` haben in ihrer Vorlage `CurrentFuel` 3000 und stehen nach `BeginPlay` auf 0; sie
  sind ungenutzt. Ein Zwischenstand ohne Beschränkung auf den GameState behielt beim Client diese 3000, darum gilt der Fix nur dem
  Gruppentank am `DDMissionGameState`.

## Ursache

Zwei Lücken beim Client, beide in Abläufen, die die Mod oder die Spielreihenfolge beim Client abschneiden:

1. `CanBusTakeOffHook` sperrte beim Client die ganze native Abfahrtsprüfung. Dieselbe Funktion setzt aber auch die Freigabe des Busses,
   die den Pfeil anfordert. Der Client bekam sie nie.
2. Nach einem Wiederbeitritt setzte `UFuelMeter::BeginPlay` den schon replizierten Tank des Hosts auf 0. Ohne vollen Tank keine Freigabe.
   [Vermutung] Die Tankanzeige stand dann bis zum nächsten Kanister auf dem falschen Wert; gemessen ist nur der Speicherwert 0.

## Prüfliste ([ARCHITECTURE.md](../ARCHITECTURE.md#verbindliches-architekturprinzip-lokal-zuerst-minimal-synchronisieren))

- **Was bleibt lokal?** Freigabe, Anforderung und Markierung entstehen beim Client nativ: Der Hook ruft das Original mit eigenem
  Grund und gibt danach weiter „nein“ zurück (`BusTakeOffAnswer`). `UFuelMeter::BeginPlay` läuft beim Client nativ; danach stellt der
  Hook den empfangenen Tank wieder her. Sobald die HUD am Tank hängt (Empfänger von `CurrentFuelChangeEvent`, eine Sekunde ohne neuen),
  setzt `TickFuelAnnouncement` die Marke `+0xF0` zurück und ruft das native `OnRep_CurrentFuel` (`0x58FC320`): Wert an die Anzeigen,
  bei vollem Tank `FuelFullEvent` wie beim Füllen in der Zone.
- **Was wird geteilt und warum?** Nichts Neues. Der Tank repliziert nativ (`CurrentFuel`, Net), die Freigabe leitet der Client daraus ab.
- **Wer entscheidet?** Abfahrt und Rundenende weiter nur der Host. Die Antwort der Prüfung gilt beim Client nie, der Grund bleibt
  `None`, damit keine falsche Meldung erscheint.
- **Welcher Weg wird wiederverwendet?** Der bestehende Hook auf `CanBusTakeOff` und das Muster „Original laufen lassen, Ergebnis des
  Hosts behalten“. Für den Tank die native Replikation, nur ohne den Rücksetzer beim späten Start.
- **Ablehnung, Wiederholung, Neuaufbau:** Jede neue Welt hat einen neuen Bus mit `+0x371` = 0; der Client prüft jede Sekunde neu und
  setzt die Freigabe, sobald sein Tank voll ist. Beim Wiederbeitritt kommt der Tank mit der ersten Replikation. Getestet in
  `PatchTests.cpp` („Busabfahrt und Rundenende entscheidet nur der Host“).

## Ergebnis im Spiel (30.11.2026, `26786272`, ein PC, zwei Instanzen, `-Mod -Tunnel Lobby -Godmode`)

- Tag 1, beide Figuren 3000 Einheiten vom Bus, Tank voll: beide Seiten Freigabe 1, je zwei Anforderungen, Bilder beider Fenster mit
  denselben zwei Markierungen.
- Zonenwechsel: Figuren zum Bus, Abfahrt durch den Host, Rundenübersicht, Lager, Knoten Tag 2. Start Tag 2 beidseitig Tank 0, keine
  Freigabe; nach vollem Tank auf beiden Seiten Freigabe 1 und zwei Anforderungen, Bild des Clients mit Markierungen. Zweimal gefahren.
- Wiederbeitritt bei leerem Tank, danach Tank voll (zweimal, zuletzt mit dem Endbuild): Client wie Host Freigabe 1, zwei Anforderungen,
  `day_state.py` „gleich“, Bild mit Markierungen.
- Wiederbeitritt bei vollem Tank (Endbuild): „Tank: Client behält den empfangenen Tank des Hosts (120)“, 1,5 s später „an 3 gebundene
  Anzeigen des Clients nachgemeldet“. Freigabe 1 und zwei Anforderungen auf beiden Seiten; Bilder: Markierungen gleich, Tankanzeige
  beider Seiten voll mit grüner Lampe. Keine Warnung, kein Absturz.
- Titanen-Blockade (`MGP_TitanBlockage`), Tank vor dem Zielabschluss gefüllt: Host und Client Freigabe 1, je zwei Anforderungen. Auch der
  Host gibt den Bus also schon vor dem Ziel frei; der Client weicht nicht ab. In der Zone gibt es nur den Bus als Ausstiegspunkt
  (`AExtractionPointGeneric`, etwa `BP_AltSpawnPoint`, kam in keiner gemessenen Zone vor).
- Allein (Client verlässt die Lobby, eigener Run über Hauptmenü, `run start`, `run node`): Tank 0 am Start, nach vollem Tank Freigabe 1
  und eine Anforderung, Bild mit einer Markierung; keine der neuen Client-Logzeilen.

## Nebenbefund

- [Belegt, Spiel] Ein Wiederbeitritt, während der Host pausiert (offenes Inventar nach einer Aufnahme, Zeitfaktor 0), endete beim
  Client ohne GameState („HUD: zurückgehalten“, 0 Spieler, `Test-Rejoin.ps1`: keine Kartenzeile nach 90 s). Unabhängig von diesem Fix,
  nicht weiter untersucht; Testablauf hier so gewählt, dass der Host beim Beitritt nicht pausiert.
