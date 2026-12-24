// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ExtractMirror.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/MeshCheck.h"
#include "core/PaintLayer.h"
#include "core/Parallel.h"
#include "core/SurfaceQuery.h"
#include "core/Uv.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <unordered_map>

namespace sf {

namespace {

constexpr uint32_t kNone = ~0u;

float largestSide(const Mesh& mesh) {
    const AABB b = mesh.bounds();
    if (!b.valid()) return 1.0f;
    const glm::vec3 e = b.extent();
    const float s = std::max({e.x, e.y, e.z});
    return s > 0.0f ? s : 1.0f;
}

} // namespace

std::vector<std::pair<uint32_t, uint32_t>> boundaryEdges(const std::vector<glm::uvec3>& tris) {
    std::vector<std::pair<uint64_t, uint32_t>> edges; // undirected key, directed edge index (3 * t + k)
    edges.reserve(tris.size() * 3);
    for (uint32_t t = 0; t < tris.size(); ++t)
        for (uint32_t k = 0; k < 3; ++k) {
            const uint32_t a = tris[t][k], b = tris[t][(k + 1) % 3];
            edges.push_back({(uint64_t(std::min(a, b)) << 32) | std::max(a, b), 3 * t + k});
        }
    std::sort(edges.begin(), edges.end());
    std::vector<std::pair<uint32_t, uint32_t>> out;
    for (size_t i = 0; i < edges.size();) {
        size_t j = i + 1;
        while (j < edges.size() && edges[j].first == edges[i].first) ++j;
        if (j - i == 1) {
            const uint32_t t = edges[i].second / 3, k = edges[i].second % 3;
            out.push_back({tris[t][k], tris[t][(k + 1) % 3]});
        }
        i = j;
    }
    return out;
}

namespace {

// Edge Smooth: the staircase the mask's triangles leave along the patch's edge, smoothed (Taubin along the edge loops, so
// they don't shrink). The edge vertices alone moving would fold the triangles beside them over (a tip of one triangle
// flips; the shell's offset then runs along flipped normals and stands up as spikes and ridges along the rim), so no
// vertex moves farther than a few edges or closes more than a quarter of a triangle's height in a step, the rows of
// vertices inside the edge follow, and a vertex whose triangles still turn over goes back toward where it was.
void smoothPatchEdge(std::vector<glm::vec3>& p, const std::vector<glm::uvec3>& tris,
                     const std::vector<std::pair<uint32_t, uint32_t>>& boundary, int smooth) {
    const uint32_t np = uint32_t(p.size());
    const std::vector<glm::vec3> orig = p;
    auto faceNormal = [&](const std::vector<glm::vec3>& q, const glm::uvec3& c) {
        return glm::cross(q[c.y] - q[c.x], q[c.z] - q[c.x]); // twice the area, along the normal
    };
    std::vector<glm::vec3> faceN(tris.size());
    std::vector<float> edgeSum(np, 0.0f);
    std::vector<uint32_t> edgeCount(np, 0);
    std::vector<std::vector<uint32_t>> ring(np);
    std::vector<std::vector<uint32_t>> around(np); // the triangles at each vertex
    for (size_t t = 0; t < tris.size(); ++t) {
        const glm::uvec3 c = tris[t];
        const glm::vec3 n = faceNormal(orig, c);
        faceN[t] = glm::length(n) > 0.0f ? glm::normalize(n) : n;
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = c[k], b = c[(k + 1) % 3];
            around[a].push_back(uint32_t(t));
            const float l = glm::distance(orig[a], orig[b]);
            edgeSum[a] += l, edgeSum[b] += l;
            ++edgeCount[a], ++edgeCount[b];
            ring[a].push_back(b);
            ring[b].push_back(a);
        }
    }
    for (uint32_t v = 0; v < np; ++v) {
        std::sort(ring[v].begin(), ring[v].end());
        ring[v].erase(std::unique(ring[v].begin(), ring[v].end()), ring[v].end());
    }

    std::vector<std::array<uint32_t, 2>> nb(np, {kNone, kNone});
    std::vector<uint8_t> count(np, 0);
    for (const auto& [a, b] : boundary)
        for (const auto& [v, w] : {std::pair{a, b}, std::pair{b, a}}) {
            if (count[v] < 2) nb[v][count[v]] = w;
            count[v] = uint8_t(std::min(3, count[v] + 1));
        }
    std::vector<uint32_t> chain; // vertices on one simple boundary loop (pinch points stay put)
    for (uint32_t v = 0; v < np; ++v)
        if (count[v] == 2) chain.push_back(v);
    // How far a vertex may go: the staircase's steps are an edge or so; more would only collapse small islands.
    const float reach = 1.0f + 0.1f * float(std::min(smooth, 50));
    auto limit = [&](uint32_t v) { return reach * edgeSum[v] / float(std::max(1u, edgeCount[v])); };
    // A vertex may close at most a quarter of its height over the edge opposite it in each of its triangles in one step
    // (the other two corners move too), so no triangle can turn over: a one-triangle tip flattens, it doesn't flip.
    auto safeScale = [&](uint32_t v, glm::vec3 step) {
        float scale = 1.0f;
        for (uint32_t t : around[v]) {
            const glm::uvec3 c = tris[t];
            const int k = c.x == v ? 0 : c.y == v ? 1 : 2;
            const glm::vec3 a = p[c[(k + 1) % 3]], b = p[c[(k + 2) % 3]], ab = b - a;
            const float len2 = glm::dot(ab, ab);
            if (len2 <= 0.0f) continue;
            const glm::vec3 up = (p[v] - a) - ab * (glm::dot(p[v] - a, ab) / len2); // from the edge to the vertex
            const float h = glm::length(up);
            const float toward = h > 0.0f ? -glm::dot(step, up) / h : 0.0f;
            if (toward > 0.25f * h) scale = std::min(scale, 0.25f * h / toward);
        }
        return scale;
    };
    std::vector<glm::vec3> moved(chain.size());
    std::vector<float> scale(chain.size(), 1.0f); // the shrinking step's, kept for the growing one that undoes its shrink
    for (int it = 0; it < 4 * std::min(smooth, 50); ++it) // 4 passes a step: the steps span a few edges
        for (float f : {0.5f, -0.53f}) {
            for (size_t i = 0; i < chain.size(); ++i) {
                const uint32_t v = chain[i];
                const glm::vec3 mid = (p[nb[v][0]] + p[nb[v][1]]) * 0.5f;
                glm::vec3 step = f * (mid - p[v]);
                if (f > 0.0f) scale[i] = safeScale(v, step);
                step *= scale[i];
                const glm::vec3 d = p[v] + step - orig[v];
                const float l = glm::length(d), m = limit(v);
                moved[i] = orig[v] + (l > m ? d * (m / l) : d);
            }
            for (size_t i = 0; i < chain.size(); ++i) p[chain[i]] = moved[i];
        }

