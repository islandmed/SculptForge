// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A mask and a mirror together, on a model of several pieces whose mirror doesn't stand at 0: pressed and laid as App::screenFirstGround and App::screenFirstLay
// do it. What the mask holds keeps its place to the bit on both sides, and the mesh gets the dabs that were shown.
#include "TestHarness.h"

#include "app/PicturePick.h"
#include "core/BVH.h"
#include "core/Parts.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptCover.h"
#include "core/Sculpt.h"
#include "core/Symmetry.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

using namespace sf;

namespace {

constexpr int kSize = 512;
constexpr float kRadius = 0.2f, kStep = 1.0f / 256.0f;
glm::vec3 mirrorAt(0.75f, 0.25f, -0.5f); // (set by the test, off zero and at it; all places are whole steps, so before the stroke a point and its image are the same numbers to the bit)

// A sheet facing +z round mirrorAt, corners (i0, j0) to (i1, j1) in steps.
Mesh sheet(int i0, int j0, int i1, int j1, float z) {
    Mesh m;
    const uint32_t row = uint32_t(i1 - i0 + 1);
    for (int j = j0; j <= j1; ++j)
        for (int i = i0; i <= i1; ++i) m.positions.push_back(mirrorAt + glm::vec3(float(i) * kStep, float(j) * kStep, z));
    for (int j = j0; j < j1; ++j)
        for (int i = i0; i < i1; ++i) {
            const uint32_t a = uint32_t(j - j0) * row + uint32_t(i - i0);
            if (i >= 0) m.triangles.push_back({a, a + 1, a + 1 + row}), m.triangles.push_back({a, a + 1 + row, a + row}); // (each other's image, the diagonals too)
            else m.triangles.push_back({a, a + 1, a + row}), m.triangles.push_back({a + 1, a + 1 + row, a + row});
        }
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

enum class Held { Nothing, PenSide, ImageSide, Both, BothSoft };

float maskAt(Held held, const glm::vec3& p) { // from the pivot; the pen is at x > 0 and goes up
    switch (held) {
    case Held::Nothing: return 0.0f;
    case Held::PenSide: return p.x > 0.0f && p.y > 0.0f ? 1.0f : 0.0f;
    case Held::ImageSide: return p.x < 0.0f && p.y > 0.0f ? 1.0f : 0.0f;
    case Held::Both: return p.y > 0.0f ? 1.0f : 0.0f;
    case Held::BothSoft: return std::clamp(0.5f + p.y / kRadius, 0.0f, 1.0f);
    }
    return 0.0f;
}

struct Side {
    size_t held = 0, heldMoved = 0, moved = 0, covered = 0, coveredMoved = 0;
};

// One stroke. -> the mesh's points after it.
std::vector<glm::vec3> stroke(const Mesh& bare, Held held, BrushType brush, const std::vector<glm::vec3>* free) {
    Mesh m = bare;
    m.mask.assign(held == Held::Nothing ? 0 : m.vertexCount(), 0.0f);
    for (size_t v = 0; v < m.mask.size(); ++v) m.mask[v] = maskAt(held, m.positions[v] - mirrorAt);
    const Mesh start = m;
    BVH tree;
    tree.build(m);
    m.clearDirty();
    Symmetry sym{true, false, false};
    sym.local = true, sym.pivot = mirrorAt;
    const std::vector<SymCopy> copies = symmetryCopies(sym);
    CHECK(copies.size() == 2 && copies[1].pivot == mirrorAt);
    const SymCopy copy = copies[1];

    ScreenSculpt::View v;
    PicturePickFrom from;
    Camera& c = from.pick.camera;
    c.target = mirrorAt + glm::vec3(0.1f, 0.0f, 0.0f), c.distance = 3.0f, c.fovY = 0.5f; // (a little aside: the image's eye is another one)
    c.setOrientation(glm::quat(1.0f, 0.0f, 0.0f, 0.0f));
    v.view = glm::lookAt(c.target + glm::vec3(0.0f, 0.0f, 3.0f), c.target, glm::vec3(0.0f, 1.0f, 0.0f));
    v.proj = glm::perspective(0.5f, 1.0f, 0.1f, 10.0f), v.width = v.height = kSize;
    const auto pixelOf = [](const glm::mat4& see, const glm::vec3& p) {
        const glm::vec4 q = see * glm::vec4(p, 1.0f);
        return (glm::vec2(q) / q.w * 0.5f + 0.5f) * float(kSize);
    };
    CHECK(glm::distance(pixelOf(v.proj * v.view, mirrorAt), pixelOf(c.projection() * c.view(), mirrorAt)) < 0.01f);
    const float pixels = kRadius * (v.proj[1][1] * 0.5f * kSize) / 3.0f;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize)), from.pick.radiusPx = pixels;

