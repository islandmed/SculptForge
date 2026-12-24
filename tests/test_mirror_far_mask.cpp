// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A mirrored stroke by the middle line: the copy laid second reads the normals the first one's move gave the surface. A masked point or a hidden face
// anywhere in the model, or a mask of nothing but zeros, must not switch that off (Sculptor::dabSingle, analyticEarly). The quick guard;
// test_far_mask.cpp has the whole table with its sizes (nightly).
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/Benchmark.h"
#include "core/Document.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <tuple>
#include <utility>
#include <vector>

using namespace sf;

namespace {

enum class Held { Nothing, ZeroMask, PointBehind, FaceBehind, BandUnder, FaceUnder, FaceAtTheRim, PointPastTheRim, PieceInside, WallBehind, OtherCopyOnly, PenCopyOnly };

const char* name(Held h) {
    const char* const names[] = {"nothing", "a mask of zeros", "one masked point behind", "one hidden face behind", "a masked band under the brush", "one hidden face under the brush",
                                 "one hidden face at the brush's rim", "a hidden point just past the brush's rim",
                                 "a hidden piece inside, under the brush", "a masked wall behind", "a mask under the other copy only", "a mask under the pen's copy only"};
    return names[int(h)];
}

constexpr float kRadius = 0.25f;

// A head without subdivision levels; `piece`: inside it, under the stroke, a small closed piece of its own, to be hidden.
struct Head {
    Mesh mesh;
    size_t pieceFrom = 0; // (its first triangle)
    BVH bvh;
    explicit Head(size_t triangles, bool piece = false, float deep = 1.0f) {
        const Mesh from = makeBenchHead(triangles);
        mesh.positions = from.positions, mesh.triangles = from.triangles;
        for (glm::vec3& at : mesh.positions) at.z *= deep; // (pressed flat: its back comes within the brush's reach)
        mesh.rebuildTopology();
        mesh.recomputeAllNormals();
        bvh.build(mesh);
        pieceFrom = mesh.triangleCount();
        if (!piece) return;
        RayHit hit;
        CHECK(bvh.raycast(mesh, glm::vec3(0.0f, 0.0f, 5.0f), glm::vec3(0.0f, 0.0f, -1.0f), hit));
        const glm::vec3 at = hit.position - glm::vec3(0.0f, 0.0f, 0.4f * kRadius);
        const uint32_t v = uint32_t(mesh.positions.size());
        for (const glm::vec3& o : {glm::vec3(1, 1, 1), glm::vec3(1, -1, -1), glm::vec3(-1, 1, -1), glm::vec3(-1, -1, 1)}) mesh.positions.push_back(at + 0.02f * kRadius * o);
        for (const glm::uvec3& t : {glm::uvec3(0, 1, 2), glm::uvec3(0, 3, 1), glm::uvec3(0, 2, 3), glm::uvec3(1, 3, 2)}) mesh.triangles.push_back(t + v);
        mesh.rebuildTopology();
        mesh.recomputeAllNormals();
        bvh.build(mesh);
    }
};

struct Result {
    std::vector<glm::vec3> at;
    std::vector<float> mask;
    double ms = 0.0; // (a dab)
    float normalsOff = 0.0f; // (with `normals`: the largest difference, after any dab, from the normals made anew)
};

// `apart`: each mirror copy a dab of its own, every normal made anew between the two (the judge of test_far_mask.cpp).
// Passes up the front of the head, a quarter of the radius beside the middle line, so that the two copies overlap.
Result stroke(const Head& head, BrushType type, Held held, bool mirror, bool asksRegion = true, int passes = 1, float half = 0.30f, bool frontOnly = false, bool normals = false, bool apart = false, float aside = 0.0f) {
    Document d;
    Mesh m = head.mesh;
    BVH b = head.bvh;
    d.setMesh(std::move(m), "Sculpt", &b);
    d.sculptor.heldAsksRegion = asksRegion;
    const std::vector<glm::vec3>& p0 = head.mesh.positions;
    const float pen = (0.25f + aside) * kRadius;
    const auto nearest = [&](const glm::vec3& at) {
        size_t best = 0;
        for (size_t v = 0; v < p0.size(); ++v)
            if (glm::distance(p0[v], at) < glm::distance(p0[best], at)) best = v;
        return uint32_t(best);
    };
    const auto front = [&](float x, float y) {
        RayHit h;
        CHECK(head.bvh.raycast(head.mesh, glm::vec3(x, y, 5.0f), glm::vec3(0.0f, 0.0f, -1.0f), h));
        return h.position;
    };
    if (held == Held::ZeroMask || held == Held::PointBehind || held == Held::BandUnder) d.mesh.ensureMask(0.0f);
    if (held == Held::PointBehind) d.mesh.mask[nearest(glm::vec3(0.0f, 0.0f, -5.0f))] = 1.0f;
    if (held == Held::BandUnder)
        for (size_t v = 0; v < p0.size(); ++v)
            if (std::abs(p0[v].y) < 0.2f * kRadius) d.mesh.mask[v] = 1.0f;
    if (held == Held::OtherCopyOnly || held == Held::PenCopyOnly) { // (the pen is at +x and its copy is laid first; the two masks are each other's mirror image)
        const float side = held == Held::OtherCopyOnly ? -1.0f : 1.0f;
        d.mesh.ensureMask(0.0f);
        const glm::vec3 at = front(pen, -half), a(-side * at.x, at.y, at.z), b(side * at.x, at.y, at.z); // (a: the copy with nothing masked)
        size_t reached = 0;
        for (size_t v = 0; v < p0.size(); ++v)
            if (glm::distance(p0[v], a) > 1.1f * kRadius && side * p0[v].x > 0.0f) d.mesh.mask[v] = 1.0f, reached += glm::distance(p0[v], b) < 0.95f * kRadius;
        CHECK(reached > 100);
    }
    if (held == Held::WallBehind) {
        d.mesh.ensureMask(0.0f);
        size_t reached = 0;
        for (size_t v = 0; v < p0.size(); ++v)
            if (head.mesh.normals[v].z < -0.3f) d.mesh.mask[v] = 1.0f, reached += glm::distance(p0[v], front(pen, 0.0f)) < 0.9f * kRadius;
        CHECK(reached > 100); // (the brush does reach the wall)
    }
    if (held == Held::PointPastTheRim) { // (every face round it hidden; one of its neighbours is under the first dab, it is not)
        d.mesh.ensureHidden();
        const glm::vec3 c = front(pen, -half);
        bool found = false;
        for (const glm::uvec3& t : head.mesh.triangles)
            for (int k = 0; k < 3 && !found; ++k) {
                const uint32_t out = t[k], in = t[(k + 1) % 3];
                if (glm::distance(p0[out], c) <= 1.0001f * kRadius || glm::distance(p0[in], c) >= 0.9999f * kRadius || head.mesh.normals[out].z < 0.2f) continue;
                for (const uint32_t f : d.mesh.vertexTriangles(out)) d.mesh.hidden[f] = 1;
                found = d.mesh.vertexHidden(out) && !d.mesh.vertexHidden(in);
            }
        CHECK(found);
    }
    if (held == Held::FaceBehind || held == Held::FaceUnder || held == Held::FaceAtTheRim || held == Held::PieceInside) {
        d.mesh.hidden.assign(d.mesh.triangleCount(), 0);
        if (held == Held::PieceInside) std::fill(d.mesh.hidden.begin() + std::ptrdiff_t(head.pieceFrom), d.mesh.hidden.end(), uint8_t(1));
        else {
            const glm::vec3 at = held == Held::FaceBehind ? glm::vec3(0.0f, 0.0f, -5.0f) : front(pen, 0.0f);
            uint32_t v = nearest(at);
            if (held == Held::FaceAtTheRim) { // (a vertex just inside the first dab's reach)
                const glm::vec3 c = front(pen, -half);
                for (v = 0; v < p0.size(); ++v)
                    if (const float r = glm::distance(p0[v], c) / kRadius; r > 0.90f && r < 0.97f && head.mesh.normals[v].z > 0.2f) break;
                CHECK(v < p0.size());
            }
            d.mesh.hidden[d.mesh.vertexTriangles(v)[0]] = 1;
        }
    }
    Result r;
    int dabs = 0;
    d.sculptor.beginStroke(d.mesh, "stroke"); // (all passes one stroke)
    glm::vec3 last(0.0f);
    bool first = true;
    for (int pass = 0; pass < passes; ++pass) {
        for (float y = -half; y <= half; y += 0.15f * kRadius) {
            RayHit hit;
            if (!d.bvh.raycast(d.mesh, glm::vec3(pen, y, 5.0f), glm::vec3(0.0f, 0.0f, -1.0f), hit)) continue;
            DabParams p;
            p.center = hit.position, p.pickNormal = glm::normalize(hit.normal), p.viewDir = p.pickDir = glm::vec3(0.0f, 0.0f, -1.0f);
            p.radius = kRadius, p.strength = 0.5f, p.frontFacesOnly = frontOnly;
            if (!first) p.strokeDelta = p.center - last;
            last = p.center, first = false;
            const auto t0 = std::chrono::steady_clock::now();
            d.sculptor.dab(d.mesh, d.bvh, type, p, Symmetry{mirror && !apart, false, false});
            if (mirror && apart) {
                p.center.x = -p.center.x, p.pickNormal.x = -p.pickNormal.x, p.strokeDelta.x = -p.strokeDelta.x;
                d.sculptor.dab(d.mesh, d.bvh, type, p, Symmetry{false, false, false});
            }
            r.ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(), ++dabs;
            if (normals) {
                Mesh anew = d.mesh;
                anew.recomputeAllNormals();
                for (size_t v = 0; v < p0.size(); ++v) r.normalsOff = std::max(r.normalsOff, glm::distance(anew.normals[v], d.mesh.normals[v]));
            }
        }
    }
    d.sculptor.endStroke();
    r.at = d.mesh.positions, r.mask = d.mesh.mask, r.ms /= std::max(1, dabs);
    return r;
}

bool sameBits(const Result& a, const Result& b) { return a.at.size() == b.at.size() && std::memcmp(a.at.data(), b.at.data(), a.at.size() * sizeof(glm::vec3)) == 0; }

const std::vector<BrushType> kHandsOver = {BrushType::Standard, BrushType::Flatten, BrushType::Crease, BrushType::Pinch, BrushType::SharpCrease, BrushType::Trim};

} // namespace

