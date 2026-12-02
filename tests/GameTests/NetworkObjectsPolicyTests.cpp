#include <doctest.h>

#include "Game/NetworkObjectsPolicy.h"

namespace Policy = Game::NetworkObjectsPolicy;

TEST_CASE("NetGUID cache header accepts far more than 65536 slots, but not an absurd size")
{
    CHECK(Policy::ValidHeader(0, 0, false));
    CHECK(Policy::ValidHeader(65561, 70000, true)); // Lasttest 02.12.2026: hier brach das Lesen frueher ab
    CHECK(Policy::ValidHeader(Policy::MaxSlots, Policy::MaxSlots, true));
    CHECK_FALSE(Policy::ValidHeader(Policy::MaxSlots + 1, Policy::MaxSlots + 1, true));
    CHECK_FALSE(Policy::ValidHeader(10, 5, true));
    CHECK_FALSE(Policy::ValidHeader(10, 10, false));
    CHECK_FALSE(Policy::ValidHeader(-1, 0, true));
}

TEST_CASE("NetGUID cache block keeps only set, usable and live slots")
{
    std::vector<Policy::Slot> Block(10, Policy::Slot{});
    Block[0] = {100, 5, 1, {}};  // Bit gesetzt, gueltig
    Block[1] = {101, 6, 1, {}};  // Bit nicht gesetzt
    Block[2] = {0, 7, 1, {}};    // GUID 0
    Block[3] = {103, 0, 1, {}};  // Platz 0
    Block[4] = {104, 8, 0, {}};  // ohne Serial
    Block[5] = {0x40000000000000ull, 9, 1, {}}; // ueber 54 Bit
    Block[6] = {106, 50, 1, {}}; // Platz ausserhalb des Objekt-Arrays
    Block[7] = {107, 10, 2, {}}; // Objekt nicht mehr lebendig
    Block[9] = {109, 11, 1, {}}; // gueltig, zweites Bitfeld-Byte
    // Block beginnt bei Slot 8: Bits fuer Slots 8..17 liegen in Byte 1 und 2.
    const std::vector<uint8_t> Bits{0x00, 0xFD, 0x02};
    std::vector<Game::NetworkObject> Out;
    Policy::Collect(Bits, 8, Block, 20, [](int32_t Index, int32_t Serial) -> uintptr_t
    {
        return Index == 10 ? 0 : 0x1000u + Index * 0x10u + Serial;
    }, Out);
    REQUIRE(Out.size() == 2);
    CHECK(Out[0].Guid == 100);
    CHECK(Out[0].Object == 0x1000u + 5 * 0x10u + 1);
    CHECK(Out[1].Guid == 109);
}

TEST_CASE("NetGUID cache block stops at the end of the bit field")
{
    const std::vector<Policy::Slot> Block(4, Policy::Slot{1, 1, 1, {}});
    const std::vector<uint8_t> Bits{0xFF};
    std::vector<Game::NetworkObject> Out;
    Policy::Collect(Bits, 6, Block, 10, [](int32_t, int32_t) -> uintptr_t { return 1; }, Out);
    CHECK(Out.size() == 2); // Slots 6 und 7, 8 und 9 haben kein Bit
}
