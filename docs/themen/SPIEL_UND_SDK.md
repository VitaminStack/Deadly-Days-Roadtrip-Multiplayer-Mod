# Spiel, SDK und Systeme, die die Mod respektiert

Gilt für Build `26786272`.

## Überblick

- Unterstützt wird nur Spiel-Build `26786272` (Patch 1.0.3). Auf jedem anderen Build setzt die Mod keine Patches, siehe [Offsets](../OFFSETS.md).
- Das Spiel läuft auf Unreal Engine 5.8. Das SDK für Offsets und Klassen erzeugt Dumper-7 lokal; es gehört nie ins Repo.
- Die Mod sperrt im Coop Erfolge, Bestenlisten, Telemetrie und Absturzberichte an den Hersteller und schreibt eigene Spielstände, damit normale Spielstände unberührt bleiben.

## Build-Erkennung und Start

- Die Mod erkennt den Build am Fingerabdruck aus dem Exe-Header (`TimeDateStamp`, `SizeOfImage`), nicht an Steam-Dateien. Ist er unbekannt, loggt sie ihn und bleibt aus (`src/Core/Version.cpp`).
- Reihenfolge beim Start: Build-Prüfung, Hooks, Umleitung der Spielstände, dann `Core::Protection` mit Crash-Reporter-Sperre, Sperre der Berichtsziele und Steam-Sperre. Scheitert ein Schritt, bleibt die Mod aus; Game, Net, Sync und UI starten nicht (`src/Mod/Mod.cpp`, `src/Core/Protection.cpp`).
- Nach dem Start prüft `Core::ReleaseFeed` einmal im Hintergrund einen signierten Release-Feed und nennt in der Statuszeile ein passendes Update oder eine zurückgenommene Version. Es installiert nichts und schaltet keinen Build frei. Ohne eingetragenen Schlüssel und Adresse bleibt die Prüfung aus, siehe [Core-README](../../src/Core/README.md#release-feed-corereleasefeedh).
- Das SDK erzeugt der eigene Dumper-7-Fork aus dem Submodul `third_party/Dumper-7` mit `tools/dumper7/Build-Dumper7.ps1`; Upstream stürzt unter UE 5.8 am geänderten `FFieldClass`-Layout ab. Gedumpt wird während einer laufenden Mission, weil nur geladene Blueprint-Klassen erfasst werden.

## Sperren

- Erfolge und Bestenlisten: `Core::SteamStats` sperrt die schreibenden Methoden von `ISteamUserStats` (`SetAchievement`, `IndicateAchievementProgress`, `SetStat*`, `UpdateAvgRateStat`, `StoreStats`, `UploadLeaderboardScore`, `AttachLeaderboardUGC`); Lesen und Anzeigen bleiben. Den vtable-Platz liest sie aus den flachen Exporten `SteamAPI_ISteamUserStats_*`, ohne Spiel-Offsets.
- Die Steam-Sperre greift, bevor das Spiel die Schnittstelle bekommt: Ein Hook auf `SteamInternal_FindOrCreateUserInterface` gibt `STEAMUSERSTATS_INTERFACE_VERSION013` nur gesperrt heraus, andere Versionen gar nicht. Ist `steam_api64.dll` noch nicht geladen, richtet ein Hook auf `LoadLibraryExW` die Sperre beim Laden ein; scheitert das, scheitert das Laden und das Spiel läuft ohne Steam.
- Telemetrie, zwei Schichten: `Game::TelemetryAdapter` schaltet an den Klassen-Defaultobjekten `bEnabled` und `bAttachSaveFile` (`DDBalanceTelemetrySettings`) sowie `bEnableAutomaticCorruptedSaveReports` ab. `Core::ReportHosts` lässt ohne Spiel-Offsets die Namensauflösung für `codecks.io`, `pixelsplit.games`, `deadlydays.layerapps.com` und `ddrweekly.deadlydays.com` samt Unternamen scheitern. Das deckt Spielstand-Analytics und das Bug-Report-Formular ab; die Weekly-Challenge bleibt mit Mod gesperrt wie Erfolge und Bestenlisten.

## Spielstände der Mod

- `Game::SaveRedirect` hängt sich an die Datei-APIs von Windows (`kernelbase`, `MoveFileW` aus `kernel32`) und leitet jeden Pfad unter `<Saved>\SaveGames` nach `<Saved>\SaveGames_DDCoop` um, ohne Spiel-Offsets. Erfasst werden die Wurzeln aus `-UserDir`, `%LOCALAPPDATA%\DDSurvivors` und neben `Binaries`. Eine Slot-Umleitung reicht nicht, weil der SaveManager Namen für Sicherungen und `_tmp`-Dateien selbst baut.
- Lässt sich ein `SaveGames`-Pfad nicht auflösen, lehnt die Mod den Aufruf mit `ERROR_ACCESS_DENIED` ab. Fehlt ein Hook, nimmt sie die übrigen zurück und startet nicht. Ohne Mod-DLL, mit `enabled=false` oder auf unbekanntem Build gibt es keine Umleitung.
- Fehlt `SaveGames_DDCoop` beim ersten Start, kopiert die Mod die `.sav`-Dateien der obersten Ebene einmal hinein, ohne zu überschreiben (abschaltbar mit `copy_normal_saves=false`). Mod-Runs, auch allein gespielt, landen nie im normalen Stand; so kann das Spiel Erfolge daraus nicht später ohne Mod nachmelden.

## Code

| Datei | Aufgabe | Test |
|---|---|---|
| `src/Game/AddressMap.h`, `src/Game/Offsets.h`, `src/Game/SdkChecks.cpp` | RVAs und Feld-Offsets für `26786272`, Prüfung gegen das lokale SDK beim Bauen | `tests/GameTests/AddressMapTests.cpp` |
| `src/Game/PatchSignatures.inc`, `tools/patch_signatures.py`, `tools/check_patch_registry.py` | Prüfbytes jeder Patch-Stelle | `tests/test_patch_signatures.py`, `tests/test_patch_registry.py` |
| `src/Core/CrashReports.cpp`, `src/Core/ReportHosts.cpp`, `src/Game/TelemetryAdapter.cpp` | Absturzberichte und Telemetrie an den Hersteller sperren | `tests/CoreTests/CrashReportsTests.cpp`, `tests/CoreTests/ReportHostsTests.cpp`, `tests/GameTests/TelemetryAdapterTests.cpp` |
| `src/Core/ReleaseFeed.cpp` | Signierter Release-Feed: Update anbieten, Rücknahmen melden | `tests/CoreTests/ReleaseFeedTests.cpp` |
| `src/Core/SteamStats.cpp` | Erfolge und Bestenlisten im Coop sperren | `tests/CoreTests/SteamStatsTests.cpp` |
| `src/Game/SaveRedirect.cpp`, `src/Game/SavePaths.h` | Eigene Spielstände der Mod | `tests/GameTests/SavePathsTests.cpp` |
| `src/Game/TutorialAdapter.cpp` | Tutorial-Hinweise im Coop | `tests/GameTests/TutorialAdapterTests.cpp` |
