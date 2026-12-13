// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== TAS ==== Opening the TAS core (HOST, Community Edition; docs/TAS.md). The exe carries the core sealed (seal.hpp); the key comes
// from an installed TAS mod. Where keys are looked for, in order:
//   --tas-key FILE                         a key file given on the command line
//   <gamedata>\tas\<mod>\mod\*.s3taskey    the launcher's copy of each enabled TAS mod (the playtest layout)
//   local\tas\*.s3taskey, local\tas\<mod>\mod\*.s3taskey   a developer's own
// The first key whose id matches the sealed core opens it. The core is mapped from memory (memory_module.hpp) and its API checked.
#include "skate3/tas/core_abi.h"
#include "skate3/tas/memory_module.hpp"
#include "skate3/tas/seal.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace skate3::tas {

// The sealed core built into this exe (tas/sealed/tas_core.sealed at build time; empty in a build without one).
std::span<const std::uint8_t> sealed_core();

// Key files in `places` (each a file, or a folder: its *.s3taskey and <sub>\mod\*.s3taskey), in order, each once.
std::vector<std::filesystem::path> find_key_files(const std::vector<std::filesystem::path>& places);

class Core {
public:
    // The core opened with the first key in `key_files` that fits. nullptr and `why` (a sentence for the player) otherwise.
    static std::unique_ptr<Core> open(std::span<const std::uint8_t> sealed, const std::vector<std::filesystem::path>& key_files, std::string* why);
    // The same with a key in hand (tests, the tools).
    static std::unique_ptr<Core> open_with(std::span<const std::uint8_t> sealed, const Key& key, std::string* why);

    const S3TasApi& api() const { return *api_; }
    std::string version() const { return api_->version ? api_->version() : ""; }
    const std::filesystem::path& key_file() const { return key_file_; }

private:
    std::unique_ptr<MemoryModule> module_;
    const S3TasApi* api_ = nullptr;
    std::filesystem::path key_file_;
};

// One TAS session over the core (C++ around the C interface).
class Session {
public:
    Session(std::shared_ptr<Core> core, std::function<void(const std::string&)> log);
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    const S3TasApi& api() const { return core_->api(); }
    S3TasCore* handle() const { return session_; }

    bool create(const std::string& name, const std::string& start);
    bool load(std::span<const std::uint8_t> bytes, std::string* error);
    std::vector<std::uint8_t> save();
    std::string start() const;
    S3TasInfo info() const;
    std::string take_name(std::uint32_t take) const;
    std::vector<S3TasPad> rows(std::uint32_t take, std::uint64_t from, std::uint64_t count) const;
    std::vector<std::uint64_t> checks(std::uint64_t from, std::uint64_t count) const;
    std::string take_message();
    // the project's markers (named ticks, in tick order); a name "" removes the one at `tick`
    struct Marker { std::uint64_t tick = 0; std::string name; };
    std::vector<Marker> markers() const;
    bool set_marker(std::uint64_t tick, const std::string& name);

private:
    std::shared_ptr<Core> core_;
    std::function<void(const std::string&)> log_;
    S3TasHost host_{};
    S3TasCore* session_ = nullptr;
};

} // namespace skate3::tas
