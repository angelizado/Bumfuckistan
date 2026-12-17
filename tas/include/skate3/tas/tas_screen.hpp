// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== TAS ==== The TAS tools' screen (HOST, Community Edition; docs/TAS.md): the status bar over a TAS run, and the editor (F7): the
// graph (below) or the table (Tab; user, 2026-12-03: "it would also be nice to actually be able to type like in a table the inputs per tick"):
// a row a tick, a column a stick / trigger / button, values typed into the cells (assets::TextEdit through the window's key queue, the
// project's one typing framework). The graph:
// the active take's inputs over the ticks, sticks and triggers as curves and the buttons as bars, edited with the mouse and keyboard,
// the playhead the game's tick (a click on the ruler seeks there: the run is re-run to it). Drawn with the Advanced Editor's kit
// (replay/studio ui.hpp) in the front end's font. Every change goes through the TAS core (core_abi.h); without the core (no TAS mod)
// the screen only says why.
#include "skate3/assets/text_edit.hpp"
#include "skate3/render/ui.hpp"
#include "skate3/replay/studio/ui.hpp"
#include "skate3/tas/core_loader.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <utility>
#include <string>
#include <vector>

namespace skate3::assets { struct AptFontBinding; }

namespace skate3::tas {

namespace ui = replay::studio::ui;

// What the screen asks of the game.
struct TasLinks {
    std::function<std::string()> new_run;                                 // a new TAS run from the skater's spot ("" = it starts)
    std::function<std::string(const std::filesystem::path&)> open_file;   // a .s3tas: its run starts ("" = it opens)
    // the active take as an .s3demo ("" = written); `clip`: only these ticks shown [from, to) (a selection: the demo trimmed to it; the
    // ticks before it run unseen when it plays, the ones after it are left out)
    std::function<std::string(const std::filesystem::path&, std::optional<std::pair<std::uint64_t, std::uint64_t>> clip)> export_demo;
    std::function<void()> close_tas;                                      // back to the player's own game
    std::filesystem::path runs_dir;                                       // where .s3tas files are saved and opened from
    std::filesystem::path demos_dir;                                      // where exported demos go
    std::string unavailable;                                              // why the TAS cannot be used ("": it can)
    std::function<std::string()> status;                                  // a line from the game for the bar (the party's standings)
    // ==== TAS scrubbing ==== the game kept a picture of this playhead from a run of the inputs as they are now: going back there needs
    // no load (the picture is shown, the game holds where it is)
    std::function<bool(std::uint64_t)> has_view;
    // ==== TAS controller cam ==== (user, 2026-12-13: "allow the user to toggle on a controller cam") the controller over the game with the
    // inputs of the tick on screen (the Replay Editor's controller cam): 0 off, 1 Xbox, 2 PlayStation; set returns a line ("" = none)
    std::function<int()> controller_cam;
    std::function<std::string(int)> set_controller_cam;
    // ==== TAS HUD ==== (user, 2026-12-16: "i want some debug info") the readout where the FPS counter goes: on / off (Ctrl+D)
    std::function<bool()> readout;
    std::function<void(bool)> set_readout;
};

class TasScreen {
public:
    TasLinks links;
    const assets::AptFontBinding* font = nullptr; // the front end's "Futura Std Medium"

    // The TAS run's session (nullptr: no TAS run) and the file it was opened from / saved to (empty: not saved yet).
    void set_session(Session* session, std::filesystem::path file);
    Session* session() const { return session_; }
    const std::filesystem::path& file() const { return file_; }

