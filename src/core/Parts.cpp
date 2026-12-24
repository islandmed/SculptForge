// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Parts.h"
#include <cstdlib>
#include "core/PartArray.h"
#include "core/PartBoolean.h"

#include "core/BrushLibrary.h"
#include "core/Commands.h"
#include "core/Dyntopo.h"
#include "core/ExtractMirror.h"
#include "core/Masking.h"
#include "core/Micro.h"
#include "core/MeshTransform.h"
#include "core/Symmetry.h"
#include "core/Multires.h"
#include "core/PathStroke.h"
#include "core/FaceGroups.h"
#include "core/PrimitiveKit.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"
#include "core/Texture.h"
#include "core/TextureTransfer.h"
#include "core/VertexPaint.h"
#include "io/GltfIO.h"
#include "io/ObjIO.h"
#include "io/PlyIO.h"
#include "core/Utf8Path.h"

#include <glm/gtc/matrix_transform.hpp>

#include <stb_image.h>

#include <cctype>
#include <cmath>
#include <deque>
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <numeric>
#include <optional>
#include <sstream>
#include <utility>
#include <vector>

// assets/insert-sets/*.obj.z (zlib-compressed OBJ; tools/creature-bones/build.sh), embedded by CMakeLists.txt.
namespace sf::assets {
extern const unsigned char insertSetCreatureBones[];
extern const unsigned long long insertSetCreatureBones_size;
extern const unsigned char insertSetEyes[];
extern const unsigned long long insertSetEyes_size;
extern const unsigned char insertSetEarsAndFins[];
extern const unsigned long long insertSetEarsAndFins_size;
extern const unsigned char insertSetHardSurfaceBits[];
extern const unsigned long long insertSetHardSurfaceBits_size;
} // namespace sf::assets

namespace sf {

Mesh mergeMeshes(const std::vector<const Mesh*>& meshes) {
    Mesh out;
    bool mask = false, colors = false, hidden = false, uvs = false;
    std::vector<std::string> layerNames;
    std::map<std::string, float> layerWeights;
    for (const Mesh* m : meshes) {
        mask |= m->hasMask();
        colors |= m->hasColors();
        hidden |= m->hasHidden();
        uvs |= m->hasUvs();
        for (const auto& l : m->layers)
            if (layerWeights.emplace(l.name, l.weight).second) layerNames.push_back(l.name);
    }
    for (const auto& name : layerNames) out.layers.push_back({name, {}, layerWeights[name]});

    uint32_t groupOffset = 0;
    for (const Mesh* m : meshes) {
        const uint32_t first = uint32_t(out.positions.size());
        const size_t nv = m->vertexCount(), nt = m->triangleCount();
        appendQuads(out, out.triangles.size(), *m);
        out.positions.insert(out.positions.end(), m->positions.begin(), m->positions.end());
        for (const auto& t : m->triangles) out.triangles.push_back(t + glm::uvec3(first));
        if (mask) {
            if (m->hasMask()) out.mask.insert(out.mask.end(), m->mask.begin(), m->mask.end());
            else out.mask.resize(out.mask.size() + nv, 0.0f);
        }
        if (colors) {
            if (m->hasColors()) out.colors.insert(out.colors.end(), m->colors.begin(), m->colors.end());
            else out.colors.resize(out.colors.size() + nv, glm::vec3(1.0f));
        }
        if (hidden) {
            if (m->hasHidden()) out.hidden.insert(out.hidden.end(), m->hidden.begin(), m->hidden.end());
            else out.hidden.resize(out.hidden.size() + nt, 0);
        }
        if (uvs) {
            if (m->hasUvs()) out.uvs.insert(out.uvs.end(), m->uvs.begin(), m->uvs.end());
            else out.uvs.resize(out.uvs.size() + nt * 3, glm::vec2(0.0f));
        }
        // Groups stay distinct per input, so "split by groups" gives the pieces back.
        uint32_t maxGroup = 0;
        for (uint32_t t = 0; t < nt; ++t) {
            const uint32_t g = m->facegroupAt(t);
            out.facegroups.push_back(groupOffset + g);
            maxGroup = std::max(maxGroup, g);
        }
        groupOffset += maxGroup + 1;
        if (!layerNames.empty()) {
            const auto& base = m->basePositions();
            out.base.insert(out.base.end(), base.begin(), base.end());
            for (auto& ol : out.layers) {
                auto it = std::find_if(m->layers.begin(), m->layers.end(), [&](const SculptLayer& l) { return l.name == ol.name; });
                if (it != m->layers.end()) ol.delta.insert(ol.delta.end(), it->delta.begin(), it->delta.end());
                else ol.delta.resize(ol.delta.size() + nv, glm::vec3(0.0f));
            }
        }
    }
    // Group ids start at 0 in the first input; shift so ids are 1-based like new groups elsewhere.
    for (auto& g : out.facegroups) ++g;
    if (out.hasQuads()) out.quadPartners.resize(out.triangles.size(), Mesh::kNoQuad);
    out.rebuildTopology();
    if (!out.layers.empty()) out.evaluateAll(); // weights of same-named layers may have differed
    out.recomputeAllNormals();
    return out;
}

Mesh placedMesh(const Mesh& mesh, const glm::mat4& transform) {
    // A mirror copy's transform reflects: flip the mesh across its own X first (the winding turns with it, so it stays
    // outward-facing), and what is left of the transform is a proper similarity.
    if (glm::determinant(glm::mat3(transform)) < 0.0f)
        return placedMesh(mirrorFlip(mesh, 0, 0.0f), transform * glm::scale(glm::mat4(1.0f), glm::vec3(-1.0f, 1.0f, 1.0f)));
    Mesh out = mesh;
    if (transform == glm::mat4(1.0f)) return out;
    const glm::mat3 linear(transform);
    for (auto& p : out.positions) p = glm::vec3(transform * glm::vec4(p, 1.0f));
    for (auto& p : out.base) p = glm::vec3(transform * glm::vec4(p, 1.0f));
    for (auto& l : out.layers)
        for (auto& d : l.delta) d = linear * d;
    out.multires.reset();
    out.topologyDirty = true;
    out.recomputeAllNormals();
    return out;
}

const Mesh& partPlacedMesh(const Document& doc, int i, Mesh& scratch) {
    if (!doc.parts[size_t(i)].moved()) return doc.partMesh(i);
    scratch = placedMesh(doc.partMesh(i), doc.parts[size_t(i)].transform);
    return scratch;
}

namespace {

// The nearest visible Part along one ray (index, -1 for none), `skip` left out; its hit in scene space. With
// `hidden` the Parts that are hidden count instead (to tell "nothing there" from "that Part is hidden").
int nearestPartOnRay(Document& doc, const glm::vec3& origin, const glm::vec3& dir, int skip, RayHit& nearest, bool hidden = false,
                     const std::vector<int>* alsoSkip = nullptr) {
    int best = -1;
    for (int i = 0; i < doc.partCount(); ++i) {
        Part& s = doc.parts[size_t(i)];
        if (s.visible == hidden || i == skip) continue;
        if (alsoSkip && std::find(alsoSkip->begin(), alsoSkip->end(), i) != alsoSkip->end()) continue;
        // In the Part's own space (a linked copy's transform): the ray goes there, the hit comes back.
        const glm::mat4 inv = s.moved() ? glm::inverse(s.transform) : glm::mat4(1.0f);
        const glm::vec3 o = glm::vec3(inv * glm::vec4(origin, 1.0f)), d = glm::mat3(inv) * dir;
        RayHit hit;
        if (!doc.partBvh(i).raycast(doc.partMesh(i), o, d, hit)) continue;
        if (s.moved()) {
            hit.position = glm::vec3(s.transform * glm::vec4(hit.position, 1.0f));
            hit.normal = glm::normalize(glm::mat3(s.transform) * hit.normal);
        }
        if (best < 0 || hit.t < nearest.t) {
            best = i;
            nearest = hit;
        }
    }
    return best;
}

} // namespace

int nearestPartOnRayExcept(Document& doc, const glm::vec3& origin, const glm::vec3& dir, const std::vector<int>& skip, RayHit& nearest) {
    return nearestPartOnRay(doc, origin, dir, -1, nearest, false, &skip);
}

int pickPartAt(Document& doc, const PartRayFn& rayAt, float x, float y, float tolerance, int active, RayHit* out) {
    glm::vec3 origin, dir;
    rayAt(x, y, origin, dir);
    RayHit exact;
    const int under = nearestPartOnRay(doc, origin, dir, -1, exact);
    if (tolerance <= 0.0f || (under >= 0 && under != active)) {
        if (out && under >= 0) *out = exact;
        return under;
    }
    // Nothing under the pointer, or the Part already being sculpted: look for another Part in front within the
    // tolerance, on rings around the pointer a quarter of the tolerance apart with the samples as far apart (a Part
    // a pixel or two wide can't slip between them). The nearer ring wins; a tie goes to the nearer hit.
    int best = -1;
    RayHit closeHit;
    const float step = tolerance * 0.25f;
    for (int ring = 1; ring <= 4 && best < 0; ++ring) {
        const float r = step * float(ring);
        const int samples = std::max(8, int(std::ceil(6.2831853f * r / step)));
        for (int k = 0; k < samples; ++k) {
            const float a = 6.2831853f * float(k) / float(samples);
            rayAt(x + r * std::cos(a), y + r * std::sin(a), origin, dir);
            RayHit hit;
            const int p = nearestPartOnRay(doc, origin, dir, active, hit);
            if (p < 0 || (under >= 0 && hit.t >= exact.t)) continue; // behind what the pointer is on
            if (best < 0 || hit.t < closeHit.t) {
                best = p;
                closeHit = hit;
            }
        }
    }
    if (best >= 0) {
        if (out) *out = closeHit;
        return best;
    }
    if (out && under >= 0) *out = exact;
    return under;
}

int partEnclosing(Document& doc, const glm::vec3& point, int skip) {
    // Three rays at right angles (a Part that is open, or a horn beside the point, answers some of them from
    // outside): the point is inside when every ray meets a surface and the nearest hit faces away from the ray.
    static const glm::vec3 dirs[3] = {{0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}};
    int inside = -1;
    float insideSize = 0.0f;
    for (int i = 0; i < doc.partCount(); ++i) {
        const Part& s = doc.parts[size_t(i)];
        if (!s.visible || i == skip || !doc.partMesh(i).vertexCount()) continue;
        const glm::mat4 inv = s.moved() ? glm::inverse(s.transform) : glm::mat4(1.0f);
        const glm::vec3 o = glm::vec3(inv * glm::vec4(point, 1.0f));
        bool all = true;
        for (const glm::vec3& d : dirs) {
            RayHit hit;
            if (!doc.partBvh(i).raycast(doc.partMesh(i), o, glm::mat3(inv) * d, hit) ||
                glm::dot(hit.normal, glm::mat3(inv) * d) <= 0.0f) {
                all = false;
                break;
            }
        }
        if (!all) continue;
        const float size = glm::length(doc.partMesh(i).bounds().extent()); // (the innermost of nested Parts)
        if (inside < 0 || size < insideSize) {
            inside = i;
            insideSize = size;
        }
    }
    return inside;
}

PartColorPick pickPartColor(Document& doc, const PartRayFn& rayAt, float x, float y, const glm::vec3& base) {
    PartColorPick r;
    glm::vec3 origin, dir;
    rayAt(x, y, origin, dir);
    RayHit hit;
    const int part = nearestPartOnRay(doc, origin, dir, -1, hit);
    if (part < 0) {
        RayHit behind;
        r.message = nearestPartOnRay(doc, origin, dir, -1, behind, true) >= 0
                        ? "Nothing to pick: the Part under the pointer is hidden"
                        : "Nothing to pick: point at a visible Part, then press C";
        return r;
    }
    const Part& p = doc.parts[size_t(part)];
    if (p.moved()) { // the Part's own space: its triangles and colours live there
        hit.position = glm::vec3(glm::inverse(p.transform) * glm::vec4(hit.position, 1.0f));
        hit.normal = glm::normalize(glm::mat3(glm::transpose(p.transform)) * hit.normal);
    }
    const Mesh& m = doc.partMesh(part);
    r.part = part;
    r.hit = hit;
    if (paintsTexture(m)) {
        r.from = PartColorPick::From::Texture;
        r.colour = sampleTextureAt(m, hit.triangle, hit.position);
    } else if (m.hasColors()) {
        r.from = PartColorPick::From::VertexPaint;
        r.colour = sampleColor(m, hit.triangle, hit.position);
    } else {
        r.from = PartColorPick::From::Base;
        r.colour = base;
    }
    return r;
}

Mesh mergedVisibleMesh(const Document& doc, bool activeOnly) {
    if (doc.partCount() == 1 && !doc.parts[0].array.active()) return placedMesh(doc.mesh, doc.parts[0].transform);
    const auto shown = [&](int i) { return activeOnly ? i == doc.activePart : doc.partCount() == 1 || doc.parts[size_t(i)].visible; };
    noteArrayExport(doc); // (copies past the triangle limit aren't written: the message says so)
    std::deque<Mesh> placed;
    std::vector<const Mesh*> meshes;
    for (int i = 0; i < doc.partCount(); ++i)
        if (shown(i) && doc.partMesh(i).triangleCount()) {
            meshes.push_back(&partPlacedMesh(doc, i, placed.emplace_back()));
            // Its array's copies (core/PartArray.h) are written as the geometry they show.
            for (const glm::mat4& m : partArrayCopies(doc, i)) meshes.push_back(&placed.emplace_back(placedMesh(doc.partMesh(i), m)));
        }
    if (meshes.empty()) return Mesh();
    if (meshes.size() == 1) return *meshes.front();
    return mergeMeshes(meshes);
}

std::vector<MeshObjectRef> visiblePartObjects(const Document& doc, bool instances, bool activeOnly) {
    noteArrayExport(doc); // (copies past the triangle limit aren't written: the message says so)
    std::vector<MeshObjectRef> out;
    std::vector<const PartData*> data; // by object, for instanceOf
    auto add = [&](int i, const std::string& name) {
        const Part& p = doc.parts[size_t(i)];
        MeshObjectRef o{name, &doc.partMesh(i)};
        o.ai = p.ai; // (exporters with a place for it keep the AI provenance tag)
        o.glass = p.glass;
        if (instances && !p.reflected()) { // (a mirror copy is written as the geometry it shows: instances can't flip the winding everywhere)
            o.transform = p.transform;
            const auto first = std::find(data.begin(), data.end(), p.data.get());
            if (first != data.end()) o.instanceOf = int(first - data.begin());
        } else if (p.moved()) {
            o.owned = std::make_shared<const Mesh>(placedMesh(doc.partMesh(i), p.transform));
            o.mesh = o.owned.get();
        }
        data.push_back(p.data.get());
        out.push_back(std::move(o));
    };
    // A Part's array (core/PartArray.h): each copy is an object after it, "<name> 2", "<name> 3"... (an instance of
    // the Part's mesh when `instances`, else a placed copy).
    auto addCopies = [&](int i, const std::string& name) {
        const std::vector<glm::mat4> copies = partArrayCopies(doc, i);
        const int source = int(out.size()) - 1;
        for (size_t k = 0; k < copies.size(); ++k) {
            MeshObjectRef o{name + " " + std::to_string(k + 2), &doc.partMesh(i)};
            o.ai = doc.parts[size_t(i)].ai;
            if (instances) {
                o.transform = copies[k];
                o.instanceOf = out[size_t(source)].instanceOf >= 0 ? out[size_t(source)].instanceOf : source;
            } else {
                o.owned = std::make_shared<const Mesh>(placedMesh(doc.partMesh(i), copies[k]));
                o.mesh = o.owned.get();
            }
            data.push_back(doc.parts[size_t(i)].data.get());
            out.push_back(std::move(o));
        }
    };
    if (doc.partCount() == 1) {
        if (doc.mesh.triangleCount() == 0) return {};
        add(0, doc.assetName());
        addCopies(0, doc.assetName());
        return out;
    }
    for (int i = 0; i < doc.partCount(); ++i)
        if ((activeOnly ? i == doc.activePart : doc.parts[size_t(i)].visible) && doc.partMesh(i).triangleCount()) {
            add(i, doc.parts[size_t(i)].name);
            addCopies(i, doc.parts[size_t(i)].name);
        }
    return out;
}

void setSceneObjects(Document& doc, std::vector<MeshObject> objects, const std::string& fallbackName) {
    if (objects.empty()) {
        doc.setMesh(Mesh(), fallbackName);
        return;
    }
    auto nameOf = [&](size_t i) {
        return objects.size() == 1 || objects[i].name.empty() ? fallbackName : objects[i].name;
    };
    doc.setMesh(std::move(objects[0].mesh), nameOf(0));
    doc.parts[0].glass = objects[0].glass;
    for (size_t i = 1; i < objects.size(); ++i) doc.parts[size_t(doc.addPart(std::move(objects[i].mesh), nameOf(i), false))].glass = objects[i].glass;
    doc.markClean();
}

std::vector<Mesh> splitByFaceGroups(const Mesh& mesh) {
    std::vector<uint32_t> ids;
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t) ids.push_back(mesh.facegroupAt(t));
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    std::vector<Mesh> out;
    if (ids.size() < 2) return out;
    for (uint32_t id : ids) {
        std::vector<uint8_t> keep(mesh.triangleCount());
        for (uint32_t t = 0; t < keep.size(); ++t) keep[t] = mesh.facegroupAt(t) == id;
        out.push_back(extractTriangles(mesh, keep));
    }
    return out;
}

