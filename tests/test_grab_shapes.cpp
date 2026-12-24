// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What Bend, Rigid Carry, Edge reach and Drift promise (core/GrabShapes.h).
#include "GeomInvariants.h"

#include "core/BrushRecipe.h"
#include "core/Commands.h"
#include "core/GrabShapes.h"
#include "core/Benchmark.h"
#include "core/Micro.h"
#include "core/PathStroke.h"
#include "core/ThreadPool.h"

#include <glm/gtc/constants.hpp>

using namespace sf;
using namespace sf::geom;

namespace {

constexpr Symmetry kNone{false, false, false};
const float kTau = glm::two_pi<float>();

// A closed cylinder along +Y from y = 0 to 1, radius r: rings x around, plus capped ends.
void addCylinder(Mesh& m, float r, int around, int along, float x0 = 0.0f) {
    const uint32_t base = uint32_t(m.positions.size());
    const int caps = 6, rows = along + 1 + 2 * caps;
    for (int j = 0; j < rows; ++j) {
        float y, k = 1.0f;
        if (j < caps) y = 0.0f, k = float(j + 1) / float(caps + 1);
        else if (j > caps + along) y = 1.0f, k = float(rows - j) / float(caps + 1);
        else y = float(j - caps) / float(along);
        for (int i = 0; i < around; ++i) {
            const float a = kTau * float(i) / float(around);
            m.positions.push_back({x0 + r * k * std::cos(a), y, r * k * std::sin(a)});
        }
    }
    const auto at = [&](int i, int j) { return base + uint32_t(j * around + (i % around)); };
    for (int j = 0; j + 1 < rows; ++j)
        for (int i = 0; i < around; ++i) {
            m.triangles.push_back({at(i, j), at(i, j + 1), at(i + 1, j + 1)});
            m.triangles.push_back({at(i, j), at(i + 1, j + 1), at(i + 1, j)});
        }
    const uint32_t lo = uint32_t(m.positions.size());
    m.positions.push_back({x0, 0.0f, 0.0f});
    m.positions.push_back({x0, 1.0f, 0.0f});
    for (int i = 0; i < around; ++i) {
        m.triangles.push_back({lo, at(i, 0), at(i + 1, 0)});
        m.triangles.push_back({lo + 1, at(i + 1, rows - 1), at(i, rows - 1)});
    }
}

Document docOf(Mesh m) {
    m.rebuildTopology();
    m.recomputeAllNormals();
    BVH b;
    b.build(m);
    Document d;
    d.setMesh(std::move(m), "Sculpt", &b);
    return d;
}

DabParams press(glm::vec3 at, float radius) {
    DabParams p;
    p.center = at;
    p.viewDir = {0.0f, 0.0f, -1.0f};
    p.radius = radius;
    p.strength = 0.5f;
    return p;
}

// One whole drag, in `steps` moves.
void drag(Document& d, BrushType type, const DabParams& p, glm::vec3 by, Symmetry sym = kNone, int steps = 4) {
    d.sculptor.beginStroke(d.mesh, brushName(type));
    d.sculptor.beginGrab(d.mesh, d.bvh, p, sym, type);
    for (int i = 0; i < steps; ++i) d.sculptor.grab(d.mesh, d.bvh, by / float(steps));
    UndoRecord r = d.sculptor.endStroke();
    if (!r.empty()) d.undo.push(std::move(r));
}

glm::vec3 ringCentre(const Mesh& m, int row, int around) {
    glm::vec3 c(0.0f);
    for (int i = 0; i < around; ++i) c += m.positions[size_t(row * around + i)];
    return c / float(around);
}

float aspect(const Mesh& m, const std::vector<glm::vec3>& pos, size_t t) {
    const glm::uvec3 f = m.triangles[t];
    const float a = glm::distance(pos[f.x], pos[f.y]), b = glm::distance(pos[f.y], pos[f.z]), c = glm::distance(pos[f.z], pos[f.x]);
    const float area = 0.5f * glm::length(glm::cross(pos[f.y] - pos[f.x], pos[f.z] - pos[f.x]));
    return area > 0.0f ? std::max({a, b, c}) * (a + b + c) / area : 1e30f;
}

// The largest relative change of the distance between sampled vertex pairs within `radius` of `at` (before).
float pairChange(const std::vector<glm::vec3>& before, const Mesh& m, glm::vec3 at, float radius) {
    std::vector<uint32_t> in;
    for (uint32_t v = 0; v < before.size(); ++v)
        if (glm::distance(before[v], at) < radius) in.push_back(v);
    float worst = 0.0f;
    for (size_t i = 0; i < in.size(); i += 97)
        for (size_t j = i + 53; j < in.size(); j += 211) {
            const float a = glm::distance(before[in[i]], before[in[j]]);
            if (a < 0.25f * radius) continue;
            worst = std::max(worst, std::abs(glm::distance(m.positions[in[i]], m.positions[in[j]]) - a) / a);
        }
    return worst;
}

} // namespace

