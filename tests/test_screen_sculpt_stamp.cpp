// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Stroke types on the picture (core/ScreenSculptStamp.cpp) against the same strokes on the mesh: Spray, Drag Stamp, Slide Stamp. On level ground, on
// folds that lean over each other and beside a rim, seen straight on and from the side, once and ten times in one place.
#include "TestHarness.h"

#include "core/Precision.h"
#include "core/BVH.h"
#include "core/Primitives.h"
#include "core/ScreenSculpt.h"
#include "core/Sculpt.h"
#include "core/Stroke.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace sf;

namespace {

constexpr int kSize = 512;
constexpr float kRadius = 0.2f;
constexpr float kRim = -2.0f;
constexpr float kRimShells = -3.0f; // the same brow, in a mesh of two shells: the brush on the mesh then asks by shell what covers a point, as it does for any big region

std::vector<float> depthOf(const Mesh& m, const ScreenSculpt::View& v) { // every triangle, by hand
    std::vector<float> depth(size_t(kSize) * kSize, 1.0f);
    const glm::mat4 vp = v.proj * v.view;
    for (const glm::uvec3& t : m.triangles) {
        glm::vec3 q[3];
        for (int k = 0; k < 3; ++k) {
            const glm::vec4 c = vp * glm::vec4(m.positions[t[k]], 1.0f);
            q[k] = glm::vec3((c.x / c.w * 0.5f + 0.5f) * kSize, (c.y / c.w * 0.5f + 0.5f) * kSize, c.z / c.w * 0.5f + 0.5f);
        }
        const float area = (q[1].x - q[0].x) * (q[2].y - q[0].y) - (q[1].y - q[0].y) * (q[2].x - q[0].x);
        if (std::abs(area) < 1e-9f) continue;
        const int x0 = std::max(0, int(std::floor(std::min({q[0].x, q[1].x, q[2].x})))), x1 = std::min(kSize - 1, int(std::max({q[0].x, q[1].x, q[2].x})));
        const int y0 = std::max(0, int(std::floor(std::min({q[0].y, q[1].y, q[2].y})))), y1 = std::min(kSize - 1, int(std::max({q[0].y, q[1].y, q[2].y})));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const float px = float(x) + 0.5f, py = float(y) + 0.5f;
                const float u = ((q[1].x - px) * (q[2].y - py) - (q[1].y - py) * (q[2].x - px)) / area, w = ((q[2].x - px) * (q[0].y - py) - (q[2].y - py) * (q[0].x - px)) / area;
                if (u < 0.0f || w < 0.0f || u + w > 1.0f) continue;
                float& d = depth[size_t(y) * kSize + size_t(x)];
                d = std::min(d, u * q[0].z + w * q[1].z + (1.0f - u - w) * q[2].z);
            }
    }
    return depth;
}

struct Scene {
    Mesh mesh;
    glm::vec3 n{0.0f}, up{0.0f}, side{0.0f}, eye{0.0f};
    ScreenSculpt::View v;
    float px = 1.0f; // pixels per unit at distance 1
    glm::vec2 seen(const glm::vec3& p) const {
        const glm::vec4 q = v.proj * v.view * glm::vec4(p, 1.0f);
        return (glm::vec2(q) / q.w * 0.5f + 0.5f) * float(kSize);
    }
};

