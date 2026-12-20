// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The classic shell's layout math (docs/ui-design.md §2): where the canvas,
// shelves and trays go for the standard layout, hidden shelves, narrow and
// wide windows, and the left-handed mirror; plus the layout JSON round trip.
#include "TestHarness.h"

#include "app/UiScale.h"
#include "app/ShellGeometry.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

using namespace sf;

namespace {

bool near(float a, float b) { return std::abs(a - b) < 0.01f; }

Json shelfJson(const std::vector<std::string>& ids) {
    Json a = Json::array();
    for (const auto& id : ids) a.push(id);
    return a;
}

bool rectIs(const CanvasRect& r, float x, float y, float w, float h) {
    return near(r.x, x) && near(r.y, y) && near(r.w, w) && near(r.h, h);
}

} // namespace

TEST(shell_standard_layout_1600x960) {
    const ShellGeometry g = computeShell(standardLayout(), 1600, 960, 1.0f);
    CHECK(!g.narrow);
    CHECK(rectIs(g.canvas, 96, 110, 1144, 772));             // §2.2 (medium shelf tiles)
    CHECK(rectIs(g.rightTray, 1300, 46, 300, 914));
    CHECK(rectIs(g.rightDivider, 1292, 46, 8, 914));
    CHECK(rectIs(g.rightShelf, 1240, 110, 52, 772));
    CHECK(rectIs(g.leftShelf, 8, 110, 88, 772));
    CHECK(rectIs(g.topShelf, 8, 46, 1284, 64));
    CHECK(rectIs(g.bottomShelf, 8, 882, 1284, 78));
    CHECK(near(g.leftTray.w, 0));
}

TEST(shell_bottom_shelf_tile_sizes) {
    UiLayout l = standardLayout();
    l.shelfTiles = 0; // small: the canvas gets the height back
    CHECK(rectIs(computeShell(l, 1600, 960, 1.0f).bottomShelf, 8, 900, 1284, 60));
    CHECK(near(computeShell(l, 1600, 960, 1.0f).canvas.h, 790));
    l.shelfTiles = 2;
    CHECK(near(computeShell(l, 1600, 960, 1.0f).bottomShelf.h, 96));
    UiLayout back;
    std::string err;
    CHECK(fromJson(toJson(l), back, err) && back.shelfTiles == 2);
}

TEST(shell_empty_shelves_hide_outside_customize) { // #139
    UiLayout l = standardLayout();
    l.rightShelf = {"sep"}; // separators alone count as empty
    l.leftShelf.clear();
    ShellGeometry g = computeShell(l, 1600, 960, 1.0f);
    CHECK(near(g.rightShelf.w, 0) && near(g.leftShelf.w, 0));
    CHECK(rectIs(g.canvas, 8, 110, 1284, 772)); // the canvas takes both shelves' room
    l.customize = true; // back while customizing, to drop items onto
    g = computeShell(l, 1600, 960, 1.0f);
    CHECK(rectIs(g.rightShelf, 1240, 110, 52, 772));
    CHECK(rectIs(g.canvas, 96, 110, 1144, 772));
    l.customize = false;
    l.topShelf = {"row"};
    l.bottomShelf.clear();
    g = computeShell(l, 1600, 960, 1.0f);
    CHECK(near(g.topShelf.h, 0) && near(g.bottomShelf.h, 0));
    CHECK(rectIs(g.canvas, 8, 46, 1284, 914));
    UiLayout back; // a saved layout with empty shelves loads with them empty
    std::string err;
    CHECK(fromJson(toJson(l), back, err) && back.leftShelf.empty() && back.bottomShelf.empty());
    CHECK(computeShell(l, 1600, 960, 1.0f, 0.0f, sculptForgeMetrics(8.0f)).canvas.w > 1200.0f); // tiles
}

TEST(shell_standard_layout_1920x1080) {
    const ShellGeometry g = computeShell(standardLayout(), 1920, 1080, 1.0f);
    CHECK(rectIs(g.canvas, 96, 110, 1444, 892)); // §2.3: the extra width goes to the canvas
    CHECK(near(g.rightTray.w, 320));
    CHECK(near(g.rightDivider.x, 1592));
}

TEST(shell_scales_with_the_ui) {
    const ShellGeometry g = computeShell(standardLayout(), 3200, 1920, 2.0f);
    CHECK(rectIs(g.canvas, 192, 220, 2288, 1544));
}

TEST(shell_tab_over_a_shelf_hides_that_shelf_only) {
    const ShellGeometry all = computeShell(standardLayout(), 1600, 960, 1.0f);
    UiLayout l = standardLayout();
    l.shelvesHidden = 1; // the top shelf
    ShellGeometry g = computeShell(l, 1600, 960, 1.0f);
    CHECK(g.shelves && g.topShelf.h == 0.0f);
    CHECK(g.leftShelf.w == all.leftShelf.w && g.rightShelf.w == all.rightShelf.w && g.bottomShelf.h == all.bottomShelf.h);
    CHECK(g.rightTray.w == all.rightTray.w); // the trays stay
    CHECK(g.canvas.h > all.canvas.h);
    l.shelvesHidden = 1 | 2 | 4 | 8;
    g = computeShell(l, 1600, 960, 1.0f);
    CHECK(g.topShelf.h == 0.0f && g.leftShelf.w == 0.0f && g.rightShelf.w == 0.0f && g.bottomShelf.h == 0.0f);
    l.customize = true; // Customize Shelves shows every shelf
    CHECK(computeShell(l, 1600, 960, 1.0f).topShelf.h > 0.0f);
    l.customize = false;
    l.shelvesHidden = 2 | 8; // saved with the layout
    UiLayout back;
    std::string err;
    CHECK(fromJson(toJson(l), back, err) && back.shelvesHidden == (2 | 8));
}


TEST(shell_hidden_shelves_console_and_trays) {
    UiLayout l = standardLayout();
    l.shelvesVisible = false; // Tab
    ShellGeometry g = computeShell(l, 1600, 960, 1.0f);
    CHECK(rectIs(g.canvas, 0, 46, 1600, 914));

    l = standardLayout();
    l.consoleOpen = true;
    l.consoleHeight = 160;
    g = computeShell(l, 1600, 960, 1.0f);
    CHECK(near(g.canvas.y + g.canvas.h, 722)); // §2.2: the console pushes the canvas bottom up
    CHECK(rectIs(g.console, 8, 722, 1284, 160));
    l.consoleHeight = 9000;
    CHECK(near(computeShell(l, 1600, 960, 1.0f).console.h, 400)); // clamped

    l = standardLayout();
    l.leftTrayOpen = true;
    l.rightTrayOpen = false;
    l.paletteBarVisible = false;
    g = computeShell(l, 1600, 960, 1.0f);
    CHECK(rectIs(g.leftTray, 0, 24, 300, 936));
    CHECK(near(g.canvas.x, 300 + 8 + 88));
    CHECK(near(g.canvas.x + g.canvas.w, 1600 - 8 - 52));
    CHECK(near(g.canvas.y, 24 + 64));
}

TEST(shell_narrow_and_left_handed) {
    ShellGeometry g = computeShell(standardLayout(), 1200, 800, 1.0f);
    CHECK(g.narrow);
    CHECK(near(g.rightTray.w, 0)); // collapses to its divider
    CHECK(near(g.leftShelf.w, 72));

    UiLayout l = standardLayout();
    l.leftHanded = true;
    g = computeShell(l, 1600, 960, 1.0f);
    CHECK(rectIs(g.rightTray, 0, 46, 300, 914)); // the tray swaps sides
    CHECK(near(g.rightShelf.x, 308));
    CHECK(rectIs(g.canvas, 360, 110, 1144, 772));
}

TEST(shell_tray_width_and_layout_json) {
    CHECK(near(trayWidth(300, 1600), 300));
    CHECK(near(trayWidth(300, 1920), 320));
    CHECK(near(trayWidth(100, 1600), 240));
    CHECK(near(trayWidth(900, 1600), 480));

    UiLayout l = standardLayout();
    CHECK(l.bottomShelf.size() > 10);
    CHECK(l.rightTray.size() == 1 && l.rightTray[0] == "tool");
    l.leftTray = {"brush", "stroke"};
    l.leftTrayOpen = true;
    l.bottomShelf.push_back("brush.recipe.Dragon Scales");
    UiLayout back;
    std::string err;
    CHECK(fromJson(toJson(l), back, err));
    CHECK(back.leftTray == l.leftTray);
    CHECK(back.leftTrayOpen);
    CHECK(back.bottomShelf == l.bottomShelf);
    CHECK(back.topShelf == l.topShelf);
}

TEST(shell_camera_notch_inset) {
    // A 16-inch MacBook Pro filled edge to edge: 1728x1117 logical, a 37 px band beside the notch.
    const UiLayout l = standardLayout();
    const ShellGeometry plain = computeShell(l, 1728, 1117, 1.0f);
    const ShellGeometry g = computeShell(l, 1728, 1117, 1.0f, 37.0f);
    CHECK(plain.notchBand.h == 0.0f && plain.title.y == 0.0f);
    CHECK(g.notchBand.h == 37.0f && g.title.y == 37.0f);
    CHECK(g.paletteBar.y == 37.0f + g.title.h);
    CHECK(g.canvas.y == plain.canvas.y + 37.0f && g.canvas.h == plain.canvas.h - 37.0f);
    CHECK(g.rightTray.y == plain.rightTray.y + 37.0f);
    CHECK(computeShell(l, 1728, 1117, 1.0f, 5000.0f).notchBand.h <= 1117.0f * 0.25f); // never eats the window
}

TEST(shell_right_shelf_undo_redo) {
    // #43: Undo and Redo top the right shelf; a layout stored before them (version < 3) gets them on load, once.
    const UiLayout l = standardLayout();
    CHECK(l.rightShelf.size() > 3 && l.rightShelf[0] == "edit.undo" && l.rightShelf[1] == "edit.redo");
    Json old = toJson(l);
    old.set("version", 2.0);
    old.set("rightShelf", shelfJson({"view.frame", "view.mask"}));
    UiLayout back;
    std::string err;
    CHECK(fromJson(old, back, err));
    CHECK(back.rightShelf.size() == 5 && back.rightShelf[0] == "edit.undo" && back.rightShelf[1] == "edit.redo" &&
          back.rightShelf[3] == "view.frame");
    // A current layout the user took them out of stays without them.
    Json now = toJson(l);
    now.set("rightShelf", shelfJson({"view.frame"}));
    CHECK(fromJson(now, back, err));
    CHECK(back.rightShelf.size() == 1);
}

TEST(shell_left_shelf_stroke_popup) {
    // The stroke popup's button sits under the Stroke tile; a layout stored before it (version < 4) gets it there.
    const UiLayout l = standardLayout();
    const auto tile = std::find(l.leftShelf.begin(), l.leftShelf.end(), "widget.tile.stroke");
    CHECK(tile != l.leftShelf.end() && tile + 1 != l.leftShelf.end() && *(tile + 1) == "stroke.popup");
    Json old = toJson(l);
    old.set("version", 3.0);
    old.set("leftShelf", shelfJson({"widget.tile.brush", "widget.tile.stroke", "widget.color"}));
    UiLayout back;
    std::string err;
    CHECK(fromJson(old, back, err));
    CHECK(back.leftShelf.size() == 4 && back.leftShelf[2] == "stroke.popup" && back.leftShelf[3] == "widget.color");
    // A current layout the user took it out of stays without it.
    Json now = toJson(l);
    now.set("leftShelf", shelfJson({"widget.tile.stroke"}));
    CHECK(fromJson(now, back, err));
    CHECK(back.leftShelf.size() == 1);
}

