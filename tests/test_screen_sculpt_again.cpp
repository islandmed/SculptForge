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
#include "core/Parts.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptCover.h"
#include "core/ScreenSculptLeans.h"
#include "core/Stroke.h"
#include "core/Symmetry.h"
#include "core/ThreadPool.h"

#include <thread>
#include <filesystem>
#include <atomic>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <map>
#include <memory>
#include <utility>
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
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay, BrushType::Crease, BrushType::Trim}) // (Trim: plain cuts to its floor)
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

TEST(screen_sculpt_a_stroke_knows_whether_it_comes_near_the_ones_before) {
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

// A dab that needs only some of the points under it takes the same ones as its image, each the other's twin: the model stays its own mirror image, to the bit.
TEST(screen_sculpt_planes_from_some_of_the_points_keep_both_sides_of_a_mirror_alike) {
    const Ball ball;
    const float mid = kSize * 0.5f;
    Symmetry sym;
    sym.x = true;
    const SymCopy copy = symmetryCopies(sym)[1];
    Mesh model = ball.mesh;
    model.clearDirty();
    const auto twins = ScreenSculpt::twins(model, copy);
    const size_t enough = ScreenSculpt::kEnough;
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay, BrushType::Crease})
        for (const glm::vec2 from : {glm::vec2(mid + 60.0f, mid - 40.0f), glm::vec2(mid + 12.0f, mid - 40.0f)}) { // (the second: each side's dabs reach over to the other's)
            Mesh got[2];
            for (const bool some : {false, true}) {
                ScreenSculpt::kEnough = some ? 300 : model.vertexCount(); // (some 3800 lie under the brush)
                ScreenSculpt::Dab d;
                d.radius = 40.0f, d.strength = 0.8f, d.brush = brush, d.x = from.x, d.y = from.y;
                ScreenSculpt pic;
                CHECK(pic.begin(ball.v, ball.cast(model)));
                pic.roam();
                CHECK(pic.mirror(copy));
                ScreenSculpt::Press press{1, d, {}, false, {}, {}, {}};
                press.twins = twins;
                pic.ground(model, press);
                ball.draw(pic, d, from, from + glm::vec2(20.0f, 80.0f));
                CHECK(pic.scarce() == 0 && !pic.needsTwins());
                ScreenSculpt::Scratch scratch;
                scratch.twins = twins.get();
                std::vector<uint32_t> points;
                std::vector<glm::vec3> moves;
                pic.lay(model, scratch, points, moves);
                CHECK(!points.empty());
                got[some] = model;
                for (size_t i = 0; i < points.size(); ++i) got[some].positions[points[i]] += moves[i];
                size_t pairs = 0, unlike = 0;
                for (uint32_t i = 0; i < model.vertexCount(); ++i) {
                    const uint32_t t = twins->at(model, i);
                    if (t == i) continue;
                    ++pairs, unlike += !(got[some].positions[t] == copy.point(got[some].positions[i]));
                }
                CHECK(pairs > model.vertexCount() / 2);
                CHECK(unlike == 0);
            }
            ScreenSculpt::kEnough = enough;
            const float high = farthest(got[0], model), off = farthest(got[0], got[1]);
            std::printf("  mirrored %s from some of the points: %.4f of the height off the one from all\n", brushName(brush), double(off / high));
            CHECK(off > 0.0f && off < 0.05f * high); // (fewer were taken indeed, and it is nearly the same stroke)
        }
}

// The mesh under a mirrored stroke, asked the plain way: every point through every dab and its image, the normals and the tree anew after each.
class PlainPick : public ScreenSculpt::Picker {
public:
    PlainPick(const PicturePickFrom& from, const Mesh& mesh, const SymCopy& copy) : from_(from), start_(mesh), now_(mesh), copy_(copy), kept_(mesh.vertexCount(), ScreenSculpt::Point{}.from), notes_(mesh.vertexCount(), 0.0f) { tree_.build(now_); }
    bool holds() const override { return true; }
    bool pick(const ScreenSculpt::Dab& d, bool shown, ScreenSculpt::Picked& out) override {
        DabPickFrom f = from_.pick;
        f.x = f.canvas.x + d.x, f.y = f.canvas.y + f.canvas.w - d.y, f.radiusPx = std::max(d.full, d.radius), f.pressed = d.radius / f.radiusPx;
        PickSmoother once = from_.filter;
        DabParams p;
        if (!pickDabAgain(f, [&](const glm::vec3& origin, const glm::vec3& dir, bool, RayHit& hit) { return tree_.raycast(now_, origin, dir, hit); }, shown ? &once : &from_.filter, p)) return false;
        out.at = p.center, out.radius = p.radius;
        return true;
    }
    void laid(const ScreenSculpt::OnMesh& dab) override {
        const float kexp = std::exp2(2.0f * std::clamp(dab.kernel.focal, -1.0f, 1.0f));
        const ScreenSculpt::OnMesh::Image image{&copy_, 1.0f, glm::vec3(0.0f)};
        for (size_t v = 0; v < now_.vertexCount(); ++v) {
            ScreenSculpt::Point p{now_.positions[v], kept_[v], now_.normals[v], 1.0f, uint32_t(v), notes_[v]};
            dab.carry(p, kexp, glm::vec3(0.0f), &image);
            now_.positions[v] = p.x, kept_[v] = p.from, notes_[v] = p.note;
            most_ = std::max(most_, glm::distance(p.x, start_.positions[v]));
        }
        now_.recomputeAllNormals();
        tree_.build(now_);
    }
    void within(const glm::vec3& centre, float radius, const std::function<bool(uint32_t)>& keep, std::vector<uint32_t>& points, float) override {
        points.clear();
        for (uint32_t v = 0; v < start_.vertexCount(); ++v)
            if (glm::distance(now_.positions[v], centre) <= 1.001f * radius && keep(v)) points.push_back(v);
    }
    float moved(const glm::vec3&, float, size_t = 0) const override { return 1.001f * most_; }
    size_t dabsLaid() const override { return 0; }
    Stands point(uint32_t v) override { return {now_.positions[v], now_.normals[v], glm::vec3(0.0f), 1.0f}; }
    glm::vec3 place(uint32_t v) override { return now_.positions[v]; }
    void ask(std::span<const uint32_t>, const glm::vec3&, float) override { ++asked; }
    void normals(std::span<const uint32_t> points, glm::vec3* out) override {
        for (size_t i = 0; i < points.size(); ++i) out[i] = now_.normals[points[i]];
    }
    bool weighs() const override { return false; }
    void mirrored(const SymCopy&) override { told = true; }
    bool told = false; // (it knows the image from the start)
    size_t asked = 0;

private:
    PicturePickFrom from_;
    Mesh start_, now_;
    SymCopy copy_;
    BVH tree_;
    std::vector<glm::vec3> kept_;
    std::vector<float> notes_;
    float most_ = 0.0f;
};

// A brush too small for the points that go along asks the mesh for more on both sides, each with its twin: the planes it has with every point going along, and the model
// stays its own mirror image, to the bit.
TEST(screen_sculpt_a_small_mirrored_brush_asks_the_mesh_for_both_sides) {
    const Ball ball;
    const float mid = kSize * 0.5f;
    Symmetry sym;
    sym.x = true;
    const SymCopy copy = symmetryCopies(sym)[1];
    Mesh model = ball.mesh;
    model.clearDirty();
    const auto twins = ScreenSculpt::twins(model, copy);
    PicturePickFrom from;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize));
    from.pick.camera.distance = 6.0f, from.pick.camera.fovY = 0.5f;
    struct Enough {
        size_t was = ScreenSculpt::kEnough;
        ~Enough() { ScreenSculpt::kEnough = was; }
    } enough;
    for (const size_t want : {size_t(1000), enough.was}) // (some 3800 lie under the brush: a part of them, and all there are)
        for (const BrushType brush : {BrushType::Standard, BrushType::Clay, BrushType::Crease})
            for (const float beside : {60.0f, 12.0f}) { // (the second: each side's dabs reach over to the other's)
                ScreenSculpt::kEnough = want;
                Mesh got[2];
                std::vector<ScreenSculpt::OnMesh> dabs[2];
                size_t asked[2] = {0, 0}, along[2] = {0, 0};
                for (const bool few : {false, true}) {
                    ScreenSculpt::Dab d;
                    d.radius = 40.0f, d.strength = 0.8f, d.brush = brush, d.x = mid + beside, d.y = mid - 40.0f;
                    ScreenSculpt pic;
                    CHECK(pic.begin(ball.v, ball.cast(model)));
                    pic.roam();
                    CHECK(pic.mirror(copy));
                    const auto picker = std::make_shared<PlainPick>(from, model, copy);
                    pic.pickWith(picker);
                    ScreenSculpt::Press press{few ? size_t(64) : size_t(1), d, {}, false, {}, {}, {}};
                    press.twins = twins;
                    pic.ground(model, press);
                    ball.draw(pic, d, {d.x, d.y}, {d.x + 20.0f, d.y + 60.0f});
                    CHECK(picker->told && pic.scarce() == 0 && !pic.needsTwins());
                    asked[few] = picker->asked, along[few] = pic.groundPoints(), dabs[few] = pic.onMesh(nullptr, nullptr);
                    ScreenSculpt::Scratch scratch;
                    scratch.twins = twins.get();
                    std::vector<uint32_t> points;
                    std::vector<glm::vec3> moves;
                    pic.lay(model, scratch, points, moves);
                    CHECK(!points.empty());
                    got[few] = model;
                    for (size_t i = 0; i < points.size(); ++i) got[few].positions[points[i]] += moves[i];
                    size_t unlike = 0;
                    for (uint32_t i = 0; i < model.vertexCount(); ++i)
                        if (const uint32_t t = twins->at(model, i); t != i) unlike += !(got[few].positions[t] == copy.point(got[few].positions[i]));
                    CHECK(unlike == 0);
                }
                const float high = farthest(got[0], model), off = farthest(got[0], got[1]);
                float turned = 0.0f;
                CHECK(dabs[0].size() == dabs[1].size() && dabs[0].size() > 4);
                for (size_t i = 0; i < std::min(dabs[0].size(), dabs[1].size()); ++i) turned = std::max(turned, glm::distance(dabs[0][i].kernel.areaNormal, dabs[1][i].kernel.areaNormal));
                std::printf("  small mirrored %s, %zu wanted, %.0f px beside: %zu points along, asked %zu times; a plane %.2g off, the surface %.2g of the height off the one with all %zu along\n",
                            brushName(brush), want, double(beside), along[1], asked[1], double(turned), double(off / high), along[0]);
                CHECK(asked[0] == 0 && asked[1] > 0 && along[1] < along[0] / 8);
                CHECK(turned < 1e-4f && off < 1e-4f * high);
            }
}