    // The rows of vertices inside the edge follow (the edge stays put): a few rounds of tangential smoothing, four rows deep.
    std::vector<uint8_t> row(np, 0); // 0 = beyond the rows, 1..4 = how many steps from the edge, 255 = the edge
    std::vector<uint32_t> front;
    for (uint32_t v = 0; v < np; ++v)
        if (count[v] > 0) row[v] = 255, front.push_back(v);
    for (int r = 1; r <= 4; ++r) {
        std::vector<uint32_t> next;
        for (uint32_t v : front)
            for (uint32_t w : ring[v])
                if (row[w] == 0) row[w] = uint8_t(r), next.push_back(w);
        front = std::move(next);
    }
    std::vector<uint32_t> inside;
    for (uint32_t v = 0; v < np; ++v)
        if (row[v] > 0 && row[v] < 255) inside.push_back(v);
    std::vector<glm::vec3> follow(inside.size());
    auto relaxRows = [&] {
        for (uint32_t v : inside) p[v] = orig[v];
        for (int it = 0; it < 8; ++it) {
            for (size_t i = 0; i < inside.size(); ++i) {
                const uint32_t v = inside[i];
                glm::vec3 mean(0.0f);
                for (uint32_t w : ring[v]) mean += p[w];
                mean /= float(ring[v].size());
                follow[i] = p[v] + (mean - p[v]) * 0.5f;
            }
            for (size_t i = 0; i < inside.size(); ++i) p[inside[i]] = follow[i];
        }
    };

    relaxRows();
    // Backstop: what still turned over (a triangle facing away from where it faced) sends its corners back half of the way.
    for (int pass = 0; pass < 12; ++pass) {
        bool any = false;
        for (size_t t = 0; t < tris.size(); ++t) {
            const glm::vec3 n = faceNormal(p, tris[t]);
            const float l = glm::length(n);
            if (l > 0.0f && glm::dot(n / l, faceN[t]) >= 0.5f) continue;
            any = true;
            for (int k = 0; k < 3; ++k) p[tris[t][k]] = glm::mix(orig[tris[t][k]], p[tris[t][k]], pass < 11 ? 0.5f : 0.0f);
        }
        if (!any) break;
    }
}

int axisIndex(char c) { return c == 'x' ? 0 : c == 'y' ? 1 : c == 'z' ? 2 : -1; }
const char* axisName(int axis) { return axis == 0 ? "X" : axis == 1 ? "Y" : "Z"; }

// "x", "xz", "X, Y": the axes named, in order. False on anything else.
bool parseAxes(const std::string& text, std::vector<int>& axes) {
    for (char c : text) {
        const char l = char(std::tolower(static_cast<unsigned char>(c)));
        if (l == ',' || l == ' ') continue;
        const int a = axisIndex(l);
        if (a < 0) return false;
        if (std::find(axes.begin(), axes.end(), a) == axes.end()) axes.push_back(a);
    }
    return !axes.empty();
}

} // namespace

