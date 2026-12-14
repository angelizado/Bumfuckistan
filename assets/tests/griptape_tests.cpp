// SPDX-License-Identifier: GPL-3.0-only
// ==== griptape ==== griptape.hpp: the record's text, the paint (only the grip's texels), and with the game's data (argument 1, content/
// createacharacter.big and big/db.big) Skate 3's deck: its grip's texels, every deck map painted, the saved skater's record and text.
// SKATE3_GRIP_SHEET=<out.pam>: a plain and a painted deck map side by side.
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/create_skater.hpp"
#include "skate3/assets/foreign_cosmetics.hpp"
#include "skate3/assets/griptape.hpp"
#include "skate3/assets/local_cas_graphics.hpp"
#include "skate3/assets/skater_model.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <thread>

namespace fs = std::filesystem;
using namespace skate3::assets;
namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    if (!ok) ++failures;
    std::printf("%s   %s\n", ok ? "ok" : "FAIL", what.c_str());
}
std::array<int, 4> at(const SkateTexture& t, std::uint32_t x, std::uint32_t y) {
    const auto* p = &t.rgba[(std::size_t(y) * t.width + x) * 4];
    return {p[0], p[1], p[2], p[3]};
}
SkateTexture flat(std::uint32_t w, std::uint32_t h, std::array<std::uint8_t, 4> c) {
    SkateTexture t;
    t.width = w, t.height = h;
    for (std::size_t i = 0; i < std::size_t(w) * h; ++i) t.rgba.insert(t.rgba.end(), c.begin(), c.end());
    return t;
}
void synthetic() {
    GripGraphic g;
    g.material = 0xc4c03e38817ull, g.placement = {1.5f, 2.f, -.25f, .5f};
    check(grip_graphic_text(g) == "00000c4c03e38817|1.5000|2.0000|-0.2500|0.5000" && parse_grip_graphic(grip_graphic_text(g)) == g, "a game graphic's text reads back");
    GripGraphic own;
    own.local_png = "local-png:my art.png";
    check(parse_grip_graphic(grip_graphic_text(own)) == own, "a picture's text reads back");
    for (const char* moving : {"local-png:a.mp4", "local-png:spin.gif"}) { // (2026-12-10: a moving picture goes on the grip too, its first frame)
        own.local_png = moving;
        check(parse_grip_graphic(grip_graphic_text(own)) == own, std::string("a moving picture's text reads back: ") + moving);
    }
    for (const char* bad : {"", "|0|1|0|0", "00000c4c03e38817", "00000c4c03e38817|0|1|0", "00000c4c03e38817|0|x|0|0", "c4c|0|1|0|0", "0000000000000000|0|1|0|0", "local-png:../x.png|0|1|0|0", "local-png:a.exe|0|1|0|0"})
        check(!parse_grip_graphic(bad), std::string("refused: \"") + bad + "\"");
    check(checked_grip_placement({100.f, 1e9f, 50.f, -50.f}) == std::array{std::remainder(100.f, 6.2831853f), 60.f, 4.f, -1.f}, "a placement is kept on the deck");
    check(checked_grip_placement({0.f, 1e9f, 5000.f, -50.f}, true) == std::array{0.f, 1000.f, 1000.f, -50.f} &&
          parse_grip_graphic("00000c4c03e38817|nan|-5|900|900")->placement == std::array{0.f, .001f, 900.f, 900.f} &&
          parse_grip_graphic("local-png:a.png|0|0.0010|-20|3")->placement == std::array{0.f, .001f, -20.f, 3.f}, "Unlimited's placement reads back (within 1000)");

    const std::uint32_t n = 64; // the top half the grip: s along x, t down y
    GripTexels texels;
    texels.width = texels.height = n;
    texels.aspect = 4.f;
    texels.on.assign(n * n, 0);
    texels.at.assign(n * n, {});
    for (std::uint32_t y = 0; y < n / 2; ++y)
        for (std::uint32_t x = 0; x < n; ++x) texels.on[y * n + x] = 1, texels.at[y * n + x] = {(x + .5f) / n * 2.f - 1.f, (y + .5f) / (n / 2) * 2.f - 1.f};
    const auto deck = flat(n, n, {40, 60, 80, 99});
    GripLook look;
    check(paint_griptape(deck, texels, look, {}, std::nullopt).rgba == deck.rgba, "nothing picked: the same map");
    look.colour = {{.5f, 0.f, 0.f}};
    auto out = paint_griptape(deck, texels, look, {}, std::nullopt);
    bool rest = true, grip = true;
    for (std::uint32_t y = 0; y < n; ++y)
        for (std::uint32_t x = 0; x < n; ++x) {
            const auto p = at(out, x, y);
            if (y >= n / 2) rest = rest && p == std::array{40, 60, 80, 99};
            else grip = grip && std::abs(p[0] - 128) <= 10 && p[1] == 0 && p[2] == 0 && p[3] == 99;
        }
    check(grip, "the grip takes the colour and keeps its gloss");
    check(rest, "the rest of the deck's map is byte for byte the same");
    out = paint_griptape(deck, texels, look, {}, std::array{0.f, 1.f, .5f});
    check(at(out, 5, 50) == std::array{0, 60, 40, 99} && std::abs(at(out, 5, 5)[0] - 128) <= 10, "the deck's own colour goes on the rest, not on a coloured grip");
    texels.on[10 * n + 10] = 3;
    check(at(paint_griptape(deck, texels, look, {}, std::nullopt), 10, 10) == std::array{215, 215, 215, 99} &&
              paint_griptape(deck, texels, GripLook{}, {}, std::nullopt).rgba == deck.rgba, "a truck bolt shows on a coloured grip");
    texels.on[10 * n + 10] = 1;
    { // (user 2026-12-10: "colored griptape has no scratches") the tape's own shading stays under a colour: a scuff pale, dirt dark
        auto worn = flat(n, n, {60, 60, 60, 99});
        const auto put = [&](std::uint32_t x, std::uint32_t y, std::uint8_t v) { auto* p = &worn.rgba[(std::size_t(y) * n + x) * 4]; p[0] = p[1] = p[2] = v; };
        put(20, 5, 160); // a scuff
        put(30, 5, 20);  // dirt
        const auto shaded = paint_griptape(worn, texels, look, {}, std::nullopt);
        const auto plain = at(shaded, 40, 5), scuff = at(shaded, 20, 5), dirt = at(shaded, 30, 5);
        std::printf("INFO   red tape: plain %d %d %d, scuff %d %d %d, dirt %d %d %d\n", plain[0], plain[1], plain[2], scuff[0], scuff[1], scuff[2], dirt[0], dirt[1], dirt[2]);
        check(std::abs(plain[0] - 128) <= 3 && plain[1] == 0 && scuff[0] > 170 && scuff[1] > 100 && scuff[1] == scuff[2] && dirt[0] < 60 && dirt[1] == 0,
              "a coloured grip keeps the tape's scuffs (pale) and dirt (dark)");
    }
    look.colour.reset();
    look.graphic = own;
    auto art = flat(8, 8, {255, 255, 255, 255}); // the left half green, the right half blue
    for (std::uint32_t i = 0; i < 64; ++i) art.rgba[i * 4] = 0, art.rgba[i * 4 + (i % 8 < 4 ? 2 : 1)] = 0;
    const auto green = [&](std::uint32_t x, std::uint32_t y) { const auto p = at(out, x, y); return p[1] > 200 && p[2] < 40; };
    const auto blue = [&](std::uint32_t x, std::uint32_t y) { const auto p = at(out, x, y); return p[2] > 200 && p[1] < 40; };
    const auto picture = grip_picture(art);
    const auto bare = std::array{40, 60, 80, 99};
    const auto paint = [&](std::array<float, 4> placement) { look.graphic->placement = placement; out = paint_griptape(deck, texels, look, picture, std::nullopt); };
    paint(GripGraphic::start); // square: upright on a board held on its tail, inside the edges (8 texels a half deck width along, 16 across)
    check(at(out, 2, 16) == bare && at(out, 32, 0) == bare && at(out, 2, 40) == bare && blue(32, 8) && green(32, 24), "it starts in the middle, upright on a standing board");
    paint({3.1415927f, 1.f, 0.f, 0.f});
    check(green(32, 8) && blue(32, 24), "half a turn");
    paint({0.f, 1.f, 2.f, 0.f});
    check(at(out, 32, 8) == bare && blue(48, 8) && green(48, 24), "moved along the deck");
    paint({0.f, 20.f, 0.f, 0.f});
    check(at(out, 2, 4) != bare && at(out, 61, 28) != bare && at(out, 2, 40) == bare, "made large it covers the grip and nothing else");
}

