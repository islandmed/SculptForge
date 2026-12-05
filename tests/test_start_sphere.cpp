// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The ball every new scene starts with is a quad sphere (#212: the triangle icosphere spiked when sculpted):
// even quads, a closed manifold, a vertex line on X = 0 for symmetry, about as many vertices as the icosphere it
// replaced. new_sphere subdivisions=N still makes the icosphere. Dynamic topology, Voxel Remesh, Quad Remesh,
// Subdivide and symmetric strokes all work on it.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Primitives.h"
#include "core/QRemesh.h"
#include "core/StarterMeshes.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

using namespace sf;

namespace {

bool closedManifold(const Mesh& m) {
    std::map<std::pair<uint32_t, uint32_t>, int> directed;
    for (const glm::uvec3& t : m.triangles)
        for (int c = 0; c < 3; ++c) ++directed[{t[c], t[(c + 1) % 3]}];
    for (const auto& [e, n] : directed)
        if (n != 1 || directed.count({e.second, e.first}) != 1) return false;
    return true;
}

bool finite(const Mesh& m) {
    for (const glm::vec3& p : m.positions)
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return false;
    return true;
}

float maxRadiusError(const Mesh& m) {
    float e = 0.0f;
    for (const glm::vec3& p : m.positions) e = std::max(e, std::fabs(glm::length(p) - 1.0f));
    return e;
}

Document startDoc(CommandRegistry& reg) {
    Document d;
    CHECK(reg.execute(d, "new_sphere", {{"quad", true}}).ok);
    return d;
}

} // namespace

TEST(start_sphere_is_a_quad_sphere_near_the_old_vertex_count) {
    CommandRegistry reg;
    Document d = startDoc(reg);
    const size_t nv = d.mesh.vertexCount();
    std::printf("  start sphere: %zu vertices, %zu triangles (icosphere level 6 was 40962 / 81920)\n", nv, d.mesh.triangleCount());
    CHECK(nv == size_t(6 * kStartSphereCells * kStartSphereCells + 2));
    CHECK(nv > 40000 && nv < 42000);
    CHECK(d.mesh.triangleCount() == 12 * size_t(kStartSphereCells) * kStartSphereCells);
    CHECK(closedManifold(d.mesh));
    CHECK(maxRadiusError(d.mesh) < 1e-4f);
    // Every quad is paired (two triangles of one quad), none of the sphere is triangles-only.
    size_t quads = 0;
    for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) {
        glm::uvec4 f;
        quads += d.mesh.exportFace(t, f) == 4 ? 1 : 0;
    }
    CHECK(quads > 0);
}

TEST(start_sphere_has_a_vertex_line_on_the_mirror_seam) {
    CommandRegistry reg;
    Document d = startDoc(reg);
    size_t onSeam = 0;
    for (const glm::vec3& p : d.mesh.positions) {
        if (std::fabs(p.x) < 1e-6f) ++onSeam;
    }
    CHECK(onSeam >= size_t(4 * kStartSphereCells));
    // The vertex set is X-symmetric.
    std::map<std::tuple<int, int, int>, int> key;
    auto q = [](const glm::vec3& p) { return std::make_tuple(int(std::lround(p.x * 1e4f)), int(std::lround(p.y * 1e4f)), int(std::lround(p.z * 1e4f))); };
    for (const glm::vec3& p : d.mesh.positions) ++key[q(p)];
    for (const glm::vec3& p : d.mesh.positions) CHECK(key.count(q({-p.x, p.y, p.z})) == 1);
}

TEST(start_sphere_subdivisions_still_make_the_icosphere) {
    CommandRegistry reg;
    Document d;
    CHECK(reg.execute(d, "new_sphere", {{"subdivisions", 3.0}}).ok);
    CHECK(d.mesh.triangleCount() == 1280);
    CHECK(reg.execute(d, "new_sphere", {{"subdivisions", 6.0}}).ok);
    CHECK(d.mesh.triangleCount() == 81920);
    CHECK(reg.execute(d, "new_sphere").ok && d.mesh.triangleCount() == 81920); // the default is the icosphere again (0.15.2)
    CHECK(reg.execute(d, "new_sphere", {{"quad", true}}).ok && d.mesh.triangleCount() == 80688);
}

