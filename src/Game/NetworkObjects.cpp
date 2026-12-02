#include "Game/NetworkObjects.h"

#include <algorithm>

#include "Core/Dispatcher.h"
#include "Core/Log.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"

namespace Game
{
namespace
{
// Diagnose: Grund des letzten Abbruchs, nur bei Wechsel geloggt. Der Slot-Hoechststand des GUID-Caches waechst mit jedem
// replizierten Objekt; geloggt je 8192 Slots und wenn er faellt (neue Verbindung oder Welt).
void Report(const char* Reason, int32_t Slots)
{
    static const char* Last = nullptr;
    if (Reason != Last)
    {
        Last = Reason;
        if (Reason)
            Core::Log::Warn("Netz-GUIDs: Lesen abgebrochen ({}), Slots {}", Reason, Slots);
        else
            Core::Log::Info("Netz-GUIDs: Lesen wieder in Ordnung, Slots {}", Slots);
    }
}
void ReportSlots(int32_t Slots)
{
    static int32_t Peak = -1;
    if (Peak < 0 || Slots < Peak)
        Core::Log::Info("Netz-GUIDs: Slots im Cache {} (vorher hoechstens {})", Slots, Peak);
    else if (Slots / 8192 > Peak / 8192)
        Core::Log::Info("Netz-GUIDs: Slots im Cache {} (Grenze 65536)", Slots);
    Peak = Peak < 0 || Slots < Peak ? Slots : std::max(Peak, Slots);
}
}

std::optional<std::vector<NetworkObject>> ReadNetworkObjects()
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
    if (!Slots || Slots->Num < 0 || Slots->Max < Slots->Num || Slots->Num > 65536 || (Slots->Num && !Slots->Data))
    {
        Report(Slots && Slots->Num > 65536 ? "ueber der Grenze" : "Kopf unlesbar", Slots ? Slots->Num : -1);
        return std::nullopt;
    }
    ReportSlots(Slots->Num);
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
        {
            Report("Bitfeld unlesbar", Slots->Num);
            return std::nullopt;
        }
        if (!(*Bit & (1u << (Slot & 7))))
            continue;
        struct Entry { uint64_t Guid; int32_t Index, Serial; };
        const auto Value = Memory::Read<Entry>(Slots->Data + Slot * 0x40);
        if (!Value)
        {
            Report("Eintrag unlesbar", Slots->Num);
            return std::nullopt;
        }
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
    Report(nullptr, Slots->Num);
    return Result;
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
