// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// ScreenSculpt::again(): a stroke begun on the picture of others, before they are on the mesh, comes out as if the pen had waited for them.
#include "TestHarness.h"

#include "app/PicturePick.h"
#include "core/BVH.h"
#include "core/FocusDetail.h"
#include "core/Micro.h"
#include "core/Primitives.h"
#include "core/ScreenSculpt.h"
#include "core/Stroke.h"
#include "core/Symmetry.h"

#include <thread>
#include <filesystem>
#include <atomic>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <memory>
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
        ScreenSculpt::Press p;
        p.brush = d, p.brush->x = ways[k][0].x, p.brush->y = ways[k][0].y;
        return p; // (every point goes along)
    };
    Mesh waited = ball.mesh;
    for (int k = 0; k < 2; ++k) {
        ScreenSculpt pic;
        CHECK(pic.begin(ball.v, ball.cast(waited)));
        pic.ground(waited, press(k));
        ball.draw(pic, d, ways[k][0], ways[k][1]);
        Ball::lay(pic, waited);
    }
    std::vector<ScreenSculpt> pics(2);
    CHECK(pics[0].begin(ball.v, ball.cast(ball.mesh)));
    pics[0].ground(ball.mesh, press(0));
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
    CHECK(pics[1].again(anew, redone, press(1), Ball::by(redone, tree)) == ScreenSculpt::Again::Done);
    CHECK(pics[1].again(low, blind, press(1), [&](const glm::vec3& from, const glm::vec3& way, glm::vec3& at) {
        RayHit hit;
        if (!tree.raycast(blind, from, way, hit)) return false;
        at = hit.position;
        return true;
    }) == ScreenSculpt::Again::Done);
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

