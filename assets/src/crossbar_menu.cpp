#include "skate3/assets/crossbar_menu.hpp"
#include <algorithm>
#include <bit>
#include <utility>
#include <cmath>
#include <stdexcept>
#include <string_view>

namespace skate3::assets {
namespace {

// ---------------------------------------------------------------- image access
class Image {
public:
    Image(std::span<const std::uint8_t> bytes, std::uint32_t base) : bytes_(bytes), base_(base) {}
    std::uint32_t base() const { return base_; }
    std::uint32_t end() const { return base_ + static_cast<std::uint32_t>(bytes_.size()); }
    bool inside(std::uint32_t a) const { return a >= base_ && a < end(); }
    std::optional<std::uint32_t> word(std::uint32_t a) const {
        if (a < base_ || a - base_ + 4 > bytes_.size()) return std::nullopt;
        const auto* b = bytes_.data() + (a - base_);
        return (std::uint32_t{b[0]} << 24) | (std::uint32_t{b[1]} << 16) | (std::uint32_t{b[2]} << 8) | b[3];
    }
    std::optional<std::string> cstr(std::uint32_t a) const {
        if (!inside(a)) return std::nullopt;
        std::string s;
        for (std::uint32_t k = 0; k < 256 && inside(a + k); ++k) {
            const auto c = bytes_[a - base_ + k];
            if (!c) return s;
            if (c < 0x20 || c >= 0x7f) return std::nullopt;
            s.push_back(static_cast<char>(c));
        }
        return std::nullopt;
    }
    std::optional<std::string> string_at(std::uint32_t pointer) const {
        const auto p = word(pointer);
        return p ? cstr(*p) : std::nullopt;
    }
    std::vector<std::uint32_t> strings(std::string_view text) const {
        std::vector<std::uint32_t> found;
        const std::string needle = std::string(text) + '\0';
        const auto* data = reinterpret_cast<const char*>(bytes_.data());
        const std::string_view hay(data, bytes_.size());
        for (std::size_t at = hay.find(needle); at != std::string_view::npos; at = hay.find(needle, at + 1))
            if (at == 0 || bytes_[at - 1] == 0) found.push_back(base_ + static_cast<std::uint32_t>(at));
        return found;
    }
    std::vector<std::uint32_t> pointers_to(std::uint32_t value) const {
        std::vector<std::uint32_t> out;
        for (std::size_t i = 0; i + 4 <= bytes_.size(); i += 4)
            if (((std::uint32_t{bytes_[i]} << 24) | (std::uint32_t{bytes_[i + 1]} << 16) | (std::uint32_t{bytes_[i + 2]} << 8) | bytes_[i + 3]) == value)
                out.push_back(base_ + static_cast<std::uint32_t>(i));
        return out;
    }
    std::vector<std::uint32_t> pointers_to_string(std::string_view text) const {
        std::vector<std::uint32_t> out;
        for (auto s : strings(text)) for (auto p : pointers_to(s)) out.push_back(p);
        return out;
    }
    std::span<const std::uint8_t> bytes() const { return bytes_; }
private:
    std::span<const std::uint8_t> bytes_;
    std::uint32_t base_;
};

constexpr std::uint32_t item_record = 20, category_record = 12;
constexpr unsigned leaf_limit = 12, vtable_span = 9;

std::optional<CrossbarItem> read_item(const Image& img, std::uint32_t at) {
    const auto kind = img.word(at + 12);
    if (!kind) return std::nullopt;
    const auto k = static_cast<std::int32_t>(*kind);
    if (k < -1 || k > 64) return std::nullopt;
    auto name = img.string_at(at), label = img.string_at(at + 4), icon = img.string_at(at + 8), help = img.string_at(at + 16);
    if (!name || !label || !icon || !help || name->empty() || label->empty()) return std::nullopt;
    return CrossbarItem{*name, *label, *icon, *help, k};
}

bool identifier(const std::string& s) {
    return !s.empty() && !s.starts_with("ID_") &&
           std::all_of(s.begin(), s.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); });
}

std::optional<CrossbarCategory> read_category(const Image& img, std::uint32_t at) {
    auto name = img.string_at(at), label = img.string_at(at + 4), icon = img.string_at(at + 8);
    if (!name || !label || !icon) return std::nullopt;
    if (!identifier(*name) || !identifier(*icon) || !label->starts_with("ID_CROSSBAR_")) return std::nullopt;
    return CrossbarCategory{*name, *label, *icon};
}

// A tiny evaluator for the accessor leaf functions in the mode vtables.
struct Leaf { bool load = false; std::uint32_t value{}; };
std::optional<Leaf> leaf(const Image& img, std::uint32_t function, std::uint32_t r4, std::uint32_t r5) {
    std::array<std::optional<std::uint32_t>, 32> regs{};
    regs[4] = r4;
    regs[5] = r5;
    std::optional<std::pair<unsigned, std::uint32_t>> loaded;
    for (unsigned k = 0; k < leaf_limit; ++k) {
        const auto w = img.word(function + k * 4);
        if (!w) return std::nullopt;
        if (*w == 0x4e800020u) {
            if (loaded && loaded->first == 3) return Leaf{true, loaded->second};
            if (regs[3]) return Leaf{false, *regs[3]};
            return std::nullopt;
        }
        const unsigned op = *w >> 26, rd = (*w >> 21) & 31, ra = (*w >> 16) & 31, rb = (*w >> 11) & 31;
        const auto simm = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(*w & 0xffff)));
        auto base = [&]() -> std::optional<std::uint32_t> { return ra == 0 ? std::optional<std::uint32_t>(0u) : regs[ra]; };
        switch (op) {
        case 14: { const auto b = base(); if (!b) return std::nullopt; regs[rd] = *b + simm; break; }
        case 15: { const auto b = base(); if (!b) return std::nullopt; regs[rd] = *b + (simm << 16); break; }
        case 7: if (!regs[ra]) return std::nullopt; regs[rd] = *regs[ra] * simm; break;
        case 24: if (!regs[rd]) return std::nullopt; regs[ra] = *regs[rd] | (*w & 0xffff); break;
        case 21: {
            if (!regs[rd]) return std::nullopt;
            const unsigned sh = (*w >> 11) & 31, mb = (*w >> 6) & 31, me = (*w >> 1) & 31;
            const std::uint32_t mask = mb <= me ? ((0xffffffffu >> mb) & (0xffffffffu << (31 - me)))
                                                : ((0xffffffffu >> mb) | (0xffffffffu << (31 - me)));
            regs[ra] = std::rotl(*regs[rd], static_cast<int>(sh)) & mask;
            break;
        }
        case 31: {
            const unsigned xo = (*w >> 1) & 1023;
            if (xo == 266) { if (!regs[ra] || !regs[rb]) return std::nullopt; regs[rd] = *regs[ra] + *regs[rb]; }
            else if (xo == 23) {
                const auto b = base();
                if (!b || !regs[rb]) return std::nullopt;
                const auto address = *b + *regs[rb];
                loaded = std::make_pair(rd, address);
                regs[rd] = img.word(address);
            } else if (xo == 444 && rd == rb) regs[ra] = regs[rd];
            else return std::nullopt;
            break;
        }
        case 32: {
            const auto b = base();
            if (!b) return std::nullopt;
            const auto address = *b + simm;
            loaded = std::make_pair(rd, address);
            regs[rd] = img.word(address);
            break;
        }
        default: return std::nullopt;
        }
    }
    return std::nullopt;
}

std::optional<std::pair<std::uint32_t, std::uint32_t>> accessor(const Image& img, std::uint32_t function, bool two_d) {
    const auto origin = leaf(img, function, 0, 0);
    if (!origin || !origin->load) return std::nullopt;
    if (two_d) {
        const auto next_slot = leaf(img, function, 0, 1), next_row = leaf(img, function, 1, 0);
        if (!next_slot || !next_slot->load || !next_row || !next_row->load) return std::nullopt;
        const auto stride = (next_row->value - origin->value) / 4;
        if (next_slot->value == origin->value + 4 && next_row->value > origin->value && stride >= 2 && stride <= 16)
            return std::make_pair(origin->value, stride);
        return std::nullopt;
    }
    const auto next = leaf(img, function, 1, 0);
    if (!next || !next->load || next->value != origin->value + 4) return std::nullopt;
    return std::make_pair(origin->value, 1u);
}

// ==== online ==== The online modes' row accessor is not a leaf. It asks the tab accessor for the tab's category and, for
// the Multiplayer tab, calls a chooser that returns one of several row lists by the session's state (host or not, lobby or
// round, team game ...); every other tab reads a plain table (TU3 ONLINE_FREESKATE 0x825E83B8: chooser 0x8261FCB0, table
// 0x82205C88, 8 slots a tab; ONLINE_CHALLENGE 0x825E8448: chooser 0x8261FF58, table 0x82205E10, 9 slots a tab).
// The address the plain path loads for tab r31 and slot r30:
std::optional<std::uint32_t> indexed_address(const Image& img, std::uint32_t start, std::uint32_t tab, std::uint32_t slot) {
    std::array<std::optional<std::uint32_t>, 32> regs{};
    regs[31] = tab;
    regs[30] = slot;
    for (unsigned k = 0; k < 16; ++k) {
        const auto w = img.word(start + k * 4);
        if (!w) return std::nullopt;
        const unsigned op = *w >> 26, rd = (*w >> 21) & 31, ra = (*w >> 16) & 31, rb = (*w >> 11) & 31;
        const auto simm = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(*w & 0xffff)));
        switch (op) {
        case 14: if (ra && !regs[ra]) return std::nullopt; regs[rd] = (ra ? *regs[ra] : 0u) + simm; break;
        case 15: if (ra && !regs[ra]) return std::nullopt; regs[rd] = (ra ? *regs[ra] : 0u) + (simm << 16); break;
        case 21: {
            if (!regs[rd]) return std::nullopt;
            const unsigned sh = (*w >> 11) & 31, mb = (*w >> 6) & 31, me = (*w >> 1) & 31;
            const std::uint32_t mask = mb <= me ? ((0xffffffffu >> mb) & (0xffffffffu << (31 - me)))
                                                : ((0xffffffffu >> mb) | (0xffffffffu << (31 - me)));
            regs[ra] = std::rotl(*regs[rd], static_cast<int>(sh)) & mask;
            break;
        }
        case 31: {
            const unsigned xo = (*w >> 1) & 1023;
            if (xo == 266) { if (!regs[ra] || !regs[rb]) return std::nullopt; regs[rd] = *regs[ra] + *regs[rb]; break; }
            if (xo == 23) { if ((ra && !regs[ra]) || !regs[rb]) return std::nullopt; return (ra ? *regs[ra] : 0u) + *regs[rb]; }
            return std::nullopt;
        }
        default: return std::nullopt;
        }
    }
    return std::nullopt;
}

