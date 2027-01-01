// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Ring guides (core/RingGuides.h): a ring wraps the limb it was asked for and only that one, square to it whatever the
// surface normal says; rows are evenly spaced; and Quad Remesh puts a closed edge loop on each.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Commands.h"
#include "core/QRemeshGuides.h"
#include "core/RingGuides.h"
#include "core/Symmetry.h"

#include <cmath>
#include <map>
#include <set>

using namespace sf;

namespace {

constexpr float kPi = 3.14159265f;

// Adds a closed tube from `a` to `b`, radius ra to rb, its ends drawn to a point.
void addLimb(Mesh& m, glm::vec3 a, glm::vec3 b, float ra, float rb, int around = 48, int along = 60) {
    const glm::vec3 d = glm::normalize(b - a);
    const glm::vec3 u = glm::normalize(glm::cross(d, std::abs(d.y) < 0.9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0)));
    const glm::vec3 v = glm::cross(d, u);
    const uint32_t base = uint32_t(m.positions.size());
    for (int i = 0; i <= along; ++i)
        for (int k = 0; k < around; ++k) {
            const float t = float(i) / float(along), phi = 2.0f * kPi * float(k) / float(around);
            m.positions.push_back(glm::mix(a, b, t) + glm::mix(ra, rb, t) * (std::cos(phi) * u + std::sin(phi) * v));
        }
    const uint32_t tipA = uint32_t(m.positions.size()), tipB = tipA + 1;
    m.positions.push_back(a);
    m.positions.push_back(b);
    auto at = [&](int i, int k) { return base + uint32_t(i * around + k % around); };
    for (int k = 0; k < around; ++k) {
        for (int i = 0; i < along; ++i) {
            m.triangles.push_back({at(i, k), at(i, k + 1), at(i + 1, k + 1)});
            m.triangles.push_back({at(i, k), at(i + 1, k + 1), at(i + 1, k)});
        }
        m.triangles.push_back({tipA, at(0, k + 1), at(0, k)});
        m.triangles.push_back({tipB, at(along, k), at(along, k + 1)});
    }
}

struct Scene {
    Mesh mesh;
    BVH bvh;
    void finish() {
        mesh.rebuildTopology();
        mesh.recomputeAllNormals();
        bvh.build(mesh);
    }
};

float degreesOff(glm::vec3 a, glm::vec3 b) {
    return std::acos(std::min(1.0f, std::abs(glm::dot(glm::normalize(a), glm::normalize(b))))) * 180.0f / kPi;
}

} // namespace

TEST(ring_guides_square_to_a_tilted_limb) {
    Scene s;
    const glm::vec3 a(-1.0f, -0.5f, 0.2f), b(1.0f, 0.8f, -0.4f), d = glm::normalize(b - a);
    addLimb(s.mesh, a, b, 0.2f, 0.2f);
    s.finish();
    const glm::vec3 side = glm::normalize(glm::cross(d, glm::vec3(0, 0, 1)));
    SurfaceRing r;
    CHECK(ringAround(s.mesh, s.bvh, glm::mix(a, b, 0.4f) + 0.2f * side, r));
    CHECK(degreesOff(r.normal, d) < 1.5f);
    CHECK(std::abs(r.length - 2.0f * kPi * 0.2f) < 0.02f);
    CHECK(glm::length(r.centre - glm::mix(a, b, 0.4f)) < 0.01f);
}

TEST(ring_guides_square_to_a_tapered_limb) { // where the surface normal is not square to the limb
    Scene s;
    addLimb(s.mesh, {0, -1, 0}, {0, 1, 0}, 0.5f, 0.15f);
    s.finish();
    SurfaceRing r;
    CHECK(ringAround(s.mesh, s.bvh, {0.325f, 0.0f, 0.0f}, r));
    CHECK(degreesOff(r.normal, {0, 1, 0}) < 2.0f);
    CHECK(std::abs(r.length - 2.0f * kPi * 0.325f) < 0.05f);
}

