// SPDX-License-Identifier: GPL-3.0-only
// ==== replay ==== Create > Replay Editor (TU3 FE state 12 FrontEndState_Replay2, BE::ReplayEditorBackEnd, the ICELITE editor
// cameras). Evidence: research/REPLAY_EDITOR.md (addresses, RECOVERED / INFERRED labels). The host records the presentation
// (replay/capture) and shows the take at `take().param` (replay/editor editor_host.hpp); this file is the retail editor's screen:
// the movie natives, the pad and the editing of a take (replay/take).
#pragma once

#include "skate3/assets/retail_screen.hpp"
#include "skate3/replay/take.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <vector>

namespace skate3::assets { class ConfirmPopup; class TextEntryPopup; }

namespace skate3::replay {

// One recorded shake take (UpdateShake 0x82C8AF50): per frame quaternion xyz and position xyz in ICE camera axes.
struct ShakeTake {
    std::vector<std::array<float, 6>> frames;
    double fps = 30.0;
};
// The retail shake takes, read at runtime from data/scene/ICELite.bin in the game's big/scene.big (context 1000 "Shake",
// group k = SHAKE_TYPE k; ICELITEManager::LoadCameraSet 0x82C8DCB0). Empty when the archive or the entry is missing.
std::vector<ShakeTake> load_shake_takes(const std::filesystem::path& scene_big);


// Host <-> editor wiring.
struct SweepHit {
    float fraction = 0.f; // 0..1 along from -> to (the sphere centre's first contact)
    V3 normal{};  // ICE axes
};
struct EditorModel {
    double seconds = 0.0;                                     // recorded footage (take length)
    std::function<Avatars(double param)> avatars;     // the recording at a take parameter
    // World collision for the editing cameras (User_ICELITEWorldManager, Presentation::AddLineTest): a fat line (swept sphere)
    // from -> to in ICE axes.
    std::function<std::optional<SweepHit>(V3 from, V3 to, float radius)> sweep;
    std::function<void()> exit_editor;                        // Flow message 145: leave the editor and resume the game
    // HOST (Community Edition): set while the editor shows a played demo: the editor menu offers "Render Video" (the export
    // settings, then the clip rendered into a video with the take's trim and cameras).
    std::function<void()> render_video;
    // HOST (Community Edition): "Export to Blender" (set with render_video): the clip rendered as Render Video's settings say, with its
    // Blender scene (research/DEMO_BLEND_EXPORT.md: the camera, the drawn world, the skater) beside the video.
    std::function<void()> export_blend;
    // HOST (Community Edition): "Load Demo" in the editor menu: the demo files to offer (their labels, newest first) and the one
    // picked (its index in that list): the game plays it, and its editor opens at its end.
    std::function<std::vector<std::string>()> demo_list;
    // The pick: "" when the game took it (the demo's recorded frames are in the editor now, or the game loads it), else a question
    // for the player (Yes: load_demo(index, true), the game loads the demo's map and plays it there; the session ends).
    std::function<std::string(int index, bool reload)> load_demo;
    // HOST: a row of Load Demo's list that is a folder (the PB Leaderboard's auto-saved PBs: user, 2026-12-11, "put them in a subfolder
    // in the demos thing, and in the load demo have it click that folder then have the list be that"): true when `index` is one, and
    // the host lists that folder next (its first row goes back). -1: the demos folder itself (as Load Demo opens from the menu).
    std::function<bool(int index)> open_demo_folder;
    // HOST: "Validate" (set while the editor shows a demo file): the game re-runs it out of sight and says what it found (message).
    std::function<void()> validate;
    // HOST: "View Inputs" (set with validate): the demo's inputs with their times, opened in the player's text editor.
    std::function<void()> view_inputs;
    // HOST: "Controller" (the controller cam, controller_cam.hpp): the controller drawn over the replay with the recorded inputs,
    // 0 off, 1 Xbox, 2 PlayStation. set_controller_cam picks one and returns a line for the player ("" = nothing to say).
    std::function<int()> controller_cam;
    std::function<std::string(int)> set_controller_cam;
    // HOST (user, 2026-12-06: "add in the options menu to toggle UI on/off in replay playback"): "HUD" On / Off: the game's HUD
    // (the trick display, a round's score bar, timer, leaderboard ...) over the replay as it was at the tick on screen.
    std::function<bool()> hud;
    std::function<void(bool)> set_hud;
    // HOST (user, 2026-12-20): "Other Fisheye" On / Off: under 24 mm the CE fisheye instead of retail's plain wide lens (default Off).
    std::function<bool()> other_fisheye;
    std::function<void(bool)> set_other_fisheye;
    // HOST (user, 2026-12-18): "Fisheye Border" On / Off: the black round the lens under 24 mm (editor_host.hpp apply_lens_fisheye).
    std::function<bool()> fisheye_border;
    std::function<void(bool)> set_fisheye_border;
    // HOST: a line the game has for the player (a check's verdict, a video saved): the editor shows it in its popup. "" = none.
    std::function<std::string()> take_message;
    // ==== replay studio ==== the menu's "Advanced Editor" row: the Community Edition editor over this one, on the same recording.
    std::function<void()> open_advanced;
    // HOST (user, 2026-11-30: "save replay files"; TU3's own Save Replay needs a signed-in profile, CanSaveMedia): "Save Replay" writes
    // the ride, this take and the Advanced Editor's edit into one .s3replay in the replays folder (a line for the player back);
    // "Load Replay" lists them (labels, newest first) and opens one ("" = it opens: its ride loads, then its take; else why not).
    // The Advanced Editor's Ctrl+S / Ctrl+O use the same files.
    std::function<std::string()> save_replay;
    // HOST (user 2026-12-19: "being able to name replays like you can demos"): Save Replay sets `saved_replay` to the file's name
    // ("" = not saved); Name Replay opens on it, and rename_replay gives that file the name typed (the line back for the player).
    std::string saved_replay;
    std::function<std::string(const std::string& typed)> rename_replay;
    std::function<std::vector<std::string>()> replay_list;
    std::function<std::string(int index)> load_replay;
};

// Pad state as cXenonPadDevice reads it (wButtons bits, triggers 0..255, sticks -32768..32767).
struct Pad {
    std::uint16_t buttons = 0;
    std::uint8_t left_trigger = 0, right_trigger = 0;
    std::int16_t lx = 0, ly = 0, rx = 0, ry = 0;
};

class EditorScreen final : public assets::RetailScreen {
public:
    // skate_create: the Skate.Create DLC product "CCF0007" is granted (sub_82518AD0: unlockable category 12 DLC_PRODUCT from the
    // pack's data/unlocks/*.unlock). TU3 then runs a different editor throughout: OnEnter 0x826102A8 loads screen 71
    // replay2/replay_editor3 (else 72 replay_editor2), help 0x82616AD0 screen 74 replay_help2 (else 73), and every
    // `sub_82518AD0(.., "CCF0007")` branch below (channels on Y, the Camera / Speed / Shake / colour panels, X = the editor
    // menu, B = the quit popup). The host passes the movie that matches.
    EditorScreen(std::shared_ptr<const assets::AptMovieContext>, EditorModel&, bool skate_create = false);
    const bool skate_create;
    assets::ConfirmPopup* popup_screen = nullptr; // popup/sk8popup (OpenPopup)
    assets::TextEntryPopup* name_popup = nullptr; // HOST: Name Replay, popup/sk8popup's keyboard stand-in (PauseMenuHost::typing)
    assets::RetailScreen* help_screen = nullptr;  // replay2/replay_help (FE state 13), replay_help2 with Skate.Create
    std::function<const assets::AptTextureBinding*(std::string_view)> marker_textures; // marker_default / _glow, key_default / _glow

