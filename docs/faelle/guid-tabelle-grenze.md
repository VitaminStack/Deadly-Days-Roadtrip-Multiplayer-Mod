# guid-tabelle-grenze: Ab 65536 Plätzen in der NetGUID-Tabelle ruhen die Abgleiche über NetGUIDs

## Reproduktion

Zu zweit rund 50 Minuten mit vielen Gegnern spielen (Live-Test 01.12.2026 abends, Tag 6, Bedrohung rund 80).
Kurzer Weg auf einem PC: Sitzung mit `DDCOOP_TEST_GUID_SLOT_LIMIT=<n>` unter der aktuellen Tabellengröße starten, `DDCOOP_TEST_GUID_TIMING=1` schreibt die Größe ins Log.
Von außen nur lesend: `py tools/spike/guidcache.py <pid>`.

## Belege

- [Belegt, Code] `ReadNetworkObjects` gab bei `Num > 65536` nichts zurück. Daran hingen `NetworkGuidFor`, `ReadProgressContext`, `TickProgress`, `TickDesync`, Airdrop-Kisten, Schadenszahlen, Warnanzeigen und Nachladesound.
- [Belegt, Messung im laufenden Client] ObjectLookup Num 91563, drei Minuten später 97340, Max 117504. Eine Reise setzt die Tabelle nicht zurück.
- [Belegt, Client-Log] Ab Minute 50 keine Zeile `XP-Anzeige` und keine `Airdrop-Anzeige` mehr, `Desync: waiting for control channel/mission world` dauerhaft.
- [Belegt, Host-Log] Rund 45 s vor dem Client: `Schadenszahlen Host … übergeben 30727` bleibt stehen, während `Handler` weiter steigt; `Waffensound: Nachladen beim Host … ohne NetGUID` steigt von 0 auf 514; Desync-Melder wartet dauerhaft.
- [Belegt, Client-Log] `Takt: Sync-Fortschritt hielt den Frame` von Anfang an rund 9 ms, gegen Ende 16 ms. Die Zahl der Zeilen wächst nicht, das Log begrenzt sie auf eine je 5 s.
- [Belegt, Messung auf `26786272`] Kopf der Tabelle: NumBits gleich Num, gesetzte Belegungsbits gleich Num minus NumFreeIndices.

## Hypothesen

- [Vermutung] Der Sockel von rund 9 ms in `Sync-Fortschritt` kommt aus der Suche nach HUD-Widgets über das ganze Objekt-Array (`ShowSharedProgress`, einmal je Sekunde), nicht aus der Tabelle. Prüfidee: Messzeile `GUID-Tabelle:` gegen die Warnungen halten.
- [Vermutung] Die Tabelle des Hosts war beim Ausfall über 65536. Nicht gemessen; die Zähler des Host-Logs passen dazu.

## Nächster Schritt

Auf einem PC mit zwei Instanzen den Ausfall mit dem Stand vor der Korrektur nachstellen, dann mit der Korrektur Level, Airdrop-Kisten, Schadenszahlen und Desync-Melder bei Host und Client belegen und die Dauer je Lesung gegen die Tabellengröße messen.

## Abnahme

Bei einer Tabelle über 65536 Plätzen laufen Level und Fortschritt, Airdrop-Kisten, Schadenszahlen und Desync-Melder beim Client weiter, die Logs beider Seiten belegen es, und die Dauer je Lesung wächst nicht mit der Tabellengröße.
