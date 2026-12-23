// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The renderer's CPU side without a GPU: the cluster layout (core/UploadOrder.h), the packed vertex format, and
// cluster culling (render/Clusters.h) - culled clusters really face away, closed meshes are told apart from
// open or inconsistently wound ones, and the layout is the same with multithreading off.
#include "TestHarness.h"

#include "core/Benchmark.h"
#include "core/HardwareProfile.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/SculptKernel.h"
#include "core/ThreadPool.h"
#include "core/TierConfig.h"
#include "core/UploadOrder.h"
#include "render/Clusters.h"
#include "render/Renderer.h"

#include <glm/gtc/matrix_transform.hpp>

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>
#include <random>

using namespace sf;

namespace {

// Every corner of every cluster's triangles maps to a slot in the cluster's range holding that vertex.
bool layoutHolds(const Mesh& m, const UploadOrder& order) {
    std::vector<uint16_t> local;
    const auto clusters = order.clusters();
    if (clusters.size() != (m.triangleCount() + UploadOrder::kClusterTriangles - 1) / UploadOrder::kClusterTriangles) return false;
    // Every mesh triangle exactly once, clusters back to back in the clusters' triangle order.
    std::vector<uint8_t> seen(m.triangleCount(), 0);
    size_t next = 0;
    for (uint32_t c = 0; c < clusters.size(); ++c) {
        if (clusters[c].firstTriangle != next) return false;
        next += clusters[c].triangleCount;
        for (uint32_t i = 0; i < clusters[c].triangleCount; ++i) {
            const uint32_t t = order.triangle(c, i);
            if (t >= m.triangleCount() || seen[t]) return false;
            seen[t] = 1;
        }
    }
    if (next != m.triangleCount()) return false;
    for (uint32_t c = 0; c < clusters.size(); ++c) {
        const UploadOrder::Cluster& cl = clusters[c];
        if (cl.firstVertex % UploadOrder::kBlock != 0 || cl.vertexCount > 65535) return false;
        if (c + 1 < clusters.size() && cl.firstVertex + cl.vertexCount > clusters[c + 1].firstVertex) return false;
        const uint32_t n = order.clusterTriangles(c);
        local.resize(size_t(n) * 3);
        order.localTriangles(m, c, local.data());
        for (uint32_t i = 0; i < n; ++i)
            for (int k = 0; k < 3; ++k) {
                const uint32_t l = local[size_t(i) * 3 + size_t(k)];
                if (l >= cl.vertexCount) return false;
                if (order.fromGpu()[cl.firstVertex + l] != m.triangles[order.triangle(c, i)][k]) return false;
                if (order.clusterOfSlot(cl.firstVertex + l) != c) return false;
            }
    }
    return true;
}

} // namespace

TEST(cluster_layout_maps_every_corner) {
    Mesh m = makeBenchSphere(100000); // several clusters, divided-mesh numbering
    UploadOrder order;
    order.build(m);
    CHECK(order.clusters().size() > 10);
    CHECK(layoutHolds(m, order));
    // slotsOf lists exactly the slots holding v, the first being toGpu(v).
    std::vector<uint32_t> count(m.vertexCount(), 0);
    for (uint32_t c = 0; c < order.clusters().size(); ++c) {
        const auto& cl = order.clusters()[c];
        for (uint32_t i = cl.firstVertex; i < cl.firstVertex + cl.vertexCount; ++i) ++count[order.fromGpu()[i]];
    }
    bool slotsOk = true;
    size_t copies = 0;
    std::vector<uint32_t> slots;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        order.slotsOf(v, slots);
        slotsOk = slotsOk && slots.size() == count[v] && !slots.empty() && slots[0] == order.toGpu(v);
        for (size_t i = 0; i < slots.size(); ++i) slotsOk = slotsOk && order.fromGpu()[slots[i]] == v && (i == 0 || slots[i - 1] < slots[i]);
        copies += slots.size() - 1;
    }
    CHECK(slotsOk);
    // Clusters of a divided mesh are compact patches: few vertices are copied onto seams.
    CHECK(copies * 5 < m.vertexCount());
    CHECK(order.size() < m.vertexCount() * 13 / 10);
}

TEST(cluster_layout_odd_meshes) {
    // A single cluster, an empty mesh, unused vertices, and a mesh with an out-of-range index.
    Mesh small = makeCube(2);
    UploadOrder order;
    order.build(small);
    CHECK(order.clusters().size() == 1);
    CHECK(layoutHolds(small, order));
    Mesh empty;
    order.build(empty);
    CHECK(order.size() == 0 && order.clusters().empty());
    std::vector<std::pair<uint32_t, uint32_t>> runs;
    order.dirtyRuns(empty, runs);
    CHECK(runs.empty());
    Mesh m = makeCube(4);
    m.positions.push_back(glm::vec3(5.0f)); // used by no triangle
    m.normals.push_back(glm::vec3(0.0f, 0.0f, 1.0f));
    order.build(m);
    CHECK(order.toGpu(uint32_t(m.vertexCount() - 1)) == UploadOrder::kNone);
    m.clearDirty();
    m.markDirty(uint32_t(m.vertexCount() - 1));
    order.dirtyRuns(m, runs);
    CHECK(runs.empty());
    m.triangles[3].y = 1000000; // invalid: drawn as nothing
    order.build(m);
    std::vector<uint16_t> local(size_t(order.clusterTriangles(0)) * 3);
    order.localTriangles(m, 0, local.data());
    for (uint32_t i = 0; i < order.clusterTriangles(0); ++i)
        if (order.triangle(0, i) == 3) CHECK(local[i * 3] == 0 && local[i * 3 + 1] == 0 && local[i * 3 + 2] == 0);
}

TEST(cluster_layout_same_serially) {
    const Mesh m = makeBenchSphere(60000);
    UploadOrder par, ser;
    par.build(m);
    ThreadPool::shared().setSerial(true);
    ser.build(m);
    ThreadPool::shared().setSerial(false);
    CHECK(par.size() == ser.size());
    CHECK(std::equal(par.fromGpu().begin(), par.fromGpu().end(), ser.fromGpu().begin(), ser.fromGpu().end()));
    bool same = par.clusters().size() == ser.clusters().size();
    for (size_t c = 0; same && c < par.clusters().size(); ++c)
        same = par.clusters()[c].firstVertex == ser.clusters()[c].firstVertex && par.clusters()[c].vertexCount == ser.clusters()[c].vertexCount;
    CHECK(same);
}