Scene scene(float folds, float tilt) { // below 0: level ground; kRim: a brow over a throat
    Scene s;
    s.mesh = makePlane(600, 2.0f);
    s.n = s.mesh.normals[0], s.up = std::abs(s.n.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0), s.side = glm::normalize(glm::cross(s.up, s.n));
    if (folds == kRim || folds == kRimShells)
        for (glm::vec3& p : s.mesh.positions) {
            const float bend = std::tanh(glm::dot(p, s.up) * 10.0f);
            p += -s.up * (0.25f * bend) - s.n * (0.4f * kRadius * bend);
        }
    else if (folds >= 0.0f)
        for (glm::vec3& p : s.mesh.positions) {
            const float a = glm::dot(p, s.side), fold = std::sin(a * 28.0f + 0.6f * std::sin(glm::dot(p, s.up) * 5.0f));
            p += s.n * (0.05f * fold) + s.side * (folds * std::cos(a * 28.0f) * fold);
        }
    if (folds == kRimShells) { // (a speck far outside the view)
        const uint32_t first = uint32_t(s.mesh.positions.size());
        for (const glm::vec3& p : {glm::vec3(0.0f), s.up * 0.01f, s.side * 0.01f}) s.mesh.positions.push_back(s.side * 3.0f + p);
        s.mesh.clearQuads();
        s.mesh.triangles.push_back({first, first + 1, first + 2});
        s.mesh.rebuildTopology();
    }
    s.mesh.recomputeAllNormals();
    const float a = glm::radians(tilt);
    s.eye = (s.n * std::cos(a) + s.up * std::sin(a)) * 3.0f;
    s.v.view = glm::lookAt(s.eye, glm::vec3(0.0f), s.side);
    s.v.proj = glm::perspective(0.5f, 1.0f, 0.1f, 10.0f);
    s.v.width = s.v.height = kSize;
    s.px = s.v.proj[1][1] * 0.5f * kSize;
    return s;
}

struct Stamp { // where on the view (pixels, y up), how big and how strong
    glm::vec2 at{0.0f};
    float r = 1.0f, strength = 0.5f;
};

// The brush on the mesh, as App::dabAt and App::dragDotTo lay it: where the ray meets the surface, and beside an outline the nearest place in reach.
// smoother: the app's for where the pen touches (app/DabPick.h: the hit's distance, jumps up to half the brush's own radius, `full` pixels)
bool onMesh(const Scene& s, Mesh& m, BVH& tree, Sculptor& sc, const Stamp& d, glm::vec3* touched = nullptr, PickSmoother* smoother = nullptr, float full = 0.0f) {
    const glm::mat4 back = glm::inverse(s.v.view);
    glm::vec3 center(0.0f), dir(0.0f);
    const auto cast = [&](float x, float y, RayHit& h) {
        const glm::vec2 at = glm::vec2(x, y) / float(kSize) * 2.0f - 1.0f;
        const glm::vec3 ray = glm::normalize(glm::vec3(back * glm::vec4(at.x / s.v.proj[0][0], at.y / s.v.proj[1][1], -1.0f, 0.0f)));
        if (!tree.raycast(m, s.eye, ray, h)) return false;
        center = s.eye + ray * h.t, dir = ray;
        return true;
    };
    RayHit hit;
    if (!pickNearCursor(d.at.x, d.at.y, d.r, cast, hit)) return false;
    if (smoother) center = s.eye + dir * smoother->filter(glm::distance(center, s.eye), 0.5f * full / s.px * -(s.v.view * glm::vec4(center, 1.0f)).z);
    DabParams p;
    if (touched) *touched = center;
    p.center = center, p.viewDir = dir, p.radius = d.r / s.px * -(s.v.view * glm::vec4(center, 1.0f)).z, p.strength = d.strength;
    sc.dab(m, tree, BrushType::Standard, p, Symmetry{false, false, false});
    return true;
}

ScreenSculpt::Dab onPicture(const Stamp& d) {
    ScreenSculpt::Dab p;
    p.x = d.at.x, p.y = d.at.y, p.radius = d.r, p.strength = d.strength;
    return p;
}

enum class Kind { Spray, Drag, Slide, Pressed };

struct Result {
    float high = 0, wide = 0, apart = 0;
    float itself = 0; // Spray: the brush on the mesh against itself, its pen half a pixel over: as far apart as nobody can promise better
    size_t turned = 0, turnedToday = 0, touched = 0;
};

