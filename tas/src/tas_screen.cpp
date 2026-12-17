// SPDX-License-Identifier: GPL-3.0-only
// ==== TAS ==== tas_screen.hpp: the status bar and the graph editor (HOST, Community Edition).
#include "skate3/tas/tas_screen.hpp"

#include "skate3/assets/apt_renderer.hpp"
#include "skate3/io/long_path.hpp"
#include "skate3/tas/input_clip.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <iostream>
#include <iterator>
#include <cstdlib>
#include <sstream>

namespace skate3::tas {
namespace {

// the Advanced Editor's colours (replay/studio theme.hpp)
using ui::Colour;
constexpr Colour kPanel{.055f, .066f, .078f, .93f};
constexpr Colour kPanelDark{.035f, .043f, .05f, .95f};
constexpr Colour kLane{.085f, .1f, .115f, .9f};
constexpr Colour kLaneAlt{.07f, .083f, .096f, .9f};
constexpr Colour kEdge{.17f, .2f, .23f, 1.f};
constexpr Colour kButton{.14f, .165f, .18f, 1.f};
constexpr Colour kButtonHot{.2f, .235f, .255f, 1.f};
constexpr Colour kButtonDown{.25f, .29f, .31f, 1.f};
constexpr Colour kText{.93f, .94f, .95f, 1.f};
constexpr Colour kTextDim{.6f, .64f, .68f, 1.f};
constexpr Colour kTextFaint{.4f, .44f, .48f, 1.f};
constexpr Colour kAccent{1.f, .455f, 0.f, 1.f};
constexpr Colour kAccentText{.063f, .075f, .082f, 1.f};
constexpr Colour kPlayhead{1.f, .52f, .1f, 1.f};
constexpr Colour kGood{.45f, .85f, .58f, 1.f};
constexpr Colour kWarning{.94f, .55f, .4f, 1.f};
constexpr Colour kRecord{.95f, .25f, .25f, 1.f};
constexpr Colour kCurve{.35f, .72f, 1.f, 1.f};
constexpr Colour kTrigger{.75f, .55f, 1.f, 1.f};
constexpr Colour kButtonOn{1.f, .6f, .2f, 1.f};
constexpr Colour kMarker{.45f, .85f, .95f, 1.f};
constexpr float kText1 = 15.f, kSmall = 12.5f;

// XInput button bits
constexpr std::uint16_t kUp = 0x0001, kDown = 0x0002, kLeft = 0x0004, kRight = 0x0008, kStart = 0x0010, kBack = 0x0020, kLs = 0x0040, kRs = 0x0080,
                        kLb = 0x0100, kRb = 0x0200, kA = 0x1000, kB = 0x2000, kX = 0x4000, kY = 0x8000;

struct Lane { const char* name; std::uint32_t channel; std::uint16_t button; float height; };
constexpr std::array<Lane, 20> kLanes{{
    {"LX", S3TAS_CH_LX, 0, 30.f}, {"LY", S3TAS_CH_LY, 0, 30.f}, {"RX", S3TAS_CH_RX, 0, 30.f}, {"RY", S3TAS_CH_RY, 0, 30.f},
    {"LT", S3TAS_CH_LT, 0, 20.f}, {"RT", S3TAS_CH_RT, 0, 20.f},
    {"A", S3TAS_CH_BUTTONS, kA, 8.f}, {"B", S3TAS_CH_BUTTONS, kB, 8.f}, {"X", S3TAS_CH_BUTTONS, kX, 8.f}, {"Y", S3TAS_CH_BUTTONS, kY, 8.f},
    {"LB", S3TAS_CH_BUTTONS, kLb, 8.f}, {"RB", S3TAS_CH_BUTTONS, kRb, 8.f}, {"LS", S3TAS_CH_BUTTONS, kLs, 8.f}, {"RS", S3TAS_CH_BUTTONS, kRs, 8.f},
    {"Back", S3TAS_CH_BUTTONS, kBack, 8.f}, {"Start", S3TAS_CH_BUTTONS, kStart, 8.f}, {"Up", S3TAS_CH_BUTTONS, kUp, 8.f},
    {"Down", S3TAS_CH_BUTTONS, kDown, 8.f}, {"Left", S3TAS_CH_BUTTONS, kLeft, 8.f}, {"Right", S3TAS_CH_BUTTONS, kRight, 8.f}}};
constexpr int kButtonLane0 = 6;

bool is_axis(const Lane& l) { return l.channel != S3TAS_CH_BUTTONS; }
bool is_trigger(const Lane& l) { return l.channel == S3TAS_CH_LT || l.channel == S3TAS_CH_RT; }
std::int32_t value_of(const S3TasPad& p, std::uint32_t ch) {
    switch (ch) {
    case S3TAS_CH_LX: return p.lx;
    case S3TAS_CH_LY: return p.ly;
    case S3TAS_CH_RX: return p.rx;
    case S3TAS_CH_RY: return p.ry;
    case S3TAS_CH_LT: return p.left_trigger;
    case S3TAS_CH_RT: return p.right_trigger;
    default: return 0;
    }
}
void set_value(S3TasPad& p, std::uint32_t ch, std::int32_t v) {
    switch (ch) {
    case S3TAS_CH_LX: p.lx = static_cast<std::int16_t>(std::clamp(v, -32768, 32767)); break;
    case S3TAS_CH_LY: p.ly = static_cast<std::int16_t>(std::clamp(v, -32768, 32767)); break;
    case S3TAS_CH_RX: p.rx = static_cast<std::int16_t>(std::clamp(v, -32768, 32767)); break;
    case S3TAS_CH_RY: p.ry = static_cast<std::int16_t>(std::clamp(v, -32768, 32767)); break;
    case S3TAS_CH_LT: p.left_trigger = static_cast<std::uint8_t>(std::clamp(v, 0, 255)); break;
    case S3TAS_CH_RT: p.right_trigger = static_cast<std::uint8_t>(std::clamp(v, 0, 255)); break;
    default: break;
    }
}
std::string ticks_text(std::uint64_t t) {
    char b[48];
    std::snprintf(b, sizeof b, "%llu (%llu:%02llu.%02llu)", static_cast<unsigned long long>(t), static_cast<unsigned long long>(t / 3600),
                  static_cast<unsigned long long>((t / 60) % 60), static_cast<unsigned long long>((t % 60) * 100 / 60));
    return b;
}
std::string value_text(const Lane& l, std::int32_t v) {
    char b[32];
    if (is_trigger(l)) std::snprintf(b, sizeof b, "%d", v);
    else std::snprintf(b, sizeof b, "%+.3f (%d)", static_cast<double>(v) / 32767.0, v);
    return b;
}
int vk_of(std::string name) {
    for (auto& c : name) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if (name.size() == 1 && ((name[0] >= 'A' && name[0] <= 'Z') || (name[0] >= '0' && name[0] <= '9'))) return name[0];
    static const std::pair<const char*, int> names[] = {{"SPACE", VK_SPACE}, {"LEFT", VK_LEFT}, {"RIGHT", VK_RIGHT}, {"UP", VK_UP}, {"DOWN", VK_DOWN},
                                                        {"HOME", VK_HOME}, {"END", VK_END}, {"DELETE", VK_DELETE}, {"ESC", VK_ESCAPE},
                                                        {"ENTER", VK_RETURN}, {"TAB", VK_TAB}, {"MINUS", VK_OEM_MINUS}, {"PLUS", VK_OEM_PLUS},
                                                        {"F4", VK_F4}, {"F7", VK_F7}, {"F11", VK_F11}, {"INSERT", VK_INSERT},
                                                        {"PGUP", VK_PRIOR}, {"PGDN", VK_NEXT}, {"LBRACKET", VK_OEM_4}, {"RBRACKET", VK_OEM_6}};
    for (const auto& [n, vk] : names) if (name == n) return vk;
    return 0;
}
std::vector<float> numbers(const std::string& s) {
    std::vector<float> out;
    std::istringstream in(s);
    std::string part;
    while (std::getline(in, part, ',')) try { out.push_back(std::stof(part)); } catch (const std::exception&) { out.push_back(0.f); }
    return out;
}
std::string utf8_of(const std::filesystem::path& p) {
    const auto u = p.filename().u8string();
    return std::string(u.begin(), u.end());
}
// rows with only these channels / buttons kept (the rest neutral): what a partial selection's inputs are on their own
std::vector<S3TasPad> only_channels(std::vector<S3TasPad> rows, std::uint32_t channels, std::uint16_t buttons) {
    for (auto& r : rows) {
        for (const std::uint32_t ch : {S3TAS_CH_LX, S3TAS_CH_LY, S3TAS_CH_RX, S3TAS_CH_RY, S3TAS_CH_LT, S3TAS_CH_RT})
            if (!(channels & ch)) set_value(r, ch, 0);
        r.buttons = (channels & S3TAS_CH_BUTTONS) ? static_cast<std::uint16_t>(r.buttons & buttons) : std::uint16_t{0};
        if (channels != S3TAS_CH_ALL) r.flags = 0;
    }
    return rows;
}
// the box a popup is drawn in: centred in the part of the canvas that is shown (all of it, or the popped-out window's band)
ui::Rect centred(const ui::Rect& shown, float w, float h) {
    return {shown.x + (shown.w - w) * .5f, shown.y + std::max(4.f, (shown.h - h) * .5f), w, std::min(h, shown.h - 8.f)};
}

} // namespace

// ------------------------------------------------------------------ state
void TasScreen::set_session(Session* session, std::filesystem::path file) {
    session_ = session;
    file_ = std::move(file);
    rows_.clear();
    rows_from_ = 0;
    sel_from_.reset();
    sel_to_.reset();
    drag_ = Drag::none;
    view_.reset();
    view_playing_ = false;
    pending_.reset();
    if (session_) info_ = session_->info();
    fit_view();
}

void TasScreen::open() {
    open_ = true;
    popup_ = session_ ? Popup::none : Popup::start;
    drag_ = Drag::none;
    active_ = 0;
    if (session_) act(S3TAS_ACT_PAUSE);
}

void TasScreen::close() {
    open_ = false;
    popup_ = Popup::none;
    drag_ = Drag::none;
}

void TasScreen::message(std::string text, double seconds) {
    if (text.empty()) return;
    std::cout << "TAS " << text << '\n';
    message_ = std::move(text);
    message_until_ = clock_ + seconds;
}

bool TasScreen::act(std::uint32_t action, std::int64_t arg) {
    return session_ && session_->api().action(session_->handle(), action, arg) != 0;
}

// ------------------------------------------------------------------ scrubbing (the kept pictures, view_)
bool TasScreen::can_view(std::uint64_t tick) const { return session_ && tick < info_.tick && links.has_view && links.has_view(tick); }

// A tick behind the game with its picture kept: shown at once, the game holds where it is (no load). Otherwise the core's seek: on from
// here (ahead), or the run again from its start and unseen to the tick (behind, never shown or with inputs changed since).
bool TasScreen::go_to(std::uint64_t tick) {
    view_playing_ = false;
    pending_.reset();
    if (can_view(tick)) {
        if (!info_.paused) act(S3TAS_ACT_PAUSE);
        view_ = tick;
        return true;
    }
    seek_from_view_ = view_; // (its picture is held while the seek runs)
    view_.reset();
    act(S3TAS_ACT_SEEK, static_cast<std::int64_t>(tick));
    if (tick < info_.tick) message("Going back to tick " + std::to_string(tick) + " (inputs changed since it was shown: the run starts again)");
    return false;
}

// Play / pause. Viewing a tick behind the game: its pictures play on to the game's tick and the game goes on from there. With inputs
// changed behind the game the pictures are not that run any more: the game goes back to the viewed tick (a load) and plays from it.
void TasScreen::play_pause() {
    if (!view_) { act(S3TAS_ACT_TOGGLE_PAUSE); return; }
    if (view_playing_) { view_playing_ = false; return; }
    if (info_.stale_from == S3TAS_NONE) { view_playing_ = true; view_clock_ = 0.0; return; }
    // (not SEEK + RESUME at once: the core's RESUME with changed inputs runs them again to the GAME's tick, not to the viewed one; the
    // user, 2026-12-03: "it seems to get hung up ... after changing anything and rerunning i think its not getting the steps properly")
    const auto t = *view_;
    seek_from_view_ = view_;
    view_.reset();
    act(S3TAS_ACT_SEEK, static_cast<std::int64_t>(t));
    pending_ = Pending{t, S3TAS_ACT_RESUME};
}

// One tick on: through the kept pictures while viewing (the game's tick ends the viewing), else the game's frame advance.
void TasScreen::step() {
    if (!view_) { act(S3TAS_ACT_FRAME_ADVANCE, 1); return; }
    view_playing_ = false;
    const auto next = *view_ + 1;
    if (next >= info_.tick) { view_.reset(); return; }
    if (links.has_view && links.has_view(next)) { view_ = next; return; }
    seek_from_view_ = view_;
    view_.reset();
    act(S3TAS_ACT_SEEK, static_cast<std::int64_t>(next));
}

// Record on / off. From a viewed tick the game goes there first (a load), then records from it.
void TasScreen::record() {
    if (!view_) { act(S3TAS_ACT_TOGGLE_RECORD); return; }
    const auto t = *view_;
    seek_from_view_ = view_;
    view_.reset();
    view_playing_ = false;
    act(S3TAS_ACT_SEEK, static_cast<std::int64_t>(t));
    pending_ = Pending{t, S3TAS_ACT_RECORD};
    message("Going to tick " + std::to_string(t) + " to record from it");
}

// Export: the take as a demo; with ticks selected, trimmed to them (the demo shows only those: the ticks before run unseen when it
// plays, the ones after are left out).
void TasScreen::export_take() {
    if (!links.export_demo) return;
    std::optional<std::pair<std::uint64_t, std::uint64_t>> clip;
    if (sel_from_ && sel_to_ && *sel_to_ > *sel_from_) clip = std::make_pair(*sel_from_, std::min<std::uint64_t>(*sel_to_, info_.length));
    const auto why = links.export_demo(links.demos_dir, clip);
    if (!why.empty()) message(why);
    else if (clip) message("Exported ticks " + std::to_string(clip->first) + " to " + std::to_string(clip->second) + " as a demo (in the demos folder)");
    else message("Exported the take as a demo (in the demos folder)");
}

// Trim: the take ends at the playhead (the ticks after it are dropped; Ctrl+Z brings them back).
void TasScreen::trim() {
    if (!session_) return;
    const auto at = here();
    if (at >= info_.length) { message("Nothing after tick " + std::to_string(at) + " to trim"); return; }
    S3TasEdit e{};
    e.op = S3TAS_EDIT_TRUNCATE;
    e.from = at;
    if (edit(e)) message("Trimmed: the take ends at tick " + std::to_string(at) + " (Ctrl+Z brings it back)");
}

void TasScreen::run_view(double seconds) {
    if (!view_ || !view_playing_) return;
    view_clock_ += seconds * 60.0 * std::max(info_.speed, 0.01);
    while (view_ && view_clock_ >= 1.0) {
        view_clock_ -= 1.0;
        const auto next = *view_ + 1;
        if (next >= info_.tick) { view_.reset(); view_playing_ = false; act(S3TAS_ACT_RESUME); return; } // the game's tick: it goes on
        if (links.has_view && !links.has_view(next)) { // inputs changed ahead (an edit meanwhile): the game goes there for real
            seek_from_view_ = view_;
            view_.reset();
            view_playing_ = false;
            act(S3TAS_ACT_SEEK, static_cast<std::int64_t>(next));
            pending_ = Pending{next, S3TAS_ACT_RESUME};
            return;
        }
        view_ = next;
    }
}

bool TasScreen::edit(S3TasEdit e) {
    if (!session_) return false;
    std::uint64_t first = S3TAS_NONE;
    const bool ok = session_->api().edit(session_->handle(), &e, &first) != 0;
    if (ok && first != S3TAS_NONE) std::cout << "TAS edit " << e.op << " from tick " << first << '\n';
    return ok;
}

void TasScreen::undo(bool redo) {
    if (!session_) return;
    std::uint64_t first = S3TAS_NONE;
    if (redo ? session_->api().redo(session_->handle(), &first) : session_->api().undo(session_->handle(), &first)) message(redo ? "Redone" : "Undone", 1.5);
}

std::string TasScreen::save(bool as_new) {
    if (!session_) return "no TAS run";
    auto path = file_;
    if (path.empty() || as_new) {
        const auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        std::tm tm{};
        localtime_s(&tm, &now);
        char stamp[32];
        std::strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", &tm);
        std::string name = info_.name;
        for (auto& c : name) if (!std::isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_') c = '-';
        if (name.empty()) name = "tas";
        path = links.runs_dir / (name + "-" + stamp + ".s3tas");
        for (int n = 2; skate3::io::exists(path) && n < 100; ++n) path = links.runs_dir / (name + "-" + stamp + "-" + std::to_string(n) + ".s3tas");
    }
    const auto bytes = session_->save();
    if (bytes.empty()) return "the TAS core gave nothing to save";
    std::error_code ec;
    skate3::io::create_directories(path.parent_path(), ec);
    auto part = path;
    part += ".part";
    {
        skate3::io::ofstream out(part, std::ios::binary | std::ios::trunc);
        if (!out) return "cannot write " + path.string();
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!out) return "cannot write " + path.string();
    }
    skate3::io::rename(part, path, ec);
    if (ec) return "cannot write " + path.string() + ": " + ec.message();
    file_ = path;
    std::cout << "TAS saved " << path.string() << " (" << bytes.size() << " bytes)\n";
    message("Saved " + utf8_of(path));
    return "";
}

void TasScreen::open_list() {
    list_.clear();
    std::error_code ec;
    std::vector<std::pair<std::filesystem::file_time_type, std::filesystem::path>> found;
    for (std::filesystem::directory_iterator it(links.runs_dir, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code fe;
        if (it->is_regular_file(fe) && it->path().extension() == ".s3tas") found.emplace_back(it->last_write_time(fe), it->path());
    }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (const auto& f : found) list_.push_back(f.second);
    popup_ = Popup::open_list;
}

void TasScreen::set_script(std::string script) {
    script_.clear();
    std::istringstream in(script);
    std::string item;
    while (std::getline(in, item, ';')) {
        const auto colon = item.find(':');
        if (colon == std::string::npos) continue;
        try { script_.push_back({std::stoull(item.substr(0, colon)), item.substr(colon + 1)}); } catch (const std::exception&) {}
    }
}

void TasScreen::apply_script(ui::Input& in) {
    const auto f = ++script_frame_;
    const auto press = [&](int vk) { if (vk > 0 && vk < 256) { in.down[static_cast<std::size_t>(vk)] = true; in.pressed[static_cast<std::size_t>(vk)] = true; } };
    for (const auto& e : script_) {
        if (e.frame != f) continue;
        std::cout << "TAS_INPUT " << f << ' ' << e.command << '\n';
        const auto eq = e.command.find('=');
        const std::string what = e.command.substr(0, eq), arg = eq == std::string::npos ? std::string() : e.command.substr(eq + 1);
        if (what == "key") {
            std::string rest = arg;
            for (std::size_t plus; (plus = rest.find('+')) != std::string::npos; rest = rest.substr(plus + 1)) {
                const auto mod = rest.substr(0, plus);
                if (mod == "CTRL" || mod == "ctrl") { in.ctrl = true; in.down[VK_CONTROL] = true; }
                if (mod == "SHIFT" || mod == "shift") { in.shift = true; in.down[VK_SHIFT] = true; }
            }
            press(vk_of(rest));
        } else if (what == "click" || what == "rclick") {
            const auto v = numbers(arg);
            if (v.size() >= 2) script_pointer_ = std::array<float, 2>{v[0], v[1]};
            if (what == "rclick") { in.right = in.right_pressed = true; script_release_right_ = f + 1; }
            else { in.left = in.left_pressed = true; script_release_left_ = f + 1; }
        } else if (what == "drag" || what == "rdrag") {
            const auto v = numbers(arg);
            if (v.size() < 5) continue;
            script_drags_.push_back({what == "rdrag", v[0], v[1], v[2], v[3], f, f + static_cast<std::uint64_t>(std::max(1.f, v[4]))});
        } else if (what == "hold") { // hold=F11/30: held 30 frames
            const auto slash = arg.find('/');
            const int vk = vk_of(arg.substr(0, slash));
            const auto n = slash == std::string::npos ? 1ull : std::stoull(arg.substr(slash + 1));
            press(vk);
            script_holds_.push_back({vk, f + n});
        } else if (what == "type") { // type=TEXT into the table's cell (the first character starts typing, as a key would)
            for (const char c : arg) {
                if (popup_ == Popup::name) name_edit_.type(c); // (the name box: a marker's, saved inputs')
                else if (!editing_) begin_edit(c);
                else cell_.type(c);
            }
        } else if (what == "wheel") {
            const auto v = numbers(arg);
            in.wheel += v.empty() ? 0.f : v[0];
        } else if (what == "open") open();
        else if (what == "close") close();
    }
    for (auto it = script_holds_.begin(); it != script_holds_.end();) {
        if (f >= it->second) { it = script_holds_.erase(it); continue; }
        if (it->first > 0 && it->first < 256) in.down[static_cast<std::size_t>(it->first)] = true;
        ++it;
    }
    for (auto it = script_drags_.begin(); it != script_drags_.end();) {
        auto& d = *it;
        const float u = std::min(1.f, static_cast<float>(f - d.from) / static_cast<float>(std::max<std::uint64_t>(d.to - d.from, 1)));
        script_pointer_ = std::array<float, 2>{d.x0 + (d.x1 - d.x0) * u, d.y0 + (d.y1 - d.y0) * u};
        bool& held = d.right ? in.right : in.left;
        held = f < d.to;
        (d.right ? in.right_pressed : in.left_pressed) = f == d.from;
        (d.right ? in.right_released : in.left_released) = f == d.to;
        if (f >= d.to) { it = script_drags_.erase(it); continue; }
        ++it;
    }
    if (script_release_left_ == f) { in.left = false; in.left_released = true; }
    if (script_release_right_ == f) { in.right = false; in.right_released = true; }
    if (script_pointer_) in.pointer = script_pointer_;
}

std::string TasScreen::trace_line() const {
    std::ostringstream o;
    o << "TAS_SCREEN open=" << open_ << " tick=" << info_.tick << " length=" << info_.length << " takes=" << info_.takes << " active=" << info_.active
      << " mode=" << info_.mode << " paused=" << info_.paused << " speed=" << info_.speed << " greenzone=" << info_.greenzone
      << " view=" << view_start_ << "+" << view_len_;
    if (view_) o << " viewing=" << *view_ << (view_playing_ ? " playing" : "");
    if (pending_) o << " pending=" << pending_->tick << "/" << pending_->action;
    if (seek_target_) o << " seeking=" << *seek_target_;
    if (sel_from_) o << " sel=" << *sel_from_ << ".." << *sel_to_ << " lanes=" << sel_lane_a_ << ".." << sel_lane_b_;
    if (table_) o << " table cell=" << cur_tick_ << "/" << cur_col_ << (editing_ ? " typing=" + cell_.text() : std::string());
    if (popup_ != Popup::none) o << " popup=" << static_cast<int>(popup_) << (popup_ == Popup::name ? " name=" + name_edit_.text() : std::string());
    if (!markers_.empty()) {
        o << " markers=";
        for (const auto& m : markers_) o << m.tick << ":" << m.name << ";";
    }
    if (links.controller_cam) o << " pad=" << links.controller_cam();
    if (links.readout) o << " info=" << links.readout();
    return o.str();
}

// ------------------------------------------------------------------ the view
float TasScreen::x_of(double tick) const { return lanes_area_.x + static_cast<float>((tick - view_start_) / std::max(view_len_, 1.0)) * lanes_area_.w; }
double TasScreen::tick_of(float x) const { return view_start_ + static_cast<double>((x - lanes_area_.x) / std::max(lanes_area_.w, 1.f)) * view_len_; }

int TasScreen::lane_at(float y) const {
    for (std::size_t i = 0; i < lane_rects_.size(); ++i)
        if (y >= lane_rects_[i].y && y < lane_rects_[i].bottom() + 1.f) return static_cast<int>(i);
    return -1;
}

void TasScreen::fit_view() {
    const double len = static_cast<double>(std::max<std::uint64_t>(info_.length, 600)); // (an empty or short take: ten seconds shown)
    view_start_ = 0.0;
    view_len_ = len * 1.05;
}

void TasScreen::follow_playhead() {
    const double t = static_cast<double>(here());
    if (table_) {
        if (t < table_top_ || t >= table_top_ + table_rows_ - 2) table_top_ = std::max(0.0, t - 3.0);
        return;
    }
    if (view_len_ < 300.0) view_len_ = 600.0; // following a run: at least five seconds in view
    if (t < view_start_ || t > view_start_ + view_len_ * .95) view_start_ = std::max(0.0, t - view_len_ * .2);
}

std::uint32_t TasScreen::lane_channels(int a, int b, std::uint16_t* buttons) const {
    std::uint32_t ch = 0;
    std::uint16_t bt = 0;
    for (int i = std::max(0, std::min(a, b)); i <= std::min(static_cast<int>(kLanes.size()) - 1, std::max(a, b)); ++i) {
        ch |= kLanes[static_cast<std::size_t>(i)].channel;
        bt = static_cast<std::uint16_t>(bt | kLanes[static_cast<std::size_t>(i)].button);
    }
    if (buttons) *buttons = bt;
    return ch;
}

void TasScreen::fetch_rows() {
    rows_.clear();
    if (!session_) return;
    const double from = table_ ? std::floor(table_top_) : std::max(0.0, std::floor(view_start_) - 2.0);
    const double count = table_ ? static_cast<double>(table_rows_ + 2) : std::min(view_len_ + 6.0, 4.0 * 60.0 * 60.0 * 60.0);
    rows_from_ = static_cast<std::uint64_t>(from);
    rows_ = session_->rows(info_.active, rows_from_, static_cast<std::uint64_t>(count));
}

// ------------------------------------------------------------------ the frame
std::uint32_t TasScreen::wid(std::string_view id) const {
    std::uint32_t h = 2166136261u;
    for (const char c : id) { h ^= static_cast<unsigned char>(c); h *= 16777619u; }
    return h | 1u;
}

bool TasScreen::button(std::string_view id, const ui::Rect& r, std::string_view label, bool on, bool enabled) {
    const auto i = wid(id);
    const bool under_popup = popup_ != Popup::none && popup_ != Popup::start && !in_popup_; // (a popup over it takes the mouse)
    const bool hot = enabled && !under_popup && r.contains(in_.pointer);
    if (hot && in_.left_pressed && drag_ == Drag::none) active_ = i;
    bool clicked = false;
    if (active_ == i && in_.left_released) { clicked = hot; active_ = 0; }
    Colour bg = on ? kAccent : (active_ == i && hot ? kButtonDown : hot ? kButtonHot : kButton);
    if (!enabled) bg = ui::with_alpha(bg, .45f);
    canvas_.rect(r, bg);
    canvas_.text_fit(label, r.x + r.w * .5f, r.y + (r.h - kSmall) * .5f, kSmall, r.w - 6.f, on ? kAccentText : enabled ? kText : kTextFaint, ui::Align::centre);
    return clicked;
}

void TasScreen::place_panels() {
    const float panel_h = 392.f;
    panel_ = {0.f, 720.f - panel_h, w_, panel_h};
    ui::Rect r = panel_.inset(8.f, 6.f);
    toolbar_ = r.take_top(26.f);
    r.take_top(4.f);
    footer_ = r.take_bottom(18.f);
    r.take_bottom(2.f);
    headers_ = {r.x, r.y + 22.f, 52.f, r.h - 22.f};
    ui::Rect area{r.x + 56.f, r.y, r.w - 56.f, r.h};
    ruler_ = area.take_top(20.f);
    area.take_top(2.f);
    lanes_area_ = area;
    lane_rects_.clear();
    float y = area.y;
    for (const auto& l : kLanes) {
        lane_rects_.push_back({area.x, y, area.w, l.height});
        y += l.height + (is_axis(l) ? 3.f : 1.f);
    }
}

void TasScreen::frame(const ui::Input& in, double seconds) {
    clock_ += seconds;
    in_ = in;
    if (!script_.empty()) apply_script(in_);
    const auto stage = assets::apt_screen();
    w_ = stage.height ? 720.f * static_cast<float>(stage.width) / static_cast<float>(stage.height) : 1280.f;
    if (layout_ != Layout::over_game && surface_aspect_ > 0.f) // the surface's own shape: shown() fills it at one scale
        w_ = std::max(640.f, (layout_ == Layout::window ? kWindowBand : 720.f) * surface_aspect_);
    if (session_) {
        info_ = session_->info();
        take_name_ = session_->take_name(info_.active);
        markers_ = session_->markers();
        message(session_->take_message());
        if (pending_ && pending_->action == kShowTick) { // Re-run: once the whole take has run, the tick the player was on (its picture)
            if (info_.paused && !seek_target_ && info_.tick > 0) { if (can_view(pending_->tick)) view_ = pending_->tick; pending_.reset(); }
            else if (!info_.paused) pending_.reset();
        } else if (pending_) { // Record / Play from a viewed tick: once the game is there (the core takes it once its seek is over)
            if (info_.tick == pending_->tick && info_.paused && !seek_target_) { if (act(pending_->action)) pending_.reset(); }
            else if (!info_.paused) pending_.reset(); // the game went on instead: nothing asked for any more
        }
        if (view_ && *view_ >= info_.tick) { view_.reset(); view_playing_ = false; }
    }
    place_panels();
    if (session_) handle_tas_keys(seconds);
    if (session_) run_view(seconds);
    canvas_.begin(w_, font);
    if (open_) {
        if (session_) {
            handle_keys(seconds);
            if (follow_ && (!info_.paused || view_playing_)) follow_playhead();
            fetch_rows();
            draw_editor();
            if (table_) handle_table_mouse();
            else handle_mouse();
        } else draw_start_page();
    }
    if (session_) draw_bar();
    if (open_ && session_) { // the popups over the editor and the bar
        in_popup_ = true;
        if (popup_ == Popup::open_list) draw_open_list();
        else if (popup_ == Popup::context) draw_context_menu();
        else if (popup_ == Popup::name) draw_name_popup();
        else if (popup_ == Popup::clips) draw_clips();
        in_popup_ = false;
    }
    if (!open_ && in_.left_released) active_ = 0;
    if (!open_ && !session_) canvas_.begin(w_, font); // closed this frame (Close, Esc, F7) with no TAS run: nothing stays drawn
}

void TasScreen::render(std::vector<render::UiVertex>& v, std::vector<render::UiBatch>& b) const { canvas_.emit(v, b); }

// ------------------------------------------------------------------ layouts (over the game / beside / its own window)
ui::Rect TasScreen::shown() const {
    if (layout_ == Layout::window) return {0.f, 720.f - kWindowBand, w_, kWindowBand};
    return {0.f, 0.f, w_, 720.f};
}
std::array<float, 4> TasScreen::game_area() const {
    const float bottom = std::max(120.f, panel_.y - 30.f); // above the bar (panel_.y - 26) and the editor
    return {0.f, 0.f, 1.f, bottom / 720.f};
}
std::array<float, 4> TasScreen::background() const { return {kPanelDark[0], kPanelDark[1], kPanelDark[2], 1.f}; }
void TasScreen::render_shown(std::vector<render::UiVertex>& v, std::vector<render::UiBatch>& b) const {
    const auto first = v.size();
    canvas_.emit(v, b);
    const ui::Rect s = shown();
    if (s.x == 0.f && s.y == 0.f && s.w == w_ && s.h == 720.f) return;
    for (auto i = first; i < v.size(); ++i) { // clip of the canvas -> its units -> clip of the surface (shown() filling it)
        auto& p = v[i].position;
        const float x = (p[0] + 1.f) * .5f * w_, y = (p[1] + 1.f) * .5f * 720.f;
        p[0] = 2.f * (x - s.x) / std::max(s.w, 1.f) - 1.f;
        p[1] = 2.f * (y - s.y) / std::max(s.h, 1.f) - 1.f;
    }
}

// ------------------------------------------------------------------ the status bar (always, over a TAS run)
void TasScreen::draw_bar() {
    const bool rec = info_.mode == S3TAS_MODE_RECORD;
    std::ostringstream o;
    // a seek under way (the run going again to a tick, the picture held meanwhile): its progress, so it does not look stuck
    const bool seeking = seek_target_ && *seek_target_ > 0;
    const double progress = seeking ? std::clamp(static_cast<double>(info_.tick) / static_cast<double>(*seek_target_), 0.0, 1.0) : 0.0;
    if (seeking) o << "TAS  RUNNING THE INPUTS TO TICK " << *seek_target_ << "   " << static_cast<int>(progress * 100.0) << " %   ";
    else if (view_) o << "TAS  VIEW" << (view_playing_ ? "" : "  PAUSED") << "   tick " << *view_ << " / " << info_.length << " (game at " << info_.tick << ")   ";
    else o << "TAS  " << (rec ? "REC" : "PLAY") << (info_.paused ? "  PAUSED" : "") << "   tick " << info_.tick << " / " << info_.length << "   ";
    o
      << static_cast<int>(std::lround(info_.speed * 100.0)) << " %   take " << (info_.active + 1) << "/" << info_.takes;
    if (info_.unsaved) o << "   (unsaved)";
    if (info_.stale_from != S3TAS_NONE) o << "   inputs changed before here";
    if (info_.desync != S3TAS_NONE) o << "   DESYNC at " << info_.desync;
    if (links.status) if (const auto extra = links.status(); !extra.empty()) o << "   " << extra;
    const std::string line = o.str();
    const float w = std::max(canvas_.measure(line, kSmall), 300.f) + 20.f;
    // over the game: its top left; beside / popped out: just above the editor
    const bool docked = open_ && layout_ != Layout::over_game;
    const ui::Rect r{docked ? 8.f : 12.f, docked ? panel_.y - 26.f : 10.f, w, open_ ? 22.f : 38.f};
    bar_bottom_ = docked ? 0.f : r.bottom();
    canvas_.rect(r, kPanelDark);
    if (seeking) canvas_.rect({r.x, r.bottom() - 3.f, r.w * static_cast<float>(progress), 3.f}, kAccent); // the progress strip
    canvas_.rect({r.x, r.y, 3.f, r.h}, rec ? kRecord : kAccent);
    canvas_.text(line, r.x + 10.f, r.y + 5.f, kSmall, rec ? kRecord : kText);
    if (open_) { // the layouts: the game smaller beside the editor (one window), or the editor in its own window
        if (button("bar.beside", {r.right() + 6.f, r.y, 62.f, r.h}, "Beside", layout_ == Layout::beside))
            layout_ = layout_ == Layout::beside ? Layout::over_game : Layout::beside;
        if (button("bar.popout", {r.right() + 72.f, r.y, 66.f, r.h}, "Pop out", layout_ == Layout::window))
            layout_ = layout_ == Layout::window ? Layout::over_game : Layout::window;
        if (links.controller_cam && links.set_controller_cam) { // ==== TAS controller cam ==== (Ctrl+G) off, Xbox, PlayStation
            const int cam = links.controller_cam();
            if (button("bar.pad", {r.right() + 142.f, r.y, 92.f, r.h}, cam == 1 ? "Pad: Xbox" : cam == 2 ? "Pad: PS" : "Pad: off", cam != 0))
                run(Cmd::controller_cam);
        }
    }
    if (!open_) canvas_.text("F7 editor   F4 pause   F11 step   PgUp / PgDn speed   Insert record   Home start", r.x + 10.f, r.y + 21.f, 11.f, kTextDim);
    if (!open_ && !message_.empty() && clock_ < message_until_) {
        const float mw = canvas_.measure(message_, kText1) + 24.f;
        const ui::Rect m{12.f, r.bottom() + 6.f, mw, 24.f};
        canvas_.rect(m, kPanelDark);
        canvas_.text(message_, m.x + 12.f, m.y + 4.f, kText1, kText);
    }
}

// ------------------------------------------------------------------ without a TAS run: start one or open one
void TasScreen::draw_start_page() {
    const ui::Rect box{w_ * .5f - 230.f, 200.f, 460.f, popup_ == Popup::open_list ? 330.f : 190.f};
    canvas_.rect(box, kPanel);
    canvas_.rect({box.x, box.y, box.w, 3.f}, kAccent);
    canvas_.text("TAS tools", box.x + 16.f, box.y + 14.f, 18.f, kText);
    ui::Rect r = box.inset(16.f, 44.f);
    if (!links.unavailable.empty()) {
        canvas_.text_fit(links.unavailable, r.x, r.y, kText1, r.w, kWarning);
        canvas_.text("The TAS tools come with the TAS mod (Mods in the launcher).", r.x, r.y + 24.f, kSmall, kTextDim);
        if (button("start.close", {box.right() - 116.f, box.bottom() - 36.f, 100.f, 24.f}, "Close") || in_.hit(VK_ESCAPE) || in_.hit(VK_F7)) close();
        return;
    }
    if (popup_ == Popup::open_list) {
        in_popup_ = true;
        draw_open_list();
        in_popup_ = false;
        return;
    }
    canvas_.text("A TAS run starts again from the skater's spot and records every tick.", r.x, r.y, kSmall, kTextDim);
    if (button("start.new", {r.x, r.y + 26.f, r.w, 28.f}, "New TAS run here") || in_.hit('N')) {
        const auto why = links.new_run ? links.new_run() : std::string("not available");
        if (!why.empty()) message(why);
    }
    if (button("start.open", {r.x, r.y + 60.f, r.w, 28.f}, "Open a TAS file") || in_.hit('O')) open_list();
    if (button("start.close", {r.x, r.y + 94.f, r.w, 28.f}, "Close") || in_.hit(VK_ESCAPE) || in_.hit(VK_F7)) close();
    if (!message_.empty() && clock_ < message_until_) canvas_.text_fit(message_, r.x, box.bottom() - 26.f, kSmall, r.w, kWarning);
}

void TasScreen::draw_open_list() {
    const ui::Rect box = session_ ? centred(shown(), 520.f, 380.f) : ui::Rect{w_ * .5f - 260.f, 150.f, 520.f, 380.f};
    canvas_.rect(box, kPanel);
    canvas_.rect({box.x, box.y, box.w, 3.f}, kAccent);
    canvas_.text("Open a TAS file", box.x + 16.f, box.y + 12.f, 17.f, kText);
    ui::Rect r = box.inset(16.f, 40.f);
    if (list_.empty()) canvas_.text("No .s3tas files in " + links.runs_dir.string(), r.x, r.y, kSmall, kTextDim);
    for (std::size_t i = 0; i < list_.size() && r.y + static_cast<float>(i) * 30.f + 26.f < box.bottom() - 40.f; ++i)
        if (button("open." + std::to_string(i), {r.x, r.y + static_cast<float>(i) * 30.f, r.w, 26.f}, utf8_of(list_[i]))) {
            const auto file = list_[i];
            popup_ = Popup::none;
            const auto why = links.open_file ? links.open_file(file) : std::string("not available");
            message(why.empty() ? "Opening " + utf8_of(file) : why);
            return;
        }
    if (button("open.cancel", {box.right() - 116.f, box.bottom() - 34.f, 100.f, 24.f}, "Cancel") || in_.hit(VK_ESCAPE))
        popup_ = session_ ? Popup::none : Popup::start;
}

// ------------------------------------------------------------------ the editor
void TasScreen::draw_editor() {
    canvas_.rect(panel_, kPanel);
    canvas_.rect({panel_.x, panel_.y, panel_.w, 2.f}, kAccent);
    draw_toolbar(toolbar_);
    if (table_) draw_table({headers_.x, ruler_.y, lanes_area_.right() - headers_.x, lane_rects_.back().bottom() - ruler_.y});
    else {
        draw_ruler(ruler_);
        draw_lanes();
    }
    draw_footer(footer_);
}

void TasScreen::draw_toolbar(ui::Rect r) {
    float x = r.x;
    const auto next = [&](float w) { ui::Rect b{x, r.y, w, r.h}; x += w + 4.f; return b; };
    const bool rec = info_.mode == S3TAS_MODE_RECORD;
    const bool playing = view_ ? view_playing_ : !info_.paused;
    if (button("tb.play", next(64.f), playing ? "Pause" : "Play")) play_pause();
    if (button("tb.step", next(50.f), "Step")) step();
    if (button("tb.rec", next(50.f), "Rec", rec)) record();
    if (button("tb.slower", next(24.f), "-")) act(S3TAS_ACT_SPEED_DOWN);
    {
        const ui::Rect s = next(50.f);
        canvas_.text(std::to_string(static_cast<int>(std::lround(info_.speed * 100.0))) + " %", s.x + s.w * .5f, s.y + 6.f, kSmall, kText, ui::Align::centre);
    }
    if (button("tb.faster", next(24.f), "+")) act(S3TAS_ACT_SPEED_UP);
    x += 8.f;
    if (button("tb.start", next(50.f), "Start")) go_to(0);
    if (button("tb.rerun", next(60.f), "Re-run", info_.stale_from != S3TAS_NONE)) run(Cmd::rerun); // the whole take
    x += 8.f;
    if (button("tb.prevtake", next(22.f), "<", false, info_.active > 0) && session_)
        session_->api().take_op(session_->handle(), S3TAS_TAKE_SELECT, info_.active - 1, 0, 0, 0);
    {
        const ui::Rect s = next(104.f);
        canvas_.rect(s, kPanelDark);
        canvas_.text_fit(std::to_string(info_.active + 1) + ". " + take_name_, s.x + 6.f, s.y + 6.f, kSmall, s.w - 12.f, kText);
    }
    if (button("tb.nexttake", next(22.f), ">", false, info_.active + 1 < info_.takes) && session_)
        session_->api().take_op(session_->handle(), S3TAS_TAKE_SELECT, info_.active + 1, 0, 0, 0);
    if (button("tb.branch", next(60.f), "Branch")) run(Cmd::branch);
    if (button("tb.stitch", next(64.f), "Stitch", false, info_.takes >= 2)) run(Cmd::stitch);
    if (button("tb.deltake", next(56.f), "Delete", false, info_.takes >= 2) && session_)
        session_->api().take_op(session_->handle(), S3TAS_TAKE_DELETE, info_.active, 0, 0, 0);
    if (button("tb.trim", next(42.f), "Trim", false, here() < info_.length)) trim(); // (user, 2026-12-03: "allow me a trim a run")
    x += 8.f;
    if (button("tb.save", next(46.f), "Save")) { const auto why = save(false); if (!why.empty()) message(why); }
    if (button("tb.saveas", next(60.f), "Save new")) { const auto why = save(true); if (!why.empty()) message(why); }
    if (button("tb.open", next(46.f), "Open")) open_list();
    if (button("tb.export", next(56.f), "Export")) export_take();
    if (button("tb.new", next(40.f), "New") && links.new_run) { const auto why = links.new_run(); if (!why.empty()) message(why); }
    if (button("tb.leave", next(46.f), "Leave") && links.close_tas) links.close_tas();
    if (button("tb.view", {r.right() - 128.f, r.y, 64.f, r.h}, table_ ? "Graph" : "Table", table_)) toggle_table();
    if (button("tb.hide", {r.right() - 60.f, r.y, 60.f, r.h}, "Hide")) close();
}

void TasScreen::draw_ruler(ui::Rect r) {
    canvas_.rect(r, kPanelDark);
    // ticks to label: a step that leaves ~90 units between labels
    const double per_unit = view_len_ / std::max(r.w, 1.f);
    double step = 1.0;
    for (const double s : {1.0, 5.0, 10.0, 30.0, 60.0, 120.0, 300.0, 600.0, 1200.0, 3600.0, 7200.0, 18000.0, 36000.0})
        if (s / per_unit >= 90.0) { step = s; break; } else step = s;
    canvas_.push_clip(r);
    for (double t = std::floor(view_start_ / step) * step; t <= view_start_ + view_len_; t += step) {
        const float x = x_of(t);
        canvas_.rect({x, r.y, 1.f, r.h}, kEdge);
        canvas_.text(std::to_string(static_cast<long long>(t)), x + 3.f, r.y + 3.f, 11.f, kTextDim);
    }
    // the greenzone (known checksums), stale inputs, a desync, the take's end
    const float gz = x_of(static_cast<double>(info_.greenzone));
    canvas_.rect({r.x, r.bottom() - 3.f, std::max(0.f, std::min(gz, r.right()) - r.x), 3.f}, kGood);
    if (info_.stale_from != S3TAS_NONE) {
        const float a = x_of(static_cast<double>(info_.stale_from)), b = x_of(static_cast<double>(info_.tick));
        canvas_.rect({a, r.bottom() - 3.f, std::max(1.f, b - a), 3.f}, kWarning);
    }
    if (info_.desync != S3TAS_NONE) canvas_.rect({x_of(static_cast<double>(info_.desync)), r.y, 2.f, r.h}, kRecord);
    canvas_.rect({x_of(static_cast<double>(info_.length)), r.y, 2.f, r.h}, kTextDim);
    for (const auto& m : markers_) { // a flag and the name (over the tick numbers)
        const float x = x_of(static_cast<double>(m.tick));
        if (x < r.x - 150.f || x > r.right()) continue;
        const float tw = std::min(canvas_.measure(m.name, 11.f), 140.f);
        canvas_.rect({x + 1.f, r.y + 1.f, tw + 9.f, r.h - 5.f}, kPanelDark);
        canvas_.rect({x - .5f, r.y, 1.5f, r.h}, kMarker);
        canvas_.triangle(x - 5.f, r.y, x + 5.f, r.y, x, r.y + 7.f, kMarker);
        canvas_.text_fit(m.name, x + 5.f, r.y + 3.f, 11.f, 140.f, kMarker);
    }
    canvas_.pop_clip();
}

void TasScreen::draw_lanes() {
    const auto row_at = [&](std::uint64_t t) -> const S3TasPad* {
        if (t < rows_from_ || t >= rows_from_ + rows_.size()) return nullptr;
        return &rows_[static_cast<std::size_t>(t - rows_from_)];
    };
    const double px_per_tick = lanes_area_.w / std::max(view_len_, 1.0);
    // selection box
    std::uint16_t sel_buttons = 0;
    const std::uint32_t sel_channels = sel_from_ ? lane_channels(sel_lane_a_, sel_lane_b_, &sel_buttons) : 0;
    for (std::size_t i = 0; i < kLanes.size(); ++i) {
        const auto& l = kLanes[i];
        const ui::Rect lr = lane_rects_[i];
        canvas_.rect(lr, i % 2 ? kLaneAlt : kLane);
        canvas_.text(l.name, headers_.x, lr.y + (lr.h - (is_axis(l) ? kSmall : 9.f)) * .5f - 1.f, is_axis(l) ? kSmall : 9.f, kTextDim);
        canvas_.push_clip(lr);
        if (is_axis(l)) {
            const bool trig = is_trigger(l);
            const float zero_y = trig ? lr.bottom() - 1.f : lr.y + lr.h * .5f;
            canvas_.rect({lr.x, zero_y, lr.w, 1.f}, kEdge);
            const auto y_of = [&](std::int32_t v) {
                return trig ? lr.bottom() - 1.f - (lr.h - 2.f) * static_cast<float>(v) / 255.f
                            : lr.y + lr.h * .5f - (lr.h * .5f - 1.f) * static_cast<float>(v) / 32767.f;
            };
            const Colour c = trig ? kTrigger : kCurve;
            if (px_per_tick >= 2.0) { // each tick a step
                for (std::uint64_t t = static_cast<std::uint64_t>(std::max(0.0, std::floor(view_start_))); t < view_start_ + view_len_ + 1; ++t) {
                    const auto* p = row_at(t);
                    if (!p) continue;
                    const float x0 = x_of(static_cast<double>(t)), x1 = x_of(static_cast<double>(t + 1));
                    const float y = y_of(value_of(*p, l.channel));
                    canvas_.rect({x0, std::min(y, zero_y), std::max(1.f, x1 - x0 - (px_per_tick >= 6.0 ? 1.f : 0.f)), std::max(1.f, std::abs(zero_y - y))},
                                 ui::with_alpha(c, .35f));
                    canvas_.rect({x0, y - 1.f, x1 - x0, 2.f}, c);
                }
            } else { // a column per pixel: the range of values in it
                for (float x = lr.x; x < lr.right(); x += 1.f) {
                    const auto a = static_cast<std::int64_t>(std::floor(tick_of(x))), b = static_cast<std::int64_t>(std::floor(tick_of(x + 1.f)));
                    std::int32_t lo = INT32_MAX, hi = INT32_MIN;
                    for (std::int64_t t = std::max<std::int64_t>(a, 0); t <= std::max(a, b - 1); ++t)
                        if (const auto* p = row_at(static_cast<std::uint64_t>(t))) { const auto v = value_of(*p, l.channel); lo = std::min(lo, v); hi = std::max(hi, v); }
                    if (lo > hi) continue;
                    const float y0 = y_of(hi), y1 = y_of(lo);
                    canvas_.rect({x, y0 - 1.f, 1.f, std::max(2.f, y1 - y0 + 2.f)}, c);
                }
            }
        } else { // a button: its pressed runs as bars
            std::optional<std::uint64_t> run;
            const std::uint64_t first = static_cast<std::uint64_t>(std::max(0.0, std::floor(view_start_)));
            const std::uint64_t last = static_cast<std::uint64_t>(view_start_ + view_len_ + 1);
            for (std::uint64_t t = first; t <= last; ++t) {
                const auto* p = row_at(t);
                const bool on = p && (p->buttons & l.button);
                if (on && !run) run = t;
                if ((!on || t == last) && run) {
                    const float x0 = x_of(static_cast<double>(*run)), x1 = x_of(static_cast<double>(on ? t + 1 : t));
                    canvas_.rect({x0, lr.y + 1.f, std::max(1.f, x1 - x0 - (px_per_tick >= 6.0 ? 1.f : 0.f)), lr.h - 2.f}, kButtonOn);
                    run.reset();
                }
            }
        }
        // the stroke being drawn
        if (drag_ == Drag::draw && drag_lane_ == static_cast<int>(i))
            for (const auto& [t, v] : drawn_) {
                const bool trig = is_trigger(l);
                const float y = trig ? lr.bottom() - 1.f - (lr.h - 2.f) * static_cast<float>(v) / 255.f : lr.y + lr.h * .5f - (lr.h * .5f - 1.f) * static_cast<float>(v) / 32767.f;
                canvas_.rect({x_of(static_cast<double>(t)), y - 1.5f, std::max(2.f, static_cast<float>(px_per_tick)), 3.f}, kText);
            }
        if (drag_ == Drag::paint && drag_lane_ == static_cast<int>(i)) {
            const float x0 = x_of(static_cast<double>(std::min(paint_from_, paint_to_))), x1 = x_of(static_cast<double>(std::max(paint_from_, paint_to_) + 1));
            canvas_.rect({x0, lr.y, x1 - x0, lr.h}, ui::with_alpha(paint_on_ ? kButtonOn : kPanelDark, .8f));
        }
        if (sel_from_ && ((l.channel & sel_channels) && (is_axis(l) || (l.button & sel_buttons)))) {
            const float x0 = x_of(static_cast<double>(*sel_from_)), x1 = x_of(static_cast<double>(*sel_to_));
            canvas_.rect({x0, lr.y, std::max(1.f, x1 - x0), lr.h}, ui::with_alpha(kText, .12f));
        }
        canvas_.pop_clip();
    }
    // the playhead and the take's end over every lane
    const float top = lane_rects_.front().y, bottom = lane_rects_.back().bottom();
    canvas_.push_clip({lanes_area_.x, ruler_.y, lanes_area_.w, bottom - ruler_.y});
    canvas_.rect({x_of(static_cast<double>(info_.length)), top, 1.f, bottom - top}, kTextFaint);
    for (const auto& m : markers_) canvas_.rect({x_of(static_cast<double>(m.tick)) - .5f, top, 1.f, bottom - top}, ui::with_alpha(kMarker, .5f));
    if (view_) canvas_.rect({x_of(static_cast<double>(info_.tick)) - .5f, ruler_.y, 1.f, bottom - ruler_.y}, kTextDim); // the game's tick (held)
    const float px = x_of(static_cast<double>(here()));
    canvas_.rect({px - 1.f, ruler_.y, 2.f, bottom - ruler_.y}, info_.mode == S3TAS_MODE_RECORD ? kRecord : kPlayhead);
    canvas_.pop_clip();
}

void TasScreen::draw_footer(ui::Rect r) {
    if (table_) {
        std::string left = message_.empty() || clock_ >= message_until_ ? std::string() : message_;
        if (left.empty()) {
            const auto& l = kLanes[static_cast<std::size_t>(cur_col_)];
            left = "tick " + ticks_text(cur_tick_) + "  " + l.name;
            if (cur_tick_ >= rows_from_ && cur_tick_ < rows_from_ + rows_.size()) {
                const auto& p = rows_[static_cast<std::size_t>(cur_tick_ - rows_from_)];
                left += "  " + (is_axis(l) ? value_text(l, value_of(p, l.channel)) : std::string((p.buttons & l.button) ? "down" : "up"));
            }
            if (sel_from_ && (*sel_to_ - *sel_from_ > 1 || sel_lane_a_ != sel_lane_b_))
                left += "   selected " + std::to_string(*sel_to_ - *sel_from_) + " tick(s) x " + std::to_string(std::abs(sel_lane_b_ - sel_lane_a_) + 1) + " column(s)";
            for (const auto& m : markers_) if (m.tick == cur_tick_) left += "   marker \"" + m.name + "\"";
        }
        canvas_.text_fit(left, r.x, r.y + 2.f, kSmall, r.w * .5f, kText);
        canvas_.text_fit("right-click: every action and its key   type a value + Enter (sticks -1..1 or raw, triggers 0..255; into every selected cell)   "
                         "Space / 0 / 1 buttons   arrows, Shift selects   double-click edits   tick column: go there   Tab graph",
                         r.right(), r.y + 3.f, 10.5f, r.w * .5f, kTextDim, ui::Align::right);
        return;
    }
    std::string left;
    if (!message_.empty() && clock_ < message_until_) left = message_;
    else if (const int lane = lane_at(in_.y()); lane >= 0 && lanes_area_.contains(in_.pointer)) {
        const auto t = static_cast<std::uint64_t>(std::max(0.0, std::floor(tick_of(in_.x()))));
        const auto& l = kLanes[static_cast<std::size_t>(lane)];
        left = std::string(l.name) + "  tick " + ticks_text(t);
        if (t >= rows_from_ && t < rows_from_ + rows_.size()) {
            const auto& p = rows_[static_cast<std::size_t>(t - rows_from_)];
            left += "  " + (is_axis(l) ? value_text(l, value_of(p, l.channel)) : std::string((p.buttons & l.button) ? "down" : "up"));
        }
    } else if (sel_from_) left = "selected ticks " + std::to_string(*sel_from_) + " to " + std::to_string(*sel_to_) + " (" + std::to_string(*sel_to_ - *sel_from_) + ")";
    else left = "tick " + ticks_text(here()) + (view_ ? " (shown from the run; the game is at " + std::to_string(info_.tick) + ")" : std::string()) + "   greenzone " + std::to_string(info_.greenzone) + "   " + (file_.empty() ? std::string("not saved yet") : utf8_of(file_));
    canvas_.text_fit(left, r.x, r.y + 2.f, kSmall, r.w * .55f, kText);
    canvas_.text_fit("right-click: every action and its key   drag: draw / paint   right-drag: select   ruler: seek   M marker   [ ] markers   "
                     "Ctrl+Shift+X cut + close   Ctrl+K / L saved inputs   Ctrl+G controller cam   wheel zoom   Tab table",
                     r.right(), r.y + 3.f, 10.5f, r.w * .45f, kTextDim, ui::Align::right);
}

// ------------------------------------------------------------------ the table (Tab): a row a tick, typed values
namespace {
constexpr float kRowH = 15.f, kTickW = 74.f, kAxisW = 76.f, kButtonW = 33.f, kHeadH = 18.f;
float column_x(const ui::Rect& r, int col) {
    float x = r.x + kTickW;
    for (int c = 0; c < col; ++c) x += c < kButtonLane0 ? kAxisW : kButtonW;
    return x;
}
float column_w(int col) { return col < kButtonLane0 ? kAxisW : kButtonW; }
std::string cell_text(const Lane& l, std::int32_t v) {
    char b[24];
    if (is_trigger(l)) std::snprintf(b, sizeof b, "%d", v);
    else std::snprintf(b, sizeof b, "%+.3f", static_cast<double>(v) / 32767.0);
    return b;
}
// A typed value: sticks as -1..1 (with a point, or within +-1) or the raw -32768..32767; triggers 0..255 (or 0..1 with a point).
std::optional<std::int32_t> parse_cell(const Lane& l, const std::string& text) {
    const auto a = text.find_first_not_of(" \t"), b = text.find_last_not_of(" \t");
    if (a == std::string::npos) return std::nullopt;
    const std::string s = text.substr(a, b - a + 1);
    char* end = nullptr;
    double v = std::strtod(s.c_str(), &end);
    if (end == s.c_str() || *end) return std::nullopt;
    const bool point = s.find('.') != std::string::npos;
    if (is_trigger(l)) {
        if (point && std::abs(v) <= 1.0) v *= 255.0;
        return static_cast<std::int32_t>(std::clamp<long long>(std::llround(v), 0, 255));
    }
    if (point || std::abs(v) <= 1.0) v *= 32767.0;
    return static_cast<std::int32_t>(std::clamp<long long>(std::llround(v), -32768, 32767));
}
std::optional<char> typed_char(const ui::Input& in) {
    for (int k = 0; k <= 9; ++k)
        if (in.hit('0' + k) || in.hit(VK_NUMPAD0 + k)) return static_cast<char>('0' + k);
    if (in.hit(VK_OEM_MINUS) || in.hit(VK_SUBTRACT)) return '-';
    if (in.hit(VK_OEM_PERIOD) || in.hit(VK_DECIMAL)) return '.';
    if (in.hit(VK_ADD)) return '+';
    return std::nullopt;
}
} // namespace

void TasScreen::select_from_cursor() {
    sel_from_ = std::min(anchor_tick_, cur_tick_);
    sel_to_ = std::max(anchor_tick_, cur_tick_) + 1;
    sel_lane_a_ = std::min(anchor_col_, cur_col_);
    sel_lane_b_ = std::max(anchor_col_, cur_col_);
}

void TasScreen::move_cursor(std::int64_t rows, int cols, bool extend) {
    const auto t = static_cast<std::int64_t>(cur_tick_) + rows;
    cur_tick_ = static_cast<std::uint64_t>(std::max<std::int64_t>(0, t));
    cur_col_ = std::clamp(cur_col_ + cols, 0, static_cast<int>(kLanes.size()) - 1);
    if (!extend) { anchor_tick_ = cur_tick_; anchor_col_ = cur_col_; }
    select_from_cursor();
    // keep it in view
    if (static_cast<double>(cur_tick_) < table_top_) table_top_ = static_cast<double>(cur_tick_);
    if (static_cast<double>(cur_tick_) >= table_top_ + table_rows_) table_top_ = static_cast<double>(cur_tick_) - table_rows_ + 1;
    follow_ = false;
}

void TasScreen::set_buttons(int value) {
    if (!sel_from_) select_from_cursor();
    std::uint16_t buttons = 0;
    lane_channels(sel_lane_a_, sel_lane_b_, &buttons);
    if (!buttons) return;
    S3TasEdit e{};
    e.op = S3TAS_EDIT_SET;
    e.channels = S3TAS_CH_BUTTONS;
    e.buttons = buttons;
    e.from = *sel_from_;
    e.count = *sel_to_ - *sel_from_;
    e.value0 = value;
    edit(e);
}

void TasScreen::begin_edit(std::optional<char> first) {
    const auto& l = kLanes[static_cast<std::size_t>(cur_col_)];
    if (!is_axis(l)) return;
    cell_.max_length = 12;
    cell_.valid_characters = "0123456789-+.";
    if (first) { cell_.set(""); cell_.type(*first); }
    else {
        std::int32_t v = 0;
        if (cur_tick_ >= rows_from_ && cur_tick_ < rows_from_ + rows_.size()) v = value_of(rows_[static_cast<std::size_t>(cur_tick_ - rows_from_)], l.channel);
        cell_.set(cell_text(l, v));
        cell_.select_all();
    }
    editing_ = true;
    keys_.clear();
}

void TasScreen::commit_edit(int rows, int cols) {
    editing_ = false;
    if (!sel_from_) select_from_cursor();
    // the typed value into every selected cell of its kind (sticks / triggers read it each their way; buttons: 0 off, anything else on)
    std::uint32_t sticks = 0, triggers = 0;
    std::uint16_t buttons = 0;
    for (int c = std::min(sel_lane_a_, sel_lane_b_); c <= std::max(sel_lane_a_, sel_lane_b_); ++c) {
        const auto& l = kLanes[static_cast<std::size_t>(c)];
        if (!is_axis(l)) buttons = static_cast<std::uint16_t>(buttons | l.button);
        else if (is_trigger(l)) triggers |= l.channel;
        else sticks |= l.channel;
    }
    const auto apply = [&](std::uint32_t channels, const Lane& kind) {
        if (!channels) return;
        const auto v = parse_cell(kind, cell_.text());
        if (!v) { message("Not a value: " + cell_.text()); return; }
        S3TasEdit e{};
        e.op = S3TAS_EDIT_SET;
        e.channels = channels;
        e.from = *sel_from_;
        e.count = *sel_to_ - *sel_from_;
        e.value0 = *v;
        edit(e);
    };
    apply(sticks, kLanes[0]);
    apply(triggers, kLanes[4]);
    if (buttons) if (const auto v = parse_cell(kLanes[4], cell_.text())) set_buttons(*v ? 1 : 0);
    if (rows || cols) move_cursor(rows, cols, false);
}

void TasScreen::handle_table_keys(double seconds) {
    if (editing_) {
        for (const auto& k : keys_) cell_.apply(k, clip_);
        keys_.clear();
        if (in_.hit(VK_RETURN)) commit_edit(1, 0);
        else if (in_.hit(VK_TAB)) commit_edit(0, in_.shift ? -1 : 1);
        else if (in_.hit(VK_UP)) commit_edit(-1, 0);
        else if (in_.hit(VK_DOWN)) commit_edit(1, 0);
        else if (in_.hit(VK_ESCAPE)) editing_ = false;
        return;
    }
    // arrows (held: repeat after 0.35 s, 25 a second), Shift extends the selection
    const int arrows[] = {VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT};
    for (const int vk : arrows) {
        bool go = in_.hit(vk);
        if (go) { repeat_vk_ = vk; repeat_next_ = clock_ + .35; }
        else if (repeat_vk_ == vk && in_.key(vk) && clock_ >= repeat_next_) { go = true; repeat_next_ = clock_ + .04; }
        if (go) move_cursor(vk == VK_UP ? -1 : vk == VK_DOWN ? 1 : 0, vk == VK_LEFT ? -1 : vk == VK_RIGHT ? 1 : 0, in_.shift);
    }
    (void)seconds;
    if (in_.hit(VK_HOME)) move_cursor(-static_cast<std::int64_t>(cur_tick_), 0, in_.shift);
    if (in_.hit(VK_END)) move_cursor(static_cast<std::int64_t>(info_.length ? info_.length - 1 : 0) - static_cast<std::int64_t>(cur_tick_), 0, in_.shift);
    const auto& l = kLanes[static_cast<std::size_t>(cur_col_)];
    if (in_.hit(VK_RETURN) || in_.hit(VK_F2)) { if (is_axis(l)) begin_edit(std::nullopt); else set_buttons(2); return; }
    if (in_.hit(VK_SPACE)) { set_buttons(2); return; }
    if (!in_.ctrl) if (const auto c = typed_char(in_)) {
        if (is_axis(l)) begin_edit(c);
        else if (*c == '0' || *c == '1') set_buttons(*c == '1' ? 1 : 0);
    }
}

void TasScreen::handle_table_mouse() {
    if (popup_ != Popup::none) return;
    const ui::Rect body{table_rect_.x, table_rect_.y + kHeadH, table_rect_.w, table_rect_.h - kHeadH};
    if (in_.wheel != 0.f && table_rect_.contains(in_.pointer)) {
        table_top_ = std::max(0.0, table_top_ - static_cast<double>(in_.wheel) * 3.0);
        follow_ = false;
    }
    const auto cell_at = [&](float x, float y, std::uint64_t& tick, int& col) {
        tick = static_cast<std::uint64_t>(std::max(0.0, std::floor(table_top_ + static_cast<double>((y - body.y) / kRowH))));
        col = -1;
        for (int c = 0; c < static_cast<int>(kLanes.size()); ++c)
            if (x >= column_x(table_rect_, c) && x < column_x(table_rect_, c) + column_w(c)) col = c;
    };
    if (in_.right_pressed && panel_.contains(in_.pointer)) { // the menu of every action: a cell outside the selection is picked first
        if (editing_) commit_edit(0, 0);
        if (!body.contains(in_.pointer)) { open_context(std::nullopt); return; }
        std::uint64_t tick = 0;
        int col = -1;
        cell_at(in_.x(), in_.y(), tick, col);
        const bool inside = sel_from_ && tick >= *sel_from_ && tick < *sel_to_ && col >= std::min(sel_lane_a_, sel_lane_b_) && col <= std::max(sel_lane_a_, sel_lane_b_);
        if (!inside && col >= 0) { cur_tick_ = anchor_tick_ = tick; cur_col_ = anchor_col_ = col; select_from_cursor(); }
        open_context(tick);
        return;
    }
    if (in_.left_pressed && body.contains(in_.pointer)) {
        std::uint64_t tick = 0;
        int col = -1;
        cell_at(in_.x(), in_.y(), tick, col);
        if (editing_) commit_edit(0, 0);
        if (col < 0) { // the tick column: the game goes there (behind it: its kept picture)
            if (!go_to(tick) && tick >= info_.tick) message("Going to tick " + std::to_string(tick));
            cur_tick_ = anchor_tick_ = tick;
            select_from_cursor();
            return;
        }
        const bool twice = last_click_ >= 0.0 && clock_ - last_click_ < .4 && last_click_tick_ == tick && last_click_col_ == col;
        last_click_ = clock_;
        last_click_tick_ = tick;
        last_click_col_ = col;
        cur_tick_ = tick;
        cur_col_ = col;
        if (!in_.shift) { anchor_tick_ = tick; anchor_col_ = col; }
        select_from_cursor();
        follow_ = false;
        table_drag_ = true;
        if (twice) { // a double click: type into it (a stick / trigger) or switch it (a button)
            table_drag_ = false;
            if (is_axis(kLanes[static_cast<std::size_t>(col)])) begin_edit(std::nullopt);
            else set_buttons(2);
        }
    }
    if (table_drag_) {
        if (in_.left && body.contains(in_.pointer)) {
            std::uint64_t tick = 0;
            int col = -1;
            cell_at(in_.x(), in_.y(), tick, col);
            if (col >= 0 && (tick != cur_tick_ || col != cur_col_)) { cur_tick_ = tick; cur_col_ = col; select_from_cursor(); }
        }
        if (!in_.left) table_drag_ = false;
    }
}

void TasScreen::draw_table(ui::Rect r) {
    table_rect_ = r;
    table_rows_ = std::max(1, static_cast<int>((r.h - kHeadH) / kRowH));
    canvas_.rect(r, kPanelDark);
    canvas_.push_clip(r);
    // header
    canvas_.text("Tick", r.x + 6.f, r.y + 3.f, kSmall, kTextDim);
    for (int c = 0; c < static_cast<int>(kLanes.size()); ++c) {
        const float x = column_x(r, c), w = column_w(c);
        canvas_.text_fit(kLanes[static_cast<std::size_t>(c)].name, x + w * .5f, r.y + 3.f, kSmall, w - 2.f, kTextDim, ui::Align::centre);
        canvas_.rect({x, r.y, 1.f, r.h}, kEdge);
    }
    canvas_.rect({r.x, r.y + kHeadH - 1.f, r.w, 1.f}, kEdge);
    const auto first = static_cast<std::uint64_t>(std::max(0.0, std::floor(table_top_)));
    std::uint16_t sel_buttons = 0;
    const std::uint32_t sel_channels = sel_from_ ? lane_channels(sel_lane_a_, sel_lane_b_, &sel_buttons) : 0;
    (void)sel_channels;
    for (int i = 0; i <= table_rows_; ++i) {
        const std::uint64_t t = first + static_cast<std::uint64_t>(i);
        const float y = r.y + kHeadH + static_cast<float>(i) * kRowH;
        if (y >= r.bottom()) break;
        const bool past_end = t >= info_.length;
        if (t == here()) canvas_.rect({r.x, y, r.w, kRowH}, ui::with_alpha(info_.mode == S3TAS_MODE_RECORD ? kRecord : kPlayhead, .28f));
        else if (view_ && t == info_.tick) canvas_.rect({r.x, y, r.w, kRowH}, ui::with_alpha(kTextDim, .16f)); // the game's tick (held)
        else if (i % 2) canvas_.rect({r.x, y, r.w, kRowH}, ui::with_alpha(kLane, .6f));
        const Colour tick_colour = t < info_.greenzone ? kGood : t >= info_.length ? kTextFaint : kTextDim;
        canvas_.text(std::to_string(t), r.x + 6.f, y + 1.f, 12.f, tick_colour);
        if (std::any_of(markers_.begin(), markers_.end(), [&](const auto& m) { return m.tick == t; })) // a marker's tick (its name: the footer)
            canvas_.diamond(r.x + kTickW - 9.f, y + kRowH * .5f, 4.f, kMarker);
        const S3TasPad* p = t >= rows_from_ && t < rows_from_ + rows_.size() ? &rows_[static_cast<std::size_t>(t - rows_from_)] : nullptr;
        for (int c = 0; c < static_cast<int>(kLanes.size()); ++c) {
            const auto& l = kLanes[static_cast<std::size_t>(c)];
            const float x = column_x(r, c), w = column_w(c);
            const bool selected = sel_from_ && t >= *sel_from_ && t < *sel_to_ && c >= std::min(sel_lane_a_, sel_lane_b_) && c <= std::max(sel_lane_a_, sel_lane_b_);
            if (selected) canvas_.rect({x + 1.f, y, w - 1.f, kRowH}, ui::with_alpha(kText, .16f));
            if (is_axis(l)) {
                const auto v = p ? value_of(*p, l.channel) : 0;
                if (editing_ && t == cur_tick_ && c == cur_col_) continue; // drawn below
                canvas_.text_fit(cell_text(l, v), x + w - 5.f, y + 1.f, 12.f, w - 6.f, past_end ? kTextFaint : v ? (is_trigger(l) ? kTrigger : kCurve) : kTextFaint, ui::Align::right);
            } else {
                const bool on = p && (p->buttons & l.button);
                if (on) canvas_.rect({x + 4.f, y + 2.f, w - 8.f, kRowH - 4.f}, kButtonOn);
                else canvas_.rect({x + w * .5f - 1.f, y + kRowH * .5f - 1.f, 2.f, 2.f}, kTextFaint);
            }
            if (t == cur_tick_ && c == cur_col_) canvas_.frame({x + 1.f, y, w - 1.f, kRowH}, editing_ ? kText : kAccent, 1.5f);
        }
    }
    // the cell being typed into: its text with the caret
    if (editing_ && static_cast<double>(cur_tick_) >= table_top_ && static_cast<double>(cur_tick_) < table_top_ + table_rows_) {
        const float x = column_x(r, cur_col_), w = column_w(cur_col_);
        const float y = r.y + kHeadH + static_cast<float>(static_cast<double>(cur_tick_) - std::floor(table_top_)) * kRowH;
        canvas_.rect({x + 1.f, y, w - 1.f, kRowH}, kButtonDown);
        canvas_.text_fit(cell_.display(), x + 4.f, y + 1.f, 12.f, w - 6.f, kText);
        canvas_.frame({x + 1.f, y, w - 1.f, kRowH}, kText, 1.5f);
    }
    canvas_.pop_clip();
}

// ------------------------------------------------------------------ input
void TasScreen::handle_tas_keys(double seconds) {
    if (in_.hit(VK_F7)) toggle();
    if (in_.hit(VK_F4)) play_pause();
    if (in_.hit(VK_PRIOR)) act(S3TAS_ACT_SPEED_UP);
    if (in_.hit(VK_NEXT)) act(S3TAS_ACT_SPEED_DOWN);
    if (in_.hit(VK_INSERT)) record();
    if (in_.hit(VK_HOME) && !open_) go_to(0);
    // F11: one tick a press; held, ten a second after 0.4 s
    if (in_.hit(VK_F11)) { step(); advance_held_ = 0.0; advance_next_ = .4; }
    else if (in_.key(VK_F11)) {
        advance_held_ += seconds;
        if (advance_held_ >= advance_next_) { step(); advance_next_ += .1; }
    }
}

void TasScreen::toggle_table() {
    if (editing_) commit_edit(0, 0);
    table_ = !table_;
    if (table_) { // the cursor at the playhead (or the selection's start)
        cur_tick_ = anchor_tick_ = sel_from_ ? *sel_from_ : here();
        cur_col_ = anchor_col_ = sel_from_ ? std::min(sel_lane_a_, sel_lane_b_) : 0;
        table_top_ = std::max(0.0, static_cast<double>(cur_tick_) - 4.0);
        select_from_cursor();
    }
}

void TasScreen::handle_keys(double seconds) {
    if (popup_ != Popup::none) return;
    if (table_ && editing_) { handle_table_keys(seconds); return; }
    if (in_.hit(VK_TAB)) { run(Cmd::table); return; }
    const bool ctrl = in_.ctrl, shift = in_.shift;
    if (in_.hit(VK_ESCAPE)) { if (sel_from_ && !table_) { sel_from_.reset(); sel_to_.reset(); } else close(); return; }
    if (ctrl) { // (the right-click menu lists these with their keys: draw_context_menu)
        struct Key { int vk; Cmd cmd, with_shift; };
        static constexpr Key keys[] = {{'Z', Cmd::undo, Cmd::redo}, {'Y', Cmd::redo, Cmd::redo}, {'S', Cmd::save, Cmd::save_new}, {'O', Cmd::open, Cmd::open},
                                       {'B', Cmd::beside, Cmd::beside}, {'P', Cmd::popout, Cmd::popout}, {'E', Cmd::export_demo, Cmd::export_demo},
                                       {'T', Cmd::trim, Cmd::trim}, {'C', Cmd::copy, Cmd::copy}, {'X', Cmd::cut, Cmd::cut_close},
                                       {'V', Cmd::paste, Cmd::paste_insert}, {'I', Cmd::insert_ticks, Cmd::insert_ticks}, {'K', Cmd::clip_save, Cmd::clip_save},
                                       {'L', Cmd::clip_library, Cmd::clip_library}, {'G', Cmd::controller_cam, Cmd::controller_cam},
                                       {'D', Cmd::readout, Cmd::readout}};
        for (const auto& k : keys)
            if (in_.hit(k.vk)) { run(shift ? k.with_shift : k.cmd); return; }
    }
    if (!table_) {
        if (in_.hit('F') && !ctrl) run(Cmd::fit);
        if (in_.hit(VK_HOME)) { view_start_ = 0.0; follow_ = false; }
        if (in_.hit(VK_END)) { view_start_ = std::max(0.0, static_cast<double>(info_.length) - view_len_ * .9); follow_ = false; }
    } else {
        handle_table_keys(seconds);
        if (editing_) return; // a digit started typing
    }
    if (ctrl) return;
    if (in_.hit('M')) { run(Cmd::marker_add); return; }
    if (in_.hit(VK_OEM_4)) { run(Cmd::marker_prev); return; } // [
    if (in_.hit(VK_OEM_6)) { run(Cmd::marker_next); return; } // ]
    if (!sel_from_) return;
    if (in_.hit(VK_DELETE)) run(shift ? Cmd::delete_ticks : Cmd::clear);
    else if (in_.hit('L')) run(Cmd::line);
    else if (in_.hit('S')) run(shift ? Cmd::smooth_more : Cmd::smooth);
    else if (!table_ && in_.hit('0')) run(Cmd::zero);
    else if (!table_ && in_.hit('B')) run(Cmd::toggle_buttons);
    else if (!table_ && in_.hit(VK_OEM_PLUS)) run(Cmd::nudge_up);
    else if (!table_ && in_.hit(VK_OEM_MINUS)) run(Cmd::nudge_down);
}

bool TasScreen::enabled(Cmd c) const {
    if (!session_) return false;
    std::uint16_t buttons = 0;
    const std::uint32_t channels = sel_from_ ? lane_channels(sel_lane_a_, sel_lane_b_, &buttons) : 0;
    const bool axes = (channels & ~static_cast<std::uint32_t>(S3TAS_CH_BUTTONS)) != 0;
    const auto marker_where = [&](bool before) {
        return std::any_of(markers_.begin(), markers_.end(), [&](const auto& m) { return before ? m.tick < here() : m.tick > here(); });
    };
    switch (c) {
    case Cmd::undo: return info_.can_undo != 0;
    case Cmd::redo: return info_.can_redo != 0;
    case Cmd::copy: case Cmd::cut: case Cmd::cut_close: case Cmd::clear: case Cmd::delete_ticks: case Cmd::insert_ticks: case Cmd::clip_save:
        return sel_from_.has_value();
    case Cmd::line: case Cmd::smooth: case Cmd::smooth_more: case Cmd::zero: case Cmd::nudge_up: case Cmd::nudge_down: return axes;
    case Cmd::toggle_buttons: return buttons != 0;
    case Cmd::paste: case Cmd::paste_insert: return !clip_rows_.empty();
    case Cmd::trim: return here() < info_.length;
    case Cmd::rerun: return info_.length > 0;
    case Cmd::go_here: return context_tick_.has_value();
    case Cmd::marker_rename: case Cmd::marker_delete: return marker_target_.has_value();
    case Cmd::marker_prev: return marker_where(true);
    case Cmd::marker_next: return marker_where(false);
    case Cmd::controller_cam: return links.controller_cam && links.set_controller_cam;
    case Cmd::readout: return links.readout && links.set_readout;
    case Cmd::fit: return !table_;
    case Cmd::stitch: return info_.takes >= 2;
    case Cmd::export_demo: return static_cast<bool>(links.export_demo);
    default: return true;
    }
}

// Every action, from its key, a toolbar button or the right-click menu.
void TasScreen::run(Cmd c) {
    if (!enabled(c)) return;
    const auto marker_name = [&](std::uint64_t tick) {
        for (const auto& m : markers_) if (m.tick == tick) return m.name;
        return std::string();
    };
    switch (c) {
    case Cmd::play: play_pause(); break;
    case Cmd::step: step(); break;
    case Cmd::record: record(); break;
    case Cmd::slower: act(S3TAS_ACT_SPEED_DOWN); break;
    case Cmd::faster: act(S3TAS_ACT_SPEED_UP); break;
    case Cmd::start: go_to(0); break;
    case Cmd::rerun: rerun_all(); break;
    case Cmd::go_here:
        if (!go_to(*context_tick_) && *context_tick_ >= info_.tick) message("Going to tick " + std::to_string(*context_tick_));
        follow_ = true;
        break;
    case Cmd::undo: undo(false); break;
    case Cmd::redo: undo(true); break;
    case Cmd::copy: copy_selection(false); break;
    case Cmd::cut: copy_selection(true); break;
    case Cmd::cut_close: ripple_cut(); break;
    case Cmd::paste: paste(false); break;
    case Cmd::paste_insert: paste(true); break;
    case Cmd::trim: trim(); break;
    case Cmd::marker_add: { // (user, 2026-12-13: "let users drop like named markers in the timeline") at the clicked tick, else the playhead
        const auto t = context_tick_.value_or(here());
        const auto had = marker_name(t);
        begin_naming(had.empty() ? Naming::marker_add : Naming::marker_rename, had.empty() ? "Marker " + std::to_string(markers_.size() + 1) : had, t);
        break;
    }
    case Cmd::marker_rename: begin_naming(Naming::marker_rename, marker_name(*marker_target_), *marker_target_); break;
    case Cmd::marker_delete:
        if (session_->set_marker(*marker_target_, "")) message("Marker \"" + marker_name(*marker_target_) + "\" deleted (Ctrl+Z brings it back)");
        break;
    case Cmd::marker_prev: go_marker(-1); break;
    case Cmd::marker_next: go_marker(1); break;
    case Cmd::clip_save: begin_naming(Naming::clip, "Inputs " + std::to_string(*sel_to_ - *sel_from_) + " ticks", 0); break;
    case Cmd::clip_library: open_clips(); break;
    case Cmd::controller_cam: {
        const int next = (links.controller_cam() + 1) % 3;
        const auto why = links.set_controller_cam(next);
        message(!why.empty() ? why : next == 1 ? "Controller cam: Xbox" : next == 2 ? "Controller cam: PlayStation" : "Controller cam off", 1.5);
        break;
    }
    case Cmd::readout: { // ==== TAS HUD ==== the debug readout where the FPS counter goes
        const bool on = !links.readout();
        links.set_readout(on);
        message(on ? "Debug info on (top left)" : "Debug info off", 1.5);
        break;
    }
    case Cmd::fit: fit_view(); follow_ = false; break;
    case Cmd::table: toggle_table(); break;
    case Cmd::beside: layout_ = layout_ == Layout::beside ? Layout::over_game : Layout::beside; break;
    case Cmd::popout: layout_ = layout_ == Layout::window ? Layout::over_game : Layout::window; break;
    case Cmd::hide: close(); break;
    case Cmd::branch:
        session_->api().take_op(session_->handle(), S3TAS_TAKE_BRANCH, S3TAS_NONE, 0, 0, 0);
        message("A copy of the take to try something else (the old one is kept)");
        break;
    case Cmd::stitch: { // this take before the playhead + the next take (or the one before) from the playhead on
        const std::uint32_t other = info_.active + 1 < info_.takes ? info_.active + 1 : info_.active - 1;
        session_->api().take_op(session_->handle(), S3TAS_TAKE_STITCH, info_.active, other, here(), here());
        message("Stitched: take " + std::to_string(info_.active + 1) + " before tick " + std::to_string(here()) + " + take " + std::to_string(other + 1) + " from it");
        break;
    }
    case Cmd::save: case Cmd::save_new: { const auto why = save(c == Cmd::save_new); if (!why.empty()) message(why); break; }
    case Cmd::open: open_list(); break;
    case Cmd::export_demo: export_take(); break;
    default: edit_selection(c); break;
    }
}

// The edits of the selected ticks and lanes.
void TasScreen::edit_selection(Cmd c) {
    if (!sel_from_ || !session_) return;
    std::uint16_t buttons = 0;
    const std::uint32_t channels = lane_channels(sel_lane_a_, sel_lane_b_, &buttons);
    const std::uint32_t axes = channels & ~static_cast<std::uint32_t>(S3TAS_CH_BUTTONS);
    S3TasEdit e{};
    e.from = *sel_from_;
    e.count = *sel_to_ - *sel_from_;
    e.channels = channels;
    e.buttons = buttons;
    switch (c) {
    case Cmd::clear:
        e.op = S3TAS_EDIT_CLEAR;
        if (edit(e)) message("Cleared");
        break;
    case Cmd::delete_ticks:
        e.op = S3TAS_EDIT_DELETE;
        e.channels = S3TAS_CH_ALL;
        if (edit(e)) message("Ticks deleted (later ticks moved back)");
        sel_from_.reset();
        sel_to_.reset();
        break;
    case Cmd::insert_ticks:
        e.op = S3TAS_EDIT_INSERT;
        if (edit(e)) message("Inserted " + std::to_string(e.count) + " empty ticks");
        break;
    case Cmd::line: // a line from the first selected tick's value to the last's, per selected axis
        for (const auto& l : kLanes) {
            if (!(axes & l.channel)) continue;
            const auto rows = session_->rows(info_.active, e.from, e.count);
            if (rows.empty()) continue;
            S3TasEdit line = e;
            line.op = S3TAS_EDIT_LINE;
            line.channels = l.channel;
            line.value0 = value_of(rows.front(), l.channel);
            line.value1 = value_of(rows.back(), l.channel);
            edit(line);
        }
        message("Line across the selection");
        break;
    case Cmd::smooth: case Cmd::smooth_more:
        e.op = S3TAS_EDIT_SMOOTH;
        e.channels = axes;
        e.amount = c == Cmd::smooth_more ? 6.f : 2.f;
        if (edit(e)) message("Smoothed");
        break;
    case Cmd::zero:
        e.op = S3TAS_EDIT_SET;
        e.channels = axes;
        e.value0 = 0;
        if (edit(e)) message("Set to 0");
        break;
    case Cmd::toggle_buttons:
        e.op = S3TAS_EDIT_SET;
        e.channels = S3TAS_CH_BUTTONS;
        e.value0 = 2;
        if (edit(e)) message("Buttons toggled");
        break;
    case Cmd::nudge_up: case Cmd::nudge_down: { // (Shift: fine steps)
        e.op = S3TAS_EDIT_SHIFT;
        e.channels = axes;
        const bool triggers_only = (axes & (S3TAS_CH_LT | S3TAS_CH_RT)) && !(axes & (S3TAS_CH_LX | S3TAS_CH_LY | S3TAS_CH_RX | S3TAS_CH_RY));
        const int step = triggers_only ? (in_.shift ? 1 : 16) : (in_.shift ? 128 : 2048);
        e.value0 = c == Cmd::nudge_up ? step : -step;
        edit(e);
        break;
    }
    default: break;
    }
}

void TasScreen::copy_selection(bool cut) {
    if (!sel_from_ || !session_) return;
    clip_channels_ = lane_channels(sel_lane_a_, sel_lane_b_, &clip_buttons_);
    clip_rows_ = session_->rows(info_.active, *sel_from_, *sel_to_ - *sel_from_);
    if (cut) {
        S3TasEdit e{};
        e.op = S3TAS_EDIT_CLEAR;
        e.channels = clip_channels_;
        e.buttons = clip_buttons_;
        e.from = *sel_from_;
        e.count = *sel_to_ - *sel_from_;
        edit(e);
    }
    message((cut ? "Cut " : "Copied ") + std::to_string(clip_rows_.size()) + " ticks");
}

// (user, 2026-12-13: "add a keybind thats control shift x where it cuts and shifts the timeline back") the selected ticks, every lane,
// to the clipboard and out of the take: the ticks after them move back (Ctrl+Shift+V puts them in again somewhere).
void TasScreen::ripple_cut() {
    if (!sel_from_ || !session_) return;
    S3TasEdit e{};
    e.op = S3TAS_EDIT_DELETE;
    e.channels = S3TAS_CH_ALL;
    e.from = *sel_from_;
    e.count = *sel_to_ - *sel_from_;
    clip_rows_ = session_->rows(info_.active, e.from, e.count);
    clip_channels_ = S3TAS_CH_ALL;
    clip_buttons_ = 0xFFFF;
    if (edit(e)) message("Cut " + std::to_string(clip_rows_.size()) + " ticks and closed the gap (later ticks moved back; Ctrl+Shift+V puts them in)");
    sel_from_.reset();
    sel_to_.reset();
}

// The clipboard at the selection (or the playhead): over the ticks there, only its lanes; or as new ticks (later ticks move on).
void TasScreen::paste(bool insert) {
    if (clip_rows_.empty() || !session_) return;
    S3TasEdit e{};
    e.from = sel_from_ ? *sel_from_ : here();
    e.count = clip_rows_.size();
    const auto rows = insert ? only_channels(clip_rows_, clip_channels_, clip_buttons_) : clip_rows_;
    e.rows = rows.data();
    if (insert) e.op = S3TAS_EDIT_INSERT;
    else {
        e.op = S3TAS_EDIT_PASTE;
        e.channels = clip_channels_;
        e.buttons = clip_buttons_;
    }
    if (edit(e)) message((insert ? "Put in " : "Pasted ") + std::to_string(rows.size()) + " ticks at " + std::to_string(e.from) + (insert ? " (later ticks moved on)" : ""));
}

// (user, 2026-12-13: "make rerun, rerun everything not up to where the scrubber up too") the take from its start to its end (every
// tick's picture kept), then the tick the player was on is shown from its picture: the whole take can be scrubbed without a load.
void TasScreen::rerun_all() {
    if (!session_ || !info_.length) return;
    const auto at = here();
    seek_from_view_ = view_; // (its picture is held while the run goes again)
    view_.reset();
    view_playing_ = false;
    if (!act(S3TAS_ACT_RERUN, static_cast<std::int64_t>(info_.length))) return;
    pending_ = Pending{at, kShowTick};
    message("Running the whole take again from its start (" + std::to_string(info_.length) + " ticks)");
}

// ------------------------------------------------------------------ markers, a typed name, saved inputs
std::optional<std::uint64_t> TasScreen::marker_near(float x) const {
    std::optional<std::uint64_t> best;
    float nearest = 6.f;
    for (const auto& m : markers_)
        if (const float d = std::abs(x_of(static_cast<double>(m.tick)) - x); d <= nearest) { nearest = d; best = m.tick; }
    return best;
}

void TasScreen::go_marker(int direction) {
    const auto at = here();
    const Session::Marker* to = nullptr;
    for (const auto& m : markers_) {
        if (direction < 0 && m.tick < at) to = &m;                 // the last one before
        if (direction > 0 && m.tick > at) { to = &m; break; }      // the first one after
    }
    if (!to) return;
    const auto t = to->tick;
    message("Marker \"" + to->name + "\" (tick " + std::to_string(t) + ")", 1.5);
    go_to(t);
    if (table_) { cur_tick_ = anchor_tick_ = t; select_from_cursor(); table_top_ = std::max(0.0, static_cast<double>(t) - 3.0); }
    else if (static_cast<double>(t) < view_start_ || static_cast<double>(t) > view_start_ + view_len_ * .95) view_start_ = std::max(0.0, static_cast<double>(t) - view_len_ * .2);
    follow_ = false;
}

void TasScreen::begin_naming(Naming n, std::string initial, std::uint64_t tick) {
    naming_ = n;
    naming_tick_ = tick;
    name_edit_.max_length = 40;
    name_edit_.valid_characters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_.,'()+&#!";
    name_edit_.set(initial);
    name_edit_.select_all();
    keys_.clear();
    name_frames_ = 0;
    popup_ = Popup::name;
}

void TasScreen::draw_name_popup() {
    if (++name_frames_ > 2) for (const auto& k : keys_) name_edit_.apply(k, clip_); // (the first frames' keys: the one that opened it)
    keys_.clear();
    const std::string title = naming_ == Naming::clip ? "Save the selected inputs as" : naming_ == Naming::marker_rename
        ? "Rename the marker at tick " + std::to_string(naming_tick_) : "A marker at tick " + std::to_string(naming_tick_);
    const ui::Rect box = centred(shown(), 420.f, 132.f);
    canvas_.rect(box, kPanel);
    canvas_.frame(box, kEdge);
    canvas_.rect({box.x, box.y, box.w, 3.f}, kAccent);
    canvas_.text(title, box.x + 16.f, box.y + 12.f, kText1, kText);
    const ui::Rect field{box.x + 16.f, box.y + 40.f, box.w - 32.f, 26.f};
    canvas_.rect(field, kButtonDown);
    canvas_.frame(field, kText, 1.f);
    canvas_.text_fit(name_edit_.display(), field.x + 8.f, field.y + 6.f, kText1, field.w - 16.f, kText);
    const bool ok = button("name.ok", {box.right() - 220.f, box.bottom() - 36.f, 100.f, 24.f}, "OK  (Enter)") || in_.hit(VK_RETURN);
    const bool cancel = button("name.cancel", {box.right() - 112.f, box.bottom() - 36.f, 96.f, 24.f}, "Cancel  (Esc)") || in_.hit(VK_ESCAPE);
    if (cancel) { popup_ = Popup::none; return; }
    if (!ok) return;
    std::string name = name_edit_.text();
    while (!name.empty() && name.back() == ' ') name.pop_back();
    while (!name.empty() && name.front() == ' ') name.erase(name.begin());
    if (name.empty()) { message("Type a name first"); return; }
    popup_ = Popup::none;
    if (naming_ == Naming::clip) { save_clip(name); return; }
    if (session_ && session_->set_marker(naming_tick_, name)) message("Marker \"" + name + "\" at tick " + std::to_string(naming_tick_) + " ([ and ] go from marker to marker)");
}

std::filesystem::path TasScreen::clips_dir() const { return links.runs_dir / "inputs"; }

// (user, 2026-12-13: "all a user to save section of inputs as alot skate 3 is kinda the same shi") the selected ticks' inputs (only the
// selected lanes; the others neutral) into <tas-runs>\inputs\<name>.s3tasclip
void TasScreen::save_clip(const std::string& name) {
    if (!sel_from_ || !session_) { message("Select the ticks to save first"); return; }
    InputClip c;
    c.channels = lane_channels(sel_lane_a_, sel_lane_b_, &c.buttons);
    if (!(c.channels & S3TAS_CH_BUTTONS)) c.buttons = 0;
    c.rows = only_channels(session_->rows(info_.active, *sel_from_, *sel_to_ - *sel_from_), c.channels, c.buttons);
    if (c.rows.empty()) { message("Nothing there to save (past the take's end)"); return; }
    std::string stem = name;
    for (auto& ch : stem) if (!std::isalnum(static_cast<unsigned char>(ch)) && ch != '-' && ch != '_' && ch != ' ') ch = '-';
    std::error_code ec;
    skate3::io::create_directories(clips_dir(), ec);
    auto path = clips_dir() / (stem + ".s3tasclip");
    for (int n = 2; skate3::io::exists(path) && n < 1000; ++n) path = clips_dir() / (stem + "-" + std::to_string(n) + ".s3tasclip");
    auto part = path;
    part += ".part";
    {
        skate3::io::ofstream out(part, std::ios::binary | std::ios::trunc);
        const auto text = write_input_clip(c);
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        if (!out) { message("Cannot write " + path.string()); return; }
    }
    skate3::io::rename(part, path, ec);
    if (ec) { message("Cannot write " + path.string() + ": " + ec.message()); return; }
    std::cout << "TAS saved inputs " << path.string() << " (" << c.rows.size() << " ticks)\n";
    message("Saved " + std::to_string(c.rows.size()) + " ticks of inputs as \"" + utf8_of(path.stem()) + "\" (Ctrl+L puts them in)");
}

void TasScreen::open_clips() {
    clips_.clear();
    clips_first_ = 0;
    std::vector<std::pair<std::filesystem::file_time_type, ClipEntry>> found;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(clips_dir(), ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code fe;
        if (!it->is_regular_file(fe) || it->path().extension() != ".s3tasclip") continue;
        ClipEntry c{it->path(), utf8_of(it->path().stem()), 0};
        skate3::io::ifstream in(it->path(), std::ios::binary);
        std::string line;
        for (int i = 0; i < 3 && std::getline(in, line); ++i)
            if (line.rfind("ticks ", 0) == 0) c.ticks = std::strtoull(line.c_str() + 6, nullptr, 10);
        found.emplace_back(it->last_write_time(fe), std::move(c));
    }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (auto& f : found) clips_.push_back(std::move(f.second));
    popup_ = Popup::clips;
}

void TasScreen::use_clip(std::size_t index, bool insert) {
    if (index >= clips_.size() || !session_) return;
    skate3::io::ifstream in(clips_[index].path, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), {});
    InputClip c;
    std::string why;
    if (!read_input_clip(text, c, &why)) { message(clips_[index].name + ": " + why); return; }
    if (c.rows.empty()) { message(clips_[index].name + " has no ticks"); return; }
    S3TasEdit e{};
    e.from = sel_from_ ? *sel_from_ : here();
    e.count = c.rows.size();
    e.rows = c.rows.data();
    if (insert) e.op = S3TAS_EDIT_INSERT;
    else {
        e.op = S3TAS_EDIT_PASTE;
        e.channels = c.channels;
        e.buttons = c.buttons;
    }
    popup_ = Popup::none;
    if (edit(e)) message("\"" + clips_[index].name + "\": " + std::to_string(c.rows.size()) + " ticks " + (insert ? "put in" : "written over the ticks") + " at " + std::to_string(e.from));
}

void TasScreen::draw_clips() {
    const ui::Rect box = centred(shown(), 560.f, 400.f);
    canvas_.rect(box, kPanel);
    canvas_.frame(box, kEdge);
    canvas_.rect({box.x, box.y, box.w, 3.f}, kAccent);
    const auto at = sel_from_ ? *sel_from_ : here();
    canvas_.text("Saved inputs", box.x + 16.f, box.y + 12.f, 17.f, kText);
    canvas_.text("at tick " + std::to_string(at) + ":  Put in = new ticks (later ones move on),  Over = over the ticks there", box.x + 16.f, box.y + 36.f, 11.f, kTextDim);
    ui::Rect r = box.inset(16.f, 56.f);
    const std::size_t rows = static_cast<std::size_t>(std::max(1.f, (box.bottom() - 46.f - r.y) / 30.f));
    if (in_.wheel != 0.f && box.contains(in_.pointer)) {
        const auto most = clips_.size() > rows ? clips_.size() - rows : 0;
        clips_first_ = static_cast<std::size_t>(std::clamp<long long>(static_cast<long long>(clips_first_) - static_cast<long long>(in_.wheel), 0, static_cast<long long>(most)));
    }
    if (clips_.empty()) {
        canvas_.text("None yet: select ticks (and lanes), then Ctrl+K saves their inputs.", r.x, r.y, kSmall, kTextDim);
        canvas_.text_fit(clips_dir().string(), r.x, r.y + 20.f, 11.f, r.w, kTextFaint);
    }
    for (std::size_t i = clips_first_; i < clips_.size() && i < clips_first_ + rows; ++i) {
        const float y = r.y + static_cast<float>(i - clips_first_) * 30.f;
        const auto& c = clips_[i];
        canvas_.rect({r.x, y, r.w, 26.f}, kButton);
        canvas_.text_fit(c.name + "   (" + std::to_string(c.ticks) + " ticks)", r.x + 8.f, y + 6.f, kSmall, r.w - 150.f, kText);
        if (button("clip.in." + std::to_string(i), {r.right() - 136.f, y + 2.f, 66.f, 22.f}, "Put in")) { use_clip(i, true); return; }
        if (button("clip.over." + std::to_string(i), {r.right() - 66.f, y + 2.f, 62.f, 22.f}, "Over")) { use_clip(i, false); return; }
    }
    if (button("clips.cancel", {box.right() - 116.f, box.bottom() - 34.f, 100.f, 24.f}, "Close") || in_.hit(VK_ESCAPE)) popup_ = Popup::none;
}

// ------------------------------------------------------------------ the right-click menu: every action with its key
void TasScreen::open_context(std::optional<std::uint64_t> tick) {
    popup_ = Popup::context;
    context_at_ = {in_.x(), in_.y()};
    context_opened_ = clock_;
    context_tick_ = tick;
    drag_ = Drag::none;
    table_drag_ = false;
    marker_target_.reset();
    if (!table_ && (ruler_.contains(in_.pointer) || lanes_area_.contains(in_.pointer))) marker_target_ = marker_near(in_.x());
    for (const auto t : {tick.value_or(here()), here()}) // (else the one on the clicked tick, or on the playhead)
        if (!marker_target_)
            for (const auto& m : markers_) if (m.tick == t) marker_target_ = t;
}

void TasScreen::draw_context_menu() {
    struct Item { const char* group; Cmd cmd; const char* label; const char* keys; };
    static constexpr Item kItems[] = {
        {"Playback", Cmd::play, "Play / Pause", "F4"},
        {"Playback", Cmd::step, "One tick on", "F11"},
        {"Playback", Cmd::record, "Record", "Insert"},
        {"Playback", Cmd::slower, "Slower", "PgDn"},
        {"Playback", Cmd::faster, "Faster", "PgUp"},
        {"Playback", Cmd::start, "Back to tick 0", "Start"},
        {"Playback", Cmd::go_here, "Go to this tick", "Ctrl+click"},
        {"Playback", Cmd::rerun, "Re-run the whole take", "Re-run"},
        {"Edit", Cmd::undo, "Undo", "Ctrl+Z"},
        {"Edit", Cmd::redo, "Redo", "Ctrl+Y"},
        {"Edit", Cmd::copy, "Copy", "Ctrl+C"},
        {"Edit", Cmd::cut, "Cut (the ticks left empty)", "Ctrl+X"},
        {"Edit", Cmd::cut_close, "Cut and close the gap", "Ctrl+Shift+X"},
        {"Edit", Cmd::paste, "Paste over", "Ctrl+V"},
        {"Edit", Cmd::paste_insert, "Paste as new ticks", "Ctrl+Shift+V"},
        {"Edit", Cmd::clear, "Clear", "Del"},
        {"Edit", Cmd::delete_ticks, "Delete the ticks", "Shift+Del"},
        {"Edit", Cmd::insert_ticks, "Insert empty ticks", "Ctrl+I"},
        {"Edit", Cmd::line, "Straight line", "L"},
        {"Edit", Cmd::smooth, "Smooth", "S"},
        {"Edit", Cmd::smooth_more, "Smooth more", "Shift+S"},
        {"Edit", Cmd::zero, "Sticks / triggers to 0", "0"},
        {"Edit", Cmd::nudge_up, "Nudge up", "+"},
        {"Edit", Cmd::nudge_down, "Nudge down", "-"},
        {"Edit", Cmd::toggle_buttons, "Toggle the buttons", "B"},
        {"Edit", Cmd::trim, "Trim: the take ends here", "Ctrl+T"},
        {"Markers", Cmd::marker_add, "Add a marker", "M"},
        {"Markers", Cmd::marker_rename, "Rename the marker", ""},
        {"Markers", Cmd::marker_delete, "Delete the marker", ""},
        {"Markers", Cmd::marker_prev, "Previous marker", "["},
        {"Markers", Cmd::marker_next, "Next marker", "]"},
        {"Saved inputs", Cmd::clip_save, "Save the selection's inputs", "Ctrl+K"},
        {"Saved inputs", Cmd::clip_library, "Put in saved inputs", "Ctrl+L"},
        {"View", Cmd::controller_cam, "Controller cam", "Ctrl+G"},
        {"View", Cmd::readout, "Debug info", "Ctrl+D"},
        {"View", Cmd::fit, "Fit the take", "F"},
        {"View", Cmd::table, "Table / Graph", "Tab"},
        {"View", Cmd::beside, "Beside the game", "Ctrl+B"},
        {"View", Cmd::popout, "Pop out", "Ctrl+P"},
        {"View", Cmd::hide, "Hide the editor", "F7"},
        {"Takes and files", Cmd::branch, "Branch (a copy of the take)", "Branch"},
        {"Takes and files", Cmd::stitch, "Stitch with the next take", "Stitch"},
        {"Takes and files", Cmd::save, "Save", "Ctrl+S"},
        {"Takes and files", Cmd::save_new, "Save new", "Ctrl+Shift+S"},
        {"Takes and files", Cmd::open, "Open", "Ctrl+O"},
        {"Takes and files", Cmd::export_demo, "Export a demo", "Ctrl+E"},
    };
    const auto marker_name = [&]() -> std::string {
        if (marker_target_) for (const auto& m : markers_) if (m.tick == *marker_target_) return " \"" + m.name + "\"";
        return {};
    };
    const auto label_of = [&](const Item& it) -> std::string {
        switch (it.cmd) {
        case Cmd::play: return (view_ ? view_playing_ : !info_.paused) ? "Pause" : "Play";
        case Cmd::record: return info_.mode == S3TAS_MODE_RECORD ? "Stop recording" : "Record";
        case Cmd::go_here: return context_tick_ ? "Go to tick " + std::to_string(*context_tick_) : it.label;
        case Cmd::marker_add: return context_tick_ ? "Add a marker at tick " + std::to_string(*context_tick_) : "Add a marker at the playhead";
        case Cmd::marker_rename: return "Rename the marker" + marker_name();
        case Cmd::marker_delete: return "Delete the marker" + marker_name();
        case Cmd::controller_cam: {
            const int cam = links.controller_cam ? links.controller_cam() : 0;
            return std::string("Controller cam: ") + (cam == 1 ? "Xbox" : cam == 2 ? "PlayStation" : "off");
        }
        case Cmd::readout: return std::string("Debug info: ") + (links.readout && links.readout() ? "on" : "off");
        case Cmd::table: return table_ ? "Graph view" : "Table view";
        case Cmd::beside: return layout_ == Layout::beside ? "Over the game" : "Beside the game";
        case Cmd::popout: return layout_ == Layout::window ? "Back into the game's window" : "Pop out into its own window";
        default: return it.label;
        }
    };
    // columns of whole groups, as many as the shown part of the canvas needs
    const ui::Rect s = shown();
    constexpr float kRow = 19.f, kHead = 21.f, kColW = 286.f;
    struct Placed { const Item* item; float x, y; }; // item null: a group's heading
    std::vector<Placed> placed;
    std::vector<const char*> heads;
    float col = 0.f, y = 0.f, tallest = 0.f;
    const float limit = s.h - 16.f;
    for (std::size_t i = 0; i < std::size(kItems);) {
        std::size_t j = i;
        while (j < std::size(kItems) && std::string_view(kItems[j].group) == kItems[i].group) ++j;
        const float h = kHead + static_cast<float>(j - i) * kRow;
        if (y > 0.f && y + h > limit) { col += 1.f; y = 0.f; }
        placed.push_back({nullptr, col * kColW, y});
        heads.push_back(kItems[i].group);
        y += kHead;
        for (std::size_t k = i; k < j; ++k, y += kRow) placed.push_back({&kItems[k], col * kColW, y});
        tallest = std::max(tallest, y);
        y += 4.f;
        i = j;
    }
    const float w = (col + 1.f) * kColW + 8.f, h = tallest + 8.f;
    const ui::Rect box{std::clamp(context_at_[0], s.x + 4.f, std::max(s.x + 4.f, s.right() - w - 4.f)),
                       std::clamp(context_at_[1], s.y + 4.f, std::max(s.y + 4.f, s.bottom() - h - 4.f)), w, h};
    canvas_.rect(box, kPanelDark);
    canvas_.frame(box, kEdge);
    std::optional<Cmd> chosen;
    std::size_t head = 0;
    for (const auto& p : placed) {
        const float x = box.x + 4.f + p.x, top = box.y + 4.f + p.y;
        if (!p.item) {
            canvas_.text(heads[head++], x + 6.f, top + 4.f, 11.f, kAccent);
            continue;
        }
        const ui::Rect row{x, top, kColW - 4.f, kRow};
        const bool on = enabled(p.item->cmd), hot = on && row.contains(in_.pointer);
        if (hot) canvas_.rect(row, kButtonHot);
        canvas_.text_fit(label_of(*p.item), row.x + 8.f, row.y + 3.f, kSmall, row.w - 104.f, on ? kText : kTextFaint);
        canvas_.text_fit(p.item->keys, row.right() - 6.f, row.y + 4.f, 11.f, 96.f, on ? kTextDim : kTextFaint, ui::Align::right);
        if (hot && (in_.left_pressed || in_.right_pressed) && clock_ != context_opened_) chosen = p.item->cmd;
    }
    const bool pressed_outside = (in_.left_pressed || in_.right_pressed) && clock_ != context_opened_ && !box.contains(in_.pointer);
    if (chosen) {
        popup_ = Popup::none;
        run(*chosen);
    } else if (pressed_outside || in_.hit(VK_ESCAPE)) popup_ = Popup::none;
    if (popup_ != Popup::context) { context_tick_.reset(); marker_target_.reset(); }
}

void TasScreen::handle_mouse() {
    if (popup_ != Popup::none) return;
    const bool over_lanes = lanes_area_.contains(in_.pointer), over_ruler = ruler_.contains(in_.pointer);
    // zoom (wheel) about the pointer, pan (Shift+wheel or a middle drag)
    if (in_.wheel != 0.f && (over_lanes || over_ruler)) {
        if (in_.shift) view_start_ = std::max(0.0, view_start_ - static_cast<double>(in_.wheel) * view_len_ * .1);
        else {
            const double at = tick_of(in_.x());
            const double factor = std::pow(0.85, static_cast<double>(in_.wheel));
            view_len_ = std::clamp(view_len_ * factor, 20.0, 60.0 * 60.0 * 60.0);
            view_start_ = std::max(0.0, at - (at - view_start_) * factor);
        }
        follow_ = false;
    }
    if (in_.middle_pressed && over_lanes) { drag_ = Drag::pan; last_x_ = in_.x(); }
    if (drag_ == Drag::pan) {
        view_start_ = std::max(0.0, view_start_ - static_cast<double>(in_.x() - last_x_) / std::max(lanes_area_.w, 1.f) * view_len_);
        last_x_ = in_.x();
        follow_ = false;
        if (!in_.middle) drag_ = Drag::none;
        return;
    }
    const auto tick_here = [&] { return static_cast<std::uint64_t>(std::max(0.0, std::floor(tick_of(in_.x())))); };
    // a right click on the ruler or the panel around the lanes: the menu of every action (on the lanes: below, after a right-drag)
    if (in_.right_pressed && drag_ == Drag::none && !over_lanes && (over_ruler || panel_.contains(in_.pointer))) {
        open_context(over_ruler ? std::optional<std::uint64_t>(tick_here()) : std::nullopt);
        return;
    }
    // the ruler: scrub. Behind the game the kept pictures follow the mouse at once (the game holds); let go: there (a kept picture,
    // or the game runs on to a tick ahead / goes back for real to one never shown). A marker near the pointer pulls it to its tick.
    if (in_.left_pressed && over_ruler && drag_ == Drag::none) { drag_ = Drag::scrub; }
    if (drag_ == Drag::scrub) {
        const auto t = marker_near(in_.x()).value_or(tick_here());
        if (in_.left_released || !in_.left) {
            if (!go_to(t) && t >= info_.tick) message("Going to tick " + std::to_string(t));
            follow_ = true;
            drag_ = Drag::none;
        } else if (can_view(t)) {
            if (!view_ && !info_.paused) act(S3TAS_ACT_PAUSE);
            view_ = t;
            view_playing_ = false;
        } else if (t >= info_.tick) view_.reset();
        return;
    }
    // right-drag (or Shift + left-drag): select ticks over lanes
    if ((in_.right_pressed || (in_.left_pressed && in_.shift)) && over_lanes && drag_ == Drag::none) {
        sel_before_from_ = sel_from_;
        sel_before_to_ = sel_to_;
        sel_before_a_ = sel_lane_a_;
        sel_before_b_ = sel_lane_b_;
        drag_ = Drag::select;
        drag_lane_ = lane_at(in_.y());
        press_x_ = in_.x();
        press_y_ = in_.y();
        sel_lane_a_ = sel_lane_b_ = std::max(0, drag_lane_);
        sel_from_ = tick_here();
        sel_to_ = *sel_from_ + 1;
    }
    if (drag_ == Drag::select) {
        const auto a = static_cast<std::uint64_t>(std::max(0.0, std::floor(tick_of(std::min(press_x_, in_.x())))));
        const auto b = static_cast<std::uint64_t>(std::max(0.0, std::floor(tick_of(std::max(press_x_, in_.x()))))) + 1;
        sel_from_ = a;
        sel_to_ = b;
        if (const int lane = lane_at(in_.y()); lane >= 0) sel_lane_b_ = lane;
        if (!in_.right && !in_.left) {
            drag_ = Drag::none;
            if (std::abs(in_.x() - press_x_) < 3.f && std::abs(in_.y() - press_y_) < 3.f && in_.right_released) {
                // a right click: the menu of every action (user, 2026-12-13). Inside the selection it stays; elsewhere none.
                const auto t = tick_here();
                const int lane = lane_at(in_.y());
                const bool inside = sel_before_from_ && t >= *sel_before_from_ && t < *sel_before_to_ && lane >= std::min(sel_before_a_, sel_before_b_) &&
                                    lane <= std::max(sel_before_a_, sel_before_b_);
                if (inside) { sel_from_ = sel_before_from_; sel_to_ = sel_before_to_; sel_lane_a_ = sel_before_a_; sel_lane_b_ = sel_before_b_; }
                else { sel_from_.reset(); sel_to_.reset(); }
                open_context(t);
            }
        }
        return;
    }
    // left-drag on a stick / trigger: draw its values; on a button: paint it on / off
    if (in_.left_pressed && over_lanes && drag_ == Drag::none && !in_.ctrl) {
        const int lane = lane_at(in_.y());
        if (lane >= 0) {
            drag_lane_ = lane;
            const auto& l = kLanes[static_cast<std::size_t>(lane)];
            const auto t = tick_here();
            last_x_ = in_.x();
            last_y_ = in_.y();
            if (is_axis(l)) { drag_ = Drag::draw; drawn_.clear(); }
            else {
                drag_ = Drag::paint;
                paint_from_ = paint_to_ = t;
                bool was = false;
                if (t >= rows_from_ && t < rows_from_ + rows_.size()) was = (rows_[static_cast<std::size_t>(t - rows_from_)].buttons & l.button) != 0;
                paint_on_ = !was;
            }
        }
    }
    if (drag_ == Drag::draw && drag_lane_ >= 0) {
        const auto& l = kLanes[static_cast<std::size_t>(drag_lane_)];
        const ui::Rect lr = lane_rects_[static_cast<std::size_t>(drag_lane_)];
        const auto value_at = [&](float y) {
            if (is_trigger(l)) return static_cast<std::int32_t>(std::lround(std::clamp((lr.bottom() - 1.f - y) / (lr.h - 2.f), 0.f, 1.f) * 255.f));
            return static_cast<std::int32_t>(std::lround(std::clamp((lr.y + lr.h * .5f - y) / (lr.h * .5f - 1.f), -1.f, 1.f) * 32767.f));
        };
        // every tick between the last pointer and this one gets a value on the line between them
        const double t0 = tick_of(last_x_), t1 = tick_of(in_.x());
        const auto a = static_cast<std::int64_t>(std::floor(std::min(t0, t1))), b = static_cast<std::int64_t>(std::floor(std::max(t0, t1)));
        for (std::int64_t t = std::max<std::int64_t>(a, 0); t <= b; ++t) {
            const double u = b > a ? static_cast<double>(t - a) / static_cast<double>(b - a) : 1.0;
            const float y = t1 >= t0 ? last_y_ + (in_.y() - last_y_) * static_cast<float>(u) : in_.y() + (last_y_ - in_.y()) * static_cast<float>(u);
            const auto v = value_at(y);
            auto it = std::find_if(drawn_.begin(), drawn_.end(), [&](const auto& p) { return p.first == static_cast<std::uint64_t>(t); });
            if (it == drawn_.end()) drawn_.emplace_back(static_cast<std::uint64_t>(t), v);
            else it->second = v;
        }
        last_x_ = in_.x();
        last_y_ = in_.y();
        if (!in_.left) { // the stroke as one edit: a paste of its ticks, only that lane
            drag_ = Drag::none;
            if (!drawn_.empty() && session_) {
                std::sort(drawn_.begin(), drawn_.end());
                const std::uint64_t from = drawn_.front().first, to = drawn_.back().first + 1;
                auto rows = session_->rows(info_.active, from, to - from);
                rows.resize(static_cast<std::size_t>(to - from), S3TasPad{});
                // ticks the pointer skipped (a fast stroke): the line between their neighbours
                std::size_t k = 0;
                for (std::uint64_t t = from; t < to; ++t) {
                    while (k + 1 < drawn_.size() && drawn_[k + 1].first <= t) ++k;
                    std::int32_t v = drawn_[k].second;
                    if (drawn_[k].first != t && k + 1 < drawn_.size()) {
                        const double u = static_cast<double>(t - drawn_[k].first) / static_cast<double>(drawn_[k + 1].first - drawn_[k].first);
                        v = static_cast<std::int32_t>(std::lround(drawn_[k].second + (drawn_[k + 1].second - drawn_[k].second) * u));
                    }
                    set_value(rows[static_cast<std::size_t>(t - from)], l.channel, v);
                }
                S3TasEdit e{};
                e.op = S3TAS_EDIT_PASTE;
                e.channels = l.channel;
                e.from = from;
                e.count = to - from;
                e.rows = rows.data();
                edit(e);
            }
            drawn_.clear();
        }
        return;
    }
    if (drag_ == Drag::paint && drag_lane_ >= 0) {
        paint_to_ = tick_here();
        if (!in_.left) {
            drag_ = Drag::none;
            const auto& l = kLanes[static_cast<std::size_t>(drag_lane_)];
            S3TasEdit e{};
            e.op = S3TAS_EDIT_SET;
            e.channels = S3TAS_CH_BUTTONS;
            e.buttons = l.button;
            e.from = std::min(paint_from_, paint_to_);
            e.count = std::max(paint_from_, paint_to_) - e.from + 1;
            e.value0 = paint_on_ ? 1 : 0;
            edit(e);
        }
        return;
    }
    // Ctrl + click on a lane: the playhead there (seek)
    if (in_.left_pressed && in_.ctrl && over_lanes) {
        go_to(tick_here());
        follow_ = true;
    }
}

} // namespace skate3::tas