TEST(ring_guides_stay_on_their_own_limb) { // the plane also cuts the other leg
    Scene s;
    addLimb(s.mesh, {-0.3f, -1, 0}, {-0.3f, 1, 0}, 0.2f, 0.2f);
    addLimb(s.mesh, {0.3f, -1, 0}, {0.3f, 1, 0}, 0.2f, 0.2f);
    s.finish();
    SurfaceRing r;
    CHECK(ringThrough(s.mesh, s.bvh, {-0.3f, 0.1f, 0.2f}, {0, 1, 0}, r));
    for (const glm::vec3& p : r.points) CHECK(p.x < 0.0f);
    // A tilted stroke gives a tilted ring: longer, and in the plane asked for.
    SurfaceRing t;
    const glm::vec3 n = glm::normalize(glm::vec3(0.5f, 1, 0));
    CHECK(ringThrough(s.mesh, s.bvh, {-0.3f, 0.1f, 0.2f}, n, t));
    CHECK(t.length > r.length * 1.03f);
    for (const glm::vec3& p : t.points) CHECK(std::abs(glm::dot(p - glm::vec3(-0.3f, 0.1f, 0.2f), n)) < 1e-3f);
}

TEST(ring_guides_tip_with_the_near_edge) {
    Scene s;
    addLimb(s.mesh, {-0.3f, -1, 0}, {-0.3f, 1, 0}, 0.2f, 0.2f, 96, 120);
    addLimb(s.mesh, {0.3f, -1, 0}, {0.3f, 1, 0}, 0.2f, 0.2f);
    s.finish();
    SurfaceRing r, t;
    CHECK(ringAround(s.mesh, s.bvh, {-0.3f, 0.0f, 0.2f}, r));
    const glm::vec3 view(0, 0, -1); // from the front
    const float up = r.normal.y > 0.0f ? 1.0f : -1.0f;
    for (float move : {-0.2f, -0.05f, 0.1f, 0.2f}) {
        CHECK(ringTipped(s.mesh, s.bvh, r, view, move * up, t));
        for (const glm::vec3& p : t.points) {
            CHECK(p.x < 0.0f);                                  // the same leg
            CHECK(std::abs(p.y - move * p.z / 0.2f) < 0.01f);   // near edge by `move`, far edge the other way, level across
        }
    }
    // Pulled right off the limb it stops at 75 degrees, and nothing tips when looking down the limb.
    CHECK(ringTipped(s.mesh, s.bvh, r, view, 50.0f, t));
    CHECK(degreesOff(t.normal, {0, 1, 0}) > 74.0f && degreesOff(t.normal, {0, 1, 0}) < 76.0f);
    CHECK(!ringTipped(s.mesh, s.bvh, r, {0, -1, 0}, 0.1f, t));
    CHECK(!ringTipped(s.mesh, s.bvh, SurfaceRing{}, view, 0.1f, t));
}

TEST(ring_guides_open_holes_and_bad_input) {
    Scene s;
    addLimb(s.mesh, {0, -1, 0}, {0, 1, 0}, 0.2f, 0.2f);
    // A slit down the whole limb: no ring closes.
    std::erase_if(s.mesh.triangles, [&](const glm::uvec3& t) {
        const glm::vec3 c = (s.mesh.positions[t.x] + s.mesh.positions[t.y] + s.mesh.positions[t.z]) / 3.0f;
        return c.x > 0.18f && std::abs(c.z) < 0.03f;
    });
    s.finish();
    SurfaceRing r;
    CHECK(!ringThrough(s.mesh, s.bvh, {-0.2f, 0, 0}, {0, 1, 0}, r));
    CHECK(!ringThrough(s.mesh, s.bvh, {-0.2f, 0, 0}, {0, 0, 0}, r));
    CHECK(!ringThrough(s.mesh, s.bvh, {NAN, 0, 0}, {0, 1, 0}, r));
    CHECK(!ringAround(s.mesh, s.bvh, {50, 0, 0}, r));
    CHECK(ringsAlong(s.mesh, s.bvh, {}, 5).empty());
}

