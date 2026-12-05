// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/CutterPresets.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/PartBoolean.h"
#include "core/Units.h"
#include "io/ObjIO.h"
#include "core/Utf8Path.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <numbers>

namespace sf {

namespace {

constexpr float kTau = 2.0f * std::numbers::pi_v<float>;
constexpr int kRoundSegments = 32; // around a round cutter
constexpr int kEndSegments = 12;   // per half circle of a slot's end
constexpr float kMaxSize = 1.0e6f; // a width from a script or a project file stays below this

using Ring = std::vector<glm::vec2>; // (x, z) of one cross-section, counter-clockwise seen from +Y, like every ring of a cutter

struct Level {
    float y;
    Ring ring;
};

// A closed solid from cross-sections stacked along +Y, every one with the same number of points: the sides join level to
// level, a fan closes each end. Convex cross-sections (a circle, a rectangle, a stadium) only: the fans need that.
Mesh loft(const std::vector<Level>& levels) {
    Mesh m;
    const size_t n = levels.front().ring.size();
    for (const Level& l : levels)
        for (const glm::vec2& p : l.ring) m.positions.push_back({p.x, l.y, p.y});
    auto at = [&](size_t level, size_t k) { return uint32_t(level * n + k % n); };
    auto add = [&](uint32_t a, uint32_t b, uint32_t c, uint32_t group) {
        m.triangles.push_back({a, b, c});
        m.facegroups.push_back(group);
    };
    for (size_t l = 0; l + 1 < levels.size(); ++l)
        for (size_t k = 0; k < n; ++k) {
            add(at(l, k), at(l + 1, k + 1), at(l, k + 1), 2);
            add(at(l, k), at(l + 1, k), at(l + 1, k + 1), 2);
        }
    for (const size_t l : {size_t(0), levels.size() - 1}) { // a fan about each end's middle
        glm::vec3 c(0.0f);
        for (size_t k = 0; k < n; ++k) c += m.positions[at(l, k)];
        c /= float(n);
        const uint32_t centre = uint32_t(m.positions.size());
        m.positions.push_back(c);
        for (size_t k = 0; k < n; ++k) {
            if (l == 0) add(centre, at(l, k), at(l, k + 1), 1); // the floor faces down
            else add(centre, at(l, k + 1), at(l, k), 3);        // the top faces up
        }
    }
    m.rebuildTopology(); // (the view and every tool read the adjacency a Part comes with)
    m.recomputeAllNormals();
    return m;
}

Ring circle(float radius, int segments = kRoundSegments) {
    Ring r;
    for (int k = 0; k < segments; ++k) r.push_back({radius * std::cos(kTau * float(k) / float(segments)),
                                                    radius * std::sin(kTau * float(k) / float(segments))});
    return r;
}

// A rectangle `w` wide (x) and `l` long (z): the corners go counter-clockwise from (+x, +z).
Ring rectangle(float w, float l) {
    return {{w * 0.5f, l * 0.5f}, {-w * 0.5f, l * 0.5f}, {-w * 0.5f, -l * 0.5f}, {w * 0.5f, -l * 0.5f}};
}

// A stadium: `w` wide, `l` long (l >= w), a half circle on each end.
Ring stadium(float w, float l) {
    const float r = w * 0.5f, h = std::max(l - w, 0.0f) * 0.5f;
    Ring ring;
    for (int k = 0; k <= kEndSegments; ++k) {
        const float a = std::numbers::pi_v<float> * float(k) / float(kEndSegments);
        ring.push_back({r * std::cos(a), h + r * std::sin(a)});
    }
    for (int k = 0; k <= kEndSegments; ++k) {
        const float a = std::numbers::pi_v<float> + std::numbers::pi_v<float> * float(k) / float(kEndSegments);
        ring.push_back({r * std::cos(a), -h + r * std::sin(a)});
    }
    return ring;
}

float volumeOf(const Mesh& m) {
    double v = 0.0;
    for (const glm::uvec3& t : m.triangles)
        v += double(glm::dot(m.positions[t.x], glm::cross(m.positions[t.y], m.positions[t.z]))) / 6.0;
    return float(v);
}

const std::vector<CutterPreset> kPresets{
    {"slot", "Rounded slot", "A long pocket with rounded ends", 0.5f, 3.0f},
    {"countersink", "Countersunk hole", "A hole with a conical seat for a screw head", 1.2f, 0.0f},
    {"chamfer_pocket", "Chamfered pocket", "A rectangular pocket with a chamfered rim", 0.5f, 1.5f},
    {"bore", "Cylinder bore", "A round hole that stops inside the model", 2.0f, 0.0f},
    {"groove", "Panel groove", "A narrow groove with a sloped floor, like a panel line", 0.5f, 8.0f},
};

std::string unitText(float sceneUnits, const LengthUnit& unit) { return formatLength(double(sceneUnits), unit); }

bool finitePositive(double v) { return std::isfinite(v) && v > 0.0; }

std::string number(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.4g", v);
    return buf;
}

} // namespace

const std::vector<CutterPreset>& cutterPresets() { return kPresets; }

const CutterPreset* findCutterPreset(std::string_view id) {
    for (const CutterPreset& p : kPresets)
        if (id == p.id) return &p;
    return nullptr;
}

bool makeCutterMesh(std::string_view id, float width, float depth, float length, Mesh& out, CutterDims* dims) {
    const CutterPreset* p = findCutterPreset(id);
    if (!p || !finitePositive(width) || width > kMaxSize) return false;
    if (!(depth >= 0.0f) || !std::isfinite(depth) || depth > kMaxSize) return false;
    if (!(length >= 0.0f) || !std::isfinite(length) || length > kMaxSize) return false;
    const float w = width;
    const float d = depth > 0.0f ? depth : w * p->depth;
    // The long side is never shorter than the width (a shorter one would be a wider cutter turned about).
    const float l = p->length > 0.0f ? std::max(length > 0.0f ? length : w * p->length, w) : w;
    const float over = std::max(w * 0.15f, d * 0.1f); // above the surface: the cut leaves it cleanly
    std::vector<Level> levels;
    if (id == "slot") {
        levels = {{-d, stadium(w, l)}, {over, stadium(w, l)}};
    } else if (id == "bore") {
        levels = {{-d, circle(w * 0.5f)}, {over, circle(w * 0.5f)}};
    } else if (id == "countersink") {
        // The head's diameter is `w`, the shaft's half of it, the seat between them at 45 degrees (and on above the
        // surface). A cutter shallower than the seat is the seat's cone alone.
        const float shaft = w * 0.25f, seat = w * 0.5f - shaft;
        if (d > seat)
            levels = {{-d, circle(shaft)}, {-seat, circle(shaft)}, {0.0f, circle(w * 0.5f)}, {over, circle(w * 0.5f + over)}};
        else
            levels = {{-d, circle(w * 0.5f - d)}, {0.0f, circle(w * 0.5f)}, {over, circle(w * 0.5f + over)}};
    } else if (id == "chamfer_pocket") {
        const float c = std::min(w * 0.12f, d * 0.5f); // the chamfer, 45 degrees
        levels = {{-d, rectangle(w, l)}, {-c, rectangle(w, l)}, {0.0f, rectangle(w + 2 * c, l + 2 * c)},
                  {over, rectangle(w + 2 * (c + over), l + 2 * (c + over))}};
    } else if (id == "groove") {
        // A narrower floor (60%), the walls sloped up to the width at the surface and on above it.
        const float floorW = w * 0.6f;
        const float slope = (w - floorW) * 0.5f / d; // sideways per unit up
        const float topW = w + 2.0f * slope * over;
        levels = {{-d, rectangle(floorW, l)}, {0.0f, rectangle(w, l)}, {over, rectangle(topW, l)}};
    }
    out = loft(levels);
    if (volumeOf(out) < 0.0f) { // (the rings above are counter-clockwise: this is a guard, not a case)
        for (glm::uvec3& t : out.triangles) std::swap(t.y, t.z);
        out.rebuildTopology();
    }
    out.recomputeAllNormals();
    if (dims) *dims = {w, l, d};
    return true;
}

glm::mat3 cutterRotation(glm::vec3 normal, float twistDegrees) {
    normal = glm::length(normal) > 1e-8f && std::isfinite(glm::length(normal)) ? glm::normalize(normal) : glm::vec3(0, 1, 0);
    const glm::vec3 y(0, 1, 0);
    glm::mat3 rot(1.0f);
    const float c = glm::dot(y, normal);
    if (c < -0.9999f) {
        rot = glm::mat3(1, 0, 0, 0, -1, 0, 0, 0, -1); // a half turn about X
    } else if (c < 0.9999f) {
        const glm::vec3 v = glm::cross(y, normal);
        const glm::mat3 k(0, v.z, -v.y, -v.z, 0, v.x, v.y, -v.x, 0);
        rot = glm::mat3(1.0f) + k + k * k * (1.0f / (1.0f + c));
    }
    const float t = glm::radians(twistDegrees);
    if (t != 0.0f) { // about the cutter's own axis first, then onto the normal
        const float cs = std::cos(t), sn = std::sin(t);
        rot = rot * glm::mat3(cs, 0, -sn, 0, 1, 0, sn, 0, cs);
    }
    return rot;
}

float cutterTwistToward(glm::vec3 normal, glm::vec3 direction) {
    // In the cutter's frame (before the twist) the direction is R0^T * d; the long side is +Z and a twist t turns it to (sin t, cos t).
    const glm::vec3 local = glm::transpose(cutterRotation(normal, 0.0f)) * direction;
    if (!std::isfinite(local.x) || !std::isfinite(local.z) || std::hypot(local.x, local.z) < 1e-8f) return 0.0f;
    return glm::degrees(std::atan2(local.x, local.z));
}

Mesh placeCutter(const Mesh& local, const glm::mat3& rotation, glm::vec3 at, float scale) {
    Mesh m = local;
    for (glm::vec3& p : m.positions) p = at + rotation * (p * scale);
    m.recomputeAllNormals();
    return m;
}

namespace {

// A cutter file's mesh: triangles only, its bounding box centre on the origin, its wider horizontal side `width` (0 = as it is).
bool loadCutterFile(const std::string& path, float width, Mesh& out, std::string& error) {
    Mesh raw;
    if (!loadObj(path, raw, error)) return false;
    if (raw.triangleCount() == 0 || raw.vertexCount() == 0) {
        error = path + " has no mesh to cut with";
        return false;
    }
    out = Mesh();
    out.positions = raw.positions;
    out.triangles = raw.triangles;
    out.facegroups.assign(out.triangles.size(), 1u);
    const AABB box = out.bounds();
    const glm::vec3 e = box.extent();
    const float wide = std::max(e.x, e.z);
    if (!(wide > 1e-12f) || !std::isfinite(wide)) {
        error = path + " has no size to scale";
        return false;
    }
    const float scale = width > 0.0f ? width / wide : 1.0f;
    const glm::vec3 centre = box.center();
    for (glm::vec3& p : out.positions) p = (p - centre) * scale;
    out.sanitizeAttributes();
    out.rebuildTopology();
    out.recomputeAllNormals();
    return true;
}

} // namespace

void registerCutterCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;