Mesh extractShell(const Mesh& mesh, const ExtractOptions& o, std::string& error) {
    const size_t nv = mesh.vertexCount(), nt = mesh.triangleCount();
    if (!mesh.forgespheres.empty()) {
        error = "Extract works on meshes; make the Forge Spheres a mesh first";
        return {};
    }
    if (!mesh.tube.empty()) {
        error = "Extract works on meshes; bake the Tube first";
        return {};
    }
    // The patch: the visible triangles whose corners are masked (on average), with their own vertices.
    std::vector<uint32_t> remap(nv, kNone), kept, patchOf(mesh.hasQuads() ? nt : 0, kNone);
    std::vector<glm::uvec3> tris;
    if (mesh.hasMask())
        for (uint32_t t = 0; t < nt; ++t) {
            const glm::uvec3 c = mesh.triangles[t];
            if (mesh.triangleHidden(t) || (mesh.mask[c.x] + mesh.mask[c.y] + mesh.mask[c.z]) < 3.0f * o.threshold) continue;
            glm::uvec3 nt3;
            for (int k = 0; k < 3; ++k) {
                uint32_t& r = remap[c[k]];
                if (r == kNone) {
                    r = uint32_t(kept.size());
                    kept.push_back(c[k]);
                }
                nt3[k] = r;
            }
            if (!patchOf.empty()) patchOf[t] = uint32_t(tris.size());
            tris.push_back(nt3);
        }
    if (tris.empty()) {
        error = "Nothing to extract: mask the part first (Ctrl+drag on the surface)";
        return {};
    }
    const uint32_t np = uint32_t(kept.size());
    std::vector<glm::vec3> p(np);
    for (uint32_t i = 0; i < np; ++i) p[i] = mesh.positions[kept[i]];

    // A source with triangles wound against their neighbours (a file opened before import turned them, Find problems >
    // Flipped triangles) would give a shell with the same pits: the patch is wound one way first (its triangles
    // keep their order, so quad pairs and groups still match). A consistent patch is left as it is.
    {
        Mesh probe;
        probe.positions = p;
        probe.triangles = tris;
        probe.rebuildTopology();
        if (orientWinding(probe)) tris = std::move(probe.triangles);
    }

    // Edge Smooth: Taubin smoothing along the patch's edge, which follows the triangles' staircase, so it doesn't shrink.
    const auto boundary = boundaryEdges(tris);
    if (o.smooth > 0 && !boundary.empty()) smoothPatchEdge(p, tris, boundary, o.smooth);

    Mesh patch;
    patch.positions = p;
    patch.triangles = tris;
    patch.rebuildTopology();
    patch.recomputeAllNormals();

    const float t = o.thickness * largestSide(mesh);
    const float outer = o.doubleSided ? std::abs(t) : std::max(t, 0.0f);
    const float inner = o.doubleSided ? -std::abs(t) : std::min(t, 0.0f);
    const bool single = outer == inner;
    const uint32_t layers = single ? 1 : 2;
    const uint32_t ntp = uint32_t(tris.size());

    Mesh out;
    out.positions.reserve(size_t(np) * layers);
    // Along the patch's edge the offset runs along the source's normals: the patch's own are one-sided there, lean over
    // the staircase, and the rim would follow them (the source's triangles all round the vertex, at the original place).
    std::vector<glm::vec3> offsetDir = patch.normals;
    for (const auto& [a, b] : boundary)
        for (uint32_t v : {a, b}) {
            glm::vec3 sum(0.0f);
            for (uint32_t t : mesh.vertexTriangles(kept[v])) {
                const glm::uvec3 c = mesh.triangles[t];
                glm::vec3 n = glm::cross(mesh.positions[c.y] - mesh.positions[c.x], mesh.positions[c.z] - mesh.positions[c.x]);
                if (glm::dot(n, patch.normals[v]) < 0.0f) n = -n; // a flipped source triangle still leans the way the patch faces
                sum += n;
            }
            if (glm::length(sum) > 0.0f) offsetDir[v] = glm::normalize(sum);
        }
    for (uint32_t i = 0; i < np; ++i) out.positions.push_back(p[i] + offsetDir[i] * outer);
    if (!single)
        for (uint32_t i = 0; i < np; ++i) out.positions.push_back(p[i] + offsetDir[i] * inner);
    if (mesh.hasColors()) {
        out.colors.reserve(out.positions.size());
        for (uint32_t l = 0; l < layers; ++l)
            for (uint32_t v : kept) out.colors.push_back(mesh.colors[v]);
    }
    out.triangles = tris;
    out.facegroups.assign(tris.size(), 1u);
    if (!single) {
        // The inner surface faces the other way; the rim joins the two along the patch's edge, one quad per edge.
        for (const glm::uvec3& c : tris) out.triangles.push_back(glm::uvec3(c.x + np, c.z + np, c.y + np));
        out.facegroups.resize(out.triangles.size(), 2u);
        // Corners: where the edge turns sharply (over 50 degrees) the rim keeps triangles; Border: all along it.
        std::vector<uint8_t> corner(o.triangleCorners && !o.triangleBorder ? np : 0, 0);
        if (!corner.empty()) {
            std::vector<uint32_t> next(np, kNone), prev(np, kNone);
            std::vector<uint8_t> uses(np, 0);
            for (const auto& [u, v] : boundary) {
                next[u] = v;
                prev[v] = u;
                ++uses[u];
            }
            const float cosLimit = std::cos(glm::radians(50.0f));
            for (uint32_t v = 0; v < np; ++v) {
                if (next[v] == kNone || prev[v] == kNone) continue;
                const glm::vec3 a = p[v] - p[prev[v]], b = p[next[v]] - p[v];
                const float la = glm::length(a), lb = glm::length(b);
                corner[v] = uses[v] > 1 || (la > 0.0f && lb > 0.0f && glm::dot(a, b) < cosLimit * la * lb);
            }
        }
        for (const auto& [u, v] : boundary) {
            const uint32_t first = uint32_t(out.triangles.size());
            out.triangles.push_back(glm::uvec3(v, u, u + np));
            out.triangles.push_back(glm::uvec3(v, u + np, v + np));
            out.facegroups.push_back(3u);
            out.facegroups.push_back(3u);
            if (!o.triangleBorder && (corner.empty() || (!corner[u] && !corner[v]))) out.pairQuad(first, first + 1);
        }
    }
    // Quads of the source stay quads on both surfaces.
    for (uint32_t t0 = 0; t0 < patchOf.size(); ++t0) {
        const uint32_t u0 = mesh.quadPartnerAt(t0);
        if (patchOf[t0] == kNone || u0 == Mesh::kNoQuad || u0 < t0 || patchOf[u0] == kNone) continue;
        for (uint32_t l = 0; l < layers; ++l) out.pairQuad(patchOf[t0] + l * ntp, patchOf[u0] + l * ntp);
    }
    if (out.hasQuads()) out.quadPartners.resize(out.triangles.size(), Mesh::kNoQuad);
    out.rebuildTopology();
    out.recomputeAllNormals();
    return out;
}

