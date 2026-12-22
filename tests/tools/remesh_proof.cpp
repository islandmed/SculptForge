// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// sf_remesh_proof: today's Quad Remesh 2 against the layered one on sculpt-like meshes (tests/ProofModels.h). One case per
// process, so peak memory is that case's own; tests/tools/remesh_proof.py runs a list of them and makes the tables.
//   sf_remesh_proof list
//   sf_remesh_proof make MODEL TRIS FILE            the mesh, kept in FILE for the runs
//   sf_remesh_proof run MODEL SOURCE METHOD TARGET [--limit S] [--no-measure] [--save FILE]
//                                                    METHOD: today | layered. Prints one "ROW key=value ..." line
//   sf_remesh_proof view MODEL SOURCE TODAY LAYERED PREFIX [--width 2880]
//                                                    PREFIX-<spot>-<sculpt|today|layered>.png shaded, and -wire.png with the
//                                                    quads drawn, same camera and light. Close-ups have quads about 20 px wide.
//                                                    Red: turned over or no area; orange: open where the sculpt isn't; dots:
//                                                    poles (blue 3, pink 5, yellow 6 or more). Then the spots where each result
//                                                    lies farthest off, its first bad triangle, and a corner of layout patches.
//   sf_remesh_proof obj FILE OUT.obj                 a saved mesh as OBJ, quads as quads
// What is measured is counted here on the finished mesh, never taken from the remesher. Lengths: % of the diagonal, and "q" =
// in mean quad edges.
#include "core/Image.h"
#include "core/QRemesh.h"
#include "core/SurfaceQuery.h"

#include "../CreaseProbe.h"
#include "../ProofModels.h"

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <map>
#include <numeric>

#if defined(__unix__) || defined(__APPLE__)
#include <sys/resource.h>
#endif

using namespace sf;
using glm::vec3;
using proof::Model;

namespace {

double peakMb() {
#if defined(__unix__) || defined(__APPLE__)
    rusage ru{};
    if (getrusage(RUSAGE_SELF, &ru) == 0)
#if defined(__APPLE__)
        return double(ru.ru_maxrss) / (1024.0 * 1024.0);
#else
        return double(ru.ru_maxrss) / 1024.0;
#endif
#endif
    return 0.0;
}

bool save(const Mesh& m, const std::string& path) {
    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    const uint64_t n[3] = {m.positions.size(), m.triangles.size(), m.quadPartners.size()};
    bool ok = std::fwrite(n, sizeof n, 1, f) == 1;
    ok &= std::fwrite(m.positions.data(), sizeof(vec3), n[0], f) == n[0];
    ok &= std::fwrite(m.triangles.data(), sizeof(glm::uvec3), n[1], f) == n[1];
    ok &= std::fwrite(m.quadPartners.data(), 4, n[2], f) == n[2];
    return (std::fclose(f) == 0) && ok;
}

bool load(const std::string& path, Mesh& m) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    uint64_t n[3] = {};
    bool ok = std::fread(n, sizeof n, 1, f) == 1;
    if (ok) {
        m.positions.resize(n[0]), m.triangles.resize(n[1]), m.quadPartners.resize(n[2]);
        ok = std::fread(m.positions.data(), sizeof(vec3), n[0], f) == n[0] && std::fread(m.triangles.data(), sizeof(glm::uvec3), n[1], f) == n[1] &&
             std::fread(m.quadPartners.data(), 4, n[2], f) == n[2];
    }
    std::fclose(f);
    if (ok) m.rebuildTopology(), m.recomputeAllNormals();
    return ok;
}

struct Faces {
    std::vector<glm::uvec4> quads;
    std::vector<glm::uvec3> tris;
};
Faces facesOf(const Mesh& m) {
    Faces f;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        glm::uvec4 q;
        const int n = m.exportFace(t, q);
        if (n == 4) f.quads.push_back(q);
        else if (n == 3) f.tris.push_back({q.x, q.y, q.z});
    }
    return f;
}

