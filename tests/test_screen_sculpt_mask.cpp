// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Strokes on the picture (core/ScreenSculpt.h) over a mask, over hidden faces and into a layer, against the same strokes with the brush on the
// mesh: what is masked or hidden keeps its place to the bit, what is half masked goes as far as it does today, undo gives everything back.
#include "TestHarness.h"

#include "app/PicturePick.h"
#include "core/BVH.h"
#include "core/Precision.h"
#include "core/Primitives.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptWeights.h"
#include "core/Sculpt.h"
#include "core/Stroke.h"
#include "core/Undo.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace sf;

namespace {

constexpr int kSize = 512;
constexpr float kRadius = 0.2f;
constexpr float kStep = kRadius * 0.15f; // from dab to dab

std::vector<float> depthOf(const Mesh& m, const ScreenSculpt::View& v) { // every triangle that shows, by hand
    std::vector<float> depth(size_t(kSize) * kSize, 1.0f);
    const glm::mat4 vp = v.proj * v.view;
    for (uint32_t tri = 0; tri < m.triangleCount(); ++tri) {
        if (m.triangleHidden(tri)) continue;
        const glm::uvec3& t = m.triangles[tri];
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

enum class Ground { Level, Folds, Rim };
// A mask that ends in a step, one that fades over a radius, one of a half everywhere; faces hidden beside the stroke, or where it goes; nothing.
// (Image...: with a mirror, the far half of the image's way alone; the pen's own side is free.)
enum class Over { Hard, Soft, Half, Hidden, HiddenAhead, Free, Beside, BesideSoft, ImageHard, ImageSoft, ImageHidden };

struct Case {
    Ground ground = Ground::Level;
    Over over = Over::Hard;
    float tilt = 0.0f; // degrees between the view and the ground
    float strength = 0.5f;
    bool invert = false;
    BrushType brush = BrushType::Standard;
    int strokes = 1;
    size_t each = 1; // our planes from one point of so many, as on a heavy model
    // Today's brush without its covered test on the model's own triangles: once the stroke has turned some over beside hidden faces, that test takes the
    // points behind them for covered and leaves them out of the dab. On a model of more than one shell only ANOTHER shell covers, so today's gets a
    // small triangle far from the stroke.
    bool secondShell = false;
    bool shown = false; // printed only
    float phase = 0.0f;    // today's dabs, that much of a step further along the way
    float aside = 0.02f;   // the pen's way, along Scene::up
    bool mirror = false;   // the stroke has an image, on the other side of Scene::up's plane
    bool late = false;     // ... and its twins are there at the lay only, as for a press before the app has made them: planes anew, with normals carried along
};

struct Scene {
    Mesh mesh;
    glm::vec3 n, up, side;
    ScreenSculpt::View view;
    glm::vec3 eye;
    float px = 1.0f; // pixels per unit at distance 1
};

Scene sceneOf(Ground ground, float tilt) {
    Scene s;
    s.mesh = makePlane(400, 2.0f);
    s.n = s.mesh.normals[0];
    s.up = std::abs(s.n.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0), s.side = glm::normalize(glm::cross(s.up, s.n));
    for (glm::vec3& p : s.mesh.positions) {
        const float a = glm::dot(p, s.side), b = glm::dot(p, s.up), bend = std::tanh(b * 10.0f), fold = std::sin(a * 28.0f + 0.6f * std::sin(b * 5.0f));
        if (ground == Ground::Rim) p += -s.up * (0.25f * bend) - s.n * (0.4f * kRadius * bend);
        if (ground == Ground::Folds) p += s.n * (0.05f * fold) + s.side * (0.05f * std::cos(a * 28.0f) * fold);
    }
    s.mesh.recomputeAllNormals();
    const float a = glm::radians(tilt);
    s.eye = (s.n * std::cos(a) + s.up * std::sin(a)) * 3.0f;
    s.view.view = glm::lookAt(s.eye, glm::vec3(0.0f), s.side);
    s.view.proj = glm::perspective(0.5f, 1.0f, 0.1f, 10.0f);
    s.view.width = s.view.height = kSize;
    s.px = s.view.proj[1][1] * 0.5f * kSize;
    return s;
}

// A mask: the far half of the stroke's way, from its middle on.
void cover(Scene& s, Over over) {
    Mesh& m = s.mesh;
    if (over == Over::Free) return;
    if (over == Over::ImageHidden) {
        m.hidden.assign(m.triangleCount(), 0);
        for (uint32_t t = 0; t < m.triangleCount(); ++t) {
            const glm::vec3& p = m.positions[m.triangles[t].x];
            m.hidden[t] = glm::dot(p, s.up) < 0.0f && glm::dot(p, s.side) > 0.0f;
        }
        return;
    }
    if (over == Over::Hidden || over == Over::HiddenAhead) {
        // (beside it: from 0.3 radii off the pen's way on)
        m.hidden.assign(m.triangleCount(), 0);
        for (uint32_t t = 0; t < m.triangleCount(); ++t) {
            const glm::vec3& p = m.positions[m.triangles[t].x];
            m.hidden[t] = over == Over::Hidden ? glm::dot(p, s.up) > 0.02f + 0.3f * kRadius : glm::dot(p, s.side) > 0.0f;
        }
        return;
    }
    std::vector<float>& mask = m.ensureMask();
    if (over == Over::ImageHard || over == Over::ImageSoft) {
        for (uint32_t v = 0; v < m.vertexCount(); ++v) {
            const float a = glm::dot(m.positions[v], s.side), t = std::clamp(a / kRadius + 0.5f, 0.0f, 1.0f);
            mask[v] = glm::dot(m.positions[v], s.up) >= 0.0f ? 0.0f : over == Over::ImageHard ? (a > 0.0f ? 1.0f : 0.0f) : t * t * (3.0f - 2.0f * t);
        }
        return;
    }
    if (over == Over::Beside || over == Over::BesideSoft) { // (along the pen's way, where Hidden begins)
        for (uint32_t v = 0; v < m.vertexCount(); ++v) {
            const float a = glm::dot(m.positions[v], s.up) - (0.02f + 0.3f * kRadius), t = std::clamp(a / kRadius + 0.5f, 0.0f, 1.0f);
            mask[v] = over == Over::Beside ? (a > 0.0f ? 1.0f : 0.0f) : t * t * (3.0f - 2.0f * t);
        }
        return;
    }
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const float a = glm::dot(m.positions[v], s.side), t = std::clamp(a / kRadius + 0.5f, 0.0f, 1.0f);
        mask[v] = over == Over::Half ? 0.5f : over == Over::Hard ? (a > 0.0f ? 1.0f : 0.0f) : t * t * (3.0f - 2.0f * t);
    }
}

Symmetry mirrorOf(const Scene& s) { return {std::abs(s.up.x) > 0.9f, std::abs(s.up.y) > 0.9f, std::abs(s.up.z) > 0.9f}; }

glm::vec2 penAt(const Scene& s, float t, float aside = 0.02f) {
    const glm::vec4 q = s.view.proj * s.view.view * glm::vec4(s.side * t + s.up * aside, 1.0f);
    return (glm::vec2(q) / q.w * 0.5f + 0.5f) * float(kSize);
}

// The app's camera with this view, its canvas the picture.
PicturePickFrom pickFrom(const Scene& s) {
    PicturePickFrom f;
    f.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize));
    f.pick.radiusPx = kRadius * s.px / 3.0f;
    Camera& c = f.pick.camera;
    const glm::mat4 back = glm::inverse(s.view.view);
    c.setOrientation(glm::normalize(glm::quat_cast(glm::mat3(back))));
    c.distance = 3.0f, c.fovY = 0.5f, c.target = glm::vec3(back[3]) - glm::normalize(glm::vec3(back[2])) * c.distance;
    for (const glm::vec4& p : {glm::vec4(0.3f, 0.1f, 0.0f, 1.0f), glm::vec4(-0.2f, 0.4f, 0.1f, 1.0f)}) {
        const glm::vec4 a = s.view.proj * s.view.view * p, b = c.projection() * c.view() * p;
        CHECK(glm::distance(glm::vec2(a) / a.w, glm::vec2(b) / b.w) < 1e-4f);
    }
    return f;
}

