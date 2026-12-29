// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Masking: mask strokes (symmetry, erase, undo), the mask_* commands, the
// rectangle and lasso mask selections and brushes honouring a painted mask.
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/BrushAlpha.h"
#include "core/Commands.h"
#include "core/Masking.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/ScreenSelect.h"
#include "core/Sculpt.h"

#include <map>
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

using namespace sf;

namespace {

const CommandRegistry& registry() {
    static CommandRegistry r;
    return r;
}

size_t countMasked(const Mesh& m, float above = 0.5f) {
    if (!m.hasMask()) return 0;
    return size_t(std::count_if(m.mask.begin(), m.mask.end(), [&](float x) { return x > above; }));
}

// Mask = 1 on vertices with x > `edge`, 0 elsewhere.
void maskHalf(Mesh& m, float edge = 0.0f) {
    m.ensureMask();
    for (uint32_t v = 0; v < m.vertexCount(); ++v) m.mask[v] = m.positions[v].x > edge ? 1.0f : 0.0f;
}

void maskStroke(Document& d, const glm::vec3& center, float radius, bool erase, Symmetry sym, float strength = 1.0f) {
    DabParams p;
    p.center = center;
    p.viewDir = -glm::normalize(center);
    p.radius = radius;
    p.strength = strength;
    p.invert = erase;
    CHECK(d.sculptor.beginStroke(d.mesh, erase ? "Unmask" : "Mask"));
    for (int i = 0; i < 3; ++i) d.sculptor.dabMask(d.mesh, d.bvh, p, sym);
    UndoRecord r = d.sculptor.endStroke();
    if (!r.empty()) d.undo.push(std::move(r));
}

} // namespace

TEST(mask_stroke_paints_with_symmetry_and_undoes) {
    Document d = makeDoc(makeIcosphere(4));
    const std::vector<glm::vec3> before = d.mesh.positions;
    maskStroke(d, glm::vec3(0.7f, 0.0f, 0.714f), 0.3f, false, Symmetry{true, false, false});
    CHECK(d.mesh.hasMask());
    CHECK(d.mesh.positions == before); // masking never moves vertices
    bool right = false, left = false, farAway = true;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        const glm::vec3& x = d.mesh.positions[v];
        if (glm::distance(x, glm::vec3(0.7f, 0.0f, 0.714f)) < 0.05f) right |= d.mesh.mask[v] > 0.9f;
        if (glm::distance(x, glm::vec3(-0.7f, 0.0f, 0.714f)) < 0.05f) left |= d.mesh.mask[v] > 0.9f;
        if (x.z < -0.2f) farAway &= d.mesh.mask[v] == 0.0f;
    }
    CHECK(right && left && farAway);
    const std::vector<float> painted = d.mesh.mask;

    CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(countMasked(d.mesh, 0.0f) == 0);
    CHECK(d.undo.redo(d.mesh, d.bvh));
    CHECK(d.mesh.mask == painted);

    // Erasing (Ctrl+Alt) on one side only, without symmetry.
    maskStroke(d, glm::vec3(0.7f, 0.0f, 0.714f), 0.3f, true, Symmetry{false, false, false});
    bool rightErased = true, leftKept = false;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        const glm::vec3& x = d.mesh.positions[v];
        if (glm::distance(x, glm::vec3(0.7f, 0.0f, 0.714f)) < 0.05f) rightErased &= d.mesh.mask[v] < 0.1f;
        if (glm::distance(x, glm::vec3(-0.7f, 0.0f, 0.714f)) < 0.05f) leftKept |= d.mesh.mask[v] > 0.9f;
    }
    CHECK(rightErased && leftKept);
    CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(d.mesh.mask == painted);
}

// --- Mask strokes follow the brush: the alpha, and the stamp types (restoreStroke puts a stamp's mask back) ---

namespace {

DabParams alphaMaskDab(const glm::vec3& center, float radius, const BrushAlpha* alpha, const glm::vec3& up = glm::vec3(0, 1, 0)) {
    DabParams p;
    p.center = center;
    p.viewDir = glm::vec3(0, 0, -1);
    p.radius = radius;
    p.strength = 1.0f;
    p.alpha = alpha;
    p.alphaUp = up;
    p.stampFootprint = true;
    return p;
}

uint32_t nearestVertex(const Mesh& m, const glm::vec3& at) {
    uint32_t best = 0;
    for (uint32_t v = 1; v < m.vertexCount(); ++v)
        if (glm::distance(m.positions[v], at) < glm::distance(m.positions[best], at)) best = v;
    return best;
}

// Alpha 1 on the stamp's left half (u < 0), 0 on its right.
BrushAlpha leftHalfAlpha() {
    BrushAlpha a;
    a.name = "LeftHalf";
    a.width = a.height = 64;
    a.values.assign(size_t(64) * 64, 0.0f);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 32; ++x) a.values[size_t(y) * 64 + x] = 1.0f;
    return a;
}

} // namespace

TEST(mask_stroke_invariant_alpha_reaches_the_corners_of_its_square) {
    // Round tip: the point at the square's corner (1.06 radii away) stays free. The Square alpha masks it.
    const glm::vec3 centre(0, 0, 1);
    const float r = 0.5f;
    const BrushAlpha square = BrushAlpha::square();
    for (const bool useAlpha : {false, true}) {
        Document d = makeDoc(makeIcosphere(5));
        const uint32_t corner = nearestVertex(d.mesh, glm::vec3(0.375f, 0.375f, 0.847f));
        const uint32_t middle = nearestVertex(d.mesh, centre);
        CHECK(d.sculptor.beginStroke(d.mesh, "Mask"));
        DabParams p = alphaMaskDab(centre, r, useAlpha ? &square : nullptr);
        p.focal = -1.0f; // Falloff -100: the alpha shows to its square's corners
        d.sculptor.dabMask(d.mesh, d.bvh, p, Symmetry{false, false, false});
        UndoRecord rec = d.sculptor.endStroke();
        if (!rec.empty()) d.undo.push(std::move(rec));
        std::printf("alpha=%d corner mask %.3f middle %.3f\n", int(useAlpha), double(d.mesh.maskAt(corner)), double(d.mesh.maskAt(middle)));
        CHECK(d.mesh.maskAt(middle) > 0.9f);
        if (useAlpha) CHECK(d.mesh.maskAt(corner) > 0.8f);
        else CHECK(d.mesh.maskAt(corner) == 0.0f);
    }
}