// The two read the surface from two pictures: the one that waited from the one drawn, the one done again from rays. They show the same mesh, but not from the same place in each
// pixel. Begun at the model's outline, where a part of a pixel is much depth, both must still put their dabs in one place.
TEST(screen_sculpt_a_stroke_done_again_at_the_outline_is_the_one_that_waited_whichever_place_in_the_pixel_its_picture_shows) {
    constexpr int kSide = 900;
    Mesh ring = makeTorus(640, 2.0f);
    ring.recomputeAllNormals();
    {
        const std::vector<glm::vec3> n = ring.normals;
        for (size_t i = 0; i < ring.positions.size(); ++i) { // (folds)
            const glm::vec3 p = ring.positions[i];
            ring.positions[i] += n[i] * (0.025f * std::sin(14.0f * p.x + 3.0f * p.y) * std::cos(11.0f * p.z - 4.0f * p.x));
        }
    }
    ring.recomputeAllNormals();
    BVH tree;
    tree.build(ring);
    struct Case {
        float turn, lean;
        glm::vec2 a, along, b, back; // the first stroke, ending at the outline; the second, begun there
        BrushType brush;
        bool in;
    };
    // From the pictures the first two come out the same, the others 13 to 61 % of the height apart.
    const Case cases[] = {
        {0x1.068a74p-3f, 0x1.44251cp-2f, {0x1.5202e8p+9f, 0x1.93fd1p+8f}, {0x1.e663dep+3f, -0x1.348bcap+3f}, {0x1.77aefp+9f, 0x1.643184p+8f}, {-0x1.59365p+2f, 0x1.1a1ec4p+4f}, BrushType::Clay, false},
        {0x1.846p+2f, 0x1.7ea2b4p-2f, {0x1.910c24p+8f, 0x1.1545dcp+9f}, {-0x1.ca666ep+3f, 0x1.5cc6e4p+3f}, {0x1.55df3cp+8f, 0x1.2bc8fp+9f}, {0x1.f00fd8p+1f, -0x1.206f7cp+4f}, BrushType::Clay, true},
        {0x1.ce18cp+0f, 0x1.7254bp-1f, {0x1.5ee152p+9f, 0x1.4e9d94p+8f}, {0x1.e8b482p+3f, 0x1.30ddb8p+3f}, {0x1.86c3c6p+9f, 0x1.8060ap+8f}, {-0x1.23ac8cp+4f, 0x1.62bdccp+1f}, BrushType::Clay, false},
        {0x1.3af256p+1f, 0x1.39c3b8p+0f, {0x1.270d18p+9f, 0x1.bf17ecp+7f}, {-0x1.c852aep+2f, -0x1.087128p+4f}, {0x1.165fecp+9f, 0x1.2477bcp+7f}, {0x1.09062ep+4f, 0x1.033f2p+3f}, BrushType::Clay, true},
        {0x1.7b514cp+2f, 0x1.5d9fdp-1f, {0x1.54c99cp+7f, 0x1.b469f2p+8f}, {-0x1.15d968p+3f, -0x1.f88e18p+3f}, {0x1.faca78p+6f, 0x1.651098p+8f}, {-0x1.e10f68p+1f, 0x1.20d51p+4f}, BrushType::Clay, false},
        {0x1.ae1f6p+0f, 0x1.a71b26p-1f, {0x1.48723p+8f, 0x1.0d5328p+8f}, {-0x1.dc7f8ap+0f, -0x1.1e74c2p+4f}, {0x1.3ee528p+8f, 0x1.62ea3cp+7f}, {0x1.ac4484p+3f, 0x1.95e3ep+3f}, BrushType::Clay, false},
        {0x1.a26cbp+1f, 0x1.222004p+0f, {0x1.0ed734p+9f, 0x1.38296ep+9f}, {-0x1.168928p+2f, -0x1.17747cp+4f}, {0x1.035a64p+9f, 0x1.0a0f6p+9f}, {0x1.e0ed18p+3f, 0x1.55dcd2p+3f}, BrushType::Standard, false},
        {0x1.46ef2ap+2f, 0x1.2d2df2p-1f, {0x1.62c274p+9f, 0x1.51134ap+8f}, {0x1.90a368p+3f, 0x1.9dd77cp+3f}, {0x1.843b1p+9f, 0x1.963948p+8f}, {-0x1.1db46p+0f, -0x1.267c0cp+4f}, BrushType::Standard, false},
        {0x1.be562cp+1f, 0x1.829716p-1f, {0x1.ca1de6p+7f, 0x1.6c645ap+8f}, {-0x1.438806p+3f, -0x1.dc8dc2p+3f}, {0x1.65871p+7f, 0x1.224f2cp+8f}, {0x1.1cab44p+4f, 0x1.35ee44p+2f}, BrushType::Clay, false},
        {0x1.98cce2p+0f, 0x1.ce7f74p-1f, {0x1.88ca52p+7f, 0x1.782a9p+8f}, {-0x1.7015e8p+2f, -0x1.10e72ep+4f}, {0x1.4c6424p+7f, 0x1.1e9ae2p+8f}, {0x1.fb03dep+3f, 0x1.2dd216p+3f}, BrushType::Clay, false},
    };
    ScreenSculpt::View v;
    v.width = v.height = kSide;
    PicturePickFrom from; // (the canvas is the picture)
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSide), float(kSide));
    Camera& cam = from.pick.camera;
    cam.distance = 6.0f, cam.fovY = 0.45f;
    const glm::vec2 aside(-0.125f, -0.375f);
    size_t number = 0, over = 0;
    for (const Case& c : cases) {
        const glm::vec3 eye = 6.0f * glm::vec3(std::cos(c.turn) * std::cos(c.lean), std::sin(c.lean), std::sin(c.turn) * std::cos(c.lean));
        cam.yaw = 1.57079633f - c.turn, cam.pitch = c.lean;
        if (glm::distance(cam.position(), eye) > 0.01f) cam.pitch = -c.lean;
        CHECK(glm::distance(cam.position(), eye) < 1e-4f);
        v.view = cam.view(), v.proj = cam.projection();
        ScreenSculpt::Dab d;
        d.radius = 120.0f, d.strength = 0.5f, d.brush = c.brush, d.invert = c.in, d.share = 1.0f;
        const auto draw = [&](ScreenSculpt& pic, glm::vec2 at, glm::vec2 step) {
            for (int i = 0; i < 6; ++i) {
                d.x = at.x + step.x * float(i), d.y = at.y + step.y * float(i);
                pic.pen(d);
                pic.takeChanged();
            }
            pic.lift();
        };
        const auto press = [&](glm::vec2 at) {
            ScreenSculpt::Dab p = d;
            p.x = at.x, p.y = at.y;
            return p;
        };
        const ScreenSculpt::Rect all{0, 0, kSide, kSide};
        ScreenSculpt first;
        CHECK(first.begin(v, ScreenSculpt::castDepth(v, all, Ball::by(ring, tree))));
        const ScreenSculpt::Dab p = press(c.a), q = press(c.b);
        first.ground(ring, 1, &p);
        draw(first, c.a, c.along);
        ScreenSculpt second;
        second.beginOn(first);
        draw(second, c.b, c.back);
        Mesh before = ring;
        Ball::lay(first, before);
        BVH now;
        now.build(before);
        // The depths of a view whose pixels' middles lie where `aside` says, told as those of this one.
        ScreenSculpt::View beside = v;
        beside.proj = glm::translate(glm::mat4(1.0f), glm::vec3(-2.0f * aside / float(kSide), 0.0f)) * v.proj;
        const std::vector<float> drawn = ScreenSculpt::castDepth(beside, all, Ball::by(before, now));
        float off[3];
        for (const int way : {0, 1, 2}) { // the dabs' places from the pictures; from the mesh; from the mesh, and too few points for any plane
            const bool mesh = way > 0;
            const ScreenSculpt::Press points = way == 2 ? ScreenSculpt::Press{size_t(1) << 14, std::nullopt, {}, false, {}, {}, {}} : ScreenSculpt::Press{1, q, {}, false, {}, {}, {}};
            const auto picker = [&] { return mesh ? std::make_shared<PicturePick>(from, before, now) : nullptr; };
            ScreenSculpt anew, waited;
            CHECK(second.again(anew, before, points, Ball::by(before, now), picker()) == ScreenSculpt::Again::Done);
            CHECK(waited.begin(v, drawn));
            waited.pickWith(picker());
            waited.ground(before, points);
            draw(waited, c.b, c.back);
            Mesh redone = before, truth = before;
            Ball::lay(anew, redone);
            // (a dab with too few points for its plane: the stroke is done again before it is laid, waited or not)
            ScreenSculpt settled;
            CHECK(waited.doubted() == (way == 2));
            if (way == 2) {
                CHECK(waited.scarce() > 0 && anew.scarce() > 0);
                CHECK(waited.again(settled, before, points, Ball::by(before, now), picker()) == ScreenSculpt::Again::Done);
            }
            ScreenSculpt& final = way == 2 ? settled : waited;
            Ball::lay(final, truth);
            off[way] = farthest(redone, truth) / farthest(before, truth);
            if (!mesh) continue;
            // Both alike isn't enough: the first dab lies where today's ray, by the view's matrices alone, meets the mesh; every one within a brush of the pen.
            const auto laid = final.onMesh(nullptr, nullptr);
            CHECK(laid.size() == 6);
            const glm::dmat4 inv = glm::inverse(glm::dmat4(v.proj) * glm::dmat4(v.view));
            glm::vec3 hitAt(0.0f);
            CHECK(pickNearCursor(c.b.x, -c.b.y, d.radius, [&](float px, float down, glm::vec3& out) {
                const glm::dvec2 at(double(px) / kSide * 2.0 - 1.0, double(-down) / kSide * 2.0 - 1.0);
                const glm::dvec4 e = inv * glm::dvec4(at, -1.0, 1.0), g = inv * glm::dvec4(at, 1.0, 1.0);
                const glm::dvec3 near = glm::dvec3(e) / e.w;
                RayHit hit;
                if (!now.raycast(before, glm::vec3(near), glm::vec3(glm::normalize(glm::dvec3(g) / g.w - near)), hit)) return false;
                out = hit.position;
                return true;
            }, hitAt));
            CHECK(!laid.empty() && glm::distance(laid[0].kernel.center, hitAt) < 0.01f * laid[0].kernel.r);
            for (size_t i = 0; i < laid.size(); ++i) {
                const glm::vec4 q4 = v.proj * v.view * glm::vec4(laid[i].kernel.center, 1.0f);
                const glm::vec2 at = (glm::vec2(q4) / q4.w * 0.5f + 0.5f) * float(kSide);
                CHECK(glm::distance(at, c.b + c.back * float(i)) < 1.05f * d.radius);
            }
        }
        std::printf("  at the outline, case %zu, %s%s: %.1f %% of the height apart with the places from the pictures, %.2f %% from the mesh, %.2f %% from it with too few points\n", ++number, brushName(c.brush), c.in ? " carved" : "", double(100.0f * off[0]), double(100.0f * off[1]), double(100.0f * off[2]));
        CHECK(off[1] <= 0.05f);
        CHECK(off[2] <= 0.05f);
        over += off[0] > 0.05f;
    }
    CHECK(over > 0); // (or this test shows nothing)
}