TEST(packed_vertex_round_trip) {
    std::mt19937 rng(7);
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    AABB box;
    box.expand(glm::vec3(-3.0f, -1.0f, -0.5f));
    box.expand(glm::vec3(2.0f, 4.0f, 0.5f));
    const PositionGrid grid = PositionGrid::around(box);
    float worstPos = 0.0f, worstAngle = 0.0f, worstCurv = 0.0f;
    bool inside = true;
    for (int i = 0; i < 20000; ++i) {
        const glm::vec3 p = box.min + (glm::vec3(u(rng), u(rng), u(rng)) * 0.5f + 0.5f) * box.extent();
        glm::vec3 n(u(rng), u(rng), u(rng));
        if (glm::length(n) < 1e-3f) continue;
        n = glm::normalize(n);
        const float curv = u(rng) * u(rng) * 1.2f; // mostly small, some beyond the +-1 kept
        PackedVertex v;
        inside = inside && packVertex(grid, p, n, curv, v);
        worstPos = std::max(worstPos, glm::length(unpackPosition(grid, v) - p) / grid.step);
        worstAngle = std::max(worstAngle, std::acos(std::clamp(glm::dot(unpackNormal(v), n), -1.0f, 1.0f)));
        const float expected = std::clamp(curv, -kCurvatureRange, kCurvatureRange);
        worstCurv = std::max(worstCurv, std::abs(unpackCurvature(v) - expected));
    }
    std::printf("  worst position error %.3f steps, normal %.4f deg, curvature %.5f\n", worstPos, glm::degrees(worstAngle), worstCurv);
    CHECK(inside);
    CHECK(worstPos < 1.25f);                      // half a step per axis, plus float rounding
    CHECK(worstAngle < glm::radians(0.15f));      // 11-bit octahedral normals
    CHECK(worstCurv <= 2.0f / 511.0f); // 10 bits, square-root companded: within 0.004, finer near 0
    // Exact values where it matters: zero curvature, axis normals, and the same point always packs the same.
    PackedVertex a, b;
    packVertex(grid, glm::vec3(0.1f), glm::vec3(0, 0, -1), 0.0f, a);
    packVertex(grid, glm::vec3(0.1f), glm::vec3(0, 0, -1), 0.0f, b);
    CHECK(unpackCurvature(a) == 0.0f);
    float worstSmall = 0.0f; // where the cavity shading ramps
    for (float c = -0.2f; c <= 0.2f; c += 0.0007f) {
        PackedVertex q;
        packVertex(grid, glm::vec3(0.1f), glm::vec3(0, 0, 1), c, q);
        worstSmall = std::max(worstSmall, std::abs(unpackCurvature(q) - c));
    }
    CHECK(worstSmall < 0.0011f);
    CHECK(glm::length(unpackNormal(a) - glm::vec3(0, 0, -1)) < 1e-6f);
    CHECK(a.pos[0] == b.pos[0] && a.pos[1] == b.pos[1] && a.normal == b.normal);
    // Outside the grid: reported (the renderer then fits a new one) and clamped.
    CHECK(!packVertex(grid, glm::vec3(100.0f, 0.0f, 0.0f), glm::vec3(0, 0, 1), 0.0f, a));
    CHECK(!packVertex(grid, glm::vec3(std::nanf(""), 0.0f, 0.0f), glm::vec3(0, 0, 1), 0.0f, a));
    // The margin: a little outside the box still fits.
    CHECK(grid.contains(box.max + glm::vec3(0.5f)));
    // Colours: 8-bit gamma 2.2, white and black exact.
    CHECK(packColor(glm::vec3(1.0f)) == 0xFFFFFFFFu);
    CHECK(packColor(glm::vec3(0.0f)) == 0xFF000000u);
    CHECK(packMask(1.0f) == 255 && packMask(0.0f) == 0 && packMask(2.0f) == 255);
}

TEST(closed_oriented_meshes) {
    CHECK(closedOriented(makeIcosphere(3)));
    CHECK(closedOriented(makeCube(3)));
    CHECK(closedOriented(makeBenchSphere(20000)));
    CHECK(!closedOriented(makePlane(4)));
    Mesh flipped = makeIcosphere(2);
    std::swap(flipped.triangles[5].y, flipped.triangles[5].z);
    flipped.rebuildTopology();
    CHECK(!closedOriented(flipped));
    Mesh holed = makeIcosphere(2);
    holed.triangles.pop_back();
    holed.rebuildTopology();
    CHECK(!closedOriented(holed));
    CHECK(!closedOriented(Mesh()));
    // The layout's own check (made while building) agrees, unwelded seams aside.
    UploadOrder order;
    for (const Mesh& m : {makeIcosphere(3), makeCube(5), makeBenchSphere(200000)}) {
        order.build(m);
        CHECK(order.closed());
    }
    for (const Mesh& m : {makePlane(4), flipped, holed}) {
        order.build(m);
        CHECK(!order.closed());
    }
    // An unwelded seam (two vertices at one point, each with half the triangles) is still closed; a real
    // crack is not.
    Mesh seam = makeIcosphere(2);
    const uint32_t v = seam.triangles[0].x, twin = uint32_t(seam.vertexCount());
    seam.positions.push_back(seam.positions[v]);
    seam.normals.push_back(seam.normals[v]);
    int moved = 0;
    for (glm::uvec3& t : seam.triangles)
        for (int k = 0; k < 3; ++k)
            if (t[k] == v && moved < 2 && (t.x == v ? 0 : 1) + moved >= 0) {
                t[k] = twin;
                ++moved;
                break;
            }
    seam.rebuildTopology();
    CHECK(closedOriented(seam));
    seam.positions[twin] += glm::vec3(1e-3f);
    CHECK(!closedOriented(seam));
}

TEST(cluster_culling_is_conservative) {
    // A sculpted-looking sphere with about a hundred clusters: bumps so their normal cones vary.
    Mesh m = makeBenchSphere(400000);
    for (size_t v = 0; v < m.vertexCount(); ++v) {
        const glm::vec3 p = m.positions[v];
        m.positions[v] = p * (1.0f + 0.01f * std::sin(p.x * 23.0f) * std::cos(p.y * 17.0f));
    }
    m.recomputeAllNormals();
    UploadOrder order;
    order.build(m);
    std::vector<ClusterBounds> bounds(order.clusters().size());
    for (uint32_t c = 0; c < bounds.size(); ++c) bounds[c] = clusterBounds(m, order, c);
    std::mt19937 rng(3);
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    size_t culled = 0, total = 0;
    bool sound = true, contained = true;
    for (int view = 0; view < 24; ++view) {
        glm::vec3 eye(u(rng), u(rng), u(rng));
        eye = glm::normalize(eye) * (1.6f + 3.0f * std::abs(u(rng)));
        const glm::mat4 V = glm::lookAt(eye, glm::vec3(0.0f), glm::vec3(0, 1, 0));
        const glm::mat4 P = glm::perspective(glm::radians(35.0f), 1.5f, 0.04f, 100.0f);
        CullView cv = CullView::from(V, P);
        cv.backfaces = true;
        contained = contained && glm::length(cv.eye - eye) < 1e-4f && std::abs(cv.nearDistance - 0.04f) < 1e-4f;
        for (uint32_t c = 0; c < bounds.size(); ++c) {
            ++total;
            if (!facingAway(cv, bounds[c])) continue;
            ++culled;
            // Every triangle of a culled cluster faces away from the eye at all three corners.
            for (uint32_t i = 0; i < order.clusterTriangles(c); ++i) {
                const glm::uvec3 tri = m.triangles[order.triangle(c, i)];
                const glm::vec3 n = glm::cross(m.positions[tri.y] - m.positions[tri.x], m.positions[tri.z] - m.positions[tri.x]);
                for (int k = 0; k < 3; ++k) sound = sound && glm::dot(n, m.positions[tri[k]] - eye) > 0.0f;
            }
        }
    }
    std::printf("  culled %zu of %zu cluster views\n", culled, total);
    CHECK(contained);
    CHECK(sound);
    CHECK(culled * 4 > total); // a good part of the back half goes
    // Bounds hold every vertex of their cluster.
    bool inSphere = true;
    for (uint32_t c = 0; c < bounds.size(); ++c)
        for (uint32_t i = 0; i < order.clusterTriangles(c); ++i)
            for (int k = 0; k < 3; ++k)
                inSphere = inSphere && glm::distance(m.positions[m.triangles[order.triangle(c, i)][k]], bounds[c].center) <= bounds[c].radius;
    CHECK(inSphere);
    // Off by default, and never with the eye inside the sphere's bounds.
    CullView off = CullView::from(glm::lookAt(glm::vec3(0, 0, 3), glm::vec3(0.0f), glm::vec3(0, 1, 0)),
                                  glm::perspective(glm::radians(35.0f), 1.0f, 0.03f, 100.0f));
    bool none = true;
    for (const ClusterBounds& b : bounds) none = none && !facingAway(off, b);
    CHECK(none);
}

