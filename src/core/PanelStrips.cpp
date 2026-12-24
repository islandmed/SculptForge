// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/PanelStrips.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/FaceGroups.h"
#include "core/Micro.h"
#include "core/Multires.h"
#include "core/PolyBevel.h"
#include "core/PolyExtrude.h"
#include "core/PolyInset.h"
#include "core/Uv.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

namespace sf {

namespace {

constexpr float kTiny = 1e-7f; // a gap or depth below this is 0

struct PosKey {
    uint32_t x, y, z;
    bool operator==(const PosKey& o) const { return x == o.x && y == o.y && z == o.z; }
};
struct PosKeyHash {
    size_t operator()(const PosKey& k) const {
        return size_t(k.x) * 73856093u ^ size_t(k.y) * 19349663u ^ size_t(k.z) * 83492791u;
    }
};
PosKey keyOf(const glm::vec3& p) {
    PosKey k;
    std::memcpy(&k.x, &p.x, 4);
    std::memcpy(&k.y, &p.y, 4);
    std::memcpy(&k.z, &p.z, 4);
    return k;
}

// Both halves of every quad touched, ascending, no duplicates.
std::vector<uint32_t> withPartners(const Mesh& m, const std::vector<uint8_t>& flag) {
    std::vector<uint8_t> f = flag;
    const uint32_t nt = uint32_t(m.triangleCount());
    for (uint32_t t = 0; t < nt; ++t)
        if (flag[t]) {
            const uint32_t u = m.quadPartnerAt(t);
            if (u < nt) f[u] = 1;
        }
    std::vector<uint32_t> out;
    for (uint32_t t = 0; t < nt; ++t)
        if (f[t]) out.push_back(t);
    return out;
}

bool isHidden(const Mesh& m, uint32_t t) { return m.hidden.size() == m.triangleCount() && m.hidden[t]; }

// What the stages leave: the mesh after the gap, the extrusion and the bevel.
struct Built {
    Mesh mesh;                    // the whole result (topology and normals built)
    Mesh stage1;                  // after the inset (the back of a solid is its inner faces, as they stood on the surface)
    std::vector<uint32_t> inner;  // stage1's inner faces (the region itself without a gap)
    ExtrudePlan plan;
    bool extruded = false;
    std::vector<uint8_t> cap;     // per triangle of `mesh`: a top face (after the bevel)
    float gapUsed = 0.0f, bevelUsed = 0.0f;
    bool clamped = false;
    size_t regionFaces = 0, bevelFaces = 0;
};

void finish(Mesh& m) {
    m.rebuildTopology();
    m.recomputeAllNormals();
}

// The edges the bevel rounds: out (depth > 0) the cap's border, in the wall's top edge; sunk (depth < 0) the wall's foot, where
// it meets the surface around (the visible edge of the recess).
std::vector<glm::uvec2> bevelEdges(const Mesh& m, const std::vector<uint8_t>& cap, size_t firstWall, bool out,
                                   const std::vector<uint32_t>* twinIn = nullptr) {
    std::vector<uint32_t> twinLocal;
    const std::vector<uint32_t>& twin = twinIn ? *twinIn : (twinLocal = cornerTwins(m));
    std::vector<glm::uvec2> edges;
    const uint32_t nt = uint32_t(m.triangleCount());
    for (uint32_t t = 0; t < nt; ++t) {
        const bool wall = t >= firstWall && !cap[t];
        if (out ? !cap[t] : !wall) continue;
        for (int k = 0; k < 3; ++k) {
            const uint32_t tw = twin[3 * t + k];
            if (tw == kNoCorner) continue;
            const uint32_t u = tw / 3;
            const bool other = out ? (u >= firstWall && !cap[u]) : (!cap[u] && u < firstWall);
            if (!other) continue;
            const uint32_t a = m.triangles[t][k], b = m.triangles[t][(k + 1) % 3];
            edges.emplace_back(std::min(a, b), std::max(a, b));
        }
    }
    std::sort(edges.begin(), edges.end(), [](const glm::uvec2& p, const glm::uvec2& q) { return p.x != q.x ? p.x < q.x : p.y < q.y; });
    edges.erase(std::unique(edges.begin(), edges.end()), edges.end());
    return edges;
}

// Evens out the outline of the panel's faces `inner` of `m`: the vertices on its border move along the border (Taubin passes, no
// shrinking), kept in the surface, and the faces inside follow (the border's displacement spreads inward, fading with each ring, so
// no face folds over). A region cut from a triangle mesh has a staircase border; this turns it into a smooth line before the walls
// stand on it; no vertex moves more than `maxMove`. Vertices where the border pinches (three or more border edges) stay.
void smoothOutline(Mesh& m, const std::vector<uint32_t>& inner, int passes, float maxMove) {
    if (passes <= 0) return;
    std::unordered_map<uint64_t, int> uses;
    auto key = [](uint32_t a, uint32_t b) { return (uint64_t(std::min(a, b)) << 32) | std::max(a, b); };
    std::unordered_map<uint32_t, std::vector<uint32_t>> around; // every neighbour inside the panel
    for (uint32_t t : inner)
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = m.triangles[t][k], b = m.triangles[t][(k + 1) % 3];
            if (a == b) continue;
            ++uses[key(a, b)];
            around[a].push_back(b);
            around[b].push_back(a);
        }
    std::unordered_map<uint32_t, std::vector<uint32_t>> next; // the border's neighbours
    for (uint32_t t : inner)
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = m.triangles[t][k], b = m.triangles[t][(k + 1) % 3];
            if (a == b || uses[key(a, b)] != 1) continue;
            next[a].push_back(b);
            next[b].push_back(a);
        }
    std::vector<uint32_t> verts, border;
    for (auto& [v, nb] : around) {
        std::sort(nb.begin(), nb.end());
        nb.erase(std::unique(nb.begin(), nb.end()), nb.end());
        verts.push_back(v);
    }
    for (auto& [v, nb] : next) {
        std::sort(nb.begin(), nb.end());
        nb.erase(std::unique(nb.begin(), nb.end()), nb.end());
        if (nb.size() == 2) border.push_back(v);
    }
    std::sort(verts.begin(), verts.end());
    std::sort(border.begin(), border.end());
    if (border.size() < 3) return;
    m.recomputeAllNormals();
    std::unordered_map<uint32_t, glm::vec3> pos; // the border's smoothed positions
    for (uint32_t v : border) pos[v] = m.positions[v];
    std::unordered_map<uint32_t, glm::vec3> out;
    for (int pass = 0; pass < passes; ++pass)
        for (float lambda : {0.5f, -0.53f}) {
            out.clear();
            for (uint32_t v : border) {
                const auto& nb = next[v];
                // (a border neighbour that pinches stays where it was)
                const glm::vec3 a = pos.count(nb[0]) ? pos[nb[0]] : m.positions[nb[0]];
                const glm::vec3 b = pos.count(nb[1]) ? pos[nb[1]] : m.positions[nb[1]];
                glm::vec3 d = 0.5f * (a + b) - pos[v];
                const glm::vec3 n = m.normals[v];
                d -= n * glm::dot(n, d); // (in the surface)
                out[v] = pos[v] + lambda * d;
            }
            for (auto& [v, p] : out) pos[v] = p;
        }
    // The displacement spreads inward ring by ring (Jacobi, the border held), so the faces inside keep their shape.
    std::unordered_map<uint32_t, glm::vec3> shift, shiftNext;
    for (uint32_t v : border) { // (held under part of the gap, so the groove's quads never fold over)
        glm::vec3 d = pos[v] - m.positions[v];
        const float len = glm::length(d);
        if (len > maxMove) d *= maxMove / len;
        shift[v] = d;
    }
    const int rings = std::min(2 * passes + 4, 60);
    std::unordered_map<uint32_t, uint8_t> fixedBorder;
    for (uint32_t v : border) fixedBorder[v] = 1;
    for (int it = 0; it < rings; ++it) {
        shiftNext = shift;
        for (uint32_t v : verts) {
            if (fixedBorder.count(v)) continue;
            glm::vec3 sum(0.0f);
            for (uint32_t w : around[v]) {
                const auto f = shift.find(w);
                if (f != shift.end()) sum += f->second;
            }
            shiftNext[v] = sum / float(around[v].size());
        }
        shift.swap(shiftNext);
    }
    for (auto& [v, d] : shift) m.positions[v] += d;
    m.recomputeAllNormals();
}

