#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "Game/NetworkObjectsPolicy.h"

using namespace Game::NetworkObjectsPolicy;

namespace
{
constexpr uint64_t GuidMask = 0x3FFFFFFFFFFFFFull;
constexpr Slot Entry(uint64_t Guid, int32_t Index, int32_t Serial)
{
    return {Guid, Index, Serial, {}};
}
}

TEST_CASE("NetGUID cache header accepts far more than 65536 slots, but not an absurd size")
{
    CHECK(ValidHeader(0, 0, false));
    CHECK(ValidHeader(65561, 70000, true)); // Lasttest 02.12.2026: hier brach das Lesen frueher ab
    CHECK(ValidHeader(MaxSlots, MaxSlots, true));
    CHECK_FALSE(ValidHeader(MaxSlots + 1, MaxSlots + 1, true));
    CHECK_FALSE(ValidHeader(10, 5, true));
    CHECK_FALSE(ValidHeader(10, 10, false));
    CHECK_FALSE(ValidHeader(-1, 0, true));
}

TEST_CASE("GUID-Tabelle: Größen aus dem Live-Test gelten als lesbar")
{
    // Live-Test 01.12.2026: Num 91563 und 97340 bei Max 117504. Die alte Grenze von 65536 wies beide ab.
    CHECK(CheckHeader(91563, 117504, true) == TableProblem::None);
    CHECK(CheckHeader(97340, 117504, true) == TableProblem::None);
    CHECK(CheckHeader(117504, 117504, true) == TableProblem::None);
    CHECK(CheckHeader(65537, 65537, true) == TableProblem::None);
    CHECK(CheckHeader(65561, 70000, true) == TableProblem::None); // Lasttest 02.12.2026
    // Mehrere Stunden unter Last (rund 5000 neue Slots je Minute): über der Zwischengrenze von 2^20.
    CHECK(CheckHeader(1'500'000, 2'097'152, true) == TableProblem::None);
    CHECK(CheckHeader(MaxSlots, MaxSlots, true) == TableProblem::None);
    CHECK(CheckHeader(0, 0, false) == TableProblem::None);
}

TEST_CASE("GUID-Tabelle: unmögliche Köpfe mit Grund abweisen")
{
    CHECK(CheckHeader(-1, 16, true) == TableProblem::NegativeCount);
    CHECK(CheckHeader(17, 16, true) == TableProblem::CountOverCapacity);
    CHECK(CheckHeader(MaxSlots + 1, MaxSlots + 1, true) == TableProblem::TooLarge);
    CHECK(CheckHeader(0x7FFFFFFF, 0x7FFFFFFF, true) == TableProblem::TooLarge);
    CHECK(CheckHeader(4, 16, false) == TableProblem::NoData);
    // Testschalter: gesenkte Grenze.
    CHECK(CheckHeader(3001, 4096, true, 3000) == TableProblem::TooLarge);
    CHECK(CheckHeader(3000, 4096, true, 3000) == TableProblem::None);
}

TEST_CASE("GUID-Tabelle: jeder Grund hat einen eigenen Text")
{
    std::vector<std::string> Texts;
    for (int Value = 0; Value <= int(TableProblem::SlotsUnreadable); ++Value)
        Texts.emplace_back(Describe(TableProblem(Value)));
    for (const auto& Text : Texts)
    {
        CHECK_FALSE(Text.empty());
        CHECK(Text != "unbekannt");
        CHECK(std::count(Texts.begin(), Texts.end(), Text) == 1);
    }
}

TEST_CASE("GUID-Tabelle: Meldung einmal je Grund, ohne NetDriver still")
{
    using enum TableProblem;
    CHECK(ReportFor(None, TooLarge) == Report::Problem);
    CHECK(ReportFor(TooLarge, TooLarge) == Report::Nothing);
    CHECK(ReportFor(TooLarge, SlotsUnreadable) == Report::Problem);
    CHECK(ReportFor(TooLarge, None) == Report::Recovered);
    // Einzelspieler und Menü: kein NetDriver ist kein Fehler, auch der Wechsel zurück nicht.
    CHECK(ReportFor(None, NoDriver) == Report::Nothing);
    CHECK(ReportFor(NoDriver, None) == Report::Nothing);
    CHECK(ReportFor(NoDriver, TooLarge) == Report::Problem);
    CHECK(ReportFor(TooLarge, NoDriver) == Report::Nothing);
    CHECK(ReportFor(None, None) == Report::Nothing);
}

