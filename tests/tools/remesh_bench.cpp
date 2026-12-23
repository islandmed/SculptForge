// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// sf_remesh_bench: times every remesh path at the UI defaults on spheres of a given size (tests/perf,
// docs/testing-flow.md).
//   sf_remesh_bench [--runs N] [--tris 1000,10000,...] [--paths qr2,legacy,voxel] [--bumpy] [--shape
//   sphere|cube|torus|horn|creased|starter:<id>]
//                   [--target Q] [--voxel-res R] [--cancel-after MS] [--noise A] [--holes N] [--detail KIND]
//                   [--symmetry x|y|z]
// --noise A: every vertex moved along its normal by up to A x the bounding-box diagonal (scan or pore-like grain);
// --holes N: N round holes punched through the surface (open boundaries, as a sculpt with deleted faces).
// --detail KIND: a whole-surface detail_pass (pores, skin, wrinkles, scales, scars), as a finished sculpt has.
// --no-crease-snap: Voxel Remesh without its crease pass (A/B). --keep-groups: with Keep Face Groups.
// --shape creased: a sphere with V-creases under two voxels wide at Resolution 200 (tests/CreaseProbe.h, gh#240; --tris
// is ignored); each voxel row is followed by a CREASE line: serration and distances along the creases.
// --layered N: Quad Remesh 2 as a layout of about N quads refined (1: the default size, core/QRemeshLayered.cpp);
// --layered auto: as the app decides. Without it: the one-map method only, as before the layout existed.
// --attrs: the input carries a mask, vertex paint, four face groups (kept), hidden faces and a UV map, and the qr2 path runs the
// whole qremesh command (the UV map carried too), as the app does.
// --pieces eyes|N: small balls as separate pieces of the same Part: two eyeballs in the front of the model (a twentieth of its height), or N
// balls beside it worth about 100 to 300 quads each at the Target; a PIECES line says how dense and how round they came out.
// --env-args (first): the arguments from SF_REMESH_BENCH_ARGS (ctest remesh_bench_scale), see main.
// --cancel-after MS: Cancel each run MS ms after it starts (from another thread, as the app's button does) and print
// the Cancel latency (gh#226: how long the remesh takes to notice and return). One CSV row per run on stdout: path,
// input triangles, run, total ms, the time between progress marks (stages), the output size and the Hausdorff / mean
// distance to the input (% of the bounding-box diagonal, quadQuality). SF_QREMESH_TIMING=1 adds Quad Remesh's own
// per-stage lines on stderr.
#include "core/Commands.h"
#include "core/Document.h"
#include "core/Primitives.h"
#include "core/QRemesh.h"
#include "core/StarterMeshes.h"
#include "core/SurfaceQuery.h"
#include "core/ThreadPool.h"
#include "core/Voxel.h"

#include "../CreaseProbe.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#if defined(__unix__) || defined(__APPLE__)
#include <sys/resource.h>
#endif

using namespace sf;

