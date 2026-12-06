# waffensound-takt-missionsstart: Der Takt Waffensound hielt beim Missionsstart Frames über 8 ms auf

## Reproduktion

`tools/spike/Run-Route.ps1 -Start -Days 1 -StayLast -Godmode` (Seed `20795`, Tag 1), danach in beiden Mod-Logs `Takt: Waffensound` suchen.

## Belege

- [Belegt] Build `26786272`, Spieltest zu #422 (Seed `20795`, Chinatown-Tag): `Waffensound` 11,0–12,4 ms am Host und 12,7–14,8 ms am Client, zwei Messpunkte um den Missionsstart (Issue #451).
- [Belegt] Ursache: `TickWeaponSounds` verwarf bei jedem Weltwechsel die aufgelösten Funktionen und suchte sie im selben Takt mit drei `FindObject` und einem `FindNamed` über das Objekt-Array neu. Basislauf mit dem alten Code und einer Logzeile vor der Suche, zweimal: `Diag: Waffensound sucht Funktionen` und im selben Frame `Takt: Waffensound` mit 9,2 und 8,7 ms am Host sowie 15,9 und 21,4 ms am Client.
- [Belegt] Fix (`ResolveFunctions`): einmal je Start über `Reflection::Function`, das FMOD-Defaultobjekt über `UClass::ClassDefaultObject`; beim Weltwechsel wird nur der Zustand der Welt verworfen. Drei Läufe Seed `20795` bis in Tag 1 und 90 s Kampf: keine `Takt: Waffensound`-Meldung an Host und Client, weder in der MetaBase noch beim Missionsstart.
- [Belegt] In denselben drei Läufen meldet der Client 72/72, 62/62 und 76/76 Schüsse mit Sound und 6/6, 4/4 und 6/6 gespielte Nachladesounds. Der Host meldet 4, 4 und 6 gesendete Nachladesounds, jeweils 0 ohne NetGUID.

## Hypothesen

- [Vermutung] `Sync-Waffensound` meldete in einem von drei Läufen 13,7 ms beim ersten Nachladesound des Clients. Unter-Scopes um `NetworkObjectFor` und den Aufruf von `PlayReloadSound` blieben im nächsten Lauf still. Wahrscheinlich ist es eine einmalige Spitze des ausgelasteten Testrechners, denn viele andere Scopes melden dort dauernd 8–15 ms. Prüfung: bei erneutem Auftreten mit Unter-Scopes messen.

## Nächster Schritt

Spieltest zu zweit: Schüsse und Nachladen beider Figuren hörbar.

## Abnahme

Lokal erfüllt: keine `Takt: Waffensound`-Meldung über drei Läufe; Zähler mit Sound und gespieltem Nachladen. Offen (`spieltest-offen`): Schuss- und Nachladesound beim Client nach Gehör.
