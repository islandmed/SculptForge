// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// sf_boolean_bench: the scene Boolean (core/PartBoolean.h) on a sculpted base with many cutters, timed the way the app runs it.
//   sf_boolean_bench [--base TRIS] [--cutters N] [--scene sculpt|kitbash|tube] [--runs R]
// --base: triangles of the base (a bumpy quad sphere, like a rough sculpt); --cutters: cube, sphere and slot cutters in turn,
// half sunk into the surface along a spiral (every fifth one adds, the rest subtract); --scene kitbash: a low box with
// added cylinders and plates and cut slots and holes (hard surface; --base and --cutters size it); --scene tube: --cutters Tube
// Parts (core/Tube.h) drawn along the base, each a Subtract (Cut with tube); there the move row re-sweeps the tube with one point
// moved (as dragging a point does, at the preview's triangle budget) before the preview run.
// Rows (median of --runs): gather (copying the Parts' shapes into operands, as the preview does every change), preview (the
// preview's first run: shapes only, no touching clean-up), move (the preview after one cutter moves), stroke (the preview
// after a stroke-sized patch of the base moves; these two know the base is closed, as the app does after its first run), make (Make Boolean Mesh: full options), then the result: triangles, voxel or
// exact, watertight, slivers (triangles under 1 degree), and the process's peak RSS (run one size per process).
#include "core/MeshBoolean.h"
#include "core/PartBoolean.h"
#include "core/Primitives.h"
#include "core/Tube.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#if defined(__unix__) || defined(__APPLE__)
#include <sys/resource.h>
#endif

using namespace sf;

namespace {

using Clock = std::chrono::steady_clock;
double msSince(Clock::time_point a) { return std::chrono::duration<double, std::milli>(Clock::now() - a).count(); }

double peakRssMb() {
#if defined(__unix__) || defined(__APPLE__)
    rusage ru{};
    if (getrusage(RUSAGE_SELF, &ru) == 0) {
#if defined(__APPLE__)
        return double(ru.ru_maxrss) / (1024.0 * 1024.0);
#else
        return double(ru.ru_maxrss) / 1024.0;
#endif
    }
#endif
    return 0.0;
}

Mesh bumpySphere(size_t tris) {
    const int r = std::max(2, int(std::lround(std::sqrt(double(tris) / 12.0))));
    Mesh m = makeQuadSphere(r, 2.0f);
    for (glm::vec3& p : m.positions) {
        const glm::vec3 n = glm::normalize(p);
        const float d = 0.06f * std::sin(7.0f * n.x) * std::sin(5.0f * n.y) + 0.02f * std::sin(23.0f * n.z + 3.0f * n.x) +
                        0.008f * std::sin(61.0f * n.y) * std::sin(47.0f * n.x);
        p = n * (1.0f + d);
    }
    return m;
}

// Rotation that takes +Y to `n`, turned by `spin` about it.
glm::mat3 frame(const glm::vec3& n, float spin) {
    const glm::vec3 a = std::abs(n.y) < 0.9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0);
    glm::vec3 x = glm::normalize(glm::cross(a, n));
    glm::vec3 z = glm::cross(x, n);
    const float c = std::cos(spin), s = std::sin(spin);
    const glm::vec3 x2 = c * x + s * z, z2 = -s * x + c * z;
    return glm::mat3(x2, n, z2);
}

Mesh placed(Mesh m, const glm::mat3& r, const glm::vec3& scale, const glm::vec3& at) {
    for (glm::vec3& p : m.positions) p = at + r * (p * scale);
    return m;
}

BooleanOperand operand(Mesh m, PartBoolean mode, uint32_t id) {
    BooleanOperand o;
    o.mesh.positions = std::move(m.positions);
    o.mesh.triangles = std::move(m.triangles);
    o.mode = mode;
    o.partId = id;
    o.name = "Part " + std::to_string(id);
    return o;
}

