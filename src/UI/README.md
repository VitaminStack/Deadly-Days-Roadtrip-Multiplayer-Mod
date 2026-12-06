# UI

Overlay der Mod: Lobby, Einladungen, Verbindungsstatus und Debug-Anzeige. Ändert den Spielzustand nur über `Net` oder `Sync`.

## Stand (`overlay`)

`UI::Start` startet nach der Versionsprüfung ein eigenes Win32-Toolfenster im Spielprozess. **F8** zeigt oder verbirgt es, solange das zugehörige Spielfenster oder das Overlay im Vordergrund ist. Es wird ohne Fokuswechsel eingeblendet; erst ein Klick gibt ihm den Tastaturfokus. Schließen verbirgt das Fenster, beendet aber weder Spiel noch Mod. Seit `overlay-fokus` bleibt ein eingeschaltetes Overlay auch sichtbar, wenn das Spiel den Fokus verliert, etwa beim Wechsel zu Discord oder Browser. Es wird dann nur mitbewegt, nicht nach vorn geholt: Als Fenster im Besitz des Spielfensters liegt es über dem Spiel, andere Anwendungen können beide verdecken. Bei minimiertem Spiel verschwindet es. F8 schaltet weiterhin nur bei Fokus auf Spiel oder Overlay um. Der Ziel-Viewport wird nur unter sichtbaren Hauptfenstern der eigenen Prozess-ID gesucht, auch nach einem Fensterwechsel.

Das Fenster zeigt dauerhaft die geladene Mod-Version in der Statuszeile (`DDCoop v<Version> | <Zustand>`), außerdem Verbindungszustand, Meldung, Rolle, Spielerzahl, Lobby-ID, Ping (nur wenn bekannt) und Prozess-ID. Die Zahl kommt direkt aus `Net::Protocol::ModVersion` (`src/Net/Protocol.h`), also derselben Quelle wie beim Handshake, und bleibt in Menü, MetaBase und Mission sichtbar, solange das Overlay eingeblendet ist. Texte, Knöpfe und Statusmeldungen des Fensters sind Englisch, die Desync-Zeile und Logs bleiben Deutsch. Der Knopf „Copy lobby ID“ legt die aktuelle Lobby-ID als Text in die Zwischenablage und zeigt kurz „Copied“; ohne Lobby ist er deaktiviert. Er läuft nur im Fensterthread und löst keine Backend-Aktion aus. Es folgt der oberen rechten Ecke des Spiel-Clientbereichs; Schrift und Steuerelemente werden mit dessen DPI skaliert. Tab bedient die Steuerelemente. Es gibt keinen global registrierten Hotkey, keinen Renderer-/WndProc-Hook und keinen SDK-Zugriff.

**Grenze:** Das ist ein einfaches, überlagertes Windows-Fenster für Fenster-/randlosen Betrieb, kein in den D3D-Framebuffer gezeichnetes HUD. Exklusives Vollbild ist nicht unterstützt. F8 wird nicht aus der Spieleingabe entfernt. Das Overlay pausiert das Spiel nicht und ersetzt keine Gameplay-Eingabesperre bei Inventar-/Reward-Dialogen.

## Koop-Modus (`coop-modus-wahl`)

Über „Create lobby“ steht die Auswahl „Inventory: Own inventories (default)“ oder „Inventory: Shared inventory“ (Steuerelement
108, zuletzt angelegt, damit die Textreihenfolge für `tools/spike/Common.ps1` bleibt). Sie schickt `LobbyAction::SetMode` an den Game
Thread und ist nur wählbar, wenn `OverlayStatus::CanChooseMode` gilt (keine Sitzung, Hauptmenü oder MetaBase, entschieden in
`src/Mod/Lobby.cpp`). In einer Sitzung zeigt sie bei Host und Client den festen Modus der Lobby und ist gesperrt.

## Hinweis über dem Spielbild (`opt-boss-tafel-client`)