    void pad(const Pad&, double seconds); // one display frame of pad input (FE ReceiveInput + OnUpdate, BE SimUpdate / UpdateCameras)
    void hold_buttons(const Pad&);       // right after opening: these buttons are already down (no press edge in the editor)
    // HOST: the recording changed under the open editor (a demo's recorded frames): a fresh take on it, as the editor opens.
    void restart_take() { on_open(); }
    // HOST: a saved replay's take, applied when the editor next opens on a recording (its edit timeline, as A from the instant replay);
    // dropped when the recording's length does not match it.
    void load_take(Take t) { pending_take_ = std::move(t); }
    void clear_pending_take() { pending_take_.reset(); }
    void set_show_prompt_hidden(bool hidden) { show_prompt_hidden_ = hidden; } // the Clean Replays mod
    // ==== replay studio ==== the Advanced Editor is over it: the movie is not drawn (the editor stays the FE screen; the host stops
    // handing it the pad meanwhile).
    void set_suppressed(bool on) { suppressed_ = on; }
    bool suppressed() const { return suppressed_; }
    bool clean_overlay_hidden() const { return show_prompt_hidden_ && !ui_visible_; }
    void update(double seconds) override;
    void render(std::vector<render::UiVertex>&, std::vector<render::UiBatch>&) const override;
    bool input(assets::FeInput) override { return false; } // the editor reads the pad itself (pad())
    // mCustomRender's "CustomTimeline": DrawHardCuts / DrawMarkers in the control's slot of the movie (under mReplay).
    bool custom_control(std::string_view type, const CustomControlDraw&) const override;