struct Topology {
    size_t shells = 0, openEdges = 0, openLoops = 0, nmEdges = 0, nmVertices = 0;
    long euler = 0;
    std::vector<vec3> openA, openB;
};
// Over triangles (a quad's diagonal adds an edge and a face: the Euler number is the same).
Topology topologyOf(const Mesh& m) {
    Topology r;
    const size_t nv = m.vertexCount(), nt = m.triangleCount();
    std::vector<std::pair<uint64_t, uint32_t>> side(3 * nt); // edge, 2 * triangle + direction
    std::vector<uint32_t> group(nv), corners(nv, 0);
    std::iota(group.begin(), group.end(), 0u);
    auto root = [](std::vector<uint32_t>& g, uint32_t v) {
        while (g[v] != v) v = g[v] = g[g[v]];
        return v;
    };
    for (size_t t = 0; t < nt; ++t)
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = m.triangles[t][k], b = m.triangles[t][(k + 1) % 3];
            side[3 * t + size_t(k)] = {a < b ? (uint64_t(a) << 32) | b : (uint64_t(b) << 32) | a, uint32_t(2 * t + (a < b))};
            ++corners[a];
            group[root(group, a)] = root(group, b);
        }
    std::sort(side.begin(), side.end());
    std::vector<uint32_t> openGroup(nv), corner(3 * nt);
    std::iota(openGroup.begin(), openGroup.end(), 0u);
    std::iota(corner.begin(), corner.end(), 0u); // corners joined across edges: each vertex should end with one fan
    std::vector<uint8_t> open(nv, 0);
    auto cornerAt = [&](uint32_t t, uint32_t v) { return 3 * t + (m.triangles[t].x == v ? 0u : m.triangles[t].y == v ? 1u : 2u); };
    size_t edges = 0;
    for (size_t i = 0; i < side.size();) {
        size_t j = i, forward = 0;
        while (j < side.size() && side[j].first == side[i].first) forward += side[j++].second & 1u;
        const uint32_t a = uint32_t(side[i].first >> 32), b = uint32_t(side[i].first);
        ++edges;
        if (j - i == 1) {
            ++r.openEdges;
            open[a] = open[b] = 1;
            openGroup[root(openGroup, a)] = root(openGroup, b);
            r.openA.push_back(m.positions[a]), r.openB.push_back(m.positions[b]);
        } else if (j - i > 2 || forward != 1) ++r.nmEdges;
        for (size_t k = i + 1; k < j; ++k)
            for (uint32_t v : {a, b}) corner[root(corner, cornerAt(side[k].second / 2, v))] = root(corner, cornerAt(side[i].second / 2, v));
        i = j;
    }
    std::vector<uint32_t> fans(nv, 0);
    for (uint32_t t = 0; t < nt; ++t)
        for (uint32_t k = 0; k < 3; ++k)
            if (root(corner, 3 * t + k) == 3 * t + k) ++fans[m.triangles[t][int(k)]];
    size_t used = 0;
    for (uint32_t v = 0; v < nv; ++v) {
        if (!corners[v]) continue;
        ++used;
        r.nmVertices += fans[v] > 1;
        r.shells += root(group, v) == v;
        r.openLoops += open[v] && root(openGroup, v) == v;
    }
    r.euler = long(used) - long(edges) + long(nt);
    return r;
}

struct Bad {
    std::vector<uint8_t> tri; // per triangle: 1 turned over, 2 no area
    size_t flipped = 0, noArea = 0, stretched = 0;
};
// Turned over: faces against the sculpt under it and against a neighbour across an edge (a coarse but sound triangle over a
// fine fold only does the first).
Bad badTriangles(const Mesh& m, const TriangleBVH& source) {
    const size_t nt = m.triangleCount();
    Bad r;
    r.tri.assign(nt, 0);
    std::vector<vec3> n(nt, vec3(0.0f));
    std::vector<uint8_t> against(nt, 0), stretched(nt, 0);
    poolFor(nt, [&](size_t b, size_t e) {
        for (size_t t = b; t < e; ++t) {
            const glm::uvec3 q = m.triangles[t];
            const vec3 a = m.positions[q.x], u = m.positions[q.y] - a, v = m.positions[q.z] - a, w = v - u, c = glm::cross(u, v);
            const float l = glm::length(c), hi = std::max({glm::dot(u, u), glm::dot(v, v), glm::dot(w, w)}), lo = std::min({glm::dot(u, u), glm::dot(v, v), glm::dot(w, w)});
            stretched[t] = hi > 64.0f * lo;
            if (!(l > 1e-4f * hi)) continue;
            n[t] = c / l;
            SurfaceHit hit;
            if (source.closestPoint(a + (u + v) / 3.0f, 1e30f, hit)) against[t] = glm::dot(n[t], source.faceNormal(hit.prim)) < 0.0f;
        }
    });
    for (uint32_t t = 0; t < nt; ++t) {
        r.stretched += stretched[t];
        if (n[t] == vec3(0.0f)) {
            r.tri[t] = 2, ++r.noArea;
            continue;
        }
        if (!against[t]) continue;
        const glm::uvec3 q = m.triangles[t];
        bool turned = false;
        for (int k = 0; k < 3; ++k)
            for (uint32_t u : m.vertexTriangles(q[k])) {
                int shared = 0;
                for (int i = 0; i < 3; ++i)
                    for (int j = 0; j < 3; ++j) shared += q[i] == m.triangles[u][j];
                turned |= shared == 2 && glm::dot(n[t], n[u]) < 0.0f;
            }
        if (turned) r.tri[t] = 1, ++r.flipped;
    }
    return r;
}

