// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Vertex paint (Paint brush, fills, cavity paint, colour commands, PLY/USD
// export) and the built-in Lit Sphere materials.
#include "TestHarness.h"

#include "core/BrushAlpha.h"
#include "core/Commands.h"
#include "core/Image.h"
#include "core/LitSphere.h"
#include "core/PaintLayer.h"
#include "core/VertexPaint.h"
#include "core/Primitives.h"
#include "core/Trash.h"
#include "core/Vdm.h"
#include "io/PlyIO.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

using namespace sf;

namespace {

bool near(const glm::vec3& a, const glm::vec3& b, float eps = 1e-3f) { return glm::all(glm::lessThan(glm::abs(a - b), glm::vec3(eps))); }

uint32_t nearestVertex(const Mesh& m, const glm::vec3& p) {
    uint32_t best = 0;
    for (uint32_t v = 1; v < m.vertexCount(); ++v)
        if (glm::distance(m.positions[v], p) < glm::distance(m.positions[best], p)) best = v;
    return best;
}

DabParams paintParams(const glm::vec3& center, float radius) {
    DabParams p;
    p.center = center;
    p.viewDir = -glm::normalize(center);
    p.radius = radius;
    p.strength = 1.0f;
    return p;
}

const glm::vec3 kRed(1.0f, 0.0f, 0.0f);

} // namespace

TEST(vertexpaint_parse_color) {
    glm::vec3 c;
    CHECK(parseColor("#ff0000", c) && near(c, kRed));
    CHECK(parseColor(" #F00 ", c) && near(c, kRed));
    CHECK(parseColor("00ff00", c) && near(c, glm::vec3(0, 1, 0)));
    CHECK(parseColor("Red", c) && c.x > 0.5f && c.y < 0.05f);
    CHECK(parseColor("255,0,0", c) && near(c, kRed));
    CHECK(parseColor("0.5 0.5 0.5", c) && near(c, srgbToLinear(glm::vec3(0.5f))));
    CHECK(!parseColor("nope", c));
    CHECK(!parseColor("#12345", c));
    CHECK(!parseColor("1,2", c));
    CHECK(!parseColor("1,2,3,4", c));
    CHECK(!parseColor("", c));
    CHECK(colorToHex(srgbToLinear(glm::vec3(0.5f, 1.0f, 0.0f))) == "#80ff00");
    CHECK(parseColor(colorToHex(srgbToLinear(glm::vec3(0.2f, 0.4f, 0.6f))), c) &&
          near(linearToSrgb(c), glm::vec3(0.2f, 0.4f, 0.6f), 3e-3f));
}

TEST(vertexpaint_brush_falloff_symmetry_mask_undo) {
    Document doc = makeDoc(makeIcosphere(4));
    Mesh& m = doc.mesh;
    const std::vector<glm::vec3> before = m.positions;
    // Mask the upper half.
    m.ensureMask();
    for (uint32_t v = 0; v < m.vertexCount(); ++v) m.mask[v] = m.positions[v].y > 0.05f ? 1.0f : 0.0f;

    const uint32_t centre = nearestVertex(m, {1, 0, 0}), mirror = nearestVertex(m, {-1, 0, 0});
    const uint32_t masked = nearestVertex(m, {0.97f, 0.24f, 0}), far = nearestVertex(m, {0, 0, 1});
    CHECK(!m.hasColors());
    CHECK(doc.sculptor.beginStroke(m, "Paint"));
    const size_t n = paintDab(doc.sculptor, m, doc.bvh, paintParams(m.positions[centre], 0.5f), kRed, Symmetry{});
    doc.undo.push(doc.sculptor.endStroke());
    CHECK(n > 0 && m.hasColors() && m.colors.size() == m.vertexCount());
    CHECK(near(m.colors[centre], kRed, 0.02f));
    CHECK(near(m.colors[mirror], kRed, 0.05f)); // X symmetry is on by default
    CHECK(m.colors[masked] == glm::vec3(1.0f));
    CHECK(m.colors[far] == glm::vec3(1.0f));
    // Falloff: a vertex half-way out is painted less than the centre.
    const uint32_t mid = nearestVertex(m, glm::normalize(glm::vec3(1, -0.1f, 0.25f)));
    CHECK(m.colors[mid].y > m.colors[centre].y && m.colors[mid].y < 1.0f);
    CHECK(m.positions == before); // paint never sculpts

    CHECK(doc.undo.undo(m, doc.bvh));
    bool allWhite = true;
    for (const auto& c : m.colors) allWhite = allWhite && c == glm::vec3(1.0f);
    CHECK(allWhite);
    CHECK(doc.undo.redo(m, doc.bvh));
    CHECK(near(m.colors[centre], kRed, 0.02f));

    // Without an active stroke nothing happens.
    CHECK(paintDab(doc.sculptor, m, doc.bvh, paintParams(m.positions[far], 0.5f), kRed, Symmetry{}) == 0);
}

TEST(vertexpaint_invert_hidden_front_faces) {
    Document doc = makeDoc(makeIcosphere(3));
    Mesh& m = doc.mesh;
    m.ensureColors(kRed);
    const uint32_t v = nearestVertex(m, {0, 0, 1});
    // Hide the triangles around one vertex near the dab, off-centre.
    const uint32_t hiddenV = nearestVertex(m, glm::normalize(glm::vec3(0.15f, 0, 1)));
    m.ensureHidden();
    for (uint32_t t : m.vertexTriangles(hiddenV)) m.hidden[t] = 1;
    doc.sculptor.beginStroke(m, "Paint");
    DabParams p = paintParams(m.positions[v], 0.4f);
    p.invert = true; // Alt: back to white
    paintDab(doc.sculptor, m, doc.bvh, p, glm::vec3(0, 0, 1), Symmetry{false, false, false});
    // Front faces only: a dab "seen" from behind the sphere paints nothing.
    DabParams back = paintParams(m.positions[v], 0.4f);
    back.viewDir = glm::vec3(0, 0, 1);
    back.frontFacesOnly = true;
    const size_t backCount = paintDab(doc.sculptor, m, doc.bvh, back, glm::vec3(0, 1, 0), Symmetry{false, false, false});
    doc.undo.push(doc.sculptor.endStroke());
    CHECK(m.colors[v].y > 0.9f && m.colors[v].z > 0.9f); // painted towards white, not blue
    CHECK(m.colors[hiddenV] == kRed);
    CHECK(backCount == 0);
}

