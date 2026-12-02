#include <doctest.h>

#include "Game/BusFloorPolicy.h"

using namespace Game::Patches;

TEST_CASE("Boden am Bus zählt nur nahe unter dem Busort")
{
    CHECK(FloorAtBus(true, 50, 0));
    CHECK(FloorAtBus(true, 50, 50 - BusFloorMaxDrop));
    CHECK_FALSE(FloorAtBus(true, 50, 49 - BusFloorMaxDrop)); // tiefere Ebene, nicht der Boden am Bus
    CHECK_FALSE(FloorAtBus(false, 50, 0));
    CHECK_FALSE(FloorAtBus(true, 50, 51 + BusFloorProbeAbove));
}

TEST_CASE("Nur Spielerfiguren nahe am Bus kommen auf die Schonliste der Freiräumung")
{
    // Zweite Figur neben der ersten am Bus, auch übereinander gesetzt.
    CHECK(KeepFigureAtBus(0, 0, 0));
    CHECK(KeepFigureAtBus(-250, -250, 40));
    CHECK(KeepFigureAtBus(BusKeepFigureRange, 0, 0));
    // Gemessen im Labyrinth: Client-Figur beim Busplatz des Hosts noch am Startpunkt (3467, -399, 952), Bus bei (-250, 9350, 50).
    CHECK_FALSE(KeepFigureAtBus(3467 - -250, -399 - 9350, 952 - 50));
    CHECK_FALSE(KeepFigureAtBus(0, 0, BusKeepFigureRange + 1));
}

TEST_CASE("Halten am Bus nur ohne Boden und höchstens bis zur Grenze laufender Weltzeit")
{
    // Boden schon beim Busplatz und Welt läuft: nie halten, Verhalten wie ohne Mod.
    CHECK(NextBusHold(false, true, true, 0) == BusHold::Done);
    CHECK(NextBusHold(false, false, true, 0) == BusHold::Hold);
    CHECK(NextBusHold(true, false, true, BusFloorHoldLimitMs - 1) == BusHold::Hold);
    CHECK(NextBusHold(true, true, true, 120) == BusHold::Release);
    // Ohne Boden nie länger als die Grenze laufender Weltzeit.
    CHECK(NextBusHold(true, false, true, BusFloorHoldLimitMs) == BusHold::GiveUp);
    CHECK(NextBusHold(false, false, true, BusFloorHoldLimitMs) == BusHold::Done);
}

TEST_CASE("In der Ladepause hält die Figur am Bus, auch mit Boden")
{
    // Live 01.12.: Busplatz in der Ladepause, beide Figuren fielen kurz nach ihrem Ende.
    CHECK(NextBusHold(false, true, false, 0) == BusHold::Hold);
    CHECK(NextBusHold(true, true, false, 0) == BusHold::Hold);
    CHECK(NextBusHold(true, false, false, BusFloorHoldLimitMs * 10) == BusHold::Hold);
    // Erst wenn die Welt wieder läuft und Boden da ist, loslassen.
    CHECK(NextBusHold(true, true, true, 0) == BusHold::Release);
}

TEST_CASE("Losgelassen wird über dem Boden, nicht im Boden")
{
    // Busort Z 50, Boden Z 0, halbe Höhe 88: die Kapsel stünde 38 im Boden.
    CHECK(BusStandZ(0, 88) == doctest::Approx(88 + BusFloorStandGap));
    CHECK(BusStandZ(10, 88) > 10 + 88);
}

TEST_CASE("Durchgefallen erst deutlich unter dem Stand")
{
    CHECK_FALSE(BusFellThrough(90, 90));
    CHECK_FALSE(BusFellThrough(90 - BusFloorMaxDrop, 90));
    CHECK(BusFellThrough(89 - BusFloorMaxDrop, 90));
    CHECK(BusFellThrough(-6, 90 + BusFloorMaxDrop));
}

TEST_CASE("Auffangen nach dem Loslassen nur in der Messung und begrenzt oft")
{
    CHECK(CatchAtBus(true, 0, 0));
    CHECK(CatchAtBus(true, BusFloorMaxCatches - 1, BusFloorTraceMs - 1));
    CHECK_FALSE(CatchAtBus(false, 0, 0));
    CHECK_FALSE(CatchAtBus(true, BusFloorMaxCatches, 0));
    CHECK_FALSE(CatchAtBus(true, 0, BusFloorTraceMs));
}

TEST_CASE("Messung am Bus endet nach stetem Gehen oder an der Zeitgrenze")
{
    CHECK_FALSE(BusFloorTraceOver(0, 0));
    CHECK_FALSE(BusFloorTraceOver(BusFloorSteadyFrames - 1, BusFloorTraceMs - 1));
    CHECK(BusFloorTraceOver(BusFloorSteadyFrames, 10));
    CHECK(BusFloorTraceOver(0, BusFloorTraceMs));
}