    bool is_open() const { return open_; }
    void open();
    void close();
    void toggle() { if (open_) close(); else open(); }
    // the timeline's view: the first tick shown and how many (kept across the run's restarts)
    std::pair<double, double> view() const { return {view_start_, view_len_}; }
    void set_view(double start, double length) { view_start_ = start; view_len_ = length; follow_ = false; }
    // the editor has the keyboard (the game's own keys are not read meanwhile)
    bool captures_keys() const { return open_; }
    // the start page or the editor is up: the mouse is the screen's (the host shows the cursor and lets a Mouse Lock go)
    bool wants_mouse() const { return open_; }
    // a frame the host does not run the screen in (its frame() not called): nothing of the last frame stays on screen
    void idle() { canvas_.begin(w_, font); }
    // a table cell is being typed into: the host turns the window's text queue on and hands its keys over (text_keys) before frame()
    bool typing() const { return editing_ || popup_ == Popup::name; }
    void text_keys(std::vector<assets::TextKey> keys, assets::TextClipboard clipboard) { keys_ = std::move(keys); clip_ = std::move(clipboard); }
    bool table() const { return table_; }
    // ==== TAS scrubbing ==== (user, 2026-12-03: "scrubbing the timeline makes it so it sometimes loads which is really anoyying") the
    // playhead behind the game: the host shows the kept picture of this tick instead of the game's own, and the game holds. Play runs the
    // pictures on to the game's tick and the game goes on from there; only inputs changed behind the game (or a tick never shown) make
    // the game go back for real (a load).
    std::optional<std::uint64_t> view_tick() const { return view_; }
    // An action asked for at a viewed tick (Record, or Play after inputs changed): the game goes there first (the run starts again: the
    // host carries this into the new run's screen), then the action (S3TAS_ACT_RECORD / S3TAS_ACT_RESUME) at that tick.
    struct Pending { std::uint64_t tick = 0; std::uint32_t action = 0; };
    // Pending action: once a seek is over, show the kept picture of `tick` (Re-run: the whole take runs again, the player stays where
    // they were)
    static constexpr std::uint32_t kShowTick = 0x100;
    std::optional<Pending> pending() const { return pending_; }
    void set_pending(std::optional<Pending> p) { pending_ = p; }
    // A seek under way (the host, from the core's control: the tick it runs to; nullopt: none): the bar shows its progress.
    void set_seek(std::optional<std::uint64_t> target) { seek_target_ = target; }
    // The viewed tick a seek just left (the host holds its picture while the seek runs), once.
    std::optional<std::uint64_t> take_seek_from_view() { return std::exchange(seek_from_view_, std::nullopt); }

    // ==== TAS tools: layouts ==== (user, 2026-12-03: "could we make it so you can pop out the UI into a different window so you can see
    // your full screen while tassing" / "for people with 1 moniter/ wanting to keep it in window allow a smaller render thing so you can
    // see the fullscreen and the tas ui at the same time"): the editor over the game (as it was), BESIDE it (one window: the game's
    // picture made smaller above the editor, the editor at the window's resolution) or in its own WINDOW (popped out). The host draws
    // and feeds the screen accordingly; the bar's Beside / Pop out buttons (Ctrl+B / Ctrl+P) ask for a layout.
    enum class Layout : std::uint8_t { over_game, beside, window };
    Layout layout() const { return layout_; }
    void set_layout(Layout l) { layout_ = l; }
    // The surface the screen is drawn on, width / height (beside: the game's window; window: the popped-out window). Unused over the game.
    void set_surface_aspect(float aspect) { surface_aspect_ = aspect; }
    static constexpr float kWindowBand = 392.f + 30.f; // the popped-out window: the editor and the bar above it (UI units)
    // The part of the canvas (UI units) that fills the surface: all of it, or (window) the bar and the editor.
    ui::Rect shown() const;
    // Beside: where the game picture goes in the window (0..1: x0, y0, x1, y1): above the bar and the editor.
    std::array<float, 4> game_area() const;
    std::array<float, 4> background() const; // the surface's colour around the picture / behind the editor
    float editor_top() const { return panel_.y; } // the editor's top edge over the game (UI units, 720 high)
    float bar_bottom() const { return bar_bottom_; } // ==== TAS HUD ==== the bar's bottom edge while it is at the top (else 0)

    // One displayed frame: the mouse and keyboard; draws the status bar (a TAS run) and the editor (open).
    void frame(const ui::Input&, double seconds);
    void render(std::vector<render::UiVertex>&, std::vector<render::UiBatch>&) const;
    // The frame's triangles with shown() filling the surface (clip space of the surface).
    void render_shown(std::vector<render::UiVertex>&, std::vector<render::UiBatch>&) const;
    void message(std::string text, double seconds = 3.0);

