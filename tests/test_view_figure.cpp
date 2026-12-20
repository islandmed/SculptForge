// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The View Figure's shapes (core/ViewFigure.h): the built-in skull, and any model decimated to a bounded size and fitted
// to the figure's radius.
#include "TestHarness.h"

#include "core/Benchmark.h"
#include "core/Primitives.h"
#include "core/ViewFigure.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

using namespace sf;

namespace {
float reach(const Mesh& m) {
    float r = 0.0f;
    for (const glm::vec3& p : m.positions) r = std::max(r, glm::length(p));
    return r;
}
bool allFinite(const Mesh& m) {
    for (const glm::vec3& p : m.positions)
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return false;
    return true;
}
bool indicesInRange(const Mesh& m) {
    for (const glm::uvec3& t : m.triangles)
        for (int c = 0; c < 3; ++c)
            if (t[c] >= m.positions.size()) return false;
    return true;
}
} // namespace

// A baked figure is sound: within the triangle bound, normals, finite, indices in range, inside a sphere a little wider than the
// figure's radius (the anvil's horn may pass it), and filling a good part of it.
static void checkBaked(const Mesh& m) {
    CHECK(!m.triangles.empty() && m.triangles.size() <= kViewFigureTriangles);
    CHECK(m.normals.size() == m.positions.size());
    CHECK(allFinite(m) && indicesInRange(m));
    CHECK(reach(m) <= 1.12f * kViewFigureRadius);
    CHECK(reach(m) > 0.8f * kViewFigureRadius);
}

TEST(view_figure_baked_figures_are_sound_and_different) {
    const Mesh head = makeViewFigureHead(), skull = makeViewFigureSkull(), anvil = makeViewFigureAnvil(), planar = makeViewFigurePlanar();
    for (const Mesh* m : {&head, &skull, &anvil, &planar}) checkBaked(*m);
    CHECK(head.positions != skull.positions);
    CHECK(head.positions != planar.positions);
    CHECK(planar.triangles.size() < 600); // a few hundred flat planes
    CHECK(skull.triangles.size() < 600); // the skull is made of big flat planes
}

TEST(view_figure_custom_mesh_decimation_bound) {
    // A dense model comes out within the bound, centred, fitted to the figure's radius, and still a closed-looking shape.
    Mesh big = makeIcosphere(6, 40.0f); // 81920 triangles, far from the origin's scale
    for (glm::vec3& p : big.positions) p += glm::vec3(100.0f, -20.0f, 5.0f);
    const Mesh fig = makeViewFigureFromMesh(big);
    CHECK(!fig.triangles.empty());
    CHECK(fig.triangles.size() <= kViewFigureTriangles);
    CHECK(fig.triangles.size() > kViewFigureTriangles / 4); // not collapsed to nothing
    CHECK(allFinite(fig) && indicesInRange(fig));
    CHECK(fig.normals.size() == fig.positions.size());
    CHECK(std::abs(reach(fig) - kViewFigureRadius * 0.96f) < 0.02f);
    glm::vec3 mean(0.0f);
    for (const glm::vec3& p : fig.positions) mean += p;
    mean /= float(fig.positions.size());
    CHECK(glm::length(mean) < 0.1f);

    // A model past the clustering threshold (hundreds of thousands of triangles) also lands within the bound.
    Mesh huge = makeIcosphere(8, 3.0f); // 1.3M triangles
    const Mesh fig2 = makeViewFigureFromMesh(huge);
    CHECK(!fig2.triangles.empty() && fig2.triangles.size() <= kViewFigureTriangles);
    CHECK(allFinite(fig2) && indicesInRange(fig2));
    CHECK(std::abs(reach(fig2) - kViewFigureRadius * 0.96f) < 0.05f);

    // A small model is kept as it is (only centred and scaled).
    const Mesh small = makeIcosphere(2, 1.0f);
    const Mesh fig3 = makeViewFigureFromMesh(small);
    CHECK(fig3.triangles.size() == small.triangles.size());
}

TEST(view_figure_custom_mesh_degenerate_sources) {
    CHECK(makeViewFigureFromMesh(Mesh()).triangles.empty());
    Mesh dot; // every vertex in one place: nothing to fit
    dot.positions = {glm::vec3(1.0f), glm::vec3(1.0f), glm::vec3(1.0f)};
    dot.triangles = {glm::uvec3(0, 1, 2)};
    CHECK(makeViewFigureFromMesh(dot).triangles.empty());
}

