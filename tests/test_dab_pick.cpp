// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A dab's pick (app/DabPick.h) gives the bits App::dabAt gave while it had its own writing of these steps. That writing stands below word for word: a change
// meant for the pick changes DabPick.h, and then this copy goes.
#include "TestHarness.h"

#include "app/DabPick.h"
#include "core/Benchmark.h"
#include "core/Micro.h"
#include "core/Primitives.h"
#include "core/RayTriangle.h"
#include "core/Stroke.h"
#include "render/Camera.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

using namespace sf;

namespace {

// App::frontRaycast. (Its loop past faces turned away is gone: with Backface culling on both ways ask the same search, and what THAT must find is judged below
// by plain loops over every face, dab_pick_front_search_*.)
bool oldFrontRaycast(const Document& doc, bool backfaceCulling, const glm::vec3& origin, const glm::vec3& dir, RayHit& hit) {
    return surfaceRaycast(doc.mesh, doc.bvh, origin, dir, hit, backfaceCulling);
}

struct Asked { // (what a dab is asked with; pressed: the pen's pressure on the size, 1 without)
    DabPickFrom from;
    bool pressureSize = false;
    float pressure = 1.0f;
};

// App::dabAt as it was, from the pick to the scale.
bool oldDab(const Document& doc, const Asked& q, PickSmoother& smoother, DabParams& p) {
    const Camera& cam = q.from.camera;
    const float x = q.from.x, y = q.from.y, scale = q.from.scale, canvasH = q.from.canvas.w;
    auto cast = [&](float cx, float cy, RayHit& h) {
        glm::vec3 origin, dir;
        cam.screenRay(cx - q.from.canvas.x, cy - q.from.canvas.y, q.from.canvas.z, q.from.canvas.w, origin, dir);
        return oldFrontRaycast(doc, q.from.culling, origin, dir, h);
    };
    RayHit hit;
    if (!pickNearCursor(x, y, q.from.radiusPx * scale, cast, hit)) return false;
    const float baseRadius = q.from.worldRadius > 0.0f ? q.from.worldRadius : q.from.radiusPx * cam.worldPerPixel(hit.position, canvasH);
    {
        const glm::vec3 eye = cam.position();
        const glm::vec3 ray = cam.ortho ? cam.forward() : hit.position - eye;
        const float len = glm::length(ray);
        if (len > 1e-9f) {
            const glm::vec3 dir = ray / len;
            const glm::vec3 from = cam.ortho ? hit.position - dir * glm::dot(hit.position - eye, dir) : eye;
            const float t = glm::dot(hit.position - from, dir);
            const float filtered = smoother.filter(t, baseRadius * 0.5f);
            hit.position = from + dir * filtered;
        }
    }
    p.center = hit.position;
    p.viewDir = cam.forward();
    p.eye = cam.position(), p.hasEye = !cam.ortho;
    p.pickDir = cam.ortho ? cam.forward() : hit.position - cam.position();
    p.pickNormal = glm::length(hit.normal) > 0.0f ? glm::normalize(hit.normal) : glm::vec3(0.0f);
    p.radius = baseRadius * (q.pressureSize ? std::max(q.pressure, 0.05f) : 1.0f) * scale;
    {
        const float wpp = cam.worldPerPixel(hit.position, canvasH);
        p.pxPerUnit = wpp > 0.0f ? 1.0f / wpp : 0.0f;
    }
    return true;
}

bool sameBits(const glm::vec3& a, const glm::vec3& b) { return std::memcmp(&a, &b, sizeof a) == 0; }
bool sameBits(float a, float b) { return std::memcmp(&a, &b, sizeof a) == 0; }
bool sameBits(const DabParams& a, const DabParams& b) {
    return sameBits(a.center, b.center) && sameBits(a.viewDir, b.viewDir) && sameBits(a.eye, b.eye) && a.hasEye == b.hasEye && sameBits(a.pickDir, b.pickDir) &&
           sameBits(a.pickNormal, b.pickNormal) && sameBits(a.radius, b.radius) && sameBits(a.pxPerUnit, b.pxPerUnit);
}

Camera cameraOn(bool ortho) {
    Camera cam;
    cam.distance = 4.0f, cam.yaw = 0.4f, cam.pitch = 0.2f, cam.aspect = 1200.0f / 900.0f, cam.ortho = ortho;
    cam.shift = glm::vec2(0.03f, -0.02f);
    return cam;
}

struct Seen {
    size_t dabs = 0, met = 0, ring = 0, none = 0, turnedAway = 0; // (turnedAway: the first face under the pen looks away, whatever the setting)
    std::vector<glm::vec3> places; // (one for each dab; 0 without one)
};

// A stroke of 60 dabs from the middle of the view out over the edge and beyond, both ways, each with a filter of its own over the whole stroke.
Seen strokeBothWays(const Document& doc, Asked q, const char* name) {
    PickSmoother was, is;
    Seen s;
    size_t other = 0;
    for (int i = 0; i < 60; ++i) {
        const float along = float(i) / 59.0f;
        q.from.x = q.from.canvas.x + q.from.canvas.z * (0.5f + 0.47f * along) + 0.37f, q.from.y = q.from.canvas.y + q.from.canvas.w * (0.45f + 0.1f * along) + 0.21f;
        q.pressure = 0.02f + 0.98f * along;
        if (q.from.scale != 1.0f) q.from.scale = 0.5f + 0.5f * float((i * 7) % 11) / 10.0f; // (Spray's: another for each dab)
        q.from.pressed = q.pressureSize ? std::max(q.pressure, 0.05f) : 1.0f;
        DabParams a, b;
        const auto surface = [&](const glm::vec3& o, const glm::vec3& d, bool front, RayHit& h) { return surfaceRaycast(doc.mesh, doc.bvh, o, d, h, front); };
        const bool ha = oldDab(doc, q, was, a), hb = pickDabAgain(q.from, surface, &is, b);
        other += ha != hb || (ha && !sameBits(a, b));
        ++s.dabs, s.met += hb, s.none += !hb;
        s.places.push_back(hb ? b.center : glm::vec3(0.0f));
        if (ha && i == 0) { // (the comparison sees one bit)
            DabParams bit = a;
            bit.center.x = std::nextafter(bit.center.x, 10.0f);
            CHECK(!sameBits(a, bit));
            bit = a, bit.radius = std::nextafter(bit.radius, 10.0f);
            CHECK(!sameBits(a, bit));
        }
        glm::vec3 origin, dir;
        q.from.camera.screenRay(q.from.x - q.from.canvas.x, q.from.y - q.from.canvas.y, q.from.canvas.z, q.from.canvas.w, origin, dir);
        RayHit straight, first;
        s.ring += hb && !surface(origin, dir, q.from.culling, straight);
        s.turnedAway += surface(origin, dir, false, first) && glm::dot(first.normal, dir) > 0.0f;
    }
    std::printf("  %-34s %zu dabs: %zu on the surface, %zu of them from a ring, %zu beside it, %zu first meet a face turned away; %zu other than before\n", name, s.dabs, s.met, s.ring, s.none, s.turnedAway, other);
    CHECK(other == 0);
    CHECK(s.met > 0 && s.ring > 0 && s.none > 0); // (the stroke runs over the edge and off it, or it shows nothing)
    return s;
}

Asked asked(bool ortho) {
    Asked q;
    q.from.camera = cameraOn(ortho);
    q.from.canvas = glm::vec4(96.0f, 110.0f, 1200.0f, 900.0f);
    q.from.radiusPx = 60.0f;
    return q;
}

// A ball open towards the view and inside out: its near wall looks away from the eye, its far wall towards it.
Mesh openBall() {
    Mesh m = makeIcosphere(5, 1.0f);
    const glm::vec3 toEye = -cameraOn(false).forward();
    std::vector<glm::uvec3> kept;
    for (const glm::uvec3& t : m.triangles)
        if (glm::dot(m.positions[t.x], toEye) < 0.8f) kept.push_back(t);
    for (glm::uvec3& t : kept) std::swap(t.y, t.z);
    m.triangles = std::move(kept);
    m.recomputeAllNormals();
    return m;
}

} // namespace

