# opt-schuss-animation: Client-Figur zittert und gleitet beim Host statt gleichmäßig zu laufen

## Reproduktion

Ein PC: `Start-Session.ps1 -Mod -Tunnel Lobby -Godmode [-NetProfile Internet]`, in der MetaBase läuft der Mensch mit der Client-Figur
(gerade, Kreise, Dashes, Stillstand). Gelesen wird nur, auf beiden Seiten etwa 175 Proben je Sekunde, dazu Bilder beider Fenster mit
etwa 30 je Sekunde (`PrintWindow`, keine Eingabe): Ort, `WobbleAnimation` (`Progress`, interner Zustand ab `+0x290`), Zustand des
`UPlayerAnimationVelocityProvider` (`+0xC0` manuell, `+0xC8` gemessenes Tempo) und des `DirectionalCharacterMesh` (`+0x770`).
Offsets wie in `tools/spike/walk_animation.py` und `tools/spike/facing.py`.

Meldung des Menschen beim Zusehen am 30.11.2026: Aus Sicht des Hosts „zittert“ die Client-Figur beim Laufen.
Frühere Meldungen: im Live-Test 26.11. gleitet sie beim Host starr, die Laufanimation blitzt nur einzelne Frames auf.

## Belege

- [Belegt, ein PC, MetaBase, ohne Netzprofil, 30.11.2026] Der Host übernimmt den Ort der Client-Figur etwa 35-mal je Sekunde, beim
  Client ändert er sich etwa 60-mal; der Host zeichnet etwa 60 Bilder je Sekunde.
  Das im manuellen Modus gemessene Tempo der Client-Figur beim Host springt darum Bild für Bild zwischen 0 und etwa 1260
  (echtes Tempo 630), ungleich 0 nur in etwa der Hälfte der Proben.
- [Belegt, ebenda] `Progress` läuft beim Host stufig, im Mittel aber kaum langsamer: 17,4 Zyklen in 10 s gegen 18,9 beim Client.
  Nach dem Anhalten bleibt `Progress` beim Host bei 0,04, beim Client bei 0,73 (andere Haltung im Stand).
- [Belegt, ein PC, `-NetProfile Internet`, 30.11.2026] Ort beim Host etwa 31-mal je Sekunde neu, beim Client etwa 59-mal.
  Gemessenes Tempo beim Host bis 3597 im Laufen, bis 15007 bei Dashes, ungleich 0 in etwa der Hälfte der Proben.
- [Belegt, ebenda] Der Wert `WobbleAnimation+0x2A0` (gleich `+0x2A8`, Bereich 0 bis 1,2) kehrt beim Host in 12,5 s Laufen
  488-mal die Richtung um, beim Client 26-mal. Er springt beim Host also fast jedes Bild zwischen 0 und 1,2.
  Die Blickrichtung (`DirectionalCharacterMesh+0x7F4`) kehrt beim Host 54-mal, beim Client 37-mal um.
- [Belegt, Bildvergleich bei 30 Bildern je Sekunde] Im Host-Fenster wechselt die laufende Client-Figur von Bild zu Bild Höhe und Form,
  im Client-Fenster bleibt sie gleichmäßig.
- [Belegt, Host-Log] „Laufanimation: Tempo der Client-Figur misst der Host aus ihrem Ort (1. Mal)“ genau einmal, der Schalter
  `+0xC0` bleibt auf 1.

## Hypothesen

- [Vermutung] Ursache des Zitterns: Der native manuelle Modus misst je Bild aus der Ortsänderung. Bei paketweise übernommenen Orten
  liefert er abwechselnd 0 und das doppelte Tempo, das Wackeln folgt dem je Bild (`+0x2A0` ist vermutlich das begrenzte Eingangstempo
  geteilt durch `MaxSpeed`: 1200 / 1000 = 1,2). Über zwei PCs mit größeren Lücken überwiegen die Bilder mit 0, die Figur wirkt starr.
  Prüfidee: dem Wackeln beim Host ein geglättetes Tempo der Client-Figur geben (gleitender Mittelwert über rund 100 ms, nur Darstellung)
  und `+0x2A0` sowie den Bildvergleich erneut messen.
