#pragma once

#include <cstdint>

// busplatz-ohne-boden, Host und Client: Boden unter der eigenen Figur am Busplatz, so wie ihre Bewegungskomponente ihn prüft.
// Die Mod hält die Figur am Busort, solange die Weltzeit steht (Ladepause) oder dort kein Boden ist, setzt sie dann über den
// Boden und fängt sie auf, wenn sie danach doch durchfällt. Regeln ohne Spiel, getestet in tests/GameTests.
namespace Game::Patches
{
constexpr double BusFloorProbeAbove = 150;  // Prüfung beginnt so weit über dem Busort, unter Dach und Ästen
constexpr double BusFloorProbeBelow = 3000; // und reicht so weit darunter
constexpr double BusFloorMaxDrop = 300;     // ein Treffer tiefer unter dem Busort ist nicht der Boden am Bus
constexpr uint64_t BusFloorHoldLimitMs = 5000; // länger laufende Weltzeit nie halten, auch wenn dort nie Boden kommt
constexpr double BusFloorStandGap = 2;         // so weit über dem Boden steht die Kapsel beim Loslassen
constexpr int BusFloorMaxCatches = 3;          // so oft höchstens nach dem Loslassen wieder auffangen
constexpr uint64_t BusFloorTraceMs = 3000;     // Messzeilen je Frame höchstens so lange nach dem Busplatz
constexpr int BusFloorSteadyFrames = 3;        // Messung endet, wenn die Figur so viele Frames auf Boden geht

// Die Freiräumung räumt um jeden geschonten Actor (Kugel um seine Bounds, Tag-Suche im Umkreis 1000). Eine Spielerfigur kommt
// darum nur auf die Schonliste, wenn sie so nahe an einem Actor der Liste des Spiels steht, dass die Freiräumung sie treffen
// könnte. Eine ferne Figur, etwa noch am Startpunkt, räumte sonst dort; im Labyrinth nahm das den Eingang samt Boden am Bus mit.
constexpr double BusKeepFigureRange = 2000;

inline bool KeepFigureAtBus(double Dx, double Dy, double Dz)
{
    return Dx * Dx + Dy * Dy + Dz * Dz <= BusKeepFigureRange * BusKeepFigureRange;
}

// Boden am Bus: ein Treffer nicht weit unter dem Busort.
inline bool FloorAtBus(bool Hit, double BusZ, double ImpactZ)
{
    return Hit && ImpactZ >= BusZ - BusFloorMaxDrop && ImpactZ <= BusZ + BusFloorProbeAbove;
}

enum class BusHold
{
    Done,    // Boden da, ohne gehalten zu haben: nichts tun
    Hold,    // kein Boden: Figur am Busort halten
    Release, // Boden kam, während die Figur gehalten wurde: an den Busort setzen und loslassen
    GiveUp,  // Grenze erreicht ohne Boden: loslassen wie ohne Mod
};

// Holding: die Figur wird schon gehalten. Running: die Weltzeit läuft. RunMs: laufende Weltzeit seit dem Busplatz.
// In der Ladepause immer halten: Live 01.12. fielen beide Figuren kurz nach ihrem Ende vom Busort.
inline BusHold NextBusHold(bool Holding, bool Floor, bool Running, uint64_t RunMs)
{
    if (!Running)
        return BusHold::Hold;
    if (Floor)
        return Holding ? BusHold::Release : BusHold::Done;
    if (RunMs >= BusFloorHoldLimitMs)
        return Holding ? BusHold::GiveUp : BusHold::Done;
    return BusHold::Hold;
}

// Mitte der Kapsel beim Loslassen: knapp über dem Boden. Der Busort (Z 50) liegt sonst mit der halben Höhe 88 im Boden.
inline double BusStandZ(double FloorZ, double HalfHeight)
{
    return FloorZ + HalfHeight + BusFloorStandGap;
}

// Nach dem Loslassen deutlich unter dem Stand: durch den Boden gefallen.
inline bool BusFellThrough(double Z, double StandZ)
{
    return Z < StandZ - BusFloorMaxDrop;
}

// Wieder auffangen nur, solange nach dem Loslassen gemessen wird, und nur begrenzt oft.
inline bool CatchAtBus(bool Tracing, int Catches, uint64_t SinceReleaseRunMs)
{
    return Tracing && Catches < BusFloorMaxCatches && SinceReleaseRunMs < BusFloorTraceMs;
}

// Messung je Frame: läuft, bis die Figur einige Frames auf Boden geht (Modus 1), oder bis zur Zeitgrenze.
inline bool BusFloorTraceOver(int SteadyFrames, uint64_t SinceBusMs)
{
    return SteadyFrames >= BusFloorSteadyFrames || SinceBusMs >= BusFloorTraceMs;
}
}
