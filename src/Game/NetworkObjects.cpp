#include "Game/NetworkObjects.h"

#include <windows.h>

#include <cstdlib>

#include "Core/Dispatcher.h"
#include "Core/Log.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"

namespace Game
{
namespace
{
// Testschalter DDCOOP_TEST_GUID_SLOT_LIMIT=<n>: senkt die Obergrenze der Tabelle, um den Ausfall ohne lange Sitzung nachzustellen.
int32_t SlotLimit()
{
    static const int32_t Limit = []
    {
        char Text[16]{};
        const DWORD Size = GetEnvironmentVariableA("DDCOOP_TEST_GUID_SLOT_LIMIT", Text, sizeof(Text));
        const long Value = Size > 0 && Size < sizeof(Text) ? std::strtol(Text, nullptr, 10) : 0;
        return Value > 0 ? static_cast<int32_t>(Value) : 65536;
    }();
    return Limit;
}

// Testschalter DDCOOP_TEST_GUID_TIMING=1: alle 10 s eine Zeile mit Tabellengröße, Zahl und Dauer der Lesungen.
bool TimingOn()
{
    static const bool On = []
    {
        char Value[4]{};
        return GetEnvironmentVariableA("DDCOOP_TEST_GUID_TIMING", Value, sizeof(Value)) == 1 && Value[0] == '1';
    }();
    return On;
}

std::optional<std::vector<NetworkObject>> ReadTable(int32_t& Num, int32_t& Max);
}

std::optional<std::vector<NetworkObject>> ReadNetworkObjects()
{
    int32_t Num = -1, Max = -1;
    if (!TimingOn())
        return ReadTable(Num, Max);
    static unsigned Reads = 0, Failed = 0;
    static double SumMs = 0, MaxMs = 0;
    static ULONGLONG NextLog = GetTickCount64() + 10000;
    LARGE_INTEGER Start{}, End{}, Frequency{};
    QueryPerformanceCounter(&Start);
    auto Result = ReadTable(Num, Max);
    QueryPerformanceCounter(&End);
    QueryPerformanceFrequency(&Frequency);
    const double Ms = static_cast<double>(End.QuadPart - Start.QuadPart) * 1000.0 / static_cast<double>(Frequency.QuadPart);
    ++Reads;
    Failed += Result ? 0 : 1;
    SumMs += Ms;
    MaxMs = Ms > MaxMs ? Ms : MaxMs;
    if (const ULONGLONG Now = GetTickCount64(); Now >= NextLog)
    {
        Core::Log::Info("GUID-Tabelle: Num {} Max {} Einträge {}, {} Lesungen in 10 s ({} ohne Ergebnis), {:.2f} ms im Mittel, {:.2f} ms max",
                        Num, Max, Result ? Result->size() : 0, Reads, Failed, SumMs / Reads, MaxMs);
        Reads = Failed = 0;
        SumMs = MaxMs = 0;
        NextLog = Now + 10000;
    }
    return Result;
}

namespace
{
std::optional<std::vector<NetworkObject>> ReadTable(int32_t& Num, int32_t& Max)
{
    if (!Core::GameThread().IsDrainThread())
        return std::nullopt;
    const auto World = Memory::ReadPointer(Memory::Rva(Offsets::GWorld));
    const auto Driver = World ? Memory::ReadPointer(*World + Offsets::UWorld::NetDriver) : std::nullopt;
    const auto Cache = Driver ? Memory::ReadPointer(*Driver + 0x1C8) : std::nullopt;
    if (!Cache || Memory::ReadPointer(*Cache + 0x150) != Driver)
        return std::nullopt;
    struct Array { uintptr_t Data; int32_t Num, Max; };
    const auto Slots = Memory::Read<Array>(*Cache + 8);
    if (Slots)
    {
        Num = Slots->Num;
        Max = Slots->Max;
    }
    if (!Slots || Slots->Num < 0 || Slots->Max < Slots->Num || Slots->Num > SlotLimit() || (Slots->Num && !Slots->Data))
        return std::nullopt;
    const uintptr_t Bits = Memory::ReadPointer(*Cache + 0x28).value_or(*Cache + 0x18);
    const int32_t ObjectCount = Objects::Count();
    const auto Chunks = Memory::ReadPointer(Memory::CachedRva<Offsets::GObjects>());
    if (!Chunks)
        return std::nullopt;
    std::vector<NetworkObject> Result;
    for (int32_t Slot = 0; Slot < Slots->Num; ++Slot)
    {
        const auto Bit = Memory::Read<uint8_t>(Bits + (Slot >> 3));
        if (!Bit)
            return std::nullopt;
        if (!(*Bit & (1u << (Slot & 7))))
            continue;
        struct Entry { uint64_t Guid; int32_t Index, Serial; };
        const auto Value = Memory::Read<Entry>(Slots->Data + Slot * 0x40);
        if (!Value)
            return std::nullopt;
        if (Value->Index <= 0 || Value->Index >= ObjectCount || !Value->Serial || !Value->Guid ||
            Value->Guid > 0x3FFFFFFFFFFFFFull)
            continue;
        const auto Chunk = Memory::ReadPointer(*Chunks + 8 * (Value->Index >> 16));
        const uintptr_t Item = Chunk ? *Chunk + (Value->Index & 0xffff) * 0x18 : 0;
        if (!Item || Memory::Read<int32_t>(Item + 0x10) != Value->Serial)
            continue;
        if (const auto Object = Memory::ReadPointer(Item + 8))
            Result.push_back({Value->Guid, *Object});
    }
    return Result;
}
}

uint64_t NetworkGuidFor(uintptr_t Object)
{
    if (const auto Entries = ReadNetworkObjects())
        for (const auto& Entry : *Entries)
            if (Entry.Object == Object)
                return Entry.Guid;
    return 0;
}
}
