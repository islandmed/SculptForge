// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What a Part carries through Quad Remesh at a high Target, with the layout refined into grids (QRemeshOptions::layoutQuads,
// core/QRemeshLayered.cpp): face groups, mask, vertex paint, painted density, Size Variation, hidden faces, UVs, guides and
// symmetry, each held to what the one-map method gives on the same Part. Small layouts keep it quick, as in test_qremesh_layered.cpp.
#include "TestHarness.h"

#include "core/KeepMasked.h"
#include "core/Commands.h"
#include "core/Document.h"
#include "core/Primitives.h"
#include "core/QRemesh.h"
#include "core/ThreadPool.h"
#include "core/QRemeshInternal.h"
#include "core/RemeshCarry.h"
#include "core/SurfaceQuery.h"
#include "core/Uv.h"
#include "core/UvTransfer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using namespace sf;

namespace {

constexpr int kTarget = 20000, kLayout = 1500, kOneMap = -1; // (QRemeshOptions::layoutQuads: that many, never)
constexpr double kPi = 3.14159265358979;

Mesh bumpySphere(int r = 70) {
    Mesh m = makeQuadSphere(r, 2.0f);
    for (glm::vec3& p : m.positions) {
        const glm::vec3 n = glm::normalize(p);
        p = n * (1.0f + 0.05f * std::cos(6.0f * n.x) * std::sin(5.0f * n.y) + 0.02f * std::sin(17.0f * n.z));
    }
    m.recomputeAllNormals();
    return m;
}

glm::vec3 middle(const Mesh& m, size_t t) {
    const glm::uvec3 q = m.triangles[t];
    return (m.positions[q.x] + m.positions[q.y] + m.positions[q.z]) / 3.0f;
}

struct Result {
    Mesh out;
    QRemeshStats st;
    double edge = 0.0; // mean quad edge
};

Result remesh(const Mesh& src, QRemeshOptions o, int layout, const char* what) {
    Result r;
    o.targetQuads = kTarget;
    o.layoutQuads = layout;
    std::string error;
    const bool ok = qremesh(src, o, r.out, error, {}, &r.st);
    if (!ok) std::printf("  %s: %s\n", what, error.c_str());
    CHECK(ok);
    r.edge = double(r.st.edgeLength);
    return r;
}

// Edges between two face groups, as segments.
SegmentBVH borders(const Mesh& m, size_t* count = nullptr) {
    std::map<std::pair<uint32_t, uint32_t>, uint32_t> first;
    std::vector<glm::vec3> a, b;
    for (uint32_t t = 0; t < m.triangleCount(); ++t)
        for (int k = 0; k < 3; ++k) {
            const auto [it, fresh] = first.try_emplace(std::minmax(m.triangles[t][k], m.triangles[t][(k + 1) % 3]), m.facegroupAt(t));
            if (!fresh && it->second != m.facegroupAt(t)) a.push_back(m.positions[it->first.first]), b.push_back(m.positions[it->first.second]);
        }
    if (count) *count = a.size();
    SegmentBVH s;
    if (!a.empty()) s.build(std::move(a), std::move(b));
    return s;
}

struct Border {
    double worst = 0.0, mean = 0.0; // the source's border to the result's and back, in quad edges
    double length = 0.0;            // the result's border length over the source's: a staircase is longer
    size_t groups = 0, split = 0;   // face groups; quads whose two halves disagree
};

Border borderOf(const Mesh& src, const Result& r) {
    Border x;
    const Mesh& m = r.out;
    std::set<uint32_t> ids(m.facegroups.begin(), m.facegroups.end());
    x.groups = ids.size();
    for (uint32_t t = 0; t < m.triangleCount(); ++t)
        if (t < m.quadPartners.size() && m.quadPartners[t] != Mesh::kNoQuad) x.split += m.facegroupAt(t) != m.facegroupAt(m.quadPartners[t]);
    const SegmentBVH from = borders(src), to = borders(m);
    double len[2] = {0.0, 0.0}, sum = 0.0;
    size_t n = 0;
    auto walk = [&](const Mesh& a, const SegmentBVH& other, double& length) {
        std::map<std::pair<uint32_t, uint32_t>, uint32_t> first;
        for (uint32_t t = 0; t < a.triangleCount(); ++t)
            for (int k = 0; k < 3; ++k) {
                const auto [it, fresh] = first.try_emplace(std::minmax(a.triangles[t][k], a.triangles[t][(k + 1) % 3]), a.facegroupAt(t));
                if (fresh || it->second == a.facegroupAt(t)) continue;
                const glm::vec3 p = a.positions[it->first.first], q = a.positions[it->first.second];
                length += glm::distance(p, q);
                SurfaceHit hit;
                const double d = other.closestPoint(0.5f * (p + q), 1e30f, hit) ? hit.distance / r.edge : 1e9;
                x.worst = std::max(x.worst, d), sum += d, ++n;
            }
    };
    walk(src, to, len[0]);
    walk(m, from, len[1]);
    x.mean = n ? sum / double(n) : 0.0;
    x.length = len[1] / std::max(len[0], 1e-12);
    return x;
}

void printBorder(const char* what, const Border& b, const Result& r) {
    std::printf("  %s: %zu groups, %zu split quads, border off by %.2f worst / %.3f mean quad edges, length x%.3f, %zu quads, %zu legacy\n", what,
                b.groups, b.split, b.worst, b.mean, b.length, r.st.quads, r.st.fallbackPieces);
}

} // namespace

