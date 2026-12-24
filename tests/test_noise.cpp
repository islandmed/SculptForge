// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Surface noise (core/Noise.h, Tool > Reshape > Noise): what it promises, measured. Offsets only along the normals and
// never past Strength; a flat curve at 0.5 moves nothing; the mask holds (Mask Magnify 0), scales by exactly the weight
// (partly masked, magnified); hidden faces stay; Symmetric mirrors exactly; a dense sphere gets no flips or NaNs; one
// undo step that restores bit for bit; the micro level the same; Mask / Unmask by noise.
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/AlphaCatalog.h"
#include "core/BrushAlpha.h"
#include "core/Commands.h"
#include "core/Json.h"
#include "core/Masking.h"
#include "core/Micro.h"
#include "core/Noise.h"
#include "core/Primitives.h"

#include <chrono>
#include <cmath>
#include <cstdio>

using namespace sf;
using glm::vec3;

namespace {

NoiseSettings settings(NoiseType type, float strength = 2.0f, float scale = 12.0f) {
    NoiseSettings s;
    s.type = type;
    s.strength = strength;
    s.scale = scale;
    return s;
}

// The offset of each vertex along its normal.
std::vector<float> offsets(const Mesh& m, const std::vector<vec3>& P) {
    std::vector<float> d(P.size());
    for (size_t i = 0; i < P.size(); ++i) d[i] = glm::dot(P[i] - m.positions[i], m.normals[i]);
    return d;
}

} // namespace

TEST(noise_moves_along_normals_within_strength) {
    const Mesh m = makeIcosphere(5);
    const AABB box = m.bounds();
    const float diag = glm::length(box.extent());
    for (int t = 0; t < kNoiseTypeCount; ++t) {
        const NoiseField f(settings(NoiseType(t)), box);
        CHECK(f.ok());
        const std::vector<vec3> P = noisePositions(m, f);
        float lo = 1e9f, hi = -1e9f;
        size_t sideways = 0;
        for (size_t i = 0; i < P.size(); ++i) {
            const vec3 d = P[i] - m.positions[i];
            const float along = glm::dot(d, m.normals[i]);
            if (glm::length(d - m.normals[i] * along) > 1e-6f) ++sideways;
            lo = std::min(lo, along), hi = std::max(hi, along);
        }
        std::printf("  %s: offsets %.5f .. %.5f (limit %.5f)\n", noiseTypeName(NoiseType(t)), double(lo), double(hi),
                    double(0.02f * diag));
        CHECK(sideways == 0);
        CHECK(hi <= 0.02f * diag * 1.0001f && lo >= -0.02f * diag * 1.0001f);
        CHECK(hi - lo > 0.002f * diag); // (it is noise: not flat)
    }
    // Zero strength, and a flat curve at 0.5, move nothing.
    NoiseSettings s = settings(NoiseType::Ridges);
    s.strength = 0.0f;
    CHECK(noisePositions(m, NoiseField(s, box)) == m.positions);
    s = settings(NoiseType::Cells);
    s.curve.points[0] = {0.0f, 0.5f};
    s.curve.points[1] = {1.0f, 0.5f};
    CHECK(noisePositions(m, NoiseField(s, box)) == m.positions);
    // A negative strength turns it inside out.
    const std::vector<float> up = offsets(m, noisePositions(m, NoiseField(settings(NoiseType::Bumps, 1.0f), box)));
    const std::vector<float> down = offsets(m, noisePositions(m, NoiseField(settings(NoiseType::Bumps, -1.0f), box)));
    for (size_t i = 0; i < up.size(); ++i) CHECK(std::abs(up[i] + down[i]) < 1e-6f);
}