    reg.add({"cutter_list",
             "List the cutter presets (rounded slot, countersunk hole, chamfered pocket, cylinder bore, panel groove) for "
             "cutter_preset, and the user's own cutters in a folder.",
             {{"folder", T::String, "A folder of saved cutters (.obj files made by cutter_save): they are listed too.", false}},
             [](Document&, const Args& a) -> CommandResult {
                 std::string out = "Cutter presets (cutter_preset preset=<id>):";
                 for (const CutterPreset& p : cutterPresets()) {
                     out += std::string("\n") + p.id + ": " + p.label + ", " + p.tip;
                 }
                 const std::string folder = argString(a, "folder");
                 if (!folder.empty()) {
                     std::error_code ec;
                     std::vector<std::string> files;
                     for (std::filesystem::directory_iterator it(pathFromUtf8(folder), ec), end; !ec && it != end; it.increment(ec)) {
                         if (!it->is_regular_file(ec)) continue;
                         std::string ext = pathToUtf8(it->path().extension());
                         for (char& ch : ext) ch = char(std::tolower(static_cast<unsigned char>(ch)));
                         if (ext == ".obj") files.push_back(pathToUtf8(it->path()));
                     }
                     std::sort(files.begin(), files.end());
                     out += "\nYour cutters (cutter_preset file=<path>): " + std::to_string(files.size());
                     for (const std::string& f : files) out += "\n" + f;
                 }
                 return {true, out};
             }});

