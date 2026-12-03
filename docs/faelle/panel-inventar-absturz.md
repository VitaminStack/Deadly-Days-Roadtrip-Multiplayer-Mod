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

## Spieltest

Ein PC mit zwei Instanzen und einem Steam-Konto, Build `26786272`, PR #426 (`8249144`), `-Tunnel Lobby -NetProfile Internet`.

- [Belegt, Spiel] `DD_OpenAirdrop 1` zeigte auf beiden Seiten drei Items. Der Client bestätigte, der Host legte die Fahrradpumpe ins Client-Inventar und übernahm den Edit.
- [Belegt, Spiel] Auf einer über die Routenkarte gestarteten Mission öffnete die native Kiste für Stufe 2 eine Auswahl mit drei Items auf beiden Seiten. Der Client bestätigte, der Host legte das Feuerzeug ins Client-Inventar und übernahm den Edit. Die HUD-Anzeige hatte beim Öffnen bereits Stufe 3 erreicht; die Kiste selbst war für Stufe 2.
- [Belegt, Spiel] Der Host-Kurzbefehl zum Bestätigen schloss das Panel bei beiden Auswahlen nicht unmittelbar. Die Endmeldung erschien jeweils erst beim späteren Wechsel zur MetaBase. Die Grenzen des Kurzbefehls sind in [wiedereintritt-airdrop-pause](wiedereintritt-airdrop-pause.md#reproduktion) dokumentiert.
- [Belegt, Spiel] Der Client verließ die offene native Auswahl ohne Absturz. Der Beitritt zur ursprünglichen Lobby wurde mit „The lobby no longer exists, the host closed it“ abgelehnt; das Host-Panel blieb offen. Über eine neu erstellte Lobby kehrte der Client mit zwei Spielern und ohne Absturz in dieselbe Host-Mission zurück. Er empfing dieselbe Auswahlsitzung, die er bereits vor der Trennung bestätigt hatte; das Panel erschien nicht erneut.
- [Belegt, Spiel] Nach einem weiteren Routenstart und `DD_OpenAirdrop 1` verließ der Client eine noch unbestätigte Auswahl. Auch hier scheiterte die ursprüngliche Lobby. In der Ersatzlobby öffnete sich dieselbe Auswahl beim Client erneut: Das Log meldet „Panel beim Client mit 3 Choices geöffnet“ und drei lokal erzeugte Belohnungen. Die Aufnahme zeigt das Panel noch beim Öffnen, daher ist die fertige Darstellung aller Items nicht bildlich belegt. Der Client-Kurzbefehl wählte das Messer; der Host meldete „Client bereit“, verbuchte die Wahl innerhalb des Testzeitfensters aber nicht.
- [Belegt, Spiel] Der direkte Kartenwechsel aus der MetaBase blieb dort stehen; erst der Routenstart brachte beide Instanzen in die zweite Mission. Dort konnte die Inventarprobe keinen vollständigen Vergleich bilden („Slot verweist auf ein Item ausserhalb von MyItems“). Das Log zeigt außerdem eine unvollständige Wiederherstellung des Client-Inventars beim Schließen der Auswahl zur Trennung. Ein Zusammenhang mit der Panel-Änderung ist nicht belegt.
- [Belegt, Spiel] Kein Absturz in der Testsitzung. Die bestehende Panel-Init wartete beim Client und wurde nachgeholt, auch nach dem zweiten Wiedereintritt. Der neue Warte-/Nachholpfad für den Auswahlaufruf wurde im Spiel nicht ausgelöst.

## Nächster Schritt

- Mit zwei Steam-Konten und `-NetProfile Internet` in dieselbe Lobby zurückkehren, während beim Host eine noch nicht vom Client bestätigte Auswahl offen ist. Anzeige, Bestätigung und bei verzögertem Panel-Inventar das Nachholen prüfen.

## Abnahme

- Airdrop- und Level-up-Auswahl erscheinen mit Items und lassen sich ohne Absturz bestätigen; das gilt auch nach dem Wiederbeitritt in die ursprüngliche Lobby.
- Bei verzögertem Panel-Inventar meldet der Client für dasselbe Panel erst „wartet auf Inventar“, dann genau einmal „nachgeholt“.
