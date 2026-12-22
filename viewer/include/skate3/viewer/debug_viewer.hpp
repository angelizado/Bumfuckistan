#pragma once
#include "skate3/collision.hpp"
#include "skate3/assets/skater_model.hpp"
#include "skate3/assets/object_dropper.hpp"
#include "skate3/assets/text_edit.hpp"
#include "skate3/render/debug_draw.hpp"
#include "skate3/render/snapshot.hpp"
#include "skate3/render/vk_renderer.hpp"
#include "skate3/render/host_glow_paint.hpp"
#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

// Embeddable diagnostic viewer for physics / gameplay testing.
//
// The HOST owns the loop and simulation time: it steps its own code, then
// publishes value-copy snapshots and debug geometry, then calls frame(). The
// viewer never advances, mutates or feeds back into simulation; its free-fly /
// follow camera is presentation only.
//
//   skate3::viewer::DebugViewer viewer({.map = "private/University.skate"});
//   while (viewer.frame()) {
//       if (!paused || viewer.key_pressed('N')) step_physics();        // host code
//       viewer.publish(make_snapshot());                               // copies
//       viewer.draw().arrow(contact, contact + normal, debug_colour::yellow);
//   }
namespace skate3::assets { class ParkModelLibrary; }

namespace skate3::viewer {

struct CustomMapWorld; // custom_map_world.hpp
struct DebugViewerOptions {
    // .skate (visual map + embedded original collision) or .s3collision (collision only).
    std::filesystem::path map = "private/University.s3collision";
    // HOST (skate.Park editor): render-only object maps merged into a .skate map at load (geometry and collision).
    // `rotation` (rows: the object's local axes in world space) when the layout gives one (skate.Park templates tilt pieces), else `yaw`.
    // `tint`: a template piece's stored paint tint (r, g, b), the park programs' i_tint_colour (assets::merge_skate_object).
    // Object dropper (research/OBJECT_DROPPER.md): `retail` is an object read directly from the user's parkassets.big, drawn
    // from its RX2 render mesh and solid through its own retail ClusteredMesh collision; `path` is then unused. With
    // `spawn_relative`, `position` is {right, up, forward} metres from the spawn (`anchor` when set, else the map spawn facing
    // +Z) and `yaw` is added to the anchor yaw; the object is dropped onto the collision below that point (HOST placement).
    struct MapObject {
        std::filesystem::path path; std::array<float, 3> position{}; float yaw{};
        std::optional<std::array<std::array<float, 3>, 3>> rotation;
        std::optional<std::array<float, 3>> tint;
        std::shared_ptr<const assets::DropperObject> retail;
        bool spawn_relative{};
        std::optional<std::array<float, 3>> anchor; float anchor_yaw{};
        // A terrain piece whose collision joins TU3's fused park mesh (skate3/park_collision.hpp). false: it keeps its own mesh
        // (IgnoreFuser pieces such as bushes, and dynamic objects, which TU3 does not fuse).
        bool park_fuse = true;
        // false: not merged into the map's static geometry (a live skate.Park piece the host draws through the dynamic props from
        // the park palette); its collision and grind rails are still added.
        bool static_render = true;
        // false: no collision from the viewer (the host fuses and uploads the live park's collision itself).
        bool collide = true;
    };
    // skate.Park worlds: every model the editor can place (the recipes' converted models), registered with the visual map BEFORE the
    // native world step (materials and textures, textures shared by content, no geometry), so live pieces drawn through the dynamic
    // props get the native park programs. Their park tint is the sentinel (-1, -1, -1): map.frag then takes the piece's own tint
    // from the vertex (native_uv2 = (r8 + 256 g8, b8), see park_tint_uv).
    struct ParkPaletteModel { std::uint64_t arena = 0; std::filesystem::path path; };
    std::vector<ParkPaletteModel> park_palette;
    std::vector<MapObject> map_objects;
    // The archives holding the park models' retail RX2 files (content/parkassets.big, then the DLC packs). A map object whose
    // path stem is a model id (`0x<arena id>`) collides through that model's own RenderWare ClusteredMesh(es) (RX2 0x00080006,
    // edge codes and sidedness as authored), placed with the object's rotation and position, instead of its visible
    // triangles; the visible triangles stay the HOST fallback when no archive holds the model.
    std::vector<std::filesystem::path> park_model_archives;
    // ==== skate.Park ==== the park models read from the game data (assets/park_models.hpp: parkassets.big + the DLC packs). A palette
    // entry / map object whose model id it holds (the palette arena, or a path stem `0x<arena id>`) is loaded from it; the path's
    // converted .skate (tools/park/convert_park_objects.py) is only the HOST fallback for a model it does not hold.
    std::shared_ptr<const assets::ParkModelLibrary> park_models;
    // Comparison path: every piece keeps its own ClusteredMesh instead of TU3's fused park mesh (--park-unfused-collision).
    bool park_unfused_collision = false;
    // ==== park grinds ==== diagnostic (--host-park-grinds): the live park's rails copied into the map's rails at load, as before
    // the placed-spline providers (a later editor commit does not reach them).
    bool park_rails_in_map = false;
    // Object dropper palette: every object the live dropper may place. Their materials / textures join the visual map at load
    // (after the native world step) so live props can use them; dropper_material_base(name) gives each one's first material id.
    std::vector<std::shared_ptr<const assets::DropperObject>> dropper_palette;
    // ==== career story ==== challenge hulls: the asset groups of content/missions.big (and the DLC packs) that hold a
    // challenge's own static geometry (contest ramps and props, cPres_Global.xsf, world space), its collision and grind rails
    // (cSim_Global.xsf). The groups named here are read with the world (assets::load_district on the group's directory):
    // their materials / textures join the visual map before the native world step, their geometry, collision and rails are
    // kept for the game to switch on while the challenge runs (mission_hull). A name no archive holds, or a group without
    // geometry, is skipped. Session notes challenge-props-design.md.
    std::vector<std::string> mission_hulls;
    std::vector<std::filesystem::path> mission_hull_archives; // content/missions.big, then the DLC packs
    // ==== christmas ==== the Christmas pack's models (tools/deck_viewer/christmas_pack.hpp Decor::shell): their textures and materials
    // join the visual map before the native world step (no geometry); the decorations are drawn with set_decorations, their material
    // ids based at decoration_material_base().
    std::shared_ptr<const assets::SkateMap> decoration_shell;
    // ==== christmas ==== the retail texture the decorations' trees are built from (a pine's branch and bark, christmas_pack.hpp):
    // its high-resolution copy is read from `district`'s Tex cell covering (x, z) once a process (any world: University's pine in
    // DownTown too), and a material over it (sun + ambient lit, cut out at `cutoff`) joins the visual map after the shell
    // (decoration_tree_material). Retail data read at run time, never copied.
    struct DecorationTexture {
        std::string district, key;
        float x = 0.f, z = 0.f, cutoff = .5f;
    };
    std::optional<DecorationTexture> decoration_tree_texture;
    // ==== blend export ==== (research/DEMO_BLEND_EXPORT.md, --export-blend DIR) keep the loaded world and the player for a demo's
    // .blend: blend_export_frame records each video frame, finish_blend_export writes DIR and runs Blender.
    std::optional<std::filesystem::path> blend_export;
    std::optional<std::filesystem::path> skater_model;
    // Board-only S3SKTR03 rig (v2 legacy direct bindings also readable).
    // Cannot be combined with the legacy static CAS model.
    std::optional<std::filesystem::path> articulated_board_model;
    // Optional S3SKTR04 skinned character drawn with the articulated board and
    // posed each frame by the host (set_character_joint_poses).
    std::optional<std::filesystem::path> skinned_character_model;
    // Living world actors (pedestrians, AI skaters, vehicles): one skinned bundle path per
    // instance, drawn with the character and posed each frame by the host
    // (set_extra_actor_poses). Instances of one bundle share its materials and textures; an
    // instance without a pose this frame is hidden. Needs the skinned character.
    std::vector<std::filesystem::path> extra_actor_models;
    // Optional S3MATX01 normal/roughness maps (tools/material_maps.py); when set,
    // the articulated board and skinned character use the dynamically lit path.
    std::optional<std::filesystem::path> material_maps;
    std::optional<std::filesystem::path> native_material_maps; // original equations' explicit input bank/raw maps
    std::array<std::uint32_t, 7> board_part_body_ids{};
    std::array<render::Mat4, 7> board_inverse_rest{};
    std::array<render::Mat4, 2> board_truck_frames{};
    float board_truck_rest_height{};
    // Retail board shadow (postfx_deck_AO) and dynamic CSM shadows (research/SHADOWS.md).
    // Their inputs come from the user's disc data: the folder holding db.big and
    // miscboot.big. Without it both stay off and the reason is printed.
    bool board_shadow = true;
    bool dynamic_shadows = true;
    std::optional<std::filesystem::path> game_big_dir;
    // ==== dev setup ==== the TU3 water colour tables (S3WATER1): the deck viewer writes them from the mapped TU3 image into its
    // retail cache (tools/retail_cache); empty = the older private/retail-water.s3water.
    std::filesystem::path retail_water;
    // ==== world streaming ==== (research/WORLD_STREAMING_TEXTURES.md) a district map (`map` = <District>.skate; the file need not
    // exist) is read from the game's own world stream (content/worldDIST_<map stem>.big under the game data, else a DLC pack):
    // geometry, materials, lightmaps, collision and rails (assets/world_district.hpp), and its textures in their stored BC / 565 /
    // 8888 data with their mips, the Pres copies resident and the Tex stream's high-resolution copies swapped in around the stream
    // focus (TU3's cAssetStreamSystem). --skate-package (skate_package): the converted .skate as before (HOST fallback), its
    // textures still replaced by the stream's originals unless --no-world-textures; --no-texture-streaming: the Pres copies only.
    bool skate_package = false;
    bool world_textures = true;
    bool texture_streaming = true;
    // The focus for the first frame's blocking load (the host's spawn); default: the map's spawn.
    std::optional<std::array<float, 3>> stream_focus;
    bool bloom=true,colour_grade=true,reference_world_exposure=true,shipped_cube_candidate=false;
    bool auto_world_exposure=false; // --auto-exposure: EXPERIMENTAL HOST metering driven by the retail auto_exposure tuning (default: the authored maximum)
    bool native_world=true; // original supported world PS programs
    bool reference_foliage=true; // Skate 2 coverage state, S3 raster state pending
    std::string shadow_location = "university"; // render_locations collection for the sun
    // ==== custom maps ==== (research/CUSTOM_MAPS.md) the map of a .blend, already read (custom_map_world.hpp load_custom_map); `map` is
    // then the .blend's path. custom_map_sky: the stream of the retail world whose sky the map borrows ("DIST_University"); the
    // sun, exposure and grade follow shadow_location as for any world.
    std::shared_ptr<const CustomMapWorld> custom_map;
    std::string custom_map_sky;
    std::uint32_t skater_body_id = 2;
    std::uint32_t board_body_id = 1;
    float skater_scale = 1.f;
    bool include_surfaceless = false;
    bool validation = false, vsync = true;
    // HOST (loading times): a renderer this viewer creates starts compiling the map pipelines at once (VulkanRenderer::Options::
    // prepare_map_pipelines): the loading screen's placeholder renderer, kept for every later scene, has them ready for the first map.
    bool prepare_map_pipelines = true;
    // --max-frame-rate N: frame() holds each frame to at least 1 / N s (0 = uncapped); F3 turns the cap off and on.
    float max_frame_rate = 0.f;
    // Create the window without ever showing it (scripted runs, screenshots and
    // --record frames render the same; nothing pops up or takes focus).
    bool hidden = false;
    bool print_fps = false; // diagnostic: print the half-second fps with the camera position / forward (perf checks)
    std::uintptr_t embed_parent_window{}; // Existing host HWND; render this viewer as a child covering its client area.
    bool start_borderless = false; // a window made here starts borderless over its monitor (Alt+Enter's state; config.ini fullscreen)
    int width = 1600, height = 900;
    render::RenderResolution resolution{};
    std::uint32_t msaa_samples = 1; // scene MSAA (1 = off), clamped to the device
    float max_anisotropy = 0.f;     // map textures' anisotropic filtering (0 = the renderer's 8x; --anisotropy)
    render::UpscaleFilter upscale = render::UpscaleFilter::bicubic; // internal image -> larger window
    render::ColourMode colour = render::ColourMode::shaded;
    render::WireMode wire = render::WireMode::off;
    render::MapView map_view = render::MapView::lit;
    bool show_collision_with_map = false;
    bool show_reference_gizmos = true;
    float exposure = 1.f;
    float user_exposure = 1.f; // HOST user exposure, linear 2^EV on the game's frame exposure (render::FrameParams::user_exposure)
    bool glass_response = true; // false: previous diffuse-only glass, for comparison (docs/rendering/GLASS.md)
    std::optional<std::array<float, 5>> camera; // x, y, z, yaw, pitch
    bool overview = false;
    bool low_camera = false; // start in the existing Low follow camera
    std::string title = "skate3_viewer [DIAGNOSTIC - not game UI]";
    // Window handed over by a previous viewer (DebugViewer::share_window) so a district reload keeps the same window open.
    std::shared_ptr<void> reuse_window;
    std::shared_ptr<void> reuse_renderer; // same render-thread device/swapchain across a loading handoff
    struct Presentation { std::shared_ptr<void> window,renderer; };
    // Loading presentation. While the pure-CPU load steps (map parse, collision mesh, visual data) run on a worker thread the constructing
    // thread calls loading_tick repeatedly, so the host can keep drawing a loading screen with another viewer that owns the window;
    // before_renderer runs once, just before this viewer creates its renderer (the host releases that other viewer there and returns its window).
    std::function<void()> loading_tick;
    std::function<Presentation()> before_renderer;
    // One-triangle placeholder world instead of a map file: a viewer that only owns the window and renderer (used to show the loading screen).
    bool placeholder_world = false;
    // View-frustum culling of the static map and TU3's island area test (FrameParams::frustum_cull / detail_cull;
    // research/RENDER_CULL_LOD.md). --no-frustum-cull / --no-detail-cull turn them off for comparisons.
    bool frustum_cull = true, detail_cull = true;
    bool anti_frustums = true; // TU3's occluder quads (viz curtains; FrameParams::curtain_radius from db.big); --no-anti-frustums
    // ==== proxy world ==== TU3's Pres cell residency: full detail in the 5 x 5 cells around the skater, the district's proxy world
    // (content/proxy<D>_100_Proxy.big) beyond (research/RENDER_CULL_LOD.md 1.6). --no-proxy-world: every cell in full detail, no proxy.
    bool proxy_world = true;
    bool print_controls = true;
    // false (the deck viewer: the game the playtesters run): none of the debug keys, the LMB triangle pick, Esc-to-quit or
    // the printed controls; F3 (frame-rate cap) and Alt+Enter (borderless) stay. The world / feature viewers keep them.
    bool debug_controls = true;
    // Automation (tests/CI): exit after N presented frames, capture the last one.
    std::optional<std::uint64_t> frames;
    std::optional<std::filesystem::path> screenshot;
    bool screenshot_window = false; // the screenshot is the presented window image (after the upscale), not the internal one
    bool resize_test = false;
    bool defer_character_presentation = false; // keep prior pixels until host publishes initial character pose
    // Create-A-Skater and the Free Play picker: keep the set and the board in memory so replace_character can swap the skater in place.
    bool live_character = false;
    // With live_character: keep each extra actor bundle's materials and textures so replace_character can swap the skater while
    // extra actors are up (Party Play: the waiting players' ghosts). Off elsewhere (the living world's many bundles stay unkept).
    bool swap_with_extra_actors = false;
    // ==== online ==== keep the map, the board, the character and every extra actor bundle as read, so replace_extra_actors
    // can give an instance another skater while the scene runs (the other players' own looks). Unlike live_character it
    // leaves the scene's behaviour alone (the cloth keeps the sim clock's step).
    bool live_actor_looks = false;
    bool pick_test = false; // deterministic 3x3 click grid through the normal inspection handler
};

// ==== world streaming ==== the retail world stream of a district map path (<District>.skate, the file need not exist): the base
// game's content/worldDIST_<stem>.big under the game data (game_big_dir's parent, private/game-data, ../skate 3 data/game/data), else
// the DLC pack holding data/content/world/stream/DIST_<stem> or <stem> (case-insensitive). Results are cached per stem.
struct DistrictStream {
    std::filesystem::path data_dir;   // the game data folder holding content/ and big/ (base districts; empty for a DLC pack)
    std::filesystem::path pack;       // the DLC pack (empty for a base district)
    std::string directory;            // the pack's stream directory name
    // ==== skate 2 world ==== Skate 2's data folder (content/, db/, big/) when the map is San Vanelona (assets/skate2_world.hpp:
    // map stem SanVanelona, pack = its content/worldbam.big, directory BAM; data_dir stays Skate 3's game data for db.big).
    std::filesystem::path skate2;
    std::filesystem::path skate1{};
    // ==== skate it world ==== the Skate It data folder (assets/skate_it_world.hpp find_skate_it_data) when the map is one of its worlds
    // (stem Sk8it_<World>); `directory` is then the world's stream (DIST_Sk8it_<World>)
    std::filesystem::path skate_it{};
    bool skate2_dlc = false; // ==== skate 2 dlc ==== a Skate 2 DLC world (pack = its DLC .big, directory = its stream): no city hulls or proxy
    std::string describe() const;     // the archive (and directory) for logs
};
std::optional<DistrictStream> find_district_stream(const std::filesystem::path& map, const std::optional<std::filesystem::path>& game_big_dir = std::nullopt);
// The map loads: its file exists, or it is a district .skate path whose world stream exists (the viewer then reads the stream).
bool map_available(const std::filesystem::path& map, const std::optional<std::filesystem::path>& game_big_dir = std::nullopt);

class DebugViewer {
public:
    // Keep the retained picker window responsive during asset replacement,
    // without submitting a loading overlay or touching GPU resources.
    static bool pump_shared_window(const std::shared_ptr<void>&);
    explicit DebugViewer(const DebugViewerOptions&);
    ~DebugViewer();
    DebugViewer(const DebugViewer&) = delete;
    DebugViewer& operator=(const DebugViewer&) = delete;

