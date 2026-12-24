// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/PartArray.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/Parts.h"
#include "core/PathStroke.h"
#include "core/Undo.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <deque>

namespace sf {

const char* arrayRuleName(ArrayRule r) {
    switch (r) {
    case ArrayRule::Radial: return "radial";
    case ArrayRule::Linear: return "linear";
    case ArrayRule::Grid: return "grid";
    case ArrayRule::Spiral: return "spiral";
    case ArrayRule::None: break;
    }
    return "none";
}

bool parseArrayRule(const std::string& name, ArrayRule& out) {
    for (ArrayRule r : {ArrayRule::None, ArrayRule::Radial, ArrayRule::Linear, ArrayRule::Grid, ArrayRule::Spiral})
        if (name == arrayRuleName(r)) {
            out = r;
            return true;
        }
    return false;
}

int ArraySpec::items() const {
    switch (rule) {
    case ArrayRule::None: return 1;
    case ArrayRule::Grid: return grid.x * grid.y * grid.z;
    default: return count;
    }
}

namespace {

float finiteOr(float v, float fallback) { return std::isfinite(v) ? v : fallback; }
glm::vec3 finiteOr(const glm::vec3& v, const glm::vec3& fallback) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z) ? v : fallback;
}

glm::vec3 axisVector(int axis) {
    glm::vec3 a(0.0f);
    a[std::clamp(axis, 0, 2)] = 1.0f;
    return a;
}

// Which way the radius moves the ring's centre from the source (see arrayPlacements).
glm::vec3 radiusDirection(int axis) { return axis == 1 ? glm::vec3(-1.0f, 0.0f, 0.0f) : glm::vec3(0.0f, -1.0f, 0.0f); }

glm::mat4 turnAbout(const glm::vec3& centre, const glm::vec3& axis, float degrees) {
    return glm::translate(glm::mat4(1.0f), centre) * glm::rotate(glm::mat4(1.0f), glm::radians(degrees), axis) *
           glm::translate(glm::mat4(1.0f), -centre);
}

Json vecJson(const glm::vec3& v) {
    Json a = Json::array();
    for (int c = 0; c < 3; ++c) a.push(Json(double(v[c])));
    return a;
}

glm::vec3 vecFromJson(const Json& j, const glm::vec3& fallback) {
    if (!j.isArray() || j.size() != 3) return fallback;
    glm::vec3 v;
    for (int c = 0; c < 3; ++c) {
        const double x = j[size_t(c)].asNumber(fallback[c]);
        v[c] = std::isfinite(x) && std::abs(x) < 1e30 ? float(x) : fallback[c]; // (a file's numbers: anything at all)
    }
    return v;
}

} // namespace

void clampArraySpec(ArraySpec& s) {
    const ArraySpec d;
    s.count = std::clamp(s.count, 1, kMaxArrayItems);
    s.axis = std::clamp(s.axis, 0, 2);
    s.center = finiteOr(s.center, d.center);
    s.span = std::clamp(finiteOr(s.span, d.span), 0.0f, 360.0f);
    s.radius = finiteOr(s.radius, d.radius);
    s.offset = finiteOr(s.offset, d.offset);
    s.spacing = finiteOr(s.spacing, d.spacing);
    s.turns = std::clamp(finiteOr(s.turns, d.turns), -64.0f, 64.0f);
    s.rise = finiteOr(s.rise, d.rise);
    for (int c = 0; c < 3; ++c) s.grid[c] = std::clamp(s.grid[c], 1, 64);
    // A grid past the item limit loses rows from its last axes first.
    for (int c = 2; c >= 0; --c) {
        const int others = s.grid.x * s.grid.y * s.grid.z / s.grid[c];
        s.grid[c] = std::max(1, std::min(s.grid[c], kMaxArrayItems / others));
    }
}

