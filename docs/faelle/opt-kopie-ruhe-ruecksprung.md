# opt-kopie-ruhe-ruecksprung: Stehende Client-Figur springt beim Host alle ~24 s um 110 bis 215 Einheiten

## Reproduktion

Auf einem PC: `Start-Session.ps1 -Mod -Tunnel Lobby -NetProfile Internet -Godmode -Configuration Dev`, `Run-Route.ps1 -Days 1 -StayLast`.
Der Client steht still, gemessen wird `py tools/spike/camera_jitter.py <host-pid> <client-pid> --seconds 180 --back 50`.

## Belege

- [Belegt, ein PC, `-NetProfile Internet`, Dev-Build, Tag 1, `-Godmode`, aus `opt-dash-ruecksprung-host`] Die Kopie der stehenden
  Client-Figur beim Host bekam bei 63, 87, 111 und 136 s ein Tempo um 5000 ohne Eingabe, lief 1 bis 3 Frames bis zu 215 Einheiten weg
  und sprang dann auf den Client-Ort zurück. Kein Dodge in diesen Sekunden.

## Hypothesen

- [Vermutung] Rückstoß eines Gegners (`TryPushbackPlayers`, `LaunchCharacter`) trifft die Kopie beim Host; den Ort übernimmt der Host danach
  wieder vom Client (`bServerAcceptClientAuthoritativePosition`, `src/Game/PlayerPatches.cpp`). Prüfidee: Messung in der MetaBase ohne
  Gegner wiederholen, beim Host die Gegner nahe der Kopie zu den Sprungzeiten ansehen.

## Nächster Schritt

Reproduzieren: Messung auf Tag 1 und in der MetaBase.

## Abnahme

Die stehende Kopie der Client-Figur beim Host bleibt in 3 min Messung (`camera_jitter.py --back 50`) ohne Rücksprung über 50 Einheiten.
