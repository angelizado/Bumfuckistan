// ==== demo owner ==== (HOST, user 2026-12-21: "make a local exe file drag it on gives the hwid and username ... private tool") The
// moderators' reader of a demo's "owner" line (skate3/online/demo_owner.hpp): drag .s3demo files onto skate3_demo_id.exe and it shows,
// for each, the online name the recording game was set to and its machine's hardware IDs (the digests a sign-in sends; the same a
// server's hwid-bans.json holds), whether a ban there already holds one of them, and the entry that bans that machine.
//   skate3_demo_id.exe <demo files...>   (or dropped on it; it waits for Enter when it has a console of its own)
//   skate3_demo_id.exe --new-key         makes demo-id.key beside the exe (never over one) and prints its public half for the game
// Its key: demo-id.key beside the exe, 64 hexadecimal digits, the secret half. Never in the repo, never shipped: lose it and no
// demo's owner can be read; give it away and anyone can.
#include "skate3/online/demo_owner.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace online = skate3::online;
namespace fs = std::filesystem;

namespace {

fs::path beside_exe(const wchar_t* name) {
    std::wstring path(MAX_PATH, L'\0');
    for (;;) {
        const DWORD n = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (n < path.size()) { path.resize(n); break; }
        path.resize(path.size() * 2);
    }
    return fs::path(path).parent_path() / name;
}

std::string read_text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

const char* kind_name(std::uint8_t kind) {
    switch (kind) {
    case online::hardware::kind::MACHINE_ID: return "Windows machine id";
    case online::hardware::kind::SYSTEM_UUID: return "system UUID       ";
    case online::hardware::kind::SYSTEM_SERIAL: return "system serial     ";
    case online::hardware::kind::BOARD_SERIAL: return "board serial      ";
    case online::hardware::kind::DISK: return "disk              ";
    default: return "other             ";
    }
}

// The name of the ban in hwid-bans.json holding `digest` (64 lowercase hex digits); "" none.
// shortcut: a text search of the server's own pretty-printed file (each ban's "name" before its "hardware"), not a JSON parser;
// upgrade if hand-edited ban files come out wrong.
std::string ban_holding(const std::string& bans, const std::string& digest) {
    std::string lowered = bans;
    std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const auto hit = lowered.find('"' + digest + '"');
    if (hit == std::string::npos) return {};
    const auto name = bans.rfind("\"name\"", hit);
    if (name == std::string::npos) return "(a ban without a name)";
    const auto open = bans.find('"', bans.find(':', name) + 1), close = open == std::string::npos ? open : bans.find('"', open + 1);
    return open == std::string::npos || close == std::string::npos ? "(a ban)" : bans.substr(open + 1, close - open - 1);
}

int new_key() {
    const auto path = beside_exe(L"demo-id.key");
    if (fs::exists(path)) {
        std::cout << path.string() << " is there already: it is kept (a new key could not read the demos made for the old one).\n";
        const auto secret = online::key_from_hex(read_text(path).substr(0, 64));
        if (secret) std::cout << "Its public half: " << online::to_hex(online::x25519_base(*secret)) << '\n';
        return secret ? 0 : 1;
    }
    online::Key32 secret{};
    if (!online::random_bytes(secret)) { std::cout << "No random bytes from the system: no key made.\n"; return 1; }
    std::ofstream(path, std::ios::binary) << online::to_hex(secret) << '\n';
    std::cout << "Made " << path.string() << " (keep it private, keep a copy).\nIts public half, for online/src/demo_owner.cpp:\n"
              << online::to_hex(online::x25519_base(secret)) << '\n';
    return 0;
}

void read_demo(const fs::path& demo, const online::Key32& secret, const std::string& bans, bool have_bans) {
    std::cout << "\n== " << demo.filename().string() << '\n';
    std::ifstream in(demo, std::ios::binary);
    if (!in) { std::cout << "   cannot be opened\n"; return; }
    std::string line, build = "?", map = "?", owner;
    std::getline(in, line);
    if (!line.starts_with("S3DEMO")) { std::cout << "   not a demo file\n"; return; }
    while (std::getline(in, line) && !line.starts_with("profile ") && !line.starts_with("ticks")) { // the header (the owner line is in it)
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.starts_with("build ")) build = line.substr(6);
        else if (line.starts_with("map ")) map = line.substr(4);
        else if (line.starts_with("owner ")) owner = line.substr(6);
    }
    const std::string all = read_text(demo);
    const auto seal_at = all.rfind("\nseal ");
    const bool sealed = seal_at != std::string::npos && seal_at + 1 + 70 == all.size(); // ("seal <64 hex>\n", the last line)
    std::cout << "   build " << build << ", map " << map << ", " << (sealed ? "sealed (an official build's live run)" : "no seal") << '\n';
    if (owner.empty()) { std::cout << "   no owner line: recorded before 2026-12-21 or by a build without it\n"; return; }
    std::vector<std::uint8_t> box;
    const auto nibble = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
    for (std::size_t i = 0; i + 1 < owner.size(); i += 2) {
        const int hi = nibble(owner[i]), lo = nibble(owner[i + 1]);
        if (hi < 0 || lo < 0) { box.clear(); break; }
        box.push_back(static_cast<std::uint8_t>(hi << 4 | lo));
    }
    const auto who = online::open_demo_owner(box, secret);
    if (!who) { std::cout << "   the owner line does not open with this key (another key, or the line was changed)\n"; return; }
    std::cout << "   online name   " << (who->name.empty() ? "(none set)" : who->name) << '\n';
    std::cout << "   hardware IDs  " << who->hardware.size() << (who->hardware.empty() ? " (the machine gave none)" : "") << '\n';
    std::string entry, banned;
    for (const auto& id : who->hardware) {
        const auto hex = online::to_hex(id.digest);
        std::cout << "     " << kind_name(id.kind) << "  " << hex << '\n';
        entry += std::string(entry.empty() ? "" : ", ") + '"' + hex + '"';
        if (const auto ban = have_bans ? ban_holding(bans, hex) : std::string(); !ban.empty() && banned.empty()) banned = ban;
    }
    if (have_bans) std::cout << "   hwid-bans.json: " << (banned.empty() ? "no ban holds these IDs" : "BANNED already, under \"" + banned + '"') << '\n';
    std::string name; // (as JSON text)
    for (const char c : who->name) name += c == '"' || c == '\\' ? std::string{'\\', c} : static_cast<unsigned char>(c) < 0x20 ? std::string(" ") : std::string{c};
    if (!who->hardware.empty())
        std::cout << "   to ban this machine, an entry for hwid-bans.json:\n     \"demo-" << online::to_hex(who->hardware.front().digest).substr(0, 8)
                  << "\": {\"name\": \"" << name << "\", \"hardware\": [" << entry << "]}\n";
}

} // namespace

