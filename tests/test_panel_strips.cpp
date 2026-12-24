// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Panel strips (core/PanelStrips.h, Tool > Parts > Make panel): a face group, the masked area or the strip along the mask's
// border becomes a thick inset panel. The promises, on a dense curved mesh (an icosphere): the result is watertight, the
// gap is the width asked (measured on the surface), the cap stands the depth off the surface and follows its curve, the
// bevel is there, face groups stay, a panel of its own is a closed solid, and the patch the live preview draws is the same
// geometry the step makes.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/FaceGroups.h"
#include "core/MeshCheck.h"
#include "core/PanelStrips.h"
#include "core/Primitives.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

using namespace sf;

namespace {

constexpr float kPi = 3.14159265f;

// An icosphere (radius 1) with face group 1 on the cap above y = `cut` (centroid), 0 elsewhere.
Mesh capSphere(float cut = 0.8f, int subdivisions = 4) {
    Mesh m = makeIcosphere(subdivisions);
    m.ensureFaceGroups(0);
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3& c = m.triangles[t];
        const float y = (m.positions[c.x].y + m.positions[c.y].y + m.positions[c.z].y) / 3.0f;
        if (y > cut) m.facegroups[t] = 1;
    }
    return m;
}

double volume(const Mesh& m) {
    double v = 0.0;
    for (const glm::uvec3& t : m.triangles)
        v += glm::dot(glm::dvec3(m.positions[t.x]), glm::cross(glm::dvec3(m.positions[t.y]), glm::dvec3(m.positions[t.z])));
    return v / 6.0;
}

double area(const Mesh& m, const std::vector<uint32_t>& tris) {
    double a = 0.0;
    for (uint32_t t : tris) {
        const glm::uvec3& c = m.triangles[t];
        a += 0.5 * glm::length(glm::cross(m.positions[c.y] - m.positions[c.x], m.positions[c.z] - m.positions[c.x]));
    }
    return a;
}

// The Part as clean as a closed mesh gets: no holes, no edge on three faces, nothing flipped or collapsed.
bool watertight(const Mesh& m, const char* what) {
    const MeshReport r = checkMesh(m);
    bool ok = true;
    for (MeshIssue i : {MeshIssue::NonManifold, MeshIssue::Holes, MeshIssue::Flipped, MeshIssue::Degenerate, MeshIssue::ZeroArea}) {
        if (r.count[int(i)] != 0) {
            std::printf("  %s: %zu %s\n", what, r.count[int(i)], meshIssueName(i));
            ok = false;
        }
    }
    for (const glm::vec3& p : m.positions) ok &= std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
    return ok;
}

float radius(const glm::vec3& p) { return glm::length(p); }

float distanceToSegment(const glm::vec3& p, const glm::vec3& a, const glm::vec3& b) {
    const glm::vec3 ab = b - a;
    const float t = std::clamp(glm::dot(p - a, ab) / std::max(glm::dot(ab, ab), 1e-12f), 0.0f, 1.0f);
    return glm::length(p - (a + ab * t));
}

// The region's border edges (an edge of a region triangle whose other side is not in the region).
std::vector<std::pair<glm::vec3, glm::vec3>> borderSegments(const Mesh& m, const std::vector<uint32_t>& region) {
    std::set<uint32_t> in(region.begin(), region.end());
    std::map<std::pair<uint32_t, uint32_t>, int> uses;
    for (uint32_t t : region)
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = m.triangles[t][k], b = m.triangles[t][(k + 1) % 3];
            ++uses[{std::min(a, b), std::max(a, b)}];
        }
    std::vector<std::pair<glm::vec3, glm::vec3>> out;
    for (const auto& [e, n] : uses)
        if (n == 1) out.emplace_back(m.positions[e.first], m.positions[e.second]);
    return out;
}

PanelOptions options(float gap, float depth, float bevel = 0.0f, int segments = 2) {
    PanelOptions o;
    o.gap = gap;
    o.depth = depth;
    o.bevel = bevel;
    o.bevelSegments = segments;
    return o;
}

} // namespace

