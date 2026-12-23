// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// sf_heavy_bench: one stroke of a fixed list of dabs on a dense plain mesh, timed dab by dab, and its shape compared bit
// for bit with the shape another build made of the same list.
//   sf_heavy_bench [--file model.sfproj | --tris N] [--brush standard,clay,move,smooth] [--px 25,120,240,400]
//                  [--dabs N] [--runs K] [--batch N] [--mode plain|draft|adaptive] [--label NAME]
//                  [--save DIR | --ref DIR] [--poke] [--log] [--selfcheck]
// Why not the app's benchmark alone: a live stroke drops dabs when they take too long (25 instead of 165 on Lucy 28M at
// 240 px), so a faster build does other work and makes another shape. Here every build places the same dabs: the brush
// size in pixels of a 1920 x 1080 view of the whole model, a dab every 0.15 radii along the benchmark's figure eight, each
// centre picked on the surface the dabs before it left. Not in here: the GPU's copy, the frame, the wait between
// threads (SF_BENCH_HEAVY=1 in the app measures pen to picture).
// Prints a tab-separated HEAD line and one ROW per run. Times in ms. "rest" = the dab's time outside the three
// clocks of SculptTimings (undo capture among it). --save writes each case's result, --ref compares with it: exit 1 when
// anything differs, or when undo does not give the start back. --batch N: N dabs between beginBatch and endBatch, as the
// app's stroke thread places waiting dabs (a time is then the batch's, divided by its dabs).
#include "core/Document.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/Sculpt.h"
#include "core/Stroke.h"
#include "core/ThreadPool.h"
#include "render/Camera.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

using namespace sf;
using Clock = std::chrono::steady_clock;

namespace {

constexpr float kViewW = 1920.0f, kViewH = 1080.0f;
constexpr float kSpacing = 0.15f;  // of the radius, between dabs
constexpr float kMoveStepPx = 16.0f; // Move: the pointer's way in one frame (about 1000 px/s at 60 Hz), in 4 samples

double msSince(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }

struct Options {
    std::string file, label = "build", saveDir, refDir, mode = "plain";
    std::vector<std::string> brushes{"standard", "clay", "move", "smooth"};
    std::vector<float> px{25.0f, 120.0f, 240.0f, 400.0f};
    size_t tris = 2'000'000;
    int dabs = 60, runs = 3, batch = 1;
    bool poke = false, log = false, selfcheck = false;
};

// 64-bit words, so 28M triangles hash in a fraction of a second.
uint64_t hashOf(const std::vector<glm::vec3>& v) {
    uint64_t h = 1469598103934665603ull;
    const char* p = reinterpret_cast<const char*>(v.data());
    const size_t bytes = v.size() * sizeof(glm::vec3);
    size_t i = 0;
    for (; i + 8 <= bytes; i += 8) {
        uint64_t w;
        std::memcpy(&w, p + i, 8);
        h = (h ^ w) * 1099511628211ull;
        h ^= h >> 29;
    }
    for (; i < bytes; ++i) h = (h ^ uint8_t(p[i])) * 1099511628211ull;
    return h;
}

bool sameBits(const glm::vec3& a, const glm::vec3& b) { return std::memcmp(&a, &b, sizeof a) == 0; }

double percentile(std::vector<double> v, double q) { // nearest rank: a time that was measured, never one between two
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    return v[std::min(v.size() - 1, size_t(std::max(0.0, std::ceil(q * double(v.size())) - 1.0)))];
}

// A stroke's result: what it changed of the start.
struct Shape {
    uint64_t start = 0; // hash of the positions it began from
    uint64_t positions = 0, normals = 0;
    uint32_t dabs = 0;
    std::vector<uint32_t> index;
    std::vector<glm::vec3> pos, nrm;
};

struct Header {
    char magic[8];
    uint64_t start, positions, normals, count;
    uint32_t dabs, pad;
};

bool saveShape(const std::string& path, const Shape& s) {
    std::ofstream f(path, std::ios::binary);
    Header h{{'S', 'F', 'H', 'B', '1', 0, 0, 0}, s.start, s.positions, s.normals, s.index.size(), s.dabs, 0};
    f.write(reinterpret_cast<const char*>(&h), sizeof h);
    f.write(reinterpret_cast<const char*>(s.index.data()), std::streamsize(s.index.size() * 4));
    f.write(reinterpret_cast<const char*>(s.pos.data()), std::streamsize(s.pos.size() * sizeof(glm::vec3)));
    f.write(reinterpret_cast<const char*>(s.nrm.data()), std::streamsize(s.nrm.size() * sizeof(glm::vec3)));
    f.flush();
    return bool(f);
}

bool loadShape(const std::string& path, size_t vertices, Shape& s) {
    std::ifstream f(path, std::ios::binary);
    Header h{};
    if (!f.read(reinterpret_cast<char*>(&h), sizeof h) || std::memcmp(h.magic, "SFHB1", 6) != 0 || h.count > vertices) return false;
    s.start = h.start, s.positions = h.positions, s.normals = h.normals, s.dabs = h.dabs;
    s.index.resize(h.count), s.pos.resize(h.count), s.nrm.resize(h.count);
    f.read(reinterpret_cast<char*>(s.index.data()), std::streamsize(h.count * 4));
    f.read(reinterpret_cast<char*>(s.pos.data()), std::streamsize(h.count * sizeof(glm::vec3)));
    f.read(reinterpret_cast<char*>(s.nrm.data()), std::streamsize(h.count * sizeof(glm::vec3)));
    if (!f) return false;
    return std::all_of(s.index.begin(), s.index.end(), [&](uint32_t v) { return v < vertices; });
}

struct Difference {
    std::string verdict = "-"; // "identical", "DIFFERENT" or why it could not be compared
    size_t positions = 0, normals = 0, flipped = 0;
    double max = 0.0, p99 = 0.0, median = 0.0; // of the vertices that differ, in brush radii
    double angle = 0.0;                        // the largest between two normals, degrees
    bool bad() const { return verdict != "-" && verdict != "identical"; }
};

struct Bench {
    Options opt;
    Document doc;
    std::vector<glm::vec3> startPos, startNrm;
    uint64_t startHash = 0;
    Camera cam;