TEST_CASE("GUID-Tabelle: Platz lesen")
{
    const Slot Live = Entry(0x1234, 77, 5);
    CHECK(KeyOf(Live, true) == SlotKey{0x1234, 77, 5});
    CHECK_FALSE(KeyOf(Live, false)); // freier Platz behält alte Bytes
    CHECK_FALSE(KeyOf(Entry(0x1234, 0, 5), true));  // noch kein Objekt
    CHECK_FALSE(KeyOf(Entry(0x1234, -1, 5), true));
    CHECK_FALSE(KeyOf(Entry(0x1234, 77, 0), true));
    CHECK_FALSE(KeyOf(Entry(0, 77, 5), true));
    CHECK_FALSE(KeyOf(Entry(GuidMask + 1, 77, 5), true));
    CHECK(KeyOf(Entry(GuidMask, 77, 5), true));
    // Der Platz im Objekt-Array wird erst bei der Abfrage gegen dessen Größe geprüft.
    CHECK(UsableSlot(Live, 78));
    CHECK_FALSE(UsableSlot(Live, 77));

    const uint8_t Bits[] = {0b0000'0101, 0b1000'0000};
    CHECK(SlotAllocated(Bits, 0));
    CHECK_FALSE(SlotAllocated(Bits, 1));
    CHECK(SlotAllocated(Bits, 2));
    CHECK(SlotAllocated(Bits, 15));
    CHECK_FALSE(SlotAllocated(Bits, 14));
}

TEST_CASE("GUID-Index: Suche in beide Richtungen")
{
    Index Table;
    Table.Resize(8);
    CHECK(Table.Set(3, {0x10, 100, 1}));
    CHECK(Table.Set(5, {0x12, 101, 7}));
    CHECK_FALSE(Table.Set(5, {0x12, 101, 7})); // unverändert
    CHECK(Table.Entries() == 2);
    CHECK(Table.SlotOfGuid(0x10) == 3);
    CHECK(Table.SlotOfObject(101, 7) == 5);
    CHECK(Table.SlotOfGuid(0x11) == -1);
    CHECK(Table.SlotOfObject(101, 8) == -1); // gleicher Platz im Objekt-Array, anderes Objekt
    CHECK(Table.At(3) == SlotKey{0x10, 100, 1});
    CHECK_FALSE(Table.At(4));
    CHECK_FALSE(Table.At(99));
    CHECK_FALSE(Table.Set(99, {0x20, 1, 1}));
    CHECK_FALSE(Table.Set(-1, {0x20, 1, 1}));
}

TEST_CASE("GUID-Index: Platz wird frei, neu belegt und am Ort geändert")
{
    Index Table;
    Table.Resize(4);
    Table.Set(1, {0x10, 100, 1});
    // Frei.
    CHECK(Table.Set(1, {}));
    CHECK(Table.SlotOfGuid(0x10) == -1);
    CHECK(Table.SlotOfObject(100, 1) == -1);
    CHECK(Table.Entries() == 0);
    // Neu belegt mit anderer GUID.
    Table.Set(1, {0x30, 200, 2});
    CHECK(Table.SlotOfGuid(0x30) == 1);
    // Am Ort geändert: dieselbe GUID zeigt auf die neue Kopie des Actors (Client nach Relevanzwechsel).
    CHECK(Table.Set(1, {0x30, 201, 9}));
    CHECK(Table.SlotOfGuid(0x30) == 1);
    CHECK(Table.SlotOfObject(200, 2) == -1);
    CHECK(Table.SlotOfObject(201, 9) == 1);
    CHECK(Table.Entries() == 1);
}

TEST_CASE("GUID-Index: GUID wechselt zwischen zwei Durchläufen den Platz")
{
    Index Table;
    Table.Resize(4);
    Table.Set(2, {0x10, 100, 1});
    // Durchlauf in Platzreihenfolge: erst der neue Platz 0, dann der frei gewordene Platz 2.
    Table.Set(0, {0x10, 100, 1});
    Table.Set(2, {});
    CHECK(Table.SlotOfGuid(0x10) == 0);
    CHECK(Table.SlotOfObject(100, 1) == 0);
    CHECK(Table.Entries() == 1);
}

