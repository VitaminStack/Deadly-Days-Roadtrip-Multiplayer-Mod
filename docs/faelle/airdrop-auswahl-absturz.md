# airdrop-auswahl-absturz: Client stürzt ab, wenn sich eine Airdrop-Auswahl ohne Inventar öffnet

## Reproduktion

- Live-Test am 24.11.2026, zwei PCs, Build `26786272`: Beim Client öffnet sich die erste Airdrop-Auswahl der Karte nach dem zweiten
  Händler-Halt ohne Inventar am Panel. Absturz in `ForceUpdateFromComponent`.
- Ein PC, zwei Instanzen, 30.11.2026 (Sitzung `client-treffer-blut`), mit dem Schutz aus dem 24.11.: zwei weitere Abstürze, einmal
  beim Wiederbeitritt (`Restart-Instance.ps1`) in eine offene Auswahl, einmal beim Levelaufstieg auf Stufe 2 bis 3 mit
  `-NetProfile Internet`. Beide Male zuerst „SetupInventory ohne Inventar ausgelassen“, dann `EXCEPTION_ACCESS_VIOLATION` beim Lesen
  von `0x220`, Aufrufliste `0x5966056` ← `0x5A96DEF` ← `0x5A9CA32` ← `0x5980AEB` ← … ← `0x1527C28`.
- Nachstellen ohne Eingaben, ein PC (aus PowerShell):

```powershell
$env:DDCOOP_TEST_MAP_PROFILE='/Game/Map_Generation/Blueprints/MapEvents/TitanBlockage/MGP_TitanBlockage.MGP_TitanBlockage'
powershell -ExecutionPolicy Bypass -File tools/spike/Start-Session.ps1 -Build -Mod -Tunnel Lobby -Godmode -Map /Game/Maps/DDDynamic_Map -NetProfile Internet -Brief
```

  Nach rund 70 s steigt der Host auf Stufe 2, der Airdrop landet und öffnet sich von selbst. Danach `Restart-Instance.ps1 -Brief`
  für den Wiederbeitritt in die offene Auswahl.

## Belege

- [Belegt, Disassembly] Ursache: Die Init des Inventar-Panels (`0x5A92AD0`) läuft einmal, aus `NativeConstruct` (`0x5A7B74E`) und
  zu Beginn von `SetupInventory`, Merker `+0x35D`. Sie holt den Controller (`+0x3C8`), dessen PlayerState (`[+0x2B0]`) und setzt
  daraus Figur (`+0x3B8`), deren `RewardQueueComponent` (`+0x6B0`) und das Inventar (`+0x370`). Fehlt der PlayerState, springt sie
  über diese drei Felder (`0x5A92F9B`) und setzt den Merker trotzdem (`0x5A93020`). Die übrigen Schreiber von `+0x370`
  (`0x5A85552`, `0x5A923A0`) gelten nur dem lokalen Koop (`[Subsystem+0x180]`); beim Netz-Client setzt danach nichts das Inventar.
- [Belegt, Spiel] Beim Client kommt das HUD vor dem PlayerState: Weltwechsel mit „Spieler=0“ beim Wiederbeitritt (30.11., beide Läufe).
  Das Panel `WP_Inventory_Panel` des HUD blieb 100 s ohne Inventar, bis zur ersten Auswahl.
- [Belegt, Disassembly] Absturzstelle: `InventoryComponent::SetRewardItems` (`0x59808C0`) holt dieses Panel (`HUD+0x3D0`) und ruft
  über `0x5A9C9A0` `InventoryPanel::SetupRewardChoices` (`0x5A96860`, Exec-Thunk `0x571C9A0`). Sie lädt bei `0x5A96DE3`
  `[Panel+0x370]` und gibt es an `0x5966050` weiter, das `[Inventar+0x220]` liest. Der Schutz an `SetupInventory` und
  `ForceUpdateFromComponent` deckte diesen Aufrufer nicht ab.
- [Belegt, Disassembly] Die Init erneut laufen zu lassen ginge nicht sauber: Sie bindet `OnConsumableUIInputPressed` und
  `OnUIInputReleased` am Controller mit `Add` (`0x46985F0`, ohne Prüfung auf Doppel); nur die Bindung bei `0x5A92FC6` ist `AddUnique`.