    // The press, as App::screenFirstGround.
    const auto depth = std::make_shared<const std::vector<float>>(ScreenSculpt::castDepth(v, {0, 0, kSize, kSize}, [&](const glm::vec3& eye, const glm::vec3& way, glm::vec3& at) {
        RayHit hit;
        if (!tree.raycast(m, eye, way, hit)) return false;
        at = hit.position;
        return true;
    }));
    const std::shared_ptr<const Shells> shells = shellsIn(m);
    CHECK(shells && shells->count == 3);
    const CoveredSides sides = coveredSides(m, tree, v, depth, shells, kRadius, &copy);
    CHECK(sides.own && sides.image);
    const auto asks = [&](std::shared_ptr<const CoveredShells> by) { return ScreenSculpt::askedOnce([by](uint32_t i) { return (*by)(i) ? PictureWeights::kCovered : 1.0f; }, m.vertexCount()); };
    ScreenSculpt::Press press;
    if (m.hasMask()) press.weight = [&m](uint32_t i) { return PictureWeights::of(m, i); }; // (for both sides: no imageWeight)
    press.atReach = asks(sides.own), press.imageAtReach = asks(sides.image);
    press.twins = ScreenSculpt::twins(m, copy);
    CHECK(press.twins->fits(m, copy));
    ScreenSculpt pic;
    CHECK(pic.begin(v, *depth) && pic.mirror(copy));
    pic.pickWith(std::make_shared<PicturePick>(from, m, tree, press.weight, press.atReach, press.imageWeight, press.imageAtReach));
    pic.ground(m, press);
    for (float t = -0.12f; t <= 0.12f; t += kRadius * 0.15f) {
        const glm::vec2 at = pixelOf(v.proj * v.view, mirrorAt + glm::vec3(0.3f, t, 0.0f));
        ScreenSculpt::Dab d;
        d.x = at.x, d.y = at.y, d.radius = pixels, d.strength = 0.5f, d.brush = brush;
        pic.dab(d);
    }
    CHECK(pic.stand()); // (the planes that were shown are the ones to lay)

    // Every point through the dabs that were shown, by what holds it: the mask for both sides, a covering piece for the side whose eye it is in the way of.
    const std::vector<ScreenSculpt::OnMesh> dabs = pic.onMesh(nullptr, nullptr);
    std::vector<glm::vec3> shown = m.positions;
    std::vector<char> pen(m.vertexCount()), image(m.vertexCount());
    for (uint32_t i = 0; i < uint32_t(m.vertexCount()); ++i) {
        const float w = m.hasMask() ? 1.0f - m.mask[i] : 1.0f;
        pen[i] = (*sides.own)(i), image[i] = (*sides.image)(i);
        ScreenSculpt::Point p{m.positions[i], ScreenSculpt::Point{}.from, m.normals[i], pen[i] ? PictureWeights::kCovered : w, i, 0.0f};
        const ScreenSculpt::OnMesh::Image other{&copy, image[i] ? PictureWeights::kCovered : w};
        for (const ScreenSculpt::OnMesh& d : dabs) d.take(p, false, glm::vec3(0.0f), &other);
        shown[i] = p.x;
    }

    // The lay, as App::screenFirstLay.
    PictureWeights own, others;
    own.begin(m), others.begin(m);
    dropCoveredShells(m, pic, *sides.own, own), dropCoveredShells(m, pic, *sides.image, others, &copy);
    ScreenSculpt::Scratch scratch;
    scratch.weights = own.list(), scratch.imageWeights = others.list(), scratch.twins = press.twins.get();
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves;
    pic.lay(m, scratch, points, moves);
    pic.pickWith(nullptr);
    for (size_t k = 0; k < points.size(); ++k) m.positions[points[k]] += moves[k];