    // Saves the project (as_new: to a new file). "" = saved, else why not.
    std::string save(bool as_new);
    // Test hook (hidden runs have no keyboard or mouse): "F:command;..." at editor frames F, as the Advanced Editor's SKATE3_STUDIO_INPUT
    // (key=K / key=CTRL+S, hold=K/N, click=x,y, drag=x0,y0,x1,y1,N, rdrag=..., wheel=N, open, close). Frames count from the screen's first.
    void set_script(std::string script);
    std::string trace_line() const;

private:
    struct LaneDef { const char* name; std::uint32_t channel; std::uint16_t button; float height; };
    enum class Drag { none, draw, paint, select, pan, scrub };
    enum class Popup { none, open_list, start, context, name, clips };
    // Every action of the editor (user, 2026-12-13: "allow a user to right click to pull up a context menu that has all the stuff you can
    // do in keybinds, including displaying the keybinds next to the thing in the menu"): the keys and the right-click menu run these.
    enum class Cmd : std::uint8_t {
        play, step, record, slower, faster, start, rerun, go_here,
        undo, redo, copy, cut, cut_close, paste, paste_insert, clear, delete_ticks, insert_ticks, line, smooth, smooth_more, zero, nudge_up,
        nudge_down, toggle_buttons, trim,
        marker_add, marker_rename, marker_delete, marker_prev, marker_next,
        clip_save, clip_library,
        controller_cam, readout, fit, table, beside, popout, hide,
        branch, stitch, save, save_new, open, export_demo
    };
    enum class Naming : std::uint8_t { marker_add, marker_rename, clip };

    void place_panels(); // the panel, toolbar, ruler and lanes on the canvas
    void draw_bar();
    void draw_start_page();
    void draw_editor();
    void draw_toolbar(ui::Rect r);
    void draw_ruler(ui::Rect r);
    void draw_lanes();
    void draw_footer(ui::Rect r);
    void draw_open_list();
    bool button(std::string_view id, const ui::Rect&, std::string_view label, bool on = false, bool enabled = true);
    std::uint32_t wid(std::string_view id) const;
    void handle_tas_keys(double seconds); // F7 F4 F11 PgUp PgDn Insert Home
    void handle_keys(double seconds);
    // the table
    void draw_table(ui::Rect r);
    void handle_table_keys(double seconds);
    void handle_table_mouse();
    void begin_edit(std::optional<char> first);
    void commit_edit(int rows, int cols);
    void move_cursor(std::int64_t rows, int cols, bool extend);
    void select_from_cursor();
    void set_buttons(int value); // 0 off, 1 on, 2 toggle: the selected button cells (the cursor's when it is one)
    void toggle_table();
    void handle_mouse();
    void apply_script(ui::Input&);
    // the model through the core
    bool act(std::uint32_t action, std::int64_t arg = 0); // false: the core refused it (or no session)
    // the playhead: the viewed tick (scrubbed back) or the game's
    std::uint64_t here() const { return view_ ? *view_ : info_.tick; }
    bool can_view(std::uint64_t tick) const;
    bool go_to(std::uint64_t tick); // true: shown from a kept picture (no load)
    void play_pause();
    void step();
    void record();
    void trim(); // the take ends at the playhead
    void export_take(); // the take (or the selected ticks) as a demo
    void run_view(double seconds); // the pictures playing on to the game's tick
    bool edit(S3TasEdit e);
    void undo(bool redo);
    void copy_selection(bool cut);
    void ripple_cut();         // Ctrl+Shift+X: cut the ticks and close the gap (later ticks move back)
    void paste(bool insert);   // over the ticks (Ctrl+V) or as new ticks (Ctrl+Shift+V)
    void rerun_all();          // the whole take again from its start (the player stays at the tick they were on)
    bool enabled(Cmd) const;
    void run(Cmd);
    void edit_selection(Cmd);
    // the right-click menu (at the pointer; `tick`: the tick under it, for "Go here" / "Add a marker")
    void open_context(std::optional<std::uint64_t> tick);
    void draw_context_menu();
    // markers (named ticks of the project) and a typed name (a marker's, a saved input's)
    std::optional<std::uint64_t> marker_near(float x) const;
    void go_marker(int direction);
    void begin_naming(Naming, std::string initial, std::uint64_t tick);
    void draw_name_popup();
    // saved inputs (input_clip.hpp): the selection into a file, the files into the take
    std::filesystem::path clips_dir() const;
    void save_clip(const std::string& name);
    void open_clips();
    void draw_clips();
    void use_clip(std::size_t index, bool insert);
    void open_list();
    void fetch_rows(); // the visible ticks' rows of the active take
    // the view
    float x_of(double tick) const;
    double tick_of(float x) const;
    int lane_at(float y) const;
    void fit_view();
    void follow_playhead();
    std::uint32_t lane_channels(int a, int b, std::uint16_t* buttons) const;