TEST(start_sphere_survives_subdivide_remesh_qremesh_and_symmetric_strokes) {
    CommandRegistry reg;
    {
        Document d = startDoc(reg);
        CHECK(reg.execute(d, "stroke", {{"points", std::string("0.1,0.3,1.2 0.6,0.3,1.2")}, {"brush", std::string("Clay")},
                                        {"radius", 0.3}, {"strength", 1.0}, {"symmetry", std::string("x")}})
                  .ok);
        CHECK(finite(d.mesh) && closedManifold(d.mesh));
        // The mirrored half moved the same: almost every vertex has an X-mirror partner within 1e-3 (spatial hash, cell 0.01).
        auto cell = [](float v) { return int(std::floor(v * 100.0f)); };
        std::map<std::tuple<int, int, int>, std::vector<glm::vec3>> grid;
        for (const glm::vec3& p : d.mesh.positions) grid[{cell(p.x), cell(p.y), cell(p.z)}].push_back(p);
        size_t unmatched = 0;
        for (const glm::vec3& p : d.mesh.positions) {
            const glm::vec3 m{-p.x, p.y, p.z};
            bool found = false;
            for (int dx = -1; dx <= 1 && !found; ++dx)
                for (int dy = -1; dy <= 1 && !found; ++dy)
                    for (int dz = -1; dz <= 1 && !found; ++dz) {
                        auto it = grid.find({cell(m.x) + dx, cell(m.y) + dy, cell(m.z) + dz});
                        if (it != grid.end())
                            for (const glm::vec3& o : it->second) found = found || glm::length(o - m) < 1e-3f;
                    }
            unmatched += found ? 0 : 1;
        }
        std::printf("  symmetric stroke: %zu of %zu vertices without a mirror partner\n", unmatched, d.mesh.vertexCount());
        // (Overlapping mirrored dabs near the seam differ a little by order on any mesh: the icosphere left 200 of
        // 40,962 here, this ball 108 of 40,346.)
        CHECK(unmatched < d.mesh.vertexCount() / 200);
    }
    {
        Document d = startDoc(reg);
        const size_t before = d.mesh.triangleCount();
        CHECK(reg.execute(d, "subdivide", {{"levels", 1.0}}).ok);
        CHECK(d.mesh.triangleCount() == before * 4 && closedManifold(d.mesh) && finite(d.mesh));
    }
    {
        Document d = startDoc(reg);
        CHECK(reg.execute(d, "remesh", {{"resolution", 96.0}}).ok);
        CHECK(d.mesh.triangleCount() > 1000 && closedManifold(d.mesh) && finite(d.mesh));
    }
    {
        Document d = startDoc(reg);
        CHECK(reg.execute(d, "qremesh", {{"target", 2000.0}}).ok);
        CHECK(d.mesh.triangleCount() > 1000 && closedManifold(d.mesh) && finite(d.mesh));
    }
}

TEST(start_sphere_takes_dynamic_topology_strokes) {
    CommandRegistry reg;
    Document d = startDoc(reg);
    CHECK(reg.execute(d, "dyntopo", {{"enabled", true}}).ok);
    CHECK(reg.execute(d, "stroke", {{"points", std::string("-0.4,0.2,1.2 0.4,0.2,1.2")}, {"brush", std::string("Standard")},
                                    {"radius", 0.25}, {"strength", 1.0}, {"symmetry", std::string("x")}})
              .ok);
    CHECK(finite(d.mesh) && closedManifold(d.mesh));
}

