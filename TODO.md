# TODO

Die einzige Liste offener Arbeit: **Probleme** (Fehler) und **Verbesserungen**. Alle Projektphasen sind abgeschlossen ([E-13](docs/ENTSCHEIDUNGEN.md#e-13-phasen-abgeschlossen-flache-aufgabenliste)). Jede Aufgabe ist für sich startbar und abschließbar: Fehlt etwas, das eine andere Aufgabe bauen sollte, baut man es in der eigenen Aufgabe selbst. Erledigtes steht in [docs/ERLEDIGT.md](docs/ERLEDIGT.md), dort auch die [ausstehenden Bestätigungstests](docs/ERLEDIGT.md#bestätigungstests-ausstehend) (nur Info). `py tools/task_status.py check` prüft das Format.

Wie man eine Aufgabe wählt, bearbeitet und abschließt, wie eine Fallakte aussieht und was nicht erneut gemacht werden soll, steht in [docs/PROZESS.md](docs/PROZESS.md). Risiken stehen in der [Roadmap](docs/ROADMAP.md#risiken).

**Fokus:** Abschließen statt erweitern. Reihenfolge: nach Prio, bei gleicher Prio Probleme vor Verbesserungen, dann wenig Spielzeit vor viel und parallel vor zentral.
**Prio:** P0 stört den Run zu zweit oder den Release, P1 ist wichtig, P2 kommt später.

## Wo kann ich anfangen?

Diese Liste erzeugt `py tools/task_status.py update` aus den Tabellen. Die oberste freie Zeile ist die nächste sinnvolle Aufgabe; Zeilen mit „parallel“ können mehrere Sitzungen gleichzeitig nehmen. Ob jemand eine Aufgabe schon reserviert hat, zeigt nur `py tools/tasks.py list`; `list --short` hat dieselbe Reihenfolge, `list` wendet sie je Abschnitt an.

<!-- frei:start -->
| Kennung | Prio | Phase | Bearbeitung | Spielzeit |
|---|---|---|---|---|
| `coop-nacht-fehlt` | P1 | [Problem](#probleme) | zentral | mittel |
| `coop-inventar-konzept` | P1 | [Verbesserung](#verbesserungen) | zentral | mittel |
| `coop-inventar-zwei` | P1 | [Verbesserung](#verbesserungen) | zentral | viel |
| `client-buspfeil` | P2 | [Problem](#probleme) | parallel | wenig |
| `client-ladeende` | P2 | [Problem](#probleme) | parallel | wenig |
| `client-treffer-blut` | P2 | [Problem](#probleme) | parallel | wenig |
| `opt-dash-ruecksprung-host` | P2 | [Problem](#probleme) | parallel | wenig |
| `opt-highway-ziel` | P2 | [Problem](#probleme) | parallel | wenig |
| `opt-itemsack-flug` | P2 | [Problem](#probleme) | parallel | wenig |
| `opt-waffen-hover` | P2 | [Problem](#probleme) | parallel | wenig |
| `opt-gegner-spawnverzug` | P2 | [Problem](#probleme) | parallel | mittel |
| `opt-schuss-animation` | P2 | [Problem](#probleme) | parallel | mittel |
| `doku-rest-ist-zustand` | P2 | [Verbesserung](#verbesserungen) | parallel | keine |
| `game-readme-kuerzen` | P2 | [Verbesserung](#verbesserungen) | parallel | keine |
| `ps-skripte-pruefen` | P2 | [Verbesserung](#verbesserungen) | parallel | keine |
| `research-archivieren` | P2 | [Verbesserung](#verbesserungen) | parallel | keine |
| `themen-fuellen` | P2 | [Verbesserung](#verbesserungen) | parallel | keine |
| `update-releasefeed` | P2 | [Verbesserung](#verbesserungen) | zentral | keine |
| `dumper7-image-ende` | P2 | [Verbesserung](#verbesserungen) | parallel | wenig |
| `opt-client-takt` | P2 | [Verbesserung](#verbesserungen) | parallel | wenig |
| `werkzeuge-windows-pruefen` | P2 | [Verbesserung](#verbesserungen) | parallel | wenig |
| `dev-flugschreiber-korrekturen` | P2 | [Verbesserung](#verbesserungen) | zentral | wenig |
| `game-ordner` | P2 | [Verbesserung](#verbesserungen) | zentral | wenig |
| `update-autoupdater` | P2 | [Verbesserung](#verbesserungen) | zentral | wenig |
| `update-startpruefung` | P2 | [Verbesserung](#verbesserungen) | zentral | wenig |
| `spike-abloesen` | P2 | [Verbesserung](#verbesserungen) | zentral | mittel |
| `sync-aufraeumen` | P2 | [Verbesserung](#verbesserungen) | zentral | mittel |
| `coop-spielstand` | P2 | [Verbesserung](#verbesserungen) | parallel | viel |
| `coop-inventar-geteilt` | P2 | [Verbesserung](#verbesserungen) | zentral | viel |

**Bestätigungstests ausstehend (nur Info, blockiert nichts):** 40, siehe [docs/ERLEDIGT.md](docs/ERLEDIGT.md#bestätigungstests-ausstehend).
<!-- frei:end -->

## Probleme

Fehler im Spiel oder in den Werkzeugen. Jede Zeile nennt ihre Abnahme („Fertig, wenn“); mehr steht in einer Fallakte unter `docs/faelle/` oder in [docs/OPTIONEN.md](docs/OPTIONEN.md). Wer einen Fehler bearbeitet, legt die Fallakte an.

| Kennung | Prio | Aufgabe | Bearbeitung | Spielzeit |
|---|---|---|---|---|
| `coop-nacht-fehlt` | P1 | Im Coop wird es nie Nacht (Live-Tests 26. und 28.11.2026, Zonen bis 295 s ohne Pause). Vermutung aus Code und Exe, nicht gemessen: `SeamlessTravelHook` (`src/Game/TravelPatches.cpp`) leitet die Reise auf `servertravel` um, ohne das Original aufzurufen; dadurch fehlt `OnLoadingFinished`, und der Nacht-Controller stellt seinen Timer (Basis 150 s) nie. **Fertig, wenn** die Ursache gemessen ist und auf einem PC mit zwei Instanzen Host und Client zur selben Zeit Nacht haben (auch nach Zonenwechsel und Wiederbeitritt), nur der Host die Gefahr bucht, Solo unverändert bleibt und die übrigen Empfänger von `OnLoadingFinished` im Coop geprüft sind. **Einstieg** `src/Game/TravelPatches.cpp`, Testweg `tools/spike/day_state.py` | zentral | mittel |
| `client-ladeende` | P2 | Der Client durchläuft den Ladeablauf des Spiels nie, seine Empfänger von `OnLoadingFinished` bekommen es nicht ([coop-nacht-fehlt](docs/faelle/coop-nacht-fehlt.md#übrige-empfänger-von-onloadingfinished-im-coop); die Nacht-Controller sind dort behoben). Gemessen: `InRunDisplayWidget` der drei Währungen beim Client leer, beim Host gesetzt (`day_state.py` zeigt es als bekannte Abweichung); ein Aufruf von `WP_UI_C.FinishedLoading` beim Client änderte daran nichts. Ungeprüft: Musik, `PetApplier`, `BusTargetIndicatorRequestor` (Vermutung: Teil von `client-buspfeil`). **Fertig, wenn** die lokalen Empfänger beim Client geprüft und fehlende Darstellung nativ nachgeholt ist, ohne Abläufe des Hosts (Gegner, Airdrop, GameMode) beim Client zu starten, auf einem PC mit zwei Instanzen belegt. **Einstieg** `src/Game/NightAdapter.cpp` | parallel | wenig |
| `client-buspfeil` | P2 | Beim Client fehlt der Richtungspfeil zum Bus am Bildschirmrand, laut Tester seit längerem (Live-Test 28.11.2026). **Fertig, wenn** der Client den Pfeil zum Bus wie der Host sieht, auch nach Zonenwechsel und Wiederbeitritt, auf einem PC mit zwei Instanzen belegt. | parallel | wenig |
| `client-treffer-blut` | P2 | Bestätigungstest von `opt-blut` am 28.11.2026 fehlgeschlagen: Blut bei Treffern erscheint beim Client nicht, Todeseffekte kommen leicht verzögert. **Fertig, wenn** der Client Treffereffekte eigener und fremder Treffer wie der Host sieht, auf einem PC mit zwei Instanzen belegt. **Einstieg** `docs/ERLEDIGT.md` (`opt-blut`) | parallel | wenig |
| `opt-highway-ziel` | P2 | Im Event „Räume den Highway!“ erschien kein Benzin, das Ziel verlangte einen Abschluss (2/10). **Fertig, wenn** im Vergleich ohne Mod belegt ist, ob das natives Verhalten ist, und mit Mod das Ziel bei Host und Client gleich zählt und die Runde regulär endet. **Einstieg** [Live-Test 13.11.](docs/archive/GAME_ANALYSIS.md#live-test-auf-zwei-pcs-am-13112026-livetest-1311) | parallel | wenig |
| `opt-dash-ruecksprung-host` | P2 | Dasht der Client, springt die Kopie seiner Figur beim Host nach dem Dodge um 30 bis 250 Einheiten zurück (Live 28.11.2026: 3120 Rücksprünge in 63 min); die gemeinsame Kamera des Hosts kann dabei rucken. Abgespalten aus `opt-kamera-ruck`. **Fertig, wenn** die Kopie bei Dodge-Ketten ohne Rücksprung über 50 Einheiten folgt und der Mensch beim Dash keinen Ruck sieht. **Einstieg** [Fallakte](docs/faelle/opt-dash-ruecksprung-host.md) | parallel | wenig |
| `opt-itemsack-flug` | P2 | Itemsäcke aus Containern werden beim Client erst direkt an der Figur sichtbar, der Ausstoß fehlt. **Fertig, wenn** der Client die Säcke wie der Host aus dem Container fliegen sieht, auf einem PC mit zwei Instanzen im Bildvergleich belegt. **Einstieg** [Live-Test 13.11. abends](docs/archive/GAME_ANALYSIS.md#live-test-auf-zwei-pcs-am-13112026-abends-livetest-1311-abend) | parallel | wenig |
| `opt-waffen-hover` | P2 | Beim Client hebt das Inventar beim Überfahren einer Waffe mit der Maus die Items nicht hervor, die auf die Waffe wirken; beim Host schon. Lokal lösen: die native Hervorhebung aus den replizierten Inventardaten anzeigen, keine neue Nachricht. **Fertig, wenn** der Client beim Überfahren dieselben Items hervorgehoben sieht wie der Host, auf einem PC im Bildvergleich belegt. | parallel | wenig |
| `opt-gegner-spawnverzug` | P2 | Unter Wellenlast (`!wave`) erscheinen neue Gegner beim Client bis rund 8 s später als beim Host. **Fertig, wenn** ein Lesevergleich beider Instanzen (etwa `tools/spike/enemy_sync.py`) unter Wellenlast für neue Gegner höchstens 1 s Verzug beim Client misst. | parallel | mittel |
| `opt-schuss-animation` | P2 | Die Client-Figur gleitet ohne Laufanimation: beim Host starr (Tester im Live-Test 26.11., Bestätigungstest von `opt-laufanimation-client` durchgefallen), beim Client zuletzt am 13.11. gemeldet. Gegen die Geisterwaffen („Waffen übereinander“) ist #224 gemergt, auf einem PC gemessen, live nicht bestätigt. **Fertig, wenn** die Ursache des Gleitens belegt ist (auf einem PC nachgestellt oder im Log eines Live-Tests gemessen) und die Client-Figur danach bei Host und Client durchgehend mit Laufanimation läuft und keine Waffen übereinander trägt. **Einstieg** [Details](docs/OPTIONEN.md#opt-schuss-animation) | parallel | mittel |

## Verbesserungen

Neue Funktionen, Feinschliff und Release. Jede Zeile nennt ihre Abnahme („Fertig, wenn“); reicht die Zeile nicht, steht der Langtext unter der Kennung in [docs/OPTIONEN.md](docs/OPTIONEN.md).

| Kennung | Prio | Aufgabe | Bearbeitung | Spielzeit |
|---|---|---|---|---|
| `coop-inventar-konzept` | P1 | Das native geteilte Koop-Inventar ohne Mod untersuchen (lokaler Koop mit zwei Controllern auf einem PC) und daraus das Konzept für das geteilte Inventar online für zwei bis vier Spieler schreiben. Was andere Aufgaben schon gebaut oder festgelegt haben, übernimmt und prüft das Konzept. **Fertig, wenn** `docs/themen/INVENTAR_UND_HANDEL.md` Datenmodell, Wirkregeln über Bereichsgrenzen und native Andockpunkte mit Belegt/Vermutung nennt, das Konzept in `docs/` die Fragen des Architekturprinzips beantwortet und das Team es freigegeben hat. **Einstieg** [Details](docs/OPTIONEN.md#coop-inventar-konzept) | zentral | mittel |
| `coop-inventar-zwei` | P1 | Geteiltes Inventar für zwei Spieler online: ein gemeinsamer Rucksack mit einem Bereich je Spieler, samt Airdrop-Wahl, Itemsäcken, Werkbank, Lager und Rundenende. Fehlende Festlegungen (Datenmodell, wer bucht, Umschalter zwischen den Modi) trifft die Aufgabe selbst und hält sie in `docs/themen/INVENTAR_UND_HANDEL.md` fest. Vorhandenes übernimmt und prüft sie. **Fertig, wenn** auf zwei PCs ein Run von Tag 1 bis Tag 4 im geteilten Inventar ohne Absturz und ohne Desync-Befund läuft, ein Unterstützungs-Item im Bereich von Spieler A die Waffe von Spieler B bei beiden mit gleichen Werten verstärkt und ein Run bis Tag 2 mit eigenen Inventaren wie in Release 1.0 läuft. **Einstieg** [Details](docs/OPTIONEN.md#coop-inventar-zwei) | zentral | viel |
| `dev-flugschreiber-korrekturen` | P2 | Der Flugschreiber (Dev-Build, Abschnitt Flugschreiber in `docs/TESTING.md`) reicht nicht, um die Rücksprünge und Ausflüge aus `opt-kamera-ruck` einer Ursache zuzuordnen: keine harten Korrekturen, Orte aus `RelativeLocation` statt Weltposition, Blickort aus dem Kamera-Actor, `live_analyze.py` ohne Ausflüge und Unterlage, Unterlage nur als Klassenname, Eigenzeit-Spitzen bis 7,7 ms, keine Erinnerung an F9 und Client-Aufzeichnung. **Fertig, wenn** alle Punkte der [Fallakte](docs/faelle/dev-flugschreiber-korrekturen.md) erledigt sind und ein Test mit zwei Instanzen und `-NetProfile Schlecht` Korrekturen beim Dodge des Clients belegt. | zentral | wenig |
| `doku-rest-ist-zustand` | P2 | Doku unter `docs/` (ohne `archive/`, `faelle/`, `ERLEDIGT.md`, `ENTSCHEIDUNGEN.md`) und `src/Net/README.md` auf den Ist-Zustand bringen; in `docs/OFFSETS.md` die Tabellen mit RVAs alter Builds ins Archiv verschieben oder mit `tools/rva_map.py` auf `26786272` umrechnen. **Fertig, wenn** dort keine andere Build-ID als `26786272` und kein datierter Befund mehr steht (Datumsangaben nur an Nutzervorgaben) und die Grenze für `docs/OFFSETS.md` in `doc_check.py` gesunken ist. | parallel | keine |
| `game-readme-kuerzen` | P2 | `src/Game/README.md` (81 KB) aufteilen: 14 der 30 `*Patches.cpp` kommen darin nicht vor. **Fertig, wenn** die Datei unter 60 KB liegt, ihr Eintrag in `LIMITS` von `doc_check.py` entfällt und jede `*Patches.cpp` in einer README unter `src/Game` beschrieben ist. | parallel | keine |
| `ps-skripte-pruefen` | P2 | PSScriptAnalyzer für alle `*.ps1` in die CI aufnehmen, Funde beheben. **Fertig, wenn** der CI-Schritt grün ist. | parallel | keine |
| `research-archivieren` | P2 | Erledigte Ordner unter `research/spikes/` (außer `a-connect`) archivieren. **Fertig, wenn** dort nur noch Ordner liegen, auf die ein Skript unter `tools/`, die Solution oder Doku außerhalb des Archivs verweist. | parallel | keine |
| `themen-fuellen` | P2 | Die Themen-Dateien unter `docs/themen/` erklären ihr Gebiet selbst, statt auf das Archiv zu verweisen (heute rund 115 Links nach `docs/archive/`). **Fertig, wenn** keine Themen-Datei mehr auf `docs/archive/` verlinkt und `doc_check.py check` grün ist. | parallel | keine |
| `update-releasefeed` | P2 | Vertrauenswürdig prüfbare Release- und Kompatibilitätsinformationen anbieten: signierte Metadaten mit Mod-Version, unterstützten Builds, Protokollversion, Paket-Hashes und Rücknahmen; nur anbieten, nichts installieren. **Fertig, wenn** die Tests für passende und unpassende Releases, Rücknahmen, ungültige Signaturen, veraltete Antworten und Netzausfall bestehen und ungültige Antworten keine Freigabe bewirken. **Einstieg** [Details](docs/OPTIONEN.md#update-releasefeed) | zentral | keine |
| `dumper7-image-ende` | P2 | Den Fix aus `tools/dumper7/image-ende.patch` in den Fork `VitaminStack/Dumper-7` übernehmen und das Submodul darauf umstellen; der Push in den Fork braucht die Freigabe des Menschen. **Fertig, wenn** das Submodul den Fix enthält, `image-ende.patch` gelöscht ist und `Build-Dumper7.ps1` ohne Patch ein SDK für `26786272` erzeugt. **Einstieg** [Offsets](docs/OFFSETS.md#dumper-7-liest-hinter-das-image-ende-dumper7-image-ende) | parallel | wenig |
| `opt-client-takt` | P2 | Beim Client halten die Widget-Suche der Fortschritts-Anzeige (`ShowSharedProgress`, rund 12 ms) und die Objektsuche der Boss-Leiste (`BossBarAdapter::ScanObjects`, rund 10 ms) einmal pro Sekunde den Frame auf. **Fertig, wenn** im Client-Log eines ganzen Tages mit Boss keine Zeile `Takt: … hielt den Frame … auf` über 8 ms für diese beiden Abgleiche steht. | parallel | wenig |
| `werkzeuge-windows-pruefen` | P2 | `Collect-Logs.ps1` (Kurzfassung) und die Projekt-Skills auf Windows prüfen. **Fertig, wenn** `*.summary.txt` entstehen und die Skills laden. | parallel | wenig |
| `game-ordner` | P2 | `src/Game` (rund 120 Quelldateien flach) nach Fachgebiet in Unterordner teilen und `RewardPatches.cpp` (rund 3100 Zeilen) aufteilen. Verschiebt viele Dateien: in einem kurzen PR umsetzen und vor dem Ready `main` einmergen. **Fertig, wenn** jede Quelldatei in einem Themenordner liegt, `RewardPatches.cpp` in mehrere Dateien geteilt ist und die CI grün ist. | zentral | wenig |
| `update-autoupdater` | P2 | Optionales automatisches Mod-Update, nur nach ausdrücklicher Aktivierung. Fehlen die signierten Release-Metadaten noch, baut die Aufgabe den benötigten Teil selbst. Vorhandenes übernimmt und prüft sie. **Fertig, wenn** ein freigegebenes Paket getrennt geladen, gegen signierte Metadaten und Hashes geprüft und nur bei beendetem Spiel transaktional installiert wird und die Tests für Abbruch, beschädigten Download, Dateisperren, Wiederanlauf und Rückkehr bestehen. **Einstieg** [Details](docs/OPTIONEN.md#update-autoupdater) | zentral | wenig |
| `update-startpruefung` | P2 | Mod- und Spiel-Kompatibilität vor dem Laden prüfen: eine gemeinsame Quelle für Mod-Version, Protokollversion, unterstützte Builds und Datei-Hashes; Starter und `version.dll`-Loader prüfen die tatsächlich gestartete Installation. **Fertig, wenn** unbekannte oder veränderte Builds die Mod nicht laden, ein sichtbarer Hinweis Mod-Version, gefundenen und erwarteten Build und Grund nennt und Positiv-, Negativ- und Direktstarttests dokumentiert sind. **Einstieg** [Details](docs/OPTIONEN.md#update-startpruefung) | zentral | wenig |
| `spike-abloesen` | P2 | Testbefehle des Spikes (`!finish`, Godmode, `!wave`, Seed) in den Testkanal der Mod übernehmen, danach `research/spikes/a-connect` löschen und `tools/spike/` in `tools/test/` umbenennen. **Fertig, wenn** alle Testskripte ohne Spike laufen. | zentral | mittel |
| `sync-aufraeumen` | P2 | Alle Patches, Hooks und Kontrollkanal-Nachrichten durchgehen: Was deckt inzwischen native Replikation oder lokale Spiellogik ab, was synchronisiert doppelt, was ist Spike-Rest? Grundlage ist der [Client-lokal-Audit](docs/CLIENT_LOCAL_AUDIT.md). **Fertig, wenn** im Audit je Patch und Nachricht eine Entscheidung steht, die überflüssigen entfernt sind und ein Routenlauf bis Tag 4 mit Desync-Melder ohne Befund bleibt. | zentral | mittel |
| `coop-spielstand` | P2 | Der Host speichert einen Coop-Run und setzt ihn später mit demselben Client fort. **Fertig, wenn** nach Speichern, Beenden beider Spiele und erneutem Laden beim Host der Client beitritt und der Run mit gleichem Tag, gleicher Route und gleichen Inventaren weiterläuft. | parallel | viel |
| `coop-inventar-geteilt` | P2 | „Seperate new shared Inventory Logic like real coop“ für drei und vier Spieler: eigene Bereichszuordnung je Spieler-Slot, weil die nativen Typen nur P1 und P2 kennen. Gibt es das geteilte Inventar für zwei Spieler noch nicht, baut die Aufgabe die nötige Grundlage selbst. Vorhandenes übernimmt und prüft sie. **Fertig, wenn** mit drei und mit vier Spielern ein Run bis Tag 2 im geteilten Inventar ohne Absturz und ohne Desync-Befund läuft und Unterstützungs-Items über jede Bereichsgrenze wirken. **Einstieg** [Details](docs/OPTIONEN.md#coop-inventar-geteilt) | zentral | viel |
