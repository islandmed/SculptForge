// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Local symmetry follows the Part's turn (Symmetry::frame, Mesh::localAxes): a whole-Part rotation turns the axes,
// the copies mirror across the turned planes through the Part's centre, every stroke path uses the same copies, a
// masked partial turn leaves the axes, undo and redo restore them, Reset local axes is one undo step, and with the
// identity frame the copies are what they always were.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Masking.h"
#include "core/MeshTransform.h"
#include "core/Primitives.h"
#include "core/VertexPaint.h"

#include <algorithm>
#include <cmath>

using namespace sf;

namespace {

const CommandRegistry& registry() {
    static CommandRegistry r;
    return r;
}

bool near(const glm::vec3& a, const glm::vec3& b, float eps = 1e-5f) { return glm::length(a - b) < eps; }

// An ellipsoid off the origin: mirror symmetric (and centrally symmetric) about its own centre in its own axes.
Mesh ellipsoid(int level = 4) {
    Mesh m = makeIcosphere(level, 1.0f);
    for (glm::vec3& p : m.positions) p = glm::vec3(p.x * 1.6f, p.y, p.z * 0.7f) + glm::vec3(3.0f, -1.0f, 0.5f);
    m.markAllDirty();
    return m;
}

Symmetry localX(const Mesh& m) {
    Symmetry s{true, false, false};
    s.local = true;
    s.pivot = symmetryPivot(m);
    s.frame = m.frame.axes;
    return s;
}

// The distance from `q` to the nearest vertex of `m`, and that vertex.
uint32_t nearest(const Mesh& m, const glm::vec3& q, float* dist = nullptr) {
    uint32_t best = 0;
    float bd = 1e30f;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const float d = glm::distance(m.positions[v], q);
        if (d < bd) bd = d, best = v;
    }
    if (dist) *dist = bd;
    return best;
}

bool isIdentity(const glm::mat3& m) { return m == glm::mat3(1.0f); }

Document turnedDoc(int level = 4) {
    Document d = makeDoc(ellipsoid(level));
    CHECK(registry().execute(d, "transform", {{"rotate", std::string("5,15,0")}}).ok);
    return d;
}

} // namespace

TEST(local_frame_invariant_whole_turn_mirrors_true_counterpart) {
    Document d = makeDoc(ellipsoid(3));
    CHECK(isIdentity(d.mesh.frame.axes));
    CHECK(registry().execute(d, "transform", {{"rotate", std::string("5,15,0")}}).ok);
    const glm::mat3 want = glm::mat3_cast(eulerRotation(glm::vec3(5.0f, 15.0f, 0.0f)));
    for (int i = 0; i < 3; ++i) CHECK(near(d.mesh.frame.axes[i], want[i], 1e-5f));
    // The centre of the turned Part (the box in its own axes) is where the turn left the ellipsoid's centre.
    const Symmetry s = localX(d.mesh);
    CHECK(near(s.pivot, glm::vec3(3.0f, -1.0f, 0.5f), 1e-4f));
    const SymCopy c = Sculptor::copies(s)[1];
    CHECK(c.handedness() < 0.0f);
    float worst = 0.0f;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        float dist = 0.0f;
        nearest(d.mesh, c.point(d.mesh.positions[v]), &dist);
        worst = std::max(worst, dist);
    }
    CHECK(worst < 1e-5f); // each vertex's image is a vertex: the true counterpart
    // The same copies without the frame (the old behaviour) land off the surface.
    Symmetry world = s;
    world.frame = glm::mat3(1.0f);
    float off = 0.0f;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        float dist = 0.0f;
        nearest(d.mesh, Sculptor::copies(world)[1].point(d.mesh.positions[v]), &dist);
        off = std::max(off, dist);
    }
    CHECK(off > 0.05f);
}

TEST(local_frame_moved_only_is_unchanged) {
    Document d = makeDoc(ellipsoid(3));
    CHECK(registry().execute(d, "transform", {{"translate", std::string("2,1,-3")}}).ok);
    CHECK(isIdentity(d.mesh.frame.axes));
    CHECK(d.undo.undoCount() == 1);
    const Symmetry s = localX(d.mesh);
    CHECK(s.mirrorOnly() == false); // (a pivot off the origin: as before)
    CHECK(near(Sculptor::copies(s)[1].point(s.pivot + glm::vec3(0.5f, 0.2f, 0.1f)), s.pivot + glm::vec3(-0.5f, 0.2f, 0.1f)));
}