// ... and with a mask and covered points that are others on each side: the two planes of every dab are those with every point going along.
TEST(screen_sculpt_a_small_mirrored_brush_asks_with_each_sides_own_mask_and_cover) {
    const Ball ball;
    const float mid = kSize * 0.5f;
    Symmetry sym;
    sym.x = true;
    const SymCopy copy = symmetryCopies(sym)[1];
    Mesh model = ball.mesh;
    model.clearDirty();
    BVH tree;
    tree.build(model);
    const auto twins = ScreenSculpt::twins(model, copy);
    PicturePickFrom from;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize));
    from.pick.camera.distance = 6.0f, from.pick.camera.fovY = 0.5f;
    struct Enough {
        size_t was = ScreenSculpt::kEnough;
        ~Enough() { ScreenSculpt::kEnough = was; }
    } enough;
    const ScreenSculpt::Weight mask = [&](uint32_t v) { return std::clamp(0.6f + 2.0f * model.positions[v].y, 0.0f, 1.0f); };
    const ScreenSculpt::Weight imageMask = [&](uint32_t v) { return std::clamp(0.5f - 2.0f * model.positions[v].y, 0.0f, 1.0f); };
    const ScreenSculpt::Weight cover = [&](uint32_t v) { return model.positions[v].x > 0.36f ? -1.0f : 1.0f; };
    const ScreenSculpt::Weight imageCover = [&](uint32_t v) { return model.positions[v].y < -0.25f ? -1.0f : 1.0f; };
    for (const size_t want : {size_t(1000), enough.was})
        for (const bool covered : {false, true})
            for (const BrushType brush : {BrushType::Standard, BrushType::Clay, BrushType::Crease}) {
                ScreenSculpt::kEnough = want;
                std::vector<ScreenSculpt::OnMesh> dabs[2];
                for (const bool few : {false, true}) {
                    ScreenSculpt::Dab d;
                    d.radius = 40.0f, d.strength = 0.8f, d.brush = brush, d.x = mid + 60.0f, d.y = mid - 40.0f;
                    ScreenSculpt pic;
                    CHECK(pic.begin(ball.v, ball.cast(model)));
                    pic.roam();
                    CHECK(pic.mirror(copy));
                    ScreenSculpt::Press press{few ? size_t(64) : size_t(1), d, mask, false, {}, {}, {}};
                    press.imageWeight = imageMask, press.twins = twins;
                    if (covered) press.atReach = cover, press.imageAtReach = imageCover;
                    pic.pickWith(std::make_shared<PicturePick>(from, model, tree, press.weight, press.atReach, press.imageWeight, press.imageAtReach));
                    pic.ground(model, press);
                    ball.draw(pic, d, {d.x, d.y}, {d.x + 20.0f, d.y + 60.0f});
                    CHECK(pic.asks() == few && pic.scarce() == 0);
                    dabs[few] = pic.onMesh(nullptr, nullptr);
                }
                CHECK(dabs[0].size() == dabs[1].size() && dabs[0].size() > 4);
                float here = 0.0f, there = 0.0f;
                size_t uneven = 0;
                for (size_t i = 0; i < std::min(dabs[0].size(), dabs[1].size()); ++i) {
                    const ScreenSculpt::OnMesh &a = dabs[0][i], &b = dabs[1][i];
                    CHECK(a.uneven == b.uneven && a.alone == b.alone);
                    here = std::max({here, glm::distance(a.kernel.areaNormal, b.kernel.areaNormal), glm::distance(a.kernel.areaCenter, b.kernel.areaCenter) / a.kernel.r});
                    if (!a.uneven || !b.uneven) continue;
                    ++uneven;
                    const PlaneKernel p = a.other().kernel, q = b.other().kernel;
                    there = std::max({there, glm::distance(p.areaNormal, q.areaNormal), glm::distance(p.areaCenter, q.areaCenter) / p.r});
                }
                std::printf("  small mirrored %s, a mask of its own on each side%s, %zu wanted: planes %.2g off here, %.2g there, %zu of %zu dabs uneven\n", brushName(brush), covered ? " and covered points" : "", want,
                            double(here), double(there), uneven, dabs[1].size());
                CHECK(uneven > 0);
                CHECK(here < 1e-4f && there < 1e-4f);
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
        for (const int way : {0, 1, 2}) { // the dabs' places from the pictures; from the mesh; from the mesh, and too few points go along for any plane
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
            // (too few go along: each dab asks the mesh for the rest, and its plane stands)
            CHECK(!waited.doubted() && waited.scarce() == 0 && anew.scarce() == 0);
            ScreenSculpt& final = waited;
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

// Two strokes far from each other, the second drawn before the first is laid: it has no mesh to ask for its normals, so it is done again at the lay, and is then the same
// stroke as alone on the mesh the first has landed on, to the bit.
TEST(screen_sculpt_a_later_stroke_apart_from_the_others_is_the_one_alone_on_the_landed_mesh) {
    const Ball ball;
    PicturePickFrom from;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize));
    from.pick.camera.distance = 6.0f, from.pick.camera.fovY = 0.5f;
    const float mid = kSize * 0.5f;
    Mesh start = ball.mesh;
    start.clearDirty();
    BVH first;
    first.build(start);
    for (const bool grid : {false, true})
        for (const BrushType brush : {BrushType::Standard, BrushType::Clay, BrushType::Crease})
            for (const bool in : {false, true}) {
                ScreenSculpt::Dab d;
                d.radius = 24.0f, d.strength = 0.8f, d.brush = brush, d.invert = in;
                const auto press = [&](float x) {
                    ScreenSculpt::Dab p = d;
                    p.x = x, p.y = mid;
                    return ScreenSculpt::Press{4, p, {}, false, {}, {}, {}};
                };
                const auto draw = [&](ScreenSculpt& pic, float x) {
                    ball.draw(pic, d, {x, mid - 20.0f}, {x, mid + 20.0f});
                };
                ScreenSculpt one, two, anew, alone;
                CHECK(one.begin(ball.v, ball.cast(start)));
                if (grid) one.roam();
                one.pickWith(std::make_shared<PicturePick>(from, start, first));
                one.ground(start, press(mid - 85.0f));
                draw(one, mid - 85.0f);
                one.pickWith(nullptr);
                CHECK(!one.doubted());
                two.beginOn(one);
                if (grid) two.roam();
                draw(two, mid + 85.0f);
                CHECK(!two.crosses() && two.doubted());
                Mesh landed = start;
                Ball::lay(one, landed);
                landed.clearDirty();
                BVH now;
                now.build(landed);
                CHECK(two.again(anew, landed, press(mid + 85.0f), Ball::by(landed, now), std::make_shared<PicturePick>(from, landed, now)) == ScreenSculpt::Again::Done);
                CHECK(alone.begin(ball.v, ball.cast(landed)));
                if (grid) alone.roam();
                alone.pickWith(std::make_shared<PicturePick>(from, landed, now));
                alone.ground(landed, press(mid + 85.0f));
                draw(alone, mid + 85.0f);
                CHECK(!alone.doubted());
                const float jump = two.apart(anew).most;
                Mesh a = landed, b = landed, drawn = landed;
                Ball::lay(anew, a), Ball::lay(alone, b), Ball::lay(two, drawn);
                const float high = farthest(landed, b);
                std::printf("  %s%s%s apart from the one before: %.5f of the height off the one alone (%.4f if kept as drawn); the picture jumps by %.2f px\n", brushName(brush), in ? ", carved" : "", grid ? ", on the grid" : "",
                            double(farthest(a, b) / high), double(farthest(drawn, b) / high), double(jump));
                CHECK(high > 0.0f);
                CHECK(farthest(a, b) == 0.0f);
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
static void heightsChangeUnderIt(BrushType brush) {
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
// (two: in one they took 110 s on GitHub, 12-29)
TEST(screen_sculpt_a_stroke_whose_levels_heights_change_under_it_is_the_one_that_waited_standard) { heightsChangeUnderIt(BrushType::Standard); }
TEST(screen_sculpt_a_stroke_whose_levels_heights_change_under_it_is_the_one_that_waited_clay) { heightsChangeUnderIt(BrushType::Clay); }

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

// A plane whose points go along asks for their normals alone; one that asks the mesh gets the whole points. In whatever order: the same bits.
TEST(screen_sculpt_normals_asked_alone_are_those_of_the_whole_points) {
    const Ball ball;
    Mesh mesh = ball.mesh;
    mesh.clearDirty();
    CHECK(mesh.hasRings());
    BVH tree;
    tree.build(mesh);
    PicturePickFrom from;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize));
    from.pick.camera.distance = 6.0f, from.pick.camera.fovY = 0.5f;
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay, BrushType::Crease}) {
        ScreenSculpt pic;
        CHECK(pic.begin(ball.v, ball.cast(mesh)));
        ScreenSculpt::Dab d;
        d.radius = 40.0f, d.strength = 0.8f, d.brush = brush, d.x = kSize * 0.5f - 40.0f, d.y = kSize * 0.5f;
        pic.pickWith(std::make_shared<PicturePick>(from, mesh, tree));
        pic.ground(mesh, 4, &d);
        ball.draw(pic, d, {d.x, d.y}, {d.x + 130.0f, d.y});
        PicturePick alone(from, mesh, tree), whole(from, mesh, tree);
        const std::vector<ScreenSculpt::OnMesh> dabs = pic.onMesh(nullptr, nullptr);
        CHECK(dabs.size() > 8);
        size_t asked = 0, turned = 0, unlike = 0, after = 0;
        for (size_t i = 0; i < dabs.size(); ++i) {
            if (i % 3 == 0) {
                std::vector<uint32_t> points;
                whole.within(dabs[i].kernel.center, 1.5f * dabs[i].kernel.r, [](uint32_t) { return true; }, points);
                std::sort(points.begin(), points.end());
                std::erase_if(points, [&](uint32_t v) { return (v + i) % 5 == 0; }); // (not always the same ones)
                std::vector<glm::vec3> normals(points.size());
                alone.normals(points, normals.data());
                whole.ask(points, dabs[i].kernel.center, dabs[i].kernel.r);
                for (size_t k = 0; k < points.size(); ++k) {
                    const auto p = whole.point(points[k]);
                    ++asked, turned += p.normal != mesh.normals[points[k]], unlike += p.normal != normals[k];
                    if (k % 4 == i % 4) { // (and the whole point after its normal alone)
                        const auto q = alone.point(points[k]);
                        after += q.normal != p.normal || q.x != p.x;
                    }
                }
            }
            alone.laid(dabs[i]), whole.laid(dabs[i]);
        }
        std::printf("  %s: %zu normals asked alone, %zu of them turned, %zu not alike, %zu whole points after them not alike\n", brushName(brush), asked, turned, unlike, after);
        CHECK(turned > 1000);
        CHECK(unlike == 0 && after == 0);
    }
}

