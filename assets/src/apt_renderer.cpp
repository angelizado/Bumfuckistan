#include "skate3/assets/apt_renderer.hpp"
#include "skate3/assets/apt_script.hpp"
#include "skate3/assets/custom_fonts.hpp"
#include "skate3/assets/hud_layout.hpp"
#include <algorithm>
#include <bit>
#include <cctype>
#include <cmath>
#include <fstream>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>

namespace skate3::assets {
namespace {

using Display = std::map<std::int32_t, AptPlacement>;

AptMatrix concatenate(const AptMatrix& p, const AptMatrix& q) {
    return {p.a * q.a + p.c * q.b, p.b * q.a + p.d * q.b, p.a * q.c + p.c * q.d, p.b * q.c + p.d * q.d,
            p.a * q.tx + p.c * q.ty + p.tx, p.b * q.tx + p.d * q.ty + p.ty};
}

// SWF PlaceObject2 semantics: flag 1 modifies the instance already at the depth.
void merge_placement(Display& display, const AptPlacement& p) {
    const bool move = (p.flags & 1u) != 0;
    auto found = display.find(p.depth);
    if (found == display.end() || !move) {
        if (p.character_id != UINT32_MAX) display[p.depth] = p;
        return;
    }
    auto& dst = found->second;
    if (p.flags & 2u) dst.character_id = p.character_id;
    if (p.flags & 4u) dst.matrix = p.matrix;
    if (p.flags & 8u) { dst.colour_scale = p.colour_scale; dst.colour_bias = p.colour_bias; }
    if (p.flags & 16u) dst.ratio = p.ratio;
    if (p.flags & 32u) dst.name = p.name;
    if (p.flags & 64u) dst.clip_depth = p.clip_depth;
    if (p.flags & 128u) dst.events = p.events;
}

const std::vector<AptFrame>* timeline(const AptCharacter* c) {
    if (!c || (c->kind != AptCharacter::Kind::sprite && c->kind != AptCharacter::Kind::animation)) return nullptr;
    return &c->frames;
}

std::u16string widen(std::string_view s) {
    std::u16string out;
    out.reserve(s.size());
    for (unsigned char c : s) out.push_back(static_cast<char16_t>(c));
    return out;
}

float channel(std::uint32_t word, unsigned shift) { return static_cast<float>((word >> shift) & 255u) / 255.f; }

// Flash text fields inset their text by a 2 px gutter on each side.
constexpr float text_gutter = 2.f;
// bmpFont metrics are rasterised at 96 dpi from a point size.
// INFERRED from retail measurements (user's RPCS3 Locations screenshot; 4 helper-text lines of Futura bold 28, ink widths 289.3/247.1/261.5/85.6 px at 1280x720, and the
// district rows): the retail advance of the bold 28 pt bmpFonts is Sigma(stored advance) x height/36 with NO per-glyph addition, i.e. an em of 36 px, not 28pt x 96/72 =
// 37.33 px. This fits all lines within ~1% and replaces the earlier +1 px/glyph approximation (which overshot by ~3%). cFont::TextExtent (TU3 82807658/828076D0) is a plain
// sum of glyph advances x scale, consistent with this. The 36 is not yet derived from the font header (Size 28, Ascent 37, Descent -6, Leading 7); other weights keep 96 dpi.
float em_pixels(const AptBitmapFont& f) { return f.size > 0.f ? (f.weight >= 700.f ? (f.size - 1.f) : f.size) * 96.f / 72.f : std::max(1.f, f.line_height); }
float glyph_advance(const AptBitmapFont&, const AptGlyph& g) { return g.advance; }

} // namespace

AptButtonText format_apt_button_text(std::u16string_view source) {
    AptButtonText out;
    for (std::size_t at = 0; at < source.size();) {
        if (source.substr(at, 3) == u"<B:" && out.images.size() < 16) {
            const auto end = source.find(u'>', at + 3);
            if (end != std::u16string_view::npos) {
                auto name = source.substr(at + 3, end - at - 3);
                if (name.starts_with(u"~")) name.remove_prefix(1);
                if (!name.empty() && name.size() + 7 + 8 < 48 &&
                    std::all_of(name.begin(), name.end(), [](char16_t c) { return c >= 32 && c < 127; })) {
                    const auto marker = static_cast<char16_t>(0xe000 + out.images.size());
                    std::string image="button_";for(char16_t c:name)image.push_back(static_cast<char>(c));image+=".Texture";
                    out.images.emplace(marker, std::move(image));
                    out.text.push_back(marker); at = end + 1; continue;
                }
            }
        }
        out.text.push_back(source[at++]);
    }
    return out;
}

std::string_view AptMovieContext::export_name(std::uint32_t character_id) const {
    if (!asset) return {};
    for (const auto& e : asset->exports)
        if (e.character_id == character_id && !e.name.starts_with("__Packages.")) return e.name;
    return {};
}

AptColourTransform AptColourTransform::from_words(std::uint32_t scale, std::uint32_t bias) {
    AptColourTransform c;
    c.mul = {channel(scale, 16), channel(scale, 8), channel(scale, 0), channel(scale, 24)};
    // RECOVERED: TU3 sub_825D4138 (the APT render-info hook that fills AptRenderingIntegration::ColourScale 830B8610
    // and ColourTranslate 830B8630) reads both words with srwi/lbz/clrlwi (zero-extended, no extsb) and scales each
    // byte by flt_82140F5C = 1/255, so the bias bytes are unsigned 0..255 like the scale (AptColorHelperTemplate<255>
    // 82E874D0 clamps writes to 0..255 too). Decoding them signed turned trickdisplay2's CLEAN cyan 00009FC7, SKETCHY
    // red 00C71313 and the score flash 00FEC7B3 black.
    c.add = {channel(bias, 16), channel(bias, 8), channel(bias, 0), channel(bias, 24)};
    return c;
}

AptColourTransform AptColourTransform::then(const AptColourTransform& inner) const {
    AptColourTransform r;
    for (std::size_t i = 0; i < 4; ++i) {
        r.mul[i] = mul[i] * inner.mul[i];
        r.add[i] = mul[i] * inner.add[i] + add[i];
    }
    return r;
}

double AptValue::to_number() const {
    switch (kind) {
    case Kind::boolean: return boolean ? 1.0 : 0.0;
    case Kind::number: return number;
    case Kind::null: return 0.0;
    case Kind::string: {
        const auto first = text.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) return 0.0;
        try {
            std::size_t used = 0;
            const bool hex = text.compare(first, 2, "0x") == 0;
            const double v = hex ? static_cast<double>(std::stoll(text.substr(first + 2), &used, 16)) : std::stod(text.substr(first), &used);
            const auto rest = text.find_first_not_of(" \t\r\n", first + used + (hex ? 2 : 0));
            return rest == std::string::npos ? v : std::numeric_limits<double>::quiet_NaN();
        } catch (...) { return std::numeric_limits<double>::quiet_NaN(); }
    }
    default: return std::numeric_limits<double>::quiet_NaN();
    }
}

std::string AptValue::to_string() const {
    switch (kind) {
    case Kind::boolean: return boolean ? "true" : "false";
    case Kind::number: return AptScript::number_to_string(number);
    case Kind::null: return "null";
    case Kind::string: case Kind::path: return text;
    case Kind::instance: return instance ? instance->name() : std::string();
    case Kind::object: {
        if (!object) return "null";
        if (object->clip) {
            std::string path;
            for (const AptInstance* at = object->clip; at && at->parent(); at = at->parent()) path = "." + at->name() + path;
            return "_level0" + path;
        }
        if (object->is_array) {
            std::string out;
            for (std::size_t i = 0; i < object->items.size(); ++i) {
                if (i) out += ",";
                if (!object->items[i].is_undefined()) out += object->items[i].to_string();
            }
            return out;
        }
        return object->callable() ? "[type Function]" : "[object Object]";
    }
    default: return "undefined";
    }
}

bool AptValue::to_boolean() const {
    switch (kind) {
    case Kind::boolean: return boolean;
    case Kind::number: return number != 0.0 && !std::isnan(number);
    case Kind::string: return !text.empty();
    case Kind::instance: return instance != nullptr;
    case Kind::path: return true;
    case Kind::object: return object != nullptr;
    default: return false;
    }
}

// ------------------------------------------------------------------ instance

AptInstance::~AptInstance() {
    if (script) script->clip = nullptr;
    if (!player_ || player_->destroying_) return;
    auto& pending = player_->pending_;
    pending.erase(std::remove_if(pending.begin(), pending.end(), [this](const auto& p) { return p.instance == this; }), pending.end());
}

const AptCharacter* AptInstance::character() const {
    if (synthetic_) return synthetic_.get();
    const auto& chars = movie_->asset->characters;
    return character_id_ < chars.size() && chars[character_id_] ? &*chars[character_id_] : nullptr;
}

AptInstance* AptInstance::child(std::string_view name) const {
    for (const auto& [d, c] : children_)
        if (c->name_ == name) return c.get();
    // APT resolves instance names without case, as the Flash 6 player it derives from: controls/highlight_category places
    // 'mArrowRight' and its script moves / hides 'mArrowright' (retail does both)
    const auto same = [](std::string_view a, std::string_view b) {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i)
            if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
        return true;
    };
    for (const auto& [d, c] : children_)
        if (same(c->name_, name)) return c.get();
    // A child a script renamed is still found by the name it was placed with (I, from retail behaviour): image_renderer's Init
    // renames `this.mRenderComponent` to its reserved image index every time it is initialised, so on a second
    // initialisation (Create-A-Skater's thumbnails after DeleteThumbBrowser) the rename must still reach that clip
    for (const auto& [d, c] : children_)
        if (same(c->placed_name_, name)) return c.get();
    return nullptr;
}

AptInstance* AptInstance::find(std::string_view path) {
    AptInstance* at = this;
    while (at && !path.empty()) {
        const auto dot = path.find('.');
        at = at->child(path.substr(0, dot));
        path = dot == std::string_view::npos ? std::string_view{} : path.substr(dot + 1);
    }
    return at;
}

std::uint32_t AptInstance::frame_count() const {
    const auto* frames = timeline(character());
    return frames ? static_cast<std::uint32_t>(frames->size()) : 0u;
}

std::optional<std::uint32_t> AptInstance::frame_of_label(std::string_view label) const {
    const auto* frames = timeline(character());
    if (!frames) return std::nullopt;
    for (std::uint32_t i = 0; i < frames->size(); ++i)
        for (const auto& control : (*frames)[i].controls)
            if (control.kind == AptControl::Kind::label && control.label == label) return i;
    return std::nullopt;
}

void AptInstance::goto_frame(std::uint32_t target, bool play) {
    const auto count = frame_count();
    playing_ = play;
    if (!count) return;
    target = std::min(target, count - 1);
    // Explicit gotos rerun the destination frame actions even at the current
    // frame (e.g. core_menu welcome must execute its authored Stop again).
    if (target == frame_) { player_->queue_actions(*this,target); return; }
    if (target > frame_) {
        for (auto f = frame_ + 1; f <= target; ++f) player_->apply_frame(*this, f);
        frame_ = target;
    } else {
        player_->rebuild_to(*this, target);
    }
    player_->queue_actions(*this, target);
}

