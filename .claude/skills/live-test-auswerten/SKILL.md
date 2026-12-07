---
name: live-test-auswerten
description: Use when evaluating logs and crash reports after a play session of the coop mod, on one or two PCs.
---

# Live-Test auswerten

1. Auf jedem PC `tools/spike/Collect-Logs.ps1` ausführen. Die Zips kommen nie ins Repo (IDs, Pfade).
   `.claude/settings.json` sperrt das Lesen unter `research/local/`: auf dem eigenen PC `Collect-Logs.ps1 -OutDir "$env:TEMP\ddcoop-livetest"` aufrufen und die Zips der anderen PCs dort entpacken.
2. Zuerst `logs/*.summary.txt` lesen, dann `crashes/` und `crash-events.txt`. Volle Logs nur abschnittsweise.
3. Offene Prüfungen holen: `gh issue list --state all --label spieltest-offen`. Jeden Befund einem Issue zuordnen.
4. Bestanden: Beleg im Issue kommentieren, Label `spieltest-offen` entfernen, Fallakte `docs/faelle/<kennung>.md` per PR löschen. Teilweise: nur kommentieren. Durchgefallen: Issue wieder öffnen, Befund mit Link auf den gemergten PR kommentieren (`gh pr list --state merged --head task/<nr>-<kennung>`), Fallakte ergänzen (siehe Skill `fehler-untersuchen`).
5. Neue Funde: jeder bekommt sofort ein Issue mit `py tools/tasks.py fund <kennung> "<Titel>" "<Text mit **Fertig, wenn**>" [--problem] [--prio P1] [--spieltest]` (E-15 in `docs/ENTSCHEIDUNGEN.md`).
6. Ergebnisse: Ist-Zustand in `docs/themen/` ersetzen, nichts Datiertes anhängen, das Archiv nicht ändern. Ablauf: `docs/TESTING.md`, Abschnitt „Ergebnisse festhalten“.