std::vector<Mesh> splitIntoParts(const Mesh& mesh) {
    // Union-find over vertices joined by triangles.
    std::vector<uint32_t> parent(mesh.vertexCount());
    std::iota(parent.begin(), parent.end(), 0u);
    auto find = [&](uint32_t v) {
        while (parent[v] != v) v = parent[v] = parent[parent[v]];
        return v;
    };
    for (const auto& t : mesh.triangles) {
        parent[find(t.y)] = find(t.x);
        parent[find(t.z)] = find(t.x);
    }
    std::map<uint32_t, std::vector<uint8_t>> pieces;
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t) {
        auto& keep = pieces[find(mesh.triangles[t].x)];
        if (keep.empty()) keep.resize(mesh.triangleCount());
        keep[t] = 1;
    }
    std::vector<Mesh> out;
    if (pieces.size() < 2) return out;
    for (const auto& [root, keep] : pieces) out.push_back(extractTriangles(mesh, keep));
    std::stable_sort(out.begin(), out.end(), [](const Mesh& a, const Mesh& b) { return a.triangleCount() > b.triangleCount(); });
    return out;
}

namespace {

std::string fileStem(const std::string& path) {
    const auto stem = std::filesystem::path(std::u8string(path.begin(), path.end())).stem().u8string();
    return std::string(stem.begin(), stem.end());
}

std::string countText(size_t tris) { return std::to_string(tris) + " triangles"; }

// The Part an argument names: index= (0-based) or name=, else the active one. -1 if not found.
int targetPart(const Document& doc, const Args& a) {
    if (a.contains("name")) return doc.findPart(argString(a, "name"));
    if (a.contains("index")) {
        const int i = int(argNumber(a, "index", -1));
        return i >= 0 && i < doc.partCount() ? i : -1;
    }
    return doc.activePart;
}

// A copy of Part `i` (layers, attributes and look) at list position `at`, made active; `folder` = the folder it goes into
// (0: the source's own). Not a step itself: part_duplicate pushes one for all its copies.
int duplicateOnePart(Document& doc, int i, int at, uint32_t folder) {
    Mesh copy = doc.partMesh(i);
    const Part& from = doc.parts[size_t(i)];
    const Shading shading = from.shading;
    const int litsphere = from.litsphere;
    const PartMaterialSet materialSet = from.materialSet();
    const PartGlass glass = from.glass;
    const PartBoolean boolean = from.boolean;
    const float blend = from.booleanBlend;
    const uint32_t sourceFolder = from.folder;
    const glm::mat4 place = from.transform;
    const AiProvenance ai = from.ai;
    const std::string name = doc.duplicatePartName(from.name);
    const int added = doc.addPart(std::move(copy), name, true, at);
    Part& to = doc.parts[size_t(added)];
    to.shading = shading;
    to.litsphere = litsphere;
    to.setMaterialSet(materialSet);
    to.glass = glass;
    to.boolean = boolean; // (a copy of a cutter cuts too)
    to.booleanBlend = blend;
    to.folder = folder ? folder : sourceFolder; // (right below it: the folder stays together)
    to.transform = place;
    to.ai = ai; // (a copy of an AI-made model is still one)
    return added;
}

CommandResult notFound(const Args& a) {
    return {false, a.contains("name") ? "No Part named '" + argString(a, "name") + "'" : std::string("No such Part")};
}

// The folder named by folder= (#96), or -1.
int targetFolder(const Document& doc, const Args& a) { return doc.findPartFolder(argString(a, "folder")); }

CommandResult folderNotFound(const Args& a) { return {false, "No folder named '" + argString(a, "folder") + "'"}; }

// Replaces Part `index` by `pieces`, named after it ("Body 1", "Body 2", ...); the first piece is selected.
// Parts `merged` become one mesh in Part `lead`'s material: when they wore different ones, the message says which one it is.
std::string mergedMaterialNote(const Document& doc, const std::vector<int>& merged, int lead) {
    const int own = doc.parts[size_t(lead)].litsphere;
    if (std::all_of(merged.begin(), merged.end(), [&](int i) { return doc.parts[size_t(i)].litsphere == own; })) return {};
    return ". All of it now has " + (own == kLitSphereScene ? std::string("the scene's material") :
           doc.parts[size_t(lead)].name + "'s material, " + (own < 0 ? std::string("Studio") : std::string(litsphereName(own))));
}

void replaceWithPieces(Document& doc, int index, std::vector<Mesh> pieces) {
    notePartLevelsDropped(doc, index); // the pieces are cut from the current level
    const std::string base = doc.parts[size_t(index)].name;
    const bool visible = doc.parts[size_t(index)].visible;
    const uint32_t folder = doc.parts[size_t(index)].folder;
    const glm::mat4 place = doc.parts[size_t(index)].transform;
    const Shading shading = doc.parts[size_t(index)].shading;
    const int litsphere = doc.parts[size_t(index)].litsphere; // (every piece keeps the Part's own material)
    const PartMaterialSet materialSet = doc.parts[size_t(index)].materialSet();
    const PartGlass glass = doc.parts[size_t(index)].glass; // (a piece of a glass Part is glass)
    const AiProvenance ai = doc.parts[size_t(index)].ai;
    for (size_t k = 0; k < pieces.size(); ++k) {
        const int at = doc.addPart(std::move(pieces[k]), base + " " + std::to_string(k + 1), false, index + 1 + int(k));
        doc.parts[size_t(at)].visible = visible;
        doc.parts[size_t(at)].folder = folder;
        doc.parts[size_t(at)].transform = place;
        doc.parts[size_t(at)].shading = shading;
        doc.parts[size_t(at)].litsphere = litsphere;
        doc.parts[size_t(at)].setMaterialSet(materialSet);
        doc.parts[size_t(at)].glass = glass;
        doc.parts[size_t(at)].ai = ai;
    }
    doc.selectPart(index + 1);
    doc.removePart(index);
}

// Split Hidden / Masked / Unmasked: the triangles in `set` leave the active Part for a new Part just below it
// (named "<Part> <suffix>", shown as the source is, in its folder, with its shading). One undo step: the
// source's old mesh and the new Part go back together. Every attribute extractTriangles keeps carries over (UVs,
// face groups, vertex paint, sculpt layers); subdivision levels can't be cut, so the source's are noted dropped
// and undo restores them. The new Part shows everything (Split Hidden) and starts unmasked (Split Masked).
// With `keep` (Keep original, _tfx on Discord) the triangles are copied instead: the source stays untouched,
// levels and all, and undo just takes the new Part away.
CommandResult splitOffPart(Document& doc, TriangleSet set, const char* label, const char* suffix, const char* what,
                           bool keep) {
    size_t n = 0;
    std::vector<uint8_t> in = trianglesIn(doc.mesh, set, &n);
    const std::string source = doc.activePartInfo().name;
    if (n == 0) return {false, "Nothing in " + source + " is " + what};
    if (!keep && n == doc.mesh.triangleCount())
        return {false, "Everything in " + source + " is " + what + ": nothing would stay"};
    Mesh piece = extractTriangles(doc.mesh, in);
    Mesh rest;
    if (!keep) {
        for (uint8_t& k : in) k = !k;
        rest = extractTriangles(doc.mesh, in);
    }
    in = {};
    if (set == TriangleSet::Hidden) piece.hidden.clear();
    if (set == TriangleSet::Masked) piece.mask.clear();
    const Part& from = doc.activePartInfo();
    const bool visible = from.visible;
    const uint32_t folder = from.folder;
    const Shading shading = from.shading;
    const int litsphere = from.litsphere;
    const PartMaterialSet materialSet = from.materialSet();
    const PartGlass glass = from.glass; // (a piece of a glass Part is glass)
    const AiProvenance ai = from.ai; // (a piece of an AI-made model is still one)
    const glm::mat4 place = from.transform; // (a moved linked copy, #94: the piece stays where it was seen)
    const int at = doc.addPart(std::move(piece), doc.uniquePartName(source + " " + suffix), false, doc.activePart + 1);
    Part& added = doc.parts[size_t(at)];
    added.visible = visible;
    added.folder = folder;
    added.shading = shading;
    added.litsphere = litsphere;
    added.setMaterialSet(materialSet);
    added.glass = glass;
    added.ai = ai;
    added.transform = place;
    const uint32_t id = added.id;
    const std::string name = added.name;
    auto step = std::make_shared<PartStep>();
    step->id = id;
    step->at = at;
    if (keep) {
        UndoRecord r; // undo just takes the copy away again
        r.label = std::string(label) + " (keep original)";
        r.part = std::move(step);
        doc.undo.push(std::move(r));
        doc.modified = true;
        return {true, "Copied " + countText(n) + " into " + name + "; " + source + " is unchanged"};
    }
    doc.replaceMeshUndoable(std::move(rest), label);
    if (UndoRecord* r = doc.undo.lastUndo()) r->part = std::move(step);
    return {true, "Split " + countText(n) + " into " + name + ", " + countText(doc.mesh.triangleCount()) + " stay in " + source};
}

// Reads the mesh in a model file for insert_mesh (#34): OBJ, PLY or GLB / glTF through the importers, every
// object in it as one mesh. Nothing but the file itself is read.
bool loadInsertMesh(const std::string& path, Mesh& out, std::string& error) {
    std::string ext = pathToUtf8(std::filesystem::path(std::u8string(path.begin(), path.end())).extension());
    for (char& ch : ext) ch = char(std::tolower(static_cast<unsigned char>(ch)));
    bool ok = false;
    if (ext == ".obj") ok = loadObj(path, out, error);
    else if (ext == ".glb" || ext == ".gltf") ok = loadGltf(path, out, error);
    else if (ext == ".ply") {
        SplatCloud splats;
        PlyContent content = PlyContent::Mesh;
        ok = loadPly(path, out, splats, content, error);
        if (ok && content != PlyContent::Mesh) {
            error = path + " holds splats or points, not a mesh";
            return false;
        }
    } else {
        error = "Insert takes .obj, .ply or .glb files";
        return false;
    }
    if (!ok && error.empty()) error = "Couldn't read " + path;
    return ok;
}

std::string lowerExtension(const std::string& path) {
    std::string ext = pathToUtf8(std::filesystem::path(std::u8string(path.begin(), path.end())).extension());
    for (char& ch : ext) ch = char(std::tolower(static_cast<unsigned char>(ch)));
    return ext;
}
bool insertableExtension(const std::string& ext) { return ext == ".obj" || ext == ".ply" || ext == ".glb" || ext == ".gltf"; }

// A multi-object file's objects (OBJ `o` blocks, glTF nodes); a PLY is one object.
bool loadInsertObjects(const std::string& path, std::vector<MeshObject>& out, std::string& error) {
    const std::string ext = lowerExtension(path);
    out.clear();
    bool ok = false;
    if (ext == ".obj") ok = loadObj(path, out, error);
    else if (ext == ".glb" || ext == ".gltf") ok = loadGltf(path, out, error);
    else {
        MeshObject one;
        ok = loadInsertMesh(path, one.mesh, error);
        if (ok) out.push_back(std::move(one));
    }
    if (!ok && error.empty()) error = "Couldn't read " + path;
    out.erase(std::remove_if(out.begin(), out.end(), [](const MeshObject& o) { return o.mesh.triangleCount() == 0; }), out.end());
    return ok;
}

} // namespace