TEST(panel_strips_in_place_is_watertight_with_the_gap_and_depth_asked) {
    const Mesh m = capSphere();
    const std::vector<uint32_t> region = panelRegion(m, PanelSource::FaceGroup, 1);
    CHECK(region.size() > 200);
    const PanelResult r = panelInPlace(m, region, options(0.06f, 0.1f));
    CHECK(r.ok);
    CHECK(watertight(r.mesh, "panel"));
    CHECK(!r.clamped);
    CHECK(std::abs(r.gapUsed - 0.06f) < 1e-5f);
    CHECK(r.mesh.triangleCount() > m.triangleCount());

    // Depth: the cap stands 0.1 off the surface everywhere, on the sphere's curve (concentric: radius 1.1).
    float hi = 0.0f;
    size_t onCap = 0;
    for (const glm::vec3& p : r.mesh.positions) hi = std::max(hi, radius(p));
    CHECK(std::abs(hi - 1.1f) < 0.012f); // (an offset of the faceted surface: a hair over at the border)
    for (const glm::vec3& p : r.mesh.positions)
        if (radius(p) > 1.1f - 0.012f) {
            ++onCap;
            CHECK(std::abs(radius(p) - 1.1f) < 0.012f);
        }
    CHECK(onCap > 50);

    // Gap: the feet of the walls (new vertices on the surface) stand the gap inside the region's border.
    const auto border = borderSegments(m, region);
    CHECK(!border.empty());
    float lo = 1e9f, hiGap = 0.0f;
    size_t feet = 0;
    for (uint32_t v = uint32_t(m.vertexCount()); v < r.mesh.vertexCount(); ++v) {
        const glm::vec3 p = r.mesh.positions[v];
        if (std::abs(radius(p) - 1.0f) > 2e-3f) continue; // (the cap's copies are up in the air)
        float d = 1e9f;
        for (const auto& [a, b] : border) d = std::min(d, distanceToSegment(p, a, b));
        lo = std::min(lo, d);
        hiGap = std::max(hiGap, d);
        ++feet;
    }
    CHECK(feet > 20);
    CHECK(lo > 0.06f * 0.9f && hiGap < 0.06f * 1.35f); // measured on the surface, a chord a little short of the arc, mitred at corners

    // Face groups: the panel's cap keeps group 1, nothing new appears, the rest of the sphere is untouched.
    uint32_t top = 0;
    for (uint32_t g : r.mesh.facegroups) top = std::max(top, g);
    CHECK(top == 1);
    size_t capGroup = 0;
    for (uint32_t t = 0; t < r.mesh.triangleCount(); ++t) {
        const glm::uvec3& c = r.mesh.triangles[t];
        if (radius(r.mesh.positions[c.x]) > 1.09f && radius(r.mesh.positions[c.y]) > 1.09f && radius(r.mesh.positions[c.z]) > 1.09f) {
            ++capGroup;
            CHECK(r.mesh.facegroups[t] == 1);
        }
    }
    CHECK(capGroup > 50);
    // (the triangles outside the region are the same triangles: same corners, same group; their order may change)
    std::set<std::array<uint32_t, 3>> outside;
    for (uint32_t t = 0; t < m.triangleCount(); ++t)
        if (m.facegroups[t] == 0) {
            std::array<uint32_t, 3> k{m.triangles[t].x, m.triangles[t].y, m.triangles[t].z};
            std::sort(k.begin(), k.end());
            outside.insert(k);
        }
    size_t found = 0;
    for (uint32_t t = 0; t < r.mesh.triangleCount(); ++t) {
        std::array<uint32_t, 3> k{r.mesh.triangles[t].x, r.mesh.triangles[t].y, r.mesh.triangles[t].z};
        std::sort(k.begin(), k.end());
        if (outside.count(k)) {
            ++found;
            CHECK(r.mesh.facegroups[t] == 0);
        }
    }
    CHECK(found == outside.size());
}

