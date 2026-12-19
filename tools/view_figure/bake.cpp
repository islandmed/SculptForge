// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Bakes the View Figure meshes into src/core/ViewFigureData.cpp (never edit that file by hand: change this and run it).
//   build:  c++ -std=c++20 -O2 -DGLM_FORCE_XYZW_ONLY -Isrc -I<glm> tools/view_figure/bake.cpp libsculptforge_core.a ... -o bake
//   run:    ./bake src/core/ViewFigureData.cpp   (from the repository root)
// Sources, all ours to ship: the Human Head starter mesh (CC0, MakeHuman base mesh; see docs/starter-meshes.md) rounded by a
// voxel remesh so its eyes and lips are gone, then its big forms pushed further (the mid-size detail minus a very smooth
// copy of itself, added back); a skull cut to a few hundred flat planes; and an anvil built from boxes. A better head
// is a data swap: replace the head() item below and run this again.
#include "core/CloseHoles.h"
#include "core/Decimate.h"
#include "core/Document.h"
#include "core/Primitives.h"
#include "core/StarterMeshes.h"
#include "core/ViewFigure.h"
#include "core/ViewFigureData.h"
#include "core/Voxel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace sf;

namespace {

// The skull as a displacement of the unit sphere (as the benchmark head's headPoint): broad forms only, they have to
// read in a corner a hundred pixels wide. y up, +z the face.
glm::vec3 skullPoint(glm::vec3 d) {
    auto g = [](float a, float b) { return std::exp(-(a * a + b * b)); }; // a 2D Gaussian
    const float ax = std::abs(d.x);
    const float front = std::max(0.0f, d.z);
    const float back = std::max(0.0f, -d.z);
    float r = 1.0f;
    r += 0.09f * front * g(d.x / 0.50f, (d.y - 0.28f) / 0.07f);                  // brow ridge
    r -= 0.44f * front * g((ax - 0.34f) / 0.16f, (d.y - 0.06f) / 0.15f);         // eye sockets
    r -= 0.34f * front * g(d.x / 0.11f, (d.y + 0.26f) / 0.15f);                  // nasal opening
    r += 0.13f * front * g((ax - 0.60f) / 0.13f, (d.y + 0.10f) / 0.10f);         // cheekbones
    r += 0.07f * front * g(d.x / 0.34f, (d.y + 0.50f) / 0.06f);                  // upper teeth
    r += 0.07f * front * g(d.x / 0.30f, (d.y + 0.70f) / 0.06f);                  // lower teeth
    r -= 0.05f * front * g(d.x / 0.40f, (d.y + 0.60f) / 0.015f);                 // the bite line
    r -= 0.09f * g((ax - 0.88f) / 0.13f, (d.y - 0.08f) / 0.20f) * (1.0f - front); // temples
    r += 0.10f * g((ax - 0.74f) / 0.12f, (d.y + 0.62f) / 0.12f) * (1.0f - back);  // the jaw's corners
    glm::vec3 p = d * r;
    // The cranium is round; the face narrows and sits back under it, the jaw ends in a flat base.
    const float jaw = std::clamp((-d.y - 0.15f) / 0.80f, 0.0f, 1.0f);
    p.x *= 0.80f * (1.0f - 0.30f * jaw * jaw);
    p.z *= 0.94f;
    p.z -= 0.10f * jaw * back;
    p.y = std::max(p.y, -0.92f);
    return p;
}

// A hand-modelled OBJ (v and f lines only; polygons are fanned), flat-shaded: every triangle keeps its own normal.
Mesh objFile(const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); exit(1); }
    Mesh m;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        if (line[0] == 'v' && line[1] == ' ') {
            glm::vec3 p;
            if (sscanf(line + 2, "%f %f %f", &p.x, &p.y, &p.z) == 3) m.positions.push_back(p);
        } else if (line[0] == 'f' && line[1] == ' ') {
            std::vector<uint32_t> idx;
            for (char* tok = strtok(line + 2, " \t\r\n"); tok; tok = strtok(nullptr, " \t\r\n")) {
                // "7", "7/1" and "7/1/2" are the same vertex (the leading number); a negative number counts from the end
                const long v = strtol(tok, nullptr, 10);
                const long n = long(m.positions.size());
                const long i = v > 0 ? v - 1 : (v < 0 ? n + v : -1);
                if (i < 0 || i >= n) {
                    fprintf(stderr, "%s: face index %ld is outside the %ld vertices read so far\n", path, v, n);
                    exit(1);
                }
                idx.push_back(uint32_t(i));
            }
            if (idx.size() < 3) {
                fprintf(stderr, "%s: a face with fewer than three vertices\n", path);
                exit(1);
            }
            for (size_t i = 2; i < idx.size(); ++i) m.triangles.push_back(glm::uvec3(idx[0], idx[i - 1], idx[i]));
        }
    }
    fclose(f);
    return m;
}