// Sets each moved vertex's direction of `plan` to the normal of the nearest vertex of `region` in `src` (the surface as it was).
void useSurfaceNormals(const Mesh& src, std::span<const uint32_t> region, const Mesh& st1, ExtrudePlan& plan) {
    std::vector<uint32_t> verts;
    for (uint32_t t : region)
        if (t < src.triangleCount())
            for (int k = 0; k < 3; ++k) verts.push_back(src.triangles[t][k]);
    std::sort(verts.begin(), verts.end());
    verts.erase(std::unique(verts.begin(), verts.end()), verts.end());
    if (verts.empty() || src.normals.size() != src.vertexCount()) return;
    double edge = 0.0;
    size_t n = 0;
    for (uint32_t t : region) {
        if (t >= src.triangleCount()) continue;
        const glm::uvec3& c = src.triangles[t];
        edge += glm::length(src.positions[c.x] - src.positions[c.y]);
        if (++n >= 2000) break;
    }
    const float cell = std::max(1e-6f, float(edge / double(std::max<size_t>(n, 1))) * 1.5f);
    auto cellOf = [&](const glm::vec3& p) {
        return glm::ivec3(int(std::floor(p.x / cell)), int(std::floor(p.y / cell)), int(std::floor(p.z / cell)));
    };
    auto hash = [](const glm::ivec3& c) { return size_t(c.x) * 73856093u ^ size_t(c.y) * 19349663u ^ size_t(c.z) * 83492791u; };
    std::unordered_map<size_t, std::vector<uint32_t>> grid;
    for (uint32_t v : verts) grid[hash(cellOf(src.positions[v]))].push_back(v);
    for (ExtrudePlan::Moved& mv : plan.moved) {
        const uint32_t sv = mv.vertex < plan.source.size() ? plan.source[mv.vertex] : mv.vertex;
        if (sv >= st1.positions.size()) continue;
        const glm::vec3 p = st1.positions[sv];
        const glm::ivec3 c = cellOf(p);
        float best = 1e30f;
        uint32_t bestV = ~0u;
        for (int dz = -1; dz <= 1; ++dz)
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const auto it = grid.find(hash(c + glm::ivec3(dx, dy, dz)));
                    if (it == grid.end()) continue;
                    for (uint32_t v : it->second) {
                        const float d = glm::dot(src.positions[v] - p, src.positions[v] - p);
                        if (d < best) best = d, bestV = v;
                    }
                }
        if (bestV == ~0u) { // (a mitre corner far from every vertex of the region: the nearest one by a plain scan, rare)
            for (uint32_t v : verts) {
                const float d = glm::dot(src.positions[v] - p, src.positions[v] - p);
                if (d < best) best = d, bestV = v;
            }
        }
        if (bestV == ~0u) continue;
        const glm::vec3 n = src.normals[bestV];
        if (glm::length(n) > 1e-6f) mv.dir = glm::normalize(n);
    }
}

