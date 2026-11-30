# client-ladeende: Beim Client fehlt, was am Ladeende des Spiels hängt

Behoben ohne neue Nachricht (`ModVersion` bleibt 28). Zwei Ursachen: Die Währungsanzeigen des Clients entstanden vor GameState und
PlayerState und banden sich nie an ihre Währung; die Levelmusik wartete auf ein `OnLoadingFinished`, das beim Client nie kommt. Der
Client hält jetzt den nativen Aufbau jeder Währungsanzeige zurück, bis ihre Währung da ist, und ruft 2 s nach dem GameState die
Handler der Levelmusik und ihres FMOD-Parameterbausteins selbst. Alle übrigen Empfänger bleiben beim Client aus. Auf einem PC mit zwei Instanzen geprüft, der Test zu zweit steht aus.

## Reproduktion

Ein PC, zwei Instanzen: `Start-Session.ps1 -Build -Mod -Tunnel Lobby -Godmode -Brief`, dann `Run-Route.ps1 -Days 1 -StayLast -Godmode`.
`py tools/spike/loading_end.py <host-pid> <client-pid>` zeigt je Seite die noch gebundenen Empfänger von `OnLoadingFinished`, die
aktive Musik und je Währungsanzeige ihre Währung. Bilder beider Fenster mit `Game-Input.ps1 <Rolle> shot`.

## Belege

- [Belegt, Spiel, 30.11.2026, `26786272`, ein PC, vor dem Fix] Tag 1, Auswahl „Nimm 1 von 3“ offen: Die Reroll-Anzeige oben rechts
  zeigt beim Host 4, beim Client 140000 (Bildvergleich per PrintWindow).
- [Belegt, Spiel] Beim Client ist `CurrencyToDisplay` (`+0x380`) aller Währungsanzeigen leer, in der HUD (Meta, seltene Meta,
  Reroll) und im Inventar (Reroll); beim Host gesetzt. Folge: `AbstractCurrency.InRunDisplayWidget` bleibt leer (Ziel der
  Währungs-Partikel, `GA_Grant_Rerolls_C.GetEndLocation`).
- [Belegt, Disassembly] `UCurrencyDisplay::NativeConstruct` (`0x5A79750`, VTable `+0x350`, gemeinsam für alle drei Anzeigen) ruft
  zuerst die Basis (darin `Construct`), holt dann die Währung über den virtuellen Getter `+0x4D8` und nur mit Währung: Betrag,
  Bindung an deren Änderungsmeldung (`+0xC8`) und bei `SetAsInRunDisplayWidget` (`+0x338`) das `InRunDisplayWidget` (`+0x118`).
  Der Getter liest GameState (Meta) oder PlayerState des eigenen Controllers (Reroll); ohne sie liefert er null.
- [Belegt, Spiel] `WP_UI_C.FinishedLoading` beim Client per Spike gerufen: keine Änderung an den Anzeigen. Das Ladeende ist für
  die Währungen nicht die Ursache; `WidgetPatches.cpp` hielt beim Client nur das Blueprint-`Construct` der HUD zurück, der native
  Teil lief vor dem GameState.
- [Belegt, Spiel] Empfänger von `LoadingSubSystem.OnLoadingFinished` (`+0xF8`) in der Mission. Beim Host nach dem Ladeende noch
  gebunden: Subsysteme der GameInstance, HUD, Nacht-Controller, Requestor, Bus, Erfahrung, Haustier. Beim Client zusätzlich noch
  wartend `LevelMusic`, `FMODAudioParameterComponent` und zweimal `EnemySpawner` (Gegner, Sensenmann); diese melden sich beim Host
  nach dem Aufruf selbst ab. `ExpEmissionHandler`, Bus und Requestor sind beim Client nicht gebunden, ihr Zustand gleicht dem des
  Hosts (`bus_indicator.py`, Felder des Handlers).
- [Belegt, Spiel] Musik: `MusicManagerSubsystem.ActiveMusicEvent` beim Host `music_runProgression`, beim Client in der Mission noch
  `music_metaBase`. Nach `!shop call BP_LevelMusic_C OnLoadingFinished` beim Client `music_runProgression`.
- [Belegt, Disassembly] `LevelMusic.OnLoadingFinished` (`0x5818D70`) startet einen Eintrag aus `LevelMusicEvents` und meldet sich
  ab; `FMODAudioParameterComponent.OnLoadingFinished` (`0x5818E70`) setzt seine Freigabe (`+0xC8`) und meldet sich ab.
