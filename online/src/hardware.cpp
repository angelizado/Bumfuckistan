// ==== hardware IDs ==== the Skate 2 Rust port's 0.3.8 hardware.rs (hardware.hpp), its Windows reading only.
#include "skate3/online/hardware.hpp"

#include "skate3/online/crypto.hpp"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <optional>
#include <set>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace skate3::online::hardware {
namespace {

constexpr std::string_view kKey = "skate2-pc hardware id v1"; // the Rust game's own key: the same machine, the same IDs

bool ascii_space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r'; }
bool ascii_alnum(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool ascii_hex(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }
char upper(char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; }

// shortcut: ASCII white space only (Rust's split_whitespace also splits on Unicode spaces); the IDs read here are ASCII in
// practice, upgrade if a non-ASCII serial must match Skate 2's digest.
std::string normalize(std::string_view value) {
    std::string out;
    bool space = false;
    for (const char c : value) {
        if (c == '\0') continue;
        if (ascii_space(c)) {
            space = !out.empty();
            continue;
        }
        if (space) out.push_back(' ');
        space = false;
        out.push_back(upper(c));
    }
    return out;
}

} // namespace

HardwareId id_of(std::uint8_t kind, std::string_view value) {
    const std::string normalized = normalize(value);
    const std::uint8_t kind_byte[1] = {kind};
    const auto key = std::span(reinterpret_cast<const std::uint8_t*>(kKey.data()), kKey.size());
    HardwareId id;
    id.kind = kind;
    id.digest = hmac_sha256(key, {ByteSpan(kind_byte, 1), ByteSpan(reinterpret_cast<const std::uint8_t*>(normalized.data()), normalized.size())});
    return id;
}

bool real_serial(std::string_view value) {
    static constexpr std::string_view holds[] = {"tobefilled", "filledbyoem", "defaultstring", "serialnumber", "systemserial", "chassisserial",
                                                 "baseboardserial", "productname", "notspecified", "notapplicable", "notavailable", "notsupported",
                                                 "noassettag", "unknown", "invalid", "default", "none"};
    static constexpr std::string_view runs = "0123456789abcdefghijklmnopqrstuvwxyz";
    static constexpr std::string_view whole[] = {"empty", "null", "system", "string", "serial", "oemoem"};
    std::string squashed;
    for (const char c : value)
        if (ascii_alnum(c)) squashed.push_back(lower(c));
    const std::string reversed(squashed.rbegin(), squashed.rend());
    const std::set<char> different(squashed.begin(), squashed.end());
    return squashed.size() >= 4 && different.size() >= 3 &&
           std::none_of(std::begin(holds), std::end(holds), [&](std::string_view h) { return squashed.find(h) != std::string::npos; }) &&
           runs.find(squashed) == std::string_view::npos && runs.find(reversed) == std::string_view::npos &&
           std::find(std::begin(whole), std::end(whole), squashed) == std::end(whole);
}

bool real_uuid(const std::array<std::uint8_t, 16>& bytes) {
    const std::set<std::uint8_t> different(bytes.begin(), bytes.end());
    return different.size() >= 4 && !std::all_of(bytes.begin(), bytes.end(), [](std::uint8_t b) { return b < 0x10; });
}

bool real_machine_id(std::string_view value) {
    std::set<char> different;
    std::size_t digits = 0;
    for (const char c : value)
        if (ascii_hex(c)) ++digits, different.insert(lower(c));
    return digits >= 16 && different.size() > 1;
}

std::string uuid_text(const std::array<std::uint8_t, 16>& bytes, std::pair<int, int> version) {
    std::array<std::uint8_t, 16> ordered = bytes;
    if (version >= std::pair(2, 6)) {
        std::reverse(ordered.begin(), ordered.begin() + 4);
        std::reverse(ordered.begin() + 4, ordered.begin() + 6);
        std::reverse(ordered.begin() + 6, ordered.begin() + 8);
    }
    std::string text;
    char hex[3];
    for (std::size_t i = 0; i < ordered.size(); ++i) {
        if (i == 4 || i == 6 || i == 8 || i == 10) text.push_back('-');
        std::snprintf(hex, sizeof hex, "%02x", ordered[i]);
        text += hex;
    }
    return text;
}

// shortcut: a string's bytes are hashed as they are; Rust decodes them lossily (invalid UTF-8 -> U+FFFD), so a serial with
// invalid UTF-8 would hash differently from Skate 2's. Firmware strings are ASCII in practice.
std::vector<HardwareId> smbios_ids(std::span<const std::uint8_t> table, std::pair<int, int> version) {
    std::vector<HardwareId> ids;
    bool board = false;
    std::size_t at = 0;
    while (at + 4 <= table.size()) {
        const std::uint8_t structure = table[at];
        const std::size_t length = table[at + 1];
        if (length < 4 || at + length > table.size()) break;
        const auto formatted = table.subspan(at, length);
        const std::size_t start = at + length; // the strings, each ended by a NUL and the set by another
        std::size_t end = start;
        while (end + 1 < table.size() && !(table[end] == 0 && table[end + 1] == 0)) ++end;
        if (end + 1 >= table.size()) break;
        const auto strings = table.subspan(start, end - start);
        auto string = [&](std::size_t offset) -> std::optional<std::string> {
            if (offset >= formatted.size() || formatted[offset] == 0) return std::nullopt;
            std::size_t index = static_cast<std::size_t>(formatted[offset]) - 1, from = 0;
            for (std::size_t i = 0; i <= strings.size(); ++i) {
                if (i == strings.size() || strings[i] == 0) {
                    if (index == 0) return std::string(reinterpret_cast<const char*>(strings.data()) + from, i - from);
                    if (i == strings.size()) break;
                    --index;
                    from = i + 1;
                }
            }
            return std::nullopt;
        };
        if (structure == 1) {
            if (const auto serial = string(0x07); serial && real_serial(*serial)) ids.push_back(id_of(kind::SYSTEM_SERIAL, *serial));
            if (formatted.size() >= 0x18) {
                std::array<std::uint8_t, 16> uuid{};
                std::copy_n(formatted.begin() + 0x08, 16, uuid.begin());
                if (real_uuid(uuid)) ids.push_back(id_of(kind::SYSTEM_UUID, uuid_text(uuid, version)));
            }
        } else if (structure == 2 && !board) {
            board = true;
            if (const auto serial = string(0x07); serial && real_serial(*serial)) ids.push_back(id_of(kind::BOARD_SERIAL, *serial));
        } else if (structure == 127) {
            break;
        }
        at = end + 2;
    }
    return ids;
}

namespace {

std::vector<HardwareId> read() {
    std::vector<HardwareId> ids;
#ifdef _WIN32
    wchar_t guid[128] = {};
    DWORD guid_size = sizeof guid;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", L"MachineGuid", RRF_RT_REG_SZ, nullptr, guid, &guid_size) == ERROR_SUCCESS) {
        std::string text;
        for (const wchar_t* c = guid; *c; ++c) text.push_back(*c < 0x80 ? static_cast<char>(*c) : '?');
        if (real_machine_id(text)) ids.push_back(id_of(kind::MACHINE_ID, text));
    }
    // RawSMBIOSData: the calling method, the SMBIOS major and minor version, the DMI revision, the table's length (32 bits,
    // little-endian), then the table.
    const wchar_t* smbios_key = L"SYSTEM\\CurrentControlSet\\Services\\mssmbios\\Data";
    DWORD size = 0;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, smbios_key, L"SMBiosData", RRF_RT_REG_BINARY, nullptr, nullptr, &size) == ERROR_SUCCESS && size >= 8) {
        std::vector<std::uint8_t> data(size);
        if (RegGetValueW(HKEY_LOCAL_MACHINE, smbios_key, L"SMBiosData", RRF_RT_REG_BINARY, nullptr, data.data(), &size) == ERROR_SUCCESS && size >= 8) {
            data.resize(size);
            const std::size_t length = std::uint32_t(data[4]) | (std::uint32_t(data[5]) << 8) | (std::uint32_t(data[6]) << 16) | (std::uint32_t(data[7]) << 24);
            const auto table = std::span<const std::uint8_t>(data).subspan(8);
            const auto more = smbios_ids(table.first(std::min(length, table.size())), {data[1], data[2]});
            ids.insert(ids.end(), more.begin(), more.end());
        }
    }
#endif
    return ids;
}

} // namespace

const std::vector<HardwareId>& local() {
    static const std::vector<HardwareId> ids = [] {
        std::vector<HardwareId> out;
        for (const HardwareId& id : read()) {
            if (out.size() == MAX_IDS) break;
            if (std::none_of(out.begin(), out.end(), [&](const HardwareId& o) { return o.digest == id.digest; })) out.push_back(id);
        }
        return out;
    }();
    return ids;
}

} // namespace skate3::online::hardware