// The stroke on the picture of `m`, laid on it through the stroke's own undo record.
UndoRecord onPicture(const Scene& s, Mesh& m, BVH& tree, Sculptor& sc, const Case& c, int layer = -1, std::vector<glm::vec3>* pens = nullptr) {
    ScreenSculpt pic;
    ScreenSculpt::Scratch scratch;
    CHECK(pic.begin(s.view, depthOf(m, s.view)));
    std::shared_ptr<const ScreenSculpt::Twins> twins;
    if (c.mirror) {
        const SymCopy copy = symmetryCopies(mirrorOf(s)).at(1);
        CHECK(pic.mirror(copy));
        m.clearDirty(); // (as the renderer leaves it: a list of twins holds for no mesh whose triangles are still marked)
        twins = ScreenSculpt::twins(m, copy);
        CHECK(twins->fits(m, copy));
    }
    scratch.twins = twins.get();
    const ScreenSculpt::Weight weight = [&m](uint32_t v) { return PictureWeights::of(m, v); }; // (as App::screenFirstGround)
    pic.pickWith(std::make_shared<PicturePick>(pickFrom(s), m, tree, weight));
    pic.ground(m, c.each, nullptr, weight, false, {}, nullptr, c.late ? nullptr : twins.get());
    for (float t = -0.3f; t <= 0.3f; t += kStep) { // (whole dabs, where the brush on the mesh has its own)
        const glm::vec2 at = penAt(s, t, c.aside);
        ScreenSculpt::Dab d;
        d.x = at.x, d.y = at.y, d.radius = kRadius * s.px / 3.0f, d.strength = c.strength, d.invert = c.invert, d.brush = c.brush;
        pic.dab(d);
    }
    if (c.mirror) CHECK(pic.stand() == !c.late);
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves;
    if (pens)
        for (const ScreenSculpt::OnMesh& d : pic.onMesh(nullptr, nullptr)) pens->push_back(d.kernel.center);
    PictureWeights weights;
    weights.begin(m);
    scratch.weights = weights.list();
    pic.lay(m, scratch, points, moves);
    pic.pickWith(nullptr); // (the mesh is about to move)
    CHECK(pic.beyond() == 0);
    CHECK(!points.empty());
    CHECK(sc.beginStroke(m, "Sculpt", layer));
    sc.moveVertices(m, tree, points, moves);
    return sc.endStroke();
}

// As the app has it (DabPick.h): beside what shows the nearest place within the brush, the distance filtered.
void onMesh(const Scene& s, Mesh& m, BVH& tree, Sculptor& sc, const Case& c, std::vector<glm::vec3>* pens = nullptr) {
    CHECK(sc.beginStroke(m, "Sculpt"));
    DabPickFrom from = pickFrom(s).pick;
    PickSmoother smoother;
    for (float t = -0.3f; t <= 0.3f; t += kStep) {
        const glm::vec2 at = penAt(s, t + c.phase * kStep, c.aside);
        from.x = at.x, from.y = float(kSize) - at.y;
        DabParams p;
        if (!pickDabAgain(from, [&](const glm::vec3& o, const glm::vec3& way, bool front, RayHit& hit) { return tree.raycast(m, o, way, hit, front); }, &smoother, p)) continue;
        if (pens) pens->push_back(p.center);
        p.strength = c.strength, p.invert = c.invert;
        sc.dab(m, tree, c.brush, p, c.mirror ? mirrorOf(s) : Symmetry{false, false, false});
    }
    sc.endStroke();
}