TEST(dab_pick_is_what_the_app_did_before) {
    const Document ball = test::makeDoc(makeIcosphere(6, 1.0f));
    for (const bool ortho : {false, true}) {
        const char* view = ortho ? "parallel" : "perspective";
        const auto named = [&](const char* what) { return std::string(view) + ", " + what; };
        strokeBothWays(ball, asked(ortho), named("Size in pixels").c_str());
        Asked world = asked(ortho);
        world.from.worldRadius = 0.21f;
        strokeBothWays(ball, world, named("World Size").c_str());
        Asked spray = asked(ortho);
        spray.from.scale = 0.7f;
        strokeBothWays(ball, spray, named("Spray").c_str());
        Asked pressed = asked(ortho);
        pressed.pressureSize = true;
        strokeBothWays(ball, pressed, named("pressure on the size").c_str());
    }
}

// Backface culling on: faces turned away are looked through; off, the first face counts, whichever way it looks.
TEST(dab_pick_looks_through_faces_as_before) {
    const Document open = test::makeDoc(openBall());
    for (const bool ortho : {false, true}) {
        Asked q = asked(ortho);
        const Seen off = strokeBothWays(open, q, ortho ? "parallel, culling off" : "perspective, culling off");
        q.from.culling = true;
        const Seen on = strokeBothWays(open, q, ortho ? "parallel, culling on" : "perspective, culling on");
        CHECK(off.turnedAway > 0 && on.turnedAway > 0);
        size_t apart = 0;
        for (size_t i = 0; i < off.places.size(); ++i) apart += !sameBits(off.places[i], on.places[i]);
        std::printf("  the setting moves %zu of %zu dabs\n", apart, off.places.size());
        CHECK(apart > 0);
    }
}