namespace {
// The picker that offers every point of the mesh: what the boxes' answer is held against, to the bit.
struct OffersAll : PicturePick {
    float moved(const glm::vec3&, float, size_t = 0) const override { return 1e6f; }
    size_t n;
    OffersAll(const PicturePickFrom& from, const Mesh& mesh, const BVH& tree) : PicturePick(from, mesh, tree), n(mesh.vertexCount()) {}
    void within(const glm::vec3&, float, const std::function<bool(uint32_t)>& keep, std::vector<uint32_t>& points, float) override {
        points.clear();
        for (uint32_t v = 0; v < n; ++v)
            if (keep(v)) points.push_back(v);
    }
};
} // namespace

// A small brush asks the mesh for its planes' points (gather()). With dabs piled on one place, what it takes through the dabs must stay near what it finds in
// reach: padded by every earlier dab's reach, small Clay took the whole model through all of them and a stroke was on the mesh after 30 s.
TEST(screen_sculpt_a_small_brush_asks_for_little_more_than_it_finds_however_many_dabs) {
    const Ball ball;
    const float mid = kSize * 0.5f;
    Mesh model = ball.mesh;
    model.clearDirty();
    BVH tree;
    tree.build(model);
    PicturePickFrom from;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize));
    from.pick.camera.distance = 6.0f, from.pick.camera.fovY = 0.5f;
    struct Way { BrushType brush; size_t dabs; float radius; bool owned; }; // (owned: the tree has its list of each leaf's own points)
    BVH listed;
    listed.build(model);
    listed.addVertexOwners(model);
    for (const Way way : {Way{BrushType::Clay, 200, 12.0f, false}, Way{BrushType::Clay, 200, 12.0f, true}, Way{BrushType::Flatten, 200, 12.0f, true}, Way{BrushType::Trim, 200, 12.0f, false},
                          Way{BrushType::Standard, 400, 60.0f, true}}) {
        Mesh got[2];
        size_t dabs = 0;
        ScreenSculpt::Gathered at100, at200, last;
        for (const bool all : {false, true}) {
            ScreenSculpt::Dab d;
            d.radius = way.radius, d.strength = 1.0f, d.brush = way.brush, d.x = mid - 20.0f, d.y = mid;
            ScreenSculpt pic;
            CHECK(pic.begin(ball.v, ball.cast(model)));
            pic.roam();
            const auto picker = all ? std::make_shared<OffersAll>(from, model, tree) : std::make_shared<PicturePick>(from, model, way.owned ? listed : tree);
            pic.pickWith(picker);
            pic.ground(model, 64, &d);
            d.share = 1.0f;
            for (size_t i = 0; pic.dabs() < way.dabs && i < 4 * way.dabs; ++i) { // (to and fro over one place)
                const float t = float(i % 16) / 8.0f;
                d.x = mid - 20.0f + 40.0f * (t < 1.0f ? t : 2.0f - t);
                pic.pen(d);
                pic.takeChanged();
                const ScreenSculpt::Gathered g = pic.gathered();
                if (!all && g.reached > 0) {
                    if ((pic.dabs() >= 100 && at100.asked == 0) || (pic.dabs() >= 200 && at200.asked == 0)) (at100.asked == 0 ? at100 : at200) = g;
                    last = g;
                }
            }
            pic.lift();
            if (!all) dabs = pic.dabs();
            got[all] = model;
            ScreenSculpt::Scratch scratch;
            std::vector<uint32_t> points;
            std::vector<glm::vec3> moves;
            pic.lay(model, scratch, points, moves);
            for (size_t i = 0; i < points.size(); ++i) got[all].positions[points[i]] += moves[i];
        }
        std::printf("  %s, %zu dabs: taken through the dabs / in reach: dab 100 %zu / %zu, dab 200 %zu / %zu, the last %zu / %zu\n", brushName(way.brush), dabs, at100.asked, at100.reached, at200.asked, at200.reached, last.asked, last.reached);
        CHECK(dabs >= way.dabs && last.asked > 0);
        // (eight times what it finds, or at most 2,000 points asked in all: the ray's walk leaves a node of some hundred points closed where the brush holds many,
        // and a brush that finds few is brought a few hundred more. The bar was 8x alone; widened on purpose with that.)
        CHECK(last.asked <= std::max<size_t>(8 * last.reached, 2000));
        CHECK(last.asked <= 2 * at100.asked); // (it doesn't grow with the dabs)
        CHECK(got[0].positions == got[1].positions);
        CHECK(got[0].positions != model.positions);
    }
}

// How coarse a set of points a plane is made of goes from dab to dab (planeUnder). From ground of few points on to dense ground in one step, the first dab there took
// every point under it: 1.65 of 3.6 million on a head, and that frame 755 ms.
TEST(screen_sculpt_a_pen_that_comes_from_sparse_ground_to_dense_asks_for_no_more_than_its_plane_needs) {
    Mesh model = makeIcosphere(5); // (left of the middle)
    const Mesh dense = makeIcosphere(8);
    const uint32_t first = uint32_t(model.positions.size());
    for (glm::vec3& p : model.positions) p = 0.6f * p + glm::vec3(-0.7f, 0.0f, 0.0f);
    for (const glm::vec3& p : dense.positions) model.positions.push_back(0.6f * p + glm::vec3(0.7f, 0.0f, 0.0f));
    for (const auto& t : dense.triangles) model.triangles.push_back(t + first);
    model.rebuildTopology();
    model.recomputeAllNormals();
    model.clearDirty();
    const Ball ball(2); // (its view)
    BVH tree;
    tree.build(model);
    tree.addVertexOwners(model);
    PicturePickFrom from;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize));
    from.pick.camera.distance = 6.0f, from.pick.camera.fovY = 0.5f;
    const float mid = kSize * 0.5f, side = 92.0f;
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) {
        // The dense ball's first dab: come to it from the other one, and as the first of a stroke.
        size_t asked[2] = {}, reached[2] = {};
        glm::vec3 normal[2];
        for (const bool comes : {true, false}) {
            ScreenSculpt::Dab d;
            d.radius = 50.0f, d.strength = 0.5f, d.brush = brush, d.y = mid;
            ScreenSculpt pic;
            CHECK(pic.begin(ball.v, ball.cast(model)));
            pic.roam();
            pic.pickWith(std::make_shared<PicturePick>(from, model, tree));
            d.x = comes ? mid - side : mid + side;
            pic.ground(model, 64, &d);
            if (comes)
                for (int i = 0; i < 3; ++i, d.x += 2.0f) CHECK(pic.dab(d));
            d.x = mid + side;
            CHECK(pic.dab(d));
            asked[comes] = pic.gathered().asked, reached[comes] = pic.gathered().reached;
            normal[comes] = pic.onMesh(nullptr, nullptr).back().kernel.areaNormal;
        }
        const float apart = glm::degrees(std::acos(std::min(glm::dot(normal[0], normal[1]), 1.0f)));
        std::printf("  %s: the first dab on dense ground, asked / in reach: from sparse ground %zu / %zu, a stroke's first %zu / %zu; the planes %.3f degrees apart\n", brushName(brush), asked[1], reached[1],
                    asked[0], reached[0], double(apart));
        CHECK(asked[0] > 0 && reached[0] >= ScreenSculpt::kEnough);
        CHECK(asked[1] <= 2 * asked[0]);
        CHECK(apart < 0.5f);
    }
}

