// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// ==== mods list ==== (user, 2026-12-08: "use the icons from the launcher for the ones here") The icon of an entry of Game Settings >
// Mods as the launcher draws the mod's picture (launcher/gui/mod_cards.py): a mod's own picture (a pack's thumb.png: a see-through
// one over the dark shade), else the tile with the initials of its name (`tile`: the shade, orange #FF7400 initials in Segoe UI Black for
// the game's own mods, grey #C6CDD2 for an installed one). Square, `size` pixels, the corners rounded off (clear), RGBA8 top-down. The
// initials are drawn by Windows' GDI; elsewhere the tile is the shade alone.
#include "skate3/assets/settings_grid.hpp"
#include "skate3/assets/skate_map.hpp"
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace skate3::assets {

// "Graphics Overhaul" -> "GO", "HUD Colours" -> "HC", "Weather" -> "W" (the launcher's: the first letters of the first two words that
// start with a letter or digit, '+' and '-' splitting words too; "?" for none)
std::string mod_icon_initials(std::string_view name);
// The entry's icon (its icon_file when that decodes and is at least 16 pixels a side, else the initials tile), named `texture_name`.
SkateTexture mod_icon_texture(const ModListEntry& entry, std::uint32_t size, std::string texture_name);
// The UI's grain (the card art's noise; user, 2026-12-08: "add noise to any texture you make so it matches skate 3s uis"): size x size,
// tileable, each texel a light or a dark speck of its own strength in alpha (white specks faint, dark ones stronger, so on the game's dark
// panels both show about as much). Drawn over a box with a wrapped sampler.
SkateTexture mod_grain_texture(std::uint32_t size, std::string texture_name);
// ==== skate.Reel ==== a My Replays thumbnail: the item's picture (`jpeg`, a frame grabbed when it was saved: main.cpp reel_thumbnail),
// darkened under the text, else the installed tile's shade; the item's name (white, up to two lines), its map and its length (grey), and
// for a demo a red recording dot in a white ring before the name; the UI's grain over it. Opaque RGBA8, width x height (laid out for
// 16:9), the text drawn by Windows' GDI (elsewhere the card alone). A picture that does not decode is left out.
SkateTexture reel_card_texture(const std::string& name, const std::string& map, const std::string& length, bool demo, std::uint32_t width,
                               std::uint32_t height, std::string texture_name, std::span<const std::uint8_t> jpeg = {});

} // namespace skate3::assets