TEST(vertexpaint_with_sculpt_is_one_undo_step) {
    Document doc = makeDoc(makeIcosphere(3));
    Mesh& m = doc.mesh;
    const std::vector<glm::vec3> before = m.positions;
    const uint32_t v = nearestVertex(m, {0, 1, 0});
    DabParams p = paintParams(m.positions[v], 0.4f);
    doc.sculptor.beginStroke(m, "Standard");
    doc.sculptor.dab(m, doc.bvh, BrushType::Standard, p, Symmetry{});
    paintDab(doc.sculptor, m, doc.bvh, p, kRed, Symmetry{});
    UndoRecord r = doc.sculptor.endStroke();
    CHECK(!r.positions.empty() && !r.colors.empty());
    doc.undo.push(std::move(r));
    CHECK(m.positions != before && m.colors[v] != glm::vec3(1.0f));
    doc.undo.undo(m, doc.bvh);
    CHECK(m.positions == before && m.colors[v] == glm::vec3(1.0f));
}

TEST(vertexpaint_fill_and_clear_commands) {
    CommandRegistry reg;
    Document doc = makeDoc(makeIcosphere(3));
    Mesh& m = doc.mesh;
    CHECK(!reg.execute(doc, "paint_fill", {{"area", std::string("masked")}}).ok); // nothing masked
    CHECK(!reg.execute(doc, "paint_fill", {{"color", std::string("not a colour")}}).ok);
    CHECK(!reg.execute(doc, "paint_fill", {{"area", std::string("sideways")}}).ok);
    CHECK(!m.hasColors());

    // Default: the current colour over the unmasked area (= whole mesh without a mask).
    CHECK(reg.execute(doc, "set_color", {{"color", std::string("#0000ff")}}).ok);
    CHECK(near(doc.paintColor, glm::vec3(0, 0, 1)));
    CHECK(reg.execute(doc, "paint_fill").ok);
    CHECK(reg.execute(doc, "undo").ok && !m.hasColors()); // the first fill's undo removes vertex paint again
    CHECK(reg.execute(doc, "redo").ok && m.hasColors());
    CHECK(std::all_of(m.colors.begin(), m.colors.end(), [](const glm::vec3& c) { return near(c, glm::vec3(0, 0, 1)); }));

    m.ensureMask();
    for (uint32_t v = 0; v < m.vertexCount(); ++v) m.mask[v] = m.positions[v].x > 0.0f ? 1.0f : 0.0f;
    const uint32_t right = nearestVertex(m, {1, 0, 0}), left = nearestVertex(m, {-1, 0, 0});
    CHECK(reg.execute(doc, "paint_fill", {{"color", std::string("red")}, {"area", std::string("masked")}}).ok);
    CHECK(m.colors[right].x > 0.5f && m.colors[right].z < 0.05f && near(m.colors[left], glm::vec3(0, 0, 1)));
    CHECK(reg.execute(doc, "paint_fill", {{"r", 1.0}, {"g", 1.0}, {"b", 1.0}, {"strength", 0.5}}).ok); // unmasked, half
    CHECK(near(m.colors[left], glm::vec3(0.5f, 0.5f, 1.0f)) && m.colors[right].z < 0.05f);
    CHECK(reg.execute(doc, "paint_fill", {{"color", std::string("#00ff00")}, {"area", std::string("all")}}).ok);
    CHECK(near(m.colors[right], glm::vec3(0, 1, 0)) && near(m.colors[left], glm::vec3(0, 1, 0)));

    // Each fill is one undo step.
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(near(m.colors[left], glm::vec3(0.5f, 0.5f, 1.0f)));
    CHECK(reg.execute(doc, "paint_clear").ok);
    CHECK(!m.hasColors());
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(m.hasColors() && near(m.colors[left], glm::vec3(0.5f, 0.5f, 1.0f)));
    CHECK(reg.execute(doc, "redo").ok && !m.hasColors());
    CHECK(reg.execute(doc, "paint_clear").ok); // no-op when there is nothing to clear

    CHECK(!reg.execute(doc, "set_color").ok);
    CHECK(!reg.execute(doc, "set_color", {{"color", std::string("#zzz")}}).ok);
    CHECK(reg.execute(doc, "set_color", {{"r", 255.0}, {"g", 0.0}, {"b", 0.0}}).ok && near(doc.paintColor, kRed));
}

// Line Gradient (#99): left to right across the front view, the mask respected, one undo step per gradient.
TEST(vertexpaint_line_gradient) {
    CommandRegistry reg;
    Document doc = makeDoc(makeIcosphere(3));
    Mesh& m = doc.mesh;
    const uint32_t left = nearestVertex(m, {-1, 0, 0}), right = nearestVertex(m, {1, 0, 0}), mid = nearestVertex(m, {0, 0, 1});
    CHECK(!reg.execute(doc, "paint_gradient", {{"x0", 0.2}, {"y0", 0.1}, {"x1", 0.2}, {"y1", 0.1}}).ok); // no line
    CHECK(!reg.execute(doc, "paint_gradient", {{"to", std::string("not a colour")}}).ok);
    CHECK(!m.hasColors());

    CHECK(reg.execute(doc, "paint_gradient", {{"color", std::string("#ff0000")}, {"to", std::string("#0000ff")}}).ok);
    CHECK(near(m.colors[left], kRed) && near(m.colors[right], glm::vec3(0, 0, 1)));
    const glm::vec3 half = srgbToLinear(glm::vec3(0.5f, 0.0f, 0.5f)); // blended as display colours
    CHECK(near(m.colors[mid], half, 0.05f));
    CHECK(near(m.colors[nearestVertex(m, {0, 0, -1})], m.colors[mid], 0.05f)); // a ramp through the whole Part
    CHECK(reg.execute(doc, "undo").ok && !m.hasColors());
    CHECK(reg.execute(doc, "redo").ok && near(m.colors[left], kRed));

    // To clear: the start colour fades out over what is there; masked vertices keep their paint.
    m.ensureMask();
    for (uint32_t v = 0; v < m.vertexCount(); ++v) m.mask[v] = m.positions[v].y > 0.5f ? 1.0f : 0.0f;
    const uint32_t top = nearestVertex(m, {0, 1, 0});
    const glm::vec3 topBefore = m.colors[top];
    CHECK(reg.execute(doc, "paint_gradient", {{"color", std::string("#00ff00")}, {"x0", 0.0}, {"y0", -1.0}, {"x1", 0.0}, {"y1", 1.0}}).ok);
    CHECK(near(m.colors[nearestVertex(m, {0, -1, 0})], glm::vec3(0, 1, 0)));
    CHECK(near(m.colors[top], topBefore));
    CHECK(m.colors[mid].y > 0.1f && m.colors[mid].y < 0.9f && m.colors[mid].x > 0.05f); // half green over the old ramp
    CHECK(reg.execute(doc, "undo").ok && near(m.colors[mid], half, 0.05f));

    // Masked only, and hidden faces are never painted.
    CHECK(reg.execute(doc, "paint_gradient", {{"color", std::string("white")}, {"to", std::string("white")}, {"area", std::string("masked")}}).ok);
    CHECK(near(m.colors[top], glm::vec3(1.0f)) && near(m.colors[left], kRed));
    m.ensureHidden();
    for (uint32_t t : m.vertexTriangles(left)) m.hidden[t] = 1;
    CHECK(reg.execute(doc, "paint_gradient", {{"color", std::string("black")}, {"to", std::string("black")}, {"area", std::string("all")}}).ok);
    CHECK(near(m.colors[left], kRed) && near(m.colors[right], glm::vec3(0.0f)) && near(m.colors[top], glm::vec3(0.0f)));
}