Mesh mirrorAndWeld(const Mesh& mesh, int axis, bool keepPositive, std::string& error) {
    const size_t nv = mesh.vertexCount(), nt = mesh.triangleCount();
    const float sign = keepPositive ? 1.0f : -1.0f;
    const float size = largestSide(mesh);
    // Signed distance to the plane on the kept side. Vertices on it (within a hair), and open edges' vertices
    // close to it (a half model whose seam isn't quite at 0), are welded onto it.
    std::vector<float> d(nv);
    for (size_t v = 0; v < nv; ++v) {
        d[v] = sign * mesh.positions[v][axis];
        if (std::abs(d[v]) < 1e-5f * size) d[v] = 0.0f;
    }
    // (Only vertices near the plane are checked for an open edge, through the mesh's adjacency.)
    for (uint32_t v = 0; v < nv; ++v) {
        if (d[v] == 0.0f || std::abs(d[v]) >= 1e-3f * size) continue;
        const IndexRing around = mesh.vertexTriangles(v);
        for (uint32_t w : mesh.neighbors(v)) {
            int shared = 0;
            for (uint32_t t : around) {
                const glm::uvec3 c = mesh.triangles[t];
                shared += c.x == w || c.y == w || c.z == w;
            }
            if (shared == 1) {
                d[v] = 0.0f;
                break;
            }
        }
    }

    // The kept half: whole triangles on the kept side, and those crossing the plane cut on it.
    struct Blend {
        uint32_t a, b;
        float t;
    };
    std::vector<Blend> verts;
    std::vector<uint32_t> newOf(nv, kNone);
    std::unordered_map<uint64_t, uint32_t> cuts;
    auto keepVertex = [&](uint32_t v) {
        if (newOf[v] == kNone) {
            newOf[v] = uint32_t(verts.size());
            verts.push_back({v, v, 0.0f});
        }
        return newOf[v];
    };
    auto cutVertex = [&](uint32_t a, uint32_t b) {
        const uint64_t key = (uint64_t(std::min(a, b)) << 32) | std::max(a, b);
        auto [it, added] = cuts.emplace(key, uint32_t(verts.size()));
        if (added) verts.push_back({a, b, d[a] / (d[a] - d[b])});
        return it->second;
    };
    struct Tri {
        glm::uvec3 v;
        uint32_t source;
        std::array<glm::vec2, 3> uv;
        std::array<uint8_t, 3> flags{};  // Mesh::uvFlags per corner (seam on the edge to the next corner, pin)
        std::array<float, 3> crease{};   // Mesh::creases per corner
    };
    std::vector<Tri> half;
    std::vector<uint32_t> intact(mesh.hasQuads() ? nt : 0, kNone); // source triangle -> its uncut copy in `half`
    const bool uvs = mesh.hasUvs(), hasFlags = mesh.hasUvFlags(), hasCreases = mesh.hasCreases();
    for (uint32_t t = 0; t < nt; ++t) {
        const glm::uvec3 c = mesh.triangles[t];
        const float d0 = d[c.x], d1 = d[c.y], d2 = d[c.z];
        std::array<glm::vec2, 3> uv{};
        if (uvs) uv = {mesh.uvs[3 * t], mesh.uvs[3 * t + 1], mesh.uvs[3 * t + 2]};
        std::array<uint8_t, 3> fl{};
        std::array<float, 3> cr{};
        for (size_t k = 0; k < 3; ++k) {
            if (hasFlags) fl[k] = mesh.uvFlags[3 * t + k];
            if (hasCreases) cr[k] = mesh.creases[3 * t + k];
        }
        if (d0 >= 0.0f && d1 >= 0.0f && d2 >= 0.0f) {
            if (d0 == 0.0f && d1 == 0.0f && d2 == 0.0f) continue; // in the plane: the mirror would double it
            if (!intact.empty()) intact[t] = uint32_t(half.size());
            half.push_back({glm::uvec3(keepVertex(c.x), keepVertex(c.y), keepVertex(c.z)), t, uv, fl, cr});
            continue;
        }
        if (d0 <= 0.0f && d1 <= 0.0f && d2 <= 0.0f) continue;
        // Clip to the kept side (a triangle or a quad), then fan it into triangles.
        std::array<uint32_t, 4> poly;
        std::array<glm::vec2, 4> polyUv;
        // Per polygon vertex: its pin and the seam/crease of the edge to the next one. A piece of a source edge keeps
        // that edge's seam and crease; the cut along the plane is no source edge and has none.
        std::array<uint8_t, 4> polyPin{}, polySeam{};
        std::array<float, 4> polyCrease{};
        int n = 0;
        for (int i = 0; i < 3; ++i) {
            const int j = (i + 1) % 3;
            const float di = d[c[i]], dj = d[c[j]];
            const bool cuts = (di > 0.0f && dj < 0.0f) || (di < 0.0f && dj > 0.0f);
            if (di >= 0.0f) {
                const bool alongEdge = dj >= 0.0f || cuts; // else the next vertex lies on the plane cut
                poly[n] = keepVertex(c[i]);
                polyPin[n] = fl[i] & kUvPin;
                polySeam[n] = alongEdge ? fl[i] & kUvSeam : 0;
                polyCrease[n] = alongEdge ? cr[i] : 0.0f;
                polyUv[n++] = uv[i];
            }
            if (cuts) {
                const float f = di / (di - dj);
                poly[n] = cutVertex(c[i], c[j]);
                polySeam[n] = di < 0.0f ? fl[i] & kUvSeam : 0; // leaving the plane: the rest of edge i
                polyCrease[n] = di < 0.0f ? cr[i] : 0.0f;
                polyUv[n++] = glm::mix(uv[i], uv[j], f);
            }
        }
        for (int k = 1; k + 1 < n; ++k) {
            // Fan edges: p0->pk is the polygon's own first edge only for k == 1, pk+1->p0 its last one at the end.
            const int e[3] = {k == 1 ? 0 : -1, k, k + 1 == n - 1 ? n - 1 : -1};
            const int pin[3] = {0, k, k + 1};
            Tri tri{glm::uvec3(poly[0], poly[k], poly[k + 1]), t, {polyUv[0], polyUv[k], polyUv[k + 1]}};
            for (int m = 0; m < 3; ++m) {
                tri.flags[size_t(m)] = uint8_t(polyPin[pin[m]] | (e[m] >= 0 ? polySeam[e[m]] : 0));
                tri.crease[size_t(m)] = e[m] >= 0 ? polyCrease[e[m]] : 0.0f;
            }
            half.push_back(tri);
        }
    }
    if (half.empty()) {
        error = std::string("Nothing on the ") + (keepPositive ? "+" : "-") + axisName(axis) + " side to mirror";
        return {};
    }

    // Vertices on the plane are shared by both halves (the weld); the others get a mirrored twin.
    const uint32_t nh = uint32_t(verts.size());
    std::vector<uint8_t> onPlane(nh);
    std::vector<uint32_t> twin(nh);
    std::vector<uint32_t> sourceOf; // twin index - nh -> half vertex
    for (uint32_t k = 0; k < nh; ++k) {
        onPlane[k] = verts[k].a != verts[k].b || d[verts[k].a] == 0.0f;
        if (onPlane[k]) {
            twin[k] = k;
        } else {
            twin[k] = nh + uint32_t(sourceOf.size());
            sourceOf.push_back(k);
        }
    }
    const size_t total = nh + sourceOf.size();
    auto lerp3 = [&](const std::vector<glm::vec3>& src, const Blend& b) { return glm::mix(src[b.a], src[b.b], b.t); };
    auto flip = [&](glm::vec3 v) {
        v[axis] = -v[axis];
        return v;
    };
    // A vec3 per vertex: positions, the layer base and offsets. On the plane the axis component is exactly 0.
    auto vectorAttribute = [&](const std::vector<glm::vec3>& src, std::vector<glm::vec3>& dst) {
        dst.resize(total);
        for (uint32_t k = 0; k < nh; ++k) {
            dst[k] = lerp3(src, verts[k]);
            if (onPlane[k]) dst[k][axis] = 0.0f;
        }
        for (size_t i = 0; i < sourceOf.size(); ++i) dst[nh + i] = flip(dst[sourceOf[i]]);
    };
    // Anything else per vertex is interpolated and copied to the twin.
    auto scalarAttribute = [&](const auto& src, auto& dst) {
        dst.resize(total);
        for (uint32_t k = 0; k < nh; ++k) dst[k] = src[verts[k].a] + (src[verts[k].b] - src[verts[k].a]) * verts[k].t;
        for (size_t i = 0; i < sourceOf.size(); ++i) dst[nh + i] = dst[sourceOf[i]];
    };

    Mesh out;
    vectorAttribute(mesh.positions, out.positions);
    if (!mesh.layers.empty()) {
        vectorAttribute(mesh.base, out.base);
        for (const SculptLayer& l : mesh.layers) {
            out.layers.push_back({l.name, {}, l.weight});
            vectorAttribute(l.delta, out.layers.back().delta);
        }
    }
    if (mesh.hasMask()) scalarAttribute(mesh.mask, out.mask);
    if (mesh.hasColors()) scalarAttribute(mesh.colors, out.colors);
    if (!mesh.paintLayers.empty() && mesh.paintBase.size() == nv) {
        scalarAttribute(mesh.paintBase, out.paintBase);
        for (const PaintLayer& l : mesh.paintLayers) {
            PaintLayer nl = l;
            scalarAttribute(l.color, nl.color);
            scalarAttribute(l.alpha, nl.alpha);
            out.paintLayers.push_back(std::move(nl));
        }
        out.activePaintLayer = mesh.activePaintLayer;
    }
    if (uvs) { // the texture fits both halves (the mirrored one reuses the UVs)
        out.texture = mesh.texture;
        out.paintToTexture = mesh.paintToTexture;
    }

    std::vector<uint32_t> mirrored(half.size(), kNone);
    auto addTriangle = [&](const glm::uvec3& v, uint32_t source, const std::array<glm::vec2, 3>& uv,
                           const std::array<uint8_t, 3>& flags, const std::array<float, 3>& crease) {
        out.triangles.push_back(v);
        if (mesh.hasFaceGroups()) out.facegroups.push_back(mesh.facegroups[source]);
        if (mesh.hasHidden()) out.hidden.push_back(mesh.hidden[source]);
        if (uvs) out.uvs.insert(out.uvs.end(), uv.begin(), uv.end());
        if (hasFlags) out.uvFlags.insert(out.uvFlags.end(), flags.begin(), flags.end());
        if (hasCreases) out.creases.insert(out.creases.end(), crease.begin(), crease.end());
    };
    for (const Tri& t : half) addTriangle(t.v, t.source, t.uv, t.flags, t.crease);
    for (size_t i = 0; i < half.size(); ++i) {
        const Tri& t = half[i];
        if (onPlane[t.v.x] && onPlane[t.v.y] && onPlane[t.v.z]) continue;
        mirrored[i] = uint32_t(out.triangles.size());
        // Corners (x, z, y): the edge z->x of the source is now x->z, so edge values reverse; pins follow their corner.
        const auto& f = t.flags;
        const auto& c = t.crease;
        addTriangle(glm::uvec3(twin[t.v.x], twin[t.v.z], twin[t.v.y]), t.source, {t.uv[0], t.uv[2], t.uv[1]},
                    {uint8_t((f[0] & kUvPin) | (f[2] & kUvSeam)), uint8_t((f[2] & kUvPin) | (f[1] & kUvSeam)),
                     uint8_t((f[1] & kUvPin) | (f[0] & kUvSeam))},
                    {c[2], c[1], c[0]});
    }
    for (uint32_t t = 0; t < intact.size(); ++t) {
        const uint32_t u = mesh.quadPartners[t];
        if (intact[t] == kNone || u >= nt || u < t || intact[u] == kNone) continue;
        out.pairQuad(intact[t], intact[u]);
        if (mirrored[intact[t]] != kNone && mirrored[intact[u]] != kNone)
            out.pairQuad(mirrored[intact[t]], mirrored[intact[u]]);
    }
    if (out.hasQuads()) out.quadPartners.resize(out.triangles.size(), Mesh::kNoQuad);
    out.rebuildTopology();
    if (hasFlags || hasCreases) { // a marked edge is marked on both sides (welded plane edges had one side kept)
        const std::vector<uint32_t> twins = cornerTwins(out);
        for (uint32_t c = 0; c < twins.size(); ++c) {
            const uint32_t o = twins[c];
            if (o == kNoCorner || o < c) continue;
            if (hasFlags) out.uvFlags[c] |= out.uvFlags[o] & kUvSeam, out.uvFlags[o] |= out.uvFlags[c] & kUvSeam;
            if (hasCreases) out.creases[c] = out.creases[o] = std::max(out.creases[c], out.creases[o]);
        }
    }
    if (!out.layers.empty()) out.evaluateAll();
    if (!out.paintLayers.empty()) compositePaintAll(out);
    out.recomputeAllNormals();
    return out;
}

