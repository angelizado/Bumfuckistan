// SPDX-License-Identifier: GPL-3.0-only
// ==== skater setups ==== saved looks of the player's skater (skater_setups.hpp).
#include "skate3/assets/skater_setups.hpp"

#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>

namespace skate3::assets {
namespace {

constexpr char kMagic[8] = {'S', '3', 'S', 'E', 'T', 'U', 'P', '\0'};
constexpr std::uint32_t kVersion = 1;

void put32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    for (int k = 0; k < 4; ++k) out.push_back(static_cast<std::uint8_t>(v >> (8 * k)));
}
void put_bytes(std::vector<std::uint8_t>& out, std::span<const std::uint8_t> bytes) {
    put32(out, static_cast<std::uint32_t>(bytes.size()));
    out.insert(out.end(), bytes.begin(), bytes.end());
}

struct Reader {
    std::span<const std::uint8_t> data;
    std::size_t at = 0;
    void need(std::size_t n) const {
        if (n > data.size() - at) throw std::runtime_error("skater setup: cut short");
    }
    std::uint32_t u32() {
        need(4);
        std::uint32_t v = 0;
        for (int k = 0; k < 4; ++k) v |= std::uint32_t(data[at + static_cast<std::size_t>(k)]) << (8 * k);
        at += 4;
        return v;
    }
    std::span<const std::uint8_t> bytes() {
        const std::uint32_t n = u32();
        need(n);
        const auto out = data.subspan(at, n);
        at += n;
        return out;
    }
};

int number_of(std::string_view id) { // setup_007 -> 7, anything else -> -1
    if (!id.starts_with("setup_") || id.size() <= 6) return -1;
    int n = 0;
    for (const char c : id.substr(6)) {
        if (c < '0' || c > '9' || n > 100000) return -1;
        n = n * 10 + (c - '0');
    }
    return n;
}

std::vector<std::uint8_t> read_file(const std::filesystem::path& path) {
    skate3::io::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("skater setup: cannot open " + path.string());
    return skate3::io::read_rest(in);
}

bool write_file(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes) {
    std::error_code ec;
    skate3::io::create_directories(path.parent_path(), ec);
    const auto temp = std::filesystem::path(path.string() + ".tmp");
    {
        skate3::io::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!out) return false;
    }
    skate3::io::rename(temp, path, ec);
    return !ec;
}

} // namespace

std::vector<std::uint8_t> encode_skater_setup(const SkaterSetupData& setup) {
    std::vector<std::uint8_t> out(std::begin(kMagic), std::end(kMagic));
    put32(out, kVersion);
    put_bytes(out, std::span(reinterpret_cast<const std::uint8_t*>(setup.name.data()), setup.name.size()));
    put_bytes(out, encode_cac_record(setup.record));
    put32(out, setup.portrait ? 1u : 0u);
    if (setup.portrait) {
        put32(out, setup.portrait->width);
        put32(out, setup.portrait->height);
        put32(out, setup.portrait->format);
        put32(out, setup.portrait->mips);
        put_bytes(out, setup.portrait->bytes);
    }
    if (!setup.host.empty()) put_bytes(out, std::span(reinterpret_cast<const std::uint8_t*>(setup.host.data()), setup.host.size()));
    return out;
}

SkaterSetupData decode_skater_setup(std::span<const std::uint8_t> data) {
    if (data.size() < sizeof kMagic || std::memcmp(data.data(), kMagic, sizeof kMagic) != 0) throw std::runtime_error("skater setup: not a setup file");
    Reader r{data, sizeof kMagic};
    if (const auto version = r.u32(); version != kVersion) throw std::runtime_error("skater setup: version " + std::to_string(version) + " is not read");
    SkaterSetupData setup;
    const auto name = r.bytes();
    setup.name.assign(name.begin(), name.end());
    setup.record = decode_cac_record(r.bytes());
    if (r.u32() != 0) {
        SaveTeamData::Slot slot;
        slot.width = r.u32();
        slot.height = r.u32();
        slot.format = r.u32();
        slot.mips = r.u32();
        const auto bytes = r.bytes();
        slot.bytes.assign(bytes.begin(), bytes.end());
        setup.portrait = std::move(slot);
    }
    if (r.at < r.data.size()) { // the host text, after the portrait (files from before have none)
        const auto host = r.bytes();
        setup.host.assign(host.begin(), host.end());
    }
    return setup;
}