// The scene, and with a second shell far from the stroke: today's brush without its covered test (Case::secondShell).
Mesh startOf(const Case& c, bool secondShell) {
    Scene s = sceneOf(c.ground, c.tilt);
    if (secondShell) {
        const uint32_t n = uint32_t(s.mesh.vertexCount());
        for (const glm::vec3& at : {glm::vec3(0.0f), s.side * 0.01f, s.up * 0.01f}) s.mesh.positions.push_back(at - s.n * 1.0f - s.up * 0.9f);
        s.mesh.triangles.push_back({n, n + 1, n + 2});
        s.mesh.rebuildTopology(); // (its points' neighbours: every dab's normals come from them)
        s.mesh.recomputeAllNormals();
    }
    cover(s, c.over);
    return s.mesh;
}

// Many strokes over the same place tear the ground, and there the same dabs a little further along the way end elsewhere by themselves. So they are judged by
// today's brush against itself with its dabs .2, .4, .6 and .8 of a step further (as the rows of the brushes are). Its own dabs, not moved, count among those:
// where ours turns exactly as many triangles as today's it isn't worse because the four turned a few less.
// Beside hidden faces, and for Clay at the rim with no mask or one along it, the bar is today's brush WITHOUT its covered test. That test
// (dropCoveredFront) is meant for another shell, but on a mesh of one shell it goes by the connected pieces inside the brush's sphere, and where the rim folds a
// part of the very same surface can be such a piece: it is dropped. The picture knows the shells and keeps it. Without the test the two are alike to .0001 r at
// each of ten strokes (Clay raised, mask along); with it the 99 % point is .755 r apart. What today's gives as it is stays printed.
void compareTen(const Case& c, bool judged = true) {
    const Scene s = sceneOf(c.ground, c.tilt);
    const Mesh was = startOf(c, false);
    const bool hidden = c.over == Over::Hidden;
    const bool without = hidden || (c.brush == BrushType::Clay && c.ground == Ground::Rim && (c.over == Over::Free || c.over == Over::Beside || c.over == Over::BesideSoft));
    std::vector<glm::vec3> pens, pensToday;
    const auto today = [&](bool secondShell, float phase) {
        Case t = c;
        t.phase = phase;
        Mesh m = startOf(c, secondShell);
        BVH tree;
        tree.build(m);
        Sculptor by;
        for (int k = 0; k < c.strokes; ++k) onMesh(s, m, tree, by, t, k == 0 && phase == 0.0f ? &pensToday : nullptr);
        return m;
    };
    Mesh ours = was;
    {
        BVH tree;
        tree.build(ours);
        Sculptor our;
        for (int k = 0; k < c.strokes; ++k) onPicture(s, ours, tree, our, c, -1, k == 0 ? &pens : nullptr);
    }
    struct Figures {
        float height = 0.0f, area = 0.0f, far = 0.0f, most = 0.0f; // far: the 99 % point of those either moved; most: the farthest; both in radii
        size_t turned = 0, turnedToday = 0, touched = 0;
    };
    const auto against = [&](const Mesh& a, const Mesh& t) {
        Figures f;
        float out = 0.0f, in = 0.0f, top = 0.0f, area = 0.0f, areaToday = 0.0f;
        for (uint32_t i = 0; i < was.vertexCount(); ++i) {
            const float d = glm::dot(t.positions[i] - was.positions[i], s.n);
            out = std::max(out, d), in = std::max(in, -d);
        }
        const float sign = in > out ? -1.0f : 1.0f, topToday = std::max(in, out);
        std::vector<float> apart;
        for (uint32_t i = 0; i < was.vertexCount(); ++i) {
            const float x = sign * glm::dot(a.positions[i] - was.positions[i], s.n), y = sign * glm::dot(t.positions[i] - was.positions[i], s.n);
            top = std::max(top, x), area += x > 0.5f * topToday, areaToday += y > 0.5f * topToday;
            if (a.positions[i] != was.positions[i] || t.positions[i] != was.positions[i]) apart.push_back(glm::distance(a.positions[i], t.positions[i]) / kRadius);
        }
        CHECK(topToday > 0.02f * kRadius && !apart.empty());
        std::sort(apart.begin(), apart.end());
        f.height = top / topToday, f.area = area / std::max(areaToday, 1.0f), f.far = apart[size_t(0.99 * double(apart.size() - 1))], f.most = apart.back();
        for (const glm::uvec3& t3 : was.triangles) {
            const auto normal = [&](const Mesh& m) { return glm::cross(m.positions[t3.y] - m.positions[t3.x], m.positions[t3.z] - m.positions[t3.x]); };
            for (int k = 0; k < 3; ++k)
                if (t.positions[t3[k]] != was.positions[t3[k]]) { ++f.touched; break; }
            f.turned += glm::dot(normal(was), normal(a)) < 0.0f, f.turnedToday += glm::dot(normal(was), normal(t)) < 0.0f;
        }
        return f;
    };
    static const char* const kGround[] = {"level", "folds", "rim"};
    static const char* const kOver[] = {"hard mask", "soft mask", "half mask", "hidden", "ahead", "free", "mask along", "soft along", "image hard", "image soft", "image hid"};
    const auto print = [&](const char* what, const Figures& f) {
        std::printf("  x%-2d %-8s %-5s %-10s %2.0f deg %s, %-46s height %.3f, area %.3f, 99 %% point %.4f, farthest %.3f | turned %zu (%zu) of %zu\n", c.strokes, brushName(c.brush), kGround[int(c.ground)], kOver[int(c.over)], double(c.tilt),
                    c.invert ? "carved" : "raised", what, double(f.height), double(f.area), double(f.far), double(f.most), f.turned, f.turnedToday, f.touched);
        std::fflush(stdout);
    };
    // Where the points lie that are over .05 r apart: along the way, across it, off the ground as it was.
    const auto where = [&](const Mesh& a, const Mesh& t) {
        glm::vec3 lo(1e9f), hi(-1e9f);
        size_t many = 0;
        for (uint32_t i = 0; i < was.vertexCount(); ++i)
            if (glm::distance(a.positions[i], t.positions[i]) > 0.05f * kRadius) {
                const glm::vec3 p = was.positions[i] / kRadius, at(glm::dot(p, s.side), glm::dot(p, s.up), glm::dot(p, s.n));
                lo = glm::min(lo, at), hi = glm::max(hi, at), ++many;
            }
        if (many) std::printf("      %zu points over .05 r: along %.2f..%.2f, across %.2f..%.2f, deep %.2f..%.2f r\n", many, double(lo.x), double(hi.x), double(lo.y), double(hi.y), double(lo.z), double(hi.z));
    };
    if (without) { // (printed only)
        const Mesh asItIs = today(false, 0.0f);
        print("ours, today as it is:", against(ours, asItIs));
        where(ours, asItIs);
    }
    pensToday.clear();
    const Mesh bar = today(without, 0.0f);
    const Figures f = against(ours, bar);
    print(without ? "ours, without its covered test:" : "ours:", f);
    where(ours, bar);
    float far = 0.02f, height = 0.0f, area = 0.0f;
    size_t turned = f.turnedToday;
    for (const float phase : {0.2f, 0.4f, 0.6f, 0.8f}) {
        const Figures g = against(today(without, phase), bar);
        char what[48];
        std::snprintf(what, sizeof what, "today itself, its dabs %.1f of a step further:", double(phase));
        print(what, g);
        turned = std::max(turned, g.turned);
        far = std::max(far, g.far), height = std::max(height, std::abs(g.height - 1.0f)), area = std::max(area, std::abs(g.area - 1.0f));
    }
    size_t held = 0, heldMoved = 0;
    for (uint32_t i = 0; i < was.vertexCount(); ++i)
        if (vertexInfluence(was, i) <= 0.0f) ++held, heldMoved += ours.positions[i] != was.positions[i];
    float penOff = 0.0f;
    for (size_t k = 0; k < std::min(pens.size(), pensToday.size()); ++k) penOff = std::max(penOff, glm::distance(pens[k], pensToday[k]) / kRadius);
    std::printf("      held %zu, of them moved %zu; the first stroke's pen %.4f, %zu dabs (%zu)\n", held, heldMoved, double(penOff), pens.size(), pensToday.size());
    std::fflush(stdout);
    if (!judged) return;
    CHECK((c.over == Over::Free) == (held == 0));
    CHECK(heldMoved == 0);
    CHECK(pens.size() == pensToday.size());
    CHECK(std::abs(f.height - 1.0f) < std::max(0.08f, 1.25f * height));
    CHECK(std::abs(f.area - 1.0f) < std::max(0.08f, 1.25f * area));
    CHECK(f.far <= far);
    CHECK(f.turned <= turned + f.touched / 10000);
}