// On a micro level the pick is on the micro surface, not on the base below it.
TEST(dab_pick_on_a_micro_level_as_before) {
    Document doc = test::makeDoc(makeBenchSphere(20000));
    std::string err;
    CHECK(microDivide(doc.mesh, 2, err));
    Symmetry none;
    none.x = false;
    DabParams raise; // (one large dab where the view looks: the micro surface leaves its base)
    raise.center = -cameraOn(false).forward(), raise.viewDir = cameraOn(false).forward(), raise.radius = 0.5f, raise.strength = 1.0f;
    CHECK(doc.sculptor.beginStroke(doc.mesh, "Standard"));
    doc.sculptor.dab(doc.mesh, doc.bvh, BrushType::Standard, raise, none);
    doc.sculptor.endStroke();
    size_t apart = 0;
    for (const bool ortho : {false, true}) {
        const Asked q = asked(ortho);
        strokeBothWays(doc, q, ortho ? "parallel, micro level" : "perspective, micro level");
        glm::vec3 origin, dir;
        q.from.camera.screenRay(601.3f, 447.7f, q.from.canvas.z, q.from.canvas.w, origin, dir);
        RayHit fine, base;
        CHECK(surfaceRaycast(doc.mesh, doc.bvh, origin, dir, fine) && doc.bvh.raycast(doc.mesh, origin, dir, base));
        apart += fine.t != base.t;
    }
    CHECK(apart > 0);
}

// Backface culling on, a ray at the outline of a scan: a face turned away and one that looks at the eye lie 0.00005 apart, one float for both, and the pick cast
// again from 0.03 past the first: over the second one and the next, onto a face 15 units farther on.
TEST(dab_pick_takes_the_first_face_that_looks_at_the_eye) {
    const glm::vec3 origin(-0x1.ad29fap+10f, -0x1.41d45ep+11f, 0x1.322ab4p+10f), dir(0x1.2e4b18p-1f, 0x1.9d39acp-1f, -0x1.615218p-8f);
    const std::vector<glm::vec3> corners = { // (in the scan's order: at one distance the lower number wins)
        {0x1.099896p+7f, -0x1.1153d2p+5f, 0x1.2f46eap+10f}, {0x1.16bba4p+7f, -0x1.715eb8p+5f, 0x1.2d0014p+10f}, {0x1.0d3beap+7f, -0x1.29f804p+5f, 0x1.2ea3p+10f},
        {0x1.114232p+7f, -0x1.443014p+5f, 0x1.2df728p+10f}, {0x1.1f8792p+7f, -0x1.a39a9p+5f, 0x1.2bb858p+10f}, {0x1.0835dep+7f, -0x1.f5a492p+4f, 0x1.2fa798p+10f},
        {0x1.1f8792p+7f, -0x1.a39a9p+5f, 0x1.2bb858p+10f}, {0x1.156d42p+7f, -0x1.5e2312p+5f, 0x1.2d4d46p+10f}, {0x1.0835dep+7f, -0x1.f5a492p+4f, 0x1.2fa798p+10f},
        {0x1.01c324p+7f, -0x1.ae77c8p+5f, 0x1.2dbd1ap+10f}, {0x1.0d03a6p+7f, -0x1.f7225ep+5f, 0x1.2bfd7ap+10f}, {0x1.f62b22p+6f, -0x1.7c3f54p+5f, 0x1.2eeee2p+10f},
        {0x1.01c324p+7f, -0x1.ae77c8p+5f, 0x1.2dbd1ap+10f}, {0x1.f62b22p+6f, -0x1.7c3f54p+5f, 0x1.2eeee2p+10f}, {0x1.f4cafcp+6f, -0x1.7715d8p+5f, 0x1.2f0ee6p+10f},
        {0x1.f749c4p+6f, -0x1.82ebaap+5f, 0x1.2eca4cp+10f}, {0x1.01c324p+7f, -0x1.ae77c8p+5f, 0x1.2dbd1ap+10f}, {0x1.f4cafcp+6f, -0x1.7715d8p+5f, 0x1.2f0ee6p+10f},
    };
    Mesh m;
    m.positions = corners;
    for (uint32_t i = 0; i < uint32_t(corners.size()); i += 3) m.triangles.push_back({i, i + 1, i + 2});
    m.recomputeAllNormals();
    BVH bvh;
    bvh.build(m);
    RayHit any, front;
    CHECK(surfaceRaycast(m, bvh, origin, dir, any) && surfaceRaycast(m, bvh, origin, dir, front, true));
    std::printf("  any face: number %u at %.4f, face x ray %+.2f; one that looks at the eye: number %u at %.4f, face x ray %+.2f\n", any.triangle, any.t, glm::dot(any.normal, dir), front.triangle, front.t, glm::dot(front.normal, dir));
    CHECK(glm::dot(any.normal, dir) > 0.0f && glm::dot(front.normal, dir) < 0.0f);
    CHECK(std::abs(any.t - 3124.798f) < 0.01f && std::abs(front.t - 3124.798f) < 0.01f);
}