static Mesh denseOnTheRight() {
    // (a ball of 10,000 points whose right half has 64 times as many)
    Mesh model = makeIcosphere(5);
    std::vector<glm::uvec3> right;
    std::vector<glm::uvec3> left;
    for (const auto& t : model.triangles) (model.positions[t.x].x + model.positions[t.y].x + model.positions[t.z].x > 0.0f ? right : left).push_back(t);
    for (int k = 0; k < 3; ++k) {
        std::map<std::pair<uint32_t, uint32_t>, uint32_t> middle;
        const auto mid = [&](uint32_t a, uint32_t b) {
            const auto [it, anew] = middle.try_emplace({std::min(a, b), std::max(a, b)}, uint32_t(model.positions.size()));
            if (anew) model.positions.push_back(glm::normalize(model.positions[a] + model.positions[b]));
            return it->second;
        };
        std::vector<glm::uvec3> finer;
        finer.reserve(4 * right.size());
        for (const auto& t : right) {
            const uint32_t a = mid(t.x, t.y), b = mid(t.y, t.z), c = mid(t.z, t.x);
            finer.push_back({t.x, a, c}), finer.push_back({t.y, b, a}), finer.push_back({t.z, c, b}), finer.push_back({a, b, c});
        }
        right = std::move(finer);
    }
    model.triangles = std::move(left);
    model.triangles.insert(model.triangles.end(), right.begin(), right.end());
    model.rebuildTopology();
    model.recomputeAllNormals();
    model.clearDirty();
    return model;
}

// The same where the two grounds touch: at usual spacing the border passes under the brush, and there is no jump to tell it by.
TEST(screen_sculpt_a_pen_that_slides_from_sparse_ground_into_dense_asks_for_no_more_than_its_planes_need) {
    const Mesh model = denseOnTheRight();
    const Ball ball(2); // (its view)
    BVH tree;
    tree.build(model);
    tree.addVertexOwners(model);
    PicturePickFrom from;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize));
    from.pick.camera.distance = 6.0f, from.pick.camera.fovY = 0.5f;
    const size_t enough = std::exchange(ScreenSculpt::kEnough, size_t(1000)); // (so that a ball this small has far too many)
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay})
        for (const float apart : {0.2f, 0.3f}) {
            ScreenSculpt::Dab d;
            d.radius = 60.0f, d.strength = 0.5f, d.brush = brush, d.y = kSize * 0.5f, d.x = kSize * 0.5f - 80.0f;
            ScreenSculpt pic;
            CHECK(pic.begin(ball.v, ball.cast(model)));
            pic.roam();
            pic.pickWith(std::make_shared<PicturePick>(from, model, tree));
            pic.ground(model, 64, &d);
            size_t most = 0, at = 0, dabs = 0, fewest = ~size_t(0);
            for (; d.x < kSize * 0.5f + 70.0f; d.x += apart * d.radius) {
                CHECK(pic.dab(d));
                const ScreenSculpt::Gathered g = pic.gathered();
                std::printf(" %zu", g.asked);
                if (++dabs; g.asked > most) most = g.asked, at = dabs;
                fewest = std::min(fewest, g.reached);
            }
            std::printf("\n  %s, dabs %.1f of the radius apart: at most %zu points asked, dab %zu of %zu; %zu are enough, the fewest found %zu\n", brushName(brush), double(apart), most, at, dabs, ScreenSculpt::kEnough, fewest);
            CHECK(most <= 4 * ScreenSculpt::kEnough);
            CHECK(fewest >= 100);
        }
    ScreenSculpt::kEnough = enough;
}

namespace {

// Six dabs on a dense model, each asking it for some twenty thousand points: with 2, 4 or 8 threads their planes are those of one, to the bit.
void sameOnAnyThreads(const char* name, const Ball& ball, const Mesh& model, const BVH& tree, const ScreenSculpt::Press& how, const SymCopy* copy, float pixels) {
    // (A plane takes a coarser set as soon as that has kEnough points, however large the brush: 16000 are too few for the threads to share them out. Here it wants more.)
    struct Enough {
        size_t was = std::exchange(ScreenSculpt::kEnough, size_t(20000));
        ~Enough() { ScreenSculpt::kEnough = was; }
    } more;
    const float mid = kSize * 0.5f;
    const std::vector<float> depth = ScreenSculpt::castDepth(ball.v, {0, 0, kSize, kSize}, Ball::by(model, tree));
    PicturePickFrom from;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize));
    from.pick.camera.distance = 6.0f, from.pick.camera.fovY = 0.5f;
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) {
        std::vector<ScreenSculpt::OnMesh> alone;
        size_t underOne = 0;
        for (const int threads : {1, 2, 4, 8}) {
            ThreadPool own(threads);
            const PoolInstead instead(own);
            ScreenSculpt::Dab d;
            d.radius = pixels, d.strength = 0.8f, d.brush = brush, d.x = mid + 30.0f, d.y = mid - 40.0f;
            ScreenSculpt::Press press = how;
            press.each = 64, press.brush = d;
            // (its answers kept for the stroke, as the app has them: none from the thread count before)
            if (press.atReach) press.atReach = ScreenSculpt::askedOnce(press.atReach, model.vertexCount());
            if (press.imageAtReach) press.imageAtReach = ScreenSculpt::askedOnce(press.imageAtReach, model.vertexCount());
            ScreenSculpt pic;
            CHECK(pic.begin(ball.v, depth));
            pic.roam();
            if (copy) CHECK(pic.mirror(*copy));
            pic.pickWith(std::make_shared<PicturePick>(from, model, tree, press.weight, press.atReach, press.imageWeight, press.imageAtReach));
            pic.ground(model, press);
            for (int i = 0; i < 6; ++i, d.x += 4.0f, d.y += 7.0f) CHECK(pic.dab(d));
            CHECK(pic.asks() && pic.scarce() == 0);
            const std::vector<ScreenSculpt::OnMesh> dabs = pic.onMesh(nullptr, nullptr);
            const size_t under = pic.gathered().reached;
            CHECK(dabs.size() == 6 && under > 4 * 4096); // (enough for the threads)
            if (threads == 1) {
                alone = dabs, underOne = under;
                continue;
            }
            CHECK(under == underOne && dabs.size() == alone.size());
            size_t unlike = 0;
            for (size_t i = 0; i < std::min(dabs.size(), alone.size()); ++i) {
                const PlaneKernel &a = alone[i].kernel, &b = dabs[i].kernel;
                unlike += !(a.areaNormal == b.areaNormal && a.areaCenter == b.areaCenter && a.center == b.center && alone[i].uneven == dabs[i].uneven);
                if (!alone[i].uneven || !dabs[i].uneven) continue;
                const PlaneKernel p = alone[i].other().kernel, q = dabs[i].other().kernel;
                unlike += !(p.areaNormal == q.areaNormal && p.areaCenter == q.areaCenter);
            }
            std::printf("  %s, %s, %d threads: %zu points under the last dab, %zu planes unlike\n", name, brushName(brush), threads, under, unlike);
            CHECK(unlike == 0);
        }
    }
}

SymCopy acrossX() {
    Symmetry sym;
    sym.x = true;
    return symmetryCopies(sym)[1];
}

} // namespace

TEST(screen_sculpt_a_dabs_points_asked_on_many_threads_are_those_of_one) {
    const Ball ball(8); // (650000 points, some 20000 under the brush)
    const SymCopy copy = acrossX();
    Mesh model = ball.mesh;
    model.clearDirty();
    BVH tree;
    tree.build(model);
    tree.addVertexOwners(model);
    const auto twins = ScreenSculpt::twins(model, copy);
    for (const bool mirrored : {false, true})
        for (const bool masked : {false, true}) {
            ScreenSculpt::Press press;
            if (masked) press.weight = [&](uint32_t v) { return std::clamp(0.6f + 2.0f * model.positions[v].y, 0.0f, 1.0f); };
            if (masked && mirrored) press.imageWeight = [&](uint32_t v) { return std::clamp(0.5f - 2.0f * model.positions[v].y, 0.0f, 1.0f); };
            if (mirrored) press.twins = twins;
            sameOnAnyThreads(mirrored ? masked ? "mirrored, a mask on each side" : "mirrored" : masked ? "a mask" : "plain", ball, model, tree, press, mirrored ? &copy : nullptr, 54.0f); // (some 18000 points a side, all of them taken)
        }
}