// Open edges of `a` farther than `reach` from every open edge of `b`.
std::vector<uint32_t> strayOpen(const Topology& a, const Topology& b, float reach) {
    std::vector<uint32_t> out;
    SegmentBVH lines;
    if (!b.openA.empty()) lines.build(b.openA, b.openB);
    for (uint32_t i = 0; i < a.openA.size(); ++i) {
        SurfaceHit hit;
        if (lines.empty() || !lines.closestPoint(0.5f * (a.openA[i] + a.openB[i]), reach, hit)) out.push_back(i);
    }
    return out;
}

struct Distance {
    float max = 0, p999 = 0, p99 = 0, mean = 0;
    vec3 worst{0.0f};
};
Distance distance(const Mesh& from, const TriangleBVH& to) {
    Distance r;
    std::vector<float> d(from.vertexCount(), 0.0f);
    if (d.empty()) return r;
    poolFor(d.size(), [&](size_t b, size_t e) {
        for (size_t v = b; v < e; ++v) {
            SurfaceHit hit;
            if (to.closestPoint(from.positions[v], 1e30f, hit)) d[v] = glm::distance(hit.position, from.positions[v]);
        }
    });
    r.worst = from.positions[size_t(std::max_element(d.begin(), d.end()) - d.begin())];
    r.mean = float(std::accumulate(d.begin(), d.end(), 0.0) / double(d.size()));
    std::sort(d.begin(), d.end());
    r.max = d.back(), r.p999 = d[size_t(double(d.size() - 1) * 0.999)], r.p99 = d[size_t(double(d.size() - 1) * 0.99)];
    return r;
}

struct Shape {
    double angleMean = 0, angleP99 = 0, edge = 0, edgeCv = 0;
    size_t concave = 0, poles = 0, badPoles = 0; // quads with a corner past straight; inside vertices of valence != 4; and of < 3 or > 5
};
Shape shapeOf(const Mesh& m, const Faces& f, const Topology& topo) {
    Shape s;
    std::vector<float> dev;
    dev.reserve(4 * f.quads.size());
    std::vector<uint64_t> edges;
    auto add = [&](uint32_t a, uint32_t b) { edges.push_back(a < b ? (uint64_t(a) << 32) | b : (uint64_t(b) << 32) | a); };
    for (const glm::uvec4& q : f.quads) {
        const vec3 n = glm::cross(m.positions[q.z] - m.positions[q.x], m.positions[q.w] - m.positions[q.y]);
        bool concave = false;
        for (int k = 0; k < 4; ++k) {
            add(q[k], q[(k + 1) % 4]);
            const vec3 a = m.positions[q[(k + 1) % 4]] - m.positions[q[k]], b = m.positions[q[(k + 3) % 4]] - m.positions[q[k]];
            const float la = glm::length(a), lb = glm::length(b);
            concave |= glm::dot(glm::cross(a, b), n) <= 0.0f;
            dev.push_back(la > 0 && lb > 0 ? std::abs(90.0f - glm::degrees(std::acos(std::clamp(glm::dot(a, b) / (la * lb), -1.0f, 1.0f)))) : 90.0f);
        }
        s.concave += concave;
    }
    for (const glm::uvec3& t : f.tris)
        for (int k = 0; k < 3; ++k) add(t[k], t[(k + 1) % 3]);
    std::sort(edges.begin(), edges.end());
    edges.erase(std::unique(edges.begin(), edges.end()), edges.end());
    std::vector<uint32_t> valence(m.vertexCount(), 0);
    double sum = 0, sq = 0;
    for (uint64_t e : edges) {
        const uint32_t a = uint32_t(e >> 32), b = uint32_t(e);
        ++valence[a], ++valence[b];
        const double l = double(glm::distance(m.positions[a], m.positions[b]));
        sum += l, sq += l * l;
    }
    if (!edges.empty()) s.edge = sum / double(edges.size()), s.edgeCv = std::sqrt(std::max(0.0, sq / double(edges.size()) - s.edge * s.edge)) / s.edge;
    std::vector<uint8_t> open(m.vertexCount(), 0);
    if (topo.openEdges) {
        std::vector<uint64_t> side;
        for (const glm::uvec3& t : m.triangles)
            for (int k = 0; k < 3; ++k) side.push_back(t[k] < t[(k + 1) % 3] ? (uint64_t(t[k]) << 32) | t[(k + 1) % 3] : (uint64_t(t[(k + 1) % 3]) << 32) | t[k]);
        std::sort(side.begin(), side.end());
        for (size_t i = 0; i < side.size(); ++i)
            if ((i == 0 || side[i] != side[i - 1]) && (i + 1 == side.size() || side[i] != side[i + 1])) open[side[i] >> 32] = open[uint32_t(side[i])] = 1;
    }
    for (size_t v = 0; v < valence.size(); ++v)
        if (valence[v] && !open[v] && valence[v] != 4) ++s.poles, s.badPoles += valence[v] < 3 || valence[v] > 5;
    if (!dev.empty()) {
        s.angleMean = std::accumulate(dev.begin(), dev.end(), 0.0) / double(dev.size());
        const size_t k = size_t(double(dev.size() - 1) * 0.99);
        std::nth_element(dev.begin(), dev.begin() + long(k), dev.end());
        s.angleP99 = double(dev[k]);
    }
    return s;
}