TEST(local_frame_partial_turn_leaves_axes_and_undo_redo_restore) {
    Document d = makeDoc(ellipsoid(3));
    // A masked turn (half the Part masked) leaves the axes alone.
    d.mesh.mask.assign(d.mesh.vertexCount(), 0.0f);
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v)
        if (d.mesh.positions[v].y > -1.0f) d.mesh.mask[v] = 1.0f;
    CHECK(registry().execute(d, "transform", {{"rotate", std::string("0,20,0")}}).ok);
    CHECK(isIdentity(d.mesh.frame.axes));
    CHECK(d.undo.undo(d.mesh, d.bvh));
    d.mesh.clearMask();
    // A hidden-faces turn is partial too: only the whole Part turns the axes. Now the whole Part:
    CHECK(registry().execute(d, "transform", {{"rotate", std::string("5,15,0")}}).ok);
    const glm::mat3 turned = d.mesh.frame.axes;
    CHECK(!isIdentity(turned));
    CHECK(registry().execute(d, "transform", {{"rotate", std::string("0,0,10")}}).ok);
    const glm::mat3 twice = d.mesh.frame.axes;
    CHECK(twice != turned);
    // The turns compose (about world axes): R2 R1.
    const glm::mat3 r1 = glm::mat3_cast(eulerRotation(glm::vec3(5.0f, 15.0f, 0.0f)));
    const glm::mat3 r2 = glm::mat3_cast(eulerRotation(glm::vec3(0.0f, 0.0f, 10.0f)));
    for (int i = 0; i < 3; ++i) CHECK(near(twice[i], (r2 * r1)[i], 1e-5f));
    CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(d.mesh.frame.axes == turned);
    CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(isIdentity(d.mesh.frame.axes));
    CHECK(d.undo.redo(d.mesh, d.bvh));
    CHECK(d.mesh.frame.axes == turned);
    CHECK(d.undo.redo(d.mesh, d.bvh));
    CHECK(d.mesh.frame.axes == twice);
    // A transform that changes nothing (a move) keeps the axes bit for bit.
    CHECK(registry().execute(d, "transform", {{"translate", std::string("1,0,0")}}).ok);
    CHECK(d.mesh.frame.axes == twice);
}

TEST(local_frame_reset_is_one_undo_step) {
    Document d = turnedDoc(3);
    const glm::mat3 turned = d.mesh.frame.axes;
    const size_t steps = d.undo.undoCount();
    CHECK(registry().execute(d, "reset_local_axes").ok);
    CHECK(isIdentity(d.mesh.frame.axes));
    CHECK(d.undo.undoCount() == steps + 1);
    CHECK(registry().execute(d, "reset_local_axes").ok); // already reset: nothing to undo
    CHECK(d.undo.undoCount() == steps + 1);
    CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(d.mesh.frame.axes == turned);
    CHECK(d.undo.undoCount() == steps);
    CHECK(d.undo.redo(d.mesh, d.bvh));
    CHECK(isIdentity(d.mesh.frame.axes));
}

TEST(local_frame_radial_turns_about_the_turned_axis) {
    Document d = turnedDoc(3);
    Symmetry s;
    s.x = false;
    s.radialEnabled = true;
    s.radial = 6;
    s.radialAxis = 1;
    s.local = true;
    s.pivot = symmetryPivot(d.mesh);
    s.frame = d.mesh.frame.axes;
    const glm::vec3 axis = s.frame[1];
    const glm::vec3 p = s.pivot + glm::vec3(0.8f, 0.3f, 0.2f);
    const float height = glm::dot(p - s.pivot, axis);
    const float radius = glm::length((p - s.pivot) - axis * height);
    const std::vector<SymCopy> copies = Sculptor::copies(s);
    CHECK(copies.size() == 6);
    for (const SymCopy& c : copies) {
        const glm::vec3 q = c.point(p);
        CHECK(std::abs(glm::dot(q - s.pivot, axis) - height) < 1e-5f);
        CHECK(std::abs(glm::length((q - s.pivot) - axis * height) - radius) < 1e-5f);
        CHECK(near(c.point(s.pivot + axis * 0.4f), s.pivot + axis * 0.4f)); // the turned axis stays put
    }
    // Copy 1 is one sixth of a turn: the angle between the two spokes.
    const glm::vec3 a = glm::normalize((p - s.pivot) - axis * height);
    const glm::vec3 b = glm::normalize((copies[1].point(p) - s.pivot) - axis * height);
    CHECK(std::abs(std::acos(std::clamp(glm::dot(a, b), -1.0f, 1.0f)) - 3.14159265f / 3.0f) < 1e-4f);
}

