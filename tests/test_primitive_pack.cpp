// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
// The shape pack (core/PrimitiveKit.h, core/PrimitivePack.cpp): every kind closed, two-manifold, consistently wound
// and facing out, with no degenerate face and inside its box, at its Low-poly and Dense values and with each setting
// at the ends of its range; then the settings through Append, the panel's command, a project file, a sculpt edit
// and undo.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/PrimitiveKit.h"
#include "core/Project.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string>

using namespace sf;

namespace {

std::vector<std::string> packTypes() {
    std::vector<std::string> types;
    const auto& groups = primitiveGroups();
    for (size_t g = 1; g < groups.size(); ++g) types.insert(types.end(), groups[g].types.begin(), groups[g].types.end());
    return types;
}

double signedVolume(const Mesh& m) {
    double vol = 0.0;
    for (const auto& t : m.triangles)
        vol += glm::dot(glm::dvec3(m.positions[t[0]]), glm::cross(glm::dvec3(m.positions[t[1]]), glm::dvec3(m.positions[t[2]]))) / 6.0;
    return vol;
}

// Closed, two-manifold and consistently wound (every edge used once each way), every triangle with area, every quad
// pair sharing an edge, every point used. Prints the first failure.
bool solid(const Mesh& m, const std::string& what) {
    std::map<std::pair<uint32_t, uint32_t>, int> directed;
    for (const auto& t : m.triangles)
        for (int e = 0; e < 3; ++e) ++directed[{t[e], t[(e + 1) % 3]}];
    for (const auto& [e, n] : directed) {
        if (n != 1) {
            std::printf("  %s: edge %u-%u used %d times the same way\n", what.c_str(), e.first, e.second, n);
            return false;
        }
        if (!directed.count({e.second, e.first})) {
            std::printf("  %s: open edge %u-%u\n", what.c_str(), e.first, e.second);
            return false;
        }
    }
    const glm::vec3 ext = m.bounds().extent();
    const double tiny = 1e-10 * double(std::max({ext.x, ext.y, ext.z})) * double(std::max({ext.x, ext.y, ext.z}));
    std::vector<bool> used(m.vertexCount(), false);
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3& c = m.triangles[t];
        const double area = 0.5 * glm::length(glm::cross(glm::dvec3(m.positions[c.y] - m.positions[c.x]), glm::dvec3(m.positions[c.z] - m.positions[c.x])));
        if (!(area > tiny)) {
            std::printf("  %s: triangle %u has no area\n", what.c_str(), t);
            return false;
        }
        used[c.x] = used[c.y] = used[c.z] = true;
        const uint32_t u = m.quadPartnerAt(t);
        if (u == Mesh::kNoQuad) continue;
        int shared = 0;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) shared += c[i] == m.triangles[u][j];
        if (m.quadPartnerAt(u) != t || shared != 2) {
            std::printf("  %s: quad pair %u-%u is not a quad\n", what.c_str(), t, u);
            return false;
        }
    }
    if (std::find(used.begin(), used.end(), false) != used.end()) {
        std::printf("  %s: a point no triangle uses\n", what.c_str());
        return false;
    }
    if (!(signedVolume(m) > 0.0)) {
        std::printf("  %s: faces inwards (volume %g)\n", what.c_str(), signedVolume(m));
        return false;
    }
    return m.normals.size() == m.positions.size() && m.facegroups.size() == m.triangles.size();
}

std::string describe(const PrimitiveSpec& s) {
    char buf[256];
    std::snprintf(buf, sizeof buf, "%s seg %d rings %d caps %d%s count %d/%d amount %.2f r %.2f r2 %.2f h %.2f", s.type.c_str(),
                  s.segments, s.rings, s.caps, s.quadCaps ? " quad" : "", s.count, s.count2, double(s.amount), double(s.radius),
                  double(s.radius2), double(s.height));
    return buf;
}

