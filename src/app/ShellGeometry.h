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

enum EdgeId { kEdgeTopShelf = 0, kEdgeLeftShelf, kEdgeRightShelf, kEdgeBottomShelf, kEdgeLeftTray, kEdgeRightTray, kEdgeLibrary, kEdgeCount };
struct EdgeSlot {
    CanvasRect line;      // the line at rest (window px), on the model's side of the edge
    CanvasRect hit;       // where a press takes it
    int side = 0;         // the edge of the model it lies on: 0 left, 1 right, 2 top, 3 bottom (inward = toward the model)
    bool present = false; // drawn and pressable
    bool open = false;    // its panel is open (a press folds it, a drag resizes it)
};
struct ShellGeometry {
    CanvasRect notchBand;               // h 0 unless the top of the window is unsafe (camera notch)
    CanvasRect title, paletteBar;
    CanvasRect benchBar;                // the Bench tabs under the bars (Benches.h); h 0 when hidden
    CanvasRect topShelf, leftShelf, rightShelf, bottomShelf;
    CanvasRect console;                 // h 0 when closed
    CanvasRect leftDivider, rightDivider; // w 0 when the shelves are hidden
    CanvasRect leftTray, rightTray;     // w 0 when closed
    CanvasRect canvas;                  // the 3D view
    bool overlaySides = false;          // narrow touch window: the side shelves lie over the 3D view instead of taking its width
    bool libraryFolded = false;         // overlay window too short for a shelf under the open Library: the side shelves fold while it is open (closing it restores them)
    bool narrow = false;                // < 1280 logical px: one tray at a time, smaller tiles
    bool sheet = false;                 // upright and narrow with a tray open: the tray is a sheet along the bottom (full width,
                                        // its handle strip above it, the bottom shelf under it); the other tray's tab stays on its edge
    bool shelves = true;                // shelves and trays shown (Tab hides them)
    bool noShelves = false;             // ShellMetrics::noShelves, as laid out: no shelf edge lines
    bool topInHeader = false, railInHeader = false; // the 2027 layout: the tool row / view rail are the right tray's header
    // A bottom sheet's two resting heights in px (0 = no sheet): Compact (UiLayout::sheetStep 1) and Full (2); dragging the grip
    // snaps to one of them, or folds the sheet.
    float sheetCompactH = 0.0f, sheetFullH = 0.0f;
    float scale = 1.0f;
    EdgeSlot edge[kEdgeCount];          // the edge lines (computeEdges; present false until it runs)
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
// The top of the canvas the History strip's buttons use, which no side edge line covers (logical px).
constexpr float kHistoryReserve = 40;
// An overlaid side shelf under the open Library needs at least this much height (logical px: its tiles and the rail's buttons whole), else the
// side shelves fold while the Library is open.
constexpr float kOverlayShelfMinH = 240;
// A window whose short side is under this many logical px is a phone (a 360-448 px phone, a QHD+ Galaxy Ultra's exactly 480; a tablet held
// upright is 547 or more).
constexpr float kPhoneShortSide = 520;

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

// Where a drag of a bottom sheet lets go (the grip's snap): 0 Folded, 1 Compact, 2 Full. `raw` is the size the
// pointer asked for (unclamped); Folded below kFoldShare of Compact, else the nearer of the two.
int snapStep(float raw, float compact, float full);

// Effective tray width in logical px: the stored width, except that the standard 300 grows to 320 on
// windows 1920 logical px wide or more.
float trayWidth(float stored, float logicalWindowWidth);
// A dragged tray keeps the width the pointer left it at (clamped to Compact..Full; a deliberate 300 is stored as 300.5: 300 is the
// "grow on wide screens" default), it no longer jumps to a step on release (tysoares, Discord: "the width snaps back").
float dragTrayWidth(float raw);
// Pulled below kFoldShare of Compact a tray folds (what stays stored is what it reopens to).
bool dragFoldsTray(float raw);
// The size change a pointer move of `dx` window px asks of a side panel: the panel on the screen's right grows when the pointer goes
// left, the one on the left when it goes right. `onScreenRight` is where it is drawn (the left-handed layout mirrors the sides).
float sideDragDelta(float dx, bool onScreenRight);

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
    bool noShelves = false; // the 2027 preview on a phone: no shelf and no shelf edge line (the trays and the Library stay); Customize Shelves shows them
    float grow = 0.0f; // (internal) added to the bars' and shelves' sizes
    float windowW = 0.0f; // (internal) the whole window's width when laying out inside the gaps: narrow and the
                          // tray width follow the window, not the gap-inset span (#107)
    bool overlaySides = false; // narrow touch window: the left and right shelves overlay the 3D view (it keeps its width when they open)
    float rightDividerW = 0.0f; // > 0: the right tray's divider is this wide (the tray's handle on a wide touch layout: kTouchDividerW), else dividerW
    float bottomInset = 0.0f; // window px the system keeps at the bottom (the iPad's home indicator): the shell ends above it
    float windowH = 0.0f; // (internal) the same for the height: a bottom sheet's room follows the window
    float libraryH = 0.0f; // window px of the open Library strip: side shelves that overlay the 3D view start below it (or end above it)
    // The 2027 layout: > 0 moves the top shelf and the right shelf (that many buttons, wrapping) into the open right tray's
    // header, so both strips leave the canvas. Rows and cells in logical px.
    int headerRail = 0;
    float headerCell = 36.0f, headerRailRowH = 40.0f, headerTopH = 36.0f;
};
ShellMetrics sculptForgeMetrics(float gap); // the SculptForge layout: menus in the status bar, a one-row tool shelf