    bool pick(const glm::vec2& q, RayHit& hit) const {
        glm::vec3 o, d;
        cam.screenRay(q.x, q.y, kViewW, kViewH, o, d);
        return doc.bvh.raycast(doc.mesh, o, d, hit);
    }

    // The benchmark's figure eight, fitted as it fits it (ProofMode.cpp: smaller until 2 of 120 points find no surface
    // within the brush circle, lying or upright, whichever stays larger), so a dab here moves what a dab there moves.
    float pathR = 0.0f;
    bool upright = false;
    glm::vec2 at(double phi) const {
        const glm::vec2 d(pathR * 1.25f * float(std::sin(phi)), pathR * 0.75f * float(std::sin(2.0 * phi)));
        return glm::vec2(kViewW, kViewH) * 0.5f + (upright ? glm::vec2(d.y, d.x) : d);
    }
    bool pickNear(const glm::vec2& q, float px, RayHit& hit) const {
        return pickNearCursor(q.x, q.y, px, [&](float x, float y, RayHit& h) { return pick(glm::vec2(x, y), h); }, hit);
    }
    void fitPath(float px) {
        const float full = 0.26f * kViewH;
        auto fit = [&](bool up) {
            upright = up;
            pathR = full;
            for (int k = 0; k < 12; ++k, pathR *= 0.85f) {
                int miss = 0;
                RayHit h;
                for (int i = 0; i < 120; ++i) miss += !pickNear(at(6.283185307179586 * 3.0 * i / 120.0), px, h);
                if (miss <= 2) break;
            }
            return pathR;
        };
        const float lying = fit(false);
        if (lying < full && fit(true) < lying) upright = false, pathR = lying;
    }
    std::vector<glm::vec2> path(float stepPx, int n) const {
        std::vector<glm::vec2> out{at(0.0)};
        glm::vec2 last = out[0];
        double way = 0.0;
        for (double phi = 0.0; int(out.size()) < n;) {
            phi += 1e-4;
            const glm::vec2 q = at(phi);
            way += double(glm::length(q - last));
            last = q;
            if (way >= double(stepPx)) out.push_back(q), way -= double(stepPx);
        }
        return out;
    }