TEST(panel_strips_sunk_panel_and_no_gap) {
    const Mesh m = capSphere();
    const std::vector<uint32_t> region = panelRegion(m, PanelSource::FaceGroup, 1);
    const PanelResult sunk = panelInPlace(m, region, options(0.05f, -0.08f));
    CHECK(sunk.ok);
    CHECK(watertight(sunk.mesh, "sunk"));
    float lo = 1e9f;
    for (const glm::vec3& p : sunk.mesh.positions) lo = std::min(lo, radius(p));
    CHECK(std::abs(lo - 0.92f) < 2e-3f);
    CHECK(volume(sunk.mesh) < volume(m));

    const PanelResult flush = panelInPlace(m, region, options(0.0f, 0.07f)); // no groove: the walls stand on the border
    CHECK(flush.ok);
    CHECK(watertight(flush.mesh, "no gap"));
    CHECK(flush.gapUsed == 0.0f);
    CHECK(volume(flush.mesh) > volume(m));

    const PanelResult groove = panelInPlace(m, region, options(0.05f, 0.0f)); // a groove and nothing else
    CHECK(groove.ok);
    CHECK(watertight(groove.mesh, "groove"));
    CHECK(std::abs(volume(groove.mesh) - volume(m)) < 2e-3 * std::abs(volume(m)));
}

TEST(panel_strips_bevel_rounds_the_visible_edge) {
    const Mesh m = capSphere();
    const std::vector<uint32_t> region = panelRegion(m, PanelSource::FaceGroup, 1);
    const PanelResult plain = panelInPlace(m, region, options(0.05f, 0.1f));
    const PanelResult beveled = panelInPlace(m, region, options(0.05f, 0.1f, 0.003f, 3));
    CHECK(plain.ok && beveled.ok);
    CHECK(plain.bevelFaces == 0);
    CHECK(beveled.bevelFaces > 0);
    CHECK(beveled.mesh.triangleCount() > plain.mesh.triangleCount());
    CHECK(watertight(beveled.mesh, "bevel"));
    CHECK(std::abs(beveled.bevelUsed - 0.003f) < 1e-5f && !beveled.clamped);
    // The flat top is the same height (the bevel cuts back, it doesn't lower the cap).
    float hi = 0.0f;
    for (const glm::vec3& p : beveled.mesh.positions) hi = std::max(hi, radius(p));
    CHECK(std::abs(hi - 1.1f) < 0.012f);
    // The edge is rounded: less volume than the sharp one.
    CHECK(volume(beveled.mesh) < volume(plain.mesh));
    // More segments, more faces; one segment is a chamfer.
    const PanelResult chamfer = panelInPlace(m, region, options(0.05f, 0.1f, 0.003f, 1));
    CHECK(chamfer.ok && watertight(chamfer.mesh, "chamfer"));
    CHECK(chamfer.bevelFaces > 0 && chamfer.bevelFaces < beveled.bevelFaces);
    // A bevel wider than the shortest edge of the border (or half the wall) is held back, never folded over, and says so.
    const PanelResult low = panelInPlace(m, region, options(0.05f, 0.02f, 0.05f, 2));
    CHECK(low.ok && watertight(low.mesh, "low wall"));
    CHECK(low.clamped && low.bevelUsed < 0.05f);
    // Sunk: the foot of the wall (the visible edge of the recess) is the one rounded.
    const PanelResult sunk = panelInPlace(m, region, options(0.05f, -0.1f, 0.003f, 2));
    CHECK(sunk.ok && watertight(sunk.mesh, "sunk bevel"));
    CHECK(sunk.bevelFaces > 0);
}