    // Pumps input, applies viewer controls, draws the map, collision, published
    // bodies and this frame's debug geometry, presents, then clears draw().
    // Returns false once the window was closed (or the automation limit hit).
    bool frame();

    // The window this viewer renders into; pass it as DebugViewerOptions::reuse_window to the next viewer before this one is destroyed.
    std::shared_ptr<void> share_window() const;
    std::shared_ptr<void> share_renderer() const;
    // HOST (loading times): the renderer starts compiling its map pipelines (VulkanRenderer::prepare_map_pipelines).
    void prepare_map_pipelines();

    // Debug geometry for the NEXT frame() call (cleared after each frame).
    render::DebugDraw& draw();

    // Value-copy body transforms. Rejected snapshots are reported once via
    // last_snapshot_error() and not drawn. The latest valid snapshot is drawn
    // every frame until replaced.
    bool publish(const render::TransformSnapshot&);
    const std::string& last_snapshot_error() const;
    void set_body_shape(std::uint32_t stable_id, render::BodyShape);
    void set_body_debug_visible(bool visible);
    void set_gizmos_visible(bool visible);
    // ==== gpu load ==== HOST: keep the GPU busy at most about `percent` of the time (frame starts held the last frame's GPU time
    // x 100 / percent apart); 0 or 100 = off. config.ini gpu_limit.
    void set_gpu_limit(float percent);
    // Host text entry (a TextEntryPopup is up): suspends the viewer's own key controls (Esc, letters, digits) and queues the
    // typed keys for it (Win32Window::set_text_keys: characters and editing keys in order, with the system's key repeat).
    void set_text_input(bool active);
    std::vector<assets::TextKey> consume_text_keys(); // the keys typed since the last call, for TextEntryPopup::key
    assets::TextClipboard text_clipboard();           // the system clipboard's text (Ctrl+C / X / V)
    // ==== cheat codes ==== mcfly (hoverboards): draw the board's trucks and wheels at zero scale, the deck as usual.
    void set_board_trucks_hidden(bool hidden);
    // ==== cheat codes ==== onion (HOST, CE): every hat ("Retail_Hat" part) of the player's skater and of the living world's
    // skaters drawn `scale` times bigger about its own base (it stays on the head; 1 = as built). Cheap when nothing changes; a new skater
    // or new body-shape positions start at 1 again and the next call scales them. Returns the hat vertices it rescaled.
    std::size_t set_hat_scale(float scale);
    // ==== cheat codes ==== shxsta (HOST, CE): the player's skater's own height, its built mesh in the bind (T) pose from the lowest
    // to the highest vertex (+y up), the hat ("Retail_Hat") left out. nullopt: no skinned skater.
    std::optional<float> character_bind_height() const;
    // HOST (map packs' picture camera, --picture-camera): the player's skater and board not drawn (the map alone in the picture).
    void set_player_hidden(bool hidden);
    // ==== baked reflections ==== (tools/deck_viewer/main.cpp SKATE3_BAKE_REFLECTIONS) the bake's hooks: the map view drawn from the
    // next frame on; whether the world's textures round the stream focus have all streamed in; and, for play, the loaded world's
    // probe pack ("" none: render::VulkanRenderer::set_reflection_probes).
    void set_map_view(render::MapView);
    bool world_stream_settled() const;
    bool world_shaders_final() const; // render::VulkanRenderer::map_shaders_final
    void set_reflection_probes(const std::string& file);
    float shader_compile_progress() const; // ==== shader notice ==== render::VulkanRenderer::shader_compile_progress (-1: none)
    // ==== colour grade toggle ==== the map's colour cube on / off at once (Video Settings > Colour Grade; the LUT stays loaded)
    void set_colour_grade(bool enabled);