// Gap, then depth, then bevel, on `src`'s `region`. `keepStage1` keeps the mesh after the inset (a solid needs its back).
bool build(const Mesh& src, std::span<const uint32_t> region, const PanelOptions& o, bool keepStage1, PanelPatchCache* cache, Built& b,
           std::string& error) {
    const size_t nt = src.triangleCount();
    if (region.empty()) {
        error = "Nothing to make a panel from: pick a face group or mask an area";
        return false;
    }
    if (!std::isfinite(o.gap) || !std::isfinite(o.depth) || !std::isfinite(o.bevel) || o.gap < 0.0f) {
        error = "The gap must be 0 or more, and the depth and bevel numbers";
        return false;
    }
    {
        std::vector<uint8_t> flag(nt, 0);
        for (uint32_t t : region)
            if (t < nt) flag[t] = 1;
        b.regionFaces = withPartners(src, flag).size();
    }
    // 1. The gap: the region shrinks by `gap`, the band between its old border and the new one is the groove.
    if (cache && cache->haveStage1 && cache->gap == o.gap && cache->smooth == o.smooth) {
        b.gapUsed = cache->gapUsed;
        b.clamped = cache->clamped;
    } else {
        if (cache) cache->reset();
        Mesh stage1;
        std::vector<uint32_t> inner;
        if (o.gap > kTiny) {
            InsetOptions io;
            io.thickness = o.gap;
            InsetResult r = insetFaces(src, region, io);
            if (!r.ok) {
                error = r.error.empty() ? "The region has no border to cut a gap along" : r.error;
                return false;
            }
            b.gapUsed = r.thickness;
            b.clamped = r.clamped;
            stage1 = std::move(r.mesh);
            inner = std::move(r.selection);
        } else {
            stage1 = src;
            inner.assign(region.begin(), region.end());
            finish(stage1);
        }
        if (stage1.normals.size() != stage1.vertexCount()) stage1.recomputeAllNormals();
        if (o.gap > kTiny) smoothOutline(stage1, inner, o.smooth, 0.4f * b.gapUsed);
        if (cache) {
            cache->stage1 = std::move(stage1);
            cache->inner = std::move(inner);
            cache->gap = o.gap;
            cache->smooth = o.smooth;
            cache->gapUsed = b.gapUsed;
            cache->clamped = b.clamped;
            cache->haveStage1 = true;
        } else {
            b.stage1 = std::move(stage1);
            b.inner = std::move(inner);
        }
    }
    const Mesh& st1 = cache ? cache->stage1 : b.stage1;
    const std::vector<uint32_t>& inner = cache ? cache->inner : b.inner;

    // 2. The depth: the panel's faces stand out (or sink) with walls round them.
    const bool deep = std::abs(o.depth) > kTiny;
    if (!deep) {
        b.mesh = st1;
        b.cap.assign(b.mesh.triangleCount(), 0);
        for (uint32_t t : inner)
            if (t < b.cap.size()) b.cap[t] = 1;
        return true;
    }
    ExtrudePlan& plan = cache ? cache->plan : b.plan;
    if (cache && cache->haveExtrude) { // only the distance changed: place the moved vertices again
        moveExtrude(st1, plan, o.depth, 0.0f, cache->extruded);
    } else {
        std::vector<uint8_t> sel(st1.triangleCount(), 0);
        for (uint32_t t : inner)
            if (t < sel.size()) sel[t] = 1;
        ExtrudeOptions eo;
        eo.along = ExtrudeAlong::Normals;
        eo.even = false; // (the even offset blows up at the slivers a staircase border leaves: up to 3.3x spikes)
        eo.sideGroup = ExtrudeSideGroup::Inherit;
        plan = planExtrude(st1, sel, eo);
        if (!plan.ok()) {
            error = plan.error;
            if (cache) cache->reset();
            return false;
        }
        // Where the extrusion goes, from the surface the region was cut from, not from the faces the inset left: at a staircase border
        // the inset merges short edges, and the slivers (even folded ones) there turn a vertex's face normal half way round. Each moved
        // vertex takes the normal of the nearest vertex of the original region (a grid over them); `even` is off for the same reason.
        useSurfaceNormals(src, region, st1, plan);
        Mesh built = buildExtrude(st1, plan, o.depth, 0.0f, true);
        if (cache) {
            cache->extruded = std::move(built);
            cache->haveExtrude = true;
        } else {
            b.mesh = std::move(built);
        }
    }
    b.extruded = true;
    if (cache) b.mesh = cache->extruded;
    if (!keepStage1) { // (a Part of a million triangles holds one copy less while the bevel runs)
        b.stage1 = Mesh();
        b.inner.clear();
    }
    b.cap = plan.cap;
    b.cap.resize(b.mesh.triangleCount(), 0);

    // 3. The bevel on the visible edge, held to half the wall's height (more would cut through the foot of the wall).
    const float bevelWidth = std::min(o.bevel, 0.5f * std::abs(o.depth));
    if (o.bevel > bevelWidth * 1.001f) b.clamped = true;
    if (bevelWidth > kTiny) {
        const std::vector<glm::uvec2> edges = bevelEdges(b.mesh, b.cap, plan.firstWall, o.depth > 0.0f);
        if (!edges.empty()) {
            PolyBevelOptions bo;
            bo.width = bevelWidth;
            bo.segments = std::clamp(o.bevelSegments, 1, kPolyBevelMaxSegments);
            bo.profile = 0.5f;
            bo.limitWidth = false; // (each cut capped at half its own edge: one short edge of a jagged border must not shrink the whole bevel)
            bo.newGroup = false;
            Mesh beveled;
            PolyBevelResult br;
            std::string why;
            if (polyBevel(b.mesh, edges, {}, bo, beveled, br, why)) {
                b.bevelFaces = br.bevelTriangles.size();
                b.mesh = std::move(beveled);
                b.bevelUsed = br.stats.widthUsed;
            }
        }
    }
    return true;
}

