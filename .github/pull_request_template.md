## Was ändert sich?

<!-- Ein bis drei Sätze. Der Branch task/<nr>-<kennung> schließt Issue <nr> beim Merge. Funde und Reste: eigene Issues, hier verlinken. -->

## Wie wurde getestet?

- Spiel-Build:
- Aufbau: <!-- nur gebaut / ein PC / zwei PCs / über Internet -->
- Ergebnis:

## Checkliste

- [ ] Solution baut in `Debug|x64` und `Release|x64`, CI ist grün
- [ ] Tests ergänzt, falls Code ohne SDK-Abhängigkeit geändert wurde
- [ ] SDK-Zugriffe nur in `src/Game`
- [ ] Protokollversion erhöht, falls das Netzwerkprotokoll geändert wurde
- [ ] Keine Spieldateien, SDK-Dateien oder persönlichen Pfade enthalten
- [ ] Ist-Zustand in `docs/themen/` angepasst (ersetzt, nicht angehängt), Befunde stehen in dieser Beschreibung oder der Fallakte
- [ ] Funde mitbehoben (andere ganz erledigte Issues mit `Closes #<nr>`) oder als Issue angelegt (`py tools/tasks.py fund`); fehlt der Spieltest, trägt das Issue `spieltest-offen`