// asIs: today's brush as it is at the rim too. Else Spray at the rim is judged by it WITHOUT its covered test (as Clay there): on a mesh of one shell
// with few points in a dab that test takes a fold of the very surface for another piece and leaves it, so today's gets a speck far outside the view.
Result compare(Kind kind, float folds, float tilt, float strength, int strokes, bool asIs = false) {
    Scene s = scene(folds, tilt);
    const bool uncovered = kind == Kind::Spray && folds == kRim && !asIs;
    Mesh today = uncovered ? scene(kRimShells, tilt).mesh : s.mesh;
    static const glm::vec2 kAside[4] = {{-0.5f, 0.0f}, {0.5f, 0.0f}, {0.0f, -0.5f}, {0.0f, 0.5f}};
    Mesh over[4] = {today, today, today, today};
    const Mesh was = s.mesh;
    BVH ourTree, todayTree, overTree[4];
    ourTree.build(s.mesh), todayTree.build(today);
    for (int q = 0; q < 4; ++q) overTree[q].build(over[q]);
    Sculptor our, by, beside[4];
    std::string far;
    ScreenSculpt::Scratch scratch;
    const float r = kRadius * s.px / 3.0f;
    const auto pen = [&](float t) { return s.seen(s.side * t + s.up * 0.02f); };
    std::string log;
    for (int k = 0; k < strokes; ++k) {
        ScreenSculpt pic;
        CHECK(pic.begin(s.v, depthOf(s.mesh, s.v)));
        CHECK(by.beginStroke(today, "Sculpt"));
        if (kind == Kind::Spray || kind == Kind::Pressed) {
            Spray one(uint32_t(k + 1)), other(uint32_t(k + 1)); // (the same chance for both)
            for (int q = 0; q < 4; ++q) CHECK(beside[q].beginStroke(over[q], "Sculpt"));
            PickSmoother steady, steadyBeside[4];
            for (float t = -0.3f; t <= 0.3f; t += kRadius * 0.15f) {
                ScreenSculpt::Dab whole = onPicture({pen(t), r, strength});
                whole.full = r; // (the brush's Size, as the app tells it)
                // (Pressed: a stroke along the path whose size follows the pen's pressure, from half the brush's to all of it and back)
                const float pressed = 0.75f + 0.25f * std::sin(t * 45.0f);
                const SprayDab byPen{glm::vec2(0.0f), pressed, 1.0f};
                pic.dab(ScreenSculpt::sprayed(whole, kind == Kind::Spray ? one.next(r, 1.0f) : byPen, 1.0f));
                const SprayDab d = kind == Kind::Spray ? other.next(r, 1.0f) : byPen;
                const Stamp at{pen(t) + glm::vec2(d.offset.x, -d.offset.y), r * d.scale, strength * d.strength};
                glm::vec3 touched(1e9f);
                onMesh(s, today, todayTree, by, at, &touched, &steady, r);
                for (int q = 0; q < 4; ++q) onMesh(s, over[q], overTree[q], beside[q], {at.at + kAside[q], at.r, at.strength}, nullptr, &steadyBeside[q], r);
                const ScreenSculpt::OnMesh laid = pic.onMesh(nullptr, nullptr).back();
                if (const float gap = glm::distance(laid.kernel.center, touched) / laid.kernel.r; gap > 0.1f)
                {
                    // along the eye's line and across it; where the picture's place came from; how far each lies from the pen on the screen
                    const glm::vec3 to = laid.kernel.center - touched, ray = glm::normalize(touched - s.eye);
                    const float along = glm::dot(to, ray);
                    char line[160];
                    std::snprintf(line, sizeof line, " %zu: %.3f (along %.3f, across %.3f; from %d; off the pen %.1f px, today's %.1f px of %.1f)", size_t(pic.dabs()), double(gap),
                                  double(along / laid.kernel.r), double(glm::length(to - ray * along) / laid.kernel.r), int(laid.from),
                                  double(glm::distance(s.seen(laid.kernel.center), at.at)), double(glm::distance(s.seen(touched), at.at)), double(at.r));
                    far += line;
                }
            }
            for (int q = 0; q < 4; ++q) beside[q].endStroke();
        } else {
            for (int i = 1; i <= 8; ++i) { // the pen moves, the stamp with it
                const Stamp at = kind == Kind::Drag ? Stamp{pen(0.0f), 1.4f * r * float(i) / 8.0f, strength} : Stamp{pen(-0.2f + 0.04f * float(i)), r, strength};
                pic.hold(onPicture(at));
                pic.takeChanged();
                by.restoreStroke(today, todayTree);
                CHECK(onMesh(s, today, todayTree, by, at));
            }
            CHECK(pic.place());
            CHECK(pic.dabs() == 1);
        }
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pic.lay(s.mesh, scratch, points, moves);
        CHECK(pic.beyond() == 0);
        CHECK(our.beginStroke(s.mesh, "Sculpt"));
        our.moveVertices(s.mesh, ourTree, points, moves);
        our.endStroke();
        by.endStroke();
        log = pic.layLog();
    }
    Result out;
    float top = 0.0f, topToday = 0.0f, area = 0.0f, areaToday = 0.0f;
    const auto way = [&](const Mesh& m, size_t i) { return glm::dot(m.positions[i] - was.positions[i], s.n); };
    for (size_t i = 0; i < was.positions.size(); ++i) top = std::max(top, way(s.mesh, i)), topToday = std::max(topToday, way(today, i));
    CHECK(topToday > 0.0f);
    for (size_t i = 0; i < was.positions.size(); ++i) {
        area += way(s.mesh, i) > 0.5f * topToday, areaToday += way(today, i) > 0.5f * topToday;
        out.apart = std::max(out.apart, glm::distance(s.mesh.positions[i], today.positions[i]) / topToday);
        if (kind == Kind::Spray || kind == Kind::Pressed)
            for (const Mesh& aside : over) out.itself = std::max(out.itself, glm::distance(aside.positions[i], today.positions[i]) / topToday);
    }
    out.high = top / topToday, out.wide = area / std::max(areaToday, 1.0f);
    for (const glm::uvec3& t : was.triangles) {
        const auto normal = [&](const Mesh& m) { return glm::cross(m.positions[t.y] - m.positions[t.x], m.positions[t.z] - m.positions[t.x]); };
        const glm::vec3 before = normal(was);
        out.turned += glm::dot(before, normal(s.mesh)) < 0.0f, out.turnedToday += glm::dot(before, normal(today)) < 0.0f;
        out.touched += today.positions[t.x] != was.positions[t.x] || today.positions[t.y] != was.positions[t.y] || today.positions[t.z] != was.positions[t.z];
    }
    static const char* const kKinds[] = {"spray", "drag stamp", "slide stamp", "pressed"};
    std::printf("  %-11s %-7s %2.0f deg %3.0f %2d strokes: height %.3f, area %.3f, apart %.3f (%.3f) | turned %zu (%zu) of %zu | %.3f radii | %s\n", kKinds[int(kind)],
                asIs ? "rim, as is" : folds == kRim ? "rim" : folds < 0 ? "level" : "leaning", double(tilt), double(strength * 100.0f), strokes, double(out.high), double(out.wide), double(out.apart), double(out.itself),
                out.turned, out.turnedToday, out.touched, double(topToday / kRadius), log.c_str());
    if (!far.empty()) std::printf("      dabs elsewhere (radii):%s\n", far.c_str());
    // (a green run keeps no test output: Spray's figures and floor go on the run's summary page too)
    if (const char* page = std::getenv("GITHUB_STEP_SUMMARY"); page && *page && kind == Kind::Spray && !asIs)
        if (std::FILE* f = std::fopen(page, "a")) {
            std::fprintf(f, "- spray %s %.0f deg %.0f %% x%d: apart %.3f, today's own %.3f, height %.3f, area %.3f\n", folds == kRim ? "rim" : folds < 0 ? "level" : "leaning",
                         double(tilt), double(strength * 100.0f), strokes, double(out.apart), double(out.itself), double(out.high), double(out.wide));
            std::fclose(f);
        }
    std::fflush(stdout);
    return out;
}