    reg.add({"cutter_preset",
             "Add a cutter Part where the surface is: a preset shape (cutter_list) or one of your saved cutters, sized in scene "
             "units, its up (+Y) along the surface normal and its middle on the surface point, set to Subtract in the scene's "
             "Boolean (part_boolean) so the Part below it shows the cut. When no Part takes part in the Boolean yet, the "
             "active Part becomes its base (Add). It becomes the active Part; one undoable step.",
             {{"preset", T::String, "slot, countersink, chamfer_pocket, bore or groove (cutter_list).", false},
              {"file", T::String, "A saved cutter (.obj from cutter_save) instead of a preset; scaled so its width is `size`.", false},
              {"x", T::Number, "Surface point x (default: the middle of the active Part's top).", false},
              {"y", T::Number, "Surface point y.", false},
              {"z", T::Number, "Surface point z.", false},
              {"nx", T::Number, "Surface normal x (default 0).", false},
              {"ny", T::Number, "Surface normal y (default 1).", false},
              {"nz", T::Number, "Surface normal z (default 0).", false},
              {"size", T::Number, "The cutter's width (a round one's diameter) in scene units. Default 6% of the shown Parts' largest side.", false},
              {"depth", T::Number, "How far below the surface, scene units. Default: the preset's own, a multiple of the width.", false},
              {"length", T::Number, "The long side of a slot, pocket or groove, scene units. Default: the preset's own.", false},
              {"twist", T::Number, "Turn about the normal, degrees (default 0).", false},
              {"dx", T::Number, "Lay the long side along this direction (with dy, dz), instead of twist.", false},
              {"dy", T::Number, "Direction y for the long side.", false},
              {"dz", T::Number, "Direction z for the long side.", false},
              {"keep_active", T::Bool, "Leave the Part that was active active (to place several cutters on it in a row). Default false: the new cutter is.", false},
              {"unit", T::String, "mm, cm, m or in: the unit the result's sizes are written in (default mm).", false},
              {"name", T::String, "Name for the new Part (default the preset's).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const std::string preset = argString(a, "preset"), file = argString(a, "file");
                 if (int(!preset.empty()) + int(!file.empty()) != 1) return {false, "Give preset= (see cutter_list) or file="};
                 const CutterPreset* p = preset.empty() ? nullptr : findCutterPreset(preset);
                 if (!preset.empty() && !p) return {false, "Unknown cutter preset '" + preset + "' (cutter_list)"};
                 for (const char* key : {"x", "y", "z", "nx", "ny", "nz", "size", "depth", "length", "twist", "dx", "dy", "dz"})
                     if (a.contains(key) && !std::isfinite(argNumber(a, key, 0.0))) return {false, std::string(key) + " must be a number"};
                 if (a.contains("size") && !finitePositive(argNumber(a, "size", 0.0))) return {false, "size is above 0 (scene units)"};
                 for (const char* key : {"depth", "length"})
                     if (a.contains(key) && argNumber(a, key, 0.0) < 0.0) return {false, std::string(key) + " is 0 or more (scene units)"};
                 const LengthUnit* unit = findLengthUnit(argString(a, "unit", "mm"));
                 if (!unit) return {false, "unit is mm, cm, m or in"};
                 if (doc.activePart < 0 || doc.activePart >= doc.partCount()) return {false, "No Part to cut"};
                 const Part& target = doc.parts[size_t(doc.activePart)];

                 // Where: the point and normal given, else the middle of the active Part's top.
                 AABB scene = doc.visibleBounds();
                 const AABB own = doc.partBounds(doc.activePart);
                 glm::vec3 at(0.0f);
                 if (a.contains("x") || a.contains("y") || a.contains("z"))
                     at = {float(argNumber(a, "x", 0.0)), float(argNumber(a, "y", 0.0)), float(argNumber(a, "z", 0.0))};
                 else if (own.valid()) at = {own.center().x, own.max.y, own.center().z};
                 const glm::vec3 normal(float(argNumber(a, "nx", 0.0)), float(argNumber(a, "ny", 1.0)), float(argNumber(a, "nz", 0.0)));
                 float extent = 0.0f;
                 if (scene.valid()) extent = std::max({scene.extent().x, scene.extent().y, scene.extent().z});
                 const float width = a.contains("size") ? float(argNumber(a, "size", 0.0)) : (extent > 0.0f ? extent * 0.06f : 0.1f);
                 if (width > kMaxSize) return {false, "size is too large"};

                 Mesh local;
                 CutterDims dims;
                 std::string label;
                 if (p) {
                     label = p->label;
                     if (!makeCutterMesh(preset, width, float(argNumber(a, "depth", 0.0)), float(argNumber(a, "length", 0.0)), local, &dims))
                         return {false, "Can't make that cutter"};
                 } else {
                     std::string error;
                     if (!loadCutterFile(file, width, local, error)) return {false, error};
                     const glm::vec3 e = local.bounds().extent();
                     dims = {std::min(e.x, e.z), std::max(e.x, e.z), e.y};
                     label = pathToUtf8(pathFromUtf8(file).stem());
                 }
                 float twist = float(argNumber(a, "twist", 0.0));
                 if (a.contains("dx") || a.contains("dy") || a.contains("dz")) // its long side along a direction (a drag on the surface)
                     twist = cutterTwistToward(normal, {float(argNumber(a, "dx", 0.0)), float(argNumber(a, "dy", 0.0)), float(argNumber(a, "dz", 0.0))});
                 Mesh cutter = placeCutter(local, cutterRotation(normal, twist), at, 1.0f);
                 std::string name = argString(a, "name", label);
                 if (name.empty()) name = label;

                 // The base: with nothing taking part yet, the active Part is it.
                 std::string baseNote;
                 if (booleanPartIndices(doc).empty() && target.visible && doc.partMesh(doc.activePart).triangleCount() > 0) {
                     doc.parts[size_t(doc.activePart)].boolean = PartBoolean::Add;
                     baseNote = "; " + doc.parts[size_t(doc.activePart)].name + " is the base (Add)";
                 }
                 const glm::mat4 place = target.transform; // a moved Part: the cutter sits where it was put
                 const uint32_t folder = target.folder, targetId = target.id; // (copied: addPart can move the list)
                 // One undo step takes the cutter away again (the base's Add stays: it is only a mark). It goes in the history of the
                 // Part that is active afterwards: the base's with keep_active, else the cutter's own, as Make Boolean Mesh does.
                 const bool keep = argBool(a, "keep_active", false);
                 const int index = doc.addPart(std::move(cutter), name, false);
                 if (!keep) doc.selectPart(index);
                 Part& added = doc.parts[size_t(index)];
                 added.boolean = PartBoolean::Subtract;
                 added.transform = place;
                 added.folder = folder;
                 auto step = std::make_shared<PartStep>();
                 step->id = added.id;
                 step->at = index;
                 step->returnTo = targetId;
                 UndoRecord record;
                 record.label = "Add cutter";
                 record.part = std::move(step);
                 doc.undo.push(std::move(record));
                 doc.modified = true;
                 std::string text = "Added " + added.name + " (Subtract): " + unitText(dims.width, *unit);
                 if (dims.length > dims.width * 1.001f) text += " x " + unitText(dims.length, *unit);
                 text += ", " + unitText(dims.depth, *unit) + " deep" + baseNote;
                 return {true, text};
             }});

    reg.add({"cutter_save",
             "Save the active Part as one of your own cutters: a .obj file, its bounding box centre on the origin, in the "
             "Library's Cutters folder (or any path). cutter_preset file=<path> places it later, scaled to a size.",
             {{"path", T::String, "File to write (.obj, UTF-8).", true},
              {"overwrite", T::Bool, "Replace a file that is there (default false).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const std::string path = argString(a, "path");
                 if (path.empty()) return {false, "Give path="};
                 std::string ext = pathToUtf8(pathFromUtf8(path).extension());
                 for (char& ch : ext) ch = char(std::tolower(static_cast<unsigned char>(ch)));
                 if (ext != ".obj") return {false, "A cutter is saved as a .obj file"};
                 if (doc.activePart < 0 || doc.activePart >= doc.partCount()) return {false, "No Part to save"};
                 const Mesh& source = doc.partMesh(doc.activePart);
                 if (source.triangleCount() == 0) return {false, "The active Part has no mesh"};
                 std::error_code ec;
                 if (!argBool(a, "overwrite", false) && std::filesystem::exists(pathFromUtf8(path), ec))
                     return {false, path + " is there already: pick another name (overwrite=true replaces it)"};
                 Mesh m;
                 m.positions = source.positions;
                 m.triangles = source.triangles;
                 if (source.hasQuads()) m.quadPartners = source.quadPartners;
                 m.facegroups.assign(m.triangles.size(), 1u);
                 m.sanitizeAttributes();
                 const glm::vec3 centre = m.bounds().center();
                 for (glm::vec3& p : m.positions) p -= centre;
                 std::filesystem::create_directories(pathFromUtf8(path).parent_path(), ec);
                 std::string error;
                 if (!saveObj(path, m, error)) return {false, error};
                 return {true, "Saved cutter " + path + " (" + number(double(m.triangleCount())) + " triangles)"};
             }});
}

} // namespace sf
