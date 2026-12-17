// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// The art of the Game Settings > Mods > Other page: assets/art/other_panel/other_panel.png, the user's own card (2026-11-30: drawn over the
// empty Mods panel the game sent them, a wide card with a title band, a dark body and a cream footer). Built into the executable by
// cmake/embed_files.cmake (generated/other_panel_art.cpp); an empty span when the name is not one of its files. The same folder's
// edit_skaters_card.png is Edit Skaters' narrow card (2026-12-17: cut from the game's own card, for the user to edit).
#include <span>
#include <string_view>

namespace skate3::assets {
std::span<const unsigned char> other_panel_file(std::string_view path);
} // namespace skate3::assets