TEST(mask_stroke_invariant_alpha_turns_with_the_stroke_and_mirrors) {
    const BrushAlpha half = leftHalfAlpha(); // lit on the stamp's left: screen -x
    const float r = 0.5f;
    Document d = makeDoc(makeIcosphere(5));
    const glm::vec3 centre(0.5f, 0.0f, 0.866f);
    CHECK(d.sculptor.beginStroke(d.mesh, "Mask"));
    d.sculptor.dabMask(d.mesh, d.bvh, alphaMaskDab(centre, r, &half), Symmetry{true, false, false});
    UndoRecord rec = d.sculptor.endStroke();
    if (!rec.empty()) d.undo.push(std::move(rec));
    // The lit half lies towards the plane (x smaller than the centre's); its mirror copy reflects with it.
    float towardPlane = 0.0f, awayFromPlane = 0.0f, mirrorToward = 0.0f, mirrorAway = 0.0f;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        const glm::vec3& x = d.mesh.positions[v];
        if (x.z < 0.0f || std::abs(x.y) > 0.2f) continue;
        if (x.x > 0.15f && x.x < 0.4f) towardPlane = std::max(towardPlane, d.mesh.maskAt(v));
        if (x.x > 0.6f) awayFromPlane = std::max(awayFromPlane, d.mesh.maskAt(v));
        if (x.x < -0.15f && x.x > -0.4f) mirrorToward = std::max(mirrorToward, d.mesh.maskAt(v));
        if (x.x < -0.6f) mirrorAway = std::max(mirrorAway, d.mesh.maskAt(v));
    }
    std::printf("towards %.2f away %.2f mirror towards %.2f away %.2f\n", double(towardPlane), double(awayFromPlane),
                double(mirrorToward), double(mirrorAway));
    CHECK(towardPlane > 0.9f && mirrorToward > 0.9f);
    CHECK(awayFromPlane == 0.0f && mirrorAway == 0.0f);
    // Mirror image: the same mask count each side.
    size_t right = 0, left = 0;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        if (d.mesh.maskAt(v) > 0.5f) (d.mesh.positions[v].x > 0.0f ? right : left)++;
    }
    CHECK(right > 0);
    CHECK(std::abs(double(right) - double(left)) <= 0.03 * double(right));

    // Turned half a circle (alphaUp down), the lit half is on the other side of the centre.
    Document t = makeDoc(makeIcosphere(5));
    CHECK(t.sculptor.beginStroke(t.mesh, "Mask"));
    t.sculptor.dabMask(t.mesh, t.bvh, alphaMaskDab(centre, r, &half, glm::vec3(0, -1, 0)), Symmetry{false, false, false});
    (void)t.sculptor.endStroke();
    float lit = 0.0f, dark = 0.0f;
    for (uint32_t v = 0; v < t.mesh.vertexCount(); ++v) {
        const glm::vec3& x = t.mesh.positions[v];
        if (x.z < 0.0f || std::abs(x.y) > 0.2f) continue;
        if (x.x > 0.6f && x.x < 0.8f) lit = std::max(lit, t.mesh.maskAt(v));
        if (x.x < 0.4f) dark = std::max(dark, t.mesh.maskAt(v));
    }
    CHECK(lit > 0.9f && dark == 0.0f);
}

TEST(mask_stamp_invariant_restore_puts_the_previous_press_back) {
    // Drag Stamp / Slide Stamp: each move restores the stroke, then presses the stamp again. The mask goes back to what it was
    // before the stroke (a half mask here), and one undo step undoes the whole stamp.
    Document d = makeDoc(makeIcosphere(5));
    maskHalf(d.mesh, 0.3f);
    const std::vector<float> start = d.mesh.mask;
    CHECK(d.sculptor.beginStroke(d.mesh, "Mask", -1));
    d.sculptor.dabMask(d.mesh, d.bvh, alphaMaskDab(glm::vec3(-0.5f, 0, 0.866f), 0.4f, nullptr), Symmetry{true, false, false});
    CHECK(d.mesh.mask != start);
    d.sculptor.restoreStroke(d.mesh, d.bvh);
    CHECK(d.mesh.mask == start);
    d.sculptor.dabMask(d.mesh, d.bvh, alphaMaskDab(glm::vec3(0, 0.5f, 0.866f), 0.3f, nullptr), Symmetry{false, false, false});
    d.sculptor.dabMask(d.mesh, d.bvh, alphaMaskDab(glm::vec3(0, 0.5f, 0.866f), 0.3f, nullptr), Symmetry{false, false, false}); // (a re-press)
    d.sculptor.restoreStroke(d.mesh, d.bvh);
    CHECK(d.mesh.mask == start);
    d.sculptor.dabMask(d.mesh, d.bvh, alphaMaskDab(glm::vec3(0, 0.5f, 0.866f), 0.3f, nullptr), Symmetry{false, false, false});
    const std::vector<float> pressed = d.mesh.mask;
    CHECK(pressed != start);
    UndoRecord rec = d.sculptor.endStroke();
    CHECK(!rec.empty());
    d.undo.push(std::move(rec));
    CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(d.mesh.mask == start);
    CHECK(d.undo.redo(d.mesh, d.bvh));
    CHECK(d.mesh.mask == pressed);
}

TEST(mask_stroke_soft_strength_and_hidden) {
    Document d = makeDoc(makeIcosphere(4));
    maskStroke(d, glm::vec3(0, 0, 1), 0.4f, false, Symmetry{false, false, false}, 0.2f);
    const float peak = *std::max_element(d.mesh.mask.begin(), d.mesh.mask.end());
    CHECK(peak > 0.2f && peak < 0.9f); // low strength builds up gradually

    // Hidden triangles' vertices are never masked.
    Document h = makeDoc(makeIcosphere(4));
    h.mesh.ensureHidden();
    for (uint32_t t = 0; t < h.mesh.triangleCount(); ++t) {
        const auto& tri = h.mesh.triangles[t];
        h.mesh.hidden[t] = uint8_t((h.mesh.positions[tri.x].x + h.mesh.positions[tri.y].x + h.mesh.positions[tri.z].x) > 0.0f);
    }
    h.bvh.build(h.mesh);
    maskStroke(h, glm::vec3(0, 0, 1), 0.5f, false, Symmetry{false, false, false});
    bool hiddenUntouched = true, visiblePainted = false;
    for (uint32_t v = 0; v < h.mesh.vertexCount(); ++v) {
        if (h.mesh.vertexHidden(v)) hiddenUntouched &= h.mesh.maskAt(v) == 0.0f;
        else visiblePainted |= h.mesh.maskAt(v) > 0.5f;
    }
    CHECK(hiddenUntouched && visiblePainted);
}

TEST(painted_mask_protects_from_brushes) {
    Document d = makeDoc(makeIcosphere(4));
    maskStroke(d, glm::vec3(0, 0, 1), 0.5f, false, Symmetry{false, false, false});
    CHECK(registry().execute(d, "mask_sharpen", {{"iterations", 10.0}}).ok); // soft edge -> exactly 0 or 1
    const std::vector<glm::vec3> before = d.mesh.positions;
    DabParams p;
    p.center = glm::vec3(0, 0, 1);
    p.radius = 0.9f;
    p.strength = 1.0f;
    for (BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Inflate, BrushType::Smooth}) {
        d.sculptor.beginStroke(d.mesh, "Sculpt");
        for (int i = 0; i < 3; ++i) d.sculptor.dab(d.mesh, d.bvh, type, p, Symmetry{false, false, false});
        d.undo.push(d.sculptor.endStroke());
    }
    bool maskedStill = true, freeMoved = false;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        if (d.mesh.mask[v] >= 1.0f) maskedStill &= d.mesh.positions[v] == before[v];
        else if (d.mesh.mask[v] == 0.0f) freeMoved |= d.mesh.positions[v] != before[v];
    }
    CHECK(countMasked(d.mesh, 0.999f) > 0);
    CHECK(maskedStill && freeMoved);
}

TEST(mask_commands_registered) {
    const std::string schema = registry().toolSchemaJson();
    for (const char* name : {"mask_clear", "mask_all", "mask_invert", "mask_blur", "mask_sharpen", "mask_grow",
                             "mask_shrink", "mask_by_cavity", "mask_by_facegroup", "mask_border", "mask_rect", "mask_lasso"}) {
        CHECK(registry().find(name) != nullptr);
        CHECK(schema.find(std::string("\"") + name + "\"") != std::string::npos);
    }
}