TEST(bend_cylinder_keeps_length_and_thickness) {
    constexpr int kAround = 96, kAlong = 300, kCaps = 6;
    Mesh m;
    addCylinder(m, 0.1f, kAround, kAlong);
    Document d = docOf(std::move(m));
    const std::vector<glm::vec3> before = d.mesh.positions;
    DabParams p = press({0.0f, 0.3f, 0.1f}, 0.3f);
    drag(d, BrushType::Bend, p, {0.3f * 60.0f / 90.0f, 0.0f, 0.0f}); // 60 degrees
    const auto row = [&](float y) { return kCaps + int(std::lround(y * kAlong)); };
    const glm::vec3 tip = glm::normalize(ringCentre(d.mesh, row(0.95f), kAround) - ringCentre(d.mesh, row(0.7f), kAround));
    const float turned = glm::degrees(std::acos(std::clamp(tip.y, -1.0f, 1.0f)));
    float length = 0.0f, worstRadius = 0.0f;
    for (int j = kCaps; j < kCaps + kAlong; ++j)
        length += glm::distance(ringCentre(d.mesh, j, kAround), ringCentre(d.mesh, j + 1, kAround));
    for (int j = kCaps; j <= kCaps + kAlong; ++j) {
        const glm::vec3 c = ringCentre(d.mesh, j, kAround);
        for (int i = 0; i < kAround; ++i)
            worstRadius = std::max(worstRadius, std::abs(glm::distance(d.mesh.positions[size_t(j * kAround + i)], c) - 0.1f) / 0.1f);
    }
    std::printf("    bend 60: tip turned %.2f deg, length %.4f, radius off %.2f%%, tip x %.3f\n", turned, length, 100 * worstRadius,
                ringCentre(d.mesh, row(0.95f), kAround).x);
    CHECK(std::abs(turned - 60.0f) < 2.0f);
    CHECK(ringCentre(d.mesh, row(0.95f), kAround).x > 0.2f); // (towards the drag)
    CHECK(std::abs(length - 1.0f) < 0.01f);
    CHECK(worstRadius < 0.03f);
    CHECK(glm::distance(ringCentre(d.mesh, row(0.05f), kAround), glm::vec3(0.0f, 0.05f, 0.0f)) < 1e-6f); // the base stays
    CHECK(nonFinite(d.mesh) == size_t(0));
    CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(d.mesh.positions == before);
}

TEST(bend_finger_sideways_either_way_and_from_any_view) {
    constexpr int kAround = 96, kAlong = 300, kCaps = 6;
    Mesh m;
    addCylinder(m, 0.1f, kAround, kAlong);
    const auto tipRow = size_t(kCaps + int(0.95f * kAlong));
    // Seen from the front and from a side, dragged to either side across the screen: the tip goes where the pen goes.
    for (const glm::vec3 view : {glm::vec3(0.0f, 0.0f, -1.0f), glm::vec3(-1.0f, 0.0f, 0.0f), glm::normalize(glm::vec3(-1.0f, -0.3f, -1.0f))})
        for (const float way : {1.0f, -1.0f}) {
            Document d = docOf(m);
            const glm::vec3 right = glm::normalize(glm::cross(view, glm::vec3(0.0f, 1.0f, 0.0f)));
            const glm::vec3 front = glm::normalize(glm::vec3(-view.x, 0.0f, -view.z));
            DabParams p = press(front * 0.1f + glm::vec3(0.0f, 0.3f, 0.0f), 0.3f);
            p.viewDir = view;
            drag(d, BrushType::Bend, p, right * (0.2f * way));
            const glm::vec3 tip = ringCentre(d.mesh, int(tipRow), kAround);
            CHECK(glm::dot(tip, right) * way > 0.2f);
            CHECK(std::abs(glm::dot(tip, front)) < 0.02f);
        }
}