    // Camera: follow a published body (orbit with right-drag, wheel = distance), or free-fly.
    void follow(std::optional<std::uint32_t> stable_id);
    // Optional speed hint used to blend the low camera between its slow and fast chase shots.
    void set_follow_speed(float world_units_per_second);
    // Host-owned gameplay camera (the retail camera rig runs in the host): replaces the built-in low-follow approximation.
    // ==== world streaming ==== the stream focus (TU3: the local skater; the scene camera in scene-controlled cases). nullopt (the
    // default): the skater body (options.skater_body_id), else the followed body, else the camera.
    void set_stream_focus(std::optional<std::array<float, 3>>);
    // Replay-only presentation focus: camera and recorded skater, in world space. Empty restores gameplay streaming.
    void set_replay_stream_focus(std::optional<std::array<Vec3, 2>>);
    void set_gameplay_camera(const render::FreeFlyCamera&);
    // The camera one camera tick earlier at this frame's interpolation phase (the park post effects' motion blur, TU3
    // GetMatrixPrevious 827E1E30: research/park_editor/remaining.md 6.2.5). Call after set_gameplay_camera, which clears it; frames
    // without one fall back to the previous drawn frame (HOST).
    void set_gameplay_camera_previous(const render::FreeFlyCamera&);
    // ==== online ==== (HOST) the other players' boards this frame (their world matrices, board-root bind space -> world): each shades
    // the floor under it as the player's board does (the deck occlusion). Used for the frame they are set in and the next one only.
    void set_other_decks(std::vector<render::Mat4> boards);
    void set_board_steering(std::array<float,2> radians); // presentation copy of host drive inputs
    // Deck wobble sample (skeleton_output/wobble.rs): rolls the drawn deck about its
    // forward axis, moves it along the rolled up axis, and feeds board.rs truck tilt.
    void set_board_wobble(float tilt,float squish);
    // HOST: the board's trucks drawn as built, not leaned by its wheel bodies (a board held in a hand: the skater sets)
    void set_board_at_rest(bool at_rest);
    // Skinned character: joint names of the loaded model, and one bind-space ->
    // world matrix per joint (presentation copy; empty hides the character).
    std::vector<std::string> character_joint_names() const;
    std::vector<std::int32_t> character_joint_parents() const;
    std::vector<render::Mat4> character_joint_inverse_bind() const;
    void set_character_joint_poses(std::vector<render::Mat4>);
    // ==== demo files ==== poses recorded in another joint order (`names`: the recording's joint table, the Replay Editor's Load
    // Demo of a skater with another skeleton): each lands on the loaded model's joint of the same name; a joint the recording does
    // not have rides on its nearest ancestor that it has (as set_character_joint_poses' added joints do).
    void set_character_joint_poses_named(const std::vector<render::Mat4>& poses, const std::vector<std::string>& names);
    // ==== cigarette smoke ==== (HOST) the lit end of a prop worn at the lips (Dan Drehobl's cigarette, the only one): a part drawn with
    // an Equipment material ("Retail_Equipment...") whose every vertex rides a lip / mouth joint most; its point farthest from those
    // joints' bind positions, where the character is drawn now (its latest joint poses, world space). nullopt: the drawn character wears
    // none, or it is not posed (hidden). The part is looked up once per character model.
    std::optional<std::array<float, 3>> character_lip_prop_tip() const;
    // Living world actors (ViewerOptions::extra_actor_models, same order): the skin of each
    // instance and its joint poses (bind-space -> world per joint; empty hides it).
    std::size_t extra_actor_count() const;
    std::vector<std::string> extra_actor_joint_names(std::size_t instance) const;
    std::vector<std::int32_t> extra_actor_joint_parents(std::size_t instance) const;
    std::vector<render::Mat4> extra_actor_inverse_bind(std::size_t instance) const;
    // The bundle's bounds in its own (bind) space: minimum x, y, z, then maximum (a living-world vehicle's collision box).
    std::array<float, 6> extra_actor_bind_bounds(std::size_t instance) const;
    // ==== online ==== (board_wheel_spin.hpp) a bundle's bounds per pose slot (a rigid bundle's bodies; a skinned bundle's joints, each
    // vertex in the joint that weighs most on it): minimum x, y, z, then maximum, in its own space. A slot with no vertices has
    // minimum > maximum.
    std::vector<std::array<float, 6>> extra_actor_body_bounds(std::size_t instance) const;
    void set_extra_actor_poses(std::size_t instance, std::vector<render::Mat4> poses);
    // Its look: the colourise mask colours (i_colorize_red / i_colorize_blue) and the opacity. Instances of one bundle
    // share a look; the default is the identity (red, blue, opaque). Ignored while the instance has no pose (not drawn), so a
    // hidden instance never changes the look of a drawn one of the same bundle: set the pose first.
    void set_extra_actor_look(std::size_t instance, const std::array<float, 3>& red, const std::array<float, 3>& blue, float opacity);
    // ==== replay editor ==== what the actors are drawn with now, for the replay recording (replay/capture capture.hpp):
    // an instance's joint poses (empty while hidden), and every look slot (i_colorize_red, i_colorize_blue, opacity; the
    // layout set_extra_actor_look writes), which set_extra_actor_looks puts back.
    const std::vector<render::Mat4>& extra_actor_poses(std::size_t instance) const;
    std::vector<std::array<float, 12>> extra_actor_looks() const;
    void set_extra_actor_looks(const std::vector<std::array<float, 12>>& looks);
    // Create-A-Skater: the live i_customGraphic map per stamp zone (FrameParams::cas_graphics), held until changed.
    void set_cas_graphics(const std::array<render::FrameParams::CasGraphic, 5>&);
    // Create-A-Skater (DebugViewerOptions::live_character): the skinned character replaced in the running scene, as TU3 swaps
    // the CAS character's parts in place (no scene reload). `maps` are the character's own material maps (Retail_<slot>);
    // the set's scene lighting is applied to them here. Its joint table must start with the current one (new joints
    // appended); false (and nothing changed) otherwise. ==== Free Play characters ==== `board`: his own board replaces the
    // one on show too (the picker's in-place swap); it must be articulated like the loaded board.
    bool replace_character(assets::SkaterModel character, std::vector<assets::MaterialMap> maps,
                           std::optional<assets::SkaterModel> board = std::nullopt);
    const std::string& replace_refusal() const; // why the last replace_character returned false (empty: it did not, or no reason known)
    // ==== Free Play characters ==== a skater, his board and their material maps read as the scene's load reads them (the
    // bundles, then the game's own textures in place of their RGBA), for replace_character. Pure CPU: any thread.
    struct CharacterSwap { assets::SkaterModel character; std::optional<assets::SkaterModel> board; std::vector<assets::MaterialMap> maps; };
    CharacterSwap load_character_swap(const std::filesystem::path& character, const std::optional<std::filesystem::path>& board,
                                      const std::optional<std::filesystem::path>& material_maps,
                                      const std::optional<std::filesystem::path>& native_maps) const;
    // ==== online ==== (DebugViewerOptions::live_actor_looks) extra actor instances given other skaters in the running scene:
    // each `instance` takes `model` (a skinned skater, no board parts; `maps` its own material maps) in place of the bundle it
    // showed, its poses cleared (hidden until posed again; its joint table is the new model's). Every swap of one call
    // shares ONE rebuild of the scene's upload (the cost of replace_character), so pass all that are ready together.
    // False (and nothing changed) when the scene keeps no sources or a swap is not a skinned skater.
    // `keep_look`: the instance keeps its look slot (its colours and opacity, set_extra_actor_look) on the new model; else it has none
    // (==== PB Leaderboard ==== the see-through ghost wearing its demo's skater; the online puppets' swaps keep none).
    struct ActorSwap { std::size_t instance = 0; assets::SkaterModel model; std::vector<assets::MaterialMap> maps; bool keep_look = false; };
    bool replace_extra_actors(std::vector<ActorSwap> swaps);
    // The same character with new bind-space positions (morph weights changed): one per vertex, in the loaded order.
    bool set_character_positions(std::span<const std::array<float, 3>> positions);
    // ==== hex colours ==== (HOST) the character (and board) shown by replace_character recoloured without a rebuild: each patch's
    // words go into the uploaded copy of that material's native bank (kind 4) or PBR strip (kind 11), which is streamed to the GPU
    // (VulkanRenderer::stream_map_texture: inside the next frames, nothing waits). False (nothing changed) when a material or map
    // is not on show or a word is outside its map.
    bool patch_character_maps(std::span<const assets::MaterialMapPatch> patches);
    // Create-A-Skater: the dynamic shadows take the active cac_camera's rendering collection (csm_cas_*, csm_freeskate);
    // an unknown name restores rendering/cascade_shadowmap.
    void set_shadow_collection(std::string_view name);
    // HOST visual fallback (deck viewer --host-hands): the old relaxed finger curl.
    void set_character_hand_curl(float radians);
    // Presentation bounds only (e.g. placing the CAS preview on its set floor).
    std::optional<float> character_pose_min_y(const std::vector<render::Mat4>&) const;
    std::optional<float> board_pose_min_y(const render::TransformSnapshot&) const;
    // Diagnostic (deck viewer --foot-ik-trace): the drawn shoes against the drawn deck. Per shoe (left, right), the smallest height
    // in metres of its ankle-weighted and toe-weighted vertices over the deck's top surface below them; 9 = not over the deck.
    std::optional<std::array<std::array<float, 2>, 2>> sole_deck_gaps(const std::vector<render::Mat4>&, const render::TransformSnapshot&) const;
    std::optional<render::Mat4> board_root_bind() const;
    std::optional<std::uint32_t> followed() const;
    const render::FreeFlyCamera& camera() const;
    void set_camera(const render::FreeFlyCamera&);