TEST(panel_strips_sources_mask_and_mask_border) {
    Mesh m = capSphere(0.0f, 4); // group 1 = the northern half
    m.ensureMask(0.0f);
    for (uint32_t v = 0; v < m.vertexCount(); ++v) m.mask[v] = m.positions[v].y > 0.7f ? 1.0f : 0.0f;
    const std::vector<uint32_t> masked = panelRegion(m, PanelSource::Mask, 0);
    const std::vector<uint32_t> strip = panelRegion(m, PanelSource::MaskBorder, 0);
    CHECK(masked.size() > 100);
    CHECK(strip.size() > 40);
    // The strip is the triangles the mask's edge crosses: some corners masked, some not.
    for (uint32_t t : strip) {
        const glm::uvec3& c = m.triangles[t];
        const bool a = m.mask[c.x] >= 0.5f, b = m.mask[c.y] >= 0.5f, d = m.mask[c.z] >= 0.5f;
        CHECK(a != b || b != d);
    }
    const PanelResult byMask = panelInPlace(m, masked, options(0.04f, 0.06f, 0.015f));
    CHECK(byMask.ok);
    CHECK(watertight(byMask.mesh, "mask"));
    const PanelResult byBorder = panelInPlace(m, strip, options(0.015f, 0.05f)); // an annulus: two borders
    CHECK(byBorder.ok);
    CHECK(watertight(byBorder.mesh, "mask border"));
    // The mask itself comes along (vertex attributes of the faces stay).
    CHECK(byMask.mesh.hasMask() && byMask.mesh.mask.size() == byMask.mesh.vertexCount());
    // No mask, no region; a hidden triangle never takes part.
    CHECK(panelRegion(capSphere(), PanelSource::Mask, 0).empty());
    CHECK(panelRegion(capSphere(), PanelSource::MaskBorder, 0).empty());
    Mesh h = capSphere();
    h.ensureHidden();
    size_t hid = 0;
    for (uint32_t t = 0; t < h.triangleCount(); ++t)
        if (h.facegroups[t] == 1 && hid++ % 3 == 0) h.hidden[t] = 1;
    CHECK(panelRegion(h, PanelSource::FaceGroup, 1).size() < panelRegion(capSphere(), PanelSource::FaceGroup, 1).size());
}

TEST(panel_strips_a_panel_of_its_own_is_a_closed_solid) {
    const Mesh m = capSphere();
    const std::vector<uint32_t> region = panelRegion(m, PanelSource::FaceGroup, 1);
    const PanelResult out = panelSolid(m, region, options(0.05f, 0.1f));
    CHECK(out.ok);
    CHECK(watertight(out.mesh, "solid"));
    const double v = volume(out.mesh);
    const double inner = area(m, region); // (the gap takes some of it)
    CHECK(v > 0.5 * inner * 0.1 && v < 1.2 * inner * 0.1 * 1.1);
    // The Part itself is not touched (it is a const Mesh here: the solid is a new mesh with its own vertices).
    CHECK(out.mesh.vertexCount() < m.vertexCount());
    const PanelResult bevelled = panelSolid(m, region, options(0.05f, 0.1f, 0.003f, 3));
    CHECK(bevelled.ok && watertight(bevelled.mesh, "solid bevel"));
    CHECK(bevelled.bevelFaces > 0);
    CHECK(volume(bevelled.mesh) < v && volume(bevelled.mesh) > 0.0);
    // Sunk: the plug that fills the recess, outward facing.
    const PanelResult plug = panelSolid(m, region, options(0.05f, -0.1f, 0.003f, 2));
    CHECK(plug.ok && watertight(plug.mesh, "plug"));
    CHECK(volume(plug.mesh) > 0.0);
    // No depth, no solid.
    CHECK(!panelSolid(m, region, options(0.05f, 0.0f)).ok);
}