// ... and with an eye before the skin on each side, within the brush: each point asks a ray whether that covers it, and points on several threads share their corners.
TEST(screen_sculpt_a_dabs_covered_points_asked_on_many_threads_are_those_of_one) {
    const Ball ball(8);
    const SymCopy copy = acrossX();
    const Mesh eye = makeIcosphere(5);
    Mesh model = ball.mesh;
    for (const float side : {1.0f, -1.0f}) { // (the other's image: its triangles turned round)
        const uint32_t first = uint32_t(model.positions.size());
        for (const glm::vec3& p : eye.positions) model.positions.push_back((0.1f * p + glm::vec3(0.45f, 0.0f, 1.15f)) * glm::vec3(side, 1.0f, 1.0f));
        for (const auto& t : eye.triangles) model.triangles.push_back((side > 0.0f ? t : glm::uvec3(t.x, t.z, t.y)) + first);
    }
    model.rebuildTopology();
    model.recomputeAllNormals();
    model.clearDirty();
    BVH tree;
    tree.build(model);
    tree.addVertexOwners(model);
    const auto twins = ScreenSculpt::twins(model, copy);
    const auto depth = std::make_shared<const std::vector<float>>(ScreenSculpt::castDepth(ball.v, {0, 0, kSize, kSize}, Ball::by(model, tree)));
    const std::shared_ptr<const Shells> shells = shellsIn(model);
    CHECK(shells->count == 3);
    for (const bool mirrored : {false, true}) {
        const CoveredShells own(model, tree, ball.v, depth, shells, 0.32f), image(model, tree, viewOfImage(ball.v, copy), nullptr, shells, 0.32f);
        ScreenSculpt::Press press;
        press.atReach = [&](uint32_t v) { return own(v) ? PictureWeights::kCovered : 1.0f; };
        if (mirrored) press.imageAtReach = [&](uint32_t v) { return image(v) ? PictureWeights::kCovered : 1.0f; }, press.twins = twins;
        sameOnAnyThreads(mirrored ? "an eye on each side, mirrored" : "an eye", ball, model, tree, press, mirrored ? &copy : nullptr, 50.0f);
        std::printf("  covered of all asked: %zu, on the image's side %zu\n", own.found(), image.found());
        CHECK(own.found() > 100 && (!mirrored || image.found() > 100));
    }
}

// The order a plane's sums go in is the one std::sort gave them, in both of its forms (by point number; row by row where the rows are few), for short lists and long.
TEST(screen_sculpt_a_dabs_points_are_in_the_order_they_always_were) {
    const auto chosen = [](uint64_t i, uint32_t level, size_t n) { // (as ScreenSculptLay.cpp picks a row's point)
        uint64_t v = i;
        for (uint32_t l = level; l > 0; --l) v = 2 * v + ((((v << 5) + l) * 0x9E3779B97F4A7C15ull) >> 63);
        return uint32_t(v < n ? v : i << level);
    };
    std::vector<uint64_t> room, other;
    uint64_t seed = 1;
    const auto next = [&](uint64_t below) { return (seed = seed * 6364136223846793005ull + 1442695040888963407ull) % (below << 20) >> 20; };
    size_t byNumber = 0, byRow = 0;
    for (const size_t n : {size_t(70001), size_t(3600007), size_t(28000003)})
        for (const uint32_t level : {0u, 1u, 3u, 4u, 5u, 7u, 9u})
            for (const size_t many : {size_t(0), size_t(1), size_t(700), size_t(2047), size_t(2048), size_t(9000), size_t(79000)}) {
                const size_t rows = (n + (size_t(1) << level) - 1) >> level;
                std::vector<uint32_t> points;
                for (size_t i = 0; i < many; ++i) { // (points of the set: a row's own, or that of one of its halves; some twice, as a mirrored dab's list has them)
                    const uint64_t row = next(rows), half = 2 * row + next(2);
                    const bool own = level == 0 || next(2) == 0 || half << (level - 1) >= n;
                    points.push_back(own ? chosen(row, level, n) : chosen(half, level - 1, n));
                }
                std::vector<uint32_t> was = points;
                if (rows <= size_t(1) << 18 && level > 0) {
                    ++byRow;
                    const auto place = [&](uint32_t v) {
                        const uint64_t row = uint64_t(v) >> level;
                        return row * 4 + (chosen(row, level, n) == v ? 0u : 1u + uint32_t((uint64_t(v) >> (level - 1)) & 1u));
                    };
                    std::sort(was.begin(), was.end(), [&](uint32_t x, uint32_t y) { return place(x) < place(y); });
                } else {
                    ++byNumber;
                    std::sort(was.begin(), was.end());
                }
                ScreenSculpt::inOrder(points, level, n, room, other);
                CHECK(points == was);
            }
    CHECK(byNumber > 20 && byRow > 20);
}

// A dab lists the points near it from one walk through the model's boxes, kept for its other sets, for the same dab shown again and for the whole one after it (gather):
// what its planes are made of is what a walk of its own for every list finds, the same points in the same order. The pen comes from sparse ground on to dense, in one
// step and across the border; it shows dabs and lays them.
TEST(screen_sculpt_lists_from_one_walk_are_those_of_a_walk_each) {
    const Mesh model = denseOnTheRight();
    const Ball ball(2); // (its view)
    BVH tree;
    tree.build(model);
    tree.addVertexOwners(model);
    Symmetry sym;
    sym.y = true; // (the two halves are left and right)
    const SymCopy copy = symmetryCopies(sym)[1];
    const auto twins = ScreenSculpt::twins(model, copy);
    PicturePickFrom from;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize));
    from.pick.camera.distance = 6.0f, from.pick.camera.fovY = 0.5f;
    const float mid = kSize * 0.5f;
    const ScreenSculpt::Weight mask = [&](uint32_t v) { return std::clamp(0.6f + 2.0f * model.positions[v].y, 0.0f, 1.0f); };
    const ScreenSculpt::Weight imageMask = [&](uint32_t v) { return std::clamp(0.6f - 2.0f * model.positions[v].y, 0.0f, 1.0f); };
    const size_t enough = std::exchange(ScreenSculpt::kEnough, size_t(1000));
    using Heard = std::vector<std::vector<uint32_t>>;
    for (const bool jumps : {true, false})
        for (const bool mirrored : {false, true})
            for (const bool masked : {false, true})
                for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) {
                    size_t shown = 0;
                    const auto stroke = [&](bool anew, int threads, Heard& heard) {
                        shown = 0;
                        ThreadPool own(threads);
                        const PoolInstead instead(own);
                        ScreenSculpt::Dab d;
                        d.radius = 50.0f, d.strength = 0.8f, d.brush = brush, d.x = mid - 90.0f, d.y = mid + 25.0f;
                        ScreenSculpt pic;
                        CHECK(pic.begin(ball.v, ball.cast(model)));
                        pic.roam();
                        if (mirrored) CHECK(pic.mirror(copy));
                        ScreenSculpt::Press press{64, d, masked ? mask : ScreenSculpt::Weight{}, false, {}, {}, {}};
                        if (mirrored) press.imageWeight = masked ? imageMask : ScreenSculpt::Weight{}, press.twins = twins;
                        pic.pickWith(std::make_shared<PicturePick>(from, model, tree, press.weight, press.atReach, press.imageWeight, press.imageAtReach));
                        pic.ground(model, press);
                        ScreenSculpt::bySets = false, ScreenSculpt::walkAnew = anew, ScreenSculpt::heard = &heard;
                        for (int i = 0; i < 24; ++i) {
                            if (jumps && i == 4) d.x = mid + 45.0f;
                            d.share = 0.4f; // (most reports show a dab before it is whole)
                            pic.pen(d);
                            shown += pic.takeNews().showing.size();
                            d.x += jumps ? 3.0f : 7.0f;
                        }
                        pic.lift();
                        ScreenSculpt::bySets = true, ScreenSculpt::walkAnew = false, ScreenSculpt::heard = nullptr;
                        CHECK(pic.picks() && pic.asks());
                        return pic.gathered();
                    };
                    Heard each;
                    const ScreenSculpt::Gathered was = stroke(true, 1, each);
                    CHECK(was.walks == was.lists && each.size() >= 3 * 10 && shown >= 10);
                    for (const int threads : {1, 2, 4, 8}) {
                        Heard one;
                        const ScreenSculpt::Gathered now = stroke(false, threads, one);
                        size_t unlike = one.size() != each.size(), more = 0;
                        for (size_t i = 0; i + 2 < std::min(one.size(), each.size()); i += 3) unlike += one[i + 2] != each[i + 2], more += one[i] != each[i] || one[i + 1] != each[i + 1];
                        std::printf("  %s%s%s%s, %d threads: %zu planes, %zu of other points, %zu listed or asked for others besides; %zu walks for %zu lists (%zu, a walk each)\n", brushName(brush), jumps ? ", a jump" : ", across the border",
                                    mirrored ? ", mirrored" : "", masked ? ", a mask" : "", threads, one.size() / 3, unlike, more, now.walks, now.lists, was.walks);
                        CHECK(unlike == 0 && more == 0);
                        CHECK(now.lists == was.lists && now.walks < was.walks);
                    }
                }
    ScreenSculpt::kEnough = enough;
}

// By numbers alone: a walk for one set brings every point of each coarser one, at the end too, where the last row of a set isn't full and its first point stands in.
TEST(screen_sculpt_a_walk_brings_every_point_of_the_coarser_sets) {
    size_t missing = 0, looked = 0, besides = 0;
    for (const size_t n : {size_t(1), size_t(2), size_t(1000), size_t(4097), size_t(12289), size_t(40962), size_t(163842), size_t(2621442), size_t(3600002), size_t(6553602), size_t(28000001)}) {
        const uint32_t from = n <= 50000 ? 0 : uint32_t(((n - 1) >> 13) << 13); // (of a large one the last points: all full rows are alike)
        for (uint32_t step = 0; step <= 48; ++step)
            for (uint32_t v = from; v < n; ++v)
                if (ScreenSculpt::inSet(v, step, n))
                    for (uint32_t walk = step - std::min(step, 16u); walk <= step; ++walk) ++looked, missing += !ScreenSculpt::walkBrings(v, walk, n);
        for (uint32_t walk = 0; walk <= 48; ++walk) {
            size_t more = 0;
            for (uint32_t v = from; v < n; ++v) more += ScreenSculpt::walkBrings(v, walk, n) && !ScreenSculpt::inSet(v, walk, n);
            besides = std::max(besides, more);
        }
    }
    std::printf("  %zu of %zu missing; at most %zu brought besides a set's own\n", missing, looked, besides);
    CHECK(looked > 100000 && missing == 0 && besides <= 32);
}