struct DynamicRows { std::uint32_t table{}, stride{}; std::vector<std::vector<std::uint32_t>> variants; };
std::optional<DynamicRows> dynamic_rows(const Image& img, std::uint32_t function, std::size_t item_count) {
    if (img.word(function) != 0x7d8802a6u) return std::nullopt; // mflr r12: a function that calls
    std::optional<std::uint32_t> plain, chooser;
    for (unsigned k = 1; k < 48; ++k) {
        const auto at = function + k * 4;
        const auto w = img.word(at);
        if (!w || *w == 0x4e800020u) break;
        const unsigned op = *w >> 26;
        if (op == 16 && !plain) // the first conditional branch: "not the Multiplayer tab", to the plain table
            plain = at + static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(*w & 0xfffc)));
        else if (op == 18 && (*w & 3) == 1 && plain && !chooser && at < *plain) { // bl chooser, before the plain path
            auto offset = static_cast<std::int32_t>(*w & 0x03fffffcu);
            if (offset & 0x02000000) offset -= 0x04000000;
            chooser = at + static_cast<std::uint32_t>(offset);
        }
    }
    if (!plain || !chooser || !img.inside(*chooser)) return std::nullopt;
    const auto origin = indexed_address(img, *plain, 0, 0), next_slot = indexed_address(img, *plain, 0, 1), next_tab = indexed_address(img, *plain, 1, 0);
    if (!origin || !next_slot || !next_tab || *next_slot != *origin + 4 || *next_tab <= *origin) return std::nullopt;
    const auto stride = (*next_tab - *origin) / 4;
    if (stride < 2 || stride > 16) return std::nullopt;
    DynamicRows out{*origin, stride, {}};
    // The chooser's lists: each `lis rX, hi` / `addi r3, rX, lo` that points at item indices ended by -1.
    std::array<std::optional<std::uint32_t>, 32> regs{};
    for (unsigned k = 0; k < 160; ++k) {
        const auto w = img.word(*chooser + k * 4);
        if (!w || (k && *w == 0x7d8802a6u)) break; // the next function
        const unsigned op = *w >> 26, rd = (*w >> 21) & 31, ra = (*w >> 16) & 31;
        const auto simm = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(*w & 0xffff)));
        if (op == 15 && ra == 0) regs[rd] = simm << 16;
        else if (op == 14 && ra && regs[ra]) {
            const auto value = *regs[ra] + simm;
            regs[rd] = value;
            if (rd != 3) continue;
            std::vector<std::uint32_t> list;
            bool ended = false;
            for (std::uint32_t s = 0; s < 16; ++s) {
                const auto v = img.word(value + s * 4);
                if (!v) break;
                if (*v == 0xffffffffu) { ended = true; break; }
                if (*v >= item_count) break;
                list.push_back(*v);
            }
            if (ended && !list.empty() && std::find(out.variants.begin(), out.variants.end(), list) == out.variants.end())
                out.variants.push_back(std::move(list));
        } else if (op == 14 || op == 15 || op == 32) regs[rd].reset(); // overwritten with something not followed here
    }
    if (out.variants.empty()) return std::nullopt;
    return out;
}

// The mode title out of a title function that is not a leaf (the online modes return the team title or the plain one).
std::optional<std::string> coded_title(const Image& img, std::uint32_t function) {
    std::array<std::optional<std::uint32_t>, 32> regs{};
    std::optional<std::string> team;
    for (unsigned k = 0; k < 40; ++k) {
        const auto w = img.word(function + k * 4);
        if (!w || (k && *w == 0x7d8802a6u)) break;
        const unsigned op = *w >> 26, rd = (*w >> 21) & 31, ra = (*w >> 16) & 31;
        const auto simm = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(*w & 0xffff)));
        if (op == 15 && ra == 0) regs[rd] = simm << 16;
        else if (op == 14 && ra && regs[ra]) {
            const auto value = *regs[ra] + simm;
            regs[rd] = value;
            if (const auto text = img.cstr(value); text && text->starts_with("ID_CROSSBAR_") && text->ends_with("_MODE_TITLE")) {
                if (text->find("_TEAM_") == std::string::npos) return text;
                if (!team) team = text;
            }
        } else if (op == 14 || op == 15 || op == 32) regs[rd].reset();
    }
    return team;
}

std::string mode_key(const CrossbarMode& mode) {
    auto main_has = [&](std::string_view name) {
        for (const auto& t : mode.tabs)
            if (t.category == "SinglePlayer" && std::find(t.items.begin(), t.items.end(), name) != t.items.end()) return true;
        return false;
    };
    if (mode.title == "ID_CROSSBAR_SINGLE_PLAYER_MODE_TITLE") return mode.slots == 9 ? "CareerPark" : "Career";
    if (mode.title == "ID_CROSSBAR_OFFLINE_FREESKATE_MODE_TITLE") {
        if (mode.slots == 9) return "FreePlayPark";
        return main_has("ResumeCareer") ? "FreePlay" : "FreeSkateRestricted";
    }
    std::string core = mode.title;
    if (core.starts_with("ID_CROSSBAR_")) core = core.substr(12);
    if (core.ends_with("_MODE_TITLE")) core.resize(core.size() - 11);
    return core;
}

} // namespace