// Checks `s` (clamped as makePrimitive does): solid, mostly quads, in the box of its size.
bool good(PrimitiveSpec s) {
    clampPrimitiveSpec(s);
    const std::string what = describe(s);
    const Mesh m = makePrimitive(s);
    if (m.triangleCount() == 0 || !solid(m, what)) return false;
    const glm::vec3 e = m.bounds().extent();
    if (std::max({e.x, e.y, e.z}) > s.size * 1.001f) {
        std::printf("  %s: %.3f x %.3f x %.3f, outside its box of %.3f\n", what.c_str(), double(e.x), double(e.y), double(e.z), double(s.size));
        return false;
    }
    // Quads everywhere but in fans: every triangle that is not half a quad has a corner all of whose triangles are
    // such (a pole, or the middle of a cap).
    std::vector<bool> fanOnly(m.vertexCount(), true);
    for (uint32_t t = 0; t < m.triangleCount(); ++t)
        if (m.quadPartnerAt(t) != Mesh::kNoQuad)
            for (int i = 0; i < 3; ++i) fanOnly[m.triangles[t][i]] = false;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3& c = m.triangles[t];
        if (m.quadPartnerAt(t) == Mesh::kNoQuad && !fanOnly[c.x] && !fanOnly[c.y] && !fanOnly[c.z]) {
            std::printf("  %s: triangle %u is neither half a quad nor in a fan\n", what.c_str(), t);
            return false;
        }
    }
    if (m.triangleCount() > 1500000) {
        std::printf("  %s: %zu triangles\n", what.c_str(), m.triangleCount());
        return false;
    }
    return true;
}

} // namespace

TEST(primitive_pack_has_its_kinds) {
    const std::vector<std::string> pack = packTypes();
    CHECK(pack.size() == 18);
    CHECK(primitiveTypes().size() == 28);
    std::set<std::string> labels;
    for (const std::string& t : primitiveTypes()) {
        CHECK(isPrimitiveType(t));
        labels.insert(primitiveLabel(t));
    }
    CHECK(labels.size() == 28); // each its own name
    CHECK(!labels.count("Primitive"));
    for (const std::string& t : pack) {
        const PrimitiveControls c = primitiveControls(t);
        CHECK(c.axis && (c.segments || c.rings));
        CHECK(!c.count || (c.countLabel[0] && c.countMin <= c.countMax));
        CHECK(!c.amount || (c.amountLabel[0] && c.amountMin < c.amountMax));
        // Two to five settings of its own shape, beyond the mesh density.
        const int own = int(c.radius) + int(c.radius2) + int(c.height) + int(c.count) + int(c.count2) + int(c.amount);
        if (own < 2 || own > 5) std::printf("  %s: %d settings\n", t.c_str(), own);
        CHECK(own >= 2 && own <= 5);
    }
}

