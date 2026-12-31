// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A thin closed sheet: a stroke laid from the picture on its near wall goes the way it was asked to. The pen touches what faces it: the far
// wall, a hair behind, must not take the side away from the dab's plane.
#include "TestHarness.h"

#include "app/PicturePick.h"
#include "core/BVH.h"
#include "core/Precision.h"
#include "core/Primitives.h"
#include "core/Stroke.h"
#include "core/ScreenSculpt.h"
#include "core/Sculpt.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstdio>
#include <functional>

using namespace sf;

namespace {

constexpr int kSize = 512;
constexpr float kRadius = 0.2f;
constexpr uint32_t kRow = 201; // points across each wall, 0.005 apart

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

// Two walls 1 x 1 facing +z and -z, `thick` apart, closed round the rim.
Mesh sheet(float thick) {
    Mesh m;
    constexpr uint32_t n = kRow * kRow;
    for (const float z : {0.0f, -thick})
        for (uint32_t j = 0; j < kRow; ++j)
            for (uint32_t i = 0; i < kRow; ++i) m.positions.push_back({float(i) / (kRow - 1) - 0.5f, float(j) / (kRow - 1) - 0.5f, z});
    for (uint32_t j = 0; j + 1 < kRow; ++j)
        for (uint32_t i = 0; i + 1 < kRow; ++i) {
            const uint32_t q = j * kRow + i;
            m.triangles.push_back({q, q + 1, q + 1 + kRow}), m.triangles.push_back({q, q + 1 + kRow, q + kRow});
            m.triangles.push_back({q + n, q + n + 1 + kRow, q + n + 1}), m.triangles.push_back({q + n, q + n + kRow, q + n + 1 + kRow});
        }
    std::vector<uint32_t> ring; // the rim, once around
    for (uint32_t i = 0; i < kRow; ++i) ring.push_back(i);
    for (uint32_t j = 2; j <= kRow; ++j) ring.push_back(j * kRow - 1);
    for (uint32_t i = kRow - 1; i-- > 0;) ring.push_back((kRow - 1) * kRow + i);
    for (uint32_t j = kRow - 2; j > 0; --j) ring.push_back(j * kRow);
    for (size_t k = 0; k < ring.size(); ++k) {
        const uint32_t p = ring[k], q = ring[(k + 1) % ring.size()];
        m.triangles.push_back({p, p + n, q + n}), m.triangles.push_back({p, q + n, q});
    }
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

// Of one wall's points the move along `n` that is largest either way: {toward the eye, away}.
glm::vec2 heights(const Mesh& was, const Mesh& now, size_t from, size_t to, const glm::vec3& n) {
    glm::vec2 out(0.0f);
    for (size_t i = from; i < to; ++i) {
        const float d = glm::dot(now.positions[i] - was.positions[i], n);
        out.x = std::max(out.x, d), out.y = std::min(out.y, d);
    }
    return out;
}

Mesh wall() { // one open wall, facing -z
    Mesh m;
    for (uint32_t j = 0; j < kRow; ++j)
        for (uint32_t i = 0; i < kRow; ++i) m.positions.push_back({float(i) / (kRow - 1) - 0.5f, float(j) / (kRow - 1) - 0.5f, 0.0f});
    for (uint32_t j = 0; j + 1 < kRow; ++j)
        for (uint32_t i = 0; i + 1 < kRow; ++i) {
            const uint32_t q = j * kRow + i;
            m.triangles.push_back({q, q + 1 + kRow, q + 1}), m.triangles.push_back({q, q + kRow, q + 1 + kRow});
        }
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

struct Case {
    float thick = 0.02f; // of the radius; 0: the open wall, seen from behind
    bool carve = false, rim = false;
    int strokes = 1;
    size_t each = 0;     // of so many points one goes along (the app's way with many: about 1,500 under the brush); 0: no ground()
    float facing = 1.0f; // of the near wall toward the eye (small: a steep flank)
};

// The dab of a stroke whose normals held together least, and what the sheet rule did there.
glm::vec3 leastHeld(const ScreenSculpt& pic, const Mesh& m, ScreenSculpt::Scratch& scratch, glm::vec3 least = {2.0f, 0.0f, 0.0f}) {
    for (const ScreenSculpt::OnMesh& d : pic.onMesh(&m, &scratch))
        if (d.side.x < least.x) least = d.side;
    return least;
}
void say(const glm::vec3& least) { std::printf("    held least %.3f: behind %.3f r, taken %.2f\n", double(least.x), double(least.y), double(least.z)); }

void run(const Case& c) {
    // Turned about x, so that the near wall's normal keeps only `facing` of the way to the eye.
    const float turn = std::acos(c.facing);
    const glm::mat3 by = glm::mat3_cast(glm::angleAxis(turn, glm::vec3(1.0f, 0.0f, 0.0f)));
    Mesh start = c.thick > 0.0f ? sheet(c.thick * kRadius) : wall();
    for (glm::vec3& p : start.positions) p = by * p;
    start.recomputeAllNormals();
    const glm::vec3 n = by * glm::vec3(0.0f, 0.0f, 1.0f), eye(0.0f, 0.0f, 3.0f);
    ScreenSculpt::View v;
    v.view = glm::lookAt(eye, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    v.proj = glm::perspective(0.5f, 1.0f, 0.1f, 10.0f);
    v.width = v.height = kSize;
    const float r = kRadius * (v.proj[1][1] * 0.5f * kSize) / 3.0f;
    const auto along = [&](float t) { return by * (c.rim ? glm::vec3(0.46f, t, 0.0f) : glm::vec3(t, 0.0f, 0.0f)); };

    Mesh today = start, ours = start;
    Sculptor sc;
    for (int stroke = 0; stroke < c.strokes; ++stroke) {
        BVH tree;
        tree.build(today); // (each stroke's own, and every dab on the surface as it stands: as the app's pen, and as ours follows the picture)
        CHECK(sc.beginStroke(today, "Sculpt"));
        for (float t = -0.06f; t <= 0.06f; t += kRadius * 0.15f) {
            RayHit hit;
            if (!tree.raycast(today, eye, glm::normalize(along(t) - eye), hit)) continue;
            DabParams p;
            p.center = eye + glm::normalize(along(t) - eye) * hit.t, p.viewDir = {0.0f, 0.0f, -1.0f}, p.eye = eye, p.radius = kRadius, p.strength = 0.5f, p.invert = c.carve;
            sc.dab(today, tree, BrushType::Standard, p, Symmetry{false, false, false});
        }
        sc.endStroke();

        ScreenSculpt pic;
        ScreenSculpt::Scratch scratch;
        CHECK(pic.begin(v, depthOf(ours, v)));
        if (c.each) pic.ground(ours, c.each);
        for (float t = -0.06f; t <= 0.06f; t += kRadius * 0.15f) {
            const glm::vec4 q = v.proj * v.view * glm::vec4(along(t), 1.0f);
            const glm::vec2 at = (glm::vec2(q) / q.w * 0.5f + 0.5f) * float(kSize);
            ScreenSculpt::Dab d;
            d.x = at.x, d.y = at.y, d.radius = r, d.strength = 0.5f, d.invert = c.carve;
            pic.dab(d);
        }
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pic.lay(ours, scratch, points, moves);
        if (stroke == 0 || stroke + 1 == c.strokes) say(leastHeld(pic, ours, scratch));
        if (c.carve) { // does 'taken' fall as the carved sheet bends?
            std::printf("    stroke %d taken/sheet per dab:", stroke + 1);
            for (const ScreenSculpt::OnMesh& d : pic.onMesh(&ours, &scratch)) std::printf(" %.2f/%.2f", double(d.side.z), double(d.sheet));
            std::printf("\n");
        }
        for (size_t k = 0; k < points.size(); ++k) ours.positions[points[k]] += moves[k];
        ours.recomputeAllNormals();
    }

    const size_t front = size_t(kRow) * kRow, end = start.positions.size();
    const glm::vec2 was = heights(start, today, 0, front, n), now = heights(start, ours, 0, front, n);
    const glm::vec2 wasFar = heights(start, today, front, end, n), nowFar = heights(start, ours, front, end, n);
    // Held against today's brush: one stroke, and ten raised in the middle. Printed, not held: other ten strokes, the far wall.
    std::printf("  %.2f r facing %.2f %-6s %-6s %2d strokes each %zu | near: today +%.4f %.4f, laid +%.4f %.4f | far: today +%.4f %.4f, laid +%.4f %.4f\n", double(c.thick),
                double(c.facing), c.carve ? "carved" : "raised", c.rim ? "rim" : "middle", c.strokes, c.each, double(was.x), double(was.y), double(now.x), double(now.y),
                double(wasFar.x), double(wasFar.y), double(nowFar.x), double(nowFar.y));
    if (c.each == 0) { // the plane sampled at the lay (the app never goes this way): the rule stays, held as it was
        if (c.strokes > 1) return;
        if (c.thick == 0.0f) { // one wall from behind goes away from the eye when raised: today's way and height, whichever that is
            const float height = std::max(was.x, -was.y);
            CHECK(height > 0.005f);
            CHECK(glm::length(now - was) < 0.08f * height);
            return;
        }
        const float way = c.carve ? -now.y : now.x, against = c.carve ? now.x : -now.y;
        CHECK(way > 0.005f);
        CHECK(way > 4.0f * against);
        if (c.carve || c.rim || c.facing != 1.0f) return;
        float height = was.x;
        if (c.thick < 0.1f) { // today's brush tosses on so thin a sheet: its height on one of 0.3 r is the measure
            Mesh body = sheet(0.3f * kRadius);
            const Mesh before = body;
            BVH bodyTree;
            bodyTree.build(body);
            Sculptor other;
            CHECK(other.beginStroke(body, "Sculpt"));
            for (float t = -0.06f; t <= 0.06f; t += kRadius * 0.15f) {
                DabParams p;
                p.center = along(t), p.viewDir = {0.0f, 0.0f, -1.0f}, p.eye = eye, p.radius = kRadius, p.strength = 0.5f;
                other.dab(body, bodyTree, BrushType::Standard, p, Symmetry{false, false, false});
            }
            other.endStroke();
            height = heights(before, body, 0, front, n).x;
        }
        CHECK(std::abs(now.x - height) < 0.08f * height);
        return;
    }
    // The pen's own points (the app's way): against today's brush. Named, not held: a sheet .02 r thick, one stroke carved (middle, rim) or raised at the rim:
    // today's brush tosses there itself (CELL lines above).
    if (c.thick == 0.02f && (c.carve || c.rim)) return;
    if (c.strokes > 1) { // ten raised strokes in the middle are held to today's too
        if (!c.carve && !c.rim && c.facing == 1.0f && c.thick > 0.0f) CHECK(std::abs(now.x - was.x) < 0.1f * was.x);
        return;
    }
    if (c.thick == 0.0f) { // one wall from behind goes away from the eye when raised: today's way and height, whichever that is
        const float height = std::max(was.x, -was.y);
        CHECK(height > 0.005f);
        CHECK(glm::length(now - was) < 0.08f * height);
        return;
    }
    // Against today's brush on the same sheet, not against a thick body: one stroke moves the near wall as far, each way, to 10 %.
    const float most = std::max(std::max(std::abs(was.x), std::abs(was.y)), 0.0f);
    CHECK(std::abs(now.x - was.x) < 0.1f * most + 0.001f);
    CHECK(std::abs(now.y - was.y) < 0.1f * most + 0.001f);
}

void thickness(float thick) {
    for (const bool carve : {false, true})
        for (const bool rim : {false, true})
            for (const int strokes : {1, 10})
                for (const size_t each : {size_t(0), size_t(8)}) run({thick, carve, rim, strokes, each, 1.0f});
}

} // namespace

TEST(screen_sculpt_thin_sheet_of_2_hundredths_of_the_radius) { thickness(0.02f); }
TEST(screen_sculpt_thin_sheet_of_a_tenth_of_the_radius) { thickness(0.1f); }
TEST(screen_sculpt_thin_sheet_of_19_hundredths_of_the_radius) { thickness(0.19f); }
TEST(screen_sculpt_thin_sheet_of_3_tenths_of_the_radius) { thickness(0.3f); }
TEST(screen_sculpt_open_wall_seen_from_behind) {
    for (const bool carve : {false, true})
        for (const size_t each : {size_t(0), size_t(8)}) run({0.0f, carve, false, 1, each, 1.0f});
}
// Every point under the pen grazes the eye: the far wall must still be told from the near one.
TEST(screen_sculpt_thin_sheet_on_a_steep_flank) {
    for (const bool carve : {false, true})
        for (const size_t each : {size_t(0), size_t(8)}) run({0.02f, carve, false, 1, each, 0.12f});
}

namespace {

// A round bar along x, its top at z = 0.
Mesh roundBar(float radius) {
    constexpr uint32_t along = 201;
    const uint32_t round = std::max(48u, uint32_t(6.2831853f * radius / 0.005f));
    Mesh m;
    for (uint32_t j = 0; j < round; ++j) {
        const float a = 6.2831853f * float(j) / float(round);
        for (uint32_t i = 0; i < along; ++i) m.positions.push_back({float(i) / (along - 1) - 0.5f, radius * std::sin(a), radius * (std::cos(a) - 1.0f)});
    }
    for (uint32_t j = 0; j < round; ++j)
        for (uint32_t i = 0; i + 1 < along; ++i) {
            const uint32_t a = j * along + i, b = (j + 1) % round * along + i;
            m.triangles.push_back({a, a + 1, b + 1}), m.triangles.push_back({a, b + 1, b}); // (normals outward)
        }
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

// A bar thinner than the brush has two halves whose normals cancel: a stroke along its top goes the way asked.
void bar(float thick, bool carve, size_t each) { // thick: the bar's radius, of the brush's
    const Mesh start = roundBar(thick * kRadius);
    const glm::vec3 eye(0.0f, 0.0f, 3.0f);
    ScreenSculpt::View v;
    v.view = glm::lookAt(eye, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    v.proj = glm::perspective(0.5f, 1.0f, 0.1f, 10.0f);
    v.width = v.height = kSize;
    const float r = kRadius * (v.proj[1][1] * 0.5f * kSize) / 3.0f;
    Mesh ours = start;
    ScreenSculpt pic;
    ScreenSculpt::Scratch scratch;
    CHECK(pic.begin(v, depthOf(ours, v)));
    if (each) pic.ground(ours, each);
    for (float t = -0.06f; t <= 0.06f; t += kRadius * 0.15f) {
        const glm::vec4 q = v.proj * v.view * glm::vec4(t, 0.0f, 0.0f, 1.0f);
        const glm::vec2 at = (glm::vec2(q) / q.w * 0.5f + 0.5f) * float(kSize);
        ScreenSculpt::Dab d;
        d.x = at.x, d.y = at.y, d.radius = r, d.strength = 0.5f, d.invert = carve;
        pic.dab(d);
    }
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves;
    pic.lay(ours, scratch, points, moves);
    say(leastHeld(pic, ours, scratch));
    float out = 0.0f, in = 0.0f;
    for (const glm::vec3& m : moves) out = std::max(out, m.z), in = std::min(in, m.z);
    std::printf("  bar %.1f r %-6s each %zu: toward the eye %.4f, away %.4f\n", double(thick), carve ? "carved" : "raised", each, double(out), double(in));
    const float way = carve ? -in : out, against = carve ? out : -in;
    CHECK(way > 0.005f);
    CHECK(way > 4.0f * against);
}

// The rows' leaning folds, Standard carved at full strength, ten strokes in one place: the groove's walls overhang and lie in one brush, and their normals
// cancel like a thin sheet's. They are no sheet: the stroke stays by today's brush.
void folds() {
    constexpr float kBrush = 67.0f;
    Mesh start = makePlane(500, 2.0f);
    const glm::vec3 n = start.normals[0], up = std::abs(n.y) > 0.9f ? glm::vec3(0, 0, -1) : glm::vec3(0, 1, 0), side = glm::normalize(glm::cross(up, n));
    for (glm::vec3& p : start.positions) {
        const float a = glm::dot(p, side), b = glm::dot(p, up);
        const float fold = std::sin(a * 28.0f + 0.6f * std::sin(b * 5.0f));
        p += n * (0.05f * fold) + side * (0.05f * std::cos(a * 28.0f) * fold);
    }
    start.recomputeAllNormals();
    const glm::vec3 eye = n * 3.0f, forward = -n;
    ScreenSculpt::View v;
    v.view = glm::lookAt(eye, glm::vec3(0.0f), up);
    v.proj = glm::perspective(0.5f, 1.0f, 0.1f, 20.0f);
    v.width = v.height = kSize;
    const glm::mat4 back = glm::inverse(v.proj * v.view);
    const float step = dabSpacingPx(kBrush, 0.15f);
    const float px = 3.0f * 2.0f * std::tan(0.25f) / float(kSize);
    // Today's brush as the app dabs it, its place filtered along the ray (DabPick.h), the pen `aside` pixels off.
    const auto byToday = [&](glm::vec2 aside) {
        Mesh m = start;
        BVH tree;
        tree.build(m);
        Sculptor sc;
        for (int stroke = 0; stroke < 10; ++stroke) {
            CHECK(sc.beginStroke(m, "Sculpt"));
            PickSmoother smoother;
            glm::vec3 last(0.0f);
            bool started = false;
            for (float x = 176.0f; x <= 336.0f; x += step) {
                const glm::vec4 far = back * glm::vec4(2.0f * (x + aside.x) / float(kSize) - 1.0f, 2.0f * aside.y / float(kSize), 1.0f, 1.0f);
                RayHit hit;
                if (!tree.raycast(m, eye, glm::normalize(glm::vec3(far) / far.w - eye), hit)) continue;
                const float len = glm::distance(hit.position, eye);
                const float perPx = glm::dot(hit.position - eye, forward) * px / 3.0f;
                const glm::vec3 at = eye + (hit.position - eye) / len * smoother.filter(len, 0.5f * kBrush * perPx);
                DabParams p;
                p.center = at, p.viewDir = forward, p.eye = eye, p.invert = true, p.strength = 1.0f;
                p.radius = kBrush * perPx;
                p.strokeDelta = started ? at - last : glm::vec3(0.0f);
                last = at, started = true;
                sc.dab(m, tree, BrushType::Standard, p, Symmetry{false, false, false});
            }
            sc.endStroke();
        }
        return m;
    };
    const Mesh today = byToday({0.0f, 0.0f});
    Mesh ours = start;
    glm::vec3 least(2.0f, 0.0f, 0.0f);
    for (int stroke = 0; stroke < 10; ++stroke) {
        ScreenSculpt pic;
        ScreenSculpt::Scratch scratch;
        CHECK(pic.begin(v, depthOf(ours, v)));
        ScreenSculpt::Dab press;
        press.x = 176.0f, press.y = 256.0f, press.radius = kBrush;
        pic.ground(ours, 32, &press);
        for (float x = 176.0f; x <= 336.0f; x += step) {
            ScreenSculpt::Dab d;
            d.x = x, d.y = 256.0f, d.radius = kBrush, d.strength = 1.0f, d.invert = true;
            pic.dab(d);
        }
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pic.lay(ours, scratch, points, moves);
        least = leastHeld(pic, ours, scratch, least);
        for (size_t i = 0; i < points.size(); ++i) ours.positions[points[i]] += moves[i];
        ours.recomputeAllNormals();
    }
    say(least);
    const auto against = [&](const Mesh& m) { // {most, p99} from today's, in pixels, over what either moved
        std::vector<float> apart;
        for (size_t i = 0; i < start.positions.size(); ++i)
            if (today.positions[i] != start.positions[i] || m.positions[i] != start.positions[i]) apart.push_back(glm::distance(today.positions[i], m.positions[i]) / px);
        std::sort(apart.begin(), apart.end());
        return apart.empty() ? glm::vec2(0.0f) : glm::vec2(apart.back(), apart[apart.size() * 99 / 100]);
    };
    glm::vec2 allowed(0.0f); // what today's brush does to itself with the pen half a pixel aside
    for (const glm::vec2 aside : {glm::vec2(0.5f, 0.0f), glm::vec2(-0.5f, 0.0f), glm::vec2(0.0f, 0.5f), glm::vec2(0.0f, -0.5f)})
        allowed = glm::max(allowed, against(byToday(aside)));
    const glm::vec2 laid = against(ours);
    const auto turned = [&](const Mesh& m) {
        size_t count = 0;
        for (const glm::uvec3& t : start.triangles)
            count += glm::dot(glm::cross(start.positions[t.y] - start.positions[t.x], start.positions[t.z] - start.positions[t.x]),
                              glm::cross(m.positions[t.y] - m.positions[t.x], m.positions[t.z] - m.positions[t.x])) < 0.0f;
        return count;
    };
    std::printf("  folds: apart from today's brush at most %.2f px, p99 %.2f px (today against itself half a pixel aside: %.2f, %.2f); turned: today %zu, laid %zu\n",
                double(laid.x), double(laid.y), double(allowed.x), double(allowed.y), turned(today), turned(ours));
    CHECK(laid.x < std::max(20.0f, allowed.x));
    CHECK(laid.y < std::max(12.0f, allowed.y));
}

} // namespace

TEST(screen_sculpt_round_bar_goes_the_way_asked) {
    for (const float thick : {0.1f, 0.3f, 0.6f})
        for (const bool carve : {false, true})
            for (const size_t each : {size_t(0), size_t(8)}) bar(thick, carve, each);
}
TEST(screen_sculpt_carved_folds_stay_by_the_brush_on_the_mesh) { folds(); }

// Clay on a thin sheet (.1 r) and on a body 1 r thick, one stroke raised and carved: what today's brush on the mesh makes of them, within 5 % in height and in the
// thickness that is left. (Its plane lies between a thin sheet's walls, so either brush thins it.) Both pick the pen's place as the app does.
TEST(screen_sculpt_clay_on_a_thin_sheet_is_as_todays) {
    ScreenSculpt::View v;
    v.view = glm::lookAt(glm::vec3(0.0f, 0.0f, 3.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    v.proj = glm::perspective(0.5f, 1.0f, 0.1f, 10.0f);
    v.width = v.height = kSize;
    const size_t front = size_t(kRow) * kRow;
    PicturePickFrom from;
    Camera& c = from.pick.camera;
    c.target = glm::vec3(0.0f), c.distance = 3.0f, c.fovY = 0.5f, c.setOrientation(glm::quat(1.0f, 0.0f, 0.0f, 0.0f));
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize)), from.pick.radiusPx = kRadius * (v.proj[1][1] * 0.5f * kSize) / 3.0f;
    std::vector<glm::vec2> pen; // on the picture, y up
    for (float t = -0.06f; t <= 0.06f; t += kRadius * 0.15f) {
        const glm::vec4 q = v.proj * v.view * glm::vec4(t, 0.0f, 0.0f, 1.0f);
        pen.push_back((glm::vec2(q) / q.w * 0.5f + 0.5f) * float(kSize));
    }
    for (const bool thin : {false, true})
        for (const bool carve : {false, true}) {
            const float thick = (thin ? 0.1f : 1.0f) * kRadius;
            const Mesh start = sheet(thick);
            struct Left { // of the stroke: how high (deep) it is, and the thickness under it, thinnest and thickest
                float high = 0.0f, least = 1e9f, most = 0.0f;
            };
            const auto left = [&](const Mesh& now) {
                Left l;
                const glm::vec2 h = heights(start, now, 0, front, {0.0f, 0.0f, 1.0f});
                l.high = carve ? -h.y : h.x;
                for (size_t i = 0; i < front; ++i)
                    if (std::abs(now.positions[i].z - start.positions[i].z) > 0.2f * l.high) {
                        const float is = (now.positions[i].z - now.positions[i + front].z) / thick;
                        l.least = std::min(l.least, is), l.most = std::max(l.most, is);
                    }
                return l;
            };
            Mesh todays = start;
            BVH tree;
            tree.build(todays);
            {
                Sculptor sc;
                PickSmoother filter;
                CHECK(sc.beginStroke(todays, "Sculpt"));
                for (const glm::vec2& at : pen) {
                    DabPickFrom f = from.pick;
                    f.x = at.x, f.y = float(kSize) - at.y;
                    DabParams p;
                    const bool hit = pickDabAgain(f, [&](const glm::vec3& o, const glm::vec3& way, bool facing, RayHit& on) { return tree.raycast(todays, o, way, on, facing); }, &filter, p);
                    CHECK(hit);
                    p.strength = 0.5f, p.invert = carve;
                    sc.dab(todays, tree, BrushType::Clay, p, Symmetry{false, false, false});
                }
                sc.endStroke();
            }
            const Left was = left(todays);
            CHECK(was.high > 0.005f);
            for (const size_t each : {size_t(1), size_t(8)}) {
                Mesh ours = start;
                BVH its;
                its.build(start);
                ScreenSculpt pic;
                ScreenSculpt::Scratch scratch;
                CHECK(pic.begin(v, depthOf(ours, v)));
                pic.pickWith(std::make_shared<PicturePick>(from, start, its));
                pic.ground(ours, each);
                for (const glm::vec2& at : pen) {
                    ScreenSculpt::Dab d;
                    d.x = at.x, d.y = at.y, d.radius = from.pick.radiusPx, d.strength = 0.5f, d.invert = carve, d.brush = BrushType::Clay;
                    pic.dab(d);
                }
                std::vector<uint32_t> points;
                std::vector<glm::vec3> moves;
                pic.lay(ours, scratch, points, moves);
                pic.pickWith(nullptr);
                for (size_t k = 0; k < points.size(); ++k) ours.positions[points[k]] += moves[k];
                const Left is = left(ours);
                float apart = 0.0f;
                for (size_t i = 0; i < start.positions.size(); ++i) apart = std::max(apart, glm::distance(ours.positions[i], todays.positions[i]));
                std::printf("  Clay %s on %s, each %zu: %.5f high, %.1f..%.1f %% of its thickness left; today's %.5f, %.1f..%.1f %%; a point at most %.6f apart\n", carve ? "carved" : "raised", thin ? "a .1 r sheet" : "a body", each,
                            double(is.high), double(is.least * 100.0f), double(is.most * 100.0f), double(was.high), double(was.least * 100.0f), double(was.most * 100.0f), double(apart));
                CHECK(std::abs(is.high - was.high) < 0.05f * was.high);
                CHECK(std::abs(is.least - was.least) < 0.05f * was.least);
                CHECK(std::abs(is.most - was.most) < 0.05f * was.most);
            }
        }
}

// Flatten on the same sheet, one stroke: what is left of its thickness under the brush. (The Clay rule does not reach it.)
TEST(screen_sculpt_flatten_on_a_thin_sheet_thickness) {
    const glm::vec3 eye(0.0f, 0.0f, 3.0f);
    ScreenSculpt::View v;
    v.view = glm::lookAt(eye, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    v.proj = glm::perspective(0.5f, 1.0f, 0.1f, 10.0f);
    v.width = v.height = kSize;
    const float r = kRadius * (v.proj[1][1] * 0.5f * kSize) / 3.0f, thick = 0.1f * kRadius;
    const size_t front = size_t(kRow) * kRow;
    for (const size_t each : {size_t(1), size_t(8)}) {
        const Mesh start = sheet(thick);
        Mesh ours = start;
        ScreenSculpt pic;
        ScreenSculpt::Scratch scratch;
        CHECK(pic.begin(v, depthOf(ours, v)));
        pic.ground(ours, each);
        for (float t = -0.06f; t <= 0.06f; t += kRadius * 0.15f) {
            const glm::vec4 q = v.proj * v.view * glm::vec4(t, 0.0f, 0.0f, 1.0f);
            const glm::vec2 at = (glm::vec2(q) / q.w * 0.5f + 0.5f) * float(kSize);
            ScreenSculpt::Dab d;
            d.x = at.x, d.y = at.y, d.radius = r, d.strength = 0.5f, d.brush = BrushType::Flatten;
            pic.dab(d);
        }
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pic.lay(ours, scratch, points, moves);
        for (size_t k = 0; k < points.size(); ++k) ours.positions[points[k]] += moves[k];
        float least = 1.0f, most = 1.0f;
        for (size_t i = 0; i < front; ++i) {
            const float now = (ours.positions[i].z - ours.positions[i + front].z) / thick;
            least = std::min(least, now), most = std::max(most, now);
        }
        std::printf("  Flatten each %zu: the sheet's thickness %.0f..%.0f %%\n", each, double(least * 100.0f), double(most * 100.0f));
        // Today's brush on the mesh, the same dabs at the same places.
        Mesh todays = start;
        BVH tree;
        tree.build(todays);
        Sculptor sc;
        CHECK(sc.beginStroke(todays, "Sculpt"));
        for (float at = -0.06f; at <= 0.06f; at += kRadius * 0.15f) {
            const glm::vec3 way = glm::normalize(glm::vec3(at, 0.0f, 0.0f) - eye);
            RayHit hit;
            CHECK(tree.raycast(todays, eye, way, hit));
            DabParams p;
            p.center = hit.position, p.viewDir = way, p.eye = eye, p.radius = kRadius, p.strength = 0.5f;
            sc.dab(todays, tree, BrushType::Flatten, p, Symmetry{false, false, false});
        }
        sc.endStroke();
        float low = 1.0f, high = 1.0f;
        for (size_t i = 0; i < front; ++i) {
            const float now = (todays.positions[i].z - todays.positions[i + front].z) / thick;
            low = std::min(low, now), high = std::max(high, now);
        }
        std::printf("  Flatten today's brush on the mesh: the sheet's thickness %.0f..%.0f %%\n", double(low * 100.0f), double(high * 100.0f));
        CHECK(least > 0.17f); // (within 10 points of today's brush on the mesh, which leaves 27 % here)
    }
}

namespace {

struct SheetCell {
    float least = 1.0f; // the thinnest place, of the thickness at the start
    size_t turned = 0;  // triangles of either wall looking the other way than at the start
    float left = 0.0f;  // of a bump on the front wall: how high it still stands, of its height
    float pushed = 0.0f; // the farthest a point of the back wall went away from the front one, of the brush's radius
};

// `strokes` times the same short stroke in the middle of a sheet `thick`, by ours (each laid before the next) or by today's brush on the mesh.
SheetCell onSheet(BrushType brush, float thick, bool invert, int strokes, bool todays, bool* untouched = nullptr, float bump = 0.0f) {
    const glm::vec3 eye(0.0f, 0.0f, 3.0f);
    ScreenSculpt::View v;
    v.view = glm::lookAt(eye, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    v.proj = glm::perspective(0.5f, 1.0f, 0.1f, 10.0f);
    v.width = v.height = kSize;
    const float r = kRadius * (v.proj[1][1] * 0.5f * kSize) / 3.0f;
    Mesh start = sheet(thick);
    if (bump > 0.0f) { // a round bump in the middle of the front wall, half the brush across
        for (size_t i = 0; i < size_t(kRow) * kRow; ++i) {
            const float d = glm::length(glm::vec2(start.positions[i])) / (0.5f * kRadius);
            if (d < 1.0f) start.positions[i].z += bump * std::pow(std::cos(1.5707963f * d), 2.0f);
        }
        start.recomputeAllNormals();
    }
    Mesh m = start;
    for (int s = 0; s < strokes; ++s) {
        if (todays) {
            BVH tree;
            tree.build(m);
            Sculptor sc;
            CHECK(sc.beginStroke(m, "Sculpt"));
            for (float t = -0.06f; t <= 0.06f; t += kRadius * 0.15f) {
                const glm::vec3 way = glm::normalize(glm::vec3(t, 0.0f, 0.0f) - eye);
                RayHit hit;
                if (!tree.raycast(m, eye, way, hit)) continue;
                DabParams p;
                p.center = hit.position, p.viewDir = way, p.eye = eye, p.radius = kRadius, p.strength = 0.5f, p.invert = invert;
                sc.dab(m, tree, brush, p, Symmetry{false, false, false});
            }
            sc.endStroke();
        } else {
            ScreenSculpt pic;
            ScreenSculpt::Scratch scratch;
            CHECK(pic.begin(v, depthOf(m, v)));
            pic.ground(m, 1);
            for (float t = -0.06f; t <= 0.06f; t += kRadius * 0.15f) {
                const glm::vec4 q = v.proj * v.view * glm::vec4(t, 0.0f, 0.0f, 1.0f);
                const glm::vec2 at = (glm::vec2(q) / q.w * 0.5f + 0.5f) * float(kSize);
                ScreenSculpt::Dab d;
                d.x = at.x, d.y = at.y, d.radius = r, d.strength = 0.5f, d.invert = invert, d.brush = brush;
                pic.dab(d);
            }
            if (untouched)
                for (const ScreenSculpt::OnMesh& d : pic.onMesh(nullptr, nullptr)) *untouched = *untouched && d.farBehind == 0.0f && d.side.z == 0.0f;
            std::vector<uint32_t> points;
            std::vector<glm::vec3> moves;
            pic.lay(m, scratch, points, moves);
            for (size_t k = 0; k < points.size(); ++k) m.positions[points[k]] += moves[k];
            m.recomputeAllNormals();
        }
    }
    SheetCell out;
    const size_t front = size_t(kRow) * kRow;
    float top = -1e9f;
    for (size_t i = 0; i < front; ++i) {
        out.least = std::min(out.least, (m.positions[i].z - m.positions[i + front].z) / thick);
        out.pushed = std::max(out.pushed, (start.positions[i + front].z - m.positions[i + front].z) / kRadius);
        if (bump > 0.0f && glm::length(glm::vec2(start.positions[i])) < 0.5f * kRadius) top = std::max(top, m.positions[i].z - (start.positions[0].z));
    }
    if (bump > 0.0f) out.left = top / bump;
    for (const glm::uvec3& t : start.triangles) {
        const auto normal = [&t](const Mesh& of) { return glm::cross(of.positions[t.y] - of.positions[t.x], of.positions[t.z] - of.positions[t.x]); };
        out.turned += glm::dot(normal(start), normal(m)) < 0.0f;
    }
    return out;
}

} // namespace

TEST(screen_sculpt_flatten_on_thin_sheets_is_no_thinner_than_todays) {
    for (const float of : {0.05f, 0.1f, 0.2f})
        for (const bool invert : {false, true})
            for (const int strokes : {1, 10}) {
                const SheetCell ours = onSheet(BrushType::Flatten, of * kRadius, invert, strokes, false), today = onSheet(BrushType::Flatten, of * kRadius, invert, strokes, true);
                std::printf("  SHEET Flatten %.2f r %s, %2d stroke(s): thinnest %.0f %% (today's %.0f %%), turned %zu (%zu)\n", double(of), invert ? "Invert" : "plain ", strokes,
                            double(ours.least * 100.0f), double(today.least * 100.0f), ours.turned, today.turned);
                CHECK(ours.least > today.least - 0.1f);
                CHECK(ours.turned <= today.turned);
            }
    const SheetCell ours = onSheet(BrushType::Trim, 0.1f * kRadius, false, 1, false), today = onSheet(BrushType::Trim, 0.1f * kRadius, false, 1, true);
    std::printf("  SHEET Trim 0.10 r plain, 1 stroke: thinnest %.0f %% (today's %.0f %%), turned %zu (%zu)\n", double(ours.least * 100.0f), double(today.least * 100.0f), ours.turned, today.turned);
}

// On a thick body the thin sheets' rule takes nothing, and all it changes is behind that: Flatten is to the bit what it was.
TEST(screen_sculpt_flatten_on_a_thick_body_is_as_before) {
    for (const bool invert : {false, true}) {
        bool untouched = true;
        onSheet(BrushType::Flatten, 2.0f * kRadius, invert, 1, false, &untouched);
        CHECK(untouched);
    }
}

// A bump on a thin sheet is still levelled, about as far as today's brush levels it, and the back wall isn't pushed out to make room.
TEST(screen_sculpt_flatten_levels_a_bump_on_a_thin_sheet_as_todays) {
    for (const float of : {0.1f, 0.2f, 2.0f}) // (the last: a thick body)
        for (const int strokes : {1, 10}) {
            const float bump = 0.05f * kRadius;
            const SheetCell ours = onSheet(BrushType::Flatten, of * kRadius, false, strokes, false, nullptr, bump), today = onSheet(BrushType::Flatten, of * kRadius, false, strokes, true, nullptr, bump);
            std::printf("  BUMP Flatten %.2f r, %2d stroke(s): left %.0f %% (today's %.0f %%), back wall pushed %.4f r (%.4f), turned %zu (%zu)\n", double(of), strokes, double(ours.left * 100.0f),
                        double(today.left * 100.0f), double(ours.pushed), double(today.pushed), ours.turned, today.turned);
            CHECK(ours.left < std::max(today.left, 0.0f) + 0.1f); // (where today's dug a hole, that is no yardstick)
            CHECK(ours.pushed < today.pushed + 1e-4f);
        }
}

// Trim on a thin sheet: its plane's place is the facing side's, so it doesn't cut the sheet down to between its walls.
// How deep Trim digs a thick flat body, ours and today's: the floor under a sheet's cut touches none of it.
TEST(screen_sculpt_trim_on_a_thick_body_digs_as_todays) {
    for (const int strokes : {1, 10}) {
        const SheetCell ours = onSheet(BrushType::Trim, 2.0f * kRadius, false, strokes, false), today = onSheet(BrushType::Trim, 2.0f * kRadius, false, strokes, true);
        const float dug = (1.0f - ours.least) * 2.0f, theirs = (1.0f - today.least) * 2.0f;
        std::printf("  DUG Trim on 2 r, %2d stroke(s): ours %.4f r, today's %.4f r\n", strokes, double(dug), double(theirs));
        CHECK(std::abs(dug - theirs) < 0.08f * theirs);
    }
}

TEST(screen_sculpt_trim_on_thin_sheets_is_no_thinner_than_todays) {
    for (const float of : {0.05f, 0.1f, 0.2f})
        for (const bool invert : {false, true})
            for (const int strokes : {1, 10}) {
                const SheetCell ours = onSheet(BrushType::Trim, of * kRadius, invert, strokes, false), today = onSheet(BrushType::Trim, of * kRadius, invert, strokes, true);
                std::printf("  SHEET Trim %.2f r %s, %2d stroke(s): thinnest %.0f %% (today's %.0f %%), turned %zu (%zu)\n", double(of), invert ? "Invert" : "plain ", strokes,
                            double(ours.least * 100.0f), double(today.least * 100.0f), ours.turned, today.turned);
                CHECK(ours.least > today.least - 0.1f);
                CHECK(ours.turned <= today.turned);
            }
}