TEST(local_frame_identity_matches_todays_copies) {
    // The identity frame (and world mode with any frame) gives exactly the copies the plain mirrors / turns give.
    for (int radialOn = 0; radialOn < 2; ++radialOn)
        for (int mask = 1; mask < 8; ++mask) {
            Symmetry base{bool(mask & 1), bool(mask & 2), bool(mask & 4)};
            base.radialEnabled = radialOn;
            base.radial = 5;
            base.radialAxis = mask % 3;
            const std::vector<SymCopy> world = Sculptor::copies(base);
            Symmetry local = base;
            local.local = true;
            local.pivot = glm::vec3(1.0f, -2.0f, 0.5f);
            const std::vector<SymCopy> a = Sculptor::copies(local);
            CHECK(a.size() == world.size());
            for (size_t i = 0; i < a.size() && i < world.size(); ++i) {
                CHECK(a[i].m == world[i].m);
                CHECK(a[i].pivot == local.pivot);
            }
            Symmetry w = base; // world mode ignores a turned frame
            w.frame = glm::mat3_cast(eulerRotation(glm::vec3(5.0f, 15.0f, 0.0f)));
            const std::vector<SymCopy> b = Sculptor::copies(w);
            CHECK(b.size() == world.size());
            for (size_t i = 0; i < b.size() && i < world.size(); ++i) CHECK(b[i].m == world[i].m && b[i].pivot == glm::vec3(0.0f));
        }
    Symmetry s{true, false, false};
    s.local = true;
    CHECK(s.mirrorOnly());
    s.frame = glm::mat3_cast(eulerRotation(glm::vec3(0.0f, 15.0f, 0.0f)));
    CHECK(!s.mirrorOnly());
    CHECK(symmetryPivot(makeIcosphere(2, 1.0f)) == symmetryPivot(makeIcosphere(2, 1.0f)));
}

