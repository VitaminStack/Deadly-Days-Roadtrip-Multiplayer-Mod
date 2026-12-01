# opt-boss-tafel-client: Pausenhinweis ist eingeschaltet, aber nicht zu sehen

Bestätigungstest durchgefallen im Live-Test am 01.12.2026 abends (zwei PCs, Dev-Build, Mod-Version 29, Spiel über Steam ohne Spike).
Ursache offen.

## Reproduktion

Noch nicht nachgestellt. Im Live-Test: Spiel randlos im Vollbild (`FullscreenMode=1`, 2560x1440), ein Spieler öffnet sein Pausemenü
oder der Host hält die Welt an (Pausemenü, Airdrop-Auswahl, Tafel nach dem Bosstod). Der andere soll nach 1 s „A player paused the
game“ sehen.

## Belege

- [Belegt, Client-Log] Bei jeder fremden Pause steht `Pause: Hinweis an, ein anderer Spieler hält die Weltzeit an` rund 1 s nach
  `Pause: Weltzeit angehalten … Pauser true` und `Pause: Hinweis weg` am Ende, zuerst 29 s lang zu Beginn der ersten Mission, später
  24 s vor dem Boss und 3 s nach dem Bosstod (BlobBall). Die Logik in `PauseSync.cpp` schaltet also richtig.
- [Tester, Client] Bei keiner dieser Pausen war der Hinweis zu sehen.
- [Tester, Host] Als der Client pausierte, erschien der Hinweis beim Host erst rund 90 s später. Der Host war nicht aus dem Spiel
  herausgewechselt.
- [Belegt, Host-Log] Der Host schaltete richtig und sofort: `Pause: Host hält die Pause des Clients`, 1,0 s später `Pause: Hinweis an`,
  120 s später `Freigabe, Client hat geschlossen` und `Hinweis weg`. Auch bei drei weiteren Pausen des Clients steht `Hinweis an`.
  Das Problem ist also auf beiden Seiten die Anzeige des Fensters, nicht die Logik.
- [Belegt, Flugschreiber des Clients] In diesen rund zwei Minuten stand die Serverzeit durchgehend. Der Host hielt die Pause des Clients
  also von Anfang an, nur die Anzeige kam spät.
- [Belegt, Fenster des Clients nur lesend geprüft, dreimal über die Sitzung] Das Hinweisfenster (`DDCoop.Notice`) gehört dem Spielfenster,
  liegt in der Fensterreihenfolge direkt darüber, hat den Text und das Rechteck oben in der Mitte (256x37 bei einem Fünftel der Höhe).
  Geprüft wurde jeweils, als gerade kein Hinweis an war; während eines Hinweises wurde das Fenster nicht gemessen.

## Hypothesen

- [Widerlegt als alleinige Ursache] Das Hinweisfenster liegt hinter dem Spielfenster. `RefreshNotice` in `src/UI/UI.cpp` setzt den
  Besitzer erst beim ersten Text und zeigt mit `SWP_NOZORDER | SWP_NOOWNERZORDER`; mit zwei Testfenstern nachgestellt bleibt ein so
  gezeigtes Fenster unter seinem Besitzer, bis der neu aktiviert wird. Das kann die erste Pause erklären. Bei den Pausen um den Boss lag
  das Fenster aber schon seit einer Stunde über dem Spielfenster und war trotzdem nicht zu sehen.
- [Vermutung] Das Fenster wird gezeigt, aber nicht dargestellt (etwa nicht gemalt oder vom randlosen Vollbild des Spiels nicht
  überlagert). Nicht gemessen.
- [Widerlegt] Beim Host schaltete die Logik spät: Sein Log zeigt `Hinweis an` 1,0 s nach der Übernahme der Pause.
- [Offen] Was den Hinweis beim Host nach rund 90 s sichtbar machte. In seinem Log steht zu dem Zeitpunkt nichts.

## Nächster Schritt

- Auf einem PC im selben Anzeigemodus nachstellen und das Hinweisfenster **während** des Hinweises messen: sichtbar, Reihenfolge,
  Bild aus dem Fenster selbst (`PrintWindow`), dazu prüfen, ob das Statusfenster (F8) in diesem Modus über dem Spiel erscheint.

## Abnahme

Zu zweit auf zwei PCs im randlosen Vollbild: Pausiert einer, sieht der andere nach 1 s den Hinweis, bei Host und Client, auch bei der
ersten Pause der Sitzung und nach dem Bosstod.