// Follow Face Groups: a wavy border, a thin band and a small island.
TEST(qremesh_layered_attrs_invariant_face_groups) {
    Mesh src = bumpySphere(110);
    src.ensureFaceGroups();
    for (size_t t = 0; t < src.triangleCount(); ++t) {
        const glm::vec3 p = glm::normalize(middle(src, t));
        const float phi = std::atan2(p.z, p.x), wave = 0.12f * std::sin(5.0f * phi);
        uint32_t g = p.y > 0.1f + wave ? 1 : p.y > -0.02f + wave ? 2 : 3;
        if (glm::distance(p, glm::normalize(glm::vec3(0.2f, -0.8f, 0.5f))) < 0.15f) g = 4;
        src.facegroups[t] = g;
    }
    QRemeshOptions o;
    o.keepGroups = true;
    const Result a = remesh(src, o, kOneMap, "one map"), b = remesh(src, o, kLayout, "layered");
    const Border x = borderOf(src, a), y = borderOf(src, b);
    printBorder("one map", x, a);
    printBorder("layered", y, b);
    CHECK(y.groups == 4 && y.split == 0);
    CHECK(y.worst < std::max(1.0, 1.1 * x.worst));
    CHECK(y.length < std::max(1.05, 1.05 * x.length));
}

// Mask and paint are the sculpt's at the same place, and paint on one side only stays on that side with Symmetry.
TEST(qremesh_layered_attrs_invariant_mask_and_paint) {
    Mesh src = bumpySphere();
    src.ensureMask();
    src.ensureColors();
    auto maskAt = [](const glm::vec3& p) { return 0.5f + 0.5f * std::sin(3.0f * p.y); };
    auto paintAt = [](const glm::vec3& p) { return glm::vec3(p.x > 0.0f ? 0.5f + 0.4f * p.y : 0.1f, 0.5f + 0.4f * p.z, 0.3f); };
    for (size_t v = 0; v < src.vertexCount(); ++v) {
        const glm::vec3 p = glm::normalize(src.positions[v]);
        src.mask[v] = maskAt(p), src.colors[v] = paintAt(p);
    }
    for (int axis : {-1, 0}) {
        QRemeshOptions o;
        o.symmetryAxis = axis;
        const Result r = remesh(src, o, kLayout, "layered");
        CHECK(r.st.symmetryUsed == (axis >= 0));
        CHECK(r.out.hasMask() && r.out.hasColors());
        float worstMask = 0.0f, worstPaint = 0.0f;
        for (size_t v = 0; v < r.out.vertexCount(); ++v) {
            const glm::vec3 p = glm::normalize(r.out.positions[v]);
            worstMask = std::max(worstMask, std::abs(r.out.mask[v] - maskAt(p)));
            if (std::abs(p.x) > 0.04f) worstPaint = std::max(worstPaint, glm::length(r.out.colors[v] - paintAt(p)));
        }
        std::printf("  symmetry %d: mask off by %.4f, paint off by %.4f at most\n", axis, double(worstMask), double(worstPaint));
        CHECK(worstMask < 0.02f);
        CHECK(worstPaint < 0.02f);
    }
}

namespace {
// Mean quad edge over the faces `in` picks.
template <class F> double meanEdge(const Mesh& m, F&& in) {
    double s = 0.0;
    size_t n = 0;
    for (size_t t = 0; t < m.triangleCount(); ++t) {
        if (!in(glm::normalize(middle(m, t)))) continue;
        const glm::uvec3 q = m.triangles[t]; // the quad's area is the two halves': the edge from it
        s += 0.5 * double(glm::length(glm::cross(m.positions[q.y] - m.positions[q.x], m.positions[q.z] - m.positions[q.x])));
        ++n;
    }
    return n ? std::sqrt(2.0 * s / double(n)) : 0.0;
}
} // namespace

