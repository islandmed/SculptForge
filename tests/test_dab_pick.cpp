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
#include "core/Stroke.h"
#include "render/Camera.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace sf;

namespace {

// App::frontRaycast as it was.
bool oldFrontRaycast(const Document& doc, bool backfaceCulling, const glm::vec3& origin, const glm::vec3& dir, RayHit& hit) {
    if (!surfaceRaycast(doc.mesh, doc.bvh, origin, dir, hit)) return false;
    if (!backfaceCulling) return true;
    glm::vec3 o = origin;
    for (int i = 0; i < 16 && glm::dot(hit.normal, dir) > 0.0f; ++i) {
        const glm::vec3 d = glm::normalize(dir);
        o = hit.position + d * std::max(1e-6f, 1e-5f * glm::distance(origin, hit.position));
        if (!surfaceRaycast(doc.mesh, doc.bvh, o, dir, hit)) return false;
    }
    return glm::dot(hit.normal, dir) <= 0.0f;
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
        const auto surface = [&](const glm::vec3& o, const glm::vec3& d, RayHit& h) { return surfaceRaycast(doc.mesh, doc.bvh, o, d, h); };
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
        s.ring += hb && !castFront(surface, origin, dir, q.from.culling, straight);
        s.turnedAway += surface(origin, dir, first) && glm::dot(first.normal, dir) > 0.0f;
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