TEST(cluster_frustum_culling) {
    const glm::mat4 V = glm::lookAt(glm::vec3(0, 0, 5), glm::vec3(0.0f), glm::vec3(0, 1, 0));
    const glm::mat4 P = glm::perspective(glm::radians(35.0f), 1.0f, 0.05f, 100.0f);
    const CullView cv = CullView::from(V, P);
    ClusterBounds b;
    b.radius = 0.1f;
    b.center = glm::vec3(0.0f);
    CHECK(insideFrustum(cv, b));
    b.center = glm::vec3(0, 0, 6); // behind the eye
    CHECK(!insideFrustum(cv, b));
    b.center = glm::vec3(5, 0, 0); // far off to the side
    CHECK(!insideFrustum(cv, b));
    b.center = glm::vec3(1.6f, 0, 0); // straddling the edge of the view
    b.radius = 0.5f;
    CHECK(insideFrustum(cv, b));
    b.radius = -1.0f; // empty
    b.center = glm::vec3(0.0f);
    CHECK(!insideFrustum(cv, b));
}

TEST(motion_proxy_is_closed_and_light) {
    // The proxies of all clusters of a closed mesh, mapped back to mesh vertices, make a closed surface (no
    // holes while the view moves), each at most a quarter of its cluster.
    Mesh m = makeBenchSphere(300000);
    for (size_t v = 0; v < m.vertexCount(); ++v) { // some sculpted detail
        const glm::vec3 p = m.positions[v];
        m.positions[v] = p * (1.0f + 0.02f * std::sin(p.x * 31.0f) * std::sin(p.z * 29.0f));
    }
    m.recomputeAllNormals();
    UploadOrder order;
    order.build(m);
    std::map<std::pair<uint32_t, uint32_t>, int> edges; // directed edge -> count, minus the reverse's
    std::vector<uint16_t> proxy;
    size_t total = 0;
    bool light = true, built = true, inRange = true;
    for (uint32_t c = 0; c < order.clusters().size(); ++c) {
        ClusterBounds b = clusterBounds(m, order, c);
        const size_t cap = order.clusterTriangles(c) / 4;
        built = built && clusterProxy(m, order, c, cap, proxy, b);
        light = light && proxy.size() / 3 <= cap && proxy.size() % 3 == 0;
        total += proxy.size() / 3;
        const auto& cl = order.clusters()[c];
        for (size_t i = 0; i < proxy.size(); i += 3)
            for (int k = 0; k < 3; ++k) {
                inRange = inRange && proxy[i + size_t(k)] < cl.vertexCount;
                const uint32_t a = order.fromGpu()[cl.firstVertex + proxy[i + size_t(k)]];
                const uint32_t e = order.fromGpu()[cl.firstVertex + proxy[i + size_t((k + 1) % 3)]];
                ++edges[{a, e}];
                --edges[{e, a}];
            }
    }
    bool closed = true;
    for (const auto& [e, n] : edges) closed = closed && n == 0;
    std::printf("  motion proxy: %zu of %zu triangles\n", total, m.triangleCount());
    CHECK(built);
    CHECK(light);
    CHECK(inRange);
    CHECK(closed);
    CHECK(total * 4 < m.triangleCount());
    // Hidden triangles stay out of the proxy too.
    Mesh h = makeBenchSphere(20000);
    h.ensureHidden();
    for (size_t t = 0; t < h.triangleCount(); ++t) h.hidden[t] = 1;
    order.build(h);
    ClusterBounds b;
    CHECK(clusterProxy(h, order, 0, order.clusterTriangles(0), proxy, b) && proxy.empty());
}

TEST(motion_proxy_keeps_thin_shell_faces_apart) {
    // A thin shell (Make Shell: an outer and an inner face a fraction of an edge apart): the motion proxy snaps vertices to the
    // cells of a grid a few edges wide, and a cell holding both faces took one vertex for both, so proxy triangles mixed the faces
    // (specks while the view moved, Discord 11-12). No proxy triangle may touch both faces, and the shell's proxy folds over no
    // more than the single surface's does.
    Mesh base = makeBenchSphere(120000);
    const size_t nv = base.vertexCount();
    double edge = 0.0;
    for (const glm::uvec3& tri : base.triangles) edge += glm::distance(base.positions[tri.x], base.positions[tri.y]);
    edge /= double(base.triangleCount());
    const float thickness = float(edge) * 0.15f; // (a tenth of the grid cell and less)
    Mesh m;
    m.positions = base.positions;
    m.triangles = base.triangles;
    for (size_t v = 0; v < nv; ++v) {
        const glm::vec3 p = base.positions[v];
        m.positions.push_back(p - glm::normalize(p) * thickness);
    }
    for (const glm::uvec3& tri : base.triangles) m.triangles.push_back(glm::uvec3(tri.x, tri.z, tri.y) + glm::uvec3(uint32_t(nv)));
    m.recomputeAllNormals();
    base.recomputeAllNormals();
    // (Triangles of `mesh`'s proxies that mix the faces of a shell whose outer face is the vertices below `outerCount`, and those
    // facing against the radial direction a closed sphere's or a shell's faces have.)
    auto count = [](const Mesh& mesh, size_t outerCount, size_t& mixed, size_t& flipped, size_t& total) {
        UploadOrder order;
        order.build(mesh);
        std::vector<uint16_t> proxy;
        for (uint32_t c = 0; c < order.clusters().size(); ++c) {
            ClusterBounds b = clusterBounds(mesh, order, c);
            if (!clusterProxy(mesh, order, c, order.clusterTriangles(c) / 4, proxy, b)) continue;
            const auto& cl = order.clusters()[c];
            for (size_t i = 0; i < proxy.size(); i += 3) {
                uint32_t v[3];
                for (int k = 0; k < 3; ++k) v[k] = order.fromGpu()[cl.firstVertex + proxy[i + size_t(k)]];
                ++total;
                const bool outer = v[0] < outerCount;
                mixed += (v[1] < outerCount) != outer || (v[2] < outerCount) != outer;
                const glm::vec3 n = glm::cross(mesh.positions[v[1]] - mesh.positions[v[0]], mesh.positions[v[2]] - mesh.positions[v[0]]);
                const glm::vec3 centre = (mesh.positions[v[0]] + mesh.positions[v[1]] + mesh.positions[v[2]]) / 3.0f;
                flipped += (glm::dot(n, centre) > 0.0f) != outer;
            }
        }
    };
    size_t mixed = 0, flipped = 0, total = 0, bm = 0, bf = 0, bt = 0;
    count(m, nv, mixed, flipped, total);
    count(base, base.vertexCount(), bm, bf, bt);
    std::printf("  thin shell proxy: %zu triangles, %zu mixing the faces, %zu facing the wrong way (a single sphere's: %zu of %zu)\n",
                total, mixed, flipped, bf, bt);
    CHECK(total > 0);
    CHECK(mixed == 0);
    {
        UploadOrder order;
        order.build(m);
        const CoarseLevels L = buildCoarseLevels(m, order);
        size_t cellsMixing = 0, cells = L.levels[0].keys.size();
        for (uint32_t k = 0; k < cells; ++k) {
            bool outer = false, inner = false;
            for (uint32_t i = L.memberFirst[k]; i < L.memberFirst[k + 1]; ++i) (L.members[i] < nv ? outer : inner) = true;
            cellsMixing += outer && inner;
        }
        std::printf("  thin shell coarse level 0: %zu of %zu cells hold both faces\n", cellsMixing, cells);
        // No level a cluster keeps may have a triangle on a cell that holds both faces (at any level: through the parents).
        std::vector<uint8_t> faces(L.positions.size(), 0);
        for (size_t v = 0; v < m.vertexCount(); ++v)
            for (uint32_t k = L.vertexCell[v]; k != ~0u; k = L.parent[k]) faces[k] |= v < nv ? 1 : 2;
        size_t bad = 0, kept = 0;
        for (const CoarseLevels::Lod& lod : L.clusters)
            for (int level = 0; level < lod.levels; ++level, ++kept)
                for (uint32_t i = lod.first[level]; i < lod.first[level] + lod.count[level]; ++i) bad += faces[L.indices[i]] == 3;
        std::printf("  thin shell coarse levels kept: %zu, indices on a cell with both faces: %zu\n", kept, bad);
        CHECK(bad == 0);
    }
    CHECK(double(flipped) / double(total) <= 1.5 * double(bf) / double(bt) + 0.002);
}