TEST(shell_right_shelf_view_toggles) {
    // The view toggles (foirgairwolf on Discord) sit under Rotate (Turntable, Ortho, Floor) and Paint (Flat); a layout
    // stored before them (version < 5) gets them there, without doubling any it already has.
    for (int shell = 0; shell < 2; ++shell) {
        const UiLayout l = standardLayout(shell);
        const auto rotate = std::find(l.rightShelf.begin(), l.rightShelf.end(), "widget.nav.rotate");
        CHECK(rotate != l.rightShelf.end() && rotate + 3 < l.rightShelf.end() && *(rotate + 1) == "view.turntable" &&
              *(rotate + 2) == "view.ortho" && *(rotate + 3) == "view.floor_grid");
        const auto paint = std::find(l.rightShelf.begin(), l.rightShelf.end(), "view.vertexpaint");
        CHECK(paint != l.rightShelf.end() && paint + 1 != l.rightShelf.end() && *(paint + 1) == "view.micro" &&
              *(paint + 2) == "view.flat_shading");
    }
    Json old = toJson(standardLayout());
    old.set("version", 4.0);
    old.set("rightShelf", shelfJson({"edit.undo", "widget.nav.rotate", "view.floor_grid", "sep", "view.vertexpaint"}));
    UiLayout back;
    std::string err;
    CHECK(fromJson(old, back, err));
    const std::vector<std::string> want = {"edit.undo", "widget.nav.rotate", "view.turntable", "view.ortho", "view.floor_grid",
                                           "sep", "view.vertexpaint", "view.micro", "view.flat_shading"};
    CHECK(back.rightShelf == want);
    // Without the neighbours (moved or taken out), nothing is added; a current layout stays as it is.
    old.set("rightShelf", shelfJson({"view.frame"}));
    CHECK(fromJson(old, back, err));
    CHECK(back.rightShelf.size() == 1);
    Json now = toJson(standardLayout());
    now.set("rightShelf", shelfJson({"widget.nav.rotate", "view.vertexpaint"}));
    CHECK(fromJson(now, back, err));
    CHECK(back.rightShelf.size() == 2);
}

// #85 (regression of #41): on macOS a window saved full screen comes back maximised, never straight into full screen
// (its traffic lights couldn't be reached); elsewhere it comes back full screen.
TEST(window_restore_fullscreen) {
    CHECK(!restoresFullscreen(true, true));
    CHECK(!restoresFullscreen(false, true));
    CHECK(restoresFullscreen(true, false));
    CHECK(!restoresFullscreen(false, false));
#if defined(__APPLE__)
    CHECK(!restoresFullscreen(true));
#endif
}

// #107: a tiled look's gaps don't make a 1280 px window narrow; the right tray opens as it does in Classic.
TEST(shell_tiled_look_not_narrow_at_1280) {
    const UiLayout l = standardLayout(1);
    const ShellGeometry classic = computeShell(l, 1280, 720, 1.0f, 0.0f, sculptForgeMetrics(0.0f));
    const ShellGeometry tiled = computeShell(l, 1280, 720, 1.0f, 0.0f, sculptForgeMetrics(6.0f));
    CHECK(!classic.narrow && !tiled.narrow);
    CHECK(classic.rightTray.w > 0.0f && tiled.rightTray.w > 0.0f);
    CHECK(tiled.rightTray.x + tiled.rightTray.w <= 1280.0f);
    CHECK(computeShell(l, 1200, 720, 1.0f, 0.0f, sculptForgeMetrics(6.0f)).narrow); // below 1280: narrow, as before
}

// #105: windows go inside the display's usable area, at its scale.
TEST(window_fits_display) {
    // A Legion 5 Pro: 2560x1600, the taskbar 96 px at 200 %, a 62 px title bar.
    const WindowRect usable{0, 0, 2560, 1504};
    const WindowBorders frame{62, 0, 0, 0};
    // The 1600x960 stored by 0.10.10 (no scale): 3200x1920 at 200 %, which doesn't fit: maximised, inside.
    WindowFit f = fitWindow({100, 100, 1600, 960}, true, true, 0.0f, usable, frame, 2.0f);
    CHECK(f.maximize);
    CHECK(f.rect.x >= 0 && f.rect.y >= 62 && f.rect.x + f.rect.w <= 2560 && f.rect.y + f.rect.h <= 1504);
    // At 150 %: 2400x1440 just fits under the title bar, moved up 36 px to clear the taskbar.
    f = fitWindow({100, 100, 1600, 960}, true, true, 0.0f, usable, frame, 1.5f);
    CHECK(!f.maximize && f.rect.w == 2400 && f.rect.h == 1440 && f.rect.x == 100 && f.rect.y == 64);
    // Stored at 150 % and opened at 150 %: as it was.
    f = fitWindow({200, 150, 1800, 1100}, true, true, 1.5f, usable, frame, 1.5f);
    CHECK(!f.maximize && f.rect.x == 200 && f.rect.y == 150 && f.rect.w == 1800 && f.rect.h == 1100);
    // A first start at 125 %: 2000x1200, centred.
    f = fitWindow({0, 0, 1600, 960}, false, false, 0.0f, usable, frame, 1.25f);
    CHECK(!f.maximize && f.rect.w == 2000 && f.rect.h == 1200 && f.rect.x == 280 && f.rect.y == 62 + (1442 - 1200) / 2);
    // Half off the screen to the left and above (a monitor that went, a moved taskbar): pulled back in.
    f = fitWindow({-300, -40, 1600, 960}, true, true, 1.0f, usable, frame, 1.0f);
    CHECK(!f.maximize && f.rect.x == 0 && f.rect.y == 62);
    f = fitWindow({2000, 1000, 1600, 960}, true, true, 1.0f, usable, frame, 1.0f);
    CHECK(f.rect.x == 960 && f.rect.y == 1504 - 960);
    // A second monitor left of the main one.
    f = fitWindow({-1900, 50, 1600, 960}, true, true, 1.0f, {-1920, 0, 1920, 1040}, {30, 0, 0, 0}, 1.0f);
    CHECK(f.rect.x == -1900 && f.rect.y == 50);
}

// Panels in their own windows (docs/design/detach-panels.md): panels.json round trip, bad entries dropped, and a
// stored position used only while a display still shows the window's top.
TEST(panel_placements_json) {
    std::vector<PanelPlacement> in{{"palette.tool", -1700, 120, 340, 700, true}, {"guide", 0, 0, 900, 700, false}};
    std::vector<PanelPlacement> out = panelPlacementsFromJson(panelPlacementsToJson(in));
    CHECK(out.size() == 2);
    CHECK(out[0].id == "palette.tool" && out[0].placed && out[0].x == -1700 && out[0].y == 120 && out[0].w == 340 && out[0].h == 700);
    CHECK(out[1].id == "guide" && !out[1].placed && out[1].w == 900);
    Json j;
    std::string err;
    CHECK(Json::parse(R"({"panels": [{"id": "controls", "w": 5, "h": 99999}, {"id": "controls"}, {"w": 300},
                                      {"id": ""}, {"id": "palette.brush", "x": "left", "y": 3}]})",
                      j, err));
    out = panelPlacementsFromJson(j);
    CHECK(out.size() == 2);
    CHECK(out[0].id == "controls" && out[0].w == 160 && out[0].h == 16384 && !out[0].placed);
    CHECK(out[1].id == "palette.brush" && !out[1].placed);
    CHECK(panelPlacementsFromJson(Json()).empty());
    // The main monitor and one to its left; the left one unplugged.
    const std::vector<DisplayRect> two{{0, 0, 2560, 1400}, {-1920, 0, 1920, 1040}}, one{{0, 0, 2560, 1400}};
    const PanelPlacement left{"palette.tool", -1700, 120, 340, 700, true};
    CHECK(panelOnDisplays(left, two));
    CHECK(!panelOnDisplays(left, one));
    CHECK(!panelOnDisplays({"guide", 0, 0, 900, 700, false}, two)); // the window system places it
}

// A pen dragging a detached panel's scroll bar (tpqz.draw, 0.14.5): ImGui's SDL backend puts the mouse back on the system
// cursor each frame while it counts no button held, which a pen's press never is. The panel keeps ImGui's mouse on the pen
// while it touches or moved within a second, and hands it back to a mouse at once.
TEST(panel_pen_keeps_the_mouse_while_it_touches_or_just_moved) {
    constexpr uint64_t kSec = 1000000000ull;
    PanelPen pen;
    CHECK(!pen.owns(5 * kSec)); // no pen seen: the backend's mouse
    pen.note(300.0f, 40.0f, false, 10 * kSec); // hovering
    CHECK(pen.owns(10 * kSec + kSec / 2) && pen.x == 300.0f && pen.y == 40.0f);
    CHECK(!pen.owns(11 * kSec + 1)); // it left a second ago
    pen.note(300.0f, 40.0f, true, 20 * kSec); // pressed on the bar
    CHECK(pen.owns(20 * kSec + 5 * kSec)); // held still for long: still the pen's
    pen.note(302.0f, 180.0f, true, 25 * kSec); // dragged down
    CHECK(pen.owns(25 * kSec) && pen.y == 180.0f);
    pen.note(302.0f, 180.0f, false, 26 * kSec); // lifted
    CHECK(pen.owns(26 * kSec + kSec / 2) && !pen.owns(28 * kSec));
    pen.release(); // the mouse moved
    CHECK(!pen.owns(26 * kSec + 1));
}

// Revert to Saved Layout and Reset Layout read whatever ui.json holds (#bug-reports: Revert crashed on a layout with its
// shelf items dragged off): a corrupt or odd layout must load into something the shell can lay out, in every built-in
// The left shelf's width: 88 (72 narrow) unless dragged, between that and 168, kept in the layout file.
TEST(left_shelf_width_default_clamp_and_roundtrip) {
    CHECK(leftShelfWidth(0.0f, 1600.0f) == 88.0f && leftShelfWidth(0.0f, 1000.0f) == 72.0f);
    CHECK(leftShelfWidth(140.0f, 1600.0f) == 140.0f);
    CHECK(leftShelfWidth(9999.0f, 1600.0f) == 168.0f && leftShelfWidth(10.0f, 1600.0f) == 88.0f);
    CHECK(leftShelfWidth(168.0f, 1000.0f) <= 300.0f); // (a narrow window: at most 30 % of it)
    UiLayout l = standardLayout();
    l.leftShelfWidth = 132.0f;
    const ShellGeometry g = computeShell(l, 1600.0f, 900.0f, 1.0f);
    CHECK(g.leftShelf.w == 132.0f && g.canvas.x == g.leftShelf.x + 132.0f);
    UiLayout back;
    std::string err;
    CHECK(fromJson(toJson(l), back, err));
    CHECK(back.leftShelfWidth == 132.0f);
    CHECK(!toJson(standardLayout()).has("leftShelfWidth")); // (the default is not stored)
    Json bad;
    CHECK(Json::parse(R"({"leftShelfWidth": -40})", bad, err) && fromJson(bad, back, err) && back.leftShelfWidth == 0.0f);
}

// A bottom sheet's drag lets go on a step (Folded, Compact, Full); a tray's and the left shelf's width stays where it was let go.
TEST(drag_resize_sheet_snaps_tray_and_shelf_stay) {
    CHECK(dragTrayWidth(350.0f) == 350.0f && dragTrayWidth(300.0f) == 300.5f && dragTrayWidth(100.0f) == 240.0f && dragTrayWidth(9999.0f) == 480.0f);
    CHECK(dragTrayWidth(std::nanf("")) == 240.0f);
    CHECK(dragFoldsTray(100.0f) && dragFoldsTray(191.0f) && !dragFoldsTray(192.0f) && !dragFoldsTray(350.0f));
    // The pointer's move follows the panel's side: the right one grows leftward, the left one rightward (swapped in the mirrored layout).
    CHECK(sideDragDelta(30.0f, true) == -30.0f && sideDragDelta(30.0f, false) == 30.0f);
    CHECK(sideDragDelta(-30.0f, true) == 30.0f && sideDragDelta(-30.0f, false) == -30.0f);
    {
        UiLayout l = standardLayout();
        l.rightTrayWidth = dragTrayWidth(357.0f);
        UiLayout back;
        std::string err;
        CHECK(fromJson(toJson(l), back, err) && back.rightTrayWidth == 357.0f && trayWidth(back.rightTrayWidth, 1600.0f) == 357.0f);
    }
    // A tray: 240 Compact, 480 Full; pulled below 80 % of Compact it folds, the middle (360) goes to the nearer.
    CHECK(snapStep(100.0f, 240.0f, 480.0f) == 0 && snapStep(-50.0f, 240.0f, 480.0f) == 0 && snapStep(191.0f, 240.0f, 480.0f) == 0);
    CHECK(snapStep(192.0f, 240.0f, 480.0f) == 1 && snapStep(359.0f, 240.0f, 480.0f) == 1);
    CHECK(snapStep(360.0f, 240.0f, 480.0f) == 2 && snapStep(9999.0f, 240.0f, 480.0f) == 2);
    CHECK(snapStep(std::nanf(""), 240.0f, 480.0f) == 0); // (garbage folds, it never invents a size)
    // A sheet: 154 Compact, Full is what the window allows.
    CHECK(snapStep(60.0f, 154.0f, 330.0f) == 0 && snapStep(200.0f, 154.0f, 330.0f) == 1 && snapStep(260.0f, 154.0f, 330.0f) == 2);
}