TEST(view_figure_head_faces_front) {
    // The face is +z and y up: the point farthest toward the viewer is the nose (near the middle, not high, not low), the
    // figure from the front is taller than wide, and it is roughly symmetric left to right.
    for (const Mesh& head : {makeViewFigureHead(), makeViewFigurePlanar()}) {
        size_t front = 0;
        float minX = 10.0f, maxX = -10.0f, minY = 10.0f, maxY = -10.0f;
        for (size_t i = 0; i < head.positions.size(); ++i) {
            const glm::vec3& p = head.positions[i];
            if (p.z > head.positions[front].z) front = i;
            minX = std::min(minX, p.x); maxX = std::max(maxX, p.x);
            minY = std::min(minY, p.y); maxY = std::max(maxY, p.y);
        }
        const glm::vec3 nose = head.positions[front];
        CHECK(std::abs(nose.x) < 0.2f * (maxX - minX));
        CHECK(nose.y > minY + 0.25f * (maxY - minY) && nose.y < minY + 0.8f * (maxY - minY));
        CHECK(maxY - minY > 1.1f * (maxX - minX));
        CHECK(std::abs(minX + maxX) < 0.12f * (maxX - minX));
    }
}

TEST(view_figure_anvil_shape) {
    // Long and low, with the horn (the far thin end) turned toward the viewer and a little to the right: the vertex farthest
    // from the centre is the horn's tip, at +z and +x.
    const Mesh anvil = makeViewFigureAnvil();
    float minX = 10.0f, maxX = -10.0f, minY = 10.0f, maxY = -10.0f;
    size_t tip = 0;
    for (size_t i = 0; i < anvil.positions.size(); ++i) {
        const glm::vec3& p = anvil.positions[i];
        if (glm::length(p) > glm::length(anvil.positions[tip])) tip = i;
        minX = std::min(minX, p.x); maxX = std::max(maxX, p.x);
        minY = std::min(minY, p.y); maxY = std::max(maxY, p.y);
    }
    CHECK((maxX - minX) > 1.3f * (maxY - minY));
    CHECK(anvil.positions[tip].z > 0.2f && anvil.positions[tip].x > 0.2f);
}

TEST(view_figure_light_is_directional_and_never_flat) {
    // Facing the light is brighter than facing away; the rim adds light at the grazing edge; never black, never white.
    const float lit = viewFigureLight(glm::normalize(glm::vec3(-0.5f, 0.7f, 0.52f)));
    const float away = viewFigureLight(glm::normalize(glm::vec3(0.6f, -0.6f, 0.3f)));
    const float flat = viewFigureLight(glm::vec3(0.0f, 0.0f, 1.0f));
    const float grazing = viewFigureLight(glm::normalize(glm::vec3(0.6f, -0.6f, 0.0f)));
    const float down = viewFigureLight(glm::normalize(glm::vec3(0.0f, -1.0f, 0.5f)));
    const float up = viewFigureLight(glm::normalize(glm::vec3(0.5f, 1.0f, 0.5f))); // (away from the key sideways, but facing up)
    CHECK(lit > flat + 0.08f);
    CHECK(flat > away);
    CHECK(grazing > away); // the rim: the edge facing away from the light still separates from the background
    CHECK(up > down);      // planes facing the ground are the darkest
    float lo = 1.0f, hi = 0.0f;
    for (float yaw = 0.0f; yaw < 6.28f; yaw += 0.3f)
        for (float pitch = -1.5f; pitch <= 1.5f; pitch += 0.3f) {
            const float v = viewFigureLight(glm::vec3(std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw)));
            CHECK(std::isfinite(v) && v >= 0.0f && v <= 1.0f);
            lo = std::min(lo, v); hi = std::max(hi, v);
        }
    CHECK(lo >= 0.04f);
    CHECK(hi - lo > 0.6f); // value contrast enough to read form at a glance
    CHECK(std::isfinite(viewFigureLight(glm::vec3(0.0f)))); // a zero normal does not blow up
}

TEST(view_figure_look_finds_hollows) {
    // A dent in a sphere is a hollow; the far side is not; empty meshes do not crash.
    Mesh m = makeIcosphere(4, 1.0f);
    for (glm::vec3& p : m.positions)
        if (glm::length(p - glm::vec3(0.0f, 0.0f, 1.0f)) < 0.5f) p *= 0.65f;
    m.recomputeAllNormals();
    const ViewFigureLook look = makeViewFigureLook(m);
    CHECK(look.cavity.size() == m.positions.size());
    float dent = 0.0f, far = 0.0f;
    for (size_t v = 0; v < m.positions.size(); ++v) {
        CHECK(look.cavity[v] >= 0.0f && look.cavity[v] <= 1.0f);
        if (m.positions[v].z > 0.3f) dent = std::max(dent, look.cavity[v]);
        if (m.positions[v].z < -0.5f) far = std::max(far, look.cavity[v]);
    }
    CHECK(dent > 0.1f);
    CHECK(far < 0.05f);
    CHECK(makeViewFigureLook(Mesh()).cavity.empty());
}

