#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace Game
{
struct AirdropView
{
    uint64_t Guid = 0;
    bool Opened = false, Ready = false, HasAnimation = false, Playing = false;
    float Position = 0;
    bool Hidden = false;
    // client-truhe-fehlt: Kartenkiste statt Airdrop. Dann gibt es nur Opened und die Seltenheit des Inhalts (NameHash des
    // URarity-Objektnamens, 0 = keine), übertragen in den 4 Bytes der Animationsposition.
    bool MapCrate = false;
    uint32_t Rarity = 0;
    bool operator==(const AirdropView&) const = default;
};
// Höchstzahl der Kisten (Airdrops und Kartenkisten) in einem Fortschrittsbild 0x101, ein Zählbyte. 64 reichten nicht: Im Lasttest
// vom 02.12.2026 waren nach 20 Minuten über 64 Kisten auf der Karte, danach sah der Client keine neuen Airdrops mehr.
inline constexpr size_t MaxAirdropViews = 255;
// Nur Game Thread und nur mit aktiven Schutzpatches. Keine Reward-Ausfuehrung im Client.
void PrepareAirdropReplication();
std::optional<std::vector<AirdropView>> ReadAirdropViews();
unsigned ShowAirdropViews(const std::vector<AirdropView>& Values, uint64_t LocalGeneration);
// client-truhe-fehlt, Client, jedes Bild: laufende Öffnungen von Kartenkisten an der Schwelle des Hosts abschließen.
void TickMapCrateOpenings();
}