    bool load() {
        if (!opt.file.empty()) {
            std::string error;
            if (!loadProject(opt.file, doc, error)) {
                std::fprintf(stderr, "heavy bench: %s: %s\n", opt.file.c_str(), error.c_str());
                return false;
            }
        } else {
            Mesh m = makeQuadSphere(std::max(8, int(std::sqrt(double(opt.tris) / 12.0))), 2.0f);
            m.multires.reset();
            // (not a perfect sphere: Smooth must have something to smooth)
            for (glm::vec3& p : m.positions) p *= 1.0f + 0.01f * std::sin(23.0f * p.x) * std::sin(19.0f * p.y) * std::sin(29.0f * p.z);
            m.rebuildTopology();
            doc.setMesh(std::move(m), "Bench");
        }
        doc.syncBvh();
        // (every normal from the positions, so the start is the same whatever the file held)
        startPos = doc.mesh.positions;
        startNrm = doc.mesh.normals;
        startHash = hashOf(startPos);
        AABB box;
        for (const glm::vec3& p : startPos) box.expand(p);
        cam.aspect = kViewW / kViewH;
        cam.frame(box);
        return true;
    }

    Difference compare(const Shape& now, float radius) {
        Difference d;
        if (opt.refDir.empty()) return d;
        Shape ref;
        if (!loadShape(shapePath(opt.refDir), startPos.size(), ref)) return d.verdict = "NO-REFERENCE", d;
        if (ref.start != now.start) return d.verdict = "OTHER-MODEL", d;
        if (ref.dabs != now.dabs) return d.verdict = "OTHER-DABS", d;
        std::vector<glm::vec3> pos = startPos, nrm = startNrm;
        for (size_t i = 0; i < ref.index.size(); ++i) pos[ref.index[i]] = ref.pos[i], nrm[ref.index[i]] = ref.nrm[i];
        std::vector<double> far;
        const Mesh& m = doc.mesh;
        for (size_t v = 0; v < pos.size(); ++v) {
            if (!sameBits(pos[v], m.positions[v])) far.push_back(double(glm::length(pos[v] - m.positions[v])) / double(radius));
            if (!sameBits(nrm[v], m.normals[v])) {
                ++d.normals;
                const double s = double(glm::length(glm::cross(nrm[v], m.normals[v]))), c = double(glm::dot(nrm[v], m.normals[v]));
                d.angle = std::max(d.angle, std::atan2(s, c) * 57.29577951308232);
            }
        }
        d.positions = far.size();
        if (!far.empty()) {
            d.max = percentile(far, 1.0), d.p99 = percentile(far, 0.99), d.median = percentile(far, 0.5);
            for (const glm::uvec3& t : m.triangles) {
                const glm::vec3 a = glm::cross(pos[t.y] - pos[t.x], pos[t.z] - pos[t.x]);
                const glm::vec3 b = glm::cross(m.positions[t.y] - m.positions[t.x], m.positions[t.z] - m.positions[t.x]);
                d.flipped += glm::dot(a, b) < 0.0f;
            }
        }
        d.verdict = d.positions || d.normals ? "DIFFERENT" : "identical";
        return d;
    }

    std::string caseName;
    std::string shapePath(const std::string& dir) const {
        return (std::filesystem::path(dir) / (caseName + "-" + std::to_string(opt.dabs) + ".shape")).string();
    }

