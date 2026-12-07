# opt-kopie-ruhe-ruecksprung: Stehende Client-Figur springt beim Host alle ~24 s um 110 bis 215 Einheiten

## Reproduktion

Ein PC: `Start-Session.ps1 -Mod -Tunnel Lobby -NetProfile Internet -Godmode -Configuration Dev -Brief`, Run über `run start`,
„So wird gespielt“ (`ui press 398 417`), `Travel-Day.ps1 62 213 -Stay`, `!god on` auf beiden Seiten.
Der Client steht still; gemessen wird `py tools/spike/camera_jitter.py <host-pid> <client-pid> --seconds 360 --back 50`.
Die Rückstöße kommen erst, wenn Gegner die Spieler erreichen (ab etwa 3 min); eine Level-Up-Wahl pausiert die Welt danach.

## Belege

- [Belegt, Build `26786272`, ein PC, ohne Fix] Kopie der stehenden Client-Figur beim Host: Weg 2818 in 180 s, Rücksprünge bei 3,6 / 6,8 /
  93,4 / 115,6 s; beim Client Weg 0. Je Ereignis Tempo |v| = 5000 ohne Höhe, ohne Unterlage (Falling), 1 bis 3 Frames, dann zurück auf den
  Client-Ort. Die Host-Figur zeigt dieselbe Signatur zu eigenen Zeiten (100,3 s und 127,1 s).
- [Belegt, ebenda, Speicherabfrage der Bewegungskomponente] Vor jedem Sprung steht `PendingLaunchVelocity` der Kopie auf |v| = 5000
  (etwa (2738,4184,0), (3000,−4000,0)), Impuls und Kraft bleiben 0. Der Weg ist `UCharacterMovementComponent::Launch`.
- [Belegt, Spike-Ablauf-Trace] Beim Host läuft `DDBlueprintHelperFunctions.TryPushbackPlayers` (BP-Funktion von `GA_ExplodeOnContact_C`).
  Der Rumpf `0x5B22830` ruft je Spieler Vtable `+0x938` (`LaunchCharacter` der Spielerfigur, `0x5815900`) mit `XYOverride` 1.
- [Belegt, Code] `OnLaunched` erreicht den ProcessEvent-Hook nie: `AActor::ProcessEvent` `0x25F0620` kehrt bei Funktionen ohne
  `FUNC_Native` und ohne Script sofort zurück. Ein erster Fix über `OnLaunched` wirkte darum nicht (Kopie sprang weiter).
- [Belegt, ein PC, mit Fix] 360 s Messung, Client stehend: Kopie Weg 24, kein Rücksprung ab 50; Host-Log
  `Bewegung: Rueckstoss der Client-Figur beim Host ausgelassen (-4893,1031,0; 1. Mal)` im Messfenster; Host-Figur ohne Eingabe 533 Einheiten
  bewegt, ohne Rücksprung. Keine gesetzte `PendingLaunchVelocity` an der Kopie.

## Hypothesen

- [Widerlegt] Rückstoß nur nach eigenem Dodge des Clients: Im Lauf mit Rücksprüngen kam kein Dodge an (`Game-Input.ps1 key` ist gesperrt).
- [Vermutung] Rückstoß an der Client-Figur fehlt beim Client schon vor dem Fix (der Host korrigiert ihren Ort nie). Eigene Aufgabe #468.

## Nächster Schritt

Spieltest zu zweit: Der Client lässt sich von explodierenden Gegnern treffen; die Host-Kamera zeigt seine Figur ohne Ruck.

## Abnahme

Die stehende Kopie der Client-Figur beim Host bleibt in 3 min Messung (`camera_jitter.py --back 50`) ohne Rücksprung über 50 Einheiten,
mit mindestens einem ausgelassenen Rückstoß im Host-Log im selben Fenster.
