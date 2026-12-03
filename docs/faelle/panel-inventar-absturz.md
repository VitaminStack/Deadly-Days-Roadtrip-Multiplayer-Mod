# panel-inventar-absturz: Client stürzt beim Öffnen einer Auswahl ohne Panel-Inventar ab

## Reproduktion

- [Belegt] Auf Build `26786272` trat der Absturz beim Wiederbeitritt in eine offene Auswahl und beim Levelaufstieg auf Stufe 3 mit `-NetProfile Internet` auf ([Spielbefund](client-treffer-blut.md#nebenbefunde-nicht-behoben)).

## Belege

- [Belegt] Im Spiel stand vor `EXCEPTION_ACCESS_VIOLATION` beim Lesen von `0x220` die Meldung „SetupInventory ohne Inventar ausgelassen“, Aufrufer `0x1527C28`.
- [Belegt] Der Stack führt von `0x5980AEB` über `0x5A9CA32` und `0x5A96DEF` zur Absturzstelle `0x5966056`.
- [Belegt] In der per SHA-256 geprüften Exe von Build `26786272` lädt die Methode `0x5A96860` bei `0x5A96DE3` das Panel-Inventar, ruft bei `0x5A96DEA` ohne Nullprüfung `0x5966050` auf, und dieser liest bei `0x5966056` das Feld `+0x220`.
- [Belegt] Die Aufrufstellen `0x5A9CA2D` und `0x571CAD8` übergeben Panel, eine eigene Kopie des Item-Arrays und die Stufe; die Panel-Methode gibt die Kopie am Ende mit `FMemory::Free` frei.
- [Belegt] Vor der Implementierung schlug der Build mit dem neu geschriebenen Policy-Test fehl (`HeldPanelRewardStep` fehlte).
- [Belegt] Nach dem Fix bestehen 334 GameTests einschließlich der Regression; die Signatur trifft in Build `26786272` genau einmal.

## Hypothesen

- [Vermutung] Sobald die verzögerte Panel-Init das Inventar gebunden hat, kann der native Auswahlaufruf auf demselben Panel nachgeholt werden; im Spiel am Wiederbeitritt und Levelaufstieg prüfen.

## Nächster Schritt

- Im nächsten koordinierten Spieltestfenster auf einem PC mit zwei Instanzen und `-NetProfile Internet` in eine offene Airdrop-Auswahl wiederbeitreten und eine Level-up-Auswahl prüfen.

## Abnahme

- [Vermutung] Beide Auswahlen erscheinen mit Items und lassen sich ohne Absturz bestätigen.
- [Vermutung] Bei verzögertem Panel-Inventar meldet der Client für dasselbe Panel erst „wartet auf Inventar“, dann genau einmal „nachgeholt“.