CrossbarTables CrossbarTables::extract(std::span<const std::uint8_t> bytes, std::uint32_t base) {
    const Image img(bytes, base);
    CrossbarTables out;
    // Items: 20-byte records found through the pointer to "ReplayEditor".
    std::vector<std::uint32_t> anchors;
    for (auto p : img.pointers_to_string("ReplayEditor")) if (read_item(img, p)) anchors.push_back(p);
    if (anchors.size() != 1) throw std::runtime_error("crossbar items: " + std::to_string(anchors.size()) + " anchors");
    auto start = anchors[0];
    while (read_item(img, start - item_record)) start -= item_record;
    auto at = start;
    while (auto item = read_item(img, at)) { out.items.push_back(std::move(*item)); at += item_record; }
    // Categories sit right before the items (TU3) or right after them (disc).
    auto first = start;
    while (read_category(img, first - category_record)) first -= category_record;
    std::uint32_t last = start;
    if (first >= start) {
        first = at;
        last = at;
        while (read_category(img, last)) last += category_record;
    }
    for (auto a = first; a < last; a += category_record)
        if (auto c = read_category(img, a)) out.categories.push_back(std::move(*c));
    if (out.items.size() < 8 || out.categories.empty()) throw std::runtime_error("crossbar tables incomplete");
    out.items_address = start;
    out.categories_address = first;

    // Per-mode menus: vtables whose consecutive slots are a tab accessor and a row accessor.
    const auto words = bytes.size() / 4;
    auto word_at = [&](std::size_t i) { return *img.word(base + static_cast<std::uint32_t>(i * 4)); };
    auto code = [&](std::uint32_t w) { return w % 4 == 0 && img.inside(w); };
    for (std::size_t i = 0; i + vtable_span + 1 < words; ++i) {
        const auto tabs_fn = word_at(i), rows_fn = word_at(i + 1);
        if (!code(tabs_fn) || !code(rows_fn) || tabs_fn == rows_fn) continue;
        const auto tabs = accessor(img, tabs_fn, false);
        if (!tabs) continue;
        auto rows = accessor(img, rows_fn, true);
        std::vector<std::vector<std::uint32_t>> variants; // ==== online ==== the online modes' Multiplayer lists
        if (!rows)
            if (auto dynamic = dynamic_rows(img, rows_fn, out.items.size())) {
                rows = std::make_pair(dynamic->table, dynamic->stride);
                variants = std::move(dynamic->variants);
            }
        if (!rows) continue;
        std::optional<std::uint32_t> count;
        std::optional<std::string> title;
        for (std::size_t s = i + 2; s < i + 1 + vtable_span; ++s) {
            const auto slot = word_at(s);
            if (!code(slot)) continue;
            const bool short_fn = img.word(slot + 4) == 0x4e800020u || img.word(slot + 8) == 0x4e800020u;
            if (!short_fn) continue;
            const auto v = leaf(img, slot, 0, 0);
            if (!v || v->load) continue;
            if (v->value >= 1 && v->value <= 16) { if (!count) count = v->value; }
            else if (auto t = img.cstr(v->value); t && !t->empty() && !title) title = *t;
        }
        if (!title && !variants.empty())
            for (std::size_t s = i + 2; s < i + 1 + vtable_span && !title; ++s)
                if (const auto slot = word_at(s); code(slot)) title = coded_title(img, slot);
        if (!count || !title) continue;
        CrossbarMode mode;
        mode.title = *title;
        for (const auto& list : variants) {
            std::vector<std::string> names;
            for (const auto index : list) names.push_back(out.items[index].name);
            mode.variants.push_back(std::move(names));
        }
        mode.slots = rows->second;
        mode.vtable = base + static_cast<std::uint32_t>(i * 4) - 4;
        bool ok = true;
        for (std::uint32_t t = 0; t < *count && ok; ++t) {
            const auto category = img.word(tabs->first + t * 4);
            if (!category || static_cast<std::int32_t>(*category) < 0 || *category >= out.categories.size()) { ok = false; break; }
            CrossbarTab tab{out.categories[*category].name, {}};
            for (std::uint32_t s = 0; s < mode.slots; ++s) {
                const auto v = img.word(rows->first + (t * mode.slots + s) * 4);
                if (!v) { ok = false; break; }
                if (static_cast<std::int32_t>(*v) == -1) break;
                if (*v >= out.items.size()) { ok = false; break; }
                tab.items.push_back(out.items[*v].name);
            }
            mode.tabs.push_back(std::move(tab));
        }
        if (!ok) continue;
        auto key = mode_key(mode);
        auto taken = [&](const std::string& k) { return std::any_of(out.modes.begin(), out.modes.end(), [&](const auto& m) { return m.key == k; }); };
        if (taken(key)) { for (int n = 2;; ++n) if (!taken(key + "_" + std::to_string(n))) { key += "_" + std::to_string(n); break; } }
        mode.key = key;
        out.modes.push_back(std::move(mode));
    }
    if (out.modes.empty()) throw std::runtime_error("no per-mode crossbar menus found");

    // Apt keys (menu_tables.rs `keys`): 20-byte records, the name pointer at +4.
    auto key_at = [&](std::uint32_t at) -> std::optional<std::pair<std::string, std::uint32_t>> {
        auto name = img.string_at(at + 4);
        const auto released = img.word(at + 12), kind = img.word(at + 16), code = img.word(at + 8);
        if (!name || !name->starts_with("Apt") || !released || *released > 1 || !kind || *kind > 16 || !code) return std::nullopt;
        return std::make_pair(*name, *code);
    };
    for (auto p : img.pointers_to_string("AptStart")) {
        auto record = p - 4;
        if (!key_at(record)) continue;
        while (key_at(record - 20)) record -= 20;
        out.apt_keys_address = record;
        for (; key_at(record); record += 20) { auto k = *key_at(record); out.apt_keys.emplace(std::move(k.first), k.second); }
        break;
    }
    // TU3 FrontEnd screen registry (screen_table in FE_MENU_REFERENCE): 16-byte records
    // {flag (0/1), -1, template-name pointer, SWF-path pointer}. Locate by the CrossBar
    // template's string pointer, then require its known path and neighboring ChallengeMap.
    const auto screen_at = [&](std::uint32_t address) -> std::optional<CrossbarScreenTemplate> {
        const auto flags = img.word(address), terminator = img.word(address + 4);
        if (!flags || (*flags != 0u && *flags != 1u) || !terminator || *terminator != 0xffffffffu) return std::nullopt;
        auto name = img.string_at(address + 8), movie = img.string_at(address + 12);
        if (!name || !movie || name->empty() || movie->find(".swf") == std::string::npos) return std::nullopt;
        return CrossbarScreenTemplate{*name, *movie};
    };
    for (const auto pointer : img.pointers_to_string("CrossBar")) {
        if (pointer < img.base() + 8) continue;
        const auto anchor = pointer - 8;
        const auto row = screen_at(anchor);
        if (!row || row->name != "CrossBar" || row->movie != "main/core_menu.swf") continue;
        auto screen_begin = anchor;
        while (screen_begin >= img.base() + 16 && screen_at(screen_begin - 16)) screen_begin -= 16;
        std::vector<CrossbarScreenTemplate> candidate;
        for (auto screen_record = screen_begin; const auto screen_item = screen_at(screen_record); screen_record += 16) {
            candidate.push_back(*screen_item);
            if (candidate.size() > 1024) break;
        }
        const auto has = [&](std::string_view name, std::string_view movie) {
            return std::any_of(candidate.begin(), candidate.end(), [&](const auto& entry) { return entry.name == name && entry.movie == movie; });
        };
        if (candidate.size() >= 10 && has("ChallengeMap", "map/challengemap.swf")) {
            out.screen_templates = std::move(candidate);
            out.screen_templates_address = screen_begin;
            break;
        }
    }

    // Sub-option labels / helper texts: one 6-pointer row per sub_option_kind the items use (null = no entry).
    int kinds = 0;
    for (const auto& item : out.items) if (item.sub_option_kind >= 0 && item.sub_option_kind < 16) kinds = std::max(kinds, item.sub_option_kind + 1);
    const auto sub_table = [&](std::string_view first, std::uint32_t& address) {
        std::vector<std::array<std::string, 6>> table;
        const auto anchors = img.pointers_to_string(first);
        if (anchors.size() != 1) return table;
        address = anchors[0];
        for (int kind = 0; kind < kinds; ++kind) {
            std::array<std::string, 6> row{};
            for (std::uint32_t slot = 0; slot < 6; ++slot) {
                const auto at = address + (static_cast<std::uint32_t>(kind) * 6 + slot) * 4;
                if (const auto w = img.word(at); w && *w) if (auto s = img.cstr(*w)) row[slot] = *s;
            }
            table.push_back(std::move(row));
        }
        return table;
    };
    out.sub_option_labels = sub_table("ID_CROSSBAR_NEW_PARK", out.sub_option_labels_address);
    out.sub_option_helpers = sub_table("ID_CROSSBAR_MY_PARKS_HELPER_TEXT", out.sub_option_helpers_address);

    // Options rows {id, widget} (8 bytes), the screens' 16-word row lists right after them, the screen titles right
    // before them followed by a -1 word (so titles end at rows - 8).
    const auto settings_row = [&](std::uint32_t at) -> std::optional<SettingsRow> {
        auto id = img.string_at(at), widget = img.string_at(at + 4);
        if (!id || !widget || (*widget != "option" && *widget != "slider" && *widget != "selector")) return std::nullopt;
        return SettingsRow{*id, *widget};
    };
    for (const auto p : img.pointers_to_string("ID_GAMESETTINGS_SFXVOLUME")) {
        const auto row = settings_row(p);
        if (!row || row->widget != "slider") continue;
        auto rows_begin = p;
        while (settings_row(rows_begin - 8)) rows_begin -= 8;
        auto end = rows_begin;
        while (settings_row(end)) { out.settings_rows.push_back(*settings_row(end)); end += 8; }
        if (img.word(rows_begin - 4) != 0xffffffffu) { out.settings_rows.clear(); continue; }
        std::vector<std::string> titles;
        for (auto t = rows_begin - 8; t > img.base(); t -= 4) {
            auto title = img.string_at(t);
            if (!title || !title->starts_with("ID_GAMESETTINGS")) break;
            titles.insert(titles.begin(), *title);
        }
        for (std::size_t s = 0; s < titles.size(); ++s) {
            SettingsScreen screen{titles[s], {}};
            for (std::uint32_t k = 0; k < 16; ++k) {
                const auto v = img.word(end + static_cast<std::uint32_t>(s) * 64 + k * 4);
                if (!v || !*v || *v >= out.settings_rows.size()) break;
                screen.rows.push_back(static_cast<int>(*v));
            }
            out.settings_screens.push_back(std::move(screen));
        }
        out.settings_rows_address = rows_begin;
        break;
    }
    return out;
}

const CrossbarMode* CrossbarTables::mode(std::string_view key) const {
    for (const auto& m : modes) if (m.key == key) return &m;
    return nullptr;
}
const CrossbarItem* CrossbarTables::item(std::string_view name) const {
    for (const auto& i : items) if (i.name == name) return &i;
    return nullptr;
}
const CrossbarCategory* CrossbarTables::category(std::string_view name) const {
    for (const auto& c : categories) if (c.name == name) return &c;
    return nullptr;
}

const CrossbarScreenTemplate* CrossbarTables::screen_template(std::string_view name) const {
    for (const auto& screen : screen_templates) if (screen.name == name) return &screen;
    return nullptr;
}

// ---------------------------------------------------------------- formatting

std::u16string format_number(std::int64_t value) {
    const bool negative = value < 0;
    auto digits = std::to_string(negative ? -value : value);
    std::u16string out;
    for (std::size_t i = 0; i < digits.size(); ++i) {
        if (i && (digits.size() - i) % 3 == 0) out.push_back(u',');
        out.push_back(static_cast<char16_t>(digits[i]));
    }
    return negative ? u"-" + out : out;
}

std::u16string format_custom(const std::u16string& pattern, std::span<const std::u16string> arguments) {
    std::u16string out;
    for (std::size_t i = 0; i < pattern.size(); ++i) {
        if (pattern[i] == u'{') {
            const auto close = pattern.find(u'}', i);
            if (close != std::u16string::npos && i + 1 < close && pattern[i + 1] >= u'0' && pattern[i + 1] <= u'9') {
                const auto index = static_cast<std::size_t>(pattern[i + 1] - u'0');
                if (index < arguments.size()) out += arguments[index];
                i = close;
                continue;
            }
        }
        out.push_back(pattern[i]);
    }
    return out;
}

// ---------------------------------------------------------------- model

CrossbarMenuModel::CrossbarMenuModel(const CrossbarTables& tables, const AptLocalization* localization, std::string mode_key)
    : tables_(&tables), localization_(localization), mode_(tables.mode(mode_key)) {
    if (!mode_) throw std::runtime_error("crossbar mode not found: " + mode_key);
    option_.assign(mode_->tabs.size(), 0);
    const auto* settings = tables.item("GameSettings");
    if (settings) mods_item_.icon = settings->icon;
    // Mission-only rows are based on the supplied retail Career Challenge pause
    // reference. Reuse the retail icons while keeping their host action IDs distinct.
    if (const auto* objective_source = tables.item("SkateProfileOffline")) challenge_objectives_item_ = *objective_source;
    challenge_objectives_item_.name = "ChallengeObjectives";
    challenge_objectives_item_.label = "##Challenge Objectives";
    challenge_objectives_item_.help = "##View challenge objectives";
    if (const auto* quit_source = tables.item("ExitPartyPlay")) quit_challenge_item_ = *quit_source;
    else if (const auto* resume_source = tables.item("ResumeCareer")) quit_challenge_item_ = *resume_source;
    quit_challenge_item_.name = "QuitChallenge";
    quit_challenge_item_.label = "##Quit Challenge";
    quit_challenge_item_.help = "##Quit the current challenge";
    // ==== online ==== Leave Challenge: a PC addition of the Skate 2 Rust port (its pause menu's row above Quit Game), which TU3
    // does not have. HOST (the user: "its not in skate 3 so just add it above the quit section and just reuse the icon for
    // it"): Quit Session's row with its own name and label, listed above Quit Session while facts.online_leave.
    if (const auto* leave_source = tables.item("QuitSession")) leave_challenge_item_ = *leave_source;
    leave_challenge_item_.name = "LeaveChallenge";
    leave_challenge_item_.label = "##Leave Challenge";
    leave_challenge_item_.help = "##Leave the challenge and wait in the lobby";
    leave_challenge_item_.sub_option_kind = -1;
    // ==== online 0.3.6 ==== the Skate 2 Rust port's host rows (ui/online_hub.rs, ui/pause_menu.rs): Challenge Options in the lobby
    // (Infinite Rounds for a Spot Battle, Round Lock for a 1-Up) and End Challenge, the first row while an Infinite Rounds
    // battle plays. HOST: Quit Session's row (icon) with their own names, as Leave Challenge.
    challenge_options_item_ = leave_challenge_item_;
    challenge_options_item_.name = "ChallengeOptions";
    challenge_options_item_.label = "##Challenge Options";
    challenge_options_item_.help = "##The challenge's options (host)";
    // HOST (user, 2026-11-30: "challenge options needs a new icon (make yourself)"): its own icon (ce_challenge_options_icon.hpp, drawn
    // over the Game Settings label as the Mods tile is) instead of Quit Session's
    if (settings) challenge_options_item_.icon = settings->icon;
    end_challenge_item_ = leave_challenge_item_;
    end_challenge_item_.name = "EndChallenge";
    end_challenge_item_.label = "##End Challenge";
    end_challenge_item_.help = "##End the challenge for everyone (host)";
    party_end_item_ = end_challenge_item_;
    party_end_item_.name = "PartyEndChallenge";
    party_end_item_.help = "##End the battle: the results come after this turn";
    // ==== PB Leaderboard ==== HOST (user, 2026-12-11: "add a thing in the party play menu that says PBs and same in online make a custom
    // icon for it"): the overlay of this session's scores. Game Settings' frame label (the Mods row's footprint) under its own icon.
    pbs_item_ = CrossbarItem{"PBs", "##PBs", {}, "##Your personal bests: every score of each session, and the demos of your runs"};
    if (settings) pbs_item_.icon = settings->icon;
}