void compare(const Case& c) {
    Scene s = sceneOf(c.ground, c.tilt);
    cover(s, c.over);
    const Mesh was = s.mesh;
    Mesh ours = was, today = was;
    if (c.secondShell) {
        today = startOf(c, true);
        CHECK(shellsIn(today)->count == 2);
        CHECK(shellsIn(was)->count == 1);
    }
    BVH ourTree, todayTree;
    ourTree.build(ours), todayTree.build(today);
    Sculptor our, by;
    std::vector<glm::vec3> pens, pensToday; // where the first stroke's dabs touch
    for (int k = 0; k < c.strokes; ++k) {
        const std::vector<glm::vec3> before = ours.positions;
        UndoRecord r = onPicture(s, ours, ourTree, our, c, -1, k == 0 ? &pens : nullptr);
        const std::vector<glm::vec3> after = ours.positions;
        r.positions.swapWith(ours.positions);
        CHECK(ours.positions == before); // undo, to the bit
        r.positions.swapWith(ours.positions);
        CHECK(ours.positions == after);
        onMesh(s, today, todayTree, by, c, k == 0 ? &pensToday : nullptr);
    }
    float penOff = 0.0f;
    for (size_t k = 0; k < std::min(pens.size(), pensToday.size()); ++k) penOff = std::max(penOff, glm::distance(pens[k], pensToday[k]) / kRadius);
    size_t held = 0, heldMoved = 0;
    float out = 0.0f, in = 0.0f;
    for (uint32_t i = 0; i < was.vertexCount(); ++i) {
        if (vertexInfluence(was, i) <= 0.0f) {
            ++held, heldMoved += ours.positions[i] != was.positions[i];
            CHECK(today.positions[i] == was.positions[i]);
        }
        const float d = glm::dot(today.positions[i] - was.positions[i], s.n);
        out = std::max(out, d), in = std::max(in, -d);
    }
    const float sign = in > out ? -1.0f : 1.0f, topToday = std::max(in, out);
    float top = 0.0f, apart = 0.0f, area = 0.0f, areaToday = 0.0f;
    for (uint32_t i = 0; i < was.vertexCount(); ++i) {
        const float x = sign * glm::dot(ours.positions[i] - was.positions[i], s.n), y = sign * glm::dot(today.positions[i] - was.positions[i], s.n);
        top = std::max(top, x), apart = std::max(apart, glm::distance(ours.positions[i], today.positions[i]) / topToday);
        area += x > 0.5f * topToday, areaToday += y > 0.5f * topToday;
    }
    size_t turned = 0, turnedToday = 0, touched = 0;
    for (const glm::uvec3& t : was.triangles) {
        const auto normal = [&](const Mesh& m) { return glm::cross(m.positions[t.y] - m.positions[t.x], m.positions[t.z] - m.positions[t.x]); };
        for (int k = 0; k < 3; ++k)
            if (today.positions[t[k]] != was.positions[t[k]]) { ++touched; break; }
        turned += glm::dot(normal(was), normal(ours)) < 0.0f, turnedToday += glm::dot(normal(was), normal(today)) < 0.0f;
    }
    static const char* const kGround[] = {"level", "folds", "rim"};
    static const char* const kOver[] = {"hard mask", "soft mask", "half mask", "hidden", "ahead", "free", "mask along", "soft along", "image hard", "image soft", "image hid"};
    std::printf("  %-8s %-5s %-9s %2.0f deg %s %3.0f, %d strokes: height %.3f, area %.3f, apart %.3f | held %zu, of them moved %zu | turned %zu (%zu) | pen %.3f, %zu dabs (%zu) | %.2f radii%s%s%s\n", brushName(c.brush), kGround[int(c.ground)],
                kOver[int(c.over)], double(c.tilt), c.invert ? "carved" : "raised", double(c.strength * 100.0f), c.strokes, double(top / topToday), double(area / std::max(areaToday, 1.0f)), double(apart), held, heldMoved,
                turned, turnedToday, double(penOff), pens.size(), pensToday.size(), double(topToday / kRadius), c.each > 1 ? " | thinned" : "", c.secondShell ? " | today without its covered test" : c.late ? " | twins at the lay only" : "", c.shown ? " | shown only" : "");
    std::fflush(stdout);
    if (c.over == Over::Free) return; // (to read the others by; other tests judge it)
    CHECK((c.over == Over::Half) == (held == 0));
    CHECK(heldMoved == 0);
    CHECK(topToday > 0.02f * kRadius);
    if (c.late) CHECK(apart < (c.strokes > 1 ? 0.15f : 0.1f)); // (a ceiling of its own: .082 as measured, Clay beside a hidden edge)
    if (c.shown) return;
    CHECK(pens.size() == pensToday.size());
    CHECK(std::abs(top / topToday - 1.0f) < 0.08f);
    CHECK(std::abs(area / std::max(areaToday, 1.0f) - 1.0f) < 0.08f);
    CHECK(apart < (c.strokes > 1 ? 0.12f : 0.08f));
    CHECK(turned <= turnedToday + (c.secondShell ? 0 : touched / 10000)); // (single triangles don't decide: one in ten thousand of those the stroke touches)
}

