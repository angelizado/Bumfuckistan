// ==== mouse ==== the game's menus by the mouse (viewer/examples/menu_mouse.hpp): rows, tabs and button prompts from the drawn boxes.
#include "menu_mouse.hpp"

#include <iostream>
#include <string>
#include <vector>

using skate3::assets::AptDrawn;
using skate3::viewer::host::MenuMouse;
using Act = MenuMouse::Act;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) { ++failures; std::cout << "FAIL " << what << '\n'; }
}
static bool is(const std::vector<MenuMouse::Out>& out, Act act, int count = 1, std::string button = {}) {
    return out.size() == 1 && out[0].act == act && out[0].count == count && out[0].button == button;
}

// A crossbar-like column (rows 0..2, `lit` highlighted; the lit row's glow reaches over row 1), three categories, two prompts.
static std::vector<AptDrawn> screen(int lit) {
    std::vector<AptDrawn> d;
    for (int r = 0; r < 3; ++r) {
        const std::string row = "mColumn.mSubcat" + std::to_string(r);
        const float y = -.5f + .2f * r;
        d.push_back({"m", row + ".mText.mTitle", 0, {-.6f, y, -.4f, y + .1f}});
        d.push_back({"m", row + ".mText", r == lit ? 9u : 19u, r == lit ? std::array{-.7f, y - .2f, -.2f, y + .3f} : std::array{-.6f, y, -.4f, y + .1f}});
        d.push_back({"m", row, 0, {-.7f, y - .2f, -.2f, y + .3f}});
    }
    for (int c = 0; c < 3; ++c) {
        const float x = -.6f + .1f * c;
        d.push_back({"m", "cat" + std::to_string(c) + (c == 0 ? ".mIconSelected" : ".mIconUnselected"), 0, {x, -.8f, x + .05f, -.75f}});
        d.push_back({"m", "cat" + std::to_string(c), 0, {x, -.8f, x + .05f, -.75f}});
    }
    d.push_back({"m", "panel.buttonHelp.mButton0.mButtonRender", 0, {.5f, .8f, .55f, .85f}, 77});
    d.push_back({"m", "panel.buttonHelp.mButton0", 0, {.5f, .8f, .55f, .85f}, 77});
    d.push_back({"m", "panel.buttonHelp.mText0", 0, {.56f, .8f, .7f, .85f}});
    return d;
}