std::vector<glm::mat4> arrayPlacements(const ArraySpec& spec) {
    ArraySpec s = spec;
    clampArraySpec(s);
    const int n = s.items();
    std::vector<glm::mat4> out(size_t(n), glm::mat4(1.0f));
    const glm::vec3 axis = axisVector(s.axis);
    const glm::vec3 centre = s.center + s.radius * radiusDirection(s.axis);
    for (int k = 1; k < n; ++k) {
        glm::mat4& m = out[size_t(k)];
        switch (s.rule) {
        case ArrayRule::Radial: {
            // A closed ring spreads the items evenly round it; a part of one puts the last item at the span's end.
            const bool closed = s.span >= 360.0f - 1e-3f;
            const float step = closed ? 360.0f / float(n) : s.span / float(n - 1);
            m = turnAbout(centre, axis, step * float(k));
            break;
        }
        case ArrayRule::Spiral: {
            const float t = float(k) / float(n - 1);
            m = glm::translate(glm::mat4(1.0f), axis * (s.rise * t)) * turnAbout(centre, axis, 360.0f * s.turns * t);
            break;
        }
        case ArrayRule::Linear: m = glm::translate(glm::mat4(1.0f), s.offset * float(k)); break;
        case ArrayRule::Grid: {
            const glm::vec3 cell(float(k % s.grid.x), float(k / s.grid.x % s.grid.y), float(k / (s.grid.x * s.grid.y)));
            m = glm::translate(glm::mat4(1.0f), cell * s.spacing);
            break;
        }
        case ArrayRule::None: break;
        }
    }
    return out;
}

ArraySpec arrayDefaults(const Document& doc, int i, ArrayRule rule) {
    ArraySpec s;
    s.rule = rule;
    if (i < 0 || i >= doc.partCount()) return s;
    const AABB b = doc.partBounds(i);
    if (!b.valid()) return s;
    const glm::vec3 ext = glm::max(b.extent(), glm::vec3(1e-4f));
    const float size = std::max(ext.x, std::max(ext.y, ext.z));
    s.offset = glm::vec3(ext.x * 1.15f, 0.0f, 0.0f);
    s.spacing = ext * 1.15f;
    s.rise = ext.y * 1.15f * s.turns;
    glm::vec3 off = b.center() - s.center; // how far the Part is from the axis
    off[s.axis] = 0.0f;
    if (glm::length(off) < 0.5f * size) s.radius = size;
    return s;
}

int partArrayShownItems(const Document& doc, int i) {
    if (i < 0 || i >= doc.partCount() || !doc.parts[size_t(i)].array.active()) return 1;
    uint64_t left = kMaxArrayTriangles;
    for (int j = 0;; ++j) {
        const ArraySpec& a = doc.parts[size_t(j)].array;
        if (!a.active()) continue;
        const uint64_t tris = std::max<uint64_t>(1, doc.partMesh(j).triangleCount());
        const int shown = 1 + int(std::min<uint64_t>(uint64_t(a.items() - 1), left / tris));
        if (j == i) return shown;
        left -= tris * uint64_t(shown - 1);
    }
}

int partArrayGlassItems(const Document& doc, int i) {
    const int shown = partArrayShownItems(doc, i);
    if (shown <= 1 || !doc.parts[size_t(i)].glass.active()) return shown;
    const uint64_t tris = std::max<uint64_t>(1, doc.partMesh(i).triangleCount());
    const uint64_t byTriangles = std::max<uint64_t>(1, kGlassArrayTriangles / tris);
    return int(std::min<uint64_t>(uint64_t(std::min(shown, kMaxArrayGlassItems)), byTriangles));
}

void noteArrayExport(const Document& doc) {
    int shown = 0, items = 0;
    for (int i = 0; i < doc.partCount(); ++i)
        if (doc.parts[size_t(i)].array.active() && (doc.partCount() == 1 || doc.parts[size_t(i)].visible)) {
            shown += partArrayShownItems(doc, i);
            items += doc.parts[size_t(i)].array.items();
        }
    if (shown < items)
        doc.addNotice(std::to_string(shown) + " of " + std::to_string(items) + " array items exported (triangle limit)");
}

std::vector<glm::mat4> partArrayCopies(const Document& doc, int i) {
    if (i < 0 || i >= doc.partCount()) return {};
    const Part& p = doc.parts[size_t(i)];
    if (!p.array.active()) return {};
    std::vector<glm::mat4> places = arrayPlacements(p.array);
    places.resize(size_t(partArrayShownItems(doc, i)));
    places.erase(places.begin());
    for (glm::mat4& m : places) m = m * p.transform;
    return places;
}