uint64_t hashOf(const Mesh& m) {
    uint64_t h = 1469598103934665603ull;
    auto add = [&](const void* p, size_t n) {
        for (size_t i = 0; i + 4 <= n; i += 4) {
            uint32_t w;
            std::memcpy(&w, static_cast<const char*>(p) + i, 4);
            h = (h ^ w) * 1099511628211ull;
        }
    };
    add(m.positions.data(), m.positions.size() * sizeof(vec3));
    add(m.triangles.data(), m.triangles.size() * sizeof(glm::uvec3));
    return h;
}

int run(int argc, char** argv) {
    if (argc < 6) return 2;
    const std::string name = argv[2], method = argv[4];
    const int target = std::atoi(argv[5]);
    double limit = 1e9;
    bool measure = true;
    std::string keep;
    for (int i = 6; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--limit" && i + 1 < argc) limit = std::atof(argv[++i]);
        else if (a == "--no-measure") measure = false;
        else if (a == "--save" && i + 1 < argc) keep = argv[++i];
        else return 2;
    }
    Mesh src;
    if (!load(argv[3], src)) return std::fprintf(stderr, "can't read %s\n", argv[3]), 1;
    const double before = peakMb();
    QRemeshOptions o; // the app's defaults
    o.targetQuads = target;
    o.layoutQuads = method == "layered" ? kQRemeshLayoutQuads : method == "auto" ? 0 : -1;
    o.symmetryAxis = name == "head-sym" || name == "body" || name == "horns" ? 0 : -1; // (as makeModel)
    o.measureQuality = false;
    QRemeshStats st;
    Mesh out;
    std::string error;
    using Clock = std::chrono::steady_clock;
    const auto t0 = Clock::now();
    auto last = t0;
    double gap = 0;
    auto seconds = [](Clock::time_point a, Clock::time_point b) { return std::chrono::duration<double>(b - a).count(); };
    const bool ok = qremesh(src, o, out, error, [&](float) {
        const auto now = Clock::now();
        gap = std::max(gap, seconds(last, now));
        last = now;
        return seconds(t0, now) < limit;
    }, &st);
    const double took = seconds(t0, Clock::now()), peak = peakMb();
    std::printf("ROW model=%s in=%zu method=%s target=%d ok=%d s=%.2f gap=%.2f peak=%.0f mem0=%.0f", name.c_str(), src.triangleCount(), method.c_str(), target, int(ok), took, gap, peak, before);
    if (!ok) {
        for (char& c : error)
            if (c == ' ') c = '_';
        std::printf(" error=%s\n", error.c_str());
        return 0;
    }
    std::printf(" legacy=%zu attempts=%d sym=%d hash=%016llx", st.fallbackPieces + size_t(st.legacyForHoles), st.attempts, int(st.symmetryUsed), (unsigned long long)hashOf(out));
    if (!keep.empty() && !save(out, keep)) std::fprintf(stderr, "can't write %s\n", keep.c_str());
    if (measure) {
        const Faces f = facesOf(out);
        const Topology a = topologyOf(src), b = topologyOf(out);
        const Shape s = shapeOf(out, f, b);
        const float d = glm::length(src.bounds().extent()), q = float(s.edge);
        TriangleBVH source, result;
        source.build(src), result.build(out);
        const Bad bad = badTriangles(out, source);
        const Distance to = distance(src, result), from = distance(out, source);
        std::printf(" quads=%zu tris=%zu shells_in=%zu shells=%zu euler_in=%ld euler=%ld loops_in=%zu loops=%zu open=%zu new_open=%zu lost_open=%zu nm_e=%zu nm_v=%zu", f.quads.size(), f.tris.size(), a.shells,
                    b.shells, a.euler, b.euler, a.openLoops, b.openLoops, b.openEdges, strayOpen(b, a, q).size(), strayOpen(a, b, 2.0f * q).size(), b.nmEdges, b.nmVertices);
        std::printf(" flipped=%zu noarea=%zu stretched=%zu concave=%zu poles=%zu badpoles=%zu angle=%.2f angle99=%.1f cv=%.3f edge=%.6g", bad.flipped, bad.noArea, bad.stretched, s.concave, s.poles, s.badPoles, s.angleMean,
                    s.angleP99, s.edgeCv, s.edge);
        const float p = 100.0f / d;
        std::printf(" to_max=%.4f to_999=%.4f to_99=%.4f to_mean=%.5f from_max=%.4f from_999=%.4f from_mean=%.5f to_max_q=%.2f to_999_q=%.3f from_max_q=%.2f", double(to.max * p), double(to.p999 * p), double(to.p99 * p), double(to.mean * p),
                    double(from.max * p), double(from.p999 * p), double(from.mean * p), double(to.max / q), double(to.p999 / q), double(from.max / q));
        std::printf(" to_at=%.5g,%.5g,%.5g from_at=%.5g,%.5g,%.5g", double(to.worst.x), double(to.worst.y), double(to.worst.z), double(from.worst.x), double(from.worst.y), double(from.worst.z));
        if (out.triangleCount() < 4000000) std::printf(" selfx=%zu", crease::selfIntersections(out));
    }
    std::printf("\n");
    return 0;
}