// A shelf or tray folding or opening eases: the regions part way are the blend of the two layouts, a region that is empty at one end
// grows from a strip on its window edge, so neighbours stay edge to edge the whole way and the ends are exactly the two layouts.
TEST(shell_blend_folds_edge_to_edge) {
    UiLayout open = standardLayout();
    open.rightTrayOpen = true;
    UiLayout shut = open;
    shut.rightTrayOpen = false;
    const float W = 1600.0f, H = 900.0f;
    const ShellGeometry a = computeShell(open, W, H, 1.0f), b = computeShell(shut, W, H, 1.0f);
    CHECK(a.rightTray.w > 0.0f && near(b.rightTray.w, 0.0f) && b.canvas.w > a.canvas.w);
    ShellGeometry g = blendShell(a, b, 0.0f, W, H);
    CHECK(near(g.canvas.w, a.canvas.w) && near(g.rightTray.w, a.rightTray.w));
    g = blendShell(a, b, 1.0f, W, H);
    CHECK(near(g.canvas.w, b.canvas.w) && near(g.rightTray.w, 0.0f));
    for (const float t : {0.1f, 0.35f, 0.5f, 0.8f}) {
        g = blendShell(a, b, t, W, H);
        CHECK(g.canvas.w > a.canvas.w && g.canvas.w < b.canvas.w); // (between the two, never past)
        CHECK(g.rightTray.w > 0.0f && g.rightTray.w < a.rightTray.w);
        CHECK(near(g.canvas.x + g.canvas.w, g.rightShelf.x)); // the view stays edge to edge with the rail while the tray goes
    }
    // Opening is the same walk backwards; a region empty at the start grows from the window edge it lies against.
    g = blendShell(b, a, 0.5f, W, H);
    CHECK(g.rightTray.w > 0.0f && g.rightTray.w < a.rightTray.w && near(g.rightTray.x + g.rightTray.w, W));
    // An upright phone's sheet: grows and shrinks along its height from the bottom edge.
    UiLayout phone = standardLayout();
    phone.leftTrayOpen = true;
    UiLayout phoneShut = phone;
    phoneShut.leftTrayOpen = false;
    const ShellGeometry pa = computeShell(phone, 820.0f, 1180.0f, 1.5f), pb = computeShell(phoneShut, 820.0f, 1180.0f, 1.5f);
    CHECK(pa.sheet);
    const ShellGeometry pm = blendShell(pb, pa, 0.5f, 820.0f, 1180.0f);
    CHECK(pm.leftTray.h > 0.0f && pm.leftTray.h < pa.leftTray.h && near(pm.leftTray.y + pm.leftTray.h, 1180.0f) && near(pm.leftTray.w, 820.0f));
    // The ease: 0 at 0, 1 at 1, never backwards, never past 1, garbage clamps.
    CHECK(near(easeOutCubic(0.0f), 0.0f) && near(easeOutCubic(1.0f), 1.0f) && easeOutCubic(0.5f) > 0.5f);
    CHECK(near(easeOutCubic(-3.0f), 0.0f) && near(easeOutCubic(9.0f), 1.0f));
    float last = 0.0f;
    for (int i = 0; i <= 20; ++i) {
        const float e = easeOutCubic(float(i) / 20.0f);
        CHECK(e >= last - 1e-6f && e <= 1.0f + 1e-6f);
        last = e;
    }
}

// The sheet's resting height is a step kept in the layout: Full (the default, not stored) or Compact; a drag in progress is not stored.
TEST(sheet_height_step_geometry_roundtrip_and_garbage) {
    const float s = 1.5f, W = 820.0f, H = 1180.0f;
    UiLayout l = standardLayout();
    l.leftTrayOpen = true;
    ShellGeometry full = computeShell(l, W, H, s);
    CHECK(full.sheet && near(full.leftTray.h, full.sheetFullH) && full.sheetCompactH < full.sheetFullH);
    l.sheetStep = 1;
    ShellGeometry compact = computeShell(l, W, H, s);
    CHECK(near(compact.leftTray.h, shell::kSheetCompactH * s) && compact.canvas.h > full.canvas.h); // (the view gets the room)
    l.sheetDragH = 200.0f; // (mid-drag: the pointer's height wins, clamped to the sheet's range)
    CHECK(near(computeShell(l, W, H, s).leftTray.h, 200.0f * s));
    l.sheetDragH = 9999.0f;
    CHECK(near(computeShell(l, W, H, s).leftTray.h, full.sheetFullH));
    l.sheetDragH = 0.0f;
    // Round trip, the default is not stored, an old file has Full, garbage has Full.
    std::string err;
    UiLayout back;
    CHECK(fromJson(toJson(l), back, err) && back.sheetStep == 1 && back.sheetDragH == 0.0f);
    UiLayout def = standardLayout();
    CHECK(!toJson(def).has("sheetStep"));
    for (const char* text : {R"({})", R"({"sheetStep": 7})", R"({"sheetStep": -1})", R"({"sheetStep": "compact"})", R"({"sheetStep": null})", R"({"sheetStep": 2})"}) {
        Json j;
        CHECK(Json::parse(text, j, err) && fromJson(j, back, err) && back.sheetStep == 2);
    }
    Json one;
    CHECK(Json::parse(R"({"sheetStep": 1})", one, err) && fromJson(one, back, err) && back.sheetStep == 1);
}

// layout, and the standard one is always a way back.
TEST(layout_from_corrupt_or_odd_json_still_lays_out) {
    const char* const files[] = {
        R"({})",
        R"({"layout": 5})",
        R"({"topShelf": [], "leftShelf": [], "rightShelf": [], "bottomShelf": []})",
        R"({"topShelf": [1, null, {"a": 1}, "no.such.item"], "leftShelf": "widget.color", "rightShelf": [[], "sep", "sep"]})",
        R"({"leftTrayWidth": -50, "rightTrayWidth": 1e9, "consoleHeight": 0, "libraryTile": 99999, "libraryRows": -3})",
        R"({"leftTray": ["palette.nope", 7], "rightTray": [], "openSubpalettes": [null, "tool.part"]})",
    };
    const float sizes[][2] = {{800, 600}, {1440, 900}, {2880, 1800}, {3840, 2160}};
    for (int shell = 0; shell <= 1; ++shell) {
        for (const char* text : files) {
            Json j;
            std::string err;
            if (!Json::parse(text, j, err)) continue; // (a file that is not JSON never gets this far)
            UiLayout layout = standardLayout(shell);
            fromJson(j, layout, err, shell);
            for (const auto& s : sizes) {
                const ShellGeometry g = computeShell(layout, s[0], s[1], 1.0f);
                CHECK(g.canvas.w > 0 && g.canvas.h > 0);
            }
            CHECK(layout.libraryTile >= kLibraryTileMin && layout.libraryTile <= kLibraryTileMax);
            UiLayout again = standardLayout(shell);
            CHECK(fromJson(toJson(layout), again, err, shell)); // what Save Layout writes reads back
        }
        // The Classic layout keeps the colour picker on a shelf (Reset Layout brings it back).
        const UiLayout std_ = standardLayout(shell);
        auto holds = [](const UiLayout& l, const char* id) {
            for (const auto* shelf : {&l.topShelf, &l.leftShelf, &l.rightShelf, &l.bottomShelf})
                if (std::find(shelf->begin(), shelf->end(), id) != shelf->end()) return true;
            return false;
        };
        if (shell == 0) CHECK(holds(std_, "widget.color"));
    }
}

// My Panel (PanelMyPanel.cpp): what was dragged in is saved with the layout; bad entries, repeats and extras are dropped.
TEST(my_panel_layout_json) {
    CHECK(!toJson(standardLayout()).has("myPanel")); // nothing stored for an empty panel
    UiLayout l = standardLayout();
    l.myPanel = {"action:view.wire", "section:tool.masking"};
    UiLayout back;
    std::string err;
    CHECK(fromJson(toJson(l), back, err));
    CHECK(back.myPanel == l.myPanel);
    Json j;
    CHECK(Json::parse(R"({"myPanel": ["action:a.b", "action:a.b", "bogus", "section:", "action:", "section:tool.part", 7]})", j, err));
    CHECK(fromJson(j, back, err));
    CHECK(back.myPanel.size() == 2 && back.myPanel[0] == "action:a.b" && back.myPanel[1] == "section:tool.part");
    Json many = Json::array();
    for (int i = 0; i < 100; ++i) many.push("action:x." + std::to_string(i));
    Json big = Json::object();
    big.set("myPanel", many);
    CHECK(fromJson(big, back, err));
    CHECK(back.myPanel.size() == kMyPanelMax);
    CHECK(myPanelEntry("section:tool.geometry").section && myPanelEntry("section:tool.geometry").id == "tool.geometry");
    CHECK(!myPanelEntry("tool.geometry").valid());
    // One control (0.14): "control:<scope>/<key>", the scope a section or a palette, the key its help title or action id.
    const MyPanelEntry c = myPanelEntry("control:tool.display/Backface culling");
    CHECK(c.valid() && c.control && !c.section && c.scope() == "tool.display" && c.key() == "Backface culling");
    const MyPanelEntry d = myPanelEntry("control:draw/Size#2");
    CHECK(d.valid() && d.control && d.scope() == "draw" && d.key() == "Size#2");
    CHECK(!myPanelEntry("control:tool.display/").valid());
    CHECK(!myPanelEntry("control:/Backface culling").valid());
    CHECK(!myPanelEntry("control:nothing").valid());
    CHECK(myPanelControlEntry("tool.display", "Backface culling") == "control:tool.display/Backface culling");
    CHECK(myPanelControlEntry("", "x").empty() && myPanelControlEntry("a", "").empty() && myPanelControlEntry("a/b", "x").empty());
    UiLayout withControl = standardLayout();
    withControl.myPanel = {"control:tool.display/Backface culling", "action:view.wire"};
    CHECK(fromJson(toJson(withControl), back, err));
    CHECK(back.myPanel == withControl.myPanel);
    // A shelf holds the same control entries (0.14, Alt+drag onto a shelf), next to actions, widgets and separators.
    UiLayout shelved = standardLayout();
    shelved.topShelf = {"tool.draw", "sep", "control:tool.display/Backface culling", "widget.draw_size"};
    shelved.leftShelf = {"control:preferences.input/Orbit around the pointer", "widget.tile.brush"};
    CHECK(fromJson(toJson(shelved), back, err));
    CHECK(back.topShelf == shelved.topShelf && back.leftShelf == shelved.leftShelf);
    CHECK(!shelfEmpty(shelved.leftShelf));
}