void AptInstance::goto_label(std::string_view label, bool play) {
    if (const auto f = frame_of_label(label)) goto_frame(*f, play);
}

float AptInstance::xscale() const { return std::hypot(matrix_.a, matrix_.b) * 100.f; }
float AptInstance::yscale() const { return std::hypot(matrix_.c, matrix_.d) * 100.f; }
void AptInstance::set_x(float v) { matrix_.tx = v; script_matrix_ = true; }
void AptInstance::set_y(float v) { matrix_.ty = v; script_matrix_ = true; }
void AptInstance::set_xscale(float percent) {
    const float current = std::hypot(matrix_.a, matrix_.b);
    if (current > 0.f) { const float k = percent / 100.f / current; matrix_.a *= k; matrix_.b *= k; }
    else { matrix_.a = percent / 100.f; matrix_.b = 0.f; }
    script_matrix_ = true;
}
void AptInstance::set_yscale(float percent) {
    const float current = std::hypot(matrix_.c, matrix_.d);
    if (current > 0.f) { const float k = percent / 100.f / current; matrix_.c *= k; matrix_.d *= k; }
    else { matrix_.d = percent / 100.f; matrix_.c = 0.f; }
    script_matrix_ = true;
}
void AptInstance::set_alpha(float percent) { colour_.mul[3] = percent / 100.f; script_colour_ = true; }
float AptInstance::rotation() const { return std::atan2(matrix_.b, matrix_.a) * 180.f / 3.14159265f; }
void AptInstance::set_rotation(float degrees) {
    const float sx = std::hypot(matrix_.a, matrix_.b), sy = std::hypot(matrix_.c, matrix_.d), r = degrees * 3.14159265f / 180.f;
    matrix_.a = sx * std::cos(r);
    matrix_.b = sx * std::sin(r);
    matrix_.c = -sy * std::sin(r);
    matrix_.d = sy * std::cos(r);
    script_matrix_ = true;
}

void AptInstance::Bounds::add(float x, float y) {
    if (empty) { x0 = x1 = x; y0 = y1 = y; empty = false; return; }
    x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y);
}

AptInstance::Bounds AptInstance::local_bounds() const {
    Bounds b;
    const auto* c = character();
    if (!c) return b;
    if (c->kind == AptCharacter::Kind::shape || c->kind == AptCharacter::Kind::bitmap) {
        if (const auto* shape = movie_->geometry ? movie_->geometry->shape(static_cast<std::int32_t>(character_id_)) : nullptr)
            for (const auto& e : shape->elements)
                for (const auto& p : e.positions) b.add(p.x, p.y);
    } else if (c->kind == AptCharacter::Kind::text) {
        const auto& r = c->text.bounds;
        b.add(r.left, r.top);
        b.add((auto_size_!="none"&&!multiline()) ? r.left + text_width() + 2.f * text_gutter : r.right, r.bottom);
    } else {
        for (const auto& [d, child] : children_) {
            const auto cb = child->local_bounds();
            if (cb.empty) continue;
            const auto& m = child->matrix_;
            for (const auto& [px, py] : std::array<std::pair<float, float>, 4>{{{cb.x0, cb.y0}, {cb.x1, cb.y0}, {cb.x0, cb.y1}, {cb.x1, cb.y1}}})
                b.add(m.a * px + m.c * py + m.tx, m.b * px + m.d * py + m.ty);
        }
    }
    return b;
}

float AptInstance::width() const {
    const auto b = local_bounds();
    if (b.empty) return 0.f;
    return (b.x1 - b.x0) * std::abs(matrix_.a) + (b.y1 - b.y0) * std::abs(matrix_.c);
}

float AptInstance::height() const {
    const auto b = local_bounds();
    if (b.empty) return 0.f;
    return (b.x1 - b.x0) * std::abs(matrix_.b) + (b.y1 - b.y0) * std::abs(matrix_.d);
}

void AptInstance::set_width(float w) {
    const auto b = local_bounds();
    if (b.empty || b.x1 <= b.x0) return;
    set_xscale(w / (b.x1 - b.x0) * 100.f);
}

bool AptInstance::word_wrap() const {
    if (word_wrap_) return *word_wrap_;
    const auto* c = character();
    return c && c->kind == AptCharacter::Kind::text && c->text.word_wrap;
}
bool AptInstance::multiline() const {
    if (multiline_) return *multiline_;
    const auto* c = character();
    return c && c->kind == AptCharacter::Kind::text && c->text.multiline;
}
std::uint32_t AptInstance::text_alignment() const {
    if (text_alignment_) return *text_alignment_;
    const auto* c = character();
    return c && c->kind == AptCharacter::Kind::text ? c->text.alignment : 0u;
}

bool AptInstance::is_text() const {
    const auto* c = character();
    return c && c->kind == AptCharacter::Kind::text;
}

// A leading '#' marks a literal (unlocalised) string and is not displayed: core_menu sets
// "#" + GetLocalizedFormatNumberString(sales) and the retail screen shows only the number.
void AptInstance::set_text(std::u16string value) {
    const float previous_width=text_width()+2.f*text_gutter;
    literal_blank_line_ = value == u"#";
    if (!value.empty() && value.front() == u'#') value.erase(0, 1);
    text_ = std::move(value);
    field_string_.reset(); // a native port's text: `text` reads the drawn text back
    legacy_read_.reset();
    resize_text_anchor(previous_width);
}
namespace {
std::string environment(const char* name) {
    char* value = nullptr;
    std::size_t size = 0;
    std::string out;
    if (_dupenv_s(&value, &size, name) == 0 && value) out = value;
    std::free(value);
    return out;
}
}
AptInstance::TextRule AptInstance::text_rule() {
    static const TextRule rule = [] {
        const std::string value = environment("SKATE3_TEXT_RULE");
        return value == "old" ? TextRule::old : value == "tu3" ? TextRule::tu3 : TextRule::staged;
    }();
    return rule;
}
// TU3 82CA14D0 (see the header). Which rule draws the string:
//   authored text ("initial")       TU3's, in every movie
//   text a script sets ("script")   TU3's in a strict host's movies (AptHost::strict_field_text), else the port's earlier rule
//                                   (only "ID_" keys found in the tables localized, every other string shown as it is)
// HOST switches, read once per process: SKATE3_TEXT_RULE (text_rule); SKATE3_TEXT_AUDIT=1 prints, once per movie and string,
// each string the two rules show differently, with "applied" (TU3's rule drew it) or "kept" (the earlier rule did).
void AptInstance::set_field_text(std::string_view raw, const std::u16string& wide, std::string_view origin) {
    const TextRule rule = text_rule();
    const AptHost* host = player_ ? player_->host() : nullptr;
    const bool strict = rule == TextRule::tu3 || (rule == TextRule::staged && host && host->strict_field_text());
    const bool draw_tu3 = strict || (rule == TextRule::staged && origin == "initial");
    static const bool audit = !environment("SKATE3_TEXT_AUDIT").empty();
    const AptLocalization* tables = movie_ ? movie_->localization : nullptr;
    const bool literal = !raw.empty() && raw.front() == '#';
    std::optional<std::u16string> localized;
    if (!literal && tables) localized = tables->find(raw);
    const auto unmarked = [&](std::u16string value) { // the earlier path went through set_text, which drops a leading '#'
        if (!value.empty() && value.front() == u'#') value.erase(0, 1);
        return value;
    };
    std::u16string before = raw.starts_with("ID_") && localized ? unmarked(*localized) : unmarked(wide);
    if (origin == "initial" && tables && raw.starts_with("ID_") && !localized) before.clear(); // the earlier authored-text path set nothing then
    // an empty string stays empty (HOST: nothing is drawn either way, and textWidth stays 0 as before); TU3's path for it is not read
    const std::u16string tu3 = raw.empty() ? std::u16string() : literal ? wide.substr(1) : localized ? *localized : !tables ? wide : std::u16string(u" ");
    if (audit) {
        const auto visible = [](const std::u16string& s) {
            std::string out;
            for (const char16_t c : s) if (c != u' ' && c != u'\n' && c != u'\r' && c != u'\t') out += c < 0x80 ? static_cast<char>(c) : '?';
            return out;
        };
        if (visible(before) != visible(tu3)) {
            static std::set<std::string> seen;
            const std::string source = movie_ && movie_->asset ? movie_->asset->source : std::string("?");
            if (seen.insert(source + '\n' + std::string(raw)).second) {
                std::string path;
                for (const AptInstance* at = this; at; at = at->parent_) path = "/" + (at->name_.empty() ? std::string("?") : at->name_) + path;
                const auto ascii = [](const std::u16string& s) { std::string out; for (const char16_t c : s) out += c >= 0x20 && c < 0x7F ? static_cast<char>(c) : '?'; return out; };
                std::cout << "TEXT_AUDIT " << (localized ? "LOCALIZED" : "BLANK") << ' ' << origin << ' ' << (draw_tu3 ? "applied" : "kept") << ' '
                          << source << ' ' << path << " raw '" << raw << "' was '" << ascii(before) << "' tu3 '" << ascii(tu3) << "'\n";
            }
        }
    }
    const bool placed = origin != "initial"; // the authored text is set while the instance is built: no anchor to keep yet
    const float previous_width = placed ? text_width() + 2.f * text_gutter : 0.f;
    literal_blank_line_ = raw == "#";
    text_ = draw_tu3 ? tu3 : before;
    if (strict) field_string_ = std::string(raw); else field_string_.reset();
    if (!strict && draw_tu3 && tu3 != before) legacy_read_ = before; else legacy_read_.reset();
    if (placed) resize_text_anchor(previous_width);
}
void AptInstance::resize_text_anchor(float previous_width) {
    const float factor=auto_size_=="center"?.5f:auto_size_=="right"?1.f:0.f;
    if(factor==0.f||multiline())return; // a multiline field keeps its box (82CA14D0 writes x1 = x0 + its own width back)
    const float shift=(previous_width-text_width()-2.f*text_gutter)*factor;
    matrix_.tx+=matrix_.a*shift;matrix_.ty+=matrix_.b*shift;script_matrix_=true;
}
void AptInstance::set_auto_size(std::string_view mode) {
    if(mode!="left"&&mode!="center"&&mode!="right")mode="none";
    if(mode==auto_size_)return;
    const auto* c=character();
    const float previous_width=auto_size_=="none"&&c?c->text.bounds.right-c->text.bounds.left:text_width()+2.f*text_gutter;
    auto_size_=mode;resize_text_anchor(previous_width);
}
void AptInstance::set_text(std::string_view ascii) { set_text(widen(ascii)); }
void AptInstance::set_text_colour(std::uint32_t rgb) { text_colour_ = rgb & 0xffffffu; }
void AptInstance::set_text_format(std::optional<std::string> family, std::optional<float> size, std::optional<std::uint32_t> rgb) {
    const float previous_width=text_width()+2.f*text_gutter; // an autoSize field keeps its anchor when the format resizes it
    if (family) font_family_ = std::move(family);
    if (size && *size > 0.f) font_size_ = size;
    if (rgb) set_text_colour(*rgb);
    resize_text_anchor(previous_width);
}

