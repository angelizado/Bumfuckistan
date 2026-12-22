#pragma once
// HOST: retail pause frontend (core_menu crossbar + Challenge Map) driven from an
// XInput button word and composited by a DebugViewer. Shared by the kinematic
// playtest and the deck viewer; presentation and FE state only, never simulation.
#include "skate3/viewer/debug_viewer.hpp"
#include "skate3/viewer/custom_map_world.hpp" // HOST: the custom maps the New Park screen lists (find_custom_maps)
#include "skate3/io/long_path.hpp"
#include "skate3/game_files.hpp"
#ifdef SKATE3_HAS_XEX_READER
#include "skate3/xex/xex_image.hpp"
#endif
#include "skate3/assets/apt.hpp"
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/apt_renderer.hpp"
#include "skate3/assets/host_graphics.hpp"
#include "skate3/assets/hud_layout.hpp" // ==== Movable HUD ====
#include "skate3/assets/hud_style.hpp" // ==== HUD Style ====
#include "skate3/assets/custom_fonts.hpp" // ==== Custom Font ====
#include "skate3/assets/font_raster.hpp"
#include "ce_mods_icon.hpp"
#include "ce_challenge_options_icon.hpp"
#include "ce_pbs_icon.hpp" // ==== PB Leaderboard ==== the PBs row's icon
#include "pb_overlay.hpp"  // ==== PB Leaderboard ==== the overlay
#include "chat_box.hpp"    // ==== chat box ==== the online chat, CS:GO's way
#include "menu_mouse.hpp"  // ==== mouse ==== the game's own menus by the mouse
#include "skate3/assets/other_panel_art.hpp" // ==== Game Settings > Mods > Other ==== the card's art
#include "skate3/assets/party_play_setup.hpp" // ==== Party Play setup ==== the map pick and the one settings page
#include "skate3/assets/skate_it_world.hpp" // ==== skate it world ==== the Game row's Skate It (find_skate_it_world)
#include "skate3/assets/skate2_data.hpp" // ==== Free Play characters ==== Skate 2's marquee.big recipes (Skate 2 Skaters category)
#include "skate3/assets/skate2_world.hpp" // ==== Free Play characters ==== find_skate2_data()
#include "skate3/assets/skate1_data.hpp" // ==== Free Play characters ==== Skate 1's marquee.big recipes (Skate 1 Skaters category)
#include "skate3/assets/skate1_world.hpp" // ==== Free Play characters ==== find_skate1_data()
#include "skate3/assets/crossbar_menu.hpp"
#include "skate3/assets/challenge_map.hpp"
#include "skate3/assets/mission_entry.hpp"
#include "skate3/assets/loading_screen.hpp"
#include "skate3/assets/retail_frontend_files.hpp"
#include "skate3/assets/trick_display.hpp"
#include "skate3/assets/hud_central.hpp"
#include "skate3/assets/end_challenge.hpp"
#include "skate3/assets/fe_format.hpp"
#include "skate3/assets/reward_summary.hpp"
#include "skate3/assets/hud_timer.hpp"
#include "skate3/assets/hud_countdown.hpp"
#include "skate3/assets/hud_spotfound.hpp"
#include "skate3/assets/hud_leaderboard.hpp"
#include "skate3/assets/hud_skate.hpp"
#include "skate3/assets/hud_abd.hpp"
#include "skate3/assets/hud_party.hpp"
#include "skate3/assets/hud_dpo.hpp" // ==== career story ==== DpoHudScreen (contest_dpo_)
#include "skate3/assets/freeskate_options.hpp"
#include "park_session.hpp" // ==== skate.Park ==== the park backend (SPARK_SKATER saves)
#include "skate3/assets/jpeg.hpp"
#include "skate3/assets/phone_list.hpp"
#include "skate3/assets/pause_submenus.hpp"
#include "skate3/assets/create_skater.hpp"
#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/local_cas_graphics.hpp"
#include "skate3/assets/custom_cosmetics.hpp" // ==== Custom Cosmetics ==== the items' thumbnails
#include "skate3/assets/foreign_cosmetics.hpp" // ==== foreign cosmetics ==== Skate 2 / Skate 1 items' thumbnails
#include "skate3/assets/host_settings.hpp" // ==== foreign cosmetics ==== the Filter popup is a host settings screen
#include "skate3/assets/mod_icons.hpp" // ==== mods list ==== the launcher's mod pictures
#include "skate3/assets/skate2_world.hpp" // ==== skate 2 world ==== find_skate2_data
#include "skate3/assets/skate1_world.hpp" // ==== skate 1 world ==== location photos
#include "skate3/assets/profile_save.hpp"
#include "skate3/assets/save_hooks.hpp"
#include "skate3/assets/save_components.hpp" // ==== Call Skater ==== TeamData
#include "skate3/assets/save_indicator.hpp"
#include "skate3/assets/retail_screen.hpp"
#include "skate3/assets/welcome_setup.hpp"
#include "skate3/assets/spawn_skater.hpp"
#include "skate3/assets/skater_setups.hpp" // ==== skater setups ==== Edit Skaters > Swap Skater
#include "skate3/assets/rx2_ui_textures.hpp"
#include "skate3/assets/rx2_world.hpp"
#include "skate3/assets/game_data.hpp"
#include "skate3/assets/object_dropper.hpp"
#include "skate3/replay/editor_host.hpp" // ==== replay ==== the Replay Editor (replay/: take, capture, editor)
#include "skate3/replay/controller_cam.hpp" // ==== controller cam ==== the controller over the replay
#include "skate3/replay/studio/reel.hpp" // ==== skate.Reel ==== My Replays: the demos and saved replays
#include "skate3/camera_sweep.hpp"
#include "../src/startup_fe_sound.hpp"
#include <windows.h>
#include <Xinput.h>
#include <shellapi.h> // ==== skate.Reel ==== My Replays deletes to the Recycle Bin (SHFileOperationW)
#include <algorithm>
#include <array>
#include <bit>
#include <span>
#include <chrono>
#include <cmath>
#include <deque>
#include <cctype>
#include <cstdlib>
#include <thread>
#include <filesystem>
#include <fstream>
#include "skate3/assets/native_unlock_save.hpp"
#include "skate3/assets/cas_unlock_policy.hpp"
#include "../src/mixmap_runtime.hpp"
#include "../src/rwac/fe_hud.hpp"
#include <functional>
#include <iostream>
#include <iterator>
#include <map>
#include <set>
#include <memory>
#include <optional>
#include <random> // ==== Party Play random ====
#include <sstream>
#include <string>
#include <tuple>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace skate3::viewer::host {

// Looks next to the request first, then up to eight parents of the executable.
inline std::filesystem::path resolve_demo_asset(const std::filesystem::path& requested) {
    if (skate3::io::exists(requested)) return std::filesystem::absolute(requested);
    std::array<wchar_t, 32768> exe{};
    const DWORD length=GetModuleFileNameW(nullptr,exe.data(),static_cast<DWORD>(exe.size()));
    if(length && length<exe.size()) {
        auto dir=std::filesystem::path(std::wstring(exe.data(),length)).parent_path();
        for(unsigned depth=0;depth<8&&!dir.empty();++depth,dir=dir.parent_path()) {
            const auto candidate=dir/requested;
            if(skate3::io::exists(candidate)) return candidate;
        }
    }
    return requested;
}

// ==== retail direct ==== the cache the game builds from the player's db.big / miscload.big at start (tools/retail_cache: the host
// sets this once skate3::retail_cache::ensure returned), and the Free Play roster in it (db.big characters_marquee; the converted
// private/menu/freeplay-roster.txt only when there is no cache).
inline std::filesystem::path& retail_cache_root() { static std::filesystem::path root; return root; }
inline std::filesystem::path freeplay_roster_path() {
    if (const auto& root = retail_cache_root(); !root.empty() && skate3::io::exists(root / "freeplay-roster.txt")) return root / "freeplay-roster.txt";
    return resolve_demo_asset("private/menu/freeplay-roster.txt");
}

struct PauseMenuOptions {
    std::filesystem::path exe_image;                // Legacy explicit mapped image override
    std::shared_ptr<const std::vector<std::uint8_t>> retail_executable;
    std::string crossbar_mode="Career";
    // ==== Community Edition ==== the crossbar's board-sales panel at the top of the ladder ("finish": every milestone, the total;
    // save_components.hpp kMaxBoardSales); the retail default (-1) was the new career's "welcome"
    assets::CrossbarProgression career_progress{{6,6,600000,static_cast<std::int32_t>(assets::kMaxBoardSales),static_cast<std::int32_t>(assets::kMaxBoardSales)}};
    bool mission_entries=false;
    bool trace_screens=false; // ==== pause submenus ==== log the submenu movies' trace() output (--menu-trace)
    assets::GameSettings settings; // ==== pause submenus ==== the profile settings block (carried across district reloads)
    bool goofy=false;              // ==== pause submenus ==== the player's stance (--camera-goofy): gesture art mirroring
    std::string map_stem;          // ==== pause submenus ==== the loaded map (e.g. IndustrialSkatePark): Save Park's park
    bool setup_resources=false; // Explicit startup/setup host only; no gameplay reload overhead.
    bool boot_screens=false; // ==== startup sequence ==== load bootflow/esrb and bootflow/pressstart (main.cpp's boot before play)
    bool all_skaters=false; // Explicit content inspection only; never normal new-profile admission.
    std::vector<std::string> unlocked_skater_recipes; // Profile producer supplies genuine later unlocks; empty starts from native seeds.
    std::optional<std::filesystem::path> game_big_dir;
    std::filesystem::path decoded_fe_audio;
    float audio_volume=1.f;
    bool mute_audio=false;
    // ==== replay studio ==== (research/REPLAY_STUDIO.md) config.ini `replay_editor = advanced`: the editor opens as the Advanced Editor
    // (else the normal one, whose menu has it); where its FX packs are (default: `replay_fx` beside the game, local/replay-fx) and its
    // projects go.
    bool advanced_replay_editor=false;
    std::vector<std::filesystem::path> replay_fx_dirs;
    std::filesystem::path replay_edits_dir;
};

// Gates come from native Observatory reward references, never NPC spawn lists.
inline std::vector<std::string> completion_character_unlocks(const std::filesystem::path& path,const std::set<std::string>& completed){
    skate3::io::ifstream input(path);std::set<std::string> earned;
    for(std::string line;std::getline(input,line);){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        const auto split=line.find('|');
        if(split==std::string::npos||split==0||split+1==line.size())throw std::runtime_error("Invalid original character reward gate");
        if(completed.contains(line.substr(0,split)))earned.insert(line.substr(split+1));
    }
    return {earned.begin(),earned.end()};
}

// The roster recipes the profile has unlocked (CHARACTERS records of its UnlockablesBackEnd chunk) and, with `dlc`, the ones a
// mounted DLC pack grants: UnlockablesBackEnd::LoadUnlocksFromFiles 0x82505220 reads data\unlocks\*.unlock from every device
// (Time is Money's unlckall_attrib.unlock lists 36 roster recipes) and IsUnlocked 0x82503AE0 (fromDLC 1) admits them, as the
// park editor's catalogue and the Profile screen already do here (assets::CasSources::dlc_granted).
inline std::vector<std::string> saved_character_unlocks(const assets::NativeUnlockChunk& chunk,const std::filesystem::path& roster,
                                                        const assets::CasSources* dlc=nullptr){
    skate3::io::ifstream input(roster);std::set<std::string> names;
    for(std::string line;std::getline(input,line);){
        std::istringstream row(line);std::string group,recipe;
        if(!std::getline(row,group,'|')||!std::getline(row,recipe,'|'))continue;
        if(assets::cac::g_unlock_everything){names.insert(recipe);continue;} // UNLOCK EVERYTHING
        const auto id=assets::native_unlock_name_hash(recipe);
        if(chunk.contains(assets::unlock_characters,id)||(dlc&&dlc->dlc_granted(assets::unlock_characters,id)))names.insert(recipe);
    }
    return {names.begin(),names.end()};
}

// ==== startup sequence ==== one boot screen movie (bootflow/esrb, bootflow/pressstart) run as the FE ScreenManager runs it
// (RetailScreen: OnLoaded, intro, IntroComplete); the boot host (main.cpp) sends its SetState values and closes it (the outro).
class BootScreen : public assets::RetailScreen {
public:
    BootScreen(std::shared_ptr<const assets::AptMovieContext> movie, std::string name) : RetailScreen(std::move(movie), std::move(name), {}) {}
    void send_state(int state) { set_state(state); }
protected:
    void on_open() override { player()->hud_colours = false; }
    bool on_input(assets::FeInput) override { return false; } // the boot host reads the pad itself
};
// ==== startup sequence ==== the loading tag alone over the boot's black screens (ScreenManager EnableLoadingTag(true) =
// autosave.Load_EnableTag(true): the control's loadtag.SetLoadingVisible(true)), as the loading screen plays it.
class BootWheel final : public assets::AptHost {
public:
    explicit BootWheel(std::shared_ptr<const assets::AptMovieContext> context) : context_(std::move(context)) {
        player_ = std::make_unique<assets::AptPlayer>(context_, this);
        const assets::AptValue tag = player_->variable(player_->root(), "loadtag");
        const assets::AptValue args[] = {assets::AptValue::of(true)};
        player_->call_method(tag, "SetLoadingVisible", args);
        player_->flush_actions();
    }
    void update(double seconds) {
        const double step = std::max(1u, player_->milliseconds_per_frame()) / 1000.0;
        clock_ += seconds;
        for (int n = 0; clock_ >= step && n < 16; ++n) { clock_ -= step; player_->advance(); }
    }
    void render(std::vector<render::UiVertex>& vertices, std::vector<render::UiBatch>& batches) const { player_->render(vertices, batches); }
    assets::AptValue global(std::string_view name) override {
        if (name == "Screen_EdgeOffset") return assets::AptValue::of(assets::apt_screen_edge_offset());
        for (const char* object : {"ScreenManager", "Game", "Audio"}) if (name == object) return assets::AptValue::path("_global." + std::string(name));
        return {};
    }
    assets::AptValue invoke(const assets::AptValue&, std::string_view method, std::span<const assets::AptValue>) override {
        if (method == "GetPlatform") return assets::AptValue::path("_global.Platform_XBOX360"); // the control's Xbox 360 wheel
        return {};
    }
private:
    std::shared_ptr<const assets::AptMovieContext> context_;
    std::unique_ptr<assets::AptPlayer> player_;
    double clock_ = 0;
};

class PauseMenuHost {
public:
    // A native Sk8::FE::GlobalFEPlaySound cue (one 32-bit half of its `fe` record key, see fe_sound_by_hash), played
    // through the sk8_menu bank on the next frame, e.g. the session marker's cellphone_place_marker 0xB91C828F.
    // ==== music ==== the music system behind the Music Player screen (set by the gameplay host; empty = settings only).
    assets::MusicPlayerBackend music_backend;
    // ==== music ==== Chyron::Display (the now-playing popup), strings as "#literal" text.
    // ==== Media Controls mod ==== cover: draw album_art_slot() (the Windows track's cover the host put there) in place of the EA logo.
    void show_now_playing(const std::u16string& title,const std::u16string& artist,const std::u16string& album,bool cover=false){
        if(chyron){chyron->set_cover(cover&&album_art_slot_?std::optional{assets::AptTextureBinding{*album_art_slot_,kAlbumArtSize,kAlbumArtSize}}:std::nullopt);
            chyron->display(title,artist,album);std::cout<<"CHYRON display (state "<<static_cast<int>(chyron->state())<<")"<<(chyron->has_cover()?" with the album cover":"")<<std::endl;}}
    // ==== Media Controls mod ==== a reserved kAlbumArtSize square UI texture for the now-playing popup's album cover (main.cpp fills it)
    static constexpr std::uint32_t kAlbumArtSize=256;
    std::optional<std::uint32_t> album_art_slot()const{return album_art_slot_;}
    // The card on screen takes the cover now (it came after the title); and whether the popup is up at all.
    void set_now_playing_cover(bool cover){if(chyron)chyron->set_cover(cover&&album_art_slot_?std::optional{assets::AptTextureBinding{*album_art_slot_,kAlbumArtSize,kAlbumArtSize}}:std::nullopt);}
    bool now_playing_up()const{return chyron&&chyron->state()!=assets::ChyronScreen::State::hidden;}
    void queue_fe_sound(std::uint32_t hash){char b[24];std::snprintf(b,sizeof b,"FE sound 0x%08X",hash);native_sounds_.emplace_back(b);}
    // ==== startup sequence ==== an fe sound record by name (e.g. titlescreen_start), through the FE sound queue
    void queue_fe_record(std::string_view record){std::string cue="FE_SOUND_";for(const char c:record)cue+=static_cast<char>(std::toupper(static_cast<unsigned char>(c)));native_sounds_.push_back(std::move(cue));}
    // ==== startup sequence ==== the boot screens (PauseMenuOptions::boot_screens; null when not loaded) and the black screen
    // they are drawn on, over everything but a movie (the game's world and HUD are not shown during the boot)
    BootScreen* boot_screen(bool press_start)const{return press_start?boot_press_.get():boot_legal_.get();}
    BootScreen* boot_language()const{return boot_language_.get();}       // FE state 47 (languages/languageselect)
    assets::ChoicePopup* boot_warning()const{return boot_warning_.get();} // popup template 0x17 (popup/save_warning)
    assets::ChoicePopup* boot_scan()const{return boot_scan_.get();}       // the DLC scan's popup (sk8popup, ID_DLC_REGISTERING)
    void set_boot_wheel(bool on){boot_wheel_on_=on;}                      // EnableLoadingTag: the blue loading wheel, bottom right
    void set_boot_black(bool on){boot_black_=on;}
    bool boot_black()const{return boot_black_;}
    // Returns null when no core_menu movie is available (the host runs without a menu).
    static std::unique_ptr<PauseMenuHost> load(PauseMenuOptions o) {
        auto big_dir = o.game_big_dir.value_or(resolve_demo_asset("private/game-data/big/fedata.big").parent_path());
        if (!o.game_big_dir && !skate3::io::is_regular_file(big_dir / "fedata.big"))
            big_dir = resolve_demo_asset("../data/big/fedata.big").parent_path();
        // No --game-data and neither of those layouts: the game data wherever this tree keeps it (assets::find_cas_game_file: the
        // playtest's game_data, "skate 3 data/game/data" up the tree), so a host opened with default options (the UI tests) finds it.
        if (!o.game_big_dir && !skate3::io::is_regular_file(big_dir / "fedata.big"))
            if (const auto found = assets::find_cas_game_file("big/fedata.big"); !found.empty()) big_dir = found.parent_path();
        if (!skate3::io::is_regular_file(big_dir / "fedata.big")) return {};
        const assets::RetailFrontendFiles frontend_files(big_dir);
        if (!frontend_files.contains("data/fe/source/screens/main/core_menu.apt")) return {};
        auto host=std::unique_ptr<PauseMenuHost>(new PauseMenuHost);
        host->db_path_ = big_dir / "db.big";
        host->build(o, frontend_files);
        return host;
    }

    const assets::ProfileProgression& career_progression() {
        if (!career_progression_) career_progression_ = assets::ProfileProgression::load(db_path_);
        return *career_progression_;
    }
    assets::WelcomeSetupScreen* welcome_setup_screen() const {return welcome_setup.get();}
    assets::WelcomeSetupModel& welcome_setup_model() {return welcome_model;}
    void upload(DebugViewer& viewer) const {
        viewer.upload_ui_textures(pause_textures);
        for(auto& s:map_photo_slots_)s.name.clear(); // ==== challenge map panel ==== the photo slots are blank again
    }
    std::size_t texture_count() const { return pause_textures.size(); }
    // ==== skate.Park ==== the ribbon labels' font (cFont, 0x82809168 by fe_fonts FileName) and text (LocalizerManager::FormatString):
    // the FE font loaded below by its family / AptName (bmpFont metrics, atlas slot in this table, fe_fonts layout), and a label's
    // localised string (nullopt when the key is missing).
    // ==== career story ==== for the magazine picture (magazine_cover.hpp): the pixels of a named FE image, the player's
    // team logo image name ("" when none), and the native font of a text layer (TU3 827E41C0: word1 2 = futuraoverprint,
    // else futuraheavy; 3 = the debug font, which the port does not have: futuraheavy stands in).
    const assets::SkateTexture* fe_image_pixels(std::string_view name)const{const auto* binding=fe_image(name);return binding?ui_texture(binding->slot):nullptr;}
    std::string player_team_logo()const{return end_teams_&&end_teams_->team_logo?end_teams_->team_logo(0,std::string{}):std::string{};}
    const assets::AptFontBinding* magazine_font(std::uint32_t word1)const{
        const auto bank=pause_fonts.find(word1==2?"Futura Overprint":"Futura Std Medium");
        if(bank==pause_fonts.end())return nullptr;
        for(const auto& [alias,binding]:pause_fonts)if(binding.native_layout&&binding.atlas.slot==bank->second.atlas.slot)return &binding;
        return &bank->second;}
    // The CPU copy of a UI texture (a font atlas, a team logo ...): for pictures the host composes itself.
    const assets::SkateTexture* ui_texture(std::uint32_t slot) const { return slot<pause_textures.size()?&pause_textures[slot]:nullptr; }
    // ==== TAS ==== the game's own UI drawn over the menus each frame (the TAS tools' screen); the game sets it and clears it before a
    // run ends (it holds the run's objects)
    std::function<void(std::vector<render::UiVertex>&,std::vector<render::UiBatch>&)> host_overlay;
    std::function<bool()> host_overlay_mouse; // a host_overlay screen is up that takes the mouse: the cursor shown, a Mouse Lock let go (main.cpp)
    std::function<bool()> host_overlay_only;  // ==== TAS scrubbing ==== the picture is an earlier tick's: no live HUD, menus or menu blur over it
    std::function<bool()> host_overlay_hud;   // ==== TAS HUD ==== ... but the HUD movies carry that tick's HUD (main.cpp): they stay
    // ==== TAS HUD ==== (user, 2026-12-16: "i want some debug info, like have i landed the speed im going and anything else ... make it
    // show up where the FPS counter normally goes") the host's lines, at the FPS counter's place (under it while it is on, and under
    // `top`: the TAS bar there) and moved with it (Movable HUD)
    void set_tas_readout(std::vector<std::string> lines, float top) { tas_readout_ = std::move(lines); tas_readout_top_ = top; }
    // (==== Custom Font ==== the player's font of that name first, at the menu size)
    const assets::AptFontBinding* fe_font(std::string_view name) const {
        if(const auto* custom=assets::custom_font(name,false))return custom;
        const auto it=pause_fonts.find(std::string(name)); return it==pause_fonts.end()?nullptr:&it->second; }
    // ==== Custom Font ==== (assets/custom_fonts.hpp) the mod's request drawn into atlases of this table (three fixed slots: the body
    // font, its blurred copy for the Glow / Shadow styles, the title font) and published as a binding for each of the game's font names,
    // one set for HUD movies and one for menus. The kind of a name is the atlas its game binding draws from: Futura Overprint's =
    // the title font; Futura Shadow's / Futura Glow's (FuturaOuterGlow aliases the shadow atlas) = the blurred body; the rest = the
    // body. Each binding keeps the game's size: k = the game font's capital height / the custom font's (k_of: unpadded letters), its
    // scale the game's x k x the size, its ascent and line height the game's / k (text sits and spaces as before; the letters are
    // the custom font's). The game's picture glyphs (U+00AB the skate. logo, U+00BB a bolt) are copied into the custom atlases.
    // Without a custom font but a size other than 100 %: the game's binding at that size. True when the UI texture table changed
    // (the caller uploads it).
    struct CustomFontFile { std::filesystem::path path; std::filesystem::file_time_type time{}; std::optional<assets::RasterFont> raster; std::string error; };
    CustomFontFile custom_body_file_, custom_title_file_;
    std::uint64_t custom_font_revision_ = 0;
    std::array<std::optional<std::uint32_t>, 3> custom_font_slots_{};
    const assets::RasterFont* custom_raster(CustomFontFile& file, const std::filesystem::path& path) {
        if (path.empty()) return nullptr;
        std::error_code ec;
        const auto time = skate3::io::last_write_time(path, ec);
        if (file.path != path || file.time != time || (!file.raster && file.error.empty())) {
            file = {path, time, std::nullopt, {}};
            file.raster = assets::rasterize_font(path, &file.error);
            if (file.raster)
                std::cout << "CUSTOM_FONT " << path.filename().string() << ": \"" << file.raster->family << "\", " << file.raster->metrics.glyphs.size()
                          << " glyphs at " << file.raster->em << " px an em\n";
            else std::cout << "CUSTOM_FONT " << file.error << '\n';
        }
        return file.raster ? &*file.raster : nullptr;
    }
    std::uint32_t custom_font_slot(std::size_t which, assets::SkateTexture texture) {
        auto& slot = custom_font_slots_[which];
        texture.name = "custom_font_" + std::to_string(which); // the same slot each time: a new font replaces the last one's pixels
        if (!slot) slot = add_texture(std::move(texture));
        else pause_textures[*slot] = std::move(texture);
        return *slot;
    }
    bool update_custom_fonts() {
        const auto& request = assets::custom_font_request();
        if (request.revision == custom_font_revision_) return false;
        custom_font_revision_ = request.revision;
        if (!request.changes_anything()) {
            if (assets::custom_fonts()) std::cout << "CUSTOM_FONT the game's own fonts again\n";
            assets::set_custom_fonts(nullptr);
            assets::set_custom_font_status({});
            return false;
        }
        std::string status;
        const auto* body = custom_raster(custom_body_file_, request.body);
        if (!request.body.empty() && !body) status = custom_body_file_.error;
        const assets::RasterFont* title = nullptr;
        if (!request.title_game) {
            title = request.title.empty() ? body : custom_raster(custom_title_file_, request.title);
            if (!request.title.empty() && !title && status.empty()) status = custom_title_file_.error;
        }
        const auto game = [&](const char* name) -> const assets::AptFontBinding* { const auto it = pause_fonts.find(name); return it == pause_fonts.end() ? nullptr : &it->second; };
        const auto* overprint = game("Futura Overprint");
        const auto* shadow = game("Futura Shadow");
        const auto* glow = game("Futura Glow");
        const auto unit_scale = [](const assets::AptFontBinding& b) -> std::array<float, 2> { // the game's scale at a text height of 1
            if (b.native_layout) return {b.native_layout->scale_x, b.native_layout->scale_y};
            const auto& f = b.metrics;
            const float em = f.size > 0.f ? (f.weight >= 700.f ? f.size - 1.f : f.size) * 96.f / 72.f : std::max(1.f, f.line_height);
            return {1.f / em, 1.f / em};
        };
        const auto cap = [](const assets::AptBitmapFont& f) {
            const auto* g = f.mapped_glyph(u'H');
            return g && g->height > 0.f ? g->height : std::max(1.f, f.ascent * .7f);
        };
        // a game binding's kind: the atlas it draws from (Futura Overprint's = the title font, Futura Shadow's / Futura Glow's = the
        // blurred body, the rest the body)
        const auto is_title_font = [&](const assets::AptFontBinding& retail) { return overprint && retail.atlas.slot == overprint->atlas.slot; };
        const auto is_blur_font = [&](const assets::AptFontBinding& retail) {
            return !is_title_font(retail) && ((shadow && retail.atlas.slot == shadow->atlas.slot) || (glow && retail.atlas.slot == glow->atlas.slot)); };
        // k: the game font's capital height / the custom font's, both without padding. Futura Shadow pads each glyph about 5 px with
        // the same advances (its H 33 x 40, Futura Std Medium's 22 x 29), as the blurred copy pads 6: for those the letters' own
        // heights (Futura Std Medium's and the custom font's), so the glow and shadow sit exactly on the letters.
        const auto* medium_font = game("Futura Std Medium");
        const auto k_of = [&](const assets::AptFontBinding& retail, const assets::RasterFont& raster) {
            return cap(is_blur_font(retail) && medium_font ? medium_font->metrics : retail.metrics) / cap(raster.metrics); };
        // The atlases as drawn (0 the body, 1 its blurred copy, 2 a title font of its own), and the game's picture glyphs copied in
        // below their last row: U+00AB is the skate. logo in the game's Futura (skate.Feed, skate.Profile ...) and U+00BB a lightning
        // bolt, which no font has. Each game font's own glyph, resized by 1 / k (k = its capital height / the custom font's) so it
        // comes out the game's size; mapped in that font's bindings below.
        std::array<assets::SkateTexture, 3> atlas{};
        std::array<int, 3> free_y{}, free_x{2, 2, 2}, row_h{};
        const auto bottom = [](const assets::AptBitmapFont& f) { float y = 0.f; for (const auto& [id, g] : f.glyphs) y = std::max(y, g.v + g.height); return static_cast<int>(std::ceil(y)) + 3; };
        if (body) { atlas[0] = body->atlas; atlas[1] = body->glow; free_y[0] = bottom(body->metrics); free_y[1] = bottom(body->glow_metrics); }
        if (title && title != body) { atlas[2] = title->atlas; free_y[2] = bottom(title->metrics); }
        std::map<std::uint32_t, std::vector<std::pair<std::uint16_t, assets::AptGlyph>>> symbols; // by the game font's atlas slot
        for (const auto& [name, retail] : pause_fonts) {
            const bool is_title = is_title_font(retail), is_blur = is_blur_font(retail);
            const assets::RasterFont* raster = is_title ? title : body;
            if (!raster || symbols.contains(retail.atlas.slot) || retail.atlas.slot >= pause_textures.size()) continue;
            auto& out = symbols[retail.atlas.slot];
            const std::size_t to = is_blur ? 1 : is_title && title != body ? 2 : 0;
            const float k = k_of(retail, *raster);
            const auto& from = pause_textures[retail.atlas.slot];
            auto& dst = atlas[to];
            for (const std::uint16_t code : {std::uint16_t(0x00AB), std::uint16_t(0x00BB)}) {
                const auto* g = retail.metrics.mapped_glyph(code);
                if (!g || g->width < 1.f || g->height < 1.f || k <= 0.f || from.rgba.size() < std::size_t(from.width) * from.height * 4) continue;
                const int w = std::max(1, static_cast<int>(std::lround(g->width / k))), h = std::max(1, static_cast<int>(std::lround(g->height / k)));
                if (free_x[to] + w + 2 > static_cast<int>(dst.width)) { free_x[to] = 2; free_y[to] += row_h[to] + 3; row_h[to] = 0; }
                if (free_y[to] + h + 2 > static_cast<int>(dst.height) || w + 4 > static_cast<int>(dst.width)) continue; // no room: the font's own
                const float x0 = g->u, y0 = g->v, x1 = g->u + g->width - 1.f, y1 = g->v + g->height - 1.f;
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x) { // bilinear, inside the glyph's own box
                        const float sx = std::clamp(x0 + (x + .5f) * g->width / w - .5f, x0, x1), sy = std::clamp(y0 + (y + .5f) * g->height / h - .5f, y0, y1);
                        const int ix = static_cast<int>(sx), iy = static_cast<int>(sy);
                        const int jx = std::min(ix + 1, static_cast<int>(x1)), jy = std::min(iy + 1, static_cast<int>(y1));
                        const float fx = sx - ix, fy = sy - iy;
                        const auto at = [&](int px, int py, int ch) { return static_cast<float>(from.rgba[(std::size_t(py) * from.width + std::size_t(px)) * 4 + std::size_t(ch)]); };
                        for (int ch = 0; ch < 4; ++ch) {
                            const float v = (at(ix, iy, ch) * (1.f - fx) + at(jx, iy, ch) * fx) * (1.f - fy) + (at(ix, jy, ch) * (1.f - fx) + at(jx, jy, ch) * fx) * fy;
                            dst.rgba[(std::size_t(free_y[to] + y) * dst.width + std::size_t(free_x[to] + x)) * 4 + std::size_t(ch)] = static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.f, 255.f)));
                        }
                    }
                assets::AptGlyph copy = *g;
                copy.u = static_cast<float>(free_x[to]);
                copy.v = static_cast<float>(free_y[to]);
                copy.width = static_cast<float>(w);
                copy.height = static_cast<float>(h);
                copy.advance = g->advance / k;
                copy.x_offset = g->x_offset / k;
                copy.y_offset = g->y_offset / k;
                out.emplace_back(code, copy);
                free_x[to] += w + 3;
                row_h[to] = std::max(row_h[to], h);
            }
        }
        bool table = false;
        std::uint32_t body_slot = 0, glow_slot = 0, title_slot = 0;
        if (body) { body_slot = custom_font_slot(0, std::move(atlas[0])); glow_slot = custom_font_slot(1, std::move(atlas[1])); table = true; }
        if (title) { title_slot = title == body ? body_slot : custom_font_slot(2, std::move(atlas[2])); table = true; }
        auto set = std::make_shared<assets::CustomFontSet>();
        set->body = body != nullptr;
        float label_k = 1.f; // the world labels' (custom_label_scale): the body font against Futura Std Medium
        if (const auto* medium = game("Futura Std Medium"); medium && body) label_k = cap(medium->metrics) / cap(body->metrics);
        assets::set_custom_label_scale(label_k);
        for (const auto& [name, retail] : pause_fonts) {
            const bool is_title = is_title_font(retail);
            const bool is_blur = is_blur_font(retail);
            const assets::RasterFont* raster = is_title ? title : body;
            for (const bool hud : {true, false}) {
                const float size = std::clamp(hud ? request.hud_size : request.menu_size, .25f, 4.f);
                if (!raster && size == 1.f) continue; // the game's binding as it is
                assets::AptFontBinding b = retail;
                const auto unit = unit_scale(retail);
                float k = 1.f;
                if (raster) {
                    const auto& metrics = is_blur ? raster->glow_metrics : raster->metrics;
                    k = k_of(retail, *raster);
                    b.metrics = metrics;
                    b.metrics.size = retail.metrics.size;
                    b.metrics.weight = retail.metrics.weight;
                    b.metrics.ascent = retail.metrics.ascent / k;
                    b.metrics.line_height = retail.metrics.line_height / k;
                    const auto& drawn = is_blur ? raster->glow : raster->atlas;
                    b.atlas = {is_blur ? glow_slot : is_title ? title_slot : body_slot, drawn.width, drawn.height};
                    if (const auto found = symbols.find(retail.atlas.slot); found != symbols.end())
                        for (const auto& [code, glyph] : found->second) { // the game's picture glyphs (above)
                            const auto id = static_cast<std::int32_t>(0x10000 + code);
                            b.metrics.glyphs.insert_or_assign(id, glyph);
                            b.metrics.character_map.insert_or_assign(code, id);
                        }
                }
                const float ox = retail.native_layout ? retail.native_layout->offset_x / k : 0.f, oy = retail.native_layout ? retail.native_layout->offset_y / k : 0.f;
                b.native_layout = assets::AptFontLayout{unit[0] * k * size, unit[1] * k * size, ox, oy};
                (hud ? set->hud : set->menu).insert_or_assign(name, std::move(b));
            }
        }
        std::cout << "CUSTOM_FONT body " << (body ? body->family : std::string("the game's")) << ", titles "
                  << (request.title_game ? std::string("the game's") : title ? title->family : std::string("the game's")) << ", HUD "
                  << static_cast<int>(std::lround(request.hud_size * 100.f)) << " %, menus " << static_cast<int>(std::lround(request.menu_size * 100.f))
                  << " %: " << set->hud.size() << " HUD / " << set->menu.size() << " menu bindings" << (status.empty() ? std::string() : " (" + status + ")") << '\n';
        assets::set_custom_fonts(set->hud.empty() && set->menu.empty() ? nullptr : std::move(set));
        assets::set_custom_font_status(status);
        return table;
    }
    std::optional<std::u16string> localize(std::string_view key) const { return pause_localization?pause_localization->find(key):std::nullopt; }
    // A texture for world passes that share the APT table (visual-indicator ribbons); by name, added once. If this
    // extends an already-uploaded table, the caller must upload the changed table before drawing it.
    std::uint32_t add_texture(assets::SkateTexture texture) {
        for (std::size_t i = 0; i < pause_textures.size(); ++i) if (pause_textures[i].name == texture.name) return static_cast<std::uint32_t>(i);
        pause_textures.push_back(std::move(texture));
        return static_cast<std::uint32_t>(pause_textures.size() - 1);
    }
    // ==== HUD Style ==== (assets/hud_style.hpp; research/modding/HUD_STYLE.md) the gameplay HUD from Skate 3's, Skate 2's or Skate 1's
    // own movies (user, 2026-12-09: "switch between skate 3/2/1 uis, keep the pause menu skate 3 just the HUD"). build() keeps Skate 3's
    // HUD movies by key (skate3_hud_movies_) and builds the HUD screens (build_hud_screens); a new game from the mod builds them again
    // (update_hud_style), each element from that game's movie of it (foreign_fe_movie: the player's data/fe/screens.big, read in place)
    // or, when that game has none or its movie does not run here, from Skate 3's. The screens a switch replaces are kept until the host
    // goes (retired_hud_): a pointer the frame took before the switch stays good. The menus never change.
    struct HudMovieKey{std::string_view skate3,skate1;}; // the key under data/fe in Skate 3 (= Skate 2's) and in Skate 1 ("" = none)
    static constexpr HudMovieKey kHudMovieKeys[]={
        {"source/screens/hud2/trickdisplay2","source/screens/hudComponents/trickdisplay"},{"source/screens/hud2/hudcentral",""},{"source/screens/hud2/hudtutorial",""},
        {"source/screens/hud2/hudobjective2",""},{"source/screens/hud2/huddistance",""},{"source/screens/hud2/leaderboardhud",""},
        {"source/screens/hud2/hudabd",""},{"source/screens/hud2/hudthrowmes",""},{"source/screens/hud2/dpo",""},
        {"source/screens/hud2/homscoring",""},{"source/screens/hud2/hudonlinevoting",""},{"source/screens/hud2/hud_online_eventlog2",""},
        {"source/screens/hud2/hudcountdown",""},{"source/screens/hud2/hudtimer","source/screens/hudComponents/timerhud"},{"source/screens/challenge/spotfound",""},
        {"source/screens/challenge/killedit",""},{"source/screens/challenge/ownthespot",""},
    };
    std::map<std::string,std::shared_ptr<assets::AptMovieContext>,std::less<>> skate3_hud_movies_;
    struct ForeignFrontEnd{bool opened=false;std::unique_ptr<assets::BigArchive> archive;std::map<std::string,std::shared_ptr<assets::AptMovieContext>,std::less<>> movies;};
    std::array<ForeignFrontEnd,2> foreign_fe_; // [0] Skate 2's, [1] Skate 1's
    std::vector<std::shared_ptr<void>> retired_hud_;
    std::uint64_t hud_style_revision_=0;
    std::uint64_t quick_change_revision_=0; // ==== quick change ==== bumped on each change (quick_change_revision)
    assets::HudGame hud_game_=assets::HudGame::skate3;
    bool hud_textures_added_=false;
    // A movie of Skate 2's / Skate 1's front end by key ("source/screens/hud2/trickdisplay2"), as load_movie reads Skate 3's: its fonts
    // the game's (the same Futura), its strings Skate 3's with Skate 2's and Skate 1's after them (build_localization), its textures
    // added to the UI table (hud_textures_added_: upload), its imports from the same front end. Its source is "[Skate 2] data/fe/...":
    // Movable HUD still finds the element by the path's end; Custom Font's pictures of words (Skate 3's texture ids) leave it alone.
    std::shared_ptr<assets::AptMovieContext> foreign_fe_movie(assets::HudGame game,const std::string& key){
        auto& fe=foreign_fe_[game==assets::HudGame::skate2?0:1];
        const std::string name=assets::hud_game_name(game);
        if(!fe.opened){
            fe.opened=true;
            const auto data=game==assets::HudGame::skate2?assets::find_skate2_data():assets::find_skate1_data();
            if(!data)std::cout<<"HUD_STYLE "<<name<<": its game files are not set up (config.ini "<<(game==assets::HudGame::skate2?"skate2_data":"skate1_data")<<")\n";
            else try{fe.archive=std::make_unique<assets::BigArchive>(*data/"fe"/"screens.big");std::cout<<"HUD_STYLE "<<name<<"'s front end "<<fe.archive->path().string()<<'\n';}
                catch(const std::exception& e){std::cout<<"HUD_STYLE "<<name<<"'s front end unavailable: "<<e.what()<<'\n';}
        }
        if(!fe.archive)return {};
        if(const auto it=fe.movies.find(key);it!=fe.movies.end())return it->second;
        const auto file=[&](std::string_view ext)->std::optional<std::vector<std::uint8_t>>{
            const auto* entry=fe.archive->find("data/fe/"+key+std::string(ext));
            if(!entry)return std::nullopt;
            try{return fe.archive->read(*entry);}catch(const std::exception& e){std::cout<<"HUD_STYLE "<<name<<" "<<key<<ext<<" unreadable: "<<e.what()<<'\n';return std::nullopt;}
        };
        const auto apt=file(".apt"),constants=file(".const");
        if(!apt||!constants){fe.movies.emplace(key,nullptr);return {};}
        const std::string source="["+name+"] data/fe/"+key+".apt";
        auto context=std::make_shared<assets::AptMovieContext>();
        try{
            context->asset=std::make_shared<assets::AptAsset>(assets::parse_apt(*apt,*constants,source));
            if(const auto geo=file(".geo"))context->geometry=std::make_shared<assets::AptGeometry>(assets::parse_apt_geo(*geo));
            else context->geometry=std::make_shared<assets::AptGeometry>();
        }catch(const std::exception& e){std::cout<<"HUD_STYLE "<<source<<" unreadable: "<<e.what()<<'\n';fe.movies.emplace(key,nullptr);return {};}
        context->fonts=pause_fonts;
        context->fallback_font="Futura Std Medium";
        context->localization_owner=pause_localization;
        context->localization=pause_localization.get();
        fe.movies.emplace(key,context);
        if(const auto rx2_bytes=file(".rx2"))try{
            const auto rx2_name="["+name+"] data/fe/"+key+".rx2";
            const auto rx2=assets::parse_rx2(*rx2_bytes,rx2_name);
            auto decoded=assets::decode_rx2_ui_textures(*rx2_bytes,rx2_name);
            const auto slot_base=static_cast<std::uint32_t>(pause_textures.size());
            pause_textures.insert(pause_textures.end(),std::make_move_iterator(decoded.begin()),std::make_move_iterator(decoded.end()));
            hud_textures_added_=hud_textures_added_||!decoded.empty();
            for(std::size_t i=0;i<rx2.textures.size()&&i<decoded.size();++i){
                const auto& texture=rx2.textures[i];
                const auto slash=texture.name.find_last_of("/\\");
                const auto stem=texture.name.substr(slash==std::string::npos?0:slash+1);
                const auto dot=stem.find(".Texture");
                if(dot==std::string::npos)continue;
                try{context->texture_slots[std::stoi(stem.substr(0,dot))]={slot_base+static_cast<std::uint32_t>(i),texture.width,texture.height};}catch(...){}
            }
        }catch(const std::exception& e){std::cout<<"HUD_STYLE "<<name<<" "<<key<<".rx2 undecodable: "<<e.what()<<'\n';}
        for(const auto& imported:context->asset->imports){
            auto child_key=std::filesystem::path(imported.file);child_key.replace_extension();
            auto child=foreign_fe_movie(game,child_key.generic_string());
            if(!child){std::cout<<"HUD_STYLE "<<name<<": unresolved import "<<imported.file<<" ("<<imported.name<<") of "<<key<<'\n';continue;}
            const auto target=std::find_if(child->asset->exports.begin(),child->asset->exports.end(),[&](const auto& e){return e.name==imported.name;});
            if(target==child->asset->exports.end()){std::cout<<"HUD_STYLE "<<name<<": no export "<<imported.name<<" in "<<imported.file<<'\n';continue;}
            context->imports[imported.character_id]={child,target->character_id};
        }
        return context;
    }
    // One HUD element: `make` builds it from a movie (and throws when that movie cannot be its screen); the HUD game's movie first.
    template<class Make> void hud_screen(std::string_view key,const char* label,Make&& make){
        std::shared_ptr<assets::AptMovieContext> foreign;
        for(const auto& k:kHudMovieKeys)if(k.skate3==key){
            if(hud_game_==assets::HudGame::skate2)foreign=foreign_fe_movie(hud_game_,std::string(k.skate3));
            else if(hud_game_==assets::HudGame::skate1&&!k.skate1.empty())foreign=foreign_fe_movie(hud_game_,std::string(k.skate1));
        }
        if(foreign)try{make(foreign);return;}
            catch(const std::exception& e){std::cout<<"HUD_STYLE "<<label<<": "<<assets::hud_game_name(hud_game_)<<"'s movie does not run here ("<<e.what()<<"): Skate 3's\n";}
        const auto own=skate3_hud_movies_.find(key);
        if(own==skate3_hud_movies_.end()||!own->second){std::cout<<label<<" source movie missing\n";return;}
        try{make(own->second);}catch(const std::exception& e){std::cout<<label<<" unavailable: "<<e.what()<<'\n';}
    }
    void build_hud_screens(){
        const auto retire=[this](auto& screen){if(screen)retired_hud_.push_back(std::shared_ptr<void>(std::move(screen)));};
        const auto images=[this](std::string_view path)->const assets::AptTextureBinding*{const auto it=fe_images.find(path);return it==fe_images.end()?nullptr:&it->second;};
        using Movie=std::shared_ptr<assets::AptMovieContext>;
        retire(trick_display);hud_screen("source/screens/hud2/trickdisplay2","TRICK_DISPLAY",[&](const Movie& m){
            trick_display=std::make_unique<assets::TrickDisplayScreen>(m);trick_display->imperial=[this]{return settings_.units!=0;};});
        retire(killed_it_);hud_screen("source/screens/challenge/killedit","KILLED_IT",[&](const Movie& m){killed_it_=std::make_unique<assets::KilledItScreen>(m);});
        retire(owned_it_);hud_screen("source/screens/challenge/ownthespot","OWNED_IT",[&](const Movie& m){owned_it_=std::make_unique<assets::KilledItScreen>(m,"ownthespot");});
        retire(hud_central);hud_screen("source/screens/hud2/hudcentral","HUD_CENTRAL",[&](const Movie& m){hud_central=std::make_unique<assets::HudCentralScreen>(m);});
        retire(hud_tutorial_);hud_screen("source/screens/hud2/hudtutorial","HUD_TUTORIAL",[&](const Movie& m){hud_tutorial_=std::make_unique<assets::HudTutorialScreen>(m);hud_tutorial_->textures=images;});
        retire(hud_objective);hud_screen("source/screens/hud2/hudobjective2","HUD_OBJECTIVE",[&](const Movie& m){hud_objective=std::make_unique<assets::HudObjectiveScreen>(m);});
        retire(hud_distance);hud_screen("source/screens/hud2/huddistance","HUD_DISTANCE",[&](const Movie& m){hud_distance=std::make_unique<assets::HudDistanceScreen>(m);});
        retire(hud_leaderboard_);hud_screen("source/screens/hud2/leaderboardhud","HUD Leaderboard",[&](const Movie& m){ // ==== Party Play ====
            hud_leaderboard_=std::make_unique<assets::HudLeaderboardScreen>(m);hud_leaderboard_->localize=[this](std::string_view id){return localize_utf8(id);};});
        retire(hud_abd_);hud_screen("source/screens/hud2/hudabd","HUD ABD",[&](const Movie& m){ // ==== Party Play ==== S.K.A.T.E.
            hud_abd_=std::make_unique<assets::HudAbdScreen>(m);configure_screen(*hud_abd_);hud_abd_->open();});
        // ==== Party Play ==== the S.K.A.T.E. / 1-Up letters, 1-Up's score to beat, Hall of Meat's bail score (research/PARTY_PLAY.md 15)
        retire(hud_throwmes_);hud_screen("source/screens/hud2/hudthrowmes","HUD ThrowDownMessage",[&](const Movie& m){
            hud_throwmes_=std::make_unique<assets::HudThrowMesScreen>(m);configure_screen(*hud_throwmes_);hud_throwmes_->open();});
        retire(hud_dpo_);hud_screen("source/screens/hud2/dpo","HUD DPO",[&](const Movie& m){
            hud_dpo_=std::make_unique<assets::HudDpoScreen>(m);configure_screen(*hud_dpo_);hud_dpo_->open();
            hud_dpo_->leaderboard_height=[this]{ // TU3's one _global: the leaderboard movie stores its height there (leaderboardhud 0x8C10)
                return hud_leaderboard_&&hud_leaderboard_->player()?hud_leaderboard_->player()->global_member("LeaderboardHUD_Height").to_number():0.0;};
            hud_dpo_->leaderboard_players=[this]{return hud_leaderboard_?hud_leaderboard_->data().count:0;};});
        retire(hud_homscoring_);hud_screen("source/screens/hud2/homscoring","HUD HOMScoring",[&](const Movie& m){
            hud_homscoring_=std::make_unique<assets::HudHomScoringScreen>(m);configure_screen(*hud_homscoring_);hud_homscoring_->open();});
        retire(hud_voting_);hud_screen("source/screens/hud2/hudonlinevoting","HUD OnlineVoting",[&](const Movie& m){ // ==== online ==== the vote on a run
            hud_voting_=std::make_unique<assets::HudVotingScreen>(m);hud_voting_->textures=images;});
        retire(hud_eventlog_);hud_screen("source/screens/hud2/hud_online_eventlog2","HUD OnlineEventLog",[&](const Movie& m){hud_eventlog_=std::make_unique<assets::HudEventLogScreen>(m);});
        retire(hud_countdown_);hud_screen("source/screens/hud2/hudcountdown","HUD Countdown",[&](const Movie& m){hud_countdown_=std::make_unique<assets::HudCountdownScreen>(m);});
        retire(hud_spotfound_);hud_screen("source/screens/challenge/spotfound","HUD SpotFound",[&](const Movie& m){hud_spotfound_=std::make_unique<assets::HudSpotFoundScreen>(m);});
        retire(contest_dpo_);hud_screen("source/screens/hud2/dpo","HUD dpo movie",[&](const Movie& m){ // ==== career story ====
            contest_dpo_=std::make_unique<assets::DpoHudScreen>(m);contest_dpo_->leaderboard_height=[this]{return contest_leaderboard_?contest_leaderboard_->height():0.f;};});
        retire(contest_leaderboard_);hud_screen("source/screens/hud2/leaderboardhud","HUD leaderboardhud movie",[&](const Movie& m){contest_leaderboard_=std::make_unique<assets::LeaderboardHudScreen>(m);});
        retire(hud_timer_);hud_screen("source/screens/hud2/hudtimer","HUD Timer",[&](const Movie& m){hud_timer_=std::make_unique<assets::HudTimerScreen>(m);}); // ==== missions ====
        hud_16_9_built_=assets::apt_hud_16_9();hud_edge_built_=assets::apt_hud_edge_offset(); // ==== 16:9 HUD Area ==== (update_hud_edge)
    }
    // ==== 16:9 HUD Area ==== the HUD screens lay their edge clips out from Screen_EdgeOffset when they are built: Movable HUD's 16:9 HUD
    // Area switched (assets::apt_hud_16_9) where that changes the offset (a screen wider than 16:9), they are built again, as for a HUD
    // Style change. True when the UI texture table grew (the caller uploads it). A window changing shape alone does not rebuild them.
    bool hud_16_9_built_=false;double hud_edge_built_=0.0;
    bool update_hud_edge(){
        const bool on=assets::apt_hud_16_9();
        if(on==hud_16_9_built_)return false;
        hud_16_9_built_=on;
        if(const double edge=assets::apt_hud_edge_offset();edge==hud_edge_built_)return false;
        build_hud_screens();
        std::cout<<"HUD_AREA 16:9 HUD Area "<<(on?"on":"off")<<": the HUD screens built again (edge offset "<<hud_edge_built_<<")\n";
        return std::exchange(hud_textures_added_,false);
    }
    bool hud_built_16_9_for_test()const{return hud_16_9_built_;}double hud_built_edge_for_test()const{return hud_edge_built_;}
    // The mod's game, when it changed: the HUD screens built again. True when the UI texture table grew (the caller uploads it).
    bool update_hud_style(){
        const auto& request=assets::hud_style_request();
        if(request.revision==hud_style_revision_)return false;
        hud_style_revision_=request.revision;
        auto game=request.game;
        if(game!=assets::HudGame::skate3&&!assets::hud_game_available(game)){
            std::cout<<"HUD_STYLE "<<assets::hud_game_name(game)<<" asked for, its game files are not set up: Skate 3's HUD\n";
            game=assets::HudGame::skate3;
        }
        if(game==hud_game_)return false;
        hud_game_=game;
        build_hud_screens();
        std::cout<<"HUD_STYLE "<<assets::hud_game_name(game)<<"'s HUD\n";
        return std::exchange(hud_textures_added_,false);
    }
    assets::HudGame hud_game()const{return hud_game_;} // the HUD built now (tests)
    // ==== custom maps ==== a map's picture (Blender's top-down render of it) for New Park's picture box, under the image name
    // the "Custom Maps" templates carry (custom_<map>). It is fitted into a picture of the retail templates' size, the rest
    // left clear, at the shape that the box shows undistorted. Extends the texture table: upload it afterwards.
    // A map's name as its ids and picture name spell it: lower case letters and digits, anything else an underscore
    // (custom_challenges.hpp challenge_id).
    static std::string custom_map_key(std::string map){
        for(auto& c:map)c=std::isalnum(static_cast<unsigned char>(c))?static_cast<char>(std::tolower(static_cast<unsigned char>(c))):'_';
        return map;}
    void add_custom_map_picture(const std::string& map,std::uint32_t pw,std::uint32_t ph,const std::vector<std::uint8_t>& rgba){
        static constexpr std::string_view folder="fe\\source\\images\\skatepark\\";
        if(!pw||!ph||rgba.size()<std::size_t(pw)*ph*4)return;
        std::uint32_t w=512,h=512;
        for(const auto& [key,binding]:fe_images)if(key.starts_with(folder)&&key.find("custom_",folder.size())!=folder.size()&&binding.width&&binding.height){w=binding.width;h=binding.height;break;}
        assets::SkateTexture out;out.width=w;out.height=h;out.rgba.assign(std::size_t(w)*h*4,0);
        // The box is 16:9 whatever the texture's own shape (the retail pictures are stretched into it): a texel is
        // box_aspect * h / w times as wide as it is high on screen, so the map is drawn that much narrower in the texture.
        const float texel_aspect=(16.f/9.f)*static_cast<float>(h)/static_cast<float>(w);
        const float fit=std::min(static_cast<float>(w)*texel_aspect/static_cast<float>(pw),static_cast<float>(h)/static_cast<float>(ph)); // screen-square units per picture pixel
        const std::uint32_t dw=std::clamp<std::uint32_t>(static_cast<std::uint32_t>(static_cast<float>(pw)*fit/texel_aspect),1,w),dh=std::clamp<std::uint32_t>(static_cast<std::uint32_t>(static_cast<float>(ph)*fit),1,h);
        const std::uint32_t x0=(w-dw)/2,y0=(h-dh)/2;
        std::uint32_t sum=2166136261u; // the name tells one export's picture from the next (a texture is added once per name)
        for(std::uint32_t y=0;y<dh;++y)for(std::uint32_t x=0;x<dw;++x){
            const std::size_t from=(std::size_t(std::min(ph-1,y*ph/dh))*pw+std::min(pw-1,x*pw/dw))*4,to=(std::size_t(y0+y)*w+x0+x)*4;
            for(std::size_t k=0;k<4;++k){out.rgba[to+k]=rgba[from+k];sum=(sum^rgba[from+k])*16777619u;}}
        out.name="custom_map_picture:"+map+":"+std::to_string(sum);
        fe_images[std::string(folder)+"custom_"+custom_map_key(map)]={add_texture(std::move(out)),w,h};
    }
    bool same_ui_textures(const PauseMenuHost& other) const {
        if(pause_textures.size()!=other.pause_textures.size())return false;
        for(std::size_t i=0;i<pause_textures.size();++i){const auto& a=pause_textures[i];const auto& b=other.pause_textures[i];
            if(a.name!=b.name||a.width!=b.width||a.height!=b.height||a.rgba!=b.rgba)return false;
        }
        return true;
    }
    assets::TrickDisplayScreen* trick_display_screen()const{return trick_display.get();}
    assets::HudCentralScreen* hud_central_screen()const{return hud_central.get();}
    assets::KilledItScreen* killed_it_screen()const{return killed_it_.get();} // ==== career chain ==== KilledItHUD (screens/challenge/killedit)
    assets::KilledItScreen* owned_it_screen()const{return owned_it_.get();}   // ==== career story ==== OwnedItHUD (screens/challenge/ownthespot)
    assets::KilledItScreen* photo_treatment_screen()const{return photo_treatment_.get();} // ==== career story ==== hudComponents/phototreatment
    // ==== career story ==== the story's map tutorial (Events type 68 ShowMapTutorial -> FE state 71 FrontEndState_MapTutorial ->
    // screen 99 FMV_tutorial_map = tutorial_videos/map_tutorial, RECOVERED in menu-tutorial-tsm-report.md): a timed Challenge Map
    // walkthrough with no input (its UpdateInput is empty); it ends at ScreenManager.OutroComplete (frame 1395). False: no movie.
    bool start_map_tutorial(){if(!map_tutorial_)return false;map_tutorial_->show();map_tutorial_on_=true;map_tutorial_seconds_=0.;
        std::cout<<"MAP_TUTORIAL started (tutorial_videos/map_tutorial SetState 0, 1)"<<std::endl;return true;}
    bool map_tutorial_running()const{return map_tutorial_on_;}
    assets::HudTutorialScreen* hud_tutorial_screen()const{return hud_tutorial_.get();} // ==== career chain ==== tutorial callouts
    // ==== missions ==== the end-of-challenge screen (hudComponents/endchallenge_small).
    // A loss opens hudComponents/challengefailed_small instead (FrontEndState_EndChallengeOptions screens 42 / 45; same
    // Mission natives, ID_CHALLENGE_FAILED_COMMENT0..4).
    // `tables`: the graph's results tables; a WIN with at least two rows opens the standings screen (TU3
    // FrontEndState_EndChallengeOptions::OnEnter 825F0CE8: screen 33 hudComponents/endchallengeoptions), which holds the buttons.
    // `throwdown` 1 (a 1-Up) / 2 (S.K.A.T.E.): the result is challenge/throwdownresults (screen 24), won or lost.
    // `photos` >= 0: the photo picker challenge/photoselect (screen 89) with that many shots (FrontEnd.OpenPhotoSelection).
    // `teams`: a team challenge's result, hudComponents/endchallenge_teams (screen 35: TU3 opens it for every dialog of a team
    // activity, won or lost, a round's or the final one).
    bool open_end_challenge(std::vector<assets::EndMissionOption> slots,bool won,bool killed_it,std::vector<assets::EndChallengeTable> tables={},int throwdown=0,int photos=-1,
                            std::optional<assets::EndChallengeTeams> teams=std::nullopt){
        auto* screen=won?end_challenge_.get():end_failed_.get();
        if(teams&&end_teams_){screen=end_teams_.get();end_teams_->set_team_results(std::move(*teams));}
        else if(photos>=0&&end_photo_){screen=end_photo_.get();end_photo_->set_photo_selection(photos,photos>=2,0);
            photo_slots_=slots;photo_won_=won;magazine_wait_=false;magazine_capture_=false;}
        else if(throwdown&&end_throwdown_&&!tables.empty()){screen=end_throwdown_.get();end_throwdown_->set_tables(std::move(tables));end_throwdown_->set_throwdown(throwdown);}
        else if(won&&end_table_&&!tables.empty()&&tables.front().rows.size()>=2){screen=end_table_.get();end_table_->set_tables(std::move(tables));}
        if(!screen)return false;
        if(hud_central&&hud_central->showing())hud_central->hide(); // EndChallengeOptions::OnEnter 825F0CE8 clears the central HUD (SetState 5)
        screen->setup(std::move(slots),won,killed_it);screen->open();return true;}
    assets::EndChallengeScreen* open_end_screen()const{
        if(end_challenge_&&end_challenge_->is_open())return end_challenge_.get();
        if(end_table_&&end_table_->is_open())return end_table_.get();
        if(end_throwdown_&&end_throwdown_->is_open())return end_throwdown_.get();
        if(end_photo_&&end_photo_->is_open())return end_photo_.get();
        if(end_magazine_&&end_magazine_->is_open())return end_magazine_.get();
        if(end_teams_&&end_teams_->is_open())return end_teams_.get();
        if(end_failed_&&end_failed_->is_open())return end_failed_.get();return nullptr;}
    // ==== peds ==== Sk8::FE::ChaseArrowMan (Render 825E2B80, the HUD pass): the arrows over the pedestrians angry at the player, screen
    // sprites the gameplay host places each frame. (x, y): the anchor in UI NDC (y down); `size`: the 64 px quad's side in NDC y units;
    // `angle`: radians the sprite turns about the anchor (0 on screen; off screen it points at the pedestrian); `aspect` width / height.
    struct ChaseArrowSprite { float x = 0.f, y = 0.f, size = 0.f, angle = 0.f, aspect = 16.f / 9.f; std::uint32_t texture = 0; };
    void set_chase_arrows(std::vector<ChaseArrowSprite> sprites){chase_arrows_=std::move(sprites);}
    std::vector<ChaseArrowSprite> chase_arrows_;
    bool end_challenge_active()const{return open_end_screen()!=nullptr;}
    bool presentation_locked()const{return presentation_lock_;} // ==== challenge result ==== Progression.LockForPresentation: the game is paused
    bool presentation_lock_=false;
    // ==== Party Play ==== the versus results (challenge/throwdownresults): rows, letters / ranks and the party's end options.
    bool open_throwdown_results(std::vector<assets::EndMissionOption> slots,int type,std::string title,std::vector<assets::ThrowdownRow> rows,bool won){
        if(!throwdown_results_)return false;throwdown_results_->setup(std::move(slots),type,std::move(title),std::move(rows),won);
        if(throwdown_results_->is_open())throwdown_results_->close();throwdown_results_->open();
        {char* e=nullptr;std::size_t n=0;const bool trace=_dupenv_s(&e,&n,"SKATE3_TRACE_THROWDOWN")==0&&e;std::free(e);
         if(trace&&throwdown_results_->player()){ // test aid: the letter strips' frames / labels after FillData
            std::function<void(const assets::AptInstance&,int)> walk=[&](const assets::AptInstance& i,int depth){
                if(i.name().starts_with("mcSkate")||i.name().starts_with("mc1Up")||i.name().starts_with("mcStrip")){
                    std::string labels;for(const char* l:{"0","1","2","3","4","5","empty","skate","1up"})if(const auto f=i.frame_of_label(l))labels+=std::string(" ")+l+"="+std::to_string(*f);
                    std::cerr<<"THROWDOWN clip "<<i.name()<<" frame "<<i.current_frame()<<"/"<<i.frame_count()<<" labels"<<labels<<std::endl;}
                if(depth<8)i.for_each_child([&](const assets::AptInstance& c){walk(c,depth+1);});};
            walk(throwdown_results_->player()->root(),0);}}
        return true;}
    bool throwdown_results_active()const{return throwdown_results_&&throwdown_results_->is_open();}
    std::optional<assets::EndMissionOption> throwdown_results_input(assets::FeInput input){
        if(!throwdown_results_active())return std::nullopt;
        if(throwdown_results_->input(input)){throwdown_results_->close();return throwdown_results_->take_choice();}
        return std::nullopt;}
    assets::ThrowdownResultsScreen* throwdown_results()const{return throwdown_results_.get();}
    // ==== career story ==== the profile's teammates' names in roster order (TeamData member record t - 1 is teammate t's
    // name, TU3 8255A038); empty without a team in the save.
    std::vector<std::string> teammate_names(){
        std::vector<std::string> out;
        try{auto& profile=profile_save();
            if(const auto* t=profile.leaf(assets::save_tag::career_group,assets::kSaveTeamDataTag)){
                const auto team=assets::decode_save_team_data(*t);
                int active=0;for(const auto& member:team.members)active+=member.active?1:0; // GetNumActiveMembers 827CAEE8 (the player counts)
                for(int i=0;i+1<active;++i)out.push_back(assets::SaveTeamData::text(team.members[static_cast<std::size_t>(i)].name));}}
        catch(const std::exception&){}
        // Test hook (hidden runs cannot type in the name popup): SKATE3_TEST_TEAMMATE_NAMES=a,b names the unnamed teammates.
        {char* test=nullptr;std::size_t test_size=0;
            if(_dupenv_s(&test,&test_size,"SKATE3_TEST_TEAMMATE_NAMES")==0&&test&&*test){
                std::string_view rest(test);
                for(auto& name:out){const auto comma=rest.find(',');if(name.empty())name=std::string(rest.substr(0,comma));if(comma==std::string_view::npos)break;rest.remove_prefix(comma+1);}}
            std::free(test);}
        return out;}
    // ==== career story ==== the photo picker's shot (0-based) while it is open: the held photo scene shows that shot.
    // (also while the magazine page of that photo is up: the held scene stays behind it)
    std::optional<int> photo_index()const{return end_photo_&&(end_photo_->is_open()||magazine_open())?std::optional<int>(end_photo_->photo_index()):std::nullopt;}
    // ==== career story ==== the magazine page after the photo picker (TU3: the picker's confirm 82617FE8 pushes FE state 69
    // FrontEndState_MagazinePromo for a cover challenge). `state` = the page (the movie's SetState 0..6), -1 = the challenge
    // is no cover: the picker's A is the choice at once. With a page: A in the picker holds the choice, the host takes the
    // photo (take_magazine_capture -> a frame without UI -> the "photo:career" image), then show_magazine() swaps the
    // picker for the page; the page's A / B are the picker's option slots 0 / 1.
    void set_magazine_page(int state){magazine_state_=state;}
    bool magazine_open()const{return end_magazine_&&end_magazine_->is_open();}
    bool magazine_waiting()const{return magazine_wait_;}
    bool take_magazine_capture(){return std::exchange(magazine_capture_,false);}
    static constexpr std::uint32_t kCareerPhotoWidth=1280,kCareerPhotoHeight=1280; // (stretched to the page clip: 560:720 .. 1280:648 crops)
    std::optional<std::uint32_t> career_photo_slot()const{return career_photo_slot_;}
    void show_magazine(){
        if(!magazine_wait_||!end_magazine_)return;
        magazine_wait_=false;
        if(end_photo_&&end_photo_->is_open())end_photo_->close();
        end_magazine_->set_magazine(magazine_state_,"photo:career");
        end_magazine_->setup(photo_slots_,photo_won_,false);end_magazine_->open();
        queue_fe_sound(0x93A305B8u); // the page appears (FrontEndState_MagazinePromo update 8264E778, phase 2 -> 3)
        std::cout<<"MISSION_END_SCREEN magazine page "<<magazine_state_<<std::endl;}
    // ==== career chain ==== the rewards overlay (screens/unlock/unlockoverlay, FERewardSummary) after the result screen's Continue.
    bool open_reward_summary(const assets::RewardSummaryModel& model){if(!reward_summary_)return false;reward_summary_->setup(model);reward_summary_->open();return true;}
    bool reward_summary_active()const{return reward_summary_&&reward_summary_->is_open();}
    // A pad input for the open rewards overlay; true once it closes.
    bool reward_summary_input(assets::FeInput input){
        if(!reward_summary_active())return false;reward_summary_->input(input);
        if(reward_summary_->done()){reward_summary_->close();return true;}return false;}
    assets::RewardSummaryScreen* reward_summary()const{return reward_summary_.get();}
    // ==== career story ==== the milestone unlock screen (FE state 65): opened after the rewards overlay when the progression
    // saved rewards to show; A pages it and closes it after the last page (true then).
    bool open_milestone_unlock(const assets::MilestoneUnlockModel& model){if(!milestone_unlock_||model.names.empty())return false;milestone_unlock_->setup(model);milestone_unlock_->open();return true;}
    bool milestone_unlock_active()const{return milestone_unlock_&&milestone_unlock_->is_open();}
    bool milestone_unlock_input(assets::FeInput input){
        if(!milestone_unlock_active())return false;milestone_unlock_->input(input);
        if(milestone_unlock_->done()){milestone_unlock_->close();return true;}return false;}
    assets::MilestoneUnlockScreen* milestone_unlock()const{return milestone_unlock_.get();}
    // ==== career story ==== the teammate unlock screen (FE state 66), after the milestone pages; A on any row leaves (true then)
    bool open_teammate_unlock(assets::TeammateUnlockModel model){
        if(!teammate_unlock_)return false;
        if(team_){model.team_name=team_->team_name();model.logo_asset=team_->logo_asset();}
        teammate_index_=model.index;teammate_named_=false;teammate_row_ran_=false;teammate_name_.reset();
        teammate_model_=model;
        teammate_unlock_->setup(std::move(model));teammate_unlock_->open();return true;}
    // ==== career story ==== back on the New Teammate screen after Preset Skaters (TU3 pops FE 68 back to state 66): the name is
    // already in the team record, so A runs the row at once (no keyboard).
    bool reopen_teammate_unlock(){
        if(!teammate_unlock_)return false;
        teammate_named_=true;teammate_row_ran_=true;teammate_name_.reset();
        teammate_unlock_->setup(teammate_model_);teammate_unlock_->open();return true;}
    int teammate_chosen_row()const{return teammate_unlock_?teammate_unlock_->chosen():-1;} // 0 Customize, 1 Preset Skaters, 2 Continue
    int teammate_index()const{return teammate_index_;}
    // ==== career story ==== Preset Skaters: ImportSkater (FE 68) in its preset mode over the game; take_teammate_preset gives the
    // chosen preset (0..9) once; teammate_presets_open is false once the list has left (a pick or B)
    bool open_teammate_presets(){
        if(!import_skater_)return false;
        import_skater_->preset_mode=true;teammate_preset_.reset();
        import_skater_->preset_chosen=[this](int row){if(row>=1&&row<=10)teammate_preset_=row-1;};
        const bool opened=pause_fe->open_screen_alone("ImportSkater");
        if(opened)pause_fe->pop_to_world(); // leaving it goes back to the game (and the New Teammate screen), not the pause menu
        teammate_presets_=opened;return opened;}
    bool teammate_presets_open()const{return teammate_presets_&&import_skater_&&import_skater_->is_open();}
    bool teammate_preset_picked()const{return teammate_preset_.has_value();}
    void close_teammate_presets(){if(teammate_presets_open()){pause_fe->pop_to_world();pause_fe->input(assets::FeInput::back);}} // the pick leaves the list as B does (TU3: the install runs, then PopState to 66)
    // each frame while the list is open: its B goes back to the game (pop_to_world lasts one input, an up / down drops it)
    void keep_presets_over_world(){if(teammate_presets_open())pause_fe->pop_to_world();}
    bool teammate_presets_running()const{return teammate_presets_;}
    std::optional<int> take_teammate_preset(){teammate_presets_=false;if(import_skater_){import_skater_->preset_mode=false;import_skater_->preset_chosen=nullptr;}return std::exchange(teammate_preset_,std::nullopt);}
    bool teammate_unlock_active()const{return teammate_unlock_&&teammate_unlock_->is_open();}
    // TU3 OnMenuSelect 8264FB90: every row, Continue too, first asks the teammate's name with the keyboard (the entry popup,
    // text_entry framework); the row runs once a name is accepted (HOST: every row continues), B on the keyboard stays on the
    // menu. teammate_name_prompt off (scripted hidden runs): the row runs at once and no name is written.
    bool teammate_name_prompt=true;
    bool teammate_unlock_input(assets::FeInput input){
        if(!teammate_unlock_active())return false;
        if(name_entry_&&name_entry_->is_open()){ // the keyboard owns the pad: A accepts, B cancels (teammate_unlock_poll runs the row)
            if(name_entry_->input(input))name_entry_->close();
            return false;
        }else if(input==assets::FeInput::select&&teammate_name_prompt&&!teammate_named_&&team_
                 &&team_->open_new_teammate_name_entry([this](const std::string& name){teammate_name_=name;teammate_named_=true;}))return false;
        teammate_unlock_->input(input);
        if(teammate_unlock_->done()){teammate_unlock_->close();return true;}return false;}
    // Each frame while the screen is open: once a name was accepted and the keyboard has left, the chosen row runs (TU3 OnUpdate
    // 8264F750: +132 "row ready"). True when the screen closed.
    bool teammate_unlock_poll(){
        if(!teammate_unlock_active()||!teammate_named_||teammate_row_ran_)return false;
        if(name_entry_&&name_entry_->is_open()){if(name_entry_->entering())return false;name_entry_->close();}
        teammate_row_ran_=true;teammate_unlock_->input(assets::FeInput::select);
        if(teammate_unlock_->done()){teammate_unlock_->close();return true;}return false;}
    // The name typed for the teammate the screen was showing (his index 1..4), once.
    std::optional<std::pair<int,std::string>> take_teammate_name(){
        if(!teammate_name_)return std::nullopt;
        auto out=std::make_pair(teammate_index_,std::move(*teammate_name_));teammate_name_.reset();return out;}
    assets::TeammateUnlockScreen* teammate_unlock()const{return teammate_unlock_.get();}
    assets::HudTimerScreen* hud_timer_screen()const{return hud_timer_.get();}
    // ==== demo files v2 ==== the recording marker (Community Edition, HOST): while a demo records, a red dot and the recording's
    // running time in a top corner, both on the retail hud2/hudtimer movie (two more instances of the challenge timer: the
    // game's own font and colours; user rule: HUD info goes through the game's movies). The dot blinks off for half a second
    // every four. nullopt hides it. `offset`: where the two sit, in the movie's stage units from where the movie puts its timer.
    void set_recording_marker(std::optional<double> seconds){
        if(!rec_dot_||!rec_time_)return;
        if(!seconds){rec_dot_->set_text(std::nullopt,true);rec_time_->set_text(std::nullopt,false);return;}
        const auto whole=static_cast<long long>(std::max(0.0,*seconds));
        char time[32];
        if(whole>=3600)std::snprintf(time,sizeof time,"%lld:%02lld:%02lld",whole/3600,whole/60%60,whole%60);
        else std::snprintf(time,sizeof time,"%lld:%02lld",whole/60,whole%60);
        const bool dot_on=std::fmod(std::max(0.0,*seconds),4.0)<3.5;
        rec_dot_->set_text(rec_dot_text_,true);rec_dot_->set_blank(!dot_on);
        rec_time_->set_text(std::string(time),false);
    }
    bool recording_marker_loaded()const{return rec_dot_&&rec_time_;}
    assets::HudCountdownScreen* hud_countdown_screen()const{return hud_countdown_.get();} // ==== Party Play ==== 3-2-1-GO
    assets::HudSpotFoundScreen* hud_spotfound_screen()const{return hud_spotfound_.get();} // ==== Party Play ==== the spot intro's event banner
    assets::HudLeaderboardScreen* hud_leaderboard_screen()const{return hud_leaderboard_.get();} // ==== Party Play ==== leaderboard
    assets::HudAbdScreen* hud_abd_screen()const{return hud_abd_.get();} // ==== Party Play ==== S.K.A.T.E.'s already-been-done / set / copy column
    assets::HudThrowMesScreen* hud_throwmes_screen()const{return hud_throwmes_.get();} // ==== Party Play ==== S.K.A.T.E. / 1-Up letters
    assets::HudDpoScreen* hud_dpo_screen()const{return hud_dpo_.get();} // ==== Party Play ==== 1-Up's score to beat, Session Spot's score
    assets::HudHomScoringScreen* hud_homscoring_screen()const{return hud_homscoring_.get();} // ==== Party Play ==== Hall of Meat's bail score
    // ==== Party Play ==== HUD2.Show('main', TrickDisplayHUD, on): S.K.A.T.E. hides the trick display (trick text, score, multiplier)
    // for the whole game; its movie neither updates nor draws while hidden (the component's update stops, research/PARTY_PLAY.md 14)
    void set_trick_display_hidden(bool hidden){trick_display_hidden_=hidden;}
    bool trick_display_hidden()const{return trick_display_hidden_;} // ==== demo files v2 ==== the HUD a demo keeps (demo_hud.hpp)
    // ==== demo files v2 ==== the Replay Editor's "HUD" row (user 2026-12-06: "toggle UI on/off in replay playback"): the game's HUD over
    // the replay as it was at the tick on screen (main.cpp puts it on the movies from the run's notes, demo_hud.hpp). On by default; a
    // played demo's frames (before its editor opens) follow it too.
    void set_replay_hud(bool on){replay_hud_=on;}
    bool replay_hud()const{return replay_hud_;}
    void set_demo_playing(bool on){demo_playing_=on;}
    // ==== demo render ==== (user 2026-12-15: "dont show fps or media player in demo rendering") a video is being rendered: no FPS
    // counter, no now-playing card in its frames
    bool rendering_video=false;
    // ==== Party Play ==== the gFETrickGuideGestures name of a scoring_trick's first input (TrickButtonInputs Hash_03ACC9F200807B87
    // [0], 58 / 59 -> none), read from db.big at run time; "" when the trick or the field is missing
    std::string trick_gesture(std::string_view identifier){
        if(identifier.empty())return {};
        if(const auto it=trick_gestures_.find(identifier);it!=trick_gestures_.end())return it->second;
        const auto input=trick_first_input(identifier);
        const std::string out=input?assets::TrickAnalyzerHud::gesture_name(*input):std::string();
        trick_gestures_.emplace(std::string(identifier),out);
        return out;}
    // A scoring_trick's first input (TrickButtonInputs Hash_03ACC9F200807B87 [0], 58 / 59 -> 0) from db.big; nullopt when the trick or
    // the field is missing (==== retail direct ==== the trick analyzer's converted private/menu/analyzer.txt held the same values)
    std::optional<int> trick_first_input(std::string_view identifier) const{
        if(identifier.empty()||!sound_db)return std::nullopt;
        try{const auto& db=*sound_db;
            const auto* c=db.find_collection("scoring_trick",identifier);
            if(!c){std::string low(identifier);for(auto& ch:low)ch=static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));c=db.find_collection("scoring_trick",low);}
            if(c)if(const auto f=db.resolve_field(*c,0x03ACC9F200807B87ull);f&&f->value&&f->value->array&&!f->value->array->items.empty()&&f->value->array->items.front().size()>=4){
                const auto& b=f->value->array->items.front();
                const int input=static_cast<int>(std::uint32_t{b[0]}<<24|std::uint32_t{b[1]}<<16|std::uint32_t{b[2]}<<8|b[3]);
                return input==58||input==59?0:input;}
        }catch(const std::exception&){}
        return std::nullopt;}
    assets::HudVotingScreen* hud_voting_screen()const{return hud_voting_.get();} // ==== online ==== the vote on a run (hud2/hudonlinevoting)
    assets::HudEventLogScreen* hud_eventlog_screen()const{return hud_eventlog_.get();} // ==== online ==== the event log, top left: joins, leaves, chat (hud2/hud_online_eventlog2)
    assets::LeaderboardHudScreen* contest_leaderboard_screen()const{return contest_leaderboard_.get();} // ==== career story ==== hud2/leaderboardhud
    assets::DpoHudScreen* contest_dpo_screen()const{return contest_dpo_.get();}                         // ==== career story ==== hud2/dpo
    // A pad input for the open end screen; the resolved choice once it is made (the screen then closes).
    std::optional<assets::EndMissionOption> end_challenge_input(assets::FeInput input){
        auto* screen=open_end_screen();if(!screen)return std::nullopt;
        if(magazine_wait_)return std::nullopt; // the photo is being taken: the picker takes nothing more
        if(screen==end_magazine_.get()){ // FrontEndState_MagazinePromo input 8264EA88: A 0xEA167A71, B 0x4CC8B818
            if(input==assets::FeInput::select)queue_fe_sound(0xEA167A71u);else if(input==assets::FeInput::back)queue_fe_sound(0x4CC8B818u);}
        if(screen->input(input)){
            if(screen==end_photo_.get()&&end_photo_->photo_confirmed()&&magazine_state_>=0&&end_magazine_&&career_photo_slot_){
                (void)screen->take_choice();magazine_wait_=true;magazine_capture_=true;return std::nullopt;} // the page first
            screen->close();return screen->take_choice();}
        return std::nullopt;}
    // ==== Party Play ==== the option a button would pick on the open end options (throwdown results or end challenge), unpicked.
    std::optional<assets::EndMissionOption> end_option_for(assets::FeInput input)const{
        if(throwdown_results_active())return throwdown_results_->option_for(input);
        if(const auto* screen=open_end_screen())return screen->option_for(input);
        return std::nullopt;}
    // FrontEndState_EndChallengeOptions::OptionSelect 0x825F13F8 (R): Exit Party Play (16) always opens popup 0xD5 and Retry /
    // Rematch (1 / 2) popup 0xD9 when the state's +61 is set (OpenContinueRetryDialog's first argument, the graphs' "won"), both
    // WARNING / description / No, Yes (templates at 0x8302804C + 56 n); only Yes (1) runs the option (sub_825F1B08 / sub_825F1A08),
    // No closes the popup and the end options stay (the state is not popped). B cancels: I (as the crossbar's confirmations).
    bool open_end_popup(std::string description){
        if(!end_popup_)return false;
        end_popup_->title_id="ID_COMMON_WARNING_TITLE";end_popup_->description_id=std::move(description);
        end_popup_->options={"ID_COMMON_NO","ID_COMMON_YES"};end_popup_->default_option=0;end_popup_->cancelable=true;
        end_popup_answer_.reset();
        end_popup_->chosen=[this](int i){end_popup_answer_=i==1;};
        end_popup_->cancelled=[this]{end_popup_answer_=false;};
        if(end_popup_->is_open())end_popup_->close();
        end_popup_->open();std::cout<<"END_POPUP "<<end_popup_->description_id<<'\n';return true;}
    bool end_popup_active()const{return end_popup_&&end_popup_->is_open()&&!end_popup_answer_;}
    // A pad input for the popup; the answer (true = Yes) once it closes.
    std::optional<bool> end_popup_input(assets::FeInput input){
        if(!end_popup_active())return std::nullopt;
        if(end_popup_->input(input))end_popup_->close();
        return std::exchange(end_popup_answer_,std::nullopt);}
    // Yes: the end options leave with the chosen option (the state pops).
    void close_end_screens(){
        if(throwdown_results_active())throwdown_results_->close();
        if(auto* screen=open_end_screen())screen->close();}
    assets::HudObjectiveScreen* hud_objective_screen()const{return hud_objective.get();}
    assets::HudDistanceScreen* hud_distance_screen()const{return hud_distance.get();}
    assets::FreeSkateOptionsScreen* freeskate_options_screen()const{return freeskate_options.get();}
    assets::FreeSkateOptionsModel& freeskate_options_model(){return freeskate_model;}
    // ==== session marker ==== the LB quick menu (hud2/hudphonelist) and its model; the host opens / closes it.
    assets::PhoneListScreen* phone_list_screen()const{return phone_list.get();}
    assets::PhoneListModel& phone_list_model(){return phone_list_model_;}
    // HOST stand-in for TU3's teleport static. TU3: cMsgTeleportEffectAmount 0xFAF37902 (the hold progress 0..1, then 1.0 for
    // 3 ticks) -> VDManager handler 827A9C60 -> VDReader slot 1 (no smoothing) -> PostFX::SetNoiseParameters 827EDE58 mixes the
    // scene and a per-frame noise pass by (1 - t, t); off on the first tick without a post (research/SESSION_MARKER.md, "The noise
    // pass"). Drawn by the renderer's last FE blur pass (render::ScreenBlur::noise) while the pause menu is closed.
    void set_teleport_progress(float progress){teleport_progress=progress;}
    // PostFX::SetNoiseParameters 827EDE58, once per drawn frame: phases +0.045 / +0.06 wrapping at 4 become the f_NoiseDotP1 /
    // f_NoiseDotP2 weights (phase p in [k, k+1): k+1 - p on channel k, p - k on channel k+1, channel 3 fading into 0); f_NoiseScroll
    // = four RandomImpl values / 65536 (HOST: a 32-bit LCG in place of rw::math::RandomImpl); f_NoiseFade = (1 - t, t).
    static void noise_weights(float phase,float out[4]){
        for(int c=0;c<4;++c)out[c]=0.f;
        const int k=static_cast<int>(phase); const float f=phase-static_cast<float>(k);
        out[k&3]=1.f-f; out[(k+1)&3]=f;
    }
    void marker_noise(render::ScreenBlur& blur,float t){
        noise_phase[0]+=0.045f; noise_phase[1]+=0.06f;
        for(float& p:noise_phase) if(p>=4.f) p-=4.f;
        noise_weights(noise_phase[0],blur.noise_p1); noise_weights(noise_phase[1],blur.noise_p2);
        for(float& s:blur.noise_scroll){
            noise_seed=noise_seed*1664525u+1013904223u;
            s=static_cast<float>(noise_seed>>16)*(1.f/65536.f);
        }
        blur.noise_fade[0]=1.f-t; blur.noise_fade[1]=t;
    }
    // ==== pause submenus ==== the crossbar rows' screens (retail movies run by RetailScreen subclasses).
    // ==== Party Play setup ==== the Party Play row's screen (--menu-screen PartyPlay: Change Settings at a party's end): the setup page
    // again when a challenge was picked this process (its B: the map), else the map.
    bool open_screen(std::string_view row){
        if(row=="PartyPlay"&&party_setup_){
            party_setup_->prepare();
            if(party_setup_->chosen())return pause_fe->open_screen(assets::PauseFrontEnd::kPartySetupRow,true);
            return pause_fe->open_party_map();}
        return pause_fe->open_screen(row);}
    // test aid (HOST, --menu-input host=KEY): the Mods screen opened on the host page KEY (core:mods/custom-challenges.maker)
    bool open_host_screen(const std::string& key){if(!mods_)return false;mods_->open_on=key;if(pause_fe->open_screen("Mods"))return true;mods_->open_on.clear();return false;}
    assets::OptionsScreen* options_screen()const{return options_;} // HOST mod: the HUD colour check (verify-hud-colours)
    bool name_box_preview_shown()const{return name_box_preview_&&name_box_preview_->showing();} // ==== online name colour boxes ==== (tests)
    // 825C9F88: FE state 54 pushed OVER the editor (state 53), which stays open under it and is the current screen again when 54
    // pops (PopState, then the editor's SetMode(E+528)): no pause menu in between.
    bool open_quick_menu(){return quick_menu_&&(pause_fe->push_overlay("ObjectQuickMenu")||pause_fe->open_screen("ObjectQuickMenu"));}
    // ==== career chain ==== the park editor's quick menu while it is open: its submenu (0 main, 1 options, 2 colour, 3 branding, 4 style), else -1.
    int park_quick_menu_sub()const{return quick_menu_&&quick_menu_->is_open()?quick_menu_->submenu():-1;}
    // ==== skate.Park ==== set by the host each world load / once
    bool in_park_world=false;                                                                  // sub_82511168(world)
    const assets::AttribDatabase* park_db=nullptr;                                             // db.big + the DLC vaults (park_session::database)
    std::array<BYTE,2> pad_triggers{};                                                         // left / right trigger (0..255), set before frame()
    std::function<std::pair<std::string,std::string>(std::uint64_t)> park_world_lookup;       // template id -> (world stream, title id)
    // ==== custom maps ==== (research/CUSTOM_MAPS.md) the .blend maps the game found: {name, title, path}. skate.Park > New Park lists
    // them as the templates of one more lot, "Custom Maps"; choosing one asks the host to travel there (ParkRequest world_stream
    // "custom:", park_file = the .blend). By default: every .blend under maps\ (next to the game), by name.
    std::function<std::vector<std::array<std::string,3>>()> custom_maps=[]{
        std::vector<std::array<std::string,3>> out;
        for(const auto& blend:viewer::find_custom_maps(viewer::custom_maps_folder())){
            const std::string name=viewer::custom_map_name(blend); // (a Skater XL map: its whole file name)
            std::string title=name;std::replace(title.begin(),title.end(),'_',' ');
            out.push_back({name,title,blend.string()});}
        return out;};
    // Save Park's images: capture a frame and hand back (screenshot JPEG <= 153600 B, 160 x 90 thumbnail JPEG <= 15360 B).
    std::function<void(std::function<void(std::vector<std::uint8_t>,std::vector<std::uint8_t>)>)> park_capture;
    // A TU3 popup (title, description, options) on popup/sk8popup; chosen(index) runs after it closes. A popup queued from another
    // popup's choice (the park editor's store flow: 0xC0 YES -> 0x26 -> 0x83 / 0x2A, remaining.md 1.6) holds open_object_dropper back
    // until it closes. wait: B cancels a cancellable popup (cancelled() after it closes); elapsed() runs once after after_ms of frames
    // while it is the shown screen (the owner's update closing it, e.g. 826EEF80 replacing 0x26 by the sign-in's error popup).
    bool has_park_popup()const{return park_popup_!=nullptr;} // ==== world spawner ==== (without it show_park_popup answers the default at once)
    void show_park_popup(std::string description,std::vector<std::string> options,int default_option,std::function<void(int)> chosen,
                         std::string title="ID_COMMON_WARNING_TITLE",assets::PopupWait wait={}){
        ++park_popups_queued_;
        deferred_.push_back([this,description=std::move(description),options=std::move(options),default_option,chosen=std::move(chosen),title=std::move(title),wait=std::move(wait)]{
            --park_popups_queued_;
            if(!park_popup_){if(chosen)chosen(default_option);return;}
            park_popup_->title_id=title;park_popup_->description_id=description;park_popup_->options=options;park_popup_->default_option=default_option;
            park_popup_->cancelable=wait.cancelable;
            park_popup_->chosen=[this,chosen](int i){park_popup_elapsed_=nullptr;if(chosen)deferred_.push_back([chosen,i]{chosen(i);});};
            park_popup_->cancelled=[this,cancelled=wait.cancelled]{park_popup_elapsed_=nullptr;if(cancelled)deferred_.push_back(cancelled);};
            park_popup_wait_ms_=wait.after_ms;park_popup_elapsed_=wait.elapsed;
            // ==== skate.Park editor ==== over the TU3 editor (FE state 53 / 55, or its quick menu) the popup is an overlay: the
            // editor's movie stays under it and is the current screen again after the choice, with no pause menu in between (TU3:
            // StateManagerFrontEnd's popup list over the state, E+52 / S+52 = 1 until the callback). Elsewhere (Save Park, My Parks)
            // it replaces the screen as before. ==== Party Play ==== over the crossbar (a "#Party Play" row's confirmation) it is TU3's
            // popup over the crossbar state: the crossbar stays drawn under it and is current again after the choice.
            if(pause_fe->in_crossbar()&&pause_fe->push_crossbar_popup("ParkPopup")){}
            else if(!((park_editor_on_top()||park_editor_under_overlay())&&pause_fe->push_overlay("ParkPopup")))pause_fe->open_screen("ParkPopup");
            std::cout<<"PARK_POPUP "<<description<<(wait.cancelable?" (B cancels)":"")<<'\n';
        });
    }
    // ==== Party Play ==== a "#Party Play" crossbar row's confirmation (RECOVERED, research/PARTY_PLAY.md section 13): Exit Party Play
    // (row 48, 0x8261C5AC) opens WARNING / ID_QUIT_GAME_MESSAGE_NO_DATA_LOSS, Restart Challenge (row 6, 0x8261C0E4) popup 0x10C WARNING /
    // ID_OPTIONS_MENU_RETRY_CHALLENGE, both No / Yes over the crossbar. No (or B) closes the popup and the crossbar is back; Yes (option
    // 1) runs the row's action and then sub_8261AFA0 unpauses and pops the crossbar: here the front end closes, then `yes` runs.
    void confirm_crossbar_row(std::string description,std::function<void()> yes){
        show_park_popup(std::move(description),{"ID_COMMON_NO","ID_COMMON_YES"},0,[this,yes=std::move(yes)](int i){
            if(i!=1)return;
            if(pause_fe->active()&&!pause_fe->closed())pause_fe->toggle();
            if(yes)yes();},"ID_COMMON_WARNING_TITLE",assets::PopupWait{true});
    }
    // 0x8270A398 event 0: the duplicate-name check, then sub_82511FC0 (new file or overwrite) with TU3's popups.
    void save_park_checked(){
        const auto write=[this](std::optional<std::uint32_t> overwrite,std::vector<std::uint8_t> screenshot,std::vector<std::uint8_t> thumbnail){
            std::string error;
            const auto result=park_session::save(overwrite,std::move(screenshot),std::move(thumbnail),&error);
            if(result==park_session::SaveResult::full) // RequestSave(4) with 100 parks: [Skate.Reel browser, continue without saving]
                show_park_popup("ID_MEMCARD_MAX_SLOTS_REACHED_SKATEPARK",{"ID_SKATE_REEL_BROWSER","ID_COMMON_CONTINUE_NO_SAVE"},0,[this](int i){
                    if(i==0&&my_parks_){my_parks_->set_content(assets::CommonBrowserScreen::Content::parks);pause_fe->open_screen("CommonBrowser");}});
            else if(result==park_session::SaveResult::failed) // Sk8IFEMemcard::OnSaveFailed
                show_park_popup("ID_SAVE_FAILED_OPTIONS_DESC",{"ID_COMMON_CONTINUE_NO_SAVE"},0,{});
        };
        const auto save=[this,write](std::optional<std::uint32_t> overwrite){ // the save flow 0x827165C8: capture (state 1..2), then write
            if(!park_capture){write(overwrite,{},{});return;}
            park_capture([this,write,overwrite](std::vector<std::uint8_t> screenshot,std::vector<std::uint8_t> thumbnail){
                deferred_.push_back([write,overwrite,screenshot=std::move(screenshot),thumbnail=std::move(thumbnail)]()mutable{write(overwrite,std::move(screenshot),std::move(thumbnail));});});
        };
        const int idx=park_session::find_local_by_name(park_session::park.record.name);
        if(idx<0){save(std::nullopt);return;}
        const auto list=park_session::list_saved();
        const auto id=list[static_cast<std::size_t>(idx)].id;
        show_park_popup("ID_SKATEPARK_ALREADY_EXISTS",{"ID_COMMON_YES","ID_COMMON_NO"},0,[this,save,id](int i){ // callback 0x82709F60
            if(i!=0){pause_fe->open_screen("SavePark");return;}                                         // NO: the keyboard again
            show_park_popup("ID_MEMCARD_PROMPT_OVERWRITE_SKATEPARK",{"ID_COMMON_NO","ID_COMMON_YES"},0,[save,id](int j){ // OverwriteConfirmation 0x825237B8
                if(j==1)save(id);});
        });
    }
    std::string crossbar_mode()const{return !crossbar_model->mode().variants.empty()&&!offline_mode_.empty()?offline_mode_:crossbar_model->mode().key;} // carried to the next district's menu (==== online ==== never an online mode: the session sets that)
    std::string offline_mode_; // ==== online ==== the mode under an online one
    void set_challenge_active(bool active){crossbar_model->set_challenge_active(active);}
    // ==== Call Skater ==== the called skaters (recipes; a teammate is its characters_marquee name teammate_0N) shown as spawned;
    // the host reads skate_with_model().chosen / dismissed. The list is rebuilt each time the screen opens (build_call_skater_rows).
    assets::SpawnSkaterModel& skate_with_model(){return called_model_;}
    void set_called_skaters(const std::vector<std::string>& recipes){
        called_=recipes;
        if(skate_with)skate_with->called=static_cast<int>(recipes.size());
        for(auto& r:called_model_.rows)r.spawned=!r.header&&std::find(recipes.begin(),recipes.end(),r.recipe)!=recipes.end();}
    assets::SkateWithScreen* skate_with_screen()const{return skate_with.get();}
    bool front_end_closed()const{return pause_fe->closed();} // no FE state pushed (a screen may still be playing its outro)
    bool in_skate_with()const{return skate_with&&skate_with->is_open()&&pause_fe->current_screen()==skate_with.get();}
    // In the character-creator set (TU3: state 62 over StateCAC's picker sub-state): the screen with row `highlight` selected,
    // no crossbar under it; it closes the front end when A / X / B leave (skate_with_screen()->left()).
    bool open_skate_with_over_set(int highlight){
        if(!skate_with)return false;
        called_model_.highlight=highlight;keep_skate_with_highlight_=true;
        const bool opened=pause_fe->open_screen_over_set("SkateWith");
        keep_skate_with_highlight_=false;
        return opened;
    }
    // ==== skater setups ==== HOST (assets/skater_setups.hpp, research/SKATER_SETUPS.md): Edit Skaters > Swap Skater. The option
    // asks main.cpp to carry the window to the character-creator set (take_swap_enter); there the saved setups are listed in the
    // Free Play picker's movie (open_swap_skater_over_set), the highlighted one shown on the set, and main.cpp carries out the
    // screen's choices (swap_skater_screen()->take_action()) and leaves the set once it is left. The setups live next to the
    // profile save (`Skater Setups` beside SKATER.P), else in local\Skater Setups.
    bool take_swap_enter(){return std::exchange(swap_enter_request_,false);}
    assets::SpawnSkaterModel& swap_skater_model(){return swap_model_;}
    assets::SwapSkaterScreen* swap_skater_screen()const{return swap_skater_.get();}
    bool in_swap_skater()const{return swap_skater_&&swap_skater_->is_open()&&pause_fe->current_screen()==swap_skater_.get();}
    bool open_swap_skater_over_set(int highlight){
        if(!swap_skater_)return false;
        swap_model_.highlight=highlight;
        return pause_fe->open_screen_over_set("SwapSkater");
    }
    std::filesystem::path skater_setups_dir()const{
        const auto& save=profile_save();
        return save.path().empty()?std::filesystem::path("local")/"Skater Setups":save.path().parent_path()/"Skater Setups";
    }
    void build_swap_rows(assets::SpawnSkaterModel& m)const{
        const auto text16=[](std::string_view s){std::u16string out;for(char c:s)out.push_back(static_cast<char16_t>(static_cast<unsigned char>(c)));return out;};
        m.rows.clear();
        m.rows.push_back({"",u"You",true,false});
        m.rows.push_back({std::string(assets::SwapSkaterScreen::kCurrent),u"Current Skater",false,false});
        m.rows.push_back({"",u"Saved Skaters:",true,false});
        std::vector<std::string> problems;
        const auto setups=assets::SkaterSetups(skater_setups_dir()).list(&problems);
        for(const auto& p:problems)std::cout<<"SKATER_SETUPS not read: "<<p<<'\n';
        for(const auto& s:setups)m.rows.push_back({std::string(assets::SwapSkaterScreen::kSetupPrefix)+s.id,text16(s.name),false,false});
        if(setups.empty()){assets::SpawnSkaterModel::Row none;none.name=u"None saved yet";none.enabled=false;m.rows.push_back(std::move(none));}
        m.rows.push_back({"",u"Options:",true,false});
        m.rows.push_back({std::string(assets::SwapSkaterScreen::kSaveNew),u"Save Current Skater",false,false});
        if(m.highlight<0||static_cast<std::size_t>(m.highlight)>=m.rows.size()||m.rows[static_cast<std::size_t>(m.highlight)].header)m.highlight=1;
    }
    // The CAC slot of a teammate row (teammate_0N's characters_marquee 0xF31C8877 byte), -1 for a pro.
    int call_skater_slot(const std::string& recipe)const{const auto f=teammate_slots_.find(recipe);return f==teammate_slots_.end()?-1:f->second;}
    const std::vector<std::unique_ptr<assets::RetailScreen>>& submenus()const{return submenus_;}
    // ==== text entry ==== Every typed entry of the front end is a TextEntryPopup on popup/sk8popup over the screen that asked
    // (TU3 pushes the keyboard state 46): Extras' cheat code, Edit Skaters' team / teammate name, Save Park's name. typing() is
    // the one taking keys now (null: none); the host feeds it the window's key queue (TextEntryPopup::key). A new typed entry
    // goes in this list, not into its own key handling.
    assets::TextEntryPopup* typing()const{
        for(auto* entry:{cheat_entry_.get(),name_entry_.get(),save_park_.get(),swap_name_.get(),settings_entry_.get(),search_entry_.get(),mods_entry_.get(),cas_hex_entry_.get(),party_entry_.get(),demo_name_entry_.get(),replay_name_entry_.get()})if(entry&&entry->entering())return entry; // ==== skater setups ==== a setup's name; a settings row's text; ==== demo names ====
        return nullptr;}
    // Extras > Enter Cheat Code: the accepted text reaches extras_screen()->on_code.
    assets::ExtrasScreen* extras_screen()const{return extras_;}
    assets::TextEntryPopup* code_entry()const{return cheat_entry_.get();}
    assets::TeamManagementScreen* team_screen()const{return team_;}
    // ==== trick guide ==== (FE state 14, research/TRICK_GUIDE.md) Learn > Trick Guide opened over the world asks main.cpp to carry
    // the window to the trick guide stage (take_trick_guide_enter; the pause stack is popped first); there open_trick_guide runs the
    // screen alone, main.cpp plays its demo() on the stage, and trick_guide_closed reports the screen backing out (back to the map).
    bool trick_guide_scene=false; // main.cpp: this host runs on the trick guide stage
    bool trick_guide_stage=false; // main.cpp: the game data holds the stage (else the screen runs over the map, no demonstration)
    bool take_trick_guide_enter(){
        if(trick_guide_scene||!trick_guide_stage||!trick_guide_||!trick_guide_->is_open())return false;
        pause_fe->toggle(); // FE pop all: the stage opens the screen again on its own
        return true;
    }
    bool open_trick_guide(){
        // a reused host's prepare_mode reopens the crossbar while the screen's close outro still plays (active()): pop it first
        if(pause_fe->active()&&!pause_fe->current_screen())pause_fe->toggle();
        trick_guide_was_open_=pause_fe->open_screen_alone("TrickGuide");return trick_guide_was_open_;}
    bool trick_guide_closed(){
        if(!trick_guide_scene||!trick_guide_||!trick_guide_was_open_||trick_guide_->is_open())return false;
        trick_guide_was_open_=false; // the screen popped to the crossbar (FadeComplete 0x82618EF0 PopState): the map keeps it up
        keep_crossbar_=pause_fe->in_crossbar(); // (Start popped the whole stack: the map opens the crossbar afresh)
        return true;
    }
    const assets::TrickGuideScreen* trick_guide()const{return trick_guide_;}
    assets::PlayerListScreen* player_list_screen()const{return player_list_;} // ==== online ==== (the host wires its players and takes its actions)
    assets::TextEntryPopup* text_entry()const{return save_park_.get();} // Save Park's name
    // ==== online chat ==== (PC addition, as the Skate 2 Rust port's: T opens the chat, Enter sends the line.) ==== chat box ====
    // (chat_box.hpp; user 2026-12-16: CS:GO's chat, at the top left) The box over the RUNNING game: not a pause state (the pause
    // stack is not touched, active() stays false, the HUD stays up), so main.cpp feeds it the keyboard alone (chat_input: Enter /
    // Esc) and the pad keeps playing. A pause state opening takes it down. chat_accepted gets the line as typed.
    std::function<void(const std::string&)> chat_accepted;
    ChatBox& chat_box(){return chat_;}
    // ==== menu search ==== (HOST, PC addition; the user, 2026-11-25: "a key you press then it brings up the input thing lets you
    // type, and then a key to clear the search too"). main.cpp: Tab over a list screen that can be searched (assets::MenuSearch:
    // the Challenge Map) opens the same keyboard stand-in as the cheat code's, titled "Search", with the words in force; Enter
    // filters the screen's rows by what was typed, Esc leaves them as they were. Backspace (no entry up) clears the search.
    assets::MenuSearch* menu_search()const{
        if(!pause_fe->active())return nullptr;
        if(pause_fe->in_challenge_map()&&challenge_map&&challenge_map->ready())return challenge_map.get();
        auto* screen=dynamic_cast<assets::MenuSearch*>(const_cast<assets::FeScreen*>(pause_fe->current_screen()));
        return screen&&screen->searchable()?screen:nullptr;} // (Edit Skater: on its item lists only)
    bool searching()const{return search_entry_&&search_entry_->is_open();}
    bool open_search(){
        if(random_picker_.open){ // ==== Custom Selection ==== the card's search bar: the same entry over the card (accepted below)
            if(!search_entry_||search_entry_->is_open()||typing())return false;
            search_target_=nullptr;set_search_entry(false);
            search_entry_->initial_text=[words=random_picker_.search]{return words;};
            search_entry_->open();std::cout<<"RANDOM_PICKER search open\n";return true;}
        auto* target=menu_search();
        if(!target||!search_entry_||search_entry_->is_open()||typing())return false;
        search_target_=target;set_search_entry(false);
        search_entry_->initial_text=[words=target->search()]{return words;};
        search_entry_->open();
        std::cout<<"MENU_SEARCH open"<<(target->search().empty()?std::string():" (\""+target->search()+"\")")<<'\n';
        return true;}
    // ==== lobby codes ==== Join By Code (the Online Challenge Map's Sessions tab): the same entry over the map, six digits. The
    // keyboard types them; the pad (no keyboard needed): up / down change the last digit, right adds one, left takes it away.
    // A joins once there are six (the map row "online:code:<digits>"), B goes back to the list.
    bool open_lobby_code(){
        if(!search_entry_||search_entry_->is_open()||typing()||!in_challenge_map())return false;
        search_target_=nullptr;set_search_entry(true);search_entry_->initial_text=nullptr;search_entry_->open();
        std::cout<<"ONLINE lobby code entry open\n";return true;}
    // ==== default name ==== (online_play.hpp sign_in) the player's name online, asked for over the pause menu (opened when it is not
    // up) before the first sign-in as "Skater". The keyboard types it; the pad as the lobby code's: up / down change the last
    // character, right adds one, left takes it away. A gives the text to `take`: false keeps the entry up. B closes it.
    bool open_online_name(std::function<bool(const std::string&)> take){
        if(!search_entry_||search_entry_->is_open()||typing())return false;
        if(!pause_fe->active())pause_fe->toggle();
        if(!pause_fe->active())return false;
        search_target_=nullptr;set_search_entry(false);take_name_=std::move(take);
        search_entry_->title_id="#Pick a name other than Skater (type or D-pad)";search_entry_->max_length=assets::TeamManagementScreen::kMaxName;
        search_entry_->valid_characters="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_'"; // (the pad's order)
        search_entry_->initial_text=nullptr;search_entry_->open();
        std::cout<<"ONLINE name entry open\n";return true;}
    void set_search_entry(bool code){
        search_is_code_=code;search_is_preset_=search_is_pack_=false;take_name_=nullptr;
        search_entry_->title_id=code?"#Lobby Code":"#Search";search_entry_->max_length=code?6:64;
        search_entry_->valid_characters.clear();
        for(char c=code?'0':0x20;c<(code?'9'+1:0x7f);++c)search_entry_->valid_characters+=c;}
    void search_input(assets::FeInput key){
        using K=assets::FeInput;using T=assets::TextKey;
        if(search_is_code_&&key!=K::back){
            const std::string digits=search_entry_->edit().text();
            if(key==K::select&&digits.size()!=6)return;
            if(key!=K::select){
                if(key!=K::up&&key!=K::down&&key!=K::left&&key!=K::right)return;
                search_entry_->key({T::Kind::end}); // the last digit, wherever the keyboard left the caret
                if(key==K::left)search_entry_->key({T::Kind::backspace});
                else if(digits.empty())search_entry_->type(key==K::down?'9':'1'); // a code does not start with 0
                else if(key==K::right)search_entry_->type('0');
                else{search_entry_->key({T::Kind::backspace});
                    char c=digits.back();const char low=digits.size()==1?'1':'0';
                    c=key==K::up?(c>='9'?low:static_cast<char>(c+1)):(c<=low?'9':static_cast<char>(c-1));
                    search_entry_->type(c);}
                return;}
        }
        if(take_name_&&key!=K::back){ // ==== default name ====
            const std::string name=search_entry_->edit().text();const std::string& set=search_entry_->valid_characters;
            if(key==K::select){if(!search_entry_->ready()||!take_name_(name))return;}
            else{
                const bool turn=key==K::up||key==K::down;
                if(!turn&&key!=K::left&&key!=K::right)return;
                search_entry_->key({T::Kind::end}); // the last character, wherever the keyboard left the caret
                if(key==K::left||(turn&&!name.empty()))search_entry_->key({T::Kind::backspace});
                if(turn&&!name.empty())search_entry_->type(set[(set.find(name.back())+(key==K::up?1:set.size()-1))%set.size()]);
                else if(key!=K::left)search_entry_->type(name.empty()?'A':'a');
                return;}
        }
        if((key==K::select||key==K::back)&&search_entry_->input(key))search_entry_->close();}
    bool clear_search(){
        if(random_picker_.open){ // ==== Custom Selection ==== Backspace: the card's whole list again
            if(searching()||random_picker_.search.empty())return false;
            random_picker_.search.clear();random_picker_.cursor=random_picker_.scroll=0;queue_fe_sound(0x394015B6u);std::cout<<"RANDOM_PICKER search cleared\n";return true;}
        auto* target=menu_search();
        if(!target||searching()||target->search().empty())return false;
        target->set_search({});queue_fe_sound(0x394015B6u);std::cout<<"MENU_SEARCH cleared\n";return true;}
    bool open_chat(){if(chat_.is_open()||pause_fe->active())return false;chat_.send=chat_accepted;chat_.open();return true;}
    bool chat_typing()const{return chat_.is_open();}
    void chat_input(assets::FeInput in){if(in==assets::FeInput::select)chat_.accept();else if(in==assets::FeInput::back)chat_.close();}
    void close_chat(){chat_.close();}
    // ==== demo names ==== (user, 2026-12-09: "after a demo is saved allow the user popup the text input thing to type where it has the
    // default text that a demo gets set too and allow the user to change it ... with a title saying "Rename Demo"") the same keyboard
    // stand-in over the running game as the chat (not a pause state: main.cpp feeds it the keyboard, Enter accepts, Esc keeps the
    // name), opened with the saved demo's name; `done` gets the text as typed. A pause state opening takes it down (the name stays).
    bool open_demo_name(const std::string& name,std::function<void(const std::string&)> done){
        if(!demo_name_entry_||demo_name_entry_->is_open()||pause_fe->active())return false;
        demo_name_entry_->max_length=std::max<std::size_t>(64,name.size());
        demo_name_entry_->initial_text=[name]{return name;};
        demo_name_entry_->accepted=std::move(done);
        demo_name_entry_->open();return true;}
    bool demo_name_typing()const{return demo_name_entry_&&demo_name_entry_->entering();}
    void demo_name_input(assets::FeInput in){if(demo_name_typing()&&demo_name_entry_->input(in))demo_name_entry_->close();}
    void close_demo_name(){if(demo_name_typing()){demo_name_entry_->cancel();demo_name_entry_->close();}}
    // ==== replay names ==== Name Replay over the replay editor (main.cpp gives it Enter / Esc; the pad's A / B: EditorScreen::pad)
    bool replay_naming()const{return replay_name_entry_&&replay_name_entry_->entering();}
    void replay_name_input(assets::FeInput in){if(replay_naming()&&replay_name_entry_->input(in))replay_name_entry_->close();}
    // Edit Skaters: the UI slot of the player card's portrait (kPortraitWidth x kPortraitHeight RGBA), filled by the host.
    static constexpr std::uint32_t kPortraitWidth=128,kPortraitHeight=256;
    std::optional<std::uint32_t> portrait_slot()const{return portrait_slot_;}
    // ==== story movies ==== the movie picture's texture slot and the full-screen overlay that shows it over everything
    // (black, then the picture fitted to the screen by its aspect; HOST stand-in for FrontEndState_MoviePlayer, FE state 24)
    static constexpr std::uint32_t kMovieWidth=1280,kMovieHeight=720;
    std::optional<std::uint32_t> movie_slot()const{return movie_slot_;}
    void set_movie_overlay(bool on,float movie_aspect=16.f/9.f,float screen_aspect=16.f/9.f){movie_overlay_=on;movie_aspect_=movie_aspect;movie_screen_aspect_=screen_aspect;}
    bool movie_overlay()const{return movie_overlay_;}
    // ==== cutscenes ==== while an in-engine cutscene plays the HUD is not drawn (TU3: the Scene takes the HUD; the menus still are)
    void set_cutscene(bool on){cutscene_=on;}
    // ==== cutscenes ==== the black screen fade (TU3 ColorFadeTransitionEffect: a full-screen colour + alpha), 0 = none. Under a story movie.
    // `white`: TU3's BLOOM_TO_WHITE transition (RunReplayNIS 0x8285ECE4 BeginTransition 6 -> presentation 0x82795428: the replay /
    // photo scenes) as a white quad (HOST: TU3 ramps the post-FX bloom); otherwise BLACK_FADE.
    void set_screen_fade(float alpha,bool white=false){screen_fade_=alpha<0.f?0.f:alpha>1.f?1.f:alpha;screen_fade_white_=white;}
    bool cutscene()const{return cutscene_;}
    std::optional<std::uint32_t> photo_backdrop_slot()const{return photo_backdrop_slot_;} // ==== skater photo ==== same size
    // ==== pause submenus ==== the profile settings block (Game Settings, Music Player, On Screen Help); main.cpp carries it
    // across reloads and applies Play Mode as --physics-mode.
    assets::GameSettings& game_settings(){return settings_;}
    // ==== skate.Park ==== ParkSetup's A: the park world (WorldStream, e.g. DIST_StartPark) and template the host travels to.
    struct ParkRequest{std::string world_stream,template_name,park_file,spawn;}; // spawn: "x,y,z" (Tutorial), else the park's own
    // ==== skate.Park editor ==== LB + B in a park; the host places / deletes (park_edit()) and reloads once it closes with changes.
    // ==== Create-A-Skater ==== (FE state 15, assets/create_skater.hpp). Edit Skaters > Edit Skater asks main.cpp to carry the
    // window to the character-creator set (take_cas_enter); there open_cas runs the screen, cas_analog feeds OnUpdate's held
    // inputs, the session (process lifetime, so it survives the set's reloads) says what to build and show, and take_cas_exit
    // reports the confirmed Finish (the record is saved).
    // ==== DLC ==== its part database is the game's own with the installed DLC packs (assets::cas_sources(), opened at the first
    // ensure_loaded; main.cpp's --dlc-dir / SKATE3_DLC_DIR / the folders cas_sources.hpp lists); without one Edit Skater does not
    // open. Its Attrib collections come from the game's db.big (assets::find_cas_game_file).
    static assets::CasSession& cas_session(){static assets::CasSession s=[]{assets::CasSession c;c.open_sources=[]{return assets::cas_sources();};return c;}();return s;}
    // ==== saves ==== the player's profile, one real SKATER.P (assets/profile_save.hpp); main.cpp opens it once (--profile-dir)
    static assets::ProfileSave& profile_save(){static assets::ProfileSave s;return s;}
    bool take_cas_enter(){return std::exchange(cas_enter_request_,false);}
    void request_cas_enter(){cas_enter_request_=true;} // ==== career story ==== the New Teammate screen's Customize Teammate
    bool take_cas_exit(){return std::exchange(cas_exit_request_,false);}
    // Edit Skater runs as its own FE state (FrontEndState_CaC): no crossbar opens or plays its leave under it (that showed through
    // the createskater intro whenever the set loaded)
    bool open_cas(bool resume){if(!create_skater_)return false;create_skater_->resume=resume;return pause_fe->open_screen_alone("CreateSkater");}
    bool cas_open()const{return create_skater_&&create_skater_->is_open();}
    assets::CreateSkaterScreen* create_skater(){return create_skater_.get();}
    void cas_analog(float left_x,float dpad_x,float left_trigger,float right_trigger,float left_y=0.f,float right_x=0.f,float right_y=0.f,float shoulders=0.f){
        if(cas_open())create_skater_->analog(left_x,dpad_x,left_trigger,right_trigger,left_y,right_x,right_y,shoulders);}
    // ==== hex colours ==== (HOST) the mouse for Edit Skater's colour sliders, once per frame before cas_analog (clip space over
    // the window: x right, y down, -1..1)
    void cas_pointer(float clip_x,float clip_y,bool down){if(cas_open())create_skater_->pointer(clip_x,clip_y,down);}
    // cXenonPadDevice::MapStateToButtons 0x8296D5F8: a stick's radial dead zone (0.25, the rest rescaled to 0..1), as every
    // FE stick read sees it.
    static std::array<float,2> fe_stick(SHORT x,SHORT y){
        const float fx=static_cast<float>(x)/32768.f,fy=static_cast<float>(y)/32768.f,m=std::sqrt(fx*fx+fy*fy);
        const float s=m<.001f?0.f:std::clamp((m-.25f)*1.4285715f,0.f,1.f)/m;
        return {fx*s,fy*s};
    }
    void set_left_stick(SHORT x,SHORT y){left_stick_=fe_stick(x,y);}
    bool open_object_dropper(){
        if(object_dropper_&&park_popups_queued_>0){std::cout<<"FE ObjectDropper held: a queued popup opens first\n";return true;} // reopened after its choice
        return object_dropper_&&pause_fe->open_screen("ObjectDropper");}
    bool object_dropper_open()const{return object_dropper_&&object_dropper_->is_open();}
    // ==== skate.Park editor ==== where the TU3 editor (FE state 53, or 55 in the open world) is on the FE stack: its movie is
    // the current screen, or it is under its quick menu (state 54) / a popup. While it is on the stack every key is the stack's:
    // Start reaches only the editor's ReceiveInput (825C8D38: free cam leaves to the pause menu, the other modes ignore it); the
    // quick menu (825CFEE8) handles no Start and a popup takes the input alone. So the pause menu never opens over the editor.
    bool park_editor_on_top()const{return object_dropper_&&park_edit_.sim&&pause_fe->current_screen()==object_dropper_.get();}
    bool park_editor_under_overlay()const{return object_dropper_&&park_edit_.sim&&pause_fe->overlay_base()==object_dropper_.get();}
    // 825CB440(toPause = 0), the editor's B: state 53 pops back to the game (Flow message 119), no pause menu. Called while the
    // editor handles that key; its screen then closes without the crossbar.
    void park_editor_leave_to_world(){pause_fe->pop_to_world();}
    assets::ParkEditModel& park_edit(){return park_edit_;}
    // ==== object dropper ==== (research/OBJECT_DROPPER.md) the open-world catalogue straight from retail data when no exported
    // park_catalog.txt filled it: super / sub categories = db.big fe_park_categories (super flag Hash_24F106C93466A143, label
    // Hash_551FA5F0841F22A9, icon, sort Hash_EBF090FD5D04A1C6, as tools/menus/export_menu_data.py reads them), items = the
    // parkassets.big dynamic recipe's <comp n=sub><mod>, asset "dmo:<mod name>". Only supers with items are kept (open world: the
    // DMO family). Returns the item count.
    // ==== skate.Park editor ==== the park worlds' catalogue at run time (replaces private/menu/park_catalog.txt): the same
    // fe_park_categories tree, items = every visible <mod> of the newest static and dynamic recipes (recipe order, <comp n> = sub,
    // IsHidden skipped), asset = the model's arena id ("0x..."), as the exporter wrote it. Returns the item count.
    // ==== skate.Park editor ==== the catalogue build's row filter (82880708 / 828803D8: park_editor::catalogue_row_hidden; "" = listed),
    // set by the host before set_park_catalog / set_dropper_catalog. Unset = every row.
    std::function<std::string(const assets::DropperCatalogItem&)> catalogue_row_hidden;
    // 828803D8 ends each component with eastl::sort(82894A70) by 8287FAA0 = StringNoCaseCompare(row ModelName (slot 11), ..) < 0, so a
    // sub-category lists its items by model name, case-insensitive (RECOVERED). The categories sort by EBF090FD5D04A1C6 (8287FD60,
    // signed a < b) and a component reaches the sub-category whose E110094B3121CE36 text equals its name, case-insensitive (828800C8).
    // 8287FD60 (RECOVERED, remaining.md 1.5): eastl::quick_sort's comparator over fe_park_categories collection keys, run twice in each
    // build 82880708: the supers (24F106C93466A143 set, in AttribSysUtils::GetCollections order) at 0x82880A60, then per super its
    // children (parent key low word == the super's) at 0x82880BA0; the key's Int32 (0 when absent) compared signed. quick_sort is not
    // stable, but every sibling list of the user's data has distinct keys (10 / 20 / 30; 100 .. 700), so this stable sort gives TU3's order.
    static void sort_catalogue_items(std::vector<assets::ParkEditModel::Item>& items){
        const auto lower=[](unsigned char c){return static_cast<unsigned char>(std::tolower(c));};
        std::stable_sort(items.begin(),items.end(),[&](const auto& a,const auto& b){
            return std::lexicographical_compare(a.name.begin(),a.name.end(),b.name.begin(),b.name.end(),[&](char x,char y){return lower(static_cast<unsigned char>(x))<lower(static_cast<unsigned char>(y));});});
    }
    // `force`: build it again (a challenge's SetCatalogFilter changed the rows; ==== career story ====)
    std::size_t set_park_catalog(const std::vector<assets::DropperCatalogItem>& recipes,bool force=false){
        if(catalog_is_park_&&!park_edit_.supers.empty()&&!force)return 0;
        park_edit_.supers.clear();park_edit_.catalog.clear();park_edit_.super_index=park_edit_.sub_index=park_edit_.item_index=0;catalog_is_park_=true;
        const auto* db_=park_db?park_db:sound_db.get();
        if(!db_)return 0;
        struct Row{std::string name,label,icon,component;std::uint64_t key{},parent{};bool super{};int sort{};};
        std::vector<Row> rows;
        const auto cls=assets::attrib_hash64("fe_park_categories");
        const auto text=[&](const assets::AttribCollection& c,std::uint64_t f){const auto r=db_->resolve_field(c,f);return r&&r->value?r->value->text():std::string();};
        const auto lowered=[](std::string s){for(auto& ch:s)ch=static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));return s;};
        std::map<std::string,std::size_t> hidden_why;std::size_t hidden=0;
        for(const auto& c:db_->collections()){
            if(c.class_key!=cls)continue;
            Row r;r.key=c.key;r.parent=c.parent;r.name=db_->name(c.key);r.component=lowered(text(c,0xE110094B3121CE36ull));
            r.label=text(c,0x551FA5F0841F22A9ull);r.icon=text(c,assets::attrib_hash64("icon"));
            if(const auto f=db_->resolve_field(c,0x24F106C93466A143ull);f&&f->value)for(const auto b:f->value->raw)r.super|=b!=0;
            if(const auto f=db_->resolve_field(c,0xEBF090FD5D04A1C6ull);f&&f->value&&f->value->raw.size()>=4)r.sort=f->value->as_int32();
            rows.push_back(std::move(r));
        }
        std::stable_sort(rows.begin(),rows.end(),[](const Row& a,const Row& b){return a.sort<b.sort;});
        std::size_t total=0;
        for(const auto& sr:rows){
            if(!sr.super)continue;
            assets::ParkEditModel::Super super{sr.name,sr.label,sr.icon,{}};
            for(const auto& cr:rows){
                if(cr.parent!=sr.key)continue;
                assets::ParkEditModel::Sub sub{cr.name,cr.label,cr.icon,{}};
                for(const auto& item:recipes){
                    if(cr.component.empty()||lowered(item.category)!=cr.component||!item.arena_id)continue;
                    if(lowered(item.category)=="spawner")continue; // 82880708: the "Spawner" group is never listed (its first row -> Cm+208)
                    if(catalogue_row_hidden)if(const auto why=catalogue_row_hidden(item);!why.empty()){++hidden;++hidden_why[why.substr(0,why.find(" ("))];continue;}
                    if(item.hidden==1)++hidden_why["IsHidden set, listed (828803D8 does not read it)"]; // the port used to skip these
                    char asset[24];std::snprintf(asset,sizeof asset,"0x%016llx",static_cast<unsigned long long>(item.arena_id));
                    sub.items.push_back({item.name,asset,item.unlock});
                }
                sort_catalogue_items(sub.items);
                total+=sub.items.size();
                if(!sub.items.empty())super.subs.push_back(std::move(sub));
            }
            if(!super.subs.empty())park_edit_.catalog.push_back(std::move(super));
        }
        // the catalogue manager's filters (ctor 0x8287FB38: the first visual type, size 1), then the filtered lists the movie reads
        park_edit_.visual_types=park_session::visual_types(*db_);park_edit_.style_index=0;park_edit_.size_filter=1;park_edit_.refilter();
        std::size_t shown=0;for(const auto& s:park_edit_.supers)for(const auto& b:s.subs)shown+=b.items.size();
        {std::cout<<"PARK_EDITOR catalogue map:";for(std::size_t i=0;i<park_edit_.supers.size();++i){std::cout<<" ["<<i<<' '<<park_edit_.supers[i].name<<':';
            for(std::size_t j=0;j<park_edit_.supers[i].subs.size();++j)std::cout<<' '<<j<<'='<<park_edit_.supers[i].subs[j].name<<'('<<park_edit_.supers[i].subs[j].items.size()<<')';std::cout<<']';}
         std::cout<<'\n';}
        std::cout<<"PARK_EDITOR catalogue: "<<park_edit_.supers.size()<<" super categories, "<<total<<" items from db.big fe_park_categories + the recipes, "<<shown
                 <<" shown ("<<park_edit_.visual_types.size()<<" visual types, style "<<(park_edit_.visual_types.empty()?std::string("-"):park_edit_.visual_types.front().style)<<", size 1); "
                 <<hidden<<" rows hidden by 828803D8";
        for(const auto& [why,n]:hidden_why)std::cout<<", "<<why<<' '<<n;
        std::cout<<'\n';
        return total;
    }
    // with_locked (FE state 55 over the GodHand): the items with a cap.Unlock tag are listed too, with it (GetItemsUnlocked / the
    // locked-item popups answer from the unlocks); the HOST spawner keeps leaving them out.
    std::size_t set_dropper_catalog(const std::vector<assets::DropperCatalogItem>& items,bool with_locked=false){
        if(catalog_is_park_){park_edit_.supers.clear();catalog_is_park_=false;}
        if(!park_edit_.supers.empty()||!sound_db)return 0;
        // ==== bug-scan ==== a rebuilt list starts at its first entry (as set_park_catalog): indices left from the park
        // catalogue indexed past the dropper's smaller lists in the key handlers
        park_edit_.super_index=park_edit_.sub_index=park_edit_.item_index=0;
        struct Row{std::string name,label,icon,component;std::uint64_t key{},parent{};bool super{};int sort{};};
        std::vector<Row> rows;
        const auto cls=assets::attrib_hash64("fe_park_categories");
        const auto text=[&](const assets::AttribCollection& c,std::uint64_t f){const auto r=sound_db->resolve_field(c,f);return r&&r->value?r->value->text():std::string();};
        const auto lowered=[](std::string s){for(auto& ch:s)ch=static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));return s;};
        std::map<std::string,std::size_t> hidden_why;std::size_t hidden=0;
        for(const auto& c:sound_db->collections()){
            if(c.class_key!=cls)continue;
            Row r;r.key=c.key;r.parent=c.parent;r.name=sound_db->name(c.key);r.component=lowered(text(c,0xE110094B3121CE36ull)); // 828800C8
            r.label=text(c,0x551FA5F0841F22A9ull);r.icon=text(c,assets::attrib_hash64("icon"));
            if(const auto f=sound_db->resolve_field(c,0x24F106C93466A143ull);f&&f->value)for(const auto b:f->value->raw)r.super|=b!=0;
            if(const auto f=sound_db->resolve_field(c,0xEBF090FD5D04A1C6ull);f&&f->value&&f->value->raw.size()>=4)r.sort=f->value->as_int32();
            rows.push_back(std::move(r));
        }
        std::stable_sort(rows.begin(),rows.end(),[](const Row& a,const Row& b){return a.sort<b.sort;});
        std::size_t total=0;
        for(const auto& sr:rows){
            if(!sr.super)continue;
            assets::ParkEditModel::Super super{sr.name,sr.label,sr.icon,{}};
            for(const auto& cr:rows){
                if(cr.parent!=sr.key)continue;
                assets::ParkEditModel::Sub sub{cr.name,cr.label,cr.icon,{}};
                for(const auto& item:items){
                    if(cr.component.empty()||lowered(item.category)!=cr.component||!(with_locked||item.unlock.empty()))continue;
                    if(catalogue_row_hidden)if(const auto why=catalogue_row_hidden(item);!why.empty()){++hidden;++hidden_why[why.substr(0,why.find(" ("))];continue;}
                    sub.items.push_back({item.name,"dmo:"+item.name,item.unlock});}
                sort_catalogue_items(sub.items); // 82894A70 / 8287FAA0
                total+=sub.items.size();
                if(!sub.items.empty())super.subs.push_back(std::move(sub));
            }
            for(const auto& sub:super.subs){std::cout<<"DROPPER menu sub "<<sub.name<<" '"<<sub.label<<"' "<<sub.items.size()<<" items:";for(const auto& it:sub.items)std::cout<<' '<<it.name;std::cout<<std::endl;}
            if(!super.subs.empty())park_edit_.supers.push_back(std::move(super));
        }
        std::cout<<"DROPPER menu catalogue: "<<park_edit_.supers.size()<<" super categories, "<<total<<" items (fe_park_categories "<<rows.size()<<" rows), "
                 <<hidden<<" rows hidden by 828803D8";
        for(const auto& [why,n]:hidden_why)std::cout<<", "<<why<<' '<<n;
        std::cout<<'\n';
        return total;
    }
    bool park_edit_finished(){
        const bool open=object_dropper_open(),closed=dropper_was_open_&&!open;dropper_was_open_=open;
        if(!closed||(!park_edit_.placed&&!park_edit_.deleted))return false;
        park_edit_.placed=park_edit_.deleted=0;return true;
    }
    // ==== Party Play ==== A on Start (the setup page): the challenge whose district and start the host travels to (the pause stack closes).
    std::optional<assets::PartyPlaySetupScreen::Location> take_party_play_request(){
        if(party_play_request_&&pause_fe->active())pause_fe->toggle(); // (the Challenge Editor's Test asks with the menu closed)
        return std::exchange(party_play_request_,std::nullopt);}
    const std::vector<std::string>& party_play_recipes()const{return party_play_recipes_;} // each player's pro (the request's)
    void reload_party_locations(){if(party_setup_)party_setup_->reload_locations();} // ==== challenge maker ==== a saved / deleted challenge
    // ==== challenge editor ==== Test (user, 2026-12-20: "it will load you in with your PP settings"): that location with the
    // Party Play page's picks, as A on its Start row. False without Party Play (no "play" pack).
    bool test_party_play(assets::PartyPlaySetupScreen::Location at){
        if(!party_setup_||!party_setup_->start)return false;
        party_setup_->start(party_setup_->start_at(std::move(at)));return true;}
    // The party's locations per event, from the game data (the deck viewer's challenge database and missions.big locators).
    std::function<std::array<std::vector<assets::PartyPlaySetupScreen::Location>,4>()> party_play_locations;
    // ==== Party Play setup ==== a Party Play row's details on the map (main.cpp, from MissionHost::party_place): the challenge's
    // description and the map cursor's offset (San Van's districts only: another world's spot is not on that map). Unset: none.
    struct PartyMapPlace{std::string description;std::optional<std::array<float,2>> map_offset;};
    std::function<PartyMapPlace(const assets::PartyPlaySetupScreen::Location&)> party_map_place;
    // The Challenge Map's model with Party Play's listings (PauseFrontEnd::party_map_opening), laid out as the Online Challenge
    // Map's Versus tab (MissionHost::populate_online_map; user 2026-12-05: "just have it as a versus tab and its organised like retail
    // skate 3 online challenge map exactly ... people have muscle memory for these things"):
    //   Versus: header Versus: Unranked, then a row a type in retail's order, each "(count)": Spot Battle, Hall Of Meat Battle,
    //   S.K.A.T.E., 1-Up (online_competitive_spotbattle 5, _hombattle 6, _skate 11, _1up 12; labels ID_MAP_FILTER_CHALLENGETYPES_*,
    //   helpers ID_MAP_HELPER_OL_COMP_*). A type's list: retail's headings, each sorted by title (a title starting with a digit
    //   last): Spot Battles / Session Spots (CumulativeScoring), Hall of Meat, S.K.A.T.E., 1-Up (the DLC worlds' challenges with the
    //   rest, as retail lists them), then New San Van (Skate 2's own games) and San Van (Skate 1's Spot Battles).
    //   Since 2026-12-09 (user: "dont have a seperate tab for custom maps") a custom map's boxes are parts of their type's list too,
    //   under the map's title ("<map> Session Spots" for its Session Spots), and with two games or more each list opens with a Game
    //   row ("party:filter", take_party_pick) that lists one game's places (party_game_filter_), as the Online Challenge Map's.
    // Party Play has no matchmaking: the Quick Match rows (and Versus: Ranked) are not listed. A row is "party:<event>:<index>"
    // (the setup page's lists); its details panel has one choice, Set Up Party. The career map fills its listings again after it
    // (take_party_listed, main.cpp's map_opening); the online one always does. It opens in the last pick's list on its row
    // (ChallengeMapModel::open_child; B there goes up to the type rows). HOST: TU3's Party Play has no map.
    bool fill_party_map(){
        if(!party_setup_)return false;
        const auto& lists=party_setup_->locations();
        if(std::all_of(lists.begin(),lists.end(),[](const auto& l){return l.empty();})){std::cout<<"PARTY_PLAY no challenges for the map\n";return false;}
        auto& model=challenge_map_model;
        party_listed_=true;
        using Item=assets::ChallengeMapModel::Item;
        using Listing=assets::ChallengeMapModel::Listing;
        const auto u16=[](const std::string& value){ // UTF-8 -> the model's UTF-16
            const int n=MultiByteToWideChar(CP_UTF8,0,value.data(),static_cast<int>(value.size()),nullptr,0);
            std::wstring out(static_cast<std::size_t>(std::max(n,0)),L'\0');
            if(n>0)MultiByteToWideChar(CP_UTF8,0,value.data(),static_cast<int>(value.size()),out.data(),n);
            return std::u16string(out.begin(),out.end());};
        const auto header=[&](const std::string& label){Item row;row.text=u16(label);row.header=true;row.selectable=false;row.can_travel=false;return row;};
        // retail sorts a heading's rows by title, case aside, a title that starts with a digit after the lettered ones (as
        // populate_online_map); the key is the shown text
        struct Row{std::string key;Item item;};
        const auto sort_key=[&](const std::string& title){
            std::string v=title.starts_with('#')?title.substr(1):localize_utf8(title);
            for(auto& c:v)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return (!v.empty()&&v[0]>='0'&&v[0]<='9'?"\x7f":"")+v;};
        const auto row_of=[&](int e,std::size_t i){
            const auto& at=lists[static_cast<std::size_t>(e)][i];
            const auto place=party_map_place?party_map_place(at):default_party_place(at);
            const std::string title=at.title.empty()?"#"+at.challenge:at.title;
            Item row;row.mission_id="party:"+std::to_string(e)+":"+std::to_string(i);row.text=u16(title);row.description=u16(place.description);
            row.map_offset=place.map_offset;row.can_sign_up=false;row.options={"#Set Up Party"};
            return Row{sort_key(title),std::move(row)};};
        const auto part=[&](Item& category,const std::string& title,std::vector<Row> rows){ // a heading and its rows, by title
            if(rows.empty())return;
            std::stable_sort(rows.begin(),rows.end(),[](const Row& a,const Row& b){return a.key<b.key;});
            category.children.push_back(header(title));
            category.listed+=static_cast<int>(rows.size());
            for(auto& r:rows)category.children.push_back(std::move(r.item));};
        enum class Kind{game,skate2,skate1,custom,pack};
        // ==== custom challenges ==== a challenge pack's game (challenge_packs.hpp: "cc_" ids): under its pack's group, in any world
        const auto skate2_world=[](const std::string& world){return world=="SanVanelona"||assets::find_skate2_dlc_world(world)!=nullptr;};
        const auto kind_of=[&](const assets::PartyPlaySetupScreen::Location& at){
            return at.challenge.starts_with("cc_")?Kind::pack:at.world.starts_with("custom:")?Kind::custom:skate2_world(at.world)?Kind::skate2 // ==== skate 2 dlc ====
                :at.world=="SanVanelonaSkate1"?Kind::skate1:Kind::game;};
        // Versus: Unranked's types in retail's order: the setup's event, the row's label and helper, the type's own heading
        struct Type{int event;std::string_view label,helper,heading;};
        static constexpr std::array<Type,4> types{{
            {0,"ID_MAP_FILTER_CHALLENGETYPES_SPOTBATTLE","ID_MAP_HELPER_OL_COMP_SPOTBATTLE","ID_PATH_NAME_SPOT_BATTLE"},
            {2,"ID_MAP_FILTER_CHALLENGETYPES_HOMBATTLE","ID_MAP_HELPER_OL_COMP_HOMBATTLE","ID_PATH_NAME_HOM"},
            {1,"ID_MAP_FILTER_CHALLENGETYPES_SKATE","ID_MAP_HELPER_OL_COMP_SKATE","ID_MAP_FILTER_CHALLENGETYPES_SKATE"},
            {3,"ID_MAP_FILTER_CHALLENGETYPES_1UP","ID_MAP_HELPER_OL_COMP_1UP","ID_MAP_FILTER_CHALLENGETYPES_1UP"}}};
        model.items.clear();model.super_categories.clear();model.listings.clear();
        std::size_t total=0,customs=0;
        // ==== game filter ==== (as the Online Challenge Map's, mission_host.hpp online_game_filter) the games of these lists: 1 Skate 1
        // (San Van), 2 Skate 2 (New San Van), 3 Skate 3, 4 custom maps, 5 / 6 the challenge packs' but Smokey's / Smokey's Challenges'
        // (a group "Smokey's Challenges...": 6, as MissionHost::pack_filter; a pack's game is in its world's game too), 7 Skate It (the
        // Skate It pack's score attacks, in its levels; user 2026-12-19: "add the filter for skate it challenges so i dont have to scroll
        // for eternity"); the Game row lists one of them (party_game_filter_)
        const auto game_of=[&](const assets::PartyPlaySetupScreen::Location& at){const auto k=kind_of(at);
            if(k==Kind::pack)return skate2_world(at.world)?2:assets::find_skate_it_world(at.world)?7:3; // ==== custom challenges ==== the game of its world
            return k==Kind::custom?4:k==Kind::skate2?2:k==Kind::skate1?1:3;};
        const auto in_game=[&](const assets::PartyPlaySetupScreen::Location& at,int game){
            return game_of(at)==game||(kind_of(at)==Kind::pack&&(at.world_title.starts_with("Smokey's Challenges")?6:at.world_title.starts_with("Skate It")?7:5)==game);}; // (world_title: the pack's group; as MissionHost::pack_filter)
        party_filter_games_={0};
        for(const int game:{1,2,3,7,4,5,6})
            if(std::any_of(lists.begin(),lists.end(),[&](const auto& l){return std::any_of(l.begin(),l.end(),[&](const auto& at){return in_game(at,game);});}))party_filter_games_.push_back(game);
        const int filter=std::find(party_filter_games_.begin(),party_filter_games_.end(),party_game_filter_)!=party_filter_games_.end()?party_game_filter_:0;
        const bool filtering=party_filter_games_.size()>2;
        const auto game_name=[](int game){static constexpr std::array<std::string_view,8> names{"All Games","Skate 1","Skate 2","Skate 3","Custom Maps","Custom Challenges","Smokey's Challenges","Skate It"};
            return std::string(names[static_cast<std::size_t>(std::clamp(game,0,7))]);};
        { // ---- Versus ----
            Listing listing;
            listing.items.push_back(header("ID_MAP_COMMAND_UNRANKED_VERSUS"));
            for(const auto& type:types){
                Item category;category.text=u16(std::string(type.label));category.helper=u16(std::string(type.helper));category.listed=0;
                category.children.push_back(header("ID_MAP_HEADER_VERSUS_OPTIONS"));
                if(!lists[static_cast<std::size_t>(type.event)].empty()){ // ==== Party Play random ==== Select Random (A: its popup)
                    Item row;row.mission_id="party:random:"+std::to_string(type.event);row.text=u16("#Select Random");
                    row.helper=u16("#A random challenge of this type, from the kinds and games you choose.");
                    row.immediate=true;row.can_sign_up=false;category.children.push_back(std::move(row));
                }
                if(filtering){ // ==== game filter ==== the Game row (A: the next game), as the online map's Versus Options
                    std::string games;for(std::size_t g=1;g<party_filter_games_.size();++g)games+=(g>1?", ":"")+game_name(party_filter_games_[g]);
                    Item row;row.mission_id="party:filter";row.text=u16("Game: "+game_name(filter));row.helper=u16("Lists one game's places ("+games+") or all of them. A changes it.");
                    row.immediate=true;row.can_sign_up=false;category.children.push_back(std::move(row));
                }
                const std::size_t places_from=category.children.size();
                std::vector<Row> rows,session_rows,skate2_rows,skate1_rows;
                std::map<std::string,std::vector<Row>> dlc_rows; // ==== skate 2 dlc ==== a DLC world's title: its rows
                std::map<std::string,std::pair<std::vector<Row>,std::vector<Row>>> custom_rows; // a custom map's title: its boxes, its Session Spots
                std::vector<std::pair<std::string,std::vector<Row>>> pack_rows; // ==== custom challenges ==== a pack group's header: its rows (file order)
                const auto& list=lists[static_cast<std::size_t>(type.event)];
                for(std::size_t i=0;i<list.size();++i){
                    if(filter!=0&&!in_game(list[i],filter))continue;
                    switch(kind_of(list[i])){
                    case Kind::custom:{ // ==== custom maps ==== in its type's list under its map's title (user 2026-12-09: no tab of their own)
                        ++customs;const std::string map=list[i].world_title.empty()?std::filesystem::path(list[i].world.substr(7)).stem().string():list[i].world_title;
                        (list[i].session_spot?custom_rows[map].second:custom_rows[map].first).push_back(row_of(type.event,i));break;}
                    case Kind::skate2: // ==== skate 2 dlc ==== a DLC world's rows: a part of their own under the world's title
                        if(list[i].world!="SanVanelona"){dlc_rows[list[i].world_title.empty()?list[i].world:list[i].world_title].push_back(row_of(type.event,i));break;}
                        skate2_rows.push_back(row_of(type.event,i));break;
                    case Kind::skate1:skate1_rows.push_back(row_of(type.event,i));break;
                    case Kind::pack:{ // ==== custom challenges ====
                        auto group=std::find_if(pack_rows.begin(),pack_rows.end(),[&](const auto& g){return g.first==list[i].world_title;});
                        if(group==pack_rows.end())group=pack_rows.insert(pack_rows.end(),{list[i].world_title,{}});
                        group->second.push_back(row_of(type.event,i));break;}
                    case Kind::game:(list[i].session_spot?session_rows:rows).push_back(row_of(type.event,i));break;}
                    ++total;
                }
                part(category,std::string(type.heading),std::move(rows));
                part(category,"ID_PATH_NAME_SESSION_SPOT_BATTLE",std::move(session_rows));
                // ==== skate 2 session spots ==== (user 2026-12-12: "make it so all skate 2 challenges show up as session spots as they are what
                // skate 3 would call session spots") a Spot Battle list's Skate 2 games under "<world> Session Spots"
                const std::string s2_heading=type.event==0?" Session Spots":"";
                part(category,"New San Van"+s2_heading,std::move(skate2_rows)); // the online map's parts: the worlds' names (user 2026-11-29)
                for(auto& [title,dlc]:dlc_rows)part(category,"#"+title+s2_heading,std::move(dlc)); // ==== skate 2 dlc ====
                part(category,"San Van",std::move(skate1_rows));
                for(auto& [map,boxes]:custom_rows){part(category,"#"+map,std::move(boxes.first));part(category,"#"+map+" Session Spots",std::move(boxes.second));}
                for(auto& [group,group_rows]:pack_rows)part(category,"#"+group,std::move(group_rows)); // ==== custom challenges ====
                if(list.empty())continue; // (a type with no place in any game; one the filter leaves empty stays at its row)
                if(category.children.size()==places_from){Item none;none.text=u16("No "+game_name(filter)+" games of this type");none.selectable=false;none.can_travel=false;category.children.push_back(std::move(none));}
                listing.items.push_back(std::move(category));
            }
            if(pb_available_){ // ==== PB Leaderboard ==== PBs: All Sessions, then each Party Play session with a score (the one played last
                // first): A opens the overlay on it (take_party_pick "party:pbs[:<key>]"; the menu closes a frame later)
                Item category;category.text=u16("#PBs");category.helper=u16("#Your personal bests: every score of each session, and the demos of your runs");category.listed=0;
                category.children.push_back(header("#PB Leaderboard"));
                Item all;all.mission_id="party:pbs";all.text=u16("#All Sessions");all.helper=u16("#Every session you have a score in, online too");
                all.immediate=true;all.can_sign_up=false;category.children.push_back(std::move(all));
                bool headed=false;
                for(const auto& m:pb::book().summaries()){
                    if(m.session->mode!="party")continue;
                    if(!headed){category.children.push_back(header("#Party Play Sessions"));headed=true;}
                    const auto& s=*m.session;
                    Item row;row.mission_id="party:pbs:"+s.key;row.text=u16("#"+(s.title.empty()?s.key:s.title));
                    row.helper=u16("#PB "+pb::score_text(s.kind,pb::book().run(m.best))+" ("+s.type+", "+std::filesystem::path(s.map).stem().string()+"), "+
                                   std::to_string(m.count)+(m.count==1?" run":" runs")+(m.demos?", "+std::to_string(m.demos)+(m.demos==1?" demo":" demos"):std::string()));
                    row.immediate=true;row.can_sign_up=false;category.children.push_back(std::move(row));++category.listed;}
                listing.items.push_back(std::move(category));
            }
            model.super_categories.push_back(u"ID_MAP_FILTER_VERSUS");model.listings.push_back(std::move(listing));
        }
        // where it opens: the last pick's list, on its row (else the Versus tab's first type)
        int tab=0,category_row=-1,child_row=-1;
        for(std::size_t t=0;t<model.listings.size()&&category_row<0&&!party_map_row_.empty();++t)
            for(std::size_t c=0;c<model.listings[t].items.size()&&category_row<0;++c)
                for(std::size_t r=0;r<model.listings[t].items[c].children.size();++r)
                    if(model.listings[t].items[c].children[r].mission_id==party_map_row_){tab=static_cast<int>(t);category_row=static_cast<int>(c);child_row=static_cast<int>(r);break;}
        for(auto& listing:model.listings){listing.selected=0;for(std::size_t i=0;i<listing.items.size();++i)if(!listing.items[i].header){listing.selected=static_cast<int>(i);break;}}
        if(category_row>=0)model.listings[static_cast<std::size_t>(tab)].selected=category_row;
        model.super_category=tab;model.items=model.listings[static_cast<std::size_t>(tab)].items;model.selected=model.listings[static_cast<std::size_t>(tab)].selected;
        model.open_child=category_row;model.open_child_selected=child_row;
        model.sub_listing=false;model.teleport_request.clear();model.signup_request=false;model.option_request=0;model.stuff_title.clear();
        std::cout<<"PARTY_PLAY the Challenge Map lists "<<total<<" challenges (Versus: "<<lists[0].size()<<" Spot Battle, "<<lists[2].size()<<" Hall of Meat, "
                 <<lists[1].size()<<" S.K.A.T.E., "<<lists[3].size()<<" 1-Up; "<<customs<<" custom-map boxes in their types' lists; game "<<game_name(filter)<<")"
                 <<(category_row>=0?", opening in the last pick's list":"")<<"\n";
        return true;}
    // A row's details without the mission host: Skate 2's area in the description.
    static PartyMapPlace default_party_place(const assets::PartyPlaySetupScreen::Location& at){
        PartyMapPlace out;
        if(at.world=="SanVanelona")out.description="Skate 2's own spot in "+(at.world_title.empty()?std::string("New San Van"):at.world_title)+"."; // ==== Skate 2 Party Play ====
        if(at.challenge.starts_with("cc_"))out.description="From a challenge pack ("+at.world_title+"), played on the game's own rules at its spot."; // ==== custom challenges ====
        return out;}
    // A row picked on the Party Play map (PauseFrontEnd::party_pick): the setup page takes its challenge.
    bool take_party_pick(){
        auto& request=challenge_map_model.teleport_request;
        if(!request.starts_with("party:"))return false;
        const auto id=std::exchange(request,{});challenge_map_model.signup_request=false;challenge_map_model.option_request=0;
        if(id=="party:pbs"||id.starts_with("party:pbs:")){ // ==== PB Leaderboard ==== the map's PBs list: the overlay (frame() closes the menu)
            pb_map_request_=id.size()>10?id.substr(10):std::string();
            std::cout<<"PB_LEADERBOARD Party Play map pick "<<(pb_map_request_->empty()?std::string("All Sessions"):*pb_map_request_)<<'\n';
            return false;}
        if(int event=-1;sscanf_s(id.c_str(),"party:random:%d",&event)==1){ // ==== Party Play random ==== the popup over the map
            if(!options_||!party_setup_||event<0||event>3)return false;
            party_random_event_=event;
            register_party_random_screen();
            options_->open_on="core:party/random";
            if(!pause_fe->push_map_popup("GameSettings")){options_->open_on.clear();std::cout<<"PARTY_RANDOM the popup could not be opened\n";}
            else std::cout<<"PARTY_RANDOM popup for "<<localize_utf8(assets::PartyPlaySetupScreen::event_id(event))<<" ("<<party_random_matches().size()<<" to pick from)\n";
            return false;}
        if(id=="party:filter"){ // ==== game filter ==== the Game row: the next game's places, the map stays up on the same list and row
            auto& model=challenge_map_model;
            auto* screen=mission_map_screen();
            const int tab=model.super_category;const bool sub=model.sub_listing;
            const int top=screen?screen->top_selected():model.selected,row=sub?model.selected:-1;
            const auto& games=party_filter_games_;
            const auto at=std::find(games.begin(),games.end(),party_game_filter_);
            party_game_filter_=games.size()<2?0:at==games.end()||std::next(at)==games.end()?games.front():*std::next(at);
            const auto keep_row=party_map_row_;party_map_row_.clear(); // (fill_party_map would open on the last pick)
            fill_party_map();party_map_row_=keep_row;
            if(tab>=0&&static_cast<std::size_t>(tab)<model.listings.size()){
                auto& listing=model.listings[static_cast<std::size_t>(tab)];
                if(top>=0&&static_cast<std::size_t>(top)<listing.items.size())listing.selected=top;
                model.super_category=tab;model.items=listing.items;model.selected=listing.selected;
                model.open_child=sub?listing.selected:-1;model.open_child_selected=row;}
            if(screen)screen->relist();
            return false;}
        int e=-1,i=-1;
        if(sscanf_s(id.c_str(),"party:%d:%d",&e,&i)!=2||!party_setup_||!party_setup_->choose(e,i)){std::cout<<"PARTY_PLAY map pick "<<id<<" is no challenge\n";return false;}
        party_map_row_=id;
        std::cout<<"PARTY_PLAY map pick "<<party_setup_->location()->challenge<<" ("<<id<<")\n";
        return true;}
    // The Challenge Map's model holds the Party Play listings: the career map fills its own again (once per filling).
    bool take_party_listed(){return std::exchange(party_listed_,false);}
    // ==== Party Play random ==== (user 2026-12-11: "on spot battle and all other gamemodes have a "select random" have it pop up with a
    // selection menu where it lets you select like session spot or spot battle, game thing like skate 1/2/3/custom") Each type's list
    // on the Party Play map opens with Select Random ("party:random:<event>"); A on it opens Game Settings' own screen on the host screen
    // core:party/random as a popup over the map (PauseFrontEnd::push_map_popup, the CAS Filter's pattern): Pick Random, then an On / Off
    // row for each kind (a Spot Battle list's Spot Battles / Session Spots) and each game (Skate 3, Skate 2, Skate 1, Skate It, Custom
    // Maps, Challenge Packs) that type's list has, and how many challenges they leave. Pick Random takes one of those at random as A on its
    // row would (party_map_row_, so B on the setup page comes back to that row); B closes the popup. The last kind / game left on
    // stays on. The choices are kept between sessions (random_choices) and are the same for every type (a game switched off is off in every list).
    static std::string party_random_game(const assets::PartyPlaySetupScreen::Location& at){
        if(at.challenge.starts_with("cc_skateit_"))return "Skate It"; // ==== skate it world ==== the Skate It pack's score attacks
        if(at.challenge.starts_with("cc_"))return "Challenge Packs"; // ==== custom challenges ====
        if(at.world.starts_with("custom:"))return "Custom Maps";
        if(at.world=="SanVanelona"||assets::find_skate2_dlc_world(at.world)!=nullptr)return "Skate 2";
        if(at.world=="SanVanelonaSkate1")return "Skate 1";
        return "Skate 3";}
    static std::string party_random_kind(int event,const assets::PartyPlaySetupScreen::Location& at){ // only a Spot Battle list has two kinds
        // (==== skate 2 session spots ==== Skate 2's spot games are Session Spots, as the list heads them)
        return event!=0?std::string():at.session_spot||party_random_game(at)=="Skate 2"?"Session Spots":"Spot Battles";}
    // the type's kinds and games, in the popup's order (only those its list has)
    std::pair<std::vector<std::string>,std::vector<std::string>> party_random_choices()const{
        std::vector<std::string> kinds,games;
        if(!party_setup_||party_random_event_<0)return {};
        const auto& list=party_setup_->locations()[static_cast<std::size_t>(party_random_event_)];
        for(const char* k:{"Spot Battles","Session Spots"})
            if(std::any_of(list.begin(),list.end(),[&](const auto& at){return party_random_kind(party_random_event_,at)==k;}))kinds.push_back(k);
        for(const char* g:{"Skate 3","Skate 2","Skate 1","Skate It","Custom Maps","Challenge Packs"})
            if(std::any_of(list.begin(),list.end(),[&](const auto& at){return party_random_game(at)==g;}))games.push_back(g);
        return {kinds,games};}
    // the indexes into the type's list the choices leave
    std::vector<std::size_t> party_random_matches()const{
        std::vector<std::size_t> out;
        if(!party_setup_||party_random_event_<0)return out;
        const auto& list=party_setup_->locations()[static_cast<std::size_t>(party_random_event_)];
        for(std::size_t i=0;i<list.size();++i){
            const auto kind=party_random_kind(party_random_event_,list[i]);
            if((!kind.empty()&&party_random_off_.contains(kind))||party_random_off_.contains(party_random_game(list[i]))||party_random_off_.contains("map:"+list[i].challenge))continue;
            out.push_back(i);}
        return out;}
    // ==== Select Random ==== a Select Random popup's host screen "<owner>/random": its action rows (A acts), an On / Off row for each
    // kind and each game of a group of two or more (`off` holds those off; the last one on stays on), and how many challenges they
    // leave (`count`). The Party Play map's and the Online Challenge Map's popups.
    // ==== Select Random ==== (user 2026-12-12: "make it remeber the preferences i pick for randomise") the kinds / games switched off
    // in the two popups, kept between sessions: local/select-random.txt, a "<party|online><TAB><kind or game>" line for each. Read
    // once (before a popup's rows are made), written at each change.
    static std::filesystem::path random_storage_path(){return std::filesystem::path("local")/"select-random.txt";}
    // ==== Custom Selection ==== the presets: local/select-random-presets.txt, "<party|online><TAB><name><TAB>" (the name) and a
    // "<party|online><TAB><name><TAB><kind, game or map:key>" line for each of its entries
    static std::filesystem::path random_presets_path(){return std::filesystem::path("local")/"select-random-presets.txt";}
    void random_choices(){
        if(std::exchange(random_choices_read_,true))return;
        skate3::io::ifstream f(random_storage_path());
        for(std::string line;std::getline(f,line);){
            if(!line.empty()&&line.back()=='\r')line.pop_back();
            const auto tab=line.find('\t');if(tab==std::string::npos)continue;
            const auto which=line.substr(0,tab);const auto name=line.substr(tab+1);
            if(which=="party")party_random_off_.insert(name);else if(which=="online")online_random_off_.insert(name);}
        skate3::io::ifstream presets(random_presets_path());
        for(std::string line;std::getline(presets,line);){
            if(!line.empty()&&line.back()=='\r')line.pop_back();
            const auto a=line.find('\t'),z=a==std::string::npos?a:line.find('\t',a+1);if(z==std::string::npos)continue;
            const auto which=line.substr(0,a);
            if(which!="party"&&which!="online")continue;
            auto& entries=(which=="party"?party_presets_:online_presets_)[line.substr(a+1,z-a-1)];
            if(z+1<line.size())entries.insert(line.substr(z+1));}}
    void save_random_choices()const{
        std::error_code ec;skate3::io::create_directories(random_storage_path().parent_path(),ec);
        skate3::io::ofstream f(random_storage_path());
        for(const auto& n:party_random_off_)f<<"party\t"<<n<<'\n';
        for(const auto& n:online_random_off_)f<<"online\t"<<n<<'\n';
        skate3::io::ofstream presets(random_presets_path());
        for(const auto& [which,saved]:{std::pair<const char*,const RandomPresets*>{"party",&party_presets_},{"online",&online_presets_}})
            for(const auto& [name,entries]:*saved){
                presets<<which<<'\t'<<name<<"\t\n";
                for(const auto& entry:entries)presets<<which<<'\t'<<name<<'\t'<<entry<<'\n';}}
    // ==== Custom Selection ==== (user 2026-12-16: "allow the user to pick out a "custom selection" where your able to disable specific
    // maps"; then "dont do it in the list make a custom UI element try and follow the skate 3 style") the popup's "Custom Selection" row
    // opens the picker: a card of its own over the popup (render_settings_grid, the Party Play setup page's card: the game's list look)
    // with the type's challenges two to a line, the ones on lit and glowing (user: "dont have on or off have it glow if its enabled and
    // not if its not"), the cursor the game's chevrons round its title, a game (and kind) at a time (RandomPicker). Off ones
    // are "map:<key>" in the popup's `off` set (kept with the kinds / games); the last one left on stays on.
    struct RandomMap{std::string key,game,kind,title;};
    // where render_settings_grid drew a card's cells (by cell index) and its search bar, in UI units (720 high): the mouse's targets
    struct GridLayout{std::vector<std::array<float,4>> cells;std::optional<std::array<float,4>> search;};
    using RandomPresets=std::map<std::string,std::set<std::string>>; // a saved name -> the kinds, games and "map:" challenges it has off
    struct RandomPicker{
        bool open=false;
        bool presets_view=false; // the card lists the presets (the popup's Presets row), else the challenges (Custom Selection)
        RandomPresets* presets=nullptr;
        std::vector<RandomMap> maps; // sorted: by game (the popup's order), kind (Spot Battles first), title
        std::vector<std::pair<std::string,std::pair<std::size_t,std::size_t>>> groups; // a game / kind's title and its [from, to) in maps
        std::set<std::string>* off=nullptr;
        std::function<std::size_t()> count;
        std::function<void()> changed;
        std::size_t group=0,cursor=0,scroll=0; // cursor: in the list shown (random_picker_shown); scroll: its first line shown
        std::string search; // (user: "add a search bar at the top thats clickable, and lets you type") typed in the menu search's entry
        GridLayout layout;  // last frame's card
        std::function<void(const std::string&,const std::vector<std::string>&)> pack; // ==== challenge maker ==== the Pack as .sce card (open_pack_picker)
    };
    // lines of two challenges on the card (it scrolls a line at a time), each a title alone: (user: "make the space between rows alot
    // tighter you could probably have a good 3rd or half off", then "they still could be packed tighter on the listing") 32 UI units a
    // line, about half the settings card's 62 (a title and a value): fifteen lines in the card's old height
    static constexpr std::size_t kPickerLines=15;
    static constexpr float kPickerLineHeight=32.f;
    void register_random_screen(const std::string& owner,std::vector<std::pair<std::string,std::function<void()>>> actions,
                                const std::vector<std::vector<std::string>>& groups,std::set<std::string>& off,RandomPresets& presets,std::function<std::size_t()> count,
                                std::function<void()> changed={},std::vector<RandomMap> maps={}){
        auto& registry=assets::host_settings();
        std::erase_if(registry.screens,[&](const assets::HostSettingsScreen& s){return s.key()==owner+"/random";});
        assets::HostSettingsScreen screen;
        screen.owner=owner;screen.id="random";screen.listed=false;
        screen.title="Select Random"; // (the type's name in it ran past the popup's edge: "Random Hall Of Meat Battle")
        for(auto& [title,act]:actions){assets::HostSettingRow row;row.title=title;row.activate=std::move(act);screen.rows.push_back(std::move(row));}
        for(const auto& group:groups){
            if(group.size()<2)continue; // one kind / game: nothing to choose
            for(const auto& name:group){
                assets::HostSettingRow row;row.title=name;row.select_toggles=true;
                row.text=[&off,name]{return std::string(off.contains(name)?"Off":"On");};
                row.change=[&off,name,group,changed](int){
                    if(off.erase(name)){if(changed)changed();return;} // was off: on again
                    const auto on=std::count_if(group.begin(),group.end(),[&](const std::string& g){return !off.contains(g);});
                    if(on>1){off.insert(name);if(changed)changed();}}; // the last one on stays on
                screen.rows.push_back(std::move(row));}}
        random_picker_={};
        if(maps.size()>1){ // ==== Custom Selection ====
            constexpr std::array<std::string_view,6> order{"Skate 3","Skate 2","Skate 1","Skate It","Custom Maps","Challenge Packs"};
            const auto rank=[&](const RandomMap& m){return std::find(order.begin(),order.end(),m.game)-order.begin();};
            const auto lower=[](std::string s){for(char& c:s)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return s;};
            std::stable_sort(maps.begin(),maps.end(),[&](const RandomMap& a,const RandomMap& b){
                return std::make_tuple(rank(a),a.kind=="Session Spots",lower(a.title))<std::make_tuple(rank(b),b.kind=="Session Spots",lower(b.title));});
            auto& p=random_picker_;
            for(std::size_t i=0,j=0;i<maps.size();i=j){ // a group a game, and a kind in a game that has both ("Skate 3 Session Spots")
                while(j<maps.size()&&maps[j].game==maps[i].game&&maps[j].kind==maps[i].kind)++j;
                const bool mixed=std::any_of(maps.begin(),maps.end(),[&](const RandomMap& m){return m.game==maps[i].game&&m.kind!=maps[i].kind;});
                p.groups.push_back({mixed?maps[i].game+" "+maps[i].kind:maps[i].game,{i,j}});}
            p.maps=std::move(maps);p.off=&off;p.presets=&presets;p.count=count;p.changed=changed;
            assets::HostSettingRow open;open.title="Custom Selection";
            open.activate=[this]{auto& q=random_picker_;q.open=true;q.presets_view=false;q.group=q.cursor=q.scroll=0;q.search.clear();
                std::cout<<"RANDOM_PICKER open ("<<q.maps.size()<<" challenges, "<<q.groups.size()<<" games)\n";};
            screen.rows.push_back(std::move(open));
            assets::HostSettingRow saved;saved.title="Presets"; // the same card, listing the saved presets
            saved.activate=[this]{auto& q=random_picker_;q.open=true;q.presets_view=true;q.cursor=q.scroll=0;
                std::cout<<"RANDOM_PICKER presets ("<<q.presets->size()<<" saved)\n";};
            screen.rows.push_back(std::move(saved));}
        assets::HostSettingRow left;left.label=true;
        left.title_now=[count=std::move(count)]{const auto n=count();return n==1?std::string("1 challenge to pick from"):std::to_string(n)+" challenges to pick from";};
        left.title=left.title_now();
        screen.rows.push_back(std::move(left));
        registry.screens.push_back(std::move(screen));
        ++registry.revision;}
    // the challenges the card lists (indexes into maps): its game's, or with a search every game's whose title has the words (case ignored)
    std::vector<std::size_t> random_picker_shown()const{
        const auto& p=random_picker_;
        std::vector<std::size_t> out;
        if(p.groups.empty())return out;
        const auto lower=[](std::string s){for(char& c:s)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return s;};
        const auto words=lower(p.search);
        const auto [from,to]=words.empty()?p.groups[p.group].second:std::pair<std::size_t,std::size_t>{0,p.maps.size()};
        for(std::size_t i=from;i<to;++i)if(words.empty()||lower(p.maps[i].title).find(words)!=std::string::npos)out.push_back(i);
        return out;}
    // how many cells the card's view lists: the challenges shown, or the presets
    std::size_t random_picker_count()const{const auto& p=random_picker_;return p.presets_view?(p.presets?p.presets->size():0):random_picker_shown().size();}
    // the picker's pad. Both views: up / down a line, left / right a side, B back to the popup (whose rows and count follow).
    // The challenges: LB / RB the previous / next game (not while a search lists every game's), A a challenge enabled / disabled, X all
    // of the list (Enable All while any is disabled, else Disable All), Y the search (the menu search's own entry over the card).
    // (user: "have a way to save the preset to a name, so the user can make multi presets of random stuff") The presets: A loads one
    // (every kind, game and challenge switched off as it was saved), X deletes it, Y saves the current choices under a typed name.
    void random_picker_input(assets::FeInput in){
        using assets::FeInput;
        auto& p=random_picker_;
        if(p.groups.empty()||!p.off||(p.presets_view&&!p.presets)){p.open=false;return;}
        const std::size_t n=random_picker_count();
        const auto cue=[this](const char* c){native_sounds_.emplace_back(c);};
        const auto key=[&](std::size_t i){return "map:"+p.maps[i].key;};
        switch(in){
        case FeInput::up: if(p.cursor>=2){p.cursor-=2;cue("FE_SOUND_CORE_NAV_UP");} return;
        case FeInput::down: // a short last line: down from above lands on its last cell
            if(p.cursor+2<n){p.cursor+=2;cue("FE_SOUND_CORE_NAV_DOWN");}else if(n&&p.cursor/2<(n-1)/2){p.cursor=n-1;cue("FE_SOUND_CORE_NAV_DOWN");} return;
        case FeInput::left: if(p.cursor%2==1){--p.cursor;cue("FE sound 0xB4997B49");} return;              // core_nav_left
        case FeInput::right: if(p.cursor%2==0&&p.cursor+1<n){++p.cursor;cue("FE sound 0x1C45EA28");} return; // core_nav_right
        case FeInput::back: p.open=false;cue("FE_SOUND_CORE_B_BUTTON");++assets::host_settings().values_revision;return;
        default: break;
        }
        if(p.presets_view){
            const auto at=std::next(p.presets->begin(),static_cast<std::ptrdiff_t>(std::min(p.cursor,n)));
            switch(in){
            case FeInput::select:{
                if(at==p.presets->end())break;
                const auto before=*p.off;
                *p.off=at->second;
                if(p.count()==0){*p.off=before;std::cout<<"RANDOM_PICKER preset \""<<at->first<<"\" leaves nothing to pick here: not loaded\n";break;}
                cue("FE_SOUND_CORE_A_BUTTON");if(p.changed)p.changed();++assets::host_settings().values_revision;
                std::cout<<"RANDOM_PICKER preset \""<<at->first<<"\" loaded ("<<at->second.size()<<" off)\n";break;}
            case FeInput::option:{
                if(at==p.presets->end())break;
                const auto name=at->first;
                p.presets->erase(at);
                if(p.cursor&&p.cursor>=p.presets->size())--p.cursor;
                cue("FE_SOUND_CORE_A_BUTTON");if(p.changed)p.changed();
                std::cout<<"RANDOM_PICKER preset \""<<name<<"\" deleted\n";break;}
            case FeInput::legend: open_preset_name(); break;
            default: break;
            }
            return;}
        const auto shown=random_picker_shown();
        switch(in){
        case FeInput::tab_next: case FeInput::tab_previous: case FeInput::rb: case FeInput::lb:
            if(p.groups.size()<2||!p.search.empty())break;
            p.group=(p.group+(in==FeInput::tab_next||in==FeInput::rb?1:p.groups.size()-1))%p.groups.size();p.cursor=p.scroll=0;
            cue("FE sound 0x38C118E1"); break; // core_tab
        case FeInput::select:{
            if(p.cursor>=n)break;
            const auto k=key(shown[p.cursor]);
            if(!p.off->erase(k)){p.off->insert(k);if(p.count()==0){p.off->erase(k);break;}} // the last challenge left on stays on
            cue("FE_SOUND_CORE_A_BUTTON");if(p.changed)p.changed();
            std::cout<<"RANDOM_PICKER "<<p.maps[shown[p.cursor]].key<<(p.off->contains(k)?" Off":" On")<<'\n';break;}
        case FeInput::option:{
            if(!n)break;
            bool any_off=false;for(const auto i:shown)any_off|=p.off->contains(key(i));
            const auto before=*p.off;
            for(const auto i:shown){if(any_off)p.off->erase(key(i));else p.off->insert(key(i));}
            if(p.count()==0){*p.off=before;break;} // all of them off would leave nothing to pick
            cue("FE_SOUND_CORE_A_BUTTON");if(p.changed)p.changed();
            std::cout<<"RANDOM_PICKER "<<(p.search.empty()?p.groups[p.group].first:"\""+p.search+"\"")<<(any_off?" all On":" all Off")<<'\n';break;}
        case FeInput::legend: if(p.pack)open_pack_name();else open_search(); break; // (the pack card: Tab or its bar still searches)
        default: break;
        }}
    // the mouse on the card (last frame's layout): over a cell highlights it, a click acts as A on it (a challenge enabled / disabled,
    // a preset loaded), a click on the search bar opens the search, the wheel moves a line a notch
    void random_picker_mouse(std::optional<std::array<float,2>> at,bool pressed,bool moved,float wheel){
        auto& p=random_picker_;
        for(int k=static_cast<int>(std::lround(std::abs(wheel)));k>0;--k)random_picker_input(wheel>0.f?assets::FeInput::up:assets::FeInput::down);
        if(!at)return;
        const auto inside=[&](const std::array<float,4>& r){return (*at)[0]>=r[0]&&(*at)[0]<=r[2]&&(*at)[1]>=r[1]&&(*at)[1]<=r[3];};
        if(p.layout.search&&inside(*p.layout.search)){if(pressed){native_sounds_.emplace_back("FE_SOUND_CORE_A_BUTTON");open_search();}return;}
        const std::size_t n=random_picker_count();
        for(std::size_t k=0;k<p.layout.cells.size();++k){
            if(!inside(p.layout.cells[k]))continue;
            const std::size_t i=p.scroll*2+k;
            if(i>=n)return;
            if((moved||pressed)&&p.cursor!=i){p.cursor=i;native_sounds_.emplace_back("FE_SOUND_CORE_NAV_DOWN");}
            if(pressed)random_picker_input(assets::FeInput::select);
            return;}}
    // ==== Custom Selection ==== Y on the presets: the menu search's entry titled "Save Preset As", with the first free "Preset N" in it
    // (A takes it as it is: a pad saves without a keyboard); its accepted words name the preset (search_entry_'s accepted)
    bool open_preset_name(){
        auto& p=random_picker_;
        if(!p.presets||!search_entry_||search_entry_->is_open()||typing())return false;
        search_target_=nullptr;set_search_entry(false);search_is_preset_=true;
        search_entry_->title_id="#Save Preset As";search_entry_->max_length=32;
        std::string name;
        for(int k=1;name.empty()||p.presets->contains(name);++k)name="Preset "+std::to_string(k);
        search_entry_->initial_text=[name]{return name;};
        search_entry_->open();std::cout<<"RANDOM_PICKER preset name open\n";return true;}
    // ==== challenge maker ==== Pack as .sce (user, 2026-12-20: "allow me to select multiple custom challenges that ive made, use the same
    // kinda UI thats use for custom random selections"): the Custom Selection card over the Challenge Maker's page on the player's own
    // challenges (id, title), the ones chosen glowing (all at first; kept for the process), none chosen allowed while choosing. Y (Pack)
    // names the pack in the menu search's entry ("My Challenges" in it); its accepted words give `pack` the name and the chosen ids.
    void open_pack_picker(const std::vector<std::pair<std::string,std::string>>& mine,std::function<void(const std::string&,const std::vector<std::string>&)> pack){
        if(mine.empty()||!pause_fe->active())return;
        auto& p=random_picker_;p={};
        for(const auto& [id,title]:mine)p.maps.push_back({id,"","",title});
        p.groups.push_back({"Pack as .sce",{0,p.maps.size()}});
        p.off=&pack_off_;p.count=[]{return std::size_t{1};}; // (nothing chosen is allowed here: Pack says so)
        p.pack=std::move(pack);p.open=true;
        std::cout<<"RANDOM_PICKER pack ("<<p.maps.size()<<" challenges)\n";}
    bool open_pack_name(){
        if(!search_entry_||search_entry_->is_open()||typing())return false;
        search_target_=nullptr;set_search_entry(false);search_is_pack_=true;
        search_entry_->title_id="#Name the Pack";search_entry_->max_length=40;
        search_entry_->initial_text=[]{return std::string("My Challenges");};
        search_entry_->open();std::cout<<"RANDOM_PICKER pack name open\n";return true;}
    // the picker's card, kPickerLines tight lines (a title each, no value: the card covers the popup under it). The challenges: the
    // search bar, the game's title (with a search: the matches') and how many are enabled, the enabled ones glowing, the cursor's
    // chevrons round its title. The presets: their names, the one the current choices match glowing.
    assets::SettingsGrid random_picker_grid(){
        auto& p=random_picker_;
        assets::SettingsGrid g;
        if(p.groups.empty()||!p.off||(p.presets_view&&!p.presets))return g;
        const std::size_t n=random_picker_count();
        if(n&&p.cursor>=n)p.cursor=n-1;
        const std::size_t line=p.cursor/2;
        if(line<p.scroll)p.scroll=line;
        if(line>=p.scroll+kPickerLines)p.scroll=line-kPickerLines+1;
        g.columns=2;g.line_height=kPickerLineHeight;
        const auto cell=[&](std::size_t i,std::string title,bool lit){ // the i-th of the list, if it is on the lines shown
            if(i<p.scroll*2||i>=(p.scroll+kPickerLines)*2)return;
            assets::SettingsGridCell c;c.title=std::move(title);c.selected=lit;c.marked=i==p.cursor;
            c.column=static_cast<int>(i%2);c.line=static_cast<int>(i/2-p.scroll);g.cells.push_back(std::move(c));};
        const auto note=[&](std::string text){assets::SettingsGridCell c;c.title=std::move(text);c.disabled=true;c.column=0;c.line=0;g.cells.push_back(std::move(c));};
        if(p.presets_view){
            g.title="Presets: "+std::to_string(n)+" Saved";
            std::size_t i=0;
            for(const auto& [name,entries]:*p.presets)cell(i++,name,entries==*p.off);
            if(!n)note("No presets yet: Y saves the current choices");
            g.hints={{"A","Load"},{"X","Delete"},{"Y","Save Current"},{"B","Back"}};
        }else{
            const auto shown=random_picker_shown();
            std::size_t on=0;bool any_off=false;
            for(const auto i:shown){if(p.off->contains("map:"+p.maps[i].key))any_off=true;else ++on;}
            g.title=(p.search.empty()?p.groups[p.group].first:std::string("Search Results"))+": "+std::to_string(on)+" of "+std::to_string(n)+(p.pack?" Chosen":" Enabled");
            g.search=p.search;
            for(std::size_t i=0;i<n;++i)cell(i,p.maps[shown[i]].title,!p.off->contains("map:"+p.maps[shown[i]].key));
            if(!n)note("No challenge has \""+p.search+"\"");
            if(p.pack)g.hints={{"A","Choose"},{"X",any_off?"Choose All":"Clear All"},{"Y","Pack"}};
            else g.hints={{"A","Enable / Disable"},{"X",any_off?"Enable All":"Disable All"},{"Y","Search"}};
            if(p.groups.size()>1&&p.search.empty()){g.hints.push_back({"L_Bumper",""});g.hints.push_back({"R_Bumper","Game"});} // (the game's LB / RB pictures: button_L_Bumper ...)
            g.hints.push_back({"B","Back"});
        }
        if(g.cells.back().line<static_cast<int>(kPickerLines)-1){assets::SettingsGridCell blank;blank.plain=true;blank.column=0;blank.line=static_cast<int>(kPickerLines)-1;g.cells.push_back(blank);}
        return g;}
    void register_party_random_screen(){
        random_choices();
        const auto [kinds,games]=party_random_choices();
        std::vector<RandomMap> maps;
        if(party_setup_&&party_random_event_>=0)
            for(const auto& at:party_setup_->locations()[static_cast<std::size_t>(party_random_event_)])
                if(std::none_of(maps.begin(),maps.end(),[&](const RandomMap& m){return m.key==at.challenge;}))
                    maps.push_back({at.challenge,party_random_game(at),party_random_kind(party_random_event_,at),at.title.starts_with('#')?at.title.substr(1):localize_utf8(at.title)});
        register_random_screen("core:party",{{"Pick Random",[this]{party_random_pick();}}},{kinds,games},party_random_off_,party_presets_,[this]{return party_random_matches().size();},
                               [this]{save_random_choices();},std::move(maps));}
    // Pick Random: one of the matches, as A on its row (the front end then closes the popup and opens the setup page: party_pick)
    void party_random_pick(){
        const auto matches=party_random_matches();
        if(matches.empty()||party_random_event_<0){std::cout<<"PARTY_RANDOM nothing to pick from\n";return;}
        static std::mt19937 rng{std::random_device{}()};
        const auto i=matches[std::uniform_int_distribution<std::size_t>(0,matches.size()-1)(rng)];
        challenge_map_model.teleport_request="party:"+std::to_string(party_random_event_)+":"+std::to_string(i);
        std::cout<<"PARTY_RANDOM picked "<<party_setup_->locations()[static_cast<std::size_t>(party_random_event_)][i].challenge<<" (1 of "<<matches.size()<<")\n";}
    // ==== Select Random ==== (user 2026-12-12: "the random shi should also be online challenge map too") the Online Challenge Map's
    // Select Random row ("online:random:<type>", MissionHost::populate_online_map) opens the same popup over that map
    // (core:online/random): the choices its rows' details panel offers as its action rows (out of a session Join Public Game /
    // Create Private Game, the session's host Move to Challenge), then the kinds and games of the type's places in every game. An
    // action takes one of the places they leave at random, as that choice on its row would ("online:<name>" and the choice's
    // option: the game closes the menu and plays it); B closes the popup. Its kinds / games stay off between sessions (random_choices),
    // apart from the Party Play popup's. `places`: MissionHost::online_random_places; `actions`: (localization key, option).
    struct RandomPlace{std::string name,kind,game,title;};
    bool open_online_random(const std::string& type,std::vector<RandomPlace> places,const std::vector<std::pair<std::string,int>>& actions){
        if(!options_||places.empty()||actions.empty())return false;
        random_choices();
        online_random_places_=std::move(places);
        std::vector<std::string> kinds,games;
        const auto has=[this](std::string RandomPlace::*field,std::string_view value){
            return std::any_of(online_random_places_.begin(),online_random_places_.end(),[&](const RandomPlace& p){return p.*field==value;});};
        for(const char* k:{"Spot Battles","Session Spots"})if(has(&RandomPlace::kind,k))kinds.push_back(k);
        for(const char* g:{"Skate 3","Skate 2","Skate 1","Skate It","Custom Maps","Challenge Packs"})if(has(&RandomPlace::game,g))games.push_back(g);
        std::vector<std::pair<std::string,std::function<void()>>> rows;
        for(const auto& [key,option]:actions)rows.push_back({localize_utf8(key),[this,option]{online_random_pick(option);}});
        std::vector<RandomMap> maps;
        for(const auto& p:online_random_places_)maps.push_back({p.name,p.game,p.kind,p.title.empty()?p.name:p.title});
        register_random_screen("core:online",std::move(rows),{kinds,games},online_random_off_,online_presets_,[this]{return online_random_matches().size();},
                               [this]{save_random_choices();},std::move(maps));
        options_->open_on="core:online/random";
        if(!pause_fe->push_map_popup("GameSettings")){options_->open_on.clear();std::cout<<"ONLINE_RANDOM the popup could not be opened\n";return false;}
        std::cout<<"ONLINE_RANDOM popup for "<<type<<" ("<<online_random_matches().size()<<" of "<<online_random_places_.size()<<" to pick from)\n";
        return true;}
    std::vector<std::size_t> online_random_matches()const{
        std::vector<std::size_t> out;
        for(std::size_t i=0;i<online_random_places_.size();++i){
            const auto& p=online_random_places_[i];
            if((!p.kind.empty()&&online_random_off_.contains(p.kind))||online_random_off_.contains(p.game)||online_random_off_.contains("map:"+p.name))continue;
            out.push_back(i);}
        return out;}
    void online_random_pick(int option){
        const auto matches=online_random_matches();
        if(matches.empty()){std::cout<<"ONLINE_RANDOM nothing to pick from\n";return;}
        static std::mt19937 rng{std::random_device{}()};
        const auto& p=online_random_places_[matches[std::uniform_int_distribution<std::size_t>(0,matches.size()-1)(rng)]];
        challenge_map_model.teleport_request="online:"+p.name;challenge_map_model.option_request=option;challenge_map_model.signup_request=false;
        std::cout<<"ONLINE_RANDOM picked "<<p.name<<" ("<<p.game<<(p.kind.empty()?std::string():", "+p.kind)<<", option "<<option<<", 1 of "<<matches.size()<<")\n";}
    // A localization key as UTF-8 (the base strings, then the DLC packs'); the key itself when nothing has it.
    std::string localize_utf8(std::string_view key)const{const auto t=crossbar_model->localize(key);return t.empty()?std::string(key):assets::fe_utf8(t);}
    // ==== Party Play ==== a pro's natural stance: the regular flag (Hash A43E91B7F8380244) of his characters_marquee leaf, the
    // field the Free Play / Call Skater rows read. The party lists name a pro by its collection (load_skaters), the rows by the
    // recipe field: either matches. nullopt without db.big or for an unknown name.
    std::optional<bool> marquee_regular_stance(std::string_view name)const{
        if(!sound_db)return std::nullopt;
        const auto& db=*sound_db;
        const auto* root=db.find_collection("characters_marquee","default");
        if(!root)return std::nullopt;
        const auto recipe_field=assets::attrib_hash64("recipe");
        for(const auto& c:db.collections()){
            if(c.class_key!=root->class_key)continue;
            try{
                bool match=db.name(c.key)==name;
                if(!match){const auto f=db.resolve_field(c,recipe_field);match=f&&f->value&&f->value->text()==name;}
                if(!match)continue;
                const auto r=db.resolve_field(c,0xA43E91B7F8380244ull);
                return r&&r->value&&std::any_of(r->value->raw.begin(),r->value->raw.end(),[](std::uint8_t b){return b!=0;});
            }catch(const std::exception&){}
        }
        return std::nullopt;}
    // ==== Party Play ==== the ready screen between turns (partyplay/partyplay_start, FE state 32): FrontEnd.OpenPressADialog.
    // name: ==== Better Party Play ==== the player's name from the mod's Names ("" = the game's "Player N").
    bool open_party_start(int player,int round,std::string name={}){if(!party_start_)return false;party_start_->setup(player,round,std::move(name));if(party_start_->is_open())party_start_->close();party_start_->open();return true;}
    // ==== Party Play ==== this frame's fades (party_play_host.hpp, sm::ChallengeFades), set every frame a party runs: `world` = the
    // challenge effect fade, under the HUD (the retail capture keeps the event banner up over a black world); `screen` = the FE
    // loading fader, over the HUD and (INFERRED) under the ready / end screens.
    void set_party_fade(float world,float screen){party_fade_={std::clamp(world,0.f,1.f),std::clamp(screen,0.f,1.f)};}
    // ==== online ==== (user 2026-12-12, not for the changelog) a short loading screen's look (black, the loading wheel) for `seconds` over
    // the game and its HUD: leaving an online session (the cut to free skate under it)
    void fake_loading(double seconds){fake_loading_left_=std::max(fake_loading_left_,seconds);}
    bool fake_loading_on() const{return fake_loading_left_>0.0;}
    std::array<float,2> party_fade()const{return party_fade_;} // ==== demo files v2 ==== the HUD a demo keeps (demo_hud.hpp)
    // ==== Party Play ==== an NIS plays this frame: the in-game HUD is off (its event banner, challenge/spotfound, stays)
    void set_party_nis(bool on){party_nis_=on;}
    // ==== button prompts ==== the PlayStation pad's glyphs (the PS3 game's own, read from the player's PS3 files at run time:
    // assets/ps3_buttons.hpp), under the names the Xbox ones have ("button_A.Texture" = Cross). Extends the texture table:
    // upload it afterwards. set_playstation_buttons then shows one set or the other on every screen: the bindings in fe_images
    // are rewritten in place, so the movies' CustomButton glyphs and the <B:name> glyphs inside texts follow together.
    // Returns how many of the game's glyph names now have a PlayStation picture.
    std::size_t add_playstation_buttons(std::vector<assets::SkateTexture> glyphs){
        if(xbox_buttons_.empty())
            for(const auto& [key,binding]:fe_images)if(key.starts_with("button_")&&key.ends_with(".Texture"))xbox_buttons_[key]=binding;
        for(auto& glyph:glyphs){
            const std::string key=glyph.name;
            if(!xbox_buttons_.contains(key)||!glyph.width||!glyph.height)continue; // no movie asks for a name the Xbox set does not have
            const std::uint32_t width=glyph.width,height=glyph.height;
            glyph.name="ps3:"+key;
            ps_buttons_[key]={add_texture(std::move(glyph)),width,height};
        }
        apply_button_style();
        return ps_buttons_.size();
    }
    bool has_playstation_buttons()const{return !ps_buttons_.empty();}
    void set_playstation_buttons(bool on){if(on!=ps_style_){ps_style_=on;apply_button_style();}}
    bool playstation_buttons()const{return ps_style_&&!ps_buttons_.empty();}
    // The game's glyph names that have no PlayStation picture (they keep the Xbox one), for the log.
    std::vector<std::string> buttons_without_playstation()const{
        std::vector<std::string> out;
        for(const auto& [key,binding]:xbox_buttons_)if(!ps_buttons_.contains(key))out.push_back(key);
        return out;
    }
    bool party_start_active()const{return party_start_&&party_start_->is_open();}
    void close_party_start(){if(party_start_&&party_start_->is_open())party_start_->close();}
    // A pad input for the open ready screen; true once A accepted it (the screen closes).
    bool party_start_input(assets::FeInput input){
        if(!party_start_active())return false;
        if(party_start_->input(input)||party_start_->take_accepted()){party_start_->close();return true;}
        return false;
    }
    std::optional<ParkRequest> take_park_request(){
        if(park_request_)pause_fe->toggle(); // the pause stack closes for the travel
        return std::exchange(park_request_,std::nullopt);
    }
    // ==== replay editor ==== (replay/editor/include/skate3/replay/editor_host.hpp, research/REPLAY_EDITOR.md) The recording runs
    // while the game runs: one sample of the presentation per sim tick, stamped with its presentation time (TU3 DataSysMan, 5400 frames).
    // `actors_from`: the viewer whose living-world actors (as drawn this frame) go into the sample too (capture.hpp record_actors).
    // `extra` (Community Edition): the living world's own record of this frame (built only for a kept frame).
    // Drifty (codex/mods-2026-11-22): whether this frame would be kept, so the caller builds the completed tick's pose only then;
    // nothing goes in while a pause screen or the editor itself is up (the editor may hold a demo's recorded frames).
    bool replay_wants_capture(double time,bool cut)const{
        return !pause_fe->active()&&!replay_active()&&replay_editor_.recorder.wants_capture(time,cut);
    }
    void replay_capture(double time,bool cut,const render::TransformSnapshot& snapshot,const std::vector<render::Mat4>& joints,const std::optional<render::FreeFlyCamera>& camera,Vec3 hips,const DebugViewer* actors_from=nullptr,
                        const std::function<replay::ExtraPtr(bool)>& extra={}){
        if(!replay_wants_capture(time,cut))return; // the sim is held (PauseMan) while a pause screen is up
        replay_editor_.capture(time,cut,snapshot,joints,camera,hips,actors_from,extra);
    }
    bool replay_active()const{return replay_editor_.active();}
    // The Replay Editor itself (its recording, screens, and the host's drawing of the other recorded systems: `extras`).
    replay::EditorHost& replay_editor(){return replay_editor_;}
    // ==== skate.Reel ==== (main.cpp) the demos folder, and opening one of My Replays' items: "" = it opens (main.cpp puts it in the
    // Replay Editor, or travels to its map first), "?question" = ask first (Yes: asked again with confirmed), "!why" = it cannot
    std::function<std::filesystem::path()> reel_demos_folder;
    std::function<std::string(const std::filesystem::path& file,bool demo,bool confirmed)> reel_open;
    void open_reel_item(const std::filesystem::path& file,bool demo,bool confirmed){
        const auto answer=reel_open?reel_open(file,demo,confirmed):std::string("!The Replay Editor is not available here");
        std::cout<<"SKATE_REEL open "<<(demo?"demo ":"replay ")<<file.string()<<(answer.empty()?std::string(): ": "+answer)<<'\n';
        if(answer.empty()){if(pause_fe->active())pause_fe->toggle();return;} // the pause stack leaves (Start's way); the editor opens alone
        const bool ask=answer.front()=='?';
        const auto text="#"+answer.substr(ask||answer.front()=='!'?1:0);
        if(ask)show_park_popup(text,{"ID_COMMON_YES","ID_COMMON_NO"},0,[this,file,demo](int i){if(i==0)open_reel_item(file,demo,true);},"ID_CROSSBAR_SKATEREEL_MY_REPLAYS");
        else show_park_popup(text,{"ID_COMMON_OK"},0,nullptr,"ID_CROSSBAR_SKATEREEL_MY_REPLAYS");
    }
    void set_replay_show_prompt_hidden(bool hidden){if(replay_editor_.screen)replay_editor_.screen->set_show_prompt_hidden(hidden);} // the Clean Replays mod
    // ==== career story ==== the recording under a highlight reel's scenes (the game replays the run, main.cpp): its last
    // presentation time, and the presentation at a time (clamped to the recording)
    bool replay_recorded()const{return !replay_editor_.recorder.empty();}
    double replay_first_time()const{return replay_editor_.recorder.first();}
    double replay_last_time()const{return replay_editor_.recorder.first()+replay_editor_.recorder.seconds();}
    replay::Sample replay_sample_at(double time)const{return replay_editor_.recorder.sample(time);}
    // Back (AptSelect, FE keycode 1 = Back.pressed; PS Select through the controller layer) opens the editor from play. TU3: not an FE
    // state's input but the FE state manager's global pre-handler 0x825EB998 (called by StateManagerFrontEnd::ReceiveInput 0x825EC0E8
    // before the active state), which sends the Start hub row's Flow message 144. Its refusals, in the port's terms; nullptr = open.
    // Not checked by TU3 (so allowed): on / off board, bail, air, challenges, free skate, the session marker. Not ported (no port
    // state): teleport countdown (FEMgr+0x1C4 / +0x1C0), SaveLoadManager busy, Flow state-type 20,
    // the FEMgr mode word and dword_83085418+0x58C list in 0x8250B8F8.
    const char* back_replay_refusal(WORD buttons)const{
        if(!replay_editor_.screen)return "no replay editor movie";
        if(replay_active())return "the editor is open (SM+0x82 latch)";                                   // G6
        if(loading_outro)return "loading screen / fade";                                                   // G1 ScreenHider fade, G7 LoadScreenManager
        if(pause_fe->active())return "an FE screen is up (Start hub, popup or pushed state)";              // G8 popups, G9 active state / hub screenState != 0
        if(freeskate_options&&freeskate_options->is_open())return "free skate options screen";            // G9
        // TU3's pre-handler refuses it in an online session (MP type 22) and the port's online crossbar has the Replay Editor row off
        // (crossbar_menu.cpp online_row_enabled: the game goes on under the pause menu there); HOST (user, 2026-11-30: "player can open
        // replay editor while in a challenge"): Back is refused in an online round. HOST (user, 2026-12-11, "online freeplay"): with
        // Mods > Other "Online Replay Editor" on (default) it opens in online free roam (lobby / free skate), as the row does; the
        // game is held under it and the session sends the last sample again (online_play.hpp set_held_still). M: what TU3's MP
        // attribute 830C6118 value 22 (the online case it allows) is was not recovered. HOST (CE user, 2026-12-11: "it shouldn't exist
        // anywhere else online but in a freeskate"): ONLINE_FREESKATE only, as the crossbar row (an online challenge game's lobby has none).
        if(!crossbar_model->mode().variants.empty()){
            if(!crossbar_model->facts.online_replay_editor)return "online game (Mods > Other: Online Replay Editor is off)";
            if(crossbar_model->mode().key!="ONLINE_FREESKATE")return "online challenge game (the Replay Editor is in online free skate only)";
            if(crossbar_model->facts.online_round)return "online round (loading or running)";}
        if(entry_model.view==assets::MissionEntryModel::View::confirmation)return "challenge poster";      // G9 (ChallengeInfo state)
        if(end_challenge_active())return "end of challenge screen";                                        // G9 (FrontEndState_EndChallengeOptions)
        // INFERRED: the LB quick menu (hud2/hudphonelist) is the HUD-popup state 825EC0E8 sends input to alone (Back never reaches
        // 0x825EB998); its Back row is Reset All Props (main.cpp).
        if((buttons&XINPUT_GAMEPAD_LEFT_SHOULDER)!=0||(phone_list&&phone_list->is_open()))return "LB quick menu";
        if(replay_editor_.recorder.size()<150)return "fewer than 150 recorded frames (0x8250B8F8)";                    // G11: DataSysMan frames >= 0x96
        return nullptr;
    }
    // ==== demo player ==== the editor opened on the recording by the game (a played demo's clip at its end), as Back opens it.
    bool open_replay_editor(){
        if(!replay_editor_.screen||replay_active()||replay_editor_.recorder.empty())return false;
        if(!pause_fe->open_screen_alone("ReplayEditor"))return false;
        queue_fe_sound(0x394015B6u); // fe editor_select
        std::cout<<"DEMO_EDITOR open ("<<replay_editor_.recorder.size()<<" recorded frames, "<<replay_editor_.recorder.seconds()<<" s)\n";
        return true;
    }
    // ==== demo player ==== a demo's recorded frames (its track) in the editor in place of the game's recording: the editor (re)opens on
    // them. Nothing else of the game changes: leaving the editor gives the game's own recording back (Recorder::restore) and the game goes on.
    bool show_in_editor(std::vector<replay::Sample> frames){
        if(!replay_editor_.screen||frames.size()<2)return false;
        replay_editor_.recorder.load(std::move(frames));
        replay_editor_.model.seconds=replay_editor_.recorder.seconds();
        if(replay_active()){replay_editor_.screen->restart_take(); // the open editor: a fresh take on the new frames
            std::cout<<"DEMO_EDITOR open ("<<replay_editor_.recorder.size()<<" recorded frames, "<<replay_editor_.recorder.seconds()<<" s)\n";return true;}
        replay_editor_.closed();
        return open_replay_editor();
    }
    // ==== quick change ==== (user 2026-12-15: "a quick change thing in the edit skater menu, where It pulls up like a overlay it only allows
    // U to change your style stance posture trucks and wheels and gestures, no like clothing items") Edit Skaters > Quick Change opens Game
    // Settings' own screen on the host screen core:skater/quick over the Edit Skaters screen (the Filter popup's pattern: open_on +
    // push_overlay); B closes it. Its rows are Edit Skater's own riding rows in their retail order and steps (CreateSkaterScreen::step_value):
    // Skate Style's four gestures, Stance, Style and Posture, then the main menu's Truck Tightness and Wheel Stiffness. Each change saves
    // the record as Edit Skater's Finish does (record.txt, SKATER.P slot 0) and bumps quick_change_revision(): main.cpp applies it to the
    // riding skater.
    std::uint64_t quick_change_revision()const{return quick_change_revision_;}
    bool open_quick_change(){
        if(!options_||!cas_session().ensure_loaded()||cas_session().cac_slot!=0){std::cout<<"QUICK_CHANGE no skater record to change\n";return false;}
        register_quick_change_screen(); // (the mod manager clears the registry whenever a mod starts or stops)
        options_->open_on="core:skater/quick";
        if(!pause_fe->push_overlay("GameSettings")){options_->open_on.clear();std::cout<<"QUICK_CHANGE the settings screen could not be opened\n";return false;}
        return true;}
    void register_quick_change_screen(){
        auto& registry=assets::host_settings();
        std::erase_if(registry.screens,[](const assets::HostSettingsScreen& s){return s.key()=="core:skater/quick";});
        assets::HostSettingsScreen screen;
        screen.owner="core:skater";screen.id="quick";screen.title="Quick Change";screen.listed=false;
        using Record=assets::cac::Record;
        const auto add=[&](std::string title,std::function<std::string(const Record&)> text,std::function<void(Record&,int)> step,bool slider=false){
            assets::HostSettingRow row;row.title=std::move(title);row.slider=slider;
            if(slider)row.number=[text]{return std::atoi(text(cas_session().record).c_str());};
            else row.text=[this,text]{return localize_utf8(text(cas_session().record));};
            row.change=[this,step](int dir){
                auto& s=cas_session();
                step(s.record,dir);s.save_record();++quick_change_revision_;
                const auto& r=s.record;
                std::cout<<"QUICK_CHANGE stance "<<r.stance<<", style "<<r.style<<", posture "<<r.posture<<", truck "<<r.truck<<", wheel "<<r.wheel
                         <<", gestures "<<r.gestures[0]<<' '<<r.gestures[1]<<' '<<r.gestures[2]<<' '<<r.gestures[3]<<'\n';};
            screen.rows.push_back(std::move(row));};
        const auto wrap=[](int v,int dir,int n){return ((v+dir)%n+n)%n;};
        for(const auto& [slot,direction]:{std::pair{0,"Up"},std::pair{3,"Right"},std::pair{2,"Left"},std::pair{1,"Down"}}){ // the rows' slots (Skate Style's options 49..52)
            const auto k=static_cast<std::size_t>(slot);
            add(std::string("Gesture ")+direction,
                [k](const Record& r){const int g=r.gestures[k];return std::string(g>=0&&g<37?assets::CasSession::gestures()[static_cast<std::size_t>(g)].label:"#");},
                [k,wrap](Record& r,int dir){r.gestures[k]=wrap(r.gestures[k],dir,37);});}
        add(localize_utf8("ID_CAC_EDIT_STANCE"),[](const Record& r){return std::string(r.stance!=0?"ID_CAC_STANCE_REGULAR":"ID_CAC_STANCE_GOOFY");},
            [](Record& r,int){r.stance=r.stance==0?1:0;});
        add(localize_utf8("ID_CAC_EDIT_STYLE"),[](const Record& r){static constexpr std::array<const char*,4> k{"ID_CAC_LABEL_STYLE_NORMAL","ID_CAC_LABEL_STYLE_LOOSE","ID_CAC_LABEL_STYLE_GONZO","ID_CAC_LABEL_STYLE_AGGRESSIVE"};
                return std::string(r.style>=0&&r.style<4?k[static_cast<std::size_t>(r.style)]:"#");},
            [wrap](Record& r,int dir){r.style=wrap(r.style,dir,4);});
        add(localize_utf8("ID_CAC_EDIT_POSTURE"),[](const Record& r){static constexpr std::array<const char*,4> k{"ID_CAC_LABEL_POSTURE_1","ID_CAC_LABEL_POSTURE_2","ID_CAC_LABEL_POSTURE_3","ID_CAC_LABEL_POSTURE_4"};
                return std::string(r.posture>=0&&r.posture<4?k[static_cast<std::size_t>(r.posture)]:"#");},
            [wrap](Record& r,int dir){r.posture=wrap(r.posture,dir,4);});
        // the sliders: 0..1 in tenths, shown 0..10 (the text is the slider's number)
        add(localize_utf8("ID_CAC_LABEL_TRUCK_TIGHTNESS"),[](const Record& r){return std::to_string(std::lround(r.truck*10.f));},
            [](Record& r,int dir){r.truck=std::clamp(r.truck+.1f*static_cast<float>(dir),0.f,1.f);},true);
        add(localize_utf8("ID_CAC_LABEL_WHEEL_STIFFNESS"),[](const Record& r){return std::to_string(std::lround(r.wheel*10.f));},
            [](Record& r,int dir){r.wheel=std::clamp(r.wheel+.1f*static_cast<float>(dir),0.f,1.f);},true);
        registry.screens.push_back(std::move(screen));
        ++registry.revision;}
    // ==== foreign cosmetics ==== the Filter popup's screen: one On / Off row per source of Edit Skater's items (CasSession::shown). A source
    // the player has no items of (Skate 2 / Skate 1 not set up, no cosmetics pack) says "Not found"; the last source that has items stays on.
    static void register_cas_filter_screen(){
        auto& registry=assets::host_settings();
        if(registry.find("core:cas/filter")>=0)return;
        assets::HostSettingsScreen screen;
        screen.owner="core:cas";screen.id="filter";screen.title="Filter Items";screen.listed=false; // key "core:cas/filter"
        for(std::size_t k=0;k<assets::cosmetic_source_count;++k){
            const auto source=static_cast<assets::CosmeticSource>(k);
            assets::HostSettingRow row;
            row.title=assets::cosmetic_source_title(source);
            row.select_toggles=true;
            row.text=[source]{const auto& s=cas_session();return std::string(!s.has.has(source)?"Not found":s.shown.has(source)?"On":"Off");};
            row.change=[source](int){auto& s=cas_session();if(s.has.has(source))s.set_source(source,!s.shown.has(source));};
            screen.rows.push_back(std::move(row));
        }
        { // ==== both genders ==== (HOST, user 2026-12-16) Merchandise lists the other gender's items too; off at every Edit Skater start
            assets::HostSettingRow row;
            row.title="Both Genders";
            row.select_toggles=true;
            row.text=[]{return std::string(cas_session().fe.both_genders?"On":"Off");};
            row.change=[](int){auto& s=cas_session();s.fe.both_genders=!s.fe.both_genders;++s.filter_revision;};
            screen.rows.push_back(std::move(row));
        }
        registry.screens.push_back(std::move(screen));
        ++registry.revision;
    }
    // ==== demo render ==== the Render Video settings (Game Settings' host screen core:demo/render) over the editor; B there
    // closes them and the editor is current again. While they are up the editor gets no pad and the front end gets it.
    bool open_render_settings(){
        if(!options_||!replay_active())return false;
        options_->open_on="core:demo/render";
        render_over_editor_=pause_fe->push_overlay("GameSettings");
        std::cout<<"DEMO_EDITOR render settings "<<(render_over_editor_?"open":"could not open")<<'\n';
        return render_over_editor_;
    }
    // (user 2026-12-06: "there still a bug where it get stuck at the end of rendering") The settings close as the render starts: B on
    // their page only went back a page and left them up, so the editor got no pad when the render was over and its "Video saved"
    // popup could not be answered with A. Popped from the front end now; B as before where that cannot be done.
    void close_render_settings(){
        if(!render_over_editor_)return;
        if(pause_fe->pop_overlay("GameSettings"))render_over_editor_=false;
        else if(options_&&options_->is_open())pause_fe->input(assets::FeInput::back);
        if(!(options_&&options_->is_open()))render_over_editor_=false;
    }
    bool render_settings_open()const{return render_over_editor_;}
    // ==== controller cam ==== (replay/editor controller_cam.hpp) the controller drawn over the replay with the inputs of the tick on
    // screen: which one (the editor's menu, Render Video's copy), the inputs (main.cpp sets them each frame; none = not drawn) and
    // why it cannot be drawn ("" = it can).
    void set_controller_skin(replay::ControllerSkin skin){controller_skin_=skin;}
    replay::ControllerSkin controller_skin()const{return controller_skin_;}
    void set_controller_input(std::optional<replay::ControllerInput> input){controller_input_=input;}
    // A video rendered with no HUD but a controller: the UI layer holds the controller only.
    void set_controller_only(bool on){controller_only_=on;}
    // ==== TAS controller cam ==== the controller's bottom edge (clip space, y down) while the TAS editor covers the screen's lower part
    void set_controller_bottom(std::optional<float> bottom){controller_bottom_=bottom;}
    std::string controller_cam_problem(replay::ControllerSkin skin)const{
        if(skin==replay::ControllerSkin::off||controller_cam_.ready(skin))return {};
        return "The "+std::string(replay::controller_skin_name(skin))+" controller cannot be drawn: "+controller_cam_source_;
    }
    // One rendered frame with the editor open (EditorHost::frame); the editor leaving closes the pause stack under it.
    void replay_frame(DebugViewer& viewer,const XINPUT_GAMEPAD& g,bool has_pad,double seconds){
        replay::Pad pad{};
        if(render_over_editor_&&!(options_&&options_->is_open()))render_over_editor_=false;
        if(has_pad&&!render_over_editor_)pad={g.wButtons,g.bLeftTrigger,g.bRightTrigger,g.sThumbLX,g.sThumbLY,g.sThumbRX,g.sThumbRY};
        replay_editor_.covered=render_over_editor_; // ==== replay studio ==== Render Video's settings over the Advanced Editor
        if(replay_editor_.frame(viewer,pad,seconds,replay_trace_)&&pause_fe->active())pause_fe->toggle(); // Flow 145
    }
    bool replay_trace_=false; // --replay-trace: one line per presented editor frame

    // ==== pause submenus ==== On Screen Help feeds: the Manual Meter per game frame (balance = -right stick Y).
    void manual_meter_tick(float balance,bool in_manual,bool on_ground,double dt){if(manual_meter_)manual_meter_->feed(balance,in_manual,on_ground,dt);}
    // ==== trick analyzer ==== TU3's Trick Analyzer (assets/trick_analyzer.hpp, research/TRICK_ANALYZER.md), fed once per game tick:
    // 1. trick_analyzer_input: GameInputManager::Update 82696030 for the UI player: the right stick as the recognisers saw it
    //    (UpdateInput 826962D8 history) and their matches (the 16 slots), the 180-tick clear; a reset clears the HUD data.
    // 2. trick_analyzer_begun for each scorable that began this tick (cMsgTrickBegun, GenerateScoringMessages 82DF0878 -> 82693EA0).
    // 3. trick_analyzer_tick: the HUD component (Tick 0x82669950, the trail reveal of 0x82669A08).
    void trick_analyzer_input(const std::array<float,2>& sample,std::span<const std::string> matches){
        if(trace_analyzer_)for(const auto& m:matches)std::cout<<"TRICK_ANALYZER match "<<m<<" tick "<<analyzer_input_.now()+1<<(settings_.trick_analyzer?"":" (analyzer off)")<<'\n';
        if(analyzer_input_.tick(sample,matches,settings_.trick_analyzer)&&trick_analyzer_){trick_analyzer_->reset_data();
            if(trace_analyzer_)std::cout<<"TRICK_ANALYZER reset tick "<<analyzer_input_.now()<<'\n';}
    }
    // `identifier`: the begun scorable's native trick identifier (= its scoring_trick name); `regular_stance`: the skater's
    // is_regular_stance (animation PhysOut +0x9E); `started_switched`: the scorable's switched flag (+0xB3); `maps`: does a
    // gesture pattern map to that trick in any GestureTrickMapping group.
    void trick_analyzer_begun(std::string_view identifier,bool regular_stance,bool started_switched,const assets::TrickAnalyzerInput::Maps& maps){
        const auto samples=analyzer_input_.trick_begun(identifier,maps,settings_.trick_analyzer);
        if(trace_analyzer_&&!samples)std::cout<<"TRICK_ANALYZER begun "<<identifier<<" tick "<<analyzer_input_.now()<<": no recorded gesture maps to it\n";
        if(!samples||!trick_analyzer_)return;
        // SetTrick 8266B560: TrickScoringSettings(trick) -> scoring_trick TrickButtonInputs[0] (58 / 59 -> 0) -> gFETrickGuideGestures;
        // a trick without a scoring_trick record keeps the previous art.
        std::optional<std::string> gesture;
        if(const auto input=trick_first_input(identifier))gesture=assets::TrickAnalyzerHud::gesture_name(*input);
        // cMsgTrickBegun +28 = is_regular_stance ? started_switched : !started_switched (82DF0B78..0B9C); 82693EA0 passes
        // isRegular = (+28 == 0) to SetTrick: the art follows the effective stance (regular XOR switch); fakie does not change
        // it (nollie tricks carry their own gesture).
        const bool flag28=regular_stance?started_switched:!started_switched;
        trick_analyzer_->set_trick(*samples,gesture,!flag28);
        if(trace_analyzer_){
            std::cout<<"TRICK_ANALYZER trick "<<identifier<<" tick "<<analyzer_input_.now()<<" samples "<<samples->size()<<" vertices "
                     <<trick_analyzer_->trail_vertices()<<" gesture "<<(trick_analyzer_->gesture().empty()?"-":trick_analyzer_->gesture())
                     <<" regular_stance "<<regular_stance<<" switched "<<started_switched<<" isRegular "<<!flag28;
            if(!samples->empty())std::cout<<" oldest "<<samples->back()[0]<<','<<samples->back()[1]<<" newest "<<samples->front()[0]<<','<<samples->front()[1];
            std::cout<<'\n';}
    }
    void trick_analyzer_tick(){
        if(!trick_analyzer_)return;
        const bool was=trick_analyzer_->trail_complete();
        trick_analyzer_->game_tick();
        if(trace_analyzer_&&trick_analyzer_->trail_complete()&&!was)std::cout<<"TRICK_ANALYZER drawn "<<trick_analyzer_->trail_vertices()<<" vertices, gesture "
            <<(trick_analyzer_->gesture().empty()?"-":trick_analyzer_->gesture())<<" isRegular "<<trick_analyzer_->regular()<<" tick "<<analyzer_input_.now()<<'\n';
    }
    void set_trick_analyzer_trace(bool on){trace_analyzer_=on;}
    const assets::GameSettings& game_settings()const{return settings_;}
    void report_submenus()const{
        auto report=[](const assets::RetailScreen& s){std::cout<<"SUBMENU "<<s.name()<<" missing native calls:";for(const auto& m:s.missing())std::cout<<' '<<m;std::cout<<'\n';
            for(const auto& e:s.events)std::cout<<"SUBMENU "<<s.name()<<" event "<<e<<'\n';
            if(s.player())for(const auto& w:s.player()->warnings())std::cout<<"SUBMENU "<<s.name()<<" warning "<<w<<'\n';
            if(s.trace_log&&s.is_open())for(const auto& t:s.tree())std::cout<<"SUBMENU "<<s.name()<<" tree "<<t<<'\n';};
        for(const auto& s:submenus_)report(*s);
        if(credits_)report(*credits_);
        if(calibration_)report(*calibration_);
        if(manual_meter_)report(*manual_meter_);
        if(trick_analyzer_)report(*trick_analyzer_);
        if(object_dropper_)report(*object_dropper_);
        if(park_setup_)report(*park_setup_);
        if(my_parks_)report(*my_parks_);
        if(save_park_)report(*save_park_);
        if(cheat_entry_)report(*cheat_entry_);
        if(name_entry_)report(*name_entry_);
        if(demo_name_entry_)report(*demo_name_entry_);
        if(replay_name_entry_)report(*replay_name_entry_);
        if(import_skater_)report(*import_skater_);
        if(create_skater_)report(*create_skater_);
    }
    bool can_reuse_for(const PauseMenuOptions& o)const{return (!o.mission_entries||bool(entry_screen))&&roster_unlocks_==o.unlocked_skater_recipes&&roster_all_==o.all_skaters;}
    void prepare_mode(std::string_view mode){
        // ==== Call Skater ==== only a stack that is up: a screen still playing its outro (Call Skater leaving the set) left the
        // front end closed, where toggle() would open the crossbar (and the arrival's --menu-open toggle then closed it again)
        if(std::exchange(keep_crossbar_,false))pause_fe->hold_pause_blur(); // ==== trick guide ==== a Trick Guide return keeps the crossbar (blurred again)
        else if(pause_fe->active()&&!pause_fe->closed())pause_fe->toggle();
        if(crossbar_model->mode().key!=mode){
            const auto progress=crossbar_model->progression;const auto facts=crossbar_model->facts;
            *crossbar_model=assets::CrossbarMenuModel(*crossbar_tables,pause_localization.get(),std::string(mode));
            crossbar_model->progression=progress;crossbar_model->facts=facts;
        }
        loading_outro=false;previous_buttons=0;
        trick_display_hidden_=false;if(hud_abd_)hud_abd_->show(false); // ==== Party Play ==== a party's HUD switches end with its scene
        if(hud_throwmes_)hud_throwmes_->reset();if(hud_dpo_)hud_dpo_->show(false);if(hud_homscoring_)hud_homscoring_->show(false);
    }
    assets::SpawnSkaterScreen* spawn_skater_screen()const{return spawn_skater.get();}
    assets::SpawnSkaterModel& spawn_skater_model(){return spawn_model;}
    // ==== cheat codes ==== a character unlocked while this menu is up (deadspacetoo: Unlock(1, "z_legend")): its roster row joins the
    // Spawn Skater list in its group, by name, as the load-time build above would place it (TU3 rebuilds the list from the unlocks
    // whenever the picker opens). False when it is already listed or not in the roster.
    bool add_unlocked_skater(const std::string& recipe){
        for(const auto& r:spawn_model.rows)if(!r.header&&r.recipe==recipe)return false;
        skate3::io::ifstream roster(freeplay_roster_path());
        for(std::string line;std::getline(roster,line);){
            if(!line.empty()&&line.back()=='\r')line.pop_back();
            std::vector<std::string> fields;std::istringstream stream(line);for(std::string field;std::getline(stream,field,'|');)fields.push_back(std::move(field));
            if(fields.size()!=6||fields[1]!=recipe)continue;
            std::u16string fallback;for(char c:fields[1])fallback.push_back(static_cast<char16_t>(static_cast<unsigned char>(c)));
            assets::SpawnSkaterModel::Row row;row.recipe=fields[1];row.regular_stance=fields[4]=="1";
            row.name=pause_localization?pause_localization->find(fields[2]).value_or(fallback):fallback;
            row.enabled=skate3::io::exists(resolve_demo_asset(std::filesystem::path("private/npcs/pros_f")/(row.recipe+".s3skater")));
            // ==== smaller exe ==== no converted bundle (the playtest no longer packs private/npcs/pros_f): his marquee.big recipe, as
            // the load-time rows test it (the deck viewer builds him from it)
            if(!row.enabled&&!call_skater_marquee_path_.empty()){
                if(!call_skater_marquee_)try{call_skater_marquee_=std::make_unique<assets::BigArchive>(call_skater_marquee_path_);}
                    catch(const std::exception& e){std::cout<<"FREEPLAY_ROSTER marquee.big unreadable: "<<e.what()<<'\n';}
                row.enabled=call_skater_marquee_&&call_skater_marquee_->find("data/content/recipe/marquee/"+row.recipe+".xml");
            }
            const std::u16string title=fields[0]=="pro"?u"Pro Skaters:":u"Other Skaters:";
            auto& rows=spawn_model.rows;
            auto header=std::find_if(rows.begin(),rows.end(),[&](const auto& r){return r.header&&r.name==title;});
            if(header==rows.end()){ // a new group: pros before others
                auto at=rows.end();
                if(fields[0]=="pro")at=std::find_if(rows.begin(),rows.end(),[](const auto& r){return r.header&&r.name==u"Other Skaters:";});
                at=rows.insert(at,{"",title,true,false});
                rows.insert(at+1,std::move(row));
            } else {
                auto at=header+1;
                while(at!=rows.end()&&!at->header&&at->name<row.name)++at;
                rows.insert(at,std::move(row));
            }
            // the same sorted list saved_character_unlocks gives the next load (can_reuse_for compares them)
            if(const auto at=std::lower_bound(roster_unlocks_.begin(),roster_unlocks_.end(),recipe);at==roster_unlocks_.end()||*at!=recipe)roster_unlocks_.insert(at,recipe);
            return true;
        }
        return false;
    }
    bool take_resume_career_request(){return pause_fe->take_resume_career_request();}
    void request_resume_career(){pause_fe->request_resume_career();} // test hook (SKATE3_SCENE_INPUT resume_career)
    std::string take_challenge_action(){return pause_fe->take_challenge_action();} // ==== career chain ====
    // ==== online ==== In an online game the crossbar is TU3's online mode (ONLINE_FREESKATE / ONLINE_CHALLENGE: Online Challenge
    // Map, Start Challenge, Player List, Quit Session ...); out of it, the mode it had before. Changed only while the pause
    // stack is closed. `mode` empty: not in an online game.
    std::string take_online_action(){if(!online_host_action_.empty())return std::exchange(online_host_action_,{});return pause_fe->take_online_action();}
    std::string online_host_action_; // Host Actions' sub-option ("HostPrivacy", "HostCustomPhysics", "CopyLobbyCode")
    // ==== EA Nation sign-in ==== whether the Online Challenge Map row may open its screen now (PauseFrontEnd::online_map_ready)
    void set_online_map_ready(std::function<bool()> ready){pause_fe->online_map_ready=std::move(ready);}
    // The Challenge Map screen is about to open (true: by the Online Challenge Map row): the host fills its listings.
    void set_map_opening(std::function<void(bool online)> opening){pause_fe->map_opening=std::move(opening);}
    // ==== replay editor online ==== Mods > Other "Online Replay Editor" (config.ini online_replay_editor): the online Create >
    // Replay Editor row and Back in online free roam. The rows change only while no FE state is up (as set_online_mode).
    void set_online_replay_editor(bool on){
        if(crossbar_model->facts.online_replay_editor==on||(pause_fe->active()&&!pause_fe->closed()))return;
        crossbar_model->facts.online_replay_editor=on;
        if(!crossbar_model->mode().variants.empty()){const std::string mode=crossbar_model->mode().key;crossbar_model->set_mode(mode);} // the rows changed
    }
    // ==== replay editor online ==== a round is loading: the editor leaves as its quit popup's Yes does (the pause stack closes,
    // the recording is cleared) and the game goes on into the round. False: it was not open.
    bool close_replay_editor(){
        if(!replay_active())return false;
        pause_fe->toggle();
        std::cout<<"REPLAY_EDITOR closed by the game (an online round is loading)\n";
        return true;
    }
    void set_online_mode(std::string_view mode,bool host,bool round,bool is_private=false,bool can_leave=false){ // can_leave: the Leave Challenge row
        if(pause_fe->active()&&!pause_fe->closed())return;
        crossbar_model->facts.online_private=is_private;
        const bool online_now=!crossbar_model->mode().variants.empty();
        if(mode.empty()){
            if(online_now){crossbar_model->set_mode(offline_mode_.empty()?std::string_view("FreePlay"):std::string_view(offline_mode_));std::cout<<"FE crossbar mode "<<crossbar_model->mode().key<<" (offline)\n";}
            return;
        }
        if(crossbar_model->mode().key!=mode){
            if(!crossbar_tables->mode(mode))return; // tables without the online modes: the menu stays as it is
            if(!online_now)offline_mode_=crossbar_model->mode().key;
            crossbar_model->set_mode(mode);
            std::cout<<"FE crossbar mode "<<crossbar_model->mode().key<<" (online)\n";
        }
        if(crossbar_model->facts.online_host!=host||crossbar_model->facts.online_round!=round||crossbar_model->facts.online_leave!=can_leave){
            crossbar_model->facts.online_host=host;crossbar_model->facts.online_round=round;crossbar_model->facts.online_leave=can_leave;
            crossbar_model->set_mode(mode); // the rows changed: back to the first row
        }
    }
    // ==== online 0.3.6 ==== the host's Challenge Options (lobby) and End Challenge (an Infinite Rounds battle in play) rows
    // and the host's lobby code under Host Actions (0: none)
    void set_online_host_rows(bool options,bool end,std::uint32_t code,int custom_physics){ // custom_physics: Host Actions' Allow (0) / Disable (1) Custom Physics line, -1 none
        if(pause_fe->active()&&!pause_fe->closed())return;
        crossbar_model->facts.online_custom_physics=custom_physics;
        crossbar_model->facts.online_code=code;crossbar_model->facts.online_code_copied=false; // the menu is down: "- Copied" goes
        if(crossbar_model->facts.online_options==options&&crossbar_model->facts.online_end==end)return;
        crossbar_model->facts.online_options=options;crossbar_model->facts.online_end=end;
        if(!crossbar_model->mode().variants.empty()){const std::string mode=crossbar_model->mode().key;crossbar_model->set_mode(mode);} // the rows changed
    }
    // ==== Better Party Play ==== an Infinite Rounds Spot Battle in play: "#Party Play"'s End Challenge row (set while the menu is down)
    void set_party_end_row(bool end){
        if(pause_fe->active()&&!pause_fe->closed())return;
        if(crossbar_model->facts.party_end==end)return;
        crossbar_model->facts.party_end=end;
        if(crossbar_model->mode().key=="#Party Play"){const std::string mode=crossbar_model->mode().key;crossbar_model->set_mode(mode);} // the rows changed
    }
    // ==== EA Nation sign-out ==== signed in or not: the Options tab's SignIn row reads Sign in to / Sign out of EA Nation
    // (CrossbarMenuModel::option_name). Only the label changes, so it is set while the menu is up too: the open column's row
    // names are drawn again in place.
    void set_online_signed_in(bool on){
        if(crossbar_model->facts.online_signed_in==on)return;
        crossbar_model->facts.online_signed_in=on;
        if(crossbar&&crossbar->is_open())crossbar->refresh_row_labels();
    }
    // ==== update check ==== the Options tab's Check for Updates row's subtext (the version, or "Checking ..."), drawn again in place
    void set_version_text(std::string text){
        if(crossbar_model->facts.version_text==text)return;
        crossbar_model->facts.version_text=std::move(text);
        if(crossbar&&crossbar->is_open())crossbar->refresh_row_labels();
    }
    // ==== Better Party Play ==== the built-in mod's switch for the Party Play setup screen (1 player, The Legend)
    void set_party_play_plus(bool on){if(party_setup_)party_setup_->party_plus=on;party_better_=on;set_party_edit_skater(on);}
    // Edit Skaters' player name is the online name (TeamManagementScreen::online_name / rename_online; main.cpp sets these)
    std::function<std::string()> online_name;
    std::function<bool(const std::string&)> rename_online;
    // ==== Better Party Play ==== the "#Party Play" pause menu's Create tab (the one with the Replay Editor) gets Edit Skaters (MyCareerTeam,
    // the career pause menu's row) at its top; Finish in Edit Skater returns to the same event (main.cpp keeps the party arguments). HOST.
    bool party_edit_skater_=false;
    void set_party_edit_skater(bool on){
        if(!crossbar_tables||on==party_edit_skater_)return;
        for(auto& mode:crossbar_tables->modes){if(mode.key!="#Party Play")continue;
            for(auto& tab:mode.tabs){auto& items=tab.items;
                if(std::find(items.begin(),items.end(),std::string("ReplayEditor"))==items.end())continue;
                const auto it=std::find(items.begin(),items.end(),std::string("MyCareerTeam"));
                if(on&&it==items.end())items.insert(items.begin(),"MyCareerTeam");
                if(!on&&it!=items.end())items.erase(it);}}
        party_edit_skater_=on;}
    // ==== Better Party Play ==== the setup's choices for the travel request (-1 / 0 = none), and each 1-Up's number of rounds.
    int party_play_physics()const{return party_play_physics_;}   // 0 Easy, 1 Normal, 2 Hardcore
    int party_play_round()const{return party_play_round_;}       // 1-based; 0 All Rounds; -1 a Spot Battle's Infinite Rounds
    int party_play_cutscenes()const{return party_play_cutscenes_;} // 1 on, 0 off
    std::function<int(const std::string&)> party_round_count;
    // The saved choices: the built-in mod's own storage (local/mod-data/party-play-plus/storage.txt, its "key<TAB>n:value" lines), so
    // the difficulty and the cutscene switch are kept between sessions. HOST.
    static std::filesystem::path party_storage_path(){return std::filesystem::path("local")/"mod-data"/"party-play-plus"/"storage.txt";}
    static std::map<std::string,std::string> read_party_storage(){
        std::map<std::string,std::string> out;skate3::io::ifstream f(party_storage_path());
        for(std::string line;std::getline(f,line);){if(!line.empty()&&line.back()=='\r')line.pop_back();const auto tab=line.find('\t');if(tab!=std::string::npos)out[line.substr(0,tab)]=line.substr(tab+1);}
        return out;}
    static int party_saved(const std::string& key,int fallback){
        const auto all=read_party_storage();const auto it=all.find(key);
        return it!=all.end()&&it->second.size()>2&&it->second[0]=='n'?std::atoi(it->second.c_str()+2):fallback;}
    // The mod page's Cutscenes switch (its "b:0|1" value; an older "n:" one counts too). On unless switched off.
    static bool party_cutscenes_on(){
        const auto all=read_party_storage();const auto it=all.find("cutscenes");
        if(it==all.end()||it->second.size()<3)return true;
        return it->second[2]!='0';}
    // ==== demo files v2: Party Play ==== switches pinned for this process (--party-flag KEY=0|1: a played demo's header), over the storage
    static std::map<std::string,bool>& party_flag_overrides(){static std::map<std::string,bool> overrides;return overrides;}
    // ==== Better Party Play ==== one of the mod's switches ("b:0|1"): "countdown" (the 3-2-1 kept, off unless switched on), "press_a"
    // (the ready screen between turns, on unless switched off), "show_boxes" (a Spot Battle's scoring boxes drawn, off unless switched on). `fallback` when the key is not stored.
    static bool party_flag(const std::string& key,bool fallback){
        if(const auto o=party_flag_overrides().find(key);o!=party_flag_overrides().end())return o->second; // a played demo's (--party-flag)
        const auto all=read_party_storage();const auto it=all.find(key);
        if(it==all.end()||it->second.size()<3||!it->second.starts_with("b:"))return fallback;
        return it->second[2]!='0';}
    // ==== Better Party Play ==== the mod page's Names (its "name1".."name4" text values, "s:<name>"): "" where none is set.
    static std::array<std::string,4> party_names(){
        const auto all=read_party_storage();std::array<std::string,4> out;
        for(std::size_t i=0;i<out.size();++i)if(const auto it=all.find("name"+std::to_string(i+1));it!=all.end()&&it->second.starts_with("s:"))out[i]=it->second.substr(2);
        return out;}
    // One key of the mod's storage, as the mod writes it ("n:<number>", "b:0|1", "s:<text>"); "" removes the key.
    static void party_store(const std::string& key,const std::string& value){
        auto all=read_party_storage();if(value.empty())all.erase(key);else all[key]=value;
        std::error_code ec;skate3::io::create_directories(party_storage_path().parent_path(),ec);
        skate3::io::ofstream f(party_storage_path());for(const auto& [k,v]:all)f<<k<<'\t'<<v<<'\n';}
    static void party_save(const std::string& key,int value){party_store(key,"n:"+std::to_string(value));}
    bool in_spawn_skater()const{return pause_fe->in_spawn_skater();}
    bool in_crossbar()const{return pause_fe->in_crossbar();}
    void open_spawn_picker(){pause_fe->open_spawn_picker();}
    void toggle() { pause_fe->toggle(); }
    // ==== pause menu ==== HOST test aid SKATE3_CROSSBAR_ROWS=1: each time the crossbar opens (or its mode changes while open), its mode,
    // tabs and rows, "(off)" after a greyed one. A hidden scripted run's frame can freeze on an arrival; this shows the menu anyway.
    void log_crossbar_rows(){
        static const bool on=[]{char* e=nullptr;std::size_t n=0;const bool v=_dupenv_s(&e,&n,"SKATE3_CROSSBAR_ROWS")==0&&e&&*e=='1';std::free(e);return v;}();
        if(!on)return;
        if(crossbar_tables&&!std::exchange(crossbar_tables_logged_,true)) // once: every mode's tabs as TU3's tables give them
            for(const auto& mode:crossbar_tables->modes){
                std::ostringstream s;
                s<<"CROSSBAR_TABLE "<<mode.key<<':';
                for(const auto& tab:mode.tabs){s<<" ["<<tab.category<<']';for(const auto& item:tab.items)s<<' '<<item;}
                std::cout<<s.str()<<'\n';
            }
        const bool open=pause_fe->active()&&!pause_fe->closed();
        const std::string key=open?crossbar_model->mode().key:std::string();
        if(key==crossbar_rows_logged_)return;
        crossbar_rows_logged_=key;
        if(!open)return;
        std::ostringstream s;
        s<<"CROSSBAR_ROWS "<<key<<':';
        for(int m=0;m<crossbar_model->num_menus();++m){
            s<<" ["<<crossbar_model->menu_icon_name(m)<<']';
            for(int o=0;o<crossbar_model->num_options(m);++o){
                const auto* item=crossbar_model->option_item(o,m);
                s<<' '<<(item?item->name:std::string("?"))<<(crossbar_model->item_enabled(o,m)?"":"(off)");
            }
        }
        std::cout<<s.str()<<'\n';
    }
    std::string crossbar_rows_logged_;
    bool crossbar_tables_logged_=false;
    void update_for_test(double seconds){update_custom_fonts();update_hud_style();update_hud_edge();pause_fe->update(seconds);update_name_box_preview(seconds);}
    // test hook (mods_check): one frame of the now-playing card alone, as render() draws it (==== Movable HUD ==== its place)
    void now_playing_frame_for_test(double seconds,std::vector<render::UiVertex>& v,std::vector<render::UiBatch>& b){
        if(chyron){chyron->update(seconds);chyron->render(v,b);}}
    // ==== mods list ==== (render_mod_list below)
    float ui_width() const { const auto s=assets::apt_screen(); return s.width&&s.height?720.f*static_cast<float>(s.width)/static_cast<float>(s.height):1280.f; }
    void set_mod_list_icons(bool icons,std::function<void(bool)> save){if(mods_)mods_->set_mod_list_icons(icons,std::move(save));}
    // The mouse on the list (UI units, 720 high; from main.cpp before frame()): over an entry highlights it once the cursor moves, a click
    // opens it, the wheel scrolls a line a notch, the buttons at the bottom and the scroll arrows click. Hit boxes are last frame's.
    void mods_mouse(std::optional<std::array<float,2>> at,bool down,float wheel){
        const bool pressed=down&&!mods_mouse_down_;
        mods_mouse_down_=down;
        bool moved=at&&(!mods_mouse_at_||std::abs((*at)[0]-(*mods_mouse_at_)[0])+std::abs((*at)[1]-(*mods_mouse_at_)[1])>.5f);
        mods_mouse_at_=at;
        if(random_picker_.open&&pause_fe->active()&&!searching()){random_picker_mouse(at,pressed,moved,wheel);return;} // ==== Custom Selection ====
        if(!mods_||!mods_layout_.shown||!pause_fe->active()||!mods_->mod_list())return;
        if(wheel!=0.f){mods_scroll_-=wheel>0.f?std::max(1,static_cast<int>(std::lround(wheel))):-std::max(1,static_cast<int>(std::lround(-wheel)));mods_scroll_by_mouse_=true;moved=false;}
        if(!at)return;
        const auto inside=[&](const std::array<float,4>& r){return (*at)[0]>=r[0]&&(*at)[0]<=r[2]&&(*at)[1]>=r[1]&&(*at)[1]<=r[3];};
        for(const auto& [index,box]:mods_layout_.entries)if(inside(box)){
            if(moved||pressed)mods_->mod_list_hover(index);
            if(pressed)mods_->mod_list_open(index);
            return;}
        if(!pressed)return;
        for(const auto& [what,box]:mods_layout_.buttons)if(inside(box)){
            if(what=="A")input(assets::FeInput::select);
            else if(what=="Y")mods_->mod_list_toggle_view();
            else if(what=="B")input(assets::FeInput::back);
            else if(what=="up"){--mods_scroll_;mods_scroll_by_mouse_=true;}
            else if(what=="down"){++mods_scroll_;mods_scroll_by_mouse_=true;}
            return;}
    }
    // ==== PB Leaderboard ==== (pb_overlay.hpp) the overlay of the session's scores over the game: Tab (main.cpp), the PBs row of the
    // "#Party Play" and online pause menus, the PBs list of the Party Play map, the mod page's Open PB Leaderboard. While it is open the
    // pad is its (frame(): up / down on the D-pad and the left stick, A, B, Y; Start closes it) and main.cpp keeps the pad from the skater.
    bool pb_is_open()const{return pb_.is_open();}
    PbOverlay& pb_overlay(){return pb_;}
    void pb_open(std::string key={}){if(pause_fe->active())pause_fe->toggle();pb_.open(std::move(key));}
    void pb_open_sessions(){if(pause_fe->active())pause_fe->toggle();pb_.open_sessions();}
    void pb_close(){pb_.close();}
    // main.cpp, every frame: the mod runs (the PBs rows and Tab), the session being played now ("" none)
    void set_pb_state(bool available,std::string session){
        pb_available_=available;pb_session_=std::move(session);
        crossbar_model->facts.pbs_available=available;
        if(!available)pb_.close();}
    bool pb_available()const{return pb_available_;}
    void pb_mouse(std::optional<std::array<float,2>> at,bool down,float wheel){pb_.mouse(at,down,wheel);}
    // ==== mouse ==== (menu_mouse.hpp) the game's own menus by the mouse, from where their parts drew last frame: main.cpp before
    // frame(), the cursor in UI units (720 high), the buttons held, the wheel. Not under a typed entry, the Mods list or the PB overlay
    // (they have their own) or the Replay Editor (it reads the pad itself).
    // A screen over the game that reads the pad itself (a challenge's start card: main.cpp's `pad_menu`; results, rewards, Party Play's
    // ready screen and popups, Free Play's options): its clicks become pad presses (take_mouse_pad), one every other frame.
    void menu_mouse(std::optional<std::array<float,2>> at,bool left,bool right,float wheel,bool pad_menu=false){
        const bool fe=pause_fe->active();
        pad_menu=!fe&&(pad_menu||(party_start_&&party_start_->is_open())||(throwdown_results_&&throwdown_results_->is_open())||(end_popup_&&end_popup_->is_open())
                      ||reward_summary_active()||milestone_unlock_active()||teammate_unlock_active()||freeskate_open());
        std::optional<std::array<float,2>> clip;
        if(at)clip=std::array{2.f*(*at)[0]/ui_width()-1.f,(*at)[1]/360.f-1.f};
        if((!fe&&!pad_menu)||typing()||mods_layout_.shown||random_picker_.open||pb_.is_open()||(replay_active()&&!render_over_editor_)||(cas_open()&&create_skater_->pointer_on_slider())){ // (Edit Skater's colour bars: its own)
            menu_mouse_.reset(clip,left,right);return;}
        if(button_letters_for_!=fe_images.size()){button_letters_for_=fe_images.size();button_letters_.clear(); // a button picture's slot -> its name ("A", "R_Bumper" ...)
            for(const auto& [name,image]:fe_images)if(name.starts_with("button_")&&name.ends_with(".Texture"))button_letters_[image.slot]=name.substr(7,name.size()-15);}
        const auto letter=[this](std::uint32_t slot){const auto i=button_letters_.find(slot);return i==button_letters_.end()?std::string():i->second;};
        using A=MenuMouse::Act;using K=assets::FeInput;
        auto drawn=assets::apt_drawn();drawn.insert(drawn.end(),host_drawn_.begin(),host_drawn_.end()); // (the host's settings grid too)
        for(const auto& o:menu_mouse_.frame(drawn,clip,left,right,wheel,letter)){
            std::optional<K> in;
            switch(o.act){
            case A::up:in=K::up;break;case A::down:in=K::down;break;case A::left:in=K::left;break;case A::right:in=K::right;break;
            case A::select:in=K::select;break;case A::back:in=K::back;break;case A::tab_next:in=K::tab_next;break;case A::tab_previous:in=K::tab_previous;break;
            case A::button:{ // a prompt's picture: the pad button it names
                static const std::map<std::string,K,std::less<>> by_name{{"A",K::select},{"B",K::back},{"X",K::option},{"Y",K::legend},
                    {"L_Bumper",K::tab_previous},{"R_Bumper",K::tab_next},{"L_Trigger",K::tab_previous},{"R_Trigger",K::tab_next},{"LT",K::tab_previous},{"RT",K::tab_next}};
                if(const auto i=by_name.find(o.button);i!=by_name.end())in=i->second;
                break;}
            }
            std::cout<<"MENU_MOUSE "<<static_cast<int>(o.act)<<(o.button.empty()?"":" "+o.button)<<" x"<<o.count<<(in?"":" (no pad button for it)")<<(pad_menu?" (pad)":"")<<'\n';
            if(!in)continue;
            if(!pad_menu){for(int i=0;i<o.count;++i)input(*in);continue;}
            static const std::map<K,WORD> pad{{K::up,XINPUT_GAMEPAD_DPAD_UP},{K::down,XINPUT_GAMEPAD_DPAD_DOWN},{K::left,XINPUT_GAMEPAD_DPAD_LEFT},
                {K::right,XINPUT_GAMEPAD_DPAD_RIGHT},{K::select,XINPUT_GAMEPAD_A},{K::back,XINPUT_GAMEPAD_B},{K::option,XINPUT_GAMEPAD_X},
                {K::legend,XINPUT_GAMEPAD_Y},{K::tab_next,XINPUT_GAMEPAD_RIGHT_SHOULDER},{K::tab_previous,XINPUT_GAMEPAD_LEFT_SHOULDER}};
            if(const auto b=pad.find(*in);b!=pad.end())for(int i=0;i<o.count&&mouse_pad_.size()<32;++i)mouse_pad_.push_back(b->second);
        }
    }
    // main.cpp, once a frame where it reads the pad: the next queued press (a frame down, a frame up), 0 none
    WORD take_mouse_pad(){
        if(mouse_pad_.empty()||std::exchange(mouse_pad_gap_,!mouse_pad_gap_))return 0;
        const WORD b=mouse_pad_.front();mouse_pad_.pop_front();return b;}
    void input(assets::FeInput key){
        if(searching()){search_input(key);return;} // ==== menu search ====
        if(random_picker_.open){random_picker_input(key);return;} // ==== Custom Selection ====
        pause_fe->input(key);}
    assets::MissionEntryModel& mission_entry_model(){return entry_model;}
    // An Apt key table code (CrossbarTables::apt_keys: AptUp, AptDown, AptNext ...); 0 when the table has no such key.
    std::uint32_t apt_key(std::string_view name)const{
        if(!crossbar_tables)return 0u;
        const auto found=crossbar_tables->apt_keys.find(name);
        return found==crossbar_tables->apt_keys.end()?0u:found->second;}
    assets::MissionEntryScreen* mission_entry_screen(){return entry_screen.get();}
    const assets::MissionEntryScreen* mission_entry_screen()const{return entry_screen.get();}
    bool active() const { return pause_fe->active(); }
    bool loading_fade() const { return loading_outro; } // the loading screen still fading out over the world that loaded
    bool holds_game() const { return pause_fe->holds_input(); } // the front end has the pad and the game is paused (not an outro)
    assets::ChallengeMapModel& mission_map_model(){return challenge_map_model;}
    assets::ChallengeMapScreen* mission_map_screen(){return challenge_map.get();}
    bool in_challenge_map() const { return pause_fe->in_challenge_map(); }
    assets::PauseFrontEnd& pause_frontend(){return *pause_fe;} // test scripts (--menu-input challenge_map)
    std::string selected_crossbar_item()const{const auto* i=crossbar->selected_item();return i?i->name:std::string{};}
    bool in_free_skate_options()const{return pause_fe->in_free_skate_options();}
    bool freeskate_open() const { return freeskate_options&&freeskate_options->is_open()&&!pause_fe->active(); }

    // One frame: Start opens/leaves the pause menu; A, B, Y, X, the shoulders and the D-pad / left stick
    // are the FE input events the crossbar and challenge map states handle.
    void frame(DebugViewer& viewer, WORD buttons, double dt) {
        using assets::FeInput;
        log_crossbar_rows(); // ==== pause menu ==== test aid SKATE3_CROSSBAR_ROWS=1
        if(update_custom_fonts())upload(viewer); // ==== Custom Font ==== a new font's atlases into the UI texture table
        if(update_hud_style())upload(viewer); // ==== HUD Style ==== another game's HUD (its textures into the UI table)
        if(update_hud_edge())upload(viewer); // ==== 16:9 HUD Area ==== switched: the HUD screens built again
        update_mod_icons(viewer); // ==== mods list ==== the entries' icons (uploads when new ones were made)
        if(!deferred_.empty()){auto run=std::move(deferred_);deferred_.clear();for(auto& f:run)f();}
        if(party_setup_)for(const auto& line:std::exchange(party_setup_->events,{}))std::cout<<"PARTY_PLAY "<<line<<'\n'; // ==== Party Play setup ====
        if(park_popup_elapsed_&&park_popup_&&pause_fe->current_screen()==park_popup_.get()){ // PopupWait::elapsed (the owner closes it)
            park_popup_wait_ms_-=dt*1000.0;
            if(park_popup_wait_ms_<=0.0){auto f=std::move(park_popup_elapsed_);park_popup_elapsed_=nullptr;f();}
        }
        const auto pressed=[&](WORD b){return (buttons&b)!=0&&(previous_buttons&b)==0;};
        const auto directions=fe_directions(buttons,dt);
        const bool tu3_editor=park_editor_on_top(); // FE state 53 or 55 (world spawner)
        const bool editor_overlay=park_editor_under_overlay(); // its quick menu (state 54) or a popup is up: Start is not a pause
        // ==== PB Leaderboard ==== the PBs row (the crossbar has closed) / the Party Play map's PBs list (closed here, a frame after the
        // pick: not from inside the map's input): the overlay over the game. While it is open the pad is its: up / down (the D-pad and the
        // left stick, the front end's repeat), A, B, X; Start closes it (no pause menu over it).
        if(pause_fe->take_pbs_request()&&pb_available_)pb_.open();
        if(pb_map_request_){const auto key=*std::exchange(pb_map_request_,std::nullopt);if(pause_fe->active())pause_fe->toggle();
            if(pb_available_){if(key.empty())pb_.open_sessions();else pb_.open(key);}}
        if(pb_.is_open()&&pause_fe->holds_input())pb_.close(); // a menu came up over it (not the crossbar's own outro after the PBs row)
        const bool pb_input=pb_.is_open();
        if (pb_input) {
            if(pressed(XINPUT_GAMEPAD_A))pb_.input(PbOverlay::Action::accept);
            if(pressed(XINPUT_GAMEPAD_B))pb_.input(PbOverlay::Action::back);
            if(pressed(XINPUT_GAMEPAD_X))pb_.input(PbOverlay::Action::remove);
            if(pressed(XINPUT_GAMEPAD_START))pb_.close();
            for(const auto d:directions){if(d==FeInput::up)pb_.input(PbOverlay::Action::up);else if(d==FeInput::down)pb_.input(PbOverlay::Action::down);}
            previous_buttons=buttons;
        } else
        if (freeskate_options&&freeskate_options->is_open()&&!pause_fe->active()) { // opened without the pause menu (--freeskate-options): the pad drives only this screen
            if (pressed(XINPUT_GAMEPAD_B)) freeskate_options->input(FeInput::back);
            for (const auto d : directions) freeskate_options->input(d);
            previous_buttons=buttons;
        } else
        if (tu3_editor) { // ==== skate.Park editor ==== FE state 53's ReceiveInput gets TU3's key codes, presses and releases
            using K=FeInput;
            const auto released=[&](WORD b){return (buttons&b)==0&&(previous_buttons&b)!=0;};
            const auto trigger=[](BYTE v){return v>30;};
            const std::pair<WORD,std::pair<K,std::optional<K>>> map[]={
                {XINPUT_GAMEPAD_START,{K::start,std::nullopt}},{XINPUT_GAMEPAD_BACK,{K::quick_menu,std::nullopt}},
                {XINPUT_GAMEPAD_A,{K::select,K::a_released}},{XINPUT_GAMEPAD_B,{K::back,K::b_released}},{XINPUT_GAMEPAD_Y,{K::legend,K::y_released}},
                {XINPUT_GAMEPAD_X,{K::option,K::x_released}},{XINPUT_GAMEPAD_RIGHT_SHOULDER,{K::rb,K::rb_released}},
                {XINPUT_GAMEPAD_LEFT_SHOULDER,{K::lb,K::lb_released}},{XINPUT_GAMEPAD_LEFT_THUMB,{K::lclick,std::nullopt}},
                {XINPUT_GAMEPAD_RIGHT_THUMB,{K::rclick,std::nullopt}}};
            park_edit_.lb_held=(buttons&XINPUT_GAMEPAD_LEFT_SHOULDER)!=0; // E+554 / S+72: cInputMap 29 TopLeftShoulderHeld (LB), the clone modifier
            for(const auto& [bit,keys]:map){if(pressed(bit))pause_fe->input(keys.first);if(keys.second&&released(bit))pause_fe->input(*keys.second);}
            const bool lt=trigger(pad_triggers[0]),rt=trigger(pad_triggers[1]);
            if(lt&&!lt_down)pause_fe->input(K::lt);if(!lt&&lt_down)pause_fe->input(K::lt_released);
            if(rt&&!rt_down)pause_fe->input(K::rt);if(!rt&&rt_down)pause_fe->input(K::rt_released);
            lt_down=lt;rt_down=rt;
            if(park_edit_.fe_mode==2)for(const auto d:directions)pause_fe->input(d); // the catalogue lists (the sticks drive the cursor elsewhere)
            previous_buttons=buttons;
        } else
        if (pressed(XINPUT_GAMEPAD_START)&&!editor_overlay&&!pause_fe->crossbar_popup_open()&&entry_model.view!=assets::MissionEntryModel::View::confirmation&&!cas_open()&&!replay_active()){
            if(!pause_fe->active())queue_fe_sound(0x69374FA0u); // TU3 FE pre-handler 825EB998: fe pause_menu, then the Start hub (state 56)
            pause_fe->toggle();} // the replay editor reads Start itself (help) // Edit Skater: Start is not a pause // the park editor's quick menu / popups: Start is ignored (825CFEE8, the popup list)
        if(!replay_active())replay_editor_.closed();
        if(!tu3_editor&&!pb_input&&pressed(XINPUT_GAMEPAD_BACK)){ // ==== replay editor ==== Back during play (research/REPLAY_EDITOR.md "Back")
            if(const char* refused=back_replay_refusal(buttons)){if(replay_trace_)std::cout<<"BACK_REPLAY refused: "<<refused<<" [fe "<<pause_fe->active_reason()<<"; "<<replay_editor_.recorder.size()<<" recorded]\n";}
            else if(pause_fe->open_screen_alone("ReplayEditor")){ // Flow message 144 -> StateReplay -> FE state 12, no Start hub under it
                queue_fe_sound(0x394015B6u); // fe editor_select (key 394015B6'8783BE9E)
                std::cout<<"BACK_REPLAY open (Flow message 144, FE state 12 alone; FE sound editor_select; "
                         <<replay_editor_.recorder.size()<<" recorded frames)\n";}
        }
        if(random_picker_.open&&!pause_fe->active())random_picker_.open=false; // (Start closed the menu under it)
        if(random_picker_.open&&!searching()){ // ==== Custom Selection ==== the picker card has the pad (not while its search is typed)
            if(pressed(XINPUT_GAMEPAD_A))random_picker_input(FeInput::select);
            if(pressed(XINPUT_GAMEPAD_B))random_picker_input(FeInput::back);
            if(pressed(XINPUT_GAMEPAD_X))random_picker_input(FeInput::option);
            if(pressed(XINPUT_GAMEPAD_Y))random_picker_input(FeInput::legend); // (its Y hint: Search, Save Current, Pack; a click on it too)
            if(pressed(XINPUT_GAMEPAD_RIGHT_SHOULDER))random_picker_input(FeInput::tab_next);
            if(pressed(XINPUT_GAMEPAD_LEFT_SHOULDER))random_picker_input(FeInput::tab_previous);
            for(const auto d:directions)random_picker_input(d);
        } else
        if(searching()){ // ==== menu search ==== the entry over the list: A (Enter) filters, B (Esc) leaves the list as it was
            if(!pause_fe->active()){search_entry_->cancel();search_entry_->close();search_target_=nullptr;}
            else if(pressed(XINPUT_GAMEPAD_A))search_input(FeInput::select);
            else if(pressed(XINPUT_GAMEPAD_B))search_input(FeInput::back);
            else if(search_is_code_||take_name_)for(const auto d:directions)search_input(d); // ==== lobby codes ==== the digits; ==== default name ==== the letters
        } else
        if (!tu3_editor&&pause_fe->active()&&(!replay_active()||render_over_editor_)) { // the replay editor reads the pad itself (replay_frame); not under the Render Video settings
            if (pressed(XINPUT_GAMEPAD_A)) pause_fe->input(FeInput::select);
            if (pressed(XINPUT_GAMEPAD_B)) pause_fe->input(FeInput::back);
            if (pressed(XINPUT_GAMEPAD_Y)) pause_fe->input(FeInput::legend);
            if (pressed(XINPUT_GAMEPAD_X)) pause_fe->input(FeInput::option);
            if (pressed(XINPUT_GAMEPAD_RIGHT_SHOULDER)) pause_fe->input(FeInput::tab_next);
            if (pressed(XINPUT_GAMEPAD_LEFT_SHOULDER)) pause_fe->input(FeInput::tab_previous);
            for (const auto d : directions) pause_fe->input(d);
        }
        previous_buttons=buttons;
        crossbar_model->facts.trick_analyzer=settings_.trick_analyzer; // On Screen Help labels (Enable / Disable)
        crossbar_model->facts.manual_meter=settings_.manual_meter;
        if(options_)options_->free_play=crossbar_model->mode().key.starts_with("FreePlay");
        for(auto* screen:{options_,mods_})if(screen)screen->a_held=(buttons&XINPUT_GAMEPAD_A)!=0; // a host row's hold (HostSettingRow::held)
        pause_fe->update(dt);
        hom_sound_wait-=static_cast<float>(dt);
        if(fe_engine){ // UpdateFEHudSplices once per frame: vol = level x Master output 0 / 1 (MixMap 0x40000020) x the sliders
            auto& engine=viewer::audio::rwac::AudioEngine::get();auto guard=engine.lock();
            const auto m0=mixmap_audio?mixmap_audio->level(viewer::audio::mixmap_keys::master,0):14568;
            const auto m1=mixmap_audio?mixmap_audio->level(viewer::audio::mixmap_keys::master,1):14568;
            engine.frame();fe_hud.update(engine,static_cast<float>(dt),m0,m1,audio_volume*settings_.sfx_volume);}
        auto dispatch_sound=[&](const std::string& cue){
            if((!frontend_sound&&!fe_engine)||!sound_db||mute_audio)return;
            std::string record;const assets::AttribCollection* c=nullptr;
            if(cue.starts_with("FE_SOUND_")){
                record=cue.substr(9);std::transform(record.begin(),record.end(),record.begin(),[](unsigned char ch){return static_cast<char>(std::tolower(ch));});
                c=sound_db->find_collection("fe",record);
            }else if(cue.starts_with("FE sound 0x")){c=fe_sound_by_hash(static_cast<std::uint32_t>(std::stoul(cue.substr(11),nullptr,16)));if(c)record=sound_db->name(c->key);else record=cue;}
            else return;
            if(!c){std::cout<<"FE_SOUND_NO_RECORD "<<record<<'\n';return;}
            const auto id=sound_db->resolve_field(*c,0x8FCC7EF9B9208858ull),level=sound_db->resolve_field(*c,0x875BA75341DC8391ull);
            if(!id||!id->value||!level||!level->value){std::cerr<<"FE_SOUND_INVALID_RECORD "<<record<<'\n';return;}
            const auto sample=id->value->as_int32();const float gain=level->value->as_float();if(gain<=0.f)return;
            // ==== Hall of Meat ==== TU3 824955B8: beside its menu sound a record can have one of the Hall of Meat bank's (HOMTrigger, slot
            // 2: the bones' cracks), not before the last one's own wait (ms) has passed
            const auto hom=sound_db->resolve_field(*c,0x845A10052522A2FBull),wait=sound_db->resolve_field(*c,0x9DAD777AFEA4E73Cull);
            if(const int trigger=hom&&hom->value?hom->value->as_int32():0;trigger&&fe_engine&&hom_sound_wait<=0.f){
                hom_sound_wait=wait&&wait->value?static_cast<float>(wait->value->as_int32())*0.001f:0.f;
                auto& engine=viewer::audio::rwac::AudioEngine::get();auto guard=engine.lock();
                const bool queued=fe_hud.play(0,2,trigger,gain);
                std::cout<<"FE_SOUND_PLAY "<<record<<" hall of meat sample="<<trigger<<" level="<<gain<<" engine="<<(queued?"queued":"no free slot")<<'\n';}
            if(sample<1)return;
            const float master_gain=mixmap_audio?static_cast<float>(mixmap_audio->level(viewer::audio::mixmap_keys::master,0))/32767.f:14568.f/32767.f;
            if(fe_engine){ // PlayFEHudSplice: bank 5 (sk8_menu), the record's sound and level
                auto& engine=viewer::audio::rwac::AudioEngine::get();auto guard=engine.lock();
                const bool queued=fe_hud.play(0,5,sample,gain);
                std::cout<<"FE_SOUND_PLAY "<<record<<" sample="<<sample<<" level="<<gain<<" engine="<<(queued?"queued":"no free slot")<<'\n';
                return;}
            frontend_sound->render(static_cast<std::uint32_t>(sample),gain*master_gain*audio_volume*settings_.sfx_volume);
            const auto& pcm=frontend_sound->pcm();
            std::size_t nonzero=0;std::int32_t peak=0;
            for(const auto value:pcm){const auto magnitude=std::abs(static_cast<std::int32_t>(value));nonzero+=magnitude!=0;peak=std::max(peak,magnitude);}
            frontend_sound->play();
            std::cout<<"FE_SOUND_PLAY "<<record<<" sample="<<sample<<" frames="<<pcm.size()/6
                     <<" nonzero_samples="<<nonzero<<" peak="<<peak<<'\n';
        };
        for(const auto& cue:std::exchange(native_sounds_,{}))dispatch_sound(cue);
        for(const auto& cue:crossbar->take_sounds())dispatch_sound(cue);
        if(challenge_map)for(const auto& cue:challenge_map->take_sounds())dispatch_sound(cue);
        if(hud_central){for(const auto& cue:hud_central->sounds)dispatch_sound(cue);hud_central->sounds.clear();}
        if(chyron){for(const auto& cue:chyron->sounds)dispatch_sound(cue);chyron->sounds.clear();}
        if(hud_objective){for(const auto& cue:hud_objective->sounds)dispatch_sound(cue);hud_objective->sounds.clear();}
        if(owned_it_){for(const auto& cue:owned_it_->sounds)dispatch_sound(cue);owned_it_->sounds.clear();owned_it_->requests.clear();}
        if(photo_treatment_){for(const auto& cue:photo_treatment_->sounds)dispatch_sound(cue);photo_treatment_->sounds.clear();photo_treatment_->requests.clear();}
        if(killed_it_){for(const auto& cue:killed_it_->sounds)dispatch_sound(cue);killed_it_->sounds.clear();
            for(const auto& r:killed_it_->requests)std::cout<<"KILLED_IT movie request "<<r<<" (render effect / camera shake not ported)\n";killed_it_->requests.clear();}
        for(auto* screen:{end_challenge_.get(),end_failed_.get(),end_table_.get(),end_throwdown_.get(),end_photo_.get(),end_teams_.get(),end_magazine_.get()})if(screen){for(const auto& cue:screen->sounds)dispatch_sound(cue);screen->sounds.clear();}
        if(reward_summary_){for(const auto& cue:reward_summary_->sounds)dispatch_sound(cue);reward_summary_->sounds.clear();}
        if(milestone_unlock_){for(const auto& cue:milestone_unlock_->sounds)dispatch_sound(cue);milestone_unlock_->sounds.clear();}
        if(teammate_unlock_){for(const auto& cue:teammate_unlock_->sounds)dispatch_sound(cue);teammate_unlock_->sounds.clear();}
        pause_vertices.clear(); pause_batches.clear();
        assets::hud_layout_frame(); // ==== Movable HUD ==== a new frame of drawn element boxes (the layout editor's)
        // Game Settings > HUD (+0xA4): free skate hides the trick display (StartInGame 0x825D99C8 / 0x825DA2A0); other modes always show it.
        const bool hud=settings_.hud||!crossbar_model->mode().key.starts_with("FreePlay");
        // The in-game HUD is off while an FE state is up over the game: the pause stack, and (INFERRED from the retail capture: no
        // leaderboard behind "Player 2 ready!" though spot_battle never hides it) Party Play's ready screen, FE state 32.
        // The end-of-challenge result too (FrontEnd.OpenContinueRetryDialog -> PushState(4) FrontEndState_EndChallengeOptions, OnEnter
        // 825F0CE8 clears the central HUD; the retail capture has no objective card, timer or trick display under the card).
        // ==== demo files v2 ==== the Replay Editor with its HUD row On: the HUD a demo keeps (demo_hud.hpp) over the replay, under the
        // editor's own screens; the HUD the run did not keep (career cards, the event log ...) stays off there. A played demo with the
        // row Off: no HUD.
        const bool editor_hud=replay_active()&&replay_hud_&&!render_over_editor_;
        // ==== TAS HUD ==== a viewed tick's picture with its own HUD on the movies: drawn whatever is up over the held game (the end of
        // the event's cards, a menu), which is left off it (host_only below)
        const bool tas_hud=host_overlay_only&&host_overlay_only()&&host_overlay_hud&&host_overlay_hud()&&!loading_outro;
        const bool hud_off=!editor_hud&&(pause_fe->active()||(party_start_&&party_start_->is_open())||std::exchange(party_nis_,false)||end_challenge_active()||(demo_playing_&&!replay_hud_))&&!tas_hud;
        if(!loading_outro&&!tas_hud)party_black(party_fade_[0]); // ==== Party Play ==== the challenge effect fade, under the HUD (set_party_fade)
        if(trick_display&&hud&&!hud_off&&!loading_outro&&!trick_display_hidden_){trick_display->update(dt);trick_display->render(pause_vertices,pause_batches);}
        if(hud_central&&!hud_off&&!loading_outro){hud_central->update(dt);hud_central->render(pause_vertices,pause_batches);} // central challenge messages
        if(killed_it_&&!hud_off&&!editor_hud&&!loading_outro){killed_it_->update(dt);killed_it_->render(pause_vertices,pause_batches);} // ==== career chain ==== KILLED IT stamp
        if(owned_it_&&!hud_off&&!editor_hud&&!loading_outro){owned_it_->update(dt);owned_it_->render(pause_vertices,pause_batches);} // ==== career story ==== OWNED crest
        if(hud_objective&&!hud_off&&!editor_hud&&!loading_outro){hud_objective->update(dt);hud_objective->render(pause_vertices,pause_batches);} // original bottom-right challenge objective card
        if(hud_distance&&!hud_off&&!editor_hud&&!loading_outro){hud_distance->update(dt);hud_distance->render(pause_vertices,pause_batches);} // original distance meter movie
        if(hud_timer_&&!hud_off&&!loading_outro){hud_timer_->update(dt);hud_timer_->render(pause_vertices,pause_batches);} // original challenge timer movie
        if(rec_dot_&&rec_time_&&!loading_outro){ // ==== demo files v2 ==== the recording marker (over menus too: the recording goes on)
            rec_dot_->update(dt);rec_dot_->render(pause_vertices,pause_batches);rec_time_->update(dt);rec_time_->render(pause_vertices,pause_batches);}
        if(hud_leaderboard_&&!hud_off&&!loading_outro){hud_leaderboard_->update(dt);hud_leaderboard_->render(pause_vertices,pause_batches);} // ==== Party Play ==== leaderboard
        if(contest_leaderboard_&&!hud_off&&!editor_hud&&!loading_outro){contest_leaderboard_->update(dt);contest_leaderboard_->render(pause_vertices,pause_batches);} // ==== career story ==== the standings box
        if(contest_dpo_&&!hud_off&&!editor_hud&&!loading_outro){contest_dpo_->update(dt);contest_dpo_->render(pause_vertices,pause_batches);} // ==== career story ==== the DPO box
        if(hud_abd_&&hud_abd_->showing()&&!hud_off&&!editor_hud&&!loading_outro){hud_abd_->update(dt);hud_abd_->render(pause_vertices,pause_batches);} // ==== Party Play ==== S.K.A.T.E. column
        if(hud_dpo_&&hud_dpo_->showing()&&!hud_off&&!loading_outro){hud_dpo_->update(dt);hud_dpo_->render(pause_vertices,pause_batches);} // ==== Party Play ==== DPO bar
        if(hud_homscoring_&&!hud_off&&!loading_outro){hud_homscoring_->update(dt);hud_homscoring_->render(pause_vertices,pause_batches);} // ==== Party Play ==== HoM score (plays its outro)
        if(hud_throwmes_&&!hud_off&&!loading_outro){hud_throwmes_->update(dt);hud_throwmes_->render(pause_vertices,pause_batches);} // ==== Party Play ==== letters (the movie hides itself)
        if(hud_voting_&&!hud_off&&!editor_hud&&!loading_outro){hud_voting_->update(dt);hud_voting_->render(pause_vertices,pause_batches);} // ==== online ==== the vote on a run
        if(hud_eventlog_){hud_eventlog_->update(dt);if(hud_eventlog_->lines()&&!hud_off&&!editor_hud&&!loading_outro)hud_eventlog_->render(pause_vertices,pause_batches);} // ==== online ==== the event log (its lines time out under a pause too)
        if(hud_countdown_){if(!hud_off&&!loading_outro){hud_countdown_->update(dt);hud_countdown_->render(pause_vertices,pause_batches);} // ==== Party Play ==== 3-2-1-GO
            for(const auto& cue:std::exchange(hud_countdown_->sounds,{}))dispatch_sound(cue);}
        if(hud_spotfound_){if((!pause_fe->active()||editor_hud)&&!(demo_playing_&&!replay_hud_)&&!loading_outro){hud_spotfound_->update(dt);hud_spotfound_->render(pause_vertices,pause_batches);} // ==== Party Play ==== spot intro banner
            for(const auto& cue:std::exchange(hud_spotfound_->sounds,{}))dispatch_sound(cue);}
        if(hud_tutorial_&&!hud_off&&!editor_hud&&!loading_outro){hud_tutorial_->update(dt);hud_tutorial_->render(pause_vertices,pause_batches);} // ==== career chain ==== tutorial callout
        if(!hud_off&&!editor_hud&&!loading_outro)for(const auto& a:chase_arrows_){ // ==== peds ==== ChaseArrowMan: RenderOnScreenArrow 825E31F8 / RenderOffScreenArrow 825E2DF0
            // the quad hangs below its anchor, its corners turned by pi (RotatePoint): the picture upside down (uv turned over)
            const float hw=a.size*.5f,h=a.size,c=std::cos(a.angle),s=std::sin(a.angle);
            const float corners[6][4]={{-hw,0.f,1.f,1.f},{hw,0.f,0.f,1.f},{hw,h,0.f,0.f},{-hw,0.f,1.f,1.f},{hw,h,0.f,0.f},{-hw,h,1.f,0.f}};
            const auto first=static_cast<std::uint32_t>(pause_vertices.size());
            for(const auto& k:corners){render::UiVertex v;const float rx=k[0]*c-k[1]*s,ry=k[0]*s+k[1]*c;
                v.position[0]=a.x+rx/a.aspect;v.position[1]=a.y+ry;v.uv[0]=k[2];v.uv[1]=k[3];
                v.colour[0]=v.colour[1]=v.colour[2]=v.colour[3]=1.f;v.texture=a.texture;pause_vertices.push_back(v);}
            pause_batches.push_back(render::UiBatch{first,6u,false});
        }
        const std::size_t hud_vertices=pause_vertices.size(),hud_batches=pause_batches.size(); // ==== TAS HUD ==== the HUD's end (host_only)
        if(!loading_outro)party_black(party_fade_[1]); // ==== Party Play ==== the FE loading fader (set_party_fade), over the HUD
        party_fade_={0.f,0.f};
        for(auto* screen:{end_challenge_.get(),end_failed_.get(),end_table_.get(),end_throwdown_.get(),end_photo_.get(),end_teams_.get(),end_magazine_.get()})if(screen&&screen->is_open()){screen->update(dt);if(!pause_fe->active()&&!loading_outro)screen->render(pause_vertices,pause_batches);} // end-of-challenge result
        { // ==== challenge result ==== Progression.LockForPresentation (the result graph's end_options [9016fb36] -> 82838708 -> sub_827CFBA8,
          // before OpenContinueRetryDialog): PauseMan::Push(6) pauses the game (main.cpp holds its ticks on presentation_locked()) and FE blur
          // flag B blurs the frozen frame without darkening it (sub_825D8E68). Not for photo challenges. UnlockFromPresentation (827CFC58)
          // comes with a retry or with the challenge's exit after the reward / teammate screens (827CD298 ...): HOST, while those screens are open.
            const bool lock=(end_challenge_active()&&!(end_photo_&&end_photo_->is_open()))||reward_summary_active()||milestone_unlock_active()||teammate_unlock_active();
            if(lock!=presentation_lock_){presentation_lock_=lock;pause_fe->hold_lit_blur(lock);std::cout<<"PRESENTATION "<<(lock?"locked (game paused, lit blur)":"unlocked")<<'\n';}
        }
        assets::apt_record_drawn(true);host_drawn_.clear(); // ==== mouse ==== the boxes of the menus from here to the pause menu (menu_mouse)
        if(party_start_){ // ==== Party Play ==== the ready screen (partyplay/partyplay_start, FE state 32)
            // The world behind it is the FE background blur at its normal floors (tint 90 / 85 / 81, FeBlur sub_825C08B0, the tint in
            // both blur passes: x0.125 / 0.111 / 0.101). The retail capture (60 fps, research/PARTY_PLAY.md 11) fades down in equal
            // steps on every channel (tint 240, 195, 165, 135, 105: 15 per FE update) and then splits R > G > B at x0.114 / 0.100 / 0.080,
            // which only the normal floors do (the dark flag's 30 / 30 / 30 is x0.014, grey). INFERRED: who requests it for FE state 32.
            if(party_start_->is_open()){if(!pause_fe->active())pause_fe->hold_pause_blur(false);party_blur_=true;}
            else if(std::exchange(party_blur_,false)&&!pause_fe->active())pause_fe->release_pause_blur();
        }
        if(party_start_&&party_start_->is_open()){party_start_->update(dt);if(!pause_fe->active()&&!loading_outro)party_start_->render(pause_vertices,pause_batches);} // ==== Party Play ==== ready screen
        if(throwdown_results_&&throwdown_results_->is_open()){ // ==== Party Play ==== results
            static const bool td_trace=[]{char* e=nullptr;std::size_t n=0;const bool on=_dupenv_s(&e,&n,"SKATE3_TRACE_THROWDOWN")==0&&e;std::free(e);return on;}();
            if(td_trace)std::cerr<<"THROWDOWN update"<<std::endl;
            throwdown_results_->update(dt);
            if(td_trace)std::cerr<<"THROWDOWN render"<<std::endl;
            if(!pause_fe->active()&&!loading_outro)throwdown_results_->render(pause_vertices,pause_batches);
            if(td_trace)std::cerr<<"THROWDOWN done"<<std::endl;}
        if(throwdown_results_){for(const auto& cue:throwdown_results_->sounds)dispatch_sound(cue);throwdown_results_->sounds.clear();}
        if(end_popup_&&end_popup_->is_open()){end_popup_->update(dt);if(!pause_fe->active()&&!loading_outro)end_popup_->render(pause_vertices,pause_batches);} // ==== Party Play ==== 0xD5 / 0xD9
        // ==== chat box ==== (chat_box.hpp) the online chat at the top left: its fading lines while the HUD is up, the open box over
        // the running game (a pause state takes it down); the Movable HUD moves it as the event log it replaced
        if(pause_fe->active())close_chat();
        chat_.update(dt);
        if(const auto* chat_font=fe_font("Futura Std Medium");chat_font&&!loading_outro){
            const auto chat_first=pause_vertices.size();
            CeListKit chat_kit(pause_vertices,pause_batches,*chat_font,ui_width());
            chat_.render(chat_kit,!hud_off&&!editor_hud);
            assets::place_hud_vertices(assets::HudElement::event_log,pause_vertices,chat_first);}
        if(demo_name_entry_&&demo_name_entry_->is_open()){ // ==== demo names ==== Rename Demo, drawn as the chat's prompt
            if(pause_fe->active())close_demo_name();
            demo_name_entry_->update(dt);if(!pause_fe->active()&&!loading_outro)demo_name_entry_->render(pause_vertices,pause_batches);}
        if(reward_summary_&&reward_summary_->is_open()){reward_summary_->update(dt);if(!pause_fe->active()&&!loading_outro)reward_summary_->render(pause_vertices,pause_batches);} // ==== career chain ==== rewards
        if(milestone_unlock_&&milestone_unlock_->is_open()){milestone_unlock_->update(dt);if(!pause_fe->active()&&!loading_outro)milestone_unlock_->render(pause_vertices,pause_batches);} // ==== career story ==== milestone unlock
        if(teammate_unlock_&&teammate_unlock_->is_open()){teammate_unlock_->update(dt);if(!pause_fe->active()&&!loading_outro)teammate_unlock_->render(pause_vertices,pause_batches);
            if(name_entry_&&name_entry_->is_open()){name_entry_->update(dt);if(!pause_fe->active()&&!loading_outro)name_entry_->render(pause_vertices,pause_batches);}} // ==== career story ==== teammate unlock + its name keyboard
        // On Screen Help (HUDManager2::Update 0x82C0F870: visible &= IsEnabled, OnShow / OnHide on change).
        for(auto* overlay:std::initializer_list<assets::RetailScreen*>{manual_meter_.get(),trick_analyzer_.get()}){
            if(!overlay)continue;
            const bool flag=overlay==manual_meter_.get()?settings_.manual_meter:settings_.trick_analyzer;
            if(overlay==manual_meter_.get())manual_meter_->set_enabled(flag&&hud);else trick_analyzer_->set_enabled(flag&&hud);
            overlay->update(dt);
            if(!pause_fe->active()&&!loading_outro&&flag&&hud)overlay->render(pause_vertices,pause_batches);
        }
        if(phone_list){if(pause_fe->active())phone_list->close();else if(!loading_outro){phone_list->update(dt);phone_list->render(pause_vertices,pause_batches);}}
        // (the sign-up prompt stays under the reward screens: not drawn while one is open)
        if(entry_screen){entry_screen->update(dt);if(!pause_fe->active()&&!reward_summary_active()&&!milestone_unlock_active()&&
            !teammate_unlock_active()&&assets::lamp_editor_panel().title.empty())entry_screen->render(pause_vertices,pause_batches);}
        if(cutscene_){pause_vertices.clear();pause_batches.clear();} // ==== cutscenes ==== nothing of the HUD above
        // ==== career story ==== the photo scene's snapshot (FrontEndState_NIS's PhotoTreatment screen: part of the scene, over it)
        if(photo_treatment_&&!loading_outro){photo_treatment_->update(dt);photo_treatment_->render(pause_vertices,pause_batches);}
        // ==== controller cam ==== over the replay (and the video), under the editor's own screens and popups: bottom right, 22 % of
        // the screen's height, like a stream's GamePad Viewer overlay
        if(!controller_only_)draw_controller_cam();
        if(map_tutorial_on_&&map_tutorial_){ // ==== career story ==== the map tutorial over the game (FE state 71)
            map_tutorial_->update(dt);map_tutorial_seconds_+=dt;
            // the world behind it: the FE background blur at its normal floors, dark (the user's retail clip of the tutorial after
            // First Thrasher Photo shows the blurred, darkened game behind the menus; as Party Play's FE state 32)
            if(!pause_fe->active())pause_fe->hold_pause_blur(false);
            map_tutorial_->render(pause_vertices,pause_batches);
            for(const auto& cue:map_tutorial_->sounds)dispatch_sound(cue);map_tutorial_->sounds.clear();
            for(const auto& r:map_tutorial_->requests)std::cout<<"MAP_TUTORIAL request "<<r<<" (narration not ported)"<<std::endl;map_tutorial_->requests.clear();
            if(map_tutorial_->outro_complete()||map_tutorial_seconds_>60.){ // (60 s: a safety net; the movie is ~1400 frames, ~22 s)
                std::cout<<"MAP_TUTORIAL ended at frame "<<map_tutorial_->root_frame()<<" after "<<map_tutorial_seconds_<<" s"<<(map_tutorial_->outro_complete()?" (OutroComplete)":" (timeout)")<<std::endl;
                for(const auto& m:map_tutorial_->missing())std::cout<<"MAP_TUTORIAL native not answered: "<<m<<std::endl;
                map_tutorial_->hide();map_tutorial_on_=false;if(!pause_fe->active())pause_fe->release_pause_blur();}}
        pause_fe->render(pause_vertices,pause_batches);assets::apt_record_drawn(false); // ==== mouse ==== (recording since the Party Play screens above)
        { // test aid (HOST): SKATE3_MENU_BOXES=1 logs the menus' named boxes (UI units) and frames when they change (at most every 30 frames)
            static const bool boxes_log=[]{char* e=nullptr;std::size_t n=0;const bool on=_dupenv_s(&e,&n,"SKATE3_MENU_BOXES")==0&&e&&e[0]=='1';std::free(e);return on;}();
            static int boxes_wait=0;
            if(boxes_log&&--boxes_wait<=0){
                std::string key;for(const auto& d:assets::apt_drawn())key+=d.movie+":"+d.path+":"+std::to_string(d.frame)+";";
                static std::size_t logged=0;
                if(const auto h=std::hash<std::string>{}(key);h!=logged){logged=h;boxes_wait=30;const float w=ui_width();
                    std::cout<<"MENU_BOXES "<<assets::apt_drawn().size()<<'\n';
                    for(const auto& d:assets::apt_drawn()){char line[160];std::snprintf(line,sizeof line," f%u %.0f %.0f %.0f %.0f ",d.frame,(d.box[0]+1.f)*w*.5f,(d.box[1]+1.f)*360.f,(d.box[2]+1.f)*w*.5f,(d.box[3]+1.f)*360.f);
                        std::cout<<"MENU_BOX "<<d.movie<<line<<d.path<<'\n';}}}
        }
        if(replay_editor_.studio_active()&&!render_over_editor_)replay_editor_.studio->render(pause_vertices,pause_batches); // ==== replay studio ==== over the (hidden) normal editor
        // ==== TAS scrubbing ==== the game shown as it was (a kept picture of an earlier tick): none of the live game's HUD or menus over it
        // (a Party Play run's results card at its end covered the playback), only the host's own screens; ==== TAS HUD ==== the HUD
        // stays when it is the viewed tick's (tas_hud)
        const bool host_only=host_overlay_only&&host_overlay_only()&&!loading_outro;
        if(host_only){
            if(tas_hud){pause_vertices.resize(hud_vertices);pause_batches.resize(hud_batches);}else{pause_vertices.clear();pause_batches.clear();}
            if(!controller_only_)draw_controller_cam();} // (==== TAS controller cam ==== stays: the viewed tick's inputs)
        if(host_overlay&&!loading_outro)host_overlay(pause_vertices,pause_batches); // ==== TAS ==== the TAS tools' status bar and graph editor (tas/tas_screen.hpp)
        pb_.update(dt); // ==== PB Leaderboard ==== the overlay over the game and the HUD (pb_overlay.hpp)
        if(!loading_outro&&!host_only)render_pb_overlay();
        if(pause_fe->active()&&!loading_outro){
            render_options_grid(); // ==== Game Settings > Mods > Other ==== a two-column host screen
            render_mod_list();     // ==== mods list ==== Game Settings > Mods
            if(random_picker_.open)render_settings_grid(random_picker_grid(),&random_picker_.layout);} // ==== Custom Selection ==== over the Select Random popup
        else mods_layout_={};
        update_name_box_preview(dt); // ==== online name colour boxes ==== the leaderboard beside HUD Colours' page
        if(!loading_outro)render_name_box_preview();
        if(pause_fe->active()&&!loading_outro&&party_setup_&&party_setup_->is_open()){ // ==== Party Play setup ==== the page, a name's entry over it
            render_settings_grid(party_setup_->grid());
            if(party_entry_&&party_entry_->is_open())party_entry_->render(pause_vertices,pause_batches);}
        { // test aid (HOST): SKATE3_DUMP_UI_TEXTURES=<folder> writes the UI textures on screen while the Mods, Options or Edit Skaters screen is open (PNG, named by slot and fe image key), every 60 frames up to 400
            static const std::string dump_dir=[]{char* e=nullptr;std::size_t n=0;std::string out;if(_dupenv_s(&e,&n,"SKATE3_DUMP_UI_TEXTURES")==0&&e)out=e;std::free(e);return out;}();
            // SKATE3_HIDE_UI_TEXTURES=<a,b,...>: the menus' triangles drawn with a texture whose name holds one of them are not drawn
            // (a screen's bare art for the user to edit: "futura" hides the text, "none" the untextured fills)
            static const std::vector<std::string> hide=[]{char* e=nullptr;std::size_t n=0;std::vector<std::string> out;
                if(_dupenv_s(&e,&n,"SKATE3_HIDE_UI_TEXTURES")==0&&e){std::stringstream in(e);for(std::string part;std::getline(in,part,',');)if(!part.empty())out.push_back(part);}
                std::free(e);return out;}();
            if(!hide.empty())for(auto& v:pause_vertices){
                const auto* tex=v.texture!=std::numeric_limits<std::uint32_t>::max()?ui_texture(v.texture):nullptr;
                const std::string name=tex?tex->name:std::string("none");
                if(std::any_of(hide.begin(),hide.end(),[&](const std::string& h){return name.find(h)!=std::string::npos;}))v.colour[3]=0.f;}
            static int open_frames=0;
            if(!dump_dir.empty()&&((mods_&&mods_->is_open())||(options_&&options_->is_open())||(team_&&team_->is_open()))&&pause_fe->active()&&++open_frames%60==40&&open_frames<400){
                std::set<std::uint32_t> slots;
                for(const auto& v:pause_vertices)if(v.texture!=std::numeric_limits<std::uint32_t>::max())slots.insert(v.texture);
                std::error_code ec;skate3::io::create_directories(dump_dir,ec);
                for(const auto slot:slots){
                    const auto* tex=ui_texture(slot);if(!tex||!tex->width||!tex->height)continue;
                    std::string key="slot";for(const auto& [name,binding]:fe_images)if(binding.slot==slot){key=name;break;}
                    for(auto& c:key)if(!std::isalnum(static_cast<unsigned char>(c)))c='_';
                    const auto file=std::filesystem::path(dump_dir)/(std::to_string(slot)+"_"+key+".png");
                    std::cout<<"UI_TEXTURE "<<slot<<' '<<key<<' '<<tex->name<<' '<<tex->width<<'x'<<tex->height<<(assets::write_png_file(file,*tex)?" written":" not written")<<'\n';}
            }
        }
        // ==== career story ==== a challenge's tutorial callout stays up over the object dropper (DIY Skate Park: "Create a new ramp",
        // "Select the ramp" with the button glyphs while the dropper's own legend is hidden; user play 2026-11-25)
        if(hud_tutorial_&&hud_off&&object_dropper_open()&&!loading_outro){hud_tutorial_->update(dt);hud_tutorial_->render(pause_vertices,pause_batches);}
        if(search_entry_&&search_entry_->is_open()){search_entry_->update(dt);if(pause_fe->active())search_entry_->render(pause_vertices,pause_batches);} // ==== menu search ====
        else if(!loading_outro&&!cutscene_){render_search_hint();render_cas_code_hint();} // ==== menu search ==== the keys, over a list that can be searched; ==== item codes ====
        if(chyron&&!loading_outro&&!rendering_video){chyron->update(dt);chyron->render(pause_vertices,pause_batches);} // ==== music ==== now playing, over the menus too
        watch_save_screens();
        update_save_indicator(dt);
        if(loading_outro&&loading_screen){
            if(compact_loading_){if(viewer.character_pose_ready())loading_outro=false;else{loading_screen->update(dt);loading_screen->render_black_transition(pause_vertices,pause_batches);}}
            else{loading_screen->update(dt);loading_screen->render(pause_vertices,pause_batches);if(loading_screen->outro_complete())loading_outro=false;}
        }
        else if(fake_loading_left_>0.0){ // ==== online ==== leaving a session (fake_loading): the load's black and wheel for a moment
            fake_loading_left_-=std::min(dt,.1); // (the first frame's dt carries the leave itself)
            if(loading_screen){loading_screen->update(dt);loading_screen->render_black_transition(pause_vertices,pause_batches);}else party_black(1.f);
        }
        render_save_indicator();save_icon_shot_frame(viewer);
        if(screen_fade_>0.f&&movie_slot_){ // ==== cutscenes ==== the black fade over the HUD and the menus
            const auto first=static_cast<std::uint32_t>(pause_vertices.size());
            const float corners[6][2]={{-1.f,-1.f},{1.f,-1.f},{1.f,1.f},{-1.f,-1.f},{1.f,1.f},{-1.f,1.f}};
            for(const auto& c:corners){render::UiVertex v;v.position[0]=c[0];v.position[1]=c[1];v.uv[0]=v.uv[1]=.5f;
                v.colour[0]=v.colour[1]=v.colour[2]=screen_fade_white_?1.f:0.f;v.colour[3]=screen_fade_;v.texture=screen_fade_white_?0xffffffffu:*movie_slot_;pause_vertices.push_back(v);}
            pause_batches.push_back(render::UiBatch{first,6u,false});
        }
        if(boot_black_){ // ==== startup sequence ==== black, then the open boot screen; nothing of the game's own UI under it
            pause_vertices.clear();pause_batches.clear();
            if(movie_slot_){
                const auto first=static_cast<std::uint32_t>(pause_vertices.size());
                const float corners[6][2]={{-1.f,-1.f},{1.f,-1.f},{1.f,1.f},{-1.f,-1.f},{1.f,1.f},{-1.f,1.f}};
                for(const auto& c:corners){render::UiVertex v;v.position[0]=c[0];v.position[1]=c[1];v.uv[0]=v.uv[1]=.5f;
                    v.colour[0]=v.colour[1]=v.colour[2]=0.f;v.colour[3]=1.f;v.texture=*movie_slot_;pause_vertices.push_back(v);}
                pause_batches.push_back(render::UiBatch{first,6u,false});
            }
            const bool past_title=boot_wheel_on_||(boot_warning_&&boot_warning_->is_open())||(boot_scan_&&boot_scan_->is_open()); // FE 22 popped: its outro is cut
            for(auto* screen:std::initializer_list<assets::RetailScreen*>{boot_language_.get(),boot_legal_.get(),boot_press_.get(),boot_warning_.get(),boot_scan_.get()})
                if(screen&&screen->is_open()){screen->update(dt);if(!(past_title&&screen==boot_press_.get()))screen->render(pause_vertices,pause_batches);}
            if(boot_wheel_&&boot_wheel_on_){boot_wheel_->update(dt);boot_wheel_->render(pause_vertices,pause_batches);}
        }
        if(movie_overlay_&&movie_slot_){ // ==== story movies ==== last, over the HUD and the menus
            const auto quad=[&](float half_w,float half_h,float shade){
                const auto first=static_cast<std::uint32_t>(pause_vertices.size());
                const float corners[6][4]={{-half_w,-half_h,0.f,0.f},{half_w,-half_h,1.f,0.f},{half_w,half_h,1.f,1.f},{-half_w,-half_h,0.f,0.f},{half_w,half_h,1.f,1.f},{-half_w,half_h,0.f,1.f}};
                for(const auto& c:corners){render::UiVertex v;v.position[0]=c[0];v.position[1]=c[1];v.uv[0]=c[2];v.uv[1]=c[3];
                    v.colour[0]=v.colour[1]=v.colour[2]=shade;v.colour[3]=1.f;v.texture=*movie_slot_;pause_vertices.push_back(v);}
                pause_batches.push_back(render::UiBatch{first,6u,false});};
            quad(1.f,1.f,0.f); // black behind the picture (its texels are opaque; the colour takes them to black)
            const float fit=movie_screen_aspect_>0.f?movie_aspect_/movie_screen_aspect_:1.f;
            quad(fit<1.f?fit:1.f,fit<1.f?1.f:1.f/fit,1.f);
        }
        if (options_ && options_->fps_counter() && !loading_outro && !boot_black_ && !movie_overlay_ && !rendering_video &&
            !(replay_active() && replay_editor_.screen->clean_overlay_hidden())) {
            const auto first = pause_vertices.size();
            render_fps_counter(viewer.frames_per_second());
            assets::place_hud_vertices(assets::HudElement::fps_counter, pause_vertices, first); // ==== Movable HUD ====
        }
        if (!tas_readout_.empty() && !loading_outro && !boot_black_ && !movie_overlay_ && !rendering_video) { // ==== TAS HUD ==== the readout
            const auto first = pause_vertices.size();
            float y = std::max(options_ && options_->fps_counter() ? 54.f : 18.f, tas_readout_top_);
            for (const auto& line : tas_readout_) { draw_hud_label(line, 22.f, y, 20.f, true); y += 22.f; }
            assets::place_hud_vertices(assets::HudElement::fps_counter, pause_vertices, first);
        }
        // ==== shader notice ==== (user 2026-12-17: "if it was just shader compilation thats fine but you need to report that to the
        // user maybe add a loading bar when shaders are compiling") while a simpler picture is up because a shader set is still
        // compiling (a first boot after an update, a first visit to a place or a setting: flat hair and skin, plain decals), the
        // words and a bar under the FPS counter's place, moved with it; gone when the set is in. Not in a rendered video.
        if (const float compiling = viewer.shader_compile_progress(); compiling >= 0.f && !loading_outro && !boot_black_ && !movie_overlay_ && !rendering_video) {
            const auto first = pause_vertices.size();
            float y = options_ && options_->fps_counter() ? 54.f : 18.f;
            if (!tas_readout_.empty()) y = std::max(y, tas_readout_top_) + 22.f * static_cast<float>(tas_readout_.size());
            draw_hud_label("Compiling shaders", 22.f, y, 20.f, true);
            draw_hud_bar(22.f, y + 27.f, 178.f, 5.f, compiling);
            assets::place_hud_vertices(assets::HudElement::fps_counter, pause_vertices, first);
        }
        if (!pause_fe->active() && !loading_outro && !boot_black_ && !movie_overlay_) {
            render_lamp_editor(assets::lamp_editor_panel());
            render_hud_layout_editor(assets::hud_editor_view()); // ==== Movable HUD ==== Edit Layout
            render_plugin_overlay(); // ==== plugins ==== a plugin mod's line and cross (First Person Bhop)
            if (!photo_label.empty()) draw_hud_label(photo_label, 22.f, options_ && options_->fps_counter() ? 54.f : 18.f, 24.f, true);
        }
        if(controller_only_){pause_vertices.clear();pause_batches.clear();draw_controller_cam();} // ==== controller cam ==== a video with no HUD
        viewer.set_ui_frame(pause_vertices,pause_batches);
        const auto& fe_blur=pause_fe->blur();
        render::ScreenBlur screen_blur;
        screen_blur.enabled=fe_blur.enabled;
        screen_blur.radius[0]=fe_blur.radius[0]; screen_blur.radius[1]=fe_blur.radius[1];
        for(int c=0;c<3;++c) screen_blur.tint[c]=static_cast<float>(fe_blur.tint[c])/255.f;
        screen_blur.tint[3]=0.f;
        if(replay_active()||object_dropper_open()||cas_open()||host_only)screen_blur.enabled=false; // replay editor / park editor / Create-A-Skater / a TAS picture: the world shows unblurred
        if((mods_&&mods_->side_bar_open())||(options_&&options_->side_bar_open()))screen_blur.enabled=false; // ==== side bar ==== (Graphics Overhaul's pages: each change shows at once)
        for(auto& [slot,texture]:cas_thumb_uploads_)viewer.update_ui_texture(slot,texture);
        cas_thumb_uploads_.clear();
        if(!pause_fe->active()&&teleport_progress>0.f){ // the teleport static (see set_teleport_progress)
            // TU3's noise pass with no blur: the FE blur passes at radius 0 and tint 1 copy the scene, the last one adds the grain.
            screen_blur=render::ScreenBlur{};
            screen_blur.enabled=true;screen_blur.noise=true;
            marker_noise(screen_blur,(std::min)(teleport_progress,1.f)); // (std::min): windows.h min macro in the UI tests
        }
        viewer.set_screen_blur(screen_blur);
        const auto& events=crossbar->events();
        for(;logged_events<events.size();++logged_events) std::cout << "FE " << events[logged_events] << "\n";
        for(;logged_fe_events<pause_fe->events.size();++logged_fe_events) std::cout << "FE " << pause_fe->events[logged_fe_events] << "\n";
        if (challenge_map) {
            const auto& map_events=challenge_map->events();
            if (map_events.size() < logged_map_events) logged_map_events = 0;
            for(;logged_map_events<map_events.size();++logged_map_events) std::cout << "FE map " << map_events[logged_map_events] << "\n";
        }
    }
    // ---- Original loading screen (screens/main/tiploader + the autosave wheel) ----
    void compact_loading(bool value){compact_loading_=value;}
    bool has_loading_screen() const { return static_cast<bool>(loading_screen); }
    void begin_loading() { if(loading_screen) { refresh_loading_stats();loading_screen->restart(); loading_clock = std::chrono::steady_clock::now();loading_frames=0;loading_max_gap=0; } }
    // One animated loading frame on `viewer` (a placeholder viewer that owns the window). Returns false once the window was closed.
    bool tick_loading(DebugViewer& viewer) {
        if(!loading_screen) return true;
        const auto now=std::chrono::steady_clock::now();
        const double elapsed=std::chrono::duration<double>(now-loading_clock).count();
        loading_max_gap=(std::max)(loading_max_gap,elapsed);++loading_frames;
        const double dt=(std::min)(0.1,elapsed);
        loading_clock=now;
        loading_screen->update(dt);
        pause_vertices.clear(); pause_batches.clear();
        update_save_indicator(dt);
        if(compact_loading_)loading_screen->render_black_transition(pause_vertices,pause_batches);else loading_screen->render(pause_vertices,pause_batches);
        render_save_indicator();save_icon_shot_frame(viewer);
        // ==== loading tips ==== test hooks: SKATE3_TEST_LOADING_SHOT=<png> captures the populated loading picture 15 frames after
        // the intro; with SKATE3_TEST_LOADING_HOLD=<seconds> the first load holds that long (TU3 loads take far longer) and
        // <png stem>-<second>.png is captured every second.
        static const std::string loading_shot=[]{char* e=nullptr;std::size_t n=0;std::string s;if(_dupenv_s(&e,&n,"SKATE3_TEST_LOADING_SHOT")==0&&e)s=e;std::free(e);return s;}();
        static const int loading_hold=[]{char* e=nullptr;std::size_t n=0;int s=0;if(_dupenv_s(&e,&n,"SKATE3_TEST_LOADING_HOLD")==0&&e)s=std::atoi(e);std::free(e);return s;}();
        static int after_intro=-1;static bool holding=false,held=false;static std::chrono::steady_clock::time_point hold_start;static int hold_shot=-1;
        if(!loading_shot.empty()&&loading_screen->intro_complete()){
            ++after_intro;
            if(loading_hold<=0&&after_intro==15){viewer.request_screenshot(loading_shot);std::cout<<"LOADING_SHOT "<<loading_shot<<'\n';}
            if(holding){const int second=static_cast<int>(std::chrono::duration<double>(now-hold_start).count());
                if(second>hold_shot){hold_shot=second;auto p=std::filesystem::path(loading_shot);p.replace_filename(p.stem().string()+"-"+std::to_string(second)+".png");
                    viewer.request_screenshot(p);std::cout<<"LOADING_SHOT "<<p.string()<<'\n';}}
        }
        viewer.set_ui_frame(pause_vertices,pause_batches);
        viewer.set_screen_blur(render::ScreenBlur{});
        const bool open=viewer.frame();
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
        if(open&&loading_hold>0&&!loading_shot.empty()&&!holding&&!held&&after_intro>=0){
            holding=true;hold_start=std::chrono::steady_clock::now();
            while(std::chrono::steady_clock::now()-hold_start<std::chrono::seconds(loading_hold))if(!tick_loading(viewer))break;
            holding=false;held=true;
        }
        return open;
    }
    // Fade the loading screen out over the world that just finished loading (its own outro timeline).
    void begin_loading_outro() { if(compact_loading_){loading_outro=true;return;} if(loading_screen) { loading_screen->begin_outro(); loading_outro=true; } }
    void adopt_loading(PauseMenuHost& other) { compact_loading_=other.compact_loading_;loading_screen=std::move(other.loading_screen);bind_loading_glyphs();loading_clock=other.loading_clock;loading_frames=other.loading_frames;loading_max_gap=other.loading_max_gap;
        if(other.save_indicator_){save_indicator_=std::move(other.save_indicator_);seen_writes_=other.seen_writes_;} } // the save icon keeps its time across the reload
    // ==== saves ==== a host that does not adopt the loading screen (other UI resources) still takes over the save icon: it stays
    // up for TU3's 3.0 s at the same place (save_indicator.hpp State), and writes the old host had not shown yet are not lost
    void adopt_save_icon(PauseMenuHost& other){
        if(&other==this)return;
        seen_writes_=other.seen_writes_;
        if(save_indicator_&&other.save_indicator_)save_indicator_->restore(other.save_indicator_->state());
    }
    void report_loading() const { std::cout<<"LOADING presentation frames="<<loading_frames<<" max_gap_ms="<<loading_max_gap*1000.0;
        if(loading_screen){std::cout<<" modules=";for(std::size_t i=0;i<loading_screen->shown_modules().size();++i)std::cout<<(i?",":"")<<loading_screen->shown_modules()[i];
            std::cout<<" coach_frank="<<(loading_screen->last_coach_frank().empty()?"-":loading_screen->last_coach_frank())<<" hint="<<(loading_screen->last_hint().empty()?"-":loading_screen->last_hint());}
        std::cout<<'\n'; }
    const char* status() const {
        return pause_fe->active()?(pause_fe->in_challenge_map()?"PAUSED | Challenge Map | B back, Y legend":"PAUSED | Start resumes"):"";
    }

private:
    std::vector<std::string> roster_unlocks_;
    bool roster_all_=false;
    assets::WelcomeSetupModel welcome_model;
    std::unique_ptr<assets::WelcomeSetupScreen> welcome_setup;
    PauseMenuHost()=default;

    static std::vector<std::uint8_t> read(const std::filesystem::path& path) {
        skate3::io::ifstream f(path, std::ios::binary);
        if (!f) throw std::runtime_error("cannot open menu asset: " + path.string());
        return skate3::io::read_rest(f);
    }

    std::filesystem::path db_path_;
    std::optional<assets::ProfileProgression> career_progression_;

    // The FE strings of `language` (LanguageManager::LoadLanguage 82D083D8: data\fe\languages\<language>\LANGUAGE_<Name>_Global /
    // _HISTOGRAM_skate3ng.BIN from miscboot.big), then every installed DLC pack's strings in that language as fallbacks.
    static std::shared_ptr<assets::AptLocalization> build_localization(const assets::RetailFrontendFiles& frontend_files,const std::string& language){
        const auto [global_bytes,histogram_bytes]=frontend_files.language(language);
        auto localization=std::make_shared<assets::AptLocalization>(assets::AptLocalization::parse(global_bytes,histogram_bytes));
        std::vector<std::shared_ptr<assets::AptLocalization>> dlc_strings;
        // ==== DLC ==== every installed pack's strings (TU3 loads dlcbig:data\fe\languages\<lang>\*.BIN, sub_826DAB98), e.g.
        // the DLC clothing names Edit Skater shows (ID_CAC_PART_...): LANGUAGE_English_<x>_skate3ng-dlc_<x>.BIN + its HISTOGRAM
        const std::string folder="data/fe/languages/"+language+"/";
        for(const auto& big:assets::find_dlc_bigs())try{
            const assets::BigArchive pack(big);
            const assets::BigEntry* category=nullptr;const assets::BigEntry* histogram=nullptr;
            for(const auto& e:pack.entries()){
                std::string p=e.path;for(auto& c:p)c=c=='\\'?'/':static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if(!p.starts_with(folder)||!p.ends_with(".bin"))continue;
                (p.find("_histogram_")!=std::string::npos?histogram:category)=&e;
            }
            if(category&&histogram)dlc_strings.push_back(std::make_shared<assets::AptLocalization>(assets::AptLocalization::parse(pack.read(*category),pack.read(*histogram))));
        }catch(const std::exception& e){std::cerr<<"DLC strings of "<<big.string()<<" unavailable: "<<e.what()<<'\n';}
        // ==== skate 2 world ==== Skate 2's English strings, searched last (research/SKATE2_WORLD.md): the Skate 2 tab of the Online Challenge
        // Map titles Skate 2's own online games with them (ID_ONLINE_LOCATION_..., OL_SKATE_...). From the user's Skate 2 data
        // (miscboot.big data\fe\languages\english\LANGUAGE_English_{Global,HISTOGRAM}_skate2ng.BIN), read in place.
        if(const auto skate2_data=assets::find_skate2_data())try{
            const assets::BigArchive misc(*skate2_data/"big"/"miscboot.big");
            const auto* global=misc.find("data/fe/languages/english/LANGUAGE_English_Global_skate2ng.BIN");
            const auto* histogram=misc.find("data/fe/languages/english/LANGUAGE_English_HISTOGRAM_skate2ng.BIN");
            if(global&&histogram){dlc_strings.push_back(std::make_shared<assets::AptLocalization>(assets::AptLocalization::parse(misc.read(*global),misc.read(*histogram))));
                std::cout<<"SKATE2_WORLD English strings from "<<misc.path().string()<<" (last fallback)\n";}
            // ==== skate 2 dlc ==== each Skate 2 DLC pack's own English strings (data/fe/languages/english/
            // LANGUAGE_English_<pack>_skate2ng-dlc_<pack>.BIN and its HISTOGRAM): its challenges' titles (f_1x_21_ots_sch_front_dlc_ol ...)
            for(const auto& dlc_pack:assets::skate2_dlc_packs(*skate2_data))try{
                const assets::BigArchive pack(dlc_pack);
                const assets::BigEntry* category=nullptr;const assets::BigEntry* histogram2=nullptr;
                for(const auto& e:pack.entries()){
                    std::string p=e.path;for(auto& c:p)c=c=='\\'?'/':static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    if(!p.starts_with("data/fe/languages/english/language_english_")||!p.ends_with(".bin"))continue;
                    (p.find("_histogram_")!=std::string::npos?histogram2:category)=&e;
                }
                if(category&&histogram2){dlc_strings.push_back(std::make_shared<assets::AptLocalization>(assets::AptLocalization::parse(pack.read(*category),pack.read(*histogram2))));
                    std::cout<<"SKATE2_DLC English strings from "<<dlc_pack.filename().string()<<'\n';}
            }catch(const std::exception& e){std::cerr<<"Skate 2 DLC strings of "<<dlc_pack.string()<<" unavailable: "<<e.what()<<'\n';}
        }catch(const std::exception& e){std::cerr<<"Skate 2 strings unavailable: "<<e.what()<<'\n';}
        // ==== foreign cosmetics ==== Skate 1's English strings, after Skate 2's: the names of its Edit Skater items (ID_CAC_PART_...). From
        // the user's Skate 1 disc (data\big\english.big data\fe\languages\english\LANGUAGE_English_{Global,HISTOGRAM}.BIN), read in place.
        if(const auto skate1_data=assets::find_skate1_data())try{
            const assets::BigArchive english(*skate1_data/"big"/"english.big");
            const auto* global=english.find("data/fe/languages/english/LANGUAGE_English_Global.BIN");
            const auto* histogram=english.find("data/fe/languages/english/LANGUAGE_English_HISTOGRAM.BIN");
            if(global&&histogram){dlc_strings.push_back(std::make_shared<assets::AptLocalization>(assets::AptLocalization::parse(english.read(*global),english.read(*histogram))));
                std::cout<<"SKATE1 English strings from "<<english.path().string()<<" (last fallback)\n";}
        }catch(const std::exception& e){std::cerr<<"Skate 1 strings unavailable: "<<e.what()<<'\n';}
        for(std::size_t k=dlc_strings.size();k-->1;)dlc_strings[k-1]->set_fallback(dlc_strings[k]);
        if(!dlc_strings.empty())localization->set_fallback(dlc_strings.front());
        return localization;
    }
public:
    // ==== startup sequence ==== FrontEndManager::ChangeLanguage 825DF1B8 (the boot's language select): the strings of every screen
    // reloaded in place (the screens keep the pointer), the crossbar's rows named again. Audio and movies stay English (TU3's other
    // folders are not traced).
    void set_language(const std::string& language){
        if(language==assets::apt_language())return;
        try{
            const assets::RetailFrontendFiles files(db_path_.parent_path());
            auto fresh=build_localization(files,language);
            assets::set_apt_language(language);
            if(pause_localization)*pause_localization=std::move(*fresh);else pause_localization=fresh;
            if(crossbar_model&&crossbar_tables){
                const auto progress=crossbar_model->progression;const auto facts=crossbar_model->facts;const auto mode=crossbar_model->mode().key;
                *crossbar_model=assets::CrossbarMenuModel(*crossbar_tables,pause_localization.get(),mode);
                crossbar_model->progression=progress;crossbar_model->facts=facts;
            }
            std::cout<<"LANGUAGE "<<language<<" (the front end's strings reloaded)\n";
        }catch(const std::exception& e){std::cout<<"LANGUAGE "<<language<<" not loaded: "<<e.what()<<" (kept "<<assets::apt_language()<<")\n";}
    }
private:
    void build(PauseMenuOptions& o, const assets::RetailFrontendFiles& frontend_files) {
        roster_unlocks_=o.unlocked_skater_recipes;roster_all_=o.all_skaters;
        audio_volume=std::clamp(o.audio_volume,0.f,1.f);mute_audio=o.mute_audio;
        const auto& db_path = db_path_;
        if(skate3::io::is_regular_file(db_path)){try{sound_db=assets::shared_attrib_database(db_path);}catch(const std::exception& e){std::cerr<<"FE_AUDIO database unavailable: "<<e.what()<<'\n';}}
        // ==== retail direct ==== Options > Music Player's song list (GetDefaultSongList, the static IPOD order): aud_playlists
        // `ipod_playlist`'s IPodSongInfo entries {u32 song id, f32 volume, i32} from db.big, as the music system reads them
        // (viewer/src/music_system.hpp load_playlist_from), entries 1..N: GetMusicPlayerSongIDFromIndex reads element i + 1
        // (tools/menus/export_menu_data.py; the converted private/menu/music.txt held the same 45 ids).
        if(sound_db&&!music_backend.default_songs)try{
            std::vector<std::uint32_t> ids;
            if(const auto* list=sound_db->find_collection("aud_playlists","ipod_playlist"))
                for(const auto& f:sound_db->resolve_all(*list))
                    if(f.value&&f.value->array&&sound_db->name(f.value->type)=="Sk8::Audio::IPodSongInfo")
                        for(const auto& item:f.value->array->items)
                            if(item.size()>=12)ids.push_back(std::uint32_t(item[0])<<24|std::uint32_t(item[1])<<16|std::uint32_t(item[2])<<8|item[3]);
            if(!ids.empty())ids.erase(ids.begin()); // element 0 is not a player song (index i reads element i + 1)
            if(!ids.empty()){
                char first[16];std::snprintf(first,sizeof first,"%08X",ids.front());
                std::cout<<"MUSIC_PLAYER "<<ids.size()<<" songs from db.big aud_playlists ipod_playlist (first "<<first<<")\n";
                music_backend.default_songs=[ids]{return ids;};
            }
        }catch(const std::exception& e){std::cerr<<"MUSIC_PLAYER song list unavailable: "<<e.what()<<'\n';}
        auto audio_big=o.game_big_dir?o.game_big_dir->parent_path()/"audio/audiofiles.big":resolve_demo_asset("../data/audio/audiofiles.big");
        // tools/prepare_audio.py (step "startup") writes the decoded sk8_menu bank to private/startup-audio/sk8_menu.
        if(o.decoded_fe_audio.empty()){const auto prepared=resolve_demo_asset("private/startup-audio/sk8_menu");if(skate3::io::is_directory(prepared))o.decoded_fe_audio=prepared;}
        // FE sounds play on the audio engine (rwac/fe_hud.hpp, TU3 UpdateFEHudSplices 824958F0) straight from the retail
        // sk8_menu bank (SpliceManager slot 5); the decoded WAV folder is no longer needed.
        if(sound_db&&!mute_audio&&skate3::io::is_regular_file(audio_big)){auto& engine=viewer::audio::rwac::AudioEngine::get();
            {auto guard=engine.lock();fe_engine=engine.open_game_audio(audio_big)&&engine.splice_bank(5,"data/audio/sk8_menu.bnk");if(fe_engine)engine.hom_bank();}
            if(fe_engine){engine.start_output();std::cout<<"FE_AUDIO engine bank="<<audio_big.string()<<" (sk8_menu slot 5) volume="<<audio_volume<<'\n';}
            else std::cerr<<"FE_AUDIO engine: sk8_menu bank unavailable"<<'\n';}
        else if(sound_db&&skate3::io::is_regular_file(audio_big)&&skate3::io::is_directory(o.decoded_fe_audio)){try{frontend_sound=std::make_unique<viewer::FrontendSound>(audio_big,o.decoded_fe_audio);std::cout<<"FE_AUDIO ready bank="<<audio_big.string()<<" samples="<<o.decoded_fe_audio.string()<<" volume="<<audio_volume<<'\n';}catch(const std::exception& e){std::cerr<<"FE_AUDIO unavailable: "<<e.what()<<'\n';}}else std::cout<<"FE_AUDIO unavailable: need db.big, audiofiles.big, and decoded sk8_menu WAVs"<<'\n';
        const auto mixmap_path=o.game_big_dir?o.game_big_dir->parent_path()/"audio/MixMapSK8.mxb":resolve_demo_asset("../data/audio/MixMapSK8.mxb");
        if(skate3::io::is_regular_file(mixmap_path)){
            try{
                mixmap_audio=std::make_unique<viewer::audio::MixMapRuntime>(viewer::audio::MixMapFile::parse(read(mixmap_path)));
                for(std::size_t input=1;input<=4;++input)mixmap_audio->set_input(viewer::audio::mixmap_keys::master,input,32767);
                for(int frame=0;frame<5;++frame)mixmap_audio->tick(1.f/60.f);
                std::cout<<"FE_MIXMAP ready file="<<mixmap_path.string()<<" master="<<mixmap_audio->level(viewer::audio::mixmap_keys::master,0)<<'\n';
            }catch(const std::exception& e){std::cerr<<"FE_MIXMAP unavailable: "<<e.what()<<'\n';mixmap_audio.reset();}
        }else std::cout<<"FE_MIXMAP unavailable: retail MixMapSK8.mxb not found; using recovered free-skate master default\n";
        const std::filesystem::path authored_root="data/fe";
        const std::filesystem::path buttons_path=authored_root/"source/images/buttons/xbox360/buttons.rx2";
        pause_localization=build_localization(frontend_files,assets::apt_language());
        // data/fe/fonts/*.bmpFont, bound by their Family field.
        for(const char* font_stem:{"futuraheavy","futurashadow","futuraoverprint","futuraglow"}) {
            const auto metrics_path=std::filesystem::path("data/fe/fonts")/(std::string(font_stem)+".bmpFont");
            const auto atlas_path=std::filesystem::path("data/fe/fonts")/(std::string(font_stem)+".rx2");
            if(!frontend_files.contains(metrics_path.generic_string())||!frontend_files.contains(atlas_path.generic_string())) continue;
            const auto metrics_bytes=frontend_files.read(metrics_path.generic_string()),atlas_bytes=frontend_files.read(atlas_path.generic_string());
            const auto atlas_meta=assets::parse_rx2(atlas_bytes,atlas_path.string());
            auto decoded=assets::decode_rx2_ui_textures(atlas_bytes,atlas_path.string());
            if(atlas_meta.textures.empty()||decoded.empty()) continue;
            const std::string text(metrics_bytes.begin(),metrics_bytes.end());
            const auto family_at=text.find("Family:");
            if(family_at==std::string::npos) continue;
            auto family=text.substr(family_at+7,text.find_first_of("\r\n",family_at)-family_at-7);
            family.erase(0,family.find_first_not_of(' '));
            const auto slot=static_cast<std::uint32_t>(pause_textures.size());
            const auto texture_info=atlas_meta.textures.front();
            pause_textures.insert(pause_textures.end(),std::make_move_iterator(decoded.begin()),std::make_move_iterator(decoded.end()));
            pause_fonts.emplace(family,assets::AptFontBinding{assets::parse_apt_bitmap_font(metrics_bytes),{slot,texture_info.width,texture_info.height}});
        }
        // Native fe_fonts rows supply APT aliases and scales. Bitmap Family/Size
        // alone do not describe the runtime font (notably FuturaOuterGlow).
        auto font_db=db_path;
        if(skate3::io::is_regular_file(font_db)){
            const auto database_shared = assets::shared_attrib_database(font_db); const auto& database = *database_shared;
            for(const char* file:{"futuraheavy","futurashadow","futuraoverprint","futuraglow","futuraouterglow"}){
                const auto* row=database.find_collection("fe_fonts",file);if(!row)continue;
                const auto value=[&](std::string_view field){auto f=database.resolve_field(*row,field);if(!f)throw std::runtime_error("Missing native font field "+std::string(field));return *f->value;};
                const auto source=value("FileName").text();
                const auto bank=std::string(source=="futuraheavy"?"Futura Std Medium":source=="futurashadow"?"Futura Shadow":source=="futuraoverprint"?"Futura Overprint":"Futura Glow");
                const auto found=pause_fonts.find(bank);if(found==pause_fonts.end())continue;
                auto binding=found->second;
                binding.native_layout=assets::AptFontLayout{value("ScaleX").as_float(),value("ScaleY").as_float(),value("OffsetX").as_float(),value("OffsetY").as_float()};
                pause_fonts.insert_or_assign(value("AptName").text(),std::move(binding));
            }
        }
        // ==== Custom Font ==== a set published by the last scene's host names atlas slots of its own table: none until this host's
        // first frame draws the request into its own (update_custom_fonts)
        assets::set_custom_fonts(nullptr);
        std::unordered_map<std::string,std::shared_ptr<assets::AptMovieContext>> movie_cache;
        std::function<std::shared_ptr<assets::AptMovieContext>(const std::string&)> load_movie;
        // ==== replay-camera-menu ==== a movie the base front end does not have is read straight from the installed DLC packs'
        // .big files at run time (TU3 mounts each pack under dlcbig:, Sk8::DLC::Manager::EnumerateContent 0x825810B0): e.g. the
        // Skate.Create pack's data/fe/source/screens/replay2/replay_editor3 / replay_help2 (screens 71 / 74). Nothing is copied.
        std::vector<std::shared_ptr<const assets::BigArchive>> dlc_fe_packs;
        bool dlc_fe_opened=false;
        const auto dlc_fe_file=[&](const std::string& entry)->std::optional<std::pair<std::vector<std::uint8_t>,std::string>>{
            if(!dlc_fe_opened){
                dlc_fe_opened=true;
                for(const auto& big:assets::find_dlc_bigs())try{dlc_fe_packs.push_back(std::make_shared<const assets::BigArchive>(big));}
                    catch(const std::exception& e){std::cerr<<"DLC pack "<<big.string()<<" unavailable for the front end: "<<e.what()<<'\n';}
            }
            for(const auto& pack:dlc_fe_packs)if(const auto* e=pack->find(entry))try{return std::pair{pack->read(*e),pack->path().string()+":"+entry};}
                catch(const std::exception& ex){std::cerr<<"DLC FE file "<<entry<<" unreadable: "<<ex.what()<<'\n';}
            return std::nullopt;
        };
        load_movie=[&](const std::string& key)->std::shared_ptr<assets::AptMovieContext>{
            const auto normalized=std::filesystem::path(key).generic_string();
            if(const auto it=movie_cache.find(normalized);it!=movie_cache.end()) return it->second;
            auto apt_path=authored_root/std::filesystem::path(normalized); apt_path.replace_extension(".apt");
            auto const_path=apt_path; const_path.replace_extension(".const");
            auto geo_path=apt_path; geo_path.replace_extension(".geo");
            auto rx2_path=apt_path; rx2_path.replace_extension(".rx2");
            std::optional<std::vector<std::uint8_t>> dlc_geo,dlc_rx2;std::string dlc_source;
            std::shared_ptr<assets::AptAsset> asset;
            if(frontend_files.contains(apt_path.generic_string())&&frontend_files.contains(const_path.generic_string()))
                asset=std::make_shared<assets::AptAsset>(assets::parse_apt(frontend_files.read(apt_path.generic_string()),frontend_files.read(const_path.generic_string()),apt_path.string()));
            else if(const auto apt=dlc_fe_file("data/fe/"+normalized+".apt")){
                const auto constants=dlc_fe_file("data/fe/"+normalized+".const");
                if(!constants)return {};
                asset=std::make_shared<assets::AptAsset>(assets::parse_apt(apt->first,constants->first,apt->second));
                if(auto g=dlc_fe_file("data/fe/"+normalized+".geo"))dlc_geo=std::move(g->first);
                if(auto t=dlc_fe_file("data/fe/"+normalized+".rx2")){dlc_rx2=std::move(t->first);dlc_source=t->second;}
                std::cout<<"FE movie "<<normalized<<" from DLC "<<apt->second<<'\n';
            }else return {};
            auto context=std::make_shared<assets::AptMovieContext>();
            context->asset=std::move(asset);
            if(dlc_geo) context->geometry=std::make_shared<assets::AptGeometry>(assets::parse_apt_geo(*dlc_geo));
            else if(frontend_files.contains(geo_path.generic_string())) context->geometry=std::make_shared<assets::AptGeometry>(assets::parse_apt_geo(frontend_files.read(geo_path.generic_string())));
            else context->geometry=std::make_shared<assets::AptGeometry>();
            context->fonts=pause_fonts;
            context->fallback_font="Futura Std Medium";
            context->localization_owner=pause_localization;
            context->localization=pause_localization.get();
            movie_cache.emplace(normalized,context);
            if(dlc_rx2||frontend_files.contains(rx2_path.generic_string())) {
                const auto rx2_bytes=dlc_rx2?std::move(*dlc_rx2):frontend_files.read(rx2_path.generic_string());
                const auto rx2_name=dlc_rx2?dlc_source:rx2_path.string();
                const auto rx2=assets::parse_rx2(rx2_bytes,rx2_name);
                auto decoded=assets::decode_rx2_ui_textures(rx2_bytes,rx2_name);
                const auto slot_base=static_cast<std::uint32_t>(pause_textures.size());
                pause_textures.insert(pause_textures.end(),std::make_move_iterator(decoded.begin()),std::make_move_iterator(decoded.end()));
                for(std::size_t i=0;i<rx2.textures.size()&&i<decoded.size();++i) {
                    const auto& texture=rx2.textures[i];
                    const auto slash=texture.name.find_last_of("/\\");
                    const auto stem=texture.name.substr(slash==std::string::npos?0:slash+1);
                    const auto dot=stem.find(".Texture");
                    if(dot==std::string::npos) continue;
                    try { context->texture_slots[std::stoi(stem.substr(0,dot))]={slot_base+static_cast<std::uint32_t>(i),texture.width,texture.height}; } catch(...) {}
                }
            }
            for(const auto& imported:context->asset->imports) {
                auto child=load_movie(std::filesystem::path(imported.file).generic_string());
                if(!child) { std::cerr << "Unresolved APT import " << imported.file << " (" << imported.name << ")\n"; continue; }
                const auto target=std::find_if(child->asset->exports.begin(),child->asset->exports.end(),[&](const auto& e){return e.name==imported.name;});
                if(target==child->asset->exports.end()) { std::cerr << "Missing APT export " << imported.name << " in " << imported.file << "\n"; continue; }
                context->imports[imported.character_id]={child,target->character_id};
            }
            return context;
        };
        // The crossbar rows come from the executable's tables (TU3 memory image, see docs/rendering/PAUSE_MENU.md).
        // ==== xex reader ==== The game hands over the image it maps from your own default.xex + TU3 (retail_tu3.cpp). A host
        // that hands over none (tests, tools) gets SETUP.cmd's prepared default.xex + default.xexp mapped here; --exe-image is
        // for research viewers that hold an image file.
        std::vector<std::uint8_t> fallback;
        if(!o.retail_executable){
            if(!o.exe_image.empty()&&skate3::io::exists(o.exe_image))fallback=read(o.exe_image);
#ifdef SKATE3_HAS_XEX_READER
            else if(const auto xex=skate3::game_files::default_xex(),xexp=skate3::game_files::default_xexp();
                    !xex.empty()&&!xexp.empty()&&skate3::io::is_regular_file(xex)&&skate3::io::is_regular_file(xexp))
                fallback=skate3::xex::map_xex(read(xex),read(xexp)).bytes;
#endif
            else throw std::runtime_error("Crossbar needs your default.xex + TU3 (--retail-xex / --title-update, or SETUP.cmd's prepared files), or --exe-image");
        }
        const std::span<const std::uint8_t> executable_bytes=o.retail_executable?*o.retail_executable:fallback;
        crossbar_tables=std::make_unique<assets::CrossbarTables>(assets::CrossbarTables::extract(executable_bytes,0x82000000u));
        if(!profile_save().statistics().configured())profile_save().configure_statistics(assets::StatsDefinitions::from_tu3(executable_bytes));
        crossbar_model=std::make_unique<assets::CrossbarMenuModel>(*crossbar_tables,pause_localization.get(),o.crossbar_mode);
        crossbar_model->progression=o.career_progress;
        settings_=o.settings;
        goofy_=o.goofy;
        trace_screens_=o.trace_screens;
        if(trace_screens_)for(const auto& mode:crossbar_tables->modes)for(const auto& tab:mode.tabs){ // --menu-trace: every TU3 crossbar mode's rows
            std::cout<<"CROSSBAR_MODE "<<mode.key<<" | "<<tab.category<<" |";
            for(const auto& item:tab.items)std::cout<<' '<<item;
            std::cout<<'\n';
        }
        const auto root_context=load_movie("source/screens/main/core_menu");
        const auto dimmer_context=load_movie("source/screens/main/dimmer");
        if(!root_context) throw std::runtime_error("core_menu movie not found under "+authored_root.string());
        crossbar=std::make_unique<assets::CrossbarScreen>(assets::CrossbarScreen::Movies{root_context,dimmer_context},*crossbar_model);
        // Career > Main > Challenge Map: map/challengemap.swf and the RX2 images it loads by name
        // (image_renderer LoadRX2Texture "fe\source\images\map\<GetDefaultMapTexture>").
        if(const auto map_context=load_movie("source/screens/map/challengemap")) {
            for(const char* image:{"map/map1024"}) {
                const auto rx2_path=authored_root/"source/images"/(std::string(image)+".rx2");
                if(!frontend_files.contains(rx2_path.generic_string())) { std::cerr << "Missing FE image " << rx2_path << "\n"; continue; }
                const auto rx2_bytes=frontend_files.read(rx2_path.generic_string());
                const auto rx2=assets::parse_rx2(rx2_bytes,rx2_path.string());
                auto decoded=assets::decode_rx2_ui_textures(rx2_bytes,rx2_path.string());
                if(decoded.empty()||rx2.textures.empty()) continue;
                std::string key=std::string("fe\\source\\images\\")+image;
                std::replace(key.begin(),key.end(),'/','\\');
                fe_images[key]={static_cast<std::uint32_t>(pause_textures.size()),rx2.textures.front().width,rx2.textures.front().height};
                pause_textures.push_back(std::move(decoded.front()));
            }
            // Challenge map icons (fe_map_icons: "teleport" -> images/icons/mini_teleport.rx2), looked up as "map_icon:<name>".
            for(const char* icon:{"teleport"}) {
                const auto rx2_path=authored_root/"source/images/icons"/(std::string("mini_")+icon+".rx2");
                if(!frontend_files.contains(rx2_path.generic_string())) { std::cerr << "Missing map icon " << rx2_path << "\n"; continue; }
                const auto rx2_bytes=frontend_files.read(rx2_path.generic_string());
                const auto rx2=assets::parse_rx2(rx2_bytes,rx2_path.string());
                auto decoded=assets::decode_rx2_ui_textures(rx2_bytes,rx2_path.string());
                if(decoded.empty()||rx2.textures.empty()) continue;
                fe_images[std::string("map_icon:")+icon]={static_cast<std::uint32_t>(pause_textures.size()),rx2.textures.front().width,rx2.textures.front().height};
                pause_textures.push_back(std::move(decoded.front()));
            }
            // ==== replay editor ==== the timeline marker glyphs (DrawMarkers 0x82509298: fe/source/images/icons/<name>.rx2), "replay:<name>".
            for(const char* icon:{"marker_default","marker_glow","key_default","key_glow"}) {
                const auto rx2_path=authored_root/"source/images/icons"/(std::string(icon)+".rx2");
                if(!frontend_files.contains(rx2_path.generic_string())) { std::cerr << "Missing replay marker " << rx2_path << "\n"; continue; }
                const auto rx2_bytes=frontend_files.read(rx2_path.generic_string());
                const auto rx2=assets::parse_rx2(rx2_bytes,rx2_path.string());
                auto decoded=assets::decode_rx2_ui_textures(rx2_bytes,rx2_path.string());
                if(decoded.empty()||rx2.textures.empty()) continue;
                fe_images[std::string("replay:")+icon]={static_cast<std::uint32_t>(pause_textures.size()),rx2.textures.front().width,rx2.textures.front().height};
                pause_textures.push_back(std::move(decoded.front()));
            }
            // Controller glyphs for CustomButton components ("button_%s.Texture").
            if(frontend_files.contains(buttons_path.generic_string())) {
                const auto rx2_bytes=frontend_files.read(buttons_path.generic_string());
                const auto rx2=assets::parse_rx2(rx2_bytes,buttons_path.string());
                auto decoded=assets::decode_rx2_ui_textures(rx2_bytes,buttons_path.string());
                for(std::size_t t=0;t<decoded.size()&&t<rx2.textures.size();++t) {
                    const auto& name=rx2.textures[t].name;
                    fe_images[name.substr(name.find_last_of("/\\")+1)]={static_cast<std::uint32_t>(pause_textures.size()),rx2.textures[t].width,rx2.textures[t].height};
                    pause_textures.push_back(std::move(decoded[t]));
                }
            }
            // ==== challenge map panel ==== CIC.GetImage names (a location's photo, "fe\source\images\locations\<name>") are read
            // from the retail archives at run time into the photo pool (map_photo); the rest from the preloaded FE images.
            challenge_map=std::make_unique<assets::ChallengeMapScreen>(map_context,challenge_map_model,crossbar_tables.get(),
                [this](std::string_view path)->const assets::AptTextureBinding* {
                    const auto it=fe_images.find(path); return it==fe_images.end()?map_photo(path):&it->second; });
            map_game_big_dir_=o.game_big_dir;
            challenge_map->location_image=[this](std::string_view id)->std::string{ // fe:<record> rows: the record's image field
                if(!id.starts_with("fe:"))return {};
                // ==== location photos ==== a generated one first (location_photo_name)
                if(const auto own=location_photo_name(id);assets::has_image_resource("LP_"+own))return "fe\\ce\\"+own;
                // ==== skate 1 world ==== a Skate 1 place: its photo in Skate 1's own front end (assets/skate1_world.hpp
                // skate1_place_photo); map_photo reads "fe\skate1\<photo>" from the Skate 1 disc's fe/screens.big
                if(id.starts_with("fe:skate1_")){const auto photo=assets::skate1_place_photo(id.substr(10));return photo.empty()?std::string{}:"fe\\skate1\\"+std::string(photo);}
                if(id.starts_with("fe:cm_")){ // ==== custom maps ==== a custom map's rows: the map's picture (add_custom_map_picture), the longest map name that fits
                    static constexpr std::string_view folder="fe\\source\\images\\skatepark\\custom_";
                    std::string best;
                    for(const auto& [key,binding]:fe_images)
                        if(key.starts_with(folder)&&key.size()>best.size()&&id.substr(6).starts_with(std::string(key.substr(folder.size()))+"_"))best=key;
                    return best;
                }
                const auto* db=map_database();
                return db?assets::challenge_map_location_image(*db,id.substr(3)):std::string{};
            };
        }
        if(o.mission_entries){
            const auto overlay=load_movie("source/screens/hud2/actionoverlay2");
            const auto poster=load_movie("source/screens/challenge/challenge_signup");
            entry_screen=std::make_unique<assets::MissionEntryScreen>(overlay,poster,entry_model,[this](std::string_view name)->const assets::AptTextureBinding*{const auto i=fe_images.find(name);return i==fe_images.end()?nullptr:&i->second;});
            if(crossbar_tables)entry_screen->set_apt_keys(crossbar_tables->apt_keys); // the chooser menu compares UpdateInput with AptUp / AptDown / AptNext
        }
        if(const auto movie=load_movie("source/screens/main/chyron"))try{chyron=std::make_unique<assets::ChyronScreen>(movie);}catch(const std::exception& e){std::cout<<"CHYRON unavailable: "<<e.what()<<"\n";}
        if(chyron){ // ==== Media Controls mod ==== the album cover's slot (transparent until the host fills it)
            album_art_slot_=static_cast<std::uint32_t>(pause_textures.size());
            assets::SkateTexture art;art.name="media:album_art";art.width=art.height=kAlbumArtSize;
            art.rgba.assign(static_cast<std::size_t>(kAlbumArtSize)*kAlbumArtSize*4,0);
            pause_textures.push_back(std::move(art));}
        // ==== career story ==== the photo scene's snapshot (screen 39 PhotoTreatment): SetState(1) = FE_SOUND_PHOTO_FLYTHROUGH + the
        // `snapshot` flash with the viewfinder frame (photo-viewfinder-report.md)
        if(const auto photo=load_movie("source/screens/hudComponents/phototreatment"))try{photo_treatment_=std::make_unique<assets::KilledItScreen>(photo,"phototreatment");}catch(const std::exception& e){std::cout<<"PHOTO_TREATMENT unavailable: "<<e.what()<<"\n";}
        if(const auto tutorial=load_movie("source/screens/tutorial_videos/map_tutorial"))try{map_tutorial_=std::make_unique<assets::KilledItScreen>(tutorial,"map_tutorial");}catch(const std::exception& e){std::cout<<"MAP_TUTORIAL unavailable: "<<e.what()<<"\n";}
        // Controller glyphs for CustomButton components ("button_%s.Texture"), when the challenge map did not load them.
        if(frontend_files.contains(buttons_path.generic_string())&&fe_images.find("button_DPad_Up_hud.Texture")==fe_images.end()) {
            const auto rx2_bytes=frontend_files.read(buttons_path.generic_string());
            const auto rx2=assets::parse_rx2(rx2_bytes,buttons_path.string());
            auto decoded=assets::decode_rx2_ui_textures(rx2_bytes,buttons_path.string());
            for(std::size_t t=0;t<decoded.size()&&t<rx2.textures.size();++t) {
                const auto& name=rx2.textures[t].name;
                fe_images.try_emplace(name.substr(name.find_last_of("/\\")+1),assets::AptTextureBinding{static_cast<std::uint32_t>(pause_textures.size()),rx2.textures[t].width,rx2.textures[t].height});
                pause_textures.push_back(std::move(decoded[t]));
            }
        }
        // ==== pause submenus ==== each remaining offline crossbar row and the FE screen template it pushes (the registry in
        // the TU3 image: Options = options/options.swf, TrickTutorial = tricks/trickguide.swf, MusicPlayer =
        // musicplayer/musicplayertest.swf, Extras = main/extras.swf, OfflineProfile = profile/offline_skateProfile.swf,
        // TeamManagement = TeamSkater_Selection/team_management.swf, Replay2 = replay2/replay_editor2.swf, Replay3 =
        // replay2/replay_editor3.swf, ParkSetup = skatepark/parksetup.swf).
        // ==== replay-camera-menu ==== FE state 12 OnEnter 0x826102A8 loads screen 71 (replay_editor3, the Skate.Create pack's
        // movie) when sub_82518AD0(.., "CCF0007") holds, else 72 (replay_editor2); the help 0x82616AD0 74 / 73 the same way.
        // CCF0007 is the pack's DLC_PRODUCT unlock (data/unlocks/creator0_product00000000.unlock); retail TU3 with the pack shows
        // the "Camera" panel the playtest of 654014 lacked.
        const bool skate_create=[&]{try{return assets::dlc_unlock_granted(assets::find_dlc_bigs(),assets::unlock_dlc_product,"CCF0007");}
                                   catch(const std::exception&){return false;}}();
        const char* replay_movie=skate_create?"source/screens/replay2/replay_editor3":"source/screens/replay2/replay_editor2";
        std::cout<<"REPLAY_EDITOR "<<(skate_create?"Skate.Create (CCF0007) granted: replay_editor3 + replay_help2":"stock: replay_editor2 + replay_help")<<'\n';
        for(const auto& [row,movie]:std::initializer_list<std::pair<const char*,const char*>>{
                {"GameSettings","source/screens/options/options"},{"Mods","source/screens/options/options"},
                {"TrickGuide","source/screens/tricks/trickguide"},
                {"MusicPlayer","source/screens/musicplayer/musicplayertest"},{"Extras","source/screens/main/extras"},
                {"SkateProfileOffline","source/screens/profile/offline_skateProfile"},{"MyCareerTeam","source/screens/TeamSkater_Selection/team_management"},
                {"ReplayEditor",replay_movie},{"EnterSkatePark","source/screens/skatepark/parksetup"},
                {"PlayerList","source/screens/online/friends"}}){ // ==== online ==== the Player List (FE state 57's movie)
            const auto context=load_movie(movie);
            if(!context){std::cerr<<"Missing FE movie "<<movie<<" ("<<row<<")\n";continue;}
            try{
                std::unique_ptr<assets::RetailScreen> screen;
                const std::string_view name=row;
                if(name=="PlayerList"){auto list=std::make_unique<assets::PlayerListScreen>(context);player_list_=list.get();screen=std::move(list);} // ==== online ====
                else if(name=="TrickGuide"){auto guide=std::make_unique<assets::TrickGuideScreen>(context);trick_guide_=guide.get(); // ==== trick guide ====
                    if(o.game_big_dir)guide->db_big=*o.game_big_dir/"db.big";screen=std::move(guide);}
                else if(name=="MusicPlayer"){auto player=std::make_unique<assets::MusicPlayerScreen>(context,settings_,&music_backend);music_player_screen_=player.get();screen=std::move(player);}
                else if(name=="GameSettings"){auto options=std::make_unique<assets::OptionsScreen>(context,*crossbar_tables,settings_);options_=options.get();screen=std::move(options);}
                else if(name=="Mods"){
                    auto mods=std::make_unique<assets::OptionsScreen>(context,*crossbar_tables,settings_,"Mods","core:mods/mods");
                    mods_=mods.get();
                    screen=std::move(mods);
                }
                else if(name=="SkateProfileOffline"){
                    auto profile = std::make_unique<assets::ProfileScreen>(context, profile_save(), career_progression());
                    profile->statistics=[this](bool bests){return profile_save().statistics().rows(bests,settings_.units);};
                    screen=std::move(profile);
                }
                else if(name=="Extras"){auto extras=std::make_unique<assets::ExtrasScreen>(context);extras_=extras.get();screen=std::move(extras);}
                else if(name=="MyCareerTeam"){auto team=std::make_unique<assets::TeamManagementScreen>(context);team_=team.get();screen=std::move(team);}
                else if(name=="ReplayEditor"){auto editor=std::make_unique<replay::EditorScreen>(context,replay_editor_.model,skate_create);replay_editor_.screen=editor.get();screen=std::move(editor);}
                else screen=std::make_unique<assets::RetailScreen>(context,row,std::vector<std::string>{});
                configure_screen(*screen);
                submenus_.push_back(std::move(screen));
            }catch(const std::exception& e){std::cerr<<"FE screen "<<row<<" unavailable: "<<e.what()<<'\n';}
        }
        if(auto* const editor=replay_editor_.screen){ // ==== replay editor ==== FE state 13 help, popups, marker glyphs, shake takes, the recording
            editor->marker_textures=editor->textures;
            if(const auto help=load_movie(editor->skate_create?"source/screens/replay2/replay_help2":"source/screens/replay2/replay_help"))try{
                replay_editor_.help=std::make_unique<replay::HelpScreen>(help);configure_screen(*replay_editor_.help);
                replay_editor_.help->help_mode=[editor]{return editor->help_mode_value();};editor->help_screen=replay_editor_.help.get();
            }catch(const std::exception& e){std::cerr<<"FE screen ReplayHelp unavailable: "<<e.what()<<'\n';}
            if(const auto popup=load_movie("source/screens/popup/sk8popup"))try{
                replay_editor_.popup=std::make_unique<assets::ConfirmPopup>(popup);configure_screen(*replay_editor_.popup);editor->popup_screen=replay_editor_.popup.get();
                // ==== replay names ==== Name Replay after Save Replay (EditorScreen::name_popup): the characters a file name may hold
                replay_name_entry_=std::make_unique<assets::TextEntryPopup>(popup);configure_screen(*replay_name_entry_);editor->name_popup=replay_name_entry_.get();
                replay_name_entry_->title_id="#Name Replay";
                for(char c=0x20;c<0x7f;++c)if(std::string_view("\\/:*?\"<>|").find(c)==std::string_view::npos)replay_name_entry_->valid_characters+=c;
            }catch(const std::exception& e){std::cerr<<"Replay popup unavailable: "<<e.what()<<'\n';}
            if(o.game_big_dir)editor->shake_takes=replay::load_shake_takes(*o.game_big_dir/"scene.big"); // ICELite.bin context 1000
            {std::size_t takes=0,frames=0;for(const auto& s:editor->shake_takes)if(!s.frames.empty()){++takes;frames+=s.frames.size();}
             if(takes==0)std::cerr<<"Replay Editor: no camera shake takes (needs --game-data: big/scene.big data/scene/ICELite.bin)\n";
             else std::cout<<"REPLAY shake takes "<<takes<<" ("<<frames<<" frames) from scene.big\n";}
            { // ==== replay studio ==== the Advanced Editor (over the normal editor: its menu's "Advanced Editor" row)
                replay_editor_.studio=std::make_unique<replay::studio::StudioScreen>();
                replay_editor_.advanced_first=o.advanced_replay_editor;
                auto& st=*replay_editor_.studio;
                st.font=fe_font("Futura Std Medium");
                st.links.edits_dir=o.replay_edits_dir.empty()?std::filesystem::path("local")/"replay-edits":o.replay_edits_dir;
                st.links.videos_dir=std::filesystem::absolute(st.links.edits_dir.parent_path()/"videos"); // beside the edits (the playtest: gamedata\videos, as Render Video)
                st.links.skies_dir=std::filesystem::absolute(std::filesystem::path("local")/"mod-data"/"graphics-overhaul"/"skies"); // the Graphics tab's skies (the Graphics Overhaul's folder: ModManager's data dir "local")
                wchar_t module[MAX_PATH]{};
                const std::filesystem::path exe_dir=GetModuleFileNameW(nullptr,module,MAX_PATH)?std::filesystem::path(module).parent_path():std::filesystem::path();
                st.links.fx_roots=replay::studio_play::fx_roots(o.replay_fx_dirs,exe_dir);
                std::cout<<"REPLAY_EDITOR Advanced Editor "<<(o.advanced_replay_editor?"first":"in the menu")<<" (FX packs from";
                for(const auto& d:st.links.fx_roots)std::cout<<' '<<d.string();
                std::cout<<"; font "<<(st.font?"Futura Std Medium":"missing")<<")\n";
            }
            replay_editor_.wire();
        }
        // ==== HUD Style ==== Skate 3's HUD movies kept by key, the HUD screens built from them (build_hud_screens; a switch of the
        // HUD Style mod builds them again from another game's, update_hud_style)
        for(const auto& k:kHudMovieKeys)skate3_hud_movies_.emplace(std::string(k.skate3),load_movie(std::string(k.skate3)));
        build_hud_screens();
        if(const auto board=load_movie("source/screens/hud2/leaderboardhud"))try{ // ==== online name colour boxes ==== the menu's preview
            name_box_preview_=std::make_unique<assets::HudLeaderboardScreen>(board);
            name_box_preview_->localize=[this](std::string_view id){return localize_utf8(id);};
            name_box_preview_->player()->hud_layout=false;} // (not the game's leaderboard: Movable HUD neither moves it nor reads its box)
            catch(const std::exception& e){std::cerr<<"HUD Leaderboard preview unavailable: "<<e.what()<<std::endl;}
        if(const auto timer=load_movie("source/screens/hud2/hudtimer"))try{ // ==== demo files v2 ==== the recording marker
                rec_dot_=std::make_unique<assets::HudTimerScreen>(timer);rec_time_=std::make_unique<assets::HudTimerScreen>(timer);
                {char* e=nullptr;std::size_t n=0;if(_dupenv_s(&e,&n,"SKATE3_REC_MARKER_XY")==0&&e){float a=0,b=0,c=0,d=0,s=0;if(sscanf_s(e,"%f,%f,%f,%f,%f",&a,&b,&c,&d,&s)==5){recording_marker_dot={a,b};recording_marker_time={c,d};recording_marker_dot_scale=s;}}std::free(e);}
                // the dot: the HUD font (Futura Glow) has no circle character, but Futura's full stop is a circle: drawn
                // recording_marker_dot_scale percent large it is the dot, in the movie's red
                rec_dot_text_=".";
                rec_dot_->place(recording_marker_dot[0],recording_marker_dot[1],recording_marker_dot_scale);rec_time_->place(recording_marker_time[0],recording_marker_time[1],100.f);
                std::cout<<"HUD recording marker: hud2/hudtimer (a red full stop at "<<recording_marker_dot_scale<<" %, the time)\n";
                {char* e=nullptr;std::size_t n=0;if(_dupenv_s(&e,&n,"SKATE3_REC_MARKER_DIAG")==0&&e)std::cout<<"HUD recording marker fonts: "<<rec_dot_->font_codes()<<"\nHUD recording marker movie: "<<rec_dot_->describe()<<'\n';std::free(e);}}
            catch(const std::exception& e){std::cerr<<"HUD recording marker unavailable: "<<e.what()<<'\n';rec_dot_.reset();rec_time_.reset();}
        if(const auto context=load_movie("source/screens/hudComponents/challengefailed_small")){
            try{end_failed_=std::make_unique<assets::EndChallengeScreen>(context);configure_screen(*end_failed_);}
            catch(const std::exception& e){std::cerr<<"HUD ChallengeFailed unavailable: "<<e.what()<<'\n';}
        }
        if(const auto context=load_movie("source/screens/unlock/unlockoverlay")){ // ==== career chain ==== the rewards overlay
            try{reward_summary_=std::make_unique<assets::RewardSummaryScreen>(context);configure_screen(*reward_summary_);reward_summary_->trace_log=true;
                // the unlock icons are read on demand into the pooled photo slots (prepare_map_images reserves their sizes)
                reward_summary_->textures=[this](std::string_view name)->const assets::AptTextureBinding*{if(const auto* image=fe_image(name))return image;return map_photo(name);};}
            catch(const std::exception& e){std::cerr<<"Reward summary unavailable: "<<e.what()<<'\n';}
        }
        if(const auto context=load_movie("source/screens/unlock/unlock_milestone")){ // ==== career story ==== the milestone unlock pages
            try{milestone_unlock_=std::make_unique<assets::MilestoneUnlockScreen>(context);configure_screen(*milestone_unlock_);milestone_unlock_->trace_log=true;
                milestone_unlock_->textures=[this](std::string_view name)->const assets::AptTextureBinding*{if(const auto* image=fe_image(name))return image;return map_photo(name);};}
            catch(const std::exception& e){std::cerr<<"Milestone unlock screen unavailable: "<<e.what()<<'\n';}
        }
        if(const auto context=load_movie("source/screens/unlock/unlock_teammate")){ // ==== career story ==== a new teammate
            try{teammate_unlock_=std::make_unique<assets::TeammateUnlockScreen>(context);configure_screen(*teammate_unlock_);teammate_unlock_->trace_log=true;}
            catch(const std::exception& e){std::cerr<<"Teammate unlock screen unavailable: "<<e.what()<<'\n';}
        }
        if(const auto context=load_movie("source/screens/hudComponents/endchallenge_teams")){ // ==== career story ==== the team result
            try{end_teams_=std::make_unique<assets::EndChallengeScreen>(context,"EndChallengeTeams");configure_screen(*end_teams_);
                // ==== career story ==== the result screen's logos: team 0 = the player's own (TeamData logo = attrib_hash64 of a
                // challenge_team_logos name; the images are the ones the team screens registered). The OPPOSING team: no data
                // field or native names its logo, but the game has exactly seven opposing team names (D_TEAMNAME_BAKER,
                // BLACKBOX, CLICHE, DELUXE, GIRL, HESH, PLANB) and exactly seven brand logo files of those names
                // (logo_object_team_brand_logo_<x>): the logo of the team's name (INFERRED from that one-to-one match).
                end_teams_->team_logo=[this](int team,const std::string& shown)->std::string{
                    if(team!=0){
                        std::string brand;
                        for(std::size_t i=0;i<shown.size();++i){const auto c=static_cast<unsigned char>(shown[i]);
                            if(std::isalnum(c))brand.push_back(static_cast<char>(std::tolower(c)));
                            else if(c==0xC3&&i+1<shown.size()&&(static_cast<unsigned char>(shown[i+1])==0xA9||static_cast<unsigned char>(shown[i+1])==0x89)){brand.push_back('e');++i;}} // e acute (Cliche)
                        return fe_images.contains("teamlogo:brand_"+brand)?"teamlogo:brand_"+brand:std::string{};}
                    try{auto& profile=profile_save();
                        const auto* leaf=profile.leaf(assets::save_tag::career_group,assets::kSaveTeamDataTag);
                        if(!leaf)return {};
                        const auto logo=assets::decode_save_team_data(*leaf).logo;
                        for(const auto& [name,asset]:retail_logos_)if(assets::attrib_hash64(name)==logo)return fe_images.contains("teamlogo:"+asset)?"teamlogo:"+asset:std::string{};
                        skate3::io::ifstream list(retail_logos_.empty()?resolve_demo_asset("private/menu/teamlogos.txt"):std::filesystem::path{});
                        for(std::string line;retail_logos_.empty()&&std::getline(list,line);){
                            std::istringstream in(line);std::string tag,name,asset;
                            if(!(in>>tag>>name>>asset)||tag!="logo"||assets::attrib_hash64(name)!=logo)continue;
                            return fe_images.contains("teamlogo:"+asset)?"teamlogo:"+asset:std::string{};}}
                    catch(const std::exception&){}
                    return {};};}
            catch(const std::exception& error){std::cout<<"MISSION_END_SCREEN team result movie unavailable: "<<error.what()<<'\n';}}
        if(const auto context=load_movie("source/screens/challenge/photoselect")){ // ==== career story ==== the photo picker
            try{end_photo_=std::make_unique<assets::EndChallengeScreen>(context,"PhotoSelect");configure_screen(*end_photo_);}
            catch(const std::exception& error){std::cout<<"MISSION_END_SCREEN photo picker movie unavailable: "<<error.what()<<'\n';}}
        if(const auto context=load_movie("source/screens/mags_promo/mags_promo")){ // ==== career story ==== the magazine page (screen 115)
            try{end_magazine_=std::make_unique<assets::EndChallengeScreen>(context,"MagazinePromo");configure_screen(*end_magazine_);}
            catch(const std::exception& error){std::cout<<"MISSION_END_SCREEN magazine movie unavailable: "<<error.what()<<std::endl;}}
        else std::cout<<"MISSION_END_SCREEN magazine movie not found"<<std::endl;
        if(const auto context=load_movie("source/screens/challenge/throwdownresults")){ // ==== career story ==== the 1-Up result
            try{end_throwdown_=std::make_unique<assets::EndChallengeScreen>(context,"ThrowDownEndChallengeOptions");configure_screen(*end_throwdown_);}
            catch(const std::exception& error){std::cout<<"MISSION_END_SCREEN throw-down movie unavailable: "<<error.what()<<'\n';}}
        if(const auto context=load_movie("source/screens/hudComponents/endchallengeoptions")){ // ==== career story ==== the standings table + buttons
            try{end_table_=std::make_unique<assets::EndChallengeScreen>(context,"EndChallengeOptions");configure_screen(*end_table_);}
            catch(const std::exception& error){std::cout<<"MISSION_END_SCREEN standings movie unavailable: "<<error.what()<<'\n';}}
        if(const auto context=load_movie("source/screens/hudComponents/endchallenge_small")){ // ==== missions ==== end-of-challenge result
            try{end_challenge_=std::make_unique<assets::EndChallengeScreen>(context);configure_screen(*end_challenge_);}
            catch(const std::exception& e){std::cerr<<"HUD EndChallenge unavailable: "<<e.what()<<'\n';}
        }
        // Learn > On Screen Help overlays (HUD screens 43 / 42), open for the whole session and shown by the settings flags.
        if(const auto context=load_movie("source/screens/hud2/manualmeter")){
            try{manual_meter_=std::make_unique<assets::ManualMeterHud>(context);configure_screen(*manual_meter_);manual_meter_->open();}
            catch(const std::exception& e){std::cerr<<"HUD ManualMeter unavailable: "<<e.what()<<'\n';}
        }
        if(const auto context=load_movie("source/screens/hud2/trickanalyser")){
            try{trick_analyzer_=std::make_unique<assets::TrickAnalyzerHud>(context);configure_screen(*trick_analyzer_);trick_analyzer_->open();}
            catch(const std::exception& e){std::cerr<<"HUD TrickAnalyzer unavailable: "<<e.what()<<'\n';}
            // ==== trick analyzer ==== the trail colour (component ctor 0x82669700): db.big player_tool_colours (class 0x0058105591BB96CB)
            // trick_analyzer_user_gesture (0x9C94534A5628B11F) Hash_5CCF6D6EB3511F3D, a Vector3 0..255 (retail: 248, 148, 28).
            if(trick_analyzer_&&sound_db)if(const auto* c=sound_db->find_collection(0x0058105591BB96CBull,0x9C94534A5628B11Full))
                if(const auto f=sound_db->resolve_field(*c,0x5CCF6D6EB3511F3Dull);f&&f->value&&f->value->raw.size()>=12){
                    std::array<float,3> rgb{};
                    for(std::size_t k=0;k<3;++k){const auto* q=f->value->raw.data()+4*k;
                        rgb[k]=std::bit_cast<float>(std::uint32_t(q[0])<<24|std::uint32_t(q[1])<<16|std::uint32_t(q[2])<<8|std::uint32_t(q[3]));}
                    trick_analyzer_->set_colour(rgb);
                }
        }
        // skate.Park > New Park (FE state 58, skatepark/parksetup) and its thumbnails (LoadRX2Texture "fe\\source\\images\\skatepark\\<name>").
        if(const auto context=load_movie("source/screens/skatepark/parksetup")){
            try{
                park_setup_=std::make_unique<assets::ParkSetupScreen>(context);configure_screen(*park_setup_);
                // ==== skate.Park ==== OnEnter 0x825D1BF8 from the game's db.big: lots = `world` children of default_skateparks with
                // Hash_0C54AD24155E3220 set, templates = each lot's children with Hash_FC96AC5110FA08F6 set, both by Hash_E69A80EE0520102D.
                park_setup_->records=[this]{
                    std::vector<std::vector<std::string>> out;
                    const auto* db_=park_db?park_db:sound_db.get();
                    if(!db_)return out;
                    const auto cls=assets::attrib_hash64("world");
                    const auto text=[&](const assets::AttribCollection& c,std::uint64_t f){const auto r=db_->resolve_field(c,f);return r&&r->value?r->value->text():std::string();};
                    const auto flag=[&](const assets::AttribCollection& c,std::uint64_t f){const auto r=db_->resolve_field(c,f);bool on=false;if(r&&r->value)for(const auto b:r->value->raw)on|=b!=0;return on;};
                    const auto children=[&](std::uint64_t parent,std::uint64_t f){
                        std::vector<std::pair<int,const assets::AttribCollection*>> v;
                        for(const auto& c:db_->collections())
                            if(c.class_key==cls&&c.parent==parent&&flag(c,f)){
                                int sort=0;if(const auto r=db_->resolve_field(c,0xE69A80EE0520102Dull);r&&r->value&&r->value->raw.size()>=4)sort=r->value->as_int32();
                                v.emplace_back(sort,&c);}
                        std::stable_sort(v.begin(),v.end(),[](const auto& a,const auto& b){return a.first<b.first;});
                        return v;};
                    const auto stream=[&](const assets::AttribCollection& c){const auto r=db_->resolve_field(c,"WorldStream");return r&&r->value?r->value->text():std::string();};
                    for(const auto& [ls,lot]:children(assets::attrib_hash64("default_skateparks"),0x0C54AD24155E3220ull)){
                        const auto lot_name=db_->name(lot->key);
                        out.push_back({"lot",lot_name,text(*lot,0x095E1D9778F0C6F4ull),stream(*lot)});
                        for(const auto& [ts,t]:children(lot->key,0xFC96AC5110FA08F6ull))
                            out.push_back({"template",lot_name,db_->name(t->key),text(*t,0x095E1D9778F0C6F4ull),text(*t,0x6327D79EE89200D8ull),text(*t,0x79B248E8469DC5DAull)});
                    }
                    if(custom_maps){ // ==== custom maps ==== one more lot: every .blend map
                        const auto maps=custom_maps();
                        if(!maps.empty())out.push_back({"lot","custom_maps","#Custom Maps","custom:"});
                        for(const auto& m:maps)out.push_back({"template","custom_maps",m[0],"#"+m[1],"custom_"+custom_map_key(m[0]),m[2]});
                    }
                    std::cout<<"PARK_SETUP lots and templates from db.big: "<<out.size()<<" records\n";
                    if(out.size()!=park_setup_logged_){ // each template's picture name and whether an archive had it (once per record set)
                        park_setup_logged_=out.size();
                        for(const auto& r:out)if(r[0]=="template")
                            std::cout<<"PARK_SETUP template "<<r[2]<<" picture fe\\source\\images\\skatepark\\"<<r[4]
                                     <<(fe_image("fe\\source\\images\\skatepark\\"+r[4])?" loaded":" MISSING")<<'\n';
                    }
                    return out;
                };
                park_setup_->start_park=[this](const assets::ParkSetupScreen::Lot& lot,const assets::ParkSetupScreen::Template& t){
                    park_request_=ParkRequest{lot.world_stream,t.name,t.park_file};
                    std::cout<<"PARK_SETUP start "<<lot.name<<" / "<<t.name<<" (world "<<lot.world_stream<<", "<<t.park_file<<")\n";
                };
                load_park_setup_pictures(o.game_big_dir);
            }catch(const std::exception& e){std::cerr<<"FE screen ParkSetup unavailable: "<<e.what()<<'\n';}
        }
        // skate.Park > My Parks and skate.Reel > My Replays / My Photos (FE state 59, browser/browser): the saved parks (A travels
        // there, as New Park does); the port saves no replays or photos.
        if(const auto context=load_movie("source/screens/browser/browser")){
            try{
                my_parks_=std::make_unique<assets::CommonBrowserScreen>(context);configure_screen(*my_parks_);
                my_parks_->parks_dir=resolve_demo_asset("private/parks");
                // ==== skate.Park ==== the saved parks of the profile's SPARK_SKATER container (park_session.hpp)
                // Thumbnails (Game.ImageRenderer_MemcardLoad, the item's .H JPEG): decoded into reserved 160 x 90 UI slots on demand.
                for(std::size_t k=0;k<park_thumb_bindings_.size();++k){
                    park_thumb_bindings_[k]={static_cast<std::uint32_t>(pause_textures.size()),160,90};
                    assets::SkateTexture blank;blank.name="park_thumb_"+std::to_string(k);blank.width=160;blank.height=90;blank.rgba.assign(160u*90u*4u,0);
                    pause_textures.push_back(std::move(blank));
                }
                park_thumb_ids_.fill(~0u);
                my_parks_->memcard_texture=[this](std::uint32_t id)->std::string{
                    const auto name="memcard:park:"+std::to_string(id);
                    for(std::size_t k=0;k<park_thumb_ids_.size();++k)if(park_thumb_ids_[k]==id){fe_images[name]=park_thumb_bindings_[k];return name;}
                    const auto jpeg=park_session::thumbnail(id);
                    if(jpeg.empty())return {};
                    try{
                        auto image=assets::decode_jpeg(jpeg);
                        if(image.width!=160||image.height!=90)image=assets::resize_bilinear(image,160,90);
                        const auto k=park_thumb_next_++%park_thumb_ids_.size();
                        if(park_thumb_ids_[k]!=~0u)fe_images.erase("memcard:park:"+std::to_string(park_thumb_ids_[k]));
                        park_thumb_ids_[k]=id;
                        assets::SkateTexture t;t.name="park_thumb_"+std::to_string(k);t.width=160;t.height=90;t.rgba=std::move(image.rgba);
                        cas_thumb_uploads_.emplace_back(park_thumb_bindings_[k].slot,std::move(t));
                        fe_images[name]=park_thumb_bindings_[k];
                        std::cout<<"MY_PARKS thumbnail item "<<id<<" -> slot "<<park_thumb_bindings_[k].slot<<'\n';
                        return name;
                    }catch(const std::exception& e){std::cout<<"MY_PARKS thumbnail item "<<id<<" unreadable: "<<e.what()<<'\n';return {};}
                };
                my_parks_->list_parks=[this]{
                    for(std::size_t k=0;k<park_thumb_ids_.size();++k)if(park_thumb_ids_[k]!=~0u){fe_images.erase("memcard:park:"+std::to_string(park_thumb_ids_[k]));park_thumb_ids_[k]=~0u;} // re-read (a save may reuse an id)
                    std::vector<assets::CommonBrowserScreen::Park> out;
                    for(const auto& e:park_session::list_saved()){
                        assets::CommonBrowserScreen::Park p;p.id=e.id;p.name=e.info.name;p.author=e.info.author;
                        const auto& lookup=park_world_lookup?park_world_lookup:park_session::world_lookup;
                        if(lookup){const auto [stream,title]=lookup(e.info.template_id);p.world_stream=stream;p.title=title;}
                        std::cout<<"MY_PARKS item "<<e.id<<" '"<<e.info.name<<"' template "<<std::hex<<e.info.template_id<<std::dec<<" -> world stream '"<<p.world_stream
                                 <<"'"<<(lookup?"":" (no lookup yet)")<<'\n';
                        const auto written=std::chrono::clock_cast<std::chrono::system_clock>(e.written);
                        const std::chrono::year_month_day day{std::chrono::floor<std::chrono::days>(written)};
                        char date[32];std::snprintf(date,sizeof date,"%u/%u/%d",static_cast<unsigned>(day.month()),static_cast<unsigned>(day.day()),static_cast<int>(day.year()));
                        p.date=date;out.push_back(std::move(p));}
                    return out;
                };
                my_parks_->load_park=[this](const assets::CommonBrowserScreen::Park& park){
                    const auto go=[this,park]{ // 0x8262BD38: message 117 (load the body, travel to its world), PopToState(0)
                        if(park.world_stream.empty()||!park_session::stage_load(park.id)){std::cout<<"MY_PARKS cannot load item "<<park.id<<'\n';return;}
                        park_request_=ParkRequest{park.world_stream,"",""};
                        std::cout<<"MY_PARKS load '"<<park.name<<"' (item "<<park.id<<", world "<<park.world_stream<<")\n";
                    };
                    // 0x8262A570: inside a skate.Park world the game asks first (no dirty check on this path)
                    if(in_park_world)show_park_popup("ID_SKATEPARK_LOAD_PARK_CONFIRM",{"ID_COMMON_YES","ID_COMMON_NO"},0,[go](int i){if(i==0)go();},"");
                    else go();
                };
                my_parks_->delete_park=[this](const assets::CommonBrowserScreen::Park& park){ // ID_MEMCARD_PROMPT_DELETE_SKATEPARK [NO, YES]
                    show_park_popup("ID_MEMCARD_PROMPT_DELETE_SKATEPARK",{"ID_COMMON_NO","ID_COMMON_YES"},0,[this,id=park.id](int i){
                        if(i!=1)return;
                        park_session::remove_saved(id);std::cout<<"MY_PARKS deleted item "<<id<<'\n';
                        show_park_popup("ID_COMMON_DELETE_DATA_FINISHED",{"ID_COMMON_OK"},0,[this](int){if(my_parks_&&my_parks_->is_open())my_parks_->refresh();},"");
                    });
                };
                // ==== skate.Reel ==== My Replays (user, 2026-12-19: "make skate reel work have it show demos and replays with demos having a
                // little icon next to them"): the demos and saved replays (reel.hpp), newest first; each thumbnail a card (reel_card_texture:
                // name, map, length, a red dot for a demo) decoded into 8 reserved 320 x 180 UI slots on demand
                for(std::size_t k=0;k<reel_thumb_bindings_.size();++k){
                    reel_thumb_bindings_[k]={static_cast<std::uint32_t>(pause_textures.size()),320,180};
                    assets::SkateTexture blank;blank.name="reel_thumb_"+std::to_string(k);blank.width=320;blank.height=180;blank.rgba.assign(320u*180u*4u,0);
                    pause_textures.push_back(std::move(blank));
                }
                reel_thumb_ids_.fill(-1);
                my_parks_->list_reel=[this]{
                    for(std::size_t k=0;k<reel_thumb_ids_.size();++k)if(reel_thumb_ids_[k]>=0){fe_images.erase("memcard:reel:"+std::to_string(reel_thumb_ids_[k]));reel_thumb_ids_[k]=-1;}
                    const auto demos=reel_demos_folder?reel_demos_folder():std::filesystem::absolute("local/demos");
                    const auto edits=replay_editor_.studio?replay_editor_.studio->links.edits_dir:std::filesystem::path("local")/"replay-edits";
                    std::vector<assets::CommonBrowserScreen::Reel> out;
                    for(const auto& item:replay::studio::reel_list(demos,edits)){
                        assets::CommonBrowserScreen::Reel r;r.name=item.name;r.map=item.map;r.length=replay::studio::reel_length_text(item.seconds);r.demo=item.demo;r.file=item.file;r.thumb=item.thumb;
                        const auto written=std::chrono::clock_cast<std::chrono::system_clock>(item.written);
                        const std::chrono::year_month_day day{std::chrono::floor<std::chrono::days>(written)};
                        char date[32];std::snprintf(date,sizeof date,"%u/%u/%d",static_cast<unsigned>(day.month()),static_cast<unsigned>(day.day()),static_cast<int>(day.year()));
                        r.date=date;out.push_back(std::move(r));}
                    std::cout<<"SKATE_REEL My Replays: "<<out.size()<<" item(s) from "<<demos.string()<<" and "<<edits.string()<<'\n';
                    for(std::size_t i=0;i<out.size()&&i<8;++i)std::cout<<"SKATE_REEL   "<<i<<": "<<(out[i].demo?"[demo] ":"[replay] ")<<out[i].name<<" ("<<out[i].map<<", "<<out[i].length<<", "<<out[i].date<<")\n";
                    return out;
                };
                my_parks_->reel_texture=[this](int index,const assets::CommonBrowserScreen::Reel& r)->std::string{
                    const auto name="memcard:reel:"+std::to_string(index);
                    for(std::size_t k=0;k<reel_thumb_ids_.size();++k)if(reel_thumb_ids_[k]==index){fe_images[name]=reel_thumb_bindings_[k];return name;}
                    const auto k=reel_thumb_next_++%reel_thumb_ids_.size();
                    if(reel_thumb_ids_[k]>=0)fe_images.erase("memcard:reel:"+std::to_string(reel_thumb_ids_[k]));
                    reel_thumb_ids_[k]=index;
                    cas_thumb_uploads_.emplace_back(reel_thumb_bindings_[k].slot,assets::reel_card_texture(r.name,r.map,r.length,r.demo,320,180,"reel_thumb_"+std::to_string(k),r.thumb));
                    fe_images[name]=reel_thumb_bindings_[k];
                    return name;
                };
                my_parks_->open_reel=[this](const assets::CommonBrowserScreen::Reel& r){open_reel_item(r.file,r.demo,false);};
                my_parks_->delete_reel=[this](const assets::CommonBrowserScreen::Reel& r){ // 0x82626C18 -> RequestDelete(2): WARNING, [NO, YES]
                    show_park_popup("ID_MEMCARD_PROMPT_DELETE_REPLAY",{"ID_COMMON_NO","ID_COMMON_YES"},0,[this,file=r.file](int i){
                        if(i!=1)return;
                        // HOST: to the Recycle Bin (the launcher's Reel tab does the same)
                        std::wstring from=file.wstring();from.push_back(L'\0');
                        SHFILEOPSTRUCTW op{};op.wFunc=FO_DELETE;op.pFrom=from.c_str();op.fFlags=FOF_ALLOWUNDO|FOF_NOCONFIRMATION|FOF_SILENT|FOF_NOERRORUI;
                        const int failed=SHFileOperationW(&op);
                        std::cout<<"SKATE_REEL deleted "<<file.string()<<(failed||op.fAnyOperationsAborted?" (failed, code "+std::to_string(failed)+")":std::string(" (to the Recycle Bin)"))<<'\n';
                        if(failed||op.fAnyOperationsAborted)show_park_popup("#"+file.filename().string()+" could not be deleted.",{"ID_COMMON_OK"},0,nullptr,"ID_CROSSBAR_SKATEREEL_MY_REPLAYS");
                        else if(my_parks_&&my_parks_->is_open())my_parks_->refresh();
                    });
                };
            }catch(const std::exception& e){std::cerr<<"FE screen CommonBrowser unavailable: "<<e.what()<<'\n';}
        }
        // Create > Save Park (park modes; flow 0x8270A278): name the park with the keyboard (ID_SKATEPARK_NAME_PARK, its current
        // name), then save. The port's park save: the name in private/parks/<park>.name beside the layout My Parks lists.
        if(const auto context=load_movie("source/screens/popup/sk8popup")){
            try{end_popup_=std::make_unique<assets::ChoicePopup>(context);configure_screen(*end_popup_);} // ==== Party Play ==== over the end options
            catch(const std::exception& e){std::cerr<<"FE screen Popup (end options) unavailable: "<<e.what()<<'\n';}
            try{park_popup_=std::make_unique<assets::ChoicePopup>(context);configure_screen(*park_popup_);} // ==== world spawner ==== the option
            catch(const std::exception& e){std::cerr<<"FE screen Popup unavailable: "<<e.what()<<'\n';}       // popups in the open world too (825C6548)
            if(extras_)try{ // ==== cheat codes ==== Extras > Enter Cheat Code: the keyboard stand-in, drawn over Extras by the screen itself
                cheat_entry_=std::make_unique<assets::TextEntryPopup>(context);configure_screen(*cheat_entry_);extras_->code_popup=cheat_entry_.get();
            }catch(const std::exception& e){std::cerr<<"FE screen Popup (cheat code entry) unavailable: "<<e.what()<<'\n';}
            if(team_)try{ // ==== text entry ==== Edit Skaters > team / teammate name: the same stand-in, drawn over the team screen
                name_entry_=std::make_unique<assets::TextEntryPopup>(context);configure_screen(*name_entry_);team_->name_popup=name_entry_.get();
            }catch(const std::exception& e){std::cerr<<"FE screen Popup (name entry) unavailable: "<<e.what()<<'\n';}
            if(options_)try{ // ==== text entry ==== a settings screen's typed row (HostSettingRow::typed: a video's file name), over the list
                settings_entry_=std::make_unique<assets::TextEntryPopup>(context);configure_screen(*settings_entry_);options_->text_popup=settings_entry_.get();
            }catch(const std::exception& e){std::cerr<<"FE screen Popup (settings entry) unavailable: "<<e.what()<<'\n';}
            if(mods_)try{
                mods_entry_=std::make_unique<assets::TextEntryPopup>(context);
                configure_screen(*mods_entry_);
                mods_->text_popup=mods_entry_.get();
            }catch(const std::exception& e){std::cerr<<"FE screen Popup (mods entry) unavailable: "<<e.what()<<'\n';}
            try{ // ==== Party Play setup ==== a player's name on the setup page (Better Party Play), over the page
                party_entry_=std::make_unique<assets::TextEntryPopup>(context);configure_screen(*party_entry_);
            }catch(const std::exception& e){std::cerr<<"FE screen Popup (party names) unavailable: "<<e.what()<<'\n';}
            try{ // ==== demo names ==== Rename Demo (open_demo_name): printable characters a file name may hold
                demo_name_entry_=std::make_unique<assets::TextEntryPopup>(context);configure_screen(*demo_name_entry_);
                demo_name_entry_->title_id="#Rename Demo";
                for(char c=0x20;c<0x7f;++c)if(std::string_view("\\/:*?\"<>|").find(c)==std::string_view::npos)demo_name_entry_->valid_characters+=c;
            }catch(const std::exception& e){std::cerr<<"FE screen Popup (demo name) unavailable: "<<e.what()<<'\n';}
            try{ // ==== menu search ==== Tab over a list (open_search): 64 printable characters
                search_entry_=std::make_unique<assets::TextEntryPopup>(context);configure_screen(*search_entry_);
                set_search_entry(false);
                search_entry_->accepted=[this](const std::string& words){ // (the screen is still the one it was opened over)
                    if(take_name_)return; // ==== default name ==== taken in search_input
                    if(search_is_code_){challenge_map_model.option_request=0;challenge_map_model.teleport_request="online:code:"+words;return;} // ==== lobby codes ====
                    if(std::exchange(search_is_preset_,false)){ // ==== Custom Selection ==== the current choices saved under the name
                        auto& q=random_picker_;
                        if(q.presets&&q.off&&!words.empty()){(*q.presets)[words]=*q.off;if(q.changed)q.changed();
                            std::cout<<"RANDOM_PICKER preset \""<<words<<"\" saved ("<<q.off->size()<<" off)\n";}
                        return;}
                    if(std::exchange(search_is_pack_,false)){ // ==== challenge maker ==== the chosen ones packed under the name
                        auto& q=random_picker_;
                        if(!q.pack||!q.off||words.empty())return;
                        std::vector<std::string> ids;
                        for(const auto& m:q.maps)if(!q.off->contains("map:"+m.key))ids.push_back(m.key);
                        const auto pack=q.pack;q.open=false;++assets::host_settings().values_revision;
                        std::cout<<"RANDOM_PICKER pack \""<<words<<"\" ("<<ids.size()<<" chosen)\n";
                        pack(words,ids);return;}
                    if(!search_target_&&random_picker_.open){ // ==== Custom Selection ==== the card lists what has the words
                        random_picker_.search=words;random_picker_.cursor=random_picker_.scroll=0;
                        std::cout<<"RANDOM_PICKER search \""<<words<<"\" ("<<random_picker_shown().size()<<" shown)\n";return;}
                    if(search_target_&&search_target_==menu_search()){search_target_->set_search(words);std::cout<<"MENU_SEARCH \""<<search_target_->search()<<"\"\n";}
                    search_target_=nullptr;};
            }catch(const std::exception& e){std::cerr<<"FE screen Popup (menu search) unavailable: "<<e.what()<<'\n';}
            if(!o.map_stem.empty())try{
                save_park_=std::make_unique<assets::TextEntryPopup>(context);configure_screen(*save_park_);
                save_park_->title_id="ID_SKATEPARK_NAME_PARK";
                // 0x8270A278: the keyboard shows the CURRENT park's name (P+592 +0x3A; empty for a new or template park), 16 characters.
                save_park_->initial_text=[]{return park_session::park.record.name;};
                save_park_->accepted=[this](const std::string& name){ // message 124 (an empty entry keeps the old name), then 0x8270A398
                    if(!name.empty())park_session::park.record.name=name.substr(0,16);
                    deferred_.push_back([this]{save_park_checked();});
                };
            }catch(const std::exception& e){std::cerr<<"FE screen Popup unavailable: "<<e.what()<<'\n';}
        }
        // SinglePlayer > Party Play (FE state 31, partyplay/partyplay from the DLC data). A on a location: TU3 starts that challenge
        // as GM_PartyPlay; the host reloads at the challenge's start locator and the deck viewer runs its rounds (party_play_host.hpp).
        if(const auto context=load_movie("source/screens/partyplay/partyplay_start")){ // ==== Party Play ==== FE state 32 (PartyPlayPress_Start)
            try{party_start_=std::make_unique<assets::PartyPlayStartScreen>(context);configure_screen(*party_start_);
                party_start_->format=[this](std::string_view key,int value){return assets::fe_format(localize_utf8(key),{std::to_string(value)});};}
            catch(const std::exception& e){std::cerr<<"FE screen PartyPlayPress_Start unavailable: "<<e.what()<<'\n';}
        }
        if(const auto context=load_movie("source/screens/challenge/throwdownresults")){ // ==== Party Play ==== versus results
            try{throwdown_results_=std::make_unique<assets::ThrowdownResultsScreen>(context);configure_screen(*throwdown_results_);}
            catch(const std::exception& e){std::cerr<<"FE screen ThrowdownResults unavailable: "<<e.what()<<std::endl;}
        }
        // ==== Party Play setup ==== (party_play_setup.hpp; user 2026-12-04) SinglePlayer > Party Play: the Challenge Map with Party
        // Play's listings (fill_party_map), then one settings page drawn on the Mods > Other card (render_settings_grid). TU3's four
        // pages (partyplay/partyplay, FE state 31) are no longer opened. As before, Party Play comes with the "play" pack: the page is
        // made when the pack's ready screen (partyplay/partyplay_start) is there. A on Start: TU3 0x8260F838 sets GM_PartyPlay and
        // starts that challenge in its world; the host reloads at the challenge's start locator and the deck viewer runs its rounds
        // (party_play_host.hpp).
        if(party_start_){
            party_setup_=std::make_unique<assets::PartyPlaySetupScreen>();
            party_setup_->text=[this](std::string_view id){return localize_utf8(id);};
            party_setup_->sound_sink=[this](const std::string& cue){native_sounds_.push_back(cue);};
            party_setup_->text_popup=party_entry_.get();
            party_setup_->party_plus=party_better_;
            // ==== Better Party Play ==== the mod's storage, the keys its page always used (the page and the mod page share them)
            party_setup_->load_saved=[]{assets::PartyPlaySetupScreen::Saved out;out.difficulty=party_saved("difficulty",0);out.cutscenes=party_cutscenes_on();out.countdown=party_flag("countdown",false);out.press_a=party_flag("press_a",true);out.names=party_names();return out;};
            party_setup_->save_number=[](const std::string& key,int value){party_store(key,"n:"+std::to_string(value));};
            party_setup_->save_flag=[](const std::string& key,bool on){party_store(key,on?"b:1":"b:0");};
            party_setup_->save_text=[](const std::string& key,const std::string& text){party_store(key,text.empty()?std::string():"s:"+text);};
            party_setup_->round_count=[this](const std::string& challenge){return party_round_count?party_round_count(challenge):0;};
            party_setup_->start=[this](const assets::PartyPlaySetupScreen::Start& at){
                party_play_physics_=at.difficulty>=0?std::clamp(at.difficulty,0,2):-1;party_play_round_=std::max(-1,at.round);party_play_cutscenes_=at.cutscenes;
                party_play_request_=at.location;party_play_recipes_=at.recipes;
                std::cout<<"PARTY_PLAY start "<<at.location.challenge<<" ("<<at.location.world<<" at "<<at.location.start<<", "<<at.players<<" players)"
                         <<(party_play_physics_>=0?", difficulty "+std::to_string(party_play_physics_):std::string())
                         <<(party_play_round_>0?", 1-Up round "+std::to_string(party_play_round_):std::string())
                         <<(party_play_cutscenes_>=0?std::string(", cutscenes ")+(party_play_cutscenes_?"on":"off"):std::string())<<"\n";
            };
                // The characters from db.big at run time. RECOVERED (export_menu_data.py's notes): the marquee list 0x830C1220 =
                // every leaf characters_marquee (0x82C2BCB8), offered when Hash_95E4332C22316FF9 (layout +8, 0x8260FA08) and
                // Hash_9A19F602E62EC9E0 (+9, 0x82461550) are set; the label Hash_174B301910A902C9 (+4, 0x8260FCE0); collection order.
                party_setup_->load_skaters=[this]{
                    std::vector<assets::PartyPlaySetupScreen::Skater> out;
                    if(!sound_db)return out;
                    const auto& db=*sound_db;
                    const auto* root=db.find_collection("characters_marquee","default");
                    if(!root)return out;
                    std::unordered_set<std::uint64_t> parents;
                    for(const auto& c:db.collections())if(c.class_key==root->class_key)parents.insert(c.parent);
                    const auto set=[&](const assets::AttribCollection& c,std::uint64_t field){const auto f=db.resolve_field(c,field);
                        return f&&f->value&&std::any_of(f->value->raw.begin(),f->value->raw.end(),[](std::uint8_t b){return b!=0;});};
                    std::unordered_set<std::uint64_t> seen;
                    // Ascending collection key: the retail capture opens on John Rattray (01E75E70D00E5847, the lowest key) for
                    // every player (OnEnter sets each index to 0). INFERRED: the Attrib class table walk gives that order.
                    std::vector<std::pair<std::uint64_t,assets::PartyPlaySetupScreen::Skater>> keyed;
                    for(const auto& c:db.collections()){
                        if(c.class_key!=root->class_key||parents.contains(c.key)||!seen.insert(c.key).second)continue;
                        try{
                            if(!set(c,0x95E4332C22316FF9ull)||!set(c,0x9A19F602E62EC9E0ull))continue;
                            const auto label=db.resolve_field(c,0x174B301910A902C9ull);
                            keyed.push_back({c.key,{db.name(c.key),label&&label->value?label->value->text():std::string()}});
                        }catch(const std::exception&){}
                    }
                    std::stable_sort(keyed.begin(),keyed.end(),[](const auto& a,const auto& b){return a.first<b.first;});
                    for(auto& k:keyed)out.push_back(std::move(k.second));
                    std::cout<<"PARTY_PLAY "<<out.size()<<" skaters from db.big characters_marquee\n";
                    return out;};
                party_setup_->load_locations=[this]{
                    auto lists=party_play_locations?party_play_locations():std::array<std::vector<assets::PartyPlaySetupScreen::Location>,4>{};
                    char* trace=nullptr;std::size_t trace_n=0;const bool traced=_dupenv_s(&trace,&trace_n,"SKATE3_PARTY_TRACE")==0&&trace;std::free(trace);
                    if(traced)for(std::size_t e=0;e<lists.size();++e)for(std::size_t i=0;i<lists[e].size();++i) // test aid: the lists in menu order
                        std::cout<<"PARTY_PLAY list "<<e<<' '<<i<<' '<<lists[e][i].challenge<<" \""<<localize_utf8(lists[e][i].title)<<"\"\n";
                    return lists;};
        }
        // Edit Skaters > Edit Skater: Create-A-Skater (FE state 15, cas/createskater).
        if(const auto context=load_movie("source/screens/cas/createskater")){
            try{
                create_skater_=std::make_unique<assets::CreateSkaterScreen>(context,cas_session());configure_screen(*create_skater_);
                // ==== Custom Cosmetics ==== a custom item's tile shows the S3CE badge where a DLC item's shows the DLC icon
                create_skater_->custom_item_icon=assets::AptTextureBinding{add_texture(ce_mods_icon::make_badge_texture()),ce_mods_icon::size,ce_mods_icon::size};
                // ==== foreign cosmetics ==== a Skate 2 / Skate 1 item's tile shows "S2" / "S1" in the movie's own font where the DLC icon is
                create_skater_->game_item_badges=true;
                if(const auto popup=load_movie("source/screens/popup/sk8popup")){ // Edit Skater's confirmations (OpenPopup)
                    cas_popup_=std::make_unique<assets::ConfirmPopup>(popup);configure_screen(*cas_popup_);create_skater_->popup_screen=cas_popup_.get();
                    // ==== hex colours ==== the Colour rows' typed code (a typed entry: typing())
                    cas_hex_entry_=std::make_unique<assets::TextEntryPopup>(popup);configure_screen(*cas_hex_entry_);create_skater_->hex_popup=cas_hex_entry_.get();}
                // Colour swatches (SwatchRenderer_SetColour): solid 4x4 UI textures, one reserved slot per distinct colour on show.
                ensure_swatch_pool();
                create_skater_->solid_texture=[this](std::uint32_t rgba){return swatch_texture(rgba);};
                cas_session().data_dir=resolve_demo_asset("private/menu/cas");cas_session().record_path=resolve_demo_asset("private/cas")/"record.txt";
                create_skater_->finished=[this]{cas_exit_request_=true;std::cout<<"CAS record saved ("<<cas_session().record_path.string()<<")\n";};
                // ==== foreign cosmetics ==== (user 2026-11-30: "make a filter popup that uses the same like bg that the settings page does that lets
                // you toggle off types so you can just show skate 3/2/1 or only custom cosmetics make the filter show up when pressing Y on the
                // controller") Y on a part list opens Game Settings' own screen on a host screen of four On / Off rows, over Edit Skater
                // (the Replay Editor's Render Video pattern: OptionsScreen::open_on + push_overlay); B closes it. The lists change at once.
                register_cas_filter_screen();
                create_skater_->open_filter=[this]{
                    if(!options_)return;
                    register_cas_filter_screen(); // the mod manager clears the registry whenever a mod starts or stops: again if it is gone
                    options_->open_on="core:cas/filter";
                    if(!pause_fe->push_overlay("GameSettings")){options_->open_on.clear();std::cout<<"CAS filter: the settings screen could not be opened\n";}};
                // Thumbnails (GetThumbnailFileName "fe\\cas\\..."): the fe/cas RX2s are streamed into a few reserved UI slots on demand,
                // read at run time from the retail big/fedynamic.big (data/fe/cas/<name>.rx2), then the DLC packs (cas_image_bytes).
                try{
                    cas_fe_big_=open_cas_fe_big(o.game_big_dir);
                    cas_thumb_dir_=cas_fe_big_->path()/"data/fe/cas"; // the pool's identity (cas_image_bytes reads through the archive)
                    std::cout<<"CAS_THUMBS from "<<cas_fe_big_->path().string()<<" data/fe/cas\n";
                    std::vector<std::uint8_t> probe;
                    if(!cas_image_bytes(cas_thumb_dir_,"general/remove",probe))throw std::runtime_error("no data/fe/cas/general/remove.rx2 in "+cas_fe_big_->path().string());
                    auto decoded=assets::decode_rx2_ui_textures(probe,"remove.rx2");
                    if(!decoded.empty()){
                        for(std::size_t k=0;k<cas_thumb_bindings_.size();++k){
                            cas_thumb_bindings_[k]={static_cast<std::uint32_t>(pause_textures.size()),decoded.front().width,decoded.front().height};
                            auto blank=decoded.front();blank.name="cas_thumb_"+std::to_string(k);std::fill(blank.rgba.begin(),blank.rgba.end(),std::uint8_t{0});
                            pause_textures.push_back(std::move(blank));
                        }
                        // ==== retail direct ==== the sponsor logos from the same archive (data/fe/source/images/sponsor_logos), not the
                        // converted work/retail-ui copy (cas_image_bytes reads them through the archive, then the DLC packs)
                        cas_logo_dir_=cas_fe_big_->path()/"data/fe/source/images/sponsor_logos";
                        std::vector<std::uint8_t> logo_bytes;
                        if(!cas_image_bytes(cas_logo_dir_,"default",logo_bytes))throw std::runtime_error("no data/fe/source/images/sponsor_logos/default.rx2 in "+cas_fe_big_->path().string());
                        if(const auto logo=assets::decode_rx2_ui_textures(logo_bytes,"default.rx2");!logo.empty())
                            for(std::size_t k=0;k<cas_logo_bindings_.size();++k){
                                cas_logo_bindings_[k]={static_cast<std::uint32_t>(pause_textures.size()),logo.front().width,logo.front().height};
                                auto blank=logo.front();blank.name="cas_logo_"+std::to_string(k);std::fill(blank.rgba.begin(),blank.rgba.end(),std::uint8_t{0});
                                pause_textures.push_back(std::move(blank));
                            }
                        const auto plain=create_skater_->textures;
                        create_skater_->textures=[this,plain](std::string_view name)->const assets::AptTextureBinding*{
                            if(name.size()>7&&(name.starts_with("fe\\cas\\")||name.starts_with("fe/cas/")))return cas_thumbnail(name.substr(7));
                            static constexpr std::string_view logos="fe\\source\\images\\sponsor_logos\\";
                            if(name.starts_with(logos))return cas_pooled_image(cas_logo_dir_,cas_logo_bindings_,cas_logo_names_,cas_logo_used_,name.substr(logos.size()));
                            return plain?plain(name):nullptr;};
                    }
                }catch(const std::exception& e){std::cerr<<"CAS thumbnails unavailable: "<<e.what()<<'\n';}
            }catch(const std::exception& e){std::cerr<<"FE screen CreateSkater unavailable: "<<e.what()<<'\n';}
        }
        // skate.Park editor (FE state 53, objectdropper/objectdropper), opened with LB + B in a park.
        if(const auto context=load_movie("source/screens/objectdropper/objectdropper")){
            try{object_dropper_=std::make_unique<assets::ObjectDropperScreen>(context,park_edit_);configure_screen(*object_dropper_);
                // the Properties box's Color swatch (mAppearance.mSwatch, swatch_renderer.apt): the selected piece's colour
                ensure_swatch_pool();
                object_dropper_->solid_texture=[this](std::uint32_t rgba){return swatch_texture(rgba);};}
            catch(const std::exception& e){std::cerr<<"FE screen ObjectDropper unavailable: "<<e.what()<<'\n';}
        }
        if(const auto context=load_movie("source/screens/objectdropper/objectquickmenu")){ // ==== skate.Park editor ==== the quick menu (state 54)
            try{quick_menu_=std::make_unique<assets::ObjectQuickMenuScreen>(context,park_edit_);configure_screen(*quick_menu_);
                quick_menu_->closed=[this]{park_edit_.set_fe_mode(park_edit_.resume_mode);};
                // the Color grid (mColorGrid: one swatch_renderer per palette colour, Game.SwatchRenderer_SetColour each)
                ensure_swatch_pool();
                quick_menu_->solid_texture=[this](std::uint32_t rgba){return swatch_texture(rgba);};}
            catch(const std::exception& e){std::cerr<<"FE screen ObjectQuickMenu unavailable: "<<e.what()<<'\n';}
        }
        // Game Settings > Video Calibration (FE state 51, options/videocal.swf), pushed by the Options screen.
        if(const auto context=load_movie("source/screens/options/videocal");context&&options_){
            try{calibration_=std::make_unique<assets::VideoCalibrationScreen>(context);configure_screen(*calibration_);options_->set_video_calibration(calibration_.get());}
            catch(const std::exception& e){std::cerr<<"FE screen VideoCalibration unavailable: "<<e.what()<<'\n';}
        }
        // Extras > Credits (FE state 25, extras/credits.swf), pushed by the Extras screen.
        if(const auto context=load_movie("source/screens/extras/credits");context&&extras_){
            try{credits_=std::make_unique<assets::CreditsScreen>(context);configure_screen(*credits_);extras_->set_credits(credits_.get());}
            catch(const std::exception& e){std::cerr<<"FE screen Credits unavailable: "<<e.what()<<'\n';}
        }
        if(const auto quick=load_movie("source/screens/hud2/hudphonelist")){
            phone_list=std::make_unique<assets::PhoneListScreen>(quick,phone_list_model_);
            phone_list->textures=[this](std::string_view name)->const assets::AptTextureBinding*{const auto i=fe_images.find(name);return i==fe_images.end()?nullptr:&i->second;};
        }
        if(o.setup_resources){if(const auto welcome=load_movie("source/screens/bootflow/welcomescreen"))welcome_setup=std::make_unique<assets::WelcomeSetupScreen>(welcome,welcome_model);}
        if(o.boot_screens){ // ==== startup sequence ==== the retail boot screens, read from the game's front end like every other movie
            if(const auto legal=load_movie("source/screens/bootflow/esrb")){boot_legal_=std::make_unique<BootScreen>(legal,"ESRB");configure_screen(*boot_legal_);}
            else std::cout<<"BOOT no bootflow/esrb movie in the front end\n";
            if(const auto press=load_movie("source/screens/bootflow/pressstart")){boot_press_=std::make_unique<BootScreen>(press,"PressStart");configure_screen(*boot_press_);}
            else std::cout<<"BOOT no bootflow/pressstart movie in the front end\n";
            // FE state 47 FrontEndState_LanguageSelect (screen 94), the autosave warning (popup template 0x17, style 1 = screen 4
            // Sk8AutoSavePopup), the DLC scan's option-less sk8popup (StateDLCFlow::EnumerateDLC 82702428) and the loading tag.
            if(const auto language=load_movie("source/screens/languages/languageselect")){boot_language_=std::make_unique<BootScreen>(language,"LanguageSelect");configure_screen(*boot_language_);}
            else std::cout<<"BOOT no languages/languageselect movie in the front end\n";
            if(const auto warning=load_movie("source/screens/popup/save_warning"))try{
                boot_warning_=std::make_unique<assets::ChoicePopup>(warning);configure_screen(*boot_warning_);
                boot_warning_->title_id="ID_COMMON_WARNING_TITLE";boot_warning_->description_id="MC_AUTOSAVE_WARNING2_PS3";boot_warning_->options={"ID_COMMON_OK"};boot_warning_->cancelable=false;
            }catch(const std::exception& e){std::cout<<"BOOT autosave warning unavailable: "<<e.what()<<'\n';}
            if(const auto scan=load_movie("source/screens/popup/sk8popup"))try{
                boot_scan_=std::make_unique<assets::ChoicePopup>(scan);configure_screen(*boot_scan_);
                boot_scan_->title_id="ID_MAIN_MENU_DOWNLOADABLE_CONTENT";boot_scan_->description_id="ID_DLC_REGISTERING";boot_scan_->options={};boot_scan_->cancelable=false;
            }catch(const std::exception& e){std::cout<<"BOOT DLC scan popup unavailable: "<<e.what()<<'\n';}
            if(const auto wheel=load_movie("source/controls/autosave"))try{boot_wheel_=std::make_unique<BootWheel>(wheel);}
                catch(const std::exception& e){std::cout<<"BOOT loading tag unavailable: "<<e.what()<<'\n';}
        }
        if(const auto fso=load_movie("source/screens/main/freeskate_options"))freeskate_options=std::make_unique<assets::FreeSkateOptionsScreen>(fso,freeskate_model);
        if(const auto autosave=load_movie("source/controls/autosave"))try{save_indicator_=std::make_unique<assets::SaveIndicator>(autosave);} // ==== saves ==== the save icon
            catch(const std::exception& error){std::cerr<<"SAVE_ICON "<<error.what()<<'\n';}
        if(const auto loading_context=load_movie("source/screens/main/tiploader")){loading_screen=std::make_unique<assets::LoadingScreen>(loading_context,load_movie("source/controls/autosave"));
            bind_loading_glyphs();
            // ==== loading tips ==== the Coach Frank lines and hints the tiploader movie asks TipsLoader for (db.big tips_loader / default)
            if(skate3::io::is_regular_file(db_path_))try{const auto db=assets::shared_attrib_database(db_path_);loading_screen->set_tips(assets::read_loading_tips(*db));}
                catch(const std::exception& e){std::cerr<<"LOADING_TIPS unavailable: "<<e.what()<<'\n';}
        }
        pause_fe=std::make_unique<assets::PauseFrontEnd>(*crossbar,challenge_map.get());
        const auto fe_lookup=[this](std::string_view name)->const assets::AptTextureBinding*{const auto i=fe_images.find(name);return i==fe_images.end()?nullptr:&i->second;};
        if(welcome_setup){welcome_setup->textures=fe_lookup;
            welcome_setup->key_up=static_cast<int>(crossbar_tables->apt_keys.at("AptUp"));
            welcome_setup->key_down=static_cast<int>(crossbar_tables->apt_keys.at("AptDown"));
        }
        if(freeskate_options)freeskate_options->textures=fe_lookup;
        pause_fe->set_free_skate_options(freeskate_options.get());
        for(const auto& s:submenus_)pause_fe->add_screen(s->name(),s.get());
        if(mods_){
            crossbar_model->facts.mods_available=true;
            crossbar->mods_icon={add_texture(ce_mods_icon::make_texture()),ce_mods_icon::size,ce_mods_icon::size};
        }
        crossbar->challenge_options_icon={add_texture(ce_challenge_options_icon::make_texture()),ce_challenge_options_icon::size,ce_challenge_options_icon::size};
        crossbar->pbs_icon={add_texture(ce_pbs_icon::make_texture()),ce_pbs_icon::size,ce_pbs_icon::size}; // ==== PB Leaderboard ====
        pb_.links.sound=[this](const char* cue){native_sounds_.emplace_back(cue);};
        {char* e=nullptr;std::size_t n=0;pb_.trace=_dupenv_s(&e,&n,"SKATE3_PB_TRACE")==0&&e&&*e=='1';std::free(e);}
        if(auto card=assets::decode_image_memory(assets::other_panel_file("other_panel.png"))){ // ==== Game Settings > Mods > Other ==== the user's card art
            card->name="ce_other_panel";const auto card_w=card->width,card_h=card->height;
            other_panel_=assets::AptTextureBinding{add_texture(std::move(*card)),card_w,card_h};}
        else std::cout<<"OTHER_PANEL art did not load: the page is drawn in flat shapes\n";
        if(team_)if(auto card=assets::decode_image_memory(assets::other_panel_file("edit_skaters_card.png"))){ // ==== Edit Skaters ==== the narrow card
            card->name="ce_edit_skaters_card";const auto card_w=card->width,card_h=card->height;
            team_->card_art=assets::AptTextureBinding{add_texture(std::move(*card)),card_w,card_h};}
        pause_fe->player_list_ready=[this]{return player_list_&&player_list_->players&&!player_list_->players().empty();}; // ==== online ====
        // Crossbar sub-options (StartHub OnMenuSelect 0x8261E4A0). Learn > On Screen Help (kind 4): sub 0 toggles the Trick
        // Analyzer (+0x9F) and turns the Manual Meter (+0xA1) off, sub 1 the reverse; then PopToState(0) closes the pause menu.
        if(park_setup_)pause_fe->add_screen("ParkSetup",park_setup_.get());
        if(party_setup_){ // ==== Party Play setup ==== the Party Play row (0x8261C57C pushed state 31): the map, then the page
            pause_fe->add_screen(std::string(assets::PauseFrontEnd::kPartySetupRow),party_setup_.get());
            pause_fe->party_map_opening=[this]{return fill_party_map();};
            pause_fe->party_pick=[this]{return take_party_pick();};}
        if(my_parks_)pause_fe->add_screen("CommonBrowser",my_parks_.get()); // skate.Park > My Parks, skate.Reel > My Replays / My Photos (state 59)
        if(save_park_)pause_fe->add_screen("SavePark",save_park_.get());   // Create > Save Park (park modes)
        if(park_popup_)pause_fe->add_screen("ParkPopup",park_popup_.get()); // the park flows' option popups
        if(quick_menu_)pause_fe->add_screen("ObjectQuickMenu",quick_menu_.get()); // the park editor's quick menu (state 54)
        if(object_dropper_)pause_fe->add_screen("ObjectDropper",object_dropper_.get());
        if(create_skater_){
            pause_fe->add_screen("CreateSkater",create_skater_.get());
            if(team_)team_->edit_skater=[this]{team_->close();cas_enter_request_=true;}; // StateCAC: the set loads, then the screen opens
            if(team_)team_->quick_change=[this]{open_quick_change();}; // ==== quick change ==== over the Edit Skaters screen
        }
        // Edit Skaters: the team save, the logo art (Game.ImageRenderer_Load "teamlogo:<asset id>") and the import-skater movie (state 68; only the career story's Preset Skaters opens it, the Edit Skaters menu has no Import Skater row).
        if(team_){
            team_->save_path=resolve_demo_asset("private/cas")/"team.txt";
            team_->profile=&profile_save(); // ==== saves ==== team name / logo / player name in SKATER.P (TeamData, ProfileData)
            team_->online_name=[this]{return online_name?online_name():std::string();};
            team_->rename_online=[this](const std::string& name){return !rename_online||rename_online(name);};
            // ==== skater photo ==== the player card's portrait (FrontEndState_TeamManagement_Profile_0.Texture, 82640EB0 from TeamData
            // slot 1): a reserved slot the host fills with the saved photo, and with a new one when Edit Skater ends (main.cpp
            // "skater photo"); blank (transparent) without a photo, as TU3 registers no texture then. A second reserved slot holds the
            // photo's background while one is taken (research/CAS_SKATER_PHOTO.md).
            portrait_slot_=static_cast<std::uint32_t>(pause_textures.size());
            fe_images["portrait:player"]={*portrait_slot_,kPortraitWidth,kPortraitHeight};
            assets::SkateTexture blank;blank.name="portrait:player";blank.width=kPortraitWidth;blank.height=kPortraitHeight;
            blank.rgba.assign(static_cast<std::size_t>(kPortraitWidth)*kPortraitHeight*4,0);
            pause_textures.push_back(blank);
            team_->portrait_image="portrait:player";
            photo_backdrop_slot_=static_cast<std::uint32_t>(pause_textures.size());
            blank.name="photo:backdrop";
            pause_textures.push_back(blank);
            // ==== story movies ==== one reserved slot for the picture of a movie the story plays in the game (kMovieWidth x
            // kMovieHeight; the frames are fitted to it)
            movie_slot_=static_cast<std::uint32_t>(pause_textures.size());
            blank.name="movie:frame";blank.width=kMovieWidth;blank.height=kMovieHeight;
            blank.rgba.assign(static_cast<std::size_t>(kMovieWidth)*kMovieHeight*4,0);
            for(std::size_t texel=3;texel<blank.rgba.size();texel+=4)blank.rgba[texel]=255; // opaque black: the screen fade draws it before any movie played
            pause_textures.push_back(std::move(blank));
            // ==== career story ==== the photo of a magazine cover challenge (the page's picture: MagazinePromo.GetPhotoMemcardAsset)
            {assets::SkateTexture photo;photo.name="photo:career";photo.width=kCareerPhotoWidth;photo.height=kCareerPhotoHeight;
                photo.rgba.assign(static_cast<std::size_t>(kCareerPhotoWidth)*kCareerPhotoHeight*4,255);
                career_photo_slot_=static_cast<std::uint32_t>(pause_textures.size());
                fe_images["photo:career"]={*career_photo_slot_,kCareerPhotoWidth,kCareerPhotoHeight};
                pause_textures.push_back(std::move(photo));}
            // ==== career story ==== the team logos from the GAME: the choices are the children of db.big's
            // challenge_team_logos/predefined (name `logo_<x>`, asset id text in field C25F26D48CEABD7C) and each picture is
            // data/fe/cas/logos/logo_object_team_logo_<x>_mat.rx2 of fedynamic.big (as the start-up preview reads them). The
            // converted private/menu/teamlogos list is only the fallback when the archives are not there.
            if(const auto* logo_db=park_db?park_db:sound_db.get();logo_db&&o.game_big_dir&&skate3::io::is_regular_file(*o.game_big_dir/"fedynamic.big"))try{
                if(const auto* predefined=logo_db->find_collection("challenge_team_logos","predefined")){
                    const assets::BigArchive frontend(*o.game_big_dir/"fedynamic.big");
                    for(const auto& collection:logo_db->collections()){
                        if(collection.class_key!=predefined->class_key||collection.parent!=predefined->key)continue;
                        const auto field=logo_db->resolve_field(collection,0xC25F26D48CEABD7Cull);
                        auto name=logo_db->name(collection.key);
                        if(!field||!field->value||!field->value->is_text()||!name.starts_with("logo_"))continue;
                        char asset[32];std::snprintf(asset,sizeof asset,"0x%016llx",std::stoull(field->value->text(),nullptr,0));
                        const std::string file="data/fe/cas/logos/logo_object_team_logo_"+name.substr(5)+"_mat.rx2";
                        const auto* entry=frontend.find(file);if(!entry)continue;
                        const auto rx2_bytes=frontend.read(*entry);
                        const auto rx2=assets::parse_rx2(rx2_bytes,file);
                        auto decoded=assets::decode_rx2_ui_textures(rx2_bytes,file);
                        if(decoded.empty()||rx2.textures.empty())continue;
                        fe_images[std::string("teamlogo:")+asset]={static_cast<std::uint32_t>(pause_textures.size()),rx2.textures.front().width,rx2.textures.front().height};
                        pause_textures.push_back(std::move(decoded.front()));
                        retail_logos_.push_back({name,asset});}
                    std::size_t brands=0; // the opposing teams' brand logos (the team result screen)
                    constexpr std::string_view kBrand="data/fe/cas/logos/logo_object_team_brand_logo_";
                    for(const auto& entry:frontend.entries()){
                        if(!entry.path.starts_with(kBrand)||!entry.path.ends_with("_mat.rx2"))continue;
                        const std::string brand=entry.path.substr(kBrand.size(),entry.path.size()-kBrand.size()-8);
                        const auto rx2_bytes=frontend.read(entry);
                        const auto rx2=assets::parse_rx2(rx2_bytes,entry.path);
                        auto decoded=assets::decode_rx2_ui_textures(rx2_bytes,entry.path);
                        if(decoded.empty()||rx2.textures.empty())continue;
                        fe_images["teamlogo:brand_"+brand]={static_cast<std::uint32_t>(pause_textures.size()),rx2.textures.front().width,rx2.textures.front().height};
                        pause_textures.push_back(std::move(decoded.front()));++brands;}
                    if(!retail_logos_.empty()){std::cout<<"TEAM_LOGOS "<<retail_logos_.size()<<" logos + "<<brands<<" brand logos from db.big + fedynamic.big\n";if(team_)team_->set_logos(retail_logos_);}}
            }catch(const std::exception& e){std::cout<<"TEAM_LOGOS not read from the game ("<<e.what()<<"): the converted list\n";retail_logos_.clear();}
            skate3::io::ifstream logos(retail_logos_.empty()?resolve_demo_asset("private/menu/teamlogos.txt"):std::filesystem::path{});
            const auto logo_dir=resolve_demo_asset("private/menu/teamlogos");
            for(std::string line;retail_logos_.empty()&&std::getline(logos,line);){
                std::istringstream in(line);std::string tag,name,asset,file;
                if(!(in>>tag>>name>>asset>>file)||tag!="logo")continue;
                try{
                    const auto rx2_bytes=read(logo_dir/file);
                    const auto rx2=assets::parse_rx2(rx2_bytes,file);
                    auto decoded=assets::decode_rx2_ui_textures(rx2_bytes,file);
                    if(decoded.empty()||rx2.textures.empty())continue;
                    fe_images["teamlogo:"+asset]={static_cast<std::uint32_t>(pause_textures.size()),rx2.textures.front().width,rx2.textures.front().height};
                    pause_textures.push_back(std::move(decoded.front()));
                }catch(const std::exception& e){std::cerr<<"team logo "<<file<<" unavailable: "<<e.what()<<'\n';}
            }
            if(const auto context=load_movie("source/screens/TeamSkater_Selection/import_skater")){
                try{
                    import_skater_=std::make_unique<assets::ImportSkaterScreen>(context);configure_screen(*import_skater_);
                    pause_fe->add_screen("ImportSkater",import_skater_.get()); // ==== career story ==== the New Teammate screen's Preset Skaters (FE 68)
                }catch(const std::exception& e){std::cerr<<"FE screen ImportSkater unavailable: "<<e.what()<<'\n';}
            }
        }
        pause_fe->sub_option_selected=[this](const assets::CrossbarItem& item,int sub){
            if(item.sub_option_kind==2&&!crossbar_model->mode().variants.empty()){ // ==== online ==== Host Actions: Make Session Private / Public
                const bool physics_line=crossbar_model->facts.online_custom_physics>=0; // ==== custom physics ==== (a server with the option)
                if(physics_line&&sub==1){online_host_action_="HostCustomPhysics";std::cout<<"ONLINE_HUB sub-option 1 Host Actions: custom physics\n";return true;} // (main.cpp)
                if(sub==(physics_line?2:1)){ // ==== lobby codes ==== (user 2026-12-15) A copies the lobby code (main.cpp); the menu stays up, the line reads "- Copied"
                    online_host_action_="CopyLobbyCode";crossbar_model->facts.online_code_copied=true;
                    if(crossbar&&crossbar->is_open())crossbar->refresh_row_labels();
                    return false;}
                online_host_action_="HostPrivacy";std::cout<<"ONLINE_HUB sub-option "<<sub<<" Host Actions: privacy\n";return true;
            }
            if(item.sub_option_kind==0){ // skate.Park (0x8261E564): 0 New Park pushes ParkSetup (state 58); 1 My Parks a browser of saved parks
                // (state 59); 2 Community Parks is online; 3 Tutorial starts the tut_park_01 challenge.
                if(sub==0&&park_setup_){pause_fe->open_screen("ParkSetup");return false;}
                if(sub==1&&my_parks_){my_parks_->set_content(assets::CommonBrowserScreen::Content::parks);pause_fe->open_screen("CommonBrowser");return false;}
                if(sub==3){ // 0x8261E68C: teleport to tut_park_01_challengelocator_01 (the tut_skpk_01 sign-up in StartPark), close the menu
                    skate3::io::ifstream parks(resolve_demo_asset("private/menu/parks.txt"));
                    for(std::string line;std::getline(parks,line);)if(line.starts_with("tutorial\t")){
                        const auto a=line.find('\t',9);
                        if(a!=std::string::npos)park_request_=ParkRequest{line.substr(9,a-9),"","",line.substr(a+1)};
                    }
                    // ==== retail direct ==== no converted record: the locator itself, which the host finds among the game's global
                    // locators (content/global_locators, read with the challenge catalogue)
                    if(!park_request_)park_request_=ParkRequest{"DIST_StartPark","","","locator:tut_park_01_challengelocator_01"};
                    std::cout<<"SKATE_PARK Tutorial: to the tut_skpk_01 sign-up in StartPark ("<<park_request_->spawn<<")\n";
                    return false;
                }
                std::cout<<"SKATE_PARK sub-option "<<sub<<" Community Parks: online\n";
                return false;
            }
            if(item.sub_option_kind==3){ // skate.Reel: 0 My Replays, 1 My Photos (local CommonBrowser lists); 2 / 3 community (online)
                if(sub<=1&&my_parks_){my_parks_->set_content(sub==0?assets::CommonBrowserScreen::Content::videos:assets::CommonBrowserScreen::Content::photos);pause_fe->open_screen("CommonBrowser");return false;}
                std::cout<<"SKATE_REEL sub-option "<<sub<<" community: online\n";
                return false;
            }
            if(item.sub_option_kind==4){
                if(sub==0){settings_.trick_analyzer=!settings_.trick_analyzer;if(settings_.trick_analyzer)settings_.manual_meter=false;}
                else if(sub==1){settings_.manual_meter=!settings_.manual_meter;if(settings_.manual_meter)settings_.trick_analyzer=false;}
                std::cout<<"ON_SCREEN_HELP trick_analyzer="<<settings_.trick_analyzer<<" manual_meter="<<settings_.manual_meter<<'\n';
                return true;
            }
            return false;
        };
        // Free Play skater picker (cas/spawnskater). HOST rows: private/menu/skater-roster.txt (tools/skater_roster.py).
        if(const auto picker=load_movie("source/screens/cas/spawnskater")){
            skate3::io::ifstream roster(freeplay_roster_path());
            const auto text16=[](std::string_view s){std::u16string out;for(char c:s)out.push_back(static_cast<char16_t>(static_cast<unsigned char>(c)));return out;};
            // Retail capture: header 'You' / the player's skater 'The Legend' / header 'Pro Skaters:' / the pros alphabetically.
            // HOST: the strings are literal (their FE label ids are not recovered).
            spawn_model.rows.push_back({"",text16("You"),true,false});
            spawn_model.rows.push_back({"player",text16("The Legend"),false,false});
            std::vector<assets::SpawnSkaterModel::Row> pros,others,custom;
            std::set<std::string> roster_recipes; // every recipe the roster added, to skip duplicates in the auto-discovery
            std::optional<assets::BigArchive> marquee; // ==== Free Play characters ==== the game's marquee.big (its recipes enable rows)
            {std::error_code ec;std::filesystem::path path=o.game_big_dir?o.game_big_dir->parent_path()/"content/marquee.big":std::filesystem::path{};
                if(path.empty()||!skate3::io::exists(path,ec))path=resolve_demo_asset("skate 3 data/game/data/content/marquee.big");
                try{if(skate3::io::exists(path,ec)){marquee.emplace(path);call_skater_marquee_path_=path;}}catch(const std::exception& e){std::cout<<"FREEPLAY_ROSTER marquee.big unreadable: "<<e.what()<<'\n';}}
            for(std::string line;std::getline(roster,line);){
                if(!line.empty()&&line.back()=='\r')line.pop_back();
                std::vector<std::string> fields;std::istringstream stream(line);for(std::string field;std::getline(stream,field,'|');)fields.push_back(std::move(field));
                if(fields.size()!=6)throw std::runtime_error("Invalid original FreePlay roster; regenerate tools/cas/export_freeplay_roster.py");
                if(fields[3]=="1")roster_initial_.insert(fields[1]); // ==== Call Skater ==== the native seeds (build_call_skater_rows)
                const bool unlocked=assets::cac::g_unlock_everything||fields[3]=="1"||o.all_skaters||std::find(o.unlocked_skater_recipes.begin(),o.unlocked_skater_recipes.end(),fields[1])!=o.unlocked_skater_recipes.end();
                if(!unlocked)continue;
                assets::SpawnSkaterModel::Row row;row.recipe=fields[1];row.regular_stance=fields[4]=="1";
                row.name=pause_localization->find(fields[2]).value_or(text16(fields[1]));
                const auto native=resolve_demo_asset(std::filesystem::path("private/npcs/pros_f")/(row.recipe+".s3skater"));
                // ==== Free Play characters ==== a skater the game can build: his marquee recipe (the deck viewer builds him from
                // marquee.big, marquee_skater.hpp), else a converted bundle. Never another character in his place.
                row.enabled=skate3::io::exists(native)||(marquee&&marquee->find("data/content/recipe/marquee/"+row.recipe+".xml"));
                roster_recipes.insert(row.recipe);
                if(fields[0]=="pro")pros.push_back(std::move(row));else if(fields[0]=="other")others.push_back(std::move(row));
            }
            // ==== custom skaters ==== auto-discover .s3skater bundles not in the roster (user request): scan the same folders
            // freeplay_row_model() reads, so the model pipeline needs no changes. Names come from the filename.
            {
                const auto prettify=[](std::string s){ // "my_cool_skater" -> "My Cool Skater"
                    bool cap=true;
                    for(char& c:s){ if(c=='_'){c=' ';cap=true;} else if(cap){c=static_cast<char>(std::toupper(static_cast<unsigned char>(c)));cap=false;} }
                    return s;
                };
                for(const char* dir : {"private/npcs/pros_f", "private/npcs/pros"}) {
                    const auto folder=resolve_demo_asset(dir);
                    std::error_code ec;
                    if(!skate3::io::exists(folder,ec)||ec)continue;
                    skate3::io::directory_iterator it(folder,ec),end;
                    if(ec)continue;
                    for(;it!=end;++it) {
                        const auto& entry=*it;
                        if(!entry.is_regular_file()||entry.path().extension()!=".s3skater")continue;
                        const auto recipe=entry.path().stem().string();
                        if(roster_recipes.count(recipe))continue; // already in the roster
                        roster_recipes.insert(recipe);
                        assets::SpawnSkaterModel::Row row;
                        row.recipe=recipe;
                        row.name=text16(prettify(recipe));
                        row.regular_stance=true;
                        row.enabled=true;
                        custom.push_back(std::move(row));
                    }
                }
            }
            const auto append_group=[&](auto& rows,std::u16string title){if(rows.empty())return;std::sort(rows.begin(),rows.end(),[](const auto& a,const auto& b){return a.name<b.name;});spawn_model.rows.push_back({"",std::move(title),true,false});for(auto& row:rows)spawn_model.rows.push_back(std::move(row));};
            append_group(pros,u"Pro Skaters:");append_group(others,u"Other Skaters:");append_group(custom,u"Custom Skaters:");
            // ==== special skaters ==== characters in marquee.big not in the retail roster (big_black, story characters,
            // specials). They build from marquee.big like the pros (marquee_character -> marquee_recipe_model).
            {
                std::vector<assets::SpawnSkaterModel::Row> special;
                static const std::pair<const char*,const char*> kSpecial[] = {
                    {"alex_chalmers","Alex Chalmers"}, {"big_black","Big Black"}, {"coach_frank","Coach Frank"},
                    {"cuz","Cuz"}, {"dem_bones","Dem Bones"}, {"deerman_of_darkwoods","The Deerman"},
                    {"giovanni_reda","Giovanni Reda"}, {"lizard_king","Lizard King"}, {"sammy","Sammy"},
                    {"seb","Seb"}, {"shingo","Shingo"}, {"skate_ambassador","Skate Ambassador"},
                };
                for(const auto& [recipe,display] : kSpecial) {
                    if(roster_recipes.count(recipe))continue; // already in the roster
                    const auto native=resolve_demo_asset(std::filesystem::path("private/npcs/pros_f")/(std::string(recipe)+".s3skater"));
                    const bool available=skate3::io::exists(native)||(marquee&&marquee->find("data/content/recipe/marquee/"+std::string(recipe)+".xml"));
                    if(!available)continue;
                    roster_recipes.insert(recipe);
                    assets::SpawnSkaterModel::Row row;row.recipe=recipe;row.regular_stance=true;
                    row.name=text16(display);row.enabled=true;
                    special.push_back(std::move(row));
                }
                append_group(special,u"Special Skaters:");
            }
            // ==== Skate 2 skaters ==== Skate 2's marquee roster from the player's Skate 2 data (skate2_data config /
            // SKATE2_DATA env), read at run time from Skate 2's own marquee.big. Recipes carry the "s2:" prefix so
            // freeplay_row_model() / marquee_character() route them to the Skate 2 builder (skate2_marquee_skater.hpp).
            {
                std::vector<assets::SpawnSkaterModel::Row> skate2_rows;
                try {
                    if(const auto s2_data=skate3::assets::find_skate2_data()) {
                        const auto s2_chars=skate3::assets::Skate2Characters::open(*s2_data);
                        if(s2_chars) if(const skate3::assets::Skate2Big* s2_marquee=s2_chars->big("marquee")) {
                            static const std::string kPrefix="data\\content\\recipe\\marquee\\";
                            for(const auto& entry : s2_marquee->entries_with_prefix(kPrefix)) {
                                if(entry.size()<=kPrefix.size()+7)continue;
                                if(entry.compare(entry.size()-7,7,".recipe")!=0)continue;
                                std::string name=entry.substr(kPrefix.size(),entry.size()-kPrefix.size()-7);
                                if(name.empty()||name.starts_with("z_"))continue; // props, not skaters
                                // Skip prop variants: *_prop recipes and cuz_can (the prop Cuz)
                                if(name.ends_with("_prop")||name=="cuz_can")continue;
                                const std::string recipe="s2:"+name;
                                if(roster_recipes.count(recipe))continue;
                                roster_recipes.insert(recipe);
                                assets::SpawnSkaterModel::Row row;row.recipe=recipe;row.regular_stance=true;
                                // Display name: special cases first, then "tony_hawk" -> "Tony Hawk"
                                std::string display;
                                if(name=="security_03") display="Security Guard";
                                else if(name.starts_with("ai_skater_")) {
                                    display="AI Skater "+name.substr(10); // ai_skater_01 -> "AI Skater 01"
                                } else {
                                    display=name;bool cap=true;
                                    for(char& c:display){if(c=='_'){c=' ';cap=true;}else if(cap){c=static_cast<char>(std::toupper(static_cast<unsigned char>(c)));cap=false;}}
                                }
                                row.name=text16(display);row.enabled=true;
                                skate2_rows.push_back(std::move(row));
                            }
                        }
                    }
                } catch(const std::exception& e) { std::cout<<"FREEPLAY_ROSTER Skate 2 skaters unavailable: "<<e.what()<<'\n'; }
                append_group(skate2_rows,u"Skate 2 Skaters:");
            }
            // ==== Skate 1 skaters ==== Skate 1's marquee roster from the player's Skate 1 data (skate1_data config /
            // SKATE1_DATA env), read at run time from Skate 1's own marquee.big. Recipes carry the "s1:" prefix so
            // freeplay_row_model() / marquee_character() route them to the Skate 1 builder (skate1_marquee_skater.hpp).
            {
                std::vector<assets::SpawnSkaterModel::Row> skate1_rows;
                try {
                    if(const auto s1_data=skate3::assets::find_skate1_data()) {
                        const auto s1_chars=skate3::assets::Skate1Characters::open(*s1_data);
                        if(s1_chars) if(const skate3::assets::Skate1Big* s1_marquee=s1_chars->big("marquee")) {
                            static const std::string kPrefix="data/content/recipe/marquee/";
                            static const char* kSkip[]={"hand","photographer_mike","tutorial_skater","a_hero_skater"};
                            for(const auto& entry : s1_marquee->entries_with_prefix(kPrefix)) {
                                if(entry.size()<=kPrefix.size()+7)continue;
                                if(entry.compare(entry.size()-7,7,".recipe")!=0)continue;
                                std::string name=entry.substr(kPrefix.size(),entry.size()-kPrefix.size()-7);
                                if(name.empty())continue;
                                bool skip=false;for(const char* s:kSkip)if(name==s){skip=true;break;}
                                if(skip)continue;
                                const std::string recipe="s1:"+name;
                                if(roster_recipes.count(recipe))continue;
                                roster_recipes.insert(recipe);
                                assets::SpawnSkaterModel::Row row;row.recipe=recipe;row.regular_stance=true;
                                // Display name: Ambient_Skater_01 -> "AI Skater 01", ip_eric -> "Eric", else prettified
                                std::string display,lower_name=name;
                                for(char& c:lower_name)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                                if(lower_name.starts_with("ambient_skater_")) display="AI Skater "+name.substr(15);
                                else if(lower_name.starts_with("ip_")) {
                                    display=name.substr(3);
                                    // strip a trailing digit (ip_mike1 -> "Mike")
                                    if(!display.empty()&&std::isdigit(static_cast<unsigned char>(display.back())))display.pop_back();
                                    bool cap=true;
                                    for(char& c:display){if(c=='_'){c=' ';cap=true;}else if(cap){c=static_cast<char>(std::toupper(static_cast<unsigned char>(c)));cap=false;}}
                                } else {
                                    display=name;bool cap=true;
                                    for(char& c:display){if(c=='_'){c=' ';cap=true;}else if(cap){c=static_cast<char>(std::toupper(static_cast<unsigned char>(c)));cap=false;}}
                                }
                                row.name=text16(display);row.enabled=true;
                                skate1_rows.push_back(std::move(row));
                            }
                        }
                    }
                } catch(const std::exception& e) { std::cout<<"FREEPLAY_ROSTER Skate 1 skaters unavailable: "<<e.what()<<'\n'; }
                append_group(skate1_rows,u"Skate 1 Skaters:");
            }
            if(!roster.is_open())std::cerr<<"FREEPLAY_ROSTER original inputs missing; only player available (export_freeplay_roster.py)\n";
            spawn_model.highlight=1; // 'The Legend'
            if(spawn_model.rows.size()>1){
                spawn_skater=std::make_unique<assets::SpawnSkaterScreen>(picker,spawn_model);
                spawn_skater->textures=fe_lookup;
                if(const auto up=crossbar_tables->apt_keys.find("AptUp");up!=crossbar_tables->apt_keys.end())spawn_skater->key_up=up->second;
                if(const auto down=crossbar_tables->apt_keys.find("AptDown");down!=crossbar_tables->apt_keys.end())spawn_skater->key_down=down->second;
                pause_fe->set_spawn_skater(spawn_skater.get());
                // ==== Call Skater ==== the same movie in SkateWith mode (100); its rows: build_call_skater_rows, on every open.
                build_call_skater_rows(called_model_);
                skate_with=std::make_unique<assets::SkateWithScreen>(picker,called_model_);
                skate_with->screen().textures=fe_lookup;skate_with->screen().key_up=spawn_skater->key_up;skate_with->screen().key_down=spawn_skater->key_down;
                skate_with->refresh=[this](assets::SpawnSkaterModel& m){build_call_skater_rows(m);};
                if(const auto popup=load_movie("source/screens/popup/sk8popup"))try{ // OnMenuSelect 8264DB30: OpenPopup
                    skate_with_popup_=std::make_unique<assets::ChoicePopup>(popup);configure_screen(*skate_with_popup_);skate_with->popup=skate_with_popup_.get();
                }catch(const std::exception& e){std::cerr<<"FE screen Call Skater popup unavailable: "<<e.what()<<'\n';}
                pause_fe->add_screen("SkateWith",skate_with.get());
                try{ // ==== skater setups ==== Edit Skaters > Swap Skater: the same movie in Free Play mode, its own rows and popups
                    swap_skater_=std::make_unique<assets::SwapSkaterScreen>(picker,swap_model_);
                    swap_skater_->screen().textures=fe_lookup;swap_skater_->screen().key_up=spawn_skater->key_up;swap_skater_->screen().key_down=spawn_skater->key_down;
                    swap_skater_->refresh=[this](assets::SpawnSkaterModel& m){build_swap_rows(m);};
                    swap_skater_->next_name=[this]{return assets::SkaterSetups::next_name(assets::SkaterSetups(skater_setups_dir()).list());};
                    if(const auto popup=load_movie("source/screens/popup/sk8popup")){
                        swap_popup_=std::make_unique<assets::ChoicePopup>(popup);configure_screen(*swap_popup_);swap_skater_->popup=swap_popup_.get();
                        swap_name_=std::make_unique<assets::TextEntryPopup>(popup);configure_screen(*swap_name_);swap_skater_->name_popup=swap_name_.get();
                    }
                    pause_fe->add_screen("SwapSkater",swap_skater_.get());
                    if(team_)team_->swap_skater=[this]{team_->close();swap_enter_request_=true;}; // the set loads, then the list opens over it
                }catch(const std::exception& e){std::cerr<<"FE screen Swap Skater unavailable: "<<e.what()<<'\n';swap_skater_.reset();}
            }
        }
        { // ==== controller cam ==== its pictures: the controller folder's PNGs where there are some, else the game's own (built in)
            controller_cam_source_=controller_cam_.load(replay::controller_images_folder(),pause_textures);
            std::cout<<"CONTROLLER_CAM "<<controller_cam_source_<<'\n';
        }
        { // ==== retail arrows ==== the game's own option arrows (mArrowleft / mArrowright on every option row of the retail Options
          // screens: a 16 x 16 chevron bitmap and the glow blob behind it) for the host's settings grids (Mods > Other, the Party
          // Play page), found in the loaded movies' definitions: the sprite placed under that name, through imports, to its bitmaps.
            const auto same=[](std::string_view a,std::string_view b){
                return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin(),[](char x,char y){return std::tolower(static_cast<unsigned char>(x))==std::tolower(static_cast<unsigned char>(y));});};
            // every bitmap a character draws (a shape's textured elements; a sprite's first-frame placements), through imports
            std::function<void(const assets::AptMovieContext&,std::uint32_t,int,std::vector<assets::AptTextureBinding>&)> bitmaps=
                [&](const assets::AptMovieContext& m,std::uint32_t id,int depth,std::vector<assets::AptTextureBinding>& out){
                    if(depth>6)return;
                    if(const auto imp=m.imports.find(id);imp!=m.imports.end()){if(imp->second.movie)bitmaps(*imp->second.movie,imp->second.character_id,depth+1,out);return;}
                    if(m.geometry)if(const auto* shape=m.geometry->shape(static_cast<std::int32_t>(id)))
                        for(const auto& e:shape->elements)
                            if(e.kind==assets::AptGeometryElement::Kind::texture_clamped||e.kind==assets::AptGeometryElement::Kind::texture_wrapped)
                                if(const auto s=m.texture_slots.find(e.texture_id);s!=m.texture_slots.end())out.push_back(s->second);
                    if(m.asset&&id<m.asset->characters.size()&&m.asset->characters[id]&&m.asset->characters[id]->kind==assets::AptCharacter::Kind::sprite&&!m.asset->characters[id]->frames.empty())
                        for(const auto& c:m.asset->characters[id]->frames.front().controls)
                            if(c.kind==assets::AptControl::Kind::place&&c.placement.character_id)bitmaps(m,c.placement.character_id,depth+1,out);};
            const auto find=[&](std::string_view name)->std::vector<assets::AptTextureBinding>{
                for(const auto& [path,m]:movie_cache){
                    if(!m||!m->asset)continue;
                    for(const auto& ch:m->asset->characters){
                        if(!ch||ch->kind!=assets::AptCharacter::Kind::sprite)continue;
                        for(const auto& frame:ch->frames)for(const auto& c:frame.controls)
                            if(c.kind==assets::AptControl::Kind::place&&c.placement.name&&same(*c.placement.name,name)&&c.placement.character_id){
                                std::vector<assets::AptTextureBinding> out;bitmaps(*m,c.placement.character_id,0,out);
                                if(!out.empty()){std::cout<<"RETAIL_ARROWS "<<name<<" in "<<path<<':';for(const auto& b:out)std::cout<<" slot "<<b.slot<<' '<<b.width<<'x'<<b.height;std::cout<<'\n';return out;}
                            }
                    }
                }
                return {};};
            // controls/highlight_selector's arrow sprites draw the selector bar's glow pieces too (32 x 32, 8 x 32), then a 32 x 16 glow
            // and the 16 x 16 chevron (one bitmap for both sides): the chevron is the square one, its glow the 2:1 one
            const auto pick=[](const std::vector<assets::AptTextureBinding>& found,bool chevron)->std::optional<assets::AptTextureBinding>{
                std::optional<assets::AptTextureBinding> best;
                for(const auto& b:found){
                    const bool fits=chevron?b.width==b.height&&b.width<=16:b.width==2*b.height&&b.height<=16;
                    if(fits&&(!best||b.width*b.height<best->width*best->height))best=b;}
                return best;};
            const auto left=find("mArrowleft"),right=find("mArrowright");
            retail_arrow_left_=pick(left,true);retail_arrow_right_=pick(right,true);retail_arrow_glow_=pick(left,false);
            if(!retail_arrow_left_)std::cout<<"RETAIL_ARROWS not found in the loaded movies: the settings grids draw their own chevrons\n";
        }
        std::cout << "FrontEnd screen registry: " << crossbar_tables->screen_templates.size() << " templates";
        for(const auto& screen : crossbar_tables->screen_templates) if(screen.name=="TeamManagement"||screen.name=="OfflineProfile"||screen.name=="FreeSkateOption"||screen.name=="PartyPlay") std::cout << " [" << screen.name << "=" << screen.movie << "]";
        std::cout << std::endl;
        std::cout << "Crossbar: mode " << crossbar_model->mode().key << " (" << crossbar_tables->items.size() << " items) movies="
                  << movie_cache.size() << " textures=" << pause_textures.size() << (challenge_map?" challenge map ready":"") << "\n";
    }

    assets::MissionEntryModel entry_model;
    std::shared_ptr<assets::AptLocalization> pause_localization;
    std::vector<assets::SkateTexture> pause_textures;
    // ==== controller cam ==== its pictures (UI slots in pause_textures), the skin picked, this frame's inputs
    replay::ControllerCam controller_cam_;std::string controller_cam_source_;
    replay::ControllerSkin controller_skin_=replay::ControllerSkin::off;std::optional<replay::ControllerInput> controller_input_;bool controller_only_=false;
    std::optional<float> controller_bottom_;
    // Bottom right, 22 % of the screen's height, like a stream's GamePad Viewer overlay; over the replay, under the editor's screens.
    void draw_controller_cam(){
        if(controller_skin_==replay::ControllerSkin::off||!controller_input_||loading_outro||boot_black_||movie_overlay_||cutscene_)return;
        const auto screen=assets::apt_screen();
        if(!screen.width||!screen.height)return;
        const float aspect=static_cast<float>(screen.width)/static_cast<float>(screen.height),margin=0.06f;
        const auto first=pause_vertices.size();
        controller_cam_.draw(controller_skin_,*controller_input_,1.f-margin/aspect,controller_bottom_.value_or(1.f-margin),0.44f,aspect,pause_vertices,pause_batches);
        assets::place_hud_vertices(assets::HudElement::controller_cam,pause_vertices,first); // ==== Movable HUD ====
    }
    std::map<std::uint32_t, std::array<float,4>> lamp_glyph_bounds_;
    std::map<std::string,assets::AptFontBinding> pause_fonts;
    std::vector<render::UiVertex> pause_vertices;
    std::vector<render::UiBatch> pause_batches;
    std::unique_ptr<assets::CrossbarTables> crossbar_tables;
    std::unique_ptr<assets::CrossbarMenuModel> crossbar_model;
    std::unique_ptr<assets::CrossbarScreen> crossbar;
    assets::ChallengeMapModel challenge_map_model;
    std::map<std::string,assets::AptTextureBinding,std::less<>> fe_images; // fe\source\images\... -> UI texture slot
    std::unique_ptr<assets::ChallengeMapScreen> challenge_map;
    std::unique_ptr<assets::PauseFrontEnd> pause_fe;
    std::unique_ptr<assets::MissionEntryScreen> entry_screen;
    void refresh_loading_stats(){
        const auto seed=static_cast<std::uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count());
        loading_screen->set_stats(profile_save().statistics().loading_rows(16,settings_.units,seed));
        loading_screen->seed_tips(seed^0x9E3779B9u); // ==== loading tips ==== the pick (TU3: the profile RNG, +244)
    }
    std::unique_ptr<assets::LoadingScreen> loading_screen;
    // ==== saves ==== the game's save icon (autosave control's save tag), shown for each memcard write (profile and content saves
    // call save_icon::notify_write) at the place TU3's FrontEndManager+0x1A0 gave it then: the centre (Edit Skater's Finish) or
    // the bottom-right corner (assets/save_icon_state.hpp, research/SAVE_ICON.md)
    std::unique_ptr<assets::SaveIndicator> save_indicator_;
    std::uint64_t seen_writes_=assets::save_icon::last_request().serial;
    // ==== saves ==== the pause screens that save (research/BUGFIX_NOV20B.md 5, RECOVERED): leaving Options (8260D158, changed byte
    // +80 from the compare 8260E388) or the Music Player (8260BCF8, +84) after a change requests a profile save, as does leaving the
    // team screen (82651B40, +72) after an edit; the corner icon (Options' OnLeave clears FrontEndManager+0x1A0 first). No other
    // pause screen saves, and nothing saves when the pause menu closes. Only with a profile save in use (mbIsUsingSavedProfile).
    const assets::FeScreen* save_watch_screen_=nullptr;
    assets::GameSettings save_watch_settings_{};
    std::uint64_t save_watch_writes_=0;
    assets::MusicPlayerScreen* music_player_screen_=nullptr;
    void watch_save_screens(){
        const assets::FeScreen* now=pause_fe->current_screen();
        if(now==save_watch_screen_)return;
        const assets::FeScreen* left=save_watch_screen_;
        const bool settings_screen=left&&(left==static_cast<const assets::FeScreen*>(options_)||left==static_cast<const assets::FeScreen*>(music_player_screen_));
        auto& profile=profile_save();
        auto before=save_watch_settings_;before.music_song_index=settings_.music_song_index; // (the song moving on by itself is no change)
        if(settings_screen&&!(before==settings_)&&!profile.path().empty()){
            assets::save_icon::set_central(false);
            try{assets::save_hooks::collect_settings(settings_,profile);profile.write();}catch(const std::exception& e){std::cerr<<"PROFILE_SAVE settings not written: "<<e.what()<<'\n';}
            assets::save_icon::notify_write();
            std::cout<<"AUTOSAVE "<<(left==static_cast<const assets::FeScreen*>(options_)?"Options":"Music Player")<<" left with a change\n";
        }else if(left&&left==static_cast<const assets::FeScreen*>(team_)&&assets::ProfileSave::write_count()!=save_watch_writes_&&!profile.path().empty()){
            assets::save_icon::notify_write();
            std::cout<<"AUTOSAVE team screen left with a change\n";
        }
        save_watch_screen_=now;save_watch_settings_=settings_;save_watch_writes_=assets::ProfileSave::write_count();
    }
    void update_save_indicator(double dt){ // before the loading screen draws: the console hides the loading wheel under the save icon
        if(!save_indicator_)return;
        if(const auto request=assets::save_icon::last_request();request.serial!=seen_writes_){
            seen_writes_=request.serial;save_indicator_->show(request.central);
            std::cout<<"SAVE_ICON shown "<<(request.central?"central":"corner")<<'\n';}
        const bool was_visible=save_indicator_->visible();
        save_indicator_->update(dt);
        if(was_visible&&!save_indicator_->visible())std::cout<<"SAVE_ICON hidden\n";
        // EnableLoadingTag does nothing while the save tag is on; EnableAutoSaveTag(false) re-enables the load tag (825DF4F8)
        if(loading_screen)loading_screen->set_wheel_visible(!save_indicator_->visible());
    }
    void render_save_indicator(){if(save_indicator_){ // on top of everything
        const auto first=pause_vertices.size();save_indicator_->render(pause_vertices,pause_batches);
        if(!save_indicator_->central())assets::place_hud_vertices(assets::HudElement::save_icon,pause_vertices,first);}} // ==== Movable HUD ==== the corner one
    // ==== menu search ==== (HOST; the user, 2026-11-26: "when search is available can you add a hint somewhere on the screen") The
    // keys at the top right while the screen has a list to search (menu_search): a Tab keycap and "Search", and with a search in
    // force a Backspace keycap and "Clear search". The game's Futura Std Medium (as the FPS counter); the keycaps are light boxes
    // with rounded corners (the user: "round the corners") and the key's name in dark (the game has no keyboard glyphs: its button pictures are the pad's).
    void render_search_hint(){
        const auto* target=menu_search();
        if(!target)return;
        std::vector<std::pair<std::string,std::string>> items{{"Tab","Search"}};
        if(!target->search().empty())items.push_back({"Backspace","Clear search"});
        draw_key_hints(items,true,20.f);
    }
    // ==== item codes ==== (HOST, user 2026-12-02: "if you have dev mode enabled you can press ctrl c with the keybind showing in the top
    // left and it copys the code you need to make that custom texture in the cosmetic builder") Over Edit Skater's item lists in developer
    // mode (the launcher's Settings > Developer passes --developer-mode): a Ctrl+C keycap and "Copy item code" at the top left (under the
    // FPS counter when it shows); for a few seconds after a copy, the code copied and the item's name.
public:
    static bool& developer_mode(){static bool on=true;return on;} // (user 2026-12-20: always on, no setting; --developer-mode is a no-op now)
    // Ctrl+C over an item list: the highlighted item's code into `clipboard` (main.cpp, the system clipboard). True when it copied.
    bool copy_cas_item_code(const std::function<void(const std::string&)>& clipboard){
        if(!developer_mode()||!cas_open()||typing())return false;
        const int part=create_skater_->highlighted_part();
        if(part<0)return false;
        const auto code=create_skater_->item_code(part);
        if(code.empty())return false;
        if(clipboard)clipboard(code);
        copied_code_=code+"  "+create_skater_->item_name(part);
        copied_at_=std::chrono::steady_clock::now();
        queue_fe_sound(0x394015B6u);
        std::cout<<"CAS_ITEM_CODE "<<code<<" ("<<create_skater_->item_name(part)<<")\n";
        return true;
    }
private:
    void render_cas_code_hint(){
        if(!developer_mode()||!cas_open()||create_skater_->highlighted_part()<0)return;
        const float top=options_&&options_->fps_counter()?54.f:20.f;
        const bool recent=!copied_code_.empty()&&std::chrono::steady_clock::now()-copied_at_<std::chrono::seconds(4);
        draw_key_hints({{"Ctrl+C",recent?"Copied "+copied_code_:"Copy item code"}},false,top);
    }
    std::string copied_code_;
    std::chrono::steady_clock::time_point copied_at_{};
    // Keycaps and their labels in a row: at the top right (`right`) or the top left, `top` down from the screen's top (720 units)
    void draw_key_hints(const std::vector<std::pair<std::string,std::string>>& hint_items,bool right,float top){
        if(hint_items.empty())return;
        const auto* font=fe_font("Futura Std Medium"); // (==== Custom Font ==== the player's first)
        if(!font)return;
        const auto& metrics=font->metrics;
        const auto& atlas=font->atlas;
        const auto screen=assets::apt_screen();
        if(!atlas.width||!atlas.height||!screen.width||!screen.height)return;
        const float width=720.f*screen.width/screen.height;
        const float scale=22.f/std::max(1.f,metrics.line_height),key_scale=18.f/std::max(1.f,metrics.line_height);
        const auto advance=[&](std::string_view text,float s){float w=0.f;for(const unsigned char ch:text)if(const auto* g=metrics.mapped_glyph(ch))w+=g->advance*s;return w;};
        struct Item{std::string key,label;};
        std::vector<Item> items;
        for(const auto& [k,l]:hint_items)items.push_back({k,l});
        constexpr float pad=6.f,key_gap=8.f,item_gap=22.f,box_h=26.f;
        float total=0.f;
        for(std::size_t i=0;i<items.size();++i)total+=(i?item_gap:0.f)+advance(items[i].key,key_scale)+2.f*pad+key_gap+advance(items[i].label,scale);
        float x=right?width-24.f-total:24.f;
        const auto to_clip=[&](float px,float py,render::UiVertex& v){v.position[0]=2.f*px/width-1.f;v.position[1]=2.f*py/720.f-1.f;};
        const auto box=[&](float x0,float y0,float x1,float y1,float radius,const float rgba[4]){ // rounded: a fan over the outline
            constexpr int steps=6; // per quarter circle
            std::vector<std::array<float,2>> outline;
            const std::array<std::array<float,3>,4> arcs{{{x1-radius,y0+radius,-.5f},{x1-radius,y1-radius,0.f},{x0+radius,y1-radius,.5f},{x0+radius,y0+radius,1.f}}};
            for(const auto& a:arcs)for(int k=0;k<=steps;++k){const float t=3.14159265f*(a[2]+.5f*static_cast<float>(k)/steps);
                outline.push_back({a[0]+radius*std::cos(t),a[1]+radius*std::sin(t)});}
            const auto first=static_cast<std::uint32_t>(pause_vertices.size());
            const float cx=.5f*(x0+x1),cy=.5f*(y0+y1);
            const auto put=[&](float px,float py){render::UiVertex v;to_clip(px,py,v);for(int k=0;k<4;++k)v.colour[k]=rgba[k];
                v.texture=std::numeric_limits<std::uint32_t>::max();pause_vertices.push_back(v);};
            for(std::size_t k=0;k<outline.size();++k){const auto& a=outline[k];const auto& b=outline[(k+1)%outline.size()];put(cx,cy);put(a[0],a[1]);put(b[0],b[1]);}
            pause_batches.push_back({first,static_cast<std::uint32_t>(pause_vertices.size())-first,false});};
        const auto text=[&](std::string_view s,float pen,float baseline,float sc,const float rgba[4],bool shadow){
            const auto first=static_cast<std::uint32_t>(pause_vertices.size());
            for(const bool back:{true,false}){
                if(back&&!shadow)continue;
                const float offset=back?1.5f:0.f;float at=pen+offset;
                for(const unsigned char ch:s){
                    const auto* g=metrics.mapped_glyph(ch);
                    if(!g)continue;
                    if(g->width>0.f&&g->height>0.f){
                        constexpr int corners[6][2]={{0,0},{1,0},{1,1},{0,0},{1,1},{0,1}};
                        for(const auto& c:corners){render::UiVertex v;
                            to_clip(at+g->x_offset*sc+c[0]*g->width*sc,baseline+g->y_offset*sc+offset+c[1]*g->height*sc,v);
                            v.uv[0]=(g->u+c[0]*g->width)/atlas.width;v.uv[1]=(g->v+c[1]*g->height)/atlas.height;v.texture=atlas.slot;
                            if(back){v.colour[0]=v.colour[1]=v.colour[2]=0.f;v.colour[3]=.85f;}else for(int k=0;k<4;++k)v.colour[k]=rgba[k];
                            pause_vertices.push_back(v);}}
                    at+=g->advance*sc;}}
            const auto count=static_cast<std::uint32_t>(pause_vertices.size())-first;
            if(count)pause_batches.push_back({first,count,false});};
        constexpr float cap_edge[4]={.08f,.08f,.08f,.85f},cap_face[4]={.92f,.92f,.9f,1.f},cap_text[4]={.1f,.1f,.12f,1.f},label[4]={1.f,1.f,1.f,1.f};
        for(std::size_t i=0;i<items.size();++i){
            if(i)x+=item_gap;
            const float key_w=advance(items[i].key,key_scale)+2.f*pad;
            box(x-1.5f,top-1.5f,x+key_w+1.5f,top+box_h+1.5f,7.5f,cap_edge);
            box(x,top,x+key_w,top+box_h,6.f,cap_face);
            text(items[i].key,x+pad,top+box_h*.5f+.36f*metrics.ascent*key_scale,key_scale,cap_text,false); // (the capitals centred)
            x+=key_w+key_gap;
            text(items[i].label,x,top+box_h*.5f+.36f*metrics.ascent*scale,scale,label,true);
            x+=advance(items[i].label,scale);
        }
    }
    void draw_hud_label(std::string_view label, float left, float top, float line_height, bool add_shadow = false,
                        float opacity = 1.f) {
        const auto* font = fe_font("Futura Std Medium"); // (==== Custom Font ==== the player's first)
        if(!font)return;
        const auto& metrics = font->metrics;
        const auto& atlas = font->atlas;
        const auto screen = assets::apt_screen();
        if (!atlas.width || !atlas.height || !screen.width || !screen.height) return;

        const float scale = line_height / std::max(1.f, metrics.line_height);
        const float width = 720.f * screen.width / screen.height;
        const float baseline = top + metrics.ascent * scale;
        const auto first = static_cast<std::uint32_t>(pause_vertices.size());
        for (int pass = add_shadow ? 0 : 1; pass < 2; ++pass) {
            const bool shadow = pass == 0;
            const float offset = shadow ? 1.5f : 0;
            float pen = left + offset;
            for (const unsigned char ch : label) {
                const auto* glyph = metrics.mapped_glyph(ch);
                if (!glyph) continue;
                const float x = pen + glyph->x_offset * scale;
                const float y = baseline + glyph->y_offset * scale + offset;
                constexpr int corners[6][2] = {{0,0}, {1,0}, {1,1}, {0,0}, {1,1}, {0,1}};
                if (glyph->width > 0.f && glyph->height > 0.f) {
                    for (const auto& corner : corners) {
                        render::UiVertex v;
                        v.position[0] = 2.f * (x + corner[0] * glyph->width * scale) / width - 1.f;
                        v.position[1] = 2.f * (y + corner[1] * glyph->height * scale) / 720.f - 1.f;
                        v.uv[0] = (glyph->u + corner[0] * glyph->width) / atlas.width;
                        v.uv[1] = (glyph->v + corner[1] * glyph->height) / atlas.height;
                        v.texture = atlas.slot;
                        v.colour[3] = opacity;
                        if (shadow) { v.colour[0] = v.colour[1] = v.colour[2] = 0.f; v.colour[3] *= .85f; }
                        pause_vertices.push_back(v);
                    }
                }
                pen += glyph->advance * scale;
            }
        }
        const auto count = static_cast<std::uint32_t>(pause_vertices.size()) - first;
        if (count) pause_batches.push_back({first, count, false});
    }
    // ==== Game Settings > Mods > Other ==== (user, 2026-11-30: "two sides per line but then have a faint like line between em to
    // seperate the options") A host screen of two columns (HostSettingsScreen::columns, OptionsScreen::grid): the rows two to a line in
    // one panel dressed like the game's list screens (cream frame, dark body, the Futura menu font, blue text, the cursor's cell
    // lit), a faint line between the two sides and between the lines, and the buttons at the bottom. OptionsScreen runs the cursor.
    void render_options_grid(){
        // the Mods crossbar row's own OptionsScreen (mods_) or Game Settings' (options_): whichever is on a two-column screen
        std::optional<assets::OptionsScreen::Grid> grid;
        if(mods_)grid=mods_->grid();
        if(!grid&&options_)grid=options_->grid();
        if(grid&&!grid->cells.empty())render_settings_grid(*grid);
    }
    // ==== Party Play setup ==== the same card for any settings grid (settings_grid.hpp): Mods > Other and the Party Play setup page.
    // Cells placed by column / line where the grid says (the Party Play page: the party on the left, the players on the right), a
    // disabled cell drawn dim, a value too long for its cell cut with "...", the grid's own buttons at the bottom.
    void render_settings_grid(const assets::SettingsGrid& shown,GridLayout* layout=nullptr){
        if(layout)*layout={};
        const auto* grid=&shown;
        if(grid->cells.empty())return;
        const auto* font=fe_font("Futura Std Medium"); // (==== Custom Font ==== the player's first)
        if(!font)return;
        const auto& metrics=font->metrics;
        const auto& atlas=font->atlas;
        const auto screen=assets::apt_screen();
        if(!atlas.width||!atlas.height||!screen.width||!screen.height)return;
        const float width=720.f*screen.width/screen.height;
        const auto to_clip=[&](float px,float py,render::UiVertex& v){v.position[0]=2.f*px/width-1.f;v.position[1]=2.f*py/720.f-1.f;};
        using Rgba=std::array<float,4>;
        const auto fill=[&](float x0,float y0,float x1,float y1,const Rgba& c){
            const auto first=static_cast<std::uint32_t>(pause_vertices.size());
            constexpr int corners[6][2]={{0,0},{1,0},{1,1},{0,0},{1,1},{0,1}};
            for(const auto& k:corners){render::UiVertex v;to_clip(k[0]?x1:x0,k[1]?y1:y0,v);for(int i=0;i<4;++i)v.colour[i]=c[static_cast<std::size_t>(i)];
                v.texture=std::numeric_limits<std::uint32_t>::max();pause_vertices.push_back(v);}
            pause_batches.push_back({first,6,false});};
        const auto round_box=[&](float x0,float y0,float x1,float y1,float radius,const Rgba& c){ // a fan over a rounded outline
            constexpr int steps=6;
            std::vector<std::array<float,2>> outline;
            const std::array<std::array<float,3>,4> arcs{{{x1-radius,y0+radius,-.5f},{x1-radius,y1-radius,0.f},{x0+radius,y1-radius,.5f},{x0+radius,y0+radius,1.f}}};
            for(const auto& a:arcs)for(int k=0;k<=steps;++k){const float t=3.14159265f*(a[2]+.5f*static_cast<float>(k)/steps);
                outline.push_back({a[0]+radius*std::cos(t),a[1]+radius*std::sin(t)});}
            const auto first=static_cast<std::uint32_t>(pause_vertices.size());
            const float cx=.5f*(x0+x1),cy=.5f*(y0+y1);
            const auto put=[&](float px,float py){render::UiVertex v;to_clip(px,py,v);for(int i=0;i<4;++i)v.colour[i]=c[static_cast<std::size_t>(i)];
                v.texture=std::numeric_limits<std::uint32_t>::max();pause_vertices.push_back(v);};
            for(std::size_t k=0;k<outline.size();++k){const auto& a=outline[k];const auto& b=outline[(k+1)%outline.size()];put(cx,cy);put(a[0],a[1]);put(b[0],b[1]);}
            pause_batches.push_back({first,static_cast<std::uint32_t>(pause_vertices.size())-first,false});};
        const auto advance=[&](std::string_view s,float sc){float w=0.f;for(const unsigned char ch:s)if(const auto* g=metrics.mapped_glyph(ch))w+=g->advance*sc;return w;};
        // Text in one of the game's font faces (the body face, or its glow face for the cursor's halo), laid out on the body face's line.
        // HUD Colours (the mod's text / glow swatches, like every APT screen): the text takes the text swatch, the halo and the chevrons the
        // glow swatch (strength scales the halo); Retail (-1) leaves them as drawn.
        const auto palette=assets::apt_hud_palette();
        const std::uint32_t text_flags=palette.text>=0?(render::ui_recolour|render::ui_recolour_text):0u;
        const std::uint32_t glow_flags=palette.glow>=0?(render::ui_recolour|render::ui_recolour_glow|render::ui_recolour_always):0u;
        const float glow_strength=static_cast<float>(palette.glow_strength)/10.f;
        std::uint32_t face_flags=text_flags; // the flags the lit pass of text_face carries (the halo switches it to the glow's)
        const auto glow_tint=[&](Rgba c){if(glow_flags)render::recolour_ui_colour(c.data(),glow_flags);return c;};
        const auto text_face=[&](const assets::AptFontBinding& face,std::string_view s,float pen,float top,float line_height,const Rgba& c,bool shadow){
            const auto& face_metrics=face.metrics;const auto& face_atlas=face.atlas;
            const float sc=line_height/std::max(1.f,metrics.line_height);
            const float baseline=top+metrics.ascent*sc;
            const auto first=static_cast<std::uint32_t>(pause_vertices.size());
            for(int pass=shadow?0:1;pass<2;++pass){
                const bool back=pass==0;const float offset=back?1.5f:0.f;float at=pen+offset;
                for(const unsigned char ch:s){
                    const auto* g=face_metrics.mapped_glyph(ch);
                    if(!g)continue;
                    if(g->width>0.f&&g->height>0.f){
                        constexpr int corners[6][2]={{0,0},{1,0},{1,1},{0,0},{1,1},{0,1}};
                        for(const auto& k:corners){render::UiVertex v;
                            to_clip(at+g->x_offset*sc+k[0]*g->width*sc,baseline+g->y_offset*sc+offset+k[1]*g->height*sc,v);
                            v.uv[0]=(g->u+k[0]*g->width)/face_atlas.width;v.uv[1]=(g->v+k[1]*g->height)/face_atlas.height;v.texture=face_atlas.slot|(back?0u:face_flags);
                            if(back){v.colour[0]=v.colour[1]=v.colour[2]=0.f;v.colour[3]=.7f*c[3];}else for(int i=0;i<4;++i)v.colour[i]=c[static_cast<std::size_t>(i)];
                            pause_vertices.push_back(v);}}
                    at+=g->advance*sc;}}
            const auto count=static_cast<std::uint32_t>(pause_vertices.size())-first;
            if(count)pause_batches.push_back({first,count,false});};
        const auto text=[&](std::string_view s,float pen,float top,float line_height,const Rgba& c,bool shadow){text_face(*font,s,pen,top,line_height,c,shadow);};
        // ---- layout (a 720-high screen)
        const bool placed=std::any_of(grid->cells.begin(),grid->cells.end(),[](const auto& c){return c.column>=0&&c.line>=0;});
        int columns=std::max(1,grid->columns);const int count=static_cast<int>(grid->cells.size());int lines=(count+columns-1)/columns;
        if(placed){lines=1;for(const auto& c:grid->cells){lines=std::max(lines,c.line+1);columns=std::max(columns,c.column+1);}}
        // The card is the user's own art (assets/art/other_panel, 2000 x 1301: a title band on top, a dark body, a cream footer) when
        // it loaded: its top and bottom keep their size and its middle stretches to the rows. Without it: flat shapes in its colours.
        const bool art=other_panel_.has_value();
        constexpr float art_w=2000.f,art_h=1301.f,art_top=150.f,art_foot=1180.f,art_panel_w=820.f;
        constexpr float frame=7.f;
        float cell_w=352.f,cell_h=grid->line_height>0.f?grid->line_height:60.f,pad=26.f,title_h=64.f,foot_h=52.f;
        if(art){const float s=art_panel_w/art_w;cell_w=(art_panel_w-40.f)/static_cast<float>(columns);cell_h=grid->line_height>0.f?grid->line_height:62.f;pad=20.f;title_h=art_top*s;foot_h=(art_h-art_foot)*s;}
        const float search_h=shown.search?52.f:0.f; // ==== Custom Selection ==== the search bar over the cells
        // ==== closer lines ==== (user 2026-12-20: "make the spacing on the other thing closer please as its getting a bit filled") a card
        // taller than the screen (Mods > Other's eleven settings a side ran 100 units past it: the title cut off, the buttons at the
        // very edge) closes its lines up until it fits with 12 units to spare above and below, each line's text with them; a card that
        // fits is as before. Not a page with its own line height (the picker's).
        const float squeeze=grid->line_height>0.f?1.f:std::clamp((720.f-24.f-((art?title_h+28.f+foot_h:title_h+16.f+foot_h)+search_h))/(cell_h*static_cast<float>(lines)),.7f,1.f);
        cell_h*=squeeze;
        const float body_w=cell_w*static_cast<float>(columns),panel_w=art?art_panel_w:body_w+2.f*pad,body_h=cell_h*static_cast<float>(lines);
        const float panel_h=(art?title_h+body_h+28.f+foot_h:title_h+body_h+16.f+foot_h)+search_h;
        const float left=.5f*(width-panel_w),top=.5f*(720.f-panel_h);
        const float body_top=top+title_h+(art?10.f:0.f)+search_h,body_left=left+pad,body_bottom=body_top+body_h+8.f;
        constexpr Rgba cream{.84f,.80f,.70f,1.f},navy{.105f,.14f,.185f,.97f},title_bar{.075f,.095f,.125f,1.f};
        constexpr Rgba ink{.22f,.333f,.44f,1.f},ink_value{.06f,.275f,.44f,1.f},lit{.76f,.88f,1.f,1.f},lit_value{.22f,.65f,1.f,1.f}; // read off the game's lists
        constexpr Rgba rule{.62f,.76f,.92f,.15f},title_ink{.86f,.83f,.74f,1.f};
        if(art){
            const auto slice=[&](float y0,float y1,float v0,float v1){ // one band of the card, the full width
                const auto first=static_cast<std::uint32_t>(pause_vertices.size());
                constexpr int corners[6][2]={{0,0},{1,0},{1,1},{0,0},{1,1},{0,1}};
                for(const auto& k:corners){render::UiVertex v;to_clip(k[0]?left+panel_w:left,k[1]?y1:y0,v);
                    v.uv[0]=static_cast<float>(k[0]);v.uv[1]=k[1]?v1:v0;v.colour[0]=v.colour[1]=v.colour[2]=v.colour[3]=1.f;v.texture=other_panel_->slot;pause_vertices.push_back(v);}
                pause_batches.push_back({first,6,false});};
            slice(top,top+title_h,0.f,art_top/art_h);
            slice(top+title_h,top+panel_h-foot_h,art_top/art_h,art_foot/art_h);
            slice(top+panel_h-foot_h,top+panel_h,art_foot/art_h,1.f);
            text(grid->title,left+pad+8.f,top+title_h*.5f-17.f,34.f,title_ink,true);
        }else{
            round_box(left,top,left+panel_w,top+panel_h,8.f,cream);
            round_box(left+frame,top+frame+2.f,left+panel_w-frame,body_bottom+6.f,5.f,navy);
            round_box(left+frame,top+frame+2.f,left+panel_w-frame,top+title_h-4.f,5.f,title_bar);
            text(grid->title,left+pad,top+frame+10.f,38.f,title_ink,true);
        }
        // The game's list styling: the cursor's setting is bright and its TEXT glows, each line on its own (no box behind it), with the game's
        // chevrons round the value of a setting that steps with left / right; the others are dim blue. The halo is the letters (and the
        // chevrons) drawn again, blue and faint, spread round a few pixels. (Colours read off the game's own Mods / Game Settings lists;
        // the game's "Futura Glow" face is an outline set for the overprint, not this soft halo.)
        const auto halo=[&](const auto& draw,const Rgba& c){ // draw(dx, dy, colour)
            constexpr float rings[3][2]{{1.5f,.16f},{3.f,.09f},{4.6f,.045f}};
            for(const auto& ring:rings)for(int k=0;k<8;++k){const float a=.785398163f*static_cast<float>(k);
                draw(ring[0]*std::cos(a),ring[0]*std::sin(a),Rgba{c[0],c[1],c[2],ring[1]*glow_strength});}};
        const auto glow_text=[&](std::string_view s,float pen,float top,float line_height,const Rgba& c){
            face_flags=glow_flags;
            halo([&](float dx,float dy,const Rgba& colour){text(s,pen+dx,top+dy,line_height,colour,false);},c);
            face_flags=text_flags;};
        // a chevron (a thick "<" or ">") in a box of w x h at (x, y): two slanted bars
        const auto chevron=[&](float x,float y,float w,float h,bool pointing_left,const Rgba& c){
            const auto bars=[&](float dx,float dy,const Rgba& colour){
                const float t=w*.46f,xs=x+dx,ys=y+dy;
                const auto at=[&](float u,float v){return std::array<float,2>{pointing_left?xs+w*u:xs+w*(1.f-u),ys+h*v};};
                const float inner=t/w; // the inner tip's depth along the width
                const std::array<std::array<float,2>,4> upper{at(1.f,0.f),at(1.f-inner,0.f),at(inner,.5f),at(0.f,.5f)},lower{at(0.f,.5f),at(inner,.5f),at(1.f-inner,1.f),at(1.f,1.f)};
                const auto first=static_cast<std::uint32_t>(pause_vertices.size());
                for(const auto* quad:{&upper,&lower})for(const int k:{0,1,2,0,2,3}){
                    render::UiVertex v;to_clip((*quad)[static_cast<std::size_t>(k)][0],(*quad)[static_cast<std::size_t>(k)][1],v);
                    for(int i=0;i<4;++i)v.colour[i]=colour[static_cast<std::size_t>(i)];v.texture=std::numeric_limits<std::uint32_t>::max();pause_vertices.push_back(v);}
                pause_batches.push_back({first,static_cast<std::uint32_t>(pause_vertices.size())-first,false});};
            halo(bars,glow_tint({.12f,.5f,1.f,1.f}));
            bars(0.f,0.f,glow_tint(c));};
        const float title_size=26.5f*squeeze,value_size=21.5f*squeeze; // (==== closer lines ====)
        constexpr float text_inset=24.f;
        // the cells run down the left column, then down the right one (the cursor walks them in that order)
        const int per_column=lines;
        constexpr Rgba dim{.22f,.333f,.44f,.45f},dim_value{.06f,.275f,.44f,.45f}; // a disabled cell (a player past the count)
        const auto fitted=[&](const std::string& value,float size,float room){ // cut with "..." to the cell's room
            const float sc=size/std::max(1.f,metrics.line_height);
            if(advance(value,sc)<=room)return value;
            std::string cut=value;
            while(!cut.empty()&&advance(cut+"...",sc)>room)cut.pop_back();
            while(!cut.empty()&&cut.back()==' ')cut.pop_back();
            return cut+"...";};
        if(grid->search){ // the search bar: a dark field with the list's blue rim, the words lit (empty: "Search", the list's blue)
            const float x0=body_left+8.f,x1=body_left+body_w-8.f,y0=body_top-search_h+8.f,y1=body_top-6.f;
            round_box(x0-1.5f,y0-1.5f,x1+1.5f,y1+1.5f,7.f,{.30f,.55f,.85f,.55f});
            round_box(x0,y0,x1,y1,6.f,{.03f,.045f,.06f,.9f});
            const bool none=grid->search->empty();
            text(fitted(none?std::string("Search"):*grid->search,24.f,x1-x0-28.f),x0+14.f,y0+.5f*(y1-y0-24.f),24.f,none?ink:lit,false);
            if(layout)layout->search=std::array<float,4>{x0,y0,x1,y1};}
        for(int i=0;i<count;++i){
            const auto& cell=grid->cells[static_cast<std::size_t>(i)];
            const int column=placed?std::max(0,cell.column):i/per_column,line=placed?std::max(0,cell.line):i%per_column;
            const float x=body_left+static_cast<float>(column)*cell_w,y=body_top+static_cast<float>(line)*cell_h+6.f*squeeze;
            if(layout){const float hit=y+3.f*squeeze+.5f*title_size-.5f*cell_h;layout->cells.push_back({x,hit,x+cell_w,hit+cell_h});} // a line round its title
            const float tx=x+text_inset,ty=y+3.f*squeeze,vy=y+31.f*squeeze;
            const float room=cell_w-2.f*text_inset-12.f;
            const std::string mouse_cell="settings.Item"+std::to_string(i); // ==== mouse ==== the cell as a row of the menus (menu_mouse)
            note_host_drawn(mouse_cell,0,x,y-6.f*squeeze,x+cell_w,y-6.f*squeeze+cell_h);note_host_drawn(mouse_cell+".mText",cell.selected?9:19,x,y-6.f*squeeze,x+cell_w,y-6.f*squeeze+cell_h);
            const std::string title=fitted(cell.title,title_size,room),value=fitted(cell.value,value_size,room);
            if(cell.selected){
                glow_text(title,tx,ty,title_size,{.25f,.65f,1.f,.95f});
                if(!value.empty())glow_text(value,tx,vy,value_size,{.12f,.5f,1.f,.95f});
            }
            text(title,tx,ty,title_size,cell.selected?lit:cell.disabled?dim:ink,false);
            if(!value.empty())text(value,tx,vy,value_size,cell.selected?lit_value:cell.disabled?dim_value:ink_value,false);
            if((cell.selected&&cell.arrows&&!value.empty())||cell.marked){ // (marked: round the title, the Custom Selection's cursor)
                const auto& around=cell.marked?title:value;const float around_size=cell.marked?title_size:value_size;
                const float value_w=advance(around,around_size/std::max(1.f,metrics.line_height));
                const float cy=(cell.marked?ty:vy)+around_size*.5f+1.f;
                if(!cell.marked){note_host_drawn(mouse_cell+".mArrowleft",0,tx-30.f,cy-14.f,tx-2.f,cy+14.f);note_host_drawn(mouse_cell+".mArrowright",0,tx+value_w+2.f,cy-14.f,tx+value_w+30.f,cy+14.f);} // ==== mouse ====
                if(retail_arrow_left_){ // ==== retail arrows ==== the retail rows' own bitmaps (authored colour; HUD Colours: the glow swatch)
                    const auto bitmap=[&](const assets::AptTextureBinding& b,float x0,float y0,float w,float h,bool mirror,float alpha){
                        const auto first=static_cast<std::uint32_t>(pause_vertices.size());
                        constexpr int corners[6][2]={{0,0},{1,0},{1,1},{0,0},{1,1},{0,1}};
                        for(const auto& k:corners){render::UiVertex v;to_clip(x0+(k[0]?w:0.f),y0+(k[1]?h:0.f),v);
                            v.uv[0]=mirror?1.f-static_cast<float>(k[0]):static_cast<float>(k[0]);v.uv[1]=static_cast<float>(k[1]);
                            v.colour[0]=v.colour[1]=v.colour[2]=1.f;v.colour[3]=alpha;v.texture=b.slot|glow_flags;pause_vertices.push_back(v);}
                        pause_batches.push_back({first,6,false});};
                    const float size=18.f*squeeze;constexpr float gap=7.f; // the chevron's 16 x 16 at about the value's cap height
                    const auto& l=*retail_arrow_left_;
                    const auto& r=retail_arrow_right_?*retail_arrow_right_:l;
                    // one bitmap for both sides, pointing right (highlight_selector draws mArrowleft turned round)
                    const bool mirror_left=r.slot==l.slot;
                    const float lx=tx-gap-size,rx=tx+value_w+gap,ay=cy-.5f*size;
                    if(retail_arrow_glow_){ // the glow behind each arrow, at the chevron's scale
                        const float s=size/static_cast<float>(std::max(1u,l.width));
                        const float gw=s*static_cast<float>(retail_arrow_glow_->width),gh=s*static_cast<float>(retail_arrow_glow_->height);
                        bitmap(*retail_arrow_glow_,lx+.5f*size-.5f*gw,cy-.5f*gh,gw,gh,cell.marked?false:mirror_left,.6f*std::max(.2f,glow_strength));
                        bitmap(*retail_arrow_glow_,rx+.5f*size-.5f*gw,cy-.5f*gh,gw,gh,cell.marked?mirror_left:false,.6f*std::max(.2f,glow_strength));
                    }
                    if(cell.marked){bitmap(r,lx,ay,size,size,false,1.f);bitmap(l,rx,ay,size,size,mirror_left,1.f);} // (user: "flip the arrows arround so they point in")
                    else{bitmap(l,lx,ay,size,size,mirror_left,1.f);bitmap(r,rx,ay,size,size,false,1.f);}
                }else{
                    chevron(tx-17.f,cy-8.f,9.f,16.f,!cell.marked,lit_value); // (marked: pointing in)
                    chevron(tx+value_w+8.f,cy-8.f,9.f,16.f,cell.marked,lit_value);
                }
            }
        }
        for(int c=1;c<columns;++c){ // the faint line between the sides
            const float x=body_left+cell_w*static_cast<float>(c);
            fill(x-.75f,body_top+10.f,x+.75f,body_top+body_h+2.f,rule);}
        // ---- the buttons, bottom right on the cream (A the next value, X the previous, B back): the GAME's own button pictures
        // (button_A.Texture ...: the Xbox set, or the PlayStation set while the pad shown is one: set_playstation_buttons swaps them in
        // fe_images), cut to their drawn pixels as the lamp editor does; flat discs only when a picture is missing
        struct Hint{std::string letter,label;Rgba colour;};
        const auto disc_colour=[](std::string_view letter)->Rgba{ // the fallback discs' colours (the game's pictures when they load)
            return letter=="B"?Rgba{.72f,.12f,.08f,1.f}:letter=="X"?Rgba{.1f,.35f,.8f,1.f}:letter=="Y"?Rgba{.85f,.65f,.05f,1.f}:Rgba{.38f,.62f,.12f,1.f};};
        std::vector<Hint> hints;
        for(const auto& [letter,label]:grid->hints)hints.push_back({letter,label,disc_colour(letter)});
        if(hints.empty())hints={{"A","Change",disc_colour("A")},{"B","Back",disc_colour("B")}};
        // (user, 2026-12-11: "shrink em on most of the mod shi it looks oversized alot of the time") the game's own hint size: its pause
        // and map hints draw the button about 21 units high beside about 21-unit words (the Party Play map at 720p); was 30 / 22
        constexpr float disc=22.f,hint_gap=18.f,hint_text=19.f;
        const auto game_button=[&](std::string_view letter,float bx,float by,bool draw=true)->float{ // its drawn width (0: no picture)
            const auto it=fe_images.find("button_"+std::string(letter)+".Texture");
            if(it==fe_images.end()||it->second.height==0)return 0.f;
            const auto& asset=it->second;
            auto [cached,inserted]=lamp_glyph_bounds_.try_emplace(asset.slot,std::array<float,4>{0,0,1,1});
            if(inserted){
                if(const auto* tex=ui_texture(asset.slot);tex&&tex->width&&tex->height&&tex->rgba.size()==static_cast<std::size_t>(tex->width)*tex->height*4){
                    auto l=tex->width,t=tex->height;std::uint32_t r=0,b=0;
                    for(std::uint32_t row=0;row<tex->height;++row)for(std::uint32_t col=0;col<tex->width;++col)
                        if(tex->rgba[(static_cast<std::size_t>(row)*tex->width+col)*4+3]>24){l=std::min(l,col);r=std::max(r,col+1);t=std::min(t,row);b=std::max(b,row+1);}
                    if(l<r&&t<b)cached->second={static_cast<float>(l)/tex->width,static_cast<float>(t)/tex->height,static_cast<float>(r)/tex->width,static_cast<float>(b)/tex->height};
                }
            }
            const auto uv=cached->second;
            const float aspect=(uv[2]-uv[0])*static_cast<float>(asset.width)/((uv[3]-uv[1])*static_cast<float>(asset.height));
            const float gw=disc*aspect;
            if(!draw)return gw;
            const auto first=static_cast<std::uint32_t>(pause_vertices.size());
            constexpr int corners[6][2]={{0,0},{1,0},{1,1},{0,0},{1,1},{0,1}};
            for(const auto& k:corners){render::UiVertex v;to_clip(bx+(k[0]?gw:0.f),by+(k[1]?disc:0.f),v);
                v.uv[0]=k[0]?uv[2]:uv[0];v.uv[1]=k[1]?uv[3]:uv[1];v.colour[0]=v.colour[1]=v.colour[2]=v.colour[3]=1.f;v.texture=asset.slot;pause_vertices.push_back(v);}
            pause_batches.push_back({first,6,false});
            return gw;};
        float total=0.f;
        for(const auto& h:hints)total+=std::max(disc,game_button(h.letter,0.f,0.f,false))+7.f+advance(h.label,hint_text/std::max(1.f,metrics.line_height))+hint_gap;
        float x=left+panel_w-pad-(total-hint_gap);
        const float y=top+panel_h-foot_h*.5f-disc*.5f+2.f;
        for(std::size_t k=0;k<hints.size();++k){const auto& h=hints[k];
            float button_w=game_button(h.letter,x,y);
            { // ==== mouse ==== the prompt (its picture's slot: menu_mouse presses its button)
                const auto picture=fe_images.find("button_"+h.letter+".Texture");
                note_host_drawn("settings.buttons.mButton"+std::to_string(k),0,x,y,x+std::max(disc,button_w)+7.f+advance(h.label,hint_text/std::max(1.f,metrics.line_height)),y+disc,picture==fe_images.end()?0u:picture->second.slot);}
            if(button_w==0.f){
                button_w=disc;
                round_box(x,y,x+disc,y+disc,disc*.5f,h.colour);
                text(h.letter,x+disc*.5f-.5f*advance(h.letter,14.f/std::max(1.f,metrics.line_height)),y+4.f,14.f,{1.f,1.f,1.f,1.f},false);}
            x+=std::max(disc,button_w)+7.f; // (the bumpers' pictures are wider than a button's)
            text(h.label,x,y+1.f,hint_text,{.12f,.12f,.14f,1.f},false);
            x+=advance(h.label,hint_text/std::max(1.f,metrics.line_height))+hint_gap;
        }
    }
    // ==== mods list ==== (user, 2026-12-08: "right time to make a ui overhaul for the mods list, so this as the bg", "this is how its gonna
    // look 1 way, also have just a icon list with a simular design language keep mods at the tops, clicking them should open the settings
    // pages like it does atm use the icons from the launcher for the ones here", "dont copy it indetically this is based of the games
    // rendering of other things so follow that closer than following my exact image") Game Settings > Mods, drawn by the host while
    // OptionsScreen::mod_list has it. The card is the Other page's (the user's background is that art with its middle cut out: three
    // slices across, three bands down), the title in its top band. Dressed as the game dresses its own lists and boxes: the Futura menu
    // font, the highlighted entry's text lit with its blue halo, the others dim blue, darker inset boxes (Edit Skater's description box),
    // the game's button pictures on the cream. The highlighted entry also gets a thin lit frame with breaks in it and a soft glow (the
    // user's picture; the sk8popup rules are broken lines too). HUD Colours: text the text swatch, halo / frame / arrows the glow swatch.
    // The list: one wide card per entry (icon, name, the short description); the icons: a grid of the icons with the names under them
    // and the highlighted mod's description in an inset box at the bottom. Mods start right under the title band.
    // The entries' icons as UI textures (mod_icons.hpp), made when the Mods list's entries change (a new name or picture), uploaded then.
    void update_mod_icons(DebugViewer& viewer){
        bool added=false;
        if(!mod_grain_){ // the cards' grain (mod_icons.hpp)
            mod_grain_=assets::AptTextureBinding{add_texture(assets::mod_grain_texture(kModGrainSize,"ce_ui_grain")),kModGrainSize,kModGrainSize};
            added=true;}
        const auto& reg=assets::host_settings();
        if(reg.revision==mod_icons_revision_){if(added)upload(viewer);return;}
        mod_icons_revision_=reg.revision;
        for(const auto& screen:reg.screens){
            if(!screen.mod_list)continue;
            for(const auto& row:screen.rows){
                assets::ModListEntry e;
                e.name=row.card.name.empty()?row.title:row.card.name;e.icon_file=row.card.icon_file;e.game_mod=row.card.game_mod;
                const auto key=e.icon_key();
                if(mod_icon_slots_.contains(key))continue;
                auto texture=assets::mod_icon_texture(e,kModIconSize,"ce_mod_icon:"+key);
                mod_icon_slots_[key]=assets::AptTextureBinding{add_texture(std::move(texture)),kModIconSize,kModIconSize};
                added=true;
            }
        }
        if(added){upload(viewer);std::cout<<"MODS_LIST icons "<<mod_icon_slots_.size()<<'\n';}
    }
    void render_mod_list(){
        const auto view=mods_?mods_->mod_list():std::nullopt;
        if(!view||view->entries.empty()){mods_layout_={};return;}
        const auto* font=fe_font("Futura Std Medium"); // (==== Custom Font ==== the player's first)
        if(!font)return;
        const auto& metrics=font->metrics;
        const auto& atlas=font->atlas;
        const auto screen=assets::apt_screen();
        if(!atlas.width||!atlas.height||!screen.width||!screen.height)return;
        const float width=720.f*screen.width/screen.height;
        using Rgba=std::array<float,4>;
        const auto to_clip=[&](float px,float py,render::UiVertex& v){v.position[0]=2.f*px/width-1.f;v.position[1]=2.f*py/720.f-1.f;};
        const auto vertex=[&](float px,float py,const Rgba& c,std::uint32_t texture=std::numeric_limits<std::uint32_t>::max(),float u=0.f,float v=0.f){
            render::UiVertex out;to_clip(px,py,out);out.uv[0]=u;out.uv[1]=v;for(int i=0;i<4;++i)out.colour[i]=c[static_cast<std::size_t>(i)];out.texture=texture;pause_vertices.push_back(out);};
        const auto batch=[&](std::uint32_t first){const auto n=static_cast<std::uint32_t>(pause_vertices.size())-first;if(n)pause_batches.push_back({first,n,false});};
        const auto quad=[&](float x0,float y0,float x1,float y1,const Rgba& c,std::uint32_t texture=std::numeric_limits<std::uint32_t>::max(),std::array<float,4> uv={0.f,0.f,1.f,1.f}){
            const auto first=static_cast<std::uint32_t>(pause_vertices.size());
            constexpr int corners[6][2]={{0,0},{1,0},{1,1},{0,0},{1,1},{0,1}};
            for(const auto& k:corners)vertex(k[0]?x1:x0,k[1]?y1:y0,c,texture,k[0]?uv[2]:uv[0],k[1]?uv[3]:uv[1]);
            batch(first);};
        // a rounded box's outline (clockwise from the top left corner's end), `steps` points a corner
        const auto rounded_outline=[](float x0,float y0,float x1,float y1,float radius,int steps){
            std::vector<std::array<float,2>> outline;
            const std::array<std::array<float,3>,4> arcs{{{x1-radius,y0+radius,-.5f},{x1-radius,y1-radius,0.f},{x0+radius,y1-radius,.5f},{x0+radius,y0+radius,1.f}}};
            for(const auto& a:arcs)for(int k=0;k<=steps;++k){const float t=3.14159265f*(a[2]+.5f*static_cast<float>(k)/steps);
                outline.push_back({a[0]+radius*std::cos(t),a[1]+radius*std::sin(t)});}
            return outline;};
        const auto round_box=[&](float x0,float y0,float x1,float y1,float radius,const Rgba& c){
            const auto outline=rounded_outline(x0,y0,x1,y1,radius,6);
            const auto first=static_cast<std::uint32_t>(pause_vertices.size());
            const float cx=.5f*(x0+x1),cy=.5f*(y0+y1);
            for(std::size_t k=0;k<outline.size();++k){const auto& a=outline[k];const auto& b=outline[(k+1)%outline.size()];vertex(cx,cy,c);vertex(a[0],a[1],c);vertex(b[0],b[1],c);}
            batch(first);};
        const auto advance=[&](std::string_view s,float size){const float sc=size/std::max(1.f,metrics.line_height);float w=0.f;
            for(const unsigned char ch:s)if(const auto* g=metrics.mapped_glyph(ch))w+=g->advance*sc;return w;};
        // HUD Colours, as the settings grids: text the text swatch, the halo, the frame and the arrows the glow swatch (strength scales them)
        const auto palette=assets::apt_hud_palette();
        const std::uint32_t text_flags=palette.text>=0?(render::ui_recolour|render::ui_recolour_text):0u;
        const std::uint32_t glow_flags=palette.glow>=0?(render::ui_recolour|render::ui_recolour_glow|render::ui_recolour_always):0u;
        const float glow_strength=static_cast<float>(palette.glow_strength)/10.f;
        const auto glow_tint=[&](Rgba c){if(glow_flags)render::recolour_ui_colour(c.data(),glow_flags);return c;};
        std::uint32_t face_flags=text_flags;
        const auto text=[&](std::string_view s,float pen,float top,float size,const Rgba& c,bool shadow){
            const float sc=size/std::max(1.f,metrics.line_height);
            const float baseline=top+metrics.ascent*sc;
            const auto first=static_cast<std::uint32_t>(pause_vertices.size());
            for(int pass=shadow?0:1;pass<2;++pass){
                const bool back=pass==0;const float offset=back?1.5f:0.f;float at=pen+offset;
                for(const unsigned char ch:s){
                    const auto* g=metrics.mapped_glyph(ch);
                    if(!g)continue;
                    if(g->width>0.f&&g->height>0.f){
                        constexpr int corners[6][2]={{0,0},{1,0},{1,1},{0,0},{1,1},{0,1}};
                        for(const auto& k:corners){render::UiVertex v;
                            to_clip(at+g->x_offset*sc+k[0]*g->width*sc,baseline+g->y_offset*sc+offset+k[1]*g->height*sc,v);
                            v.uv[0]=(g->u+k[0]*g->width)/atlas.width;v.uv[1]=(g->v+k[1]*g->height)/atlas.height;v.texture=atlas.slot|(back?0u:face_flags);
                            if(back){v.colour[0]=v.colour[1]=v.colour[2]=0.f;v.colour[3]=.7f*c[3];}else for(int i=0;i<4;++i)v.colour[i]=c[static_cast<std::size_t>(i)];
                            pause_vertices.push_back(v);}}
                    at+=g->advance*sc;}}
            batch(first);};
        // the game's highlighted text: a soft glow behind it, its letters drawn again faint and spread wide round it (wider and softer
        // than render_settings_grid's halo, as the retail lists' lit row)
        const auto glow_text=[&](std::string_view s,float pen,float top,float size,const Rgba& c){
            face_flags=glow_flags;
            constexpr float rings[4][2]{{1.5f,.13f},{3.5f,.08f},{6.f,.05f},{9.f,.03f}};
            for(const auto& ring:rings)for(int k=0;k<8;++k){const float a=.785398163f*static_cast<float>(k);
                text(s,pen+ring[0]*std::cos(a),top+ring[0]*std::sin(a),size,Rgba{c[0],c[1],c[2],ring[1]*glow_strength},false);}
            face_flags=text_flags;};
        const auto fitted=[&](const std::string& value,float size,float room){ // cut with "..." to the room
            if(advance(value,size)<=room)return value;
            std::string cut=value;
            while(!cut.empty()&&advance(cut+"...",size)>room)cut.pop_back();
            while(!cut.empty()&&cut.back()==' ')cut.pop_back();
            return cut+"...";};
        // words to `lines` lines of `room` (the last one cut with "..." when the rest does not fit)
        const auto wrapped=[&](const std::string& value,float size,float room,int lines){
            std::vector<std::string> out;std::string line;std::size_t i=0;
            while(i<value.size()){
                std::size_t j=value.find(' ',i);if(j==std::string::npos)j=value.size();
                const std::string word=value.substr(i,j-i);
                const std::string longer=line.empty()?word:line+" "+word;
                if(!line.empty()&&advance(longer,size)>room){
                    if(static_cast<int>(out.size())+1==lines){out.push_back(fitted(line+" "+value.substr(i),size,room));return out;}
                    out.push_back(line);line=word;}
                else line=longer;
                i=j+1;}
            if(!line.empty()){if(static_cast<int>(out.size())<lines)out.push_back(fitted(line,size,room));}
            return out;};
        // The highlight frame: a thin lit line round the box with breaks in it (on the top, right, bottom and left sides at fixed places),
        // a soft glow either side of the line fading out (vertex colours), in the glow swatch.
        // A rounded box's outline split finely (about every 2 units), each point with its outward normal (radial round the corners): the
        // strips along it (the highlight frame, the cards' inner shadow) follow the box at any size.
        struct Ring{std::vector<std::array<float,2>> points,normals;};
        const auto ring=[&](float x0,float y0,float x1,float y1,float radius){
            Ring r;
            const auto outline=rounded_outline(x0,y0,x1,y1,radius,8);
            const float cx=.5f*(x0+x1),cy=.5f*(y0+y1);
            for(std::size_t k=0;k<outline.size();++k){
                const auto& a=outline[k];const auto& b=outline[(k+1)%outline.size()];
                const float len=std::hypot(b[0]-a[0],b[1]-a[1]);const int n=std::max(1,static_cast<int>(len/2.f));
                for(int i=0;i<n;++i){const float t=static_cast<float>(i)/static_cast<float>(n);r.points.push_back({a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t});}}
            for(const auto& p:r.points){ // outward: away from the box's inner rectangle (radial round the corners)
                const float ix=std::clamp(p[0],x0+radius,x1-radius),iy=std::clamp(p[1],y0+radius,y1-radius);
                float nx=p[0]-ix,ny=p[1]-iy;const float l=std::hypot(nx,ny);
                if(l<1e-3f){nx=p[0]-cx;ny=p[1]-cy;const float l2=std::hypot(nx,ny);nx/=std::max(l2,1e-3f);ny/=std::max(l2,1e-3f);}else{nx/=l;ny/=l;}
                r.normals.push_back({nx,ny});}
            return r;};
        const auto highlight_frame=[&](float x0,float y0,float x1,float y1,float radius){
            const float w=x1-x0,h=y1-y0;
            // the breaks: [from, to] along each side (x on top / bottom, y on the sides), as the user's picture has them
            const auto in_break=[&](float px,float py){
                constexpr float half=5.f;
                const float top_x=x0+.62f*w,bottom_x=x0+.22f*w,left_y=y0+.2f*h,right_y=y0+.68f*h;
                if(py<=y0+.5f&&std::abs(px-top_x)<half)return true;
                if(py>=y1-.5f&&std::abs(px-bottom_x)<half)return true;
                if(px<=x0+.5f&&std::abs(py-left_y)<half)return true;
                if(px>=x1-.5f&&std::abs(py-right_y)<half)return true;
                return false;};
            const auto outline_ring=ring(x0,y0,x1,y1,radius); // finely split, so the breaks fall where they should
            const auto& points=outline_ring.points;const auto& normals=outline_ring.normals;
            const Rgba line=glow_tint({.44f,.74f,1.f,1.f}),glow=glow_tint({.12f,.55f,1.f,1.f});
            const auto band=[&](float from,float to,float alpha_from,float alpha_to,const Rgba& c,bool broken){ // a strip along the outline between two offsets
                const auto first=static_cast<std::uint32_t>(pause_vertices.size());
                for(std::size_t k=0;k<points.size();++k){
                    const std::size_t m=(k+1)%points.size();
                    const auto& p=points[k];const auto& q=points[m];
                    if(broken&&in_break(.5f*(p[0]+q[0]),.5f*(p[1]+q[1])))continue;
                    const auto& np=normals[k];const auto& nq=normals[m];
                    const Rgba a{c[0],c[1],c[2],c[3]*alpha_from},b{c[0],c[1],c[2],c[3]*alpha_to};
                    vertex(p[0]+np[0]*from,p[1]+np[1]*from,a);vertex(q[0]+nq[0]*from,q[1]+nq[1]*from,a);vertex(q[0]+nq[0]*to,q[1]+nq[1]*to,b);
                    vertex(p[0]+np[0]*from,p[1]+np[1]*from,a);vertex(q[0]+nq[0]*to,q[1]+nq[1]*to,b);vertex(p[0]+np[0]*to,p[1]+np[1]*to,b);}
                batch(first);};
            const float g=std::max(.15f,glow_strength);
            band(1.f,9.f,.42f*g,0.f,glow,false);   // the glow outside, unbroken
            band(-1.f,-6.f,.22f*g,0.f,glow,false); // and a little inside
            band(-.9f,.9f,1.f,1.f,line,true);       // the line, with its breaks
        };
        // (user, 2026-12-08: "make the internal of the cards a inner shadow like edit skater has its cards for items, looks alot better and
        // add noise to any texture you make so it matches skate 3s uis") The grain: the UI's grain texture (mod_icons.hpp mod_grain_texture)
        // over a rounded box, tiled at one texel a 720p pixel (user, 2026-12-08: "the noise needs to be rendered a lower res then scaled
        // up as skate 3s hud is rendered at 720p so render the noise at 720p then bilinear up to whatever res"): a UI unit is a 720p pixel,
        // the wrapped UI sampler is bilinear.
        // (user, 2026-12-08: "reduce the opacity too to like 15%") the grain layer's opacity
        constexpr float kGrainOpacity=.15f;
        const auto grain=[&](float x0,float y0,float x1,float y1,float radius,float alpha){
            if(!mod_grain_)return;
            const float tile=static_cast<float>(kModGrainSize);
            const auto outline=rounded_outline(x0,y0,x1,y1,radius,6);
            const float cx=.5f*(x0+x1),cy=.5f*(y0+y1);
            const Rgba c{1.f,1.f,1.f,alpha};
            const auto first=static_cast<std::uint32_t>(pause_vertices.size());
            const auto put=[&](float px,float py){vertex(px,py,c,mod_grain_->slot,px/tile,py/tile);};
            for(std::size_t k=0;k<outline.size();++k){const auto& a=outline[k];const auto& b=outline[(k+1)%outline.size()];put(cx,cy);put(a[0],a[1]);put(b[0],b[1]);}
            const auto n=static_cast<std::uint32_t>(pause_vertices.size())-first;
            if(n)pause_batches.push_back({first,n,true});};
        // A card as Edit Skater draws its item cards: a box set into the panel, its inside shading darker towards the edges (most under the
        // top edge, least over the bottom one), the grain over it.
        const auto card=[&](float x0,float y0,float x1,float y1,float radius,const Rgba& fill){
            round_box(x0,y0,x1,y1,radius,fill);
            const auto r=ring(x0,y0,x1,y1,radius);
            constexpr float depth=8.f;
            const auto shade=[](const std::array<float,2>& n){return Rgba{0.f,0.f,0.f,.42f*std::clamp(1.f-.45f*n[1],.55f,1.45f)};};
            constexpr Rgba clear{0.f,0.f,0.f,0.f};
            const auto first=static_cast<std::uint32_t>(pause_vertices.size());
            for(std::size_t k=0;k<r.points.size();++k){
                const std::size_t m=(k+1)%r.points.size();
                const auto& p=r.points[k];const auto& q=r.points[m];const auto& np=r.normals[k];const auto& nq=r.normals[m];
                const Rgba sp=shade(np),sq=shade(nq);
                vertex(p[0],p[1],sp);vertex(q[0],q[1],sq);vertex(q[0]-nq[0]*depth,q[1]-nq[1]*depth,clear);
                vertex(p[0],p[1],sp);vertex(q[0]-nq[0]*depth,q[1]-nq[1]*depth,clear);vertex(p[0]-np[0]*depth,p[1]-np[1]*depth,clear);}
            batch(first);
            grain(x0,y0,x1,y1,radius,kGrainOpacity);};
        // the retail chevron (mArrowleft's bitmap, pointing right) turned to point up or down; a flat triangle when it did not load
        const auto scroll_arrow=[&](float cx,float cy,bool up){
            constexpr float size=16.f;
            if(retail_arrow_left_){
                const auto draw=[&](const assets::AptTextureBinding& b,float w,float h,float alpha){
                    const float x0=cx-.5f*w,y0=cy-.5f*h,x1=cx+.5f*w,y1=cy+.5f*h;
                    const Rgba c{1.f,1.f,1.f,alpha};const std::uint32_t t=b.slot|glow_flags;
                    const auto first=static_cast<std::uint32_t>(pause_vertices.size());
                    // the texture's +u (the point) to screen up (or down): u from the bottom (or top), v across
                    const auto put=[&](float px,float py){const float u=up?(y1-py)/(y1-y0):(py-y0)/(y1-y0),v=(px-x0)/(x1-x0);vertex(px,py,c,t,u,v);};
                    put(x0,y0);put(x1,y0);put(x1,y1);put(x0,y0);put(x1,y1);put(x0,y1);
                    batch(first);};
                if(retail_arrow_glow_){const float s=size/static_cast<float>(std::max(1u,retail_arrow_left_->width));
                    draw(*retail_arrow_glow_,s*static_cast<float>(retail_arrow_glow_->height),s*static_cast<float>(retail_arrow_glow_->width),.6f*std::max(.2f,glow_strength));}
                draw(*retail_arrow_left_,size,size,1.f);
            }else{
                const Rgba c=glow_tint({.22f,.65f,1.f,1.f});const float d=up?-1.f:1.f;
                const auto first=static_cast<std::uint32_t>(pause_vertices.size());
                vertex(cx-8.f,cy-4.f*d,c);vertex(cx+8.f,cy-4.f*d,c);vertex(cx,cy+5.f*d,c);batch(first);
            }};

        // ---- the card (720-high units): the Other page's art at the user's width (1454 of its 2000 pixels: both ends, the middle cut out)
        const bool art=other_panel_.has_value();
        constexpr float art_w=2000.f,art_h=1301.f,art_top=150.f,art_foot=1180.f,card_art_w=1454.f;
        constexpr float panel_w=640.f,margin=34.f;
        const float s=panel_w/card_art_w,title_h=art_top*s,foot_h=(art_h-art_foot)*s;
        const bool icons=view->icons;
        const int count=static_cast<int>(view->entries.size());
        // list: one card a line
        constexpr float row_h=82.f,row_gap=8.f,pad_x=16.f,pad_y=8.f,icon_row=64.f;
        // icons: columns of cells (icon, name in up to two lines), the description box under them (all of today's 13 in three rows)
        constexpr int columns=5;
        constexpr float icon_size=72.f,name_size=16.f,cell_gap=8.f,describe_h=56.f;
        const float cell_w=(panel_w-2.f*pad_x)/static_cast<float>(columns),cell_h=icon_size+10.f+2.f*name_size+6.f;
        // the card is as tall as the list needs, at most the screen less the margins; the icons use the same card
        const float body_room=720.f-2.f*margin-title_h-foot_h-10.f-8.f-2.f*pad_y;
        const int list_fit=std::max(1,static_cast<int>((body_room+row_gap)/(row_h+row_gap)));
        const int list_shown=std::min(count,list_fit);
        const float body_h=std::max(static_cast<float>(list_shown)*(row_h+row_gap)-row_gap,2.f*cell_h+cell_gap+describe_h+10.f)+2.f*pad_y;
        const float panel_h=title_h+10.f+body_h+8.f+foot_h;
        const float left=std::round(.5f*(width-panel_w)),top=std::round(.5f*(720.f-panel_h));
        const float body_top=top+title_h+10.f,body_bottom=body_top+body_h;
        constexpr Rgba cream{.84f,.80f,.70f,1.f},navy{.105f,.14f,.185f,.97f},title_bar{.075f,.095f,.125f,1.f},title_ink{.86f,.83f,.74f,1.f};
        // the game's list colours (render/ui.hpp: item text 385570 / 70BBFF, values 0F4670 / 37A5FF): the highlighted name is 70BBFF under its
        // halo (the retail lit item; HUD Colours swaps it as it swaps the game's own)
        constexpr Rgba ink{.22f,.333f,.44f,1.f},ink_value{.06f,.275f,.44f,1.f},lit{.439f,.733f,1.f,1.f},lit_value{.216f,.647f,1.f,1.f};
        if(art){
            const float slice_w=.5f*card_art_w*s; // each end of the art, at its own scale
            const float cut=.5f*card_art_w/art_w;   // its share of the texture's width
            const auto band=[&](float y0,float y1,float v0,float v1){ // the two ends meet in the middle (the user's picture is cut so)
                quad(left,y0,left+slice_w,y1,{1.f,1.f,1.f,1.f},other_panel_->slot,{0.f,v0,cut,v1});
                quad(left+panel_w-slice_w,y0,left+panel_w,y1,{1.f,1.f,1.f,1.f},other_panel_->slot,{1.f-cut,v0,1.f,v1});};
            band(top,top+title_h,0.f,art_top/art_h);
            band(top+title_h,top+panel_h-foot_h,art_top/art_h,art_foot/art_h);
            band(top+panel_h-foot_h,top+panel_h,art_foot/art_h,1.f);
        }else{
            round_box(left,top,left+panel_w,top+panel_h,8.f,cream);
            round_box(left+7.f,top+9.f,left+panel_w-7.f,top+panel_h-foot_h,5.f,navy);
            round_box(left+7.f,top+9.f,left+panel_w-7.f,top+title_h-4.f,5.f,title_bar);
        }
        text(view->title,left+pad_x+12.f,top+title_h*.5f-17.f,34.f,title_ink,true);

        // ---- scrolling: whole lines (the game's lists jump a line); the highlighted entry kept in view unless the wheel moved the view
        const int lines=icons?(count+columns-1)/columns:count;
        const int lines_shown=icons?std::max(1,static_cast<int>((body_h-2.f*pad_y-describe_h-10.f+cell_gap+.5f)/(cell_h+cell_gap))):list_shown;
        const int selected_line=icons?view->selected/columns:view->selected;
        if(!mods_layout_.shown||icons!=mods_layout_.icons||view->selected!=mods_layout_.selected)mods_scroll_by_mouse_=false;
        if(!mods_scroll_by_mouse_){
            if(selected_line<mods_scroll_)mods_scroll_=selected_line;
            if(selected_line>=mods_scroll_+lines_shown)mods_scroll_=selected_line-lines_shown+1;}
        mods_scroll_=std::clamp(mods_scroll_,0,std::max(0,lines-lines_shown));
        mods_->mod_list_columns=columns;
        ModListLayout layout;
        layout.shown=true;layout.icons=icons;layout.selected=view->selected;
        const auto shown_entry=[&](int i){return &view->entries[static_cast<std::size_t>(i)];};
        const auto icon_quad=[&](const assets::ModListEntry& e,float x0,float y0,float side,float alpha){
            const auto it=mod_icon_slots_.find(e.icon_key());
            if(it==mod_icon_slots_.end()){round_box(x0,y0,x0+side,y0+side,.07f*side,{.08f,.07f,.06f,alpha});return;}
            const float dim=e.off||e.disabled?.45f:1.f;
            quad(x0,y0,x0+side,y0+side,{dim,dim,dim,alpha},it->second.slot);};
        constexpr Rgba box{.06f,.075f,.09f,.55f},box_lit{.07f,.11f,.15f,.8f},dim_ink{.22f,.333f,.44f,.45f},dim_value{.06f,.275f,.44f,.45f};
        if(!icons){
            const float x0=left+pad_x,x1=left+panel_w-pad_x;
            for(int line=0;line<list_shown;++line){
                const int i=mods_scroll_+line;
                if(i>=count)break;
                const auto& e=*shown_entry(i);
                const bool sel=i==view->selected;
                const float y0=body_top+pad_y+static_cast<float>(line)*(row_h+row_gap),y1=y0+row_h;
                card(x0,y0,x1,y1,7.f,sel?box_lit:box);
                const float ix=x0+9.f,iy=y0+.5f*(row_h-icon_row);
                icon_quad(e,ix,iy,icon_row,1.f);
                const float tx=ix+icon_row+14.f,room=x1-12.f-tx;
                constexpr float title_size=27.f,status_size=18.f,desc_size=18.f;
                std::string status=e.status;
                const float status_w=status.empty()?0.f:advance(status,status_size)+12.f;
                const std::string name=fitted(e.name,title_size,room-status_w);
                const float ny=y0+7.f;
                if(sel)glow_text(name,tx,ny,title_size,{.0f,.8f,1.f,.95f});
                text(name,tx,ny,title_size,sel?lit:e.disabled?dim_ink:ink,false);
                if(!status.empty()) // a mod that is off: the word beside its name, in the value colour (the game's values under a row)
                    text(status,tx+advance(name,title_size)+12.f,ny+(title_size-status_size)-1.f,status_size,e.disabled?dim_value:sel?lit_value:ink_value,false);
                const auto desc=wrapped(e.description,desc_size,room,2);
                for(std::size_t k=0;k<desc.size();++k)
                    text(desc[k],tx,ny+title_size+5.f+static_cast<float>(k)*(desc_size+1.f),desc_size,sel?lit_value:e.disabled?dim_value:ink_value,false);
                if(sel)highlight_frame(x0-2.f,y0-2.f,x1+2.f,y1+2.f,9.f);
                if(!e.disabled)layout.entries.push_back({i,{x0,y0,x1,y1}});
            }
        }else{
            const float grid_top=body_top+pad_y+4.f;
            for(int line=0;line<lines_shown;++line)for(int c=0;c<columns;++c){
                const int i=(mods_scroll_+line)*columns+c;
                if(i>=count)break;
                const auto& e=*shown_entry(i);
                const bool sel=i==view->selected;
                const float cx0=left+pad_x+static_cast<float>(c)*cell_w,cy0=grid_top+static_cast<float>(line)*(cell_h+cell_gap);
                const float x0=cx0+4.f,x1=cx0+cell_w-4.f,y1=cy0+cell_h;
                card(x0,cy0,x1,y1,7.f,sel?box_lit:box);
                const float ix=cx0+.5f*(cell_w-icon_size),iy=cy0+6.f;
                icon_quad(e,ix,iy,icon_size,1.f);
                const auto name=wrapped(e.name,name_size,x1-x0-10.f,2);
                const float first_y=iy+icon_size+4.f+(name.size()==1?.5f*name_size:0.f);
                for(std::size_t k=0;k<name.size();++k){
                    const float nw=advance(name[k],name_size),nx=.5f*(x0+x1)-.5f*nw,ny=first_y+static_cast<float>(k)*name_size;
                    if(sel)glow_text(name[k],nx,ny,name_size,{.0f,.8f,1.f,.95f});
                    text(name[k],nx,ny,name_size,sel?lit:e.disabled?dim_ink:ink,false);}
                if(sel)highlight_frame(x0-2.f,cy0-2.f,x1+2.f,y1+2.f,9.f);
                if(!e.disabled)layout.entries.push_back({i,{x0,cy0,x1,y1}});
            }
            // the highlighted mod's description: Edit Skater's description box (a lighter inset on a darker band)
            const float dy1=body_bottom-pad_y,dy0=dy1-describe_h;
            card(left+pad_x,dy0,left+panel_w-pad_x,dy1,7.f,{.05f,.06f,.07f,.55f});
            round_box(left+pad_x+5.f,dy0+5.f,left+panel_w-pad_x-5.f,dy1-5.f,5.f,{.12f,.137f,.15f,.9f});
            grain(left+pad_x+5.f,dy0+5.f,left+panel_w-pad_x-5.f,dy1-5.f,5.f,kGrainOpacity);
            const auto& e=*shown_entry(view->selected);
            constexpr float desc_size=18.f;
            std::string described=e.description;
            if(!e.status.empty())described=e.name+" ("+e.status+"): "+described;
            const auto desc=wrapped(described,desc_size,panel_w-2.f*pad_x-30.f,2);
            const float block=static_cast<float>(desc.size())*(desc_size+2.f);
            for(std::size_t k=0;k<desc.size();++k)
                text(desc[k],left+pad_x+15.f,.5f*(dy0+dy1)-.5f*block+static_cast<float>(k)*(desc_size+2.f),desc_size,lit_value,false);
        }
        // the scroll arrows: more above / below
        const float area_top=body_top+2.f,area_bottom=icons?body_bottom-pad_y-describe_h-1.f:body_bottom-1.f;
        if(mods_scroll_>0){scroll_arrow(left+.5f*panel_w,area_top,true);layout.buttons.push_back({"up",{left+.5f*panel_w-14.f,area_top-10.f,left+.5f*panel_w+14.f,area_top+10.f}});}
        if(mods_scroll_+lines_shown<lines){scroll_arrow(left+.5f*panel_w,area_bottom,false);layout.buttons.push_back({"down",{left+.5f*panel_w-14.f,area_bottom-10.f,left+.5f*panel_w+14.f,area_bottom+10.f}});}

        // ---- the buttons, bottom right on the cream: the GAME's own button pictures (button_A.Texture ..., the PlayStation set while one
        // is shown), cut to their drawn pixels as the settings grids do; flat discs when a picture is missing
        struct Hint{std::string letter,label;};
        const std::vector<Hint> hints{{"A","Select"},{"Y",icons?"List View":"Icon View"},{"B","Back"}};
        const auto disc_colour=[](std::string_view letter)->Rgba{
            return letter=="B"?Rgba{.72f,.12f,.08f,1.f}:letter=="X"?Rgba{.1f,.35f,.8f,1.f}:letter=="Y"?Rgba{.85f,.65f,.05f,1.f}:Rgba{.38f,.62f,.12f,1.f};};
        // (user, 2026-12-11: "shrink em ... it looks oversized") the game's own hint size, as render_settings_grid's (was 30 / 24 / 22)
        constexpr float disc=22.f,hint_gap=18.f,label_size=19.f;
        const auto game_button=[&](std::string_view letter,float bx,float by)->float{ // the drawn width; 0 when the picture is missing
            const auto it=fe_images.find("button_"+std::string(letter)+".Texture");
            if(it==fe_images.end()||it->second.height==0)return 0.f;
            const auto& asset=it->second;
            auto [cached,inserted]=lamp_glyph_bounds_.try_emplace(asset.slot,std::array<float,4>{0,0,1,1});
            if(inserted){
                if(const auto* tex=ui_texture(asset.slot);tex&&tex->width&&tex->height&&tex->rgba.size()==static_cast<std::size_t>(tex->width)*tex->height*4){
                    auto l=tex->width,t=tex->height;std::uint32_t r=0,b=0;
                    for(std::uint32_t row=0;row<tex->height;++row)for(std::uint32_t col=0;col<tex->width;++col)
                        if(tex->rgba[(static_cast<std::size_t>(row)*tex->width+col)*4+3]>24){l=std::min(l,col);r=std::max(r,col+1);t=std::min(t,row);b=std::max(b,row+1);}
                    if(l<r&&t<b)cached->second={static_cast<float>(l)/tex->width,static_cast<float>(t)/tex->height,static_cast<float>(r)/tex->width,static_cast<float>(b)/tex->height};
                }
            }
            const auto uv=cached->second;
            const float aspect=(uv[2]-uv[0])*static_cast<float>(asset.width)/((uv[3]-uv[1])*static_cast<float>(asset.height));
            quad(bx,by,bx+disc*aspect,by+disc,{1.f,1.f,1.f,1.f},asset.slot,uv);
            return disc*aspect;};
        float total=0.f;
        for(const auto& h:hints)total+=disc+7.f+advance(h.label,label_size)+hint_gap;
        float x=left+panel_w-pad_x-6.f-(total-hint_gap);
        const float y=top+panel_h-foot_h*.5f-disc*.5f+2.f;
        for(const auto& h:hints){
            const float x_start=x;
            float drawn=game_button(h.letter,x,y);
            if(drawn<=0.f){
                round_box(x,y,x+disc,y+disc,disc*.5f,disc_colour(h.letter));
                text(h.letter,x+disc*.5f-.5f*advance(h.letter,14.f),y+4.f,14.f,{1.f,1.f,1.f,1.f},false);
                drawn=disc;}
            x+=std::max(drawn,disc)+7.f;
            text(h.label,x,y+1.f,label_size,{.12f,.12f,.14f,1.f},false);
            x+=advance(h.label,label_size)+hint_gap;
            layout.buttons.push_back({h.letter,{x_start-4.f,y-4.f,x-hint_gap+4.f,y+disc+4.f}});
        }
        mods_layout_=std::move(layout);
    }
    // ==== plugins ==== a plugin mod that has the player: a line of text at the bottom middle (First Person Bhop's speed) and a cross in
    // the middle of the screen, in the HUD's font; "" / false: nothing (main.cpp sets them every frame)
public:
    void set_plugin_overlay(std::string text, bool crosshair) { plugin_text_ = std::move(text); plugin_crosshair_ = crosshair; }
    // ==== location photos ==== (user 2026-12-16: "show the name of the map in the top left") the row being framed; UI, so never in
    // the photo (taken without it). "": nothing (main.cpp)
    std::string photo_label;
private:
    std::string plugin_text_;
    bool plugin_crosshair_ = false;
    // ==== PB Leaderboard ==== the overlay, the session being played (main.cpp), the mod's on, the Party Play map's PBs pick (a session's
    // key; "" every session)
    PbOverlay pb_;
    std::string pb_session_;
    bool pb_available_ = false;
    std::optional<std::string> pb_map_request_;
    // A game button's picture for the overlay's hints (button_A.Texture ...: the PlayStation set while one is shown), cut to its drawn
    // pixels as the Mods list's (lamp_glyph_bounds_)
    std::optional<std::pair<assets::AptTextureBinding, std::array<float, 4>>> button_picture(std::string_view letter) {
        const auto it = fe_images.find("button_" + std::string(letter) + ".Texture");
        if (it == fe_images.end() || it->second.height == 0) return std::nullopt;
        const auto& asset = it->second;
        auto [cached, inserted] = lamp_glyph_bounds_.try_emplace(asset.slot, std::array<float, 4>{0, 0, 1, 1});
        if (inserted)
            if (const auto* tex = ui_texture(asset.slot); tex && tex->width && tex->height && tex->rgba.size() == static_cast<std::size_t>(tex->width) * tex->height * 4) {
                auto l = tex->width, t = tex->height;
                std::uint32_t r = 0, b = 0;
                for (std::uint32_t row = 0; row < tex->height; ++row)
                    for (std::uint32_t col = 0; col < tex->width; ++col)
                        if (tex->rgba[(static_cast<std::size_t>(row) * tex->width + col) * 4 + 3] > 24) {
                            l = std::min(l, col); r = std::max(r, col + 1); t = std::min(t, row); b = std::max(b, row + 1);
                        }
                if (l < r && t < b)
                    cached->second = {static_cast<float>(l) / tex->width, static_cast<float>(t) / tex->height, static_cast<float>(r) / tex->width, static_cast<float>(b) / tex->height};
            }
        return std::make_pair(asset, cached->second);
    }
    void render_pb_overlay() {
        if (!pb_.is_open()) return;
        const auto* font = fe_font("Futura Std Medium"); // (==== Custom Font ==== the player's first)
        if (!font) return;
        CeListKit kit(pause_vertices, pause_batches, *font, ui_width());
        kit.grain_texture = mod_grain_;
        kit.grain_tile = static_cast<float>(kModGrainSize);
        pb_.render(kit, [this](std::string_view letter) { return button_picture(letter); });
    }
    void render_plugin_overlay() {
        if (plugin_text_.empty() && !plugin_crosshair_) return;
        const auto* font = fe_font("Futura Std Medium");
        const auto screen = assets::apt_screen();
        if (!font || !screen.width || !screen.height) return;
        const auto& metrics = font->metrics;
        const float width = 720.f * screen.width / screen.height;
        const auto measure = [&](std::string_view text, float line_height) {
            const float scale = line_height / std::max(1.f, metrics.line_height);
            float w = 0.f;
            for (const unsigned char ch : text) if (const auto* g = metrics.mapped_glyph(ch)) w += g->advance * scale;
            return w;
        };
        if (plugin_crosshair_) {
            constexpr float h = 44.f;
            const float scale = h / std::max(1.f, metrics.line_height);
            draw_hud_label("+", (width - measure("+", h)) * .5f, 360.f - metrics.ascent * scale + .3f * h, h, true, .9f);
        }
        if (!plugin_text_.empty()) {
            constexpr float h = 30.f;
            draw_hud_label(plugin_text_, (width - measure(plugin_text_, h)) * .5f, 720.f - 96.f, h, true);
        }
    }
    std::vector<std::string> tas_readout_; // ==== TAS HUD ==== set_tas_readout
    float tas_readout_top_ = 0.f;
public:
    // ==== shader notice ==== a flat bar on the HUD (720-line units): a dark track and the filled part of it
    void draw_hud_bar(float left, float top, float length, float height, float fill) {
        const auto screen = assets::apt_screen();
        if (!screen.width || !screen.height) return;
        const float width = 720.f * screen.width / screen.height;
        const auto first = static_cast<std::uint32_t>(pause_vertices.size());
        const auto quad = [&](float x0, float y0, float x1, float y1, float shade, float opacity) {
            constexpr int corners[6][2] = {{0,0}, {1,0}, {1,1}, {0,0}, {1,1}, {0,1}};
            for (const auto& corner : corners) {
                render::UiVertex v;
                v.position[0] = 2.f * (corner[0] ? x1 : x0) / width - 1.f;
                v.position[1] = 2.f * (corner[1] ? y1 : y0) / 720.f - 1.f;
                v.uv[0] = v.uv[1] = 0.f;
                v.colour[0] = v.colour[1] = v.colour[2] = shade;
                v.colour[3] = opacity;
                v.texture = std::numeric_limits<std::uint32_t>::max(); // (the white texel)
                pause_vertices.push_back(v);
            }
        };
        quad(left - 1.f, top - 1.f, left + length + 1.f, top + height + 1.f, 0.f, 0.55f);
        quad(left, top, left + length * std::clamp(fill, 0.f, 1.f), top + height, 1.f, 0.95f);
        pause_batches.push_back({first, static_cast<std::uint32_t>(pause_vertices.size()) - first, false});
    }
    void render_fps_counter(double fps) {
        if (fps <= 0.0) return;
        char label[32];
        std::snprintf(label, sizeof label, "%.0f FPS", fps);
        draw_hud_label(label, 22.f, 18.f, 24.f, true);
    }


    // ==== online name colour boxes ==== (HUD Colours > Online Name Colour Boxes; user, 2026-12-07: "open a submenu where it shows the
    // actual screen with a full set of from player 1-8 as we support 8 player lobbys and then allow you to change each one") while that
    // page is open: the online leaderboard (hud2/leaderboardhud filled as the online lobby fills it: RankName, Player 1-8 in slots 0-7,
    // Player 1 the local player and the host) at 130 %, centred in the left third of the screen beside the menu; each row's box takes
    // the colour picked for its slot as it changes (HudLeaderboardScreen::render, AptHudPalette::name_boxes).
    std::unique_ptr<assets::HudLeaderboardScreen> name_box_preview_;
    bool name_box_preview_open() const {
        for (const auto* s : {options_, mods_})
            if (s && s->is_open() && s->host_screen_key() == "core:mods/hud-colours.name_boxes") return true;
        return false;
    }
    void update_name_box_preview(double dt) { // shown while the page is open, its players and animation (the frame's FE update and tests)
        if (!name_box_preview_) return;
        if (!name_box_preview_open()) { if (name_box_preview_->showing()) name_box_preview_->show(false); return; }
        assets::HudLeaderboardScreen::Data d;
        d.layout = 11; d.party_play = false; d.online = true; d.show_players = true; d.title = "ID_FREESKATE_LOBBY";
        for (int i = 0; i < 8; ++i) {
            assets::HudLeaderboardScreen::Row r;
            r.name = "#Player " + std::to_string(i + 1); r.rank = i + 1; r.value = 1; r.index = i;
            r.highlight = i == 0; r.turn = i == 0;
            d.rows.push_back(std::move(r));
        }
        d.count = 8;
        name_box_preview_->set(d);
        if (!name_box_preview_->showing()) name_box_preview_->show(true);
        name_box_preview_->update(dt);
    }
    void render_name_box_preview() {
        if (!name_box_preview_ || !name_box_preview_->showing()) return;
        std::vector<render::UiVertex> v;
        std::vector<render::UiBatch> b;
        name_box_preview_->render(v, b);
        if (v.empty()) return;
        const float w = assets::hud_view_width();
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        for (const auto& p : v) {
            if (p.colour[3] <= .02f) continue;
            const float ux = (p.position[0] + 1.f) * w * .5f, uy = (p.position[1] + 1.f) * 360.f;
            x0 = std::min(x0, ux); y0 = std::min(y0, uy); x1 = std::max(x1, ux); y1 = std::max(y1, uy);
        }
        if (!(x1 > x0 && y1 > y0)) return;
        constexpr float scale = 1.3f;
        const float cx = (x0 + x1) * .5f, cy = (y0 + y1) * .5f, tx = w / 3.f * .5f + 40.f, ty = 360.f;
        const auto base = static_cast<std::uint32_t>(pause_vertices.size());
        for (auto p : v) {
            const float ux = (p.position[0] + 1.f) * w * .5f, uy = (p.position[1] + 1.f) * 360.f;
            p.position[0] = 2.f * (tx + (ux - cx) * scale) / w - 1.f;
            p.position[1] = (ty + (uy - cy) * scale) / 360.f - 1.f;
            pause_vertices.push_back(p);
        }
        for (auto batch : b) { batch.first_vertex += base; pause_batches.push_back(batch); }
    }
    // ==== Movable HUD ==== the width draw_hud_label gives a label (Futura Std Medium), UI units
    float hud_label_width(std::string_view label, float line_height) const {
        const auto* font = fe_font("Futura Std Medium"); // (==== Custom Font ==== the player's first)
        if(!font)return 0.f;
        const auto& metrics = font->metrics;
        const float scale = line_height / std::max(1.f, metrics.line_height);
        float pen = 0.f;
        for (const unsigned char ch : label)
            if (const auto* glyph = metrics.mapped_glyph(ch)) pen += glyph->advance * scale;
        return pen;
    }
    // ==== Movable HUD ==== the layout editor over the held game (assets::hud_editor_view, the Movable HUD mod's Edit Layout): a box round
    // every element (bright: the picked one; faint: one that is not on screen now), its name, the snap guide in use and the keys, in a card
    // at the top (at the bottom while the picked element is up there).
    void render_hud_layout_editor(const assets::HudEditorView& view) {
        if (!view.open) return;
        const float w = assets::hud_view_width();
        using Colour = std::array<float, 4>;
        const auto quad = [&](float x, float y, float qw, float qh, Colour c) {
            const auto first = static_cast<std::uint32_t>(pause_vertices.size());
            constexpr int corners[6][2]{{0,0},{1,0},{1,1},{0,0},{1,1},{0,1}};
            for (const auto& k : corners) {
                render::UiVertex v;
                v.position[0] = 2.f * (x + qw * k[0]) / w - 1.f;
                v.position[1] = (y + qh * k[1]) / 360.f - 1.f;
                v.texture = 0xffffffffu;
                std::copy(c.begin(), c.end(), v.colour);
                pause_vertices.push_back(v);
            }
            pause_batches.push_back({first, 6, false});
        };
        const auto outline = [&](const std::array<float, 4>& b, float t, Colour c) {
            quad(b[0] - t, b[1] - t, b[2] + 2 * t, t, c);
            quad(b[0] - t, b[1] + b[3], b[2] + 2 * t, t, c);
            quad(b[0] - t, b[1], t, b[3], c);
            quad(b[0] + b[2], b[1], t, b[3], c);
        };
        constexpr Colour ink{.025f, .033f, .045f, .85f}, edge{.31f, .77f, .84f, 1.f}, pick{.31f, .77f, .84f, .16f},
            shown{.92f, .95f, .97f, .75f}, hidden{.92f, .95f, .97f, .35f}, guide{1.f, .82f, .2f, .95f};
        const auto name_tag = [&](const assets::HudEditorBox& b, float opacity) {
            const float tw = hud_label_width(b.name, 15.f);
            const float x = std::clamp(b.box[0], 2.f, std::max(2.f, w - tw - 10.f));
            const float y = b.box[1] >= 24.f ? b.box[1] - 22.f : b.box[1] + b.box[3] + 4.f;
            quad(x - 1.f, y, tw + 10.f, 20.f, {ink[0], ink[1], ink[2], ink[3] * opacity});
            draw_hud_label(b.name, x + 4.f, y + 2.f, 15.f, false, opacity);
        };
        if (view.area) { // ==== 16:9 HUD Area ==== the sides outside it dimmed, its edges drawn
            const auto [left, right] = *view.area;
            quad(0.f, 0.f, left, 720.f, {ink[0], ink[1], ink[2], .45f});
            quad(right, 0.f, w - right, 720.f, {ink[0], ink[1], ink[2], .45f});
            quad(left - 1.f, 0.f, 2.f, 720.f, {edge[0], edge[1], edge[2], .55f});
            quad(right - 1.f, 0.f, 2.f, 720.f, {edge[0], edge[1], edge[2], .55f});
        }
        for (const auto& b : view.boxes) {
            if (b.selected) continue;
            outline(b.box, 3.f, {ink[0], ink[1], ink[2], b.drawn ? .7f : .35f});
            outline(b.box, 1.5f, b.drawn ? shown : hidden);
            name_tag(b, b.drawn ? .9f : .55f);
        }
        const assets::HudEditorBox* selected = nullptr;
        for (const auto& b : view.boxes) if (b.selected) selected = &b;
        if (view.guide_x) quad(*view.guide_x - 1.f, 0.f, 2.f, 720.f, guide);
        if (view.guide_y) quad(0.f, *view.guide_y - 1.f, w, 2.f, guide);
        if (selected) {
            quad(selected->box[0], selected->box[1], selected->box[2], selected->box[3], pick);
            outline(selected->box, 4.f, ink);
            outline(selected->box, 2.5f, edge);
            name_tag(*selected, 1.f);
        }
        // the card: title (the element), detail (where it is), help (the keys)
        const float card_w = std::min(w - 40.f, std::max({hud_label_width(view.title, 24.f), hud_label_width(view.detail, 17.f),
                                                          hud_label_width(view.help, 15.f)}) + 40.f);
        const float card_h = 84.f;
        const bool low = selected && selected->box[1] + selected->box[3] * .5f < 230.f;
        const float cx = (w - card_w) * .5f, cy = low ? 720.f - card_h - 18.f : 18.f;
        quad(cx, cy, card_w, card_h, ink);
        quad(cx, cy, card_w, 3.f, edge);
        draw_hud_label(view.title, (w - hud_label_width(view.title, 24.f)) * .5f, cy + 9.f, 24.f);
        draw_hud_label(view.detail, (w - hud_label_width(view.detail, 17.f)) * .5f, cy + 38.f, 17.f, false, .85f);
        draw_hud_label(view.help, (w - hud_label_width(view.help, 15.f)) * .5f, cy + 60.f, 15.f, false, .75f);
    }

    void render_lamp_editor(const assets::LampEditorPanel& panel) {
        if (panel.title.empty()) return;
        const auto screen = assets::apt_screen();
        if (!screen.width || !screen.height) return;
        const float w = 720.f * screen.width / screen.height;
        using Colour = std::array<float, 4>;
        using Rect = assets::LampEditorRect;
        using Kind = assets::LampEditorWidgetKind;
        constexpr Colour ink{.025f, .033f, .045f, .96f};
        constexpr Colour card{.067f, .086f, .11f, .98f};
        constexpr Colour focus{.15f, .27f, .33f, 1.f};
        constexpr Colour edge{.31f, .77f, .84f, 1.f};
        constexpr Colour faded{.21f, .27f, .31f, .95f};
        constexpr Colour white{.97f, .98f, .97f, 1.f};
        const auto vertex = [&](float x, float y, Colour colour, std::uint32_t texture = 0xffffffffu,
                                float u = 0.f, float v = 0.f) {
            render::UiVertex out;
            out.position[0] = 2.f * x / w - 1.f;
            out.position[1] = y / 360.f - 1.f;
            out.uv[0] = u; out.uv[1] = v; out.texture = texture;
            std::copy(colour.begin(), colour.end(), out.colour);
            pause_vertices.push_back(out);
        };
        const auto quad = [&](Rect r, Colour colour, std::uint32_t texture = 0xffffffffu,
                              std::array<float,4> uv = {0,0,1,1}) {
            const auto first = static_cast<std::uint32_t>(pause_vertices.size());
            constexpr int corners[][2]{{0,0},{1,0},{1,1},{0,0},{1,1},{0,1}};
            for (const auto& corner : corners)
                vertex(r.x + r.width * corner[0], r.y + r.height * corner[1], colour, texture,
                       uv[corner[0] * 2], uv[corner[1] * 2 + 1]);
            pause_batches.push_back({first, 6, false});
        };
        const auto glyph = [&](std::string_view name, float x, float y) {
            const auto key = name == "RB" ? "button_R_Bumper.Texture" : "button_" + std::string(name) + ".Texture";
            if (const auto it = fe_images.find(key); it != fe_images.end() && it->second.height != 0) {
                const auto& asset = it->second;
                auto [cached, inserted] = lamp_glyph_bounds_.try_emplace(asset.slot, std::array<float,4>{0,0,1,1});
                if (inserted) {
                    if (const auto* tex = ui_texture(asset.slot); tex && tex->width && tex->height &&
                        tex->rgba.size() == static_cast<std::size_t>(tex->width) * tex->height * 4) {
                        auto left = tex->width, top = tex->height;
                        std::uint32_t right = 0, bottom = 0;
                        for (std::uint32_t row = 0; row < tex->height; ++row)
                            for (std::uint32_t col = 0; col < tex->width; ++col)
                                if (tex->rgba[(static_cast<std::size_t>(row) * tex->width + col) * 4 + 3] > 24) {
                                    left = std::min(left,col); right = std::max(right,col+1);
                                    top = std::min(top,row); bottom = std::max(bottom,row+1);
                                }
                        if (left < right && top < bottom)
                            cached->second = {static_cast<float>(left)/tex->width, static_cast<float>(top)/tex->height,
                                              static_cast<float>(right)/tex->width, static_cast<float>(bottom)/tex->height};
                    }
                }
                const auto uv = cached->second;
                const float aspect = (uv[2] - uv[0]) * asset.width / ((uv[3] - uv[1]) * asset.height);
                const float gw = std::min(32.f, 22.f * aspect);
                const float gh = gw / aspect;
                quad({x + (32.f - gw) / 2, y + (24.f - gh) / 2, gw, gh}, white, asset.slot, uv);
            } else {
                quad({x + 2.f, y + 2.f, 28.f, 20.f}, faded);
                draw_hud_label(name, x + 8.f, y + 3.f, 15.f);
            }
        };
        const auto wheel = [&](Rect r) {
            const float cx = r.x + r.width / 2, cy = r.y + r.height / 2, radius = r.width / 2;
            constexpr int segments = 96;
            const auto first = static_cast<std::uint32_t>(pause_vertices.size());
            const auto rim = [&](int i) {
                const float hue = static_cast<float>(i) / segments;
                const float angle = hue * 6.2831853f;
                const auto c = assets::lamp_editor_rgb(hue, 1.f, 1.f);
                vertex(cx + radius * std::cos(angle), cy - radius * std::sin(angle), {c[0],c[1],c[2],1.f});
            };
            for (int i = 0; i < segments; ++i) {
                vertex(cx, cy, white);
                rim(i);
                rim(i + 1);
            }
            pause_batches.push_back({first, segments * 3, false});
            const float angle = panel.hue * 6.2831853f;
            const float x = cx + radius * panel.saturation * std::cos(angle);
            const float y = cy - radius * panel.saturation * std::sin(angle);
            const auto sample = assets::lamp_editor_rgb(panel.hue, panel.saturation, panel.value);
            quad({x - 7.f,y - 7.f,14.f,14.f}, ink);
            quad({x - 5.f,y - 5.f,10.f,10.f}, white);
            quad({x - 3.f,y - 3.f,6.f,6.f}, {sample[0],sample[1],sample[2],1.f});
            quad({340.f, 70.f, 34.f, 28.f}, white);
            quad({343.f, 73.f, 28.f, 22.f}, {sample[0],sample[1],sample[2],1.f});
        };
        const auto marker_on_screen = [&](const std::array<float,2>& point) {
            return point[0] > 14.f && point[0] < w - 14.f && point[1] > 14.f && point[1] < 631.f;
        };
        if (panel.free_layout) { // ==== challenge editor ==== the editor lays out its own boxes and text
            for (const auto& s : panel.shapes) {
                if (s.text.empty()) { quad(s.rect, s.colour); continue; }
                const float tw = s.align ? hud_label_width(s.text, s.size) : 0.f;
                const float x = s.align == 1 ? s.rect.x + (s.rect.width - tw) * .5f : s.align == 2 ? s.rect.x + s.rect.width - tw : s.rect.x;
                draw_hud_label(s.text, x, s.rect.y + (s.rect.height - s.size) * .5f, s.size, false, s.colour[3]);
            }
        } else if (!panel.modal) {
            if (!panel.paint_mode) {
                quad({w/2.f - 8.f,359.f,16.f,2.f},white);
                quad({w/2.f - 1.f,352.f,2.f,16.f},white);
            }
            if (panel.paint_mode && panel.marker && marker_on_screen(*panel.marker)) {
                const auto [x,y] = *panel.marker;
                const float radius = panel.brush_radius;
                const int steps = std::max(16,static_cast<int>(radius * 3));
                for (int i = 0; i < steps; ++i) {
                    const float angle = 6.2831853f * i / steps;
                    const float px = x + radius * std::cos(angle), py = y + radius * std::sin(angle);
                    quad({px-1.5f,py-1.5f,3.f,3.f},ink);
                    quad({px-.75f,py-.75f,1.5f,1.5f},panel.grabbing ? edge : white);
                }
            }
            if (!panel.paint_mode && panel.marker && marker_on_screen(*panel.marker)) {
                const auto [x,y] = *panel.marker;
                const Colour marker = panel.grabbing ? edge : white;
                quad({x - 9.f,y - 9.f,18.f,18.f}, ink);
                quad({x - 6.f,y - 6.f,12.f,2.f},marker);
                quad({x - 6.f,y + 4.f,12.f,2.f},marker);
                quad({x - 6.f,y - 4.f,2.f,8.f},marker);
                quad({x + 4.f,y - 4.f,2.f,8.f},marker);
                if (panel.grabbing && panel.aim_marker && marker_on_screen(*panel.aim_marker)) {
                    const auto [tx,ty] = *panel.aim_marker;
                    for (int i = 1; i <= 12; ++i) {
                        const float k = i / 12.f;
                        quad({x + k*(tx-x) - 1.5f, y + k*(ty-y) - 1.5f, 3.f, 3.f}, edge);
                    }
                }
            }
            quad({26.f,575.f,468.f,66.f}, ink);
            quad({26.f,575.f,3.f,66.f}, edge);
            draw_hud_label(panel.title, 40.f,583.f,24.f);
            draw_hud_label(panel.detail, 40.f,613.f,17.f);
        } else if (panel.side_items.empty()) {
            const float height = panel.colour_wheel ? 544.f : 497.f;
            quad({26.f,57.f,370.f,height}, ink);
            quad({26.f,57.f,370.f,3.f}, edge);
            draw_hud_label(panel.title, 42.f,70.f,29.f);
            draw_hud_label(panel.detail, 42.f,105.f,16.f);
        }
        if (!panel.side_items.empty()) { // ==== challenge maker ==== Place in World's list on the left (the camera holds still)
            const float top = 120.f, step = 40.f;
            const float height = 58.f + step * static_cast<float>(panel.side_items.size());
            quad({26.f,top,300.f,height}, ink);
            quad({26.f,top,300.f,3.f}, edge);
            draw_hud_label(panel.side_title, 42.f,top + 12.f,26.f,true);
            draw_hud_label(panel.detail, 42.f,top + height + 8.f,16.f,true);
            for (std::size_t i = 0; i < panel.side_items.size(); ++i) {
                const float y = top + 52.f + step * static_cast<float>(i);
                const bool lit = static_cast<int>(i) == panel.side_selected;
                if (lit) { quad({30.f,y - 3.f,292.f,step - 4.f}, focus); quad({30.f,y - 3.f,3.f,step - 4.f}, edge); }
                draw_hud_label(panel.side_items[i], 44.f,y + 4.f,20.f,lit,lit ? 1.f : .6f);
            }
        }

        for (const auto& item : panel.widgets) {
            const auto r = item.rect;
            const Colour base = !item.enabled ? ink : item.highlighted ? focus : card;
            switch (item.kind) {
            case Kind::wheel:
                wheel(r);
                break;
            case Kind::swatch:
                quad(r, item.highlighted ? edge : faded);
                quad({r.x+3.f,r.y+3.f,r.width-6.f,r.height-6.f},
                     {item.colour[0],item.colour[1],item.colour[2],1.f});
                break;
            case Kind::button:
                quad(r, base);
                quad({r.x,r.y,r.width,2.f}, item.highlighted ? edge : faded);
                if (item.fraction > 0.f) quad({r.x,r.y+r.height-3.f,r.width*item.fraction,3.f},edge);
                if (!item.glyph.empty()) glyph(item.glyph, r.x+8.f,r.y+9.f);
                draw_hud_label(item.label,r.x+(item.glyph.empty() ? 12.f : 48.f),r.y+(r.height < 40.f ? 8.f : 12.f),17.f);
                break;
            case Kind::row:
            case Kind::slider:
                quad(r, base);
                if (item.highlighted) quad({r.x,r.y,3.f,r.height}, edge);
                draw_hud_label(item.label, r.x+12.f,r.y+5.f,20.f,false,item.enabled ? 1.f : .35f);
                if (!item.enabled) break;
                if (r.height > 45.f) draw_hud_label(item.value,r.x+12.f,r.y+30.f,14.f);
                else draw_hud_label(item.value,r.x+213.f,r.y+7.f,15.f);
                if (item.kind == Kind::slider) {
                    const float span = r.width - 24.f;
                    quad({r.x+12.f,r.y+r.height-6.f,span,2.f},faded);
                    quad({r.x+12.f,r.y+r.height-6.f,span*item.fraction,2.f},edge);
                    quad({r.x+9.f+span*item.fraction,r.y+r.height-8.f,6.f,6.f},white);
                }
                break;
            }
        }
    }


public:
    // HOST capture hook (--save-icon-shot PATH): PNGs of the presented frames 10 and 60 frames after each save icon appears
    // (PATH-1.png, PATH-2.png, ...), in a scene or on the loading screen. Process-wide, so it follows the icon across reloads.
    static std::filesystem::path& save_icon_shot(){static std::filesystem::path p;return p;}
private:
    void save_icon_shot_frame(DebugViewer& viewer){
        static std::uint64_t serial=assets::save_icon::last_request().serial;static int age=-1,taken=0;
        if(save_icon_shot().empty()||!save_indicator_)return;
        if(const auto r=assets::save_icon::last_request();r.serial!=serial){serial=r.serial;age=0;}
        if(age>=0&&++age>60)age=-1;
        if((age==10||age==60)&&save_indicator_->visible()){
            auto path=save_icon_shot();path.replace_filename(path.stem().string()+"-"+std::to_string(++taken)+".png");
            viewer.request_screenshot(path);
            std::cout<<"SAVE_ICON_SHOT "<<(save_indicator_->central()?"central":"corner")<<" -> "<<path.string()<<'\n';
        }
    }
    std::unique_ptr<assets::TrickDisplayScreen> trick_display;
    std::unique_ptr<assets::HudCentralScreen> hud_central;
    std::unique_ptr<assets::ChyronScreen> chyron; // ==== music ==== main/chyron: the now-playing popup
    std::unique_ptr<assets::KilledItScreen> killed_it_;
    std::unique_ptr<assets::KilledItScreen> owned_it_; // ==== career story ==== OwnedItHUD (screens/challenge/ownthespot)
    std::unique_ptr<assets::KilledItScreen> photo_treatment_; // ==== career story ==== PhotoTreatment (hudComponents/phototreatment)
    std::unique_ptr<assets::KilledItScreen> map_tutorial_;    // ==== career story ==== FMV_tutorial_map (tutorial_videos/map_tutorial)
    bool map_tutorial_on_=false;double map_tutorial_seconds_=0.;
    std::unique_ptr<assets::HudTutorialScreen> hud_tutorial_;
    std::unique_ptr<assets::HudObjectiveScreen> hud_objective;
    std::unique_ptr<assets::HudDistanceScreen> hud_distance;
    assets::FreeSkateOptionsModel freeskate_model;
    std::unique_ptr<assets::FreeSkateOptionsScreen> freeskate_options;
    std::vector<std::unique_ptr<assets::RetailScreen>> submenus_;
    std::unique_ptr<assets::CreditsScreen> credits_;
    std::unique_ptr<assets::VideoCalibrationScreen> calibration_;
    std::unique_ptr<assets::ParkSetupScreen> park_setup_;
    std::size_t park_setup_logged_=0; // the record count whose template pictures were last logged
    std::unique_ptr<assets::PartyPlaySetupScreen> party_setup_; // ==== Party Play setup ==== the page after the map pick
    std::unique_ptr<assets::TextEntryPopup> party_entry_;        // ==== Party Play setup ==== a player's name (Better Party Play)
    bool party_listed_=false;                                    // ==== Party Play setup ==== the map's model holds the Party Play listings
    std::string party_map_row_;                                 // ==== Party Play setup ==== the last pick's row
    int party_game_filter_=0;std::vector<int> party_filter_games_{0}; // ==== game filter ==== the Party Play map's Game row (fill_party_map)
    int party_random_event_=-1;std::set<std::string> party_random_off_; // ==== Party Play random ==== the popup's type and the kinds / games switched off
    RandomPicker random_picker_; // ==== Custom Selection ====
    std::vector<RandomPlace> online_random_places_;std::set<std::string> online_random_off_; // ==== Select Random ==== the Online Challenge Map's popup
    bool random_choices_read_=false; // ==== Select Random ==== the saved choices read into the two sets (random_choices)
    std::unique_ptr<assets::CommonBrowserScreen> my_parks_;
    std::array<assets::AptTextureBinding,8> park_thumb_bindings_{}; // My Parks thumbnails (memcard_texture)
    std::array<std::uint32_t,8> park_thumb_ids_{};
    std::size_t park_thumb_next_=0;
    std::array<assets::AptTextureBinding,8> reel_thumb_bindings_{}; // ==== skate.Reel ==== My Replays' cards (reel_texture)
    std::array<int,8> reel_thumb_ids_{};
    std::size_t reel_thumb_next_=0;
    std::unique_ptr<assets::TextEntryPopup> save_park_;
    std::unique_ptr<assets::TextEntryPopup> cheat_entry_; // ==== cheat codes ==== owned here, opened and drawn by ExtrasScreen (code_popup)
    std::unique_ptr<assets::TextEntryPopup> settings_entry_; // ==== text entry ==== owned here, opened and drawn by OptionsScreen (text_popup)
    int teammate_index_=1;bool teammate_named_=false,teammate_row_ran_=false;std::optional<std::string> teammate_name_; // ==== career story ==== the New Teammate screen's typed name
    std::unique_ptr<assets::TextEntryPopup> name_entry_;  // ==== text entry ==== the team / teammate name, TeamManagementScreen::name_popup
    std::unique_ptr<assets::TextEntryPopup> search_entry_; // ==== menu search ==== the words of a list's search (open_search)
    bool search_is_preset_=false; // ==== Custom Selection ==== it names a preset (open_preset_name)
    bool search_is_pack_=false;std::set<std::string> pack_off_; // ==== challenge maker ==== it names a pack (open_pack_name); the ones left out
    RandomPresets party_presets_,online_presets_; // ==== Custom Selection ==== the two popups' saved presets
    bool search_is_code_=false;                            // ==== lobby codes ==== it takes a lobby code (open_lobby_code)
    std::function<bool(const std::string&)> take_name_;    // ==== default name ==== it takes the online name (open_online_name)
    assets::MenuSearch* search_target_=nullptr;            // the screen it was opened over
    ChatBox chat_;  // ==== chat box ==== the online chat at the top left (open_chat)
    std::unique_ptr<assets::TextEntryPopup> replay_name_entry_; // ==== replay names ==== Name Replay (EditorScreen::name_popup)
    std::unique_ptr<assets::TextEntryPopup> demo_name_entry_; // ==== demo names ==== Rename Demo over the running game (open_demo_name)
    std::unique_ptr<assets::ChoicePopup> park_popup_;     // ==== skate.Park ==== the TU3 option popups of the park flows
    std::unique_ptr<assets::ChoicePopup> end_popup_;      // ==== Party Play ==== 0xD5 / 0xD9 over the end options (open_end_popup)
    std::optional<bool> end_popup_answer_;
    std::unique_ptr<assets::ObjectQuickMenuScreen> quick_menu_; // ==== skate.Park editor ==== FE state 54 (objectdropper/objectquickmenu)
    bool catalog_is_park_=false;                          // the dropper catalogue holds the park worlds' (terrain + DMO) items
    bool lt_down=false,rt_down=false;                     // the triggers as the editor last saw them (LT 10 / 54, RT 7 / 51)
    std::vector<std::function<void()>> deferred_;         // run at the next frame (a popup chained from another popup's choice)
    int park_popups_queued_=0;                            // show_park_popup calls whose popup has not opened yet (open_object_dropper waits)
    double park_popup_wait_ms_=-1.0;                      // PopupWait::after_ms left while the popup is shown
    std::function<void()> park_popup_elapsed_;            // PopupWait::elapsed (cleared when the popup is chosen / cancelled)
    std::unique_ptr<assets::ImportSkaterScreen> import_skater_;
    assets::TeammateUnlockModel teammate_model_;        // ==== career story ==== the New Teammate screen's model (reopened after the presets)
    std::optional<int> teammate_preset_;bool teammate_presets_=false;
    std::optional<std::uint32_t> portrait_slot_;
    std::optional<std::uint32_t> album_art_slot_; // ==== Media Controls mod ==== (album_art_slot())
    bool cutscene_=false;float screen_fade_=0.f;bool screen_fade_white_=false;
    std::unique_ptr<BootScreen> boot_legal_,boot_press_;bool boot_black_=false; // ==== startup sequence ====
    std::unique_ptr<BootScreen> boot_language_;std::unique_ptr<assets::ChoicePopup> boot_warning_,boot_scan_;std::unique_ptr<BootWheel> boot_wheel_;bool boot_wheel_on_=false;
    std::optional<std::uint32_t> movie_slot_;bool movie_overlay_=false;float movie_aspect_=16.f/9.f,movie_screen_aspect_=16.f/9.f;
    std::optional<std::uint32_t> photo_backdrop_slot_; // ==== skater photo ==== the photo's background (kPortraitWidth x kPortraitHeight)
    std::unique_ptr<assets::ObjectDropperScreen> object_dropper_;
    std::unique_ptr<assets::CreateSkaterScreen> create_skater_;
    std::unique_ptr<assets::ConfirmPopup> cas_popup_;
    assets::TeamManagementScreen* team_=nullptr;
    assets::TrickGuideScreen* trick_guide_=nullptr;bool trick_guide_was_open_=false,keep_crossbar_=false; // ==== trick guide ====
    assets::PlayerListScreen* player_list_=nullptr; // ==== online ==== the online modes' Player List screen
    bool cas_enter_request_=false,cas_exit_request_=false;
    // ==== skater setups ==== Edit Skaters > Swap Skater (take_swap_enter, open_swap_skater_over_set)
    bool swap_enter_request_=false;
    assets::SpawnSkaterModel swap_model_;
    std::unique_ptr<assets::SwapSkaterScreen> swap_skater_;
    std::unique_ptr<assets::ChoicePopup> swap_popup_;
    std::unique_ptr<assets::TextEntryPopup> swap_name_;
    std::filesystem::path cas_thumb_dir_;
    std::shared_ptr<const assets::BigArchive> cas_fe_big_; // the retail big/fedynamic.big (part thumbnails)
    std::array<assets::AptTextureBinding,40> cas_thumb_bindings_{};
    std::array<std::string,40> cas_thumb_names_;
    std::array<assets::AptTextureBinding,96> cas_swatch_bindings_{};
    std::array<std::uint32_t,96> cas_swatch_colour_{};
    std::array<std::uint64_t,96> cas_swatch_used_{};
    bool swatch_pool_ready_=false;
    // The swatch pool (RetailScreen::solid_texture): 96 reserved 4x4 UI textures, shared by Create-A-Skater's colour rows, the
    // park editor's Properties box and its quick menu's Color grid (up to 64 colours on screen at once: a slot showing a colour
    // must not be refilled while that colour is still drawn). Reserved once while the menu's textures are being collected
    // (before their upload).
    void ensure_swatch_pool(){
        if(std::exchange(swatch_pool_ready_,true))return;
        for(std::size_t k=0;k<cas_swatch_bindings_.size();++k){
            cas_swatch_bindings_[k]={static_cast<std::uint32_t>(pause_textures.size()),4,4};
            assets::SkateTexture blank;blank.name="cas_swatch_"+std::to_string(k);blank.width=blank.height=4;blank.rgba.assign(64,0);
            pause_textures.push_back(std::move(blank));
        }
    }
    // A slot holding `rgba` (0xRRGGBBAA): the one already showing it, else the least recently used one, refilled.
    const assets::AptTextureBinding* swatch_texture(std::uint32_t rgba){
        if(!swatch_pool_ready_)return nullptr;
        std::size_t pick=0;
        for(std::size_t k=0;k<cas_swatch_colour_.size();++k){
            if(cas_swatch_used_[k]&&cas_swatch_colour_[k]==rgba){cas_swatch_used_[k]=++cas_thumb_clock_;return &cas_swatch_bindings_[k];}
            if(cas_swatch_used_[k]<cas_swatch_used_[pick])pick=k;
        }
        cas_swatch_colour_[pick]=rgba;cas_swatch_used_[pick]=++cas_thumb_clock_;
        assets::SkateTexture t;t.width=t.height=4;t.rgba.resize(64);
        for(std::size_t i=0;i<16;++i){t.rgba[i*4]=static_cast<std::uint8_t>(rgba>>24);t.rgba[i*4+1]=static_cast<std::uint8_t>(rgba>>16);t.rgba[i*4+2]=static_cast<std::uint8_t>(rgba>>8);t.rgba[i*4+3]=static_cast<std::uint8_t>(rgba);}
        cas_thumb_uploads_.emplace_back(cas_swatch_bindings_[pick].slot,std::move(t));
        return &cas_swatch_bindings_[pick];
    }
    std::array<std::uint64_t,40> cas_thumb_used_{};
    std::uint64_t cas_thumb_clock_=0;
    std::vector<std::pair<std::uint32_t,assets::SkateTexture>> cas_thumb_uploads_;
    std::unordered_set<std::string> cas_thumb_failed_; // pictures that threw: logged once, not read again
    // the least recently used slot of a pool takes a new image (same size as the pool's probe)
    template<std::size_t N> const assets::AptTextureBinding* cas_pooled_image(const std::filesystem::path& dir,std::array<assets::AptTextureBinding,N>& slots,
                                                                             std::array<std::string,N>& names,std::array<std::uint64_t,N>& used,std::string_view name){
        std::string key(name);
        if(assets::is_local_cas_graphic(name))key+='\t'+assets::local_cas_graphic_revision(name);
        else for(auto& c:key)c=c=='\\'?'/':static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        std::size_t pick=0;
        for(std::size_t k=0;k<N;++k){
            if(names[k]==key){used[k]=++cas_thumb_clock_;return &slots[k];}
            if(used[k]<used[pick])pick=k;
        }
        if(slots[pick].width==0||cas_thumb_failed_.contains(key))return nullptr;
        // (user 2026-12-17: a damaged DLC pack's thumbnail closed the game from the Hoodies list) a bad picture leaves its slot empty
        std::optional<assets::SkateTexture> decoded;
        try{decoded=cas_pool_texture(dir,key,slots[pick]);}
        catch(const std::exception& e){std::cerr<<"CAS thumbnail "<<key<<" unreadable: "<<e.what()<<'\n';cas_thumb_failed_.insert(key);return nullptr;}
        if(!decoded)return nullptr;
        names[pick]=key;used[pick]=++cas_thumb_clock_;
        cas_thumb_uploads_.emplace_back(slots[pick].slot,std::move(*decoded));
        return &slots[pick];
    }
    // ==== skate.Park ==== New Park's picture (FE state 58): ParkSetup_GetSelectedThumbnail 825B4638 answers
    // "fe\source\images\skatepark\" + the selected template's Hash_6327D79EE89200D8 (825D2CC0), and the movie's image_renderer hands
    // that to Game.ImageRenderer_Load 825A5D08 -> FEImageRenderer::AddTexture 825E1B50 -> FETextureData::Load 825E37F0, which loads
    // "data\" + name + ".rx2" through the game's asset manager (assman::FilenameToAssetID + cAssetLoader::LoadAsset): the file comes
    // from whichever mounted archive holds it. The base templates' pictures are in big/fedynamic.big; a DLC lot's are in its pack's
    // .big (dlcbig:, Sk8::DLC::Manager::EnumerateContent 0x825810B0), e.g. play_00000000.big screen_zen_park{,_empty}.rx2 (Zen Plaza)
    // and creator_00000000.big screen_backlot_park* / screen_dtnight_park*. Read here at run time from those retail archives, the
    // base game first, then the packs in path order (the first archive holding a name wins, as CasSources does), every picture of
    // the folder when the screen is built (HOST: the UI texture table is uploaded once per scene, so none is loaded on selection).
    // Keys are lower case; the lookup lower-cases a name it does not find as given (an Xbox file name has no case).
    void load_park_setup_pictures(const std::optional<std::filesystem::path>& game_big_dir){
        static constexpr std::string_view folder="data/fe/source/images/skatepark/";
        std::vector<std::filesystem::path> archives;
        if(const auto base=assets::find_cas_game_file("big/fedynamic.big",game_big_dir?*game_big_dir:std::filesystem::path{});!base.empty())archives.push_back(base);
        else std::cerr<<"PARK_SETUP pictures: the game's big/fedynamic.big was not found\n";
        try{for(const auto& big:assets::find_dlc_bigs())archives.push_back(big);}catch(const std::exception&){}
        for(const auto& path:archives)try{
            const assets::BigArchive archive(path);
            std::size_t loaded=0;
            for(const auto& e:archive.entries()){
                std::string p=e.path;for(auto& c:p)c=c=='\\'?'/':static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if(!p.starts_with(folder)||!p.ends_with(".rx2"))continue;
                const auto stem=p.substr(folder.size(),p.size()-folder.size()-4);
                if(stem.empty()||stem.find('/')!=std::string::npos)continue;
                const auto key="fe\\source\\images\\skatepark\\"+stem;
                if(fe_images.contains(key))continue; // an earlier archive has it
                const auto bytes=archive.read(e);
                const auto rx2=assets::parse_rx2(bytes,p);
                auto decoded=assets::decode_rx2_ui_textures(bytes,p);
                if(decoded.empty()||rx2.textures.empty())continue;
                fe_images[key]={static_cast<std::uint32_t>(pause_textures.size()),rx2.textures.front().width,rx2.textures.front().height};
                pause_textures.push_back(std::move(decoded.front()));
                ++loaded;
            }
            if(loaded)std::cout<<"PARK_SETUP pictures: "<<loaded<<" from "<<path.string()<<" "<<folder<<'\n';
        }catch(const std::exception& e){std::cerr<<"PARK_SETUP pictures of "<<path.string()<<" unavailable: "<<e.what()<<'\n';}
    }
    // The retail big/fedynamic.big the part thumbnails are read from: the game's data folder as the CAS finds it
    // (assets::find_cas_game_file: --game-data, the createacharacter.big's folder, the playtest's game data, ...). Throws when none.
    static std::shared_ptr<const assets::BigArchive> open_cas_fe_big(const std::optional<std::filesystem::path>& game_big_dir){
        const auto path=assets::find_cas_game_file("big/fedynamic.big",game_big_dir?*game_big_dir:std::filesystem::path{});
        if(path.empty())throw std::runtime_error("the game's big/fedynamic.big was not found");
        return std::make_shared<const assets::BigArchive>(path);
    }
    // An image of the pool: the part thumbnails from the retail fedynamic.big's data/fe/cas, and a part thumbnail the base game lacks
    // from the DLC packs' data/fe/cas (==== DLC ==== TU3 loads "fe\cas\..." through every mounted device, the DLC bigs included);
    // the sponsor logos the same way from data/fe/source/images/sponsor_logos (==== retail direct ====).
    bool cas_image_bytes(const std::filesystem::path& dir,const std::string& key,std::vector<std::uint8_t>& bytes){
        const char* folder=dir==cas_thumb_dir_?"data/fe/cas/":dir==cas_logo_dir_?"data/fe/source/images/sponsor_logos/":nullptr;
        if(!folder){try{bytes=read(dir/(key+".rx2"));return true;}catch(const std::exception&){}return false;}
        const std::string entry=folder+key+".rx2";
        if(cas_fe_big_)try{if(const auto* e=cas_fe_big_->find(entry)){bytes=cas_fe_big_->read(*e);return true;}}catch(const std::exception&){}
        const auto& sources=cas_session().sources;
        if(!sources)return false;
        try{if(auto dlc=sources->read_dlc(entry)){bytes=std::move(*dlc);return true;}}catch(const std::exception&){}
        return false;
    }
    const assets::AptTextureBinding* cas_thumbnail(std::string_view name){return cas_pooled_image(cas_thumb_dir_,cas_thumb_bindings_,cas_thumb_names_,cas_thumb_used_,name);}
    std::optional<assets::SkateTexture> cas_pool_texture(const std::filesystem::path& dir,const std::string& key,
                                                        const assets::AptTextureBinding& slot){
        const auto reference=std::string_view(key).substr(0,key.find('\t'));
        if(dir==cas_thumb_dir_&&assets::is_local_cas_graphic(reference))return assets::load_local_cas_graphic(reference,slot.width,slot.height);
        if(dir==cas_thumb_dir_&&assets::is_custom_cosmetic_thumbnail(reference))return assets::load_custom_cosmetic_thumbnail(reference,slot.width,slot.height);
        // ==== foreign cosmetics ==== an item of Skate 2 / Skate 1: Skate 2's own picture, else the item's diffuse map fitted into the slot
        if(dir==cas_thumb_dir_&&assets::is_foreign_thumbnail(reference))return assets::load_foreign_cosmetic_thumbnail(reference,slot.width,slot.height);
        std::vector<std::uint8_t> bytes;
        if(!cas_image_bytes(dir,key,bytes))return std::nullopt;
        auto decoded=assets::decode_rx2_ui_textures(bytes,key);
        if(decoded.empty()||decoded.front().width!=slot.width||decoded.front().height!=slot.height)return std::nullopt;
        return std::move(decoded.front());
    }
    template<std::size_t N> void cas_repool(const std::filesystem::path& dir,const std::array<assets::AptTextureBinding,N>& slots,std::array<std::string,N>& names){
        for(std::size_t k=0;k<N;++k){
            if(names[k].empty())continue;
            try{if(auto decoded=cas_pool_texture(dir,names[k],slots[k])){cas_thumb_uploads_.emplace_back(slots[k].slot,std::move(*decoded));continue;}}
            catch(const std::exception&){}
            names[k].clear();
        }
    }
    // ==== challenge map panel ==== the location photos (CIC.GetImage -> image_renderer LoadRX2Texture -> Game.ImageRenderer_Load
    // -> FEImageRenderer::AddTexture 825E1B50 -> FETextureData::Load 825E37F0: Snprintf("%s%s%s", "data\\", name, ".rx2"), '/' ->
    // '\\', loaded by asset id from the mounted archives). Read at run time from the retail big/fedynamic.big
    // (data/fe/source/images/locations/*.rx2), then the DLC packs (their own DLC_location_* photos); decoded into a few UI slots
    // reserved per image size by prepare_map_images (UI slots have a fixed size), least recently used first.
    struct MapPhotoSlot{assets::AptTextureBinding binding;std::string name;std::uint64_t used=0;};
    mutable std::vector<MapPhotoSlot> map_photo_slots_; // upload() (const) blanks them
    bool map_photos_prepared_=false;
    std::optional<std::filesystem::path> map_game_big_dir_;
    std::shared_ptr<const assets::BigArchive> map_fe_big_;                 // big/fedynamic.big
    std::optional<std::vector<std::shared_ptr<const assets::BigArchive>>> map_dlc_bigs_; // opened on first DLC lookup
    // db.big with the DLC packs' vaults (the DLC fe_locations records live there), else db.big alone.
    const assets::AttribDatabase* map_database(){
        if(park_db)return park_db;
        if(map_game_big_dir_)if(const auto* merged=park_session::database(map_game_big_dir_))return merged;
        return sound_db.get();
    }
    static std::string map_photo_key(std::string_view name){
        std::string key(name);for(auto& c:key)c=c=='\\'?'/':static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return key;
    }
    // ==== location photos ==== "fe/skate2/<image>": a photo of Skate 2's own front end, data/fe/source/images/locations/<image>.rx2
    // of its fe/locations.big, else of its DLC packs; the small one (<image>_sm) where only that ships (5 of the base game's)
    static constexpr std::string_view kSkate2PhotoPrefix="fe/skate2/";
    // "fe/ce/<name>": a generated location photo in the exe (location_photo_name), 512 x 256 as the retail photos (user: "do it at
    // skate 3s res"): a 16:9 shot squeezed, which the details panel's 16:9 photo box stretches back
    static constexpr std::string_view kOwnPhotoPrefix="fe/ce/";
    static constexpr std::uint32_t kOwnPhotoWidth=512,kOwnPhotoHeight=256;
    static std::string own_photo_resource(std::string_view key){return "LP_"+std::string(key.substr(kOwnPhotoPrefix.size()));}
    std::optional<std::vector<std::shared_ptr<const assets::BigArchive>>> map_skate2_bigs_; // opened on first Skate 2 lookup
    bool skate2_photo_bytes(std::string_view key,std::vector<std::uint8_t>& bytes){
        if(!map_skate2_bigs_){
            map_skate2_bigs_.emplace();
            std::vector<std::filesystem::path> bigs;
            try{if(const auto data=assets::find_skate2_data())bigs.push_back(*data/"fe"/"locations.big");for(const auto& pack:assets::skate2_dlc_packs())bigs.push_back(pack);}catch(const std::exception&){}
            for(const auto& big:bigs)try{map_skate2_bigs_->push_back(std::make_shared<const assets::BigArchive>(big));}catch(const std::exception& e){std::cout<<"MAP_PHOTO Skate 2 archive unreadable "<<big.string()<<": "<<e.what()<<'\n';}
        }
        const std::string image(key.substr(kSkate2PhotoPrefix.size()));
        for(const char* suffix:{"","_sm"})for(const auto& big:*map_skate2_bigs_)
            try{if(const auto* e=big->find("data/fe/source/images/locations/"+image+suffix+".rx2")){bytes=big->read(*e);return true;}}catch(const std::exception&){}
        return false;
    }
    bool map_photo_bytes(std::string_view name,std::vector<std::uint8_t>& bytes){
        if(const auto key=map_photo_key(name);key.starts_with(kSkate2PhotoPrefix))return skate2_photo_bytes(key,bytes);
        const auto path="data/"+map_photo_key(name)+".rx2";
        try{
            if(!map_fe_big_)map_fe_big_=open_cas_fe_big(map_game_big_dir_);
            if(const auto* e=map_fe_big_->find(path)){bytes=map_fe_big_->read(*e);return true;}
        }catch(const std::exception& e){std::cerr<<"MAP_PHOTO fedynamic.big unavailable: "<<e.what()<<'\n';}
        if(!map_dlc_bigs_){
            map_dlc_bigs_.emplace();
            try{for(const auto& big:assets::find_dlc_bigs())try{map_dlc_bigs_->push_back(std::make_shared<const assets::BigArchive>(big));}catch(const std::exception&){}}
            catch(const std::exception&){}
        }
        for(const auto& big:*map_dlc_bigs_)try{if(const auto* e=big->find(path)){bytes=big->read(*e);return true;}}catch(const std::exception&){}
        return false;
    }
    // ==== skate 1 world ==== "fe/skate1/<photo>": a location photo of Skate 1's own front end, read in place from the Skate 1
    // disc image (assets::read_skate1_photo: source/images/locations/<photo>.rx2 + .geo of fe/screens.big). nullopt when missing.
    static constexpr std::string_view kSkate1PhotoPrefix="fe/skate1/";
    static std::optional<assets::SkateTexture> skate1_map_photo(std::string_view key){
        if(!key.starts_with(kSkate1PhotoPrefix))return std::nullopt;
        try{if(const auto data=assets::find_skate1_data())return assets::read_skate1_photo(*data,key.substr(kSkate1PhotoPrefix.size()));}
        catch(const std::exception& e){std::cout<<"MAP_PHOTO Skate 1 photo unreadable "<<key<<": "<<e.what()<<'\n';}
        return std::nullopt;
    }
    const assets::AptTextureBinding* map_photo(std::string_view name){
        if(map_photo_slots_.empty()||!(name.starts_with("fe\\")||name.starts_with("fe/")))return nullptr;
        const auto key=map_photo_key(name);
        for(auto& s:map_photo_slots_)if(s.name==key){s.used=++cas_thumb_clock_;return &s.binding;}
        std::vector<assets::SkateTexture> decoded;
        if(key.starts_with(kSkate1PhotoPrefix)){ // ==== skate 1 world ==== a Skate 1 location photo (its pieces joined)
            auto photo=skate1_map_photo(key);
            if(!photo){std::cout<<"MAP_PHOTO not found in Skate 1's fe/screens.big: "<<key<<'\n';return nullptr;}
            decoded.push_back(std::move(*photo));
        }else if(key.starts_with(kOwnPhotoPrefix)){ // ==== location photos ==== a generated one in the exe
            auto photo=assets::decode_image_resource(own_photo_resource(key),kOwnPhotoWidth,kOwnPhotoHeight);
            if(!photo){std::cout<<"MAP_PHOTO not built into the game: "<<key<<'\n';return nullptr;}
            decoded.push_back(std::move(*photo));
        }else{
            std::vector<std::uint8_t> bytes;
            if(!map_photo_bytes(name,bytes)){std::cout<<"MAP_PHOTO not found: data/"<<key<<".rx2\n";return nullptr;}
            try{decoded=assets::decode_rx2_ui_textures(bytes,key);}catch(const std::exception& e){std::cout<<"MAP_PHOTO undecodable "<<key<<": "<<e.what()<<'\n';return nullptr;}
        }
        if(decoded.empty())return nullptr;
        MapPhotoSlot* pick=nullptr;
        for(auto& s:map_photo_slots_)if(s.binding.width==decoded.front().width&&s.binding.height==decoded.front().height&&(!pick||s.used<pick->used))pick=&s;
        if(!pick){std::cout<<"MAP_PHOTO no slot of "<<decoded.front().width<<'x'<<decoded.front().height<<" for "<<key<<'\n';return nullptr;}
        pick->name=key;pick->used=++cas_thumb_clock_;
        cas_thumb_uploads_.emplace_back(pick->binding.slot,std::move(decoded.front()));
        std::cout<<"MAP_PHOTO "<<key<<" -> slot "<<pick->binding.slot<<'\n';
        return &pick->binding;
    }
public:
    // ==== location photos ==== a Locations row with no photo in any game's files has a generated one (the user, 2026-12-16:
    // "generate a photo for every teleport location on skate 1/2/3 and it's dlcs if it doesn't have one"; "dont do the parks": not the
    // skate.Park worlds' rows):
    // assets/art/location_photos/<name>.jpg (tools/render_location_photos.py), in the exe as RCDATA "LP_<name>", <name> =
    // location_photo_name(row id); CIC.GetImage names it "fe\ce\<name>", before the row's own (challenge_map location_image).
    static std::string location_photo_name(std::string_view id){
        std::string out;
        for(const char c:id.starts_with("fe:")?id.substr(3):id)out+=std::isalnum(static_cast<unsigned char>(c))?static_cast<char>(std::tolower(static_cast<unsigned char>(c))):'_';
        return out;
    }
    // Whether a CIC.GetImage name has a picture to show (the SKATE3_LOCATION_PHOTOS hook photographs the rows without one).
    bool map_photo_exists(std::string_view name){
        if(fe_images.find(name)!=fe_images.end())return true;
        const auto key=map_photo_key(name);
        if(key.starts_with(kSkate1PhotoPrefix))return skate1_map_photo(key).has_value();
        if(key.starts_with(kOwnPhotoPrefix))return assets::has_image_resource(own_photo_resource(key));
        std::vector<std::uint8_t> bytes;return map_photo_bytes(name,bytes);
    }
    // ==== challenge map panel ==== reserves the photo slots before the UI textures are uploaded: the images the map's rows name
    // (CIC.GetImage), read once for their sizes, two slots per size (the shown photo and the one being replaced). Run once per host.
    void prepare_map_images(){
        if(map_photos_prepared_||!challenge_map)return;
        map_photos_prepared_=true;
        std::set<std::string> names;
        const std::function<void(const std::vector<assets::ChallengeMapModel::Item>&)> walk=[&](const auto& items){
            for(const auto& item:items){
                auto name=challenge_map->location_image?challenge_map->location_image(item.mission_id):std::string{}; // (as refresh_cic)
                if(name.empty())name=item.image;
                if(!name.empty())names.insert(map_photo_key(name));
                walk(item.children);
            }
        };
        for(const auto& listing:challenge_map_model.listings)walk(listing.items);
        walk(challenge_map_model.items);
        std::map<std::pair<std::uint32_t,std::uint32_t>,int> sizes;std::size_t found=0;
        for(const auto& name:names){
            if(name.starts_with(kSkate1PhotoPrefix)){ // ==== skate 1 world ==== its joined size
                if(const auto photo=skate1_map_photo(name)){++sizes[{photo->width,photo->height}];++found;}
                else std::cout<<"MAP_PHOTO not found in Skate 1's fe/screens.big: "<<name<<'\n';
                continue;}
            if(name.starts_with(kOwnPhotoPrefix)){++sizes[{kOwnPhotoWidth,kOwnPhotoHeight}];++found;continue;} // ==== location photos ====
            std::vector<std::uint8_t> bytes;
            if(!map_photo_bytes(name,bytes)){std::cout<<"MAP_PHOTO not found: data/"<<name<<".rx2\n";continue;}
            try{const auto rx2=assets::parse_rx2(bytes,name);if(!rx2.textures.empty()){++sizes[{rx2.textures.front().width,rx2.textures.front().height}];++found;}}
            catch(const std::exception& e){std::cout<<"MAP_PHOTO unreadable "<<name<<": "<<e.what()<<'\n';}
        }
        // ==== career story ==== the reward screens' icons (progression_rewards Icon: "fe\\source\\images\\unlocks\\<name>", read
        // on demand like the photos): every icon the reward records name is read once for its size, two slots per size.
        std::size_t icons=0;
        if(const auto* db=map_database()){
            std::set<std::string> icon_names;
            const auto reward_class=assets::attrib_hash64("progression_rewards");
            for(const auto& c:db->collections())if(c.class_key==reward_class)
                if(const auto r=db->resolve_field(c,"Icon");r&&r->value&&!r->value->array&&r->value->is_text()){
                    const auto name=r->value->text();
                    if(name.starts_with("fe\\")||name.starts_with("fe/"))icon_names.insert(map_photo_key(name));}
            std::map<std::pair<std::uint32_t,std::uint32_t>,int> icon_sizes;
            for(const auto& name:icon_names){
                if(names.contains(name))continue;
                std::vector<std::uint8_t> bytes;
                if(!map_photo_bytes(name,bytes))continue;
                try{const auto rx2=assets::parse_rx2(bytes,name);if(!rx2.textures.empty()){++icon_sizes[{rx2.textures.front().width,rx2.textures.front().height}];++icons;}}
                catch(const std::exception&){}
            }
            for(const auto& [size,count]:icon_sizes)sizes[size]=std::max(sizes[size],std::min(count,2));
            std::cout<<"REWARD_ICONS "<<icons<<" of "<<icon_names.size()<<" reward icons in the retail archives, "<<icon_sizes.size()<<" size(s)\n";
        }
        for(const auto& [size,count]:sizes)for(int k=0;k<std::min(count,2);++k){
            assets::SkateTexture blank;blank.width=size.first;blank.height=size.second;blank.name="map_photo_"+std::to_string(map_photo_slots_.size());
            blank.rgba.assign(std::size_t(size.first)*size.second*4,0);
            map_photo_slots_.push_back({{static_cast<std::uint32_t>(pause_textures.size()),size.first,size.second},{},0});
            pause_textures.push_back(std::move(blank));
        }
        std::cout<<"MAP_PHOTO "<<found<<" of "<<names.size()<<" row images in the retail archives, "<<map_photo_slots_.size()<<" slots\n";
    }
    // ==== Create-A-Skater ==== a host carried into another scene (a rebuilt skater, the set's reloads): the new scene's UI
    // slots hold their placeholders again while the open screen keeps its slot bindings, so the pooled thumbnails, sponsor
    // logos and colour swatches are put back into the same slots.
    void reupload_cas_images(){
        for(auto& s:map_photo_slots_)s.name.clear(); // ==== challenge map panel ==== reloaded on the next request
        cas_repool(cas_thumb_dir_,cas_thumb_bindings_,cas_thumb_names_);
        cas_repool(cas_logo_dir_,cas_logo_bindings_,cas_logo_names_);
        for(std::size_t k=0;k<cas_swatch_colour_.size();++k){
            if(!cas_swatch_used_[k])continue;
            const auto rgba=cas_swatch_colour_[k];assets::SkateTexture t;t.width=t.height=4;t.rgba.resize(64);
            for(std::size_t i=0;i<16;++i){t.rgba[i*4]=static_cast<std::uint8_t>(rgba>>24);t.rgba[i*4+1]=static_cast<std::uint8_t>(rgba>>16);t.rgba[i*4+2]=static_cast<std::uint8_t>(rgba>>8);t.rgba[i*4+3]=static_cast<std::uint8_t>(rgba);}
            cas_thumb_uploads_.emplace_back(cas_swatch_bindings_[k].slot,std::move(t));
        }
    }
private:
    std::filesystem::path cas_logo_dir_; // GetSponsorLogoFileName "fe\source\images\sponsor_logos\<brand>": one shown at a time
    std::array<assets::AptTextureBinding,2> cas_logo_bindings_{};
    std::array<std::string,2> cas_logo_names_;
    std::array<std::uint64_t,2> cas_logo_used_{};
    assets::ParkEditModel park_edit_;
    bool dropper_was_open_=false;
    std::vector<std::pair<std::string,std::string>> retail_logos_; // ==== career story ==== (logo name, asset id text) read from the game
    replay::EditorHost replay_editor_; // ==== replay ==== the recording, the editor's screens and its frames (replay/editor)
    bool render_over_editor_=false; // ==== demo render ==== the Render Video settings are open over the editor
    std::optional<ParkRequest> park_request_;
    std::optional<assets::PartyPlaySetupScreen::Location> party_play_request_;
    std::vector<std::string> party_play_recipes_;
    bool party_better_=false;                                            // ==== Better Party Play ==== the built-in mod is on
    int party_play_physics_=-1,party_play_round_=0,party_play_cutscenes_=-1; // the request's choices
    std::unique_ptr<assets::PartyPlayStartScreen> party_start_; // ==== Party Play ==== ready screen
    std::array<float,2> party_fade_{}; bool party_blur_=false,party_nis_=false; // ==== Party Play ==== set_party_fade; the ready screen holds the dark FE blur
    void party_black(float alpha){ // one full-screen black quad (untextured UI vertices, as LoadingScreen::render_black_transition)
        if(alpha<=0.f)return;
        pause_batches.push_back({static_cast<std::uint32_t>(pause_vertices.size()),6,false});
        for(const auto xy:std::array<std::array<float,2>,6>{{{-1,-1},{1,-1},{1,1},{-1,-1},{1,1},{-1,1}}}){
            render::UiVertex v;v.position[0]=xy[0];v.position[1]=xy[1];v.colour[0]=v.colour[1]=v.colour[2]=0.f;v.colour[3]=alpha;v.texture=0xffffffffu;pause_vertices.push_back(v);}
    }
    std::unique_ptr<assets::ThrowdownResultsScreen> throwdown_results_; // ==== Party Play ==== versus results
    std::unique_ptr<assets::ManualMeterHud> manual_meter_;
    std::unique_ptr<assets::EndChallengeScreen> end_challenge_,end_failed_; // ==== missions ==== won / lost
    std::unique_ptr<assets::EndChallengeScreen> end_table_;                  // ==== career story ==== the standings table (screen 33)
    std::unique_ptr<assets::EndChallengeScreen> end_throwdown_;              // ==== career story ==== the 1-Up result (screen 24)
    std::unique_ptr<assets::EndChallengeScreen> end_photo_;                  // ==== career story ==== the photo picker (screen 89)
    std::unique_ptr<assets::EndChallengeScreen> end_magazine_;               // ==== career story ==== the magazine page (screen 115)
    std::vector<assets::EndMissionOption> photo_slots_;bool photo_won_=true; // the picker's options, for the page after it
    int magazine_state_=-1;bool magazine_wait_=false,magazine_capture_=false;
    std::optional<std::uint32_t> career_photo_slot_;
    std::unique_ptr<assets::EndChallengeScreen> end_teams_;                  // ==== career story ==== the team result (screen 35)
    std::unique_ptr<assets::RewardSummaryScreen> reward_summary_; // ==== career chain ==== unlockoverlay
    std::unique_ptr<assets::MilestoneUnlockScreen> milestone_unlock_; // ==== career story ==== unlock_milestone
    std::unique_ptr<assets::TeammateUnlockScreen> teammate_unlock_;   // ==== career story ==== unlock_teammate
    std::unique_ptr<assets::HudTimerScreen> hud_timer_;
    std::unique_ptr<assets::HudTimerScreen> rec_dot_,rec_time_; // ==== demo files v2 ==== set_recording_marker
    std::string rec_dot_text_;
    // where the marker's two timers sit (the place of each text clip on the movie's 1280 x 720 stage: the top right corner; the
    // dot's clip higher, a full stop sitting on the line) and the dot's size; SKATE3_REC_MARKER_XY=dot_x,dot_y,time_x,time_y,dot_scale
    // moves them (tests)
    std::array<float,2> recording_marker_dot{1100.f,-2.f},recording_marker_time{1170.f,40.f};float recording_marker_dot_scale=300.f;
    std::unique_ptr<assets::HudCountdownScreen> hud_countdown_;
    std::unique_ptr<assets::HudSpotFoundScreen> hud_spotfound_; // ==== Party Play ==== challenge/spotfound
    std::unique_ptr<assets::HudLeaderboardScreen> hud_leaderboard_;
    std::unique_ptr<assets::HudAbdScreen> hud_abd_;              // ==== Party Play ==== hud2/hudabd
    std::unique_ptr<assets::HudThrowMesScreen> hud_throwmes_;    // ==== Party Play ==== hud2/hudthrowmes
    std::unique_ptr<assets::HudDpoScreen> hud_dpo_;              // ==== Party Play ==== hud2/dpo
    std::unique_ptr<assets::HudHomScoringScreen> hud_homscoring_; // ==== Party Play ==== hud2/homscoring
    bool trick_display_hidden_=false;                            // ==== Party Play ==== HUD2.Show('main', TrickDisplayHUD, false)
    bool replay_hud_=true,demo_playing_=false;                   // ==== demo files v2 ==== the Replay Editor's HUD row; a demo's rows play
    std::map<std::string,std::string,std::less<>> trick_gestures_; // ==== Party Play ==== trick_gesture's cache
    std::unique_ptr<assets::HudVotingScreen> hud_voting_; // ==== online ==== hud2/hudonlinevoting
    std::unique_ptr<assets::HudEventLogScreen> hud_eventlog_; // ==== online ==== hud2/hud_online_eventlog2
    std::unique_ptr<assets::LeaderboardHudScreen> contest_leaderboard_; // ==== career story ====
    std::unique_ptr<assets::DpoHudScreen> contest_dpo_; // ==== career story ====
    std::unique_ptr<assets::TrickAnalyzerHud> trick_analyzer_;
    assets::TrickAnalyzerInput analyzer_input_; // ==== trick analyzer ==== GameInputManager + 112
    bool trace_analyzer_=false;
    assets::OptionsScreen* options_=nullptr;
    assets::OptionsScreen* mods_=nullptr;
    // ==== mods list ==== render_mod_list's last layout (the mouse's hit boxes), its scroll (the first line shown), the icons' textures
    struct ModListLayout{
        bool shown=false,icons=false;int selected=-1;
        std::vector<std::pair<int,std::array<float,4>>> entries;          // entry index, box (x0, y0, x1, y1)
        std::vector<std::pair<std::string,std::array<float,4>>> buttons; // "A" / "Y" / "B" / "up" / "down", box
    };
    ModListLayout mods_layout_;
    int mods_scroll_=0;
    bool mods_scroll_by_mouse_=false; // the wheel moved the view: leave it until the cursor moves
    std::optional<std::array<float,2>> mods_mouse_at_;
    bool mods_mouse_down_=false;
    MenuMouse menu_mouse_; // ==== mouse ==== the game's own menus (menu_mouse)
    std::vector<assets::AptDrawn> host_drawn_; // ==== mouse ==== the host's own menus drawn this frame, as the movies' boxes (the settings grid)
    void note_host_drawn(std::string path,std::uint32_t frame,float x0,float y0,float x1,float y1,std::uint32_t texture=0){ // UI units -> clip
        const float w=ui_width();host_drawn_.push_back({"host",std::move(path),frame,{2.f*x0/w-1.f,y0/360.f-1.f,2.f*x1/w-1.f,y1/360.f-1.f},texture});}
    std::deque<WORD> mouse_pad_; bool mouse_pad_gap_=false; // ==== mouse ==== presses for a screen that reads the pad (take_mouse_pad)
    std::map<std::uint32_t,std::string> button_letters_; // a button picture's UI slot -> its name (menu_mouse's prompts)
    std::size_t button_letters_for_=~std::size_t{0};
    static constexpr std::uint32_t kModIconSize=176;
    std::map<std::string,assets::AptTextureBinding> mod_icon_slots_; // by ModListEntry::icon_key
    static constexpr std::uint32_t kModGrainSize=128;
    std::optional<assets::AptTextureBinding> mod_grain_; // the cards' grain (tiled)
    std::uint64_t mod_icons_revision_=~std::uint64_t{0};
    std::optional<assets::AptTextureBinding> other_panel_; // ==== Game Settings > Mods > Other ==== the card's texture (other_panel_art.hpp)
    // ==== retail arrows ==== the retail option rows' arrow bitmaps (mArrowleft / mArrowright) and their glow, for the settings grids
    std::optional<assets::AptTextureBinding> retail_arrow_left_, retail_arrow_right_, retail_arrow_glow_;
    std::unique_ptr<assets::TextEntryPopup> mods_entry_;
    std::unique_ptr<assets::TextEntryPopup> cas_hex_entry_; // ==== hex colours ==== Edit Skater's typed colour code
    assets::GameSettings settings_;
    bool trace_screens_=false,goofy_=false;
    assets::ExtrasScreen* extras_=nullptr;
    // ==== button prompts ==== each glyph name's binding in the two sets, and which one fe_images holds now
    std::map<std::string,assets::AptTextureBinding,std::less<>> xbox_buttons_,ps_buttons_;
    bool ps_style_=false;
    // The loading screen's tips draw their <B:name> buttons from this host's table (again after a screen moves in from another host).
    void bind_loading_glyphs(){if(loading_screen)loading_screen->textures=[this](std::string_view name)->const assets::AptTextureBinding*{return fe_image(name);};}
    void apply_button_style(){
        for(const auto& [key,binding]:xbox_buttons_){
            const auto ps=ps_buttons_.find(key);
            fe_images[key]=ps_style_&&ps!=ps_buttons_.end()?ps->second:binding;
        }
    }
    // An FE image by the name a movie asks for, else by that name in lower case (the archive-read pictures' keys, e.g. skatepark).
    const assets::AptTextureBinding* fe_image(std::string_view name)const{
        if(const auto i=fe_images.find(name);i!=fe_images.end())return &i->second;
        std::string lower(name);for(auto& c:lower)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        const auto i=fe_images.find(lower);return i==fe_images.end()?nullptr:&i->second;
    }
    void configure_screen(assets::RetailScreen& screen){
        screen.textures=[this](std::string_view name)->const assets::AptTextureBinding*{return fe_image(name);};
        screen.keys.codes=crossbar_tables->apt_keys;
        screen.localize=[this](std::string_view id){return crossbar_model->localize(id);};
        screen.data_dir=resolve_demo_asset("private/menu");
        screen.trace_log=trace_screens_;
        screen.regular_stance=!goofy_;
        screen.sound_sink=[this](const std::string& cue){native_sounds_.push_back(cue);}; // Audio.PlaySound -> dispatch_sound next frame
    }
    assets::PhoneListModel phone_list_model_;
    std::unique_ptr<assets::PhoneListScreen> phone_list;
    float teleport_progress=0.f;
    float noise_phase[2]{}; // SetNoiseParameters' two scroll phases (TU3 statics)
    std::uint32_t noise_seed=0x12345678u; // HOST RandomImpl stand-in
    assets::SpawnSkaterModel spawn_model;
    std::unique_ptr<assets::SpawnSkaterScreen> spawn_skater;
    assets::SpawnSkaterModel called_model_;
    std::unique_ptr<assets::SkateWithScreen> skate_with;
    std::unique_ptr<assets::ChoicePopup> skate_with_popup_;  // ==== Call Skater ==== ID_CALL_SKATER_LIMIT_REACHED
    std::vector<std::string> called_;                        // the living world's called skaters (--lw-skate-with)
    std::set<std::string> roster_initial_;                   // the native new-profile character seeds (freeplay-roster.txt)
    std::map<std::string,int> teammate_slots_;               // teammate_0N -> its CAC slot
    std::filesystem::path call_skater_marquee_path_;         // the game's marquee.big (the Free Play roster's), opened by build_call_skater_rows
    std::unique_ptr<assets::BigArchive> call_skater_marquee_; // its recipes enable the pro / IP rows
    bool keep_skate_with_highlight_=false;                   // open_skate_with_over_set keeps the row it was given
    // ==== Call Skater ==== the SkateWith list, read from the game data at run time (research/CALL_SKATER.md):
    // cSpawnableSkaterManager 82558438 builds six groups, eScreenMode_SkateWith's OnEnter 8264D958 clears group 0 (You,
    // ID_FREESKATE_YOU_HEADER) and 5 (presets), and group 2 (community skaters) without Xbox LIVE (8245A2D0); the others list
    // characters_marquee leaves of db.big, headings only for a group with rows (GetSkatersData 825B8FE8):
    //   1 ID_CIC_TEAMMATES (82559EB8): team members 0 .. GetNumActiveMembers - 2 (827CAEE8), member i = teammate_0<i+1> (keys
    //     827CACF8), CAC slot = its 0xF31C8877 byte; label member i's name as typed (82559D10, "#" literal), ordered by the name of
    //     member [slot] (8255A160, case-insensitive). Listed without the mode's predicate (82559EB8 takes none).
    //   3 ID_CIC_PRO_SKATERS (82559970) / 4 ID_CIC_IP_SKATERS (82559560): leaves of pro_skaters / ip passing 8264D4C8: flag
    //     0x1B05CA19 (under pro_skaters also the recipe's character unlock, FNV-1 category 1, or the all-characters unlock), or
    //     flag 0x1EE6C5AC; ordered by the localized label, case-insensitive (82558C90).
    // HOST: a row is enabled when its model can be had (a pro's converted private/npcs model, a teammate's valid CAC record).
    void build_call_skater_rows(assets::SpawnSkaterModel& m){
        const int keep=m.highlight;
        m.rows.clear();teammate_slots_.clear();
        const auto text16=[](std::string_view s){std::u16string out;for(char c:s)out.push_back(static_cast<char16_t>(static_cast<unsigned char>(c)));return out;};
        const auto lower=[](std::u16string s){for(auto& c:s)if(c<128)c=static_cast<char16_t>(std::tolower(static_cast<int>(c)));return s;};
        const auto heading=[&](std::string_view id,std::u16string_view fallback){
            auto text=localize(id);
            if(!text)std::cout<<"CALL_SKATER "<<id<<" is not in the localisation: HOST heading\n";
            m.rows.push_back({"",text.value_or(std::u16string(fallback)),true,false});};
        if(!sound_db){ // no db.big: the Free Play roster's groups without You (the old list)
            for(std::size_t r=2;r<spawn_model.rows.size();++r)m.rows.push_back(spawn_model.rows[r]);
        }else{
            const auto& db=*sound_db;
            const auto flag=[&](const assets::AttribCollection& c,std::uint64_t field){
                const auto f=db.resolve_field(c,field);if(!f||!f->value)return false;
                return std::any_of(f->value->raw.begin(),f->value->raw.end(),[](std::uint8_t b){return b!=0;});};
            const auto text=[&](const assets::AttribCollection& c,std::uint64_t field){const auto f=db.resolve_field(c,field);return f&&f->value?f->value->text():std::string();};
            constexpr std::uint64_t kLabel=0x174B301910A902C9ull,kListed=0xCABC362B1B05CA19ull,kAlways=0x31A41CDD1EE6C5ACull,
                                    kSlot=0x337CF781F31C8877ull,kRegular=0xA43E91B7F8380244ull;
            const auto marquee=assets::attrib_hash64("characters_marquee");
            // 1: the teammates (the profile's TeamData members and CAC records)
            std::optional<assets::SaveTeamData> team;std::optional<assets::CacBackEndData> cac;
            try{auto& profile=profile_save();
                if(const auto* t=profile.leaf(assets::save_tag::career_group,assets::kSaveTeamDataTag))team=assets::decode_save_team_data(*t);
                cac=profile.skaters();}
            catch(const std::exception& e){std::cerr<<"CALL_SKATER the profile's team is unreadable: "<<e.what()<<'\n';}
            if(team){
                int active=0;for(const auto& member:team->members)active+=member.active?1:0; // GetNumActiveMembers 827CAEE8
                std::vector<std::pair<std::u16string,assets::SpawnSkaterModel::Row>> mates;
                for(int i=0;i+1<active;++i){
                    const std::string key="teammate_0"+std::to_string(i+1);
                    const auto* c=db.find_collection(marquee,assets::attrib_hash64(key));
                    if(!c)continue;
                    const auto slot_field=db.resolve_field(*c,kSlot);
                    const int slot=slot_field&&slot_field->value&&!slot_field->value->raw.empty()?slot_field->value->raw[0]:0;
                    assets::SpawnSkaterModel::Row row;row.recipe=key;
                    row.name=text16(assets::SaveTeamData::text(team->members[static_cast<std::size_t>(i)].name)); // 82559D10
                    const auto& rec=cac&&slot>=0&&slot<5?cac->records[static_cast<std::size_t>(slot)]:std::optional<assets::CacRecordData>{};
                    row.enabled=rec&&rec->unparsed.empty()&&assets::cac_record_valid(*rec);
                    row.regular_stance=rec?rec->stance==1:true;
                    teammate_slots_[key]=slot;
                    const auto& order=team->members[static_cast<std::size_t>(slot>=0&&slot<5?slot:0)].name; // 8255A160
                    mates.emplace_back(lower(text16(assets::SaveTeamData::text(order))),std::move(row));
                }
                std::stable_sort(mates.begin(),mates.end(),[](const auto& a,const auto& b){return a.first<b.first;});
                if(!mates.empty()){heading("ID_CIC_TEAMMATES",u"Teammates:");for(auto& [order,row]:mates)m.rows.push_back(std::move(row));}
            }
            // 3 / 4: the pro skaters and the IP skaters
            if(!call_skater_marquee_&&!call_skater_marquee_path_.empty())
                try{call_skater_marquee_=std::make_unique<assets::BigArchive>(call_skater_marquee_path_);}
                catch(const std::exception& e){std::cout<<"CALL_SKATER marquee.big unreadable: "<<e.what()<<'\n';call_skater_marquee_path_.clear();}
            const auto group=[&](std::string_view parent,bool pro,std::string_view header,std::u16string_view fallback){
                const auto* p=db.find_collection("characters_marquee",parent);if(!p)return;
                std::vector<assets::SpawnSkaterModel::Row> rows;
                for(const auto& c:db.collections()){
                    if(c.class_key!=marquee||c.parent!=p->key)continue;
                    const auto recipe=text(c,assets::attrib_hash64("recipe"));if(recipe.empty())continue;
                    bool listed=flag(c,kListed);
                    if(pro&&listed)listed=roster_all_||roster_initial_.count(recipe)||std::find(roster_unlocks_.begin(),roster_unlocks_.end(),recipe)!=roster_unlocks_.end();
                    if(!listed&&!flag(c,kAlways))continue; // 8264D4C8
                    assets::SpawnSkaterModel::Row row;row.recipe=recipe;row.regular_stance=flag(c,kRegular);
                    const auto label=text(c,kLabel);row.name=localize(label).value_or(text16(recipe));
                    // ==== Free Play characters ==== as the Free Play rows: his marquee.big recipe (the deck viewer builds him from it),
                    // else a converted bundle
                    row.enabled=(call_skater_marquee_&&call_skater_marquee_->find("data/content/recipe/marquee/"+recipe+".xml"))
                              ||skate3::io::exists(resolve_demo_asset(std::filesystem::path("private/npcs/pros_f")/(recipe+".s3skater")))
                              ||skate3::io::exists(resolve_demo_asset(std::filesystem::path("private/npcs/pros")/(recipe+".s3skater")));
                    rows.push_back(std::move(row));
                }
                std::stable_sort(rows.begin(),rows.end(),[&](const auto& a,const auto& b){return lower(a.name)<lower(b.name);}); // 82558C90
                if(rows.empty())return;
                heading(header,fallback);
                for(auto& r:rows)m.rows.push_back(std::move(r));
            };
            group("pro_skaters",true,"ID_CIC_PRO_SKATERS",u"Pro Skaters:");
            group("ip",false,"ID_CIC_IP_SKATERS",u"Other Skaters:");
        }
        for(auto& r:m.rows)r.spawned=!r.header&&std::find(called_.begin(),called_.end(),r.recipe)!=called_.end();
        // the first selectable row (OnEnter 8264D958 resets the highlight), or the row the set was opened on
        const auto selectable=[&](int i){return i>=0&&static_cast<std::size_t>(i)<m.rows.size()&&!m.rows[static_cast<std::size_t>(i)].header&&m.rows[static_cast<std::size_t>(i)].enabled;};
        m.highlight=keep_skate_with_highlight_&&selectable(keep)?keep:-1;
        for(int i=0;m.highlight<0&&static_cast<std::size_t>(i)<m.rows.size();++i)if(selectable(i))m.highlight=i;
        if(m.highlight<0)m.highlight=m.rows.size()>1?1:0;
        std::cout<<"CALL_SKATER list:";for(const auto& r:m.rows){std::string a;for(char16_t ch:r.name)a.push_back(ch<128?static_cast<char>(ch):'?');std::cout<<(r.header?" | ":" ")<<a<<(r.header?"":(r.enabled?"":"(off)"))<<(r.spawned?"(called)":"");}
        std::cout<<" ; highlight "<<m.highlight<<'\n';
    }
    std::chrono::steady_clock::time_point loading_clock=std::chrono::steady_clock::now();
    bool loading_outro=false,compact_loading_=false;
    double fake_loading_left_=0.0; // ==== online ==== fake_loading's seconds left
    unsigned loading_frames=0;double loading_max_gap=0;
    WORD previous_buttons=0;
    std::shared_ptr<const assets::AttribDatabase> sound_db; // shared_attrib_database (research/PERFORMANCE.md)
    std::unique_ptr<viewer::FrontendSound> frontend_sound;
    bool fe_engine=false;viewer::audio::rwac::FeHudSplices fe_hud; // FE sounds on the audio engine
    float hom_sound_wait=0.f; // ==== Hall of Meat ==== AudioSystem +0x1A0
    std::unique_ptr<viewer::audio::MixMapRuntime> mixmap_audio;
    std::vector<std::string> native_sounds_; // queue_fe_sound: native GlobalFEPlaySound cues, played on the next frame
    // RECOVERED: TU3 names a native FE cue by the 64-bit key of its `fe` record (GlobalFEPlaySound 825DFAF0; Apt
    // Audio.PlaySound hashes the lower-cased record name, Attrib::StringToLowerCaseKey). The constants noted from native
    // callers are one 32-bit half of that key (low for core_b_button / map_legend / core_tab / the cellphone_* marker cues,
    // high for editor_select), so either half is matched; no half repeats across the 237 records (checked 2026-11-10).
    const assets::AttribCollection* fe_sound_by_hash(std::uint32_t h) const {
        if(!sound_db)return nullptr;
        static const auto fe=assets::attrib_hash64("fe");
        for(const auto& c:sound_db->collections())
            if(c.class_key==fe&&(static_cast<std::uint32_t>(c.key)==h||static_cast<std::uint32_t>(c.key>>32)==h))return &c;
        return nullptr;
    }
    float audio_volume=1.f;
    bool mute_audio=false;
    std::size_t logged_events=0, logged_map_events=0, logged_fe_events=0;
    // cInputPad::Update 0x82966F30: one record per pad input, polled once per 60 Hz tick. held = value > 0.5, and a change
    // locks the record for 3 polls; repeat pulses on the press poll, 24 polls later (0.4 s), then every 12 (0.2 s).
    struct FeRepeat{
        bool held=false;int counter=0,debounce=3;
        bool poll(bool now){
            if(debounce<3)++debounce;
            else if(now!=held){held=now;debounce=0;}
            if(!held){counter=0;return false;}
            if(counter==0){counter=24;return true;}
            if(--counter==0){counter=12;return true;}
            return false;
        }
    };
    std::array<FeRepeat,4> dpad_repeat_{},stick_repeat_{};
    std::array<float,2> left_stick_{};
    double fe_tick_=0.0;
    WORD fe_latched_=0;
    // input.cfg: AptUp / Down / Left / Right = LStick?.repeat || DPad?.repeat, each record with its own counter; the FE poll
    // 0x825DFDC8 delivers one key per tick that either pulses.
    std::vector<assets::FeInput> fe_directions(WORD buttons,double dt){
        static constexpr WORD pad[4]{XINPUT_GAMEPAD_DPAD_UP,XINPUT_GAMEPAD_DPAD_DOWN,XINPUT_GAMEPAD_DPAD_LEFT,XINPUT_GAMEPAD_DPAD_RIGHT};
        static constexpr assets::FeInput key[4]{assets::FeInput::up,assets::FeInput::down,assets::FeInput::left,assets::FeInput::right};
        fe_latched_|=static_cast<WORD>(buttons&~previous_buttons); // HOST: a tap shorter than a tick still reaches the next poll
        // HOST: the park editor's place mode moves its cursor with the left stick (main.cpp), so the stick does not also step its screen
        const bool stick=!(object_dropper_open()&&park_edit_.mode!=assets::ParkEditModel::Mode::catalog);
        const float value[4]{left_stick_[1],-left_stick_[1],-left_stick_[0],left_stick_[0]};
        std::vector<assets::FeInput> out;
        for(fe_tick_+=dt;fe_tick_>=1.0/60.0;fe_tick_-=1.0/60.0){
            for(std::size_t d=0;d<4;++d){
                const bool a=dpad_repeat_[d].poll(((buttons|fe_latched_)&pad[d])!=0);
                const bool b=stick_repeat_[d].poll(stick&&value[d]>.5f);
                if(a||b)out.push_back(key[d]);
            }
            fe_latched_=0;
        }
        return out;
    }
};

} // namespace skate3::viewer::host