Json arraySpecJson(const ArraySpec& s) {
    Json j = Json::object();
    j.set("rule", arrayRuleName(s.rule));
    j.set("count", double(s.count));
    j.set("axis", std::string(1, char('x' + s.axis)));
    j.set("center", vecJson(s.center));
    j.set("span", double(s.span));
    j.set("radius", double(s.radius));
    j.set("offset", vecJson(s.offset));
    j.set("grid", vecJson(glm::vec3(s.grid)));
    j.set("spacing", vecJson(s.spacing));
    j.set("turns", double(s.turns));
    j.set("rise", double(s.rise));
    return j;
}

ArraySpec arraySpecFromJson(const Json& j) {
    ArraySpec s;
    if (!j.isObject() || !parseArrayRule(j["rule"].asString(), s.rule)) return ArraySpec();
    const ArraySpec d;
    const double count = j["count"].asNumber(d.count);
    s.count = std::isfinite(count) ? int(std::lround(std::clamp(count, 1.0, double(kMaxArrayItems)))) : d.count;
    const std::string axis = j["axis"].asString();
    s.axis = axis == "x" ? 0 : axis == "z" ? 2 : 1;
    s.center = vecFromJson(j["center"], d.center);
    auto number = [&](const char* key, float fallback) {
        const double x = j[key].asNumber(fallback);
        return std::isfinite(x) && std::abs(x) < 1e30 ? float(x) : fallback;
    };
    s.span = number("span", d.span);
    s.radius = number("radius", d.radius);
    s.offset = vecFromJson(j["offset"], d.offset);
    const glm::vec3 g = vecFromJson(j["grid"], glm::vec3(d.grid));
    s.grid = glm::ivec3(int(std::lround(std::clamp(g.x, 1.0f, 64.0f))), int(std::lround(std::clamp(g.y, 1.0f, 64.0f))),
                        int(std::lround(std::clamp(g.z, 1.0f, 64.0f))));
    s.spacing = vecFromJson(j["spacing"], d.spacing);
    s.turns = number("turns", d.turns);
    s.rise = number("rise", d.rise);
    clampArraySpec(s);
    return s;
}

bool applyPartArray(Document& doc, int i, bool merge, std::string& message) {
    if (i < 0 || i >= doc.partCount()) {
        message = "No such Part";
        return false;
    }
    const std::string name = doc.parts[size_t(i)].name;
    if (!doc.parts[size_t(i)].array.active()) {
        message = name + " has no array";
        return false;
    }
    const std::vector<glm::mat4> places = arrayPlacements(doc.parts[size_t(i)].array);
    const int copies = int(places.size()) - 1;
    if (const int shown = partArrayShownItems(doc, i); shown < int(places.size())) {
        message = "The copies would pass " + std::to_string(kMaxArrayTriangles / 1'000'000) + "M triangles (" +
                  std::to_string(shown) + " of " + std::to_string(places.size()) + " items shown): lower the count";
        return false;
    }
    if (merge) {
        if (doc.linkCount(i) > 1) {
            message = name + " is linked to other Parts: Make Unique first, or apply the array as Parts";
            return false;
        }
        if (const uint64_t tris = uint64_t(doc.partMesh(i).triangleCount()) * places.size(); tris > kMaxArrayMergeTriangles) {
            message = "Merging would make " + std::to_string(tris) + " triangles (more than " +
                      std::to_string(kMaxArrayMergeTriangles / 1'000'000) + "M): apply the array as Parts instead (they share one mesh)";
            return false;
        }
        doc.selectPart(i);
        // Each copy in the Part's own space (its transform stays as it is): inverse(transform) * place * transform.
        const glm::mat4 t = doc.parts[size_t(i)].transform, inv = glm::inverse(t);
        std::deque<Mesh> placed;
        std::vector<const Mesh*> meshes{&doc.mesh};
        for (int k = 1; k <= copies; ++k) meshes.push_back(&placed.emplace_back(placedMesh(doc.mesh, inv * places[size_t(k)] * t)));
        Mesh merged = mergeMeshes(meshes);
        UndoBatchScope batch; // (one step: the mesh and the array come back together)
        doc.replaceMeshUndoable(std::move(merged), "Apply Array");
        doc.setPartArray(i, ArraySpec(), "Apply Array");
        message = "Merged " + std::to_string(copies + 1) + " items into " + name + " (" +
                  std::to_string(doc.mesh.triangleCount()) + " triangles)";
        return true;
    }
    UndoBatchScope batch;
    const Part& src = doc.parts[size_t(i)];
    const glm::mat4 t = src.transform;
    for (int k = 1; k <= copies; ++k) {
        const int at = doc.addLink(i, name + " " + std::to_string(k + 1), places[size_t(k)] * t, i + k);
        Part& p = doc.parts[size_t(at)];
        const Part& from = doc.parts[size_t(i)];
        p.visible = from.visible;
        p.shading = from.shading;
        p.litsphere = from.litsphere;
        p.setMaterialSet(from.materialSet());
        p.boolean = from.boolean;
        p.folder = from.folder;
        p.ai = from.ai;
        UndoRecord r; // (as Linked Duplicate: undo takes the Part away again)
        r.label = "Apply Array";
        r.part = std::make_shared<PartStep>();
        r.part->id = p.id;
        r.part->at = at;
        doc.partUndo(i).push(std::move(r));
    }
    doc.setPartArray(i, ArraySpec(), "Apply Array");
    message = "Applied the array: " + std::to_string(copies) + " linked Part" + (copies == 1 ? "" : "s") + " after " + name;
    return true;
}