// My Panel's free grid (PanelMyPanel.cpp, UiLayout.h): placement is pure logic, tested here; saved panels still load.
TEST(my_panel_free_grid) {
    // A panel saved before the settings existed: stacked, no cells, medium buttons, a window, sized by what it holds.
    UiLayout old = standardLayout();
    old.myPanel = {"action:view.wire", "section:tool.masking"};
    Json oldJson = toJson(old);
    CHECK(!oldJson.has("myPanelFree") && !oldJson.has("myPanelCells") && !oldJson.has("myPanelSize") && !oldJson.has("myPanelPopup"));
    UiLayout back;
    std::string err;
    CHECK(fromJson(oldJson, back, err));
    CHECK(!back.myPanelFree && !back.myPanelPopup && back.myPanelCell == 1 && back.myPanelW == 0.0f && back.myPanelCells.empty());
    CHECK(back.myPanel == old.myPanel);
    // The settings and cells round-trip; a cell for an entry that is gone, or out of range, is dropped or clamped.
    UiLayout l = standardLayout();
    l.myPanel = {"action:a", "action:b", "section:tool.part"};
    l.myPanelFree = true;
    l.myPanelPopup = true;
    l.myPanelCell = 2;
    l.myPanelW = 340;
    l.myPanelH = 420;
    l.myPanelCells = {{"action:a", {0, 0}}, {"action:b", {3, 2}}, {"section:tool.part", {0, 5}}};
    CHECK(fromJson(toJson(l), back, err));
    CHECK(back.myPanelFree && back.myPanelPopup && back.myPanelCell == 2 && back.myPanelW == 340.0f && back.myPanelH == 420.0f);
    CHECK(back.myPanelCells.size() == 3 && back.myPanelCells["action:b"].col == 3 && back.myPanelCells["action:b"].row == 2);
    Json j;
    CHECK(Json::parse(R"({"myPanel": ["action:a"], "myPanelCells": {"action:a": [99, 999], "action:gone": [1, 1], "bad": "x"}, "myPanelCell": 9, "myPanelSize": [5, 5]})", j, err));
    CHECK(fromJson(j, back, err));
    CHECK(back.myPanelCells.size() == 1 && back.myPanelCells["action:a"].col == kMyPanelMaxCol && back.myPanelCells["action:a"].row == kMyPanelMaxRow);
    CHECK(back.myPanelCell == 2 && back.myPanelW == 0.0f); // (too small a window size is not kept)
    // Huge, negative and fractional cell numbers clamp as doubles (no int-cast overflow).
    CHECK(Json::parse(R"({"myPanel": ["action:a", "action:b", "action:c"], "myPanelCells": {"action:a": [1e300, -1e300], "action:b": [1e19, 2.9], "action:c": [-0.5, 1e10]}})", j, err));
    CHECK(fromJson(j, back, err));
    CHECK(back.myPanelCells["action:a"].col == kMyPanelMaxCol && back.myPanelCells["action:a"].row == 0);
    CHECK(back.myPanelCells["action:b"].col == kMyPanelMaxCol && back.myPanelCells["action:b"].row == 2);
    CHECK(back.myPanelCells["action:c"].col == 0 && back.myPanelCells["action:c"].row == kMyPanelMaxRow);

    // A stack becomes a grid that looks like it: buttons fill a row to the columns, a section takes a row.
    const std::vector<std::string> list = {"action:a", "action:b", "action:c", "section:tool.part", "action:d"};
    MyPanelCells cells;
    myPanelAssignCells(list, cells, 2);
    CHECK(cells["action:a"].col == 0 && cells["action:a"].row == 0 && cells["action:b"].col == 1 && cells["action:b"].row == 0);
    CHECK(cells["action:c"].col == 0 && cells["action:c"].row == 1);
    CHECK(cells["section:tool.part"].row == 2 && cells["action:d"].row == 3 && cells["action:d"].col == 0);
    CHECK(myPanelGridOrder(list, cells) == list);
    // A new button takes the first free cell (a gap), a new section the row below the last.
    cells.erase("action:b");
    std::vector<std::string> more = {"action:a", "action:c", "section:tool.part", "action:d", "action:e", "section:tool.masking"};
    myPanelAssignCells(more, cells, 2);
    CHECK(cells["action:e"].row == 0 && cells["action:e"].col == 1);
    CHECK(cells["section:tool.masking"].row == 4);

    // Drop on an empty cell: gaps stay. Drop on a button from a cell: they swap. From outside: the one there steps aside.
    MyPanelCells g = {{"action:a", {0, 0}}, {"action:b", {1, 0}}};
    std::vector<std::string> ab = {"action:a", "action:b"};
    CHECK(myPanelPlaceCell(ab, g, "action:a", 3, 2, 4));
    CHECK(g["action:a"].col == 3 && g["action:a"].row == 2 && g["action:b"].col == 1 && g["action:b"].row == 0);
    CHECK(myPanelPlaceCell(ab, g, "action:a", 1, 0, 4)); // onto b: swap (a came from (3, 2))
    CHECK(g["action:a"].col == 1 && g["action:a"].row == 0 && g["action:b"].col == 3 && g["action:b"].row == 2);
    std::vector<std::string> abc = {"action:a", "action:b", "action:c"};
    CHECK(myPanelPlaceCell(abc, g, "action:c", 1, 0, 4)); // a new one onto a: a steps right
    CHECK(g["action:c"].col == 1 && g["action:c"].row == 0 && g["action:a"].col == 2 && g["action:a"].row == 0);
    // A section dropped on a row with buttons gets a row of its own there; the rows below move down.
    std::vector<std::string> abcs = {"action:a", "action:b", "action:c", "section:tool.part"};
    CHECK(myPanelPlaceCell(abcs, g, "section:tool.part", 0, 0, 4));
    CHECK(g["section:tool.part"].row == 0 && g["action:c"].row == 1 && g["action:a"].row == 1 && g["action:b"].row == 3);
    // A button dropped on a row with a section gets a row of its own too.
    std::vector<std::string> abcsd = {"action:a", "action:b", "action:c", "section:tool.part", "action:d"};
    CHECK(myPanelPlaceCell(abcsd, g, "action:d", 2, 0, 4));
    CHECK(g["action:d"].row == 0 && g["section:tool.part"].row == 1);
    // A full row (one column) steps aside by a new row; the grid never passes its last row.
    MyPanelCells narrow = {{"action:a", {0, 0}}, {"action:b", {0, kMyPanelMaxRow}}};
    CHECK(!myPanelPlaceCell({"action:a", "action:b", "action:c"}, narrow, "action:c", 0, 0, 1)); // (no room for a new row)
    CHECK(narrow.size() == 2 && narrow["action:a"].row == 0);
    // Close gaps: the rows used count 0, 1, 2 and keep their columns; the stack follows the grid.
    MyPanelCells gaps = {{"action:a", {2, 5}}, {"action:b", {0, 9}}, {"action:c", {1, 5}}};
    myPanelCloseGaps(gaps);
    CHECK(gaps["action:a"].row == 0 && gaps["action:c"].row == 0 && gaps["action:b"].row == 1 && gaps["action:a"].col == 2);
    CHECK(myPanelGridOrder({"action:b", "action:a", "action:c"}, gaps) ==
          std::vector<std::string>({"action:c", "action:a", "action:b"}));
    CHECK(myPanelCellWidth(0) < myPanelCellWidth(1) && myPanelCellWidth(1) < myPanelCellWidth(2) && myPanelCellWidth(7) == myPanelCellWidth(1));
}

// A drag from the main window ends over My Panel's own window (Member bug, tysoares): the pointer counts where the main window
// last had it, because by the frames that finish the drag ImGui has it "left" (-FLT_MAX) and the entry was never added.
TEST(my_panel_window_drop_pointer) {
    // Main window at (100, 50); the panel's window at (900, 200), 320 x 500.
    const float none = -1.0e9f;
    // The pointer was at (850, 300) in the main window = (950, 350) on the desktop: inside the panel's window.
    CHECK(pointerOverPanelWindow(850, 300, 100, 50, 0, 0, 900, 200, 320, 500));
    // ... at (500, 300) = (600, 350): not.
    CHECK(!pointerOverPanelWindow(500, 300, 100, 50, 0, 0, 900, 200, 320, 500));
    // The main window never had it (left before the drag moved): the system's pointer decides.
    CHECK(!pointerOverPanelWindow(none, none, 100, 50, 10, 10, 900, 200, 320, 500));
    CHECK(pointerOverPanelWindow(none, none, 100, 50, 1000, 400, 900, 200, 320, 500));
    // The window's edges: left and top are in, right and bottom out.
    CHECK(pointerOverPanelWindow(800, 150, 100, 50, 0, 0, 900, 200, 320, 500));
    CHECK(!pointerOverPanelWindow(1120, 400, 100, 50, 0, 0, 900, 200, 320, 500));
    CHECK(!pointerOverPanelWindow(799, 150, 100, 50, 0, 0, 900, 200, 320, 500));
    // No window positions (Wayland: every window at 0, 0): the main window's coordinates mean nothing there.
    CHECK(!pointerOverPanelWindow(50, 50, 0, 0, 0, 0, 0, 0, 320, 500));
}

// ui.json keeps the layout in use ("layout", autosaved) and the one Save Layout kept ("layoutSaved", what Revert returns to).
TEST(ui_json_layout_and_saved_layout) {
    auto parse = [](const char* text) {
        Json j;
        std::string err;
        Json::parse(text, j, err);
        return j;
    };
    // A file from before the autosave: the one layout is both.
    const UiLayoutPair old = layoutsFromUiJson(parse(R"({"version": 1, "layout": {"leftShelf": ["view.wire"]}, "prefs": {}})"));
    CHECK(old.current.isObject() && old.saved.isObject());
    CHECK(old.current.dump() == old.saved.dump());
    // The new format: two layouts.
    const UiLayoutPair two = layoutsFromUiJson(parse(R"({"layout": {"leftShelf": ["a"]}, "layoutSaved": {"leftShelf": ["b"]}})"));
    CHECK(two.current.isObject() && two.saved.isObject());
    CHECK(two.current.dump() != two.saved.dump());
    // Autosaved before any Save Layout ("layoutSaved": null), or a file with no layout at all.
    const UiLayoutPair none = layoutsFromUiJson(parse(R"({"layout": {"leftShelf": ["a"]}, "layoutSaved": null})"));
    CHECK(none.current.isObject() && none.saved.isNull());
    const UiLayoutPair empty = layoutsFromUiJson(parse(R"({"prefs": {}})"));
    CHECK(empty.current.isNull() && empty.saved.isNull());
    // Corrupt: never a layout, never a crash.
    for (const char* text : {R"({"layout": 5, "layoutSaved": [1]})", R"([])", R"(null)", R"({"layout": "x", "layoutSaved": "y"})"}) {
        const UiLayoutPair bad = layoutsFromUiJson(parse(text));
        CHECK(bad.current.isNull());
        CHECK(bad.saved.isNull());
    }

    // The round trip through the writer: both layouts come back, the runtime-only bits of the one in use are shut.
    for (int shell = 0; shell <= 1; ++shell) {
        UiLayout inUse = standardLayout(shell), kept = standardLayout(shell);
        inUse.leftShelf.push_back("view.wire");
        inUse.consoleOpen = true;
        inUse.libraryOpen = true;
        inUse.customize = true;
        inUse.rightTrayOpen = false;
        Json ui = Json::object();
        layoutsToUiJson(ui, toAutosaveJson(inUse), toJson(kept));
        Json again;
        std::string err;
        CHECK(Json::parse(ui.dump(true), again, err));
        const UiLayoutPair back = layoutsFromUiJson(again);
        UiLayout cur, sav;
        CHECK(fromJson(back.current, cur, err, shell));
        CHECK(fromJson(back.saved, sav, err, shell));
        CHECK(!cur.consoleOpen && !cur.libraryOpen && !cur.customize);
        CHECK(!cur.rightTrayOpen);
        CHECK(cur.leftShelf == inUse.leftShelf);
        CHECK(sav.leftShelf == kept.leftShelf && sav.rightTrayOpen == kept.rightTrayOpen);
        // Never saved: "layoutSaved" is written as null, not left out (left out would read as the old format).
        Json fresh = Json::object();
        layoutsToUiJson(fresh, toAutosaveJson(inUse), Json());
        CHECK(fresh.has("layoutSaved"));
        CHECK(layoutsFromUiJson(fresh).saved.isNull());
    }
}

