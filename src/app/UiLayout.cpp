// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/UiLayout.h"

#include "core/LegacyNames.h"

#include <algorithm>
#include <cmath>

namespace sf {

namespace {

Json stringArray(const std::vector<std::string>& v) {
    Json a = Json::array();
    for (const auto& s : v) a.push(s);
    return a;
}

void readStrings(const Json& j, std::vector<std::string>& out) {
    if (!j.isArray()) return;
    out.clear();
    for (size_t i = 0; i < j.size(); ++i)
        if (j[i].isString() && !j[i].asString().empty()) {
            out.push_back(legacy::modernizeId(j[i].asString())); // (a custom brush's name is the user's text)
        }
}

// A stored My Panel cell index: clamped as a double first, so a huge or non-finite value never reaches the int cast (UB).
int clampCellIndex(double v, int maxIndex) {
    if (!std::isfinite(v)) return v > 0.0 ? maxIndex : 0; // (NaN and -inf: 0; +inf: the last)
    return int(std::clamp(v, 0.0, double(maxIndex)));
}

} // namespace

UiLayout standardLayout() {
    // docs/ui-design.md §3: what a classic user expects to find around the canvas.
    UiLayout l;
    l.rightTray = {"tool"};
    l.openSubpalettes = {"tool.part"};
    l.topShelf = {"ui.library",       "sep",           "tool.draw",            "tool.move",           "tool.scale",
                  "tool.rotate",       "tool.gizmo_all",   "sep",           "draw.sculpt",          "draw.paint",          "sep",
                  "draw.raise",         "draw.lower",     "draw.rgb",             "draw.paint_vertex",   "draw.paint_texture",   "draw.new_texture",     "sep",                 "widget.draw_size",
                  "widget.strength",   "row",           "ui.brush_lab",         "draw.front_faces",    "sep",
                  "draw.dynamic",      "widget.dyntopo_detail", "sep",
                  "transform.symmetry_x",   "transform.symmetry_y", "transform.symmetry_z",    "transform.symmetry_radial", "sep",                 "draw.pressure_strength",
                  "draw.pressure_size", "widget.points"};
    l.leftShelf = {"widget.tile.brush", "widget.tile.stroke", "stroke.popup", "widget.tile.alpha", "widget.tile.material",
                   "widget.color"};
    l.rightShelf = {"edit.undo",  "edit.redo",       "sep",
                    "view.frame", "widget.nav.move", "widget.nav.zoom", "widget.nav.rotate", "view.turntable",
                    "view.ortho", "view.floor_grid", "sep",
                    "view.wire", "view.facegroups", "view.mask",       "view.vertexpaint",    "view.micro", "view.flat_shading", "sep",
                    "part.solo", "view.splats"};
    l.bottomShelf = {"brush.standard", "brush.clay",    "brush.clayblock", "brush.sharpcrease", "brush.move",
                     "brush.smooth",   "brush.inflate", "brush.pinch",       "brush.flatten",     "brush.crease",
                     "brush.trim",     "brush.tendril", "brush.layer",     "brush.nudge",       "brush.kelvingrab",
                     "brush.cloth",    "brush.detailclone", "brush.paint",
                     "widget.add_brush"};
    return l;
}

UiLayout standardLayout(int shellLayout) {
    UiLayout l = standardLayout();
    if (shellLayout != 1) return l;
    // The SculptForge layout: one tool row (the mode, the transform tools, add / subtract, the two sliders,
    // dynamic topology, symmetry). Library, Brush Lab, Front, the pressure options and the triangle counts moved to
    // the menus (Sculpt > Draw) and the status bar.
    l.topShelf = {"draw.sculpt",          "draw.paint",           "sep",
                  "tool.draw",            "tool.move",            "tool.scale",           "tool.rotate",       "tool.gizmo_all", "sep",
                  "draw.raise",            "draw.lower",            "draw.rgb",             "draw.paint_vertex", "draw.paint_texture",
                  "draw.new_texture",     "sep",                  "widget.draw_size",     "widget.strength",   "sep",
                  "draw.dynamic",         "widget.dyntopo_detail", "sep",
                  "transform.symmetry_x", "transform.symmetry_y", "transform.symmetry_z", "transform.symmetry_radial"};
    l.rightShelf = {"edit.undo",  "edit.redo",       "sep",
                    "view.frame", "widget.nav.move", "widget.nav.zoom", "widget.nav.rotate", "view.turntable",
                    "view.ortho", "view.floor_grid", "sep",
                    "view.wire", "view.facegroups", "view.mask",       "view.vertexpaint",    "view.micro", "view.flat_shading", "sep",
                    "part.solo", "view.splats"};
    return l;
}

Json toJson(const UiLayout& l) {
    Json j = Json::object();
    j.set("version", double(l.version));
    j.set("shelvesVisible", l.shelvesVisible);
    if (l.shelvesHidden) j.set("shelvesHidden", double(l.shelvesHidden));
    if (l.handleHintSeen) j.set("handleHintSeen", true);
    if (l.sculptHintSeen) j.set("sculptHintSeen", true);
    if (l.focusHintSeen) j.set("focusHintSeen", true);
    j.set("paletteBarVisible", l.paletteBarVisible);
    j.set("leftHanded", l.leftHanded);
    j.set("leftTrayOpen", l.leftTrayOpen);
    j.set("rightTrayOpen", l.rightTrayOpen);
    j.set("leftTrayWidth", double(l.leftTrayWidth));
    j.set("rightTrayWidth", double(l.rightTrayWidth));
    if (l.leftShelfWidth > 0.0f) j.set("leftShelfWidth", double(l.leftShelfWidth));
    if (l.sheetStep == 1) j.set("sheetStep", 1.0);
    j.set("leftTray", stringArray(l.leftTray));
    j.set("rightTray", stringArray(l.rightTray));
    j.set("openSubpalettes", stringArray(l.openSubpalettes));
    if (!l.toolSections.empty()) j.set("toolSections", stringArray(l.toolSections));
    if (!l.myPanel.empty()) j.set("myPanel", stringArray(l.myPanel));
    // My Panel's settings: only what differs from the default, so a panel nobody changed writes exactly what it always did.
    if (l.myPanelFree) j.set("myPanelFree", true);
    if (l.myPanelCell != 1) j.set("myPanelCell", double(l.myPanelCell));
    if (l.myPanelPopup) j.set("myPanelPopup", true);
    if (l.myPanelW > 0.0f && l.myPanelH > 0.0f) {
        Json size = Json::array();
        size.push(double(l.myPanelW));
        size.push(double(l.myPanelH));
        j.set("myPanelSize", size);
    }
    if (!l.myPanelCells.empty()) {
        Json cells = Json::object();
        for (const auto& [entry, c] : l.myPanelCells) {
            Json at = Json::array();
            at.push(double(c.col));
            at.push(double(c.row));
            cells.set(entry, at);
        }
        j.set("myPanelCells", cells);
    }
    j.set("topShelf", stringArray(l.topShelf));
    j.set("leftShelf", stringArray(l.leftShelf));
    j.set("rightShelf", stringArray(l.rightShelf));
    j.set("bottomShelf", stringArray(l.bottomShelf));
    j.set("consoleOpen", l.consoleOpen);
    j.set("consoleHeight", double(l.consoleHeight));
    j.set("libraryOpen", l.libraryOpen);
    j.set("libraryRows", double(l.libraryRows));
    j.set("libraryTile", double(l.libraryTile));
    j.set("libraryTab", l.libraryTab);
    j.set("libraryBottom", l.libraryBottom);
    j.set("shelfTiles", double(l.shelfTiles));
    if (!l.brushIds.empty()) {
        Json ids = Json::object();
        for (const auto& [name, id] : l.brushIds) ids.set(name, id);
        j.set("brushIds", ids);
    }
    return j;
}

float myPanelCellWidth(int size) { return size == 0 ? 96.0f : size == 2 ? 176.0f : 128.0f; }

bool myPanelFullRow(const std::string& entry) {
    const MyPanelEntry e = myPanelEntry(entry);
    return e.section || e.control;
}

namespace {

// What sits in a row (other than `skip`): any entry, and whether one of them takes the whole row.
struct RowUse {
    bool any = false, full = false;
};
RowUse rowUse(const MyPanelCells& cells, int row, const std::string& skip) {
    RowUse u;
    for (const auto& [entry, c] : cells) {
        if (c.row != row || entry == skip) continue;
        u.any = true;
        u.full = u.full || myPanelFullRow(entry);
    }
    return u;
}
bool cellFree(const MyPanelCells& cells, int col, int row, const std::string& skip) {
    for (const auto& [entry, c] : cells)
        if (entry != skip && c.row == row && c.col == col) return false;
    return true;
}
int lastRow(const MyPanelCells& cells) {
    int r = -1;
    for (const auto& [entry, c] : cells) r = std::max(r, c.row);
    return r;
}

} // namespace

void myPanelAssignCells(const std::vector<std::string>& entries, MyPanelCells& cells, int cols) {
    cols = std::clamp(cols, 1, kMyPanelMaxCol + 1);
    const bool fresh = cells.empty();
    int row = 0, col = 0; // (the stack's own line, for a panel with no cells yet)
    for (const std::string& entry : entries) {
        if (cells.count(entry)) continue;
        MyPanelCell c;
        if (fresh) {
            if (myPanelFullRow(entry)) {
                if (col > 0) ++row, col = 0;
                c = {0, row++};
            } else {
                if (col >= cols) ++row, col = 0;
                c = {col++, row};
            }
        } else if (myPanelFullRow(entry)) {
            c = {0, lastRow(cells) + 1};
        } else {
            bool found = false;
            for (int r = 0; r <= kMyPanelMaxRow && !found; ++r) {
                if (rowUse(cells, r, entry).full) continue;
                for (int k = 0; k < cols && !found; ++k)
                    if (cellFree(cells, k, r, entry)) c = {k, r}, found = true;
            }
            if (!found) c = {0, lastRow(cells) + 1};
        }
        c.row = std::min(c.row, kMyPanelMaxRow);
        cells[entry] = c;
    }
}

bool myPanelPlaceCell(const std::vector<std::string>& entries, MyPanelCells& cells, const std::string& entry, int col, int row, int cols) {
    (void)entries;
    cols = std::clamp(cols, 1, kMyPanelMaxCol + 1);
    col = std::clamp(col, 0, cols - 1);
    row = std::clamp(row, 0, kMyPanelMaxRow);
    MyPanelCells next = cells;
    const auto old = next.find(entry);
    const bool had = old != next.end();
    const MyPanelCell from = had ? old->second : MyPanelCell{};
    if (had) next.erase(entry);
    // A new row at `at`: everything from there down moves one row.
    auto insertRow = [&](int at) {
        if (lastRow(next) + 1 > kMyPanelMaxRow) return false;
        for (auto& [e, c] : next)
            if (c.row >= at) ++c.row;
        return true;
    };
    const RowUse use = rowUse(next, row, entry);
    MyPanelCell to{col, row};
    if (myPanelFullRow(entry)) {
        to.col = 0;
        if (use.any && !insertRow(row)) return false;
    } else if (use.full) {
        if (!insertRow(row)) return false;
    } else if (!cellFree(next, col, row, entry)) {
        std::string occupant;
        for (const auto& [e, c] : next)
            if (c.row == row && c.col == col) occupant = e;
        if (had && !myPanelFullRow(occupant) && !(from.row == row && from.col == col)) {
            next[occupant] = from; // (a swap)
        } else {
            int free = -1;
            for (int k = col + 1; k < cols && free < 0; ++k)
                if (cellFree(next, k, row, entry)) free = k;
            for (int k = col - 1; k >= 0 && free < 0; --k)
                if (cellFree(next, k, row, entry)) free = k;
            if (free >= 0) next[occupant].col = free;
            else if (!insertRow(row)) return false;
        }
    }
    next[entry] = to;
    cells = std::move(next);
    return true;
}

void myPanelCloseGaps(MyPanelCells& cells) {
    std::vector<int> rows;
    for (const auto& [e, c] : cells) rows.push_back(c.row);
    std::sort(rows.begin(), rows.end());
    rows.erase(std::unique(rows.begin(), rows.end()), rows.end());
    for (auto& [e, c] : cells) c.row = int(std::lower_bound(rows.begin(), rows.end(), c.row) - rows.begin());
}

std::vector<std::string> myPanelGridOrder(const std::vector<std::string>& entries, const MyPanelCells& cells) {
    std::vector<std::string> placed, loose;
    for (const std::string& e : entries) (cells.count(e) ? placed : loose).push_back(e);
    std::stable_sort(placed.begin(), placed.end(), [&](const std::string& a, const std::string& b) {
        const MyPanelCell &x = cells.at(a), &y = cells.at(b);
        return x.row != y.row ? x.row < y.row : x.col < y.col;
    });
    placed.insert(placed.end(), loose.begin(), loose.end());
    return placed;
}

MyPanelEntry myPanelEntry(const std::string& entry) {
    MyPanelEntry e;
    if (entry.rfind("action:", 0) == 0) e.section = false, e.id = entry.substr(7);
    else if (entry.rfind("section:", 0) == 0) e.section = true, e.id = entry.substr(8);
    else if (entry.rfind("control:", 0) == 0) { // a scope, a slash, a key: both non-empty
        const std::string rest = entry.substr(8);
        const size_t slash = rest.find('/');
        if (slash != std::string::npos && slash > 0 && slash + 1 < rest.size()) e.control = true, e.id = rest;
    }
    return e;
}

std::string myPanelControlEntry(const std::string& scope, const std::string& key) {
    if (scope.empty() || key.empty() || scope.find('/') != std::string::npos) return {};
    return "control:" + scope + "/" + key;
}

bool pointerOverPanelWindow(float lastX, float lastY, int mainX, int mainY, float desktopX, float desktopY, int px, int py, int pw, int ph) {
    if (px == 0 && py == 0 && mainX == 0 && mainY == 0) return false;
    const auto inside = [&](float gx, float gy) { return gx >= float(px) && gx < float(px + pw) && gy >= float(py) && gy < float(py + ph); };
    const bool known = lastX > -1.0e8f && lastY > -1.0e8f;
    return (known && inside(float(mainX) + lastX, float(mainY) + lastY)) || inside(desktopX, desktopY);
}

bool shelfEmpty(const std::vector<std::string>& items) {
    return std::all_of(items.begin(), items.end(), [](const std::string& id) { return id == "sep" || id == "row"; });
}

UiLayoutPair layoutsFromUiJson(const Json& ui) {
    UiLayoutPair p;
    if (!ui.isObject()) return p;
    if (ui["layout"].isObject()) p.current = ui["layout"];
    if (ui.has("layoutSaved")) p.saved = ui["layoutSaved"].isObject() ? ui["layoutSaved"] : Json();
    else p.saved = p.current; // before the autosave: the one layout was the saved one
    return p;
}

void layoutsToUiJson(Json& ui, const Json& current, const Json& saved) {
    if (current.isObject()) ui.set("layout", current);
    ui.set("layoutSaved", saved.isObject() ? saved : Json());
}

Json toAutosaveJson(UiLayout l) {
    l.consoleOpen = false;
    l.libraryOpen = false;
    l.customize = false;
    return toJson(l);
}

bool fromJson(const Json& j, UiLayout& l, std::string& error, int shellLayout) {
    if (!j.isObject()) {
        error = "The UI configuration is not a JSON object";
        return false;
    }
    UiLayout out = standardLayout(shellLayout);
    auto flag = [&](const char* key, bool& v) { v = j[key].asBool(v); };
    auto number = [&](const char* key, float& v) { v = float(j[key].asNumber(v)); };
    flag("shelvesVisible", out.shelvesVisible);
    out.shelvesHidden = int(j["shelvesHidden"].asNumber(0.0)) & 15;
    out.handleHintSeen = j["handleHintSeen"].asBool(false);
    out.sculptHintSeen = j["sculptHintSeen"].asBool(false);
    out.focusHintSeen = j["focusHintSeen"].asBool(false);
    flag("paletteBarVisible", out.paletteBarVisible);
    flag("leftHanded", out.leftHanded);
    flag("leftTrayOpen", out.leftTrayOpen);
    flag("rightTrayOpen", out.rightTrayOpen);
    number("leftTrayWidth", out.leftTrayWidth);
    number("rightTrayWidth", out.rightTrayWidth);
    number("leftShelfWidth", out.leftShelfWidth);
    if (!(out.leftShelfWidth >= 0.0f) || !std::isfinite(out.leftShelfWidth)) out.leftShelfWidth = 0.0f;
    out.sheetStep = j["sheetStep"].asNumber(2.0) == 1.0 ? 1 : 2; // (anything else, a number out of range or a string: Full)
    readStrings(j["leftTray"], out.leftTray);
    readStrings(j["rightTray"], out.rightTray);
    readStrings(j["openSubpalettes"], out.openSubpalettes);
    readStrings(j["toolSections"], out.toolSections);
    if (out.toolSections.size() > 64) out.toolSections.resize(64);
    readStrings(j["myPanel"], out.myPanel);
    // Only well-formed entries, no repeats, at most kMyPanelMax (a hand-edited or shared file).
    {
        std::vector<std::string> kept;
        for (const std::string& e : out.myPanel)
            if (myPanelEntry(e).valid() && e.size() < 96 && std::find(kept.begin(), kept.end(), e) == kept.end() &&
                kept.size() < kMyPanelMax)
                kept.push_back(e);
        out.myPanel = std::move(kept);
    }
    // My Panel's settings (a file from before them has none: stacked, medium buttons, a window, sized by what it holds).
    out.myPanelFree = j["myPanelFree"].asBool(false);
    out.myPanelCell = std::clamp(int(j["myPanelCell"].asNumber(1.0)), 0, 2);
    out.myPanelPopup = j["myPanelPopup"].asBool(false);
    if (const Json& size = j["myPanelSize"]; size.isArray() && size.size() == 2) {
        const double w = size[0].asNumber(0.0), h = size[1].asNumber(0.0);
        if (std::isfinite(w) && std::isfinite(h) && w >= 120.0 && h >= 60.0) {
            out.myPanelW = float(std::min(w, 4000.0));
            out.myPanelH = float(std::min(h, 4000.0));
        }
    }
    if (const Json& cells = j["myPanelCells"]; cells.isObject()) {
        for (const auto& [entry, at] : cells.members()) {
            if (!at.isArray() || at.size() != 2 || !at[0].isNumber() || !at[1].isNumber()) continue;
            if (std::find(out.myPanel.begin(), out.myPanel.end(), entry) == out.myPanel.end()) continue; // (an entry that is gone)
            MyPanelCell c;
            c.col = clampCellIndex(at[0].asNumber(0.0), kMyPanelMaxCol);
            c.row = clampCellIndex(at[1].asNumber(0.0), kMyPanelMaxRow);
            out.myPanelCells[entry] = c;
        }
    }
    readStrings(j["topShelf"], out.topShelf);
    // Version 2 (0.8) added Dynamic and its Detail slider: put them into stored top shelves, before symmetry.
    if (int(j["version"].asNumber(1)) < 2 && j["topShelf"].isArray() &&
        std::find(out.topShelf.begin(), out.topShelf.end(), "draw.dynamic") == out.topShelf.end()) {
        const auto at = std::find(out.topShelf.begin(), out.topShelf.end(), "transform.symmetry_x");
        out.topShelf.insert(at, {"draw.dynamic", "widget.dyntopo_detail", "sep"});
    }
    readStrings(j["leftShelf"], out.leftShelf);
    // Version 4 added the stroke popup's button under the Stroke tile: put it into stored left shelves.
    if (int(j["version"].asNumber(1)) < 4 && j["leftShelf"].isArray() &&
        std::find(out.leftShelf.begin(), out.leftShelf.end(), "stroke.popup") == out.leftShelf.end()) {
        const auto tile = std::find(out.leftShelf.begin(), out.leftShelf.end(), "widget.tile.stroke");
        if (tile != out.leftShelf.end()) out.leftShelf.insert(tile + 1, "stroke.popup");
    }
    readStrings(j["rightShelf"], out.rightShelf);
    // Version 3 added Undo and Redo at the top of the right shelf (#43): put them into stored ones.
    if (int(j["version"].asNumber(1)) < 3 && j["rightShelf"].isArray() &&
        std::find(out.rightShelf.begin(), out.rightShelf.end(), "edit.undo") == out.rightShelf.end() &&
        std::find(out.rightShelf.begin(), out.rightShelf.end(), "edit.redo") == out.rightShelf.end())
        out.rightShelf.insert(out.rightShelf.begin(), {"edit.undo", "edit.redo", "sep"});
    // Version 5 added the view toggles (foirgairwolf on Discord): Turntable, Ortho and Floor under Rotate, Flat under
    // Paint, in stored right shelves that still have those neighbours.
    if (int(j["version"].asNumber(1)) < 5 && j["rightShelf"].isArray()) {
        auto has = [&](const char* id) { return std::find(out.rightShelf.begin(), out.rightShelf.end(), id) != out.rightShelf.end(); };
        auto after = [&](const char* anchor, std::initializer_list<const char*> ids) {
            const auto at = std::find(out.rightShelf.begin(), out.rightShelf.end(), anchor);
            if (at == out.rightShelf.end()) return;
            std::vector<std::string> add;
            for (const char* id : ids)
                if (!has(id)) add.push_back(id);
            out.rightShelf.insert(at + 1, add.begin(), add.end());
        };
        after("widget.nav.rotate", {"view.turntable", "view.ortho", "view.floor_grid"});
        after("view.vertexpaint", {"view.flat_shading"});
    }
    // Version 6 added Micro (show or hide a micro level) after Paint in stored right shelves.
    if (int(j["version"].asNumber(1)) < 6 && j["rightShelf"].isArray() &&
        std::find(out.rightShelf.begin(), out.rightShelf.end(), "view.micro") == out.rightShelf.end()) {
        const auto at = std::find(out.rightShelf.begin(), out.rightShelf.end(), "view.vertexpaint");
        if (at != out.rightShelf.end()) out.rightShelf.insert(at + 1, "view.micro");
    }
    readStrings(j["bottomShelf"], out.bottomShelf);
    flag("consoleOpen", out.consoleOpen);
    number("consoleHeight", out.consoleHeight);
    flag("libraryOpen", out.libraryOpen);
    out.libraryRows = int(j["libraryRows"].asNumber(out.libraryRows));
    out.libraryTile = std::clamp(float(j["libraryTile"].asNumber(out.libraryTile)), kLibraryTileMin, kLibraryTileMax);
    if (j["libraryTab"].isString()) out.libraryTab = j["libraryTab"].asString();
    flag("libraryBottom", out.libraryBottom);
    out.shelfTiles = std::clamp(int(j["shelfTiles"].asNumber(out.shelfTiles)), 0, 2);
    if (j["brushIds"].isObject()) // a hand-edited file: short names and ids only, at most 256
        for (const auto& [name, id] : j["brushIds"].members())
            if (id.isString() && !id.asString().empty() && id.asString().size() <= 64 && name.size() <= 64 && out.brushIds.size() < 256)
                out.brushIds[name] = id.asString();
    l = std::move(out);
    return true;
}

Json panelPlacementsToJson(const std::vector<PanelPlacement>& panels) {
    Json list = Json::array();
    for (const PanelPlacement& p : panels) {
        Json e = Json::object();
        e.set("id", p.id);
        e.set("w", double(p.w));
        e.set("h", double(p.h));
        if (p.placed) {
            e.set("x", double(p.x));
            e.set("y", double(p.y));
        }
        list.push(std::move(e));
    }
    Json j = Json::object();
    j.set("version", 1.0);
    j.set("panels", std::move(list));
    return j;
}

std::vector<PanelPlacement> panelPlacementsFromJson(const Json& j) {
    std::vector<PanelPlacement> out;
    const Json& list = j["panels"];
    for (size_t i = 0; i < list.size() && out.size() < 32; ++i) {
        const Json& e = list[i];
        if (!e["id"].isString()) continue;
        PanelPlacement p;
        p.id = e["id"].asString();
        if (p.id.empty() || p.id.size() > 64 ||
            std::any_of(out.begin(), out.end(), [&](const PanelPlacement& q) { return q.id == p.id; }))
            continue;
        p.w = std::clamp(int(e["w"].asNumber(p.w)), 160, 16384);
        p.h = std::clamp(int(e["h"].asNumber(p.h)), 160, 16384);
        if (e["x"].isNumber() && e["y"].isNumber()) {
            p.x = std::clamp(int(e["x"].asNumber()), -100000, 100000);
            p.y = std::clamp(int(e["y"].asNumber()), -100000, 100000);
            p.placed = true;
        }
        out.push_back(std::move(p));
    }
    return out;
}

bool panelOnDisplays(const PanelPlacement& p, const std::vector<DisplayRect>& displays) {
    if (!p.placed) return false;
    return std::any_of(displays.begin(), displays.end(), [&](const DisplayRect& r) {
        return p.x + 100 > r.x && p.x < r.x + r.w - 100 && p.y >= r.y - 10 && p.y < r.y + r.h - 50;
    });
}

void PanelPen::note(float px, float py, bool touch, uint64_t nowNs) {
    x = px;
    y = py;
    touching = touch;
    seen = true;
    lastNs = nowNs;
}

bool PanelPen::owns(uint64_t nowNs) const {
    return seen && (touching || nowNs - lastNs < 1000000000ull);
}

} // namespace sf