PanelResult resultOf(Built& b, size_t baseTriangles) {
    PanelResult r;
    r.ok = true;
    r.gapUsed = b.gapUsed;
    r.bevelUsed = b.bevelUsed;
    r.clamped = b.clamped;
    r.regionFaces = b.regionFaces;
    r.bevelFaces = b.bevelFaces;
    r.mesh = std::move(b.mesh);
    r.panelFaces = r.mesh.triangleCount() > baseTriangles ? r.mesh.triangleCount() - baseTriangles : 0;
    return r;
}

PanelResult failure(std::string why) {
    PanelResult r;
    r.error = std::move(why);
    return r;
}

} // namespace

std::string panelBlocker(const Mesh& m) {
    if (m.triangleCount() == 0) return "The Part has no faces";
    if (!m.forgespheres.empty()) return "Make panel needs a mesh: make the Forge Spheres a mesh first (Tool > Forge Spheres)";
    if (!m.tube.empty()) return "Make panel needs a mesh: Bake the Tube first (Tool > Tube)";
    if (hasMicro(m)) return "Make panel works on a Part without a Micro level: Bake Micro first (Tool > Geometry)";
    if (subdivLevelCount(m) > 0)
        return "Make panel works on a Part without subdivision levels (it rebuilds the mesh): Freeze Levels first (Tool > Geometry)";
    return {};
}