// A phone held upright at 300 % UI scale is 360 logical px wide: the tray there is 40 % of the window (Hameron, Pixel, 11-12:
// an open tray plus the two shelves left the 3D view nothing), one at a time. A tablet upright or at 260 % (a member,
// 0.12.14-beta.2: "I still can't open the Right Tray", 2000x1200 at 2.62 = 763 logical px) opens either tray by a tap.
TEST(shell_narrow_windows_open_one_tray_at_a_time) {
    UiLayout l = standardLayout();
    l.leftTrayOpen = true;
    l.rightTrayOpen = true;
    const float s = 3.0f;
    ShellGeometry g = computeShell(l, 2400.0f, 1080.0f, s); // 800 logical, a phone on its side
    CHECK(g.narrow && !g.sheet && g.leftTray.w > 0.0f && near(g.rightTray.w, 0.0f)); // the left one wins; the right is not asked for
    CHECK(near(g.leftTray.w, 300.0f * s)); // (the stored 300; at most 40 % of 800 = 320)
    CHECK(g.canvas.w > 0.0f && g.leftDivider.w > 0.0f);
    l.leftTrayOpen = false;
    g = computeShell(l, 2400.0f, 1080.0f, s);
    CHECK(near(g.rightTray.w, 0.0f)); // open in the layout, hidden until asked for
    l.rightTrayPeek = true;
    g = computeShell(l, 2400.0f, 1080.0f, s);
    CHECK(near(g.rightTray.w, 300.0f * s) && g.rightTray.x + g.rightTray.w <= 2400.0f);
    CHECK(g.rightDivider.w > 0.0f && g.canvas.w > 0.0f);
    // The tablet: 2000x1200 at 2.62 (763 logical px): both trays open in turn at their 300 px.
    const float ts = 2.62f;
    l.rightTrayPeek = false;
    l.leftTrayOpen = true;
    g = computeShell(l, 2000.0f, 1200.0f, ts);
    CHECK(g.narrow && near(g.leftTray.w, 300.0f * ts) && near(g.rightTray.w, 0.0f));
    l.leftTrayOpen = false;
    l.rightTrayPeek = true;
    g = computeShell(l, 2000.0f, 1200.0f, ts);
    CHECK(near(g.rightTray.w, 300.0f * ts) && near(g.leftTray.w, 0.0f));
    CHECK(g.canvas.w > 200.0f * ts);
    // Upright (1200x2000 at 2.62: 458 logical px): a sheet along the bottom (the next test).
    g = computeShell(l, 1200.0f, 2000.0f, ts);
    CHECK(g.sheet && near(g.rightTray.w, 1200.0f) && g.canvas.w > 100.0f * ts);
    // A wide window is as it was: both open, no peek needed.
    l.rightTrayPeek = false;
    l.leftTrayOpen = true;
    g = computeShell(l, 2560.0f, 1600.0f, 1.5f);
    CHECK(!g.narrow && g.leftTray.w > 0.0f && g.rightTray.w > 0.0f);
}

// A narrow window taller than wide (a phone, an iPad or a tablet held upright; per shape, not per device) shows an open tray as a
// sheet along the bottom, full width, over the bottom shelf, with its handle strip above it and the 3D view keeping at least
// 55 % of the window's height; the other tray's tab stays on its edge. Turned sideways it is a column again.
TEST(shell_upright_trays_are_bottom_sheets) {
    UiLayout l = standardLayout();
    l.leftTrayOpen = true;
    // An 11 inch iPad upright (820x1180 points at the touch scale 1.5: 547 logical px wide).
    const float s = 1.5f, W = 820.0f, H = 1180.0f;
    ShellGeometry g = computeShell(l, W, H, s);
    CHECK(g.narrow && g.sheet);
    CHECK(near(g.leftTray.x, 0.0f) && near(g.leftTray.w, W) && near(g.leftTray.y + g.leftTray.h, H)); // along the bottom, full width
    CHECK(g.leftTray.h >= 150.0f * s);
    // A phone shape upright (390x844 points at the touch scale 1.5; 1080x2400 px at 300 %): a sheet too, over 55 % for the view.
    g = computeShell(l, 390.0f, 844.0f, 1.5f);
    CHECK(g.sheet && g.leftTray.h >= 110.0f * 1.5f && g.canvas.h >= 0.55f * 844.0f - 0.01f);
    g = computeShell(l, 1080.0f, 2400.0f, 3.0f);
    CHECK(g.sheet && g.canvas.h >= 0.55f * 2400.0f - 0.01f);
    g = computeShell(l, W, H, s);
    CHECK(near(g.leftDivider.y + g.leftDivider.h, g.leftTray.y) && near(g.leftDivider.w, W)); // its handle strip is just above it
    CHECK(near(g.rightTray.w, 0.0f) && g.rightDivider.w > 0.0f && near(g.rightDivider.x + g.rightDivider.w, W)); // the other's tab: its edge
    CHECK(g.rightDivider.y + g.rightDivider.h <= g.leftDivider.y + 0.01f); // (above the sheet's handle)
    CHECK(near(g.bottomShelf.h, 0.0f)); // (the sheet is over the brush row)
    CHECK(g.canvas.h >= 0.55f * H - 0.01f); // the 3D view keeps its share
    CHECK(g.canvas.y + g.canvas.h <= g.leftDivider.y + 0.01f && g.canvas.w > 0.7f * W); // (above the handle, nearly the whole width)
    CHECK(g.leftShelf.y + g.leftShelf.h <= g.leftDivider.y + 0.01f && g.rightShelf.y + g.rightShelf.h <= g.leftDivider.y + 0.01f);
    // The right tray, asked for: the same sheet, the left one's tab on the left edge.
    l.leftTrayOpen = false;
    l.rightTrayPeek = true;
    g = computeShell(l, W, H, s);
    CHECK(g.sheet && near(g.rightTray.w, W) && near(g.leftTray.w, 0.0f) && near(g.rightDivider.w, W));
    CHECK(near(g.leftDivider.x, 0.0f) && g.leftDivider.w > 0.0f && g.leftDivider.w < 0.1f * W);
    // Closed: the layout as before (columns' handles on the edges, the brush row back).
    l.rightTrayPeek = false;
    g = computeShell(l, W, H, s);
    CHECK(!g.sheet && g.bottomShelf.h > 0.0f && g.leftDivider.w > 0.0f && g.leftDivider.w < 0.1f * W);
    // Turned sideways (1180x820: 787 x 547 logical, still narrow): a column again, 40 % of the width at most.
    l.leftTrayOpen = true;
    g = computeShell(l, H, W, s);
    CHECK(g.narrow && !g.sheet && g.leftTray.w > 0.0f && g.leftTray.w <= 0.4f * H + 0.01f && g.leftTray.h > 0.5f * W);
    // The 13 inch (1032x1376 points) and a phone (1080x2400 px at 3): sheets too, the same share.
    g = computeShell(l, 1032.0f, 1376.0f, s);
    CHECK(g.sheet && g.canvas.h >= 0.55f * 1376.0f - 0.01f);
    g = computeShell(l, 1080.0f, 2400.0f, 3.0f);
    CHECK(g.sheet && g.canvas.h >= 0.55f * 2400.0f - 0.01f);
    // A wide window never: a desktop 1000 x 1100 (square-ish: under the 15 % taller) and a window past 1280 logical px.
    g = computeShell(l, 1000.0f, 1100.0f, 1.0f);
    CHECK(!g.sheet);
    g = computeShell(l, 1400.0f, 2000.0f, 1.0f);
    CHECK(!g.narrow && !g.sheet);
    // Too short a window for 110 px of sheet and the share: columns (a 300 x 400 px sliver).
    g = computeShell(l, 300.0f, 360.0f, 1.0f);
    CHECK(!g.sheet);
    // Tiled look (gaps) and the Classic metrics: the share holds after the gaps inset the canvas.
    g = computeShell(l, W, H, s, 0.0f, sculptForgeMetrics(6.0f));
    CHECK(g.sheet && g.canvas.h >= 0.55f * H - 0.01f && g.leftTray.w > 0.0f);
    CHECK(g.rightDivider.w > 0.0f && g.rightDivider.h > 0.0f); // (the other tab is still there to tap)
    // Left-handed: the sheet is the same, the tab swaps to the other edge.
    l.leftHanded = true;
    g = computeShell(l, W, H, s);
    CHECK(g.sheet && near(g.leftTray.w, W) && near(g.rightDivider.x, 0.0f));
}

// The system's bottom band (the iPad's home indicator) stays clear: nothing of the shell lies in it, in every shape.
TEST(shell_keeps_the_home_indicator_band_clear) {
    UiLayout l = standardLayout();
    ShellMetrics m;
    m.bottomInset = 30.0f;
    for (const bool upright : {true, false}) {
        const float W = upright ? 820.0f : 1180.0f, H = upright ? 1180.0f : 820.0f;
        for (const bool tray : {false, true}) {
            l.leftTrayOpen = tray;
            const ShellGeometry g = computeShell(l, W, H, 1.5f, 0.0f, m);
            CHECK(g.bottomShelf.y + g.bottomShelf.h <= H - 30.0f + 0.01f || g.bottomShelf.h == 0.0f);
            CHECK(g.canvas.y + g.canvas.h <= H - 30.0f + 0.01f);
            CHECK(g.leftTray.w == 0.0f || g.leftTray.y + g.leftTray.h <= H - 30.0f + 0.01f);
            CHECK(!g.sheet || g.canvas.h >= 0.55f * H - 30.0f - 0.01f); // (the share counts the band as the window's)
        }
    }
    // None given: as before.
    const ShellGeometry plain = computeShell(l, 1180.0f, 820.0f, 1.5f);
    CHECK(near(plain.bottomShelf.y + plain.bottomShelf.h, 820.0f));
}

// A shelf slot's brush id (custom brush slots find their brush by it) survives the layout file; hand-edited junk is dropped.
TEST(shell_layout_keeps_brush_slot_ids) {
    UiLayout l = standardLayout();
    l.bottomShelf.push_back("brush.recipe.Finish - Classic");
    l.brushIds["Finish - Classic"] = "00ff00ff00ff00ff";
    UiLayout back;
    std::string err;
    CHECK(fromJson(toJson(l), back, err));
    CHECK(back.brushIds.size() == 1 && back.brushIds["Finish - Classic"] == "00ff00ff00ff00ff");
    CHECK(std::find(back.bottomShelf.begin(), back.bottomShelf.end(), "brush.recipe.Finish - Classic") != back.bottomShelf.end());
    Json j = toJson(l);
    Json ids = Json::object();
    ids.set("A", 5.0);
    ids.set("B", std::string());
    ids.set("C", std::string(200, 'x'));
    j.set("brushIds", ids);
    CHECK(fromJson(j, back, err) && back.brushIds.empty());
    CHECK(toJson(standardLayout()).has("brushIds") == false);
}

// Brush tiles stay finger-sized and compact (owner 12-09, "the brush icons are too big"): a picker tile is 56 logical px, 48 on a
// 360 px phone where six columns of 56 do not fit; six columns of it, with the picker's padding, fit a 360 px phone, and
// the shelf's smallest tile is still a finger's width.
TEST(shell_picker_tiles_are_compact_on_every_screen) {
    CHECK(near(shell::pickerTile(360.0f), 48.0f));
    CHECK(near(shell::pickerTile(1112.0f), 56.0f)); // an upright tablet has the room: no smaller than a desktop's
    CHECK(near(shell::pickerTile(1280.0f), 56.0f));
    CHECK(near(shell::pickerTile(1920.0f), 56.0f));
    for (const float W : {360.0f, 390.0f, 412.0f, 820.0f, 1112.0f, 1920.0f}) {
        const float tile = shell::pickerTile(W);
        CHECK(tile >= 44.0f && tile <= 56.0f);
        CHECK(6.0f * (tile + 6.0f) + shell::kPickerOverhead <= W); // the picker's six columns (Pickers.cpp gridW) fit the window
    }
    for (int tiles = 0; tiles <= 2; ++tiles) CHECK(shell::bottomShelfSize(tiles).tileMinW >= 44.0f);
}

