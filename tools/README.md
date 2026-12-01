# Tools

Skripte für den Alltag. Pfade kommen aus `config/Local.props`, nie fest im Skript.

## tasks.py

Reserviert Aufgaben aus [TODO.md](../TODO.md#wo-kann-ich-anfangen), damit niemand doppelt arbeitet, siehe [Aufgaben reservieren](../CONTRIBUTING.md#aufgaben-reservieren).

| Befehl | Aufgabe |
|---|---|
| `py tools/tasks.py list` | Offene Aufgaben aus `TODO.md` auf `origin/main` mit Status: frei, reserviert, Review; je Abschnitt in der [Bearbeitungsreihenfolge](#task_statuspy) |
| `py tools/tasks.py list --short` | Kurz für den Einstieg: je offene Aufgabe Kennung und Status in der Bearbeitungsreihenfolge, Bestätigungstests nur gezählt |
| `py tools/tasks.py list --active` | Nur aktive Entwicklungsreservierungen/PRs, ohne ausstehende Bestätigungstests |
| `py tools/tasks.py claim <kennung> <name>` | Worktree, Branch `task/<kennung>`, Push und Draft-PR |
| `py tools/tasks.py claim <kennung> <name> host\|client` | Bei Aufgaben „zu zweit“ nur eine Rolle: Branch `task/<kennung>/<rolle>`, Worktree `.worktrees/<kennung>-<rolle>`, siehe [Test auf zwei PCs](../docs/TESTING.md#test-auf-zwei-pcs) |
| `py tools/tasks.py release <kennung> [<rolle>]` | Draft-PR schließen, Branch löschen, sauberen Worktree entfernen |
| `py tools/tasks.py show <kennung>` | Nur diese Aufgabe: Tabelle, Status, Bearbeitung, Abnahme. Spart das Lesen der ganzen `TODO.md` |
| `py tools/tasks.py done <kennung> "<Ergebnis>"` | Auf `task/<kennung>`: Zeile alphabetisch nach „Erledigt“ in `docs/ERLEDIGT.md` verschieben, `task_status.py update` und `check` |
| `py tools/tasks.py merge-plan` | Empfohlene Merge-Reihenfolge für offene PRs (ohne Entwürfe), merget nichts. Rechnet die Merges mit `git merge-tree` nach: zuerst PRs mit wenigen Konflikten gegen die übrigen PRs, dann die Bearbeitungsreihenfolge der Aufgabe und die Nummer; ein PR, der auf einem anderen aufbaut, kommt danach. PRs, die gegen den Stand davor kollidieren, stehen mit ihren Dateien unter „Erst nachziehen“. Nach jedem Merge neu aufrufen, Laufzeit etwa eine halbe Minute bei 14 PRs |
| `py tools/tasks.py cleanup [--apply]` | Zeigt lokale Worktrees unter `.worktrees/` und `.claude/worktrees/`, deren PR gemergt und Branch gelöscht ist (oder deren Stand in `main` liegt), und Branches auf origin ohne offenen PR. `--apply` entfernt nur saubere lokale Worktrees dieser Art samt lokalem Branch, nie Branches auf origin |

Erledigte Aufgaben sind nicht reservierbar, auch ohne `gh`; jede offene Aufgabe ist reservierbar. Offene Aufgaben stehen flach unter „Probleme“ oder „Verbesserungen“ und hängen nicht voneinander ab. Andere Abschnitte mit offenen Aufgaben (Phasen, Wartung, Optionen) kennen die Werkzeuge nicht, ebenso keine Spalte „Braucht“ und keinen Status „blockiert“ oder „zurückgestellt“.
`claim` legt Worktree, Branch und Draft-PR in einem Schritt an, weil parallele Sitzungen Reservierungen nur an Branch und PR auf GitHub erkennen. Ohne `gh` gilt die Reservierung über den Branch, den Draft-PR öffnet man dann von Hand.
Erledigtes ist nur Info: Ein gemergter PR sperrt eine offene Aufgabe nicht, sie zeigt `frei (früherer PR #n gemergt)`. Liegt sein alter Branch unverändert noch auf origin, nennt `claim` den Befehl zum Löschen; liegen neue Commits darauf, gilt er weiter als Reservierung.

### Bestätigungstests

Bestätigungstests sind nur Info ([E-12](../docs/ENTSCHEIDUNGEN.md#e-12-bestätigungstests-sind-nur-info)): `tests pending <kennung> --note "<was noch zu prüfen ist>"` schließt die Aufgabe ab (Ergebnis = Aufgabentext) und legt eine Zeile unter [Bestätigungstests ausstehend](../docs/ERLEDIGT.md#bestätigungstests-ausstehend) an. `tests update` ändert den Stand, `tests pass` und `tests reopen` entfernen die Zeile und hängen „Bestätigt: …“ bzw. „Bestätigungstest fehlgeschlagen: …“ an das Ergebnis; ein Rest, der Arbeit braucht, bekommt eine eigene Zeile in `TODO.md`. Keine Obergrenze.

```bash
py tools/tasks.py tests pending dodge-client-live --note "Diagnose integriert, zehn Dodges auf zwei PCs noch offen"
py tools/tasks.py tests
py tools/tasks.py tests plan
py tools/tasks.py tests plan dodge-client-live karte-tunnel
py tools/tasks.py tests update dodge-client-live --note "Termin verschoben; bisher keine neue Abnahme"
py tools/tasks.py tests update --all --note "Gemeinsamer Termin geplant; noch nicht bestanden"
```

`list` (Standard) und `plan` lesen `origin/main`. Mit `--local` sieht man vor dem Merge die
Änderungen im eigenen Worktree. `plan` bündelt verfügbare Tests mit vollständigen Anforderungen;
es startet kein Spiel und behauptet kein Ergebnis. Die Tests nacheinander in derselben
geschützten Sitzung spielen, die Einzelbefunde mit Build/Mod-Stand im Testbericht festhalten.
Keine zusätzliche Reservierung der getesteten Aufgaben: Änderungen an Testständen erfolgen
im eigenen reservierten Wartungs-Worktree und mit PR, nicht auf `main` oder in fremden Worktrees.

Nach **wirklich bestandener vollständiger Abnahme** können mehrere Tests mit einem gemeinsamen
Bericht abgeschlossen werden. Der Bericht muss für jede Kennung das Ergebnis belegen:

```bash
py tools/tasks.py tests pass dodge-client-live karte-tunnel --note "Beide Abnahmen bestanden, siehe [Bericht](docs/TESTING.md)"
```

Das Beispiel zeigt die Syntax, keinen tatsächlich bestandenen Test. `pass` entfernt die
Info-Zeilen der gewählten Aufgaben und hängt den Beleg an ihr Ergebnis unter „Erledigt“. Ein Teiltest,
eine Diagnose oder ein verschobener Termin bekommt nur `update`, niemals `pass`. Scheitert
eine Abnahme, vermerkt `tests reopen <kennung> --note "Befund"` den Fehlschlag am Ergebnis und
entfernt die Info-Zeile; die Aufgabe bleibt unter „Erledigt“ und sperrt nichts.
Es werden keine Branches oder PRs gelöscht/geöffnet.

**Schutz fremder Arbeit:** Offene PRs, Rollen-Reservierungen und unbestätigte Branches werden
bei `plan` und `--all` ausgelassen und ausdrücklich genannt. Bei expliziten Kennungen bricht
eine Kollision den ganzen Änderungsbatch unverändert ab. Die eigene Aufgabe darf man selbst
auf „Bestätigungstest ausstehend“ setzen. Ist der GitHub-PR-Status unbekannt, werden keine
Teststände geändert. Falsche/erledigte/doppelte Kennungen und leere Ergebnisse lehnt der Batch
vor dem Schreiben ab. Alle Änderungen bleiben lokal bis Commit und Merge.

## task_status.py

Lokale, netzwerkfreie Prüfung im aktuellen Checkout. Aufgabenquelle sind `TODO.md` (offen) und `docs/ERLEDIGT.md` (erledigt), „Wo kann ich anfangen?“ ist daraus erzeugt. Die Fortschrittstabelle der Phasen im README und `docs/assets/progress.svg` sind fest, seit alle Phasen abgeschlossen sind; kein Werkzeug erzeugt sie mehr.

| Befehl | Aufgabe |
|---|---|
| `py tools/task_status.py check` | Tabellen, Kennungen, Abnahme je Aufgabe, erzeugte Abschnitte und veraltete Querverweise prüfen, bei Abweichung Fehlercode |
| `py tools/task_status.py update` | „Wo kann ich anfangen?“ in `TODO.md` neu erzeugen |

Bearbeitungsreihenfolge (`work_order`, auch für `tasks.py list`): nach Prio, bei gleicher Prio Probleme vor Verbesserungen, dann wenig Spielzeit vor viel, parallel vor zu zweit vor zentral, zuletzt die Kennung.

Geprüft wird: eindeutige Kennungen, offene Aufgaben nur unter „Probleme“ oder „Verbesserungen“, Aufgabentext höchstens 800 Zeichen und mit einer Abnahme („**Fertig, wenn**“), gültige Werte für Prio, Bearbeitung und Spielzeit, alphabetische Tabelle „Erledigt“ in `docs/ERLEDIGT.md` mit der Phase 0 bis 6, `Wartung` oder `Optional` aus der Zeit der Phasen oder `Problem` bzw. `Verbesserung` (schreibt `done`). Außerdem durchsucht `check` alle versionierten Markdown-Dateien (ohne `third_party/`) nach Ankündigungen wie „kommt mit `x`“, „folgt erst in `x`“ oder „bis `x`“, obwohl `x` schon erledigt ist, und nennt Datei und Zeile; `update` zeigt dieselbe Liste nur an. Nicht gemeldet werden offene oder unbekannte Kennungen, die Aufgabenzeilen in `TODO.md` und gemergte Stände wie „bis `x` (#131)“. Wer eine Aufgabe abschließt, passt solche Sätze in derselben Änderung an. Die CI und `Build-Mod.ps1 -Test` führen `check` aus.

## doc_check.py

Hält die Doku so klein und verlinkt, dass Agenten sie gezielt lesen können. Läuft in der CI (`docs.yml`).

| Befehl | Zweck |
|---|---|
| `py tools/doc_check.py check` | Größengrenzen und relative Links samt Anker aller versionierten Markdown-Dateien prüfen, bei Meldungen Fehlercode |
| `py tools/doc_check.py sizes` | Die 20 größten Markdown-Dateien mit Bytes |
| `py tools/doc_check.py move <alt> <neu> [--anchors=a,b]` | Nach dem Verschieben: Links auf `<alt>` (nur diese Anker) auf `<neu>` umschreiben. Ohne `--anchors` auch die Links der verschobenen Datei selbst anpassen |
| `py tools/doc_check.py rebase <datei> <herkunft>` | Links in `<datei>` anpassen, deren Text wortgleich aus `<herkunft>` stammt |

Standardgrenze 60 000 Bytes. Größere Dateien stehen mit ihrer heutigen Größe in `LIMITS`. Diese Werte dürfen nur sinken.
Kleinere Grenzen halten Dateien kurz, die jede Sitzung liest: die `CLAUDE.md`-Dateien und `docs/PROZESS.md` (6 000 Bytes).
Arbeitspläne unter `docs/superpowers/` meldet `check`, sobald ihre Aufgabe (`projekt-aufraeumen`) nicht mehr in `TODO.md` offen ist: dann ins Archiv verschieben oder löschen. Dateien unter `docs/archive/` haben keine Grenze, beginnen aber mit dem Archiv-Banner (`ARCHIVE_BANNER`); ihre Links werden trotzdem geprüft.

## log_summary.py

`py tools/log_summary.py <log> [--limit N]` kürzt ein Mod-Log auf Warnungen, Fehler, Abstürze, gesetzte und ausgelassene Patch-Listen sowie erste und letzte Zeile; gleiche Nachrichten hintereinander werden zu einer Zeile mit `(×n)`. `spike/Collect-Logs.ps1` legt die Kurzfassung je Log als `*.summary.txt` ab.

## dumper7/

Baut Dumper-7 im getesteten Stand für UE 5.8, damit alle dasselbe SDK erzeugen. Hintergrund in [SDK-Erzeugung unter UE 5.8](../docs/themen/SPIEL_UND_SDK.md).

```bash
powershell -ExecutionPolicy Bypass -File tools/dumper7/Build-Dumper7.ps1 -OutputDir C:/Dumper-7
```

- Baut aus dem Submodul `third_party/Dumper-7` (eigener Fork, upstream `2c1eae3` plus Fix) und lädt es bei Bedarf nach. Gebaut wird eine Kopie in `research/local/dumper7/`, das Submodul bleibt unverändert.
- Wendet auf die Kopie `tools/dumper7/image-ende.patch` an: Die Zeichenkettensuche prüft auch das Ende des verglichenen Bereichs und liest nicht mehr hinter das Image-Ende (Absturz auf `26669225`, siehe [Offsets](../docs/OFFSETS.md#dumper-7-liest-hinter-das-image-ende-dumper7-image-ende)). Enthält der Fork den Fix selbst, überspringt das Skript den Patch.
- `-OutputDir` ist der Ordner für das SDK, Standard `C:/Dumper-7`. Dumper-7 entlädt sich nach dem Dump selbst.
- Ergebnis ist `research/local/dumper7/out/Dumper-7.dll`. In den Host einer laufenden Mission laden: `py tools/spike/inject.py <host-pid> <dll>`.

## Test-Setup.ps1

Prüft die Einrichtung aus [docs/SETUP.md](../docs/SETUP.md): Git, Python, Visual Studio mit C++, `config/Local.props`, Spielordner und Build. Ändert nichts.

## Freeze-GameBuild.ps1

Isoliert die Mod-Entwicklung von Steam-Updates, siehe [gleiche Build-ID im Team](../docs/SETUP.md#gleiche-build-id-im-team).

```powershell
powershell -ExecutionPolicy Bypass -File tools/Freeze-GameBuild.ps1 -Activate
```

- Quelle bleibt `GameDir` aus `config/Local.props`, Standardziel ist `%LOCALAPPDATA%/DDCoop/builds/<Build>`.
- `-Build <id>` wählt einen der unterstützten Builds aus `SupportedBuilds` in `tools/spike/Common.ps1`, derzeit nur `26786272`. Jeder Build hat
  seine Hash-Referenz in `game_build.py` und einen eigenen Ordner. Start und Deploy erkennen den Build der aktiven Kopie an ihrem Beleg.
  Der Spike kennt nur die Adressen dieses Builds; auf einem anderen setzt er keine Patches.
  Während eines Umstiegs legt `-Build <neu>` die Kopie des neuen Builds an; ohne `-Activate` bleibt `PinnedGameDir` unverändert. Für Tests auf dem neuen Build
  eine eigene `config/Local.props` im Worktree mit dem anderen `PinnedGameDir` anlegen, nie die gemeinsame Datei umstellen.
- `-Destination <Ordner>` wählt ein anderes Ziel außerhalb aller `steamapps`-Ordner. Keine Hardlinks, Symlinks oder Junctions.
- `-Activate` setzt `PinnedGameDir` in der gefundenen lokalen Konfiguration; in Worktrees ohne eigene `Local.props` ist das die gemeinsame Datei.
  Alle Skripte dieses Standes bevorzugen dann die Kopie. Bereits ältere Branches müssen die neue Startlogik erst übernehmen; nur der Konfigurationseintrag reicht dort nicht.
- Vorhandene Ziele werden geprüft und optional aktiviert, niemals überschrieben. Ohne `-Activate` wird nichts an der Konfiguration geändert.
- `game_build.py` kopiert und prüft den vollständigen Dateibeleg. Steam bleibt online und darf seine eigene Installation aktualisieren.
  Kein Download, keine Änderung an Steam-Einstellungen oder installierten Spieldateien.

## rva_map.py

Rechnet die Code- und Datenadressen der Mod (RVAs in `src/`) vom Referenz-Build (derzeit `26786272`) auf einen neuen Build um und schreibt die
Tabelle `src/Game/RvaMap<build>.inc` für `Game::AddressMap`. Braucht `capstone` (`py -m pip install --user capstone`), liest nur die beiden lokalen Exes.

```bash
py tools/rva_map.py --old <kopie-referenz>/DDSurvivors/Binaries/Win64/DDSurvivors-Win64-Shipping.exe --new <kopie-neu>/DDSurvivors/Binaries/Win64/DDSurvivors-Win64-Shipping.exe --build <neuer-build> --write
```

- `eindeutig`: Befehlsfolge ab der Adresse mit maskierten Sprung- und RIP-Verschiebungen genau einmal gefunden.
- `ueber-funktion`: Funktionsanfang aus `.pdata` gefunden, Stelle im gleichen Abstand passt. `vtable`: Zeigerfolge der umgerechneten Funktionen
  in `.rdata`. `global`: über einen Code-Verweis. Diese drei vor der Übernahme ansehen.
- `fehlt`: Code geändert, bleibt Kommentar in der Tabelle und liefert zur Laufzeit 0. Dann schlägt die Byte-Prüfung des Patches fehl und die Mod
  setzt keine Patches (Log: `Adresse … fehlt`, `Prüfung fehlgeschlagen`). Die Portierung trägt die Adresse von Hand mit `// von Hand` nach.
- Ein neuer Lauf überschreibt die Datei; von Hand nachgetragene Zeilen vorher sichern.

## sdk_diff.py

Vergleicht zwei lokale Dumper-7-SDKs (alter und neuer Build) für alles, was die Mod nutzt, und ergänzt damit `rva_map.py` (Code-Adressen)
um Felder, Funktionen und Klassen. Nur Standardbibliothek, liest nur die beiden SDK-Ordner und das Repo, schreibt nichts.

```bash
py tools/sdk_diff.py --old <dumper7-ausgabe-alt> --new <dumper7-ausgabe-neu>
```

- Gesucht wird in `src/Game/SdkChecks.cpp` (`offsetof(SDK::…)`), in `src/` (`FindObject`/`Function` mit Funktion und Klasse, `FieldSpec`
  mit Paket, Klasse und Feld, Klassennamen in Zeichenketten) und in `src/` sowie `docs/OFFSETS.md` (Verweise `Klasse.Feld`, `Klasse.Funktion`).
  Felder und Funktionen werden wie bei der Reflexion der Mod auch in den Oberklassen gesucht, Klassennamen mit und ohne Präfix (`U`, `A`, `F`).
- `verschoben` (Offset, Größe oder Bit), `verschwunden`, `Signatur geändert` (Parameterliste), `Größe geändert` (Klasse), `neu`,
  `unbekannt` (aus `SdkChecks.cpp`, kein SDK kennt es) und `unverändert` (nur mit `--all`). Je Eintrag die erste Fundstelle im Repo.
  Exitcode 1 bei `verschoben`, `verschwunden` oder `Signatur geändert`. `--json` für Skripte.
- Nicht erfasst: Offsets, die nur als Zahl ohne `Klasse.Feld` im Code oder Kommentar stehen, und Felder, die das SDK nicht nennt (etwa nicht
  reflektierte Bitfelder). Solche Werte mit Kommentar `// UKlasse.Feld` versehen, dann prüft das Werkzeug sie mit.

## expect_check.py

Prüft die Byte-Prüfungen der Patches (`Code::Expect` und `ExpectBranch`) offline gegen eine lokale Exe, ohne Spielstart. Rechnet die Adressen
wie `Game::AddressMap` über `src/Game/RvaMap<build>.inc` um. Für den Referenz-Build gelten sie unverändert.

```bash
py tools/expect_check.py --exe <kopie>/DDSurvivors/Binaries/Win64/DDSurvivors-Win64-Shipping.exe --build <build> --file ClientPatches.cpp PlayerPatches.cpp
```

- `ok`, `abweichend` (mit gelesenen Bytes), `fehlt` (kein Tabelleneintrag), `uebersprungen` (Adresse aus lokaler Variable, prüft nur das Spiel).
  Exitcode 1 bei `abweichend` oder `fehlt`.
- Feste `E8`/`E9`-rel32-Bytes verschieben sich mit jedem Build. Solche Prüfungen mit `ExpectBranch(Site, CallRel32|JumpRel32, ZielRva, …)`
  schreiben, das vergleicht das Sprungziel mit `At(ZielRva)`.
- Prüfungen in einer Verzweigung nach `Core::ActiveBuild()` bekommen am Ende ihrer ersten Zeile `// Build <id>`, bei mehreren Builds `// Build <id>, <id>`. Für andere Builds meldet das
  Werkzeug sie als `anderer-build` statt `abweichend`.
- Ohne `--file` alle `src/Game/*Patches.cpp`.

## patch_signatures.py

Erzeugt und prüft `src/Game/PatchSignatures.inc`: je Code-Adresse der Patches ein maskiertes Byte-Muster. Die Mod prüft jedes Muster beim
Start an der erwarteten Stelle (`Game::Signatures`, vor dem ersten Hook). Passt es nicht, liefert `Memory::Rva` für diese Adresse 0, und nur
die Patches, die sie in `Patch::Sites` nennen, fallen aus (Log: `Signatur … passt nicht`, `Patches: ausgelassen`). Braucht `capstone`.

```bash
py tools/patch_signatures.py generate --exe <kopie-referenz>/DDSurvivors/Binaries/Win64/DDSurvivors-Win64-Shipping.exe --other <kopie-neu>/DDSurvivors/Binaries/Win64/DDSurvivors-Win64-Shipping.exe <neuer-build> --write
py tools/patch_signatures.py check --exe <kopie>/DDSurvivors/Binaries/Win64/DDSurvivors-Win64-Shipping.exe --build 26786272
```

- `generate`: kürzestes Muster, das in jeder Exe genau einmal an der erwarteten Stelle steht; abweichende Bytes werden Platzhalter, bei
  stark geändertem Code bekommt jeder Build eine eigene Zeile. `--file` beschränkt auf einzelne Dateien, `--write` fügt die Zeilen ein.
- `check`: `ok`, `abweichend`, `mehrdeutig`, `fehlt` (keine Adresse in RvaMap). Im Referenz-Build zusätzlich `ohne-signatur` für Adressen
  ohne Zeile, mit `--strict` ein Fehler. Nach jedem Spiel-Update und vor neuen Patches laufen lassen.
- `sites`: leitet je Eintrag der Patch-Listen aus Check, Apply und allem, was sie in der Datei aufrufen (auch Hooks), die benutzten Adressen
  der Tabelle ab und vergleicht sie mit `Patch::Sites` (`abweichend`, Exitcode 1). `--write` schreibt die `<Name>Sites`-Felder. Fehlt eine
  Patch-Liste die Adresse eines Ticks, bleibt dessen Tick aus (`ListComplete`).
- Neue Patches: Adresse eintragen, `generate --write`, dann `sites --write`.

## check_patch_registry.py

Offline-Regressionstest fuer neue Game-Patches ohne Steam, Spiel-EXE oder SDK. Prueft doppelte `Patch List[]`-Definitionen
(wie den Compilerfehler aus PR #170), fehlende Check-/Apply-Funktionen, ungenutzte oder nicht vorhandene
`Sites`-Arrays, Code-RVAs ohne Eintrag in `PatchSignatures.inc` und die Sortierung der Tabelle.

```bash
python -B tools/check_patch_registry.py
python -B -m unittest tests.test_patch_registry
```

Beide Pruefungen laufen in der normalen Python-CI. **Grenze:** Die Eindeutigkeit der Byte-Muster in der echten
Spiel-EXE muss weiterhin mit `patch_signatures.py check` geprueft werden; diese statische Pruefung ersetzt das nicht.

## Build-Mod.ps1

Baut `DeadlyDaysCoop.sln` wie die CI nach `bin/<Konfiguration>/`. Mit `-Test` laufen danach `CoreTests.exe` und die Python-Tests.

```bash
powershell -ExecutionPolicy Bypass -File tools/Build-Mod.ps1 -Test
```

## Deploy-Mod.ps1

Kopiert `version.dll` und `DDCoop/DDCoop.dll` aus `bin/<Konfiguration>/` neben die Spiel-Exe. Vorher die Solution bauen.
Prüfen und Kopieren übernimmt derselbe [Installer](#installer) wie im Release-Paket, den Spielordner und die Build-Prüfung `config/Local.props` und `spike/Common.ps1`.

```bash
powershell -ExecutionPolicy Bypass -File tools/Deploy-Mod.ps1
powershell -ExecutionPolicy Bypass -File tools/Deploy-Mod.ps1 -Remove
```

- `-Configuration Debug` nimmt den Debug-Build, Standard ist `Release`.
- Bricht ab, wenn das Spiel läuft, der Build nicht passt oder eine fremde `version.dll` dort liegt. Diese bleibt unberührt.
- `-Remove` entfernt nur die beiden DLLs. Logs und `ddcoop.ini` bleiben in `DDCoop/`.

> **Nach dem Testen entfernen.** Solange die Mod im Spielordner liegt, lädt auch jeder normale Start über Steam sie, ohne Crash-Schutz.
> Getestet wird deshalb nur über `spike/Start-Session.ps1`, siehe [Testen](../docs/TESTING.md#mod-im-spiel-testen).
> Am einfachsten mit `Start-Session.ps1 -Mod`: Das baut und installiert die Mod, `Stop-Session.ps1` entfernt sie wieder.

## installer/

Installer für Spieler, liegt unverändert im Release-Paket. Anleitung für Spieler in [docs/INSTALL.md](../docs/INSTALL.md).

| Datei | Aufgabe |
|---|---|
| `Install-DDCoop.ps1` | Sucht das Spiel in den Steam-Bibliotheken (`-GameDir` überschreibt), prüft Build über das Steam-Manifest gegen `$SupportedBuilds` (gleiche Liste wie `src/Core/Version.cpp`, geprüft in `tests/test_installer.py`), laufendes Spiel und fremde `version.dll`, kopiert Mod und Loader. `-Uninstall` entfernt beide DLLs, `-Purge` dazu den Ordner `DDCoop` |
| `Install.cmd`, `Uninstall.cmd` | Doppelklick-Starter, `-ExecutionPolicy Bypass` nur für diesen Aufruf |
| `LIESMICH.txt` | Kurzanleitung im Paket |

`-Source`, `-SteamPath`, `-SkipBuildCheck` und `-GameProcess` sind für `Deploy-Mod.ps1` und die Tests in `tests/test_installer.py`.

## New-ReleasePackage.ps1

Baut `Release` und packt das Paket für Spieler nach `dist/DDCoop-<Version>.zip`: Loader, Mod, Installer, `LIESMICH.txt`, Lizenzen
(eigene und MinHook) und `SHA256SUMS.txt`. Keine PDBs, keine Spieldateien.

```bash
powershell -ExecutionPolicy Bypass -File tools/New-ReleasePackage.ps1 -Version <version>
```

- Ohne `-Version` heißt das Paket `dev-<commit>`, die Versionsvergabe gehört zur Aufgabe `release`.
- `-Bin <Ordner>` nimmt fertige DLLs statt neu zu bauen, `-OutputDir` wählt ein anderes Ziel als `dist/`.

### Paket-Inhalt und Hashes vor dem Verteilen pruefen

Der Release-Job der GitHub-Action `ci.yml` verwendet die bereits gebauten eigenen DLLs ohne Spiel, erstellt ein ZIP mit
`New-ReleasePackage.ps1 -Bin` und verifiziert zwei x64-PE-DLLs, die erlaubte Dateiliste,
Archivpfade sowie alle SHA256-Werte aus `SHA256SUMS.txt`. Eine DLL mit Flugschreiber (Dev-Build) oder mit lokalem Pfad
lehnt die Prüfung ab: eine PDB mit Ordnerangabe oder ein Laufwerkspfad, als ASCII oder UTF-16. In der DLL steht nur
`DDCoop.pdb` bzw. `version.pdb`, weil `src/Common.props` den Linker mit `/PDBALTPATH:%_PDB%` aufruft; die PDB-Dateien
selbst bleiben in `bin/` für die eigene Fehlersuche. Auch verbotene Dateien, manipulierte Hashes, lokale Pfade und
ungültige PE-Header werden in Python-Tests simuliert.

```bash
python -B tools/verify_release_package.py dist/DDCoop-<Version>.zip
python -B -m unittest tests.test_release_package
```

Das prüft **keinen** Virenscanner, keine tatsächliche Installation, Steam oder Proton. Die zugehörige
Abnahme bleibt in `virenscanner` bzw. `release` offen.

## spike/

Bauen und Testen des Spikes, die Anleitung steht in [docs/TESTING.md](../docs/TESTING.md). Laufzeitdateien landen in
`research/local/session/` und werden nicht committet. Die Python-Skripte brauchen nur die Standardbibliothek.

Übersicht aller Proben mit je einem Satz: `py tools/spike/probe.py list`, Aufruf per Name: `py tools/spike/probe.py <name> [args]`. Jede Probe braucht einen Modul-Docstring (prüft `tests/test_probe.py`).

| Skript | Aufgabe |
|---|---|
| `Build-Spike.ps1` | Baut `spike.dll` |
| `Start-Session.ps1` | Setzt die Sperre, startet Crash-Schutz, Host und Client parallel, verbindet sie und reist in eine Karte. Wartet auf Zustände statt fest zu schlafen und nennt die Zeit je Schritt (MetaBase etwa 30 bis 40 s). `-Wait <s>` wartet auf eine fremde Sitzung statt abzubrechen. `-Build` baut den Spike vorher neu, `-Mod` baut und installiert zusätzlich die Mod. `-Role Host` oder `-Role Client -Peer <SteamID>` startet nur eine Seite für den Test auf zwei PCs. `-Mod -Tunnel Mod` verbindet über den Transport der Mod statt über den Spike, `-Mod -Tunnel Lobby` über die Steam-Lobby der Mod, erstellt und betreten über das Overlay. `-Brief`: nur Zeit je Schritt und eine Zeile je Instanz. `-NetProfile Internet` simuliert Latenz im Tunnel der Mod, siehe [Latenz simulieren](../docs/TESTING.md#latenz-simulieren). `-Mod -Tunnel Lobby -NoSpike` startet nur mit der Mod wie im Release, siehe [Nur Mod, ohne Spike](../docs/TESTING.md#nur-mod-ohne-spike). Als Client zusätzlich `-SteamLaunch` (Steam startet das Spiel nach einer Einladung) oder `-Tunnel Mod -NoSpike` (Ablehnung eines Kontos außerhalb der Lobby), siehe [Steam-Lobby der Mod prüfen](../docs/TESTING.md#steam-lobby-der-mod-prüfen) |
| `Restart-Instance.ps1` | Startet nur den Client neu und verbindet ihn wieder, der Host läuft weiter (etwa 20 s statt eines vollen Neustarts). `-Brief` für kurze Ausgabe |
| `Common.ps1` (Testkanal) | `Invoke-ModControl`, `Send-GameConsole`, `Send-GameTravel`, für den Spielablauf ohne Eingabegeräte `Invoke-RunFlow`, `Get-RunState`, `Wait-RunFlow`, `Select-RouteNode`, `Complete-RoundEnd`: Befehle mit Antwort über die Pipe der Mod, siehe [Testkanal der Mod](../docs/TESTING.md#testkanal-der-mod) |
| `Overlay.ps1` | Bedient das Overlay der Mod ohne Maus: `status`, `create`, `join [<id>]`, `leave`, `invite`. `-Json` für Skripte |
| `Watch-Net.ps1` | Zeigt Änderungen an Overlay, Prozess und Mod-Log (Sitzung, Transport, Lobby, Welt) beider Instanzen mit Zeit, `-Until <Muster>` endet beim ersten Treffer |
| `Test-Rejoin.ps1` | Wiederbeitritt ohne Neustart in die laufende Mission: Client verlässt über den Testkanal, tritt im selben Prozess wieder bei, wartet auf „Client übernimmt“. Zustand, Inventarvergleich und Client-Bild vorher und nachher |
| `Test-NetEnd.ps1` | Prüft Sitzungsende ohne Handarbeit: Host und Client verlassen, Client und Host hart beendet, Neubeitritt. Zeit bis zur Meldung, Bericht unter `research/local/` |
| `Test-ClientKill.ps1` | Beendet nur den Client der eigenen Sitzung hart und prüft, ob der Host weiterläuft (`opt-host-absturz-trennung`): Zeit bis zum Timeout und bis der Remote-Spieler entfernt ist, danach `-HoldSeconds` Beobachtung, neue Abstürze. Ohne Maus, Tastatur und Fokus. Exitcode 2, wenn der Host endet. Bericht unter `research/local/` |
| `Test-Desync.ps1` | Eigene laufende Tag-1-Sitzung: 600 s fünf aktive Diagnosefelder gleich, dann kontrollierte Client-Inventarabweichung durch `desync_difference.py` mit Rücksetzung; beide Overlaymodelle müssen Alarm und Erholung zeigen. `-Seconds` nur für kurze Vorproben. [Ablauf und Grenzen](../docs/DESYNC.md) |
| `Guided-Test.ps1` | Läuft beim Agenten im Hintergrund, der Mensch spielt nur. Wartet bei Spielschritten auf `Guided-Answer.ps1` und hält Dauer, Mod-Logs, Overlay, Abstürze und mit `-Shots` Bilder fest. Schrittdateien in `spike/guided/`, siehe [Testen](../docs/TESTING.md#spielzeit-sparen) |
| `Guided-Answer.ps1` | Beantwortet den wartenden Spielschritt nach der Rückmeldung des Menschen im Chat: `ok`, `"<Abweichung>"`, `skip`, `quit`, `status` |
| `Test-TwoPc.ps1` | Test auf zwei PCs über Steam-P2P, je PC eine Rolle: verbinden, Run bis in die Mission an Tag 1, messen, Tunnel-Bericht |
| `tunnel_report.py` | Fasst die Tunnel-Zeilen eines Spike-Logs zusammen: Ping, Pakete, Qualität, Route, Abbrüche; SteamIDs und IPs maskiert |
| `Send-Command.ps1` | Schickt einen Befehl an `Host` oder `Client` und zeigt das Log |
| `Stop-Session.ps1` | Beendet die Instanzen dieses Ordners, gibt die Sperre frei und entfernt eine mit `-Mod` installierte Mod |
| `Get-Status.ps1` | Prozesse, Netzzustand, letzte Log- und Mod-Logzeilen, Abstürze seit Sitzungsstart. `-Inventory` vergleicht die Inventare. `-Brief`: je eine Zeile für Instanzen, Inventar und Abstürze |
| `Wait-Log.ps1` | Wartet auf eine neue passende Zeile im Spike-Log statt einer festen Pause |
| `Game-Input.ps1` | Bild aus einem Spielfenster (`shot`) und Farbe eines Punkts (`pixel`), ohne Bildschirmaufnahme des Desktops und ohne das Fenster zu aktivieren. `click`, `key`, `drag` und `hold` sind gesperrt und laufen nur mit `-AllowRealInput` nach Zusage des Nutzers, siehe [Ohne Maus und Tastatur](../docs/TESTING.md#ohne-maus-und-tastatur) |
| `Start-Run.ps1` | Startet aus der `MetaBase` einen Run bis zur Routenkarte, ohne Maus und Tastatur: Startring über den Testkanal der Mod (`run start`), bis zu drei Versuche. Braucht `-Mod`. Ein frischer Spielstand, der ohne Routenkarte direkt in die Mission fährt, zählt auch. `-Brief`: eine Zeile |
| `Travel-Day.ps1` | Fährt einen Tag über die Routenkarte (Knoten, Fortsetzen und Bestätigen über den Testkanal der Mod, braucht `-Mod`), wartet auf die neue Karte, prüft beide Instanzen und beendet ihn. `-Brief`: eine Zeile je Instanz und Inventar |
| `Run-Route.ps1` | Fester Routenlauf mit Seed `20795` über mehrere Tage, nach jedem Wechsel `check_round.py`, Bilder während und nach dem Laden unter `research/local/session/runs/`. `-Start` startet immer mit `-Mod -Tunnel Lobby`, mit `-NetProfile Internet` und simulierter Latenz, mit `-Start -NoSpike -Days 1 -StayLast` nur mit der Mod |
| `check_round.py` | Prüft nach einem Kartenwechsel World, `PlayerArray`, PlayerStates, Figuren am Bus, gleiche Positionen bei Host und Client, NetGUIDs und `NewActor failed`. Mit `--wait` misst `load_seconds` ab dem Aufruf, bis beide die neue World mit allen Spielern im GameState haben; World 0 beim Laden gilt nicht als beendet, leer heißt Instanz beendet oder Zeit abgelaufen |
| `round_stats.py` | Liest die Werte der Rundenübersicht (`DDGameStatsSubsystem`, gesamt und je Spieler) aus Host und Client und vergleicht sie je Tag und Typ: `round_stats.py <host-pid> <client-pid>`, Exitcode 0 gleich, 1 Abweichung (`opt-ergebnis-werte`) |
| `round_stamps.py` | Liest je Instanz die Tagesstempel der offenen Rundenübersicht (Sichtbarkeit, Bild, Animation), dazu Tageskennung, Routenindizes der GameInstance und Figurenwahl: `round_stamps.py <pid> [<pid> ...]` (`opt-rundenstempel`) |
| `Focus-Window.ps1` | Holt ein Spielfenster nach vorn. Gesperrt, nur mit `-AllowRealInput` nach Zusage des Nutzers |
| `Watch-Focus.ps1` | Meldet während eines Laufs jeden Vordergrundwechsel (`SetWinEventHook`) und alle 20 ms Maussprünge, erzeugt selbst keine Eingabe. Exitcode 1 bei einem Wechsel auf ein Spielfenster, ein Testprogramm (`-Forbid`) oder einen erst während der Messung gestarteten Prozess und bei einem Maussprung in ein Spielfenster |
| `Disassemble.ps1` | Zeigt einen RVA-Bereich der Exe |
| `CrashGuard.ps1` | Crash-Schutz, wird von `Start-Session.ps1` gestartet |
| `netstate.py` | Welt, GameMode, GameState, Rolle, Spielerzahl |
| `objects.py` | Objektzählung, Rollen und Positionen der Figuren, ohne zerstörte Objekte; `--list Crate,LootSpot` listet jeden Actor dieser Klassenfamilien mit Klasse, Rolle, Replikation, Position, Child Actor, versteckt und geöffnet (`client-truhe-fehlt`) |
| `enemy_sync.py` | Spawn und Tod der Gegner beider Seiten: Tode je Seite, Zuordnung über die Position, Verzögerung beim Client, `py tools/spike/enemy_sync.py <s> <host> <client>` |
| `blood_timing.py` | Verzögerung von Tod-Effekten und Treffer-Blut beim Client gegenüber dem Host aus den Zeilen „Blutzeit:“ beider Mod-Logs (Testschalter `DDCOOP_TEST_BLOOD_TIMING=1`, ein PC), `py tools/spike/blood_timing.py <host-log> <client-log>` (`client-treffer-blut`) |
| `players.py` | `SpawnedPlayers` und `PlayerArray` beim Host |
| `inventory.py` | Vergleicht die Inventare von Host und Client |
| `powerups.py` | Power-ups je Figur: Leben, Ausdauer, Regeneration, Loot-Radius, Slots, Fähigkeitsinstanzen und Power-ups in der Welt; `--defs` listet die geladenen Definitionen mit Fähigkeit, Effekt und Ausführungsrichtlinie (`opt-powerups-client`) |
| `run_save.py` | Liest nur lesend den Run-Stand aus `SaveSlot_DDR_0.sav`: Zustand (`leer`, `BeginOfDay`, `EndOfDay`), Zeitstempel, Komponenten, Level und Items je Spieler, SHA-256 über den Abschnitt; `--json` gibt den Inhalt aus |
| `loading_end.py` | Ladeende je Instanz, nur lesend: noch gebundene Empfänger von `OnLoadingFinished`, aktive Musik, Währung je Währungsanzeige (`client-ladeende`) |
| `fuel.py` | Liest den Tank, `--fill` füllt ihn beim Host fast voll, damit ein Kanister das echte Rundenende auslöst |
| `guidcache.py` | NetGUID-Cache einer Instanz mit Pfad, Zustand und Flags, filterbar nach Pfad |
| `pause_state.py` | Pausen, Zeitrequests und UI-Sitzungen je Instanz |
| `blueprint_refs.py` | Referenzen geladener Blueprints, kein Decompiler |
| `Collect-Logs.ps1` | Packt nach einem Live-Test Mod-Logs, Absturzberichte und Absturzereignisse der letzten Stunden (`-Hours`, Standard 12) in ein Zip unter `research/local/livetest` |
| `crashes.py` | Absturzberichte der Testinstanzen mit RVAs, filterbar mit `--latest`, `--role` und `--session` |
| `gamethread.py` | Wo der Game Thread bei einem Hänger steht |
| `callers.py` | Direkte Aufrufer einer Funktion in der Exe |
| `inject.py` | Lädt eine DLL in einen Prozess |
| `ddmem.py` | Gemeinsamer Speicherzugriff der Python-Skripte |
