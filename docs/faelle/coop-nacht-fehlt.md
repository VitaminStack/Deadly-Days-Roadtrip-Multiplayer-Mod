# coop-nacht-fehlt: Im Coop wird es nie Nacht

Behoben mit Mod-Version 28. Beim Host läuft der Ladeablauf des Spiels jetzt nativ, nur sein Reiseschritt wird `servertravel`. Der Host
meldet seinen Nachtzustand (`0xF00`), der Client startet damit den nativen Übergang seiner eigenen Komponente. Die Gefahr der Nacht
bucht nur der Host. Die Widgets der Haupt-UI warten beim Client auf den GameState, damit die Stoppuhr die Nacht zeigt.
Auf einem PC mit zwei Instanzen geprüft, der Test zu zweit steht aus.

## Reproduktion

Ein PC, zwei Instanzen: `Start-Session.ps1 -Build -Mod -Tunnel Lobby -Godmode -Brief`, dann
`Run-Route.ps1 -Days 1 -StayLast -DayState -DaySeconds 175 -Godmode`. Ohne Fix steht bei Uhr 186 auf beiden Seiten
`NightmodeStartedSeconds` 0, es bleibt Tag. Allein (Lobby verlassen, Start über das Hauptmenü, `run start`, `run node`) steht dort bei
Uhr 226 der Wert 150, es ist Nacht.

## Belege

- [Gemeldet] Live-Tests 26. und 28.11.2026 (zwei PCs): Im Coop wird es nie Nacht, Zonen liefen bis 295 s ohne Pause.
- [Belegt, Spiel, 29.11.2026, `26786272`, ein PC, vor dem Fix] Tag 1 über die Route: Uhr 186, `NightmodeStartedSeconds` bei Host und
  Client 0. `day_state.py` meldete „gleich“, weil beide 0 hatten. Die Archivmessung „Nacht gleich“ vom 08.11. war sehr
  wahrscheinlich derselbe Fall (0 gegen 0).
- [Belegt, Spiel, ProcessEvent-Beobachter, nur zur Messung] Allein meldet `LoadingSubSystem` bei jeder Reise `OnLoadingStarted` und
  rund 2 s nach der Ankunft `OnLoadingFinished`. In einer Mission erreicht das 17 Empfänger: `LocalCoopSubsystem`,
  `BP_DifficultyModifierSubsystem_C`, `BP_MusicManagerSubsystem_C`, zweimal `WP_UI_C.FinishedLoading`, `StandardNightController`
  (`AutoNightController`), `BP_Airdrop_Rewarder`, `BP_EnemySpawner`, `BP_SpawnAndLeaveBus`, `ExpEmissionHandler`, `ReaperSpawner`,
  `AudioParameterComponent`, `BP_LevelMusic_C`, `GM_DDMissionMode_C`, `ManualNightController`, `PetApplier`, `BusTargetIndicatorRequestor`.
- [Belegt, Spiel, vor dem Fix] Im Coop nach `servertravel` (Tag 1 und Tag 2): weder beim Host noch beim Client `OnLoadingStarted`,
  `OnEngineFinishedLoadingLevel` oder `OnLoadingFinished`. Die Empfängerliste des Delegates (`+0xF8`) zeigte beim Host den Nacht-Controller,
  `BP_Airdrop_Rewarder`, die Levelmusik und `PetApplier` weiter gebunden und wartend.
- [Belegt, Disassembly] `SeamlessTravelToLevel` (`0x597D860`) setzt den Ladezustand (`+0x30`), ruft den Ladestart (Pause,
  `ClearAllRequests`) und dann den Reiseschritt `0x5983540`, der nur lokal reist (`UWorld::SeamlessTravel`). Die Umleitung ersetzte den
  ganzen Aufruf durch `servertravel` und rief das Original nie. Der Ladezustand entstand nie, also kam auch kein `OnLoadingFinished`.
- [Belegt, Disassembly] `OnLoadingFinished` des `AutoNightController` ruft `TriggerNightModeTransition`. Das stellt an der
  `NightModeComponent` einen Zeitgeber auf `GetNightStartAfterSeconds` (Basis 150 s, aus dem Cache `+0x168`), erst sein Ablauf beginnt
  die Nacht. Der Zeitgeber zählt ab dem Aufruf. Der Nachtzustand (`+0x160`, `+0x161`) hat kein Reflexionsfeld und repliziert nicht.