TEST(panel_strips_the_preview_patch_is_the_same_geometry_as_the_step) {
    const Mesh m = capSphere();
    const std::vector<uint32_t> region = panelRegion(m, PanelSource::FaceGroup, 1);
    std::vector<uint32_t> map;
    const Mesh patch = panelRegionMesh(m, region, &map);
    CHECK(patch.triangleCount() == region.size());
    CHECK(map.size() == patch.vertexCount());
    for (uint32_t v = 0; v < patch.vertexCount(); ++v) CHECK(patch.positions[v] == m.positions[map[v]]);
    for (float depth : {0.1f, -0.06f}) {
        for (float bevel : {0.0f, 0.02f}) {
            const PanelOptions o = options(0.05f, depth, bevel, 2);
            const PanelResult whole = panelInPlace(m, region, o);
            const PanelResult local = panelPatch(patch, o);
            CHECK(whole.ok && local.ok);
            // The patch has the region's faces and what the panel added: the same added faces as the whole Part.
            CHECK(whole.mesh.triangleCount() - m.triangleCount() == local.mesh.triangleCount() - region.size());
            CHECK(whole.mesh.vertexCount() - m.vertexCount() == local.mesh.vertexCount() - patch.vertexCount());
            CHECK(std::abs(whole.gapUsed - local.gapUsed) < 1e-6f);
            CHECK(std::abs(whole.bevelUsed - local.bevelUsed) < 1e-6f);
            // The preview stands where the step does: the highest point and the lowest agree (the panel's direction at the border
            // comes from the Part's own normals, which the patch carries).
            float whole_hi = 0.0f, local_hi = 0.0f, whole_lo = 9.0f, local_lo = 9.0f;
            for (const glm::vec3& p : whole.mesh.positions) whole_hi = std::max(whole_hi, radius(p)), whole_lo = std::min(whole_lo, radius(p));
            for (const glm::vec3& p : local.mesh.positions) local_hi = std::max(local_hi, radius(p)), local_lo = std::min(local_lo, radius(p));
            CHECK(std::abs(whole_hi - local_hi) < 1e-4f && std::abs(whole_lo - local_lo) < 1e-4f);
        }
    }
}

TEST(panel_strips_refuses_what_it_cannot_do_in_plain_words) {
    const Mesh m = capSphere();
    CHECK(!panelInPlace(m, {}, options(0.05f, 0.1f)).ok);
    CHECK(!panelInPlace(m, {}, options(0.05f, 0.1f)).error.empty());
    // The whole closed sphere has no border to cut a gap along.
    std::vector<uint32_t> every(m.triangleCount());
    for (uint32_t t = 0; t < every.size(); ++t) every[t] = t;
    const PanelResult all = panelInPlace(m, every, options(0.05f, 0.1f));
    CHECK(!all.ok);
    CHECK(!all.error.empty());
    // A gap too wide for a thin region is held back to what fits, not folded over.
    const std::vector<uint32_t> region = panelRegion(m, PanelSource::FaceGroup, 1);
    const PanelResult wide = panelInPlace(m, region, options(5.0f, 0.1f));
    CHECK(wide.ok && wide.clamped && wide.gapUsed < 5.0f);
    CHECK(watertight(wide.mesh, "wide gap"));
    // NaN and a negative gap.
    CHECK(!panelInPlace(m, region, options(std::nanf(""), 0.1f)).ok);
    CHECK(!panelInPlace(m, region, options(-0.1f, 0.1f)).ok);
    CHECK(!panelBlocker(Mesh()).empty());
    CHECK(panelBlocker(m).empty());
}

TEST(panel_strips_command_in_place_and_as_a_new_part_each_one_undo_step) {
    Document doc = test::makeDoc(capSphere());
    static CommandRegistry registry;
    const CommandRegistry& reg = registry;
    const size_t before = doc.mesh.triangleCount();
    const size_t undoBefore = doc.undo.undoCount();
    // Needs a group id or a mask; says so.
    CHECK(!reg.execute(doc, "panel_strips", {{"source", std::string("group")}}).ok);
    CHECK(!reg.execute(doc, "panel_strips", {{"source", std::string("mask")}}).ok);
    CHECK(!reg.execute(doc, "panel_strips", {{"source", std::string("nonsense")}}).ok);
    CHECK(!reg.execute(doc, "panel_strips", {{"source", std::string("group")}, {"group", 9.0}}).ok);
    CHECK(doc.undo.undoCount() == undoBefore && doc.mesh.triangleCount() == before);

    const CommandResult r = reg.execute(doc, "panel_strips",
                                    {{"source", std::string("group")}, {"group", 1.0}, {"gap", 0.025}, {"depth", 0.05}, {"bevel", 0.003}});
    CHECK(r.ok);
    CHECK(doc.mesh.triangleCount() > before);
    CHECK(watertight(doc.mesh, "command"));
    CHECK(doc.undo.undoCount() == undoBefore + 1); // ONE undo step
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.mesh.triangleCount() == before);
    CHECK(reg.execute(doc, "redo").ok);
    CHECK(doc.mesh.triangleCount() > before);
    CHECK(reg.execute(doc, "undo").ok);

    const int parts = doc.partCount();
    doc.activePartInfo().litsphere = 3; // (a material of its own: the panel keeps it)
    const CommandResult own = reg.execute(doc, "panel_strips",
                                      {{"source", std::string("group")}, {"group", 1.0}, {"gap", 0.025}, {"depth", 0.05}, {"new_part", true}});
    CHECK(own.ok);
    CHECK(doc.partCount() == parts + 1 && doc.parts[size_t(doc.activePart + 1)].litsphere == 3);
    CHECK(doc.mesh.triangleCount() == before); // (the active Part is as it was)
    CHECK(watertight(doc.partMesh(doc.activePart + 1), "new part"));
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.partCount() == parts);
}