void cell(Ground ground, Over over, float tilt, BrushType brush = BrushType::Standard, size_t each = 1) {
    const bool ownTest = brush == BrushType::Standard && over == Over::Hidden && ground == Ground::Rim && tilt == 0.0f; // (0.153 apart, without it 0.011)
    compare({.ground = ground, .over = over, .tilt = tilt, .brush = brush, .each = each, .shown = ownTest});
    if (ownTest) compare({.ground = ground, .over = over, .tilt = tilt, .brush = brush, .each = each, .secondShell = true});
}

void everyGround(Over over, BrushType brush) {
    for (const Ground ground : {Ground::Level, Ground::Folds, Ground::Rim})
        for (const float tilt : {0.0f, 45.0f}) cell(ground, over, tilt, brush);
}

} // namespace

TEST(screen_sculpt_standard_keeps_to_the_mask) {
    for (const Over over : {Over::Hard, Over::Soft, Over::Half, Over::Beside}) everyGround(over, BrushType::Standard);
}

// At the edge of what is held the surface is torn into a steep step, and the points on it turn their normals with it: a plane made there must have them as the
// triangles have them. (Carried along with the weight's slope they were 40 degrees off after a stroke, the plane 4 to 5: 0.119 apart along a mask.)
TEST(screen_sculpt_edges_of_what_is_held_at_the_rim) {
    for (const size_t each : {size_t(1), size_t(4)})
        for (const Over over : {Over::Hard, Over::Soft, Over::Beside, Over::BesideSoft, Over::Hidden})
            for (const float tilt : {0.0f, 45.0f})
                for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) cell(Ground::Rim, over, tilt, brush, each);
}

