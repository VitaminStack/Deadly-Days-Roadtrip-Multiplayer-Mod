#pragma once

#include <cstdint>
#include <string_view>

// opt-kamera-ruck, Client: Steht die Figur auf einem beweglichen Bauteil, schickt der Client seinen Ort relativ zu diesem
// Bauteil. Die Kacheln der Karte sind nicht repliziert, der Host kennt die Unterlage nicht und setzt die Client-Figur für
// einen Zug nahe den Weltursprung; die gemeinsame Kamera des Hosts zieht mit. Darum macht der Client die Mesh-Bauteile
// jeder Kachel statisch, bevor eine Figur darauf tritt. Regeln ohne Spiel, getestet in tests/GameTests.
namespace Game::Patches
{
inline constexpr uint8_t TileMobilityStatic = 0;
inline constexpr uint8_t TileMobilityMovable = 2;

// Kachel: Unterklasse von MapTile (Karte) oder eine Kachel der MetaBase, nicht repliziert.
inline bool TileActor(std::string_view ClassName, bool IsMapTile, bool Replicates)
{
    return !Replicates && (IsMapTile || ClassName.starts_with("MetaBase_Tile_"));
}

// Bauteil, das der Client vorab statisch setzt: beweglich, gehört der Kachel selbst (nicht einem Kind-Actor) und ist ein
// Mesh, wie es als Boden gemessen wurde.
inline bool PrepareTilePart(uint8_t Mobility, bool OwnedByTile, std::string_view ComponentClass)
{
    return Mobility == TileMobilityMovable && OwnedByTile && ComponentClass == "StaticMeshComponent";
}
}