TEST(local_frame_invariant_sculpt_mask_paint_symmetry_holds_on_a_turned_part) {
    Document d = turnedDoc(4);
    const Symmetry s = localX(d.mesh);
    const SymCopy mirror = Sculptor::copies(s)[1];
    // A dab on the +x' side of the turned Part.
    const glm::vec3 centre = d.mesh.positions[nearest(d.mesh, s.pivot + s.frame[0] * 1.6f + s.frame[2] * 0.2f)];
    DabParams p;
    p.center = centre;
    p.viewDir = glm::normalize(s.pivot - centre);
    p.radius = 0.35f;
    p.strength = 0.5f;

    // Sculpt: the counterpart of every moved vertex moves the mirrored amount.
    const Mesh before = d.mesh;
    CHECK(d.sculptor.beginStroke(d.mesh, "Standard"));
    d.sculptor.dab(d.mesh, d.bvh, BrushType::Standard, p, s);
    d.undo.push(d.sculptor.endStroke());
    int moved = 0;
    float worst = 0.0f;
    for (uint32_t v = 0; v < before.vertexCount(); ++v) {
        const glm::vec3 delta = d.mesh.positions[v] - before.positions[v];
        if (glm::length(delta) < 1e-6f) continue;
        ++moved;
        const uint32_t w = nearest(before, mirror.point(before.positions[v]));
        worst = std::max(worst, glm::length((d.mesh.positions[w] - before.positions[w]) - mirror.dir(delta)));
    }
    CHECK(moved > 20);
    CHECK(worst < 2e-4f);
    // Both sides moved (not one side twice): the centre of the mirrored dab is touched.
    CHECK(glm::length(d.mesh.positions[nearest(before, mirror.point(centre))] - before.positions[nearest(before, mirror.point(centre))]) > 1e-3f);

    // Mask: the counterpart of every masked vertex is masked the same.
    CHECK(d.sculptor.beginStroke(d.mesh, "Mask"));
    d.sculptor.dabMask(d.mesh, d.bvh, p, s);
    d.undo.push(d.sculptor.endStroke());
    int masked = 0;
    float maskWorst = 0.0f;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        if (d.mesh.maskAt(v) <= 0.0f) continue;
        ++masked;
        maskWorst = std::max(maskWorst, std::abs(d.mesh.maskAt(v) - d.mesh.maskAt(nearest(d.mesh, mirror.point(d.mesh.positions[v])))));
    }
    CHECK(masked > 20);
    CHECK(maskWorst < 0.05f);
    d.mesh.clearMask();

    // Paint (full strength).
    p.strength = 1.0f;
    CHECK(d.sculptor.beginStroke(d.mesh, "Paint"));
    CHECK(paintDab(d.sculptor, d.mesh, d.bvh, p, glm::vec3(1.0f, 0.0f, 0.0f), s) > 0);
    d.undo.push(d.sculptor.endStroke());
    const uint32_t a = nearest(d.mesh, centre), b = nearest(d.mesh, mirror.point(centre));
    CHECK(d.mesh.colorAt(a).x - d.mesh.colorAt(a).y > 0.5f);
    CHECK(d.mesh.colorAt(b).x - d.mesh.colorAt(b).y > 0.5f);
}

TEST(local_frame_command_symmetry_args_carry_the_turn) {
    // Mask, face-group and paint commands build their copies from the same arguments (symmetryCopiesArg).
    Document d = turnedDoc(3);
    std::vector<SymCopy> copies;
    std::string error;
    CHECK(symmetryCopiesArg({{"symmetry", std::string("x")}, {"local", true}}, d.mesh, copies, error));
    const std::vector<SymCopy> want = Sculptor::copies(localX(d.mesh));
    CHECK(copies.size() == want.size() && copies.size() == 2);
    for (size_t i = 0; i < copies.size() && i < want.size(); ++i) {
        CHECK(copies[i].m == want[i].m);
        CHECK(copies[i].pivot == want[i].pivot);
    }
    CHECK(symmetryCopiesArg({{"symmetry", std::string("x")}}, d.mesh, copies, error));
    CHECK(copies[1].pivot == glm::vec3(0.0f)); // (world mode: the origin)
}

TEST(local_frame_invariant_masked_transform_mirror_follows_the_turn) {
    // Two caps of the turned ellipsoid are unmasked, the middle slab masked: move the +x' cap along x' and the
    // other cap moves mirrored (the other way along x'), where the world planes would send it off sideways.
    Document d = turnedDoc(4);
    const glm::mat3 f = d.mesh.frame.axes;
    const glm::vec3 c = symmetryPivot(d.mesh);
    d.mesh.mask.assign(d.mesh.vertexCount(), 0.0f);
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v)
        if (std::abs(glm::dot(d.mesh.positions[v] - c, f[0])) < 0.9f) d.mesh.mask[v] = 1.0f;
    const Mesh before = d.mesh;
    const glm::vec3 pivot = c + f[0] * 1.3f; // on the +x' cap
    char buf[96];
    std::snprintf(buf, sizeof buf, "%.9g,%.9g,%.9g", double(pivot.x), double(pivot.y), double(pivot.z));
    const glm::vec3 move = f[0] * 0.2f;
    char mv[96];
    std::snprintf(mv, sizeof mv, "%.9g,%.9g,%.9g", double(move.x), double(move.y), double(move.z));
    CHECK(registry().execute(d, "transform", {{"translate", std::string(mv)}, {"pivot", std::string(buf)},
                                              {"symmetry", std::string("x")}, {"local", true}}).ok);
    CHECK(isIdentity(d.mesh.frame.axes) == false); // (a masked move leaves the axes)
    const SymCopy mirror = Sculptor::copies(localX(before))[1];
    int caps = 0;
    float worst = 0.0f;
    for (uint32_t v = 0; v < before.vertexCount(); ++v) {
        if (before.maskAt(v) > 0.0f || glm::dot(before.positions[v] - c, f[0]) < 0.0f) continue;
        ++caps;
        CHECK(near(d.mesh.positions[v] - before.positions[v], move, 1e-5f));
        const uint32_t w = nearest(before, mirror.point(before.positions[v]));
        worst = std::max(worst, glm::length((d.mesh.positions[w] - before.positions[w]) - mirror.dir(move)));
    }
    CHECK(caps > 20);
    CHECK(worst < 1e-4f);
}

