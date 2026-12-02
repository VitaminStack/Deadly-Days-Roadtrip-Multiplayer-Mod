#pragma once
#include <cstdint>
#include <optional>
#include <vector>

// NetGUIDs aus der Tabelle des NetDrivers. Nur Game Thread. Originale UE-NetGUIDs, niemals Prozess-/FName-Indizes uebertragen.
// Der Cache wächst über die Sitzung auf mehr als 100 000 Slots, darum sucht kein Aufrufer ihn selbst durch: Ein Abbild mit
// Suche in beide Richtungen wird nur bei Fehltreffern und höchstens einmal je Takt nachgeführt (NetworkObjectsPolicy.h).
// Ist der Cache nicht lesbar, steht der Grund einmal im Log ("Netz-GUIDs: Lesen abgebrochen") und jede Abfrage liefert "nichts".
namespace Game
{
struct NetworkObject { uint64_t Guid; uintptr_t Object; };

// NetGUID eines Objekts, 0 ohne NetGUID.
uint64_t NetworkGuidFor(uintptr_t Object);

// Lebendes Objekt zu einer NetGUID, 0 wenn unbekannt oder abgebaut.
uintptr_t NetworkObjectFor(uint64_t Guid);

// GUID-Cache des NetDrivers der aktuellen Welt, 0 ohne Netzsitzung. Schlüssel für gemerkte NetGUIDs (NetworkObjectsPolicy::GuidMemo).
uintptr_t NetworkGuidCache();

// Alle lebenden Objekte mit NetGUID, für die Match wahr ist, in der Reihenfolge der Tabelle. Match wird je Eintrag nur einmal
// gefragt, darf also nur von der Klasse abhängen. nullopt = Tabelle nicht lesbar, nicht "keine Objekte".
using NetworkMatch = bool (*)(uintptr_t Object);
std::optional<std::vector<NetworkObject>> WatchNetworkObjects(NetworkMatch Match);
}