// Use Vertex Paint: red gets smaller quads, blue larger ones, by about what the one map gives.
TEST(qremesh_layered_attrs_invariant_painted_density) {
    Mesh src = bumpySphere();
    src.ensureColors();
    for (size_t v = 0; v < src.vertexCount(); ++v) {
        const float y = glm::normalize(src.positions[v]).y;
        src.colors[v] = y > 0.4f ? glm::vec3(1, 0, 0) : y < -0.4f ? glm::vec3(0, 0, 1) : glm::vec3(1);
    }
    QRemeshOptions o;
    o.useVertexPaint = true;
    o.adaptive = 0.0f;
    double ratio[2] = {0.0, 0.0};
    for (int k = 0; k < 2; ++k) {
        const Result r = remesh(src, o, k ? kLayout : kOneMap, k ? "layered" : "one map");
        const double red = meanEdge(r.out, [](const glm::vec3& p) { return p.y > 0.55f; });
        const double white = meanEdge(r.out, [](const glm::vec3& p) { return std::abs(p.y) < 0.25f; });
        const double blue = meanEdge(r.out, [](const glm::vec3& p) { return p.y < -0.55f; });
        ratio[k] = blue / red;
        std::printf("  %s: edge red %.4f, white %.4f, blue %.4f, blue / red %.2f, %zu quads, %zu legacy\n", k ? "layered" : "one map", red, white,
                    blue, ratio[k], r.st.quads, r.st.fallbackPieces);
        CHECK(red < white && white < blue);
        CHECK(double(r.st.quads) > 0.7 * kTarget && double(r.st.quads) < 1.4 * kTarget);
    }
    CHECK(ratio[1] > 0.8 * ratio[0]);
}

// Size Variation: a small tight bump gets smaller quads than the flat rest.
TEST(qremesh_layered_attrs_invariant_size_variation) {
    Mesh src = makeQuadSphere(90, 2.0f);
    const glm::vec3 at = glm::normalize(glm::vec3(0.3f, 0.5f, 0.8f));
    for (glm::vec3& p : src.positions) {
        const float d = glm::distance(glm::normalize(p), at);
        p *= 1.0f + 0.35f * std::exp(-d * d / 0.02f);
    }
    src.recomputeAllNormals();
    double ratio[2][2] = {};
    for (int k = 0; k < 2; ++k)
        for (int v = 0; v < 2; ++v) {
            QRemeshOptions o;
            o.adaptive = float(v);
            const Result r = remesh(src, o, k ? kLayout : kOneMap, k ? "layered" : "one map");
            const double bump = meanEdge(r.out, [&](const glm::vec3& p) { return glm::distance(p, at) < 0.12f; });
            const double rest = meanEdge(r.out, [&](const glm::vec3& p) { return glm::distance(p, at) > 0.8f; });
            ratio[k][v] = rest / bump;
            std::printf("  %s, Size Variation %d: edge on the bump %.4f, away %.4f, ratio %.2f\n", k ? "layered" : "one map", v, bump, rest, ratio[k][v]);
        }
    CHECK(ratio[1][1] > 1.2 * ratio[1][0]);
    CHECK(ratio[1][1] > 0.75 * ratio[0][1]);
}

// Hidden faces stay hidden, whole quads at a time, and nothing else does.
TEST(qremesh_layered_attrs_invariant_hidden_faces) {
    Mesh src = bumpySphere();
    src.ensureHidden();
    double hiddenArea = 0.0, area = 0.0;
    auto areaOf = [](const Mesh& m, size_t t) {
        const glm::uvec3 q = m.triangles[t];
        return 0.5 * double(glm::length(glm::cross(m.positions[q.y] - m.positions[q.x], m.positions[q.z] - m.positions[q.x])));
    };
    for (size_t t = 0; t < src.triangleCount(); ++t) {
        src.hidden[t] = glm::normalize(middle(src, t)).z > 0.3f;
        area += areaOf(src, t);
        if (src.hidden[t]) hiddenArea += areaOf(src, t);
    }
    const Result r = remesh(src, {}, kLayout, "layered");
    CHECK(r.out.hasHidden());
    double got = 0.0;
    size_t split = 0;
    for (uint32_t t = 0; t < r.out.triangleCount(); ++t) {
        if (r.out.hidden[t]) got += areaOf(r.out, t);
        if (const uint32_t u = r.out.quadPartnerAt(t); u != Mesh::kNoQuad) split += r.out.hidden[t] != r.out.hidden[u];
    }
    std::printf("  hidden %.3f of the surface, was %.3f\n", got / area, hiddenArea / area);
    CHECK(std::abs(got - hiddenArea) < 0.01 * area);
    CHECK(split == 0);
}

// The UV map comes along on whole islands, its seams about as long as before.
TEST(qremesh_layered_attrs_invariant_uvs) {
    Mesh src = bumpySphere();
    src.uvs.resize(src.triangleCount() * 3);
    for (size_t t = 0; t < src.triangleCount(); ++t) { // two islands, seen along y
        const bool top = middle(src, t).y > 0.0f;
        for (int k = 0; k < 3; ++k) {
            const glm::vec3 p = src.positions[src.triangles[t][k]];
            src.uvs[t * 3 + size_t(k)] = glm::vec2(top ? 0.25f : 0.75f, 0.5f) + 0.2f * glm::vec2(p.x, p.z);
        }
    }
    double length[2] = {0.0, 0.0};
    for (int k = 0; k < 2; ++k) {
        Result r = remesh(src, {}, k ? kLayout : kOneMap, k ? "layered" : "one map");
        UvTransferStats st;
        CHECK(transferUvs(src, r.out, &st));
        length[k] = double(st.seamEdges) * r.edge;
        std::printf("  %s: %u islands (was %u), seam %.2f long\n", k ? "layered" : "one map", st.islands, st.sourceIslands, length[k]);
        CHECK(st.islands == st.sourceIslands);
    }
    CHECK(length[1] < 1.1 * length[0]);
}