std::vector<uint32_t> panelRegion(const Mesh& mesh, PanelSource source, uint32_t group) {
    constexpr float threshold = 0.5f;
    const uint32_t nt = uint32_t(mesh.triangleCount());
    std::vector<uint8_t> flag(nt, 0);
    switch (source) {
    case PanelSource::FaceGroup:
        for (uint32_t t = 0; t < nt; ++t)
            if (mesh.facegroupAt(t) == group && !isHidden(mesh, t)) flag[t] = 1;
        break;
    case PanelSource::Mask:
        for (uint32_t t : trianglesFromMask(mesh))
            if (t < nt && !isHidden(mesh, t)) flag[t] = 1;
        break;
    case PanelSource::MaskBorder:
        if (!mesh.hasMask()) break;
        for (uint32_t t = 0; t < nt; ++t) {
            if (isHidden(mesh, t)) continue;
            const glm::uvec3& c = mesh.triangles[t];
            const bool a = mesh.mask[c.x] >= threshold, b = mesh.mask[c.y] >= threshold, d = mesh.mask[c.z] >= threshold;
            flag[t] = (a != b || b != d) ? 1 : 0;
        }
        break;
    }
    return withPartners(mesh, flag);
}

Mesh panelRegionMesh(const Mesh& mesh, std::span<const uint32_t> region, std::vector<uint32_t>* vertexMap) {
    Mesh patch;
    const size_t nv = mesh.vertexCount(), nt = mesh.triangleCount();
    std::vector<uint32_t> remap(nv, ~0u), triMap(nt, ~0u);
    std::vector<uint32_t> sorted(region.begin(), region.end());
    std::sort(sorted.begin(), sorted.end());
    sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
    if (vertexMap) vertexMap->clear();
    patch.triangles.reserve(sorted.size());
    patch.facegroups.reserve(sorted.size());
    for (uint32_t t : sorted) {
        if (t >= nt) continue;
        glm::uvec3 c = mesh.triangles[t];
        for (int k = 0; k < 3; ++k) {
            uint32_t& r = remap[c[k]];
            if (r == ~0u) {
                r = uint32_t(patch.positions.size());
                patch.positions.push_back(mesh.positions[c[k]]);
                if (vertexMap) vertexMap->push_back(c[k]);
            }
            c[k] = r;
        }
        triMap[t] = uint32_t(patch.triangles.size());
        patch.triangles.push_back(c);
        patch.facegroups.push_back(mesh.facegroupAt(t));
    }
    if (mesh.hasQuads())
        for (uint32_t t : sorted) {
            const uint32_t u = t < nt ? mesh.quadPartnerAt(t) : Mesh::kNoQuad;
            if (u < nt && u > t && triMap[t] != ~0u && triMap[u] != ~0u) patch.pairQuad(triMap[t], triMap[u]);
        }
    if (patch.hasQuads()) patch.quadPartners.resize(patch.triangles.size(), Mesh::kNoQuad);
    finish(patch);
    // The Part's own normals at the border (smooth across it), not the ones the region's faces alone give: the panel's direction
    // there comes from them, and the preview must stand where Make panel will.
    if (mesh.normals.size() == nv) {
        std::vector<uint32_t> back(patch.vertexCount());
        for (uint32_t v = 0; v < nv; ++v)
            if (remap[v] != ~0u) back[remap[v]] = v;
        for (uint32_t i = 0; i < patch.vertexCount(); ++i) patch.normals[i] = mesh.normals[back[i]];
    }
    return patch;
}

PanelResult panelPatch(const Mesh& patch, const PanelOptions& o, PanelPatchCache* cache) {
    std::vector<uint32_t> all(patch.triangleCount());
    for (uint32_t t = 0; t < all.size(); ++t) all[t] = t;
    Built b;
    std::string error;
    if (!build(patch, all, o, false, cache, b, error)) return failure(error);
    return resultOf(b, patch.triangleCount());
}

