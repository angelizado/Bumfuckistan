#pragma once

#include "skate3/assets/apt_renderer.hpp"
#include "skate3/assets/crossbar_menu.hpp"
#include "skate3/assets/menu_search.hpp"
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::assets {

// ---------------------------------------------------------------- native FEChallengeMap
// What FrontEndState_ChallengeMap (vtable 0x8230040C) and its MapListingManager hand to
// challengemap.apt through `_global.FEChallengeMap` (bindings registered by sub_8262D9C0).
// The listings themselves come from the MapListing Lua script over the attribute database
// and the career save. The host can supply source-backed local mission rows;
// native filtering/save gating is still absent. An empty model means no provider.
struct ChallengeMapModel {
    struct Item {
        std::u16string text;     // GetStuffMenuItems()[2][i]: localized "%s (%d)" (sub_8262DE10)
        bool header = false;     // [3][i]
        std::string icon, second_icon; // [4][i], [5][i]: menu_picker icon frame labels
        std::u16string helper;   // GetMapHelperInfoString
        bool selectable = true;  // IsSelectAvailable
        // ==== online ==== a later line of a wrapped row (mission_host.hpp): text only. The cursor goes past it (up / down), so a
        // wrapped row is one row to the player (user, 2026-11-30: "you can select the next line down of the wrap").
        bool continuation = false;
        bool can_sign_up=false,can_travel=true;
        // ==== online ==== the Online Challenge Map's rows. `options`: the details panel's choices in place of Teleport /
        // Sign Up (string ids: Join Public Game, Create Private Game, Move to Challenge); the one chosen is
        // ChallengeMapModel::option_request. `immediate`: a map command (Quick Match, Solo Freeskate Here): A acts at once,
        // no details panel.
        std::vector<std::string> options;
        bool immediate=false;
        int listed=-1; // the "(n)" of a row with children, when it is not their number (headers and map commands among them)
        std::vector<Item> children;
        std::string mission_id; // local source-backed mission provider; no career save gating
        std::u16string description;
        std::vector<std::u16string> objectives;
        // ==== career story ==== the Kill It list and the standing (FEChallengeMap.GetChallengeNumObjectives(killed) /
        // GetChallengeObjectiveTitle(index, killed), Mission.IsChallengeKillable / Owned / Killed(isMap))
        std::vector<std::u16string> killed_objectives;
        bool killable=false,owned=false,killed=false;
        bool rewards_shown=false;std::uint32_t owned_reward=0,killed_reward=0; // Mission.AreRewardsShownForChallenge / GetBoardSalesReward
        int teammate_slots=0; // ==== career story ==== a team challenge: the teammates it needs (1 or 2; 0 = not a team challenge)
        // The row's map icon (sub_8264A2A0 AddIcon): its locator through the row world's tMapInfo / Vector2 (sub_8268DB68),
        // as a stage offset from the MapRenderComponent clip; map_icon: fe_map_icons name ("teleport"), empty = cursor only.
        std::optional<std::array<float, 2>> map_offset;
        std::string map_icon;
        // CIC.GetImage (RefreshData 82640380 -> listing node vt+0xC 82D0D4D8 -> item handler 82648108): an fe_locations row's
        // image field 786A2D24F475342B, e.g. "fe\source\images\locations\campus_entrance"; empty = none (IsImageEnabled false,
        // as for challenges and skate.Park world rows). When empty, ChallengeMapScreen::location_image is asked for the row.
        std::string image;
    };
    struct Listing { std::vector<Item> items; int selected=0; };
    std::vector<Listing> listings; // local providers, one per authored tab label
    // ==== career story ==== the profile's teammates and team name (the info panel's Teammates block; mission_entry.hpp has
    // the natives' contract and what is INFERRED)
    std::vector<std::string> teammates;std::string team_name;
    std::vector<std::u16string> super_categories; // GetSuperCategories (sub_8262F328)
    int super_category = 0;                       // GetCurrentSuperCategoryIndex (manager +408)
    std::vector<Item> items;                      // the top listing's rows
    int selected = 0;                             // manager +58856
    std::u16string stuff_title;                   // GetStuffTitleText
    bool sub_listing = false;                     // a listing is pushed (ShowStuffTitle / back pops it)
    // HOST: the screen's next open() starts inside the top row `open_child`'s list (pushed as A on it does; B pops back to that
    // row), on its row `open_child_selected` (-1: the first). Consumed by open(). The Party Play map: back on the last pick.
    int open_child = -1, open_child_selected = -1;
    std::string map_texture;                      // state +236; empty = IsUsingDefaultMap
    bool map_is_rx2 = true, map_is_skatepark = false; // GetMapTexture()[1], [2] (state +240, +241)
    bool cursor_visible = false;                  // state +242
    float cursor[2]{};                            // state +256, +260
    bool signup_request=false;
    int option_request=0;         // ==== online ==== which of the row's `options` was chosen
    std::string teleport_request; // consumed once by the host
    std::string default_map = "map1024";         // GetDefaultMapTexture (sub_8262E5C8)
};

// An fe_locations record's image (field 786A2D24F475342B, inherited: the `default` record gives
// "fe\source\images\locations\locked"), read by TU3's item handler 82648108 for CIC.GetImage. `record` is the collection name
// (a Challenge Map row id "fe:<name>" without its prefix). "" when the record or the field is missing.
class AttribDatabase;
std::string challenge_map_location_image(const AttribDatabase&, std::string_view record);

// FE input events the front-end states receive (crossbar sub_825FFDE0, challenge map sub_82629CD8).
enum class FeInput { select = 2, back = 3, legend = 4, option = 5, tab_next = 7, tab_previous = 10, up = 12, down = 13, left = 14, right = 15,
    // The rest of TU3's FE key codes (the Apt* actions of input.cfg in file order), used by the skate.Park editor (FE state 53):
    start = 0, quick_menu = 1, rb = 6, rt = 7, rclick = 8, lb = 9, lt = 10, lclick = 11,
    a_released = 46, b_released = 47, y_released = 48, x_released = 49, rb_released = 50, rt_released = 51, lb_released = 53, lt_released = 54 };

// (menu search: MenuSearch, search_words, search_matches in menu_search.hpp; defined in challenge_map.cpp)

// ---------------------------------------------------------------- challenge map screen
// FrontEndState_ChallengeMap plus native ports of screenmanager.apt for the ChallengeMap
// template (map/challengemap.swf). challengemap.apt and every control it uses (menu_picker,
// tabs, panel, button_menu, scrollbar, image_renderer, challenge_info, pick_teammate) run as
// ActionScript in AptPlayer.
class ChallengeMapScreen final : public AptHost, public MenuSearch {
public:
    using TextureLookup = std::function<const AptTextureBinding*(std::string_view path)>;
    ChallengeMapScreen(std::shared_ptr<const AptMovieContext> movie, ChallengeMapModel&, const CrossbarTables*, TextureLookup);
    ~ChallengeMapScreen() override;

    void open();  // OnEnter sub_82628B28: OpenScreen(ChallengeMap)
    void close(); // OnExit sub_82629AF0: SetScreenState(70), CloseScreen
    // HOST: the model's listings were filled again while the screen is up (==== EA Nation sign-in ==== the Online Challenge
    // Map opened signed out gets its online rows once the sign-in finishes): the open tab's top listing, drawn again; inside the
    // top row ChallengeMapModel::open_child when the host set it (==== game filter ==== the Game row keeps the player's place).
    void relist();
    // ==== game filter ==== the row of the open tab's top listing the cursor is on, or is inside (a pushed listing's top row)
    int top_selected() const { return parent_listings_.empty() ? model_.selected : parent_listings_.front().selected; }
    bool is_open() const { return static_cast<bool>(screen_); }
    bool closing() const { return closing_; }
    bool ready() const { return intro_complete_ && !closing_; }
    // Input handling (sub_82629CD8 and the list's UpdateInput). Returns true when the state
    // pops back to the crossbar (B with no pushed listing, sub_8262A4B8).
    bool input(FeInput);
    void update(double seconds);
    void render(std::vector<render::UiVertex>&, std::vector<render::UiBatch>&) const;

    std::vector<std::string> take_sounds();
    std::vector<std::string> warnings() const;
    const std::vector<std::string>& events() const { return events_; }
    AptPlayer* player() const { return screen_.get(); }
    bool showing_details() const { return details_; }
    // The image name of a row (by Item::mission_id) when Item::image is empty: the host reads the fe_locations record's image
    // field from db.big at run time (challenge_map_location_image). Unset or "" = no image.
    std::function<std::string(std::string_view mission_id)> location_image;
    // MenuSearch: the open tab's rows (and every tab the player moves to) filtered by the words; the words show as the list's
    // title ("Search: ..."). Opening the screen clears them.
    const std::string& search() const override { return search_; }
    void set_search(std::string words) override;

    // AptHost
    AptValue global(std::string_view name) override;
    AptValue invoke(const AptValue& object, std::string_view method, std::span<const AptValue> args) override;
    const AptTextureBinding* image_texture(std::string_view name) const override;
    std::vector<MapIcon> map_icons(float anchor_x, float anchor_y) const override;
    void trace(std::string_view) override;

private:
    void set_screen_state(int state);
    // RefreshMapIcons 0x82649CD8: the cursor at the highlighted row's icon (state +242 / +256 / +260), from the map
    // component's stage origin (known once it has rendered; anchor_moved_ re-fires UpdateCursor then).
    void refresh_map_cursor();
    mutable std::optional<std::array<float, 2>> map_anchor_;
    mutable bool anchor_moved_ = false;
    AptValue fe_challenge_map(std::string_view method, std::span<const AptValue> args);
    AptValue game(std::string_view method, std::span<const AptValue> args);

    std::shared_ptr<const AptMovieContext> movie_;
    ChallengeMapModel& model_;
    const CrossbarTables* tables_;
    TextureLookup textures_;
    std::unique_ptr<AptPlayer> screen_;
    AptValue screen_class_, screen_clip_;
    double clock_ = 0.0;
    bool closing_ = false, destroy_pending_ = false, intro_complete_ = false, legend_ = false;
    bool details_ = false, provider_ready_=false;
    std::vector<ChallengeMapModel::Listing> parent_listings_;
    void enter_open_child(); // ==== game filter ==== open() / relist(): inside model_.open_child's list
    void initialize_listing();
    void refresh_listing(); // the movie's list, title, helper box and cursor from the model (after the rows changed)
    // ==== menu search ====
    std::string search_;
    std::optional<ChallengeMapModel::Listing> unsearched_; // a model without listings: its rows before the search
    std::vector<ChallengeMapModel::Item> searched(const std::vector<ChallengeMapModel::Item>&) const;
    void show_listing(const ChallengeMapModel::Listing&); // a tab's rows (filtered while searching) as the top listing
    std::u16string shown_text(const std::u16string&) const; // a row's text as drawn (its ID_ localized, a leading '#' dropped)
    int next_image_index_ = 0;
    std::map<std::string, const AptTextureBinding*, std::less<>> images_; // by render clip name
    // CIC.RefreshData's globals (82640380): byte_830B88B0 image enabled, byte_830B88B1 image name (256), byte_830B89B1
    // description enabled, byte_830B89B2 description (400).
    bool cic_image_ = false, cic_description_ = false;
    std::string cic_image_name_, cic_description_text_;
    void refresh_cic();
    std::vector<std::string> sounds_, events_, traces_;
};

// ---------------------------------------------------------------- pause front end
// The FE state stack behind the pause menu: the crossbar (FE state 7) and the challenge map
// (FE state 17) pushed over it when its row is chosen (sub_826004A8 case 1 -> sub_825FF7B0(17, push)).
class FreeSkateOptionsScreen;
class SpawnSkaterScreen;
class FeScreen; // retail_screen.hpp
class PauseFrontEnd {
public:
    // A screen pushed over the crossbar when the row `row` (CrossbarItem::name) is selected; back pops it.
    void add_screen(std::string row, FeScreen* screen) { screens_[std::move(row)] = screen; }
    // The row's screen shown directly (diagnostics / captures: --menu-screen ROW). back_to_party_map: its B opens the Party Play map
    // (==== Party Play setup ==== the setup page opened by Change Settings), not the crossbar.
    bool open_screen(std::string_view row, bool back_to_party_map = false);
    // The row's screen as its own FE state, with no crossbar under it (Edit Skater: FrontEndState_CaC, not a pause screen).
    bool open_screen_alone(std::string_view row);
    // The Challenge Map as its crossbar row opens it (test scripts: --menu-input "F:challenge_map"); false without one.
    bool open_challenge_map(bool online = false); // online: as the Online Challenge Map row opens it (map_opening(true))
    // ==== Call Skater ==== the row's screen over the character-creator set (the set is its own scene here): when it closes the
    // front end closes too, and the host returns to the world with the crossbar (TU3 827064D8 pops state 62 to the crossbar).
    bool open_screen_over_set(std::string_view row);
    // ==== skate.Park editor ==== The row's screen pushed OVER the current screen, which stays open under it and is the current
    // screen again when the overlay closes: no crossbar opens in between. TU3 pushes the editor's quick menu (FE state 54) over
    // the editor (state 53: 825C9F88 -> 82D0AEF0, PopState back) and shows its popups over the state (StateManagerFrontEnd's
    // popup list). The same overlay pushed again while it is current only reopens it (a popup replaced by the next one). False
    // when no screen is current (the caller opens it the usual way).
    bool push_overlay(std::string_view row);
    // That overlay closed from the host (as B on it closes it): the screen under it is current again. False when `row` is not the
    // current overlay. (==== demo render ==== the Render Video settings close when the render starts.)
    bool pop_overlay(std::string_view row);
    // ==== Party Play ==== A popup over the crossbar (StateManagerFrontEndBase::OpenPopup from a StartHub row, e.g. 0x8261C5AC Exit
    // Party Play): TU3 keeps the crossbar state (56) under its popup list, so the crossbar stays drawn while the popup takes the input,
    // and is the current state again when it closes. Start is ignored meanwhile (the popup list, as over the editor). False when the
    // crossbar is not the current state.
    bool push_crossbar_popup(std::string_view row);
    bool crossbar_popup_open() const { return crossbar_popup_ != nullptr; }
    // ==== Party Play random ==== (HOST, user 2026-12-11: "have it pop up with a selection menu") A popup over the Challenge Map (the
    // Party Play map's Select Random choices): the map stays drawn and open under it while the popup takes the input; B on it (its
    // input true) closes it and the map is current again. A pick made on it (party_pick) closes it and opens the setup page as a row's
    // pick does. False when the map is not the current state.
    bool push_map_popup(std::string_view row);
    bool map_popup_open() const { return map_popup_ != nullptr; }
    // The screen at the bottom of the overlay pile (the one the overlays were pushed over); nullptr without an overlay.
    const FeScreen* overlay_base() const { return state_ == State::screen && !under_.empty() ? under_.front() : nullptr; }
    // The current screen's next close leaves the front end with no crossbar: a screen that was pushed over the game itself and
    // pops back to it (TU3: FE state 53's B, 825CB440 -> Flow message 119). Asked while the screen handles the input that closes it.
    void pop_to_world() { pop_to_world_ = true; }
    const FeScreen* current_screen() const { return state_ == State::screen ? current_ : crossbar_popup_ ? crossbar_popup_ : map_popup_; }
    // The Free Play skater picker (cas/spawnskater.apt, eScreenMode_Freeskate) shown between the Free Play row and the options screen.
    // INFERRED order: the user reports the picker sits between the pause menu and the traffic / pedestrian screen.
    void set_spawn_skater(SpawnSkaterScreen* screen) { picker_ = screen; }
    bool in_spawn_skater() const { return state_ == State::spawn_skater; }
    bool in_crossbar() const { return state_ == State::crossbar; }
    // Opens the picker directly (the character-creator scene viewer starts with it open, no crossbar).
    // TU3: the Free Play row (StartHub row dispatch 8261BC30, row kinds 27 / 28) sends Flow message 82 (StateCAC sub-state over the
    // paused world: 82706138 loads the DIST_CreateSakter set) and pushes FE state 62 (the picker, mode 200) over the crossbar (state 7).
    // B there (8264DF18 key 3) sends Flow message 140: 827064D8 pops state 62, so the crossbar re-enters (UpdateOnEnter 82D09998 ->
    // OnEnter 8261ACA8, which keeps its tab and row) over the same paused world once the set is unloaded. Here the set is its own
    // scene, so B in it closes the picker without reopening the crossbar; the host returns to the world with the crossbar open.
    void open_spawn_picker();
    // The Free Play options screen (freeskate_options.apt): pushed over the crossbar by the SoloFreeskateOptions row.
    // INFERRED: the row names (Career: SoloFreeskate, Free Play mode: SoloFreeskateOptions) are the only evidence for this route
    // (the sub_826004A8 case that handles them is not traced; the native Career row may also switch the game mode).
    void set_free_skate_options(FreeSkateOptionsScreen* screen) { options_ = screen; }
    bool in_free_skate_options() const { return state_ == State::free_skate_options; }
    PauseFrontEnd(CrossbarScreen&, ChallengeMapScreen*);
    void toggle();                     // Start: open the crossbar / leave the pause menu
    void input(FeInput);
    void update(double seconds);
    void render(std::vector<render::UiVertex>&, std::vector<render::UiBatch>&) const;
    bool active() const;               // any pause screen open (the game is paused)
    std::string active_reason() const; // traces: what keeps active() true ("" when it is false)
    // The pause front end holds the game (pad and simulation): a state is pushed, or a screen is open and not just playing its
    // outro. HOST, after TU3's confirmations (sub_8261AFA0 unpauses, then pops the crossbar): once the front end is closed the
    // game runs and takes the pad while the screens' outros play over it (before, the game stayed paused until they ended).
    bool holds_input() const;
    bool closed() const { return state_ == State::closed; } // no FE state pushed (a screen may still be playing its outro)
    bool in_challenge_map() const { return state_ == State::challenge_map; }
    const FeBlur& blur() const { return crossbar_.blur(); }
    void hold_pause_blur(bool dark = false) { crossbar_.hold_blur(dark); } // ==== trick guide ==== the crossbar a Trick Guide return keeps, blurred again
    void release_pause_blur() { crossbar_.release_blur(); } // ==== Party Play ==== the ready screen's dark blur ends
    void hold_lit_blur(bool on) { crossbar_.hold_lit_blur(on); } // ==== challenge result ==== FeBlur flag B (LockForPresentation)
    bool take_resume_career_request(){const bool value=resume_career_;resume_career_=false;return value;}
    void request_resume_career(){resume_career_=true;} // test hook (SKATE3_SCENE_INPUT resume_career): as the ResumeCareer row
    // ==== career chain ==== a Career Challenge crossbar row the player chose (RestartChallenge / QuitChallenge / ChallengeObjectives).
    std::string take_challenge_action(){return std::exchange(challenge_action_,{});}
    // ==== online ==== an online mode's Multiplayer row the player chose (OnlineChallengeMap / OnlineStartChallenge / PlayerList / QuitSession).
    std::string take_online_action(){return std::exchange(online_action_,{});}
    // ==== PB Leaderboard ==== the PBs row was chosen (the crossbar has closed; the host opens the overlay)
    bool take_pbs_request(){return std::exchange(pbs_requested_,false);}
    // ==== online ==== Called as the Challenge Map screen is about to open, with whether the Online Challenge Map row
    // opened it: the host fills the model with that map's listings (the career's, or the online ones).
    std::function<void(bool online)> map_opening;
    // ==== Party Play setup ==== (HOST, party_play_setup.hpp; user 2026-12-04: "use the online challenge map menu to select the
    // challenge") The Party Play row (StartHub 0x8261C57C pushed FE state 31, the four-page setup) opens the Challenge Map with Party
    // Play's listings: party_map_opening fills the model (false: it has none, and the row's own screen opens as before).
    // party_pick is asked after each input on that map: true when the host took a row's pick (the model's "party:" teleport
    // request); the map then gives way to the setup page (the screen added as kPartySetupRow), whose B (its input true) comes back
    // to the map, filled again, on the same tab and row. B on the map goes back to the crossbar, as from any map.
    static constexpr std::string_view kPartySetupRow = "PartyPlaySetup";
    std::function<bool()> party_map_opening;
    std::function<bool()> party_pick;
    bool open_party_map(); // as the Party Play row (test scripts; Change Settings before any pick); false without a party map
    bool party_map_open() const { return state_ == State::challenge_map && party_map_; }
    // ==== EA Nation sign-in ==== The Online Challenge Map row opens its screen when this says the game is signed in (or has
    // no online at all); otherwise the crossbar stays up and the host signs in first (take_online_action
    // "OnlineChallengeMapSignIn": the EA Nation popup over the crossbar, then open_challenge_map(true) once signed in, or the
    // failure popup). User, 2026-11-27: "wait for the ea nation popup to either work or fail, if it works go in online
    // challenge map if it fails give the popup". Unset = open at once.
    std::function<bool()> online_map_ready;
    // ==== online ==== The Player List row opens its screen (add_screen "PlayerList") when this says there is someone to
    // list; alone in the session (or without the screen) the row is the host's (take_online_action: TU3's "You are the only
    // player in the session." popup).
    std::function<bool()> player_list_ready;
    std::vector<std::string> events;   // FE state transitions, for diagnostics
    // A on a sub-option row (StartHub OnMenuSelect 0x8261E4A0, by the item's sub_option_kind); true closes the pause stack
    // (PopToState(0)), as On Screen Help does.
    std::function<bool(const CrossbarItem&, int sub_option)> sub_option_selected;

private:
    enum class State { closed, crossbar, challenge_map, spawn_skater, free_skate_options, screen };
    std::map<std::string, FeScreen*, std::less<>> screens_;
    FeScreen* current_ = nullptr;
    CrossbarScreen& crossbar_;
    ChallengeMapScreen* map_;
    FreeSkateOptionsScreen* options_ = nullptr;
    SpawnSkaterScreen* picker_ = nullptr;
    bool options_from_picker_ = false, resume_career_ = false;
    bool picker_in_set_ = false; // the picker was opened by open_spawn_picker (the character-creator set scene)
    std::string challenge_action_;
    std::string online_action_; // ==== online ====
    bool pbs_requested_ = false; // ==== PB Leaderboard ====
    bool screen_over_set_ = false; // current_ was opened by open_screen_over_set
    std::vector<FeScreen*> under_; // push_overlay: the screens under current_, bottom first (they stay open)
    FeScreen* crossbar_popup_ = nullptr; // push_crossbar_popup: the popup over the crossbar state
    FeScreen* map_popup_ = nullptr;      // push_map_popup: the popup over the Challenge Map state (==== Party Play random ====)
    bool pop_to_world_ = false;    // pop_to_world: current_'s close ends in State::closed
    // ==== Party Play setup ==== the map shows Party Play's listings / the current screen's B goes back to them / the map is to open
    // again once its outro ends (B on the setup page right after the pick)
    bool party_map_ = false, back_to_party_map_ = false, map_reopen_ = false;
    bool reopen_party_map();
    void open_party_setup(); // the map gives way to the setup page (a row's pick, or one made on the map popup)
    State state_ = State::closed;
};

} // namespace skate3::assets
