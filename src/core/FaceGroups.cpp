// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/FaceGroups.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/EdgeLoopInsert.h"
#include "core/EdgeSelect.h"
#include "core/Masking.h"
#include "core/Micro.h"
#include "core/ScreenSelect.h"
#include "core/SurfaceQuery.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <set>
#include <string>
#include <unordered_map>

namespace sf {

namespace {

constexpr uint32_t kUnassigned = ~0u;

glm::vec3 faceNormal(const Mesh& m, uint32_t t) {
    const glm::uvec3& tri = m.triangles[t];
    const glm::vec3 n = glm::cross(m.positions[tri.y] - m.positions[tri.x], m.positions[tri.z] - m.positions[tri.x]);
    const float len = glm::length(n);
    return len > 0.0f ? n / len : glm::vec3(0.0f);
}

// Calls fn(u) for every triangle sharing an edge with `t` (needs topology).
template <class Fn>
void forEachEdgeNeighbor(const Mesh& m, uint32_t t, Fn fn) {
    const glm::uvec3& tri = m.triangles[t];
    for (int k = 0; k < 3; ++k) {
        const uint32_t a = tri[k], b = tri[(k + 1) % 3];
        for (uint32_t u : m.vertexTriangles(a)) {
            if (u == t) continue;
            const glm::uvec3& o = m.triangles[u];
            if (o.x == b || o.y == b || o.z == b) fn(u);
        }
    }
}

// First id for regrouping the visible triangles: above every id a hidden triangle keeps.
uint32_t firstIdForVisible(const Mesh& m) {
    uint32_t id = 0;
    for (uint32_t t = 0; t < m.triangleCount(); ++t)
        if (m.triangleHidden(t)) id = std::max(id, m.facegroupAt(t) + 1);
    return id;
}

std::vector<uint32_t> currentGroups(const Mesh& m) {
    return m.hasFaceGroups() ? m.facegroups : std::vector<uint32_t>(m.triangleCount(), 0u);
}

std::vector<uint8_t> currentHidden(const Mesh& m) {
    return m.hasHidden() ? m.hidden : std::vector<uint8_t>(m.triangleCount(), uint8_t(0));
}

// Flood-fills visible triangles into regions; `accept(seed, candidate)` decides
// whether a neighbour joins the seed's region.
template <class Accept>
std::vector<uint32_t> floodGroups(const Mesh& m, Accept accept) {
    std::vector<uint32_t> groups = currentGroups(m);
    std::vector<uint32_t> region(m.triangleCount(), kUnassigned);
    uint32_t next = firstIdForVisible(m);
    std::vector<uint32_t> stack;
    for (uint32_t seed = 0; seed < m.triangleCount(); ++seed) {
        if (region[seed] != kUnassigned || m.triangleHidden(seed)) continue;
        const uint32_t id = next++;
        region[seed] = id;
        stack.assign(1, seed);
        while (!stack.empty()) {
            const uint32_t t = stack.back();
            stack.pop_back();
            forEachEdgeNeighbor(m, t, [&](uint32_t u) {
                if (region[u] != kUnassigned || m.triangleHidden(u) || !accept(seed, t, u)) return;
                region[u] = id;
                stack.push_back(u);
            });
        }
    }
    for (uint32_t t = 0; t < m.triangleCount(); ++t)
        if (region[t] != kUnassigned) groups[t] = region[t];
    return groups;
}

// Hidden flags that would leave nothing visible are refused (empty result).
std::vector<uint8_t> unlessAllHidden(std::vector<uint8_t> hidden) {
    if (!hidden.empty() && std::all_of(hidden.begin(), hidden.end(), [](uint8_t h) { return h != 0; })) return {};
    return hidden;
}

// Writes proposed per-triangle values, recording only the triangles that
// change. Frees the attribute again when it is back to its default (all 0).
// Returns the number of changed triangles (0 = nothing pushed).
size_t commitHidden(Document& doc, const std::vector<uint8_t>& proposed, const std::string& label) {
    Mesh& m = doc.mesh;
    UndoRecord r;
    r.label = label;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const uint8_t old = uint8_t(m.triangleHidden(t));
        if (old != (proposed[t] ? 1 : 0)) r.hidden.add(t, old);
    }
    if (r.hidden.empty()) return 0;
    m.ensureHidden();
    for (uint32_t t : r.hidden.indices) m.hidden[t] = uint8_t(proposed[t] ? 1 : 0);
    if (std::all_of(m.hidden.begin(), m.hidden.end(), [](uint8_t h) { return h == 0; })) m.clearHidden();
    m.facesDirty = true;
    const size_t changed = r.hidden.indices.size();
    doc.undo.push(std::move(r));
    doc.modified = true;
    return changed;
}

size_t commitFaceGroups(Document& doc, const std::vector<uint32_t>& proposed, const std::string& label) {
    Mesh& m = doc.mesh;
    UndoRecord r;
    r.label = label;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const uint32_t old = m.facegroupAt(t);
        if (old != proposed[t]) r.facegroups.add(t, old);
    }
    if (r.facegroups.empty()) return 0;
    m.ensureFaceGroups();
    for (uint32_t t : r.facegroups.indices) m.facegroups[t] = proposed[t];
    if (std::all_of(m.facegroups.begin(), m.facegroups.end(), [](uint32_t g) { return g == 0; })) m.clearFaceGroups();
    m.facesDirty = true;
    const size_t changed = r.facegroups.indices.size();
    doc.undo.push(std::move(r));
    doc.modified = true;
    return changed;
}

std::string visibleSummary(const Mesh& m) {
    size_t visible = 0;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) visible += m.triangleHidden(t) ? 0 : 1;
    return std::to_string(visible) + " of " + std::to_string(m.triangleCount()) + " triangles visible";
}

std::string groupSummary(const Mesh& m) {
    return std::to_string(visibleFaceGroupCount(m)) + " visible face groups";
}

bool groupExists(const Mesh& m, uint32_t group) {
    for (uint32_t t = 0; t < m.triangleCount(); ++t)
        if (m.facegroupAt(t) == group) return true;
    return false;
}

// Hides or keeps the visible triangles by whether they reach a screen shape. `centreIn(ndc)` judges a point; `touches(pts, n)`
// a projected convex polygon. With `touching` a face counts as inside when any part of it is in the shape (so a small shape
// on one big low-poly face still takes it); otherwise when its centre is. The two triangles of a quad are judged together
// (by the centre of its four corners, or by either half touching), so the shape's border never cuts a quad along its
// diagonal; a quad with one half hidden is judged by its visible half alone.
template <class Centre, class Touches>
std::vector<uint8_t> hiddenByShape(const Mesh& mesh, const glm::mat4& viewProj, Centre centreIn, Touches touches, bool touching,
                                   bool hideInside, const std::vector<SymCopy>& mirrors) {
    std::vector<uint8_t> hidden = currentHidden(mesh);
    const auto reaches = [&](const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
        glm::vec2 poly[4];
        const int n = projectTriangleToNdc(viewProj, a, b, c, poly);
        return n > 0 && touches(poly, n);
    };
    poolFor(mesh.triangleCount(), [&](size_t begin, size_t end) {
        for (uint32_t t = uint32_t(begin); t < uint32_t(end); ++t) {
            if (mesh.triangleHidden(t)) continue;
            const uint32_t u = mesh.quadPartnerAt(t);
            const bool pair = u != Mesh::kNoQuad && !mesh.triangleHidden(u);
            if (pair && u < t) continue; // (decided with its lower half)
            bool in = false;
            if (touching) {
                for (uint32_t k : {t, pair ? u : Mesh::kNoQuad}) {
                    if (k == Mesh::kNoQuad) continue;
                    const glm::uvec3& tri = mesh.triangles[k];
                    const glm::vec3 p[3] = {mesh.positions[tri.x], mesh.positions[tri.y], mesh.positions[tri.z]};
                    in = in || reaches(p[0], p[1], p[2]);
                    for (size_t m = 0; m < mirrors.size() && !in; ++m) // or its mirror image, with symmetry (#51)
                        in = !mirrors[m].identity() && reaches(mirrors[m].point(p[0]), mirrors[m].point(p[1]), mirrors[m].point(p[2]));
                }
            } else {
                uint32_t corners[6];
                int count = 0;
                for (uint32_t k : {t, pair ? u : Mesh::kNoQuad}) {
                    if (k == Mesh::kNoQuad) continue;
                    const glm::uvec3& tri = mesh.triangles[k];
                    for (uint32_t v : {tri.x, tri.y, tri.z})
                        if (std::find(corners, corners + count, v) == corners + count) corners[count++] = v;
                }
                glm::vec3 c(0.0f);
                for (int i = 0; i < count; ++i) c += mesh.positions[corners[i]];
                c /= float(count); // (the centre of the quad's four distinct corners, or of the triangle's three)
                glm::vec2 ndc;
                in = projectToNdc(viewProj, c, ndc) && centreIn(ndc);
                for (size_t k = 0; k < mirrors.size() && !in; ++k)
                    in = !mirrors[k].identity() && projectToNdc(viewProj, mirrors[k].point(c), ndc) && centreIn(ndc);
            }
            if (in == hideInside) {
                hidden[t] = 1;
                if (pair) hidden[u] = 1;
            }
        }
    }, 8192);
    return unlessAllHidden(std::move(hidden));
}

} // namespace