std::vector<BooleanOperand> sculptScene(size_t baseTris, int cutters) {
    std::vector<BooleanOperand> ops;
    ops.push_back(operand(bumpySphere(baseTris), PartBoolean::Add, 1));
    const Mesh cube = makeCube(2, 1.0f), ball = makeIcosphere(3, 0.5f), slot = makeCapsule(24, 1.0f);
    const float golden = 2.39996323f;
    for (int k = 0; k < cutters; ++k) {
        const float y = 1.0f - 2.0f * (float(k) + 0.5f) / float(cutters), rr = std::sqrt(1.0f - y * y);
        const glm::vec3 n(rr * std::cos(golden * float(k)), y, rr * std::sin(golden * float(k)));
        const float size = std::min(0.35f, 1.6f / std::sqrt(float(cutters)));
        const glm::mat3 f = frame(n, 0.7f * float(k));
        Mesh c;
        switch (k % 3) {
        case 0: c = placed(cube, f, glm::vec3(size), n * 1.0f); break;
        case 1: c = placed(ball, f, glm::vec3(size), n * 1.0f); break;
        default: c = placed(slot, f, glm::vec3(0.35f * size, 0.3f * size, 1.3f * size), n * 1.0f); break;
        }
        ops.push_back(operand(std::move(c), k % 5 == 4 ? PartBoolean::Add : PartBoolean::Subtract, uint32_t(k + 2)));
    }
    return ops;
}

std::vector<TubeShape> gTubes; // (--scene tube: the shape of each cutter, operand k + 1)

// Tube cutters: each a smooth curve of six points over the sphere (a stroke's worth) along a parallel of latitude (they don't
// cross each other), its axis on the surface so the groove is as deep as the radius.
bool gFold = false; // --fold: the first tube is thick, square and folded over itself (the retry path of booleanOperands' tubes)

std::vector<BooleanOperand> tubeScene(size_t baseTris, int tubes) {
    std::vector<BooleanOperand> ops;
    ops.push_back(operand(bumpySphere(baseTris), PartBoolean::Add, 1));
    for (int k = 0; k < tubes; ++k) {
        const float theta = 0.4f + 2.3f * (float(k) + 0.5f) / float(tubes); // the polar angle of this parallel
        TubeShape s;
        for (int i = 0; i < 6; ++i) {
            const float phi = 0.3f + 2.2f * float(i) / 5.0f + 0.7f * float(k);
            const glm::vec3 n(std::sin(theta) * std::cos(phi), std::cos(theta), std::sin(theta) * std::sin(phi));
            s.points.push_back({n * 1.0f, 0.04f});
        }
        if (gFold && k == 0) {
            s.points = {{{-0.3f, 0.98f, 0.1f}, 0.14f}, {{-0.1f, 1.0f, 0.0f}, 0.14f}, {{0.0f, 1.0f, 0.05f}, 0.14f}, {{0.1f, 1.0f, 0.0f}, 0.14f}, {{0.3f, 0.98f, 0.1f}, 0.14f}};
            s.profile = TubeShape::Profile::Square;
        }
        gTubes.push_back(s);
        Mesh m = tubeMesh(s, kTubePreviewTriangles);
        ops.push_back(operand(std::move(m), PartBoolean::Subtract, uint32_t(k + 2)));
        ops.back().tubeFeature = gFold && k == 0 ? 0.14f : 0.04f;
    }
    return ops;
}