bool CrossbarMenuModel::set_mode(std::string_view key) {
    const auto* next = tables_->mode(key);
    if (!next) return false;
    mode_ = next;
    menu_ = 0;
    option_.assign(mode_->tabs.size(), 0);
    return true;
}

void CrossbarMenuModel::set_challenge_active(bool active) {
    if (facts.challenge_active == active) return;
    facts.challenge_active = active;
    menu_ = 0;
    level_ = 1;
    std::fill(option_.begin(), option_.end(), 0);
}

std::u16string CrossbarMenuModel::localize(std::string_view id) const {
    // "##text" is an untranslated literal (TU3's "##Party Play (Need Loc TODO)"); "#" is blank.
    if (id.starts_with("##")) {
        auto text = id.substr(2);
        if (const auto note = text.find(" ("); note != std::string_view::npos) text = text.substr(0, note);
        return std::u16string(text.begin(), text.end());
    }
    if (id == "#") return {};
    if (localization_) if (auto s = localization_->find(id)) return *s;
    return std::u16string(id.begin(), id.end());
}

std::vector<const CrossbarItem*> CrossbarMenuModel::rows(int menu) const {
    std::vector<const CrossbarItem*> out;
    const auto tabs = visible_tabs();
    if (menu < 0 || static_cast<std::size_t>(menu) >= tabs.size()) return out;
    const auto& tab = *tabs[static_cast<std::size_t>(menu)];
    if (facts.challenge_active && tab.category == "SinglePlayer" &&
        (mode_->key == "Career" || mode_->key == "CareerPark")) {
        if (const auto* restart = tables_->item("RestartChallenge")) out.push_back(restart);
        out.push_back(&challenge_objectives_item_);
        out.push_back(&quit_challenge_item_);
        return out;
    }
    // ==== Better Party Play ==== End Challenge first in "#Party Play"'s challenge column while an Infinite Rounds battle plays
    const bool party_end_tab = facts.party_end && mode_->key == "#Party Play" &&
                               std::any_of(tab.items.begin(), tab.items.end(), [](const std::string& n) { return n == "RestartChallenge" || n == "ExitPartyPlay"; });
    if (party_end_tab) out.push_back(&party_end_item_);
    const bool online_tab = !mode_->variants.empty() && tab.category == "Multiplayer";
    bool leave_listed = !(online_tab && facts.online_leave);
    for (const auto& name : online_tab ? online_rows(tab) : tab.items) {
        if (name == "Project10" && !facts.project10_unlocked) continue;
        // ==== online ==== HOST (user 2026-11-28: "when you leave a challenge you cant quit session if your host"): the Xbox
        // LIVE rows this port cannot act on (greyed, online_row_enabled) are left out of the Multiplayer column. With the port's
        // own rows (Challenge Options, Edit Skaters) the host's lobby list had nine, and the crossbar movie draws eight
        // (max_subcats), so Quit Session, the ninth, could be selected but was never shown.
        if (online_tab && online_row_unported(name)) continue;
        if (!leave_listed && name == "QuitSession") { out.push_back(&leave_challenge_item_); leave_listed = true; } // above Quit Session
        if (const auto* item = tables_->item(name)) out.push_back(item);
        if (facts.mods_available && name == "GameSettings") out.push_back(&mods_item_);
    }
    if (!leave_listed) out.push_back(&leave_challenge_item_);
    if (online_tab && facts.online_options && !facts.online_round) { // ==== online 0.3.6 ==== after Host Options, else above the quit rows
        const auto host = std::find_if(out.begin(), out.end(), [](const CrossbarItem* item) { return item->name == "HostOptions"; });
        const auto quit = std::find_if(out.begin(), out.end(), [](const CrossbarItem* item) { return item->name == "LeaveChallenge" || item->name == "QuitSession"; });
        out.insert(host != out.end() ? host + 1 : quit, &challenge_options_item_);
    }
    if (online_tab && facts.online_end) out.insert(out.begin(), &end_challenge_item_); // ==== online 0.3.6 ==== its first row
    // ==== online ==== HOST: Edit Skaters in a session's lobby. TU3's online modes have no such row (their Main tab holds
    // the career profile only); the Skate 2 Rust port added one to its online pause menu (session/online/edit_skater.rs:
    // offered while no round runs), and the user asked for it here (2026-11-16: "i cant edit skater now"). It is the
    // Career mode's own row (MyCareerTeam: the team screen, Edit Skater under it), above Leave Challenge / Quit Session.
    if (online_tab && !facts.online_round)
        if (const auto* edit = tables_->item("MyCareerTeam"); edit && std::find(out.begin(), out.end(), edit) == out.end()) {
            const auto quit = std::find_if(out.begin(), out.end(), [](const CrossbarItem* item) { return item->name == "LeaveChallenge" || item->name == "QuitSession"; });
            out.insert(quit, edit);
        }
    // ==== online ==== (user 2026-12-15: "host options is always available even in a challenge cause it's useful to change lobby
    // to public while being in infinite rounds") the round's plain table has no Host Options: the host's, above the quit rows.
    if (online_tab && facts.online_round && facts.online_host)
        if (const auto* host = tables_->item("HostOptions"); host && std::find(out.begin(), out.end(), host) == out.end()) {
            const auto quit = std::find_if(out.begin(), out.end(), [](const CrossbarItem* item) { return item->name == "LeaveChallenge" || item->name == "QuitSession"; });
            out.insert(quit, host);
        }
    // ==== PB Leaderboard ==== the PBs row: in "#Party Play"'s challenge column above Exit Party Play, in the online Multiplayer column
    // under the Player List (else first; under End Challenge when that leads). HOST (user 2026-12-19: "make the pb leaderboard always be
    // in the menu"): any other mode's column right under its Party Play row (free skate's Main), else at the end of its first column.
    const bool party_tab = mode_->key == "#Party Play" &&
                           std::any_of(tab.items.begin(), tab.items.end(), [](const std::string& n) { return n == "RestartChallenge" || n == "ExitPartyPlay"; });
    const bool party_mode = mode_->key == "#Party Play", online_mode = !mode_->variants.empty();
    // ==== Party Play map ==== (HOST, user 2026-12-20: "while in party play you can access challenge map too to swap the challenge without
    // having to leave PP") the Challenge Map row under Restart Challenge: it opens the Party Play map (PauseFrontEnd), whose pick and
    // setup page start the new game as from free skate
    if (party_tab)
        if (const auto* map = tables_->item("ChallengeMap"); map && std::find(out.begin(), out.end(), map) == out.end()) {
            const auto restart = std::find_if(out.begin(), out.end(), [](const CrossbarItem* item) { return item->name == "RestartChallenge"; });
            out.insert(restart != out.end() ? restart + 1 : out.begin(), map);
        }
    if (facts.pbs_available) {
        const auto named = [&](std::string_view n) { return std::find_if(out.begin(), out.end(), [n](const CrossbarItem* item) { return item->name == n; }); };
        const auto has_party_row = [](const CrossbarTab& t) { return std::find(t.items.begin(), t.items.end(), "PartyPlay") != t.items.end(); };
        if (party_tab) out.insert(named("ExitPartyPlay"), &pbs_item_);
        else if (online_tab) {
            if (const auto list = named("PlayerList"); list != out.end()) out.insert(list + 1, &pbs_item_);
            else out.insert(out.begin() + (!out.empty() && out.front() == &end_challenge_item_ ? 1 : 0), &pbs_item_);
        } else if (!party_mode && !online_mode) {
            if (const auto party = named("PartyPlay"); party != out.end()) out.insert(party + 1, &pbs_item_);
            else if (menu == 0 && std::none_of(tabs.begin(), tabs.end(), [&](const CrossbarTab* t) { return has_party_row(*t); })) out.push_back(&pbs_item_);
        }
    }
    // ==== online ==== HOST guard: the movie's eight row slots hold the quit rows whatever else is listed (rows just above
    // them go first).
    constexpr std::size_t kRowSlots = 8;
    const auto is_quit = [](const CrossbarItem* item) { return item->name == "LeaveChallenge" || item->name == "QuitSession"; };
    while (online_tab && out.size() > kRowSlots) {
        const auto first = std::find_if(out.begin(), out.end(), is_quit);
        if (first == out.end() || first == out.begin()) break;
        const auto last = std::find_if(out.rbegin(), out.rend(), is_quit);
        if (static_cast<std::size_t>(out.rend() - last - 1) < kRowSlots) break; // the last quit row is drawn
        out.erase(first - 1);
    }
    return out;
}

bool CrossbarMenuModel::online_row_unported(std::string_view name) {
    return name == "Contacts" || name == "XBLPartyInvite" || name == "ViewInvites";
}

// ==== online ==== The online modes' Multiplayer rows. TU3's chooser (ONLINE_FREESKATE 0x8261FCB0, ONLINE_CHALLENGE
// 0x8261FF58) picks a list by the session; this port's games are never team or ranked games and have no activities, which
// leaves: a round under way = the mode's plain table (Player List, Contacts, Quit Session); the lobby = the list with Host
// Options for the host (ONLINE_CHALLENGE's also has Start Challenge), the one without for everyone else.
// INFERRED: which state takes which list is read off the lists' contents, not the chooser's conditions.
const std::vector<std::string>& CrossbarMenuModel::online_rows(const CrossbarTab& tab) const {
    if (facts.online_round) return tab.items;
    const auto has = [](const std::vector<std::string>& list, std::string_view name) { return std::find(list.begin(), list.end(), name) != list.end(); };
    const std::vector<std::string>* best = nullptr;
    for (const auto& list : mode_->variants) {
        if (has(list, "SwitchTeam") || has(list, "TeamRanked_Cancel_Matchmaking") || has(list, "SelectActivity") || has(list, "ReturnToLobby")) continue;
        if (has(list, "HostOptions") != facts.online_host) continue;
        if (!best || list.size() > best->size()) best = &list;
    }
    if (best) return *best;
    // no list of that kind (ONLINE_FREESKATE has none without Host Options): the plain table, which is the guest's
    return tab.items;
}