// --- The Face group brush ---

namespace {

// A triangle the mask protects: its corners' mask averages kMaskedThreshold or more (the rule From mask and Delete
// masked use); on a micro level with its own mask, when most of its grid points are masked at least half.
bool triangleMasked(const Mesh& m, uint32_t t, bool microMask) {
    if (microMask) {
        const MicroMesh& mm = *m.micro;
        const uint8_t* g = mm.tileMask(t);
        const uint32_t S = mm.tileSamples(t);
        if (2 * uint32_t(std::count_if(g, g + S, [](uint8_t v) { return v >= 128; })) > S) return true;
    }
    if (!m.hasMask()) return false;
    const glm::uvec3& tri = m.triangles[t];
    return (m.maskAt(tri.x) + m.maskAt(tri.y) + m.maskAt(tri.z)) / 3.0f >= kMaskedThreshold;
}

} // namespace

size_t faceGroupDab(Sculptor& sculptor, Mesh& mesh, const BVH& bvh, const DabParams& p, uint32_t group, bool erase,
                    Symmetry sym) {
    if (!sculptor.strokeActive() || mesh.triangleCount() == 0 || !(p.radius > 0.0f)) return 0;
    const bool microMask = mesh.micro && mesh.micro->hasMask() && microMatches(mesh);
    static thread_local std::vector<uint32_t> candidates, region, seen;
    static thread_local std::vector<uint32_t> queue;
    auto clock = std::chrono::steady_clock::now();
    size_t changed = 0;
    auto set = [&](uint32_t t, uint32_t g) {
        if (mesh.facegroupAt(t) == g) return;
        mesh.ensureFaceGroups();
        sculptor.recordFaceGroup(mesh, t);
        mesh.facegroups[t] = g;
        mesh.groupChanged.push_back(t);
        ++changed;
    };
    for (const SymCopy& copy : Sculptor::copies(sym)) {
        const glm::vec3 center = copy.point(p.center), viewDir = copy.dir(p.viewDir);
        // A micro level's surface lies off the base by its displacement: reach a little further for the base triangle
        // under the cursor, so a small brush on a big base triangle still finds it.
        bvh.queryTriangles(mesh, center, mesh.micro ? p.radius * 2.0f : p.radius, candidates);
        region.clear();
        float nearest = std::numeric_limits<float>::max();
        uint32_t nearestTri = ~0u;
        // A big brush on a big mesh tests millions of candidates: blocks of them in parallel (read-only), their results joined
        // in block order, so the region (and the nearest triangle, the first of equals) is what a serial pass would find.
        constexpr size_t kBlock = 8192;
        struct Part {
            std::vector<uint32_t> region;
            float nearest = std::numeric_limits<float>::max();
            uint32_t nearestTri = ~0u;
        };
        static thread_local std::vector<Part> parts;
        const size_t blocks = (candidates.size() + kBlock - 1) / kBlock;
        if (parts.size() < blocks) parts.resize(blocks);
        // (a thread_local named inside the lambda would be the pool thread's own: bind this thread's first)
        std::vector<Part>& blockParts = parts;
        const std::vector<uint32_t>& tested = candidates;
        poolFor(tested.size(), [&](size_t b, size_t e) {
            Part& part = blockParts[b / kBlock];
            part.region.clear();
            part.nearest = std::numeric_limits<float>::max();
            part.nearestTri = ~0u;
            for (size_t i = b; i < e; ++i) {
                const uint32_t t = tested[i];
                if (mesh.triangleHidden(t)) continue;
                const glm::uvec3& tri = mesh.triangles[t];
                glm::vec3 bary;
                const glm::vec3 q = closestPointOnTriangle(center, mesh.positions[tri.x], mesh.positions[tri.y], mesh.positions[tri.z], bary);
                const float d = glm::distance(q, center);
                const bool facing = !p.frontFacesOnly || glm::dot(faceNormal(mesh, t), viewDir) <= 0.0f;
                if (d < part.nearest && facing) part.nearest = d, part.nearestTri = t;
                if (d > p.radius || !facing) continue;
                part.region.push_back(t);
            }
        }, kBlock);
        for (size_t b = 0; b < blocks; ++b) {
            region.insert(region.end(), blockParts[b].region.begin(), blockParts[b].region.end());
            if (blockParts[b].nearest < nearest) nearest = blockParts[b].nearest, nearestTri = blockParts[b].nearestTri;
        }
        if (region.empty() && nearestTri != ~0u && mesh.micro) region.push_back(nearestTri); // (the base triangle under the dab)
        // A quad goes whole: its other half joins when it is visible too.
        if (mesh.hasQuads()) {
            const size_t n = region.size();
            for (size_t i = 0; i < n; ++i) {
                const uint32_t u = mesh.quadPartners[region[i]];
                if (u < mesh.triangleCount() && !mesh.triangleHidden(u)) region.push_back(u);
            }
            std::sort(region.begin(), region.end());
            region.erase(std::unique(region.begin(), region.end()), region.end());
        }
        std::erase_if(region, [&](uint32_t t) { return triangleMasked(mesh, t, microMask); });
        if (!erase) {
            for (uint32_t t : region) set(t, group);
            continue;
        }
        // Erase: the triangles of `group` under the brush take the group of the nearest triangle along the surface that
        // is not in it, found by a flood from the border (a drag along a border moves it back). A piece with no
        // outside group in reach stays as it is.
        std::vector<uint32_t>& mine = seen;
        mine.clear();
        for (uint32_t t : region)
            if (mesh.facegroupAt(t) == group) mine.push_back(t);
        if (mine.empty()) continue;
        std::sort(mine.begin(), mine.end());
        auto isMine = [&](uint32_t t) { return std::binary_search(mine.begin(), mine.end(), t); };
        std::vector<uint32_t> take(mine.size(), kUnassigned); // the group each takes (parallel to `mine`)
        queue.clear();
        auto indexOf = [&](uint32_t t) { return size_t(std::lower_bound(mine.begin(), mine.end(), t) - mine.begin()); };
        for (size_t i = 0; i < mine.size(); ++i)
            forEachEdgeNeighbor(mesh, mine[i], [&](uint32_t u) {
                if (take[i] != kUnassigned || mesh.triangleHidden(u) || mesh.facegroupAt(u) == group) return;
                take[i] = mesh.facegroupAt(u);
                queue.push_back(uint32_t(i));
            });
        for (size_t head = 0; head < queue.size(); ++head) {
            const uint32_t i = queue[head];
            forEachEdgeNeighbor(mesh, mine[i], [&](uint32_t u) {
                if (!isMine(u)) return;
                const size_t j = indexOf(u);
                if (take[j] != kUnassigned) return;
                take[j] = take[i];
                queue.push_back(uint32_t(j));
            });
        }
        for (size_t i = 0; i < mine.size(); ++i)
            if (take[i] != kUnassigned) set(mine[i], take[i]);
    }
    // A micro level's renderer re-sends its base triangles' records whole; so does a change of a quarter of the mesh (the
    // renderer sends the changed chunks of groups: a few MB for a big brush on Lucy 28M, far less than the whole data).
    if (changed && (mesh.micro || mesh.groupChanged.size() > std::max<size_t>(4096, mesh.triangleCount() / 4))) {
        mesh.facesDirty = true;
        mesh.groupChanged.clear();
    }
    sculptor.timings.kernelMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - clock).count();
    ++sculptor.timings.dabs;
    return changed;
}