// A Quad Remesh Guide, a closed loop or an open line, is an edge line of the result.
TEST(qremesh_layered_attrs_invariant_guides) {
    const Mesh src = bumpySphere();
    TriangleBVH surface;
    surface.build(src);
    QRemeshGuide g;
    g.closed = true;
    for (int i = 0; i < 160; ++i) {
        const float a = float(2.0 * kPi * i / 160.0);
        SurfaceHit hit;
        if (surface.closestPoint(1.1f * glm::vec3(0.55f * std::cos(a), 0.55f * std::sin(a) + 0.1f, 0.8f), 1e30f, hit)) g.points.push_back(hit.position);
    }
    CHECK(g.points.size() == 160);
    for (const bool closed : {true, false}) {
        g.closed = closed;
        if (!closed) g.points.resize(100);
        QRemeshOptions o;
        o.guides = {g};
        double worst[2] = {0.0, 0.0};
        for (int k = 0; k < 2; ++k) {
            const Result r = remesh(src, o, k ? kLayout : kOneMap, k ? "layered" : "one map");
            CHECK(r.st.guides == 1);
            std::vector<glm::vec3> a, b; // the result's quad edges
            for (uint32_t t = 0; t < r.out.triangleCount(); ++t) {
                glm::uvec4 f;
                const int n = r.out.exportFace(t, f);
                for (int c = 0; c < n; ++c) a.push_back(r.out.positions[f[c]]), b.push_back(r.out.positions[f[(c + 1) % n]]);
            }
            SegmentBVH edges;
            edges.build(std::move(a), std::move(b));
            double sum = 0.0;
            for (const glm::vec3& p : g.points) {
                SurfaceHit hit;
                const double d = edges.closestPoint(p, 1e30f, hit) ? hit.distance / r.edge : 1e9;
                worst[k] = std::max(worst[k], d), sum += d;
            }
            std::printf("  %s, %s: guide off the nearest edges by %.3f worst, %.3f mean quad edges\n", k ? "layered" : "one map", closed ? "closed" : "open", worst[k],
                        sum / double(g.points.size()));
        }
        CHECK(worst[1] < std::max(0.15, 1.2 * worst[0]));
    }
}

namespace {
// A cube whose twelve edges are creased, at two values.
Mesh creasedCube(int n) {
    Mesh m = makeCube(n, 2.0f);
    m.ensureCreases();
    for (size_t t = 0; t < m.triangleCount(); ++t)
        for (int k = 0; k < 3; ++k) {
            const glm::vec3 a = m.positions[m.triangles[t][k]], b = m.positions[m.triangles[t][(k + 1) % 3]];
            int on = 0;
            for (int c = 0; c < 3; ++c) on += std::abs(a[c]) > 0.999f && std::abs(b[c]) > 0.999f && a[c] * b[c] > 0.0f;
            if (on >= 2) m.creases[t * 3 + size_t(k)] = 0.5f * (a.y + b.y) > 0.5f ? 1.0f : 0.5f;
        }
    return m;
}
} // namespace

// Edge creases stay on the hard edges they were set on, with their values, on both sides of the edge, by either method.
TEST(qremesh_layered_attrs_invariant_creases) {
    const Mesh src = creasedCube(40);
    for (int layout : {kOneMap, kLayout}) {
        Result r = remesh(src, {}, layout, "creases");
        CreaseTransferStats st;
        CHECK(transferCreases(src, r.out, &st));
        std::printf("  layout %d: %zu creased edges, length %.2f of %.2f\n", layout, st.edges, st.length, st.sourceLength);
        CHECK(std::abs(st.sourceLength - 24.0) < 0.01); // (twelve edges of a cube of size 2)
        CHECK(std::abs(st.length - st.sourceLength) < 0.02 * st.sourceLength);
        std::map<std::pair<uint32_t, uint32_t>, float> side;
        size_t wrong = 0, sides = 0; // a wrong value, two sides that differ
        for (size_t t = 0; t < r.out.triangleCount(); ++t)
            for (int k = 0; k < 3; ++k) {
                const uint32_t a = r.out.triangles[t][k], b = r.out.triangles[t][(k + 1) % 3];
                const float c = r.out.creases[t * 3 + size_t(k)];
                const auto [it, fresh] = side.try_emplace(std::minmax(a, b), c);
                if (!fresh) sides += it->second != c;
                const float y = 0.5f * (r.out.positions[a].y + r.out.positions[b].y); // (the value changes at 0.5)
                if (c > 0.0f && std::abs(y - 0.5f) > 0.1f) wrong += c != (y > 0.5f ? 1.0f : 0.5f);
            }
        CHECK(sides == 0);
        CHECK(wrong == 0);
    }
    // Where no edge of the result runs along a crease it is dropped, and the note says so.
    Mesh ball = makeQuadSphere(6, 2.0f);
    CHECK(carryCreasesNote(src, ball).find("dropped") != std::string::npos);
    CHECK(ball.creases.empty());
    Mesh plain = makeCube(8, 2.0f), out = makeCube(6, 2.0f);
    CHECK(carryCreasesNote(plain, out).empty());
}