// `topInset` (window px) keeps everything below a camera notch or other unsafe band at the top.
ShellGeometry computeShell(const UiLayout& layout, float width, float height, float scale, float topInset = 0.0f,
                           const ShellMetrics& metrics = ShellMetrics());

// The edges (owner 12-11, the edge language): every shelf, tray and the Library has a thin line on its own edge toward the model. A
// click or tap on it opens or closes that panel, a drag resizes it (snapping on release). Two panels whose lines land on the same
// edge share it, split in two: the shelf takes the first half (upper on a side edge; left on the top and bottom, right when
// left-handed); the tray or the Library the second half. Both are solid (owner 12-11: "just make them all solid"), a small gap
// between them so they read as two. A panel alone on its edge (no tray there, the Library on the other edge) takes the whole edge
// (ebarranco 12-12: a lone half looked broken). The History strip along the top or bottom: the line stays on that edge, its press
// zone keeps off the strip (and off the Timeline tab: around it, or short of a full strip), nothing floats over the model. No pills,
// no words.
// What the edges need besides the shell (window px).
struct EdgeMetrics {
    float restW = 4.0f;     // the line's width at rest
    float hitAcross = 10.0f; // a press zone's depth across the edge
    float insetL = 0.0f, insetR = 0.0f, insetT = 0.0f, insetB = 0.0f; // the system's (safe area, gesture margins): no line or zone in them
    float libraryH = 0.0f;  // the open Library strip's height (0: closed)
    float windowW = 0.0f, windowH = 0.0f; // the window (the insets are from its edges)
    float topBand0 = 0.0f, topBand1 = 0.0f, bottomBand0 = 0.0f, bottomBand1 = 0.0f; // the History strip along the top or bottom edge (y from, to; equal: none)
    float bandX0 = 0.0f, bandX1 = 0.0f; // across: what the strip (or its Timeline tab) covers (equal: the whole width)
    CanvasRect avoid[2];   // what lies on the model's edge and takes its own presses (the corner gizmo): no line or zone over it (w 0: none)
};
namespace shell {
// Each end of an edge keeps this clear (a top or bottom line also keeps a side zone's depth clear: no two zones meet in a corner), the halves this gap apart; a half shorter than
// kEdgeMinHalf never happens: the reserves give way first (owner 12-11, a way back is always on screen); logical px. kEdgeHistoryW: the History strip's
// buttons at the top of the model on the right (left when left-handed), which no top-edge zone covers.
constexpr float kEdgeCorner = 16, kEdgeSplitGap = 8, kEdgeMinHalf = 28, kEdgeHistoryW = 130;
// The gap between the two halves of a shared edge: both solid, it alone tells them apart (artist-qa 12-11: 4 px at 720p read as one
// line). kEdgeHalfGap x scale; on a short edge it gives way only down to edgeHalfGapMin (6 x scale, never under 8 window px).
constexpr float kEdgeHalfGap = 12, kEdgeHalfGapMin = 6, kEdgeHalfGapMinPx = 8;
inline float edgeHalfGapMin(float s) { return std::max(kEdgeHalfGapMin * s, kEdgeHalfGapMinPx); }
// Line widths (logical px): at rest and under the pointer / pressed; a touch layout's are wider (no hover to find them).
constexpr float kEdgeRestW = 4, kEdgeHotW = 10, kEdgeTouchRestW = 6, kEdgeTouchHotW = 12;
// How far what sits along a model's edge (the Timeline strip and its tab) keeps from the edge: the line's width and the gap the two
// halves keep, so it never rests on the line (artist-qa 12-12: the tab on the line read as two controls stacked).
inline float edgeClearance(float s, bool touch) { return (touch ? kEdgeTouchRestW : kEdgeRestW) * s + std::max(kEdgeHalfGap * s, edgeHalfGapMin(s)); }
// Press zones across the edge (logical px): a mouse's, a pen's on a touch layout; a finger's is 44 pt / 48 dp (edgeFingerHit).
constexpr float kEdgeMouseHit = 10, kEdgePenHit = 20;
// The Library strip: its tab row, a thumbnail's label, the room under the tiles (logical px; LibraryBrowser.cpp).
constexpr float kLibraryHeader = 26, kLibraryLabel = 22, kLibraryBottom = 10;
} // namespace shell
// A finger's press zone across an edge in window px: 44 pt on an iPad (`pxPerPt` window px per point), 48 dp on Android (`pxPerDp`),
// never under 30 logical px.
inline float edgeFingerHit(float s, float pxPerPt, float pxPerDp) {
    return std::max({30.0f * s, 44.0f * std::max(pxPerPt, 0.0f), 48.0f * std::max(pxPerDp, 0.0f)});
}
// Fills g.edge for the layout (call after computeShell; the Library's state is the layout's).
void computeEdges(ShellGeometry& g, const UiLayout& l, const EdgeMetrics& em);

// The Library strip's height in logical px for its rows and thumbnail size.
inline float libraryStripHeight(int rows, float tile) {
    return shell::kLibraryHeader + float(std::clamp(rows, 1, 4)) * (std::clamp(tile, kLibraryTileMin, kLibraryTileMax) + shell::kLibraryLabel + 4.0f) +
           shell::kLibraryBottom;
}
// Where a dragged Library edge lands (logical px): the rows that fit `h` at about the thumbnail size the drag started with, the
// thumbnails filling them; below kFoldShare of the smallest strip it closes (the stored rows and size stay).
struct LibraryFit {
    int rows = 1;
    float tile = 64.0f;
    bool closed = false;
};
LibraryFit libraryFit(float h, float startTile);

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