TEST(mask_all_invert_clear_undo) {
    Document d = makeDoc(makeIcosphere(3));
    const size_t n = d.mesh.vertexCount();
    CHECK(registry().execute(d, "mask_all").ok);
    CHECK(countMasked(d.mesh) == n);
    CHECK(d.modified);
    CHECK(registry().execute(d, "mask_invert").ok);
    CHECK(countMasked(d.mesh, 0.0f) == 0);
    CHECK(registry().execute(d, "mask_invert").ok);
    CHECK(countMasked(d.mesh) == n);
    CHECK(registry().execute(d, "mask_clear").ok);
    CHECK(!d.mesh.hasMask()); // clearing frees the attribute
    CHECK(registry().execute(d, "undo").ok);
    CHECK(countMasked(d.mesh) == n);
    CHECK(registry().execute(d, "undo").ok);
    CHECK(countMasked(d.mesh, 0.0f) == 0);
    CHECK(registry().execute(d, "redo").ok);
    CHECK(countMasked(d.mesh) == n);

    // A no-op adds no undo step.
    Document e = makeDoc(makeIcosphere(2));
    CHECK(registry().execute(e, "mask_clear").ok);
    CHECK(!e.undo.canUndo());

    // Invert of a plain mesh masks everything (Ctrl+click on the background).
    CHECK(registry().execute(e, "mask_invert").ok);
    CHECK(countMasked(e.mesh) == e.mesh.vertexCount());

    // Hidden vertices keep their mask through invert / all.
    Document h = makeDoc(makeIcosphere(3));
    h.mesh.ensureHidden();
    for (uint32_t t = 0; t < h.mesh.triangleCount(); ++t) h.mesh.hidden[t] = uint8_t(h.mesh.positions[h.mesh.triangles[t].x].y > 0.5f);
    CHECK(registry().execute(h, "mask_invert").ok);
    bool ok = true;
    for (uint32_t v = 0; v < h.mesh.vertexCount(); ++v) ok &= h.mesh.mask[v] == (h.mesh.vertexHidden(v) ? 0.0f : 1.0f);
    CHECK(ok);
}

TEST(mask_blur_click_passes_grow_by_radius) {
    // 1x: every click as today. 2x: the reach (sqrt of passes) doubles per click: 1, 4, 16, 64 passes.
    for (int k = 0; k < 6; ++k) CHECK(maskBlurClickPasses(1, 1.0f, k, 10000) == 1);
    CHECK(maskBlurClickPasses(1, 2.0f, 0, 10000) == 1);
    CHECK(maskBlurClickPasses(1, 2.0f, 1, 10000) == 4);
    CHECK(maskBlurClickPasses(1, 2.0f, 2, 10000) == 16);
    CHECK(maskBlurClickPasses(1, 2.0f, 3, 10000) == 64);
    CHECK(maskBlurClickPasses(1, 2.0f, 4, 10000) == 100); // the command's limit
    CHECK(maskBlurClickPasses(3, 2.0f, 1, 10000) == 12);
    CHECK(maskBlurClickPasses(1, 9.0f, 1, 10000) == 9);   // growth stops at 3x
    // A dense Part caps the reach (work = passes x vertices), never below the passes asked for.
    CHECK(maskBlurClickPasses(1, 2.0f, 5, 2500000) == 16);
    CHECK(maskBlurClickPasses(1, 2.0f, 5, 40000000) == 1);
    CHECK(maskBlurClickPasses(20, 2.0f, 2, 2500000) == 20);

    // The passes really widen the soft edge: 16 passes soften more of a sphere than 4.
    Document a = makeDoc(makeIcosphere(4));
    Document b = makeDoc(makeIcosphere(4));
    maskHalf(a.mesh);
    maskHalf(b.mesh);
    CHECK(registry().execute(a, "mask_blur", {{"iterations", 4.0}}).ok);
    CHECK(registry().execute(b, "mask_blur", {{"iterations", 16.0}}).ok);
    auto soft = [](const Mesh& m) {
        return std::count_if(m.mask.begin(), m.mask.end(), [](float v) { return v > 0.02f && v < 0.98f; });
    };
    CHECK(soft(b.mesh) > soft(a.mesh));
}

TEST(mask_blur_widening_invariants) {
    // What the widening promises on a dense curved mesh: each longer blur only softens the edge further (it never
    // leaves the mask's own range, never darkens or lights the far side, and stays mirror-symmetric), so a chain of
    // clicks at 1, 4, 16 passes moves the edge smoothly outward.
    Document d = makeDoc(makeIcosphere(5));
    const uint32_t n = d.mesh.vertexCount();
    // (the half's mask: 1 for x > 0, 0 for x < 0 and 0.5 on the plane, so the mask is its own mirror image's inverse)
    auto halfMask = [](Mesh& m) {
        maskHalf(m);
        for (uint32_t v = 0; v < m.vertexCount(); ++v)
            if (std::abs(m.positions[v].x) < 1e-5f) m.mask[v] = 0.5f;
    };
    // The mirror vertex of each (x -> -x), found by position.
    std::map<std::array<int, 3>, uint32_t> byPos;
    auto key = [](const glm::vec3& p) { return std::array<int, 3>{int(std::lround(p.x * 2e4f)), int(std::lround(p.y * 2e4f)), int(std::lround(p.z * 2e4f))}; };
    for (uint32_t v = 0; v < n; ++v) byPos[key(d.mesh.positions[v])] = v;
    std::vector<uint32_t> mirror(n, UINT32_MAX);
    for (uint32_t v = 0; v < n; ++v) {
        glm::vec3 p = d.mesh.positions[v];
        p.x = -p.x;
        auto it = byPos.find(key(p));
        if (it != byPos.end()) mirror[v] = it->second;
    }
    size_t prevSoft = 0;
    float prevReach = 0.0f;
    for (int passes : {1, 4, 16}) {
        Document c = makeDoc(makeIcosphere(5));
        halfMask(c.mesh);
        CHECK(registry().execute(c, "mask_blur", {{"iterations", double(passes)}}).ok);
        const auto& m = c.mesh.mask;
        CHECK(std::all_of(m.begin(), m.end(), [](float v) { return v >= 0.0f && v <= 1.0f; })); // never leaves 0..1
        size_t soft = 0, asym = 0, checked = 0;
        float reach = 0.0f; // the widest distance from the x = 0 plane that a vertex is partly masked
        for (uint32_t v = 0; v < n; ++v) {
            const float x = c.mesh.positions[v].x;
            if (m[v] > 0.02f && m[v] < 0.98f) {
                ++soft;
                reach = std::max(reach, std::abs(x));
            }
            if (mirror[v] != UINT32_MAX && std::abs(x) > 1e-4f) {
                ++checked;
                asym += std::abs(m[v] + m[mirror[v]] - 1.0f) > 1e-3f; // the blur of a half and of its mirror add up to 1
            }
            if (x > 0.0f) CHECK(m[v] >= 0.5f - 1e-4f); // the masked side stays on its side of the edge
            else CHECK(m[v] <= 0.5f + 1e-4f);
        }
        CHECK(checked > n / 2);
        CHECK(asym == 0);
        CHECK(soft > prevSoft);   // more passes soften more vertices ...
        CHECK(reach > prevReach); // ... and reach further from the edge
        prevSoft = soft;
        prevReach = reach;
    }
}

