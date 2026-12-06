# loopback-wiederbeitritt-inventar: Client verliert nach `disconnect` und `open` sein erspieltes Inventar

## Reproduktion

Sitzung auf einem PC mit `-Tunnel Mod` und `DDCOOP_TEST_REJOIN_SEED=1`, Client in der Mission mit `disconnect`, dann `open 127.0.0.1:7778`.
Vorher 3 Items, danach 1 (Startinventar). Über die Lobby kommt das Inventar zurück.

## Belege

- [Belegt, Spiel] Messung aus PR 428 auf Build 26786272: vorher 3 Items, nach `disconnect` und `open` 1 Item; Lobby-Weg gibt es zurück.
- [Belegt, Code] Der Mod-Kontrollkanal bleibt bei `disconnect` und `open` verbunden, `TickRejoin` bekommt das Konto in jedem Takt.
  `Ledger::Connected` markiert darum nie `Left`, und `Ledger::Tick` nahm jedes neue Inventar ohne Trennung als Reise und übernahm das Startinventar.
- [Belegt, Code] Jede Reise legt eine neue Welt an (`SeamlessTravelToLevel` wird `servertravel`, siehe [Reise und Runde](../themen/REISE_UND_RUNDE.md)).
  Ein Wiederbeitritt in derselben Mission behält die Welt des Hosts.

## Hypothesen

- [Vermutung] Das Spiel legt innerhalb einer Welt sonst keinen neuen PlayerState für denselben Client an (etwa bei Tod oder Wiederbelebung).
  Prüfidee: im Spiel nach Tod und Wiederbelebung des Clients im Host-Log auf „neues Inventar in derselben Mission“ achten; erschiene es, gäbe es
  höchstens eine Rückgabe des gemerkten Bilds, gleiche Inhalte tauscht der Host nicht.

## Umsetzung

`Ledger::Tick` bekommt die Kennung der Host-Welt (`ObjectIdentity(CurrentWorld())`, Platz im Objekt-Array und Adresse).
Jedes Inventar merkt sich die Welt seines ersten Takts, auch nach einer Rückgabe (`Done`).
Neues Inventar in derselben Welt ohne beobachtete Trennung gilt als Wiederbeitritt: Rückgabe wie nach einer Trennung, und die Sperre für ein offenes
Angebot zählt ab diesem Takt.
Neues Inventar in einer anderen oder unbekannten Welt bleibt Reise oder neuer Tag, keine Rückgabe.
Ein altes Inventar, das nach der Reise noch kurz unter der neuen Welt lesbar ist, ändert seine Welt nicht.
Belegt in `tests/GameTests/RejoinPolicyTests.cpp` (Fälle `loopback-wiederbeitritt-inventar`).

## Nächster Schritt

Spieltest: Reproduktion oben, danach eine Reise in den nächsten Tag ohne Trennung; erwartet Rückgabe im ersten Fall, keine im zweiten.

## Abnahme

Der Client bekommt nach `disconnect` und `open` in derselben Host-Mission sein gemerktes Inventar zurück, eine Reise in den nächsten Tag löst weiterhin
keine Rückgabe aus.
