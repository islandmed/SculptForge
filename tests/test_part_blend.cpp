// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Blend across Parts (core/PartBlend.h): the seam between two overlapping spheres closes. With Dynamic on the stroke's start
// merges the touched Part into the active one (one undo step) and Smooth rounds the crease; with Dynamic off Smooth fillets
// the active sphere onto the other without merging, moves nothing outside the brush, settles within a stroke, and eases
// further but stays within reach stroke after stroke.
#include "GeomInvariants.h"

#include "core/Commands.h"
#include "core/PartBlend.h"
#include "core/PartBoolean.h"

#include <cmath>
#include <cstdio>

using namespace sf;
using namespace sf::geom;

namespace {

// Body: the unit sphere; Blob: radius 0.6 at x = 1. Their surfaces cross on the ring x = 0.82, radius 0.572: the two
// normals there are 72.6 degrees apart.
constexpr float kSeamX = 0.82f, kSeamR = 0.5724f;

Mesh movedSphere(int level, float radius, const glm::vec3& at) {
    Mesh m = makeIcosphere(level, radius);
    for (glm::vec3& p : m.positions) p += at;
    m.recomputeAllNormals();
    return m;
}

Document twoSpheres(int level, float gap = 0.0f) {
    Document doc = makeDoc(makeIcosphere(level));
    doc.activePartInfo().name = "Body";
    doc.addPart(movedSphere(level, 0.6f, {1.0f + gap, 0.0f, 0.0f}), "Blob", false);
    return doc;
}

glm::vec3 seamPoint(float a) { return {kSeamX, kSeamR * std::cos(a), kSeamR * std::sin(a)}; }

const CommandRegistry& registry() {
    static CommandRegistry r;
    return r;
}

// Smooth dabs around the seam ring (`passes` times round, `count` dabs each), on the active Part.
void smoothAroundSeam(Document& d, float radius, int passes, int count = 48, float strength = 0.5f) {
    d.sculptor.beginStroke(d.mesh, "Smooth");
    DabParams p;
    p.radius = radius, p.strength = strength, p.pressure = 1.0f;
    for (int pass = 0; pass < passes; ++pass)
        for (int i = 0; i < count; ++i) {
            const float a = 6.2831853f * float(i) / float(count);
            const glm::vec3 s = seamPoint(a);
            p.viewDir = -glm::normalize(glm::vec3(0.0f, s.y, s.z) + glm::vec3(0.3f, 0.0f, 0.0f));
            p.center = s;
            d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, Symmetry{false, false, false});
        }
    d.undo.push(d.sculptor.endStroke());
}

// The fillet path: the angle (degrees) between the active sphere's normal and the other surface's, over the active
// vertices just outside the other Part (within `band` of it): 72.6 for the bare crease, near 0 where the active surface
// meets the other tangentially.
struct SeamAngle {
    double mean = 0.0, max = 0.0;
    size_t count = 0;
};
SeamAngle seamAngle(const Mesh& m, const PartBlendField& field, float band) {
    SeamAngle out;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        float d = 0.0f;
        glm::vec3 n(0.0f);
        if (!partBlendDistance(field, m.positions[v], band, d, n) || d <= 0.0f) continue;
        const double a = std::acos(std::clamp(double(glm::dot(m.normals[v], n)), -1.0, 1.0)) * 57.29578;
        out.mean += a;
        out.max = std::max(out.max, a);
        ++out.count;
    }
    if (out.count) out.mean /= double(out.count);
    return out;
}