TEST(mask_blur_sharpen_grow_shrink) {
    Document d = makeDoc(makeIcosphere(4));
    maskHalf(d.mesh);
    const size_t masked = countMasked(d.mesh);
    const std::vector<float> original = d.mesh.mask;

    // Blur creates intermediate values along the edge but keeps the overall balance.
    CHECK(registry().execute(d, "mask_blur", {{"iterations", 3.0}}).ok);
    const size_t soft = size_t(std::count_if(d.mesh.mask.begin(), d.mesh.mask.end(), [](float m) { return m > 0.05f && m < 0.95f; }));
    CHECK(soft > 0);
    CHECK(std::all_of(d.mesh.mask.begin(), d.mesh.mask.end(), [](float m) { return m >= 0.0f && m <= 1.0f; }));
    // Sharpen pushes them back towards 0/1.
    CHECK(registry().execute(d, "mask_sharpen", {{"iterations", 6.0}}).ok);
    const size_t softAfter = size_t(std::count_if(d.mesh.mask.begin(), d.mesh.mask.end(), [](float m) { return m > 0.05f && m < 0.95f; }));
    CHECK(softAfter < soft);
    CHECK(registry().execute(d, "undo").ok);
    CHECK(registry().execute(d, "undo").ok);
    CHECK(d.mesh.mask == original);

    CHECK(registry().execute(d, "mask_grow", {{"iterations", 2.0}}).ok);
    const size_t grown = countMasked(d.mesh);
    CHECK(grown > masked);
    CHECK(registry().execute(d, "mask_shrink", {{"iterations", 4.0}}).ok);
    CHECK(countMasked(d.mesh) < masked);
    CHECK(registry().execute(d, "undo").ok);
    CHECK(countMasked(d.mesh) == grown);

    // Shrink of a single masked vertex removes it; grow of an empty mask does nothing.
    Document e = makeDoc(makeIcosphere(2));
    e.mesh.ensureMask();
    e.mesh.mask[0] = 1.0f;
    CHECK(maskShrink(e.mesh, 1));
    CHECK(countMasked(e.mesh, 0.0f) == 0);
    CHECK(!maskGrow(e.mesh, 3));
}

TEST(mask_by_cavity_finds_creases) {
    // A sphere with a band pushed inwards: the rim of the band is concave.
    Mesh m = makeIcosphere(5);
    for (glm::vec3& p : m.positions)
        if (std::abs(p.y) < 0.3f) p *= 0.85f;
    m.recomputeAllNormals();
    Document d = makeDoc(std::move(m));
    CHECK(registry().execute(d, "mask_by_cavity", {{"strength", 1.0}, {"threshold", 0.02}}).ok);
    bool convexFree = true, rimMasked = false;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        const float y = std::abs(d.mesh.positions[v].y);
        const float r = glm::length(d.mesh.positions[v]);
        if (y > 0.6f) convexFree &= d.mesh.mask[v] == 0.0f; // smooth convex caps
        if (r < 0.9f && y > 0.12f) rimMasked |= d.mesh.mask[v] > 0.5f; // bottom of the step at the band's edge
    }
    CHECK(convexFree && rimMasked);

    // Strength scales the result; a huge threshold masks nothing.
    CHECK(registry().execute(d, "mask_by_cavity", {{"strength", 0.4}}).ok);
    CHECK(*std::max_element(d.mesh.mask.begin(), d.mesh.mask.end()) <= 0.4f + 1e-6f);
    CHECK(registry().execute(d, "mask_by_cavity", {{"threshold", 1.0}}).ok);
    CHECK(countMasked(d.mesh, 0.0f) == 0);
    CHECK(registry().execute(d, "undo").ok);
    CHECK(countMasked(d.mesh, 0.0f) > 0);
}

TEST(mask_by_facegroup) {
    Document d = makeDoc(makeIcosphere(3));
    Mesh& m = d.mesh;
    m.ensureFaceGroups();
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const auto& tri = m.triangles[t];
        m.facegroups[t] = (m.positions[tri.x].z + m.positions[tri.y].z + m.positions[tri.z].z) > 0.0f ? 2u : 0u;
    }
    CHECK(registry().execute(d, "mask_by_facegroup", {{"group", 2.0}}).ok);
    bool ok = true;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (m.positions[v].z > 0.2f) ok &= m.mask[v] == 1.0f;
        if (m.positions[v].z < -0.2f) ok &= m.mask[v] == 0.0f;
    }
    CHECK(ok);
    // Replace vs add.
    CHECK(registry().execute(d, "mask_by_facegroup", {{"group", 0.0}}).ok);
    bool replaced = true;
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        if (m.positions[v].z > 0.2f) replaced &= m.mask[v] == 0.0f;
    CHECK(replaced);
    CHECK(registry().execute(d, "mask_by_facegroup", {{"group", 2.0}, {"add", true}}).ok);
    CHECK(countMasked(m) == m.vertexCount());
    CHECK(!registry().execute(d, "mask_by_facegroup", {}).ok); // group is required
    CHECK(registry().execute(d, "undo").ok);
    CHECK(registry().execute(d, "undo").ok);
    CHECK(registry().execute(d, "undo").ok);
    CHECK(countMasked(m, 0.0f) == 0);
}

TEST(screen_polygon_inside_test) {
    // A concave "C" opening to the right, and a long many-sided circle (band lookups).
    const ScreenPolygon c({{-1, -1}, {1, -1}, {1, -0.5f}, {-0.5f, -0.5f}, {-0.5f, 0.5f}, {1, 0.5f}, {1, 1}, {-1, 1}});
    CHECK(c.valid());
    CHECK(c.contains({-0.75f, 0.0f}) && c.contains({0.5f, -0.75f}) && c.contains({0.5f, 0.75f}));
    CHECK(!c.contains({0.25f, 0.0f}) && !c.contains({1.5f, 0.0f}) && !c.contains({0.0f, 1.5f}));
    std::vector<glm::vec2> ring;
    for (int i = 0; i < 400; ++i) {
        const float a = float(i) / 400.0f * 6.2831853f;
        ring.push_back({std::cos(a), std::sin(a)});
    }
    const ScreenPolygon circle(ring);
    int wrong = 0;
    for (int y = -12; y <= 12; ++y)
        for (int x = -12; x <= 12; ++x) {
            const glm::vec2 p(float(x) / 10.0f, float(y) / 10.0f);
            const float r = glm::length(p);
            if (std::abs(r - 1.0f) > 0.02f && circle.contains(p) != (r < 1.0f)) ++wrong;
        }
    CHECK(wrong == 0);
    // Too few points or no area: nothing is inside.
    CHECK(!ScreenPolygon({{0, 0}, {1, 1}}).valid());
    CHECK(!ScreenPolygon({{0, 0}, {1, 0}, {2, 0}}).valid());
}