namespace {

using Clock = std::chrono::steady_clock;

double ms(Clock::time_point a, Clock::time_point b) { return std::chrono::duration<double, std::milli>(b - a).count(); }

// A quad sphere with about `tris` triangles (6 r^2 quads); bumpy: a few octaves of sine ridges, like a rough sculpt.
// cube: hard edges and corners (feature lines); torus: genus one; horn: long, flat and thin-tipped; starter:<id>: a starter mesh's biggest part (real
// sculpt forms: bust, heads, hand), divided until it has about `tris` triangles.
Mesh sphere(size_t tris, bool bumpy, const std::string& shape) {
    if (shape.rfind("starter:", 0) == 0) {
        const StarterMesh* starter = findStarterMesh(shape.substr(8));
        Mesh best;
        for (int levels = 0; starter && levels <= 5; ++levels) {
            Document d;
            std::string error;
            if (!loadStarterMesh(*starter, d, levels, error)) break;
            best = Mesh{};
            for (int i = 0; i < d.partCount(); ++i)
                if (d.partMesh(i).triangleCount() > best.triangleCount()) best = d.partMesh(i);
            if (double(best.triangleCount()) >= 0.7 * double(tris)) break;
        }
        while (best.triangleCount() > 0 && best.triangleCount() * 2 <= tris) best = loopSubdivide(best); // past the library's own levels
        return best;
    }
    const int r = std::max(2, int(std::lround(std::sqrt(double(tris) / 12.0))));
    if (shape == "cube") return makeCube(r, 2.0f);
    if (shape == "torus") {
        Mesh m = makeTorus(std::max(8, int(std::lround(std::sqrt(double(tris) / 2.0)))), 2.0f);
        while (m.triangleCount() * 4 <= tris) m = loopSubdivide(m);
        return m;
    }
    Mesh m = makeQuadSphere(r, 2.0f);
    if (shape == "horn") { // a thin curved horn, 2455 x 691 x 149 like Oslen's Part (Discord): tapering to a ~4 mm tip
        for (glm::vec3& p : m.positions) {
            const glm::vec3 n = glm::normalize(p);
            const float t = 0.5f * (n.y + 1.0f), taper = 1.0f - 0.95f * t;
            p = {600.0f * t * t + 345.0f * n.x * taper, 2455.0f * t, 75.0f * n.z * taper};
        }
        m.recomputeAllNormals();
        return m;
    }
    if (bumpy) {
        for (glm::vec3& p : m.positions) {
            const glm::vec3 n = glm::normalize(p);
            const float d = 0.06f * std::sin(7.0f * n.x) * std::sin(5.0f * n.y) + 0.02f * std::sin(23.0f * n.z + 3.0f * n.x) +
                            0.008f * std::sin(61.0f * n.y) * std::sin(47.0f * n.x);
            p = n * (1.0f + d);
        }
        m.recomputeAllNormals();
    }
    return m;
}

// Awkward inputs (gh#226): grain along the normals and holes (seeded, so every run gets the same mesh).
Mesh roughen(Mesh m, float noise, int holes) {
    const float diag = glm::length(m.bounds().extent());
    uint32_t state = 12345u;
    auto rnd = [&] {
        state = state * 1664525u + 1013904223u;
        return float(state >> 8) / float(1u << 24);
    };
    if (noise > 0.0f) {
        m.recomputeAllNormals();
        for (size_t v = 0; v < m.positions.size(); ++v) m.positions[v] += m.normals[v] * (noise * diag * (2.0f * rnd() - 1.0f));
    }
    if (holes > 0) {
        std::vector<glm::vec3> centers;
        for (int h = 0; h < holes; ++h) centers.push_back(m.positions[size_t(rnd() * float(m.positions.size() - 1))]);
        const float r = 0.03f * diag;
        std::vector<glm::uvec3> kept;
        for (const glm::uvec3& t : m.triangles) {
            bool in = false;
            for (const glm::vec3& c : centers) in |= glm::length(m.positions[t.x] - c) < r;
            if (!in) kept.push_back(t);
        }
        Mesh cut; // positions and triangles only: the per-triangle attributes don't survive the cut
        cut.positions = std::move(m.positions);
        cut.triangles = std::move(kept);
        m = std::move(cut);
    }
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

Mesh withDetail(const Mesh& m, const std::string& kind) {
    CommandRegistry reg;
    Document doc;
    doc.setMesh(m);
    const CommandResult r = reg.execute(doc, "detail_pass", {{"kind", kind}});
    if (!r.ok) std::fprintf(stderr, "detail_pass %s: %s\n", kind.c_str(), r.message.c_str());
    return doc.mesh;
}

// FNV-1a over the result's positions and triangles: a speed change that must not change the result keeps it.
uint64_t meshHash(const Mesh& m) {
    uint64_t h = 1469598103934665603ull;
    auto add = [&](const void* p, size_t n) {
        for (size_t i = 0; i < n; ++i) h = (h ^ static_cast<const unsigned char*>(p)[i]) * 1099511628211ull;
    };
    add(m.positions.data(), m.positions.size() * sizeof(glm::vec3));
    add(m.triangles.data(), m.triangles.size() * sizeof(glm::uvec3));
    return h;
}

// Resident memory now (Linux; 0 elsewhere).
size_t residentBytes() {
    size_t total = 0, resident = 0;
    if (std::FILE* f = std::fopen("/proc/self/statm", "r")) {
        if (std::fscanf(f, "%zu %zu", &total, &resident) != 2) resident = 0;
        std::fclose(f);
    }
    return resident * 4096;
}

// Peak resident memory of this process so far, in MB (the high-water mark: run one size per process for a
// per-size number). 0 where the platform has no getrusage.
double peakRssMb() {
#if defined(__unix__) || defined(__APPLE__)
    rusage ru{};
    if (getrusage(RUSAGE_SELF, &ru) == 0) {
#if defined(__APPLE__)
        return double(ru.ru_maxrss) / (1024.0 * 1024.0);
#else
        return double(ru.ru_maxrss) / 1024.0;
#endif
    }
#endif
    return 0.0;
}

// Poles (interior vertices of valence != 4) on the symmetry plane and within 3 mean edge lengths of it: with Symmetry
// the half is remeshed with the cut as a feature line and mirrored, and a weak seam shows up as poles along it.
size_t seamPoles(const Mesh& mesh, int axis, size_t* near) {
    if (near) *near = 0;
    if (axis < 0) return 0;
    std::vector<int> valence(mesh.vertexCount(), 0);
    std::vector<uint8_t> open(mesh.vertexCount(), 0);
    std::unordered_map<uint64_t, int> edges;
    double lsum = 0.0;
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t) {
        glm::uvec4 f;
        const int n = mesh.exportFace(t, f);
        if (n < 3) continue;
        for (int k = 0; k < n; ++k) {
            const uint32_t a = f[k], b = f[(k + 1) % n];
            ++edges[a < b ? (uint64_t(a) << 32) | b : (uint64_t(b) << 32) | a];
        }
    }
    for (auto [key, uses] : edges) {
        const uint32_t a = uint32_t(key >> 32), b = uint32_t(key & 0xffffffffu);
        ++valence[a], ++valence[b];
        if (uses == 1) open[a] = open[b] = 1;
        lsum += double(glm::length(mesh.positions[a] - mesh.positions[b]));
    }
    const float meanEdge = edges.empty() ? 0.0f : float(lsum / double(edges.size()));
    if (std::getenv("SF_QREMESH_TIMING")) { // the valences on the plane (a seam vertex has 2 quads a side when all is well: 4)
        std::vector<size_t> hist(10, 0);
        for (uint32_t v = 0; v < mesh.vertexCount(); ++v)
            if (valence[v] > 0 && !open[v] && std::abs(mesh.positions[v][axis]) < 1e-3f * meanEdge) ++hist[size_t(std::min(valence[v], 9))];
        std::fprintf(stderr, "  seam valences:");
        for (size_t k = 2; k < hist.size(); ++k)
            if (hist[k]) std::fprintf(stderr, " %zu x%zu", k, hist[k]);
        std::fprintf(stderr, "\n");
    }
    size_t on = 0;
    for (uint32_t v = 0; v < mesh.vertexCount(); ++v) {
        if (valence[v] == 0 || open[v] || valence[v] == 4) continue;
        const float d = std::abs(mesh.positions[v][axis]);
        if (d < 1e-3f * meanEdge) ++on;
        else if (near && d < 3.0f * meanEdge) ++*near;
    }
    return on;
}

// What a result must not have, counted without hash maps so a 10M-quad result is checked in seconds: open and non-manifold
// edges, vertices whose faces form more than one fan, triangles of (next to) no area, and flipped triangles (facing against
// both the source under them and a neighbour across an edge).
struct Defects {
    size_t quads = 0, tris = 0, open = 0, nonManifoldEdges = 0, nonManifoldVertices = 0, zeroArea = 0, flipped = 0;
};
Defects defects(const Mesh& m, const TriangleBVH& source) {
    Defects d;
    const size_t nt = m.triangleCount();
    std::vector<glm::vec3> n(nt);
    std::vector<uint8_t> against(nt, 0);
    poolFor(nt, [&](size_t b, size_t e) {
        for (size_t t = b; t < e; ++t) {
            const glm::uvec3 q = m.triangles[t];
            const glm::vec3 a = m.positions[q.x], u = m.positions[q.y] - a, v = m.positions[q.z] - a, w = v - u;
            const glm::vec3 c = glm::cross(u, v);
            const float l = glm::length(c), longest = std::max({glm::dot(u, u), glm::dot(v, v), glm::dot(w, w)});
            if (!(l > 1e-4f * longest)) continue; // (n stays 0: no area)
            n[t] = c / l;
            SurfaceHit hit;
            const glm::vec3 mid = a + (u + v) / 3.0f;
            if (source.closestPoint(mid, 1e30f, hit)) against[t] = glm::dot(n[t], source.faceNormal(hit.prim)) < 0.0f;
        }
    });
    struct He {
        uint64_t key;
        uint32_t tri;
        uint8_t forward;
    };
    std::vector<He> he(3 * nt);
    for (uint32_t t = 0; t < nt; ++t)
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = m.triangles[t][k], b = m.triangles[t][(k + 1) % 3];
            he[3 * size_t(t) + size_t(k)] = {a < b ? (uint64_t(a) << 32) | b : (uint64_t(b) << 32) | a, t, uint8_t(a < b)};
        }
    std::sort(he.begin(), he.end(), [](const He& x, const He& y) { return x.key < y.key; });
    std::vector<uint8_t> flip(nt, 0);
    std::vector<uint32_t> degree(m.vertexCount(), 0), openAt(m.vertexCount(), 0), corners(m.vertexCount(), 0);
    for (size_t i = 0; i < he.size();) {
        size_t j = i, fw = 0;
        while (j < he.size() && he[j].key == he[i].key) fw += he[j++].forward;
        const uint32_t a = uint32_t(he[i].key >> 32), b = uint32_t(he[i].key & 0xffffffffu);
        ++degree[a], ++degree[b];
        if (j - i == 1) ++d.open, ++openAt[a], ++openAt[b];
        else if (j - i > 2 || fw != 1) ++d.nonManifoldEdges;
        else if (glm::dot(n[he[i].tri], n[he[i + 1].tri]) < 0.0f) flip[he[i].tri] = flip[he[i + 1].tri] = 1;
        i = j;
    }
    for (const glm::uvec3& t : m.triangles) ++corners[t.x], ++corners[t.y], ++corners[t.z];
    // Fans at a vertex, by its Euler count: a closed fan has as many edges as corners, an open one more by one. Two closed
    // fans on one vertex keep edges == corners, so those are walked.
    std::vector<uint32_t> off(m.vertexCount() + 1, 0), at(3 * nt);
    for (size_t v = 0; v < m.vertexCount(); ++v) off[v + 1] = off[v] + corners[v];
    {
        std::vector<uint32_t> fill(off.begin(), off.end() - 1);
        for (uint32_t t = 0; t < nt; ++t)
            for (int k = 0; k < 3; ++k) at[fill[m.triangles[t][k]]++] = t;
    }
    std::vector<std::pair<uint32_t, uint32_t>> ring;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (corners[v] == 0) continue;
        ring.clear(); // (next, prev) round v
        for (uint32_t i = off[v]; i < off[v + 1]; ++i) {
            const glm::uvec3 t = m.triangles[at[i]];
            const int k = t.x == v ? 0 : t.y == v ? 1 : 2;
            ring.push_back({t[(k + 1) % 3], t[(k + 2) % 3]});
        }
        size_t start = 0;
        if (openAt[v])
            for (size_t i = 0; i < ring.size(); ++i)
                if (std::none_of(ring.begin(), ring.end(), [&](const auto& r) { return r.second == ring[i].first; })) start = i;
        size_t walked = 1;
        for (uint32_t to = ring[start].second; walked <= ring.size(); ++walked) {
            const auto it = std::find_if(ring.begin(), ring.end(), [&](const auto& r) { return r.first == to; });
            if (it == ring.end() || size_t(it - ring.begin()) == start) break;
            to = it->second;
        }
        if (walked != ring.size()) ++d.nonManifoldVertices;
    }
    for (uint32_t t = 0; t < nt; ++t) {
        d.zeroArea += glm::dot(n[t], n[t]) == 0.0f;
        if (against[t] && flip[t] && ++d.flipped <= 12) {
            const glm::vec3 p = m.positions[m.triangles[t].x];
            std::printf("  flipped at %.4f %.4f %.4f\n", p.x, p.y, p.z);
        }
        glm::uvec4 f;
        const int c = m.exportFace(t, f);
        d.quads += c == 4, d.tris += c == 3;
    }
    return d;
}