namespace {

// Every cell point the mean of its vertices where they are now (the build's membership: a vertex's level-0 cell,
// then its parents up the levels), brute force over the whole mesh.
bool cellPointsAreMeans(const CoarseLevels& L, const Mesh& m, float& worst) {
    std::vector<glm::dvec3> sum(L.positions.size(), glm::dvec3(0.0));
    std::vector<uint32_t> n(L.positions.size(), 0);
    for (size_t v = 0; v < m.vertexCount(); ++v)
        for (uint32_t k = L.vertexCell[v]; k != ~0u; k = L.parent[k]) sum[k] += glm::dvec3(m.positions[v]), ++n[k];
    worst = 0.0f;
    for (size_t k = 0; k < sum.size(); ++k)
        if (n[k]) worst = std::max(worst, glm::distance(L.positions[k], glm::vec3(sum[k] / double(n[k]))));
    return worst < L.cell * 1e-4f;
}

Mesh detailedSphere(size_t triangles) {
    Mesh m = makeBenchSphere(triangles);
    for (size_t v = 0; v < m.vertexCount(); ++v) {
        const glm::vec3 p = m.positions[v];
        m.positions[v] = p * (1.0f + 0.02f * std::sin(p.x * 31.0f) * std::sin(p.z * 29.0f));
    }
    m.recomputeAllNormals();
    return m;
}

} // namespace

TEST(coarse_levels_closed_at_each_level_and_light) {
    // Coarse levels (buildCoarseLevels) on one grid per level for the whole mesh: with every cluster at one level the
    // surface stays closed (neighbours share their cells' points), each level lighter than the one before.
    Mesh m = detailedSphere(1000000);
    UploadOrder order;
    order.build(m);
    const CoarseLevels L = buildCoarseLevels(m, order);
    CHECK(L.clusters.size() == order.clusters().size());
    float worst = 0.0f;
    CHECK(cellPointsAreMeans(L, m, worst));
    size_t first = 0, coarsest = 0, minLevels = CoarseLevels::kMaxLevels;
    bool shrinking = true;
    for (const CoarseLevels::Lod& l : L.clusters) {
        minLevels = std::min(minLevels, size_t(l.levels));
        if (l.levels == 0) continue;
        first += l.count[0] / 3;
        coarsest += l.count[l.levels - 1] / 3;
        for (int k = 1; k < l.levels; ++k) shrinking = shrinking && l.count[k] <= l.count[k - 1] && l.error[k] >= l.error[k - 1];
    }
    std::printf("  coarse levels: %zu cells; level 0 %zu, coarsest %zu of %zu triangles; every cluster has %zu levels or more\n",
                L.positions.size(), first, coarsest, m.triangleCount(), minLevels);
    CHECK(shrinking);
    CHECK(minLevels >= 1);
    CHECK(first * 8 < m.triangleCount());
    // No cracks: every edge of the level's distinct triangles is shared by two of them or more (a cluster drops
    // the repeats of a triangle, so counting oriented edges exactly would be too strict).
    for (int level = 0; level < int(minLevels); ++level) {
        std::set<std::array<uint32_t, 3>> tris;
        for (const CoarseLevels::Lod& l : L.clusters)
            for (uint32_t i = l.first[level]; i < l.first[level] + l.count[level]; i += 3)
                tris.insert({L.indices[i], L.indices[i + 1], L.indices[i + 2]});
        std::map<std::pair<uint32_t, uint32_t>, int> edges;
        for (const auto& t : tris)
            for (int k = 0; k < 3; ++k) ++edges[std::minmax(t[size_t(k)], t[size_t((k + 1) % 3)])];
        size_t open = 0;
        for (const auto& [e, n] : edges) open += n < 2;
        if (open) std::printf("  level %d: %zu of %zu edges with one triangle\n", level, open, edges.size());
        CHECK(open == 0);
    }
}