TEST(noise_mask_holds_scales_and_magnifies) {
    Mesh m = makeIcosphere(5);
    const AABB box = m.bounds();
    std::vector<float>& mask = m.ensureMask();
    for (size_t i = 0; i < mask.size(); ++i) mask[i] = m.positions[i].x > 0.3f ? 1.0f : m.positions[i].x > -0.3f ? 0.5f : 0.0f;
    Mesh free = m;
    free.clearMask();
    NoiseSettings s = settings(NoiseType::Bumps);
    const std::vector<float> ref = offsets(free, noisePositions(free, NoiseField(s, box)));
    for (float magnify : {0.0f, 1.0f, 2.5f}) {
        s.maskMagnify = magnify;
        const std::vector<vec3> P = noisePositions(m, NoiseField(s, box));
        const std::vector<float> d = offsets(m, P);
        size_t bad = 0;
        for (size_t i = 0; i < P.size(); ++i) {
            const float w = (1.0f - mask[i]) + mask[i] * magnify;
            if (std::abs(d[i] - ref[i] * w) > 1e-6f) ++bad;
            if (magnify == 0.0f && mask[i] == 1.0f && P[i] != m.positions[i]) ++bad; // (bit for bit)
        }
        CHECK(bad == 0);
    }
}

TEST(noise_hidden_faces_stay) {
    Mesh m = makeIcosphere(4);
    m.hidden.assign(m.triangleCount(), 0);
    for (size_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3 f = m.triangles[t];
        if ((m.positions[f.x].y + m.positions[f.y].y + m.positions[f.z].y) > 0.0f) m.hidden[t] = 1;
    }
    const std::vector<vec3> P = noisePositions(m, NoiseField(settings(NoiseType::Ridges), m.bounds()));
    size_t moved = 0, hiddenMoved = 0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (P[v] == m.positions[v]) continue;
        ++moved;
        if (m.vertexHidden(v)) ++hiddenMoved;
    }
    CHECK(moved > 0 && hiddenMoved == 0);
}

TEST(noise_symmetric_mirrors_exactly) {
    Mesh m = makeIcosphere(5);
    const std::vector<uint32_t> map = geom::mirrorMapX(m);
    NoiseSettings s = settings(NoiseType::Cells);
    s.symmetric = true;
    for (NoiseType t : {NoiseType::Cells, NoiseType::Alpha}) {
        s.type = t;
        Mesh out = m;
        out.positions = noisePositions(m, NoiseField(s, m.bounds()));
        const float err = geom::symmetryError(out, map);
        std::printf("  %s symmetric: mirror error %.2e\n", noiseTypeName(t), double(err));
        CHECK(err < 1e-5f);
    }
}

TEST(noise_dense_sphere_no_flips_and_preview_time) {
    const Mesh& m = geom::denseSphereFixture().mesh;
    const NoiseField f(settings(NoiseType::Bumps, 0.3f, 40.0f), m.bounds());
    noisePositions(m, f); // (warm the pool)
    const auto t0 = std::chrono::steady_clock::now();
    Mesh out = m;
    out.positions = noisePositions(m, f);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    out.recomputeAllNormals();
    std::printf("  %zu vertices: noise in %.1f ms\n", m.vertexCount(), ms);
    CHECK(geom::nonFinite(out) == 0);
    CHECK(geom::flippedFaces(m.positions, out) == 0);
}

TEST(noise_apply_is_one_undo_step) {
    Document d = makeDoc(makeIcosphere(4));
    const std::vector<vec3> before = d.mesh.positions;
    NoiseSettings s = settings(NoiseType::Ridges);
    const std::vector<vec3> expect = noisePositions(d.mesh, NoiseField(s, d.mesh.bounds()));
    CommandRegistry reg;
    const CommandResult r = reg.execute(d, "noise_apply", s.toArgs());
    CHECK(r.ok);
    CHECK(d.undo.undoCount() == 1);
    for (size_t i = 0; i < expect.size(); ++i) CHECK(glm::distance(d.mesh.positions[i], expect[i]) < 1e-6f);
    CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(d.mesh.positions == before);
    // A missing alpha is refused and changes nothing.
    s.type = NoiseType::Alpha;
    s.alpha = "No Such Alpha";
    CHECK(!reg.execute(d, "noise_apply", s.toArgs()).ok);
    CHECK(d.undo.undoCount() == 0);
    // Round has no pattern: refused rather than an empty-looking step (artist-qa 12-01).
    s.alpha = "Round";
    const CommandResult round = reg.execute(d, "noise_apply", s.toArgs());
    CHECK(!round.ok && round.message.find("no pattern") != std::string::npos);
    CHECK(d.undo.undoCount() == 0);
}

