#include <doctest.h>

#include <array>
#include <limits>

#include "Game/BloodPolicy.h"

using namespace Game;

TEST_CASE("opt-blut: nur der Client spielt Tod-Effekte, nur für lebende Gegner")
{
    CHECK(BloodShouldPlay(true, true, true, false, 0));
    CHECK_FALSE(BloodShouldPlay(false, true, true, false, 0)); // Host hat sie schon aus der Sterbe-Ability
    CHECK_FALSE(BloodShouldPlay(true, false, true, false, 0)); // Multi_OnDie eines Spielers
    CHECK_FALSE(BloodShouldPlay(true, true, false, false, 0)); // freigegeben oder Garbage
}

TEST_CASE("opt-blut: doppelte Zustellung und Obergrenze je Tick")
{
    CHECK_FALSE(BloodShouldPlay(true, true, true, true, 0));
    CHECK(BloodShouldPlay(true, true, true, false, BloodMaxPerTick - 1));
    CHECK_FALSE(BloodShouldPlay(true, true, true, false, BloodMaxPerTick));
}

TEST_CASE("opt-blut: derselbe Gegner gilt nur kurz als doppelt, gepoolte Gegner sterben später erneut")
{
    CHECK_FALSE(BloodRecent(0, 5000));
    CHECK(BloodRecent(5000, 5000));
    CHECK(BloodRecent(5000, 5000 + BloodRepeatMs - 1));
    CHECK_FALSE(BloodRecent(5000, 5000 + BloodRepeatMs));
    CHECK_FALSE(BloodRecent(9000, 5000)); // Uhr zurück: nicht unterdrücken
}

TEST_CASE("client-treffer-blut: Treffer-Blut nur beim Client, nur markiert, nur an lebenden Gegnern mit HitVfx")
{
    CHECK(HitBloodShouldPlay(true, true, true, true, true, 0));
    CHECK_FALSE(HitBloodShouldPlay(false, true, true, true, true, 0)); // Host hat es schon gespawnt
    CHECK_FALSE(HitBloodShouldPlay(true, false, true, true, true, 0)); // Host hat es nicht gespawnt (Tag, Flächenschaden)
    CHECK_FALSE(HitBloodShouldPlay(true, true, false, true, true, 0)); // Treffer an einem Spieler oder Objekt
    CHECK_FALSE(HitBloodShouldPlay(true, true, true, false, true, 0)); // Kopie schon weg
    CHECK_FALSE(HitBloodShouldPlay(true, true, true, true, false, 0)); // Gegner ohne HitVfx
    CHECK(HitBloodShouldPlay(true, true, true, true, true, HitBloodMaxPerTick - 1));
    CHECK_FALSE(HitBloodShouldPlay(true, true, true, true, true, HitBloodMaxPerTick));
}

TEST_CASE("client-treffer-blut: nur gültige Skalen gehen in 0xA00")
{
    CHECK(HitBloodScaleValid(0.f));
    CHECK(HitBloodScaleValid(1.f));
    CHECK(HitBloodScaleValid(MaxHitBloodScale));
    CHECK_FALSE(HitBloodScaleValid(-0.01f)); // der Spawner klemmt negative Werte, der Host markiert sie nicht
    CHECK_FALSE(HitBloodScaleValid(MaxHitBloodScale * 2));
    CHECK_FALSE(HitBloodScaleValid(std::numeric_limits<float>::quiet_NaN()));
    CHECK_FALSE(HitBloodScaleValid(std::numeric_limits<float>::infinity()));
}

TEST_CASE("client-treffer-blut: Host markiert den jüngsten gemerkten Treffer des Gegners, nur einmal")
{
    struct Entry
    {
        int Enemy;
        bool Blood;
    };
    std::array<Entry, 4> Ring{{{1, false}, {2, false}, {1, false}, {3, true}}};
    const auto Find = [&Ring](int Enemy, int Count) {
        return LatestUnmarkedHit(
            Ring, Count, [Enemy](const Entry& E) { return E.Enemy == Enemy; }, [](const Entry& E) { return E.Blood; });
    };
    CHECK(Find(1, 4) == 2);
    CHECK(Find(2, 4) == 1);
    CHECK(Find(3, 4) == -1); // jüngster Treffer schon markiert: Spawn ohne Handler-Aufruf
    CHECK(Find(4, 4) == -1); // Gegner nie gemerkt
    CHECK(Find(1, 2) == 0);  // nur die ersten zwei Einträge gelten
    Ring[2].Blood = true;
    CHECK(Find(1, 4) == -1); // nicht auf einen älteren Treffer ausweichen
}