TEST(local_frame_survives_a_remesh_style_replace_and_multires_free_paths) {
    Document d = turnedDoc(3);
    const glm::mat3 turned = d.mesh.frame.axes;
    Mesh replacement = ellipsoid(2);
    d.replaceMeshUndoable(std::move(replacement), "Replace");
    CHECK(d.mesh.frame.axes == turned);
    CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(d.mesh.frame.axes == turned);
}

TEST(local_frame_invariant_mirror_flip_keeps_the_symmetry_planes) {
    // Tool > Reshape > Mirror across Z (about the origin and about the centre) on a turned Part: the flip reflects the
    // Part's axes too, so the planes still run through the true counterparts, and the frame stays a proper rotation.
    for (const char* pivot : {"origin", "center"})
        for (const char* axis : {"z", "x", "y", "xz"}) {
            Document d = turnedDoc(3);
            CHECK(registry().execute(d, "mirror", {{"axis", std::string(axis)}, {"pivot", std::string(pivot)}}).ok);
            CHECK(glm::determinant(d.mesh.frame.axes) > 0.999f);
            const Symmetry s = localX(d.mesh);
            const SymCopy c = Sculptor::copies(s)[1];
            float worst = 0.0f;
            for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
                float dist = 0.0f;
                nearest(d.mesh, c.point(d.mesh.positions[v]), &dist);
                worst = std::max(worst, dist);
            }
            CHECK(worst < 1e-4f);
            // Undo gives the turned Part (and its axes) back.
            const glm::mat3 flipped = d.mesh.frame.axes;
            CHECK(d.undo.undo(d.mesh, d.bvh));
            CHECK(d.mesh.frame.axes != flipped || std::string(axis) == "y");
            const Symmetry before = localX(d.mesh);
            float back = 0.0f;
            for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
                float dist = 0.0f;
                nearest(d.mesh, Sculptor::copies(before)[1].point(d.mesh.positions[v]), &dist);
                back = std::max(back, dist);
            }
            CHECK(back < 1e-4f);
        }
    // An unturned Part stays unturned (the axes are not touched).
    Document d = makeDoc(ellipsoid(3));
    CHECK(registry().execute(d, "mirror", {{"axis", std::string("z")}}).ok);
    CHECK(isIdentity(d.mesh.frame.axes));
}