Mesh averageAcrossPlane(const Mesh& mesh, int axis) {
    Mesh out = mesh;
    const size_t nv = mesh.vertexCount();
    if (nv == 0 || mesh.triangleCount() == 0) return out;
    const float size = largestSide(mesh);
    const float eps = 1e-5f * size;
    // One surface per side: the triangles whose centre lies on it, reflected onto the other side, so a vertex finds the
    // spot of the opposite side that mirrors it (the two sides need not share any vertices or topology).
    auto reflected = [&](bool positiveSide) {
        std::vector<glm::vec3> pos = mesh.positions;
        for (auto& p : pos) p[axis] = -p[axis];
        std::vector<glm::uvec3> tris;
        for (const glm::uvec3& c : mesh.triangles) {
            const float centre = (mesh.positions[c.x][axis] + mesh.positions[c.y][axis] + mesh.positions[c.z][axis]) / 3.0f;
            if (positiveSide ? centre >= 0.0f : centre <= 0.0f) tris.push_back(c);
        }
        TriangleBVH bvh;
        if (!tris.empty()) bvh.build(std::move(pos), std::move(tris));
        return bvh;
    };
    const TriangleBVH fromPositive = reflected(true), fromNegative = reflected(false);
    std::vector<glm::vec3> shift(nv, glm::vec3(0.0f));
    parallelFor(nv, [&](size_t b, size_t e) {
        for (size_t v = b; v < e; ++v) {
            const glm::vec3 p = mesh.positions[v];
            if (std::abs(p[axis]) < eps) continue; // on the plane: stays
            // A vertex on the + side looks for the - side (reflected: the + side's own look-alike).
            const TriangleBVH& other = p[axis] > 0.0f ? fromNegative : fromPositive;
            SurfaceHit hit;
            if (other.empty() || !other.closestPoint(p, size, hit)) continue;
            glm::vec3 q = 0.5f * (p + hit.position) - p;
            if (p[axis] * (p[axis] + q[axis]) <= 0.0f) q[axis] = -0.5f * p[axis]; // never across the plane
            shift[v] = q;
        }
    });
    for (size_t v = 0; v < nv; ++v) {
        out.positions[v] += shift[v];
        if (!out.layers.empty() && out.base.size() == nv) out.base[v] += shift[v]; // the layers sit on top of the base
    }
    out.recomputeAllNormals();
    return out;
}