TEST(start_sphere_quad_remesh_stays_closed_in_every_setting) {
    // 0.15.1 report (Fenix): Quad Remesh of a quad sphere tore along a line. Default settings, symmetry, face groups
    // and the legacy method must all leave a closed manifold.
    CommandRegistry reg;
    struct Case {
        const char* name;
        Args args;
    };
    const std::vector<Case> cases{
        {"default", {}},
        {"target 5000 + x symmetry", {{"target", 5000.0}, {"symmetry", std::string("x")}}},
        {"follow face groups", {{"keep_groups", true}}},
        {"no hard edges", {{"detect_edges", false}}},
        {"legacy", {{"method", std::string("legacy")}, {"target", 3000.0}}},
        {"keep original", {{"keep_original", true}}},
    };
    for (const Case& c : cases) {
        Document d = startDoc(reg);
        const CommandResult r = reg.execute(d, "qremesh", c.args);
        std::printf("  qremesh %s: ok=%d, %zu triangles, closed manifold %d\n", c.name, int(r.ok), d.mesh.triangleCount(),
                    int(closedManifold(d.mesh)));
        CHECK(r.ok);
        CHECK(finite(d.mesh) && closedManifold(d.mesh));
    }
}

TEST(start_sphere_quad_remesh_quality_matches_the_icosphere) {
    // Fenix 12-01 (0.15.1): a chain of triangles and poles after Quad Remesh. Not reproduced on the fresh ball: all quads,
    // a few poles, as for the icosphere (12 poles at 5000 quads against 8; at 20,000 and 40,000 the two are alike).
    CommandRegistry reg;
    Document d = startDoc(reg);
    CHECK(reg.execute(d, "qremesh", {{"target", 5000.0}}).ok);
    const QuadQuality q = quadQuality(d.mesh);
    std::printf("  quad sphere -> qremesh 5000: %zu quads %zu triangles, %zu poles\n", q.quads, q.triangles, q.poles);
    CHECK(q.triangles == 0 && q.quads > 4000 && q.quads < 6000);
    CHECK(q.poles >= 8 && q.poles <= 24);
    CHECK(q.angleDeviation < 8.0f);
}

TEST(start_sphere_move_without_symmetry_moves_one_side_only) {
    // Fenix 12-01: a Move drag with X/Y/Z/R off showed a mirrored ridge on the new ball.
    CommandRegistry reg;
    for (const char* kind : {"quad", "icosphere"}) {
        Document d;
        CHECK(reg.execute(d, "new_sphere", kind[0] == 'q' ? Args{} : Args{{"subdivisions", 6.0}}).ok);
        const Mesh before = d.mesh;
        CHECK(reg.execute(d, "stroke", {{"points", std::string("0.5,0.3,1.0 0.7,0.5,1.4")}, {"brush", std::string("Move")}, {"radius", 0.35},
                                        {"strength", 1.0}})
                  .ok);
        size_t movedPos = 0, movedNeg = 0;
        for (size_t i = 0; i < before.positions.size(); ++i)
            if (glm::length(d.mesh.positions[i] - before.positions[i]) > 1e-5f) (before.positions[i].x > 0 ? movedPos : movedNeg)++;
        std::printf("  %s sphere, Move at +X, symmetry off: moved %zu on +X, %zu on -X\n", kind, movedPos, movedNeg);
        CHECK(movedPos > 0 && movedNeg == 0);
    }
}

namespace {

// Adjacent faces turned against each other (normals more than 120 degrees apart) over an edge they share.
size_t countFolds(const Mesh& m) {
    std::vector<glm::vec3> n;
    std::map<std::pair<uint32_t, uint32_t>, std::vector<size_t>> sharing;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        glm::uvec4 f;
        const int k = m.exportFace(t, f);
        glm::vec3 sum(0.0f);
        for (int i = 0; i < k; ++i) {
            const glm::vec3 a = m.positions[f[i]], b = m.positions[f[(i + 1) % k]];
            sum += glm::cross(a, b);
            sharing[{std::min(f[i], f[(i + 1) % k]), std::max(f[i], f[(i + 1) % k])}].push_back(n.size());
        }
        n.push_back(glm::normalize(sum));
    }
    size_t folds = 0;
    for (const auto& [e, faces] : sharing)
        if (faces.size() == 2 && glm::dot(n[faces[0]], n[faces[1]]) < -0.5f) ++folds;
    return folds;
}

} // namespace