TEST(vertexpaint_fill_skips_hidden) {
    Mesh m = makeIcosphere(2);
    m.ensureHidden();
    const uint32_t v = nearestVertex(m, {0, 1, 0});
    for (uint32_t t : m.vertexTriangles(v)) m.hidden[t] = 1;
    paintFill(m, kRed, PaintArea::All);
    CHECK(m.colors[v] == glm::vec3(1.0f) && m.colors[nearestVertex(m, {0, -1, 0})] == kRed);
}

TEST(vertexpaint_from_cavity) {
    Mesh m = makeIcosphere(4);
    // Push one vertex in to make a dent; the rest of the sphere is convex.
    const uint32_t dent = nearestVertex(m, {0, 0, 1}), far = nearestVertex(m, {0, 0, -1});
    m.positions[dent] *= 0.97f;
    m.recomputeAllNormals();
    const std::vector<float> cav = cavityMap(m, 0);
    CHECK(cav[dent] > 0.5f && cav[far] == 0.0f);
    CHECK(*std::min_element(cav.begin(), cav.end()) >= 0.0f && *std::max_element(cav.begin(), cav.end()) <= 1.0f);

    CommandRegistry reg;
    Document doc = makeDoc(m);
    CHECK(reg.execute(doc, "paint_from_cavity", {{"smoothing", 0.0}, {"strength", 1.0}}).ok);
    CHECK(doc.mesh.colors[dent].x < 0.5f && doc.mesh.colors[far] == glm::vec3(1.0f));
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(!doc.mesh.hasColors()); // undo of the first colour edit removes vertex paint
    // Masked vertices keep their colour.
    doc.mesh.ensureMask();
    doc.mesh.mask[dent] = 1.0f;
    CHECK(reg.execute(doc, "paint_from_cavity", {{"smoothing", 0.0}, {"color", std::string("#ff0000")}}).ok);
    CHECK(doc.mesh.colors[dent] == glm::vec3(1.0f));
}

TEST(vertexpaint_sample_color) {
    Mesh m = makeIcosphere(1);
    m.ensureColors(glm::vec3(0.0f));
    const glm::uvec3 t = m.triangles[0];
    m.colors[t.x] = glm::vec3(1, 0, 0);
    m.colors[t.y] = glm::vec3(0, 1, 0);
    m.colors[t.z] = glm::vec3(0, 0, 1);
    CHECK(near(sampleColor(m, 0, m.positions[t.y]), glm::vec3(0, 1, 0)));
    const glm::vec3 centre = (m.positions[t.x] + m.positions[t.y] + m.positions[t.z]) / 3.0f;
    CHECK(near(sampleColor(m, 0, centre), glm::vec3(1.0f / 3.0f)));
    CHECK(sampleColor(m, uint32_t(m.triangleCount()), centre) == glm::vec3(1.0f)); // out of range
}

TEST(vertexpaint_export_ply_and_usd) {
    CommandRegistry reg;
    Document doc = makeDoc(makeIcosphere(3));
    const std::string plain = tempPath("sf_vertexpaint_plain.ply"), painted = tempPath("sf_vertexpaint.ply");
    CHECK(reg.execute(doc, "export_ply", {{"path", plain}}).ok);
    for (uint32_t v = 0; v < doc.mesh.vertexCount(); ++v) {
        doc.mesh.ensureColors();
        doc.mesh.colors[v] = srgbToLinear(glm::clamp(doc.mesh.positions[v] * 0.5f + 0.5f, 0.0f, 1.0f));
    }
    CHECK(reg.execute(doc, "export_ply", {{"path", painted}}).ok);

    Mesh a, b;
    SplatCloud splats;
    PlyContent content;
    std::string err;
    CHECK(loadPly(plain, a, splats, content, err) && content == PlyContent::Mesh);
    CHECK(a.triangleCount() == doc.mesh.triangleCount() && !a.hasColors());
    CHECK(loadPly(painted, b, splats, content, err) && content == PlyContent::Mesh);
    CHECK(b.vertexCount() == doc.mesh.vertexCount() && b.hasColors());
    bool same = b.vertexCount() == doc.mesh.vertexCount();
    for (uint32_t v = 0; same && v < b.vertexCount(); ++v) {
        const uint32_t o = nearestVertex(doc.mesh, b.positions[v]);
        same = near(linearToSrgb(b.colors[v]), linearToSrgb(doc.mesh.colors[o]), 0.5f / 255.0f + 1e-4f);
    }
    CHECK(same);

    const std::string usd = tempPath("sf_vertexpaint.usda");
    CHECK(reg.execute(doc, "export_usd", {{"path", usd}}).ok);
    std::ifstream f(usd);
    std::stringstream text;
    text << f.rdbuf();
    CHECK(text.str().find("color3f[] primvars:displayColor") != std::string::npos);
    CHECK(text.str().find("UsdPrimvarReader_float3") != std::string::npos);
    CHECK(text.str().find("inputs:diffuseColor.connect") != std::string::npos);
    f.close();
    CHECK(!reg.execute(doc, "export_ply", {{"path", tempPath("no_such_dir_sf/x/y.ply")}}).ok);
    std::filesystem::remove(plain);
    std::filesystem::remove(painted);
    std::filesystem::remove(usd);
}

TEST(vertexpaint_commands_in_schema) {
    CommandRegistry reg;
    const std::string schema = reg.toolSchemaJson();
    for (const char* name : {"set_color", "paint_fill", "paint_gradient", "paint_clear", "paint_from_cavity", "export_ply"}) {
        CHECK(reg.find(name) != nullptr);
        CHECK(schema.find(std::string("\"") + name + "\"") != std::string::npos);
    }
}