// The mesh is only lent to a stroke under the pen. If it changes all the same, an undo or another model in its place, the stroke never looks at it again and goes on
// from its picture.
TEST(screen_sculpt_a_stroke_lets_go_of_a_mesh_that_changes_under_the_pen) {
    const Ball ball;
    enum class How { Undo, Other, Tree }; // a point put back, another model in its place, and the same model with its tree built anew: node numbers mean other nodes
    for (const How how : {How::Undo, How::Other, How::Tree}) {
        Mesh mesh = ball.mesh;
        mesh.clearDirty(); // (as after a frame)
        BVH tree;
        tree.build(mesh);
        PicturePickFrom from;
        from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize));
        from.pick.camera.distance = 6.0f, from.pick.camera.fovY = 0.5f;
        ScreenSculpt pic;
        CHECK(pic.begin(ball.v, ball.cast(mesh)));
        ScreenSculpt::Dab d;
        d.radius = 40.0f, d.strength = 0.5f, d.share = 1.0f, d.x = kSize * 0.5f - 40.0f, d.y = kSize * 0.5f;
        pic.ground(mesh, 4, &d);
        pic.pickWith(std::make_shared<PicturePick>(from, mesh, tree));
        CHECK(pic.dab(d));
        CHECK(pic.picks());
        if (how == How::Tree) {
            tree.build(mesh);
        } else if (how == How::Other) {
            mesh = makeIcosphere(3);
        } else {
            mesh.positions[0] *= 1.01f;
            mesh.markDirty(0);
        }
        d.x += 12.0f;
        CHECK(pic.dab(d));
        CHECK(!pic.picks());
        CHECK(pic.doubted()); // (done again before it is laid)
        CHECK(pic.dabs() == 2);
    }
}