    Session* session_ = nullptr;
    std::filesystem::path file_;
    bool open_ = false;
    S3TasInfo info_{};
    std::string take_name_;
    std::vector<S3TasPad> rows_;    // ticks [rows_from_, rows_from_ + rows_.size()) of the active take
    std::uint64_t rows_from_ = 0;
    double view_start_ = 0.0, view_len_ = 600.0; // ticks shown
    bool follow_ = true;
    // selection: ticks [sel_from_, sel_to_) and lanes [sel_lane_a_, sel_lane_b_]
    std::optional<std::uint64_t> sel_from_, sel_to_;
    int sel_lane_a_ = 0, sel_lane_b_ = 0;
    // clipboard
    std::vector<S3TasPad> clip_rows_;
    std::uint32_t clip_channels_ = 0;
    std::uint16_t clip_buttons_ = 0;
    // interaction
    Drag drag_ = Drag::none;
    int drag_lane_ = -1;
    float press_x_ = 0.f, press_y_ = 0.f, last_x_ = 0.f, last_y_ = 0.f;
    std::uint64_t paint_from_ = 0, paint_to_ = 0;
    bool paint_on_ = false;
    std::vector<std::pair<std::uint64_t, std::int32_t>> drawn_; // the values a draw stroke put down
    std::uint32_t active_ = 0;
    // scrubbing: the viewed tick, the pictures playing on, a recording asked for from a viewed tick (once the game is there)
    std::optional<std::uint64_t> view_;
    bool view_playing_ = false;
    double view_clock_ = 0.0;
    std::optional<Pending> pending_;
    std::optional<std::uint64_t> seek_target_, seek_from_view_;
    Layout layout_ = Layout::over_game;
    float surface_aspect_ = 0.f;
    float bar_bottom_ = 0.f;
    Popup popup_ = Popup::none;
    std::vector<std::filesystem::path> list_;
    std::string message_;
    double message_until_ = 0.0, clock_ = 0.0, advance_held_ = 0.0, advance_next_ = 0.0;
    ui::Input in_;
    ui::Canvas canvas_;
    float w_ = 1280.f;
    ui::Rect panel_, toolbar_, ruler_, headers_, lanes_area_, footer_;
    std::vector<ui::Rect> lane_rects_;
    // the table: the cursor cell (a tick, a column = a lane), the selection's other corner, the first row shown, a cell being typed into
    bool table_ = false;
    std::uint64_t cur_tick_ = 0, anchor_tick_ = 0;
    int cur_col_ = 0, anchor_col_ = 0;
    double table_top_ = 0.0;
    int table_rows_ = 20;
    ui::Rect table_rect_;
    bool editing_ = false, table_drag_ = false;
    assets::TextEdit cell_;
    std::vector<assets::TextKey> keys_;
    assets::TextClipboard clip_;
    int repeat_vk_ = 0;
    double repeat_next_ = 0.0, last_click_ = -1.0;
    std::uint64_t last_click_tick_ = 0;
    int last_click_col_ = -1;
    // the right-click menu, markers, a typed name, the saved inputs' list
    std::vector<Session::Marker> markers_;
    std::optional<std::uint64_t> context_tick_, marker_target_;
    std::array<float, 2> context_at_{};
    double context_opened_ = -1.0;
    std::optional<std::uint64_t> sel_before_from_, sel_before_to_; // the selection before a right press (a right click inside keeps it)
    int sel_before_a_ = 0, sel_before_b_ = 0;
    Naming naming_ = Naming::marker_add;
    std::uint64_t naming_tick_ = 0;
    assets::TextEdit name_edit_;
    struct ClipEntry { std::filesystem::path path; std::string name; std::uint64_t ticks = 0; };
    std::vector<ClipEntry> clips_;
    std::size_t clips_first_ = 0;
    bool in_popup_ = false; // a popup is being drawn (its buttons take the mouse; the ones under it do not)
    int name_frames_ = 0;   // frames the name popup has been up (its first ones' typed keys are the key that opened it)
    // the test script
    struct ScriptEvent { std::uint64_t frame = 0; std::string command; };
    std::vector<ScriptEvent> script_;
    std::uint64_t script_frame_ = 0;
    struct ScriptDrag { bool right = false; float x0 = 0.f, y0 = 0.f, x1 = 0.f, y1 = 0.f; std::uint64_t from = 0, to = 0; };
    std::vector<ScriptDrag> script_drags_;
    std::vector<std::pair<int, std::uint64_t>> script_holds_; // a key held until a frame
    std::uint64_t script_release_left_ = 0, script_release_right_ = 0;
    std::optional<std::array<float, 2>> script_pointer_;
    bool script_left_ = false, script_right_ = false;
};

} // namespace skate3::tas