struct Camera {
    vec3 at, x, y, z; // z towards the camera
    float half;       // half the picture's height in scene units
};
Camera camera(const vec3& at, const vec3& from, float span) {
    Camera c;
    c.at = at, c.z = glm::normalize(from);
    c.x = glm::normalize(glm::cross(std::abs(c.z.y) > 0.98f ? vec3(0, 0, -1) : vec3(0, 1, 0), c.z));
    c.y = glm::cross(c.z, c.x);
    c.half = 0.5f * span;
    return c;
}

struct Mark {
    vec3 a, b; // a line; a point when they are the same
    vec3 color;
    int width;
};

// A W x H picture drawn at twice that. `wire`: the quads' and triangles' own edges (no diagonals).
Image draw(int W, int H, const Mesh& m, const Camera& cam, bool wire, const std::vector<uint8_t>* bad, const std::vector<Mark>& marks) {
    const int SW = 2 * W, SH = 2 * H;
    std::vector<float> depth(size_t(SW) * size_t(SH), -1e30f);
    std::vector<vec3> color(depth.size(), vec3(0.16f));
    const float scale = float(SH) * 0.5f / cam.half;
    auto project = [&](const vec3& p) {
        const vec3 d = p - cam.at;
        return vec3(float(SW) * 0.5f + glm::dot(d, cam.x) * scale, float(SH) * 0.5f - glm::dot(d, cam.y) * scale, glm::dot(d, cam.z));
    };
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3 q = m.triangles[t];
        const vec3 p[3] = {project(m.positions[q.x]), project(m.positions[q.y]), project(m.positions[q.z])};
        const float x0 = std::min({p[0].x, p[1].x, p[2].x}), x1 = std::max({p[0].x, p[1].x, p[2].x}), y0 = std::min({p[0].y, p[1].y, p[2].y}), y1 = std::max({p[0].y, p[1].y, p[2].y});
        if (x1 < 0 || y1 < 0 || x0 >= float(SW) || y0 >= float(SH)) continue;
        const float area = (p[1].x - p[0].x) * (p[2].y - p[0].y) - (p[2].x - p[0].x) * (p[1].y - p[0].y);
        const vec3 c = glm::cross(m.positions[q.y] - m.positions[q.x], m.positions[q.z] - m.positions[q.x]);
        if (area == 0.0f || c == vec3(0.0f)) continue;
        const vec3 n = glm::normalize(c);
        const float facing = glm::dot(n, cam.z);
        const float light = 0.25f + 0.75f * std::max(0.0f, glm::dot(facing < 0 ? -n : n, glm::normalize(cam.z + 0.6f * cam.y - 0.5f * cam.x)));
        vec3 base = (facing < 0 ? vec3(0.45f, 0.5f, 0.75f) : vec3(0.86f, 0.82f, 0.77f)) * light; // (blue: seen from behind)
        if (bad && (*bad)[t]) base = vec3(0.95f, 0.1f, 0.1f);
        const uint32_t partner = m.quadPartnerAt(t);
        const int diagonal = partner == Mesh::kNoQuad ? -1 : m.quadDiagonal(t, partner);
        float len[3];
        for (int k = 0; k < 3; ++k) len[k] = std::max(1e-6f, std::hypot(p[(k + 1) % 3].x - p[k].x, p[(k + 1) % 3].y - p[k].y));
        for (int y = std::max(0, int(y0)); y <= std::min(SH - 1, int(y1) + 1); ++y)
            for (int x = std::max(0, int(x0)); x <= std::min(SW - 1, int(x1) + 1); ++x) {
                const float px = float(x) + 0.5f, py = float(y) + 0.5f;
                float w[3]; // w[k]: twice the area over edge k -> k + 1
                bool in = true;
                for (int k = 0; k < 3; ++k) {
                    const vec3 &a = p[k], &b = p[(k + 1) % 3];
                    w[k] = ((b.x - a.x) * (py - a.y) - (px - a.x) * (b.y - a.y)) * (area < 0 ? -1.0f : 1.0f);
                    in &= w[k] >= 0.0f;
                }
                if (!in) continue;
                const float z = (w[1] * p[0].z + w[2] * p[1].z + w[0] * p[2].z) / std::abs(area);
                const size_t i = size_t(y) * size_t(SW) + size_t(x);
                if (z <= depth[i]) continue;
                depth[i] = z;
                bool line = false;
                for (int k = 0; k < 3 && wire; ++k) line |= k != diagonal && w[k] / len[k] < 1.0f;
                color[i] = line ? vec3(0.05f, 0.06f, 0.1f) : base;
            }
    }
    for (const Mark& k : marks) {
        const vec3 u = project(k.a), v = project(k.b);
        if (std::max(u.x, v.x) < 0 || std::max(u.y, v.y) < 0 || std::min(u.x, v.x) >= float(SW) || std::min(u.y, v.y) >= float(SH)) continue;
        const int steps = std::min(int(std::hypot(v.x - u.x, v.y - u.y)) + 1, 4 * SW);
        for (int s = 0; s <= (k.a == k.b ? 0 : steps); ++s) {
            const vec3 q = glm::mix(u, v, float(s) / float(steps));
            for (int dy = -k.width; dy <= k.width; ++dy)
                for (int dx = -k.width; dx <= k.width; ++dx) {
                    const int x = int(q.x) + dx, y = int(q.y) + dy;
                    if (dx * dx + dy * dy > k.width * k.width || x < 0 || y < 0 || x >= SW || y >= SH || q.z < depth[size_t(y) * size_t(SW) + size_t(x)] - 0.02f * cam.half) continue;
                    color[size_t(y) * size_t(SW) + size_t(x)] = k.color;
                }
        }
    }
    Image img;
    img.width = W, img.height = H;
    img.rgba.assign(size_t(W) * size_t(H) * 4, 255);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            vec3 c(0.0f);
            for (int k = 0; k < 4; ++k) c += 0.25f * color[size_t(2 * y + k / 2) * size_t(SW) + size_t(2 * x + k % 2)];
            for (int k = 0; k < 3; ++k) img.rgba[4 * (size_t(y) * size_t(W) + size_t(x)) + size_t(k)] = uint8_t(255.0f * std::pow(std::clamp(c[k], 0.0f, 1.0f), 1.0f / 1.6f));
        }
    return img;
}

