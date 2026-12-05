// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Find Problems > Holes > Fix on an imported-style scene (member Fenix, 0.15.0: Fix all fixed the rest, 2103 holes stayed open and the
// Holes row's Fix changed nothing): several pieces with many small open boundaries, some pinched to each other at a point, some along
// non-manifold edges, cracks left by T-junctions and seams where the points were doubled.
#include "TestHarness.h"
#include "GeomInvariants.h"

#include "core/Commands.h"
#include "core/MeshCheck.h"
#include "core/Primitives.h"

#include <random>
#include <map>
#include <set>

using namespace sf;

namespace {

size_t count(const Mesh& m, MeshIssue i) { return checkMesh(m).count[int(i)]; }

struct Scene {
    Mesh mesh;
    size_t pieces = 3;
};

// Three spheres side by side, then the damage an import brings. `damage` picks which kinds are put in.
enum Damage : unsigned {
    kSingle = 1,    // one triangle missing
    kFan = 2,       // all the triangles around a point missing
    kBowTie = 4,    // two triangles missing that meet at one point (two holes pinched together)
    kFinRim = 8,    // a hole whose rim touches a non-manifold edge (a fin on the next edge)
    kTJunction = 16,// a crack: one side of an edge split, the other not
    kSeam = 32,     // a patch of the surface with its own copies of the points (a slit round it)
    kDuplicate = 64,// repeated and flipped triangles
    kInward = 128,  // the middle piece wound inside out as a whole (its inside can't be told while it is open)
};

Scene importedScene(unsigned damage, uint32_t seed = 7) {
    Scene s;
    const Mesh base = makeIcosphere(3);
    for (size_t p = 0; p < s.pieces; ++p) {
        const uint32_t off = uint32_t(s.mesh.positions.size());
        for (const glm::vec3& v : base.positions) s.mesh.positions.push_back(v + glm::vec3(3.0f * float(p), 0, 0));
        for (const glm::uvec3& t : base.triangles) s.mesh.triangles.push_back(t + glm::uvec3(off));
    }
    std::mt19937 rng(seed);
    const size_t perPiece = base.triangleCount();
    std::vector<uint8_t> used(s.mesh.triangleCount(), 0), drop(s.mesh.triangleCount(), 0);
    s.mesh.rebuildTopology();
    auto pick = [&](size_t piece) {
        while (true) {
            const uint32_t t = uint32_t(piece * perPiece + rng() % perPiece);
            if (used[t]) continue;
            // (keep the neighbourhood free so the damage doesn't run together)
            bool free = true;
            for (int k = 0; k < 3; ++k)
                for (uint32_t u : s.mesh.vertexTriangles(s.mesh.triangles[t][k])) free = free && !used[u];
            if (!free) continue;
            for (int k = 0; k < 3; ++k)
                for (uint32_t u : s.mesh.vertexTriangles(s.mesh.triangles[t][k])) used[u] = 1;
            return t;
        }
    };
    std::vector<glm::uvec3> extra;
    for (size_t piece = 0; piece < s.pieces; ++piece) {
        if (damage & kSingle)
            for (int i = 0; i < 12; ++i) drop[pick(piece)] = 1;
        if (damage & kFan)
            for (int i = 0; i < 6; ++i) {
                const uint32_t v = s.mesh.triangles[pick(piece)].x;
                for (uint32_t u : s.mesh.vertexTriangles(v)) drop[u] = 1;
            }
        if (damage & kBowTie)
            for (int i = 0; i < 4; ++i) {
                const uint32_t t = pick(piece), v = s.mesh.triangles[t].x;
                // the triangle of v's fan opposite t (they share v only)
                const auto fan = s.mesh.vertexTriangles(v);
                uint32_t far = t;
                for (uint32_t u : fan) {
                    bool shares = false;
                    for (int k = 0; k < 3; ++k)
                        for (int j = 0; j < 3; ++j)
                            if (u != t && s.mesh.triangles[u][k] == s.mesh.triangles[t][j] && s.mesh.triangles[u][k] != v) shares = true;
                    if (u != t && !shares) far = u;
                }
                drop[t] = 1;
                drop[far] = 1;
            }
        if (damage & kFinRim)
            for (int i = 0; i < 4; ++i) {
                const uint32_t t = pick(piece);
                drop[t] = 1;
                // a fin on the edge of the triangle next to the hole
                const glm::uvec3 n = s.mesh.triangles[t];
                const glm::uvec3 u = s.mesh.triangles[s.mesh.vertexTriangles(n.x)[0] == t ? s.mesh.vertexTriangles(n.x)[1]
                                                                                            : s.mesh.vertexTriangles(n.x)[0]];
                s.mesh.positions.push_back(s.mesh.positions[u.y] * 1.4f + glm::vec3(3.0f * float(piece), 0, 0) * -0.4f);
                extra.push_back({u.y, u.z, uint32_t(s.mesh.positions.size() - 1)});
            }
        if (damage & kTJunction)
            for (int i = 0; i < 6; ++i) {
                const uint32_t t = pick(piece);
                const glm::uvec3 tri = s.mesh.triangles[t];
                s.mesh.positions.push_back((s.mesh.positions[tri.x] + s.mesh.positions[tri.y]) * 0.5f);
                const uint32_t m = uint32_t(s.mesh.positions.size() - 1);
                s.mesh.triangles[t] = {tri.x, m, tri.z}; // (the neighbour across x-y keeps the long edge)
                extra.push_back({m, tri.y, tri.z});
            }
        if (damage & kSeam)
            for (int i = 0; i < 4; ++i) {
                const uint32_t v = s.mesh.triangles[pick(piece)].x;
                std::map<uint32_t, uint32_t> copy;
                for (uint32_t u : s.mesh.vertexTriangles(v))
                    for (int k = 0; k < 3; ++k) {
                        uint32_t& c = s.mesh.triangles[u][k];
                        if (c == v) continue;
                        auto it = copy.find(c);
                        if (it == copy.end()) {
                            s.mesh.positions.push_back(s.mesh.positions[c]);
                            it = copy.emplace(c, uint32_t(s.mesh.positions.size() - 1)).first;
                        }
                        c = it->second;
                    }
            }
        if (damage & kDuplicate)
            for (int i = 0; i < 6; ++i) {
                const uint32_t t = pick(piece);
                extra.push_back(s.mesh.triangles[t]);
                glm::uvec3 f = s.mesh.triangles[pick(piece)];
                std::swap(f.y, f.z);
                // (flipped in place: the second pick is a different, free triangle)
                for (uint32_t k = 0; k < s.mesh.triangleCount(); ++k)
                    if (k != t && s.mesh.triangles[k].x == f.x && s.mesh.triangles[k].z == f.y) s.mesh.triangles[k] = f;
            }
    }
    if (damage & kInward)
        for (size_t t = perPiece; t < 2 * perPiece; ++t) std::swap(s.mesh.triangles[t].y, s.mesh.triangles[t].z);
    std::vector<glm::uvec3> kept;
    for (size_t t = 0; t < s.mesh.triangleCount(); ++t)
        if (!drop[t]) kept.push_back(s.mesh.triangles[t]);
    kept.insert(kept.end(), extra.begin(), extra.end());
    s.mesh.triangles = kept;
    s.mesh.rebuildTopology();
    s.mesh.recomputeAllNormals();
    return s;
}

size_t others(const Mesh& m) {
    const MeshReport r = checkMesh(m);
    return r.total() - r.count[int(MeshIssue::Holes)];
}

// Fix all, then the Holes row's Fix, as a member does.
CommandResult fixAllThenHoles(Document& doc) {
    CommandRegistry reg;
    reg.execute(doc, "mesh_fix", {{"issue", std::string("all")}});
    return reg.execute(doc, "mesh_fix", {{"issue", std::string("holes")}});
}

} // namespace