    Side of[2]; // the pen's, the image's
    float high = 0.0f, off = 0.0f, apart = 0.0f;
    size_t beyond = 0, unlike = 0, wouldMove[2] = {0, 0};
    for (uint32_t i = 0; i < uint32_t(m.vertexCount()); ++i) {
        const float x = start.positions[i].x - mirrorAt.x;
        if (x != 0.0f) {
            Side& s = of[x < 0.0f];
            const bool went = m.positions[i] != start.positions[i];
            s.moved += went;
            if (m.hasMask() && m.mask[i] >= 1.0f) ++s.held, s.heldMoved += went, wouldMove[x < 0.0f] += free && (*free)[i] != start.positions[i];
            if (x < 0.0f ? image[i] : pen[i]) ++s.covered, s.coveredMoved += went;
        }
        high = std::max(high, glm::distance(m.positions[i], start.positions[i])), off = std::max(off, glm::distance(m.positions[i], shown[i]));
        const glm::vec3 t = m.positions[press.twins->of[i]], wants = copy.point(m.positions[i]);
        unlike += !(t == wants), apart = std::max({apart, std::abs(t.x - wants.x), std::abs(t.y - wants.y), std::abs(t.z - wants.z)});
        const float step = press.twins->exact ? 0.0f : ScreenSculpt::Twins::within(m.positions[i], t, copy.pivot) / ScreenSculpt::Twins::kBits;
        beyond += std::max({std::abs(t.x - wants.x), std::abs(t.y - wants.y), std::abs(t.z - wants.z)}) > step;
    }
    static const char* const kHeld[] = {"nothing", "the pen's side", "the image's side", "both sides", "both, softly"};
    std::printf("  %-8s mask on %-16s: %.4f high, laid at most %.7f off what was shown, %zu dabs, %zu points not at their image's place to the bit, %.9f at most\n", brushName(brush), kHeld[int(held)], double(high), double(off), dabs.size(), unlike, double(apart));
    for (const int k : {0, 1})
        std::printf("    %s: %zu points moved; %zu held, %zu of them move without the mask, %zu moved; %zu covered, %zu moved\n", k ? "image" : "pen  ", of[k].moved, of[k].held, wouldMove[k], of[k].heldMoved, of[k].covered,
                    of[k].coveredMoved);
    std::fflush(stdout);
    CHECK(dabs.size() >= 8 && high > 0.02f * kRadius);
    CHECK(off < 0.001f * high);
    for (const int k : {0, 1}) {
        CHECK(of[k].moved > 0 && of[k].covered > 0);
        CHECK(of[k].heldMoved == 0 && of[k].coveredMoved == 0);
        const bool wants = held == Held::Both || held == Held::BothSoft || held == (k ? Held::ImageSide : Held::PenSide);
        CHECK((wouldMove[k] > 0) == wants); // (the mask lies where the stroke goes, and on that side alone)
    }
    // A plane through 0: to the bit. Elsewhere the image is rounded: of two twins one is reckoned and the other goes to its image, to one last bit of the largest number in it.
    if (held != Held::PenSide && held != Held::ImageSide) CHECK(beyond == 0);
    else CHECK(apart > 0.1f * high);
    return m.positions;
}

} // namespace

TEST(screen_sculpt_a_mask_and_a_mirror_off_zero_on_several_pieces) {
    // (At 0 with all of its pivot: one of 0, 0.25, -0.5 rounds an image's y and z as one off zero does its x.)
    for (const glm::vec3& at : {glm::vec3(0.75f, 0.25f, -0.5f), glm::vec3(0.0f)}) {
        mirrorAt = at;
        std::printf("  the mirror at %.2f, %.2f, %.2f\n", double(at.x), double(at.y), double(at.z));
        // The pen goes along the lids' edge: part of the skin in the brush lies under them, on both sides.
        const Mesh skin = sheet(-190, -120, 190, 120, 0.0f), left = sheet(-150, -100, -86, 100, 0.0625f), right = sheet(86, -100, 150, 100, 0.0625f);
        const Mesh all = mergeMeshes({&skin, &left, &right});
        for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) {
            const std::vector<glm::vec3> free = stroke(all, Held::Nothing, brush, nullptr);
            for (const Held held : {Held::PenSide, Held::ImageSide, Held::Both, Held::BothSoft}) stroke(all, held, brush, &free);
            if (at == glm::vec3(0.0f)) continue;
            std::printf("  nine more over one with a mask on both sides\n"); // (what a stroke rounds must not add up)
            Mesh over = all;
            for (int n = 0; n < 10; ++n) over.positions = stroke(over, Held::Both, brush, &free), over.recomputeAllNormals(), over.clearDirty();
        }
    }
}
