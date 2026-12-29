// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Symmetry that follows the bind pose (core/Skeleton.h BindMirror; requested by Hameron): on a posed rigged Part a mirrored
// stroke lands where the bind pose's mirror image is. The promises: a dab on the unposed arm lands on the matching vertices
// of the raised one; brush directions follow the bones; the unposed state, an unrigged Part and a dab the bind pose can't
// follow (nothing near, fingers touching) are exactly the plain mirror; a mirrored stroke on a posed rig is symmetric in the
// bind pose (the sculpted displacement of matching vertices agrees); a degenerate skin never gives NaN.
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Primitives.h"
#include "core/Skeleton.h"
#include "core/Sculpt.h"

#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace sf;

namespace {

// A sphere (icosphere level 6, 82k triangles, mirror-symmetric in X) skinned to Root, arm_l (x = +0.4) and arm_r (x = -0.4):
// arm_l holds x > 0.25, arm_r x < -0.25, blended smoothly over 0.3 between them and the Root.
Document skinnedFigure(int level = 6) {
    Document d = makeDoc(makeIcosphere(level));
    auto skel = std::make_shared<Skeleton>();
    skel->name = "Figure";
    skel->joints.push_back({"Root", "Root", -1, glm::mat4(1.0f), glm::mat4(1.0f)});
    skel->joints.push_back({"arm_l", "Root/arm_l", 0, glm::translate(glm::mat4(1.0f), glm::vec3(0.4f, 0, 0)), glm::mat4(1.0f)});
    skel->joints.push_back({"arm_r", "Root/arm_r", 0, glm::translate(glm::mat4(1.0f), glm::vec3(-0.4f, 0, 0)), glm::mat4(1.0f)});
    skel->finalize();
    std::vector<int> ji;
    std::vector<float> jw;
    for (const glm::vec3& p : d.mesh.positions) {
        const float t = glm::smoothstep(0.1f, 0.4f, std::abs(p.x));
        ji.insert(ji.end(), {0, p.x >= 0.0f ? 1 : 2});
        jw.insert(jw.end(), {1.0f - t, t});
    }
    auto weights = std::make_shared<SkinWeights>();
    packInfluences(ji, jw, 2, d.mesh.vertexCount(), 0, *weights);
    auto rig = std::make_shared<SkinRig>();
    rig->skeleton = skel;
    rig->weights = weights;
    rig->pose.assign(3, glm::quat(1, 0, 0, 0));
    d.mesh.skin = rig;
    return d;
}

const CommandRegistry& registry() {
    static CommandRegistry r;
    return r;
}

// arm_l raised (turned 70 degrees about Z at its joint).
void raiseLeft(Document& d) { CHECK(registry().execute(d, "skeleton_pose", {{"joint", std::string("arm_l")}, {"rotate", std::string("0,0,70")}}).ok); }

Symmetry xSym() {
    Symmetry s;
    s.x = true;
    return s;
}

// Vertices wholly on one arm (a single joint, weight 1).
std::vector<uint32_t> armVertices(const Mesh& m, int joint) {
    std::vector<uint32_t> out;
    const SkinWeights& w = *m.skin->weights;
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        if (w.weights[v].x == 1.0f && w.joints[v].x == joint) out.push_back(v);
    return out;
}

} // namespace