const AptFontBinding* AptInstance::font() const {
    const auto* c = character();
    if (!c || c->kind != AptCharacter::Kind::text) return nullptr;
    const auto& chars = movie_->asset->characters;
    const auto id = c->text.font_id;
    const auto* f = id < chars.size() && chars[id] ? &*chars[id] : nullptr;
    if (!f && !font_family_) return nullptr;
    const std::string& name = font_family_ ? *font_family_ : f->font_name;
    // ==== Custom Font ==== the player's font in place of the game's of that name (the HUD size in HUD movies, the menu size elsewhere)
    if (custom_fonts()) {
        if (movie_->hud_text < 0) movie_->hud_text = hud_text_movie(movie_->asset->source) ? 1 : 0;
        if (const auto* custom = custom_font(name, movie_->hud_text == 1)) return custom;
        if (!movie_->fonts.contains(name))
            if (const auto* custom = custom_font(movie_->fallback_font, movie_->hud_text == 1)) return custom;
    }
    auto it = movie_->fonts.find(name);
    if (it == movie_->fonts.end()) it = movie_->fonts.find(movie_->fallback_font);
    return it == movie_->fonts.end() ? nullptr : &it->second;
}

float AptInstance::text_scale(bool vertical) const {
    const auto* f = font();
    const auto* c = character();
    if (!f || !c) return 0.f;
    const float height=font_size_?*font_size_:c->text.height;
    if(f->native_layout)return height*(vertical?f->native_layout->scale_y:f->native_layout->scale_x);
    return height / em_pixels(f->metrics);
}

std::vector<std::u16string> AptInstance::text_lines() const {
    const auto* f=font();const auto* c=character();
    if(!f||!c)return {};
    const auto formatted=format_apt_button_text(text_);
    std::vector<std::u16string> lines(1);
    bool cr=false;
    // TU3's FE text builder 0x82CA14D0 (compare at 82CA1BB8) runs its line loop only when bMultiline (+0x1C) is set, and there
    // '^' is a forced break: the '^' is overwritten with the line's terminator, so it is not drawn. It never reads bWordWrap
    // (+0x20). A single-line field keeps '^' as a glyph.
    const bool caret_breaks=multiline();
    for(char16_t ch:formatted.text){
        if(ch==u'^'&&caret_breaks){lines.emplace_back();cr=false;continue;}
        if(ch==u'\n'&&cr){cr=false;continue;}
        if(ch==u'\n'||ch==u'\r'){lines.emplace_back();cr=ch==u'\r';continue;}
        cr=false;lines.back().push_back(ch);
    }
    // RECOVERED (82CA14D0, the multiline branch): a line breaks at its last space once the text from the line start through the
    // current character measures wider than the field box, x1 - x0 (AptAllocateStringParameters +12 - +4, the authored text
    // bounds: no gutter), and at '^'. Only bMultiline (+0x1C) selects that loop; bWordWrap is never read (retail movies set the
    // two together). autoSize keeps the box width: popup/sk8popup's 500 px body wraps the long Create-A-Skater confirmations.
    const float scale=text_scale(),width=c->text.bounds.right-c->text.bounds.left;
    if(!multiline()||width<=0)return lines;
    const auto advance=[&](std::u16string_view line){float w=0;for(char16_t ch:line){
        if(formatted.images.contains(ch))w+=48.f*scale-2.f;
        else if(const auto* g=f->metrics.mapped_glyph(static_cast<std::uint16_t>(ch)))w+=glyph_advance(f->metrics,*g)*scale;
    }return w;};
    std::vector<std::u16string> wrapped;
    for(const auto& line:lines){std::u16string current;std::size_t at=0;
        while(at<=line.size()){
            const auto space=line.find(u' ',at);const auto word=line.substr(at,space==std::u16string::npos?std::u16string::npos:space-at);
            const auto candidate=current.empty()?word:current+u' '+word;
            if(!current.empty()&&advance(candidate)>width){wrapped.push_back(current);current=word;}else current=candidate;
            if(space==std::u16string::npos)break;at=space+1;
        }wrapped.push_back(current);
    }
    return wrapped;
}
float AptInstance::text_height() const {
    // APT textHeight tests the unlocalised string before FE strips '#'
    // (82E56B98,82CA15A4). Its blank literal still takes one font line.
    const auto* f=font();if(!f||(text_.empty()&&!literal_blank_line_))return 0;
    // RECOVERED 82CA1A60..7C calls cFont vtable+0x44 (828063C0):
    // Ascent at +0x164, scaled by the font Y matrix. ReadHeader82807920
    // loads Ascent there; LineHeight is +0x168 and is a different metric.
    // The constructor stores this one-line ascent at output+0x68 even for
    // wrapped strings. button_menu.SetInfo uses it to centre labels.
    return f->metrics.ascent*text_scale(true);
}
unsigned AptInstance::text_max_scroll() const {
    // RECOVERED: maxscroll is AptCharacterTextInst::mnMaxScroll, which AptCIH::EnsureStringAllocated (82E59760) copies from the FE
    // text builder's output +112: the number of laid-out lines (82CA14D0: the multiline loop's count, 1 for a single-line field,
    // 1 for an empty string). It does not depend on the field height: challenge_info spaces the next section 26 * maxscroll + 10
    // below a one-line-high description, sk8popup sizes its body as maxscroll * bodyLineHeight.
    const auto* f=font();const auto* c=character();if(!f||!c||!multiline()||(text_.empty()&&!literal_blank_line_))return 1;
    return std::max(1u,static_cast<unsigned>(text_lines().size()));
}

float AptInstance::text_width() const {
    const auto* f = font();
    const auto* c = character();
    if (!f || !c) return 0.f;
    const float scale = text_scale();
    float widest = 0.f, line = 0.f;
    const auto formatted = format_apt_button_text(text_);
    if (multiline()) { // a multiline field reports its widest laid-out line (Flash textWidth)
        for (const auto& l : text_lines()) {
            float w = 0.f;
            for (char16_t ch : l) {
                if (formatted.images.contains(ch)) w += 48.f * scale - 2.f;
                else if (const auto* g = f->metrics.mapped_glyph(static_cast<std::uint16_t>(ch))) w += glyph_advance(f->metrics, *g) * scale;
            }
            widest = std::max(widest, w);
        }
        return widest;
    }
    for (char16_t ch : formatted.text) {
        if (formatted.images.contains(ch)) { line += 48.f * scale - 2.f; continue; }
        if (ch == u'\r' || ch == u'\n') { widest = std::max(widest, line); line = 0.f; continue; }
        if (const auto* g = f->metrics.mapped_glyph(static_cast<std::uint16_t>(ch))) line += glyph_advance(f->metrics, *g) * scale;
    }
    return std::max(widest, line);
}

// ------------------------------------------------------------------ player

AptPlayer::AptPlayer(std::shared_ptr<const AptMovieContext> root, AptHost* host)
    : movie_(std::move(root)), host_(host) {
    if (!movie_ || !movie_->asset || movie_->asset->characters.empty() || !movie_->asset->characters[0])
        throw std::runtime_error("APT player: movie has no root timeline");
    script_ = std::make_unique<AptScript>(*this, host_);
    root_ = std::make_unique<AptInstance>();
    root_->player_ = this;
    root_->movie_ = movie_.get();
    root_->born_tick_ = 0;
    script_->object_for(*root_);
    // Init actions (class definitions, registerClass) run before the root's first frame.
    script_->load_movie(*movie_);
    enter(*root_, 0, true);
    flush_actions();
}

AptPlayer::~AptPlayer() {
    destroying_ = true;
    root_.reset();
    script_.reset();
}

AptValue AptPlayer::variable(AptInstance& timeline, std::string_view name) {
    return script_->get_member(AptValue::of(script_->object_for(timeline)), std::string(name));
}

AptValue AptPlayer::global_member(std::string_view name) {
    return script_->get_member(AptValue::of(script_->global()), std::string(name));
}

AptValue AptPlayer::call_method(const AptValue& object, std::string_view method, std::span<const AptValue> args) {
    auto result = script_->call_method(object, std::string(method), args);
    flush_actions();
    return result;
}

// Flash keeps timeline placements at depth -16384 + d and script-created clips (attachMovie, createEmptyMovieClip,
// createTextField) at the depth the script gives, so a scripted depth 0 draws above every timeline clip. Timeline
// children are keyed by their raw depth here, so a script child is keyed 16384 higher; depth() stays the script's value.
constexpr std::int32_t kScriptDepthKey = 16384;

AptInstance* AptPlayer::attach(AptInstance& parent, std::string_view linkage, std::string name, std::int32_t depth) {
    const AptMovieContext& movie = *parent.movie_;
    std::optional<std::uint32_t> id;
    for (const auto& e : movie.asset->exports) if (e.name == linkage) { id = e.character_id; break; }
    if (!id) for (const auto& i : movie.asset->imports) if (i.name == linkage) { id = i.character_id; break; }
    if (!id) { warn("attachMovie: no linkage " + std::string(linkage) + " in " + movie.asset->source); return nullptr; }
    AptPlacement p;
    p.flags = 2u | 4u | 32u;
    p.character_id = *id;
    p.depth = depth;
    p.name = std::move(name);
    parent.children_.erase(depth + kScriptDepthKey);
    auto child = create(&parent, movie, p);
    if (!child) return nullptr;
    auto* raw = child.get();
    parent.children_[depth + kScriptDepthKey] = std::move(child);
    return raw;
}

AptInstance* AptPlayer::create_runtime(AptInstance& parent, std::string name, std::int32_t depth, std::shared_ptr<AptCharacter> character, float x, float y) {
    auto inst = std::make_unique<AptInstance>();
    inst->player_ = this;
    inst->movie_ = parent.movie_;
    inst->character_id_ = 0xFFFFFFFFu;
    inst->placed_id_ = 0xFFFFFFFFu;
    inst->synthetic_ = std::move(character);
    inst->parent_ = &parent;
    inst->name_ = inst->placed_name_ = name;
    inst->depth_ = depth;
    inst->matrix_.tx = x;
    inst->matrix_.ty = y;
    inst->born_tick_ = tick_;
    if (inst->synthetic_->kind == AptCharacter::Kind::text) inst->font_family_ = parent.movie_->fallback_font; // no font character
    AptPlacement p;
    p.flags = 2u | 4u | 32u;
    p.character_id = 0xFFFFFFFFu;
    p.depth = depth;
    p.name = std::move(name);
    auto* raw = inst.get();
    parent.children_.erase(depth + kScriptDepthKey);
    parent.children_[depth + kScriptDepthKey] = std::move(inst);
    script_->on_created(*raw, p);
    return raw;
}

void AptPlayer::remove(AptInstance& instance) {
    auto* parent = instance.parent_;
    if (!parent) return;
    for (auto it = parent->children_.begin(); it != parent->children_.end(); ++it)
        if (it->second.get() == &instance) { parent->children_.erase(it); return; }
}

std::uint32_t AptPlayer::milliseconds_per_frame() const { return movie_->asset->milliseconds_per_frame; }

