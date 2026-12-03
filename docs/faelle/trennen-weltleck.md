# trennen-weltleck: Client-Absturz beim Verlassen einer Mission

## Reproduktion

- [Belegt, historisch] Im Ein-PC-Test auf Build `26187885` führte „Verlassen“ im Overlay des Clients in `DDDynamic_Map` einmal zum Absturz.
  Der zweite Versuch aus derselben Karte stürzte nicht ab ([Testprotokoll](../../src/Net/README.md#im-spiel-05112026)).
- [Vermutung] Auf Build `26786272` kann ein vorheriger Client-Absturz mit anschließendem Wiederbeitritt den Fehler begünstigen (Nutzerhinweis).
  Dieselbe laufende Mission vor und nach einem Client-Neustart mit `Test-Rejoin.ps1 -Rounds 3 -SettleSeconds 15` prüfen.

## Belege

- [Belegt] In der verifizierten Spiel-Exe für Build `26786272` verweist RVA `0x15E8B49` auf `Crashing due to uobject leaks (world leaks). See log above for details.` und meldet Zeile 2061 in `ReferenceChainSearch.cpp`.
  Die Stelle belegt den Fehlerpfad im aktuellen Build; sie zeigt nicht, welches Objekt eine Welt festhält.
- [Belegt] Dieselbe Funktion übergibt vorher bei RVA `0x15E8AC6` die Diagnose `Old %s not cleaned up by GC! %s:` an `LogLoad`.
  Direkt vor dem Aufruf stehen Weltname, Kurzdiagnose und formatierte Referenzkette als UTF-16-Zeiger auf dem Stack (`RSP+0x20`, `RSP+0x28`, `RSP+0x30`).
  Die Funktion gibt die temporären Zeichenketten vor dem Assert wieder frei.

Historische Vergleichsquellen (kein Nachweis für eine Reproduktion auf Build `26786272`):

- [Belegt, historisch] Der Client-Stack auf Build `26187885` beginnt mit `15e8981 324c67f 325c726 324b595 32654ce` (Testprotokoll oben).
  Das Testprotokoll enthält keine Referenzkette.
- [Belegt, historisch] Ein separater lokaler Host-Bericht vom 06.11.2026 enthält denselben Assert und beginnt mit `15e8981 324c67f 325c726 324b1d0 326538c`.
  Der XML-Bericht nennt `DD_LevelName=MainMenu` und 17 Sekunden Laufzeit.
  PE-Zeitstempel, Abbildgröße und Prüfsumme seines Spielmoduls stimmen mit Build `26187885` überein.
- [Belegt, historisch] UTF-16LE-Fragmente im Host-Minidump: Bei Datei-Offset `0xEF494` steht `Old World /Temp/Untitled_1.Untitled not cleaned up by GC!`; als direkter Referent folgt `MassEntitySubsystem`.
  Bei `0xBB0BB` folgt auf den Root `GCObjectReferencer` die Kante `FSignificanceManagerModule::AddReferencedObjects` zu einem `SignificanceManager` derselben temporären Welt.
  Die Verbindung zwischen `SignificanceManager` und `MassEntitySubsystem` ist in den erfassten Fragmenten nicht enthalten.

## Hypothesen

- [Vermutung] Der historische Host-Fall und der Client-Absturz beim Verlassen können dieselbe Art von Referenzkette haben.
  Beim Client die Referenzkette zum alten `UWorld` sichern und Wurzel sowie direkten Referenten mit dem Host-Befund vergleichen.
- [Vermutung] Die Mod kann diese Kante über einen nativen Spielaufruf oder einen Schreibzugriff auf ein Unreal-Objekt erzeugen.
  Erst nach Identifikation der Kante den zugehörigen Mod-Pfad mit einem Kontrolllauf vergleichen.

## Nächster Schritt

- [Vermutung] Die Client-Reproduktion auf `26786272` liefert vor dem Assert die gesuchte Objektkette.
  Nach Freigabe des Spieltestfensters zwei Instanzen über `Start-Session.ps1 -Brief` starten und `Test-Rejoin.ps1` aus der laufenden Mission ausführen.
  Bei einem Absturz die `Old World`-Diagnose und die Referenzkette im Client-Minidump suchen oder bei Wiederholung vor der Diagnoseausgabe erfassen.

## Abnahme

- Besitzer der Referenz auf die alte Welt identifizieren und den Lebenszyklus korrigieren.
  Auf einem PC mit zwei Instanzen mehrfach aus einer laufenden Mission verlassen und ihr wieder beitreten.
  Nach einem Neustart des Clients müssen beide Instanzen während weiterer Zyklen stabil bleiben.