int view(int argc, char** argv) {
    if (argc < 7) return 2;
    const std::string name = argv[2], prefix = argv[6];
    int W = 2880;
    for (int i = 7; i + 1 < argc; ++i)
        if (std::string(argv[i]) == "--width") W = std::max(320, std::atoi(argv[i + 1]));
    const int H = W * 5 / 8;
    const char* label[3] = {"sculpt", "today", "layered"};
    Mesh mesh[3]; // ("-": none)
    for (int i = 0; i < 3; ++i)
        if (std::string(argv[3 + i]) != "-" && !load(argv[3 + i], mesh[i])) std::fprintf(stderr, "can't read %s\n", argv[3 + i]);
    if (mesh[0].triangleCount() == 0) return 1;
    // The spots come from a small copy of the same model (they are places on the form).
    const Model small = proof::makeModel(name, 200000);
    const float diag = glm::length(mesh[0].bounds().extent());
    TriangleBVH source;
    source.build(mesh[0]);
    const Topology open = topologyOf(mesh[0]);
    std::vector<uint8_t> bad[3];
    std::vector<Mark> marks[3];
    struct Shot {
        std::string id;
        vec3 at, from;
    };
    std::vector<Shot> shots;
    for (const proof::Spot& s : small.spots) shots.push_back({s.name, s.at, s.from});
    double edge = 0.0;
    int results = 0;
    for (int i = 1; i < 3; ++i) {
        const Mesh& m = mesh[i];
        if (m.triangleCount() == 0) continue;
        bad[i] = badTriangles(m, source).tri;
        const Topology t = topologyOf(m);
        const Faces f = facesOf(m);
        const Shape s = shapeOf(m, f, t);
        edge += s.edge, ++results;
        for (uint32_t e : strayOpen(t, open, float(s.edge))) marks[i].push_back({t.openA[e], t.openB[e], vec3(1.0f, 0.55f, 0.0f), 4});
        // Where the sculpt lies farthest from the result, the first bad triangle, and (layered) the pole with the least square
        // corners round it: the corner of layout patches.
        TriangleBVH result;
        result.build(m);
        SurfaceHit hit;
        const vec3 worst = distance(mesh[0], result).worst;
        source.closestPoint(worst, 1e30f, hit);
        shots.push_back({std::string("farthest-") + label[i], worst, source.faceNormal(hit.prim) + 0.5f * small.front});
        for (size_t k = 0; k < bad[i].size(); ++k)
            if (bad[i][k]) {
                const vec3 p = m.positions[m.triangles[k].x];
                source.closestPoint(p, 1e30f, hit);
                shots.push_back({std::string("bad-") + label[i], p, source.faceNormal(hit.prim)});
                break;
            }
        std::vector<uint8_t> isOpen(m.vertexCount(), 0);
        std::vector<uint32_t> valence(m.vertexCount(), 0);
        std::vector<float> off(m.vertexCount(), 0.0f);
        std::vector<uint64_t> edges, sides;
        auto key = [](uint32_t a, uint32_t b) { return a < b ? (uint64_t(a) << 32) | b : (uint64_t(b) << 32) | a; };
        for (const glm::uvec4& q : f.quads)
            for (int k = 0; k < 4; ++k) {
                sides.push_back(key(q[k], q[(k + 1) % 4]));
                const vec3 a = m.positions[q[(k + 1) % 4]] - m.positions[q[k]], b = m.positions[q[(k + 3) % 4]] - m.positions[q[k]];
                off[q[k]] += std::abs(glm::dot(a, b)) / std::max(1e-20f, glm::length(a) * glm::length(b));
            }
        for (const glm::uvec3& q : f.tris)
            for (int k = 0; k < 3; ++k) sides.push_back(key(q[k], q[(k + 1) % 3]));
        std::sort(sides.begin(), sides.end());
        for (size_t a = 0; a < sides.size();) {
            size_t b = a + 1;
            while (b < sides.size() && sides[b] == sides[a]) ++b;
            for (uint32_t v : {uint32_t(sides[a] >> 32), uint32_t(sides[a])}) ++valence[v], isOpen[v] |= b - a == 1;
            a = b;
        }
        float most = -1.0f;
        uint32_t corner = 0;
        for (uint32_t v = 0; v < m.vertexCount(); ++v) {
            if (!valence[v] || isOpen[v] || valence[v] == 4) continue;
            marks[i].push_back({m.positions[v], m.positions[v], valence[v] < 4 ? vec3(0.0f, 0.7f, 1.0f) : valence[v] == 5 ? vec3(1.0f, 0.0f, 0.9f) : vec3(1.0f, 0.95f, 0.0f), 9});
            if (off[v] / float(valence[v]) > most) most = off[v] / float(valence[v]), corner = v;
        }
        if (i == 2 && most >= 0.0f) {
            source.closestPoint(m.positions[corner], 1e30f, hit);
            shots.push_back({"patch-corner", m.positions[corner], source.faceNormal(hit.prim)});
        }
        std::printf("VIEW %s %s: %zu quads, %zu triangles, %zu poles\n", name.c_str(), label[i], f.quads.size(), f.tris.size(), s.poles);
    }
    // Close-ups: the mean quad edge is 20 pixels.
    const float close = results ? float(edge / results) * float(H) / 20.0f : 0.1f * diag;
    std::vector<std::pair<std::string, Camera>> views = {{"whole", camera(mesh[0].bounds().center(), small.front, 0.9f * diag)}};
    for (const Shot& s : shots) views.push_back({s.id, camera(s.at, s.from, close)});
    std::string error;
    for (auto& [id, cam] : views) {
        std::replace(id.begin(), id.end(), ' ', '-');
        for (int i = 0; i < 3; ++i) {
            if (mesh[i].triangleCount() == 0) continue;
            if (!draw(W, H, mesh[i], cam, false, nullptr, {}).savePng(prefix + "-" + id + "-" + label[i] + ".png", error)) std::fprintf(stderr, "%s\n", error.c_str());
            if (i > 0 && !draw(W, H, mesh[i], cam, id != "whole", &bad[i], marks[i]).savePng(prefix + "-" + id + "-" + label[i] + "-wire.png", error)) std::fprintf(stderr, "%s\n", error.c_str());
        }
    }
    return 0;
}

