#pragma once

// opt-haende-vorschau-items, nur beim Client und nur auf dem Game Thread: spiegelt die Hände-Wirkungen der Items (Abzug je
// Rucksackfeld von Hantel und Hand des Blutes, Buff "Hände ignorieren" der Plasmahand) aus dem Rucksack-Stand aller Spieler, damit
// InventoryEffectHelperLibrary.GetHandsRequiredForItem beim Client so rechnet wie beim Host. Regel in HandEffectPolicy.h.
namespace Game::HandEffect
{
// Gleicht ab, wenn sich der Rucksack-Stand oder die Welt geändert hat (Force: immer). Ohne Netz-Client nichts.
void Reconcile(bool Force = false);
}