std::vector<BooleanOperand> kitbashScene(size_t baseTris, int pieces) {
    std::vector<BooleanOperand> ops;
    const int res = std::max(2, int(std::lround(std::sqrt(double(baseTris) / 12.0))));
    ops.push_back(operand(placed(makeCube(res, 1.0f), glm::mat3(1.0f), glm::vec3(2.0f, 0.8f, 1.2f), {}), PartBoolean::Add, 1));
    const Mesh cyl = makeCylinder(32, 1.0f), box = makeCube(1, 1.0f), slot = makeCapsule(16, 1.0f);
    for (int k = 0; k < pieces; ++k) {
        const float u = (float(k % 6) + 0.5f) / 6.0f, v = (float((k / 6) % 4) + 0.5f) / 4.0f;
        const glm::vec3 top(-1.0f + 2.0f * u, 0.4f, -0.6f + 1.2f * v);
        Mesh m;
        PartBoolean mode = PartBoolean::Subtract;
        switch (k % 4) {
        case 0: m = placed(cyl, glm::mat3(1.0f), glm::vec3(0.12f, 0.3f, 0.12f), top); break; // a hole
        case 1: m = placed(box, glm::mat3(1.0f), glm::vec3(0.25f, 0.1f, 0.18f), top + glm::vec3(0, 0.04f, 0));
                mode = PartBoolean::Add; break; // a raised plate
        case 2: m = placed(slot, frame({0, 0, 1}, 0.0f), glm::vec3(0.05f, 0.25f, 0.05f), top); break; // a slot
        default: m = placed(cyl, frame({1, 0, 0}, 0.0f), glm::vec3(0.08f, 0.6f, 0.08f), top + glm::vec3(0, -0.05f, 0));
                mode = PartBoolean::Add; break; // a pipe
        }
        ops.push_back(operand(std::move(m), mode, uint32_t(k + 2)));
    }
    return ops;
}

std::vector<BooleanOperand> lightCopy(const std::vector<BooleanOperand>& src) {
    std::vector<BooleanOperand> out(src.size());
    for (size_t i = 0; i < src.size(); ++i) {
        out[i].mesh.positions = src[i].mesh.positions;
        out[i].mesh.triangles = src[i].mesh.triangles;
        out[i].mode = src[i].mode;
        out[i].partId = src[i].partId;
        out[i].name = src[i].name;
    }
    return out;
}

struct Quality {
    bool watertight = true;
    size_t slivers = 0;
};

Quality quality(const Mesh& m) {
    Quality q;
    std::map<std::pair<uint32_t, uint32_t>, int> edges;
    for (const glm::uvec3& t : m.triangles) {
        const uint32_t v[3] = {t.x, t.y, t.z};
        for (int e = 0; e < 3; ++e) ++edges[{std::min(v[e], v[(e + 1) % 3]), std::max(v[e], v[(e + 1) % 3])}];
        const glm::dvec3 p0(m.positions[t.x]), p1(m.positions[t.y]), p2(m.positions[t.z]);
        double minAngle = 1e9;
        const glm::dvec3 P[3] = {p0, p1, p2};
        for (int c = 0; c < 3; ++c) {
            const glm::dvec3 a = P[(c + 1) % 3] - P[c], b = P[(c + 2) % 3] - P[c];
            const double la = glm::length(a), lb = glm::length(b);
            const double ang = la > 0 && lb > 0 ? std::acos(std::clamp(glm::dot(a, b) / (la * lb), -1.0, 1.0)) : 0.0;
            minAngle = std::min(minAngle, ang);
        }
        if (minAngle < 3.14159265358979 / 180.0) ++q.slivers;
    }
    for (const auto& [e, n] : edges)
        if (n != 2) {
            q.watertight = false;
            break;
        }
    return q;
}

double median(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    return v.empty() ? 0.0 : v[v.size() / 2];
}

} // namespace