- [Belegt, Disassembly und Spiel] `PetApplier.OnLoadingFinished` (`0x584F020`) wählt das Haustier des Spielers und legt die Drohne
  an. `BP_Drone_Pet_C` repliziert (`bReplicates`), die Drohne legt also der Host an. Ohne gewähltes Haustier (Supporter Pack) auf
  beiden Seiten keine Drohne, im Spiel nicht weiter prüfbar.
- [Belegt, Spiel] Schwierigkeit: `DDDifficultyModifierSubsystem` und `DayModifierRule` (Titanen ab Tag 5) bewerten und wenden
  Modifikatoren an, Gegner bucht der Host. Tag 1 auf beiden Seiten keine angewandt.
- [Belegt, Spiel und Kismet-Leser] Grafik-Einstellungen: `BP_FoliageSetting_C.OnLoadingFinished_Event` und
  `BP_EffectDensityVisibilitySetting_C.CustomEvent` waren in späteren Sitzungen auf beiden Seiten gebunden, in der ersten auf keiner
  (Grund nicht geklärt). Die Effektdichte schreibt die Wahl des Spielers (`EffectIntensity`) in die Material-Parametersammlung
  `MPC_DDR_Effect_Parameters`, die Vegetation setzt die Laubqualität. [Vermutung, nicht gemessen] Ein Unterschied zeigte sich nur bei
  einer Einstellung abweichend von der Vorgabe (1,0); die Testinstanzen haben die Vorgabe. Ohne Beleg bleiben sie beim Client aus.
- [Belegt, Disassembly] `MusicManagerSubsystem.OnLoadingFinished` (`0x582A260`) wendet die Lautstärken aus
  `VCAKeyToVolumeConfigLookup` an; Zustand beider Seiten gleich, kein Unterschied gemessen.

## Ursache

1. Währungen: Die HUD des Clients entsteht nach einer Reise vor dem GameState (und vor dem PlayerState). `UCurrencyDisplay::NativeConstruct`
   fand keine Währung und band sich für die ganze Welt an keine. Die bisherige Zurückhaltung betraf nur das Blueprint-`Construct`.
2. Musik: Der Client durchläuft den Ladeablauf des Spiels nicht ([coop-nacht-fehlt](coop-nacht-fehlt.md)), `OnLoadingFinished` kommt
   nie. Die Levelmusik der Mission startete nie, es lief weiter die Musik der MetaBase.

## Prüfliste ([ARCHITECTURE.md](../ARCHITECTURE.md#verbindliches-architekturprinzip-lokal-zuerst-minimal-synchronisieren))

- **Was bleibt lokal?** Alles: Aufbau der Währungsanzeigen und Start der Levelmusik laufen nativ beim Client, nur später.
- **Was wird geteilt und warum?** Nichts Neues. Die Währungen kommen wie bisher über die Replikation, der Zeitpunkt des Ladeendes
  ist client-lokal (2 s nach der Ankunft mit GameState), keine Nachricht.
- **Wer entscheidet?** Abläufe des Hosts (Gegner, Sensenmann, Airdrop, GameMode, Bus, Schwierigkeit, Haustier) ruft der Client nie.
  Nachgeholt wird nur, was in `ClientLoadingEndReceivers` (`PatchPolicy.h`) steht.
- **Welcher Weg wird wiederverwendet?** Die HUD-Zurückhaltung in `WidgetPatches.cpp` (gleicher Tick, gleiche Welt-Prüfung) und die
  Handler des Spiels selbst über `ProcessEvent`.
- **Ablehnung, Wiederholung, Neuaufbau:** Eine wartende Anzeige einer alten Welt oder eine abgebaute wird verworfen; ihr Abbau läuft
  dann nicht, weil ihr Aufbau nie lief. Ohne Währung nach 10 s baut sie wie bisher auf. Das Ladeende gilt je Welt einmal, die Handler
  melden sich selbst ab. Getestet in `PatchTests.cpp`.

## Übrige Empfänger beim Client

