#pragma once
// ==== Create-A-Skater ==== the set's skater assembled from the game's own part data (assets/cas_parts.hpp) and swapped in place
// (DebugViewer::replace_character), as TU3 builds the CAS character from its components: part models (RX2) and material
// textures read from data/content/createacharacter.big, native banks built per part, morphs applied to the live positions.
// Parts, textures and banks are cached for the session; a build runs on a worker thread; a morph-only change (same parts)
// gives new positions at once (DebugViewer::set_character_positions). Replaces tools/cas/cas_build.py for the set.
#include "skate3/assets/face_hair.hpp"
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/local_cas_graphics.hpp"
#include "skate3/assets/custom_cosmetics.hpp"
#include "skate3/assets/full_character.hpp"
#include "skate3/assets/foreign_cosmetics.hpp"
#include "skate3/assets/griptape.hpp"
#include "skate3/assets/ropa.hpp"
#include "skate3/assets/xenos_texture.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>
#include <filesystem>
#include <functional>
#include <future>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace skate3::viewer::host {

class CasLiveSkater {
public:
    // CasSession::profile_text: the parts (after CASAssembler::Correct), morphs, tints and stamps.
    struct Request {
        struct Part {
            std::string slot;
            std::uint64_t asset = 0, material = 0;
            // ==== body base ==== (HOST) the game of the skater's body (its head's) and its gender: how a part of another game is fitted
            // to it (geometry()); parse() sets them on every part
            assets::CosmeticSource body = assets::CosmeticSource::skate3;
            bool female = false;
        };
        struct Stamp {
            std::uint64_t material = 0;
            std::array<float, 4> placement{};
            int zone = 0;
            std::string local_png, file_revision;
        };
        std::vector<Part> parts;                                            // CasSession slot order
        assets::CasMorphValues morphs;
        std::map<std::string, std::array<std::array<float, 3>, 2>> tints;  // by slot
        std::map<std::string, bool> whole;                                  // by slot: the tint multiplies the whole item (HOST)
        std::map<std::string, Stamp> stamps;                                // by slot
        std::map<std::string, std::vector<Stamp>> tattoos;                  // ==== tattoos ==== (HOST) by slot: the zone's other tattoos
        // ==== Custom Cosmetics meshes ==== (HOST) a top with its own shape: the bare torso whose uncovered skin shows (by slot)
        struct Skin { std::uint64_t asset = 0, material = 0; };
        std::map<std::string, Skin> skins;
        // ==== full characters ==== (HOST, full_character.hpp) the "character" line: the skater is that character's glb (0: none). The
        // parts stay listed: the board is built from them, and the character's look falls back to them where it cannot be built.
        std::uint64_t character = 0;
        assets::FaceHairLook face; // ==== face hair ==== (HOST) the head's brow colour and facial hair style (tint lines FaceBrow / FaceHair_<style>)
        assets::GripLook grip; // ==== griptape ==== (HOST) tint lines GripColour / GripGraphic_<material>, the stamp_png line GripGraphic
        // ==== moving grip ==== Edit Skater's CasSession::FeState::grip_still (set by the host after parse, never in the profile text): a
        // moving grip picture painted still while the sticks move it, so each step is an in-place repaint (retinted) and no new player
        bool grip_still = false;
        bool male = true;
        std::uint64_t revision = 0; // CasSession::revision it was made from (the host's shown_revision once displayed)
        std::string key; // everything but the morphs: equal keys = same parts, materials, tints and stamps
        std::string shape_key; // ==== hex colours ==== everything but the morphs and tints (equal: a recolour only, retinted())
    };
    static Request parse(std::string_view profile) {
        Request r;
        std::istringstream in{std::string(profile)};
        std::ostringstream key, shape;
        bool gripped = false;
        const auto hex = [](const std::string& s) { return static_cast<std::uint64_t>(std::stoull(s, nullptr, 16)); };
        for (std::string line; std::getline(in, line);) {
            std::vector<std::string> f;
            std::istringstream cells(line);
            for (std::string c; std::getline(cells, c, '\t');) f.push_back(c);
            if (f.empty()) continue;
            if (f[0] == "select" && f.size() >= 4) { r.parts.push_back({f[1], hex(f[2]), hex(f[3])}); key << line << '\n'; shape << line << '\n'; }
            else if (f[0] == "scalar" && f.size() >= 3 && f[1].starts_with("morphs.")) {
                const auto name = f[1].substr(7);
                const float v = std::stof(f[2]);
                r.morphs.targets[name] = v;
                if (name == "fat") r.morphs.fat = v;
                if (name == "thin") r.morphs.thin = v;
            } else if (f[0] == "tint" && f.size() >= 4 && f[1].starts_with("Face")) { // ==== face hair ==== a change rebuilds the head's maps
                std::array<float, 3> c{};
                if (sscanf_s(f[2].c_str(), "%f,%f,%f", &c[0], &c[1], &c[2]) == 3) {
                    if (f[1] == "FaceBrow") r.face.brow = c;
                    else if (f[1] == "FaceBeard") r.face.beard = c; // (user 2026-12-10) the game's beard in a colour of its own
                    else if (f[1].starts_with("FaceHair_") && assets::find_face_hair_style(f[1].substr(9))) { r.face.style = f[1].substr(9); r.face.style_colour = c; }
                }
                key << line << '\n'; shape << line << '\n';
            } else if ((f[0] == "tint" && f.size() >= 4 && f[1].starts_with("Grip")) || (f[0] == "stamp_png" && f.size() >= 10 && f[1] == "GripGraphic")) {
                // ==== griptape ==== drawn in place (retinted); the first of them and the last one gone build the board again
                if (f[1] == "GripColour") {
                    std::array<float, 3> c{};
                    if (sscanf_s(f[2].c_str(), "%f,%f,%f", &c[0], &c[1], &c[2]) == 3) {
                        for (auto& v : c) v = v >= 0.f && v <= 1.f ? v : 0.f;
                        r.grip.colour = c;
                    }
                } else {
                    std::array<float, 4> at = assets::GripGraphic::start;
                    const bool png = f[0] == "stamp_png";
                    if (png) for (std::size_t k = 0; k < 4; ++k) at[k] = std::stof(f[3 + k]);
                    else sscanf_s((f[2] + ',' + f[3]).c_str(), "%f,%f,%f,%f", &at[0], &at[1], &at[2], &at[3]);
                    assets::GripGraphic g;
                    g.placement = assets::checked_grip_placement(at, true); // (Unlimited's placement too)
                    if (png) g.local_png = f[8], r.grip.file_revision = f[9];
                    else if (f[1].starts_with("GripGraphic_")) g.material = std::strtoull(f[1].c_str() + 12, nullptr, 16);
                    r.grip.graphic = assets::parse_grip_graphic(assets::grip_graphic_text(g)); // (checked as the record's is)
                }
                key << line << '\n';
                if (!gripped) shape << "Grip\n";
                gripped = true;
            } else if (f[0] == "tint" && f.size() >= 4) {
                auto& t = r.tints[f[1]];
                for (int k = 0; k < 2; ++k) sscanf_s(f[2 + k].c_str(), "%f,%f,%f", &t[k][0], &t[k][1], &t[k][2]);
                if (f.size() >= 5 && f[4] == "whole") r.whole[f[1]] = true; // ==== hex colours ==== (CasSession's profile text)
                key << line << '\n';
            } else if ((f[0] == "stamp" && f.size() >= 8) || (f[0] == "stamp_png" && f.size() >= 10)) {
                Request::Stamp read{hex(f[2]), {std::stof(f[3]), std::stof(f[4]), std::stof(f[5]), std::stof(f[6])}, std::stoi(f[7]), {}, {}};
                if (f[0] == "stamp_png") { read.local_png = f[8]; read.file_revision = f[9]; }
                // ==== tattoos ==== (HOST) the last stamp line of a part is its stamp; an earlier one of the same tattoo zone is another
                // tattoo there (CasSession::profile_text writes a zone's other tattoos first)
                if (const auto had = r.stamps.find(f[1]); had != r.stamps.end() && had->second.zone == read.zone && (read.zone == 1 || read.zone == 2))
                    r.tattoos[f[1]].push_back(std::move(had->second));
                auto& stamp = r.stamps[f[1]];
                stamp = std::move(read);
                static const bool trace_stamps = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_CAS_TRACE") == 0 && e; std::free(e); return on; }();
                if (trace_stamps) std::cout << "CAS_TRACE stamp " << f[1] << " material " << f[2] << " zone " << f[7] << '\n'; // diagnostic: which part a stamp decorates
                key << line << '\n'; shape << line << '\n';
            } else if (f[0] == "male" && f.size() >= 2) { r.male = f[1] != "0"; key << line << '\n'; shape << line << '\n'; }
            else if (f[0] == "skin" && f.size() >= 4) { r.skins[f[1]] = {hex(f[2]), hex(f[3])}; key << line << '\n'; shape << line << '\n'; }
            else if (f[0] == "character" && f.size() >= 2) { // ==== full characters ==== (HOST) the skater is this character's glb
                if (const auto id = assets::parse_full_character(f[1])) { r.character = *id; key << line << '\n'; shape << line << '\n'; }
            }
        }
        // ==== body base ==== the body's game (its head's) and the gender, on every part
        auto body = assets::CosmeticSource::skate3;
        for (const auto& p : r.parts) if (p.slot == "Rostral") body = assets::foreign_model_source(p.asset);
        for (auto& p : r.parts) { p.body = body; p.female = !r.male; }
        r.key = key.str();
        r.shape_key = shape.str();
        return r;
    }
    struct Built { assets::SkaterModel model; std::vector<assets::MaterialMap> maps; std::string key; std::uint64_t revision = 0; };

    // createacharacter: the game's data/content/createacharacter.big; game_data: a data folder holding big/db.big and
    // big/shaders_final.big (the bank inputs); repo_private: the checkout's private/.
    // ==== DLC ==== the parts come from the process-wide assets::cas_sources() (that big plus the installed DLC packs, the
    // newest cas_db TU3 picks: cas_sources.hpp), the same database Edit Skater's part list is built from.
    bool open(const std::filesystem::path& createacharacter, const std::filesystem::path& game_data, const std::filesystem::path& repo_private) {
        assets::set_cas_createacharacter(createacharacter);
        return open(assets::cas_sources(), game_data, repo_private);
    }
    bool open(std::shared_ptr<const assets::CasSources> sources, const std::filesystem::path& game_data, const std::filesystem::path& repo_private) {
        try {
            if (!sources || !sources->db) throw std::runtime_error("no cas_db recipe (createacharacter.big not found or unreadable)");
            sources_ = std::move(sources);
            db_ = sources_->db;
            banks_ = assets::load_cas_bank_context(game_data, repo_private);
            std::cout << "CAS_PARTS " << cdb()->models.size() << " models, " << cdb()->materials.size() << " materials from "
                      << sources_->archives.front()->path().string() << " + " << sources_->archives.size() - 1 << " DLC packs\n";
            return true;
        } catch (const std::exception& e) {
            std::cout << "CAS_PARTS unavailable: " << e.what() << '\n';
            sources_.reset(); db_.reset(); banks_.reset();
            return false;
        }
    }
    bool ready() const { return db_ && banks_; }
    // ==== full characters ==== (HOST, full_character.hpp) the game's default skater of a gender as profile text (main.cpp
    // default_recipe_text): the skeleton a character's glb stands on (its joints, their binds). Set by the host when it opens this.
    std::function<std::optional<std::string>(bool female)> default_profile;
    // ==== full characters ==== the game's skater a character of that gender stands on (composed once; online_items.hpp builds another
    // player's character on it). Throws when the game data has none.
    std::shared_ptr<const assets::SkaterModel> full_character_skeleton(bool female) { return character_reference(female); }
    const assets::CasBankContext* banks() const { return banks_.get(); } // ==== Free Play characters ==== marquee_skater.hpp builds pros with them
    bool busy() const { return job_.valid(); }
    std::shared_ptr<const assets::CasDb> db() const { return db_; } // ==== saves ==== Edit Skater's recipe rebuild (CasSession::recipe_db)

