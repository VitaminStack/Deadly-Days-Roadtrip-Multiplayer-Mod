#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "Game/NetworkObjects.h"

// Reine Auswertung des NetGUID-Caches (FNetGUIDCache::ObjectLookup, ein TSparseArray), getestet in
// tests/GameTests/NetworkObjectsPolicyTests.cpp. Den Speicher liest NetworkObjects.cpp blockweise.
namespace Game::NetworkObjectsPolicy
{
// Höchstzahl der Slots. Der Slot-Hoechststand waechst unter Last um tausende je Minute und faellt nie (Lasttest 02.12.2026:
// 65 536 nach etwa 20 Minuten, danach fehlten beim Client Snapshot, XP und Airdrops). 2^20 Slots sind 64 MB Eintraege.
inline constexpr int32_t MaxSlots = 1 << 20;
// Slots je Lesevorgang (256 KB).
inline constexpr int32_t ChunkSlots = 4096;

// Ein Element von ObjectLookup: FNetworkGUID, dann der schwache Objektzeiger (Platz und Serial im Objekt-Array).
struct Slot
{
    uint64_t Guid;
    int32_t Index, Serial;
    uint8_t Rest[0x30];
};
static_assert(sizeof(Slot) == 0x40);

// Gueltiger Kopf: Num innerhalb von Max und MaxSlots, Daten vorhanden, sobald es Slots gibt.
constexpr bool ValidHeader(int32_t Num, int32_t Max, bool HasData)
{
    return Num >= 0 && Max >= Num && Num <= MaxSlots && (Num == 0 || HasData);
}

// Belegter Slot mit brauchbarem Eintrag: Bit gesetzt, Platz im Objekt-Array, Serial, GUID ungleich 0 und hoechstens 54 Bit.
constexpr bool UsableSlot(const Slot& Value, int32_t ObjectCount)
{
    return Value.Index > 0 && Value.Index < ObjectCount && Value.Serial && Value.Guid && Value.Guid <= 0x3FFFFFFFFFFFFFull;
}

// Sammelt die Objekte eines Blocks. Bits ist das ganze Belegt-Bitfeld, First der erste Slot des Blocks. Resolve(Index, Serial)
// liefert das lebende Objekt oder 0.
template <typename ResolveFn>
void Collect(std::span<const uint8_t> Bits, int32_t First, std::span<const Slot> Block, int32_t ObjectCount, ResolveFn&& Resolve,
             std::vector<NetworkObject>& Out)
{
    for (size_t Offset = 0; Offset < Block.size(); ++Offset)
    {
        const size_t Slot = static_cast<size_t>(First) + Offset;
        if (Slot / 8 >= Bits.size() || !(Bits[Slot / 8] & (1u << (Slot % 8))) || !UsableSlot(Block[Offset], ObjectCount))
            continue;
        if (const uintptr_t Object = Resolve(Block[Offset].Index, Block[Offset].Serial))
            Out.push_back({Block[Offset].Guid, Object});
    }
}
}
