# trennen-weltleck: Client-Absturz beim Verlassen einer Mission

## Reproduktion

- [Belegt, historisch] Im Ein-PC-Test auf Build `26187885` führte „Verlassen“ im Overlay des Clients in `DDDynamic_Map` einmal zum Absturz.
  Der zweite Versuch aus derselben Karte stürzte nicht ab ([Testprotokoll](../../src/Net/README.md#im-spiel-05112026)).
- [Vermutung] Auf Build `26786272` kann ein vorheriger Client-Absturz mit anschließendem Wiederbeitritt den Fehler begünstigen (Nutzerhinweis).
  Hartes Prozessende bildet den Wegfall des Clients nach; der konkrete Spielzustand und die Ursache des vorausgehenden Absturzes sind unbekannt.

## Belege

- [Belegt] In der verifizierten Spiel-Exe für Build `26786272` verweist RVA `0x15E8B49` auf `Crashing due to uobject leaks (world leaks). See log above for details.` und meldet Zeile 2061 in `ReferenceChainSearch.cpp`.
  Die Stelle belegt den Fehlerpfad im aktuellen Build; sie zeigt nicht, welches Objekt eine Welt festhält.
- [Belegt] Dieselbe Funktion übergibt vorher bei RVA `0x15E8AC6` die Diagnose `Old %s not cleaned up by GC! %s:` an `LogLoad`.
  Direkt vor dem Aufruf stehen Weltname, Kurzdiagnose und formatierte Referenzkette als UTF-16-Zeiger auf dem Stack (`RSP+0x20`, `RSP+0x28`, `RSP+0x30`).
  Die Funktion gibt die temporären Zeichenketten vor dem Assert wieder frei.
- [Belegt, statisch] Der Bericht beginnt bei `0x15E85B0` und hat zwei Aufrufer (`0x324C84A`, `0x14E6382`).
  Er schreibt je festgehaltenem Objekt eine Zeile mit `Old %s not cleaned up by GC! %s:` und der Referenzkette über den Engine-Logger `0x13FA5E0`, Aufruf bei `0x15E8AC6`; die drei Texte sind dessen Argumente 5 bis 7.
  Abgestürzt wird erst nach der Schleife (`0x15E8B5C`, Zeile `0x80D` = 2061), und nur wenn die Optionen des Aufrufers die Bits 1 und 4 tragen.
  Ein Absturzbericht auf `26786272` beginnt deshalb mit `0x15E8B61` und `0x324C84F` oder `0x14E6387`, nicht mit dem alten `15e8981 324c67f`.
- [Belegt] `Saved/Logs` des Spiels ist leer: Das Shipping-Spiel schreibt kein Log, die Referenzkette ging bei jedem Absturz verloren.
- [Belegt, statisch] Die Mod wurzelt keine Objekte und meldet keine Referenzen an den GC (kein `AddToRoot`, `FGCObject`, `AddReferencedObjects`).
  Der einzige geschriebene Zeiger ist das Kartenprofil im Kartengenerator (`MapPatches.cpp`), ein Asset, kein Objekt der Welt.
  Nicht geprüft: Hooks, die beim Abbau einen Originalaufruf auslassen, und native Aufrufe mit einem zwischengespeicherten Welt- oder Generatorzeiger nach Reisebeginn.
- [Belegt] Lokaler Release-Test am 03.12.2026 auf Build `26786272`: `Start-Session.ps1 -Brief -Mod -Tunnel Lobby -NoSpike`, dann `Run-Route.ps1 -Days 1 -StayLast`.
  `Test-Rejoin.ps1 -Rounds 3 -SettleSeconds 15` wechselte den Client dreimal von `DDDynamic_Map` ins `MainMenu` und zurück in dieselbe Host-Mission.
  Nach `Restart-Instance.ps1 -Brief` gelangen mit dem neuen Client-Prozess drei weitere Zyklen in derselben Mission.
  Der Host blieb derselbe Prozess, der Client übernahm in allen sechs Zyklen denselben Kartenseed, und beide Inventare stimmten nach jedem Zyklus überein.
  `Collect-Logs.ps1` erfasste drei Mod-Logs, keinen Absturzbericht und kein Absturzereignis.
- [Belegt] Steam löste beim Verlassen die mit einem Konto geteilte Lobby auf (`The lobby no longer exists, the host closed it`).
  Die jeweils neu erstellte Lobby ließ den Client in die weiterlaufende Host-Mission zurück.
  Der lokale Test deckt damit den Client-Weltwechsel ab; der Wiederbeitritt in eine unveränderte Steam-Lobby wurde nicht geprüft.
- [Belegt] Die Logkorrelation zeigt, dass `Restart-Instance.ps1` den alten Client ohne Abmeldung hart beendete.
  Der Host nahm den neuen Tunnel um 11:48:29.941 an und meldete erst um 11:48:31.512 für den alten Tunnel `5003 Connection dropped`.
  Das erste `disconnect` des neu gestarteten Clients folgte um 11:48:35.982; der Host meldete dafür `1002`.
  Die drei Weltwechsel danach blieben stabil.
- [Belegt] Die Nachsuche in `research/local`, den lokalen Sitzungsordnern der Worktrees, den Collect-Logs-ZIPs, den Spiel-Crashordnern, lokalen Minidumps und Mod-Logs fand als einzigen Weltleck-Beleg den historischen Host-Fall unten.
  Die sieben Windows-Ereignisse 1000 seit dem 27.11.2026 betrafen alle `crashhandler64.dll_unloaded` (`0xC0000005`, Offset `0x47AD`) und enthielten weder Assert noch Referenzkette.
- [Belegt] Beim ersten Anlauf der Folgeprüfung waren beide Instanzen in der `MetaBase`, aber `Run-Route.ps1` brach mit `Routenkarte nicht offen` ab.
  Es gab keinen Absturz und noch keine Missionstrennung; dieser Anlauf zählt nicht als Weltwechseltest.
- [Belegt] Der dokumentierte Direkteinstieg mit `Start-Session.ps1 -Brief -Mod -Tunnel Lobby -Map /Game/Maps/DDDynamic_Map -Godmode` erreichte die Mission mit zwei Spielern.
  Nach `Test-ClientKill.ps1 -HoldSeconds 15` meldete der Host `5003 Connection dropped` nach 10,5 s, entfernte den Spieler nach 10,8 s und blieb anschließend 15 s mit einem Spieler in der Mission.
  Der aufrufende PowerShell-Prozess wertete danach einen verbliebenen `$LASTEXITCODE` von `-1` als Fehler und beendete die Sitzung vor dem Wiederbeitritt; der nächste Lauf startete das Prüfskript in einem eigenen PowerShell-Prozess.
- [Belegt] Im ersten Lauf mit `-NetProfile Internet` meldeten beide Instanzen 120 ms Ping, ±30 ms Schwankung und 2 % Verlust je Richtung.
  Der Host blieb in `DDDynamic_Map`. Das Host-Log zeigt `Protokoll: Control message could not be sent`, 0,083 s später `P2-Bindung entfernt` und keine `5003`-Meldung.
  Bei aktivem Profil markiert `Transport::FlushSim` den Link nach einem fehlgeschlagenen Kontrollversand als abgelehnt; der Transport schließt abgelehnte Links im selben Durchlauf. Das Prüfskript wartet auf die andere Endmeldung und meldete deshalb den Ablauf als unklar.
  Der Lauf endete ohne Wiederbeitritt und ohne neuen Absturzbericht.
- [Belegt] Die Gegenprobe mit demselben Internet-Profil prüfte den Transport getrennt vom Spielstatus. Diesmal meldete der Host `5003 Connection dropped` nach 10,6 s und entfernte den Spieler nach 10,8 s.
  Vor dem Neustart bestätigten die Transport-Zustandszeile `Verbindungen=0` und der Testkanal denselben Host-Prozess im selben Missionspaket mit einem Spieler und null Clients.
  Der neu gestartete Client meldete ebenfalls das aktive Internet-Profil. Beide Instanzen standen nach dem Beitritt in `DDDynamic_Map` mit zwei Spielern; der Host meldete einen Client.
  Runde 1: regulärer Ausstieg mit `1002` und `MainMenu`; nach neuem Tunnel, Kartenübernahme und 15 s Wartezeit bestätigte der Testkanal dieselbe Host-Mission mit zwei Spielern und einem Client. Die Inventare stimmten überein.
  Runde 2: erneut `1002` und `MainMenu`. Beim Wiederbeitritt stand der neue Tunnel; der Client meldete `DDDynamic_Map` mit null Spielern und endete vor der Kartenübernahme. Der Host blieb in der Mission und meldete während des Beitritts wieder zwei Spieler.
  Der gesicherte Client-Bericht nennt `EXCEPTION_ACCESS_VIOLATION` beim Lesen von `0x150`, Stackbeginn `0x584539F`, `0x5836C52`, `0x58589B6`, `0x5776944`. Prozesslogs und Dump enthalten weder den Weltleck-Assert noch eine `Old World`-Diagnose. Dieser Absturz beim Beitritt belegt den gemeldeten Absturz beim Verlassen nicht.
  Der Ablauf brach in Runde 2 ab; Runde 3 entfiel. Bericht, Dump und Logs liegen lokal gesichert. `Stop-Session.ps1` gab die Sperre frei.
- [Belegt] Beim vollständigen Abbau ohne Netzprofil meldete `Test-ClientKill.ps1` `5003 Connection dropped` nach 10,6 s und die Entfernung des Spielers nach 10,8 s.
  Nach weiteren 15 s war derselbe Host in `DDDynamic_Map` mit einem Spieler und **null Clients**. Erst danach startete `Restart-Instance.ps1 -Brief` einen neuen Client.
  Der neue Client trat derselben Host-Mission bei; der Host meldete wieder zwei Spieler und einen Client.
  `Test-Rejoin.ps1 -Rounds 3 -SettleSeconds 15` prüfte danach drei reguläre Lobby-Ausstiege und Wiederbeitritte im selben neuen Client-Prozess.
  Der Host meldete dreimal `1002` (`ClientLeft`), der Client jeweils `Sitzung: verlassen`, nach rund 0,3 s `MainMenu` und beim Wiederbeitritt denselben Kartenseed.
  Nach jeder Runde standen beide wieder in derselben Mission mit zwei Spielern und übereinstimmenden Inventaren.
  Kein `world leaks` in den drei Prozesslogs, kein neuer Absturzbericht oder Windows-Absturzereignis. `Stop-Session.ps1` gab die Sitzungssperre frei.

## Codepfade nach abruptem Wegfall

- [Belegt: Quellcode, Logs und vorhandene Tests] Beim regulären Client-Verlassen ruft `Session::Leave` erst `Transport::Stop` mit `ClientLeft` auf und dann über den Lobby-Hook den Spielbefehl `disconnect`.
  Beim harten Prozessende entfallen diese Schritte im alten Client; der weiterlaufende Host verarbeitet den Transportabbruch und bleibt in der Mission.
  Der neu gestartete Client hat eine neue Sitzung; sein späteres reguläres Verlassen nimmt wieder denselben `disconnect`-Pfad.
- [Belegt] Der in PR #426 beobachtete 0-Spieler-Zustand entstand bei manuellen `disconnect`- und `open`-Befehlen im selben Client-Prozess mit `-Tunnel Mod`.
  `-Tunnel Mod` öffnet das Spiel direkt zum lokalen Tunnel. Dieser Ablauf umgeht `Session::Leave` und den Steam-Lobby-Wiederbeitritt, die für #424 geprüft werden.
- [Belegt: Quellcode und vorhandene Tests] `RewardSync` verwirft den Zustand verschwundener Transport-Peers; `Rejoin::Ledger` verwaltet Inventar-Snapshots beim Host anhand der Konto- und Inventarkennung.
  Der Ledger unterscheidet den Verbindungsgrund nicht und speichert Werte statt Unreal-Referenzen.
  Die vorhandenen Session- und Inventar-Policy-Tests prüfen Abbruch, Neubeitritt und Snapshot-Rückgabe.
  Diese Tests führen weder den Spielbefehl `disconnect` noch Unreals Weltabbau aus und können deshalb die fehlende Client-Referenzkette nicht belegen.

## Historische Vergleichsquellen

Diese Berichte sind kein Nachweis für eine Reproduktion auf Build `26786272`.

- [Belegt, historisch] Der Client-Stack auf Build `26187885` beginnt mit `15e8981 324c67f 325c726 324b595 32654ce` (Testprotokoll oben).
  Das Testprotokoll enthält keine Referenzkette.
- [Belegt, historisch] Ein separater lokaler Host-Bericht vom 06.11.2026 enthält denselben Assert und beginnt mit `15e8981 324c67f 325c726 324b1d0 326538c`.
  Der XML-Bericht nennt `DD_LevelName=MainMenu` und 17 Sekunden Laufzeit.
  PE-Zeitstempel, Abbildgröße und Prüfsumme seines Spielmoduls stimmen mit Build `26187885` überein.
- [Belegt, historisch] UTF-16LE-Fragmente im Host-Minidump: Bei Datei-Offset `0xEF494` steht `Old World /Temp/Untitled_1.Untitled not cleaned up by GC!`; als direkter Referent folgt `MassEntitySubsystem`.
  Bei `0xBB0BB` folgt auf den Root `GCObjectReferencer` die Kante `FSignificanceManagerModule::AddReferencedObjects` zu einem `SignificanceManager` derselben temporären Welt.
  Die Verbindung zwischen `SignificanceManager` und `MassEntitySubsystem` ist in den erfassten Fragmenten nicht enthalten.

## Hypothesen

- [Widerlegt] Ein abrupter Prozessverlust mit anschließendem Wiederbeitritt reicht in den lokal getesteten Missionen allein aus, um den nächsten Weltwechsel abstürzen zu lassen.
  Sowohl bei überlappenden Verbindungen als auch nach bestätigtem Abbau der alten Verbindung gelangen je drei reguläre Ausstiege nach dem Neustart.
- [Vermutung] Der historische Host-Fall und der Client-Absturz beim Verlassen können dieselbe Art von Referenzkette haben.
  Beim Client die Referenzkette zum alten `UWorld` sichern und Wurzel sowie direkten Referenten mit dem Host-Befund vergleichen.
- [Vermutung] Die Mod kann diese Kante über einen nativen Spielaufruf oder einen Schreibzugriff auf ein Unreal-Objekt erzeugen.
  Erst nach Identifikation der Kante den zugehörigen Mod-Pfad mit einem Kontrolllauf vergleichen.

## Umsetzung

- `TravelPatches.cpp`, Patch „Weltleck-Bericht ins Mod-Log“: Der Logger-Aufruf bei `0x15E8AC6` führt über eine Code-Höhle (`Code::EmitStackArgsObserver`).
  Sie schreibt Objekt, Kurzdiagnose und jede Zeile der Referenzkette als `Weltleck:` ins Mod-Log und ruft dann den Logger unverändert.
  Das Log schreibt jede Zeile sofort, sie steht also vor dem Absturz in der Datei. Der Absturz selbst bleibt; er ist das Signal für den Leck-Besitzer.
- Test: `PatchTests.cpp`, „EmitStackArgsObserver meldet Argumente 5 bis 7 und reicht alle sieben unverändert weiter“, im ausführbaren Puffer.
  Im Spiel lief der Hook noch nicht, ein Weltleck ließ sich lokal nicht auslösen.

## Nächster Schritt

- Beim nächsten Absturz `world leaks` (Host oder Client) mit `Collect-Logs.ps1` das Mod-Log sichern und die Zeilen `Weltleck:` auswerten: Wurzel, Kette, direkter Referent.
  Gehört eine Kante zu einem Mod-Pfad, dort den Lebenszyklus korrigieren; ist die Kette reine Engine, Abbau-Reihenfolge der Mod beim Verlassen prüfen.

## Abnahme

- Besitzer der Referenz auf die alte Welt identifizieren und den Lebenszyklus korrigieren.
  Auf einem PC mit zwei Instanzen mehrfach aus einer laufenden Mission verlassen und ihr wieder beitreten.
  Nach einem Neustart des Clients müssen beide Instanzen während weiterer Zyklen stabil bleiben.