std::vector<std::uint64_t> skater_setup_custom_ids(std::span<const std::uint8_t> file) {
    const auto custom = [](std::uint64_t id) { const auto tag = id >> 48; return tag == 0xCE5Cu || tag == 0xCE5Eu || tag == 0xCE61u; };
    const auto setup = decode_skater_setup(file);
    std::vector<std::uint64_t> out;
    for (const auto& p : setup.record.installed)
        for (const auto id : {p.model, p.material}) if (custom(id)) out.push_back(id);
    const auto& host = setup.host;
    const auto hex = [](char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; };
    for (std::size_t at = 0; at + 16 <= host.size(); ++at) {
        if (at > 0 && hex(host[at - 1])) continue; // a run's start only
        std::size_t n = 0;
        while (n < 16 && hex(host[at + n])) ++n;
        if (n < 16 || (at + 16 < host.size() && hex(host[at + 16]))) continue;
        if (const auto id = std::strtoull(host.substr(at, 16).c_str(), nullptr, 16); custom(id)) out.push_back(id);
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

std::vector<SkaterSetup> SkaterSetups::list(std::vector<std::string>* problems) const {
    std::vector<std::pair<int, SkaterSetup>> found;
    std::error_code ec;
    if (!skate3::io::is_directory(dir_, ec)) return {};
    for (skate3::io::directory_iterator it(dir_, ec), end; !ec && it != end; it.increment(ec)) {
        const auto path = it->path();
        if (path.extension() != ".s3setup") continue;
        const std::string id = path.stem().string();
        const int n = number_of(id);
        if (n < 0) continue;
        try {
            const auto bytes = read_file(path);
            found.push_back({n, {id, decode_skater_setup(bytes).name}});
        } catch (const std::exception& e) {
            if (problems) problems->push_back(path.filename().string() + ": " + e.what());
        }
    }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<SkaterSetup> out;
    for (auto& [n, setup] : found) out.push_back(std::move(setup));
    return out;
}

std::optional<SkaterSetupData> SkaterSetups::load(std::string_view id) const {
    if (number_of(id) < 0) return std::nullopt;
    try {
        return decode_skater_setup(read_file(file(id)));
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

std::string SkaterSetups::add(const SkaterSetupData& setup) const {
    int highest = 0;
    std::error_code ec;
    if (skate3::io::is_directory(dir_, ec))
        for (skate3::io::directory_iterator it(dir_, ec), end; !ec && it != end; it.increment(ec))
            if (it->path().extension() == ".s3setup") highest = std::max(highest, number_of(it->path().stem().string()));
    char id[32];
    std::snprintf(id, sizeof id, "setup_%03d", highest + 1);
    return write(id, setup) ? std::string(id) : std::string();
}

bool SkaterSetups::write(std::string_view id, const SkaterSetupData& setup) const {
    if (number_of(id) < 0) return false;
    return write_file(file(id), encode_skater_setup(setup));
}

bool SkaterSetups::remove(std::string_view id) const {
    if (number_of(id) < 0) return false;
    std::error_code ec;
    return skate3::io::remove(file(id), ec) && !ec;
}

std::string SkaterSetups::next_name(const std::vector<SkaterSetup>& setups) {
    for (int n = 1;; ++n) {
        const std::string name = "Skater " + std::to_string(n);
        if (std::none_of(setups.begin(), setups.end(), [&](const SkaterSetup& s) { return s.name == name; })) return name;
    }
}

std::optional<std::string> SkaterSetups::find_record(const CacRecordData& record, const std::string& host) const {
    const auto wanted = encode_cac_record(record);
    for (const auto& setup : list())
        if (const auto data = load(setup.id); data && encode_cac_record(data->record) == wanted && data->host == host) return setup.id;
    return std::nullopt;
}

} // namespace skate3::assets
