// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// The worlds' art built into the executable: assets/art/world/*.png (cmake/embed_files.cmake, generated/world_art.cpp); an empty span
// when the name is not one of its files. ce_billboard_wide.png / ce_billboard_tall.png: the Community Edition logo on black (2:1, 1:2),
// shown on some of the worlds' ad billboards (viewer/src/debug_viewer.cpp ce_billboards).
#include "skate3/assets/skate_map.hpp"

#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>

namespace skate3::assets {

std::span<const unsigned char> world_art_file(std::string_view path);

// `picture` (RGBA8, rows top-down) centred on black in a texture of a w x h texture's shape, at the picture's own scale (nothing
// resampled: the renderer makes the mips), rows flipped as the world's converted textures hold them.
inline SkateTexture letterboxed(const SkateTexture& picture, std::uint32_t w, std::uint32_t h) {
    SkateTexture out;
    const double shape = double(w) / h, own = double(picture.width) / picture.height;
    out.width = shape > own ? std::uint32_t(picture.height * shape + .5) : picture.width;
    out.height = shape > own ? picture.height : std::uint32_t(picture.width / shape + .5);
    out.rgba.assign(std::size_t(out.width) * out.height * 4, 0);
    for (std::size_t i = 3; i < out.rgba.size(); i += 4) out.rgba[i] = 255;
    const std::uint32_t x0 = (out.width - picture.width) / 2, y0 = (out.height - picture.height) / 2;
    for (std::uint32_t y = 0; y < picture.height; ++y)
        std::copy_n(picture.rgba.begin() + std::ptrdiff_t(y) * picture.width * 4, std::size_t(picture.width) * 4,
                    out.rgba.begin() + (std::ptrdiff_t(out.height - 1 - (y0 + y)) * out.width + x0) * 4);
    return out;
}

} // namespace skate3::assets