// A dab on arm_r (still in the bind pose) mirrors onto the matching place of the raised arm_l: for every sampled vertex of
// arm_r the copy's point is that vertex's bind-pose mirror vertex, as posed (to float precision); the plain mirror is
// nowhere near it.
TEST(skeleton_bind_symmetry_dab_lands_on_the_matching_vertices) {
    Document d = skinnedFigure();
    const std::vector<glm::vec3> bind = d.mesh.positions;
    const std::vector<uint32_t> mirror = geom::mirrorMapX(d.mesh);
    raiseLeft(d);
    const std::shared_ptr<const BindMirror> bm = makeBindMirror(d.mesh);
    CHECK(bm != nullptr);
    const std::vector<SymCopy> plain = symmetryCopies(xSym());
    const std::vector<uint32_t> arm = armVertices(d.mesh, 2);
    CHECK(arm.size() > 2000);
    std::vector<SymCopy> copies;
    float worst = 0.0f, plainOff = 1e30f;
    size_t tried = 0;
    for (size_t i = 0; i < arm.size(); i += 17) {
        const uint32_t v = arm[i], w = mirror[v];
        if (w == ~0u) continue;
        CHECK(bindMirrorCopies(*bm, d.mesh, d.bvh, d.mesh.positions[v], 0.1f, plain, false, copies));
        CHECK(copies.size() == 2 && copies[0].identity());
        worst = std::max(worst, glm::distance(copies[1].point(d.mesh.positions[v]), d.mesh.positions[w]));
        plainOff = std::min(plainOff, glm::distance(plain[1].point(d.mesh.positions[v]), d.mesh.positions[w]));
        ++tried;
    }
    std::printf("  bind symmetry: %zu dabs, worst landing error %.2g, plain mirror's nearest miss %.2g\n", tried, double(worst), double(plainOff));
    CHECK(tried > 100);
    CHECK(worst < 1e-4f);
    // (The plain mirror puts the dab in the air or on the wrong part of the raised arm: at least 0.1 off for the arm's vertices
    // beyond the joint; the nearest miss over all of them is the vertices near the joint, which barely moved.)
    CHECK(plainOff < 0.2f);
    CHECK(glm::distance(plain[1].point(d.mesh.positions[arm.back()]), d.mesh.positions[mirror[arm.back()]]) > 0.1f);
}

// The brush direction follows the bones: the mirror copy turns an arm_r surface normal into the raised arm_l's normal at the
// matching vertex (the same side of the surface, near-parallel), and the copy still mirrors (det -1).
TEST(skeleton_bind_symmetry_directions_follow_the_bones) {
    Document d = skinnedFigure();
    const std::vector<uint32_t> mirror = geom::mirrorMapX(d.mesh);
    raiseLeft(d);
    const std::shared_ptr<const BindMirror> bm = makeBindMirror(d.mesh);
    CHECK(bm != nullptr);
    const std::vector<SymCopy> plain = symmetryCopies(xSym());
    std::vector<SymCopy> copies;
    float worst = 1.0f;
    size_t tried = 0;
    const std::vector<uint32_t> arm = armVertices(d.mesh, 2);
    for (size_t i = 0; i < arm.size(); i += 29) {
        const uint32_t v = arm[i], w = mirror[v];
        if (w == ~0u || d.mesh.skin->weights->weights[w].x != 1.0f) continue; // (the raised arm's rigid part: its normals only turn)
        CHECK(bindMirrorCopies(*bm, d.mesh, d.bvh, d.mesh.positions[v], 0.1f, plain, false, copies));
        CHECK(glm::determinant(copies[1].m) < 0.0f);
        const glm::vec3 n = glm::normalize(copies[1].dir(d.mesh.normals[v]));
        worst = std::min(worst, glm::dot(n, glm::normalize(d.mesh.normals[w])));
        ++tried;
    }
    std::printf("  bind symmetry: %zu normals, least agreement %.4f\n", tried, double(worst));
    CHECK(tried > 50);
    CHECK(worst > 0.995f);
}

