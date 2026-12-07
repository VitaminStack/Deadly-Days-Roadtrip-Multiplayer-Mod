---
name: fehler-untersuchen
description: Use when investigating a crash or wrong behaviour of a task in this coop mod (a GitHub issue whose title starts with its Kennung), before proposing a fix.
---

# Fehler untersuchen

1. `py tools/tasks.py show <nr|kennung>` lesen. Fallakte `docs/faelle/<kennung>.md` öffnen; fehlt sie, nach der Vorlage in `docs/PROZESS.md` (Abschnitt „Fallakten“) anlegen.
   Wieder geöffnetes Issue (Spieltest durchgefallen): zuerst den gemergten PR lesen, `gh pr list --state merged --head task/<nr>-<kennung>`, dann `gh pr view <pr>` und `gh pr diff <pr>`.
   Dessen Ursache gilt nur noch als `[Vermutung]`, der Befund aus dem Issue-Kommentar widerlegt oder bestätigt sie; die Vermutungen und Risiken aus der PR-Beschreibung als Hypothesen in die Fallakte.
2. Ist-Zustand nur aus der Themen-Datei laut `docs/KONTEXT.md` und dem Code nehmen. Das Archiv `docs/archive/` nur per `grep -n` für die Anker, die die Fallakte nennt.
3. Logs zuerst als Kurzfassung: `py tools/log_summary.py <log>` (oder die `*.summary.txt` aus `Collect-Logs.ps1`, abgelegt mit `-OutDir` außerhalb von `research/local/`, siehe Skill `live-test-auswerten`). Das volle Log nur abschnittsweise.
4. Jede Aussage in der Fallakte markieren: `[Belegt]` mit Logauszug oder Messung auf Build `26786272`, `[Vermutung]` mit Prüfidee, `[Widerlegt]` wenn geprüft und falsch.
5. Erst die Ursache belegen, dann ändern. Der Fix beginnt mit einem fehlschlagenden Test der zuständigen Policy in `tests/GameTests` oder des States in `tests/NetTests`.
   Ein behobener Absturz bekommt immer einen Regressionstest oder ein festes Szenario für `tools/spike/Run-Route.ps1`.
6. Nach jedem Schritt „Nächster Schritt“ in der Fallakte ersetzen, nicht anhängen.
7. Abnahme erfüllt: Themen-Datei auf den neuen Ist-Zustand bringen, Fallakte löschen, Messungen in die PR-Beschreibung. Der Merge schließt das Issue.
   Fehlt nur noch die Prüfung zu zweit oder im Spiel: Label `spieltest-offen` am Issue lassen oder setzen (`gh issue edit <nr> --add-label spieltest-offen`).
   Die Fallakte bleibt dann bis zum bestandenen Spieltest stehen; ihr Abschnitt „Abnahme“ nennt das Prüfszenario.
8. Andere Fehler, die dabei auffallen: auf dem Branch mitbeheben; geht das nicht, `py tools/tasks.py fund ...` (siehe `docs/PROZESS.md`, Abschnitt „Funde“).