TEST(mask_rect_and_lasso) {
    Document d = makeDoc(makeIcosphere(3));
    const Mesh& m = d.mesh;
    // Default view: the mesh seen from the front, NDC spanning its bounds. Mask x < 0 (both sides of the sphere).
    CHECK(registry().execute(d, "mask_rect", {{"x0", -1.0}, {"y0", -1.0}, {"x1", 0.0}, {"y1", 1.0}}).ok);
    int wrong = 0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        if (std::abs(m.positions[v].x) > 1e-3f && (m.mask[v] == 1.0f) != (m.positions[v].x < 0.0f)) ++wrong;
    CHECK(wrong == 0 && countMasked(m) > 0);
    CHECK(d.undo.canUndo() && d.modified);

    // Alt (unmask) with a lasso triangle over the bottom-left quarter: there, x < 0 and y < 0, is free again.
    CHECK(registry().execute(d, "mask_lasso", {{"points", std::string("-1.5 0  0 0  0 -1.5  -1.5 -1.5")}, {"unmask", true}}).ok);
    wrong = 0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const glm::vec3 p = m.positions[v];
        if (std::abs(p.x) < 1e-3f || std::abs(p.y) < 1e-3f) continue;
        if ((m.mask[v] == 1.0f) != (p.x < 0.0f && p.y > 0.0f)) ++wrong;
    }
    CHECK(wrong == 0);

    // Undo steps back one selection at a time.
    CHECK(registry().execute(d, "undo").ok);
    wrong = 0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        if (std::abs(m.positions[v].x) > 1e-3f && (m.mask[v] == 1.0f) != (m.positions[v].x < 0.0f)) ++wrong;
    CHECK(wrong == 0);
    CHECK(registry().execute(d, "undo").ok);
    CHECK(countMasked(m, 0.0f) == 0);

    // Partial strength, an explicit identity view (NDC = world), and hidden vertices keep their mask.
    Document h = makeDoc(makeIcosphere(3));
    h.mesh.ensureHidden();
    for (uint32_t t = 0; t < h.mesh.triangleCount(); ++t) h.mesh.hidden[t] = uint8_t(h.mesh.positions[h.mesh.triangles[t].x].y > 0.5f);
    const std::string identity = "1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1";
    CHECK(registry().execute(h, "mask_rect", {{"x0", -2.0}, {"y0", -2.0}, {"x1", 2.0}, {"y1", 2.0}, {"strength", 0.5},
                                              {"view_proj", identity}}).ok);
    bool ok = true;
    for (uint32_t v = 0; v < h.mesh.vertexCount(); ++v) ok &= h.mesh.mask[v] == (h.mesh.vertexHidden(v) ? 0.0f : 0.5f);
    CHECK(ok);

    // A selection that misses changes nothing and adds no undo step; bad arguments are errors.
    Document e = makeDoc(makeIcosphere(2));
    CHECK(registry().execute(e, "mask_rect", {{"x0", 5.0}, {"y0", 5.0}, {"x1", 6.0}, {"y1", 6.0}}).ok);
    CHECK(!e.undo.canUndo());
    CHECK(!registry().execute(e, "mask_lasso", {{"points", std::string("0 0 1 1")}}).ok);
    CHECK(!registry().execute(e, "mask_lasso", {{"points", std::string("0 0 1 1 0 x")}}).ok);
    CHECK(!registry().execute(e, "mask_lasso", {}).ok); // points is required
    CHECK(!registry().execute(e, "mask_rect", {{"view_proj", std::string("1 2 3")}}).ok);
}

TEST(mask_rect_and_lasso_symmetry_and_clear_outside) {
    // #51: with symmetry the mirror image of the shape is masked too, as a mask stroke mirrors. A rectangle over
    // x in -1..-0.4 (the front view spans the bounds) masks x < -0.4*r and, mirrored in X, x > 0.4*r.
    Document d = makeDoc(makeIcosphere(3));
    const Mesh& m = d.mesh;
    const Args rect = {{"x0", -1.0}, {"y0", -1.0}, {"x1", -0.4}, {"y1", 1.0}, {"symmetry", std::string("x")}};
    CHECK(registry().execute(d, "mask_rect", rect).ok);
    int wrong = 0, left = 0, right = 0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const float x = m.positions[v].x;
        if (std::abs(std::abs(x) - 0.4f) < 0.05f) continue; // (the rectangle's edge)
        if ((m.mask[v] == 1.0f) != (std::abs(x) > 0.4f)) ++wrong;
        left += m.mask[v] == 1.0f && x < 0.0f;
        right += m.mask[v] == 1.0f && x > 0.0f;
    }
    CHECK(wrong == 0);
    CHECK(left > 0 && left == right);
    // Y and Z mirror through the same centre; a lasso takes it too. Bad axes are an error.
    Document y = makeDoc(makeIcosphere(3));
    CHECK(registry().execute(y, "mask_lasso", {{"points", std::string("-1.5 0.5  1.5 0.5  1.5 1.5  -1.5 1.5")},
                                               {"symmetry", std::string("Y")}}).ok);
    wrong = 0;
    for (uint32_t v = 0; v < y.mesh.vertexCount(); ++v) {
        const float py = y.mesh.positions[v].y;
        if (std::abs(std::abs(py) - 0.5f) < 0.05f) continue;
        if ((y.mesh.mask[v] == 1.0f) != (std::abs(py) > 0.5f)) ++wrong;
    }
    CHECK(wrong == 0 && countMasked(y.mesh) > 0);
    CHECK(!registry().execute(y, "mask_rect", {{"symmetry", std::string("xw")}}).ok);

    // clear_outside (#48, the classic Ctrl+drag on the background): a shape that covers none of the model clears the
    // mask, as one undo step; one that covers some masks as usual; without it a miss changes nothing.
    const size_t before = countMasked(m);
    CHECK(registry().execute(d, "mask_rect", {{"x0", 5.0}, {"y0", 5.0}, {"x1", 6.0}, {"y1", 6.0}}).ok);
    CHECK(countMasked(m) == before);
    CHECK(registry().execute(d, "mask_rect", {{"x0", 5.0}, {"y0", 5.0}, {"x1", 6.0}, {"y1", 6.0}, {"clear_outside", true}}).ok);
    CHECK(countMasked(m, 0.0f) == 0);
    CHECK(registry().execute(d, "undo").ok);
    CHECK(countMasked(m) == before);
    CHECK(registry().execute(d, "mask_rect", {{"x0", -0.1}, {"y0", -0.1}, {"x1", 0.1}, {"y1", 0.1}, {"clear_outside", true}}).ok);
    CHECK(countMasked(m) > before);
    // Nothing masked and nothing covered: no undo step.
    Document e = makeDoc(makeIcosphere(2));
    CHECK(registry().execute(e, "mask_rect", {{"x0", 5.0}, {"y0", 5.0}, {"x1", 6.0}, {"y1", 6.0}, {"clear_outside", true}}).ok);
    CHECK(!e.undo.canUndo());
    // Hidden parts don't count as covered.
    Document h = makeDoc(makeIcosphere(3));
    maskHalf(h.mesh, 0.5f);
    h.mesh.ensureHidden();
    for (uint32_t t = 0; t < h.mesh.triangleCount(); ++t) {
        const glm::uvec3 tri = h.mesh.triangles[t];
        h.mesh.hidden[t] = uint8_t(h.mesh.positions[tri.x].x < 0.0f || h.mesh.positions[tri.y].x < 0.0f ||
                                   h.mesh.positions[tri.z].x < 0.0f);
    }
    CHECK(registry().execute(h, "mask_rect", {{"x0", -1.0}, {"y0", -1.0}, {"x1", -0.6}, {"y1", 1.0}, {"clear_outside", true}}).ok);
    CHECK(countMasked(h.mesh, 0.0f) == 0);
}