TEST(bend_of_a_blob_picks_the_press_normal_and_stays_put) {
    const auto& fixture = denseSphereFixture();
    const glm::vec3 at = glm::normalize(glm::vec3(0.3f, 0.2f, 0.93f));
    constexpr float R = 0.3f;
    DabParams p = press(at, R);
    const glm::vec3 across = glm::normalize(glm::cross(at, glm::vec3(0.0f, 1.0f, 0.0f)));
    const auto run = [&](const std::vector<glm::vec3>& moves) {
        Document d = denseSphere();
        d.sculptor.beginStroke(d.mesh, "Bend");
        d.sculptor.beginGrab(d.mesh, d.bvh, p, kNone, BrushType::Bend);
        for (const glm::vec3& by : moves) d.sculptor.grab(d.mesh, d.bvh, by);
        d.undo.push(d.sculptor.endStroke());
        return d;
    };
    const glm::vec3 end = across * 0.2f;
    const Document straight = run({end});
    // The same end point after a jittery start the other way, or a loop: the same shape.
    const Document jitter = run({-across * 0.01f, glm::vec3(0.0f, 0.012f, 0.0f), end + across * 0.01f - glm::vec3(0.0f, 0.012f, 0.0f)});
    CHECK(maxMove(straight.mesh.positions, jitter.mesh) < 1e-5f);
    // Drag turned a little: the result turns a little, no jump.
    const Document turned = run({across * 0.2f + glm::vec3(0.0f, 0.01f, 0.0f)});
    CHECK(maxMove(straight.mesh.positions, turned.mesh) < 0.05f);
    // The pressed bump leans with the pen and the far side of the blob stays.
    size_t farMoved = 0;
    glm::vec3 lean(0.0f);
    for (uint32_t v = 0; v < fixture.mesh.positions.size(); ++v) {
        const glm::vec3 d = straight.mesh.positions[v] - fixture.mesh.positions[v];
        lean += d;
        farMoved += glm::dot(fixture.mesh.positions[v], at) < 0.0f && glm::length(d) > 1e-6f;
    }
    CHECK(farMoved == size_t(0));
    CHECK(glm::dot(lean, across) > 0.0f);
    CHECK(flippedFaces(fixture.mesh.positions, straight.mesh) == size_t(0));
    CHECK(nonFinite(straight.mesh) == size_t(0));
}

TEST(bend_leaves_the_next_finger_and_folds_nothing_at_90) {
    for (const int around : {96, 16}) { // dense and coarse
        const int along = around * 3;
        Mesh m;
        addCylinder(m, 0.1f, around, along);
        const size_t first = m.positions.size();
        addCylinder(m, 0.1f, around, along, 0.25f);
        Document d = docOf(std::move(m));
        const std::vector<glm::vec3> before = d.mesh.positions;
        drag(d, BrushType::Bend, press({0.0f, 0.3f, 0.1f}, 0.3f), {-0.3f, 0.0f, 0.0f});
        size_t neighbour = 0;
        for (size_t v = first; v < before.size(); ++v) neighbour += d.mesh.positions[v] != before[v];
        const size_t folds = foldedFaces(before, d.mesh);
        std::printf("    bend 90, %d around: neighbour moved %zu, folds %zu\n", around, neighbour, folds);
        CHECK(neighbour == size_t(0));
        CHECK(folds == size_t(0));
        CHECK(maxMove(before, d.mesh) > 0.3f);
    }
}

TEST(bend_of_a_dense_limb_is_the_same_every_time) { // (its region is walked by several threads)
    Mesh m;
    addCylinder(m, 0.1f, 384, 600);
    const auto run = [&](float tipDrag) {
        Document d = docOf(m);
        drag(d, BrushType::Bend, press({0.0f, 0.3f, 0.1f}, 0.3f), {tipDrag, 0.0f, 0.0f});
        return d.mesh.positions;
    };
    const std::vector<glm::vec3> first = run(0.2f);
    CHECK(first != m.positions);
    for (int i = 0; i < 4; ++i) CHECK(run(0.2f) == first);
}

TEST(bend_and_carry_with_mirrored_regions_that_meet_match_one_thread) {
    const Symmetry x{true, false, false};
    for (const BrushType type : {BrushType::Bend, BrushType::Carry})
        for (const glm::vec3 at : {glm::vec3(0.0f, 0.2f, 1.0f), glm::vec3(0.15f, 0.2f, 1.0f)}) { // (on the plane, beside it)
            const auto run = [&] {
                Document d = denseSphere();
                drag(d, type, press(glm::normalize(at), 0.4f), {0.08f, -0.1f, 0.0f}, x);
                return d.mesh.positions;
            };
            const std::vector<glm::vec3> many = run();
            const PoolInline oneThread;
            CHECK(run() == many);
            CHECK(many != denseSphere().mesh.positions);
        }
}

TEST(bend_of_nothing_changes_nothing) {
    Mesh m;
    addCylinder(m, 0.1f, 32, 60);
    Document d = docOf(std::move(m));
    const std::vector<glm::vec3> before = d.mesh.positions;
    drag(d, BrushType::Bend, press({0.0f, 0.3f, 0.1f}, 0.3f), {0.0f, 0.0f, 0.0f});
    CHECK(d.mesh.positions == before);
}

