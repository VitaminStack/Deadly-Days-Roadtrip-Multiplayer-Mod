#pragma once

#include <algorithm>
#include <cstdint>

// opt-client-takt: Eine Suche über das ganze Objekt-Array kostet beim Client 10 bis 12 ms und hielt in einem Takt den Frame auf.
// Ein Durchlauf wird darum auf mehrere Takte verteilt: je Takt ein Stück, ein neuer Durchlauf frühestens IntervalMs nach dem Start
// des vorigen. Ohne Spielzugriff und damit testbar.
namespace Game
{
struct ObjectSweep
{
    int32_t Next = 0;       // erster Index des nächsten Stücks
    bool Running = false;   // ein Durchlauf ist begonnen und nicht fertig
    bool Started = false;   // es gab schon einen Durchlauf; nach Zurücksetzen (= {}) beginnt der nächste sofort
    uint64_t StartMs = 0;   // Beginn des letzten Durchlaufs
};

struct SweepStep
{
    int32_t Begin = 0, End = 0; // zu prüfende Indizes [Begin, End), leer ohne Arbeit in diesem Takt
    bool First = false;         // mit diesem Stück beginnt ein neuer Durchlauf
    bool Last = false;          // mit diesem Stück ist der Durchlauf fertig
};

// Wahr, solange kein Durchlauf läuft und der letzte vor weniger als IntervalMs begann: dann ist in diesem Takt nichts zu tun.
constexpr bool SweepResting(const ObjectSweep& Sweep, uint64_t NowMs, uint64_t IntervalMs)
{
    return !Sweep.Running && Sweep.Started && NowMs - Sweep.StartMs < IntervalMs;
}

// Ohne Suche geprüft (etwa beim Host oder ohne nötige Felder): der nächste Durchlauf beginnt frühestens IntervalMs später, ein
// laufender bricht ab.
constexpr void RestSweep(ObjectSweep& Sweep, uint64_t NowMs)
{
    Sweep = {0, false, true, NowMs};
}

// Nächstes Stück bei Total Plätzen. Slices Stücke je Durchlauf, aus dem aktuellen Total berechnet; wächst oder schrumpft das Array
// mitten im Durchlauf, endet er am neuen Ende.
constexpr SweepStep StepSweep(ObjectSweep& Sweep, int32_t Total, int32_t Slices, uint64_t NowMs, uint64_t IntervalMs)
{
    SweepStep Step;
    if (!Sweep.Running)
    {
        if (SweepResting(Sweep, NowMs, IntervalMs))
            return Step;
        Sweep = {0, true, true, NowMs};
        Step.First = true;
    }
    Total = std::max(Total, 0);
    const int32_t Size = std::max((Total + std::max(Slices, 1) - 1) / std::max(Slices, 1), 1);
    Step.Begin = std::min(Sweep.Next, Total);
    Step.End = Total - Step.Begin > Size ? Step.Begin + Size : Total;
    Sweep.Next = Step.End;
    Step.Last = Step.End >= Total;
    Sweep.Running = !Step.Last;
    return Step;
}
}
