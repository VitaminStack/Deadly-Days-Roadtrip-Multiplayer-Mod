#pragma once

#include <cstdint>

// opt-blut: Regeln der Tod-Effekte beim Client, ohne Spielzugriff und damit testbar. Der Host spielt Blut und Fleisch in seiner
// Sterbe-Ability, der Client spielt sie lokal, sobald der native zuverlässige Multicast Multi_OnDie eines Gegners ankommt.
// client-treffer-blut: Das Treffer-Blut (HitVfx) spawnt beim Host nur der Treffer-Override; der Client spawnt es zu Treffern,
// die der Host in der Schadenszahl-Nachricht markiert.
namespace Game
{
// Obergrenze je Mod-Tick gegen Wellenlast; überzählige Tode bleiben ohne Effekt (rein kosmetisch).
inline constexpr int BloodMaxPerTick = 16;
// Derselbe Gegner innerhalb dieser Zeit gilt als doppelte Zustellung. Gepoolte Gegner sterben später erneut und bekommen dann
// wieder Effekte, darum kein dauerhaftes „einmal je Objekt“.
inline constexpr uint64_t BloodRepeatMs = 1000;

// Wahr, wenn derselbe Gegner zuletzt LastMs (0: nie) und damit eben schon Effekte bekam.
constexpr bool BloodRecent(uint64_t LastMs, uint64_t NowMs)
{
    return LastMs != 0 && NowMs >= LastMs && NowMs - LastMs < BloodRepeatMs;
}

// Wahr, wenn der Client die nativen Tod-Effekte eines Gegners jetzt lokal abspielen soll. Der Host nie, er hat sie schon.
constexpr bool BloodShouldPlay(bool Client, bool Enemy, bool Alive, bool Recent, int PlayedThisTick)
{
    return Client && Enemy && Alive && !Recent && PlayedThisTick < BloodMaxPerTick;
}

// client-treffer-blut: Obergrenze für Treffer-Blut je Mod-Takt; ein Takt bringt höchstens 64 gemeldete Treffer.
inline constexpr int HitBloodMaxPerTick = 32;
// Obergrenze der Blut-Skala in 0xA00; die Partikelzahl wächst linear mit ihr.
inline constexpr float MaxHitBloodScale = 100.f;

// Wahr für eine Skala, die 0xA00 tragen darf. Der Host markiert einen Treffer mit anderer Skala nicht, damit ein einzelner Wert
// nicht das ganze Paket ungültig macht.
constexpr bool HitBloodScaleValid(float Scale)
{
    return Scale == Scale && Scale >= 0.f && Scale <= MaxHitBloodScale; // NaN ist sich selbst ungleich
}

// Wahr, wenn der Client das Treffer-Blut eines vom Host gemeldeten Treffers lokal spawnen soll: Der Host hat es gespawnt
// (Marke), das Ziel ist beim Client ein lebender Gegner mit HitVfx, die Obergrenze ist nicht erreicht.
constexpr bool HitBloodShouldPlay(bool Client, bool Marked, bool Enemy, bool Alive, bool HasVfx, int PlayedThisTick)
{
    return Client && Marked && Enemy && Alive && HasVfx && PlayedThisTick < HitBloodMaxPerTick;
}

// Host: Index des jüngsten Eintrags, der denselben Gegner meint und noch keine Blut-Marke hat, sonst -1. Der native
// Treffer-Override ruft zuerst den Schadenszahl-Handler (dort wird der Treffer gemerkt) und erst danach den VFX-Spawner, der
// passende Eintrag ist also der jüngste dieses Gegners.
template <typename Entries, typename Same, typename Marked>
constexpr int LatestUnmarkedHit(const Entries& List, int Count, Same IsSame, Marked IsMarked)
{
    for (int Index = Count - 1; Index >= 0; --Index)
        if (IsSame(List[Index]))
            return IsMarked(List[Index]) ? -1 : Index;
    return -1;
}
}