// Where the two surfaces lie farthest apart, each way (the Hausdorff distance alone doesn't say which feature is lost).
void printFarthest(const Mesh& src, const Mesh& out, const TriangleBVH& source) {
    TriangleBVH result;
    result.build(out);
    auto far = [](const char* what, const Mesh& from, const TriangleBVH& to) {
        std::vector<float> d(from.vertexCount(), 0.0f);
        poolFor(d.size(), [&](size_t b, size_t e) {
            for (size_t v = b; v < e; ++v) {
                SurfaceHit hit;
                if (to.closestPoint(from.positions[v], 1e30f, hit)) d[v] = glm::distance(hit.position, from.positions[v]);
            }
        });
        if (d.empty()) return;
        const size_t v = size_t(std::max_element(d.begin(), d.end()) - d.begin());
        const glm::vec3 p = from.positions[v];
        std::vector<float> s = d;
        const size_t k = s.size() - 1 - s.size() / 1000;
        std::nth_element(s.begin(), s.begin() + long(k), s.end());
        std::printf("FAR %s: %.4f at %.3f %.3f %.3f, 99.9%% under %.4f\n", what, d[v], p.x, p.y, p.z, s[k]);
    };
    far("source to result", src, result);
    far("result to source", out, source);
}

// What a finished sculpt carries besides its shape (--attrs).
void addAttributes(Mesh& m) {
    const AABB box = m.bounds();
    const glm::vec3 c = box.center(), e = glm::max(0.5f * box.extent(), glm::vec3(1e-6f));
    m.ensureMask(), m.ensureColors(), m.ensureFaceGroups(), m.ensureHidden();
    m.uvs.resize(m.triangleCount() * 3);
    for (size_t v = 0; v < m.vertexCount(); ++v) {
        const glm::vec3 p = (m.positions[v] - c) / e;
        m.mask[v] = 0.5f + 0.5f * std::sin(3.0f * p.y), m.colors[v] = 0.5f + 0.5f * p;
    }
    for (size_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3 q = m.triangles[t];
        const glm::vec3 p = ((m.positions[q.x] + m.positions[q.y] + m.positions[q.z]) / 3.0f - c) / e;
        const float wave = 0.1f * std::sin(5.0f * std::atan2(p.z, p.x));
        m.facegroups[t] = p.y > 0.4f + wave ? 1 : p.y > 0.0f + wave ? 2 : p.y > -0.4f + wave ? 3 : 4;
        m.hidden[t] = p.z > 0.8f;
        for (int k = 0; k < 3; ++k) {
            const glm::vec3 u = (m.positions[q[k]] - c) / e;
            m.uvs[t * 3 + size_t(k)] = glm::vec2(p.z > 0.0f ? 0.25f : 0.75f, 0.5f) + 0.22f * glm::vec2(u.x, u.y);
        }
    }
}