    // A whole build on the worker thread (parts read once, then cached). The latest request wins: one still waiting is replaced.
    void submit(Request r) {
        if (!ready()) return;
        if (job_.valid()) { pending_ = std::move(r); return; }
        start(std::move(r));
    }
    std::optional<Built> take() {
        if (!job_.valid() || job_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return std::nullopt;
        std::optional<Built> out;
        try { out = job_.get(); } catch (const std::exception& e) { std::cout << "CAS build failed: " << e.what() << '\n'; }
        if (pending_) { auto next = std::move(*pending_); pending_.reset(); start(std::move(next)); }
        return out;
    }
    // The shown skater's positions for new morph values; nothing when `r` changes more than the morphs.
    std::optional<std::vector<std::array<float, 3>>> morphed(const Request& r) {
        std::lock_guard lock(shown_mutex_);
        if (!shown_ || shown_key_ != r.key) return std::nullopt;
        std::vector<const assets::CasPartGeometry*> parts;
        for (const auto& p : shown_parts_) parts.push_back(p.get());
        assets::apply_cas_morphs(*shown_, parts, r.morphs);
        if (shown_request_) shown_request_->morphs = r.morphs; // retinted() compares against the shape on show
        std::vector<std::array<float, 3>> out(shown_->vertices.size());
        for (std::size_t i = 0; i < out.size(); ++i) out[i] = {shown_->vertices[i].position[0], shown_->vertices[i].position[1], shown_->vertices[i].position[2]};
        return out;
    }
    // ==== hex colours ==== (HOST, user 2026-11-28: "why is i lagging so much when applying the color ... just multiply it like the
    // customizable clothes") A recolour of the shown skater: `r` has its parts, stamps and gender and only other tints. The words of
    // the bank (or a PBR item's strip) each part whose tint changed takes (cas_part_tint_words: i_modulateColor1 / 2, the whole-item
    // tint), for DebugViewer::patch_character_maps; the shown state is then `r`'s. Nothing when `r` changes more than tints or a
    // build is under way (it would land with the old tints): the caller rebuilds instead.
    std::optional<std::vector<assets::MaterialMapPatch>> retinted(const Request& r) {
        if (!ready() || busy()) return std::nullopt;
        std::lock_guard lock(shown_mutex_);
        if (!shown_ || !shown_request_ || shown_request_->shape_key != r.shape_key) return std::nullopt;
        const auto& was = shown_request_->morphs; // a morph with it: the rebuild (the caller does not move the shape)
        if (was.fat != r.morphs.fat || was.thin != r.morphs.thin || was.targets != r.morphs.targets) return std::nullopt;
        std::vector<assets::MaterialMapPatch> out;
        for (const auto& p : r.parts) {
            const auto tint = tint_of(r, p.slot);
            const bool whole = tint && r.whole.contains(p.slot);
            // ==== moving grip ==== a grip with a moving picture plays from its painted map's own name (grip_map), which only a rebuild
            // gives the shown map (an in-place image patch is a still over it): a change to such a grip, or to the deck's colour under it,
            // rebuilds; so does starting or stopping play. One held still (grip_still, while Adjust Graphic moves it) repaints in place.
            if (const bool plays = plays_grip(r), played = plays_grip(*shown_request_);
                p.slot == "SkateBoard" && (plays || played) &&
                (plays != played || !(r.grip == shown_request_->grip) || tint != tint_of(*shown_request_, p.slot)))
                return std::nullopt;
            if (p.slot == "SkateBoard" && !r.grip.empty()) { // ==== griptape ==== the painted map carries the grip's and the deck's colours
                if (r.grip == shown_request_->grip && tint == tint_of(*shown_request_, p.slot)) continue;
                try {
                    auto [kind, image] = grip_map(r, p, *geometry(p));
                    if (!image) return std::nullopt;
                    out.push_back({"Retail_" + p.slot, kind, {}, std::move(image)});
                } catch (const std::exception&) { return std::nullopt; }
                continue;
            }
            if (tint == tint_of(*shown_request_, p.slot) && whole == (tint && shown_request_->whole.contains(p.slot))) continue;
            Geometry g;
            try { g = geometry(p); } catch (const std::exception&) { return std::nullopt; }
            auto patch = tint_patch(p, *g, tint, whole);
            if (!patch) return std::nullopt;
            out.push_back(std::move(*patch));
        }
        for (const auto& p : r.parts) { // ==== Custom Cosmetics meshes ==== an item's "base_under" shape follows the item's colour
            const auto* item = assets::custom_cosmetic_by_material(p.material);
            if (!item || item->mesh.empty() || !item->under_material || tint_of(r, p.slot) == tint_of(*shown_request_, p.slot)) continue;
            Geometry g;
            try { g = under_geometry(p.slot, p.asset); } catch (const std::exception&) { return std::nullopt; }
            auto words = assets::cas_part_tint_words(g->shader_variant, tint_of(r, p.slot), true, *banks_);
            if (words.empty()) return std::nullopt;
            out.push_back({"Retail_" + g->slot, 4, std::move(words)});
        }
        if (tint_of(r, "Arm") != tint_of(*shown_request_, "Arm")) // ==== Custom Cosmetics meshes ==== the bare skin follows the skin colour
            for (const auto& [slot, sk] : r.skins) {
                Geometry bare;
                try { bare = geometry({slot, sk.asset, sk.material}); } catch (const std::exception&) { return std::nullopt; }
                auto words = assets::cas_part_tint_words(bare->shader_variant, tint_of(r, "Arm"), false, *banks_);
                if (words.empty()) return std::nullopt;
                out.push_back({"Retail_" + slot + "Skin", 4, std::move(words)});
            }
        shown_request_->tints = r.tints;
        shown_request_->whole = r.whole;
        shown_request_->grip = r.grip;
        shown_request_->grip_still = r.grip_still;
        shown_request_->key = shown_key_ = r.key;
        return out;
    }
    // ==== online ==== another player's created skater (their profile text off the wire, tools/deck_viewer/online_looks.hpp):
    // the same build on the caller's thread, kept in memory. A part this game cannot read (a DLC pack that is not installed,
    // an id of another build) is left out instead of failing the skater, nothing is remembered for morphed(), and no cloth
    // is set up (extra actors are skinned rigidly). Throws when no part at all could be built.
    // ==== online ==== `with`: the database to build it from in place of this game's (a copy holding the custom items received from
    // other players, online_items.hpp), for this build on this thread only.
    Built build_for_puppet(const Request& r, std::shared_ptr<const assets::CasDb> with = nullptr) {
        if (!ready()) throw std::runtime_error("no Create-A-Skater data");
        struct Use {
            const assets::CasDb* before;
            explicit Use(const assets::CasDb* db) : before(build_db_) { if (db) build_db_ = db; }
            ~Use() { build_db_ = before; }
        } use(with.get());
        return build(r, nullptr, true);
    }
    // The finished skater for outside the set (Finish): the request built synchronously and written as <out> + .native.s3matx
    // (an empty .materials.s3matx beside it, so the shared default-part maps never land on other parts).
    bool save(const Request& r, const std::filesystem::path& out) {
        if (!ready()) return false;
        try {
            auto built = build(r, nullptr);
            assets::save_skater_model(built.model, out);
            assets::ropa::save_cloth_sidecar(built.model, out); // ==== cloth / hair ==== its ROPA parts (ropa.hpp)
            const auto base = (out.parent_path() / out.stem()).string();
            assets::save_material_maps(built.maps, base + ".native.s3matx");
            assets::save_material_maps({}, base + ".materials.s3matx");
            // ==== Custom Cosmetics ==== what its pack items were built from (custom_cosmetics_build_current: the caches rebuild on a change)
            std::vector<std::uint64_t> materials;
            for (const auto& p : r.parts) { materials.push_back(p.material); materials.push_back(p.asset); } // (a mesh wear style: its model)
            if (r.character) materials.push_back(r.character); // ==== full characters ==== its glb
            assets::save_custom_cosmetics_build_stamp(out, materials);
            return true;
        } catch (const std::exception& e) { std::cout << "CAS save failed: " << e.what() << '\n'; return false; }
    }
    // ==== moving grip ==== (user 2026-12-13: "after loading into a game after setting your griptape to a gif it doesnt actually start
    // updating, until youve actually gone into edit skater and back out") a skater played from its cached build has its grip's painted
    // video named in its maps, but only a build registers that name's painter (grip_map): this registers it without building the rest.
    static bool plays_moving_grip(const Request& r) { return plays_grip(r); }
    void register_moving_grip(const Request& r) {
        if (!ready() || !plays_grip(r)) return;
        for (const auto& p : r.parts)
            if (p.slot == "SkateBoard") try { grip_map(r, p, *geometry(p)); } catch (const std::exception& e) {
                std::cout << "CAS_GRIP moving picture not registered: " << e.what() << '\n';
            }
    }

    // ==== retail direct ==== the request's board parts (SkateBoard / SkateTruck / SkateWheel, slot-name order) and each one's base
    // colour, for marquee_skater.hpp marquee_board_model: the default skater's board is the stock board (tools/retail_board_export.py
    // took the same three parts of SavedRecipeFallbackMale). Throws when a part cannot be read or there is none.
    struct BoardParts { std::vector<assets::CasPartGeometry> parts; std::vector<std::pair<std::string, assets::SkateTexture>> albedo; };
    BoardParts board_parts(const Request& r) {
        if (!ready()) throw std::runtime_error("no Create-A-Skater data");
        auto order = r.parts;
        std::sort(order.begin(), order.end(), [](const Request::Part& a, const Request::Part& b) { return a.slot < b.slot; });
        BoardParts out;
        for (const auto& p : order) {
            if (!board_slot(p.slot)) continue;
            const auto g = geometry(p);
            out.parts.push_back(*g);
            try {
                out.albedo.emplace_back("Retail_" + p.slot, material(r, p, *g)->albedo);
                std::vector<assets::MaterialMap> none;
                apply_tint(r, p, *g, none, 0, &out.albedo.back().second);
            }
            catch (const std::exception& e) { std::cout << "CAS material " << p.slot << ": " << e.what() << '\n'; }
        }
        if (out.parts.empty()) throw std::runtime_error("the skater has no board parts");
        return out;
    }
    // ==== custom pictures online ==== (user 2026-12-10: "Deck and grip pictures should be sent bro") another player's own board: its
    // board parts (board_parts, for marquee_board_model) and their banks as build() gives the player's own board (the deck, trucks and
    // wheels picked, their colours, the deck's graphic and the grip painted on), read from `with` in place of this game's database.
    // Throws when the look has no board part.
    struct PuppetBoard { BoardParts parts; std::vector<assets::MaterialMap> maps; };
    PuppetBoard board_for_puppet(const Request& r, std::shared_ptr<const assets::CasDb> with = nullptr) {
        if (!ready()) throw std::runtime_error("no Create-A-Skater data");
        struct Use {
            const assets::CasDb* before;
            explicit Use(const assets::CasDb* db) : before(build_db_) { if (db) build_db_ = db; }
            ~Use() { build_db_ = before; }
        } use(with.get());
        PuppetBoard out;
        out.parts = board_parts(r);
        auto order = r.parts;
        std::sort(order.begin(), order.end(), [](const Request::Part& a, const Request::Part& b) { return a.slot < b.slot; });
        for (const auto& p : order) {
            if (!board_slot(p.slot)) continue;
            try {
                const auto g = geometry(p);
                const auto m = material(r, p, *g);
                const auto first = out.maps.size();
                out.maps.insert(out.maps.end(), m->maps.begin(), m->maps.end());
                apply_tint(r, p, *g, out.maps, first, nullptr);
            } catch (const std::exception& e) { std::cout << "CAS material " << p.slot << " of a puppet's board: " << e.what() << '\n'; }
        }
        return out;
    }

    // ==== Free Play characters ==== Skate 3's inverse binds by upper-case joint name, for rebind Skate 1 marquee parts
    // (skate1_skater.hpp): a Skate 1 part's own inverse binds orient its arm/forearm twist joints up to 180 degrees apart
    // (foreign_cosmetics_tests "INFO BIND"); replacing them with Skate 3's by joint name lets the part follow Skate 3's
    // skeleton. Public wrapper over the private skate3_binds() below.
    const std::unordered_map<std::string, std::array<float, 16>>& skate3_joint_binds(bool female) { return skate3_binds(female); }

private:
    using Geometry = std::shared_ptr<const assets::CasPartGeometry>;
    static bool board_slot(std::string_view s) { return s == "SkateBoard" || s == "SkateTruck" || s == "SkateWheel"; }

    void start(Request r) { job_ = std::async(std::launch::async, [this, r = std::move(r)] { return build(r, &r); }); }

    std::vector<std::uint8_t> read(const std::string& path) {
        auto bytes = sources_->read(path); // the base big first, then the DLC packs (dlcbig:)
        if (!bytes) throw std::runtime_error("neither createacharacter.big nor a DLC pack has " + path);
        return std::move(*bytes);
    }
    Geometry geometry(const Request::Part& p) {
        // ==== Custom Cosmetics meshes ==== (HOST) an item with its own shape: its .glb on the base model's skeleton and body shape
        // (assets::build_custom_cosmetic_geometry), cached by the item's material id (the base model's id is the retail shape's);
        // ==== mesh wear styles ==== a pack's style model: its mesh on the base model's skeleton, body shape and frames, cached by
        // the style's model id (every variant of it shares the shape)
        const auto* style = assets::custom_cosmetic_model(p.asset);
        const auto* own = style ? nullptr : assets::custom_cosmetic_by_material(p.material);
        if (own && own->mesh.empty()) own = nullptr;
        // ==== multi-select ==== the cache key also names the slot (a second ring is the same model under "Accessory_1"); a retail
        // part's key is geometry_key(p)
        // ==== body base ==== a part of another game than the body's is fitted to the body (its skull, its torso), a Skate 1 part bound
        // with Skate 3's joints of the skater's gender: those are in its key
        const auto source = assets::foreign_model_source(p.asset);
        const std::string key = std::to_string(own ? p.material : p.asset) + ' ' + p.slot +
                                (p.body != assets::CosmeticSource::skate3 ? " body" + std::to_string(static_cast<int>(p.body)) : std::string()) +
                                ((source == assets::CosmeticSource::skate1 || source == assets::CosmeticSource::marquee || p.slot == "OuterTorso") && p.female ? " female" : ""); // (both genders: a top is fitted to the skater's gender)
        {
            std::lock_guard lock(cache_mutex_);
            if (const auto it = geometry_.find(key); it != geometry_.end()) return it->second;
        }
        if (own || style) {
            const auto base = style ? geometry({p.slot, style->base_model, 0}) : geometry({p.slot, p.asset, own->base_material});
            std::vector<const assets::CasPartGeometry*> bones; // joints the base lacks: any part read so far (the body's)
            {
                std::lock_guard lock(cache_mutex_);
                for (const auto& [k, g] : geometry_) bones.push_back(g.get());
            }
            auto g = std::make_shared<assets::CasPartGeometry>(style ? assets::build_custom_cosmetic_geometry(style->mesh, style->name, *base, bones, true)
                                                                     : assets::build_custom_cosmetic_geometry(*own, *base, bones));
            // ==== cloth ==== (HOST) a pack mesh with "cloth": the game's ROPA cloth, its effect built from the mesh
            if (const auto shape = assets::custom_cosmetic_shape(p.asset, p.material); shape && shape->cloth > 0)
                assets::attach_custom_cosmetic_cloth(*g, shape->cloth_key, shape->cloth, shape->rope); // ==== props ==== a chain, a wire
            const auto& name = style ? style->name : own->name;
            const auto& mesh = style ? style->mesh : own->mesh;
            std::cout << "CUSTOM_COSMETICS \"" << name << "\": " << (style ? "its wear style's mesh " : "its own mesh ") << mesh.filename().string() << ", "
                      << g->model.vertices.size() << " vertices, " << g->model.indices.size() / 3 << " triangles, "
                      << g->model.skin->joint_names.size() << " joints, " << g->morphs.size() << " body-shape targets\n";
            std::lock_guard lock(cache_mutex_);
            return geometry_.emplace(key, std::move(g)).first->second;
        }
        const auto model = cdb()->models.find(p.asset);
        if (model == cdb()->models.end()) throw std::runtime_error("cas_db has no model " + std::to_string(p.asset));
        const auto bytes = read(assets::cas_model_path(model->second));
        // (user, 2026-12-07: "deer man of the dark woods hair crashes/softlocks the game") a part of another game or a marquee character in the
        // Hair slot may have no secondary UVs (the Deerman's balaclava has none): it gets zero ones, as Free Play's marquee build reads it,
        // instead of failing the whole skater ("Retail_Hair requires TEXCOORD_1": the saved skater fell back to the default one, Edit
        // Skater's preview never finished). Skate 3's own hair keeps the check (every retail cut has the stream).
        auto g = std::make_shared<assets::CasPartGeometry>(assets::read_cas_part_geometry(bytes, p.slot, source == assets::CosmeticSource::skate3));
        const bool skate1_body = p.body == assets::CosmeticSource::skate1;
        // ==== body base ==== (HOST) a Skate 1 part is bound with Skate 3's joints (its own inverse binds orient the arm and forearm twist
        // joints up to 180 degrees apart, the spine and neck 0.1 - 0.2: foreign_cosmetics_tests "INFO BIND"). Each part keeps its bind-pose
        // shape and follows Skate 3's skeleton from there, whichever part's bind the skater's joint table took first (the parts are composed
        // in slot-name order: a Skate 1 body's arms come first).
        if (source == assets::CosmeticSource::skate1 && g->model.skin) {
            const auto& binds = skate3_binds(p.female);
            std::size_t rebound = 0;
            for (std::size_t j = 0; j < g->model.skin->joint_names.size() && j < g->model.skin->inverse_bind.size(); ++j) {
                std::string n = g->model.skin->joint_names[j];
                for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                if (const auto it = binds.find(n); it != binds.end()) { g->model.skin->inverse_bind[j] = it->second; ++rebound; }
            }
            if (rebound < g->model.skin->joint_names.size())
                std::cout << "CAS Skate 1 " << p.slot << " " << model->second.name << ": " << g->model.skin->joint_names.size() - rebound
                          << " joints without a Skate 3 bind (kept their own)\n";
        }
        // ==== foreign cosmetics ==== (user, 2026-12-08: "option 3 on some hats broken", "its male option 3 black hat") Skate 2's trucker cap
        // at 45 degrees right (trucker_cap_45right_male: the Style row's Option 3 of all eleven Skate 2 truckers) is skinned to Skate 2's
        // whole head rig, 53 joints (most points on HeadEnd and Face, the rest on its eye, brow and hair joints), where every other Skate 2
        // cap hangs on Head alone (foreign_cosmetics_tests SKATE3_HAT_MESHES). On Skate 3's head those joints do not stand where Skate 2's
        // did, and the cap was pulled up out of shape with the head showing through. A cap is rigid on the head: every point of a Skate 2
        // hat goes on Head with its whole weight, its bind-pose shape kept (the other Skate 2 caps are already so: no change for them).
        if (source == assets::CosmeticSource::skate2 && p.slot == "Hat" && g->model.skin)
            if (const auto moved = assets::hat_rigid_on_head(*g); moved)
                std::cout << "CAS Skate 2 Hat " << model->second.name << ": " << moved << " points moved onto Head (the cap was skinned to Skate 2's face and hair joints)\n";
        // ==== marquee items ==== every marquee part moved from its character's skeleton onto Skate 3's of the skater's gender
        // (skate3_binds): each point by its joints' bind moves blended by its weights, then bound with Skate 3's joints. The characters'
        // bodies bind within 1 cm of Skate 3's male (foreign_cosmetics_tests SKATE3_MARQUEE_SURVEY), their face rigs 2-5 cm apart (user
        // 2026-12-02: "The cigarette offset will need moving"): Dan Drehobl's cigarette rides his lips' joints, so it now sits at the
        // skater's lips; and the skater's joint table takes a joint's bind from the first part (slot-name order: Equipment before Rostral),
        // so a prop with its character's face binds would have bent the head's lips toward his. A man's prop, ring, glasses or wrist item
        // on a woman likewise sits in her hand, not where his would be.
        // ==== marquee items ==== (2026-12-07) a mask among the props (the Deerman's balaclava): an Equipment part with a MarqueeHead
        const bool head_prop = p.slot.starts_with("Equipment") && !model->second.attribute("MarqueeHead").empty();
        if (source == assets::CosmeticSource::marquee && g->model.skin) marquee_rebind(*g, p.female, model->second.name, head_prop);
        // ==== marquee items ==== (user 2026-12-02: Mike's backpack "looks shiny", "a bug from retail with this backpack but fix it in
        // ours") the backpack shares Mike's arm material in marquee.big: the skin program (its part file "default_skin", the cas_db's
        // marquee_skin_light: an environment map and skin sheen) on a nylon bag (foreign_cosmetics_tests INFO MARQUEE VARIANT / MATERIAL:
        // the only prop drawn so; the other cloth props are "default_cloth"). Drawn with that cloth program instead, its gloss Skate 3's
        // cloth average (material()).
        if (source == assets::CosmeticSource::marquee && p.slot.starts_with("Equipment") && g->shader_variant == "default_skin") {
            g->shader_variant = "default_cloth";
            std::cout << "CAS marquee " << p.slot << " " << model->second.name << ": drawn as cloth, not with its character's skin program\n";
        }
        // ==== marquee items ==== (user 2026-12-02: "stuff doesn't fit especially like hats") a marquee hat or cut was made over its own
        // character's head (every pro has his own head mesh): the skater's forehead came through the front of some caps, other caps' crowns
        // sat inside his head under the hat hair. Put on Skate 3's head of the skater's gender as one piece, by how the skulls differ
        // (assets::fit_marquee_headwear; moved point by point by the surface under each, as a Skate 2 top is, the caps' brims bent), a hat
        // then pushed out smoothly where it covers the skull until it leaves 5 mm there (Skate 3's tightest cap's room for the hat hair).
        // HOST diagnostic SKATE3_NO_HEAD_FIT=1: without it (A/B pictures).
        static const bool no_head_fit = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_NO_HEAD_FIT") == 0 && e && *e == '1'; std::free(e); return on; }();
        // ==== marquee items ==== (2026-12-07) and a mask among the props (head_prop, above), as a hat, but from Skate 3's head itself: the
        // Deerman's own "head" is only the face under his balaclava (12 x 12 cm, the front alone), so fitting from it stretched the mask
        // x1.4 wide and x2 deep; from Skate 3's head it keeps its shape and is only pushed out where the skater's head would come through
        if (source == assets::CosmeticSource::marquee && (p.slot == "Hat" || p.slot == "Hair" || head_prop) && p.body == assets::CosmeticSource::skate3 && !no_head_fit)
            if (const auto* made_over = marquee_head(model->second.attribute("MarqueeHead"), p.female))
                if (const auto* head = skate3_head_worn(p.female)) {
                    const bool covers = p.slot == "Hat" || head_prop;
                    const auto fit = assets::fit_marquee_headwear(*g, head_prop ? *head : *made_over, *head, covers ? 0.005f : 0.f, covers ? 0.015f : 0.f);
                    std::cout << "CAS marquee " << p.slot << " " << model->second.name << ": onto Skate 3's " << (p.female ? "female" : "male")
                              << " head (width x" << fit.width << ", depth x" << fit.depth << ", crown " << fit.lift * 1000.f << " mm; room over the skull "
                              << fit.room_before * 1000.f << " mm -> " << fit.room_after * 1000.f << " mm; moved " << fit.shift[0] * 1000.f << " "
                              << fit.shift[1] * 1000.f << " " << fit.shift[2] * 1000.f << " mm, pushed " << fit.largest * 1000.f << " mm at most, shrunk x"
                              << fit.shrink << ", " << fit.room_median * 1000.f << " mm off the skull)\n";
                }
        // ==== foreign cosmetics ==== a Skate 1 hair / hat sits on Skate 3's (taller, wider) skull as it sat on Skate 1's (foreign_cosmetics.hpp);
        // ==== body base ==== on a Skate 1 body's head, Skate 3's and Skate 2's are brought down to its skull instead
        if (p.slot == "Hair" || p.slot == "Hat") {
            if (source == assets::CosmeticSource::skate1 && !skate1_body) assets::fit_skate1_headwear(*g);
            else if (source != assets::CosmeticSource::skate1 && skate1_body) assets::fit_headwear_to_skate1(*g);
        }
        // ==== body base ==== a Skate 1 body's skins take Skate 3's targets (the face sliders on the head, Body Shape on the skin) from
        // Skate 3's own of the same cut
        const bool skate1_skin = source == assets::CosmeticSource::skate1 &&
                                 (p.slot == "Rostral" || p.slot == "Arm" || p.slot == "Leg" || (p.slot == "OuterTorso" && model->second.name.find("full_torso") != std::string::npos));
        if (skate1_skin) {
            // (its skins keep the cloth program Skate 1's parts take; the profile text tints them with the skin colour's hue at one
            // brightness, CasSession record_profile_text: Skate 1's maps are pale, its own skin program tints them)
            const assets::CasPartGeometry* reference = nullptr;
            std::string reference_name;
            if (p.slot == "Rostral") reference = skate3_head(), reference_name = "head_mesh";
            else if (p.slot == "Arm") reference = arm_body(false, model->second.attribute("ArmModelType"), &reference_name);
            else if (p.slot == "Leg") reference = leg_body(model->second.attribute("LegModelType"), &reference_name);
            else reference = undershirt_body(false), reference_name = "the undershirt";
            const auto n = reference ? assets::transfer_all_morphs(*g, *reference) : 0;
            // Skate 3's face targets sit part-way in at the sliders' defaults (cas_morph_weight): its neutral face is made of them. Taken
            // onto Skate 1's head (its own neutral face) they would add Skate 3's on top (a pulled, puffy face): the shape at the defaults is
            // taken back out of the base, so the head is Skate 1's own until a slider moves.
            const assets::CasMorphValues neutral;
            for (const auto& t : g->morphs)
                if (const float w = assets::cas_morph_weight(t.name, neutral); w != 0.f && t.position.size() == g->model.vertices.size())
                    for (std::size_t v = 0; v < t.position.size(); ++v)
                        for (int k = 0; k < 3; ++k) g->model.vertices[v].position[k] -= w * t.position[v][k];
            std::cout << "CAS Skate 1 body " << p.slot << " " << model->second.name << ": " << n << " targets from Skate 3's " << (reference ? reference_name : "(none)") << '\n';
        }
        // ==== foreign cosmetics ==== HOST diagnostic SKATE3_SKATE1_SCALP=1: a Skate 1 cut's scalp layer on Skate 3's head
        // (assets::add_scalp_layer), on a texel of solid strands in its own diffuse map (skate1_scalp_uv). OFF by default (2026-12-01): built
        // here from the bare head_mesh, it drew as dark fragments across the forehead (partly inside the head the skater wears, in the strands'
        // shadow), worse than the band it was for; the layer would have to be made when the skater is put together, from the head worn.
        static const bool scalp = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_SKATE1_SCALP") == 0 && e && *e == '1'; std::free(e); return on; }();
        if (scalp && assets::foreign_model_source(p.asset) == assets::CosmeticSource::skate1 && p.slot == "Hair")
            if (const auto* head = skate3_head()) {
                std::optional<std::array<float, 2>> solid;
                if (const auto m = cdb()->materials.find(p.material); m != cdb()->materials.end())
                    for (const auto& [channel, id] : m->second.textures)
                        if (channel == "diffuse") {
                            try { solid = assets::skate1_scalp_uv(texture(id, "Retail_" + p.slot + "_" + channel)); }
                            catch (const std::exception& e) { std::cout << "CAS Skate 1 hair " << model->second.name << ": no scalp layer (" << e.what() << ")\n"; }
                            break;
                        }
                if (solid) {
                    const auto n = assets::add_scalp_layer(*g, *head, *solid);
                    std::cout << "CAS Skate 1 hair " << model->second.name << ": a scalp layer of " << n << " triangles on uv " << (*solid)[0] << ", "
                              << (*solid)[1] << '\n';
                }
            }
        // ==== foreign cosmetics ==== A Skate 1 pants / belt takes Skate 3's body-shape targets (it has none Skate 3 drives: transfer_morphs),
        // so it changes with the Body Shape slider as the Skate 3 body under it does
        const bool female_part = model->second.attribute("Gender") == "female";
        if (assets::foreign_model_source(p.asset) == assets::CosmeticSource::skate1 && (p.slot == "Pants" || p.slot == "Belt")) {
            std::string pants;
            if (const auto* body = pants_body(female_part, &pants)) {
                const auto n = assets::transfer_morphs(*g, *body, pants);
                std::cout << "CAS Skate 1 " << p.slot << " " << model->second.name << ": " << n << " body-shape targets from Skate 3's " << pants << '\n';
            }
        }
        // ==== foreign cosmetics ==== a Skate 2 / Skate 1 top fitted over Skate 3's body (assets::fit_garment): its undershirt (the InnerTorso
        // part of the top's gender, which covers the head's neck flap), the arms the top asks for and a pair of its jeans, 3 mm outside them
        // at the base shape and at each end of Body Shape on its own (user 2026-12-01: the first fit, one push outside the undershirt at its
        // fattest, "looks goofy" (a normal skater's top ballooned), and "clipping on the arms": the arm skin showed through a sleeve)
        // Then (same, "clipping on the arms") the points near the undershirt and arms take their skin weights (assets::transfer_skin_weights):
        // pushed out in the bind pose, a sleeve weighted as its own game made it still crossed the arm under it with the arms hanging.
        // ==== body base ==== on a Skate 1 body (its own flatter chest and slimmer arms) a Skate 1 top is at home and Skate 3's / Skate 2's
        // sit outside it: no fit (a Skate 1 top still takes Skate 3's body-shape targets)
        if (source != assets::CosmeticSource::skate3 && p.slot == "OuterTorso" && !skate1_skin && skate1_body && source == assets::CosmeticSource::skate1)
            if (const auto* shirt = undershirt_body(female_part)) assets::transfer_morphs(*g, *shirt, "undershirt");
        // ==== foreign cosmetics ==== first, a Skate 2 top on Skate 3's body is brought from Skate 2's body onto Skate 3's as it sat on its own
        // (assets::retarget_garment, each game's bare torso of the top's gender): Skate 2's women are broader and higher in the shoulder, and
        // pushed only outward a top kept those shoulders (user 2026-12-01: "females tshirts sit like high asf she look like she got shoulder
        // pads"); the men's bodies match, so theirs barely move. HOST diagnostic SKATE3_NO_RETARGET=1: without it (A/B captures)
        static const bool no_retarget = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_NO_RETARGET") == 0 && e && *e == '1'; std::free(e); return on; }();
        if (source == assets::CosmeticSource::skate2 && p.slot == "OuterTorso" && p.body == assets::CosmeticSource::skate3 && !no_retarget) {
            const auto* made_on = bare_torso_body(assets::CosmeticSource::skate2, female_part);
            const auto* worn_on = bare_torso_body(assets::CosmeticSource::skate3, female_part);
            if (made_on && worn_on) {
                const auto r = assets::retarget_garment(*g, *made_on, *worn_on);
                std::cout << "CAS foreign top " << model->second.name << ": from Skate 2's " << (female_part ? "female" : "male") << " body to Skate 3's: "
                          << r.moved << " of " << g->model.vertices.size() << " points moved, " << r.largest * 1000.f << " mm at most, "
                          << r.average * 1000.f << " mm on average\n";
            }
        }
        // ==== marquee items ==== (user 2026-12-02: "shorts knees clip", Jason Dill's ripped shorts) men's marquee shorts kept outside
        // Skate 3's legs of the cut they ask for, layers moving together (assets::fit_garment_layered): the knee came through the frayed
        // hem. (Cut away under the shorts instead, the shorts showed holes there: they bent inside out at the knee, see below.)
        if (source == assets::CosmeticSource::marquee && p.slot == "Pants" && !female_part && p.body == assets::CosmeticSource::skate3 &&
            !model->second.attribute("LegModelRequired").empty()) {
            std::string legs_name;
            if (const auto* legs = leg_body(model->second.attribute("LegModelRequired"), &legs_name)) {
                const std::array<const assets::CasPartGeometry*, 1> body{legs};
                const auto fit = assets::fit_garment_layered(*g, body);
                // (and near the legs it takes their skin weights, as a Skate 2 / Skate 1 sleeve takes the arm's: kept outside in the bind
                // pose, the shorts still bent at the knee as Dill's own did and the knee came through them, user: "This is not designed
                // rips it doesn't have any" - the mesh has no hole there: foreign_cosmetics_tests INFO MARQUEE OPEN)
                const auto reweighted = assets::transfer_skin_weights(*g, body);
                std::cout << "CAS marquee Pants " << model->second.name << ": kept outside Skate 3's " << legs_name << " (points moved: base "
                          << fit.base << " of " << g->model.vertices.size() << "; " << reweighted << " points take the legs' skin weights)\n";
            }
        }
        // ==== marquee items ==== (user 2026-12-02: "doesnt need undershirt", Ryan Gallant's tee under his zipped hoodie) a layer its outer
        // layer hides all but its edges is dropped (assets::drop_hidden_layers) before the fit
        if (source == assets::CosmeticSource::marquee && p.slot == "OuterTorso")
            if (const auto n = assets::drop_hidden_layers(*g))
                std::cout << "CAS marquee OuterTorso " << model->second.name << ": " << n << " triangles of a hidden inner layer dropped\n";
        // ==== both genders ==== (HOST, user 2026-12-16) a Skate 3 top of the other gender (Edit Skater's Both Genders filter) is fitted the same
        // way over the skater's own undershirt: the head's neck flap of the skater's gender came through a woman's top on a man
        const auto top_gender = model->second.attribute("Gender");
        const bool cross_gender = (source == assets::CosmeticSource::skate3 || source == assets::CosmeticSource::marquee) && (top_gender == "male" || top_gender == "female") && female_part != p.female &&
                                  !model->second.attribute("TopType").empty(); // a garment (a bare torso has none; its callers may not name the gender)
        if ((source != assets::CosmeticSource::skate3 || cross_gender) && p.slot == "OuterTorso" && !skate1_skin && !skate1_body) {
            std::vector<const assets::CasPartGeometry*> body;
            std::string arms;
            const auto* shirt = undershirt_body(cross_gender ? p.female : female_part);
            const auto* arm = arm_body(cross_gender ? p.female : female_part, model->second.attribute("ArmModelRequired"), &arms); // (both genders: the skater's own arms)
            if (shirt) body.push_back(shirt);
            if (arm) body.push_back(arm);
            std::string pants;
            if (const auto* legs = pants_body(cross_gender ? p.female : female_part, &pants)) body.push_back(legs);
            // HOST diagnostics (A/B captures): SKATE3_NO_FIT=1 without fit_garment, SKATE3_NO_REWEIGHT=1 without transfer_skin_weights
            static const bool no_fit = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_NO_FIT") == 0 && e && *e == '1'; std::free(e); return on; }();
            static const bool no_reweight = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_NO_REWEIGHT") == 0 && e && *e == '1'; std::free(e); return on; }();
            if (!body.empty()) {
                // ==== marquee items ==== a marquee top carries its character's own tee inside it: fitted with its layers moving together
                const auto fit = no_fit ? assets::GarmentFit{}
                                        : source == assets::CosmeticSource::marquee ? assets::fit_garment_layered(*g, body) : assets::fit_garment(*g, body);
                std::vector<const assets::CasPartGeometry*> skin;
                if (shirt) skin.push_back(shirt);
                if (arm) skin.push_back(arm);
                const auto reweighted = no_reweight ? std::size_t{0} : assets::transfer_skin_weights(*g, skin);
                std::cout << (cross_gender ? "CAS both genders top " : "CAS foreign top ") << model->second.name << ": fitted over Skate 3's undershirt, " << (arms.empty() ? "no arms" : arms)
                          << ", " << (pants.empty() ? "no pants" : pants) << " (points moved: base " << fit.base << ", fat end " << fit.fat
                          << ", thin end " << fit.thin << " of " << g->model.vertices.size() << (fit.transferred ? "; body-shape targets from them" : "")
                          << "; " << reweighted << " points take the body's skin weights)\n";
            }
        }
        static const bool trace = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_CAS_TRACE") == 0 && e; std::free(e); return on; }();
        if (trace) { // diagnostic (SKATE3_CAS_TRACE=1): what a part's model and material hold
            std::ostringstream o;
            o << "CAS_TRACE " << p.slot << " model " << std::hex << p.asset << " material " << p.material << std::dec << " variant "
              << g->shader_variant << " matinst " << model->second.material_loops.size() << " character strings:";
            const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
            for (auto at = text.find("character."); at != std::string_view::npos; at = text.find("character.", at + 1)) {
                auto end = at + 10;
                while (end < text.size() && ((text[end] >= 'a' && text[end] <= 'z') || (text[end] >= '0' && text[end] <= '9') || text[end] == '_')) ++end;
                o << ' ' << text.substr(at + 10, end - at - 10) << '@' << at;
            }
            for (std::size_t k = 0; k < model->second.material_loops.size(); ++k) {
                o << " | matinst " << k << ':';
                for (const auto id : model->second.material_loops[k]) {
                    o << ' ' << std::hex << id << std::dec;
                    if (const auto m = cdb()->materials.find(id); m != cdb()->materials.end()) {
                        o << '(' << m->second.shader;
                        for (const auto& [channel, tid] : m->second.textures) o << ' ' << channel;
                        o << ')';
                    }
                }
            }
            std::cout << o.str() << '\n';
        }
        std::lock_guard lock(cache_mutex_);
        return geometry_.emplace(key, std::move(g)).first->second; // (geometry_key(p) and the body's context: `key` above)
    }
    // ==== Custom Cosmetics meshes ==== the base model's shape as the part "<slot>Under" (an item's "base_under"), cached by model
    Geometry under_geometry(const std::string& slot, std::uint64_t asset) {
        {
            std::lock_guard lock(cache_mutex_);
            if (const auto it = under_.find(asset); it != under_.end()) return it->second;
        }
        const auto model = cdb()->models.find(asset);
        if (model == cdb()->models.end()) throw std::runtime_error("cas_db has no model " + std::to_string(asset));
        auto g = std::make_shared<assets::CasPartGeometry>(assets::read_cas_part_geometry(read(assets::cas_model_path(model->second)), slot + "Under"));
        std::lock_guard lock(cache_mutex_);
        return under_.emplace(asset, std::move(g)).first->second;
    }
    const assets::SkateTexture& texture(std::uint64_t id, const std::string& name) {
        {
            std::lock_guard lock(cache_mutex_);
            if (const auto it = textures_.find(id); it != textures_.end()) { texture_used_[id] = cache_generation_; return *it->second; }
        }
        std::shared_ptr<assets::SkateTexture> t;
        if (assets::is_custom_cosmetic_texture(id)) { // ==== Custom Cosmetics ==== (HOST) a pack item's image (custom_cosmetics.hpp)
            auto image = assets::load_custom_cosmetic_texture(id);
            if (!image) throw std::runtime_error("the custom cosmetic image for texture " + std::to_string(id) + " cannot be read");
            // the game's shading reads the diffuse alpha as gloss: the retail variant's (copy_custom_cosmetic_gloss), not the image's
            if (const auto* item = assets::custom_cosmetic_by_texture(id))
                if (const auto base = cdb()->materials.find(item->base_material); base != cdb()->materials.end())
                    for (const auto& [channel, retail] : base->second.textures)
                        if (channel == "diffuse" && !assets::is_custom_cosmetic_texture(retail)) {
                            assets::copy_custom_cosmetic_gloss(*image, texture(retail, name));
                            break;
                        }
            image->name = name;
            std::cout << "CUSTOM_COSMETICS " << name << ": " << image->width << " x " << image->height << '\n';
            t = std::make_shared<assets::SkateTexture>(std::move(*image));
        } else t = std::make_shared<assets::SkateTexture>(assets::decode_cas_texture(read(assets::cas_texture_path(id)), name));
        std::lock_guard lock(cache_mutex_);
        texture_used_[id] = cache_generation_;
        return *textures_.emplace(id, std::move(t)).first->second;
    }
    using Tint = std::optional<std::array<std::array<float, 3>, 2>>;
    static Tint tint_of(const Request& r, const std::string& slot) {
        const auto t = r.tints.find(slot);
        return t == r.tints.end() ? Tint{} : Tint{t->second};
    }
    // ==== hex colours ==== (HOST) the words a part's tint sets: a PBR pack item's strip word 5, else its bank's (cas_part_tint_words).
    // Nothing when the part's program is unknown.
    std::optional<assets::MaterialMapPatch> tint_patch(const Request::Part& p, const assets::CasPartGeometry& g, const Tint& tint, bool whole) const {
        const auto name = "Retail_" + p.slot;
        if (const auto* item = assets::custom_cosmetic_by_material(p.material); item && item->pbr)
            return assets::MaterialMapPatch{name, 11, {{assets::pbr_strip_tint_word, tint ? assets::host_tint_word((*tint)[0]) : 0u}}};
        auto words = assets::cas_part_tint_words(g.shader_variant, tint, whole, *banks_);
        if (words.empty()) return std::nullopt;
        return assets::MaterialMapPatch{name, 4, std::move(words)};
    }
    // The part's tint on a build's copies of its maps (from maps[first]) and its approximate base colour: the cached material is
    // untinted, so a new colour costs no material build (and no copy of the item's images per colour).
    void apply_tint(const Request& r, const Request::Part& p, const assets::CasPartGeometry& g, std::vector<assets::MaterialMap>& maps,
                    std::size_t first, assets::SkateTexture* albedo) {
        const auto tint = tint_of(r, p.slot);
        if (p.slot == "SkateBoard" && !r.grip.empty()) // ==== griptape ==== the deck's colour is in the painted map (the bank's tint word stays off)
            if (const auto [kind, image] = grip_map(r, p, g); image) {
                for (std::size_t i = first; i < maps.size(); ++i)
                    if (maps[i].kind == kind && maps[i].material == "Retail_" + p.slot) {
                        const auto name = maps[i].texture.name;
                        maps[i].texture = *image;
                        if (!assets::is_cas_painted_video(image->name)) maps[i].texture.name = name; // ==== moving grip ==== its painter's name stays
                    }
                if (albedo && albedo->width) { const auto name = albedo->name; *albedo = *image; albedo->name = name; }
                return;
            }
        if (!tint) return;
        if (const auto patch = tint_patch(p, g, tint, r.whole.contains(p.slot)))
            for (std::size_t i = first; i < maps.size(); ++i)
                if (maps[i].kind == patch->kind && maps[i].material == patch->material) assets::patch_material_map_words(maps[i].texture, patch->words);
        if (albedo && albedo->width) assets::tint_cas_albedo(*albedo, (*tint)[0]);
    }
    // ==== griptape ==== (HOST, griptape.hpp) the deck's diffuse map (kind 5; a PBR pack deck's base colour, kind 12) with the grip's colour
    // and picture painted on it, in the deck's colour; null without one to paint on. The last one and its texels are kept.
    std::pair<std::uint32_t, std::shared_ptr<const assets::SkateTexture>> grip_map(const Request& r, const Request::Part& p, const assets::CasPartGeometry& g) {
        const auto m = material(r, p, g);
        const auto map = std::find_if(m->maps.begin(), m->maps.end(), [](const assets::MaterialMap& x) { return x.kind == 5 || x.kind == 12; });
        const auto deck = map == m->maps.end() ? std::nullopt : skate3_deck();
        if (!deck || !deck->geometry) return {};
        const auto tint = tint_of(r, p.slot);
        std::ostringstream key;
        key << p.material << ' ' << m.get();
        if (tint) for (const float v : (*tint)[0]) key << ' ' << v;
        if (r.grip.colour) for (const float v : *r.grip.colour) key << " c" << v;
        if (r.grip.graphic) key << ' ' << assets::grip_graphic_text(*r.grip.graphic) << ' ' << r.grip.file_revision;
        const bool plays = plays_grip(r);
        if (plays) key << " plays"; // ==== moving grip ==== (the still of a held one is another map)
        std::lock_guard lock(grip_mutex_);
        if (grip_map_ && grip_key_ == key.str()) return {map->kind, grip_map_};
        const auto w = assets::grip_map_side(map->texture.width), h = assets::grip_map_side(map->texture.height);
        if (grip_texels_.width != w || grip_texels_.height != h) grip_texels_ = assets::deck_grip_texels(*deck->geometry, w, h);
        const bool own = r.grip.graphic && !r.grip.graphic->local_png.empty();
        if (r.grip.graphic) {
            const auto name = own ? r.grip.graphic->local_png + ' ' + r.grip.file_revision : std::to_string(r.grip.graphic->material);
            if (name != grip_picture_name_) { // (kept while a slider moves the colour under it)
                grip_picture_name_ = name;
                grip_picture_.clear();
                grip_picture_w_ = grip_picture_h_ = 0;
                if (own) if (const auto png = assets::load_local_cas_graphic(r.grip.graphic->local_png)) {
                    grip_picture_ = assets::grip_picture(*png);
                    grip_picture_w_ = png->width, grip_picture_h_ = png->height;
                }
                else if (const auto sm = cdb()->materials.find(r.grip.graphic->material); sm != cdb()->materials.end())
                    for (const auto& [channel, id] : sm->second.textures) if (channel == "decal") { grip_picture_ = assets::grip_picture(texture(id, "stamp")); break; }
                std::cout << "CAS_GRIP graphic " << name << (grip_picture_.empty() ? " unavailable\n" : " loaded\n");
            }
        }
        const auto deck_tint = tint ? std::optional((*tint)[0]) : std::nullopt;
        auto painted = assets::paint_griptape(map->texture, grip_texels_, r.grip, grip_picture_, deck_tint);
        // ==== moving grip ==== (user 2026-12-12: "on your board both the bottom at the griptape still dont move when its a gif/video") a
        // moving picture's grip: the map is registered as a painted video (local_cas_graphics.hpp) under a name made from the look (the
        // same in every run, so the saved skater's maps find it again once the skater is built), each frame of the picture painted over
        // the deck's map as this still is
        if (plays && grip_picture_w_ && grip_picture_h_) {
            std::ostringstream stable; // (key above without the material's address)
            stable << p.material << ' ' << map->kind << ' ' << map->texture.width << 'x' << map->texture.height;
            if (tint) for (const float v : (*tint)[0]) stable << ' ' << v;
            if (r.grip.colour) for (const float v : *r.grip.colour) stable << " c" << v;
            stable << ' ' << assets::grip_graphic_text(*r.grip.graphic) << ' ' << r.grip.file_revision;
            std::uint64_t hash = 14695981039346656037ull; // FNV-1a
            for (const unsigned char c : stable.str()) hash = (hash ^ c) * 1099511628211ull;
            char hex[17];
            std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(hash));
            auto painter = std::make_shared<assets::CasVideoPainter>();
            painter->source = r.grip.graphic->local_png;
            painter->width = grip_picture_w_;
            painter->height = grip_picture_h_;
            painter->paint = [base = map->texture, texels = grip_texels_, look = r.grip, deck_tint](const assets::SkateTexture& frame) {
                return assets::paint_griptape(base, texels, look, assets::grip_picture(frame), deck_tint);
            };
            painted.name = std::string(assets::cas_painted_video_prefix) + "grip-" + hex;
            assets::set_cas_video_painter(painted.name, std::move(painter));
            std::cout << "CAS_GRIP moving picture " << r.grip.graphic->local_png << " plays on the grip as " << painted.name << '\n';
        }
        grip_map_ = std::make_shared<const assets::SkateTexture>(std::move(painted));
        grip_key_ = key.str();
        return {map->kind, grip_map_};
    }
    static bool moving_grip(const assets::GripLook& g) { // ==== moving grip ==== a picture of the player's (or another player's) that moves
        return g.graphic && !g.graphic->local_png.empty() && assets::is_local_cas_video(g.graphic->local_png);
    }
    static bool plays_grip(const Request& r) { return moving_grip(r.grip) && !r.grip_still; } // ==== moving grip ==== (not held still)
    std::mutex grip_mutex_;
    assets::GripTexels grip_texels_;
    std::uint32_t grip_picture_w_ = 0, grip_picture_h_ = 0; // ==== moving grip ==== the picture's size as loaded (its frames are played at it)
    std::string grip_key_, grip_picture_name_;
    std::vector<assets::SkateTexture> grip_picture_;
    std::shared_ptr<const assets::SkateTexture> grip_map_;
    std::shared_ptr<const assets::CasPartMaterial> material(const Request& r, const Request::Part& p, const assets::CasPartGeometry& g) {
        // untinted (apply_tint gives a build its part's colour)
        std::ostringstream key;
        key << p.slot << ' ' << p.material << ' ' << g.shader_variant;
        const auto stamp = r.stamps.find(p.slot);
        if (stamp != r.stamps.end()) {
            const auto& s = stamp->second;
            key << " s" << s.material << ' ' << s.zone;
            for (const float v : s.placement) key << ' ' << v;
            if (!s.local_png.empty()) key << '\t' << s.local_png << '\t' << s.file_revision;
        }
        const auto extras = r.tattoos.find(p.slot); // ==== tattoos ==== (HOST) the zone's other tattoos: the part's tattoo chart
        if (extras != r.tattoos.end())
            for (const auto& t : extras->second) {
                key << " t" << t.material << ' ' << t.zone;
                for (const float v : t.placement) key << ' ' << v;
                if (!t.local_png.empty()) key << '\t' << t.local_png << '\t' << t.file_revision;
            }
        // ==== face hair ==== (HOST) only the last such head is kept: a dragged colour slider makes one after another
        const bool face = p.slot == "Rostral" && !r.face.empty() && assets::foreign_model_source(p.asset) == assets::CosmeticSource::skate3;
        if (face) {
            key << " f" << r.face.style;
            for (const float v : r.face.style_colour) key << ' ' << v;
            if (r.face.brow) for (const float v : *r.face.brow) key << " b" << v;
            if (r.face.beard) for (const float v : *r.face.beard) key << " d" << v;
        }
        {
            std::lock_guard lock(cache_mutex_);
            if (face && face_material_.first == key.str()) return face_material_.second;
            if (const auto it = materials_.find(key.str()); it != materials_.end()) { material_used_[it->first] = cache_generation_; return it->second; }
        }
        // ==== Custom Cosmetics PBR ==== (HOST) a pack item with its own maps: the host PBR material (map.frag's PBR branch), not a
        // translated TU3 program
        // ==== hex colours ==== (HOST) a pack item's colour multiplies its whole image on the GPU (the strip's / bank's whole-item
        // tint word, apply_tint), the program's colour mask white: the item's own colours until a colour is picked for it
        // (CasSession's profile text gives it no zone default)
        const auto* custom = assets::custom_cosmetic_by_material(p.material);
        if (custom && custom->pbr) {
            auto built = std::make_shared<const assets::CasPartMaterial>(assets::build_custom_cosmetic_pbr_material(*custom, p.slot));
            std::lock_guard lock(cache_mutex_);
            material_used_[key.str()] = cache_generation_;
            return materials_.emplace(key.str(), std::move(built)).first->second;
        }
        const auto m = cdb()->materials.find(p.material);
        if (m == cdb()->materials.end()) throw std::runtime_error("cas_db has no material " + std::to_string(p.material));
        assets::CasPartMaterialInput in;
        in.slot = p.slot;
        in.shader_variant = g.shader_variant;
        for (const auto& [channel, id] : m->second.textures) in.textures.emplace_back(channel, texture(id, "Retail_" + p.slot + "_" + channel));
        if (face) {
            try { in.face_overlay = face_hair_.apply(*cdb(), p.asset, p.material, r.face, [&](std::uint64_t id) { return texture(id, "face"); }, in.textures); }
            catch (const std::exception& e) { std::cout << "CAS face hair: " << e.what() << '\n'; }
        }
        // ==== marquee items ==== a marquee deck's atlas (deck, trucks and wheels of one mesh) laid out as Skate 3's deck map for the board
        // the skater rides (Skate 3's deck mesh; assets::marquee_deck_texture), its normal map Skate 3's deck's (the atlas's is laid out for
        // the marquee mesh). The board's own trucks and wheels stay the ones picked.
        if (p.slot == "SkateBoard" && assets::foreign_model_source(p.asset) == assets::CosmeticSource::marquee)
            if (const auto deck = skate3_deck(); deck && deck->geometry)
                for (auto& [channel, t] : in.textures) {
                    if (channel == "diffuse") {
                        auto laid = assets::marquee_deck_texture(t, g, *deck->geometry);
                        laid.name = t.name;
                        t = std::move(laid);
                    } else if (channel == "normal" && deck->normal) {
                        auto normal = *deck->normal;
                        normal.name = t.name;
                        t = std::move(normal);
                    }
                }
        // ==== marquee items ==== a prop drawn with its character's skin material, now as cloth (geometry(): Mike's backpack): no
        // environment map, and its gloss (the cloth program reads the diffuse alpha, 255 across the skin atlas) Skate 3's cloth average
        if (g.shader_variant == "default_cloth" && m->second.shader == "marquee_skin_light") {
            std::erase_if(in.textures, [](const auto& t) { return t.first == "environment" || t.first == "blurmask"; });
            for (auto& [channel, t] : in.textures) {
                if (channel == "diffuse")
                    for (std::size_t i = 3; i < t.rgba.size(); i += 4) t.rgba[i] = 34;
                // (user 2026-12-02, the bag drawn as cloth: "it still looks off rendered ... like normals") its normal map is an RGB one
                // (INFO MARQUEE MATERIAL: mean 128 127 251, alpha 255); the cloth program reads Skate 3's packing (y in green, x in
                // alpha), so every normal leant one way: repacked as Skate 1's are
                if (channel == "normal" && t.rgba.size() >= 4) {
                    std::uint64_t blue = 0, alpha = 0;
                    for (std::size_t i = 0; i + 3 < t.rgba.size(); i += 4) blue += t.rgba[i + 2], alpha += t.rgba[i + 3];
                    const auto n = t.rgba.size() / 4;
                    if (alpha > 250 * n && blue > 200 * n) assets::skate1_normal_to_skate3(t);
                }
            }
        }
        // ==== Custom Cosmetics meshes ==== the skin a top leaves bare: the bare torso without what is painted on it (a bra)
        if (p.slot.ends_with("Skin")) assets::clean_custom_cosmetic_skin(in.textures);
        if (stamp != r.stamps.end() && !stamp->second.local_png.empty()) {
            const auto& s = stamp->second;
            if (auto texture = assets::load_local_cas_graphic(s.local_png)) {
                in.stamp = assets::CasStamp{std::move(*texture), s.placement, s.zone, true};
                std::cout << "CAS_GRAPHIC " << p.slot << " loaded " << s.local_png << '\n';
            } else std::cout << "CAS_GRAPHIC " << p.slot << " unavailable: " << s.local_png << '\n';
        } else if (stamp != r.stamps.end()) {
            const auto sm = cdb()->materials.find(stamp->second.material);
            if (sm != cdb()->materials.end())
                for (const auto& [channel, id] : sm->second.textures)
                    if (channel == "decal") { in.stamp = assets::CasStamp{texture(id, "stamp"), stamp->second.placement, stamp->second.zone}; break; }
        }
        if (extras != r.tattoos.end()) // ==== tattoos ==== (HOST) each one's sheet: a picture of the player's, else its Misc material's decal
            for (const auto& t : extras->second) {
                if (!t.local_png.empty()) {
                    if (auto picture = assets::load_local_cas_graphic(t.local_png)) in.tattoos.push_back({std::move(*picture), t.placement, t.zone, true});
                    else std::cout << "CAS_GRAPHIC " << p.slot << " tattoo unavailable: " << t.local_png << '\n';
                    continue;
                }
                if (const auto tm = cdb()->materials.find(t.material); tm != cdb()->materials.end())
                    for (const auto& [channel, id] : tm->second.textures)
                        if (channel == "decal") { in.tattoos.push_back({texture(id, "stamp"), t.placement, t.zone}); break; }
            }
        // ==== foreign cosmetics ==== (HOST, as skate2_skater.hpp does for a Skate 2 player's parts) a map Skate 3's effect for this
        // variant samples and the other game's material does not have (Skate 2's cloth has no specular map): a flat 1 x 1 stand-in (a dim
        // specular, a flat normal, an opaque alpha) keeps the part on its native bank, lit and shadowed like the rest
        // Skate 1's maps put in Skate 3's terms (foreign_cosmetics.hpp; Skate 1's own shaders: "skate 1 codebase\Skate 1 Shaders\Source\
        // xbox2", charactercloth.psh / hairnormalspec.psh): its RGB normal map repacked as Skate 3's .ag; its cloth gloss, the specular map's
        // red (two Blinn lobes there), made the diffuse alpha Skate 3's cloth reads as gloss (Skate 1's diffuse alpha is 255: read as gloss it
        // made every Skate 1 part shiny). The specular map stays for the variants that sample one (skin: its red, as Skate 3's skin).
        if (assets::foreign_model_source(p.asset) == assets::CosmeticSource::skate1) {
            for (auto& [channel, t] : in.textures)
                if (channel == "normal") assets::skate1_normal_to_skate3(t);
            const auto spec = std::find_if(in.textures.begin(), in.textures.end(), [](const auto& t) { return t.first == "specular"; });
            const std::optional<assets::SkateTexture> gloss = spec != in.textures.end() ? std::optional<assets::SkateTexture>(spec->second) : std::nullopt;
            if (p.slot == "Hair") {
                // Skate 1's hair is a coloured diffuse whose alpha is the cut-out ("transparency" names that same map). Skate 3's hair is a grey
                // diffuse (the Hair screen's colour tints it; its alpha a dim shine, 0..111) and an "alpha" map whose RGB is the cut-out: made so
                std::erase_if(in.textures, [](const auto& t) { return t.first == "transparency" || t.first == "alpha"; });
                const auto d = std::find_if(in.textures.begin(), in.textures.end(), [](const auto& t) { return t.first == "diffuse"; });
                if (d != in.textures.end()) {
                    auto& diffuse = d->second;
                    assets::SkateTexture mask;
                    mask.name = diffuse.name + "_cutout";
                    mask.width = diffuse.width;
                    mask.height = diffuse.height;
                    mask.rgba.resize(diffuse.rgba.size());
                    std::vector<std::uint8_t> cut_out(diffuse.rgba.size() / 4);
                    for (std::size_t i = 0; i + 3 < diffuse.rgba.size(); i += 4) {
                        const auto a = diffuse.rgba[i + 3];
                        cut_out[i / 4] = a;
                        // Skate 1 blends its hair (hairnormalspec.psh: out alpha = the diffuse alpha); Skate 3 cuts its alpha map at a threshold: the
                        // soft edges are strengthened (x 2.5) so a fringe stays hair
                        const auto cut = static_cast<std::uint8_t>(std::min(255u, a * 5u / 2u));
                        mask.rgba[i] = mask.rgba[i + 1] = mask.rgba[i + 2] = cut;
                        mask.rgba[i + 3] = 255;
                        const auto grey = static_cast<std::uint8_t>((diffuse.rgba[i] * 77u + diffuse.rgba[i + 1] * 150u + diffuse.rgba[i + 2] * 29u) >> 8);
                        diffuse.rgba[i] = diffuse.rgba[i + 1] = diffuse.rgba[i + 2] = grey;
                        diffuse.rgba[i + 3] = static_cast<std::uint8_t>(a * 111u / 255u);
                    }
                    // the hair's shine: Skate 1's specular mask (its anisotropic lobes' weight) where there is hair, not a flat one
                    if (gloss) {
                        assets::skate1_gloss_to_diffuse_alpha(diffuse, *gloss);
                        for (std::size_t i = 0; i + 3 < diffuse.rgba.size(); i += 4)
                            diffuse.rgba[i + 3] = static_cast<std::uint8_t>(diffuse.rgba[i + 3] * cut_out[i / 4] / 255u);
                    }
                    // (the scalp layer samples a texel of solid strands of this map as it is: assets::skate1_scalp_uv in geometry())
                    in.textures.emplace_back("alpha", std::move(mask));
                }
            } else {
                // a cloth's gloss: Skate 1's specular mask (no map: Skate 3's cloth average, 34 of 255)
                for (auto& [channel, t] : in.textures)
                    if (channel == "diffuse") {
                        if (gloss) assets::skate1_gloss_to_diffuse_alpha(t, *gloss);
                        else for (std::size_t i = 3; i < t.rgba.size(); i += 4) t.rgba[i] = 34;
                    }
            }
        }
        if (assets::foreign_model_source(p.asset) != assets::CosmeticSource::skate3)
            for (const auto& channel : assets::cas_part_missing_channels(in, *banks_)) {
                assets::SkateTexture flat;
                flat.name = "Retail_" + p.slot + "_" + channel;
                flat.width = flat.height = 1;
                if (channel == "normal") flat.rgba = {128, 128, 255, 128};
                else if (channel == "alpha") flat.rgba = {255, 255, 255, 255};
                else if (channel == "decal") flat.rgba = {0, 0, 0, 0}; // ==== body base ==== a Skate 1 head's face is all in its diffuse: no decal over it
                else flat.rgba = {38, 38, 38, 255};
                in.textures.emplace_back(channel, std::move(flat));
            }
        std::shared_ptr<const assets::CasPartMaterial> built;
        try {
            built = std::make_shared<const assets::CasPartMaterial>(assets::build_cas_part_material(in, *banks_));
        } catch (const std::exception& e) {
            // ==== foreign cosmetics ==== (HOST) a part of Skate 2 / Skate 1 whose shader variant Skate 3's effects do not name (Skate 1's
            // own material classes): its diffuse map as the base colour, lit by the plain path (the approximate shading); Skate 3's parts
            // still fail as before
            if (assets::foreign_model_source(p.asset) == assets::CosmeticSource::skate3) throw;
            const auto diffuse = std::find_if(in.textures.begin(), in.textures.end(), [](const auto& t) { return t.first == "diffuse"; });
            if (diffuse == in.textures.end()) throw;
            assets::CasPartMaterial plain;
            plain.albedo = diffuse->second;
            built = std::make_shared<const assets::CasPartMaterial>(std::move(plain));
            std::cout << "CAS material " << p.slot << " (foreign part, variant \"" << g.shader_variant << "\"): " << e.what() << " (its diffuse map as the base colour)\n";
        }
        std::lock_guard lock(cache_mutex_);
        if (face) return (face_material_ = {key.str(), std::move(built)}).second;
        material_used_[key.str()] = cache_generation_;
        return materials_.emplace(key.str(), std::move(built)).first->second;
    }
    // remember: the shown skater for morphed() (only for the set's builds)
    // ==== full characters ==== (HOST, full_character.hpp) the game's default skater of a gender, composed once: the skeleton a
    // character stands on (its skin's joints and binds) and the game's front faces
    std::shared_ptr<const assets::SkaterModel> character_reference(bool female) {
        {
            std::lock_guard lock(cache_mutex_);
            if (const auto it = references_.find(female); it != references_.end()) return it->second;
        }
        std::optional<std::string> text;
        {
            static std::mutex profile_mutex; // (the host's session reads its tables: one at a time)
            std::lock_guard lock(profile_mutex);
            if (default_profile) text = default_profile(female);
        }
        if (!text) throw std::runtime_error(std::string("the game's default ") + (female ? "female" : "male") + " skater cannot be read");
        const auto d = parse(*text);
        std::vector<Geometry> held;
        std::vector<const assets::CasPartGeometry*> raw;
        for (const auto& p : d.parts) {
            if (board_slot(p.slot)) continue;
            try { held.push_back(geometry(p)); raw.push_back(held.back().get()); }
            catch (const std::exception& e) { std::cout << "FULL_CHARACTER default skater part " << p.slot << ": " << e.what() << '\n'; }
        }
        if (raw.empty()) throw std::runtime_error("the game's default skater has no parts");
        auto model = std::make_shared<const assets::SkaterModel>(assets::compose_cas_skater(raw, {}));
        std::lock_guard lock(cache_mutex_);
        return references_.emplace(female, std::move(model)).first->second;
    }
    // The skater from a character's glb (read and built once, again when the file changes); nullopt (logged) when the character is not
    // installed or cannot be built: the record's own look is built instead.
    std::optional<Built> build_character(const Request& r, const Request* remember) {
        const auto c = assets::full_character(r.character);
        if (!c) {
            std::cout << "FULL_CHARACTER 0x" << std::hex << r.character << std::dec << " is not installed: the skater's own look\n";
            return std::nullopt;
        }
        try {
            std::error_code ec;
            const auto time = skate3::io::last_write_time(c->mesh, ec);
            std::shared_ptr<const assets::FullCharacterBuild> built;
            {
                std::lock_guard lock(cache_mutex_);
                if (character_built_ && character_id_ == c->id && character_time_ == time) built = character_built_;
            }
            if (!built) {
                const auto began = std::chrono::steady_clock::now();
                const auto glb = assets::read_full_character_glb(c->mesh);
                const auto reference = character_reference(c->female);
                built = std::make_shared<const assets::FullCharacterBuild>(assets::build_full_character(glb, *reference, c->name));
                std::cout << "FULL_CHARACTER \"" << c->name << "\" built in "
                          << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() << " ms\n";
                std::lock_guard lock(cache_mutex_);
                character_built_ = built;
                character_id_ = c->id;
                character_time_ = time;
            }
            Built out{built->model, built->maps, r.key, r.revision};
            if (remember) { // nothing for morphed() / retinted(): a change rebuilds (from the cache above)
                std::lock_guard lock(shown_mutex_);
                shown_.reset();
                shown_parts_.clear();
                shown_key_ = r.key;
                shown_request_ = r;
            }
            return out;
        } catch (const std::exception& e) {
            std::cout << "FULL_CHARACTER \"" << c->name << "\" not built: " << e.what() << " (the skater's own look)\n";
            return std::nullopt;
        }
    }
    Built build(const Request& r, const Request* remember, bool puppet = false) {
        // ==== skater setups ==== this build's number (what it uses is marked with it) and one more build running (trim_caches)
        std::uint64_t generation = 0;
        {
            std::lock_guard lock(cache_mutex_);
            generation = ++cache_generation_;
            ++builds_running_;
        }
        struct Running {
            CasLiveSkater* self;
            ~Running() { std::lock_guard lock(self->cache_mutex_); --self->builds_running_; }
        } running{this};
        // ==== full characters ==== the skater is the character's glb (another player's: online_items.hpp builds it)
        if (r.character && !puppet)
            if (auto c = build_character(r, remember)) {
                // the board's maps as a build of the record gives them (its banks: Retail_SkateBoard / Truck / Wheel), the board being the
                // record's own (seen 2026-12-08: without them the set's deck lost its colour once a character was picked)
                Request board = r;
                board.character = 0;
                std::erase_if(board.parts, [](const Request::Part& p) { return !board_slot(p.slot); });
                if (!board.parts.empty()) try {
                    for (auto& m : build(board, nullptr).maps)
                        if (m.material.starts_with("Retail_Skate")) c->maps.push_back(std::move(m));
                } catch (const std::exception& e) { std::cout << "FULL_CHARACTER the board's maps: " << e.what() << '\n'; }
                return std::move(*c);
            }
        const auto began = std::chrono::steady_clock::now();
        std::vector<Geometry> parts;
        std::vector<const assets::CasPartGeometry*> raw;
        std::vector<const Request::Part*> raw_part; // ==== marquee items ==== the request part of each raw one (the parts loop only)
        std::vector<assets::MaterialMap> maps;
        std::vector<std::pair<std::string, assets::SkateTexture>> albedo;
        std::vector<std::string> masked; // Retail_<slot> whose material binds an alpha map: MASK at 0.5 (glb_to_skater alphaMode)
        std::vector<std::uint8_t> ropa;  // ==== cloth / hair ==== per raw part: its material is a *_ropa effect (TU3 InitCloth)
        auto order = r.parts; // the old pipeline emitted the parts in slot-name order (its joint table follows it)
        std::sort(order.begin(), order.end(), [](const Request::Part& a, const Request::Part& b) { return a.slot < b.slot; });
        // HOST diagnostic SKATE3_CAS_SKIP_SLOT=<slot>: that slot's part left out of the built skater (what shows through a garment)
        static const std::string skip_slot = [] { char* e = nullptr; std::size_t n = 0; std::string s = _dupenv_s(&e, &n, "SKATE3_CAS_SKIP_SLOT") == 0 && e ? e : ""; std::free(e); return s; }();
        if (!skip_slot.empty()) std::erase_if(order, [](const Request::Part& p) { return p.slot == skip_slot; });
        // ==== marquee items ==== HOST diagnostic SKATE3_CAS_ONLY_SLOTS=<slot>,<slot>...: only parts of those slots built (an extra,
        // "Equipment_1", by its slot), so a small item's picture is the item alone (tools/render_skate1_icons.py --set marquee: the props,
        // rings, wrist items, the pendant and glasses)
        static const std::vector<std::string> only_slots = [] {
            char* e = nullptr; std::size_t n = 0;
            std::string s = _dupenv_s(&e, &n, "SKATE3_CAS_ONLY_SLOTS") == 0 && e ? e : "";
            std::free(e);
            std::vector<std::string> out;
            for (std::size_t at = 0; at < s.size();) {
                const auto end = std::min(s.find(',', at), s.size());
                if (end > at) out.push_back(s.substr(at, end - at));
                at = end + 1;
            }
            return out;
        }();
        if (!only_slots.empty())
            std::erase_if(order, [](const Request::Part& p) {
                const auto base = p.slot.substr(0, p.slot.find('_')); // (no slot name has an underscore of its own)
                return std::find(only_slots.begin(), only_slots.end(), base) == only_slots.end();
            });
        for (const auto& p : order) {
            if (board_slot(p.slot)) { // not part of the skinned skater (glb_to_skater skips Retail_Skate*), but the board draws with
                // these banks outside the set (the saved .native.s3matx carries them, as part_profiles did)
                if (puppet) continue; // ==== online ==== a puppet rides the shared board
                try {
                    const auto g = geometry(p);
                    const auto m = material(r, p, *g);
                    const auto first = maps.size();
                    maps.insert(maps.end(), m->maps.begin(), m->maps.end());
                    apply_tint(r, p, *g, maps, first, nullptr);
                } catch (const std::exception& e) { std::cout << "CAS material " << p.slot << ": " << e.what() << '\n'; }
                continue;
            }
            // ==== foreign cosmetics ==== Skate 1's hair names its cut-out "transparency" (material(): made the "alpha" map): masked too, else
            // its cards cast whole rectangles of shadow (the shadow pass draws an unmasked part solid: blocky grey on the forehead)
            if (const auto m = cdb()->materials.find(p.material); m != cdb()->materials.end())
                for (const auto& [channel, id] : m->second.textures)
                    if (channel == "alpha" || (channel == "transparency" && assets::foreign_model_source(p.asset) == assets::CosmeticSource::skate1)) {
                        masked.push_back("Retail_" + p.slot);
                        break;
                    }
            Geometry g;
            try { g = geometry(p); }
            catch (const std::exception& e) { // (user 2026-12-17: one damaged DLC part must not lose the whole skater)
                std::cout << "CAS part " << p.slot << " (model " << std::hex << p.asset << std::dec << ") left out" << (puppet ? " of a puppet: " : ": ") << e.what() << '\n';
                continue;
            }
            try {
                const auto m = material(r, p, *g);
                const auto first = maps.size();
                maps.insert(maps.end(), m->maps.begin(), m->maps.end());
                apply_tint(r, p, *g, maps, first, nullptr);
                // ==== Custom Cosmetics PBR ==== its maps carry the base colour (kind 12: attach_material_maps sets it), and its own
                // alpha decides the cutout: a pixel under half opacity is cut, as for a retail alpha map
                if (std::any_of(m->maps.begin(), m->maps.end(), [](const assets::MaterialMap& x) { return x.kind == 11; })) {
                    const auto name = "Retail_" + p.slot;
                    std::erase(masked, name);
                    for (std::size_t i = 3; i < m->albedo.rgba.size(); i += 4)
                        if (m->albedo.rgba[i] < 128) { masked.push_back(name); break; }
                } else {
                    albedo.emplace_back("Retail_" + p.slot, m->albedo);
                    apply_tint(r, p, *g, maps, maps.size(), &albedo.back().second);
                }
            } catch (const std::exception& e) { std::cout << "CAS material " << p.slot << ": " << e.what() << " (approximate shading)\n"; }
            const auto cm = cdb()->materials.find(p.material); // (a pack's mesh: no cloth, it has none of the game's particle data)
            const auto shape = assets::custom_cosmetic_shape(p.asset, p.material); // a pack mesh: its own cloth ("cloth"), else none
            // ==== undershirt ==== (HOST) the inner torso is never cloth (TU3's own is a plain cloth material): a T-shirt's picture
            // on it keeps it a rigid layer under the top, whatever that T-shirt's material is
            // ==== foreign cosmetics ==== a part of Skate 2 / Skate 1 is rigid: the cloth data (r2b) is Skate 3's own, none exists for them
            ropa.push_back(p.slot != "InnerTorso" && assets::foreign_model_source(p.asset) == assets::CosmeticSource::skate3 &&
                           (shape ? shape->cloth > 0 && !g->coord_index.empty()
                                  : cm != cdb()->materials.end() && cm->second.shader.size() > 5 && cm->second.shader.ends_with("_ropa")));
            if (!only_slots.empty()) g = grown_for_picture(*g, p.slot);
            raw.push_back(g.get());
            raw_part.push_back(&p);
            parts.push_back(std::move(g));
        }
        // ==== Custom Cosmetics meshes ==== (HOST, 2026-11-29: specks of skin through the user's off-shoulder) the arms worn with a
        // top that has its own mesh, without what the top covers (assets::trim_custom_cosmetic_covered): the game's arm model for a tee
        // reaches across the front of the shoulder, and a reshaped neckline let it through
        // ==== foreign cosmetics ==== (HOST, user 2026-12-01: "clipping on the arms") and with a Skate 2 / Skate 1 top: fitted outside the
        // arm in the bind pose and taking the arm's weights near it, a Skate 1 sleeve still let the top of the arm through at its back in
        // the hanging pose (its cut sits differently on the shoulder); without the arm under the sleeve nothing is left to come through
        {
            const auto top = std::find_if(order.begin(), order.end(), [](const Request::Part& q) { return q.slot == "OuterTorso"; });
            if (top != order.end() && (assets::custom_cosmetic_shape(top->asset, top->material) ||
                                       assets::foreign_model_source(top->asset) == assets::CosmeticSource::skate2 ||
                                       assets::foreign_model_source(top->asset) == assets::CosmeticSource::skate1 ||
                                       assets::foreign_model_source(top->asset) == assets::CosmeticSource::marquee)) { // ==== marquee items ====
                const auto garment = std::find_if(raw.begin(), raw.end(), [](const auto* g) { return g->slot == "OuterTorso"; });
                for (std::size_t i = 0; garment != raw.end() && i < raw.size(); ++i) {
                    if (raw[i]->slot != "Arm") continue;
                    const auto arm = std::find_if(order.begin(), order.end(), [](const Request::Part& q) { return q.slot == "Arm"; });
                    const auto key = std::to_string(arm == order.end() ? 0 : arm->asset) + ' ' + std::to_string(top->asset) + ' ' + std::to_string(top->material) +
                                     " body" + std::to_string(static_cast<int>(top->body));
                    Geometry trimmed;
                    {
                        std::lock_guard lock(cache_mutex_);
                        if (const auto it = arms_trimmed_.find(key); it != arms_trimmed_.end()) trimmed = it->second;
                    }
                    if (!trimmed) {
                        const bool foreign = assets::foreign_model_source(top->asset) != assets::CosmeticSource::skate3 &&
                                             assets::foreign_model_source(top->asset) != assets::CosmeticSource::custom;
                        trimmed = std::make_shared<assets::CasPartGeometry>(assets::trim_custom_cosmetic_covered(*raw[i], **garment, foreign ? 0.05f : 0.015f));
                        std::cout << (foreign ? "CAS foreign top" : "CUSTOM_COSMETICS") << " Arm: " << trimmed->model.indices.size() / 3 << " of "
                                  << raw[i]->model.indices.size() / 3 << " triangles not under the top\n";
                        std::lock_guard lock(cache_mutex_);
                        arms_trimmed_.emplace(key, trimmed);
                    }
                    raw[i] = trimmed.get();
                    parts[i] = trimmed;
                }
            }
        }
        // ==== props ==== (HOST, user 2026-12-04: gloves) the arms worn with a pack wrist item that has its own mesh (gloves, a glove
        // without fingers), without what it covers: the hand under a glove would come through it as the fingers bend (and a man's hand
        // is a little bigger than the one it was made on); a fingerless glove leaves the fingers it does not cover
        {
            std::vector<const Request::Part*> wrists;
            for (const auto& q : order)
                if (q.slot.starts_with("WristItem") && assets::custom_cosmetic_shape(q.asset, q.material)) wrists.push_back(&q);
            for (std::size_t i = 0; !wrists.empty() && i < raw.size(); ++i) {
                if (raw[i]->slot != "Arm") continue;
                std::string key = "gloves " + std::to_string(reinterpret_cast<std::uintptr_t>(raw[i]));
                for (const auto* w : wrists) key += ' ' + std::to_string(w->material) + (w->female ? "f" : "m");
                Geometry trimmed;
                {
                    std::lock_guard lock(cache_mutex_);
                    if (const auto it = arms_trimmed_.find(key); it != arms_trimmed_.end()) trimmed = it->second;
                }
                if (!trimmed) {
                    auto cut = std::make_shared<assets::CasPartGeometry>(*raw[i]);
                    for (const auto* w : wrists) {
                        const auto glove = std::find_if(raw_part.begin(), raw_part.end(), [&](const auto* q) { return q == w; });
                        if (glove == raw_part.end()) continue;
                        const auto& g = *raw[static_cast<std::size_t>(glove - raw_part.begin())];
                        cut = std::make_shared<assets::CasPartGeometry>(assets::trim_custom_cosmetic_covered(*cut, g, 0.015f));
                    }
                    std::cout << "CUSTOM_COSMETICS Arm: " << cut->model.indices.size() / 3 << " of " << raw[i]->model.indices.size() / 3
                              << " triangles not under the gloves\n";
                    trimmed = cut;
                    std::lock_guard lock(cache_mutex_);
                    arms_trimmed_.emplace(key, trimmed);
                }
                raw[i] = trimmed.get();
                parts[i] = trimmed;
            }
        }
        // ==== props ==== (HOST, 2026-12-04: the earbud wire, modelled on a bare chest, went in under a T-shirt) a pack item "over_clothes"
        // moved out over the worn top and trousers (assets::drape_custom_cosmetic_over), its rope / cloth then built on the draped shape
        // (an effect of its own per outfit); cached by the item, the clothes and the gender
        {
            std::vector<const assets::CasPartGeometry*> clothes;
            std::string worn;
            for (std::size_t j = 0; j < raw.size() && j < raw_part.size(); ++j)
                if (raw[j]->slot == "OuterTorso" || raw[j]->slot == "InnerTorso" || raw[j]->slot == "Pants") {
                    clothes.push_back(raw[j]);
                    worn += ' ' + std::to_string(raw_part[j]->asset) + ':' + std::to_string(raw_part[j]->material);
                }
            for (std::size_t i = 0; !clothes.empty() && i < raw.size() && i < raw_part.size(); ++i) {
                const auto shape = assets::custom_cosmetic_shape(raw_part[i]->asset, raw_part[i]->material);
                if (!shape || !shape->over_clothes) continue;
                const auto key = "over " + std::to_string(raw_part[i]->material) + ' ' + raw_part[i]->slot + worn + (raw_part[i]->female ? " f" : " m");
                Geometry draped;
                {
                    std::lock_guard lock(cache_mutex_);
                    if (const auto it = arms_trimmed_.find(key); it != arms_trimmed_.end()) draped = it->second;
                }
                if (!draped) {
                    auto g = std::make_shared<assets::CasPartGeometry>(*raw[i]);
                    const auto moved = assets::drape_custom_cosmetic_over(*g, clothes);
                    if (moved && shape->cloth > 0) {
                        constexpr std::uint64_t low48 = 0x0000FFFFFFFFFFFFull;
                        const auto cloth_key = (shape->cloth_key & ~low48) | ((shape->cloth_key ^ std::hash<std::string>{}(key)) & low48);
                        assets::attach_custom_cosmetic_cloth(*g, cloth_key, shape->cloth, shape->rope);
                    }
                    std::cout << "CUSTOM_COSMETICS \"" << shape->name << "\": " << moved << " of " << g->model.vertices.size()
                              << " points moved out over the clothes\n";
                    draped = g;
                    std::lock_guard lock(cache_mutex_);
                    arms_trimmed_.emplace(key, draped);
                }
                raw[i] = draped.get();
                parts[i] = draped;
            }
        }
        // ==== marquee items ==== (user 2026-12-02: "clipping top of the chest", "small clipping of undershirt") the head's neck flap
        // (Skate 3's head reaches down onto the chest under a top) without what a marquee top covers: specks of it came through the collar
        // of a marquee top's own tee
        {
            const auto top = std::find_if(order.begin(), order.end(), [](const Request::Part& q) { return q.slot == "OuterTorso"; });
            if (top != order.end() && assets::foreign_model_source(top->asset) == assets::CosmeticSource::marquee) {
                const auto garment = std::find_if(raw.begin(), raw.end(), [](const auto* g) { return g->slot == "OuterTorso"; });
                const auto head = std::find_if(order.begin(), order.end(), [](const Request::Part& q) { return q.slot == "Rostral"; });
                for (std::size_t i = 0; garment != raw.end() && i < raw.size(); ++i) {
                    if (raw[i]->slot != "Rostral") continue;
                    const auto key = "head " + std::to_string(head == order.end() ? 0 : head->asset) + ' ' + std::to_string(head == order.end() ? 0 : head->material) +
                                     ' ' + std::to_string(top->asset) + ' ' + std::to_string(top->material) + (top->female ? " female" : "");
                    Geometry trimmed;
                    {
                        std::lock_guard lock(cache_mutex_);
                        if (const auto it = arms_trimmed_.find(key); it != arms_trimmed_.end()) trimmed = it->second;
                    }
                    if (!trimmed) {
                        trimmed = std::make_shared<assets::CasPartGeometry>(assets::trim_custom_cosmetic_covered(*raw[i], **garment, 0.015f));
                        std::cout << "CAS marquee Rostral: " << trimmed->model.indices.size() / 3 << " of " << raw[i]->model.indices.size() / 3
                                  << " triangles not under the top\n";
                        std::lock_guard lock(cache_mutex_);
                        arms_trimmed_.emplace(key, trimmed);
                    }
                    raw[i] = trimmed.get();
                    parts[i] = trimmed;
                }
            }
        }
        // ==== marquee items ==== (user 2026-12-02: Mike's backpack on her, the strap standing off her chest, "do the strap too") the
        // backpack fitted to what the skater wears (assets::fit_marquee_backpack): the bag in to the back, the strap wrapped on the top,
        // the undershirt under an open one and the arms; by bag + those parts
        // HOST diagnostic SKATE3_NO_BACKPACK_FIT=1: the backpack as marquee.big has it (A/B pictures)
        static const bool no_backpack_fit = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_NO_BACKPACK_FIT") == 0 && e && *e == '1'; std::free(e); return on; }();
        if (raw_part.size() == raw.size() && !no_backpack_fit) {
            std::vector<const assets::CasPartGeometry*> torso;
            std::string worn;
            for (const auto want : {"OuterTorso", "InnerTorso", "Arm"}) // the top first: its body-shape targets go to the bag
                for (std::size_t i = 0; i < raw.size(); ++i)
                    if (raw[i]->slot == want) {
                        torso.push_back(raw[i]);
                        worn += ' ' + std::to_string(raw_part[i]->asset) + ':' + std::to_string(raw_part[i]->material);
                    }
            for (std::size_t i = 0; !torso.empty() && i < raw.size(); ++i) {
                const auto* req = raw_part[i];
                if (!req->slot.starts_with("Equipment") || assets::foreign_model_source(req->asset) != assets::CosmeticSource::marquee) continue;
                const auto model = cdb()->models.find(req->asset);
                if (model == cdb()->models.end() || model->second.name.find("bag_") == std::string::npos) continue;
                const auto key = "bag " + std::to_string(req->asset) + ' ' + std::to_string(req->material) + (req->female ? " female" : "") +
                                 " body" + std::to_string(static_cast<int>(req->body)) + worn;
                Geometry fitted;
                {
                    std::lock_guard lock(cache_mutex_);
                    if (const auto it = arms_trimmed_.find(key); it != arms_trimmed_.end()) fitted = it->second;
                }
                if (!fitted) {
                    auto copy = std::make_shared<assets::CasPartGeometry>(*raw[i]);
                    const auto fit = assets::fit_marquee_backpack(*copy, torso);
                    std::cout << "CAS marquee " << req->slot << " " << model->second.name << ": on the skater as worn (strap " << fit.strap_points
                              << " points, " << fit.strap_before * 1000.f << " -> " << fit.strap_after * 1000.f << " mm off the body on median, moved "
                              << fit.largest * 1000.f << " mm at most, " << fit.reweighted << " reweighted; bag " << fit.gap_before * 1000.f << " -> "
                              << fit.gap_after * 1000.f << " mm off the back; " << fit.targets << " body-shape targets)\n";
                    fitted = copy;
                    std::lock_guard lock(cache_mutex_);
                    arms_trimmed_.emplace(key, fitted);
                }
                raw[i] = fitted.get();
                parts[i] = fitted;
            }
        }
        // ==== marquee items ==== (HOST, user 2026-12-21: "the skate 1/2 MQ hair to always go under the hat") a marquee cut under a hat
        // that asks for hat hair (CasSession's Correct keeps it: it has no hat cut) pressed in under the hat as fitted
        // (assets::fit_hair_under_hat), by hair + hat + head. HOST diagnostic SKATE3_NO_HAT_HAIR_FIT=1: the cut as it is (A/B pictures)
        static const bool no_hat_hair_fit = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_NO_HAT_HAIR_FIT") == 0 && e && *e == '1'; std::free(e); return on; }();
        if (raw_part.size() == raw.size() && !no_hat_hair_fit) {
            const auto slot_at = [&](const char* slot) {
                for (std::size_t i = 0; i < raw.size(); ++i) if (raw_part[i]->slot == slot) return static_cast<std::ptrdiff_t>(i);
                return std::ptrdiff_t{-1};
            };
            const auto hair = slot_at("Hair"), hat = slot_at("Hat"), head = slot_at("Rostral");
            const auto hat_model = hat >= 0 ? cdb()->models.find(raw_part[static_cast<std::size_t>(hat)]->asset) : cdb()->models.end();
            if (hair >= 0 && hat_model != cdb()->models.end() && hat_model->second.attribute("RequiresHairModelType") == "hat" &&
                assets::foreign_model_source(raw_part[static_cast<std::size_t>(hair)]->asset) == assets::CosmeticSource::marquee) {
                const auto i = static_cast<std::size_t>(hair);
                const auto& h = *raw_part[i];
                const auto& c = *raw_part[static_cast<std::size_t>(hat)];
                const auto key = "hat hair " + std::to_string(h.asset) + ' ' + std::to_string(h.material) + ' ' + std::to_string(c.asset) + ' ' +
                                 std::to_string(c.material) + (h.female ? " female" : "") + " body" + std::to_string(static_cast<int>(h.body)) +
                                 (head >= 0 ? " head " + std::to_string(raw_part[static_cast<std::size_t>(head)]->asset) : std::string());
                Geometry fitted;
                {
                    std::lock_guard lock(cache_mutex_);
                    if (const auto it = arms_trimmed_.find(key); it != arms_trimmed_.end()) fitted = it->second;
                }
                if (!fitted) {
                    auto copy = std::make_shared<assets::CasPartGeometry>(*raw[i]);
                    static const int edge = [] { char* e = nullptr; std::size_t n = 0; int v = 3; if (_dupenv_s(&e, &n, "SKATE3_HAT_HAIR_EDGE") == 0 && e && *e) v = std::atoi(e); std::free(e); return v; }(); // HOST diagnostic: the band's fade, bins
                    const auto fit = assets::fit_hair_under_hat(*copy, *raw[static_cast<std::size_t>(hat)], head >= 0 ? raw[static_cast<std::size_t>(head)] : nullptr, 0.004f, edge);
                    std::cout << "CAS marquee Hair under " << hat_model->second.name << ": " << fit.moved << " of " << copy->model.vertices.size()
                              << " points pressed in (" << fit.largest * 1000.f << " mm at most; outside the hat " << fit.outside_before << " -> "
                              << fit.outside_after << ", " << fit.covered_bins << " bins covered)\n";
                    fitted = copy;
                    std::lock_guard lock(cache_mutex_);
                    arms_trimmed_.emplace(key, fitted);
                }
                raw[i] = fitted.get();
                parts[i] = fitted;
            }
        }
        // ==== Custom Cosmetics meshes ==== (HOST, user 2026-11-29: "could you add the short shorts that skate 3 already has otherwise
        // lowcam is just getting flashed") an item with its own mesh and "base_under": its base model's own shape too, in the variant
        // it names, as the part "<slot>Under" in the item's colour (whole: a white variant takes it exactly)
        for (const auto& p : order) {
            const auto* item = assets::custom_cosmetic_by_material(p.material);
            if (!item || item->mesh.empty() || !item->under_material || board_slot(p.slot)) continue;
            try {
                // the base model without what comes within 2 cm of the item's mesh (assets::trim_custom_cosmetic_under), by model + item
                Geometry g;
                {
                    const auto key = std::to_string(p.asset) + ' ' + std::to_string(p.material);
                    {
                        std::lock_guard lock(cache_mutex_);
                        if (const auto it = under_trimmed_.find(key); it != under_trimmed_.end()) g = it->second;
                    }
                    if (!g) {
                        const auto base = under_geometry(p.slot, p.asset);
                        const auto garment = geometry(p);
                        g = std::make_shared<assets::CasPartGeometry>(assets::trim_custom_cosmetic_under(*base, *garment));
                        std::cout << "CUSTOM_COSMETICS \"" << item->name << "\": the base model under it, " << g->model.indices.size() / 3 << " of "
                                  << base->model.indices.size() / 3 << " triangles (not within 2 cm of its mesh)\n";
                        std::lock_guard lock(cache_mutex_);
                        under_trimmed_.emplace(key, g);
                    }
                }
                const Request::Part under{g->slot, p.asset, item->under_material};
                const auto m = material(r, under, *g);
                const auto first = maps.size();
                maps.insert(maps.end(), m->maps.begin(), m->maps.end());
                albedo.emplace_back("Retail_" + g->slot, m->albedo);
                if (const auto tint = tint_of(r, p.slot)) {
                    const auto words = assets::cas_part_tint_words(g->shader_variant, tint, true, *banks_);
                    for (std::size_t i = first; i < maps.size(); ++i)
                        if (maps[i].kind == 4 && maps[i].material == "Retail_" + g->slot) assets::patch_material_map_words(maps[i].texture, words);
                    assets::tint_cas_albedo(albedo.back().second, (*tint)[0]);
                }
                const auto cm = cdb()->materials.find(item->under_material);
                if (cm != cdb()->materials.end())
                    for (const auto& [channel, id] : cm->second.textures)
                        if (channel == "alpha") { masked.push_back("Retail_" + g->slot); break; }
                ropa.push_back(cm != cdb()->materials.end() && cm->second.shader.size() > 5 && cm->second.shader.ends_with("_ropa"));
                raw.push_back(g.get());
                parts.push_back(g);
            } catch (const std::exception& e) { std::cout << "CAS part " << p.slot << "Under: " << e.what() << '\n'; }
        }
        // ==== Custom Cosmetics meshes ==== (HOST) the skin a top with its own shape leaves bare: the bare torso trimmed to what no part
        // covers (assets::build_custom_cosmetic_skin), drawn with its own retail material in the arms' skin tint
        for (const auto& [slot, sk] : r.skins) {
            const auto garment = std::find_if(raw.begin(), raw.end(), [&](const auto* g) { return g->slot == slot; });
            if (garment == raw.end()) continue;
            try {
                Geometry bare = geometry({slot, sk.asset, sk.material});
                // the top's own torso skin (its "skin_mesh_file"), on the bare torso's skeleton and body shape, else the game's
                const auto worn = std::find_if(order.begin(), order.end(), [&](const auto& q) { return q.slot == slot; });
                const auto top = worn == order.end() ? std::nullopt : assets::custom_cosmetic_shape(worn->asset, worn->material);
                if (top && !top->skin_mesh.empty()) {
                    std::lock_guard lock(cache_mutex_);
                    auto& own = own_torsos_[top->skin_mesh.string() + ' ' + std::to_string(sk.material)];
                    if (!own) {
                        own = std::make_shared<assets::CasPartGeometry>(
                            assets::build_custom_cosmetic_geometry(top->skin_mesh, top->name + " (torso skin)", *bare, raw));
                        std::cout << "CUSTOM_COSMETICS \"" << top->name << "\": its own torso skin " << top->skin_mesh.filename().string() << ", "
                                  << own->model.vertices.size() << " vertices\n";
                    }
                    bare = own;
                }
                std::ostringstream key;
                key << slot << ' ' << sk.material;
                for (const auto& q : order) key << ' ' << q.asset << ':' << q.material;
                Geometry skin;
                {
                    std::lock_guard lock(cache_mutex_);
                    if (const auto it = skins_.find(key.str()); it != skins_.end()) skin = it->second;
                }
                if (!skin) {
                    std::vector<const assets::CasPartGeometry*> others;
                    for (const auto* g : raw) if (g != *garment) others.push_back(g);
                    skin = std::make_shared<assets::CasPartGeometry>(assets::build_custom_cosmetic_skin(*bare, **garment, others, slot));
                    std::cout << "CUSTOM_COSMETICS " << slot << ": the body's skin it leaves bare, " << skin->model.indices.size() / 3 << " of "
                              << bare->model.indices.size() / 3 << " bare-torso triangles\n";
                    std::lock_guard lock(cache_mutex_);
                    skins_.emplace(key.str(), skin);
                }
                if (skin->model.indices.empty()) continue;
                const Request::Part skin_part{skin->slot, sk.asset, sk.material};
                const auto m = material(r, skin_part, *skin);
                const auto first = maps.size();
                maps.insert(maps.end(), m->maps.begin(), m->maps.end());
                albedo.emplace_back("Retail_" + skin->slot, m->albedo);
                if (const auto tint = tint_of(r, "Arm")) { // the skin colour (the arms', COLOURIZED_SLOT 3)
                    const auto words = assets::cas_part_tint_words(skin->shader_variant, tint, false, *banks_);
                    for (std::size_t i = first; i < maps.size(); ++i)
                        if (maps[i].kind == 4 && maps[i].material == "Retail_" + skin->slot) assets::patch_material_map_words(maps[i].texture, words);
                    assets::tint_cas_albedo(albedo.back().second, (*tint)[0]);
                }
                ropa.push_back(0);
                raw.push_back(skin.get());
                parts.push_back(skin);
            } catch (const std::exception& e) { std::cout << "CAS skin " << slot << ": " << e.what() << '\n'; }
        }
        if (puppet && raw.empty()) throw std::runtime_error("none of its parts could be read");
        if (puppet) std::fill(ropa.begin(), ropa.end(), std::uint8_t{0});
        Built out{assets::compose_cas_skater(raw, r.morphs, {}, ropa), std::move(maps), r.key, r.revision};
        for (auto& m : out.model.materials)
            if (std::find(masked.begin(), masked.end(), m.name) != masked.end()) { m.alpha_mode = 1; m.alpha_cutoff = .5f; }
        for (auto& [name, texture] : albedo) // the approximate path's base colour (the native path reads the banks)
            for (auto& m : out.model.materials)
                if (m.name == name && texture.width) { out.model.textures.push_back(texture); m.albedo = static_cast<std::uint32_t>(out.model.textures.size()); }
        if (remember) {
            std::lock_guard lock(shown_mutex_);
            shown_ = out.model; shown_->textures.clear();
            shown_parts_ = std::move(parts);
            shown_key_ = r.key;
            shown_request_ = r; // ==== hex colours ==== what retinted() recolours from
        }
        std::cout << "CAS_PARTS built " << raw.size() << " parts in "
                  << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() << " ms\n";
        trim_caches(generation);
        return out;
    }