TEST(view_figure_render_shades_a_figure) {
    const Mesh head = makeViewFigureHead();
    const ViewFigureLook look = makeViewFigureLook(head);
    std::vector<uint8_t> a, b;
    renderViewFigure(head, look, glm::mat3(1.0f), 96, a);
    CHECK(a.size() == size_t(96) * 96 * 4);
    auto at = [&](int x, int y, int c) { return a[(size_t(y) * 96 + x) * 4 + size_t(c)]; };
    CHECK(at(0, 0, 3) == 0);   // the corner is empty
    CHECK(at(95, 95, 3) == 0);
    CHECK(at(48, 40, 3) == 255); // the face is solid
    int lo = 255, hi = 0, opaque = 0;
    for (int y = 0; y < 96; ++y)
        for (int x = 0; x < 96; ++x)
            if (at(x, y, 3) == 255) { ++opaque; lo = std::min(lo, int(at(x, y, 0))); hi = std::max(hi, int(at(x, y, 0))); }
    CHECK(opaque > 96 * 96 / 5);  // a figure of some size
    CHECK(opaque < 96 * 96 * 3 / 4);
    CHECK(hi - lo > 90);          // value contrast within the figure
    // Turned to its back it is a different picture; a dark outline rings the silhouette (partly covered edge pixels exist).
    const glm::mat3 back(glm::rotate(glm::mat4(1.0f), glm::pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f)));
    renderViewFigure(head, look, back, 96, b);
    CHECK(a != b);
    int ring = 0;
    for (int y = 0; y < 96; ++y)
        for (int x = 0; x < 96; ++x) {
            const uint8_t* px = &a[(size_t(y) * 96 + size_t(x)) * 4];
            if (px[3] > 40 && px[3] < 255 && px[0] < 60) ++ring;
        }
    CHECK(ring > 40);
    // Nothing to draw: a transparent image of the right size.
    renderViewFigure(Mesh(), ViewFigureLook(), glm::mat3(1.0f), 32, a);
    CHECK(a.size() == size_t(32) * 32 * 4);
    CHECK(std::all_of(a.begin(), a.end(), [](uint8_t v) { return v == 0; }));
}

TEST(view_figure_quick_render_is_the_same_figure) {
    // The quick picture (2 samples a side, drawn while the view turns) shows the same figure as the full one (3): the same
    // silhouette within an edge pixel and about the same shading, so the redraw at rest does not look like a pop.
    const Mesh head = makeViewFigureHead();
    const ViewFigureLook look = makeViewFigureLook(head);
    const glm::mat3 turned(glm::rotate(glm::mat4(1.0f), 0.6f, glm::vec3(0.0f, 1.0f, 0.0f)));
    std::vector<uint8_t> full, quick, one;
    renderViewFigure(head, look, turned, 160, full, 3);
    renderViewFigure(head, look, turned, 160, quick, 2);
    renderViewFigure(head, look, turned, 160, one, 1);
    CHECK(full.size() == quick.size());
    CHECK(full.size() == one.size());
    auto meanDiff = [&](const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
        double d = 0.0;
        for (size_t i = 0; i < a.size(); ++i) d += std::abs(int(a[i]) - int(b[i]));
        return d / double(a.size());
    };
    CHECK(meanDiff(full, quick) < 2.0);
    CHECK(meanDiff(full, one) < 6.0);
    CHECK(full != quick); // (they are different pictures: the quick one is a cheaper one)
}

TEST(view_figure_outline_is_the_same_at_every_width) {
    // The outline ring is a box grown from the silhouette: a wide ring (a big figure) is the same shape as a narrow one,
    // only wider. Every opaque pixel's neighbour within the ring width is inked: no pixel inside the ring is left empty.
    const Mesh head = makeViewFigureHead();
    const ViewFigureLook look = makeViewFigureLook(head);
    std::vector<uint8_t> a;
    for (int size : {64, 240, 480}) {
        renderViewFigure(head, look, glm::mat3(1.0f), size, a, 2);
        CHECK(a.size() == size_t(size) * size * 4);
        int rowFirst = -1, rowLast = -1;
        const int y = size / 2;
        for (int x = 0; x < size; ++x)
            if (a[(size_t(y) * size + x) * 4 + 3] > 0) { if (rowFirst < 0) rowFirst = x; rowLast = x; }
        CHECK(rowFirst > 0);                 // the ring stays inside the image
        CHECK(rowLast < size - 1);
        CHECK(rowLast - rowFirst > size / 2); // and the figure fills most of it
        for (int x = rowFirst; x <= rowLast; ++x) CHECK(a[(size_t(y) * size + x) * 4 + 3] > 0); // no gap across the middle row
    }
}

TEST(view_figure_is_turned_on_once_for_older_profiles) {
    // Older profiles always wrote showViewFigure, false while it was off by default: no marker = never touched = on.
    CHECK(viewFigureShownAfterLoad(false, true, false, true));   // old profile, saved false
    CHECK(viewFigureShownAfterLoad(false, true, true, true));    // old profile, saved true
    CHECK(viewFigureShownAfterLoad(false, false, false, true));  // old profile without the key
    // After the move (marker written): a hand-hidden figure stays off, a shown one stays on.
    CHECK(!viewFigureShownAfterLoad(true, true, false, true));
    CHECK(viewFigureShownAfterLoad(true, true, true, true));
    CHECK(viewFigureShownAfterLoad(true, false, false, true));   // marker, key missing: the default
}