int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    DWORD process = 0;
    const bool own_console = GetConsoleProcessList(&process, 1) == 1; // (dropped on it: no shell to keep the window open)
    int result = 0;
    if (argc == 2 && std::wstring_view(argv[1]) == L"--new-key") result = new_key();
    else if (argc < 2) {
        std::cout << "Drag .s3demo files onto skate3_demo_id.exe to see who recorded them (or: skate3_demo_id.exe <demo files>).\n";
    } else {
        const auto key_file = beside_exe(L"demo-id.key");
        const auto secret = fs::exists(key_file) ? online::key_from_hex(read_text(key_file).substr(0, 64)) : std::nullopt;
        if (!secret) {
            std::cout << "No key: put demo-id.key beside this exe (" << key_file.string() << ").\n";
            result = 1;
        } else {
            const auto ban_file = beside_exe(L"hwid-bans.json");
            const bool have_bans = fs::exists(ban_file);
            const std::string bans = have_bans ? read_text(ban_file) : std::string();
            if (!have_bans) std::cout << "(no hwid-bans.json beside this exe: put the server's copy there to see who is banned already)\n";
            for (int i = 1; i < argc; ++i) read_demo(fs::path(argv[i]), *secret, bans, have_bans);
        }
    }
    if (own_console) {
        std::cout << "\nPress Enter to close.";
        std::string line;
        std::getline(std::cin, line);
    }
    return result;
}
