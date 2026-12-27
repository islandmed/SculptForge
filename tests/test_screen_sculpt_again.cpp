// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// ScreenSculpt::again(): a stroke begun on the picture of others, before they are on the mesh, comes out as if the pen had waited for them.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Primitives.h"
#include "core/ScreenSculpt.h"
#include "core/Symmetry.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace sf;

namespace {

constexpr int kSize = 400;

struct Ball {
    Mesh mesh = makeIcosphere(7); // (164000 points)
    ScreenSculpt::View v;
    int rim = 0; // the last pixel of the middle row that shows it
    Ball() {
        mesh.recomputeAllNormals();
        v.view = glm::lookAt(glm::vec3(0.0f, 0.0f, 6.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f)), v.proj = glm::perspective(0.5f, 1.0f, 0.1f, 20.0f), v.width = v.height = kSize;
        const std::vector<float> depth = cast(mesh);
        for (int x = kSize / 2; x < kSize; ++x)
            if (depth[size_t(kSize / 2) * kSize + size_t(x)] < 1.0f) rim = x;
    }
    static ScreenSculpt::Cast by(const Mesh& m, const BVH& tree) {
        return [&](const glm::vec3& from, const glm::vec3& way, glm::vec3& at) {
            RayHit hit;
            if (!tree.raycast(m, from, way, hit)) return false;
            at = hit.position;
            return true;
        };
    }
    std::vector<float> cast(const Mesh& m) const {
        BVH tree;
        tree.build(m);
        return ScreenSculpt::castDepth(v, {0, 0, kSize, kSize}, by(m, tree));
    }
    // The pen from one place to another, reporting every few pixels as it does.
    void draw(ScreenSculpt& pic, ScreenSculpt::Dab d, glm::vec2 a, glm::vec2 b) const {
        constexpr int kReports = 25;
        const float spacing = 0.3f * d.radius;
        for (int i = 0; i <= kReports; ++i) {
            const glm::vec2 at = glm::mix(a, b, float(i) / kReports);
            d.x = at.x, d.y = at.y, d.share = glm::distance(a, b) / kReports / spacing;
            pic.pen(d);
            pic.takeChanged();
        }
        pic.lift();
    }
    static void lay(ScreenSculpt& pic, Mesh& m) {
        ScreenSculpt::Scratch scratch;
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pic.lay(m, scratch, points, moves);
        CHECK(!points.empty());
        for (size_t i = 0; i < points.size(); ++i) m.positions[points[i]] += moves[i];
        m.recomputeAllNormals();
    }
};

float farthest(const Mesh& a, const Mesh& b) {
    float most = 0.0f;
    for (size_t i = 0; i < a.positions.size(); ++i) most = std::max(most, glm::distance(a.positions[i], b.positions[i]));
    return most;
}

} // namespace