    const Take& take() const { return take_; }
    int mode() const { return mode_; }
    int channel_tab() const { return tab_; }                           // BE+620 (Skate.Create; 0 = Camera otherwise)
    // Replay Mode (menu id 4, popup callback 0x82615728): [0] green screen, [1] player visible, [2] skaters visible. Each pick posts
    // the flag flipped (Hermes 0x6BD9CB5A / 0xF81BE84E / 0x02217C9B, handlers 0x8279EBD8 / 0x8279EC38 / 0x8279EC98 store it in RenderMan).
    const std::array<bool, 3>& replay_mode_flags() const { return replay_mode_; }
    int help_mode_value() const;                                       // GetHelpMode 0x82613FE8 (replay_help pages)
    bool camera_edit_active() const { return camera_edit_active_; }   // byte_83037414: collision on
    CameraPose camera_pose(const Avatars&) const;
    // User_ICELITEWorldManager::ResolveAgainstStaticObjects + HandlePostCollisionOrbitCam: the corrected eye moves the keys.
    V3 resolve_collision(const CameraPose&, const Avatars&);
    std::vector<ShakeTake> shake_takes; // indexed by SHAKE_TYPE (host loads private/replay/shake.txt)

protected:
    void on_open() override;
    std::optional<assets::AptValue> native(std::string_view object, std::string_view method, std::span<const assets::AptValue> args) override;

private:
    void tick(const Pad&);              // one 60 Hz FE / BE tick (OnUpdate dT = 16, FrontEndManager::Update 0x825D8B50)
    struct ButtonEdges { std::array<bool, 56> pressed{}, released{}, repeat{}; std::array<float, 56> value{}; };
    ButtonEdges update_buttons(const Pad&); // cInputPad::Update 0x82966F30: the per-button records (held / debounce / repeat)
    void end_orbit();                         // 0x82613988: the instant replay's follow camera off (+176, EndSetup)
    void key(int keycode);                   // FrontEndState_Replay2::ReceiveInput 0x826127B8 (FE keycode 0..55)
    void timeline_key(int keycode);           // ProcessEditTimeLineInput 0x82612C28 / instant variant 0x82613988
    void effects_key(int keycode);            // 0x82612038 (stock)
    void effects_key_create(int keycode);     // 0x82612328 (Skate.Create)
    void editor_menu();                       // 0x82614F38: the editor menu popup (the quit popup when it has nothing to offer)
    void quit_or_menu();                      // 0x82614E58: Skate.Create the quit popup, else the editor menu
    void quit_popup();                        // ID_REPLAY_EDITOR_QUIT No / Yes (callback 0x82616798)
    void demo_list_popup(int page);           // HOST: Load Demo, the demo files a page at a time
    void replay_list_popup(int page);         // HOST: Load Replay, the saved replays a page at a time
    void controller_popup();                  // HOST: Controller (Off / Xbox / PlayStation)
    void on_off_popup(const std::string& name, bool now, std::function<void(bool)> set); // HOST: HUD / Fisheye Border (Off / On)
    void reset_channels(bool all);            // 0x82C7F728: every key deleted, one fresh interval (the current channel / all)
    void apply_channel(bool soft);            // 0x82507438 Skate.Create branch: the current channel's value at the cursor
    void set_mode(int mode);                  // ReplayEditorBackEnd::SetCurrentEditorMode 0x82508930
    void movie_state(int state);
    void refresh_cursor();                    // RefreshCursor 0x826144C0
    void return_to_timeline();                // 0x82615648
    void show_hide_ui(bool shown);            // 0x82615560
    void show_cursor(bool shown);             // 0x826155E8
    void open_popup(std::vector<std::string> options, std::string description, std::function<void(int)> chosen, bool cancelable);
    void open_help();
    // backend / controller
    int over_marker() const;                  // IsOverMarker 0x82508D88: 0 none, 1 clip, 2 key
    int marker_at_cursor() const;             // sub_825084C8
    bool marker_limit() const;                // 0x82613500
    void insert_clip_marker();                // ICELITEController::InsertKeys 0x82C7F610
    void delete_marker();                     // 0x825086F0 / DeleteMarker 0x82C7FD60
    void jump_key(int direction);             // JumpToPreviousKey 0x825088B8 / JumpToNextKey 0x82C7F378
    void move_cursor(double delta);           // ICELITEController::MoveCursor 0x82C7EF90
    void check_camera_overwrite();            // 0x82614148
    void set_new_camera(bool overwrite);      // 0x82614330
    bool setup_camera(CameraType, bool advanced, bool edit); // ICELITEController::Setup*Cam 0x82C7FFB8 / 0x82C80298 / 0x82C80540 / 0x82C807F0
    void end_setup();
    void to_bubble();                         // 0x82C82A50
    void from_bubble();                       // 0x82C82E40
    void change_key(int index, float delta);  // ChangeKeyElementValue 0x82C826D0
    void update_cameras(double render_frames); // ReplayEditorBackEnd::UpdateCameras 0x82509558 (render thread)
    void read_effects();                      // 0x825079A0
    void apply_simple_effects();              // 0x82507438 (stock branch)
    int footage_seconds() const;              // CalculateFootageLengthInSeconds 0x8250B590
    double footage_length() const;            // HOST: the same, unrounded (seconds; "Estimated Video Length")
    // HOST (user, 2026-11-30: "make it so when it trims it shrinks the timeline"): the part of the take the timeline bar shows: the
    // trim (start head to end head), or the whole take while LB is held to move the heads; `shown` maps a take parameter onto it.
    double view_from() const;
    double view_to() const;
    double shown(double p) const;
    void place_heads();                       // mReplayIn / mReplayOut at the trim's ends as the bar shows them
    void tilt_view(float degrees);            // HOST ("pitch and roll"): the view pitched about the eye (LT / RT while editing)
    int camera_edit_index() const;            // GetCameraEditIndex 0x8250A8E8
    int selected_row() const;                 // sub_8250B218: the effects row id
    template <class F> void edit_camera_keys(F&&);
    Avatars avatars_now() const;