// The same on the model: a stroke over its last points, for planes of more points and of fewer, so of several sets.
TEST(screen_sculpt_a_stroke_over_the_last_points_lists_them_as_a_walk_each_does) {
    Ball ball(7);
    Mesh& model = ball.mesh;
    const size_t n = model.vertexCount();
    // The last point some set of these has and a finer one hasn't, turned to the eye.
    uint32_t stands = 0;
    for (uint32_t v = uint32_t(((n - 1) >> 13) << 13); v < n; ++v)
        for (uint32_t step = 1; step <= 24; ++step)
            for (uint32_t walk = step - std::min(step, 16u); walk < step; ++walk)
                if (ScreenSculpt::inSet(v, step, n) && !ScreenSculpt::inSet(v, walk, n)) stands = v;
    CHECK(stands > 0);
    const glm::vec3 to = glm::normalize(model.positions[stands]), side = glm::normalize(glm::cross(std::abs(to.y) < 0.9f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f), to));
    const glm::mat3 turn = glm::transpose(glm::mat3(side, glm::cross(to, side), to));
    for (glm::vec3& x : model.positions) x = turn * x;
    model.recomputeAllNormals();
    BVH tree;
    tree.build(model);
    tree.addVertexOwners(model);
    PicturePickFrom from;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize));
    from.pick.camera.distance = 6.0f, from.pick.camera.fovY = 0.5f;
    size_t with = 0;
    const size_t enough = ScreenSculpt::kEnough;
    for (const size_t wanted : {size_t(200), size_t(400), size_t(700), size_t(1000), size_t(1500), size_t(2500)})
        for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) {
            ScreenSculpt::kEnough = wanted;
            std::vector<std::vector<uint32_t>> heard[2];
            for (const bool anew : {false, true}) {
                ScreenSculpt::Dab d;
                d.radius = 40.0f, d.strength = 0.5f, d.brush = brush, d.share = 0.4f, d.x = kSize * 0.5f - 20.0f, d.y = kSize * 0.5f;
                ScreenSculpt pic;
                CHECK(pic.begin(ball.v, ball.cast(model)));
                pic.roam();
                pic.pickWith(std::make_shared<PicturePick>(from, model, tree));
                pic.ground(model, 64, &d);
                ScreenSculpt::bySets = false, ScreenSculpt::walkAnew = anew, ScreenSculpt::heard = &heard[anew];
                for (int i = 0; i < 20; ++i, d.x += 2.0f) pic.pen(d), pic.takeNews();
                pic.lift();
                ScreenSculpt::bySets = true, ScreenSculpt::walkAnew = false, ScreenSculpt::heard = nullptr;
            }
            size_t unlike = heard[0].size() != heard[1].size(), lists = 0;
            for (size_t i = 0; i < std::min(heard[0].size(), heard[1].size()); ++i) unlike += heard[0][i] != heard[1][i];
            for (size_t i = 0; i < heard[1].size(); i += 3) lists += std::find(heard[1][i].begin(), heard[1][i].end(), stands) != heard[1][i].end();
            std::printf("  %s, %zu wanted: %zu planes, %zu lists unlike; point %u in %zu of them\n", brushName(brush), wanted, heard[1].size() / 3, unlike, stands, lists);
            CHECK(unlike == 0 && heard[1].size() >= 3 * 5);
            with += lists;
        }
    ScreenSculpt::kEnough = enough;
    CHECK(with > 0);
}

// A dab only shown, and the next one shown far from it with none laid between: the model is as it was, the ball is another one, and what the walk for the first found
// is not all there is under the second.
TEST(screen_sculpt_a_dab_shown_elsewhere_walks_for_itself) {
    Ball ball(7);
    const Mesh& model = ball.mesh;
    BVH tree;
    tree.build(model);
    tree.addVertexOwners(model);
    PicturePickFrom from;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize));
    from.pick.camera.distance = 6.0f, from.pick.camera.fovY = 0.5f;
    const size_t enough = std::exchange(ScreenSculpt::kEnough, size_t(1000));
    for (const bool flat : {false, true}) { // (without perspective a brush is as large everywhere: only the place tells one ball from another)
        if (flat) {
            const float half = 6.0f * std::tan(0.25f);
            ball.v.proj = glm::ortho(-half, half, -half, half, 0.1f, 20.0f), from.pick.camera.ortho = true;
        }
        for (const BrushType brush : {BrushType::Standard, BrushType::Clay})
            for (const float share : {0.15f, 0.3f}) {
                std::vector<std::vector<uint32_t>> heard[2];
                ScreenSculpt::Gathered g[2];
                size_t shown = 0;
                for (const bool anew : {false, true}) {
                    ScreenSculpt::Dab d;
                    d.radius = 40.0f, d.strength = 1.0f, d.brush = brush, d.share = share, d.y = kSize * 0.5f;
                    ScreenSculpt pic;
                    CHECK(pic.begin(ball.v, ball.cast(model)));
                    pic.roam();
                    pic.pickWith(std::make_shared<PicturePick>(from, model, tree));
                    pic.ground(model, 64, &d);
                    ScreenSculpt::bySets = false, ScreenSculpt::walkAnew = anew, ScreenSculpt::heard = &heard[anew];
                    for (int i = 0; i < 16; ++i) {
                        d.x = kSize * 0.5f + (i % 2 ? 45.0f : -45.0f);
                        pic.pen(d);
                        shown += pic.takeNews().showing.size();
                    }
                    pic.lift();
                    ScreenSculpt::bySets = true, ScreenSculpt::walkAnew = false, ScreenSculpt::heard = nullptr;
                    g[anew] = pic.gathered();
                }
                size_t unlike = heard[0].size() != heard[1].size();
                for (size_t i = 0; i < std::min(heard[0].size(), heard[1].size()); ++i) unlike += heard[0][i] != heard[1][i];
                std::printf("  %s%s, %.2f of a dab a report, to and fro: %zu planes, %zu lists unlike; %zu walks for %zu lists\n", brushName(brush), flat ? ", no perspective" : "", double(share), heard[0].size() / 3, unlike, g[0].walks, g[0].lists);
                CHECK(unlike == 0);
                CHECK(heard[0].size() >= 3 * 10 && shown >= 2 * 8);
            }
    }
    ScreenSculpt::kEnough = enough;
}

// What a walk found is not used once the pen is elsewhere or a dab has moved the ground: strong dabs over each other, the pen in one place and going on.
TEST(screen_sculpt_a_walk_is_not_kept_past_what_the_dabs_have_moved) {
    const Ball ball(7);
    const Mesh& model = ball.mesh;
    BVH tree;
    tree.build(model);
    tree.addVertexOwners(model);
    PicturePickFrom from;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize));
    from.pick.camera.distance = 6.0f, from.pick.camera.fovY = 0.5f;
    const size_t enough = std::exchange(ScreenSculpt::kEnough, size_t(1000));
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay, BrushType::Crease})
        for (const float on : {0.0f, 4.0f}) { // (px a dab)
            std::vector<std::vector<uint32_t>> heard[2];
            ScreenSculpt::Gathered g[2];
            for (const bool anew : {false, true}) {
                ScreenSculpt::Dab d;
                d.radius = 40.0f, d.strength = 1.0f, d.brush = brush, d.x = d.y = kSize * 0.5f;
                ScreenSculpt pic;
                CHECK(pic.begin(ball.v, ball.cast(model)));
                pic.roam();
                pic.pickWith(std::make_shared<PicturePick>(from, model, tree));
                pic.ground(model, 64, &d);
                ScreenSculpt::bySets = false, ScreenSculpt::walkAnew = anew, ScreenSculpt::heard = &heard[anew];
                for (int i = 0; i < 25; ++i, d.x += on) CHECK(pic.dab(d));
                ScreenSculpt::bySets = true, ScreenSculpt::walkAnew = false, ScreenSculpt::heard = nullptr;
                g[anew] = pic.gathered();
            }
            size_t unlike = heard[0].size() != heard[1].size();
            for (size_t i = 0; i < std::min(heard[0].size(), heard[1].size()); ++i) unlike += heard[0][i] != heard[1][i];
            std::printf("  %s, %.0f px a dab: %zu planes, %zu lists unlike; %zu walks for %zu lists\n", brushName(brush), double(on), heard[0].size() / 3, unlike, g[0].walks, g[0].lists);
            CHECK(unlike == 0);
            CHECK(g[0].walks > 1);
        }
    ScreenSculpt::kEnough = enough;
}

