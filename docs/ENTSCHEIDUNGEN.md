# Entscheidungen

Verbindliche Vorgaben des Menschen, je eine Kennung. Andere Dokumente verweisen mit `E-<nn>` hierher, statt die Entscheidung zu wiederholen.
Eine neue Entscheidung bekommt die nächste freie Nummer; ersetzt sie eine ältere, steht dort „ersetzt durch“.

## E-01: Lokal zuerst, minimal synchronisieren

- **Datum:** 05.11.2026, projektweit.
- **Entscheidung:** Möglichst viel vorhandene Logik und Darstellung lokal beim Client ausführen und nur das für Multiplayer notwendige Minimum zwischen Host und Clients teilen. Pro gemeinsamem Zustand genau eine Autorität.
- **Folge:** Regeln in [ARCHITECTURE.md](ARCHITECTURE.md#projektweite-nutzervorgabe-vom-05112026), Fundstellen im [Client-lokal-Audit](CLIENT_LOCAL_AUDIT.md).

## E-02: Meta-Fortschritt des Hosts gilt

- **Datum:** 06.11.2026.
- **Entscheidung:** Für den gemeinsamen Run gilt der Meta-Stand des Hosts, nicht der des Clients.
- **Folge:** [Sync-Bedarf](SYNC_REQUIREMENTS.md).

## E-03: Itemsack zählt wie Airdrop für alle

- **Datum:** 06.11.2026.
- **Entscheidung:** Ein Itemsack gibt jedem Spieler Items wie ein Airdrop.
- **Folge:** Itemsack-Vergabe beim Host für alle Spieler (`src/Game/PatchPolicy.h`, `src/Game/InventoryPatches.cpp`).

## E-04: Wiederverbinden und Weekly-Sperre sind optional

- **Datum:** 09.11.2026.
- **Entscheidung:** `reconnect` und `weekly-sperre` sind keine Voraussetzung für den Run oder den Release.
- **Folge:** Beide stehen als [Issues](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues).

## E-05: Einzelne Optionen vorgezogen

- **Datum:** 11.11.2026.
- **Entscheidung:** Mehrere `opt-*`-Aufgaben warten nicht auf `integration-run` und werden auf einem PC getestet.
- **Folge:** Ersetzt durch E-09: Optionen warten, bis Phase 0 bis 5 erledigt sind.

## E-06: Abschluss mit Ein-PC-Beleg

- **Datum:** 13.11.2026.
- **Entscheidung:** Eine Aufgabe darf mit Beleg auf einem PC (zwei Instanzen) abgeschlossen werden; die Prüfung zu zweit hält dann das Label `spieltest-offen` fest.
- **Folge:** Label [`spieltest-offen`](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues?q=is%3Aissue+label%3Aspieltest-offen), nur Info nach E-12.

## E-07: Nur der neueste Spiel-Build

- **Datum:** 21.11.2026.
- **Entscheidung:** Die Mod unterstützt nur den neuesten Spiel-Build, derzeit `26786272`. Ältere Builds werden entfernt.
- **Folge:** Adressen in `src/Game/AddressMap.h`, alte Werte im [Archiv](archive/OFFSETS-ALTE-BUILDS.md).

## E-08: Weniger neue Aufgaben

- **Datum:** 21.11.2026.
- **Entscheidung:** Neue Kennungen nur für Funde, die den Run zu zweit verhindern (P0/P1), oder auf Anweisung. Funde mit derselben Ursache im selben PR beheben.
- **Folge:** Ersetzt durch E-14: Funde werden mitbehoben statt nur in der PR-Beschreibung genannt.

## E-09: Erst spielbar

- **Datum:** nicht festgehalten, gültig seit spätestens 21.11.2026.
- **Entscheidung:** Vorrang hat, dass zwei Spieler einen Run durchspielen können. Optionale Aufgaben warten, bis Phase 0 bis 5 erledigt sind.
- **Folge:** Ersetzt durch E-13: Alle Phasen sind abgeschlossen, es gibt keine zurückgestellten Aufgaben mehr.

## E-10: Release 1.0

- **Datum:** 24.11.2026, ersetzt die Festlegung „Mod-Version 1.0“ vom 17.11.2026.
- **Entscheidung:** Der Stand gilt als spielbar und erscheint als Release 1.0; `integration-run` ist erledigt.
- **Folge:** [Roadmap](ROADMAP.md#stand).

## E-11: Projekt aufräumen

- **Datum:** 24.11.2026.
- **Entscheidung:** Doku auf den Ist-Zustand reduzieren, Geschichte ins Archiv, Aufgabenprozess verschlanken (`projekt-aufraeumen`).
- **Folge:** [Prozess](PROZESS.md#regeln-für-doku-und-abschluss), Archiv unter `docs/archive/`.

## E-12: Bestätigungstests sind nur Info

- **Datum:** 24.11.2026.
- **Entscheidung:** Ausstehende Bestätigungstests halten nur fest, was noch zu prüfen ist. Sie verhindern keine andere Arbeit und haben keine Obergrenze.
- **Folge:** Die Aufgabe gilt als erledigt; der offene Test steht als Label [`spieltest-offen`](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues?q=is%3Aissue+label%3Aspieltest-offen) am geschlossenen Issue. Ersetzt die Obergrenze aus `projekt-aufraeumen`.
- **Ergänzung vom 27.11.2026:** Was fertig ist, ist fertig und dient nur noch als Info für später. Erledigtes blockiert und reserviert nichts und erzeugt keine Arbeit, auch mit ausstehendem Bestätigungstest oder gemergtem Teil-PR.

## E-13: Phasen abgeschlossen, flache Aufgabenliste

- **Datum:** 24.11.2026.
- **Entscheidung:** Alle Projektphasen gelten als abgeschlossen, der Fortschritt im README ist voll. `TODO.md` listet künftig nur Probleme und Verbesserungen; Aufgaben hängen nicht mehr voneinander ab (keine Spalte „Braucht“).
- **Folge:** `task_status.py check` lehnt offene Aufgaben in Phasen ab; die Spalte „Braucht“, blockierte und zurückgestellte Aufgaben kennen die Werkzeuge nicht mehr. Ersetzt E-09.
- **Ergänzung vom 27.11.2026:** Keine Aufgabe verlangt oder erzwingt eine andere. Fehlt eine Struktur, die Aufgabe X bauen sollte und Aufgabe Y braucht, baut Y sie selbst; X prüft das Gebaute später höchstens. So lässt sich jede Aufgabe für sich bearbeiten und abschließen.

## E-14: Funde sofort mitbeheben

- **Ergänzt** durch [E-15](#e-15-aufgaben-als-issues-funde-als-issue): Was nicht auf dem Branch landen kann, wird ein Issue.
- **Datum:** 30.11.2026, Anweisung des Nutzers.
- **Entscheidung:** Fehler, die beim Arbeiten auffallen, behebt der Agent sofort auf dem Branch, auf dem er arbeitet, auch wenn sie eine andere Ursache haben oder zu einer anderen offenen Aufgabe gehören. Neue Kennungen in `TODO.md` legt er nur auf Anweisung des Nutzers an.
- **Folge:** Ersetzt E-08. Die PR-Beschreibung nennt jeden mitbehobenen Fund; eine offene Zeile mit demselben Fehler wird mit erledigt.

## E-15: Aufgaben als Issues, Funde als Issue

- **Datum:** 03.12.2026, Anweisung des Nutzers.
- **Entscheidung:** Offene Aufgaben sind GitHub Issues statt Zeilen in `TODO.md`; der Branch `task/<nr>-<kennung>` nennt das Issue, und ein Workflow schließt es beim Merge. Das Label `spieltest-offen` hält fest, was im Spiel noch zu bestätigen ist. Funde behebt der Agent weiter sofort auf dem eigenen Branch (E-14); kann der Fix dort nicht landen, legt er sofort selbst ein Issue mit Label `fund` an, ohne Anweisung.
- **Folge:** Übernimmt E-14 und ersetzt dessen Regel „neue Kennungen nur auf Anweisung“. `TODO.md`, `task_status.py`, `tasks.py done` und `tasks.py tests` entfallen; `docs/ERLEDIGT.md` bleibt als Geschichte bis zum 03.12.2026 stehen. Ablauf: [Prozess](PROZESS.md#funde).