TEST(import_holes_single_fan_and_pinched_holes_all_close) {
    // 36 single-triangle holes, 18 fans, 12 bow-ties (two holes pinched at a point) over three pieces: every one closes.
    const Scene s = importedScene(kSingle | kFan | kBowTie);
    CHECK(count(s.mesh, MeshIssue::Holes) > 50);
    Document doc = makeDoc(s.mesh);
    const CommandResult r = fixAllThenHoles(doc);
    CHECK(r.ok);
    CHECK(r.message.find("couldn't be closed") == std::string::npos);
    CHECK(checkMesh(doc.mesh).total() == 0);
}

TEST(import_holes_tjunction_cracks_are_sewn_not_capped_flat) {
    // A point on a neighbour's edge makes a 3-edge "hole" of zero area: the fix splits the neighbour there instead.
    const Scene s = importedScene(kTJunction);
    CHECK(count(s.mesh, MeshIssue::Holes) == 18);
    Document doc = makeDoc(s.mesh);
    const CommandResult r = fixAllThenHoles(doc);
    CHECK(r.ok && r.message.find("sewed 18 cracks") != std::string::npos);
    CHECK(checkMesh(doc.mesh).total() == 0);
    CHECK(doc.mesh.vertexCount() == s.mesh.vertexCount()); // nothing added, nothing moved
    CHECK(doc.mesh.triangleCount() > s.mesh.triangleCount());
}