// The view is turned while a stroke is still being laid, and the next begins on the drawing of the turned view: no points, no mesh to ask. It is doubted, and done
// again it is the stroke that waited, whatever the drawing was like.
TEST(screen_sculpt_a_stroke_begun_on_a_turned_drawing_without_points_is_the_one_that_waited) {
    constexpr int kSide = 400;
    const Ball ball;
    BVH tree;
    tree.build(ball.mesh);
    PicturePickFrom from;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSide), float(kSide));
    Camera& cam = from.pick.camera;
    cam.distance = 6.0f, cam.fovY = 0.5f;
    const auto view = [&](float yaw) {
        cam.yaw = yaw;
        ScreenSculpt::View v;
        v.view = cam.view(), v.proj = cam.projection(), v.width = v.height = kSide;
        return v;
    };
    const ScreenSculpt::Rect all{0, 0, kSide, kSide};
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) {
        ScreenSculpt::Dab d;
        d.brush = brush, d.radius = 40.0f, d.strength = 0.6f, d.share = 1.0f, d.y = 205.0f;
        const auto draw = [&](ScreenSculpt& pic, float x) {
            for (int i = 0; i < 12; ++i) {
                d.x = x + 6.0f * float(i);
                CHECK(pic.dab(d));
            }
        };
        const ScreenSculpt::View one = view(0.3f);
        ScreenSculpt first;
        CHECK(first.begin(one, ScreenSculpt::castDepth(one, all, Ball::by(ball.mesh, tree))));
        first.ground(ball.mesh, 1);
        draw(first, 160.0f);
        const ScreenSculpt::View turned = view(0.7f);
        // (The drawing: the old mesh in the new view, the waiting stroke missing from it: worse than any the card makes.)
        ScreenSculpt second;
        CHECK(second.begin(turned, ScreenSculpt::castDepth(turned, all, Ball::by(ball.mesh, tree))));
        second.doubt();
        draw(second, 150.0f);
        Mesh laid = ball.mesh;
        Ball::lay(first, laid);
        BVH now;
        now.build(laid);
        d.x = 150.0f;
        const ScreenSculpt::Press press{1, d, {}, false, {}, {}, {}};
        ScreenSculpt anew, waited;
        CHECK(second.again(anew, laid, press, Ball::by(laid, now), std::make_shared<PicturePick>(from, laid, now)) == ScreenSculpt::Again::Done);
        CHECK(anew.groundPoints() > 0);
        ScreenSculpt third; // (and one that goes on from it, far off it on the view, is doubted too)
        third.beginOn(second);
        CHECK(second.groundPoints() == 0 && third.groundPoints() == 0 && third.doubted());
        CHECK(waited.begin(turned, ScreenSculpt::castDepth(turned, all, Ball::by(laid, now))));
        waited.pickWith(std::make_shared<PicturePick>(from, laid, now));
        waited.ground(laid, press);
        draw(waited, 150.0f);
        Mesh a = laid, b = laid;
        Ball::lay(anew, a), Ball::lay(waited, b);
        CHECK(farthest(laid, b) > 0.0f);
        CHECK(farthest(a, b) == 0.0f);
    }
}

