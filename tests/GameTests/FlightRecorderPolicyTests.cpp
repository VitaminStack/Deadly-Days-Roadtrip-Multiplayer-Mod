#include <doctest.h>

#include "Game/FlightRecorderPolicy.h"

using namespace Game::FlightRecorder;

TEST_CASE("Flugschreiber: gleichmäßiges Laufen ist unauffällig")
{
    Track State;
    CHECK(Step(State, {0, 0}, FigureLimits) == StepKind::Quiet);
    for (int i = 1; i < 10; ++i)
        CHECK(Step(State, {i * 10.0, 0}, FigureLimits) == StepKind::Normal);
}

TEST_CASE("Flugschreiber: Stillstand und Zittern unter einer Einheit zählen nicht")
{
    Track State;
    CHECK(Step(State, {0, 0}, FigureLimits) == StepKind::Quiet);
    CHECK(Step(State, {0.4, 0}, FigureLimits) == StepKind::Quiet);
    CHECK(Step(State, {0.2, 0}, FigureLimits) == StepKind::Quiet);
}

TEST_CASE("Flugschreiber: Rücksprung gegen die Laufrichtung")
{
    Track State;
    Step(State, {0, 0}, FigureLimits);
    Step(State, {20, 0}, FigureLimits);
    CHECK(Step(State, {40, 0}, FigureLimits) == StepKind::Normal);
    CHECK(Step(State, {-200, 0}, FigureLimits) == StepKind::Back);
}

TEST_CASE("Flugschreiber: kleiner Schritt zurück bleibt unter der Grenze")
{
    Track State;
    Step(State, {0, 0}, FigureLimits);
    Step(State, {20, 0}, FigureLimits);
    CHECK(Step(State, {10, 0}, FigureLimits) == StepKind::Normal);
}

TEST_CASE("Flugschreiber: großer Schritt in Laufrichtung ist ein Sprung")
{
    Track State;
    Step(State, {0, 0}, FigureLimits);
    Step(State, {20, 0}, FigureLimits);
    CHECK(Step(State, {400, 0}, FigureLimits) == StepKind::Large);
}

TEST_CASE("Flugschreiber: erster Schritt nach Stillstand ist kein Rücksprung")
{
    Track State;
    Step(State, {0, 0}, FigureLimits);
    CHECK(Step(State, {-50, 0}, FigureLimits) == StepKind::Normal);
}

TEST_CASE("Flugschreiber: Umkehr des Blickorts hat eine feinere Grenze")
{
    Track State;
    Step(State, {0, 0}, ViewLimits);
    Step(State, {8, 0}, ViewLimits);
    CHECK(Step(State, {-4, 0}, ViewLimits) == StepKind::Back);
}

TEST_CASE("Flugschreiber: Reset vergisst die Richtung")
{
    Track State;
    Step(State, {0, 0}, FigureLimits);
    Step(State, {20, 0}, FigureLimits);
    State = {};
    CHECK(Step(State, {-500, 0}, FigureLimits) == StepKind::Quiet);
}

TEST_CASE("Flugschreiber: Lücke im Takt")
{
    CHECK_FALSE(IsGap(16.0));
    CHECK_FALSE(IsGap(GapMs));
    CHECK(IsGap(GapMs + 1));
}

TEST_CASE("Flugschreiber: Ereignisse je Minute begrenzt")
{
    EventBudget Budget;
    for (int i = 0; i < MaxEventsPerMinute; ++i)
        CHECK(Budget.Take(1000));
    CHECK_FALSE(Budget.Take(1000));
    CHECK(Budget.Dropped == 1);
    CHECK(Budget.Take(1000 + 60000));
}
