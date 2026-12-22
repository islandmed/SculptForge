// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// OBJ files shaped like a member's scans: the import must keep
// the file's own points (welded by the `v` index, whatever `vt` / `vn` say), and the damage the file really has (mixed windings, cracks,
// extra triangles on an edge) must be told apart from what the import could have done. All files here are synthetic.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/MeshCheck.h"
#include "core/Primitives.h"
#include "io/ObjIO.h"

#include <cstdio>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <tuple>
#include <string>

using namespace sf;

namespace {

std::string writeText(const char* name, const std::string& text) {
    const std::string path = tempPath(name);
    std::ofstream(path, std::ios::binary).write(text.data(), std::streamsize(text.size()));
    return path;
}

std::string vLines(const Mesh& m, int decimals = 6) {
    std::string s;
    char line[128];
    for (const glm::vec3& p : m.positions) {
        std::snprintf(line, sizeof line, "v %.*f %.*f %.*f\n", decimals, p.x, decimals, p.y, decimals, p.z);
        s += line;
    }
    return s;
}

size_t count(const Mesh& m, MeshIssue i) { return checkMesh(m).count[int(i)]; }

// Open edges that lie exactly on an edge the Part has (both points doubled on the spot): the thin crack a loosened fin leaves along the surface.
size_t cracksOnSurface(const Mesh& m) {
    std::map<std::tuple<float, float, float>, std::vector<uint32_t>> spots;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) spots[{m.positions[v].x, m.positions[v].y, m.positions[v].z}].push_back(v);
    std::set<std::pair<uint32_t, uint32_t>> edges;
    std::map<std::pair<uint32_t, uint32_t>, int> uses;
    for (const glm::uvec3& t : m.triangles)
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = t[k], b = t[(k + 1) % 3];
            uses[{std::min(a, b), std::max(a, b)}]++;
        }
    size_t n = 0;
    for (const auto& [e, c] : uses) {
        if (c != 1) continue;
        for (uint32_t ua : spots[{m.positions[e.first].x, m.positions[e.first].y, m.positions[e.first].z}])
            for (uint32_t ub : spots[{m.positions[e.second].x, m.positions[e.second].y, m.positions[e.second].z}])
                if (ua != e.first && ub != e.second && uses.count({std::min(ua, ub), std::max(ua, ub)})) ++n;
    }
    return n;
}

} // namespace

TEST(obj_import_welds_by_position_index_whatever_vt_and_vn_say) {
    // Every face has its own `vt` and `vn` for each corner (the worst UV seam: all of them): the points are the file's `v` lines,
    // so the sphere stays closed. Negative indices and the `//` form read the same.
    const Mesh sphere = makeIcosphere(3);
    std::string text = vLines(sphere);
    size_t vt = 0;
    for (const glm::uvec3& t : sphere.triangles) {
        text += "vt " + std::to_string(double(vt % 97) / 97.0) + " " + std::to_string(double(vt % 89) / 89.0) + "\n";
        ++vt;
    }
    for (const glm::vec3& p : sphere.positions) text += "vn " + std::to_string(p.x) + " " + std::to_string(p.y) + " " + std::to_string(p.z) + "\n";
    for (size_t t = 0; t < sphere.triangles.size(); ++t) {
        const glm::uvec3 f = sphere.triangles[t];
        text += "f";
        for (int k = 0; k < 3; ++k) text += " " + std::to_string(f[k] + 1) + "/" + std::to_string(t + 1) + "/" + std::to_string(f[k] + 1);
        text += "\n";
    }
    Mesh m;
    std::string err;
    CHECK(loadObj(writeText("sf_obj_struct_seams.obj", text), m, err));
    CHECK(m.vertexCount() == sphere.vertexCount());
    CHECK(m.triangleCount() == sphere.triangleCount());
    CHECK(checkMesh(m).total() == 0);

    // negative (relative) indices and positions-and-normals only
    std::string rel = vLines(sphere);
    for (const glm::vec3& p : sphere.positions) rel += "vn " + std::to_string(p.x) + " " + std::to_string(p.y) + " " + std::to_string(p.z) + "\n";
    const long n = long(sphere.vertexCount());
    for (const glm::uvec3& f : sphere.triangles) {
        rel += "f";
        for (int k = 0; k < 3; ++k) rel += " " + std::to_string(long(f[k]) - n) + "//" + std::to_string(long(f[k]) - n);
        rel += "\n";
    }
    Mesh r;
    CHECK(loadObj(writeText("sf_obj_struct_relative.obj", rel), r, err));
    CHECK(r.vertexCount() == sphere.vertexCount() && r.triangleCount() == sphere.triangleCount());
    CHECK(checkMesh(r).total() == 0);
}

