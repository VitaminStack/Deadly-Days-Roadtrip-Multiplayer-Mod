# wiedereintritt-airdrop-pause: Wiedereinstieg, während der Host in einer Airdrop-Auswahl steht, hängt oder verklemmt

## Reproduktion

Ein PC, zwei Instanzen, ohne echte Eingaben: `Start-Session.ps1 -Mod -Tunnel Lobby -NetProfile Internet -Godmode -Map /Game/Maps/DDDynamic_Map -Brief`.
Beim Host `Send-SpikeCommand <host-pid> '!cheats'`, dann `Send-GameConsole <host-pid> 'DD_OpenAirdrop 1'`: Die Auswahl öffnet sich bei beiden,
die Weltzeit steht (Zeitfaktor 0,0001, Pauser gesetzt, `pause_state.py`). Dann im selben Client-Prozess mehrmals
`Invoke-OverlayAction <client-pid> Leave` und `Join-HostLobby <host-pid> <client-pid>` (`tools/spike/Common.ps1`), je 60 s auf
`Get-NetState <client-pid>` mit 2 Spielern warten. Die Auswahl des Hosts lässt sich ohne echte Eingabe nicht abschließen: `!shop choose`,
`!shop place` und `!shop confirm` laufen, das Panel übernimmt es nicht. Bestätigen geht danach über den Testkanal (`ui press 705 418`).

## Belege

- [Belegt, Spiel] Auf `main` (`53a53fd`, 01.12.2026) hing schon der erste Wiedereinstieg nach dem Einfrieren (1 von 1): Client-Log
  `Welt: DDDynamic_Map, Client, 0 Spieler` und `HUD: zurückgehalten, bis der GameState da ist`, über 60 s.
- [Belegt, Spiel] Mit dem Stand von PR #353: erster Wiedereinstieg nach dem Einfrieren 0 von 2 hängend, die späteren unter derselben Sperre
  3 von 4 hängend (zwei Sitzungen).
- [Belegt, Spiel] Beim hängenden Client hat der Host PlayerState und Figur (`Spieler=2`, jede Sekunde `Charakterwahl: … angewendet
  (Änderung)` aus der Schleife über Client-Figuren), aber die Rucksack-Anfrage des Clients kommt nie an. Der Host schickt in der Sperre nur
  rund 90 B/s (Spike-Log `Last:`), sonst bis über 100 KB/s.
- [Belegt, Spiel] Ein frisch gestarteter Client-Prozess (`Restart-Instance.ps1`) kam während der Sperre in 16 s mit 2 Spielern herein.
- [Belegt, Spiel] Auch ein frischer Prozess kann hängen (02.12.2026, `coop-schwierigkeit`, drei Instanzen mit `-Clients 2 -Godmode`):
  Ein Remote-Spieler öffnete eine Airdrop-Kiste (`Airdrop-Auswahl: Kiste vom Remote-Spieler geöffnet`, Pause ab dem Öffnen), 4 s danach
  wurde sein Client hart beendet (`Test-ClientKill.ps1 -AnyWorld`). Der neu gestartete Client (`Restart-Instance.ps1`) stand über 120 s
  bei `Welt: DDDynamic_Map, Client, 0 Spieler`, der Host zeigte `Spieler=3 Pause=ja Zeitanfragen=1`. Die offene Auswahl gehörte dem
  getrennten Spieler, niemand konnte sie abschließen.
- [Belegt, Spiel] `slomo 1` beim Host (Zeitfaktor 1, Pauser bleibt) holte einen hängenden Client auf `main` nicht herein.
- [Belegt, Spiel] Verklemmung auf `main`: Bestätigt der Host, wartet er auf den hängenden Client (`Bestätigen: Host bereit, wartet auf
  1 Client(s)`), der nie wählen kann. Die Pause endete in über 6 min nicht. `SeatedClients` in `src/Game/RewardPatches.cpp` zählt jeden
  Peer mit Controller, und den hat der Host für den Wiedereinsteiger sofort.
- [Belegt, Spiel] Mit dem Vorschlag unten (nicht im Code) und einem echten Zug im Panel des Hosts: `Airdrop-Auswahl: Client verbindet
  während Sitzung 1, Host wartet nicht auf seine Wahl`, nach dem Bestätigen `Sitzung 1 beendet (Host hat bestätigt)` und `Pause: Weltzeit
  läuft`. Der hängende Client stürzte rund 10 s danach ab: Lesen `0x210` bei `0x5b223c8`, Stack `5b223c8 1527c28 160c55b 99cda 25f068f`.
- [Belegt, Spiel] Ein Client-Absturz beim Verlassen, während beim Client die Auswahl offen war (1 von 3): Lesen `0x30`, Stack
  `12c7517 12c753d 12df24b 5878973`.
- [Belegt] Früher schon gesehen: Nebenbefund in [client-buspfeil](client-buspfeil.md#nebenbefund) (Host pausiert durch offenes Inventar).

## Hypothesen

- [Widerlegt] Allein der Zeitfaktor hält die Replikation an jeden neuen Client an: Ein frischer Prozess kam während der Sperre herein.
- [Vermutung] Der Client trägt aus seiner Sitzung davor einen Zustand mit, der in der Pause nicht aufgelöst wird (etwa eine offene
  Auswahl oder Zeitanfrage). Prüfidee: Client-Logs der hängenden Versuche mit dem gelungenen vergleichen, `pause_state.py` beim Client
  im Hauptmenü vor dem Beitritt.
- [Vermutung] Der Absturz nach dem Ende der Pause kommt aus der nachgeholten Replikation in einen Client ohne GameState. Prüfidee:
  `0x5b223c8` einer UFunction zuordnen (Exec-Thunks im laufenden Spiel suchen) und mit `DDCOOP_TRACE_INVENTORY=1` wiederholen.

## Umsetzung

- [Belegt, Code] Gegen die Verklemmung: Der Host merkt sich je Client-Peer die Auswahl, die beim Verbinden offen war
  (`SessionAtConnect`), und lässt ihn in genau dieser Auswahl nicht sitzen (`SeatInChoice` in `src/Game/AirdropPolicy.h`, Tests in
  `tests/GameTests/AirdropTests.cpp`). `SeatedClients` in `src/Game/RewardPatches.cpp` nutzt die Regel, damit auch `MissingPicks`, das
  Nachholen des zurückgehaltenen Bestätigens und `HostWaiting`. Host-Log: `Airdrop-Auswahl: Client verbindet während Sitzung …, Host
  wartet nicht auf seine Wahl`. Ein Wiedereintritt ist immer ein neuer Peer, weil der Peer ein Zähler je Verbindung ist.
- Nicht im Spiel gelaufen (keine Spielsitzungen seit 02.12.2026).

## Nächster Schritt

Im Spiel prüfen (Reproduktion oben, mehrere Wiedereinstiege): Der Host bestätigt, die Pause endet, kein `wartet auf 1 Client(s)` für den
Wiedereinsteiger. Danach die zwei offenen Punkte eingrenzen: warum der Wiedereinsteiger in der Pause bei `0 Spieler` hängt, und der
Client-Absturz nach dem Ende der Pause (`0x5b223c8`).

## Abnahme

Tritt der Client wieder bei, während der Host in einer Airdrop- oder Level-up-Auswahl steht, kommt er spätestens nach dem Ende der
Auswahl in die Welt, ohne Absturz, und der Host verklemmt nicht. Belegt auf einem PC mit zwei Instanzen über mehrere Wiedereinstiege.
