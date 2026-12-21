// SPDX-License-Identifier: GPL-3.0-only
// Console check of TU3's challenge stategraphs: reads a challenge from the retail db.big (+ DLC packs) at run time, loads its
// Lua handlers into the challenge runtime and (with --party) plays a scripted Party Play game against the headless party game.
//   skate3_challenge_lab <db.big> <challenge> [--dlc pack.big ...] [--list] [--fields a,b] [--party N] [--script FILE]
//                        [--frames N (default 72000 = 20 min at 60 Hz)] [--trace]
//   --party-all N: every placed Party Play challenge (types 53 / 4 / 33 / 32 with a World that has a WorldStream; base + the
//   --dlc packs) played headless with N players and the auto policy; prints one line each and fails if any does not finish.
#include "skate3/missions/challenge_data.hpp"
#include "skate3/missions/challenge_natives.hpp"
#include "skate3/missions/skate2_challenge.hpp" // ==== online ====
#include "../deck_viewer/online_one_up_carry.hpp" // ==== online 0.3.7 1-Up join ==== (the lab's --one-up-join)
#include "skate3/assets/park_world_data.hpp"
#include "skate3/assets/game_data.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cmath>

#include <fstream>
#include <iostream>
#include <sstream>

using namespace skate3::missions;

namespace {
std::string show(const ChallengeValue& v, int depth = 0) {
    switch (v.kind) {
    case ChallengeValue::Kind::Nil: return "nil";
    case ChallengeValue::Kind::Bool: return v.b ? "true" : "false";
    case ChallengeValue::Kind::Number: { std::ostringstream o; o << v.n; return o.str(); }
    case ChallengeValue::Kind::String: return "\"" + v.s + "\"";
    default: {
        if (depth > 2) return "{...}";
        std::string s = v.kind == ChallengeValue::Kind::Opaque ? "<" + v.s + ">{" : "{";
        bool first = true;
        for (const auto& i : v.items) { s += (first ? "" : ", ") + show(i, depth + 1); first = false; }
        for (const auto& [k, f] : v.fields) { s += (first ? "" : ", ") + k + "=" + show(f, depth + 1); first = false; }
        return s + "}";
    }
    }
}
} // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "usage: skate3_challenge_lab <db.big> <challenge> [--dlc pack] [--list] [--fields a,b] [--party N] [--script F]"
                     " [--frames N] [--trace]\n";
        return 2;
    }
    std::vector<std::filesystem::path> dlc;
    bool list = false, trace = false, auto_play = false, all_fields = false, manuals = false;
    std::string strings;
    bool online = false; int game_mode = 2; // ==== online ==== --online: the Online natives answer as in a network game; --game-mode N
    std::string fields, script, spatial;
    std::string skate2_db; bool skate2_games = false, skate2_all = false, skate2_own = false; // ==== online ====
    bool one_up_online = false; // ==== online 1-Up turn ====
    bool one_up_join = false;   // ==== online 0.3.7 1-Up join ====
    bool last_run_window = false; // ==== QOL: the last run's two seconds ====
    int party = 0, party_all = 0, rematches = 0, frames = 60 * 60 * 20; // 20 min: 4-player Spot Battles with TU3's fades run ~16
    for (int i = 3; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--dlc" && i + 1 < argc) dlc.emplace_back(argv[++i]);
        else if (a == "--list") list = true;
        else if (a == "--trace") trace = true;
        else if (a == "--all-fields") all_fields = true;
        else if (a == "--manuals") manuals = true;
        else if (a == "--auto") auto_play = true;
        else if (a == "--online") online = true;
        else if (a == "--strings" && i + 1 < argc) strings = argv[++i]; // "state:message": the handler chunk's text constants
        else if (a == "--game-mode" && i + 1 < argc) game_mode = std::stoi(argv[++i]);
        else if (a == "--spatial" && i + 1 < argc) spatial = argv[++i];
        else if (a == "--fields" && i + 1 < argc) fields = argv[++i];
        else if (a == "--party" && i + 1 < argc) party = std::stoi(argv[++i]);
        else if (a == "--party-all" && i + 1 < argc) party_all = std::stoi(argv[++i]);
        else if (a == "--rematch" && i + 1 < argc) rematches = std::stoi(argv[++i]);
        else if (a == "--script" && i + 1 < argc) script = argv[++i];
        else if (a == "--frames" && i + 1 < argc) frames = std::stoi(argv[++i]);
        else if (a == "--skate2" && i + 1 < argc) skate2_db = argv[++i]; // ==== online ==== Skate 2 db.big: the grafted template challenge
        else if (a == "--skate2-games") skate2_games = true;           // ==== online ==== the Skate 3 games the Rust port offers
        else if (a == "--skate2-all") skate2_all = true;               // ==== online ==== build + load every offered game
        else if (a == "--skate2-own") skate2_own = true;               // ==== skate 2 party play ==== argv[2]: one of Skate 2's own games
        else if (a == "--one-up-online") one_up_online = true;         // ==== online 1-Up turn ==== the online 1-Up's graph and turn calls
        else if (a == "--one-up-join") one_up_join = true;             // ==== online 0.3.7 1-Up join ==== a 1-Up joined in play
        else if (a == "--last-run-window") last_run_window = true;     // ==== QOL: the last run's two seconds ==== a Spot Battle's runs' ends
    }
    try {
        // ==== skate 2 party play ==== --skate2 <Skate 2 db.big> --skate2-own: Skate 2's own online games (argv[2] "list": every one
        // with its type and net type; else that game's fields, its records' values as build_skate2_own_challenge reads them).
        if (skate2_own && !skate2_db.empty()) {
            const auto skate2 = std::make_shared<const Skate2Database>(skate2_db);
            if (std::string_view(argv[2]) == "list") {
                std::vector<std::string> warnings;
                for (const auto& g : skate2_own_online_games(*skate2, &warnings))
                    std::cout << "SKATE2_OWN " << g.name << " type=" << g.game_type << " net=" << g.net_type << " location=" << g.location << " title=" << g.title_id << '\n';
                for (const auto& w : warnings) std::cout << "WARNING " << w << '\n';
                return 0;
            }
            std::string error;
            const auto c = build_skate2_own_challenge(skate2, argv[2], &error);
            if (!c) { std::cout << "SKATE2_OWN " << argv[2] << ": ERROR " << error << '\n'; return 1; }
            std::cout << "SKATE2_OWN " << argv[2] << " type=" << c->skate3.type << " net=" << c->net_type << " template=" << c->template_name << " graph=" << c->graph.name
                      << " start=" << c->skate3.start_locator << " title=" << c->skate3.title_id << '\n';
            for (const auto& f : c->fields)
                if (list || !f.source.starts_with("parent"))
                    std::cout << "  FIELD " << f.provider << '.' << f.name << " [" << f.type << "] <- " << f.source << " = " << show(f.value) << '\n';
            for (const auto& h : c->hulls) std::cout << "  HULL " << h << '\n';
            if (!strings.empty()) // --strings <text>: the handlers whose chunk holds that text (a native's name ...)
                for (const auto& s : c->graph.states)
                    for (const auto& h : s.handlers)
                        if (std::search(h.bytecode.begin(), h.bytecode.end(), strings.begin(), strings.end()) != h.bytecode.end())
                            std::cout << "  HAS " << strings << " in " << s.name << ':' << h.message << '\n';
            if (!fields.empty()) // --fields a,b,c: those names as `self` answers them
                for (std::size_t p = 0; p <= fields.size();) {
                    const auto q = std::min(fields.find(',', p), fields.size());
                    const auto name = fields.substr(p, q - p);
                    const auto v = c->data->field(name);
                    std::cout << "  SELF " << name << " = " << (v ? show(*v) : std::string("(none)")) << '\n';
                    if (v) { // the struct bytes each value carries (VisualIndicators' items: TU3 decodes type / spline / style from them)
                        std::cout << "    raw " << v->raw.size() << " bytes, kind " << static_cast<int>(v->kind);
                        for (const auto& i : v->items) std::cout << "; item kind " << static_cast<int>(i.kind) << " raw " << i.raw.size();
                        std::cout << '\n';
                    }
                    p = q + 1;
                }
            return 0;
        }
        ChallengeDatabase db(argv[1], dlc);
        for (const auto& w : db.warnings()) std::cout << "WARNING " << w << '\n';
        // ==== online ==== --skate2 <Skate 2 db.big>: the challenge the Rust port runs for a Skate 3 game of type 4 / 53 / 31
        // (skate2_challenge.hpp); --skate2-games lists the offered games, --skate2-all builds and loads every one.
        if (!skate2_db.empty() || skate2_games) {
            const std::filesystem::path db_big = argv[1];
            const auto data_dir = db_big.parent_path().parent_path();
            std::vector<std::string> warnings;
            const auto games = skate2_online_games(db, db_big, data_dir, &warnings);
            for (const auto& w : warnings) std::cout << "WARNING " << w << '\n';
            if (skate2_games) {
                for (const auto& g : games) {
                    char key[24];
                    std::snprintf(key, sizeof key, "%016llX", static_cast<unsigned long long>(g.key));
                    std::cout << "SKATE2_GAME " << g.name << " key=" << key << " type=" << g.game_type << " net=" << g.net_type << " district=" << g.district
                              << " location=" << g.location << " title=" << g.title_id << (g.buildable ? "" : " (not built)") << '\n';
                }
                std::cout << "SKATE2_GAMES " << games.size() << '\n';
                if (skate2_db.empty()) return 0;
            }
            const auto skate2 = std::make_shared<const Skate2Database>(skate2_db);
            const auto check = [&](const std::string& name, bool verbose) {
                std::string error;
                const auto c = build_skate2_online_challenge(skate2, db, db_big, name, &error);
                if (!c) { std::cout << "SKATE2 " << name << ": ERROR " << error << '\n'; return false; }
                std::size_t handlers = 0;
                for (const auto& s : c->graph.states) handlers += s.handlers.size();
                std::cout << "SKATE2 " << name << " type=" << c->skate3.type << " net=" << c->net_type << " template=" << c->template_name << " graph=" << c->graph.name
                          << ": " << c->graph.states.size() << " states, " << handlers << " handlers, " << c->fields.size() << " fields, " << c->wrappers.size() << " wrapper sources\n";
                for (const auto& w : c->warnings) std::cout << "  WARNING " << w << '\n';
                for (const auto& r : c->records) std::cout << "  RECORD " << r << '\n';
                if (verbose) {
                    for (const auto& s : c->graph.states) {
                        std::cout << "  STATE " << s.name << ':';
                        for (const auto& h : s.handlers) {
                            char key[24];
                            std::snprintf(key, sizeof key, "%016llx", static_cast<unsigned long long>(h.key));
                            std::cout << ' ' << h.message << '[' << key << "](" << h.bytecode.size() << ')';
                        }
                        std::cout << '\n';
                    }
                    for (const auto& f : c->fields)
                        if (list || !f.source.starts_with("parent") || f.source.find("S3") != std::string::npos)
                            std::cout << "  FIELD " << f.provider << '.' << f.name << " [" << f.type << "] <- " << f.source << " = " << show(f.value) << '\n';
                    for (const auto& h : c->hulls) std::cout << "  HULL " << h << '\n';
                    for (const auto& w : c->wrappers) {
                        std::cout << "  WRAPPER " << w.chunk_name << ':';
                        for (const auto k : w.handlers) { char key[24]; std::snprintf(key, sizeof key, "%016llX", static_cast<unsigned long long>(k)); std::cout << ' ' << w.prefix << key; }
                        std::cout << '\n';
                    }
                }
                // The runtime's skate2_rules give Skate 2's handler order themselves (no global-handler move needed).
                ChallengeRuntime rt(skate2_port_graph(*c, false), c->data, c->skate3.key);
                rt.skate2_rules = true;
                int bad = 0;
                for (const auto& l : rt.take_log()) { std::cout << "  " << l << '\n'; ++bad; }
                const auto unbound = skate2_unbound_wrappers(rt, *c);
                for (const auto k : unbound) { std::printf("  UNBOUND wrapper of %016llX\n", static_cast<unsigned long long>(k)); ++bad; }
                std::cout << "  LOADED " << (bad ? "with errors" : "every handler chunk and wrapper") << '\n';
                if (bad || party <= 0 || skate2_all) return bad == 0;
                // --party N [--online --game-mode 5] [--auto]: the grafted challenge played headless (HeadlessPartyGame, skate2_mode)
                HeadlessPartyGame game(party);
                game.auto_play = auto_play;
                game.self = c->data;
                game.online_mode = online;
                game.skate2_mode = true;
                ChallengeContext ctx;
                ctx.game_mode = game_mode;
                ctx.challenge_name = c->skate3.name;
                ctx.challenge_type = c->skate3.type;
                game.context = &ctx;
                register_challenge_natives(rt, game, ctx);
                rt.trace_calls = trace;
                rt.start();
                bool finished = false;
                for (int f = 0; f < frames && !finished; ++f) {
                    game.frame(rt, f);
                    rt.tick();
                    for (const auto& l : rt.take_log())
                        if (trace || l.starts_with("STATE") || l.starts_with("ERROR") || l.starts_with("MISSING") || l.starts_with("print")) std::cout << "[" << f << "] " << l << '\n';
                    for (const auto& l : game.take_log()) std::cout << "[" << f << "] GAME " << l << '\n';
                    for (const auto& l : std::exchange(ctx.trace, {}))
                        if (trace || l.starts_with("Race.")) std::cout << "[" << f << "] NATIVE " << l << '\n';
                    if (game.finished()) { std::cout << "FINISHED at frame " << f << '\n'; finished = true; }
                }
                std::cout << "VARS " << show(rt.vars_snapshot(2)) << '\n';
                return finished && !rt.failed();
            };
            if (skate2_all) {
                int built = 0, failed = 0;
                for (const auto& g : games) {
                    if (!g.buildable) continue;
                    ++built;
                    if (!check(g.name, false)) ++failed;
                }
                std::cout << "SKATE2_ALL " << built << " games, " << failed << " failed\n";
                return failed == 0 && built > 0 ? 0 : 1;
            }
            return check(argv[2], true) ? 0 : 1;
        }
        if (party_all > 0) { // every placed party challenge to its end (the setup screen's lists, party_play::locations)
            const auto& attrib = db.attrib();
            const auto world_class = skate3::assets::attrib_hash64("world"), stream_field = skate3::assets::attrib_hash64("WorldStream");
            int played = 0, failed = 0;
            for (const auto& c : db.challenges()) {
                // ==== Death Race ==== with --online the online races too (type 19, race_shared: those AvailableOnline, as the online list)
                const bool race = online && c.type == 19 && c.graph != "dummy"; // (race_ind_01: a placeholder, not listed online)
                if (c.type != 53 && c.type != 4 && c.type != 33 && c.type != 32 && !race) continue;
                if (race) {
                    const auto self = db.data(c);
                    const auto flag = self ? self->field("AvailableOnline") : std::nullopt;
                    if (!flag || !flag->truthy()) continue;
                }
                if (c.key == 0xBCD6C7518FC76F57ull || c.key == 0xC9AC65847AD93360ull || c.key == 0xEB6B03C256ACDD4Bull) continue;
                const auto* w = attrib.find_collection(world_class, c.world_key);
                const auto f = w ? attrib.resolve_field(*w, stream_field) : std::nullopt;
                if (!f || !f->value || !f->value->is_text() || f->value->text().empty()) continue; // a template
                ++played;
                std::string result;
                try {
                    const auto graph = db.graph(c);
                    const auto self = db.data(c);
                    HeadlessPartyGame game(party_all);
                    game.auto_play = true;
                    game.self = self;
                    game.online_mode = online; // ==== online ==== --party-all N --online [--game-mode 5]: every one as a network game
                    ChallengeRuntime rt(graph, self, c.key);
                    ChallengeContext ctx;
                    ctx.game_mode = game_mode;
                    ctx.challenge_name = c.name;
                    ctx.challenge_type = c.type;
                    game.context = &ctx;
                    register_challenge_natives(rt, game, ctx);
                    rt.start();
                    int errors = 0, end = -1;
                    for (int fr = 0; fr < frames && end < 0; ++fr) {
                        game.frame(rt, fr);
                        rt.tick();
                        for (const auto& l : rt.take_log()) if (l.starts_with("ERROR") || l.starts_with("MISSING")) { ++errors; if (errors < 3) std::cout << "  " << c.name << ": " << l << '\n'; }
                        game.take_log();
                        if (game.finished()) end = fr;
                    }
                    result = end >= 0 && errors == 0 && !rt.failed() ? "FINISHED at frame " + std::to_string(end) : "NOT FINISHED (state " + rt.state() + ", " + std::to_string(errors) + " errors)";
                } catch (const std::exception& e) { result = std::string("ERROR ") + e.what(); }
                if (!result.starts_with("FINISHED")) ++failed;
                std::cout << "PARTY " << c.name << " (type " << c.type << ", " << f->value->text() << "): " << result << '\n';
            }
            std::cout << "PARTY_ALL " << played << " challenges, " << failed << " not finished\n";
            return failed == 0 && played > 0 ? 0 : 1;
        }
        if (std::string(argv[2]) == "--challenges") { // ==== online ==== every challenge: name, key, type, graph, world, start locator
            for (const auto& c : db.challenges()) {
                char key[24];
                std::snprintf(key, sizeof key, "%016llX", static_cast<unsigned long long>(c.key));
                std::cout << "CHALLENGE " << c.name << " key=" << key << " type=" << c.type << " graph=" << c.graph << " world=" << c.world << " start=" << c.start_locator << " source=" << c.source << '\n';
            }
            return 0;
        }
        const auto ch = db.challenge(argv[2]);
        if (!ch) { std::cerr << "no challenge " << argv[2] << '\n'; return 1; }
        std::cout << "CHALLENGE " << ch->name << " graph=" << ch->graph << " type=" << ch->type << " title=" << ch->title_id
                  << " world=" << ch->world << " start=" << ch->start_locator << '\n';
        const auto graph = db.graph(*ch);
        std::size_t handlers = 0;
        for (const auto& s : graph.states) {
            handlers += s.handlers.size();
            if (list) {
                std::cout << "  STATE " << s.name << ':';
                for (const auto& h : s.handlers) std::cout << ' ' << h.message << '(' << h.bytecode.size() << ')';
                std::cout << '\n';
            }
        }
        std::cout << "GRAPH " << graph.states.size() << " states, " << handlers << " handlers\n";
        if (!strings.empty()) { // diagnostic: the printable runs (3+ characters) of one handler's Lua chunk, in order
            const auto colon = strings.find(':');
            for (const auto& st : graph.states)
                for (const auto& h : st.handlers)
                    if (st.name == strings.substr(0, colon) && (colon == std::string::npos || h.message == strings.substr(colon + 1))) {
                        std::cout << "HANDLER " << st.name << ':' << h.message << '\n';
                        std::string run;
                        for (const auto byte : h.bytecode) {
                            if (byte >= 32 && byte < 127) { run += static_cast<char>(byte); continue; }
                            if (run.size() >= 3) std::cout << "  " << run << '\n';
                            run.clear();
                        }
                    }
            return 0;
        }
        const auto self = db.data(*ch);
        if (!spatial.empty()) { // where the challenge's locators and volumes come from at run time
            const auto t0 = std::chrono::steady_clock::now();
            const auto index = skate3::assets::load_mission_spatial_index(spatial, dlc);
            std::cout << "SPATIAL " << index.groups << " groups, " << index.locations.size() << " locations, " << index.volumes.size() << " volumes in "
                      << std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() << " s\n";
            for (const char* f : {"TurnBasedAttemptSpawnPoint", "TurnBasedWaitingLocation", "StartLocation", "StartLocationRotation", "WaitLocationRotation"}) {
                const auto v = self->field(f);
                if (!v) continue;
                std::vector<ChallengeValue> items = v->items;
                if (items.empty()) items.push_back(*v);
                for (const auto& i : items)
                    if (const auto* l = i.get("Locator")) {
                        const auto it = index.locations.find(l->s);
                        std::cout << "  " << f << " " << l->s << (it == index.locations.end() ? " MISSING" : " at " + std::to_string(it->second.rows[3][0]) + "," + std::to_string(it->second.rows[3][1]) + "," + std::to_string(it->second.rows[3][2]) + " heading " + std::to_string(std::atan2(it->second.rows[2][0], it->second.rows[2][2]) * 57.29578f)) << '\n';
                    }
            }
            for (const char* f : {"SpotVolumes", "TurnBasedStartVolume", "ScoringBoundary", "Hash_0A67561520C85C04"}) { // the last: ManualWalkConnectInSpotVolumes (TU3's manual boxes)
                const auto v = self->field(f);
                if (!v) continue;
                std::vector<ChallengeValue> items = v->items;
                if (items.empty()) items.push_back(*v);
                for (const auto& i : items) {
                    if (i.kind != ChallengeValue::Kind::String) continue;
                    const auto id = std::stoull(i.s, nullptr, 16);
                    const auto it = index.volumes.find(id);
                    std::cout << "  " << f << " " << i.s << (it == index.volumes.end() ? " MISSING" : " " + it->second.name.substr(0, it->second.name.find("_0x")) + " (" + index.volume_group.at(id) + ")") << '\n';
                    if (it != index.volumes.end()) {
                        const auto& v = it->second;
                        std::cout << "    centre " << v.rows[3][0] << ',' << v.rows[3][1] << ',' << v.rows[3][2] << " half " << v.half_extent[0] << ',' << v.half_extent[1] << ',' << v.half_extent[2]
                                  << " x-axis " << v.rows[0][0] << ',' << v.rows[0][1] << ',' << v.rows[0][2] << " z-axis " << v.rows[2][0] << ',' << v.rows[2][1] << ',' << v.rows[2][2] << '\n';
                    }
                }
            }
        }
        if (!fields.empty()) {
            std::stringstream ss(fields);
            for (std::string f; std::getline(ss, f, ',');) {
                const auto v = self->field(f);
                std::cout << "  self." << f << " [" << db.field_type(*ch, f) << "] = " << (v ? show(*v) : "nil") << '\n';
            }
        }
        if (manuals) { // --manuals: the challenge's rule for manuals (ChallengeDatabase::manuals_are_connectors, TU3 8256C840)
            const auto rule = db.manuals_are_connectors(*ch);
            std::cout << "MANUALS " << (rule ? (*rule ? "on: a manual keeps a combo going" : "off: a landed trick banks after its landing")
                                             : "not set: a manual keeps a combo going") << '\n';
        }
        if (all_fields) { // --all-fields: every field the record's collections set (and their parents), to compare two challenges
            const auto& at = db.attrib();
            constexpr std::uint64_t kChallengesClass = 0x8876E0B556740E36ull, kGlobalClass = 0xA4F35B159D7432B5ull,
                                    kLocalClass = 0x46A56ADDF284C381ull, kLocalRef = 0xD7BB2B160CAF8ED6ull;
            const auto be64 = [](std::span<const std::uint8_t> b, std::size_t o) {
                std::uint64_t v = 0;
                for (std::size_t i = 0; i < 8; ++i) v = (v << 8) | b[o + i];
                return v;
            };
            std::vector<std::pair<std::string, const skate3::assets::AttribCollection*>> chain;
            if (const auto* c = at.find_collection(kChallengesClass, ch->key)) {
                if (const auto r = at.resolve_field(*c, kLocalRef); r && r->value && r->value->raw.size() >= 16)
                    if (const auto* l = at.find_collection(kLocalClass, be64(r->value->raw, 8))) chain.emplace_back("local", l);
                if (const auto* g = at.find_collection(kGlobalClass, ch->key)) chain.emplace_back("global", g);
                chain.emplace_back("challenge", c);
            }
            for (auto [where, c] : chain)
                for (int depth = 0; c && depth < 8; ++depth) {
                    for (const auto& v : c->values)
                        std::cout << "  ALL " << where << (depth ? "+parent" + std::to_string(depth) : std::string()) << ' ' << at.name(v.field) << " ["
                                  << at.name(v.type) << "] = " << show(challenge_value_from_attrib(at, v)) << '\n';
                    c = c->parent ? at.find_collection(c->class_key, c->parent) : nullptr;
                }
        }
        if (last_run_window) {
            // ==== QOL: the last run's two seconds ==== --last-run-window [--party N]: the Spot Battle played headless (auto) as shipped,
            // with the window (spot_battle_last_run_graph: Party Play), as the online graph (spot_battle_online_graph, game mode
            // OnlineChallenge) and as the online graph with the switch off. For each run: the updates it spends in challenge_running
            // (auto play: every turn ends by its timer, a Session Spot's too). TU3's rule (shipped, and off): the last run is ~121
            // (2.0 s) shorter than the others, whose window it does not get; with the window: every run the same. Every game must
            // finish without errors.
            if (ch->type != 53) { std::cerr << ch->name << " is not a Spot Battle\n"; return 1; }
            const int players = party > 0 ? party : 2;
            struct Played { std::vector<int> gaps; int end = -1, errors = 0; };
            const auto play = [&](const ChallengeGraphCode& g, bool online_game) {
                Played out;
                HeadlessPartyGame game(players);
                game.auto_play = true;
                game.self = self;
                game.online_mode = online_game;
                ChallengeRuntime rt(g, self, ch->key);
                ChallengeContext ctx;
                ctx.game_mode = online_game ? 5 : 2; // Challenge.GameMode.OnlineChallenge / PartyPlay
                ctx.challenge_name = ch->name;
                ctx.challenge_type = ch->type;
                game.context = &ctx;
                register_challenge_natives(rt, game, ctx);
                // (the online graph's join wrappers ask these: nobody waits to join, no carried state)
                rt.add_native("Online", "SpotBattleHold", [](ChallengeRuntime&, std::span<const ChallengeValue>) -> std::vector<ChallengeValue> { return {ChallengeValue::number(0)}; });
                rt.add_native("Online", "SpotBattleCarry", [](ChallengeRuntime&, std::span<const ChallengeValue>) -> std::vector<ChallengeValue> { return {}; });
                rt.add_native("Online", "HasCarry", [](ChallengeRuntime&, std::span<const ChallengeValue>) -> std::vector<ChallengeValue> { return {ChallengeValue::boolean(false)}; });
                rt.add_native("Online", "TakeCarry", [](ChallengeRuntime&, std::span<const ChallengeValue>) -> std::vector<ChallengeValue> { return {}; });
                rt.start();
                int running = -1;
                for (int f = 0; f < frames && out.end < 0; ++f) {
                    game.frame(rt, f);
                    rt.tick();
                    for (const auto& l : rt.take_log()) {
                        if (l.starts_with("ERROR") || l.starts_with("MISSING")) {
                            if (++out.errors < 4) std::cout << "  [" << f << "] " << l << '\n';
                        } else if (l.starts_with("STATE ") && l.ends_with("-> challenge_running")) {
                            running = f;
                        } else if (l.starts_with("STATE challenge_running -> end_turn")) {
                            out.gaps.push_back(running >= 0 ? f - running : -1);
                            running = -1;
                        }
                    }
                    game.take_log();
                    if (game.finished()) out.end = f;
                }
                if (rt.failed()) ++out.errors;
                return out;
            };
            int bad = 0;
            const auto report = [&](const std::string& what, const Played& p, bool window) {
                std::string gaps;
                for (const int g : p.gaps) gaps += (gaps.empty() ? "" : " ") + std::to_string(g);
                bool ok = p.end >= 0 && p.errors == 0 && p.gaps.size() >= 2 && p.gaps.front() > 0;
                if (ok) {
                    const int full = p.gaps.front(); // the first run: the window TU3 gives every run but the last
                    const auto same = [full](int g) { return std::abs(g - full) <= 3; };
                    ok = std::all_of(p.gaps.begin(), p.gaps.end() - 1, same) &&
                         (window ? same(p.gaps.back()) : std::abs(p.gaps.back() - (full - 121)) <= 3);
                }
                std::cout << "LAST_RUN_WINDOW " << what << ": " << (p.end >= 0 ? "finished at frame " + std::to_string(p.end) : std::string("NOT FINISHED")) << ", "
                          << p.errors << " errors; updates each run spends in challenge_running: " << gaps << " -> " << (ok ? "as expected" : "NOT as expected") << '\n';
                if (!ok) ++bad;
            };
            set_last_run_window(true);
            const auto windowed = spot_battle_last_run_graph(graph);
            const auto online_graph = spot_battle_online_graph(graph);
            if (!windowed) { std::cout << "LAST_RUN_WINDOW FAIL: no challenge_running timerexpired handler in " << ch->graph << '\n'; return 1; }
            report("shipped (TU3's rule)", play(graph, false), false);
            report("with the window (Party Play)", play(*windowed, false), true);
            if (online_graph) report("online graph", play(*online_graph, true), true);
            set_last_run_window(false);
            if (spot_battle_last_run_graph(graph)) { std::cout << "LAST_RUN_WINDOW the switch off still gives a window graph\n"; ++bad; }
            if (const auto off = spot_battle_online_graph(graph)) report("online graph, [dev] last_run_window off", play(*off, true), false);
            set_last_run_window(true);
            // ==== challenge packs end at the timer ==== every run as short as TU3's last one (the shipped first run less 121)
            const auto shipped = play(graph, false);
            const auto cut_report = [&](const std::string& what, const std::optional<ChallengeGraphCode>& g, bool online_game) {
                const auto p = g ? play(*g, online_game) : Played{};
                std::string gaps;
                for (const int x : p.gaps) gaps += (gaps.empty() ? "" : " ") + std::to_string(x);
                const bool ok = g && !shipped.gaps.empty() && p.end >= 0 && p.errors == 0 && p.gaps.size() == shipped.gaps.size() &&
                                std::all_of(p.gaps.begin(), p.gaps.end(), [&](int x) { return std::abs(x - (shipped.gaps.front() - 121)) <= 3; });
                std::cout << "LAST_RUN_WINDOW " << what << ": " << p.errors << " errors; updates each run spends in challenge_running: " << gaps
                          << " -> " << (ok ? "as expected" : "NOT as expected") << '\n';
                if (!ok) ++bad;
            };
            cut_report("challenge pack, cut at the timer (Party Play)", spot_battle_last_run_graph(graph, true), false);
            cut_report("challenge pack, cut at the timer (online graph)", spot_battle_online_graph(graph, true), true);
            std::cout << "LAST_RUN_WINDOW " << (bad ? "FAILED" : "OK") << '\n';
            return bad ? 1 : 0;
        }
        if (one_up_online) {
            // ==== online 1-Up turn ==== --one-up-online [--party N]: what an online round of Skate 3's own 1-Up graph rests on
            // (online_challenge.hpp own_turn_rules; the Skate 2 Rust port since 0.3.5). The 1-Up is played headless three times as
            // a network game: the graph as shipped, the online graph (one_up_online_graph: the end_run correction, the Round Lock
            // off), and the online graph locked to round 2.
            // - both handlers the corrections wrap are in the graph;
            // - HUD2.LeaderboardSetTurn names a turn player and HUD2.StartCountdown / StartTimer run before every run: the calls
            //   an online round takes its turn player and that player's fresh facts from (ChallengeGame::hud_turn_named /
            //   hud_clock_started);
            // - a failed run that leaves two players in the round is followed by one second, not three (the game ends sooner);
            // - locked, every run starts at round 2's start;
            // - every run shows the score bar again (HUD2.Show(group, 15, true): Dpo::show_serial, where the online HUD lets the bar's
            //   held score to beat catch up) and the bar's second number at the run's start is the round's best score.
            if (ch->type != 32) { std::cerr << ch->name << " is not a 1-Up\n"; return 1; }
            bool has_end_run = false, has_setup_round = false;
            const auto fixed = one_up_online_graph(graph, &has_end_run, &has_setup_round);
            std::cout << "ONE_UP_ONLINE end_run timerexpired handler " << (has_end_run ? "found" : "MISSING") << ", setup_round stateenter handler "
                      << (has_setup_round ? "found" : "MISSING") << '\n';
            if (!fixed || !has_end_run || !has_setup_round) return 1;
            struct Played {
                int end = -1, runs = 0, unnamed = 0, unclocked = 0, errors = 0, unshown = 0, off_best = 0;
                std::vector<int> starts, players, to_beat;
            };
            const int players = party > 0 ? party : 3;
            const auto play = [&](const ChallengeGraphCode& g, int lock) {
                Played out;
                HeadlessPartyGame game(players);
                game.auto_play = true;
                game.self = self;
                game.online_mode = true;
                ChallengeRuntime rt(g, self, ch->key);
                ChallengeContext ctx;
                ctx.game_mode = 5; // Challenge.GameMode.OnlineChallenge
                ctx.challenge_name = ch->name;
                ctx.challenge_type = ch->type;
                game.context = &ctx;
                register_challenge_natives(rt, game, ctx);
                rt.add_native("Online", "RoundLock", [lock](ChallengeRuntime&, std::span<const ChallengeValue>) -> std::vector<ChallengeValue> { return {ChallengeValue::number(lock)}; });
                // (the online graph's join wrappers ask these: nobody waits to join, no carried state; --one-up-join plays those)
                rt.add_native("Online", "OneUpHold", [](ChallengeRuntime&, std::span<const ChallengeValue>) -> std::vector<ChallengeValue> { return {ChallengeValue::number(0)}; });
                rt.add_native("Online", "OneUpCarry", [](ChallengeRuntime&, std::span<const ChallengeValue>) -> std::vector<ChallengeValue> { return {ChallengeValue::boolean(false)}; });
                rt.add_native("Online", "HasCarry", [](ChallengeRuntime&, std::span<const ChallengeValue>) -> std::vector<ChallengeValue> { return {ChallengeValue::boolean(false)}; });
                rt.add_native("Online", "TakeCarry", [](ChallengeRuntime&, std::span<const ChallengeValue>) -> std::vector<ChallengeValue> { return {}; });
                rt.start();
                std::string state;
                std::size_t named = 0;
                int clocks = 0, shown = 0;
                for (int f = 0; f < frames && out.end < 0; ++f) {
                    game.frame(rt, f);
                    rt.tick();
                    for (const auto& l : rt.take_log())
                        if (l.starts_with("ERROR") || l.starts_with("MISSING")) {
                            if (++out.errors < 4) std::cout << "  [" << f << "] " << l << '\n';
                        }
                    game.take_log();
                    if (rt.state() != state) {
                        state = rt.state();
                        if (state == "perform_run") {
                            ++out.runs;
                            if (game.turns_named.size() == named) ++out.unnamed;
                            if (game.clock_starts == clocks) ++out.unclocked;
                            named = game.turns_named.size();
                            clocks = game.clock_starts;
                            out.players.push_back(game.turns_named.empty() ? -1 : game.turns_named.back());
                            const auto start = rt.var("CurrentStartIndex", 1);
                            out.starts.push_back(start && start->kind == ChallengeValue::Kind::Number ? static_cast<int>(start->n) : -1);
                            if (ctx.hud.dpo.show_serial == shown) ++out.unshown;
                            shown = ctx.hud.dpo.show_serial;
                            out.to_beat.push_back(static_cast<int>(ctx.hud.dpo.b));
                            const auto best = rt.var("RoundBestScore", 1);
                            if (!best || best->kind != ChallengeValue::Kind::Number || static_cast<int>(best->n) != static_cast<int>(ctx.hud.dpo.b)) ++out.off_best;
                        }
                    }
                    if (game.finished()) out.end = f;
                }
                if (rt.failed()) ++out.errors;
                return out;
            };
            const auto list_of = [](const std::vector<int>& v) {
                std::string s;
                for (const int x : v) s += (s.empty() ? "" : " ") + std::to_string(x);
                return s;
            };
            const Played shipped = play(graph, 0), online_game = play(*fixed, 0), locked = play(*fixed, 2);
            int bad = 0;
            const auto report = [&](const char* what, const Played& p) {
                std::cout << "ONE_UP_ONLINE " << what << ": " << (p.end >= 0 ? "finished at frame " + std::to_string(p.end) : std::string("NOT FINISHED")) << ", " << p.runs << " runs ("
                          << p.unnamed << " without a turn named, " << p.unclocked << " without a countdown or timer started), " << p.errors << " errors; turn players "
                          << list_of(p.players) << "; starts " << list_of(p.starts) << "; score bar: " << p.unshown << " runs without it shown again, "
                          << p.off_best << " whose score to beat is not the round's best; to beat " << list_of(p.to_beat) << '\n';
                if (p.end < 0 || p.errors || p.runs == 0 || p.unnamed || p.unclocked || p.unshown || p.off_best) ++bad;
            };
            report("the graph as shipped", shipped);
            report("the online graph", online_game);
            report("the online graph locked to round 2", locked);
            if (online_game.starts != shipped.starts || online_game.players != shipped.players) {
                std::cout << "ONE_UP_ONLINE FAIL the online graph, unlocked, plays other runs than the shipped graph\n";
                ++bad;
            }
            if (!(online_game.end < shipped.end)) {
                std::cout << "ONE_UP_ONLINE FAIL the online graph is no shorter: a failed run's wait is not the one second\n";
                ++bad;
            } else {
                std::cout << "ONE_UP_ONLINE the online graph ends " << shipped.end - online_game.end << " frames sooner (two seconds a failed run that leaves two players in the round)\n";
            }
            if (std::any_of(locked.starts.begin(), locked.starts.end(), [](int s) { return s != 2; })) {
                std::cout << "ONE_UP_ONLINE FAIL a locked run starts elsewhere than round 2's start\n";
                ++bad;
            }
            std::cout << "ONE_UP_ONLINE " << (bad ? "FAILED" : "OK") << '\n';
            return bad ? 1 : 0;
        }
        if (one_up_join) {
            // ==== online 0.3.7 1-Up join ==== --one-up-join: a 1-Up joined in play, headless, through the same pieces an online
            // round uses (the online graph's wrappers, online_one_up_carry.hpp, the wire's codec). Three players (users 10, 20,
            // 30) play; from the fifth run's setup_run on a player waits to join (Online.OneUpHold 2). Checked:
            // - that setup_run hands over a state with a row for each player and then holds (no state change any more);
            // - the state survives the wire (encode_one_up_carry / decode_one_up_carry) for the table 10, 20, 30, 40;
            // - a new 1-Up of those four, loaded with it, goes nis_overview -> setup_challenge -> setup_round -> setup_run
            //   (no intro) and stands as carried: each carried player's letters, the joiner on the most letters of the players
            //   still in, the players in the 1-Up and in the round (the joiner before the round's leader), the leader and the
            //   score to beat, the round's start;
            // - it then plays to its end, the joiner taking runs.
            if (ch->type != 32) { std::cerr << ch->name << " is not a 1-Up\n"; return 1; }
            bool has_join = false;
            const auto fixed = one_up_online_graph(graph, nullptr, nullptr, &has_join);
            std::cout << "ONE_UP_JOIN setup_run / nis_overview / setup_round stateenter handlers " << (has_join ? "found" : "MISSING") << '\n';
            if (!fixed || !has_join) return 1;
            namespace net = skate3::online;
            using V = ChallengeValue;
            int bad = 0;
            const auto fail = [&](const std::string& what) { std::cout << "ONE_UP_JOIN FAIL " << what << '\n'; ++bad; };
            const auto numbers = [](const std::optional<V>& v) {
                std::vector<int> out;
                if (v) for (const auto& item : v->items) out.push_back(item.kind == V::Kind::Number ? static_cast<int>(item.n) : -999);
                return out;
            };
            const auto text = [](const std::vector<int>& v) {
                std::string s;
                for (const int x : v) s += (s.empty() ? "" : " ") + std::to_string(x);
                return s;
            };
            const auto number_of = [](const std::optional<V>& v) { return v && v->kind == V::Kind::Number ? static_cast<int>(v->n) : -999; };
            // ---- the 1-Up in play
            std::optional<net::OneUpCarry> captured;
            int held_from = -1, frames_held = 0, changes_while_held = 0, runs_before = 0;
            std::vector<int> letters_before;
            {
                HeadlessPartyGame game(3);
                game.auto_play = true;
                game.self = self;
                game.online_mode = true;
                ChallengeRuntime rt(*fixed, self, ch->key);
                ChallengeContext ctx;
                ctx.game_mode = 5;
                ctx.challenge_name = ch->name;
                ctx.challenge_type = ch->type;
                game.context = &ctx;
                register_challenge_natives(rt, game, ctx);
                int runs = 0;
                bool parked = false, unheld = false;
                rt.add_native("Online", "RoundLock", [](ChallengeRuntime&, std::span<const V>) -> std::vector<V> { return {V::number(0)}; });
                rt.add_native("Online", "HasCarry", [](ChallengeRuntime&, std::span<const V>) -> std::vector<V> { return {V::boolean(false)}; });
                rt.add_native("Online", "TakeCarry", [](ChallengeRuntime&, std::span<const V>) -> std::vector<V> { return {}; });
                rt.add_native("Online", "OneUpHold", [&](ChallengeRuntime&, std::span<const V>) -> std::vector<V> { return {V::number(parked ? 1 : runs >= 4 && !unheld ? 2 : 0)}; });
                rt.add_native("Online", "OneUpCarry", [&](ChallengeRuntime&, std::span<const V> args) -> std::vector<V> {
                    if (!args.empty()) captured = online_challenge::one_up_carry_from_script(args[0], 3);
                    parked = captured.has_value();
                    return {V::boolean(parked)};
                });
                rt.start();
                std::string state;
                for (int f = 0; f < frames && frames_held < 600; ++f) {
                    game.frame(rt, f);
                    rt.tick();
                    for (const auto& l : rt.take_log())
                        if (l.starts_with("ERROR") || l.starts_with("MISSING")) { std::cout << "  [" << f << "] " << l << '\n'; ++bad; }
                    game.take_log();
                    if (rt.state() != state) {
                        state = rt.state();
                        if (state == "perform_run") ++runs;
                        if (parked && held_from >= 0) ++changes_while_held;
                    }
                    if (parked) {
                        if (held_from < 0) {
                            held_from = f;
                            runs_before = runs;
                            if (const auto rows = rt.var("Competitor", 3))
                                for (const auto& row : rows->items) {
                                    const V* letters = row.get("NumLetters");
                                    letters_before.push_back(letters && letters->kind == V::Kind::Number ? static_cast<int>(letters->n) : -999);
                                }
                        }
                        ++frames_held;
                    }
                    if (game.finished()) break;
                }
                if (!captured) { fail("the 1-Up handed over no state at a setup_run with a player waiting"); std::cout << "ONE_UP_JOIN FAILED\n"; return 1; }
                std::cout << "ONE_UP_JOIN held from frame " << held_from << " in " << state << " after " << runs_before << " runs, " << frames_held << " frames with " << changes_while_held
                          << " state changes; letters " << text(letters_before) << "; start " << captured->start << ", wait " << captured->wait << ", alive " << text(captured->alive)
                          << ", round from the next run " << text(captured->in_round) << ", leader "
                          << (captured->leader ? std::to_string(captured->leader->first) + " on " + std::to_string(captured->leader->second) : std::string("none")) << '\n';
                if (state != "setup_run" || changes_while_held != 0) fail("the 1-Up did not hold in setup_run");
                if (captured->players.size() != 3) fail("the state has not a row for each of the three players");
                // ==== CE 1-Up time limits ==== the server never loads it again: the game's hold limit calls pc_one_up_unhold, and
                // setup_run sets the run up as its stateenter would have (the hold reads 0 from then on: the joiner waits).
                if (state == "setup_run") {
                    parked = false;
                    unheld = true;
                    const auto taken = rt.call_with_tables("pc_one_up_unhold", rt.state());
                    std::string after = rt.state();
                    for (int f = held_from + frames_held; f < held_from + frames_held + 900 && after == "setup_run"; ++f) {
                        game.frame(rt, f);
                        rt.tick();
                        game.take_log();
                        after = rt.state();
                    }
                    for (const auto& l : rt.take_log())
                        if (l.starts_with("ERROR") || l.starts_with("MISSING")) { std::cout << "  [unhold] " << l << '\n'; ++bad; }
                    std::cout << "ONE_UP_JOIN unheld: " << (taken && taken->truthy() ? "taken" : "not taken") << ", setup_run -> " << after << '\n';
                    if (!taken || !taken->truthy() || after == "setup_run") fail("the 1-Up did not go on from its hold (pc_one_up_unhold)");
                }
            }
            // ---- the wire, for the table with the player who joined
            const std::vector<std::uint64_t> before{10, 20, 30}, after{10, 20, 30, 40};
            const auto bytes = net::encode_one_up_carry(*captured, before);
            const auto restored = bytes ? net::decode_one_up_carry(*bytes, after) : std::nullopt;
            if (!bytes || !restored) { fail("the state does not survive the wire"); std::cout << "ONE_UP_JOIN FAILED\n"; return 1; }
            std::cout << "ONE_UP_JOIN " << bytes->size() << " bytes; for the table of four: joined " << text(restored->joined) << ", alive " << text(restored->alive) << ", round "
                      << text(restored->in_round) << '\n';
            if (restored->joined != std::vector<std::int32_t>{3}) fail("the fourth player did not read as joined");
            // ---- the 1-Up loaded again with the state
            {
                HeadlessPartyGame game(4);
                game.auto_play = true;
                game.self = self;
                game.online_mode = true;
                ChallengeRuntime rt(*fixed, self, ch->key);
                ChallengeContext ctx;
                ctx.game_mode = 5;
                ctx.challenge_name = ch->name;
                ctx.challenge_type = ch->type;
                game.context = &ctx;
                register_challenge_natives(rt, game, ctx);
                std::optional<V> restore = online_challenge::one_up_carry_to_script(*restored);
                rt.add_native("Online", "RoundLock", [](ChallengeRuntime&, std::span<const V>) -> std::vector<V> { return {V::number(0)}; });
                rt.add_native("Online", "OneUpHold", [](ChallengeRuntime&, std::span<const V>) -> std::vector<V> { return {V::number(0)}; });
                rt.add_native("Online", "OneUpCarry", [](ChallengeRuntime&, std::span<const V>) -> std::vector<V> { return {V::boolean(false)}; });
                rt.add_native("Online", "HasCarry", [&](ChallengeRuntime&, std::span<const V>) -> std::vector<V> { return {V::boolean(restore.has_value())}; });
                rt.add_native("Online", "TakeCarry", [&](ChallengeRuntime&, std::span<const V>) -> std::vector<V> {
                    std::vector<V> out;
                    if (restore) out.push_back(std::move(*restore));
                    restore.reset();
                    return out;
                });
                rt.start();
                std::string state, path;
                bool checked = false;
                int end = -1, errors = 0, joiner_runs = 0, runs = 0;
                std::size_t named = 0;
                for (int f = 0; f < frames && end < 0; ++f) {
                    game.frame(rt, f);
                    rt.tick();
                    for (const auto& l : rt.take_log()) {
                        if (l.starts_with("ERROR") || l.starts_with("MISSING")) { if (++errors < 4) std::cout << "  [" << f << "] " << l << '\n'; }
                        // every state the 1-Up went through up to its first setup_run (several change within one update)
                        if (const auto arrow = l.find(" -> "); !checked && l.starts_with("STATE ") && arrow != std::string::npos) path += (path.empty() ? "" : " -> ") + l.substr(arrow + 4);
                    }
                    game.take_log();
                    if (rt.state() != state) {
                        state = rt.state();
                        if (state == "perform_run") {
                            ++runs;
                            if (game.turns_named.size() > named && game.turns_named.back() == 3) ++joiner_runs;
                            named = game.turns_named.size();
                        }
                        if (state == "setup_run" && !checked) { // the first setup_round has just ended: the 1-Up stands as carried
                            checked = true;
                            std::cout << "ONE_UP_JOIN the restarted 1-Up: " << path << '\n';
                            if (path.find("nis_overview -> setup_challenge -> setup_round -> setup_run") == std::string::npos) fail("the restarted 1-Up did not skip its intro to setup_round");
                            const auto rows = rt.var("Competitor", 3);
                            std::vector<int> letters;
                            if (rows)
                                for (const auto& row : rows->items) letters.push_back(row.get("NumLetters") && row.get("NumLetters")->kind == V::Kind::Number ? static_cast<int>(row.get("NumLetters")->n) : -999);
                            int worst = 0;
                            std::vector<int> expected(4, 0);
                            for (const auto& row : restored->players) {
                                expected[static_cast<std::size_t>(row.player)] = row.letters;
                                if (!row.eliminated && std::find(restored->alive.begin(), restored->alive.end(), row.player) != restored->alive.end()) worst = std::max(worst, row.letters);
                            }
                            expected[3] = worst;
                            const auto plus_one = [](std::vector<std::int32_t> v) { std::vector<int> out; for (const auto x : v) out.push_back(x + 1); return out; };
                            const auto alive = numbers(rt.var("NonEliminatedPlayers", 2)), in_round = numbers(rt.var("PlayersInRound", 2));
                            const int start = number_of(rt.var("CurrentStartIndex", 1)), leader = number_of(rt.var("RoundLeaderPlayerIndex", 1)), best = number_of(rt.var("RoundBestScore", 1));
                            const auto has_leader = rt.var("RoundHasLeader", 1);
                            std::cout << "ONE_UP_JOIN restored: letters " << text(letters) << " (expected " << text(expected) << "), alive " << text(alive) << ", round " << text(in_round)
                                      << ", start " << start << ", leader " << leader << " on " << best << '\n';
                            if (letters != expected) fail("the letters are not the carried ones with the joiner on the most of the players still in");
                            if (alive != plus_one(restored->alive)) fail("the players in the 1-Up are not the carried ones and the joiner");
                            if (in_round != plus_one(restored->in_round)) fail("the round's order is not the carried one with the joiner before the leader");
                            if (start != restored->start) fail("the round's start is not the carried one");
                            if (restored->leader && !(has_leader && has_leader->truthy() && leader == restored->leader->first + 1 && best == restored->leader->second)) fail("the round's leader and score to beat are not the carried ones");
                            if (restore) fail("the carried state was not taken by setup_round");
                        }
                    }
                    if (game.finished()) end = f;
                }
                if (rt.failed()) ++errors;
                std::cout << "ONE_UP_JOIN the restarted 1-Up " << (end >= 0 ? "finished at frame " + std::to_string(end) : std::string("did NOT finish (state " + rt.state() + ")")) << ", " << runs << " runs, "
                          << joiner_runs << " of them the joiner's, " << errors << " errors\n";
                if (!checked) fail("the restarted 1-Up never reached setup_run");
                if (end < 0 || errors) fail("the restarted 1-Up did not play to its end");
                if (joiner_runs == 0) fail("the joiner took no run");
            }
            std::cout << "ONE_UP_JOIN " << (bad ? "FAILED" : "OK") << '\n';
            return bad ? 1 : 0;
        }
        if (party <= 0) {
            ChallengeRuntime rt(graph, self, ch->key);
            for (const auto& l : rt.take_log()) std::cout << l << '\n';
            return rt.failed() ? 1 : 0;
        }
        HeadlessPartyGame game(party);
        game.auto_play = auto_play;
        game.rematches = rematches;
        game.self = self;
        game.online_mode = online;
        if (!script.empty()) {
            std::ifstream in(script);
            std::string line;
            while (std::getline(in, line)) game.add_script_line(line);
        }
        ChallengeRuntime rt(graph, self, ch->key);
        ChallengeContext ctx;
        ctx.game_mode = game_mode; // Challenge.GameMode.PartyPlay unless --game-mode
        ctx.challenge_name = ch->name;
        ctx.challenge_type = ch->type;
        game.context = &ctx;
        register_challenge_natives(rt, game, ctx);
        rt.trace_calls = trace;
        rt.start();
        std::string last_state;
        for (int f = 0; f < frames; ++f) {
            game.frame(rt, f);
            rt.tick();
            for (const auto& l : rt.take_log())
                if (trace || l.starts_with("STATE") || l.starts_with("ERROR") || l.starts_with("MISSING") || l.starts_with("print"))
                    std::cout << "[" << f << "] " << l << '\n';
            for (const auto& l : game.take_log()) std::cout << "[" << f << "] GAME " << l << '\n';
            if (game.finished()) { std::cout << "FINISHED at frame " << f << '\n'; break; }
        }
        std::cout << "VARS " << show(rt.vars_snapshot(2)) << '\n';
        return rt.failed() ? 1 : 0;
    } catch (const std::exception& e) {
        std::cerr << "ERROR " << e.what() << '\n';
        return 1;
    }
}