Mesh mirrorFlip(const Mesh& mesh, int axis, float pivot) {
    Mesh out = mesh;
    out.multires.reset(); // the other levels aren't flipped
    for (auto& p : out.positions) p[axis] = 2.0f * pivot - p[axis];
    for (auto& p : out.base) p[axis] = 2.0f * pivot - p[axis];
    for (auto& l : out.layers)
        for (auto& v : l.delta) v[axis] = -v[axis];
    for (auto& z : out.forgespheres) z.center[axis] = 2.0f * pivot - z.center[axis];
    for (auto& p : out.tube.points) p.position[axis] = 2.0f * pivot - p.position[axis], p.hin[axis] = -p.hin[axis], p.hout[axis] = -p.hout[axis];
    for (auto& t : out.triangles) std::swap(t.y, t.z);
    for (size_t t = 0; t * 3 + 2 < out.uvs.size(); ++t) std::swap(out.uvs[3 * t + 1], out.uvs[3 * t + 2]);
    // Corners (a, b, c) become (a, c, b): the edge from a now ends at c (the old c->a edge), c->b is the old b->c edge
    // and b->a the old a->b one, so seams and creases (per edge) reverse while pins stay with their corner.
    if (out.uvFlags.size() == out.triangles.size() * 3)
        for (size_t t = 0; t < out.triangles.size(); ++t) {
            uint8_t* f = &out.uvFlags[3 * t];
            const uint8_t a = f[0], b = f[1], c = f[2];
            f[0] = uint8_t((a & kUvPin) | (c & kUvSeam));
            f[1] = uint8_t((c & kUvPin) | (b & kUvSeam));
            f[2] = uint8_t((b & kUvPin) | (a & kUvSeam));
        }
    if (out.creases.size() == out.triangles.size() * 3)
        for (size_t t = 0; t < out.triangles.size(); ++t) std::swap(out.creases[3 * t], out.creases[3 * t + 2]);
    // The Part's frame flips with it: the axes become S F S (still a proper rotation, det +1), its origin is reflected, its scale stays.
    if (out.frame.axes != glm::mat3(1.0f)) {
        glm::mat3 flip(1.0f);
        flip[axis][axis] = -1.0f;
        out.frame.axes = flip * out.frame.axes * flip;
    }
    out.frame.origin[axis] = 2.0f * pivot - out.frame.origin[axis];
    for (int c = 0; c < 3; ++c) out.frame.linear[c][axis] = -out.frame.linear[c][axis];
    out.rebuildTopology();
    out.recomputeAllNormals();
    return out;
}

bool mirrorSuggestsVisibleParts(const Document& doc) {
    const int a = doc.activePart;
    if (doc.linkCount(a) > 1) return true;
    const Part& active = doc.parts[size_t(a)];
    const AABB box = doc.partBounds(a);
    for (int i = 0; i < doc.partCount(); ++i) {
        if (doc.checkedOut(i) || !doc.parts[size_t(i)].visible || doc.partMesh(i).vertexCount() == 0) continue;
        if (active.folder && doc.parts[size_t(i)].folder == active.folder) return true;
        const glm::vec3 c = doc.partBounds(i).center();
        if (box.valid() && glm::all(glm::greaterThanEqual(c, box.min)) && glm::all(glm::lessThanEqual(c, box.max))) return true;
    }
    return false;
}