uint32_t nextFaceGroupId(const Mesh& mesh) {
    if (mesh.triangleCount() == 0) return 0;
    uint32_t id = 1; // everything is at least in the default group 0
    for (uint32_t g : mesh.facegroups) id = std::max(id, g + 1);
    return id;
}

size_t visibleFaceGroupCount(const Mesh& mesh) {
    std::set<uint32_t> ids;
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t)
        if (!mesh.triangleHidden(t)) ids.insert(mesh.facegroupAt(t));
    return ids.size();
}

std::vector<uint32_t> groupsByNormals(const Mesh& mesh, float maxAngleDegrees) {
    std::vector<glm::vec3> normals(mesh.triangleCount());
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t) normals[t] = faceNormal(mesh, t);
    const float minDot = std::cos(glm::radians(std::clamp(maxAngleDegrees, 0.0f, 180.0f))) - 1e-5f;
    // Region growing across edges: two neighbours join when the angle between THEIR normals (the fold along the shared
    // edge) is within the limit. Comparing with the region's first triangle instead would cut a smooth sphere into
    // patches wherever it had turned `angle` away from the seed (the blotchy "By normals" of 0.16.x). Smooth curvature
    // never splits; only a crease sharper than the angle does. The regions are the connected components of the "soft
    // edge" graph, so the result does not depend on the order the fill runs in.
    return floodGroups(mesh, [&](uint32_t, uint32_t t, uint32_t u) {
        // Degenerate slivers have no normal; let them join their neighbours.
        if (normals[u] == glm::vec3(0.0f) || normals[t] == glm::vec3(0.0f)) return true;
        return glm::dot(normals[t], normals[u]) >= minDot;
    });
}

std::vector<uint32_t> groupsByConnectivity(const Mesh& mesh) {
    return floodGroups(mesh, [](uint32_t, uint32_t, uint32_t) { return true; });
}

std::vector<uint32_t> groupsByUvs(const Mesh& mesh) {
    if (!mesh.hasUvs()) return {};
    // Neighbours join when the corners at both shared vertices have the same UVs (no seam between them).
    return floodGroups(mesh, [&](uint32_t, uint32_t t, uint32_t u) {
        const glm::uvec3& a = mesh.triangles[t];
        const glm::uvec3& b = mesh.triangles[u];
        int shared = 0;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) {
                if (a[i] != b[j]) continue;
                if (glm::any(glm::greaterThan(glm::abs(mesh.uvs[3 * size_t(t) + size_t(i)] - mesh.uvs[3 * size_t(u) + size_t(j)]),
                                              glm::vec2(1e-6f))))
                    return false;
                ++shared;
            }
        return shared >= 2;
    });
}

std::vector<uint32_t> trianglesFromMask(const Mesh& mesh) {
    std::vector<uint32_t> taken;
    // A quad (two triangles) is decided as one, so the border never cuts a quad along its diagonal (the "teeth" along a
    // sharpened mask, #bug-reports 11-29): `u` is the partner of `t`; a visible pair is handled at its lower triangle.
    auto decide = [&](auto&& masked) {
        for (uint32_t t = 0; t < mesh.triangleCount(); ++t) {
            if (mesh.triangleHidden(t)) continue;
            const uint32_t u = mesh.quadPartnerAt(t);
            // (a quad with one half hidden: the visible half decides alone)
            const bool pair = u != Mesh::kNoQuad && !mesh.triangleHidden(u);
            if (pair && u < t) continue;
            if (masked(t, pair ? u : Mesh::kNoQuad)) {
                taken.push_back(t);
                if (pair) taken.push_back(u);
            }
        }
    };
    if (mesh.micro && mesh.micro->hasMask() && microMatches(mesh)) {
        // A micro level brushes with its own mask (per grid point): a base triangle joins when more than half of its
        // grid points are masked at least half (its shared edges and corners counted with it, as with the base rule);
        // a quad when more than half of both triangles' points are.
        const MicroMesh& mm = *mesh.micro;
        decide([&](uint32_t t, uint32_t u) {
            uint32_t on = 0, all = 0;
            for (uint32_t k : {t, u}) {
                if (k == Mesh::kNoQuad) continue;
                const uint8_t* g = mm.tileMask(k);
                const uint32_t S = mm.tileSamples(k);
                on += uint32_t(std::count_if(g, g + S, [](uint8_t v) { return v >= 128; }));
                all += S;
            }
            return 2 * on > all;
        });
    }
    if (taken.empty() && mesh.hasMask()) { // (the base mesh's)
        // Average mask of the triangle's corners >= 0.5; a quad: the average of its four distinct corners.
        decide([&](uint32_t t, uint32_t u) {
            uint32_t corners[6];
            int count = 0;
            for (uint32_t k : {t, u}) {
                if (k == Mesh::kNoQuad) continue;
                const glm::uvec3& tri = mesh.triangles[k];
                for (uint32_t v : {tri.x, tri.y, tri.z})
                    if (std::find(corners, corners + count, v) == corners + count) corners[count++] = v;
            }
            float sum = 0.0f;
            for (int i = 0; i < count; ++i) sum += mesh.maskAt(corners[i]);
            return sum >= 0.5f * float(count);
        });
    }
    return taken;
}

std::vector<uint32_t> groupsFromMask(const Mesh& mesh, size_t* changed) {
    std::vector<uint32_t> groups = currentGroups(mesh);
    const uint32_t id = nextFaceGroupId(mesh);
    const std::vector<uint32_t> taken = trianglesFromMask(mesh);
    for (uint32_t t : taken) groups[t] = id;
    if (changed) *changed = taken.size();
    return groups;
}

std::string duplicateUnmaskedBlocked(const Mesh& mesh) {
    if (mesh.micro) return "a micro level";
    if (mesh.multires || mesh.frozen) return "subdivision levels";
    if (!mesh.paintLayers.empty() || mesh.texture) return "paint layers or a painted texture";
    if (!mesh.forgespheres.empty() || !mesh.tube.points.empty() || mesh.bridge.active() || mesh.skin) return "a Forge Sphere, Tube, Bridge or rigged Part";
    return {};
}