    // Original collision (read-only) for host-side debug queries.
    const CollisionWorld& collision() const;
    bool has_collision() const; // a world is loaded (collision() may be called)
    // ==== object dropper ==== live props (research/OBJECT_DROPPER.md): replace all dynamic geometry / collision at once.
    void set_dynamic_props(std::span<const assets::SkateVertex> vertices, std::span<const std::uint32_t> indices, std::size_t caster_indices = ~std::size_t{0});
    // Vertices [first, first + n) of the last set_dynamic_props rewritten in place (render::VulkanRenderer::update_dynamic_prop_vertices);
    // false: not queued, call set_dynamic_props.
    bool update_dynamic_prop_vertices(std::uint32_t first, std::span<const assets::SkateVertex> vertices);
    // skate.Park item-state technique ranges (render::DynamicPropRanges) of the NEXT set_dynamic_props call only (the live park's
    // geometry writer sets them while appending; an upload without them draws every prop with the default technique).
    void set_dynamic_prop_ranges(const render::DynamicPropRanges&);
    // skate.Park editor item states: the `highlight` i_params[1] and the stencil edge pass (FrameParams::ParkItems), kept until changed.
    void set_park_items(const render::FrameParams::ParkItems&);
    // RenderMan+0x34786 = the current world's IsSkatePark (0C54AD24155E3220): 828A2D28 broadcasts it on the world load (message
    // 0x4B6965CE), 8279EBA0 stores it (and Presentation+0x2E658 = its negation, the DMO distance fade). FrameParams::ParkItems::skatepark
    // follows it every frame (the DMOs' `skatepark` / `default` technique, research/park_editor/remaining.md 6.2.3).
    void set_world_skatepark(bool);
    // `bodies`: CollisionWorld::set_dynamic's rigid-body ranges (the placed DMO props), moved in place by move_dynamic_collision.
    // HOST performance (research/PERFORMANCE.md): `wait` blocks until a worker that reads collision().asset() has finished; the next
    // set_dynamic_collision / move_dynamic_collision calls every pending wait first, so no change overlaps such a read.
    void hold_collision_changes(std::function<void()> wait);
    void set_dynamic_collision(std::vector<Triangle> triangles, std::vector<std::pair<std::uint32_t, std::uint32_t>> bodies = {});
    // The same with a tree built away from the frame (CollisionWorld::build_dynamic_tree: the park editor's fuser job), taken when it
    // matches the tree triangles (object-dropper 2026-12-04).
    void set_dynamic_collision(std::vector<Triangle> triangles, std::vector<std::pair<std::uint32_t, std::uint32_t>> bodies, const CollisionWorld::PrebuiltTree* prebuilt);
    bool move_dynamic_collision(std::uint32_t first, std::span<const Triangle> triangles); // CollisionWorld::move_dynamic
    std::optional<std::uint32_t> dropper_material_base(const std::string& object_name) const;
    // ==== career story ==== a challenge hull read with the world (DebugViewerOptions::mission_hulls): its geometry in world
    // space (vertex material ids are the hull's own, one-based: add material_base for the dynamic props), its collision
    // triangles (world space) and grind rails (world space). nullptr: not loaded / no geometry.
    struct MissionHull {
        std::string group;
        std::vector<assets::SkateVertex> vertices;
        std::vector<std::uint32_t> indices;
        std::vector<Triangle> collision;
        std::vector<assets::SkateRail> rails;
        std::uint32_t material_base = 0;
    };
    const MissionHull* mission_hull(std::string_view group) const;
    // ==== christmas ==== the world's material id of the decoration shell's material 0 (its material k is base + k); nullopt when the
    // shell was not merged (no pack, or no world). set_decorations replaces the decorations drawn (render::VulkanRenderer::upload_decorations).
    std::optional<std::uint32_t> decoration_material_base() const;
    // The world's material id of the trees' retail material (DebugViewerOptions::decoration_tree_texture); nullopt: not read.
    std::optional<std::uint32_t> decoration_tree_material() const;
    void set_decorations(std::span<const assets::SkateVertex> vertices, std::span<const std::uint32_t> indices,
                         std::span<const render::DecorationPart> parts);
    // ==== christmas ==== this frame's bulb cards: world-space triangles with UI textures, drawn with the ribbons (after them). Swapped:
    // the caller gets the previous frame's buffers back to fill again (thousands of cards a frame, no new allocation).
    void set_decoration_cards(std::vector<render::RibbonVertex>& vertices, std::vector<render::RibbonBatch>& batches);
    // skate.Park palette (DebugViewerOptions::park_palette): a model's geometry (model space, its own material ids) and the visual
    // map material id its first material got (a vertex's material = base + its own material id). nullptr / nullopt when absent.
    const assets::SkateMap* park_model(std::uint64_t arena) const;
    std::optional<std::uint32_t> park_material_base(std::uint64_t arena) const;
    static std::array<float, 2> park_tint_uv(std::array<float, 3> tint); // the vertex tint encoding map.frag decodes
    // Grind splines of a .skate map (its rails and WMET extensions, the inputs
    // of a static grind provider); empty for .s3collision maps.
    const std::vector<assets::SkateRail>& map_rails() const;
    const std::vector<assets::SkateExtension>& map_grind_extensions() const;

