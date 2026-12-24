// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The layout of the classic shell (shelves, trays, Library, console): the
// shared contract between the shell, Library and config code, and what Save
// Layout writes to ui.json.
#pragma once

#include "core/Json.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace sf {

// The part of the window the 3D view uses (logical pixels, top-left origin).
struct CanvasRect {
    float x = 0, y = 0, w = 0, h = 0;
    bool contains(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; }
    bool operator==(const CanvasRect&) const = default;
};

// A floating window kept reachable: wholly inside the area sideways (or at its left edge when wider than it), and its title bar
// (`grabH` tall) inside it vertically. A saved or dragged position that left the screen (a smaller monitor, another scaling) is
// brought back; the window always has a title bar to grab.
inline void clampWindowIntoArea(float& x, float& y, float w, float h, float areaX, float areaY, float areaW, float areaH, float grabH) {
    (void)h;
    x = w >= areaW ? areaX : (x < areaX ? areaX : (x > areaX + areaW - w ? areaX + areaW - w : x));
    const float maxY = areaY + (areaH > grabH ? areaH - grabH : 0.0f);
    y = y < areaY ? areaY : (y > maxY ? maxY : y);
}

constexpr float kLibraryTileMin = 48.0f, kLibraryTileMax = 128.0f;

// A My Panel cell (Free grid): see myPanelPlaceCell below.
struct MyPanelCell {
    int col = 0, row = 0;
};
using MyPanelCells = std::map<std::string, MyPanelCell>;

struct UiLayout {
    int version = 6; // 2: the top shelf has Dynamic; 3: the right shelf has Undo / Redo; 4: the left shelf has the stroke
                     // popup; 5: the right shelf has Turntable, Ortho, Floor and Flat; 6: Micro (older stored layouts get them on load)
    bool shelvesVisible = true, paletteBarVisible = true, leftHanded = false;
    // Tab with the cursor over a shelf hides that shelf alone (the trays stay): bit 1 << ShelfId (1 top, 2 left, 4 right,
    // 8 bottom). Tab again brings them back. Customize Shelves shows every shelf whatever the bits.
    int shelvesHidden = 0;
    // The second hint, the first time a sculpt starts on a phone with the shelves folded ("Swipe in from the edge..."): said once; a person
    // who already folded or opened a shelf themselves needs none. Saved only when true.
    bool sculptHintSeen = false;
    bool handleHintSeen = false; // the one-time "Tap to show the tools" bubble beside a folded shelf's pill has been shown (never again)
    bool leftTrayOpen = false, rightTrayOpen = true;
    bool rightTrayPeek = false; // not saved: on a narrow window the right tray shows only after it was asked for (a tap)
    float leftTrayWidth = 300, rightTrayWidth = 300; // logical px
    // The left shelf's width, logical px: 0 = the default (shell::kLeftShelfW); drag the shelf's inner edge to change it
    // (the colour field and its swatches follow it; shell::leftShelfWidth clamps).
    float leftShelfWidth = 0;
    // A bottom sheet's resting height (a tray held upright): 2 = Full (the default), 1 = Compact (shell::kSheetCompactH); drag the
    // sheet's grip, it snaps to one of them or folds. sheetDragH is the height while dragging (logical px, 0 = not dragging; never stored).
    int sheetStep = 2;
    float sheetDragH = 0;
    std::vector<std::string> leftTray, rightTray;     // palette ids, top to bottom
    std::vector<std::string> openSubpalettes;         // "tool.part", ...
    // The Tool sections ("tool.part", ...) a tray shows, in the Tool palette's own order; empty = all of them (Benches.h:
    // a Bench keeps its trays short). The menus and F3 always have every section.
    std::vector<std::string> toolSections;
    // The 2027 bar's own controls between Intensity and More, left to right (Ui2027Bar.cpp); empty = the defaults.
    std::vector<std::string> barSlots;
    // My Panel (PanelMyPanel.cpp): what the member dragged in, top to bottom: "action:<action id>", "section:<section id>"
    // or one control, "control:<scope>/<key>" (scope: the section id or, outside any section, the palette id; key: the
    // control's help title, or its action id; "#2" behind a repeated one).
    std::vector<std::string> myPanel;
    // My Panel's own settings (its "Settings" row; saved with the layout): free placement (a button in any cell of a grid,
    // gaps allowed, myPanelCells: entry -> its cell) instead of stacking; the button width (0 narrow, 1 medium, 2 wide);
    // the key opens it as a popup at the cursor (closes after a click, like the Space menu) instead of a window; and the
    // floating window's size, logical px (0 = fit what it holds).
    bool myPanelFree = false;
    int myPanelCell = 1;
    bool myPanelPopup = false;
    float myPanelW = 0, myPanelH = 0;
    MyPanelCells myPanelCells;
    // Item ids: action ids, "widget.*", "sep", "row" (top shelf line break), and (0.14) any one control of a palette,
    // "control:<scope>/<key>" as My Panel stores it (myPanelEntry): hold Alt and drag it from its palette onto a shelf.
    std::vector<std::string> topShelf, leftShelf, rightShelf, bottomShelf;
    bool consoleOpen = false;
    float consoleHeight = 160;
    bool libraryOpen = false;
    int libraryRows = 1;
    // Library thumbnail size, logical px (kLibraryTileMin-Max): drag the strip's edge toward the canvas to change it.
    // 64 since the strip went compact (was 96, @factoberplay: the strip took too much height).
    float libraryTile = 64;
    std::string libraryTab = "project";
    bool libraryBottom = false;
    // Custom brush shelf slots ("brush.recipe.<name>") -> the brush's stable id (BrushRecipe::id): the slot finds its brush
    // by it after a rename or a move, and the name is only a hint. Learned when a slot's brush is first seen.
    std::map<std::string, std::string> brushIds;
    int shelfTiles = 1; // bottom shelf brush tiles: 0 small, 1 medium, 2 large (shell::bottomShelfSize)
    bool customize = false; // runtime only, never stored
    // Focus mode (Shift+Tab, View > Hide all panels): every shelf, tray and edge grabber out of the way, the menu bar stays; the same key
    // brings them back as they were (shelvesHidden and the trays are never touched). Runtime only: a new session never starts with it on.
    bool focusMode = false;
    bool focusHintSeen = false; // the one-time "Press Shift+Tab to bring the panels back" note was shown (saved only when true)
};