TEST(local_frame_invariant_set_local_axes_fixes_a_head_that_is_already_turned) {
    // A Part that arrives turned (a saved file from before the axes were kept, an import): the world axes miss its
    // counterparts; setting the axes to the turn (by degrees, or the nine numbers a gizmo gives) puts the planes right.
    Document d = turnedDoc(3);
    const glm::mat3 truth = d.mesh.frame.axes;
    CHECK(registry().execute(d, "reset_local_axes").ok);
    auto worst = [&](const Document& doc) {
        const SymCopy c = Sculptor::copies(localX(doc.mesh))[1];
        float w = 0.0f;
        for (uint32_t v = 0; v < doc.mesh.vertexCount(); ++v) {
            float dist = 0.0f;
            nearest(doc.mesh, c.point(doc.mesh.positions[v]), &dist);
            w = std::max(w, dist);
        }
        return w;
    };
    CHECK(worst(d) > 0.05f); // the world planes miss
    const size_t steps = d.undo.undoCount();
    CHECK(registry().execute(d, "set_local_axes", {{"orient", std::string("5,15,0")}}).ok);
    CHECK(d.undo.undoCount() == steps + 1);
    CHECK(worst(d) < 1e-5f);
    for (int i = 0; i < 3; ++i) CHECK(near(d.mesh.frame.axes[i], truth[i], 1e-5f));
    CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(isIdentity(d.mesh.frame.axes));
    CHECK(d.undo.redo(d.mesh, d.bvh));
    CHECK(worst(d) < 1e-5f);
    // The nine numbers (what the gizmo button sends), %.9g like the app writes them.
    CHECK(registry().execute(d, "reset_local_axes").ok);
    char buf[192];
    std::snprintf(buf, sizeof buf, "%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g", double(truth[0].x), double(truth[0].y),
                  double(truth[0].z), double(truth[1].x), double(truth[1].y), double(truth[1].z), double(truth[2].x),
                  double(truth[2].y), double(truth[2].z));
    CHECK(registry().execute(d, "set_local_axes", {{"matrix", std::string(buf)}}).ok);
    CHECK(worst(d) < 1e-5f);
    // Nothing to do when they already are that; bad input is refused and changes nothing.
    const size_t after = d.undo.undoCount();
    CHECK(registry().execute(d, "set_local_axes", {{"matrix", std::string(buf)}}).ok);
    CHECK(d.undo.undoCount() == after);
    for (const char* bad : {"1,0,0,0,1,0,0,0,-1", "2,0,0,0,2,0,0,0,2", "1,1,0,0,1,0,0,0,1", "1,0,0,0,1,0", "a,b,c,d,e,f,g,h,i",
                            "1,0,0,0,1,0,0,0,1,0", "nan,0,0,0,1,0,0,0,1"}) {
        CHECK(!registry().execute(d, "set_local_axes", {{"matrix", std::string(bad)}}).ok);
        CHECK(d.undo.undoCount() == after);
    }
    CHECK(!registry().execute(d, "set_local_axes").ok);
    for (int i = 0; i < 3; ++i) CHECK(near(d.mesh.frame.axes[i], truth[i], 1e-5f));
}

// ---- The whole frame (axes, origin, scale): composed by whole-Part transforms, Mirror, and kept by what makes or reshapes Parts ----

TEST(part_frame_rotation_about_a_pivot_moves_the_origin_like_any_point) {
    Document d = makeDoc(ellipsoid(3));
    CHECK(d.mesh.frame.identity());
    // Rotate 30 degrees about Y through (1,0,0): origin = pivot + R (origin - pivot), the axes turn by R, the scale stays 1.
    CHECK(registry().execute(d, "transform", {{"rotate", std::string("0,30,0")}, {"pivot", std::string("1,0,0")}}).ok);
    const glm::mat3 r = glm::mat3_cast(eulerRotation(glm::vec3(0.0f, 30.0f, 0.0f)));
    const glm::vec3 pivot(1.0f, 0.0f, 0.0f);
    CHECK(near(d.mesh.frame.origin, pivot + r * (glm::vec3(0.0f) - pivot), 1e-5f));
    for (int i = 0; i < 3; ++i) CHECK(near(d.mesh.frame.axes[i], r[i], 1e-5f));
    CHECK(d.mesh.frame.scale == 1.0f);
    // A move adds to the origin; a second turn composes (the origin is a point of the Part).
    const glm::vec3 o1 = d.mesh.frame.origin;
    CHECK(registry().execute(d, "transform", {{"translate", std::string("2,0,-1")}}).ok);
    CHECK(near(d.mesh.frame.origin, o1 + glm::vec3(2.0f, 0.0f, -1.0f), 1e-5f));
    const glm::vec3 o2 = d.mesh.frame.origin;
    CHECK(registry().execute(d, "transform", {{"rotate", std::string("0,0,90")}, {"pivot", std::string("origin")}}).ok);
    CHECK(near(d.mesh.frame.origin, glm::mat3_cast(eulerRotation(glm::vec3(0.0f, 0.0f, 90.0f))) * o2, 1e-4f));
    // The frame maps the Part's own coordinates: a vertex's local position never changes under whole-Part transforms.
    Document e = makeDoc(ellipsoid(3));
    const Mesh start = e.mesh;
    CHECK(registry().execute(e, "transform", {{"rotate", std::string("10,40,5")}, {"translate", std::string("1,2,3")},
                                              {"scale", std::string("1.5")}}).ok);
    const PartFrame& f = e.mesh.frame;
    CHECK(std::abs(f.scale - 1.5f) < 1e-5f);
    float worst = 0.0f;
    for (uint32_t v = 0; v < e.mesh.vertexCount(); v += 7) {
        const glm::vec3 local = glm::transpose(f.axes) * (e.mesh.positions[v] - f.origin) / f.scale;
        const glm::vec3 was = start.positions[v]; // (the original frame is the identity)
        worst = std::max(worst, glm::length(local - was));
    }
    CHECK(worst < 1e-4f);
}