TEST(coarse_level_pick_only_a_level_every_visible_cluster_has) {
    // The member's model (0.16.11, a figure after Quad Remesh at about 294k quads: 588k triangles, 144 clusters) while the view
    // moves: the budget is the governor's floor, 125k triangles. Its thin pieces (belts, visor, pads: 40 clusters) have no coarse
    // level past the first two or none at all. Drawn in full beside coarse neighbours they left cracks along every seam between
    // them (dark specks and lines in every orbit, 0.16.11 to 0.16.15); before that the pick was the coarsest level. A frame
    // draws one level for every visible cluster, or none. (A body cluster of 4096 triangles keeps about 290, 75, 20, 6 and 2.)
    constexpr uint32_t kNone = 30, kTwo = 10, kBody = 104;
    CoarseLevels L;
    L.levels.resize(CoarseLevels::kMaxLevels);
    L.clusters.resize(kNone + kTwo + kBody);
    std::vector<uint8_t> dirty(L.clusters.size(), 0);
    std::vector<uint32_t> all, capped, body;
    const uint32_t bodyCounts[CoarseLevels::kMaxLevels] = {290, 75, 20, 6, 2}, two[2] = {300, 80};
    for (uint32_t c = 0; c < L.clusters.size(); ++c) {
        all.push_back(c);
        if (c >= kNone) capped.push_back(c);
        if (c >= kNone + kTwo) body.push_back(c);
        CoarseLevels::Lod& lod = L.clusters[c];
        lod.levels = c < kNone ? 0 : c < kNone + kTwo ? 2 : CoarseLevels::kMaxLevels;
        for (int k = 0; k < lod.levels; ++k) lod.count[k] = (c < kNone + kTwo ? two[k] : bodyCounts[k]) * 3;
    }
    const auto total = [&](const std::vector<uint32_t>& visible, int level) {
        size_t sum = 0;
        for (uint32_t c : visible) sum += L.clusters[c].count[level] / 3;
        return sum;
    };
    constexpr size_t kBudget = 125000;
    // A visible cluster without a level: no coarse level at all (in full, or the motion proxy while the view moves).
    CHECK(coarsePickLevel(L, all, dirty, kBudget) == -1);
    CHECK(coarsePickLevel(L, all, dirty, 1) == -1);
    // The two-level pieces in view: their levels only, the cheaper of the two when neither fits.
    std::printf("  with the two-level pieces: level totals %zu %zu\n", total(capped, 0), total(capped, 1));
    CHECK(total(capped, 1) > 1);
    CHECK(coarsePickLevel(L, capped, dirty, 1) == 1);
    CHECK(coarsePickLevel(L, capped, dirty, total(capped, 0)) == 0);
    // The body alone: the finest that fits, as before.
    CHECK(coarsePickLevel(L, body, dirty, total(body, 0)) == 0);
    CHECK(coarsePickLevel(L, body, dirty, total(body, 2)) == 2);
    CHECK(coarsePickLevel(L, body, dirty, 1) == CoarseLevels::kMaxLevels - 1);
    // An edit waiting on a visible cluster: none.
    dirty[kNone + kTwo] = 1;
    CHECK(coarsePickLevel(L, body, dirty, 1) == -1);
    std::vector<uint32_t> none;
    CHECK(coarsePickLevel(L, none, dirty, 1) == -1);
}

namespace {

// The edges of a frame's triangles with one triangle (the clusters in full by their vertices, the coarse ones by their cells:
// a crack is an edge the triangles on its other side don't share). `pick` < 0: every cluster in full.
size_t frameOpenEdges(const Mesh& m, const UploadOrder& order, const CoarseLevels& L, int pick) {
    const uint32_t vbase = uint32_t(L.positions.size());
    std::map<std::pair<uint32_t, uint32_t>, int> edges;
    std::set<std::array<uint32_t, 3>> coarse;
    auto add = [&](uint32_t a, uint32_t b, uint32_t c) {
        ++edges[std::minmax(a, b)];
        ++edges[std::minmax(b, c)];
        ++edges[std::minmax(c, a)];
    };
    for (uint32_t c = 0; c < L.clusters.size(); ++c) {
        const CoarseLevels::Lod& lod = L.clusters[c];
        if (pick < 0 || lod.levels <= pick) {
            for (uint32_t i = 0; i < order.clusterTriangles(c); ++i) {
                const glm::uvec3 t = m.triangles[order.triangle(c, i)];
                add(vbase + t.x, vbase + t.y, vbase + t.z);
            }
        } else {
            for (uint32_t i = lod.first[pick]; i < lod.first[pick] + lod.count[pick]; i += 3)
                coarse.insert({L.indices[i], L.indices[i + 1], L.indices[i + 2]}); // (a cluster drops repeats: as the level test)
        }
    }
    for (const auto& t : coarse) add(t[0], t[1], t[2]);
    size_t open = 0;
    for (const auto& [e, n] : edges) open += n < 2;
    return open;
}

} // namespace

TEST(coarse_frame_has_no_cracks_beside_a_thin_shell) {
    // rand_gogh (0.16.11 to 0.16.15, Windows, a hazmat suit after a Quad Remesh, 2.8M triangles): dark specks and lines over the
    // model whenever the view moved, gone at rest. The suit's thin pieces (flaps, the visor's rim, folds pressed together) have
    // fewer coarse levels than the body: a cell holding both faces of a shell would put them on one point. Those clusters drew
    // in full beside coarse neighbours, and the seams between them opened: cracks, the inside and the background showing through
    // (reproduced on Windows, RTX 3060, with a slab thick at one end and paper-thin at the other). A sphere flattened to a sheet
    // over half of it stands in for the suit: whatever the budget, the frame's triangles close up (no edge with one triangle).
    Mesh m = detailedSphere(400000);
    for (glm::vec3& p : m.positions) {
        const float t = std::clamp((p.x + 0.3f) / 0.6f, 0.0f, 1.0f); // 0 at x <= -0.3 (round), 1 at x >= 0.3 (a sheet)
        p.z *= 1.0f - 0.985f * t;
    }
    m.recomputeAllNormals();
    UploadOrder order;
    order.build(m);
    const CoarseLevels L = buildCoarseLevels(m, order);
    CHECK(L.clusters.size() == order.clusters().size());
    int fewest = CoarseLevels::kMaxLevels, most = 0;
    for (const CoarseLevels::Lod& lod : L.clusters) fewest = std::min(fewest, lod.levels), most = std::max(most, lod.levels);
    std::printf("  flattened sphere: %zu clusters, levels from %d to %d\n", L.clusters.size(), fewest, most);
    CHECK(fewest < most); // (thin-shell clusters have fewer levels than the round part's)
    CHECK(frameOpenEdges(m, order, L, -1) == 0); // (closed in full)
    // What was drawn: a level the round half has, the sheet's clusters in full beside it.
    const size_t mixed = frameOpenEdges(m, order, L, most - 1);
    std::printf("  thin clusters in full beside coarse ones (the old draw): %zu edges with one triangle\n", mixed);
    CHECK(mixed > 0);
    std::vector<uint32_t> visible(L.clusters.size());
    for (uint32_t c = 0; c < visible.size(); ++c) visible[c] = c;
    const std::vector<uint8_t> dirty(L.clusters.size(), 0);
    for (size_t budget : {size_t(1), size_t(20000), size_t(100000), size_t(1) << 40}) {
        const int pick = coarsePickLevel(L, visible, dirty, budget);
        const size_t open = frameOpenEdges(m, order, L, pick);
        if (open) std::printf("  budget %zu: level %d, %zu edges with one triangle\n", budget, pick, open);
        CHECK(open == 0);
    }
    // The round part alone in view: its coarse levels (the draw is still light where it can be).
    std::vector<uint32_t> round;
    for (uint32_t c = 0; c < L.clusters.size(); ++c)
        if (L.clusters[c].levels == most) round.push_back(c);
    CHECK(!round.empty());
    CHECK(coarsePickLevel(L, round, dirty, 1) == most - 1);
}

