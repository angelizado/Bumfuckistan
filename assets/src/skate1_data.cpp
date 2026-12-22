#include "skate3/assets/skate1_data.hpp"

#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace skate3::assets {
namespace {

std::string lower(std::string s) {
    for (char& c : s) c = c == '\\' ? '/' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

} // namespace

Skate1Big::Skate1Big(const std::filesystem::path& path) : big_(path) {}

bool Skate1Big::contains(std::string_view path) const {
    return big_.find(path) != nullptr;
}

std::optional<std::vector<std::uint8_t>> Skate1Big::read(std::string_view path) const {
    const BigEntry* entry = big_.find(path);
    if (!entry) return std::nullopt;
    return big_.read(*entry);
}

std::vector<std::string> Skate1Big::entries() const {
    std::vector<std::string> out;
    out.reserve(big_.entries().size());
    for (const auto& e : big_.entries()) out.push_back(e.path);
    return out;
}

std::vector<std::string> Skate1Big::entries_with_prefix(std::string_view prefix) const {
    const std::string p = lower(std::string(prefix));
    std::vector<std::string> out;
    for (const auto& e : big_.entries()) {
        const std::string lp = lower(e.path);
        if (lp.compare(0, p.size(), p) == 0) out.push_back(e.path);
    }
    return out;
}

std::shared_ptr<const Skate1Characters> Skate1Characters::open(const std::filesystem::path& data) {
    auto out = std::make_shared<Skate1Characters>();
    std::error_code ec;
    const auto take = [&](const char* name) -> std::unique_ptr<Skate1Big> {
        const auto path = data / "content" / name;
        if (!skate3::io::is_regular_file(path, ec)) return nullptr;
        try {
            return std::make_unique<Skate1Big>(path);
        } catch (const std::exception&) {
            return nullptr;
        }
    };
    out->cas_ = take("createacharacter.big");
    out->marquee_ = take("marquee.big");
    if (!out->cas_ && !out->marquee_) return nullptr;
    return out;
}

bool Skate1Characters::has(std::string_view category) const {
    return category == "createacharacter" ? static_cast<bool>(cas_) : category == "marquee" ? static_cast<bool>(marquee_) : false;
}

const Skate1Big* Skate1Characters::big(std::string_view category) const {
    return category == "createacharacter" ? cas_.get() : category == "marquee" ? marquee_.get() : nullptr;
}

std::optional<std::vector<std::uint8_t>> Skate1Characters::read(std::string_view category, std::string_view path) const {
    const Skate1Big* b = big(category);
    return b ? b->read(path) : std::nullopt;
}

std::string Skate1Characters::describe() const {
    std::string out;
    for (const auto* b : {cas_.get(), marquee_.get()})
        if (b) out += (out.empty() ? "" : ", ") + b->path().filename().string() + " (" + std::to_string(b->size()) + " entries)";
    return out;
}

} // namespace skate3::assets