    // Host input. Viewer-reserved keys: WASD QE Shift Ctrl, 1-6, Z C G X R B O M V I P L,
    // [ ] J K F1 F2 F3 F, Esc, mouse. Free for the host: Space, N, T, Y, U, H, 7-9, 0,
    // F4-F12, arrows, Enter, Tab, and letters not listed above.
    bool key_pressed(int virtual_key) const; // went down this frame
    bool key_down(int virtual_key) const;
    // ==== replay studio ==== (HOST) the mouse for host UI (the reworked Replay Editor). In the game (debug_controls off) the viewer
    // takes nothing from the mouse, so the wheel and the right-button drag of this frame are the host's.
    struct MouseInput {
        std::optional<std::array<float, 2>> pointer; // UI units (720 high, the drawn image's width at that scale); nullopt off it
        bool left = false, middle = false, right = false; // held
        float wheel = 0.f;                    // notches this frame (+ = rolled away)
        float look_dx = 0.f, look_dy = 0.f;   // window pixels moved this frame with the right button held
        bool focused = false;                 // the game's window is the foreground window
        // ==== TAS tools ==== the cursor in the window's client pixels (nullopt: off it) and the window's size, for host UI drawn at
        // the window's own resolution (set_window_layout)
        std::optional<std::array<float, 2>> window_pointer;
        std::array<float, 2> window_size{};
    };
    MouseInput mouse_input() const;
    // ==== TAS tools ==== (HOST, docs/TAS.md) "Beside": the game picture shown in `game_area` of the window (0..1: x0, y0, x1, y1; its
    // aspect kept, the rest cleared to `clear`) and `ui` drawn over the whole window at its resolution (clip space of the window);
    // nullopt: the picture fills the window as before. Kept until changed. mouse_input's pointer follows the picture.
    void set_window_layout(std::optional<std::array<float, 4>> game_area, std::vector<render::UiVertex>, std::vector<render::UiBatch>,
                           std::array<float, 4> clear);
    // "Pop out": a second window with its own title bar (closing it does not end the game) the renderer presents `ui` into.
    // open_tool_window makes it (false: it cannot be shown); close_tool_window takes it away. tool_window_open: made and not closed by
    // the player (its close button).
    // `at`: where it was (tool_window_rect: screen pixels x, y, width, height), so it comes back there after a reload.
    bool open_tool_window(const std::wstring& title, int width, int height, std::optional<std::array<int, 4>> at = std::nullopt);
    void close_tool_window();
    bool tool_window_open() const;
    std::optional<std::array<int, 4>> tool_window_rect() const;
    void set_tool_window_ui(std::vector<render::UiVertex>, std::vector<render::UiBatch>, std::array<float, 4> clear);
    struct ToolWindowInput {
        std::optional<std::array<float, 2>> pointer; // client pixels (nullopt: off it)
        std::array<float, 2> size{};                 // its client size in pixels
        bool left = false, middle = false, right = false;
        float wheel = 0.f;                           // notches since the last call
        bool focused = false;                        // it is the foreground window
    };
    ToolWindowInput tool_window_input();
    bool tool_window_key_down(int virtual_key) const;
    bool tool_window_take_key_press(int virtual_key);
    void set_tool_window_text_input(bool);
    std::vector<assets::TextKey> consume_tool_window_text_keys();
    assets::TextClipboard tool_window_clipboard();
    bool take_key_press(int virtual_key); // a fresh press since the last take, kept until taken (a skipped frame or a second pump loses no press)