std::vector<long> parseList(const char* s) {
    std::vector<long> v;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, ',')) v.push_back(std::atol(item.c_str()));
    return v;
}

} // namespace

struct Ball {
    glm::vec3 centre;
    float radius;
};

std::vector<Ball> addPieces(Mesh& m, const std::string& kind, int target) {
    std::vector<Ball> balls;
    glm::vec3 lo(1e30f), hi(-1e30f);
    double area = 0.0;
    for (const glm::vec3& p : m.positions) lo = glm::min(lo, p), hi = glm::max(hi, p);
    for (const glm::uvec3& t : m.triangles) area += 0.5 * double(glm::length(glm::cross(m.positions[t.y] - m.positions[t.x], m.positions[t.z] - m.positions[t.x])));
    const glm::vec3 size = hi - lo, mid = 0.5f * (lo + hi);
    if (kind == "eyes") {
        TriangleBVH surface;
        surface.build(m);
        const float r = 0.05f * size.y;
        for (float side : {-1.0f, 1.0f}) {
            SurfaceHit hit;
            glm::vec3 c(mid.x + side * 0.17f * size.x, mid.y + 0.05f * size.y, hi.z);
            if (surface.closestPoint(c, 1e30f, hit)) c.z = hit.position.z - 0.6f * r; // (in the socket, the front out)
            balls.push_back({c, r});
        }
    } else {
        const int n = std::max(1, std::atoi(kind.c_str())), side = int(std::ceil(std::sqrt(double(n))));
        for (int i = 0; i < n; ++i) {
            const float r = float(std::sqrt(area * double(100 + 200 * i / n) / double(target) / (4.0 * 3.14159265)));
            balls.push_back({{hi.x + size.x * (0.1f + float(i % side) / float(side)), lo.y + size.y * float(i / side) / float(side), mid.z}, r});
        }
    }
    const Mesh ball = makeQuadSphere(kind == "eyes" ? 80 : 14, 2.0f);
    for (const Ball& b : balls) {
        const uint32_t base = uint32_t(m.positions.size());
        for (const glm::vec3& p : ball.positions) m.positions.push_back(b.centre + b.radius * glm::normalize(p));
        for (const glm::uvec3& t : ball.triangles) m.triangles.push_back(t + glm::uvec3(base));
    }
    m.quadPartners.clear();
    m.rebuildTopology();
    m.recomputeAllNormals();
    return balls;
}