    // One run of one case; false when something differs from the reference or undo is not exact.
    bool run(const std::string& brush, float px, int runIndex) {
        Mesh& m = doc.mesh;
        const BrushType type = brush == "clay" ? BrushType::Clay : brush == "smooth" ? BrushType::Smooth : brush == "move" ? BrushType::Move : BrushType::Standard;
        const bool move = type == BrushType::Move;
        caseName = brush + "-" + std::to_string(int(px));
        const float stepPx = move ? kMoveStepPx : kSpacing * px;
        fitPath(px);
        if (runIndex == 1) std::fprintf(stderr, "%s: path radius %.0f px%s\n", caseName.c_str(), double(pathR), upright ? ", upright" : "");
        const std::vector<glm::vec2> dabs = path(move ? stepPx / 4.0f : stepPx, move ? opt.dabs * 4 + 1 : opt.dabs);
        Sculptor& s = doc.sculptor;
        s.draftStrokes = opt.mode == "draft";
        s.adaptiveDabs = opt.mode == "adaptive";
        const SculptTimings before = s.timings;
        std::vector<double> ms, picks;
        size_t placed = 0;
        float radius0 = 0.0f;
        glm::vec3 last(0.0f);
        double grabMs = 0.0;
        auto params = [&](const glm::vec2& q, const RayHit& hit) {
            DabParams p;
            p.center = hit.position;
            p.viewDir = cam.forward();
            p.eye = cam.position(), p.hasEye = true;
            p.pickDir = hit.position - cam.position();
            p.pickNormal = glm::length(hit.normal) > 0.0f ? glm::normalize(hit.normal) : glm::vec3(0.0f);
            const float wpp = cam.worldPerPixel(hit.position, kViewH);
            p.radius = px * wpp;
            p.pxPerUnit = 1.0f / wpp;
            p.strength = type == BrushType::Smooth ? 0.5f : 0.35f;
            p.alphaUp = cam.rotate(glm::vec3(0.0f, 1.0f, 0.0f));
            p.strokeDelta = placed ? hit.position - last : glm::vec3(0.0f);
            last = hit.position;
            if (!placed) radius0 = p.radius;
            (void)q;
            return p;
        };
        s.beginStroke(m, brush);
        if (move) {
            RayHit hit;
            if (!pickNear(dabs[0], px, hit)) return std::fprintf(stderr, "heavy bench: %s: nothing under the pen\n", caseName.c_str()), false;
            const DabParams p = params(dabs[0], hit);
            auto t = Clock::now();
            s.beginGrab(m, doc.bvh, p, Symmetry{});
            grabMs = msSince(t);
            const float wpp = 1.0f / p.pxPerUnit;
            for (int i = 0; i < opt.dabs; ++i) {
                glm::vec3 deltas[4];
                for (int k = 0; k < 4; ++k) {
                    const glm::vec2 d = (dabs[size_t(i * 4 + k + 1)] - dabs[size_t(i * 4 + k)]) * wpp;
                    deltas[k] = cam.rotate(glm::vec3(d.x, -d.y, 0.0f));
                }
                t = Clock::now();
                s.grabMoves(m, deltas);
                s.grabFinish(m, doc.bvh);
                ms.push_back(msSince(t));
                ++placed;
                if (opt.log) std::fprintf(stderr, "%s run %d step %d: %.2f ms\n", caseName.c_str(), runIndex, i, ms.back());
            }
        } else {
            for (size_t i = 0; i < dabs.size();) {
                const size_t end = std::min(dabs.size(), i + size_t(std::max(1, opt.batch)));
                const auto t = Clock::now();
                double pickMs = 0.0;
                size_t here = 0;
                s.beginBatch();
                for (; i < end; ++i) {
                    const auto tp = Clock::now();
                    RayHit hit;
                    const bool on = pickNear(dabs[i], px, hit);
                    pickMs += msSince(tp);
                    if (!on) continue;
                    s.dab(m, doc.bvh, type, params(dabs[i], hit), Symmetry{});
                    ++placed, ++here;
                }
                s.endBatch(m, doc.bvh);
                s.catchUpBehind(m, doc.bvh, 0.35); // (as the app's stroke thread does after each batch)
                if (!here) continue;
                const double each = msSince(t) / double(here);
                for (size_t k = 0; k < here; ++k) ms.push_back(each), picks.push_back(pickMs / double(here));
                if (opt.log) std::fprintf(stderr, "%s run %d dab %zu: %.2f ms (pick %.2f)\n", caseName.c_str(), runIndex, i, each, picks.back());
            }
        }
        const SculptTimings after = s.timings;
        auto t = Clock::now();
        s.flushDraft(m, doc.bvh);
        doc.undo.push(s.endStroke());
        const double penUp = msSince(t);
        std::fprintf(stderr, "%s run %d: %zu vertices four at once\n", caseName.c_str(), runIndex, s.wideVertices);
        s.draftStrokes = s.adaptiveDabs = false;

        Shape now;
        now.start = startHash;
        now.dabs = uint32_t(placed);
        if (opt.poke) { // the smallest possible difference, to see the comparison catch it
            for (size_t v = 0; v < startPos.size(); ++v)
                if (!sameBits(m.positions[v], startPos[v])) {
                    m.positions[v].x = std::nextafter(m.positions[v].x, 1e9f);
                    break;
                }
        }
        now.positions = hashOf(m.positions);
        now.normals = hashOf(m.normals);
        size_t moved = 0;
        for (size_t v = 0; v < startPos.size(); ++v) moved += !sameBits(m.positions[v], startPos[v]);
        const Difference diff = compare(now, radius0);
        bool ok = !diff.bad();
        if (!opt.saveDir.empty() && runIndex == 1) {
            for (size_t v = 0; v < startPos.size(); ++v)
                if (!sameBits(m.positions[v], startPos[v]) || !sameBits(m.normals[v], startNrm[v]))
                    now.index.push_back(uint32_t(v)), now.pos.push_back(m.positions[v]), now.nrm.push_back(m.normals[v]);
            if (!saveShape(shapePath(opt.saveDir), now)) std::fprintf(stderr, "heavy bench: cannot write %s\n", shapePath(opt.saveDir).c_str()), ok = false;
        }

        t = Clock::now();
        const bool undone = doc.undo.undo(m, doc.bvh);
        const double undoMs = msSince(t);
        size_t undoPos = 0, undoNrm = 0;
        for (size_t v = 0; v < startPos.size(); ++v) undoPos += !sameBits(m.positions[v], startPos[v]), undoNrm += !sameBits(m.normals[v], startNrm[v]);
        if (opt.poke) undoPos = undoNrm = 0; // (the poke is not in the undo step)
        // Each run begins from the start, exactly, even when undo did not give it back.
        m.positions = startPos;
        m.normals = startNrm;
        doc.bvh.build(m);
        doc.undo.clear();
        ok = ok && undone && undoPos == 0;

        const double n = std::max<double>(1.0, double(ms.size()));
        double sum = 0.0, pickSum = 0.0;
        for (double x : ms) sum += x;
        for (double x : picks) pickSum += x;
        const double kernel = (after.kernelMs - before.kernelMs) / n, normals = (after.normalsMs - before.normalsMs) / n, bvh = (after.bvhMs - before.bvhMs) / n;
        std::printf("ROW\t%s\t%s\t%s\t%d\t%d\t%d\t%zu\t%.1f\t%.0f\t%zu\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.1f\t%.1f\t%016llx\t%016llx\t%zu\t%zu\t%s\t%zu\t%zu\t%.3g\t%.3g\t%.3g\t%.3g\t%zu\n",
                    opt.label.c_str(), caseName.c_str(), opt.mode.c_str(), opt.batch, int(ThreadPool::shared().threads()), runIndex, placed, double(stepPx),
                    double(after.vertices - before.vertices) / n, moved, percentile(ms, 0.5), percentile(ms, 0.99), percentile(ms, 1.0), sum / n, pickSum / n, kernel,
                    normals, bvh, sum / n - pickSum / n - kernel - normals - bvh, penUp, undoMs, (unsigned long long)now.positions, (unsigned long long)now.normals,
                    undoPos, undoNrm, diff.verdict.c_str(), diff.positions, diff.normals, diff.max, diff.p99, diff.median, diff.angle, diff.flipped);
        if (move) std::fprintf(stderr, "%s run %d: pen down (the grab) %.1f ms\n", caseName.c_str(), runIndex, grabMs);
        std::fflush(stdout);
        return ok;
    }