TEST(litsphere_builtin_materials) {
    CHECK(builtinLitSphereCount() >= 8);
    for (int i = 0; i < builtinLitSphereCount(); ++i) {
        CHECK(std::string(litsphereName(i)).size() > 0);
        CHECK(findLitSphere(litsphereName(i)) == i);
        for (int j = 0; j < i; ++j) CHECK(std::string(litsphereName(i)) != litsphereName(j));
    }
    CHECK(findLitSphere("red wax") >= 0 && findLitSphere("RedWax") == findLitSphere("Red Wax"));
    CHECK(findLitSphere("chrome") >= 0 && findLitSphere("unobtainium") == -1);
    CHECK(generateLitSphere(-1).empty() && generateLitSphere(builtinLitSphereCount()).empty() && generateLitSphere(0, 0).empty());

    const int size = 64;
    auto pixel = [&](const std::vector<uint8_t>& img, int i, int j) {
        const uint8_t* p = img.data() + (size_t(j) * size + size_t(i)) * 4;
        return glm::ivec4(p[0], p[1], p[2], p[3]);
    };
    const std::vector<uint8_t> wax = generateLitSphere(findLitSphere("Red Wax"), size);
    CHECK(wax.size() == size_t(size) * size * 4);
    const glm::ivec4 c = pixel(wax, size / 2, size / 2);
    CHECK(c.x > c.y + 40 && c.x > c.z + 40 && c.w == 255); // red
    // Lit from the upper left: that side of the sphere is brighter than the lower right (rows are bottom-up).
    const glm::ivec4 lit = pixel(wax, size / 4, size * 3 / 4), dark = pixel(wax, size * 3 / 4, size / 4);
    CHECK(lit.x > dark.x);
    // Corners repeat the rim instead of being undefined.
    CHECK(pixel(wax, 0, 0).w == 255);
    const std::vector<uint8_t> chrome = generateLitSphere(findLitSphere("Chrome"), size);
    CHECK(chrome != wax);
    const glm::ivec4 cc = pixel(chrome, size / 2, size / 2);
    CHECK(std::abs(cc.x - cc.z) < 40); // neutral metal
    // Deterministic.
    CHECK(generateLitSphere(findLitSphere("Chrome"), size) == chrome);

    // Sculpt, the readability-first material, comes first: a neutral warm clay with a strong key from the upper
    // left (a clear light-to-shadow range, so slopes read), and the deepest cavity shading of them all.
    CHECK(findLitSphere("sculpt") == 0);
    const std::vector<uint8_t> sculpt = generateLitSphere(0, size);
    const glm::ivec4 sc = pixel(sculpt, size / 2, size / 2);
    CHECK(sc.x >= sc.z && sc.x - sc.z < 60);
    CHECK(pixel(sculpt, size / 4, size * 3 / 4).x > pixel(sculpt, size * 3 / 4, size / 4).x + 60);
    for (int i = 1; i < 8; ++i) CHECK(litsphereCavity(0).crease > litsphereCavity(i).crease); // (of the first eight)

    // Soft Clay, the default (the eighth: the looks after it are new): a matte warm light grey, lit
    // from the upper left, with no highlight anywhere near white.
    CHECK(defaultLitSphere() == findLitSphere("soft clay") && defaultLitSphere() == 7);
    const std::vector<uint8_t> clay = generateLitSphere(defaultLitSphere(), size);
    const glm::ivec4 cl = pixel(clay, size / 2, size / 2);
    CHECK(cl.x >= cl.z && cl.x - cl.z < 30 && cl.x > 120);
    CHECK(pixel(clay, size / 4, size * 3 / 4).x > pixel(clay, size * 3 / 4, size / 4).x + 40);
    int brightest = 0;
    for (size_t k = 0; k < clay.size(); k += 4) brightest = std::max(brightest, int(clay[k]));
    CHECK(brightest < 225);
    CHECK(litsphereCavity(-1).crease > 0.0f && litsphereCavity(builtinLitSphereCount()).crease == litsphereCavity(-1).crease);
    // A light mesh gets less of it (its per-vertex creases show as polygon-sized diamonds); from the default sphere up, all.
    CHECK(litsphereCavityShare(0) == kCavityLightShare && litsphereCavityShare(kCavityLightTriangles) == kCavityLightShare);
    CHECK(litsphereCavityShare(81920) == 1.0f && litsphereCavityShare(20'000'000) == 1.0f);
    for (size_t n = kCavityLightTriangles; n < kCavityFullTriangles; n += 1000)
        CHECK(litsphereCavityShare(n + 1000) >= litsphereCavityShare(n) && litsphereCavityShare(n + 1000) - litsphereCavityShare(n) < 0.2f);
    // The pickers list the default first, then every other Lit Sphere once, in index order.
    CHECK(litsphereInListOrder(0) == defaultLitSphere() && litsphereInListOrder(1) == 0);
    CHECK(litsphereInListOrder(-1) == -1 && litsphereInListOrder(builtinLitSphereCount()) == -1);
    std::vector<int> listed;
    for (int k = 0; k < builtinLitSphereCount(); ++k) listed.push_back(litsphereInListOrder(k));
    std::sort(listed.begin(), listed.end());
    for (int i = 0; i < builtinLitSphereCount(); ++i) CHECK(listed[size_t(i)] == i);
}