void AptPlayer::warn(std::string message) {
    if (std::find(warnings_.begin(), warnings_.end(), message) == warnings_.end()) warnings_.push_back(std::move(message));
}

std::unique_ptr<AptInstance> AptPlayer::create(AptInstance* parent, const AptMovieContext& movie, const AptPlacement& p) {
    const AptMovieContext* m = &movie;
    std::uint32_t id = p.character_id;
    for (unsigned guard = 0; guard < 16; ++guard) {
        const auto import = m->imports.find(id);
        if (import == m->imports.end()) break;
        if (!import->second.movie) { warn("unresolved import " + std::to_string(id) + " in " + m->asset->source); return nullptr; }
        id = import->second.character_id;
        m = import->second.movie.get();
    }
    if (id >= m->asset->characters.size() || !m->asset->characters[id]) return nullptr;
    auto inst = std::make_unique<AptInstance>();
    inst->player_ = this;
    inst->movie_ = m;
    inst->character_id_ = id;
    inst->placed_id_ = p.character_id;
    inst->parent_ = parent;
    inst->name_ = inst->placed_name_ = p.name.value_or(std::string());
    inst->depth_ = p.depth;
    inst->clip_depth_ = p.clip_depth;
    inst->matrix_ = p.matrix;
    inst->colour_ = (p.flags & 8u) || p.colour_scale ? AptColourTransform::from_words(p.colour_scale, p.colour_bias) : AptColourTransform{};
    inst->ratio_ = p.ratio;
    inst->born_tick_ = tick_;
    if (const auto* c = inst->character(); c && c->kind == AptCharacter::Kind::text) {
        // the authored text goes through the same rule as a script's `text` (82CA14D0 reads the field's string, whoever set it):
        // an authored "#" placeholder is a blank literal, an authored id is localized, any other authored text is not drawn
        const auto& initial = c->text.initial_text;
        inst->set_field_text(initial, widen(initial), "initial");
    }
    if (p.clip_depth > 0) warn("clip-depth masks are not implemented (" + m->asset->source + ")");
    enter(*inst, 0, true);
    script_->on_created(*inst, p);
    return inst;
}

void AptPlayer::enter(AptInstance& inst, std::uint32_t frame, bool run_actions) {
    if (!timeline(inst.character())) return;
    inst.frame_ = frame;
    apply_frame(inst, frame);
    if (run_actions) queue_actions(inst, frame);
}

void AptPlayer::apply_frame(AptInstance& inst, std::uint32_t frame) {
    const auto* frames = timeline(inst.character());
    if (!frames || frame >= frames->size()) return;
    for (const auto& control : (*frames)[frame].controls) {
        if (control.kind == AptControl::Kind::remove) { inst.children_.erase(control.depth); continue; }
        if (control.kind != AptControl::Kind::place) continue;
        const auto& p = control.placement;
        const bool move = (p.flags & 1u) != 0;
        auto found = inst.children_.find(p.depth);
        if (found == inst.children_.end() || (!move && p.character_id != found->second->placed_id_)) {
            if (move || p.character_id == UINT32_MAX) continue;
            if (auto child = create(&inst, *inst.movie_, p)) inst.children_[p.depth] = std::move(child);
            continue;
        }
        auto& child = *found->second;
        if ((p.flags & 2u) && p.character_id != child.placed_id_) {
            AptPlacement replaced = p;
            replaced.flags |= 4u | 8u;
            if (!(p.flags & 4u)) replaced.matrix = child.matrix_;
            if (!(p.flags & 8u)) { replaced.flags &= ~8u; }
            if (!(p.flags & 32u) && !child.name_.empty()) replaced.name = child.name_;
            auto fresh = create(&inst, *inst.movie_, replaced);
            if (fresh && !(p.flags & 8u)) fresh->colour_ = child.colour_;
            if (fresh) found->second = std::move(fresh);
            continue;
        }
        if ((p.flags & 4u) && !child.script_matrix_) child.matrix_ = p.matrix;
        if ((p.flags & 8u) && !child.script_colour_) child.colour_ = AptColourTransform::from_words(p.colour_scale, p.colour_bias);
        if (p.flags & 16u) child.ratio_ = p.ratio;
        if ((p.flags & 32u) && p.name) child.name_ = child.placed_name_ = *p.name;
        if (p.flags & 64u) child.clip_depth_ = p.clip_depth;
    }
}

void AptPlayer::rebuild_to(AptInstance& inst, std::uint32_t target) {
    const auto* frames = timeline(inst.character());
    if (!frames) return;
    Display display;
    for (std::uint32_t f = 0; f <= target && f < frames->size(); ++f)
        for (const auto& control : (*frames)[f].controls) {
            if (control.kind == AptControl::Kind::remove) display.erase(control.depth);
            else if (control.kind == AptControl::Kind::place) merge_placement(display, control.placement);
        }
    for (auto it = inst.children_.begin(); it != inst.children_.end();) {
        const auto want = display.find(it->first);
        if (want == display.end() || want->second.character_id != it->second->placed_id_) it = inst.children_.erase(it);
        else ++it;
    }
    for (const auto& [depth, p] : display) {
        auto found = inst.children_.find(depth);
        if (found == inst.children_.end()) {
            if (auto child = create(&inst, *inst.movie_, p)) inst.children_[depth] = std::move(child);
            continue;
        }
        auto& child = *found->second;
        if (!child.script_matrix_) child.matrix_ = p.matrix;
        if (!child.script_colour_) child.colour_ = (p.flags & 8u) || p.colour_scale ? AptColourTransform::from_words(p.colour_scale, p.colour_bias) : AptColourTransform{};
        child.ratio_ = p.ratio;
        if (p.name) child.name_ = child.placed_name_ = *p.name;
        child.clip_depth_ = p.clip_depth;
    }
    inst.frame_ = target;
}

void AptPlayer::queue_actions(AptInstance& inst, std::uint32_t frame) {
    const auto* frames = timeline(inst.character());
    if (!frames || frame >= frames->size()) return;
    // Flash: a frame action that sends its own clip to the frame it is running on does not run again (challenge/
    // throwdownresults' constructor, run by its root frame action, does mScreen.gotoAndPlay("intro") on that frame; queued
    // again it would construct the screen forever). Other gotos to the current frame still rerun its actions (core_menu).
    for (const auto& control : (*frames)[frame].controls)
        if (control.kind == AptControl::Kind::action && !(running_.instance == &inst && running_.offset == control.action_offset))
            pending_.push_back({&inst, control.action_offset});
}

void AptPlayer::advance() {
    ++tick_;
    advance(*root_);
    flush_actions();
}

void AptPlayer::advance(AptInstance& inst) {
    if (inst.born_tick_ == tick_) return;
    if (inst.script) // MovieClip.onEnterFrame: called once per movie frame while it is set
        if (const auto f = inst.script->props.find("onEnterFrame"); f != inst.script->props.end() && f->second.kind == AptValue::Kind::object && f->second.object && f->second.object->callable())
            script_->call(f->second, AptValue::of(inst.script), {});
    const auto count = inst.frame_count();
    if (inst.playing_ && count > 1) {
        const auto next = inst.frame_ + 1;
        if (next >= count) rebuild_to(inst, 0);
        else { apply_frame(inst, next); inst.frame_ = next; }
        queue_actions(inst, inst.frame_);
    }
    std::vector<AptInstance*> children;
    children.reserve(inst.children_.size());
    for (auto& [d, c] : inst.children_) children.push_back(c.get());
    for (auto* c : children) {
        // A frame script may have removed it in the meantime.
        const bool alive = std::any_of(inst.children_.begin(), inst.children_.end(), [c](const auto& e) { return e.second.get() == c; });
        if (alive) advance(*c);
    }
}

void AptPlayer::flush_actions() {
    for (unsigned guard = 0; !pending_.empty() && guard < 4096; ++guard) {
        const auto next = pending_.front();
        pending_.erase(pending_.begin());
        run_action(*next.instance, next.offset);
    }
}

// ------------------------------------------------------------------ frame scripts

void AptPlayer::run_action(AptInstance& self, std::uint32_t offset) {
    // ==== merge career-story ==== main's fdfb4f4 and career-story's fe63156 fixed the same throwdownresults freeze; main's
    // form is kept (queue_actions skips the exact running action, exception-safe), career-story's running_frame_ is dropped
    const auto outer = running_;
    running_ = {&self, offset};
    try { script_->run_frame_action(self, offset); } catch (...) { running_ = outer; throw; }
    running_ = outer;
}

// ------------------------------------------------------------------ rendering

namespace {
render::Extent apt_screen_extent = render::parity_extent; // set_apt_screen
bool apt_hud_16_9_on = false;                              // ==== 16:9 HUD Area ==== set_apt_hud_16_9
double screen_edge_offset() {
    const auto& e = apt_screen_extent;
    if (std::uint64_t{e.width} * 9 == std::uint64_t{e.height} * 16) return 0.0;
    const double shown = 720.0 * e.width / e.height; // stage units across the image at the 720-line scale
    return std::round((1280.0 - shown) / 2.0 - (96.0 - 0.075 * shown));
}
}
void set_apt_screen(render::Extent internal) { if (internal.width && internal.height) apt_screen_extent = internal; }
render::Extent apt_screen() { return apt_screen_extent; }
double apt_hud_edge_offset() { return apt_hud_16_9_on ? apt_screen_edge_offset() : screen_edge_offset(); }
double apt_screen_edge_offset() { return std::max(0.0, screen_edge_offset()); }
void set_apt_hud_16_9(bool on) { apt_hud_16_9_on = on; }
bool apt_hud_16_9() { return apt_hud_16_9_on; }
namespace { std::string& language_slot() { static std::string language = "english"; return language; } }
const std::string& apt_language() { return language_slot(); }
void set_apt_language(std::string language) { language_slot() = std::move(language); }