// #61: Mask from the mesh border.
TEST(mask_border_masks_plane_rim_and_rings_widen_it) {
    Document d = makeDoc(makePlane(8)); // 9 x 9 vertices: a rim of 32, then rings of 24, 16, 8 and the centre
    auto onRim = [](const glm::vec3& p) { return std::max(std::abs(p.x), std::abs(p.z)) > 0.99f; };
    CommandResult r = registry().execute(d, "mask_border");
    CHECK(r.ok);
    CHECK(r.message.find("32 border vertices") != std::string::npos);
    CHECK(countMasked(d.mesh) == 32);
    bool rimOnly = true;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) rimOnly &= (d.mesh.mask[v] == 1.0f) == onRim(d.mesh.positions[v]);
    CHECK(rimOnly);
    CHECK(d.undo.canUndo());

    // Two rings: the rim and the ring inside it (replacing the mask), then three soft rings.
    CHECK(registry().execute(d, "mask_border", {{"rings", 2.0}}).ok);
    CHECK(countMasked(d.mesh) == 56);
    CHECK(registry().execute(d, "mask_border", {{"rings", 3.0}, {"soft", true}}).ok);
    CHECK(countMasked(d.mesh, 0.0f) == 56 + 16);
    float rim = 0.0f, inner = 1.0f;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        if (onRim(d.mesh.positions[v])) rim = std::max(rim, d.mesh.mask[v]);
        else if (d.mesh.mask[v] > 0.0f) inner = std::min(inner, d.mesh.mask[v]);
    }
    CHECK(rim == 1.0f && inner < 0.5f); // full on the border, fading inwards

    // Each is one undo step, back to no mask.
    CHECK(registry().execute(d, "undo").ok);
    CHECK(countMasked(d.mesh, 0.0f) == 56 && countMasked(d.mesh, 0.999f) == 56);
    CHECK(registry().execute(d, "undo").ok);
    CHECK(countMasked(d.mesh) == 32);
    CHECK(registry().execute(d, "undo").ok);
    CHECK(countMasked(d.mesh, 0.0f) == 0);

    // Add keeps the current mask; strength sets the value.
    maskHalf(d.mesh, 0.5f);
    const size_t half = countMasked(d.mesh);
    CHECK(registry().execute(d, "mask_border", {{"add", true}, {"strength", 0.25}}).ok);
    CHECK(countMasked(d.mesh) == half);
    CHECK(countMasked(d.mesh, 0.0f) > half);
    // Ring counts are clamped (to 20), which fills this small plane.
    CHECK(registry().execute(d, "mask_border", {{"rings", 1000.0}}).ok);
    CHECK(countMasked(d.mesh) == d.mesh.vertexCount());
}

TEST(mask_border_closed_mesh_masks_nothing) {
    Document d = makeDoc(makeIcosphere(3));
    CommandResult r = registry().execute(d, "mask_border", {{"rings", 3.0}});
    CHECK(r.ok);
    CHECK(r.message.find("No open edges: the mesh is closed") != std::string::npos);
    CHECK(countMasked(d.mesh, 0.0f) == 0);
    CHECK(!d.undo.canUndo());
    // Nor are there face group borders on a mesh of one face group.
    r = registry().execute(d, "mask_border", {{"facegroups", true}});
    CHECK(r.message.find("No open edges") != std::string::npos);
    CHECK(!d.undo.canUndo());
}

TEST(mask_border_facegroup_borders) {
    Document d = makeDoc(makeIcosphere(3));
    Mesh& m = d.mesh;
    m.facegroups.assign(m.triangleCount(), 0);
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3 tri = m.triangles[t];
        m.facegroups[t] = m.positions[tri.x].y + m.positions[tri.y].y + m.positions[tri.z].y > 0.0f ? 1u : 0u;
    }
    CHECK(registry().execute(d, "mask_border", {{"facegroups", true}}).ok);
    const size_t seam = countMasked(m);
    CHECK(seam > 0 && seam < m.vertexCount() / 4);
    bool nearEquator = true;
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        if (m.mask[v] > 0.5f) nearEquator &= std::abs(m.positions[v].y) < 0.25f;
    CHECK(nearEquator);
    CHECK(registry().execute(d, "mask_border", {{"facegroups", true}, {"rings", 3.0}}).ok);
    CHECK(countMasked(m) > seam);
    // Without face groups the closed sphere still has no border to mask.
    CHECK(registry().execute(d, "mask_border").message.find("No open edges") != std::string::npos);
}

TEST(mask_by_peaks_finds_ridges) {
    // The same banded sphere as above: the band's upper and lower rims (where the surface steps in) are ridges.
    Mesh m = makeIcosphere(5);
    for (glm::vec3& p : m.positions)
        if (std::abs(p.y) < 0.3f) p *= 0.85f;
    m.recomputeAllNormals();
    Document d = makeDoc(std::move(m));
    CHECK(registry().execute(d, "mask_by_peaks", {{"strength", 1.0}, {"threshold", 0.02}}).ok);
    bool capsFree = true, ridgeMasked = false, valleyFree = true;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        const float y = std::abs(d.mesh.positions[v].y);
        const float r = glm::length(d.mesh.positions[v]);
        if (y > 0.6f) capsFree &= d.mesh.mask[v] < 0.25f; // a smooth ball is barely convex
        if (r > 0.95f && y > 0.28f && y < 0.36f) ridgeMasked |= d.mesh.mask[v] > 0.5f;
        if (r < 0.9f && y < 0.15f) valleyFree &= d.mesh.mask[v] < 0.5f; // the middle of the band
    }
    CHECK(capsFree);
    CHECK(ridgeMasked);
    CHECK(valleyFree);
    CHECK(registry().execute(d, "undo").ok);
    CHECK(countMasked(d.mesh, 0.0f) == 0);
}

TEST(mask_by_color_and_facing) {
    Document d = makeDoc(makeIcosphere(4));
    Mesh& m = d.mesh;
    // Unpainted meshes are white: white masks everything, red nothing.
    CHECK(registry().execute(d, "mask_by_color", {{"r", 1.0}, {"g", 1.0}, {"b", 1.0}}).ok);
    CHECK(countMasked(m) == m.vertexCount());
    CHECK(registry().execute(d, "mask_by_color", {{"r", 1.0}, {"g", 0.0}, {"b", 0.0}}).ok);
    CHECK(countMasked(m, 0.0f) == 0);
    // Paint the top red: By colour masks just it, and add keeps what was masked.
    m.ensureColors(glm::vec3(1.0f));
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        if (m.positions[v].y > 0.5f) m.colors[v] = glm::vec3(0.9f, 0.05f, 0.05f);
    CHECK(registry().execute(d, "mask_by_color", {{"r", 1.0}, {"g", 0.0}, {"b", 0.0}, {"tolerance", 0.2}}).ok);
    bool exact = true;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) exact &= (m.mask[v] > 0.99f) == (m.positions[v].y > 0.5f);
    CHECK(exact);

    // By facing: +z within 45 degrees is the front cap only; add grows it with the top.
    CHECK(registry().execute(d, "mask_by_facing", {{"x", 0.0}, {"y", 0.0}, {"z", 1.0}, {"angle", 45.0}}).ok);
    bool front = true;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const glm::vec3 n = glm::normalize(m.positions[v]);
        if (n.z > 0.88f) front &= m.mask[v] > 0.99f; // within 30 degrees: fully masked
        if (n.z < 0.7f) front &= m.mask[v] == 0.0f;  // beyond 45 degrees: free
    }
    CHECK(front);
    const size_t frontCount = countMasked(m, 0.0f);
    CHECK(registry().execute(d, "mask_by_facing", {{"x", 0.0}, {"y", 2.0}, {"z", 0.0}, {"angle", 45.0}, {"add", true}}).ok);
    CHECK(countMasked(m, 0.0f) > frontCount);
    CHECK(!registry().execute(d, "mask_by_facing", {{"x", 0.0}, {"y", 0.0}}).ok); // z is required
}