namespace {

// The judge of the search with frontOnly: every face one by one, no tree. The nearest that doesn't look away; at one distance the lower number.
struct Judged {
    bool met = false;
    float t = std::numeric_limits<float>::max();
    uint32_t face = 0;
    void ask(uint32_t number, const glm::vec3& o, const glm::vec3& d, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
        const glm::vec3 n = glm::cross(b - a, c - a);
        RayTriangleHit at;
        if (n.x * d.x + n.y * d.y + n.z * d.z > 0.0f || !rayTriangle(o, d, a, b, c, at) || at.t <= 0.0f || at.t >= t) return;
        met = true, t = at.t, face = number;
    }
};

struct Rays { // from every side at a ball of radius 1, every fourth nearly along its surface
    float dip = 0.02f; // (how far those dip into it at least: a coarse ball's flat faces lie below it, and a ray that dips less passes over them)
    uint32_t seed = 4711;
    int k = 0;
    float one() { return seed = seed * 1664525u + 1013904223u, float(seed >> 8) / float(1u << 24); }
    glm::vec3 any() { const float x = one(), y = one(), z = one(); return glm::vec3(x, y, z) - 0.5f; }
    void next(glm::vec3& origin, glm::vec3& dir) {
        const glm::vec3 on = glm::normalize(any());
        const glm::vec3 to = any();
        dir = k++ % 4 == 3 ? glm::normalize(glm::normalize(glm::cross(on, to)) - on * (dip + 0.1f * one())) : glm::normalize(to - on * 1.5f);
        origin = on - dir * 3.0f;
    }
};

} // namespace

TEST(dab_pick_front_search_finds_what_a_loop_over_every_face_finds) {
    Mesh m = openBall();
    std::vector<glm::uvec3> both; // (every third face twice, turned round first: two at one distance, and the lower number looks the other way)
    for (size_t i = 0; i < m.triangles.size(); ++i) {
        const glm::uvec3 t = m.triangles[i];
        if (i % 3 == 0) both.push_back({t.x, t.z, t.y});
        both.push_back(t);
    }
    m.triangles = std::move(both);
    m.recomputeAllNormals();
    BVH bvh;
    bvh.build(m);
    Rays rays;
    size_t met = 0, none = 0, away = 0, other = 0;
    for (int i = 0; i < 1500; ++i) {
        glm::vec3 o, d;
        rays.next(o, d);
        Judged judge;
        for (uint32_t t = 0; t < uint32_t(m.triangles.size()); ++t) judge.ask(t, o, d, m.positions[m.triangles[t].x], m.positions[m.triangles[t].y], m.positions[m.triangles[t].z]);
        RayHit front, any;
        const bool found = bvh.raycast(m, o, d, front, true);
        other += found != judge.met || (found && (front.triangle != judge.face || !sameBits(front.t, judge.t)));
        met += judge.met, none += !judge.met;
        away += judge.met && bvh.raycast(m, o, d, any) && any.triangle != judge.face;
    }
    std::printf("  %zu rays meet a face that looks at the eye, %zu none; before it %zu meet one turned away; %zu other than the loop\n", met, none, away, other);
    CHECK(other == 0);
    CHECK(met > 500 && away > 200);
}

