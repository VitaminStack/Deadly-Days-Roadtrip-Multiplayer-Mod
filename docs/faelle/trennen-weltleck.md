# trennen-weltleck: Client-Absturz beim Verlassen einer Mission

## Reproduktion

- [Belegt, historisch] Im Ein-PC-Test auf Build `26187885` führte „Verlassen“ im Overlay des Clients in `DDDynamic_Map` einmal zum Absturz.
  Der zweite Versuch aus derselben Karte stürzte nicht ab ([Testprotokoll](../../src/Net/README.md#im-spiel-05112026)).
- [Vermutung] Auf Build `26786272` kann ein vorheriger Client-Absturz mit anschließendem Wiederbeitritt den Fehler begünstigen (Nutzerhinweis).
  Der lokale Test deckt hartes Prozessende und schnellen Wiederbeitritt ab; der konkrete Zustand beim ursprünglich gemeldeten Absturz ist unbekannt.

## Belege

- [Belegt] In der verifizierten Spiel-Exe für Build `26786272` verweist RVA `0x15E8B49` auf `Crashing due to uobject leaks (world leaks). See log above for details.` und meldet Zeile 2061 in `ReferenceChainSearch.cpp`.
  Die Stelle belegt den Fehlerpfad im aktuellen Build; sie zeigt nicht, welches Objekt eine Welt festhält.
- [Belegt] Dieselbe Funktion übergibt vorher bei RVA `0x15E8AC6` die Diagnose `Old %s not cleaned up by GC! %s:` an `LogLoad`.
  Direkt vor dem Aufruf stehen Weltname, Kurzdiagnose und formatierte Referenzkette als UTF-16-Zeiger auf dem Stack (`RSP+0x20`, `RSP+0x28`, `RSP+0x30`).
  Die Funktion gibt die temporären Zeichenketten vor dem Assert wieder frei.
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

## Codepfade nach abruptem Wegfall

- [Belegt: Quellcode, Logs und vorhandene Tests] Beim regulären Client-Verlassen ruft `Session::Leave` erst `Transport::Stop` mit `ClientLeft` auf und dann über den Lobby-Hook den Spielbefehl `disconnect`.
  Beim harten Prozessende entfallen diese Schritte im alten Client; der weiterlaufende Host verarbeitet den Transportabbruch und bleibt in der Mission.
  Der neu gestartete Client hat eine neue Sitzung; sein späteres reguläres Verlassen nimmt wieder denselben `disconnect`-Pfad.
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

- [Widerlegt] Ein abrupter Prozessverlust mit schnellem Wiederbeitritt reiche in der getesteten Tag-1-Mission allein aus, um den nächsten Weltwechsel abstürzen zu lassen.
  Die neue Verbindung war vor Ablauf der alten aktiv; alle drei anschließenden Ausstiege klappten.
- [Vermutung] Der historische Host-Fall und der Client-Absturz beim Verlassen können dieselbe Art von Referenzkette haben.
  Beim Client die Referenzkette zum alten `UWorld` sichern und Wurzel sowie direkten Referenten mit dem Host-Befund vergleichen.
- [Vermutung] Die Mod kann diese Kante über einen nativen Spielaufruf oder einen Schreibzugriff auf ein Unreal-Objekt erzeugen.
  Erst nach Identifikation der Kante den zugehörigen Mod-Pfad mit einem Kontrolllauf vergleichen.

## Nächster Schritt

- [Vermutung] Die Client-Reproduktion auf `26786272` liefert vor dem Assert die gesuchte Objektkette.
  Beim nächsten tatsächlichen Client-Absturz beim Verlassen Build, Mod-Stand, vorausgehenden Absturz, Karte und Beitrittsweg erfassen.
  Die `Old World`-Diagnose und die Referenzkette im Client-Minidump suchen oder bei Wiederholung vor der Diagnoseausgabe erfassen.
- [Vermutung] Die noch ungeprüfte Variante wartet zwischen Prozessverlust und Neubeitritt, bis der Host den alten Spieler entfernt hat.
  Nach exklusiver Freigabe mit `Test-ClientKill.ps1`, anschließendem `Restart-Instance.ps1 -Brief` und `Test-Rejoin.ps1 -Rounds 3 -SettleSeconds 15` prüfen.
  Dabei `5003`, einen Spieler beim Host vor dem Neustart und denselben Host-Prozess in derselben Mission messen.
  Für den getrennten Versuch mit unveränderter Steam-Lobby braucht es zwei Konten.

## Abnahme

- Besitzer der Referenz auf die alte Welt identifizieren und den Lebenszyklus korrigieren.
  Auf einem PC mit zwei Instanzen mehrfach aus einer laufenden Mission verlassen und ihr wieder beitreten.
  Nach einem Neustart des Clients müssen beide Instanzen während weiterer Zyklen stabil bleiben.