TEST(panel_strips_a_drag_through_the_cache_gives_what_a_fresh_build_gives) {
    const Mesh m = capSphere();
    const Mesh patch = panelRegionMesh(m, panelRegion(m, PanelSource::FaceGroup, 1));
    PanelPatchCache cache;
    // Depth drags (out, in, through 0 and back), a Bevel change, then a new Gap: every step equals a build with no cache.
    const PanelOptions steps[] = {options(0.04f, 0.02f),        options(0.04f, 0.06f),          options(0.04f, 0.1f, 0.003f, 2),
                                  options(0.04f, 0.1f, 0.002f, 3), options(0.04f, -0.05f, 0.002f, 3), options(0.04f, 0.0f),
                                  options(0.04f, 0.04f),        options(0.06f, 0.04f),           options(0.0f, 0.04f)};
    for (PanelOptions o : steps) {
        o.smooth = o.gap > 0.05f ? 4 : 0;
        const PanelResult warm = panelPatch(patch, o, &cache);
        const PanelResult cold = panelPatch(patch, o);
        CHECK(warm.ok && cold.ok);
        CHECK(warm.mesh.triangles == cold.mesh.triangles);
        CHECK(warm.mesh.positions.size() == cold.mesh.positions.size());
        float worst = 0.0f;
        for (size_t v = 0; v < std::min(warm.mesh.positions.size(), cold.mesh.positions.size()); ++v)
            worst = std::max(worst, glm::length(warm.mesh.positions[v] - cold.mesh.positions[v]));
        CHECK(worst < 1e-5f);
        CHECK(warm.bevelFaces == cold.bevelFaces);
    }
}

TEST(panel_strips_edge_smooth_evens_out_a_staircase_outline_and_keeps_the_mesh_closed) {
    // A quad-pair cap on a coarse icosphere has a staircase border; the feet of the walls (new vertices on the surface) form its
    // inner outline. Smoothing must shorten that outline (a zigzag is longer than the line through it) and change nothing else.
    const Mesh m = capSphere(0.55f, 4);
    const std::vector<uint32_t> region = panelRegion(m, PanelSource::FaceGroup, 1);
    auto outline = [&](const PanelResult& r) {
        double len = 0.0;
        std::set<std::pair<uint32_t, uint32_t>> seen;
        for (const glm::uvec3& t : r.mesh.triangles)
            for (int k = 0; k < 3; ++k) {
                const uint32_t a = t[k], b = t[(k + 1) % 3];
                if (a < m.vertexCount() || b < m.vertexCount() || a > b) continue;
                if (std::abs(radius(r.mesh.positions[a]) - 1.0f) > 2e-3f || std::abs(radius(r.mesh.positions[b]) - 1.0f) > 2e-3f) continue;
                if (seen.insert({a, b}).second) len += glm::length(r.mesh.positions[a] - r.mesh.positions[b]);
            }
        return len;
    };
    PanelOptions o = options(0.05f, 0.08f);
    const PanelResult raw = panelInPlace(m, region, o);
    o.smooth = 8;
    const PanelResult smooth = panelInPlace(m, region, o);
    CHECK(raw.ok && smooth.ok);
    CHECK(watertight(smooth.mesh, "smooth"));
    CHECK(smooth.mesh.triangleCount() == raw.mesh.triangleCount());
    CHECK(outline(raw) > 0.0 && outline(smooth) < outline(raw));
    // The smoothed outline stays in the surface (no vertex leaves the sphere's skin at the foot).
    for (uint32_t v = uint32_t(m.vertexCount()); v < smooth.mesh.vertexCount(); ++v) {
        const float rr = radius(smooth.mesh.positions[v]);
        CHECK(rr > 0.99f && rr < 1.12f);
    }
}