TEST(litsphere_custom_images) {
    // A lit-sphere image of our own (#15): a 48 x 32 PNG (cropped to its centred 32 x 32), green on the right.
    Image img;
    img.width = 48;
    img.height = 32;
    img.rgba.assign(size_t(48) * 32 * 4, 255);
    for (int y = 0; y < 32; ++y)
        for (int x = 0; x < 48; ++x) {
            uint8_t* p = &img.rgba[(size_t(y) * 48 + size_t(x)) * 4];
            p[0] = uint8_t(x < 24 ? 200 : 20);
            p[1] = uint8_t(x < 24 ? 30 : 220);
            p[2] = uint8_t(y < 16 ? 10 : 90); // top half differs from the bottom half
        }
    const std::string dir = tempPath("sf_litspheres_test");
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    std::string err;
    CHECK(img.savePng(dir + "/Green Gold.png", err));
    { std::ofstream(dir + "/broken.jpg") << "not an image"; }
    { std::ofstream(dir + "/notes.txt") << "ignored"; }

    const int before = litsphereCount();
    const std::vector<std::string> messages = loadLitSphereFolders({dir});
    CHECK(messages.size() == 1 && messages[0].find("broken.jpg") != std::string::npos);
    const int i = findLitSphere("green gold");
    CHECK(i == before && litsphereCount() == before + 1 && isCustomLitSphere(i) && !isCustomLitSphere(0));
    const CustomLitSphere* c = customLitSphere(i);
    CHECK(c && c->size == 32 && c->rgba.size() == size_t(32) * 32 * 4 && c->path.find("Green Gold.png") != std::string::npos);
    // Rows bottom-up like the built-ins: row 0 is the image's bottom row (blue 90); the crop keeps x 8..39.
    CHECK(c->rgba[2] == 90 && c->rgba[(size_t(31) * 32) * 4 + 2] == 10);
    CHECK(c->rgba[0] == 200 && c->rgba[(size_t(31)) * 4 + 1] == 220);
    CHECK(litsphereInListOrder(i) == i && litsphereKey(i).find("Green Gold#") == 0);
    CHECK(generateLitSphere(i, 16).size() == size_t(16) * 16 * 4);

    // Loading the same name again replaces its pixels (same index); a built-in's name is kept for the built-in.
    const uint64_t revision = litsphereRevision(), hash = c->hash;
    CustomLitSphere again;
    CHECK(readLitSphereImage(dir + "/Green Gold.png", again, err));
    again.rgba[0] = 1;
    again.hash = 0;
    CHECK(addCustomLitSphere(again) == i && litsphereRevision() != revision && customLitSphere(i)->hash != hash);
    CustomLitSphere chrome = again;
    chrome.name = "Chrome";
    const int ci = addCustomLitSphere(chrome);
    CHECK(std::string(litsphereName(ci)) == "Chrome 2" && findLitSphere("Chrome") < builtinLitSphereCount());

    // PNG round trip (what projects embed) keeps the pixels exactly.
    std::vector<uint8_t> png;
    CHECK(!encodeLitSpherePng(0, png)); // built-ins aren't embedded
    CHECK(encodeLitSpherePng(i, png));
    CustomLitSphere back;
    CHECK(decodeLitSphereImage(png.data(), png.size(), back, err) && back.hash == customLitSphere(i)->hash);
    CHECK(findLitSphereByHash(back.hash) == i);

    // OpenEXR, linear light: 1.0 is white, 0.5 is sRGB 188, values above 1 clamp.
    VectorDisplacement exr;
    exr.width = exr.height = 16;
    exr.vectors.assign(256, glm::vec3(0.5f, 1.0f, 4.0f));
    CHECK(writeVdmExr(dir + "/Linear.exr", exr, err));
    CustomLitSphere lin;
    CHECK(readLitSphereImage(dir + "/Linear.exr", lin, err) && lin.size == 16 && lin.name == "Linear");
    CHECK(std::abs(int(lin.rgba[0]) - 188) <= 1 && lin.rgba[1] == 255 && lin.rgba[2] == 255);

    // Too small, or not an image at all.
    Image tiny;
    tiny.width = tiny.height = 8;
    tiny.rgba.assign(8 * 8 * 4, 128);
    CHECK(tiny.savePng(dir + "/tiny.png", err));
    CHECK(!readLitSphereImage(dir + "/tiny.png", lin, err) && err.find("too small") != std::string::npos);
    CHECK(!readLitSphereImage(dir + "/missing.png", lin, err));
    CHECK(isLitSphereFile("a/B.EXR") && isLitSphereFile("x.jpeg") && !isLitSphereFile("x.sfbrush"));
    std::filesystem::remove_all(dir);
}

TEST(litsphere_remove_and_trash) {
    // Removing keeps the index taken (the renderer and the view refer to Lit Spheres by index) but takes the Lit Sphere
    // out of the lists and lookups; loading the same name again brings it back at that index.
    CustomLitSphere m;
    m.name = "Removable";
    m.size = 16;
    m.rgba.assign(16 * 16 * 4, 77);
    m.path = "/somewhere/Removable.png";
    const int i = addCustomLitSphere(m);
    CHECK(isLitSphereListed(i) && findLitSphereByPath("/somewhere/Removable.png") == i);
    const uint64_t revision = litsphereRevision();
    CHECK(removeCustomLitSphere(i) && !removeCustomLitSphere(i) && !removeCustomLitSphere(0));
    CHECK(litsphereRevision() != revision && isCustomLitSphere(i) && !isLitSphereListed(i));
    CHECK(findLitSphere("removable") == -1 && findLitSphereByPath(m.path) == -1 && findLitSphereByHash(customLitSphere(i)->hash) == -1);
    const int count = litsphereCount();
    CHECK(addCustomLitSphere(m) == i && isLitSphereListed(i) && litsphereCount() == count);

#if !defined(_WIN32) && !defined(__APPLE__)
    // The freedesktop trash: the file moves to $XDG_DATA_HOME/Trash/files with a .trashinfo saying where it was.
    const std::string root = tempPath("sf_trash_test");
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root + "/lib");
    const char* old = std::getenv("XDG_DATA_HOME");
    const std::string saved = old ? old : "";
    setenv("XDG_DATA_HOME", (root + "/data").c_str(), 1);
    for (int k = 0; k < 2; ++k) { std::ofstream(root + "/lib/Gold Leaf.png") << "png" << k; }
    std::string where, err;
    CHECK(trashSupported() && moveToTrash(root + "/lib/Gold Leaf.png", where, err) && where == "the trash");
    CHECK(!std::filesystem::exists(root + "/lib/Gold Leaf.png"));
    CHECK(std::filesystem::exists(root + "/data/Trash/files/Gold Leaf.png"));
    std::ifstream info(root + "/data/Trash/info/Gold Leaf.png.trashinfo");
    std::stringstream text;
    text << info.rdbuf();
    CHECK(text.str().find("[Trash Info]\nPath=") == 0 && text.str().find("/lib/Gold%20Leaf.png\n") != std::string::npos);
    CHECK(text.str().find("DeletionDate=20") != std::string::npos);
    // A second file of the same name gets a name of its own; a missing file fails and leaves the trash alone.
    { std::ofstream(root + "/lib/Gold Leaf.png") << "again"; }
    CHECK(moveToTrash(root + "/lib/Gold Leaf.png", where, err));
    CHECK(std::filesystem::exists(root + "/data/Trash/files/Gold Leaf.2.png"));
    CHECK(!moveToTrash(root + "/lib/missing.png", where, err) && !err.empty());
    if (old) setenv("XDG_DATA_HOME", saved.c_str(), 1);
    else unsetenv("XDG_DATA_HOME");
    std::filesystem::remove_all(root);
#endif
}