TEST(screen_sculpt_a_stroke_begun_before_the_last_is_laid_comes_out_as_if_it_had_waited) {
    const Ball ball;
    const float mid = kSize * 0.5f, rim = float(ball.rim);
    struct Way { glm::vec2 a, b; };
    // Along the outline; across that and over the outline; back over both.
    const Way ways[3] = {{{rim - 14.0f, mid - 70.0f}, {rim - 10.0f, mid + 60.0f}}, {{rim - 90.0f, mid - 30.0f}, {rim + 12.0f, mid + 25.0f}}, {{rim - 20.0f, mid + 60.0f}, {rim - 60.0f, mid - 60.0f}}};
    float worstKept = 0.0f;
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay, BrushType::Crease})
        for (const bool in : {false, true}) {
            ScreenSculpt::Dab d;
            d.radius = 40.0f, d.strength = 0.8f, d.brush = brush, d.invert = in;
            const auto press = [&](const Way& w) {
                ScreenSculpt::Dab p = d;
                p.x = w.a.x, p.y = w.a.y;
                return ScreenSculpt::Press{4, p, {}, false, {}, {}, {}};
            };
            // Each once the one before is on the mesh.
            Mesh waited = ball.mesh;
            std::vector<float> heights;
            for (const Way& w : ways) {
                ScreenSculpt pic;
                CHECK(pic.begin(ball.v, ball.cast(waited)));
                pic.ground(waited, press(w));
                ball.draw(pic, d, w.a, w.b);
                CHECK(!pic.crosses()); // (the first on its picture)
                const Mesh before = waited;
                Ball::lay(pic, waited);
                heights.push_back(farthest(before, waited));
            }
            // All three before the first is laid.
            std::vector<ScreenSculpt> pics(3);
            CHECK(pics[0].begin(ball.v, ball.cast(ball.mesh)));
            pics[0].ground(ball.mesh, press(ways[0]));
            for (size_t k = 0; k < 3; ++k) {
                if (k) pics[k].beginOn(pics[k - 1]);
                ball.draw(pics[k], d, ways[k].a, ways[k].b);
            }
            Mesh kept = ball.mesh, redone = ball.mesh;
            ScreenSculpt anew; // (one for all, as in the app)
            float jump = 0.0f;
            for (size_t k = 0; k < 3; ++k) {
                Ball::lay(pics[k], kept);
                if (k == 0) {
                    redone = kept;
                    continue;
                }
                CHECK(pics[k].crosses());
                BVH tree;
                tree.build(redone);
                CHECK(pics[k].again(anew, redone, press(ways[k]), Ball::by(redone, tree)) == ScreenSculpt::Again::Done);
                jump = std::max(jump, pics[k].apart(anew).most);
                Ball::lay(anew, redone);
            }
            const float height = *std::max_element(heights.begin(), heights.end()), off = farthest(waited, redone) / height, was = farthest(waited, kept) / height;
            std::printf("  three strokes at the outline, %s%s: %.5f of the height off the ones that waited, %.4f if they are kept as they were drawn; the picture jumps by %.2f px\n", brushName(brush), in ? " carved" : "", double(off), double(was), double(jump));
            CHECK(off < 1e-3f);
            worstKept = std::max(worstKept, was);
        }
    CHECK(worstKept > 0.05f); // (or this test shows nothing)
}

TEST(screen_sculpt_a_stroke_that_touches_nothing_of_the_ones_before_is_kept) {
    const Ball ball;
    const float mid = kSize * 0.5f;
    ScreenSculpt::Dab d;
    d.radius = 15.0f, d.strength = 0.6f;
    const auto on = [&](glm::vec2 a, glm::vec2 b) {
        std::vector<ScreenSculpt> pics(2);
        CHECK(pics[0].begin(ball.v, ball.cast(ball.mesh)));
        ScreenSculpt::Dab p = d;
        p.x = mid - 60.0f, p.y = mid;
        pics[0].ground(ball.mesh, 4, &p);
        ball.draw(pics[0], d, {mid - 60.0f, mid}, {mid - 40.0f, mid});
        pics[1].beginOn(pics[0]);
        ball.draw(pics[1], d, a, b);
        CHECK(pics[1].dabs() > 1);
        return pics[1].crosses();
    };
    CHECK(!on({mid + 50.0f, mid}, {mid + 80.0f, mid}));
    CHECK(on({mid - 50.0f, mid - 30.0f}, {mid - 50.0f, mid + 30.0f}));
    // (Not touched, a brush beside it: it would still look there for the surface.)
    CHECK(on({mid - 50.0f, mid + 34.0f}, {mid - 50.0f, mid + 54.0f}));
    CHECK(on({mid - 12.0f, mid}, {mid + 40.0f, mid})); // (beside it: near enough to have looked at it)
}