    // ==== skater setups ==== (user, 2026-12-11: a friend with about 20 saved skaters had items "just not showing up at all", more
    // with the Skate 1 / 2 / marquee ones) The decoded textures and the built part materials were kept for the whole process: every
    // item ever built, and every colour, stamp and tattoo placement of it again (the material key names them), each holding its full
    // maps (a tattooed part's decal sheet is 2048 x 2048 RGBA, 16 MB; a Skate 1 / 2 / marquee / pack item keeps its maps as RGBA: one
    // saved skater's .native.s3matx is 165 MB where a Skate 3 one is about 10). Swap Skater builds every saved skater it shows, so a
    // long list grew the process by gigabytes. After a build, while it is the only one running (texture() hands out references into
    // the cache), what no build since this one's start used is dropped, the least recently used first, until the two caches hold at
    // most the budget (SKATE3_CAS_CACHE_MB, default 512, 0 = no limit). A dropped item is decoded / built again when worn.
    // The part shapes (geometry_) stay: a pack mesh takes the joints it lacks from the shapes read so far. SKATE3_CAS_CACHE_LOG=1 logs
    // the caches' size after every build.
    static std::uint64_t texture_bytes(const assets::SkateTexture& t) { return t.rgba.size() + (t.original ? t.original->data.size() : 0u); }
    static std::uint64_t material_bytes(const assets::CasPartMaterial& m) {
        std::uint64_t n = texture_bytes(m.albedo);
        for (const auto& map : m.maps) n += texture_bytes(map.texture);
        return n;
    }
    static std::uint64_t cache_budget_bytes() {
        static const std::uint64_t budget = [] {
            char* e = nullptr;
            std::size_t n = 0;
            long long mb = 512;
            if (_dupenv_s(&e, &n, "SKATE3_CAS_CACHE_MB") == 0 && e && *e) mb = std::atoll(e);
            std::free(e);
            return mb <= 0 ? 0ull : static_cast<std::uint64_t>(mb) << 20;
        }();
        return budget;
    }
    void trim_caches(std::uint64_t generation) {
        static const bool log = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_CAS_CACHE_LOG") == 0 && e && *e == '1'; std::free(e); return on; }();
        const auto budget = cache_budget_bytes();
        std::lock_guard lock(cache_mutex_);
        if (builds_running_ != 1) return; // another build may hold a texture() reference
        struct Entry { std::uint64_t used, bytes; const std::string* material; std::uint64_t texture; };
        std::vector<Entry> old;
        std::uint64_t total = 0;
        for (const auto& [key, m] : materials_) {
            const auto bytes = material_bytes(*m);
            total += bytes;
            const auto used = material_used_.find(key);
            if (used == material_used_.end() || used->second < generation) old.push_back({used == material_used_.end() ? 0u : used->second, bytes, &key, 0});
        }
        for (const auto& [id, t] : textures_) {
            const auto bytes = texture_bytes(*t);
            total += bytes;
            const auto used = texture_used_.find(id);
            if (used == texture_used_.end() || used->second < generation) old.push_back({used == texture_used_.end() ? 0u : used->second, bytes, nullptr, id});
        }
        if (log) std::cout << "CAS_CACHE " << materials_.size() << " materials + " << textures_.size() << " textures = " << (total >> 20) << " MB (budget "
                           << (budget ? std::to_string(budget >> 20) + " MB" : std::string("none")) << ", " << geometry_.size() << " part shapes kept)\n";
        if (!budget || total <= budget) return;
        std::sort(old.begin(), old.end(), [](const Entry& a, const Entry& b) { return a.used < b.used; });
        std::size_t materials = 0, textures = 0;
        std::uint64_t freed = 0;
        for (const auto& e : old) {
            if (total - freed <= budget) break;
            if (e.material) {
                const std::string key = *e.material; // (the map owns the string the entry points at)
                material_used_.erase(key);
                materials_.erase(key);
                ++materials;
            } else {
                texture_used_.erase(e.texture);
                textures_.erase(e.texture);
                ++textures;
            }
            freed += e.bytes;
        }
        std::cout << "CAS_CACHE dropped " << materials << " part materials and " << textures << " textures no build since the last one's start wore ("
                  << (freed >> 20) << " MB): " << ((total - freed) >> 20) << " MB kept, budget " << (budget >> 20) << " MB (SKATE3_CAS_CACHE_MB)\n";
    }