TEST(litsphere_rename_move_and_hash) {
    // #124: renaming keeps the index and the pixels, so a project that carries the image (matched by its pixel hash)
    // still finds it under the new name; a name clash or a name that can't be a file name is refused.
    CustomLitSphere m;
    m.name = "Rename Me";
    m.size = 16;
    m.rgba.assign(16 * 16 * 4, 91);
    m.path = "/lib/Lit Spheres/Rename Me.png";
    const int i = addCustomLitSphere(m);
    CustomLitSphere other = m;
    other.name = "Taken Name";
    other.rgba.assign(16 * 16 * 4, 92);
    other.hash = 0;
    const int j = addCustomLitSphere(other);
    const uint64_t hash = customLitSphere(i)->hash, revision = litsphereRevision();
    std::string err;
    CHECK(renameCustomLitSphere(i, "Brass Polished", err) && litsphereRevision() != revision);
    CHECK(std::string(litsphereName(i)) == "Brass Polished" && findLitSphere("brass polished") == i && findLitSphere("Rename Me") == -1);
    CHECK(findLitSphereByHash(hash) == i && customLitSphere(i)->hash == hash && litsphereKey(i).find("Brass Polished#") == 0);
    CHECK(!renameCustomLitSphere(i, "taken name", err) && err.find("Taken Name") != std::string::npos && findLitSphere("Taken Name") == j);
    CHECK(!renameCustomLitSphere(i, "Chrome", err) && std::string(litsphereName(i)) == "Brass Polished"); // a built-in's
    CHECK(!renameCustomLitSphere(0, "Anything", err));                                                 // built-ins stay
    for (const char* bad : {"", "a/b", "a\\b", "x:y", ".hidden", "trail.", "who?", "pipe|", " lead"})
        CHECK(!checkLitSphereFileName(bad, err) && !renameCustomLitSphere(i, bad, err));
    CHECK(checkLitSphereFileName("Gold Leaf (old) 2", err) && checkLitSphereFileName("Grès émaillé", err));
    // A removed one of the wanted name doesn't block it, and can't take it back later.
    CHECK(removeCustomLitSphere(j) && renameCustomLitSphere(i, "Taken Name", err) && findLitSphere("Taken Name") == i);
    const int k = addCustomLitSphere(m); // "Rename Me" again: a new one
    CHECK(k != i && findLitSphere("Taken Name") == i && removeCustomLitSphere(k));

    // Moving to a sub-folder: the path and the group change, nothing else; the lists' headings follow the groups.
    CHECK(relocateCustomLitSphere(i, "/lib/Lit Spheres/Metals/Taken Name.png", "Metals") && !relocateCustomLitSphere(0, "x", "y"));
    CHECK(customLitSphere(i)->group == "Metals" && findLitSphereByHash(hash) == i);
    const std::vector<std::string> groups = litsphereGroups();
    CHECK(std::find(groups.begin(), groups.end(), "Metals") != groups.end() &&
          std::find(groups.begin(), groups.end(), "") == groups.end());
    CHECK(relocateCustomLitSphere(i, m.path, ""));
    const std::vector<std::string> after = litsphereGroups();
    CHECK(std::find(after.begin(), after.end(), "Metals") == after.end());
    removeCustomLitSphere(i);
}

TEST(vertexpaint_restore_stroke_marks_colors_dirty) {
    // DragRect re-stamps by restoring the stroke first: the reverted colours must reach the GPU.
    Document doc = makeDoc(makeIcosphere(3));
    Mesh& m = doc.mesh;
    const uint32_t centre = nearestVertex(m, {1, 0, 0});
    CHECK(doc.sculptor.beginStroke(m, "Paint"));
    CHECK(paintDab(doc.sculptor, m, doc.bvh, paintParams(m.positions[centre], 0.5f), kRed, Symmetry{}) > 0);
    m.clearDirty(); // uploaded
    doc.sculptor.restoreStroke(m, doc.bvh);
    CHECK(m.colors[centre] == glm::vec3(1.0f));
    CHECK(m.dirtyBegin <= centre && centre < m.dirtyEnd);
    doc.undo.push(doc.sculptor.endStroke());
}

TEST(vertexpaint_dab_follows_the_alpha) {
    // #152: a paint dab with an alpha (Drag Stamp, Dots, Spray) is shaped by it, not a round blob, on both sides.
    Document doc = makeDoc(makeIcosphere(6));
    Mesh& m = doc.mesh;
    BrushAlpha half; // white on its left half, black on its right
    half.name = "Half";
    half.width = half.height = 8;
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) half.values.push_back(x < 4 ? 1.0f : 0.0f);
    DabParams p = paintParams({1, 0, 0}, 0.4f);
    p.alpha = &half;
    p.alphaUp = {0, 1, 0};
    const glm::vec3 right = glm::cross(p.alphaUp, -p.viewDir); // the stamp's right on the view plane
    CHECK(doc.sculptor.beginStroke(m, "Paint"));
    CHECK(paintDab(doc.sculptor, m, doc.bvh, p, kRed, Symmetry{}) > 0);
    const uint32_t left = nearestVertex(m, glm::normalize(glm::vec3(1, 0, 0) - right * 0.15f));
    const uint32_t rightV = nearestVertex(m, glm::normalize(glm::vec3(1, 0, 0) + right * 0.15f));
    CHECK(m.colors[left].y < 0.5f);             // under the white half: painted
    CHECK(m.colors[rightV] == glm::vec3(1.0f)); // under the black half: untouched (a round dab paints it)
    // The X mirror copy is shaped too (oriented as the sculpt and texture dabs orient it): one side painted, one not.
    const glm::vec3 a = m.colors[nearestVertex(m, glm::normalize(glm::vec3(-1, 0, 0) - right * 0.15f))];
    const glm::vec3 b = m.colors[nearestVertex(m, glm::normalize(glm::vec3(-1, 0, 0) + right * 0.15f))];
    CHECK((a.y < 0.5f && b == glm::vec3(1.0f)) || (b.y < 0.5f && a == glm::vec3(1.0f)));
    doc.undo.push(doc.sculptor.endStroke());

    // Cracks on a dense sphere: a pattern of painted and unpainted vertices inside the dab, not a solid blob.
    Document d2 = makeDoc(makeIcosphere(6));
    BrushAlpha cracks;
    CHECK(BrushAlpha::builtin("Cracks", cracks));
    DabParams c = paintParams({0, 0, 1}, 0.5f);
    c.alpha = &cracks;
    CHECK(d2.sculptor.beginStroke(d2.mesh, "Paint"));
    paintDab(d2.sculptor, d2.mesh, d2.bvh, c, kRed, Symmetry{false, false, false});
    size_t inside = 0, painted = 0;
    for (uint32_t v = 0; v < d2.mesh.vertexCount(); ++v) {
        if (glm::distance(d2.mesh.positions[v], glm::vec3(0, 0, 1)) > 0.25f) continue;
        ++inside;
        painted += d2.mesh.colors[v].y < 0.95f;
    }
    CHECK(inside > 100 && painted > inside / 20 && painted < inside * 9 / 10);
    d2.undo.push(d2.sculptor.endStroke());
}

TEST(vertexpaint_big_alpha_dab_covers_its_footprint_on_a_curved_surface) {
    // #174: a big square alpha (Drag Stamp) on a curved surface leaves no gaps: every visible vertex under the stamp's
    // footprint on the view plane is painted, however far the surface curves away from that plane.
    Document doc = makeDoc(makeIcosphere(6));
    Mesh& m = doc.mesh;
    BrushAlpha solid;
    solid.name = "Solid";
    solid.width = solid.height = 4;
    solid.values.assign(16, 1.0f);
    DabParams p = paintParams({0, 0, 1}, 0.95f); // nearly the sphere's own radius
    p.alpha = &solid;
    p.alphaUp = {0, 1, 0};
    p.focal = -1.0f; // flat to the corners
    p.stampFootprint = true;
    CHECK(doc.sculptor.beginStroke(m, "Paint"));
    paintDab(doc.sculptor, m, doc.bvh, p, kRed, Symmetry{false, false, false});
    size_t inside = 0, missed = 0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const glm::vec3 x = m.positions[v];
        if (x.z < 0.05f || std::abs(x.x) > 0.9f || std::abs(x.y) > 0.9f) continue; // visible, under the footprint
        ++inside;
        missed += m.colors[v].y > 0.95f;
    }
    CHECK(inside > 1000);
    CHECK(missed == 0);
    doc.undo.push(doc.sculptor.endStroke());
}