namespace {
// Mask, vertex paint, two face groups, a hidden side, a UV map and creases.
Mesh carriesEverything() {
    Mesh src = creasedCube(40);
    src.ensureMask(), src.ensureColors(), src.ensureFaceGroups(), src.ensureHidden();
    src.uvs.resize(src.triangleCount() * 3);
    for (size_t v = 0; v < src.vertexCount(); ++v) src.mask[v] = 0.5f, src.colors[v] = 0.5f + 0.5f * src.positions[v];
    for (size_t t = 0; t < src.triangleCount(); ++t) {
        src.facegroups[t] = middle(src, t).x > 0.0f ? 7 : 3;
        src.hidden[t] = middle(src, t).z > 0.99f;
        for (int k = 0; k < 3; ++k) {
            const glm::vec3 p = src.positions[src.triangles[t][k]];
            src.uvs[t * 3 + size_t(k)] = glm::vec2(middle(src, t).z > 0.0f ? 0.25f : 0.75f, 0.5f) + 0.1f * glm::vec2(p.x, p.y);
        }
    }
    return src;
}
} // namespace

// The whole command on a Part that carries everything: one undo step brings all of it back, the bar only moves forward and ends
// full, and a Cancel at any point leaves the Part alone.
TEST(qremesh_layered_attrs_invariant_command_undo_cancel_and_bar) {
    const Mesh src = carriesEverything();
    Document doc = sf::test::makeDoc(src);
    QRemeshCommandPlan plan;
    std::string error;
    CHECK(planQRemeshCommand(doc, {{"target", double(kTarget)}, {"keep_groups", true}}, plan, error));
    plan.options.layoutQuads = kLayout;
    std::vector<float> bar;
    {
        QRemeshCommandPlan p = plan;
        QRemeshCommandResult done;
        CHECK(runQRemeshCommand(p, done, error, [&](float f) { return bar.push_back(f), true; }));
        CHECK(std::is_sorted(bar.begin(), bar.end()));
        CHECK(!bar.empty() && bar.back() == 1.0f);
        const CommandResult r = finishQRemeshCommand(doc, p, std::move(done));
        CHECK(r.ok);
        std::printf("  %s\n", r.message.c_str());
        CHECK(r.message.find("UV map kept") != std::string::npos);
        CHECK(r.message.find("edge creases kept") != std::string::npos);
        const Mesh& m = doc.mesh;
        CHECK(m.hasMask() && m.hasColors() && m.hasFaceGroups() && m.hasHidden() && !m.creases.empty() && m.uvs.size() == m.triangleCount() * 3);
    }
    CHECK(doc.undo.undo(doc.mesh, doc.bvh));
    CHECK(!doc.undo.canUndo());
    CHECK(doc.mesh.positions == src.positions && doc.mesh.triangles == src.triangles && doc.mesh.mask == src.mask && doc.mesh.colors == src.colors);
    CHECK(doc.mesh.facegroups == src.facegroups && doc.mesh.hidden == src.hidden && doc.mesh.uvs == src.uvs && doc.mesh.creases == src.creases);
    for (double at : {0.02, 0.3, 0.6, 0.8, 0.95, 0.999}) {
        QRemeshCommandPlan p = plan;
        QRemeshCommandResult done;
        const size_t stop = size_t(at * double(bar.size()));
        size_t calls = 0, after = 0;
        CHECK(!runQRemeshCommand(p, done, error, [&](float) {
            const bool go = calls++ < stop;
            after += !go;
            return go;
        }));
        CHECK(error.find("cancelled") != std::string::npos);
        CHECK(after <= 2); // (it stops at the first no, not some passes later)
    }
}

