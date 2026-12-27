// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A mirrored stroke from the picture, where another shell covers its image or both sides: what the image's own eye doesn't see stays, as with the
// brush on the mesh (ScreenSculptCover, viewOfImage).
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Parts.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptCover.h"
#include "core/ScreenSculptLeans.h"
#include "core/Sculpt.h"
#include "core/Symmetry.h"

#include <glm/gtc/matrix_transform.hpp>

#include <atomic>
#include <cstdio>
#include <memory>

using namespace sf;

namespace {

constexpr int kSize = 512;
constexpr float kRadius = 0.2f, kStep = 1.0f / 256.0f, kLid = 0.06f; // (a lid stands so far before the skin, within the brush)

// A sheet facing +z, corners (i0, j0) to (i1, j1) in steps: its points and those of its image are the same numbers, one with the sign of x changed.
Mesh sheet(int i0, int j0, int i1, int j1, float z) {
    Mesh m;
    const uint32_t row = uint32_t(i1 - i0 + 1);
    for (int j = j0; j <= j1; ++j)
        for (int i = i0; i <= i1; ++i) m.positions.push_back({float(i) * kStep, float(j) * kStep, z});
    for (int j = j0; j < j1; ++j)
        for (int i = i0; i < i1; ++i) {
            const uint32_t a = uint32_t(j - j0) * row + uint32_t(i - i0);
            // (the diagonals the other way beyond the plane, so the triangles are each other's image too)
            if (i >= 0) m.triangles.push_back({a, a + 1, a + 1 + row}), m.triangles.push_back({a, a + 1 + row, a + row});
            else m.triangles.push_back({a, a + 1, a + row}), m.triangles.push_back({a + 1, a + 1 + row, a + row});
        }
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

struct Moved {
    size_t skin[2] = {0, 0}, lid[2] = {0, 0}; // points moved: the pen's side (x > 0), the image's
    float high[2] = {0.0f, 0.0f};             // the farthest of the skin's
};

Moved moved(const Mesh& was, const Mesh& now) {
    Moved m;
    for (size_t v = 0; v < was.positions.size(); ++v) {
        const glm::vec3& p = was.positions[v];
        if (now.positions[v] == p || p.x == 0.0f) continue;
        const int side = p.x < 0.0f;
        if (p.z > 0.0f) ++m.lid[side];
        else ++m.skin[side], m.high[side] = std::max(m.high[side], glm::distance(p, now.positions[v]));
    }
    return m;
}

// `near`: each point asked when a dab first comes near it, else all of them at the press. -> where the mesh's points are then.
std::vector<glm::vec3> run(const char* name, const Mesh& start, bool symmetric, bool near) {
    ScreenSculpt::View v;
    const glm::vec3 eye(0.1f, 0.0f, 3.0f); // (a little aside: the image's eye is another one)
    v.view = glm::lookAt(eye, glm::vec3(0.1f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    v.proj = glm::perspective(0.5f, 1.0f, 0.1f, 10.0f), v.width = v.height = kSize;
    const glm::mat4 back = glm::inverse(v.proj * v.view);
    Symmetry sym{false, false, false};
    sym.x = true;
    const SymCopy copy = symmetryCopies(sym)[1];

    Mesh today = start, ours = start;
    BVH todays, tree;
    todays.build(today), tree.build(ours);
    ours.clearDirty();
    auto depth = std::make_shared<std::vector<float>>(ScreenSculpt::castDepth(v, {0, 0, kSize, kSize}, [&](const glm::vec3& from, const glm::vec3& way, glm::vec3& at) {
        RayHit hit;
        if (!tree.raycast(start, from, way, hit)) return false;
        at = hit.position;
        return true;
    }));
    const std::shared_ptr<const Shells> shell = shellsIn(ours);
    CHECK(shell->count > 1);
    const float pixels = kRadius * (v.proj[1][1] * 0.5f * kSize) / 3.0f;
    const auto pixelOf = [&](const glm::vec3& p) {
        const glm::vec4 q = v.proj * v.view * glm::vec4(p, 1.0f);
        return (glm::vec2(q) / q.w * 0.5f + 0.5f) * float(kSize);
    };

    const CoveredShells own(ours, tree, v, depth, shell, kRadius), image(ours, tree, viewOfImage(v, copy), nullptr, shell, kRadius);
    ScreenSculpt::Press press;
    std::atomic<size_t> asked{0}, askedThere{0};
    (near ? press.atReach : press.weight) = [&](uint32_t i) { return ++asked, own(i) ? PictureWeights::kCovered : 1.0f; };
    (near ? press.imageAtReach : press.imageWeight) = [&](uint32_t i) { return ++askedThere, image(i) ? PictureWeights::kCovered : 1.0f; };
    press.twins = ScreenSculpt::twins(ours, copy);
    ScreenSculpt pic;
    CHECK(pic.begin(v, *depth) && pic.mirror(copy));
    pic.ground(ours, press);
    const size_t atPress = asked + askedThere;
    CHECK(near ? atPress == 0 : atPress > 0);

    Sculptor by;
    CHECK(by.beginStroke(today, "Sculpt"));
    for (float t = -0.12f; t <= 0.12f; t += kRadius * 0.15f) {
        const glm::vec2 at = pixelOf({0.3f, t, 0.0f});
        const glm::vec4 q = back * glm::vec4(at / float(kSize) * 2.0f - 1.0f, 1.0f, 1.0f);
        RayHit hit;
        if (todays.raycast(today, eye, glm::normalize(glm::vec3(q) / q.w - eye), hit)) {
            DabParams p;
            p.center = hit.position, p.viewDir = {0.0f, 0.0f, -1.0f}, p.eye = eye, p.radius = kRadius * (eye.z - hit.position.z) / 3.0f, p.strength = 0.5f;
            by.dab(today, todays, BrushType::Standard, p, sym);
        }
        ScreenSculpt::Dab d;
        d.x = at.x, d.y = at.y, d.radius = pixels, d.strength = 0.5f;
        pic.dab(d);
    }
    by.endStroke();

    if (near) CHECK(asked > 0 && asked <= ours.positions.size() && askedThere > 0 && askedThere <= ours.positions.size()); // (each once at most)
    std::printf("  %s: asked at the press %zu, by the lift %zu for the pen, %zu for its image, of %zu points\n", near ? "when near" : "at the press", atPress, asked.load(), askedThere.load(), ours.positions.size());

    PictureWeights weights, others;
    weights.begin(ours), others.begin(ours);
    const size_t covered = dropCoveredShells(ours, pic, own, weights), there = dropCoveredShells(ours, pic, image, others, &copy);
    ScreenSculpt::Scratch scratch;
    scratch.weights = weights.list(), scratch.imageWeights = others.list(), scratch.twins = press.twins.get();
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves;
    pic.lay(ours, scratch, points, moves);
    for (size_t k = 0; k < points.size(); ++k) ours.positions[points[k]] += moves[k];

    const Moved was = moved(start, today), now = moved(start, ours);
    std::printf("  %-16s covered: %zu for the pen, %zu for its image (%s)\n", name, covered, there, image.counts().c_str());
    for (const int side : {0, 1})
        std::printf("    %s: skin today %zu points, %.4f high, laid %zu, %.4f; lid today %zu, laid %zu\n", side ? "image" : "pen  ", was.skin[side], double(was.high[side]), now.skin[side],
                    double(now.high[side]), was.lid[side], now.lid[side]);
    CHECK(there > 0);
    CHECK(was.skin[0] > 0 && std::abs(now.high[0] - was.high[0]) < 0.08f * was.high[0]);
    if (!symmetric) { // the whole image lies under the lid
        CHECK(was.skin[1] == 0);
        CHECK(now.skin[1] == 0);
        return ours.positions;
    }
    CHECK(was.skin[1] > 0 && std::abs(now.high[1] - was.high[1]) < 0.08f * was.high[1]);
    size_t unlike = 0;
    for (uint32_t i = 0; i < uint32_t(start.positions.size()); ++i) unlike += !(ours.positions[press.twins->of[i]] == copy.point(ours.positions[i]));
    std::printf("    %zu points not at their image's place\n", unlike);
    CHECK(unlike == 0);
    return ours.positions;
}

// Asked early or late, the stroke is the same one to the bit.
void both(const char* name, const Mesh& start, bool symmetric) {
    const std::vector<glm::vec3> a = run(name, start, symmetric, false), b = run(name, start, symmetric, true);
    float most = 0.0f;
    size_t unlike = 0;
    for (size_t i = 0; i < a.size(); ++i) most = std::max(most, glm::distance(a[i], b[i])), unlike += a[i] != b[i];
    std::printf("    asked at the press or when near: %zu points not the same to the bit, %.6f radii at most\n", unlike, double(most / kRadius));
    CHECK(unlike == 0);
}

} // namespace

TEST(screen_sculpt_mirrored_stroke_leaves_skin_alone_that_a_shell_covers_on_its_images_side) {
    const Mesh skin = sheet(-190, -120, 190, 120, 0.0f), lid = sheet(-170, -110, -10, 110, kLid);
    both("lid on one side", mergeMeshes({&skin, &lid}), false);
}

TEST(screen_sculpt_mirrored_stroke_beside_two_lids_leaves_both_sides_alike) {
    // The pen goes along the lids' edge: part of the skin in the brush is covered, on both sides alike.
    const Mesh skin = sheet(-190, -120, 190, 120, 0.0f), left = sheet(-150, -100, -86, 100, kLid), right = sheet(86, -100, 150, 100, kLid);
    both("a lid on each", mergeMeshes({&skin, &left, &right}), true);
}

TEST(screen_sculpt_a_hidden_neighbour_leaves_a_lean_and_a_covered_one_none) {
    // A hidden point stays while its neighbours move, and today's brush makes their normals from that step; a covered one is only not to be moved.
    Mesh m = sheet(-20, -20, 20, 20, 0.0f);
    const uint32_t v = uint32_t(std::min_element(m.positions.begin(), m.positions.end(), [](const glm::vec3& a, const glm::vec3& b) { return glm::dot(a, a) < glm::dot(b, b); }) - m.positions.begin());
    const float x = m.positions[v].x;
    const auto lean = [&](float beyond) { return weightLeans(m, [&](uint32_t i) { return m.positions[i].x > x ? beyond : 1.0f; }, v); };
    const glm::vec3 held = lean(0.0f), hidden = lean(PictureWeights::kNotThere), covered = lean(PictureWeights::kCovered);
    CHECK(held.x < 0.0f && hidden == held);
    CHECK(covered == glm::vec3(0.0f));
    // Through the list that the lay goes by, each keeps its mark, and the first one stays.
    PictureWeights list;
    list.begin(m);
    list.take(m, [&](uint32_t i) { return i == v ? PictureWeights::kCovered : 1.0f; });
    CHECK(list.list()[v] == PictureWeights::kCovered);
}