// The unposed state, a Part with no skin and a pose that doesn't move the dab's place are the plain mirror exactly.
TEST(skeleton_bind_symmetry_unposed_and_unrigged_are_the_plain_mirror) {
    Document d = skinnedFigure();
    CHECK(makeBindMirror(d.mesh) == nullptr); // at bind: nothing to follow
    Document plainDoc = makeDoc(makeIcosphere(6));
    CHECK(makeBindMirror(plainDoc.mesh) == nullptr); // unrigged
    // Posed: a dab on the chest (Root only, never moved) mirrors across the plane, to the bit.
    raiseLeft(d);
    const std::shared_ptr<const BindMirror> bm = makeBindMirror(d.mesh);
    CHECK(bm != nullptr);
    const std::vector<SymCopy> plain = symmetryCopies(xSym());
    std::vector<SymCopy> copies;
    const uint32_t chest = geom::mirrorMapX(d.mesh).empty() ? 0 : [&] {
        uint32_t best = 0;
        for (uint32_t v = 1; v < d.mesh.vertexCount(); ++v)
            if (std::abs(d.mesh.positions[v].x - 0.05f) + std::abs(d.mesh.positions[v].y) < std::abs(d.mesh.positions[best].x - 0.05f) + std::abs(d.mesh.positions[best].y)) best = v;
        return best;
    }();
    CHECK(d.mesh.skin->weights->weights[chest].x < 1.0f || d.mesh.skin->weights->joints[chest].x == 0);
    CHECK(bindMirrorCopies(*bm, d.mesh, d.bvh, d.mesh.positions[chest], 0.1f, plain, false, copies));
    const glm::vec3 c = d.mesh.positions[chest];
    CHECK(glm::distance(copies[1].point(c), plain[1].point(c)) < 1e-4f);
    CHECK(glm::distance(copies[1].dir(glm::vec3(0.3f, 0.5f, 0.2f)), plain[1].dir(glm::vec3(0.3f, 0.5f, 0.2f))) < 1e-4f);
    // Back at the bind pose it is null again (the sculptor's path is the untouched one).
    CHECK(registry().execute(d, "skeleton_reset").ok);
    CHECK(makeBindMirror(d.mesh) == nullptr);
}

// The jump guard: a mirror image with no bind-pose vertex within reach (the dab in the air, reach too small, the other limb
// out of reach) keeps the plain copy to the bit, and a skin that cannot be inverted never gives a NaN.
TEST(skeleton_bind_symmetry_falls_back_to_the_plain_copy) {
    Document d = skinnedFigure();
    raiseLeft(d);
    const std::shared_ptr<const BindMirror> bm = makeBindMirror(d.mesh);
    CHECK(bm != nullptr);
    const std::vector<SymCopy> plain = symmetryCopies(xSym());
    std::vector<SymCopy> copies;
    const uint32_t v = armVertices(d.mesh, 2)[100];
    // In the air: nothing near the dab.
    CHECK(bindMirrorCopies(*bm, d.mesh, d.bvh, glm::vec3(-6.0f, 3.0f, 2.0f), 0.1f, plain, false, copies));
    CHECK(copies[1].m == plain[1].m && copies[1].offset == glm::vec3(0.0f));
    // Reach smaller than the mesh's spacing: the mirror image has no vertex within it.
    CHECK(bindMirrorCopies(*bm, d.mesh, d.bvh, d.mesh.positions[v] + glm::vec3(0, 0, 0.004f), 0.0005f, plain, false, copies));
    CHECK(copies[1].m == plain[1].m && copies[1].offset == glm::vec3(0.0f));
    // A dab whose bind-pose mirror image is out of reach of the surface: a Part whose rest shape was moved (the other limb
    // is not where the mirror says), the dab keeps the plain world mirror instead of landing on whatever is nearest.
    Document e = skinnedFigure();
    raiseLeft(e);
    auto rest = std::make_shared<SkinRest>(*e.mesh.skin->rest);
    for (glm::vec3& p : rest->base)
        if (p.x > 0.0f) p.x += 5.0f; // the left half of the bind pose far away: arm_r's mirror image is nowhere
    auto rig = std::make_shared<SkinRig>(*e.mesh.skin);
    rig->rest = rest;
    e.mesh.skin = rig;
    const std::shared_ptr<const BindMirror> far = makeBindMirror(e.mesh);
    CHECK(far != nullptr);
    CHECK(bindMirrorCopies(*far, e.mesh, e.bvh, e.mesh.positions[v], 0.1f, plain, false, copies));
    CHECK(copies[1].m == plain[1].m && copies[1].offset == glm::vec3(0.0f));
    // A zero-scale joint (a singular blended matrix) at the dab: the plain copy, finite.
    Document f = skinnedFigure();
    raiseLeft(f);
    auto sk = std::make_shared<SkinRig>(*f.mesh.skin);
    sk->pose[2] = glm::quat(1, 0, 0, 0);
    std::shared_ptr<const BindMirror> m2 = makeBindMirror(f.mesh);
    CHECK(m2 != nullptr);
    BindMirror broken = *m2;
    broken.skin.assign(broken.skin.size(), glm::mat4(0.0f));
    CHECK(bindMirrorCopies(broken, f.mesh, f.bvh, f.mesh.positions[v], 0.1f, plain, false, copies));
    for (const SymCopy& c : copies) CHECK(std::isfinite(c.offset.x + c.offset.y + c.offset.z + c.m[0].x + c.m[1].y + c.m[2].z));
    CHECK(copies[1].m == plain[1].m);
}