TEST(import_holes_unwelded_seams_are_merged_not_capped_twice) {
    const Scene s = importedScene(kSeam);
    CHECK(count(s.mesh, MeshIssue::Holes) == 24);
    Document doc = makeDoc(s.mesh);
    const CommandResult r = fixAllThenHoles(doc);
    CHECK(r.ok && r.message.find("merged") != std::string::npos);
    CHECK(checkMesh(doc.mesh).total() == 0);
    CHECK(doc.mesh.triangleCount() == s.mesh.triangleCount()); // no membrane inside the surface
}

TEST(import_holes_piece_wound_inside_out_still_closes) {
    // An open piece wound inward as a whole: its inside can't be told while it is open, so the old check refused every cap.
    const Scene s = importedScene(kInward | kSingle);
    Document doc = makeDoc(s.mesh);
    const CommandResult r = fixAllThenHoles(doc);
    CHECK(r.ok && r.message.find("turned") != std::string::npos);
    CHECK(checkMesh(doc.mesh).total() == 0); // closed, and facing outward
}

TEST(import_holes_ragged_holes_with_necks_never_make_four_triangle_edges) {
    // A third of the triangles of a cap gone at random: ragged holes with thin necks, where two points of a loop are joined by an edge
    // the Part keeps. A patch edge between them would be a second edge on it (four triangles), so the patches avoid those pairs.
    size_t closedAny = 0;
    for (uint32_t seed = 0; seed < 40; ++seed) {
        std::mt19937 rng(seed);
        Mesh m = makeIcosphere(3);
        std::vector<glm::uvec3> kept;
        for (const glm::uvec3& t : m.triangles) {
            const glm::vec3 c = (m.positions[t.x] + m.positions[t.y] + m.positions[t.z]) / 3.0f;
            if (c.z > 0.5f && rng() % 100 < 35) continue;
            kept.push_back(t);
        }
        m.triangles = kept;
        m.rebuildTopology();
        Mesh out;
        HoleFixStats stats;
        HoleFixOptions strayToo;
        strayToo.dropStray = true;
        if (!fixHoles(m, out, stats, strayToo)) continue;
        ++closedAny;
        CHECK(count(out, MeshIssue::NonManifold) == 0);
        CHECK(count(out, MeshIssue::Duplicate) == 0);
        CHECK(stats.left == 0); // (what only a loose triangle could leave open goes with dropStray)
    }
    CHECK(closedAny > 30);
}

TEST(import_holes_status_says_how_many_stay_open_and_why) {
    // The fins Fix all loosens are loose triangles: a cap would repeat them. The status names them.
    const Scene s = importedScene(kFinRim | kSingle);
    Document doc = makeDoc(s.mesh);
    const CommandResult r = fixAllThenHoles(doc);
    CHECK(r.ok);
    CHECK(r.message.find("12 holes couldn't be closed: 12 are the edges of loose sheets or fins") != std::string::npos);
    CHECK(count(doc.mesh, MeshIssue::Holes) == 12);
    CHECK(others(doc.mesh) == 0);
}