// The merged path: the sharpest edge (degrees between its two triangles' normals) within `band` of the seam ring.
double sharpestNearSeam(const Mesh& m, float band) {
    auto nearSeam = [&](const glm::vec3& p) {
        return std::abs(p.x - kSeamX) < band && std::abs(std::hypot(p.y, p.z) - kSeamR) < band;
    };
    std::vector<glm::vec3> fn(m.triangleCount());
    for (size_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3 tr = m.triangles[t];
        const glm::vec3 n = glm::cross(m.positions[tr.y] - m.positions[tr.x], m.positions[tr.z] - m.positions[tr.x]);
        fn[t] = glm::length(n) > 0.0f ? glm::normalize(n) : glm::vec3(0.0f);
    }
    std::unordered_map<uint64_t, uint32_t> edges;
    double worst = 0.0;
    for (uint32_t t = 0; t < m.triangleCount(); ++t)
        for (int e = 0; e < 3; ++e) {
            uint32_t a = m.triangles[t][e], b = m.triangles[t][(e + 1) % 3];
            if (a > b) std::swap(a, b);
            const uint64_t key = (uint64_t(a) << 32) | b;
            auto [it, fresh] = edges.emplace(key, t);
            if (fresh || !nearSeam(0.5f * (m.positions[a] + m.positions[b]))) continue;
            if (glm::length(fn[t]) == 0.0f || glm::length(fn[it->second]) == 0.0f) continue;
            worst = std::max(worst, std::acos(std::clamp(double(glm::dot(fn[t], fn[it->second])), -1.0, 1.0)) * 57.29578);
        }
    return worst;
}

} // namespace

// The fillet's shape on its own: two planes at right angles (a floor and a wall) give a circle round (L, L) from the floor
// at the blend width, turning three quarters of the way to the wall (meeting it at 22.5 degrees); past the seam the floor
// carries on into the wall; far points and parallel surfaces stay.
TEST(part_blend_target_quarter_circle) {
    const glm::vec3 up(0, 1, 0), wall(1, 0, 0); // the floor y = 0 (normal up) meets the wall x = 0 (normal +x)
    const float L = 0.2f;
    glm::vec3 t;
    CHECK(!partBlendTarget({0.25f, 0, 0}, up, 0.25f, wall, L, t)); // beyond the width
    CHECK(!partBlendTarget({0.1f, 0, 0}, up, 0.1f, up, L, t));     // parallel surfaces: no seam
    double worstRadius = 0.0;
    float lastX = 1.0f;
    for (float x = 0.19f; x > 0.0f; x -= 0.01f) {
        CHECK(partBlendTarget({x, 0, 0}, up, x, wall, L, t));
        worstRadius = std::max(worstRadius, std::abs(double(glm::distance(t, glm::vec3(L, L, 0))) - L)); // on the circle round (L, L)
        CHECK(t.x > 0.0f && t.y >= -1e-5f && t.x < lastX); // in front of the wall, in order
        lastX = t.x;
    }
    CHECK(worstRadius < 1e-4);
    // At the seam: three quarters round, (L - L sin 67.5, L - L cos 67.5), heading into the wall at 22.5 degrees.
    CHECK(partBlendTarget({1e-5f, 0, 0}, up, 1e-5f, wall, L, t) && glm::distance(t, glm::vec3(L * (1.0f - 0.92388f), L * (1.0f - 0.38268f), 0)) < 1e-3f);
    for (float x = -0.01f; x > -L; x -= 0.01f) { // past the seam: on into the wall
        CHECK(partBlendTarget({x, 0, 0}, up, x, wall, L, t));
        CHECK(t.x < lastX);
        lastX = t.x;
    }
    CHECK(lastX < 0.0f); // (inside the wall by the end)
}

TEST(part_blend_touching_parts) {
    Document d = twoSpheres(4);
    CHECK(partsTouching(d, seamPoint(0.0f), 0.1f) == std::vector<int>{1});
    CHECK(partsTouching(d, {-1.0f, 0.0f, 0.0f}, 0.2f).empty()); // the far side of the Body
    d.parts[1].visible = false;
    CHECK(partsTouching(d, seamPoint(0.0f), 0.1f).empty()); // hidden Parts don't take part
}