namespace {

using T = ParamSpec::Type;

// Undoable mesh replacement for Part `i`, active (or linked to the active one) or not.
void replacePartMeshUndoable(Document& doc, int i, Mesh m, const std::string& label) {
    if (doc.checkedOut(i)) {
        doc.replaceMeshUndoable(std::move(m), label);
        return;
    }
    PartData& d = *doc.parts[size_t(i)].data;
    UndoRecord r;
    r.label = label;
    r.mesh = std::make_unique<Mesh>(std::move(d.mesh));
    d.mesh = std::move(m);
    d.mesh.topologyDirty = true;
    d.bvhDirty = true;
    d.undo.push(std::move(r));
    doc.modified = true;
}

// Mirror across several Parts (`visibleOnly`: the visible ones, else all): they flip about the same plane in the scene,
// through the origin or through the centre of their combined bounds. Linked copies share one mesh, so the copies of a
// mesh flip together when any is chosen; a mesh with a moved copy flips in its own space and each copy's transform takes
// the plane, so world = transform * mesh stays exact. Every step carries one batch id: the undo command takes them as one.
// `flipped` = how many Parts moved (false: none to mirror).
bool mirrorSeveralParts(Document& doc, bool visibleOnly, const std::vector<int>& axes, bool center, int& flipped) {
    struct Group {
        std::vector<int> parts; // the Parts sharing one mesh
        bool chosen = false;
    };
    std::vector<Group> groups;
    AABB combined;
    for (int i = 0; i < doc.partCount(); ++i) {
        const Part& p = doc.parts[size_t(i)];
        auto g = std::find_if(groups.begin(), groups.end(), [&](const Group& o) { return doc.parts[size_t(o.parts[0])].data == p.data; });
        if (g == groups.end()) g = groups.insert(groups.end(), Group{});
        g->parts.push_back(i);
        if (doc.partMesh(i).vertexCount() == 0 || (visibleOnly && !p.visible)) continue;
        g->chosen = true;
        combined.expand(doc.partBounds(i));
    }
    if (!combined.valid()) return false;
    const glm::vec3 c = combined.center();
    flipped = 0;
    bool activeFlipped = false;
    UndoBatchScope batch;
    for (const Group& g : groups) {
        if (!g.chosen) continue;
        const bool moved = std::any_of(g.parts.begin(), g.parts.end(), [&](int i) { return doc.parts[size_t(i)].moved(); });
        Mesh m = doc.partMesh(g.parts[0]);
        std::vector<glm::mat4> placed;
        for (int i : g.parts) placed.push_back(doc.parts[size_t(i)].transform);
        for (int axis : axes) {
            const float plane = center ? c[axis] : 0.0f;
            m = mirrorFlip(m, axis, moved ? 0.0f : plane);
            if (!moved) continue;
            glm::mat4 scene(1.0f), own(1.0f); // the flip about the scene's plane, and about the mesh's own origin
            scene[axis][axis] = own[axis][axis] = -1.0f;
            scene[3][axis] = 2.0f * plane;
            for (glm::mat4& t : placed) t = scene * t * own;
        }
        replacePartMeshUndoable(doc, g.parts[0], std::move(m), "Mirror");
        if (moved)
            for (size_t k = 0; k < g.parts.size(); ++k) doc.setPartTransform(g.parts[k], placed[k], "Mirror");
        flipped += int(g.parts.size());
        if (std::find(g.parts.begin(), g.parts.end(), doc.activePart) != g.parts.end()) activeFlipped = true;
    }
    if (!activeFlipped) { // a hidden (or empty) active Part: it still gets a step in the batch, or its Undo would take its own last one
        UndoRecord mark;
        mark.label = "Mirror";
        mark.frame = std::make_unique<PartFrame>(doc.mesh.frame); // (undo and redo swap it with itself: nothing changes)
        doc.undo.push(std::move(mark));
    }
    return true;
}

std::string triangles(size_t n) { return std::to_string(n) + " triangles"; }

CommandResult acceptPreview(Document& doc) {
    if (!doc.extractPreviewCurrent()) {
        doc.dropExtractPreview();
        return {false, "Nothing to accept: press Extract first"};
    }
    const int i = doc.partIndex(doc.extractPreview.id);
    UndoRecord r;
    r.label = "Extract";
    r.part = std::make_shared<PartStep>();
    r.part->id = doc.extractPreview.id;
    r.part->at = i;
    doc.undo.push(std::move(r));
    doc.extractPreview = {};
    doc.modified = true;
    return {true, "Extracted " + doc.parts[size_t(i)].name + " (" + triangles(doc.partMesh(i).triangleCount()) + ")"};
}

CommandResult runExtract(Document& doc, const Args& a) {
    ExtractOptions o;
    o.thickness = std::clamp(float(argNumber(a, "thickness", o.thickness)), -1.0f, 1.0f);
    o.smooth = std::clamp(int(std::lround(argNumber(a, "smooth", o.smooth))), 0, 50);
    o.doubleSided = argBool(a, "double", false);
    o.triangleCorners = argBool(a, "triangle_corners", false);
    o.triangleBorder = argBool(a, "triangle_border", false);
    std::string error;
    Mesh shell = extractShell(doc.mesh, o, error);
    if (shell.triangleCount() == 0) {
        doc.dropExtractPreview();
        return {false, error};
    }
    const size_t tris = shell.triangleCount();
    doc.dropExtractPreview(true);
    if (doc.extractPreview.id) { // Extract again (other settings): the preview is replaced
        PartData& s = *doc.parts[size_t(doc.partIndex(doc.extractPreview.id))].data;
        s.mesh = std::move(shell);
        s.mesh.topologyDirty = true;
        s.bvh.build(s.mesh);
        s.bvhDirty = false;
    } else {
        const int i = doc.addPart(std::move(shell), "Extract", false, doc.activePart + 1);
        doc.parts[size_t(i)].transform = doc.activePartInfo().transform; // (made from the active mesh: where it is)
        doc.parts[size_t(i)].litsphere = doc.activePartInfo().litsphere; // (and in its own material, preview and kept)
        doc.parts[size_t(i)].setMaterialSet(doc.activePartInfo().materialSet());
        doc.extractPreview = {doc.parts[size_t(i)].id, doc.activePartInfo().id, doc.undo.revision()};
    }
    if (argBool(a, "accept", false)) return acceptPreview(doc);
    return {true, "Extract preview (" + triangles(tris) + "): Accept keeps it as a new Part"};
}

} // namespace