int main(int argc, char** argv) {
    size_t baseTris = 1000000;
    int cutters = 10, runs = 3;
    std::string scene = "sculpt";
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--base") baseTris = size_t(std::atof(next()));
        else if (a == "--cutters") cutters = std::max(1, std::atoi(next()));
        else if (a == "--scene") scene = next();
        else if (a == "--runs") runs = std::max(1, std::atoi(next()));
        else if (a == "--fold") gFold = true;
        else {
            std::fprintf(stderr, "usage: sf_boolean_bench [--base TRIS] [--cutters N] [--scene sculpt|kitbash|tube] [--runs R] [--fold]\n");
            return 2;
        }
    }
    const std::vector<BooleanOperand> ops = scene == "kitbash" ? kitbashScene(baseTris, cutters)
                                          : scene == "tube"  ? tubeScene(baseTris, cutters)
                                                              : sculptScene(baseTris, cutters);
    size_t cutterTris = 0;
    for (size_t i = 1; i < ops.size(); ++i) cutterTris += ops[i].mesh.triangleCount();

    BooleanSceneOptions preview;
    preview.weld = true;
    preview.cleanTouching = false;
    preview.voxelResolution = 128;
    const BooleanSceneOptions make;
    BooleanSceneOptions again = preview; // (the app's next runs: it knows the base is closed from the first)
    again.baseClosed = true;

    std::vector<double> gather, prev, move, stroke, full;
    Mesh result;
    BooleanInfo info;
    std::string error;
    bool ok = true;
    for (int r = 0; r < runs; ++r) {
        auto t = Clock::now();
        std::vector<BooleanOperand> c = lightCopy(ops);
        gather.push_back(msSince(t));
        Mesh out;
        t = Clock::now();
        ok &= combineOperands(std::move(c), preview, out, error);
        prev.push_back(msSince(t) + gather.back());
        // One cutter moves a little.
        c = lightCopy(ops);
        t = Clock::now();
        if (scene == "tube") { // (a dragged point: the tube is swept again at the preview's budget, then the preview runs)
            const size_t k = size_t(r) % gTubes.size();
            TubeShape s = gTubes[k];
            s.points[2].position += glm::vec3(0.0f, 0.0f, 0.02f * float(r + 1));
            Mesh m = tubeMesh(s, kTubePreviewTriangles);
            c[k + 1].mesh.positions = std::move(m.positions);
            c[k + 1].mesh.triangles = std::move(m.triangles);
        } else {
            for (glm::vec3& p : c[1 + size_t(r) % (ops.size() - 1)].mesh.positions) p += glm::vec3(0.01f * float(r + 1), 0, 0);
        }
        ok &= combineOperands(std::move(c), again, out, error);
        move.push_back(msSince(t) + gather.back());
        // A stroke: the base's vertices within 0.1 of one of its vertices pushed out a little (from the centre).
        c = lightCopy(ops);
        const glm::vec3 at = c[0].mesh.positions[(c[0].mesh.positions.size() / 3 + size_t(r) * 101) % c[0].mesh.positions.size()];
        for (glm::vec3& p : c[0].mesh.positions) {
            const float d = glm::length(p - at);
            if (d < 0.1f && glm::length(p) > 0.0f) p += glm::normalize(p) * (0.01f * (1.0f - d / 0.1f));
        }
        t = Clock::now();
        ok &= combineOperands(std::move(c), again, out, error);
        stroke.push_back(msSince(t) + gather.back());
        // Make Boolean Mesh.
        std::vector<BooleanOperand> f = lightCopy(ops);
        t = Clock::now();
        Mesh made;
        ok &= combineOperands(std::move(f), make, made, error, &info);
        full.push_back(msSince(t));
        if (r == 0) result = std::move(made);
    }
    const Quality q = quality(result);
    std::printf("scene,base_tris,cutters,cutter_tris,gather_ms,preview_ms,move_ms,stroke_ms,make_ms,out_tris,path,watertight,"
                "slivers,peak_rss_mb,ok\n");
    std::printf("%s,%zu,%d,%zu,%.1f,%.1f,%.1f,%.1f,%.1f,%zu,%s,%d,%zu,%.0f,%d%s%s\n", scene.c_str(), ops[0].mesh.triangleCount(),
                cutters, cutterTris, median(gather), median(prev), median(move), median(stroke), median(full),
                result.triangleCount(), info.voxel ? "voxel" : "exact", q.watertight ? 1 : 0, q.slivers, peakRssMb(), ok ? 1 : 0,
                ok ? "" : ",", ok ? "" : error.c_str());
    return ok ? 0 : 1;
}