    // Appended to the window title (e.g. "tick 1200 | paused").
    void set_status(std::string);
    // HOST user exposure from the next frame on: linear scale 2^EV (1 = the retail image); see render::FrameParams::user_exposure.
    void set_user_exposure(float scale);
    // ==== Game Settings > Mods > Other ==== the frame-rate cap from the next frame on (0 = uncapped; F3 still switches a cap off and on),
    // and the scene's anti-aliasing: the sample count this renderer has, the most this GPU takes, and whether a renderer carried from
    // the last map (a shared_ptr<void> as share_renderer() gives it) has the level a request for `requested` samples means on this GPU.
    void set_max_frame_rate(float fps);
    float max_frame_rate() const;
    // ==== vsync switch ==== the renderer's present mode from the next frame on (VulkanRenderer::set_vsync).
    void set_vsync(bool on);
    bool vsync() const;
    // ==== resolution ==== (Video Settings > Resolution / Resolution Scale) the size the game draws at from the next frame on, kept for
    // the next maps' renderers too; and the window's own size (0 x 0 before the first swapchain).
    void set_render_resolution(const render::RenderResolution&);
    std::array<std::uint32_t, 2> output_size() const;
    std::uint32_t msaa_samples() const;
    std::uint32_t max_msaa_samples() const;
    static bool renderer_has_msaa(const std::shared_ptr<void>& carried, std::uint32_t requested);
    // ==== Killed It effect ==== the FxMatrix rows (ApplyFX_NEW of tKilledItEffect) and the blend (0 = off); see render::FrameParams.
    void set_killed_it_effect(const std::array<std::array<float, 4>, 3>& rows, float mix);
    // ==== cheat codes ==== zombie mode's picture, on until set false (research/CHEAT_CODES.md "Zombie filter"). TU3 (RECOVERED):
    // PostFX 0x827F4D28 picks the post-effect set 0x113E | 0x2000 while IsZombieMode (the Replay Editor's pass list instead of the
    // open world's fast uber: FrameParams::ice_postfx), and VisualFX_Animation 0x827F5450 (0x827F6680: the mask's bit 0x2000)
    // replaces the default grade's FxMatrix rows with ApplyFX_NEW 0x827F13D8 of db.big post_fx / colour_matrix_zombiemode, near
    // and far, with no blend or fade. The Hall of Meat, Kill It, success and failure grades come before it in that function.
    void set_zombie_look(bool on);
    // ==== Hall of Meat ==== the local skater's bail while the Hall of Meat visuals are on, until set to none (hom_visuals.hpp works it
    // out; research/ONLINE_HOM_DEATHRACE.md 9): the picture's grade, edge flash and pinch, and the hurt bones over it.
    struct HomBail {
        float effect = 0.f, flash = 0.f;                         // 0..1
        std::vector<std::optional<std::array<float, 3>>> bones;  // set_hom_skeleton's model, by material: its colour, none = not drawn
    };
    void set_hom_bail(std::optional<HomBail> bail);
    // The bones' model, skinned with the shown character's joints by name, and its diffuse in upload_ui_textures' table.
    void set_hom_skeleton(std::shared_ptr<const assets::SkaterModel> model, std::uint32_t texture);
    // The presentation clock for the NEXT frame: the 60 Hz sim frame count and the interpolation fraction the drawn poses use. TU3's
    // Sk8::WorldPresentation::Update 0x82791628 steps g_fAnimationTime (the UV scroll of scrollincandescent materials, the water) by its
    // change (research/UV_SCROLL_TICKER.md). Without it the viewer steps the time by the frame's real time (HOST).
    void set_presentation_clock(std::uint32_t frame, float fraction);

