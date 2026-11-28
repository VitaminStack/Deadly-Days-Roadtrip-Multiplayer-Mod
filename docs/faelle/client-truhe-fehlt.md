# client-truhe-fehlt: Eine Truhe des Hosts fehlt beim Client und lässt sich dort nicht öffnen

## Reproduktion

- Live-Test 28.11.2026 abends, zwei PCs, Dev-Build, Mod-Version 24: Beim Host stand auf dem Gehweg einer Straßenkarte
  (`MGP_City_LittleItaly`, Tag `Pizzeria`) eine blau-metallische Kiste mit grünen Leuchtpunkten, kein Airdrop.
  Beim Client fehlte sie an derselben Stelle und ließ sich nicht öffnen. Kein Log beider Seiten nennt sie.
- Ein PC, zwei Instanzen: `DDCOOP_TEST_MAP_PROFILE` auf `MGP_City_LittleItaly`, `Start-Session.ps1 -Mod -Map /Game/Maps/DDDynamic_Map`,
  dann `py tools/spike/objects.py <host-pid> <client-pid> --list Crate,LootSpot,MapLootSpawner`.

## Belege

- [Belegt, SDK 26786272] Truhenarten: `ACrate` (nativ) mit `BP_MAIN_lootbox2_C` und dessen Varianten `BP_INST_lootbox1_C`,
  `BP_INST_lootcardboard_C`, `BP_INST_lootmilitaryCrate_C`, `BP_INST_loottoolbox_C`; dazu `ARewardChest` mit `BP_Airdrop_Lootable_C`
  und `BP_CommunityAirdrop_Lootable_C` (Airdrops, eigener Pfad). `BP_MAIN_lootbox2_C` trägt einen Child Actor `ChestLootSpot`
  (`BP_ChestLootSpot_C`, ein `ALootSpot`). Erzeuger ist vermutlich `BP_MapCratesSpawner_C` (`AMapLootSpawner`).
- [Belegt, SDK] `ACrate.bIsOpened` und `ALootSpot`-Felder tragen kein `Net`; `ACrate` repliziert im Default-Objekt nicht (Archiv, Abschnitt
  „Replizierende Klassen“).

## Hypothesen

- [Vermutung] Die Kisten erzeugt nur der Host (`AMapLootSpawner` nach Kartenaufbau und NavMesh), und sie replizieren nicht. Dann fehlen sie
  beim Client ganz. Prüfung: Liste beider Seiten mit `objects.py --list`.
- [Vermutung] Die Unterdrückung replizierter Child Actors (`MapPatches.cpp`) oder der PowerUp-Patch trifft diese Kisten. Prüfung: Kisten
  sind keine Child Actors der Parzellen und `BP_ChestLootSpot_C` repliziert nicht, also greift die Sperre nicht; Messung bestätigt.

## Nächster Schritt

Zwei Instanzen in `MGP_City_LittleItaly`, Kisten beider Seiten mit Rolle, Replikation und Position vergleichen.

## Abnahme

Der Client sieht jede Truhe des Hosts am selben Ort und kann sie öffnen, den Inhalt bucht nur der Host; auf einem PC mit zwei Instanzen belegt.
