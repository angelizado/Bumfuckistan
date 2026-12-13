// SPDX-License-Identifier: GPL-3.0-only
// ==== TAS ==== core_loader.hpp: finding a key, opening the sealed core, a session over it.
#include "skate3/tas/core_loader.hpp"

#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <cwctype>
#include <iterator>
#include <set>
#include <sstream>

namespace skate3::tas {

// the sealed file this build embeds (generated: <build>/tas/generated/tas_sealed_core.cpp)
std::span<const unsigned char> embedded_sealed_core(std::string_view name);

std::span<const std::uint8_t> sealed_core() { return embedded_sealed_core("tas_core.sealed"); }

std::vector<std::filesystem::path> find_key_files(const std::vector<std::filesystem::path>& places) {
    std::vector<std::filesystem::path> out;
    std::set<std::wstring> seen;
    const auto add = [&](const std::filesystem::path& p) {
        std::error_code ec;
        auto canonical = std::filesystem::weakly_canonical(p, ec);
        auto key = (ec ? p : canonical).wstring();
        std::transform(key.begin(), key.end(), key.begin(), ::towlower);
        if (seen.insert(key).second) out.push_back(p);
    };
    const auto keys_in = [&](const std::filesystem::path& folder) {
        std::vector<std::filesystem::path> found;
        std::error_code ec;
        for (std::filesystem::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code fe;
            if (it->is_regular_file(fe) && it->path().extension() == ".s3taskey") found.push_back(it->path());
        }
        std::sort(found.begin(), found.end());
        for (const auto& f : found) add(f);
    };
    for (const auto& place : places) {
        if (place.empty()) continue;
        std::error_code ec;
        if (std::filesystem::is_regular_file(place, ec)) { add(place); continue; }
        if (!std::filesystem::is_directory(place, ec)) continue;
        keys_in(place);
        std::vector<std::filesystem::path> mods;
        for (std::filesystem::directory_iterator it(place, ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code de;
            if (it->is_directory(de)) mods.push_back(it->path());
        }
        std::sort(mods.begin(), mods.end());
        for (const auto& mod : mods) { keys_in(mod / "mod"); keys_in(mod); }
    }
    return out;
}

std::unique_ptr<Core> Core::open_with(std::span<const std::uint8_t> sealed, const Key& key, std::string* why) {
    const auto say = [&](std::string text) { if (why) *why = std::move(text); };
    std::vector<std::uint8_t> plain;
    SealedHeader header;
    const auto result = open_sealed(key, sealed, plain, &header);
    if (result != OpenResult::ok) { say(describe(result)); return nullptr; }
    if (header.abi != S3TAS_ABI_VERSION) { say("the TAS core was made for another version of the game"); return nullptr; }
    std::string error;
    auto module = MemoryModule::load(plain, &error);
    std::fill(plain.begin(), plain.end(), std::uint8_t{0}); // the opened bytes are not kept around
    if (!module) { say("the TAS core could not be started: " + error); return nullptr; }
    const auto get = reinterpret_cast<S3TasGetApi>(module->symbol(S3TAS_EXPORT_NAME));
    const S3TasApi* api = get ? get(S3TAS_ABI_VERSION) : nullptr;
    if (!api || api->abi != S3TAS_ABI_VERSION || api->size < sizeof(S3TasApi)) { say("the TAS core does not fit this game"); return nullptr; }
    std::unique_ptr<Core> core(new Core());
    core->module_ = std::move(module);
    core->api_ = api;
    return core;
}

std::unique_ptr<Core> Core::open(std::span<const std::uint8_t> sealed, const std::vector<std::filesystem::path>& key_files, std::string* why) {
    const auto say = [&](std::string text) { if (why) *why = std::move(text); };
    const auto header = read_sealed_header(sealed);
    if (!header) { say("this build of the game has no TAS core"); return nullptr; }
    if (key_files.empty()) { say("the TAS mod is not installed (no TAS key found)"); return nullptr; }
    std::string last = "no installed TAS key fits this game's TAS core";
    for (const auto& file : key_files) {
        skate3::io::ifstream in(file, std::ios::binary);
        std::ostringstream text;
        text << in.rdbuf();
        const auto key = parse_key_file(text.str());
        if (!key) { last = "the TAS key " + file.filename().string() + " is not a key file"; continue; }
        if (key_id(*key) != header->key_id) { last = describe(OpenResult::other_key); continue; }
        std::string reason;
        if (auto core = open_with(sealed, *key, &reason)) {
            core->key_file_ = file;
            return core;
        }
        last = reason;
    }
    say(last);
    return nullptr;
}

Session::Session(std::shared_ptr<Core> core, std::function<void(const std::string&)> log) : core_(std::move(core)), log_(std::move(log)) {
    host_.abi = S3TAS_ABI_VERSION;
    host_.user = this;
    host_.log = [](void* user, const char* line) {
        auto* self = static_cast<Session*>(user);
        if (self->log_ && line) self->log_(line);
    };
    session_ = api().create(&host_);
}

Session::~Session() {
    if (session_) api().destroy(session_);
}

bool Session::create(const std::string& name, const std::string& start) { return session_ && api().project_new(session_, name.c_str(), start.c_str()); }

bool Session::load(std::span<const std::uint8_t> bytes, std::string* error) {
    char buffer[512] = {};
    const bool ok = session_ && api().project_load(session_, bytes.data(), bytes.size(), buffer, sizeof buffer);
    if (!ok && error) *error = buffer[0] ? buffer : "the TAS file could not be read";
    return ok;
}

std::vector<std::uint8_t> Session::save() {
    std::vector<std::uint8_t> out;
    if (!session_) return out;
    api().project_save(session_, [](void* context, const std::uint8_t* bytes, std::size_t size) {
        auto* o = static_cast<std::vector<std::uint8_t>*>(context);
        o->insert(o->end(), bytes, bytes + size);
    }, &out);
    return out;
}

std::string Session::start() const {
    if (!session_) return {};
    const std::size_t n = api().project_start(session_, nullptr, 0);
    std::string out(n + 1, '\0');
    api().project_start(session_, out.data(), out.size());
    out.resize(n);
    return out;
}

S3TasInfo Session::info() const {
    S3TasInfo i{};
    if (session_) api().info(session_, &i);
    return i;
}

std::string Session::take_name(std::uint32_t take) const {
    if (!session_) return {};
    const std::size_t n = api().take_name(session_, take, nullptr, 0);
    std::string out(n + 1, '\0');
    api().take_name(session_, take, out.data(), out.size());
    out.resize(n);
    return out;
}

std::vector<S3TasPad> Session::rows(std::uint32_t take, std::uint64_t from, std::uint64_t count) const {
    std::vector<S3TasPad> out(static_cast<std::size_t>(count));
    if (!session_ || !count) return {};
    out.resize(static_cast<std::size_t>(api().rows(session_, take, from, count, out.data())));
    return out;
}

std::vector<std::uint64_t> Session::checks(std::uint64_t from, std::uint64_t count) const {
    std::vector<std::uint64_t> out(static_cast<std::size_t>(count));
    if (!session_ || !count) return {};
    out.resize(static_cast<std::size_t>(api().checks(session_, from, count, out.data())));
    return out;
}

std::vector<Session::Marker> Session::markers() const {
    std::vector<Marker> out;
    if (!session_) return out;
    const std::uint32_t n = api().marker_get(session_, 0, nullptr, nullptr, 0);
    for (std::uint32_t i = 0; i < n; ++i) {
        char name[128] = {};
        Marker m;
        api().marker_get(session_, i, &m.tick, name, sizeof name);
        m.name = name;
        out.push_back(std::move(m));
    }
    return out;
}

bool Session::set_marker(std::uint64_t tick, const std::string& name) { return session_ && api().marker_set(session_, tick, name.c_str()); }

std::string Session::take_message() {
    if (!session_) return {};
    char buffer[512] = {};
    api().take_message(session_, buffer, sizeof buffer);
    return buffer;
}

} // namespace skate3::tas
