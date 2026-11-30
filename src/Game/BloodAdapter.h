#pragma once

#include <cstdint>

// client-treffer-blut: Blut bei Treffern beim Client. Der Host spawnt das Treffer-Blut (AEnemyBase.HitVfx) nur in seinem
// Treffer-Override; er markiert den Treffer in der Schadenszahl-Nachricht 0xA00 samt Skala (DamageHitBlood), der Client spawnt es
// mit demselben nativen Spawner an seiner Kopie des Gegners. Nur Game Thread. Befund: docs/faelle/client-treffer-blut.md
namespace Game
{
// Client: Treffer-Blut an Enemy (0: Ziel unbekannt oder abgebaut) mit der Skala des Hosts. Prüft Klasse, Lebendigkeit, HitVfx und die Obergrenze je Takt selbst
// und zählt Auslassungen.
void PlayHitBlood(uintptr_t Enemy, float Scale);
}