TEST(alpha_stamp_covers_its_footprint_on_a_dense_mesh_with_a_big_brush) {
    // #174 as reported: 1.3M polys, a large brush, any alpha. Paint and sculpt, no vertex of the visible footprint untouched.
    Mesh base = makeIcosphere(8); // 1,310,720 faces
    CHECK(base.triangles.size() > 1300000);
    Document doc = makeDoc(base);
    BrushAlpha square, cracks, cobble;
    square.name = "Solid";
    square.width = square.height = 8;
    square.values.assign(64, 1.0f);
    CHECK(BrushAlpha::builtin("Cracks", cracks));
    CHECK(BrushAlpha::builtin("Cobblestone", cobble));
    // Alphas with black in them leave vertices at 0 by design: the footprint to cover is where the alpha is lit.
    const BrushAlpha* alphas[] = {&square, &cracks, &cobble};
    for (int sculpt = 0; sculpt < 2; ++sculpt) {
        for (const BrushAlpha* a : alphas) {
            Mesh& m = doc.mesh;
            const std::vector<glm::vec3> before = m.positions;
            m.ensureColors();
            std::fill(m.colors.begin(), m.colors.end(), glm::vec3(1.0f));
            DabParams p = paintParams({0, 0, 1}, 0.9f); // a large brush: nearly the sphere's radius
            p.alpha = a;
            p.alphaUp = {0, 1, 0};
            p.focal = -1.0f;
            p.stampFootprint = true;
            const glm::vec3 right = glm::cross(p.alphaUp, -p.viewDir);
            CHECK(doc.sculptor.beginStroke(m, sculpt ? "Sculpt" : "Paint"));
            if (sculpt) doc.sculptor.dab(m, doc.bvh, BrushType::Standard, p, Symmetry{false, false, false});
            else paintDab(doc.sculptor, m, doc.bvh, p, kRed, Symmetry{false, false, false});
            size_t lit = 0, missed = 0;
            for (uint32_t v = 0; v < m.vertexCount(); ++v) {
                const glm::vec3 x = before[v];
                if (x.z < 0.05f || std::abs(x.x) > 0.85f || std::abs(x.y) > 0.85f) continue;
                if (a->sample(glm::dot(x, right) / p.radius, glm::dot(x, p.alphaUp) / p.radius) < 0.5f) continue;
                ++lit;
                missed += sculpt ? m.positions[v] == before[v] : m.colors[v].y > 0.95f;
            }
            CHECK(lit > 2000);
            CHECK(missed == 0);
            doc.undo.push(doc.sculptor.endStroke());
            CHECK(doc.undo.undo(m, doc.bvh));
        }
    }
}

TEST(vertexpaint_dab_strength_scales_with_and_without_alpha) {
    // #164: the dab's strength (the Paint brush's Intensity) scales the colour, with an alpha (Cobblestone) and without.
    for (const bool withAlpha : {true, false}) {
        BrushAlpha cobble;
        CHECK(BrushAlpha::builtin("Cobblestone", cobble));
        double drop[2] = {0.0, 0.0}; // how much green the red takes away, at strength 0.01 and 1
        for (int i = 0; i < 2; ++i) {
            Document doc = makeDoc(makeIcosphere(5));
            DabParams p = paintParams({0, 0, 1}, 0.4f);
            p.strength = i == 0 ? 0.01f : 1.0f;
            if (withAlpha) p.alpha = &cobble;
            CHECK(doc.sculptor.beginStroke(doc.mesh, "Paint"));
            CHECK(paintDab(doc.sculptor, doc.mesh, doc.bvh, p, kRed, Symmetry{false, false, false}) > 0);
            for (const glm::vec3& c : doc.mesh.colors) drop[i] += 1.0 - double(c.y);
            doc.undo.push(doc.sculptor.endStroke());
        }
        CHECK(drop[0] > 0.0);
        CHECK(drop[1] > drop[0] * 20.0);
    }
}

// --- Colour smooth (Shift with the Paint brush): paintSmoothDab ---

namespace {

// A noisy colour patch on a dense sphere: every vertex near +X gets a hash colour (the rest stays white).
Document noisySphere(uint32_t& centre, float patch) {
    Document doc = makeDoc(makeIcosphere(5));
    Mesh& m = doc.mesh;
    m.ensureColors();
    centre = nearestVertex(m, {1, 0, 0});
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (glm::distance(m.positions[v], m.positions[centre]) > patch) continue;
        const uint32_t h = v * 2654435761u;
        m.colors[v] = glm::vec3(float(h & 255u), float((h >> 8) & 255u), float((h >> 16) & 255u)) / 255.0f;
    }
    return doc;
}

// How rough the colours are inside the patch: the mean distance between a vertex and the average of its ring.
float colourRoughness(const Mesh& m, const std::vector<glm::vec3>& colors, uint32_t centre, float patch) {
    double sum = 0.0;
    size_t n = 0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (glm::distance(m.positions[v], m.positions[centre]) > patch) continue;
        glm::vec3 avg(0.0f);
        const auto ring = m.neighbors(v);
        for (uint32_t u : ring) avg += colors[u];
        sum += glm::distance(colors[v], avg / float(ring.size()));
        ++n;
    }
    return n ? float(sum / double(n)) : 0.0f;
}

} // namespace

TEST(vertexpaint_smooth_converges_and_leaves_the_shape_alone) {
    uint32_t centre = 0;
    Document doc = noisySphere(centre, 0.25f);
    Mesh& m = doc.mesh;
    const std::vector<glm::vec3> shape = m.positions, colours = m.colors;
    const float rough0 = colourRoughness(m, m.colors, centre, 0.2f);
    CHECK(rough0 > 0.2f);

    CHECK(doc.sculptor.beginStroke(m, "Paint"));
    DabParams p = paintParams(m.positions[centre], 0.35f);
    p.strength = 0.8f;
    float last = rough0;
    for (int i = 0; i < 6; ++i) {
        CHECK(paintSmoothDab(doc.sculptor, m, doc.bvh, p, Symmetry{false, false, false}) > 0);
        const float r = colourRoughness(m, m.colors, centre, 0.2f);
        CHECK(r < last); // every dab smooths further
        last = r;
    }
    doc.undo.push(doc.sculptor.endStroke());
    std::printf("  colour roughness %.4f -> %.4f over 6 dabs\n", double(rough0), double(last));
    CHECK(last < rough0 * 0.2f);
    // The shape is bit-identical, the colours outside the brush are untouched.
    CHECK(m.positions.size() == shape.size() &&
          std::memcmp(m.positions.data(), shape.data(), shape.size() * sizeof(glm::vec3)) == 0);
    const uint32_t far = nearestVertex(m, {-1, 0, 0});
    CHECK(m.colors[far] == colours[far]);
    // One stroke is one undo step, and it takes the colours back exactly.
    CHECK(doc.undo.undo(m, doc.bvh));
    CHECK(m.colors == colours);
    CHECK(doc.undo.redo(m, doc.bvh));
    CHECK(colourRoughness(m, m.colors, centre, 0.2f) < rough0 * 0.2f);
}