- [Widerlegt] Falscher Offset des Schalters `+0xC0` im Build 26786272, der den Modus jede Sekunde neu setzt: Log nennt nur ein Setzen,
  der Schalter bleibt 1.
- [Vermutung] Dieselben Lücken lassen die gemeinsame Kamera des Hosts rucken, wenn sich Figuren bewegen (siehe `opt-kamera-ruck`).
- [Vermutung] Live 28.11. sah der Host die Client-Figur doppelt, beim Laufen und beim Dash: eine gleitet starr ohne Animation,
  eine zittert. Im Speicher gibt es je Figur nur einen Actor, ein Mesh, ein Wackeln (ein PC, 30.11.); die Figurwahl wechselte live
  nicht. Beim Laufen springt der Ort der Kopie nicht zurück (Host-Aufzeichnung, 624 Laufsekunden: 135 Rückwärtsschritte in 84253
  Kamera-Aufrufen, 37 % ohne Ortsänderung). Erklärung: Das Wackeln wechselt fast jedes Bild zwischen Standhaltung (Tempo 0) und
  Laufhaltung (doppeltes Tempo); bei 60 Bildern je Sekunde sieht das Auge beide Haltungen übereinander, die starre gleitet mit dem Ort.
  Gleiche Ursache wie das Zittern. Beim Dash kommen Rücksprünge des Orts hinzu (116 Sekunden mit 10 bis 39 je Sekunde, siehe
  `opt-dash-ruecksprung-host`).
- [Belegt, ein PC, offen live] Geisterwaffen („Waffen übereinander“) kamen aus dem Host-Zustand nach einer Aufwertung im Client-Edit;
  dagegen ist #224 gemergt, live nicht bestätigt (`tools/spike/hands.py`).

## Umsetzung

Hook auf das native `GetVelocity` des Tempogebers (RVA `0x58495A0`, `src/Game/WalkAnimationPatches.cpp`): Für die Provider der fremd
gesteuerten Figuren beim Host ersetzt er das Ergebnis durch den Weg zwischen den Ortswechseln der letzten 0,3 s geteilt durch ihre
Zeit, 0 nach 0,15 s ohne neuen Ort (`src/Game/WalkVelocityPolicy.h`). Wackeln und Richtungs-Mesh nehmen beide dieses Tempo.

- [Belegt, ein PC, `-NetProfile Internet`, 30.11.2026] `WobbleAnimation+0x2A0` der Client-Figur beim Host im Laufen 0,65 bis 0,9
  (Client 0,82 gleichbleibend), vorher 0 bis 1,2 fast jedes Bild; nie 0 beim Laufen. Richtungsumkehr etwa 20 je Sekunde (vorher
  etwa 39, Client 0 bis 8). Mit 0,15 s Fenster lag der Wert bei 0,6 bis 1,06.
- [Belegt, Meldung des Menschen beim Zusehen, ebenda] „besser“; die fremde Figur wirkt in beiden Fenstern noch nicht so flüssig
  wie die eigene. Beim Client (Host-Figur) greift dieser Hook nicht.

Dodge beim Client: GA_Dash schaltet zu Beginn den Tick des Wackelns ab und erst in seinem eigenen Ende wieder an. Die Mod-Reparatur
nach einem abgebrochenen eigenen Dodge (`src/Game/MovementPatches.cpp`) schaltet ihn jetzt mit Reibung und Schwerkraft wieder ein.

- [Belegt, ein PC, Run, 30.11.2026] Die eigene Client-Figur glitt beim Client starr: `Progress` ihres Wackelns fest bei 0,392 über
  21000 Einheiten Weg, TickState (Tick-Funktion `+0x0B`) 0, bei allen anderen Wackeln 0x04; Pause-Schalter `+0x309`/`+0x2B4` 0.
  Client-Log: fast jeder eigene Dodge „Dodge der eigenen Figur abgebrochen, Reibung und Schwerkraft sofort zurückgesetzt“.
  Beim Host war der Tick der Client-Figur während ihres Dodges 50 ms aus und danach wieder an.