void with_data(const fs::path& game) {
    std::error_code ec;
    if (game.empty() || !fs::exists(game / "content" / "createacharacter.big", ec)) { std::printf("SKIP: no game data\n"); return; }
    ForeignCasPaths none;
    const auto sources = open_cas_sources(game / "content" / "createacharacter.big", {}, &none);
    check(sources && sources->db, "the part database");
    if (!sources || !sources->db) return;
    const auto& db = *sources->db;
    std::optional<CasPartGeometry> deck;
    const CasDbModel* model = nullptr;
    for (const auto& [id, m] : db.models)
        if (m.slot == "SkateBoard" && m.name == "skateboard" && foreign_model_source(id) == CosmeticSource::skate3)
            if (const auto bytes = sources->read(cas_model_path(m))) { deck = read_cas_part_geometry(*bytes, "SkateBoard"); model = &m; break; }
    check(deck.has_value(), "Skate 3's deck");
    if (!deck) return;
    const auto texels = deck_grip_texels(*deck, 1024, 1024);
    std::size_t grip = 0, low = 0;
    for (std::size_t i = 0; i < texels.on.size(); ++i) if (texels.on[i]) ++grip, low += i / 1024 >= 520;
    std::printf("INFO   the grip: %zu of %zu texels, %zu below the middle, aspect %.2f\n", grip, texels.on.size(), low, texels.aspect);
    check(grip > texels.on.size() / 4 && grip < texels.on.size() * 55 / 100 && low == 0, "the grip is the map's top half");
    check(texels.aspect > 3.f && texels.aspect < 5.f, "a deck is about four times as long as wide");
    GripLook look;
    look.colour = {{.8f, .1f, .1f}};
    std::vector<SkateTexture> sheet;
    int maps = 0;
    for (const auto& loop : model->material_loops)
        for (const auto material : loop) {
            const auto mat = db.materials.find(material);
            if (mat == db.materials.end()) continue;
            for (const auto& [channel, id] : mat->second.textures) {
                const auto bytes = channel == "diffuse" ? sources->read(cas_texture_path(id)) : std::nullopt;
                if (!bytes || maps >= 6) continue;
                const auto map = decode_cas_texture(*bytes, "deck");
                if (map.width != 512) continue;
                ++maps;
                sheet.push_back(paint_griptape(map, texels, GripLook{}, {}, std::nullopt));
                sheet.push_back(paint_griptape(map, texels, look, {}, std::nullopt));
                bool rest = true;
                for (std::size_t i = 0; i < texels.on.size(); ++i)
                    if (!texels.on[i]) for (std::size_t c = 0; c < 4; ++c) rest = rest && sheet[sheet.size() - 2].rgba[i * 4 + c] == sheet.back().rgba[i * 4 + c];
                check(rest, "a colour leaves the graphic and the ply of deck map " + std::to_string(maps));
            }
        }
    if (!sheet.empty()) {
        const auto from = std::chrono::steady_clock::now();
        for (int k = 0; k < 10; ++k) (void)paint_griptape(sheet.back(), texels, look, {}, std::nullopt);
        std::printf("INFO   a deck map painted in %.1f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count() / 10.0);
    }
    check(maps > 0, "deck maps painted");
    char* e = nullptr;
    std::size_t n = 0;
    if (_dupenv_s(&e, &n, "SKATE3_GRIP_SHEET") == 0 && e && !sheet.empty()) {
        std::ofstream out(e, std::ios::binary);
        out << "P7\nWIDTH 1024\nHEIGHT " << 1024 * sheet.size() << "\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n";
        for (const auto& t : sheet) out.write(reinterpret_cast<const char*>(t.rgba.data()), static_cast<std::streamsize>(t.rgba.size()));
    }
    std::free(e);

    // the record: saved and read back, and the text the skater is built from
    CasSession s;
    s.sources = sources;
    s.db_big = game / "big" / "db.big";
    const auto dir = fs::temp_directory_path() / "skate3_griptape_tests";
    fs::create_directories(dir, ec);
    s.record_path = dir / "record.txt";
    fs::remove(s.record_path, ec);
    if (!s.ensure_loaded()) { check(false, "a session"); return; }
    s.new_player(true);
    check(s.profile_text(true).find("Grip") == std::string::npos, "nothing picked: no line about the grip");
    s.set_colour(cac::grip_colour_slot, "#336699");
    s.record.colours[cac::grip_graphic_slot] = "00000c4c03e38817|1|2|0|0.5";
    const auto text = s.profile_text(true);
    check(text.find("tint\tGripColour\t0.200000,0.400000,0.600000\t") != std::string::npos && text.find("tint\tGripGraphic_00000c4c03e38817\t1,2,0\t0.5,0,0\n") != std::string::npos,
          "the colour and a game graphic as tint lines");
    s.record.save(s.record_path, s.parts);
    cac::Record back;
    check(back.load(s.record_path, s.parts) && back.colours == s.record.colours, "the readable record keeps both");
    s.record.colours[cac::grip_graphic_slot] = "local-png:mine.png|0|1|2|0.5";
    check(s.profile_text(true).find("stamp_png\tGripGraphic\t0\t0\t1\t2\t0.5\t0\tlocal-png:mine.png\t") != std::string::npos, "a picture as a stamp_png line");
    fs::remove_all(dir, ec);
}
// ==== moving grip ==== (user 2026-12-12: the griptape's GIF did not move) a painted video: its registry, its name kept by the material
// maps, and LocalCasVideo painting each frame of its source (here another player's picture held in memory: no file)
void moving_grip() {
    check(is_cas_painted_video("cas-painted:grip-1") && !is_cas_painted_video("Retail_SkateBoard_params") && plays_as_cas_video("cas-painted:x") &&
              !plays_as_cas_video("Retail_SkateBoard_params"),
          "a painted video is told by its name");
    const auto painter = std::make_shared<CasVideoPainter>();
    painter->source = "net-png:gripframes.gif";
    painter->width = painter->height = 2;
    painter->paint = [](const SkateTexture& frame) { auto out = flat(8, 4, {frame.rgba[0], frame.rgba[1], frame.rgba[2], 255}); return out; };
    set_cas_video_painter("cas-painted:grip-test", painter);
    set_cas_video_painter("not-painted:grip-test", painter);
    check(cas_video_painter("cas-painted:grip-test") == painter && !cas_video_painter("not-painted:grip-test"), "a painter is found by its name (a painted name only)");
    for (int i = 0; i < 8; ++i) set_cas_video_painter("cas-painted:filler-" + std::to_string(i), painter);
    check(!cas_video_painter("cas-painted:grip-test") && cas_video_painter("cas-painted:filler-7"), "only the last few painters are kept");
    // the material maps keep a painted map's name (any kind) and a kind 9 picture's, and give every other map the usual name
    const auto dir = fs::temp_directory_path() / "skate3_moving_grip_test";
    std::error_code ec;
    fs::create_directories(dir, ec);
    std::vector<MaterialMap> maps{{"Retail_SkateBoard", 5, flat(2, 2, {9, 9, 9, 255})}, {"Retail_SkateBoard", 4, flat(2, 1, {1, 2, 3, 4})}};
    maps[0].texture.name = "cas-painted:grip-0123456789abcdef";
    maps[1].texture.name = "whatever";
    save_material_maps(maps, dir / "m.s3matx");
    const auto back = load_material_maps(dir / "m.s3matx");
    check(back.size() == 2 && back[0].texture.name == "cas-painted:grip-0123456789abcdef" && back[1].texture.name == "Retail_SkateBoard_params" &&
              back[0].texture.rgba == maps[0].texture.rgba,
          "the material maps keep a painted map's name");
    fs::remove_all(dir, ec);
#ifdef _WIN32
    // the player plays the source's frames, each painted into the whole texture
    StreamedCasGraphic frames;
    frames.frames = {std::make_shared<const SkateTexture>(flat(2, 2, {200, 10, 10, 255})), std::make_shared<const SkateTexture>(flat(2, 2, {10, 200, 10, 255}))};
    frames.frame_ms = 40;
    set_streamed_cas_graphic("gripframes.gif", frames);
    LocalCasVideo video(painter);
    bool red = false, green = false, sized = true;
    for (int i = 0; i < 200 && !(red && green); ++i) {
        if (const auto f = video.latest()) {
            sized = sized && f->width == 8 && f->height == 4;
            red = red || at(*f, 0, 0)[0] == 200;
            green = green || at(*f, 7, 3)[1] == 200;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    check(red && green && sized, "a painted video plays its source's frames, each painted into the whole texture");
#endif
}
} // namespace

int main(int argc, char** argv) {
    synthetic();
    moving_grip();
    with_data(argc > 1 ? fs::path(argv[1]) : fs::path());
    std::printf(failures ? "%d FAILED\n" : "griptape: all passed\n", failures);
    return failures ? 1 : 0;
}