PanelResult panelInPlace(const Mesh& mesh, std::span<const uint32_t> region, const PanelOptions& o) {
    if (const std::string why = panelBlocker(mesh); !why.empty()) return failure(why);
    Built b;
    std::string error;
    if (!build(mesh, region, o, false, nullptr, b, error)) return failure(error);
    return resultOf(b, mesh.triangleCount());
}

PanelResult panelSolid(const Mesh& mesh, std::span<const uint32_t> region, const PanelOptions& o) {
    if (const std::string why = panelBlocker(mesh); !why.empty()) return failure(why);
    if (std::abs(o.depth) <= kTiny) return failure("A panel of its own needs a depth: the solid has the height of it");
    // The panel's faces are the region's patch, stood off its surface; run the stages on the patch alone.
    const Mesh patch = panelRegionMesh(mesh, region);
    PanelOptions po = o;
    po.bevel = 0.0f; // (the solid gets its own bevel below, on the closed shell)
    Built b;
    std::string error;
    if (!build(patch, [&] {
            std::vector<uint32_t> all(patch.triangleCount());
            for (uint32_t t = 0; t < all.size(); ++t) all[t] = t;
            return all;
        }(), po, true, nullptr, b, error))
        return failure(error);
    if (!b.extruded) return failure("A panel of its own needs a depth: the solid has the height of it");

    // The shell: the cap and the walls, then the back, the region's own faces as they stood (the gap already taken off
    // them) turned over, joined to the walls' feet by their positions (the feet were never moved).
    const Mesh& top = b.mesh;
    Mesh solid;
    std::unordered_map<PosKey, uint32_t, PosKeyHash> at;
    std::vector<uint32_t> topMap(top.vertexCount(), ~0u);
    auto vertexAt = [&](const glm::vec3& p) {
        const PosKey k = keyOf(p);
        auto [it, fresh] = at.try_emplace(k, uint32_t(solid.positions.size()));
        if (fresh) solid.positions.push_back(p);
        return it->second;
    };
    const bool sunk = o.depth < 0.0f;
    std::vector<uint8_t> topFlag; // the faces whose border with the walls the bevel rounds
    auto addTri = [&](uint32_t a, uint32_t bb, uint32_t c, uint32_t group, uint8_t flag) {
        solid.triangles.push_back(sunk ? glm::uvec3(a, c, bb) : glm::uvec3(a, bb, c)); // a sunk plug is turned over
        solid.facegroups.push_back(group);
        topFlag.push_back(flag);
    };
    std::vector<uint32_t> topTri(top.triangleCount(), ~0u), backTri(b.stage1.triangleCount(), ~0u);
    std::vector<uint8_t> isCap = b.plan.cap;
    isCap.resize(top.triangleCount(), 0);
    for (uint32_t t = 0; t < top.triangleCount(); ++t) {
        const bool wall = t >= b.plan.firstWall;
        if (!isCap[t] && !wall) continue; // the groove's rim and the rest stay with the Part
        const glm::uvec3& c = top.triangles[t];
        uint32_t id[3];
        for (int k = 0; k < 3; ++k) {
            if (topMap[c[k]] == ~0u) topMap[c[k]] = vertexAt(top.positions[c[k]]);
            id[k] = topMap[c[k]];
        }
        topTri[t] = uint32_t(solid.triangles.size());
        addTri(id[0], id[1], id[2], top.facegroups.empty() ? 0u : top.facegroups[t], isCap[t] ? 1 : 0);
    }
    for (uint32_t t : b.inner) { // the back: turned over, so it faces away from the cap
        const glm::uvec3& c = b.stage1.triangles[t];
        const uint32_t a = vertexAt(b.stage1.positions[c.x]), bb = vertexAt(b.stage1.positions[c.y]), d = vertexAt(b.stage1.positions[c.z]);
        backTri[t] = uint32_t(solid.triangles.size());
        addTri(a, d, bb, b.stage1.facegroups.empty() ? 0u : b.stage1.facegroups[t], 2);
    }
    // Quads stay quads where both halves came along.
    if (top.hasQuads() || b.stage1.hasQuads()) {
        for (uint32_t t = 0; t < top.triangleCount(); ++t) {
            const uint32_t u = top.quadPartnerAt(t);
            if (u != Mesh::kNoQuad && u > t && topTri[t] != ~0u && topTri[u] != ~0u) solid.pairQuad(topTri[t], topTri[u]);
        }
        for (uint32_t t : b.inner) {
            const uint32_t u = b.stage1.quadPartnerAt(t);
            if (u != Mesh::kNoQuad && u > t && backTri[t] != ~0u && backTri[u] != ~0u) solid.pairQuad(backTri[t], backTri[u]);
        }
        if (solid.hasQuads()) solid.quadPartners.resize(solid.triangles.size(), Mesh::kNoQuad);
    }
    finish(solid);

    float bevelUsed = 0.0f;
    size_t bevelFaces = 0;
    bool clamped = b.clamped;
    const float bevelWidth = std::min(o.bevel, 0.5f * std::abs(o.depth));
    if (o.bevel > bevelWidth * 1.001f) clamped = true;
    if (bevelWidth > kTiny) {
        // The rounded edge is the visible one: the cap's border out, the back's border (the surface a plug fills) sunk.
        const uint8_t wanted = sunk ? 2 : 1;
        const std::vector<uint32_t> twin = cornerTwins(solid);
        std::vector<glm::uvec2> edges;
        for (uint32_t t = 0; t < solid.triangleCount(); ++t) {
            if (topFlag[t] != wanted) continue;
            for (int k = 0; k < 3; ++k) {
                const uint32_t tw = twin[3 * t + k];
                if (tw == kNoCorner || topFlag[tw / 3] != 0) continue;
                const uint32_t a = solid.triangles[t][k], c = solid.triangles[t][(k + 1) % 3];
                edges.emplace_back(std::min(a, c), std::max(a, c));
            }
        }
        std::sort(edges.begin(), edges.end(), [](const glm::uvec2& p, const glm::uvec2& q) { return p.x != q.x ? p.x < q.x : p.y < q.y; });
        edges.erase(std::unique(edges.begin(), edges.end()), edges.end());
        if (!edges.empty()) {
            PolyBevelOptions bo;
            bo.width = bevelWidth;
            bo.segments = std::clamp(o.bevelSegments, 1, kPolyBevelMaxSegments);
            bo.limitWidth = false; // (each cut capped at half its own edge: one short edge of a jagged border must not shrink the whole bevel)
            bo.newGroup = false;
            Mesh beveled;
            PolyBevelResult br;
            std::string why;
            if (polyBevel(solid, edges, {}, bo, beveled, br, why)) {
                bevelFaces = br.bevelTriangles.size();
                solid = std::move(beveled);
                bevelUsed = br.stats.widthUsed;
            }
        }
    }
    PanelResult r;
    r.ok = true;
    r.mesh = std::move(solid);
    r.gapUsed = b.gapUsed;
    r.bevelUsed = bevelUsed;
    r.bevelFaces = bevelFaces;
    r.clamped = clamped;
    r.regionFaces = b.regionFaces;
    r.panelFaces = r.mesh.triangleCount();
    return r;
}

