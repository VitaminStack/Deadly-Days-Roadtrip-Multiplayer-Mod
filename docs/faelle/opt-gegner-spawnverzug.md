# opt-gegner-spawnverzug: Unter Last erscheinen und bewegen sich Gegner beim Client stark verspätet

## Reproduktion

Ein PC: `Start-Session.ps1 -Mod -Tunnel Lobby -Godmode -RealSave`, Run über `Run-Route.ps1 -Days 1 -StayLast -Godmode`, spielen bis
etwa 300 Gegner im Level sind.
Gelesen wird nur (Skripte im Scratchpad, nicht im Repo): Gegner und Projektile aus `ULevel::Actors` (`+0xA0`), je Actor wie oft sich
`ReplicatedMovement.Location` (`AActor+0xD0`, darin `+0x30`) ändert, auf beiden Seiten.

Meldung des Menschen am 30.11.2026 mit Bild beider Fenster: bei sehr vielen Gegnern „massiv Desync“, Gegner und Treffertexte stehen
beim Client an ganz anderen Stellen als beim Host.

## Belege

- [Belegt, ein PC, 30.11.2026] Netzwerte auf beiden Seiten gleich, Unreal-Standard: `UNetDriver` `NetServerMaxTickRate` 30,
  `MaxNetTickRate` 120, `MaxInternetClientRate` 100000, `MaxClientRate` 100000; Verbindung `CurrentNetSpeed` 100000 B/s
  (Offsets in `docs/OFFSETS.md`, Zeilen `UNetDriver` und `UPlayer`).
- [Belegt, ebenda] Alle 301 Gegner (`BP_StandardEnemy_C`, `BP_BloaterEnemy_C` usw.): `NetUpdateFrequency` 100,
  `MinNetUpdateFrequency` 2, `NetPriority` 3 (gleich den Spielerfiguren), `NetCullDistanceSquared` = 15000², `bReplicateMovement` an.
- [Belegt, ebenda] Bei 301 Gegnern und 100000 B/s ändert der Host `ReplicatedMovement` der Gegner etwa 4350-mal je Sekunde
  (Median 14,5 je Gegner), der Projektile etwa 2300-mal. Beim Client kommen für Gegner etwa 95 je Sekunde an (Median 0,25 je Gegner,
  kein Gegner über 1), für Projektile etwa 7. Ein Gegner bekommt beim Client also nur alle 4 bis 5 Sekunden einen neuen Ort.
- [Belegt, ebenda] Testweise zur Laufzeit beim Host `MaxClientRate`, `MaxInternetClientRate` und `CurrentNetSpeed` der
  Client-Verbindung auf 1000000 gesetzt (direkter Speicherschreibzugriff, nur Diagnose): beim Client nun etwa 2740 Gegner-Updates
  je Sekunde (Median 9 je Gegner) und etwa 690 Projektil-Updates.
- [Belegt, ebenda] Auf einem PC läuft die Verbindung als `IpConnection` direkt, ohne Steam-Tunnel; dort bremst allein die Netzrate.

## Hypothesen

- [Vermutung] Ursache auch des Spawnverzugs (bis rund 8 s bei `!wave`): Die Verbindung ist mit 100000 B/s gesättigt, der Host
  verteilt die Plätze nach Priorität, neue Gegner warten wie alle anderen. Prüfidee: `tools/spike/enemy_sync.py` unter Wellenlast
  mit und ohne angehobene Rate.
- [Vermutung] Über zwei PCs begrenzt zusätzlich der Steam-Tunnel (`src/Net/SteamSockets.cpp`): Er setzt nur
  `StatusChangedCallback` und `IpAllowWithoutAuth`, keine Senderate. Steam Networking Sockets drosselt dann nach seinen eigenen
  Vorgaben (`k_ESteamNetworkingConfig_SendRateMin`/`SendRateMax`, `SendBufferSize`). Prüfidee: Werte beim Öffnen setzen und auf
  zwei PCs messen, ob Pakete verworfen werden (`tools/spike/tunnel_report.py`).
- [Vermutung] Die Spielerfiguren konkurrieren mit gleicher Priorität 3 mit 300 Gegnern; das verschlechtert unter Last auch ihre
  Ortsupdates (siehe `opt-schuss-animation`, Laufanimation). Prüfidee: Priorität der Figuren beim Host anheben.

## Lösungsansatz

Lokal zuerst, nur native Replikation, keine neue Nachricht, keine `ModVersion`:
1. Host: je Sekunde `MaxClientRate` und `MaxInternetClientRate` des `UNetDriver` sowie `CurrentNetSpeed` jeder Client-Verbindung auf
   einen festen Wert (Ausgang 1000000 B/s) setzen, Entscheidung als Policy mit doctest. Feste Offsets nur in `Offsets.h`,
   geprüft in `SdkChecks.cpp`, soweit das SDK sie kennt.
2. Steam-Tunnel: Senderate und Sendepuffer beim Öffnen der Verbindung passend zur Netzrate setzen.
3. Falls die Rate allein nicht reicht: `NetUpdateFrequency` der Gegner senken (etwa 20) und `NetPriority` der Spielerfiguren über
   die der Gegner heben, beides nur beim Host.
4. Messen: Gegner-Updates je Sekunde beim Client unter Last, Spawnverzug mit `enemy_sync.py`, Bildrate des Hosts; dann zwei PCs.

## Nächster Schritt

Schritt 1 umsetzen und auf einem PC bei etwa 300 Gegnern messen. Davor den Gesamtdurchsatz beim Host bestimmen (gesendete Bytes je
Sekunde), damit der Zielwert nicht über eine übliche Heimleitung geht.

## Abnahme

Ein Lesevergleich beider Instanzen (etwa `tools/spike/enemy_sync.py`) misst unter Wellenlast für neue Gegner höchstens 1 s Verzug
beim Client. Bei etwa 300 Gegnern bekommt jeder Gegner beim Client im Median mindestens 5 Ortsupdates je Sekunde, auch auf zwei PCs.