    int all() {
        if (!load()) return 2;
        std::fprintf(stderr, "heavy bench: %zu triangles, %zu vertices, start %016llx\n", doc.mesh.triangleCount(), doc.mesh.vertexCount(),
                     (unsigned long long)startHash);
        std::printf("HEAD\tbuild\tcase\tmode\tbatch\tthreads\trun\tdabs\tstep_px\tverts_dab\tmoved\tmedian\tp99\tworst\tmean\tpick\tkernel\tnormals\tbvh\trest\tpen_up\tundo\t"
                    "pos_hash\tnrm_hash\tundo_pos\tundo_nrm\tshape\tdiff_pos\tdiff_nrm\tmax_radii\tp99_radii\tmedian_radii\tangle_deg\tflipped\n");
        bool ok = true;
        for (int r = 1; r <= opt.runs; ++r) // (the runs in turn over the cases: a slow minute hits every case, not all runs of one)
            for (const std::string& b : opt.brushes)
                for (float px : opt.px) ok = run(b, px, r) && ok;
        return ok ? 0 : 1;
    }
};

// The bench judged by its own rule, on a small mesh: the same build is identical twice, one bit of one vertex is caught,
// and so is a stroke one dab shorter.
int selfcheck() {
    const std::string dir = (std::filesystem::temp_directory_path() / ("sf-heavy-bench-" + std::to_string(Clock::now().time_since_epoch().count()))).string();
    std::filesystem::create_directories(dir);
    int failures = 0;
    auto expect = [&](const char* what, int want, auto&& change) {
        auto b = std::make_unique<Bench>();
        b->opt.tris = 400'000;
        b->opt.px = {120.0f};
        b->opt.dabs = 12;
        b->opt.runs = 1;
        change(b->opt);
        const int got = b->all();
        std::fprintf(stderr, "selfcheck: %s: exit %d, expected %d\n", what, got, want);
        failures += got != want;
    };
    expect("save", 0, [&](Options& o) { o.saveDir = dir; });
    expect("the same again, twice", 0, [&](Options& o) { o.refDir = dir, o.runs = 2; });
    expect("one bit of one vertex", 1, [&](Options& o) { o.refDir = dir, o.poke = true; });
    std::filesystem::copy_file(dir + "/standard-120-12.shape", dir + "/standard-120-11.shape");
    expect("one dab short", 1, [&](Options& o) { o.refDir = dir, o.dabs = 11, o.brushes = {"standard"}; });
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    return failures ? 1 : 0;
}

} // namespace