TEST(part_frame_uniform_and_non_uniform_scale) {
    Document d = makeDoc(ellipsoid(3));
    // Uniform 2x about (1,0,0): origin = pivot + 2 (origin - pivot) = (-1,0,0); scale 2.
    CHECK(registry().execute(d, "transform", {{"scale", std::string("2")}, {"pivot", std::string("1,0,0")}}).ok);
    CHECK(near(d.mesh.frame.origin, glm::vec3(-1.0f, 0.0f, 0.0f), 1e-5f));
    CHECK(std::abs(d.mesh.frame.scale - 2.0f) < 1e-6f);
    CHECK(d.mesh.frame.axes == glm::mat3(1.0f));
    CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(d.mesh.frame.identity());
    // Non-uniform: scale *= cbrt(|sx sy sz|) (the volume rule; approximate for a projection).
    CHECK(registry().execute(d, "transform", {{"scale", std::string("2,1,1")}}).ok);
    CHECK(std::abs(d.mesh.frame.scale - std::cbrt(2.0f)) < 1e-6f);
    CHECK(registry().execute(d, "transform", {{"scale", std::string("1,3,2")}}).ok);
    CHECK(std::abs(d.mesh.frame.scale - std::cbrt(2.0f) * std::cbrt(6.0f)) < 1e-5f);
    // A masked (partial) scale leaves the frame alone.
    Document m = makeDoc(ellipsoid(3));
    m.mesh.mask.assign(m.mesh.vertexCount(), 0.0f);
    for (uint32_t v = 0; v < m.mesh.vertexCount(); ++v)
        if (m.mesh.positions[v].y > -1.0f) m.mesh.mask[v] = 1.0f;
    CHECK(registry().execute(m, "transform", {{"scale", std::string("2")}}).ok);
    CHECK(m.mesh.frame.identity());
}

TEST(part_frame_mirror_reflects_origin_and_keeps_scale) {
    Document d = makeDoc(ellipsoid(3));
    CHECK(registry().execute(d, "transform", {{"translate", std::string("1,2,3")}, {"scale", std::string("2")}, {"pivot", std::string("origin")}}).ok);
    const PartFrame before = d.mesh.frame;
    CHECK(registry().execute(d, "mirror", {{"axis", std::string("z")}}).ok);
    CHECK(near(d.mesh.frame.origin, glm::vec3(before.origin.x, before.origin.y, -before.origin.z), 1e-6f));
    CHECK(d.mesh.frame.scale == before.scale);
    CHECK(d.mesh.frame.axes == glm::mat3(1.0f));
    CHECK(registry().execute(d, "mirror", {{"axis", std::string("x")}, {"pivot", std::string("center")}}).ok);
    CHECK(glm::determinant(d.mesh.frame.axes) > 0.999f);
    CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(d.mesh.frame == before);
}