// Dynamic on: the stroke's start merges Blob into Body (one undo step), and Smooth with Dynamic closes the seam.
TEST(part_blend_dynamic_merges_and_closes_seam) {
    Document d = twoSpheres(5);
    d.parts[0].litsphere = 3; // (a material of its own: the merged Part keeps it)
    const CommandResult r = blendPartsIntoActive(d, partsTouching(d, seamPoint(0.0f), 0.2f));
    std::printf("  %s\n", r.message.c_str());
    CHECK(r.ok);
    CHECK(d.partCount() == 3 && d.activePart == 2 && d.activePartInfo().name == "Body 2");
    CHECK(d.activePartInfo().litsphere == 3);
    CHECK(!d.parts[0].visible && !d.parts[1].visible && d.parts[2].visible);
    d.syncBvh();
    const double before = sharpestNearSeam(d.mesh, 0.05f);
    d.sculptor.dyntopo.enabled = true;
    smoothAroundSeam(d, 0.2f, 4);
    d.sculptor.dyntopo.enabled = false;
    const double after = sharpestNearSeam(d.mesh, 0.05f);
    std::printf("  merged seam: sharpest edge %.1f -> %.1f degrees, %zu triangles\n", before, after, d.mesh.triangleCount());
    CHECK(before > 60.0);
    CHECK(after < 30.0);
    CHECK(nonFinite(d.mesh) == 0);
    // Undo: the stroke, then the merge (the sources show again).
    CHECK(registry().execute(d, "undo").ok);
    CHECK(registry().execute(d, "undo").ok);
    CHECK(d.partCount() == 2 && d.parts[0].visible && d.parts[1].visible);
}

// Parts the brush touches but that don't cross the active one (apart), or an active Part with a mask: nothing merges.
TEST(part_blend_dynamic_refuses_without_crossing) {
    Document apart = twoSpheres(4, 0.65f); // Blob's surface starts 0.05 past Body's
    const std::vector<int> touched = partsTouching(apart, {1.02f, 0.0f, 0.0f}, 0.2f);
    CHECK(touched == std::vector<int>{1});
    const CommandResult r = blendPartsIntoActive(apart, touched);
    std::printf("  %s\n", r.message.c_str());
    CHECK(!r.ok && apart.partCount() == 2 && apart.parts[1].visible);
    Document masked = twoSpheres(4);
    masked.mesh.mask.assign(masked.mesh.vertexCount(), 0.0f);
    const CommandResult m = blendPartsIntoActive(masked, {1});
    CHECK(!m.ok && masked.partCount() == 2);
}