TEST(vertexpaint_smooth_strength_mask_and_symmetry) {
    uint32_t centre = 0;
    Document doc = noisySphere(centre, 0.25f);
    Mesh& m = doc.mesh;
    // A weak dab changes less than a strong one; strength 0 changes nothing.
    auto roughAfter = [&](float strength) {
        Document d = noisySphere(centre, 0.25f);
        d.sculptor.beginStroke(d.mesh, "Paint");
        DabParams p = paintParams(d.mesh.positions[centre], 0.35f);
        p.strength = strength;
        paintSmoothDab(d.sculptor, d.mesh, d.bvh, p, Symmetry{false, false, false});
        d.undo.push(d.sculptor.endStroke());
        return colourRoughness(d.mesh, d.mesh.colors, centre, 0.2f);
    };
    const float r0 = roughAfter(0.0f), rWeak = roughAfter(0.2f), rStrong = roughAfter(0.9f);
    CHECK(rStrong < rWeak && rWeak < r0);
    CHECK(near(glm::vec3(r0), glm::vec3(colourRoughness(m, m.colors, centre, 0.2f)), 1e-6f));

    // Masked vertices keep their colour exactly; the rest of the dab smooths.
    m.ensureMask();
    for (uint32_t v = 0; v < m.vertexCount(); ++v) m.mask[v] = m.positions[v].y > 0.0f ? 1.0f : 0.0f;
    const std::vector<glm::vec3> before = m.colors;
    doc.sculptor.beginStroke(m, "Paint");
    DabParams p = paintParams(m.positions[centre], 0.35f);
    p.strength = 1.0f;
    CHECK(paintSmoothDab(doc.sculptor, m, doc.bvh, p, Symmetry{false, false, false}) > 0);
    doc.undo.push(doc.sculptor.endStroke());
    bool maskedKept = true, openChanged = false;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (m.mask[v] >= 1.0f) maskedKept = maskedKept && m.colors[v] == before[v];
        else openChanged = openChanged || m.colors[v] != before[v];
    }
    CHECK(maskedKept);
    CHECK(openChanged);

    // X symmetry: the mirror patch smooths too, and the result is the mirror image.
    Document sym = makeDoc(makeIcosphere(5));
    Mesh& s = sym.mesh;
    s.ensureColors();
    const uint32_t right = nearestVertex(s, {1, 0, 0}), left = nearestVertex(s, {-1, 0, 0});
    for (uint32_t v = 0; v < s.vertexCount(); ++v) {
        const float d = std::min(glm::distance(s.positions[v], s.positions[right]), glm::distance(s.positions[v], s.positions[left]));
        if (d < 0.25f) s.colors[v] = glm::vec3(float((v * 2654435761u) & 255u) / 255.0f, 0.2f, 0.4f);
    }
    const float roughLeft0 = colourRoughness(s, s.colors, left, 0.2f);
    sym.sculptor.beginStroke(s, "Paint");
    DabParams sp = paintParams(s.positions[right], 0.35f);
    sp.strength = 0.9f;
    paintSmoothDab(sym.sculptor, s, sym.bvh, sp, Symmetry{}); // X on by default
    sym.undo.push(sym.sculptor.endStroke());
    CHECK(colourRoughness(s, s.colors, left, 0.2f) < roughLeft0 * 0.7f);
}

TEST(vertexpaint_smooth_paint_layers_and_nothing_to_smooth) {
    uint32_t centre = 0;
    Document doc = noisySphere(centre, 0.25f);
    Mesh& m = doc.mesh;
    // A mesh without any vertex colour has nothing to smooth: nothing is created, nothing changes.
    Document plain = makeDoc(makeIcosphere(4));
    plain.sculptor.beginStroke(plain.mesh, "Paint");
    CHECK(paintSmoothDab(plain.sculptor, plain.mesh, plain.bvh, paintParams(plain.mesh.positions[0], 0.4f), Symmetry{}) == 0);
    plain.sculptor.endStroke();
    CHECK(!plain.mesh.hasColors());

    // On a paint layer the layer's colour and coverage smooth; Base and the shape stay.
    addPaintLayer(m, "Dirt");
    PaintLayer& layer = m.paintLayers[0];
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (glm::distance(m.positions[v], m.positions[centre]) > 0.25f) continue;
        const uint32_t h = v * 2654435761u;
        layer.color[v] = glm::vec3(float(h & 255u) / 255.0f, 0.1f, 0.1f);
        layer.alpha[v] = (h >> 8 & 1u) ? 1.0f : 0.0f; // a speckled coverage
    }
    compositePaintAll(m);
    const std::vector<glm::vec3> base = m.paintBase, shape = m.positions;
    auto coverageRough = [&] {
        double sum = 0.0;
        size_t n = 0;
        for (uint32_t v = 0; v < m.vertexCount(); ++v) {
            if (glm::distance(m.positions[v], m.positions[centre]) > 0.2f) continue;
            float avg = 0.0f;
            const auto ring = m.neighbors(v);
            for (uint32_t u : ring) avg += layer.alpha[u];
            sum += std::abs(layer.alpha[v] - avg / float(ring.size()));
            ++n;
        }
        return float(sum / double(n));
    };
    const float before = coverageRough();
    doc.sculptor.beginStroke(m, "Paint");
    DabParams p = paintParams(m.positions[centre], 0.35f);
    for (int i = 0; i < 4; ++i) paintSmoothDab(doc.sculptor, m, doc.bvh, p, Symmetry{false, false, false});
    doc.undo.push(doc.sculptor.endStroke());
    CHECK(coverageRough() < before * 0.5f);
    CHECK(m.paintBase == base && m.positions == shape);
    CHECK(near(m.colors[centre], compositePaintVertex(m, centre), 1e-6f)); // the stack is recomposited
    // A locked layer is not smoothed.
    layer.locked = true;
    const std::vector<float> alpha = layer.alpha;
    doc.sculptor.beginStroke(m, "Paint");
    CHECK(paintSmoothDab(doc.sculptor, m, doc.bvh, p, Symmetry{false, false, false}) == 0);
    doc.sculptor.endStroke();
    CHECK(layer.alpha == alpha);
}