// ------------------------------------------------------------------ HUD colour picker (HOST mod)
namespace {
// The palette ui.frag swaps the retail blue theme to (render::ui_palette): text rgb + on, glow rgb + on.
void publish_palette(const AptHudPalette& p) {
    auto& out = render::ui_palette();
    const auto put = [&](std::int64_t colour, std::size_t at) {
        const auto rgb = static_cast<std::uint32_t>(colour < 0 ? 0 : colour);
        out[at] = static_cast<float>((rgb >> 16) & 0xffu) / 255.f;
        out[at + 1] = static_cast<float>((rgb >> 8) & 0xffu) / 255.f;
        out[at + 2] = static_cast<float>(rgb & 0xffu) / 255.f;
        out[at + 3] = colour >= 0 ? 1.f : 0.f;
    };
    put(p.text, 0);
    put(p.glow, 4);
}
AptHudPalette& hud_palette_state() { static AptHudPalette palette; return palette; }
// Instance names are matched without case (as AptInstance::child does): controls/highlight_category places `mArrowRight` where the
// option rows of the Options screens place `mArrowright`.
bool same_name_nocase(const std::string& name, std::string_view wanted) {
    if (name.size() != wanted.size()) return false;
    for (std::size_t i = 0; i < name.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(name[i])) != std::tolower(static_cast<unsigned char>(wanted[i]))) return false;
    return true;
}
} // namespace
namespace { std::function<void(const AptDrawTraceItem&)> g_draw_trace; }
namespace { bool g_record_drawn = false; std::vector<AptDrawn> g_drawn; } // ==== mouse ====
void apt_record_drawn(bool on) { if (on) g_drawn.clear(); g_record_drawn = on; }
const std::vector<AptDrawn>& apt_drawn() { return g_drawn; }
void apt_move_drawn(std::size_t first, float scale, float move_x, float move_y) {
    for (std::size_t i = first; i < g_drawn.size(); ++i) {
        auto& b = g_drawn[i].box;
        b = {b[0] * scale + move_x, b[1] * scale + move_y, b[2] * scale + move_x, b[3] * scale + move_y};
    }
}
void set_apt_draw_trace(std::function<void(const AptDrawTraceItem&)> trace) { g_draw_trace = std::move(trace); }
AptHudPalette apt_hud_palette() { return hud_palette_state(); }
void set_apt_hud_palette(const AptHudPalette& palette) {
    AptHudPalette p = palette;
    if (p.text > 0xFFFFFF) p.text = 0xFFFFFF;
    if (p.glow > 0xFFFFFF) p.glow = 0xFFFFFF;
    for (auto& box : p.name_boxes) {
        if (box > 0xFFFFFF) box = 0xFFFFFF;
        if (box < AptHudPalette::box_transparent) box = -1;
    }
    p.glow_strength = std::clamp(p.glow_strength, 0, 10);
    hud_palette_state() = p;
    publish_palette(p);
}

namespace {
// ==== HUD Colours: theme movies ==== (user, 2026-12-06, screenshots of the Party Play HUD and the replay editor with the glow on Red:
// "some ui elements missing from recolor, mostly the online shi, replay editor ... also the hall of meat screen"). These movies draw
// their retail blue as artwork (bitmaps and fills), not font text or glow clips, so the text / glow rules never reached it: the
// leaderboard's frame and panel (mHolder / mBacker, 132D4A .. 92C0EB), the bail score's card (mThrasher_bg), the score-to-beat bars
// (mPrimary), the replay editor's button chips, bottom bar (mBottomLine 3B4E66) and playhead. Their artwork is the `theme` layer:
// ui.frag's blue-family swap in the glow colour (no `always`), so neutral and non-blue art (button pictures, the yellow turn marker,
// player and team colours) keeps its colours. The menus' panels are neutral greys and cream (the Options panel), so they are not here.
// User, 2026-12-08 (HUD Colours, the music display and "the media overlay"): the now-playing card (main/chyron: its navy panel and
// light-blue rim stayed blue; the EA logo is tan, and the Media Controls cover is host art drawn before any tint) and the LB quick
// menu with the Media Controls rows (hud2/hudphonelist: the same navy panel and rim).
constexpr std::string_view kThemeMovies[] = {
    "hud2/leaderboardhud.apt", "hud2/homscoring.apt", "hud2/dpo.apt", "hud2/hudabd.apt", "hud2/hudthrowmes.apt",
    "hud2/hudonlinevoting.apt", "hud2/hud_online_eventlog2.apt", "hud2/hudcountdown.apt", "challenge/spotfound.apt",
    "challenge/throwdownresults.apt", "partyplay/partyplay_start.apt", "online/friends.apt",
    "replay2/replay_editor2.apt", "replay2/replay_editor3.apt", "main/chyron.apt", "hud2/hudphonelist.apt",
};
bool theme_movie(std::string_view source) {
    for (const auto movie : kThemeMovies)
        if (source.ends_with(movie)) return true;
    return false;
}
} // namespace

void AptPlayer::render(std::vector<render::UiVertex>& vertices, std::vector<render::UiBatch>& batches) const {
    const AptHudPalette palette = hud_colours ? apt_hud_palette() : AptHudPalette{};
    const bool theme = palette.glow >= 0 && theme_movie(movie_->asset->source);
    const auto first = vertices.size();
    emit(*root_, AptMatrix{}, AptColourTransform{}, vertices, batches, palette, theme ? PaletteLayer::theme : PaletteLayer::authored);
    // ==== Movable HUD ==== a gameplay HUD movie's drawing goes where the layout puts its element (assets/hud_layout.hpp)
    if (hud_layout)
        if (const auto element = hud_element_for_movie(movie_->asset->source)) place_hud_vertices(*element, vertices, first);
}

