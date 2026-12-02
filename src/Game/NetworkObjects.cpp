#include "Game/NetworkObjects.h"

#include <algorithm>
#include <chrono>

#include "Core/Dispatcher.h"
#include "Core/Log.h"
#include "Game/Memory.h"
#include "Game/NetworkObjectsPolicy.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"

namespace Game
{
namespace
{
// Diagnose: Grund des letzten Abbruchs, nur bei Wechsel geloggt. Der Slot-Hoechststand des GUID-Caches waechst mit jedem
// replizierten Objekt; geloggt je 65 536 Slots und wenn er faellt (neue Verbindung oder Welt).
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
    else if (Slots / 65536 > Peak / 65536)
        Core::Log::Info("Netz-GUIDs: Slots im Cache {} (Grenze {})", Slots, NetworkObjectsPolicy::MaxSlots);
    Peak = Peak < 0 || Slots < Peak ? Slots : std::max(Peak, Slots);
}
}

namespace
{
std::optional<std::vector<NetworkObject>> ReadUncached(uintptr_t Cache)
{
    struct Array { uintptr_t Data; int32_t Num, Max; };
    const auto Slots = Memory::Read<Array>(Cache + 8);
    if (!Slots || !NetworkObjectsPolicy::ValidHeader(Slots->Num, Slots->Max, Slots->Data != 0))
    {
        Report(Slots && Slots->Num > NetworkObjectsPolicy::MaxSlots ? "ueber der Grenze" : "Kopf unlesbar", Slots ? Slots->Num : -1);
        return std::nullopt;
    }
    ReportSlots(Slots->Num);
    // Belegt-Bitfeld (TBitArray, Inline-Speicher bei +0x18 oder Zeiger bei +0x28) und Eintraege blockweise statt je Slot.
    const uintptr_t BitsAddress = Memory::ReadPointer(Cache + 0x28).value_or(Cache + 0x18);
    std::vector<uint8_t> Bits((static_cast<size_t>(Slots->Num) + 7) / 8);
    if (!Bits.empty() && !Memory::ReadBytes(BitsAddress, Bits.data(), Bits.size()))
    {
        Report("Bitfeld unlesbar", Slots->Num);
        return std::nullopt;
    }
    const int32_t ObjectCount = Objects::Count();
    const auto Chunks = Memory::ReadPointer(Memory::CachedRva<Offsets::GObjects>());
    if (!Chunks)
        return std::nullopt;
    // Chunk-Zeiger des Objekt-Arrays (je 65 536 Objekte) einmal je Lesevorgang.
    std::vector<uintptr_t> ChunkOf((static_cast<size_t>(std::max(ObjectCount, 0)) >> 16) + 1, 0);
    const auto Resolve = [&](int32_t Index, int32_t Serial) -> uintptr_t
    {
        uintptr_t& Chunk = ChunkOf[static_cast<size_t>(Index) >> 16];
        if (!Chunk)
            Chunk = Memory::ReadPointer(*Chunks + 8 * (Index >> 16)).value_or(0);
        const uintptr_t Item = Chunk ? Chunk + (Index & 0xffff) * 0x18 : 0;
        if (!Item || Memory::Read<int32_t>(Item + 0x10) != Serial)
            return 0;
        return Memory::ReadPointer(Item + 8).value_or(0);
    };
    std::vector<NetworkObject> Result;
    std::vector<NetworkObjectsPolicy::Slot> Block;
    for (int32_t First = 0; First < Slots->Num; First += NetworkObjectsPolicy::ChunkSlots)
    {
        Block.resize(static_cast<size_t>(std::min(NetworkObjectsPolicy::ChunkSlots, Slots->Num - First)));
        if (!Memory::ReadBytes(Slots->Data + static_cast<uintptr_t>(First) * sizeof(NetworkObjectsPolicy::Slot), Block.data(),
                               Block.size() * sizeof(NetworkObjectsPolicy::Slot)))
        {
            Report("Eintrag unlesbar", Slots->Num);
            return std::nullopt;
        }
        NetworkObjectsPolicy::Collect(Bits, First, Block, ObjectCount, Resolve, Result);
    }
    Report(nullptr, Slots->Num);
    return Result;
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
    // Viele Familien fragen im selben Takt: Das Ergebnis gilt 4 ms fuer denselben Cache, dann wird neu gelesen.
    static uintptr_t LastCache = 0;
    static auto LastRead = std::chrono::steady_clock::time_point{};
    static std::optional<std::vector<NetworkObject>> Last;
    const auto Now = std::chrono::steady_clock::now();
    if (*Cache != LastCache || Now - LastRead > std::chrono::milliseconds(4))
    {
        Last = ReadUncached(*Cache);
        LastCache = *Cache;
        LastRead = Now;
    }
    return Last;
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