void fitTo(Mesh& m, float fill) {
    AABB box;
    for (auto& p : m.positions) box.expand(p);
    const glm::vec3 c = (box.min + box.max) * 0.5f;
    float reach = 0;
    for (auto& p : m.positions) reach = std::max(reach, glm::length(p - c));
    const float k = kViewFigureRadius * fill / reach;
    for (auto& p : m.positions) p = (p - c) * k;
}

Mesh starter(const char* id) {
    Document doc;
    std::string err;
    const StarterMesh* s = findStarterMesh(id);
    if (!s || !loadStarterMesh(*s, doc, 2, err)) {
        fprintf(stderr, "starter %s: %s\n", id, err.c_str());
        exit(1);
    }
    Mesh out;
    for (size_t i = 0; i < doc.parts.size(); ++i) {
        const Mesh& pm = doc.partMesh(int(i));
        const uint32_t off = uint32_t(out.positions.size());
        out.positions.insert(out.positions.end(), pm.positions.begin(), pm.positions.end());
        for (auto t : pm.triangles) out.triangles.push_back(glm::uvec3(t.x + off, t.y + off, t.z + off));
    }
    return out;
}

// Taubin smoothing: rounds the small forms and keeps the big ones.
void smooth(Mesh& m, int iters) {
    m.rebuildTopology();
    for (int it = 0; it < iters * 2; ++it) {
        const float lam = (it % 2 == 0) ? 0.5f : -0.53f;
        std::vector<glm::vec3> np = m.positions;
        for (size_t v = 0; v < m.positions.size(); ++v) {
            auto nb = m.neighbors(uint32_t(v));
            if (nb.empty()) continue;
            glm::vec3 avg(0);
            for (uint32_t n : nb) avg += m.positions[n];
            avg /= float(nb.size());
            np[v] = m.positions[v] + lam * (avg - m.positions[v]);
        }
        m.positions = np;
    }
}

Mesh decimated(const Mesh& src, size_t tris) {
    Mesh plain;
    plain.positions = src.positions;
    plain.triangles = src.triangles;
    plain.rebuildTopology();
    return plain.triangles.size() > tris ? decimate(plain, tris) : plain;
}

Mesh voxel(const Mesh& m, int res) {
    std::string e;
    setVoxelCreaseSnap(false);
    Mesh v = voxelRemesh(m, res, &e);
    if (v.triangles.empty()) {
        fprintf(stderr, "voxel: %s\n", e.c_str());
        exit(1);
    }
    return v;
}

// The part of `h` above `fraction` of its height (the neck cut off at 10% for a head).
Mesh cropBelow(const Mesh& h, float fraction) {
    AABB b;
    for (auto& p : h.positions) b.expand(p);
    const float cut = b.min.y + fraction * (b.max.y - b.min.y);
    Mesh k;
    std::vector<int> map(h.positions.size(), -1);
    for (auto t : h.triangles) {
        if (h.positions[t.x].y < cut && h.positions[t.y].y < cut && h.positions[t.z].y < cut) continue;
        glm::uvec3 q;
        for (int i = 0; i < 3; ++i) {
            int& mp = map[t[i]];
            if (mp < 0) { mp = int(k.positions.size()); k.positions.push_back(h.positions[t[i]]); }
            q[i] = uint32_t(mp);
        }
        k.triangles.push_back(q);
    }
    return k;
}

Mesh head(const char* id, int res, float gain, size_t tris = 2600, int finalSmooth = 2) {
    Mesh h = starter(id);
    std::string err;
    CloseHolesStats st;
    CloseHolesOptions o;
    o.maxEdges = 400;
    o.refine = false;
    closeHoles(h, o, st, err);
    h = voxel(cropBelow(h, 0.10f), res);
    Mesh mid = h, wide = h;
    smooth(mid, 8);
    smooth(wide, 36);
    for (size_t i = 0; i < h.positions.size(); ++i) h.positions[i] = mid.positions[i] + gain * (mid.positions[i] - wide.positions[i]);
    h = decimated(h, tris);
    if (finalSmooth) smooth(h, finalSmooth);
    fitTo(h, 0.96f);
    return h;
}

// Every triangle keeps its own normal: the flat planes of a low-poly figure.
Mesh unweld(const Mesh& b) {
    Mesh flat;
    for (auto t : b.triangles) {
        glm::uvec3 q;
        for (int i = 0; i < 3; ++i) { q[i] = uint32_t(flat.positions.size()); flat.positions.push_back(b.positions[t[i]]); }
        flat.triangles.push_back(q);
    }
    return flat;
}

// The skull, planar: the formula skull (a displaced sphere) cut to a couple of hundred triangles, flat-shaded.
Mesh planarSkull() {
    Mesh m = makeCube(18, 2.0f);
    for (glm::vec3& p : m.positions) p = skullPoint(glm::normalize(p));
    m.rebuildTopology();
    smooth(m, 2);
    m = decimated(m, 320);
    fitTo(m, 0.96f);
    return unweld(m);
}

Mesh box(glm::vec3 centre, glm::vec3 half) {
    Mesh m = makeCube(8, 2.0f);
    for (auto& p : m.positions) p = centre + p * half;
    return m;
}

