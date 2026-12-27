// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// ScreenSculpt::again(): a stroke begun on the picture of others, before they are on the mesh, comes out as if the pen had waited for them.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Micro.h"
#include "core/Primitives.h"
#include "core/ScreenSculpt.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace sf;

namespace {

constexpr int kSize = 400;

struct Ball {
    Mesh mesh; // (icosphere 7: 164000 points)
    ScreenSculpt::View v;
    int rim = 0; // the last pixel of the middle row that shows it
    explicit Ball(int fine = 7) : mesh(makeIcosphere(fine)) {
        mesh.recomputeAllNormals();
        v.view = glm::lookAt(glm::vec3(0.0f, 0.0f, 6.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f)), v.proj = glm::perspective(0.5f, 1.0f, 0.1f, 20.0f), v.width = v.height = kSize;
        const std::vector<float> depth = cast(mesh);
        for (int x = kSize / 2; x < kSize; ++x)
            if (depth[size_t(kSize / 2) * kSize + size_t(x)] < 1.0f) rim = x;
    }
    static ScreenSculpt::Cast by(const Mesh& m, const BVH& tree) {
        return [&](const glm::vec3& from, const glm::vec3& way, glm::vec3& at) {
            RayHit hit;
            if (!surfaceRaycast(m, tree, from, way, hit)) return false; // (as the app)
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
                return p;
            };
            // Each once the one before is on the mesh.
            Mesh waited = ball.mesh;
            std::vector<float> heights;
            for (const Way& w : ways) {
                ScreenSculpt pic;
                CHECK(pic.begin(ball.v, ball.cast(waited)));
                const ScreenSculpt::Dab p = press(w);
                pic.ground(waited, 4, &p);
                ball.draw(pic, d, w.a, w.b);
                CHECK(!pic.crosses()); // (the first on its picture)
                const Mesh before = waited;
                Ball::lay(pic, waited);
                heights.push_back(farthest(before, waited));
            }
            // All three before the first is laid.
            std::vector<ScreenSculpt> pics(3);
            CHECK(pics[0].begin(ball.v, ball.cast(ball.mesh)));
            const ScreenSculpt::Dab first = press(ways[0]);
            pics[0].ground(ball.mesh, 4, &first);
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
                CHECK(pics[k].again(anew, redone, 4, press(ways[k]), Ball::by(redone, tree)));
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

// The same on a Micro level: it is done again from the surface as shown, its heights and all. From the base alone (a ray that knows no heights) it comes out elsewhere.
TEST(screen_sculpt_a_stroke_done_again_on_a_micro_level_sees_its_heights) {
    Ball ball(5);
    std::string err;
    CHECK(microDivide(ball.mesh, 2, err));
    microNoise(ball.mesh, 0.03f, 4.0f, 1);
    const float mid = kSize * 0.5f;
    ScreenSculpt::Dab d;
    d.radius = 60.0f, d.strength = 0.8f, d.brush = BrushType::Clay;
    const glm::vec2 ways[2][2] = {{{mid - 50.0f, mid - 10.0f}, {mid + 50.0f, mid + 10.0f}}, {{mid + 10.0f, mid - 50.0f}, {mid - 10.0f, mid + 50.0f}}};
    const auto press = [&](int k) {
        ScreenSculpt::Dab p = d;
        p.x = ways[k][0].x, p.y = ways[k][0].y;
        return p;
    };
    Mesh waited = ball.mesh;
    for (int k = 0; k < 2; ++k) {
        ScreenSculpt pic;
        CHECK(pic.begin(ball.v, ball.cast(waited)));
        const ScreenSculpt::Dab p = press(k);
        pic.ground(waited, 1, &p);
        ball.draw(pic, d, ways[k][0], ways[k][1]);
        Ball::lay(pic, waited);
    }
    std::vector<ScreenSculpt> pics(2);
    CHECK(pics[0].begin(ball.v, ball.cast(ball.mesh)));
    const ScreenSculpt::Dab first = press(0);
    pics[0].ground(ball.mesh, 1, &first);
    ball.draw(pics[0], d, ways[0][0], ways[0][1]);
    pics[1].beginOn(pics[0]);
    ball.draw(pics[1], d, ways[1][0], ways[1][1]);
    Mesh redone = ball.mesh;
    Ball::lay(pics[0], redone);
    const float height = farthest(ball.mesh, redone);
    CHECK(pics[1].crosses());
    BVH tree;
    tree.build(redone);
    Mesh blind = redone;
    ScreenSculpt anew, low;
    CHECK(pics[1].again(anew, redone, 1, press(1), Ball::by(redone, tree)));
    CHECK(pics[1].again(low, blind, 1, press(1), [&](const glm::vec3& from, const glm::vec3& way, glm::vec3& at) {
        RayHit hit;
        if (!tree.raycast(blind, from, way, hit)) return false;
        at = hit.position;
        return true;
    }));
    Ball::lay(anew, redone), Ball::lay(low, blind);
    const float off = farthest(waited, redone) / height, without = farthest(waited, blind) / height;
    std::printf("  done again on a Micro level: %.5f of the height off the one that waited, %.4f from the base alone\n", double(off), double(without));
    CHECK(off < 1e-3f);
    CHECK(without > 0.01f); // (or this test shows nothing)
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