TEST(carry_moves_a_bump_as_one_piece) {
    Document base = denseSphere();
    const glm::vec3 at(0.0f, 0.0f, 1.0f);
    for (uint32_t v = 0; v < base.mesh.vertexCount(); ++v) {
        const glm::vec3 q = base.mesh.positions[v];
        const float t = glm::distance(q, at) / 0.2f;
        if (t < 1.0f) base.mesh.positions[v] = q * (1.0f + 0.08f * (1.0f - t * t) * (1.0f - t * t));
    }
    base.mesh.recomputeAllNormals();
    base.bvh.build(base.mesh);
    const Mesh bumped = base.mesh;
    const std::vector<glm::vec3> before = bumped.positions;
    const float R = 0.4f;
    const DabParams p = press({0.0f, 0.0f, 1.08f}, R);

    float change[2];
    int i = 0;
    for (const BrushType type : {BrushType::Carry, BrushType::Move}) {
        Document d = docOf(bumped);
        drag(d, type, p, {0.3f * R, 0.0f, 0.0f});
        change[i++] = pairChange(before, d.mesh, p.center, 0.25f);
        if (type != BrushType::Carry) continue;
        float worst = 0.0f;
        for (size_t t = 0; t < d.mesh.triangleCount(); ++t)
            worst = std::max(worst, aspect(d.mesh, d.mesh.positions, t) / aspect(d.mesh, before, t));
        const EdgeReport e = edgeOutliers(d.mesh, before, {p.center}, R, meanEdge(d.mesh));
        std::printf("    carry: worst aspect x%.2f, spikes %d (%.3f), flips %zu\n", worst, e.spikes, e.worst, flippedFaces(before, d.mesh));
        CHECK(worst < 3.0f);
        CHECK(e.spikes == 0);
        CHECK(flippedFaces(before, d.mesh) == size_t(0));
    }
    std::printf("    bump pair distances changed: carry %.3f%%, move %.2f%%\n", 100 * change[0], 100 * change[1]);
    CHECK(change[0] < 0.005f);
    CHECK(change[1] > 0.05f);

    { // Turn with drag, a long drag: the core turns at most 45 degrees and stays rigid
        Document d = docOf(bumped);
        DabParams q = p;
        q.carryTurn = true;
        drag(d, BrushType::Carry, q, {2.0f * R, 0.0f, 0.0f});
        uint32_t a = 0, b = 0;
        float da = 1e9f, db = 1e9f;
        for (uint32_t v = 0; v < before.size(); ++v) {
            const float x = glm::distance(before[v], p.center), y = glm::distance(before[v], glm::vec3(0.1f, 0.0f, 1.0f));
            if (x < da) da = x, a = v;
            if (y < db) db = y, b = v;
        }
        const float turned = glm::degrees(std::acos(std::clamp(
            glm::dot(glm::normalize(before[b] - before[a]), glm::normalize(d.mesh.positions[b] - d.mesh.positions[a])), -1.0f, 1.0f)));
        const float rigid = pairChange(before, d.mesh, p.center, 0.15f); // (a long drag keeps a smaller core)
        CHECK(maxMove(before, d.mesh) <= 2.6f * R); // (the turn adds no more than the core's own swing)
        std::printf("    turn: core turned %.1f deg, pairs %.3f%%\n", turned, 100 * rigid);
        CHECK(turned > 20.0f);
        CHECK(turned <= 45.1f);
        CHECK(rigid < 0.005f);
    }
    { // solid to the rim, pulled out: no face turns over
        Document d = docOf(bumped);
        DabParams q = p;
        q.solidCore = 1.0f;
        drag(d, BrushType::Carry, q, {0.0f, 0.0f, 0.3f * R});
        CHECK(flippedFaces(before, d.mesh) == size_t(0));
    }
}

