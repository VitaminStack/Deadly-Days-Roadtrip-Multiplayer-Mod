#pragma once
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
// Nur Game Thread und nur mit aktiven Schutzpatches. Keine Reward-Ausfuehrung im Client.
void PrepareAirdropReplication();
std::optional<std::vector<AirdropView>> ReadAirdropViews();
unsigned ShowAirdropViews(const std::vector<AirdropView>& Values, uint64_t LocalGeneration);
// client-truhe-fehlt, Client, jedes Bild: laufende Öffnungen von Kartenkisten an der Schwelle des Hosts abschließen.
void TickMapCrateOpenings();
}