// ==== online ==== HOST: rows of the online modes this port has nothing behind (Xbox LIVE contacts and invites), and the
// ones that would take the player out of the running game's world (the Trick Guide's scene, the career profile). Host Actions
// is the host's (Make Session Private / Public). Sign out of EA Nation works in a session too (it asks first,
// ID_ONLINE_GAME_SIGNOUT_MESSAGE: the player leaves the session).
// ==== replay editor ==== (user, 2026-12-11: "it shouldn't exist anywhere else online but in a freeskate U can go on replay
// editor") the Replay Editor row of TU3's ONLINE_FREESKATE Create tab works with Mods > Other "Online Replay Editor" on; no
// other online mode has it (main.cpp closes the editor when a round loads). Back during play follows the same rule
// (pause_menu_host.hpp back_replay_refusal).
bool CrossbarMenuModel::online_row_enabled(std::string_view name) const {
    // ==== replay editor online ==== (user, 2026-12-11) the Replay Editor in online free roam with Mods > Other "Online Replay
    // Editor" on; never while a round loads or runs (user, 2026-11-30: not in a challenge), and only in ONLINE_FREESKATE (the
    // CE user, 2026-12-11: "it shouldn't exist anywhere else online but in a freeskate").
    if (name == "ReplayEditor") return mode_->key == "ONLINE_FREESKATE" && facts.online_replay_editor && !facts.online_round;
    if (name == "Contacts" || name == "XBLPartyInvite" || name == "ViewInvites" || name == "TrickGuide" ||
        name == "SkateProfileOffline") return false;
    if (name == "HostOptions") return facts.online_host;
    return true;
}

std::vector<const CrossbarTab*> CrossbarMenuModel::visible_tabs() const {
    std::vector<const CrossbarTab*> out;
    for (const auto& tab : mode_->tabs) {
        if (facts.challenge_active && (mode_->key == "Career" || mode_->key == "CareerPark") && tab.category == "Multiplayer") continue;
        // ==== online ==== HOST (the user: "the career section is still there with nothing to press in online, normally
        // it's just not there at all"): TU3's tables give ONLINE_FREESKATE a Main tab (skate.Profile: Career) and a Create
        // tab (Replay Editor), whose rows this port greys out. A tab of an online mode with no row to press is not shown.
        if (!mode_->variants.empty()) {
            bool usable = false;
            for (const auto& name : tab.category == "Multiplayer" ? online_rows(tab) : tab.items)
                if (tables_->item(name) && online_row_enabled(name) && !(name == "Project10" && !facts.project10_unlocked)) usable = true;
            if (!usable) continue;
        }
        out.push_back(&tab);
    }
    return out;
}

int CrossbarMenuModel::num_menus() const { return static_cast<int>(visible_tabs().size()); }
std::string CrossbarMenuModel::menu_icon_name(int menu) const {
    const auto tabs = visible_tabs();
    if (menu < 0 || static_cast<std::size_t>(menu) >= tabs.size()) return {};
    const auto* c = tables_->category(tabs[static_cast<std::size_t>(menu)]->category);
    return c ? c->icon : std::string();
}
std::u16string CrossbarMenuModel::menu_name(int menu) const {
    const auto tabs = visible_tabs();
    if (menu < 0 || static_cast<std::size_t>(menu) >= tabs.size()) return {};
    const auto* c = tables_->category(tabs[static_cast<std::size_t>(menu)]->category);
    return c ? localize(c->label) : std::u16string();
}
int CrossbarMenuModel::num_options(int menu) const { return static_cast<int>(rows(menu).size()); }
std::u16string CrossbarMenuModel::option_name(int option, int menu) const {
    const auto r = rows(menu);
    if (option < 0 || static_cast<std::size_t>(option) >= r.size()) return {};
    const auto* item = r[static_cast<std::size_t>(option)];
    // ==== update check ==== (user 2026-12-19: "check updates in the game replace sign in/out of ea nation display the version number
    // as the subtext") HOST: the Options tab's SignIn row (TU3's Sign in / Sign out of EA Nation: picking anything online signs in)
    // is Check for Updates; its subtext is the version (option_helper_description)
    if (item->name == "SignIn") return localize("##Check for Updates");
    return localize(item->label);
}
const CrossbarItem* CrossbarMenuModel::option_item(int option, int menu) const {
    const auto r = rows(menu);
    return option >= 0 && static_cast<std::size_t>(option) < r.size() ? r[static_cast<std::size_t>(option)] : nullptr;
}

bool CrossbarMenuModel::item_enabled(int option, int menu) const {
    const auto r = rows(menu);
    if (option < 0 || static_cast<std::size_t>(option) >= r.size()) return false;
    // Park IsItemEnabled (sub_8261FB18, per skate-core retail rules): SkateReel and SkateWith
    // are off in a park. Park save/rate/flag states are not tracked here yet.
    const bool park = mode_->key == "CareerPark" || mode_->key == "FreePlayPark";
    const auto& name = r[static_cast<std::size_t>(option)]->name;
    if (park && (name == "SkateReel" || name == "SkateWith")) return false;
    if (!mode_->variants.empty()) return online_row_enabled(name); // ==== online ====
    return true;
}
int CrossbarMenuModel::current_option_index() const { return option_.empty() ? 0 : option_[static_cast<std::size_t>(menu_)]; }
const CrossbarItem* CrossbarMenuModel::current_item() const {
    const auto r = rows(menu_);
    const auto o = current_option_index();
    return o >= 0 && static_cast<std::size_t>(o) < r.size() ? r[static_cast<std::size_t>(o)] : nullptr;
}
std::u16string CrossbarMenuModel::option_helper_description() const { // 0x8261E270
    const auto* item = current_item();
    if (level_ == 2) {
        const int kind = sub_option_kind();
        if (kind == 2 && !mode_->variants.empty()) // ==== online ==== Host Actions: privacy, custom physics (a server with it), the lobby code (below)
            return sub_option_ == 0 ? localize(tables_->sub_option_helpers[2][1])
                 : sub_option_ == 1 && facts.online_custom_physics >= 0
                     ? localize(facts.online_custom_physics > 0 ? "##Players skate with their own physics settings (Realistic Mod). A puts everyone back on stock physics"
                                                                : "##Lets players skate with their own physics settings (Realistic Mod) instead of stock physics")
                     : localize("##Friends join with this code: Online Challenge Map, Sessions. A copies it");
        if (kind >= 0 && static_cast<std::size_t>(kind) < tables_->sub_option_helpers.size() && sub_option_ >= 0 && sub_option_ < 6)
            return localize(tables_->sub_option_helpers[static_cast<std::size_t>(kind)][static_cast<std::size_t>(sub_option_)]);
        return {};
    }
    if (item && item->name == "SignIn" && !facts.version_text.empty()) return localize("##" + facts.version_text); // ==== update check ====
    return item ? localize(item->help) : std::u16string();
}
int CrossbarMenuModel::sub_option_kind() const {
    const auto* item = current_item();
    return item ? item->sub_option_kind : -1;
}
int CrossbarMenuModel::num_sub_options() const { // GetNumSubOptions 0x8261DB48: the kind's non-null labels
    const int kind = sub_option_kind();
    if (kind < 0 || static_cast<std::size_t>(kind) >= tables_->sub_option_labels.size()) return 0;
    // ==== online ==== Host Actions (kind 2: Allow / Disable Challenge Proposals, Make Session Private / Public, Reset All
    // Objects). HOST: the Skate 2 port's servers have no challenge proposals and no shared object reset, which leaves the
    // privacy row; ==== custom physics ==== Allow / Disable Custom Physics under it on a server with that option.
    if (kind == 2 && !mode_->variants.empty()) return 1 + (facts.online_custom_physics >= 0) + (facts.online_code != 0); // ==== lobby codes ==== and the lobby code
    int n = 0;
    for (const auto& label : tables_->sub_option_labels[static_cast<std::size_t>(kind)]) if (!label.empty()) ++n;
    // Kind 0 (skate.Park) drops the last entry (Tutorial) unless the game-mode word 0x830B7AE8 is 1.
    // INFERRED: mode 1 is the career game mode (crossbar mode "Career").
    if (kind == 0 && mode_->key != "Career") --n;
    return n;
}
std::u16string CrossbarMenuModel::sub_option_name(int index) const { // GetSubOptionName 0x8261DE88
    const int kind = sub_option_kind();
    if (kind < 0 || static_cast<std::size_t>(kind) >= tables_->sub_option_labels.size() || index < 0 || index >= 6) return {};
    if (kind == 4 && index == 0 && facts.trick_analyzer) return localize("ID_CROSSBAR_TRICK_ANALYZER_OFF");
    if (kind == 4 && index == 1 && facts.manual_meter) return localize("ID_CROSSBAR_MANUAL_METER_OFF");
    if (kind == 2 && !mode_->variants.empty() && index == 1 && facts.online_custom_physics >= 0) // ==== custom physics ==== what the row does next, as the privacy row
        return localize(facts.online_custom_physics > 0 ? "##Disable Custom Physics" : "##Allow Custom Physics");
    if (kind == 2 && !mode_->variants.empty() && index == (facts.online_custom_physics >= 0 ? 2 : 1) && facts.online_code) // ==== lobby codes ==== A copies it (pause_menu_host.hpp)
        return localize("##Lobby Code: " + std::to_string(facts.online_code) + (facts.online_code_copied ? " - Copied" : ""));
    if (kind == 2 && !mode_->variants.empty()) // ==== online ==== the label is what the row does next
        return index == 0 ? localize(facts.online_private ? "ID_ONLINE_HUB_MAKE_PUBLIC_SLOT" : "ID_ONLINE_HUB_MAKE_PRIVATE_SLOT") : std::u16string();
    return localize(tables_->sub_option_labels[static_cast<std::size_t>(kind)][static_cast<std::size_t>(index)]);
}
bool CrossbarMenuModel::move_sub_option(int delta) { // StartHub ReceiveInput 0x8261B560, level 2: up/down wrap
    const int n = num_sub_options();
    if (n <= 1 || !delta) return false;
    const int next = ((sub_option_ + delta) % n + n) % n;
    if (next == sub_option_) return false;
    sub_option_ = next;
    return true;
}
std::u16string CrossbarMenuModel::mode_title() const {
    return facts.challenge_active && (mode_->key == "Career" || mode_->key == "CareerPark")
        ? localize("##Career Challenge") : localize(mode_->title);
}

bool CrossbarMenuModel::move_menu(int delta) {
    const int n = num_menus();
    if (n <= 1 || !delta) return false;
    menu_ = ((menu_ + delta) % n + n) % n;
    return true;
}
bool CrossbarMenuModel::move_option(int delta) {
    const int n = num_options(menu_);
    if (n <= 1 || !delta) return false;
    auto& o = option_[static_cast<std::size_t>(menu_)];
    o = ((o + delta) % n + n) % n;
    return true;
}

// ---------------------------------------------------------------- class ports