// Clay goes toward a plane: a half masked point must take half of every dab, not half of the way in all.
// (one test a brush and way: each is many strokes)
void tenAtTheRim(BrushType brush, bool invert) {
    for (const Over over : {Over::Free, Over::Beside, Over::BesideSoft, Over::Hidden}) compareTen({.ground = Ground::Rim, .over = over, .tilt = 45.0f, .invert = invert, .brush = brush, .strokes = 10});
    if (brush == BrushType::Clay) compareTen({.ground = Ground::Rim, .over = Over::Free, .tilt = 45.0f, .invert = invert, .brush = brush, .strokes = 1}, false);
}
TEST(screen_sculpt_ten_strokes_at_the_rim_standard_raised) { tenAtTheRim(BrushType::Standard, false); }
TEST(screen_sculpt_ten_strokes_at_the_rim_standard_carved) { tenAtTheRim(BrushType::Standard, true); }
TEST(screen_sculpt_ten_strokes_at_the_rim_clay_raised) { tenAtTheRim(BrushType::Clay, false); }
TEST(screen_sculpt_ten_strokes_at_the_rim_clay_carved) { tenAtTheRim(BrushType::Clay, true); }
TEST(screen_sculpt_ten_strokes_on_folds_beside_what_is_held) {
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay})
        for (const Over over : {Over::Free, Over::Soft, Over::Hidden}) compareTen({.ground = Ground::Folds, .over = over, .tilt = 45.0f, .brush = brush, .strokes = 10});
}

TEST(screen_sculpt_clay_keeps_to_the_mask) {
    for (const Over over : {Over::Free, Over::Hard, Over::Soft, Over::Half}) everyGround(over, BrushType::Clay);
}

TEST(screen_sculpt_keeps_hidden_faces_where_they_are) {
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) everyGround(Over::Hidden, brush);
    // Into the hidden half: past its edge both take the nearest place that shows, as at any outline.
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) compare({.over = Over::HiddenAhead, .brush = brush});
}

// One mirror, and what is held is on the image's side only: the pen's side goes on as without, the image stops where its own ground is held.
TEST(screen_sculpt_a_mirrored_stroke_keeps_to_what_is_held_on_its_images_side) {
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay})
        for (const Over over : {Over::Free, Over::ImageHard, Over::ImageSoft, Over::ImageHidden})
            for (const Ground ground : {Ground::Level, Ground::Folds})
                for (const float tilt : {0.0f, 45.0f})
                    for (const bool late : {false, true}) // (late: what is held, and a ceiling)
                        compare({.ground = ground, .over = over, .tilt = tilt, .brush = brush, .shown = late, .aside = 0.3f, .mirror = true, .late = late});
}

// Pressed before the twins are made, ten times over the same place. (In the app only the first can be: its lay makes them for the others.)
TEST(screen_sculpt_ten_mirrored_strokes_before_their_twins) {
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay})
        for (const Over over : {Over::ImageHard, Over::ImageHidden})
            for (const float tilt : {0.0f, 45.0f}) compare({.over = over, .tilt = tilt, .brush = brush, .strokes = 10, .shown = true, .aside = 0.3f, .mirror = true, .late = true});
}

// The list of what is held is in the pictures' account as long as it lives, wherever it goes.
TEST(screen_sculpt_the_list_of_what_is_held_is_in_the_account) {
    const auto now = [] { return PictureMemory::shared().of(PictureMemory::Kind::Weights); };
    const size_t before = now();
    const Mesh m = startOf({.over = Over::Hard}, false);
    {
        PictureWeights a;
        a.begin(m);
        CHECK(a.list().size() == m.vertexCount());
        CHECK(now() == before + m.vertexCount() * sizeof(float));
        PictureWeights b = std::move(a);
        CHECK(now() == before + m.vertexCount() * sizeof(float));
        a = {};
        CHECK(now() == before + m.vertexCount() * sizeof(float));
        b = {};
        CHECK(now() == before);
        b.begin(m);
    }
    CHECK(now() == before);
}

TEST(screen_sculpt_mask_light_strong_and_carved) {
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) {
        for (const Over over : {Over::Soft, Over::Hidden}) {
            for (const float strength : {0.25f, 1.0f})
                for (const bool invert : {false, true}) compare({.ground = Ground::Folds, .over = over, .tilt = 45.0f, .strength = strength, .invert = invert, .brush = brush});
        }
    }
}

// Into the active layer, whatever its weight: the mesh as without layers, the base and the other layer untouched, undo to the bit.
TEST(screen_sculpt_writes_the_active_layer) {
    size_t brushes = 0;
    for (int b = 0; b < int(BrushType::Count); ++b) { // (every brush the picture has a formula for, those to come too)
        const BrushType brush = BrushType(b);
        if (!ScreenSculpt::takes(brush)) continue;
        ++brushes;
        for (const float weight : {1.0f, 0.5f, -0.5f}) {
            const Case c{.ground = Ground::Folds, .tilt = 45.0f, .brush = brush};
            Scene s = sceneOf(c.ground, c.tilt);
            cover(s, Over::Soft);
            Mesh plain = s.mesh, layered = s.mesh;
            const int other = layered.addLayer("Other"), layer = layered.addLayer("Active");
            for (uint32_t v = 0; v < layered.vertexCount(); ++v) layered.layers[size_t(other)].delta[v] = s.n * (0.01f * std::sin(float(v % 97)));
            layered.layers[size_t(other)].weight = 0.7f;
            layered.layers[size_t(layer)].weight = weight;
            layered.evaluateAll();
            layered.recomputeAllNormals();
            plain.positions = layered.positions;
            plain.recomputeAllNormals();
            const Mesh was = layered;
            BVH plainTree, tree;
            plainTree.build(plain), tree.build(layered);
            Sculptor a, b;
            onPicture(s, plain, plainTree, a, c);
            UndoRecord r = onPicture(s, layered, tree, b, c, layer);
            CHECK(r.layer == layer);
            CHECK(layered.positions == plain.positions);
            CHECK(layered.base == was.base);
            CHECK(layered.layers[size_t(other)].delta == was.layers[size_t(other)].delta);
            Mesh again = layered;
            again.evaluateAll();
            float off = 0.0f;
            for (uint32_t v = 0; v < again.vertexCount(); ++v) off = std::max(off, glm::distance(again.positions[v], layered.positions[v]));
            std::printf("  %s into a layer at %.1f: the stack is %.2g from what is shown\n", brushName(brush), double(weight), double(off));
            CHECK(off < 1e-5f);
            r.positions.swapWith(layered.layers[size_t(layer)].delta);
            CHECK(layered.layers[size_t(layer)].delta == was.layers[size_t(layer)].delta);
        }
    }
    CHECK(brushes >= 7);
}