TEST(start_sphere_invariant_x_symmetry_quad_remesh_does_not_tear) {
    // 0.15.1 (Fenix): new scene (X symmetry is on by default) -> Quad Remesh left a chain of poles and quads 30x the usual
    // edge along the mirror seam, seam vertices pulled inside the ball (21% off the sculpt at 5000 quads, 4% at 10000).
    CommandRegistry reg;
    for (const double target : {2000.0, 5000.0, 10000.0, 20000.0}) {
        Document d;
        d.setMesh(makeStartSphere(), "Sphere"); // (the quad sphere, whatever new_sphere makes)
        const Mesh source = d.mesh;
        CHECK(reg.execute(d, "qremesh", {{"target", target}, {"symmetry", std::string("x")}}).ok);
        const QuadQuality q = quadQuality(d.mesh, &source);
        std::vector<float> len;
        float longest = 0.0f;
        for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) {
            glm::uvec4 f;
            const int n = d.mesh.exportFace(t, f);
            for (int k = 0; k < n; ++k) {
                const float l = glm::length(d.mesh.positions[f[k]] - d.mesh.positions[f[(k + 1) % n]]);
                len.push_back(l);
                longest = std::max(longest, l);
            }
        }
        std::nth_element(len.begin(), len.begin() + std::ptrdiff_t(len.size() / 2), len.end());
        const size_t folds = countFolds(d.mesh);
        std::printf("  target %.0f + X symmetry: %zu quads, %zu poles, hausdorff %.3f%%, longest edge %.1fx the median, %zu folds\n", target,
                    q.quads, q.poles, double(q.hausdorff), double(longest / len[len.size() / 2]), folds);
        CHECK(q.triangles == 0);
        CHECK(q.hausdorff < 0.5f);
        CHECK(longest < 10.0f * len[len.size() / 2]);
        CHECK(folds <= 4); // (0.15.1 at 10000 and 20000: 18 and 37 folds, seam vertices up to 16% off)
        // The seam must not collect poles: the band keeps the sphere's eight at 2k-10k, and
        // 20k stays far below the 427 it had before (48 with the band).
        CHECK(q.poles <= size_t(target >= 20000.0 ? 60 : 16));
        CHECK(closedManifold(d.mesh));
    }
}