// (Clay has a test of its own below.)
TEST(mirror_far_mask_changes_no_stroke) {
    const Head head(300'000);
    for (const BrushType type : kHandsOver) {
        const Result plain = stroke(head, type, Held::Nothing, true);
        size_t moved = 0;
        for (size_t v = 0; v < plain.at.size(); ++v) moved += plain.at[v] != head.mesh.positions[v];
        CHECK(moved > 1000);
        for (const Held held : {Held::ZeroMask, Held::PointBehind, Held::FaceBehind}) {
            const bool same = sameBits(plain, stroke(head, type, held, true)), before = sameBits(plain, stroke(head, type, held, true, false));
            std::printf("FAR MASK %s, %s: %s; asking the whole model as before: %s\n", brushName(type), name(held), same ? "the same stroke" : "ANOTHER STROKE", before ? "the same stroke" : "another stroke");
            CHECK(same);
            CHECK(!before); // (the test sees the fault)
        }
    }
}

// Without the mirror there is nothing to hand over, and with nothing masked or hidden nothing is asked.
TEST(mirror_far_mask_leaves_the_rest_as_it_was) {
    const Head head(100'000);
    for (const BrushType type : kHandsOver) {
        CHECK(sameBits(stroke(head, type, Held::Nothing, true), stroke(head, type, Held::Nothing, true, false)));
        for (const Held held : {Held::ZeroMask, Held::PointBehind, Held::FaceBehind, Held::BandUnder, Held::FaceUnder}) CHECK(sameBits(stroke(head, type, held, false), stroke(head, type, held, false, false)));
    }
}

// Something masked, or a hidden face, among the vertices the dab moves: the stroke is what it was, and the mask holds. The hidden face is once under the pen,
// once at the edge of the reach, and once all those round a point just past it.
TEST(mirror_mask_under_the_brush_as_before) {
    const Head head(100'000);
    for (const BrushType type : kHandsOver)
        for (const Held held : {Held::BandUnder, Held::FaceUnder, Held::FaceAtTheRim, Held::PointPastTheRim}) {
            // (one dab: along a whole stroke some dabs do not reach it, and those do hand over now)
            const Result now = stroke(head, type, held, true, true, 1, 0.01f), before = stroke(head, type, held, true, false, 1, 0.01f);
            size_t heldMoved = 0, moved = 0;
            for (size_t v = 0; v < now.at.size(); ++v) {
                const bool same = now.at[v] == head.mesh.positions[v];
                moved += !same, heldMoved += !same && !now.mask.empty() && now.mask[v] >= 1.0f;
            }
            const bool same = sameBits(now, before);
            const size_t few = type == BrushType::Trim ? 30 : 100; // (one dab of Trim takes off only what stands above its plane)
            if (!same || moved <= few || heldMoved) std::printf("FAR MASK %s, %s: %s, %zu moved, %zu held ones moved\n", brushName(type), name(held), same ? "as before" : "NOT AS BEFORE", moved, heldMoved);
            CHECK(moved > few && heldMoved == 0);
            CHECK(same);
            const Result along = stroke(head, type, held, true); // (and along a whole stroke the mask holds too)
            for (size_t v = 0; v < along.at.size() && !along.mask.empty(); ++v) CHECK(along.mask[v] < 1.0f || along.at[v] == head.mesh.positions[v]);
        }
}

// A hidden piece of its own under the brush touches nothing the dab moves: the stroke is the one on a head without it. (Its vertices are the last ones.)
TEST(mirror_hidden_piece_under_the_brush) {
    const Head with(100'000, true), without(100'000);
    CHECK(with.mesh.vertexCount() == without.mesh.vertexCount() + 4);
    for (const BrushType type : kHandsOver) {
        const Result plain = stroke(without, type, Held::Nothing, true);
        const auto same = [&](const Result& r) { return std::memcmp(r.at.data(), plain.at.data(), plain.at.size() * sizeof(glm::vec3)) == 0; };
        const Result now = stroke(with, type, Held::PieceInside, true);
        CHECK(plain.at != without.mesh.positions);
        CHECK(same(now));
        CHECK(!same(stroke(with, type, Held::PieceInside, true, false))); // (the test sees the fault)
        for (size_t v = plain.at.size(); v < now.at.size(); ++v) CHECK(now.at[v] == with.mesh.positions[v]);
    }
}

// Masked under the second copy only: the first one moves nothing masked, so it hands its normals over as ever: one dab is the two copies laid
// as dabs of their own, and what the first copy alone reaches is where it goes with nothing masked.
TEST(mirror_mask_under_the_other_copy_only) {
    const Head head(1'000'000);
    for (const BrushType type : kHandsOver) {
        const Result plain = stroke(head, type, Held::Nothing, true, true, 1, 0.01f), with = stroke(head, type, Held::OtherCopyOnly, true, true, 1, 0.01f),
                     judge = stroke(head, type, Held::OtherCopyOnly, true, true, 1, 0.01f, false, false, true);
        RayHit hit;
        CHECK(head.bvh.raycast(head.mesh, glm::vec3(0.25f * kRadius, -0.01f, 5.0f), glm::vec3(0.0f, 0.0f, -1.0f), hit));
        const glm::vec3 a = hit.position, b(-a.x, a.y, a.z);
        size_t other = 0, slipped = 0, spared = 0, alone = 0;
        float largest = 0.0f, off = 0.0f;
        for (size_t v = 0; v < plain.at.size(); ++v) {
            if (with.mask[v] > 0.0f) slipped += with.at[v] != head.mesh.positions[v], spared += plain.at[v] != head.mesh.positions[v];
            else if (const glm::vec3& at = head.mesh.positions[v]; glm::distance(at, a) < kRadius && glm::distance(at, b) > 1.1f * kRadius) ++alone, other += with.at[v] != plain.at[v];
            largest = std::max(largest, glm::distance(judge.at[v], head.mesh.positions[v])), off = std::max(off, glm::distance(judge.at[v], with.at[v]));
        }
        std::printf("FAR MASK %s, %s: %.3f %% of the largest move off the judge\n", brushName(type), name(Held::OtherCopyOnly), double(100.0f * off / largest));
        const Result judgePlain = stroke(head, type, Held::Nothing, true, true, 1, 0.01f, false, false, true);
        float offPlain = 0.0f;
        for (size_t v = 0; v < plain.at.size(); ++v) offPlain = std::max(offPlain, glm::distance(judgePlain.at[v], plain.at[v]));
        std::printf("FAR MASK %s: spared %zu, slipped %zu, first copy alone %zu of which %zu other than with nothing masked; nothing masked: %.3f %% off its judge\n", brushName(type), spared, slipped, alone, other,
                    double(100.0f * offPlain / largest));
        CHECK(slipped == 0 && alone > 100 && other == 0);
        if (type != BrushType::Trim) CHECK(spared > 100); // (Trim takes nothing off out there)
        CHECK(off <= 1.05f * offPlain + 1e-5f * largest); // (as near the judge as with nothing masked: the hand-over is a first-order step)
        // (Three dabs on the spot: the second copy moved points and handed nothing on, yet the next dab finds every normal true. The places are not compared:
        // the masked points stay behind, and from the second dab on they tilt that copy's plane.)
        const float off3 = stroke(head, type, Held::OtherCopyOnly, true, true, 3, 0.01f, false, true).normalsOff, control = stroke(head, type, Held::Nothing, true, true, 3, 0.01f, false, true).normalsOff;
        std::printf("FAR MASK %s: normals after any of three dabs at most %.6f from ones made anew, with nothing masked %.6f\n", brushName(type), double(off3), double(control));
        CHECK(control < 1e-3f);
        CHECK(off3 < 1e-3f);
    }
}

// The same mask under the pen's copy and, mirrored, under the other one: how far the two results are from being each other's mirror image. Asking the whole
// model, asking each copy's own reach, and the judge, whose copies read true normals but are laid one after the other too. Sizes only.
TEST(mirror_mask_under_one_copy_sizes) {
    const Head head(1'000'000);
    const std::vector<glm::vec3>& p0 = head.mesh.positions;
    std::map<std::tuple<long, long, long>, uint32_t> at;
    const auto key = [](const glm::vec3& v, float sign) { return std::make_tuple(std::lround(double(sign * v.x) * 1e5), std::lround(double(v.y) * 1e5), std::lround(double(v.z) * 1e5)); };
    for (size_t v = 0; v < p0.size(); ++v) at[key(p0[v], 1.0f)] = uint32_t(v);
    for (const BrushType type : {BrushType::Standard, BrushType::Flatten}) {
        Result lays[3][2]; // ([way][0 masked under the pen's copy, 1 under the other])
        double percent[3] = {}, control[3] = {}; // (control: the same with the pen 0.0001 radii aside: below it nothing can be told)
        size_t pairs = 0;
        for (int way = 0; way < 3; ++way) { // (0 as before, 1 now, 2 the judge)
            const Result pen = stroke(head, type, Held::PenCopyOnly, true, way != 0, 3, 0.01f, false, false, way == 2),
                         other = stroke(head, type, Held::OtherCopyOnly, true, way != 0, 3, 0.01f, false, false, way == 2);
            float off = 0.0f, largest = 0.0f;
            pairs = 0;
            for (size_t v = 0; v < p0.size(); ++v) {
                const auto it = at.find(key(p0[v], -1.0f));
                if (it == at.end()) continue;
                const glm::vec3 a = pen.at[v] - p0[v], b = other.at[it->second] - p0[it->second];
                ++pairs, largest = std::max(largest, glm::length(a)), off = std::max(off, glm::distance(a, glm::vec3(-b.x, b.y, b.z)));
            }
            percent[way] = double(100.0f * off / largest);
            for (const Held held : {Held::PenCopyOnly, Held::OtherCopyOnly}) {
                const Result aside = stroke(head, type, held, true, way != 0, 3, 0.01f, false, false, way == 2, 1e-4f);
                const Result& here = held == Held::PenCopyOnly ? pen : other;
                float o = 0.0f;
                for (size_t v = 0; v < p0.size(); ++v) o = std::max(o, glm::distance(aside.at[v], here.at[v]));
                control[way] = std::max(control[way], double(100.0f * o / largest));
            }
            lays[way][0] = pen, lays[way][1] = other;
        }
        std::printf("FAR MASK SIDES %s: masked under the pen's copy against under the other, %% of the largest move: as before %.3f (control %.3f), now %.3f (%.3f), the judge %.3f (%.3f), %zu pairs\n", brushName(type), percent[0], control[0], percent[1],
                    control[1], percent[2], control[2], pairs);
        CHECK(pairs > p0.size() / 2);
        // Each side against the judge's lay of the same side: everywhere, and in the strip along the mask's edge. Now never farther from it than before.
        RayHit hit;
        CHECK(head.bvh.raycast(head.mesh, glm::vec3(0.25f * kRadius, -0.01f, 5.0f), glm::vec3(0.0f, 0.0f, -1.0f), hit));
        for (int s = 0; s < 2; ++s) {
            const glm::vec3 free(s ? hit.position.x : -hit.position.x, hit.position.y, hit.position.z); // (the copy with nothing masked)
            float largest = 0.0f, off[2][2] = {};
            size_t strip = 0;
            for (size_t v = 0; v < p0.size(); ++v) {
                largest = std::max(largest, glm::distance(lays[2][s].at[v], p0[v]));
                const bool edge = std::abs(glm::distance(p0[v], free) - 1.1f * kRadius) < 0.1f * kRadius && (p0[v].x > 0.0f) == (s == 0);
                strip += edge;
                for (int way = 0; way < 2; ++way) {
                    const float o = glm::distance(lays[way][s].at[v], lays[2][s].at[v]);
                    off[way][0] = std::max(off[way][0], o);
                    if (edge) off[way][1] = std::max(off[way][1], o);
                }
            }
            const double k = 100.0 / double(largest);
            std::printf("FAR MASK SIDES %s, %s: off the judge's lay, before %.3f %%, now %.3f; in the strip at the mask's edge (%zu vertices) before %.3f, now %.3f; the judge's control %.3f\n", brushName(type),
                        name(s ? Held::OtherCopyOnly : Held::PenCopyOnly), k * double(off[0][0]), k * double(off[1][0]), strip, k * double(off[0][1]), k * double(off[1][1]), control[2]);
            CHECK(strip > 100);
            CHECK(off[1][0] <= off[0][0] + float(control[2] / k));
            CHECK(off[1][1] <= off[0][1] + float(control[2] / k));
        }
    }
}

// With Front faces only the dab leaves out the wall behind the skin, masked or not: the stroke is the one with nothing masked.
TEST(mirror_mask_on_a_wall_the_brush_leaves_out) {
    const Head head(1'000'000, false, 0.1f);
    for (const BrushType type : kHandsOver) {
        const Result plain = stroke(head, type, Held::Nothing, true, true, 1, 0.30f, true);
        CHECK(plain.at != head.mesh.positions);
        CHECK(sameBits(plain, stroke(head, type, Held::WallBehind, true, true, 1, 0.30f, true)));
        // (the test sees the fault; Trim on a thin part never hands over)
        if (type != BrushType::Trim) CHECK(!sameBits(plain, stroke(head, type, Held::WallBehind, true, false, 1, 0.30f, true)));
    }
}

// Clay's hand-over leaves out its start weights: it stays as it was in every case, until its copies keep them.
TEST(mirror_far_mask_clay_as_before) {
    const Head head(100'000, true);
    for (const Held held : {Held::Nothing, Held::ZeroMask, Held::PointBehind, Held::FaceBehind, Held::BandUnder, Held::FaceUnder, Held::FaceAtTheRim, Held::PointPastTheRim, Held::PieceInside})
        for (const bool mirror : {true, false}) CHECK(sameBits(stroke(head, BrushType::Clay, held, mirror), stroke(head, BrushType::Clay, held, mirror, false)));
}

// The surface itself, on a dense sphere with its far cap masked: the cap stays, nothing moves outside the brush, folds or spikes at the edge of the band, a
// raising brush sinks nothing, and the halves are as alike as with nothing masked (not more: the copies are laid one after the other).
TEST(mirror_far_mask_invariant_on_a_dense_sphere) {
    const std::vector<glm::vec3> before = geom::denseSphereFixture().mesh.positions, normals = geom::denseSphereFixture().mesh.normals;
    const std::vector<uint32_t> map = geom::mirrorMapX(geom::denseSphereFixture().mesh);
    const float edge = geom::meanEdge(geom::denseSphereFixture().mesh), pen = 0.25f * kRadius;
    std::vector<glm::vec3> centers;
    for (float y = -0.30f; y <= 0.30f; y += 0.15f * kRadius)
        for (const float side : {1.0f, -1.0f}) centers.push_back(glm::vec3(side * pen, y, std::sqrt(1.0f - pen * pen - y * y)));
    const auto lay = [&](BrushType type, bool cap, bool asksRegion) {
        Document d = geom::denseSphere();
        d.sculptor.heldAsksRegion = asksRegion;
        if (cap) {
            d.mesh.ensureMask(0.0f);
            for (size_t v = 0; v < before.size(); ++v)
                if (before[v].z < -0.8f) d.mesh.mask[v] = 1.0f;
        }
        d.sculptor.beginStroke(d.mesh, "stroke");
        for (size_t i = 0; i < centers.size(); i += 2) {
            RayHit hit;
            CHECK(d.bvh.raycast(d.mesh, glm::vec3(pen, centers[i].y, 5.0f), glm::vec3(0.0f, 0.0f, -1.0f), hit));
            DabParams p;
            p.center = hit.position, p.pickNormal = glm::normalize(hit.normal), p.viewDir = p.pickDir = glm::vec3(0.0f, 0.0f, -1.0f);
            p.radius = kRadius, p.strength = 0.5f;
            if (i) p.strokeDelta = centers[i] - centers[i - 2];
            d.sculptor.dab(d.mesh, d.bvh, type, p, Symmetry{true, false, false});
        }
        d.sculptor.endStroke();
        return d;
    };
    for (const BrushType type : {BrushType::Standard, BrushType::Flatten}) {
        const Document plain = lay(type, false, true), now = lay(type, true, true), was = lay(type, true, false);
        const float most = geom::maxMove(before, now.mesh), apart = geom::symmetryError(now.mesh, map), apartPlain = geom::symmetryError(plain.mesh, map);
        const geom::EdgeReport rim = geom::edgeOutliers(now.mesh, before, centers, kRadius, edge), rimPlain = geom::edgeOutliers(plain.mesh, before, centers, kRadius, edge);
        std::printf("FAR MASK on a dense sphere, %s: largest move %.5f, halves apart %.6f (nothing masked %.6f, before %.6f), edge of the band %.4f edges (%.4f), spikes %d\n", brushName(type), double(most), double(apart),
                    double(apartPlain), double(geom::symmetryError(was.mesh, map)), double(rim.worst), double(rimPlain.worst), rim.spikes);
        CHECK(most > 0.0f);
        CHECK(was.mesh.positions != plain.mesh.positions); // (the test sees the fault)
        CHECK(now.mesh.positions == plain.mesh.positions);
        CHECK(apart <= apartPlain);
        if (type == BrushType::Standard) CHECK(apart < 0.06f * most); // (Flatten moves a tenth as far, and its copies stand lower or higher by their order)
        for (size_t v = 0; v < before.size(); ++v)
            if (before[v].z < -0.8f && now.mesh.positions[v] != before[v]) { CHECK(!"the masked cap moved"); break; }
        CHECK(geom::maxMoveOutside(before, now.mesh, centers, kRadius + 2.0f * most) == 0.0f);
        CHECK(geom::nonFinite(now.mesh) == 0 && geom::flippedFaces(before, now.mesh) == 0);
        CHECK(rim.spikes == 0);
        if (type == BrushType::Standard) CHECK(geom::maxSink(before, now.mesh, normals) <= 1e-6f);
    }
}

// What the asking costs: a mirrored dab by the middle line of a 1M head with something masked or hidden at its back, before and now, turn about.
TEST(nightly_mirror_far_mask_price) {
    const Head head(1'000'000);
    const std::vector<Held> cases = {Held::Nothing, Held::PointBehind, Held::FaceBehind};
    for (const BrushType type : {BrushType::Standard, BrushType::Flatten}) {
        std::map<std::pair<size_t, int>, std::vector<double>> ms;
        for (int round = 0; round < 12; ++round) // (the first is thrown away)
            for (size_t c = 0; c < 2 * cases.size(); ++c) {
                const size_t k = (c + size_t(round)) % (2 * cases.size());
                const double took = stroke(head, type, cases[k / 2], true, k % 2 != 0, 2).ms;
                if (round) ms[{k / 2, int(k % 2)}].push_back(took);
            }
        for (auto& m : ms) std::sort(m.second.begin(), m.second.end());
        const auto mid = [&](size_t c, int now) { return ms[{c, now}][5]; };
        for (size_t c = 0; c < cases.size(); ++c)
            std::printf("FAR MASK PRICE %s, %s: before %.3f ms a dab, now %.3f: %.3f x; the asking alone (now, against now with nothing): %.3f x\n", brushName(type), name(cases[c]), mid(c, 0), mid(c, 1), mid(c, 1) / mid(c, 0),
                        mid(c, 1) / mid(0, 1));
        std::fflush(stdout);
    }
}