TEST(grab_shapes_mirror_mask_and_edge) {
    const glm::vec3 side = glm::normalize(glm::vec3(0.45f, 0.3f, 0.85f)), seam = glm::normalize(glm::vec3(0.0f, 0.3f, 0.95f));
    for (const BrushType type : {BrushType::Carry, BrushType::Bend})
        for (const glm::vec3 at : {side, seam}) {
            Document d = denseSphere();
            const std::vector<glm::vec3> before = d.mesh.positions;
            const std::vector<uint32_t> mirror = mirrorMapX(d.mesh);
            d.mesh.ensureMask();
            for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) d.mesh.mask[v] = d.mesh.positions[v].y > 0.35f ? 1.0f : 0.0f;
            drag(d, type, press(at, 0.2f), {at.x == 0.0f ? 0.0f : 0.05f, -0.06f, 0.0f}, Symmetry{true, false, false});
            size_t maskedMoved = 0;
            for (uint32_t v = 0; v < before.size(); ++v) maskedMoved += before[v].y > 0.35f && d.mesh.positions[v] != before[v];
            const float err = symmetryError(d.mesh, mirror);
            const EdgeReport e = edgeOutliers(d.mesh, before, {at, {-at.x, at.y, at.z}}, 0.2f, meanEdge(d.mesh));
            std::printf("    %s at x %.2f: mirror %.2g, moved %.4f, masked moved %zu\n", brushName(type), at.x, err,
                        maxMove(before, d.mesh), maskedMoved);
            CHECK(maxMove(before, d.mesh) > 0.01f);
            CHECK(err < 2e-4f);
            CHECK(maskedMoved == size_t(0));
            CHECK(nonFinite(d.mesh) == size_t(0));
            CHECK(invertedFaces(before, d.mesh) == size_t(0));
            (void)e;
        }
}

TEST(edge_reach_grabs_from_outside_the_outline) {
    Document base = denseSphere();
    const std::vector<glm::vec3> before = base.mesh.positions;
    uint32_t rim = 0;
    for (uint32_t v = 0; v < before.size(); ++v)
        if (glm::distance(before[v], {1.0f, 0.0f, 0.0f}) < glm::distance(before[rim], {1.0f, 0.0f, 0.0f})) rim = v;
    // (40 px = 0.4: the press 15 px outside the outline, 5 px inside, and two radii outside)
    const auto moved = [&](float x, float reach) {
        Document d = docOf(base.mesh);
        PathStroke st;
        st.points = {{x, 0.0f, 0.0f}, {x + 0.5f, 0.0f, 0.0f}};
        st.curve = false;
        st.radius = 0.4f;
        st.edgeReach = reach;
        std::string err;
        strokePath(d, nullptr, BrushType::Move, st, err);
        return std::make_pair(d.mesh.positions[rim].x - before[rim].x, maxMove(before, d.mesh));
    };
    const auto outside = moved(1.15f, 0.5f), inside = moved(0.95f, 0.5f);
    std::printf("    rim moved: from outside %.3f, from inside %.3f\n", outside.first, inside.first);
    CHECK(outside.first > 0.8f * inside.first);
    CHECK(moved(1.8f, 0.5f).second == 0.0f);
    CHECK(moved(1.15f, 0.0f).second == 0.0f);
}

TEST(carry_of_the_whole_brush_folds_nothing) { // (Solid core 1: no band of its own, the drag widens one)
    Document d = denseSphere();
    const std::vector<glm::vec3> before = d.mesh.positions;
    DabParams p = press(glm::normalize(glm::vec3(0.2f, 0.3f, 0.93f)), 0.35f);
    p.solidCore = 1.0f;
    drag(d, BrushType::Carry, p, {0.12f, 0.05f, 0.0f});
    CHECK(maxMove(before, d.mesh) > 0.05f);
    CHECK(flippedFaces(before, d.mesh) == size_t(0));
    CHECK(nonFinite(d.mesh) == size_t(0));
}

TEST(long_drags_on_a_ball_fold_nothing_up_to_a_radius) {
    const glm::vec3 at = glm::normalize(glm::vec3(0.45f, 0.55f, 0.7f));
    const DabParams p = press(at, 0.33f);
    const auto flips = [&](BrushType type, float radii) {
        Document d = denseSphere();
        const std::vector<glm::vec3> before = d.mesh.positions;
        drag(d, type, p, glm::normalize(glm::vec3(0.75f, 0.65f, 0.0f)) * (0.33f * radii), kNone, 16);
        CHECK(maxMove(before, d.mesh) > 0.05f);
        return flippedFaces(before, d.mesh);
    };
    CHECK(flips(BrushType::Carry, 1.0f) == size_t(0));
    CHECK(flips(BrushType::Carry, 1.25f) == size_t(0));                  // (Move already folds here)
    CHECK(flips(BrushType::Carry, 1.5f) < flips(BrushType::Move, 1.5f)); // (at 2 radii both fold: past any falloff)
    CHECK(flips(BrushType::Bend, 2.0f) == size_t(0));
}

