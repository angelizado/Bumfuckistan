#include "skate3/viewer/debug_viewer.hpp"
#include "skate3/viewer/custom_map_world.hpp" // ==== custom maps ====
#include "skate3/viewer/blend_export.hpp" // ==== blend export ====
#include "skate3/io/long_path.hpp"
#include "skate3/game_files.hpp"
#include "skate3/assets/world_cull.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/skate_it_world.hpp"
#include "skate3/assets/skate2_world.hpp" // ==== skate 2 world ====
#include "skate3/assets/skate2_grade.hpp" // ==== skate 2 world ====
#include "skate3/assets/apt_renderer.hpp"
#include "skate3/assets/skate_map.hpp"
#include "skate3/assets/skater_model.hpp"
#include "skate3/assets/full_character.hpp" // ==== full characters ==== the retarget of a skeleton of its own
#include "skate3/assets/ropa.hpp" // ==== cloth / hair ==== TU3 ROPA (research/CLOTH_HAIR.md)
#include "skate3/render/animation_time.hpp"
#include "skate3/render/collision_mesh.hpp"
#include "skate3/park_collision.hpp"
#include "skate3/render/gizmos.hpp"
#include "skate3/render/png_writer.hpp"
#include <set>
#include <fstream>
#include "skate3/render/shadows.hpp"
#include "skate3/render/visual_map.hpp"
#include "retail_shadows.hpp"
#include "retail_world.hpp"
#include "character_scene_lighting.hpp"
#include "skate3/viewer/scene_sun.hpp"
#include "skate3/assets/game_data.hpp"
#include "skate3/assets/park_models.hpp"
#include "skate3/assets/world_texture_stream.hpp"
#include "skate3/assets/world_district.hpp"
#include "skate3/assets/world_art.hpp"
#include "skate3/assets/custom_cosmetics.hpp" // (decode_image_memory)
#include "skate3/assets/cas_originals.hpp"
#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/host_lamps.hpp" // HOST mod Street Lamps
#include <mutex>
#include <sstream>
#include <deque>
#include <limits>
#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/cas_set.hpp" // ==== Create-A-Skater ==== the character-creator set from miscload.big
#include "skate3/assets/trick_guide.hpp" // ==== trick guide ==== the trick guide stage from miscload.big
#include "win32_window.hpp"
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <windows.h>
#include <psapi.h>
#include <share.h>
#include <algorithm>
#include <atomic>
#include <bit>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <exception>
#include <execution>
#include <future>
#include <source_location>
#include <thread>
#include <chrono>
#include <cmath>
#include <map>
#include <numeric>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <unordered_map>
#include "skate3/render/host_sky.hpp"
// HOST mod (render/host_sky.hpp): while a custom HDRI sky's sun lights the scene (Dynamic Lighting + Sky Lighting), the shadow fits
// (cascades, static world-shadow map, park set) use its direction instead of the location's sun_position.
template <class V> static V host_shadow_sun(V retail) {
    const auto l = skate3::render::host_lighting();
    if (!l.sun_from_sky) return retail;
    V v = retail;
    v.x = l.sky_sun_dir[0];
    v.y = l.sky_sun_dir[1];
    v.z = l.sky_sun_dir[2];
    return v;
}

namespace skate3::viewer {
using namespace skate3::render;

namespace {
// ==== CE billboards ==== (HOST, user 2026-12-18: "swap some billboard to show our skate 3 community edition logo and text on this with a
// black bg, do it randomly across skate 1/2/3", then "i only want it to show up sometimes", 12-19 "more like 30-40%", "always on that one") About 35% of ad boards, the same ones every load
// (no minimum), show the Community Edition logo on black (assets/art/world, built into the exe) at the ad's shape; the rest keep their ad.
// The ads are the games' own ad slots: Skate 3's content/world/AssetList_AdInventory.bin (DownTown's two are in no district) plus DownTown's own boards, Skate 2's
// and Skate 1's "massive_ad" textures. Skate 1 and 2 ids share one numbering, so each game has its own list. A board is an ad's
// triangles within 6 m of each other facing the same way (its proxy world copy included, so far and near agree); a picked board's
// triangles take a copy of their material whose ad slot is the logo (a texture of its own: the Tex stream keeps streaming the ad's).
// A board sharing corners with one not picked is left as it is. SKATE3_CE_BILLBOARDS=all (test aid): every board, with where it is.
void ce_billboards(assets::SkateMap& map, bool skate1, bool skate2) {
    // (DownTown's boards are plain art, found by look 2026-12-19: Lethal Targets, Port Carverton, Stranded Again, Break Trip,
    // Suds & Buds, the market kiosk poster, the tall T-Mobile board)
    static constexpr std::array<std::string_view, 14> skate3_ads{"0x2c70170a000700aa", "0x2c70170a000700ac", "0x2c70170a000700ad",
        "0x2c70170a001d0175", "0x2c70170a001d0176", "0x2c70170a001d0178", "0x2c70170a001d0179",
        "0x2c70170a000d01af", "0x2c70170a000d01b0", "0x2c70170a000d01b1", "0x2c70170a000d01b2", "0x2c70170a001d0183",
        "0x2c70170a000d01a6", "0x3ff6922d67e7f4d1"};
    // (not obj_sign_ad_tmobileall_01_d 0x000072d803e3870a: an atlas, its posters sample parts of it; nor
    // obj_other_massbillboard_01_ad_d 0x000064f003e3870a: 32 x 64, the boards' frames)
    static constexpr std::array<std::string_view, 4> skate2_ads{"0x000072a203e3870a", "0x000072a303e3870a", "0x000072a403e3870a",
        "0x000072a503e3870a"}; // ad_massive_ad_h_01, v_01 .. v_03
    static constexpr std::array<std::string_view, 2> skate1_ads{"0x00003c2503e3870a", "0x00003c2603e3870a"}; // massive_ad_records / _regs
    const std::span<const std::string_view> ads = skate1 ? std::span<const std::string_view>(skate1_ads)
                                                : skate2 ? std::span<const std::string_view>(skate2_ads) : std::span<const std::string_view>(skate3_ads);
    std::vector<int> ad_of_texture(map.textures.size() + 1, -1); // one-based texture -> its place in `ads`
    for (std::size_t i = 0; i < map.textures.size(); ++i)
        if (const auto at = std::find(ads.begin(), ads.end(), map.textures[i].name); at != ads.end()) ad_of_texture[i + 1] = static_cast<int>(at - ads.begin());
    std::vector<int> ad_of_material(map.materials.size() + 1, -1); // one-based material -> the ad it shows
    for (std::size_t m = 0; m < map.materials.size(); ++m)
        for (const auto slot : map.materials[m].textures)
            if (slot && slot < ad_of_texture.size() && ad_of_texture[slot] >= 0) ad_of_material[m + 1] = ad_of_texture[slot];
    struct Board { int ad; std::array<double, 4> at{}; std::array<double, 3> facing{}, lo{1e30, 1e30, 1e30}, hi{-1e30, -1e30, -1e30};
                   std::vector<std::pair<std::size_t, std::uint32_t>> triangles; bool shared = false; };
    std::vector<Board> boards;
    std::vector<std::int32_t> owner;
    const auto& g = map.geometry;
    for (std::size_t t = 0; t + 2 < g.indices.size(); t += 3) {
        const auto material = g.vertices[g.indices[t]].material; // (all three corners share it)
        if (material >= ad_of_material.size() || ad_of_material[material] < 0) continue;
        if (owner.empty()) owner.assign(g.vertices.size(), -1);
        std::array<double, 3> centre{}, normal{};
        for (int c = 0; c < 3; ++c)
            for (int a = 0; a < 3; ++a) centre[a] += g.vertices[g.indices[t + c]].position[a] / 3, normal[a] += g.vertices[g.indices[t + c]].normal[a];
        const int ad = ad_of_material[material];
        auto board = boards.end();
        for (int c = 0; c < 3 && board == boards.end(); ++c) // a board it shares a corner with (DownTown's 19 m boards are wider than 6 m)
            if (const auto o = owner[g.indices[t + c]]; o >= 0 && boards[o].ad == ad) board = boards.begin() + o;
        if (board == boards.end())
            board = std::find_if(boards.begin(), boards.end(), [&](const Board& b) {
                double d = 0, dot = 0;
                bool inside = true; // (within the board's box: its proxy copy)
                for (int a = 0; a < 3; ++a)
                    d += std::pow(b.at[a] / b.at[3] - centre[a], 2), dot += b.facing[a] * normal[a], inside = inside && centre[a] > b.lo[a] - 1 && centre[a] < b.hi[a] + 1;
                return b.ad == ad && (d < 36 || inside) && dot > 0;
            });
        if (board == boards.end()) board = boards.insert(boards.end(), Board{ad});
        for (int a = 0; a < 3; ++a) board->at[a] += centre[a], board->facing[a] += normal[a];
        for (int c = 0; c < 3; ++c)
            for (int a = 0; a < 3; ++a)
                board->lo[a] = std::min<double>(board->lo[a], g.vertices[g.indices[t + c]].position[a]), board->hi[a] = std::max<double>(board->hi[a], g.vertices[g.indices[t + c]].position[a]);
        board->at[3] += 1;
        board->triangles.emplace_back(t, material); // (its material as loaded: a corner it shares may be re-pointed first)
        const auto id = static_cast<std::int32_t>(board - boards.begin());
        for (int c = 0; c < 3; ++c) {
            auto& o = owner[g.indices[t + c]];
            if (o >= 0 && o != id) boards[o].shared = boards[id].shared = true;
            o = id;
        }
    }
    if (boards.empty()) return;
    // ==== CE billboards ==== custom art: gamedata/ce_billboard_wide.png / ce_billboard_tall.png next to the exe override the
    // built-in pictures (launcher Settings > Billboards). No rebuild needed — drop PNGs in gamedata/ and restart.
    static const auto load_billboard = [](const char* name) -> std::optional<assets::SkateTexture> {
        wchar_t module[32768];
        const DWORD n = GetModuleFileNameW(nullptr, module, static_cast<DWORD>(std::size(module)));
        if (n && n < std::size(module)) {
            const auto external = std::filesystem::path(module).parent_path() / "gamedata" / name;
            std::error_code ec;
            if (skate3::io::is_regular_file(external, ec)) {
                if (auto tex = assets::decode_image_file(external)) {
                    std::cout << "CE_BILLBOARD custom art: " << external.filename().string() << "\n";
                    return tex;
                }
                std::cout << "CE_BILLBOARD " << external.filename().string() << " does not decode, using built-in\n";
            }
        }
        return assets::decode_image_memory(assets::world_art_file(name));
    };
    static const auto wide = load_billboard("ce_billboard_wide.png");
    static const auto tall = load_billboard("ce_billboard_tall.png");
    if (!wide || !tall) { std::cout << "CE_BILLBOARD the built-in pictures do not decode\n"; return; }
    static const bool every = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_CE_BILLBOARDS") == 0 && e && std::string_view(e) == "all"; std::free(e); return on; }();
    // a board's key is a hash of where it is (whole metres); the 35% with the lowest keys show the logo, the same ones every load
    const auto key = [](const Board& b) {
        std::uint64_t h = std::uint64_t(b.ad);
        for (int a = 0; a < 3; ++a) { // (splitmix64 steps)
            h += std::uint64_t(std::llround(b.at[a] / b.at[3])) + 0x9e3779b97f4a7c15ull;
            h = (h ^ (h >> 30)) * 0xbf58476d1ce4e5b9ull;
            h = (h ^ (h >> 27)) * 0x94d049bb133111ebull;
            h ^= h >> 31;
        }
        return h;
    };
    std::vector<std::uint64_t> keys;
    for (const auto& b : boards) if (!b.shared) keys.push_back(key(b));
    const std::size_t cut = (keys.size() * 7 + 10) / 20;
    if (cut < keys.size()) std::nth_element(keys.begin(), keys.begin() + std::ptrdiff_t(cut), keys.end());
    const std::uint64_t below = cut < keys.size() ? keys[cut] : ~0ull;
    const auto picks = [&](const Board& b) { return key(b) < below; };
    std::vector<std::uint32_t> logo(ads.size(), 0);      // an ad's logo texture (one-based), made on first use
    std::map<std::uint32_t, std::uint32_t> copies;       // material -> its copy showing the logo
    std::size_t picked = 0;
    for (const auto& b : boards) {
        if (b.shared || (!every && !picks(b))) continue;
        ++picked;
        if (!logo[b.ad]) {
            const auto ad = std::find_if(map.textures.begin(), map.textures.end(), [&](const auto& t) { return t.name == ads[b.ad]; });
            const std::uint32_t w = ad->width ? ad->width : 512, h = ad->height ? ad->height : 256;
            auto ce = assets::letterboxed(w >= h ? *wide : *tall, w, h);
            ce.name = std::string(ads[b.ad]) + "@ce";
            ce.colour_space = ad->colour_space;
            map.textures.push_back(std::move(ce));
            logo[b.ad] = static_cast<std::uint32_t>(map.textures.size());
        }
        for (const auto& [t, material] : b.triangles) {
            auto [copy, first] = copies.try_emplace(material, 0);
            if (first) {
                auto shown = map.materials[material - 1];
                const auto swap = [&](std::uint32_t& slot) { if (slot && slot < ad_of_texture.size() && ad_of_texture[slot] >= 0) slot = logo[ad_of_texture[slot]] ? logo[ad_of_texture[slot]] : slot; };
                for (auto& slot : shown.textures) swap(slot);
                if (shown.retail) for (auto& binding : shown.retail->bindings) swap(binding.texture);
                map.materials.push_back(std::move(shown));
                copy->second = static_cast<std::uint32_t>(map.materials.size());
                // the world input bank (retail_world.cpp __native_world_inputs, 96 words a material by number): the copy's row is the original's
                if (const auto bank_id = map.materials.back().native_world_params;
                    bank_id && bank_id <= map.textures.size() && map.textures[bank_id - 1].name == "__native_world_inputs" && map.textures[bank_id - 1].width) {
                    auto& bank = map.textures[bank_id - 1];
                    constexpr std::size_t words = 96;
                    if (const std::size_t need = std::size_t(copy->second) * words * 4; bank.rgba.size() < need) {
                        bank.height = static_cast<std::uint32_t>((need / 4 + bank.width - 1) / bank.width);
                        bank.rgba.resize(std::size_t(bank.width) * bank.height * 4);
                    }
                    std::copy_n(bank.rgba.begin() + std::ptrdiff_t(material - 1) * words * 4, words * 4, bank.rgba.begin() + std::ptrdiff_t(copy->second - 1) * words * 4);
                    for (std::size_t k = 32; k < 48; ++k) { // words 32..: the row's textures (retail_world.cpp: diffuse, lightmap ...), the native programs read these
                        auto* p = bank.rgba.data() + ((std::size_t(copy->second) - 1) * words + k) * 4;
                        std::uint32_t texture = std::uint32_t(p[0]) | std::uint32_t(p[1]) << 8 | std::uint32_t(p[2]) << 16 | std::uint32_t(p[3]) << 24;
                        swap(texture);
                        for (int j = 0; j < 4; ++j) p[j] = static_cast<std::uint8_t>(texture >> (8 * j));
                    }
                }
            }
            for (int c = 0; c < 3; ++c) map.geometry.vertices[g.indices[t + c]].material = copy->second;
        }
        if (every) {
            const double len = std::max(1e-9, std::hypot(b.facing[0], b.facing[1], b.facing[2]));
            std::cout << "CE_BILLBOARD " << ads[b.ad] << " at " << b.at[0] / b.at[3] << ',' << b.at[1] / b.at[3] << ',' << b.at[2] / b.at[3] << " facing "
                      << b.facing[0] / len << ',' << b.facing[1] / len << ',' << b.facing[2] / len << '\n';
        }
    }
    std::cout << "CE_BILLBOARD " << picked << " of " << boards.size() << " ad boards show the logo this time\n";
}
GlowPaintLayers enhance_all_mart_signs(assets::SkateMap& map, assets::WorldTextureStream& stream) {
    // The All Mart storefront atlas, the shop's Open neon, two supplementary sign atlases, and the mall banners.
    constexpr std::array<std::pair<std::string_view,float>,5> signs{{
        {"0x2c70170a000d0195",.67f},{"0x2c70170a000700c9",.78f},
        {"0x2c70170a001d0186",.62f},{"0x2c70170a001d0187",.70f},{"0x2c70170a000d01b7",.44f}
    }};
    constexpr float automatic_glow_scale = .8f;
    constexpr std::string_view storefront = signs.front().first;
    // Pres only has a 64 x 64 copy of the storefront atlas. Pin its Tex copy for close-ups,
    // including freecam or replay shots taken while the skater is outside this part of the map.
    stream.set_focus(-446.f,476.f);
    stream.load_focus_blocking(std::chrono::milliseconds(1100));
    auto detail = stream.current();
    if (std::none_of(detail.begin(),detail.end(),[&](const auto& c) { return c.key == storefront; })) {
        stream.set_focus(-449.f,552.f);
        stream.load_focus_blocking(std::chrono::milliseconds(700));
        auto nearby = stream.current();
        detail.insert(detail.end(),std::make_move_iterator(nearby.begin()),std::make_move_iterator(nearby.end()));
    }
    // Some of these textures are shared with other Downtown blocks. Only the mall materials use the sharper copies.
    std::vector<bool> inside(map.materials.size(),false);
    for (const auto& v : map.geometry.vertices) {
        const auto& p = v.position;
        if (v.material && v.material <= inside.size() &&
            p[0] >= -485.f && p[0] <= -358.f && p[1] >= 5.f && p[1] <= 35.f && p[2] >= 374.f && p[2] <= 602.f)
            inside[v.material-1] = true;
    }
    GlowPaintLayers glow;
    std::map<std::uint32_t,std::uint32_t> enhanced;
    for (std::size_t i = 0; i < map.materials.size(); ++i) {
        auto& material = map.materials[i];
        const auto source = material.textures[0];
        if (!inside[i] || !source || source > map.textures.size()) continue;
        const auto& texture = map.textures[source-1];
        const auto sign = std::find_if(signs.begin(),signs.end(),[&](const auto& item) { return item.first == texture.name; });
        if (sign == signs.end()) continue;
        const auto [cached,first_use] = enhanced.try_emplace(source,0);
        auto& target = cached->second;
        if (first_use) {
            const assets::GpuTexture* high = nullptr;
            for (const auto& candidate : detail)
                if (candidate.key == texture.name && candidate.high &&
                    candidate.high->width >= texture.width && candidate.high->height >= texture.height &&
                    (!high || candidate.high->width*std::uint64_t(candidate.high->height) > high->width*std::uint64_t(high->height)))
                    high = candidate.high.get();
            try {
                auto upgraded = texture;
                if (auto mask = refine_sign_texture(upgraded,high,sign->second * automatic_glow_scale)) {
                    upgraded.name += "@all-mart";
                    glow.emplace(upgraded.name,std::move(mask));
                    std::cout << "ALL_MART_SIGN " << texture.name << " source " << (high ? "Tex" : "resident")
                              << " display " << upgraded.width << 'x' << upgraded.height << '\n';
                    map.textures.push_back(std::move(upgraded));
                    target = static_cast<std::uint32_t>(map.textures.size());
                }
            } catch (const std::exception& e) {
                std::cout << "ALL_MART_SIGN " << texture.name << ": " << e.what() << '\n';
            }
        }
        if (!target) continue;
        material.textures[0] = target;
        if (material.retail) for (auto& binding : material.retail->bindings)
            if (binding.texture == source) binding.texture = target;
    }
    return glow;
}

// ==== world streaming ==== HOST test switch: SKATE3_MODEL_TEXTURES_RGBA=1 keeps the character / board bundles' and the park /
// dropper models' textures as RGBA (the path before they used the game's originals), for A/B comparisons.
bool model_textures_rgba() {
    static const bool on = [] {
        char* v = nullptr; std::size_t n = 0;
        const bool set = _dupenv_s(&v, &n, "SKATE3_MODEL_TEXTURES_RGBA") == 0 && v && *v && *v != '0';
        std::free(v);
        return set;
    }();
    return on;
}
// ==== skate.Park ==== a park model: from the game data (DebugViewerOptions::park_models) when it holds the model (arena 0 = the id
// the path's stem names, "0x<arena id>"), else the converted .skate at `path` (HOST fallback). decode_textures false: a model only
// its rails / collision are taken from (a live park piece the host draws from the palette).
assets::SkateMap load_park_object_model(const DebugViewerOptions& options, const std::filesystem::path& path, std::uint64_t arena,
                                        bool decode_textures) {
    if (!arena) {
        const auto stem = path.stem().string();
        if (stem.size() == 18 && stem.compare(0, 2, "0x") == 0) try { arena = std::stoull(stem.substr(2), nullptr, 16); } catch (const std::exception&) {}
    }
    if (arena && options.park_models && options.park_models->has_model(arena)) {
        assets::ParkModelOptions load; load.decode_textures = decode_textures; load.render_only_collision = true;
        load.original_textures = decode_textures && !model_textures_rgba(); // ==== world streaming ==== the stored format and mips, not RGBA
        return options.park_models->load(arena, load).map;
    }
    assets::SkateLoadOptions load; load.render_only_collision = true; load.decode_textures = decode_textures;
    return assets::load_skate_map(path, load);
}
// Pose slots of a rigid bundle (living world extra actor): one per owning body.
std::size_t rigid_body_count(const assets::SkaterModel& model) {
    std::size_t count = 0;
    for (const auto body : model.rigid_bodies) count = std::max<std::size_t>(count, static_cast<std::size_t>(body) + 1);
    return count;
}
const char* const filter_names[] = {"none", "surface", "group", "mesh"};

void print_controls() {
    std::cout <<
        "Controls (debug camera only - not player movement):\n"
        "  RMB drag look/orbit | WASD move | Q/E down/up | Shift x5 | Ctrl x0.2 | wheel speed / follow distance\n"
        "  LMB pick triangle (prints surface/group/mesh/edges/sidedness)\n"
        "  1-6 collision colour: shaded surface group mesh sidedness edges | Z wire off/overlay/only\n"
        "  I isolate picked surface/group/mesh | O clear isolation\n"
        "  C collision on/off | G gizmos on/off | X gizmos x-ray | J board shadow (deck AO) | K dynamic shadows | R spawn view | B overview\n"
        "  F follow first/last published body on/off\n"
        "  L cycle camera: low -> standard follow -> free -> low\n"
        "  F3 frame-rate cap (--max-frame-rate) on/off | Alt+Enter borderless window on/off\n"
        "  M visual map on/off | V map view lit/albedo/lightmap/material/decal | [ ] basic exposure\n"
        "  P screenshot (internal render image, unscaled) | F1 help | Esc quit\n";
}

std::wstring widen(const std::string& s) { return {s.begin(), s.end()}; }

// F1 in the game (debug_controls off): hide / show the console window the launcher opened, without taking focus from the game.
// The state is kept here: under Windows Terminal GetConsoleWindow is a pseudo window whose visibility does not read back.
void toggle_console_window() {
    static bool hidden = false;
    const HWND console = GetConsoleWindow();
    if (!console) return;
    hidden = !hidden;
    ShowWindow(console, hidden ? SW_HIDE : SW_SHOWNOACTIVATE);
    std::cout << "CONSOLE " << (hidden ? "hidden" : "shown") << " (F1)\n";
}

Mat4 skater_view_projection(const Mat4& view_projection, const BodyTransform& body, QuaternionOrder order, float scale) {
    const Basis basis = quaternion_to_basis(body.rotation, order);
    Mat4 model{};
    for (std::size_t c = 0; c < 3; ++c) {
        model[c * 4 + 0] = basis[c].x * scale;
        model[c * 4 + 1] = basis[c].y * scale;
        model[c * 4 + 2] = basis[c].z * scale;
    }
    model[12] = body.position[0];
    model[13] = body.position[1];
    model[14] = body.position[2];
    model[15] = 1.f;
    return multiply(view_projection, model);
}

// ==== custom maps ==== a Blender light (LITE + LITX) as one of the Graphics Overhaul's lamps, lit as Blender lights it
// (render/host_sky.hpp HostLampStyle::physical, map.frag host_lamp_reach). HOST calibration (not retail data): a point light of P
// watts lights a surface facing it d metres away as a sun of strength P / (4 pi^2 d^2) does in Blender, and a sun of strength 1 is
// taken as the game's full day light on a white surface (sun and sky, 0.6 in map.frag's lamp units). The lamps' exposure is
// 15 x Lamp Brightness, so the weight is P x 0.6 / (4 pi^2 x 15) = P / 987, taken as P / 1000 (1000 W: 15 / d^2, the day's light
// 4 m off). An area light shines one way, Lambertian: on its axis 4 x a point light of the same Power (P / pi^2 against
// P / (4 pi^2)). The light's colour is its own (Blender's light Color, linear). Its reach: Eevee's Custom Distance when set, else
// where it has fallen to 0.002 (sqrt(15 w / 0.002): 1000 W 87 m), 0.5 .. 127.5 m (the packed range's most).
struct CustomMapLamp {
    HostLampStyle style;
    float size = 0.05f; // a point / spot light's Radius, an area light's sqrt(area / pi) (m): the inverse square's softening
};
CustomMapLamp custom_map_lamp(const assets::custom_map::Light& l) {
    CustomMapLamp out;
    auto& s = out.style;
    s.physical = true;
    s.day = !l.night_only;
    s.custom_colour = true;
    float weight = l.watts / 1000.f * (l.kind == 2 ? 4.f : 1.f);
    const float brightest = std::max({l.colour[0], l.colour[1], l.colour[2]});
    for (std::size_t c = 0; c < 3; ++c) s.colour[c] = brightest > 1.f ? l.colour[c] / brightest : l.colour[c]; // packed 0..1
    if (brightest > 1.f) weight *= brightest;
    s.intensity = weight;
    s.range = std::clamp(l.cutoff > 0.f ? l.cutoff : std::sqrt(15.f * weight / 0.002f), 0.5f, 127.5f);
    if (l.kind == 2) { // area: a soft box from its rectangle (form softbox), the half width's vector and the half height
        const float hu = std::sqrt(l.half_u[0] * l.half_u[0] + l.half_u[1] * l.half_u[1] + l.half_u[2] * l.half_u[2]);
        const float hv = std::sqrt(l.half_v[0] * l.half_v[0] + l.half_v[1] * l.half_v[1] + l.half_v[2] * l.half_v[2]);
        s.form = HostLampForm::softbox;
        s.cone = 0.f; // a direction entry (map.frag: w > -0.5); the facing is the area's own
        s.shape = {l.half_u[0], l.half_u[1], l.half_u[2], hv};
        out.size = std::max(std::sqrt(4.f * hu * hv / 3.14159265f), 0.05f);
    } else {
        out.size = std::max(l.radius, 0.05f);
        if (l.kind == 1) {
            s.cone = std::cos(0.5f * std::clamp(l.spot_angle, 0.0175f, 3.14159265f));
            s.shape = {0.f, 0.f, 0.f, std::clamp(l.spot_blend, 0.01f, 1.f)};
        }
    }
    return out;
}

} // namespace

// ==== world streaming ==== the district's own world stream (find_district_stream): a base district's content/worldDIST_<map stem>.big
// under the game data, else a DLC pack (find_dlc_bigs) holding the world stream data/content/world/stream/DIST_<stem> or <stem>
// (Dist_Zen, DLC_DW_MegaCompund: the directory match is case-insensitive).
std::string DistrictStream::describe() const {
    if (!skate1.empty()) return (skate1 / "content" / "world" / "stream" / "BAM.xsf").string();
    if (!skate_it.empty()) return (skate_it / "level" / directory).string(); // ==== skate it world ====
    return pack.empty() ? (data_dir / "content").string() : pack.string() + ":" + directory;
}
std::optional<DistrictStream> find_district_stream(const std::filesystem::path& map, const std::optional<std::filesystem::path>& game_big_dir) {
    if (map.extension() != ".skate" || map.stem() == "CreateSkater" || map.stem() == assets::trick_guide::kSetName) return std::nullopt;
    const std::string stem = map.stem().string();
    std::string key = stem;
    for (auto& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (key == "sanvanelonaskate1") {
        if (const auto data = assets::find_skate1_data()) return DistrictStream{{}, {}, {}, {}, *data};
        return std::nullopt;
    }
    if (const auto* skate_it = assets::find_skate_it_world(stem)) { // ==== skate it world ==== its level folder in the Skate It data
        const auto data = assets::find_skate_it_data();
        if (!data) return std::nullopt;
        const auto present = assets::skate_it_worlds(*data);
        if (std::none_of(present.begin(), present.end(), [&](const assets::SkateItWorld& w) { return w.stream == skate_it->stream; })) return std::nullopt;
        DistrictStream s;
        s.directory = std::string(skate_it->stream);
        s.skate_it = *data;
        return s;
    }
    static std::mutex mutex;
    static std::map<std::string, std::optional<DistrictStream>> cache;
    static std::optional<std::filesystem::path> remembered; // the last game_big_dir given: callers without one (travel lookups) use it
    std::optional<std::filesystem::path> big_dir;
    {
        std::lock_guard lock(mutex);
        if (game_big_dir) remembered = game_big_dir;
        big_dir = remembered;
        if (big_dir) key += "|" + big_dir->string();
        if (const auto it = cache.find(key); it != cache.end()) return it->second;
    }
    std::optional<DistrictStream> found;
    std::vector<std::filesystem::path> roots;
    if (big_dir) roots.push_back(big_dir->parent_path());
    if (const auto prepared = skate3::game_files::data_dir(); !prepared.empty()) roots.push_back(prepared); // ==== dev setup ====
    roots.push_back("private/game-data");
    roots.push_back("../skate 3 data/game/data");
    roots.push_back("../data"); // the playtest layout's game data (the deck viewer's ../data/big default)
    const auto* skate2_dlc = assets::find_skate2_dlc_world(stem); // ==== skate 2 dlc ==== a DLC world: its stream in its pack
    if (assets::is_skate2_world(stem) || skate2_dlc) { // ==== skate 2 world ==== San Vanelona: the stream BAM of Skate 2's content/worldbam.big
        if (const auto s2 = assets::find_skate2_data()) {
            try {
                const auto location = skate2_dlc ? assets::WorldStreamLocation{skate2_dlc->pack, skate2_dlc->stream} : assets::skate2_world_location(*s2);
                found = DistrictStream{{}, location.archive, location.directory, *s2};
                found->skate2_dlc = skate2_dlc != nullptr;
                for (const auto& root : roots) // Skate 3's db.big (render locations, materials) stays this game's
                    if (std::error_code ec; skate3::io::is_regular_file(root / "big" / "db.big", ec)) { found->data_dir = root; break; }
            } catch (const std::exception& e) { std::cout << "SKATE2_WORLD unavailable: " << e.what() << '\n'; }
        }
        std::lock_guard lock(mutex);
        cache[key] = found;
        return found;
    }
    for (const auto& root : roots) {
        std::error_code ec;
        if (skate3::io::is_regular_file(root / "content" / ("worldDIST_" + stem + ".big"), ec)) { found = DistrictStream{root, {}, {}}; break; }
    }
    if (!found) {
        std::vector<std::filesystem::path> packs;
        try { packs = assets::find_dlc_bigs(); } catch (const std::exception&) {}
        for (const auto& pack : packs) {
            for (const std::string& dir : {"DIST_" + stem, stem}) {
                try { assets::WorldArchive probe(assets::WorldStreamLocation{pack, dir}); found = DistrictStream{{}, pack, dir}; break; }
                catch (const std::exception&) {}
            }
            if (found) break;
        }
        if (found) // the base game's data (db.big, global_locators): the DLC district's start
            for (const auto& root : roots)
                if (std::error_code ec; skate3::io::is_regular_file(root / "big" / "db.big", ec)) { found->data_dir = root; break; }
    }
    std::lock_guard lock(mutex);
    cache[key] = found;
    return found;
}
bool map_available(const std::filesystem::path& map, const std::optional<std::filesystem::path>& game_big_dir) {
    std::error_code ec;
    if (map.empty()) return false;
    if (skate3::io::is_regular_file(map, ec)) return true;
    return find_district_stream(map, game_big_dir).has_value();
}
namespace {
// ==== lens supersample ==== a frame drawn at twice the size, back to its own: each 2 x 2 pixels to one (RGBA8 rows, in place)
void halve_capture(Capture& c) {
    const std::size_t w = c.width / 2, h = c.height / 2, row = c.width;
    for (std::size_t y = 0; y < h; ++y)
        for (std::size_t x = 0; x < w; ++x)
            for (std::size_t k = 0; k < 4; ++k) {
                const auto at = [&](std::size_t xx, std::size_t yy) { return unsigned{c.rgba[(yy * row + xx) * 4 + k]}; };
                c.rgba[(y * w + x) * 4 + k] = static_cast<std::uint8_t>((at(2 * x, 2 * y) + at(2 * x + 1, 2 * y) + at(2 * x, 2 * y + 1) + at(2 * x + 1, 2 * y + 1) + 2) / 4);
            }
    c.width = static_cast<std::uint32_t>(w);
    c.height = static_cast<std::uint32_t>(h);
    c.rgba.resize(w * h * 4);
}
std::unique_ptr<assets::WorldArchive> open_district_archive(const DistrictStream& s, const std::string& stem) {
    if (s.pack.empty()) return std::make_unique<assets::WorldArchive>(s.data_dir, stem);
    return std::make_unique<assets::WorldArchive>(assets::WorldStreamLocation{s.pack, s.directory});
}
// The archive's identity for the load caches (path, size, time): the cached district / collision tree is reused only for the same file.
std::string district_identity(const DistrictStream& s, const std::string& stem) {
    const auto file = !s.skate1.empty() ? s.skate1 / "content" / "world" / "stream" / "BAM.xsf"
        : !s.skate_it.empty() ? s.skate_it / "level" / s.directory / (s.directory + "_Pres.wst") // ==== skate it world ====
        : s.pack.empty() ? s.data_dir / "content" / ("worldDIST_" + stem + ".big") : s.pack;
    std::error_code ec;
    const auto size = skate3::io::file_size(file, ec);
    const auto stamp = skate3::io::last_write_time(file, ec).time_since_epoch().count();
    return "stream|" + std::filesystem::absolute(file).lexically_normal().string() + "|" + s.directory + "|" + std::to_string(size) + "|" + std::to_string(stamp);
}
// The district read from its world stream (assets/world_district.hpp), with its start (resolve_district_start, the converter's choice
// on retail data). The last one read is kept: a CAS visit or a reload of the same archive copies it instead of reading again (the
// copy is working data: lighting and the upload move parts of it; the textures are shared).
// HOST: the converter's spawn for a district without a start locator (map_writer.py SpawnSelector, kept so the native district lands
// where its converted package did): districts at most 500 m across take ground_spawn (the walkable ground nearest the area-weighted
// centre of the flat surfaces: the lowest surface at its XZ, 2.5 m headroom, no ground over 1 m lower within 25 m; first 512
// candidates by distance), else the upward triangle whose centroid is nearest the origin; 1 m above the surface.
std::optional<std::array<float, 3>> converter_spawn(const std::vector<Triangle>& triangles) {
    struct T { std::array<double, 3> a, ab, ac, low, high, centre; double length, cross_y, det; };
    std::vector<T> all;
    all.reserve(triangles.size());
    std::array<double, 3> lo{1e300, 1e300, 1e300}, hi{-1e300, -1e300, -1e300};
    for (const auto& tri : triangles) {
        T o{};
        const std::array<double, 3> a{tri.points[0].x, tri.points[0].y, tri.points[0].z}, b{tri.points[1].x, tri.points[1].y, tri.points[1].z},
            c{tri.points[2].x, tri.points[2].y, tri.points[2].z};
        for (int k = 0; k < 3; ++k) {
            o.a[k] = a[k]; o.ab[k] = b[k] - a[k]; o.ac[k] = c[k] - a[k];
            o.low[k] = std::min({a[k], b[k], c[k]}); o.high[k] = std::max({a[k], b[k], c[k]}); o.centre[k] = (a[k] + b[k] + c[k]) / 3;
            lo[k] = std::min(lo[k], o.low[k]); hi[k] = std::max(hi[k], o.high[k]);
        }
        const double cx = o.ab[1] * o.ac[2] - o.ab[2] * o.ac[1], cy = o.ab[2] * o.ac[0] - o.ab[0] * o.ac[2], cz = o.ab[0] * o.ac[1] - o.ab[1] * o.ac[0];
        o.length = std::sqrt(cx * cx + cy * cy + cz * cz);
        o.cross_y = cy;
        o.det = o.ab[0] * o.ac[2] - o.ac[0] * o.ab[2];
        all.push_back(o);
    }
    if (all.empty()) return std::nullopt;
    if (std::max(hi[0] - lo[0], hi[2] - lo[2]) <= 500.) { // ground_spawn
        std::vector<std::size_t> flat;
        double wx = 0, wz = 0, w = 0;
        for (std::size_t i = 0; i < all.size(); ++i)
            if (all[i].length >= 4 && std::fabs(all[i].cross_y) >= .9 * all[i].length) {
                flat.push_back(i);
                wx += all[i].centre[0] * all[i].length; wz += all[i].centre[2] * all[i].length; w += all[i].length;
            }
        if (!flat.empty()) {
            const double mx = wx / w, mz = wz / w;
            std::vector<std::size_t> order(flat.size());
            std::iota(order.begin(), order.end(), std::size_t{0});
            const auto d2 = [&](std::size_t k) { const auto& c = all[flat[k]].centre; return (c[0] - mx) * (c[0] - mx) + (c[2] - mz) * (c[2] - mz); };
            std::stable_sort(order.begin(), order.end(), [&](std::size_t x, std::size_t y) { return d2(x) < d2(y); });
            for (std::size_t n = 0; n < order.size() && n < 512; ++n) {
                const auto& p = all[flat[order[n]]].centre;
                const double x = p[0], y = p[1], z = p[2];
                double nearest_low = 1e300;
                for (const auto f : flat)
                    if (all[f].low[0] <= x + 25 && all[f].high[0] >= x - 25 && all[f].low[2] <= z + 25 && all[f].high[2] >= z - 25)
                        nearest_low = std::min(nearest_low, all[f].low[1]);
                if (nearest_low < y - 1.) continue;
                bool lower = false;
                double above = 1e300;
                for (const auto& o : all) {
                    if (!(o.low[0] <= x && x <= o.high[0] && o.low[2] <= z && z <= o.high[2]) || std::fabs(o.det) < 1e-12) continue;
                    const double dx = x - o.a[0], dz = z - o.a[2];
                    const double first = (dx * o.ac[2] - o.ac[0] * dz) / o.det, second = (o.ab[0] * dz - dx * o.ab[2]) / o.det;
                    if (!(first >= -1e-5 && second >= -1e-5 && first + second <= 1.00001)) continue;
                    const double h = o.a[1] + first * o.ab[1] + second * o.ac[1];
                    if (h < y - .05) lower = true;
                    if (h > y + .05) above = std::min(above, h);
                }
                if (lower || above - y < 2.5) continue;
                return std::array<float, 3>{static_cast<float>(x), static_cast<float>(y + 1.), static_cast<float>(z)};
            }
        }
    }
    double best = std::numeric_limits<double>::infinity(); // the upward triangle nearest the origin
    std::optional<std::array<float, 3>> out;
    for (const auto& o : all) {
        if (!(o.length >= 4 && o.cross_y >= .9 * o.length)) continue;
        const double s = o.centre[0] * o.centre[0] + o.centre[2] * o.centre[2];
        if (s < best) { best = s; out = std::array<float, 3>{static_cast<float>(o.centre[0]), static_cast<float>(o.centre[1] + 1.), static_cast<float>(o.centre[2])}; }
    }
    return out;
}
// ==== world streaming ==== the other character archives (marquee.big: pros and AI skaters; livingworld.big: pedestrians and vehicles),
// opened once for the process, for attach_archive_originals.
std::vector<const assets::BigArchive*> character_archives(const std::optional<std::filesystem::path>& game_big_dir) {
    static std::mutex mutex;
    static std::vector<std::unique_ptr<assets::BigArchive>> opened;
    static std::filesystem::path from;
    std::lock_guard lock(mutex);
    std::filesystem::path content = game_big_dir ? game_big_dir->parent_path() / "content"
                                  : !skate3::game_files::data_dir().empty() ? skate3::game_files::data_dir() / "content" // ==== dev setup ====
                                                                           : std::filesystem::path("../skate 3 data/game/data/content");
    if (opened.empty() || from != content) {
        opened.clear();
        from = content;
        for (const char* name : {"marquee.big", "livingworld.big"})
            try { opened.push_back(std::make_unique<assets::BigArchive>(content / name)); } catch (const std::exception&) {}
    }
    std::vector<const assets::BigArchive*> out;
    for (const auto& a : opened) out.push_back(a.get());
    return out;
}
// The bundle's name for its own part models (marquee/model/<name>/...): the file stem without ".lod2".
std::string character_name(const std::filesystem::path& bundle) {
    std::string s = bundle.stem().string();
    if (s.ends_with(".lod2")) s.resize(s.size() - 5);
    return s;
}
// A run-time built skater's files share one base name: <dir>/<name> for <name>.s3skater and its board <name>.board.s3skater
// (marquee_skater.hpp: <name>.materials.s3matx, <name>.native.s3matx).
std::filesystem::path built_skater_base(const std::filesystem::path& bundle) {
    auto base = bundle.parent_path() / bundle.stem();
    if (base.extension() == ".board") base.replace_extension();
    return base;
}
void report_originals(const std::string& what, const assets::CasOriginalStats& s) {
    std::cout << "CHARACTER_TEXTURES " << what << ": " << s.matched << " of " << s.textures << " from the game's originals ("
              << (s.rgba_bytes >> 10) << " KB RGBA -> " << (s.original_bytes >> 10) << " KB stored with mips), " << s.candidates
              << " candidates, " << s.memo << " from an earlier load, " << s.ms << " ms";
    for (const auto& u : s.unmatched) std::cout << " | kept RGBA: " << u;
    std::cout << '\n';
}
// A skin joint past the host's posed table (the first `posed` joints) rides on its nearest ancestor inside it: joints that
// replace_character appended (their parents may be appended too), identity when no ancestor is posed.
Mat4 ride_on_posed_ancestor(const std::vector<std::int32_t>& parents, std::size_t joint, const std::vector<Mat4>& poses, std::size_t posed) {
    std::int32_t p = joint < parents.size() ? parents[joint] : -1;
    for (std::size_t hop = 0; p >= 0 && static_cast<std::size_t>(p) >= posed && static_cast<std::size_t>(p) < parents.size() && hop < parents.size(); ++hop)
        p = parents[static_cast<std::size_t>(p)];
    return p >= 0 && static_cast<std::size_t>(p) < posed && static_cast<std::size_t>(p) < poses.size() ? poses[static_cast<std::size_t>(p)]
                                                                                                     : Mat4{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
}
// ==== world streaming ==== the board / character bundles and their material maps as the load reads them (any thread): the maps
// in order (the HOST maps, then the native ones), and with `originals` the textures matched to the game's own (cas_originals.hpp:
// stored format and mips in place of the bundles' RGBA; a texture the bundle changed keeps its RGBA). Also the Free Play
// picker's in-place swap (DebugViewer::load_character_swap).
struct LoadedBundles { std::optional<assets::SkaterModel> board, character; std::vector<assets::MaterialMap> maps; };
LoadedBundles load_bundles(const std::optional<std::filesystem::path>& board, const std::optional<std::filesystem::path>& character,
                           const std::optional<std::filesystem::path>& material, const std::optional<std::filesystem::path>& native,
                           bool originals, const std::optional<std::filesystem::path>& big_dir) {
    LoadedBundles b;
    if (board) b.board = assets::load_skater_model(*board);
    if (material) b.maps = assets::load_material_maps(*material);
    if (native) { // appended after the HOST maps, as the viewer combines them
        auto n = assets::load_material_maps(*native);
        b.maps.insert(b.maps.end(), std::make_move_iterator(n.begin()), std::make_move_iterator(n.end()));
    }
    if (character) {
        b.character = assets::load_skater_model(*character);
        // ==== cloth / hair ==== the cloth parts the run-time builder wrote beside the bundle (ropa.hpp; none for an old bundle)
        try { if (auto cloth = assets::ropa::load_cloth_sidecar(*character, *b.character)) b.character->cloth = std::move(*cloth); }
        catch (const std::exception& e) { std::cout << "ROPA sidecar ignored: " << e.what() << '\n'; }
    }
    if (!originals) return b;
    // a pro / AI skater as the player: its own part models first (marquee.big), then createacharacter for the rest
    if (b.character && character) {
        const auto archives = character_archives(big_dir);
        report_originals("character (marquee / livingworld)", assets::attach_archive_originals(archives, character_name(*character), &*b.character, nullptr));
    }
    std::shared_ptr<const assets::CasSources> sources;
    try { sources = assets::cas_sources(); } catch (const std::exception& e) { std::cout << "CHARACTER_TEXTURES no createacharacter.big: " << e.what() << '\n'; }
    if (!sources) return b;
    if (b.board) report_originals("board", assets::attach_cas_originals(*sources, &*b.board, nullptr));
    // the character and every map in one pass: they share the slots' candidates
    report_originals("character + material maps", assets::attach_cas_originals(*sources, b.character ? &*b.character : nullptr, b.maps.empty() ? nullptr : &b.maps));
    return b;
}
// `cull`: the district's frustum-cull data (assets/world_cull.hpp), collected from the same read (DistrictLoadOptions::on_asset).
// `proxy`: the district's proxy world (the stream its world row names, assets::load_proxy_district), when it has one.
struct NativeDistrict { assets::District district; std::optional<assets::DistrictStart> start; std::optional<assets::WorldSky> sky; std::string sky_error;
                        std::optional<assets::WorldWater> water; std::string water_error; double ms = 0; bool reused = false;
                        std::shared_ptr<const assets::WorldCullData> cull; std::shared_ptr<const assets::District> proxy; double proxy_ms = 0; std::string proxy_error, proxy_row;
                        std::vector<assets::StreamCollection> pres_collections;
                        std::shared_ptr<const assets::WorldCullData> proxy_cull; // the proxy models' islands (same read)
                        std::shared_ptr<const assets::Skate1ColourLayer> skate1_colour; // ==== skate 1 world ==== the colour-cube painter layer (same read)
                        std::shared_ptr<const assets::Skate1StreamLods> skate1_lods; // ==== skate 1 lods ==== BAM.xss + BAM.xml, when both copies were read
                        // ==== skate 2 world ==== the eColorCube / eFog / eSky layers' records (assets/skate2_grade.hpp), from the same read
                        std::shared_ptr<const std::vector<assets::Skate2CubeLayerRecord>> skate2_cube_layer; };
NativeDistrict load_native_district(const DistrictStream& s, const std::string& stem, bool skate1_lods = false) {
    static std::mutex mutex;
    static std::shared_ptr<const NativeDistrict> retained;
    static std::string retained_identity;
    const std::string identity = district_identity(s, stem) + (skate1_lods && !s.skate1.empty() ? "|skate1_lods" : "");
    std::lock_guard lock(mutex);
    if (retained && retained_identity == identity) { NativeDistrict copy = *retained; copy.reused = true; return copy; }
    retained.reset(); // one district in memory
    const auto began = std::chrono::steady_clock::now();
    auto out = std::make_shared<NativeDistrict>();
    if (!s.skate_it.empty()) { // ==== skate it world ==== (assets/skate_it_world.hpp, research/SKATE_IT_WORLD.md): the level's own streams;
        // its sky is part of the level (its skybox meshes), it has no water model, proxy world or colour cubes of its own here
        out->district = assets::load_skate_it_district(s.skate_it, s.directory);
        out->start = assets::skate_it_world_start(assets::read_skate_it_locations(s.skate_it, s.directory));
        if (!out->start) std::cout << "SKATE_IT_WORLD no freeskate_spawn_locator in " << s.directory << "_Sim.loc\n";
        for (const auto& note : out->district.notes)
            if (note.starts_with("skate it")) std::cout << "SKATE_IT_WORLD " << note << '\n';
        out->sky_error = "Skate It's sky is part of the level (its skybox meshes)";
        out->ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
        retained = out;
        retained_identity = identity;
        return *out;
    }
    if (!s.skate1.empty()) {
        // ==== skate 1 world ==== the colour-cube layer of the Sim arenas, taken from the same read (research/SKATE1_WORLD.md "Colour grade")
        auto colour_layer = std::make_shared<assets::Skate1ColourLayer>();
        assets::DistrictLoadOptions skate1_options;
        skate1_options.on_asset = [colour_layer](std::string_view stream, const assets::AtocRecord&, std::span<const std::uint8_t> bytes) {
            if (stream == "Sim") try { colour_layer->add_arena(bytes); } catch (const std::exception&) {} // a damaged tile paints nothing
        };
        if (skate1_lods) { // ==== skate 1 lods ==== both copies of every cell, drawn one per cell by Skate 1's BAM.xml (Skate1Lod)
            try {
                if (auto lods = assets::read_skate1_stream_lods(s.skate1)) {
                    out->skate1_lods = std::make_shared<const assets::Skate1StreamLods>(std::move(*lods));
                    skate1_options.skate1_far_cells = true;
                } else std::cout << "SKATE1_LOD no BAM.xss / big/miscload.big data\\stream\\BAM.xml: near copies only\n";
            } catch (const std::exception& e) { std::cout << "SKATE1_LOD stream table unreadable (" << e.what() << "): near copies only\n"; }
        }
        out->district = assets::load_skate1_district(s.skate1, skate1_options);
        out->skate1_colour = colour_layer;
        if (out->skate1_lods) {
            std::size_t high = 0, low = 0, paired = 0, high_lists = 0, low_lists = 0;
            for (const auto& c : out->skate1_lods->cells) (c.high ? high : low) += 1, paired += c.pair >= 0;
            for (const auto& t : out->skate1_lods->tiles) high_lists += t.high.size(), low_lists += t.low.size();
            const auto n = std::max<std::size_t>(out->skate1_lods->tiles.size(), 1);
            std::cout << "SKATE1_LOD " << high << " high + " << low << " low cells (" << paired / 2 << " boxes with both), " << out->skate1_lods->tiles.size()
                      << " BAM.xml tiles (avg " << double(high_lists) / n << " high / " << double(low_lists) / n << " low), "
                      << out->skate1_lods->unresolved_names << " unresolved names; " << out->district.asset_cells.size() << " assets placed\n";
        }
        const auto loc = s.skate1 / "content" / "world" / "stream" / "BAM.loc";
        try {
            skate3::io::ifstream input(loc);
            if (input) {
                const std::string xml((std::istreambuf_iterator<char>(input)), {});
                const auto locations = assets::parse_skate2_location_table(xml);
                for (const auto name : {"online_library_freeskate_challengelocator", "ol_artgallery_freeskate_locator"}) {
                    if (const auto* start = assets::find_skate2_location(locations, name)) {
                        out->start = assets::skate2_location_start(*start, "Skate 1 BAM.loc");
                        break;
                    }
                }
            }
        } catch (const std::exception& e) {
            std::cout << "SKATE1_WORLD start unreadable: " << e.what() << '\n';
        }
        // ==== skate 1 world ==== Skate 1's own sky dome (content/world/models/DIST_skybox.rx2, research/SKATE1_WORLD.md "Sky")
        try {
            out->sky = assets::load_skate1_sky(s.skate1);
            if (out->sky) std::cout << "SKATE1_WORLD sky " << out->sky->vertices.size() << " vertices, picture " << out->sky->textures[0].width << " x "
                                    << out->sky->textures[0].height << " (" << out->sky->model << ")\n";
        } catch (const std::exception& e) { out->sky_error = e.what(); }
        // (the loader's note on the scrolling signs and overlay decals it marked: beyond the five notes printed for every district)
        for (const auto& note : out->district.notes)
            if (note.starts_with("Skate 1 material rules")) std::cout << "SKATE1_WORLD " << note << '\n';
        out->ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
        retained = out;
        retained_identity = identity;
        return *out;
    }
    auto archive = open_district_archive(s, stem);
    assets::WorldCullCollector cull; // ==== culling ==== TU3's islands / anti-frustum quads from the same decode (research/RENDER_CULL_LOD.md)
    assets::DistrictLoadOptions load_options;
    std::mutex cube_layer_mutex; // ==== skate 2 world ==== on_asset runs on the decode threads
    std::vector<assets::Skate2CubeLayerRecord> cube_layer;
    std::string cube_layer_error;
    load_options.on_asset = [&](std::string_view stream, const assets::AtocRecord& record, std::span<const std::uint8_t> bytes) {
        cull.add(stream, record, bytes);
        if (!s.skate2.empty() && stream == "Sim") { // ==== skate 2 world ==== the colour grade's painted layer (assets/skate2_grade.hpp)
            std::vector<assets::Skate2CubeLayerRecord> found;
            try { assets::collect_skate2_cube_layer(bytes, record.asset_id, found); }
            catch (const std::exception& e) { std::lock_guard l(cube_layer_mutex); if (cube_layer_error.empty()) cube_layer_error = e.what(); }
            if (!found.empty()) {
                std::lock_guard l(cube_layer_mutex);
                for (auto& r : found) cube_layer.push_back(std::move(r));
            }
        }
    };
    // ==== skate 2 world ==== the dynamic hulls a free roam keeps (assets/skate2_world.hpp): read into the district with the city
    std::vector<std::unique_ptr<assets::WorldArchive>> hulls;
    if (!s.skate2.empty() && !s.skate2_dlc) // (the city's hulls; a DLC world has none of them)
        for (const auto& hull : assets::skate2_free_roam_hulls()) {
            try {
                hulls.push_back(std::make_unique<assets::WorldArchive>(assets::skate2_hull_location(s.skate2, hull)));
                load_options.extra_streams.push_back(hulls.back().get());
                std::cout << "SKATE2_WORLD dynamic hull " << hull << " (missions.big)\n";
            } catch (const std::exception& e) { std::cout << "SKATE2_WORLD dynamic hull " << hull << " unreadable: " << e.what() << '\n'; }
        }
    out->district = assets::load_district(*archive, load_options);
    if (!s.skate2.empty()) {
        if (!cube_layer_error.empty()) std::cout << "SKATE2_GRADE a Sim asset's layer records unreadable: " << cube_layer_error << '\n';
        out->skate2_cube_layer = std::make_shared<const std::vector<assets::Skate2CubeLayerRecord>>(std::move(cube_layer));
    }
    try { out->cull = std::make_shared<assets::WorldCullData>(cull.finish(archive->table("Pres"), archive->district())); }
    catch (const std::exception& e) { std::cout << "MAP_ISLANDS cull data unreadable: " << e.what() << '\n'; }
    try { // ==== proxy world ==== the Pres stream's cell records (.xss boxes + .xsm names): TU3's residency grid
        const auto xss = archive->read_stream_file(archive->district() + "_Pres.xss");
        const auto xsm = archive->read_stream_file(archive->district() + "_Pres.xsm");
        if (!xss.empty() && !xsm.empty()) out->pres_collections = assets::parse_stream_collections(xss, xsm);
    } catch (const std::exception& e) { std::cout << "PROXY_WORLD Pres .xss unreadable (cells from their names): " << e.what() << '\n'; }
    if (!s.skate2.empty()) { // ==== skate 2 world ==== start, sky, water and proxy from Skate 2's own data (assets/skate2_world.hpp)
        try {
            const auto locations = assets::read_skate2_locations(*archive);
            out->start = s.skate2_dlc ? assets::skate2_dlc_world_start(locations) : assets::skate2_world_start(locations); // ==== skate 2 dlc ====
            std::cout << "SKATE2_WORLD " << locations.size() << " locations in " << archive->district() << "_Sim.loc\n";
        } catch (const std::exception& e) { std::cout << "SKATE2_WORLD locations unreadable: " << e.what() << '\n'; }
        try { out->sky = assets::load_skate2_sky(s.skate2); } catch (const std::exception& e) { out->sky_error = e.what(); }
        try { out->water = assets::load_skate2_water(s.skate2); } catch (const std::exception& e) { out->water_error = e.what(); }
        const auto proxy_began = std::chrono::steady_clock::now();
        if (s.skate2_dlc) out->proxy_error = "a Skate 2 DLC world: no proxy (the city's worldproxy.big is San Vanelona's)"; // ==== skate 2 dlc ====
        else try {
            out->proxy_row = "Skate 2 content/worldproxy.big:PROXY";
            assets::WorldCullCollector proxy_cull;
            assets::AtocTable proxy_pres;
            if (auto proxy = assets::load_skate2_proxy(s.skate2, &out->district, 4,
                                                       [&](std::string_view stream, const assets::AtocRecord& record, std::span<const std::uint8_t> bytes) {
                                                           proxy_cull.add(stream, record, bytes);
                                                       }, &proxy_pres)) {
                out->proxy = std::make_shared<const assets::District>(std::move(*proxy));
                try { out->proxy_cull = std::make_shared<assets::WorldCullData>(proxy_cull.finish(proxy_pres, "PROXY")); }
                catch (const std::exception& e) { std::cout << "PROXY_WORLD cull data unreadable (HOST blocks): " << e.what() << '\n'; }
            } else out->proxy_error = "no content/worldproxy.big in the Skate 2 data";
        } catch (const std::exception& e) { out->proxy_error = e.what(); }
        out->proxy_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - proxy_began).count();
    } else if (!s.data_dir.empty()) {
        try {
            // a DLC world: its `world` / fe_locations rows are in the packs' vaults, its locators and sky in its pack
            const std::shared_ptr<const assets::AttribDatabase> db_shared = s.pack.empty()
                ? assets::shared_attrib_database(s.data_dir / "big" / "db.big")
                : std::make_shared<const assets::AttribDatabase>(assets::load_attrib_database_with_dlc(s.data_dir / "big" / "db.big", assets::find_dlc_bigs()));
            const auto& db = *db_shared;
            const std::vector<std::filesystem::path> packs = s.pack.empty() ? std::vector<std::filesystem::path>{} : std::vector<std::filesystem::path>{s.pack};
            out->start = assets::resolve_district_start(db, s.data_dir, archive->district(), packs);
            try { out->sky = assets::load_world_sky(db, s.data_dir / "big", archive->district(), packs); } // the world row's sky (TU3 sub_828A1460)
            catch (const std::exception& e) { out->sky_error = e.what(); }
            // the world row's water model (TU3 sub_82476608 world info +1644 / +1900): Industrial's sea, DownTown's / University's far sea
            try { out->water = assets::load_world_water(db, s.data_dir / "big", archive->district(), packs); }
            catch (const std::exception& e) { out->water_error = e.what(); }
            // ==== proxy world ==== the stream the world row names (TU3's world-load stage sub_828A1058; research/RENDER_CULL_LOD.md 1.6),
            // read like the district, with the proxy models' islands from the same read
            const auto proxy_began = std::chrono::steady_clock::now();
            try {
                if (const auto row = assets::resolve_proxy_world_row(db, archive->district()); row && !row->stream.empty()) {
                    out->proxy_row = row->row + " -> " + row->archive_dir + "/" + row->archive_name + ":" + row->stream;
                    assets::WorldCullCollector proxy_cull;
                    assets::AtocTable proxy_pres;
                    if (auto proxy = assets::load_proxy_district(*row, s.data_dir, packs, &out->district, 4,
                                                                 [&](std::string_view stream, const assets::AtocRecord& record, std::span<const std::uint8_t> bytes) {
                                                                     proxy_cull.add(stream, record, bytes);
                                                                 }, &proxy_pres)) {
                        out->proxy = std::make_shared<const assets::District>(std::move(*proxy));
                        try { out->proxy_cull = std::make_shared<assets::WorldCullData>(proxy_cull.finish(proxy_pres, row->stream)); }
                        catch (const std::exception& e) { std::cout << "PROXY_WORLD cull data unreadable (HOST blocks): " << e.what() << '\n'; }
                    } else out->proxy_error = "the row's proxy stream " + out->proxy_row + " is not in the game data";
                } else if (row) out->proxy_row = row->row + " names no proxy stream";
            } catch (const std::exception& e) { out->proxy_error = e.what(); }
            out->proxy_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - proxy_began).count();
        } catch (const std::exception& e) { std::cout << "WORLD_DISTRICT start unreadable: " << e.what() << '\n'; }
    }
    out->ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
    retained = out;
    retained_identity = identity;
    return *out;
}
// ==== proxy world ==== (research/RENDER_CULL_LOD.md 1.6) A Pres cell file's name coordinates: "cPres_<x>_<z>_high[_proxy][.xsf]" (TU3
// sub_8247D9B0 / sub_8247EF40 name format "c%s_%d_%d_high"); nullopt for cPres_Global and anything else.
std::optional<std::pair<int, int>> pres_cell_coordinates(std::string_view name) {
    std::string l(name);
    for (auto& ch : l) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    if (l.ends_with(".xsf")) l.resize(l.size() - 4);
    if (l.ends_with("_proxy")) l.resize(l.size() - 6);
    if (!l.starts_with("cpres_") || !l.ends_with("_high") || l.size() <= 11) return std::nullopt;
    l = l.substr(6, l.size() - 11); // "<x>_<z>" (either may be negative)
    const auto u = l.find('_', 1);
    if (u == std::string::npos) return std::nullopt;
    try {
        std::size_t a = 0, b = 0;
        const int x = std::stoi(l.substr(0, u), &a), z = std::stoi(l.substr(u + 1), &b);
        if (a != u || b != l.size() - u - 1) return std::nullopt;
        return std::pair{x, z};
    } catch (const std::exception&) { return std::nullopt; }
}
// The map's Pres cell residency (render::MapResidency): every full-detail cell of the district (its asset lists' cell files), per
// district material the cells holding its model (District::asset_cells; in cPres_Global: always), and, merged after the map's
// current materials, the proxy world's meshes, each standing in for the full cell of its name (cPres_<x>_<z>_high_proxy ->
// cPres_<x>_<z>_high, sub_8247EF40). The proxy is drawn geometry only: no collision, and it is not merged-object geometry
// (SkateMap::unmerged_geometry stays as it was: the park casters are the skate.Park objects merged later). `asset_sets` gets each
// district asset's set (its anti-frustum quads draw by it).
render::MapResidency merge_proxy_world(assets::SkateMap& map, const assets::District& district, const assets::District* proxy,
                                       const std::vector<assets::StreamCollection>& pres_collections,
                                       std::unordered_map<std::uint64_t, std::uint16_t>& asset_sets, std::size_t& skipped_cells) {
    render::MapResidency r;
    // The .xss records by name coordinates (cStreamFile::Update 8247CE58: S = the first record's cell width, O from its min x; a record
    // with a nonzero flag is skipped, so its cell is in no neighbour list: never resident).
    std::map<std::pair<int, int>, const assets::StreamCollection*> records;
    const assets::StreamCollection* first = nullptr;
    skipped_cells = 0;
    for (const auto& c : pres_collections) {
        const auto xz = pres_cell_coordinates(c.name);
        if (!xz) continue;
        if (!first) first = &c;
        records.emplace(*xz, &c);
    }
    if (first && first->cell_max[0] > first->cell_min[0]) {
        r.cell_size = first->cell_max[0] - first->cell_min[0];
        r.origin_x = first->cell_min[0];
    }
    std::map<std::pair<int, int>, std::uint32_t> cell_index;
    for (const auto& [asset, cells] : district.asset_cells)
        for (const auto& c : cells)
            if (const auto xz = pres_cell_coordinates(c)) cell_index.emplace(*xz, 0u);
    for (auto& [xz, index] : cell_index) { // sorted by name coordinates
        index = static_cast<std::uint32_t>(r.cells.size());
        render::StreamCell cell{static_cast<float>(xz.first), static_cast<float>(xz.second)};
        if (const auto it = records.find(xz); it != records.end()) {
            if (it->second->flag) { // never streamed: an empty box far away keeps it out of every block
                ++skipped_cells;
                cell.min_x = cell.min_z = 1e30f;
                cell.max_x = cell.max_z = 2e30f;
            } else {
                cell.min_x = it->second->cell_min[0];
                cell.min_z = it->second->cell_min[2];
                cell.max_x = it->second->cell_max[0];
                cell.max_z = it->second->cell_max[2];
            }
        }
        r.cells.push_back(cell);
    }
    r.sets.push_back({}); // 0: always
    std::map<std::pair<int, std::vector<std::uint32_t>>, std::uint16_t> ids;
    const auto set_of = [&](render::ResidencySet::Kind kind, std::vector<std::uint32_t> cells) -> std::uint16_t {
        std::sort(cells.begin(), cells.end());
        cells.erase(std::unique(cells.begin(), cells.end()), cells.end());
        const auto key = std::pair{static_cast<int>(kind), cells};
        if (const auto it = ids.find(key); it != ids.end()) return it->second;
        if (r.sets.size() >= 0xFFFEu) throw std::runtime_error("proxy world: too many residency sets");
        const auto id = static_cast<std::uint16_t>(r.sets.size());
        r.sets.push_back({kind, std::move(cells)});
        ids.emplace(key, id);
        return id;
    };
    r.material_set.assign(map.materials.size() + 1, 0);
    for (std::size_t i = 0; i < district.sources.size() && i < map.materials.size(); ++i) {
        const auto asset = district.sources[i].asset;
        std::uint16_t id = 0;
        if (const auto it = district.asset_cells.find(asset); it != district.asset_cells.end()) {
            std::vector<std::uint32_t> cells;
            bool global = false;
            for (const auto& c : it->second) {
                if (const auto xz = pres_cell_coordinates(c)) cells.push_back(cell_index.at(*xz));
                else global = true; // cPres_Global (never unloaded by the focus)
            }
            if (!global && !cells.empty()) id = set_of(render::ResidencySet::full, std::move(cells));
        }
        r.material_set[i + 1] = id;
        asset_sets[asset] = id;
    }
    if (proxy) {
        const auto base = map.materials.size();
        const auto unmerged = map.unmerged_geometry;
        const auto collision = map.geometry.collision.size();
        assets::merge_skate_object(map, proxy->map, {0.f, 0.f, 0.f}, 0.f, "proxy world");
        map.unmerged_geometry = unmerged;
        map.geometry.collision.resize(collision);
        r.material_set.resize(map.materials.size() + 1, 0);
        for (std::size_t j = 0; j < proxy->sources.size() && base + j < map.materials.size(); ++j) {
            std::vector<std::uint32_t> cells;
            if (const auto xz = pres_cell_coordinates(proxy->sources[j].cell))
                if (const auto it = cell_index.find(*xz); it != cell_index.end()) cells.push_back(it->second);
            r.material_set[base + j + 1] = set_of(render::ResidencySet::proxy, std::move(cells));
        }
    }
    return r;
}
// ==== skate 1 lods ==== the Skate 1 map's per-cell levels of detail (research/SKATE1_WORLD.md "Detail levels"): one MapResidency cell
// per Skate 1 collection (BAM.xss order: "c<x>_<z>_high" and "c<x>_<z>_low"), one set per district material = the cells holding its model
// (District::asset_cells; a model in the global cell is always drawn). Skate1Lod picks which collections draw each frame.
// ==== skate 1 proxy world ==== the pieces of DIST_ProxyWorld (load_skate1_district: asset cells "c<x>_<z>_proxy") are MapResidency cells
// after the collections, one per 200 m cell, in name order; Skate1Lod shows a piece while its cell is outside the focus tile's block.
render::MapResidency skate1_lod_residency(const assets::SkateMap& map, const assets::District& district, const assets::Skate1StreamLods& lods) {
    render::MapResidency r;
    r.cell_size = 200.f; // kCollectionBoxSize (assetstreamsystem.cpp); only the RENDER_STATS focus-cell print uses it here
    std::unordered_map<std::string, std::uint32_t> index;
    for (const auto& c : lods.cells) {
        index.emplace(c.name, static_cast<std::uint32_t>(r.cells.size()));
        r.cells.push_back({static_cast<float>(c.x), static_cast<float>(c.z), c.min_x, c.min_z, c.max_x, c.max_z});
    }
    std::set<std::string> proxy_names;
    for (const auto& [asset, names] : district.asset_cells)
        for (const auto& name : names)
            if (name.ends_with("_proxy")) proxy_names.insert(name);
    for (const auto& name : proxy_names) {
        int x = 0, z = 0;
        if (sscanf_s(name.c_str(), "c%d_%d_proxy", &x, &z) != 2) continue;
        index.emplace(name, static_cast<std::uint32_t>(r.cells.size()));
        const float fx = static_cast<float>(x), fz = static_cast<float>(z);
        r.cells.push_back({fx, fz, fx - 100.f, fz - 100.f, fx + 100.f, fz + 100.f});
    }
    r.sets.push_back({}); // 0: always
    std::map<std::vector<std::uint32_t>, std::uint16_t> ids;
    r.material_set.assign(map.materials.size() + 1, 0);
    for (std::size_t i = 0; i < district.sources.size() && i < map.materials.size(); ++i) {
        const auto it = district.asset_cells.find(district.sources[i].asset);
        if (it == district.asset_cells.end()) continue;
        std::vector<std::uint32_t> cells;
        bool global = false;
        for (const auto& name : it->second) {
            if (const auto c = index.find(name); c != index.end()) cells.push_back(c->second);
            else global = true; // the global cell (no level): always resident
        }
        if (global || cells.empty()) continue;
        std::sort(cells.begin(), cells.end());
        cells.erase(std::unique(cells.begin(), cells.end()), cells.end());
        auto [found, added] = ids.try_emplace(cells, static_cast<std::uint16_t>(r.sets.size()));
        if (added) {
            if (r.sets.size() >= 0xFFFEu) throw std::runtime_error("skate 1 lods: too many residency sets");
            r.sets.push_back({render::ResidencySet::full, std::move(cells)});
        }
        r.material_set[i + 1] = found->second;
    }
    return r;
}
// ==== skate 1 lods ==== cAssetStreamSystem::FindCollections (Skate 1 source, assetstreamsystem.cpp; RECOVERED) for the stream focus,
// then the activation rule of LoadComplete: the focus box is the focus +- kFocusBoxRadius (5 m) in x / z; the current tile is kept while
// that box still touches its cell (the octree query prefers the collection that is already current), else the cell the focus stands in
// becomes current. Its BAM.xml tile lists the high collections (at most 9: the cell and its 8 neighbours) and the low ones (at most 25:
// the 5 x 5 block). A box draws its high copy when the high collection is in that list; otherwise its low copy (LoadComplete activates a
// low collection only while its high one is not active, and deactivates it when the high one activates).
// ==== skate 1 proxy world ==== beyond the block retail draws DIST_ProxyWorld (research/SKATE1_WORLD.md "Far city"): the collections
// outside the tile's lists are not loaded, and the proxy's pixels inside proxyClipXZ = the tile centre +- 500 m (cAssetStreamSystem::
// UpdateProxyMap; diffusezclip.psh) are discarded, so it shows only outside the 5 x 5 block. Here (proxy_cells, the MapResidency cells
// after lods->cells): a proxy piece draws while its cell is outside the block; inside it a box draws its high copy when listed, else its
// low copy (HOST: retail shows the cell's DIST_ProxyHulls hull while a block cell has no active collection), a near-only box (3 cells)
// its high copy. Without the proxy (not read, SKATE3_SKATE1_PROXY=0, or no tile yet) every box outside the lists draws its low copy as
// before (the far level everywhere: 2 - 4 times the draw work, the user's "skate 1 is like nearly 100 fps lower", 2026-12-10).
// Retail loads one collection at a time; here the switch is immediate.
struct Skate1Lod {
    std::shared_ptr<const assets::Skate1StreamLods> lods;
    std::vector<std::pair<int, int>> proxy_cells; // the proxy pieces' cell centres (MapResidency cells after lods->cells)
    int tile = -1;                       // current BAM.xml tile, -1 before the first update
    std::vector<std::uint8_t> resident;  // per MapResidency cell: lods->cells, then proxy_cells
    std::uint32_t switches = 0;
    bool active() const { return lods && !lods->cells.empty(); }
    static bool proxy_enabled() { // HOST A / B: SKATE3_SKATE1_PROXY=0 draws the far level everywhere instead (the old rule)
        static const bool on = [] {
            char* v = nullptr; std::size_t n = 0; bool r = true;
            if (_dupenv_s(&v, &n, "SKATE3_SKATE1_PROXY") == 0 && v) r = *v != '0';
            std::free(v);
            return r;
        }();
        return on;
    }
    bool proxy_drawn() const { return tile >= 0 && !proxy_cells.empty() && proxy_enabled(); }
    // Returns true when the tile changed.
    bool update(float x, float z) {
        if (!active()) return false;
        constexpr float kFocusBoxRadius = 5.f;
        const auto& cells = lods->cells;
        const auto touches = [&](int c) {
            const auto& b = cells[static_cast<std::size_t>(c)];
            return b.min_x <= x + kFocusBoxRadius && b.max_x >= x - kFocusBoxRadius && b.min_z <= z + kFocusBoxRadius && b.max_z >= z - kFocusBoxRadius;
        };
        int next = tile;
        if (tile < 0 || !touches(lods->tiles[static_cast<std::size_t>(tile)].centre)) {
            int best = -1;
            float best_d = 0.f;
            for (const auto& [high, t] : lods->tile_of_high) {
                if (!touches(high)) continue;
                const auto& b = cells[static_cast<std::size_t>(high)];
                const float d = std::hypot(x - static_cast<float>(b.x), z - static_cast<float>(b.z));
                if (best < 0 || d < best_d) best = t, best_d = d;
            }
            if (best >= 0) next = best; // outside every tile: keep the last one (FindCollections keeps its lists)
        }
        const std::size_t total = cells.size() + proxy_cells.size();
        const bool changed = next != tile || resident.size() != total;
        if (!changed) return false;
        tile = next;
        ++switches;
        resident.assign(total, 0);
        std::vector<std::uint8_t> high_active(cells.size(), 0);
        if (tile >= 0)
            for (const int h : lods->tiles[static_cast<std::size_t>(tile)].high) high_active[static_cast<std::size_t>(h)] = 1;
        const bool proxy = proxy_drawn();
        int tx = 0, tz = 0;
        if (proxy) {
            const auto& centre = cells[static_cast<std::size_t>(lods->tiles[static_cast<std::size_t>(tile)].centre)];
            tx = centre.x, tz = centre.z;
        }
        // proxyClipXZ: the tile centre +- 500 m; cell centres lie on the same 200 m grid, so "inside" = at most two cells away
        const auto in_block = [&](int cx, int cz) { return std::abs(cx - tx) < 500 && std::abs(cz - tz) < 500; };
        for (std::size_t c = 0; c < cells.size(); ++c) {
            const auto& cell = cells[c];
            const bool shown = !proxy || in_block(cell.x, cell.z);
            if (cell.high) resident[c] = high_active[c] || (cell.pair < 0 && shown) ? 1 : 0;
            else resident[c] = shown && (cell.pair < 0 || !high_active[static_cast<std::size_t>(cell.pair)]) ? 1 : 0;
        }
        for (std::size_t p = 0; p < proxy_cells.size(); ++p)
            resident[cells.size() + p] = proxy && !in_block(proxy_cells[p].first, proxy_cells[p].second) ? 1 : 0;
        return true;
    }
};
} // namespace

// ==== skate 2 exposure ==== PostFX::Tonemap's luminance of a 32 x 16 RGBA8 scene meter picture (research/SHADER_LEAN.md 11): its
// extract's alpha, dot(saturate(colour^2), (0.3, 0.4, 0.3)), weighted (x y)^2 with x = column / 16, y = row / 8, the sum / 512.
static constexpr float skate2_meter_luminance(const std::array<std::uint8_t, 2048>& texels) {
    float sum = 0.f;
    for (unsigned row = 0; row < 16; ++row)
        for (unsigned column = 0; column < 32; ++column) {
            const auto* px = texels.data() + (row * 32u + column) * 4u;
            const float r = px[0] / 255.f, g = px[1] / 255.f, b = px[2] / 255.f;
            const float weight = (column / 16.f) * (row / 8.f);
            sum += std::clamp(.3f * r * r + .4f * g * g + .3f * b * b, 0.f, 1.f) * weight * weight;
        }
    return sum / 512.f;
}
// a white picture reads the weights' sum (10416 / 256 x 1240 / 64 / 512, the Rust port's test value), a black one 0
static_assert([] { std::array<std::uint8_t, 2048> white{}; for (auto& v : white) v = 255; const float l = skate2_meter_luminance(white);
                   return l > 1.5396f && l < 1.5398f && skate2_meter_luminance({}) == 0.f; }());

// ==== skate 1 exposure ==== (research/SHADER_LEAN.md 21) the luminance Skate 1's PostProcessor reads: the mean alpha of its
// smallest bloom buffer, which its bloom extract (the 0x27C-byte program at 0x821129B0 of its executable) writes as
// saturate((0.3 r + 0.5 g + 0.2 b) x (0.5 + a)) of the scene, a the scene's own alpha: the world programs' brightness
// saturate(dot(rgb, (0.3, 0.6, 0.1)) / 8) (PS_Fog_Bloom_Tone). HOST: the 32 x 16 scene meter's picture, which holds the scene
// before the last pass's x 1.41 (so x 1.41 here); the specular programs' extra alpha (spec_bias) is left out.
static constexpr float skate1_meter_luminance(const std::array<std::uint8_t, 2048>& texels) {
    float sum = 0.f;
    for (unsigned i = 0; i < 512; ++i) {
        const auto* px = texels.data() + i * 4u;
        const float r = std::min(px[0] / 255.f * 1.41f, 1.f), g = std::min(px[1] / 255.f * 1.41f, 1.f), b = std::min(px[2] / 255.f * 1.41f, 1.f);
        const float alpha = std::clamp((.3f * r + .6f * g + .1f * b) / 8.f, 0.f, 1.f);
        sum += std::clamp((.3f * r + .5f * g + .2f * b) * (.5f + alpha), 0.f, 1.f);
    }
    return sum / 512.f;
}
// a white picture reads 1 x (0.5 + 1 / 8), a black one 0
static_assert([] { std::array<std::uint8_t, 2048> white{}; for (auto& v : white) v = 255; const float l = skate1_meter_luminance(white);
                   return l > .6249f && l < .6251f && skate1_meter_luminance({}) == 0.f; }());

struct DebugViewer::Impl {
    std::chrono::steady_clock::time_point constructed_at = std::chrono::steady_clock::now(); // ==== loading times ==== offload at_ms
    DebugViewerOptions options;
    std::shared_ptr<CollisionWorld> world;
    std::map<std::string, std::uint32_t> dropper_material_bases; // object dropper palette: name -> material count before it
    std::map<std::uint64_t, std::uint32_t> park_material_bases;   // skate.Park palette: model -> material count before it
    std::map<std::string, DebugViewer::MissionHull, std::less<>> mission_hulls; // ==== career story ==== challenge hulls by group (stable addresses)
    std::optional<std::uint32_t> decoration_material_base; // ==== christmas ==== the decoration shell's place in the materials
    std::optional<std::uint32_t> decoration_tree_material; // ==== christmas ==== the trees' retail material (one-based world id)
    std::map<std::uint64_t, assets::SkateMap> park_models;        // skate.Park palette geometry (textures moved into the map)
    std::vector<assets::SkateRail> map_rails;               // .skate rails (grind splines)
    std::vector<assets::SkateExtension> map_grind_extensions; // WMET source identities
    Bounds bounds;
    std::shared_ptr<Win32Window> window;
    std::shared_ptr<VulkanRenderer> renderer;
    FreeFlyCamera camera;
    FreeFlyCamera gameplay_camera;
    bool host_gameplay_camera = false;
    std::optional<RetailWorldLighting> world_lighting;
    float water_time=0,water_frame_time=0;std::uint16_t water_frame=0;
    // ==== g_fAnimationTime ==== (research/UV_SCROLL_TICKER.md) the host's presentation clock (set_presentation_clock): the 60 Hz sim
    // frame and its interpolation fraction. TU3's WorldPresentation keeps the previous pair (mPrevFrame +0x50 as a float, mPrevDelta
    // +0x54) to step the animation time by their difference.
    std::optional<std::pair<std::uint32_t,float>> presentation_clock;
    bool presentation_clock_seen=false;
    // ==== cloth / hair ==== (research/CLOTH_HAIR.md) the skinned character's ROPA effects, rebuilt when the character changes;
    // cloth_step: this frame's presentation step (TU3 0x82782C48: |frame change + fraction change| / 60); cloth_reset: TU3
    // SkaterPresEntity+0x40C clear (a new character, new positions).
    std::optional<assets::ropa::SkaterCloth> character_cloth;
    bool character_cloth_dirty=true,cloth_reset=true;
    float cloth_step=0.f;
    float clock_previous_frame=0.f,clock_previous_fraction=0.f;
    FrameParams params;
    std::optional<assets::SkaterModel> rigid_board;
    std::vector<assets::SkateVertex> posed_board;
    std::optional<assets::SkaterModel> character; // GPU material ids, after the board
    std::vector<Mat4> character_poses;
    // ==== demo files ==== set_character_joint_poses_named's map (for the names / table it was made for): per live joint the
    // recorded index it takes, else -1
    std::vector<std::string> pose_map_names, pose_map_live;
    std::vector<std::int32_t> pose_map;
    // ==== cigarette smoke ==== character_lip_prop_tip's part, found once per character model (its vertex array): the joint and the
    // bind-space point of the lip prop's lit end, or none
    const void* lip_prop_model = nullptr; std::size_t lip_prop_vertices = 0;
    std::optional<std::pair<std::size_t, std::array<float, 3>>> lip_prop_tip;
    // Living world actors (ViewerOptions::extra_actor_models): the shared bundle (GPU material ids, like
    // `character`), the latest poses and, once needed, the collapsed vertices that hide the instance. Their slices of
    // posed_board persist between frames: an instance is re-skinned only when set_extra_actor_poses changed it (`dirty`).
    // `slot`: the bundle's look slot (actor_looks[slot - 1]; 0 none), shared by the instances of one bundle.
    struct ExtraActor { std::shared_ptr<assets::SkaterModel> model; std::vector<Mat4> poses; std::vector<assets::SkateVertex> hidden; bool dirty = true; std::uint32_t slot = 0;
                        std::uint32_t vertex_first = 0; // its slice of the skater model's vertices
                        Vec3 box_min{}, box_max{}; // the world box of its last skinned vertices (the renderer's per-instance cull)
                        float slice_top = -INFINITY; }; // the highest vertex y of its posed_board slice (-1e4 while hidden)
    std::vector<render::FrameParams::ActorView> actor_views; // FrameParams::actor_instances, rebuilt each frame
    std::vector<ExtraActor> extra_actors;
    // Per look slot: i_colorize_red, i_colorize_blue, opacity (FrameParams::actor_looks); each bundle's materials in
    // `skater` (first, count, colourised) until build_visual_map has assigned their GPU materials.
    std::vector<std::array<float, 12>> actor_looks;
    std::array<render::FrameParams::CasGraphic, 5> cas_graphics{}; // set_cas_graphics (Create-A-Skater live stamp placement)
    render::DynamicPropRanges pending_prop_ranges;  // set_dynamic_prop_ranges, consumed by the next set_dynamic_props
    render::FrameParams::ParkItems park_items;      // set_park_items (skate.Park editor item states)
    bool world_skatepark = false;                   // set_world_skatepark: RenderMan+0x34786 (the world's IsSkatePark, 8279EBA0)
    struct ActorBundleMaterials { std::uint32_t first = 0, slot = 0; std::vector<bool> colorize; };
    std::vector<ActorBundleMaterials> actor_bundle_materials;
    // DebugViewerOptions::swap_with_extra_actors: each bundle's materials (texture ids its own) and textures as read, its first
    // material in the skater model now and its GPU look data, for replace_character to append them after a new character.
    struct ExtraBundleSource {
        std::shared_ptr<assets::SkaterModel> model;
        decltype(assets::SkaterModel::materials) materials;
        std::vector<assets::SkateTexture> textures;
        std::uint32_t material_first = 0;
        ActorBundleMaterials gpu;
        std::uint32_t serial = 0; // ==== live looks ==== its number in the texture serials (live_texture_serials; 0: none yet)
    };
    std::vector<ExtraBundleSource> extra_bundle_sources;
    std::size_t player_vertex_end = 0; // posed_board: [0, board_vertex_count) board, then the character up to here, then the extra actors
    std::vector<std::size_t> actor_offsets; // each extra actor's first vertex in posed_board
    std::vector<std::function<void()>> collision_readers; // hold_collision_changes
    // ==== render thread ==== (research/PERFORMANCE.md) A normal frame's renderer->draw_frame (culling, command recording, submit,
    // present) runs on this worker while the host computes the next frame. The draw reads draw_params, whose lists are copies made
    // at launch (UI, ribbons / particles, splines, gizmo, labels, debug lines, the stream's change list) or data only frame() writes
    // (the skinned stream, actor views, residency), and frame() and every DebugViewer call that touches the renderer or those data
    // wait for it first (join_render). Frames with a capture, screenshot, photo, present dump, frame-time log or the last frame draw
    // on this thread as before. `presented` counts the frame at launch, and is taken back at the join if the draw reports no
    // present (swapchain recreation). SKATE3_RENDER_THREAD=0: every draw on this thread.
    struct RenderWorker {
        std::thread thread;
        std::mutex m;
        std::condition_variable wake, finished;
        std::function<bool()> job;
        bool busy = false, quit = false, result = true;
        std::exception_ptr error;
        RenderWorker() : thread([this] { run(); }) {}
        ~RenderWorker() {
            { const std::lock_guard lock(m); quit = true; }
            wake.notify_one();
            thread.join();
        }
        void run() {
            for (;;) {
                std::function<bool()> j;
                {
                    std::unique_lock lock(m);
                    wake.wait(lock, [&] { return quit || static_cast<bool>(job); });
                    if (!job) return;
                    j = std::move(job);
                    job = nullptr;
                }
                bool r = false;
                std::exception_ptr e;
                try { r = j(); } catch (...) { e = std::current_exception(); }
                // (a job submitted while this one ran keeps the worker busy: wait() must not return while it draws. It was set
                // false here, so after one draw launched without a join the host's joins stopped waiting: 2026-12-07)
                { const std::lock_guard lock(m); result = r; error = e; busy = static_cast<bool>(job); }
                finished.notify_all();
            }
        }
        void submit(std::function<bool()> j) {
            { const std::lock_guard lock(m); job = std::move(j); busy = true; }
            wake.notify_one();
        }
        bool wait() { // the job's result; its exception is rethrown here
            std::unique_lock lock(m);
            finished.wait(lock, [&] { return !busy; });
            if (error) std::rethrow_exception(std::exchange(error, nullptr));
            return result;
        }
    };
    std::unique_ptr<RenderWorker> render_worker;
    bool draw_in_flight = false;
    bool renderer_shared = false; // share_renderer: another viewer may use the renderer, so this one draws on its own thread
    FrameParams draw_params;
    std::vector<LineVertex> draw_tested, draw_on_top;
    std::vector<UiVertex> draw_ui_vertices, draw_window_ui_vertices, draw_aux_ui_vertices;
    std::vector<UiBatch> draw_ui_batches, draw_window_ui_batches, draw_aux_ui_batches;
    std::vector<RibbonVertex> draw_ribbons, draw_gizmo;
    std::vector<RibbonBatch> draw_ribbon_batches;
    std::vector<SplineBlock> draw_splines;
    std::vector<NeonPath> draw_neon_paths;
    std::vector<LabelVertex> draw_labels;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> draw_board_changes;
    static bool render_thread_enabled() {
        static const bool on = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_RENDER_THREAD") == 0 && v && *v == '0'; std::free(v); return !off; }();
        return on;
    }
    // One draw in flight at a time, process-wide (viewers can share a renderer: the loading screen's, then the game's): joining
    // waits for it whichever viewer launched it. Only the host thread launches and joins.
    static Impl*& in_flight() { static Impl* owner = nullptr; return owner; }
    // The thread that launches the draws (the host's). A join from any other thread is ignored: it took the draw in flight from
    // the host, whose next frame then went on (posed vertices, the draw's inputs, the next draw queued) while the render thread
    // still drew, and every later join stopped waiting: the Swap Skater hover's device lost (2026-12-07, user: "hovering over a
    // saved skater in swap skater after saving another crashes the game"; the picker's read called load_character_swap, which
    // joined, on its worker since 2026-11-19).
    static std::atomic<std::thread::id>& host_thread() { static std::atomic<std::thread::id> id{}; return id; }
    static void join_render() {
        if (const auto host = host_thread().load(); host != std::thread::id{} && host != std::this_thread::get_id()) {
            static std::atomic<int> told{0};
            if (told++ < 3) std::cout << "RENDER_THREAD a join from another thread is ignored (only the host thread joins its draws)\n";
            return;
        }
        Impl* owner = std::exchange(in_flight(), nullptr);
        if (!owner) return;
        owner->draw_in_flight = false;
        if (!owner->render_worker->wait()) { --owner->presented; --owner->fps_frames; } // no present after all (the old count never had it)
    }
    void launch_draw(const FrameParams& p, std::vector<LineVertex>& tested, std::vector<LineVertex>& on_top) {
        if (!render_worker) render_worker = std::make_unique<RenderWorker>();
        draw_params = p;
        draw_tested.swap(tested);
        draw_on_top.swap(on_top);
        draw_params.debug_tested = draw_tested;
        draw_params.debug_on_top = draw_on_top;
        draw_ui_vertices.assign(p.ui.vertices.begin(), p.ui.vertices.end());
        draw_ui_batches.assign(p.ui.batches.begin(), p.ui.batches.end());
        draw_params.ui = {draw_ui_vertices, draw_ui_batches};
        draw_window_ui_vertices.assign(p.window.ui.vertices.begin(), p.window.ui.vertices.end()); // ==== TAS tools ====
        draw_window_ui_batches.assign(p.window.ui.batches.begin(), p.window.ui.batches.end());
        draw_params.window.ui = {draw_window_ui_vertices, draw_window_ui_batches};
        draw_aux_ui_vertices.assign(p.aux.ui.vertices.begin(), p.aux.ui.vertices.end());
        draw_aux_ui_batches.assign(p.aux.ui.batches.begin(), p.aux.ui.batches.end());
        draw_params.aux.ui = {draw_aux_ui_vertices, draw_aux_ui_batches};
        draw_ribbons.assign(p.ribbons.begin(), p.ribbons.end());
        draw_ribbon_batches.assign(p.ribbon_batches.begin(), p.ribbon_batches.end());
        draw_params.ribbons = draw_ribbons;
        draw_params.ribbon_batches = draw_ribbon_batches;
        draw_gizmo.assign(p.park_gizmo.begin(), p.park_gizmo.end());
        draw_params.park_gizmo = draw_gizmo;
        draw_splines.assign(p.ribbon_splines.begin(), p.ribbon_splines.end());
        draw_params.ribbon_splines = draw_splines;
        draw_neon_paths.assign(p.neon_paths.begin(), p.neon_paths.end());
        draw_params.neon_paths = draw_neon_paths;
        draw_labels.assign(p.park_labels.begin(), p.park_labels.end());
        draw_params.park_labels = draw_labels;
        draw_board_changes.assign(p.board_vertex_changes.begin(), p.board_vertex_changes.end());
        draw_params.board_vertex_changes = draw_board_changes;
        draw_in_flight = true;
        in_flight() = this;
        host_thread() = std::this_thread::get_id();
        // HOST diagnostic SKATE3_RENDER_THREAD_DELAY_MS=N: each draw waits N ms first (a slow GPU frame: widens any host / render
        // thread overlap, the check of the Swap Skater device lost)
        static const int delay_ms = [] { char* v = nullptr; std::size_t n = 0; int ms = 0; if (_dupenv_s(&v, &n, "SKATE3_RENDER_THREAD_DELAY_MS") == 0 && v) ms = std::atoi(v); std::free(v); return std::clamp(ms, 0, 200); }();
        render_worker->submit([this] {
            if (delay_ms) std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
            return renderer->draw_frame(draw_params, nullptr);
        });
    }
    void wait_collision_readers() { if (collision_readers.empty()) return; for (auto& w : collision_readers) w(); collision_readers.clear(); }
    // posed_board ranges [first, count) written since the renderer last took them (FrameParams::board_vertex_changes); all of it
    // when board_changes_all. Cleared after the frame's draw calls (research/PERFORMANCE.md).
    std::vector<std::pair<std::uint32_t, std::uint32_t>> board_changes;
    bool board_changes_all = true;
    double extra_actor_ms = 0.0; std::uint64_t extra_actor_frames = 0; // skinning time since the last fps print
    float character_hand_curl{};
    std::array<float,2> board_steering{};
    float board_wobble_tilt=0.f,board_wobble_squish=0.f;
    bool board_at_rest=false; // set_board_at_rest: the trucks as built (a held board)
    std::size_t board_vertex_count = 0;
    std::optional<RetailShadowData> retail_shadows;
    DebugDraw debug;
    DebugDraw bodies_draw; // rebuilt every frame from the latest snapshot
    bool has_map = false;
    bool has_skater = false;
    bool preview_visible=true;
    bool body_debug_visible = true;
    bool has_board = false;
    float base_speed = 10.f;
    std::uint64_t presented = 0, fps_frames = 0;
    std::chrono::steady_clock::time_point last, fps_start;
    std::chrono::steady_clock::time_point pace_deadline{}; // --max-frame-rate: the earliest start of the next frame
    bool frame_cap_on = true; // F3
    double fps = 0.0;
    int screenshot_index = 0, resize_step = 0;
    std::optional<std::filesystem::path> pending_screenshot;
    std::function<void(const Capture&)> pending_capture; // request_capture (host portrait pass)
    bool capture_without_ui = false;                      // request_capture(..., true): that frame has no UI layer
    bool capture_cube = false;                            // ==== baked reflections ==== request_capture(..., ..., true): with the live cube
    // ==== demo render ==== set_offline_render: the frame length, where each presented image goes, and the texture cell a wait gave up on
    double offline_frame_seconds = 0.0;
    std::function<void(const Capture&)> frame_sink;
    bool sink_without_ui = false;
    std::optional<std::string> offline_stream_gave_up;
    std::unique_ptr<blend_export::Recorder> blend_recorder; // ==== blend export ==== (options.blend_export) and the clip's drawn map triangles
    std::vector<std::uint8_t> blend_drawn_opaque, blend_drawn_blend;
    std::string blend_failed; // why the recording stopped (the video goes on)
    Capture offline_capture; // kept between frames: a video frame is 12 MB at 2160x1440, not allocated anew each time
    render::Extent lens_video_size{}; // ==== lens supersample ==== a video frame drawn at twice this: halved before frame_sink
    // ==== lens supersample ==== (user 2026-12-18: "the rendering of the character looks low res") a strong fisheye is bent out of
    // one wide rendered picture and stretches its middle (3.4x at the Replay Editor's 10 mm): that frame is drawn at twice the size
    // (at most the 200% Resolution Scale gives). A video's frame only at exactly twice its own size, halved again (lens_video_size).
    float lens_supersample(const render::FrameParams::ReplayFx& f) {
        const float a = std::clamp(f.fisheye, 0.f, 1.f);
        if (a <= 0.f || !(f.lens_tan > 0.f) || !(f.lens_half > 0.f) || !renderer) return 1.f;
        const float middle = ((1.f - a) * std::tan(f.lens_half) + a * f.lens_half) / f.lens_tan; // picture pixels a screen pixel spans
        if (middle > .8f) return 1.f;
        render::RenderResolution r = renderer->resolution();
        const float scale = r.scale > 0.f ? r.scale : 1.f, boost = std::clamp(2.f / scale, 1.f, 2.f);
        const render::Extent output{renderer->width(), renderer->height()};
        const auto own = render::internal_extent(r, output);
        r.scale = scale * boost;
        const auto big = render::internal_extent(r, output);
        if (std::uint64_t{big.width} * big.height > 7680ull * 4320ull) return 1.f; // shortcut: an 8K picture at most (memory); past it as before
        if (!frame_sink) return boost;
        if (boost != 2.f || big.width != 2 * own.width || big.height != 2 * own.height) return 1.f;
        lens_video_size = own;
        return 2.f;
    }
    std::optional<DebugViewer::PhotoFrame> photo_frame; // ==== skater photo ==== set_photo_frame: the next frame draws it off screen
    bool presentation_held = false;                      // ==== skater photo ==== set_presentation_held: no draw, no present
    // HOST diagnostic (SKATE3_PRESENT_DUMP=<folder>[,<frames>]): every presented frame's image is read back (the internal image the
    // present blits into the window); the last <frames> (default 40) of each scene's viewer are written to
    // <folder>/scene<n>_presented<k>.png when that viewer finishes. Held frames are counted in the log, not drawn.
    struct PresentDump {
        std::filesystem::path folder;
        std::size_t keep = 40;
        int scene = 0;
        std::uint64_t held = 0;
        std::deque<std::pair<std::uint64_t, Capture>> frames;
    } present_dump;
    void flush_present_dump() {
        if (present_dump.folder.empty()) return;
        std::error_code ec;
        skate3::io::create_directories(present_dump.folder, ec);
        for (const auto& [k, c] : present_dump.frames) {
            const auto file = present_dump.folder / ("scene" + std::to_string(present_dump.scene) + "_presented" + std::to_string(k) + ".png");
            write_png_rgba(file, c.rgba, c.width, c.height);
        }
        std::cout << "PRESENT_DUMP scene " << present_dump.scene << ": wrote " << present_dump.frames.size() << " presented frames ("
                  << (present_dump.frames.empty() ? 0 : present_dump.frames.front().first) << ".." << (present_dump.frames.empty() ? 0 : present_dump.frames.back().first)
                  << ") to " << present_dump.folder.string() << ", " << present_dump.held << " held frames\n";
        present_dump.frames.clear();
    }
    // ==== replay-camera-menu ==== set_replay_look (one frame) and the inputs of the default colour matrix (post_fx/colour_matrix, the
    // stand-in for TU3's block A at Presentation+0x7A90, whose fill was not traced: PROVISIONAL)
    std::optional<DebugViewer::ReplayLook> replay_look;
    bool cameraman = false; // ==== cameraman ==== set_cameraman: the fisheye final pass in play
    bool cameraman_logged = false;
    std::optional<render::FrameParams::ReplayFx> replay_fx; // ==== replay studio ==== set_replay_fx (one frame)
    float host_bloom_medium = 1.f, host_bloom_fine = 1.f;     // ==== Realistic Mod ==== set_host_bloom
    std::array<float, 3> host_lens{1.f, 1.f, 1.f};             // ==== Realistic Mod ==== set_host_lens (x lens_warp)
    std::optional<std::array<float, 3>> lens_warp; // ==== Party Play ==== postfx/main's fisheye warp (the fisheye pass's f_Fisheye_Warp)
    std::vector<render::RibbonVertex> replay_overlay;
    struct ColourInputs { float c = 1.f, m = 0.5f, s = 1.f; std::array<float, 4> b{}, k{1.f, 1.f, 1.f, 0.f}; };
    std::array<ColourInputs, 2> colour_defaults{}; // near, far
    // ==== cheat codes ==== zombie mode's grade (set_zombie_look): post_fx / colour_matrix_zombiemode (near, far), when the database has it
    std::optional<std::array<ColourInputs, 2>> zombie_colour;
    bool zombie_look = false, zombie_look_logged = false;
    // ==== Hall of Meat ==== (set_hom_bail) post_fx / colour_matrix_hall_of_meat (near, far) and hom_slomo_effect's f_Hom_Params /
    // f_Hom_Vig_Params, when the database has them
    std::optional<HomBail> hom_bail;
    std::optional<std::array<ColourInputs, 2>> hom_colour;
    std::array<std::array<float, 4>, 2> hom_uber{};
    // the bones x-ray (set_hom_skeleton): the bones' model, each of its joints' index in the shown character, and this frame's triangles
    std::shared_ptr<const assets::SkaterModel> hom_skeleton;
    std::uint32_t hom_skeleton_texture = ~0u;
    std::vector<std::string> hom_joints_of; // the character joints hom_joint_map was made for
    std::vector<std::int32_t> hom_joint_map;
    std::vector<Mat4> own_rest_poses;       // a full character's game poses before they were put on its own bones
    std::vector<assets::SkateVertex> hom_skinned;
    std::vector<BoneVertex> hom_bone_vertices;
    std::vector<std::uint32_t> hom_bone_indices;
    void pose_hom_bones() {
        hom_bone_vertices.clear();
        hom_bone_indices.clear();
        if (!hom_bail || !hom_skeleton || !character || !character->skin || character_poses.empty()) return;
        const auto& bones = *hom_skeleton;
        const auto& live = character->skin->joint_names;
        const auto& poses = own_rest_poses.size() == character_poses.size() ? own_rest_poses : character_poses;
        if (hom_joint_map.size() != bones.skin->joint_names.size() || hom_joints_of != live) {
            hom_joints_of = live;
            const auto find = [&](const std::string& name) {
                const auto at = std::find_if(live.begin(), live.end(), [&](const std::string& n) { return _stricmp(n.c_str(), name.c_str()) == 0; });
                return at == live.end() ? -1 : static_cast<std::int32_t>(at - live.begin());
            };
            hom_joint_map.assign(bones.skin->joint_names.size(), -1);
            std::size_t missing = 0;
            float bind_difference = 0.f; // the bones and the skater are parts of one rig: 0
            for (std::size_t j = 0; j < hom_joint_map.size(); ++j) {
                for (std::int32_t k = static_cast<std::int32_t>(j); k >= 0 && hom_joint_map[j] < 0; k = bones.skin->joint_parents[static_cast<std::size_t>(k)])
                    hom_joint_map[j] = find(bones.skin->joint_names[static_cast<std::size_t>(k)]); // else its nearest ancestor's
                if (hom_joint_map[j] < 0) { ++missing; hom_joint_map[j] = std::max(0, find("Hips")); }
                else if (const auto at = static_cast<std::size_t>(hom_joint_map[j]); at < character->skin->inverse_bind.size() && live[at] == bones.skin->joint_names[j])
                    for (std::size_t i = 0; i < 16; ++i) bind_difference = std::max(bind_difference, std::abs(character->skin->inverse_bind[at][i] - bones.skin->inverse_bind[j][i]));
            }
            std::cout << "HOM bones x-ray: " << hom_joint_map.size() << " joints, " << missing << " not on this skater, bind difference " << bind_difference << '\n';
        }
        std::vector<Mat4> joints(hom_joint_map.size());
        for (std::size_t j = 0; j < joints.size(); ++j) {
            const auto at = static_cast<std::size_t>(hom_joint_map[j]);
            if (at >= poses.size()) return;
            joints[j] = poses[at];
        }
        hom_skinned.resize(bones.vertices.size());
        skin_character_vertices_into(bones, joints, hom_skinned);
        const auto colour_of = [&](std::uint32_t material) -> const std::optional<std::array<float, 3>>* {
            return material - 1 < hom_bail->bones.size() && hom_bail->bones[material - 1] ? &hom_bail->bones[material - 1] : nullptr;
        };
        for (std::size_t i = 0; i + 2 < bones.indices.size(); i += 3)
            if (colour_of(bones.vertices[bones.indices[i]].material))
                hom_bone_indices.insert(hom_bone_indices.end(), bones.indices.begin() + static_cast<std::ptrdiff_t>(i), bones.indices.begin() + static_cast<std::ptrdiff_t>(i + 3));
        if (hom_bone_indices.empty()) return;
        hom_bone_vertices.resize(hom_skinned.size());
        for (std::size_t i = 0; i < hom_skinned.size(); ++i) {
            const auto& v = hom_skinned[i];
            float bz;
            std::memcpy(&bz, v.tangent_frame, sizeof bz);
            const Vec3 n = cross({v.normal[0], v.normal[1], v.normal[2]}, {v.decal_uv[0], v.decal_uv[1], bz}); // native frames: T x B
            const auto* c = colour_of(v.material);
            const auto rgb = c ? **c : std::array<float, 3>{};
            hom_bone_vertices[i] = {{v.position[0], v.position[1], v.position[2]}, {n.x, n.y, n.z}, {v.uv[0], v.uv[1]}, {rgb[0], rgb[1], rgb[2]}};
        }
    }
    // ApplyFX_NEW 0x827F13D8 (the port's re-expression; see load_park_postfx): contrast c, midpoint m, saturation s, add b, modulate k.
    static void apply_fx(float c, float m, float s, std::array<float, 4> b, std::array<float, 4> k, std::array<float, 4>* rows) {
        const float sat[3][3] = {{0.3f + 0.7f * s, 0.6f * (1.f - s), 0.1f * (1.f - s)},
                                 {0.3f * (1.f - s), 0.6f + 0.4f * s, 0.1f * (1.f - s)},
                                 {0.3f * (1.f - s), 0.6f * (1.f - s), 0.1f + 0.9f * s}};
        for (int i = 0; i < 3; ++i) {
            float w = 0.f;
            for (int j = 0; j < 3; ++j) { rows[i][j] = k[i] * c * sat[i][j]; w += sat[i][j] * (b[j] + m * (1.f - c)); }
            rows[i][3] = k[i] * w;
        }
    }
    // World auto exposure (research/AUTO_EXPOSURE.md). Tuning RECOVERED from db.big rendering/auto_exposure (min 0.75, max 2.5,
    // target luminance 0.25, damping 0.5); the metering is HOST: every 15th frame a readback of the internal image, each
    // channel inverted through the map shader's tone_out, log-averaged, divided by the exposure it was drawn with.
    struct AutoExposure {
        bool enabled = false, metering = false;
        float min = .75f, max = 2.5f, target = .25f, damping = .5f, goal = 0.f, last_scene = 0.f;
        std::uint64_t next_sample = 0;
    } auto_exposure;
    // ==== skate 2 exposure ==== (research/SHADER_LEAN.md 11) Skate 2's own auto exposure in its world. Tuning RECOVERED from its
    // skater.vlt (`rendering` 0x2B00CF9BB190CE8D: target, min, max, damping); the rule is PostFX::Tonemap's (0x82828f68 /
    // 0x82829248, as the Rust port's render_postfx_math.rs has it): once a 60 Hz step, exposure = clamp(((target - luminance) x
    // damping + 1) x exposure, min, max), the luminance its 32 x 16 surface's with the weights (x y)^2 / 512. HOST: the surface is
    // the renderer's scene meter (FrameParams::scene_meter), a few frames old as the game's is delayed.
    // The tuning is the painted area's (WorldPainter layer eExposure at the camera, as the colour cube / fog / sky: its `rendering`
    // collection, the default set on a miss), each value blended in over 5 s (BlendAttribCollection, RenderMan 0x82854268).
    // ==== skate 1 exposure ==== (research/SHADER_LEAN.md 21) the same rule runs Skate 1's world (PostProcessor's PostFX update, Skate 1
    // source sk8/code/render/PostProcessor.cpp: exposure = clamp(((tonemap_desiredluminance - luminance) x tonemap_damping + 1) x
    // exposure, min, max), written to its materials' exposure.x), with its one tuning set (read_skate1_tonemap) and its own
    // luminance (skate1_meter_luminance): `skate1`.
    struct Skate2Exposure {
        bool on = false, skate1 = false;
        float target = 0.f, min = 0.f, max = 0.f, damping = 0.f, exposure = 1.f, luminance = -1.f, time = 0.f;
        std::uint64_t serial = 0;
        std::uint64_t area = 0; // the area's collection key (0: the default set)
        std::array<float, 4> defaults{}, from{}, to{};
        float blend = 1.f;
    } skate2_exposure;
    // target, min, max, damping of one of Skate 2's `rendering` auto-exposure collections
    static std::optional<std::array<float, 4>> skate2_exposure_set(const assets::AttribDatabase& vault, std::uint64_t key) {
        const auto* set = vault.find_collection(assets::attrib_hash64("rendering"), key);
        if (!set) return std::nullopt;
        constexpr std::uint64_t fields[4]{0x1458F4FD2118E6CFull, 0x971D1DC6E522CF09ull, 0xA3BC00DBC916B065ull, 0x9807FA11BF89A40Eull};
        std::array<float, 4> v{};
        for (unsigned k = 0; k < 4; ++k) {
            const auto f = vault.resolve_field(*set, fields[k]);
            if (!f || !f->value) return std::nullopt;
            v[k] = f->value->as_float();
        }
        if (!(v[0] > 0.f) || !(v[1] > 0.f) || !(v[2] >= v[1])) return std::nullopt;
        return v;
    }
    static float tone_out_scalar(float xe) { // renderer/shaders/map.frag tone_out, one channel
        const float t1 = std::clamp(1.f - xe, 0.f, 1.f);
        const float tm = std::max(xe * .25f + .75f, 1.f) - t1 * t1;
        return std::clamp(std::sqrt(std::max(tm * .5f, 0.f)) * 1.41f, 0.f, 1.f);
    }
    // ==== world streaming ==== TU3's per-update stream step (cGameAssetManager::Update 82477A68 -> UpdateAssetStreamManager 82479C30)
    // with the focus at the skater (Pres_ / Sim_LocalPlayerStreamerController::UpdateStreamer 8272AA88 / 8272AB80).
    // The stream focus: the host's override (--fixed-camera / --stream-path start), else the skater, else the followed body, else the
    // camera. The texture stream and the map's Pres cell residency (FrameParams::stream_focus, the proxy world) share it.
    std::array<float, 3> stream_focus_point() const {
        if (replay_stream_focus) {
            const auto& eye = (*replay_stream_focus)[0];
            return {eye.x, eye.y, eye.z};
        }
        std::array<float, 3> f{camera.position.x, camera.position.y, camera.position.z};
        if (stream_focus_override) f = *stream_focus_override;
        else if (const BodyTransform* b = body(options.skater_body_id)) f = {b->position[0], b->position[1], b->position[2]};
        else if (const BodyTransform* b2 = follow_id ? body(*follow_id) : nullptr) f = {b2->position[0], b2->position[1], b2->position[2]};
        return f;
    }
    void stream_world_textures() {
        if (!world_textures || world_texture_ids.empty()) return;
        const std::array<float, 3> f = stream_focus_point();
        // A teleport (TU3 StateLoading::DoTeleport 82706F50 -> the blocking load sub_828A3708): the focus jumped further than one cell
        // in a frame; wait for the new cells instead of showing the low-resolution copies (HOST threshold: one 100 m cell).
        const bool jump = !replay_stream_focus && stream_last_focus &&
            std::hypot(f[0] - (*stream_last_focus)[0], f[2] - (*stream_last_focus)[1]) > 100.f;
        std::optional<std::array<float, 2>> skater;
        if (replay_stream_focus) {
            const auto& at = (*replay_stream_focus)[1];
            skater = std::array<float, 2>{at.x, at.z};
        } else stream_last_focus = std::array<float, 2>{f[0], f[2]};
        world_textures->set_focus(f[0], f[2], skater);
        const auto began = std::chrono::steady_clock::now();
        // ==== demo render ==== an offline render waits for the cells around the focus every frame (the game may be drawing far faster
        // or slower than it plays, so nothing may depend on how long loading takes). A wait that ran out is not repeated until the
        // focus cell changes: a cell that cannot load must not cost three seconds a frame.
        bool wait = jump;
        if (!wait && offline_frame_seconds > 0.0) { // only while cells are owed: the wait sleeps between its rounds
            const auto owed = world_textures->stats();
            if (offline_stream_gave_up && *offline_stream_gave_up != owed.focus_cell) offline_stream_gave_up.reset();
            wait = !offline_stream_gave_up && (owed.pending_loads > 0 || owed.loaded_cells < owed.wanted_cells);
        }
        const auto changes = wait ? world_textures->load_focus_blocking(std::chrono::milliseconds(3000)) : world_textures->poll();
        if (wait && !jump && std::chrono::steady_clock::now() - began >= std::chrono::milliseconds(2900)) {
            offline_stream_gave_up = world_textures->stats().focus_cell;
            std::cout << "STREAM_TEX offline render: cell " << *offline_stream_gave_up << " did not finish loading in 3 s; drawing on\n";
        }
        if (changes.empty()) return;
        std::size_t in = 0, out = 0;
        for (const auto& c : changes) {
            (c.high ? in : out) += 1;
            if (const auto it = world_texture_ids.find(c.key); it != world_texture_ids.end()) {
                if (blend_recorder) blend_recorder->saw_texture(it->second, c.high); // ==== blend export ==== the best copy the clip saw
                renderer->stream_map_texture(it->second, c.high);
            }
        }
        if (wait) renderer->flush_streamed_textures();
        const auto st = world_textures->stats();
        std::cout << "STREAM_TEX frame " << presented << " focus " << f[0] << ',' << f[2];
        if (skater) std::cout << " replay_skater " << (*skater)[0] << ',' << (*skater)[1];
        std::cout << " cell " << st.focus_cell << " +" << in << " -" << out
                  << " cells " << st.loaded_cells << '/' << st.wanted_cells << " pending " << st.pending_loads << " streamed_mb " << (st.streamed_bytes >> 20)
                  << " cell_ms " << st.last_cell_ms << (jump ? " teleport_ms " + std::to_string(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count()) : std::string())
                  << '\n';
    }

    // ==== skate 1 world ==== Skate 1's colour grade (PostFX::UpdateColourCubeBegin / GetColourCubeIndexFromViewPosition): the region the
    // world-painter colour layer paints under the camera names a cube; a change of region blends the old cube into the new one, and
    // a change that comes while a blend runs waits for it to end. The first update snaps to the camera's region. HOST: the blend is a
    // CPU mix of the two cubes uploaded as the colour LUT (renderer->update_colour_lut_texture, at most 20 times a second).
    void update_skate1_grade(float dt, float x, float z) {
        auto& g = skate1_grade;
        if (g.cubes.empty() || !g.layer) return;
        const auto painted = g.layer->region_at(x, z);
        int region_cube = -1;
        if (painted) {
            const auto found = std::find(assets::kSkate1ColourRegions.begin(), assets::kSkate1ColourRegions.end(), *painted);
            if (found != assets::kSkate1ColourRegions.end()) region_cube = static_cast<int>(found - assets::kSkate1ColourRegions.begin());
        }
        const auto upload = [&](const assets::SkateTexture& texture) {
            try { renderer->update_colour_lut_texture(texture); } catch (const std::exception& e) { std::cout << "COLOUR_GRADE Skate 1 upload failed: " << e.what() << '\n'; g.active = false; }
        };
        if (g.current < 0) { // the first frame: no blend into the picture the player has not seen
            g.current = g.target = region_cube >= 0 ? region_cube : 0;
            g.blend = 1.f;
            upload(g.cubes[static_cast<std::size_t>(g.current)]);
            std::cout << "COLOUR_GRADE Skate 1 start region 0x" << std::hex << (painted ? *painted : 0u) << std::dec << " cube " << assets::skate1_colour_cube_name(painted ? *painted : 0u) << '\n';
            return;
        }
        if (g.blend >= 1.f) { // at rest: a new region starts a blend
            if (region_cube < 0 || region_cube == g.current) return;
            g.target = region_cube;
            g.blend = 0.f;
            g.since_upload = 1.f;
            std::cout << "COLOUR_GRADE Skate 1 region 0x" << std::hex << *painted << std::dec << " ("<< assets::skate1_colour_cube_name(*painted) << ") blend from "
                      << assets::skate1_colour_cube_name(assets::kSkate1ColourRegions[static_cast<std::size_t>(g.current)]) << '\n';
        }
        g.blend = std::min(1.f, g.blend + dt / kSkate1CubeBlendSeconds);
        g.since_upload += dt;
        if (g.blend < 1.f && g.since_upload < .05f) return;
        g.since_upload = 0.f;
        const auto& from = g.cubes[static_cast<std::size_t>(g.current)];
        const auto& to = g.cubes[static_cast<std::size_t>(g.target)];
        assets::SkateTexture mixed = to;
        if (g.blend < 1.f) {
            const float t = g.blend;
            for (std::size_t i = 0; i < mixed.rgba.size(); ++i)
                mixed.rgba[i] = static_cast<std::uint8_t>(std::lround(from.rgba[i] + (to.rgba[i] - static_cast<float>(from.rgba[i])) * t));
        }
        upload(mixed);
        if (g.blend >= 1.f) g.current = g.target;
    }

    void meter_exposure(const Capture& c, float drawn_with) {
        static const std::array<float, 256> inverse = [] { // display byte -> tone_out input (bisection; tone_out is monotonic)
            std::array<float, 256> t{};
            for (int b = 0; b < 256; ++b) {
                float lo = 0.f, hi = 4.f; const float want = b / 255.f;
                for (int k = 0; k < 40; ++k) { const float mid = .5f * (lo + hi); (tone_out_scalar(mid) < want ? lo : hi) = mid; }
                t[static_cast<std::size_t>(b)] = .5f * (lo + hi);
            }
            return t;
        }();
        if (!c.width || !c.height || c.rgba.size() < std::size_t(c.width) * c.height * 4 || drawn_with <= 0.f) return;
        double log_sum = 0.0; std::size_t n = 0;
        for (std::uint32_t y = 4; y < c.height; y += 8) for (std::uint32_t x = 4; x < c.width; x += 8) {
            const auto* px = c.rgba.data() + (std::size_t(y) * c.width + x) * 4;
            const float lum = .2126f * inverse[px[0]] + .7152f * inverse[px[1]] + .0722f * inverse[px[2]];
            log_sum += std::log(lum + 1e-3f); ++n;
        }
        if (!n) return;
        const float scene = static_cast<float>(std::exp(log_sum / static_cast<double>(n))) / drawn_with;
        auto_exposure.last_scene = scene;
        auto_exposure.goal = std::clamp(auto_exposure.target / std::max(scene, 1e-4f), auto_exposure.min, auto_exposure.max);
    }
    std::string status, snapshot_error;
    std::vector<UiVertex> ui_vertices;
    std::vector<UiBatch> ui_batches;
    // ==== TAS tools ==== (HOST) "Beside" (FrameParams::window) and "Pop out" (the tool window, FrameParams::aux)
    std::vector<UiVertex> window_ui_vertices, aux_ui_vertices;
    std::vector<UiBatch> window_ui_batches, aux_ui_batches;
    std::optional<std::array<float, 4>> window_game_area;
    std::array<float, 4> window_clear{0.f, 0.f, 0.f, 1.f}, aux_clear{0.f, 0.f, 0.f, 1.f};
    std::unique_ptr<Win32Window> tool_window;
    std::vector<RibbonVertex> ribbon_vertices;
    std::vector<RibbonBatch> ribbon_batches;
    std::vector<RibbonVertex> particle_vertices; // set_particles (retail particles, before the ribbons)
    std::vector<RibbonBatch> particle_batches;
    std::vector<RibbonVertex> merged_ribbon_vertices; // the frame's particles + ribbons (FrameParams::ribbons)
    std::vector<RibbonVertex> card_vertices; // ==== christmas ==== set_decoration_cards (after the ribbons)
    std::vector<RibbonBatch> card_batches;
    std::vector<RibbonBatch> merged_ribbon_batches;
    std::vector<RibbonVertex> park_gizmo; // set_park_gizmo (the skate.Park axis gizmo pass)
    std::vector<SplineBlock> ribbon_splines; // set_ribbon_splines (spline_defaultVS constants)
    std::vector<NeonPath> neon_paths;        // set_neon_paths
    std::vector<LabelVertex> park_labels;    // set_park_labels (the skate.Park ribbon labels)
    render::ScreenBlur screen_blur;
    std::optional<TransformSnapshot> snapshot;
    std::unordered_map<std::uint32_t, BodyShape> shapes;
    std::optional<std::uint32_t> follow_id, last_follow_id;
    float follow_distance = 6.f;
    // ==== world streaming ==== (research/WORLD_STREAMING_TEXTURES.md)
    std::unique_ptr<assets::WorldTextureStream> world_textures;
    std::unordered_map<std::string, std::uint32_t> world_texture_ids; // streamed key -> one-based map texture id
    std::optional<assets::WorldSky> native_sky; // the world row's sky read from the game data (native districts)
    bool skate2_world = false; // ==== skate 2 world ==== the district is Skate 2's San Vanelona (DistrictStream::skate2)
    std::filesystem::path skate2_data; // ==== skate 2 world ==== its Skate 2 data folder (DistrictStream::skate2)
    std::shared_ptr<const std::vector<assets::Skate2CubeLayerRecord>> skate2_cube_layer; // ==== skate 2 world ==== from the district read
    // ==== skate 2 world ==== Skate 2's colour grade (assets/skate2_grade.hpp): the painted cube under the camera, blended like PostFX.
    std::shared_ptr<const assets::Skate2ColourGrade> skate2_grade;
    assets::ColourCubeBlend skate2_cube_blend;
    std::uint64_t skate2_cube_logged = 0;
    bool skate2_cube_on = false; // the cube grades the frame (options.colour_grade)
    // ==== skate 2 world ==== Skate 2's fog and sky (assets/skate2_grade.hpp Skate2EnvironmentBlend): eFog / eSky at the camera.
    assets::Skate2EnvironmentBlend skate2_environment_blend;
    bool skate2_environment_on = false;
    std::uint64_t skate2_fog_logged = 0, skate2_sky_logged = 0;
    // ==== skate 2 world ==== Skate 2's sun (assets/skate2_grade.hpp Skate2Sun): its sun map at the skater, each frame.
    std::shared_ptr<const assets::Skate2Sun> skate2_sun;
    std::optional<Vec3> skate2_sun_now;
    Vec3 skate2_sun_logged{};
    // ==== skate 1 lighting ==== Skate 1's sun (assets/skate1_world.hpp read_skate1_sun: the `rendering` default LightPosition), fixed.
    std::optional<Vec3> skate1_sun;
    // The sun the shadows are fitted to: Skate 2's own in its world, Skate 1's in its, else the render location's sun_position.
    Vec3 world_sun() const { return skate2_sun_now ? *skate2_sun_now : skate1_sun ? *skate1_sun : retail_shadows->sun; }
    // ==== skate 1 world ==== the district is Skate 1's San Vanelona: its colour grade (research/SKATE1_WORLD.md "Colour grade"). Skate 1
    // grades with nine cubes picked by the camera's position from the world-painter colour layer and blends two of them when the camera
    // crosses into another region (PostFX::UpdateColourCubeBegin). PROVISIONAL: the blend's length (BLEND_INC is not in the source): 1 s.
    bool skate1_world = false;
    // ==== skate it world ==== the district is a Skate It level (assets/skate_it_world.hpp): fixed exposure, no colour grade (PROVISIONAL)
    bool skate_it_world = false;
    struct Skate1Grade {
        std::shared_ptr<const assets::Skate1ColourLayer> layer;
        std::vector<assets::SkateTexture> cubes; // assets::kSkate1ColourRegions order, as colour LUTs
        int current = -1, target = -1;           // cube indices
        float blend = 1.f;                       // 0..1 from current to target; 1 = at rest on `current`
        float since_upload = 1.f;
        bool active = false;
    } skate1_grade;
    std::filesystem::path skate1_data_dir;
    static constexpr float kSkate1CubeBlendSeconds = 1.f;
    std::string district_cache_identity; // the loaded district's source (stream archive / package: path, size, time) for the load caches
    std::optional<std::array<float, 3>> stream_focus_override;
    std::optional<std::array<Vec3, 2>> replay_stream_focus;
    std::vector<std::uint8_t> replay_resident_cells;
    std::optional<std::array<float, 2>> stream_last_focus;
    std::FILE* frame_times = nullptr; // SKATE3_FRAME_TIMES=<csv>: one line per presented frame (frame interval, stream uploads)
    std::chrono::steady_clock::time_point frame_times_last{};
    bool low_camera = false;
    bool text_input = false; // host text entry: the viewer's own key controls are suspended
    float host_wheel = 0.f, host_look_dx = 0.f, host_look_dy = 0.f; // ==== replay studio ==== this frame's wheel / right-drag (the game: not the viewer's)
    bool board_trucks_hidden = false; // ==== cheat codes ==== mcfly: the trucks and wheels drawn at zero scale (0x8278E270)
    // ==== cheat codes ==== onion (set_hat_scale): the scale the character's hat vertices are at now (1 = as built; a new character
    // or set_character_positions puts it back to 1), and each living-world skater bundle's
    float character_hat_scale = 1.f;
    std::unordered_map<const assets::SkaterModel*, float> actor_hat_scale;
    bool player_hidden = false;       // set_player_hidden
    bool low_camera_initialized = false;
    Vec3 low_camera_position{};
    float follow_speed = 0.f;
    std::optional<RayHit> pick;
    bool open = true;

    // 827FFFB0 82800014..82800098 (research/SHADOWS.md 9): S+0 = the world's IsSkatePark (RenderMan+0x34786) unless the
    // RenderMan+0x20 override is set, which only the Create-A-Skater camera / the trick guide write (the port's "cas" location).
    // HOST A / B switch: SKATE3_PARK_CSM_OFF=1 keeps the open-world set (S+0 = 0) in park worlds too.
    bool park_shadow_world() const {
        static const bool off = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_PARK_CSM_OFF") == 0 && v && *v == '1'; std::free(v); return on; }();
        return world_skatepark && options.shadow_location != "cas" && options.shadow_location != "trick_guide" && !off;
    }
    float character_top = -INFINITY; // highest posed board / character / actor vertex (the park far set's 827FC4D0 scan)
    std::optional<FreeFlyCamera> gameplay_camera_previous; // set_gameplay_camera_previous: the motion blur's previous camera
    std::vector<Mat4> other_decks;          // ==== online ==== set_other_decks: the other players' boards
    std::uint64_t other_decks_frame = 0;    // ... and the frame they were set in
    // f_Deck_Matrix maps the game's camera space to board space (camWorld x inverse(boardWorld), 827F1710); map.frag has world
    // positions, so the rows are inverse(boardWorld) alone (HOST, same composition). Board-root space = model space minus the
    // Skateboard_Root bind translation Y 0.0889999941 (RECOVERED, BOARD_RENDER_ASSETS.md); the game's board matrix is the model
    // origin (INFERRED), so it is put back. None for a degenerate matrix.
    static std::optional<std::array<std::array<float, 4>, 3>> deck_rows(const Mat4& board_world) {
        const float a = board_world[0], b = board_world[4], c = board_world[8];
        const float d = board_world[1], e = board_world[5], f = board_world[9];
        const float g = board_world[2], h = board_world[6], k = board_world[10];
        const float det = a * (e * k - f * h) - b * (d * k - f * g) + c * (d * h - e * g);
        if (std::abs(det) < 1e-12f) return std::nullopt;
        const float inv[3][3] = {{(e * k - f * h) / det, (c * h - b * k) / det, (b * f - c * e) / det},
                                 {(f * g - d * k) / det, (a * k - c * g) / det, (c * d - a * f) / det},
                                 {(d * h - e * g) / det, (b * g - a * h) / det, (a * e - b * d) / det}};
        const Vec3 t{board_world[12], board_world[13], board_world[14]};
        std::array<std::array<float, 4>, 3> rows{};
        for (int r = 0; r < 3; ++r)
            rows[static_cast<std::size_t>(r)] = {inv[r][0], inv[r][1], inv[r][2], -(inv[r][0] * t.x + inv[r][1] * t.y + inv[r][2] * t.z)};
        rows[1][3] += 0.0889999941f;
        return rows;
    }

    // Per-frame inputs of the retail shadows (research/SHADOWS.md). `board_world`
    // maps board-root bind space to world (the posed deck part).
    // ==== performance mode ==== no dynamic shadows (render/host_sky.hpp retail_host_lighting): their fits are not worked out either
    bool shadows_wanted() const { return options.dynamic_shadows && !render::host_performance_mode(); }
    void apply_retail_shadows(const Mat4& board_world) {
        if (shadows_wanted()) {
            // 827FC4D0 centres the depth range on the flagged scene instance's AABB
            // (INFERRED: the player skater): the posed character, else the board.
            const std::size_t end = std::min(player_vertex_end, posed_board.size()); // the player only, not the living world actors
            const std::size_t first = character && end > board_vertex_count ? board_vertex_count : 0;
            CasterBounds casters{{INFINITY, INFINITY, INFINITY}, {-INFINITY, -INFINITY, -INFINITY}};
            for (std::size_t i = first; i < end; ++i) {
                const auto& v = posed_board[i].position;
                casters.minimum = {std::min(casters.minimum.x, v[0]), std::min(casters.minimum.y, v[1]), std::min(casters.minimum.z, v[2])};
                casters.maximum = {std::max(casters.maximum.x, v[0]), std::max(casters.maximum.y, v[1]), std::max(casters.maximum.z, v[2])};
            }
            // 827FFFB0: a park world (S+0 = 1, outside Create-A-Skater) reads rendering/csm_park_edit, whose near-set fields are
            // cascade_shadowmap's (inherited); research/SHADOWS.md 9.
            const auto& settings = park_shadow_world() ? retail_shadows->park_cascades : retail_shadows->cascades;
            const auto fit = fit_cascade_shadows(settings, host_shadow_sun(world_sun()), gameplay_camera.forward(), gameplay_camera.position, casters);
            params.shadows = {true, fit.caster_view_projection, fit.row0, fit.row1, fit.row2,
                              settings.self_bias, settings.blur_bias, fit.weights_5, fit.weights_3};
            if (params.board_stream_includes_actor && options.shadow_location != "cas") {
                const Vec3 centre = (casters.minimum + casters.maximum) * 0.5f;
                const float radius = 0.5f * length(casters.maximum - casters.minimum);
                if (std::isfinite(radius) && radius > 0.f)
                    params.host_skater_bounds = {centre.x, centre.y, centre.z, radius + 0.25f};
            }
            // 827FC4D0's far-set scan: the highest AABB top of every renderable shadow-view entity; the host's share is the posed
            // board / character / living-world actor stream (hidden actor slots sit at y = -1e4).
            // The same maximum as one pass over the whole stream: the player's range, then each actor slice's own maximum in stream order
            // (kept since its last skinning: slices only change when skinned).
            character_top = -INFINITY;
            const std::size_t player_end = std::min(player_vertex_end, posed_board.size());
            for (std::size_t i = 0; i < player_end; ++i) character_top = std::max(character_top, posed_board[i].position[1]);
            if (posed_board.size() > player_end)
                for (const auto& actor : extra_actors) character_top = std::max(character_top, actor.slice_top);
            static const bool verify_top = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_VERIFY_BOARD_UPLOAD") == 0 && v && *v == '1'; std::free(v); return on; }();
            if (verify_top) { // HOST check: the old single pass over the whole stream
                float scan = -INFINITY;
                for (const auto& v : posed_board) scan = std::max(scan, v.position[1]);
                if (std::bit_cast<std::uint32_t>(scan) != std::bit_cast<std::uint32_t>(character_top)) std::cout << "CHARACTER_TOP_MISMATCH " << scan << " vs " << character_top << '\n';
            }
        }
        if (options.board_shadow) {
            const auto rows = deck_rows(board_world);
            if (!rows) return;
            params.deck_occlusion.rows = *rows;
            params.deck_occlusion.params = retail_shadows->deck_params;
            params.deck_occlusion.colour = retail_shadows->deck_colour;
            params.deck_occlusion.enabled = true;
            // ==== online ==== (user 2026-12-09: "other players online dont get AO on there on the floor") the other players' boards
            // handed over this frame or the last (set_other_decks), the same rows each
            params.deck_occlusion.others.clear();
            if (presented <= other_decks_frame + 1)
                for (const auto& other : other_decks) {
                    if (params.deck_occlusion.others.size() >= render::DeckOcclusionParams::kMaxOtherDecks) break;
                    if (const auto other_rows = deck_rows(other)) params.deck_occlusion.others.push_back(*other_rows);
                }
        }
    }

    void view_spawn() {
        const CollisionAsset& asset = world->asset();
        const Vec3 forward = heading_forward(asset.heading);
        camera.position = asset.spawn - forward * 12.f + Vec3{0.f, 6.f, 0.f};
        camera.look_at(asset.spawn);
    }
    void view_overview() {
        const Vec3 centre = (bounds.minimum + bounds.maximum) * 0.5f;
        const float extent = length(bounds.maximum - bounds.minimum);
        camera.position = centre + Vec3{-0.35f, 0.45f, -0.35f} * extent;
        camera.look_at(centre);
    }
    const BodyTransform* body(std::uint32_t id) const {
        if (!snapshot) return nullptr;
        for (const auto& b : snapshot->bodies)
            if (b.stable_id == id) return &b;
        return nullptr;
    }

    // One upload: board vertices first, then the character (actor ranges). The character keeps its vertices with the merged
    // material ids; its textures move into `merged`.
    static void merge_character(assets::SkaterModel& merged, assets::SkaterModel& character) {
        const auto vertex_base = static_cast<std::uint32_t>(merged.vertices.size());
        const auto material_base = static_cast<std::uint32_t>(merged.materials.size());
        const auto texture_base = static_cast<std::uint32_t>(merged.textures.size());
        for (auto v : character.vertices) { v.material += material_base; merged.vertices.push_back(v); }
        for (const auto i : character.indices) merged.indices.push_back(vertex_base + i);
        for (auto m : character.materials) {
            if (m.albedo) m.albedo += texture_base;
            if (m.normal) m.normal += texture_base;
            if (m.specular) m.specular += texture_base;
            if (m.params) m.params += texture_base;
            if (m.native_params) m.native_params += texture_base;
            merged.materials.push_back(m);
        }
        merged.textures.insert(merged.textures.end(), std::make_move_iterator(character.textures.begin()), std::make_move_iterator(character.textures.end()));
        for (auto& v : character.vertices) v.material += material_base;
        character.textures.clear();
    }
    // TU3's Optimesh islands and anti-frustum quads of the map's district (research/RENDER_CULL_LOD.md) as its frustum-cull data, read
    // from the district's retail Pres stream when the map loads (assets::read_world_cull_data: the model / simulation assets' CPU
    // sections) and mapped onto the converted package (map_cull_from_world). Kept for the map's later rebuilds (Create-A-Skater). Without
    // the retail world stream the renderer culls HOST blocks.
    std::shared_ptr<const MapCullData> map_cull;
    std::string map_cull_key;
    std::shared_ptr<const assets::WorldCullData> native_cull; // from the district read (load_native_district), else read on demand
    // ==== proxy world ==== the loaded district's Pres cell residency (merge_proxy_world) and each district asset's set (its anti-frustum
    // quads); empty for a converted package (every cell drawn).
    render::MapResidency map_residency;
    std::unordered_map<std::uint64_t, std::uint16_t> map_asset_sets;
    // TU3's request pump over the map's cells (one collection request per update; render::pump_cells), run once per frame.
    render::CellStreamPump cell_pump;
    std::uint32_t cell_pump_updates = 0; // updates since the last settled state, for the PROXY_STREAM log
    Skate1Lod skate1_lod; // ==== skate 1 lods ==== the Skate 1 map's per-cell detail level (BAM.xml), instead of the pump
    void attach_residency(VisualMapData& data) {
        data.residency = map_residency;
        // No proxy stream carries the real lake and river meshes. Give water its
        // own draw set so it can stay visible without making the old cell resident.
        auto& sets = data.residency.sets;
        auto& materials = data.residency.material_set;
        std::vector<std::uint16_t> water_sets(sets.size());
        // ==== skate 1 lods ==== no retained water: a Skate 1 cell's water is in both its copies, and keeping either beyond the drawn
        // level would draw both
        if (!skate1_lod.active())
        for (std::size_t i = 1; i < std::min(materials.size(), data.materials.size()); ++i) {
            const auto id = materials[i];
            if (!(data.materials[i].flags & visual_material_flags::water_surface) ||
                id >= water_sets.size() || sets[id].kind != render::ResidencySet::full) continue;
            auto& water = water_sets[id];
            if (!water) {
                if (sets.size() >= render::ClusterGroup::mixed_residency)
                    throw std::runtime_error("proxy world: too many water residency sets");
                water = static_cast<std::uint16_t>(sets.size());
                render::ResidencySet retained{render::ResidencySet::full_water, sets[id].cells};
                sets.push_back(std::move(retained));
            }
            materials[i] = water;
        }
        for (auto& q : data.curtains) {
            const auto it = map_asset_sets.find(q.asset);
            q.residency = it == map_asset_sets.end() ? 0 : it->second;
        }
    }
    void attach_map_islands(VisualMapData& data, const assets::SkateMap& map) {
        if (options.custom_map) { // ==== custom maps ==== a map pack's levels of detail (LODS) as islands: one per cell, level and material
            data.host_islands = false;
            const auto lods = assets::custom_map::visual_lods(options.custom_map->file);
            if (lods.empty()) { data.source_triangle_slot = {}; return; }
            try {
                std::vector<render::RetailIsland> islands;
                islands.reserve(lods.size());
                std::size_t levels[3]{};
                for (const auto& l : lods) {
                    render::RetailIsland island;
                    island.first_triangle = l.first_triangle;
                    island.triangle_count = l.triangle_count;
                    island.model = l.cell;
                    island.minimum = {l.minimum[0], l.minimum[1], l.minimum[2]};
                    island.maximum = {l.maximum[0], l.maximum[1], l.maximum[2]};
                    island.lod_near = l.from_distance;
                    island.lod_far = l.to_distance;
                    islands.push_back(island);
                    levels[std::min<std::uint32_t>(l.level, 2)] += l.triangle_count;
                }
                const auto used = attach_island_clusters(data, islands);
                data.host_islands = true;
                std::cout << "CUSTOM_MAP levels of detail: " << used << " of " << islands.size() << " runs, " << data.opaque_clusters.size() + data.blend_clusters.size()
                          << " clusters; triangles " << levels[0] << " full, " << levels[1] << " / " << levels[2] << " simplified (cells "
                          << options.custom_map->file.lod_cell_size << " m)\n";
            } catch (const std::exception& e) {
                data.opaque_clusters.clear();
                data.blend_clusters.clear();
                data.island_clusters = 0;
                data.source_triangle_slot = {};
                data.lod_hidden.clear();
                std::cout << "CUSTOM_MAP levels of detail not used (every level would draw): " << e.what() << '\n';
            }
            return;
        }
        try {
            const std::string key = map.name + '|' + std::to_string(map.geometry.indices.size()) + '|' + std::to_string(map.geometry.vertices.size());
            if (map_cull_key != key) {
                map_cull.reset();
                map_cull_key = key;
                std::shared_ptr<const assets::WorldCullData> retail = native_cull;
                std::string from = "the district read";
                if (!retail)
                    if (const auto stream = find_district_stream(options.map, options.game_big_dir); stream && stream->skate1.empty() && stream->skate_it.empty()) {
                        auto archive = open_district_archive(*stream, options.map.stem().string());
                        retail = std::make_shared<assets::WorldCullData>(assets::read_world_cull_data(*archive, 4));
                        from = archive->big_path().string() + " (slot index)";
                    }
                if (retail) {
                    const auto started = std::chrono::steady_clock::now();
                    auto cull = std::make_shared<MapCullData>(map_cull_from_world(map, *retail));
                    std::cout << "MAP_ISLANDS " << map.name << " from " << from << ' ' << retail->district << ": " << retail->models
                              << " models, " << cull->islands.size() << " islands (" << cull->meshes_matched << " meshes matched, " << cull->meshes_unmatched
                              << " not), " << cull->curtains.size() << " anti-frustum quads; index_ms " << retail->index_ms << " read_ms " << retail->read_ms
                              << " map_ms " << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count()
                              << (retail->skipped_models ? " (" + std::to_string(retail->skipped_models) + " multi-model assets left to HOST blocks)" : std::string())
                              << '\n';
                    map_cull = std::move(cull);
                } else std::cout << "MAP_ISLANDS " << map.name << ": no retail world stream (worldDIST_" << map.name << ".big or a DLC pack); HOST cull blocks\n";
            }
            if (map_cull) {
                const auto used = attach_island_clusters(data, map_cull->islands);
                data.curtains = map_cull->curtains;
                std::cout << "MAP_ISLANDS " << map.name << ' ' << used << " of " << map_cull->islands.size() << " TU3 islands, "
                          << data.opaque_clusters.size() + data.blend_clusters.size() << " clusters, " << data.curtains.size() << " anti-frustum quads\n";
            } else data.source_triangle_slot = {};
        } catch (const std::exception& e) {
            data.opaque_clusters.clear();
            data.blend_clusters.clear();
            data.island_clusters = 0;
            data.source_triangle_slot = {};
            data.curtains.clear();
            std::cout << "MAP_ISLANDS " << map.name << " not used: " << e.what() << '\n';
        }
    }
    void keep_foliage_cutoffs(VisualMapData& data, const assets::SkateMap& visual) const {
        if (options.reference_foliage) return;
        for (std::size_t i = 0; i < visual.materials.size(); ++i)
            if (data.materials[i + 1].family == 9 || data.materials[i + 1].family == 10 ||
                (visual.materials[i].retail && visual.materials[i].retail->shader == "environmentsimple.alphatest"))
                data.materials[i + 1].alpha_cutoff = visual.materials[i].alpha_cutoff;
    }

    // Create-A-Skater (options.live_character): the set and the board as loaded, for replace_character.
    std::optional<assets::SkateMap> live_map;
    bool keep_export = false;                      // ==== Cosmetic Builder ==== (HOST diagnostic) export_model is kept
    std::optional<assets::SkaterModel> export_model; // the last rebuild's board + character, posed_board's layout and materials
    std::shared_ptr<GlowPaintPicker> glow_picker = std::make_shared<GlowPaintPicker>(); // published for the mods (painted lamps)
    std::optional<assets::SkaterModel> live_board;
    // ==== online ==== (options.live_actor_looks) the player's character as attached, before merge_character took its
    // textures and shifted its material ids, and the maps it was attached with: replace_extra_actors rebuilds the upload
    // with the same character.
    std::optional<assets::SkaterModel> live_character_source;
    std::vector<assets::MaterialMap> live_character_maps;
    // ==== hex colours ==== the last rebuild's character and board banks / PBR strips by (material, kind 4 / 11): the GPU texture id
    // (one-based, as the materials use it) and the bytes uploaded (patch_character_maps recolours them in place)
    struct UploadedMap { std::uint32_t id = 0; assets::SkateTexture texture; };
    std::map<std::pair<std::string, std::uint32_t>, UploadedMap> character_maps;
    bool keeps_live() const { return options.live_character || options.live_actor_looks; }
    // ==== live looks ==== (HOST; user 2026-12-06: "when joining a game or someone else join while your playing the game essentially
    // freezes for a sec") With options.live_actor_looks (online play: other players' skaters are swapped in mid-game), and since
    // 2026-12-11 options.live_character (Edit Skater's item switches, keep_live_room), the scene's upload keeps room after the
    // skater model's data and these are the counts of that upload (render::VisualModelBase): a swap
    // then replaces the model's part alone (VulkanRenderer::update_visual_model) instead of building and uploading the whole map
    // again (University, measured: 540 ms on the game thread; research/ONLINE.md "The join freeze").
    std::optional<render::VisualModelBase> live_upload_base;
    // A serial per model texture (render::VisualMapData::model_texture_serials): the renderer keeps the image of a texture whose
    // serial comes again, so a swap uploads the new skater's textures only.
    // - A bundle's textures never change: (the bundle's own number, index).
    // - The board's and the character's (the model's first textures) by their pixels, since their list is not the same from one
    //   build to the next: the load attaches the material maps once, a rebuild attaches them again after the kept board's
    //   (assets::attach_material_maps appends), and a bank's words hold texture ids that move with it. The last upload's textures
    //   are kept with their serials (live_model_textures / live_model_serials): a new texture with the same name, size and pixels
    //   (compared byte for byte; one with a game original by that original) takes the kept one's serial, every other one a serial
    //   never given before. ==== Edit Skater swaps ==== (2026-12-11) Before, a hash of sampled pixels and a generation that moved on
    //   at every swap (so that a large texture edited in a small place was never taken for the old one): every texture of the new
    //   skater was uploaded again, ~45 ms of an Edit Skater item switch (120 textures, 63 MB) for the one item's few that changed.
    //   A slot patch_character_maps recoloured is not matched again (its image is no longer the kept pixels).
    std::vector<assets::SkateTexture> live_model_textures;
    std::vector<std::uint64_t> live_model_serials;
    std::uint64_t live_texture_serial = 0;
    // the replaced ones freed off the game thread (~60 MB: ~2 ms of an item switch); one release at a time
    std::future<void> live_texture_release;
    void release_live_model_textures() {
        if (live_model_textures.empty()) return;
        if (live_texture_release.valid()) live_texture_release.wait();
        live_texture_release = std::async(std::launch::async, [old = std::move(live_model_textures)]() mutable { old.clear(); });
        live_model_textures.clear();
    }
    std::uint32_t live_bundle_serials = 0;
    static bool same_texture(const assets::SkateTexture& a, const assets::SkateTexture& b) {
        if (a.width != b.width || a.height != b.height || a.colour_space != b.colour_space || a.name != b.name) return false;
        if (a.original || b.original) return a.original == b.original; // (the kept texture holds its original: its address is not reused)
        return a.rgba == b.rgba;
    }
    std::vector<std::uint64_t> live_texture_serials(std::span<const assets::SkateTexture> player, bool with_bundles) {
        std::vector<std::uint64_t> serials(player.size(), 0);
        std::unordered_multimap<std::string_view, std::size_t> kept;
        for (std::size_t j = 0; j < live_model_textures.size() && j < live_model_serials.size(); ++j)
            if (live_model_serials[j]) kept.emplace(live_model_textures[j].name, j);
        std::vector<std::vector<std::size_t>> equal(player.size());
        if (!kept.empty()) {
            std::vector<std::size_t> order(player.size());
            std::iota(order.begin(), order.end(), std::size_t{0});
            std::for_each(std::execution::par, order.begin(), order.end(), [&](std::size_t i) { // (equal large ones: a full compare each)
                const auto [first, last] = kept.equal_range(player[i].name);
                for (auto it = first; it != last; ++it)
                    if (same_texture(player[i], live_model_textures[it->second])) equal[i].push_back(it->second);
            });
        }
        std::vector<std::uint8_t> taken(live_model_textures.size(), 0);
        for (std::size_t i = 0; i < player.size(); ++i) {
            std::sort(equal[i].begin(), equal[i].end()); // the n-th equal texture takes the n-th kept one
            for (const std::size_t j : equal[i])
                if (!taken[j]) { taken[j] = 1; serials[i] = live_model_serials[j]; break; }
            if (!serials[i]) serials[i] = (std::uint64_t{1} << 63) | ++live_texture_serial;
        }
        if (with_bundles)
            for (auto& src : extra_bundle_sources) {
                if (!src.serial) src.serial = ++live_bundle_serials;
                for (std::size_t i = 0; i < src.textures.size(); ++i) serials.push_back((std::uint64_t{src.serial} << 20) | i);
            }
        return serials;
    }
    // ==== Edit Skater swaps ==== (HOST; user 2026-12-11: "switching items in edit skater ... drops the fps by like 100") also with
    // options.live_character (Edit Skater, the Free Play picker / Swap Skater, Party Play turns): each item switched there rebuilt and
    // uploaded the whole set, one ~40 ms frame at 2560x1440 (research/CREATE_A_SKATER.md "Item switch frame").
    void keep_live_room(VisualMapData& data) {
        live_upload_base.reset();
        if (!keeps_live() || !data.model_material_first || !data.model_texture_first) return;
        const std::size_t model_indices = (data.opaque_indices.size() - data.map_opaque_count) + (data.blend_indices.size() - data.map_blend_count) +
                                          data.hair_indices.size();
        // HOST sizes: twice this model and 1.5 million indices / 200 000 vertices more (a few MB); a model past them takes the old route
        data.reserve_model_indices = static_cast<std::uint32_t>(2 * model_indices + 1'500'000);
        data.reserve_model_vertices = data.model_vertex_count + 200'000;
        data.reserve_model_materials = 1024;
        live_upload_base = render::VisualModelBase{data.model_vertex_first, data.model_material_first - 1, data.model_texture_first - 1,
                                                   static_cast<std::uint32_t>(data.opaque_indices.size() + data.blend_indices.size() + data.hair_indices.size())};
    }
    bool keeps_actor_sources() const { return (options.live_character && options.swap_with_extra_actors) || options.live_actor_looks; }
    // ==== cloth / hair ==== TU3 ROPA over the posed character (research/CLOTH_HAIR.md): after the skinning, before the upload.
    void apply_character_cloth(std::span<assets::SkateVertex> posed) {
        if (character_cloth_dirty) {
            character_cloth.reset();
            if (character && !character->cloth.empty()) {
                character_cloth.emplace(*character, assets::ropa::Store::process());
                std::cout << "ROPA character cloth: " << character_cloth->effect_count() << " effect(s) of " << character->cloth.size() << " ropa part(s)\n";
                if (character_cloth->empty()) character_cloth.reset();
            }
            character_cloth_dirty = false;
            cloth_reset = true;
        }
        if (!character_cloth) return;
        // HOST diagnostics: SKATE3_NO_ROPA=1 leaves the character rigid (A/B captures); SKATE3_ROPA_TRACE=1 prints, per frame, the step
        // and the largest distance a cloth vertex was moved from its skinned position.
        static const auto env_on = [](const char* name) { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, name) == 0 && v && *v && *v != '0'; std::free(v); return on; };
        static const bool no_cloth = env_on("SKATE3_NO_ROPA"), trace = env_on("SKATE3_ROPA_TRACE");
        if (no_cloth) return;
        std::vector<std::array<float, 3>> before;
        if (trace) { before.resize(posed.size()); for (std::size_t i = 0; i < posed.size(); ++i) before[i] = {posed[i].position[0], posed[i].position[1], posed[i].position[2]}; }
        character_cloth->apply(*character, character_poses, posed, cloth_step, cloth_reset);
        if (trace) {
            float worst = 0.f;
            std::ostringstream parts;
            for (const auto& part : character->cloth) {
                float w = 0.f;
                for (std::size_t i = part.first_vertex; i < part.first_vertex + std::size_t{part.vertex_count} && i < posed.size(); ++i) {
                    const float dx = posed[i].position[0] - before[i][0], dy = posed[i].position[1] - before[i][1], dz = posed[i].position[2] - before[i][2];
                    w = std::max(w, std::sqrt(dx * dx + dy * dy + dz * dz));
                }
                worst = std::max(worst, w);
                char key[24];
                std::snprintf(key, sizeof key, "%llx", static_cast<unsigned long long>(part.key));
                parts << ' ' << key << '=' << w * 100.f;
            }
            std::cout << "ROPA_TRACE frame " << presented << " step " << cloth_step << (cloth_reset ? " reset" : "") << " max_offset_cm " << worst * 100.f
                      << " parts_cm" << parts.str() << '\n';
        }
        cloth_reset = false;
    }

    std::string replace_refusal; // ==== skater setups ==== why the last replace_character said no (DebugViewer::replace_refusal)
    bool replace_character(assets::SkaterModel next, std::vector<assets::MaterialMap> maps, std::optional<assets::SkaterModel> board) {
        const auto swap_began = std::chrono::steady_clock::now();
        replace_refusal.clear();
        const auto refuse = [&](std::string why) { replace_refusal = std::move(why); return false; };
        if (!live_map || !live_board || !character || !next.skin || (!extra_actors.empty() && extra_bundle_sources.empty()) || !renderer)
            return refuse(!next.skin ? "the new skater has no skin" : !live_map ? "the scene keeps no live map" : !live_board ? "the scene keeps no live board"
                          : !character ? "the scene has no skinned character" : !renderer ? "no renderer" : "the scene's extra actors keep no bundle sources");
        for (const auto& m : next.materials)
            if (m.name.starts_with("Retail_Skate")) return refuse("the new skater carries board material " + m.name);
        if (board) { // ==== Free Play characters ==== his own board: the load's checks (articulated, board parts only, the same rig kind)
            if (board->rigid_bodies.empty() || board->board_rig.has_value() != live_board->board_rig.has_value() || !rigid_board)
                return refuse("his board is not articulated as the one on show");
            for (const auto& m : board->materials)
                if (!m.name.starts_with("Retail_Skate")) return refuse("his board carries material " + m.name);
        }
        // The live joint table stays as it is (the host's pose mapping is by index): the new skin is renumbered onto it by
        // name, joints it lacks keep their slot, joints it adds go after.
        const auto& names = character->skin->joint_names;
        auto& skin = *next.skin;
        const bool retail = !skin.inverse_bind.empty();
        if (retail != !character->skin->inverse_bind.empty()) return refuse("one skin has inverse binds, the other not");
        std::vector<std::string> table = names;
        std::vector<std::int32_t> parents = character->skin->joint_parents;
        std::vector<Mat4> inverse = character->skin->inverse_bind;
        std::vector<std::uint8_t> slot(skin.joint_names.size());
        for (std::size_t j = 0; j < skin.joint_names.size(); ++j) {
            const auto at = std::find(table.begin(), table.end(), skin.joint_names[j]);
            if (at != table.end()) {
                slot[j] = static_cast<std::uint8_t>(at - table.begin());
                if (retail) inverse[slot[j]] = skin.inverse_bind[j]; // the bind the new vertices were authored against
                continue;
            }
            if (table.size() >= 256) return refuse("the joint table would pass 256 (" + std::to_string(names.size()) + " live joints)");
            slot[j] = static_cast<std::uint8_t>(table.size());
            table.push_back(skin.joint_names[j]);
            parents.push_back(-1);
            if (retail) inverse.push_back(skin.inverse_bind[j]);
        }
        for (std::size_t j = names.size(); j < table.size(); ++j) { // an added joint's parent, by name, in the live table
            const auto source = static_cast<std::size_t>(std::find(skin.joint_names.begin(), skin.joint_names.end(), table[j]) - skin.joint_names.begin());
            const auto parent = skin.joint_parents[source];
            parents[j] = parent < 0 ? -1 : slot[static_cast<std::size_t>(parent)];
        }
        // ==== full characters ==== a skeleton of its own (full_character.hpp): its rest positions, its driven set and its own hierarchy
        // onto the live table; a live joint it lacks (no vertex of it rides one) stays driven at its bind
        if (!skin.rest.empty() && skin.rest.size() == skin.joint_names.size() && skin.driven.size() == skin.joint_names.size()) {
            std::vector<std::array<float, 3>> rest(table.size(), std::array<float, 3>{0, 0, 0});
            std::vector<std::uint8_t> driven(table.size(), 1);
            for (std::size_t k = 0; k < table.size() && k < inverse.size(); ++k) {
                const auto& ib = inverse[k]; // its bind position: the inverse bind's inverse (rigid)
                for (int a = 0; a < 3; ++a) rest[k][std::size_t(a)] = -(ib[std::size_t(a) * 4] * ib[12] + ib[std::size_t(a) * 4 + 1] * ib[13] + ib[std::size_t(a) * 4 + 2] * ib[14]);
            }
            for (std::size_t j = 0; j < skin.joint_names.size(); ++j) {
                rest[slot[j]] = skin.rest[j];
                driven[slot[j]] = skin.driven[j];
                const auto parent = skin.joint_parents[j];
                parents[slot[j]] = parent < 0 ? -1 : slot[static_cast<std::size_t>(parent)];
            }
            skin.rest = std::move(rest);
            skin.driven = std::move(driven);
        }
        for (auto& joints : skin.joints)
            for (auto& j : joints) j = slot[j];
        skin.joint_names = std::move(table);
        skin.joint_parents = std::move(parents);
        if (retail) skin.inverse_bind = std::move(inverse);
        if (options.game_big_dir && options.shadow_location == "cas") apply_character_scene_lighting(maps, *options.game_big_dir, "cas", scene_sun_yaw_degrees);
        else if (options.game_big_dir && options.shadow_location == "trick_guide") // ==== trick guide ==== the stage's render location
            try { apply_character_scene_lighting(maps, *options.game_big_dir, "trick_guide", 0.f); } catch (const std::exception& e) { std::cout << "TRICK_GUIDE character lighting: " << e.what() << '\n'; }
        const auto attach_began = std::chrono::steady_clock::now();
        // ==== Edit Skater swaps ==== the character's maps moved, not copied (~60 MB, ~10 ms of an item switch); the board's maps stay
        // for rebuild_live_upload; online keeps them all as given (live_character_maps)
        if (!maps.empty()) {
            if (options.live_actor_looks) assets::attach_material_maps(next, maps);
            else assets::take_material_maps(next, maps);
        }
        const auto attached = std::chrono::steady_clock::now();
        const bool new_board = board.has_value();
        if (new_board) live_board = std::move(*board); // the new maps go on it below, as the load attaches its maps to the board
        if (options.live_actor_looks) { live_character_source = next; live_character_maps = maps; } // ==== online ====
        const auto prepared = std::chrono::steady_clock::now();
        const bool done = rebuild_live_upload(std::move(next), maps, new_board);
        // HOST diagnostic: the swap's whole cost on the game thread (the upload's steps are in its LIVE_UPLOAD lines)
        const auto ms = [](auto a, auto b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
        std::cout << "LIVE_SWAP replace_character " << ms(swap_began, std::chrono::steady_clock::now()) << " ms: prepare " << ms(swap_began, prepared)
                  << " (maps attached " << ms(attach_began, attached) << "), upload " << ms(prepared, std::chrono::steady_clock::now()) << '\n';
        return done;
    }

    // The scene's upload built again from what the load kept: the board (live_board), `next` as the player's character (its
    // joint table already the live one, its maps attached), then every extra actor bundle and instance. The second half of
    // replace_character, shared with replace_extra_actors.
    bool rebuild_live_upload(assets::SkaterModel next, const std::vector<assets::MaterialMap>& maps, bool new_board) {
        const auto rebuild_began = std::chrono::steady_clock::now();
        auto rebuild_mark = rebuild_began;
        std::ostringstream rebuild_times;
        const auto lap = [&](const char* what) {
            const auto now = std::chrono::steady_clock::now();
            rebuild_times << ' ' << what << ' ' << std::chrono::duration<double, std::milli>(now - rebuild_mark).count();
            rebuild_mark = now;
        };
        const auto posed_joints = character->skin->joint_names.size();
        auto merged = *live_board;
        lap("board");
        // The build's Retail_SkateBoard / Truck / Wheel banks (the deck, trucks and wheels picked, CorrectSkateboard's editor
        // twin) go on the board too: attaching them to the skater alone kept the board as loaded.
        if (!maps.empty()) try { assets::attach_material_maps(merged, maps); }
        catch (const std::exception& e) { std::cout << "CAS board banks not attached (board kept): " << e.what() << '\n'; merged = *live_board; }
        std::optional<assets::SkaterModel> next_rigid; // the posed board's CPU copy, as the load makes it (GPU material ids after the set's)
        if (new_board) {
            next_rigid = merged;
            next_rigid->textures.clear();
            for (auto& v : next_rigid->vertices) v.material += static_cast<std::uint32_t>(live_map->materials.size());
        }
        merge_character(merged, next);
        lap("character");
        if (keep_export) export_model = merged; // ==== Cosmetic Builder ==== (before the textures move to the upload)
        if (blend_recorder) blend_recorder->keep_player(merged, static_cast<std::uint32_t>(live_map->materials.size())); // ==== blend export ====
        character_maps.clear(); // ==== hex colours ==== what patch_character_maps recolours (the upload puts the map's textures first)
        for (const auto& m : merged.materials) {
            const auto keep = [&](std::uint32_t local, std::uint32_t kind) {
                if (local && local <= merged.textures.size())
                    character_maps[{m.name, kind}] = {static_cast<std::uint32_t>(live_map->textures.size()) + local, merged.textures[local - 1]};
            };
            keep(m.native_params, 4);
            if (m.host_pbr) keep(m.params, 11);
            if (m.name == "Retail_SkateBoard") { // ==== griptape ==== the map the grip is painted on (its place only: an image patch replaces it)
                std::uint32_t local = m.host_pbr ? m.albedo : 0u;
                if (!m.host_pbr && m.native_params && m.native_params <= merged.textures.size()) {
                    const auto& bank = merged.textures[m.native_params - 1].rgba;
                    const auto word = [&](std::size_t i) { std::uint32_t v = 0; for (std::size_t b = 0; b < 4; ++b) v |= std::uint32_t(bank[i * 4 + b]) << (8 * b); return v; };
                    if (bank.size() >= 28 && word(0)) local = m.native_params - word(6) + word(0); // as map.frag's s3_native_texture
                }
                if (local && local <= merged.textures.size())
                    character_maps[{m.name, m.host_pbr ? 12u : 5u}] = {static_cast<std::uint32_t>(live_map->textures.size()) + local, {}};
            }
        }
        // The extra actors (swap_with_extra_actors) after the new character, as the load appends them: each bundle's materials and
        // textures, then every instance's slice (hidden until posed again).
        std::vector<std::uint32_t> actor_first, actor_count;
        std::vector<ActorBundleMaterials> actor_gpu;
        // ==== live looks ==== the bundles' textures follow the board's and the character's in the model's texture order, but stay in
        // their bundles here (no copy): update_visual_model takes them by pointer, a whole upload appends them below.
        const std::size_t player_textures = merged.textures.size();
        std::size_t model_texture_count = player_textures;
        const bool with_bundles = !extra_actors.empty();
        if (!extra_actors.empty()) {
            const auto map_materials = static_cast<std::uint32_t>(live_map->materials.size());
            for (auto& src : extra_bundle_sources) {
                const auto material_base = static_cast<std::uint32_t>(merged.materials.size());
                const auto texture_base = static_cast<std::uint32_t>(model_texture_count);
                model_texture_count += src.textures.size();
                for (auto m : src.materials) {
                    if (m.albedo) m.albedo += texture_base;
                    if (m.normal) m.normal += texture_base;
                    if (m.specular) m.specular += texture_base;
                    if (m.params) m.params += texture_base;
                    if (m.native_params) m.native_params += texture_base;
                    merged.materials.push_back(m);
                }
                // the bundle's vertices hold GPU ids (the map's count + its first in the skater model): move them to the new first
                for (auto& v : src.model->vertices) v.material = v.material - src.material_first + material_base;
                src.material_first = material_base;
                src.gpu.first = material_base;
                actor_gpu.push_back(src.gpu);
            }
            lap("bundles");
            std::size_t actor_vertices = 0, actor_indices = 0;
            for (const auto& actor : extra_actors) { actor_vertices += actor.model->vertices.size(); actor_indices += actor.model->indices.size(); }
            merged.vertices.reserve(merged.vertices.size() + actor_vertices);
            merged.indices.reserve(merged.indices.size() + actor_indices);
            for (auto& actor : extra_actors) {
                const auto first = static_cast<std::uint32_t>(merged.vertices.size());
                for (auto v : actor.model->vertices) {
                    v.position[0] = 0.f; v.position[1] = -1.0e4f; v.position[2] = 0.f;
                    v.material -= map_materials; // skater-model ids, as the merged model holds them
                    merged.vertices.push_back(v);
                }
                for (const auto i : actor.model->indices) merged.indices.push_back(first + i);
                actor.vertex_first = first;
                actor.hidden.clear();
                actor.dirty = true;
                actor_first.push_back(first);
                actor_count.push_back(static_cast<std::uint32_t>(actor.model->vertices.size()));
            }
        }
        lap("actors");
        const std::vector<std::uint64_t> model_serials = live_texture_serials(merged.textures, with_bundles); // (no extra actors: no bundles in this model)
        lap("serials");
        // ==== live looks ==== the model's part alone, in place, when the upload kept room for it (keep_live_room) and still is
        // the map this viewer holds; SKATE3_LIVE_UPLOAD=full (A/B) or a model that does not fit: the whole map again, as before.
        static const bool whole_upload = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_LIVE_UPLOAD") == 0 && v && std::string_view(v) == "full"; std::free(v); return on; }();
        bool updated = false;
        if (!whole_upload && live_upload_base && live_upload_base->materials == live_map->materials.size() && live_upload_base->textures == live_map->textures.size() &&
            live_upload_base->vertices == live_map->geometry.vertices.size()) {
            auto update = build_visual_model(*live_upload_base, merged);
            lap("lists");
            if (!extra_actors.empty()) {
                attach_actor_instances(update, merged, actor_first, actor_count);
                for (const auto& bundle : actor_gpu) // (update.materials[0] is GPU material map count + 1)
                    for (std::size_t k = 0; k < bundle.colorize.size(); ++k) {
                        auto& m = update.materials[bundle.first + k];
                        m.flags |= bundle.slot << render::visual_material_flags::actor_slot_shift;
                        if (bundle.slot && bundle.colorize[k]) m.flags |= render::visual_material_flags::colorize;
                    }
            } else update.skater_triangle_position = {};
            lap("instances");
            std::vector<const assets::SkateTexture*> model_textures;
            model_textures.reserve(model_texture_count);
            for (const auto& t : merged.textures) model_textures.push_back(&t);
            if (with_bundles)
                for (const auto& src : extra_bundle_sources)
                    for (const auto& t : src.textures) model_textures.push_back(&t);
            const std::size_t model_vertices = update.vertices.size(), model_indices = update.indices.size();
            updated = renderer->update_visual_model(std::move(update), model_textures, model_serials);
            lap("update");
            if (updated) { // the next swap's matches (merged holds the player's textures alone here: the bundles' stayed in their bundles)
                release_live_model_textures();
                live_model_textures = std::move(merged.textures);
                live_model_serials.assign(model_serials.begin(), model_serials.begin() + static_cast<std::ptrdiff_t>(player_textures));
                lap("keep");
            }
            // HOST diagnostic: what the swap costs the frame it runs in, by step (ms)
            if (updated)
                std::cout << "LIVE_UPLOAD model updated in " << std::chrono::duration<double, std::milli>(rebuild_mark - rebuild_began).count() << " ms:"
                          << rebuild_times.str() << " (" << model_vertices << " model vertices, " << model_indices << " indices, "
                          << model_textures.size() << " model textures, the first " << player_textures << " the board's and the character's; the map as uploaded)\n";
            else std::cout << "LIVE_UPLOAD model update refused (it does not fit the room the upload kept): the whole map is uploaded again\n";
        }
        if (!updated) {
        auto data = build_visual_map(*live_map, &merged);
        lap("visual_map");
        attach_map_islands(data, *live_map);
        lap("islands");
        render::sort_host_runs_spatially(data); // ==== optimize ==== full HOST cull blocks for maps without islands
        lap("sort");
        attach_residency(data);
        lap("residency");
        if (!extra_actors.empty()) {
            attach_actor_instances(data, merged, actor_first, actor_count);
            for (const auto& bundle : actor_gpu) // as the load: their GPU materials follow the map's (map count + skater index + 1)
                for (std::size_t k = 0; k < bundle.colorize.size(); ++k) {
                    auto& m = data.materials[live_map->materials.size() + bundle.first + k + 1];
                    m.flags |= bundle.slot << render::visual_material_flags::actor_slot_shift;
                    if (bundle.slot && bundle.colorize[k]) m.flags |= render::visual_material_flags::colorize;
                }
        } else data.skater_triangle_position = {}; // no living-world instances here
        keep_foliage_cutoffs(data, *live_map);
        keep_live_room(data); // ==== live looks ====
        data.model_texture_serials = model_serials;
        if (with_bundles) // (left in their bundles above)
            for (const auto& src : extra_bundle_sources) merged.textures.insert(merged.textures.end(), src.textures.begin(), src.textures.end());
        std::vector<assets::SkateTexture> textures = live_map->textures;
        textures.insert(textures.end(), std::make_move_iterator(merged.textures.begin()), std::make_move_iterator(merged.textures.end()));
        lap("textures");
        if (blend_recorder) blend_recorder->keep_world(data, textures, live_map->materials); // ==== blend export ==== (copies)
        renderer->upload_visual_map(data, textures);
        lap("upload");
        { // the next swap's matches: the player's textures as uploaded (after the map's)
            const auto first = textures.begin() + static_cast<std::ptrdiff_t>(live_map->textures.size());
            live_model_textures.assign(std::make_move_iterator(first), std::make_move_iterator(first + static_cast<std::ptrdiff_t>(player_textures)));
            live_model_serials.assign(model_serials.begin(), model_serials.begin() + static_cast<std::ptrdiff_t>(player_textures));
        }
        if (world_textures) { // ==== world streaming ==== the re-upload dropped the swapped-in copies: give them back
            for (const auto& c : world_textures->current())
                if (const auto it = world_texture_ids.find(c.key); it != world_texture_ids.end()) renderer->stream_map_texture(it->second, c.high);
            renderer->flush_streamed_textures();
        }
        lap("restream");
        // HOST diagnostic: what a rebuild of the scene's upload costs the frame it runs in, by step (ms)
        std::cout << "LIVE_UPLOAD rebuilt in " << std::chrono::duration<double, std::milli>(rebuild_mark - rebuild_began).count() << " ms:" << rebuild_times.str()
                  << " (" << data.vertices.size() << " vertices, " << textures.size() << " textures)\n";
        }
        for (auto& v : next.vertices) v.material += static_cast<std::uint32_t>(live_map->materials.size());
        if (next_rigid) {
            board_vertex_count = next_rigid->vertices.size();
            rigid_board = std::move(next_rigid);
        }
        // Joints the new parts add ride on their nearest ancestor in the posed table until the host poses them.
        if (character_poses.size() == posed_joints) {
            const auto posed = character_poses.size();
            for (std::size_t j = posed; j < next.skin->joint_names.size(); ++j)
                character_poses.push_back(ride_on_posed_ancestor(next.skin->joint_parents, j, character_poses, posed));
        }
        character = std::move(next);
        character_cloth_dirty = true;
        character_hat_scale = 1.f; // ==== cheat codes ==== onion: the new skater's hats as built (set_hat_scale rescales them)
        return true;
    }

    // ==== hex colours ==== (DebugViewer::patch_character_maps) the shown banks / strips recoloured and streamed in place
    bool patch_character_maps(std::span<const assets::MaterialMapPatch> patches) {
        if (!renderer || !live_map) return false;
        for (const auto& p : patches) {
            const auto it = character_maps.find({p.material, p.kind});
            if (it == character_maps.end()) return false;
            for (const auto& [word, value] : p.words)
                if (it->second.texture.height != 1 || word >= it->second.texture.width) return false;
        }
        const auto patch_kept = [&](const assets::MaterialMapPatch& p) { // the sources a later rebuild of the upload reads
            for (auto& m : live_character_maps) if (m.material == p.material && m.kind == p.kind) assets::patch_material_map_words(m.texture, p.words);
            if (!live_character_source) return;
            for (const auto& m : live_character_source->materials) {
                if (m.name != p.material) continue;
                const std::uint32_t local = p.kind == 4 ? m.native_params : m.host_pbr ? m.params : 0u;
                if (local && local <= live_character_source->textures.size()) assets::patch_material_map_words(live_character_source->textures[local - 1], p.words);
            }
        };
        for (const auto& p : patches) {
            auto& kept = character_maps.at({p.material, p.kind});
            // ==== Edit Skater swaps ==== the slot shows a stream copy now, not the kept pixels: never matched by the next swap
            if (const std::size_t at = kept.id - live_map->textures.size() - 1; kept.id > live_map->textures.size() && at < live_model_serials.size())
                live_model_serials[at] = 0;
            if (p.image) { // ==== griptape ==== the whole map, with its mips (a box filter)
                for (auto& m : live_character_maps) if (m.material == p.material && m.kind == p.kind) m.texture = *p.image;
                auto gpu = std::make_shared<assets::GpuTexture>();
                gpu->format = assets::GpuTextureFormat::b8g8r8a8;
                gpu->width = p.image->width;
                gpu->height = p.image->height;
                gpu->data = p.image->rgba;
                for (std::size_t i = 0; i + 3 < gpu->data.size(); i += 4) std::swap(gpu->data[i], gpu->data[i + 2]);
                gpu->levels.push_back({gpu->width, gpu->height, 0, gpu->data.size()});
                for (auto from = gpu->levels.back(); from.width > 1 || from.height > 1; from = gpu->levels.back()) {
                    const std::uint32_t w = std::max(1u, from.width / 2), h = std::max(1u, from.height / 2);
                    const std::size_t offset = (gpu->data.size() + 15) & ~std::size_t(15), bytes = std::size_t(w) * h * 4;
                    gpu->data.resize(offset + bytes);
                    const auto* src = gpu->data.data() + from.offset;
                    auto* dst = gpu->data.data() + offset;
                    for (std::uint32_t y = 0; y < h; ++y)
                        for (std::uint32_t x = 0; x < w; ++x) {
                            const std::size_t x0 = x * 2, x1 = std::min(x * 2 + 1, from.width - 1), y0 = std::size_t(y * 2) * from.width, y1 = std::size_t(std::min(y * 2 + 1, from.height - 1)) * from.width;
                            for (std::size_t c = 0; c < 4; ++c)
                                *dst++ = static_cast<std::uint8_t>((src[(y0 + x0) * 4 + c] + src[(y0 + x1) * 4 + c] + src[(y1 + x0) * 4 + c] + src[(y1 + x1) * 4 + c] + 2) / 4);
                        }
                    gpu->levels.push_back({w, h, offset, bytes});
                }
                renderer->stream_map_texture(kept.id, std::move(gpu));
                continue;
            }
            assets::patch_material_map_words(kept.texture, p.words);
            patch_kept(p);
            // a one-row RGBA8 map as B8G8R8A8 (the stream path's 8-bit format): R and B trade bytes, sampled values the same
            auto gpu = std::make_shared<assets::GpuTexture>();
            gpu->format = assets::GpuTextureFormat::b8g8r8a8;
            gpu->width = kept.texture.width;
            gpu->height = kept.texture.height;
            gpu->data = kept.texture.rgba;
            for (std::size_t i = 0; i + 3 < gpu->data.size(); i += 4) std::swap(gpu->data[i], gpu->data[i + 2]);
            gpu->levels.push_back({gpu->width, gpu->height, 0, gpu->data.size()});
            renderer->stream_map_texture(kept.id, std::move(gpu));
        }
        return true;
    }

    // ==== online ==== Other skaters on extra actor instances (DebugViewer::replace_extra_actors): each swap's model becomes a
    // bundle of its own (its materials and textures as given, no look slot), the instance points at it with its poses cleared,
    // bundles no instance shows any more are dropped, and the upload is rebuilt once with the player's character as it is.
    bool replace_extra_actors(std::vector<DebugViewer::ActorSwap> swaps) {
        if (swaps.empty()) return true;
        if (!live_map || !live_board || !character || !live_character_source || extra_bundle_sources.empty() || !renderer) return false;
        // ==== custom pictures online ==== (2026-12-10) a board instance takes a board: board materials only, one body a vertex, the
        // same seven bodies by name (marquee_board_model's, as the stock board's); a skater instance a skater without board geometry
        const auto board_bundle = [](const assets::SkaterModel& m) {
            return !m.materials.empty() && m.rigid_bodies.size() == m.vertices.size() &&
                   std::all_of(m.materials.begin(), m.materials.end(), [](const auto& x) { return x.name.starts_with("Retail_Skate"); });
        };
        for (const auto& swap : swaps) {
            if (swap.instance >= extra_actors.size() || !swap.model.skin || swap.model.vertices.empty()) return false;
            const auto& current = *extra_actors[swap.instance].model;
            if (!current.skin || board_bundle(current)) { // a board instance stays a board
                if (!current.skin || !board_bundle(swap.model) || swap.model.skin->joint_names != current.skin->joint_names) return false;
                continue;
            }
            for (const auto& m : swap.model.materials)
                if (m.name.starts_with("Retail_Skate")) return false;
        }
        const auto map_materials = static_cast<std::uint32_t>(live_map->materials.size());
        for (auto& swap : swaps) {
            if (!swap.maps.empty()) assets::attach_material_maps(swap.model, swap.maps);
            const std::uint32_t kept_slot = swap.keep_look ? extra_actors[swap.instance].slot : 0u; // (==== PB Leaderboard ==== the ghost stays see-through)
            ExtraBundleSource source;
            source.materials = swap.model.materials;
            source.textures = std::move(swap.model.textures);
            swap.model.textures.clear();
            source.material_first = 0;
            source.gpu = ActorBundleMaterials{0, kept_slot, std::vector<bool>(source.materials.size(), false)};
            // GPU ids as the kept bundles hold them (the map's count + the bundle's first): the rebuild moves them to the new first
            for (auto& v : swap.model.vertices) v.material += map_materials;
            source.model = std::make_shared<assets::SkaterModel>(std::move(swap.model));
            auto& actor = extra_actors[swap.instance];
            actor.model = source.model;
            actor.poses.clear();
            actor.hidden.clear();
            actor.dirty = true;
            actor.slot = kept_slot;
            extra_bundle_sources.push_back(std::move(source));
        }
        std::erase_if(extra_bundle_sources, [&](const ExtraBundleSource& source) {
            return std::none_of(extra_actors.begin(), extra_actors.end(), [&](const ExtraActor& actor) { return actor.model == source.model; }); });
        return rebuild_live_upload(*live_character_source, live_character_maps, false);
    }

    // Runs a pure-CPU load step. With a loading_tick the step runs on a worker thread while this thread keeps the host's loading screen alive.
    template <class F> auto offload(F&& work, std::source_location site=std::source_location::current()) -> decltype(work()) {
        if (!options.loading_tick) return work();
        const auto began=std::chrono::steady_clock::now();
        auto result = std::async(std::launch::async, std::forward<F>(work));
        while (result.wait_for(std::chrono::milliseconds(2)) != std::future_status::ready) options.loading_tick();
        auto value=result.get();
        const auto now=std::chrono::steady_clock::now();
        // ==== loading times ==== at_ms: since this viewer's construction began (the gaps between steps are main-thread work)
        PROCESS_MEMORY_COUNTERS_EX pm{};
        pm.cb=sizeof(pm);
        const bool have_memory=K32GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pm),sizeof(pm));
        std::cout<<"LOADING cpu line="<<site.line()<<" elapsed_ms="<<std::chrono::duration<double,std::milli>(now-began).count()
                 <<" at_ms="<<std::chrono::duration<double,std::milli>(now-constructed_at).count();
        if(have_memory)std::cout<<" private_mb="<<(pm.PrivateUsage>>20)<<" peak_working_set_mb="<<(pm.PeakWorkingSetSize>>20);
        std::cout<<'\n';
        return value;
    }

    void load() {
        const auto start = std::chrono::steady_clock::now();
        district_cache_identity.clear();
        native_sky.reset();
        // ==== world streaming ==== the board / character bundles and their material maps, read on a worker while the district
        // loads, their textures matched to the game's own createacharacter textures (cas_originals.hpp: stored format and mips in
        // place of the bundles' RGBA; a texture the bundle changed keeps its RGBA). --no-world-textures keeps every RGBA.
        using Bundles = LoadedBundles;
        std::future<Bundles> bundles;
        if (options.articulated_board_model && !options.skater_model)
            bundles = std::async(std::launch::async, [board = *options.articulated_board_model, character = options.skinned_character_model,
                                                      material = options.material_maps, native = options.native_material_maps,
                                                      originals = options.world_textures && !model_textures_rgba(), big_dir = options.game_big_dir] {
                return load_bundles(board, character, material, native, originals, big_dir);
            });
        DecodeOptions decode;
        decode.include_surfaceless_meshes = options.include_surfaceless;
        std::optional<assets::SkateMap> skate;
        GlowPaintLayers sign_glow;
        std::vector<SignGlowLight> sign_lights;
        // ==== object dropper ==== retail objects' render meshes join the map only after the native world step: its frames sidecar
        // is fingerprinted over the original vertices, and merging first made it fail (no native world shading or retail sky).
        std::vector<std::function<void()>> deferred_object_renders;
        std::vector<Triangle> load_dynamic_triangles; // retail objects' collision: applied as dynamic triangles (survives the cached world)
        CollisionAsset asset;
        if (options.placeholder_world) {
            asset.name = "loading";
            Triangle floor; floor.points = {Vec3{-1.f, 0.f, -1.f}, Vec3{1.f, 0.f, -1.f}, Vec3{0.f, 0.f, 1.f}};
            asset.triangles.push_back(floor);
        } else if (options.map.extension() == ".skate" || options.custom_map) { // a district, a stage set, or a custom map (.blend)
            const std::string stem = options.map.stem().string();
            // ==== world streaming ==== the district from its retail world stream (default), else the converted package (HOST fallback)
            const auto stream = find_district_stream(options.map, options.game_big_dir);
            std::error_code map_ec;
            const bool stage = stem == "CreateSkater" || stem == assets::trick_guide::kSetName; // sets read from miscload.big (no file)
            if (!stream && !stage && !skate3::io::is_regular_file(options.map, map_ec))
                throw std::runtime_error("no world stream for " + stem + " (content/worldDIST_" + stem + ".big under the game data, or a DLC pack) and no " + options.map.string());
            const bool native_district = stream && (!options.skate_package || !stream->skate1.empty() || !stream->skate_it.empty());
            bool native_start_unresolved = false;
            assets::WorldTextureStreamOptions texture_options;
            texture_options.stream = options.texture_streaming;
            native_cull.reset(); // only a district read from its stream carries its cull data
            skate2_cube_layer.reset(); // ==== skate 2 world ==== likewise the colour grade's painted layer
            map_residency = {};
            map_asset_sets.clear();
            cell_pump = {};
            skate1_lod = {};
            cell_pump_updates = 0;
            if (native_district) {
                auto native = offload([&] { return load_native_district(*stream, stem, options.proxy_world); });
                const auto& st = native.district.stats;
                std::cout << "WORLD_DISTRICT " << stem << " from " << stream->describe() << (native.reused ? " (kept from the last load)" : "") << ": "
                          << st.pres_cells << " Pres + " << st.sim_cells << " Sim cells, " << st.models << " models, " << st.meshes << " meshes, "
                          << st.textures << " textures, " << st.collision_meshes << " collision meshes, " << st.rails << " rails; "
                          << (st.bytes_read >> 20) << " MB read in " << st.read_ms << " ms, total " << native.ms << " ms, notes " << native.district.notes.size() << '\n';
                for (std::size_t n = 0; n < native.district.notes.size(); ++n) // (the first five, and Skate 1's effect census wherever it is)
                    if (n < 5 || native.district.notes[n].starts_with("SKATE1_EFFECTS") || native.district.notes[n].starts_with("skate 1 frames"))
                        std::cout << "WORLD_DISTRICT note " << native.district.notes[n] << '\n';
                skate = std::move(native.district.map);
                native_cull = native.cull;
                if (native.start) {
                    skate->spawn = native.start->position;
                    skate->heading = native.start->heading;
                    std::cout << "WORLD_DISTRICT start " << native.start->locator << " (" << native.start->source << ") " << skate->spawn[0] << ','
                              << skate->spawn[1] << ',' << skate->spawn[2] << " heading " << skate->heading << '\n';
                } else native_start_unresolved = true; // the converter's geometric rule on the collision, below
                district_cache_identity = district_identity(*stream, stem);
                skate2_world = !stream->skate2.empty();
                skate2_data = stream->skate2;
                skate2_cube_layer = native.skate2_cube_layer;
                skate1_world = !stream->skate1.empty(); // ==== skate 1 world ====
                skate_it_world = !stream->skate_it.empty(); // ==== skate it world ====
                skate1_data_dir = stream->skate1;
                skate1_grade = {};
                skate1_grade.layer = native.skate1_colour;
                native_sky = std::move(native.sky);
                if (native_sky && native_sky->scenery) { // the sky model's background meshes (DLC_DW_MegaCompund): world geometry, drawn, not solid
                    assets::merge_skate_object(*skate, *native_sky->scenery, {0.f, 0.f, 0.f}, 0.f, "sky scenery");
                    std::cout << "WORLD_DISTRICT sky scenery: " << native_sky->scenery->materials.size() << " meshes, "
                              << native_sky->scenery->geometry.indices.size() / 3 << " triangles, " << native_sky->scenery->textures.size() << " textures\n";
                }
                if (native.water) { // the world's water model: world geometry, drawn, not solid (TU3's water wipeout is the district's collision)
                    assets::merge_skate_object(*skate, native.water->map, {0.f, 0.f, 0.f}, 0.f, "water");
                    std::cout << "WORLD_DISTRICT water " << native.water->model << " + " << native.water->texture_set << ": " << native.water->map.materials.size()
                              << " meshes, " << native.water->map.geometry.indices.size() / 3 << " triangles, " << native.water->map.textures.size() << " textures, "
                              << native.water->unresolved << " unresolved\n";
                } else if (!native.water_error.empty()) std::cout << "WORLD_DISTRICT water not read: " << native.water_error << '\n';
                if (!native_sky) std::cout << "WORLD_DISTRICT sky not read from the game data" << (native.sky_error.empty() ? std::string(" (no world row names one)") : ": " + native.sky_error) << '\n';
                skate1_lod = {};
                if (options.proxy_world && native.skate1_lods && !native.district.asset_cells.empty()) { // ==== skate 1 lods ====
                    try {
                        map_residency = skate1_lod_residency(*skate, native.district, *native.skate1_lods);
                        skate1_lod.lods = native.skate1_lods;
                        skate1_lod.proxy_cells.clear();
                        for (std::size_t c = native.skate1_lods->cells.size(); c < map_residency.cells.size(); ++c) // ==== skate 1 proxy world ====
                            skate1_lod.proxy_cells.emplace_back(static_cast<int>(map_residency.cells[c].x), static_cast<int>(map_residency.cells[c].z));
                        std::size_t placed = 0;
                        for (std::size_t i = 1; i < map_residency.material_set.size(); ++i) placed += map_residency.material_set[i] != 0;
                        const auto& px = native.district.skate1_proxy;
                        std::cout << "SKATE1_LOD " << native.skate1_lods->cells.size() << " collections, " << map_residency.sets.size() - 1 << " cell sets, "
                                  << placed << " of " << skate->materials.size() << " meshes switch by cell (the rest are in the global cell); proxy world "
                                  << px.meshes << " meshes, " << px.triangles << " triangles in " << skate1_lod.proxy_cells.size() << " cells"
                                  << (Skate1Lod::proxy_enabled() ? "" : " (off: SKATE3_SKATE1_PROXY=0)") << '\n';
                    } catch (const std::exception& e) {
                        map_residency = {};
                        skate1_lod = {};
                        std::cout << "SKATE1_LOD not used: " << e.what() << '\n';
                    }
                } else if (options.proxy_world && stream->skate1.empty() && stream->skate_it.empty()) { // ==== proxy world ==== TU3's Pres cell residency and far LOD (research/RENDER_CULL_LOD.md 1.6)
                    try {
                        std::size_t skipped_cells = 0;
                        map_residency = merge_proxy_world(*skate, native.district, native.proxy.get(), native.pres_collections, map_asset_sets, skipped_cells);
                        if (native.proxy && native.proxy_cull && native_cull) { // the proxy models' islands join the district's (model ordinals after it)
                            auto both = std::make_shared<assets::WorldCullData>(*native_cull);
                            for (auto mesh : native.proxy_cull->meshes) { mesh.model += static_cast<std::uint32_t>(both->models); both->meshes.push_back(std::move(mesh)); }
                            both->models += native.proxy_cull->models;
                            both->assets_read += native.proxy_cull->assets_read;
                            both->skipped_models += native.proxy_cull->skipped_models;
                            native_cull = std::move(both);
                        }
                        std::size_t full = 0, proxies = 0;
                        for (const auto& set : map_residency.sets) full += set.kind == render::ResidencySet::full, proxies += set.kind == render::ResidencySet::proxy;
                        std::cout << "PROXY_WORLD " << stem << ": " << map_residency.cells.size() << " Pres cells (" << native.pres_collections.size()
                                  << " .xss records, cell " << map_residency.cell_size << " m, first min x " << map_residency.origin_x << ", " << skipped_cells
                                  << " flagged), " << full << " full-detail cell sets, "
                                  << (native.proxy ? std::to_string(native.proxy->sources.size()) + " proxy meshes in " + std::to_string(proxies) + " proxy cells, " +
                                                         std::to_string(native.proxy->map.geometry.indices.size() / 3) + " triangles, " +
                                                         std::to_string(native.proxy->map.textures.size()) + " textures, read in " + std::to_string(native.proxy_ms) + " ms"
                                                   : std::string("no proxy world") + (native.proxy_error.empty() ? "" : " (" + native.proxy_error + ")"))
                                  << " [world row " << (native.proxy_row.empty() ? std::string("not found") : native.proxy_row) << "]"
                                  << "; full detail within " << map_residency.reach << " m of the skater's cell\n";
                        if (native.proxy) for (std::size_t n = 0; n < native.proxy->notes.size() && n < 3; ++n) std::cout << "PROXY_WORLD note " << native.proxy->notes[n] << '\n';
                    } catch (const std::exception& e) {
                        map_residency = {};
                        map_asset_sets.clear();
                        std::cout << "PROXY_WORLD not used: " << e.what() << '\n';
                    }
                }
                if (options.world_textures && stream->skate1.empty() && stream->skate_it.empty())
                    world_textures = offload([&]() -> std::unique_ptr<assets::WorldTextureStream> {
                        try { return std::make_unique<assets::WorldTextureStream>(open_district_archive(*stream, stem), std::move(native.district.textures), texture_options); }
                        catch (const std::exception& e) { std::cout << "WORLD_TEXTURES streaming off: " << e.what() << '\n'; return nullptr; }
                    });
                if (world_textures) {
                    const auto ts = world_textures->stats();
                    std::cout << "WORLD_TEXTURES resident " << ts.resident_textures << " (" << (ts.resident_bytes >> 20) << " MB with mips, " << ts.cube_textures
                              << " cube maps), " << ts.tex_cells << " Tex cells streamed (cells_ms " << ts.cells_ms << ")" << (texture_options.stream ? "" : " (streaming off)") << '\n';
                }
                if (world_textures && stem == "DownTown")
                    sign_glow = offload([&] {
                        auto masks = enhance_all_mart_signs(*skate,*world_textures);
                        sign_lights = sign_glow_lights(*skate,masks);
                        std::cout << "ALL_MART_LIGHTS " << sign_lights.size() << " directional sign lights\n";
                        return masks;
                    });
            } else {
            if (stream && options.world_textures && !stage) // the stream's originals in place of the package's RGBA
                world_textures = offload([&]() -> std::unique_ptr<assets::WorldTextureStream> {
                    try {
                        auto archive = open_district_archive(*stream, stem);
                        assets::DistrictLoadOptions textures_only;
                        textures_only.models = false;
                        textures_only.collision = false;
                        auto d = assets::load_district(*archive, textures_only);
                        std::cout << "WORLD_TEXTURES " << stem << " from " << stream->describe() << ": " << d.textures.size() << " Pres copies read in " << d.stats.total_ms << " ms\n";
                        return std::make_unique<assets::WorldTextureStream>(std::move(archive), std::move(d.textures), texture_options);
                    } catch (const std::exception& e) {
                        std::cout << "WORLD_TEXTURES " << stream->describe() << " unreadable: " << e.what() << "; the converted package's textures are used\n";
                        return nullptr;
                    }
                });
            if (!stage) {
                std::error_code ec;
                district_cache_identity = "skate|" + std::filesystem::absolute(options.map).lexically_normal().string() + "|" + std::to_string(skate3::io::file_size(options.map, ec)) +
                                          "|" + std::to_string(skate3::io::last_write_time(options.map, ec).time_since_epoch().count());
            }
            if (options.custom_map) // ==== custom maps ==== the export it was read from: a saved .blend is a new world
                district_cache_identity = "custom|" + options.custom_map->cache.string() + "|" + options.custom_map->identity;
            skate = offload([&] {
                assets::SkateLoadOptions load;
                if (options.custom_map) { // ==== custom maps ==== the drawn part of the .blend's export, its rails and its spawn
                    const auto& custom = *options.custom_map;
                    auto map = assets::custom_map::visual_map(custom.file, custom.name);
                    for (const auto& rail : custom.file.rails)
                        if (rail.points.size() >= 2) map.rails.push_back(assets::SkateRail{rail.name, rail.closed, rail.points, {}});
                    if (const auto* spawn = custom.file.default_spawn()) {
                        map.spawn = spawn->origin;
                        map.heading = spawn->heading();
                    }
                    return map;
                }
                if(stem=="CreateSkater"){ // ==== Create-A-Skater ==== the set from the game's miscload.big at run time (assets/cas_set.hpp; no packed file)
                    std::filesystem::path big;
                    std::error_code big_ec;
                    if(options.game_big_dir&&skate3::io::is_regular_file(*options.game_big_dir/"miscload.big",big_ec))big=*options.game_big_dir;
                    else if(const auto misc=assets::find_cas_game_file("big/miscload.big");!misc.empty())big=misc.parent_path();
                    if(big.empty())throw std::runtime_error("the character-creator set needs the game's data/big/miscload.big (--game-data)");
                    assets::CasSetOptions set_options;
                    set_options.rgba=!options.world_textures; // --no-world-textures: the RGBA decode, as the packed set held it
                    auto set=assets::load_cas_set(big,set_options);
                    std::cout<<"CAS_SET "<<assets::kCasSetModel<<" from "<<(big/"miscload.big").string()<<": "<<set.map.materials.size()<<" materials, "
                             <<set.map.textures.size()<<" textures ("<<(set_options.rgba?"RGBA":"stored formats + mips")<<"), "<<set.map.geometry.indices.size()/3
                             <<" triangles, "<<set.unresolved<<" unresolved texture slots\n";
                    for(const auto& note:set.notes)std::cout<<"CAS_SET note: "<<note<<'\n';
                    return std::move(set.map);
                }
                if(stem==assets::trick_guide::kSetName){ // ==== trick guide ==== the stage from the game's miscload.big at run time (trick_guide.hpp)
                    std::filesystem::path big;
                    std::error_code big_ec;
                    if(options.game_big_dir&&skate3::io::is_regular_file(*options.game_big_dir/"miscload.big",big_ec))big=*options.game_big_dir;
                    else if(const auto misc=assets::find_cas_game_file("big/miscload.big");!misc.empty())big=misc.parent_path();
                    if(big.empty())throw std::runtime_error("the trick guide stage needs the game's data/big/miscload.big (--game-data)");
                    std::size_t unresolved=0;std::vector<std::string> notes;
                    auto map=assets::trick_guide::load_set(big,!options.world_textures,&unresolved,&notes);
                    std::array<float,3> lo{1e30f,1e30f,1e30f},hi{-1e30f,-1e30f,-1e30f};
                    for(const auto& v:map.geometry.vertices)for(int k=0;k<3;++k){lo[k]=std::min(lo[k],v.position[k]);hi[k]=std::max(hi[k],v.position[k]);}
                    std::cout<<"TRICK_GUIDE_SET "<<assets::trick_guide::kSetModel<<" from "<<(big/"miscload.big").string()<<": "<<map.materials.size()<<" materials, "
                             <<map.textures.size()<<" textures, "<<map.geometry.indices.size()/3<<" triangles, "<<unresolved<<" unresolved texture slots, bounds ("
                             <<lo[0]<<','<<lo[1]<<','<<lo[2]<<")..("<<hi[0]<<','<<hi[1]<<','<<hi[2]<<")\n";
                    for(const auto& note:notes)std::cout<<"TRICK_GUIDE_SET note: "<<note<<'\n';
                    return map;
                }
                // ==== world streaming ==== the originals replace these textures: their converted RGBA is never inflated
                if(world_textures)load.skip_texture_decode=[ws=world_textures.get()](std::string_view name){bool cube=false;return ws->known(name,&cube)&&!cube;};
                static bool retained_skipped=false;
                // Bound the CPU cache to one original district. Copies are working
                // data because lighting/upload moves its textures/materials later.
                static std::shared_ptr<const assets::SkateMap> retained;
                static std::filesystem::path path;
                static std::filesystem::file_time_type stamp;
                static std::uintmax_t size=0;
                const auto next_path=std::filesystem::absolute(options.map).lexically_normal();
                const auto next_stamp=skate3::io::last_write_time(options.map);
                const auto next_size=skate3::io::file_size(options.map);
                MEMORYSTATUSEX memory{};memory.dwLength=sizeof(memory);
                if(GlobalMemoryStatusEx(&memory)&&memory.ullAvailPageFile<next_size*3ull+(512ull<<20)){
                    retained.reset();
                    std::cout<<"LOADING decoded cache bypassed: low commit headroom\n";
                    return assets::load_skate_map(options.map,load);
                }
                if(!retained||path!=next_path||stamp!=next_stamp||size!=next_size||retained_skipped!=bool(load.skip_texture_decode)){
                    retained=std::make_shared<const assets::SkateMap>(assets::load_skate_map(options.map,load));
                    path=next_path;stamp=next_stamp;size=next_size;retained_skipped=bool(load.skip_texture_decode);
                }else std::cout<<"LOADING reused decoded district package\n";
                return *retained;
            });
            if (world_textures) { // ==== world streaming ==== the stored format and mips in place of the converted RGBA
                std::size_t originals = 0;
                for (auto& t : skate->textures)
                    if (auto g = world_textures->resident(t.name)) { t.original = std::move(g); ++originals; }
                std::cout << "WORLD_TEXTURES " << originals << " of " << skate->textures.size() << " package textures replaced by the originals\n";
            }
            } // the package (HOST fallback)
            const auto rwcm = std::find_if(skate->extensions.begin(), skate->extensions.end(), [](const auto& e) {
                return std::string_view(e.tag.data(), 4) == "RWCM" && e.schema == 1;
            });
            if (options.custom_map) { // ==== custom maps ==== TU3's collision builder on the map's own triangles (edge bytes, surfaces)
                asset.triangles = offload([&] {
                    return custom_map_collision(*options.custom_map, options.game_big_dir ? *options.game_big_dir / "db.big" : std::filesystem::path{},
                                                [](const std::string& line) { std::cout << line << '\n'; });
                });
                native_start_unresolved = options.custom_map->file.default_spawn() == nullptr; // no spawn marker: the geometric rule below
                if (options.game_big_dir && !options.custom_map_sky.empty()) { // the sky dome of the retail world the map names (read from the game's files)
                    native_sky = offload([&]() -> std::optional<assets::WorldSky> {
                        try {
                            const auto db = assets::shared_attrib_database(*options.game_big_dir / "db.big");
                            return assets::load_world_sky(*db, *options.game_big_dir, options.custom_map_sky, assets::find_dlc_bigs());
                        } catch (const std::exception& e) { std::cout << "CUSTOM_MAP sky not read: " << e.what() << '\n'; return std::nullopt; }
                    });
                    if (native_sky && native_sky->scenery) assets::merge_skate_object(*skate, *native_sky->scenery, {0.f, 0.f, 0.f}, 0.f, "sky scenery");
                    std::cout << "CUSTOM_MAP sky " << options.custom_map_sky << (native_sky ? ": " + native_sky->model : std::string(" not found in the game data")) << '\n';
                }
            } else if (rwcm == skate->extensions.end()) {
                // HOST: a render-only scene map (character-creator set) carries its visible triangles as stand-in collision (assets/src/skate_map.cpp).
                if (skate->geometry.collision.empty()) throw std::runtime_error("package has no RWCM collision archive");
                for (const auto& c : skate->geometry.collision) {
                    Triangle t;
                    for (std::size_t k = 0; k < 3; ++k) t.points[k] = Vec3{c.points[k][0], c.points[k][1], c.points[k][2]};
                    asset.triangles.push_back(t);
                }
            }
            else asset = offload([&] { return decode_rwcmset(rwcm->payload, decode); });
            if (native_start_unresolved) { // HOST (map_writer's SpawnSelector, as the converted package chose it): no start locator
                // the converter decoded every ClusteredMesh (decode_rx2_clustered_meshes), surfaceless ones included
                const auto at = offload([&] {
                    if (decode.include_surfaceless_meshes || rwcm == skate->extensions.end()) return converter_spawn(asset.triangles);
                    DecodeOptions every = decode;
                    every.include_surfaceless_meshes = true;
                    return converter_spawn(decode_rwcmset(rwcm->payload, every).triangles);
                });
                skate->spawn = at.value_or(std::array<float, 3>{0.f, 0.f, 0.f});
                skate->heading = 0.f;
                std::cout << "WORLD_DISTRICT start unresolved: the converter's geometric spawn " << skate->spawn[0] << ',' << skate->spawn[1] << ','
                          << skate->spawn[2] << (at ? "" : " (none found: origin)") << '\n';
            }
            // ==== skate it world ==== the level's start placed as TU3 places a Challenge Map arrival (research/WORLDS.md 2, RECOVERED: a ray
            // from 0.75 m above the locator 500 m down, +0.15 m on a hit; the Locations rows arrive that way). Skate It's freeskate_spawn_locator
            // stands about 1.5 m above the ground: with the spawn's own drop on top the skater landed at 7 m/s and ran out (London, Plan B).
            if (skate_it_world && !native_start_unresolved) {
                const float x = skate->spawn[0], top = skate->spawn[1] + 0.75f, z = skate->spawn[2];
                std::optional<float> hit;
                for (const auto& t : asset.triangles) {
                    const auto& [a, b, c] = t.points;
                    const float d = (b.z - c.z) * (a.x - c.x) + (c.x - b.x) * (a.z - c.z);
                    if (std::fabs(d) < 1e-9f) continue; // vertical in plan: a straight-down ray grazes it
                    const float u = ((b.z - c.z) * (x - c.x) + (c.x - b.x) * (z - c.z)) / d, v = ((c.z - a.z) * (x - c.x) + (a.x - c.x) * (z - c.z)) / d;
                    if (u < 0.f || v < 0.f || u + v > 1.f) continue;
                    const float y = u * a.y + v * b.y + (1.f - u - v) * c.y;
                    if (y <= top && y >= top - 500.f && (!hit || y > *hit)) hit = y;
                }
                if (hit) {
                    std::cout << "SKATE_IT_WORLD start on the ground: " << skate->spawn[1] << " -> " << *hit + 0.15f << " (TU3 arrival ray)\n";
                    skate->spawn[1] = *hit + 0.15f;
                } else std::cout << "SKATE_IT_WORLD start: no ground under the locator; kept\n";
            }
            for (const auto& e : skate->extensions)
                if (std::string_view(e.tag.data(), 4) == "WMET") map_grind_extensions.push_back(e);
            std::size_t park_pieces_retail = 0, park_pieces_visible = 0, park_pieces_fused = 0;
            std::vector<std::unique_ptr<assets::BigArchive>> park_archives; // opened on the first piece (index only)
            struct ParkModelCollision { std::vector<std::vector<std::uint8_t>> meshes; std::vector<Triangle> local; };
            std::map<std::string, ParkModelCollision> park_collision_cache; // model id -> its ClusteredMesh objects, decoded (local space)
            std::vector<ParkFusePiece> park_fuse_inputs;                     // TU3's fused park mesh (skate3/park_collision.hpp)
            const auto park_model_collision = [&](const std::string& stem) -> const ParkModelCollision& {
                if (const auto found = park_collision_cache.find(stem); found != park_collision_cache.end()) return found->second;
                auto& entry = park_collision_cache[stem];
                auto& out = entry.local;
                std::uint64_t id = 0;
                if (stem.size() != 18 || stem.compare(0, 2, "0x") != 0) return entry;
                try { id = std::stoull(stem.substr(2), nullptr, 16); } catch (const std::exception&) { return entry; }
                if (park_archives.empty())
                    for (const auto& path : options.park_model_archives)
                        try { park_archives.push_back(std::make_unique<assets::BigArchive>(path)); }
                        catch (const std::exception& e) { std::cout << "PARK_COLLISION archive skipped " << path.string() << ": " << e.what() << '\n'; }
                std::vector<const assets::BigArchive*> archives;
                for (const auto& a : park_archives) archives.push_back(a.get());
                try {
                    DecodeOptions keep; keep.include_surfaceless_meshes = true;
                    entry.meshes = assets::load_park_model_collision(archives, id);
                    for (const auto& mesh : entry.meshes) {
                        const auto local = decode_rwcmset(assets::wrap_clustered_mesh_as_rwcmset(mesh, stem), keep);
                        out.insert(out.end(), local.triangles.begin(), local.triangles.end());
                    }
                } catch (const std::exception& e) { std::cout << "PARK_COLLISION " << stem << " unreadable: " << e.what() << '\n'; out.clear(); entry.meshes.clear(); }
                return entry;
            };
            // ==== loading times ==== each distinct park piece model is read once, all in one load step: a park repeats its piece types
            // (MegaPark: 450 pieces), and one step per piece cost a loading-screen frame each (15 s of a 19 s MegaPark load in hidden
            // runs). load_park_object_model depends only on the library, the path and the decode flag; merge_skate_object only reads
            // the model. SKATE3_LOADING_AB=old reads every piece in its own step, as before.
            struct ParkPart { std::optional<assets::SkateMap> map; std::string error; };
            std::map<std::pair<std::string, bool>, ParkPart> park_parts;
            static const bool park_parts_ab_old = [] { char* v = nullptr; std::size_t len = 0; const bool old = _dupenv_s(&v, &len, "SKATE3_LOADING_AB") == 0 && v && std::string_view(v) == "old"; std::free(v); return old; }();
            if (!park_parts_ab_old) {
                std::vector<std::pair<std::filesystem::path, bool>> wanted;
                for (const auto& object : options.map_objects)
                    if (!object.retail && park_parts.try_emplace({object.path.string(), object.static_render}).second) wanted.push_back({object.path, object.static_render});
                if (!wanted.empty()) {
                    const auto began = std::chrono::steady_clock::now();
                    offload([&] {
                        for (const auto& [path, static_render] : wanted) {
                            auto& part = park_parts.at({path.string(), static_render});
                            try { part.map = load_park_object_model(options, path, 0, static_render); } catch (const std::exception& e) { part.error = e.what(); }
                        }
                        return true;
                    });
                    std::cout << "PARK_PIECES " << wanted.size() << " distinct models for " << options.map_objects.size() << " objects read in "
                              << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() << " ms\n";
                }
            }
            for (std::size_t n = 0; n < options.map_objects.size(); ++n) { // HOST skate.Park objects: drawn with the map, solid in its collision, grindable
                const auto& object = options.map_objects[n];
                if (object.retail) { // ==== object dropper ==== retail parkassets.big object (research/OBJECT_DROPPER.md)
                    try {
                        std::array<float, 3> position = object.position;
                        float yaw = object.yaw;
                        if (object.spawn_relative) { // HOST placement: offset in the spawn frame, then dropped onto the collision below
                            const auto anchor = object.anchor ? *object.anchor : skate->spawn;
                            const float ay = object.anchor_yaw, c = std::cos(ay), s = std::sin(ay);
                            position = {anchor[0] + c * object.position[0] + s * object.position[2], anchor[1] + object.position[1],
                                        anchor[2] - s * object.position[0] + c * object.position[2]};
                            yaw += ay;
                            { // HOST: centre the object's render footprint (XZ AABB) on the drop point; retail pivots are unrecovered
                                const auto& lo = object.retail->bounds_min; const auto& hi = object.retail->bounds_max;
                                const float cx = .5f * (lo[0] + hi[0]), cz = .5f * (lo[2] + hi[2]), yc = std::cos(yaw), ys = std::sin(yaw);
                                position[0] -= yc * cx + ys * cz; position[2] -= -ys * cx + yc * cz;
                            }
                            // Downward ray (Moller-Trumbore) from 3 m above against every triangle: the highest surface below.
                            const Vec3 o{position[0], position[1] + 3.f, position[2]};
                            float best = 8.f; bool hit = false;
                            for (const auto& t : asset.triangles) {
                                const auto& a = t.points[0]; const auto& b = t.points[1]; const auto& q = t.points[2];
                                const float e1x = b.x - a.x, e1y = b.y - a.y, e1z = b.z - a.z, e2x = q.x - a.x, e2y = q.y - a.y, e2z = q.z - a.z;
                                const float px = -e2z, pz = e2x; // d = (0,-1,0): p = d x e2 = (-e2z, 0, e2x)
                                const float det = e1x * px + e1z * pz;
                                if (std::fabs(det) < 1e-9f) continue;
                                const float inv = 1.f / det, tx = o.x - a.x, ty = o.y - a.y, tz = o.z - a.z;
                                const float u = (tx * px + tz * pz) * inv; if (u < 0.f || u > 1.f) continue;
                                const float qx = ty * e1z - tz * e1y, qy = tz * e1x - tx * e1z, qz = tx * e1y - ty * e1x;
                                const float v = (-qy) * inv; if (v < 0.f || u + v > 1.f) continue;
                                const float d = (e2x * qx + e2y * qy + e2z * qz) * inv;
                                if (d > 0.f && d < best) { best = d; hit = true; }
                            }
                            if (hit) position[1] = o.y - best;
                            std::cout << "DROPPER ground " << (hit ? "hit" : "miss (kept spawn height)") << " y=" << position[1] << '\n';
                        } else { // absolute (LB + B menu layout): the stored point is the footprint centre, as the cursor showed it
                            const auto& lo = object.retail->bounds_min; const auto& hi = object.retail->bounds_max;
                            const float cx = .5f * (lo[0] + hi[0]), cz = .5f * (lo[2] + hi[2]), yc = std::cos(yaw), ys = std::sin(yaw);
                            position[0] -= yc * cx + ys * cz; position[2] -= -ys * cx + yc * cz;
                        }
                        const auto instance = std::to_string(n) + ":" + object.retail->name;
                        deferred_object_renders.push_back([&skate, retail = object.retail, position, yaw, instance] {
                            assets::merge_skate_object(*skate, retail->render, position, yaw, instance); }); // render only (no collision)
                        std::size_t added = 0;
                        if (!object.retail->clustered_mesh.empty()) {
                            DecodeOptions keep; keep.include_surfaceless_meshes = true;
                            const auto local = decode_rwcmset(assets::wrap_clustered_mesh_as_rwcmset(object.retail->clustered_mesh, object.retail->name), keep);
                            const float c = std::cos(yaw), s = std::sin(yaw); // merge_skate_object's rotation about +Y
                            for (auto t : local.triangles) {
                                for (auto& p : t.points) p = Vec3{c * p.x + s * p.z + position[0], p.y + position[1], -s * p.x + c * p.z + position[2]};
                                load_dynamic_triangles.push_back(t); ++added;
                            }
                        }
                        std::cout << "DROPPER placed " << object.retail->name << " at " << position[0] << ',' << position[1] << ',' << position[2]
                                  << " yaw " << yaw << ": render tris " << object.retail->render.geometry.indices.size() / 3
                                  << ", retail collision tris " << added << '\n';
                    } catch (const std::exception& e) { std::cout << "DROPPER skipped " << object.retail->name << ": " << e.what() << '\n'; }
                    continue;
                }
                try {
                    std::optional<assets::SkateMap> own_part; // SKATE3_LOADING_AB=old: this piece's own load step
                    const assets::SkateMap* part_model = nullptr;
                    if (const auto found = park_parts.find({object.path.string(), object.static_render}); found != park_parts.end()) {
                        if (!found->second.map) throw std::runtime_error(found->second.error);
                        part_model = &*found->second.map;
                    } else {
                        own_part = offload([&] { return load_park_object_model(options, object.path, 0, object.static_render); });
                        part_model = &*own_part;
                    }
                    const auto& part = *part_model;
                    const auto instance = std::to_string(n) + ":" + object.path.stem().string();
                    // A live park piece is drawn by the host (dynamic props) and its rails are NOT the map's: TU3 queries the committed
                    // pieces' splines through the terrain manager (82868860) and the DMOs' through LWDynamicObjectMan (82C4C4E0) at their
                    // current matrices (the deck viewer's ViewerGrind::set_placed), so a load-time copy would go stale.
                    assets::SkateMap rails_only;
                    auto& target = object.static_render ? *skate : rails_only;
                    const auto visible = object.rotation ? assets::merge_skate_object(target, part, object.position, *object.rotation, instance, object.tint)
                                                         : assets::merge_skate_object(target, part, object.position, object.yaw, instance, object.tint);
                    if (!object.static_render && options.park_rails_in_map) for (auto& rail : rails_only.rails) skate->rails.push_back(std::move(rail));
                    // The model's own collision (its RX2 ClusteredMesh objects, edge codes and sidedness as authored), placed like
                    // the drawn mesh: local point v -> v.x row0 + v.y row1 + v.z row2 + position (the yaw form is the same rotation).
                    if (!object.collide) continue; // the host's live park collision
                    const auto& retail = park_model_collision(object.path.stem().string());
                    const auto& retail_collision = retail.local;
                    std::array<std::array<float, 3>, 3> rows;
                    if (object.rotation) rows = *object.rotation;
                    else { const float c = std::cos(object.yaw), s = std::sin(object.yaw); rows = {{{c, 0.f, -s}, {0.f, 1.f, 0.f}, {s, 0.f, c}}}; }
                    if (!retail.meshes.empty() && object.park_fuse && !options.park_unfused_collision) { // the fused park mesh, built after the loop
                        for (const auto& mesh : retail.meshes) park_fuse_inputs.push_back({mesh, {rows[0], rows[1], rows[2], object.position}});
                        ++park_pieces_fused;
                    } else if (!retail_collision.empty()) {
                        for (auto t : retail_collision) {
                            for (auto& p : t.points) {
                                const Vec3 v = p;
                                p = Vec3{v.x * rows[0][0] + v.y * rows[1][0] + v.z * rows[2][0] + object.position[0],
                                         v.x * rows[0][1] + v.y * rows[1][1] + v.z * rows[2][1] + object.position[1],
                                         v.x * rows[0][2] + v.y * rows[1][2] + v.z * rows[2][2] + object.position[2]};
                            }
                            load_dynamic_triangles.push_back(t); // dynamic: the cached district tree never holds park pieces
                        }
                        ++park_pieces_retail;
                    } else {
                        for (const auto& c : visible) { // HOST fallback: the visible triangles (no edge codes, two-sided)
                            Triangle t;
                            for (std::size_t k = 0; k < 3; ++k) t.points[k] = Vec3{c.points[k][0], c.points[k][1], c.points[k][2]};
                            load_dynamic_triangles.push_back(t);
                        }
                        ++park_pieces_visible;
                    }
                } catch (const std::exception& e) { std::cout << "MAP_OBJECT skipped " << object.path.string() << ": " << e.what() << '\n'; }
            }
            map_rails = skate->rails; // the map's own rails, then the placed objects' (named "object:<n>:<asset>/...")
            if (!park_fuse_inputs.empty()) { // SkateParkView 0x827765C0: one welded mesh for every fused piece (TU3 weld tolerance 0.02)
                ParkFuseStats fuse_stats;
                const auto fused = offload([&] { return fuse_park_collision(park_fuse_inputs, 0.02f, &fuse_stats); });
                load_dynamic_triangles.insert(load_dynamic_triangles.end(), fused.begin(), fused.end()); // dynamic tree (rebuilt per load and edit)
                std::cout << "PARK_COLLISION fused " << park_pieces_fused << " pieces: " << fuse_stats.vertices << " vertices (" << fuse_stats.welded
                          << " welded), " << fuse_stats.triangles << " triangles (" << fuse_stats.degenerate << " degenerate, " << fuse_stats.coincident
                          << " coincident faces removed), edges " << fuse_stats.matched_edges << " matched / " << fuse_stats.unmatched_edges << " open\n";
            }
            if (!options.map_objects.empty())
                std::cout << "MAP_OBJECTS " << options.map_objects.size() << " merged; collision: " << park_pieces_fused << " fused, " << park_pieces_retail
                          << " own retail ClusteredMesh, " << park_pieces_visible << " visible triangles (HOST, model not in the park archives)\n";
            asset.name = skate->name;
            asset.spawn = {skate->spawn[0], skate->spawn[1], skate->spawn[2]};
            asset.heading = skate->heading;
            if (skate->frames_applied)
                std::cout << "WORLD_DISTRICT map materials=" << skate->materials.size() << " textures=" << skate->textures.size()
                          << " triangles=" << skate->geometry.indices.size() / 3 << " [retail world stream]\n";
            else if (stage)
                std::cout << "STAGE_SET " << stem << " map materials=" << skate->materials.size() << " textures=" << skate->textures.size()
                          << " triangles=" << skate->geometry.indices.size() / 3 << " [retail miscload.big]\n";
            else if (options.custom_map)
                std::cout << "CUSTOM_MAP " << skate->name << " materials=" << skate->materials.size() << " textures=" << skate->textures.size()
                          << " triangles=" << skate->geometry.indices.size() / 3 << " rails=" << skate->rails.size() << " solid=" << asset.triangles.size()
                          << " [" << options.custom_map->blend.string() << "]\n";
            else
                std::cout << "SKATE package v" << skate->version << " materials=" << skate->materials.size()
                          << " textures=" << skate->textures.size() << " triangles=" << skate->geometry.indices.size() / 3
                          << " [CONVERTED INTERMEDIATE - not the parity asset path]\n";
        } else {
            asset = offload([&] { return load_collision_asset(options.map, decode); });
        }
        std::optional<assets::SkaterModel> skater;
        if (options.articulated_board_model) {
            if (options.skater_model) throw std::invalid_argument("Choose articulated board or legacy CAS model");
            auto prefetched = offload([&] { return bundles.get(); }); // read (and matched) while the district loaded
            skater = std::move(prefetched.board);
            if (skater->rigid_bodies.empty()) throw std::invalid_argument("Articulated board requires rigid vertex ownership (v2/v3)");
            for (const auto& m : skater->materials)
                if (!m.name.starts_with("Retail_Skate")) throw std::invalid_argument("Articulated model contains non-board geometry");
            for (const auto id : options.board_part_body_ids)
                if (!id) throw std::invalid_argument("Articulated board needs explicit body ids");
            for (const auto& inverse : options.board_inverse_rest) {
                if (std::any_of(inverse.begin(), inverse.end(), [](float v) { return !std::isfinite(v); }) ||
                    inverse[3] != 0.f || inverse[7] != 0.f || inverse[11] != 0.f || inverse[15] != 1.f)
                    throw std::invalid_argument("Articulated board needs finite affine inverse-rest frames");
            }
            if(skater->board_rig) {
                if(!std::isfinite(options.board_truck_rest_height))throw std::invalid_argument("Missing truck rest height");
                for(const auto& frame:options.board_truck_frames)
                    if(frame[15]!=1.f||std::any_of(frame.begin(),frame.end(),[](float v){return !std::isfinite(v);}))
                        throw std::invalid_argument("Posed board requires explicit constructor truck frames");
            }
            has_board = true;
            board_vertex_count=skater->vertices.size();
            std::vector<assets::MaterialMap> maps;
            maps = std::move(prefetched.maps); // options.material_maps, then options.native_material_maps
            offload([&]{
                if(options.game_big_dir&&options.shadow_location=="cas")apply_character_scene_lighting(maps,*options.game_big_dir,"cas",scene_sun_yaw_degrees);
                else if(options.game_big_dir&&options.shadow_location=="trick_guide") // ==== trick guide ==== the stage's render location
                    try{apply_character_scene_lighting(maps,*options.game_big_dir,"trick_guide",0.f);}catch(const std::exception& e){std::cout<<"TRICK_GUIDE character lighting: "<<e.what()<<'\n';}
                if(!maps.empty())assets::attach_material_maps(*skater,maps);
                return true;
            });
            if (options.skinned_character_model) {
                character = std::move(prefetched.character);
                character_hat_scale = 1.f; // ==== cheat codes ==== onion: as built
                if (!maps.empty()) offload([&]{assets::attach_material_maps(*character,maps);return true;});
                if (!character->skin) throw std::invalid_argument("Skinned character needs an S3SKTR04 bundle");
                for (const auto& m : character->materials)
                    if (m.name.starts_with("Retail_Skate")) throw std::invalid_argument("Skinned character contains board geometry");
                board_vertex_count = skater->vertices.size();
                if (keeps_live()) live_board = *skater; // the board alone, with its textures (replace_character)
                if (options.live_actor_looks) { live_character_source = *character; live_character_maps = maps; } // ==== online ====
                merge_character(*skater, *character);
                std::cout << "SKINNED_CHARACTER vertices=" << character->vertices.size() << " triangles=" << character->indices.size() / 3
                          << " joints=" << character->skin->joint_names.size() << '\n';
            }
            if (!options.extra_actor_models.empty()) {
                if (!character) throw std::invalid_argument("Living world actors need the skinned character");
                // Same merge as the character: each bundle's materials and textures once, each instance's
                // vertices and indices after it. The uploaded copy starts collapsed (hidden) because the
                // static actor range is drawn whenever the stream is not used.
                std::unordered_map<std::string, std::shared_ptr<assets::SkaterModel>> loaded;
                std::unordered_map<const assets::SkaterModel*, std::uint32_t> slots;
                std::size_t vertices = 0;
                // Every distinct bundle read in one offload, in parallel (one loading-screen wait instead of one per bundle), with
                // ==== world streaming ==== its textures matched to the game's originals (pros, AI skaters, pedestrians, vehicles).
                std::vector<std::filesystem::path> unique_paths;
                for (const auto& path : options.extra_actor_models)
                    if (std::none_of(unique_paths.begin(), unique_paths.end(), [&](const auto& p) { return p.generic_string() == path.generic_string(); }))
                        unique_paths.push_back(path);
                auto read_bundles = offload([&] {
                    std::vector<std::optional<assets::SkaterModel>> out(unique_paths.size());
                    std::vector<std::string> errors(unique_paths.size()), reports(unique_paths.size());
                    const bool originals = options.world_textures && !model_textures_rgba();
                    const auto archives = originals ? character_archives(options.game_big_dir) : std::vector<const assets::BigArchive*>{};
                    std::vector<std::size_t> order(unique_paths.size());
                    std::iota(order.begin(), order.end(), std::size_t{0});
                    std::for_each(std::execution::par, order.begin(), order.end(), [&](std::size_t i) {
                        try {
                            auto m = assets::load_skater_model(unique_paths[i]);
                            // A skater built from the game's files at run time (marquee_skater.hpp: an AI skater, a called pro) has
                            // its own maps as the player's has: <name>.materials.s3matx (the HOST maps, empty) then
                            // <name>.native.s3matx (each part's native bank); its board <name>.board.s3skater takes the same pair.
                            // The player character's maps (the default skater's slots) never land on such a bundle.
                            const auto built = built_skater_base(unique_paths[i]);
                            const std::filesystem::path built_material = built.string() + ".materials.s3matx", built_native = built.string() + ".native.s3matx";
                            const bool has_own = skate3::io::exists(built_native);
                            std::vector<assets::MaterialMap> own_maps;
                            if (has_own) {
                                if (skate3::io::exists(built_material)) own_maps = assets::load_material_maps(built_material);
                                auto native = assets::load_material_maps(built_native);
                                own_maps.insert(own_maps.end(), std::make_move_iterator(native.begin()), std::make_move_iterator(native.end()));
                                // the skater's file carries its board's maps too: each bundle keeps (and matches) only its own materials'
                                std::erase_if(own_maps, [&](const assets::MaterialMap& map) {
                                    return std::none_of(m.materials.begin(), m.materials.end(), [&](const auto& mat) { return mat.name == map.material; }); });
                            }
                            if (originals) {
                                const auto st = assets::attach_archive_originals(archives, has_own ? built.filename().string() : character_name(unique_paths[i]), &m,
                                                                                 has_own ? &own_maps : nullptr);
                                bool board = false;
                                for (const auto& mat : m.materials) board = board || mat.name.starts_with("Retail_Skate");
                                // an AI skater's stock board: createacharacter's board parts. A skater built from a Create-A-Skater record
                                // (Call Skater's teammate, private/cas/teammates) matches nothing in the character archives: its model
                                // and its own maps take createacharacter's textures, as the player's do.
                                if ((board || (has_own && st.matched == 0)) && st.matched < st.textures)
                                    if (const auto sources = assets::cas_sources()) assets::attach_cas_originals(*sources, &m, has_own ? &own_maps : nullptr);
                                reports[i] = std::to_string(st.matched) + "/" + std::to_string(st.textures);
                            }
                            if (has_own) assets::attach_material_maps(m, own_maps);
                            out[i] = std::move(m);
                        } catch (const std::exception& e) { errors[i] = e.what(); }
                    });
                    if (originals) {
                        std::cout << "CHARACTER_TEXTURES actors (marquee / livingworld originals, matched / textures):";
                        for (std::size_t i = 0; i < unique_paths.size(); ++i) std::cout << ' ' << unique_paths[i].filename().string() << ' ' << reports[i];
                        std::cout << '\n';
                    }
                    for (std::size_t i = 0; i < unique_paths.size(); ++i)
                        if (!errors[i].empty()) throw std::runtime_error(unique_paths[i].string() + ": " + errors[i]);
                    return out;
                });
                for (const auto& path : options.extra_actor_models) {
                    auto& shared = loaded[path.generic_string()];
                    if (!shared) {
                        const auto at = static_cast<std::size_t>(std::find_if(unique_paths.begin(), unique_paths.end(), [&](const auto& p) {
                            return p.generic_string() == path.generic_string(); }) - unique_paths.begin());
                        auto model = std::move(*read_bundles.at(at));
                        // Skinned (pedestrians, vehicles, AI skaters) or rigid (an AI skater's board: one pose per body).
                        if (!model.skin && model.rigid_bodies.size() != model.vertices.size())
                            throw std::invalid_argument("Living world actor needs a skinned or rigid bundle: " + path.string());
                        // The bundle's own material maps (tools/livingworld converters write <name>.s3matx beside
                        // <name>[.lod2].s3skater), else the character's.
                        auto own = path;
                        own.replace_extension(".s3matx");
                        if (!skate3::io::exists(own) && own.stem().extension() == ".lod2") own = own.parent_path() / (own.stem().stem().string() + ".s3matx");
                        // A skater built at run time got its own maps in the read above (with their originals).
                        if (skate3::io::exists(built_skater_base(path).string() + ".native.s3matx")) {}
                        else if (skate3::io::exists(own)) assets::attach_material_maps(model, assets::load_material_maps(own));
                        else if (!maps.empty()) assets::attach_material_maps(model, maps);
                        const auto material_base = static_cast<std::uint32_t>(skater->materials.size());
                        const auto texture_base = static_cast<std::uint32_t>(skater->textures.size());
                        // A look slot per bundle; the pedestrian body (pedestrian_high_stamp -> livingworld_stamp) and the
                        // vehicle body (vehicle_chassis -> vehicle) carry the colourise mask (tools/livingworld material names:
                        // '<slot>:<type>' for pedestrians, '<type>' for vehicles).
                        ExtraBundleSource source; // swap_with_extra_actors: as read, before the merge below renumbers it
                        if (keeps_actor_sources()) { source.materials = model.materials; source.textures = model.textures; }
                        ActorBundleMaterials bundle{material_base, 0, {}};
                        if (actor_looks.size() < render::max_actor_looks) {
                            actor_looks.push_back({1.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 1.f, 0.f, 0.f, 0.f});
                            bundle.slot = static_cast<std::uint32_t>(actor_looks.size());
                        }
                        for (auto m : model.materials) {
                            bundle.colorize.push_back(m.name.ends_with(":pedestrian_high_stamp") || m.name == "vehicle_chassis" || m.name.ends_with(":vehicle_chassis"));
                            if (m.albedo) m.albedo += texture_base;
                            if (m.normal) m.normal += texture_base;
                            if (m.specular) m.specular += texture_base;
                            if (m.params) m.params += texture_base;
                            if (m.native_params) m.native_params += texture_base;
                            skater->materials.push_back(m);
                        }
                        { // HOST diagnostic: SKATE3_ACTOR_LOOK_TRACE=1 lists each living-world bundle's materials and which are colourised
                            static const bool trace = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_ACTOR_LOOK_TRACE") == 0 && v && *v == '1'; std::free(v); return on; }();
                            if (trace) {
                                std::cout << "ACTOR_LOOK " << path.filename().string() << " slot " << bundle.slot << ':';
                                for (std::size_t k = 0; k < model.materials.size(); ++k)
                                    std::cout << ' ' << model.materials[k].name << (k < bundle.colorize.size() && bundle.colorize[k] ? "(colorize)" : "")
                                              << (model.materials[k].native_params ? "(native)" : "");
                                std::cout << '\n';
                            }
                        }
                        skater->textures.insert(skater->textures.end(), std::make_move_iterator(model.textures.begin()), std::make_move_iterator(model.textures.end()));
                        model.textures.clear();
                        for (auto& v : model.vertices) v.material += material_base;
                        shared = std::make_shared<assets::SkaterModel>(std::move(model));
                        slots[shared.get()] = bundle.slot;
                        if (keeps_actor_sources()) {
                            source.model = shared;
                            source.material_first = material_base;
                            source.gpu = bundle;
                            extra_bundle_sources.push_back(std::move(source));
                        }
                        actor_bundle_materials.push_back(std::move(bundle));
                    }
                    const auto vertex_base = static_cast<std::uint32_t>(skater->vertices.size());
                    for (auto v : shared->vertices) { v.position[0] = 0.f; v.position[1] = -1.0e4f; v.position[2] = 0.f; skater->vertices.push_back(v); }
                    for (const auto i : shared->indices) skater->indices.push_back(vertex_base + i);
                    extra_actors.push_back({shared, {}, {}, true, slots[shared.get()], vertex_base});
                    vertices += shared->vertices.size();
                }
                std::cout << "LIVING_WORLD_ACTORS instances=" << extra_actors.size() << " bundles=" << loaded.size() << " vertices=" << vertices << '\n';
            }
        }
        if (options.skater_model) {
            if (!skate) throw std::runtime_error("skater model requires a .skate visual map");
            skater = assets::load_skater_model(*options.skater_model);
            has_skater = true;
            has_board = std::any_of(skater->materials.begin(), skater->materials.end(), [](const auto& material) {
                return material.name.starts_with("Retail_Skate");
            });
        }
        // The district collision tree is immutable during gameplay. Keep one
        // original tree across CAS visits instead of rebuilding >1M triangles.
        static std::shared_ptr<CollisionWorld> retained_district_collision;
        static std::string retained_collision_identity; // ==== world streaming ==== the stream archive's or the package's (path, size, time)
        static bool retained_collision_surfaceless=false;
        const bool district=!options.placeholder_world&&!district_cache_identity.empty();
        const bool reuse_collision=district&&retained_district_collision&&retained_collision_identity==district_cache_identity&&retained_collision_surfaceless==options.include_surfaceless;
        // ==== performance ==== (research/PERFORMANCE.md) the collision chain (tree, collision render mesh, fingerprint) builds on a
        // worker while the visual chain below (park palette, world materials, visual map: none of them read it) runs; joined before
        // the renderer step. Same steps, same inputs, as when each was its own offload.
        struct CollisionChain { std::shared_ptr<CollisionWorld> world; CollisionMeshData mesh; std::uint64_t fingerprint{}; double world_ms{}, mesh_ms{}, fingerprint_ms{}; };
        auto collision_chain = std::async(std::launch::async, [&, reuse_collision, dynamic = std::move(load_dynamic_triangles)]() mutable {
            CollisionChain c;
            auto t = std::chrono::steady_clock::now();
            const auto lap = [&t] { const auto n = std::chrono::steady_clock::now(); const double ms = std::chrono::duration<double, std::milli>(n - t).count(); t = n; return ms; };
            if (reuse_collision) { c.world = retained_district_collision; asset = {}; }
            else c.world = std::make_shared<CollisionWorld>(std::move(asset));
            c.world_ms = lap();
            c.world->set_dynamic(std::move(dynamic)); // ==== object dropper ==== also clears a cached world's previous props
            c.mesh = build_collision_mesh(c.world->asset().triangles);
            c.mesh_ms = lap();
            c.fingerprint = collision_fingerprint(c.world->asset().triangles);
            c.fingerprint_ms = lap();
            return c;
        });
        if(!options.placeholder_world && !options.game_big_dir && !skate3::game_files::big_dir().empty())options.game_big_dir=skate3::game_files::big_dir(); // ==== dev setup ====
        if(!options.placeholder_world && !options.game_big_dir && skate3::io::is_regular_file("private/game-data/big/db.big"))options.game_big_dir="private/game-data/big";
        if(!options.placeholder_world && !options.game_big_dir && skate3::io::is_regular_file("../skate 3 data/game/data/big/db.big")) options.game_big_dir="../skate 3 data/game/data/big";
        if (skate && !options.park_palette.empty()) { // ==== skate.Park ==== the editor's models: materials + textures before the native step
            const auto palette_start = std::chrono::steady_clock::now();
            std::vector<std::optional<assets::SkateMap>> loaded(options.park_palette.size());
            std::vector<std::string> failures(options.park_palette.size());
            std::vector<std::size_t> order(options.park_palette.size());
            std::iota(order.begin(), order.end(), std::size_t{0});
            offload([&] {
                std::for_each(std::execution::par, order.begin(), order.end(), [&](std::size_t i) {
                    try { loaded[i] = load_park_object_model(options, options.park_palette[i].path, options.park_palette[i].arena, true); }
                    catch (const std::exception& e) { failures[i] = e.what(); }
                });
                return true;
            });
            std::size_t from_game = 0; // loaded through the game data (the rest: the converted .skate HOST fallback)
            for (std::size_t i = 0; i < loaded.size(); ++i)
                from_game += loaded[i] && options.park_models && options.park_models->has_model(options.park_palette[i].arena);
            for (std::size_t i = 0; i < failures.size(); ++i)
                if (!failures[i].empty()) std::cout << "PARK palette model 0x" << std::hex << options.park_palette[i].arena << std::dec << " unreadable: " << failures[i] << '\n';
            std::unordered_map<std::uint64_t, std::uint32_t> by_content; // texture content -> one-based map texture id (shared copies)
            const auto content = [](const assets::SkateTexture& t) { // 8 bytes at a time (identity of the pixels, not a TU3 value)
                // ==== world streaming ==== a texture kept as the game's original is identified by its stored data and format
                const auto& bytes = t.original ? t.original->data : t.rgba;
                std::uint64_t h = 0xCBF29CE484222325ull ^ (std::uint64_t(t.width) << 32 | t.height) ^ (std::uint64_t(bytes.size()) << 7);
                if (t.original) h ^= (std::uint64_t(t.original->format) << 48) ^ (std::uint64_t(t.original->faces) << 40) ^ (std::uint64_t(t.original->levels.size()) << 36);
                std::size_t k = 0;
                for (; k + 8 <= bytes.size(); k += 8) { std::uint64_t w; std::memcpy(&w, bytes.data() + k, 8); h = (h ^ w) * 0x100000001B3ull; h ^= h >> 29; }
                for (; k < bytes.size(); ++k) h = (h ^ bytes[k]) * 0x100000001B3ull;
                return h;
            };
            std::size_t shared = 0;
            for (std::size_t i = 0; i < loaded.size(); ++i) {
                if (!loaded[i] || park_material_bases.count(options.park_palette[i].arena)) continue;
                auto& model = *loaded[i];
                std::vector<std::uint32_t> remap(model.textures.size() + 1, 0);
                for (std::size_t t = 0; t < model.textures.size(); ++t) {
                    const auto key = content(model.textures[t]);
                    if (const auto found = by_content.find(key); found != by_content.end()) { remap[t + 1] = found->second; ++shared; continue; }
                    skate->textures.push_back(std::move(model.textures[t]));
                    remap[t + 1] = static_cast<std::uint32_t>(skate->textures.size());
                    by_content.emplace(key, remap[t + 1]);
                }
                park_material_bases[options.park_palette[i].arena] = static_cast<std::uint32_t>(skate->materials.size());
                for (auto material : model.materials) {
                    for (auto& t : material.textures) if (t && t < remap.size()) t = remap[t];
                    if (material.retail) for (auto& b : material.retail->bindings) if (b.texture && b.texture < remap.size()) b.texture = remap[b.texture];
                    material.park_tint = std::array<float, 3>{-1.f, -1.f, -1.f}; // the sentinel: the piece's tint comes from the vertex
                    skate->materials.push_back(std::move(material));
                }
                model.textures.clear();
                park_models.emplace(options.park_palette[i].arena, std::move(model));
            }
            if (options.park_models) options.park_models->clear_texture_cache(); // the palette holds its copies
            std::cout << "PARK palette " << park_models.size() << " models registered with the visual map (" << from_game << " read from the game data, "
                      << shared << " textures shared) in "
                      << std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - palette_start).count() << " ms\n";
        }
        if (skate && !options.mission_hulls.empty() && !options.mission_hull_archives.empty()) { // ==== career story ==== challenge hulls
            const auto hulls_start = std::chrono::steady_clock::now();
            struct LoadedHull { std::optional<assets::District> district; std::vector<Triangle> collision; };
            std::vector<LoadedHull> loaded(options.mission_hulls.size());
            std::vector<std::size_t> order(options.mission_hulls.size());
            std::iota(order.begin(), order.end(), std::size_t{0});
            offload([&] {
                std::for_each(std::execution::par, order.begin(), order.end(), [&](std::size_t i) {
                    for (const auto& archive_path : options.mission_hull_archives) {
                        try {
                            assets::WorldArchive archive(assets::WorldStreamLocation{archive_path, "data/content/missions/" + options.mission_hulls[i]});
                            assets::DistrictLoadOptions load;
                            load.workers = 1;
                            auto hull_read = assets::load_district(archive, load);
                            if (hull_read.map.geometry.vertices.empty()) return; // a Sim-only group (triggers, locators): nothing to draw
                            for (const auto& extension : hull_read.map.extensions)
                                if (std::string_view(extension.tag.data(), 4) == "RWCM")
                                    try { loaded[i].collision = decode_rwcmset(extension.payload).triangles; } catch (const std::exception&) {} // (no clustered mesh)
                            loaded[i].district = std::move(hull_read);
                            return;
                        } catch (const std::exception&) {} // not in this archive
                    }
                });
                return true;
            });
            std::size_t vertices = 0, triangles = 0, rails = 0;
            for (std::size_t i = 0; i < loaded.size(); ++i) {
                if (!loaded[i].district || mission_hulls.count(options.mission_hulls[i])) continue;
                auto& hull_data = *loaded[i].district;
                DebugViewer::MissionHull hull;
                hull.group = options.mission_hulls[i];
                hull.material_base = static_cast<std::uint32_t>(skate->materials.size());
                assets::SkateMap shell; // the materials and textures only: the geometry is drawn through the dynamic props while its challenge runs
                shell.textures = std::move(hull_data.map.textures);
                shell.materials = std::move(hull_data.map.materials);
                assets::merge_skate_object(*skate, shell, {0.f, 0.f, 0.f}, 0.f, hull.group);
                hull.vertices = std::move(hull_data.map.geometry.vertices);
                hull.indices = std::move(hull_data.map.geometry.indices);
                hull.rails = std::move(hull_data.map.rails);
                hull.collision = std::move(loaded[i].collision);
                vertices += hull.vertices.size(); triangles += hull.collision.size(); rails += hull.rails.size();
                mission_hulls.emplace(hull.group, std::move(hull));
            }
            std::cout << "MISSION_HULLS " << mission_hulls.size() << " of " << options.mission_hulls.size() << " challenge groups hold geometry: " << vertices << " vertices, "
                      << triangles << " collision triangles, " << rails << " rails, in "
                      << std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - hulls_start).count() << " ms\n";
        }
        if (skate && options.decoration_shell && !decoration_material_base) { // ==== christmas ==== the decorations' materials (no geometry)
            decoration_material_base = static_cast<std::uint32_t>(skate->materials.size());
            assets::merge_skate_object(*skate, *options.decoration_shell, {0.f, 0.f, 0.f}, 0.f, "christmas");
            std::cout << "CHRISTMAS decorations: " << options.decoration_shell->materials.size() << " materials, " << options.decoration_shell->textures.size()
                      << " textures joined the visual map at " << *decoration_material_base << '\n';
            if (const auto& want = options.decoration_tree_texture; want && options.game_big_dir) {
                // the trees' texture: the retail pine's high-resolution copy, read once a process (kept for every world after)
                static std::map<std::string, std::shared_ptr<const assets::GpuTexture>> read;
                auto& texture = read[want->district + "|" + want->key];
                const auto began = std::chrono::steady_clock::now();
                if (!texture) try {
                    assets::WorldArchive archive(options.game_big_dir->parent_path(), want->district);
                    texture = assets::read_high_texture(archive, want->key, want->x, want->z);
                } catch (const std::exception& e) { std::cout << "CHRISTMAS tree texture " << want->district << ' ' << want->key << " unreadable: " << e.what() << '\n'; }
                if (texture) {
                    assets::SkateMap tree;
                    assets::SkateTexture t;
                    t.name = "christmas:tree@" + want->key;
                    t.width = texture->width;
                    t.height = texture->height;
                    t.original = texture;
                    tree.textures.push_back(std::move(t));
                    assets::SkateMaterial m; // as the object dropper's props: sun + ambient (no lightmap), cut out by the texture's alpha
                    m.name = "christmas:tree";
                    m.colour = {1.f, 1.f, 1.f};
                    m.roughness = .9f;
                    m.textures[0] = 1;
                    m.alpha_mode = 1;
                    m.alpha_cutoff = want->cutoff;
                    m.host_dynamic_lit = true;
                    tree.materials.push_back(std::move(m));
                    decoration_tree_material = static_cast<std::uint32_t>(skate->materials.size()) + 1;
                    assets::merge_skate_object(*skate, tree, {0.f, 0.f, 0.f}, 0.f, "christmas-tree");
                    std::cout << "CHRISTMAS tree texture " << want->district << ' ' << want->key << ' ' << texture->width << 'x' << texture->height
                              << " (material " << *decoration_tree_material << ") in "
                              << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() << " ms\n";
                } else std::cout << "CHRISTMAS tree texture " << want->district << ' ' << want->key << " not found: the pack's tree model\n";
            }
        }
        #if SKATE3_HAS_NATIVE_WORLD
        if(skate && options.game_big_dir && options.native_world){
            try{world_lighting=offload([&]{return load_retail_world_materials(*skate,*options.game_big_dir,options.shadow_location,native_sky?&*native_sky:nullptr,options.retail_water);});}
            catch(const std::exception& e){std::cout<<"NATIVE_WORLD unavailable: "<<e.what()<<'\n';}
        }
        #endif
        // ==== skate 2 world ==== Skate 2's terrain (rock / grass by slope): its second layer, overlay and blend into the material bank
        // HOST A/B: SKATE3_SKATE2_TERRAIN=0 leaves the terrain on its first layer (the look before)
        static const bool skate2_terrain_off = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_SKATE2_TERRAIN") == 0 && v && *v == '0'; std::free(v); return off; }();
        if (skate && skate2_world && !skate2_data.empty() && !skate2_terrain_off) {
            try { offload([&] { return apply_skate2_terrain(*skate, skate2_data); }); }
            catch (const std::exception& e) { std::cout << "SKATE2_TERRAIN unavailable: " << e.what() << '\n'; }
        }
        #if defined(SKATE3_HAS_SKATE2_PROGRAMS)
        // ==== skate 2 programs ==== (research/SHADER_LEAN.md 10) Skate 2's own translated world programs; SKATE3_SKATE2_PROGRAMS=0: none
        static const bool skate2_programs_off = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_SKATE2_PROGRAMS") == 0 && v && *v == '0'; std::free(v); return off; }();
        if (skate && skate2_world && !skate2_data.empty() && !skate2_programs_off && options.native_world) {
            try { offload([&] { return apply_skate2_programs(*skate, skate2_data, world_lighting ? &*world_lighting : nullptr); }); }
            catch (const std::exception& e) { std::cout << "SKATE2_PROGRAMS unavailable: " << e.what() << '\n'; }
        }
        #endif
        #if defined(SKATE3_HAS_SKATE1_PROGRAMS)
        // ==== skate 1 programs ==== (research/SHADER_LEAN.md 19) Skate 1's own translated world programs; SKATE3_SKATE1_PROGRAMS=0: none
        static const bool skate1_programs_off = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_SKATE1_PROGRAMS") == 0 && v && *v == '0'; std::free(v); return off; }();
        if (skate && skate1_world && !skate1_data_dir.empty() && !skate1_programs_off && options.native_world) {
            try { offload([&] { return apply_skate1_programs(*skate, skate1_data_dir); }); }
            catch (const std::exception& e) { std::cout << "SKATE1_PROGRAMS unavailable: " << e.what() << '\n'; }
        }
        #endif
        if (skate && options.native_world) report_world_programs(*skate);
        for (auto& merge : deferred_object_renders) merge(); // ==== object dropper ==== after the native world frames (see above)
        deferred_object_renders.clear();
        if (skate) for (const auto& object : options.dropper_palette) { // the live dropper's materials / textures (no geometry)
            if (!object || dropper_material_bases.count(object->name)) continue;
            assets::SkateMap shell; shell.textures = object->render.textures; shell.materials = object->render.materials;
            dropper_material_bases[object->name] = static_cast<std::uint32_t>(skate->materials.size());
            assets::merge_skate_object(*skate, shell, {0.f, 0.f, 0.f}, 0.f, object->name);
        }
        if (!options.dropper_palette.empty()) std::cout << "DROPPER palette " << dropper_material_bases.size() << " objects registered with the visual map\n";
        if (skate) ce_billboards(*skate, skate1_world, skate2_world); // ==== CE billboards ==== (materials and corners: before the visual map)
        // Visual map data is pure CPU too; build it before the renderer exists so the loading screen keeps animating through it.
        std::optional<VisualMapData> prepared_visual;
        assets::SkateMap empty_visual_map;
        if (skate || skater) prepared_visual = offload([&] {
            auto data = build_visual_map(skate ? *skate : empty_visual_map, skater ? &*skater : nullptr);
            if (skate) attach_map_islands(data, *skate);
            if (skate) if (const auto runs = render::sort_host_runs_spatially(data)) // ==== optimize ====
                std::cout << "MAP_CULL " << runs << " material runs put in spatial order for the HOST cull blocks (no TU3 islands)\n";
            if (skate) attach_residency(data);
            if (skater && !extra_actors.empty()) { // ==== culling ==== each living-world instance's index runs (research/RENDER_CULL_LOD.md)
                std::vector<std::uint32_t> first, count;
                for (const auto& actor : extra_actors) { first.push_back(actor.vertex_first); count.push_back(static_cast<std::uint32_t>(actor.model->vertices.size())); }
                attach_actor_instances(data, *skater, first, count);
            } else data.skater_triangle_position = {};
            return data;
        });
        auto collision_done = offload([&] { return collision_chain.get(); }); // ==== performance ==== the collision chain's join
        world = std::move(collision_done.world);
        if (reuse_collision) std::cout << "LOADING reused district collision tree\n";
        else if (district) { retained_district_collision = world; retained_collision_identity = district_cache_identity; retained_collision_surfaceless = options.include_surfaceless; }
        std::cout << "LOADING collision chain world_ms=" << collision_done.world_ms << " mesh_ms=" << collision_done.mesh_ms
                  << " fingerprint_ms=" << collision_done.fingerprint_ms << " (beside the visual chain)\n";
        const CollisionAsset& a = world->asset();
        CollisionMeshData mesh = std::move(collision_done.mesh);
        { // HOST mod Street Lamps (include/skate3/host_lamps.hpp): the lamp heads, found once per district (kept across CAS visits).
          // Here, after the collision worker published `world`: before it the scan saw no world, the viewer sent no lamp list and
          // Graphics Overhaul could not tell the district (the fork's fix on codex/mods-2026-11-22, d3dbac5).
            static std::string lamps_identity;
            static std::shared_ptr<const HostLamps> lamps;
            if (skate && world && !options.placeholder_world) {
                if (district_cache_identity.empty() || lamps_identity != district_cache_identity || !lamps) {
                    const auto began = std::chrono::steady_clock::now();
                    auto found = std::make_shared<HostLamps>();
                    found->district = options.map.stem().string();
                    // ==== no auto lamps ==== (user, 2026-11-30: "completely remove the auto lighter"; "get rid of all the lights on
                    // the skate 1 map" / "the skate 2 map lights"): no lamp heads are found by shape any more (find_host_lamps is not
                    // run), so a map lights only what its lamp list (modding/data/lamps, the player's Lamp Editor file), a custom map's
                    // own lights or Glow Painter bulbs say. Skate 1 / Skate 2 maps have no list, so they have no lamps.
                    if (options.custom_map && !options.custom_map->file.lights.empty()) {
                        // ==== custom maps ==== the map's own lights (LITE: each emissive object's faces' centre, each Blender point /
                        // area / spot light), with their sizes, beside any lamps found by shape. A Blender light with its settings
                        // (LITX) lights as it is set in Blender (custom_map_lamp): a point light is a lamp, a spot or area light a
                        // spotlight entry with its direction; day and night unless its s3_night_only is on.
                        found->head_sizes.assign(found->heads.size(), 1.f);
                        found->light_sizes.assign(found->lights.size(), 1.f);
                        found->head_styles.assign(found->heads.size(), HostLampStyle{});
                        found->light_styles.assign(found->lights.size(), HostLampStyle{});
                        found->spot_styles.assign(found->spots.size(), HostLampStyle{});
                        std::size_t own_lamps = 0, own_spots = 0, blender_lights = 0, day_lights = 0;
                        for (const auto& l : options.custom_map->file.lights) {
                            if (l.blender) {
                                // no lamp-head glow or halo (a Blender light is not seen in a render, only its light; the fixture
                                // is the map's own mesh, an emissive one glows): a lamp without a head, a spot entry whose style
                                // says physical (vk_renderer.cpp leaves those out of the glows)
                                const auto lamp = custom_map_lamp(l);
                                if (l.kind == 0) {
                                    found->lights.push_back({l.position[0], l.position[1], l.position[2], 1.f});
                                    found->light_sizes.push_back(lamp.size);
                                    found->light_styles.push_back(lamp.style);
                                } else {
                                    found->spots.push_back({l.position[0], l.position[1], l.position[2], l.direction[0], l.direction[1], l.direction[2], lamp.size});
                                    found->spot_styles.push_back(lamp.style);
                                }
                                ++blender_lights;
                                day_lights += lamp.style.day ? 1 : 0;
                                continue;
                            }
                            const float size = std::clamp(l.size, 0.25f, 4.f);
                            if (l.spot) { found->spots.push_back({l.position[0], l.position[1], l.position[2], l.direction[0], l.direction[1], l.direction[2], size}); found->spot_styles.emplace_back(); ++own_spots; continue; }
                            found->heads.push_back(l.position);
                            found->head_sizes.push_back(size);
                            found->head_styles.emplace_back();
                            found->lights.push_back({l.position[0], l.position[1], l.position[2], 1.f});
                            found->light_sizes.push_back(size);
                            found->light_styles.emplace_back();
                            ++own_lamps;
                        }
                        std::cout << "CUSTOM_MAP lights: " << own_lamps << " lamp(s) and " << own_spots << " spotlight(s) for the Graphics Overhaul's night lights, "
                                  << blender_lights << " Blender light(s) lit as set in Blender (" << day_lights << " day and night, "
                                  << blender_lights - day_lights << " at night only)\n";
                    }
                    if (options.custom_map)
                        for (const auto& g : options.custom_map->file.glows)
                            found->glows.push_back({g.centre[0], g.centre[1], g.centre[2], g.radius, g.colour[0], g.colour[1], g.colour[2], g.strength});
                    lamps = found;
                    lamps_identity = district_cache_identity;
                    std::cout << "STREET_LAMPS " << lamps->heads.size() << " lamp heads, " << lamps->lights.size() << " lamps found in "
                              << std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - began).count() << " ms\n";
                }
                set_host_lamps(lamps);
            } else set_host_lamps(nullptr);
        }
        if (options.before_renderer) { auto handed=options.before_renderer();
            if(handed.window)options.reuse_window=std::move(handed.window);
            if(handed.renderer)options.reuse_renderer=std::move(handed.renderer);
        }
        bounds = mesh.bounds;
        const auto fingerprint=collision_done.fingerprint;
        std::cout << "VIEWER [DIAGNOSTIC] map=" << a.name << " triangles=" << a.triangles.size()
                  << " meshes=" << a.mesh_names.size() << " decoded_fnv64=" << std::hex << fingerprint
                  << std::dec << " spawn=" << a.spawn.x << ',' << a.spawn.y << ',' << a.spawn.z << " heading=" << a.heading
                  << '\n';

        std::vector<LineVertex> lines;
        append_axes(lines, {0.f, 0.f, 0.f}, 50.f);
        append_spawn_marker(lines, a.spawn, a.heading, 2.5f);
        append_bounds(lines, mesh.bounds);

        if (options.reuse_window) { window = std::static_pointer_cast<Win32Window>(options.reuse_window); window->set_title(widen(options.title)); }
        else {
            window = std::make_shared<Win32Window>(widen(options.title), options.width, options.height, !options.hidden, reinterpret_cast<void*>(options.embed_parent_window));
            if (options.start_borderless && !options.hidden) window->toggle_borderless(); // (an embedded child ignores it)
        }
        if(options.embed_parent_window){
            const auto parent=reinterpret_cast<HWND>(options.embed_parent_window);
            const auto child=static_cast<HWND>(window->native().hwnd);
            const auto style=GetWindowLongPtrW(child,GWL_STYLE);
            if(!IsWindow(parent)||!IsWindow(child)||GetParent(child)!=parent||GetAncestor(child,GA_ROOT)!=parent||!(style&WS_CHILD))
                throw std::runtime_error("Reused viewer window is not embedded in the requested parent");
        }
        if(options.reuse_renderer){renderer=std::static_pointer_cast<VulkanRenderer>(options.reuse_renderer);std::cout<<"LOADING renderer retained\n";
            renderer->set_vsync(options.vsync);} // ==== vsync switch ==== the carried renderer takes this map's choice (Mods > Other)
        else renderer = std::make_shared<VulkanRenderer>(window->native(), window->width(), window->height(),
                                                    VulkanRenderer::Options{options.validation, options.vsync, options.resolution,
                                                                            options.msaa_samples, options.upscale, options.prepare_map_pipelines,
                                                                            options.max_anisotropy});
        assets::set_apt_screen(renderer->render_extent()); // widescreen: the UI the host builds lays out on this image
        renderer->upload_collision(mesh.vertices,options.loading_tick);
        renderer->upload_lines(lines);
        offload([&]{mesh={};return true;});
        if (options.game_big_dir) {
            try {
                retail_shadows = offload([&]{return load_retail_shadow_data(*options.game_big_dir, options.shadow_location,
                                                                            skate ? std::string_view(skate->name) : std::string_view{});});
                renderer->set_board_occlusion_texture(*retail_shadows->board_occlusion);
                if (retail_shadows->vignette_gradient) renderer->set_vignette_texture(*retail_shadows->vignette_gradient); // ==== Party Play ==== the fisheye pass
                const auto& c = retail_shadows->cascades;
                std::cout << "RETAIL_SHADOWS cascade_shadowmap half_extents=" << c.half_extent[0] << ',' << c.half_extent[1] << ','
                          << c.half_extent[2] << " margin=" << c.depth_margin << " sigma=" << c.blur_sigma_5 << ',' << c.blur_sigma_3
                          << " sun(" << options.shadow_location << ")=" << retail_shadows->sun.x << ',' << retail_shadows->sun.y << ','
                          << retail_shadows->sun.z << " deck_ao=" << retail_shadows->deck_params[0] << ',' << retail_shadows->deck_params[1]
                          << ',' << retail_shadows->deck_params[2] << " board_occlusion=" << retail_shadows->board_occlusion->width << 'x'
                          << retail_shadows->board_occlusion->height << '\n';
                const auto& k = retail_shadows->park;
                std::cout << "RETAIL_SHADOWS csm_park_edit far half_extents=" << k.half_extent[0] << ',' << k.half_extent[1] << " sigma="
                          << k.blur_sigma_5 << ',' << k.blur_sigma_3 << " exp_bias=" << k.exp_bias[0] << ',' << k.exp_bias[1] << ','
                          << k.exp_bias[2] << " world=" << (retail_shadows->park_world.empty() ? "(none: S+0 != 1 values)" : retail_shadows->park_world)
                          << " heights=" << k.near_height << ',' << k.min_far_height << " dynamic=" << k.dynamic_colour[0] << ','
                          << k.dynamic_colour[1] << ',' << k.dynamic_colour[2] << " exponential=" << k.exponential_colour[0] << ','
                          << k.exponential_colour[1] << ',' << k.exponential_colour[2] << '\n';
            } catch (const std::exception& e) {
                std::cout << "RETAIL_SHADOWS off: " << e.what() << '\n';
            }
        } else {
            std::cout << "RETAIL_SHADOWS off: no game data folder (db.big, miscboot.big)\n";
        }
        if (skate || skater) {
            // A retail board can also be inspected over the collision-only map.
            assets::SkateMap empty_map;
            const auto& visual = skate ? *skate : empty_map;
            // Ownership transfers to the upload; copying a district's decoded
            // pixels here otherwise blocks presentation while duplicating >1 GB.
            std::vector<assets::SkateTexture> textures;
            if(keeps_live()&&live_board&&skate)live_map=*skate; // the set as loaded (replace_character rebuilds this upload)
            world_texture_ids.clear();
            if (skate && world_textures) // map texture ids are one-based in upload order: the map's own textures come first
                for (std::size_t i = 0; i < skate->textures.size(); ++i)
                    if (world_textures->known(skate->textures[i].name)) world_texture_ids.emplace(skate->textures[i].name, static_cast<std::uint32_t>(i + 1));
            const std::array<float, 3> map_spawn = skate ? skate->spawn : std::array<float, 3>{};
            const auto paint_texture_count = skate ? skate->textures.size() : 0u;
            if (options.blend_export && !blend_recorder) blend_recorder = std::make_unique<blend_export::Recorder>(*options.blend_export); // ==== blend export ====
            if (blend_recorder && skater) blend_recorder->keep_player(*skater, static_cast<std::uint32_t>(visual.materials.size()));
            if(skate)textures=std::move(skate->textures);
            if(skater)textures.insert(textures.end(),std::make_move_iterator(skater->textures.begin()),std::make_move_iterator(skater->textures.end()));
            auto visual_data=std::move(*prepared_visual);
            keep_foliage_cutoffs(visual_data,visual);
            keep_live_room(visual_data); // ==== live looks ==== room for the skaters swapped in later
            live_model_textures.clear();
            live_model_serials.clear();
            std::size_t kept_player_textures = 0; // the board's and the character's, kept after the upload for the first swap's matches
            if (live_upload_base && skater) { // the model's textures: the board's and the character's, then each bundle's (as merged above)
                const std::span<const assets::SkateTexture> model_textures = std::span<const assets::SkateTexture>(textures).last(skater->textures.size());
                std::size_t bundle_textures = 0;
                for (const auto& src : extra_bundle_sources) bundle_textures += src.textures.size();
                bool aligned = bundle_textures <= model_textures.size();
                if (aligned) { // each bundle's textures where this numbering says they are (by name and size), else no serials
                    std::size_t at = model_textures.size() - bundle_textures;
                    for (const auto& src : extra_bundle_sources)
                        for (const auto& t : src.textures) {
                            const auto& u = model_textures[at++];
                            aligned = aligned && u.name == t.name && u.width == t.width && u.height == t.height && u.rgba.size() == t.rgba.size();
                        }
                }
                if (aligned) {
                    kept_player_textures = model_textures.size() - bundle_textures;
                    visual_data.model_texture_serials = live_texture_serials(model_textures.first(kept_player_textures), true);
                } else std::cout << "LIVE_UPLOAD the load's model textures are not the board's and character's followed by the bundles': no texture serials (the first swap uploads them all)\n";
            }
            // Living world bundles: their GPU materials follow the map's (build_visual_map: map count + skater index + 1).
            for (const auto& bundle : actor_bundle_materials)
                for (std::size_t k = 0; k < bundle.colorize.size(); ++k) {
                    auto& m = visual_data.materials[visual.materials.size() + bundle.first + k + 1];
                    m.flags |= bundle.slot << render::visual_material_flags::actor_slot_shift;
                    if (bundle.slot && bundle.colorize[k]) m.flags |= render::visual_material_flags::colorize;
                }
            actor_bundle_materials.clear();
            {   // a new picker each map: Graphics Overhaul may still hold the last one (render::glow_paint_picker)
                auto picker = std::make_shared<GlowPaintPicker>();
                picker->reset(visual_data,std::span<const assets::SkateTexture>(textures).first(paint_texture_count));
                glow_picker = picker;
                publish_glow_paint_picker(std::move(picker));
            }
            const VisualMapStats s = renderer->upload_visual_map(visual_data, textures, options.loading_tick);
            if (kept_player_textures && skater) { // a copy: the load's list is used below (==== Edit Skater swaps ====)
                const auto first = textures.end() - static_cast<std::ptrdiff_t>(skater->textures.size());
                live_model_textures.assign(first, first + static_cast<std::ptrdiff_t>(kept_player_textures));
                live_model_serials.assign(visual_data.model_texture_serials.begin(), visual_data.model_texture_serials.begin() + static_cast<std::ptrdiff_t>(kept_player_textures));
            }
            renderer->set_automatic_glow_paint(std::move(sign_glow),std::move(sign_lights));
            if (world_textures && !world_texture_ids.empty()) { // TU3 sub_828A3708: the world load waits for the focus's cells
                const auto began = std::chrono::steady_clock::now();
                const auto at = options.stream_focus ? *options.stream_focus : options.camera ? std::array<float, 3>{(*options.camera)[0], (*options.camera)[1], (*options.camera)[2]} : map_spawn;
                world_textures->set_focus(at[0], at[2]);
                world_textures->load_focus_blocking(std::chrono::milliseconds(5000));
                // A prefetch can leave nearby cells loaded before these GPU slots exist.
                // Upload the complete resident Tex set, including cells shared with the prefetch.
                for (const auto& c : world_textures->current())
                    if (const auto it = world_texture_ids.find(c.key); it != world_texture_ids.end()) {
                        if (blend_recorder) blend_recorder->saw_texture(it->second, c.high); // ==== blend export ====
                        renderer->stream_map_texture(it->second, c.high);
                    }
                renderer->flush_streamed_textures();
                stream_last_focus = std::array<float, 2>{at[0], at[2]};
                const auto st = world_textures->stats();
                const auto rs = renderer->streamed_texture_stats();
                std::cout << "STREAM_TEX initial focus " << at[0] << ',' << at[2] << " cell " << st.focus_cell << " cells " << st.loaded_cells << " textures "
                          << rs.streamed << " streamed_mb " << (rs.streamed_bytes >> 20) << " map_texture_mb " << (rs.map_texture_bytes >> 20) << " ms "
                          << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() << '\n';
            }
            if (options.articulated_board_model) {
                rigid_board = *skater;
                if (character) {
                    rigid_board->vertices.resize(board_vertex_count);
                    for (auto& v : character->vertices) v.material += static_cast<std::uint32_t>(visual.materials.size());
                }
                std::vector<const assets::SkaterModel*> offset_bundles; // living world bundles are shared by their instances
                for (auto& actor : extra_actors) {
                    if (std::find(offset_bundles.begin(), offset_bundles.end(), actor.model.get()) != offset_bundles.end()) continue;
                    offset_bundles.push_back(actor.model.get());
                    for (auto& v : actor.model->vertices) v.material += static_cast<std::uint32_t>(visual.materials.size());
                }
                // GPU material ids share the visual map's namespace.
                for (auto& v : rigid_board->vertices) v.material += static_cast<std::uint32_t>(visual.materials.size());
                rigid_board->textures.clear();
                std::cout << "RETAIL_BOARD vertices=" << rigid_board->vertices.size()
                          << " triangles=" << rigid_board->indices.size() / 3 << " articulated_bodies=7\n";
            }
            std::cout << "VISUAL_MAP textures=" << s.textures << " materials=" << s.materials
                      << " opaque_triangles=" << s.opaque_triangles << " blend_triangles=" << s.blend_triangles
                      << " environment_cubes=" << s.environment_cubes
                      << " texture_gpu_mb=" << s.texture_bytes / (1024 * 1024) << '\n';
            if (options.skater_model)
                std::cout << "SKATER_MODEL " << options.skater_model->string() << " body_id=" << options.skater_body_id
                          << " scale=" << options.skater_scale << " vertices=" << skater->vertices.size()
                          << " triangles=" << skater->indices.size() / 3 << " static_pose=1\n";
            if (blend_recorder) blend_recorder->keep_world(std::move(visual_data), std::move(textures), visual.materials); // ==== blend export ====
            offload([&]{
                // Free large CPU upload buffers away from the presentation thread too.
                textures.clear();visual_data={};skate.reset();skater.reset();return true;
            });
        }
        std::cout << "device=" << renderer->device_name() << " msaa=" << renderer->msaa_samples() << "x load_ms="
                  << std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count()
                  << '\n';
        { // ==== world streaming ==== process memory after the load (native district vs package comparisons)
            PROCESS_MEMORY_COUNTERS_EX pm{};
            pm.cb = sizeof(pm);
            if (K32GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pm), sizeof(pm)))
                std::cout << "LOAD_MEMORY private_mb=" << (pm.PrivateUsage >> 20) << " working_set_mb=" << (pm.WorkingSetSize >> 20)
                          << " peak_working_set_mb=" << (pm.PeakWorkingSetSize >> 20) << '\n';
        }
        if (options.print_controls && options.debug_controls) print_controls();
        if(options.loading_tick)options.loading_tick();

        if (options.camera) {
            const auto& c = *options.camera;
            camera.position = {c[0], c[1], c[2]};
            camera.yaw = c[3];
            camera.pitch = c[4];
        } else if (options.overview) view_overview();
        else view_spawn();

        params.colour = options.colour;
        params.wire = options.wire;
        has_map = renderer->has_visual_map();
        params.show_collision = (options.map.extension() != ".skate" && !options.custom_map) || !has_map || options.show_collision_with_map;
        params.show_gizmos = options.show_reference_gizmos;
        params.map_view = options.map_view;
        params.exposure = options.exposure;
        params.user_exposure = options.user_exposure > 0.f && std::isfinite(options.user_exposure) ? options.user_exposure : 1.f; // HOST
        if(options.game_big_dir&&has_map){
            const auto db_shared=offload([&]{return assets::shared_attrib_database(*options.game_big_dir/"db.big");});const auto& db=*db_shared;
            // ==== culling ==== the anti-frustum selection radius (rendering/viz_curtains 0x26E595493AC54662, 300 m; the collection the
            // RenderMan ctor binds for AntiFrustumManager::Select_Antifrustums 827FD548; research/RENDER_CULL_LOD.md 1.5)
            if(options.anti_frustums)if(const auto* curtains=db.find_collection("rendering","viz_curtains"))
                if(const auto f=db.resolve_field(*curtains,0x26E595493AC54662ull);f&&f->value&&f->value->raw.size()==4){
                    params.curtain_radius=f->value->as_float();std::cout<<"MAP_CURTAINS radius "<<params.curtain_radius<<" m (rendering/viz_curtains)\n";}
            const auto* location=db.find_collection("render_locations",options.shadow_location);
            const auto selected=[&](std::string_view group,std::uint64_t field,std::string_view fallback){
                if(location)if(const auto ref=db.resolve_field(*location,field);ref&&ref->value&&ref->value->raw.size()>=8){
                    std::uint64_t key=0;for(unsigned i=0;i<8;++i)key=(key<<8)|ref->value->raw[i];
                    if(const auto* value=db.find_collection(assets::attrib_hash64(group),key))return value;
                }
                return db.find_collection(group,fallback);
            };
            const auto* c=selected("rendering",0xC345507C4B9B6F62ull,"auto_exposure");
            if(c){const auto f=db.resolve_field(*c,0xA3BC00DBC916B065ull);if(f&&f->value)if(options.reference_world_exposure)params.world_exposure=f->value->as_float();}
            if(c&&options.reference_world_exposure&&options.auto_world_exposure){ // ==== auto exposure ==== the retail tuning drives the world exposure
                const auto read=[&](std::string_view n,float& out){if(const auto f=db.resolve_field(*c,n);f&&f->value&&f->value->raw.size()==4)out=f->value->as_float();};
                read("auto_exposure_min",auto_exposure.min);read("auto_exposure_max",auto_exposure.max);
                read("auto_exposure_target_luminance",auto_exposure.target);read("auto_exposure_damping",auto_exposure.damping);
                auto_exposure.enabled=auto_exposure.min>0.f&&auto_exposure.max>=auto_exposure.min&&auto_exposure.target>0.f;
                if(auto_exposure.enabled){params.world_exposure=std::clamp(1.f,auto_exposure.min,auto_exposure.max);auto_exposure.goal=params.world_exposure;}
                std::cout<<"AUTO_EXPOSURE "<<(auto_exposure.enabled?"on":"off")<<": min "<<auto_exposure.min<<" max "<<auto_exposure.max<<" target "<<auto_exposure.target
                         <<" damping "<<auto_exposure.damping<<" [retail tuning; HOST metering]\n";
            }
            const auto* bloom=selected("post_fx",0xFCA631C5B7DE4BE2ull,"bloom");
            if(bloom){const auto value=[&](std::uint64_t key){const auto f=db.resolve_field(*bloom,key);if(!f||!f->value)throw std::runtime_error("missing bloom field");return f->value->as_float();};
                params.bloom={options.bloom,true,false,value(0x1C226B5FDD1A430Dull),value(0x9EF7C9EADE67E97Cull),value(0xF3DCD6B381BCE484ull),value(0x88EBAC70289B826Dull)};
            }
            load_park_postfx(db,bloom);
            // ==== Party Play ==== the fisheye pass's f_Fisheye_Warp: postfx/main's three floats PostFX::SetParameters loads into PostFX+0x440
            // every frame (fields ..5E35E90C, ..09FC3D00, ..5DF6C989; research/PARTY_PLAY.md section 13). INFERRED that +0x440 is the
            // shader's c1 (the name hash of the effect's parameter table was not resolved); z = 1 puts the vignette's black edge at
            // r = 0.94 of the screen height, where the retail capture has it.
            if(const auto* postfx_main=db.find_collection("postfx","main"))try{
                const auto number=[&](std::uint64_t key){const auto f=db.resolve_field(*postfx_main,key);if(!f||!f->value||f->value->raw.size()!=4)throw std::runtime_error("postfx/main field");return f->value->as_float();};
                lens_warp={number(0x03D419B25E35E90Cull),number(0xC83E225B09FC3D00ull),number(0xD35E9A015DF6C989ull)};
                std::cout<<"LENS fisheye warp ("<<(*lens_warp)[0]<<", "<<(*lens_warp)[1]<<", "<<(*lens_warp)[2]<<") from postfx/main\n";
            }catch(const std::exception& e){std::cout<<"LENS no fisheye warp: "<<e.what()<<'\n';}
            // ==== custom maps ==== a Skater XL map's own colour grade (its HDRP Volume profile, custom_map_grade_lut) in place of the
            // district's colour cube
            if(options.colour_grade&&options.custom_map&&options.custom_map->file.grade.present){
                renderer->set_colour_lut_texture(custom_map_grade_lut(options.custom_map->file.grade));params.bloom.colour_grade=true;
                std::cout<<"COLOUR_GRADE the map's own (its Skater XL post-processing profile)\n";
            }
            // ==== custom maps ==== a Skater XL map's ambient occlusion (its profile's AmbientOcclusion; the renderer draws it with the
            // Graphics Overhaul's Ambient Occlusion on)
            params.ambient_occlusion = {};
            if(options.custom_map&&options.custom_map->file.grade.ao_intensity>0.f){
                params.ambient_occlusion={options.custom_map->file.grade.ao_intensity,options.custom_map->file.grade.ao_radius};
                std::cout<<"AMBIENT_OCCLUSION the map's own: intensity "<<params.ambient_occlusion.intensity<<", radius "<<params.ambient_occlusion.radius<<" m\n";
            }
            // ==== skate it world ==== no colour grade: the Wii draws its TEV output as it is (PROVISIONAL: visual_treatments_wii.rg2 not read)
            else if(skate_it_world)std::cout<<"COLOUR_GRADE off: Skate It world\n";
            else if(!skate2_world)try{if(options.colour_grade){
                if(skate1_world&&skate1_grade.layer){ // ==== skate 1 world ==== Skate 1's own nine cubes (data/big/miscboot.big), picked by the camera's position
                    for(const auto region:assets::kSkate1ColourRegions){
                        const auto bytes=assets::read_skate1_colour_cube(skate1_data_dir,region);
                        skate1_grade.cubes.push_back(colour_lut_from_tiled_cube(bytes,std::string(assets::skate1_colour_cube_name(region))));
                    }
                    skate1_grade.current=-1;skate1_grade.blend=1.f;skate1_grade.active=true;
                    renderer->set_colour_lut_texture(skate1_grade.cubes.front()); // the first frame's update snaps to the camera's region
                    std::cout<<"COLOUR_GRADE Skate 1: "<<skate1_grade.cubes.size()<<" cubes from miscboot.big, "<<skate1_grade.layer->tile_count()<<" painter tiles\n";
                }else renderer->set_colour_lut_texture(load_retail_colour_lut(*options.game_big_dir,options.shadow_location,options.shipped_cube_candidate));
                params.bloom.colour_grade=true;}}catch(const std::exception& e){std::cout<<"COLOUR_GRADE off: "<<e.what()<<'\n';}
            // ==== skate 2 world ==== Skate 2's own colour grade (assets/skate2_grade.hpp): its colour cubes, the one painted under the
            // camera (eColorCube) blended in over six seconds as PostFX::UpdateColourCube does. The LUT image starts as colour_cube/default;
            // each frame's cube is copied in place (FrameParams::colour_lut_update), the first one at the first frame's camera.
            skate2_grade.reset();
            skate2_cube_blend = {};
            skate2_cube_logged = 0;
            skate2_cube_on = false;
            skate2_environment_blend = {};
            skate2_fog_logged = skate2_sky_logged = 0;
            // The same load reads Skate 2's fog / sky collections and the eFog / eSky layers (Skate2EnvironmentBlend below), so it runs
            // with the grade off too; only the cube waits for options.colour_grade.
            if(skate2_world)try{
                skate2_grade=assets::Skate2ColourGrade::load(skate2_data,skate2_cube_layer?std::span<const assets::Skate2CubeLayerRecord>(*skate2_cube_layer):std::span<const assets::Skate2CubeLayerRecord>{});
                if(options.colour_grade){
                    const auto* first=skate2_grade->cube(assets::kSkate2DefaultColourCube);
                    if(!first)throw std::runtime_error("colour_cube/default names no shipped cube");
                    renderer->set_colour_lut_texture(*first);params.bloom.colour_grade=true;skate2_cube_on=true;
                    std::cout<<"COLOUR_GRADE Skate 2's colour cubes (default "<<first->name<<"; the painted cube under the camera)\n";
                }
            }catch(const std::exception& e){skate2_grade.reset();skate2_cube_on=false;std::cout<<"COLOUR_GRADE Skate 2 off: "<<e.what()<<'\n';}
            // HOST A/B: SKATE3_SKATE2_ENV=0 leaves San Vanelona unfogged with Skate 2's default sky (the look before)
            static const bool skate2_env_off = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_SKATE2_ENV") == 0 && v && *v == '0'; std::free(v); return off; }();
            skate2_environment_on = skate2_grade && !skate2_env_off;
            if(skate2_grade)std::cout<<"SKATE2_ENV "<<(skate2_environment_on?"on: Skate 2's fog and sky, blended by WorldPainter's eFog / eSky at the camera":"off (SKATE3_SKATE2_ENV=0)")<<'\n';
            // ==== skate 2 world ==== Skate 2's sun (assets/skate2_grade.hpp Skate2Sun): the world location's sun vector, or its sun map
            // sampled at the skater each frame, in place of University's sun_position for the shadows, the characters and the sky.
            // HOST A/B: SKATE3_SKATE2_SUN=0 keeps University's sun (the look before).
            static const bool skate2_sun_off = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_SKATE2_SUN") == 0 && v && *v == '0'; std::free(v); return off; }();
            skate2_sun.reset();
            skate2_sun_now.reset();
            if(skate2_world&&!skate2_data.empty()&&!skate2_sun_off)try{
                skate2_sun=offload([&]{return assets::Skate2Sun::load(skate2_data);});
                std::cout<<"SKATE2_SUN "<<skate2_sun->describe()<<'\n';
            }catch(const std::exception& e){skate2_sun.reset();std::cout<<"SKATE2_SUN off (University's sun): "<<e.what()<<'\n';}
            // ==== skate 1 lighting ==== Skate 1's sun in its world, as Skate 2's above: the shadows, the characters, the sky and the
            // Graphics Overhaul's Dynamic Lighting light with it (University's sun lit it before: the skater's shadow and the live light
            // fell another way than the baked shadows). HOST A/B: SKATE3_SKATE1_SUN=0 keeps University's sun.
            static const bool skate1_sun_off = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_SKATE1_SUN") == 0 && v && *v == '0'; std::free(v); return off; }();
            skate1_sun.reset();
            if(skate1_world&&!skate1_data_dir.empty()&&!skate1_sun_off)try{
                if(const auto s=assets::read_skate1_sun(skate1_data_dir)){skate1_sun=Vec3{(*s)[0],(*s)[1],(*s)[2]};
                    std::cout<<"SKATE1_SUN toward "<<(*s)[0]<<','<<(*s)[1]<<','<<(*s)[2]<<" (rendering default LightPosition)\n";}
                else std::cout<<"SKATE1_SUN off (University's sun): no LightPosition in skater.vlt\n";
            }catch(const std::exception& e){skate1_sun.reset();std::cout<<"SKATE1_SUN off (University's sun): "<<e.what()<<'\n';}
            // ==== skate 2 world ==== Skate 2 lights its world at g_envattributes[2].x = 1 (its Vault default; the Rust port's
            // envattributes2.x) with no auto exposure: Skate 2's lightmap / sky programs are authored for it, where University's
            // authored maximum (2.5) washed San Vanelona out. PROVISIONAL: Skate 2's WorldPainter exposure layer (eExposure 17) is not read.
            skate2_exposure={};
            if(skate2_world){
                params.world_exposure=1.f;auto_exposure.enabled=false;
                // ==== skate 2 exposure ==== its own tuning; SKATE3_SKATE2_EXPOSURE=0 (HOST A/B): the fixed 1 of before
                static const bool exposure_off=[]{char* v=nullptr;std::size_t n=0;const bool off=_dupenv_s(&v,&n,"SKATE3_SKATE2_EXPOSURE")==0&&v&&*v=='0';std::free(v);return off;}();
                if(!exposure_off)try{
                    if(const auto set=skate2_exposure_set(*assets::skate2_vault(skate2_data),0x2B00CF9BB190CE8Dull)){
                        const auto& v=*set;
                        skate2_exposure.on=true;skate2_exposure.defaults=skate2_exposure.from=skate2_exposure.to=v;
                        skate2_exposure.target=v[0];skate2_exposure.min=v[1];skate2_exposure.max=v[2];skate2_exposure.damping=v[3];
                        skate2_exposure.exposure=std::clamp(1.f,v[1],v[2]);params.world_exposure=skate2_exposure.exposure;
                    }
                }catch(const std::exception& e){std::cout<<"SKATE2_EXPOSURE unavailable: "<<e.what()<<'\n';}
                if(skate2_exposure.on)std::cout<<"SKATE2_EXPOSURE on: target "<<skate2_exposure.target<<" min "<<skate2_exposure.min<<" max "<<skate2_exposure.max
                                               <<" damping "<<skate2_exposure.damping<<" [Skate 2's rendering auto exposure; HOST scene meter]\n";
                else std::cout<<"WORLD_EXPOSURE Skate 2 world: 1 (its default; no auto exposure)\n";
            }
            // ==== skate 1 world ==== Skate 1 lights its lightmapped world with the same stand-in (visual_map.cpp, the lightmap's colour ramp is
            // not read): drawn at University's 2.5 the world is blown out, so it takes Skate 2's fixed 1. PROVISIONAL.
            // ==== skate it world ==== its lightmapped levels drawn by the same stand-in at a fixed 1, as Skate 1 / 2 began (PROVISIONAL until
            // the TEV stages are ported: research/SKATE_IT_WORLD.md 5)
            else if(skate_it_world){params.world_exposure=1.f;auto_exposure.enabled=false;std::cout<<"WORLD_EXPOSURE Skate It world: 1 (no auto exposure)\n";}
            else if(skate1_world){
                params.world_exposure=1.f;auto_exposure.enabled=false;
                // ==== skate 1 exposure ==== its own tuning; SKATE3_SKATE1_EXPOSURE=0 (HOST A/B): the fixed 1 of before
                static const bool exposure_off=[]{char* v=nullptr;std::size_t n=0;const bool off=_dupenv_s(&v,&n,"SKATE3_SKATE1_EXPOSURE")==0&&v&&*v=='0';std::free(v);return off;}();
                if(!exposure_off&&!skate1_data_dir.empty())try{
                    if(const auto set=assets::read_skate1_tonemap(skate1_data_dir)){
                        const auto& v=*set;
                        skate2_exposure.on=skate2_exposure.skate1=true;skate2_exposure.defaults=skate2_exposure.from=skate2_exposure.to=v;
                        skate2_exposure.target=v[0];skate2_exposure.min=v[1];skate2_exposure.max=v[2];skate2_exposure.damping=v[3];
                        skate2_exposure.exposure=std::clamp(1.f,v[1],v[2]);params.world_exposure=skate2_exposure.exposure;
                    }
                }catch(const std::exception& e){std::cout<<"SKATE1_EXPOSURE unavailable: "<<e.what()<<'\n';}
                if(skate2_exposure.on)std::cout<<"SKATE1_EXPOSURE on: desired luminance "<<skate2_exposure.target<<" min "<<skate2_exposure.min<<" max "<<skate2_exposure.max
                                               <<" damping "<<skate2_exposure.damping<<" [Skate 1's rendering tone map; HOST scene meter]\n";
                else std::cout<<"WORLD_EXPOSURE Skate 1 world: 1 (no auto exposure)\n";
            }
            std::cout<<"WORLD_EXPOSURE "<<params.world_exposure<<" [fixed authored maximum; reference baseline, not adaptive Xbox verification]\n";
        }
        params.glass_response = options.glass_response;
        params.frustum_cull = options.frustum_cull;
        params.detail_cull = options.detail_cull;
        params.proxy_world = options.proxy_world;
        // HOST mod: the void behind the map (seen through cracks and seams under the sky dome): dark, as map.frag's void below the
        // horizon; it was a flat sky blue placeholder (0.45, 0.6, 0.78) that showed every crack as a bright blue line (user test).
        if (has_map) params.clear_colour = {0.035f, 0.035f, 0.04f};
        if(options.placeholder_world){params.show_map=false;params.show_collision=false;params.show_skater=false;params.show_board=false;params.show_gizmos=false;params.clear_colour={0.f,0.f,0.f};}
        last = fps_start = std::chrono::steady_clock::now();
    }

    // Post-effect set 286 (park worlds, FrameParams::park_postfx; research/park_editor/remaining.md 6.2.4): the frame-independent
    // constants of postfx_visualfxPS and postfx_uberPS on TU3's default path (SetParameters 827F3D20 without ICE / NIS: byte +0x370
    // of Presentation+0x7A90 clear; VisualFX_Animation 827F5450's default store at 0x827F6850; SetUberParams 827F2828), RECOVERED:
    // f_MotionBlur_Intensity = postfx/main BF9461E3A8A4C420 (827F40D4); f_maxCoC = (postfx/main `maxCoC` 368B9887963ED632, 0, 0, 0)
    // (PostFX+0x1F8 at 827F418C, copied to +0x200 by 827F2688); the focal constants = 827F1158(-1000, -500, DOF_planes[2],
    // DOF_planes[3]) (827F493C; DOF_planes = postfx/main F53954F62983A1C0): near (1 / (F2 - F1), F2), far (-1 / (F4 - F3), F3), z / w
    // lanes 0 (w NOT FOUND, unread); the six FxMatrix rows = ApplyFX_NEW 827F13D8 of post_fx/colour_matrix's near / far fields
    // (contrast c, midpoint m, saturation s, add b, modulate k: row i = k_i c Sat_i, w = k_i sum_j Sat_ij (b_j + m (1 - c)), Sat with
    // luma 0.3 / 0.6 / 0.1); f_NISLerp_Mult / Add = (-1 / d, 1 / d) / (f / d, -n / d), d = f - n over its distance_near / far
    // (827F4940); f_bloomColor = (1 + the bloom collection's B967801EE8EFFEB8, 0) (827EF1F0; w = 0 with the ICE default block's
    // +0x338 = 0); f_StencilLerpMod.x = 1 (827F3D84); uber: f_Hom_Params (1, 0, 0, 0) and f_Hom_Vig_Params (1, 1, 1, 1) (827F54D0 /
    // 54D8), f_ScanlineOffset 0 (827F3D54), f_bTint (0, 1, 0, 0) (0x10 cleared at 827F4FFC; y = PostFX+0xD66 = 1), f_OverlayAdd 0
    // (827F5490), f_FinalMult (1, 1, 1, 0) (827F3D5C). Missing data keeps the fast uber.
    template <class Db, class Collection>
    void load_park_postfx(const Db& db, const Collection* bloom) {
        auto& pp = params.park_postfx;
        pp = {};
        zombie_colour.reset();
        hom_colour.reset();
        char fast_uber[4]{};
        if (GetEnvironmentVariableA("SKATE3_FAST_UBER", fast_uber, sizeof fast_uber) && fast_uber[0] && fast_uber[0] != '0') { // HOST A / B: set 21 everywhere
            std::cout << "PARK_POSTFX off: SKATE3_FAST_UBER (comparison)\n";
            return;
        }
        const auto* main = db.find_collection("postfx", "main");
        const auto* matrix = db.find_collection("post_fx", "colour_matrix");
        if (!main || !matrix || !bloom) { std::cout << "PARK_POSTFX off: postfx/main, post_fx/colour_matrix or the bloom collection missing\n"; return; }
        const auto read = [&](const auto* c, std::uint64_t key, std::size_t n) {
            std::array<float, 4> out{};
            const auto f = db.resolve_field(*c, key);
            if (!f || !f->value || f->value->raw.size() < 4 * n) throw std::runtime_error("missing post-fx field");
            const auto& raw = f->value->raw;
            for (std::size_t i = 0; i < n; ++i)
                out[i] = std::bit_cast<float>(std::uint32_t(raw[4 * i]) << 24 | std::uint32_t(raw[4 * i + 1]) << 16 |
                                              std::uint32_t(raw[4 * i + 2]) << 8 | std::uint32_t(raw[4 * i + 3]));
            return out;
        };
        try {
            auto& v = pp.visualfx;
            const auto bc = read(bloom, 0xB967801EE8EFFEB8ull, 3);
            v[0] = {1.f + bc[0], 1.f + bc[1], 1.f + bc[2], 0.f};
            const auto planes = read(main, 0xF53954F62983A1C0ull, 4);
            const float f1 = -1000.f, f2 = -500.f, f3 = planes[2], f4 = planes[3];
            v[1] = {1.f / (f2 - f1), f2, 0.f, 0.f};
            v[2] = {-1.f / (f4 - f3), f3, 0.f, 0.f};
            v[5] = {read(main, 0xBF9461E3A8A4C420ull, 1)[0], 0.f, 0.f, 0.f};
            colour_defaults[0] = {read(matrix, 0x297A6D21445AE451ull, 1)[0], read(matrix, 0xF50A2257B30758CAull, 1)[0], read(matrix, 0xEB1A6826B18E44A3ull, 1)[0],
                                  read(matrix, 0x04394C39632A1F2Dull, 3), read(matrix, 0x5F75DF46F653CE96ull, 3)};
            colour_defaults[1] = {read(matrix, 0xF7B10B6E4ABB612Cull, 1)[0], read(matrix, 0xAB5872D5385F99B2ull, 1)[0], read(matrix, 0xAB72F15930ED87F1ull, 1)[0],
                                  read(matrix, 0x81713A2D07544613ull, 3), read(matrix, 0x671BA9AB8E163C3Bull, 3)};
            // ==== cheat codes ==== the same ten fields of colour_matrix_zombiemode (child of colour_matrix: resolve_field gives the
            // inherited midpoints). Retail: multiply (2, 1.4, 1), saturation 0.5, contrast 1.3 near / 1.5 far, far add -0.4.
            if (const auto* zombie = db.find_collection("post_fx", "colour_matrix_zombiemode")) try {
                zombie_colour = std::array<ColourInputs, 2>{{
                    {read(zombie, 0x297A6D21445AE451ull, 1)[0], read(zombie, 0xF50A2257B30758CAull, 1)[0], read(zombie, 0xEB1A6826B18E44A3ull, 1)[0],
                     read(zombie, 0x04394C39632A1F2Dull, 3), read(zombie, 0x5F75DF46F653CE96ull, 3)},
                    {read(zombie, 0xF7B10B6E4ABB612Cull, 1)[0], read(zombie, 0xAB5872D5385F99B2ull, 1)[0], read(zombie, 0xAB72F15930ED87F1ull, 1)[0],
                     read(zombie, 0x81713A2D07544613ull, 3), read(zombie, 0x671BA9AB8E163C3Bull, 3)}}};
            } catch (const std::exception&) { zombie_colour.reset(); }
            // ==== Hall of Meat ==== (VisualFX_Animation 0x827F5450, RECOVERED: research/ONLINE_HOM_DEATHRACE.md 9). Retail: multiply
            // (1, 1, 1.2), contrast 1, no add. The saturation is not the collection's 0.5 but the slow motion's, which only ever moves
            // off 1 in Air.MegaParkAirBugFix's game-time slow motion: the port has none (PARTY_PLAY.md section 18), so it stays 1.
            const auto* hom = db.find_collection("post_fx", "colour_matrix_hall_of_meat");
            if (const auto* slomo = db.find_collection("post_fx", "hom_slomo_effect"); hom && slomo) try {
                hom_colour = std::array<ColourInputs, 2>{{
                    {read(hom, 0x297A6D21445AE451ull, 1)[0], read(hom, 0xF50A2257B30758CAull, 1)[0], 1.f,
                     read(hom, 0x04394C39632A1F2Dull, 3), read(hom, 0x5F75DF46F653CE96ull, 3)},
                    {read(hom, 0xF7B10B6E4ABB612Cull, 1)[0], read(hom, 0xAB5872D5385F99B2ull, 1)[0], 1.f,
                     read(hom, 0x81713A2D07544613ull, 3), read(hom, 0x671BA9AB8E163C3Bull, 3)}}};
                hom_uber[0] = {1.f, read(slomo, 0xC32276E6BCA1684Cull, 1)[0], read(slomo, 0xF5769EB3FD15A4AFull, 1)[0], read(slomo, 0xF89A4B81C61AC6CBull, 1)[0]};
                const auto edge = read(slomo, 0xCACFCE165EDACE5Bull, 3);
                hom_uber[1] = {edge[0], edge[1], edge[2], read(slomo, 0x455DC39701EFE688ull, 1)[0]};
            } catch (const std::exception&) { hom_colour.reset(); }
            apply_fx(colour_defaults[0].c, colour_defaults[0].m, colour_defaults[0].s, colour_defaults[0].b, colour_defaults[0].k, &v[7]);
            std::array<float, 4> far_rows[3];
            apply_fx(colour_defaults[1].c, colour_defaults[1].m, colour_defaults[1].s, colour_defaults[1].b, colour_defaults[1].k, far_rows);
            v[10] = far_rows[0]; v[11] = far_rows[1]; v[12] = far_rows[2];
            const float dn = read(matrix, 0xE6820C3B7F79CC08ull, 1)[0], df = read(matrix, 0x3D5A3F5FC9F0FDA3ull, 1)[0], d = df - dn;
            v[13] = {-1.f / d, 1.f / d, 0.f, 0.f};
            v[14] = {df / d, -dn / d, 0.f, 0.f};
            v[15] = {read(main, 0x368B9887963ED632ull, 1)[0], 0.f, 0.f, 0.f};
            v[16] = {1.f, 0.f, 0.f, 0.f};
            pp.uber = {{{1.f, 0.f, 0.f, 0.f}, {1.f, 1.f, 1.f, 1.f}, {0.f, 0.f, 0.f, 0.f}, {0.f, 1.f, 0.f, 0.f}, {0.f, 0.f, 0.f, 0.f}, {1.f, 1.f, 1.f, 0.f}}};
        } catch (const std::exception& e) {
            pp = {};
            std::cout << "PARK_POSTFX off: " << e.what() << '\n';
            return;
        }
        pp.loaded = true;
        const auto& v = pp.visualfx;
        std::cout << "PARK_POSTFX set 286 constants: motion blur intensity " << v[5][0] << ", maxCoC " << v[15][0] << ", focal near ("
                  << v[1][0] << ", " << v[1][1] << ") far (" << v[2][0] << ", " << v[2][1] << "), bloomColor (" << v[0][0] << ", " << v[0][1]
                  << ", " << v[0][2] << ", " << v[0][3] << "), NISLerp (" << v[13][0] << ", " << v[13][1] << ") + (" << v[14][0] << ", "
                  << v[14][1] << "), FxMatrix R_A (" << v[7][0] << ", " << v[7][1] << ", " << v[7][2] << ", " << v[7][3] << ") [retail]\n";
    }

    void handle_viewer_keys() {
        Win32Window& w = *window;
        if (w.key_pressed(VK_F3)) {
            if (options.max_frame_rate > 0.f) {
                frame_cap_on = !frame_cap_on;
                pace_deadline = {};
                std::cout << "FRAME_CAP " << (frame_cap_on ? "on " : "off (uncapped)") << (frame_cap_on ? std::to_string(static_cast<int>(options.max_frame_rate)) + " fps" : "") << '\n';
            } else std::cout << "FRAME_CAP none set (start with --max-frame-rate N)\n";
        }
        if (!options.debug_controls) { // the game: F3 above, F1 (console window) and Alt+Enter (Win32Window) are its only keys
            if (w.key_pressed(VK_F1)) toggle_console_window();
            return;
        }
        if (w.key_pressed(VK_ESCAPE)) w.close();
        if (w.key_pressed(VK_F1)) print_controls();
        for (int k = 0; k < 6; ++k)
            if (w.key_pressed('1' + k)) params.colour = static_cast<ColourMode>(k);
        if (w.key_pressed('Z')) params.wire = static_cast<WireMode>((static_cast<int>(params.wire) + 1) % 3);
        if (w.key_pressed('C')) params.show_collision = !params.show_collision;
        if (w.key_pressed('G')) params.show_gizmos = !params.show_gizmos;
        if (w.key_pressed('J')) options.board_shadow = !options.board_shadow;
        if (w.key_pressed('K')) options.dynamic_shadows = !options.dynamic_shadows;
        if (w.key_pressed('X')) params.gizmos_on_top = !params.gizmos_on_top;
        if (w.key_pressed('R')) low_camera = false, follow_id.reset(), view_spawn();
        if (w.key_pressed('B')) low_camera = false, follow_id.reset(), view_overview();
        if (w.key_pressed('O')) params.filter = FilterKind::none;
        if (w.key_pressed('M')) params.show_map = !params.show_map;
        if (w.key_pressed('V')) params.map_view = static_cast<MapView>((static_cast<int>(params.map_view) + 1) % 5);
        if (w.key_pressed(VK_OEM_4)) params.exposure = std::max(0.25f, params.exposure - 0.25f);
        if (w.key_pressed(VK_OEM_6)) params.exposure = std::min(8.f, params.exposure + 0.25f);
        if (w.key_pressed('F')) {
            low_camera = false;
            if (follow_id) follow_id.reset();
            else if (last_follow_id && body(*last_follow_id)) follow_id = last_follow_id;
            else if (snapshot && !snapshot->bodies.empty()) follow_id = snapshot->bodies.front().stable_id;
            if (follow_id) last_follow_id = follow_id;
        }
        if (w.key_pressed('L')) {
            if (low_camera) {
                low_camera = false;
                follow_id = options.board_body_id;
                last_follow_id = follow_id;
                std::cout << "CAMERA STANDARD FOLLOW\n";
            } else if (follow_id) {
                last_follow_id = follow_id;
                follow_id.reset();
                std::cout << "CAMERA FREE (RMB look, WASD/QE move)\n";
            } else {
                low_camera = true;
                follow_id = options.skater_body_id;
                last_follow_id = follow_id;
                std::cout << "CAMERA LOW (Skate 3 low follow)\n";
            }
        }
        if (w.key_pressed('I') && params.picked_triangle != no_pick) {
            const Triangle& t = world->asset().triangles[params.picked_triangle];
            switch (params.colour) {
            case ColourMode::group: params.filter = FilterKind::group, params.filter_value = t.group; break;
            case ColourMode::mesh: params.filter = FilterKind::mesh, params.filter_value = t.mesh; break;
            default: params.filter = FilterKind::surface, params.filter_value = t.surface; break;
            }
            std::cout << "ISOLATE " << filter_names[static_cast<int>(params.filter)] << '=' << params.filter_value << '\n';
        }
        if (w.key_pressed('P')) pending_screenshot = "viewer-capture-" + std::to_string(screenshot_index++) + ".png";
    }

    // Keep gameplay shadow framing independent of standard/free inspection cameras.
    void update_gameplay_camera(float dt) {
        if (host_gameplay_camera) return; // the host owns the camera (set_gameplay_camera): the built-in approximation below is only the fallback
        const auto* target=body(options.skater_body_id);
        if(!target)return;
        // Retail's Low graph uses close bl_chase shots: 1.8 m at a slow
        // pace, opening toward 2.5 m as speed rises. Camera elevation is
        // about 7 degrees at low speed and 5 degrees at pace.
        // Riding direction comes from the deck, not the skater's
        // sideways stance (or a wheel's spinning local frame).
        const BodyTransform* board = body(options.board_body_id);
        const BodyTransform* reference = board ? board : target;
        const Basis basis = quaternion_to_basis(reference->rotation, snapshot->conventions.quaternion_order);
        Vec3 forward{basis[2].x, 0.f, basis[2].z};
        forward = normalize(forward);
        if (length(forward) < 0.001f) forward = gameplay_camera.forward();
        const Vec3 p{reference->position[0], reference->position[1], reference->position[2]};
        const float pace = std::clamp((follow_speed - 1.5f) / 3.f, 0.f, 1.f);
        const float distance = 1.8f + (2.5f - 1.8f) * pace;
        const float elevation = (7.f - 2.f * pace) * 0.01745329252f;
        // Retail's board reference is offset above the deck; the
        // documented Low standing camera height is about 0.59 m.
        const Vec3 aim = p + Vec3{0.f, 0.37f, 0.f};
        const Vec3 desired = aim - forward * distance + Vec3{0.f, distance * std::tan(elevation), 0.f};
        const bool reset_camera = !low_camera_initialized || (target->flags & body_flags::teleported);
        if (reset_camera) {
            low_camera_position = desired;
            low_camera_initialized = true;
        } else {
            const float blend = 1.f - std::exp(-dt * 8.f);
            low_camera_position = low_camera_position + (desired - low_camera_position) * blend;
        }
        gameplay_camera.position = low_camera_position;
        const Vec3 look = normalize(aim - gameplay_camera.position);
        const float wanted_yaw = std::atan2(look.x, look.z);
        const float wanted_pitch = std::asin(std::clamp(look.y, -1.f, 1.f)) + 4.f * 0.01745329252f;
        if (reset_camera) {
            gameplay_camera.yaw = wanted_yaw;
            gameplay_camera.pitch = wanted_pitch;
        } else {
            const float blend = 1.f - std::exp(-dt * 10.f);
            gameplay_camera.yaw = std::remainder(gameplay_camera.yaw + std::remainder(wanted_yaw - gameplay_camera.yaw, 6.28318531f) * blend,
                                        6.28318531f);
            gameplay_camera.pitch += (wanted_pitch - gameplay_camera.pitch) * blend;
        }
    }

    void update_camera(float dt) {
        update_gameplay_camera(dt);
        Win32Window& w = *window;
        const auto [mdx, mdy] = w.consume_mouse_delta();
        if (options.debug_controls && w.look_active()) camera.rotate(-mdx * 0.0035f, -mdy * 0.0035f);
        float wheel = w.consume_wheel();
        // ==== replay studio ==== in the game the wheel and the right-button drag are the host's (mouse_input()), this frame's only
        host_wheel = options.debug_controls ? 0.f : wheel;
        host_look_dx = options.debug_controls ? 0.f : mdx;
        host_look_dy = options.debug_controls ? 0.f : mdy;
        if (!options.debug_controls) wheel = 0.f; // the game: the mouse does not move the camera
        // Follow stays armed while the body is absent (e.g. before the first snapshot);
        // the camera is free until it appears.
        // A host-owned gameplay camera (set_gameplay_camera) is the view whether or not the skater's body exists: the park editor's
        // GodHand camera (GodHand+5728) runs with the skater's body gone, and the view used to stay at the entry frame there.
        if (low_camera && host_gameplay_camera) { camera = gameplay_camera; return; }
        const BodyTransform* target = low_camera ? body(options.skater_body_id) : (follow_id ? body(*follow_id) : nullptr);
        if (target) {
            if (low_camera) { camera=gameplay_camera; return; }
            if (wheel != 0.f) follow_distance = std::clamp(follow_distance * std::pow(0.85f, wheel), 0.5f, 200.f);
            const Vec3 p{target->position[0], target->position[1], target->position[2]};
            camera.position = p - camera.forward() * follow_distance;
            return;
        }
        if (!options.debug_controls) return; // the game: no free camera (WASD / Q / E)
        if (wheel != 0.f) base_speed = std::clamp(base_speed * std::pow(1.25f, wheel), 0.5f, 2000.f);
        const float speed = base_speed * (w.key_down(VK_SHIFT) ? 5.f : 1.f) * (w.key_down(VK_CONTROL) ? 0.2f : 1.f);
        Vec3 move{};
        if (w.key_down('W')) move.z += 1.f;
        if (w.key_down('S')) move.z -= 1.f;
        if (w.key_down('D')) move.x += 1.f;
        if (w.key_down('A')) move.x -= 1.f;
        if (w.key_down('E')) move.y += 1.f;
        if (w.key_down('Q')) move.y -= 1.f;
        camera.move_local(move * (speed * dt));
    }

    void handle_pick(const Extent& internal) {
        auto click = window->consume_click();
        if(options.pick_test&&presented>=20&&presented<110&&(presented-20)%10==0){
            const auto cell=(presented-20)/10;
            click=Click{static_cast<int>((2*(cell%3)+1)*window->width()/6),static_cast<int>((2*(cell/3)+1)*window->height()/6)};
            std::cout<<"PICK_TEST cell="<<cell<<" click="<<click->x<<','<<click->y<<'\n';
        }
        if (!click || !internal.width || !internal.height) return;
        const auto px = output_to_internal(static_cast<float>(click->x), static_cast<float>(click->y),
                                           renderer->presented_rect(), internal);
        if (!px) return;
        const Ray ray = pixel_ray(camera, px->first, px->second, static_cast<float>(internal.width),
                                  static_cast<float>(internal.height));
        pick = world->debug_raycast(ray.origin, ray.direction, 10000.f, false); // inspection query only
        if (pick) {
            const CollisionAsset& a = world->asset();
            const Triangle& t = a.triangles[pick->triangle];
            params.picked_triangle = pick->triangle;
            std::printf("PICK tri=%u point=%.4f,%.4f,%.4f dist=%.3f surface=%u%s group=%u mesh=%u(%s) "
                        "cluster=%u unit=%u one_sided=%d edges=%s%02x,%02x,%02x\n",
                        pick->triangle, pick->point.x, pick->point.y, pick->point.z, pick->distance, t.surface,
                        t.has_surface ? "" : "(none)", t.group, t.mesh, collision_mesh_label(a,t.mesh), t.cluster, t.unit,
                        t.one_sided ? 1 : 0, t.has_edges ? "" : "(none)", t.edges[0], t.edges[1], t.edges[2]);
        } else {
            params.picked_triangle = no_pick;
            std::cout << "PICK miss\n";
        }
    }

    void resize_test_step() {
        const std::uint64_t step = presented / 15;
        if (step <= static_cast<std::uint64_t>(resize_step)) return;
        resize_step = static_cast<int>(step);
        switch (resize_step) {
        case 1: window->set_client_size(640, 360); break;
        case 2: window->set_client_size(1920, 1080); break;
        case 3: window->minimize(); Sleep(300); window->restore(); break;
        case 4: window->set_client_size(options.width, options.height); break;
        default:
            std::cout << "RESIZE_TEST ok recreations=" << renderer->swapchain_recreations() << " final=" << renderer->width()
                      << 'x' << renderer->height() << '\n';
            window->close();
        }
    }

    // --max-frame-rate: hold frame starts 1 / N s apart. Sleep / sleep_until round up to the 15.6 ms system tick, so a
    // high-resolution waitable timer sleeps to 1 ms before the deadline and the rest spins. A frame that ran more than one
    // period late restarts the schedule instead of bursting frames to catch up.
    void pace_frame() {
        using clock = std::chrono::steady_clock;
        const auto period = std::chrono::duration_cast<clock::duration>(std::chrono::duration<double>(1.0 / options.max_frame_rate));
        const auto now = clock::now();
        if (pace_deadline == clock::time_point{} || now > pace_deadline + period) pace_deadline = now;
        else if (now < pace_deadline) {
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
            static const HANDLE timer = [] {
                HANDLE h = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
                return h ? h : CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS); // before Windows 10 1803: coarse
            }();
            const auto coarse = pace_deadline - std::chrono::milliseconds(1);
            if (timer && now < coarse) {
                LARGE_INTEGER due{};
                due.QuadPart = -static_cast<LONGLONG>(std::chrono::duration_cast<std::chrono::nanoseconds>(coarse - now).count() / 100);
                if (SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(timer, INFINITE);
            }
            while (clock::now() < pace_deadline) YieldProcessor();
        }
        pace_deadline += period;
    }

    // ==== gpu load ==== HOST (user 2026-11-29: "i want to be able to run it at unlimited frame cap and still be able to use the
    // rest of my pc ... cap out how much of my gpu it can use"): gpu_limit = P (percent, set_gpu_limit) holds frame starts at
    // least the last frame's GPU time x 100 / P apart, so the GPU is busy at most about P% of the time and idle for the rest;
    // the frame rate is otherwise uncapped. 0 or 100 = off. Waits like pace_frame (high-resolution timer, a short spin).
    float gpu_limit = 0.f;
    void limit_gpu() {
        if (gpu_limit <= 0.f || gpu_limit >= 100.f || !renderer) return;
        const double gpu_ms = renderer->last_frame_gpu_ms();
        if (gpu_ms <= 0.0) return;
        using clock = std::chrono::steady_clock;
        const auto deadline = last + std::chrono::duration_cast<clock::duration>(std::chrono::duration<double, std::milli>(std::min(gpu_ms * 100.0 / gpu_limit, 250.0)));
        const auto now = clock::now();
        if (now >= deadline) return;
        static const HANDLE timer = [] {
            HANDLE h = CreateWaitableTimerExW(nullptr, nullptr, 0x00000002 /* CREATE_WAITABLE_TIMER_HIGH_RESOLUTION */, TIMER_ALL_ACCESS);
            return h ? h : CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);
        }();
        const auto coarse = deadline - std::chrono::microseconds(500);
        if (timer && now < coarse) {
            LARGE_INTEGER due{};
            due.QuadPart = -static_cast<LONGLONG>(std::chrono::duration_cast<std::chrono::nanoseconds>(coarse - now).count() / 100);
            if (SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(timer, INFINITE);
        }
        while (clock::now() < deadline) YieldProcessor();
    }

    bool frame() {
        if (!open) return false;
        join_render(); // ==== render thread ==== the previous frame's draw is done before anything it reads changes
        if (!window->pump()) return finish();
        // Hidden verification should not run an uncapped GPU workload while
        // the user is using the desktop. Interactive presentation is unchanged.
        // SKATE3_HIDDEN_UNCAPPED=1 lifts the cap for frame-rate measurements.
        static const bool hidden_uncapped = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_HIDDEN_UNCAPPED") == 0 && v && *v && *v != '0'; std::free(v); return on; }();
        if(offline_frame_seconds>0.0){} // ==== demo render ==== as fast as this PC draws: a frame is its length in the video, not its drawing time
        else if(options.hidden&&!hidden_uncapped)std::this_thread::sleep_until(last+std::chrono::milliseconds(33));
        else if(frame_cap_on&&options.max_frame_rate>0.f)pace_frame();
        if(offline_frame_seconds<=0.0&&!(options.hidden&&!hidden_uncapped))limit_gpu(); // ==== gpu load ====
        const auto now = std::chrono::steady_clock::now();
        const float dt = offline_frame_seconds > 0.0 ? static_cast<float>(offline_frame_seconds) : std::min(std::chrono::duration<float>(now - last).count(), 0.1f);
        last = now;
        if(!options.placeholder_world){if(!text_input)handle_viewer_keys();update_camera(dt);}
        else if(options.debug_controls&&window->key_pressed(VK_ESCAPE))window->close();
        static const bool trace_camera = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_CAMERA_TRACE") == 0 && v; std::free(v); return on; }();
        if (trace_camera) std::cout << "RENDERCAM " << camera.position.x << ' ' << camera.position.y << ' ' << camera.position.z << " yaw " << camera.yaw << " pitch " << camera.pitch << " fov " << camera.fov_y << " low " << low_camera << " target " << (low_camera ? (body(options.skater_body_id) != nullptr) : -1) << " hostcam " << host_gameplay_camera << " gp " << gameplay_camera.position.x << ' ' << gameplay_camera.yaw << std::endl;
        const Extent internal = renderer->render_extent();
        assets::set_apt_screen(internal); // widescreen: the next UI frame the host builds lays out on this image
        if(!options.placeholder_world&&options.debug_controls)handle_pick(internal);
        if (window->consume_resized()) renderer->resize(window->width(), window->height());
        if (options.resize_test) resize_test_step();

        if (window->minimized() || window->width() == 0 || window->height() == 0 || !internal.width || !internal.height) {
            debug.clear();
            Sleep(16);
            return true;
        }
        bodies_draw.clear();
        if (snapshot && body_debug_visible)
            for (const auto& b : snapshot->bodies) {
                const auto it = shapes.find(b.stable_id);
                draw_body(bodies_draw, b, it != shapes.end() ? it->second : BodyShape{}, snapshot->conventions.quaternion_order);
            }
        // Merge host debug geometry and bodies into one list per depth mode.
        std::vector<LineVertex> tested;
        if (body_debug_visible) tested.assign(debug.tested().begin(), debug.tested().end());
        tested.insert(tested.end(), bodies_draw.tested().begin(), bodies_draw.tested().end());
        std::vector<LineVertex> on_top;
        if (body_debug_visible) on_top.assign(debug.on_top().begin(), debug.on_top().end());
        on_top.insert(on_top.end(), bodies_draw.on_top().begin(), bodies_draw.on_top().end());
        params.debug_tested = tested;
        params.ui = {ui_vertices, ui_batches};
        params.window.on = window_game_area.has_value(); // ==== TAS tools ====
        if (window_game_area) params.window.game = *window_game_area;
        params.window.clear = window_clear;
        params.window.ui = {window_ui_vertices, window_ui_batches};
        params.aux.clear = aux_clear;
        params.aux.ui = {aux_ui_vertices, aux_ui_batches};
        if (particle_batches.empty() && card_batches.empty()) {
            params.ribbons = ribbon_vertices;
            params.ribbon_batches = ribbon_batches;
        } else { // the particles first (TU3 0x82799418 before 827AFC80), then the ribbons with their vertex offsets moved, then the
                 // Christmas bulb cards (HOST)
            merged_ribbon_vertices.assign(particle_vertices.begin(), particle_vertices.end());
            merged_ribbon_vertices.insert(merged_ribbon_vertices.end(), ribbon_vertices.begin(), ribbon_vertices.end());
            merged_ribbon_vertices.insert(merged_ribbon_vertices.end(), card_vertices.begin(), card_vertices.end());
            merged_ribbon_batches.assign(particle_batches.begin(), particle_batches.end());
            const auto base = static_cast<std::uint32_t>(particle_vertices.size());
            for (RibbonBatch b : ribbon_batches) { // every batch indexes params.ribbons (the spline_defaultVS ones too)
                b.first_vertex += base;
                merged_ribbon_batches.push_back(b);
            }
            const auto card_base = base + static_cast<std::uint32_t>(ribbon_vertices.size());
            for (RibbonBatch b : card_batches) {
                b.first_vertex += card_base;
                merged_ribbon_batches.push_back(b);
            }
            params.ribbons = merged_ribbon_vertices;
            params.ribbon_batches = merged_ribbon_batches;
        }
        params.park_gizmo = park_gizmo;
        pose_hom_bones(); // ==== Hall of Meat ====
        params.bones = hom_bone_vertices;
        params.bone_indices = hom_bone_indices;
        params.bone_texture = hom_skeleton_texture;
        params.ribbon_splines = ribbon_splines;
        params.neon_paths = neon_paths;
        params.park_labels = park_labels;
        params.screen_blur = screen_blur;
        params.debug_on_top = on_top;
        params.view_projection = camera.view_projection(static_cast<float>(internal.width) / static_cast<float>(internal.height));
        params.camera_position = camera.position;
        if (blend_recorder) blend_recorder->drawn(camera); // ==== blend export ====
        params.skate2_environment = false;
        if (skate2_grade && skate2_environment_on) { // ==== skate 2 world ==== _PrepareWorldPainterData's eFog / eSky keys, UpdateWorldPainterAttribs
            const auto fog_key = skate2_grade->layer_key(assets::Skate2Layer::fog, camera.position.x, camera.position.z);
            const auto sky_key = skate2_grade->layer_key(assets::Skate2Layer::sky, camera.position.x, camera.position.z);
            const auto e = skate2_environment_blend.update(*skate2_grade, fog_key, sky_key, dt);
            params.skate2_environment = true;
            static const bool skate2_tone = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_SKATE2_TONE") == 0 && v && *v == '1'; std::free(v); return on; }();
            params.skate2_tone = skate2_tone; // diagnostic A/B (FrameParams::skate2_tone)
            params.skate2_fog_k1 = e.fog_k1;
            params.skate2_fog_colour = e.fog_colour;
            params.skate2_sky = e.sky;
            if (skate2_environment_blend.fog_key() != skate2_fog_logged || skate2_environment_blend.sky_key() != skate2_sky_logged) {
                skate2_fog_logged = skate2_environment_blend.fog_key();
                skate2_sky_logged = skate2_environment_blend.sky_key();
                std::cout << "SKATE2_ENV fog " << (fog_key ? skate2_grade->name(fog_key) : std::string("none (default)")) << ", sky "
                          << (sky_key ? skate2_grade->name(sky_key) : std::string("none (default)")) << " at " << camera.position.x << ','
                          << camera.position.z;
                if (const auto f = skate2_grade->fogs().find(fog_key); f != skate2_grade->fogs().end())
                    std::cout << " | fog colour " << f->second.colour[0] << ',' << f->second.colour[1] << ',' << f->second.colour[2] << " near "
                              << f->second.start << " far " << f->second.end << " max " << f->second.strength << " power " << f->second.power;
                if (const auto s = skate2_grade->skies().find(sky_key); s != skate2_grade->skies().end())
                    std::cout << " | sky " << s->second[0][0] << ',' << s->second[0][1] << ',' << s->second[0][2] << ',' << s->second[0][3] << " / "
                              << s->second[1][0] << ',' << s->second[1][1] << ',' << s->second[1][2] << ',' << s->second[1][3];
                std::cout << '\n';
            }
        }
        if (skate2_grade && skate2_cube_on) { // ==== skate 2 world ==== _PrepareWorldPainterData: eColorCube at the camera's (x, z), then UpdateColourCube
            const auto key = skate2_grade->key_at(camera.position.x, camera.position.z);
            if (auto texels = skate2_cube_blend.update(*skate2_grade, key, dt)) params.colour_lut_update = std::move(texels);
            if (skate2_cube_blend.target() != skate2_cube_logged) {
                skate2_cube_logged = skate2_cube_blend.target();
                std::cout << "SKATE2_GRADE cube " << skate2_grade->name(skate2_cube_logged) << " at " << camera.position.x << ',' << camera.position.z
                          << " (painted " << (key ? skate2_grade->name(key) : std::string("none")) << ")\n";
            }
        }
        params.world_sun = {};
        if (skate2_sun) { // ==== skate 2 world ==== UpdateRenderParams: g_vLightDir from the sun map at the local skater's hips, else the camera
            Vec3 at = camera.position;
            if (const BodyTransform* b = body(options.skater_body_id)) at = {b->position[0], b->position[1], b->position[2]};
            const auto s = skate2_sun->at(at.x, at.y, at.z);
            skate2_sun_now = Vec3{s[0], s[1], s[2]};
            params.world_sun = *skate2_sun_now;
            const Vec3& was = skate2_sun_logged;
            if (was.x * s[0] + was.y * s[1] + was.z * s[2] < 0.9994f) { // the first frame, then a turn of 2 degrees
                skate2_sun_logged = *skate2_sun_now;
                std::cout << "SKATE2_SUN toward " << s[0] << ',' << s[1] << ',' << s[2] << " at " << at.x << ',' << at.y << ',' << at.z << '\n';
            }
        } else if (skate1_sun) params.world_sun = *skate1_sun; // ==== skate 1 lighting ==== map.frag host_sun (w = 1), as Skate 2's
        { // ==== proxy world ==== the Pres cell residency follows the stream focus (TU3: the local skater, Pres_LocalPlayerStreamerController)
            const auto f = stream_focus_point();
            params.has_stream_focus = true;
            params.stream_focus = {f[0], f[1], f[2]};
            params.resident_cells = {};
            const bool stable_presentation = map_residency.active() && options.proxy_world &&
                                             render::host_lighting().scene_refinements;
            if (skate1_lod.active() && map_residency.active()) { // ==== skate 1 lods ==== BAM.xml's tile of the stream focus
                if (skate1_lod.update(params.stream_focus.x, params.stream_focus.z) && skate1_lod.switches <= 64) {
                    const auto& centre = skate1_lod.lods->cells[static_cast<std::size_t>(skate1_lod.lods->tiles[static_cast<std::size_t>(std::max(skate1_lod.tile, 0))].centre)];
                    std::size_t high = 0, low = 0, proxy = 0;
                    for (std::size_t c = 0; c < skate1_lod.resident.size(); ++c)
                        if (skate1_lod.resident[c]) (c >= skate1_lod.lods->cells.size() ? proxy : skate1_lod.lods->cells[c].high ? high : low) += 1;
                    std::cout << "SKATE1_LOD tile " << centre.name << ": " << high << " cells high, " << low << " low, " << proxy << " proxy\n";
                }
                params.resident_cells = skate1_lod.resident;
            } else if (map_residency.active() && options.proxy_world && replay_stream_focus) {
                // Keep both the camera and skater covered. With refinements,
                // follow their positions rather than jumping whole grid cells.
                render::residency_wanted_cells(map_residency, params.stream_focus, map_residency.reach,
                                               replay_resident_cells, (*replay_stream_focus)[1], stable_presentation);
                params.resident_cells = replay_resident_cells;
            } else if (map_residency.active() && options.proxy_world) {
                const bool was_pending = cell_pump.pending > 0 || cell_pump.requests > 0;
                render::pump_cells(map_residency, params.stream_focus, cell_pump, stable_presentation);
                params.resident_cells = cell_pump.pres;
                if (cell_pump.requests || cell_pump.pending) ++cell_pump_updates;
                if (was_pending && !cell_pump.requests && !cell_pump.pending) { // a cell crossing has finished streaming
                    const auto fc = render::residency_focus_cell(map_residency, params.stream_focus);
                    std::cout << "PROXY_STREAM settled after " << cell_pump_updates << " updates (one request each), focus cell " << fc.x << ',' << fc.z << '\n';
                    cell_pump_updates = 0;
                }
                if (cell_pump.teleported) cell_pump_updates = 0;
            }
        }
        // SetParameters_MotionBlur's previous camera (research/park_editor/remaining.md 6.2.5): the host's camera one tick earlier, when
        // this frame draws the host's gameplay camera; otherwise the renderer keeps the previous drawn frame (HOST).
        params.has_motion_previous = false;
        // HOST A / B switch: SKATE3_MOTION_FRAME_PREVIOUS=1 keeps the previous drawn frame (the round-11 behaviour).
        static const bool frame_previous = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_MOTION_FRAME_PREVIOUS") == 0 && v && *v == '1'; std::free(v); return on; }();
        if (!frame_previous && gameplay_camera_previous && low_camera && camera.position.x == gameplay_camera.position.x &&
            camera.position.y == gameplay_camera.position.y && camera.position.z == gameplay_camera.position.z &&
            camera.yaw == gameplay_camera.yaw && camera.pitch == gameplay_camera.pitch && camera.roll == gameplay_camera.roll) {
            // 827F3418: Z = E2 Pj^-1 C P^-1 Pj E1 has one projection Pj (ViewCamera.mP, this frame's) around the two camera-to-world
            // matrices, so the previous view takes this frame's projection.
            FreeFlyCamera previous = *gameplay_camera_previous;
            previous.fov_y = camera.fov_y;
            previous.near_plane = camera.near_plane;
            params.has_motion_previous = true;
            params.motion_previous_view_projection =
                previous.view_projection(static_cast<float>(internal.width) / static_cast<float>(internal.height));
        }
        { // HOST diagnostic: SKATE3_MOTION_TRACE=<n> logs every n-th frame's camera motion against the blur's previous camera and
          // against the previous drawn frame (the round-11 source).
            static const int every = [] { char* v = nullptr; std::size_t n = 0; int k = 0; if (_dupenv_s(&v, &n, "SKATE3_MOTION_TRACE") == 0 && v) k = std::atoi(v); std::free(v); return k; }();
            static FreeFlyCamera drawn_previous = camera;
            if (every > 0 && presented % static_cast<std::uint64_t>(every) == 0) {
                const auto d = [](const FreeFlyCamera& a, const FreeFlyCamera& b) {
                    return std::array<float, 2>{length(a.position - b.position), std::abs(std::remainder(a.yaw - b.yaw, 6.28318531f))};
                };
                const auto f = d(camera, drawn_previous);
                std::cout << "MOTION frame " << presented << " dt " << dt << " tick_previous "
                          << (params.has_motion_previous ? "yes" : "no");
                if (gameplay_camera_previous) { const auto t = d(camera, *gameplay_camera_previous); std::cout << " dpos " << t[0] << " dyaw " << t[1]; }
                std::cout << " | drawn_previous dpos " << f[0] << " dyaw " << f[1] << '\n';
            }
            drawn_previous = camera;
        }
        { // ==== g_fAnimationTime ==== Sk8::WorldPresentation::Update 0x82791628 (RECOVERED from its listing, research/UV_SCROLL_TICKER.md):
          // dT = render::world_presentation_step (the 15-frame cut, |((fraction - mPrevDelta) + d) / 60|); then g_fAnimationTime.x += dT
          // (vaddfp), .y = a world collection field (0xA5EBB314832D0BBB; no port program reads .y), mPrevFrame / mPrevDelta = this pair.
          // The same dT steps the PCA water (cPCAWaterAnimationData::Update 0x82791824). The frame pair is the presentation's data-system
          // time (Presentation+0x70, IDataSysClient; INFERRED: its time controller's 60 Hz sim frame + fraction). HOST: a host that never
          // sets a clock (the other viewers) keeps the old real-time step; once set, a frame without a new pair steps 0 (the world
          // presentation not updated). HOST: the first pair only sets the baseline (TU3's constructor value for mPrevFrame was not read).
          float step=0.f;
          cloth_step=0.f;
          if(presentation_clock){
              const float frame_f=render::presentation_frame_float(presentation_clock->first);
              if(presentation_clock_seen)step=render::world_presentation_step(frame_f,presentation_clock->second,clock_previous_frame,clock_previous_fraction);
              // ==== cloth / hair ==== 0x82782C48 (normal play): dt = |((frame - prev frame) + (fraction - prev fraction)) * 1/60|.
              if(presentation_clock_seen)cloth_step=std::fabs(((frame_f-clock_previous_frame)+(presentation_clock->second-clock_previous_fraction))*std::bit_cast<float>(0x3C888889u));
              presentation_clock_seen=true;clock_previous_frame=frame_f;clock_previous_fraction=presentation_clock->second;
              presentation_clock.reset();
          }else if(!presentation_clock_seen)step=dt,cloth_step=dt; // HOST: no host clock, the real frame time
          // ==== cloth / hair ==== the character-creator set (Create-A-Skater, the Free Play picker, Call Skater) and the trick guide
          // stage show a preview while the sim stands still: TU3's CACPresEntity steps its cloth by the frame's own time (0x82782C48
          // mode 3: the dt its caller passes, not the sim clock), so the set's cloth follows the preview's animation.
          if(options.live_character||options.shadow_location=="trick_guide")cloth_step=dt;
          water_time+=step;water_frame_time+=step;
          static const bool trace_clock=[]{char* v=nullptr;std::size_t n=0;const bool on=_dupenv_s(&v,&n,"SKATE3_ANIM_TIME_TRACE")==0&&v&&*v&&*v!='0';std::free(v);return on;}();
          if(trace_clock)std::cout<<"ANIM_TIME frame "<<presented<<" clock "<<clock_previous_frame<<'+'<<clock_previous_fraction<<" step "<<step<<" g_fAnimationTime "<<water_time<<'\n';
        }
        if(water_frame_time>1.f/30.f){water_frame_time-=1.f/30.f;++water_frame;}
        // g_fAnimationTime: x the accumulated time (water, the UV scroll, the tree sway); y the rendering / tree field 0xA5EBB314832D0BBB
        // (0x82791628 copies it every frame; treeanimate_defaultVS scales the noise uv's sway by it; research/TREE_ANIMATION.md); z / w
        // untouched by 0x82791628 and read by no port program, 0 here.
        params.water_time={water_time,world_lighting?world_lighting->animation_time_y:0.f,0.f,0.f};
        params.cas_graphics=cas_graphics;
        params.park_items=park_items;
        params.park_items.skatepark=world_skatepark; // RenderMan+0x34786: only 8279EBA0 writes it, from the world load (not the editor)
        if(world_lighting){const auto& l=*world_lighting;
            if(l.has_water)params.water_pca=l.water_frames[water_frame%30];const auto v=camera.forward();
            const float d=std::fma(l.direction[2],v.z,std::fma(l.direction[1],v.y,l.direction[0]*v.x));
            params.view_light={std::fma(d,l.response[1],l.response[0]),l.view_y,l.view_z,0}; // RECOVERED order, 828012D0 (was y/z swapped)
        }
        params.show_skater = has_skater;
        if (has_skater) {
            if (const BodyTransform* actor = body(options.skater_body_id))
                params.skater_view_projection = skater_view_projection(
                    params.view_projection, *actor, snapshot->conventions.quaternion_order, options.skater_scale);
            else params.show_skater = false;
        }
        params.show_board = has_board;
        if (player_hidden) params.show_skater = params.show_board = false;
        if (has_board) {
            if (const BodyTransform* board = body(options.board_body_id))
                params.board_view_projection = skater_view_projection(
                    params.view_projection, *board, snapshot->conventions.quaternion_order, options.skater_scale);
            else params.show_board = false;
        }
        params.board_vertices = {};
        params.board_vertex_changes = {};
        params.board_vertex_changes_known = false;
        params.actor_instances = {};
        params.board_stream_includes_actor = false;
        params.shadows.enabled = false;
        params.host_skater_bounds = {};
        params.host_studio_target = {};
        params.dof_focus = {};
        params.deck_occlusion.enabled = false;
        if (rigid_board) {
            std::array<Mat4, 7> poses;
            bool complete = true;
            // Build world matrices from value-copy snapshots only. Inverse rest
            // frames are supplied by the host's constructor-derived profile.
            const Mat4 identity{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
            for (std::size_t i = 0; i < poses.size(); ++i) {
                const auto* part = body(options.board_part_body_ids[i]);
                if (!part) { complete = false; break; }
                poses[i] = skater_view_projection(identity, *part, snapshot->conventions.quaternion_order, 1.f);
            }
            params.show_board = complete;
            if (complete) {
                if (rigid_board->board_rig) {
                    if (board_wobble_tilt != 0.f || board_wobble_squish != 0.f) {
                        // wobble.rs apply: deck x R_z(tilt), then along the rolled Y by the squish.
                        auto& deck = poses[6];
                        const float wobble_cos = std::cos(board_wobble_tilt), wobble_sin = std::sin(board_wobble_tilt);
                        const Mat4 roll{wobble_cos,wobble_sin,0,0, -wobble_sin,wobble_cos,0,0, 0,0,1,0, 0,0,0,1};
                        deck = multiply(deck, roll);
                        for (unsigned r = 0; r < 3; ++r) deck[12 + r] += deck[4 + r] * board_wobble_squish;
                    }
                    poses = board_skin_poses(*rigid_board->board_rig, poses, options.board_truck_frames,
                                            options.board_truck_rest_height, board_steering,
                                            board_wobble_tilt, board_wobble_squish, board_at_rest);
                }
                else for(std::size_t i=0;i<7;++i) poses[i]=multiply(poses[i],options.board_inverse_rest[i]);
                // ==== cheat codes ==== hoverboards (mcfly): TU3's pose pass 0x8278E270 sets the local scale of Truck_Front and
                // Truck_Back to (0, 0, 0, 1), and the wheels below them in the skater presentation hierarchy go with them. The port's
                // board is seven independent rigid bodies (0..3 wheels, 4 / 5 trucks, 6 deck), so the six non-deck bodies get the zero
                // scale about their own pose origin; the deck and the physics are untouched.
                // ==== plugins ==== the player hidden (set_player_hidden: a plugin mod has him, First Person Bhop): his whole board at zero
                // scale, the deck too (the stream also carries the people and props, which stay)
                if (board_trucks_hidden || player_hidden)
                    for (std::size_t i = 0; i < (player_hidden ? 7u : 6u); ++i)
                        for (unsigned c = 0; c < 3; ++c) for (unsigned r = 0; r < 3; ++r) poses[i][c * 4 + r] = 0.f;
                // posed_board: [board | character | extra actors in instance order]. The board and the character are skinned into it every
                // frame; an extra actor keeps its slice until its poses change (`dirty`). Skinning writes in place (no per-frame vectors),
                // and the renderer is told which ranges changed (board_changes) so it copies only those into its frame buffers
                // (research/PERFORMANCE.md). The vertices are bit-identical to the old copy-out skinning.
                const auto skin_start = std::chrono::steady_clock::now();
                const std::size_t board_size = rigid_board->vertices.size();
                const bool body_posed = character && character_poses.size() == character->skin->joint_names.size();
                const std::size_t body_size = character ? character->vertices.size() : 0;
                const std::size_t head = board_size + body_size;
                actor_offsets.resize(extra_actors.size());
                std::size_t total = head;
                for (std::size_t a = 0; a < extra_actors.size(); ++a) { actor_offsets[a] = total; total += extra_actors[a].model->vertices.size(); }
                bool all_changed = false;
                if (posed_board.size() != total || player_vertex_end != head) {
                    posed_board.resize(total);
                    for (auto& actor : extra_actors) actor.dirty = true;
                    all_changed = true;
                }
                { // the board and the posed character in fixed vertex chunks on the pool (independent vertices: the same words as one pass)
                    struct Chunk { bool body; std::size_t first, count; };
                    std::array<Chunk, 64> chunks{};
                    std::size_t n = 0;
                    const auto split = [&](bool body, std::size_t size) {
                        const std::size_t parts = std::clamp<std::size_t>(size / 1024, 1, 16);
                        for (std::size_t k = 0; k < parts && n < chunks.size(); ++k) chunks[n++] = {body, size * k / parts, size * (k + 1) / parts - size * k / parts};
                    };
                    split(false, board_size);
                    if (body_posed) split(true, body_size);
                    const std::span board(posed_board.data(), board_size);
                    const std::span body(posed_board.data() + board_size, body_size);
                    std::array<std::exception_ptr, 64> failed{};
                    std::for_each(std::execution::par, chunks.begin(), chunks.begin() + static_cast<std::ptrdiff_t>(n), [&](const Chunk& c) {
                        try {
                            if (c.body) skin_character_vertices_range(*character, character_poses, body, c.first, c.count, character_hand_curl);
                            else skin_rigid_vertices_range(*rigid_board, poses, board, c.first, c.count);
                        } catch (...) { failed[static_cast<std::size_t>(&c - chunks.data())] = std::current_exception(); }
                    });
                    for (std::size_t k = 0; k < n; ++k) if (failed[k]) std::rethrow_exception(failed[k]);
                }
                if (character) {
                    const std::span body(posed_board.data() + board_size, body_size);
                    if (body_posed) {
                        // (diagnostic, user 2026-12-13: "this keeps happening ... can happen with legs and everything": a limb drawn as long
                        // spikes) the posed skater's size before and after the cloth; logged when it goes past 4 m (SKATE3_SKIN_STRETCH_M) and when it comes back
                        const auto measure = [&](const std::array<float, 3>* centre, std::size_t* far_vertex) {
                            constexpr float big = (std::numeric_limits<float>::max)();
                            std::array<float, 3> lo{big, big, big}, hi{-big, -big, -big};
                            float widest = -1.f;
                            for (std::size_t i = 0; i < body.size(); ++i) {
                                const auto& p = body[i].position;
                                for (int k = 0; k < 3; ++k) { lo[k] = std::min(lo[k], p[k]); hi[k] = std::max(hi[k], p[k]); }
                                if (centre) {
                                    const float dx = p[0] - (*centre)[0], dy = p[1] - (*centre)[1], dz = p[2] - (*centre)[2], d = dx * dx + dy * dy + dz * dz;
                                    if (!(d <= widest)) { widest = d; *far_vertex = i; }
                                }
                            }
                            return std::pair{std::array<float, 3>{(lo[0] + hi[0]) * .5f, (lo[1] + hi[1]) * .5f, (lo[2] + hi[2]) * .5f},
                                             std::hypot(hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2])};
                        };
                        const auto [centre, skinned] = measure(nullptr, nullptr);
                        apply_character_cloth(body);
                        std::size_t far_vertex = 0;
                        const float clothed = measure(&centre, &far_vertex).second;
                        static bool stretched = false;
                        static const float limit = [] { char* v = nullptr; std::size_t n = 0; float m = 4.f; if (_dupenv_s(&v, &n, "SKATE3_SKIN_STRETCH_M") == 0 && v) m = static_cast<float>(std::atof(v)); std::free(v); return m > 0.f ? m : 4.f; }(); // (checks: a small limit fires at once)
                        if (const bool over = !(skinned <= limit && clothed <= limit); over != stretched) {
                            stretched = over;
                            const auto& v = body[far_vertex];
                            std::cout << "SKIN_STRETCH frame " << presented << (over ? ": STRETCHED" : ": back to normal") << ", the skater spans " << skinned
                                      << " m skinned, " << clothed << " m after the cloth; farthest vertex " << far_vertex << " material " << v.material << " at ("
                                      << v.position[0] << ' ' << v.position[1] << ' ' << v.position[2] << "), centre (" << centre[0] << ' ' << centre[1] << ' ' << centre[2] << ")\n";
                        }
                        { // (the same diagnostic) a bone drawn longer than it is: each joint's distance from its parent against the bind's
                            const auto& sk = *character->skin;
                            static std::vector<std::array<float, 3>> bind_at;
                            static const void* bind_for = nullptr;
                            if (bind_for != &sk || bind_at.size() != sk.inverse_bind.size()) { // where the bind puts each joint: inverse_bind x p = 0
                                bind_for = &sk;
                                bind_at.assign(sk.inverse_bind.size(), {});
                                for (std::size_t j = 0; j < sk.inverse_bind.size(); ++j) {
                                    const auto& m = sk.inverse_bind[j];
                                    const float a = m[0], b = m[4], c = m[8], d = m[1], e = m[5], f = m[9], g = m[2], h = m[6], i = m[10];
                                    const float det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
                                    if (!(std::abs(det) > 1e-12f)) continue;
                                    const float t0 = -m[12], t1 = -m[13], t2 = -m[14];
                                    bind_at[j] = {(t0 * (e * i - f * h) - b * (t1 * i - f * t2) + c * (t1 * h - e * t2)) / det,
                                                  (a * (t1 * i - f * t2) - t0 * (d * i - f * g) + c * (d * t2 - t1 * g)) / det,
                                                  (a * (e * t2 - t1 * h) - b * (d * t2 - t1 * g) + t0 * (d * h - e * g)) / det};
                                }
                            }
                            const auto joint_at = [&](std::size_t j) {
                                const auto& m = character_poses[j];
                                const auto& p = bind_at[j];
                                return std::array<float, 3>{m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12], m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13],
                                                            m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14]};
                            };
                            float worst = 0.f, worst_now = 0.f, worst_bind = 0.f;
                            std::size_t at = 0;
                            for (std::size_t j = 0; j < sk.joint_parents.size() && j < character_poses.size() && j < bind_at.size(); ++j) {
                                const auto p = sk.joint_parents[j];
                                if (p < 0 || static_cast<std::size_t>(p) >= character_poses.size()) continue;
                                const auto a = joint_at(j), b = joint_at(static_cast<std::size_t>(p));
                                const auto& ba = bind_at[j];
                                const auto& bb = bind_at[static_cast<std::size_t>(p)];
                                const float length = std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]), bound = std::hypot(ba[0] - bb[0], ba[1] - bb[1], ba[2] - bb[2]);
                                const float over = length - (bound * 1.5f + .15f); // (a bone this much longer than its bind is torn, not posed)
                                if (!(over <= worst)) { worst = std::isfinite(over) ? over : 1e9f; worst_now = length; worst_bind = bound; at = j; }
                            }
                            static bool torn = false;
                            if (const bool tear = worst > 0.f; tear != torn) {
                                torn = tear;
                                std::cout << "SKIN_STRETCH frame " << presented << (tear ? ": TORN BONE " : ": bones whole again, last ")
                                          << (at < sk.joint_names.size() ? sk.joint_names[at] : std::to_string(at)) << ' ' << worst_now << " m from its parent (bind " << worst_bind << " m)\n";
                            }
                        }
                    } else std::copy(character->vertices.begin(), character->vertices.end(), body.begin());
                    params.board_stream_includes_actor = body_posed;
                    params.show_skater = false;
                }
                player_vertex_end = head;
                if (!all_changed) board_changes.push_back({0u, static_cast<std::uint32_t>(head)});
                if (!extra_actors.empty()) {
                    std::vector<std::size_t> order;
                    for (std::size_t a = 0; a < extra_actors.size(); ++a) {
                        auto& actor = extra_actors[a];
                        if (!actor.dirty) continue;
                        if (actor.hidden.empty()) {
                            actor.hidden = actor.model->vertices;
                            for (auto& v : actor.hidden) { v.position[0] = 0.f; v.position[1] = -1.0e4f; v.position[2] = 0.f; }
                        }
                        order.push_back(a);
                        actor.dirty = false;
                        if (!all_changed) board_changes.push_back({static_cast<std::uint32_t>(actor_offsets[a]), static_cast<std::uint32_t>(actor.model->vertices.size())});
                    }
                    // Each changed instance skins into its own slice, so they run in parallel.
                    std::for_each(std::execution::par, order.begin(), order.end(), [&](std::size_t a) {
                        auto& actor = extra_actors[a];
                        const std::size_t slots = actor.model->skin ? actor.model->skin->joint_names.size() : rigid_body_count(*actor.model);
                        const std::span out(posed_board.data() + actor_offsets[a], actor.model->vertices.size());
                        if (!actor.poses.empty() && actor.poses.size() == slots) {
                            if (actor.model->skin) skin_character_vertices_into(*actor.model, actor.poses, out);
                            else skin_rigid_vertices_into(*actor.model, actor.poses, out);
                            Vec3 lo{INFINITY, INFINITY, INFINITY}, hi{-INFINITY, -INFINITY, -INFINITY};
                            for (const auto& v : out) {
                                lo = {std::min(lo.x, v.position[0]), std::min(lo.y, v.position[1]), std::min(lo.z, v.position[2])};
                                hi = {std::max(hi.x, v.position[0]), std::max(hi.y, v.position[1]), std::max(hi.z, v.position[2])};
                            }
                            actor.box_min = lo;
                            actor.box_max = hi;
                            actor.slice_top = hi.y;
                        } else {
                            std::copy(actor.hidden.begin(), actor.hidden.end(), out.begin());
                            actor.slice_top = actor.hidden.empty() ? -INFINITY : -1.0e4f;
                        }
                    });
                    extra_actor_ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - skin_start).count();
                    ++extra_actor_frames;
                }
                if (all_changed || board_changes.size() > 4096) { board_changes.clear(); board_changes_all = true; } // a long held presentation
                params.board_vertices = posed_board;
                params.board_vertex_changes_known = !board_changes_all;
                params.board_vertex_changes = board_changes;
                actor_views.resize(extra_actors.size());
                for (std::size_t a = 0; a < extra_actors.size(); ++a) {
                    const auto& actor = extra_actors[a];
                    const std::size_t slots = actor.model->skin ? actor.model->skin->joint_names.size() : rigid_body_count(*actor.model);
                    actor_views[a] = {!actor.poses.empty() && actor.poses.size() == slots, actor.box_min, actor.box_max};
                }
                params.actor_instances = actor_views;
                params.actor_looks = actor_looks;
                params.board_view_projection = params.view_projection;
                if (options.shadow_location == "cas" && character && params.board_stream_includes_actor) {
                    // ==== Edit Skater light ==== the posed skater (not the board in his hand) for the spotlight over him
                    const std::size_t end = std::min(player_vertex_end, posed_board.size());
                    std::array<float, 3> lo{INFINITY, INFINITY, INFINITY}, hi{-INFINITY, -INFINITY, -INFINITY};
                    for (std::size_t i = std::min(board_vertex_count, end); i < end; ++i)
                        for (std::size_t c = 0; c < 3; ++c) {
                            lo[c] = std::min(lo[c], posed_board[i].position[c]);
                            hi[c] = std::max(hi[c], posed_board[i].position[c]);
                        }
                    const float dx = hi[0] - lo[0], dy = hi[1] - lo[1], dz = hi[2] - lo[2];
                    const float radius = 0.5f * std::sqrt(dx * dx + dy * dy + dz * dz);
                    if (std::isfinite(radius) && radius > 0.f)
                        params.host_studio_target = {0.5f * (lo[0] + hi[0]), 0.5f * (lo[1] + hi[1]), 0.5f * (lo[2] + hi[2]), radius};
                }
                if (retail_shadows) apply_retail_shadows(poses[6]);
                // ==== depth of field ==== (Graphics Overhaul, Focus Skater) the player's middle each frame: his posed character's box,
                // else the board (vk_renderer.cpp record_depth_of_field focuses at its distance from the camera)
                params.dof_focus = {};
                if (const auto look = render::host_lighting(); look.dof.on && look.dof.focus == 0) {
                    const std::size_t end = std::min(player_vertex_end, posed_board.size());
                    std::array<float, 3> lo{INFINITY, INFINITY, INFINITY}, hi{-INFINITY, -INFINITY, -INFINITY};
                    if (character && params.board_stream_includes_actor)
                        for (std::size_t i = std::min(board_vertex_count, end); i < end; ++i)
                            for (std::size_t c = 0; c < 3; ++c) {
                                lo[c] = std::min(lo[c], posed_board[i].position[c]);
                                hi[c] = std::max(hi[c], posed_board[i].position[c]);
                            }
                    if (std::isfinite(lo[0]) && std::isfinite(hi[0]))
                        params.dof_focus = {0.5f * (lo[0] + hi[0]), 0.5f * (lo[1] + hi[1]), 0.5f * (lo[2] + hi[2]), 1.f};
                    else
                        params.dof_focus = {poses[6][12], poses[6][13] + 0.8f, poses[6][14], 1.f};
                }
            }
        }

        { // HOST diagnostic (SKATE3_SKIN_HASH=1, research/PERFORMANCE.md): a hash of the skinned board / character / actor vertices,
          // logged when it changes, so optimisations of the skinning and the living world can be checked bit for bit between runs.
            static const bool skin_hash = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_SKIN_HASH") == 0 && v && *v == '1'; std::free(v); return on; }();
            if (skin_hash && !posed_board.empty()) {
                std::uint64_t h = 1469598103934665603ull;
                const auto* bytes = reinterpret_cast<const unsigned char*>(posed_board.data());
                const std::size_t count = posed_board.size() * sizeof(assets::SkateVertex);
                for (std::size_t i = 0; i + 8 <= count; i += 8) { std::uint64_t w; std::memcpy(&w, bytes + i, 8); h = (h ^ w) * 1099511628211ull; }
                static std::uint64_t logged = 0;
                if (h != logged) { logged = h; std::cout << "SKIN_HASH tick " << (snapshot ? snapshot->sim_tick : 0) << " vertices " << posed_board.size() << " player_end " << player_vertex_end << ' ' << std::hex << h << std::dec << '\n'; }
            }
        }
        if (skate2_exposure.on) { // ==== skate 2 exposure ==== PostFX::Tonemap's luminance and step
            params.scene_meter = true;
            params.skate2_tone = !skate2_exposure.skate1; // the stand-in paths without their extra gain: the picture the game's meter saw
            if (skate2_grade && !skate2_exposure.skate1) { // the painted area's set
                const auto area = skate2_grade->layer_key(assets::Skate2Layer::exposure, camera.position.x, camera.position.z);
                if (area != skate2_exposure.area) {
                    skate2_exposure.area = area;
                    skate2_exposure.from = {skate2_exposure.target, skate2_exposure.min, skate2_exposure.max, skate2_exposure.damping};
                    std::optional<std::array<float, 4>> set;
                    try { if (area) set = skate2_exposure_set(*assets::skate2_vault(skate2_data), area); } catch (const std::exception&) {}
                    skate2_exposure.to = set.value_or(skate2_exposure.defaults);
                    skate2_exposure.blend = 0.f;
                    std::cout << "SKATE2_EXPOSURE area " << (area ? skate2_grade->name(area) : std::string("(none)")) << (set ? "" : " (the default set)") << ": target "
                              << skate2_exposure.to[0] << " min " << skate2_exposure.to[1] << " max " << skate2_exposure.to[2] << " damping " << skate2_exposure.to[3] << '\n';
                }
            }
            if (skate2_exposure.blend < 1.f) {
                skate2_exposure.blend = std::min(1.f, skate2_exposure.blend + dt / 5.f);
                const auto mix = [&](unsigned k) { return skate2_exposure.from[k] + (skate2_exposure.to[k] - skate2_exposure.from[k]) * skate2_exposure.blend; };
                skate2_exposure.target = mix(0); skate2_exposure.min = mix(1); skate2_exposure.max = mix(2); skate2_exposure.damping = mix(3);
            }
            std::array<std::uint8_t, 2048> texels;
            if (const auto serial = renderer->scene_meter(texels); serial && serial != skate2_exposure.serial) {
                skate2_exposure.serial = serial;
                skate2_exposure.luminance = skate2_exposure.skate1 ? skate1_meter_luminance(texels) : skate2_meter_luminance(texels);
            }
            skate2_exposure.time += dt;
            if (skate2_exposure.luminance >= 0.f && skate2_exposure.time >= 1.f / 60.f) { // one step a frame at most (no catching up: it would swing)
                // without the HOST user offset (a scale of light: by its square root on Skate 1's display-space picture)
                const float seen = skate2_exposure.luminance / std::max(skate2_exposure.skate1 ? std::sqrt(params.user_exposure) : params.user_exposure, 1e-3f);
                skate2_exposure.exposure = std::clamp(((skate2_exposure.target - seen) * skate2_exposure.damping + 1.f) * skate2_exposure.exposure,
                                                      skate2_exposure.min, skate2_exposure.max);
                skate2_exposure.time -= 1.f / 60.f;
            }
            skate2_exposure.time = std::min(skate2_exposure.time, 1.f / 60.f);
            params.world_exposure = skate2_exposure.exposure;
            static const bool trace = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_EXPOSURE_TRACE") == 0 && v; std::free(v); return on; }();
            if (trace && presented % 30 == 0) std::cout << (skate2_exposure.skate1 ? "SKATE1_EXPOSURE frame " : "SKATE2_EXPOSURE frame ") << presented << " exposure " << skate2_exposure.exposure << " luminance " << skate2_exposure.luminance << "\n";
        }
        if (auto_exposure.enabled) { // ==== auto exposure ==== ease toward the metered goal (damping as a time constant, INFERRED)
            params.world_exposure += (auto_exposure.goal - params.world_exposure) * (1.f - std::exp(-dt / std::max(auto_exposure.damping, .01f)));
            if (!pending_capture && presented >= auto_exposure.next_sample) {
                auto_exposure.next_sample = presented + 15;
                const float drawn = params.world_exposure * params.user_exposure; // the meter sees the scene without the HOST user offset
                pending_capture = [this, drawn](const Capture& c) { meter_exposure(c, drawn); };
                auto_exposure.metering = true;
            }
            static const bool trace = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_EXPOSURE_TRACE") == 0 && v; std::free(v); return on; }();
            if (trace && presented % 30 == 0) std::cout << "AUTO_EXPOSURE frame " << presented << " exposure " << params.world_exposure << " goal " << auto_exposure.goal << " scene " << auto_exposure.last_scene << "\n";
        }
        if (skate1_grade.active) update_skate1_grade(dt, params.camera_position.x, params.camera_position.z); // ==== skate 1 world ====
        const bool last_frame = options.frames && presented + 1 >= *options.frames;
        if (last_frame && options.screenshot) pending_screenshot = options.screenshot;
        Capture local_capture;
        Capture& capture = frame_sink ? offline_capture : local_capture;
        capture.window = options.screenshot_window && pending_screenshot && !pending_capture && !frame_sink; // the portrait pass (and a video) needs the internal image
        capture.reflect_cube = pending_capture && capture_cube; // ==== baked reflections ====
        // test aid (==== TAS tools ====): SKATE3_CAPTURE_WINDOW=1 films the presented window instead (a layout that shrinks the picture)
        static const bool capture_window_env = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_CAPTURE_WINDOW") == 0 && v && *v == '1'; std::free(v); return on; }();
        if (frame_sink && capture_window_env && !pending_capture) capture.window = true;
        // Static world-shadow map (research/SHADOWS.md 8): 827F82F8 runs its block while 827FFFB0 left S+0 = 0, which outside
        // Create-A-Skater (RenderMan+0x20 null) means the world is not a skate.Park (S+0 = RenderMan+0x34786); the casters are drawn
        // while the location's use_world_onto_object_shadow is set (and RenderMan+0x34784 is clear: never set in the port). HOST: the
        // K key / --no-dynamic-shadows also turns it off. Same camera as the cascades.
        params.world_shadow = {};
        if (retail_shadows && shadows_wanted()) {
            params.world_shadow.pass = !world_skatepark;
            params.world_shadow.draw = retail_shadows->world_onto_object_shadow;
            params.world_shadow.settings = retail_shadows->world;
            params.world_shadow.sun = host_shadow_sun(world_sun());
            params.world_shadow.camera_row2 = gameplay_camera.forward();
            params.world_shadow.camera_position = gameplay_camera.position;
        }
        // Park-world set (research/SHADOWS.md 9): with S+0 = 1 the receivers read csm_park_edit's g_CSMExpBias and the world's shadow
        // colours, the near cascades take the characters only and 827F82F8 draws the far exponential set first. HOST: the K key /
        // --no-dynamic-shadows also turns the far set off (the receivers keep the S-block constants). Same camera as the cascades.
        params.park_shadow = {};
        if (retail_shadows) {
            params.park_shadow.park = park_shadow_world();
            params.park_shadow.draw = params.park_shadow.park && shadows_wanted();
            params.park_shadow.settings = retail_shadows->park;
            params.park_shadow.centre_mask = retail_shadows->park_cascades.centre_mask;
            params.park_shadow.sun = host_shadow_sun(world_sun());
            params.park_shadow.camera_row2 = gameplay_camera.forward();
            params.park_shadow.camera_position = gameplay_camera.position;
            params.park_shadow.character_top = rigid_board ? character_top : -INFINITY;
        }
        // The characters' `skatepark` programs (research/SHADOWS.md 10): the world's projected lightmap and transform.
        if (world_lighting) {
            params.park_shadow.projected_texture = world_lighting->projected_texture;
            params.park_shadow.projected_rows = world_lighting->projected_rows;
        }
        if(!preview_visible){params.show_board=false;params.show_skater=false;params.shadows.enabled=false;params.deck_occlusion.enabled=false;}
        std::vector<FrameParams::ActorView> photo_hidden_actors;
        std::optional<FrameParams> photo_params;
        if (photo_frame) { // ==== skater photo ==== TU3 82790000 draws the skater entity's own draw list into the photo target:
            // no world, no UI, no post effects (bloom / scene multiplier / colour cube), after 82790158's clear + background
            // (research/CAS_SKATER_PHOTO.md 3). Shadows are off (P), the HOST user exposure is 1. A copy: `params` persists.
            auto& q = photo_params.emplace(params);
            q.show_map = false;
            q.show_collision = q.show_gizmos = false;
            q.debug_tested = {};
            q.debug_on_top = {};
            q.ribbons = {}; q.ribbon_batches = {}; q.ribbon_splines = {}; q.neon_paths = {};
            q.park_gizmo = {}; q.park_labels = {};
            q.ui = {};
            q.screen_blur.enabled = false; q.park_items.blur.enabled = false;
            q.bloom.enabled = false; q.bloom.native_output = false;
            q.shadows.enabled = false; q.world_shadow.pass = q.world_shadow.draw = false; q.park_shadow.draw = false;
            q.deck_occlusion.enabled = false;
            q.user_exposure = 1.f;
            photo_hidden_actors.assign(q.actor_instances.size(), FrameParams::ActorView{});
            q.actor_instances = photo_hidden_actors;
            q.clear_colour = photo_frame->clear_colour;
            q.backdrop = photo_frame->backdrop;
            q.show_skater = q.show_skater && photo_frame->skater; // ==== Cosmetic Builder ==== a thumbnail's cut-out (the set's skater
            q.board_ranges = photo_frame->board; q.actor_ranges = photo_frame->skater; // rides the board stream: board_stream_includes_actor)
        }
        if (!photo_frame && replay_look) { // ==== replay-camera-menu ==== the Replay Editor's look, this frame only (set_replay_look)
            const auto look = *std::exchange(replay_look, std::nullopt);
            auto& q = photo_params.emplace(params); // a copy: `params` persists
            q.ice_postfx = true; // PostFX 0x827F4D28: set 4414 while ICELITEManager::IsEditorOn
            // ==== Party Play ==== an NIS take (research/PARTY_PLAY.md section 13). R: 4414's bits 0x20 / 0x1000 make sub_827EE180 draw
            // postfx_basictex_fisheyePS (the noise bit 0x80 stays off). I: f_Fisheye_Warp = postfx/main's warp, f_VignetteUVOffset
            // (0, 0.25, 0, 0) (row 0 of the 512 x 2 gradient, offset 0: the retail capture's black edge at r = 0.94), f_bTint
            // (0, 1, 0, 0) (PostFX+0xD66 = 1, as the uber pass's). Only for the hosts that ask (the Replay Editor's look keeps none).
            if (look.fisheye && lens_warp) {
                q.lens.enabled = true;
                q.lens.warp[0] = (*lens_warp)[0]; q.lens.warp[1] = (*lens_warp)[1]; q.lens.warp[2] = (*lens_warp)[2]; q.lens.warp[3] = 0.f;
                for (std::size_t i = 0; i < 3; ++i) if (host_lens[i] != 1.f) q.lens.warp[i] *= host_lens[i]; // ==== Realistic Mod ==== set_host_lens
                q.lens.vignette_uv_offset[0] = 0.f; q.lens.vignette_uv_offset[1] = 0.25f; q.lens.vignette_uv_offset[2] = 0.f; q.lens.vignette_uv_offset[3] = 0.f;
                q.lens.tint[0] = 0.f; q.lens.tint[1] = 1.f; q.lens.tint[2] = 0.f; q.lens.tint[3] = 0.f;
            }
            // The take's bloom (ICEUserChannelBloom 82678780 -> live +0x94 / +0x98; SetParameters' ICE branch reads them, its mapping onto
            // the bloom pass was not traced). HOST: the threshold moves the bloom collection's by the take's offset from the ICE default
            // 1.4 (the cuts' -0.23 makes the pass's threshold negative: the whole frame blooms, the retail white flash), and the
            // intensity scales the bloom's two contributions by its ratio to the ICE default 0.5.
            static const bool bloom_direct = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_LENS_BLOOM_DIRECT") == 0 && e; std::free(e); return on; }(); // test aid (A / B): the take's threshold as the pass's
            // The offset's weight: SetParameters' ICE branch halves the live threshold (827F3D20: bloomThreshold * 0.5) before the bloom
            // setup 827EF1F0 (R factor; I that the port's pass takes it as an offset). Test aid SKATE3_LENS_BLOOM_K=<k> replaces 0.5.
            static const float bloom_k = [] { char* e = nullptr; std::size_t n = 0; float k = 0.5f; if (_dupenv_s(&e, &n, "SKATE3_LENS_BLOOM_K") == 0 && e) k = std::strtof(e, nullptr); std::free(e); return k; }();
            if (look.bloom_threshold) q.bloom.threshold = bloom_direct ? *look.bloom_threshold : params.bloom.threshold + bloom_k * (*look.bloom_threshold - 1.4f);
            if (look.bloom_intensity) { const float k = *look.bloom_intensity / 0.5f; q.bloom.medium = params.bloom.medium * k; q.bloom.fine = params.bloom.fine * k; }
            if (look.green_screen) {
                // RenderMan +0x347AC: the set loses bloom ((set & ~0x17) | 2, 0x827F5038); SetParameters takes its default branch (the
                // keyed colours unused, sub_827E0E68 false); the draw predicate 0x827F9D40 skips every non-skater entity; 0x827FE8D8 fills
                // the scene target with opaque (0, 1, 0, 1) (INFERRED colour, one VMX register read as zero) before the views; the tint
                // quad needs +0x347AC == 0. INFERRED: the static world and the sky go through the same predicate (not traced).
                q.bloom.enabled = false;
                q.show_map = false;
                photo_hidden_actors.assign(q.actor_instances.size(), FrameParams::ActorView{}); // the port's actors are pedestrians / AI
                q.actor_instances = photo_hidden_actors;                                          // skaters it does not replay
                q.clear_colour = {0.f, 1.f, 0.f};
                q.world_shadow.pass = q.world_shadow.draw = false;
                q.park_shadow.draw = false;
            } else {
                // SetParameters' ICE branch 0x827F4194..: ApplyFX_NEW near (0x827F4364) and far (0x827F43A8) from the block the channels
                // override: contrast, midpoint, saturate = the NEAR intensity + 1 for both, brightness (one value, three channels),
                // modulate = the block's colour. PROVISIONAL: the un-keyed values are post_fx/colour_matrix's (block A's fill not traced).
                auto n = colour_defaults[0], f = colour_defaults[1];
                const float s = look.saturate ? *look.saturate + 1.f : n.s;
                if (look.brightness_near) n.b = {*look.brightness_near, *look.brightness_near, *look.brightness_near, 0.f};
                if (look.brightness_far) f.b = {*look.brightness_far, *look.brightness_far, *look.brightness_far, 0.f};
                if (look.contrast_near) { n.c = *look.contrast_near; n.m = look.midpoint_near; }
                if (look.contrast_far) { f.c = *look.contrast_far; f.m = look.midpoint_far; }
                if (look.modulate_near) n.k = {(*look.modulate_near)[0], (*look.modulate_near)[1], (*look.modulate_near)[2], 0.f};
                if (look.modulate_far) f.k = {(*look.modulate_far)[0], (*look.modulate_far)[1], (*look.modulate_far)[2], 0.f};
                apply_fx(n.c, n.m, s, n.b, n.k, &q.park_postfx.visualfx[7]);
                apply_fx(f.c, f.m, s, f.b, f.k, &q.park_postfx.visualfx[10]);
                if (look.tint && (*look.tint)[3] > 0.f) { // 0x827FE770: a full-screen quad, colour (R, G, B, A), alpha blended
                    replay_overlay.clear();
                    const float corners[6][2] = {{-1.f, -1.f}, {1.f, -1.f}, {1.f, 1.f}, {-1.f, -1.f}, {1.f, 1.f}, {-1.f, 1.f}};
                    for (const auto& c : corners) {
                        render::RibbonVertex v{};
                        v.position[0] = c[0]; v.position[1] = c[1]; v.position[2] = 0.5f;
                        for (int i = 0; i < 4; ++i) v.colour[i] = (*look.tint)[static_cast<std::size_t>(i)];
                        v.texture = 0xFFFFFFFFu; // the white UI texture
                        replay_overlay.push_back(v);
                    }
                    q.scene_overlay = replay_overlay;
                }
            }
            if (!look.player_visible) { // RenderMan +0x347B4: the local player's skater. 0x827F9FE0 builds the frame's entity list with
                // the predicate (entity byte +321): a skipped entity has no draw at all. INFERRED: so no shadow either (the cascades'
                // caster lists were not traced); the port's dynamic casters are the board stream (skater, board, frozen actors).
                q.show_skater = false;
                q.show_board = false;
                q.shadows.enabled = false;
                q.deck_occlusion.enabled = false;
            }
        }
        if (!photo_frame && (host_bloom_medium != 1.f || host_bloom_fine != 1.f)) { // ==== Realistic Mod ==== set_host_bloom
            auto& q = photo_params ? *photo_params : photo_params.emplace(params); // a copy: `params` persists
            q.bloom.medium = params.bloom.medium * host_bloom_medium;
            q.bloom.fine = params.bloom.fine * host_bloom_fine;
        }
        if (!photo_frame && replay_fx) { // ==== replay studio ==== the reworked Replay Editor's look, this frame only (set_replay_fx)
            auto& q = photo_params ? *photo_params : photo_params.emplace(params); // a copy: `params` persists
            q.replay_fx = *std::exchange(replay_fx, std::nullopt);
            q.replay_fx.enabled = true;
            q.replay_fx.supersample = lens_supersample(q.replay_fx);
        }
        // ==== cheat codes ==== zombie mode's picture (set_zombie_look): the Replay Editor's pass list with the zombie grade's rows,
        // near (7..9) and far (10..12), in place of the default grade's. Not over a skater photo or the Replay Editor's own look,
        // and not while the Kill It grade runs (VisualFX_Animation 0x827F5450 tests Kill It before the zombie bit).
        // ==== Hall of Meat ==== the bail's picture (set_hom_bail): the same pass list (post-effect set 0x193E) with the grade's rows blended
        // in from the default ones by the effect, the edge pinch and the red edge flash. 0x193E replaces the zombie set.
        const bool hom_picture = hom_bail && hom_colour && params.park_postfx.loaded && !photo_frame && params.killed_it_mix <= 0.f;
        if (hom_picture) {
            auto& q = photo_params ? *photo_params : photo_params.emplace(params); // a copy: `params` persists
            q.ice_postfx = true;
            for (std::size_t side = 0; side < 2; ++side) {
                const auto& in = (*hom_colour)[side];
                std::array<float, 4> rows[3];
                apply_fx(in.c, in.m, in.s, in.b, in.k, rows);
                for (std::size_t r = 0; r < 3; ++r)
                    for (std::size_t i = 0; i < 4; ++i) {
                        float& v = q.park_postfx.visualfx[7 + 3 * side + r][i];
                        v += (rows[r][i] - v) * hom_bail->effect;
                    }
            }
            q.park_postfx.uber[0] = hom_uber[0];
            q.park_postfx.uber[0][3] += hom_bail->flash;
            q.park_postfx.uber[1] = hom_uber[1];
        }
        if (zombie_look && !hom_picture && !photo_frame && !photo_params && params.killed_it_mix <= 0.f) {
            if (zombie_colour && params.park_postfx.loaded) {
                auto& q = photo_params.emplace(params); // a copy: `params` persists
                q.ice_postfx = true;
                const auto& n = (*zombie_colour)[0];
                const auto& f = (*zombie_colour)[1];
                apply_fx(n.c, n.m, n.s, n.b, n.k, &q.park_postfx.visualfx[7]);
                apply_fx(f.c, f.m, f.s, f.b, f.k, &q.park_postfx.visualfx[10]);
            }
            if (!std::exchange(zombie_look_logged, true)) {
                if (zombie_colour && params.park_postfx.loaded)
                    std::cout << "CHEAT zombie filter on: post_fx/colour_matrix_zombiemode near multiply " << (*zombie_colour)[0].k[0] << ',' << (*zombie_colour)[0].k[1] << ','
                              << (*zombie_colour)[0].k[2] << " saturation " << (*zombie_colour)[0].s << " contrast " << (*zombie_colour)[0].c << " / far " << (*zombie_colour)[1].c
                              << " far add " << (*zombie_colour)[1].b[0] << " (post-effect set 0x313E)\n";
                else std::cout << "CHEAT zombie filter unavailable: " << (zombie_colour ? "the post-fx data did not load" : "db.big has no post_fx/colour_matrix_zombiemode") << '\n';
            }
        } else if (!zombie_look) zombie_look_logged = false;
        // ==== cameraman ==== Game Settings > Cameraman (ProfileBackEnd +0xA5). R: PostFX 0x827F4D28 makes the post-effect set 4414 while
        // the byte is set, and 4414's bits 0x20 / 0x1000 make the final pass 827EE180 draw postfx_basictex_fisheyePS in play, with no NIS
        // (research/park_editor/remaining.md, post-effect set). The lens is the Party Play intro's above: f_Fisheye_Warp = postfx/main's
        // warp, the vignette_gradient edge, tint (0, 1, 0, 0). Not ported from 4414: its full uber and DOF / motion blur passes (the
        // port's post chain has no switch for them). Over the Replay Editor's or zombie look it adds the lens to that copy.
        if (cameraman && !photo_frame && lens_warp) {
            auto& q = photo_params ? *photo_params : photo_params.emplace(params); // a copy: `params` persists
            if (!q.lens.enabled) {
                q.lens.enabled = true;
                q.lens.warp[0] = (*lens_warp)[0]; q.lens.warp[1] = (*lens_warp)[1]; q.lens.warp[2] = (*lens_warp)[2]; q.lens.warp[3] = 0.f;
                q.lens.vignette_uv_offset[0] = 0.f; q.lens.vignette_uv_offset[1] = 0.25f; q.lens.vignette_uv_offset[2] = 0.f; q.lens.vignette_uv_offset[3] = 0.f;
                q.lens.tint[0] = 0.f; q.lens.tint[1] = 1.f; q.lens.tint[2] = 0.f; q.lens.tint[3] = 0.f;
            }
            if (!std::exchange(cameraman_logged, true)) std::cout << "CAMERAMAN fisheye lens on (Game Settings > Cameraman, post-effect set 4414)\n";
        } else if (cameraman && !lens_warp && !std::exchange(cameraman_logged, true)) std::cout << "CAMERAMAN no fisheye warp (postfx/main did not load)\n";
        else if (!cameraman) cameraman_logged = false;
        if(options.defer_character_presentation&&character&&character_poses.empty())return true;
        const auto stream_began = std::chrono::steady_clock::now();
        stream_world_textures();
        const double stream_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - stream_began).count();
        // HOST diagnostic (SKATE3_CULL_PROBE=1, research/RENDER_CULL_LOD.md): on the screenshot frame the same FrameParams are drawn three
        // times: the culled frame, the frame without any culling (map and living-world instances), the culled frame again; the log gives
        // the pixels that differ (culled vs unculled, and the culled repeat as the noise floor of drawing one frame twice).
        static const bool cull_probe = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_CULL_PROBE") == 0 && v && *v == '1'; std::free(v); return on; }();
        if (cull_probe && pending_screenshot && !capture.window) {
            Capture culled, unculled, again, no_curtains, no_actors, all_full;
            auto full_detail = params; // ==== proxy world ==== every Pres cell in full detail, no proxy
            full_detail.proxy_world = false;
            auto plain = params;
            plain.frustum_cull = false;
            plain.actor_instances = {};
            auto without_curtains = params; // the frustum and the instances culled, no anti-frustums
            without_curtains.curtain_radius = 0.f;
            auto without_actors = params;   // the map culled, every instance drawn
            without_actors.actor_instances = {};
            const bool drawn = renderer->draw_frame(params, &culled) && renderer->draw_frame(plain, &unculled) && renderer->draw_frame(params, &again) &&
                               renderer->draw_frame(without_curtains, &no_curtains) && renderer->draw_frame(without_actors, &no_actors) &&
                               renderer->draw_frame(full_detail, &all_full);
            const auto differ = [](const Capture& a, const Capture& b) {
                if (a.rgba.size() != b.rgba.size()) return std::size_t(-1);
                std::size_t n = 0;
                for (std::size_t i = 0; i + 3 < a.rgba.size(); i += 4)
                    n += a.rgba[i] != b.rgba[i] || a.rgba[i + 1] != b.rgba[i + 1] || a.rgba[i + 2] != b.rgba[i + 2];
                return n;
            };
            if (drawn)
                std::cout << "CULL_PROBE " << culled.width << 'x' << culled.height << " culled vs unculled " << differ(culled, unculled)
                          << " px, culled vs culled again " << differ(culled, again) << " px, without anti-frustums vs unculled "
                          << differ(no_curtains, unculled) << " px, instances drawn vs culled " << differ(no_actors, culled) << " px, proxy world vs all full detail "
                          << differ(culled, all_full) << " px; living-world instances " << params.actor_instances.size() << '\n';
            if (drawn && differ(culled, all_full)) { // the intended LOD switch, for inspection
                auto base = *pending_screenshot;
                base.replace_extension();
                write_png_rgba(base.string() + ".probe-full-detail.png", all_full.rgba, all_full.width, all_full.height);
            }
            if (drawn) { // where culled and unculled differ (bounding box), for the log
                int x0 = 1 << 30, y0 = 1 << 30, x1 = -1, y1 = -1;
                for (std::uint32_t y = 0; y < culled.height; ++y)
                    for (std::uint32_t x = 0; x < culled.width; ++x) {
                        const std::size_t i = (std::size_t(y) * culled.width + x) * 4;
                        if (i + 3 < culled.rgba.size() && i + 3 < unculled.rgba.size() &&
                            (culled.rgba[i] != unculled.rgba[i] || culled.rgba[i + 1] != unculled.rgba[i + 1] || culled.rgba[i + 2] != unculled.rgba[i + 2])) {
                            x0 = std::min<int>(x0, int(x)); y0 = std::min<int>(y0, int(y)); x1 = std::max<int>(x1, int(x)); y1 = std::max<int>(y1, int(y));
                        }
                    }
                if (x1 >= 0) {
                    std::cout << "CULL_PROBE differences in x " << x0 << ".." << x1 << " y " << y0 << ".." << y1 << '\n';
                    auto base = *pending_screenshot;
                    base.replace_extension();
                    write_png_rgba(base.string() + ".probe-culled.png", culled.rgba, culled.width, culled.height);
                    write_png_rgba(base.string() + ".probe-unculled.png", unculled.rgba, unculled.width, unculled.height);
                }
            }
        }
        const bool dump_presented = !present_dump.folder.empty();
        if (((pending_capture && capture_without_ui) || (frame_sink && sink_without_ui)) && !photo_frame && !presentation_held) { // the scene alone, this frame only
            auto& q = photo_params ? *photo_params : photo_params.emplace(params); // a copy: `params` persists
            q.ui = {};
            q.screen_blur.enabled = false;
        }
        // The renderer takes this frame's posed_board changes in every draw call below; a held presentation draws nothing and keeps them.
        const bool board_taken = (photo_frame && photo_params) || !presentation_held;
        struct TakeBoardChanges { Impl* v; bool taken; ~TakeBoardChanges() { if (taken) { v->board_changes.clear(); v->board_changes_all = false; } } } take_board_changes{this, board_taken};
        if (photo_frame && photo_params) { // ==== skater photo ==== its own off-screen target (TU3 RenderMan +664); nothing presented
            // (photo_params without photo_frame is the Replay Editor's look for this frame: drawn and presented below)
            Capture photo;
            bool drawn = false;
            // the game's own renderer: no Graphics Overhaul lighting / Performance Mode in a picture (render/host_sky.hpp GameRendererScope)
            const GameRendererScope game_renderer;
            if (photo_frame->matte) { // ==== Cosmetic Builder ==== the same frame on black and on white: coverage from the difference
                auto on_black = *photo_params, on_white = *photo_params;
                on_black.backdrop = {}; on_white.backdrop = {};
                on_black.clear_colour = {0.f, 0.f, 0.f}; on_white.clear_colour = {1.f, 1.f, 1.f};
                Capture white;
                drawn = renderer->draw_offscreen(on_black, renderer->render_extent(), photo) &&
                        renderer->draw_offscreen(on_white, renderer->render_extent(), white) && white.rgba.size() == photo.rgba.size();
                if (drawn)
                    for (std::size_t i = 0; i + 3 < photo.rgba.size(); i += 4) {
                        int spread = 0; // the background's part of the pixel: white - black, per channel
                        for (int c = 0; c < 3; ++c) spread = std::max(spread, int(white.rgba[i + c]) - int(photo.rgba[i + c]));
                        const int alpha = std::clamp(255 - spread, 0, 255);
                        for (int c = 0; c < 3; ++c)
                            photo.rgba[i + c] = alpha ? static_cast<std::uint8_t>(std::min(255, int(photo.rgba[i + c]) * 255 / alpha)) : 0;
                        photo.rgba[i + 3] = static_cast<std::uint8_t>(alpha);
                    }
            } else drawn = renderer->draw_offscreen(*photo_params, renderer->render_extent(), photo);
            auto done = std::move(photo_frame->done);
            photo_frame.reset();
            if (dump_presented) { ++present_dump.held; std::cout << "PRESENT_DUMP photo drawn off screen after presented frame " << presented << '\n'; }
            if (drawn && done) done(photo);
        } else if (presentation_held) {
            if (dump_presented) { ++present_dump.held; std::cout << "PRESENT_DUMP held after presented frame " << presented << '\n'; }
        } else if (render_thread_enabled() && !renderer_shared && !pending_screenshot && !pending_capture && !frame_sink && !dump_presented && !frame_times && !last_frame) {
            launch_draw(photo_params ? *photo_params : params, tested, on_top); // ==== render thread ====
            ++presented;
            ++fps_frames;
        } else if (renderer->draw_frame(photo_params ? *photo_params : params, pending_screenshot || pending_capture || frame_sink || dump_presented ? &capture : nullptr)) {
            ++presented;
            if (dump_presented) {
                present_dump.frames.emplace_back(presented, capture);
                while (present_dump.frames.size() > present_dump.keep) present_dump.frames.pop_front();
            }
            if (frame_times) { // SKATE3_FRAME_TIMES: presented, interval ms, stream bytes uploaded this frame, streamed MB, loaded Tex cells
                const auto frame_now = std::chrono::steady_clock::now();
                const double ms = frame_times_last == std::chrono::steady_clock::time_point{} ? 0.0 : std::chrono::duration<double, std::milli>(frame_now - frame_times_last).count();
                frame_times_last = frame_now;
                const auto rs = renderer->streamed_texture_stats();
                std::fprintf(frame_times, "%s,%llu,%.3f,%.3f,%llu,%.2f,%zu,%.1f\n", options.map.stem().string().c_str(), static_cast<unsigned long long>(presented), ms, stream_ms,
                             static_cast<unsigned long long>(rs.uploaded_last_frame), rs.streamed_bytes / 1048576.0,
                             world_textures ? world_textures->stats().loaded_cells : std::size_t{0}, (rs.map_texture_bytes + rs.streamed_bytes) / 1048576.0);
                if (presented % 60 == 0) std::fflush(frame_times);
            }
            ++fps_frames;
            if (pending_screenshot) {
                write_png_rgba(*pending_screenshot, capture.rgba, capture.width, capture.height);
                std::cout << "SCREENSHOT " << pending_screenshot->string() << ' ' << capture.width << 'x' << capture.height << '\n';
                pending_screenshot.reset();
            }
            if (pending_capture) { capture_without_ui = false; capture_cube = false; std::exchange(pending_capture, {})(capture); }
            if (frame_sink) { // ==== demo render ==== this frame of the video (==== lens supersample ==== at its own size)
                if (lens_video_size.width && capture.width == 2 * lens_video_size.width && capture.height == 2 * lens_video_size.height) halve_capture(capture);
                lens_video_size = {};
                frame_sink(capture);
            }
            if (last_frame) window->close();
        }
        params.debug_tested = {};
        params.debug_on_top = {};
        debug.clear();

        if (const double elapsed = std::chrono::duration<double>(now - fps_start).count(); elapsed >= 0.5) {
            fps = static_cast<double>(fps_frames) / elapsed;
            fps_frames = 0;
            fps_start = now;
            if (options.print_fps) {
                std::cout << "FPS " << fps << " camera " << camera.position.x << ',' << camera.position.y << ',' << camera.position.z
                          << " yaw " << camera.yaw << " pitch " << camera.pitch;
                if (extra_actor_frames) std::cout << " actor_skin_ms " << extra_actor_ms / static_cast<double>(extra_actor_frames);
                std::cout << '\n';
            }
            extra_actor_ms = 0.0;
            extra_actor_frames = 0;
            // The title bar: the name, the render resolution and the frame rate only (user, 2026-11-14: "remove basically
            // everything from that top bar keep, res and framerate"). The camera / view state is in --print-fps' console line.
            char title[256];
            std::snprintf(title, sizeof title, "%s | %ux%u | %.0f fps", options.title.c_str(), internal.width, internal.height, fps);
            window->set_title(widen(title));
        }
        return true;
    }

    bool finish() {
        if (open) {
            open = false;
            join_render();
            renderer->wait_idle();
            flush_present_dump();
            std::cout << "SHUTDOWN clean presented=" << presented << " swapchain_recreations=" << renderer->swapchain_recreations()
                      << " validation_messages=" << renderer->validation_messages() << '\n';
        }
        return false;
    }
};

DebugViewer::DebugViewer(const DebugViewerOptions& options) : impl_(std::make_unique<Impl>()) {
    impl_->options = options;
    impl_->low_camera = options.low_camera;
    if(options.low_camera){impl_->follow_id=options.skater_body_id;impl_->last_follow_id=impl_->follow_id;}
    { // HOST diagnostic SKATE3_PRESENT_DUMP=<folder>[,<frames>] (Impl::PresentDump)
        static int viewers = 0;
        impl_->present_dump.scene = viewers++;
        char* v = nullptr; std::size_t n = 0;
        if (_dupenv_s(&v, &n, "SKATE3_PRESENT_DUMP") == 0 && v && *v) {
            std::string s = v;
            if (const auto comma = s.rfind(','); comma != std::string::npos && comma + 1 < s.size() &&
                std::all_of(s.begin() + static_cast<std::ptrdiff_t>(comma) + 1, s.end(), [](char c) { return c >= '0' && c <= '9'; })) {
                impl_->present_dump.keep = std::max<std::size_t>(1, std::stoul(s.substr(comma + 1)));
                s.resize(comma);
            }
            impl_->present_dump.folder = s;
        }
        std::free(v);
    }
    {
        char* v = nullptr; std::size_t n = 0;
        // ==== world streaming ==== per-frame timing log: map viewers only (the host's loading-screen viewer runs beside them), appended
        // (a run can load several maps) with a map column; shared read so the file can be followed while it runs
        if (!options.placeholder_world && _dupenv_s(&v, &n, "SKATE3_FRAME_TIMES") == 0 && v && *v) {
            impl_->frame_times = _wfsopen(skate3::io::long_path(v).c_str(), L"a", _SH_DENYNO);
            if (impl_->frame_times) {
                std::fseek(impl_->frame_times, 0, SEEK_END);
                if (std::ftell(impl_->frame_times) == 0)
                    std::fputs("map,presented,frame_ms,stream_ms,stream_upload_bytes,streamed_mb,tex_cells,texture_gpu_mb\n", impl_->frame_times);
            }
        }
        std::free(v);
    }
    impl_->load();
    if(options.low_camera)std::cout<<"CAMERA LOW (Skate 3 low follow), deck heading body="<<options.board_body_id<<'\n';
}
DebugViewer::~DebugViewer() {
    if (impl_) try { impl_->join_render(); } catch (...) {} // ==== render thread ====
    if (impl_) try { close_tool_window(); } catch (...) {} // ==== TAS tools ==== (a carried renderer must not keep presenting to it)
    if (impl_ && impl_->renderer) impl_->finish();
    if (impl_ && impl_->frame_times) { std::fclose(impl_->frame_times); impl_->frame_times = nullptr; }
}
bool DebugViewer::frame() { return impl_->frame(); }
std::shared_ptr<void> DebugViewer::share_window() const { impl_->join_render(); return impl_->window; }
bool DebugViewer::pump_shared_window(const std::shared_ptr<void>& window) { Impl::join_render();
    return window && std::static_pointer_cast<Win32Window>(window)->pump();
}
std::shared_ptr<void> DebugViewer::share_renderer() const { impl_->join_render(); impl_->renderer_shared = true; return impl_->renderer; }
void DebugViewer::prepare_map_pipelines() { impl_->join_render(); if (impl_->renderer) impl_->renderer->prepare_map_pipelines(); }
DebugDraw& DebugViewer::draw() { return impl_->debug; }

bool DebugViewer::publish(const TransformSnapshot& s) {
    if (std::string error = validate_snapshot(s); !error.empty()) {
        if (error != impl_->snapshot_error) std::cerr << "SNAPSHOT rejected: " << error << '\n';
        impl_->snapshot_error = std::move(error);
        return false;
    }
    impl_->snapshot_error.clear();
    impl_->snapshot = s; // value copy; the host keeps ownership of its state
    return true;
}
const std::string& DebugViewer::last_snapshot_error() const { return impl_->snapshot_error; }
void DebugViewer::set_body_shape(std::uint32_t id, BodyShape shape) { impl_->shapes[id] = std::move(shape); }
void DebugViewer::set_body_debug_visible(bool visible) { impl_->body_debug_visible = visible; }
void DebugViewer::set_gizmos_visible(bool visible) { impl_->params.show_gizmos = visible; }
void DebugViewer::set_gpu_limit(float percent) { impl_->gpu_limit = std::clamp(percent, 0.f, 100.f); } // ==== gpu load ====
void DebugViewer::set_text_input(bool active) { impl_->text_input = active; impl_->window->set_text_keys(active); }
std::vector<assets::TextKey> DebugViewer::consume_text_keys() { return impl_->window->consume_text_keys(); }
assets::TextClipboard DebugViewer::text_clipboard() { return impl_->window->text_clipboard(); }
void DebugViewer::set_board_trucks_hidden(bool hidden) { impl_->board_trucks_hidden = hidden; }
void DebugViewer::set_player_hidden(bool hidden) { impl_->player_hidden = hidden; }
float DebugViewer::shader_compile_progress() const { return impl_->renderer ? impl_->renderer->shader_compile_progress() : -1.f; } // ==== shader notice ====
void DebugViewer::set_colour_grade(bool enabled) { if (impl_->renderer) impl_->renderer->set_colour_grade_enabled(enabled); }
void DebugViewer::follow(std::optional<std::uint32_t> id) {
    impl_->follow_id = id;
    if (!id) impl_->low_camera = false;
    if (id) impl_->last_follow_id = id;
}
void DebugViewer::set_stream_focus(std::optional<std::array<float, 3>> focus) { impl_->stream_focus_override = focus; }
void DebugViewer::set_replay_stream_focus(std::optional<std::array<Vec3, 2>> points) { impl_->replay_stream_focus = points; }
void DebugViewer::set_gameplay_camera(const render::FreeFlyCamera& camera) {
    impl_->gameplay_camera = camera; impl_->host_gameplay_camera = true; impl_->gameplay_camera_previous.reset();
}
void DebugViewer::set_gameplay_camera_previous(const render::FreeFlyCamera& camera) { impl_->gameplay_camera_previous = camera; }
void DebugViewer::set_other_decks(std::vector<Mat4> boards) { impl_->other_decks = std::move(boards); impl_->other_decks_frame = impl_->presented; }
void DebugViewer::set_follow_speed(float speed) { impl_->follow_speed = std::max(0.f, speed); }
void DebugViewer::set_board_steering(std::array<float,2> radians) { impl_->board_steering=radians; }
void DebugViewer::set_board_wobble(float tilt,float squish) { impl_->board_wobble_tilt=tilt;impl_->board_wobble_squish=squish; }
void DebugViewer::set_board_at_rest(bool at_rest) { impl_->board_at_rest=at_rest; }
std::vector<std::string> DebugViewer::character_joint_names() const { return impl_->character ? impl_->character->skin->joint_names : std::vector<std::string>{}; }
std::vector<std::int32_t> DebugViewer::character_joint_parents() const { return impl_->character ? impl_->character->skin->joint_parents : std::vector<std::int32_t>{}; }
std::vector<Mat4> DebugViewer::character_joint_inverse_bind() const {
    if (!impl_->character) return {};
    return {impl_->character->skin->inverse_bind.begin(), impl_->character->skin->inverse_bind.end()};
}
void DebugViewer::set_character_joint_poses(std::vector<Mat4> poses) {
    // Joints added by replace_character after the host read the joint table ride on their nearest ancestor the host posed.
    if (const auto& c = impl_->character; c && !poses.empty() && poses.size() < c->skin->joint_names.size()) {
        const auto posed = poses.size();
        for (std::size_t j = posed; j < c->skin->joint_names.size(); ++j)
            poses.push_back(ride_on_posed_ancestor(c->skin->joint_parents, j, poses, posed));
    }
    // ==== full characters ==== a skeleton of its own: the game's pose put on its own bones (full_character.hpp)
    impl_->own_rest_poses.clear();
    if (const auto& c = impl_->character; c && c->skin && !c->skin->rest.empty()) {
        impl_->own_rest_poses = poses;
        assets::retarget_full_character_poses(*c->skin, poses);
    }
    impl_->character_poses = std::move(poses);
}
void DebugViewer::set_character_joint_poses_named(const std::vector<Mat4>& poses, const std::vector<std::string>& names) {
    const auto& c = impl_->character;
    if (!c || !c->skin || names.empty()) { set_character_joint_poses(poses); return; }
    const auto& live = c->skin->joint_names;
    const auto& parents = c->skin->joint_parents;
    const auto upper = [](std::string n) { for (auto& ch : n) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch))); return n; };
    auto& map = impl_->pose_map;
    if (impl_->pose_map_names != names || impl_->pose_map_live != live) { // by name, the case aside (one skater's NECK is another's Neck)
        impl_->pose_map_names = names;
        impl_->pose_map_live = live;
        std::vector<std::string> recorded(names.size());
        for (std::size_t i = 0; i < names.size(); ++i) recorded[i] = upper(names[i]);
        const auto find = [&](const std::string& n) -> std::int32_t {
            const auto at = std::find(recorded.begin(), recorded.end(), n);
            return at == recorded.end() ? -1 : static_cast<std::int32_t>(at - recorded.begin());
        };
        map.assign(live.size(), -1);
        for (std::size_t j = 0; j < live.size(); ++j) map[j] = find(upper(live[j]));
    }
    std::vector<Mat4> out(live.size(), Mat4{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1});
    std::vector<char> have(live.size(), 0);
    for (std::size_t j = 0; j < live.size() && j < map.size(); ++j)
        if (map[j] >= 0 && static_cast<std::size_t>(map[j]) < poses.size()) { out[j] = poses[static_cast<std::size_t>(map[j])]; have[j] = 1; }
    // a joint the recording does not have: on its nearest ancestor it has; a root (a helper such as LeftUpLegHlp) on the joint its
    // name helps (LeftUpLeg), else on the hips: never the bind pose at the world's origin (its skin then stretches across the map)
    std::size_t hips = live.size();
    for (std::size_t j = 0; j < live.size() && hips == live.size(); ++j) {
        const auto n = upper(live[j]);
        if (have[j] && (n == "HIPS" || n == "PELVIS" || n == "ROOT")) hips = j;
    }
    for (std::size_t j = 0; j < live.size() && hips == live.size(); ++j) if (have[j]) hips = j;
    for (std::size_t j = 0; j < live.size(); ++j) {
        if (have[j]) continue;
        std::int32_t p = j < parents.size() ? parents[j] : -1;
        for (std::size_t hop = 0; p >= 0 && static_cast<std::size_t>(p) < live.size() && !have[static_cast<std::size_t>(p)] && hop < live.size(); ++hop)
            p = static_cast<std::size_t>(p) < parents.size() ? parents[static_cast<std::size_t>(p)] : -1;
        if (p >= 0 && static_cast<std::size_t>(p) < live.size() && have[static_cast<std::size_t>(p)]) { out[j] = out[static_cast<std::size_t>(p)]; continue; }
        auto base = upper(live[j]);
        for (const char* suffix : {"_HLP", "HLP", "HELPER", "_HELPER"})
            if (base.size() > std::strlen(suffix) && base.ends_with(suffix)) { base.resize(base.size() - std::strlen(suffix)); break; }
        bool placed = false;
        for (std::size_t k = 0; k < live.size(); ++k)
            if (have[k] && k != j && upper(live[k]) == base) { out[j] = out[k]; placed = true; break; }
        if (!placed && hips < live.size()) out[j] = out[hips];
    }
    impl_->own_rest_poses.clear();
    if (!c->skin->rest.empty()) { // ==== full characters ====
        impl_->own_rest_poses = out;
        assets::retarget_full_character_poses(*c->skin, out);
    }
    impl_->character_poses = std::move(out);
}
void DebugViewer::set_character_hand_curl(float radians) { impl_->character_hand_curl = radians; }
std::optional<std::array<float, 3>> DebugViewer::character_lip_prop_tip() const {
    const auto& c = impl_->character;
    if (!c || !c->skin || impl_->character_poses.empty()) return std::nullopt;
    const auto& m = *c;
    const auto& skin = *m.skin;
    if (impl_->lip_prop_model != m.vertices.data() || impl_->lip_prop_vertices != m.vertices.size()) { // a new model: find the part
        impl_->lip_prop_model = m.vertices.data();
        impl_->lip_prop_vertices = m.vertices.size();
        impl_->lip_prop_tip.reset();
        const auto upper = [](std::string s) { for (auto& ch : s) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch))); return s; };
        const auto lip = [&](std::size_t j) {
            if (j >= skin.joint_names.size()) return false;
            const auto n = upper(skin.joint_names[j]);
            return n.find("LIP") != std::string::npos || n.find("MOUTH") != std::string::npos;
        };
        const auto dominant = [&](std::size_t v) {
            std::size_t best = 0; float weight = -1.f;
            for (std::size_t k = 0; k < 4; ++k) if (skin.weights[v][k] > weight) { weight = skin.weights[v][k]; best = skin.joints[v][k]; }
            return best;
        };
        const auto bind_position = [&](std::size_t j) { // the joint's bind position: the inverse bind's inverse (column-major, affine)
            const auto& ib = skin.inverse_bind[j];
            const float a = ib[0], b = ib[4], cc = ib[8], d = ib[1], e = ib[5], f = ib[9], g = ib[2], h = ib[6], i = ib[10];
            const float det = a * (e * i - f * h) - b * (d * i - f * g) + cc * (d * h - e * g);
            if (std::abs(det) < 1e-12f) return std::array<float, 3>{};
            const float s = 1.f / det;
            const float r[3][3] = {{(e * i - f * h) * s, (cc * h - b * i) * s, (b * f - cc * e) * s},
                                   {(f * g - d * i) * s, (a * i - cc * g) * s, (cc * d - a * f) * s},
                                   {(d * h - e * g) * s, (b * g - a * h) * s, (a * e - b * d) * s}};
            std::array<float, 3> out{};
            for (int row = 0; row < 3; ++row) out[static_cast<std::size_t>(row)] = -(r[row][0] * ib[12] + r[row][1] * ib[13] + r[row][2] * ib[14]);
            return out;
        };
        // the parts by the material their vertices carry (the uploaded model's ids: the bundle's own plus a base, so not its names)
        std::map<std::uint32_t, std::vector<std::size_t>> parts;
        if (skin.joints.size() == m.vertices.size() && skin.weights.size() == m.vertices.size())
            for (std::size_t v = 0; v < m.vertices.size(); ++v) parts[m.vertices[v].material].push_back(v);
        static const bool trace = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_LIP_PROP_TRACE") == 0 && v; std::free(v); return on; }();
        for (const auto& [material, part] : parts) {
            std::set<std::size_t> joints;
            std::size_t at_lips = 0;
            for (const auto v : part) { const auto j = dominant(v); joints.insert(j); at_lips += lip(j) && j < skin.inverse_bind.size(); }
            if (trace) {
                std::cout << "LIP_PROP_TRACE material id " << material << ": " << part.size() << " vertices, " << at_lips << " on lip / mouth joints:";
                std::size_t shown = 0;
                for (const auto j : joints) if (shown++ < 6) std::cout << ' ' << (j < skin.joint_names.size() ? skin.joint_names[j] : std::string("?"));
                std::cout << '\n';
            }
            if (impl_->lip_prop_tip || at_lips != part.size()) continue; // every vertex at the lips: a prop held there
            std::array<float, 3> mouth{};
            for (const auto j : joints) { const auto b = bind_position(j); for (std::size_t k = 0; k < 3; ++k) mouth[k] += b[k] / static_cast<float>(joints.size()); }
            std::size_t tip = part.front(); float farthest = -1.f;
            for (const auto v : part) {
                float d2 = 0.f;
                for (std::size_t k = 0; k < 3; ++k) { const float dk = m.vertices[v].position[k] - mouth[k]; d2 += dk * dk; }
                if (d2 > farthest) { farthest = d2; tip = v; }
            }
            const auto& t = m.vertices[tip].position;
            impl_->lip_prop_tip = std::pair{dominant(tip), std::array<float, 3>{t[0], t[1], t[2]}};
            std::cout << "CIGARETTE_SMOKE the lip prop (material id " << material << ", " << part.size() << " vertices on " << joints.size()
                      << " lip joints): its end " << std::sqrt(farthest) * 100.f << " cm from them, on joint " << skin.joint_names[dominant(tip)] << '\n';
        }
    }
    if (!impl_->lip_prop_tip || impl_->lip_prop_tip->first >= impl_->character_poses.size()) return std::nullopt;
    const auto& pose = impl_->character_poses[impl_->lip_prop_tip->first]; // bind space -> world (column-major)
    const auto& b = impl_->lip_prop_tip->second;
    return std::array<float, 3>{pose[0] * b[0] + pose[4] * b[1] + pose[8] * b[2] + pose[12], pose[1] * b[0] + pose[5] * b[1] + pose[9] * b[2] + pose[13],
                                pose[2] * b[0] + pose[6] * b[1] + pose[10] * b[2] + pose[14]};
}
std::size_t DebugViewer::extra_actor_count() const { return impl_->extra_actors.size(); }
// Rigid bundles report one pose slot per body ("body0".."bodyN", no parents, identity binds).
std::vector<std::string> DebugViewer::extra_actor_joint_names(std::size_t i) const {
    const auto& model = *impl_->extra_actors.at(i).model;
    if (model.skin) return model.skin->joint_names;
    std::vector<std::string> names(rigid_body_count(model));
    for (std::size_t b = 0; b < names.size(); ++b) names[b] = "body" + std::to_string(b);
    return names;
}
std::vector<std::int32_t> DebugViewer::extra_actor_joint_parents(std::size_t i) const {
    const auto& model = *impl_->extra_actors.at(i).model;
    return model.skin ? model.skin->joint_parents : std::vector<std::int32_t>(rigid_body_count(model), -1);
}
std::vector<Mat4> DebugViewer::extra_actor_inverse_bind(std::size_t i) const {
    const auto& model = *impl_->extra_actors.at(i).model;
    if (!model.skin) return std::vector<Mat4>(rigid_body_count(model), Mat4{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1});
    return {model.skin->inverse_bind.begin(), model.skin->inverse_bind.end()};
}
std::array<float, 6> DebugViewer::extra_actor_bind_bounds(std::size_t i) const {
    const auto& model = *impl_->extra_actors.at(i).model;
    if (model.vertices.empty()) return {};
    std::array<float, 6> b{1e30f, 1e30f, 1e30f, -1e30f, -1e30f, -1e30f};
    for (const auto& v : model.vertices)
        for (unsigned k = 0; k < 3; ++k) { b[k] = std::min(b[k], v.position[k]); b[3 + k] = std::max(b[3 + k], v.position[k]); }
    return b;
}
std::vector<std::array<float, 6>> DebugViewer::extra_actor_body_bounds(std::size_t i) const {
    const auto& model = *impl_->extra_actors.at(i).model;
    const auto grow = [](std::array<float, 6>& b, const std::array<float, 3>& p) {
        for (unsigned k = 0; k < 3; ++k) { b[k] = std::min(b[k], p[k]); b[3 + k] = std::max(b[3 + k], p[k]); }
    };
    constexpr std::array<float, 6> empty{1e30f, 1e30f, 1e30f, -1e30f, -1e30f, -1e30f};
    if (model.skin) { // a skinned bundle: each vertex in the bounds of the joint that weighs most on it
        const auto& skin = *model.skin;
        std::vector<std::array<float, 6>> out(skin.joint_names.size(), empty);
        if (skin.joints.size() != model.vertices.size() || skin.weights.size() != model.vertices.size()) return {};
        for (std::size_t v = 0; v < model.vertices.size(); ++v) {
            std::size_t best = 0;
            for (std::size_t k = 1; k < 4; ++k) if (skin.weights[v][k] > skin.weights[v][best]) best = k;
            const std::size_t joint = skin.joints[v][best];
            if (joint < out.size()) grow(out[joint], {model.vertices[v].position[0], model.vertices[v].position[1], model.vertices[v].position[2]});
        }
        return out;
    }
    if (model.rigid_bodies.size() != model.vertices.size()) return {};
    std::vector<std::array<float, 6>> out(rigid_body_count(model), empty);
    for (std::size_t v = 0; v < model.vertices.size(); ++v)
        grow(out[model.rigid_bodies[v]], {model.vertices[v].position[0], model.vertices[v].position[1], model.vertices[v].position[2]});
    return out;
}
void DebugViewer::set_extra_actor_poses(std::size_t i, std::vector<Mat4> poses) {
    auto& actor = impl_->extra_actors.at(i);
    if (poses.empty() && actor.poses.empty()) return; // still hidden: its slice already holds the collapsed vertices
    // ==== full characters ==== another player's character: the game's pose put on its own bones (full_character.hpp)
    if (actor.model && actor.model->skin && !actor.model->skin->rest.empty()) assets::retarget_full_character_poses(*actor.model->skin, poses);
    actor.poses = std::move(poses);
    actor.dirty = true;
}
void DebugViewer::set_cas_graphics(const std::array<render::FrameParams::CasGraphic, 5>& graphics) { impl_->cas_graphics = graphics; }
const std::string& DebugViewer::replace_refusal() const { return impl_->replace_refusal; }
bool DebugViewer::replace_character(assets::SkaterModel character, std::vector<assets::MaterialMap> maps, std::optional<assets::SkaterModel> board) { impl_->join_render();
    return impl_->replace_character(std::move(character), std::move(maps), std::move(board));
}
bool DebugViewer::replace_extra_actors(std::vector<ActorSwap> swaps) { impl_->join_render(); // ==== render thread ==== as replace_character: the draw in flight reads what the swap replaces (it did not wait until 2026-12-06)
    return impl_->replace_extra_actors(std::move(swaps)); }
bool DebugViewer::patch_character_maps(std::span<const assets::MaterialMapPatch> patches) { impl_->join_render();
    return impl_->patch_character_maps(patches);
}
DebugViewer::CharacterSwap DebugViewer::load_character_swap(const std::filesystem::path& character, const std::optional<std::filesystem::path>& board,
                                                            const std::optional<std::filesystem::path>& material_maps,
                                                            const std::optional<std::filesystem::path>& native_maps) const {
    // ==== render thread ==== no join: this runs on the pickers' worker threads (Free Play / Swap Skater / Call Skater, Party Play)
    // and reads files alone (load_bundles: any thread); joining from there broke the host's draw order (join_render)
    const auto& o = impl_->options;
    auto b = load_bundles(board, character, material_maps, native_maps, o.world_textures && !model_textures_rgba(), o.game_big_dir);
    if (!b.character) throw std::runtime_error("no character read from " + character.string());
    return CharacterSwap{std::move(*b.character), std::move(b.board), std::move(b.maps)};
}
void DebugViewer::set_shadow_collection(std::string_view name) { impl_->join_render();
    auto& shadows = impl_->retail_shadows;
    if (!shadows) return;
    const auto found = shadows->named.find(name);
    shadows->cascades = found != shadows->named.end() ? found->second : shadows->base;
}
bool DebugViewer::set_character_positions(std::span<const std::array<float, 3>> positions) {
    if (!impl_->character || positions.size() != impl_->character->vertices.size()) return false;
    for (std::size_t i = 0; i < positions.size(); ++i)
        for (unsigned k = 0; k < 3; ++k) impl_->character->vertices[i].position[k] = positions[i][k];
    impl_->cloth_reset = true; // ==== cloth / hair ==== new body shape: the particles start again from their drivers
    impl_->character_hat_scale = 1.f; // ==== cheat codes ==== onion: these positions are as built
    return true;
}

namespace {
// ==== cheat codes ==== onion: a skater model's hat vertices (its "Retail_Hat" materials) rescaled from `from` to `to` times their
// built size in bind space about the hat's own base (its box's bottom centre: up is +y), so the bigger hat grows up and out from its
// brim and stays seated on the head (user, 2026-11-29: "Seat it on the head", over the first version's Head-joint pivot, which left
// it floating above). That point is where it was at any scale, so on / off returns the hat as built. The skin moves it with the
// head. The vertices carry merged material ids: the model's own list starts at the lowest id they use. Returns the vertices moved
// (0: no hat, or nothing to do).
std::size_t rescale_hat(assets::SkaterModel& m, float from, float to) {
    if (from == to || from <= 0.f || to <= 0.f || m.vertices.empty() || m.materials.empty()) return 0;
    std::uint32_t base = m.vertices.front().material;
    for (const auto& v : m.vertices) base = std::min(base, v.material);
    std::vector<bool> hat(m.materials.size());
    bool any = false;
    for (std::size_t i = 0; i < m.materials.size(); ++i) any |= (hat[i] = m.materials[i].name == "Retail_Hat");
    if (!any) return 0;
    const auto is_hat = [&](const assets::SkateVertex& v) {
        const auto local = static_cast<std::size_t>(v.material - base);
        return v.material >= base && local < hat.size() && hat[local];
    };
    std::array<float, 3> lo{INFINITY, INFINITY, INFINITY}, hi{-INFINITY, -INFINITY, -INFINITY};
    for (const auto& v : m.vertices)
        if (is_hat(v))
            for (unsigned k = 0; k < 3; ++k) lo[k] = std::min(lo[k], v.position[k]), hi[k] = std::max(hi[k], v.position[k]);
    if (!(lo[0] <= hi[0])) return 0;
    const std::array<float, 3> p{(lo[0] + hi[0]) * .5f, lo[1], (lo[2] + hi[2]) * .5f}; // the brim's centre
    const float f = to / from;
    std::size_t moved = 0;
    for (auto& v : m.vertices) {
        if (!is_hat(v)) continue;
        for (unsigned k = 0; k < 3; ++k) v.position[k] = p[k] + (v.position[k] - p[k]) * f;
        ++moved;
    }
    return moved;
}
} // namespace

std::optional<float> DebugViewer::character_bind_height() const {
    const auto& I = *impl_;
    if (!I.character || I.character->vertices.empty()) return {};
    const auto& m = *I.character;
    std::uint32_t base = m.vertices.front().material;
    for (const auto& v : m.vertices) base = std::min(base, v.material);
    float lo = INFINITY, hi = -INFINITY;
    for (const auto& v : m.vertices) {
        const auto local = static_cast<std::size_t>(v.material - base);
        if (v.material >= base && local < m.materials.size() && m.materials[local].name == "Retail_Hat") continue;
        lo = std::min(lo, v.position[1]), hi = std::max(hi, v.position[1]);
    }
    if (!(lo < hi)) return {};
    return hi - lo;
}

std::size_t DebugViewer::set_hat_scale(float scale) {
    auto& I = *impl_;
    if (scale <= 0.f) scale = 1.f;
    bool work = I.character && I.character_hat_scale != scale;
    for (const auto& a : I.extra_actors)
        if (a.model) { const auto it = I.actor_hat_scale.find(a.model.get()); if ((it == I.actor_hat_scale.end() ? 1.f : it->second) != scale) { work = true; break; } }
    if (!work) return 0;
    I.join_render(); // the render job reads these vertices
    std::size_t moved = 0;
    if (I.character && I.character_hat_scale != scale) {
        if (const auto n = rescale_hat(*I.character, I.character_hat_scale, scale)) { moved += n; I.cloth_reset = true; }
        I.character_hat_scale = scale;
    }
    for (auto& a : I.extra_actors) {
        if (!a.model) continue;
        auto [it, added] = I.actor_hat_scale.emplace(a.model.get(), 1.f);
        if (it->second != scale) { moved += rescale_hat(*a.model, it->second, scale); it->second = scale; }
    }
    if (moved) for (auto& a : I.extra_actors) a.dirty = true; // re-skin the living world's skaters from the new bind positions
    return moved;
}
void DebugViewer::set_extra_actor_look(std::size_t i, const std::array<float, 3>& red, const std::array<float, 3>& blue, float opacity) { impl_->join_render();
    const auto& actor = impl_->extra_actors.at(i);
    // An instance that is not drawn (no pose) leaves the bundle's shared look alone: a hidden sign-up / far pedestrian of the
    // same model wrote opacity 0 over the one on screen (user play 2026-11-20: the First Thrasher Photo photographer drew
    // only his shadow; two Attiba sign-ups share his model).
    if (actor.poses.empty()) return;
    const auto slot = actor.slot;
    if (slot) impl_->actor_looks[slot - 1] = {red[0], red[1], red[2], 0.f, blue[0], blue[1], blue[2], 0.f, opacity, 0.f, 0.f, 0.f};
}
const std::vector<Mat4>& DebugViewer::extra_actor_poses(std::size_t i) const { return impl_->extra_actors.at(i).poses; }
std::vector<std::array<float, 12>> DebugViewer::extra_actor_looks() const { impl_->join_render(); return impl_->actor_looks; }
void DebugViewer::set_extra_actor_looks(const std::vector<std::array<float, 12>>& looks) { impl_->join_render();
    if (looks.size() == impl_->actor_looks.size()) impl_->actor_looks = looks;
}
std::optional<float> DebugViewer::character_pose_min_y(const std::vector<Mat4>& poses) const {
    if(!impl_->character||poses.size()!=impl_->character->skin->joint_names.size())return {};
    const auto vertices=skin_character_vertices(*impl_->character,poses);
    std::optional<float> minimum;
    for(const auto& vertex:vertices)if(!minimum||vertex.position[1]<*minimum)minimum=vertex.position[1];
    return minimum;
}
std::optional<float> DebugViewer::board_pose_min_y(const TransformSnapshot& snapshot) const {
    if(!impl_->rigid_board)return {};
    std::array<Mat4,7> poses;
    const Mat4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    for(std::size_t i=0;i<7;++i){
        const auto id=impl_->options.board_part_body_ids[i];
        const auto part=std::find_if(snapshot.bodies.begin(),snapshot.bodies.end(),[&](const auto& b){return b.stable_id==id;});
        if(part==snapshot.bodies.end())return {};
        poses[i]=skater_view_projection(identity,*part,snapshot.conventions.quaternion_order,1.f);
    }
    if(impl_->rigid_board->board_rig)poses=board_skin_poses(*impl_->rigid_board->board_rig,poses,impl_->options.board_truck_frames,impl_->options.board_truck_rest_height,impl_->board_steering,0.f,0.f);
    else for(std::size_t i=0;i<7;++i)poses[i]=multiply(poses[i],impl_->options.board_inverse_rest[i]);
    const auto vertices=skin_rigid_vertices(*impl_->rigid_board,poses);std::optional<float> minimum;
    for(const auto& vertex:vertices)if(!minimum||vertex.position[1]<*minimum)minimum=vertex.position[1];
    return minimum;
}
std::optional<std::array<std::array<float, 2>, 2>> DebugViewer::sole_deck_gaps(const std::vector<Mat4>& joints, const TransformSnapshot& snapshot) const {
    const auto& board = impl_->rigid_board; const auto& character = impl_->character;
    if (!board || !board->board_rig || !board->skin || !character || !character->skin || joints.size() != character->skin->joint_names.size()) return {};
    const auto id = impl_->options.board_part_body_ids[6];
    const auto part = std::find_if(snapshot.bodies.begin(), snapshot.bodies.end(), [&](const auto& b) { return b.stable_id == id; });
    if (part == snapshot.bodies.end()) return {};
    Mat4 deck = skater_view_projection(Mat4{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}, *part, snapshot.conventions.quaternion_order, 1.f);
    const float c = std::cos(impl_->board_wobble_tilt), s = std::sin(impl_->board_wobble_tilt); // the draw's deck wobble
    deck = multiply(deck, Mat4{c,s,0,0, -s,c,0,0, 0,0,1,0, 0,0,0,1});
    for (unsigned r = 0; r < 3; ++r) deck[12 + r] += deck[4 + r] * impl_->board_wobble_squish;
    const auto main_joint = [](const assets::SkaterModel& m, std::size_t v) {
        const auto& w = m.skin->weights[v];
        return m.skin->joints[v][static_cast<std::size_t>(std::max_element(w.begin(), w.end()) - w.begin())]; };
    // The deck's top surface in its body space (its skin pose is the body pose), 1 cm cells.
    constexpr int kX = 25, kZ = 91;
    static std::vector<float> top;
    static const void* top_of = nullptr;
    const bool same = std::exchange(top_of, static_cast<const void*>(board->vertices.data())) == board->vertices.data();
    if (!same) top.assign(kX * kZ, -9.f);
    for (std::size_t i = 0; !same && i + 2 < board->indices.size(); i += 3) {
        const std::array<std::uint32_t, 3> t{board->indices[i], board->indices[i + 1], board->indices[i + 2]};
        if (std::max({t[0], t[1], t[2]}) >= board->vertices.size()) continue; // the skater's triangles follow the board's
        if (main_joint(*board, t[0]) != 6 || main_joint(*board, t[1]) != 6 || main_joint(*board, t[2]) != 6) continue;
        const auto& a = board->vertices[t[0]].position; const auto& b = board->vertices[t[1]].position; const auto& d = board->vertices[t[2]].position;
        const float area = (b[0] - a[0]) * (d[2] - a[2]) - (d[0] - a[0]) * (b[2] - a[2]);
        if (std::fabs(area) < 1.e-9f) continue;
        for (int x = 0; x < kX; ++x) for (int z = 0; z < kZ; ++z) {
            const float px = (x - kX / 2) * .01f, pz = (z - kZ / 2) * .01f;
            const float v = ((px - a[0]) * (d[2] - a[2]) - (d[0] - a[0]) * (pz - a[2])) / area;
            const float w = ((b[0] - a[0]) * (pz - a[2]) - (px - a[0]) * (b[2] - a[2])) / area;
            if (v < 0.f || w < 0.f || v + w > 1.f) continue;
            auto& y = top[static_cast<std::size_t>(x * kZ + z)];
            y = std::max(y, a[1] + v * (b[1] - a[1]) + w * (d[1] - a[1]));
        }
    }
    std::array<std::array<float, 2>, 2> gaps{{{9.f, 9.f}, {9.f, 9.f}}};
    const auto skinned = skin_character_vertices(*character, joints);
    std::vector<int> slot(joints.size(), -1); // left ankle, left toe, right ankle, right toe
    for (std::size_t j = 0; j < slot.size(); ++j) {
        std::string n = character->skin->joint_names[j];
        for (auto& ch : n) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        const std::array<std::string_view, 4> names{"leftfoot", "lefttoebase", "rightfoot", "righttoebase"};
        for (int k = 0; k < 4; ++k) if (n == names[static_cast<std::size_t>(k)]) slot[j] = k;
    }
    for (std::size_t i = 0; i < skinned.size(); ++i) {
        const int k = slot[main_joint(*character, i)];
        if (k < 0) continue;
        std::array<float, 3> p{};
        for (unsigned axis = 0; axis < 3; ++axis) for (unsigned r = 0; r < 3; ++r) p[axis] += deck[axis * 4 + r] * (skinned[i].position[r] - deck[12 + r]);
        const int x = static_cast<int>(std::lround(p[0] * 100.f)) + kX / 2, z = static_cast<int>(std::lround(p[2] * 100.f)) + kZ / 2;
        if (x < 0 || x >= kX || z < 0 || z >= kZ || top[static_cast<std::size_t>(x * kZ + z)] < -8.f) continue;
        auto& gap = gaps[static_cast<std::size_t>(k / 2)][static_cast<std::size_t>(k % 2)];
        gap = std::min(gap, p[1] - top[static_cast<std::size_t>(x * kZ + z)]);
    }
    return gaps;
}
std::optional<Mat4> DebugViewer::board_root_bind() const {
    if(!impl_->rigid_board||!impl_->rigid_board->board_rig)return {};
    return impl_->rigid_board->board_rig->bind[6];
}
std::optional<std::uint32_t> DebugViewer::followed() const { return impl_->follow_id; }
const FreeFlyCamera& DebugViewer::camera() const { return impl_->camera; }
void DebugViewer::set_camera(const FreeFlyCamera& c) { impl_->camera = c; }
const CollisionWorld& DebugViewer::collision() const { return *impl_->world; }
bool DebugViewer::has_collision() const { return impl_->world != nullptr; }
void DebugViewer::set_dynamic_props(std::span<const assets::SkateVertex> v, std::span<const std::uint32_t> i, std::size_t casters) { impl_->join_render();
    impl_->renderer->upload_dynamic_props(v, i, casters, std::exchange(impl_->pending_prop_ranges, render::DynamicPropRanges{}));
}
void DebugViewer::set_dynamic_prop_ranges(const render::DynamicPropRanges& r) { impl_->join_render(); impl_->pending_prop_ranges = r; }
bool DebugViewer::update_dynamic_prop_vertices(std::uint32_t first, std::span<const assets::SkateVertex> v) { impl_->join_render(); return impl_->renderer->update_dynamic_prop_vertices(first, v); }
void DebugViewer::set_park_items(const render::FrameParams::ParkItems& items) { impl_->park_items = items; }
void DebugViewer::set_world_skatepark(bool skatepark) { impl_->world_skatepark = skatepark; }
void DebugViewer::hold_collision_changes(std::function<void()> wait) { impl_->collision_readers.push_back(std::move(wait)); }
void DebugViewer::set_dynamic_collision(std::vector<Triangle> t, std::vector<std::pair<std::uint32_t, std::uint32_t>> bodies) { impl_->wait_collision_readers(); impl_->world->set_dynamic(std::move(t), std::move(bodies)); }
void DebugViewer::set_dynamic_collision(std::vector<Triangle> t, std::vector<std::pair<std::uint32_t, std::uint32_t>> bodies, const CollisionWorld::PrebuiltTree* prebuilt) {
    impl_->wait_collision_readers(); impl_->world->set_dynamic(std::move(t), std::move(bodies), prebuilt); }
bool DebugViewer::move_dynamic_collision(std::uint32_t first, std::span<const Triangle> t) { impl_->wait_collision_readers(); return impl_->world->move_dynamic(first, t); }
const assets::SkateMap* DebugViewer::park_model(std::uint64_t arena) const {
    const auto it = impl_->park_models.find(arena);
    return it == impl_->park_models.end() ? nullptr : &it->second;
}
std::optional<std::uint32_t> DebugViewer::park_material_base(std::uint64_t arena) const {
    const auto it = impl_->park_material_bases.find(arena);
    return it == impl_->park_material_bases.end() ? std::nullopt : std::optional<std::uint32_t>(it->second);
}
std::array<float, 2> DebugViewer::park_tint_uv(std::array<float, 3> tint) {
    const auto byte = [](float v) { return std::round(std::clamp(v, 0.f, 1.f) * 255.f); };
    return {byte(tint[0]) + 256.f * byte(tint[1]), byte(tint[2])};
}
std::optional<std::uint32_t> DebugViewer::decoration_material_base() const { return impl_->decoration_material_base; }
std::optional<std::uint32_t> DebugViewer::decoration_tree_material() const { return impl_->decoration_tree_material; }
void DebugViewer::set_decorations(std::span<const assets::SkateVertex> v, std::span<const std::uint32_t> i,
                                  std::span<const render::DecorationPart> parts) {
    impl_->join_render();
    impl_->renderer->upload_decorations(v, i, parts);
}
const DebugViewer::MissionHull* DebugViewer::mission_hull(std::string_view group) const {
    const auto it = impl_->mission_hulls.find(group);
    return it == impl_->mission_hulls.end() ? nullptr : &it->second;
}
std::optional<std::uint32_t> DebugViewer::dropper_material_base(const std::string& name) const {
    const auto it = impl_->dropper_material_bases.find(name);
    return it == impl_->dropper_material_bases.end() ? std::nullopt : std::optional<std::uint32_t>(it->second);
}
const std::vector<assets::SkateRail>& DebugViewer::map_rails() const { return impl_->map_rails; }
const std::vector<assets::SkateExtension>& DebugViewer::map_grind_extensions() const { return impl_->map_grind_extensions; }
DebugViewer::MouseInput DebugViewer::mouse_input() const {
    MouseInput in;
    if (!impl_->window || !impl_->renderer) return in;
    const auto m = impl_->window->mouse();
    const auto hwnd = static_cast<HWND>(impl_->window->native().hwnd);
    in.focused = hwnd && GetForegroundWindow() == hwnd;
    in.left = m.left;
    in.middle = m.middle;
    in.right = m.right;
    in.wheel = impl_->host_wheel;
    in.look_dx = impl_->host_look_dx;
    in.look_dy = impl_->host_look_dy;
    in.window_size = {static_cast<float>(impl_->window->width()), static_cast<float>(impl_->window->height())}; // ==== TAS tools ====
    if (m.inside && in.focused) in.window_pointer = std::array<float, 2>{static_cast<float>(m.x), static_cast<float>(m.y)};
    const auto internal = impl_->renderer->render_extent();
    if (m.inside && in.focused && internal.width && internal.height) {
        // the window pixel -> the drawn image (bars excluded) -> UI units (720 high, the image's width at that scale)
        if (const auto px = output_to_internal(static_cast<float>(m.x), static_cast<float>(m.y), impl_->renderer->presented_rect(), internal)) {
            const float s = 720.f / static_cast<float>(internal.height);
            in.pointer = std::array<float, 2>{px->first * s, px->second * s};
        }
    }
    return in;
}
bool DebugViewer::key_pressed(int vk) const { return impl_->window->key_pressed(vk); }
bool DebugViewer::key_down(int vk) const { return impl_->window->key_down(vk); }
bool DebugViewer::take_key_press(int vk) { return impl_->window->take_key_press(vk); }
void DebugViewer::set_status(std::string s) { impl_->status = std::move(s); }
void DebugViewer::set_presentation_clock(std::uint32_t frame, float fraction) { impl_->presentation_clock = std::pair{frame, fraction}; }
void DebugViewer::set_user_exposure(float scale) { if (std::isfinite(scale) && scale > 0.f) impl_->params.user_exposure = scale; }
void DebugViewer::set_max_frame_rate(float fps) {
    impl_->options.max_frame_rate = std::isfinite(fps) && fps > 0.f ? fps : 0.f;
    impl_->frame_cap_on = true; // a cap chosen in the menu is on (F3 can still switch it off)
    impl_->pace_deadline = {};
}
float DebugViewer::max_frame_rate() const { return impl_->options.max_frame_rate; }
void DebugViewer::set_vsync(bool on) { // ==== vsync switch ====
    impl_->options.vsync = on;
    if (impl_->renderer) impl_->renderer->set_vsync(on);
}
bool DebugViewer::vsync() const { return impl_->renderer ? impl_->renderer->vsync() : impl_->options.vsync; }
void DebugViewer::set_render_resolution(const render::RenderResolution& r) { // ==== resolution ====
    impl_->options.resolution = r;
    if (impl_->renderer) impl_->renderer->set_resolution(r);
}
std::array<std::uint32_t, 2> DebugViewer::output_size() const {
    return impl_->renderer ? std::array<std::uint32_t, 2>{impl_->renderer->width(), impl_->renderer->height()} : std::array<std::uint32_t, 2>{};
}
std::uint32_t DebugViewer::msaa_samples() const { return impl_->renderer ? impl_->renderer->msaa_samples() : 1u; }
std::uint32_t DebugViewer::max_msaa_samples() const { return impl_->renderer ? impl_->renderer->max_msaa_samples() : 1u; }
bool DebugViewer::renderer_has_msaa(const std::shared_ptr<void>& carried, std::uint32_t requested) {
    const auto renderer = std::static_pointer_cast<VulkanRenderer>(carried);
    return !renderer || renderer->effective_msaa(requested) == renderer->msaa_samples();
}
void DebugViewer::set_killed_it_effect(const std::array<std::array<float, 4>, 3>& rows, float mix) {
    impl_->params.killed_it_rows = rows;
    impl_->params.killed_it_mix = std::isfinite(mix) ? std::clamp(mix, 0.f, 1.f) : 0.f;
}
void DebugViewer::upload_ui_textures(std::span<const assets::SkateTexture> textures) { impl_->join_render(); impl_->renderer->upload_ui_textures(textures); }
void DebugViewer::set_screen_blur(const render::ScreenBlur& blur) { impl_->screen_blur = blur; }
void DebugViewer::set_world_ribbons(std::vector<RibbonVertex> vertices, std::vector<RibbonBatch> batches) { impl_->ribbon_vertices = std::move(vertices); impl_->ribbon_batches = std::move(batches); }
void DebugViewer::set_particles(std::vector<RibbonVertex> vertices, std::vector<RibbonBatch> batches) { impl_->particle_vertices = std::move(vertices); impl_->particle_batches = std::move(batches); }
void DebugViewer::set_decoration_cards(std::vector<RibbonVertex>& vertices, std::vector<RibbonBatch>& batches) { impl_->card_vertices.swap(vertices); impl_->card_batches.swap(batches); }
void DebugViewer::set_park_gizmo(std::vector<RibbonVertex> vertices) { impl_->park_gizmo = std::move(vertices); }
void DebugViewer::set_ribbon_splines(std::vector<SplineBlock> blocks) { impl_->ribbon_splines = std::move(blocks); }
void DebugViewer::set_neon_paths(std::vector<NeonPath> paths) { impl_->neon_paths = std::move(paths); }
void DebugViewer::set_park_labels(std::vector<LabelVertex> vertices) { impl_->park_labels = std::move(vertices); }
void DebugViewer::set_ui_frame(std::vector<UiVertex> vertices, std::vector<UiBatch> batches) { impl_->ui_vertices = std::move(vertices); impl_->ui_batches = std::move(batches); }
// ---- ==== TAS tools ==== (HOST) "Beside" and "Pop out" (docs/TAS.md)
void DebugViewer::set_window_layout(std::optional<std::array<float, 4>> game_area, std::vector<UiVertex> vertices, std::vector<UiBatch> batches,
                                    std::array<float, 4> clear) {
    auto& I = *impl_;
    I.window_game_area = game_area;
    I.window_ui_vertices = std::move(vertices);
    I.window_ui_batches = std::move(batches);
    I.window_clear = clear;
    if (I.renderer) I.renderer->set_present_area(game_area.value_or(std::array<float, 4>{0.f, 0.f, 1.f, 1.f}));
}
bool DebugViewer::open_tool_window(const std::wstring& title, int width, int height, std::optional<std::array<int, 4>> at) {
    auto& I = *impl_;
    if (I.tool_window && I.tool_window->is_open()) return true;
    close_tool_window();
    if (!I.renderer) return false;
    try {
        I.tool_window = std::make_unique<Win32Window>(title, width, height, !I.options.hidden);
        I.tool_window->set_ends_game(false);
        if (at && (*at)[2] > 100 && (*at)[3] > 60) { // where it was, while that is still on a monitor
            const RECT r{(*at)[0], (*at)[1], (*at)[0] + (*at)[2], (*at)[1] + (*at)[3]};
            if (MonitorFromRect(&r, MONITOR_DEFAULTTONULL))
                SetWindowPos(static_cast<HWND>(I.tool_window->native().hwnd), nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
        }
    } catch (const std::exception& e) {
        std::cout << "TOOL_WINDOW not made: " << e.what() << '\n';
        I.tool_window.reset();
        return false;
    }
    I.join_render(); // (no draw in flight while the renderer takes the window)
    if (!I.renderer->set_aux_window(I.tool_window->native())) {
        std::cout << "TOOL_WINDOW the renderer cannot present to it\n";
        I.tool_window.reset();
        return false;
    }
    return true;
}
void DebugViewer::close_tool_window() {
    auto& I = *impl_;
    if (!I.tool_window) return;
    I.join_render();
    if (I.renderer) I.renderer->clear_aux_window();
    I.tool_window.reset();
    I.aux_ui_vertices.clear();
    I.aux_ui_batches.clear();
}
bool DebugViewer::tool_window_open() const { return impl_->tool_window && impl_->tool_window->is_open(); }
std::optional<std::array<int, 4>> DebugViewer::tool_window_rect() const {
    if (!tool_window_open()) return std::nullopt;
    RECT r{};
    if (!GetWindowRect(static_cast<HWND>(impl_->tool_window->native().hwnd), &r) || IsIconic(static_cast<HWND>(impl_->tool_window->native().hwnd))) return std::nullopt;
    return std::array<int, 4>{r.left, r.top, r.right - r.left, r.bottom - r.top};
}
void DebugViewer::set_tool_window_ui(std::vector<UiVertex> vertices, std::vector<UiBatch> batches, std::array<float, 4> clear) {
    impl_->aux_ui_vertices = std::move(vertices);
    impl_->aux_ui_batches = std::move(batches);
    impl_->aux_clear = clear;
}
DebugViewer::ToolWindowInput DebugViewer::tool_window_input() {
    ToolWindowInput in;
    auto* w = impl_->tool_window.get();
    if (!w || !w->is_open()) return in;
    const auto m = w->mouse();
    const auto hwnd = static_cast<HWND>(w->native().hwnd);
    in.focused = hwnd && GetForegroundWindow() == hwnd;
    in.size = {static_cast<float>(w->width()), static_cast<float>(w->height())};
    in.left = m.left;
    in.middle = m.middle;
    in.right = m.right;
    in.wheel = w->consume_wheel();
    if (m.inside) in.pointer = std::array<float, 2>{static_cast<float>(m.x), static_cast<float>(m.y)};
    return in;
}
bool DebugViewer::tool_window_key_down(int vk) const { return impl_->tool_window && impl_->tool_window->key_down(vk); }
bool DebugViewer::tool_window_take_key_press(int vk) { return impl_->tool_window && impl_->tool_window->take_key_press(vk); }
void DebugViewer::set_tool_window_text_input(bool on) { if (impl_->tool_window) impl_->tool_window->set_text_keys(on); }
std::vector<assets::TextKey> DebugViewer::consume_tool_window_text_keys() { return impl_->tool_window ? impl_->tool_window->consume_text_keys() : std::vector<assets::TextKey>{}; }
assets::TextClipboard DebugViewer::tool_window_clipboard() { return impl_->tool_window ? impl_->tool_window->text_clipboard() : assets::TextClipboard{}; }
void DebugViewer::set_preview_visible(bool value){impl_->preview_visible=value;}
bool DebugViewer::character_pose_ready() const {return !impl_->character || impl_->character_poses.size()==impl_->character->skin->joint_names.size();}
std::optional<render::GlowPaintHit> DebugViewer::pick_paint_texture(const render::Ray& ray) const {
    return impl_->glow_picker->pick(ray);
}
void DebugViewer::request_screenshot(std::filesystem::path p) { impl_->pending_screenshot = std::move(p); }
void DebugViewer::set_offline_render(double frame_seconds, std::function<void(const render::Capture&)> sink, bool without_ui) {
    impl_->offline_frame_seconds = frame_seconds > 0.0 ? frame_seconds : 0.0;
    impl_->frame_sink = frame_seconds > 0.0 ? std::move(sink) : std::function<void(const render::Capture&)>{};
    impl_->sink_without_ui = without_ui;
    impl_->offline_stream_gave_up.reset();
}
void DebugViewer::request_capture(std::function<void(const render::Capture&)> done, bool without_ui, bool reflect_cube) {
    impl_->pending_capture = std::move(done);
    impl_->capture_without_ui = without_ui;
    impl_->capture_cube = reflect_cube;
}
// ==== baked reflections ====
void DebugViewer::set_map_view(render::MapView view) { impl_->params.map_view = view; }
bool DebugViewer::world_stream_settled() const {
    if (!impl_->world_textures) return true;
    const auto owed = impl_->world_textures->stats();
    return owed.pending_loads == 0 && owed.loaded_cells >= owed.wanted_cells && impl_->renderer->streamed_texture_stats().queued == 0;
}
void DebugViewer::set_reflection_probes(const std::string& file) { if (impl_->renderer) impl_->renderer->set_reflection_probes(file); }
bool DebugViewer::world_shaders_final() const { return !impl_->renderer || impl_->renderer->map_shaders_final(); }
void DebugViewer::set_photo_frame(std::optional<PhotoFrame> photo) { impl_->photo_frame = std::move(photo); } // ==== skater photo ====
void DebugViewer::keep_scene_for_export(bool on) { impl_->keep_export = on; } // ==== Cosmetic Builder ====
bool DebugViewer::export_posed_obj(const std::filesystem::path& dir, bool board, bool character) const {
    const auto& I = *impl_;
    if (!I.export_model || !I.live_map) return false;
    const auto& m = *I.export_model;
    const std::size_t board_size = I.rigid_board ? I.rigid_board->vertices.size() : 0;
    const std::size_t end = std::min(I.player_vertex_end, I.posed_board.size());
    if (end == 0 || end > m.vertices.size()) return false;
    const auto offset = static_cast<std::uint32_t>(I.live_map->materials.size()); // posed_board's GPU ids: the map's materials first
    std::error_code ec;
    skate3::io::create_directories(dir, ec);
    skate3::io::ofstream obj(dir / "model.obj"), mtl(dir / "model.mtl");
    if (!obj || !mtl) return false;
    obj << "# Skate 3 CE: the posed " << (board ? "board" : "") << (board && character ? " and " : "") << (character ? "skater" : "")
        << ", world space (y up)\nmtllib model.mtl\n";
    for (std::size_t i = 0; i < end; ++i) {
        const auto& v = I.posed_board[i];
        obj << "v " << v.position[0] << ' ' << v.position[1] << ' ' << v.position[2] << '\n';
    }
    for (std::size_t i = 0; i < end; ++i) obj << "vt " << I.posed_board[i].uv[0] << ' ' << 1.f - I.posed_board[i].uv[1] << '\n';
    for (std::size_t i = 0; i < end; ++i) {
        const auto& v = I.posed_board[i];
        obj << "vn " << v.normal[0] << ' ' << v.normal[1] << ' ' << v.normal[2] << '\n';
    }
    std::map<std::uint32_t, std::vector<std::array<std::uint32_t, 3>>> groups; // merged material (one-based) -> triangles
    for (std::size_t k = 0; k + 2 < m.indices.size(); k += 3) {
        const std::array<std::uint32_t, 3> tri{m.indices[k], m.indices[k + 1], m.indices[k + 2]};
        bool keep = true;
        for (const auto i : tri) keep = keep && i < end && ((board && i < board_size) || (character && i >= board_size));
        if (!keep) continue;
        const auto gpu = I.posed_board[tri[0]].material;
        groups[gpu > offset ? gpu - offset : 0].push_back(tri);
    }
    if (groups.empty()) return false;
    std::set<std::uint32_t> written;
    for (const auto& [id, tris] : groups) {
        obj << "usemtl m" << id << '\n';
        for (const auto& t : tris) {
            obj << 'f';
            for (const auto i : t) obj << ' ' << i + 1 << '/' << i + 1 << '/' << i + 1;
            obj << '\n';
        }
        mtl << "newmtl m" << id << '\n' << "Kd 1 1 1\n";
        if (id == 0 || id > m.materials.size()) continue;
        const auto& mat = m.materials[id - 1];
        mtl << "# " << mat.name << " alpha_mode " << mat.alpha_mode << " alpha_cutoff " << mat.alpha_cutoff << '\n';
        const std::uint32_t albedo = blend_export::model_albedo(m, mat); // else the native path's first input with a picture (its base)
        if (!albedo) {
            std::cout << "COSMETIC_EXPORT " << mat.name << ": no colour texture (albedo " << mat.albedo << ", native " << mat.native_params
                      << ", params " << mat.params << ", " << m.textures.size() << " textures)\n";
            continue;
        }
        const auto& tex = m.textures[albedo - 1];
        if (tex.rgba.size() < std::size_t(tex.width) * tex.height * 4 || !tex.width || !tex.height) continue;
        const std::string file = "tex" + std::to_string(albedo) + ".png";
        mtl << "map_Kd " << file << '\n'; // (an opaque part's alpha is its gloss, not coverage: no map_d)
        if (mat.alpha_mode) mtl << "map_d " << file << '\n';
        if (written.insert(albedo).second) render::write_png_rgba(dir / file, tex.rgba, tex.width, tex.height);
    }
    return true;
}
void DebugViewer::blend_export_frame() { // ==== blend export ====
    auto& I = *impl_;
    if (!I.blend_recorder) return;
    try {
        I.renderer->mark_drawn_world(I.blend_drawn_opaque, I.blend_drawn_blend);
        const std::size_t player_end = std::min(I.player_vertex_end, I.posed_board.size()); // the board, then the character
        const auto& k1 = I.params.skate2_fog_k1; const auto& fc = I.params.skate2_fog_colour; // Skate 2's fog at the camera (its city only)
        const std::array<float, 7> fog{k1[0], k1[1], k1[2], fc[0], fc[1], fc[2], fc[3]};
        I.blend_recorder->commit(std::span<const assets::SkateVertex>(I.posed_board.data(), player_end), I.params.world_exposure * I.params.user_exposure,
                                 I.params.skate2_environment ? &fog : nullptr);
    } catch (const std::exception& e) { // the export stops here; the video goes on
        I.blend_failed = "frame " + std::to_string(I.blend_recorder->frames()) + ": " + e.what();
        std::cout << "BLEND_EXPORT stopped at " << I.blend_failed << '\n';
        I.blend_recorder.reset();
    }
}
std::vector<std::string> DebugViewer::finish_blend_export(unsigned fps, unsigned width, unsigned height, const std::string& name,
                                                          const std::filesystem::path& blender) {
    auto& I = *impl_;
    if (!I.blend_failed.empty()) throw std::runtime_error("the export stopped at " + I.blend_failed);
    if (!I.blend_recorder) throw std::runtime_error("nothing was recorded for the export (no map was loaded with --export-blend)");
    if (!I.blend_recorder->frames()) throw std::runtime_error("no frame was recorded for the export");
    I.join_render();
    blend_export::Recorder::Scene scene{fps, width, height, name, I.options.map.stem().string(), std::nullopt};
    if (I.skate2_sun_now || I.skate1_sun || I.retail_shadows) { const Vec3 s = I.world_sun(); scene.sun = std::array<float, 3>{s.x, s.y, s.z}; }
    auto lines = I.blend_recorder->finish(scene, I.blend_drawn_opaque, I.blend_drawn_blend);
    lines.push_back(blend_export::assemble(I.blend_recorder->dir(), name, blender).string());
    return lines;
}
void DebugViewer::set_replay_look(std::optional<ReplayLook> look) { impl_->replay_look = std::move(look); } // ==== replay-camera-menu ====
void DebugViewer::set_cameraman(bool on) { impl_->cameraman = on; } // ==== cameraman ====
void DebugViewer::set_replay_fx(std::optional<render::FrameParams::ReplayFx> fx) { impl_->replay_fx = fx; } // ==== replay studio ====
void DebugViewer::set_host_bloom(float medium, float fine) { impl_->host_bloom_medium = medium; impl_->host_bloom_fine = fine; } // ==== Realistic Mod ====
void DebugViewer::set_host_lens(float lens_fov, float distortion, float fisheye) { impl_->host_lens = {lens_fov, distortion, fisheye}; } // ==== Realistic Mod ====
void DebugViewer::set_replay_fx_textures(const assets::SkateTexture* lut, const assets::SkateTexture* overlay) {
    if (impl_->renderer) impl_->renderer->set_replay_fx_textures(lut, overlay);
}
void DebugViewer::set_zombie_look(bool on) { impl_->zombie_look = on; } // ==== cheat codes ====
void DebugViewer::set_hom_bail(std::optional<HomBail> bail) { impl_->hom_bail = std::move(bail); } // ==== Hall of Meat ====
void DebugViewer::set_hom_skeleton(std::shared_ptr<const assets::SkaterModel> model, std::uint32_t texture) {
    if (model && (!model->skin || !model->native_frames)) throw std::invalid_argument("Hall of Meat bones without a native skin");
    impl_->hom_skeleton = std::move(model);
    impl_->hom_skeleton_texture = texture;
    impl_->hom_joint_map.clear();
}
void DebugViewer::set_presentation_held(bool held) { impl_->presentation_held = held; }
float DebugViewer::render_aspect() const { impl_->join_render();
    const auto e = impl_->renderer->render_extent();
    return e.height ? static_cast<float>(e.width) / static_cast<float>(e.height) : 16.f / 9.f;
}
void DebugViewer::update_ui_texture(std::uint32_t slot, const assets::SkateTexture& texture) { impl_->join_render(); impl_->renderer->update_ui_texture(slot, texture); }
void DebugViewer::request_close() { impl_->join_render(); impl_->window->close(); }
std::uint64_t DebugViewer::presented_frames() const { return impl_->presented; }
std::optional<std::array<float, 3>> DebugViewer::body_position(std::uint32_t stable_id) const {
    if (const BodyTransform* b = impl_->body(stable_id)) return std::array<float, 3>{b->position[0], b->position[1], b->position[2]};
    return std::nullopt;
}
double DebugViewer::frames_per_second() const { return impl_->fps; }
std::uint64_t DebugViewer::validation_messages() const { impl_->join_render(); return impl_->renderer->validation_messages(); }

} // namespace skate3::viewer