TEST(primitive_pack_solid_at_every_extreme) {
    for (const std::string& t : packTypes())
        for (bool low : {true, false}) {
            PrimitiveSpec base = primitiveDefaults(t, low);
            base.size = 2.0f;
            CHECK(good(base));
            const PrimitiveControls c = primitiveControls(t);
            // Each setting alone at either end of its range, then all of them at once.
            PrimitiveSpec lo = base, hi = base;
            auto ends = [&](auto set) {
                PrimitiveSpec a = base, b = base;
                set(a, false);
                set(b, true);
                CHECK(good(a));
                CHECK(good(b));
                set(lo, false);
                set(hi, true);
            };
            if (c.segments) ends([&](PrimitiveSpec& s, bool top) { s.segments = top ? std::min(c.segmentsMax, low ? c.segmentsMax : 128) : c.segmentsMin; });
            if (c.rings) ends([&](PrimitiveSpec& s, bool top) { s.rings = top ? std::min(c.ringsMax, 64) : c.ringsMin; });
            if (c.caps) ends([&](PrimitiveSpec& s, bool top) { s.caps = top ? 8 : c.capsMin; });
            if (c.quadCaps) ends([&](PrimitiveSpec& s, bool top) { s.quadCaps = top; });
            if (c.count) ends([&](PrimitiveSpec& s, bool top) { s.count = top ? c.countMax : c.countMin; });
            if (c.count2) ends([&](PrimitiveSpec& s, bool top) { s.count2 = top ? c.count2Max : c.count2Min; });
            if (c.amount) ends([&](PrimitiveSpec& s, bool top) { s.amount = top ? c.amountMax : c.amountMin; });
            if (c.radius) ends([&](PrimitiveSpec& s, bool top) { s.radius = top ? 1.0f : c.radiusMin; });
            if (c.radius2) ends([&](PrimitiveSpec& s, bool top) { s.radius2 = top ? c.radius2Max : c.radius2Min; });
            if (c.height) ends([&](PrimitiveSpec& s, bool top) { s.height = top ? 1.0f : c.heightMin; });
            CHECK(good(lo));
            CHECK(good(hi));
            // Turned onto X and Z, and placed: still solid.
            for (int axis : {0, 2}) {
                PrimitiveSpec turned = base;
                turned.axis = axis;
                turned.placement = glm::translate(glm::mat4(1.0f), glm::vec3(1.0f, -2.0f, 0.5f));
                CHECK(good(turned));
            }
        }
}

TEST(primitive_pack_counts_and_groups) {
    auto low = [](const char* t) {
        PrimitiveSpec s = primitiveDefaults(t, true);
        s.size = 2.0f;
        return s;
    };
    // A hexagonal prism: six side quads, a fan of six at each end.
    Mesh m = makePrimitive(low("prism"));
    CHECK(m.vertexCount() == 14);
    CHECK(m.quadCount() == 6);
    CHECK(m.triangleCount() == 24);
    // A gear with a hole: 16 teeth of 2 + 2 points; outside, hole and two end bands, all quads.
    m = makePrimitive(low("gear"));
    CHECK(m.quadCount() == 4 * 64);
    CHECK(m.triangleCount() == 2 * m.quadCount());
    // Rounded box: two bevel steps and one cell a side = 5 x 5 quads on each side, all quads, 7 groups.
    m = makePrimitive(low("roundedbox"));
    CHECK(m.quadCount() == 6 * 25);
    CHECK(m.triangleCount() == 2 * m.quadCount());
    std::set<uint32_t> groups(m.facegroups.begin(), m.facegroups.end());
    CHECK(groups.size() == 7);
    // Stairs, five steps: 15 cells on each side, 20 walls (bottom, back, treads, risers).
    m = makePrimitive(low("stairs"));
    CHECK(m.quadCount() == 50);
    groups = std::set<uint32_t>(m.facegroups.begin(), m.facegroups.end());
    CHECK(groups.size() == 6);
    // Its treads all face up, at the steps' heights.
    std::set<int> treads;
    for (uint32_t t = 0; t < m.triangleCount(); ++t)
        if (m.facegroups[t] == 3) treads.insert(int(std::lround(m.positions[m.triangles[t].x].y * 100.0f)));
    CHECK(treads.size() == 5);
    // Tubes: a knot is closed with no caps (all quads); a coil has a fan at each end.
    m = makePrimitive(low("knot"));
    CHECK(m.triangleCount() == 2 * m.quadCount());
    CHECK(m.quadCount() == size_t(64 * 6));
    m = makePrimitive(low("coil"));
    CHECK(m.triangleCount() == 2 * m.quadCount() + 2 * 6);
    // Rounded cylinder (low-poly: quad caps) and the I-beam, angle, channel: all quads.
    for (const char* t : {"roundedcylinder", "ibeam", "angle", "channel", "arch", "taperedbox"}) {
        m = makePrimitive(low(t));
        CHECK(m.triangleCount() == 2 * m.quadCount());
    }
    // An I-beam's ends: 7 cells each in the low-poly cage (3 + 1 + 3).
    m = makePrimitive(low("ibeam"));
    size_t ends = 0;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) ends += m.facegroups[t] <= 2 ? 1 : 0;
    CHECK(ends == 2 * 2 * 7);
}