void add(Mesh& dst, const Mesh& src) {
    const uint32_t off = uint32_t(dst.positions.size());
    dst.positions.insert(dst.positions.end(), src.positions.begin(), src.positions.end());
    for (auto t : src.triangles) dst.triangles.push_back(glm::uvec3(t.x + off, t.y + off, t.z + off));
}

// Horn = front: the horn is built along +x, then the whole is turned about y so the horn points at the viewer and a little
// to the right, and tipped 14 degrees toward the viewer's eye.
Mesh anvil() {
    Mesh m;
    add(m, box({0.0f, -0.78f, 0.0f}, {0.78f, 0.16f, 0.52f}));   // foot
    add(m, box({0.0f, -0.36f, 0.0f}, {0.36f, 0.36f, 0.30f}));   // waist
    add(m, box({0.05f, 0.14f, 0.0f}, {0.92f, 0.28f, 0.54f}));   // body, its flat face on top
    add(m, box({-0.98f, 0.20f, 0.0f}, {0.22f, 0.20f, 0.40f}));  // heel
    Mesh horn = makeCube(10, 2.0f);
    for (auto& p : horn.positions) {
        const float t = (p.x + 1.0f) * 0.5f, hh = 0.28f - 0.22f * std::pow(t, 0.8f), hz = 0.52f - 0.46f * std::pow(t, 0.9f);
        p = glm::vec3(0.72f + 0.95f * t, 0.16f - 0.30f * t * t + p.y * hh, p.z * hz);
    }
    add(m, horn);
    m.rebuildTopology();
    Mesh v = voxel(m, 72);
    smooth(v, 9);
    v = decimated(v, 3600);
    smooth(v, 2);
    const float yaw = glm::radians(-35.0f), c = std::cos(yaw), s = std::sin(yaw);
    for (auto& p : v.positions) p = glm::vec3(p.x * c + p.z * s, p.y, -p.x * s + p.z * c);
    const float pit = glm::radians(14.0f), c2 = std::cos(pit), s2 = std::sin(pit);
    for (auto& p : v.positions) p = glm::vec3(p.x, p.y * c2 - p.z * s2, p.y * s2 + p.z * c2);
    fitTo(v, 1.08f);
    return v;
}

void write(FILE* f, const char* name, Mesh m) {
    m.rebuildTopology();
    fprintf(f, "static const int16_t %sPos[] = {", name);
    for (size_t i = 0; i < m.positions.size(); ++i) {
        if (i % 6 == 0) fprintf(f, "\n");
        for (int a = 0; a < 3; ++a) {
            const long q = std::lround(double(m.positions[i][a]) * viewfig::kBakedScale);
            fprintf(f, "%ld,", std::clamp(q, -32767L, 32767L));
        }
    }
    fprintf(f, "\n};\nstatic const uint16_t %sIdx[] = {", name);
    for (size_t i = 0; i < m.triangles.size(); ++i) {
        if (i % 8 == 0) fprintf(f, "\n");
        fprintf(f, "%u,%u,%u,", m.triangles[i].x, m.triangles[i].y, m.triangles[i].z);
    }
    fprintf(f, "\n};\n");
    fprintf(stderr, "%s: %zu vertices, %zu triangles\n", name, m.positions.size(), m.triangles.size());
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    struct Item { const char* name; const char* symbol; Mesh m; };
    std::vector<Item> items;
    items.push_back({"head", "kHead", head("human-head", 64, 1.3f)});
    items.push_back({"anvil", "kAnvil", anvil()});
    items.push_back({"skull", "kSkull", planarSkull()});
    // The hand-modelled planar head (planar_head.obj, made by planar_head.py; argv[2] overrides the path), flat-shaded.
    {
        Mesh p = objFile(argc > 2 ? argv[2] : "tools/view_figure/planar_head.obj");
        fitTo(p, 0.96f);
        items.push_back({"planar", "kPlanar", unweld(p)});
    }
    // A hand-modelled skull to try in place of the formula one (argv[3]; the sheet only).
    if (argc > 3) {
        Mesh sk = objFile(argv[3]);
        fitTo(sk, 0.96f);
        for (auto& it : items) if (std::string(it.name) == "skull") it.m = unweld(sk);
    }
    FILE* f = fopen(argv[1], "w");
    if (!f) return 1;
    fprintf(f, "// SculptForge - open source digital sculpting\n// SPDX-License-Identifier: GPL-3.0-or-later\n//\n"
               "// GENERATED by tools/view_figure/bake.cpp: the View Figure's baked meshes. Change the tool and run it; never edit by hand.\n"
               "#include \"core/ViewFigureData.h\"\n\nnamespace sf::viewfig {\nnamespace {\n");
    for (auto& it : items) write(f, it.name, it.m);
    fprintf(f, "} // namespace\n\n");
    for (auto& it : items)
        fprintf(f, "const Baked %s = {%sPos, %zu, %sIdx, %zu};\n", it.symbol, it.name, it.m.positions.size(), it.name, it.m.triangles.size());
    fprintf(f, "\n} // namespace sf::viewfig\n");
    fclose(f);
    return 0;
}