// Spray is refused on the picture while this is false: its cells are played and printed, and checked as soon as it is let in.
constexpr bool kSprayLetIn = true;
// Where today's brush differs from itself (half a pixel aside) by more than the bar, the bar is 1.1 times that.
float bar(const Result& r) { return std::max(0.08f, 1.1f * r.itself); }

void oneStroke(Kind kind) {
    for (const float folds : {-1.0f, 0.05f, kRim})
        for (const float tilt : {0.0f, 45.0f})
            for (const float strength : {0.25f, 0.5f, 1.0f}) {
                const Result r = compare(kind, folds, tilt, strength, 1);
                if (kind == Kind::Spray && folds == kRim) compare(kind, folds, tilt, strength, 1, true); // (printed only)
                if (kind == Kind::Spray && !kSprayLetIn) continue;
                CHECK(std::abs(r.high - 1.0f) < 0.08f);
                CHECK(std::abs(r.wide - 1.0f) < 0.08f);
                CHECK(r.apart < bar(r));
                CHECK(r.turned <= r.turnedToday + r.touched / 10000);
            }
}

void tenStrokes(Kind kind) {
    for (const float folds : {-1.0f, 0.05f}) {
        const Result r = compare(kind, folds, 45.0f, 0.5f, 10);
        if (kind == Kind::Spray && !kSprayLetIn) continue;
        CHECK(std::abs(r.high - 1.0f) < 0.08f);
        CHECK(std::abs(r.wide - 1.0f) < 0.08f);
        CHECK(r.apart < 0.12f);
        CHECK(r.turned <= r.turnedToday + r.touched / 10000);
    }
}

} // namespace