    // Frontend integration: decoded original RX2 textures and authored APT batches.
    void upload_ui_textures(std::span<const assets::SkateTexture>);
    void set_ui_frame(std::vector<render::UiVertex>, std::vector<render::UiBatch>);
    void set_world_ribbons(std::vector<render::RibbonVertex>, std::vector<render::RibbonBatch>); // visual-indicator ribbons (world space)
    // Retail particles (research/PARTICLES.md): RibbonProgram::particle batches, drawn in the ribbon pass BEFORE the world ribbons
    // (TU3 RenderMan 0x827FF7D0 draws the particles 0x82799418 before the VI ribbons 827AFC80). Kept until changed.
    void set_particles(std::vector<render::RibbonVertex>, std::vector<render::RibbonBatch>);
    // The skate.Park axis gizmo (FrameParams::park_gizmo: end of the scene pass, depth tested and written), kept until changed.
    void set_park_gizmo(std::vector<render::RibbonVertex>);
    // The constant blocks of the RibbonBatch::spline_block ribbons (FrameParams::ribbon_splines), kept until changed.
    void set_ribbon_splines(std::vector<render::SplineBlock>);
    // HOST (Neon Indicators): this frame's glowing tubes along centre lines (render/ui.hpp NeonPath).
    void set_neon_paths(std::vector<render::NeonPath>);
    // The skate.Park ribbon labels (FrameParams::park_labels: after the gizmo, depth tested and written), kept until changed.
    void set_park_labels(std::vector<render::LabelVertex>);
    void set_screen_blur(const render::ScreenBlur&); // FE background blur under the UI

    // Last left-click collision hit (inspection raycast, one-sidedness ignored).
    void set_preview_visible(bool);
    bool character_pose_ready() const;
    std::optional<render::GlowPaintHit> pick_paint_texture(const render::Ray&) const;