// Each ball in the result: the connected pieces that lie wholly round its centre.
void printPieces(const Mesh& out, const std::vector<Ball>& balls) {
    std::vector<uint32_t> up(out.positions.size());
    for (uint32_t v = 0; v < up.size(); ++v) up[v] = v;
    const auto root = [&](uint32_t v) {
        while (up[v] != v) v = up[v] = up[up[v]];
        return v;
    };
    for (const glm::uvec3& t : out.triangles) {
        const uint32_t r = root(t.x);
        up[root(t.y)] = r;
        up[root(t.z)] = r;
    }
    struct Piece {
        glm::vec3 lo{1e30f}, hi{-1e30f};
        size_t tris = 0;
        int ball = -1;
    };
    std::vector<Piece> pieces(up.size());
    for (uint32_t v = 0; v < up.size(); ++v) {
        Piece& p = pieces[root(v)];
        p.lo = glm::min(p.lo, out.positions[v]), p.hi = glm::max(p.hi, out.positions[v]);
    }
    for (const glm::uvec3& t : out.triangles) ++pieces[root(t.x)].tris;
    std::vector<size_t> tris(balls.size(), 0);
    for (Piece& p : pieces)
        for (size_t b = 0; p.tris && b < balls.size(); ++b)
            if (glm::distance(0.5f * (p.lo + p.hi), balls[b].centre) < 0.5f * balls[b].radius && glm::length(p.hi - p.lo) < 5.0f * balls[b].radius)
                p.ball = int(b), tris[b] += p.tris;
    float nearest = 1e30f, farthest = 0.0f;
    for (uint32_t v = 0; v < up.size(); ++v)
        if (const Piece& p = pieces[root(v)]; p.ball >= 0) {
            const float d = glm::distance(out.positions[v], balls[size_t(p.ball)].centre) / balls[size_t(p.ball)].radius;
            nearest = std::min(nearest, d), farthest = std::max(farthest, d);
        }
    size_t all = 0, lost = 0;
    for (size_t t : tris) all += t, lost += t == 0;
    const auto [least, most] = std::minmax_element(tris.begin(), tris.end());
    std::printf("PIECES %zu small ones: %zu quads in all, %zu to %zu each, %zu lost, radius %.3f to %.3f of the source's\n", balls.size(), all / 2, *least / 2,
                *most / 2, lost, nearest, farthest);
}