const std::vector<BuiltinInsertSet>& builtinInsertSets() {
    static const std::vector<BuiltinInsertSet> sets = {
        {"creature-bones", "Creature bones",
         "Original creature bones to build on: skull, jaw, teeth, horns, spine, ribs, limb and wing bones, claws and tail"},
        {"eyes", "Eyes", "Original eyes to build on: round, slit, lidded, bulging and compound eyes and an eye on a stalk"},
        {"ears-and-fins", "Ears and fins",
         "Original ears and fins to build on: pointed, round, cat and bat ears, a frill and a dorsal fin"},
        {"hard-surface-bits", "Hard-surface bits",
         "Original hard-surface parts to kitbash with: hex bolt, rivet, gear, pipe elbow, vent and piston"}};
    return sets;
}

bool resolveInsertSetPath(const std::string& path, std::string& file, std::string& error) {
    const std::string prefix = kBuiltinInsertSetPrefix;
    if (path.compare(0, prefix.size(), prefix) != 0) {
        file = path;
        return true;
    }
    const std::string id = path.substr(prefix.size());
    const unsigned char* data = nullptr;
    size_t size = 0;
    if (id == "creature-bones") data = assets::insertSetCreatureBones, size = size_t(assets::insertSetCreatureBones_size);
    else if (id == "eyes") data = assets::insertSetEyes, size = size_t(assets::insertSetEyes_size);
    else if (id == "ears-and-fins") data = assets::insertSetEarsAndFins, size = size_t(assets::insertSetEarsAndFins_size);
    else if (id == "hard-surface-bits") data = assets::insertSetHardSurfaceBits, size = size_t(assets::insertSetHardSurfaceBits_size);
    if (!data) return error = "No built-in insert set '" + id + "'", false;
    // Written once per run (the thumbnails and each insert read the file): the app's copy, unless the file there
    // already has exactly these bytes.
    static std::mutex mutex;
    static std::map<std::string, std::string> written;
    std::lock_guard<std::mutex> lock(mutex);
    std::error_code gone; // (the folder can be cleared under a running app: then it is written again)
    if (auto it = written.find(id);
        it != written.end() && std::filesystem::exists(std::filesystem::path(std::u8string(it->second.begin(), it->second.end())), gone))
        return file = it->second, true;
    int len = 0;
    const std::unique_ptr<char, decltype(&std::free)> obj(
        stbi_zlib_decode_malloc(reinterpret_cast<const char*>(data), int(size), &len), &std::free);
    if (!obj || len <= 0) return error = "The built-in insert set '" + id + "' is damaged", false;
    const std::string_view content(obj.get(), size_t(len));
    std::error_code ec;
    const std::string appData = appDataDir();
    std::vector<std::filesystem::path> dirs;
    if (!appData.empty()) dirs.push_back(std::filesystem::path(std::u8string(appData.begin(), appData.end())) / "insert-sets");
    if (const auto tmp = std::filesystem::temp_directory_path(ec); !ec) dirs.push_back(tmp / "sculptforge-insert-sets");
    for (const auto& dir : dirs) {
        const auto target = dir / (id + ".obj");
        bool same = false;
        if (std::ifstream in(target, std::ios::binary); in) {
            const std::string have((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            same = have == content;
        }
        if (!same) {
            std::filesystem::create_directories(dir, ec);
            auto part = target;
            part += ".part";
            {
                std::ofstream out(part, std::ios::binary | std::ios::trunc);
                if (!out || !out.write(content.data(), std::streamsize(content.size())) || !out.flush()) continue;
            }
            std::filesystem::rename(part, target, ec);
            if (ec) {
                std::filesystem::remove(part, ec);
                continue;
            }
        }
        const auto u8 = target.u8string();
        file = written[id] = std::string(u8.begin(), u8.end());
        return true;
    }
    return error = "Couldn't write the built-in insert set '" + id + "' to the app's data folder", false;
}

bool listInsertSet(const std::string& setPath, std::vector<InsertSetItem>& items, std::string& error) {
    items.clear();
    std::string path;
    if (!resolveInsertSetPath(setPath, path, error)) return false;
    const std::filesystem::path dir(std::u8string(path.begin(), path.end()));
    std::error_code ec;
    if (std::filesystem::is_directory(dir, ec)) {
        std::vector<std::string> files;
        for (auto it = std::filesystem::directory_iterator(dir, ec); !ec && it != std::filesystem::directory_iterator();
             it.increment(ec)) {
            std::error_code e2;
            if (!it->is_regular_file(e2)) continue;
            const auto u8 = it->path().u8string();
            std::string file(u8.begin(), u8.end());
            if (insertableExtension(lowerExtension(file))) files.push_back(std::move(file));
        }
        std::sort(files.begin(), files.end());
        if (files.size() > size_t(kInsertSetMaxItems)) files.resize(size_t(kInsertSetMaxItems));
        for (const std::string& f : files) items.push_back({fileStem(f), f, -1});
        if (items.empty()) error = path + " has no .obj, .ply or .glb files";
        return !items.empty();
    }
    if (!insertableExtension(lowerExtension(path))) {
        error = "An insert set is a folder, or an .obj, .ply or .glb file";
        return false;
    }
    std::vector<MeshObject> objects;
    if (!loadInsertObjects(path, objects, error)) return false;
    const std::string stem = fileStem(path);
    for (size_t i = 0; i < objects.size() && i < size_t(kInsertSetMaxItems); ++i)
        items.push_back({objects[i].name.empty() ? stem + " " + std::to_string(i + 1) : objects[i].name, path, int(i)});
    if (items.empty()) error = path + " has no mesh to insert";
    return !items.empty();
}

bool loadInsertSetItem(const std::string& setPath, int index, Mesh& out, std::string& name, std::string& error) {
    std::vector<InsertSetItem> items;
    std::string path;
    if (!resolveInsertSetPath(setPath, path, error)) return false;
    const std::filesystem::path dir(std::u8string(path.begin(), path.end()));
    std::error_code ec;
    if (std::filesystem::is_directory(dir, ec)) {
        if (!listInsertSet(path, items, error)) return false;
        if (index < 0 || index >= int(items.size()))
            return error = "The set has " + std::to_string(items.size()) + " items (index 0-" + std::to_string(items.size() - 1) + ")", false;
        name = items[size_t(index)].name;
        return loadInsertMesh(items[size_t(index)].file, out, error);
    }
    if (!insertableExtension(lowerExtension(path))) {
        error = "An insert set is a folder, or an .obj, .ply or .glb file";
        return false;
    }
    std::vector<MeshObject> objects; // (one read: listing it again would read the file twice)
    if (!loadInsertObjects(path, objects, error)) return false;
    if (index < 0 || index >= int(objects.size()) || index >= kInsertSetMaxItems)
        return error = "The set has " + std::to_string(objects.size()) + " items (index 0-" + std::to_string(int(objects.size()) - 1) + ")", false;
    name = objects[size_t(index)].name.empty() ? fileStem(path) + " " + std::to_string(index + 1) : objects[size_t(index)].name;
    out = std::move(objects[size_t(index)].mesh);
    return true;
}

namespace {

// The shape of `source` for inserting: its triangles and quads only (no mask, paint, UVs, layers or levels),
// centred on its bounds and scaled so its largest side is `size`. False if it has no triangles.
bool normalizedPiece(const Mesh& source, float size, Mesh& out) {
    if (source.triangleCount() == 0 || source.vertexCount() == 0) return false;
    out = Mesh();
    out.positions = source.positions;
    out.triangles = source.triangles;
    if (source.hasQuads()) out.quadPartners = source.quadPartners;
    out.facegroups.assign(out.triangles.size(), 0u);
    const AABB box = out.bounds();
    const glm::vec3 e = box.extent();
    const float largest = std::max({e.x, e.y, e.z});
    const float scale = largest > 1e-12f ? size / largest : 1.0f;
    const glm::vec3 centre = box.center();
    for (auto& p : out.positions) p = (p - centre) * scale;
    out.sanitizeAttributes();
    return true;
}

// Why the active Part can't take an insert. Subdivision levels are no reason (the piece becomes a Part, below).
std::string insertBlocker(const Mesh& mesh) {
    if (!mesh.multires) return dyntopoBlocker(mesh);
    return mesh.tube.empty() ? std::string() : dyntopoBlocker(mesh);
}

} // namespace

// The piece insert_primitive / insert_mesh build: `type` at `size` (the Insert preview builds it once at size 1 and scales it).
bool makeInsertPrimitive(const std::string& type, float size, Mesh& prim, std::string& error) {
    if (type == "sphere") prim = makeIcosphere(3, size * 0.5f);
    else if (type == "cube") prim = makeCube(8, size);
    else if (type == "cylinder") prim = makeCylinder(24, size);
    else if (type == "cone") prim = makeCone(24, size);
    else if (type == "torus") prim = makeTorus(32, size);
    else if (type == "capsule") prim = makeCapsule(24, size);
    else if (type == "quadsphere") prim = makeQuadSphere(8, size);
    else if (type == "pipe") {
        PrimitiveSpec s = primitiveDefaults("pipe", false);
        s.size = size;
        s.segments = 24;
        s.rings = 12;
        prim = makePrimitive(s);
    } else {
        error = "Unknown primitive '" + type + "'";
        return false;
    }
    return true;
}

// The mesh insert_mesh takes: a copy of a Part (part=), a model file (file=) or one item of an insert set (set=, index=).
bool loadInsertSource(const Document& doc, const Args& a, Mesh& source, std::string& label, std::string& error) {
    if (int(a.contains("part")) + int(a.contains("file")) + int(a.contains("set")) != 1) {
        error = "Give part=, file= or set=";
        return false;
    }
    if (a.contains("part")) {
        label = argString(a, "part");
        const int i = doc.findPart(label);
        if (i < 0) {
            error = "No Part named '" + label + "'";
            return false;
        }
        source = doc.partMesh(i);
        return true;
    }
    if (a.contains("set")) return loadInsertSetItem(argString(a, "set"), int(argNumber(a, "index", 0.0)), source, label, error);
    const std::string path = argString(a, "file");
    if (!loadInsertMesh(path, source, error)) return false;
    label = fileStem(path);
    return true;
}

bool normalizedInsertPiece(const Mesh& source, float size, Mesh& out) { return normalizedPiece(source, size, out); }

// The turn insert_primitive / insert_mesh / part_append give a piece: +Y onto the normal nx/ny/nz (`n`), after
// `twist` degrees about +Y.
glm::mat3 insertRotation(const Args& a, glm::vec3& n) {
    n = glm::vec3(float(argNumber(a, "nx", 0.0)), float(argNumber(a, "ny", 1.0)), float(argNumber(a, "nz", 0.0)));
    n = glm::length(n) > 1e-8f ? glm::normalize(n) : glm::vec3(0, 1, 0);
    // Rotate +Y onto the normal.
    const glm::vec3 y(0, 1, 0);
    glm::mat3 rot(1.0f);
    const float c = glm::dot(y, n);
    if (c < -0.9999f) rot = glm::mat3(1, 0, 0, 0, -1, 0, 0, 0, -1);
    else if (c < 0.9999f) {
        const glm::vec3 v = glm::cross(y, n);
        const glm::mat3 k(0, v.z, -v.y, -v.z, 0, v.x, v.y, -v.x, 0);
        rot = glm::mat3(1.0f) + k + k * k * (1.0f / (1.0f + c));
    }
    const float twist = glm::radians(float(argNumber(a, "twist", 0.0)));
    if (twist != 0.0f) { // about the primitive's own axis (Y) first, then onto the normal
        const float cs = std::cos(twist), sn = std::sin(twist);
        rot = rot * glm::mat3(cs, 0, -sn, 0, 1, 0, sn, 0, cs);
    }
    return rot;
}

// sink= moves a piece along the normal by (sink + 0.5) of its height: -0.5 (the default) leaves it half in, as built
// about its middle; 0 rests it on the surface; -1 puts it wholly under.
float insertSinkShift(const Args& a, const Mesh& piece) {
    const double sink = std::clamp(argNumber(a, "sink", -0.5), -1.0, 1.0);
    const AABB box = piece.bounds();
    return box.valid() ? float(sink + 0.5) * box.extent().y : 0.0f;
}

// conform=: each vertex keeps its height over the surface instead of over the flat plane at the drop point. Its foot
// on that plane is projected (along -n) onto the active Part, and it stands `height` out along the surface's normal
// there; `amount` blends from rigid (0) to that (1). A vertex whose foot misses the model stays rigid.
void conformInsert(const Document& doc, std::vector<glm::vec3>& positions, const glm::vec3& at, const glm::vec3& n, float size,
                   float amount) {
    if (amount <= 0.0f) return;
    const Mesh& mesh = doc.mesh;
    const float reach = size * 2.0f;
    for (glm::vec3& p : positions) {
        const float height = glm::dot(p - at, n);
        const glm::vec3 foot = p - n * height;
        RayHit hit;
        if (!surfaceRaycast(mesh, doc.bvh, foot + n * reach, -n, hit) || glm::length(hit.position - foot) > reach) continue;
        // The smooth normal at the hit (the face's own would put steps in the piece on a coarse model).
        const glm::uvec3 t = mesh.triangles[hit.triangle];
        const glm::vec3 a = mesh.positions[t.x], e1 = mesh.positions[t.y] - a, e2 = mesh.positions[t.z] - a, d = hit.position - a;
        const float d11 = glm::dot(e1, e1), d12 = glm::dot(e1, e2), d22 = glm::dot(e2, e2);
        const float det = d11 * d22 - d12 * d12;
        glm::vec3 up = hit.normal;
        if (det > 1e-20f && mesh.normals.size() == mesh.positions.size()) {
            const float v = (d22 * glm::dot(d, e1) - d12 * glm::dot(d, e2)) / det;
            const float w = (d11 * glm::dot(d, e2) - d12 * glm::dot(d, e1)) / det;
            up = mesh.normals[t.x] * (1.0f - v - w) + mesh.normals[t.y] * v + mesh.normals[t.z] * w;
        }
        if (glm::length(up) < 1e-8f) continue;
        up = glm::normalize(up);
        if (glm::dot(up, n) < 0.0f) up = -up;
        p = glm::mix(p, hit.position + up * height, amount);
    }
}

// Places `prim` (built around the origin, its axis +Y) where insert_primitive / insert_mesh say: on the surface
// point, +Y along the normal, turned by twist; `pieces` is it and then a mirrored or turned copy for each symmetry
// image. Nothing in `doc` changes (the Insert preview draws these).
bool placeInsertPieces(const Document& doc, Mesh prim, const Args& a, std::vector<Mesh>& pieces, bool& radial, std::string& error,
                       bool normals) {
    std::vector<SymCopy> mirrors;
    if (!symmetryCopiesArg(a, doc.mesh, mirrors, error)) return false;
    const float size = float(std::max(argNumber(a, "size", 0.2), 1e-4));
    glm::vec3 n;
    const glm::mat3 rot = insertRotation(a, n);
    const glm::vec3 at(float(argNumber(a, "x", 0.0)), float(argNumber(a, "y", 0.0)), float(argNumber(a, "z", 0.0)));
    const glm::vec3 shift = n * insertSinkShift(a, prim);
    for (auto& p : prim.positions) p = at + rot * p + shift;
    conformInsert(doc, prim.positions, at, n, size, float(std::clamp(argNumber(a, "conform", 0.0), 0.0, 1.0)));
    if (normals) prim.recomputeAllNormals();
    // Symmetry: a copy for each mirror image and radial turn (about the same centre as the brushes'). A copy that
    // would land on one already there (inserted on a plane or the radial axis itself) is left out.
    std::vector<Mesh> copies;
    std::vector<glm::vec3> placed{at};
    for (const SymCopy& m : mirrors) {
        const glm::vec3 centre = m.point(at);
        if (std::any_of(placed.begin(), placed.end(),
                        [&](const glm::vec3& p) { return glm::length(centre - p) < size * 0.25f; }))
            continue;
        placed.push_back(centre);
        Mesh copy = prim;
        for (auto& p : copy.positions) p = m.point(p);
        if (m.handedness() < 0.0f) // a reflection turns the triangles inside out: wind them back
            for (auto& t : copy.triangles) std::swap(t.y, t.z);
        if (normals) copy.recomputeAllNormals();
        copies.push_back(std::move(copy));
    }
    radial = false; // (a copy turned other than by a half turn: not just mirrored)
    for (const SymCopy& m : mirrors)
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) radial = radial || (i != j && m.m[i][j] != 0.0f);
    pieces.clear();
    pieces.push_back(std::move(prim));
    for (Mesh& m : copies) pieces.push_back(std::move(m));
    return true;
}

namespace {

// Merges `prim` (built around the origin, its axis +Y) into the active Part as one new face group, placed as
// placeInsertPieces says, with its symmetry copies; one undo step. On a mesh with subdivision levels it is a new
// Part instead.
CommandResult insertPiece(Document& doc, Mesh prim, const Args& a, const std::string& label) {
    std::vector<Mesh> pieces;
    bool radial = false;
    std::string error;
    const float foot = prim.bounds().valid() ? prim.bounds().min.y + insertSinkShift(a, prim) : 0.0f;
    // conform= raycasts the model: a command that only moved its points (a layer weight, a bridge rebuild) left the tree to be rebuilt.
    if (argNumber(a, "conform", 0.0) > 0.0) doc.syncBvh();
    if (!placeInsertPieces(doc, std::move(prim), a, pieces, radial, error)) return {false, error};
    const bool asPart = argBool(a, "new_part", false), levels = subdivLevelCount(doc.mesh) > 0;
    glm::vec3 n;
    const glm::mat3 rot = insertRotation(a, n);
    const glm::vec3 at(float(argNumber(a, "x", 0.0)), float(argNumber(a, "y", 0.0)), float(argNumber(a, "z", 0.0)));
    uint32_t group = 0;
    if (!levels && !asPart) // (a piece that is a Part of its own: group 1)
        for (uint32_t g : doc.mesh.facegroups) group = std::max(group, g);
    const bool masked = argBool(a, "mask", false), maskOriginal = argBool(a, "mask_original", false);
    if (masked && maskOriginal) return {false, "Give mask= or mask_original=, not both"};
    AABB pieceBox; // (the first piece's, not its copies')
    for (const glm::vec3& p : pieces.front().positions) pieceBox.expand(p);
    for (Mesh& m : pieces) {
        m.facegroups.assign(m.triangles.size(), group + 1);
        if (masked) m.mask.assign(m.positions.size(), 1.0f); // (the merge keeps it)
    }
    prim = std::move(pieces.front());
    std::vector<Mesh> copies(std::make_move_iterator(pieces.begin() + 1), std::make_move_iterator(pieces.end()));
    const size_t tris = prim.triangleCount() * (1 + copies.size());
    const auto placement = [&](CommandResult& done) {
        if (!pieceBox.valid()) return;
        done.placedCentre = pieceBox.center();
        done.placedBase = at + n * foot;
        done.placedPoint = at;
        done.placedFrame = rot;
    };
    if (levels || asPart) {
        // Subdivision levels can't take new faces, and Freeze Levels would drop every level but the one shown: the
        // piece becomes a Part of its own beside the active one, so no level changes at all. Undo takes it away.
        std::vector<const Mesh*> pieces{&prim};
        for (const Mesh& c2 : copies) pieces.push_back(&c2);
        Mesh piece = mergeMeshes(pieces);
        const Part& from = doc.activePartInfo();
        const std::string source = from.name;
        const bool visible = from.visible;
        const uint32_t folder = from.folder;
        const Shading shading = from.shading;
        const int litsphere = from.litsphere;
        const PartMaterialSet materialSet = from.materialSet();
        const PartGlass glass = from.glass;
        const AiProvenance ai = from.ai;
        const glm::mat4 place = from.transform; // (a moved linked copy: the piece stays where it was placed)
        const uint32_t was = from.id;
        std::string partName = label;
        if (asPart && !partName.empty()) partName[0] = char(std::toupper(static_cast<unsigned char>(partName[0])));
        const int index = doc.addPart(std::move(piece), doc.uniquePartName(partName), false, doc.activePart + 1);
        Part& added = doc.parts[size_t(index)];
        added.visible = visible;
        added.folder = folder;
        added.shading = shading;
        added.litsphere = litsphere;
        added.setMaterialSet(materialSet);
        added.glass = glass;
        added.ai = ai;
        added.transform = place;
        const std::string name = added.name;
        // new_part= makes it the active Part (the Gizmo and brushes work on it); a levelled source without it stays active.
        if (asPart) doc.selectPart(index);
        doc.recordPartAdded(index, was, "Insert " + label);
        CommandResult done{true, "Inserted " + (copies.empty() ? "a " + label : std::to_string(copies.size() + 1) + " " + label + "s") +
                                     " as the new Part " + name + " (" + std::to_string(tris) + " triangles)" +
                                     (levels ? ": " + source + " has subdivision levels, which stay as they are" : std::string()) +
                                     (maskOriginal ? " (" + source + "'s mask stays: the piece is a Part of its own)" : "")};
        if (asPart) placement(done);
        return done;
    }
    std::vector<const Mesh*> parts{&doc.mesh, &prim};
    for (const Mesh& c2 : copies) parts.push_back(&c2);
    const size_t originalVertices = doc.mesh.vertexCount();
    Mesh merged = mergeMeshes(parts);
    if (maskOriginal) { // the model is masked and the piece (and its copies) is free: it can be sculpted, split or grouped at once
        merged.mask.assign(merged.vertexCount(), 0.0f); // (a masked source Part's piece starts free too)
        std::fill_n(merged.mask.begin(), originalVertices, 1.0f);
    }
    doc.replaceMeshUndoable(std::move(merged), "Insert " + label);
    CommandResult done{true, "Inserted " + (copies.empty() ? "a " + label : std::to_string(copies.size() + 1) + " " + label + (radial ? "s (radial)" : "s (mirrored)")) +
                                 " (" + std::to_string(tris) + " triangles, face group " + std::to_string(group + 1) + ")" +
                                 (maskOriginal ? ", the rest masked" : "")};
    placement(done);
    return done;
}

// A mesh not yet in the scene, moved as a whole (part_append at_origin): positions, their base when layers keep one.
void moveMesh(Mesh& m, glm::vec3 by) {
    for (auto& p : m.positions) p += by;
    for (auto& p : m.base) p += by;
}

// part_append x= y= z=: meshes about to become Parts (one file's objects keep how they sit to each other) stand with
// their joint foot on that surface point, their up (+Y) along the normal, turned by twist. Every attribute comes along
// (a rigid move of positions, layers and normals). `centre`: the middle of their box afterwards.
void standOnSurface(const std::vector<Mesh*>& meshes, const Args& a, glm::vec3& centre, float& size) {
    AABB box;
    for (const Mesh* m : meshes) {
        const AABB b = m->bounds();
        if (b.valid()) { box.expand(b.min); box.expand(b.max); }
    }
    const glm::vec3 foot(box.center().x, box.min.y, box.center().z);
    const glm::vec3 e = box.extent();
    size = std::max({e.x, e.y, e.z});
    glm::vec3 n;
    const glm::mat3 rot = insertRotation(a, n);
    const glm::vec3 at(float(argNumber(a, "x", 0.0)), float(argNumber(a, "y", 0.0)), float(argNumber(a, "z", 0.0)));
    centre = at + rot * (box.center() - foot);
    MeshTransform t;
    t.pivot = foot;
    t.rotate = glm::quat_cast(rot);
    t.translate = at - foot;
    for (Mesh* m : meshes) {
        BVH bvh;
        bvh.build(*m);
        TransformSession session;
        if (!session.begin(*m, {}, Symmetry{false, false, false}, foot)) continue;
        session.apply(*m, t);
        session.finish(*m, bvh, "Place"); // (not an undo step: the mesh isn't in the scene yet)
    }
}

// Symmetry for a dropped Part: `m` gains a mirrored (or turned) copy of itself for each image of the drop point `at`
// that isn't within a quarter of `size` of one already there (a drop on the mirror plane isn't doubled).
void addSymmetryImages(Mesh& m, const std::vector<SymCopy>& mirrors, const glm::vec3& at, float size) {
    std::vector<glm::vec3> placed{at};
    std::vector<Mesh> copies;
    for (const SymCopy& s : mirrors) {
        const glm::vec3 there = s.point(at);
        if (std::any_of(placed.begin(), placed.end(), [&](const glm::vec3& p) { return glm::length(there - p) < size * 0.25f; }))
            continue;
        placed.push_back(there);
        Mesh copy = m;
        for (auto& p : copy.positions) p = s.point(p);
        for (auto& p : copy.base) p = s.point(p);
        for (auto& l : copy.layers)
            for (auto& d : l.delta) d = s.dir(d);
        if (s.handedness() < 0.0f) {
            for (auto& t : copy.triangles) std::swap(t.y, t.z);
            for (size_t i = 0; i + 2 < copy.uvs.size(); i += 3) std::swap(copy.uvs[i + 1], copy.uvs[i + 2]);
        }
        copy.recomputeAllNormals();
        copies.push_back(std::move(copy));
    }
    if (copies.empty()) return;
    std::vector<const Mesh*> all{&m};
    for (const Mesh& c : copies) all.push_back(&c);
    Mesh merged = mergeMeshes(all);
    m = std::move(merged);
}

} // namespace

void registerPartCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;
    const ParamSpec indexParam{"index", T::Number, "Part index (0 = top of the list). Default: the active one.", false};
    const ParamSpec nameParam{"name", T::String, "Part name (instead of index).", false};

    reg.add({"part_list", "List the Parts (separate meshes) in the scene.", {},
             [](Document& doc, const Args&) -> CommandResult {
                 std::string out = std::to_string(doc.partCount()) + " Part" + (doc.partCount() == 1 ? "" : "s") + ":";
                 for (int i = 0; i < doc.partCount(); ++i) {
                     const Part& s = doc.parts[size_t(i)];
                     out += "\n" + std::to_string(i) + ". " + s.name + " (" + countText(doc.partMesh(i).triangleCount());
                     if (subdivLevelCount(doc.partMesh(i))) out += ", " + subdivLevelText(doc.partMesh(i));
                     if (const int links = doc.linkCount(i); links > 1) out += ", linked x" + std::to_string(links);
                     if (doc.parts[size_t(i)].mirrorOf) {
                         const int m = doc.partIndex(doc.parts[size_t(i)].mirrorOf);
                         if (m >= 0) out += ", mirror of " + doc.parts[size_t(m)].name;
                     }
                     if (i == doc.activePart) out += ", active";
                     if (!s.visible) out += ", hidden";
                     if (s.boolean != PartBoolean::None) out += std::string(", Boolean ") + partBooleanName(s.boolean);
                     if (const int f = doc.partFolderIndex(s.folder); f >= 0) out += ", in " + doc.partFolders[size_t(f)].name;
                     out += ")";
                 }
                 for (const PartFolder& f : doc.partFolders) {
                     int n = 0;
                     for (const Part& s : doc.parts) n += s.folder == f.id ? 1 : 0;
                     out += "\nFolder " + f.name + " (" + std::to_string(n) + " Part" + (n == 1 ? "" : "s") +
                            (f.collapsed ? ", collapsed" : "") + ")";
                 }
                 return {true, out};
             }});

    reg.add({"part_select",
             "Make a Part the active one: brushes and commands work on it. While Solo is on (only the active Part shown) "
             "the Part picked becomes the solo one; otherwise it is shown.",
             {indexParam, nameParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 if (!a.contains("index") && !a.contains("name")) return {false, "Give index= or name="};
                 const int i = targetPart(doc, a);
                 if (i < 0) return notFound(a);
                 const bool solo = doc.soloOn(); // (asked before the active Part changes)
                 doc.selectPart(i);
                 doc.parts[size_t(i)].visible = true; // you can't sculpt what you can't see
                 if (solo) // Solo stays on: the Part picked is the one shown, the one before it goes back out (its memory of what was shown stays)
                     for (int k = 0; k < doc.partCount(); ++k)
                         if (k != i) doc.parts[size_t(k)].visible = false;
                 return {true, "Active Part: " + doc.parts[size_t(i)].name};
             }});

    reg.add({"part_append",
             "Add a new Part: a primitive (sphere, cube, plane) placed beside the visible model, or a model file. "
             "It becomes the active Part.",
             {{"type", T::String, "'sphere' (default), 'cube', 'plane', 'cylinder', 'cone', 'torus', 'capsule', 'pipe', 'icosphere', 'quadsphere', or the shape pack: 'roundedbox', 'roundedcylinder', 'dome', 'bowl', 'egg', 'taperedbox', 'prism', 'star', 'gear', 'arch', 'stairs', 'ibeam', 'angle', 'channel', 'thread', 'coil', 'knot', 'link'.", false},
              {"path", T::String, "Model file to append instead of a primitive (.obj, .glb, .fbx, .ply, .stl, .usd...).", false},
              {"unit", T::String, "Unit of the numbers in an STL, OBJ or PLY file (mm, cm, m, in), as open's.", false},
              {"keep_winding", T::Bool, "A model file: keep its triangle winding as it is (open's keep_winding).", false},
              {"name", T::String, "Name for the new Part.", false},
              {"size", T::Number, "Primitive size relative to the largest visible Part (0.05-2). Default 0.35.", false},
              {"low_poly", T::Bool, "The low-poly cage for Polygon mode (12 segments, 1 ring, fan caps; a 1-cell cube) instead of the dense sculpting mesh. Default false.", false},
              {"segments", T::Number, "Primitive settings (part_primitive has them all): around the axis; cube, plane, quad sphere: cells per side; spheres: subdivisions.", false},
              {"rings", T::Number, "Along the side; torus: around the tube.", false},
              {"caps", T::Number, "Cylinder, cone: 0 open, 1 a fan, 2-8 rings of quads.", false},
              {"quad_caps", T::Bool, "Caps as an all-quad grid (segments become a multiple of 4).", false},
              {"radius", T::Number, "As a fraction of half the size (0.02-1).", false},
              {"radius2", T::Number, "Cone: top radius; torus: tube radius; pipe: inner radius.", false},
              {"height", T::Number, "As a fraction of the size (0.02-1).", false},
              {"count", T::Number, "The shape pack's whole number (teeth, sides, turns, steps...; part_primitive lists them).", false},
              {"count2", T::Number, "Knot: twists.", false},
              {"amount", T::Number, "The shape pack's fraction (bevel, tooth depth, thickness...; part_primitive lists them).", false},
              {"axis", T::String, "The shape's axis: y (up, the default), x or z.", false},
              {"at_origin", T::Bool, "Centre the new Part's bounding box on the world origin 0,0,0 instead of placing it beside the "
                                     "visible model on +X, so symmetry works at once. Default false.", false},
              {"x", T::Number, "With y and z: stand the new Part on this surface point of the active Part (its foot there) instead of beside the model.", false},
              {"y", T::Number, "surface point y", false},
              {"z", T::Number, "surface point z", false},
              {"nx", T::Number, "surface normal x: the new Part's up", false},
              {"ny", T::Number, "surface normal y", false},
              {"nz", T::Number, "surface normal z", false},
              {"twist", T::Number, "with x, y, z: turn about the normal in degrees", false},
              {"symmetry", T::String, "with x, y, z: mirror axes; the new Part holds a mirrored copy across each plane too", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const bool drop = a.contains("x") && a.contains("y") && a.contains("z");
                 const bool atOrigin = !drop && argBool(a, "at_origin", false);
                 std::vector<SymCopy> mirrors;
                 glm::vec3 dropAt(0.0f), dropCentre(0.0f);
                 float dropSize = 0.0f;
                 glm::mat4 place(1.0f); // (the drop point is in the active Part's space: the new Part sits in it too)
                 if (drop) {
                     std::string error;
                     if (!symmetryCopiesArg(a, doc.mesh, mirrors, error)) return {false, error};
                     dropAt = glm::vec3(float(argNumber(a, "x", 0.0)), float(argNumber(a, "y", 0.0)), float(argNumber(a, "z", 0.0)));
                     place = doc.activePartInfo().transform;
                 }
                 const auto placement = [&](CommandResult done) {
                     if (!drop) return done;
                     glm::vec3 n;
                     done.placedFrame = insertRotation(a, n);
                     done.placedCentre = dropCentre;
                     done.placedBase = done.placedPoint = dropAt;
                     return done;
                 };
                 Mesh m;
                 std::string name;
                 PartGlass glass; // (a file's single object keeps its glass)
                 int litsphere = kLitSphereScene; // (and a project's Part its own material)
                 PartMaterialSet materialSet;
                 std::optional<PrimitiveSpec> spec; // a primitive: its settings stay editable (core/PrimitiveKit.h)
                 if (a.contains("path")) {
                     // Load through `open` into a scratch document, so every format and its attributes work;
                     // each object in the file becomes its own Part.
                     Document scratch;
                     const std::string path = argString(a, "path");
                     Args openArgs{{"path", path}};
                     if (a.contains("unit")) openArgs["unit"] = argString(a, "unit");
                     if (a.contains("keep_winding")) openArgs["keep_winding"] = argBool(a, "keep_winding", false);
                     CommandResult r = CommandRegistry().execute(scratch, "open", openArgs);
                     if (!r.ok) return r;
                     if (scratch.partCount() == 1) {
                         if (scratch.mesh.triangleCount() == 0) return {false, path + " has no mesh to append"};
                         m = std::move(scratch.mesh);
                         glass = scratch.parts[0].glass;
                         litsphere = scratch.parts[0].litsphere;
                         materialSet = scratch.parts[0].materialSet();
                         if (atOrigin && m.bounds().valid()) moveMesh(m, -m.bounds().center());
                         name = fileStem(path);
                     } else {
                         const int first = doc.partCount();
                         const uint32_t was = doc.activePartInfo().id;
                         UndoBatchScope batch(true); // (one undo step for every object, or the MCP batch's own)
                         size_t tris = 0;
                         if (atOrigin) { // the objects keep how they sit to each other; their joint box centres
                             AABB box;
                             for (int i = 0; i < scratch.partCount(); ++i) {
                                 const AABB b = scratch.partMesh(i).bounds();
                                 if (b.valid()) { box.expand(b.min); box.expand(b.max); }
                             }
                             if (box.valid())
                                 for (int i = 0; i < scratch.partCount(); ++i) moveMesh(scratch.partMesh(i), -box.center());
                         }
                         if (drop) {
                             std::vector<Mesh*> group;
                             for (int i = 0; i < scratch.partCount(); ++i) group.push_back(&scratch.partMesh(i));
                             standOnSurface(group, a, dropCentre, dropSize);
                             for (Mesh* g : group) addSymmetryImages(*g, mirrors, dropAt, dropSize);
                         }
                         for (int i = 0; i < scratch.partCount(); ++i) {
                             tris += scratch.partMesh(i).triangleCount();
                             const int added = doc.addPart(std::move(scratch.partMesh(i)), scratch.parts[size_t(i)].name, false);
                             doc.parts[size_t(added)].glass = scratch.parts[size_t(i)].glass;
                             doc.parts[size_t(added)].transform = place * doc.parts[size_t(added)].transform;
                             doc.parts[size_t(added)].litsphere = scratch.parts[size_t(i)].litsphere;
                             doc.parts[size_t(added)].setMaterialSet(scratch.parts[size_t(i)].materialSet());
                         }
                         doc.selectPart(first);
                         for (int i = 0; i < scratch.partCount(); ++i) doc.recordPartAdded(first + i, was);
                         return placement({true, "Appended " + std::to_string(scratch.partCount()) + " Parts from " + path + " (" +
                                                     countText(tris) + ")"});
                     }
                 } else {
                     const std::string type = argString(a, "type", "sphere");
                     if (!isPrimitiveType(type))
                         return {false, "Unknown primitive '" + type +
                                            "' (sphere, cube, plane, cylinder, cone, torus, capsule, pipe, icosphere, quadsphere, "
                                            "roundedbox, roundedcylinder, dome, bowl, egg, taperedbox, prism, star, gear, arch, "
                                            "stairs, ibeam, angle, channel, thread, coil, knot, link)"};
                     // Sized from the largest visible Part (so repeated appends neither grow nor shrink),
                     // placed beside everything shown.
                     const AABB scene = doc.visibleBounds();
                     float extent = 0.0f;
                     for (int i = 0; i < doc.partCount(); ++i) {
                         const Mesh& sm = doc.partMesh(i);
                         if (!doc.parts[size_t(i)].visible || !sm.vertexCount()) continue;
                         const glm::vec3 e = sm.bounds().extent();
                         extent = std::max({extent, e.x, e.y, e.z});
                     }
                     if (extent <= 0.0f) extent = 2.0f;
                     const float size = extent * float(std::clamp(argNumber(a, "size", 0.35), 0.05, 2.0));
                     // The dense sculpting mesh Append has always made, or the low-poly cage; the settings given here
                     // (and later, part_primitive) override either.
                     PrimitiveSpec s = primitiveDefaults(type, argBool(a, "low_poly", false));
                     s.size = size;
                     if (a.contains("segments")) s.segments = int(std::lround(argNumber(a, "segments", s.segments)));
                     if (a.contains("rings")) s.rings = int(std::lround(argNumber(a, "rings", s.rings)));
                     if (a.contains("caps")) s.caps = int(std::lround(argNumber(a, "caps", s.caps)));
                     if (a.contains("quad_caps")) s.quadCaps = argBool(a, "quad_caps", s.quadCaps);
                     if (a.contains("radius")) s.radius = float(argNumber(a, "radius", s.radius));
                     if (a.contains("radius2")) s.radius2 = float(argNumber(a, "radius2", s.radius2));
                     if (a.contains("height")) s.height = float(argNumber(a, "height", s.height));
                     if (a.contains("count")) s.count = int(std::lround(argNumber(a, "count", s.count)));
                     if (a.contains("count2")) s.count2 = int(std::lround(argNumber(a, "count2", s.count2)));
                     if (a.contains("amount")) s.amount = float(argNumber(a, "amount", s.amount));
                     if (a.contains("axis")) {
                         const std::string ax = argString(a, "axis", "y");
                         if (ax != "x" && ax != "y" && ax != "z") return {false, "axis must be x, y or z"};
                         s.axis = ax == "x" ? 0 : ax == "y" ? 1 : 2;
                     }
                     // Beside the model on +X, at its middle height; at_origin: the primitive is built about its own centre,
                     // so the identity placement puts that centre (and its box) on 0,0,0.
                     const glm::vec3 at = scene.valid() && !atOrigin && !drop
                                              ? glm::vec3(scene.max.x + size * 0.6f, scene.center().y, scene.center().z)
                                              : glm::vec3(0.0f);
                     s.placement = glm::translate(glm::mat4(1.0f), at);
                     clampPrimitiveSpec(s);
                     m = makePrimitive(s);
                     spec = s;
                     name = type;
                     if (!name.empty()) name[0] = char(std::toupper(static_cast<unsigned char>(name[0])));
                     if (type == "quadsphere") name = "QuadSphere";
                     const std::vector<std::string>& firstTen = primitiveGroups().front().types;
                     if (std::find(firstTen.begin(), firstTen.end(), type) == firstTen.end()) name = primitiveLabel(type); // the pack: "Rounded Box"...
                 }
                 if (a.contains("name")) name = argString(a, "name");
                 if (drop) {
                     standOnSurface({&m}, a, dropCentre, dropSize);
                     addSymmetryImages(m, mirrors, dropAt, dropSize);
                     spec.reset(); // (the settings would rebuild it where it was made, without its twin)
                 }
                 const size_t tris = m.triangleCount();
                 const uint32_t was = doc.activePartInfo().id;
                 const bool solo = doc.soloOn();
                 const int i = doc.addPart(std::move(m), name);
                 doc.parts[size_t(i)].glass = glass;
                 if (drop) doc.parts[size_t(i)].transform = place;
                 doc.parts[size_t(i)].litsphere = litsphere;
                 doc.parts[size_t(i)].setMaterialSet(materialSet);
                 doc.recordPartAdded(i, was, "Append Part", solo); // (an undo step: undo takes the Part away and makes the one before active again)
                 if (spec) setPrimitiveSpec(*doc.parts[size_t(i)].data, *spec, doc.partUndo(i).revision());
                 return placement({true, "Appended Part " + doc.parts[size_t(i)].name + " (" + countText(tris) + ")"});
             }});

    const std::vector<ParamSpec> placeParams{
        {"x", T::Number, "surface point x", true}, {"y", T::Number, "surface point y", true}, {"z", T::Number, "surface point z", true},
        {"nx", T::Number, "surface normal x", false}, {"ny", T::Number, "surface normal y", false}, {"nz", T::Number, "surface normal z", false},
        {"size", T::Number, "size in scene units (default 0.2)", false},
        {"twist", T::Number, "turn about the normal in degrees (default 0)", false},
        {"sink", T::Number, "how deep the piece sits, in its heights: -0.5 half in (default), 0 resting on the surface, -1 wholly under, 1 one height above", false},
        {"conform", T::Number, "0 to 1: how far the piece bends to hug the surface it lands on (default 0, rigid)", false},
        {"symmetry", T::String, "mirror axes, e.g. \"x\" or \"xz\": a mirrored copy across each plane (#43; default none)", false},
        {"mask", T::Bool, "mask the inserted piece (and its mirrored copies), so you can sculpt around it without touching it (default false)", false},
        {"new_part", T::Bool, "the piece (and its copies) becomes a Part of its own, and the active one, instead of joining the active Part (default false)", false},
        {"mask_original", T::Bool, "the opposite: mask the whole model that was there and leave the piece unmasked, so the piece can be sculpted, split or given a face group at once (default false; not with mask). A Part with subdivision levels keeps its mask: the piece is a Part of its own.", false}};
    std::vector<ParamSpec> primitiveParams{{"type", T::String, "sphere, cube, cylinder, cone, torus, capsule, pipe or quadsphere", false}};
    primitiveParams.insert(primitiveParams.end(), placeParams.begin(), placeParams.end());
    reg.add({"insert_primitive",
             "Insert a primitive into the active Part where the surface is (#34): its axis along the surface "
             "normal, its centre on the surface, as one new face group; one undoable step.",
             primitiveParams,
             [](Document& doc, const Args& a) -> CommandResult {
                 const std::string blocked = insertBlocker(doc.mesh);
                 if (!blocked.empty()) return {false, "Can't insert: " + blocked};
                 const std::string type = argString(a, "type", "sphere");
                 const float size = float(std::max(argNumber(a, "size", 0.2), 1e-4));
                 Mesh prim;
                 std::string error;
                 if (!makeInsertPrimitive(type, size, prim, error)) return {false, error};
                 return insertPiece(doc, std::move(prim), a, type);
             }});

    std::vector<ParamSpec> meshParams{
        {"part", T::String, "insert a copy of this Part (by name)", false},
        {"file", T::String, "insert the mesh in this model file (.obj, .ply or .glb)", false},
        {"set", T::String, "insert one item of this insert set: a folder of model files, a file with several objects, or builtin:creature-bones (the built-in Creature bones)", false},
        {"index", T::Number, "with set=: which item (0 = the first; insert_set_items lists them)", false}};
    meshParams.insert(meshParams.end(), placeParams.begin(), placeParams.end());
    reg.add({"insert_mesh",
             "Insert your own mesh into the active Part where the surface is (#34), placed like insert_primitive: "
             "a copy of another Part, a model file, or one item of an insert set (a folder or a multi-object file), scaled so its largest side is `size`, its up (+Y) axis "
             "along the surface normal, as one new face group; one undoable step.",
             meshParams,
             [](Document& doc, const Args& a) -> CommandResult {
                 const std::string blocked = insertBlocker(doc.mesh);
                 if (!blocked.empty()) return {false, "Can't insert: " + blocked};
                 Mesh source;
                 std::string label, error;
                 if (!loadInsertSource(doc, a, source, label, error)) return {false, error};
                 Mesh piece;
                 if (!normalizedPiece(source, float(std::max(argNumber(a, "size", 0.2), 1e-4)), piece))
                     return {false, label + " has no mesh to insert"};
                 return insertPiece(doc, std::move(piece), a, label);
             }});

    reg.add({"insert_set_items",
             "List the items of an insert set (a folder of .obj / .ply / .glb files, or one file with several "
             "objects, or builtin:creature-bones), in the order insert_mesh set=<path> index=<n> numbers them.",
             {{"set", T::String, "the folder or file, or builtin:creature-bones", true}},
             [](Document&, const Args& a) -> CommandResult {
                 std::vector<InsertSetItem> items;
                 std::string error;
                 if (!listInsertSet(argString(a, "set"), items, error)) return {false, error};
                 std::string out = std::to_string(items.size()) + " item" + (items.size() == 1 ? "" : "s") + ":";
                 for (size_t i = 0; i < items.size(); ++i) out += "\n" + std::to_string(i) + ". " + items[i].name;
                 return {true, out};
             }});

    reg.add({"part_duplicate",
             "Copy a Part (with its layers and attributes) and make the copy active; the copy is numbered (Head -> "
             "Head.01, Head.02, ...) and sits right below it. `indices` copies several Parts at once; `folder` copies a "
             "whole folder (its Parts, in the same order) into a new folder named after it. One undo step, however many copies.",
             {indexParam, nameParam,
              {"indices", T::String, "Several Parts at once: their indices separated by commas (1,3,4).", false},
              {"folder", T::String, "A folder to copy with all its Parts into a new folder (Arm -> Arm 2).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 std::vector<uint32_t> ids; // by id: the list shifts as the copies come in
                 uint32_t newFolder = 0;
                 std::string folderNote;
                 if (a.contains("folder")) {
                     const int f = doc.findPartFolder(argString(a, "folder"));
                     if (f < 0) return {false, "No folder named '" + argString(a, "folder") + "'"};
                     const PartFolder from = doc.partFolders[size_t(f)];
                     for (const Part& p : doc.parts)
                         if (p.folder == from.id) ids.push_back(p.id);
                     if (ids.empty()) return {false, "The folder " + from.name + " has no Parts to copy"};
                     newFolder = doc.addPartFolder(from.name);
                     doc.partFolders[size_t(doc.partFolderIndex(newFolder))].collapsed = from.collapsed;
                     folderNote = " in the new folder " + doc.partFolders[size_t(doc.partFolderIndex(newFolder))].name;
                 } else if (a.contains("indices")) {
                     std::stringstream list(argString(a, "indices"));
                     for (std::string item; std::getline(list, item, ',');) {
                         char* end = nullptr;
                         const long i = std::strtol(item.c_str(), &end, 10);
                         if (end == item.c_str() || i < 0 || i >= doc.partCount()) return {false, "No such Part: '" + item + "'"};
                         if (std::find(ids.begin(), ids.end(), doc.parts[size_t(i)].id) == ids.end())
                             ids.push_back(doc.parts[size_t(i)].id);
                     }
                     if (ids.empty()) return {false, "No Parts to copy"};
                     std::sort(ids.begin(), ids.end(), [&](uint32_t x, uint32_t y) { return doc.partIndex(x) < doc.partIndex(y); });
                 } else {
                     const int i = targetPart(doc, a);
                     if (i < 0) return notFound(a);
                     ids.push_back(doc.parts[size_t(i)].id);
                 }
                 int end = 0; // a folder's copies go below its last Part, together
                 for (uint32_t id : ids) end = std::max(end, doc.partIndex(id) + 1);
                 const uint32_t returnTo = doc.activePartInfo().id;
                 int added = -1;
                 std::vector<uint32_t> made;
                 const bool solo = doc.soloOn();
                 for (uint32_t id : ids) {
                     const int i = doc.partIndex(id);
                     added = duplicateOnePart(doc, i, newFolder ? end : i + 1, newFolder);
                     made.push_back(doc.parts[size_t(added)].id);
                     if (newFolder) ++end;
                 }
                 auto step = std::make_shared<PartStep>(); // one step, in the last (active) copy's history: undo takes every copy and the new folder away
                 step->id = made.back();
                 step->at = added;
                 step->returnTo = returnTo;
                 made.pop_back();
                 step->copies = std::move(made);
                 step->folderId = newFolder;
                 if (solo) doc.soloFollowsNew(*step);
                 UndoRecord rec;
                 rec.label = newFolder ? "Duplicate Folder" : ids.size() == 1 ? "Duplicate Part" : "Duplicate Parts";
                 rec.part = std::move(step);
                 doc.undo.push(std::move(rec));
                 if (ids.size() == 1) return {true, "Duplicated as " + doc.parts[size_t(added)].name};
                 return {true, "Duplicated " + std::to_string(ids.size()) + " Parts" + folderNote};
             }});

    reg.add({"part_duplicate_linked",
             "Linked Duplicate: a new Part sharing the Part's mesh, with its own place in the scene (#94). "
             "Sculpting, painting or masking any linked Part changes them all; move each with the Gizmo or "
             "`transform`. One GPU mesh for all of them. Undoable.",
             {indexParam, nameParam,
              {"offset", T::String, "Where the copy goes relative to the Part, x,y,z in world units. Default: beside "
                                    "it on +X.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int i = targetPart(doc, a);
                 if (i < 0) return notFound(a);
                 if (doc.partMesh(i).triangleCount() == 0) return {false, doc.parts[size_t(i)].name + " is empty"};
                 glm::vec3 offset(doc.partBounds(i).extent().x * 1.15f, 0.0f, 0.0f);
                 if (a.contains("offset") && !parseVec3(argString(a, "offset"), offset))
                     return {false, "Bad offset '" + argString(a, "offset") + "' (expected x,y,z)"};
                 const int added = doc.linkedDuplicate(i, offset);
                 return {true, "Linked duplicate " + doc.parts[size_t(added)].name + " (" +
                                   std::to_string(doc.linkCount(added)) + " linked Parts share the mesh)"};
             }});

    reg.add({"part_mirror_copy",
             "Mirror Copy: a linked copy of the Part standing as its mirror image across a plane (X, Y or Z, through the "
             "world's centre or the Part's own). It follows live: sculpt or paint either and both change, move either "
             "and the other moves mirrored. Undoable; Apply (`part_mirror_apply`) makes it real geometry.",
             {indexParam, nameParam,
              {"axis", T::String, "The plane's normal: x, y or z. Default: x.", false},
              {"about", T::String, "`world` (the plane goes through the world's centre) or `part` (through the Part's centre). "
                                   "Default: world.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int i = targetPart(doc, a);
                 if (i < 0) return notFound(a);
                 if (doc.partMesh(i).triangleCount() == 0) return {false, doc.parts[size_t(i)].name + " is empty"};
                 const std::string axisName = argString(a, "axis", "x");
                 const std::string about = argString(a, "about", "world");
                 if (axisName != "x" && axisName != "y" && axisName != "z") return {false, "Bad axis '" + axisName + "' (x, y or z)"};
                 if (about != "world" && about != "part") return {false, "Bad about '" + about + "' (world or part)"};
                 const int axis = axisName[0] - 'x';
                 glm::vec3 plane(0.0f);
                 if (about == "part") plane = doc.partBounds(i).center();
                 const int added = doc.mirrorCopy(i, axis, plane);
                 return {true, "Mirror copy " + doc.parts[size_t(added)].name + " across " + (about == "part" ? "the Part's " : "the world's ") +
                                   char('X' + axis) + " plane"};
             }});

    reg.add({"part_mirror_apply",
             "Apply a Mirror Copy: it becomes real geometry, its own mesh with the mirror folded in, and no longer follows "
             "the Part. Not undoable (its edit history starts fresh), like Make Unique.",
             {indexParam, nameParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int i = targetPart(doc, a);
                 if (i < 0) return notFound(a);
                 if (!doc.applyMirror(i)) return {false, doc.parts[size_t(i)].name + " isn't a Mirror Copy"};
                 return {true, doc.parts[size_t(i)].name + " is real geometry now"};
             }});

    reg.add({"part_mirror_follow",
             "Mirror Copy: let the copy and its Part be moved and turned apart (`follow` false: each on its own, the mesh still "
             "shared and mirrored, Local symmetry still about the mesh's own centre and axes), or Re-mirror (`follow` true: the "
             "copy snaps back to the mirrored place and the pair follows each other again). Undoable.",
             {indexParam, nameParam,
              {"follow", T::Bool, "true = Re-mirror and follow; false = move apart. Default: true.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int i = targetPart(doc, a);
                 if (i < 0) return notFound(a);
                 if (doc.mirrorPartner(i) < 0) return {false, doc.parts[size_t(i)].name + " isn't part of a Mirror Copy"};
                 const bool follow = argBool(a, "follow", true);
                 if (!doc.setMirrorFollow(i, follow))
                     return {true, doc.parts[size_t(i)].name + (follow ? " already follows its mirror" : " is already moved apart")};
                 return {true, follow ? "Re-mirrored: " + doc.parts[size_t(i)].name + " follows its mirror again"
                                      : doc.parts[size_t(i)].name + " moves apart from its mirror"};
             }});

    reg.add({"part_make_unique",
             "Make Unique: give a linked Part its own copy of the mesh, so it no longer changes with the others "
             "(#94). It stays where it is; its edit history starts fresh.",
             {indexParam, nameParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int i = targetPart(doc, a);
                 if (i < 0) return notFound(a);
                 if (!doc.makeUnique(i)) return {false, doc.parts[size_t(i)].name + " isn't linked"};
                 return {true, doc.parts[size_t(i)].name + " is unique now"};
             }});

    reg.add({"part_delete", "Delete a Part. Undoable: undo brings it back with its mesh, place in the list and folder. The last Part can't be deleted.",
             {indexParam, nameParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int i = targetPart(doc, a);
                 if (i < 0) return notFound(a);
                 if (doc.partCount() == 1) return {false, "The scene needs at least one Part"};
                 const std::string name = doc.parts[size_t(i)].name;
                 doc.removePartUndoable(i);
                 return {true, "Deleted Part " + name};
             }});

    reg.add({"part_rename", "Rename a Part (undoable).",
             {{"to", T::String, "The new name.", true}, indexParam, nameParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int i = targetPart(doc, a);
                 if (i < 0) return notFound(a);
                 std::string to = argString(a, "to");
                 if (to.empty()) return {false, "The name can't be empty"};
                 if (doc.parts[size_t(i)].name != to) to = doc.uniquePartName(to);
                 doc.renamePart(i, to);
                 return {true, "Renamed to " + to};
             }});

    reg.add({"part_visibility", "Show or hide a Part (one undo step). Hidden Parts aren't drawn, picked or exported.",
             {{"visible", T::Bool, "true to show, false to hide. Default: toggle.", false}, indexParam, nameParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int i = targetPart(doc, a);
                 if (i < 0) return notFound(a);
                 Part& s = doc.parts[size_t(i)];
                 const bool show = argBool(a, "visible", !s.visible);
                 doc.editVisibility(show ? "Show Part" : "Hide Part", [&] {
                     doc.parts[size_t(i)].visible = show;
                     doc.parts[size_t(i)].shownBeforeSolo = -1; // a hand edit ends Solo's memory
                 });
                 doc.modified = true;
                 return {true, s.name + (s.visible ? " shown" : " hidden")};
             }});

    reg.add({"part_shading",
             "Shade a Part smooth or flat (faceted), or as the scene's Flat shading setting says (default).",
             {{"mode", T::String, "default, smooth or flat.", true}, indexParam, nameParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int i = targetPart(doc, a);
                 if (i < 0) return notFound(a);
                 Shading mode;
                 if (!parseShading(argString(a, "mode"), mode))
                     return {false, "Unknown shading '" + argString(a, "mode") + "' (default, smooth, flat)"};
                 Part& s = doc.parts[size_t(i)];
                 if (s.shading != mode) doc.modified = true;
                 s.shading = mode;
                 return {true, s.name + " shading: " + shadingName(mode)};
             }});

    // A Lit Sphere material of its own (the material picker's This Part): the view shades the Part with it instead of
    // the scene's material; the scene's shading mode (Lit Sphere / PBR), vertex paint and Unlit apply as before.
    reg.add({"part_material",
             "Give a Part its own Lit Sphere material, or let it follow the scene's material again (the default).",
             {{"material", T::String, "A Lit Sphere name (as set_material), studio, or scene (the scene's material).", true},
              {"all", T::Bool, "Every Part instead of one (scene: one material for the whole scene again). Default false.", false},
              indexParam, nameParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 const bool all = argBool(a, "all", false);
                 const int i = all ? doc.activePart : targetPart(doc, a);
                 if (i < 0) return notFound(a);
                 std::string want = argString(a, "material");
                 std::string lower = want;
                 for (char& c : lower) c = char(std::tolower(static_cast<unsigned char>(c)));
                 int index = kLitSphereScene;
                 if (lower == "studio") index = -1;
                 else if (lower != "scene" && lower != "default" && !lower.empty()) {
                     index = findLitSphere(want);
                     if (index < 0 || !isLitSphereListed(index)) return {false, "No Lit Sphere called '" + want + "'"};
                 }
                 const std::string shown = index < 0 ? std::string("Studio") : std::string(litsphereName(index));
                 auto step = std::make_shared<PartStep>(); // one undo step: each changed Part's material before
                 step->isLitsphere = true;
                 step->id = doc.activePartInfo().id;
                 auto set = [&](Part& s) {
                     if (s.litsphere == index) return;
                     step->lit.emplace_back(s.id, s.litsphere);
                     s.litsphere = index;
                 };
                 std::string msg;
                 if (all) {
                     for (Part& s : doc.parts) set(s);
                     msg = index == kLitSphereScene ? std::string("Every Part follows the scene's material") : "Every Part's material: " + shown;
                 } else {
                     Part& s = doc.parts[size_t(i)];
                     set(s);
                     msg = index == kLitSphereScene ? s.name + " material: the scene's" : s.name + " material: " + shown;
                 }
                 if (!step->lit.empty()) {
                     UndoRecord rec;
                     rec.label = "Part Material";
                     rec.part = std::move(step);
                     doc.undo.push(std::move(rec));
                     doc.modified = true;
                 }
                 return {true, msg};
             }});

    reg.add({"part_glass",
             "Make a Part glass, water or diamond (or ordinary again): how see-through it is, its index of refraction, "
             "the tint it takes on through its thickness and how frosted it is. The view draws the opaque scene behind it "
             "shifted by the refracted view ray (screen space: only what is on screen can show through bent) and blurred by "
             "the roughness, the edges reflecting the environment more (Fresnel) and thicker glass tinted deeper; nothing is "
             "ray traced, and dispersion and caustics belong to the Render Bridge. Saved in the project and in glTF.",
             {{"preset", T::String, "water, glass or diamond (sets the whole look first), or none to make the Part ordinary.", false},
              {"transmission", T::Number, "0-1: 0 is an ordinary Part, 1 clear glass.", false},
              {"ior", T::Number, "Index of refraction, 1-2.5 (water 1.33, glass 1.5, diamond 2.42).", false},
              {"tint", T::String, "The colour at full depth (#rrggbb, r,g,b or a name); white is clear.", false},
              {"depth", T::Number, "How much glass gives the full tint, in quarter-sizes of the Part (0.05-8, default 1).", false},
              {"roughness", T::Number, "0-1: 0 polished, the scene behind shows sharp; higher is frosted (the view behind blurred, Frosted Glass 0.4).", false},
              indexParam, nameParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int i = targetPart(doc, a);
                 if (i < 0) return notFound(a);
                 PartGlass g = doc.parts[size_t(i)].glass;
                 bool given = false;
                 if (a.contains("preset")) {
                     const std::string name = argString(a, "preset");
                     if (name == "none" || name == "off") {
                         g = PartGlass();
                     } else {
                         GlassPreset p;
                         if (!parseGlassPreset(name, p)) return {false, "Unknown preset '" + name + "' (water, glass, diamond, none)"};
                         g = glassFromPreset(p);
                         given = true;
                     }
                 }
                 if (a.contains("transmission")) g.transmission = float(argNumber(a, "transmission", g.transmission)), given = true;
                 if (a.contains("ior")) g.ior = float(argNumber(a, "ior", g.ior)), given = true;
                 if (a.contains("depth")) g.depth = float(argNumber(a, "depth", g.depth)), given = true;
                 if (a.contains("roughness")) g.roughness = float(argNumber(a, "roughness", g.roughness)), given = true;
                 if (a.contains("tint")) {
                     if (!parseColor(argString(a, "tint"), g.tint)) return {false, "Unknown colour '" + argString(a, "tint") + "'"};
                     given = true;
                 }
                 // An index or a tint on an ordinary Part makes it glass (clear) rather than doing nothing.
                 if (given && !a.contains("transmission") && !a.contains("preset") && !g.active()) g.transmission = 1.0f;
                 g = clampedGlass(g);
                 Part& s = doc.parts[size_t(i)];
                 doc.setPartGlass(i, g, "Glass");
                 char buf[160];
                 if (!g.active()) return {true, s.name + " is an ordinary Part"};
                 std::snprintf(buf, sizeof buf, " is glass: transmission %.2f, ior %.2f, depth %.2f, roughness %.2f", double(g.transmission),
                               double(g.ior), double(g.depth), double(g.roughness));
                 return {true, s.name + buf};
             }});

    // Folders (#96): group Parts in the list; hide, show and move (transform folder=true) a folder at once.
    const ParamSpec folderParam{"folder", T::String, "Folder name.", true};
    reg.add({"part_folder_new", "Make a folder in the Parts list and put a Part in it (the active one by default).",
             {{"folder", T::String, "Its name (default Folder; made unique).", false},
              {"empty", T::Bool, "Make it empty instead. Default false.", false}, indexParam, nameParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int i = targetPart(doc, a);
                 if (i < 0) return notFound(a);
                 const uint32_t id = doc.addPartFolder(argString(a, "folder", "Folder"));
                 const std::string& folder = doc.partFolders.back().name;
                 if (argBool(a, "empty", false)) return {true, "Made folder " + folder};
                 const int at = doc.setPartFolder(i, id);
                 return {true, "Made folder " + folder + " with " + doc.parts[size_t(at)].name};
             }});

    reg.add({"part_set_folder", "Put a Part into a folder, or take it out (folder empty).",
             {{"folder", T::String, "Folder name; empty = out of its folder.", true}, indexParam, nameParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int i = targetPart(doc, a);
                 if (i < 0) return notFound(a);
                 const std::string name = doc.parts[size_t(i)].name;
                 if (argString(a, "folder").empty()) {
                     doc.setPartFolder(i, 0);
                     return {true, name + " is out of its folder"};
                 }
                 const int f = targetFolder(doc, a);
                 if (f < 0) return folderNotFound(a);
                 doc.setPartFolder(i, doc.partFolders[size_t(f)].id);
                 return {true, name + " is in " + doc.partFolders[size_t(f)].name};
             }});

    reg.add({"part_folder_rename", "Rename a Part folder.",
             {folderParam, {"to", T::String, "The new name.", true}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int f = targetFolder(doc, a);
                 if (f < 0) return folderNotFound(a);
                 std::string to = argString(a, "to");
                 if (to.empty()) return {false, "The name can't be empty"};
                 PartFolder& folder = doc.partFolders[size_t(f)];
                 if (folder.name != to) to = doc.uniqueFolderName(to);
                 folder.name = to;
                 doc.modified = true;
                 return {true, "Folder renamed to " + to};
             }});

    reg.add({"part_folder_visibility", "Show or hide every Part in a folder.",
             {folderParam, {"visible", T::Bool, "true to show, false to hide. Default: hide if any is shown, else show.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int f = targetFolder(doc, a);
                 if (f < 0) return folderNotFound(a);
                 const PartFolder& folder = doc.partFolders[size_t(f)];
                 bool anyShown = false;
                 for (const Part& s : doc.parts) anyShown |= s.folder == folder.id && s.visible;
                 const bool show = argBool(a, "visible", !anyShown);
                 int n = 0;
                 for (Part& s : doc.parts)
                     if (s.folder == folder.id) {
                         s.visible = show;
                         s.shownBeforeSolo = -1; // (as the eyes: a hand edit ends Solo's memory)
                         ++n;
                     }
                 if (n == 0) return {false, folder.name + " has no Parts"};
                 doc.modified = true;
                 return {true, folder.name + (show ? " shown" : " hidden")};
             }});

    reg.add({"part_folder_collapse", "Fold a Part folder in the list (only its header shows), or open it.",
             {folderParam, {"collapsed", T::Bool, "true to fold, false to open. Default: toggle.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int f = targetFolder(doc, a);
                 if (f < 0) return folderNotFound(a);
                 PartFolder& folder = doc.partFolders[size_t(f)];
                 folder.collapsed = argBool(a, "collapsed", !folder.collapsed); // (a view state: not an unsaved change)
                 return {true, folder.name + (folder.collapsed ? " folded" : " opened")};
             }});

    reg.add({"part_folder_delete", "Remove a Part folder. Its Parts stay, outside any folder.", {folderParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int f = targetFolder(doc, a);
                 if (f < 0) return folderNotFound(a);
                 const std::string name = doc.partFolders[size_t(f)].name;
                 doc.removePartFolder(doc.partFolders[size_t(f)].id);
                 return {true, "Removed folder " + name + " (its Parts stay)"};
             }});

    reg.add({"part_solo",
             "Show only the active Part (or the one named by index/name: the eye's Alt+click), or (when it already is the "
             "only one shown) show all again. One undo step.",
             {indexParam, nameParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int target = targetPart(doc, a);
                 if (target < 0) return notFound(a);
                 bool othersShown = false;
                 for (int i = 0; i < doc.partCount(); ++i)
                     othersShown |= i != target && doc.parts[size_t(i)].visible;
                 if (!a.contains("index") && !a.contains("name") && doc.soloHides()) othersShown = false; // Exit Solo
                 doc.editVisibility(othersShown ? "Solo" : "Show All Parts", [&] {
                     if (othersShown) { // Solo on (or the Part changed during Solo: the first memory stays)
                         for (int i = 0; i < doc.partCount(); ++i) {
                             Part& s = doc.parts[size_t(i)];
                             if (s.shownBeforeSolo < 0) s.shownBeforeSolo = s.visible ? 1 : 0;
                             s.visible = i == target;
                         }
                     } else { // Solo off: back to what was shown when it began (a Part made since is shown)
                         for (int i = 0; i < doc.partCount(); ++i) {
                             Part& s = doc.parts[size_t(i)];
                             s.visible = i == target || s.shownBeforeSolo != 0;
                             s.shownBeforeSolo = -1;
                         }
                     }
                 });
                 doc.modified = true;
                 return {true, othersShown ? "Solo: " + doc.parts[size_t(target)].name : std::string("Back to the Parts shown before Solo")};
             }});

    reg.add({"part_visibility_set",
             "Show or hide several Parts at once (one undo step): the eye column's drag. A Part named twice counts once.",
             {{"indices", T::String, "Comma-separated 0-based Part indices, e.g. \"2,3,4\".", true},
              {"visible", T::Bool, "true to show, false to hide.", true},
              {"opposite", T::String, "Optional comma-separated indices that get the opposite state in the same step.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const bool show = argBool(a, "visible", true);
                 // Parses a list (all checked before anything changes); empty entries and repeats are dropped.
                 auto parse = [&](const std::string& list, std::vector<int>& out) -> std::string {
                     size_t pos = 0;
                     while (pos <= list.size()) {
                         size_t end = list.find(',', pos);
                         if (end == std::string::npos) end = list.size();
                         const std::string tok = list.substr(pos, end - pos);
                         pos = end + 1;
                         if (tok.empty()) continue;
                         char* stop = nullptr;
                         const long i = std::strtol(tok.c_str(), &stop, 10);
                         if (*stop != 0 || i < 0 || i >= doc.partCount()) return "Not a Part index: " + tok;
                         if (std::find(out.begin(), out.end(), int(i)) == out.end()) out.push_back(int(i));
                     }
                     return {};
                 };
                 std::vector<int> which, other;
                 if (std::string err = parse(argString(a, "indices"), which); !err.empty()) return {false, err};
                 if (std::string err = parse(argString(a, "opposite"), other); !err.empty()) return {false, err};
                 const int n = int(which.size());
                 if (n == 0) return {false, "No Parts given"};
                 other.erase(std::remove_if(other.begin(), other.end(),
                                            [&](int i) { return std::find(which.begin(), which.end(), i) != which.end(); }),
                             other.end());
                 doc.editVisibility(show ? "Show Parts" : "Hide Parts", [&] {
                     for (int i : which) {
                         doc.parts[size_t(i)].visible = show;
                         doc.parts[size_t(i)].shownBeforeSolo = -1; // a hand edit ends Solo's memory
                     }
                     for (int i : other) {
                         doc.parts[size_t(i)].visible = !show;
                         doc.parts[size_t(i)].shownBeforeSolo = -1;
                     }
                 });
                 doc.modified = true;
                 return {true, std::to_string(n) + (n == 1 ? " Part " : " Parts ") + (show ? "shown" : "hidden")};
             }});

    reg.add({"part_show_all", "Show every Part (one undo step).", {},
             [](Document& doc, const Args&) -> CommandResult {
                 doc.editVisibility("Show All Parts", [&] {
                     for (auto& s : doc.parts) s.visible = true, s.shownBeforeSolo = -1;
                 });
                 doc.modified = true;
                 return {true, "All Parts shown"};
             }});

    reg.add({"part_move", "Move a Part up or down the list.",
             {{"direction", T::String, "'up' or 'down'.", true}, indexParam, nameParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int i = targetPart(doc, a);
                 if (i < 0) return notFound(a);
                 const int dir = argString(a, "direction") == "up" ? -1 : 1;
                 if (i + dir < 0 || i + dir >= doc.partCount()) return {false, "Already at the " + std::string(dir < 0 ? "top" : "bottom")};
                 doc.movePart(i, dir);
                 return {true, "Moved " + doc.parts[size_t(i + dir)].name + (dir < 0 ? " up" : " down")};
             }});

    reg.add({"part_reorder", "Put a Part just above or below another one (it joins the other's folder): the Parts list drag.",
             {{"target", T::Number, "Index of the Part to land beside.", true},
              {"below", T::Bool, "Below it instead of above. Default false.", false}, indexParam, nameParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int i = targetPart(doc, a), t = int(argNumber(a, "target", -1));
                 if (i < 0 || t < 0 || t >= doc.partCount()) return notFound(a);
                 const std::string name = doc.parts[size_t(i)].name, beside = doc.parts[size_t(t)].name;
                 const bool below = argBool(a, "below", false);
                 if (doc.movePartTo(i, t, below) < 0) return {false, name + " is already there"};
                 return {true, "Moved " + name + (below ? " below " : " above ") + beside};
             }});

    reg.add({"part_merge_down",
             "Merge the active Part with the one below it into one mesh (not undoable). Each keeps its own "
             "face groups, so part_split_groups can separate them again. Painted textures are kept in one new "
             "texture on new Auto UVs.",
             {{"keep_texture", T::Bool, "Keep painted textures (Auto UV the result and copy them in). Default true.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const int i = doc.activePart;
                 if (i + 1 >= doc.partCount()) return {false, "There's no Part below " + doc.activePartInfo().name};
                 doc.makeUnique(i); // (a linked Part: the merge is its own, the others stay as they are)
                 // Both where they are in the scene (linked copies, #94): the merged Part isn't moved.
                 Mesh placedA, placedB;
                 const Mesh& a0 = partPlacedMesh(doc, i, placedA);
                 const Mesh& b0 = partPlacedMesh(doc, i + 1, placedB);
                 Mesh merged = mergeMeshes({&a0, &b0});
                 merged.frame = doc.mesh.frame; // (the active Part's frame: the merged Part is that Part, bigger)
                 const std::string texture = carryMergedTexturesNote({&a0, &b0}, merged, argBool(a, "keep_texture", true));
                 for (int k : {i, i + 1}) notePartLevelsDropped(doc, k); // merged at their current levels
                 const std::string name = doc.parts[size_t(i)].name, below = doc.parts[size_t(i + 1)].name;
                 const std::string material = mergedMaterialNote(doc, {i, i + 1}, i);
                 doc.removePart(i + 1);
                 doc.replaceActiveMesh(std::move(merged));
                 doc.activePartInfo().transform = glm::mat4(1.0f);
                 return {true, "Merged " + below + " into " + name + " (" + countText(doc.mesh.triangleCount()) + ")" + texture + material};
             }});

    reg.add({"part_merge_visible",
             "Merge every visible Part into one new Part, replacing them (not undoable). Hidden Parts stay "
             "as they are. Painted textures are kept in one new texture on new Auto UVs.",
             {{"keep_texture", T::Bool, "Keep painted textures (Auto UV the result and copy them in). Default true.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 std::vector<int> visible;
                 for (int i = 0; i < doc.partCount(); ++i)
                     if (doc.parts[size_t(i)].visible) visible.push_back(i);
                 if (visible.size() < 2) return {false, "Show at least two Parts to merge"};
                 Mesh merged = mergedVisibleMesh(doc);
                 const int lead = std::find(visible.begin(), visible.end(), doc.activePart) != visible.end() ? doc.activePart : visible.front();
                 merged.frame = doc.partMesh(lead).frame; // (the active Part's frame)
                 const int litsphere = doc.parts[size_t(lead)].litsphere; // (and its own material, as Merge Down keeps it)
                 const PartMaterialSet materialSet = doc.parts[size_t(lead)].materialSet();
                 const std::string material = mergedMaterialNote(doc, visible, lead);
                 std::vector<const Mesh*> parts; // as mergedVisibleMesh gathers them
                 std::deque<Mesh> placed;
                 for (int i : visible)
                     if (doc.partMesh(i).triangleCount()) parts.push_back(&partPlacedMesh(doc, i, placed.emplace_back()));
                 const std::string texture =
                     parts.size() > 1 ? carryMergedTexturesNote(parts, merged, argBool(a, "keep_texture", true)) : std::string();
                 for (int k : visible) notePartLevelsDropped(doc, k); // merged at their current levels
                 const size_t tris = merged.triangleCount();
                 const int at = visible.front();
                 doc.addPart(std::move(merged), "Merged", true, at);
                 doc.activePartInfo().litsphere = litsphere;
                 doc.activePartInfo().setMaterialSet(materialSet);
                 for (auto it = visible.rbegin(); it != visible.rend(); ++it) doc.removePart(*it + 1);
                 return {true, "Merged " + std::to_string(visible.size()) + " Parts into " +
                                   doc.activePartInfo().name + " (" + countText(tris) + ")" + texture + material};
             }});

    reg.add({"part_split_groups", "Split the active Part into one Part per face group (not undoable).", {},
             [](Document& doc, const Args&) -> CommandResult {
                 auto pieces = splitByFaceGroups(doc.mesh);
                 if (pieces.empty()) return {false, doc.activePartInfo().name + " has only one face group"};
                 const size_t n = pieces.size();
                 replaceWithPieces(doc, doc.activePart, std::move(pieces));
                 return {true, "Split into " + std::to_string(n) + " Parts"};
             }});

    reg.add({"part_split_parts", "Split the active Part into one Part per disconnected piece (not undoable).", {},
             [](Document& doc, const Args&) -> CommandResult {
                 auto pieces = splitIntoParts(doc.mesh);
                 if (pieces.empty()) return {false, doc.activePartInfo().name + " is a single piece"};
                 const size_t n = pieces.size();
                 replaceWithPieces(doc, doc.activePart, std::move(pieces));
                 return {true, "Split into " + std::to_string(n) + " Parts"};
             }});

    const ParamSpec keepParam{"keep", T::Bool,
                              "Keep original: copy the triangles into the new Part and leave the source untouched "
                              "(undo takes the copy away). Default false.",
                              false};
    reg.add({"part_split_hidden", "Move the hidden triangles of the active Part into a new Part below it (one undo step).",
             {keepParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 return splitOffPart(doc, TriangleSet::Hidden, "Split Hidden", "hidden", "hidden",
                                     argBool(a, "keep", false));
             }});

    reg.add({"part_split_masked",
             "Move the masked triangles of the active Part (corners' average mask above 0.5) into a new, unmasked "
             "Part below it (one undo step).",
             {keepParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 return splitOffPart(doc, TriangleSet::Masked, "Split Masked", "masked", "masked",
                                     argBool(a, "keep", false));
             }});

    reg.add({"part_split_unmasked",
             "Move the unmasked triangles of the active Part (corners' average mask 0.5 or less) into a new Part "
             "below it; the masked ones stay (one undo step).",
             {keepParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 return splitOffPart(doc, TriangleSet::Unmasked, "Split Unmasked", "unmasked", "unmasked",
                                     argBool(a, "keep", false));
             }});
}

std::vector<int> booleanCutterParts(const Document& doc) {
    const std::vector<int> all = booleanPartIndices(doc);
    std::vector<int> out;
    for (size_t k = 1; k < all.size(); ++k) {
        const PartBoolean mode = doc.parts[size_t(all[k])].boolean;
        if (mode == PartBoolean::Subtract || mode == PartBoolean::Intersect) out.push_back(all[k]);
    }
    return out;
}

} // namespace sf