| Empfänger | Beim Client | Grund |
|---|---|---|
| `LevelMusic`, `FMODAudioParameterComponent` | nachgeholt (`LoadingEndAdapter.cpp`) | Musik der Mission fehlte |
| `BP_FoliageSetting_C`, `BP_EffectDensityVisibilitySetting_C` | bleibt aus | Kein Unterschied belegt, siehe Belege |
| `AutoNightController`, `ManualNightController` | nach dem Stand des Hosts (`0xF00`) | [coop-nacht-fehlt](coop-nacht-fehlt.md) |
| `EnemySpawner` (Gegner, Sensenmann), `BP_Airdrop_Rewarder`, `GM_DDMissionMode_C`, Bus, Blockaden | bleibt aus | Abläufe des Hosts |
| `DDDifficultyModifierSubsystem`, `DayModifierRule` | bleibt aus | Modifikatoren wirken auf Gegner, die der Host bucht |
| `PetApplier` | bleibt aus | Drohne repliziert vom Host |
| `WP_UI_C.FinishedLoading`, `WP_VersionNumberOverlay_C`, `MusicManagerSubsystem`, `LocalCoopSubsystem` | bleibt aus | Kein Unterschied gemessen (Bild, Zustand); `LocalCoopSubsystem` zeigt nur den Hinweis zum getrennten Controller allein |
| `ExpEmissionHandler`, `ExtractionPointTargetIndicatorRequestor` | nicht gebunden | Zustand wie beim Host; Buspfeil: [client-buspfeil](client-buspfeil.md) |

## Ergebnis im Spiel (30.11.2026, `26786272`, ein PC, zwei Instanzen, `-Mod -Tunnel Lobby`)

- Vor dem Fix (Tag 1): Reroll-Anzeige Host 4, Client 140000; Musik beim Client `music_metaBase`; `CurrencyToDisplay` aller
  Anzeigen des Clients leer.
- Mit dem Fix und Spike, `Run-Route.ps1 -Days 2 -StayLast -Godmode` sauber. Je Welt im Log des Clients: „Währungsanzeige: wartet auf
  ihre Währung“, rund 80 ms später „8 mit Währung aufgebaut, 0 ohne nach 10 s, 0 verworfen“, knapp 2 s später „Ladeende Client:
  … nachgeholt (FMODAudioParameterComponent, LevelMusic)“. In der MetaBase nur der FMOD-Baustein. (Dieser Lauf rief noch die
  Grafik-Einstellungen mit und zählte ab der Welt; beides ist seitdem geändert.)
- Tag 2 nach dem Zonenwechsel: `loading_end.py` beim Client Musik `music_runProgression` wie beim Host, alle Anzeigen in HUD und
  Inventar mit Währung und `InRunDisplayWidget`; noch wartend nur die beiden `EnemySpawner`. `day_state.py` „gleich“, jetzt mit
  `InRunDisplayWidget` als gezähltem Feld. Bilder beider Fenster: HUD gleich (Uhr, Gefahr, Tank).
- Wiederbeitritt in Tag 2 (`Test-Rejoin.ps1`): Client übernimmt die Karte nach 1,1 s, danach Musik und Anzeigen wie beim Host,
  `day_state.py` „gleich“, keine Abstürze, Inventar gleich. Danach Airdrop-Auswahl bei beiden (`DD_OpenAirdrop` beim Host):
  Reroll-Anzeige im Bild Host 1, Client 1.
- Allein (Lobby verlassen, Hauptmenü, neuer Run, Tag 1): Musik `music_runProgression`, alle Anzeigen mit Währung, im Log keine Zeile
  „Währungsanzeige“ oder „Ladeende Client“. Unverändert.
- Endstand ohne Spike (`Start-Session.ps1 -NoSpike`, `Run-Route.ps1 -Days 1 -StayLast`): HUD zurückgehalten und nach 40 ms nachgeholt,
  8 Anzeigen mit Währung, 2,0 s nach dem GameState „Ladeende Client: 2 Empfänger nachgeholt (FMODAudioParameterComponent,
  LevelMusic)“. Musik und Anzeigen beider Seiten gleich.

## Abnahme

Erfüllt auf einem PC mit zwei Instanzen: Anzeigen und Musik beim Client wie beim Host, auch nach Zonenwechsel und Wiederbeitritt,
allein unverändert. Ausstehend zu zweit live: Reroll- und Meta-Anzeige zeigen beim Client die eigenen Werte, Partikel fliegen zur
Anzeige, Levelmusik der Mission läuft beim Client (hörbar).

## Nebenbefund

- `FMODAudioParameterComponent.TrackedPlayerAttributeSets` (Attribute der Spieler für die Musikparameter) ist beim Host 2, beim Client
  0, auch nach dem nachgeholten Ladeende. [Vermutung] Gefüllt über das GameMode, das der Client nicht hat (`GameMode` dort leer);
  Musik, die auf Leben der Spieler reagiert, wäre beim Client dann anders. Nicht gemessen, hier nicht behoben.
- Dachdekoration einzelner Gebäude (Kisten, Rohre auf Dächern) unterscheidet sich zwischen Host und Client, schon vor dem Fix (Bilder
  Tag 1 und Tag 2). Andere Ursache, hier nicht behoben.