// Automatic, as the app runs it: a high Target takes the refined layout, its check passes, and the Part comes back with all it had.
TEST(qremesh_layered_attrs_invariant_automatic_carries_everything) {
    Document doc = sf::test::makeDoc(carriesEverything());
    QRemeshCommandPlan plan;
    QRemeshCommandResult done;
    std::string error;
    CHECK(planQRemeshCommand(doc, {{"target", 1.5 * kQRemeshLayeredFrom}, {"keep_groups", true}}, plan, error));
    CHECK(plan.options.layoutQuads == 0);
    std::vector<float> bar;
    const QRemeshCommandPlan again = plan;
    CHECK(runQRemeshCommand(plan, done, error, [&](float f) { return bar.push_back(f), true; }));
    CHECK(std::is_sorted(bar.begin(), bar.end()));
    std::printf("  %zu pieces by the refined layout, %zu refused, %zu to legacy%s\n", done.stats.layeredPieces, done.stats.layeredRefused,
                done.stats.fallbackPieces, done.notes.c_str());
    CHECK(done.stats.layeredPieces == 1 && done.stats.layeredRefused == 0);
    const Mesh& m = done.out;
    CHECK(m.hasMask() && m.hasColors() && m.hasFaceGroups() && m.hasHidden() && !m.creases.empty() && m.uvs.size() == m.triangleCount() * 3);
    float paint = 0.0f;
    for (size_t v = 0; v < m.vertexCount(); ++v) paint = std::max(paint, glm::distance(m.colors[v], 0.5f + 0.5f * m.positions[v]));
    size_t wrongGroup = 0;
    for (size_t t = 0; t < m.triangleCount(); ++t)
        if (const float x = middle(m, t).x; std::abs(x) > 0.02f) wrongGroup += m.facegroupAt(uint32_t(t)) != (x > 0.0f ? 7u : 3u);
    std::printf("  paint off by %.4f at most, %zu triangles in the wrong group\n", double(paint), wrongGroup);
    CHECK(paint < 0.01f);
    CHECK(wrongGroup == 0);
    // A Cancel while the layout is refined, checked or measured ends the run there; it isn't taken for a refused layout.
    for (float at : {0.7f, 0.75f, 0.8f}) {
        QRemeshCommandPlan p = again;
        QRemeshCommandResult none;
        size_t after = 0;
        CHECK(!runQRemeshCommand(p, none, error, [&](float f) {
            after += f >= at;
            return f < at;
        }));
        CHECK(error.find("cancelled") != std::string::npos);
        CHECK(after <= 2);
    }
}

// The check that decides whether a refined layout is kept, on a result damaged by hand: every defect is counted, a clean one has
// none, and a stop ends it at once.
TEST(qremesh_layered_attrs_invariant_piece_check_counts) {
    const Mesh ball = makeQuadSphere(40, 2.0f);
    qr::WorkMesh piece;
    piece.P = ball.positions, piece.T = ball.triangles, piece.group.assign(piece.T.size(), 0);
    TriangleBVH surface;
    surface.build(piece.P, piece.T);
    qr::QuadMesh clean;
    clean.P = ball.positions;
    for (uint32_t t = 0; t < ball.triangleCount(); ++t) {
        glm::uvec4 f;
        if (ball.exportFace(t, f) == 4) clean.quads.push_back(f);
    }
    CHECK(2 * clean.quads.size() == ball.triangleCount());
    const float h = 0.08f;
    const auto check = [&](const qr::QuadMesh& m) { return qr::checkPiece(m, piece, surface, h); };
    qr::PieceCheck c = check(clean);
    CHECK(c.passes() && c.defects() == 0 && c.farthest < 1e-3f);

    qr::QuadMesh m = clean; // a quad gone: its four edges are open, and the sculpt has none
    m.quads.erase(m.quads.begin() + 100);
    c = check(m);
    CHECK(c.strayOpen == 4 && c.nonManifold == 0 && c.turned == 0 && c.zeroArea == 0 && !c.passes());

    m = clean; // a fin: one edge used three times, its two ends no longer one fan, and two open edges
    const glm::uvec4 q = m.quads[500];
    m.tris.push_back({q.x, q.y, uint32_t(m.P.size())});
    m.P.push_back(1.1f * m.P[q.x]);
    c = check(m);
    CHECK(c.nonManifold == 3 && c.strayOpen == 2 && c.zeroArea == 0 && !c.passes());

    m = clean; // a face with no area
    m.tris.push_back({q.x, q.y, q.y});
    CHECK(check(m).zeroArea == 1);

    m = clean; // a corner pulled across its neighbours turns faces over, and nothing else
    m.P[q.x] += 2.5f * (m.P[q.z] - m.P[q.x]);
    c = check(m);
    CHECK(c.turned > 0 && c.nonManifold == 0 && c.strayOpen == 0);

    size_t calls = 0;
    qr::checkPiece(clean, piece, surface, h, [&](float) { return ++calls < 3; });
    CHECK(calls == 3);
}