TEST(primitive_pack_dimensions) {
    // The bowl's wall: the inside's bottom sits a wall above the outside's.
    PrimitiveSpec b = primitiveDefaults("bowl", false);
    b.size = 2.0f;
    Mesh m = makePrimitive(b);
    const AABB box = m.bounds();
    CHECK(std::abs(box.max.y - 0.5f) < 1e-5f && std::abs(box.min.y + 0.5f) < 1e-5f);
    CHECK(std::abs(box.max.x - 1.0f) < 1e-4f);
    // A tapered box's top is `amount` of its bottom.
    PrimitiveSpec t = primitiveDefaults("taperedbox", true);
    t.size = 2.0f;
    t.amount = 0.25f;
    m = makePrimitive(t);
    float top = 0.0f, bottom = 0.0f;
    for (const auto& p : m.positions) (p.y > 0.999f ? top : bottom) = std::max(p.y > 0.999f ? top : bottom, p.x);
    CHECK(std::abs(top - 0.25f) < 1e-5f && std::abs(bottom - 1.0f) < 1e-5f);
    // Gear: teeth reach the radius, the roots its depth inside.
    PrimitiveSpec g = primitiveDefaults("gear", true);
    g.size = 2.0f;
    m = makePrimitive(g);
    float far = 0.0f;
    for (const auto& p : m.positions) far = std::max(far, std::sqrt(p.x * p.x + p.z * p.z));
    CHECK(std::abs(far - 1.0f) < 1e-5f);
    // A knot's p and q stay one strand (coprime): 2 and 4 becomes 2 and 5.
    PrimitiveSpec k = primitiveDefaults("knot", true);
    k.count = 2;
    k.count2 = 4;
    clampPrimitiveSpec(k);
    CHECK(k.count2 == 5);
    // A coil's wire keeps a gap between turns.
    PrimitiveSpec c = primitiveDefaults("coil", true);
    c.count = 24;
    c.radius2 = 0.4f;
    clampPrimitiveSpec(c);
    CHECK(c.radius2 < 2.0f * c.height / (2.0f + 2.0f * float(c.count)));
    // A threaded rod has rings enough for its turns.
    PrimitiveSpec r = primitiveDefaults("thread", true);
    r.count = 30;
    r.rings = 4;
    clampPrimitiveSpec(r);
    CHECK(r.rings >= 120);
}

TEST(primitive_pack_json_roundtrip) {
    for (const std::string& t : packTypes()) {
        PrimitiveSpec s = primitiveDefaults(t, true);
        const PrimitiveControls c = primitiveControls(t);
        s.size = 1.5f;
        if (c.count) s.count = c.countMax;
        if (c.count2) s.count2 = c.count2Min;
        if (c.amount) s.amount = 0.5f * (c.amountMin + c.amountMax);
        s.axis = 2;
        s.placement = glm::translate(glm::mat4(1.0f), glm::vec3(1.0f, 2.0f, 3.0f));
        clampPrimitiveSpec(s);
        PrimitiveSpec back;
        CHECK(primitiveSpecFromJson(primitiveSpecJson(s), back));
        if (!(back == s)) std::printf("  %s does not come back\n", t.c_str());
        CHECK(back == s);
    }
    // The first ten write none of the pack's settings (their files stay as they were).
    CHECK(primitiveSpecJson(primitiveDefaults("cylinder", true))["count"].isNull());
}

