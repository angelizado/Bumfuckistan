// SPDX-License-Identifier: GPL-3.0-only
// ==== update check ==== update_check.hpp: the release list as GitHub gives it, this build against it, the row's version text.
#include "update_check.hpp"

#include <iostream>

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (!ok) { std::cerr << "FAIL " << what << '\n'; ++failures; }
}
} // namespace

int main() {
    using namespace update_check;
    check(build_in("Playtest build 671478") == "671478", "build in a name");
    check(build_in("build:671478").empty() && build_in("build 67147").empty() && build_in("rebuild").empty(), "no build number");
    check(build_in("notes\nbuild  997639\nmore") == "997639", "build in notes");
    // newest first by published_at; drafts and pre-releases left out; a build from the notes when the name has none
    const auto releases = parse_releases(R"([
        {"tag_name":"V.0.3.2","name":"Community Edition 0.3.2 build 280748","body":"","draft":false,"prerelease":false,"published_at":"2026-12-15T10:00:00Z"},
        {"tag_name":"V.0.3.5","name":"next","body":"","draft":true,"prerelease":false,"published_at":"2026-12-20T10:00:00Z"},
        {"tag_name":"V.0.3.4","name":"Community Edition 0.3.4","body":"Signed: build 671478","draft":false,"prerelease":false,"published_at":"2026-12-18T10:00:00Z"},
        {"tag_name":"beta","name":"build 111111","body":"","draft":false,"prerelease":true,"published_at":"2026-12-19T10:00:00Z"}])");
    check(releases.size() == 2 && releases[0].tag == "V.0.3.4" && releases[0].build == "671478" && releases[1].build == "280748", "release list");
    check(decide(releases, "671478").status == Status::current && decide(releases, "671478").installed_tag == "V.0.3.4", "current");
    const auto old = decide(releases, "280748");
    check(old.status == Status::update && old.latest.tag == "V.0.3.4" && old.installed_tag == "V.0.3.2", "older release");
    check(decide(releases, "123456").status == Status::unknown && decide(releases, "dev").status == Status::unknown, "not a release");
    check(decide({}, "671478").status == Status::none, "no releases");
    check(version_text("671478", "V.0.3.4") == "Version V.0.3.4 (build 671478)" && version_text("123456", "") == "Version: build 123456" &&
          version_text("dev", "") == "Version: development build", "version text");
    bool threw = false;
    try { (void)parse_releases("not json"); } catch (const std::exception&) { threw = true; }
    check(threw, "a broken answer throws");
    std::cout << (failures ? "update_check FAILED\n" : "update_check ok\n");
    return failures ? 1 : 0;
}