TEST(obj_import_keeps_every_point_and_triangle_of_a_plain_v_f_file) {
    // A file with only `v` and `f` lines, polygons mixed in: the points are all kept (even unused ones), a quad is two triangles,
    // a pentagon three, and nothing is welded or split on the way.
    std::string text = "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nv 2 0 0\nv 2 1 0\nv 3 0.5 0\nv 5 5 5\n";
    text += "f 1 2 3 4\nf 2 5 6 3\nf 5 7 6\n";
    Mesh m;
    std::string err;
    CHECK(loadObj(writeText("sf_obj_struct_plain.obj", text), m, err));
    CHECK(m.vertexCount() == 8);
    CHECK(m.triangleCount() == 5);
    CHECK(count(m, MeshIssue::Isolated) == 1);
    CHECK(count(m, MeshIssue::Holes) == 1);
}

namespace {

// Fenix-shaped damage on a sphere written as a plain v / f file: the second half wound the other way (a mirrored half), single
// triangles missing, and an extra triangle standing on the edge next to some of the holes (a fin: three triangles on one edge).
struct FenixLike {
    Mesh mesh;       // as a file would hold it
    size_t flipped = 0, fins = 0;
};

FenixLike fenixLike(uint32_t seed) {
    FenixLike f;
    const Mesh base = makeIcosphere(4);
    std::mt19937 rng(seed);
    std::vector<uint8_t> used(base.triangleCount(), 0);
    Mesh work = base;
    work.rebuildTopology();
    std::vector<glm::uvec3> kept, extra;
    std::vector<glm::vec3> positions = base.positions;
    std::vector<uint8_t> drop(base.triangleCount(), 0);
    for (int i = 0; i < 40;) {
        const uint32_t t = uint32_t(rng() % base.triangleCount());
        bool free = true;
        for (int k = 0; k < 3; ++k)
            for (uint32_t u : work.vertexTriangles(work.triangles[t][k])) free = free && !used[u];
        if (!free) continue;
        for (int k = 0; k < 3; ++k)
            for (uint32_t u : work.vertexTriangles(work.triangles[t][k])) used[u] = 1;
        drop[t] = 1;
        ++i;
        if (i % 2 == 0) { // a fin on the hole's neighbour: a point above its edge y-z
            const uint32_t nb = work.vertexTriangles(work.triangles[t].x)[0] == t ? work.vertexTriangles(work.triangles[t].x)[1]
                                                                                   : work.vertexTriangles(work.triangles[t].x)[0];
            const glm::uvec3 n = work.triangles[nb];
            positions.push_back(positions[n.y] * 1.3f);
            extra.push_back({n.y, n.z, uint32_t(positions.size() - 1)});
            ++f.fins;
        }
    }
    for (size_t t = 0; t < base.triangleCount(); ++t) {
        if (drop[t]) continue;
        glm::uvec3 tri = base.triangles[t];
        const glm::vec3 c = (base.positions[tri.x] + base.positions[tri.y] + base.positions[tri.z]) / 3.0f;
        if (c.x < 0.0f) { // the mirrored half, wound the other way
            std::swap(tri.y, tri.z);
            ++f.flipped;
        }
        kept.push_back(tri);
    }
    kept.insert(kept.end(), extra.begin(), extra.end());
    f.mesh.positions = positions;
    f.mesh.triangles = kept;
    f.mesh.rebuildTopology();
    return f;
}

std::string asPlainObj(const Mesh& m) {
    std::string text = vLines(m);
    for (const glm::uvec3& t : m.triangles) text += "f " + std::to_string(t.x + 1) + " " + std::to_string(t.y + 1) + " " + std::to_string(t.z + 1) + "\n";
    return text;
}

} // namespace