    EditorModel& model_;
    Take take_;
    std::optional<Take> pending_take_; // HOST: Load Replay's take, for the next on_open
    int mode_ = 0, last_mode_ = 0;
    // FE state (ST+...)
    bool ui_visible_ = true, instant_ = true, ready_ = false, input_active_ = false, pending_orbit_edit_ = false;
    bool show_prompt_hidden_ = false;
    bool suppressed_ = false; // ==== replay studio ====
    bool orbit_active_ = false, exiting_ = false;
    float trigger_v_ = 0.f, start_v_ = 0.f, end_v_ = 0.f, free_height_ = 0.f;
    // BE fields
    double cursor_v_ = 0.0;                    // +0x34 (take parameter per tick)
    float cam_a_ = 0.f, cam_b_ = 0.f, cam_c_ = 0.f, cam_height_ = 0.f; // +0x50 +0x54 +0x58 +0x70
    float free_d_ = 0.f, free_e_ = 0.f, free_f_ = 0.f, free_g_ = 0.f; // +0x60 +0x64 +0x68 +0x6C
    float zoom_delta_ = 0.f;                   // ST+120 (applied by the FE through UpdateCameraZoom)
    float roll_delta_ = 0.f, tilt_delta_ = 0.f; // HOST: LB / RB (roll) and LT / RT (pitch) while a camera is edited
    int edit_index_ = 0;                       // +0x198 / GetEditIndex (internal 0..8)
    int speed_ = 100, shake_ = 0;              // +0x19C / +0x1B8
    // Skate.Create (ReadEffects 0x825079A0 / the steps 0x8250AB28 / 0x8250ADF8): the channel tab, the colour values, the tint row
    int tab_ = 0;                              // +620: 0 Camera, 1 Speed, 2 Shake, 3 Brightness, 4 Contrast, 5 Saturate, 6 Tint
    int brightness_ = 0, saturation_ = 0, contrast_ = 10; // +416 (x100, -100..100) / +420 (x100, 0..100) / +424 (x10, 10..30)
    std::array<int, 4> tint_{};                // +624..+636 R G B A (x255, 0..250 in steps of 25)
    int tint_row_ = 0;                         // +640 (0..3)
    // Replay Mode: RenderMan +0x347AC green screen, +0x347B4 player visible, +0x347B0 skaters visible. The RenderMan ctor 0x827FDAE8
    // sets 0 / 1 / 1; the editor's entry and exit do not reset them (they persist for the process, RECOVERED).
    std::array<bool, 3> replay_mode_{false, true, true};
    int marker_ = 0;                           // +508 (0 none, 1 clip, 2 key, 3 reset, 4 out of bounds)
    bool show_markers_ = false;                // +0x23C
    bool camera_edit_active_ = false;          // byte_83037414
    // ICELITEController: the edit bubble (mBubbleSpin / mBubbleTilt in 65536-per-turn units, kept unquantised here)
    float bubble_spin_ = 0.f, bubble_tilt_ = 0.f;
    float bubble_size_ = 1.f, height_offset_ = 0.f;
    bool shift_ = false, advanced_ = false;
    int edit_interval_ = -1;                   // the interval a camera edit writes (selectors, keys)
    int edit_key_ = -1;                        // the key the edit moves (state 16: the left part's END key; state 15: the key at the cursor)
    double setup_param_ = 0.0;                 // the cursor of the Setup (EndSetup re-seats it)
    bool setup_inserted_ = false;              // EndSetup has a Setup to finish
    V3 collide_prev_{};                // User_ICELITEWorldManager: the previous post-collision camera position
    bool collide_first_ = true;                // mIsInFirstFrame (Reset 0x82682A40)
    void clear_soft_markers();                 // ICELITEController::ClearSoftMarkers
    void reset_to_game_cam();                  // ResetToGameCam 0x82C7FE88
    void enable_camera(CameraType, bool advanced, bool overwrite, bool edit); // EnableOrbitCamera 0x82614658 / 0x82614A18 / 0x82614B70 / 0x82614C78
    void tripod_position(float a, float b, float c); // UpdateTripodCamPosition 0x82C80A78
    void tripod_height(float d);               // UpdateTripodCamHeight 0x82C80EA0
    void free_height(float d);                 // 0x82C80DE0
    void strafe(float lateral, float forward); // ChangeKeyElementValue 3 / 4
    void zoom(float delta);                    // UpdateCameraZoom 0x82C80B48
    bool any_soft_markers_in_clip() const;     // 0x82508828
    CameraKey edit_key_value() const;
    const CameraSelectors& edit_selectors() const;
    void show_marker_limit();
    std::string name_line_; // HOST: the line shown once Name Replay closes (the save's, else the rename's)
    // pad
    Pad previous_{};
    double tick_clock_ = 0.0, camera_clock_ = 0.0;
    std::array<int, 56> repeat_counter_{}, debounce_{};
    std::array<bool, 56> held_{};
    double last_cursor_ = -1.0;
};

// replay2/replay_help (FE state 13): FEReplayMenu.GetHelpMode chooses the pages; B closes, A pages.
class HelpScreen final : public assets::RetailScreen {
public:
    explicit HelpScreen(std::shared_ptr<const assets::AptMovieContext>);
    std::function<int()> help_mode;
protected:
    bool on_input(assets::FeInput) override;
    std::optional<assets::AptValue> native(std::string_view object, std::string_view method, std::span<const assets::AptValue> args) override;
};

} // namespace skate3::replay