TEST(noise_settings_round_trip) {
    NoiseSettings s;
    s.type = NoiseType::Alpha;
    s.scale = 77.0f;
    s.strength = -1.25f;
    s.detail = 5;
    s.seed = 42;
    s.maskMagnify = 3.0f;
    s.symmetric = true;
    s.alpha = "Cobblestone";
    s.curve = PressurePoints::soft();
    CHECK(NoiseSettings::fromJson(s.toJson()) == s);
    Json parsed;
    std::string err;
    CHECK(Json::parse(s.toJson().dump(), parsed, err) && NoiseSettings::fromJson(parsed) == s);
    CHECK(NoiseSettings::fromArgs(s.toArgs()) == s);
    CHECK(noiseCurveFromText(noiseCurveText(s.curve)) == s.curve);
    CHECK(noiseCurveFromText("rubbish") == PressurePoints::linear());
    CHECK(noiseCurveFromText("0,0") == PressurePoints::linear());
    // Out-of-range values clamp; unknown types keep the default.
    const NoiseSettings c = NoiseSettings::fromArgs({{"scale", 1e9}, {"detail", 40.0}, {"type", std::string("wobbly")}});
    CHECK(c.scale == 2000.0f && c.detail == 6 && c.type == NoiseType::Bumps);
    NoiseType t;
    CHECK(noiseTypeFromName("cells", t) && t == NoiseType::Cells);
}

TEST(mask_by_noise_and_unmask) {
    Document d = makeDoc(makeIcosphere(4));
    CommandRegistry reg;
    Args a = settings(NoiseType::Cells).toArgs();
    CHECK(reg.execute(d, "mask_by_noise", a).ok);
    CHECK(d.mesh.hasMask());
    const NoiseField f(settings(NoiseType::Cells), d.mesh.bounds());
    float lo = 1.0f, hi = 0.0f;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        const float want = f.value(d.mesh.positions[v], d.mesh.normals[v]);
        CHECK(std::abs(d.mesh.mask[v] - want) < 1e-6f);
        lo = std::min(lo, d.mesh.mask[v]), hi = std::max(hi, d.mesh.mask[v]);
    }
    CHECK(lo < 0.3f && hi > 0.7f);
    a["unmask"] = true;
    CHECK(reg.execute(d, "mask_by_noise", a).ok);
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) CHECK(d.mesh.mask[v] <= 0.5f + 1e-6f);
    CHECK(d.undo.undoCount() == 2);
}

TEST(noise_on_micro_levels) {
    Document d = makeDoc(makeIcosphere(3));
    std::string err;
    CHECK(microDivide(d.mesh, 3, err));
    MicroMesh& mm = mutableMicro(d.mesh);
    const uint32_t S = mm.samples;
    // Masked where x > 0, by each grid point's place (so the copies on shared edges agree, as a stitched mask does).
    mm.mask.assign(size_t(mm.baseTriangles) * S, 0);
    for (uint32_t t = 0; t < mm.baseTriangles; ++t)
        for (uint32_t j = 0; j <= mm.n; ++j)
            for (uint32_t i = 0; i + j <= mm.n; ++i)
                if (microPoint(d.mesh, t, i, j).x > 0.0f) mm.mask[size_t(t) * S + MicroMesh::index(i, j, mm.n)] = 255;
    const vec3 facing(0.0f, 0.0f, 1.0f);
    const geom::MicroSnapshot before = geom::microSnapshot(d.mesh, facing, -2.0f);
    const MicroStore disp0 = mm.disp;
    const float step0 = mm.step;

    // A preview copy gets the noise; the source stays as it was.
    std::shared_ptr<MicroMesh> copy = std::make_shared<MicroMesh>(*d.mesh.micro);
    copy->focus.reset();
    const NoiseField f(settings(NoiseType::Bumps, 1.0f, 8.0f), d.mesh.bounds());
    noiseMicro(d.mesh, *copy, f);
    CHECK(d.mesh.micro->disp == disp0 && d.mesh.micro->step == step0);
    CHECK(!(copy->disp == disp0));

    CommandRegistry reg;
    CHECK(reg.execute(d, "noise_apply", settings(NoiseType::Bumps, 1.0f, 8.0f).toArgs()).ok);
    CHECK(d.undo.undoCount() == 1);
    // The same result as the preview, and fully masked grid points didn't move (beyond one step of the stored
    // precision, which widening the range for the noise may round them to).
    CHECK(d.mesh.micro->disp == copy->disp);
    const geom::MicroSnapshot after = geom::microSnapshot(d.mesh, facing, -2.0f);
    size_t masked = 0, freeMoved = 0;
    float worst = 0.0f;
    for (size_t k = 0; k < before.tris.size(); ++k)
        for (uint32_t q = 0; q < S; ++q) {
            const size_t at = k * S + q;
            const float moved = glm::distance(before.points[at], after.points[at]);
            if (d.mesh.micro->mask[size_t(before.tris[k]) * S + q] == 255) ++masked, worst = std::max(worst, moved);
            else if (moved > 0.0f) ++freeMoved;
        }
    std::printf("  micro: %zu masked points, worst move %.2e (step %.2e)\n", masked, double(worst), double(d.mesh.micro->step));
    CHECK(masked > 0 && freeMoved > 0);
    CHECK(worst <= d.mesh.micro->step * 1.01f);
    CHECK(d.undo.undo(d.mesh, d.bvh));
    const geom::MicroSnapshot undone = geom::microSnapshot(d.mesh, facing, -2.0f);
    CHECK(undone.points == before.points);
    // Mask by noise works on the micro level's own mask.
    CHECK(reg.execute(d, "mask_by_noise", settings(NoiseType::Cells).toArgs()).ok);
}