// Two strokes of the same dabs (SF_MEASURE_OUT of the app), along the way: how far the meshes lie apart around each dab, in % of the
// depth of one dab, and whether that jumps where the second stroke's dabs change between fused and single (as the app logged them, not guessed from the reach).
int along(const char* fileA, const char* fileB) {
    struct Out {
        uint64_t head[3] = {};
        float depth = 0.0f;
        std::vector<glm::vec4> at;
        std::vector<uint64_t> reach;
        std::vector<uint8_t> fused;
        std::vector<glm::vec3> p;
    } o[2];
    for (int i = 0; i < 2; ++i) {
        std::ifstream f(i ? fileB : fileA, std::ios::binary);
        f.read(reinterpret_cast<char*>(o[i].head), sizeof o[i].head);
        f.read(reinterpret_cast<char*>(&o[i].depth), sizeof o[i].depth);
        if (!f || o[i].head[0] > (uint64_t(1) << 32) || o[i].head[1] > 100000) return std::fprintf(stderr, "can't read %s\n", i ? fileB : fileA), 2;
        o[i].at.resize(o[i].head[1]), o[i].reach.resize(o[i].head[1]), o[i].fused.resize(o[i].head[1]), o[i].p.resize(o[i].head[0]);
        f.read(reinterpret_cast<char*>(o[i].at.data()), std::streamsize(o[i].at.size() * sizeof(glm::vec4)));
        f.read(reinterpret_cast<char*>(o[i].reach.data()), std::streamsize(o[i].reach.size() * 8));
        f.read(reinterpret_cast<char*>(o[i].fused.data()), std::streamsize(o[i].fused.size()));
        f.read(reinterpret_cast<char*>(o[i].p.data()), std::streamsize(o[i].p.size() * sizeof(glm::vec3)));
        if (!f) return std::fprintf(stderr, "%s is cut short\n", i ? fileB : fileA), 2;
    }
    if (std::memcmp(o[0].head, o[1].head, sizeof o[0].head) != 0 || !(o[0].depth > 0.0f)) return std::printf("ALONG not comparable: other dabs or another mesh\n"), 2;
    const size_t n = o[0].at.size();
    std::vector<std::vector<float>> d(n); // the vertices nearest to each dab
    for (size_t v = 0; v < o[0].p.size(); ++v) {
        size_t best = n;
        float near = 1e30f;
        for (size_t k = 0; k < n; ++k) {
            const glm::vec3 q = o[0].p[v] - glm::vec3(o[0].at[k]);
            const float l = glm::dot(q, q);
            if (l < near && l <= o[0].at[k].w * o[0].at[k].w) near = l, best = k;
        }
        if (best < n) d[best].push_back(glm::distance(o[0].p[v], o[1].p[v]) / o[0].depth * 100.0f);
    }
    std::vector<double> mean(n, 0.0);
    double most = 0.0;
    std::printf("ALONG\tdab\treach\tfused\tmean %%\tp99 %%\tworst %%\n");
    for (size_t k = 0; k < n; ++k) {
        std::sort(d[k].begin(), d[k].end());
        double sum = 0.0;
        for (float x : d[k]) sum += double(x);
        mean[k] = d[k].empty() ? 0.0 : sum / double(d[k].size());
        const double worst = d[k].empty() ? 0.0 : double(d[k].back());
        most = std::max(most, worst);
        std::printf("ALONG\t%zu\t%llu\t%d\t%.3f\t%.3f\t%.3f\n", k, (unsigned long long)o[0].reach[k], int(o[1].fused[k]), mean[k], d[k].empty() ? 0.0 : double(d[k][size_t(double(d[k].size() - 1) * 0.99)]), worst);
    }
    // The step at the change beside the steps elsewhere (a step: from one dab's mean to the next one's).
    std::vector<double> steps;
    double atChange = 0.0;
    size_t changes = 0;
    for (size_t k = 1; k < n; ++k) {
        const double step = std::abs(mean[k] - mean[k - 1]);
        bool here = false; // (one dab to each side counts as the change; the first dab is always placed alone: not a change)
        for (size_t j = k > 2 ? k - 1 : 2; j <= std::min(n - 1, k + 1); ++j)
            here |= o[1].fused[j] != o[1].fused[j - 1];
        if (here) atChange = std::max(atChange, step), ++changes;
        else steps.push_back(step);
    }
    std::sort(steps.begin(), steps.end());
    const double usual = steps.empty() ? 0.0 : steps[size_t(double(steps.size() - 1) * 0.95)];
    size_t fused = 0, unknown = 0, over = 0;
    for (size_t k = 0; k < n; ++k) fused += o[1].fused[k] == 1, unknown += o[1].fused[k] > 1, over += o[0].reach[k] >= Sculptor::kAdaptiveMinVertices;
    std::printf("ALONG %zu dabs, %zu fused; %zu of them reach %zu vertices or more\n", n, fused, over, Sculptor::kAdaptiveMinVertices);
    if (unknown) return std::printf("ALONG %zu dabs were not logged: says nothing\n", unknown), 2;
    if (!changes) std::printf("ALONG worst %.2f %% of a dab's depth; no change between fused and single dabs on the way\n", most);
    else std::printf("ALONG worst %.2f %% of a dab's depth; step at the change %.3f %%, elsewhere %.3f %% (95 of 100): %s\n", most, atChange, usual,
                     atChange > 0.1 && atChange > 2.0 * usual ? "IT JUMPS" : "no jump");
    return 0;
}