// One My Panel entry: a button (an action), a whole section of a palette or one control of one. Empty id = not an entry.
constexpr size_t kMyPanelMax = 64;
struct MyPanelEntry {
    bool section = false;
    bool control = false; // id is "<scope>/<key>" (scope(), key())
    std::string id;
    bool valid() const { return !id.empty(); }
    std::string scope() const { return control ? id.substr(0, id.find('/')) : id; }
    std::string key() const { return control ? id.substr(id.find('/') + 1) : std::string(); }
};
// "control:<scope>/<key>" as My Panel stores it (empty when the two don't make an entry).
std::string myPanelControlEntry(const std::string& scope, const std::string& key);
MyPanelEntry myPanelEntry(const std::string& entry);

// Free placement (My Panel > Settings > Free grid): a button sits in a cell (column, row) of a grid whose cell width is
// myPanelCellWidth; a section or a control takes the whole of a row. Empty cells and rows are gaps and stay.
constexpr int kMyPanelMaxRow = 63, kMyPanelMaxCol = 31;
float myPanelCellWidth(int size); // logical px: 96, 128 or 176 (size 0, 1, 2; anything else is the medium one)
bool myPanelFullRow(const std::string& entry); // a section or a control: a row of its own
// Entries without a cell get one. With no cell stored at all (the panel was stacked): in list order, buttons fill a row to
// `cols`, a section or control takes the next row, so the grid looks as the stack did. Otherwise each goes to the first
// free cell, row by row (a full-row entry: the first empty row below the last one used).
void myPanelAssignCells(const std::vector<std::string>& entries, MyPanelCells& cells, int cols);
// Put `entry` (new or moved) at (col, row), col < cols. A button landing on a button swaps with it when it came from a
// cell, else the one there steps aside to the next free cell of the row; a row with no room, or a full-row entry on a
// row with something in it, gets a new row of its own (the rows below move down). False when the grid would pass
// kMyPanelMaxRow (nothing changed).
bool myPanelPlaceCell(const std::vector<std::string>& entries, MyPanelCells& cells, const std::string& entry, int col, int row, int cols);
// The rows used become 0, 1, 2 ... (no empty rows between) and the cells keep their columns.
void myPanelCloseGaps(MyPanelCells& cells);
// The entries as the stack would show them: by row, then column; entries without a cell keep their place at the end.
std::vector<std::string> myPanelGridOrder(const std::vector<std::string>& entries, const MyPanelCells& cells);