// Undo while a stroke on a layer moves the mesh: places, offsets, normals as they were to the bit, also over an older stroke, whose places aren't what base and
// offsets give. It takes that the places were kept; they are in the account until then, or until the stroke ends.
TEST(screen_sculpt_a_stroke_on_a_layer_is_taken_back_to_the_bit) {
    const auto kept = [] { return PictureMemory::shared().of(PictureMemory::Kind::Places); };
    const size_t none = kept();
    for (const float share : {0.05f, 0.6f}) // (the tree is refitted in part, and whole)
        for (const int active : {-1, 0, 1})
            for (const float weight : {1.0f, 0.5f, -0.3f}) {
                Mesh m = sceneOf(Ground::Folds, 0.0f).mesh;
                m.addLayer("One"), m.addLayer("Two");
                for (uint32_t v = 0; v < m.vertexCount(); ++v) m.layers[0].delta[v] = m.normals[v] * (0.01f * std::sin(float(v % 97)));
                m.layers[0].weight = 0.7f, m.layers[1].weight = weight;
                m.evaluateAll();
                m.recomputeAllNormals();
                BVH tree;
                tree.build(m);
                std::vector<uint32_t> points;
                std::vector<glm::vec3> moves;
                for (uint32_t v = 0; v < uint32_t(float(m.vertexCount()) * share); ++v) points.push_back(v), moves.push_back(m.normals[v] * (0.013f + 0.004f * std::sin(float(v) * 0.7f)));
                Sculptor sc;
                CHECK(sc.beginStroke(m, "Older", active)); // (its places go by themselves: a sum, not base and offsets worked out)
                sc.layMoves(m, tree, points, moves);
                sc.endStroke();
                m.clearDirty();
                const Mesh was = m;
                const uint64_t stamp = m.changeStamp;
                const auto same = [&] {
                    return m.positions == was.positions && m.normals == was.normals && m.base == was.base && m.layers[0].delta == was.layers[0].delta && m.layers[1].delta == was.layers[1].delta;
                };
                Mesh first; // (the stroke, for the second time below)
                for (int round = 0; round < 2; ++round) {
                    uint64_t change = 0;
                    CHECK(sc.beginStroke(m, "Sculpt", active));
                    CHECK(sc.keepPlaces(points.size()));
                    CHECK(kept() == none + points.size() * sizeof(glm::vec3));
                    m.normalsChange = &change;
                    sc.layMoves(m, tree, points, moves);
                    CHECK(!same());
                    if (round == 0) first = m;
                    else CHECK(m.positions == first.positions && m.normals == first.normals && m.layers[1].delta == first.layers[1].delta && m.base == first.base);
                    CHECK(sc.takeBack(m, tree));
                    m.normalsChange = nullptr;
                    CHECK(change == 0);
                    CHECK(same());
                    CHECK(kept() == none);
                    m.backTo(stamp);
                    CHECK(!m.dirty() && m.changeStamp == stamp);
                    CHECK(sc.endStroke().positions.empty()); // (no step)
                }
                // Not kept, or not all of them: no, and the stroke stays, with its record.
                for (const bool twice : {false, true}) {
                    CHECK(sc.beginStroke(m, "Sculpt", active));
                    if (twice) CHECK(sc.keepPlaces(points.size()));
                    sc.layMoves(m, tree, points, moves);
                    if (twice) { // (one more point than were kept)
                        const uint32_t next = uint32_t(points.size());
                        const glm::vec3 d(0.0f, 0.0f, 0.01f);
                        sc.layMoves(m, tree, {&next, 1}, {&d, 1});
                    }
                    CHECK(!sc.takeBack(m, tree));
                    CHECK(!same());
                    CHECK(kept() == none);
                    UndoRecord r = sc.endStroke();
                    CHECK(r.positions.indices.size() == points.size() + twice);
                    m = was;
                    tree.build(m);
                }
                { // moved along with its owner: counted once
                    Sculptor from;
                    CHECK(from.keepPlaces(100));
                    Sculptor to = std::move(from);
                    CHECK(kept() == none + 100 * sizeof(glm::vec3));
                }
                CHECK(kept() == none);
                // The stroke ends: given back.
                CHECK(sc.beginStroke(m, "Sculpt", active));
                CHECK(sc.keepPlaces(points.size()));
                sc.layMoves(m, tree, points, moves);
                CHECK(kept() > none);
                sc.endStroke();
                CHECK(kept() == none);
            }
}

