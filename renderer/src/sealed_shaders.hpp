// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== sealed shaders ==== (HOST; research/SHADER_LEAN.md 8). The shader modules that hold translated game programs (map.frag's
// world and character variants, shadow_post.frag) are made from the game's own shaders_final.big. The exe carries them only
// sealed: the TAS lock's file (tas/seal.hpp: AES-256-GCM, the key's id in the header) under the key
//   SHA-256("skate 3 community edition shaders\0" + the bytes of Skate 3's data/big/shaders_final.big).
// The player's own Skate 3 files open them; without that file they are ciphertext. User, 2026-12-14: "pack the shaders in the exe
// however still decypt based on the iso internally"; every game's programs go under Skate 3's key ("make em all in 1 ... decrypt
// based on skate 3 iso").
//
// The sealed plain text, little endian: u32 module count, then for each module (in `Module` order) u32 words and the SPIR-V words.
// renderer/tools/shader_seal.cpp (the build step) writes it; sealed_shaders.cpp opens it.
#include <skate3/tas/seal.hpp>

#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace skate3::render {
namespace sealed {

inline constexpr std::uint32_t kBundleVersion = 1; // the sealed file's `abi` field
inline constexpr std::uint32_t kSpirvMagic = 0x07230203u;
// The order renderer/CMakeLists.txt hands the modules to skate3_shader_seal in.
enum Module : std::size_t { world, world_plain, character, character_plain, shadow_post, module_count };
using Modules = std::array<std::vector<std::uint32_t>, module_count>;

inline tas::Key shader_key(std::span<const std::uint8_t> shaders_final_big) {
    static constexpr char domain[] = "skate 3 community edition shaders"; // with its closing 0
    std::vector<std::uint8_t> text(std::begin(domain), std::end(domain));
    text.insert(text.end(), shaders_final_big.begin(), shaders_final_big.end());
    return tas::sha256(text);
}

inline std::vector<std::uint8_t> pack(const Modules& modules) {
    std::vector<std::uint8_t> out;
    const auto word = [&](std::uint32_t v) { const auto* p = reinterpret_cast<const std::uint8_t*>(&v); out.insert(out.end(), p, p + 4); };
    word(static_cast<std::uint32_t>(module_count));
    for (const auto& m : modules) {
        word(static_cast<std::uint32_t>(m.size()));
        const auto* p = reinterpret_cast<const std::uint8_t*>(m.data());
        out.insert(out.end(), p, p + m.size() * 4);
    }
    return out;
}

// False: not this layout (a count, a size or a module's first word is wrong).
inline bool unpack(std::span<const std::uint8_t> plain, Modules& out) {
    std::size_t at = 0;
    const auto word = [&](std::uint32_t& v) { if (plain.size() - at < 4) return false; std::memcpy(&v, plain.data() + at, 4); at += 4; return true; };
    std::uint32_t count = 0;
    if (!word(count) || count != module_count) return false;
    for (auto& m : out) {
        std::uint32_t words = 0;
        if (!word(words) || words == 0 || (plain.size() - at) / 4 < words) return false;
        m.resize(words);
        std::memcpy(m.data(), plain.data() + at, std::size_t{words} * 4);
        at += std::size_t{words} * 4;
        if (m[0] != kSpirvMagic) return false;
    }
    return at == plain.size();
}

} // namespace sealed

// A sealed module's SPIR-V. The first call opens the bundle with the shaders_final.big that skate3::game_files finds; throws
// (with what to do) when that file is missing or is not the one the build's shaders were made from.
std::span<const std::uint32_t> sealed_module(sealed::Module);

} // namespace skate3::render