// What a mask marks for the renderer: only the vertices it changed, and that no point moved (Mesh::maskOnlyDirty: nothing packed).
TEST(mask_marks_no_point_for_the_gpu) {
    Document d;
    d.mesh = makeIcosphere(4);
    d.bvh.build(d.mesh);
    Mesh& m = d.mesh;
    const uint32_t nv = uint32_t(m.vertexCount());
    auto marked = [&] { uint32_t n = 0; for (uint32_t v = 0; v < nv; ++v) n += m.vertexDirty(v); return n; };
    m.clearDirty();
    CHECK(!m.maskOnlyDirty);

    CHECK(maskAll(m)); // a new mask: all of it
    CHECK(m.maskOnlyDirty && marked() == nv);
    m.clearDirty();
    CHECK(!m.maskOnlyDirty && marked() == 0);
    CHECK(!maskAll(m)); // nothing changed: nothing marked
    CHECK(!m.maskOnlyDirty && marked() == 0);

    m.mask[7] = 0.0f, m.mask[nv - 1] = 0.25f; // (two vertices off, so two to change)
    CHECK(maskAll(m));
    CHECK(m.maskOnlyDirty && marked() == 2 && m.vertexDirty(7) && m.vertexDirty(nv - 1));
    m.clearDirty();
    CHECK(maskClear(m));
    CHECK(m.maskOnlyDirty && marked() == nv);

    // A point marked too, before or after: the vertices are packed.
    m.markDirty(3);
    CHECK(!m.maskOnlyDirty);
    CHECK(maskAll(m));
    CHECK(!m.maskOnlyDirty);
    m.clearDirty();
    CHECK(maskInvert(m));
    CHECK(m.maskOnlyDirty);
    m.markDirtyRange(10, 20);
    CHECK(!m.maskOnlyDirty);
    m.clearDirty();
    CHECK(maskInvert(m));
    CHECK(m.maskOnlyDirty);
    const std::vector<uint32_t> some = {1, 2, 3};
    m.updateNormals(some);
    CHECK(!m.maskOnlyDirty);

    // Cleared and masked anew before the next frame: what was masked before is marked as well.
    m.clearDirty();
    maskClear(m);
    maskAll(m);
    CHECK(m.maskOnlyDirty && marked() == nv);
}

TEST(mask_undo_marks_no_point_a_stroke_does) {
    Document d;
    d.mesh = makeIcosphere(4);
    d.bvh.build(d.mesh);
    d.mesh.clearDirty();
    CHECK(registry().execute(d, "mask_all", {}).ok);
    CHECK(d.mesh.maskOnlyDirty);
    d.mesh.clearDirty();
    CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(d.mesh.maskOnlyDirty);
    d.mesh.clearDirty();
    CHECK(d.undo.redo(d.mesh, d.bvh));
    CHECK(d.mesh.maskOnlyDirty);
}

// The promise behind "packs no vertex", on a dense curved mesh: a mask moves nothing and turns no normal, a stroke over its edge
// leaves the masked part where it is and marks every vertex it moves, both sides alike; undoing tells the two apart again.
TEST(mask_invariant_moves_no_point_and_holds_under_a_stroke) {
    Document d = geom::denseSphere();
    Mesh& m = d.mesh;
    const Symmetry x{true, false, false};
    const std::vector<uint32_t> mirror = geom::mirrorMapX(m);
    const std::vector<glm::vec3> before = m.positions, normals = m.normals;
    const glm::vec3 at = glm::normalize(glm::vec3(0.5f, 0.1f, 0.86f));
    m.clearDirty();

    maskStroke(d, at, 0.2f, false, x);
    CHECK(m.maskOnlyDirty);
    CHECK(m.positions == before);
    CHECK(m.normals == normals);
    CHECK(countMasked(m, 0.99f) > 1000);
    const std::vector<float> painted = m.mask;
    m.clearDirty();

    // Across the mask's edge, from the middle of it outward.
    CHECK(d.sculptor.beginStroke(m, "Standard"));
    for (const DabParams& p : geom::arc(at, glm::vec3(0.5f, 0.8f, 0.3f), 8, 0.05f, 0.15f, 0.5f, 1.0f, 1.0f))
        d.sculptor.dab(m, d.bvh, BrushType::Standard, p, x);
    d.sculptor.flushDraft(m, d.bvh);
    UndoRecord r = d.sculptor.endStroke();
    CHECK(!r.empty());
    d.undo.push(std::move(r));
    CHECK(!m.maskOnlyDirty);
    size_t moved = 0, maskedMoved = 0, unmarked = 0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (m.positions[v] == before[v]) continue;
        ++moved;
        maskedMoved += painted[v] >= 1.0f;
        unmarked += !m.vertexDirty(v);
    }
    const float mirrored = geom::symmetryError(m, mirror);
    std::printf("  mask, then a stroke over its edge: %zu moved, %zu of them masked, %zu not marked, symmetry %.7f\n", moved, maskedMoved,
                unmarked, mirrored);
    CHECK(moved > 1000);
    CHECK(maskedMoved == 0);
    CHECK(unmarked == 0);
    CHECK(geom::nonFinite(m) == 0);
    CHECK(mirrored < 1e-4f);
    CHECK(m.mask == painted);

    m.clearDirty();
    CHECK(d.undo.undo(m, d.bvh)); // the stroke: points move back
    CHECK(!m.maskOnlyDirty);
    CHECK(m.positions == before);
    m.clearDirty();
    CHECK(d.undo.undo(m, d.bvh)); // the mask: none does
    CHECK(m.maskOnlyDirty);
    CHECK(m.positions == before);
    CHECK(countMasked(m, 0.0f) == 0);
}

// Undoing the first mask leaves a mesh as it was before: no mask at all, not one that holds nothing.
TEST(mask_undone_leaves_no_mask) {
    Document d = makeDoc(makeIcosphere(4));
    const Mesh was = d.mesh;
    const std::string path = (std::filesystem::temp_directory_path() / "sf_undone_mask.sfproj").string();
    // What a saved file gives back.
    const auto reopened = [&] {
        std::string error;
        CHECK(saveProject(path, d, error));
        Document back;
        CHECK(loadProject(path, back, error));
        std::filesystem::remove(path);
        CHECK(back.mesh.positions == was.positions && back.mesh.triangles == was.triangles);
        return back.mesh.mask;
    };
    const auto step = [&](const char* name) {
        const uint64_t stamp = d.mesh.changeStamp;
        d.mesh.clearDirty();
        CHECK(registry().execute(d, name).ok);
        CHECK(d.mesh.dirty()); // (whoever drew or read the mask before must hear of it)
        CHECK(d.mesh.positions == was.positions && d.mesh.triangles == was.triangles);
        d.mesh.clearDirty();
        CHECK(d.mesh.changeStamp != stamp);
    };
    const glm::vec3 at(0.0f, 0.0f, 1.0f);
    const Symmetry none{false, false, false};
    CHECK(!d.mesh.hasMask() && reopened().empty());
    maskStroke(d, at, 0.4f, false, none);
    const std::vector<float> first = d.mesh.mask;
    CHECK(countMasked(d.mesh) > 20);
    const std::vector<float> saved = reopened(); // (a file may keep them rounded)
    CHECK(saved.size() == first.size());
    for (int i = 0; i < 3; ++i) {
        step("undo");
        CHECK(!d.mesh.hasMask() && reopened().empty());
        step("redo");
        CHECK(d.mesh.mask == first);
    }
    CHECK(reopened() == saved);
    // A second one: undone, the first is left.
    maskStroke(d, glm::vec3(1.0f, 0.0f, 0.0f), 0.3f, false, none);
    CHECK(d.mesh.mask != first);
    step("undo");
    CHECK(d.mesh.mask == first);
    // Clear Mask undone and done again.
    CHECK(registry().execute(d, "mask_clear").ok && !d.mesh.hasMask());
    step("undo");
    CHECK(d.mesh.mask == first);
    step("redo");
    CHECK(!d.mesh.hasMask());
    step("undo");
    // Inverted from all masked: that leaves the list as it always did; undone and done again, there is none.
    CHECK(registry().execute(d, "mask_all").ok && registry().execute(d, "mask_invert").ok);
    step("undo");
    CHECK(countMasked(d.mesh) == d.mesh.vertexCount());
    step("redo");
    CHECK(!d.mesh.hasMask());
}