TEST_CASE("GUID-Index: Tabelle in der Größe des Live-Tests")
{
    Index Table;
    const int32_t Num = 117504;
    Table.Resize(Num);
    for (int32_t Slot = 0; Slot < Num; ++Slot)
        Table.Set(Slot, {uint64_t(Slot) * 2 + 2, Slot + 1, 3});
    CHECK(Table.Slots() == Num);
    CHECK(Table.Entries() == Num);
    CHECK(Table.SlotOfGuid(uint64_t(91563) * 2 + 2) == 91563);
    CHECK(Table.SlotOfObject(117504, 3) == 117503);
    Table.Take();
    // Zweiter Durchlauf ohne Änderung meldet nichts.
    bool Changed = false;
    for (int32_t Slot = 0; Slot < Num; ++Slot)
        Changed |= Table.Set(Slot, {uint64_t(Slot) * 2 + 2, Slot + 1, 3});
    CHECK_FALSE(Changed);
    CHECK(Table.Take().empty());
    // Schrumpfen trägt die abgeschnittenen Plätze aus.
    Table.Resize(70000);
    CHECK(Table.Entries() == 70000);
    CHECK(Table.SlotOfGuid(uint64_t(91563) * 2 + 2) == -1);
    CHECK(Table.SlotOfGuid(uint64_t(69999) * 2 + 2) == 69999);
    CHECK(Table.Take().size() == size_t(Num - 70000));
}

TEST_CASE("GUID-Index: geänderte Plätze abholen, Clear beginnt neu")
{
    Index Table;
    Table.Resize(4);
    const uint64_t First = Table.Epoch();
    Table.Set(1, {0x10, 100, 1});
    Table.Set(3, {0x12, 101, 1});
    CHECK(Table.Take() == std::vector<int32_t>{1, 3});
    CHECK(Table.Take().empty());
    Table.Set(1, {});
    CHECK(Table.Take() == std::vector<int32_t>{1});
    Table.Clear();
    CHECK(Table.Epoch() != First);
    CHECK(Table.Slots() == 0);
    CHECK(Table.Entries() == 0);
    CHECK(Table.SlotOfGuid(0x12) == -1);
    CHECK(Table.Take().empty());
}

TEST_CASE("GUID-Tabelle: Fehltreffer lösen höchstens einen Durchlauf je Takt aus")
{
    CHECK(RescanOnMiss(false, false, 0));       // noch nie gelesen
    CHECK_FALSE(RescanOnMiss(true, false, 0));  // gerade gelesen, Kopf gleich
    CHECK_FALSE(RescanOnMiss(true, true, 5));   // Kopf geändert, aber im selben Takt schon gelesen
    CHECK(RescanOnMiss(true, true, MinRescanMs));
    CHECK_FALSE(RescanOnMiss(true, false, MaxAgeMs - 1)); // Objekt ohne NetGUID: nicht bei jedem Aufruf neu lesen
    CHECK(RescanOnMiss(true, false, MaxAgeMs));           // Platz kann ohne Änderung am Kopf neu belegt sein
}

TEST_CASE("GUID-Tabelle: Zahl freier Plätze gegen die Belegungsbits")
{
    CHECK(FreeCountMatches(91563, 1563, 90000));
    CHECK(FreeCountMatches(0, 0, 0));
    CHECK_FALSE(FreeCountMatches(91563, 1563, 90001));
    CHECK_FALSE(FreeCountMatches(100, -1, 101));
    CHECK_FALSE(FreeCountMatches(100, 101, -1));
}

TEST_CASE("GUID-Merker: einmal je Cache und Objekt, nie 0")
{
    GuidMemo Memo;
    CHECK(Memo.Get(0xC0, 0x51) == 0);
    Memo.Put(0xC0, 0x51, 0); // noch keine NetGUID: nicht merken, weiter suchen
    CHECK(Memo.Get(0xC0, 0x51) == 0);
    Memo.Put(0xC0, 0x51, 0x2A);
    CHECK(Memo.Get(0xC0, 0x51) == 0x2A);
    CHECK(Memo.Get(0xC0, 0x52) == 0); // neuer GameState (Reise)
    CHECK(Memo.Get(0xC1, 0x51) == 0); // neuer Cache (neue Verbindung)
    CHECK(Memo.Get(0, 0x51) == 0);
    Memo.Put(0xC0, 0x52, 0);
    CHECK(Memo.Get(0xC0, 0x51) == 0x2A); // ein Fehlversuch löscht den Merker nicht
    Memo.Put(0xC0, 0x52, 0x2C);
    CHECK(Memo.Get(0xC0, 0x52) == 0x2C);
    CHECK(Memo.Get(0xC0, 0x51) == 0);
}