- [Belegt, ein PC, Run, 30.11.2026, Meldung „zittert nach“ bei 1 von 10 Dodges] Beim Host startet der Dodge der Client-Figur
  verspätet (angehalten bis zur gemeldeten Richtung); endete er beim Client vorher, brach er beim Host ohne Rückstellung ab. Die
  Kopie der Client-Figur lief dann 0,77 s mit Reibung 0 und ohne Laufanimation, bis die Zeitgrenze von 750 ms griff (Host-Log
  „Dodge-Werte der Client-Figur beim Host hingen … seit 750 ms“). Der Host führt jetzt seine laufenden Dodges der Client-Figur wie
  der Client die eigenen und stellt beim Abbruch sofort zurück. Danach in 13 Dodges Tick beim Host höchstens 0,13 s aus, Host-Log
  „Dodge der Client-Figur beim Host abgebrochen, … sofort zurückgesetzt“; Mensch: „sehen sauber aus“.

Doppel-Dodge beim Client (Fund beim Test, mitbehoben nach E-14): Der Client zieht die Dodge-Kosten (`GE_DashCost`, −50 bei
höchstens 100 Ausdauer) vorhergesagt ab. Kommt die Bestätigung des Hosts vor dem neuen Ausdauerwert an, fällt die Vorhersage weg,
und der Client sieht 20 bis 50 ms die alte Ausdauer. Die gehaltene Taste löst etwa 150 ms nach dem ersten Dodge den nächsten aus;
fällt er in dieses Fenster, führt der Client ihn aus, der Host lehnt ihn ab. Der Client rechnet jetzt bis zur Buchung beim Host
mit der Ausdauer nach seiner eigenen Ausgabe plus gemeldeter Regeneration und führt einen Dodge ohne genug Ausdauer nicht aus
(`OwnDashStamina`, `OwnDashAffordable` in `src/Game/MovementPolicy.h`).

- [Belegt, ein PC, `-NetProfile Internet`, 30.11.2026] Vorher: Client-Ausdauer kurz Basis 100, aktuell 100 statt 50 (19 ms);
  Schlüssel 30 lief beim Client bei 7,66 Ausdauer an, beim Host nicht (kein Start im Host-Log).
- [Belegt, ebenda, mit Fix] 20 Aktivierungen im Fenster nicht ausgeführt („Dodge ohne Ausdauer nicht ausgeführt“, etwa Ausdauer
  3,7 bei aktuell 53,7); jeder beim Client ausgeführte Dodge startete auch beim Host.

Projektile beim Client: Die Bewegungskomponente simuliert nach dem Wiederverwenden aus dem Pool mit dem Tempo des vorigen Schusses
und dreht das Projektil danach. Ein Hook hinter `AActor::OnRep_ReplicatedMovement` (`src/Game/ProjectilePatches.cpp`) schreibt beim
Client das replizierte Tempo in die Komponente (`src/Game/ProjectileVelocityPolicy.h`).

- [Belegt, ein PC, Run, 30.11.2026] Vorher wich die Richtung des Komponenten-Tempos beim Client in 1420 von 1420 Proben vom
  replizierten ab (beim Host in 43 von 1216), mit Hook in 0 von 745 (Host 10 von 689).

## Nächster Schritt

Sichtprüfung auf einem PC bestanden (Projektile, Dodge-Ende). Live-Sitzung auf zwei PCs: sieht der Host die Client-Figur noch
doppelt oder zitternd?

## Abnahme

Die Client-Figur läuft bei Host und Client durchgehend mit Laufanimation, ohne Zittern, und trägt keine Waffen übereinander.
Die Messung mit `walk_animation.py` auf einem PC allein genügt nicht, sie bestand schon vor dem Live-Test 26.11.
