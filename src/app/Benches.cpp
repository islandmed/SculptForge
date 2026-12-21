// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/Benches.h"

#include <IconsLucide.h>

#include <algorithm>
#include <filesystem>
#include <fstream>

namespace sf {

const BenchDef* builtinBenches(int& count) {
    static const BenchDef kBenches[] = {
        {"sculpt", "Sculpt", ICON_LC_HAND, "Shape the model: brushes, Parts, layers, remesh and masking.", "sculpt"},
        {"paint", "Paint", ICON_LC_PAINTBRUSH, "Colour the model: Paint mode, the colour, paint layers and textures.", "paint"},
        {"pose", "Pose", ICON_LC_PERSON_STANDING, "Pose and reshape: the gizmo, masks, Reshape and Morph.", "sculpt"},
        {"topology", "Topology", ICON_LC_HEXAGON, "Rebuild the surface: remesh, Quad Remesh, polygons and face groups.", "sculpt"},
        {"render", "Render", ICON_LC_CAMERA, "Show it off: materials, lighting, the background, turntable and export.", ""},
    };
    count = int(std::size(kBenches));
    return kBenches;
}

const BenchDef* findBuiltinBench(const std::string& id) {
    int n = 0;
    const BenchDef* list = builtinBenches(n);
    for (int i = 0; i < n; ++i)
        if (id == list[i].id) return &list[i];
    return nullptr;
}

const std::vector<std::string>& beginnerSculptSections() {
    static const std::vector<std::string> kList = {"tool.part",     "tool.layers",      "tool.geometry", "tool.remesh",
                                                   "tool.masking",  "tool.visibility", "tool.deformation"};
    return kList;
}

// What belongs to the person, not to a Bench: it follows them from Bench to Bench.
void keepPersonalLayout(UiLayout& l, const UiLayout& keep) {
    l.shelvesVisible = keep.shelvesVisible;
    l.focusMode = keep.focusMode;
    l.focusHintSeen = keep.focusHintSeen;
    l.paletteBarVisible = keep.paletteBarVisible;
    l.leftHanded = keep.leftHanded;
    l.leftTrayWidth = keep.leftTrayWidth;
    l.rightTrayWidth = keep.rightTrayWidth;
    l.leftShelfWidth = keep.leftShelfWidth;
    l.sheetStep = keep.sheetStep;
    l.myPanel = keep.myPanel;
    l.consoleOpen = keep.consoleOpen;
    l.consoleHeight = keep.consoleHeight;
    l.libraryOpen = keep.libraryOpen;
    l.libraryRows = keep.libraryRows;
    l.libraryTile = keep.libraryTile;
    l.libraryTab = keep.libraryTab;
    l.libraryBottom = keep.libraryBottom;
    l.brushIds = keep.brushIds;
    l.shelfTiles = keep.shelfTiles;
    l.customize = keep.customize;
}

namespace {

std::vector<std::string> symmetry() {
    return {"transform.symmetry_x", "transform.symmetry_y", "transform.symmetry_z", "transform.symmetry_radial"};
}

void append(std::vector<std::string>& to, const std::vector<std::string>& more) { to.insert(to.end(), more.begin(), more.end()); }

} // namespace

UiLayout builtinBenchLayout(const std::string& id, int shellLayout, const UiLayout& keep, bool beginner, bool pins2027) {
    UiLayout l = standardLayout(shellLayout);
    keepPersonalLayout(l, keep);
    l.leftTrayOpen = false;
    l.rightTrayOpen = true;
    if (id == "paint") {
        l.topShelf = {"draw.sculpt", "draw.paint", "sep", "draw.rgb", "draw.paint_vertex", "draw.paint_texture", "draw.new_texture", "sep",
                      "widget.draw_size", "widget.strength", "sep"};
        append(l.topShelf, symmetry());
        l.rightTray = {"color", "tool"};
        l.toolSections = {"tool.part", "tool.paint_layers", "tool.texture", "tool.masking", "tool.visibility", "tool.bake"};
        if (pins2027) l.toolSections = {"tool.part", "tool.paint_layers", "tool.texture", "tool.masking", "tool.bake"};
        l.openSubpalettes = {"tool.paint_layers"};
        l.bottomShelf = {"brush.paint", "brush.smooth", "widget.add_brush"};
    } else if (id == "pose") {
        l.topShelf = {"tool.draw", "tool.move", "tool.scale", "tool.rotate", "tool.gizmo_all", "sep", "transform.set_local_axes",
                      "transform.reset_local_axes", "sep", "widget.draw_size", "widget.strength", "sep"};
        append(l.topShelf, symmetry());
        l.leftShelf = {"widget.tile.brush", "widget.tile.stroke", "stroke.popup"}; // (no alpha or material: posing, not detailing)
        l.rightTray = {"tool", "transform"};
        l.toolSections = {"tool.part",       "tool.masking",       "tool.stored_masks", "tool.deformation",
                          "tool.morph",      "tool.selection_sets", "tool.layers",       "tool.visibility"};
        l.openSubpalettes = {"tool.part", "tool.masking"}; // (Parts holds Pose all Parts)
        l.bottomShelf = {"brush.move", "brush.kelvingrab", "brush.kelvintwist", "brush.nudge", "brush.smooth", "brush.morph",
                         "widget.add_brush"};
    } else if (id == "topology") {
        l.topShelf = {"draw.sculpt", "sep", "geometry.quick_remesh", "geometry.remesh", "sep", "draw.dynamic", "widget.dyntopo_detail", "sep",
                      "widget.draw_size", "widget.strength", "sep"};
        append(l.topShelf, symmetry());
        l.rightTray = {"tool"};
        l.toolSections = {"tool.part", "tool.remesh", "tool.geometry", "tool.polygon", "tool.facegroups", "tool.cut", "tool.tube",
                          "tool.visibility"};
        if (pins2027) l.toolSections = {"tool.part", "tool.remesh", "tool.geometry", "tool.polygon", "tool.facegroups", "tool.cut"};
        l.openSubpalettes = {"tool.remesh"};
        l.bottomShelf = {"brush.facegroup", "brush.smooth", "brush.flatten", "brush.move", "widget.add_brush"};
    } else if (id == "render") {
        l.topShelf = {"view.shading_lit_sphere", "view.shading_pbr", "view.unlit", "sep", "view.background_flat", "view.background_gradient",
                      "sep", "view.turntable", "view.floor_grid", "view.flat_shading"};
        l.leftShelf = {"widget.tile.material", "widget.color"};
        l.rightTray = {"material", "render", "tool"};
        l.toolSections = {"tool.part", "tool.display", "tool.bake", "tool.export"};
        l.openSubpalettes = {};
        l.bottomShelf = {}; // no brushes on this Bench: the canvas takes the room
    } else if (pins2027) { // the 2027 right panel pins what sculpting needs; All tools has the rest
        l.toolSections = {"tool.part", "tool.masking", "tool.visibility", "tool.deformation", "tool.layers"};
    } else if (beginner) { // sculpt, a new install
        l.toolSections = beginnerSculptSections();
    }
    return l;
}

BenchState defaultBenches() {
    BenchState s;
    int n = 0;
    const BenchDef* list = builtinBenches(n);
    for (int i = 0; i < n; ++i) s.benches.push_back({list[i].id, "", list[i].mode, Json()});
    return s;
}

namespace {

std::string cutName(std::string name) {
    if (name.size() > 40) {
        size_t n = 40;
        while (n > 0 && (static_cast<unsigned char>(name[n]) & 0xC0) == 0x80) --n; // (never inside a UTF-8 character)
        name.resize(n);
    }
    name.erase(std::remove_if(name.begin(), name.end(), [](char c) { return static_cast<unsigned char>(c) < 0x20; }), name.end());
    return name;
}

std::string cleanMode(const Json& j, const std::string& fallback) {
    const std::string m = j.isString() ? j.asString() : fallback;
    return m == "paint" || m == "sculpt" ? m : std::string();
}

bool userId(const std::string& id) {
    if (id.size() < 4 || id.size() > 8 || id.rfind("my.", 0) != 0) return false;
    return std::all_of(id.begin() + 3, id.end(), [](char c) { return c >= '0' && c <= '9'; });
}

} // namespace

Json benchesToJson(const BenchState& s) {
    Json j = Json::object();
    j.set("active", s.active);
    Json list = Json::array();
    for (const Bench& b : s.benches) {
        Json e = Json::object();
        e.set("id", b.id);
        if (!b.builtIn()) e.set("name", b.name);
        e.set("mode", b.mode);
        if (b.layout.isObject()) e.set("layout", b.layout);
        list.push(e);
    }
    j.set("list", list);
    return j;
}

BenchState benchesFromJson(const Json& j) {
    BenchState s = defaultBenches();
    if (!j.isObject()) return s;
    s.known = true;
    const Json& list = j["list"];
    size_t users = 0;
    for (size_t i = 0; list.isArray() && i < list.size(); ++i) {
        const Json& e = list[i];
        if (!e.isObject() || !e["id"].isString()) continue;
        const std::string id = e["id"].asString();
        const Json layout = e["layout"].isObject() ? e["layout"] : Json();
        if (const BenchDef* def = findBuiltinBench(id)) {
            for (Bench& b : s.benches)
                if (b.id == id) {
                    b.layout = layout;
                    b.mode = cleanMode(e["mode"], def->mode);
                }
            continue;
        }
        if (!userId(id) || users >= kBenchMax) continue;
        if (std::any_of(s.benches.begin(), s.benches.end(), [&](const Bench& b) { return b.id == id; })) continue;
        std::string name = cutName(e["name"].isString() ? e["name"].asString() : std::string());
        if (name.empty()) name = "My Bench";
        s.benches.push_back({id, name, cleanMode(e["mode"], ""), layout});
        ++users;
    }
    const std::string active = j["active"].isString() ? j["active"].asString() : std::string();
    if (std::any_of(s.benches.begin(), s.benches.end(), [&](const Bench& b) { return b.id == active; })) s.active = active;
    return s;
}

Json benchFileJson(const Bench& b, const std::string& shownName) {
    Json j = Json::object();
    j.set("sculptforgeBench", 1.0);
    j.set("name", cutName(shownName));
    j.set("mode", b.mode);
    if (b.layout.isObject()) j.set("layout", b.layout);
    return j;
}

bool benchFromFile(const Json& j, Bench& out, std::string& error) {
    if (!j.isObject() || j["sculptforgeBench"].asNumber(0.0) < 1.0) {
        error = "Not a SculptForge Bench file";
        return false;
    }
    if (!j["layout"].isObject()) {
        error = "The Bench file has no layout";
        return false;
    }
    out = Bench();
    out.name = cutName(j["name"].isString() ? j["name"].asString() : std::string());
    if (out.name.empty()) out.name = "Shared Bench";
    out.mode = cleanMode(j["mode"], "");
    out.layout = j["layout"];
    return true;
}

bool readBenchFile(const std::string& path, int shellLayout, Bench& out, std::string& error) {
    const std::filesystem::path file(std::u8string(path.begin(), path.end()));
    std::error_code ec;
    const auto size = std::filesystem::file_size(file, ec);
    if (!ec && size > kBenchFileMax) { // (refused unread: a multi-GB file picked by mistake never reaches memory)
        error = path + " is too big for a Bench file";
        return false;
    }
    std::ifstream f(file, std::ios::binary);
    if (!f) {
        error = "Could not read " + path;
        return false;
    }
    std::string text(kBenchFileMax + 1, '\0'); // at most the cap and one byte, whatever the size said (a pipe, a growing file)
    f.read(text.data(), std::streamsize(text.size()));
    text.resize(size_t(f.gcount()));
    if (text.size() > kBenchFileMax) {
        error = path + " is too big for a Bench file";
        return false;
    }
    Json j;
    if (!Json::parseStrict(text, j, error)) { // (a file from elsewhere: repeated keys, hex or nan numbers refused)
        error = path + ": " + error;
        return false;
    }
    if (!benchFromFile(j, out, error)) return false;
    UiLayout check;
    if (!fromJson(out.layout, check, error, shellLayout)) return false;
    out.layout = toAutosaveJson(check);
    return true;
}

std::string newBenchId(const BenchState& s) {
    for (int n = 1;; ++n) {
        const std::string id = "my." + std::to_string(n);
        if (std::none_of(s.benches.begin(), s.benches.end(), [&](const Bench& b) { return b.id == id; })) return id;
    }
}

std::string benchName(const Bench& b) {
    if (const BenchDef* def = findBuiltinBench(b.id)) return def->name;
    return b.name;
}

} // namespace sf
