// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/PartRecipes.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/Json.h"
#include "core/Masking.h"
#include "core/Micro.h"
#include "core/PartBoolean.h"
#include "core/Parts.h"
#include "core/Symmetry.h"
#include "core/Undo.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <limits>
#include <list>
#include <locale>
#include <mutex>
#include <optional>
#include <sstream>

#include <glm/gtc/matrix_transform.hpp>

namespace sf {

namespace {
constexpr size_t kKeptMeshes = 48;
constexpr float kRim = 0.01f;                   // the rim of a cut or join, rounded: part of the piece's size
} // namespace

const PartRecipe* findPartRecipe(const std::string& id) {
    for (const PartRecipe& r : partRecipes())
        if (id == r.id) return &r;
    return nullptr;
}

float partMeasure(const PartRecipeUse& use, const PartMeasure& m) {
    const auto it = use.values.find(m.id);
    const float v = it == use.values.end() || !std::isfinite(it->second) ? m.def : it->second;
    return std::clamp(m.min + std::round((v - m.min) / m.step) * m.step, m.min, m.max);
}

std::string partRecipeText(const PartRecipeUse& use) {
    const PartRecipe* r = findPartRecipe(use.id);
    if (!r) return "";
    std::string s = "units(\"mm\")\n";
    for (const PartMeasure& m : r->measures) {
        // Thousandths by hand: printf would write a comma in some languages.
        const long v = std::lround(double(partMeasure(use, m)) * 1000.0);
        char line[64];
        std::snprintf(line, sizeof line, "%s = %ld.%03ld\n", m.id, v / 1000, v % 1000);
        s += *m.unit ? line : std::string(m.id) + " = " + std::to_string(v / 1000) + "\n";
    }
    return s + (use.outline ? r->outline : r->text) + "\n";
}

// --- Built meshes, the last ones kept ---

namespace {
struct Kept {
    std::string text;
    RecipeMesh mesh; // null: it can't be built, `error` says why
    std::string error;
};
std::mutex g_keptMutex;
std::list<Kept> g_kept; // newest first
thread_local int t_builds = 0;

std::optional<Kept> kept(const std::string& text) {
    std::lock_guard<std::mutex> lock(g_keptMutex);
    for (auto it = g_kept.begin(); it != g_kept.end(); ++it)
        if (it->text == text) {
            g_kept.splice(g_kept.begin(), g_kept, it);
            return *it;
        }
    return std::nullopt;
}

RecipeMesh keep(const std::string& text, RecipeMesh mesh, const std::string& error) {
    std::lock_guard<std::mutex> lock(g_keptMutex);
    g_kept.push_front({text, mesh, mesh ? std::string() : error});
    if (g_kept.size() > kKeptMeshes) g_kept.pop_back();
    return mesh;
}

glm::vec3 extentOf(const ExactPartMesh& m) {
    glm::vec3 lo(1e9f), hi(-1e9f);
    for (const glm::vec3& p : m.positions) lo = glm::min(lo, p), hi = glm::max(hi, p);
    return hi - lo;
}
float longest(const glm::vec3& v) { return std::max({v.x, v.y, v.z}); }
} // namespace

bool partRecipeReady(const PartRecipeUse& use) { return kept(partRecipeText(use)).has_value(); }
int partRecipeBuildsHere() { return t_builds; }

void forgetPartRecipesForTest() {
    {
        std::lock_guard<std::mutex> lock(g_keptMutex);
        g_kept.clear();
    }
    forgetExactPartsForTest();
}

RecipeMesh buildPartRecipe(const PartRecipeUse& use, std::string& error, const std::atomic<bool>* cancel) {
    const std::string text = partRecipeText(use);
    if (text.empty()) {
        error = "No part called '" + use.id + "' (parts_list names them)";
        return nullptr;
    }
    if (const auto k = kept(text)) {
        if (!k->mesh) error = k->error;
        return k->mesh;
    }
    ++t_builds;
    auto mesh = std::make_shared<ExactPartMesh>();
    if (const ExactPartFailure f = buildExactPart(text, *mesh, error, cancel); f != ExactPartFailure::None)
        return f == ExactPartFailure::Cancelled ? nullptr : keep(text, nullptr, error);
    if (mesh->triangles.size() > kMaxWorkedPartTriangles) {
        error = "The part is too detailed";
        return keep(text, nullptr, error);
    }
    const float edge = evenPartEdge(*mesh);
    if (!splitExactPart(*mesh, edge, kMaxWorkedPartTriangles, edge * 0.4f)) { // (a cutter's edges too: a pocket's floor shades as crisply)
        error = "The part came back open";
        return keep(text, nullptr, error);
    }
    return keep(text, mesh, error);
}

// --- Which recipe a Part is ---

namespace {

// Four points of the recipe that span it well.
std::array<uint32_t, 4> anchors(const std::vector<glm::vec3>& p) {
    std::array<uint32_t, 4> a{0, 0, 0, 0};
    auto farthest = [&](auto measure) {
        uint32_t best = 0;
        double most = -1.0;
        for (uint32_t i = 0; i < p.size(); ++i)
            if (const double d = measure(glm::dvec3(p[i])); d > most) most = d, best = i;
        return best;
    };
    const glm::dvec3 o(p[0]);
    a[1] = farthest([&](const glm::dvec3& q) { return glm::length(q - o); });
    const glm::dvec3 x = glm::dvec3(p[a[1]]) - o;
    a[2] = farthest([&](const glm::dvec3& q) { return glm::length(glm::cross(q - o, x)); });
    const glm::dvec3 n = glm::cross(x, glm::dvec3(p[a[2]]) - o);
    a[3] = farthest([&](const glm::dvec3& q) { return std::fabs(glm::dot(q - o, n)); });
    return a;
}

glm::dmat4 frameOf(const std::vector<glm::vec3>& p, size_t first, const std::array<uint32_t, 4>& a) {
    const glm::dvec3 o(p[first + a[0]]);
    glm::dmat4 m(1.0);
    for (int k = 0; k < 3; ++k) m[k] = glm::dvec4(glm::dvec3(p[first + a[size_t(k) + 1]]) - o, 0.0);
    m[3] = glm::dvec4(o, 1.0);
    return m;
}

bool fits(const ExactPartMesh& r, const std::vector<glm::vec3>& points, const std::vector<glm::uvec3>& triangles, std::vector<glm::dmat4>& places) {
    const size_t nv = r.positions.size(), nt = r.triangles.size();
    if (!nv || points.empty() || points.size() % nv || triangles.size() % nt || points.size() / nv != triangles.size() / nt) return false;
    const std::array<uint32_t, 4> a = anchors(r.positions);
    const glm::dmat4 base = frameOf(r.positions, 0, a);
    if (std::fabs(glm::determinant(base)) < 1e-18) return false;
    const glm::dmat4 toBase = glm::inverse(base);
    places.clear();
    for (size_t k = 0; k < points.size() / nv; ++k) {
        const uint32_t first = uint32_t(k * nv);
        for (size_t t = 0; t < nt; ++t) { // (a mirrored copy's triangles are wound the other way)
            const glm::uvec3 is = triangles[k * nt + t], want = r.triangles[t] + first;
            if (is != want && is != glm::uvec3(want.x, want.z, want.y)) return false;
        }
        const glm::dmat4 m = frameOf(points, first, a) * toBase;
        const double size = std::cbrt(std::fabs(glm::determinant(glm::dmat3(m)))) * double(longest(extentOf(r)));
        const double reach = glm::length(glm::dvec3(m[3])) + size;
        const double slack = size * 1e-3 + reach * 1e-5;
        if (!(size > 0.0)) return false;
        for (size_t i = 0; i < nv; ++i)
            if (glm::distance(glm::dvec3(m * glm::dvec4(glm::dvec3(r.positions[i]), 1.0)), glm::dvec3(points[first + i])) > slack) return false;
        places.push_back(m);
    }
    return true;
}

} // namespace

bool fitPartRecipe(const Part& part, const std::vector<glm::vec3>& points, const std::vector<glm::uvec3>& triangles, PartRecipeFit& out) {
    for (auto it = part.recipe.rbegin(); it != part.recipe.rend(); ++it) {
        std::string error;
        const RecipeMesh mesh = buildPartRecipe(*it, error);
        std::vector<glm::dmat4> places;
        if (!mesh || !fits(*mesh, points, triangles, places)) continue;
        out = {*it, mesh, std::move(places)};
        return true;
    }
    return false;
}

PartFit fitReadyPartRecipe(const Part& part, const std::vector<glm::vec3>& points, const std::vector<glm::uvec3>& triangles, PartRecipeFit& out,
                           PartRecipeUse& missing) {
    for (auto it = part.recipe.rbegin(); it != part.recipe.rend(); ++it) { // (as above, newest first)
        const auto k = kept(partRecipeText(*it));
        if (!k) {
            missing = *it;
            return PartFit::NotReady;
        }
        std::vector<glm::dmat4> places;
        if (!k->mesh || !fits(*k->mesh, points, triangles, places)) continue;
        out = {*it, k->mesh, std::move(places)};
        return PartFit::Fits;
    }
    return PartFit::No;
}

Mesh partRecipeMesh(const ExactPartMesh& r, const std::vector<glm::dmat4>& places) {
    Mesh m;
    for (const glm::dmat4& place : places) {
        const uint32_t first = uint32_t(m.positions.size());
        const bool turned = glm::determinant(glm::dmat3(place)) < 0.0;
        for (const glm::vec3& p : r.positions) m.positions.push_back(glm::vec3(place * glm::dvec4(glm::dvec3(p), 1.0)));
        for (glm::uvec3 t : r.triangles) {
            if (turned) std::swap(t.y, t.z);
            m.triangles.push_back(t + first);
        }
    }
    m.facegroups.assign(m.triangles.size(), 1u);
    m.sanitizeAttributes();
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

void adjustPartPlaces(std::vector<glm::dmat4>& places, double scale, double turn, double depth) {
    for (glm::dmat4& place : places) {
        const double unit = glm::length(glm::dvec3(place[1]));
        place = place * glm::translate(glm::dmat4(1.0), glm::dvec3(0.0, unit > 0.0 ? depth / unit : 0.0, 0.0)) *
                glm::rotate(glm::dmat4(1.0), glm::radians(turn), glm::dvec3(0, 1, 0)) * glm::scale(glm::dmat4(1.0), glm::dvec3(scale));
    }
}

glm::vec3 partRecipeExtent(const ExactPartMesh& r) { return extentOf(r); }

// The surface falls away under a foot as wide as the part: it sinks that much, at most 0.6 of its height.
float partRecipeSink(Document& doc, const ExactPartMesh& r, const glm::vec3& at, const glm::vec3& n, float scale) {
    const glm::vec3 extent = extentOf(r);
    float top = 0.0f;
    for (const glm::vec3& p : r.positions) top = std::max(top, p.y);
    const float radius = std::max(extent.x, extent.z) * 0.5f * scale, most = top * scale * 0.6f;
    doc.syncBvh();
    const glm::vec3 x = glm::normalize(std::fabs(n.y) < 0.9f ? glm::cross(n, glm::vec3(0, 1, 0)) : glm::cross(n, glm::vec3(1, 0, 0)));
    const glm::vec3 y = glm::cross(n, x);
    float down = 0.0f;
    for (int i = 0; i < 24; ++i) {
        const float a = 6.2831853f * float(i) / 24.0f;
        const glm::vec3 foot = at + (x * std::cos(a) + y * std::sin(a)) * radius;
        RayHit hit;
        if (surfaceRaycast(doc.mesh, doc.bvh, foot + n * radius, -n, hit)) down = std::max(down, -glm::dot(hit.position - at, n));
    }
    return -std::min(down * 1.05f, most);
}

// --- Projects ---

Json partRecipeUsesToJson(const std::vector<PartRecipeUse>& uses) {
    Json a = Json::array();
    for (const PartRecipeUse& u : uses) {
        Json j = Json::object(), v = Json::object();
        for (const auto& [id, value] : u.values) v.set(id, double(value));
        j.set("id", u.id);
        if (!u.values.empty()) j.set("values", v);
        if (u.outline) j.set("outline", true);
        a.push(j);
    }
    return a;
}

std::vector<PartRecipeUse> partRecipeUsesFromJson(const Json& j) {
    std::vector<PartRecipeUse> uses;
    if (!j.isArray()) return uses;
    for (const Json& e : j.items()) {
        if (uses.size() == kMaxPartRecipeUses) break;
        const PartRecipe* r = e.isObject() ? findPartRecipe(e["id"].asString()) : nullptr;
        if (!r) continue;
        PartRecipeUse u;
        u.id = r->id;
        u.outline = e["outline"].asBool(false);
        for (const PartMeasure& m : r->measures)
            if (const Json& v = e["values"][m.id]; v.isNumber() && std::isfinite(v.asNumber()))
                u.values[m.id] = std::clamp(float(v.asNumber()), m.min, m.max);
        uses.push_back(std::move(u));
    }
    return uses;
}

// --- Commands ---

namespace {

void remember(Part& part, const PartRecipeUse& use) {
    std::erase(part.recipe, use);
    part.recipe.push_back(use);
    if (part.recipe.size() > kMaxPartRecipeUses) part.recipe.erase(part.recipe.begin());
}

// "w=21, h=7" over what `use` holds.
bool readValues(const std::string& text, PartRecipeUse& use, std::string& error) {
    const PartRecipe* r = findPartRecipe(use.id);
    std::stringstream list(text);
    for (std::string item; std::getline(list, item, ',');) {
        std::erase_if(item, [](unsigned char c) { return std::isspace(c); });
        if (item.empty()) continue;
        const size_t eq = item.find('=');
        const std::string id = item.substr(0, eq);
        const auto m = std::find_if(r->measures.begin(), r->measures.end(), [&](const PartMeasure& p) { return id == p.id; });
        double v = 0.0;
        if (eq != std::string::npos) {
            std::istringstream number(item.substr(eq + 1));
            number.imbue(std::locale::classic());
            if (!(number >> v) || number.peek() != std::istringstream::traits_type::eof()) v = std::nan("");
        }
        if (eq == std::string::npos || m == r->measures.end() || !std::isfinite(v)) {
            error = "'" + item + "' isn't a measure of " + r->name + " (parts_list names them)";
            return false;
        }
        use.values[id] = float(v);
        const float clean = partMeasure(use, *m);
        if (clean == m->def) use.values.erase(id);
        else use.values[id] = clean;
    }
    return true;
}

// The sculpt's own size on the canvas picks the size when none is given: an eighth of the Part.
float defaultSize(const Document& doc) {
    const AABB b = doc.mesh.bounds();
    return b.valid() ? glm::length(b.extent()) / 12.0f : 1.0f;
}

CommandResult place(Document& doc, const Args& a) {
    PartRecipeUse use;
    std::string error;
    use.id = argString(a, "id");
    if (!findPartRecipe(use.id)) return {false, "No part called '" + use.id + "' (parts_list names them)"};
    if (!readValues(argString(a, "values"), use, error)) return {false, error};
    const RecipeMesh recipe = buildPartRecipe(use, error);
    if (!recipe) return {false, error};

    std::vector<SymCopy> mirrors;
    if (!symmetryCopiesArg(a, doc.mesh, mirrors, error)) return {false, error};
    const float size = float(std::max(argNumber(a, "size", double(defaultSize(doc))), 1e-6));
    const float scale = size / longest(extentOf(*recipe));
    glm::vec3 n;
    const glm::mat3 turn = insertRotation(a, n);
    const glm::vec3 at(float(argNumber(a, "x", 0.0)), float(argNumber(a, "y", 0.0)), float(argNumber(a, "z", 0.0)));
    const float depth = a.contains("depth") ? float(argNumber(a, "depth", 0.0)) : partRecipeSink(doc, *recipe, at, n, scale);
    const glm::vec3 foot = at + n * depth;
    std::vector<glm::dmat4> places{glm::translate(glm::dmat4(1.0), glm::dvec3(foot)) * glm::dmat4(glm::dmat3(turn) * double(scale))};
    std::vector<glm::vec3> taken{at};
    for (const SymCopy& m : mirrors) { // (a copy that would land on one already there is left out, as Insert does)
        const glm::vec3 centre = m.point(at);
        if (std::any_of(taken.begin(), taken.end(), [&](const glm::vec3& p) { return glm::length(centre - p) < size * 0.25f; })) continue;
        taken.push_back(centre);
        const glm::dvec3 origin(m.point(foot));
        glm::dmat4 copy(1.0);
        for (int k = 0; k < 3; ++k) copy[k] = glm::dvec4(glm::dvec3(m.dir(glm::vec3(glm::dvec3(places[0][k])))), 0.0);
        copy[3] = glm::dvec4(origin, 1.0);
        places.push_back(copy);
    }
    Mesh mesh = partRecipeMesh(*recipe, places);

    const uint32_t was = doc.activePartInfo().id;
    const uint32_t folder = doc.activePartInfo().folder;
    const Shading shading = doc.activePartInfo().shading;
    const int litsphere = doc.activePartInfo().litsphere;
    const glm::mat4 transform = doc.activePartInfo().transform;
    const std::string name = findPartRecipe(use.id)->name;
    const int index = doc.addPart(std::move(mesh), doc.uniquePartName(name), false, doc.activePart + 1);
    Part& added = doc.parts[size_t(index)];
    added.folder = folder;
    added.shading = shading;
    added.litsphere = litsphere;
    added.transform = transform;
    remember(added, use);
    const std::string partName = added.name;
    doc.selectPart(index);
    doc.recordPartAdded(index, was, "Place " + name);
    CommandResult done{true, "Placed " + partName + (places.size() > 1 ? " (" + std::to_string(places.size()) + " with Symmetry)" : std::string())};
    done.placedCentre = done.placedBase = done.placedPoint = foot;
    done.placedFrame = turn;
    return done;
}

CommandResult set(Document& doc, const Args& a) {
    Part& part = doc.parts[size_t(doc.activePart)];
    if (part.recipe.empty()) return {false, part.name + " isn't a part from the library"};
    PartRecipeFit fit;
    std::string error;
    if (!fitPartRecipe(part, doc.mesh.positions, doc.mesh.triangles, fit))
        return {false, part.name + " has been sculpted on since it was placed, so its sliders are off (undo brings them back)"};
    PartRecipeUse use = fit.use;
    if (!readValues(argString(a, "values"), use, error)) return {false, error};
    use.outline = argBool(a, "outline", use.outline);
    const double size = argNumber(a, "scale", 1.0), turn = argNumber(a, "turn", 0.0), depth = argNumber(a, "depth", 0.0);
    if (!(size >= 1e-3 && size <= 1e3) || !std::isfinite(turn) || !std::isfinite(depth)) return {false, "scale is 0.001 to 1000"};
    if (use == fit.use && size == 1.0 && turn == 0.0 && depth == 0.0) return {true, part.name + " is like that already"};
    const RecipeMesh recipe = buildPartRecipe(use, error);
    if (!recipe) return {false, error};
    adjustPartPlaces(fit.places, size, turn, depth);
    doc.replaceMeshUndoable(partRecipeMesh(*recipe, fit.places), std::string("Change ") + findPartRecipe(use.id)->name);
    remember(doc.parts[size_t(doc.activePart)], use);
    return {true, "Changed " + doc.activePartInfo().name};
}

CommandResult finish(Document& doc, const Args& a) {
    const std::string mode = argString(a, "mode");
    if (mode != "join" && mode != "cut") return {false, "mode is join or cut"};
    const int tool = doc.activePart;
    const std::string toolName = doc.activePartInfo().name;
    if (doc.activePartInfo().recipe.empty()) return {false, toolName + " isn't a part from the library"};
    int host = a.contains("on") ? doc.findPart(argString(a, "on")) : tool - 1; // (parts_place puts it right below its sculpt)
    if (host < 0 || host >= doc.partCount() || host == tool) return {false, "Which Part should " + toolName + " go into? Name it with on="};
    PartRecipeFit fit;
    if (!fitPartRecipe(doc.activePartInfo(), doc.mesh.positions, doc.mesh.triangles, fit)) fit.mesh = nullptr;
    Mesh piece;
    float size = longest(doc.mesh.bounds().extent());
    if (fit.mesh) {
        size = float(glm::length(glm::dvec3(fit.places[0][1]))) * longest(extentOf(*fit.mesh));
        RecipeMesh shape = fit.mesh;
        if (mode == "cut") { // the plain outline, so the pocket is one clean shape
            PartRecipeUse use = fit.use;
            use.outline = true;
            std::string error;
            shape = buildPartRecipe(use, error);
            if (!shape) return {false, error};
        }
        piece = partRecipeMesh(*shape, fit.places);
        if (mode == "cut") { // as deep as the part stands high
            float top = 0.0f;
            for (const glm::vec3& p : fit.mesh->positions) top = std::max(top, p.y);
            float low = 0.0f;
            for (const glm::vec3& p : shape->positions) low = std::min(low, p.y);
            for (glm::dmat4& place : fit.places) place = place * glm::translate(glm::dmat4(1.0), glm::dvec3(0.0, double(-top - low), 0.0));
            piece = partRecipeMesh(*shape, fit.places);
        }
    } else {
        piece.positions = doc.mesh.positions;
        piece.triangles = doc.mesh.triangles;
        piece.facegroups = doc.mesh.facegroups;
        piece.sanitizeAttributes();
    }
    const glm::mat4 toolPlace = doc.activePartInfo().transform, hostPlace = doc.parts[size_t(host)].transform;
    doc.selectPart(host);
    BooleanOperand base, other;
    base.mesh = doc.mesh;
    base.mode = PartBoolean::Add;
    base.name = doc.activePartInfo().name;
    if (hostPlace != glm::mat4(1.0f))
        for (glm::vec3& p : base.mesh.positions) p = glm::vec3(hostPlace * glm::vec4(p, 1.0f));
    other.mesh = std::move(piece);
    other.mode = mode == "cut" ? PartBoolean::Subtract : PartBoolean::Add;
    other.name = toolName;
    other.blend = argBool(a, "sharp", false) ? 0.0f : cleanBooleanBlend(double(size * kRim));
    if (toolPlace != glm::mat4(1.0f))
        for (glm::vec3& p : other.mesh.positions) p = glm::vec3(toolPlace * glm::vec4(p, 1.0f));
    std::vector<BooleanOperand> operands;
    operands.push_back(std::move(base));
    operands.push_back(std::move(other));
    Mesh out;
    BooleanInfo info;
    std::string error;
    BooleanSceneOptions options;
    options.voxelFallback = false; // (it would remesh the whole sculpt)
    if (!combineOperands(std::move(operands), options, out, error, &info)) {
        doc.selectPart(tool);
        return {false, error};
    }
    std::vector<int> sources{host, tool};
    CommandResult done = commitBooleanMesh(doc, std::move(out), info, 2, sources, mode == "cut" ? "Cut out" : "Join");
    // Undo goes back to the placed part, so the undos after it take back its changes and then the part itself.
    if (UndoRecord* step = doc.undo.lastUndo(); done.ok && step && step->part) step->part->returnTo = doc.parts[size_t(tool)].id;
    return done;
}

} // namespace

bool partCommandMissing(const Document& doc, const std::string& name, const Args& a, PartRecipeUse& missing) {
    PartRecipeUse use;
    std::string error;
    if (name == "parts_place") {
        use.id = argString(a, "id");
        if (!findPartRecipe(use.id) || !readValues(argString(a, "values"), use, error)) return false; // (the command says what is wrong)
    } else if (name == "parts_set" || name == "parts_finish") {
        if (doc.activePartInfo().recipe.empty()) return false;
        PartRecipeFit fit;
        const PartFit is = fitReadyPartRecipe(doc.activePartInfo(), doc.mesh.positions, doc.mesh.triangles, fit, missing);
        if (is != PartFit::Fits) return is == PartFit::NotReady;
        use = fit.use;
        if (name == "parts_set") {
            if (!readValues(argString(a, "values"), use, error)) return false;
            use.outline = argBool(a, "outline", use.outline);
        } else if (argString(a, "mode") == "cut") {
            use.outline = true;
        }
    } else {
        return false;
    }
    if (partRecipeReady(use)) return false;
    missing = use;
    return true;
}

void registerPartRecipeCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;
    reg.add({"parts_list", "The library of exact parts (bolts, flanges, vents...): each one's id, name and measures with their range.", {},
             [](Document&, const Args&) -> CommandResult {
                 std::string out = std::to_string(partRecipes().size()) + " parts:";
                 for (const PartRecipe& r : partRecipes()) {
                     out += std::string("\n") + r.id + " (" + r.name + ")";
                     for (const PartMeasure& m : r.measures) {
                         char line[128];
                         std::snprintf(line, sizeof line, " %s=%g [%g-%g] %s", m.id, double(m.def), double(m.min), double(m.max), m.label);
                         out += line;
                     }
                 }
                 return {true, out};
             }});
    std::vector<ParamSpec> placing{
        {"id", T::String, "The part (parts_list): bolt, flange, vent...", true},
        {"values", T::String, "Its measures, e.g. w=24,h=8 (parts_list). Default: the part's own.", false},
        {"x", T::Number, "Surface point.", true}, {"y", T::Number, "Surface point.", true}, {"z", T::Number, "Surface point.", true},
        {"nx", T::Number, "Surface normal (default 0 1 0).", false}, {"ny", T::Number, "Surface normal.", false}, {"nz", T::Number, "Surface normal.", false},
        {"size", T::Number, "Its longest side in scene units (default: a twelfth of the Part).", false},
        {"twist", T::Number, "Turned about the normal, degrees.", false},
        {"depth", T::Number, "Moved along the normal, scene units (less than 0: into the sculpt). Default: just deep enough for its rim to close with the surface.", false}};
    placing.push_back({"symmetry", T::String, "Mirror axes, e.g. \"x\" or \"xz\": a mirrored copy across each plane (default none).", false});
    for (const ParamSpec& p : radialSymmetryParams()) placing.push_back(p);
    reg.add({"parts_place", "Place an exact part (bolt, flange, vent...) on the active Part's surface as a new Part, with its symmetry copies. One undo step.", placing, place});
    reg.add({"parts_set",
             "Change a placed part: its measures, size, turn and depth. It works until the part is sculpted on. One undo step.",
             {{"values", T::String, "Measures to change, e.g. w=24,h=8 (parts_list).", false},
              {"scale", T::Number, "Size, times this (default 1).", false},
              {"turn", T::Number, "Turned further about its own axis, degrees.", false},
              {"depth", T::Number, "Moved further out (over 0) or in, scene units.", false},
              {"outline", T::Bool, "The plain outline Cut out uses instead of the part.", false}},
             set});
    reg.add({"parts_finish",
             "Join a placed part to the sculpt it stands on, or cut its shape out of it, with a clean rim. The result is a new Part; the two it "
             "was made of are kept, hidden. One undo step.",
             {{"mode", T::String, "join or cut.", true},
              {"on", T::String, "The sculpt's Part name. Default: the one above the part in the list.", false},
              {"sharp", T::Bool, "Leave the rim sharp (default false).", false}},
             finish});
}

} // namespace sf