TEST(part_frame_duplicate_and_split_copy_it_merge_keeps_the_active_one) {
    Document d = turnedDoc(3);
    CHECK(registry().execute(d, "transform", {{"translate", std::string("1,0,0")}}).ok);
    const PartFrame f = d.mesh.frame;
    CHECK(!f.identity());
    // Duplicate: the copy (made active) has the same frame.
    CHECK(registry().execute(d, "part_duplicate").ok);
    CHECK(d.mesh.frame == f);
    CHECK(d.partMesh(0).frame == f || d.partMesh(1).frame == f);
    for (int i = 0; i < d.partCount(); ++i) CHECK(d.partMesh(i).frame == f);
    // Split: both the piece and what stays keep it.
    Document s = turnedDoc(3);
    const PartFrame sf = s.mesh.frame;
    s.mesh.mask.assign(s.mesh.vertexCount(), 0.0f);
    for (uint32_t v = 0; v < s.mesh.vertexCount(); ++v)
        if (s.mesh.positions[v].y > -1.0f) s.mesh.mask[v] = 1.0f;
    CHECK(registry().execute(s, "part_split_masked").ok);
    CHECK(s.partCount() == 2);
    for (int i = 0; i < s.partCount(); ++i) CHECK(s.partMesh(i).frame == sf);
    // Merge down: the merged Part keeps the active Part's frame, whichever Part had one.
    Document m = turnedDoc(3);
    const PartFrame mf = m.mesh.frame;
    CHECK(registry().execute(m, "part_append", {{"type", std::string("sphere")}}).ok);
    CHECK(m.mesh.frame.identity()); // (Append starts at identity)
    CHECK(registry().execute(m, "part_select", {{"index", 0.0}}).ok);
    CHECK(registry().execute(m, "part_merge_down").ok);
    CHECK(m.partCount() == 1 && m.mesh.frame == mf);
    Document m2 = makeDoc(ellipsoid(3));
    CHECK(registry().execute(m2, "part_append", {{"type", std::string("sphere")}}).ok);
    CHECK(registry().execute(m2, "part_select", {{"index", 0.0}}).ok);
    CHECK(registry().execute(m2, "transform", {{"rotate", std::string("0,20,0")}}).ok);
    const PartFrame turnedFrame = m2.mesh.frame;
    CHECK(registry().execute(m2, "part_merge_visible").ok);
    CHECK(m2.partCount() == 1 && m2.mesh.frame == turnedFrame);
}

TEST(part_frame_extract_starts_at_identity_remesh_subdivide_dynamic_keep_it) {
    // Extract: a new Part from the mask starts at identity (it is a new shell, not the Part).
    Document x = turnedDoc(3);
    x.mesh.mask.assign(x.mesh.vertexCount(), 0.0f);
    for (uint32_t v = 0; v < x.mesh.vertexCount(); ++v)
        if (x.mesh.positions[v].y > -1.0f) x.mesh.mask[v] = 1.0f;
    const PartFrame f = x.mesh.frame;
    const CommandResult extracted = registry().execute(x, "extract", {{"accept", true}});
    if (!extracted.ok) std::printf("extract: %s\n", extracted.message.c_str());
    CHECK(extracted.ok);
    CHECK(x.partCount() == 2);
    int identities = 0;
    for (int i = 0; i < x.partCount(); ++i) identities += x.partMesh(i).frame.identity();
    CHECK(identities == 1);                  // the shell
    CHECK(x.partMesh(0).frame == f);         // the source keeps its own
    // Remesh and subdivide keep the frame (and undo restores it).
    Document r = turnedDoc(3);
    const PartFrame rf = r.mesh.frame;
    CHECK(registry().execute(r, "remesh", {{"resolution", 48.0}}).ok);
    CHECK(r.mesh.frame == rf);
    CHECK(r.undo.undo(r.mesh, r.bvh));
    CHECK(r.mesh.frame == rf);
    Document s = turnedDoc(2);
    const PartFrame sf = s.mesh.frame;
    CHECK(registry().execute(s, "subdivide").ok);
    CHECK(s.mesh.frame == sf);
    // Dynamic topology (a stroke that adds and removes triangles) keeps it.
    Document y = turnedDoc(3);
    const PartFrame yf = y.mesh.frame;
    y.sculptor.dyntopo.enabled = true;
    y.sculptor.dyntopo.detail = 0.6f;
    CHECK(y.sculptor.beginStroke(y.mesh, "Standard"));
    DabParams p;
    p.center = y.mesh.positions[0];
    p.viewDir = glm::normalize(symmetryPivot(y.mesh) - p.center);
    p.radius = 0.4f;
    p.strength = 0.8f;
    y.sculptor.dab(y.mesh, y.bvh, BrushType::Standard, p, Symmetry{false, false, false});
    y.undo.push(y.sculptor.endStroke());
    CHECK(y.mesh.frame == yf);
}
