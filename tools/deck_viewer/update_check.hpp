// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== update check ==== (user 2026-12-19: "check updates in the game replace sign in/out of ea nation display the version number as the
// subtext, if there is a update ask the user if they want to update with skate 3s yes/no modal then if they say yes restart and load back
// into the game") HOST. The Options tab's Check for Updates row asks GitHub for the Community Edition's releases, the list the launcher
// reads (launcher/backend/updater.py RELEASES_URL), and tells the newest from this game's build (the playtest number the launcher's
// --build-id gives it). Yes hands the update to the launcher (launcher.exe --update-and-play <pid>: it waits for this game to close,
// downloads and checks the signed files, puts them in place and starts the game again, which comes back where the player was).
#include <skate3/replay/studio/json.hpp>

#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#pragma comment(lib, "winhttp.lib")

namespace update_check {

inline constexpr const wchar_t* kHost = L"api.github.com";
inline constexpr const wchar_t* kPath = L"/repos/driifty/Skate-3-Community-Edition/releases?per_page=20"; // updater.py RELEASES_URL

struct Release { std::string tag, build, published; };

// A release's build number: "build NNNNNN" in its name, else in its notes (updater.py parse_releases).
inline std::string build_in(std::string_view text) {
    for (std::size_t at = 0; (at = text.find("build", at)) != std::string_view::npos; at += 5) {
        std::size_t i = at + 5, digits = 0;
        while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i]))) ++i;
        if (i == at + 5) continue; // "build" then at least one space
        while (i + digits < text.size() && std::isdigit(static_cast<unsigned char>(text[i + digits]))) ++digits;
        if (digits == 6) return std::string(text.substr(i, 6));
    }
    return {};
}

// The published releases in the API's answer (a JSON list), newest first; drafts and pre-releases left out. Throws on a document
// that is not JSON.
inline std::vector<Release> parse_releases(std::string_view text) {
    namespace json = skate3::replay::studio::json;
    const auto doc = json::parse(text);
    std::vector<Release> out;
    if (!doc.is_array()) return out;
    for (const auto& item : doc.a) {
        if (!item.is_object() || item.boolean("draft", false) || item.boolean("prerelease", false)) continue;
        auto build = build_in(item.string("name"));
        if (build.empty()) build = build_in(item.string("body"));
        out.push_back({item.string("tag_name"), std::move(build), item.string("published_at")});
    }
    std::stable_sort(out.begin(), out.end(), [](const Release& a, const Release& b) { return a.published > b.published; });
    return out;
}

enum class Status { none, current, update, unknown };
struct Outcome { Status status = Status::none; Release latest; std::string installed_tag; }; // installed_tag: this build's release ("" none)

// This build (its playtest number; "" / "dev": not a release) against the list: current when it is the newest's, update when it is an
// older release's, unknown when it is none of them (a playtest or dev build: the newest is offered anyway, as the launcher's Check now).
inline Outcome decide(const std::vector<Release>& releases, const std::string& build) {
    Outcome o;
    if (releases.empty()) return o;
    o.latest = releases.front();
    const auto mine = std::find_if(releases.begin(), releases.end(), [&](const Release& r) { return !build.empty() && r.build == build; });
    if (mine != releases.end()) o.installed_tag = mine->tag;
    o.status = mine == releases.begin() ? Status::current : mine != releases.end() ? Status::update : Status::unknown;
    return o;
}

// The row's helper text: "Version V.0.3.4 (build 671478)" when this build is a release, else its build number.
inline std::string version_text(const std::string& build, const std::string& tag) {
    if (build.empty() || build == "dev") return "Version: development build";
    return tag.empty() ? "Version: build " + build : "Version " + tag + " (build " + build + ")";
}

// The API's answer (the release list's JSON text), through WinHTTP (the system's proxy settings; nothing of the player's is sent).
// Throws std::runtime_error saying why it could not be read. Blocks: run it on a worker.
inline std::string fetch_releases() {
    struct Handle { HINTERNET h = nullptr; ~Handle() { if (h) WinHttpCloseHandle(h); } };
    const auto fail = [](const char* what) { throw std::runtime_error(std::string(what) + " (error " + std::to_string(GetLastError()) + ")"); };
    Handle session{WinHttpOpen(L"Skate3CE-Game", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
    if (!session.h) fail("no internet connection");
    WinHttpSetTimeouts(session.h, 5000, 5000, 8000, 8000);
    Handle connection{WinHttpConnect(session.h, kHost, INTERNET_DEFAULT_HTTPS_PORT, 0)};
    if (!connection.h) fail("GitHub could not be reached");
    Handle request{WinHttpOpenRequest(connection.h, L"GET", kPath, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)};
    if (!request.h) fail("GitHub could not be reached");
    if (!WinHttpSendRequest(request.h, L"Accept: application/vnd.github+json\r\n", static_cast<DWORD>(-1), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.h, nullptr))
        fail("GitHub could not be reached");
    DWORD code = 0, size = sizeof(code);
    WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &size, WINHTTP_NO_HEADER_INDEX);
    if (code != 200)
        throw std::runtime_error("GitHub answered " + std::to_string(code) + (code == 403 || code == 429 ? ": its limit for update checks is reached for now" : ""));
    std::string body;
    for (DWORD available = 0; WinHttpQueryDataAvailable(request.h, &available) && available;) {
        std::string chunk(available, '\0');
        DWORD got = 0;
        if (!WinHttpReadData(request.h, chunk.data(), available, &got)) fail("the answer broke off");
        body.append(chunk.data(), got);
        if (body.size() > (8u << 20)) throw std::runtime_error("the answer is too large");
    }
    return body;
}

} // namespace update_check