// A real stroke: a Standard dab on arm_r with X symmetry on the posed figure displaces the raised arm_l at the matching
// vertices, as much as it displaces arm_r (the displacement of vertex v and of its bind-pose mirror agree), and the
// unposed figure's result equals the plain mirror's (bit for bit: the bind path is not taken).
TEST(skeleton_bind_symmetry_a_stroke_follows_the_raised_arm) {
    // Modes: unposed; posed with Symmetry follows bind pose; posed with it off (the world plane: the mirror falls in the air).
    for (const int mode : {0, 1, 2}) {
        const bool posed = mode > 0, follow = mode == 1;
        Document d = skinnedFigure(5);
        const std::vector<uint32_t> mirror = geom::mirrorMapX(d.mesh);
        if (posed) raiseLeft(d);
        const std::vector<glm::vec3> before = d.mesh.positions;
        Symmetry sym = xSym();
        const std::shared_ptr<const BindMirror> bm = makeBindMirror(d.mesh);
        CHECK((bm != nullptr) == posed);
        sym.bind = bm != nullptr && follow;
        d.sculptor.setBindMirror(bm);
        const uint32_t target = armVertices(d.mesh, 2)[armVertices(d.mesh, 2).size() / 2];
        DabParams p;
        p.center = before[target];
        p.viewDir = -glm::normalize(d.mesh.normals[target]);
        p.radius = 0.15f;
        p.strength = 0.8f;
        CHECK(d.sculptor.beginStroke(d.mesh, "dab"));
        d.sculptor.dab(d.mesh, d.bvh, BrushType::Inflate, p, sym);
        d.undo.push(d.sculptor.endStroke());
        double mine = 0, theirs = 0, agree = 0;
        size_t counted = 0;
        for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
            const float a = glm::distance(d.mesh.positions[v], before[v]);
            if (a < 1e-6f || mirror[v] == ~0u) continue;
            const float b = glm::distance(d.mesh.positions[mirror[v]], before[mirror[v]]);
            mine += a;
            theirs += b;
            agree += std::abs(a - b);
            ++counted;
        }
        std::printf("  bind symmetry stroke (mode %d): %zu moved, total %.3f vs mirror %.3f, mismatch %.3f\n", mode, counted, mine, theirs, agree);
        CHECK(counted > 20);
        if (mode < 2) CHECK(agree < 0.15 * (mine + theirs)); // matching vertices move alike
        else CHECK(agree > 0.5 * (mine + theirs));            // (off: the world plane's copy misses the raised arm)
    }
}

