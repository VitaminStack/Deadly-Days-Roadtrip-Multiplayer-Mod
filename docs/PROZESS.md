# Arbeitsprozess

Ablauf einer Aufgabe bis zum Merge. Befehle: [tools/README.md](../tools/README.md#taskspy).

## Fokus

Abschließen statt erweitern: Die Liste soll kleiner werden.

- Aufgaben sind [GitHub Issues](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues), der Titel beginnt mit der Kennung: `<kennung>: <Symptom oder Ziel>`. Der Text nennt die Abnahme („**Fertig, wenn**“).
- Labels: `problem` oder `verbesserung`, `P0` bis `P2`, `zentral` für gemeinsame Schnittstellen, `spieltest-offen` und `fund`.
- `py tools/tasks.py list` zeigt die offenen Issues in Bearbeitungsreihenfolge: nach Prio, Probleme vor Verbesserungen, ohne Spieltest vor mit, parallel vor zentral. Die oberste freie Zeile ist die nächste sinnvolle Aufgabe.
- Aufgaben hängen nicht voneinander ab: Was eine Aufgabe braucht, baut sie selbst.

## Funde

Was beim Arbeiten auffällt, geht nie verloren ([E-15](ENTSCHEIDUNGEN.md#e-15-aufgaben-als-issues-funde-als-issue)):

- Standard: sofort auf dem eigenen Branch mitbeheben, auch mit anderer Ursache, und in der PR-Beschreibung nennen. Erledigt der PR damit ein anderes offenes Issue ganz, steht `Closes #<nr>` in der PR-Beschreibung.
- `Spike.h`, `Main.cpp`, die öffentlichen Schnittstellen in `src/Core` und `src/Net` und das Protokoll ändert nur eine Aufgabe, die dafür da ist. Ein Fund dort wird ein Issue mit `--zentral`.
- Kann der Fix nicht auf dem Branch landen (zu groß, anderes Thema mit eigenem Spieltest, zentrale Datei), sofort selbst ein Issue anlegen, ohne Rückfrage: `py tools/tasks.py fund <kennung> "<Titel>" "<Text mit **Fertig, wenn**>" [--problem] [--prio P1] [--spieltest] [--zentral]`.

## Nicht erneut machen

- Belegt: klassische Replikation statt Iris; Verbindung, Spawn, Bewegung und Schießen laufen mit den [Patches](../research/spikes/a-connect/README.md#patches).
- Belegt: Run bis Tag 13 mit Biomwechseln, Pause ab Tag 2 und Client-Figur am Bus, siehe [Busplatz](archive/GAME_ANALYSIS.md#pausierte-welt-und-busplatz-testumgebung).
- Analysiert: Coop-Ablauf, Karten, Gegner-Pooling, Kamera, Pausen, siehe [Spielanalyse](themen/README.md) und [Sync-Bedarf](SYNC_REQUIREMENTS.md).
- Hilft nicht: Einzelprüfungen in den Inventar-Schleifen, höhere `NetPriority` des `GameState`, `OnRep_Slots` zurückhalten.
- Hilft nicht: Klassen pinnen oder Zeitstempel zurücksetzen ([guidcache](archive/GAME_ANALYSIS.md#abschluss-und-akzeptierter-testumfang-guidcache)), `servertravel` statt Routenlauf.

## Vor dem Start

1. `py tools/tasks.py show <nr|kennung>` lesen. Nur `frei` nehmen.
2. `py tools/tasks.py claim <nr|kennung> <name>` legt Worktree `.worktrees/<kennung>`, Branch `task/<nr>-<kennung>` und Draft-PR an. Lehnt es ab, eine andere wählen.

Nie von Hand reservieren, nur im eigenen Worktree arbeiten. Aufgeben: `py tools/tasks.py release <nr|kennung>`.

## Beim Arbeiten

- Es gelten die harten Regeln aus [CLAUDE.md](../CLAUDE.md#harte-regeln), für Spieltests zusätzlich [Spielzeit sparen](TESTING.md#spielzeit-sparen).
- Im Spike nur die Datei des eigenen Themas ändern, siehe [Spike-README](../research/spikes/a-connect/README.md#dateien).
- Ist `ModVersion` auf `main` seit dem Abzweig gestiegen, vor dem Merge darüber erhöhen.
- Breite Suchen macht ein Explore-Subagent.
- Bei seltsamem Laden zuerst `Run-Route.ps1` und `check_round.py` prüfen.
- Skills unter `.claude/skills/`: `fehler-untersuchen`, `live-test-auswerten`, `patch-anlegen`.

## Abschluss

1. Ergebnis und Testgrenzen in der PR-Beschreibung festhalten, auch gescheiterte Versuche, siehe [Ergebnisse festhalten](TESTING.md#ergebnisse-festhalten).
2. `py tools/doc_check.py check` und `py -B -m unittest discover -s tests` müssen bestehen.
3. Bleibt ein Rest, dafür ein neues Issue anlegen (siehe [Funde](#funde)) und es in der PR-Beschreibung nennen. Das eigene Issue schließt der Merge trotzdem.
4. Vor „Ready for review“ `main` einmergen. Den Draft-PR fertigstellen, keinen zweiten öffnen: Titel, Beschreibung mit Testweg, dann `gh pr ready`.
5. Gemergt wird nur auf ausdrückliches Wort des Menschen. Die Reihenfolge schlägt `py tools/tasks.py merge-plan` vor. Danach räumt `py tools/tasks.py cleanup` auf.

Abhaken muss niemand: Der Merge eines PRs von `task/<nr>-<kennung>` schließt Issue `<nr>` über den Workflow `aufgabe-schliessen.yml`.

## Spieltests

Ist eine Abnahme nur auf einem PC oder gar nicht im Spiel belegt, trägt das Issue das Label `spieltest-offen`. Es bleibt nach dem Merge am geschlossenen Issue stehen, gemergt und im Spiel bestätigt sind damit getrennt ([E-12](ENTSCHEIDUNGEN.md#e-12-bestätigungstests-sind-nur-info)).
Wer live spielt, holt die offenen Prüfungen mit `gh issue list --state closed --label spieltest-offen`. Bestanden: Label entfernen. Durchgefallen: Issue wieder öffnen und den Befund mit Link auf den gemergten PR kommentieren.
Wer ein wieder geöffnetes Issue bearbeitet, liest zuerst diesen PR (Beschreibung und Diff); dessen Ursache gilt dann nur als Vermutung.

## Fallakten

Ein offener Fehler hat eine Fallakte `docs/faelle/<kennung>.md`, höchstens 15 000 Bytes. Mit der Abnahme wird sie gelöscht; trägt das Issue `spieltest-offen`, erst nach dem bestandenen Spieltest.

```markdown
# <kennung>: <Symptom in einem Satz>

## Reproduktion
## Belege            (nur [Belegt] mit Log-Auszug oder Messung, Build 26786272)
## Hypothesen        (je Zeile [Vermutung] oder [Widerlegt], mit Prüfidee)
## Nächster Schritt
## Abnahme
```

Ein Issue-Text nennt Ziel, Abnahme und Einstieg: `<Ziel>. **Fertig, wenn** <prüfbarer Satz>. **Einstieg** [Fallakte](docs/faelle/<kennung>.md)`.

## Regeln für Doku und Abschluss

- Doku beschreibt den Ist-Zustand auf dem unterstützten Build: ersetzen statt anhängen, keine datierten Befundabschnitte.
- Befunde und Messungen gehören in die PR-Beschreibung und die Fallakte, nicht in Themen-Doku oder das Archiv.
- Jeder behobene Absturz bekommt einen Unit-Test der zuständigen Policy oder ein Szenario für `Run-Route.ps1`.
- Ein Satz pro Zeile, keine Zeile über 400 Zeichen.
- Bei jedem Release wandert `docs/ERLEDIGT.md` als `docs/archive/ERLEDIGT-<version>.md` ins Archiv; die neue Datei behält nur die Bestätigungstests.