// A touch layout starts with the right tray folded (App::applyTouchLayoutDefaults) and its divider is a finger-sized handle: the
// model keeps most of an iPad's landscape screen (59.8 % with the tray open), the handle is one tap wide, and the layout file keeps
// whichever state the person chose.
TEST(shell_touch_layout_folded_tray_gives_the_model_the_room) {
    ShellMetrics m;
    m.rightDividerW = shell::kTouchDividerW;
    UiLayout l = standardLayout();
    l.rightTrayOpen = false;
    const float W = 2388, H = 1668, s = 1.5f; // an iPad 11" held landscape: 1592 x 1112 logical px
    const ShellGeometry g = computeShell(l, W, H, s, 0.0f, m);
    CHECK(!g.narrow && near(g.rightTray.w, 0));
    CHECK(near(g.rightDivider.w, shell::kTouchDividerW * s)); // the handle
    CHECK(g.rightDivider.w >= 40.0f);                          // a finger's width in px
    CHECK(g.canvas.w * g.canvas.h >= 0.72f * W * H);
    l.rightTrayOpen = true; // opened by its handle: the tray comes back, nothing is cut
    const ShellGeometry open = computeShell(l, W, H, s, 0.0f, m);
    CHECK(open.rightTray.w > 0.0f && open.canvas.x + open.canvas.w <= open.rightDivider.x + 0.01f);
    UiLayout back;
    std::string err;
    l.rightTrayOpen = false;
    CHECK(fromJson(toJson(l), back, err) && !back.rightTrayOpen);
    // A phone (360 px wide: narrow) loses no width to a handle: its edge line lies over the canvas edge (computeEdges).
    const ShellGeometry phone = computeShell(l, 1080, 2400, 3.0f);
    CHECK(phone.narrow && near(phone.rightDivider.w, shell::kDividerW * 3.0f)); // (the ordinary divider: the handle adds no width)
}

// An upright iPad's bottom sheet (owner 12-09: "super huge buttons"): covers at most 40 % of the screen (an iPad's: kSheetMaxH), and its palettes sit in a
// block no wider than kSheetContentMaxW (the tray window's padding; Shell.cpp drawTray).
TEST(shell_upright_sheet_is_short_and_its_content_is_a_block) {
    UiLayout l = standardLayout();
    l.rightTrayOpen = true;
    l.rightTrayPeek = true;
    ShellMetrics m;
    const ShellGeometry g = computeShell(l, 1668, 2388, 1.5f, 0.0f, m); // an iPad 11" held upright
    CHECK(g.sheet);
    CHECK(g.rightTray.h <= 0.4f * 2388.0f + 0.01f);
    CHECK(g.canvas.h >= 0.55f * 2388.0f - 0.01f);
    const float wide = g.rightTray.w - shell::kSheetContentMaxW * 1.5f; // what the block leaves free, split in two as padding
    CHECK(wide > 0.0f && wide * 0.5f >= 6.0f * 1.5f);
}

// A narrow touch window (a phone, an upright tablet): the side shelves lie over the 3D view, which keeps its whole width when one opens.
TEST(shell_side_shelves_overlay_the_canvas_on_a_narrow_touch_window) {
    UiLayout l = standardLayout();
    ShellMetrics m;
    m.overlaySides = true;
    const ShellGeometry open = computeShell(l, 1080, 2400, 3.0f, 0.0f, m);
    CHECK(open.narrow && open.overlaySides && open.leftShelf.w > 0.0f && open.rightShelf.w > 0.0f);
    l.shelvesHidden = 2 | 4;
    const ShellGeometry folded = computeShell(l, 1080, 2400, 3.0f, 0.0f, m);
    CHECK(near(open.canvas.w, folded.canvas.w) && near(open.canvas.x, folded.canvas.x)); // (no jump when a shelf opens)
    CHECK(open.canvas.x < open.leftShelf.x + open.leftShelf.w); // the shelf is over the canvas
    m.overlaySides = false;
    const ShellGeometry docked = computeShell(standardLayout(), 1080, 2400, 3.0f, 0.0f, m);
    CHECK(docked.canvas.w < open.canvas.w); // (a desktop: docked, the canvas gives the width up)
    ShellMetrics wide;
    wide.overlaySides = true;
    CHECK(!computeShell(standardLayout(), 2360, 1640, 1.0f, 0.0f, wide).overlaySides); // (a wide window docks its shelves)
}

// Menu size (a UiPrefs key, ui.json): sanitizeMenuSize is what the file read gives (Config.cpp), the default (0, not written) for a missing, NaN,
// negative or huge value; the multiplier keeps the UI scale in its range.
TEST(prefs_menu_size_old_file_and_garbage) {
    CHECK(sanitizeMenuSize(0.0) == 0 && sanitizeMenuSize(100.0) == 0); // (an old file, and the default itself)
    CHECK(sanitizeMenuSize(85.0) == 85 && sanitizeMenuSize(70.0) == 70 && sanitizeMenuSize(130.0) == 130);
    for (const double bad : {-5.0, 69.0, 131.0, 1e9, -1e9, std::nan(""), HUGE_VAL, -HUGE_VAL}) CHECK(sanitizeMenuSize(bad) == 0);
    CHECK(near(menuSizedScale(3.0f, 100), 3.0f) && near(menuSizedScale(3.0f, 85), 2.55f) && near(menuSizedScale(3.0f, 110), 3.3f));
    CHECK(menuSizedScale(0.7f, 70) >= kMinUiScale && menuSizedScale(3.0f, 130) <= kMaxMenuScale + 0.001f);
}

// The one-time bubble's flag is a layout key: written only when set, an old file has it unset, garbage is unset.
TEST(layout_handle_hint_seen_round_trip_old_file_and_garbage) {
    UiLayout l = standardLayout();
    CHECK(!l.handleHintSeen);
    CHECK(toJson(l).dump().find("handleHintSeen") == std::string::npos);
    l.handleHintSeen = true;
    UiLayout back;
    std::string err;
    CHECK(fromJson(toJson(l), back, err) && back.handleHintSeen);
    UiLayout old;
    CHECK(fromJson(toJson(standardLayout()), old, err) && !old.handleHintSeen);
    Json j = toJson(standardLayout());
    j.set("handleHintSeen", "maybe");
    UiLayout g;
    CHECK(fromJson(j, g, err) && !g.handleHintSeen);
}

// The edges (owner 12-11, the edge language): every panel's line on its own edge toward the model; a shelf and the tray (or the Library)
// on one edge share it, split in two: the shelf's half first (upper; left on top/bottom, right when left-handed), the drawer's second;
// both solid (owner 12-11: "just make them all solid"), apart by a visible gap so they read as two.
namespace {
EdgeMetrics deskEdges(float W, float H, float s = 1.0f) {
    EdgeMetrics em;
    em.restW = shell::kEdgeRestW * s;
    em.hitAcross = shell::kEdgeMouseHit * s;
    em.windowW = W, em.windowH = H;
    return em;
}
bool overlaps(const CanvasRect& a, const CanvasRect& b) {
    return a.w > 0.0f && a.h > 0.0f && b.w > 0.0f && b.h > 0.0f && a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}
UiLayout withTrays() {
    UiLayout l = standardLayout();
    if (l.leftTray.empty()) l.leftTray = {"tool"};
    if (l.rightTray.empty()) l.rightTray = {"tool"};
    return l;
}
} // namespace

// artist-qa 12-11: on a phone the open Library strip covered the tops of the open side shelf and the rail. Upright, the shelves start below
// the strip (end above it when the Library is at the bottom); held sideways there is no room for a shelf under it, so both side shelves fold
// while it is open (their edge lines stay, off the strip) and come back when it closes. A window that docks its shelves is unchanged.
TEST(shell_overlaid_side_shelves_clear_the_open_library_strip) {
    struct Win { float w, h, s; bool folds; };
    for (const Win& w : {Win{1080, 2400, 3.0f, false}, Win{2400, 1080, 3.0f, true}})
        for (const bool bottom : {false, true})
            for (const bool lefty : {false, true}) {
                UiLayout l = standardLayout();
                l.leftHanded = lefty;
                l.libraryBottom = bottom;
                ShellMetrics m;
                m.overlaySides = true;
                const ShellGeometry none = computeShell(l, w.w, w.h, w.s, 0.0f, m);
                CHECK(!none.libraryFolded && none.leftShelf.w > 0.0f && none.rightShelf.w > 0.0f);
                m.libraryH = 126.0f * w.s; // (one row of 64 px tiles)
                ShellGeometry g = computeShell(l, w.w, w.h, w.s, 0.0f, m);
                CHECK(g.overlaySides && g.libraryFolded == w.folds);
                CHECK(near(g.canvas.y, none.canvas.y) && near(g.canvas.h, none.canvas.h)); // (the 3D view itself does not move)
                const CanvasRect strip{g.canvas.x, bottom ? g.canvas.y + g.canvas.h - m.libraryH : g.canvas.y, g.canvas.w, m.libraryH};
                if (w.folds) {
                    CHECK(g.leftShelf.w == 0.0f && g.rightShelf.w == 0.0f);
                    EdgeMetrics em = deskEdges(w.w, w.h, w.s);
                    em.libraryH = m.libraryH;
                    computeEdges(g, l, em);
                    for (const int id : {kEdgeLeftShelf, kEdgeRightShelf}) { // (a line each: the way back, closed, off the strip)
                        CHECK(g.edge[id].present && !g.edge[id].open);
                        CHECK(!overlaps(g.edge[id].line, strip) && !overlaps(g.edge[id].hit, strip));
                    }
                } else {
                    CHECK(g.leftShelf.w > 0.0f && g.rightShelf.w > 0.0f);
                    for (const CanvasRect* r : {&g.leftShelf, &g.rightShelf}) {
                        CHECK(!overlaps(*r, strip) && r->h > 0.0f);
                        if (bottom) CHECK(r->y + r->h <= strip.y + 0.01f);
                        else CHECK(r->y >= strip.y + strip.h - 0.01f);
                    }
                }
                m.libraryH = 0.0f; // closed: what was open is back
                const ShellGeometry back = computeShell(l, w.w, w.h, w.s, 0.0f, m);
                CHECK(!back.libraryFolded && near(back.leftShelf.y, none.leftShelf.y) && back.leftShelf.w > 0.0f && back.rightShelf.w > 0.0f);
                l.shelvesHidden = 2 | 4; // folded by the person: nothing for the Library to fold
                m.libraryH = 126.0f * w.s;
                CHECK(!computeShell(l, w.w, w.h, w.s, 0.0f, m).libraryFolded);
            }
    UiLayout d = standardLayout();
    ShellMetrics docked; // a desktop docks the shelves beside the view: the Library strip is over the view only
    docked.libraryH = 200.0f;
    CHECK(near(computeShell(d, 1920, 1080, 1.0f, 0.0f, docked).leftShelf.y, computeShell(d, 1920, 1080, 1.0f).leftShelf.y));
}

TEST(edges_all_open_and_all_folded) {
    for (const bool lefty : {false, true}) {
        UiLayout l = withTrays();
        l.leftHanded = lefty;
        l.leftTrayOpen = l.rightTrayOpen = true;
        ShellGeometry g = computeShell(l, 1920, 1080, 1.0f);
        computeEdges(g, l, deskEdges(1920, 1080));
        for (int id = 0; id < kEdgeCount; ++id) {
            CHECK(g.edge[id].present);
            CHECK(g.edge[id].open == (id != kEdgeLibrary)); // (the Library starts closed)
        }
        // Side edges: the shelf's half is the upper one, the tray's the lower, the gap between; on the shelf's inner edge.
        for (const auto& [shelf, tray] : {std::pair{kEdgeLeftShelf, kEdgeLeftTray}, std::pair{kEdgeRightShelf, kEdgeRightTray}}) {
            const EdgeSlot &a = g.edge[shelf], &b = g.edge[tray];
            CHECK(a.side == b.side && a.side < 2);
            CHECK(a.line.y + a.line.h + shell::kEdgeHalfGap - 0.01f <= b.line.y); // (room: the full gap)
            CHECK(near(a.line.h, b.line.h));
            CHECK(near(a.line.x, b.line.x) && near(a.line.w, shell::kEdgeRestW));
            CHECK(!overlaps(a.hit, b.hit));
        }
        CHECK(g.edge[kEdgeLeftShelf].side == (lefty ? 1 : 0));
        const CanvasRect& rail = g.rightShelf; // the rail's inner edge carries its line (and the Tool tray's)
        const float inner = lefty ? rail.x + rail.w : rail.x;
        CHECK(near(lefty ? g.edge[kEdgeRightShelf].line.x : g.edge[kEdgeRightShelf].line.x + g.edge[kEdgeRightShelf].line.w, inner));
        // Top: the top shelf's half leads (left; right when left-handed), the Library's follows.
        const EdgeSlot &top = g.edge[kEdgeTopShelf], &lib = g.edge[kEdgeLibrary];
        CHECK(top.side == 2 && lib.side == 2 && near(top.line.y, g.canvas.y));
        CHECK(lefty ? top.line.x > lib.line.x : top.line.x < lib.line.x);
        // Every zone on screen, none overlapping another, every line at least kEdgeMinHalf long.
        for (int i = 0; i < kEdgeCount; ++i) {
            const EdgeSlot& e = g.edge[i];
            CHECK(std::max(e.line.w, e.line.h) >= shell::kEdgeMinHalf - 0.01f);
            CHECK(e.hit.x >= -0.01f && e.hit.y >= -0.01f && e.hit.x + e.hit.w <= 1920.01f && e.hit.y + e.hit.h <= 1080.01f);
            for (int j = i + 1; j < kEdgeCount; ++j) CHECK(!overlaps(g.edge[i].hit, g.edge[j].hit));
        }
        // All folded: the same edges, now on the canvas edges, closed; the model gets the window.
        l.shelvesHidden = 15;
        l.leftTrayOpen = l.rightTrayOpen = false;
        const ShellGeometry open = g;
        g = computeShell(l, 1920, 1080, 1.0f);
        computeEdges(g, l, deskEdges(1920, 1080));
        CHECK(g.canvas.w > open.canvas.w && g.canvas.h > open.canvas.h);
        for (int id = 0; id < kEdgeCount; ++id) CHECK(g.edge[id].present && !g.edge[id].open);
        CHECK(near(g.edge[kEdgeLeftShelf].line.x, lefty ? g.canvas.x + g.canvas.w - shell::kEdgeRestW : g.canvas.x));
        CHECK(near(g.edge[kEdgeBottomShelf].line.y + g.edge[kEdgeBottomShelf].line.h, g.canvas.y + g.canvas.h));
        for (int id = 0; id < kEdgeCount; ++id) CHECK(g.canvas.contains(g.edge[id].hit.x + 1.0f, g.edge[id].hit.y + 1.0f)); // (zones lie on the model)
    }
}