TEST(edge_reach_between_two_parts_grabs_only_the_active_one) {
    Document d = denseSphere();
    Mesh second = d.mesh;
    for (glm::vec3& v : second.positions) v.x += 2.3f;
    d.addPart(std::move(second), "Other", false);
    const std::vector<glm::vec3> before = d.mesh.positions;
    d.selectPart(1);
    const std::vector<glm::vec3> other = d.mesh.positions;
    d.selectPart(0);
    PathStroke st;
    st.points = {{1.15f, 0.0f, 0.0f}, {1.4f, 0.0f, 0.0f}};
    st.curve = false;
    st.radius = 0.4f;
    st.edgeReach = 0.5f;
    std::string err;
    strokePath(d, nullptr, BrushType::Move, st, err);
    CHECK(maxMove(before, d.mesh) > 0.01f);
    d.selectPart(1);
    CHECK(maxMove(other, d.mesh) == 0.0f);
}

TEST(drift_slides_down_over_the_surface) {
    constexpr float R = 0.25f;
    const glm::vec3 at = glm::normalize(glm::vec3(0.5f, 0.0f, 0.87f));
    const auto run = [&](float drift, Symmetry sym, BrushType type) {
        Document d = denseSphere();
        d.sculptor.beginStroke(d.mesh, "Drift");
        d.sculptor.holdTopology();
        for (DabParams p : arc(at, {0.0f, 1.0f, 0.0f}, 3, 0.02f, R, 0.6f, 1.0f, 1.0f)) {
            p.center.y = 0.0f, p.center = glm::normalize(p.center);
            p.drift = drift;
            d.sculptor.dab(d.mesh, d.bvh, type, p, sym);
        }
        d.undo.push(d.sculptor.endStroke());
        return d;
    };
    for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Inflate, BrushType::SharpCrease}) {
        const Document plain = run(0.0f, kNone, type), drifted = run(0.5f, kNone, type);
        const std::vector<glm::vec3>& before = denseSphereFixture().mesh.positions;
        double y0 = 0.0, y1 = 0.0, w0 = 0.0, w1 = 0.0, slid = 0.0, total = 0.0;
        size_t sunk = 0;
        for (uint32_t v = 0; v < before.size(); ++v) {
            const glm::vec3 a = plain.mesh.positions[v] - before[v], b = drifted.mesh.positions[v] - before[v];
            y0 += double(glm::length(a)) * plain.mesh.positions[v].y, w0 += glm::length(a);
            y1 += double(glm::length(b)) * drifted.mesh.positions[v].y, w1 += glm::length(b);
            slid += b.y - a.y, total += glm::length(a);
            sunk += glm::dot(a, before[v]) > 1e-6f && glm::dot(b, before[v]) < -1e-6f;
        }
        const double down = (y0 / w0 - y1 / w1) / R, slide = -slid / total;
        std::printf("    drift %s: centroid lower by %.1f%% of the radius, slide %.2f of the move, sunk %zu\n", brushName(type),
                    100 * down, slide, sunk);
        CHECK(slide > 0.25);
        CHECK(sunk == size_t(0));
    }
    const Document both = run(0.5f, Symmetry{true, false, false}, BrushType::Standard);
    CHECK(symmetryError(both.mesh, mirrorMapX(denseSphereFixture().mesh)) < 2e-4f);
}

TEST(drift_is_mirrored) { // a sideways Drift slides each copy its own way, not both the same world way
    const std::vector<uint32_t> mirror = mirrorMapX(denseSphereFixture().mesh);
    constexpr Symmetry x{true, false, false};
    DabParams p = press(glm::normalize(glm::vec3(0.5f, 0.0f, 0.87f)), 0.25f);
    p.drift = 0.5f, p.driftDir = {1.0f, 0.0f, 0.0f};
    for (const BrushType type : {BrushType::Move, BrushType::Bend, BrushType::Carry}) {
        Document d = denseSphere();
        drag(d, type, p, {0.02f, 0.08f, 0.0f}, x);
        CHECK(symmetryError(d.mesh, mirror) < 2e-4f);
    }
    Document d = denseSphere();
    d.sculptor.beginStroke(d.mesh, "Drift");
    d.sculptor.holdTopology();
    d.sculptor.dab(d.mesh, d.bvh, BrushType::Standard, p, x);
    d.sculptor.dabRecipe(d.mesh, d.bvh, BrushRecipe{}, p, x);
    d.sculptor.endStroke();
    CHECK(symmetryError(d.mesh, mirror) < 2e-4f);
}