TEST(ring_guides_row_is_even_and_one_stroke) {
    Scene s;
    addLimb(s.mesh, {0.6f, -1, 0}, {0.6f, 1, 0}, 0.25f, 0.15f);
    addLimb(s.mesh, {-0.6f, -1, 0}, {-0.6f, 1, 0}, 0.25f, 0.15f);
    s.finish();
    std::vector<glm::vec3> path;
    for (int i = 0; i <= 40; ++i) {
        const float t = 0.2f + 0.6f * float(i) / 40.0f;
        path.push_back({0.6f, -1.0f + 2.0f * t, 0.25f - 0.1f * t});
    }
    const std::vector<SurfaceRing> rings = ringsAlong(s.mesh, s.bvh, path, 5);
    CHECK(rings.size() == 5);
    for (size_t i = 0; i < rings.size(); ++i) {
        CHECK(degreesOff(rings[i].normal, {0, 1, 0}) < 2.0f);
        CHECK(std::abs(rings[i].centre.y - (-0.6f + 0.3f * float(i))) < 0.02f);
    }
    std::vector<QRemeshGuide> guides;
    CHECK(addRingGuides(guides, s.mesh, s.bvh, rings, Symmetry{true, false, false}) == 10);
    CHECK(guides.size() == 10);
    for (const QRemeshGuide& g : guides) CHECK(g.closed && g.stroke == guides.front().stroke);
    CHECK(deleteLastQRemeshGuide(guides) && guides.empty()); // the row goes as one
}

TEST(ring_guides_close_round_a_finger_of_a_big_figure) { // 2% of the model's size across
    Scene s;
    addLimb(s.mesh, {0, -5, 0}, {0, 5, 0}, 1.0f, 1.0f);
    addLimb(s.mesh, {3, 0, 0}, {4, 0, 0}, 0.06f, 0.05f, 16, 30);
    s.finish();
    SurfaceRing r;
    CHECK(ringAround(s.mesh, s.bvh, {3.5f, 0.055f, 0}, r));
    std::vector<QRemeshGuide> guides;
    CHECK(addRingGuides(guides, s.mesh, s.bvh, {r}, Symmetry{false, false, false}) == 1);
    CHECK(guides.front().closed);
}

TEST(ring_guides_quad_remesh_puts_loops_on_them) {
    Document doc;
    addLimb(doc.mesh, {0, -1, 0}, {0, 1, 0}, 0.3f, 0.2f, 64, 80);
    doc.mesh.rebuildTopology();
    doc.mesh.recomputeAllNormals();
    doc.bvh.build(doc.mesh);
    CommandRegistry reg;
    auto run = [&](const std::string& name, const Args& a) { return reg.execute(doc, name, a); };
    CHECK(run("qremesh_guide_ring", {{"at", std::string("0.27,-0.4,0")}, {"to", std::string("0.23,0.4,0")}, {"count", 3.0}}).ok);
    CHECK(doc.qremeshGuides.size() == 3);
    CHECK(!run("qremesh_guide_ring", {{"at", std::string("9,9,9")}}).ok);
    const std::vector<QRemeshGuide> guides = doc.qremeshGuides;
    const CommandResult res = run("qremesh", {{"target", 1500.0}});
    CHECK(res.ok);
    CHECK(doc.mesh.quadPartners.size() > 0);
    // Round each ring's height there is a closed run of polygon edges.
    double len = 0.0;
    size_t n = 0;
    std::set<std::pair<uint32_t, uint32_t>> edges;
    for (uint32_t t = 0; t < doc.mesh.triangleCount(); ++t) {
        glm::uvec4 f;
        const int k = doc.mesh.exportFace(t, f);
        for (int i = 0; i < k; ++i) edges.insert({std::min(f[i], f[(i + 1) % k]), std::max(f[i], f[(i + 1) % k])});
    }
    for (auto [a, b] : edges) len += glm::length(doc.mesh.positions[a] - doc.mesh.positions[b]), ++n;
    const float edge = float(len / double(n));
    for (const QRemeshGuide& g : guides) {
        float y = 0.0f;
        for (const glm::vec3& p : g.points) y += p.y / float(g.points.size());
        std::map<uint32_t, int> degree;
        for (auto [a, b] : edges)
            if (std::abs(doc.mesh.positions[a].y - y) < 0.3f * edge && std::abs(doc.mesh.positions[b].y - y) < 0.3f * edge) ++degree[a], ++degree[b];
        size_t two = 0;
        for (auto [v, d] : degree) two += d == 2;
        std::printf("  ring at y %.2f: %zu vertices on it, %zu joined on both sides (edge %.3f); %s\n", double(y), degree.size(), two,
                    double(edge), res.message.c_str());
        CHECK(degree.size() >= 10 && two == degree.size());
    }
}
