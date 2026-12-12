// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Where every region of the classic shell goes for a window size: title
// strip, palette bar, the four shelves around the canvas, the console, the tray
// dividers and trays. Pure arithmetic (no ImGui), so it can be unit tested and
// used by input handling before a frame is drawn. See docs/ui-design.md §2.
#pragma once

#include "app/UiLayout.h"

#include <algorithm>

namespace sf {

// Whether a window saved as full screen opens full screen again (#35). Not on macOS (#41, #85): there full screen is a
// Space of its own, and entered at start-up the traffic lights and menu bar can't be revealed; the window comes back
// maximised instead.
#if defined(__APPLE__)
constexpr bool kMacWindows = true;
#else
constexpr bool kMacWindows = false;
#endif
constexpr bool restoresFullscreen(bool savedFullscreen, bool mac = kMacWindows) { return savedFullscreen && !mac; }

// Where a new or restored window goes (#105), in the window system's units: inside the display's usable area with
// its frame (`borders`: the title bar on top), title bar on screen. `scale` is the UI scale Automatic picks there.
// A window never stored opens 1600x960 logical px, centred, maximised when that doesn't fit; a
// stored one keeps its logical size: stored at another scale (`storedScale`; files before 0.10.11 have none: 100 %),
// it grows or shrinks with it (a 1600x960 window at Windows' 200 % was 800 logical px wide and the shelves ran off
// its right edge), maximised when that doesn't fit.
struct WindowRect {
    int x = 0, y = 0, w = 0, h = 0;
};
struct WindowBorders {
    int top = 0, left = 0, bottom = 0, right = 0;
};
struct WindowFit {
    WindowRect rect;
    bool maximize = false;
};
WindowFit fitWindow(WindowRect window, bool stored, bool placed, float storedScale, const WindowRect& usable,
                    const WindowBorders& borders, float scale);

struct ShellGeometry {
    CanvasRect notchBand;               // h 0 unless the top of the window is unsafe (camera notch)
    CanvasRect title, paletteBar;
    CanvasRect benchBar;                // the Bench tabs under the bars (Benches.h); h 0 when hidden
    CanvasRect topShelf, leftShelf, rightShelf, bottomShelf;
    CanvasRect console;                 // h 0 when closed
    CanvasRect leftDivider, rightDivider; // w 0 when the shelves are hidden
    CanvasRect leftTray, rightTray;     // w 0 when closed
    CanvasRect canvas;                  // the 3D view
    // A small tab on the canvas edge where a shelf Tab hid used to be (indexed by ShelfId; w 0 = none): click or tap it, or
    // press Tab over it, to bring that shelf back. Pen and touch have no Tab, so this is their way.
    CanvasRect shelfHandle[4];
    // The collapse tab of each SHOWN shelf (ShellGeometry::shelfTab; w 0 = none): a finger-sized pill on the shelf's inner edge, over the
    // canvas, one tap folds the shelf (its shelfHandle then takes the same place on the canvas edge).
    CanvasRect shelfTab[4];
    bool overlaySides = false;          // narrow touch window: the side shelves lie over the 3D view instead of taking its width
    bool libraryFolded = false;         // overlay window too short for a shelf under the open Library: the side shelves fold while it is open (closing it restores them)
    bool narrow = false;                // < 1280 logical px: one tray at a time, smaller tiles
    bool sheet = false;                 // upright and narrow with a tray open: the tray is a sheet along the bottom (full width,
                                        // its handle strip above it, the bottom shelf under it); the other tray's tab stays on its edge
    bool shelves = true;                // shelves and trays shown (Tab hides them)
    // A bottom sheet's two resting heights in px (0 = no sheet): Compact (UiLayout::sheetStep 1) and Full (2); dragging the grip
    // snaps to one of them, or folds the sheet.
    float sheetCompactH = 0.0f, sheetFullH = 0.0f;
    float scale = 1.0f;
};

// Logical sizes at scale 1 (docs/ui-design.md §2.1).
namespace shell {
constexpr float kBenchBarH = 26;
constexpr float kTitleH = 24, kPaletteBarH = 22, kTopShelfH = 64, kLeftShelfW = 88, kLeftShelfNarrowW = 72;
constexpr float kLeftShelfMaxW = 168; // the widest a dragged left shelf gets
constexpr float kRightShelfW = 52, kDividerW = 8, kTrayMinW = 240, kTrayMaxW = 480;
constexpr float kConsoleMinH = 100, kConsoleMaxH = 400, kNarrowWidth = 1280, kWideWidth = 1920;
// A tray on a window narrower than kNarrowWidth is at most 40 % of it and never narrower than this (a phone held upright
// is 360 logical px at 300 %: the tray, then the 3D view beside it).
constexpr float kPhoneTrayMinW = 180;
// Upright windows (taller than wide by this ratio) get trays as bottom sheets: at least this much of the window's height stays
// the 3D view, the sheet is at least kSheetMinH tall (else columns), at most kSheetMaxH, with a handle strip of kSheetHandleH
// above it (a finger's size), logical px.
constexpr float kUprightRatio = 1.15f, kSheetCanvasShare = 0.55f, kSheetMinH = 110, kSheetMaxH = 460, kSheetHandleH = 18;
// A bottom sheet wider than this holds its palettes in a block of this width, centred (a tablet held upright would stretch every
// button across the whole screen), logical px.
constexpr float kSheetContentMaxW = 420;
// A bottom sheet's Compact height (UiLayout::sheetStep 1; Full, step 2, is the height above), logical px.
constexpr float kSheetCompactH = 154;
// Dragging a tray or a sheet below this share of its smallest size lets go of it folded.
constexpr float kFoldShare = 0.8f;

// The bottom shelf for a Shelf tiles setting (UiLayout::shelfTiles): its height and its brush tiles' height and
// width range (tiles shrink to the minimum, the same for every size, before the shelf scrolls), logical px.
struct BottomShelfSize {
    float shelfH, tileH, tileMinW, tileMaxW;
};
constexpr BottomShelfSize bottomShelfSize(int tiles) {
    return tiles <= 0 ? BottomShelfSize{60, 54, 44, 58} : tiles == 1 ? BottomShelfSize{78, 72, 44, 78} : BottomShelfSize{96, 90, 44, 96};
}
// The right tray's divider on a touch layout: a handle a finger can hit (30 logical px = 45 px at the iPad's 1.5 UI scale), logical px.
constexpr float kTouchDividerW = 30;
// On a narrow touch window (a phone, a tablet held upright: no width to spare) the handle floats over the canvas edge instead, same
// pill and chevron, at the middle of the edge beside the right shelf (logical px; trayHandleRect).
constexpr float kTrayHandleW = 22, kTrayHandleH = 80;
// The collapse tab of a shelf and the tab that brings a folded one back: thickness across the edge and length along it, logical px.
constexpr float kShelfTabThick = 28, kShelfTabLong = 80;
// The top of the canvas the History strip's buttons use, which no pill or tab covers (logical px).
constexpr float kHistoryReserve = 40;
// An overlaid side shelf under the open Library needs at least this much height (logical px: its tiles and the rail's buttons whole), else the
// side shelves fold while the Library is open.
constexpr float kOverlayShelfMinH = 240;
// An edge swipe on touch: a finger landing within kTouchEdgeZone of the window's side and sliding kTouchEdgeSwipe inward opens the
// side shelf folded there (logical px).
constexpr float kTouchEdgeZone = 14, kTouchEdgeSwipe = 24;
// A window whose short side is under this many logical px is a phone (a 360-430 px phone; a tablet held upright is 547 or more).
constexpr float kPhoneShortSide = 480;

// A picker grid's tile edge (brushes, strokes, alphas, materials) in logical px: 56 where the window has the room (64 before),
// shrinking, never below a finger's 44, until the pop-up's six columns (with its padding and scrollbar) fit a narrow window: 48 on
// a 360 px phone.
constexpr float kPickerTile = 56, kPickerTileMin = 44, kPickerOverhead = 34;
constexpr float pickerTile(float logicalWindowWidth) {
    const float fit = (logicalWindowWidth - kPickerOverhead) / 6.0f - 6.0f;
    return float(int(fit < kPickerTileMin ? kPickerTileMin : fit > kPickerTile ? kPickerTile : fit));
}
} // namespace shell

// The left shelf's width in logical px: the stored one (UiLayout::leftShelfWidth, 0 = default) between the default for the
// window (88, 72 on a narrow one) and kLeftShelfMaxW, and on a narrow window at most 30 % of it.
float leftShelfWidth(float stored, float logicalWindowWidth);

// The regions part way between two layouts (a shelf or tray folding or opening): every big region is the straight blend of its
// two rectangles, t 0 = `from`, 1 = `to`; a region that is empty at one end grows from (or shrinks to) a zero-width strip on the
// window edge it lies against (a sheet: a zero-height strip on the bottom edge), so neighbours stay edge to edge the whole way.
// Tabs, pills and flags are `to`'s. `from` and `to` are for the same window.
ShellGeometry blendShell(const ShellGeometry& from, const ShellGeometry& to, float t, float windowW, float windowH);
// The ease of the fold / unfold: fast then settling, 0..1 in, 0..1 out.
float easeOutCubic(float t);
constexpr float kShellAnimSeconds = 0.16f;

// Where a drag of a tray, a sheet or the left shelf lets go (the grip's snap): 0 Folded, 1 Compact, 2 Full. `raw` is the size the
// pointer asked for (unclamped); Folded below kFoldShare of Compact, else the nearer of the two.
int snapStep(float raw, float compact, float full);
// The tray width (logical px) a step stands for, and the left shelf width (0 = the window's default) a snap lands on.
float trayStepWidth(int step);
float snapLeftShelfWidth(float raw, float logicalWindowWidth);

// Effective tray width in logical px: the stored width, except that the standard 300 grows to 320 on
// windows 1920 logical px wide or more.
float trayWidth(float stored, float logicalWindowWidth);

// The sizes that differ between the Classic layout (the defaults: shell:: above) and the SculptForge layout,
// and the gap of a tiled look (Preferences > Interface > Look), logical px.
struct ShellMetrics {
    float titleH = shell::kTitleH, paletteBarH = shell::kPaletteBarH, topShelfH = shell::kTopShelfH;
    float dividerW = shell::kDividerW;
    float benchBarH = 0.0f; // the Bench tabs' strip (shell::kBenchBarH when shown, 0 hidden)
    float gap = 0.0f; // tiles: every region is inset so `gap` px of wallpaper shows between them and at the edges
                      // (bars and shelves grow by the gap first, so what's inside keeps its size); the dividers
                      // become the gaps beside the trays
    bool bare = false; // Clean view: no bars, shelves, trays or console, the canvas fills the window below the notch
    float grow = 0.0f; // (internal) added to the bars' and shelves' sizes
    float windowW = 0.0f; // (internal) the whole window's width when laying out inside the gaps: narrow and the
                          // tray width follow the window, not the gap-inset span (#107)
    bool overlaySides = false; // narrow touch window: the left and right shelves overlay the 3D view (it keeps its width when they open)
    float rightDividerW = 0.0f; // > 0: the right tray's divider is this wide (the tray's handle on a wide touch layout: kTouchDividerW), else dividerW
    float bottomInset = 0.0f; // window px the system keeps at the bottom (the iPad's home indicator): the shell ends above it
    float windowH = 0.0f; // (internal) the same for the height: a bottom sheet's room follows the window
    float libraryH = 0.0f; // window px of the open Library strip: side shelves that overlay the 3D view start below it (or end above it)
};
ShellMetrics sculptForgeMetrics(float gap); // the SculptForge layout: menus in the status bar, a one-row tool shelf

// `topInset` (window px) keeps everything below a camera notch or other unsafe band at the top.
ShellGeometry computeShell(const UiLayout& layout, float width, float height, float scale, float topInset = 0.0f,
                           const ShellMetrics& metrics = ShellMetrics());

// The floating tray handle's rectangle on the canvas edge (window px): the right edge, the left one when left-handed.
inline CanvasRect trayHandleRect(const CanvasRect& canvas, float s, bool leftHanded) {
    const float w = std::min(shell::kTrayHandleW * s, canvas.w * 0.25f), h = std::min(shell::kTrayHandleH * s, canvas.h * 0.5f);
    return {leftHanded ? canvas.x : canvas.x + canvas.w - w, canvas.y + (canvas.h - h) * 0.5f, w, h};
}

// The same on a narrow touch window where the right shelf (the rail) lies over the canvas edge: the pill sits beside it, not on it.
inline CanvasRect trayHandleRectFor(const ShellGeometry& g, float s, bool leftHanded) {
    CanvasRect c = g.canvas;
    if (g.overlaySides && g.rightShelf.w > 0.0f) {
        c.w = std::max(c.w - g.rightShelf.w, 1.0f);
        if (leftHanded) c.x += g.rightShelf.w;
    }
    CanvasRect r = trayHandleRect(c, s, leftHanded);
    const CanvasRect& rail = g.shelfTab[2].w > 0.0f ? g.shelfTab[2] : g.shelfHandle[2]; // (the rail's slot is above: the pill follows it)
    if (g.overlaySides && rail.w > 0.0f) r.y = rail.y + rail.h + 8.0f * s;
    return r;
}

// Where the Menu size pop-over opens (window px): beside the left edge's chip/tab where it fits, else against the nearer window edge, always
// inside the window with a margin and in its upper half (the brushes stay free). `anchor`: the left shelf's tab or pill; h is the most it may grow.
inline CanvasRect menuSizePopupRect(const CanvasRect& anchor, float viewW, float viewH, float s) {
    const float margin = 8.0f * s, w = std::min(300.0f * s, std::max(viewW - 2.0f * margin, 1.0f));
    const float wantX = anchor.x + anchor.w * 0.5f < viewW * 0.5f ? anchor.x + 44.0f * std::min(s, 1.5f) + margin : anchor.x - w - margin;
    const float x = std::clamp(wantX, margin, std::max(viewW - w - margin, margin));
    const float y = std::clamp(anchor.y + anchor.h + 8.0f * s, margin, std::max(viewH * 0.5f, margin));
    return {x, y, w, std::max(viewH - margin - y, 1.0f)};
}

// A circled + (the bottom shelf's Add a brush, #150), drawn from its centre, not a font glyph: the circle's centre
// and the bars' edges land on the pixel grid at every UI scale, so the + sits exactly in the middle. Window px.
struct CircledPlus {
    float cx = 0, cy = 0, r = 0; // the circle (its stroke `stroke` px wide)
    float stroke = 1;
    float barX0 = 0, barY0 = 0, barX1 = 0, barY1 = 0; // the horizontal bar
    float colX0 = 0, colY0 = 0, colX1 = 0, colY1 = 0; // the vertical bar
};
// `cx, cy, r`: the wanted circle; `scale`: the UI scale.
CircledPlus circledPlus(float cx, float cy, float r, float scale);

} // namespace sf