- [Belegt, Disassembly] Der Beginn der Nacht stellt bei gesetztem `+0x162` (ab Werk 1, auch beim Client) einen Gefahr-Takt
  (`0x5932890`, alle `NightThreatIncreaseInterval` s), der die Gefahr an `ThreatLevel` erhöht und in der Kickout-Phase schneller wird.
- [Belegt, Spiel] Am Delegate `OnNightModeActiveChangedDelegate` hängen beim Host die Stoppuhr (`WBP_Stopwatch_C.OnNightActivated`),
  zwei Komponenten des Gegner-Spawners und `RedEyeModifierRule`, beim Client nur die zwei Spawner-Komponenten.
- [Belegt, Kismet-Leser und Spiel] Die Stoppuhr bindet sich in ihrem `Construct` an `GetGameState().GetNightMode()`. Beim Client entsteht
  die HUD nach einer Reise oft vor dem GameState; die Mod hielt nur `Construct` von `WP_UI_C` selbst zurück („HUD: zurückgehalten“),
  das der Kind-Widgets lief ohne GameState durch. Ohne Spike zeigte die Stoppuhr des Clients darum nachts Tag, obwohl seine
  Komponente schon Nacht hatte; mit Spike hing es vom Zeitpunkt ab.

## Ursache

`SeamlessTravelHook` (`src/Game/TravelPatches.cpp`) leitete beim Host die ganze Reise auf `servertravel` um, ohne das Original zu rufen.
Damit fehlte der Ladeablauf des Spiels und mit ihm `OnLoadingFinished`, das unter anderem den Übergang zur Nacht startet. Der Client
reist dem Host nur nach und durchläuft den Ablauf nie, auch nicht allein mit dem Fix des Hosts.

## Prüfliste ([ARCHITECTURE.md](../ARCHITECTURE.md#verbindliches-architekturprinzip-lokal-zuerst-minimal-synchronisieren))

- **Was bleibt lokal?** Beim Host der ganze native Ladeablauf: Nur der innere Reiseschritt `0x5983540` wird `servertravel`, sonst
  läuft `SeamlessTravelToLevel` wie allein. Das eigene Abräumen der Zeitanfragen entfällt, das macht wieder der Ladestart. Beim Client
  Übergang, Beginn der Nacht, Darstellung und Ereignisse der eigenen `NightModeComponent`; `Construct` aller Widgets der Haupt-UI
  läuft erst mit GameState (`WidgetPatches.cpp`), damit die Stoppuhr sich nativ an die Nacht bindet.