TEST(skeleton_bind_symmetry_unposed_stroke_equals_plain_mirror) {
    Document a = skinnedFigure(5), b = skinnedFigure(5);
    b.mesh.skin = nullptr; // the same mesh, unrigged
    Symmetry sa = xSym(), sb = xSym();
    const std::shared_ptr<const BindMirror> bm = makeBindMirror(a.mesh);
    CHECK(bm == nullptr);
    sa.bind = false;
    a.sculptor.setBindMirror(bm);
    DabParams p;
    p.center = glm::normalize(glm::vec3(-0.8f, 0.3f, 0.5f));
    p.viewDir = -p.center;
    p.radius = 0.2f;
    p.strength = 0.7f;
    for (Document* d : {&a, &b}) {
        CHECK(d->sculptor.beginStroke(d->mesh, "dab"));
        d->sculptor.dab(d->mesh, d->bvh, BrushType::Inflate, p, d == &a ? sa : sb);
        d->undo.push(d->sculptor.endStroke());
    }
    CHECK(a.mesh.positions.size() == b.mesh.positions.size() &&
          std::memcmp(a.mesh.positions.data(), b.mesh.positions.data(), a.mesh.positions.size() * sizeof(glm::vec3)) == 0);
}

// Floor-tier interactivity: per-dab cost of the bind-pose mirror on a dense posed rig (the timings are printed;
// SF_SKELETON_BENCH=1 runs the 1.3M-triangle case, else a 330k one keeps the suite quick). A resolved dab costs two
// nearest-vertex lookups per copy, so it must stay a small fraction of the dab; the plain path (bind off) is the baseline.
TEST(skeleton_bind_symmetry_dab_timing) {
    const bool big = std::getenv("SF_SKELETON_BENCH") != nullptr;
    Document d = skinnedFigure(big ? 8 : 7);
    raiseLeft(d);
    const std::shared_ptr<const BindMirror> bm = makeBindMirror(d.mesh);
    CHECK(bm != nullptr);
    d.sculptor.setBindMirror(bm);
    const std::vector<uint32_t> arm = armVertices(d.mesh, 2);
    double ms[2] = {1e30, 1e30}; // the best of five rounds, the two modes in turns: a stall on a shared machine hits one round, not the result
    const int dabs = 120;
    for (int round = 0; round < 5; ++round)
        for (int mode = 0; mode < 2; ++mode) { // 0: world plane (bind off), 1: follows the bind pose
            Symmetry sym = xSym();
            sym.bind = mode == 1;
            CHECK(d.sculptor.beginStroke(d.mesh, "dabs"));
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < dabs; ++i) {
                const uint32_t v = arm[(size_t(i) * 97) % arm.size()];
                DabParams p;
                p.center = d.mesh.positions[v];
                p.viewDir = -glm::normalize(d.mesh.normals[v]);
                p.radius = 0.04f;
                p.strength = 0.2f;
                d.sculptor.dab(d.mesh, d.bvh, BrushType::Inflate, p, sym);
            }
            ms[mode] = std::min(ms[mode], std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / dabs);
            d.undo.push(d.sculptor.endStroke());
            d.undo.undo(d.mesh, d.bvh); // (every round starts on the same mesh)
        }
    const uint32_t v = arm[arm.size() / 3];
    std::vector<SymCopy> copies;
    const std::vector<SymCopy> plain = symmetryCopies(xSym());
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 2000; ++i) bindMirrorCopies(*bm, d.mesh, d.bvh, d.mesh.positions[v], 0.08f, plain, false, copies);
    const double resolveUs = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / 2000.0;
    std::printf("  bind symmetry timing: %zu triangles, dab with world plane %.3f ms, following the bind pose %.3f ms, resolve alone %.1f us\n",
                d.mesh.triangleCount(), ms[0], ms[1], resolveUs);
    CHECK(resolveUs < timeLimit(200.0));
#ifndef SF_IOS // (a ratio of two wall-clock runs: the iPad simulator's shared Mac does not hold it; the dabs above still run)
    if (!SF_SANITIZED_BUILD) CHECK(ms[1] < ms[0] * 1.5 + 0.5); // (a sanitizer build's times say nothing)
#endif
}