TEST(screen_sculpt_spray_is_the_spray_on_the_mesh) { oneStroke(Kind::Spray); }
TEST(screen_sculpt_drag_stamp_is_the_stamp_on_the_mesh) { oneStroke(Kind::Drag); }
TEST(screen_sculpt_slide_stamp_is_the_stamp_on_the_mesh) { oneStroke(Kind::Slide); }
TEST(screen_sculpt_a_size_that_follows_the_pressure_lays_where_it_showed) {
    for (const float folds : {-1.0f, 0.05f})
        for (const float tilt : {0.0f, 45.0f}) {
            const Result r = compare(Kind::Pressed, folds, tilt, 0.5f, 1);
            CHECK(r.apart < bar(r));
        }
}
TEST(screen_sculpt_ten_sprays_in_one_place) { tenStrokes(Kind::Spray); }
TEST(screen_sculpt_ten_stamps_in_one_place) { tenStrokes(Kind::Drag), tenStrokes(Kind::Slide); }

struct Once : ScreenSculpt::Rule { // a brush that moves each point one time only
    Once() { remembers = true; }
    glm::vec3 offset(const ScreenSculpt::OnMesh& d, const ScreenSculpt::Point& p) const override {
        const float by = 0.1f * (1.0f - p.note);
        p.note = 1.0f;
        return d.kernel.areaNormal * (d.kernel.r * by);
    }
};