namespace {

struct NativeClass { virtual ~NativeClass() = default; };

// menu_part_glow.apt `glow` (__Packages.menu_part_glow, init action 0x38e0).
struct Glow final : NativeClass {
    AptInstance& self;
    static constexpr float dimmed_alpha = 70.f; // kDIMMED_ALPHA
    explicit Glow(AptInstance& s) : self(s) {}
    void set_length(float len) { // setLength, 0x3941
        auto* outer = self.child("mOuterGlow");
        auto* base = self.find("mGlowBase.mBase");
        auto* edge_left = self.find("mGlowBase.mEdgeLeft");
        auto* edge_right = self.find("mGlowBase.mEdgeRight");
        auto set_x = [](AptInstance* i, const char* path, float v) { if (i) if (auto* c = i->find(path)) c->set_x(v); };
        auto get_x = [](AptInstance* i, const char* path) { auto* c = i ? i->find(path) : nullptr; return c ? c->x() : 0.f; };
        auto set_visible = [](AptInstance* i, const char* path, bool v) { if (i) if (auto* c = i->find(path)) c->set_visible(v); };
        auto set_width = [](AptInstance* i, const char* path, float v) { if (i) if (auto* c = i->find(path)) c->set_width(v); };
        if (len > 32.f) {
            if (outer) outer->set_alpha(100.f);
            set_x(outer, "mLeft", -len / 2.f);
            set_x(outer, "mRight", len / 2.f);
            set_x(outer, "mFill", get_x(outer, "mLeft") + 12.f);
            set_width(outer, "mFill", len - 24.f);
            set_visible(outer, "mFill", true);
            if (base) base->set_alpha(100.f);
            set_x(base, "mLeft", -len / 2.f);
            set_x(base, "mRight", len / 2.f);
            set_x(base, "mFill", get_x(base, "mLeft") + 8.f);
            set_width(base, "mFill", len - 16.f);
            set_visible(base, "mFill", true);
            const float edge = len > 64.f ? 100.f : 100.f * (len - 32.f) / 32.f;
            if (edge_left) edge_left->set_alpha(edge);
            if (edge_right) edge_right->set_alpha(edge);
        } else {
            if (outer) outer->set_alpha(dimmed_alpha + (100.f - dimmed_alpha) / 2.f);
            set_x(outer, "mLeft", -12.f);
            set_x(outer, "mRight", 12.f);
            set_visible(outer, "mFill", false);
            if (base) base->set_alpha(dimmed_alpha);
            set_x(base, "mLeft", -8.f);
            set_x(base, "mRight", 8.f);
            set_visible(base, "mFill", false);
            if (edge_left) edge_left->set_alpha(0.f);
            if (edge_right) edge_right->set_alpha(0.f);
        }
        if (outer) outer->set_x(len / 2.f);
        if (base) base->set_x(len / 2.f);
        if (edge_right) edge_right->set_x(len);
    }
};

// menu_part_text_hilite.apt `HighlightText` (__Packages.menu_part_text_hilite, 0x73d4).
struct HighlightText final : NativeClass {
    AptInstance& self;
    std::string script;
    bool coop = false, coop_complete = false;
    static constexpr std::uint32_t on_colour = 7388159, off_colour = 3691888, disabled_colour = 5592405, highlight_colour = 13678973;
    explicit HighlightText(AptInstance& s) : self(s) {
        for (auto* label : labels()) { label->set_text(std::string_view("#TBD TITLE")); label->set_auto_size_left(true); }
        set_state("unselected");
    }
    std::array<AptInstance*, 3> labels() {
        return {self.find("mTitle.TEXTLABEL"), self.find("mInnerGlow.mFlicker.TEXTLABEL"), self.find("mOuterGlow.mFlicker.TEXTLABEL")};
    }
    void set_title(const std::u16string& str) { // SetTitle, 0x7481
        for (auto* label : labels()) if (label) label->set_text(str);
        const auto* title = self.find("mTitle.TEXTLABEL");
        const float width = title ? title->width() : 0.f;
        if (auto* glow = self.child("mGlow"); glow && glow->native)
            if (auto* g = dynamic_cast<Glow*>(static_cast<NativeClass*>(glow->native.get()))) g->set_length(width);
        if (auto* c = self.find("mIcons.mCoop")) c->set_x(width);
    }
    void set_coop(bool selected) { // SetCoop, 0x75c8
        auto* c = self.find("mIcons.mCoop");
        if (!c) return;
        if (!coop) c->goto_label("none", true);
        else if (coop_complete) c->goto_label(selected ? "check_on" : "check_off", true);
        else c->goto_label(selected ? "coop_on" : "coop_off", true);
    }
    void set_state(std::string_view s) { // SetState, 0x76b0
        script = std::string(s);
        const bool selected = s == "selected";
        std::uint32_t colour = off_colour;
        if (s == "selected") colour = on_colour;
        else if (s == "unselected") colour = off_colour;
        else if (s == "disabled") colour = disabled_colour;
        else if (s == "highlight") colour = highlight_colour;
        else return;
        self.goto_label(s, true);
        set_coop(selected);
        for (const char* icon : {"mIcons.mCheck", "mIcons.mOwned", "mIcons.mKilled"})
            if (auto* i = self.find(icon)) i->goto_label(selected ? "selected" : "unselected", true);
        if (auto* title = self.find("mTitle.TEXTLABEL")) title->set_text_colour(colour);
        for (const char* glow : {"mGlow", "mOuterGlow", "mInnerGlow"})
            if (auto* g = self.child(glow)) g->set_visible(selected);
    }
};

HighlightText* highlight(AptInstance* i) {
    return i && i->native ? dynamic_cast<HighlightText*>(static_cast<NativeClass*>(i->native.get())) : nullptr;
}

// FECrossBarScreenMode_* constants in the order the executable registers them (0x830274f0).
enum ScreenMode { refresh_menu, refresh_option, initialise_menu, initialise_sub_option, init_sub_option_online_team, refresh_dlc_banner };
constexpr std::array<std::string_view, 6> screen_mode_names{
    "FECrossBarScreenMode_RefreshMenu", "FECrossBarScreenMode_RefreshOption", "FECrossBarScreenMode_InitialiseMenu",
    "FECrossBarScreenMode_InitialiseSubOption", "FECrossBarScreenMode_InitSubOptionOnlineTeam", "FECrossBarScreenMode_RefreshDLCBanner"};

} // namespace

// core_menu.apt `__Packages.core_menu` (init action 0xbfb4).
struct CrossbarScreen::CoreMenu final : NativeClass {
    static constexpr int max_subcats = 8, max_cats = 11, null_item = 1, max_sub_options = 6; // GetMaxSubOptions 0x825B7238
    static constexpr float submenu_linespacing = 30.f, submenu_spacing = 50.f;
    static constexpr float column_y = 225.f, max_fill = 462.f, base_spacing = 44.f, select_margin = 9.f;

    CrossbarScreen& owner;
    AptInstance& screen;
    CrossbarMenuModel& model;
    int menu_index = 0, option_index = 0, state = 0, button_presses = 0;
    float category_x = 0.f;
    bool initialised = false;

    CoreMenu(CrossbarScreen& o, AptInstance& s, CrossbarMenuModel& m) : owner(o), screen(s), model(m) {}

    AptInstance* at(std::string_view path) { return screen.find(path); }
    AptInstance* sub(int i) { return at("mColumnAnim.mColumn.mSubcat" + std::to_string(i)); }
    AptInstance* cat(int i) { return screen.child("cat" + std::to_string(i)); }

    // Constructor body (0xbfcf).
    void construct() {
        screen.stop();
        if (auto* label = at("mDLC.textLabel")) {
            label->set_auto_size_left(true);
            if (label->width() > 280.f) {
                const float k = 280.f / label->width();
                label->set_xscale(100.f * k);
                label->set_yscale(100.f * k);
                label->set_y(81.f + label->height() * (1.f - k) / 2.f);
            }
        }
        if (model.facts.demo) if (auto* dlc = at("mDLC")) dlc->set_visible(false);
        // mSubColumn (menu_picker) is hidden until a sub-option list opens: GetMaxSubOptions() = 6, SetItemOffset(30),
        // SetNumOptions(6 - NULL_ITEM).
        if (auto* column = at("mColumnAnim.mSubColumn")) column->set_visible(false);
        picker_allocate(max_sub_options - null_item);
        progression();
        register_screen();
    }

    void progression() { // 0xc0c6
        auto* panel = at("mProgressionPanel");
        if (!panel) return;
        const auto& p = model.progression.values;
        auto label = [&](const char* path) { return panel->find(path); };
        auto boards = [&](std::int64_t v) { return u"#" + format_number(v); };
        if (p[0] < 0) { panel->goto_label("welcome", true); return; }
        if (p[0] < 6) {
            panel->goto_label("progress", true);
            if (auto* t = label("mTitle.titleText")) {
                const std::u16string args[2] = {format_number(p[0] + 1), format_number(p[1])};
                t->set_text(format_custom(model.localize("ID_CROSSBAR_BOARD_SALES_MILESTONE"), args));
            }
            auto place = [&](const char* name, std::int64_t value, bool right) {
                auto* clip = panel->child(name);
                auto* text = label((std::string(name) + ".textLabel").c_str());
                if (!clip || !text) return;
                text->set_auto_size_left(true);
                text->set_text(boards(value));
                if (right) clip->set_x(492.f - text->width() - 21.f);
            };
            place("mBoardsales", p[4], true);
            place("mStart", p[2], false);
            place("mGoal", p[3], true);
            auto* arrow = panel->child("mMilestoneArrow");
            auto* goal = panel->child("mGoal");
            if (arrow && goal) {
                arrow->set_x(goal->x() - 12.f);
                const auto* start_text = label("mStart.textLabel");
                if (auto* core = arrow->child("mCore")) core->set_width(arrow->x() - (start_text ? start_text->width() : 0.f) - 74.f);
            }
            if (auto* fill = label("mBar.mFill")) {
                const double span = static_cast<double>(p[3]) - p[2];
                const auto ratio = static_cast<float>(span != 0.0 ? (static_cast<double>(p[4]) - p[2]) / span : 0.0);
                const float target = ratio * fill->width();
                fill->set_width(max_fill > target ? target : max_fill);
            }
            return;
        }
        panel->goto_label("finish", true);
        auto* sales = panel->child("mBoardsales");
        auto* text = label("mBoardsales.textLabel");
        if (sales && text) {
            text->set_auto_size_left(true);
            text->set_text(boards(p[4]));
            sales->set_x(492.f - text->width() - 21.f);
            if (auto* arrow = panel->child("mFinishArrow")) arrow->set_x(sales->x() - 12.f);
        }
    }