bool duplicateUnmasked(const Mesh& mesh, Mesh& out, uint32_t& group, size_t& count, std::string& error) {
    if (const std::string why = duplicateUnmaskedBlocked(mesh); !why.empty()) {
        error = "A copy inside the Part isn't possible with " + why + " (Duplicate Part works)";
        return false;
    }
    const std::vector<uint32_t> masked = trianglesFromMask(mesh);
    std::vector<uint8_t> keep(mesh.triangleCount(), 0);
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t) keep[t] = mesh.triangleHidden(t) ? 0 : 1;
    for (uint32_t t : masked) keep[t] = 0;
    const Mesh piece = extractTriangles(mesh, keep);
    if (piece.triangleCount() == 0) {
        error = "Nothing unmasked to copy";
        return false;
    }
    group = nextFaceGroupId(mesh);
    count = piece.triangleCount();
    out = mesh;
    const uint32_t v0 = uint32_t(out.vertexCount()), t0 = uint32_t(out.triangleCount());
    const size_t nv = piece.vertexCount(), nt = piece.triangleCount();
    // The originals stay put: fully masked (the copy is unmasked, so a drag moves the copy alone).
    if (!out.hasMask()) out.mask.assign(v0, 0.0f);
    for (uint32_t t = 0; t < t0; ++t)
        if (keep[t])
            for (uint32_t v : {mesh.triangles[t].x, mesh.triangles[t].y, mesh.triangles[t].z}) out.mask[v] = 1.0f;
    out.mask.resize(v0 + nv, 0.0f);
    out.ensureFaceGroups();
    out.facegroups.resize(t0 + nt, group);
    out.positions.insert(out.positions.end(), piece.positions.begin(), piece.positions.end());
    for (const glm::uvec3& t : piece.triangles) out.triangles.push_back(t + glm::uvec3(v0));
    if (out.hasColors()) out.colors.insert(out.colors.end(), piece.colors.begin(), piece.colors.end());
    if (out.hasHidden()) out.hidden.resize(t0 + nt, 0);
    if (out.hasUvs()) out.uvs.insert(out.uvs.end(), piece.uvs.begin(), piece.uvs.end());
    if (!out.uvFlags.empty()) out.uvFlags.resize(size_t(t0 + nt) * 3, 0);
    if (!out.creases.empty()) out.creases.resize(size_t(t0 + nt) * 3, 0.0f);
    if (!out.layers.empty()) {
        out.base.insert(out.base.end(), piece.base.begin(), piece.base.end());
        for (size_t i = 0; i < out.layers.size(); ++i)
            out.layers[i].delta.insert(out.layers[i].delta.end(), piece.layers[i].delta.begin(), piece.layers[i].delta.end());
    }
    if (out.hasQuads())
        for (uint32_t t = 0; t < nt; ++t) {
            const uint32_t u = piece.hasQuads() ? piece.quadPartners[t] : Mesh::kNoQuad;
            out.quadPartners.push_back(u == Mesh::kNoQuad ? Mesh::kNoQuad : u + t0);
        }
    out.rebuildTopology();
    out.recomputeAllNormals();
    return true;
}

std::vector<uint32_t> groupsRerolled(const Mesh& mesh, uint32_t group) {
    std::vector<uint32_t> groups = currentGroups(mesh);
    const uint32_t id = nextFaceGroupId(mesh);
    bool any = false;
    for (uint32_t& g : groups)
        if (g == group) g = id, any = true;
    if (!any) groups.clear();
    return groups;
}

std::vector<uint32_t> groupsMergeVisible(const Mesh& mesh) {
    std::vector<uint32_t> groups = currentGroups(mesh);
    uint32_t id = kUnassigned;
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t)
        if (!mesh.triangleHidden(t)) id = std::min(id, groups[t]);
    if (id == kUnassigned) return groups;
    // The lowest id is often shared with the hidden part (an ungrouped mesh is all group 0): then the visible part
    // takes a fresh id, so it becomes its own group instead of staying what it was.
    bool sharedWithHidden = false;
    uint32_t fresh = 1;
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t) {
        fresh = std::max(fresh, groups[t] + 1);
        sharedWithHidden = sharedWithHidden || (mesh.triangleHidden(t) && groups[t] == id);
    }
    if (sharedWithHidden) id = fresh;
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t)
        if (!mesh.triangleHidden(t)) groups[t] = id;
    return groups;
}

std::vector<uint8_t> hiddenHideGroup(const Mesh& mesh, uint32_t group) {
    std::vector<uint8_t> hidden = currentHidden(mesh);
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t)
        if (mesh.facegroupAt(t) == group) hidden[t] = 1;
    return unlessAllHidden(std::move(hidden));
}

std::vector<uint8_t> hiddenIsolateGroup(const Mesh& mesh, uint32_t group) {
    std::vector<uint8_t> hidden(mesh.triangleCount());
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t) hidden[t] = uint8_t(mesh.facegroupAt(t) == group ? 0 : 1);
    return unlessAllHidden(std::move(hidden));
}

std::vector<uint8_t> hiddenInverted(const Mesh& mesh) {
    std::vector<uint8_t> hidden(mesh.triangleCount());
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t) hidden[t] = uint8_t(mesh.triangleHidden(t) ? 0 : 1);
    return unlessAllHidden(std::move(hidden));
}

namespace {

// The groups with a triangle (of the kind `visible` says) that has a point in `touching`; `touching` = the points of
// the triangles of the other kind.
std::set<uint32_t> groupsTouching(const Mesh& mesh, bool visible, const std::vector<uint8_t>& touching) {
    std::set<uint32_t> groups;
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t) {
        if (mesh.triangleHidden(t) == visible) continue;
        const glm::uvec3& tri = mesh.triangles[t];
        if (touching[tri.x] || touching[tri.y] || touching[tri.z]) groups.insert(mesh.facegroupAt(t));
    }
    return groups;
}

std::vector<uint8_t> pointsOf(const Mesh& mesh, bool visible) {
    std::vector<uint8_t> points(mesh.vertexCount(), 0);
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t)
        if (mesh.triangleHidden(t) != visible)
            for (uint32_t v : {mesh.triangles[t].x, mesh.triangles[t].y, mesh.triangles[t].z}) points[v] = 1;
    return points;
}

} // namespace

std::vector<uint8_t> hiddenGrownByGroups(const Mesh& mesh) {
    if (!mesh.hasHidden()) return {};
    const std::set<uint32_t> groups = groupsTouching(mesh, false, pointsOf(mesh, true));
    std::vector<uint8_t> hidden = currentHidden(mesh);
    bool changed = false;
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t)
        if (hidden[t] && groups.count(mesh.facegroupAt(t))) hidden[t] = 0, changed = true;
    return changed ? hidden : std::vector<uint8_t>{};
}

std::vector<uint8_t> hiddenShrunkByGroups(const Mesh& mesh) {
    if (!mesh.hasHidden()) return {};
    const std::set<uint32_t> groups = groupsTouching(mesh, true, pointsOf(mesh, false));
    std::vector<uint8_t> hidden = currentHidden(mesh);
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t)
        if (groups.count(mesh.facegroupAt(t))) hidden[t] = 1;
    if (hidden == currentHidden(mesh)) return {};
    return unlessAllHidden(std::move(hidden));
}

namespace {

// One ring of triangles: the triangles of the kind `visible` says (shown / hidden) that share a point with a triangle of
// the other kind, plus their quad partners. `mirrors`: points whose image under a copy is a point of the other kind
// count as touching too (found by position, within a tiny tolerance), so an asymmetric shown part grows evenly.
std::vector<uint8_t> ringTriangles(const Mesh& mesh, bool visible, const std::vector<SymCopy>& mirrors) {
    std::vector<uint8_t> points = pointsOf(mesh, !visible); // (the other kind's points)
    bool any = false;
    for (const SymCopy& m : mirrors) any = any || !m.identity();
    if (any && mesh.vertexCount() > 0) {
        // The images of the points under each copy, found by position in a hash of the points (a grid of 1e-4 of the
        // diagonal). A copy's images form a group, so "the image of a candidate's point is a point of the other kind" is the same
        // statement as "the image of a point of the other kind is the candidate's point": walk whichever set is smaller (a
        // few shown points beside millions of hidden ones), so a press costs the size of the shown part.
        const std::vector<uint8_t> cands = pointsOf(mesh, visible);
        size_t nPoints = 0, nCands = 0;
        for (uint8_t f : points) nPoints += f;
        for (uint8_t f : cands) nCands += f;
        const bool walkPoints = nPoints <= nCands;
        glm::vec3 lo(1e30f), hi(-1e30f);
        for (const glm::vec3& p : mesh.positions) lo = glm::min(lo, p), hi = glm::max(hi, p);
        const float cell = std::max(glm::length(hi - lo) * 1e-4f, 1e-9f);
        auto key = [&](const glm::vec3& p) {
            const glm::ivec3 c(glm::floor((p - lo) / cell));
            return (uint64_t(uint32_t(c.x)) * 73856093ull) ^ (uint64_t(uint32_t(c.y)) * 19349663ull) ^ (uint64_t(uint32_t(c.z)) * 83492791ull);
        };
        std::unordered_multimap<uint64_t, uint32_t> grid;
        grid.reserve(mesh.vertexCount());
        for (uint32_t v = 0; v < mesh.vertexCount(); ++v) grid.emplace(key(mesh.positions[v]), v);
        const std::vector<uint8_t>& walk = walkPoints ? points : cands;
        std::vector<uint8_t> mirrored = points;
        for (const SymCopy& m : mirrors) {
            if (m.identity()) continue;
            for (uint32_t v = 0; v < mesh.vertexCount(); ++v) {
                if (!walk[v]) continue;
                const glm::vec3 img = m.point(mesh.positions[v]);
                // (the image's own cell and its neighbours: a point on a cell border)
                for (int dz = -1; dz <= 1; ++dz)
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx) {
                            auto [first, last] = grid.equal_range(key(img + glm::vec3(dx, dy, dz) * cell));
                            for (auto it = first; it != last; ++it) {
                                if (glm::distance(mesh.positions[it->second], img) > cell * 1.5f) continue;
                                if (walkPoints) mirrored[it->second] = 1; // (a candidate's point whose image is a point)
                                else if (points[it->second]) mirrored[v] = 1; // (this candidate point's image is a point)
                            }
                        }
            }
        }
        points = std::move(mirrored);
    }
    std::vector<uint8_t> ring(mesh.triangleCount(), 0);
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t) {
        if (mesh.triangleHidden(t) == visible) continue;
        const glm::uvec3& tri = mesh.triangles[t];
        if (!(points[tri.x] || points[tri.y] || points[tri.z])) continue;
        ring[t] = 1;
        const uint32_t u = mesh.quadPartnerAt(t);
        if (u != Mesh::kNoQuad && mesh.triangleHidden(u) == mesh.triangleHidden(t)) ring[u] = 1;
    }
    return ring;
}

} // namespace