// The eraser takes a share of what is there with every dab. Where that comes to nothing, the end of the stroke leaves no mask; undo and redo as ever.
TEST(mask_rubbed_out_leaves_no_mask) {
    const glm::vec3 at(0.0f, 0.0f, 1.0f);
    const Symmetry none{false, false, false};
    // On a model without one: nothing to undo, and still none.
    Document d = makeDoc(makeIcosphere(4));
    maskStroke(d, at, 0.4f, true, none);
    CHECK(!d.mesh.hasMask() && !d.undo.undo(d.mesh, d.bvh));
    maskStroke(d, at, 0.4f, false, none);
    const std::vector<float> first = d.mesh.mask;
    // A brush far larger than the model: next to all of it goes with each dab.
    int strokes = 0;
    std::vector<float> last;
    for (; d.mesh.hasMask() && strokes < 60; ++strokes) last = d.mesh.mask, maskStroke(d, at, 40.0f, true, none);
    CHECK(!d.mesh.hasMask() && strokes > 0 && strokes < 60);
    CHECK(d.undo.undo(d.mesh, d.bvh) && d.mesh.mask == last);
    CHECK(d.undo.redo(d.mesh, d.bvh) && !d.mesh.hasMask());
    for (int i = 0; i < strokes; ++i) CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(d.mesh.mask == first);
    // (figures, nothing asked of them) As a person does, with a brush three times, twice and as wide as the masked spot. What the shading shows is
    // Clusters.h packMask(): a byte, so nothing under half a 255th.
    for (const float wide : {3.0f, 2.0f, 1.0f}) {
        Document by = makeDoc(makeIcosphere(6));
        maskStroke(by, at, 0.4f, false, none);
        const size_t masked = countMasked(by.mesh, 0.0f);
        for (int n = 1; n <= 32 && by.mesh.hasMask(); ++n) {
            maskStroke(by, at, 0.4f * wide, true, none);
            if ((n & (n - 1)) != 0) continue;
            const float most = by.mesh.hasMask() ? *std::max_element(by.mesh.mask.begin(), by.mesh.mask.end()) : 0.0f;
            std::printf("  rubbed out by hand, brush %.0f x the spot, %2d strokes of 3 dabs: %zu of %zu points still hold something, the most %.3g, shown in the shading: %zu\n", double(wide), n,
                        countMasked(by.mesh, 0.0f), masked, double(most), countMasked(by.mesh, 0.5f / 255.0f));
        }
    }
}

// Where nothing of a mask shows any more after the eraser there is none, and undo gives back every trace. A mask that shows anywhere keeps all it has.
TEST(mask_erased_until_nothing_shows_is_none) {
    const glm::vec3 at(0.0f, 0.0f, 1.0f), beside(0.0f, 0.0f, -1.0f); // (the far side)
    const Symmetry none{false, false, false};
    Document d = makeDoc(makeIcosphere(5));
    maskStroke(d, at, 0.4f, false, none);
    maskStroke(d, beside, 0.3f, false, none, 0.0005f); // (traces the eraser won't touch)
    const std::vector<float> both = d.mesh.mask;
    size_t faint = 0;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) faint += d.mesh.positions[v].z < -0.9f && both[v] > 0.0f && both[v] < kMaskShown;
    CHECK(faint > 10);
    // Rubbed out where it shows: the traces beside go too, in the same step.
    maskStroke(d, at, 1.3f, true, none);
    CHECK(!d.mesh.hasMask());
    for (int i = 0; i < 3; ++i) {
        CHECK(d.undo.undo(d.mesh, d.bvh) && d.mesh.mask == both);
        CHECK(d.undo.redo(d.mesh, d.bvh) && !d.mesh.hasMask());
    }
    CHECK(d.undo.undo(d.mesh, d.bvh) && d.mesh.mask == both);
    // Rubbed thinner only: what shows stays, and so does every trace the eraser didn't touch.
    maskStroke(d, at, 0.4f, true, none);
    CHECK(d.mesh.hasMask() && countMasked(d.mesh, kMaskShown) > 10);
    size_t other = 0;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) other += glm::distance(d.mesh.positions[v], at) > 0.45f && d.mesh.mask[v] != both[v];
    CHECK(other == 0);
    CHECK(d.undo.undo(d.mesh, d.bvh) && d.mesh.mask == both);
    // Undo and redo ask nothing about what shows: back to where only the traces were, and they are there.
    Document f = makeDoc(makeIcosphere(5));
    maskStroke(f, beside, 0.3f, false, none, 0.0005f);
    const std::vector<float> traces = f.mesh.mask;
    CHECK(f.mesh.hasMask() && countMasked(f.mesh, kMaskShown) == 0);
    maskStroke(f, at, 0.4f, false, none);
    CHECK(f.undo.undo(f.mesh, f.bvh) && f.mesh.mask == traces);
    // The eraser where there is nothing to take: they stay as well.
    maskStroke(f, glm::vec3(1.0f, 0.0f, 0.0f), 0.3f, true, none);
    CHECK(f.mesh.mask == traces);
}

// The lightest strokes build a mask up, though the first ones show nothing.
TEST(mask_of_the_lightest_strokes_builds_up) {
    const glm::vec3 at(0.0f, 0.0f, 1.0f);
    Document d = makeDoc(makeIcosphere(5));
    std::vector<float> before(d.mesh.vertexCount(), 0.0f);
    int unseen = 0;
    for (int n = 1; n <= 20; ++n) {
        maskStroke(d, at, 0.4f, false, Symmetry{false, false, false}, 0.0003f);
        CHECK(d.mesh.hasMask());
        size_t less = 0, more = 0;
        for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) less += d.mesh.mask[v] < before[v], more += d.mesh.mask[v] > before[v];
        CHECK(less == 0 && more > 100);
        unseen += countMasked(d.mesh, kMaskShown) == 0;
        before = d.mesh.mask;
    }
    CHECK(unseen >= 2 && unseen < 20);
    CHECK(*std::max_element(d.mesh.mask.begin(), d.mesh.mask.end()) > 5.0f * kMaskShown);
}