- [Widerlegt] Händler-Halt oder Blueprint-Ereignis während `UpdateIsReward` als Ursache (Vermutung vom 24.11.). Auslöser ist allein
  der späte PlayerState.

## Fix

Die Hooks an `SetupInventory`, `ForceUpdateFromComponent` und neu `SetupRewardChoices` entscheiden über `PanelInventoryStep`
(`src/Game/PatchPolicy.h`): Mit Inventar läuft der Aufruf nativ. Lief die Init ohne PlayerState und sind PlayerState und Figur
(`DDCharacter`, `PawnPrivate` per Reflexion) jetzt da, trägt die Mod Figur, RewardQueue und Inventar so nach, wie die Init sie gesetzt
hätte, mit denselben nativen Suchen (`0x5A58340`, `0x57C01D0`). Sonst entfällt der Aufruf, auch vor der Init: Die ruft `NativeConstruct`
selbst, und die Mod ruft sie nie, weil sie ohne Figur einen Nullzeiger liest (`0x5A92C6D`). Entfällt `SetupRewardChoices`, nimmt
`ShowForClient` die Bearbeitung zurück und öffnet die Auswahl nach 5 s erneut. Die Prüfbytes der Init stehen in
`CheckSetupRewardChoices`; ohne sie trägt die Mod nichts nach. Tests in `tests/GameTests/PatchTests.cpp`.
Testschalter: `DDCOOP_TEST_REWARD_PANEL_SKIP=1` lässt den ersten `SetupRewardChoices` beim Client aus (für den neuen Versuch).

## Messung

Ein PC, zwei Instanzen, Build `26786272`, `-NetProfile Internet` (Mittel 60 ms, 1,3 % Verlust), 30.11.2026, drei Läufe:

| Fall | Client-Log | Ergebnis |
|---|---|---|
| Levelaufstieg, erste Auswahl der Karte (Lauf 1) | „Panel … (WP_Inventory_Panel) aus dem PlayerState ergänzt …“, „Panel beim Client mit 3 Choices geöffnet“ | Auswahl sichtbar („Nimm 1 von 3 Items“), kein Absturz |
| Wiederbeitritt in die offene Auswahl (Lauf 1 und 3) | Weltwechsel „Spieler=0“, 4,5 bis 4,6 s später „aus dem PlayerState ergänzt“, Panel geöffnet | Auswahl sichtbar, kein Absturz |
| Wahl im ergänzten Panel (Lauf 3, `!shop choose 0`, `!shop confirm 0`) | „Client bestätigt im Panel, Wahl=2“, „Host hat Edit … übernommen“; Host: „ins Inventar des Clients gelegt=true“ | Wahl gebucht |
| Neuer Versuch (Lauf 2, Testschalter) | „neuer Versuch folgt“, „Ausgangsstand wiederhergestellt, vollständig=true“, 5,3 s später „Panel beim Client mit 3 Choices geöffnet“ | genau 3 Choices, Wahl gebucht |

Nicht jeder Lauf trifft den Zustand: In Lauf 2 und bei der ersten Auswahl von Lauf 3 hatte das Panel sein Inventar schon (keine Zeile
„ergänzt“); der Wiederbeitritt traf ihn beide Male. In Lauf 2 und 3 scheitert danach das per `!shop confirm` nachgeholte Bestätigen
des Hosts („nach 10 Versuchen nicht übernommen“), mit und ohne Ergänzung gleich; dieselbe Meldung steht in Logs seit dem 21.11.

## Nächster Schritt

Über die Kennung entscheidet der Nutzer (Bestätigungstest-Fehlschlag von `airdrop-auswahl-absturz` oder neue Kennung). Danach
Fallakte auflösen.

## Abnahme

Eine Airdrop-Auswahl ohne Inventar stürzt beim Client nicht mehr ab, und die Auswahl wird danach mit Inventar normal aufgebaut.
Belegt auf einem PC mit zwei Instanzen; dabei geklärt, warum das Panel ohne Inventar kam.