// Keep Masked with a refined layout: the masked triangles stay bit for bit where they were, the quads join them without an opening.
TEST(qremesh_layered_attrs_invariant_keep_masked) {
    Mesh src = bumpySphere();
    src.ensureMask();
    for (size_t v = 0; v < src.vertexCount(); ++v) src.mask[v] = src.positions[v].y > 0.4f ? 1.0f : 0.0f;
    const auto at = [](const Mesh& m, uint32_t v) { return std::tuple(m.positions[v].x, m.positions[v].y, m.positions[v].z); };
    const std::vector<uint8_t> keep = keepMaskedTriangles(src);
    std::set<std::tuple<float, float, float>> kept;
    for (size_t t = 0; t < src.triangleCount(); ++t)
        for (int k = 0; k < 3 && keep[t]; ++k) kept.insert(at(src, src.triangles[t][k]));
    CHECK(kept.size() > 500);
    Document doc = sf::test::makeDoc(src);
    QRemeshCommandPlan plan;
    QRemeshCommandResult done;
    std::string error;
    CHECK(planQRemeshCommand(doc, {{"target", double(kTarget)}, {"keep_masked", true}}, plan, error));
    plan.options.layoutQuads = kLayout;
    const bool ok = runQRemeshCommand(plan, done, error, {});
    if (!ok) std::printf("  %s\n", error.c_str());
    CHECK(ok);
    CHECK(done.stats.layeredPieces == 1);
    for (uint32_t v = 0; v < done.out.vertexCount(); ++v) kept.erase(at(done.out, v));
    const TopologyReport topo = topologyReport(done.out);
    std::printf("  %zu kept points lost, %zu open edges, %zu non-manifold%s\n", kept.size(), topo.boundaryEdges, topo.nonManifoldEdges, done.notes.c_str());
    CHECK(kept.empty());
    CHECK(topo.boundaryEdges == 0 && topo.nonManifoldEdges == 0);
}

// Two separate pieces in the Part come back as two, each closed, with its own face group and paint; another Part is left alone.
TEST(qremesh_layered_attrs_invariant_pieces_and_parts) {
    Mesh src = bumpySphere();
    const uint32_t nv = uint32_t(src.vertexCount()), nt = uint32_t(src.triangleCount());
    for (uint32_t v = 0; v < nv; ++v) src.positions.push_back(src.positions[v] + glm::vec3(4.0f, 0.0f, 0.0f));
    for (uint32_t t = 0; t < nt; ++t) src.triangles.push_back(src.triangles[t] + glm::uvec3(nv));
    src.quadPartners.clear();
    src.rebuildTopology();
    src.recomputeAllNormals();
    src.ensureColors(), src.ensureFaceGroups();
    for (uint32_t v = 0; v < src.vertexCount(); ++v) src.colors[v] = v < nv ? glm::vec3(1, 0, 0) : glm::vec3(0, 0, 1);
    for (uint32_t t = 0; t < src.triangleCount(); ++t) src.facegroups[t] = t < nt ? 3 : 7;
    Document doc = sf::test::makeDoc(src);
    CommandRegistry reg;
    CHECK(reg.execute(doc, "part_append", {{"type", std::string("cube")}, {"name", std::string("Box")}, {"size", 0.5}}).ok);
    CHECK(reg.execute(doc, "part_select", {{"index", 0.0}}).ok);
    CHECK(doc.partCount() == 2 && doc.mesh.triangleCount() == 2 * nt);
    const std::vector<glm::vec3> other = doc.partMesh(1).positions;
    for (int layout : {kOneMap, kLayout}) {
        QRemeshCommandPlan plan;
        QRemeshCommandResult done;
        std::string error;
        CHECK(planQRemeshCommand(doc, {{"target", 2.0 * kTarget}, {"keep_groups", true}}, plan, error));
        plan.options.layoutQuads = layout;
        CHECK(runQRemeshCommand(plan, done, error, {}));
        CHECK(done.stats.pieces == 2);
        CHECK(done.stats.layeredPieces == (layout == kLayout ? 1 : 0)); // (pieces this big share one solve)
        CHECK(finishQRemeshCommand(doc, plan, std::move(done)).ok);
        CHECK(doc.partCount() == 2 && doc.partMesh(1).positions == other);
        const Mesh& m = doc.mesh;
        CHECK(topologyReport(m).boundaryEdges == 0);
        size_t wrong = 0, sides[2] = {0, 0};
        for (uint32_t t = 0; t < m.triangleCount(); ++t) {
            const bool right = middle(m, t).x > 2.0f;
            ++sides[right];
            wrong += m.facegroupAt(t) != (right ? 7u : 3u) || glm::distance(m.colors[m.triangles[t].x], right ? glm::vec3(0, 0, 1) : glm::vec3(1, 0, 0)) > 1e-3f;
        }
        std::printf("  layout %d: %zu and %zu triangles, %zu with the other piece's group or paint\n", layout, sides[0], sides[1], wrong);
        CHECK(wrong == 0);
        CHECK(std::abs(double(sides[0]) - double(sides[1])) < 0.15 * double(sides[0])); // (the layout's whole quads: coarser steps)
        CHECK(reg.execute(doc, "undo", {}).ok);
    }
}