static int runBench(int argc, char** argv) {
    int runs = 5, target = 5000, voxelRes = 200, cancelAfter = -1, holes = 0, layered = -1;
    float noise = 0.0f, adaptive = -1.0f; // (adaptive < 0: the option's default)
    std::string detail;
    int symmetry = -1;
    std::string pieces;
    bool bumpy = false, keepGroups = false, attrs = false;
    std::vector<long> sizes = {1000, 10000, 100000, 1000000};
    std::string paths = "qr2,legacy,voxel", shape = "sphere";
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        const bool more = i + 1 < argc;
        if (a == "--runs" && more) runs = std::atoi(argv[++i]);
        else if (a == "--tris" && more) sizes = parseList(argv[++i]);
        else if (a == "--paths" && more) paths = argv[++i];
        else if (a == "--target" && more) target = std::atoi(argv[++i]);
        else if (a == "--voxel-res" && more) voxelRes = std::atoi(argv[++i]);
        else if (a == "--bumpy") bumpy = true;
        else if (a == "--no-crease-snap") setVoxelCreaseSnap(false);
        else if (a == "--keep-groups") keepGroups = true;
        else if (a == "--pieces" && more) pieces = argv[++i];
        else if (a == "--attrs") attrs = keepGroups = true;
        else if (a == "--shape" && more) shape = argv[++i];
        else if (a == "--cancel-after" && more) cancelAfter = std::atoi(argv[++i]);
        else if (a == "--noise" && more) noise = float(std::atof(argv[++i]));
        else if (a == "--adaptive" && more) adaptive = float(std::atof(argv[++i]));
        else if (a == "--holes" && more) holes = std::atoi(argv[++i]);
        else if (a == "--detail" && more)
            detail = argv[++i];
        else if (a == "--layered" && more) { // auto: as the app; 1: always, the default layout size; N: always, that size
            const std::string v = argv[++i];
            layered = v == "auto" ? 0 : std::atoi(v.c_str()) > 1 ? std::atoi(v.c_str()) : kQRemeshLayoutQuads;
        }
        else if (a == "--symmetry" && more)
            symmetry = argv[++i][0] - 'x'; // x, y or z (the app's Symmetry)
        else {
            std::fprintf(stderr,
                         "usage: sf_remesh_bench [--runs N] [--tris a,b,c] [--paths qr2,legacy,voxel] [--bumpy] "
                         "[--shape sphere|cube|torus|horn|creased|starter:<id>] [--target Q] [--voxel-res R] [--cancel-after "
                         "MS] [--noise A] [--holes N] [--detail KIND] [--symmetry x|y|z] [--layered auto|1|QUADS] [--keep-groups] [--attrs] [--pieces eyes|N]\n");
            return 2;
        }
    }
    // A compact summary at the end (median, min, max per path and size), for logs that keep only the tail.
    std::vector<std::string> summary;
    std::printf("path,tris,run,total_ms,stages,out_tris,hausdorff_pct,mean_pct,poles,angle_dev,angle_p99,edge_cv,hash,max_gap_ms,seam_poles,near_seam_poles\n");
    const bool creased = shape == "creased";
    const crease::Fixture creases = creased ? crease::makeCreasedSphere() : crease::Fixture{};
    if (creased) sizes = {long(creases.mesh.triangleCount())};
    for (long n : sizes) {
        Mesh src = creased ? creases.mesh : noise > 0.0f || holes > 0 ? roughen(sphere(size_t(n), bumpy, shape), noise, holes)
                                             : sphere(size_t(n), bumpy, shape);
        if (!creased && !detail.empty()) src = withDetail(src, detail);
        std::vector<Ball> balls;
        if (!pieces.empty()) balls = addPieces(src, pieces, target);
        if (attrs) addAttributes(src);
        if (const char* path =
                std::getenv("SF_BENCH_SOURCE")) { // SF_BENCH_SOURCE=<file>: the input as OBJ (to open it in the app)
            if (std::FILE* fo = std::fopen(path, "w")) {
                for (const glm::vec3& q : src.positions)
                    std::fprintf(fo, "v %g %g %g\n", q.x, q.y, q.z);
                for (const glm::uvec3& q : src.triangles)
                    std::fprintf(fo, "f %u %u %u\n", q.x + 1, q.y + 1, q.z + 1);
                std::fclose(fo);
            }
        }
        for (const char* path : {"qr2", "legacy", "voxel"}) {
            if (("," + paths + ",").find("," + std::string(path) + ",") == std::string::npos) continue;
            std::vector<double> totals;
            QuadQuality lastQuality;
            for (int run = 0; run < runs; ++run) {
                std::fprintf(stderr, "RUN %s %zu %d\n", path, src.triangleCount(), run);
                // Stage times: the gaps between progress marks (fraction@ms).
                std::string stages;
                const auto t0 = Clock::now();
                auto last = t0;
                float lastF = 0.0f;
                std::atomic<bool> cancel{false};
                Clock::time_point cancelAt{};
                std::thread canceller;
                if (cancelAfter >= 0)
                    canceller = std::thread([&] {
                        std::this_thread::sleep_for(std::chrono::milliseconds(cancelAfter));
                        cancelAt = Clock::now();
                        cancel = true;
                    });
                // The longest silence between two progress calls is the Cancel latency bound (the job notices a Cancel at
                // its next call). Marks at every 0.05 of progress keep the stage columns short now that a stage reports
                // its way through.
                auto lastCall = t0;
                double maxGap = 0.0;
                // The bar as a person sees it: the longest time it stays within one percent, and whether it ever goes back.
                float gapAt = 0.0f, stallFrom = 0.0f, stallAt = 0.0f, barLast = 0.0f;
                auto stallStart = t0;
                double maxStall = 0.0;
                size_t backwards = 0;
                auto mark = [&](float f) {
                    if (cancel) return false;
                    const auto now = Clock::now();
                    if (ms(lastCall, now) > maxGap) maxGap = ms(lastCall, now), gapAt = f;
                    backwards += f < barLast - 1e-4f;
                    barLast = f;
                    if (std::abs(f - stallFrom) >= 0.01f || f >= 1.0f) {
                        if (ms(stallStart, now) > maxStall) maxStall = ms(stallStart, now), stallAt = stallFrom;
                        stallStart = now, stallFrom = f;
                    }
                    lastCall = now;
                    if (f != lastF && (std::floor(f * 20.0f + 1e-4f) != std::floor(lastF * 20.0f + 1e-4f) || f >= 1.0f)) {
                        char b[48];
                        std::snprintf(b, sizeof b, "%s%.2f:%.1f", stages.empty() ? "" : " ", f, ms(last, now));
                        stages += b;
                        last = now, lastF = f;
                    }
                    return true;
                };
                const size_t rssBefore = residentBytes();
                Mesh out;
                std::string error;
                QuadQuality q;
                size_t fallbacks = 0;
                bool ok;
                if (std::string(path) == "voxel") {
                    out = voxelRemesh(src, voxelRes, &error, mark, false, keepGroups);
                    ok = out.triangleCount() > 0;
                } else {
                    QRemeshOptions o; // the UI defaults (App::startQRemesh with retopo_ untouched)
                    o.method = std::string(path) == "legacy" ? QRemeshMethod::Legacy : QRemeshMethod::V2;
                    o.targetQuads = target;
                    o.layoutQuads = layered;
                    if (adaptive >= 0.0f) o.adaptive = adaptive;
                    o.symmetryAxis = symmetry >= 0 && symmetry <= 2 ? symmetry : -1;
                    QRemeshStats st;
                    if (attrs) {
                        QRemeshCommandPlan plan;
                        o.keepGroups = keepGroups;
                        plan.source = src, plan.options = o;
                        QRemeshCommandResult done;
                        ok = runQRemeshCommand(plan, done, error, mark);
                        out = std::move(done.out), st = done.stats;
                        if (ok) std::printf("NOTES %s %zu: %s\n", path, src.triangleCount(), done.notes.c_str());
                    } else {
                        o.keepGroups = keepGroups;
                        ok = qremesh(src, o, out, error, mark, &st);
                    }
                    const auto end = Clock::now();
                    std::printf("BAR %s %zu: longest silence %.0f ms before %.3f, %.0f ms after the last call, longest stand-still %.1f s "
                                "at %.3f, went back %zu times\n",
                                path, src.triangleCount(), maxGap, double(gapAt), ms(lastCall, end), maxStall / 1000.0, double(stallAt), backwards);
                    // OPEN line: the result's open edges against the source's (a closed source must come out closed), and how
                    // the pieces went (fix/remesh-no-holes: a 2.8M-triangle sculpt came out with a hole).
                    if (ok)
                        std::fprintf(stderr, "OPEN %s %zu: source %zu result %zu new %zu (target %d, pieces to legacy %zu, holes capped %zu, new capped %zu%s)\n",
                                     path, src.triangleCount(), topologyReport(src).boundaryEdges, topologyReport(out).boundaryEdges,
                                     newRemeshHoleEdges(src, out), target, st.fallbackPieces, st.holesClosed, st.newHolesClosed,
                                     st.legacyForHoles ? ", legacy for holes" : "");
                    fallbacks = st.fallbackPieces + size_t(st.legacyForHoles);
                    if (ok && layered == 0) std::printf("AUTO %s %zu: %zu pieces by the refined layout (%zu kept with flaws), %zu refused\n", path, src.triangleCount(), st.layeredPieces, st.layeredFlawed, st.layeredRefused);
                    if (ok) std::printf("SOLVE %s %zu target %d: %.1f s without the quality report\n", path, src.triangleCount(), target, st.seconds);
                    if (const char* dump = std::getenv("SF_BENCH_DUMP")) { // SF_BENCH_DUMP=<file>: the (last) result as OBJ
                        if (std::FILE* fo = std::fopen(dump, "w")) {
                            for (const glm::vec3& q : out.positions) std::fprintf(fo, "v %g %g %g\n", q.x, q.y, q.z);
                            for (const glm::uvec3& q : out.triangles) std::fprintf(fo, "f %u %u %u\n", q.x + 1, q.y + 1, q.z + 1);
                            std::fclose(fo);
                        }
                    }
                    q = st.quality;
                    std::printf("LOADED %s %zu: %zu MB resident before the run\n", path, src.triangleCount(), rssBefore >> 20);
                    if (ok && attrs) { // what the silent stages take, each on its own
                        const auto timed = [&](const char* what, auto&& fn) {
                            const auto from = Clock::now();
                            fn();
                            std::printf("STAGE %s %zu: %s %.0f ms\n", path, src.triangleCount(), what, ms(from, Clock::now()));
                        };
                        Mesh copy;
                        timed("copy of the Part", [&] { copy = src; });
                        timed("dropDuplicateTrianglesFirst", [&] { dropDuplicateTrianglesFirst(copy); });
                        timed("weldSeamsFirst", [&] { weldSeamsFirst(copy); });
                        timed("topologyReport(source)", [&] { topologyReport(src); });
                        copy = out;
                        timed("result rebuildTopology", [&] { copy.rebuildTopology(); });
                        timed("result recomputeAllNormals", [&] { copy.recomputeAllNormals(); });
                        timed("result topologyReport", [&] { topologyReport(out); });
                        timed("quadQuality", [&] { quadQuality(out, &src); });
                    }
                }
                const double total = ms(t0, Clock::now());
                if (canceller.joinable()) {
                    canceller.join();
                    std::printf("CANCEL %s %zu: asked at %.0f ms, returned %.0f ms later (%s); longest silence %.0f ms\n", path,
                                src.triangleCount(), ms(t0, cancelAt), total - ms(t0, cancelAt), ok ? "finished anyway" : error.c_str(),
                                maxGap);
                    std::fflush(stdout);
                    continue;
                }
                if (!ok) {
                    std::fprintf(stderr, "%s %ld: %s\n", path, n, error.c_str());
                    continue;
                }
                std::printf("PEAK %s %zu: %.0f MB\n", path, src.triangleCount(), peakRssMb()); // (before the checks below add to it)
                {
                    TriangleBVH under;
                    under.build(src);
                    const Defects d = defects(out, under);
                    std::printf("DEFECTS %s %zu: %zu quads, %zu tris, %zu open, %zu non-manifold edges, %zu non-manifold vertices, "
                                "%zu flipped, %zu zero-area, %zu legacy pieces, total %.1f s\n",
                                path, src.triangleCount(), d.quads, d.tris, d.open, d.nonManifoldEdges, d.nonManifoldVertices, d.flipped,
                                d.zeroArea, fallbacks, total / 1000.0);
                    printFarthest(src, out, under);
                    if (!balls.empty()) printPieces(out, balls);
                    std::fflush(stdout);
                }
                if (!q.measured) q = quadQuality(out, &src); // (voxel: measured here, outside its time)
                size_t nearSeam = 0;
                const size_t onSeam = std::string(path) == "voxel" ? 0 : seamPoles(out, symmetry, &nearSeam);
                std::printf("%s,%zu,%d,%.1f,%s,%zu,%.4f,%.4f,%zu,%.2f,%.2f,%.3f,%016llx,%.1f,%zu,%zu\n", path, src.triangleCount(), run, total,
                            stages.c_str(), out.triangleCount(), q.hausdorff, q.meanDistance, q.poles, q.angleDeviation,
                            q.angleDeviationMax, q.edgeLengthCv, (unsigned long long)meshHash(out), maxGap, onSeam, nearSeam);
                if (std::getenv("SF_BENCH_SELFX")) // SF_BENCH_SELFX=1: the result's self-intersections (tests/CreaseProbe.h)
                    std::printf("SELFX %s %zu: %zu self-intersections\n", path, src.triangleCount(), crease::selfIntersections(out));
                if (creased && std::string(path) == "voxel") {
                    const glm::vec3 ext = src.bounds().extent();
                    const crease::Measure cm = crease::measure(creases, out, std::max({ext.x, ext.y, ext.z}) / float(voxelRes));
                    std::printf("CREASE res %d: serration %.3f deg, normal error %.3f deg, Hausdorff %.3f, mean %.4f, bottom gap "
                                "%.3f voxels (%zu samples), wiggle %.3f voxels, depth cv %.3f, profile error %.3f voxels, %zu self-intersections\n",
                                voxelRes, cm.serrationDeg, cm.normalErrDeg, cm.hausdorff, cm.mean, cm.bottomGap, cm.samples,
                                cm.wiggleVox, cm.depthCv, cm.profileErr,
                                crease::selfIntersections(out));
                    if (const char* img = std::getenv("SF_CREASE_IMAGE")) { // SF_CREASE_IMAGE=<prefix>: close-ups, source and result
                        for (size_t g : {size_t(1), size_t(4)}) {
                            const std::string pre = std::string(img) + "-g" + std::to_string(g);
                            crease::renderPatch(creases, src, g, 0.6f, 0.25f, (pre + "-source.ppm").c_str());
                            crease::renderPatch(creases, out, g, 0.6f, 0.25f, (pre + "-result.ppm").c_str());
                        }
                    }
                }
                std::fflush(stdout);
                totals.push_back(total);
                lastQuality = q;
                std::fprintf(stderr, "PEAK_RSS %s %zu %d %.0f MB\n", path, src.triangleCount(), run, peakRssMb());
            }
            if (totals.empty()) continue;
            std::sort(totals.begin(), totals.end());
            char b[160];
            std::snprintf(b, sizeof b, "SUMMARY %s %zu: median %.0f ms (%.0f..%.0f), Hausdorff %.4f%%, poles %zu, peak RSS %.0f MB",
                          path, src.triangleCount(), totals[totals.size() / 2], totals.front(), totals.back(),
                          lastQuality.hausdorff, lastQuality.poles, peakRssMb());
            summary.push_back(b);
        }
    }
    for (const std::string& line : summary) std::printf("%s\n", line.c_str());
    return 0;
}

int main(int argc, char** argv) {
    // --env-args: the arguments come from SF_REMESH_BENCH_ARGS when it is set (the remesh_bench_scale test on another
    // machine): + between words, / between runs (one after another in this process, so PEAK is the highest so far).
    const char* env = argc > 1 && std::string(argv[1]) == "--env-args" ? std::getenv("SF_REMESH_BENCH_ARGS") : nullptr;
    if (!env) return argc > 1 && std::string(argv[1]) == "--env-args" ? runBench(argc - 1, argv + 1) : runBench(argc, argv);
    int code = 0;
    std::stringstream sets(env);
    for (std::string set; std::getline(sets, set, '/');) {
        std::vector<std::string> words{"sf_remesh_bench"};
        std::stringstream ss(set);
        for (std::string w; std::getline(ss, w, '+');)
            if (!w.empty()) words.push_back(w);
        std::vector<char*> args;
        for (std::string& w : words) args.push_back(w.data());
        std::printf("RUNS %s\n", set.c_str());
        code = std::max(code, runBench(int(args.size()), args.data()));
    }
    return code;
}