// Dynamic off: Smooth fillets Body onto Blob. The crease's angle drops; plain Smooth (the switch off) leaves it about as
// it was; nothing outside the brush moves, nothing moves more than the fillet can ask, no NaN or folded faces, and a
// stroke after stroke stays within the blend's reach.
TEST(part_blend_smooth_fillets_without_merging) {
    const int level = 6; // 82k triangles a sphere
    const float radius = 0.2f;
    Document plain = twoSpheres(level);
    Document d = twoSpheres(level);
    auto field = partBlendField(d);
    CHECK(field != nullptr);
    if (!field) return;
    CHECK(partBlendField(d, field) == field); // unchanged Parts: the same field
    const float band = 1.5f * meanEdge(d.mesh);
    const std::vector<glm::vec3> start = d.mesh.positions;
    const SeamAngle before = seamAngle(d.mesh, *field, band);
    smoothAroundSeam(plain, radius, 2);
    d.sculptor.partBlend = field;
    smoothAroundSeam(d, radius, 2);
    const std::vector<glm::vec3> once = d.mesh.positions;
    const SeamAngle plainAfter = seamAngle(plain.mesh, *field, band);
    const SeamAngle after = seamAngle(d.mesh, *field, band);
    std::printf("  seam angle mean/max: bare %.1f/%.1f, plain Smooth %.1f/%.1f, blended %.1f/%.1f (%zu vertices)\n", before.mean,
                before.max, plainAfter.mean, plainAfter.max, after.mean, after.max, after.count);
    CHECK(before.mean > 60.0);
    CHECK(plainAfter.mean > 45.0);
    CHECK(after.count > 100);
    CHECK(after.mean < 0.5 * before.mean);
    CHECK(d.partCount() == 2 && d.parts[1].visible); // not merged
    std::vector<glm::vec3> centers;
    for (int i = 0; i < 48; ++i) centers.push_back(seamPoint(6.2831853f * float(i) / 48.0f));
    CHECK(maxMoveOutside(start, d.mesh, centers, radius) == 0.0f);
    const float worst = maxMove(start, d.mesh);
    std::printf("  largest move %.4f (blend width %.3f)\n", worst, partBlendWidth(radius));
    CHECK(worst < 2.0f * partBlendWidth(radius));
    CHECK(nonFinite(d.mesh) == 0);
    CHECK(invertedFaces(start, d.mesh) == 0);
    // Stroke after stroke over the same ring: each works its targets out afresh from the shape the last one left, so the
    // fillet keeps easing a little, but it stays a clean surface and within the blend's reach of where it began.
    std::vector<glm::vec3> prev = once;
    for (int k = 0; k < 4; ++k) {
        smoothAroundSeam(d, radius, 2);
        std::printf("  stroke %d moves at most %.4f\n", k + 2, maxMove(prev, d.mesh));
        prev = d.mesh.positions;
    }
    const SeamAngle later = seamAngle(d.mesh, *field, band);
    std::printf("  after 5 strokes: seam angle %.1f/%.1f, largest move from the start %.4f\n", later.mean, later.max, maxMove(start, d.mesh));
    CHECK(later.mean < 0.5 * before.mean);
    CHECK(maxMove(start, d.mesh) < 2.0f * partBlendWidth(radius));
    CHECK(maxMoveOutside(start, d.mesh, centers, radius) == 0.0f);
    CHECK(invertedFaces(start, d.mesh) == 0);
    d.sculptor.partBlend = nullptr;
    // The filleted Part is still one clean surface: Dynamic's merge takes it (an exact Union refuses a Part that crosses itself).
    const CommandResult merged = blendPartsIntoActive(d, partsTouching(d, seamPoint(0.0f), radius));
    std::printf("  then merged: %s\n", merged.message.c_str());
    CHECK(merged.ok);
}

// A big brush (the blend 0.2 wide, a third of Blob's radius) the same: the fillet doesn't make the Part cross itself.
TEST(part_blend_big_fillet_still_merges) {
    Document d = twoSpheres(6);
    d.sculptor.partBlend = partBlendField(d);
    smoothAroundSeam(d, 0.4f, 2);
    d.sculptor.partBlend = nullptr;
    const CommandResult merged = blendPartsIntoActive(d, partsTouching(d, seamPoint(0.0f), 0.4f));
    std::printf("  %s\n", merged.message.c_str());
    CHECK(merged.ok);
}

