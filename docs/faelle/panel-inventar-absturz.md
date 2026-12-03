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

### Lokaler Wiederbeitritt über den Mod-Loopback

- [Belegt, Code] Der bisherige Host-Status gab die Bestätigung nur bei zurückgehaltenem Host-Klick frei. Ein während der Auswahl neu verbundener Client zählt absichtlich nicht zu den Teilnehmern, auf die der Host wartet. Die Freigabe lässt ihn jetzt bei noch offener Auswahl bestätigen, sobald die anderen regulären Teilnehmer bereit sind. Vergabe, Sitzungs-/Revisionsprüfung und Inventar-Edit bleiben beim Host; der Test deckt die Freigabe für Wiedereinsteiger und den bisherigen Ablauf für reguläre Teilnehmer ab.
- [Belegt, Spiel] `Start-Session.ps1 -Mod -Tunnel Mod -NetProfile Internet -Map /Game/Maps/DDDynamic_Map -Godmode -Brief`, dann beim Host `DD_OpenAirdrop 1`. Nach `disconnect` und `open 127.0.0.1:7778` im selben Client-Prozess blieb dieser bei `0 Spieler`. Nach normalem `quit` und `Restart-Instance.ps1 -Brief` war der Client wieder mit zwei Spielern in der Mission. Der Host behielt Welt, Prozess und dieselbe offene Auswahl.
- [Belegt, Spiel] Nach dem Client-Neustart zeigt die Aufnahme alle drei Angebote: Pistole, Erste-Hilfe-Kit und den kleinen Rucksack als braune Rucksackfläche. `!shop choose 0` und `!shop confirm 0` wählten den Rucksack. Der Host legte ihn ins Client-Inventar, der Client meldete den vollständig übernommenen Edit. Der Host hatte weiterhin nicht bestätigt. Kein Absturz oder Absturzereignis.
- [Belegt, Spiel mit gezielter Verzögerung] Für die erste ansonsten bereite Client-Auswahl je Prozess die Inventar-Bereitschaft für dieses Panel in `PanelShowRewardsHook` und `TickHeldPanelRewards` über `GetTickCount64` 2.200 ms zurückhalten. Native Objekte und Zeiger bleiben unangetastet; danach gilt weiter die echte Inventarprüfung. Der lokale Testpatch `research/local/panel-reward-delay-423.patch` wird mit `DDCOOP_TEST_PANEL_REWARD_DELAY=1` beim Start und Client-Neustart aktiviert. Vor und nach dem Wiedereintritt wurde im echten Hook je dasselbe Panel einmal zurückgehalten und exakt einmal nachgeholt (2.210 bzw. 2.203 ms), anschließend waren die drei Angebote sichtbar. Der Testpatch ist kein Teil des PR; natürlich verspätetes Inventar beim Auswahlaufruf wurde im Spiel nicht getroffen.

## Abnahme

- Lokal erreicht: Eine Auswahl öffnet nach Wiedereintritt auf einem PC mit zwei Instanzen ohne Absturz. Anzeige, bestätigte Wahl, Warte-/Nachholpfad am nativen Hook und Policy-Regression sind belegt.
- `spieltest-offen` bleibt gemäß Repo-Regel für die externe Prüfung. Ein Steam-Lauf mit zwei Konten in unverändert derselben Lobby wurde nicht durchgeführt und ist kein Kriterium für die lokale #423-Abnahme.