// A Micro level's heights change between two dabs (another stroke laid, tiles put out): the picker lets go, the stroke is doubted, and done again on the level as
// it is by then it is the one that waited. If they change once more under the stroke done again, that one is doubted too: whoever lays it can see it.
TEST(screen_sculpt_a_stroke_whose_levels_heights_change_under_it_is_the_one_that_waited) {
    constexpr int kSide = 400;
    Ball ball;
    std::string error;
    CHECK(microDivide(ball.mesh, 2, error));
    microNoise(ball.mesh, 0.01f, 12.0f);
    BVH tree;
    tree.build(ball.mesh);
    PicturePickFrom from;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSide), float(kSide));
    Camera& cam = from.pick.camera;
    cam.distance = 6.0f, cam.fovY = 0.5f;
    ScreenSculpt::View v;
    v.view = cam.view(), v.proj = cam.projection(), v.width = v.height = kSide;
    const ScreenSculpt::Rect all{0, 0, kSide, kSide};
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) {
        ScreenSculpt::Dab d;
        d.brush = brush, d.radius = 40.0f, d.strength = 0.6f, d.share = 1.0f, d.y = 205.0f;
        const auto draw = [&](ScreenSculpt& pic, int begin, int end) {
            for (int i = begin; i < end; ++i) {
                d.x = 150.0f + 6.0f * float(i);
                CHECK(pic.dab(d));
            }
        };
        const ScreenSculpt::Press press{1, d, {}, false, {}, {}, {}};
        Mesh level = ball.mesh;
        const auto raise = [&] { microNoise(level, 0.02f, 9.0f, 7); };
        ScreenSculpt pic;
        CHECK(pic.begin(v, ScreenSculpt::castDepth(v, all, Ball::by(level, tree))));
        pic.pickWith(std::make_shared<PicturePick>(from, level, tree));
        pic.ground(level, press);
        draw(pic, 0, 6);
        CHECK(pic.picks() && !pic.doubted());
        raise();
        draw(pic, 6, 12);
        CHECK(!pic.picks() && pic.doubted() && pic.letGo());
        ScreenSculpt anew, waited;
        CHECK(pic.again(anew, level, press, Ball::by(level, tree), std::make_shared<PicturePick>(from, level, tree)) == ScreenSculpt::Again::Done);
        CHECK(anew.picks() && !anew.letGo());
        CHECK(waited.begin(v, ScreenSculpt::castDepth(v, all, Ball::by(level, tree))));
        waited.pickWith(std::make_shared<PicturePick>(from, level, tree));
        waited.ground(level, press);
        draw(waited, 0, 12);
        Mesh a = level, b = level;
        Ball::lay(anew, a), Ball::lay(waited, b);
        CHECK(farthest(level, b) > 0.0f);
        CHECK(farthest(a, b) == 0.0f);
        const auto late = std::make_shared<PicturePick>(from, level, tree);
        raise();
        ScreenSculpt third;
        CHECK(pic.again(third, level, press, Ball::by(level, tree), late) == ScreenSculpt::Again::Done);
        CHECK(!third.picks() && third.letGo());
    }
}

