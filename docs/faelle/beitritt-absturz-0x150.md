# beitritt-absturz-0x150: Client stürzt beim Wiederbeitritt vor der Kartenübernahme ab (Lesen 0x150)

## Reproduktion

Internet-Gegenlauf zu #424 (PR #425, Runde 2), Profil `-NetProfile Internet` (120 ms, ±30 ms, 2 % Verlust).
Client steigt regulär aus (`1002`, `MainMenu`) und tritt der Lobby neu bei.
Er meldet `DDDynamic_Map` mit 0 Spielern und endet vor der Kartenübernahme mit `EXCEPTION_ACCESS_VIOLATION` beim Lesen von `0x150`.
Der Host bleibt in der Mission.
Bericht, Dump und Logs liegen nur beim Tester; diese Akte stützt sich allein auf die RVAs aus dem Issue.

## Belege

- [Belegt] Stackbeginn `0x584539F` liegt in der Funktion ab `0x5845380` (Build `26786272`, statisch): Ist der Cache `+0x170` leer, liest sie den Zeiger `+0x168` und daraus ohne Prüfung `+0x150`. Ein leerer Zeiger `+0x168` ergibt genau das Lesen von `0x150`.
- [Belegt] `0x5836C52` ist die Rückkehr in `0x5836C40`, die `0x5845380` ruft und danach `+0x170` auf null prüft (dann Rückgabe falsch).
- [Belegt] `0x58589B6` ist die Rückkehr in `0x58589A0`, `0x5776944` die in den Exec-Thunk `0x57768D0`. Der Thunk steht in der Tabelle nativer Funktionen unter `SetDefaultPlayRate`.
- [Belegt] Klasse ist `UPaperZDTo3DAnimationComponent` (SDK, Build `26786272`): `PaperZDAnimationComponent` `0x168`, `PaperZDAnimInstance` `0x170`, Funktion `SetDefaultPlayRate(float)`.
- [Belegt] `+0x168` wird nur im Konstruktor (null) und in `0x583D880` geschrieben, dem vtable-Eintrag 125 der Klasse, an dem bei den Basisklassen `UActorComponent::BeginPlay` steht. Suche über `0x5830000` bis `0x5870000`.
- [Belegt] Weitere Lesezugriffe auf `+0x168` derselben Klasse im Bereich gibt es nicht; `0x5845380` hat nur die Aufrufer `0x5836C4D` und `0x585D909`, beide behandeln leeren Cache.

## Hypothesen

- [Vermutung] Ein Blueprint ruft `SetDefaultPlayRate` an einem Actor, dessen `BeginPlay` beim Client noch nicht lief (Client ohne GameState, wie beim Mündungsfeuer in [wiedereintritt-airdrop-pause](wiedereintritt-airdrop-pause.md)). Prüfidee: Warnung „Anim-Instanz ohne PaperZD-Komponente“ im Client-Log beim nächsten Wiederbeitritt, mit Objektname.
- [Vermutung] Der Zustand mit 0 Spielern (#427) ist der Auslöser, nicht diese Funktion. Er bleibt mit diesem Fix offen.

## Nächster Schritt

Spieltest des Wiederbeitritts mit `-NetProfile Internet`: kein Absturz, im Client-Log höchstens die Warnung mit dem Objektnamen.

## Abnahme

Funktion und Zeiger sind belegt, der Hook auf `0x5845380` lässt die Suche ohne `PaperZDAnimationComponent` aus (`PaperZdAnimInstanceLookupMayRun`, Test in `tests/GameTests/PatchTests.cpp`).
Offen ist nur der Spieltest (Label `spieltest-offen`).