std::vector<uint8_t> hiddenGrownByRing(const Mesh& mesh, const std::vector<SymCopy>& mirrors) {
    if (!mesh.hasHidden()) return {};
    const std::vector<uint8_t> ring = ringTriangles(mesh, false, mirrors);
    std::vector<uint8_t> hidden = currentHidden(mesh);
    bool changed = false;
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t)
        if (ring[t]) hidden[t] = 0, changed = true;
    return changed ? hidden : std::vector<uint8_t>{};
}

std::vector<uint8_t> hiddenShrunkByRing(const Mesh& mesh, const std::vector<SymCopy>& mirrors) {
    if (!mesh.hasHidden()) return {};
    const std::vector<uint8_t> ring = ringTriangles(mesh, true, mirrors);
    std::vector<uint8_t> hidden = currentHidden(mesh);
    bool changed = false;
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t)
        if (ring[t]) hidden[t] = 1, changed = true;
    return changed ? unlessAllHidden(std::move(hidden)) : std::vector<uint8_t>{};
}

bool edgeBordersHidden(const Mesh& mesh, const EdgeTopology& topo, uint32_t edge) {
    if (edge >= topo.edgeCount() || topo.open(edge)) return false;
    const uint32_t c = topo.edgeCorner[edge];
    return mesh.triangleHidden(c / 3) != mesh.triangleHidden(topo.twin[c] / 3);
}

std::vector<uint32_t> edgeLoopStrip(const Mesh& mesh, const EdgeTopology& topo, uint32_t edge, bool show,
                                    const std::vector<SymCopy>& mirrors) {
    if (edge >= topo.edgeCount()) return {};
    // The edge and its images: an image is the edge whose ends lie where the copy puts this one's.
    std::vector<uint32_t> seeds{edge};
    const glm::vec3 a = mesh.positions[topo.ends[edge].x], b = mesh.positions[topo.ends[edge].y];
    float tol = -1.0f;
    for (const SymCopy& m : mirrors) {
        if (m.identity()) continue;
        if (tol < 0.0f) {
            glm::vec3 lo(1e30f), hi(-1e30f);
            for (const glm::vec3& p : mesh.positions) lo = glm::min(lo, p), hi = glm::max(hi, p);
            tol = std::max(glm::length(hi - lo) * 2e-4f, 1e-9f);
        }
        const glm::vec3 ma = m.point(a), mb = m.point(b);
        uint32_t image = kNoEdge;
        float nearest = 2.0f * tol; // (both ends; the closest one, else a neighbour shorter than tol could win)
        for (uint32_t e = 0; e < topo.edgeCount(); ++e) {
            const glm::vec3 &p = mesh.positions[topo.ends[e].x], &q = mesh.positions[topo.ends[e].y];
            const float d = std::min(glm::distance(p, ma) + glm::distance(q, mb), glm::distance(p, mb) + glm::distance(q, ma));
            if (d <= nearest) nearest = d, image = e;
        }
        if (image != kNoEdge) seeds.push_back(image);
    }
    std::vector<uint8_t> taken(mesh.triangleCount(), 0);
    std::vector<uint32_t> out;
    for (uint32_t seed : seeds) {
        if (show) {
            // The hidden polygon across the border; the strip along the border crosses that polygon's side edges.
            if (!edgeBordersHidden(mesh, topo, seed)) continue;
            const uint32_t c = topo.edgeCorner[seed];
            const uint32_t h = mesh.triangleHidden(c / 3) ? c / 3 : topo.twin[c] / 3;
            if (mesh.quadPartnerAt(h) == Mesh::kNoQuad) continue; // (a triangle is no part of a loop)
            const glm::uvec2 ends = topo.ends[seed];
            uint32_t side = kNoEdge;
            for (uint32_t t : {h, mesh.quadPartnerAt(h)}) {
                if (t == Mesh::kNoQuad) continue;
                for (uint32_t k = 0; k < 3 && side == kNoEdge; ++k) {
                    const uint32_t e = topo.cornerEdge[t * 3 + k];
                    if (e == kNoEdge || e == seed) continue;
                    const glm::uvec2 v = topo.ends[e];
                    if (v.x == ends.x || v.x == ends.y || v.y == ends.x || v.y == ends.y) side = e;
                }
            }
            if (side == kNoEdge) continue;
            seed = side;
        }
        for (uint32_t q : edgeRing(mesh, topo, seed).quads)
            for (uint32_t t : {q, mesh.quadPartnerAt(q)})
                if (t != Mesh::kNoQuad && !taken[t] && mesh.triangleHidden(t) == show) taken[t] = 1, out.push_back(t);
    }
    return out;
}

std::vector<uint8_t> hiddenByRect(const Mesh& mesh, const glm::mat4& viewProj, glm::vec2 rectMin, glm::vec2 rectMax,
                                  bool hideInside, const std::vector<SymCopy>& mirrors, bool touching) {
    const glm::vec2 lo = glm::min(rectMin, rectMax), hi = glm::max(rectMin, rectMax);
    return hiddenByShape(
        mesh, viewProj, [&](glm::vec2 p) { return p.x >= lo.x && p.x <= hi.x && p.y >= lo.y && p.y <= hi.y; },
        [&](const glm::vec2* pts, int n) { return rectTouchesConvex(lo, hi, pts, n); }, touching, hideInside, mirrors);
}

std::vector<uint8_t> hiddenByLasso(const Mesh& mesh, const glm::mat4& viewProj, const std::vector<glm::vec2>& lasso,
                                   bool hideInside, const std::vector<SymCopy>& mirrors, bool touching) {
    const ScreenPolygon polygon(lasso);
    return hiddenByShape(
        mesh, viewProj, [&](glm::vec2 p) { return polygon.contains(p); },
        [&](const glm::vec2* pts, int n) { return polygon.touchesConvex(pts, n); }, touching, hideInside, mirrors);
}

bool facegroupIsolated(const Mesh& mesh, uint32_t group) {
    bool any = false;
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t) {
        const bool in = mesh.facegroupAt(t) == group;
        if (in == mesh.triangleHidden(t)) return false;
        any = any || in;
    }
    return any;
}

