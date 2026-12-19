// SPDX-License-Identifier: GPL-3.0-only
// ==== replay studio ==== bundle.hpp. HOST (Community Edition).
#include "skate3/replay/studio/bundle.hpp"

#include "skate3/io/long_path.hpp"

#include <charconv>
#include <sstream>
#include <stdexcept>

namespace skate3::replay::studio {

namespace {
constexpr std::string_view kMagic = "S3REPLAY 1\n";
constexpr std::uint64_t kMaxFile = 1ull << 31; // 2 GiB: anything larger is not a project
}

bool safe_bundle_name(std::string_view name) {
    if (name.empty() || name.size() > 240 || name.front() == '/' || name.find('\\') != std::string_view::npos || name.find(':') != std::string_view::npos)
        return false;
    std::size_t start = 0;
    while (start <= name.size()) {
        const auto slash = name.find('/', start);
        const auto part = name.substr(start, slash == std::string_view::npos ? std::string_view::npos : slash - start);
        if (part.empty() || part == "." || part == ".." || part.find(' ') == 0) return false;
        if (slash == std::string_view::npos) break;
        start = slash + 1;
    }
    for (const char c : name) if (static_cast<unsigned char>(c) < 0x20 || c == '\n') return false;
    return true;
}

std::vector<std::uint8_t> bundle_bytes(const Bundle& b) {
    std::string out(kMagic);
    const auto manifest = json::write(b.manifest);
    out += "manifest " + std::to_string(manifest.size()) + "\n" + manifest + "\n";
    for (const auto& [name, bytes] : b.files) {
        if (!safe_bundle_name(name)) throw std::runtime_error("replay project: a file named \"" + name + "\" cannot go in it");
        out += "file " + name + " " + std::to_string(bytes.size()) + "\n";
        out.append(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        out += "\n";
    }
    out += "end\n";
    return {out.begin(), out.end()};
}

Bundle bundle_from_bytes(const std::vector<std::uint8_t>& data) {
    const std::string_view text(reinterpret_cast<const char*>(data.data()), data.size());
    if (text.substr(0, kMagic.size()) != kMagic) throw std::runtime_error("not a replay project");
    std::size_t pos = kMagic.size();
    const auto line = [&]() -> std::string_view {
        const auto nl = text.find('\n', pos);
        if (nl == std::string_view::npos) throw std::runtime_error("replay project cut short");
        const auto l = text.substr(pos, nl - pos);
        pos = nl + 1;
        return l;
    };
    const auto block = [&](std::uint64_t n) -> std::string_view {
        if (n > kMaxFile || pos + n + 1 > text.size() || text[pos + n] != '\n') throw std::runtime_error("replay project cut short or damaged");
        const auto b = text.substr(pos, n);
        pos += n + 1;
        return b;
    };
    const auto number = [](std::string_view s) {
        std::uint64_t v = 0;
        const auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
        if (ec != std::errc{} || p != s.data() + s.size()) throw std::runtime_error("replay project: a bad size");
        return v;
    };
    Bundle b;
    bool manifest = false, ended = false;
    while (pos < text.size()) {
        const auto l = line();
        if (l == "end") { ended = true; break; }
        if (l.substr(0, 9) == "manifest ") {
            const auto body = block(number(l.substr(9)));
            try { b.manifest = json::parse(body); } catch (const std::exception& e) { throw std::runtime_error(std::string("replay project manifest: ") + e.what()); }
            manifest = true;
        } else if (l.substr(0, 5) == "file ") {
            const auto rest = l.substr(5);
            const auto space = rest.rfind(' ');
            if (space == std::string_view::npos) throw std::runtime_error("replay project: a bad file line");
            const std::string name(rest.substr(0, space));
            if (!safe_bundle_name(name)) throw std::runtime_error("replay project: a file named \"" + name + "\" is refused");
            const auto body = block(number(rest.substr(space + 1)));
            b.files.emplace_back(name, std::vector<std::uint8_t>(body.begin(), body.end()));
        } else throw std::runtime_error("replay project: an unknown line (made by a newer game?)");
    }
    if (!manifest || !ended) throw std::runtime_error("replay project cut short");
    return b;
}

void write_bundle(const std::filesystem::path& file, const Bundle& b) {
    const auto bytes = bundle_bytes(b);
    auto part = file;
    part += ".part";
    {
        skate3::io::ofstream out(part, std::ios::binary | std::ios::trunc);
        if (!out) throw std::runtime_error("cannot write " + file.filename().string());
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!out) throw std::runtime_error("cannot write " + file.filename().string());
    }
    std::error_code ec;
    skate3::io::rename(part, file, ec);
    if (ec) throw std::runtime_error("cannot finish " + file.filename().string() + ": " + ec.message());
}

Bundle read_bundle(const std::filesystem::path& file) {
    skate3::io::ifstream in(file, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open " + file.filename().string());
    std::ostringstream s;
    s << in.rdbuf();
    const auto text = s.str();
    return bundle_from_bytes(std::vector<std::uint8_t>(text.begin(), text.end()));
}

json::Value read_bundle_manifest(const std::filesystem::path& file) {
    skate3::io::ifstream in(file, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open " + file.filename().string());
    std::string magic(kMagic.size(), '\0'), line;
    if (!in.read(magic.data(), static_cast<std::streamsize>(magic.size())) || magic != kMagic) throw std::runtime_error("not a replay project");
    if (!std::getline(in, line) || line.substr(0, 9) != "manifest ") throw std::runtime_error("replay project cut short");
    std::uint64_t n = 0;
    const auto [p, ec] = std::from_chars(line.data() + 9, line.data() + line.size(), n);
    if (ec != std::errc{} || p != line.data() + line.size() || n > kMaxFile) throw std::runtime_error("replay project: a bad size");
    std::string body(static_cast<std::size_t>(n), '\0');
    if (!in.read(body.data(), static_cast<std::streamsize>(n))) throw std::runtime_error("replay project cut short");
    try { return json::parse(body); } catch (const std::exception& e) { throw std::runtime_error(std::string("replay project manifest: ") + e.what()); }
}

} // namespace skate3::replay::studio