    // Capture the next frame's internal render image to a PNG.
    void request_screenshot(std::filesystem::path);
    // Capture the next frame's internal render image into memory; the callback runs once that frame is drawn.
    // `without_ui`: that one frame is drawn (and presented) with no UI layer and no screen blur: the scene alone (the
    // career photo of a magazine cover challenge; HOST, TU3 renders the photo into its own target).
    // `reflect_cube` (==== baked reflections ====): the capture also holds the renderer's live reflection cube (Capture::cube).
    void request_capture(std::function<void(const render::Capture&)>, bool without_ui = false, bool reflect_cube = false);
    // ==== demo render ==== offline rendering (a demo played into a video, replay/demo video_writer.hpp): every frame is
    // `frame_seconds` long whatever the clock says (no frame cap, no hidden-run cap: a slow PC just takes longer), the world's
    // textures are waited for instead of arriving over the next frames, and each presented frame's internal image goes to `sink`
    // (without_ui: the scene alone). frame_seconds <= 0 ends it.
    void set_offline_render(double frame_seconds, std::function<void(const render::Capture&)> sink, bool without_ui = false);
    // ==== skater photo ==== (research/CAS_SKATER_PHOTO.md) the next frame also draws TU3's photo OFF SCREEN (its own target at the
    // internal image's size, VulkanRenderer::draw_offscreen; TU3: RenderMan +664): the skater and board only (no map, UI, ribbons,
    // shadows or post effects), cleared to `clear_colour` with `backdrop` (world-space UI-textured triangles) drawn first, with the
    // camera and pose the host set. `done` receives the image; then the photo frame is cleared (one shot). That frame presents
    // nothing: the window keeps its last presented frame.
    struct PhotoFrame {
        std::array<float, 3> clear_colour{};
        std::vector<render::RibbonVertex> backdrop;
        std::function<void(const render::Capture&)> done;
        // ==== Cosmetic Builder ==== (HOST) a thumbnail cut-out: the skater / the board left out, and `matte`: the photo drawn
        // twice in this frame, on black and on white (no backdrop): the capture's alpha is the coverage (1 - (white - black)) and
        // its colour the black draw un-premultiplied by it.
        bool skater = true, board = true, matte = false;
    };
    void set_photo_frame(std::optional<PhotoFrame>);
    // ==== Cosmetic Builder ==== (HOST diagnostic, --cosmetic-thumbnail-export) keep a copy of the player's merged model (its
    // materials and textures) from the next character rebuild on; then write the posed board and / or skater as it was last
    // skinned to DIR/model.obj + model.mtl + tex<n>.png (world space, the game's axes: y up), for setting up the picture's camera
    // in Blender (tools/blender/cosmetic_picture_cameras.py). False when there is nothing to write.
    void keep_scene_for_export(bool);
    bool export_posed_obj(const std::filesystem::path& dir, bool board, bool character) const;
    // ==== blend export ==== (options.blend_export) the frame just drawn is a video frame: its camera, the world triangles its cull
    // drew and the posed player are recorded. finish_blend_export writes the folder and runs Blender on it: the summary lines, the
    // .blend's path last; throws with the reason.
    void blend_export_frame();
    std::vector<std::string> finish_blend_export(unsigned fps, unsigned width, unsigned height, const std::string& name,
                                                 const std::filesystem::path& blender = {});
    // ==== replay-camera-menu ==== the Replay Editor's look for the NEXT frame only (the host sets it every frame the editor shows the
    // take; research/REPLAY_EDITOR_SKATE_CREATE.md 7). TU3 with ICELITE::EditorOn: post-effect set 4414 (FrameParams::ice_postfx);
    // SetParameters 0x827F3D20's ICE branch builds the colour matrix with ApplyFX_NEW from the post-fx block the channels override
    // (ICELITEUserChannelBrightness / Contrast / Saturate::UpdateFrameEnd while the interval's *_OVERRIDE is on); the tint quad
    // 0x827FE770; Green Screen and the visibility flags (RenderMan +0x347AC / +0x347B4, draw predicate 0x827F9D40, green quad 0x827FE8D8).
    struct ReplayLook {
        std::optional<float> brightness_near, brightness_far; // elements 56 / 55 (the keyed value, -1..1)
        std::optional<float> contrast_near, contrast_far;     // 59 / 57 (with the midpoints 60 / 58)
        float midpoint_near = 0.5f, midpoint_far = 0.5f;
        std::optional<float> saturate;                        // 64 (the near intensity: the far matrix uses it too, 0x827F4384)
        std::optional<std::array<float, 4>> tint;             // 65, 66, 69, 68 = R, G, B, A (0..1)
        // ICE (full) takes: ICEUserChannelTint's near / far colours, the colour matrices' modulate (Party Play's intro NIS)
        std::optional<std::array<float, 3>> modulate_near, modulate_far;
        bool green_screen = false, player_visible = true;
        // ==== Party Play ==== an NIS take (research/PARTY_PLAY.md section 13): TU3's fisheye final pass (PostFX+3420 4414 while an NIS
        // runs: postfx_basictex_fisheyePS with postfx/main's warp and the vignette_gradient), and ICEUserChannelBloom's live values
        // (+0x94 threshold, +0x98 intensity; ICE defaults 1.4 / 0.5) where the take's bloom channel is on.
        bool fisheye = false;
        std::optional<float> bloom_threshold, bloom_intensity;
    };
    void set_replay_look(std::optional<ReplayLook>);
    // ==== cameraman ==== Game Settings > Cameraman (ProfileBackEnd +0xA5): while on, TU3's PostFX 0x827F4D28 picks post-effect set
    // 4414 in play, whose bits 0x20 / 0x1000 draw the fisheye final pass (the Party Play intro's lens: postfx/main's warp and the
    // vignette_gradient edge). Kept until changed; not over a skater photo.
    void set_cameraman(bool);
    // ==== replay studio ==== (HOST) the reworked Replay Editor's look for the NEXT frame only (render::FrameParams::replay_fx: the
    // editor's colour, lens and film pass), and its LUT / overlay picture (kept until replaced; nullptr = none).
    void set_replay_fx(std::optional<render::FrameParams::ReplayFx>);
    // ==== Realistic Mod ==== HOST: x the bloom's medium / fine contributions (post_fx/bloom 0.1 / 0.5: Krinsher's "Bloom", "Lens Flare"),
    // every frame until changed. 1 / 1 = the game's.
    void set_host_bloom(float medium, float fine);
    // ==== Realistic Mod ==== HOST: x the fisheye pass's three warp constants (postfx/main 0.72 / 0.9 / 1.0: Krinsher's "Cameraman Lens
    // FOV", "Cameraman Lens Distortion", "Cameraman Fisheye"). 1 / 1 / 1 = the game's.
    void set_host_lens(float lens_fov, float distortion, float fisheye);
    void set_replay_fx_textures(const assets::SkateTexture* lut, const assets::SkateTexture* overlay);
    // While held, frames update as usual but draw and present nothing (the window keeps its last presented frame). The photo host
    // holds it while the photo's camera and pose stand in for the scene's, so they are never shown.
    void set_presentation_held(bool);
    float render_aspect() const; // internal image width / height (the projection's aspect)
    // Replace the pixels of an uploaded UI texture slot (zero-based, same dimensions).
    void update_ui_texture(std::uint32_t slot, const assets::SkateTexture&);
    void request_close();

    std::uint64_t presented_frames() const;
    // The world position of a body of the published snapshot (the board: options.board_body_id), nullopt when it has none.
    std::optional<std::array<float, 3>> body_position(std::uint32_t stable_id) const;
    double frames_per_second() const;
    std::uint64_t validation_messages() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace skate3::viewer