TEST(start_sphere_invariant_x_symmetry_quad_remesh_keeps_the_head_on_quad_remesh_2) {
    // The starter head (open at the neck) with X symmetry: the half's outside walks about 165 edges along the plane, and the
    // lattice walk that cut it at 64 left a piece that was not closed. Its leftover became a triangle from chin to neck 22x the
    // usual edge, the tear check handed the head to the legacy method (408 poles at 5000 quads against 53 without symmetry, 20
    // folds at 10000). The head stays on Quad Remesh 2, near the plain run's poles, with no more folds than the torn result had.
    const StarterMesh* head = findStarterMesh("human-head");
    CHECK(head != nullptr);
    if (!head) return;
    Document d;
    std::string err;
    CHECK(loadStarterMesh(*head, d, -1, err));
    const Mesh source = d.mesh;
    for (const int target : {5000, 10000}) {
        QRemeshOptions o;
        o.targetQuads = target;
        o.symmetryAxis = 0;
        Mesh sym;
        QRemeshStats st;
        CHECK(qremesh(source, o, sym, err, {}, &st));
        o.symmetryAxis = -1;
        Mesh plain;
        QRemeshStats pst;
        CHECK(qremesh(source, o, plain, err, {}, &pst));
        std::vector<float> len;
        float longest = 0.0f;
        for (uint32_t t = 0; t < sym.triangleCount(); ++t) {
            glm::uvec4 f;
            const int n = sym.exportFace(t, f);
            for (int k = 0; k < n; ++k) {
                const float l = glm::length(sym.positions[f[k]] - sym.positions[f[(k + 1) % n]]);
                len.push_back(l);
                longest = std::max(longest, l);
            }
        }
        std::nth_element(len.begin(), len.begin() + std::ptrdiff_t(len.size() / 2), len.end());
        const size_t folds = countFolds(sym);
        std::printf("  head, target %d + X symmetry: %zu quads, %zu poles (plain %zu), hausdorff %.3f%%, longest edge %.1fx the median, %zu folds (plain %zu), "
                    "fallback pieces %zu\n",
                    target, st.quads, st.quality.poles, pst.quality.poles, double(st.quality.hausdorff), double(longest / len[len.size() / 2]), folds,
                    countFolds(plain), st.fallbackPieces);
        CHECK(st.fallbackPieces == 0);
        CHECK(st.triangles == 0);
        CHECK(st.quality.hausdorff <= pst.quality.hausdorff + 0.1f); // (the head's eyes and mouth sit inside it: 0.78% without symmetry too)
        CHECK(longest < 5.0f * len[len.size() / 2]);
        CHECK(st.quality.poles <= pst.quality.poles + pst.quality.poles / 2 + 10);
        CHECK(folds <= (target == 5000 ? 19u : 16u)); // (main's torn Quad Remesh 2 result: 19 at 5000, 16 at 10000)
    }
}

TEST(start_sphere_invariant_plain_quad_remesh_keeps_quad_remesh_2) {
    // The tear check runs for symmetric remeshes only: a plain, Size Variation 1 remesh of the quad sphere stays on
    // Quad Remesh 2 (no piece handed to the legacy method).
    for (const double target : {5000.0, 20000.0}) {
        Mesh source = makeStartSphere();
        QRemeshOptions o;
        o.targetQuads = int(target);
        o.adaptive = 1.0f;
        Mesh out;
        QRemeshStats st;
        std::string err;
        CHECK(qremesh(source, o, out, err, {}, &st));
        std::printf("  target %.0f, Size Variation 1, no symmetry: %zu quads, fallback pieces %zu\n", target, st.quads, st.fallbackPieces);
        CHECK(st.fallbackPieces == 0);
        CHECK(st.triangles == 0);
    }
}

TEST(start_sphere_invariant_starter_heads_keep_quad_remesh_2_with_x_symmetry) {
    // The tear check (a quad edge over 30x the median) must not catch the heads: their Quad Remesh 2 layouts with X symmetry
    // have quads 10.6x (base cage) to 22x (level 3) the median edge and stay there (a 10x or 20x check sent them to the
    // legacy method: ragged eye openings, a flipped nostril facet, 44 folds; artist-qa 12-01).
    CommandRegistry reg;
    struct Head {
        const char* command;
        Args args;
    };
    const std::vector<Head> heads{{"new_head", {}},
                                  {"new_starter_mesh", {{"name", std::string("human-head")}, {"levels", 0.0}}},
                                  {"new_starter_mesh", {{"name", std::string("human-head")}}}};
    for (const Head& h : heads) {
        Document d;
        CHECK(reg.execute(d, h.command, h.args).ok);
        const Mesh source = d.mesh;
        QRemeshOptions o;
        o.targetQuads = 5000;
        o.symmetryAxis = 0;
        Mesh out;
        QRemeshStats st;
        std::string err;
        CHECK(qremesh(source, o, out, err, {}, &st));
        std::printf("  %s: %zu triangles, X symmetry, 5000: %zu quads, symmetry used %d, fallback pieces %zu\n", h.command,
                    source.triangleCount(), st.quads, int(st.symmetryUsed), st.fallbackPieces);
        CHECK(st.fallbackPieces == 0);
    }
}