TEST(edges_fixed_halves_and_absent_panels) {
    UiLayout l = withTrays();
    l.leftTray.clear(); // no palettes in the left tray: its half is not drawn, and the shelf, alone on its edge, takes all of it (ebarranco 12-12)
    ShellGeometry g = computeShell(l, 1600, 960, 1.0f);
    computeEdges(g, l, deskEdges(1600, 960));
    CHECK(!g.edge[kEdgeLeftTray].present && g.edge[kEdgeLeftShelf].present);
    const EdgeSlot &rs = g.edge[kEdgeRightShelf], &rt = g.edge[kEdgeRightTray];
    CHECK(near(g.edge[kEdgeLeftShelf].line.h, rt.line.y + rt.line.h - rs.line.y)); // (both halves and the gap between)
    l.customize = true; // Customize Shelves and Tab's hide-all: no lines
    computeEdges(g, l, deskEdges(1600, 960));
    for (const EdgeSlot& e : g.edge) CHECK(!e.present);
    l.customize = false;
    l.shelvesVisible = false;
    g = computeShell(l, 1600, 960, 1.0f);
    computeEdges(g, l, deskEdges(1600, 960));
    for (const EdgeSlot& e : g.edge) CHECK(!e.present);
}

TEST(edges_library_open_at_the_top_and_bottom) {
    for (const bool bottom : {false, true}) {
        UiLayout l = withTrays();
        l.libraryBottom = bottom;
        ShellGeometry g = computeShell(l, 1920, 1080, 1.0f);
        EdgeMetrics em = deskEdges(1920, 1080);
        em.libraryH = libraryStripHeight(2, 64);
        computeEdges(g, l, em);
        const EdgeSlot& lib = g.edge[kEdgeLibrary];
        CHECK(lib.present && lib.open && lib.side == (bottom ? 3 : 2));
        CHECK(lib.line.w > 0.3f * g.canvas.w); // (its half of the strip's own edge)
        const float edgeY = bottom ? g.canvas.y + g.canvas.h - em.libraryH : g.canvas.y + em.libraryH;
        CHECK(lib.hit.y < edgeY && lib.hit.y + lib.hit.h > edgeY);
        const EdgeSlot& shelf = g.edge[bottom ? kEdgeBottomShelf : kEdgeTopShelf]; // (the shelf shares the open Library's edge: never on its tab row)
        CHECK(shelf.present && near(shelf.hit.y, lib.hit.y) && near(shelf.hit.h, lib.hit.h));
        CHECK(shelf.line.x < lib.line.x);
        CHECK(!overlaps(shelf.hit, lib.hit));
        for (const int side : {kEdgeLeftShelf, kEdgeRightTray}) CHECK(!overlaps(g.edge[side].hit, lib.hit)); // (side lines start past the strip)
    }
}

// Touch (owner 12-11: "take into account touch on pads and phones"): the same lines, a finger's zone (44 pt on an iPad, 48 dp on
// Android), clear of the system's safe area and Back-swipe margins and of the History buttons; a phone's halves never collide.
TEST(edges_touch_zones_and_system_margins) {
    CHECK(edgeFingerHit(1.5f, 1.0f, 0.0f) >= 44.0f);          // iPad: window px are points
    CHECK(edgeFingerHit(4.125f, 0.0f, 2.75f) >= 48.0f * 2.75f); // a 20:9 phone at density 2.75
    CHECK(edgeFingerHit(2.0f, 0.0f, 1.6f) >= 48.0f * 1.6f);     // a 12-inch tablet
    struct Win { float w, h, s, dp; };
    const Win wins[] = {{1080, 2400, 4.125f, 2.75f}, {2400, 1080, 4.125f, 2.75f}, {1920, 1200, 2.25f, 1.5f}, {1200, 1920, 2.25f, 1.5f},
                        {2752, 2064, 1.5f, 0.0f}, {2064, 2752, 1.5f, 0.0f}, {2388, 1668, 1.5f, 0.0f}};
    for (const Win& w : wins)
        for (const bool lefty : {false, true})
            for (const int hidden : {0, 6, 15}) {
                UiLayout l = withTrays();
                l.leftHanded = lefty;
                l.shelvesHidden = hidden;
                l.rightTrayOpen = false;
                ShellMetrics m;
                m.overlaySides = true;
                const ShellGeometry base = computeShell(l, w.w, w.h, w.s, 0.0f, m);
                ShellGeometry g = base;
                EdgeMetrics em;
                em.restW = shell::kEdgeTouchRestW * w.s;
                em.hitAcross = w.dp > 0.0f ? edgeFingerHit(w.s, 0.0f, w.dp) : edgeFingerHit(w.s, 1.0f, 0.0f);
                em.windowW = w.w, em.windowH = w.h;
                em.insetL = em.insetR = 24.0f * std::max(w.dp, 1.0f); // (gesture navigation's Back margins)
                const float gr = 47.0f * w.s * 0.5f; // the corner gizmo in the model's top-left corner (owner 12-11: nothing stacked on it)
                em.avoid[0] = {lefty ? g.canvas.x + g.canvas.w - 4.0f * w.s - 2.0f * gr : g.canvas.x + 4.0f * w.s, g.canvas.y + 40.0f * w.s, 2.0f * gr, 2.0f * gr + 20.0f * w.s}; // (mirrored when left-handed)
                computeEdges(g, l, em);
                const CanvasRect history{g.canvas.x + (lefty ? 0.0f : g.canvas.w - shell::kEdgeHistoryW * w.s), g.canvas.y, shell::kEdgeHistoryW * w.s,
                                         shell::kHistoryReserve * w.s};
                for (int i = 0; i < kEdgeCount; ++i) {
                    const EdgeSlot& e = g.edge[i];
                    if (!e.present) continue;
                    CHECK((e.side < 2 ? e.hit.w : e.hit.h) >= 44.0f - 0.01f);
                    CHECK(e.hit.x >= em.insetL - 0.01f && e.hit.x + e.hit.w <= w.w - em.insetR + 0.01f); // (never in the Back-swipe margin)
                    CHECK(e.line.x >= em.insetL - 0.01f && e.line.x + e.line.w <= w.w - em.insetR + 0.01f);
                    CHECK(e.hit.y >= -0.01f && e.hit.y + e.hit.h <= w.h + 0.01f);
                    if (std::max(e.line.w, e.line.h) > shell::kEdgeMinHalf * w.s + 1.0f) { // (grown to the minimum, a line may reach over a reserve)
                        CHECK(!overlaps(e.hit, history));
                        CHECK(!overlaps(e.hit, em.avoid[0]));
                    }
                    for (int j = i + 1; j < kEdgeCount; ++j) CHECK(!overlaps(e.hit, g.edge[j].hit));
                    for (int j = i + 1; j < kEdgeCount; ++j) { // (two solid halves on one edge: never closer than the gap's floor)
                        const EdgeSlot& f = g.edge[j];
                        if (!f.present || f.side != e.side) continue;
                        const bool v = e.side < 2;
                        const float a0 = v ? e.line.y : e.line.x, a1 = a0 + (v ? e.line.h : e.line.w), b0 = v ? f.line.y : f.line.x, b1 = b0 + (v ? f.line.h : f.line.w);
                        CHECK(std::max(a0, b0) - std::min(a1, b1) >= shell::edgeHalfGapMin(w.s) - 0.01f);
                    }
                }
                for (const auto& [id, has] : {std::pair{kEdgeLeftShelf, !shelfEmpty(l.leftShelf)}, std::pair{kEdgeRightShelf, !shelfEmpty(l.rightShelf)},
                                              std::pair{kEdgeTopShelf, !shelfEmpty(l.topShelf)}, std::pair{kEdgeRightTray, !l.rightTray.empty() && !g.sheet}}) {
                    CHECK(g.edge[id].present || !has); // (every panel has its way back, always)
                    if (g.edge[id].present) CHECK(std::max(g.edge[id].line.w, g.edge[id].line.h) >= shell::kEdgeMinHalf * w.s - 0.5f);
                }
            }
}