- **Was wird geteilt und warum?** Nur der Nachtzustand des Hosts: Tag, Phase, Restzeit, Startzeit (`0xF00`, `ModVersion` 28,
  [Kontrollkanal](../CONTROL_PROTOCOL.md#nacht-mod-kompatibilität-28)). Er repliziert nicht, und der Client kann ihn nicht ableiten:
  Der Zeitgeber zählt ab dem Ladeende des Hosts, ein Wiederbeitritt kennt es nicht, und die Startzeit hängt an `TimeModifiers` des Hosts.
- **Wer entscheidet?** Der Host über Zeitpunkt und Gefahr. Der Client stellt seinen Zeitgeber auf die Restzeit des Hosts (Cache `+0x168`
  für den Aufruf, danach die Startzeit des Hosts) und startet nie selbst. Sein Nacht-Takt ist gesperrt (`NightThreatMayTick`), die Stufe
  kommt weiter über `0xC00`.
- **Welcher Weg wird wiederverwendet?** Das Muster der Bedrohungsstufe (`0xC00`): Stand statt Ereignis, bei Änderung und alle 2 s.
  Die Sperre wie beim Sensenmann (`ReaperMaySpawn`).
- **Ablehnung, Wiederholung, Neuaufbau:** Ungültige Pakete und Stände eines anderen Tags verwirft der Client. Verlust und später Beitritt
  holt die Wiederholung nach; eine neue Welt hat eine neue Komponente im Tag. Getestet in `NightTests.cpp` und `PatchTests.cpp`.

## Übrige Empfänger von `OnLoadingFinished` im Coop

Beim Host bekommen jetzt alle Empfänger `OnLoadingFinished` wie allein (Logs Tag 1 und Tag 2, Reihenfolge wie allein). Darunter fehlten
vorher auch `BP_Airdrop_Rewarder`, `GM_DDMissionMode_C`, `BP_LevelMusic_C`, `PetApplier`, `DayModifierRule` und `WP_UI_C`; was jeder
davon im Coop ausgelassen hat, ist nicht einzeln gemessen. Beim Client:

| Empfänger | Beim Client | Grund |
|---|---|---|
| `AutoNightController`, `ManualNightController` | Übergang nach dem Stand des Hosts (`0xF00`) | Zeitpunkt bucht der Host |
| `WP_UI_C.FinishedLoading` | bleibt aus | Probeweise beim Client gerufen: keine messbare Wirkung (Stoppuhr und Währungsanzeigen unverändert), darum entfernt. Aufgabe `client-ladeende` |
| `BP_EnemySpawner`, `ReaperSpawner`, `BP_Airdrop_Rewarder`, `GM_DDMissionMode_C`, `BP_SpawnAndLeaveBus`, Blockaden | bleibt aus | Abläufe des Hosts; Blockade und Sensenmann sind ohnehin gesperrt |
| `BusTargetIndicatorRequestor` | bleibt aus, nicht nötig | Beim Client trotzdem an den Bus gebunden; der Pfeil fehlte aus anderem Grund ([client-buspfeil](client-buspfeil.md)) |
| `BP_MusicManagerSubsystem_C`, `BP_LevelMusic_C`, `AudioParameterComponent`, `PetApplier`, `ExpEmissionHandler`, `BP_DifficultyModifierSubsystem_C`, `DayModifierRule`, `LocalCoopSubsystem`, Einstellungen (Vegetation, Effektdichte) | bleibt aus, nicht geprüft | [Vermutung] Teils lokale Darstellung (Musik, Haustier). Aufgabe `client-ladeende` |

[Belegt] `AbstractCurrency.InRunDisplayWidget` der drei Währungen ist seit dem Fix beim Host gesetzt, beim Client leer, auch mit
probeweisem `FinishedLoading` beim Client; vorher war es auf beiden Seiten leer. Im Bild kein Unterschied. `day_state.py` führt es als bekannte Abweichung, Aufgabe `client-ladeende`.

## Ergebnis im Spiel (29.11.2026, `26786272`, ein PC, zwei Instanzen, `-Mod -Tunnel Lobby -Godmode`)

- Tag 1 über die Route: Host meldet Übergang 18:11:20,9 (Rest 149,9 s), der Client startet seinen 0,1 s später. Nacht beim Client
  18:13:50,86, beim Host im nächsten Lesetakt 18:13:50,95. `day_state.py`: `NightmodeStartedSeconds` 150 auf beiden Seiten bei Uhr 188.
- Bilder beider Fenster in der Nacht: beide dunkel mit leuchtenden Augen. Die Stoppuhr des Clients zeigte noch Tag (vor der
  erweiterten HUD-Zurückhaltung).
- Gefahr: Host Stufe 2 bis 9 im 10-s-Takt der Nacht, der Client zeigt sie über `0xC00`. Beim Client dreimal „Gefahr-Takt beim Client
  unterdrückt“, keine eigene Stufe.
- Ladeablauf beim Host: `OnLoadingStarted`, Ladepause, `servertravel`, nach rund 2,3 s `OnLoadingFinished` an alle Empfänger, Pause
  wieder aus. `Zeitanfragen abgeräumt` übernimmt der native Ladestart.
- Zweiter Lauf (Zwischenstand mit probeweisem `FinishedLoading` beim Client): Tag 1 bei Uhr 152 auf beiden Seiten Nacht 150. Hier
  stimmten Stoppuhr und Währungsanzeigen zufällig; ohne Spike nicht, siehe unten.
- Wiederbeitritt in der Nacht (`Test-Rejoin.ps1`): Der Client übernimmt die Karte und startet den Übergang mit 0,1 s; danach Nacht 150
  auf beiden Seiten, Stoppuhr des Clients zeigt Nacht.
- Zonenwechsel zu Tag 2 (Rundenende, Lager, Knoten): Übergang Host 18:24:43,50, Client 18:24:43,54. Bei Uhr 155 auf beiden Seiten Nacht 150.
  Im Speicher zählt der Gefahr-Takt nur beim Host (`+0x164` 1), beim Client bleibt er 0.
- Niederlage (`DD_DamagePlayerAtIndex`) und „Zurück zur Basis“: Reise in die MetaBase über den nativen Ladeablauf, beide kommen an,
  kein Absturz; in der MetaBase gibt es nur den `ManualNightController`, keine Nacht.

- Ohne Spike (`-NoSpike`, Tag 1): Übergang beim Client 2 s nach dem Host, mit der Restzeit des Hosts (148,2 s); Nacht Host
  18:46:18,82, Client 18:46:18,9. Die Stoppuhr des Clients zeigte trotz `FinishedLoading` (vor oder nach dem Ladeende des Hosts) Tag.
  Mit erweiterter HUD-Zurückhaltung („34 Ereignisse nachgeholt“) zeigt sie Nacht; `FinishedLoading` beim Client ist danach entfernt.
- Allein (Lobby verlassen, eigener Run) mit dem fertigen Build: dieselben 17 Empfänger in derselben Reihenfolge wie vor dem Fix, Nacht 150
  bei Uhr 154, der Gefahr-Takt zählt (`+0x164` 1). Unverändert.

- Regressionslauf mit dem fertigen Build (mit Spike): `Run-Route.ps1 -Days 2 -StayLast -DayState -DaySeconds 165 -Godmode` sauber,
  Tag 1 und Tag 2 je Nacht 150 auf beiden Seiten („gleich“). Danach `Test-Rejoin.ps1` in der Nacht von Tag 2: Nacht 150 beidseitig,
  beide Stoppuhren rot, Gefahr 13 gleich, kein Absturz.
- Endstand ohne Spike (ohne `FinishedLoading` beim Client): Übergang Host 19:11:58,62, Client 19:11:58,64; Nachtbeginn Client
  19:14:28,46, Host im Lesetakt 19:14:28,57; beide Stoppuhren rot, `day_state.py` „gleich“. Wiederbeitritt in der Nacht: Nacht beim
  Client 0,1 s nach dem Stand des Hosts, Stoppuhr rot, kein Absturz.
- Nachgleichen: Übergang beim Client absichtlich auf 30 s gestellt (Cache geschrieben, Übergang neu gestartet). Mit dem nächsten Stand
  des Hosts: „wich ab (Rest 29,0 s, Host Rest 98,3 s), neu gestellt“, danach Übergang mit 98,3 s.
- `StopNightMode`: Host per Spike zurück auf Tag (19:36:51,67), Client beendet seinen Übergang 19:36:51,70; neuer Übergang beim Host
  19:36:56,74, beim Client 19:36:56,76.
- Testkanal `travel` und `Start-Session.ps1 -Map` reisen jetzt über `SeamlessTravelToLevel` mit denselben Einstellungen wie die
  Routenkarte (gemessen: Ladebild, Eingabe gesperrt, Leistung, PCG in der Pause, 0,5 s Verzögerung). Mit Stadtprofil
  (`DDCOOP_TEST_MAP_PROFILE`) Übergang beim Host nach 2,6 s, beim Client 2 s später mit 148,1 s Rest, Nacht 150 auf beiden Seiten. Ohne Profil landete `-Map` auf einer
  Boss-Karte: Dort ist der `ManualNightController` aktiv, die Nacht startet nur der Bossablauf, nativ wie allein.

## Wieder offen: Übergang beim Client schlagartig

- [Belegt, Meldung des Menschen beim Zusehen, 30.11.2026, ein PC, zwei Instanzen] Beim Client ist der Tag/Nacht-Wechsel nicht
  fließend: Es ist entweder Tag oder Nacht, beim Wechsel wird es schlagartig Nacht. Beim Host ist der Übergang fließend wie
  vorgesehen.
- [Vermutung] Der Client startet den nativen Übergang zwar mit der Restzeit des Hosts, die Darstellung des Übergangs (Licht oder
  Nachtanteil, den die `NightModeComponent` über die Übergangszeit hochzieht) läuft beim Client aber nicht mit, etwa weil ein Wert
  nur beim Host fortgeschrieben oder beim Client von der Replikation überschrieben wird. Prüfidee: Übergangswerte der Komponente
  auf beiden Seiten während des Wechsels mitschreiben und vergleichen.

## Nächster Schritt

Übergangswerte der `NightModeComponent` (und des Lichts) bei Host und Client während des Wechsels zur Nacht messen, Ursache des
Sprungs beim Client belegen.

## Abnahme

Nacht kommt bei beiden (auf einem PC mit zwei Instanzen erfüllt), und der Übergang zur Nacht verläuft beim Client so fließend wie
beim Host, belegt durch Bildvergleich beider Fenster während des Wechsels. Danach zu zweit live: Nacht und Stoppuhr gleichzeitig bei
beiden, nach Zonenwechsel und Wiederbeitritt, Gefahr steigt nachts nur über den Host.

## Grenzen und offene Punkte

- Nur ein Konsolenbefehl `servertravel` läuft noch am Ladeablauf vorbei; der Testkanal nimmt ihn nur, wenn `SeamlessTravelToLevel` fehlt.
- [Vermutung, nicht gemessen] Scheitert die umgeleitete Reise, nachdem das Original den Ladezustand gesetzt hat, bliebe der Host im
  Laden und pausiert. Der Konsolenbefehl scheitert nur ohne Welt oder ohne `KismetSystemLibrary`; im Test nie gesehen.
- Der Absturz beim Beitritt in der MetaBase hatte eine andere Ursache, siehe unten.
- Der Client gleicht nur Abweichungen über 1 s nach. Gemessen in ungestörten Läufen unter 0,2 s Versatz; „Nacht Client: Nacht
  begonnen“ markiert den Nachtbeginn beim Client je Welt.

## Absturz beim Beitritt in der MetaBase (`metabase-beitritt-absturz`)

- [Belegt, Log und Disassembly] Der abgestürzte Host schrieb beim Start „Patches: kein Speicher für Code-Höhlen in Sprungweite der Exe“
  und setzte darum keinen Patch. `0x5906F08` liest `GetLocalPlayer()` des neuen Controllers ohne Nullprüfung; für den Controller des
  Netz-Clients ist das null. Den Schutz dafür setzt sonst der Patch „Spawn des Remote-Spielers“. Mit der Nacht hat es nichts zu tun.
- [Belegt] Häufigkeit auf diesem PC: einmal in 494 Mod-Logs. Die Exe lag normal (`0x7FF6036E0000`). Die Suche nach Speicher für die
  Höhlen probierte nur 0,25 bis 1,75 GB unter der Exe, Seite für Seite. [Vermutung] Ein großer fremder Bereich (etwa die
  Control-Flow-Guard-Tabelle von Windows) lag zufällig genau dort; der Minidump enthält die Speicherbelegung nicht.
- [Belegt] `CoopBlocked` sperrte die Lobby ohne Patches nur auf fremden Builds. Auf dem unterstützten Build durfte ein Host ohne
  Patches eine Lobby eröffnen, der Beitritt endete im Absturz.
- Behebung: `AllocateNear` sucht über `VirtualQuery` freie Bereiche im ganzen Fenster unter der Exe und, falls dort nichts frei ist,
  über ihr (`CaveWindowBelow`, `CaveWindowAbove`, jede Stelle bleibt in rel32-Weite). Ohne Patches sperrt `CoopBlocked` Erstellen und
  Beitreten auch auf dem unterstützten Build, mit der Meldung „Die Mod konnte ihre Patches nicht setzen“. Das Log nennt die Lage der Höhlen.
- Prüfung: Ein Test belegt im Testprozess das ganze untere Fenster, die Höhle landet dann über der Exe in rel32-Weite. Im Spiel drei
  Sitzungsstarts (Höhlen unter der Exe, 67 Patches bei beiden) und ein Lauf über zwei Tage ohne Absturz.