    std::shared_ptr<const assets::CasSources> sources_;
    std::shared_ptr<const assets::CasDb> db_;
    // ==== online ==== the database a puppet build on this thread reads (build_for_puppet's `with`), else db_
    static inline thread_local const assets::CasDb* build_db_ = nullptr;
    const assets::CasDb* cdb() const { return build_db_ ? build_db_ : db_.get(); }
    assets::CasBankContextPtr banks_;
    std::mutex cache_mutex_;
    // ==== multi-select ==== (HOST) a ring worn as the slot's second is the same model under another part name ("Accessory_1"): the
    // part's material is named after its slot, so a geometry is kept per model and slot
    static std::string geometry_key(const Request::Part& p) { return std::to_string(p.asset) + ' ' + p.slot; }
    std::map<std::string, Geometry> geometry_;
    // ==== full characters ==== the default skater of each gender (character_reference) and the last character built
    std::map<bool, std::shared_ptr<const assets::SkaterModel>> references_;
    std::shared_ptr<const assets::FullCharacterBuild> character_built_;
    std::uint64_t character_id_ = 0;
    std::filesystem::file_time_type character_time_{};
    std::map<std::uint64_t, std::shared_ptr<const assets::SkateTexture>> textures_;
    std::map<std::string, std::shared_ptr<const assets::CasPartMaterial>> materials_;
    // ==== skater setups ==== (trim_caches) the build each entry was last used by, the latest build's number, the builds running
    std::map<std::uint64_t, std::uint64_t> texture_used_;
    std::map<std::string, std::uint64_t> material_used_;
    std::uint64_t cache_generation_ = 0;
    int builds_running_ = 0;
    std::pair<std::string, std::shared_ptr<const assets::CasPartMaterial>> face_material_; // ==== face hair ====
    assets::FaceHairBuilder face_hair_;
    // ==== marquee items ==== Skate 3's deck "skateboard" (the deck of the board every skater rides: its map's layout is what a picked
    // deck's maps are read with) and its normal map, read once
    struct StockDeck { Geometry geometry; std::optional<assets::SkateTexture> normal; };
    std::optional<StockDeck> stock_deck_;
    bool stock_deck_tried_ = false;
    std::optional<StockDeck> skate3_deck() {
        {
            std::lock_guard lock(cache_mutex_);
            if (stock_deck_tried_) return stock_deck_;
        }
        std::optional<StockDeck> found;
        for (const auto& [id, m] : cdb()->models)
            if (m.slot == "SkateBoard" && m.name == "skateboard" && assets::foreign_model_source(id) == assets::CosmeticSource::skate3) {
                try {
                    StockDeck d;
                    const std::uint64_t material = !m.material_loops.empty() && !m.material_loops.front().empty() ? m.material_loops.front().front() : 0;
                    d.geometry = geometry({"SkateBoard", id, material});
                    if (const auto mat = cdb()->materials.find(material); mat != cdb()->materials.end())
                        for (const auto& [channel, tex] : mat->second.textures)
                            if (channel == "normal") d.normal = texture(tex, "Retail_SkateBoard_normal");
                    found = std::move(d);
                } catch (const std::exception& e) { std::cout << "CAS marquee deck: Skate 3's deck \"skateboard\" not read: " << e.what() << '\n'; }
                break;
            }
        std::lock_guard lock(cache_mutex_);
        stock_deck_tried_ = true;
        stock_deck_ = found;
        return stock_deck_;
    }
    std::map<std::string, Geometry> skins_; // ==== Custom Cosmetics meshes ==== the skin a top leaves bare, by top + skin + parts
    std::map<std::string, Geometry> own_torsos_; // a top's own torso skin mesh, by its file and the skin tone's material
    std::map<std::uint64_t, Geometry> under_; // an item's "base_under": its base model as the part "<slot>Under", by model
    std::map<std::string, Geometry> under_trimmed_; // that, without what comes within 2 cm of the item's mesh, by model + item
    std::map<std::string, Geometry> arms_trimmed_;  // the arms without what a top with its own mesh covers, by arms + top
    std::array<Geometry, 2> undershirt_body_{};      // ==== foreign cosmetics ==== Skate 3's fitted undershirt (InnerTorso), male [0] / female [1]
    std::array<bool, 2> undershirt_tried_{};
    // ==== foreign cosmetics ==== Skate 3's head (head_mesh): the scalp a Skate 1 cut's cap lies on; ==== marquee items ==== the women's
    // (female_thin_head) [1]: a marquee hat or cut on a woman is moved onto hers
    std::array<Geometry, 2> head_body_{};
    std::array<bool, 2> head_tried_{};
    // ==== foreign cosmetics ==== the Skate 3 parts above are looked up once, under this lock for the whole lookup: parts built at once
    // (pants and a belt) wait for the first lookup instead of finding it begun and empty (their geometry is cached: it must not be made
    // without them). Recursive: a lookup may take another under it.
    std::recursive_mutex reference_mutex_;
    const assets::CasPartGeometry* skate3_head(bool female = false) {
        const std::size_t k = female ? 1 : 0;
        std::lock_guard reference(reference_mutex_);
        if (head_tried_[k]) return head_body_[k].get();
        head_tried_[k] = true;
        Geometry found;
        for (const auto& [id, m] : cdb()->models) {
            if (m.slot != "Rostral" || m.name != (female ? "female_thin_head" : "head_mesh") || assets::foreign_model_source(id) != assets::CosmeticSource::skate3) continue;
            try {
                found = std::make_shared<assets::CasPartGeometry>(assets::read_cas_part_geometry(read(assets::cas_model_path(m)), "Rostral"));
                break;
            } catch (const std::exception& e) { std::cout << "CAS head " << m.name << " not read: " << e.what() << '\n'; }
        }
        head_body_[k] = found;
        return found.get();
    }
    // ==== marquee items ==== Skate 3's head of that gender as a new skater wears it: its face targets at the sliders' defaults (the
    // neutral face is made of them part-way in, cas_morph_weight), the surface a marquee hat is kept outside
    std::array<Geometry, 2> head_worn_{};
    const assets::CasPartGeometry* skate3_head_worn(bool female) {
        const std::size_t k = female ? 1 : 0;
        std::lock_guard reference(reference_mutex_);
        if (head_worn_[k]) return head_worn_[k].get();
        const auto* head = skate3_head(female);
        if (!head) return nullptr;
        auto worn = std::make_shared<assets::CasPartGeometry>(*head);
        const assets::CasMorphValues neutral;
        for (const auto& t : worn->morphs)
            if (const float w = assets::cas_morph_weight(t.name, neutral); w != 0.f && t.position.size() == worn->model.vertices.size())
                for (std::size_t v = 0; v < t.position.size(); ++v)
                    for (int a = 0; a < 3; ++a) worn->model.vertices[v].position[a] += w * t.position[v][a];
        head_worn_[k] = worn;
        return worn.get();
    }
    // ==== marquee items ==== a marquee character's own head (its recipe's Rostral part, the item's MarqueeHead), moved onto Skate 3's
    // skeleton of that gender as its items are (marquee_rebind): the surface its hats and hair were made over; nullptr without one
    std::map<std::string, Geometry> marquee_heads_;
    const assets::CasPartGeometry* marquee_head(const std::string& file, bool female) {
        if (file.empty()) return nullptr;
        std::lock_guard reference(reference_mutex_);
        const auto key = file + (female ? " female" : "");
        if (const auto it = marquee_heads_.find(key); it != marquee_heads_.end()) return it->second.get();
        Geometry found;
        try {
            auto head = std::make_shared<assets::CasPartGeometry>(assets::read_cas_part_geometry(read(file), "Rostral"));
            if (head->model.skin) marquee_rebind(*head, female, file);
            found = std::move(head);
        } catch (const std::exception& e) { std::cout << "CAS marquee head " << file << " not read: " << e.what() << '\n'; }
        marquee_heads_[key] = found;
        return found.get();
    }
    std::map<std::string, std::pair<Geometry, std::string>> leg_body_; // ==== body base ==== by leg type: the part, its name
    // ==== body base ==== Skate 3's male legs of that LegModelType without socks (the Body Shape targets a Skate 1 leg takes); nullptr
    // without one
    const assets::CasPartGeometry* leg_body(const std::string& type, std::string* name = nullptr) {
        if (type.empty()) return nullptr;
        std::lock_guard reference(reference_mutex_);
        if (const auto it = leg_body_.find(type); it != leg_body_.end()) { if (name) *name = it->second.second; return it->second.first.get(); }
        Geometry found;
        std::string found_name;
        for (const bool bare_only : {true, false}) {
            for (const auto& [id, m] : cdb()->models) {
                if (m.slot != "Leg" || assets::foreign_model_source(id) != assets::CosmeticSource::skate3 || m.attribute("Gender") != "male") continue;
                if (m.attribute("LegModelType") != type) continue;
                const auto socks = m.attribute("RequiresSockStyle");
                if (bare_only && !socks.empty() && socks != "none") continue;
                try {
                    found = std::make_shared<assets::CasPartGeometry>(assets::read_cas_part_geometry(read(assets::cas_model_path(m)), "Leg"));
                    found_name = m.name;
                    break;
                } catch (const std::exception& e) { std::cout << "CAS legs " << m.name << " not read: " << e.what() << '\n'; }
            }
            if (found) break;
        }
        leg_body_[type] = {found, found_name};
        if (name) *name = found_name;
        return found.get();
    }
    std::array<std::optional<std::unordered_map<std::string, std::array<float, 16>>>, 2> skate3_binds_; // ==== body base ==== male [0] / female [1]
    // ==== body base ==== Skate 3's inverse bind of each joint (upper-case name) for that gender, from its own parts: the undershirt, the
    // shoulder-down arms, jeans, a head and a pair of shoes (the joints a Skate 1 part can be weighted to)
    const std::unordered_map<std::string, std::array<float, 16>>& skate3_binds(bool female) {
        std::lock_guard reference(reference_mutex_);
        auto& out = skate3_binds_[female ? 1 : 0];
        if (out) return *out;
        out.emplace();
        std::vector<const assets::CasPartGeometry*> parts{undershirt_body(female), arm_body(female, "shoulder"), pants_body(female)};
        std::vector<Geometry> read_here;
        for (const std::string slot : {"Rostral", "Feet"})
            for (const auto& [id, m] : cdb()->models) {
                if (m.slot != slot || assets::foreign_model_source(id) != assets::CosmeticSource::skate3) continue;
                if (slot == "Rostral" && (m.attribute("Gender") == "female") != female) continue;
                try {
                    read_here.push_back(std::make_shared<assets::CasPartGeometry>(assets::read_cas_part_geometry(read(assets::cas_model_path(m)), slot)));
                    break;
                } catch (const std::exception&) {}
            }
        for (const auto& g : read_here) parts.push_back(g.get());
        for (const auto* part : parts) {
            if (!part || !part->model.skin) continue;
            const auto& s = *part->model.skin;
            for (std::size_t j = 0; j < s.joint_names.size() && j < s.inverse_bind.size(); ++j) {
                std::string n = s.joint_names[j];
                for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                out->emplace(std::move(n), s.inverse_bind[j]);
            }
        }
        std::cout << "CAS Skate 3 joint binds (" << (female ? "female" : "male") << "): " << out->size() << " joints\n";
        return *out;
    }
    // ==== marquee items ==== (SKATE3_CAS_ONLY_SLOTS, the pictures of the small items drawn alone) the item grown about its middle to some
    // 35 cm across (at most 12 times): in the standing shot a ring is some 10 pixels, its picture that blown up to 256 (a blur). Its middle
    // is that of the points on the joint most of them follow; a piece far from it (Big Black's ring's 14 points on the head) is left out.
    static Geometry grown_for_picture(const assets::CasPartGeometry& part, const std::string& slot) {
        auto g = std::make_shared<assets::CasPartGeometry>(part);
        auto& v = g->model.vertices;
        if (v.empty()) return g;
        std::vector<int> main_joint(v.size(), -1);
        std::map<int, std::size_t> count;
        if (g->model.skin && g->model.skin->joints.size() == v.size() && g->model.skin->weights.size() == v.size())
            for (std::size_t i = 0; i < v.size(); ++i) {
                std::size_t best = 0;
                for (std::size_t k = 1; k < 4; ++k)
                    if (g->model.skin->weights[i][k] > g->model.skin->weights[i][best]) best = k;
                ++count[main_joint[i] = g->model.skin->joints[i][best]];
            }
        int main = -1;
        std::size_t most = 0;
        for (const auto& [joint, n] : count)
            if (n > most) most = n, main = joint;
        std::array<float, 3> low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
        for (std::size_t i = 0; i < v.size(); ++i)
            if (main_joint[i] == main)
                for (std::size_t a = 0; a < 3; ++a) low[a] = std::min(low[a], v[i].position[a]), high[a] = std::max(high[a], v[i].position[a]);
        std::array<float, 3> centre{};
        float extent = 0.f;
        for (std::size_t a = 0; a < 3; ++a) centre[a] = 0.5f * (low[a] + high[a]), extent = std::max(extent, high[a] - low[a]);
        const float grow = std::clamp(0.35f / std::max(extent, 1e-3f), 1.f, 12.f), reach = std::max(0.2f, 1.5f * extent);
        const auto away = [&](std::uint32_t i) {
            const float dx = v[i].position[0] - centre[0], dy = v[i].position[1] - centre[1], dz = v[i].position[2] - centre[2];
            return std::sqrt(dx * dx + dy * dy + dz * dz) > reach;
        };
        auto& indices = g->model.indices;
        std::vector<std::uint32_t> kept;
        for (std::size_t t = 0; t + 2 < indices.size(); t += 3)
            if (!away(indices[t]) && !away(indices[t + 1]) && !away(indices[t + 2])) kept.insert(kept.end(), indices.begin() + static_cast<std::ptrdiff_t>(t), indices.begin() + static_cast<std::ptrdiff_t>(t + 3));
        const auto dropped = (indices.size() - kept.size()) / 3;
        indices = std::move(kept);
        for (auto& x : v)
            for (std::size_t a = 0; a < 3; ++a) x.position[a] = centre[a] + grow * (x.position[a] - centre[a]);
        g->morphs.clear(); // (the body-shape targets' moves are the item's own size: not drawn in a picture)
        std::cout << "CAS picture " << slot << ": grown x" << grow << " about its middle (" << extent * 100.f << " cm across)"
                  << (dropped ? ", " + std::to_string(dropped) + " far triangles left out" : std::string()) << '\n';
        return g;
    }
    // ==== marquee items ==== (geometry() above) `g`, bound to its character's skeleton, moved onto Skate 3's of that gender: each point v
    // to sum_j w_j * B_j * IBc_j * v (IBc_j its own inverse bind, B_j Skate 3's bind of that joint), then Skate 3's inverse binds for its
    // joints. A joint Skate 3's parts have no bind for keeps its own (the point moves with it as it was).
    // rigid_head: (2026-12-07) a mask over the whole head (Part::head_mask, the Deerman's balaclava) moves as one piece with the Head joint and
    // is skinned to it alone: point by point by its face joints (the cigarette's way: the characters' face rigs sit 2-5 cm from Skate 3's)
    // it came out a few centimetres too high and bent, the eye holes over the brows and the mouth hole over the nose
    void marquee_rebind(assets::CasPartGeometry& g, bool female_skater, const std::string& name, bool rigid_head = false) {
        auto& skin = *g.model.skin;
        const auto& female = skate3_binds(female_skater); // (the target skeleton: the skater's gender)
        const auto apply = [](const std::array<float, 16>& m, const std::array<float, 3>& p) { // column-major, translation 12..14
            return std::array<float, 3>{m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12], m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13],
                                        m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14]};
        };
        const auto inverse = [](const std::array<float, 16>& m) { // an affine matrix's inverse
            const float a = m[0], b = m[4], c = m[8], d = m[1], e = m[5], f = m[9], gg = m[2], h = m[6], i = m[10];
            const float det = a * (e * i - f * h) - b * (d * i - f * gg) + c * (d * h - e * gg);
            std::array<float, 16> out{};
            if (std::abs(det) < 1e-12f) return m;
            const float s = 1.f / det;
            const float r[3][3] = {{(e * i - f * h) * s, (c * h - b * i) * s, (b * f - c * e) * s},
                                   {(f * gg - d * i) * s, (a * i - c * gg) * s, (c * d - a * f) * s},
                                   {(d * h - e * gg) * s, (b * gg - a * h) * s, (a * e - b * d) * s}};
            for (int row = 0; row < 3; ++row) {
                for (int col = 0; col < 3; ++col) out[col * 4 + row] = r[row][col];
                out[12 + row] = -(r[row][0] * m[12] + r[row][1] * m[13] + r[row][2] * m[14]);
            }
            out[15] = 1.f;
            return out;
        };
        const auto multiply = [](const std::array<float, 16>& a, const std::array<float, 16>& b) { // column-major: a after b
            std::array<float, 16> o{};
            for (int c = 0; c < 4; ++c)
                for (int r = 0; r < 4; ++r)
                    for (int k = 0; k < 4; ++k) o[static_cast<std::size_t>(c * 4 + r)] += a[static_cast<std::size_t>(k * 4 + r)] * b[static_cast<std::size_t>(c * 4 + k)];
            return o;
        };
        // ==== marquee hand props ==== the `_prop` recipes' held props (phone, camera, cup, bottle, can, pen, crowbar, bolt cutter, horn) are
        // skinned to the skater rig's prop joint RIGHT_PROP, a root joint bound at the origin that the pros' own clips place in model
        // space; Skate 3's skater has no such joint (its props sat on the floor). They ride the right hand with the grip TU3's clips
        // give that joint in the hand's frame, read with `skate3_clip_bank_list PedestrianSkeletonPres.abin --hold PEDESTRIAN_RIG_TPOSE
        // RIGHTHAND RIGHTHANDPROP <clip>` (first frame, the prop channel taken as a model-space placement as the sign-up characters do,
        // research/CHALLENGE_SIGNUP_CHARACTERS.md 4): the cameras PHOT_STAND_IDLE_N_0_CYC's (Attiba's / Reda's two-hand hold), the
        // rest IP_WNDR_STNDWHORN_IDLE1_0_CYC's (Seb's one-hand horn). Columns x, y, z, translation (m).
        static constexpr std::array<float, 16> camera_grip{0.4247f, -0.9038f, -0.0458f, 0.f, 0.6996f, 0.3649f, -0.6111f, 0.f,
                                                           0.5693f, 0.2294f, 0.7875f, 0.f, 0.1033f, -0.0081f, 0.0083f, 1.f};
        static constexpr std::array<float, 16> hand_grip{0.1701f, -0.9293f, -0.3383f, 0.f, 0.3693f, 0.3756f, -0.8520f, 0.f,
                                                         0.9157f, 0.0184f, 0.4084f, 0.f, 0.0782f, -0.0069f, -0.0064f, 1.f};
        const bool camera = name.find("camera") != std::string::npos;
        std::vector<std::optional<std::array<float, 16>>> theirs(skin.joint_names.size()); // Skate 3's inverse bind of each joint (the target)
        std::vector<std::array<float, 16>> move(skin.joint_names.size());                // a joint's bind-space move: B_j * IBc_j
        std::size_t moved_joints = 0, prop_joints = 0;
        for (std::size_t j = 0; j < skin.joint_names.size() && j < skin.inverse_bind.size(); ++j) {
            std::string n = skin.joint_names[j];
            for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            if (const auto it = female.find(n); it != female.end()) {
                theirs[j] = it->second;
                move[j] = multiply(inverse(it->second), skin.inverse_bind[j]);
                ++moved_joints;
            } else if (const auto hand = female.find("RIGHTHAND"); n == "RIGHT_PROP" && hand != female.end()) {
                theirs[j] = hand->second;
                move[j] = multiply(inverse(hand->second), multiply(camera ? camera_grip : hand_grip, skin.inverse_bind[j]));
                skin.joint_names[j] = "RightHand"; // (the joint table merges names case-insensitively: a part with its own RightHand shares it)
                ++moved_joints, ++prop_joints;
            }
        }
        if (!moved_joints || skin.joints.size() != g.model.vertices.size() || skin.weights.size() != g.model.vertices.size()) return;
        if (rigid_head) { // every point on the Head joint, moved by its bind move alone
            std::size_t head = skin.joint_names.size();
            for (std::size_t j = 0; j < skin.joint_names.size(); ++j) {
                std::string n = skin.joint_names[j];
                for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                if (n == "HEAD" && theirs[j]) head = j;
            }
            if (head < skin.joint_names.size())
                for (std::size_t v = 0; v < g.model.vertices.size(); ++v) {
                    const auto h = static_cast<std::uint8_t>(head);
                    skin.joints[v] = {h, h, h, h};
                    skin.weights[v] = {1.f, 0.f, 0.f, 0.f};
                }
            else std::cout << "CAS marquee " << name << ": no Head joint, moved by its own joints\n";
        }
        const auto turn = [](const std::array<float, 16>& m, const std::array<float, 3>& d) { // a direction (no translation)
            return std::array<float, 3>{m[0] * d[0] + m[4] * d[1] + m[8] * d[2], m[1] * d[0] + m[5] * d[1] + m[9] * d[2], m[2] * d[0] + m[6] * d[1] + m[10] * d[2]};
        };
        for (std::size_t v = 0; v < g.model.vertices.size(); ++v) {
            auto& vertex = g.model.vertices[v];
            const std::array<float, 3> p{vertex.position[0], vertex.position[1], vertex.position[2]};
            // the authored frame (cas_part_geometry.cpp: normal = T, decal_uv = B.xy, the tangent_frame bytes B.z) turns with the point
            float bz = 0.f;
            std::memcpy(&bz, vertex.tangent_frame, sizeof bz);
            const std::array<float, 3> t{vertex.normal[0], vertex.normal[1], vertex.normal[2]}, b{vertex.decal_uv[0], vertex.decal_uv[1], bz};
            std::array<float, 3> sum{}, ts{}, bs{};
            float total = 0.f;
            for (int k = 0; k < 4; ++k) {
                const float w = skin.weights[v][static_cast<std::size_t>(k)];
                const auto j = skin.joints[v][static_cast<std::size_t>(k)];
                if (w <= 0.f || j >= skin.joint_names.size()) continue;
                const auto q = theirs[j] ? apply(move[j], p) : p;
                const auto tq = theirs[j] ? turn(move[j], t) : t, bq = theirs[j] ? turn(move[j], b) : b;
                for (std::size_t a = 0; a < 3; ++a) sum[a] += w * q[a], ts[a] += w * tq[a], bs[a] += w * bq[a];
                total += w;
            }
            if (total <= 0.f) continue;
            const auto length = [](const std::array<float, 3>& d) { return std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); };
            const float tl = length(t), bl = length(b), tsl = length(ts), bsl = length(bs);
            for (std::size_t a = 0; a < 3; ++a) {
                vertex.position[a] = sum[a] / total;
                if (tsl > 1e-6f) vertex.normal[a] = ts[a] * tl / tsl; // (the authored lengths kept)
            }
            if (bsl > 1e-6f) {
                vertex.decal_uv[0] = bs[0] * bl / bsl, vertex.decal_uv[1] = bs[1] * bl / bsl;
                bz = bs[2] * bl / bsl;
                std::memcpy(vertex.tangent_frame, &bz, sizeof bz);
            }
        }
        for (std::size_t j = 0; j < skin.joint_names.size(); ++j)
            if (theirs[j]) skin.inverse_bind[j] = *theirs[j];
        std::cout << "CAS marquee " << name << ": moved onto Skate 3's " << (female_skater ? "female" : "male") << " skeleton (" << moved_joints << " of "
                  << skin.joint_names.size() << " joints" << (prop_joints ? camera ? "; in the right hand, the camera grip" : "; in the right hand" : "") << ")\n";
    }
    std::map<std::string, std::pair<Geometry, std::string>> arm_body_; // ==== foreign cosmetics ==== by gender + arm type: the part, its name
    // ==== foreign cosmetics ==== Skate 3's arms of that gender and ArmModelType (the arms a top's ArmModelRequired asks for: the sleeve
    // must cover their top); nullptr without one
    const assets::CasPartGeometry* arm_body(bool female, const std::string& type, std::string* name = nullptr) {
        if (type.empty()) return nullptr;
        std::lock_guard reference(reference_mutex_);
        const std::string key = (female ? "f " : "m ") + type;
        if (const auto it = arm_body_.find(key); it != arm_body_.end()) { if (name) *name = it->second.second; return it->second.first.get(); }
        Geometry found;
        std::string found_name;
        for (const auto& [id, m] : cdb()->models) {
            if (m.slot != "Arm" || assets::foreign_model_source(id) != assets::CosmeticSource::skate3) continue;
            if ((m.attribute("Gender") == "female") != female || m.attribute("ArmModelType") != type) continue;
            try {
                found = std::make_shared<assets::CasPartGeometry>(assets::read_cas_part_geometry(read(assets::cas_model_path(m)), "Arm"));
                found_name = m.name;
                break;
            } catch (const std::exception& e) { std::cout << "CAS arms " << m.name << " not read: " << e.what() << '\n'; }
        }
        arm_body_[key] = {found, found_name};
        if (name) *name = found_name;
        return found.get();
    }
    std::array<Geometry, 2> pants_body_{};           // ==== foreign cosmetics ==== a pair of Skate 3's long pants with body-shape targets
    std::array<bool, 2> pants_tried_{};
    std::array<std::string, 2> pants_name_{};
    // ==== foreign cosmetics ==== a pair of Skate 3's long pants (no leg skin needed) of that gender that carries fat / thin targets, jeans first:
    // the body shape a Skate 1 pants / belt takes (transfer_morphs); nullptr without one
    const assets::CasPartGeometry* pants_body(bool female, std::string* name = nullptr) {
        const std::size_t k = female ? 1 : 0;
        std::lock_guard reference(reference_mutex_);
        if (pants_tried_[k]) { if (name) *name = pants_name_[k]; return pants_body_[k].get(); }
        pants_tried_[k] = true;
        Geometry found;
        std::string found_name;
        for (const bool jeans_only : {true, false}) {
            for (const auto& [id, m] : cdb()->models) {
                if (m.slot != "Pants" || assets::foreign_model_source(id) != assets::CosmeticSource::skate3) continue;
                if ((m.attribute("Gender") == "female") != female || !m.attribute("LegModelRequired").empty()) continue;
                if (jeans_only && m.name.find("jean") == std::string::npos) continue;
                try {
                    auto g = std::make_shared<assets::CasPartGeometry>(assets::read_cas_part_geometry(read(assets::cas_model_path(m)), "Pants"));
                    if (g->morphs.empty()) continue;
                    found = g;
                    found_name = m.name;
                    break;
                } catch (const std::exception&) {}
            }
            if (found) break;
        }
        pants_body_[k] = found;
        pants_name_[k] = found_name;
        if (name) *name = found_name;
        return found.get();
    }
    std::map<std::pair<int, bool>, Geometry> bare_torso_body_; // ==== foreign cosmetics ==== by game + gender
    // ==== foreign cosmetics ==== a game's bare torso of that gender, arms included (arms_female_wholetorso_female / male_arms_wholetorso_male:
    // the body its tops were made over, assets::retarget_garment); nullptr without one
    const assets::CasPartGeometry* bare_torso_body(assets::CosmeticSource source, bool female) {
        std::lock_guard reference(reference_mutex_);
        const std::pair<int, bool> key{static_cast<int>(source), female};
        if (const auto it = bare_torso_body_.find(key); it != bare_torso_body_.end()) return it->second.get();
        Geometry found;
        for (const auto id : cdb()->model_order) {
            const auto m = cdb()->models.find(id);
            if (m == cdb()->models.end() || m->second.slot != "OuterTorso" || assets::foreign_model_source(id) != source) continue;
            if ((m->second.attribute("Gender") == "female") != female || m->second.name.find("wholetorso") == std::string::npos) continue;
            try {
                found = std::make_shared<assets::CasPartGeometry>(assets::read_cas_part_geometry(read(assets::cas_model_path(m->second)), "OuterTorso"));
                break;
            } catch (const std::exception& e) { std::cout << "CAS bare torso " << m->second.name << " not read: " << e.what() << '\n'; }
        }
        bare_torso_body_[key] = found;
        return found.get();
    }
    // ==== foreign cosmetics ==== Skate 3's InnerTorso part of that gender (the body a Skate 2 / Skate 1 top is kept outside); nullptr without one
    const assets::CasPartGeometry* undershirt_body(bool female) {
        const std::size_t k = female ? 1 : 0;
        std::lock_guard reference(reference_mutex_);
        if (undershirt_tried_[k]) return undershirt_body_[k].get();
        undershirt_tried_[k] = true;
        Geometry found;
        for (const auto& [id, m] : cdb()->models) {
            if (m.slot != "InnerTorso" || assets::foreign_model_source(id) != assets::CosmeticSource::skate3) continue;
            if ((m.attribute("Gender") == "female") != female) continue;
            try {
                found = std::make_shared<assets::CasPartGeometry>(assets::read_cas_part_geometry(read(assets::cas_model_path(m)), "InnerTorso"));
                break;
            } catch (const std::exception& e) { std::cout << "CAS undershirt body " << m.name << " not read: " << e.what() << '\n'; }
        }
        undershirt_body_[k] = found;
        return found.get();
    }
    std::future<Built> job_;
    std::optional<Request> pending_;
    std::mutex shown_mutex_;
    std::optional<assets::SkaterModel> shown_;
    std::vector<Geometry> shown_parts_;
    std::string shown_key_;
    std::optional<Request> shown_request_;
};

} // namespace skate3::viewer::host