TEST(primitive_pack_settings_freshness_undo_and_files) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 2.0}}).ok);
    CommandResult r = reg.execute(doc, "part_append", {{"type", std::string("gear")}, {"low_poly", true}, {"count", 12.0}});
    CHECK(r.ok);
    CHECK(doc.activePartInfo().name == "Gear");
    CHECK(primitiveFresh(doc, 1));
    CHECK(doc.activePartInfo().data->primitive.spec().count == 12);
    CHECK(doc.mesh.quadCount() == 4 * 48);
    // The panel's settings: teeth and depth rebuild it in place, one undo step each.
    const glm::vec3 at = doc.mesh.bounds().center();
    CHECK(reg.execute(doc, "part_primitive", {{"count", 20.0}, {"amount", 0.3}}).ok);
    CHECK(doc.mesh.quadCount() == 4 * 80);
    CHECK(glm::distance(doc.mesh.bounds().center(), at) < 1e-3f);
    r = reg.execute(doc, "part_primitive", {{"info", true}});
    CHECK(r.ok && r.message.find("Teeth 20") != std::string::npos && r.message.find("Tooth depth 0.30") != std::string::npos);
    CHECK(reg.execute(doc, "undo", {}).ok);
    CHECK(primitiveFresh(doc, 1));
    CHECK(doc.activePartInfo().data->primitive.spec().count == 12);
    CHECK(reg.execute(doc, "redo", {}).ok);
    CHECK(primitiveFresh(doc, 1)); // (finds the settings the mesh matches)
    CHECK(doc.activePartInfo().data->primitive.spec().count == 20);

    // Saved and opened again: the settings still apply.
    const std::string path = tempPath("sf_test_primitive_pack.sfproj");
    std::string error;
    CHECK(saveProject(path, doc, error, false, false));
    Document loaded;
    CHECK(loadProject(path, loaded, error));
    CHECK(primitiveFresh(loaded, 1));
    CHECK(loaded.parts[1].data->primitive.spec().type == "gear");
    CHECK(loaded.parts[1].data->primitive.spec().count == 20);
    CHECK(std::abs(loaded.parts[1].data->primitive.spec().amount - 0.3f) < 1e-6f);
    loaded.selectPart(1);
    CHECK(reg.execute(loaded, "part_primitive", {{"count", 8.0}}).ok);
    CHECK(loaded.mesh.quadCount() == 4 * 32);
    std::remove(path.c_str());

    // A sculpt stroke makes a dome an ordinary mesh; undo brings its settings back.
    CHECK(reg.execute(doc, "part_append", {{"type", std::string("dome")}}).ok);
    const int dome = doc.activePart;
    CHECK(primitiveFresh(doc, dome));
    const AABB b = doc.mesh.bounds();
    const glm::vec3 c = b.center();
    char points[160];
    std::snprintf(points, sizeof points, "%g,%g,%g %g,%g,%g", double(c.x - 0.1f * b.extent().x), double(b.max.y + 1.0f), double(c.z),
                  double(c.x + 0.1f * b.extent().x), double(b.max.y + 1.0f), double(c.z));
    CHECK(reg.execute(doc, "stroke", {{"points", std::string(points)}, {"view", std::string("0,-1,0")}, {"brush", std::string("clay")},
                                      {"radius", double(0.2f * b.extent().x)}})
              .ok);
    CHECK(!primitiveFresh(doc, dome));
    CHECK(!reg.execute(doc, "part_primitive", {{"segments", 16.0}}).ok);
    CHECK(reg.execute(doc, "undo", {}).ok);
    CHECK(primitiveFresh(doc, dome));
    CHECK(reg.execute(doc, "part_primitive", {{"segments", 16.0}}).ok);
    // Every kind appends, named by its menu label (a second gear or dome: "Gear 2"...).
    for (const std::string& t : packTypes()) {
        CHECK(reg.execute(doc, "part_append", {{"type", t}, {"low_poly", true}}).ok);
        CHECK(doc.activePartInfo().name.rfind(primitiveLabel(t), 0) == 0);
        CHECK(primitiveFresh(doc, doc.activePart));
    }
}