// The strokes the graphics card draws (roam()), with a mirror image and without: the second lies on the other side, on the first one's image alone.
TEST(screen_sculpt_a_mirrored_stroke_done_again_keeps_both_sides) {
    const Ball ball;
    const float mid = kSize * 0.5f, rim = float(ball.rim), other = float(kSize) - rim;
    struct Way { glm::vec2 a, b; };
    const Way ways[3] = {{{rim - 14.0f, mid - 60.0f}, {rim - 10.0f, mid + 60.0f}}, {{other + 80.0f, mid - 25.0f}, {other - 10.0f, mid + 25.0f}}, {{mid - 30.0f, mid + 10.0f}, {mid + 70.0f, mid + 30.0f}}};
    Symmetry sym;
    sym.x = true;
    const SymCopy copy = symmetryCopies(sym)[1];
    Mesh model = ball.mesh;
    model.clearDirty();
    const auto twins = ScreenSculpt::twins(model, copy);
    for (const bool mirrored : {false, true})
        for (const BrushType brush : {BrushType::Standard, BrushType::Clay})
            for (const bool in : {false, true}) {
                ScreenSculpt::Dab d;
                d.radius = 40.0f, d.strength = 0.8f, d.brush = brush, d.invert = in;
                const auto press = [&](const Way& w) {
                    ScreenSculpt::Dab p = d;
                    p.x = w.a.x, p.y = w.a.y;
                    ScreenSculpt::Press all{4, p, {}, false, {}, {}, {}};
                    if (mirrored) all.twins = twins;
                    return all;
                };
                const auto as = [&](ScreenSculpt& pic) {
                    pic.roam();
                    if (mirrored) CHECK(pic.mirror(copy));
                };
                const auto lay = [&](ScreenSculpt& pic, Mesh& m) {
                    ScreenSculpt::Scratch scratch;
                    if (mirrored) scratch.twins = twins.get();
                    std::vector<uint32_t> points;
                    std::vector<glm::vec3> moves;
                    pic.lay(m, scratch, points, moves);
                    CHECK(!points.empty());
                    for (size_t i = 0; i < points.size(); ++i) m.positions[points[i]] += moves[i];
                    m.recomputeAllNormals();
                };
                Mesh waited = model;
                for (const Way& w : ways) {
                    ScreenSculpt pic;
                    CHECK(pic.begin(ball.v, ball.cast(waited)));
                    as(pic);
                    pic.ground(waited, press(w));
                    ball.draw(pic, d, w.a, w.b);
                    lay(pic, waited);
                }
                std::vector<ScreenSculpt> pics(3);
                CHECK(pics[0].begin(ball.v, ball.cast(model)));
                as(pics[0]);
                pics[0].ground(model, press(ways[0]));
                for (size_t k = 0; k < 3; ++k) {
                    if (k) pics[k].beginOn(pics[k - 1]), as(pics[k]);
                    ball.draw(pics[k], d, ways[k].a, ways[k].b);
                }
                Mesh redone = model;
                lay(pics[0], redone);
                ScreenSculpt anew;
                float jump = 0.0f;
                CHECK(pics[1].crosses() == mirrored); // (only the first one's image is there)
                for (size_t k = 1; k < 3; ++k) {
                    BVH tree;
                    tree.build(redone);
                    CHECK(pics[k].again(anew, redone, press(ways[k]), Ball::by(redone, tree)) == ScreenSculpt::Again::Done);
                    jump = std::max(jump, pics[k].apart(anew).most);
                    lay(anew, redone);
                }
                float side[2] = {0.0f, 0.0f}, off[2] = {0.0f, 0.0f}; // the height there; how far from the ones that waited
                for (size_t i = 0; i < model.positions.size(); ++i) {
                    const size_t s = model.positions[i].x < 0.0f;
                    side[s] = std::max(side[s], glm::distance(model.positions[i], waited.positions[i])), off[s] = std::max(off[s], glm::distance(redone.positions[i], waited.positions[i]));
                }
                std::printf("  drawn by the card, %s%s%s: right %.5f, left %.5f of the height off the ones that waited; heights %.4f and %.4f; the picture jumps by %.2f px\n", brushName(brush), in ? " carved" : "", mirrored ? ", mirrored" : "", double(off[0] / side[0]), double(off[1] / side[1]),
                            double(side[0]), double(side[1]), double(jump));
                CHECK(side[0] > 0.0f && side[1] > 0.0f);
                CHECK(off[0] < 1e-3f * side[0] && off[1] < 1e-3f * side[1]);
            }
}

TEST(screen_sculpt_a_stroke_that_would_lack_its_mask_is_not_done_again) {
    const Ball ball;
    const float mid = kSize * 0.5f;
    ScreenSculpt::Dab d;
    d.radius = 30.0f, d.strength = 0.6f, d.x = d.y = mid;
    const std::vector<uint8_t> takes(size_t(kSize) * kSize, 255);
    std::vector<ScreenSculpt> pics(2);
    CHECK(pics[0].begin(ball.v, ball.cast(ball.mesh), takes));
    pics[0].roam();
    const ScreenSculpt::Press press{4, d, {}, false, {}, {}, {}};
    pics[0].ground(ball.mesh, press);
    ball.draw(pics[0], d, {mid, mid}, {mid + 30.0f, mid});
    pics[1].beginOn(pics[0]);
    pics[1].roam();
    ball.draw(pics[1], d, {mid, mid}, {mid, mid + 30.0f});
    BVH tree;
    tree.build(ball.mesh);
    ScreenSculpt anew;
    CHECK(pics[1].again(anew, ball.mesh, press, Ball::by(ball.mesh, tree)) == ScreenSculpt::Again::Wrong);
}
