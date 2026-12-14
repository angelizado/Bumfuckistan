// SPDX-License-Identifier: GPL-3.0-only
// skate3_shader_seal: build step (renderer/CMakeLists.txt). Seals the shader modules that hold translated game programs under the
// key of the builder's own shaders_final.big, so the exe carries them only as ciphertext (renderer/src/sealed_shaders.hpp).
//
//   skate3_shader_seal <shaders_final.big> <out.inc> <world.spv> <world plain.spv> <character.spv> <character plain.spv> <shadow post.spv>
//
// out.inc: a C initializer list of 32-bit words: the sealed file's byte count, then its bytes (little endian, zero padded).
// Before writing, the sealed file is opened again with the key (must give the modules back) and with another key (must refuse).
#include "sealed_shaders.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>

using namespace skate3;
using namespace skate3::render;

namespace {
std::vector<std::uint8_t> read(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot read " + path.string());
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
}

int main(int argc, char** argv) {
    try {
        if (argc != 3 + static_cast<int>(sealed::module_count))
            throw std::runtime_error("usage: skate3_shader_seal <shaders_final.big> <out.inc> <5 SPIR-V modules in sealed::Module order>");
        const auto big = read(argv[1]);
        if (big.empty()) throw std::runtime_error(std::string("empty key file ") + argv[1]);
        sealed::Modules modules;
        for (std::size_t i = 0; i < sealed::module_count; ++i) {
            const auto bytes = read(argv[3 + i]);
            if (bytes.size() < 4 || bytes.size() % 4) throw std::runtime_error(std::string("not SPIR-V: ") + argv[3 + i]);
            modules[i].resize(bytes.size() / 4);
            std::memcpy(modules[i].data(), bytes.data(), bytes.size());
            if (modules[i][0] != sealed::kSpirvMagic) throw std::runtime_error(std::string("not SPIR-V: ") + argv[3 + i]);
        }
        const auto key = sealed::shader_key(big);
        auto file = tas::seal(key, sealed::pack(modules), sealed::kBundleVersion);

        std::vector<std::uint8_t> plain;
        sealed::Modules again;
        tas::SealedHeader header;
        auto other = key;
        other[0] ^= 1;
        if (tas::open_sealed(key, file, plain, &header) != tas::OpenResult::ok || header.abi != sealed::kBundleVersion ||
            !sealed::unpack(plain, again) || again != modules || tas::open_sealed(other, file, plain) != tas::OpenResult::other_key)
            throw std::runtime_error("self-check failed: the sealed file does not open with its key only");

        const std::size_t bytes = file.size();
        file.resize((bytes + 3) / 4 * 4);
        std::ofstream out(argv[2], std::ios::binary | std::ios::trunc);
        out << "{" << bytes;
        char text[16];
        for (std::size_t at = 0; at < file.size(); at += 4) {
            std::uint32_t word = 0;
            std::memcpy(&word, file.data() + at, 4);
            std::snprintf(text, sizeof text, ",0x%08x", word);
            out << (at % 48 ? "" : "\n") << text;
        }
        out << "}\n";
        if (!out.flush()) throw std::runtime_error(std::string("cannot write ") + argv[2]);
        std::printf("SEALED_SHADERS %zu modules, %zu bytes, key %s\n", static_cast<std::size_t>(sealed::module_count), bytes,
                    tas::key_id_text(tas::key_id(key)).c_str());
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "skate3_shader_seal: %s\n", e.what());
        return 1;
    }
}
