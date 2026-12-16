// SPDX-License-Identifier: GPL-3.0-only
// ==== replay studio ==== The pictures an FX pack brings (HOST): an overlay (PNG / JPEG, drawn over the frame) and a colour LUT, as
// the renderer takes them (RGBA8; the LUT as the game's own 1024 x 32 tiled cube: 32 slices of 32 x 32, blue picks the slice, red
// across a slice, green down). LUTs are read from Adobe / Resolve ".cube" files or from LUT pictures: 1024 x 32 (this layout),
// 256 x 16 (16 slices of 16, the Unreal / Unity strip) or 512 x 512 (an 8 x 8 grid of 64 x 64 slices).
#pragma once

#include "skate3/assets/skate_map.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace skate3::replay::studio {

// A picture file decoded to RGBA8 (row 0 at the top), at most `max_side` pixels on a side (scaled down to fit). Throws
// std::runtime_error with the reason.
assets::SkateTexture load_picture(const std::filesystem::path&, std::uint32_t max_side = 2048);
// The renderer's LUT from a .cube file's text or a LUT picture. Throws std::runtime_error with the reason.
assets::SkateTexture lut_from_cube(std::string_view text);
assets::SkateTexture lut_from_picture(const assets::SkateTexture&);
assets::SkateTexture load_lut(const std::filesystem::path&); // by its extension

} // namespace skate3::replay::studio