// A panel alone on its edge takes the whole edge (ebarranco 12-12: the brushes shelf's lone half looked broken), and the History strip
// along the top or the bottom leaves the lines on their edges: a press zone goes around the Timeline tab or stops short of the strip,
// never over either, and no line floats over the model. Every shared / lone edge x History none, tab or strip at the top or bottom x
// left-handed x 7 windows (desktop, phones, tablets, iPads) x fold states.
TEST(edges_lone_half_and_history_strip) {
    struct Win { float w, h, s, dp; bool touch; };
    const Win wins[] = {{1920, 1080, 1.0f, 0.0f, false}, {1280, 720, 0.8f, 0.0f, false}, {1080, 2400, 4.125f, 2.75f, true},
                        {2400, 1080, 4.125f, 2.75f, true}, {1920, 1200, 2.25f, 1.5f, true}, {2752, 2064, 1.5f, 0.0f, true},
                        {2064, 2752, 1.5f, 0.0f, true}};
    enum Band { kNone, kTabTop, kTabBottom, kStripTop, kStripBottom };
    for (const Win& w : wins)
        for (const bool lefty : {false, true})
            for (const int hidden : {0, 15})
                for (const int partners : {0, 1, 2}) // 0: every tray, the Library at the top; 1: no left tray, the Library at the bottom; 2: no trays
                    for (const int band : {kNone, kTabTop, kTabBottom, kStripTop, kStripBottom}) {
                        UiLayout l = withTrays();
                        l.leftHanded = lefty;
                        l.shelvesHidden = hidden;
                        l.rightTrayOpen = false;
                        if (partners >= 1) l.leftTray.clear(), l.libraryBottom = true;
                        if (partners >= 2) l.rightTray.clear();
                        ShellMetrics m;
                        m.overlaySides = w.touch;
                        ShellGeometry g = computeShell(l, w.w, w.h, w.s, 0.0f, m);
                        const CanvasRect c = g.canvas;
                        EdgeMetrics em;
                        em.restW = (w.touch ? shell::kEdgeTouchRestW : shell::kEdgeRestW) * w.s;
                        em.hitAcross = !w.touch ? shell::kEdgeMouseHit * w.s : w.dp > 0.0f ? edgeFingerHit(w.s, 0.0f, w.dp) : edgeFingerHit(w.s, 1.0f, 0.0f);
                        em.windowW = w.w, em.windowH = w.h;
                        CanvasRect strip{};
                        const bool tab = band == kTabTop || band == kTabBottom, atTop = band == kTabTop || band == kStripTop;
                        if (band != kNone) { // (as drawTimelineUi places them: the tab centred, the strip 10 in; both edgeClearance off the edge)
                            const float h = (tab ? 24.0f : 32.0f) * w.s, off = std::max(tab ? 0.0f : 6.0f * w.s, shell::edgeClearance(w.s, w.touch));
                            float cx0 = c.x, cx1 = c.x + c.w; // (clear of an overlaid open shelf or tray, as clearOfOverlaidShelves)
                            for (const CanvasRect* r : {&g.leftShelf, &g.rightShelf, &g.leftTray, &g.rightTray})
                                if (r->w > 0.0f && r->h > 0.0f && r->x < cx1 && r->x + r->w > cx0) {
                                    if (r->x + 0.5f * r->w < c.x + 0.5f * c.w) cx0 = std::max(cx0, r->x + r->w);
                                    else cx1 = std::min(cx1, r->x);
                                }
                            strip.w = tab ? 130.0f * w.s : cx1 - cx0 - 20.0f * w.s, strip.h = h;
                            strip.x = tab ? 0.5f * (cx0 + cx1 - strip.w) : cx0 + 10.0f * w.s;
                            strip.y = atTop ? c.y + off : c.y + c.h - off - h;
                            (atTop ? em.topBand0 : em.bottomBand0) = strip.y, (atTop ? em.topBand1 : em.bottomBand1) = strip.y + h;
                            em.bandX0 = strip.x, em.bandX1 = strip.x + strip.w;
                        }
                        computeEdges(g, l, em);
                        const float yTop = c.y, yBottom = c.y + c.h;
                        for (int i = 0; i < kEdgeCount; ++i) {
                            const EdgeSlot& e = g.edge[i];
                            if (!e.present) continue;
                            if (band != kNone) CHECK(!overlaps(e.hit, strip)); // (the strip and its tab keep their own presses)
                            if (band != kNone && e.side == (atTop ? 2 : 3)) // (and never rest on the line: the halves' gap between them, artist-qa 12-12)
                                CHECK((atTop ? strip.y - (e.line.y + e.line.h) : e.line.y - (strip.y + strip.h)) >= shell::edgeHalfGapMin(w.s) - 0.01f);
                            CHECK(e.hit.y >= -0.01f && e.hit.y + e.hit.h <= w.h + 0.01f && e.hit.w >= 1.0f && e.hit.h >= 1.0f);
                            for (int j = i + 1; j < kEdgeCount; ++j) CHECK(!overlaps(e.hit, g.edge[j].hit));
                            // On its edge, never moved over the model (the Library is closed here: the canvas's own edge).
                            if (e.side == 2) CHECK(near(e.line.y, yTop));
                            if (e.side == 3) CHECK(near(e.line.y + e.line.h, yBottom));
                            // A finger's zone; where the strip or a tab wider than the room beside it leaves less, all there is between it and
                            // the window's edge (the strip, or the tab, takes its own presses).
                            const float across = e.side < 2 ? e.hit.w : e.hit.h;
                            float room = em.hitAcross;
                            if (band != kNone && (e.side < 2 ? strip.y < e.hit.y + e.hit.h && strip.y + strip.h > e.hit.y : e.side == (atTop ? 2 : 3))) {
                                if (e.side == 0) room = std::min(room, strip.x - 1.0f);
                                if (e.side == 1) room = std::min(room, w.w - strip.x - strip.w - 1.0f);
                                if (e.side == 2) room = std::min(room, strip.y - 1.0f);
                                if (e.side == 3) room = std::min(room, w.h - strip.y - strip.h - 1.0f);
                            }
                            CHECK(across >= room - 0.5f);
                        }
                        // Lone panels take the whole edge: what the two halves and the gap between them would take.
                        auto span = [&](int a, int b) {
                            const EdgeSlot &x = g.edge[a], &y = g.edge[b];
                            const bool v = x.side < 2;
                            return v ? std::max(x.line.y + x.line.h, y.line.y + y.line.h) - std::min(x.line.y, y.line.y)
                                     : std::max(x.line.x + x.line.w, y.line.x + y.line.w) - std::min(x.line.x, y.line.x);
                        };
                        UiLayout full = l;
                        full.leftTray = full.rightTray = {"tool"};
                        full.libraryBottom = false;
                        ShellGeometry gf = computeShell(full, w.w, w.h, w.s, 0.0f, m);
                        computeEdges(gf, full, em);
                        auto spanFull = [&](int a, int b) {
                            const EdgeSlot &x = gf.edge[a], &y = gf.edge[b];
                            return x.side < 2 ? y.line.y + y.line.h - x.line.y : std::max(x.line.x + x.line.w, y.line.x + y.line.w) - std::min(x.line.x, y.line.x);
                        };
                        if (partners >= 1) { // (the left shelf alone on its side; the top shelf alone on the top)
                            CHECK(g.edge[kEdgeLeftShelf].present && !g.edge[kEdgeLeftTray].present);
                            CHECK(near(span(kEdgeLeftShelf, kEdgeLeftShelf), spanFull(kEdgeLeftShelf, kEdgeLeftTray)));
                            CHECK(g.edge[kEdgeTopShelf].present);
                            CHECK(near(span(kEdgeTopShelf, kEdgeTopShelf), spanFull(kEdgeTopShelf, kEdgeLibrary)));
                        }
                        if (partners >= 2) {
                            CHECK(!g.edge[kEdgeRightTray].present);
                            CHECK(near(span(kEdgeRightShelf, kEdgeRightShelf), spanFull(kEdgeRightShelf, kEdgeRightTray)));
                        }
                    }
}

TEST(edges_library_fit_rows_by_drag) {
    for (int rows = 1; rows <= 4; ++rows)
        for (const float tile : {48.0f, 64.0f, 96.0f, 128.0f}) {
            const LibraryFit f = libraryFit(libraryStripHeight(rows, tile), tile); // a strip's own height lands on itself
            CHECK(!f.closed && f.rows == rows && near(f.tile, tile));
        }
    CHECK(libraryFit(10.0f, 64.0f).closed);                                    // dragged to nothing: closed
    CHECK(!libraryFit(libraryStripHeight(1, kLibraryTileMin), 64.0f).closed);  // the smallest strip stays open
    const LibraryFit tall = libraryFit(2000.0f, 64.0f);
    CHECK(tall.rows == 4 && near(tall.tile, kLibraryTileMax));
    float last = 0.0f; // taller is never shorter: a drag's strip follows the pointer
    for (float h = 120.0f; h < 600.0f; h += 7.0f) {
        const LibraryFit f = libraryFit(h, 64.0f);
        const float got = f.closed ? 0.0f : libraryStripHeight(f.rows, f.tile);
        CHECK(got + 60.0f >= last);
        last = std::max(last, got);
    }
}

// Automatic size by display class (ebarranco 12-11: 720 / 1080 / 2K / 4K): a 768p laptop compact, 1080p as before, bigger classes bigger.
TEST(ui_scale_display_class) {
    CHECK(near(displayClassFactor(768.0f), 0.85f));
    CHECK(near(displayClassFactor(720.0f), 0.85f));
    CHECK(near(displayClassFactor(1080.0f), 1.0f));
    CHECK(near(displayClassFactor(1200.0f), 1.0f));
    CHECK(near(displayClassFactor(1440.0f), 1.1f));    // 2K, or a 4K at 150 %
    CHECK(near(displayClassFactor(2160.0f), 1.5f));    // a 4K at the system's 100 %
    CHECK(near(displayClassFactor(2880.0f), 2.0f));    // 5K
    for (const float bad : {0.0f, -5.0f, std::nanf("")}) CHECK(near(displayClassFactor(bad), 1.0f));
}

// A phone held sideways with the corner gizmo moved to the right (Preferences): the folded rail keeps a line of at least kEdgeMinHalf;
// the reserves give way, the line never goes (input-26 12-11, the owner's always-visible way back).
TEST(edges_phone_landscape_gizmo_right_keeps_the_rail) {
    for (const int hidden : {0, 4, 6, 15}) {
        UiLayout l = withTrays();
        l.shelvesHidden = hidden;
        l.rightTrayOpen = false;
        ShellMetrics m;
        m.overlaySides = true;
        const float s = 4.125f;
        ShellGeometry g = computeShell(l, 2400, 1080, s, 0.0f, m);
        EdgeMetrics em;
        em.restW = shell::kEdgeTouchRestW * s;
        em.hitAcross = edgeFingerHit(s, 0.0f, 2.75f);
        em.windowW = 2400, em.windowH = 1080;
        em.insetL = em.insetR = 66.0f;
        const float gr = 47.0f * s * 0.5f;
        em.avoid[0] = {g.canvas.x + g.canvas.w - 4.0f * s - 2.0f * gr, g.canvas.y + 10.0f * s, 2.0f * gr, 2.0f * gr + 20.0f * s};
        computeEdges(g, l, em);
        for (const int id : {kEdgeRightShelf, kEdgeRightTray, kEdgeLeftShelf}) {
            CHECK(g.edge[id].present);
            CHECK(g.edge[id].line.h >= shell::kEdgeMinHalf * s - 0.5f);
            CHECK(g.edge[id].hit.y >= -0.01f && g.edge[id].hit.y + g.edge[id].hit.h <= 1080.01f);
        }
        CHECK(!overlaps(g.edge[kEdgeRightShelf].hit, g.edge[kEdgeRightTray].hit));
    }
}

// The History strip along the top (artist-qa 12-11: on an iPad upright the top line's zone lay under it and it took the taps): the top
// line goes past it, the side lines start below it; on the open Library's edge the zone stays out of it.
TEST(edges_clear_of_the_history_strip) {
    for (const bool libOpen : {false, true}) {
        UiLayout l = withTrays();
        l.shelvesHidden = 1;
        ShellGeometry g = computeShell(l, 2064, 2752, 1.5f);
        EdgeMetrics em;
        em.restW = shell::kEdgeTouchRestW * 1.5f;
        em.hitAcross = edgeFingerHit(1.5f, 1.0f, 0.0f);
        em.windowW = 2064, em.windowH = 2752;
        em.libraryH = libOpen ? libraryStripHeight(2, 64) * 1.5f : 0.0f;
        em.topBand0 = g.canvas.y + em.libraryH + 9.0f, em.topBand1 = em.topBand0 + 39.0f; // (the compact strip under the Library)
        computeEdges(g, l, em);
        const CanvasRect strip{g.canvas.x + 9.0f, em.topBand0, g.canvas.w - 18.0f, em.topBand1 - em.topBand0};
        for (const EdgeSlot& e : g.edge) CHECK(!e.present || !overlaps(e.hit, strip));
        CHECK(g.edge[kEdgeTopShelf].present && g.edge[kEdgeLibrary].present);
    }
}

// A floating window that was saved or dragged off the screen is brought back: wholly inside sideways, its title bar inside
// vertically (the Render window of 0.16.14 sat partly off the screen and could not be reached).
TEST(floating_window_is_clamped_onto_the_screen) {
    float x = -300, y = -40;
    clampWindowIntoArea(x, y, 420, 600, 0, 0, 1440, 900, 24);
    CHECK(near(x, 0) && near(y, 0));
    x = 1300, y = 880; // right edge and bottom past the screen
    clampWindowIntoArea(x, y, 420, 600, 0, 0, 1440, 900, 24);
    CHECK(near(x, 1020) && near(y, 876)); // title bar (24 px) still inside
    x = 100, y = 50;   // already inside: untouched
    clampWindowIntoArea(x, y, 420, 600, 0, 0, 1440, 900, 24);
    CHECK(near(x, 100) && near(y, 50));
    x = 500, y = 10;   // wider than the screen: its left edge at the screen's
    clampWindowIntoArea(x, y, 2000, 300, 0, 0, 1440, 900, 24);
    CHECK(near(x, 0) && near(y, 10));
    x = 50, y = 50;    // a screen that does not start at 0 (another origin)
    clampWindowIntoArea(x, y, 400, 300, 100, 20, 800, 600, 24);
    CHECK(near(x, 100) && near(y, 50));
}