// By numbers alone, for every step: going through a set brings the points a walk for it keeps, all of them and no other, each once; at the end too, where the last row isn't full.
TEST(screen_sculpt_a_set_names_the_points_a_walk_for_it_brings) {
    size_t unlike = 0, looked = 0;
    for (const size_t n : {size_t(1), size_t(2), size_t(1000), size_t(4097), size_t(12289), size_t(40962), size_t(163842), size_t(3600002), size_t(28000001)})
        for (uint32_t step = 0; step <= 60; ++step) {
            const uint32_t level = (step + 3) / 4;
            const uint64_t row = n <= 50000 || level > 13 ? 0 : ((uint64_t(n) - 1) >> 13) << (13 - level); // (of a large one the last rows: all full ones are alike)
            const uint64_t from = row << level;
            if (n > 50000 && level > 13) continue; // (few points: the small ones have these steps)
            std::vector<uint32_t> named, brought;
            ScreenSculpt::setNames(step, n, row, [&](uint32_t v) {
                if (v >= from) named.push_back(v);
            });
            for (uint64_t v = from; v < n; ++v)
                if (ScreenSculpt::walkBrings(uint32_t(v), step, n)) brought.push_back(uint32_t(v));
            std::sort(named.begin(), named.end());
            unlike += named != brought, ++looked;
        }
    std::printf("  %zu of %zu sets unlike\n", unlike, looked);
    CHECK(unlike == 0 && looked > 500);
}

// A coarse set gone through by its own numbers, with a walk for the rim alone, gives every dab the list the walk of all the ball gave it: the same points in the same order,
// the planes and the dabs' places the same to the bit (the pen's ray asks for the boxes the walk hasn't brought up). Whatever is masked or covered, mirrored
// or not, on however many threads.
TEST(screen_sculpt_a_dab_that_goes_through_its_set_is_the_one_that_walked) {
    const Mesh model = denseOnTheRight();
    const Ball ball(2); // (its view)
    BVH tree;
    tree.build(model);
    tree.addVertexOwners(model);
    Symmetry sym;
    sym.y = true; // (the two halves are left and right)
    const SymCopy copy = symmetryCopies(sym)[1];
    const auto twins = ScreenSculpt::twins(model, copy);
    PicturePickFrom from;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize));
    from.pick.camera.distance = 6.0f, from.pick.camera.fovY = 0.5f;
    const float mid = kSize * 0.5f;
    const auto weight = [&](float side, bool masked, bool covered) -> ScreenSculpt::Weight {
        if (!masked && !covered) return {};
        return [&model, side, masked, covered](uint32_t v) {
            const glm::vec3& x = model.positions[v];
            if (covered && std::sin(23.0f * x.x) * std::sin(19.0f * side * x.y) > 0.7f) return PictureWeights::kCovered;
            return masked ? std::clamp(0.6f + 2.0f * side * x.y, 0.0f, 1.0f) : 1.0f;
        };
    };
    const size_t enough = std::exchange(ScreenSculpt::kEnough, size_t(1000));
    enum Mirror { None, Listed };
    using Heard = std::vector<std::vector<uint32_t>>;
    size_t rims = 0, alone = 0;
    for (const Mirror mirror : {None, Listed})
        for (const int held : {0, 1, 2, 3}) // (1: a mask, 2: covered points, 3: both)
            for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) {
                std::vector<ScreenSculpt::OnMesh> dabs;
                const auto stroke = [&](bool sets, int threads, Heard& heard) {
                    ThreadPool own(threads);
                    const PoolInstead instead(own);
                    ScreenSculpt::Dab d;
                    d.radius = 50.0f, d.strength = 0.8f, d.brush = brush, d.x = mid - 90.0f, d.y = mid + 25.0f;
                    ScreenSculpt pic;
                    CHECK(pic.begin(ball.v, ball.cast(model)));
                    pic.roam();
                    if (mirror != None) CHECK(pic.mirror(copy));
                    ScreenSculpt::Press press{64, d, weight(1.0f, held & 1, held & 2), false, {}, {}, {}};
                    if (mirror != None) press.imageWeight = weight(-1.0f, held & 1, held & 2);
                    if (mirror == Listed) press.twins = twins;
                    pic.pickWith(std::make_shared<PicturePick>(from, model, tree, press.weight, press.atReach, press.imageWeight, press.imageAtReach));
                    pic.ground(model, press);
                    ScreenSculpt::bySets = sets, ScreenSculpt::heard = &heard;
                    for (int i = 0; i < 24; ++i) {
                        if (i == 4) d.x = mid + 45.0f; // (a jump to ground nobody has touched)
                        d.share = 0.4f;
                        pic.pen(d);
                        d.x += i < 14 ? 3.0f : 9.0f;
                    }
                    pic.lift();
                    ScreenSculpt::bySets = true, ScreenSculpt::heard = nullptr;
                    CHECK(pic.picks() && pic.asks());
                    dabs = pic.onMesh(nullptr, nullptr);
                    return pic.gathered();
                };
                Heard walked;
                const ScreenSculpt::Gathered was = stroke(false, 1, walked);
                const std::vector<ScreenSculpt::OnMesh> then = dabs;
                CHECK(was.sets == 0 && was.walks > 1 && then.size() >= 6);
                for (const int threads : {1, 2, 8}) {
                    Heard named;
                    const ScreenSculpt::Gathered now = stroke(true, threads, named);
                    size_t apart = dabs.size() != then.size();
                    for (size_t i = 0; i < std::min(dabs.size(), then.size()); ++i) {
                        const ScreenSculpt::OnMesh &a = then[i], &b = dabs[i];
                        apart += a.kernel.center != b.kernel.center || a.kernel.r != b.kernel.r || a.kernel.areaNormal != b.kernel.areaNormal || a.kernel.areaCenter != b.kernel.areaCenter || a.uneven != b.uneven || a.alone != b.alone;
                        if (a.uneven && b.uneven) {
                            const PlaneKernel p = a.other().kernel, q = b.other().kernel;
                            apart += p.areaNormal != q.areaNormal || p.areaCenter != q.areaCenter;
                        }
                    }
                    size_t unlike = walked.size() != named.size();
                    for (size_t i = 0; i < std::min(walked.size(), named.size()); ++i) unlike += walked[i] != named[i];
                    std::printf("  %s, %s, held %d, %d threads: %zu of %zu lists unlike, %zu of %zu dabs apart; %zu sets gone through, %zu walks (%zu before)\n", brushName(brush),
                                mirror == None ? "no mirror" : "mirrored", held, threads, unlike, walked.size(), apart, dabs.size(), now.sets, now.walks, was.walks);
                    CHECK(unlike == 0 && apart == 0);
                    CHECK(now.sets > 0 && now.lists == was.lists);
                    rims += now.walks, alone += now.sets - std::min(now.sets, now.walks);
                }
            }
    ScreenSculpt::kEnough = enough;
    CHECK(rims > 0 && alone > 0); // (both: a set by itself, and one with a walk of the rim)
}

// The stroke before gave its grid to the one after (ScreenSculpt::beginOn()): laid, and that one done again, the mesh is the one without, to the bit.
TEST(screen_sculpt_a_stroke_done_again_is_the_same_whether_the_grid_was_handed_on) {
    const Ball ball;
    const float mid = kSize * 0.5f, rim = float(ball.rim);
    struct Way { glm::vec2 a, b; };
    const Way ways[3] = {{{rim - 14.0f, mid - 70.0f}, {rim - 10.0f, mid + 60.0f}}, {{rim - 90.0f, mid - 30.0f}, {rim + 12.0f, mid + 25.0f}}, {{rim - 20.0f, mid + 60.0f}, {rim - 60.0f, mid - 60.0f}}};
    const bool was = ScreenSculpt::handOn;
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) {
        ScreenSculpt::Dab d;
        d.radius = 40.0f, d.strength = 0.8f, d.brush = brush;
        const auto press = [&](const Way& w) {
            ScreenSculpt::Dab p = d;
            p.x = w.a.x, p.y = w.a.y;
            return ScreenSculpt::Press{4, p, {}, false, {}, {}, {}};
        };
        Mesh first;
        for (const bool on : {false, true}) {
            ScreenSculpt::handOn = on;
            std::vector<ScreenSculpt> pics(3);
            CHECK(pics[0].begin(ball.v, ball.cast(ball.mesh)));
            pics[0].ground(ball.mesh, press(ways[0]));
            for (size_t k = 0; k < 3; ++k) {
                if (k) pics[k].beginOn(pics[k - 1]), pics[k].roam();
                else pics[k].roam();
                ball.draw(pics[k], d, ways[k].a, ways[k].b);
                CHECK(pics[k].handedGrid() == (on && k > 0));
            }
            Mesh redone = ball.mesh;
            ScreenSculpt anew;
            Ball::lay(pics[0], redone);
            for (size_t k = 1; k < 3; ++k) {
                BVH tree;
                tree.build(redone);
                CHECK(pics[k].again(anew, redone, press(ways[k]), Ball::by(redone, tree)) == ScreenSculpt::Again::Done);
                Ball::lay(anew, redone);
            }
            if (!on) first = redone;
            else CHECK(std::memcmp(redone.positions.data(), first.positions.data(), first.positions.size() * sizeof first.positions[0]) == 0);
        }
    }
    ScreenSculpt::handOn = was;
}