TEST(import_holes_everything_at_once_leaves_only_loose_triangles) {
    const Scene s = importedScene(255);
    Document doc = makeDoc(s.mesh);
    const CommandResult r = fixAllThenHoles(doc);
    CHECK(r.ok);
    CHECK(others(doc.mesh) == 0);
    // Whatever stays open is reported in the status, with the count the check finds.
    const size_t left = count(doc.mesh, MeshIssue::Holes);
    CHECK(left >= 1 && left <= 12); // (the fins that sit on a hole's rim are gone with it)
    CHECK(r.message.find(std::to_string(left) + " holes couldn't be closed") != std::string::npos);
}

TEST(qremesh_fill_holes_first_is_watertight) {
    // An imported sphere with small holes: Quad Remesh with Fill Holes First gives a closed result (the status says what it closed),
    // and without it the status points at the option.
    const Scene s = importedScene(kSingle | kFan | kTJunction);
    CommandRegistry reg;
    Document plain = makeDoc(s.mesh);
    CommandResult r = reg.execute(plain, "qremesh", {{"target", 1500.0}, {"quality", false}});
    CHECK(r.ok && r.message.find("fill_holes=true") != std::string::npos); // (the hint names the option)
    Document closed = makeDoc(s.mesh);
    r = reg.execute(closed, "qremesh", {{"target", 1500.0}, {"quality", false}, {"fill_holes", true}});
    CHECK(r.ok);
    CHECK(r.message.find("Fill Holes First: Closed") != std::string::npos);
    CHECK(count(closed.mesh, MeshIssue::Holes) == 0);
    CHECK(count(closed.mesh, MeshIssue::NonManifold) == 0);
}

TEST(import_holes_invariant_fix_leaves_the_surface_and_caps_round) {
    // The promise on a dense curved mesh: Holes > Fix touches nothing but the holes. The Part's points stay exactly where they were
    // (no vertex moves), the caps continue the sphere (no spike, no fold, no inward face), the volume stays, nothing non-finite.
    const Mesh sphere = makeIcosphere(6);
    std::mt19937 rng(11);
    std::vector<glm::uvec3> kept;
    for (const glm::uvec3& t : sphere.triangles) {
        const glm::vec3 c = (sphere.positions[t.x] + sphere.positions[t.y] + sphere.positions[t.z]) / 3.0f;
        const bool big = c.z > 0.93f || (c.x < -0.95f && c.y > 0.0f);
        if (big || rng() % 400 == 0) continue; // two bigger holes and about 200 single triangles
        kept.push_back(t);
    }
    Mesh open = sphere;
    open.triangles = kept;
    open.rebuildTopology();
    const size_t holes = count(open, MeshIssue::Holes);
    CHECK(holes > 50);
    const std::vector<glm::vec3> before = open.positions;
    Mesh out;
    HoleFixStats stats;
    CHECK(fixHoles(open, out, stats));
    CHECK(stats.left == 0);
    CHECK(checkMesh(out).total() - count(out, MeshIssue::Isolated) == 0); // (the holes' old inside points are unused, as they were)
    CHECK(geom::maxMove(before, out) == 0.0f);
    CHECK(geom::nonFinite(out) == 0);
    CHECK(geom::inwardFaces(out) == 0);
    CHECK(geom::foldedFaces(before, out) == 0);
    float worst = 0.0f; // the caps' points lie within 3% of the radius: no spike, no dent
    for (size_t v = before.size(); v < out.vertexCount(); ++v) worst = std::max(worst, std::abs(glm::length(out.positions[v]) - 1.0f));
    CHECK(worst < 0.03f);
    auto volume = [](const Mesh& m) {
        double v = 0.0;
        for (const glm::uvec3& t : m.triangles)
            v += glm::dot(glm::dvec3(m.positions[t.x]), glm::cross(glm::dvec3(m.positions[t.y]), glm::dvec3(m.positions[t.z])));
        return v / 6.0;
    };
    CHECK(std::abs(geom::volumeChange(volume(sphere), volume(out))) < 0.005);
}