// The Noise window's first group: only alphas that repeat on every side, so tiling them draws no grid.
TEST(noise_seamless_alphas_tile_without_a_grid) {
    const auto list = noiseSeamlessAlphas();
    size_t seamless = 0;
    for (const CatalogAlpha& c : alphaCatalog()) seamless += c.tiling == AlphaTiling::Seamless;
    CHECK(list.size() == seamless);
    for (const CatalogAlpha* c : list) CHECK(c->tiling == AlphaTiling::Seamless);

    // Each family's first by name: the step across the seam is no bigger than the steps inside.
    const char* family = "";
    for (const CatalogAlpha* c : list) {
        if (std::string_view(family) == c->family) continue;
        family = c->family;
        NoiseSettings s = settings(NoiseType::Alpha);
        s.alpha = c->name;
        const NoiseField f(s, AABB{vec3(-1.0f), vec3(1.0f)});
        CHECK(f.ok());
        if (!f.ok()) continue;
        const BrushAlpha& a = *f.alpha();
        const int n = a.width;
        auto at = [&](int x, int y) { return double(a.values[size_t(y) * size_t(n) + size_t(x)]); };
        double rowMax = 1e-9, colMax = 1e-9, rowWrap = 0.0, colWrap = 0.0;
        for (int k = 0; k < n; ++k) {
            double r = 0.0, col = 0.0;
            for (int i = 0; i < n; ++i) r += std::abs(at(i, (k + 1) % n) - at(i, k)), col += std::abs(at((k + 1) % n, i) - at(k, i));
            if (k + 1 < n) rowMax = std::max(rowMax, r), colMax = std::max(colMax, col);
            else rowWrap = r, colWrap = col;
        }
        CHECK(rowWrap <= 1.15 * rowMax);
        CHECK(colWrap <= 1.15 * colMax);
    }
}

// What the first pick costs the thread that waits for the full alpha (the preview doesn't: it shows the tile).
TEST(noise_alpha_preview_does_not_wait) {
    const CatalogAlpha* c = noiseSeamlessAlphas().back();
    NoiseSettings s = settings(NoiseType::Alpha);
    s.alpha = c->name;
    BrushAlpha::setDeferCreature(true);
    const auto t0 = std::chrono::steady_clock::now();
    const NoiseField f(s, AABB{vec3(-1.0f), vec3(1.0f)}, nullptr, false);
    const double tile = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    BrushAlpha::setDeferCreature(false);
    CHECK(f.ok());
    BrushAlpha full;
    const auto t1 = std::chrono::steady_clock::now();
    CHECK(BrushAlpha::builtin(c->name, full));
    std::printf("  %s: tile %.1f ms, full %.1f ms more\n", c->name, tile,
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count());
}