// Pressed before the mesh's list of twins was there (28M: some seconds after opening), a mirrored stroke is done again with it at the lay: it lands where it was shown and
// where the same stroke with the list does, both sides each other's image to the bit, so the strokes after it find their pairs.
TEST(screen_sculpt_a_mirrored_stroke_begun_before_its_twins_is_done_again_with_them) {
    Ball ball(3);
    ball.mesh = makeQuadSphere(200, 2.0f);
    ball.mesh.recomputeAllNormals(), ball.mesh.clearDirty();
    const Mesh& mesh = ball.mesh;
    const SymCopy copy{glm::mat3(glm::vec3(-1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f))};
    const std::shared_ptr<const ScreenSculpt::Twins> twins = ScreenSculpt::twins(mesh, copy);
    BVH tree;
    tree.build(mesh);
    const std::vector<float> depth = ball.cast(mesh);
    const float mid = 0.5f * kSize, px = ball.v.proj[1][1] * 0.5f * kSize / 5.0f; // pixels per unit, about
    // What a mask on the pen's side alone holds: half there, softly.
    const ScreenSculpt::Weight held = [&](uint32_t v) { return mesh.positions[v].x > 0.0f ? std::clamp(0.5f + 4.0f * mesh.positions[v].y, 0.0f, 1.0f) : 1.0f; };
    std::vector<float> weights(mesh.vertexCount());
    for (uint32_t v = 0; v < weights.size(); ++v) weights[v] = held(v);
    float worst = 0.0f, today = 0.0f;
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay})
        for (const float radius : {25.0f, 90.0f})
            for (const bool across : {false, true})
                for (const bool mask : {false, true}) {
                    ScreenSculpt::Dab d;
                    d.radius = radius, d.strength = 0.6f, d.brush = brush;
                    const glm::vec2 a = across ? glm::vec2(mid - 50.0f, mid - 25.0f) : glm::vec2(mid + 95.0f, mid - 40.0f), b = across ? glm::vec2(mid + 45.0f, mid + 30.0f) : glm::vec2(mid + 80.0f, mid + 45.0f);
                    d.x = a.x, d.y = a.y;
                    const auto press = [&](bool list) {
                        ScreenSculpt::Press p{4, d, mask ? held : ScreenSculpt::Weight(), false, {}, {}, {}, {}, {}};
                        if (list) p.twins = twins;
                        return p;
                    };
                    const auto drawn = [&](ScreenSculpt& pic, bool list) {
                        CHECK(pic.begin(ball.v, depth) && pic.mirror(copy));
                        pic.ground(mesh, press(list));
                        ball.draw(pic, d, a, b);
                        CHECK(pic.needsTwins() == !list);
                    };
                    const auto landed = [&](ScreenSculpt& pic) {
                        ScreenSculpt::Scratch scratch;
                        scratch.twins = twins.get();
                        if (mask) scratch.weights = weights;
                        std::vector<uint32_t> points;
                        std::vector<glm::vec3> moves, at = mesh.positions;
                        pic.lay(mesh, scratch, points, moves);
                        CHECK(!points.empty());
                        for (size_t i = 0; i < points.size(); ++i) at[points[i]] += moves[i];
                        return at;
                    };
                    const auto apart = [&](const std::vector<glm::vec3>& p, const std::vector<glm::vec3>& q) {
                        float most = 0.0f;
                        for (size_t i = 0; i < p.size(); ++i) most = std::max(most, glm::distance(p[i], q[i]) * px);
                        return most;
                    };
                    ScreenSculpt good, late, anew;
                    drawn(good, true), drawn(late, false);
                    CHECK(late.again(anew, mesh, press(true), Ball::by(mesh, tree)) == ScreenSculpt::Again::Done);
                    CHECK(!anew.needsTwins() && anew.stand());
                    const std::vector<glm::vec3> with = landed(good), done = landed(anew), before = landed(late);
                    // (Where it was shown: the press's own dabs, walked point by point.)
                    std::vector<glm::vec3> shown = mesh.positions;
                    if (!mask) {
                        const std::vector<const ScreenSculpt*> all{&late};
                        const ScreenSculpt::Waiting w = ScreenSculpt::waiting(all);
                        for (size_t i = 0; i < shown.size(); ++i) {
                            glm::vec3 n = mesh.normals[i];
                            ScreenSculpt::waitedMove(w, shown[i], n);
                        }
                    }
                    size_t lost = 0, pairs = 0;
                    if (!mask) // (one side held: they part there, as with today's brush)
                        for (uint32_t i = 0; i < done.size(); ++i)
                            if (const uint32_t t = twins->of[i]; t != i) ++pairs, lost += !(done[t] == copy.point(done[i]));
                    const float height = apart(with, mesh.positions), beside = apart(with, done), off = mask ? 0.0f : apart(shown, done), was = mask ? apart(with, before) : apart(shown, before);
                    std::printf("  %s, %.0f px, %s%s: %.2f px high; shown | landed %s px, with the list | without %.6f px (not done again: %.4f); %zu of %zu pairs lost\n", brush == BrushType::Clay ? "Clay" : "Standard", double(radius),
                                across ? "across" : "beside", mask ? ", a mask on one side" : "", double(height), mask ? "(not looked at)" : std::to_string(off).c_str(), double(beside), double(was), lost, pairs);
                    CHECK(lost == 0);
                    CHECK(height > 1.0f);
                    CHECK(beside < 0.01f && off < 0.1f);
                    worst = std::max({worst, beside, off}), today = std::max(today, was);
                }
    std::printf("  at most %.4f px; not done again %.4f px\n", double(worst), double(today));
    CHECK(today > 0.2f); // (else none of these cases would show a stroke that isn't done again)
}

namespace {
// The mesh asked as in the app, until it lets go.
struct Leaves : PicturePick {
    using PicturePick::PicturePick;
    size_t after = ~size_t(0), had = 0;
    bool holds() const override { return had < after && PicturePick::holds(); }
    void laid(const ScreenSculpt::OnMesh& dab) override { ++had, PicturePick::laid(dab); }
};
} // namespace

// A stroke done again has no picture of the mesh drawn for it: its dabs are those of one that had, to the bit. Where a dab does need one (its points are too few for a
// plane, or the mesh says no more where the pen is) it is drawn then, and the dabs are the same still.
TEST(screen_sculpt_a_stroke_done_again_without_a_picture_is_the_one_with_it) {
    enum Way { Plain, Mirrored, NothingThere, TooFew, LetGo };
    Symmetry sym;
    sym.x = true;
    const SymCopy copy = symmetryCopies(sym)[1];
    PicturePickFrom from;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize));
    from.pick.camera.distance = 6.0f, from.pick.camera.fovY = 0.5f;
    struct AtOnce {
        ~AtOnce() { ScreenSculpt::kDrawAtOnce = false; }
    } atOnce;
    for (const int way : {Plain, Mirrored, NothingThere, TooFew, LetGo})
        for (const BrushType brush : {BrushType::Standard, BrushType::Clay, BrushType::Crease}) {
            Ball ball(way == TooFew ? 4 : 7);
            Mesh& m = ball.mesh;
            if (way == NothingThere) { // (all of it right of the mirror)
                for (glm::vec3& p : m.positions) p = p * 0.45f + glm::vec3(0.75f, 0.0f, 0.0f);
                m.recomputeAllNormals();
            }
            m.clearDirty();
            BVH tree;
            tree.build(m);
            const bool twice = way == Mirrored || way == NothingThere || way == TooFew;
            const auto twins = ScreenSculpt::twins(m, copy);
            const float mid = kSize * 0.5f;
            const auto dab = [&](int i) {
                ScreenSculpt::Dab d;
                d.radius = way == TooFew ? 6.0f + 1.5f * float(i) : 24.0f, d.strength = 0.6f, d.brush = brush;
                d.x = mid + (way == NothingThere ? 80.0f : 30.0f) + 3.0f * float(i), d.y = mid - 30.0f + 6.0f * float(i);
                return d;
            };
            ScreenSculpt::Press press{64, dab(0), {}, false, {}, {}, {}};
            if (way == Mirrored || way == NothingThere) press.twins = twins;
            ScreenSculpt pic, got[2];
            CHECK(pic.begin(ball.v, ball.cast(m)));
            pic.roam();
            if (twice) CHECK(pic.mirror(copy));
            pic.ground(m, press);
            for (int i = 0; i < 9; ++i) CHECK(pic.dab(dab(i)));
            for (const int k : {0, 1}) {
                ScreenSculpt::kDrawAtOnce = k == 1;
                const auto picker = std::make_shared<Leaves>(from, m, tree);
                if (way == LetGo) picker->after = 4;
                CHECK(pic.again(got[k], m, press, Ball::by(m, tree), picker) == ScreenSculpt::Again::Done);
            }
            CHECK(got[1].drew());
            CHECK(got[0].drew() == (way == TooFew || way == LetGo));
            CHECK(got[0].scarce() == got[1].scarce());
            CHECK((got[0].scarce() > 0) == (way == TooFew || way == LetGo)); // (without the mesh there are only the points that go along: one in 64)
            const auto a = got[0].onMesh(nullptr, nullptr), b = got[1].onMesh(nullptr, nullptr);
            CHECK(a.size() == 9 && b.size() == 9);
            float off = 0.0f;
            size_t other = 0;
            for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) {
                const PlaneKernel &p = a[i].kernel, &q = b[i].kernel;
                off = std::max({off, glm::distance(p.center, q.center) / q.r, std::abs(p.r / q.r - 1.0f), glm::distance(p.areaNormal, q.areaNormal), glm::distance(p.areaCenter, q.areaCenter) / q.r});
                other += !(p.center == q.center && p.r == q.r && p.areaNormal == q.areaNormal && p.areaCenter == q.areaCenter && p.strokeDir == q.strokeDir && a[i].alone == b[i].alone);
            }
            std::printf("  %s %s: %s, %zu of 9 dabs with too few points; %zu dabs not the same to the bit, %.2g at most\n", brushName(brush),
                        way == Plain ? "plain" : way == Mirrored ? "mirrored" : way == NothingThere ? "mirrored, nothing on the other side" : way == TooFew ? "too few points" : "the mesh lets go",
                        got[0].drew() ? "drawn for a dab" : "no picture", got[0].scarce(), other, double(off));
            CHECK(other == 0);
        }
}