TEST(view_budget_is_the_measured_one_not_the_brush_tier) {
    // rand_gogh, 0.16.11 to 0.16.14 (Windows): after a Quad Remesh his 2.8M-triangle Part flickered between a faceted look with
    // dark patches (its coarse levels) while he orbited and the smooth one at rest. His machine: RTX 2070 8 GB, 64 GB RAM,
    // 12 threads, 2,062M triangles/s measured: the Laptop profile (8 GB is under the Workstation's 16), whose brush budget is
    // 2M. The view drew the smaller of that and the measured view budget: 2M, 1M while the view moved, on a GPU that draws the
    // whole 7.9M scene in about 4 ms. The view budget is the measured one (Preferences > Performance "View budget").
    HardwareInfo h;
    h.glVendor = "NVIDIA Corporation";
    h.glRenderer = "NVIDIA GeForce RTX 2070/PCIe/SSE2";
    h.glVersion = "4.6.0 test";
    h.gpuKind = classifyGpu(h.glVendor, h.glRenderer);
    h.vramMB = 8192;
    h.ramMB = 65536;
    h.cpuThreads = 12;
    h.maxTextureSize = 16384;
    Calibration c;
    c.trianglesPerSecondM = 2062.0;
    c.uploadGBps = 2.4;
    c.dabMs = 1.03;
    c.dabVertices = 2500;
    c.memoryGBps = 13.5;
    c.runs = 5;
    c.durationMs = 2000;
    const HardwareProfile p = mapProfile(h, c);
    const TierConfig t = tierConfigFor(p, PowerSource::AC, 60);
    CHECK(t.tier == ProfileTier::Laptop);
    CHECK(t.activeTriangleBudget == 2'000'000);
    const uint64_t view = p.settings.renderTriangleBudget;
    const size_t part = 2'793'636;
    const size_t still = viewTriangleBudget(view, t.activeTriangleBudget, false, false);
    const size_t moving = viewTriangleBudget(view, t.activeTriangleBudget, false, true);
    std::printf("  RTX 2070 (Laptop profile): view budget %llu, frame budget %zu still, %zu moving (was %llu / %llu)\n",
                (unsigned long long)view, still, moving, (unsigned long long)std::min<uint64_t>(view, t.activeTriangleBudget),
                (unsigned long long)std::min<uint64_t>(view, t.activeTriangleBudget) / 2);
    CHECK(still == view);
    CHECK(moving == view / 2);
    CHECK(moving > part); // his Part orbits in full: no coarse levels, no flicker
    // A weak GPU keeps the coarse view while orbiting: an integrated Intel Xe measured at 400M triangles/s (Laptop profile too) gets
    // its own half-frame budget, about 3.3M, so the same Part still orbits coarse (1.7M moving).
    {
        HardwareInfo w = h;
        w.glVendor = "Intel";
        w.glRenderer = "Mesa Intel(R) Xe Graphics (TGL GT2)";
        w.gpuKind = classifyGpu(w.glVendor, w.glRenderer);
        w.vramMB = 0;
        w.ramMB = 16384;
        w.cpuThreads = 8;
        Calibration wc = c;
        wc.trianglesPerSecondM = 400.0;
        const HardwareProfile wp = mapProfile(w, wc);
        const TierConfig wt = tierConfigFor(wp, PowerSource::AC, 60);
        CHECK(wt.tier == ProfileTier::Laptop);
        const size_t wm = viewTriangleBudget(wp.settings.renderTriangleBudget, wt.activeTriangleBudget, false, true);
        std::printf("  Intel Xe (Laptop profile): view budget %llu, %zu moving\n", (unsigned long long)wp.settings.renderTriangleBudget, wm);
        CHECK(wm < part);
        CHECK(wm < 4'000'000);
        // Slower than 240M/s: the profile's floor, 2M, the brush tier's own: exactly as before.
        wc.trianglesPerSecondM = 150.0;
        const HardwareProfile slow = mapProfile(w, wc);
        CHECK(slow.settings.renderTriangleBudget == 2'000'000);
        CHECK(viewTriangleBudget(slow.settings.renderTriangleBudget, wt.activeTriangleBudget, false, true) == 1'000'000);
    }
    // The frame governor lowers the view budget when real frames are slow: that one is used, even under the tier's.
    CHECK(viewTriangleBudget(1'500'000, 2'000'000, false, false) == 1'500'000);
    // Not measured: the tier's.
    CHECK(viewTriangleBudget(0, 2'000'000, false, true) == 1'000'000);
    // Safe mode (a software renderer) keeps the smaller of the two, as before.
    CHECK(viewTriangleBudget(4'000'000, 500'000, true, false) == 500'000);
    CHECK(viewTriangleBudget(300'000, 500'000, true, false) == 300'000);
}

TEST(coarse_levels_follow_edits) {
    // After a stroke (some vertices pushed out), updateCoarseLevels moves the points of the cells those vertices are
    // in and of their cells up the levels: every cell point is again the mean of its vertices, everywhere; the
    // triangles stay as built (closed); updating again changes nothing.
    Mesh m = detailedSphere(300000);
    UploadOrder order;
    order.build(m);
    CoarseLevels L = buildCoarseLevels(m, order);
    const std::vector<glm::vec3> before(L.positions);
    const glm::vec3 centre = glm::normalize(glm::vec3(0.3f, 0.8f, 0.5f)) * glm::length(m.positions[0]);
    const float radius = glm::length(m.positions[0]) * 0.2f;
    std::vector<uint8_t> moved(m.vertexCount(), 0);
    for (size_t v = 0; v < m.vertexCount(); ++v) {
        const float d = glm::distance(m.positions[v], centre);
        if (d >= radius) continue;
        m.positions[v] += m.normals[v] * (radius * 0.08f * (1.0f - d / radius)); // (a clay-like push, over a cell)
        moved[v] = 1;
    }
    std::vector<uint32_t> dirty;
    for (uint32_t c = 0; c < order.clusters().size(); ++c) {
        const auto& cl = order.clusters()[c];
        for (uint32_t l = 0; l < cl.vertexCount; ++l)
            if (moved[order.fromGpu()[cl.firstVertex + l]]) {
                dirty.push_back(c);
                break;
            }
    }
    const auto start = std::chrono::steady_clock::now();
    const std::vector<uint32_t> changed = updateCoarseLevels(L, m, order, dirty);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    float worst = 0.0f;
    const bool means = cellPointsAreMeans(L, m, worst);
    size_t pointsMoved = 0;
    for (size_t k = 0; k < before.size(); ++k) pointsMoved += before[k] != L.positions[k];
    std::printf("  coarse update: %zu dirty clusters, %zu cells recomputed (%zu moved) in %.1f ms; worst point off by %g cells\n",
                dirty.size(), changed.size(), pointsMoved, ms, double(worst / L.cell));
    CHECK(!dirty.empty());
    CHECK(pointsMoved > 0);
    CHECK(means);
    const std::vector<glm::vec3> after(L.positions);
    updateCoarseLevels(L, m, order, dirty);
    CHECK(L.positions == after);
}

TEST(coarse_levels_carry_colour_and_mask) {
    // The cells carry their vertices' mean colour and mask (a coarse frame shows the paint as full detail does):
    // built with the colours, gained after a Fill, updated after a stroke over some clusters, dropped with them.
    Mesh m = detailedSphere(100000);
    UploadOrder order;
    order.build(m);
    const size_t nv = m.vertexCount();
    auto colourMeans = [&](const CoarseLevels& L) {
        if (L.colors.size() != L.positions.size() || L.mask.size() != L.positions.size()) return false;
        std::vector<glm::dvec3> sum(L.positions.size(), glm::dvec3(0.0));
        std::vector<double> msum(L.positions.size(), 0.0);
        std::vector<uint32_t> n(L.positions.size(), 0);
        for (size_t v = 0; v < nv; ++v)
            for (uint32_t k = L.vertexCell[v]; k != ~0u; k = L.parent[k]) sum[k] += glm::dvec3(m.colors[v]), msum[k] += m.mask[v], ++n[k];
        float worst = 0.0f;
        for (size_t k = 0; k < sum.size(); ++k)
            if (n[k])
                worst = std::max({worst, glm::distance(L.colors[k], glm::vec3(sum[k] / double(n[k]))),
                                  std::abs(L.mask[k] - float(msum[k] / double(n[k])))});
        return worst < 1e-4f;
    };
    CoarseLevels L = buildCoarseLevels(m, order);
    CHECK(L.colors.empty() && L.mask.empty() && coarseAttributesMatch(L, m));
    // A Fill (colours and a mask appear): no longer matching; any update recomputes every cell's.
    m.colors.assign(nv, glm::vec3(0.1f, 0.6f, 0.2f));
    m.mask.assign(nv, 0.0f);
    for (size_t v = 0; v < nv; ++v) m.mask[v] = m.positions[v].y > 0.0f ? 1.0f : 0.0f;
    CHECK(!coarseAttributesMatch(L, m));
    updateCoarseLevels(L, m, order, {0u});
    CHECK(coarseAttributesMatch(L, m));
    CHECK(colourMeans(L));
    // A red stroke over a few clusters: their cells (and up) follow.
    std::vector<uint32_t> dirty;
    for (uint32_t c = 0; c < order.clusters().size(); c += 7) {
        dirty.push_back(c);
        const auto& cl = order.clusters()[c];
        for (uint32_t l = 0; l < cl.vertexCount; ++l) m.colors[order.fromGpu()[cl.firstVertex + l]] = glm::vec3(0.9f, 0.05f, 0.05f);
    }
    updateCoarseLevels(L, m, order, dirty);
    CHECK(colourMeans(L));
    // Built with them, the same.
    CHECK(colourMeans(buildCoarseLevels(m, order)));
    // Cleared: gone.
    m.colors.clear();
    m.mask.clear();
    updateCoarseLevels(L, m, order, {0u});
    CHECK(L.colors.empty() && L.mask.empty());
}

TEST(coarse_still_frame_estimate_survives_a_slow_frame) {
    // #151: a paint layer added on a 4.28M-triangle top level left the mesh on its coarse level at rest until a
    // restart. The frame that added it spent ~400 ms on the CPU (the layer, the upload, the coarse levels) while the
    // GPU timer, which brackets the whole frame, waited: 400 ms over 4.28M triangles put the full-detail still frame
    // past its 100 ms budget, and coarse frames never measure the full mesh again.
    const uint64_t top = 4279936;
    double e = 0.0;
    for (int i = 0; i < 10; ++i) e = nextGpuMsPerTriangle(e, 6.0, 0.5, top); // a 3080 Ti class GPU: ~6 ms a frame
    const double settled = e;
    CHECK(double(top) * settled < 10.0);
    // The slow frame, a few times over (the add, then the coarse levels catching up): the CPU's part isn't counted.
    for (int i = 0; i < 4; ++i) e = nextGpuMsPerTriangle(e, 420.0, 410.0, top);
    CHECK(double(top) * e < 100.0);
    CHECK(e < 1.5 * settled);
    // A spike inside the draw itself (a first draw linking its shaders): one frame moves it by at most 1.6 times.
    e = nextGpuMsPerTriangle(settled, 2000.0, 0.5, top);
    CHECK(e <= 1.6 * settled * 1.0001);
    CHECK(double(top) * e < 100.0);
    // A GPU that really is that slow still gets there after a few frames.
    e = settled;
    for (int i = 0; i < 30; ++i) e = nextGpuMsPerTriangle(e, 300.0, 0.5, top);
    CHECK(double(top) * e > 100.0);
    // Frames too small to say, or with no GPU time left after the CPU's, leave it alone.
    CHECK(nextGpuMsPerTriangle(settled, 50.0, 0.5, 100000) == settled);
    CHECK(nextGpuMsPerTriangle(settled, 50.0, 60.0, top) == settled);
    CHECK(nextGpuMsPerTriangle(0.0, 6.0, 0.5, top) > 0.0);
}

TEST(coarse_levels_not_drawn_for_a_stroke_with_the_view_still) {
    // gh#184 (a 10.34M-triangle head, Sharp Crease): creases beside the brush faded out and back in as each stroke
    // began. Every frame from the pen going down to the stroke's first upload drew the whole mesh coarse; on a mesh
    // that size the dabs go to the stroke thread, so that took frames (over a second after an undo).
    CoarseFrame rest;
    rest.stillSeconds = 2.0;
    rest.fullFrameMs = 20.0;
    CHECK(coarseDraw(rest) == CoarseDraw::Full);
    CoarseFrame stroke = rest;
    stroke.stroking = true;
    CHECK(coarseDraw(stroke) == CoarseDraw::Full); // was Coarse
    // A stroke decides exactly as rest does: a full frame too slow for the still budget stays coarse ("Preview
    // detail") either way, and a view that only just stopped waits for kStillDelay.
    for (const bool stroking : {false, true}) {
        CoarseFrame f = rest;
        f.stroking = stroking;
        f.fullFrameMs = 150.0;
        CHECK(coarseDraw(f) == CoarseDraw::Preview);
        f.fullFrameMs = 20.0;
        f.stillSeconds = 0.05;
        CHECK(coarseDraw(f) == CoarseDraw::UntilStill);
        // The view moving is what coarse levels are for, stroke or not.
        f.moving = true;
        f.stillSeconds = 0.0;
        CHECK(coarseDraw(f) == CoarseDraw::Coarse);
    }
}

// A mesh shader variant a driver won't build falls back to a simpler one instead of leaving the mesh undrawn.
// (Feature bits as in Renderer.h: paint 1, per-triangle data 2, texture 4, normal map 8, flat 16, micro 32, ghost 64, PBR 128.)
TEST(mesh_shader_fallback_walks_down_to_a_plain_variant) {
    int f = 1 | 2 | 4 | 8 | 16 | 64 | 128; // every bit a view can ask for
    std::vector<int> seen{f};
    for (int next = Renderer::simplerMeshFeatures(f); next != f; f = next, next = Renderer::simplerMeshFeatures(f))
        seen.push_back(next);
    CHECK(seen.size() == 7);    // six drops, each removing one bit
    CHECK(f == 1);              // what the start-up check already built (paint) is where it ends
    CHECK(seen[1] == (seen[0] & ~64) && seen[2] == (seen[1] & ~128)); // ghost first, then PBR
    CHECK(Renderer::simplerMeshFeatures(0) == 0);
    CHECK(Renderer::simplerMeshFeatures(32) == 32);                 // a micro level with nothing to drop
    CHECK(Renderer::simplerMeshFeatures(32 | 16 | 128) == (32 | 16)); // micro keeps its own bits, drops PBR first
}

// How many points a stroke would move, send and draw if it stayed on a coarse level (SF_HEAVY_FILE: a big project; SF_HEAVY_REACH:
// the vertices one dab reaches, 3.6 million by default = a 240 px dab on the 28M triangle scan). Per level: the points one dab
// reaches, their size on screen at 240 px a radius, the time to move and pack them, and the pop: after ten overlapping dabs, how far
// the cell points moved by the brush lie from the means of their vertices moved by it. Each side takes the dab's plane from its own
// points (falloff-weighted; the cells also by their vertex counts) and keeps the normals from before the stroke.
TEST(nightly_coarse_points_per_dab) {
    const char* path = std::getenv("SF_HEAVY_FILE");
    if (!path || !*path) {
        std::printf("  skipped: SF_HEAVY_FILE not set\n");
        return;
    }
    const auto ms = [](std::chrono::steady_clock::time_point t0) {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    };
    Document doc;
    std::string error;
    CHECK(loadProject(path, doc, error));
    const Mesh& m = doc.mesh;
    const size_t nv = m.vertexCount();
    if (nv == 0 || m.normals.size() != nv) {
        CHECK(false);
        return;
    }
    const char* want = std::getenv("SF_HEAVY_REACH");
    const size_t reach = std::min(nv - 1, want && std::atoll(want) > 0 ? size_t(std::atoll(want)) : size_t(3'600'000));
    UploadOrder order;
    order.build(m);
    auto t0 = std::chrono::steady_clock::now();
    const CoarseLevels L = buildCoarseLevels(m, order);
    std::printf("  %zu vertices, %zu triangles, %zu clusters; levels built in %.0f ms\n", nv, m.triangleCount(), L.clusters.size(), ms(t0));
    CHECK(!L.levels.empty() && L.vertexCell.size() == nv);
    if (L.levels.empty() || L.vertexCell.size() != nv) return;
    const int levels = int(L.levels.size());
    for (int l = 0; l < levels; ++l) {
        size_t triangles = 0, without = 0;
        for (const CoarseLevels::Lod& c : L.clusters) {
            if (c.levels > l) triangles += c.count[l] / 3;
            else ++without;
        }
        std::printf("  level %d: %zu points, %zu triangles, %zu clusters without it\n", l, L.levels[size_t(l)].keys.size(), triangles, without);
    }
    AABB box;
    for (const glm::vec3& p : m.positions) box.expand(p);
    const PositionGrid grid = PositionGrid::around(box);
    constexpr int kSpots = 9, kDabs = 10;
    std::vector<float> distance(nv);
    for (int spot = 0; spot < kSpots; ++spot) {
        const uint32_t start = uint32_t(nv / size_t(kSpots) * size_t(spot) + nv / size_t(2 * kSpots));
        poolFor(nv, [&](size_t a, size_t b) {
            for (size_t v = a; v < b; ++v) distance[v] = glm::distance(m.positions[v], m.positions[start]);
        });
        std::nth_element(distance.begin(), distance.begin() + std::ptrdiff_t(reach), distance.end());
        const float radius = distance[reach], px = radius / 240.0f;
        std::printf("  spot %d: radius %.4f, %zu vertices\n", spot, double(radius), reach);
        // The stroke's dabs: 0.15 of the radius apart along the surface, each on the vertex nearest to it.
        glm::vec3 along, across;
        PlaneKernel::tangents(m.normals[start], along, across);
        std::vector<glm::vec3> centres{m.positions[start]};
        for (int d = 1; d < kDabs; ++d) {
            const glm::vec3 aim = centres.back() + along * (0.15f * radius);
            uint32_t best = start;
            float bestDistance = glm::distance(m.positions[start], aim);
            for (size_t v = 0; v < nv; ++v)
                if (const float x = glm::distance(m.positions[v], aim); x < bestDistance) bestDistance = x, best = uint32_t(v);
            centres.push_back(m.positions[best]);
        }
        const auto dab = [&](BrushType type, const glm::vec3& centre, std::span<glm::vec3> points, std::span<const glm::vec3> normals,
                             const uint32_t* weight) {
            PlaneKernel k;
            k.type = type;
            k.center = centre;
            k.r = radius;
            glm::dvec3 normalSum(0.0), centreSum(0.0);
            double total = 0.0;
            for (size_t i = 0; i < points.size(); ++i) {
                if (!k.reaches(points[i])) continue;
                const double w = double(brushFalloff(glm::distance(points[i], centre), radius, 0.0f)) * (weight ? double(weight[i]) : 1.0);
                normalSum += glm::dvec3(normals[i]) * w, centreSum += glm::dvec3(points[i]) * w, total += w;
            }
            if (!(total > 0.0) || !(glm::length(normalSum) > 0.0)) return k;
            k.areaNormal = glm::vec3(glm::normalize(normalSum));
            k.areaCenter = glm::vec3(centreSum / total);
            poolFor(points.size(), [&](size_t a, size_t b) {
                for (size_t i = a; i < b; ++i)
                    if (k.reaches(points[i])) points[i] += k.offset(points[i]);
            });
            return k;
        };
        for (const BrushType type : {BrushType::Standard, BrushType::Clay}) {
            std::vector<glm::vec3> exact(m.positions);
            for (const glm::vec3& c : centres) dab(type, c, exact, m.normals, nullptr);
            std::vector<glm::dvec3> mean(L.positions.size(), glm::dvec3(0.0)); // (sums, then divided by the weights)
            for (size_t v = 0; v < nv; ++v) mean[L.vertexCell[v]] += glm::dvec3(exact[v]);
            for (int l = 0; l + 1 < levels; ++l)
                for (size_t c = L.levels[size_t(l)].base, end = c + L.levels[size_t(l)].keys.size(); c < end; ++c)
                    if (L.parent[c] != ~0u) mean[L.parent[c]] += mean[c];
            for (int l = 0; l < levels; ++l) {
                const size_t base = L.levels[size_t(l)].base, count = L.levels[size_t(l)].keys.size();
                const std::span<const glm::vec3> before(L.positions.data() + base, count), normals(L.normals.data() + base, count);
                std::vector<glm::vec3> preview(before.begin(), before.end());
                PlaneKernel last;
                for (const glm::vec3& c : centres) last = dab(type, c, preview, normals, L.weight.data() + base);
                std::vector<float> off;
                double highest = 0.0;
                for (size_t i = 0; i < count; ++i) {
                    const uint32_t w = L.weight[base + i];
                    const glm::vec3 to = w ? glm::vec3(mean[base + i] / double(w)) : before[i];
                    if (to == before[i] && preview[i] == before[i]) continue;
                    highest = std::max(highest, double(glm::distance(to, before[i]) / px));
                    if (glm::distance(to, before[i]) > 1e-3f * px || preview[i] != before[i]) off.push_back(glm::distance(to, preview[i]) / px);
                }
                std::sort(off.begin(), off.end());
                // One more dab as the stroke would do it, timed: every point of the level tested, those in reach moved and packed.
                std::vector<PackedVertex> packed(count);
                t0 = std::chrono::steady_clock::now();
                poolFor(count, [&](size_t a, size_t b) {
                    for (size_t i = a; i < b; ++i)
                        if (last.reaches(preview[i])) packVertex(grid, preview[i] + last.offset(preview[i]), normals[i], 0.0f, packed[i]);
                });
                const double work = ms(t0);
                const size_t points = size_t(std::count_if(preview.begin(), preview.end(), [&](const glm::vec3& p) { return last.reaches(p); }));
                CHECK(points > 0 && !off.empty());
                if (off.empty()) continue;
                std::printf("    %s level %d: a dab %zu points = %.2f MB, cell %.2f px, move + pack %.2f ms; pop p50 %.3f p99 %.3f max %.3f px (stroke up to %.1f px high)\n",
                            type == BrushType::Clay ? "Clay" : "Standard", l, points, double(points * sizeof(PackedVertex)) / 1e6,
                            double(L.cell) * double(1 << l) / double(px), work, double(off[off.size() / 2]), double(off[off.size() * 99 / 100]),
                            double(off.back()), highest);
            }
        }
    }
}