// A streamed level while a stroke is done again and laid: another thread asks for its tiles to go all the time. Held, none goes, and the stroke is to the bit the
// one of a level that is there in full; let go of, they go.
TEST(screen_sculpt_no_tile_goes_while_a_stroke_is_done_again_or_laid) {
    constexpr int kSide = 400;
    const auto dir = std::filesystem::temp_directory_path() / "sf-picture-tiles-test";
    std::filesystem::create_directories(dir);
    const std::string path = (dir / "head.sfdetail").string();
    std::string error;
    CHECK(focusWriteSyntheticHead(path, 40000, FocusDetail::kCoarseLevel + 1, error)); // (finer than what is always there: else nothing streams)
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) {
        Mesh whole, streamed;
        const auto all = FocusDetail::open(path, whole, error), some = FocusDetail::open(path, streamed, error);
        CHECK(all && some);
        if (!all || !some) return;
        all->ensureAllFull(*whole.micro, false);
        BVH tree;
        tree.build(whole);
        PicturePickFrom from;
        from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSide), float(kSide));
        Camera& cam = from.pick.camera;
        cam.distance = 6.0f, cam.fovY = 0.5f;
        ScreenSculpt::View v;
        v.view = cam.view(), v.proj = cam.projection(), v.width = v.height = kSide;
        const ScreenSculpt::Rect box{0, 0, kSide, kSide};
        ScreenSculpt::Dab d;
        d.brush = brush, d.radius = 40.0f, d.strength = 0.6f, d.share = 1.0f, d.y = 205.0f;
        const ScreenSculpt::Press press{1, d, {}, false, {}, {}, {}};
        const auto shown = [&](ScreenSculpt& pic, const Mesh& m) {
            CHECK(pic.begin(v, ScreenSculpt::castDepth(v, box, Ball::by(m, tree))));
            pic.pickWith(std::make_shared<PicturePick>(from, m, tree));
            pic.ground(m, press);
            for (int i = 0; i < 12; ++i) {
                d.x = 150.0f + 6.0f * float(i);
                CHECK(pic.dab(d));
            }
        };
        ScreenSculpt a, b, a2, b2;
        shown(a, whole), shown(b, streamed); // (drawn on the coarse tiles: that is what may differ)
        CHECK(a.again(a2, whole, press, Ball::by(whole, tree), std::make_shared<PicturePick>(from, whole, tree)) == ScreenSculpt::Again::Done);
        Mesh laid = whole;
        Ball::lay(a2, laid);
        std::vector<glm::vec4> under;
        for (const ScreenSculpt::OnMesh& o : b.onMesh(nullptr, nullptr)) under.emplace_back(o.kernel.center, 1.5f * o.reach());
        some->budgetBytes = 0;
        std::atomic<bool> stop{false};
        std::atomic<int> asked{0};
        size_t full = 0;
        std::thread frames;
        ScreenSculpt::Scratch scratch;
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        {
            const FocusDetail::Hold still(some);
            microFullNear(streamed, tree, under);
            full = some->stats().fullTiles;
            CHECK(full > 0);
            frames = std::thread([&] {
                while (!stop) some->update(streamed, FocusView{}, FocusBrush{}, 1000.0), ++asked;
            });
            while (asked < 20) std::this_thread::yield(); // (without the hold they are gone after eight)
            CHECK(b.again(b2, streamed, press, Ball::by(streamed, tree), std::make_shared<PicturePick>(from, streamed, tree)) == ScreenSculpt::Again::Done);
            CHECK(b2.picks() && !b2.letGo());
            b2.lay(streamed, scratch, points, moves);
            CHECK(some->stats().fullTiles == full && some->stats().demoted == 0);
            stop = true;
            frames.join();
        }
        CHECK(!points.empty());
        int took = 0; // (let go of, they go, a few a frame; the smallest budget there is still keeps one)
        for (; took < 5000 && some->stats().fullTiles > 1; ++took) some->update(streamed, FocusView{}, FocusBrush{}, 1000.0);
        std::printf("  %zu tiles full while held, asked %d times; let go of, %d frames until they went\n", full, asked.load(), took);
        CHECK(some->stats().fullTiles <= 1);
        for (size_t i = 0; i < points.size(); ++i) streamed.positions[points[i]] += moves[i];
        CHECK(farthest(whole, laid) > 0.0f);
        CHECK(farthest(laid, streamed) == 0.0f);
    }
}
