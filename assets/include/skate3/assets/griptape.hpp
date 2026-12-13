// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== griptape ==== (HOST, user 2026-12-07: "work on a on a colour picker exclusively for the griptape and also a graphics picker") The
// griptape's own colour and picture (Edit Skater > Skateboards > Griptape). Every skater rides Skate 3's deck mesh with the picked deck's
// map on it (DebugViewer keeps the board's mesh, CasLiveSkater gives it the maps), so one set of texels is the grip for every deck: Skate
// 3's, Skate 2's, Skate 1's, a marquee one (marquee_deck_texture lays it out for that mesh) and a pack's. research/CREATE_A_SKATER.md.
#include "skate3/assets/skate_map.hpp"
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::assets {

struct CasPartGeometry;

// The picture on the grip: a Misc stamp of the game (its material id) or one of the player's own (Custom Logos, "local-png:<file>"), and
// where the Adjust Graphic screen put it. (user 2026-12-07: "i just want the same stuff from the clothing graphics dropper")
struct GripGraphic {
    std::uint64_t material = 0;
    std::string local_png;
    // turn (radians; 0: its longer side along the deck), size (1: all of it just inside the deck's edges), then its middle from the deck's
    // along and across it, in half deck widths
    std::array<float, 4> placement = start;
    static constexpr std::array<float, 4> start{0.f, 1.f, 0.f, 0.f};
    bool operator==(const GripGraphic&) const = default;
};
// As the record keeps it: "<16 hex>|turn|size|along|across" or "local-png:<file>|..."; none for anything else.
std::string grip_graphic_text(const GripGraphic&);
std::optional<GripGraphic> parse_grip_graphic(std::string_view);
// The placement kept to what the record takes: a turn within a circle, a size of .02 .. 60, the middle on the deck (aspect 4).
// `unlimited` (HOST, user 2026-12-13: Unlimited on a custom logo did nothing on the grip): a size of .001 .. 1000 and the middle within
// 1000 half deck widths; a record is always read so (what Unlimited placed stays placed), Adjust Graphic keeps to the deck without it.
std::array<float, 4> checked_grip_placement(std::array<float, 4> placement, bool unlimited = false);

struct GripLook {
    std::optional<std::array<float, 3>> colour;
    std::optional<GripGraphic> graphic;
    std::string file_revision; // local_cas_graphic_revision of the player's picture
    bool empty() const { return !colour && !graphic; }
    bool operator==(const GripLook&) const = default;
};

// Which texels of a deck map (width x height) the grip shows, and where each lies on the deck: s along it and t across it, -1 .. 1.
// `on`: 1 the grip, 2 a margin round it that no other face reads (for the mips), 0 the rest. `aspect`: the deck's length / width.
struct GripTexels {
    std::uint32_t width = 0, height = 0;
    float aspect = 4.f;
    std::vector<std::uint8_t> on; // 0 not the grip, else the grip; 3 a truck bolt's head on it (drawn over a colour or a picture)
    std::vector<std::array<float, 2>> at;
};
GripTexels deck_grip_texels(const CasPartGeometry& deck, std::uint32_t width, std::uint32_t height); // foreign_cosmetics.cpp (the deck's faces)

// The deck's map with the look on its grip: the colour in place of the tape's own, the picture over it, both taking the tape's own
// shading (its grain, wear and scuffs: lighter than the tape's middle goes towards white, darker scales down). `deck_tint`: the
// deck's whole-item colour, which goes on everything but a grip with a colour of its own (the tint word is then left off the bank).
// `picture`: grip_picture (empty: none). A map under 1024 a side is
// enlarged to it, `texels` being of the enlarged size (grip_map_side). The alpha (the program's gloss) is kept.
std::uint32_t grip_map_side(std::uint32_t side);
// The picture cut to what shows of it, premultiplied, then halved down to a few texels (painting takes the one that fits its size)
std::vector<SkateTexture> grip_picture(const SkateTexture& picture);
SkateTexture paint_griptape(const SkateTexture& diffuse, const GripTexels& texels, const GripLook& look, const std::vector<SkateTexture>& picture,
                            const std::optional<std::array<float, 3>>& deck_tint);

} // namespace skate3::assets