// A cube as the other Part (artist-qa 12-01): its edges and corners are no plane, and neighbouring vertices near one found
// different faces, so the fillet tore the sphere (63 folded edges, slivers). The fillet fades out where the other surface
// bends, so the same strokes leave no fold, no inverted face and no new sliver.
TEST(part_blend_fillet_onto_cube_edges) {
    Document d = makeDoc(makeIcosphere(6));
    Mesh cube = makeCube(16, 1.2f);
    for (glm::vec3& p : cube.positions) p += glm::vec3(0.8f, 0.0f, 0.0f);
    cube.recomputeAllNormals();
    d.addPart(std::move(cube), "Box", false);
    auto field = partBlendField(d);
    CHECK(field != nullptr);
    if (!field) return;
    const std::vector<glm::vec3> start = d.mesh.positions;
    // The join: sphere vertices just outside the cube, nearest it (every 8th, round the whole seam).
    std::vector<glm::vec3> seam;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        float dist = 0.0f;
        glm::vec3 n(0.0f);
        if (partBlendDistance(*field, d.mesh.positions[v], 0.01f, dist, n) && dist > 0.0f) seam.push_back(d.mesh.positions[v]);
    }
    std::vector<glm::vec3> centers;
    for (size_t i = 0; i < seam.size(); i += 8) centers.push_back(seam[i]);
    CHECK(centers.size() > 10);
    auto slivers = [](const Mesh& m) {
        size_t n = 0;
        for (const glm::uvec3& t : m.triangles) {
            const glm::vec3 a = m.positions[t.x], b = m.positions[t.y], c = m.positions[t.z];
            const float la = glm::distance(b, c), lb = glm::distance(a, c), lc = glm::distance(a, b);
            const float longest = std::max({la, lb, lc});
            const float area2 = glm::length(glm::cross(b - a, c - a));
            if (longest > 0.0f && area2 / (longest * longest) < 0.15f) ++n; // (height under 15% of the longest edge: about 10 degrees)
        }
        return n;
    };
    const size_t sliversBefore = slivers(d.mesh);
    d.sculptor.partBlend = field;
    for (float radius : {0.2f, 0.12f}) {
        d.sculptor.beginStroke(d.mesh, "Smooth");
        DabParams p;
        p.radius = radius, p.strength = 0.8f, p.pressure = 1.0f;
        for (int pass = 0; pass < 2; ++pass)
            for (const glm::vec3& c : centers) {
                p.center = c;
                p.viewDir = -glm::normalize(c);
                d.sculptor.dab(d.mesh, d.bvh, BrushType::Smooth, p, Symmetry{false, false, false});
            }
        d.undo.push(d.sculptor.endStroke());
    }
    d.sculptor.partBlend = nullptr;
    const size_t folded = foldedFaces(start, d.mesh), inverted = invertedFaces(start, d.mesh), sliversAfter = slivers(d.mesh);
    std::printf("  cube partner: %zu dabs a pass, folded %zu, inverted %zu, slivers %zu -> %zu, largest move %.4f\n", centers.size(),
                folded, inverted, sliversBefore, sliversAfter, maxMove(start, d.mesh));
    CHECK(folded == 0);
    CHECK(inverted == 0);
    CHECK(sliversAfter <= sliversBefore + 2);
    CHECK(nonFinite(d.mesh) == 0);
}

// A mirrored other Part (negative scale: its triangles wind the other way) fillets as the plain one does; a masked other
// Part is left out of a merge and the status line says why.
TEST(part_blend_mirrored_and_masked_partners) {
    Document plain = twoSpheres(5), mirrored = makeDoc(makeIcosphere(5));
    mirrored.addPart(makeIcosphere(5, 0.6f), "Blob", false); // at the origin, placed by a mirroring transform
    mirrored.parts[1].transform = glm::mat4(glm::vec4(-1, 0, 0, 0), glm::vec4(0, 1, 0, 0), glm::vec4(0, 0, 1, 0), glm::vec4(1, 0, 0, 1));
    float moved[2] = {0.0f, 0.0f};
    Document* docs[2] = {&plain, &mirrored};
    for (int k = 0; k < 2; ++k) {
        Document& d = *docs[k];
        const std::vector<glm::vec3> start = d.mesh.positions;
        d.sculptor.partBlend = partBlendField(d);
        CHECK(d.sculptor.partBlend != nullptr);
        smoothAroundSeam(d, 0.2f, 1);
        d.sculptor.partBlend = nullptr;
        moved[k] = maxMove(start, d.mesh);
    }
    std::printf("  largest move: plain partner %.4f, mirrored %.4f\n", moved[0], moved[1]);
    CHECK(moved[1] > 0.5f * moved[0]);
    Document masked = twoSpheres(4);
    masked.partMesh(1).mask.assign(masked.partMesh(1).vertexCount(), 0.0f);
    const CommandResult r = blendPartsIntoActive(masked, {1});
    std::printf("  %s\n", r.message.c_str());
    CHECK(!r.ok && r.message.find("Blob has a mask") != std::string::npos);
}