namespace {

// `open`: only the ball's upper half, so that many a ray meets no base face that looks at the eye, and still a micro face that does.
void microFrontSearch(bool open) {
    Mesh ball = makeIcosphere(2, 1.0f);
    for (glm::uvec3& t : ball.triangles) std::swap(t.y, t.z); // (inside out: the near side looks away from the eye)
    if (open) std::erase_if(ball.triangles, [&](const glm::uvec3& t) { return ball.positions[t.x].y + ball.positions[t.y].y + ball.positions[t.z].y < 0.0f; });
    ball.rebuildTopology(); // (else its lists still name the triangles just taken away, and microDivide reads past the end of those left)
    ball.recomputeAllNormals();
    Document doc = test::makeDoc(ball);
    std::string err;
    CHECK(microDivide(doc.mesh, 3, err));
    microNoise(doc.mesh, 0.04f, 9.0f, 5); // (bumps steep enough that a micro face looks at the eye where its base face doesn't)
    const Mesh& m = doc.mesh;
    const MicroMesh& mm = *m.micro;
    const uint32_t n = mm.n;
    std::vector<glm::vec3> all(size_t(mm.baseTriangles) * mm.samples);
    for (uint32_t tri = 0; tri < mm.baseTriangles; ++tri)
        for (uint32_t j = 0; j <= n; ++j)
            for (uint32_t i = 0; i + j <= n; ++i) all[size_t(tri) * mm.samples + MicroMesh::index(i, j, n)] = microPoint(m, tri, i, j);
    Rays rays;
    rays.dip = 0.15f; // (320 base faces)
    size_t met = 0, other = 0, away = 0, onTurnedBase = 0, under = 0, alone = 0;
    for (int k = 0; k < (open ? 2400 : 600); ++k) { // (one in a hundred of the open one is of that kind)
        glm::vec3 o, d;
        rays.next(o, d);
        Judged judge;
        for (uint32_t tri = 0; tri < mm.baseTriangles; ++tri) {
            const glm::vec3* P = all.data() + size_t(tri) * mm.samples;
            for (uint32_t j = 0; j < n; ++j)
                for (uint32_t i = 0; i + j < n; ++i) {
                    const glm::vec3 &a = P[MicroMesh::index(i, j, n)], &b = P[MicroMesh::index(i + 1, j, n)], &c = P[MicroMesh::index(i, j + 1, n)];
                    judge.ask(tri, o, d, a, b, c);
                    if (i + j + 1 < n) judge.ask(tri, o, d, b, P[MicroMesh::index(i + 1, j + 1, n)], c);
                }
        }
        RayHit base, front, any;
        if (!doc.bvh.raycast(m, o, d, base)) continue; // (beside the base: picks on a micro level start from a base hit)
        const bool found = surfaceRaycast(m, doc.bvh, o, d, front, true);
        if (!judge.met) { // (no micro face looks at the eye: nothing, or the point under a base face that does)
            under += found, other += found && !doc.bvh.raycast(m, o, d, base, true);
            continue;
        }
        alone += !doc.bvh.raycast(m, o, d, base, true);
        ++met, other += !found || front.triangle != judge.face || std::abs(front.t - judge.t) > 1e-5f * judge.t || glm::dot(front.normal, d) > 0.0f;
        away += surfaceRaycast(m, doc.bvh, o, d, any) && glm::dot(any.normal, d) > 0.0f;
        const glm::uvec3 t = m.triangles[judge.face];
        onTurnedBase += glm::dot(glm::cross(m.positions[t.y] - m.positions[t.x], m.positions[t.z] - m.positions[t.x]), d) > 0.0f;
    }
    std::printf("  %s: %zu rays meet a micro face that looks at the eye, %zu of them where the base face looks away, %zu with no base face that looks at the eye; before it %zu meet one turned away; %zu under a base face only; %zu other than the loop\n", open ? "half a ball" : "a ball", met, onTurnedBase, alone, away, under, other);
    CHECK(other == 0);
    CHECK(met > (open ? 100u : 200u) && away > (open ? 50u : 100u) && onTurnedBase > 10);
    CHECK(!open || alone > 10);
}

} // namespace

TEST(dab_pick_front_search_on_a_micro_level_finds_what_a_loop_over_every_micro_face_finds) {
    microFrontSearch(false);
    microFrontSearch(true);
}