TEST(obj_import_fenix_like_file_loads_as_is_then_turns_and_closes) {
    const FenixLike f = fenixLike(5);
    CHECK(f.flipped > 500 && f.fins >= 10);
    const MeshReport inFile = checkMesh(f.mesh);
    CHECK(inFile.count[int(MeshIssue::Flipped)] > 100);
    CHECK(inFile.count[int(MeshIssue::NonManifold)] >= 10);

    Mesh m;
    std::string err;
    CHECK(loadObj(writeText("sf_obj_struct_fenix.obj", asPlainObj(f.mesh)), m, err));
    CHECK(m.vertexCount() == f.mesh.vertexCount()); // the file's points, none split or merged
    CHECK(m.triangleCount() == f.mesh.triangleCount());
    CHECK(count(m, MeshIssue::Holes) == inFile.count[int(MeshIssue::Holes)]);
    CHECK(count(m, MeshIssue::NonManifold) == inFile.count[int(MeshIssue::NonManifold)]);

    // What the app does on open: the windings turn to one per piece; the holes and fins are the file's own.
    CommandRegistry reg;
    Document doc = makeDoc(f.mesh);
    const CommandResult opened = reg.execute(doc, "open_obj", {{"path", writeText("sf_obj_struct_fenix2.obj", asPlainObj(f.mesh))}});
    CHECK(opened.ok);
    CHECK(opened.message.find("Turned") != std::string::npos);
    CHECK(count(doc.mesh, MeshIssue::Flipped) == 0);
    CHECK(doc.mesh.vertexCount() == f.mesh.vertexCount());
    const size_t holesBefore = count(doc.mesh, MeshIssue::Holes);
    CHECK(holesBefore >= 40);

    // Holes > Fix on its own: it loosens the fins first (nothing deleted), then caps every hole whose rim is clean now.
    const CommandResult fixed = reg.execute(doc, "mesh_fix", {{"issue", std::string("holes")}});
    CHECK(fixed.ok);
    CHECK(fixed.message.find("split") != std::string::npos);
    CHECK(fixed.message.find("non-manifold") != std::string::npos);
    CHECK(count(doc.mesh, MeshIssue::NonManifold) <= f.fins); // (a fin no cap can close goes back onto its edge: no crack along the surface)
    CHECK(count(doc.mesh, MeshIssue::Flipped) == 0);
    CHECK(cracksOnSurface(doc.mesh) == 0); // no loosened fin's rim left lying on its edge
    // The fins' own rims stay open (a cap there would lie on the fin), and the message says so.
    CHECK(fixed.message.find("loose sheets or fins") != std::string::npos);
    CHECK(count(doc.mesh, MeshIssue::Holes) <= f.fins);
    CHECK(doc.mesh.vertexCount() >= f.mesh.vertexCount());
}

TEST(obj_import_holes_fix_splits_non_manifold_edges_only_when_asked) {
    const FenixLike f = fenixLike(9);
    Mesh m = f.mesh;
    orientWinding(m);
    HoleFixStats as;
    HoleFixOptions off;
    off.splitNonManifold = false;
    Mesh a;
    fixHoles(m, a, as, off);
    CHECK(as.split == 0);
    CHECK(count(a, MeshIssue::NonManifold) > 0); // untouched: as before
    HoleFixStats on;
    Mesh b;
    HoleFixOptions split;
    split.splitNonManifold = true;
    CHECK(fixHoles(m, b, on, split));
    CHECK(on.split > 0);
    CHECK(count(b, MeshIssue::NonManifold) <= f.fins);
    CHECK(on.closed >= as.closed);
    CHECK(on.loose <= on.left && on.other == on.left - on.loose);
    CHECK(holeFixSummary(on).find("split") != std::string::npos);
}