// A stamp that went about and grew and shrank leaves nothing behind: the picture and the mesh get what its last place alone gives, to the bit. On a new
// picture and on the one another stroke has left; what is sent to the view covers all it touched.
TEST(screen_sculpt_a_stamp_taken_back_leaves_nothing) {
    const Scene s = scene(0.05f, 45.0f);
    const float r = kRadius * s.px / 3.0f;
    const Stamp end{s.seen(s.side * 0.05f), 0.8f * r, 0.7f};
    const auto once = std::make_shared<const Once>();
    for (const int kind : {0, 1, 2}) // Standard, Clay, and one that remembers
        for (const bool standing : {false, true}) {
            ScreenSculpt first, a, b;
            CHECK(first.begin(s.v, depthOf(s.mesh, s.v)));
            const auto dab = [&](ScreenSculpt& pic, const Stamp& at) {
                ScreenSculpt::Dab d = onPicture(at);
                d.brush = kind == 1 ? BrushType::Clay : BrushType::Standard;
                if (kind == 2) d.rule = once;
                return pic.dab(d);
            };
            const auto hold = [&](ScreenSculpt& pic, const Stamp& at) {
                ScreenSculpt::Dab d = onPicture(at);
                d.brush = kind == 1 ? BrushType::Clay : BrushType::Standard;
                if (kind == 2) d.rule = once;
                pic.hold(d);
            };
            if (standing) {
                CHECK(dab(first, {s.seen(s.side * -0.05f), r, 0.5f}));
                a.beginOn(first), b.beginOn(first);
            } else {
                CHECK(a.begin(s.v, depthOf(s.mesh, s.v)) && b.begin(s.v, depthOf(s.mesh, s.v)));
            }
            std::vector<float> view(a.moved().begin(), a.moved().end()); // what the graphics card has: only the pixels it is told of
            const auto show = [&] {
                const ScreenSculpt::Rect c = a.takeChanged();
                for (int y = c.y0; y < c.y1; ++y)
                    for (int x = c.x0; x < c.x1; ++x) view[size_t(y) * kSize + size_t(x)] = a.moved()[size_t(y) * kSize + size_t(x)];
            };
            show();
            for (int i = 0; i < 12; ++i) {
                a.lift();
                CHECK(a.dabs() == 0);
                if (i % 5 != 4) hold(a, {s.seen(s.side * (0.3f * std::sin(float(i))) + s.up * (0.2f * std::cos(float(i)))), r * (0.3f + 0.2f * float(i % 7)), 1.0f});
                if (i % 3 == 0) show();
            }
            a.lift();
            hold(a, end);
            CHECK(a.place() && !a.place() && dab(b, end));
            show();
            CHECK(std::equal(a.moved().begin(), a.moved().end(), b.moved().begin(), b.moved().end()));
            CHECK(std::equal(view.begin(), view.end(), b.moved().begin(), b.moved().end()));
            if (kind == 1) CHECK(std::equal(a.kept().begin(), a.kept().end(), b.kept().begin(), b.kept().end()));
            std::vector<uint32_t> points[2];
            std::vector<glm::vec3> moves[2];
            ScreenSculpt::Scratch scratch;
            a.lay(s.mesh, scratch, points[0], moves[0]);
            b.lay(s.mesh, scratch, points[1], moves[1]);
            CHECK(!points[0].empty() && points[0] == points[1] && moves[0] == moves[1]);
            CHECK(dab(b, end)); // (and the comparison sees it when something is left: the same stamp once more on top)
            b.lay(s.mesh, scratch, points[1], moves[1]);
            if (kind != 2) CHECK(!(points[0] == points[1] && moves[0] == moves[1]));
        }
}

TEST(screen_sculpt_a_stamp_on_the_card_is_shown_and_laid_once) {
    Scene s = scene(false, 0.0f);
    ScreenSculpt pic;
    CHECK(pic.begin(s.v, depthOf(s.mesh, s.v)));
    pic.roam();
    const float r = kRadius * s.px / 3.0f;
    for (const float t : {-0.2f, 0.0f, 0.2f}) {
        pic.hold(onPicture({s.seen(s.side * t), r, 0.7f}));
        pic.takeChanged();
        const ScreenSculpt::News n = pic.takeNews();
        CHECK(n.showing.size() == 1 && n.dabs.empty() && pic.dabs() == 0);
    }
    CHECK(pic.place());
    const ScreenSculpt::News n = pic.takeNews();
    CHECK(n.showing.empty() && n.dabs.size() == 1 && pic.dabs() == 1);
}
