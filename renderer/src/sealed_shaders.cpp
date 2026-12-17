// SPDX-License-Identifier: GPL-3.0-only
// ==== sealed shaders ==== sealed_shaders.hpp: the exe's sealed shader modules, opened once with the player's own shaders_final.big.
#include "sealed_shaders.hpp"

#include "skate3/game_files.hpp"
#include "skate3/io/long_path.hpp"

#include <iostream>
#include <iterator>
#include <mutex>
#include <stdexcept>
#include <string>

namespace skate3::render {
namespace {

// The sealed file: its byte count, then its bytes as little-endian words (renderer/tools/shader_seal.cpp).
const std::uint32_t sealed_words[] =
#include "sealed_shaders.inc"
    ;

struct Opened {
    sealed::Modules modules;
    std::string problem; // empty: open
};

Opened open_bundle() {
    Opened out;
    // shortcut: only the Skate 3 files skate3::game_files finds are tried (the prepared files, the playtest's disc image), not a
    // --game-data folder; hand the renderer the folder when a setup needs that.
    const auto file = game_files::big_dir() / "shaders_final.big";
    io::ifstream in(file, std::ios::binary);
    const std::vector<std::uint8_t> big{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (big.empty()) {
        out.problem = "Skate 3's data/big/shaders_final.big was not found (" + file.string() + "). The game's shaders open only with your own Skate 3 files.";
        return out;
    }
    const std::span<const std::uint8_t> sealed_file(reinterpret_cast<const std::uint8_t*>(sealed_words + 1), sealed_words[0]);
    std::vector<std::uint8_t> plain;
    tas::SealedHeader header;
    const auto key = sealed::shader_key(big);
    const auto result = tas::open_sealed(key, sealed_file, plain, &header);
    if (result == tas::OpenResult::other_key)
        out.problem = "Your copy of Skate 3's data/big/shaders_final.big (" + file.string() + ", key " + tas::key_id_text(tas::key_id(key)) +
                      ") is not the one this build's shaders were made from (key " + tas::key_id_text(header.key_id) + "): they stay locked.";
    else if (result != tas::OpenResult::ok)
        out.problem = std::string("The sealed shaders did not open: ") + tas::describe(result);
    else if (header.abi != sealed::kBundleVersion || !sealed::unpack(plain, out.modules))
        out.problem = "The sealed shaders are not this build's layout.";
    else
        std::cout << "SEALED_SHADERS opened with " << file.string() << " (key " << tas::key_id_text(header.key_id) << ", " << plain.size() << " bytes)\n";
    return out;
}

} // namespace

std::span<const std::uint32_t> sealed_module(sealed::Module module) {
    static const Opened opened = open_bundle(); // (a function-local static: opened once, also when a compile thread asks first)
    if (!opened.problem.empty()) throw std::runtime_error(opened.problem);
    return opened.modules[module];
}

} // namespace skate3::render