void registerExtractMirrorCommands(CommandRegistry& reg) {
    reg.add({"extract",
             "(Tool > Part): make a shell from the masked, visible part of the active Part and "
             "show it as a preview below it; extract_accept (or accept=true) keeps it as a new Part in one undo "
             "step. Running it again replaces the preview.",
             {{"thickness", T::Number,
               "Thickness: shell thickness as a fraction of the Part's largest side (default 0.015; negative grows "
               "inward; 0 = a single-sided surface).",
               false},
              {"smooth", T::Number, "Edge Smooth: smoothing passes along the extracted edge (0-50, default 5).", false},
              {"double", T::Bool, "Both Sides: grow the shell both inward and outward (default false).", false},
              {"triangle_corners", T::Bool, "Corners: triangles instead of quads in the rim's sharp corners (default false).", false},
              {"triangle_border", T::Bool, "Border: the whole rim is triangles instead of quads (default false).", false},
              {"accept", T::Bool, "Accept at once instead of leaving a preview (default false).", false}},
             runExtract});
    reg.add({"extract_accept", "Keep the Extract preview as a new Part (undo removes it again).", {},
             [](Document& doc, const Args&) { return acceptPreview(doc); }});
    reg.add({"extract_cancel", "Remove the Extract preview.", {},
             [](Document& doc, const Args&) -> CommandResult {
                 if (!doc.extractPreview.id) return {false, "There's no Extract preview"};
                 doc.dropExtractPreview();
                 return {true, "Extract cancelled"};
             }});

    reg.add({"mirror_and_weld",
             "(Tool > Geometry > Symmetry): keep the half of the active Part on the "
             "+ side of the plane through the origin, mirror it onto the other side and weld the seam into one "
             "watertight mesh. Face Groups, vertex paint, mask, UVs and sculpt layers are kept. One undo step.",
             {{"axis", T::String, "Axis whose plane to mirror across: x (default), y or z; several (xz) in turn.", false},
              {"side", T::String, "The side kept: positive (default) or negative.", false},
              {"sides", T::String,
               "The side kept per axis, one character each in the order of `axis`: + or - (\"+-\" with axis xz keeps +X and -Z), "
               "or = for both sides: the two sides are averaged first, then mirrored. Overrides `side`. The Last stroke and "
               "Both sides choices of the panel use it.",
               false},
              {"average", T::Bool, "Average both sides instead of keeping one (the same as `sides` made of =).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 std::vector<int> axes;
                 if (!parseAxes(argString(a, "axis", "x"), axes)) return {false, "Bad axis (expected x, y, z or e.g. xz)"};
                 const bool average = argBool(a, "average", false);
                 const std::string side = argString(a, "side", "positive");
                 const bool positive = side == "positive" || side == "+" || side == "pos";
                 if (!positive && side != "negative" && side != "-" && side != "neg")
                     return {false, "Bad side '" + side + "' (positive or negative)"};
                 const std::string sides = argString(a, "sides", "");
                 if (!sides.empty() && sides.size() != axes.size()) return {false, "sides needs one + or - for each axis"};
                 for (char c : sides)
                     if (c != '+' && c != '-' && c != '=') return {false, "Bad sides '" + sides + "' (only +, - and =)"};
                 if (!doc.mesh.forgespheres.empty()) return {false, "Make Symmetric works on meshes; make the Forge Spheres a mesh first"};
                 if (!doc.mesh.tube.empty()) return {false, "Make Symmetric works on meshes; bake the Tube first"};
                 if (doc.mesh.triangleCount() == 0) return {false, "The Part is empty"};
                 const size_t before = doc.mesh.triangleCount();
                 Mesh m = doc.mesh;
                 std::string names;
                 for (size_t k = 0; k < axes.size(); ++k) {
                     const bool both = average || (!sides.empty() && sides[k] == '=');
                     const bool keep = both || (sides.empty() ? positive : sides[k] == '+');
                     std::string error;
                     if (both) m = averageAcrossPlane(m, axes[k]);
                     m = mirrorAndWeld(m, axes[k], keep, error);
                     if (m.triangleCount() == 0) return {false, error};
                     names += axisName(axes[k]); // (the message keeps its words; the kept side is in the arguments)
                 }
                 const size_t after = m.triangleCount();
                 doc.replaceMeshUndoable(std::move(m), "Make Symmetric");
                 return {true, "Make Symmetric " + names + ": " + triangles(before) + " -> " + triangles(after)};
             }});

    reg.add({"mirror",
             "(Tool > Reshape): flip the active Part (or the visible or all Parts) across a plane, by default the one "
             "through the origin that symmetry and Make Symmetric use. One undo step.",
             {{"axis", T::String, "Axis to flip along: x (default), y or z; several (xz) in turn.", false},
              {"pivot", T::String,
               "origin (default) or center (flip in place about the Part's centre; with several Parts, about the "
               "centre of their combined bounds).",
               false},
              {"parts", T::String,
               "Which Parts flip: active (default), visible or all. Several Parts flip about the same plane, so the "
               "Eyes of a head follow it.",
               false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 std::vector<int> axes;
                 if (!parseAxes(argString(a, "axis", "x"), axes)) return {false, "Bad axis (expected x, y, z or e.g. xz)"};
                 const std::string pivot = argString(a, "pivot", "origin");
                 const bool center = pivot == "center" || pivot == "centre";
                 if (!center && pivot != "origin") return {false, "Bad pivot '" + pivot + "' (origin or center)"};
                 const std::string which = argString(a, "parts", "active");
                 if (which != "active" && which != "visible" && which != "all")
                     return {false, "Bad parts '" + which + "' (active, visible or all)"};
                 std::string names;
                 for (int axis : axes) names += axisName(axis);
                 if (which != "active") {
                     int n = 0;
                     if (!mirrorSeveralParts(doc, which == "visible", axes, center, n)) return {false, "There is no Part to mirror"};
                     return {true, "Mirrored " + std::to_string(n) + (n == 1 ? " Part" : " Parts") + " across " + names +
                                       (center ? " (about their centre)" : "")};
                 }
                 if (doc.mesh.vertexCount() == 0) return {false, "The Part is empty"};
                 const glm::vec3 c = doc.mesh.bounds().center();
                 Mesh m = doc.mesh;
                 for (int axis : axes) m = mirrorFlip(m, axis, center ? c[axis] : 0.0f);
                 doc.replaceMeshUndoable(std::move(m), "Mirror");
                 return {true, "Mirrored across " + names + (center ? " (about its centre)" : "")};
             }});
}

} // namespace sf
