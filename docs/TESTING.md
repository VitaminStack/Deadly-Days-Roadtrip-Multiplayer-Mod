# Testen mit zwei Instanzen

Host und Client laufen auf einem PC unter einem Steam-Konto, ein zweiter PC ist für die Analyse nicht nötig. Beide Instanzen
bekommen ein eigenes `-UserDir`, der echte Spielstand bleibt also unberührt. Die Skripte stehen in [tools/](../tools/README.md).
Nur was zwei Steam-Konten braucht, etwa Steam-P2P, läuft auf zwei PCs, siehe [Test auf zwei PCs](#test-auf-zwei-pcs).

> **Crash-Reporter:** Abstürze sind hier normal, und der `CrashReportClient` kann Berichte mit Spielstand an Pixelsplit schicken.
> `Start-Session.ps1` startet deshalb immer den Crash-Schutz und bricht ab, wenn er nicht läuft. Die Exe also nicht von Hand mit
> Spike starten, und `-unattended` niemals verwenden. Hintergrund im [Spike-Ergebnis](../research/spikes/a-connect/README.md#crash-reporter).
> Mod und Spike sperren den Reporter zusätzlich selbst, `CrashGuard` bleibt trotzdem die erste Schicht, weil beide erst nach dem Spielstart greifen.

## Mod im Spiel testen

Die Mod unter `src/` kommt mit [tools/Deploy-Mod.ps1](../tools/README.md#deploy-modps1) ins Spiel und startet dann in beiden Instanzen einer Sitzung.
Jede Instanz schreibt `DDSurvivors/Binaries/Win64/DDCoop/logs/ddcoop-<pid>.log`. Am einfachsten geht das in einem Schritt:

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Start-Session.ps1 -Build -Mod
```

Das baut Spike und Mod, installiert die Mod und startet die Sitzung. `Get-Status.ps1` zeigt die Mod-Logs beider Instanzen.
Mit der Mod kommen die Spielfehler-Fixes von ihr, der Spike lässt seine aus (Spike-Log: `Patch: Spielfehler-Fixes kommen von der Mod`), siehe [Patches](../src/Game/README.md#patches).
`Stop-Session.ps1` entfernt die Mod danach wieder, sonst lädt auch ein normaler Spielstart sie ohne Crash-Schutz. Ohne `-Mod` nimmt
`Start-Session.ps1` eine fest installierte Mod vorher heraus und warnt: Mit ihren Patches ließe der Spike die Karte aus, und ohne Tunnel
der Mod fielen die Figuren durch den Boden. Wer die Mod danach wieder fest im Spiel haben will, führt `Deploy-Mod.ps1` aus.

### Tunnel der Mod prüfen

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Start-Session.ps1 -Mod -Tunnel Mod
```

Statt des Spike-Tunnels verbindet dann der Transport der Mod aus `src/Net`. Der Host startet mit `-ddcoop_transport=host`, der Client
mit `-ddcoop_transport=loopback`, auf zwei PCs mit `-Role Client -Tunnel Mod -Peer <SteamID64 des Hosts>`. Sobald im Mod-Log des
Clients `Transport: verbunden` steht, öffnet der Spike `127.0.0.1:7778`. Die Statistik steht alle 30 s im Mod-Log, siehe
[Net](../src/Net/README.md#transport-transport).

### Steam-Lobby der Mod prüfen

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Start-Session.ps1 -Mod -Tunnel Lobby
```

Beide Instanzen starten gleichzeitig ohne Lobby-Schalter, der Host mit `-ddcoop_localtest`: Nur damit nimmt er den Client
unter demselben Konto über 127.0.0.1 an, siehe [Zugriffskontrolle](../src/Net/README.md#zugriffskontrolle-lobby-auth). Sobald der Spike geladen ist, erstellt der Host die Lobby über
das Overlay der Mod und wird selbst Listen-Server in der MetaBase, der Client tritt ebenso mit der Lobby-ID bei (`Overlay.ps1`).
Mit `-Clients 2` oder `-Clients 3` starten weitere Clients mit eigenem Testordner und Tunnel-Port (`-ddcoop_clientport`), siehe
[Bis zu vier Spieler](MEHR_SPIELER.md#test-mit-mehreren-instanzen). `Run-Route.ps1` läuft auch mit diesen Sitzungen.
Die Abstürze beim Beitritt ohne Spike (Host `0x5901CE8`, Client `0x56B16D9`, 04.11.2026) verhindert inzwischen die Mod selbst,
siehe [Nur Mod, ohne Spike](#nur-mod-ohne-spike). Die Schalter `-ddcoop_lobby` und `-ddcoop_lobby_delay` der Mod gibt es weiter, das Skript braucht sie nicht.
Auf zwei PCs: Host mit `-Role Host -Tunnel Lobby`, die Ausgabe nennt die Lobby-ID, Client mit `-Role Client -Tunnel Lobby -Peer <Lobby-ID>`.
Die Lobby-ID gehört zu keinem Konto und verfällt mit der Lobby. Einladungen über Steam prüft man nur mit zwei Konten: Overlay
mit **F8**, „Einladen“, Freund wählen, beim Freund „Spiel beitreten“. Siehe [Net](../src/Net/README.md#steam-lobby-steam-lobby).

- **Einladung bei geschlossenem Spiel:** Client mit `-Role Client -Mod -Tunnel Lobby -NoSpike -SteamLaunch`, ohne `-Peer`. Steam startet
  immer seine eigene Installation, darum legt das Skript die Mod dorthin statt in `PinnedGameDir` (gleicher Build nötig), startet den
  Crash-Schutz und wartet bis `-JoinTimeoutSeconds` auf das Spiel, das Steam nach der angenommenen Einladung startet. Es meldet nur, ob
  `+connect_lobby` dabei war, und wartet auf „Start über Steam-Einladung“ im Mod-Log. Das Spiel läuft ohne eigenes `-UserDir`, die Mod
  speichert in `SaveGames_DDCoop`. `Stop-Session.ps1` nimmt die Mod wieder aus der Steam-Installation.
- **Konto außerhalb der Lobby:** `-Role Client -Mod -Tunnel Mod -NoSpike -Peer <SteamID64 des Hosts>` gegen einen Host mit `-Tunnel Lobby`.
  Ohne Spike verbindet danach niemand das Spiel, erwartet ist der Abbruch mit „nicht Mitglied seiner Lobby“ (Grund 1005).
- Ablauf für Beitritt und geordnetes Verlassen: `Guided-Test.ps1 -Steps tools/spike/guided/lobby-abnahme.txt` nach dem Start des Clients.

### Nur Mod, ohne Spike

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Start-Session.ps1 -Mod -Tunnel Lobby -NoSpike -Brief
powershell -ExecutionPolicy Bypass -File tools/spike/Run-Route.ps1 -Start -NoSpike -Days 1 -StayLast
```

So läuft das Spiel wie im Release: nur `DDCoop.dll`, kein `spike.dll`. Crash-Schutz, eigene `UserDir` und Sperre bleiben gleich.
Das Skript prüft nach dem Hauptmenü und am Ende, dass `spike.dll` nicht geladen ist. Ohne Spike gibt es keine Konsolenbefehle,
also nur `-Tunnel Lobby` und die MetaBase als Ziel, kein `-Godmode`, kein fester Seed und kein `!finish`. `Run-Route.ps1` endet darum
in der ersten Mission. Ein frischer Test-Spielstand fährt nach „So wird gespielt“ ohne Routenkarte direkt los, sonst sucht das Skript den
Knoten für Tag 1 in der linken Spalte. `Send-SpikeCommand` bricht in so einer Sitzung mit einer klaren Meldung ab.

Ohne `!finish` endet der Tag nur durch Spielen: im Host-Fenster den Tag zu Ende spielen, zum Bus, dann Rundenübersicht, Lager und Routenkarte. Am 24.11.2026 auf `26786272` (ein PC) lief das bis Tag 2 ohne Absturz, mit Rundenübersicht, Lager und Routenkarte beim Client, siehe [Spike](../src/Game/README.md#spike).

### Mod-Overlay prüfen

Nach einem Build mit dem Paket `overlay` zeigt **F8** im aktiven Spielfenster das Statusfenster; erneutes F8 oder dessen Schließen verbirgt es. Pro Prozess darf nur dessen eigenes Overlay erscheinen. Beim Wechsel zu einer anderen Anwendung bleibt ein eingeschaltetes Overlay über dem Spielfenster sichtbar (seit `overlay-fokus`), beim Minimieren verschwindet es und kommt nach Wiederherstellen zurück. „Lobby-ID kopieren“ ist nur mit Lobby aktiv und legt die ID in die Zwischenablage. Fenster verschieben und DPI/Lesbarkeit sowie Tab-Bedienung prüfen. Keine fremde Testsitzung dafür bedienen.

Mit Steam bedienen die Lobby-Knöpfe die echte Lobby der Mod (`steam-lobby`), siehe [Steam-Lobby der Mod prüfen](#steam-lobby-der-mod-prüfen). Nur ohne Netzwerkbackend, etwa ohne laufendes Steam, bleiben sie deaktiviert und der Status lautet „Netzwerk noch nicht angebunden“. Fenster- oder randlosen Modus verwenden, kein exklusives Vollbild. Das Overlay pausiert das Spiel nicht. Optionen in `ddcoop.ini`, API und Testgrenzen stehen in [src/UI](../src/UI/README.md). Die [sichtbare Host-/Client-Abnahme vom 03.11.2026](../src/UI/README.md#sichtbare-spielabnahme-03112026) ist bestanden; die CI prüft weiterhin nur Modell und unsichtbaren Fenster-Lebenszyklus, keine Spielgrafik.

## Spielzeit sparen

Pro PC läuft nur eine Sitzung, Spielzeit ist der Engpass. Darum:

- **Bestätigungstests bündeln.** `py tools/tasks.py tests plan` zeigt verfügbare ausstehende
  Prüfungen mit ihren ursprünglichen Abnahmen und lässt aktive fremde Arbeit aus. In einer
  Sitzung nacheinander abarbeiten; je Kennung Build/Mod-Stand, Beobachtung und Beleg notieren.
  Teststände mit `tests update`, nur vollständig bestandene Abnahmen mit `tests pass` im
  eigenen Wartungs-Worktree aktualisieren. Das braucht keine Entwicklungsreservierung je Test
  und macht wartende Tests nicht zu „in Arbeit“. [Befehle](../tools/README.md#bestätigungstests).

- **Code und Spieltest trennen.** Code und `Build-Mod.ps1 -Test` laufen ohne Spiel und parallel. Spieltests sammeln und in einem Block
  fahren, die Sitzung dabei weiterverwenden statt sie je Prüfung neu zu starten.
- **Warten statt abbrechen.** `Start-Session.ps1 -Wait 1800` reiht sich hinter eine fremde Sitzung ein und startet, sobald sie endet.
- **Nur neu starten, was nötig ist.** `Restart-Instance.ps1` startet nur den Client neu (etwa 20 s). `-Build` nur, wenn sich der Spike geändert hat.
  Hält der Host direkt nach dem Beenden noch die alte Verbindung („Die Sitzung des Hosts ist voll“), erstellt er eine neue Lobby und
  der Client tritt ihr bei, das macht das Skript selbst.
- **Logs zuerst kurz lesen.** `Collect-Logs.ps1` legt je Mod-Log eine `*.summary.txt` an (`py tools/log_summary.py <log>`): Warnungen, Fehler, Abstürze und Patch-Listen. Zuerst sie lesen, das volle Log nur abschnittsweise.
- **Kurz ausgeben.** `Start-Session.ps1`, `Restart-Instance.ps1`, `Get-Status.ps1`, `Start-Run.ps1` und `Travel-Day.ps1` kennen `-Brief`:
  eine Zeile je Instanz (Karte, Spieler, Rolle), eine für Inventar und eine für Abstürze. Volle Ausgabe und Bilder nur ansehen, wenn
  etwas nicht stimmt. `Travel-Day.ps1` wartet auf die neue Karte mit beiden Spielern statt fest 35 s, meist reichen 10 s.
- **Skripte statt Klicks.** `Overlay.ps1` bedient das Overlay, `Watch-Net.ps1` zeigt Meldungen mit Zeit, `Test-NetEnd.ps1` prüft das
  Sitzungsende in rund einer Minute. `Test-Rejoin.ps1 [-Rounds 3]` lässt den Client in einer Mission (`-Map /Game/Maps/DDDynamic_Map`)
  über den Testkanal gehen und im selben Prozess wieder beitreten und prüft, ob er die Karte des Hosts übernimmt (`wiedereintritt-karte`).
  `Test-ClientKill.ps1 [-HoldSeconds 130]` beendet den eigenen Client in der Mission hart und
  beobachtet den Host (`opt-host-absturz-trennung`); mit Sensenmann vorher beim Host `Send-SpikeCommand <host-pid> '!shop reaper 3'`
  und mindestens 130 s beobachten, der Absturz kam erst mit der nächsten Garbage Collection. Wer eine Prüfung zum zweiten Mal von
  Hand macht, schreibt dafür ein Skript.

| Start (05.11.2026, ein PC) | Vorher | Jetzt |
|---|---|---|
| `-Mod -Tunnel Lobby` bis MetaBase | 220 s (mit erstem Mod-Build) | 28 s |
| `-Mod` bis MetaBase | 100 s | 42 s |
| `-Map /Game/Maps/DDDynamic_Map` ohne Mod | – | 37 s |
| Client nach Absturz wieder verbunden | voller Neustart | 20 s |

### Testkanal der Mod

Jede Sitzung mit `-Mod` startet die Instanzen mit `-ddcoop_control` und vermerkt `Control` in `session.json`. Die Mod öffnet dann die
Named Pipe `\\.\pipe\ddcoop-ctl-<pid>` (nur lokal, nur der eigene Benutzer, nie im Release ohne den Schalter). Eine Zeile Anfrage, eine
Zeile JSON-Antwort, Protokoll in [`src/Net/ControlProtocol.h`](../src/Net/ControlProtocol.h):

| Anfrage | Wirkung |
|---|---|
| `state` | Welt, Paket, Rolle, Spieler, Clients, Sitzung (`state`, `session`, `lobby`, `members`, `ping`, `message`, `canCreate`, `canJoin`, `canInvite`, `canLeave`) |
| `lobby create`, `lobby join <id>`, `lobby invite`, `lobby leave` | Dasselbe wie die Overlay-Knöpfe (`Net::Session`) |
| `lobby mode own`, `lobby mode shared` | Koop-Modus für die nächste Lobby wie die Auswahl im Overlay, nur ohne Sitzung und im Hauptmenü oder in der MetaBase, sonst Fehler mit Grund. `state` nennt `coopMode`, `coopModeLocked` und `canChooseMode`. `Start-Session.ps1 -CoopMode Shared` und `Overlay.ps1 Host mode -Mode Shared` nutzen ihn |
| `day` | Nur lesen: alle skalaren Reflexionsfelder des GameState, seiner Unterobjekte (Tank, Nacht, Gefahr, Wallets) und aller `DDObjective`. `py tools/spike/day_state.py <host-pid> <client-pid>` vergleicht beide Seiten, `Run-Route.ps1 -DayState [-DaySeconds 200]` nach jeder Ankunft, spät am Tag und auf der Routenkarte |
| `console <text>` | Konsolenbefehl des Spiels, etwa `open 127.0.0.1:7778` |
| `travel <Karte>` | Reise wie das Spiel über `SeamlessTravelToLevel` (Ladeablauf, Nacht), nur als Host; geht das nicht, `servertravel <Karte>?listen` |
| `run state` | Spielablauf, nur lesen: `continue` (Fortsetzen der Rundenübersicht sichtbar und aktiv), `confirm` (Bestätigen im Lager), `route` (Routenkarte offen), `nodes` (Routenknoten mit `i`, `x`, `y`), `pois` (POIs der MetaBase mit Panel) |
| `run start` | Löst den Startring der MetaBase für den lokalen Spieler aus, die Figur bleibt stehen. Öffnet die Routenkarte, bei einem frischen Spielstand zuerst die Seite „So wird gespielt“ |
| `run node <n>` | Wählt den Routenknoten `n` aus `run state` |
| `run continue`, `run confirm` | Fortsetzen in der Rundenübersicht, Bestätigen im Lager |
| `ui buttons` | Alle sichtbaren Spielknöpfe mit Name, Klasse, Besitzer, `enabled` und Lage im Fensterinhalt, dazu unter `skipped`, woran die übrigen scheiterten |
| `ui press <x> <y>` | Drückt den sichtbaren, aktiven Spielknopf an diesem Punkt des Fensterinhalts, ohne Maus und Fokus |

In `tools/spike/Common.ps1` stehen `Invoke-ModControl` und `Send-ModControl` (roh), `Send-GameConsole` und `Send-GameTravel`
(Kanal oder Spike). `Get-NetState`, `Get-OverlayState`, `Invoke-OverlayAction`, `Join-HostLobby` und `New-OverlayLobby` nehmen in solchen
Sitzungen die Pipe statt `netstate.py`, Overlay-Fenster und Befehlsdatei und geben dieselben Felder zurück. Antwortet die Pipe nicht
(Spiel startet noch), liest `Get-NetState` wie bisher den Speicher. Die Sync-Anzeige für `Test-Desync.ps1` gibt es nur im Fenster
(`Get-OverlayState -Window`). Ohne Mod und beim Start über Steam (`-SteamLaunch`) bleiben die alten Wege.

Gemessen am 07.11.2026, ein PC, Build 26495302: `Start-Session.ps1 -Mod -Tunnel Lobby -NoSpike` 27 s bis zur MetaBase mit beiden Spielern
(vorher 28 s), `Restart-Instance.ps1` 16 s (vorher 20 s), `Test-NetEnd.ps1` 50 s mit allen Fällen bestanden (vorher rund eine Minute).
Spike-Befehle wie `!finish`, `!round`, `!god` und `!tunnel` kennt der Kanal nicht, sie bleiben Sache des Spikes.

### Ohne Maus und Tastatur

Der Nutzer arbeitet während der Tests am selben PC.
**Kein Skript und kein Agent erzeugt echte Maus- oder Tastatureingaben oder holt ein Fenster nach vorn.**

- **Spielablauf über den Testkanal.** `Start-Run.ps1`, `Travel-Day.ps1`, `Run-Route.ps1` und `Complete-RoundEnd` schicken `run start`, `run node <n>`, `run continue` und `run confirm`.
  Die Mod ruft dafür im Prozess den Einstieg des Spiels auf ([`src/Game/TestFlow.cpp`](../src/Game/TestFlow.cpp)): die Empfänger von `UButton.OnClicked` im Spielknopf, dieselbe Liste, die ein Mausklick ruft, und `WorldspacePOI.TriggerCollisionActionForPlayer` für den Startring.
  Es bleibt der native Ablauf dieser Instanz, ohne neue Nachricht zwischen Host und Client.
  Ein Knopf, der noch nicht sichtbar oder deaktiviert ist, wird abgelehnt (`ok=false`); die Skripte wiederholen dann, statt fest zu schlafen.
- **Jeder andere Knopf:** `ui buttons` listet die sichtbaren Spielknöpfe mit ihrer Lage, `ui press <x> <y>` drückt den Knopf an einem Punkt des Fensterinhalts.
  In `Common.ps1`: `Invoke-RunFlow <pid> '<Befehl>'`, `Get-RunState`, `Wait-RunFlow`, `Select-RouteNode`.
- **Echte Eingabe ist gesperrt.** `Game-Input.ps1` mit `click`, `key`, `drag` oder `hold` und `Focus-Window.ps1` brechen mit einer Meldung ab.
  Nur mit `-AllowRealInput` laufen sie wie früher; ein Agent setzt den Schalter erst, wenn der Nutzer dem einzelnen Schritt ausdrücklich zugestimmt hat.
  `shot` und `pixel` bleiben frei, sie lesen nur das Fenster (`PrintWindow`) und aktivieren es nicht.
- **Ohne Testkanal kein Rückfall.** In einer Sitzung ohne `-Mod` oder nach dem Start über Steam (`-SteamLaunch`) brechen diese Skripte ab (`Assert-RunFlow`), statt still Maus und Tastatur zu nehmen.
  `Run-Route.ps1 -Start` startet deshalb immer mit `-Mod -Tunnel Lobby`.
  `Test-TwoPc.ps1` (Spike ohne Mod) kommt nur noch bis zur MetaBase; den Run startet dort ein Mensch.
- **Das Spiel nimmt sich den Vordergrund nicht.** Mit `-Mod` starten die Instanzen mit `-ddcoop_nofocus`.
  Die Mod lehnt dann jede Aktivierung des Spielfensters ab, die nicht vom Nutzer kommt (Klick ins Fenster, Alt-Tab), siehe `InstallQuietWindows` in [`src/Mod/Control.cpp`](../src/Mod/Control.cpp).
  Ohne den Schalter holt sich das Spiel beim Start selbst den Vordergrund, sobald der Nutzer einige Zeit nichts eingegeben hat; der Start über `Start-GameProcess` (`SW_SHOWNOACTIVATE`) allein verhindert das nicht, und Sitzungen ohne `-Mod` haben nur ihn.
  Die Skripte verschieben und vergrößern Fenster nur mit `SWP_NOACTIVATE`.
- **Tests aktivieren keine Fenster.** `Build-Mod.ps1 -Test` (C++- und Python-Tests) bringt kein Fenster nach vorn.
  Die UI-Tests lösen Knöpfe mit `WM_COMMAND`/`BN_CLICKED` aus, nie mit `BM_CLICK`, das einen Mausklick nachahmt und das Overlay aktiviert; `WindowTests.cpp` prüft, dass der Overlay-Thread danach weder aktives Fenster noch Fokus hat.
  Testfenster bleiben verborgen oder tragen `WS_EX_NOACTIVATE`. Belegt am 30.11.2026 mit `Watch-Focus.ps1` während eines vollständigen Laufs.
- **Nachmessen:** `Watch-Focus.ps1` meldet jeden Wechsel des Vordergrundfensters per `SetWinEventHook`, auch einen von wenigen Millisekunden, mit Prozess und Fensterklasse.
  Es zählt Wechsel auf ein Spielfenster, auf ein Testprogramm (`-Forbid`, Vorgabe `UITests`, `CoreTests`, `GameTests`, `NetTests`) und auf Prozesse, die erst während der Messung entstanden.
  Dazu protokolliert es neue Fenster solcher Prozesse und liest alle 20 ms `GetCursorPos` für Maussprünge in ein Spielfenster.
  Es erzeugt selbst keine Eingabe. Ein Klick des Nutzers ins Spielfenster zählt mit.

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Watch-Focus.ps1 -Seconds 600
```

Was der Kanal nicht kann: laufen, zielen, kämpfen, Gegenstände im Rucksack ziehen (`drag`) oder halten (`hold`).
Das spielt ein Mensch ([Mensch und Skript zusammen](#mensch-und-skript-zusammen)), oder es geht über Spike-Befehle wie `!shop` und `!give`.

### Gezielt in eine Karte

Mit der Umgebungsvariable `DDCOOP_TEST_MAP_PROFILE` erzeugt der Host jede Missionskarte mit dem genannten Profil statt mit dem des
Routenknotens, etwa `/Game/Map_Generation/Blueprints/MapEvents/MGP_MerchantEvent.MGP_MerchantEvent` für das Händler-Event. Vor
`Start-Session.ps1` setzen, die Instanzen erben sie. Der Client bekommt das Profil wie sonst vom Host; im Log steht
`Karte: Testschalter DDCOOP_TEST_MAP_PROFILE`. Ziele und Rundenende bleiben die des Routenknotens. Mit
`-Map /Game/Maps/DDDynamic_Map` reist `Start-Session.ps1` ohne Routenkarte direkt in eine Mission mit diesem Profil. Variable und `-Map`
aus PowerShell setzen, nicht aus der Git-Bash: Sie schreibt Werte, die mit `/Game` beginnen, in einen Windows-Pfad um; dann ist das
Profil „nicht ladbar“ und die Reise wird abgelehnt.

Seit `labyrinth-event-client` übernimmt der Schalter auch die Kartengröße des Profils (`MaxSizeInTiles`, Logzeile „Testschalter setzt
die Größe des Profils“). Vorher kam sie vom Routenknoten oder von `-Map`. Für Event-Profile mit fester Größe ist das nötig: Das
Labyrinth braucht 13 × 9 Kacheln, sonst setzt der Generator nur Ersatzkacheln (Pflaster) und es entsteht gar kein Labyrinth.

Mit `DDCOOP_TEST_MAP_PROFILE_EVERY=2` gilt das Profil nur für jede zweite Missionskarte des Prozesses, beginnend mit der ersten;
dazwischen kommt das Profil des Routenknotens. So wechseln Karten-Event und normale Karte, und die Reise aus einem Event in eine
normale Karte lässt sich in einer Sitzung mehrmals fahren (`karte-nach-labyrinth-absturz`).

Mit `DDCOOP_TEST_CLIENT_MAP_DELAY_MS=<ms>` beginnt der Client jede Kartenerzeugung frühestens so viele Millisekunden nach dem Aufruf
des Spiels, wie ein langsamer Client (`spawn-nach-kartenaufbau`). Log: `Karte: Testschalter DDCOOP_TEST_CLIENT_MAP_DELAY_MS`. Der
Schalter verschiebt nur den Start der Erzeugung, nicht ihre Dauer und nicht das Eintreffen der eigenen Figur. Der Host ignoriert ihn,
er darf also für beide Instanzen gesetzt sein. Die Zeilen `Spawn-Messung: …` zeigen in den ersten 30 s jeder Missionswelt Ort und
Bewegungsmodus der Client-Figur, beim Client auch das Ende seiner Erzeugung und seinen Busplatz. Auf einem PC haben beide Logs
dieselbe Uhr.

Mit `DDCOOP_TEST_CLIENT_FLOOR_DELAY_MS=<ms>` schaltet der Client bei seinem Busplatz die Kollision der Komponenten unter dem Busort
ab und nach so vielen Millisekunden wieder ein, wie bei einem Boden, der spät kommt (`busplatz-ohne-boden`). Log: `Busboden:
Testschalter …`. Die Mod hält die eigene Figur dann am Busort, bis Boden da ist, höchstens 5 s laufende Weltzeit. `DDCOOP_TEST_CLIENT_BUS_HOLD_OFF=1`
schaltet das Halten für den Gegentest ab; mit 1500 ms fällt die Figur dann durch die Karte. Der Host ignoriert beide Schalter. Die
Zeilen `Busboden: …` zeigen bei Host und Client in jeder Zone Boden, Ort, Modus, Fallgeschwindigkeit und Weltzeit am Busplatz und in
den Frames danach. `Busplatz: geschont … bei (…), Kugel Radius …` nennt je geschontem Actor Ort und Kugel, um die die Freiräumung
räumt, `Freiräumung zerstörte N von M Actors` was sie zerstört hat, `Spielerfigur bei (…) fern vom Bus, nicht auf der Schonliste` eine
Figur, die die Mod deshalb nicht schont. `DDCOOP_TEST_BUS_ALL_FIGURES=1` schont wie früher alle Spielerfiguren, bei Host und Client,
für den Gegentest.

Der Client beginnt seine Kartenerzeugung erst, wenn seine eigene Figur in der PlayerArray steht, höchstens 10 s nach dem Aufruf des
Spiels (`busplatz-vor-figur`). Log: `Karte: Client wartet auf seine eigene Figur …`, dann `Karte: eigene Figur nach … ms da`. Beim
Wiederbeitritt kommt das fast immer vor, beim Zonenstart nach einer Reise auf einem PC nie. `DDCOOP_TEST_CLIENT_FIGURE_WAIT_OFF=1`
schaltet das Warten für den Gegentest ab. Dann fehlt beim Wiederbeitritt der Busplatz des Clients
(`Spawn-Messung: Client-Erzeugung fertig ohne Busplatz des Clients`), und die Figur fällt am Startpunkt endlos. Nachstellen: Zone
betreten, mindestens 15 s warten, `Test-Rejoin.ps1 -Rounds 5`. Die Zeilen `Busort: Freiräumung des Clients …` nennen bei jedem
Busplatz des Clients Schonliste und Ort des Busses. Der Host ignoriert den Schalter.

**Blockade-Zonen ohne Eingaben** (gemessen am 26.11.2026 auf `26786272`, `opt-zonenziel-anzeige`): Profil
`/Game/Map_Generation/Blueprints/MapEvents/TitanBlockage/MGP_TitanBlockage.MGP_TitanBlockage` („Töte alle Titanen!“, 10 Titanen). Mit
`-Godmode` sterben sie ohne Eingaben in rund 80 s, dann schließt der Host das Ziel ab; für den nächsten Durchlauf neu in die Karte
reisen. `…/MapEvents/HighwayBlockage/MGP_HighwayBlockage.MGP_HighwayBlockage` zeigt das Ziel der Autobahn-Blockade, Fortschritt braucht
dort Eingaben. Ziele beider Seiten nennt die Anfrage `day` (`day_state.py`).

**Bedrohungsstufe vorspulen** (Lasttests, nur Host): `Send-GameConsole <host-pid> '!cheats'`, danach `Send-GameConsole <host-pid> 'DD_SetThreatLevel 60'`. Mit der Stufe steigt die Gegnergrenze, bei 60 waren es rund 500 Gegner (`opt-gegner-spawnverzug`). In der Mission geht es auch über „Threat +5/-5“ im Dev-Tab des Hosts.

**Sensenmann gezielt auslösen** (mit Spike, nur Host): `Send-SpikeCommand <host-pid> '!shop reaper 3'` stellt den nativen
Zeitgeber des `AReaperSpawner` auf 3 s. Die Konsolenbefehle des Spiels dafür (`SpawnReaper`, `SetSpawnReaperAfterMinutes`,
`KillReaper`) wirken im Shipping-Build nicht. Die Ansage beim Client kam 3,4 bis 3,6 s nach dem Befehl, der Sensenmann dort unter 1 s nach dem Host (gemessen in
`DDDynamic_Map` und `MGP_City_LittleIndia`, `opt-sensenmann-ansage-client`). Die Karte braucht `ShouldSpawnReaper`; den setzt der Befehl selbst,
wenn der Spawner einen laufenden Zeitgeber hat. `py tools/spike/reaper_state.py <host-pid> <client-pid> --watch 90` zeigt je Seite Spawner (`WasReaperSpawned`, Empfänger von `OnReaperSpawned`), Sensenmann und Stoppuhr mit Zeit je Änderung (`opt-sensenmann-ansage-client`).

**Buspfeil ohne Eingaben** (mit Spike, `client-buspfeil`): Beide Figuren mit `!shop to <x> <y>` einige tausend Einheiten vom Bus
wegstellen, dann beim Host `!fx fuel 0`. `py tools/spike/bus_indicator.py <host-pid> <client-pid>` zeigt je Seite Freigabe, Tank
und Pfeil-Anforderungen; bei vollem Tank müssen beide Seiten gleich viele haben (je Figur eine). Für den Wiederbeitritt danach
`Test-Rejoin.ps1`, aber nicht, während der Host in einem Panel pausiert.

**Rundenende ohne echte Eingaben** (mit Spike): `!finish` beim Host, dann bei beiden `!shop click ContinueButton`, dann
`!shop confirm 0` und `!shop confirm 1` erst beim Host, danach beim Client. Für den nächsten Knoten `!shop callat <n> …` wie unten
der Reihe nach probieren, bis im Host-Log „Reise umgeleitet“ steht (gemessen: Index 14 und 16 nach Tag 1).

**Routenknoten ohne echte Eingaben** (mit Spike, gemessen auf beiden Builds am 17.11.2026). Damit stehen Biom, PCG-Graph und Tags
wie in einem echten Run zur Verfügung, ohne Klicks und Tasten:

```powershell
. .\tools\spike\Common.ps1
Send-SpikeCommand <host-pid> '!notutorial'; Send-SpikeCommand <client-pid> '!notutorial'
Send-SpikeCommand <host-pid> '!shop go 3'   # POI 3 ist der Startring der MetaBase, der Teleport löst ihn aus
Send-SpikeCommand <host-pid> '!shop call WP_Instructions_v2_C BndEvt__WP_Instructions_v2_WP_Button_Start_K2Node_ComponentBoundEvent_1_OnClickResponse__DelegateSignature'
Send-SpikeCommand <host-pid> '!shop callat 0 WI_MIssionChoiceElement_C BndEvt__WI_MIssionChoiceElement_ButtonImage_K2Node_ComponentBoundEvent_1_OnButtonClickedEvent__DelegateSignature'
```

Der zweite Aufruf bestätigt „So wird gespielt“. `Test-RouteMap` meldet danach die Routenkarte. Er geht erst, wenn der Dialog offen
ist, darum bei Bedarf wiederholen. `callat <n>` wählt den n-ten Knoten in der Reihenfolge der Objektliste. Index 0 war in beiden
Läufen Tag 1, oberer Knoten. Den Tag zeigt `MissionRouteInfo.RouteMissionStructureIdentifier` (+0xAF8 im `UMissionChoiceElement`).
`!shop go 3` gilt für die MetaBase beider Builds; `!shop poi` listet die POIs.

Grenzen (gemessen am 18.11.2026, `client-runstand-abbruch`): Die Nummern gelten nur für die erste MetaBase eines Prozesses. Nach einer
Rückkehr oder wenn ein früherer Client selbst hostet, lag der Startring auf POI 6 und der erste wählbare Knoten auf Index 6 bis 17;
dann POIs und Knoten der Reihe nach probieren, bis `state` eine andere Welt meldet. Beim zweiten Besuch fehlt der Dialog „So wird
gespielt“, die Routenkarte steht sofort offen. Verlassen wie über das Pausemenü, beim Client:

```powershell
Send-SpikeCommand <client-pid> '!shop call WP_PauseMenu_C BndEvt__WP_PauseMenu_BackToMenuButton_K2Node_ComponentBoundEvent_2_OnClickResponse__DelegateSignature'
Send-SpikeCommand <client-pid> '!shop call WP_PauseMenu_C ContinueReturnToMainMenu'
```

**Mehrere Tage ohne echte Eingaben** (gemessen am 21.11.2026 auf `26786272`, `boss-karte-absturz`, drei Tage am Stück): Nach der
Mission `!finish` beim Host, rund 7 s warten, dann die Rundenübersicht beim Client und beim Host schließen
(`!shop call WP_Round_Stats_C BndEvt__WP_Round_Stats_ContinueButton_K2Node_ComponentBoundEvent_6_OnClickResponse__DelegateSignature`).
Im Lager je Instanz `!shop panels` senden: Das Spike-Log nennt je Panel Index und Adresse. Bestätigt wird nur das Panel, dessen
Outer-Kette `WI_BusScreen_C` enthält (`!shop panels` nennt die Kette, der Index wechselt je Tag), mit `!shop confirm <n>`,
erst beim Host, dann beim Client. Danach meldet `Test-RouteMap` die Routenkarte. Den nächsten Knoten trifft `callat <n>` mit
wechselndem Index (gesehen 0, 1, 7, 9, 15, 16): der Reihe nach senden, bis im Mod-Log des Hosts eine neue Zeile „Reise umgeleitet“
steht. Das Boss-Profil für den Testschalter heißt
`/Game/Map_Generation/Blueprints/Fields/MGP_Burger_Boss_Nature.MGP_Burger_Boss_Nature`; damit ist jeder Tag eine Boss-Karte.
Einen Händler-Besuch beendet der Client ohne Eingaben über den Zurück-Knopf
(`!shop call WI_MerchantPanel_C BndEvt__WI_MerchantPanel_WP_Button_With_Glyph_1_K2Node_ComponentBoundEvent_0_OnClickResponse__DelegateSignature`)
und `!shop confirm <n>` am Panel, dessen Outer-Kette `WI_MerchantPanel_C` enthält; dazwischen läuft `!shop upgrade` wie an der Werkbank
(gemessen am 23.11.2026, `update-26786272-run`).

**Werkbank-Rezepte ohne Eingaben** (gemessen am 28.11.2026 auf `26786272`, `lager-rezepte-client`): Zutaten beim Host mit
`!give <ItemData> <Rarity>` (geht an jedes Spielerinventar), `!shop recipes` listet die 20 Rezepte mit Zutaten und Vorgaben. Im Lager
nach `!finish` beim Client `!shop craft <ItemData der Ausgabe>` je Rezept, dazu `!shop upgrade` für Ablegen; alles bleibt eine
Bearbeitung bis `!shop confirm <n>`. Die Seltenheiten im eigenen Inventar zeigt `!shop list`. `!shop sell <n>` verkauft das n-te Item dieser Liste
wie der Verkaufen-Knopf (`aufwertung-verkauf`: `!shop upgrade`, dann `!shop sell` auf die Ausgabe, dann bestätigen).
Gezielt (gemessen am 01.12.2026): `!shop list` nennt je Item den Platz, `!shop upgrade <a> <b>` legt genau diese zwei zusammen, `!shop repair <n>`
repariert genau dieses, `!shop craft <ItemData> <a> <b> [<c>]` nimmt genau diese Zutaten, ohne sie zu prüfen. `!shop bench <n> <ItemData>` bedient
dagegen die Werkbank des Spiels am Panel `n`: Rezept anzeigen, automatisch füllen, fertigen; hier wählt und prüft das Spiel die Zutaten.
Items vor `!finish` vergeben: Im pausierten Lager kommt beim Client kein neues Item an. `!give` legt jedes Item auch dem Host ins Lager;
mit mehr als fünf Items dort („Lager 7/5“) bleibt sein Bestätigen gesperrt und `run confirm` meldet „MainButton ist deaktiviert“. Eine offene Airdrop-Auswahl (`DD_OpenAirdrop`) vorher ganz
abschließen, sonst öffnet sich nach dem Lager keine Routenkarte.

**Hände je Waffe ohne Eingaben** (gemessen am 29.11.2026 auf `26786272`, `opt-haende-vorschau-items`): Beim Host `!cheats` und `!give <ItemData>`,
dann `Send-GameConsole <host-pid> 'DD_OpenAirdrop 1'` für eine Bearbeitung des Clients. `!shop place <ItemData> <x> <y> [Drehung]` legt auf
Pivot (x, y), mit Drehung n um n mal 90 Grad gedreht; `!shop take <ItemData>` nimmt heraus. Danach `!shop choose 0` und `!shop confirm 0` beim
Client, dann beim Host. `!shop hands` schreibt je Inventar die belegten Hände, den Abzug je Feld, die freien Felder, die Selektorfelder je Item,
je Waffe `GetHandsRequiredForItem` (normal, ohne Feld-Abzug, ohne Buff), die ungesenkten Hände, den Buff „Hände ignorieren“ und außerhalb des
Rucksacks die Form der Items. Beim Host frischt `DD_CheatAddExperience <n>` (Levelaufstieg) die Itemwirkungen auf, `!shop place` allein nicht.
`DDCOOP_TEST_SNAP_RESERVE=1` hängt beim Client nach dem ersten `SetupInventory` die Anzeige des ersten Rucksack-Items in die Reserve;
die Mod muss sie beim Ausrichten auslassen (`airdrop-rucksack-absturz`, Log „nicht ausgerichtet“).
Der Start-Rucksack hat 8 Felder; eine Zwei-Hand-Waffe auf ein Feld der Hantel passt nur gedreht (`!shop place ItemData_Shotgun 0 0 1`, Hantel `1 1`).

**Kopierladen ohne Eingaben** (gemessen am 26.11.2026 auf `26786272`, `opt-kopierladen`): Profil
`/Game/Map_Generation/Blueprints/MapEvents/MGP_CopyShopEvent.MGP_CopyShopEvent`. `!shop go 0` erreicht den POI nicht, die Tür blockiert;
erst `!shop to 2300 4700` vor den Laden, dann den Dialog mit `!shop call WBP_DialogOverlayWidget_C StopCurrentSpeech` weiterschalten, bis
er weg ist, danach `!shop to 2686 4755` und `!shop to 2703 4868`; das Panel geht auf. `!shop copy <ItemData>` zweimal senden: Das erste
öffnet die Auswahl, das zweite wählt das Item und drückt „Item kopieren“. Jede Instanz hat ihren eigenen POI; nach einer Kopie ist er weg,
für die nächste Kopie neu in die Karte reisen. Die Koordinaten gelten für dieses Profil, bei anderer Lage `!shop poi` lesen.

**Power-ups ohne Eingaben** (gemessen am 27.11.2026 auf `26786272`, `opt-powerups-client`): Die Client-Figur zuerst mit `!shop to <x> <y>`
beim Client weit von der Host-Figur wegstellen, beide stehen sonst am selben Ort. Beim Host legt `!shop powerup <Klasse> <Index> 200` ein
Power-up an die Figur (Index im PlayerArray, die Client-Figur war 1), beim Client löst `!shop powerup try 0` den eigenen Slot aus wie die
Taste. `py tools/spike/powerups.py <host-pid> <client-pid>` zeigt Leben, Regeneration, Loot-Radius und Slots; der Staubsauger wirkt nur 5 s.

**HP und MaxHP ohne Eingaben** (gemessen am 29.11.2026 auf `26786272`, `lager-hp-abweichung`): `!cheats` beim Host, dann `DD_DamagePlayerAtIndex <Schaden> <Index>` oder
`DD_SetAttribute Health <Wert> <Index>` (ohne Index wirkt es nicht). Items mit MaxHP-Wirkung (`ItemData_RottenHeart`, `ItemData_PizzaSlice`) per `!give`;
`!equip` legt sie sofort an, `!shop place` im Lager wirkt erst mit dem Bestätigen. `py tools/spike/health.py <host-pid> <client-pid> [--watch <s>]`
zeigt je Spieler (nach PlayerId) Basis und aktuellen Wert von HP und MaxHP, wie der Desync-Melder sie liest; `--items` listet Items mit Wirkung auf Health.

**Dash ohne Eingaben** (gemessen am 28.11.2026 auf `26786272`, `opt-dash-aufprall`): `!shop dash <x> <y>` dodgt die eigene Figur wie die
Leertaste, beim Client mit Meldung an den Host. In der Mission gilt (1, 0) als Welt +Y und (0, 1) als +X, ein Dash reicht rund 1000 Einheiten.
Vor ein Objekt stellen mit `!shop to <x> <y> 100`, rund 500 Einheiten davor; ohne Höhe behält die Figur ihre eigene und kann über einem Loch
fallen. Beide Figuren nah beieinander halten: Die Kamera ist gemeinsam, und ein Bruch außerhalb des Bildes bleibt nativ stumm. Gezählt
wird mit `!fx`, `!fx events BP_PowerUpCrate_C` und `!fx stack destruct` in beiden Instanzen.

Den Run-Stand eines Testordners liest `py tools/spike/run_save.py <UserDir>\Saved\SaveGames_DDCoop\SaveSlot_DDR_0.sav`.

### Mensch und Skript zusammen

Arbeitsteilung: Alles, was sich über Konsole, Befehle oder Skripte lesen oder steuern lässt, erledigt der Agent selbst, auch die Prüfungen
(Overlay, Logs, Netzzustand, Lobby, Reisen, Run-Start). Der Mensch übernimmt nur Spielaktionen: mit der Figur laufen, kämpfen,
Belohnungen wählen. Er springt dort ein, wo der Agent sonst erst eine Schnittstelle oder ein Skript bauen müsste.

**Der Mensch bedient keine Konsole.** Er schaut zu oder spielt, Rückmeldung gibt er im Chat. Starten, Schritte bestätigen, Prüfen und
Auswerten macht der Agent. Am 05.11.2026 wartete ein Tag-1-Test bei Schritt 3 auf Enter in der Konsole des Menschen. Seitdem bestätigt
der Agent die Spielschritte selbst:

1. Der Agent startet `Guided-Test.ps1` im Hintergrund und beobachtet die Ausgabe.
2. Bei einem Spielschritt gibt das Skript `WARTET [n/m] Aktion | Erwartet: …` aus. Der Agent sagt dem Menschen im Chat, was er spielen
   soll, und wertet währenddessen Logs und Zustand aus.
3. Meldet der Mensch im Chat, wie es lief, antwortet der Agent mit `Guided-Answer.ps1 ok`, `Guided-Answer.ps1 "<Abweichung>"`, `skip`
   oder `quit`. `Guided-Answer.ps1 status` zeigt den wartenden Schritt.

Endet eine Instanz oder kommt nach `-AnswerMinutes` (30) keine Antwort, bricht der Test ab und schreibt den Bericht.

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Guided-Test.ps1 -Steps tools/spike/guided/tag-1.txt -Start -Shots
```

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Guided-Answer.ps1 ok
```

Aufbau der Schrittdatei: eine Zeile je Schritt, `Aktion | Erwartung` für eine Spielaktion des Menschen, `> Skript.ps1 ...` für einen
automatischen Schritt aus `tools/spike`. `> Skript.ps1 ... | Muster` prüft automatisch und wiederholt bis zu 30 s, bis die Ausgabe zum
Muster passt. Das Skript hält je Schritt Dauer, neue Zeilen der Mod-Logs, Overlay- und Netzzustand, neue Abstürze und mit `-Shots` Bilder
beider Fenster fest und schreibt `research/local/guided/<Name>-<Zeit>/report.md`, den der Agent auswertet. Beispiele liegen in
`tools/spike/guided/`.

## Sitzung starten

Voraussetzung ist die Einrichtung aus [SETUP.md](SETUP.md). Die Skripte prüfen die Build-ID und brechen bei einem anderen Build ab.

**Pro PC läuft nur eine Sitzung**, auch über mehrere Klone und Worktrees hinweg. Sie belegt Port 7777 und die Spielfenster. Maus, Tastatur und Fensterfokus bleiben beim Nutzer, siehe [Ohne Maus und Tastatur](#ohne-maus-und-tastatur).
`Start-Session.ps1` bricht deshalb ab, wenn schon eine Sitzung läuft, und nennt den Ordner, aus dem sie stammt. Auch ein normal gestartetes Spiel muss vorher beendet sein.
Die Skripte beenden nur die eigenen Instanzen. Mit `-Restart` ersetzt man die Sitzung aus dem eigenen Ordner. Nach einem Absturz gibt sich die Sperre von selbst frei.
In einem Git-Worktree nutzen die Skripte `config/Local.props` aus dem Hauptordner.

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Start-Session.ps1
```

Das dauert gut anderthalb Minuten und endet in der `MetaBase`, mit beiden Spielern in derselben Welt. Die letzte Ausgabe zeigt den Zustand beider
Instanzen, darunter `role`, `clients` und `players`. Mit `-Map /Game/Maps/DDDynamic_Map` geht es direkt in eine Mission, dort starten
Gegner aber nicht von selbst (`!wave` hilft).

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Send-Command.ps1 Host '!finish'
```

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Stop-Session.ps1
```

Nach Änderungen am Spike startet `Start-Session.ps1 -Build` neu: Es beendet die eigene Sitzung, baut `spike.dll` und startet wieder. Die Befehle stehen in der
[Spike-Tabelle](../research/spikes/a-connect/README.md#patches). Alles andere läuft als Konsolenbefehl, etwa `open` oder `servertravel`.

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Get-Status.ps1 -Inventory
```

Das zeigt beide Prozesse, den Netzzustand, die letzten Logzeilen und Abstürze seit dem Start. Statt fester Pausen wartet
`Wait-Log.ps1 Host '<Muster>' -TimeoutSeconds 60` auf eine neue passende Logzeile, Exitcode 2 heißt: Die Instanz ist vorher beendet.

## Mission über das Spielmenü

Die Fenster sind 800 × 450 groß, der Host links, der Client rechts. Die Spike-Umleitung ist nach `Start-Session.ps1` scharf, sonst reist nur der Host.
`Game-Input.ps1` liest Bilder nur aus diesen Fenstern, nie vom Desktop, und aktiviert sie dabei nicht.
`click`, `key`, `drag` und `hold` sind gesperrt, siehe [Ohne Maus und Tastatur](#ohne-maus-und-tastatur); Knöpfe bedient der Testkanal:

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Game-Input.ps1 Host shot
```

```bash
powershell -ExecutionPolicy Bypass -Command ". tools/spike/Common.ps1; Invoke-RunFlow (Get-RolePid Host) 'ui press 398 417'"
```

Ohne Dateinamen landen Bilder unter `research/local/session/shots/`. `Game-Input.ps1 Host pixel <x> <y>` gibt die Farbe eines Punkts als `RRGGBB` aus.
Für den Ablauf über die Route gibt es drei Skripte, alle brauchen eine Sitzung mit `-Mod`. `Start-Run.ps1 [-Seed <n>]` geht aus der `MetaBase` bis zur Routenkarte und legt
`research/local/session/route.png` ab. Es löst den Startring über `run start` aus, die Figur des Hosts bleibt stehen, drückt bei einem frischen Spielstand den Knopf der Seite „So wird gespielt“,
erkennt die Routenkarte am Zustand `route` und versucht es bis zu dreimal. `Travel-Day.ps1 <x> <y>` wählt den Knoten, der dem Punkt im Bild am nächsten liegt (`Select-RouteNode`, höchstens 40 Pixel entfernt, sonst Abbruch mit der Liste der Knoten), prüft nach der Ankunft
Prozesse, Netzzustand und Inventare, beendet den Tag mit `!finish`, löst bei jeder lokalen Instanz Fortsetzen und Bestätigen im Lager aus
(`Complete-RoundEnd` in `Common.ps1`; der Host wartet seit `bestaetigen-rundenende` auf den Client) und legt die nächste `route.png` ab. Mit `-Stay` bleibt es
in der Mission. Stürzt eine Instanz ab, endet es mit Exitcode 2 und dem neuesten Bericht. Tutorial-Hinweise schaltet der Spike auf beiden Seiten selbst ab.

### Fester Routenlauf

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Run-Route.ps1 -Start
```

Das startet die Sitzung neu (`-Start`, immer mit `-Mod -Tunnel Lobby`), geht mit Seed `20795` auf die Route und fährt die Knoten (62, 213), (160, 213), (255, 213), (352, 112), (448, 230).
`-Days`, `-Seed` und `-Nodes` ändern den Lauf, `-StayLast` bleibt am letzten Tag in der Mission. Nach jedem Wechsel prüft `check_round.py`:
Welt, `PlayerArray` und PlayerStates (je 2), Figuren am Bus, Pause in `WorldSettings`, `MapTile`s, statische NetGUIDs der Spielerklassen
gegen den Host und neue `NewActor failed` im Log. Jede Zeile endet mit `sauber` oder `ABWEICHUNG` und den Gründen. Ergebnisse und Bilder
(3, 8 und 15 s nach der Knotenwahl, dann nach der Prüfung) liegen unter `research/local/session/runs/<Zeit>/`, die Prüfungen in `checks.jsonl`.
Exitcode 0 heißt alles sauber, 1 Abweichung, 2 Instanz beendet. Eine einzelne Prüfung geht auch von Hand:

```bash
py tools/spike/check_round.py <host-pid> <client-pid>
```

Von Hand geht es so:

1. Host-Fenster in den Vordergrund holen und rund 1,6 Sekunden `A` halten, bis die Figur im Ring steht.
2. Mission für Tag 1 in der Liste links anklicken, etwa bei (36, 124).
3. Fortsetzen bei (232, 241), Bestätigen bei (360, 240).
4. Einen Routenknoten anklicken. Die Lage ändert sich je Run.
5. Beide Instanzen landen in `DDDynamic_Map`, Gegner erscheinen von selbst.

In einem frischen `UserDir` kommen vorher Tutorial-Dialoge („Fortsetzen“ unter der Sprechblase) und die Seite „So wird gespielt“ (Knopf bei (398, 417)).
Danach öffnet sich direkt die Routenkarte, die Knoten für Tag 1 liegen in der linken Spalte, etwa bei (62, 113).
Für eine reproduzierbare Karte vor dem Öffnen der Routenkarte `Send-Command.ps1 Host 'DD_SetCurrentRunSeed <n>'` senden, siehe [Karte und Seed](archive/GAME_ANALYSIS.md#karte-und-seed).

Das Pausemenü (`Esc`) hat „Zurück zum Hauptmenü“ bei (396, 266). Mit `!finish` endet die Mission beim Host, danach kommt die Routenkarte für Tag 2.
Über die echte Route laden Tag 1 bis 4 sauber, an Tag 5 stürzt der Client ab, siehe [Pausierte Welt und Busplatz](archive/GAME_ANALYSIS.md#pausierte-welt-und-busplatz-testumgebung). Eine `servertravel`-Schleife ersetzt die echte Route dabei nicht.

### Latenz simulieren

Auf einem PC läuft alles über Loopback mit 0 ms, über das Internet sind 40 bis 150 ms und Verluste normal. Der Tunnel der Mod kann
Ping, Schwankung und Paketverlust simulieren, Einzelheiten in [Netzsimulation](../src/Net/README.md#netzsimulation-latenz-test):

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Start-Session.ps1 -Mod -Tunnel Lobby -NetProfile Internet -Brief
```

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Run-Route.ps1 -Start -NetProfile Internet -Days 1 -StayLast
```

| Profil | Ping | Schwankung | Verlust je Richtung |
|---|---|---|---|
| `Internet` | 120 ms | ±30 ms | 2 % |
| `Schlecht` | 250 ms | ±80 ms | 5 % |
| eigene Werte, etwa `80,10,1` | 80 ms | ±10 ms | 1 % |

Das Profil wirkt nur im Tunnel der Mod, also mit `-Mod -Tunnel Lobby` oder `-Tunnel Mod`. `Restart-Instance.ps1` übernimmt es aus der
Sitzung, `Get-Status.ps1 -Brief` zeigt je Instanz die letzte Messzeile aus dem Mod-Log.

**Wann mit Profil:** Abnahmen von Aufgaben, die Zustand zwischen Host und Client abgleichen (Bewegung, Kampf, Gegner, Eingaben,
Belohnungen, Kontrollnachrichten, Sitzungsende), laufen zusätzlich mit `-NetProfile Internet`. Wer Timing-Fehler sucht, nimmt `Schlecht`.
Ohne Profil bleiben Tests, die nur Start, Build oder Darstellung auf einer Seite prüfen, und alles, was Zeiten misst, die mit Latenz
nicht vergleichbar wären. Den Test über echtes Internet zwischen zwei Haushalten ersetzt das Profil nicht.

## Test auf zwei PCs

Manches lässt sich auf einem PC nicht prüfen: Steam lehnt P2P zum eigenen Konto ab, siehe [Steam-Tunnel](../research/spikes/a-connect/README.md#spike-e-steam-tunnel-tunnel).
Dafür laufen Host und Client auf zwei PCs mit zwei Steam-Konten, je PC nur eine Instanz. Solche Aufgaben haben in
[TODO.md](../TODO.md) die Bearbeitung **zu zweit**, etwa `tunnel-p2p`.
Solche Termine sind knapp: Alle offenen Prüfungen aus `py tools/tasks.py tests plan` und der [Checkliste](LIVETEST_CHECKLISTE.md) in einem Lauf bündeln,
offene [Probleme](../TODO.md#probleme) mit Spielzeit nebenbei nachstellen. Das ist eine Planungshilfe, keine Pflicht.

### Reservieren zu zweit

Zwei Personen teilen sich die Aufgabe, je eine Rolle. Jede reserviert ihre Rolle auf ihrem PC:

```bash
py tools/tasks.py claim tunnel-p2p <eigener-name> host
```

```bash
py tools/tasks.py claim tunnel-p2p <eigener-name> client
```

Das legt je Rolle den Branch `task/<kennung>/<rolle>`, den Worktree `.worktrees/<kennung>-<rolle>` und einen Draft-PR an.
`tasks.py list` zeigt beide Rollen, etwa `zu zweit: host reserviert (anna), client frei`. Wer beide PCs selbst bedient,
reserviert ohne Rolle wie sonst auch. Eine Rolle gibt man mit `py tools/tasks.py release <kennung> <rolle>` frei.

Abschluss: Der **Host-PR schließt die Aufgabe ab**. Er bringt die Doku, die TODO-Zeile und beide Berichte. Der Client-PR
enthält nur Änderungen, die auf der Client-Seite nötig waren, und seinen Bericht in der Beschreibung. Hat der Client nichts
geändert, kommt sein Bericht als Kommentar in den Host-PR, danach gibt er seine Rolle mit `release` frei. Beide arbeiten
auf demselben Stand von `main`: vor dem Test `git rev-parse --short HEAD` vergleichen.

### Vorbereitung auf beiden PCs

1. Einrichtung nach [SETUP.md](SETUP.md), Spiel-Build `26786272`. `Start-Session.ps1` bricht bei einem anderen Build ab.
2. Zwei verschiedene Steam-Konten, beide besitzen das Spiel, Steam läuft und ist online. Freundschaft ist nicht nötig.
3. Kein Port muss freigegeben werden: Steam vermittelt die Verbindung und leitet sie notfalls über eigene Relays. Fragt die
   Windows-Firewall beim ersten Start nach dem Spiel, reicht „Abbrechen“, der Tunnel spricht mit dem Spiel nur über `127.0.0.1`.
4. Auf jedem PC läuft nur diese eine Sitzung, kein anderes Spiel und keine zweite Testsitzung.
5. Absprache über einen Chat außerhalb des Spiels, etwa Discord: Der Host-PC zeigt beim Start seine SteamID, der Client braucht sie für `-Peer`.
   Die SteamID nie ins Repo, in Commits oder in PR-Texte schreiben.

### Automatischer Ablauf

Erst den Host starten, dann den Client. Jede Seite wartet bis zu 15 Minuten auf die andere (`-JoinTimeoutSeconds`).

Auf dem Host-PC:

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Test-TwoPc.ps1 -Role Host
```

Auf dem Client-PC, mit der SteamID aus der Zeile `Host bereit. SteamID fuer -Peer ...`:

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Test-TwoPc.ps1 -Role Client -Peer <SteamID>
```

Danach läuft alles ohne Eingriff:

| Schritt | Host-PC | Client-PC |
|---|---|---|
| Start | Spiel mit Spike und Crash-Schutz, Listen-Server, `!tunnel host`, zeigt die SteamID | Spiel mit Spike und Crash-Schutz, `!tunnel join <SteamID>`, dann `open 127.0.0.1:7778` |
| Verbinden | wartet, bis der Client im Spiel ist, dann `servertravel` in die `MetaBase` | wartet, bis der Host in die `MetaBase` reist |
| Run | `Start-Run.ps1 -Seed 20795`, dann `Travel-Day.ps1 62 213 -Stay` in die Mission an Tag 1. Beide brechen ohne Testkanal der Mod ab, der Schritt geht hier nur von Hand | `!notutorial`, wartet auf `DDDynamic_Map` |
| Messen | 120 s in der Mission, prüft alle 10 s, ob die Instanz läuft | ebenso |
| Bericht | `research/local/session/tunnel-host.txt` | `research/local/session/tunnel-client.txt` |

Die Sitzung läuft danach weiter, man kann also selbst weiterspielen. `Stop-Session.ps1` beendet sie, `-Stop` macht das gleich
am Ende. Weitere Schalter: `-Build` wie bei `Start-Session.ps1`, `-Godmode`, `-MissionSeconds`, und für eine andere
Route `-Seed`, `-NodeX`, `-NodeY`. Exitcode 0 heißt Ping und Route stehen im Log und der Client hat die Host-Karte übernommen (`MapGen: Client uebernimmt`), 1 heißt nicht belegt oder Abbruch. `-Mod` bricht seit `missionsstart` ab: Mit der Mod kommt die Host-Karte über ihren Kontrollkanal, den der Spike-Tunnel nicht trägt. Zwei PCs mit Mod gehen über die Lobby im Overlay. Ohne Host-Karte hat der Client keinen Boden, siehe [Host-Karte über den Tunnel](../research/spikes/a-connect/README.md#host-karte-über-den-tunnel-karte-tunnel).

Der Bericht kommt aus `tools/spike/tunnel_report.py`: Verbindung, Ping (Minimum, Median, Maximum), Pakete und verworfene Pakete,
Qualität, die Routenzeilen von Steam (direkt oder über Relay) und Abbrüche. SteamIDs und IP-Adressen sind darin maskiert, er darf
so in den PR. Von Hand geht es auch: `py tools/spike/tunnel_report.py <spike-log> --role Host`.

### Mit der Mod über die Lobby

Für Abnahmen mit der Mod ist das der übliche Weg, `Test-TwoPc.ps1` bricht mit `-Mod` ab. Erst der Host, die Ausgabe nennt die Lobby-ID:

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Start-Session.ps1 -Build -Mod -Role Host -Tunnel Lobby -Brief
```

Dann der Client mit dieser Lobby-ID, alternativ Einladung über das Overlay (**F8**, „Einladen“):

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Start-Session.ps1 -Build -Mod -Role Client -Tunnel Lobby -Peer <Lobby-ID>
```

Die Lobby-ID gehört zu keinem Konto, verfällt mit der Lobby und kommt trotzdem nicht ins Repo. Beide brauchen denselben Stand von
`main` und denselben Build. Der Spike läuft auf beiden Builds; `-NoSpike` bleibt für Läufe wie im Release. Bei unvollständiger Portierung eines neuen Builds kommt
`-PartialPatches`; ohne Spike gibt es keine Konsolenbefehle wie `!finish`. Ein Rundenende geht dann über vollen Tank und Busflucht,
den Tank füllt `py tools/spike/fuel.py <host-pid> --fill`. Ohne Eingabe geht es mit „Full Tank“ des Dev-Tabs, solange beide Figuren am Bus stehen, siehe [Rundenende auf 26669225](archive/OFFSETS-ALTE-BUILDS.md#rundenende-auf-26669225-rundenende-1-0-2). Ablauf und Ergebnisse eines solchen Termins:
[Live-Test 07.11.](archive/GAME_ANALYSIS.md#live-test-auf-zwei-pcs-am-07112026-livetest-0711).

### Von Hand oder in Teilen

`Start-Session.ps1` kennt dafür `-Role`. Ohne `-Role` oder mit `-Role Both` läuft alles wie bisher auf einem PC.

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Start-Session.ps1 -Role Host -Tunnel P2p
```

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Start-Session.ps1 -Role Client -Tunnel P2p -Peer <SteamID>
```

Danach gehen `Send-Command.ps1`, `Wait-Log.ps1`, `Game-Input.ps1` und `Get-Status.ps1` nur für die eigene Rolle; für die andere
melden sie, dass sie auf diesem PC nicht läuft. Den Run steuert der Host mit `Start-Run.ps1` und `Travel-Day.ps1`, dafür braucht seine Sitzung `-Mod` ([Ohne Maus und Tastatur](#ohne-maus-und-tastatur)). Am Rundenende muss der Client am eigenen PC
Fortsetzen und Bestätigen klicken; `Travel-Day.ps1` wartet bis zu 120 s darauf, dass der Host die Routenkarte zeigt.
Ohne Tunnel verbindet `-Role Client -Peer <Adresse>:7777` direkt, dafür muss der Host-PC UDP 7777 erreichbar machen.

### Grenzen

- `Run-Route.ps1`, `check_round.py` und der Inventarvergleich lesen beide Instanzen aus dem Speicher und gehen nur auf einem PC.
  Auf zwei PCs vergleicht man Inventare und Zustand über Bildschirmfotos (`Game-Input.ps1 <Rolle> shot`) und die Logs.
- Stürzt eine Seite ab, wertet sie `crashes.py --session` auf ihrem eigenen PC aus und schickt das Ergebnis der anderen.

### Live-Protokoll (live-protokoll)

Damit sich Probleme eines Live-Tests im Nachhinein zuordnen lassen, schreiben beide Seiten seit dem 22.11.2026 zusätzlich (nur lokal,
keine Nachricht, kein Format):

- `Mod gestartet, Mod-Version N, Spiel-Build B` beim Start.
- `Zustand (Weltwechsel|Takt): …` bei jedem Kartenwechsel und alle 60 s: Rolle, Karte, Spielerzahl, Zeitfaktor und Pause,
  Zeitanfragen des `UTimescaleManager`, eigener Schrott, Tank (aktuell/Maximum), Ping, Verbindungen und abgelehnte
  Kontrollnachrichten. Beide Logs nebeneinander zeigen, wann Tank, Schrott oder Zeitanfragen auseinanderlaufen. Der Client liest
  Tank und Schrott erst, wenn der GameState der Mission repliziert ist; bis dahin `-`.
- `MARKE n: …` mit derselben Zustandszeile, wenn der Tester **F9** drückt (Spiel- oder Overlay-Fenster im Vordergrund, kurzer Ton).
  Nur im eigenen Log; für einen Vergleich drücken beide. Die Zeiten im Log sind UTC.

Nach dem Test packt `tools/spike/Collect-Logs.ps1` Mod-Logs, Absturzberichte der Testinstanzen und Absturzereignisse ohne Bericht
(Windows-Ereignis 1000) in ein Zip unter `research/local/livetest`. So fehlen die Absturzdaten des Hosts nicht mehr, die sonst auf
seinem PC unter `Saved/Crashes` liegen bleiben. Beleg 22.11.2026, ein PC, zwei Instanzen, `26786272`: Zeilen auf beiden Seiten bei
Hauptmenü, MetaBase und Mission, eine Zeile je Minute, Marke über F9 beim Client. Checkliste: [Live-Test](LIVETEST_CHECKLISTE.md).

### Flugschreiber (dev-flugschreiber, nur Dev-Build)

Für Fehler, die sich nur in Live-Sitzungen zeigen (etwa `opt-kamera-ruck`), zeichnet der Dev-Build laufend
auf, was davor geschah. `tools/Build-Mod.ps1 -Configuration Dev` baut Release mit `DDCOOP_DIAGNOSTICS` nach `bin\Dev`;
`Start-Session.ps1` und `Deploy-Mod.ps1` nehmen `-Configuration Dev`; Live-Tests laut [Checkliste](LIVETEST_CHECKLISTE.md) laufen
so, beide PCs mit demselben Stand. Wer ohne Spike über Steam spielt, installiert ihn mit `tools/Install-Dev.cmd`
(Doppelklick, wie `tools/Install-Release.cmd`, zurück mit diesem). Ohne Angabe bleibt es bei Release. Release- und Debug-Ausgaben
bleiben, wie sie sind: Release enthält nichts davon, `tools/verify_release_package.py` lehnt ein Paket mit Flugschreiber ab. Debug
übersetzt ihn mit, damit die CI den Code baut.

Jede Seite schreibt `DDCoop/logs/ddcoop-<pid>.rec.csv` (Zeilen je Typ, Zeit `ms` ab Start der Mod, Kopf mit Startzeit UTC):

- `T` je Takt: Serverzeit (`GetServerWorldTimeSeconds`, gemeinsame Achse beider PCs), Abstand zum letzten Takt, Aufrufe des
  Kamera-Hooks seit dem letzten Takt, Host ja/nein, eigene Messzeit.
- `H` je Aufruf des Kamera-Hooks (`CameraPatches.cpp`, beide Seiten): Ort der Kamera, Zahl der Figuren in der Kamera-Liste und in
  der `PlayerArray`, Ort jeder Figur. Der Hook läuft je Frame, nicht je Takt.
- `F` je Takt und Figur: Netzrolle und Geschwindigkeit. `M` F9-Marke, `P` Ping bei Änderung.
- `W` Weltwechsel mit Name der Welt. Die Serverzeit beginnt in jeder Welt neu, die Auswertung vergleicht beide Seiten nur innerhalb
  derselben Welt (Name und wievielte ihrer Art). Die Serverzeit des Clients läuft der des Hosts um etwa die halbe Ping-Zeit nach;
  für die Reihenfolge im Millisekundenbereich reicht sie nicht.
- `E` Ereignisse nach `Game/FlightRecorderPolicy.h`: `back`/`large` (Figur springt zurück oder weit), `view_back`/`view_large`
  (Kamera), `gap` (Takt über 60 ms), `missing` (Spieler in der `PlayerArray` ohne Figur), `set`, `pawn`, `base` (Wechsel der
  Kamera-Liste, der Figur, der Unterlage). Ereignisse stehen auch im Log (`Flugschreiber: Ereignis …`, höchstens 30 je Minute),
  jede Minute dazu eine Zeile mit Takten, Kamera-Aufrufen und eigener Zeit je Takt.

`Collect-Logs.ps1` packt die Aufzeichnungen mit ein und schreibt `flugschreiber.summary.txt`. Mit den ausgepackten Zips beider PCs
gleicht `py tools/live_analyze.py <Ordner Host> <Ordner Client>` beide Seiten über die Serverzeit ab: je Seite Takt und Messzeit,
alle Auffälligkeiten und zu jeder Marke die Ereignisse beider Seiten 5 s davor bis 1 s danach. Für den Abgleich drückt der Tester
**F9**, sobald er den Fehler sieht.

## Abstürze auswerten

```bash
py tools/spike/crashes.py
```

Das zeigt Fehlertext und Stack als RVAs. `--session --latest 1` zeigt nur den neuesten Bericht der laufenden Sitzung, `--role client` nur die des Clients. Manche Abstürze legen keinen Bericht an, dann steht die Adresse in der Windows-Ereignisanzeige unter
Windows-Protokolle → Anwendung, Ereignis 1000. Eine Adresse sieht man sich so an:

```bash
powershell -ExecutionPolicy Bypass -File tools/spike/Disassemble.ps1 0x59635E0 0x5963640
```

Nach dem Beenden gibt Windows `spike.dll` erst nach ein paar Sekunden frei, `Stop-Session.ps1` wartet deshalb 6 Sekunden.
Die Sperre hält es so lange selbst und gibt sie erst nach dem Entfernen der Mod frei, damit eine mit `-Wait` wartende Sitzung ihre
Mod nicht dazwischen installiert. Startet eine Sitzung trotzdem ohne Mod („Testkanal … antwortet nicht“), kann die vorige Sitzung
aus einem Worktree mit älterem Skript stammen (Vermutung); dann neu starten.

## Ergebnisse festhalten

Damit niemand dieselbe Arbeit wiederholt, gehört jedes Ergebnis ins Repo, auch ein gescheiterter Versuch.

| Was | Wohin |
|---|---|
| Wissen über das Spiel | [Themen](themen/README.md), Befunde im [Archiv](archive/GAME_ANALYSIS.md) |
| Neue Offsets und RVAs | [OFFSETS.md](OFFSETS.md) |
| Patch, Testablauf, gescheiterte Ansätze | PR-Beschreibung, Fallakte unter `docs/faelle/` |
| Erledigte oder neue Aufgaben | [ERLEDIGT.md](ERLEDIGT.md), [TODO.md](../TODO.md) |
| Rohdaten | `research/local/`, wird nicht committet |

Ein Befund ändert den Ist-Zustand in der passenden Datei unter [docs/themen/](themen/README.md): ersetzen, nicht anhängen, keine datierte Überschrift. Messungen, Logauszüge und gescheiterte Versuche stehen in der PR-Beschreibung und, solange der Fehler offen ist, in der Fallakte unter `docs/faelle/`, siehe [Regeln für Doku und Abschluss](PROZESS.md#regeln-für-doku-und-abschluss). Das Archiv unter `docs/archive/` wird nicht ergänzt.