// Small pieces beside a big one (eyes, teeth, buttons): a layout refined n x n has only a few quads for them, so they get a map of their
// own: as dense as the one map makes them and no dent, whatever n is.
// Four small balls beside a big one, each worth `share` quads by area at the Target: with a layout of each size in `layouts` the balls
// must come out as dense as with one map (within `slack`) and round.
static void smallPiecesCase(double share, const std::vector<int>& layouts, double slack) {
    constexpr double kWant = 60000.0;
    {
        const float r = float(std::sqrt(share / kWant));
        Mesh src = makeQuadSphere(120, 2.0f);
        const Mesh ball = makeQuadSphere(24, 2.0f);
        for (int k = 0; k < 4; ++k) {
            const uint32_t base = uint32_t(src.vertexCount());
            for (const glm::vec3& p : ball.positions) src.positions.push_back(p * r + glm::vec3(2.0f + float(k), 0.0f, 0.0f));
            for (const glm::uvec3& t : ball.triangles) src.triangles.push_back(t + glm::uvec3(base));
        }
        src.quadPartners.clear();
        src.rebuildTopology();
        src.recomputeAllNormals();
        double oneMap = 0.0;
        std::vector<int> runs = layouts;
        runs.insert(runs.begin(), kOneMap);
        for (int layout : runs) {
            QRemeshOptions o;
            o.targetQuads = int(kWant);
            o.layoutQuads = layout;
            QRemeshStats st;
            std::string error;
            Mesh out;
            CHECK(qremesh(src, o, out, error, {}, &st));
            size_t tris = 0;
            float nearest = 9.0f, farthest = 0.0f;
            for (const glm::uvec3& t : out.triangles) tris += out.positions[t.x].x > 1.5f;
            for (const glm::vec3& p : out.positions)
                if (p.x > 1.5f) {
                    const float d = glm::length(p - glm::vec3(std::round(p.x), 0.0f, 0.0f)) / r;
                    nearest = std::min(nearest, d), farthest = std::max(farthest, d);
                }
            const TopologyReport topo = topologyReport(out);
            if (layout == kOneMap) oneMap = double(tris);
            std::printf("  %4.0f quads by area, n %2.0f: small balls %zu triangles (%.2f of the one map), radius %.3f to %.3f, %zu in all, %zu legacy\n", share,
                        layout == kOneMap ? 1.0 : std::ceil(std::sqrt(kWant / layout)), tris, double(tris) / oneMap, nearest, farthest, out.triangleCount(), st.fallbackPieces);
            CHECK(topo.boundaryEdges == 0 && topo.nonManifoldEdges == 0);
            CHECK(st.layeredPieces == (layout == kOneMap ? 0 : 1) && st.fallbackPieces == 0);
            CHECK(std::abs(double(tris) - oneMap) <= slack * oneMap);
            CHECK(nearest >= 0.97f && farthest <= 1.03f);
        }
    }
}

// Small pieces are solved side by side: the result must be the one that one thread gives, to the last bit.
TEST(qremesh_layered_attrs_invariant_small_pieces_side_by_side) {
    const float r = float(std::sqrt(200.0 / 60000.0));
    Mesh src = makeQuadSphere(120, 2.0f);
    const Mesh ball = makeQuadSphere(24, 2.0f);
    for (int k = 0; k < 6; ++k) {
        const uint32_t base = uint32_t(src.vertexCount());
        for (const glm::vec3& p : ball.positions) src.positions.push_back(p * r + glm::vec3(2.0f + float(k), 0.0f, 0.0f));
        for (const glm::uvec3& t : ball.triangles) src.triangles.push_back(t + glm::uvec3(base));
    }
    src.quadPartners.clear();
    src.rebuildTopology();
    src.recomputeAllNormals();
    Mesh results[2];
    for (int serial = 0; serial < 2; ++serial) {
        ThreadPool::shared().setSerial(serial == 1);
        QRemeshOptions o;
        o.targetQuads = 60000;
        o.layoutQuads = 4000;
        std::string error;
        const bool ok = qremesh(src, o, results[serial], error);
        ThreadPool::shared().setSerial(false);
        CHECK(ok);
    }
    CHECK(results[0].triangleCount() > 0 && results[0].triangles == results[1].triangles);
    CHECK(results[0].positions == results[1].positions);
}

// Layouts for n = 4 and 10, then 7. Each case is a test of its own to stay inside the time budget.
TEST(qremesh_layered_attrs_invariant_small_pieces) { smallPiecesCase(110.0, {4000, 620}, 0.1); }
TEST(qremesh_layered_attrs_invariant_small_pieces_n4) { smallPiecesCase(200.0, {4000}, 0.1); }
TEST(qremesh_layered_attrs_invariant_small_pieces_n7) { smallPiecesCase(400.0, {1300}, 0.1); }
// Just over the limit for a map of its own (20 n^2 quads), so it still shares the big one's layout: the right shape, but its density
// goes in whole rows of n quads.
TEST(qremesh_layered_attrs_invariant_small_pieces_shared) { smallPiecesCase(1100.0, {1300}, 0.2); }