Mesh deleteHiddenTriangles(const Mesh& mesh) {
    if (!mesh.hasHidden()) return mesh;
    std::vector<uint8_t> keep(mesh.triangleCount());
    for (uint32_t t = 0; t < keep.size(); ++t) keep[t] = !mesh.triangleHidden(t);
    return extractTriangles(mesh, keep);
}

std::vector<uint8_t> trianglesIn(const Mesh& mesh, TriangleSet set, size_t* count) {
    const size_t nt = mesh.triangleCount();
    std::vector<uint8_t> in(nt, uint8_t(0));
    size_t n = 0;
    if (set == TriangleSet::Hidden) {
        for (size_t t = 0; t < nt && t < mesh.hidden.size(); ++t) n += in[t] = mesh.hidden[t] != 0;
    } else {
        const bool masked = set == TriangleSet::Masked;
        const size_t nv = mesh.mask.size();
        for (size_t t = 0; t < nt; ++t) {
            const glm::uvec3 v = mesh.triangles[t];
            float sum = 0.0f;
            if (nv) sum = (v.x < nv ? mesh.mask[v.x] : 0.0f) + (v.y < nv ? mesh.mask[v.y] : 0.0f) + (v.z < nv ? mesh.mask[v.z] : 0.0f);
            n += in[t] = (sum > 3.0f * kMaskedThreshold) == masked;
        }
    }
    if (count) *count = n;
    return in;
}

bool maskedOnHidden(const Mesh& mesh) {
    const std::vector<uint8_t> in = trianglesIn(mesh, TriangleSet::Masked);
    for (uint32_t t = 0; t < in.size(); ++t)
        if (in[t] && mesh.triangleHidden(t)) return true;
    return false;
}

Mesh extractTriangles(const Mesh& mesh, const std::vector<uint8_t>& keep) { return rebuildTriangles(mesh, keep, {}); }

Mesh rebuildTriangles(const Mesh& mesh, const std::vector<uint8_t>& keep, const TriangleRebuild& how) {
    const size_t nt = mesh.triangleCount();
    const size_t ids = how.source ? how.source->size() : mesh.vertexCount();
    std::vector<uint32_t> remap(ids, kUnassigned);
    std::vector<uint32_t> kept; // the source vertex of each new vertex
    Mesh out;
    out.frame = mesh.frame; // a piece of a Part sits where the Part sits
    bool anyHidden = false;
    std::vector<uint32_t> newTriangle(mesh.hasQuads() ? nt : 0, Mesh::kNoQuad);
    for (uint32_t t = 0; t < nt; ++t) {
        if (t >= keep.size() || !keep[t]) continue;
        if (!newTriangle.empty()) newTriangle[t] = uint32_t(out.triangles.size());
        const glm::uvec3 c = how.corners ? (*how.corners)[t] : mesh.triangles[t];
        const bool flip = how.flip && (*how.flip)[t];
        glm::uvec3 tri;
        for (int k = 0; k < 3; ++k) {
            uint32_t& r = remap[c[k]];
            if (r == kUnassigned) {
                r = static_cast<uint32_t>(kept.size());
                kept.push_back(how.source ? (*how.source)[c[k]] : c[k]);
            }
            tri[k] = r;
        }
        if (flip) std::swap(tri.y, tri.z);
        out.triangles.push_back(tri);
        out.hidden.push_back(mesh.triangleHidden(t) ? 1 : 0);
        anyHidden |= mesh.triangleHidden(t);
        if (mesh.hasFaceGroups()) out.facegroups.push_back(mesh.facegroups[t]);
        if (mesh.hasUvs()) {
            const auto uv = mesh.uvs.begin() + std::ptrdiff_t(t) * 3;
            if (flip) out.uvs.insert(out.uvs.end(), {uv[0], uv[2], uv[1]});
            else out.uvs.insert(out.uvs.end(), uv, uv + 3);
        }
    }
    out.positions.reserve(kept.size());
    for (uint32_t v : kept) out.positions.push_back(mesh.positions[v]);
    if (mesh.hasUvs()) { // the painted texture still fits the kept UVs (shared until one side paints)
        out.texture = mesh.texture;
        out.paintToTexture = mesh.paintToTexture;
    }
    if (mesh.hasMask())
        for (uint32_t v : kept) out.mask.push_back(mesh.mask[v]);
    if (mesh.hasColors())
        for (uint32_t v : kept) out.colors.push_back(mesh.colors[v]);
    if (!mesh.layers.empty()) {
        for (uint32_t v : kept) out.base.push_back(mesh.base[v]);
        for (const auto& l : mesh.layers) {
            SculptLayer nl{l.name, {}, l.weight};
            nl.delta.reserve(kept.size());
            for (uint32_t v : kept) nl.delta.push_back(l.delta[v]);
            out.layers.push_back(std::move(nl));
        }
    }
    copyPaintLayers(mesh, out, kept);
    if (!anyHidden) out.clearHidden();
    remapQuads(mesh, newTriangle, out); // a quad loses its pairing when only one half is kept
    out.rebuildTopology();
    out.recomputeAllNormals();
    return out;
}

void registerFaceGroupCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;

    // --- Face groups ---
    reg.add(
        {"facegroup_auto_by_normals",
         "Split the visible surface into face groups wherever it turns more than an angle (each flat side of a "
         "box becomes a group).",
         {{"angle", T::Number, "Largest normal deviation inside one group, in degrees (1-180). Default 30.", false}},
         [](Document& doc, const Args& a) -> CommandResult {
             const float angle = float(std::clamp(argNumber(a, "angle", 30.0), 1.0, 180.0));
             commitFaceGroups(doc, groupsByNormals(doc.mesh, angle), "Groups by Normals");
             return {true, groupSummary(doc.mesh)};
         }});

    reg.add({"facegroup_by_connectivity",
             "Give every disconnected piece of the visible mesh its own face group.",
             {},
             [](Document& doc, const Args&) -> CommandResult {
                 commitFaceGroups(doc, groupsByConnectivity(doc.mesh), "Groups by Connectivity");
                 return {true, groupSummary(doc.mesh)};
             }});

    reg.add({"facegroup_uv",
             "Give every UV island of the visible mesh its own face group.", {},
             [](Document& doc, const Args&) -> CommandResult {
                 if (!doc.mesh.hasUvs()) return {false, "This mesh has no UVs: unwrap it first (Tool > UV Map)"};
                 commitFaceGroups(doc, groupsByUvs(doc.mesh), "Group by UVs");
                 return {true, groupSummary(doc.mesh)};
             }});

    reg.add({"facegroup_from_mask",
             "Move the masked (visible) part of the mesh into a new face group.", {},
             [](Document& doc, const Args&) -> CommandResult {
                 size_t n = 0;
                 std::vector<uint32_t> groups = groupsFromMask(doc.mesh, &n);
                 if (n == 0) return {false, "Nothing is masked"};
                 const uint32_t id = nextFaceGroupId(doc.mesh);
                 commitFaceGroups(doc, groups, "Group from Mask");
                 return {true, "Face Group " + std::to_string(id) + " with " + std::to_string(n) + " masked triangles"};
             }});

    reg.add({"facegroup_reroll",
             "Give a face group another colour (it moves to a fresh id, one undo step): what a repeated Ctrl+W does.",
             {{"group", T::Number, "Face Group id.", true}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const uint32_t group = uint32_t(std::max(0.0, argNumber(a, "group", 0)));
                 std::vector<uint32_t> groups = groupsRerolled(doc.mesh, group);
                 if (groups.empty()) return {false, "No face group " + std::to_string(group)};
                 const uint32_t id = nextFaceGroupId(doc.mesh);
                 commitFaceGroups(doc, groups, "New Face Group Colour");
                 return {true, "Face Group " + std::to_string(id)};
             }});

    reg.add({"duplicate_unmasked",
             "Copy the unmasked part of the active Part (all of it when nothing is masked) into the same Part, as a "
             "loose shell in a new face group. The copy stays unmasked and the original is masked, so a Gizmo drag moves "
             "the copy (Ctrl+drag a Gizmo handle). One undo step.",
             {},
             [](Document& doc, const Args&) -> CommandResult {
                 Mesh out;
                 uint32_t group = 0;
                 size_t n = 0;
                 std::string error;
                 if (!duplicateUnmasked(doc.mesh, out, group, n, error)) return {false, error};
                 doc.replaceMeshUndoable(std::move(out), "Duplicate in Part");
                 return {true, "Copied " + std::to_string(n) + " triangles into Face Group " + std::to_string(group) +
                                   "; the original stays masked"};
             }});

    reg.add({"facegroup_clear", "Remove all face groups (everything returns to one group).", {},
             [](Document& doc, const Args&) -> CommandResult {
                 commitFaceGroups(doc, std::vector<uint32_t>(doc.mesh.triangleCount(), 0u), "Clear Face Groups");
                 return {true, "Face Groups cleared"};
             }});

    reg.add({"facegroup_merge_visible", "Merge everything visible into a single face group.", {},
             [](Document& doc, const Args&) -> CommandResult {
                 commitFaceGroups(doc, groupsMergeVisible(doc.mesh), "Group Visible");
                 return {true, groupSummary(doc.mesh)};
             }});

    // --- Visibility ---
    reg.add({"hide_facegroup", "Hide one face group.",
             {{"group", T::Number, "Face Group id.", true}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const uint32_t group = uint32_t(std::max(0.0, argNumber(a, "group", 0)));
                 if (!groupExists(doc.mesh, group)) return {false, "No face group " + std::to_string(group)};
                 std::vector<uint8_t> hidden = hiddenHideGroup(doc.mesh, group);
                 if (hidden.empty()) return {false, "Hiding face group " + std::to_string(group) + " would hide everything"};
                 commitHidden(doc, hidden, "Hide Face Group");
                 return {true, visibleSummary(doc.mesh)};
             }});

    reg.add({"isolate_facegroup", "Show only one face group and hide the rest.",
             {{"group", T::Number, "Face Group id.", true}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const uint32_t group = uint32_t(std::max(0.0, argNumber(a, "group", 0)));
                 std::vector<uint8_t> hidden = hiddenIsolateGroup(doc.mesh, group);
                 if (hidden.empty()) return {false, "No face group " + std::to_string(group)};
                 commitHidden(doc, hidden, "Isolate Face Group");
                 return {true, visibleSummary(doc.mesh)};
             }});

    reg.add({"show_all", "Show every hidden part of the mesh again.", {},
             [](Document& doc, const Args&) -> CommandResult {
                 commitHidden(doc, std::vector<uint8_t>(doc.mesh.triangleCount(), uint8_t(0)), "Show All");
                 return {true, visibleSummary(doc.mesh)};
             }});

    reg.add({"invert_visibility", "Hide what is visible and show what is hidden.", {},
             [](Document& doc, const Args&) -> CommandResult {
                 std::vector<uint8_t> hidden = hiddenInverted(doc.mesh);
                 if (hidden.empty()) return {false, "Nothing is hidden"};
                 commitHidden(doc, hidden, "Invert Visibility");
                 return {true, visibleSummary(doc.mesh)};
             }});

    const ParamSpec symmetryParam{"symmetry", T::String,
                                  "Mirror axes, e.g. \"x\" or \"xz\": the mirror image of the shape counts as inside "
                                  "too, as the brushes mirror (#51; default none).",
                                  false};
    const ParamSpec touchingParam{"touching", T::Bool,
                                  "A face the shape touches counts as inside (default true); false: only a face whose centre "
                                  "is inside.",
                                  false};
    reg.add({"hide_rect",
             "Rectangle selection: keep the visible triangles inside a screen rectangle and "
             "hide the rest, or hide the inside instead. Coordinates are normalised (-1..1, y up) in the given view; "
             "without a view the rectangle spans the mesh seen from the front (+Z).",
             {{"x0", T::Number, "Rectangle left (-1..1). Default -1.", false},
              {"y0", T::Number, "Rectangle bottom (-1..1). Default -1.", false},
              {"x1", T::Number, "Rectangle right (-1..1). Default 1.", false},
              {"y1", T::Number, "Rectangle top (-1..1). Default 1.", false},
              {"inside", T::Bool, "Hide the inside instead of the outside.", false},
              {"view_proj", T::String, "Optional 16 numbers: column-major view-projection matrix.", false},
              symmetryParam,
              touchingParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 if (doc.mesh.triangleCount() == 0) return {false, "The mesh is empty"};
                 glm::mat4 vp;
                 std::string error;
                 std::vector<SymCopy> mirrors;
                 if (!viewProjArg(doc.mesh, a, vp, error) || !symmetryCopiesArg(a, doc.mesh, mirrors, error)) return {false, error};
                 const glm::vec2 lo(float(argNumber(a, "x0", -1)), float(argNumber(a, "y0", -1)));
                 const glm::vec2 hi(float(argNumber(a, "x1", 1)), float(argNumber(a, "y1", 1)));
                 const bool inside = argBool(a, "inside", false);
                 std::vector<uint8_t> hidden = hiddenByRect(doc.mesh, vp, lo, hi, inside, mirrors, argBool(a, "touching", true));
                 if (hidden.empty())
                     return {false, inside ? "That would hide everything" : "Nothing visible inside the rectangle"};
                 commitHidden(doc, hidden, inside ? "Hide Inside" : "Hide Outside");
                 return {true, visibleSummary(doc.mesh)};
             }});

    reg.add({"hide_lasso",
             "Lasso selection: keep the visible triangles inside a screen "
             "polygon and hide the rest, or hide the inside instead. Points are normalised (-1..1, y up) in the given "
             "view; without a view they span the mesh seen from the front (+Z).",
             {{"points", T::String, "The lasso: at least 3 points as \"x0 y0 x1 y1 ...\" (-1..1, y up).", true},
              {"inside", T::Bool, "Hide the inside instead of the outside.", false},
              {"view_proj", T::String, "Optional 16 numbers: column-major view-projection matrix.", false},
              symmetryParam,
              touchingParam},
             [](Document& doc, const Args& a) -> CommandResult {
                 if (doc.mesh.triangleCount() == 0) return {false, "The mesh is empty"};
                 glm::mat4 vp;
                 std::vector<glm::vec2> lasso;
                 std::string error;
                 std::vector<SymCopy> mirrors;
                 if (!viewProjArg(doc.mesh, a, vp, error) || !lassoArg(a, lasso, error) ||
                     !symmetryCopiesArg(a, doc.mesh, mirrors, error))
                     return {false, error};
                 const bool inside = argBool(a, "inside", false);
                 std::vector<uint8_t> hidden = hiddenByLasso(doc.mesh, vp, lasso, inside, mirrors, argBool(a, "touching", true));
                 if (hidden.empty())
                     return {false, inside ? "That would hide everything" : "Nothing visible inside the lasso"};
                 commitHidden(doc, hidden, inside ? "Hide Inside" : "Hide Outside");
                 return {true, visibleSummary(doc.mesh)};
             }});

    reg.add({"facegroup_grow_visible",
             "Show the whole face groups next to the shown part (one ring a press): isolate a group, then grow to its "
             "neighbours, step by step. One undo step.",
             {},
             [](Document& doc, const Args&) -> CommandResult {
                 std::vector<uint8_t> hidden = hiddenGrownByGroups(doc.mesh);
                 if (hidden.empty()) return {false, doc.mesh.hasHidden() ? "No face group touches the shown part" : "Nothing is hidden"};
                 commitHidden(doc, hidden, "Grow Shown by Face Groups");
                 return {true, groupSummary(doc.mesh) + ", " + visibleSummary(doc.mesh)};
             }});

    reg.add({"facegroup_shrink_visible",
             "Hide the shown face groups that touch the hidden part (one ring a press): takes back what "
             "facegroup_grow_visible added. One undo step.",
             {},
             [](Document& doc, const Args&) -> CommandResult {
                 std::vector<uint8_t> hidden = hiddenShrunkByGroups(doc.mesh);
                 if (hidden.empty())
                     return {false, doc.mesh.hasHidden() ? "That would hide everything (the shown groups all touch the hidden part)"
                                                         : "Nothing is hidden"};
                 commitHidden(doc, hidden, "Shrink Shown by Face Groups");
                 return {true, groupSummary(doc.mesh) + ", " + visibleSummary(doc.mesh)};
             }});

    // One ring of faces at a time (the Visibility section's Grow / Shrink): the part's outline walks outwards or inwards
    // over the triangles, whatever the face groups say.
    std::vector<ParamSpec> ringParams = {symmetryParam};
    for (const ParamSpec& p : radialSymmetryParams()) ringParams.push_back(p);
    reg.add({"grow_visible",
             "Show one more ring of faces around the shown part (the hidden triangles that touch it); repeat to walk "
             "outwards ring by ring. A quad's halves go together; with symmetry the mirrored shown part grows too. One undo step.",
             ringParams,
             [](Document& doc, const Args& a) -> CommandResult {
                 if (!doc.mesh.hasHidden()) return {false, "Nothing is hidden"};
                 std::vector<SymCopy> mirrors;
                 std::string error;
                 if (!symmetryCopiesArg(a, doc.mesh, mirrors, error)) return {false, error};
                 std::vector<uint8_t> hidden = hiddenGrownByRing(doc.mesh, mirrors);
                 if (hidden.empty()) return {false, "No hidden face touches the shown part"};
                 commitHidden(doc, hidden, "Grow Shown by One Ring");
                 return {true, visibleSummary(doc.mesh)};
             }});

    reg.add({"shrink_visible",
             "Hide the outermost ring of the shown part (the shown triangles that touch the hidden part); repeat to walk "
             "inwards ring by ring. Takes back what grow_visible added. Refused when it would hide everything. One undo step.",
             ringParams,
             [](Document& doc, const Args& a) -> CommandResult {
                 if (!doc.mesh.hasHidden()) return {false, "Nothing is hidden"};
                 std::vector<SymCopy> mirrors;
                 std::string error;
                 if (!symmetryCopiesArg(a, doc.mesh, mirrors, error)) return {false, error};
                 std::vector<uint8_t> hidden = hiddenShrunkByRing(doc.mesh, mirrors);
                 if (hidden.empty()) return {false, "That would hide everything (the shown part is only one ring wide)"};
                 commitHidden(doc, hidden, "Shrink Shown by One Ring");
                 return {true, visibleSummary(doc.mesh)};
             }});

    for (const bool show : {false, true}) {
        std::vector<ParamSpec> loopParams = {{"edge", T::Number, "The edge (an index as edge_select takes it).", true}, symmetryParam};
        for (const ParamSpec& p : radialSymmetryParams()) loopParams.push_back(p);
        reg.add({show ? "show_edge_loop" : "hide_edge_loop",
                 show ? "Show one hidden loop of faces: the strip of quads lying just beyond an edge that borders the hidden "
                        "part. With symmetry the mirrored loop too. One undo step."
                      : "Hide one loop of faces: the strip of quads running through an edge, crossing it, until it closes or "
                        "meets a triangle or an open border. With symmetry the mirrored loop too. One undo step.",
                 loopParams,
                 [show](Document& doc, const Args& a) -> CommandResult {
                     if (doc.mesh.triangleCount() == 0) return {false, "The mesh is empty"};
                     std::vector<SymCopy> mirrors;
                     std::string error;
                     if (!symmetryCopiesArg(a, doc.mesh, mirrors, error)) return {false, error};
                     const EdgeTopology& topo = doc.edgeSelection.sync(doc.mesh);
                     const double edge = argNumber(a, "edge", -1);
                     if (!(edge >= 0 && edge < double(topo.edgeCount()))) return {false, "No such edge"};
                     const std::vector<uint32_t> strip = edgeLoopStrip(doc.mesh, topo, uint32_t(edge), show, mirrors);
                     if (strip.empty())
                         return {false, show ? "Point at an edge of the hidden part's border to show the loop beyond it"
                                             : "No loop of quads through that edge (there are triangles here)"};
                     std::vector<uint8_t> hidden(doc.mesh.triangleCount(), 0);
                     for (uint32_t t = 0; t < hidden.size(); ++t) hidden[t] = doc.mesh.triangleHidden(t);
                     for (uint32_t t : strip) hidden[t] = show ? 0 : 1;
                     if (std::all_of(hidden.begin(), hidden.end(), [](uint8_t h) { return h != 0; }))
                         return {false, "That would hide everything"};
                     if (commitHidden(doc, hidden, show ? "Show Edge Loop" : "Hide Edge Loop") == 0)
                         return {false, "That loop is already hidden"};
                     return {true, visibleSummary(doc.mesh)};
                 }});
    }

    reg.add({"delete_hidden", "Permanently delete the hidden part of the mesh (undoable).", {},
             [](Document& doc, const Args&) -> CommandResult {
                 Mesh m = deleteHiddenTriangles(doc.mesh);
                 if (m.triangleCount() == 0) return {false, "Everything is hidden"};
                 const size_t removed = doc.mesh.triangleCount() - m.triangleCount();
                 if (removed == 0) return {false, "Nothing is hidden"};
                 doc.replaceMeshUndoable(std::move(m), "Remove Hidden");
                 return {true, "Deleted " + std::to_string(removed) + " triangles, " +
                                   std::to_string(doc.mesh.triangleCount()) + " left"};
             }});

    reg.add({"delete_masked",
             "Permanently delete the masked part of the mesh (undoable): triangles whose corners' average mask is "
             "above 0.5.",
             {},
             [](Document& doc, const Args&) -> CommandResult {
                 size_t masked = 0;
                 std::vector<uint8_t> keep = trianglesIn(doc.mesh, TriangleSet::Unmasked);
                 for (uint8_t k : keep) masked += !k;
                 if (masked == 0) return {false, "Nothing is masked"};
                 if (masked == doc.mesh.triangleCount()) return {false, "Everything is masked"};
                 doc.replaceMeshUndoable(extractTriangles(doc.mesh, keep), "Delete Masked");
                 return {true, "Deleted " + std::to_string(masked) + " triangles, " +
                                   std::to_string(doc.mesh.triangleCount()) + " left"};
             }});

    // Trim unmasked (a member): the other way round, in one step with nothing to set. The masked part stays (a quad goes in or
    // out whole, as for a face group), the visible unmasked rest goes, the hidden part is not touched, and the mask clears so
    // what is left can be sculpted at once.
    reg.add({"trim_unmasked",
             "Trim away everything that is not masked and keep the masked part (undoable). A triangle is masked when its corners' "
             "average mask is above 0.5; hidden triangles stay; the mask is cleared on what is left.",
             {},
             [](Document& doc, const Args&) -> CommandResult {
                 const std::vector<uint32_t> taken = trianglesFromMask(doc.mesh);
                 if (taken.empty()) {
                    if (maskedOnHidden(doc.mesh)) return {false, "The masked part is hidden: show it first"};
                    return {false, doc.mesh.hasMask() ? "The mask is too light to trim by (under 50%): Sharpen Mask, or paint it again"
                                                      : "Nothing is masked: mask the part to keep, then Trim unmasked"};
                }
                 std::vector<uint8_t> keep(doc.mesh.triangleCount(), 0);
                 for (uint32_t t : taken) keep[t] = 1;
                 size_t removed = 0;
                 for (uint32_t t = 0; t < doc.mesh.triangleCount(); ++t) {
                     if (doc.mesh.triangleHidden(t)) keep[t] = 1;
                     removed += !keep[t];
                 }
                 if (removed == 0) return {false, "Everything visible is masked: nothing to trim"};
                 Mesh out = extractTriangles(doc.mesh, keep);
                 out.mask.clear();
                 doc.replaceMeshUndoable(std::move(out), "Trim Unmasked");
                 // (Short: the title bar has room for about 58 letters, and how many are left stands right beside it.)
                 return {true, "Trimmed " + std::to_string(removed) + " triangles. Ctrl+Z undoes it"};
             }});
}

} // namespace sf