`OverlayModel::PublishNotice(Text)` zeigt eine Zeile in einem zweiten, kleinen Fenster (Klasse `DDCoop.Notice`) oben in der Mitte des
Spielbilds, unabhängig davon, ob das Statusfenster mit F8 eingeblendet ist; ein leerer Text nimmt sie weg. Das Fenster gehört dem
Spielfenster, ist nie aktivierbar (`WS_EX_NOACTIVATE`, `SWP_NOACTIVATE`), lässt Klicks durch (`WS_EX_TRANSPARENT`, `HTTRANSPARENT`)
und verschwindet bei minimiertem Spiel. Thread-sicher, höchstens 256 Bytes, keine Engine-Aufrufe. Einziger Nutzer ist bisher `Sync`
(`BindNoticeSink` in `src/Mod`): „A player paused the game“, solange ein anderer Spieler die Weltzeit hält: beim Client der Host, etwa bei der
Abschlusstafel nach dem Bosstod, beim Host ein Client mit offenem Pausemenü. Grenzen wie beim Statusfenster: kein exklusives Vollbild, aus mit `overlay_enabled=false`.
[Befund und Messung](../../docs/archive/GAME_ANALYSIS.md#hinweis-beim-client-wenn-der-host-die-welt-anhält-opt-boss-tafel-client).

## Konfiguration

Optionale Zeilen in `DDCoop/ddcoop.ini` neben der geladenen Mod-DLL:

```ini
overlay_enabled=true
overlay_visible=false
```

Standard: aktiv, zunächst verborgen. `overlay_enabled=false` startet keinen Fensterthread. `overlay_visible=true` zeigt das Fenster beim nächsten Fokus auf das Spiel, ohne sich den Fokus zu holen. Die Konfiguration wird wie bisher beim Mod-Start gelesen, nicht laufend neu geladen.

## Lobby-Anbindung

Erstellen, Beitreten (dezimal eingegebene Steam-Lobby-ID), Einladen und Verlassen laufen seit `steam-lobby` über die Steam-Lobby
der Mod: `src/Mod/Lobby.cpp` bindet die Knöpfe an `Net::Session` und veröffentlicht deren Status alle 200 ms. Bis Steam bereit ist,
steht dort „Wartet auf Steam“ und alle Knöpfe bleiben aus. Mit dem Testschalter `-ddcoop_transport=...` bleibt die Lobby aus.
Ablauf und Grenzen in [Net](../Net/README.md#steam-lobby-steam-lobby).

Die Komposition in `src/Mod` nutzt `UI::Overlay()`, ohne eine umgekehrte Abhängigkeit `Net -> UI` einzuführen:

- `Bind(ActionHandler)` setzt einen Handler. Er läuft ausschließlich aus `Core::GameThread().Drain`, niemals auf dem Fensterthread. Erst nach vorhandenem Dispatcher-/Netzwerkanschluss binden. Captures müssen bis zum Ende bereits laufender Aufrufe gültig bleiben, z. B. durch eigene Shared-Ownership; bloße UObject-Zeiger sind ungeeignet.
- `Publish(OverlayStatus)` übernimmt einen vollständigen, kopierten Status inklusive der vom Backend freigegebenen Aktionen. Thread-sicher, keine Engine-/Steam-Aufrufe. `Message` ist UTF-8, die Darstellung ist auf 2048 Bytes begrenzt; unbekannten Ping durch `HasPing=false` kennzeichnen. `LobbyRequest::LobbyId` enthält das Beitrittsziel bei `Join`, sonst 0.
- `PublishDiagnostics(std::string)` veröffentlicht unabhängig davon höchstens 512 Bytes Diagnosetext. Lobby-Updates überschreiben ihn nicht und Diagnose-Updates verwerfen keine Lobby-Aktionen. Die Mod verbindet den Sync-Callback mit diesem Feld; F8 zeigt Vergleichsstatus und Ausnahmen. Neue Fensterhöhe 370 statt 300 logische Pixel, sichtbare Abnahme dieser Erweiterung noch offen, siehe [Desync](../../docs/DESYNC.md).
- `Submit` validiert Zustand, Rolle, Fähigkeiten und Beitrittsziel vor dem Einreihen **und erneut vor der Ausführung**. Nur eine ausstehende UI-Aktion gleichzeitig. Neue Rolle, Session-State oder Lobby-ID verwerfen alte Aufträge beim nächsten Drain; reine Statistik-/Meldungsupdates lassen sie bestehen. Ein Backend-Wechsel bzw. `Bind({})` invalidiert alte Aufträge ebenfalls.
- Der Handler muss die Aktion erneut gegen seinen autoritativen Zustand prüfen und den Folgezustand veröffentlichen, etwa `Connecting` statt weiterhin `Offline`. Nur die Backend-Antwort darf einen erfolgreichen Beitritt anzeigen. Keine fremden UI-/Engine-Zeiger austauschen.
- Ohne Drain bleibt sichtbar „Aktion wartet auf den Game-Thread-Dispatcher“. Der Fensterthread führt nichts ersatzweise selbst aus. `UI::Stop()` invalidiert ausstehende Aufträge und beendet den Fensterthread; **nicht** aus `DllMain` oder vom Fensterthread aufrufen. Kein Hot-Unload während eines laufenden Backend-Aufrufs. Der produktive Loader hält die Mod derzeit bis Prozessende geladen.

Das Modul bleibt auf `Core` und `Net` begrenzt. Der Game-Adapter ist dafür nicht geändert worden.

## Dev-Tab (`opt-dev-tab`, Entwicklerwerkzeug)

Das Overlay hat die Tabs „Status“, „Dev“ und „Stats“. Der Dev-Tab hat die Knöpfe „Spawn XP“, „Full Tank“, „Godmode“, „Spawn Zombies (Cursor)“, „Spawn Random Item“, „Threat +5“, „Threat -5“, „Airdrop pickup“ und „Revive“, auch solo drückbar; wirksam nur in einer Mission. Hotkeys Numpad 1 bis 8 in der Reihenfolge der Aktionen (`DevButton` 1 bis 8), Revive auf Numpad 9 (`UI::DevHotkey`; die Stats-Knöpfe haben keine) (NumLock an), nur bei Fokus auf Spiel oder Overlay, auch bei verstecktem Overlay; der Zeiger liegt dabei über dem Spielbild, so trifft Spawn Zombies genau den Cursor. Der Fensterthread setzt nur ein Bit in `OverlayModel::RequestDev`; `Sync` holt die Bits im Game-Thread-Takt (`TakeDevRequests`, über `Sync::BindDevSource`).

- **Host:** führt direkt über `Game::RunDevAction` aus. **Client:** sendet die Kontrollnachricht `0x600` (1 Byte Aktion, bei Spawn Zombies dazu 24 Byte Bodenpunkt) an den Host, der sie für die Client-Figur ausführt. Keine Antwort, kein Missbrauchsschutz, da reines Entwicklerwerkzeug. Die Bedrohungsknöpfe gibt es nur beim Host und solo (`OverlayModel::CanDevButton`, `DevPolicy::HostOnly`); `0x600` nimmt alle Aktionen außer 6 und 7 an. „Revive“ (Aktion 10) belebt die eigene Figur wieder, nur wenn sie liegt (`BP_DD_Character_C.IsDowned`): Der Host setzt den Heilanteil `RevivalPercentage` (`DevPolicy::ReviveShare`) und ruft das Blueprint-Ereignis `OnRevived_Event`, das Leben repliziert zum Client; im Spiel nicht geprüft.
- **Spawn XP:** `ExpSubsystem.RequestExpSpawning(200, Figurposition)` wie im Spike `client-visuell`. Die Bälle sieht der Client über den XP-Ball-Abgleich.
- **Full Tank:** `UFuelMeter.CurrentFuel = MaxRequiredFuel` am Missions-GameState (Schreibweg wie `tools/spike/fuel.py`), repliziert zum Client.
- **Godmode:** `DDCharacter.DD_ToggleInvincible` per `ProcessEvent` an der Figur des Drückenden (Host oder Client-Figur), wechselt je Druck. Das Spiel meldet den Stand nicht zurück; der Knopf ist ein Umschaltknopf und zeigt „Godmode: ON“ eingedrückt, wenn diese Seite ihn angefordert hat (`DevPolicy::ToggleMark`). Er gilt über Runden: Eine neue eigene Figur bekommt ihn automatisch erneut.
- **Airdrop pickup:** Der Host sperrt je Figur das Öffnen von Airdrops (`DevPolicy::BlockedPawns`, Hook `RewardChest.OpenCrate`), Einzelheiten in [CONTROL_PROTOCOL.md](../../docs/CONTROL_PROTOCOL.md#dev-schalter-airdrop-aufnahme-und-spielerwerte-mod-kompatibilität-30). Anzeige wie beim Godmode.
- **Threat +5/-5:** Der Host liest die Stufe (`ReadHostThreatLevel`) und ruft `DDCheatManager.DD_SetThreatLevel` mit dem nächsten Schritt (`DevPolicy::NextThreatLevel`, 0 bis 999). Den Cheat-Manager legt `GameplayStatics.SpawnObject` einmal am eigenen Controller an; das Feld des Controllers bleibt unverändert. Die neue Stufe erreicht den Client über den vorhandenen Bedrohungsabgleich.
- **Statuszeile:** unter den Knöpfen „Godmode: ON/off | Threat: <Stufe>“ (beim Client „host only“) und „Last: <Knopf>: <Ergebnis>“, etwa „done“, „sent to the host“ oder „failed (only in a mission)“. `Sync` meldet sie über `BindDevStatusSink` an `OverlayModel::PublishDev`.
- **Spawn Zombies:** Jede Seite bestimmt lokal den Bodenpunkt unter dem Mauszeiger (`GameplayStatics.GetPlayerController(0)`, `DeprojectMousePositionToWorld`, Schnitt mit der Ebene auf Höhe der eigenen Figur) und merkt sich den letzten gültigen Wert, weil der Zeiger beim Klick im Overlay liegt. Der Host ruft fünfmal `AEnemySpawner::SpawnSpecificEnemy` im Kreis um den Punkt, Typ ist der `FallbackEnemyType` der Spawner-Auswahl. `TrySpawnFreshEnemy` lieferte an Tag 1 immer `false`. Gegner replizieren nativ.
- **Spawn Random Item:** `LootBlueprintFunctionLibrary.SpawnSpecificItemLoot` mit einem zufälligen `UInventoryItemData` (nicht versteckt, kein Rucksack, mit Seltenheit) und der `ItemLootTemplate` einer Lootstelle neben der Figur des Drückenden. Aufsammeln und Vergabe laufen über den vorhandenen Itemsack-Pfad.
- **Stats-Tab:** je Spielerwert eine Zeile mit Name und aktuellem Wert der eigenen Figur, einem Eingabefeld und dem Knopf „Set“ (`UI::DevStatNames`, Reihenfolge wie `Game::DevPolicy::Stat`): Fire rate (`AttackSpeedBuff`), Ranged damage, Projectiles (`WeaponData.ProjectileCount`), Crit chance, Crit damage, Reload time, Melee damage, Melee speed, XP gain, Loot radius, Attraction speed, Scrap gain, Luck, Powerup cooldown, Clip size (`WeaponData.ClipSize`, greift beim nächsten Nachladen) Extra weapon slots (`ExtraHands`, zusätzliche Waffenhände), Health und Max health (`CommonAttributeSet.Health`, `MaxHealth`, ab 1). „Set“ schickt den Wert als `OverlayModel::RequestStat` (Komma oder Punkt) und leert das Feld; `Sync` prüft ihn und sendet Aktion 9 `SetStat` (oder führt sie beim Host aus). Der Host schreibt Basis- und aktuellen Wert des Attributs am PlayerState roh; die Attribute replizieren zum Client. Projektilanzahl und Magazin stehen im Waffendaten-Asset und gelten für alle mit derselben Waffe, beim Client steht dort „?“. Alles gilt bis zum nächsten Kartenwechsel. Numpad-Hotkeys wirken nicht, solange ein Eingabefeld des Overlays den Fokus hat.
- Alles vor dem Release entfernen.
- **Spieltest 09.11.2026** (`Start-Session.ps1 -Mod -Tunnel Lobby`, Tag 1): Spawn Zombies von Host und Client je 5 von 5 Gegnern am jeweiligen Cursorpunkt, Spawn Random Item von beiden Seiten, ein Itemsack (Revolver) wurde vom Client aufgesammelt und vom Host an beide vergeben. Spawn XP, Full Tank und Godmode siehe PR des Tabs.
- **Spieltest 30.11.2026** (`Start-Session.ps1 -Mod -Tunnel Lobby`, Tag 1): Threat +5 zweimal beim Host (0, 5, 10), beim Client beide Bedrohungsknöpfe gesperrt; Godmode bei Host und Client je AN mit eingedrücktem Knopf, beim Host nach zweitem Druck wieder aus.
- **Spieltest 02.12.2026** (`Start-Session.ps1 -Mod -Tunnel Lobby`, Tag 1, Werte über `Overlay.ps1 <Rolle> stat -Stat <n> -Value <x>`): Host setzt Fire rate 3, Projectiles 4 und Crit chance „0,5“, Client XP gain 2.5, Loot radius 1200 und Luck 7; jede Seite zeigt ihre eigenen Werte, beim Client nach Replikation. Projectiles 2.5 vom Client verwirft der Host. Host Clip size 100 und Extra weapon slots 3, Client Extra weapon slots 5, je angezeigt; mehr Waffen ausgerüstet hat dabei niemand. In der ersten Fassung (x2-Knöpfe) im Mittel 14 gegen 25 lebende Projektil-Objekte bei 1 gegen 5 Projektilen.
## Tests

`UITests` ist ein eigenes Projekt in der Solution und läuft über `Build-Mod.ps1 -Test` sowie in Debug-/Release-CI ohne SDK oder Spiel. Tests prüfen Zustands-/Rollenfreigaben, ungültige Lobby-IDs und Überlauf, begrenzte Aufträge (auch während der Ausführung), Dispatcher-Thread, Reentranz, Session-/Backendwechsel, konkurrierende Statusupdates und nativen Fensterstart/-schluss/-neustart. Der Fenstertest bedient die echten Edit-/Button-Controls gegen ein reines Testbackend, bleibt dabei unsichtbar und verändert keinen Benutzerfokus. Er prüft zusätzlich, dass die Statuszeile bei Offline- und Spielzustand dieselbe Mod-Version wie der Handshake anzeigt. Er prüft keine Grafikabnahme im Spiel.

Lokal am 03.11.2026: Debug und Release jeweils erfolgreich gebaut, 18 Core-Tests (77 Assertions), 13 UI-Tests (1227 Assertions) und 58 Python-Tests bestanden. Dateilinks, Modulgrenzen und unveränderte Fortschrittszähler geprüft; kein Eingriff in die fremde Sitzung.

### Fokuswechsel und Kopierknopf im Spiel (05.11.2026, `overlay-fokus`)

Sitzung mit `Start-Session.ps1 -Build -Mod -Tunnel Lobby -NoSpike -Brief`, Host und Client in der MetaBase verbunden, geprüft beim Host per Skript (F8 über `Game-Input.ps1`, Fokus auf ein eigenes Testfenster, Knopf per `BM_CLICK`, Zwischenablage vorher gesichert und danach wiederhergestellt):

| Prüfung | Ergebnis |
|---|---|
| F8 im Spiel | Overlay erscheint |
| Fokus auf eigenes Testfenster | Overlay bleibt sichtbar |
| F8 im Testfenster | Schaltet nicht um |
| „Copy lobby ID“ mit Lobby | Aktiv; Zwischenablage enthält genau die Lobby-ID, Knopf zeigt „Copied“ |
| Minimieren, Wiederherstellen | Verborgen, danach wieder sichtbar |
| F8 im Spiel | Verbirgt das Overlay |

Danach Sitzung mit `Stop-Session.ps1` beendet. Nicht geprüft: Verdecken durch andere Anwendungen nur per Fensterlogik, kein Bildvergleich.

### Sichtbare Spielabnahme (03.11.2026)

Nach Freigabe der vorher fremd belegten Sitzung eine eigene Sitzung ausschließlich mit `Start-Session.ps1 -Build -Mod`/CrashGuard gestartet, ohne `-unattended`. Verwendet wurde die geprüfte Entwicklungskopie von Build `26187885`, nur in der lokalen Worktree-Konfiguration aktiviert. UI-Code im getesteten Release-Build: `d9fcb36`; das danach übernommene `main` änderte daran nichts. Host und Client waren in der `MetaBase` verbunden, auf beiden Seiten `players=2`, beim Host `clients=1`. Beide Prozesspfade zeigten auf die eingefrorene Kopie; beide Mod-Logs bestätigten den Build, den gesperrten Crash-Reporter und „Overlay bereit“.

| Prüfung, jeweils Host und Client | Ergebnis |
|---|---|
| F8 aus dem Spielfenster | Eigenes Overlay erscheint, ohne den Fokus zu übernehmen; das Overlay der anderen Instanz bleibt verborgen |
| Klick in die Lobby-Eingabe, danach Tab | Fokus liegt auf der Eingabe; Tab überspringt die vier deaktivierten Lobby-Knöpfe und bleibt beim einzigen verfügbaren Eingabefeld |
| F8 bei fokussiertem Overlay | Verbirgt das Overlay und gibt den Fokus an das eigene Spiel zurück; erneutes F8 öffnet wieder |
| Tatsächlicher Klick auf das Fenster-X | Verbirgt nur das Overlay, Spiel bleibt aktiv und fokussiert; Wiederöffnen mit F8 funktioniert |
| Wechsel Host ↔ Client | Nur das eingeschaltete Overlay der gerade aktiven Instanz ist sichtbar |
| Fokus auf unabhängiges, eigens erzeugtes Testfenster | Damals: beide Overlays verschwinden (seit `overlay-fokus` bleiben sie sichtbar). F8 dort schaltet keines um; nach Rückkehr bleiben die vorher eingeschalteten Zustände erhalten |
| Spielfenster verschieben | Overlay folgt der oberen rechten Ecke des Clientbereichs |
| Minimieren und Wiederherstellen | Eigenes Overlay verschwindet und erscheint nach Wiederherstellung/Fokus erneut. Wird automatisch die andere Spielinstanz aktiv, darf deren eigenes eingeschaltetes Overlay erscheinen |
| Wechsel zwischen Monitoren mit 150 % und 100 %, danach zurück | Beide Overlays bleiben passend positioniert und lesbar; Fensteraufnahmen bei beiden Skalierungen visuell geprüft, keine abgeschnittenen Steuerelemente. Die Spielprozesse melden 96 logische DPI, Windows skaliert auf dem 150-%-Monitor |
| Zustand ohne Phase-3-Backend | „Netzwerk noch nicht angebunden“, Rolle „Keine“, unbekannter Ping/Lobby „-“. Alle vier Lobby-Knöpfe deaktiviert; kein vorgetäuschter Steam-Beitritt |
| Zustand nach den Prüfungen | Beide Instanzen weiterhin in der `MetaBase` verbunden; keine Fehler in ihren Mod-Logs |

Anschließend nur die eigene Sitzung mit `Stop-Session.ps1` beendet und die Test-Mod entfernt. `Test-Setup.ps1` bestand erneut, alle 54 eingefrorenen Originaldateien unverändert. Bilder, Fenster-/Prozessdaten und die lokalen Prüfscripte bleiben privat unter `research/local/session`, nicht im öffentlichen Repo. Der Phase-2-Overlay-Punkt ist damit abgeschlossen; die Game-Adapter-Schicht bleibt separat offen.

**Messhinweise:** Erste `PrintWindow`-Aufnahmen waren wegen der DPI-Virtualisierung unvollständig und wurden nicht als visuelle Abnahme verwendet. Die geprüften Aufnahmen stammen anschließend ausschließlich aus dem sichtbaren Rechteck des eigenen Overlays mit DPI-korrekten Koordinaten. Eine anfangs zu strenge Minimier-Assertion erwartete beide Overlays verborgen; Windows aktivierte aber korrekt die andere Spielinstanz. Der Wiederholungstest prüfte daher gezielt das Overlay des minimierten Spiels und bestand. Keine Änderung am produktiven UI-Code erforderlich.

**Nicht abgenommen:** exklusives Vollbild (nicht unterstützt), Steam-/Internet-Verbindung, ein echter Lobby-Backend-Aufruf oder eine blockierende Gameplay-Eingabesperre. Der Test war eine Overlay-Abnahme in der `MetaBase`, kein Missions-/Run-Nachweis und keine Bestätigung, dass der Spiel-Coop bereits im Netzwerkmodul der Mod umgesetzt ist.