    void register_screen() { // RegisterScreen 0xc2f5 -> ScreenManager.OnLoaded (screenmanager.apt 0x289)
        owner.events_.push_back("Game.OnScreenLoaded");
        screen.goto_label("intro", true);
    }

    void set_state(int s) { // SetState 0xc35a
        state = s;
        switch (s) {
        case refresh_menu: set_category(); break;
        case refresh_option: set_index(); break;
        case initialise_menu: initialize_menu(); break;
        case initialise_sub_option: initialize_sub_option(); break;
        case init_sub_option_online_team: button_presses++; initialize_sub_option(); break;
        case refresh_dlc_banner: update_dlc_banner(); break;
        default: break;
        }
        update_helper_text();
    }

    void initialize_menu() { // InitializeMenu 0xc42f
        if (!model.facts.dlc_enabled) { if (auto* dlc = at("mDLC")) dlc->set_visible(false); }
        else update_dlc_banner();
        auto* mode_label = at("mTitle.mMode.textLabel");
        if (mode_label) {
            mode_label->set_auto_size_left(true);
            mode_label->set_text(model.mode_title());
            const float w = mode_label->width();
            if (auto* column = at("mTitle.mColumn")) column->set_x(w + 23.f);
            if (auto* arrow = at("mTitle.mArrow")) arrow->set_x(w + 3.f);
        }
        const int menus = model.num_menus();
        if (auto* c0 = cat(0)) category_x = c0->x();
        for (int i = 0; i < max_cats; ++i) {
            auto* c = cat(i);
            if (!c) continue;
            if (i < menus) {
                const auto icon = model.menu_icon_name(i);
                c->goto_label(i == 0 ? "selected" : "stopunselected", true);
                if (auto* s = c->child("mIconSelected")) s->goto_label(icon, true);
                if (auto* u = c->child("mIconUnselected")) u->goto_label(icon, true);
            } else {
                c->set_visible(false);
            }
        }
        set_index();
        set_category();
        screen.goto_label("animatein", true);
        initialised = true;
    }

    void update_column(int category) { // UpdateColumn 0xc5dc
        const int options = model.num_options(category);
        option_index = model.current_option_index();
        if (auto* t = at("mTitle.mColumn.textLabel")) t->set_text(model.menu_name(category));
        if (auto* title = at("mTitle")) title->goto_label("bounce", true);
        for (int i = 0; i < max_subcats; ++i) {
            auto* row = sub(i);
            if (!row) continue;
            if (i >= options) { row->set_visible(false); continue; }
            row->set_visible(true);
            auto* text = highlight(row->child("mText"));
            if (!model.item_enabled(i, category)) { row->goto_label("disabled", true); if (text) text->set_state("disabled"); }
            else if (i == option_index) { row->goto_label("selected", true); if (text) text->set_state("selected"); }
            else { row->goto_label("stopunselected", false); if (text) text->set_state("unselected"); }
            if (text) text->set_title(model.option_name(i, category));
            if (auto* icon = row->child("mIcon")) {
                const auto* item = model.option_item(i, category);
                // The Mods tile uses the Game Settings frame's bounds and the row's own themed backing.
                icon->goto_label(item->icon, true);
                icon->image_override = item->name == "Mods" ? owner.mods_icon : item->name == "ChallengeOptions" ? owner.challenge_options_icon
                                     : item->name == "PBs" ? owner.pbs_icon : std::nullopt; // ==== PB Leaderboard ====
            }
        }
        if (auto* column = at("mColumnAnim.mColumn"))
            if (auto* c = cat(category)) column->set_x(c->x());
        position_column();
    }

    void refresh_labels(int category) { // HOST: only the visible rows' names (no title bounce, no state change)
        for (int i = 0, options = model.num_options(category); i < max_subcats && i < options; ++i)
            if (auto* row = sub(i))
                if (auto* text = highlight(row->child("mText"))) text->set_title(model.option_name(i, category));
    }

    void set_category() { // SetCategory 0xc7c5
        if (auto* c = cat(menu_index)) c->goto_label("unselected", true);
        menu_index = model.current_menu_index();
        if (auto* c = cat(menu_index)) c->goto_label("selected", true);
        update_column(menu_index);
    }

    void set_index() { // SetIndex 0xc826
        if (auto* row = sub(option_index)) {
            auto* text = highlight(row->child("mText"));
            const bool enabled = model.item_enabled(option_index, menu_index);
            row->goto_label(enabled ? "unselected" : "disabled", true);
            if (text) text->set_state(enabled ? "unselected" : "disabled");
        }
        option_index = model.current_option_index();
        if (auto* row = sub(option_index)) {
            row->goto_label("selected", true);
            if (auto* text = highlight(row->child("mText"))) text->set_state("selected");
        }
        position_column();
    }

    // ---- mSubColumn: the subset of menu_picker.apt (Menu_Picker_Component) core_menu uses. CreateItemMovieClips attaches
    // ITEMLABEL "Item"+i, HEADER "Header"+i, CHECKITEM "Check"+i (depths 3i..3i+2, _y = mLineSpacing*i) into
    // mMenuPicker.mItemGroup; UpdateText titles the standard items; SetTextState is the item's mText.SetState.
    int picker_clips = 0;
    AptInstance* picker_group() { return at("mColumnAnim.mSubColumn.mMenuPicker.mItemGroup"); }
    void picker_allocate(int n) {
        if (auto* picker = at("mColumnAnim.mSubColumn.mMenuPicker"))
            for (int i = 0; i < 8; ++i) if (auto* dummy = picker->child("dummy" + std::to_string(i))) dummy->set_visible(false); // HideDummyDisplay
        auto* group = picker_group();
        if (!group) { owner.events_.push_back("core_menu: no mSubColumn.mMenuPicker.mItemGroup"); return; }
        int depth = 0;
        for (int i = 0; i < n; ++i)
            for (const auto& [linkage, prefix] : {std::pair<const char*, const char*>{"ITEMLABEL", "Item"}, {"HEADER", "Header"}, {"CHECKITEM", "Check"}})
                if (auto* clip = group->player().attach(*group, linkage, prefix + std::to_string(i), depth++)) {
                    clip->set_y(submenu_linespacing * static_cast<float>(i));
                    clip->set_visible(false);
                }
        picker_clips = n;
    }
    void picker_update(const std::vector<std::u16string>& items, int value) { // Clear + AddItem* + SetValue + Update (UpdateText)
        auto* group = picker_group();
        if (!group) return;
        for (int i = 0; i < picker_clips; ++i) {
            const auto index = std::to_string(i);
            if (auto* header = group->child("Header" + index)) header->set_visible(false);
            if (auto* check = group->child("Check" + index)) check->set_visible(false);
            auto* item = group->child("Item" + index);
            if (!item) continue;
            const bool used = i < static_cast<int>(items.size());
            item->set_visible(used);
            if (!used) continue;
            item->set_x(0.f);
            if (auto* text = highlight(item->child("mText"))) {
                text->set_title(items[static_cast<std::size_t>(i)]);
                text->set_state(i == value ? "selected" : "unselected"); // OnMenuGetItemEnabled is true for every row
            }
        }
    }
    void initialize_sub_option() { // InitializeSubOption 0xc8ff
        std::vector<std::u16string> items;
        const int n = model.num_sub_options();
        for (int i = 0; i < n; ++i) items.push_back(model.sub_option_name(i));
        picker_update(items, model.sub_option());
        auto* column = at("mColumnAnim.mSubColumn");
        auto* main_column = at("mColumnAnim.mColumn");
        if (column && main_column) {
            if (auto* c = cat(menu_index)) column->set_x(c->x() + submenu_spacing);
            const auto* row = sub(option_index);
            const float y = main_column->y() + (row ? row->y() : 0.f) - (submenu_linespacing * static_cast<float>(n) / 2.f + 6.f);
            column->set_y(y < main_column->y() ? main_column->y() : y);
        }
        for (int i = 0; i < max_subcats; ++i)
            if (auto* row = sub(i)) {
                if (auto* t = row->child("mText")) t->set_visible(false);
                if (auto* h = row->child("mHelptext")) h->set_visible(false);
            }
        if (column) column->set_visible(true);
    }
    void move_sub_option() { // the picker's PrevValue / NextValue -> SetValue (UpdateHelperText first, as UpdateInput does)
        update_helper_text();
        std::vector<std::u16string> items;
        for (int i = 0, n = model.num_sub_options(); i < n; ++i) items.push_back(model.sub_option_name(i));
        picker_update(items, model.sub_option());
    }
    void close_sub_option() { // UpdateInput 0xccb9, level 1 + AptPrevious
        button_presses = 0;
        state = refresh_option;
        if (auto* column = at("mColumnAnim.mSubColumn")) column->set_visible(false);
        update_helper_text();
        for (int i = 0; i < max_subcats; ++i)
            if (auto* row = sub(i)) {
                if (auto* t = row->child("mText")) t->set_visible(true);
                if (auto* h = row->child("mHelptext")) h->set_visible(true);
            }
    }

    void update_dlc_banner() { // UpdateDLCBanner 0xcae1: image_renderer.LoadRX2Texture, not ported
        if (auto* image = at("mDLC.dlcImage")) image->set_visible(true);
        owner.events_.push_back("core_menu.UpdateDLCBanner (image_renderer not ported)");
    }

    void update_helper_text() { // UpdateHelperText 0xcb62
        if (auto* help = at("mColumnAnim.mColumn.mSubcat" + std::to_string(option_index) + ".mHelptext.labelText"))
            help->set_text(model.option_helper_description());
    }

    void position_column() { // PositionColumn 0xcbc5
        auto* column = at("mColumnAnim.mColumn");
        if (!column) return;
        column->set_y(option_index == 0 ? column_y + select_margin : column_y);
        for (int i = 1; i < max_subcats; ++i) {
            auto* row = sub(i);
            auto* previous = sub(i - 1);
            if (!row || !previous) continue;
            float y = previous->y() + base_spacing;
            if (i == option_index || i == option_index + 1) y += select_margin;
            row->set_y(y);
        }
    }
};

// ---------------------------------------------------------------- FE background blur

void FeBlur::request(bool on, bool reset) { // sub_825C6C28
    if (requested == on || !on) { requested = on; return; }
    requested = true;
    if (reset) { tint[0] = tint[1] = tint[2] = 255; radius[0] = radius[1] = 0.f; }
}