TEST(panel_strips_a_staircase_border_from_a_mask_rectangle_makes_no_spikes) {
    // A rectangle masked on a 82k-triangle sphere: its border is a staircase of one-triangle steps, and the inset merges the short
    // edges into slivers. Every vertex of the result must stay within the depth of the surface (no spike, nothing pushed in).
    static CommandRegistry registry;
    Document doc;
    registry.execute(doc, "new_sphere", {{"subdivisions", 6.0}});
    registry.execute(doc, "mask_rect", {{"x0", -0.45}, {"y0", -0.35}, {"x1", 0.45}, {"y1", 0.5}});
    registry.execute(doc, "facegroup_from_mask");
    const Mesh m = doc.mesh;
    const std::vector<uint32_t> region = panelRegion(m, PanelSource::FaceGroup, 1);
    CHECK(region.size() > 1000);
    const Mesh patch = panelRegionMesh(m, region);
    for (int smooth : {0, 12})
        for (float gap : {0.0f, 0.03f, 0.06f})
            for (float depth : {0.07f, -0.07f, -0.2f, 0.2f}) {
                PanelOptions o = options(gap, depth);
                o.smooth = smooth;
                const PanelResult r = panelInPlace(m, region, o);
                CHECK(r.ok);
                float lo = 9.0f, hi = 0.0f;
                for (const glm::vec3& p : r.mesh.positions) lo = std::min(lo, radius(p)), hi = std::max(hi, radius(p));
                CHECK(hi < 1.0f + std::max(depth, 0.0f) * 1.2f + 0.02f);
                CHECK(lo > 1.0f + std::min(depth, 0.0f) * 1.2f - 0.02f);
                CHECK(watertight(r.mesh, "rectangle"));
                // The live preview (the patch alone) stands where the step stands: no spike the step doesn't have.
                const PanelResult local = panelPatch(patch, o);
                CHECK(local.ok);
                float lhi = 0.0f, llo = 9.0f;
                for (const glm::vec3& p : local.mesh.positions) lhi = std::max(lhi, radius(p)), llo = std::min(llo, radius(p));
                CHECK(std::abs(lhi - hi) < 2e-3f && std::abs(llo - lo) < 2e-3f);
            }
}

TEST(panel_strips_a_mitre_corner_far_from_the_region_still_goes_the_right_way) {
    // The corners of a masked rectangle on a dense sphere: the inset puts a vertex far from every vertex of the region, and its
    // direction must still be the surface's (a sunk panel once grew a spike outward there, 0.2 long).
    static CommandRegistry registry;
    Document doc;
    registry.execute(doc, "new_sphere", {{"subdivisions", 7.0}});
    registry.execute(doc, "mask_rect", {{"x0", -0.45}, {"y0", -0.35}, {"x1", 0.45}, {"y1", 0.5}});
    registry.execute(doc, "facegroup_from_mask");
    const Mesh m = doc.mesh;
    const std::vector<uint32_t> region = panelRegion(m, PanelSource::FaceGroup, 1);
    for (int smooth : {0, 6}) {
        PanelOptions o = options(0.02f, -0.2f, 0.0f, 2);
        o.smooth = smooth;
        const PanelResult r = panelInPlace(m, region, o);
        float hi = 0.0f, lo = 9.0f;
        for (const glm::vec3& p : r.mesh.positions) hi = std::max(hi, radius(p)), lo = std::min(lo, radius(p));
        CHECK(r.ok && hi < 1.02f && lo > 0.78f);
        CHECK(watertight(r.mesh, "corner"));
    }
}