TEST(bend_and_carry_write_the_sculpt_layer) { // at weight 0.5 the drag shows as dragged; layer off and undo give the start back
    for (const BrushType type : {BrushType::Bend, BrushType::Carry}) {
        Document d = denseSphere();
        const std::vector<glm::vec3> start = d.mesh.positions;
        const int layer = d.mesh.addLayer("L");
        d.mesh.setLayerWeight(layer, 0.5f);
        const DabParams p = press(glm::normalize(glm::vec3(0.5f, 0.0f, 0.87f)), 0.25f);
        d.sculptor.beginStroke(d.mesh, brushName(type), layer);
        d.sculptor.beginGrab(d.mesh, d.bvh, p, kNone, type);
        for (int i = 0; i < 4; ++i) d.sculptor.grab(d.mesh, d.bvh, glm::vec3(0.02f, 0.08f, 0.0f) / 4.0f);
        d.undo.push(d.sculptor.endStroke());
        const std::vector<glm::vec3> moved = d.mesh.positions;
        const auto off = [&](const std::vector<glm::vec3>& from) {
            float worst = 0.0f;
            for (size_t v = 0; v < from.size(); ++v) worst = std::max(worst, glm::distance(d.mesh.positions[v], from[v]));
            return worst;
        };
        CHECK(off(start) > 0.02f);
        d.mesh.setLayerWeight(layer, 0.0f);
        CHECK(off(start) < 1e-5f);
        d.mesh.setLayerWeight(layer, 0.5f);
        CHECK(off(moved) < 1e-5f);
        CHECK(d.undo.undo(d.mesh, d.bvh));
        CHECK(off(start) < 1e-5f);
        CHECK(d.undo.redo(d.mesh, d.bvh));
        CHECK(off(moved) < 1e-5f);
    }
}

TEST(bend_and_carry_on_a_micro_level_move_the_cage_and_keep_the_detail) {
    for (const BrushType type : {BrushType::Bend, BrushType::Carry}) {
        Document d = makeDoc(makeBenchSphere(20000));
        std::string err;
        CHECK(microDivide(d.mesh, 3, err));
        d.sculptor.beginStroke(d.mesh, "Standard");
        d.sculptor.dab(d.mesh, d.bvh, BrushType::Standard, press({0.0f, 0.0f, 1.0f}, 0.25f), kNone);
        d.undo.push(d.sculptor.endStroke());
        const std::vector<int16_t> detail = d.mesh.micro->disp.toVector();
        const std::vector<glm::vec3> start = d.mesh.positions;
        drag(d, type, press(glm::normalize(glm::vec3(0.5f, 0.0f, 0.87f)), 0.25f), {0.02f, 0.08f, 0.0f});
        CHECK(d.mesh.positions != start);
        CHECK(d.mesh.micro->disp.toVector() == detail); // (it rides along on the cage)
        Mesh fresh = d.mesh;
        fresh.recomputeAllNormals();
        float worst = 0.0f;
        for (size_t v = 0; v < fresh.normals.size(); ++v) worst = std::max(worst, glm::distance(fresh.normals[v], d.mesh.normals[v]));
        CHECK(worst < 1e-3f); // (the cage's normals follow: the detail stands on them)
        CHECK(d.undo.undo(d.mesh, d.bvh));
        CHECK(d.mesh.positions == start && d.mesh.micro->disp.toVector() == detail);
    }
}

TEST(bend_carries_the_whole_limb_whatever_the_brush_size) {
    constexpr int kAround = 96, kAlong = 300;
    Mesh m;
    addCylinder(m, 0.1f, kAround, kAlong);
    Document d = docOf(std::move(m));
    drag(d, BrushType::Bend, press({0.0f, 0.3f, 0.1f}, 0.12f), {0.12f * 0.5f, 0.0f, 0.0f}); // a brush far shorter than the rest
    const glm::vec3 a = ringCentre(d.mesh, 6 + int(0.7f * kAlong), kAround), b = ringCentre(d.mesh, 6 + int(0.95f * kAlong), kAround);
    CHECK(std::abs(glm::degrees(std::acos(std::clamp(glm::normalize(b - a).y, -1.0f, 1.0f))) - 45.0f) < 3.0f); // the tip too
}