void FeBlur::update() { // sub_825C08B0
    constexpr float step = 0.8f, max_radius = 8.f;
    constexpr int tint_step = 15;
    if (requested) {
        for (int& c : tint) c -= tint_step;
        for (float& r : radius) r += step;
        const int floors[3] = {dark ? 30 : 90, dark ? 30 : 85, dark ? 30 : 81};
        for (int i = 0; i < 3; ++i) if (tint[i] <= floors[i]) tint[i] = floors[i];
        for (float& r : radius) if (r >= max_radius) r = max_radius;
        enabled = true;
        return;
    }
    if (lit) { // flag B: the radius ramps, the tint is put back to 255 (no darkening)
        for (int& c : tint) c = 255;
        for (float& r : radius) r = std::min(r + step, max_radius);
        enabled = true;
        return;
    }
    for (int& c : tint) c += tint_step;
    for (float& r : radius) r -= step;
    for (int& c : tint) if (c >= 255) c = 255;
    for (float& r : radius) if (r <= 0.f) r = 0.f;
    if (radius[0] <= 0.f && radius[1] <= 0.f && tint[0] >= 255 && tint[1] >= 255) enabled = false;
}

// ---------------------------------------------------------------- screen manager

CrossbarScreen::CrossbarScreen(Movies movies, CrossbarMenuModel& model) : movies_(std::move(movies)), model_(model) {
    if (!movies_.core_menu) throw std::runtime_error("crossbar: core_menu movie missing");
}

CrossbarScreen::~CrossbarScreen() {
    screen_.reset();
    dimmer_.reset();
}

void CrossbarScreen::open(bool pause_blur) {
    if (screen_) return;
    model_.close_sub_options(); // StartHub OnEnter: menu level 1
    events_.push_back("ScreenManager.OpenScreen main/core_menu.swf");
    closing_ = destroy_pending_ = false;
    screen_clock_ = {};
    screen_ = std::make_unique<AptPlayer>(movies_.core_menu, this);
    if (pause_blur) { blur_.dark = false; blur_.request(true, false); }
    if (use_dimmer) call(AptValue::path("_global.ScreenManager"), "ActivateDimmer", std::array<AptValue, 1>{AptValue::of(true)});
}

bool CrossbarScreen::ready() const { return core_ && core_->initialised && !closing_; }

void CrossbarScreen::leave(std::string sound) {
    sounds_.push_back(std::move(sound));
    close(false);
}

void CrossbarScreen::close(bool pause_blur) {
    if (!screen_ || closing_) return;
    closing_ = true;
    events_.push_back("ScreenManager.CloseScreen");
    screen_->root().goto_label("outro", true);
    screen_->flush_actions();
    if (pause_blur) blur_.request(false, false);
    if (use_dimmer) call(AptValue::path("_global.ScreenManager"), "ActivateDimmer", std::array<AptValue, 1>{AptValue::of(false)});
}

void CrossbarScreen::set_screen_state(int state) {
    events_.push_back("ScreenManager.SetScreenState " + std::string(screen_mode_names[static_cast<std::size_t>(state)]));
    if (core_) core_->set_state(state);
    if (screen_) screen_->flush_actions();
}

void CrossbarScreen::navigate_menu(int delta) {
    if (!core_ || !core_->initialised || closing_) return;
    if (model_.move_menu(delta)) {
        // RECOVERED (TU3 StartHub ReceiveInput 8261B560, keys 14 / 15): GlobalFEPlaySound fe crossbar_left (key low half
        // 0x5DF24641) / crossbar_right (0x4D8283E0) on a section change; core_menu itself plays nothing here.
        play_native_sound(delta < 0 ? "FE sound 0x5DF24641" : "FE sound 0x4D8283E0");
        set_screen_state(refresh_menu);
    }
}

void CrossbarScreen::navigate_option(int delta) {
    if (!core_ || !core_->initialised || closing_) return;
    if (model_.move_option(delta)) {
        // core_menu's menu_picker.NextValue / PrevValue play these exact retail FE
        // records only when the selected value changes. This native input path
        // replaces the APT picker call, so publish its sound through the same queue.
        play_native_sound(delta < 0 ? "FE_SOUND_CORE_NAV_UP" : "FE_SOUND_CORE_NAV_DOWN");
        set_screen_state(refresh_option);
    }
}

void CrossbarScreen::refresh_row_labels() { // HOST: ==== EA Nation sign-out ==== the SignIn row's label follows the sign-in
    if (!core_ || !core_->initialised || closing_) return;
    core_->refresh_labels(model_.current_menu_index());
    if (model_.menu_level() == 2) core_->move_sub_option(); // an open sub-option list too (the lobby code's "- Copied")
    if (screen_) screen_->flush_actions();
}

void CrossbarScreen::open_sub_options() { // 0x8261DA58: level 2, sub-option 0, SetScreenState(InitialiseSubOption)
    if (!core_ || !core_->initialised || closing_) return;
    model_.open_sub_options();
    set_screen_state(initialise_sub_option);
}

void CrossbarScreen::navigate_sub_option(int delta) {
    if (!core_ || !core_->initialised || closing_ || model_.menu_level() != 2) return;
    if (!model_.move_sub_option(delta)) return;
    // The sub-column uses the same retail Menu_Picker_Component as the main
    // option list; native input must publish its value-change sound as well.
    play_native_sound(delta < 0 ? "FE_SOUND_CORE_NAV_UP" : "FE_SOUND_CORE_NAV_DOWN");
    core_->move_sub_option();
    if (screen_) screen_->flush_actions();
}

void CrossbarScreen::close_sub_options() {
    if (!core_ || model_.menu_level() != 2) return;
    model_.close_sub_options();
    core_->close_sub_option();
    if (screen_) screen_->flush_actions();
}

void CrossbarScreen::tick(AptPlayer& player, Clock& clock, double seconds) {
    const double frame = std::max(1u, player.milliseconds_per_frame()) / 1000.0;
    clock.carry += seconds;
    for (int steps = 0; clock.carry >= frame && steps < 16; ++steps) {
        clock.carry -= frame;
        player.advance();
        if (destroy_pending_) break;
    }
    if (clock.carry > frame * 16) clock.carry = 0.0;
}

void CrossbarScreen::update(double seconds) {
    if (screen_) tick(*screen_, screen_clock_, seconds);
    if (destroy_pending_) {
        // ScreenManager.OutroComplete -> DestroyScreen: core_menu.Destroy, unloadClip.
        screen_.reset();
        core_.reset();
        destroy_pending_ = closing_ = false;
        events_.push_back("ScreenManager.DestroyScreen");
    }
    if (dimmer_) tick(*dimmer_, dimmer_clock_, seconds);
    // INFERRED: the FE manager updates once per 30 Hz game frame.
    constexpr double fe_update = 1.0 / 30.0;
    blur_clock_.carry = std::min(blur_clock_.carry + seconds, fe_update * 16);
    while (blur_clock_.carry >= fe_update) { blur_clock_.carry -= fe_update; blur_.update(); }
}

void CrossbarScreen::render(std::vector<render::UiVertex>& vertices, std::vector<render::UiBatch>& batches) const {
    // main.apt places gDimmer below the screen layer, so the dimmer composites first.
    if (dimmer_) dimmer_->render(vertices, batches);
    if (screen_) screen_->render(vertices, batches);
}

std::vector<std::string> CrossbarScreen::take_sounds() { return std::exchange(sounds_, {}); }

std::vector<std::string> CrossbarScreen::warnings() const {
    std::vector<std::string> out;
    if (screen_) out = screen_->warnings();
    if (dimmer_) out.insert(out.end(), dimmer_->warnings().begin(), dimmer_->warnings().end());
    return out;
}

bool CrossbarScreen::construct(AptInstance& instance, std::string_view export_name) {
    if (export_name == "HighlightText") {
        instance.native = std::static_pointer_cast<void>(std::shared_ptr<NativeClass>(std::make_shared<HighlightText>(instance)));
        return true;
    }
    if (export_name == "glow") {
        instance.native = std::static_pointer_cast<void>(std::shared_ptr<NativeClass>(std::make_shared<Glow>(instance)));
        return true;
    }
    events_.push_back("class not ported: " + std::string(export_name));
    return true; // keep the crossbar on its native ports; its movies' class code is not run
}

// Every `_global` member resolves to a host path or constant, as before the ActionScript
// runtime existed, so the crossbar movies' own class definitions are skipped.
AptValue CrossbarScreen::global(std::string_view name) { return get(AptValue::path("_global"), name); }

AptValue CrossbarScreen::new_object(AptInstance& caller, std::string_view class_name, std::span<const AptValue>) {
    if (class_name != "core_menu") { events_.push_back("new " + std::string(class_name) + " (not ported)"); return AptValue::null_value(); }
    core_ = std::make_shared<CoreMenu>(*this, caller, model_);
    caller.native = std::static_pointer_cast<void>(std::shared_ptr<NativeClass>(core_));
    core_->construct();
    return AptValue::path("screen");
}

AptValue CrossbarScreen::get(const AptValue& object, std::string_view member) {
    if (object.kind == AptValue::Kind::path && object.text == "_global")
        for (std::size_t i = 0; i < screen_mode_names.size(); ++i)
            if (member == screen_mode_names[i]) return AptValue::of(static_cast<double>(i));
    if (object.kind == AptValue::Kind::path && object.text == "screen" && member == "Id") return AptValue::of(0.0);
    return AptHost::get(object, member);
}

void CrossbarScreen::call(const AptValue& object, std::string_view method, std::span<const AptValue> args) {
    if (object.kind != AptValue::Kind::path) return;
    if (object.text == "_global.ScreenManager") {
        if (method == "IntroComplete") {
            events_.push_back("Game.OnScreenIntroComplete");
            set_screen_state(initialise_menu);
        } else if (method == "OutroComplete") {
            events_.push_back("Game.OnScreenOutroComplete");
            destroy_pending_ = true;
        } else if (method == "ActivateDimmer") { // screenmanager.apt 0x4e9
            const bool enable = !args.empty() && args[0].kind == AptValue::Kind::boolean && args[0].boolean;
            if (enable == dimmer_enabled_ || !movies_.dimmer) return;
            if (!dimmer_) { dimmer_ = std::make_unique<AptPlayer>(movies_.dimmer, this); dimmer_clock_ = {}; }
            dimmer_->root().goto_label(enable ? "intro" : "outro", true);
            dimmer_->flush_actions();
            dimmer_enabled_ = enable;
            events_.push_back(std::string("ScreenManager.ActivateDimmer ") + (enable ? "true" : "false"));
        } else {
            events_.push_back("ScreenManager." + std::string(method));
        }
        return;
    }
    if (object.text == "_global.Audio" && method == "PlaySound") {
        sounds_.push_back(args.empty() ? std::string() : args[0].to_string());
        return;
    }
    events_.push_back("unhandled call " + object.text + "." + std::string(method));
}

} // namespace skate3::assets