// What the brush on the mesh does with points that may not move: a masked one counts in the dab's plane, a hidden one doesn't. Seen on one dab whose far
// half rises to a ramp in one mesh and not in the other: where that half is hidden the near half moves the same to the bit, where it is masked it doesn't.
TEST(screen_sculpt_hidden_points_are_not_in_the_plane_masked_ones_are) {
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay})
        for (const Over over : {Over::HiddenAhead, Over::Hard}) {
            std::vector<glm::vec3> way[2];
            const Case c{.over = over, .brush = brush};
            size_t near = 0;
            float top = 0.0f, apart = 0.0f;
            for (int k = 0; k < 2; ++k) {
                Scene s = sceneOf(Ground::Level, 0.0f);
                for (glm::vec3& p : s.mesh.positions)
                    if (k == 1) p += s.n * std::max(0.0f, glm::dot(p, s.side) - 0.1f * kRadius);
                s.mesh.recomputeAllNormals();
                cover(s, over);
                const Mesh was = s.mesh;
                BVH tree;
                tree.build(s.mesh);
                Sculptor sc;
                CHECK(sc.beginStroke(s.mesh, "Sculpt"));
                DabParams p;
                p.center = s.side * (-0.05f * kRadius), p.viewDir = -s.n, p.radius = kRadius, p.strength = 0.5f;
                sc.dab(s.mesh, tree, c.brush, p, Symmetry{false, false, false});
                sc.endStroke();
                way[k].assign(was.vertexCount(), glm::vec3(0.0f));
                for (uint32_t v = 0; v < was.vertexCount(); ++v)
                    if (glm::dot(was.positions[v], s.side) < 0.0f) way[k][v] = s.mesh.positions[v] - was.positions[v];
            }
            for (size_t v = 0; v < way[0].size(); ++v) near += way[0][v] != glm::vec3(0.0f), top = std::max(top, glm::length(way[0][v])), apart = std::max(apart, glm::distance(way[0][v], way[1][v]));
            std::printf("  %s, the far half %s: %zu points moved, %.5f at most, %.6f apart for a ramp there\n", brushName(brush), over == Over::HiddenAhead ? "hidden" : "masked", near, double(top), double(apart));
            CHECK(near > 100);
            CHECK((apart == 0.0f) == (over == Over::HiddenAhead));
        }
}

// A second stroke begun before the first was on the mesh is done again there (ScreenSculpt::again): its planes don't have the hidden points either. The
// far half is hidden, flat in one mesh and a ramp in the other: what shows comes out the same.
TEST(screen_sculpt_a_stroke_done_again_has_no_hidden_points_in_its_planes) {
    float apart[2] = {0.0f, 0.0f}, top = 0.0f; // asked with the weights, and without
    for (const bool weighed : {true, false}) {
        std::vector<glm::vec3> way[2];
        for (int k = 0; k < 2; ++k) {
            Scene s = sceneOf(Ground::Level, 0.0f);
            for (glm::vec3& p : s.mesh.positions)
                if (k == 1) p += s.n * std::max(0.0f, glm::dot(p, s.side) - 0.1f * kRadius);
            s.mesh.recomputeAllNormals();
            cover(s, Over::HiddenAhead);
            Mesh& m = s.mesh;
            const std::vector<glm::vec3> was = m.positions;
            const ScreenSculpt::Weight weight = [&m](uint32_t v) { return PictureWeights::of(m, v); };
            ScreenSculpt::Dab d;
            d.radius = kRadius * s.px / 3.0f, d.strength = 0.5f;
            const auto draw = [&](ScreenSculpt& pic) {
                for (float t = -0.3f; t < -0.05f * kRadius; t += kStep) {
                    const glm::vec2 at = penAt(s, t);
                    d.x = at.x, d.y = at.y;
                    pic.dab(d);
                }
            };
            const auto lay = [&](ScreenSculpt& pic) {
                ScreenSculpt::Scratch scratch;
                PictureWeights weights;
                std::vector<uint32_t> points;
                std::vector<glm::vec3> moves;
                weights.begin(m);
                scratch.weights = weights.list();
                pic.lay(m, scratch, points, moves);
                CHECK(!points.empty());
                for (size_t i = 0; i < points.size(); ++i) m.positions[points[i]] += moves[i];
                m.recomputeAllNormals();
            };
            ScreenSculpt first, second, anew;
            CHECK(first.begin(s.view, depthOf(m, s.view)));
            first.ground(m, 1, nullptr, weight);
            draw(first);
            second.beginOn(first);
            draw(second);
            CHECK(second.crosses());
            const glm::vec2 at = penAt(s, -0.3f);
            ScreenSculpt::Dab press = d;
            press.x = at.x, press.y = at.y;
            const ScreenSculpt::Press pressed{1, press, weighed ? weight : ScreenSculpt::Weight{}, false, {}, {}, {}, {}, {}};
            lay(first);
            BVH tree;
            tree.build(m);
            const ScreenSculpt::Cast cast = [&](const glm::vec3& from, const glm::vec3& line, glm::vec3& place) {
                RayHit hit;
                if (!tree.raycast(m, from, line, hit)) return false;
                place = hit.position;
                return true;
            };
            CHECK(second.again(anew, m, pressed, cast, std::make_shared<PicturePick>(pickFrom(s), m, tree, pressed.weight)) == ScreenSculpt::Again::Done);
            anew.pickWith(nullptr);
            lay(anew);
            way[k].assign(was.size(), glm::vec3(0.0f));
            for (uint32_t v = 0; v < was.size(); ++v) {
                if (PictureWeights::of(m, v) < 0.0f) CHECK(m.positions[v] == was[v]);
                else if (glm::dot(was[v], s.side) < 0.0f) way[k][v] = m.positions[v] - was[v];
            }
        }
        for (size_t v = 0; v < way[0].size(); ++v) top = std::max(top, glm::length(way[0][v])), apart[weighed ? 0 : 1] = std::max(apart[weighed ? 0 : 1], glm::distance(way[0][v], way[1][v]));
    }
    std::printf("  done again beside a hidden half, flat or a ramp: %.5f of the height apart, %.4f if hidden points counted\n", double(apart[0] / top), double(apart[1] / top));
    CHECK(apart[0] < 1e-3f * top);
    CHECK(apart[1] > 1e-2f * top); // (or this test shows nothing)
}