TEST(bend_on_a_hand_cuts_no_finger) {
    CommandRegistry reg;
    Document d;
    CHECK(reg.execute(d, "new_starter_mesh", {{"name", std::string("hand")}, {"levels", 2.0}}).ok);
    const std::vector<glm::vec3> before = d.mesh.positions;
    const AABB box = d.mesh.bounds();
    glm::vec3 tip(0.0f, -1e30f, 0.0f); // the longest finger's
    for (const glm::vec3& v : before)
        if (v.y > tip.y) tip = v;
    const float H = box.extent().y;
    // From high on the finger down to the palm, with brushes from a finger's width to several.
    for (const float down : {0.08f, 0.14f, 0.20f, 0.26f})
        for (const float size : {0.06f, 0.12f, 0.2f}) {
            RayHit hit;
            if (!d.bvh.raycast(d.mesh, {tip.x, tip.y - down * H, box.max.z + 1.0f}, {0.0f, 0.0f, -1.0f}, hit)) continue;
            DabParams p = press(hit.position, size * H);
            p.viewDir = {0.0f, 0.0f, -1.0f};
            p.pickNormal = hit.normal;
            drag(d, BrushType::Bend, p, {0.6f * p.radius, 0.0f, 0.0f});
            float stretch = 0.0f;
            for (const auto& t : d.mesh.triangles)
                for (int k = 0; k < 3; ++k) {
                    const uint32_t a = t[k], b = t[(k + 1) % 3];
                    stretch = std::max(stretch, glm::distance(d.mesh.positions[a], d.mesh.positions[b]) / glm::distance(before[a], before[b]));
                }
            std::printf("    hand, %.2f below the tip, brush %.2f: worst edge x%.2f, moved %.3f\n", down, size, stretch,
                        maxMove(before, d.mesh) / H);
            CHECK(stretch < 3.5f); // (a cut finger reads in the tens)
            CHECK(nonFinite(d.mesh) == size_t(0));
            CHECK(d.undo.undo(d.mesh, d.bvh));
        }
}

TEST(bend_under_a_jaw_leaves_the_body_where_it_is) {
    CommandRegistry reg;
    Document d;
    CHECK(reg.execute(d, "new_starter_mesh", {{"name", std::string("full-body")}, {"levels", 2.0}}).ok);
    const std::vector<glm::vec3> before = d.mesh.positions;
    RayHit hit; // from below, between chin and neck
    CHECK(d.bvh.raycast(d.mesh, {0.834f, 140.0f, 1.2f}, glm::normalize(glm::vec3(-0.106f, 0.953f, -0.283f)), hit));
    DabParams p = press(hit.position, 4.0f);
    p.viewDir = glm::normalize(glm::vec3(-0.106f, 0.953f, -0.283f));
    p.pickNormal = hit.normal;
    drag(d, BrushType::Bend, p, {0.412f, -0.516f, -1.888f});
    float reach = 0.0f;
    for (size_t v = 0; v < before.size(); ++v)
        if (glm::distance(before[v], d.mesh.positions[v]) > 1e-3f) reach = std::max(reach, glm::distance(before[v], p.center));
    std::printf("    jaw: moved as far as %.2f radii from the press\n", reach / p.radius);
    CHECK(reach > 0.0f);
    CHECK(reach < 4.0f * p.radius); // (the whole body swung: 36)
}

TEST(bend_with_alt_twists_a_patch_and_swings_an_open_edge) {
    { // on a ball: a turn about the press normal
        Document d = denseSphere();
        const std::vector<glm::vec3> before = d.mesh.positions;
        const glm::vec3 at = glm::normalize(glm::vec3(0.3f, 0.2f, 0.93f));
        DabParams p = press(at, 0.3f);
        p.bendAboutNormal = true;
        drag(d, BrushType::Bend, p, {0.15f, 0.0f, 0.0f});
        CHECK(maxMove(before, d.mesh) > 0.02f);
        CHECK(flippedFaces(before, d.mesh) == size_t(0));
    }
    for (const bool alt : {false, true}) { // a flat sheet, pressed near its right edge
        Mesh m;
        constexpr int n = 80;
        for (int j = 0; j <= n; ++j)
            for (int i = 0; i <= n; ++i) m.positions.push_back({float(i) / n - 0.5f, float(j) / n - 0.5f, 0.0f});
        const auto at = [](int i, int j) { return uint32_t(j * (n + 1) + i); };
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i)
                m.triangles.push_back({at(i, j), at(i + 1, j), at(i + 1, j + 1)}), m.triangles.push_back({at(i, j), at(i + 1, j + 1), at(i, j + 1)});
        Document d = docOf(std::move(m));
        const std::vector<glm::vec3> before = d.mesh.positions;
        DabParams p = press({0.35f, 0.0f, 0.0f}, 0.25f);
        p.bendAboutNormal = alt;
        drag(d, BrushType::Bend, p, {0.0f, 0.12f, 0.0f});
        const glm::vec3 edge = d.mesh.positions[at(n, n / 2)] - before[at(n, n / 2)];
        std::printf("    sheet edge (alt %d) moved %.3f %.3f %.3f\n", int(alt), edge.x, edge.y, edge.z);
        CHECK(edge.y > 0.02f); // the edge goes where the pen goes
        CHECK(glm::length(d.mesh.positions[at(0, n / 2)] - before[at(0, n / 2)]) == 0.0f);
    }
}