void AptPlayer::emit(const AptInstance& inst, const AptMatrix& parent_matrix, const AptColourTransform& parent_colour,
                     std::vector<render::UiVertex>& vertices, std::vector<render::UiBatch>& batches,
                     const AptHudPalette& palette, PaletteLayer layer) const {
    if (!inst.visible_ || inst.clip_depth_ > 0) return;
    struct NoteDrawn { // ==== mouse ==== apt_record_drawn: where a named instance drew, on any way out of here
        const AptInstance& inst;
        const std::vector<render::UiVertex>& v;
        std::size_t first;
        ~NoteDrawn() {
            if (!g_record_drawn || inst.name_.empty() || v.size() <= first) return;
            std::array<float, 4> box{1e9f, 1e9f, -1e9f, -1e9f};
            std::optional<std::uint32_t> texture;
            for (auto i = first; i < v.size(); ++i) {
                if (v[i].colour[3] <= .02f) continue;
                if (!texture) texture = v[i].texture & ~render::ui_recolour_mask;
                box = {std::min(box[0], v[i].position[0]), std::min(box[1], v[i].position[1]), std::max(box[2], v[i].position[0]), std::max(box[3], v[i].position[1])};
            }
            if (box[0] > box[2]) return;
            std::string path = inst.name_;
            for (const auto* p = inst.parent_; p && p->parent_; p = p->parent_) path = p->name_ + "." + path;
            g_drawn.push_back({inst.movie_->asset->source, std::move(path), inst.frame_, box, texture.value_or(0)});
        }
    } note_drawn{inst, vertices, vertices.size()};
    // core_menu's category tabs and row icons are authored theme accents. Match their instance
    // paths so other icons (including controller prompts) keep their own palette.
    if (inst.parent_ && movie_->asset->source.ends_with("core_menu.apt")) {
        const auto& parent_name = inst.parent_->name_;
        const bool tab_icon = (inst.name_ == "mIconSelected" || inst.name_ == "mIconUnselected") &&
                              parent_name.starts_with("cat") && inst.parent_->parent_ == root_.get();
        // The row symbol is cut out of mIcon's tile. Core_menu places sprites 82 and 85
        // behind it to supply the unselected fill and selected glow seen through that cutout.
        const bool row_icon_layer = inst.name_ == "mIcon" ||
                                    (inst.name_.empty() && (inst.character_id_ == 82 || inst.character_id_ == 85));
        const bool row_icon = row_icon_layer && parent_name.starts_with("mSubcat") &&
                              inst.parent_->parent_ && inst.parent_->parent_->name_ == "mColumn";
        if (tab_icon || row_icon) layer = PaletteLayer::accent;
    }
    // The manual distance and other context metrics use the same backing shape in trickdisplay2.
    if (inst.character_id_ == 82 && inst.parent_ && inst.parent_->name_ == "dmo1_mc" &&
        inst.movie_->asset->source.ends_with("trickdisplay2.apt"))
        layer = PaletteLayer::accent;
    // The stance word (SWITCH / FAKIE, root.mcSwitch), the selector arrows (mArrowleft / mArrowright on every row that has options:
    // the Edit Style rows call the right one mArrowRight) and the slider's segments (mNotchHolder: Audio Settings, Edit Skater's Trucks
    // and Wheels) are authored bitmaps and solid fills, not font text, so the text swap never reached them. They sit beside the
    // multiplier badge and the rows' own glow, which use the glow swatch, so they take it too. Glow clips inside them (mGlow)
    // keep their own layer.
    if ((inst.name_ == "mcSwitch" && inst.parent_ == root_.get() && inst.movie_->asset->source.ends_with("trickdisplay2.apt")) ||
        same_name_nocase(inst.name_, "mArrowleft") || same_name_nocase(inst.name_, "mArrowright") || inst.name_ == "mNotchHolder")
        layer = PaletteLayer::accent;
    // A theme movie's colour-coded parts keep their colours: the leaderboard rows' team tint (tintBox) and the replay editor's camera
    // list (mEffects: Default / Follow / Tripod / Free cam, the colours of the timeline's camera bands, EditorScreen::custom_control).
    if (layer == PaletteLayer::theme && (inst.name_ == "tintBox" || inst.name_ == "mEffects")) layer = PaletteLayer::authored;

    const auto tint = [&](render::UiVertex& v, PaletteLayer text_or_effect) {
        if (text_or_effect == PaletteLayer::glow_effect)
            v.colour[3] *= static_cast<float>(palette.glow_strength) / 10.f;
        const bool use_glow_colour = text_or_effect != PaletteLayer::authored;
        if ((use_glow_colour ? palette.glow : palette.text) < 0) return;
        const auto flags = render::ui_recolour |
            (text_or_effect == PaletteLayer::theme ? render::ui_recolour_glow // blue art only: the hue swap without `always`
             : use_glow_colour ? render::ui_recolour_glow | render::ui_recolour_always : render::ui_recolour_text);
        if (v.texture != std::numeric_limits<std::uint32_t>::max()) v.texture |= flags;
        else render::recolour_ui_colour(v.colour, flags);
    };
    const bool is_root = &inst == root_.get();
    // The root has no placement; it moves only once a script sets it (HUD movies shift mScreen, their root, by
    // _global.Screen_EdgeOffset: 0 at 16:9, so 16:9 is unchanged).
    const AptMatrix m = is_root && !inst.script_matrix_ ? parent_matrix : concatenate(parent_matrix, inst.matrix_);
    AptColourTransform colour = is_root ? parent_colour : parent_colour.then(inst.colour_);
    // ==== online name colour ==== a host's colour over this instance and its subtree (colour_overrides): its RGB replaces the
    // transforms' (unless below 0), its alpha multiplies theirs (0: transparent, not drawn)
    const auto* const forced_before = forced_colour_;
    for (const auto& [target, rgba] : colour_overrides)
        if (target == &inst) forced_colour_ = &rgba;
    struct RestoreForced {
        const std::array<float, 4>*& slot;
        const std::array<float, 4>* value;
        ~RestoreForced() { slot = value; }
    } restore_forced{forced_colour_, forced_before};
    if (forced_colour_) {
        const auto& f = *forced_colour_;
        if (f[0] >= 0.f)
            for (std::size_t c = 0; c < 3; ++c) { colour.mul[c] = f[c]; colour.add[c] = 0.f; }
        colour.mul[3] *= f[3];
        colour.add[3] *= f[3];
    }
    if (colour.mul[3] <= 0.f && colour.add[3] <= 0.f) return;
    const float stage_w = static_cast<float>(std::max(1u, movie_->asset->width));
    const float stage_h = static_cast<float>(std::max(1u, movie_->asset->height));
    // Widescreen fix (set_apt_screen): off 16:9 the stage keeps its 720-line scale, centred, as in TU3's 4:3 mode.
    const float x_scale = render::frame_x_scale(apt_screen_extent);
    bool reframe = x_scale != 1.f;
    auto clip = [&](float x, float y, render::UiVertex& v) {
        const float sx = m.a * x + m.c * y + m.tx, sy = m.b * x + m.d * y + m.ty;
        v.position[0] = 2.f * sx / stage_w - 1.f;
        v.position[1] = 2.f * sy / stage_h - 1.f;
        if (reframe) v.position[0] *= x_scale;
    };
    auto shade = [&](const float rgba[4], render::UiVertex& v) {
        for (std::size_t k = 0; k < 4; ++k) v.colour[k] = std::clamp(rgba[k] * colour.mul[k] + colour.add[k], 0.f, 1.f);
    };
    const auto draw_image = [&](const AptTextureBinding& image, const AptInstance::Bounds& b, PaletteLayer image_layer) {
        if (b.empty) return;
        const float white[4] = {1.f, 1.f, 1.f, 1.f};
        const std::array<std::array<float, 4>, 6> quad{{{b.x0, b.y0, 0.f, 0.f}, {b.x1, b.y0, 1.f, 0.f}, {b.x1, b.y1, 1.f, 1.f},
                                                        {b.x0, b.y0, 0.f, 0.f}, {b.x1, b.y1, 1.f, 1.f}, {b.x0, b.y1, 0.f, 1.f}}};
        batches.push_back({static_cast<std::uint32_t>(vertices.size()), 6, false});
        for (const auto& q : quad) {
            render::UiVertex v;
            clip(q[0], q[1], v);
            v.uv[0] = q[2];
            v.uv[1] = q[3];
            shade(white, v);
            v.texture = image.slot;
            if (image_layer != PaletteLayer::authored) tint(v, image_layer);
            vertices.push_back(v);
        }
    };
    if (inst.image_override) { // a picture the host put there (a gamer picture, a photo): never the theme swap
        draw_image(*inst.image_override, inst.local_bounds(), layer == PaletteLayer::theme ? PaletteLayer::authored : layer);
        return;
    }
    const auto* c = inst.character();
    if (!c) return;
    if (c->kind == AptCharacter::Kind::shape || c->kind == AptCharacter::Kind::bitmap) {
        const auto* shape = inst.movie_->geometry ? inst.movie_->geometry->shape(static_cast<std::int32_t>(inst.character_id_)) : nullptr;
        if (!shape) return;
        if (host_ && host_->shape_override(inst, AptHost::CustomControlDraw{colour.mul[3], clip, vertices, batches})) return; // HOST art in a shape's place
        if (x_scale < 1.f) { // wider than 16:9: an untextured shape covering the whole stage (a dimmer) is widened to the whole image
            float x0 = stage_w, x1 = 0.f, y0 = stage_h, y1 = 0.f;
            bool solid = true;
            for (const auto& e : shape->elements) {
                if (e.kind == AptGeometryElement::Kind::line || e.positions.empty()) continue;
                solid = solid && e.kind == AptGeometryElement::Kind::solid;
                for (const auto& pt : e.positions) {
                    const float sx = m.a * pt.x + m.c * pt.y + m.tx, sy = m.b * pt.x + m.d * pt.y + m.ty;
                    x0 = std::min(x0, sx); x1 = std::max(x1, sx); y0 = std::min(y0, sy); y1 = std::max(y1, sy);
                }
            }
            if (solid && x0 <= .5f && x1 >= stage_w - .5f && y0 <= .5f && y1 >= stage_h - .5f)
                reframe = false; // stretched as on the original 16:9 frame: a flat fill does not distort
        }
        // ==== Custom Font ==== the HUD's pictures of words, drawn as text in the player's font (research/modding/CUSTOM_FONT.md).
        // TU3 draws these as bitmaps, so a font swap never reached them: trickdisplay2's multiplier x2 / x3 (textures 71 / 67; x1.5 is
        // a text field, x1 shows no number) and SWITCH / FAKIE stance word (27 / 30); hudcountdown's 3 / 2 / 1 / Go! and the other
        // languages' words; leaderboardhud's S.K.A.T.E. and 1-Up letter strips (one picture for each number of letters earned). The
        // text is laid out in the bitmap's own pixels (the art's measures in the table) and mapped to the shape through the inverse
        // of its texture matrix, so it sits, moves and fades where the art did. The S.K.A.T.E. / 1-Up intro's big stencil letters
        // (hudthrowmes, each cut into pieces) stay pictures.
        enum class PictureStyle { badge, stance, countdown, letters, hidden };
        struct PictureWord {
            std::u16string_view text;
            PictureStyle style;
            float left, right, top, baseline; // picture pixels: the box the line is centred in and fits, its capitals' top, baseline
            int lit;                          // letters: how many are lit (earned)
        };
        enum class PictureMovie { none, trick, countdown, leaderboard };
        PictureMovie picture_movie = PictureMovie::none;
        const auto fonts_now = custom_fonts();
        const AptFontBinding* word_font = nullptr;
        const AptFontBinding* word_halo = nullptr;
        // ==== HUD Style ==== Skate 2's / Skate 1's movies ("[Skate 2] data/fe/...") have their own texture ids: the table is Skate 3's
        if (fonts_now && fonts_now->body && !std::string_view(inst.movie_->asset->source).starts_with("[Skate ")) {
            const std::string_view source = inst.movie_->asset->source;
            const auto ends = [&](std::string_view tail) {
                if (source.size() < tail.size()) return false;
                for (std::size_t i = 0; i < tail.size(); ++i)
                    if (std::tolower(static_cast<unsigned char>(source[source.size() - tail.size() + i])) != tail[i]) return false;
                return true;
            };
            picture_movie = ends("trickdisplay2.apt") ? PictureMovie::trick
                            : ends("hudcountdown.apt") ? PictureMovie::countdown
                            : ends("leaderboardhud.apt") ? PictureMovie::leaderboard : PictureMovie::none;
            if (picture_movie != PictureMovie::none) {
                word_font = custom_font("Futura Std Medium", true);
                word_halo = custom_font("FuturaOuterGlow", true);
                if (!word_halo) word_halo = custom_font("Futura Shadow", true);
            }
        }
        const auto picture_word = [&](const AptGeometryElement& e) -> std::optional<PictureWord> {
            using S = PictureStyle;
            if (!word_font || e.kind == AptGeometryElement::Kind::solid) return std::nullopt;
            if (picture_movie == PictureMovie::trick) switch (e.texture_id) {
                // x2 / x3 (64 x 64): white digits 55 % of the picture high, their bottoms at 80 %, within 86 % of its width
                case 71: return PictureWord{u"x2", S::badge, 4.5f, 59.5f, 16.f, 51.2f, 0};
                case 67: return PictureWord{u"x3", S::badge, 4.5f, 59.5f, 16.f, 51.2f, 0};
                // the stance word (32 x 64): along the art's circle (draw_picture_word), capitals 10 px
                case 27: return PictureWord{u"SWITCH", S::stance, 0.f, 0.f, 0.f, 10.f, 0};
                case 30: return PictureWord{u"FAKIE", S::stance, 0.f, 0.f, 0.f, 10.f, 0};
                default: return std::nullopt;
                }
            if (picture_movie == PictureMovie::countdown) switch (e.texture_id) {
                // white, centred on the art's ink, as tall as its capitals (128 x 128; Partez 256 x 128, the ! after Los 32 x 128)
                case 1: return PictureWord{u"3", S::countdown, 1.f, 127.f, 10.f, 121.f, 0};
                case 3: return PictureWord{u"2", S::countdown, 2.f, 127.f, 10.f, 118.f, 0};
                case 5: return PictureWord{u"1", S::countdown, 1.f, 125.f, 12.f, 118.f, 0};
                case 7: return PictureWord{u"Go!", S::countdown, 1.f, 126.f, 33.f, 93.f, 0};
                case 9: return PictureWord{u"\u00A1Ya!", S::countdown, 1.f, 127.f, 33.f, 93.f, 0};
                case 11: return PictureWord{u"!", S::countdown, 1.f, 21.f, 27.f, 93.f, 0};
                case 12: return PictureWord{u"Los", S::countdown, 14.f, 127.f, 27.f, 93.f, 0};
                case 14: return PictureWord{u"Partez", S::countdown, 1.f, 234.f, 31.f, 95.f, 0};
                case 16: return PictureWord{u"Via!", S::countdown, 2.f, 127.f, 37.f, 92.f, 0};
                default: return std::nullopt;
                }
            if (picture_movie == PictureMovie::leaderboard) switch (e.texture_id) {
                // S.K.A.T.E. (64 x 32, the S's left edge an 8 x 32 sliver of its own beside it: 141 unearned, 144 earned, hidden
                // here, the line covers it) with 0 .. 5 letters earned, 1-Up (32 x 32) with 0 .. 3: capitals 19 px, edge to edge
                case 140: return PictureWord{u"SKATE", S::letters, -8.f, 64.f, 2.f, 21.f, 0};
                case 143: return PictureWord{u"SKATE", S::letters, -8.f, 64.f, 2.f, 21.f, 1};
                case 146: return PictureWord{u"SKATE", S::letters, -8.f, 64.f, 2.f, 21.f, 2};
                case 148: return PictureWord{u"SKATE", S::letters, -8.f, 64.f, 2.f, 21.f, 3};
                case 150: return PictureWord{u"SKATE", S::letters, -8.f, 64.f, 2.f, 21.f, 4};
                case 152: return PictureWord{u"SKATE", S::letters, -8.f, 64.f, 2.f, 21.f, 5};
                case 141:
                case 144: return PictureWord{u"", S::hidden, 0.f, 0.f, 0.f, 0.f, 0};
                case 155: return PictureWord{u"1UP", S::letters, 0.f, 32.f, 3.f, 21.f, 0};
                case 157: return PictureWord{u"1UP", S::letters, 0.f, 32.f, 3.f, 21.f, 1};
                case 159: return PictureWord{u"1UP", S::letters, 0.f, 32.f, 3.f, 21.f, 2};
                case 161: return PictureWord{u"1UP", S::letters, 0.f, 32.f, 3.f, 21.f, 3};
                default: return std::nullopt;
                }
            return std::nullopt;
        };
        const auto draw_picture_word = [&](const AptGeometryElement& e, const PictureWord& picture, const AptTextureBinding& art) {
            const std::u16string_view word = picture.text;
            // the bitmap's pixels -> the shape's coordinates
            const auto& t = e.texture_matrix;
            const float det = t.a * t.d - t.b * t.c;
            if (std::abs(det) < 1e-12f || !art.width || !art.height) return;
            const AptMatrix to_shape{t.d / det, -t.b / det, -t.c / det, t.a / det, (t.c * t.ty - t.d * t.tx) / det, (t.b * t.tx - t.a * t.ty) / det};
            const float aw = static_cast<float>(art.width), ah = static_cast<float>(art.height);
            const auto& metrics = word_font->metrics;
            const auto* capital = metrics.mapped_glyph(u'H');
            const float cap_units = capital && capital->height > 0.f ? capital->height : std::max(1.f, metrics.ascent * .7f);
            float advance = 0.f;
            for (const char16_t ch : word)
                if (const auto* g = metrics.mapped_glyph(static_cast<std::uint16_t>(ch))) advance += glyph_advance(metrics, *g);
            if (advance <= 0.f) return;
            const bool stance = picture.style == PictureStyle::stance;
            // the style's colours (the art's): x2 / x3 white with a blue glow (3073FF); the stance word light blue (C8E0E8) with a
            // dark outline (445A78); the countdown plain white; the letter strips beige when earned (BBAE8E), else dark blue-grey
            // (394554), outlined (0F1620). The stance word runs along the circle its art's letters follow (fitted to SWITCH:
            // centre (78, 34.2), radius 65.9 through the letters' middles, in its 32 x 64 pixels), reading up, tops outward.
            float s = (picture.baseline - picture.top) / cap_units;
            const float room = stance ? .9f * (ah - 8.f) : picture.right - picture.left;
            s = std::min(s, room / advance);
            const float cx = 78.f * aw / 32.f, cy = 34.2f * ah / 64.f, r_base = (65.9f - 5.f) * aw / 32.f;
            const float phi_mid = std::asin(std::clamp((.5f * ah - cy) / r_base, -1.f, 1.f));
            const float length = advance * s;
            const int halos = picture.style == PictureStyle::countdown ? 0 : picture.style == PictureStyle::letters ? 1 : 2;
            const std::uint32_t argb_halo = picture.style == PictureStyle::badge ? 0xFF3073FFu : stance ? 0xFF445A78u : 0xFF0F1620u;
            const auto argb_letter = [&](std::size_t index) -> std::uint32_t {
                switch (picture.style) {
                case PictureStyle::stance: return 0xFFC8E0E8u;
                case PictureStyle::letters: return static_cast<int>(index) < picture.lit ? 0xFFBBAE8Eu : 0xFF394554u;
                default: return 0xFFFFFFFFu;
                }
            };
            for (int pass = 0; pass <= halos; ++pass) { // the outline / glow (twice: as dense as the art's), then the letters
                const bool halo = pass < halos;
                const AptFontBinding* font = halo ? word_halo : word_font;
                if (!font) continue;
                if (g_draw_trace) {
                    const std::uint32_t argb = halo ? argb_halo : argb_letter(0);
                    const float rgba[4] = {channel(argb, 16), channel(argb, 8), channel(argb, 0), 1.f};
                    render::UiVertex probe; shade(rgba, probe);
                    std::string text;
                    for (const char16_t ch : word) text += ch < 128 ? static_cast<char>(ch) : '?';
                    g_draw_trace({&inst, true, halo, "Custom Font picture '" + text + "'", font->atlas.slot, {probe.colour[0], probe.colour[1], probe.colour[2], probe.colour[3]}});
                }
                const float fw = static_cast<float>(std::max(1u, font->atlas.width)), fh = static_cast<float>(std::max(1u, font->atlas.height));
                float pen = 0.f; // along the line, in picture pixels
                for (std::size_t index = 0; index < word.size(); ++index) {
                    const char16_t ch = word[index];
                    const auto* letter = metrics.mapped_glyph(static_cast<std::uint16_t>(ch));
                    const auto* g = font->metrics.mapped_glyph(static_cast<std::uint16_t>(ch));
                    if (!letter || !g) continue;
                    const std::uint32_t argb = halo ? argb_halo : argb_letter(index);
                    const float rgba[4] = {channel(argb, 16), channel(argb, 8), channel(argb, 0), 1.f};
                    // the glyph's box: across the line from its own middle (the letter's middle, so the padded halo stays centred)
                    const float middle = pen + (letter->x_offset + letter->width * .5f) * s;
                    const float lx0 = (g->x_offset - (letter->x_offset + letter->width * .5f)) * s, lx1 = lx0 + g->width * s;
                    const float ly0 = g->y_offset * s, ly1 = ly0 + g->height * s;
                    std::array<std::array<float, 2>, 4> corner{}; // top left, top right, bottom right, bottom left (picture pixels)
                    if (!stance) { // a straight line, centred in the picture's box, on its baseline
                        const float left = .5f * (picture.left + picture.right - length), base = picture.baseline;
                        const float x0 = left + middle + lx0, x1 = left + middle + lx1;
                        corner = {{{x0, base + ly0}, {x1, base + ly0}, {x1, base + ly1}, {x0, base + ly1}}};
                    } else {
                        const float along = middle - .5f * length;      // from the word's middle, up the circle
                        const float phi = phi_mid - along / r_base;
                        const float ox = cx - r_base * std::cos(phi), oy = cy + r_base * std::sin(phi);
                        const float tx = -std::sin(phi), ty = -std::cos(phi);   // reading direction (up)
                        const float nx = std::cos(phi), ny = -std::sin(phi);    // a glyph's down: in, to the circle's centre
                        const auto at = [&](float lx, float ly) { return std::array<float, 2>{ox + lx * tx + ly * nx, oy + lx * ty + ly * ny}; };
                        corner = {at(lx0, ly0), at(lx1, ly0), at(lx1, ly1), at(lx0, ly1)};
                    }
                    const float u0 = g->u / fw, u1 = (g->u + g->width) / fw, v0 = g->v / fh, v1 = (g->v + g->height) / fh;
                    const std::array<std::array<float, 4>, 6> quad{{{corner[0][0], corner[0][1], u0, v0}, {corner[1][0], corner[1][1], u1, v0},
                                                                    {corner[2][0], corner[2][1], u1, v1}, {corner[0][0], corner[0][1], u0, v0},
                                                                    {corner[2][0], corner[2][1], u1, v1}, {corner[3][0], corner[3][1], u0, v1}}};
                    batches.push_back({static_cast<std::uint32_t>(vertices.size()), 6, false});
                    for (const auto& q : quad) {
                        render::UiVertex v;
                        clip(to_shape.a * q[0] + to_shape.c * q[1] + to_shape.tx, to_shape.b * q[0] + to_shape.d * q[1] + to_shape.ty, v);
                        v.uv[0] = q[2];
                        v.uv[1] = q[3];
                        shade(rgba, v);
                        v.texture = font->atlas.slot;
                        const PaletteLayer quad_layer = halo && picture.style == PictureStyle::badge ? PaletteLayer::glow_effect : layer;
                        if (quad_layer != PaletteLayer::authored) tint(v, quad_layer);
                        vertices.push_back(v);
                    }
                    pen += glyph_advance(metrics, *letter) * s;
                }
            }
        };
        for (const auto& e : shape->elements) {
            if (e.kind == AptGeometryElement::Kind::line || e.positions.empty()) continue;
            const bool textured = e.kind != AptGeometryElement::Kind::solid;
            AptTextureBinding binding{};
            if (textured) {
                const auto slot = inst.movie_->texture_slots.find(e.texture_id);
                if (slot == inst.movie_->texture_slots.end()) continue;
                binding = slot->second;
            }
            if (const auto picture = picture_word(e)) {
                if (picture->style != PictureStyle::hidden) draw_picture_word(e, *picture, binding);
                continue;
            }
            if (g_draw_trace) {
                render::UiVertex probe; shade(e.colour, probe);
                g_draw_trace({&inst, false, layer == PaletteLayer::glow_effect, {}, textured ? binding.slot : std::numeric_limits<std::uint32_t>::max(), {probe.colour[0], probe.colour[1], probe.colour[2], probe.colour[3]}});
            }
            render::UiBatch batch{static_cast<std::uint32_t>(vertices.size()), 0, e.kind == AptGeometryElement::Kind::texture_wrapped};
            for (const auto& pt : e.positions) {
                render::UiVertex v;
                clip(pt.x, pt.y, v);
                const auto& t = e.texture_matrix;
                v.uv[0] = (t.a * pt.x + t.c * pt.y + t.tx) / static_cast<float>(std::max(1u, binding.width));
                v.uv[1] = (t.b * pt.x + t.d * pt.y + t.ty) / static_cast<float>(std::max(1u, binding.height));
                shade(e.colour, v);
                v.texture = textured ? binding.slot : std::numeric_limits<std::uint32_t>::max();
                if (layer != PaletteLayer::authored) tint(v, layer);
                vertices.push_back(v);
            }
            batch.vertex_count = static_cast<std::uint32_t>(vertices.size()) - batch.first_vertex;
            batches.push_back(batch);
        }
        return;
    }
    if (c->kind == AptCharacter::Kind::text) {
        const auto* primary_font = inst.font();
        if (!primary_font || inst.text_.empty()) return;
        const AptFontBinding* foreground=nullptr;
        // RECOVERED: TU3 825D6BE8..6C24 pairs Futura Shadow with
        // futuraheavy. 82CA2064..2108 draws black coverage first, then
        // the sharp foreground translated +1 in text X. The shadow atlas
        // alone is a blurred white silhouette, not the complete glyph.
        // (==== Custom Font ==== a family by name as AptInstance::font finds it: the player's font first, so the pairing and the glow
        // test below hold for its bindings too)
        const bool hud_movie = custom_fonts() && hud_text_movie(inst.movie_->asset->source);
        const auto named = [&](std::string_view name) -> const AptFontBinding* {
            if (const auto* custom = custom_font(name, hud_movie)) return custom;
            const auto it = inst.movie_->fonts.find(std::string(name));
            return it == inst.movie_->fonts.end() ? nullptr : &it->second;
        };
        const auto* shadow = named("Futura Shadow");
        if(shadow&&primary_font==shadow) foreground=named("Futura Std Medium");
        const auto* inner_glow = named("Futura Glow");
        const auto* outer_glow = named("FuturaOuterGlow");
        for(unsigned pass=0;pass<(foreground?2u:1u);++pass){
        const auto* font=pass==0?primary_font:foreground;
        const bool shadow_pass=foreground&&pass==0;
        const bool glow_text = (inner_glow && font == inner_glow) || (outer_glow && font == outer_glow);
        const auto& field = c->text;
        const auto formatted = format_apt_button_text(inst.text_);
        const float height=inst.font_size_?*inst.font_size_:field.height;
        const float scale=font->native_layout?height*font->native_layout->scale_x:height/em_pixels(font->metrics);
        const float scale_y=font->native_layout?height*font->native_layout->scale_y:scale;
        const float offset_x=font->native_layout?font->native_layout->offset_x*scale:0.f;
        const float offset_y=font->native_layout?font->native_layout->offset_y*scale_y:0.f;
        const std::uint32_t argb = inst.text_colour_ ? (0xff000000u | *inst.text_colour_) : field.colour;
        const float rgba[4] = {shadow_pass?0.f:channel(argb, 16), shadow_pass?0.f:channel(argb, 8), shadow_pass?0.f:channel(argb, 0), channel(argb, 24)};
        if (g_draw_trace) {
            std::string family;
            for (const auto& [name, binding] : inst.movie_->fonts) if (&binding == font) family = name;
            render::UiVertex probe; shade(rgba, probe);
            g_draw_trace({&inst, true, glow_text, family + (shadow_pass ? " (shadow pass)" : ""), font->atlas.slot, {probe.colour[0], probe.colour[1], probe.colour[2], probe.colour[3]}});
        }
        const float left = field.bounds.left + text_gutter + offset_x + (pass?1.f:0.f);
        const float wrap_width = field.bounds.right - field.bounds.left - 2.f * text_gutter;
        const auto lines = inst.text_lines();
        auto advance_of = [&](const std::u16string& s) {
            float w = 0.f;
            for (char16_t ch : s) {
                if (formatted.images.contains(ch)) w += 48.f * scale - 2.f;
                else if (const auto* g = font->metrics.mapped_glyph(static_cast<std::uint16_t>(ch))) w += glyph_advance(font->metrics, *g) * scale;
            }
            return w;
        };
        const float field_width = (inst.auto_size_!="none" && !inst.multiline()) ? advance_of(formatted.text) : wrap_width;
        // RECOVERED (82CA2118): TU3 draws every laid-out line at top + line x LineHeight; the field height clips nothing (a
        // one-line-high challenge_info description shows all of its lines, the movie moves the next section down by maxscroll).
        const auto first_line=static_cast<std::size_t>(inst.text_scroll()-1);
        for (std::size_t li = first_line; li < lines.size(); ++li) {
            const float extent = advance_of(lines[li]);
            float pen = left;
            if (inst.text_alignment() == 1) pen += field_width - extent;
            else if (inst.text_alignment() == 2) pen += (field_width - extent) * .5f;
            const float baseline = field.bounds.top + text_gutter + offset_y + (font->metrics.ascent + static_cast<float>(li-first_line) * font->metrics.line_height) * scale_y;
            for (char16_t ch : lines[li]) {
                if (const auto icon = formatted.images.find(ch); icon != formatted.images.end()) {
                    const auto* image = host_ ? host_->image_texture(icon->second) : nullptr;
                    if (image&&!shadow_pass) {
                        // TU3 cFont 82808388/82808708 -> 82808E58: texture * .8,
                        // centred on a 48px cell, offsets -4/-3. This quad is
                        // transformed by the text field just like the native font matrix.
                        const float w = static_cast<float>(image->width) * .8f;
                        const float h = static_cast<float>(image->height) * .8f;
                        const float x0 = pen - ((w - 48.f) * .5f + 4.f);
                        const float y0 = field.bounds.top + text_gutter + static_cast<float>(li-first_line) * font->metrics.line_height * scale - ((h - 48.f) * .5f + 3.f);
                        const std::array<std::array<float, 4>, 6> quad{{{x0,y0,0,0},{x0+w,y0,1,0},{x0+w,y0+h,1,1},{x0,y0,0,0},{x0+w,y0+h,1,1},{x0,y0+h,0,1}}};
                        batches.push_back({static_cast<std::uint32_t>(vertices.size()), 6, false});
                        const float white[4] = {1,1,1,1};
                        for (const auto& q : quad) { render::UiVertex v; clip(q[0],q[1],v); v.uv[0]=q[2];v.uv[1]=q[3];shade(white,v);v.texture=image->slot;vertices.push_back(v); }
                    }
                    pen += 48.f * scale - 2.f;
                    continue;
                }
                const auto* g = font->metrics.mapped_glyph(static_cast<std::uint16_t>(ch));
                if (!g) continue;
                const float x0 = pen + g->x_offset * scale;
                float y0 = baseline + g->y_offset * scale_y;
                const float x1 = x0 + g->width * scale;
                float y1 = y0 + g->height * scale_y;
                const float aw = static_cast<float>(std::max(1u, font->atlas.width)), ah = static_cast<float>(std::max(1u, font->atlas.height));
                const float u0 = g->u / aw, u1 = (g->u + g->width) / aw;
                const float v0 = g->v / ah, v1 = (g->v + g->height) / ah;
                const std::array<std::array<float, 4>, 6> quad{{{x0, y0, u0, v0}, {x1, y0, u1, v0}, {x1, y1, u1, v1},
                                                                {x0, y0, u0, v0}, {x1, y1, u1, v1}, {x0, y1, u0, v1}}};
                render::UiBatch batch{static_cast<std::uint32_t>(vertices.size()), 6, false};
                for (const auto& q : quad) {
                    render::UiVertex v;
                    clip(q[0], q[1], v);
                    v.uv[0] = q[2];
                    v.uv[1] = q[3];
                    shade(rgba, v);
                    v.texture = font->atlas.slot;
                    if (!shadow_pass) tint(v, glow_text ? PaletteLayer::glow_effect : layer == PaletteLayer::theme ? PaletteLayer::authored : layer);
                    vertices.push_back(v);
                }
                batches.push_back(batch);
                pen += glyph_advance(font->metrics, *g) * scale;
            }
        }
        } // secondary foreground pass
        return;
    }
    // Native render components: clips tagged with `_type` (set by their construct events) are
    // drawn by the FE render manager instead of their placeholder FillQuad (component hashes
    // registered at 0x825BB850, dispatched at 0x825BC364..). ImageRenderComponent draws the image
    // bound to the index in its name (sub_825C9888); CustomButton draws "button_%s.Texture"
    // (INFERRED: %s is the owning Button Item's mButtonImage). The others (MapRenderComponent,
    // MiniMap, Picture, Swatch, ...) draw native content that is not ported, so nothing.
    if (inst.script) {
        const auto type = inst.script->props.find("_type");
        if (type != inst.script->props.end() && type->second.kind == AptValue::Kind::string) {
            const auto& kind = type->second.text;
            std::string key;
            // SwatchRenderComponent (swatch_renderer.apt): the host binds a one-colour texture to its index (SwatchRenderer_SetColour)
            if (kind == "ImageRenderComponent" || kind == "SwatchRenderComponent") key = inst.name_;
            else if (kind == "CustomButton") {
                for (const AptInstance* at = inst.parent_; at && key.empty(); at = at->parent_)
                    if (at->script)
                        if (auto b = at->script->props.find("mButtonImage"); b != at->script->props.end() && !b->second.is_undefined())
                            key = "button_" + b->second.to_string() + ".Texture";
            }
            const AptTextureBinding* image = host_ && !key.empty() ? host_->image_texture(key) : nullptr;
            if (image) {
                auto b = inst.local_bounds();
                if (b.empty) return;
                // RECOVERED scalar quad construction in TU3 RenderButton825DF618:
                // half texture dimensions, offset by half(width/height -48).
                // This yields (-24,-24)..(texture_width-24,texture_height-24).
                if(kind=="CustomButton"){b.x0=b.y0=-24.f;b.x1=static_cast<float>(image->width)-24.f;b.y1=static_cast<float>(image->height)-24.f;}
                draw_image(*image, b, PaletteLayer::authored);
            }
            if (kind == "MapRenderComponent" && host_) { // the icon group at the clip's stage origin, unscaled (8268D960)
                const float white[4] = {1.f, 1.f, 1.f, 1.f};
                const auto stage = [&](float sx, float sy, render::UiVertex& v) {
                    v.position[0] = 2.f * sx / stage_w - 1.f;
                    v.position[1] = 2.f * sy / stage_h - 1.f;
                    if (reframe) v.position[0] *= x_scale;
                };
                for (const auto& icon : host_->map_icons(m.tx, m.ty)) {
                    if (!icon.texture) continue;
                    const float h = icon.size * .5f, x0 = icon.x - h, y0 = icon.y - h, x1 = icon.x + h, y1 = icon.y + h;
                    const std::array<std::array<float, 4>, 6> quad{{{x0, y0, 0.f, 0.f}, {x1, y0, 1.f, 0.f}, {x1, y1, 1.f, 1.f},
                                                                    {x0, y0, 0.f, 0.f}, {x1, y1, 1.f, 1.f}, {x0, y1, 0.f, 1.f}}};
                    batches.push_back({static_cast<std::uint32_t>(vertices.size()), 6, false});
                    for (const auto& q : quad) {
                        render::UiVertex v;
                        stage(q[0], q[1], v);
                        v.uv[0] = q[2];
                        v.uv[1] = q[3];
                        shade(white, v);
                        v.texture = icon.texture->slot;
                        vertices.push_back(v);
                    }
                }
            }
            if ((kind == "FungShui" || kind == "FungShuiDynamic") && host_) { // 0x825119C8 RECOVERED (remaining.md 2.1)
                if (const auto bar = host_->feng_shui_bar(kind == "FungShuiDynamic")) {
                    auto b = inst.local_bounds();
                    if (!b.empty) {
                        const float w = b.x1 - b.x0;
                        // fill (0, 1, 1) terrain / (0, 1, 0) smackables, lanes 0..2 -> (1, 1, 0) at >= 0.75, (1, 0, 0) at >= 0.9; the extension
                        // is the same colour at alpha 0.4 from A*w to (A+B)*w; no clamping (lane order RGBA INFERRED)
                        float fill[4] = {0.f, 1.f, kind == "FungShui" ? 1.f : 0.f, 1.f};
                        float extension[4] = {fill[0], fill[1], fill[2], 0.4f};
                        if ((*bar)[0] >= 0.9f) { fill[0] = 1.f; fill[1] = 0.f; fill[2] = 0.f; }
                        else if ((*bar)[0] >= 0.75f) { fill[0] = 1.f; fill[1] = 1.f; fill[2] = 0.f; }
                        const auto quad = [&](float x0, float x1, const float rgba[4]) {
                            const std::array<std::array<float, 2>, 6> q{{{x0, b.y0}, {x1, b.y0}, {x1, b.y1}, {x0, b.y0}, {x1, b.y1}, {x0, b.y1}}};
                            batches.push_back({static_cast<std::uint32_t>(vertices.size()), 6, false});
                            for (const auto& p : q) {
                                render::UiVertex v;
                                clip(p[0], p[1], v);
                                shade(rgba, v);
                                v.texture = std::numeric_limits<std::uint32_t>::max();
                                vertices.push_back(v);
                            }
                        };
                        if ((*bar)[0] > 0.f) quad(b.x0, b.x0 + (*bar)[0] * w, fill);
                        if ((*bar)[1] > 0.f) quad(b.x0 + (*bar)[0] * w, b.x0 + ((*bar)[0] + (*bar)[1]) * w, extension);
                    }
                }
                return;
            }
            if (host_ && host_->custom_control(kind, AptHost::CustomControlDraw{colour.mul[3], clip, vertices, batches})) return;
            if (kind.ends_with("Component") || kind == "CustomButton") return;
        }
    }
    // The trick HUD's multiplier movie also contains its face and timer artwork. They share the halo's
    // swatch and retain their alpha. Glow strength only applies to its two dedicated glow clips.
    const bool multiplier = inst.parent_ == root_.get() && inst.name_ == "multiplier_mc" &&
                            inst.movie_->asset->source.ends_with("trickdisplay2.apt");
    if (multiplier) layer = PaletteLayer::accent;
    if (inst.movie_->export_name(inst.character_id_) == "glow") layer = PaletteLayer::glow_effect;
    for (const auto& [depth, child] : inst.children_) {
        const bool multiplier_halo = multiplier && (child->name_ == "mBlueGlow" || child->name_ == "mGlow");
        emit(*child, m, colour, vertices, batches, palette, multiplier_halo ? PaletteLayer::glow_effect : layer);
    }
}

} // namespace skate3::assets