float panelScale(const Mesh& mesh) {
    const AABB box = mesh.bounds();
    if (!box.valid()) return 1.0f;
    const glm::vec3 e = box.extent();
    const float side = std::max({e.x, e.y, e.z});
    return side > 0.0f ? side : 1.0f;
}

PanelOptions panelOptionsFor(const Mesh& mesh, float gap, float depth, float bevel, int bevelSegments, int smooth) {
    const float side = panelScale(mesh);
    PanelOptions o;
    o.gap = std::max(0.0f, gap) * side;
    o.depth = depth * side;
    o.bevel = std::max(0.0f, bevel) * side;
    o.bevelSegments = std::clamp(bevelSegments, 1, kPolyBevelMaxSegments);
    o.smooth = std::clamp(smooth, 0, 50);
    return o;
}

void registerPanelStripsCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;
    reg.add({"panel_strips",
             "Make panel (Tool > Parts): turn a region of the active Part into a thick inset panel. The region (a face group, the "
             "masked area or the strip along the mask's border) is cut along its border with a gap, the panel inside it is pushed "
             "out or sunk in by a depth with walls round it, and its visible edge is bevelled. In place by default (one undo "
             "step; face groups, UVs, paint and the mask stay), or as a closed solid of its own with new_part=true (the Part is "
             "untouched; one undo step). Watertight when the Part is. Sizes are fractions of the Part's largest side.",
             {{"source", T::String,
               "Where the region comes from: group (the face group `group`), mask (the masked area) or mask_border (a strip one "
               "triangle wide along the mask's edge). Default: mask when the Part has a mask, else group.",
               false},
              {"group", T::Number, "Face group id (source=group; see scene_overview / mesh_info for the ids in use).", false},
              {"gap", T::Number,
               "The groove between the panel and the surface round it, as a fraction of the Part's largest side (default 0.01; 0 = "
               "the panel stands on the region's own border). Held back when the region is too narrow for it.",
               false},
              {"depth", T::Number,
               "How far the panel stands out, as a fraction of the Part's largest side (default 0.02; negative sinks it in; 0 = the "
               "groove only).",
               false},
              {"bevel", T::Number,
               "How far the bevel cuts back from the visible edge, as a fraction of the Part's largest side (default 0 = none). "
               "Held to half the wall's height.",
               false},
              {"bevel_segments", T::Number, "Faces across the bevel (1 = a flat chamfer; default 2, up to 24).", false},
              {"smooth", T::Number,
               "Edge Smooth: passes that even out the panel's outline, the staircase a mask or face group leaves on a triangle mesh "
               "(0-50, default 6; needs a gap).",
               false},
              {"new_part", T::Bool, "Make the panel a closed solid as a new Part and leave the active Part as it is (default false).",
               false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const Mesh& m = doc.mesh;
                 if (const std::string why = panelBlocker(m); !why.empty()) return {false, why};
                 std::string src = argString(a, "source", m.hasMask() ? "mask" : "group");
                 for (char& c : src) c = char(std::tolower(static_cast<unsigned char>(c)));
                 PanelSource source;
                 if (src == "group" || src == "facegroup" || src == "face_group") source = PanelSource::FaceGroup;
                 else if (src == "mask") source = PanelSource::Mask;
                 else if (src == "mask_border" || src == "border") source = PanelSource::MaskBorder;
                 else return {false, "source is group, mask or mask_border"};
                 const double groupArg = argNumber(a, "group", -1.0);
                 if (source == PanelSource::FaceGroup && groupArg < 0.0) return {false, "source=group needs group= (a face group id)"};
                 if ((source == PanelSource::Mask || source == PanelSource::MaskBorder) && !m.hasMask())
                     return {false, "The Part has no mask: mask an area first (Ctrl+drag), or use a face group"};
                 const std::vector<uint32_t> region = panelRegion(m, source, uint32_t(std::max(0.0, groupArg)));
                 if (region.empty())
                     return {false, source == PanelSource::FaceGroup ? "That face group has no visible faces"
                                                                     : "The mask selects no face: mask an area first (Ctrl+drag)"};
                 PanelOptions o = panelOptionsFor(m, float(std::clamp(argNumber(a, "gap", 0.01), 0.0, 0.5)),
                                                  float(std::clamp(argNumber(a, "depth", 0.02), -0.5, 0.5)),
                                                  float(std::clamp(argNumber(a, "bevel", 0.0), 0.0, 0.5)),
                                                  int(std::lround(std::clamp(argNumber(a, "bevel_segments", 2.0), 1.0, 24.0))),
                                                  int(std::lround(std::clamp(argNumber(a, "smooth", 6.0), 0.0, 50.0))));
                 o.newPart = argBool(a, "new_part", false);
                 const bool inPlace = !o.newPart;
                 PanelResult r = inPlace ? panelInPlace(m, region, o) : panelSolid(m, region, o);
                 if (!r.ok) return {false, r.error};
                 std::string note = std::to_string(r.regionFaces) + " faces";
                 if (r.clamped) note += " (the gap or the bevel was held back: the region is narrow or the wall low)";
                 if (inPlace) {
                     doc.replaceMeshUndoable(std::move(r.mesh), "Make panel");
                     return {true, "Made a panel from " + note + ": " + std::to_string(r.panelFaces) + " faces added"};
                 }
                 const Part& from = doc.activePartInfo();
                 const glm::mat4 place = from.transform;
                 const Shading shading = from.shading;
                 const int litsphere = from.litsphere;
                 const PartMaterialSet materialSet = from.materialSet();
                 const uint32_t folder = from.folder;
                 const bool visible = from.visible;
                 const int at = doc.addPart(std::move(r.mesh), "Panel", false, doc.activePart + 1);
                 Part& added = doc.parts[size_t(at)];
                 added.transform = place;
                 added.shading = shading;
                 added.litsphere = litsphere;
                 added.setMaterialSet(materialSet);
                 added.folder = folder;
                 added.visible = visible;
                 auto step = std::make_shared<PartStep>();
                 step->id = added.id;
                 step->at = at;
                 UndoRecord rec;
                 rec.label = "Make panel (new Part)";
                 rec.part = std::move(step);
                 const std::string name = added.name;
                 doc.undo.push(std::move(rec));
                 doc.modified = true;
                 return {true, "Made " + name + " from " + note + ": a closed solid of " + std::to_string(r.panelFaces) +
                                   " triangles; the Part is unchanged"};
             }});
}

} // namespace sf