int main(int argc, char** argv) {
    if (argc == 4 && std::string(argv[1]) == "--along") return along(argv[2], argv[3]);
    auto b = std::make_unique<Bench>();
    Options& o = b->opt;
    auto list = [](const std::string& s) {
        std::vector<std::string> out;
        std::stringstream in(s);
        for (std::string x; std::getline(in, x, ',');) out.push_back(x);
        return out;
    };
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--file") o.file = next();
        else if (a == "--tris") o.tris = size_t(std::max(1000.0, std::atof(next().c_str())));
        else if (a == "--brush") o.brushes = list(next());
        else if (a == "--px") {
            o.px.clear();
            for (const std::string& x : list(next())) o.px.push_back(std::max(1.0f, float(std::atof(x.c_str()))));
        } else if (a == "--dabs") o.dabs = std::max(1, std::atoi(next().c_str()));
        else if (a == "--runs") o.runs = std::max(1, std::atoi(next().c_str()));
        else if (a == "--batch") o.batch = std::max(1, std::atoi(next().c_str()));
        else if (a == "--mode") o.mode = next();
        else if (a == "--label") o.label = next();
        else if (a == "--save") o.saveDir = next();
        else if (a == "--ref") o.refDir = next();
        else if (a == "--poke") o.poke = true;
        else if (a == "--log") o.log = true;
        else if (a == "--selfcheck") o.selfcheck = true;
        else return std::fprintf(stderr, "heavy bench: what is %s?\n", a.c_str()), 2;
    }
    if (o.mode != "plain" && o.mode != "draft" && o.mode != "adaptive") return std::fprintf(stderr, "heavy bench: --mode plain, draft or adaptive\n"), 2;
    for (const std::string& x : o.brushes)
        if (x != "standard" && x != "clay" && x != "move" && x != "smooth") return std::fprintf(stderr, "heavy bench: no brush %s here\n", x.c_str()), 2;
    return o.selfcheck ? selfcheck() : b->all();
}
