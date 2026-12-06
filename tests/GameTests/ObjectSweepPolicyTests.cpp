#include <doctest.h>

#include <vector>

#include "Game/ObjectSweepPolicy.h"

using Game::ObjectSweep;
using Game::StepSweep;

TEST_CASE("Objekt-Durchlauf: jeder Index genau einmal, verteilt auf Slices Takte")
{
    ObjectSweep Sweep;
    std::vector<int> Seen(1000, 0);
    int Steps = 0;
    for (bool Done = false; !Done; ++Steps)
    {
        const auto Step = StepSweep(Sweep, 1000, 16, 0, 1000);
        CHECK(Step.First == (Steps == 0));
        for (int32_t Index = Step.Begin; Index < Step.End; ++Index)
            ++Seen[Index];
        Done = Step.Last;
    }
    CHECK(Steps == 16);
    for (const int Count : Seen)
        CHECK(Count == 1);
}

TEST_CASE("Objekt-Durchlauf: neuer Durchlauf erst nach dem Intervall, Zuruecksetzen startet sofort")
{
    ObjectSweep Sweep;
    CHECK(StepSweep(Sweep, 10, 1, 5000, 1000).Last);
    const auto Waiting = StepSweep(Sweep, 10, 1, 5999, 1000);
    CHECK(Waiting.Begin == Waiting.End);
    CHECK_FALSE(Waiting.First);
    CHECK_FALSE(Waiting.Last);
    CHECK(StepSweep(Sweep, 10, 1, 6000, 1000).First);
    Sweep = {};
    CHECK(StepSweep(Sweep, 10, 1, 6001, 1000).First);
}

TEST_CASE("Objekt-Durchlauf: Ruhe ohne Suche haelt den naechsten Durchlauf ein Intervall zurueck")
{
    ObjectSweep Sweep;
    CHECK_FALSE(Game::SweepResting(Sweep, 0, 1000));
    Game::RestSweep(Sweep, 2000);
    CHECK(Game::SweepResting(Sweep, 2999, 1000));
    CHECK_FALSE(Game::SweepResting(Sweep, 3000, 1000));
    // Ein laufender Durchlauf ruht nie und bricht beim Ausruhen ab.
    CHECK_FALSE(StepSweep(Sweep, 100, 4, 3000, 1000).Last);
    CHECK_FALSE(Game::SweepResting(Sweep, 3001, 1000));
    Game::RestSweep(Sweep, 3001);
    CHECK(Game::SweepResting(Sweep, 3500, 1000));
    CHECK(StepSweep(Sweep, 100, 4, 4001, 1000).Begin == 0);
}

TEST_CASE("Objekt-Durchlauf: Array waechst oder schrumpft mitten im Durchlauf")
{
    ObjectSweep Sweep;
    auto Step = StepSweep(Sweep, 100, 4, 0, 1000);
    CHECK(Step.Begin == 0);
    CHECK(Step.End == 25);
    // Wachsen: Stuecke werden groesser, der Durchlauf reicht bis zum neuen Ende.
    Step = StepSweep(Sweep, 200, 4, 0, 1000);
    CHECK(Step.Begin == 25);
    CHECK(Step.End == 75);
    // Schrumpfen unter den Cursor: Durchlauf endet ohne Arbeit.
    Step = StepSweep(Sweep, 50, 4, 0, 1000);
    CHECK(Step.Begin == 50);
    CHECK(Step.End == 50);
    CHECK(Step.Last);
}

TEST_CASE("Objekt-Durchlauf: leeres Array endet sofort")
{
    ObjectSweep Sweep;
    const auto Step = StepSweep(Sweep, 0, 16, 0, 1000);
    CHECK(Step.First);
    CHECK(Step.Last);
    CHECK(Step.Begin == Step.End);
}