int main() {
    const auto letter = [](std::uint32_t slot) { return slot == 77 ? std::string("B") : std::string(); };
    MenuMouse m;
    const auto at = [](float x, float y) { return std::optional(std::array{x, y}); };
    check(m.frame(screen(0), at(.9f, .9f), false, false, 0.f, letter).empty(), "nothing under the cursor: nothing");
    check(is(m.frame(screen(0), at(-.5f, -.05f), false, false, 0.f, letter), Act::down, 2), "over row 2: two down (not the lit row's glow)");
    check(m.frame(screen(0), at(-.5f, -.05f), false, false, 0.f, letter).empty(), "still: nothing more");
    check(is(m.frame(screen(2), at(-.5f, -.05f), true, false, 0.f, letter), Act::select), "a click on the lit row selects it");
    m.frame(screen(2), at(-.5f, -.05f), false, false, 0.f, letter);
    const auto click = m.frame(screen(2), at(-.45f, -.25f), true, false, 0.f, letter);
    check(is(click, Act::up, 1), "a click on another row moves there first");
    check(m.frame(screen(2), at(-.45f, -.25f), true, false, 0.f, letter).empty(), "held, on its way: nothing");
    check(is(m.frame(screen(1), at(-.45f, -.25f), false, false, 0.f, letter), Act::select), "then selects it once lit");
    check(is(m.frame(screen(1), at(-.38f, -.78f), true, false, 0.f, letter), Act::right, 2), "a category: right twice");
    m.frame(screen(1), at(.6f, .82f), false, false, 0.f, letter);
    check(is(m.frame(screen(1), at(.6f, .82f), true, false, 0.f, letter), Act::button, 1, "B"), "a prompt's words press its button");
    check(is(m.frame(screen(1), at(.9f, .9f), false, true, 0.f, letter), Act::back), "the right button is B");
    check(is(m.frame(screen(1), at(.9f, .9f), false, false, -2.f, letter), Act::down, 2), "the wheel towards you: down");

    const auto groups = MenuMouse::parse(screen(1), letter);
    check(groups.size() == 3, "three groups: the column, the categories, the prompts");

    // Game Settings' rows: the label is .mTitle (its words .mTitle.mTitle); a value's arrow
    std::vector<AptDrawn> settings;
    for (int r = 0; r < 2; ++r) {
        const std::string row = "mContent.mItem" + std::to_string(r);
        const float y = r * .2f;
        settings.push_back({"m", row + ".mTitle.mTitle", 0, {0.f, y, .3f, y + .1f}});
        settings.push_back({"m", row + ".mTitle", r == 0 ? 9u : 19u, {0.f, y, .3f, y + .1f}});
        settings.push_back({"m", row, 0, {0.f, y, .3f, y + .1f}});
    }
    settings.push_back({"m", "mContent.mItem0.mArrowright", 0, {.3f, -.2f, .6f, .3f}});
    settings.push_back({"m", "mContent.mItem0.mArrowright..mFlicker", 0, {.32f, 0.f, .36f, .1f}});
    MenuMouse s;
    check(is(s.frame(settings, at(.1f, .25f), false, false, 0.f, letter), Act::down, 1), "a .mTitle row: down");
    s.frame(settings, at(.34f, .05f), false, false, 0.f, letter);
    check(is(s.frame(settings, at(.34f, .05f), true, false, 0.f, letter), Act::right), "a value's right arrow: right");
    // the host's two-column settings grid: the cursor walks down the left column, then the right one
    std::vector<AptDrawn> grid;
    for (int i = 0; i < 4; ++i) {
        const float x = i < 2 ? -.5f : 0.f, y = (i % 2) * .2f;
        grid.push_back({"host", "settings.Item" + std::to_string(i), 0, {x, y, x + .4f, y + .15f}});
        grid.push_back({"host", "settings.Item" + std::to_string(i) + ".mText", i == 0 ? 9u : 19u, {x, y, x + .4f, y + .15f}});
    }
    MenuMouse g;
    check(is(g.frame(grid, at(.1f, .05f), false, false, 0.f, letter), Act::down, 2), "the grid's top right cell: two down (the cursor's order)");
    MenuMouse still;
    still.reset(at(.1f, .05f), true, false); // off the menus last frame (the click that opened this one still held)
    check(still.frame(grid, at(.1f, .05f), true, false, 0.f, letter).empty(), "a screen that opens under a still cursor and a held button: nothing");
    // Edit Skater's thumbnail grid: 3 across, tile 1 lit (frame 18, the rest 39); the tile's glow box reaches over its neighbours
    const auto thumbs = [](int lit) {
        std::vector<AptDrawn> d;
        for (int i = 0; i < 9; ++i) {
            const float x = -.8f + .17f * (i % 3), y = -.7f + .28f * (i / 3);
            const std::string tile = "mSelection.mThumbnails.mThumb" + std::to_string(i);
            d.push_back({"m", tile + ".mImageComponent", 0, {x, y, x + .14f, y + .24f}});
            d.push_back({"m", tile, i == lit ? 18u : 39u, {x - .03f, y - .03f, x + .2f, y + .3f}});
        }
        return d;
    };
    check(MenuMouse::parse(thumbs(1), letter).size() == 1 && MenuMouse::parse(thumbs(1), letter)[0].columns == 3, "the thumbnails: one grid, 3 across");
    MenuMouse t;
    const auto to8 = t.frame(thumbs(1), at(-.8f + .17f * 2 + .07f, -.7f + .56f + .12f), true, false, 0.f, letter); // tile 8's picture
    check(to8.size() == 2 && to8[0].act == Act::down && to8[0].count == 2 && to8[1].act == Act::right && to8[1].count == 1,
          "a click on the bottom right tile: two down, one right");
    check(is(t.frame(thumbs(8), at(-.8f + .17f * 2 + .07f, -.7f + .56f + .12f), true, false, 0.f, letter), Act::select), "then selects it once lit");
    // Edit Skater's Skin: the Skin Color row (mItem0) holds swatches item0..4 (item1 lit: frame 8, the rest 27); the Hue row below
    const auto skin = [](int row, int swatch) {
        std::vector<AptDrawn> d;
        for (int r = 0; r < 2; ++r) {
            const std::string item = "mMorphmenu.mItem" + std::to_string(r);
            const float y = -.6f + .3f * r;
            d.push_back({"m", item + ".mTitle.mTitle", 0, {-.8f, y, -.6f, y + .05f}});
            d.push_back({"m", item + ".mTitle", 19u, {-.8f, y, -.6f, y + .05f}}); // (these rows' labels stay unlit: the row plays 9 / 19)
            d.push_back({"data/fe\\source/controls/highlight_morph.apt", item, r == row ? 9u : 19u, {-.8f, y, -.3f, y + .2f}});
        }
        for (int k = 0; k < 5; ++k) {
            const float x = -.8f + .06f * k;
            d.push_back({"data/fe\\source/controls/highlight_color.apt", "mMorphmenu.mItem0.item" + std::to_string(k), k == swatch ? 8u : 27u, {x, -.55f, x + .05f, -.4f}});
        }
        return d;
    };
    const float sw3 = -.8f + .06f * 3 + .025f;
    MenuMouse c;
    check(is(c.frame(skin(1, 1), at(sw3, -.47f), true, false, 0.f, letter), Act::up), "a swatch of another row: up to that row first (no A)");
    check(c.frame(skin(0, 1), at(sw3, -.47f), false, false, 0.f, letter).empty(), "the click does not select the row");
    check(is(c.frame(skin(0, 1), at(sw3 + .003f, -.47f), false, false, 0.f, letter), Act::right), "then over swatch 3 on the lit row: one right");
    check(c.frame(skin(0, 1), at(sw3 + .003f, -.47f), false, false, 0.f, letter).empty(), "still at swatch 1: wait for that step");
    check(is(c.frame(skin(0, 2), at(sw3 + .003f, -.47f), false, false, 0.f, letter), Act::right), "swatch 2 lit: the next right");
    check(c.frame(skin(0, 3), at(sw3 + .003f, -.47f), false, false, 0.f, letter).empty(), "there: nothing more");
    c.frame(skin(0, 3), at(sw3, -.47f), false, false, 0.f, letter);
    check(c.frame(skin(0, 3), at(sw3, -.47f), true, false, 0.f, letter).empty(), "a click on the lit swatch: nothing (A is the screen's Accept)");
    if (failures) { std::cout << failures << " failure(s)\n"; return 1; }
    std::cout << "menu mouse units: ok\n";
    return 0;
}