// A drag that began in the main window ends over a panel window of its own (My Panel's drop, App::droppedOnMyPanelWindow).
// lastX / lastY: where the main window had the pointer, in its own coordinates, the last frame it had it (below -1e8: never,
// the pointer left before the drag moved); mainX / mainY and the panel's x, y, w, h: desktop coordinates; desktopX / desktopY: the
// system's pointer in the same ones. True when either place is inside the panel window. Without window positions (both windows
// reported at 0, 0: Wayland) the main window's coordinates mean nothing there: false.
bool pointerOverPanelWindow(float lastX, float lastY, int mainX, int mainY, float desktopX, float desktopY, int px, int py, int pw, int ph);

// A shelf with nothing on it but separators and line breaks: hidden outside Customize Shelves, so the canvas takes
// its space, and back while customizing so items can be dropped onto it again (#139).
bool shelfEmpty(const std::vector<std::string>& items);

UiLayout standardLayout(); // the built-in default
UiLayout standardLayout(int shellLayout); // 0 the Classic layout (the same), 1 the SculptForge layout
Json toJson(const UiLayout& layout);
// Unknown ids are dropped, not fatal; false only for unreadable JSON. What the file leaves out (a shelf it never
// stored) comes from standardLayout(shellLayout): the SculptForge layout's shelves for a SculptForge-layout file.
bool fromJson(const Json& j, UiLayout& layout, std::string& error, int shellLayout = 0);

// ui.json keeps two layouts: "layout", the one in use (written by itself a moment after every layout edit and at
// quit), and "layoutSaved", the one the last Save Layout kept (what Revert to Saved Layout returns to). A file
// from before the autosave has only "layout": it is both. "layoutSaved": null is a file where Save Layout never ran.
struct UiLayoutPair {
    Json current; // null: the file has no layout
    Json saved;   // null: no Save Layout yet
};
UiLayoutPair layoutsFromUiJson(const Json& ui);
void layoutsToUiJson(Json& ui, const Json& current, const Json& saved);
// The layout as autosaved: what a session opens by itself (console, Library, Customize Shelves) stays shut.
Json toAutosaveJson(UiLayout layout);

// A panel in a window of its own (docs/design/detach-panels.md): "palette.<id>", "guide" or "controls", and where
// its window was (desktop coordinates, logical px; placed false: the window system chose, e.g. Wayland). Kept in
// <user data>/panels.json, never in ui.json: one desk's monitor coordinates don't travel with a shared interface.
struct PanelPlacement {
    std::string id;
    int x = 0, y = 0, w = 320, h = 480;
    bool placed = false;
};
Json panelPlacementsToJson(const std::vector<PanelPlacement>& panels);
// Ids too long or repeated are dropped, at most 32 panels, sizes clamped to 160..16384.
std::vector<PanelPlacement> panelPlacementsFromJson(const Json& j);
// Whether a display (usable bounds, desktop coordinates) still shows the top of a window placed at x, y: the same
// rule as the main window's (#105), so a panel on a monitor that has gone opens beside the main window instead.
struct DisplayRect {
    int x = 0, y = 0, w = 0, h = 0;
};
bool panelOnDisplays(const PanelPlacement& p, const std::vector<DisplayRect>& displays);

// The pen in a panel window. ImGui's SDL backend reads the system cursor at the start of every frame while it counts
// no mouse button held, and a pen's press never reaches that count (it is no mouse button to SDL here, #95): so a pen
// dragging a scroll bar or a slider had its position put back on the system cursor each frame, and the item was held
// but never moved (a detached My Panel's scroll bar). The panel puts ImGui's mouse back on the pen, as the main
// window does (keepImGuiOnPen), while the pen touches or moved a moment ago; a mouse event hands the pointer back.
struct PanelPen {
    float x = 0.0f, y = 0.0f;
    bool touching = false;
    bool seen = false;
    uint64_t lastNs = 0;
    void note(float px, float py, bool touch, uint64_t nowNs);
    void release() { *this = PanelPen(); }
    bool owns(uint64_t nowNs) const;
};

} // namespace sf