TEST(obj_import_holes_fix_never_ends_with_more_holes_than_it_found) {
    // Loosening a fin opens its rim: when that opens more holes than the caps close, the fix is taken without the split.
    for (uint32_t seed = 1; seed < 12; ++seed) {
        Mesh m = fenixLike(seed).mesh;
        orientWinding(m);
        const size_t holes = count(m, MeshIssue::Holes);
        Mesh out;
        HoleFixStats st;
        const size_t flippedBefore = count(m, MeshIssue::Flipped);
        HoleFixOptions off;
        off.splitNonManifold = false;
        Mesh outPlain;
        HoleFixStats stPlain;
        fixHoles(m, outPlain, stPlain, off);
        HoleFixOptions split;
        split.splitNonManifold = true;
        const bool changed = fixHoles(m, out, st, split);
        CHECK(st.left <= holes);
        CHECK(st.left <= stPlain.left); // never more holes than the fix without the split leaves
        if (changed) CHECK(count(out, MeshIssue::Flipped) <= flippedBefore); // the caps leave no triangle against its neighbours
        CHECK(st.loose <= st.left && st.loose + st.other == st.left);
    }
}

namespace {

// Three triangles in a strip, one per material: a test file with `usemtl` zones.
std::string threeMaterialObj(bool withGroupOnSecond) {
    std::string t = "mtllib m.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nv 1 1 0\nv 2 0 0\nv 2 1 0\nv 3 0 0\nv 3 1 0\n";
    t += "usemtl Skin\nf 1 2 3\nf 2 4 3\n";
    t += "usemtl Cloth\n";
    if (withGroupOnSecond) t += "g sleeve\n";
    t += "f 2 5 4\nf 5 6 4\n";
    t += "usemtl Metal\nf 5 7 6\nf 7 8 6\n";
    t += "usemtl Skin\nf 1 3 2\n"; // a material comes back: the same zone
    return t;
}

} // namespace

TEST(obj_import_usemtl_zones_become_face_groups_in_order_of_first_use) {
    Mesh m;
    std::string err;
    CHECK(loadObj(writeText("sf_obj_usemtl.obj", threeMaterialObj(false)), m, err));
    CHECK(m.triangleCount() == 7);
    const std::vector<uint32_t> want = {1, 1, 2, 2, 3, 3, 1};
    CHECK(m.facegroups.size() == want.size());
    for (size_t t = 0; t < want.size() && t < m.facegroups.size(); ++t) CHECK(m.facegroups[t] == want[t]);
}

TEST(obj_import_usemtl_one_material_makes_no_groups_and_g_wins_over_it) {
    Mesh m;
    std::string err;
    CHECK(loadObj(writeText("sf_obj_usemtl_one.obj", "v 0 0 0\nv 1 0 0\nv 0 1 0\nv 1 1 0\nusemtl Only\nf 1 2 3\nf 2 4 3\n"), m, err));
    CHECK(m.facegroups.empty());
    // `g sleeve` covers the Cloth faces and the later Metal / Skin ones too: the `g` wins, the material only names zones without one.
    CHECK(loadObj(writeText("sf_obj_usemtl_g.obj", threeMaterialObj(true)), m, err));
    const std::vector<uint32_t> want = {1, 1, 2, 2, 2, 2, 2};
    CHECK(m.facegroups.size() == want.size());
    for (size_t t = 0; t < want.size() && t < m.facegroups.size(); ++t) CHECK(m.facegroups[t] == want[t]);
}

TEST(obj_import_usemtl_zones_survive_export_and_import) {
    Mesh a, b;
    std::string err;
    CHECK(loadObj(writeText("sf_obj_usemtl_rt.obj", threeMaterialObj(false)), a, err));
    const std::string out = tempPath("sf_obj_usemtl_rt_out.obj");
    CHECK(saveObj(out, a, err));
    CHECK(loadObj(out, b, err));
    CHECK(b.triangles == a.triangles);
    CHECK(b.facegroups == a.facegroups);
    // Objects exported with a texture carry one material each: reading them back adds no groups.
    std::vector<MeshObject> objs;
    CHECK(loadObj(writeText("sf_obj_usemtl_two.obj",
                            "v 0 0 0\nv 1 0 0\nv 0 1 0\nv 1 1 0\no A\nusemtl Mat_A\nf 1 2 3\no B\nusemtl Mat_B\nf 2 4 3\n"),
                  objs, err));
    CHECK(objs.size() == 2);
    for (const MeshObject& o : objs) CHECK(o.mesh.facegroups.empty());
}