namespace {

int targetPart(const Document& doc, const Args& a) {
    if (a.contains("name")) return doc.findPart(argString(a, "name"));
    if (a.contains("index")) {
        const int i = int(argNumber(a, "index", -1));
        return i >= 0 && i < doc.partCount() ? i : -1;
    }
    return doc.activePart;
}

CommandResult notFound(const Args& a) {
    return {false, a.contains("name") ? "No Part named '" + argString(a, "name") + "'" : std::string("No such Part")};
}

std::string describe(const ArraySpec& s) {
    auto num = [](float v) {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%g", double(v));
        return std::string(buf);
    };
    auto vec = [&](const glm::vec3& v) { return num(v.x) + "," + num(v.y) + "," + num(v.z); };
    const std::string axis(1, char('X' + s.axis));
    switch (s.rule) {
    case ArrayRule::Radial:
        return "Radial, " + std::to_string(s.count) + " items about " + axis + " through " + vec(s.center) + ", span " +
               num(s.span) + " deg, radius " + num(s.radius);
    case ArrayRule::Linear: return "Linear, " + std::to_string(s.count) + " items, offset " + vec(s.offset);
    case ArrayRule::Grid:
        return "Grid, " + std::to_string(s.grid.x) + "x" + std::to_string(s.grid.y) + "x" + std::to_string(s.grid.z) +
               ", spacing " + vec(s.spacing);
    case ArrayRule::Spiral:
        return "Spiral, " + std::to_string(s.count) + " items about " + axis + " through " + vec(s.center) + ", " +
               num(s.turns) + " turns, rise " + num(s.rise) + ", radius " + num(s.radius);
    case ArrayRule::None: break;
    }
    return "no array";
}

} // namespace

void registerPartArrayCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;
    const ParamSpec indexParam{"index", T::Number, "Part index (0 = top of the list). Default: the active one.", false};
    const ParamSpec nameParam{"name", T::String, "Part name (instead of index).", false};

    reg.add({"part_array",
             "Array: show the Part as copies placed by a rule, live (sculpting the Part changes every copy; the copies "
             "share its one GPU mesh). Settings not given keep their current values (or the defaults). Undoable; "
             "part_array_apply makes them real Parts, part_array_remove takes the array away.",
             {indexParam, nameParam,
              {"rule", T::String, "radial (a ring about an axis), linear (a row), grid, spiral, or none.", false},
              {"count", T::Number, "Items, the Part itself included (radial, linear, spiral; 1-1024). Default 6.", false},
              {"axis", T::String, "x, y or z: what radial and spiral turn about. Default y.", false},
              {"center", T::String, "A point on that axis, x,y,z in scene units. Default the scene origin.", false},
              {"span", T::Number, "Radial: degrees the items spread over (360 = a closed ring). Default 360.", false},
              {"radius", T::Number, "Radial, spiral: moves the ring's centre this far from the Part, widening the ring.", false},
              {"offset", T::String, "Linear: x,y,z from one item to the next.", false},
              {"grid", T::String, "Grid: items along x,y,z (each 1-64), e.g. 3,1,3.", false},
              {"spacing", T::String, "Grid: x,y,z from one item to the next.", false},
              {"turns", T::Number, "Spiral: whole turns from the first item to the last.", false},
              {"rise", T::Number, "Spiral: distance from the first item to the last along the axis.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int i = targetPart(doc, a);
                 if (i < 0) return notFound(a);
                 ArraySpec s = doc.parts[size_t(i)].array;
                 ArrayRule rule = s.rule == ArrayRule::None ? ArrayRule::Radial : s.rule;
                 if (a.contains("rule") && !parseArrayRule(argString(a, "rule"), rule))
                     return {false, "Unknown rule '" + argString(a, "rule") + "' (radial, linear, grid, spiral, none)"};
                 // A new array starts from settings sized to the Part; changing the rule keeps the others.
                 if (s.rule == ArrayRule::None) s = arrayDefaults(doc, i, rule);
                 s.rule = rule;
                 if (a.contains("count")) {
                     const double n = argNumber(a, "count", s.count);
                     if (!std::isfinite(n)) return {false, "Bad count"};
                     s.count = int(std::lround(std::clamp(n, 1.0, double(kMaxArrayItems))));
                 }
                 if (a.contains("axis")) {
                     const std::string ax = argString(a, "axis");
                     if (ax != "x" && ax != "y" && ax != "z" && ax != "X" && ax != "Y" && ax != "Z")
                         return {false, "Bad axis '" + ax + "' (x, y or z)"};
                     s.axis = std::tolower(ax[0]) - 'x';
                 }
                 auto vec = [&](const char* key, glm::vec3& out) {
                     if (!a.contains(key)) return true;
                     return parseVec3(argString(a, key), out);
                 };
                 glm::vec3 grid(s.grid);
                 for (auto [key, out] : {std::pair<const char*, glm::vec3*>{"center", &s.center}, {"offset", &s.offset},
                                         {"grid", &grid}, {"spacing", &s.spacing}})
                     if (!vec(key, *out)) return {false, std::string("Bad ") + key + " '" + argString(a, key) + "' (expected x,y,z)"};
                 s.grid = glm::ivec3(glm::round(glm::clamp(grid, glm::vec3(1.0f), glm::vec3(64.0f))));
                 if (a.contains("span")) s.span = float(argNumber(a, "span", s.span));
                 if (a.contains("radius")) s.radius = float(argNumber(a, "radius", s.radius));
                 if (a.contains("turns")) s.turns = float(argNumber(a, "turns", s.turns));
                 if (a.contains("rise")) s.rise = float(argNumber(a, "rise", s.rise));
                 clampArraySpec(s);
                 if (doc.partMesh(i).triangleCount() == 0 && s.rule != ArrayRule::None)
                     return {false, doc.parts[size_t(i)].name + " is empty"};
                 doc.setPartArray(i, s, "Array");
                 return {true, doc.parts[size_t(i)].name + ": " + describe(s)};
             }});

    reg.add({"part_array_apply",
             "Apply the Part's array: its copies become linked Parts (one shared mesh, each placed; Make Unique "
             "breaks a link), or with merge=true one mesh in the Part. One undo step.",
             {indexParam, nameParam,
              {"merge", T::Bool, "Merge every item into the Part's mesh instead of making Parts. Default false.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int i = targetPart(doc, a);
                 if (i < 0) return notFound(a);
                 std::string message;
                 const bool ok = applyPartArray(doc, i, argBool(a, "merge", false), message);
                 return {ok, message};
             }});

    reg.add({"part_array_remove", "Take the Part's array away (its copies go; the Part stays). Undoable.",
             {indexParam, nameParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int i = targetPart(doc, a);
                 if (i < 0) return notFound(a);
                 if (doc.parts[size_t(i)].array.rule == ArrayRule::None)
                     return {false, doc.parts[size_t(i)].name + " has no array"};
                 doc.setPartArray(i, ArraySpec(), "Remove Array");
                 return {true, "Removed the array from " + doc.parts[size_t(i)].name};
             }});
}

} // namespace sf