// The quads as they are, for other programs.
int writeObj(const std::string& from, const std::string& to) {
    Mesh m;
    if (!load(from, m)) return 1;
    std::FILE* f = std::fopen(to.c_str(), "w");
    if (!f) return 1;
    for (const vec3& p : m.positions) std::fprintf(f, "v %.7g %.7g %.7g\n", double(p.x), double(p.y), double(p.z));
    const Faces faces = facesOf(m);
    for (const glm::uvec4& q : faces.quads) std::fprintf(f, "f %u %u %u %u\n", q.x + 1, q.y + 1, q.z + 1, q.w + 1);
    for (const glm::uvec3& q : faces.tris) std::fprintf(f, "f %u %u %u\n", q.x + 1, q.y + 1, q.z + 1);
    return std::fclose(f) == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    const std::string what = argc > 1 ? argv[1] : "";
    if (what == "list") {
        for (const proof::ModelInfo& m : proof::models()) std::printf("%s\t%s\n", m.name, m.what);
        return 0;
    }
    if (what == "make" && argc == 5) {
        const Model m = proof::makeModel(argv[2], size_t(std::atoll(argv[3])));
        if (m.mesh.triangleCount() == 0) return std::fprintf(stderr, "no model %s\n", argv[2]), 1;
        const Topology t = topologyOf(m.mesh);
        std::printf("MADE model=%s in=%zu shells=%zu loops=%zu euler=%ld nm_e=%zu nm_v=%zu\n", argv[2], m.mesh.triangleCount(), t.shells, t.openLoops, t.euler, t.nmEdges, t.nmVertices);
        return save(m.mesh, argv[4]) ? 0 : 1;
    }
    if (what == "run") return run(argc, argv);
    if (what == "view") return view(argc, argv);
    if (what == "obj" && argc == 4) return writeObj(argv[2], argv[3]);
    std::fprintf(stderr, "usage: sf_remesh_proof list | make MODEL TRIS FILE | run MODEL SOURCE today|layered TARGET [--limit S] [--no-measure] [--save FILE] | view MODEL SOURCE TODAY LAYERED PREFIX [--width W] | obj FILE OUT.obj\n");
    return 2;
}
