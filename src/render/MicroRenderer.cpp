// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "render/MicroRenderer.h"
#include "core/AtomicRef.h"

#include "core/FocusDetail.h"
#include "render/MicroFocus.h"
#include "render/MicroTilePages.h"

#include "core/ThreadPool.h"
#include "core/TierConfig.h"

#include <glm/gtc/type_ptr.hpp>

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <chrono>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstring>

namespace sf {

namespace {

constexpr GLenum kUnitTris = 0x84C8, kUnitBase = 0x84C9, kUnitDisp = 0x84CA, kUnitLevels = 0x84CB, kUnitShade = 0x84CC;
constexpr uint32_t kChunkTexels = 1u << 26; // (gl::bufferChunkTexels: lower under a test's limit)
constexpr uint32_t kNoNeighbor = 0xFFFFFFFFu;
constexpr GLenum kUnitGhost = 0x84D0, kUnitCorner = 0x84D1; // GL_TEXTURE16, 17 (0-15 are taken; every GL 3.3 and ES 3 has 32 in all)
constexpr uint32_t kHiddenTri = 8u;  // in the per-slot wireframe-edge word (bits 0-2 the edges): the base triangle is hidden

// Evaluates the micro surface exactly as MicroTriangle::evalWeights (corners in ascending vertex order), so
// both triangles of a shared edge compute bit-identical points there.
const char* kMicroVS = R"(
layout(location = 0) in uvec2 aIJ; // the patch's grid point at uLevel
uniform mat4 uView;
uniform mat4 uProj;
// The per-slot tables (render/TexelStore.h) are buffer textures, or with WIDE (a base mesh past the GPU's buffer-texture limit) 2D
// textures of 4096-texel rows: fetchU / fetchF read either.
#ifdef WIDE
#define SAMPLER_U usampler2D
#define SAMPLER_F sampler2D
uvec4 fetchU(usampler2D s, int i) { return texelFetch(s, ivec2(i & 4095, i >> 12), 0); }
vec4 fetchF(sampler2D s, int i) { return texelFetch(s, ivec2(i & 4095, i >> 12), 0); }
#else
#define SAMPLER_U usamplerBuffer
#define SAMPLER_F samplerBuffer
uvec4 fetchU(usamplerBuffer s, int i) { return texelFetch(s, i); }
vec4 fetchF(samplerBuffer s, int i) { return texelFetch(s, i); }
#endif
uniform SAMPLER_U uTris;   // per slot: (corner vertices, wireframe edges + 8 if hidden), (slot across each edge << 2 | its edge, face group)
uniform SAMPLER_F uBase;   // per base vertex: position, normal
uniform isamplerBuffer uDisp;   // this chunk's displacement grids
uniform SAMPLER_U uLevels; // per cluster: the level it draws
uniform samplerBuffer uShade;   // this chunk's shading grids (the fragment stage's; here for the micro-level Phong pull)
uniform int uClusterShift;
uniform int uSlotBase, uChunkSlot, uLevel, uStored, uN, uSamples; // uStored: the stored level (uLevel may be above it)
#ifdef FOCUS
// Focus Detail (render/MicroFocus.h; its own program, so levels in memory run the plain shader): uDisp holds per
// slot a record (the coarse grid, uCN segments, then the inner points of the three edges at full resolution, uRecord
// values in all); the tiles with a page (uPages: page + 1, bit 31 its shading is in, 0 = none) hold their full grid in uPool.
uniform int uCN, uCSamples, uRecord, uCShift;
uniform SAMPLER_U uPages;
uniform isamplerBuffer uPool;
uniform samplerBuffer uPoolShade; // the pages' full shading grids (gShadePage >= 0: this tile's is in)
flat out int vStale; // 1: that shading waits to be made again (bit 30; only in clusters drawn live)
flat out int vPage; // the page whose full shading to use (-1: the coarse shading)
#endif
// > 0: a plain (not instanced) draw with this many corners per base triangle, each corner's grid point packed
// i | j << 16 in uCorners (small patches: instancing a few triangles at a time costs more than it saves)
uniform int uUnrolled;
uniform int uCorners[48];
uniform float uStep;
#ifdef TILES
// Adaptive Detail tiles (render/MicroTilePages.h): per slot a delta page (uTilePages: page + 1, 0 = none) of
// uTileSamples values at level uTilePageLevel (-1 = no pages), whole units of uStep along the base's Phong normal.
uniform SAMPLER_U uTilePages;
uniform isamplerBuffer uTilePool;
uniform samplerBuffer uTileSlope; // per page point: the delta's slopes along i and j (step units per page cell)
uniform int uTilePageLevel, uTileSamples;
flat out int vTilePage;          // the slot's delta page (-1: none): the fragment stage reads its slopes
flat out vec3 vTileGi, vTileGj;   // slopes (i, j) -> the surface gradient on the base triangle's plane (mesh space)
int gTilePage = -1;
#endif
flat out int vSlot;
flat out int vEdges; // the base triangle's edges the wireframe draws (bit e: edge e; quad diagonals left out)
flat out int vGroup; // the base triangle's face group (Show Face Groups)
out vec2 vIJ;
#ifdef FLAT
out vec3 vViewPos;
#endif
vec3 P[3];
vec3 Nn[3];
int ord[3];
int localSlot;
int sampleIndex(int i, int j) { return j * (uN + 1) - (j * (j - 1)) / 2 + i; }
#ifdef FOCUS
int gPage;
int gShadePage;
int coarsePoint(int i, int j) { return texelFetch(uDisp, localSlot * uRecord + j * (uCN + 1) - (j * (j - 1)) / 2 + i).r; }
// A record's grid point, as FocusDetail upsamples (core/FocusDetail.cpp, upsample: the same integer sums).
int coarseAt(int I, int J) {
    int e = -1, k = 0;
    if (J == 0) { e = 0; k = I; }
    else if (I + J == uN) { e = 1; k = J; }
    else if (I == 0) { e = 2; k = uN - J; }
    if (e >= 0 && k > 0 && k < uN) return texelFetch(uDisp, localSlot * uRecord + uCSamples + e * (uN - 1) + k - 1).r;
    int s = 1 << uCShift, ci = I >> uCShift, cj = J >> uCShift, fi = I & (s - 1), fj = J & (s - 1);
    int sum;
    if (fi + fj <= s) {
        sum = (s - fi - fj) * coarsePoint(ci, cj);
        if (fi > 0) sum += fi * coarsePoint(ci + 1, cj);
        if (fj > 0) sum += fj * coarsePoint(ci, cj + 1);
    } else {
        sum = (fi + fj - s) * coarsePoint(ci + 1, cj + 1) + (s - fi) * coarsePoint(ci, cj + 1) + (s - fj) * coarsePoint(ci + 1, cj);
    }
    int q = sum + s / 2;
    return q >= 0 ? q >> uCShift : -((-q + s - 1) >> uCShift);
}
int dispI(int I, int J) {
    if (gPage >= 0) return texelFetch(uPool, gPage * uSamples + sampleIndex(I, J)).r;
    return coarseAt(I, J);
}
#else
int dispI(int I, int J) { return texelFetch(uDisp, localSlot * uSamples + sampleIndex(I, J)).r; }
#endif
float dispAt(int I, int J) { return float(dispI(I, J)); }
// The shading normal stored at grid point (I, J) (MicroShader, encodeShade: octahedral in two bytes; the fragment
// stage's octNormal decodes it the same way). Focus Detail: only a tile with its page's shading in has one per
// stored point; a vec3(0) says "none" and the pull below is skipped.
vec3 octNormalV(vec2 v) {
    vec2 e = v * 2.0 - 1.0;
    vec3 n = vec3(e, 1.0 - abs(e.x) - abs(e.y));
    float t = max(-n.z, 0.0);
    n.x += n.x >= 0.0 ? -t : t;
    n.y += n.y >= 0.0 ? -t : t;
    return normalize(n);
}
vec3 shadeNormal(int I, int J) {
#ifdef FOCUS
    if (gShadePage < 0) return vec3(0.0);
    return octNormalV(texelFetch(uPoolShade, gShadePage * uSamples + sampleIndex(I, J)).xy);
#else
    return octNormalV(texelFetch(uShade, localSlot * uSamples + sampleIndex(I, J)).xy);
#endif
}
// The micro surface at barycentric weights wc (corner order c0, c1, c2) and height d: the Phong-tessellated base
// point plus d along the interpolated normal (the weights are read in ascending vertex-index order, so a point on a
// shared edge is the same operations in the same order on both sides: bit-identical).
vec3 microSurf(float wc[3], float d) {
    float w0 = wc[ord[0]], w1 = wc[ord[1]], w2 = wc[ord[2]];
    vec3 f = P[0] * w0;
    f += P[1] * w1;
    f += P[2] * w2;
    vec3 nn = Nn[0] * w0;
    nn += Nn[1] * w1;
    nn += Nn[2] * w2;
    vec3 pull = Nn[0] * (w0 * dot(f - P[0], Nn[0]));
    pull += Nn[1] * (w1 * dot(f - P[1], Nn[1]));
    pull += Nn[2] * (w2 * dot(f - P[2], Nn[2]));
    vec3 s = f - pull * 0.75;
    float len = length(nn);
    vec3 n = len > 1e-20 ? nn / len : vec3(0.0, 0.0, 1.0);
    return s + n * d;
}
vec3 microPos(int I, int J) { // stored grid point (I, J)
    float inv = 1.0 / float(uN);
    float wc[3] = float[3](float(uN - I - J) * inv, float(I) * inv, float(J) * inv);
    return microSurf(wc, dispAt(I, J) * uStep);
}
// A grid point (i, j) of the DRAWN level (m = 2^uLevel segments). At or below the stored level it is a stored point.
// Above it (close-ups: drawAbove) the point lies in a stored micro triangle: the linear mix of its three displaced
// corners, pulled towards the corners' tangent planes (the stored shading normals) the way the base is Phong-
// tessellated (shape factor 3/4), so the stored grid shows no facets however close the view gets. The three corner
// terms are summed in ONE order on both sides of a shared base edge (sorted by the corner's weights towards the base
// vertices in index order, which both triangles compute alike), so a shared edge gets identical bits whatever a
// compiler fuses. The CPU twin is microDrawPoint (core/Micro.h); tests compare them.
int cornerKey(int I, int J) {
    int cnt[3] = int[3](uN - I - J, I, J);
    return cnt[ord[0]] * (uN + 1) + cnt[ord[1]];
}
vec3 posBase(int i, int j) {
    if (uLevel <= uStored) {
        int sc = uN >> uLevel;
        return microPos(i * sc, j * sc);
    }
    int sh = uLevel - uStored, s = 1 << sh, msk = s - 1;
    int I = i >> sh, J = j >> sh, fi = i & msk, fj = j & msk;
    if (fi == 0 && fj == 0) return microPos(I, J);
    ivec2 c[3];
    int wi[3];
    if (fi + fj <= s) { c[0] = ivec2(I, J); c[1] = ivec2(I + 1, J); c[2] = ivec2(I, J + 1); wi[0] = s - fi - fj; wi[1] = fi; wi[2] = fj; }
    else { c[0] = ivec2(I + 1, J + 1); c[1] = ivec2(I, J + 1); c[2] = ivec2(I + 1, J); wi[0] = fi + fj - s; wi[1] = s - fi; wi[2] = s - fj; }
    int k[3] = int[3](cornerKey(c[0].x, c[0].y), cornerKey(c[1].x, c[1].y), cornerKey(c[2].x, c[2].y));
    if (k[0] < k[1]) { ivec2 tc = c[0]; c[0] = c[1]; c[1] = tc; int tw = wi[0]; wi[0] = wi[1]; wi[1] = tw; int tk = k[0]; k[0] = k[1]; k[1] = tk; }
    if (k[1] < k[2]) { ivec2 tc = c[1]; c[1] = c[2]; c[2] = tc; int tw = wi[1]; wi[1] = wi[2]; wi[2] = tw; int tk = k[1]; k[1] = k[2]; k[2] = tk; }
    if (k[0] < k[1]) { ivec2 tc = c[0]; c[0] = c[1]; c[1] = tc; int tw = wi[0]; wi[0] = wi[1]; wi[1] = tw; }
    float inv = 1.0 / float(s);
    float w0 = float(wi[0]) * inv, w1 = float(wi[1]) * inv, w2 = float(wi[2]) * inv;
    vec3 q0 = microPos(c[0].x, c[0].y), q1 = microPos(c[1].x, c[1].y), q2 = microPos(c[2].x, c[2].y);
    vec3 f = q0 * w0;
    f += q1 * w1;
    f += q2 * w2;
    vec3 n0 = shadeNormal(c[0].x, c[0].y), n1 = shadeNormal(c[1].x, c[1].y), n2 = shadeNormal(c[2].x, c[2].y);
    vec3 pull = n0 * (w0 * dot(f - q0, n0));
    pull += n1 * (w1 * dot(f - q1, n1));
    pull += n2 * (w2 * dot(f - q2, n2));
    return f - pull * 0.75;
}
#ifdef TILES
int tileIndex(int i, int j, int m) { return j * (m + 1) - (j * (j - 1)) / 2 + i; }
int tileValue(int I, int J) { return texelFetch(uTilePool, gTilePage * uTileSamples + tileIndex(I, J, 1 << uTilePageLevel)).r; }
// The drawn point plus its tiles' delta (MicroTiles::pageValue) along the base's Phong normal at the page point's
// weights, normalized as microSurf does (corners in vertex order: both sides of a shared edge agree). A 0 delta
// leaves today's point untouched. CPU twin: microDrawPoint(..., pageLevel).
vec3 posAt(int i, int j) {
    vec3 p = posBase(i, j);
    if (gTilePage < 0) return p;
    int sh = uTilePageLevel - uLevel, M = 1 << uTilePageLevel;
    int I = i << sh, J = j << sh;
    int v = tileValue(I, J);
    if (v == 0) return p;
    float inv = 1.0 / float(M);
    float wc[3] = float[3](float(M - I - J) * inv, float(I) * inv, float(J) * inv);
    vec3 nn = Nn[0] * wc[ord[0]];
    nn += Nn[1] * wc[ord[1]];
    nn += Nn[2] * wc[ord[2]];
    float len = length(nn);
    vec3 n = len > 1e-20 ? nn / len : vec3(0.0, 0.0, 1.0);
    return p + n * (float(v) * uStep);
}
// The page's slopes (microTileSlopes: step units per page cell along i and j) -> the surface gradient on the base
// triangle's plane, for the fragment stage: G = s.x * vTileGi + s.y * vTileGj (corners in corner order).
void tileFrame(uvec4 t) {
    vec3 c0 = fetchF(uBase, int(t.x) * 2).xyz, c1 = fetchF(uBase, int(t.y) * 2).xyz, c2 = fetchF(uBase, int(t.z) * 2).xyz;
    float M = float(1 << uTilePageLevel);
    vec3 ei = (c1 - c0) / M, ej = (c2 - c0) / M;
    float a11 = dot(ei, ei), a12 = dot(ei, ej), a22 = dot(ej, ej), det = a11 * a22 - a12 * a12;
    if (abs(det) < 1e-30) return;
    vTileGi = (ei * a22 - ej * a12) * (uStep / det);
    vTileGj = (ej * a11 - ei * a12) * (uStep / det);
    vTilePage = gTilePage;
}
#else
vec3 posAt(int i, int j) { return posBase(i, j); }
#endif
ivec2 edgePoint(int e, int k, int m) {
    if (e == 0) return ivec2(k, 0);
    if (e == 1) return ivec2(m - k, k);
    return ivec2(0, m - k);
}
void main() {
    int instance = gl_InstanceID;
    uvec2 ij = aIJ;
    if (uUnrolled > 0) {
        instance = gl_VertexID / uUnrolled;
        int c = uCorners[gl_VertexID - instance * uUnrolled];
        ij = uvec2(uint(c & 0xFFFF), uint(c >> 16));
    }
    int slot = uSlotBase + instance;
    localSlot = slot - uChunkSlot;
    vSlot = localSlot;
    vGroup = int(fetchU(uTris, slot * 2 + 1).w);
    if ((fetchU(uTris, slot * 2).w & 8u) != 0u) { // a hidden base triangle (kHiddenTri): every vertex outside the view
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        return;
    }
#ifdef FOCUS
    uint pg = fetchU(uPages, slot).r;
    gPage = int(pg & 0x3FFFFFFFu) - 1;
    vStale = int((pg >> 30u) & 1u);
    vPage = (pg & 0x80000000u) != 0u ? gPage : -1;
    gShadePage = vStale == 1 ? -1 : vPage;
#endif
#ifdef TILES
    vTilePage = -1;
    vTileGi = vTileGj = vec3(0.0);
    if (uTilePageLevel >= 0) gTilePage = int(fetchU(uTilePages, slot).r) - 1;
    if (gTilePage >= 0) tileFrame(fetchU(uTris, slot * 2));
#endif
    if (uLevel == 0) {
        // The base triangle alone (a cluster far away, a scan's millions of tiny patches): each vertex is one
        // corner, where the weights below are (1, 0, 0) and the bulge 0, so the same point from one base vertex.
        uvec4 t0 = fetchU(uTris, slot * 2);
        vEdges = int(t0.w);
        int corner = int(ij.x) + 2 * int(ij.y);
        int vi = int(corner == 0 ? t0.x : corner == 1 ? t0.y : t0.z);
        vec3 bp = fetchF(uBase, vi * 2).xyz, bn = fetchF(uBase, vi * 2 + 1).xyz;
        float bl = length(bn);
        vec3 nrm = bl > 1e-20 ? bn / bl : vec3(0.0, 0.0, 1.0);
        int I0 = int(ij.x) * uN, J0 = int(ij.y) * uN;
        float d0 = dispAt(I0, J0) * uStep;
        vIJ = vec2(float(I0), float(J0));
        vec3 q0 = bp + nrm * d0;
#ifdef TILES
        if (gTilePage >= 0) { // the corner's delta (the page's corner: weights exactly 1, 0, 0)
            int M = 1 << uTilePageLevel;
            int tv = tileValue(int(ij.x) * M, int(ij.y) * M);
            if (tv != 0) q0 = q0 + nrm * (float(tv) * uStep);
        }
#endif
        vec4 p0 = uView * vec4(q0, 1.0);
#ifdef FLAT
        vViewPos = p0.xyz;
#endif
        gl_Position = uProj * p0;
        return;
    }
    uvec4 tv = fetchU(uTris, slot * 2);
    uvec4 nb = fetchU(uTris, slot * 2 + 1);
    vEdges = int(tv.w);
    uint v[3] = uint[3](tv.x, tv.y, tv.z);
    ord[0] = 0; ord[1] = 1; ord[2] = 2;
    if (v[ord[0]] > v[ord[1]]) { int t = ord[0]; ord[0] = ord[1]; ord[1] = t; }
    if (v[ord[1]] > v[ord[2]]) { int t = ord[1]; ord[1] = ord[2]; ord[2] = t; }
    if (v[ord[0]] > v[ord[1]]) { int t = ord[0]; ord[0] = ord[1]; ord[1] = t; }
    for (int k = 0; k < 3; ++k) {
        int vi = int(v[ord[k]]);
        P[k] = fetchF(uBase, vi * 2).xyz;
        Nn[k] = fetchF(uBase, vi * 2 + 1).xyz;
    }
    int m = 1 << uLevel;
    float toStored = float(uN) / float(m); // drawn grid units -> stored grid units (exact: powers of two)
    int i = int(ij.x), j = int(ij.y);
    int edge = -1, k = 0;
    if (j == 0 && i > 0 && i < m) { edge = 0; k = i; }
    else if (i + j == m && j > 0 && j < m) { edge = 1; k = j; }
    else if (i == 0 && j > 0 && j < m) { edge = 2; k = m - j; }
    vec3 pos;
    int elevel = uLevel;
    if (edge >= 0) {
        uint c = edge == 0 ? nb.x : edge == 1 ? nb.y : nb.z;
        if (c != 0xFFFFFFFFu) elevel = min(uLevel, int(fetchU(uLevels, int(c >> uint(2 + uClusterShift))).r));
    }
    int stepE = 1 << (uLevel - elevel);
    int r = k % stepE;
    if (edge >= 0 && r != 0) {
        ivec2 a = edgePoint(edge, k - r, m), b = edgePoint(edge, k - r + stepE, m);
        pos = mix(posAt(a.x, a.y), posAt(b.x, b.y), float(r) / float(stepE));
    } else {
        pos = posAt(i, j);
    }
    vIJ = vec2(float(i), float(j)) * toStored;
    vec4 p = uView * vec4(pos, 1.0);
#ifdef FLAT
    vViewPos = p.xyz;
#endif
    gl_Position = uProj * p;
}
)";

uint32_t spread10(uint32_t x) {
    x &= 0x3FF;
    x = (x | (x << 16)) & 0x030000FF;
    x = (x | (x << 8)) & 0x0300F00F;
    x = (x | (x << 4)) & 0x030C30C3;
    x = (x | (x << 2)) & 0x09249249;
    return x;
}

} // namespace

const char* microVertexShaderSource() { return kMicroVS; }

MicroRenderer::~MicroRenderer() { release(); }

void MicroRenderer::release() {
    for (Chunk& c : chunks_) {
        gl::DeleteBuffers(1, &c.disp);
        gl::DeleteBuffers(1, &c.shade);
        gl::DeleteTextures(1, &c.dispTex);
        gl::DeleteTextures(1, &c.shadeTex);
    }
    ghostStore_.release();
    chunks_.clear();
    triStore_.release();
    baseStore_.release();
    levelStore_.release();
    for (Patch& p : patches_) {
        if (p.vao) gl::DeleteVertexArrays(1, &p.vao);
        if (p.vbo) gl::DeleteBuffers(1, &p.vbo);
        if (p.ibo) gl::DeleteBuffers(1, &p.ibo);
    }
    patches_.clear();
    if (emptyVao_) gl::DeleteVertexArrays(1, &emptyVao_), emptyVao_ = 0;
    focus_.reset();
    tilePages_.reset();
    upload_.release();
    serial_ = 0;
    bytes_ = 0;
}

size_t MicroRenderer::gpuBytes() const { return bytes_ + (focus_ ? focus_->gpuBytes() : 0) + (tilePages_ ? tilePages_->gpuBytes() : 0); }

void MicroRenderer::ensurePatches(int maxLevel) {
    while (int(patches_.size()) <= maxLevel) {
        const int l = int(patches_.size());
        const uint32_t m = 1u << l;
        std::vector<uint16_t> verts, idx;
        for (uint32_t j = 0; j <= m; ++j)
            for (uint32_t i = 0; i + j <= m; ++i) verts.push_back(uint16_t(i)), verts.push_back(uint16_t(j));
        for (uint32_t j = 0; j < m; ++j) {
            const uint32_t row = MicroMesh::index(0, j, m), next = MicroMesh::index(0, j + 1, m);
            for (uint32_t i = 0; i + j < m; ++i) {
                idx.insert(idx.end(), {uint16_t(row + i), uint16_t(row + i + 1), uint16_t(next + i)});
                if (i + j + 1 < m) idx.insert(idx.end(), {uint16_t(row + i + 1), uint16_t(next + i + 1), uint16_t(next + i)});
            }
        }
        Patch p;
        gl::GenVertexArrays(1, &p.vao);
        gl::GenBuffers(1, &p.vbo);
        gl::GenBuffers(1, &p.ibo);
        gl::BindVertexArray(p.vao);
        gl::BindBuffer(GL_ARRAY_BUFFER, p.vbo);
        gl::BufferData(GL_ARRAY_BUFFER, GLsizeiptr(verts.size() * 2), verts.data(), GL_STATIC_DRAW);
        gl::EnableVertexAttribArray(0);
        gl::VertexAttribIPointer(0, 2, GL_UNSIGNED_SHORT, 4, nullptr);
        gl::BindBuffer(GL_ELEMENT_ARRAY_BUFFER, p.ibo);
        gl::BufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(idx.size() * 2), idx.data(), GL_STATIC_DRAW);
        gl::BindVertexArray(0);
        gl::BindBuffer(GL_ARRAY_BUFFER, 0);
        p.indices = GLsizei(idx.size());
        if (l <= kUnrolledLevels)
            for (uint16_t k : idx) p.corners.push_back(GLint(verts[size_t(k) * 2]) | GLint(verts[size_t(k) * 2 + 1]) << 16);
        patches_.push_back(p);
    }
}

void MicroRenderer::buildLayout(const Mesh& mesh) {
    const MicroMesh& mm = *mesh.micro;
    const uint32_t nt = mm.baseTriangles;
    // Two texels per base triangle (uTris) and per base vertex (uBase): past the GPU's buffer-texture limit they are 2D textures.
    wide_ = !TexelStore::fitsBuffer(2 * std::max<size_t>(nt, mesh.vertexCount()));
    // Slots in Morton order of the triangle centres: clusters of consecutive slots are compact.
    box_ = AABB();
    for (const glm::vec3& p : mesh.positions) box_.expand(p);
    const glm::vec3 lo = box_.min, ext = glm::max(box_.extent(), glm::vec3(1e-20f));
    std::vector<uint64_t> keys(nt);
    poolFor(nt, [&](size_t b, size_t e) {
        for (size_t t = b; t < e; ++t) {
            const glm::uvec3 tr = mesh.triangles[t];
            const glm::vec3 c = ((mesh.positions[tr.x] + mesh.positions[tr.y] + mesh.positions[tr.z]) / 3.0f - lo) / ext;
            const glm::uvec3 q = glm::uvec3(glm::clamp(c, 0.0f, 1.0f) * 1023.0f);
            keys[t] = uint64_t(spread10(q.x) | spread10(q.y) << 1 | spread10(q.z) << 2) << 32 | t;
        }
    }, 1 << 14);
    std::sort(keys.begin(), keys.end());
    order_.resize(nt);
    slotOf_.resize(nt);
    for (uint32_t s = 0; s < nt; ++s) {
        order_[s] = uint32_t(keys[s]);
        slotOf_[order_[s]] = s;
    }
    std::vector<uint64_t>().swap(keys);
    // Focus Detail: a record per slot in the chunks, full grids in MicroFocus's pool.
    if (mm.focus && mm.level > FocusDetail::kCoarseLevel) {
        if (!focus_) focus_ = std::make_unique<MicroFocus>();
        focus_->setup(mesh, nt);
    } else {
        focus_.reset();
    }
    // Adaptive Detail tiles: delta pages at the finest level a cluster may draw (plain program only).
    if (!focus_) {
        if (!tilePages_) tilePages_ = std::make_unique<MicroTilePages>();
        tilePages_->setup(nt, tilePageLevel(), wide_);
    } else {
        tilePages_.reset();
    }
    const uint32_t dispPer = focus_ ? focus_->recordPoints() : mm.samples, shadePer = focus_ ? focus_->shadePoints() : mm.samples;
    const uint32_t clusterSize = std::clamp(65536u >> (2 * mm.level), 16u, 1024u);
    clusterShift_ = uint32_t(std::countr_zero(clusterSize));
    chunkSlots_ = std::max(clusterSize, (gl::bufferChunkTexels(kChunkTexels) / dispPer) & ~(clusterSize - 1));
    const uint32_t clusters = (nt + clusterSize - 1) >> clusterShift_;
    auto makeTex = [&](GLuint& buffer, GLuint& tex, GLenum format, const void* data, size_t bytes) { // (the grid chunks)
        if (!buffer) gl::GenBuffers(1, &buffer);
        if (!tex) gl::GenTextures(1, &tex);
        gl::BindBuffer(GL_TEXTURE_BUFFER, buffer);
        gl::BufferData(GL_TEXTURE_BUFFER, GLsizeiptr(bytes), data, GL_STATIC_DRAW);
        gl::BindTexture(GL_TEXTURE_BUFFER, tex);
        gl::TexBuffer(GL_TEXTURE_BUFFER, format, buffer);
        bytes_ += bytes;
    };
    bytes_ = 0;
    uploadTris(mesh);
    bytes_ += size_t(nt) * 8 * 4;
    levels_.assign(clusters, 0);
    levelStore_.create(TexelStore::Format::R32UI, levels_.size(), levels_.data(), wide_);
    bytes_ += levels_.size() * 4;
    // Grid chunks.
    for (Chunk& c : chunks_) {
        gl::DeleteBuffers(1, &c.disp);
        gl::DeleteBuffers(1, &c.shade);
        gl::DeleteTextures(1, &c.dispTex);
        gl::DeleteTextures(1, &c.shadeTex);
    }
    chunks_.clear();
    for (uint32_t first = 0; first < nt; first += chunkSlots_) {
        Chunk c;
        c.firstSlot = first;
        c.slots = std::min(chunkSlots_, nt - first);
        makeTex(c.disp, c.dispTex, GL_R16I, nullptr, size_t(c.slots) * dispPer * 2);
        makeTex(c.shade, c.shadeTex, GL_RGBA8, nullptr, size_t(c.slots) * shadePer * 4);
        chunks_.push_back(c);
    }
    gl::BindBuffer(GL_TEXTURE_BUFFER, 0);
    gl::BindTexture(GL_TEXTURE_BUFFER, 0);
    closed_ = closedOriented(mesh);
    bounds_.assign(clusters, ClusterBounds());
    clusterEdge_.assign(clusters, 0.0f);
    clusterRadius_.assign(clusters, 0.0f);
    clusterAngle_.assign(clusters, 0.0f);
    std::vector<uint32_t> all(clusters);
    for (uint32_t c = 0; c < clusters; ++c) all[c] = c;
    updateClusterBounds(mesh, all);
    pending_.assign((size_t(nt) + 63) / 64, 0);
    stale_.assign(pending_.size(), 0);
    pendingCount_ = staleCount_ = 0;
    live_.assign(clusters, 0);
    liveCount_ = 0;
    visible_.clear();
    ghosts_.clear();
    ghostsListed_ = false;
    corners_.clear();
    cornerStore_.release();
    ensurePatches(std::min(mm.level + std::max(drawAbove, 0), kMaxDrawLevel));
}

// The per-slot record (uTris): again when face groups or hidden triangles change (Mesh::facesDirty).
void MicroRenderer::uploadTris(const Mesh& mesh) {
    const MicroMesh& mm = *mesh.micro;
    const uint32_t nt = mm.baseTriangles;
    // Corners, the edges the wireframe draws (#128: the base's, without quad diagonals, as Renderer's own
    // wireframe), the slots across the edges and the face group, per slot.
    std::vector<uint32_t> tri(size_t(nt) * 8);
    poolFor(nt, [&](size_t b, size_t e) {
        for (size_t s = b; s < e; ++s) {
            const uint32_t t = order_[s];
            const glm::uvec3 tr = mesh.triangles[t];
            uint32_t* o = tri.data() + s * 8;
            const uint32_t partner = mesh.quadPartnerAt(t);
            const int diagonal = partner != Mesh::kNoQuad && !mesh.triangleHidden(partner) ? mesh.quadDiagonal(t, partner) : -1;
            o[0] = tr.x, o[1] = tr.y, o[2] = tr.z, o[3] = diagonal < 0 ? 7u : 7u & ~(1u << diagonal);
            if (mesh.triangleHidden(t)) o[3] |= kHiddenTri; // (Hide / Isolate: the tile isn't drawn)
            for (int k = 0; k < 3; ++k) {
                const uint32_t nb = mm.edgeNeighbor[size_t(t) * 3 + size_t(k)];
                o[4 + k] = nb == MicroMesh::kNone ? kNoNeighbor : slotOf_[nb >> 2] << 2 | (nb & 3);
            }
            o[7] = mesh.facegroupAt(t);
        }
    }, 1 << 14);
    triStore_.create(TexelStore::Format::RGBA32UI, size_t(nt) * 2, tri.data(), wide_);
}

void MicroRenderer::uploadBase(const Mesh& mesh) {
    std::vector<glm::vec4> data(mesh.vertexCount() * 2);
    poolFor(mesh.vertexCount(), [&](size_t b, size_t e) {
        for (size_t v = b; v < e; ++v) {
            data[v * 2] = glm::vec4(mesh.positions[v], 1.0f);
            data[v * 2 + 1] = glm::vec4(mesh.normals[v], 0.0f);
        }
    }, 1 << 14);
    baseStore_.create(TexelStore::Format::RGBA32F, data.size(), data.data(), wide_);
    bytes_ += data.size() * sizeof(glm::vec4);
}

void MicroRenderer::updateClusterBounds(const Mesh& mesh, const std::vector<uint32_t>& clusters) {
    const MicroMesh& mm = *mesh.micro;
    const uint32_t nt = mm.baseTriangles, size = 1u << clusterShift_;
    poolFor(clusters.size(), [&](size_t b, size_t e) {
        for (size_t ci = b; ci < e; ++ci) {
            const uint32_t c = clusters[ci];
            const uint32_t s0 = c << clusterShift_, s1 = std::min(nt, s0 + size);
            AABB box;
            glm::vec3 axis(0.0f);
            float edge = 0.0f;
            uint16_t range = 0;
            for (uint32_t s = s0; s < s1; ++s) {
                const uint32_t t = order_[s];
                const glm::uvec3 tr = mesh.triangles[t];
                for (int k = 0; k < 3; ++k) {
                    box.expand(mesh.positions[tr[k]]);
                    axis += mesh.normals[tr[k]];
                }
                edge += glm::distance(mesh.positions[tr.x], mesh.positions[tr.y]) + glm::distance(mesh.positions[tr.y], mesh.positions[tr.z]) +
                        glm::distance(mesh.positions[tr.z], mesh.positions[tr.x]);
                range = std::max(range, mm.triRange[t]);
            }
            ClusterBounds cb;
            cb.center = box.center();
            float radius = 0.0f, cosMin = 1.0f;
            const float al = glm::length(axis);
            axis = al > 0.0f ? axis / al : glm::vec3(0, 0, 1);
            for (uint32_t s = s0; s < s1; ++s) {
                const glm::uvec3 tr = mesh.triangles[order_[s]];
                for (int k = 0; k < 3; ++k) {
                    radius = std::max(radius, glm::distance(mesh.positions[tr[k]], cb.center));
                    cosMin = std::min(cosMin, glm::dot(mesh.normals[tr[k]], axis));
                }
            }
            cb.radius = radius + mm.bulgeMax + float(range) * mm.step;
            cb.axis = axis;
            // Micro detail tilts the surface off the base normals: half a radian of margin, and none when the
            // displacement is large next to the cluster (its faces could point anywhere).
            const float angle = std::acos(std::clamp(cosMin, -1.0f, 1.0f)) + 0.5f;
            cb.coneAngle = angle < 1.45f && float(range) * mm.step < radius * 0.5f ? angle : -1.0f;
            bounds_[c] = cb;
            clusterRadius_[c] = radius;
            clusterAngle_[c] = angle;
            clusterEdge_[c] = edge / float(3 * (s1 - s0)) / float(mm.n) * float(mm.n); // (base edge)
        }
    }, 16);
}

void MicroRenderer::updateClusterRanges(const Mesh& mesh, const std::vector<uint32_t>& clusters) {
    const MicroMesh& mm = *mesh.micro;
    const uint32_t nt = mm.baseTriangles, size = 1u << clusterShift_;
    poolFor(clusters.size(), [&](size_t b, size_t e) {
        for (size_t ci = b; ci < e; ++ci) {
            const uint32_t c = clusters[ci];
            const uint32_t s0 = c << clusterShift_, s1 = std::min(nt, s0 + size);
            uint16_t range = 0;
            for (uint32_t s = s0; s < s1; ++s) range = std::max(range, mm.triRange[order_[s]]);
            ClusterBounds& cb = bounds_[c];
            const float radius = clusterRadius_[c], angle = clusterAngle_[c];
            cb.radius = radius + mm.bulgeMax + float(range) * mm.step;
            cb.coneAngle = angle < 1.45f && float(range) * mm.step < radius * 0.5f ? angle : -1.0f;
        }
    }, 64);
}

void MicroRenderer::uploadDispTiles(const Mesh& mesh, std::vector<uint32_t>& slots, bool all) {
    const MicroMesh& mm = *mesh.micro;
    const size_t S = mm.samples;
    if (all) {
        for (Chunk& c : chunks_) {
            gl::BindBuffer(GL_TEXTURE_BUFFER, c.disp);
            auto* dst = static_cast<int16_t*>(gl::MapBufferRange(GL_TEXTURE_BUFFER, 0, GLsizeiptr(size_t(c.slots) * S * 2),
                                                                  GL_MAP_WRITE_BIT | GL_MAP_INVALIDATE_BUFFER_BIT));
            if (!dst) continue;
            poolFor(c.slots, [&](size_t b, size_t e) {
                for (size_t s = b; s < e; ++s) std::memcpy(dst + s * S, mm.disp.data() + size_t(order_[c.firstSlot + s]) * S, S * 2);
            }, 1024);
            gl::UnmapBuffer(GL_TEXTURE_BUFFER);
        }
        gl::BindBuffer(GL_TEXTURE_BUFFER, 0);
        return;
    }
    if (slots.empty()) return;
    if (slots.size() > 4096) { // (in slot order through a bitset: sorting millions of tiny patches cost more than sending them)
        slotBits_.assign((size_t(baseTriangles_) + 63) / 64, 0);
        for (uint32_t sl : slots) slotBits_[sl >> 6] |= uint64_t(1) << (sl & 63);
        size_t k = 0;
        for (size_t w = 0; w < slotBits_.size(); ++w)
            for (uint64_t bits = slotBits_[w]; bits; bits &= bits - 1) slots[k++] = uint32_t(w * 64 + size_t(std::countr_zero(bits)));
        slots.resize(k);
    } else {
        std::sort(slots.begin(), slots.end());
        slots.erase(std::unique(slots.begin(), slots.end()), slots.end());
    }
    staging_.resize(slots.size() * S * 2);
    auto* st = reinterpret_cast<int16_t*>(staging_.data());
    poolFor(slots.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) std::memcpy(st + i * S, mm.disp.data() + size_t(order_[slots[i]]) * S, S * 2);
    }, 256);
    upload_.stage(st, staging_.size()); // (render/BufferUpload.h: copies on the GPU, not BufferSubData)
    for (size_t i = 0; i < slots.size();) {
        const uint32_t chunk = slots[i] / chunkSlots_;
        size_t j = i + 1;
        while (j < slots.size() && slots[j] == slots[j - 1] + 1 && slots[j] / chunkSlots_ == chunk) ++j;
        const Chunk& c = chunks_[chunk];
        upload_.copy(c.disp, i * S * 2, size_t(slots[i] - c.firstSlot) * S * 2, (j - i) * S * 2);
        i = j;
    }
    BufferUpload::done();
}

// Tests (countSides): how many of `tris` have their centre at x >= 0 / x < 0, added to `counts`.
void MicroRenderer::countBySide(const Mesh& mesh, std::span<const uint32_t> tris, size_t (&counts)[2]) const {
    for (uint32_t t : tris) {
        const glm::uvec3 tr = mesh.triangles[t];
        ++counts[mesh.positions[tr.x].x + mesh.positions[tr.y].x + mesh.positions[tr.z].x >= 0.0f ? 0 : 1];
    }
}

// More waits than a frame should hold (SF_SHADE_LIVE, tests: 1 always, 2 always and nothing catches up, 0 never). A mask that changed is not in the live shading.
bool MicroRenderer::tooMuchForAFrame(const MicroMesh& mm) const {
    if (mm.maskDirty || mm.maskUndone) return false;
    if (const char* e = std::getenv("SF_SHADE_LIVE"); e && *e) return e[0] != '0' && (pendingCount_ || staleCount_);
    const double ns = shadeNsPerPoint_ > 0.0 ? shadeNsPerPoint_ : 20.0;
    return liveCount_ || double(pendingCount_ + staleCount_) * double(mm.samples) * ns > 30.0 * 1e6;
}

// Shading for the base triangles marked pending: all of it (`all`), or up to shadeBudget grid points of it.
void MicroRenderer::shadePending(const Mesh& mesh, bool all) {
    const MicroMesh& mm = *mesh.micro;
    const size_t S = mm.samples;
    if (all) {
        std::vector<uint32_t*> mapped(chunks_.size(), nullptr);
        for (size_t i = 0; i < chunks_.size(); ++i) {
            gl::BindBuffer(GL_TEXTURE_BUFFER, chunks_[i].shade);
            mapped[i] = static_cast<uint32_t*>(gl::MapBufferRange(GL_TEXTURE_BUFFER, 0, GLsizeiptr(size_t(chunks_[i].slots) * S * 4),
                                                                   GL_MAP_WRITE_BIT | GL_MAP_INVALIDATE_BUFFER_BIT));
        }
        thread_local std::vector<uint32_t> sink;
        shader_.shade(mesh, {}, true, written_, [&](uint32_t t) -> uint32_t* {
            const uint32_t s = slotOf_[t], c = s / chunkSlots_;
            if (!mapped[c]) {
                sink.resize(S);
                return sink.data();
            }
            return mapped[c] + size_t(s - chunks_[c].firstSlot) * S;
        });
        for (size_t i = 0; i < chunks_.size(); ++i) {
            gl::BindBuffer(GL_TEXTURE_BUFFER, chunks_[i].shade);
            if (mapped[i]) gl::UnmapBuffer(GL_TEXTURE_BUFFER);
        }
        gl::BindBuffer(GL_TEXTURE_BUFFER, 0);
        std::fill(pending_.begin(), pending_.end(), 0);
        std::fill(stale_.begin(), stale_.end(), 0);
        pendingCount_ = staleCount_ = 0;
        std::fill(live_.begin(), live_.end(), uint8_t(0));
        liveCount_ = 0;
        return;
    }
    // The pending triangles (scratch_ holds this sync's dirty ones, already marked), each written
    // alone: the neighbours whose shared edges and corners they change become stale_, written after them, and not
    // at all while a stroke runs (deferStale): its next dabs change most of them again, and what they'd change is
    // the brush's falloff tail at the patch border (usually nothing: a changed shared point changes both patches).
    // As many a frame as when each one also wrote its ring (~3 patches): shading as current as it was, for less.
    // This sync's dirty ones go first when they fit; when they don't, the pick walks the pending set from a cursor
    // that moves on every sync (#184: the lowest indices every frame starved the side of a symmetric stroke whose
    // triangles come later: it shaded only on release), so every pending patch is shaded within ceil(pending/limit) syncs.
    const size_t limit = shadeBudget ? std::max<size_t>({1, shadeBudget / (S * 3), keepPace ? scratch_.size() : 0}) : SIZE_MAX;
    std::vector<uint32_t>& seeds = scratch_;
    if (countSides) countBySide(mesh, seeds, sideDirty_);
    const bool fits = seeds.size() <= limit;
    if (liveCount_) { // (this sync's dirty ones first, a mask dab shows by them even on a live cluster; then the live ones: shadeLive)
        if (seeds.size() > limit) seeds.resize(limit);
    } else if (!fits) {
        seeds.clear();
    }
    if (const size_t words = pending_.size(); !liveCount_ && words && (!fits || seeds.size() < limit)) {
        const size_t target = limit;
        const uint32_t cursor = shadeCursor_ < words * 64 ? shadeCursor_ : 0;
        size_t w = cursor >> 6;
        const uint64_t first = ~uint64_t(0) << (cursor & 63);
        uint32_t last = cursor;
        bool any = false;
        for (size_t n = 0; n <= words && seeds.size() < target; ++n, w = w + 1 == words ? 0 : w + 1) {
            uint64_t bits = pending_[w];
            if (fits) bits &= ~mm.dirtyBits[w]; // (those are in seeds already)
            bits &= n == 0 ? first : n == words ? ~first : ~uint64_t(0);
            for (; bits && seeds.size() < target; bits &= bits - 1) {
                last = uint32_t(w * 64 + size_t(std::countr_zero(bits)));
                seeds.push_back(last);
                any = true;
            }
        }
        if (any) shadeCursor_ = last + 1;
        std::sort(seeds.begin(), seeds.end());
    }
    if (countSides) countBySide(mesh, seeds, sideShaded_);
    const auto started = std::chrono::steady_clock::now();
    size_t shaded = 0;
    // In slices: an unbudgeted sync (undo of a huge stroke, a transform) staged every pending patch at once, ~1 GB at
    // core-800m plus the shader's own buffers, and the staging stayed (kShadeSlice patches: ~36 MB at level 5).
    constexpr size_t kShadeSlice = 16384;
    for (size_t at = 0; at < seeds.size(); at += kShadeSlice) {
        shaded += shadeSeeds(mesh, std::span<const uint32_t>(seeds).subspan(at, std::min(kShadeSlice, seeds.size() - at)), &outer_);
        for (uint32_t t : outer_) {
            uint64_t& w = stale_[t >> 6];
            const uint64_t bit = uint64_t(1) << (t & 63);
            if (!(w & bit)) w |= bit, ++staleCount_;
        }
    }
    if (liveCount_) {
        shadeLive(mesh, shaded < livePatches_ ? livePatches_ - shaded : 1);
    } else if (const size_t room = shaded < limit ? limit - shaded : 0; !deferStale && staleCount_ && room) {
        seeds.clear();
        for (size_t w = 0; w < stale_.size() && seeds.size() < room; ++w)
            for (uint64_t bits = stale_[w] & ~pending_[w]; bits && seeds.size() < room; bits &= bits - 1)
                seeds.push_back(uint32_t(w * 64 + size_t(std::countr_zero(bits))));
        for (size_t at = 0; at < seeds.size(); at += kShadeSlice)
            shaded += shadeSeeds(mesh, std::span<const uint32_t>(seeds).subspan(at, std::min(kShadeSlice, seeds.size() - at)), nullptr);
    }
    // No whole-level staging kept, but held through a budgeted catch-up: freed once the backlog is empty or after an
    // unbudgeted sync (freed on every frame of a drain, it was allocated again by the next: drain frames 60-90 ms vs 45-70
    // in 0.13.12 on a 112M level, Windows' path).
    if ((!shadeBudget || (!pendingCount_ && !staleCount_ && sweepNext_ == sweepEnd_)) && staging_.capacity() > kShadeSlice * S * 4 * 2)
        std::vector<uint8_t>().swap(staging_);
    if (shaded) { // the cost per point, smoothed (a stroke's shading budget in time follows it)
        const double ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - started).count() /
                          double(shaded * S);
        shadeNsPerPoint_ = shadeNsPerPoint_ > 0.0 ? shadeNsPerPoint_ * 0.7 + ns * 0.3 : ns;
    }
}

std::vector<uint32_t> MicroRenderer::readShading() const {
    std::vector<uint32_t> all(focus_ ? 0 : size_t(baseTriangles_) * samples_);
    if (all.empty()) return all;
    for (const Chunk& c : chunks_) {
        gl::BindBuffer(GL_TEXTURE_BUFFER, c.shade);
        if (const auto* p = static_cast<const uint32_t*>(gl::MapBufferRange(GL_TEXTURE_BUFFER, 0, GLsizeiptr(size_t(c.slots) * samples_ * 4), GL_MAP_READ_BIT)))
            for (uint32_t s = 0; s < c.slots; ++s) std::copy_n(p + size_t(s) * samples_, samples_, all.data() + size_t(order_[c.firstSlot + s]) * samples_);
        gl::UnmapBuffer(GL_TEXTURE_BUFFER);
    }
    gl::BindBuffer(GL_TEXTURE_BUFFER, 0);
    return all;
}

// Everything that waits gets its ring too (the neighbours whose shared points change with it), so each patch is shaded once and is
// exact whatever the order; and its clusters are drawn live until then.
void MicroRenderer::deferShading(const Mesh& mesh) {
    const size_t words = pending_.size();
    std::vector<uint64_t> ring(words, 0);
    for (size_t w = 0; w < words; ++w) pending_[w] |= std::exchange(stale_[w], 0);
    poolFor(words, [&](size_t b, size_t e) {
        for (size_t w = b; w < e; ++w) {
            for (uint64_t bits = pending_[w]; bits; bits &= bits - 1) {
                const glm::uvec3 tri = mesh.triangles[w * 64 + size_t(std::countr_zero(bits))];
                for (int k = 0; k < 3; ++k) {
                    if (mesh.vertexDirty(tri[k])) continue; // (a moved vertex: every triangle around it waits already)
                    for (uint32_t u : mesh.vertexTriangles(tri[k]))
                        if (!(pending_[u >> 6] >> (u & 63) & 1)) AtomicRef<uint64_t>(ring[u >> 6]).fetch_or(uint64_t(1) << (u & 63), std::memory_order_relaxed);
                }
            }
        }
    }, 256);
    live_.resize(bounds_.size(), 0);
    std::atomic<size_t> count{0};
    poolFor(words, [&](size_t b, size_t e) {
        size_t n = 0;
        for (size_t w = b; w < e; ++w) {
            pending_[w] |= ring[w];
            n += size_t(std::popcount(pending_[w]));
            for (uint64_t bits = pending_[w]; bits; bits &= bits - 1)
                AtomicRef<uint8_t>(live_[slotOf_[w * 64 + size_t(std::countr_zero(bits))] >> clusterShift_]).store(1, std::memory_order_relaxed);
        }
        count.fetch_add(n, std::memory_order_relaxed);
    }, 256);
    pendingCount_ = count.load(), staleCount_ = 0;
    liveCount_ = size_t(std::count(live_.begin(), live_.end(), uint8_t(1)));
    liveWait_.begin(pendingCount_ * samples_, samples_);
    sendGhosts(mesh, std::span<const int16_t>(mesh.micro->disp.data(), mesh.micro->disp.size()), samples_);
    sendCorners(mesh, true);
}

void MicroRenderer::sendCorners(const Mesh& mesh, bool allLive) {
    sendCorners(mesh, allLive, 1, [&](uint32_t v, uint32_t* out) { *out = microCornerShade(mesh, *mesh.micro, v); });
}

// The grid points at the base's vertices, which the live shading would have to walk around on the GPU (3/4 of its time): those of the
// live clusters, or of this sync's changed triangles (baseBits_, scratch_).
void MicroRenderer::sendCorners(const Mesh& mesh, bool allLive, size_t per, const std::function<void(uint32_t, uint32_t*)>& make) {
    const size_t nv = mesh.vertexCount();
    std::vector<uint64_t> bits((nv + 63) / 64, 0);
    auto mark = [&](uint32_t t) {
        const glm::uvec3 tri = mesh.triangles[t];
        for (int k = 0; k < 3; ++k) AtomicRef<uint64_t>(bits[tri[k] >> 6]).fetch_or(uint64_t(1) << (tri[k] & 63), std::memory_order_relaxed);
    };
    if (allLive) {
        poolFor(live_.size(), [&](size_t b, size_t e) {
            for (size_t c = b; c < e; ++c)
                if (live_[c])
                    for (uint32_t s = uint32_t(c) << clusterShift_, end = std::min(baseTriangles_, s + (1u << clusterShift_)); s < end; ++s) mark(order_[s]);
        }, 64);
    } else {
        for (uint32_t t : scratch_) mark(t);
        poolFor(baseBits_.size(), [&](size_t b, size_t e) {
            for (size_t w = b; w < e; ++w)
                for (uint64_t x = baseBits_[w]; x; x &= x - 1) mark(uint32_t(w * 64 + size_t(std::countr_zero(x))));
        }, 256);
    }
    const bool fresh = corners_.size() != nv * per;
    if (fresh) corners_.assign(nv * per, 0);
    poolFor(bits.size(), [&](size_t b, size_t e) {
        for (size_t w = b; w < e; ++w)
            for (uint64_t x = bits[w]; x; x &= x - 1) {
                const uint32_t v = uint32_t(w * 64 + size_t(std::countr_zero(x)));
                make(v, corners_.data() + size_t(v) * per);
            }
    }, 64);
    if (allLive || fresh) {
        cornerStore_.create(TexelStore::Format::R32UI, nv * per, corners_.data(), wide_, GL_DYNAMIC_DRAW);
        return;
    }
    for (size_t w = 0; w < bits.size();) { // (runs of words with a change)
        size_t e = w;
        while (e < bits.size() && bits[e]) ++e;
        if (e == w) {
            ++w;
            continue;
        }
        const size_t first = w * 64 * per, end = std::min(nv, e * 64) * per;
        if (wide_) cornerStore_.writeWide(first, end - first, corners_.data() + first);
        else upload_.write(cornerStore_.buffer(), first * 4, corners_.data() + first, (end - first) * 4);
        w = e;
    }
}

// The live shading reads the heights of the triangles around an edge or a corner, and a chunk's buffer ends somewhere: the triangles
// that touch one of another chunk, their slots in order, then their heights, in one table all chunks read (only while clusters wait).
void MicroRenderer::sendGhosts(const Mesh& mesh, std::span<const int16_t> heights, size_t S) {
    if (chunks_.size() < 2) return;
    if (!ghostsListed_) {
        const size_t nv = mesh.vertexCount();
        std::vector<uint64_t> bits((size_t(baseTriangles_) + 63) / 64, 0);
        poolFor(nv, [&](size_t b, size_t e) {
            for (size_t v = b; v < e; ++v) {
                const auto around = mesh.vertexTriangles(uint32_t(v));
                uint32_t first = kNoNeighbor;
                bool mixed = false;
                for (uint32_t t : around) {
                    const uint32_t c = slotOf_[t] / chunkSlots_;
                    if (first == kNoNeighbor) first = c;
                    mixed |= c != first;
                }
                if (mixed)
                    for (uint32_t t : around) AtomicRef<uint64_t>(bits[slotOf_[t] >> 6]).fetch_or(uint64_t(1) << (slotOf_[t] & 63), std::memory_order_relaxed);
            }
        }, 1 << 14);
        ghosts_.clear();
        for (size_t w = 0; w < bits.size(); ++w)
            for (uint64_t b = bits[w]; b; b &= b - 1) ghosts_.push_back(int32_t(w * 64 + size_t(std::countr_zero(b))));
        ghostsListed_ = true;
    }
    const size_t G = ghosts_.size();
    if (!G) return;
    const bool wide = ghostsWide();
    if (!(wide ? TexelStore::fitsWide(G + G * S) : TexelStore::fitsBuffer(G + G * S))) return ghostStore_.release(); // (past the card either way: the edges go by their own side's heights)
    std::vector<int32_t> data(G + G * S);
    std::copy(ghosts_.begin(), ghosts_.end(), data.begin());
    poolFor(G, [&](size_t b, size_t e) {
        for (size_t g = b; g < e; ++g) std::copy_n(heights.data() + size_t(order_[size_t(ghosts_[g])]) * S, S, data.data() + G + g * S);
    }, 256);
    ghostStore_.create(TexelStore::Format::R32I, data.size(), data.data(), wide, GL_DYNAMIC_DRAW);
}

bool MicroRenderer::ghostsWide() { return size_t(std::max(gl::maxTextureBufferTexels(), 0)) < kChunkTexels; }

// What a 45 ms frame has left after its drawing, or a third of a drawing that is slower than that (the wait would last for ever); a stroke
// or a turning view gets the smooth frame instead.
double MicroRenderer::liveBudgetMs(bool smooth) {
    const auto now = std::chrono::steady_clock::now();
    const double since = std::chrono::duration<double, std::milli>(now - liveSync_).count();
    liveSync_ = now;
    const double drawing = std::max(since - liveShadeMs_, 0.0);
    return smooth ? 4.0 : std::clamp(std::max(45.0 - drawing, std::min(drawing, 100.0) / 3.0), 8.0, 30.0);
}

// About `patches` more patches of the live clusters, whole clusters at a time, those on screen first.
void MicroRenderer::shadeLive(const Mesh& mesh, size_t patches) {
    if (const char* e = std::getenv("SF_SHADE_LIVE"); e && *e == '2') return;
    std::vector<uint32_t> seeds;
    for (const bool shown : {true, false})
        for (uint32_t c = 0; c < live_.size() && seeds.size() < patches; ++c) {
            if (!live_[c] || (c < visible_.size() && visible_[c]) != shown) continue;
            const uint32_t s0 = c << clusterShift_, s1 = std::min(baseTriangles_, s0 + (1u << clusterShift_));
            for (uint32_t s = s0; s < s1; ++s) {
                const uint32_t t = order_[s];
                if ((pending_[t >> 6] | stale_[t >> 6]) >> (t & 63) & 1) seeds.push_back(t);
            }
            live_[c] = 0, --liveCount_;
        }
    liveWait_.frame();
    if (seeds.empty()) return;
    BufferUpload::Waited waited(upload_);
    const auto started = std::chrono::steady_clock::now();
    constexpr size_t kShadeSlice = 16384; // (as shadePending)
    for (size_t at = 0; at < seeds.size(); at += kShadeSlice)
        shadeSeeds(mesh, std::span<const uint32_t>(seeds).subspan(at, std::min(kShadeSlice, seeds.size() - at)), nullptr);
    const double step = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count(), ms = step - waited.take();
    livePrice_.learn(ms, seeds.size(), seeds.size() * samples_);
    liveWait_.cost(ms, step, seeds.size() * samples_);
}

// The sweep after a range widen: the next patches in order, as many as the rest budget holds (each with its ring's cost, as
// shadePending), a tenth of the frame's shading time while the view moves.
void MicroRenderer::sweepShading(const Mesh& mesh, bool viewMoving) {
    const size_t S = mesh.micro->samples;
    const size_t budget = microShadeBudget(currentTierConfig(), false, viewMoving, shadeNsPerPoint_, S * 3);
    const size_t take = std::min<size_t>(sweepEnd_ - sweepNext_, budget ? std::max<size_t>(1, budget / (S * 3)) : sweepEnd_ - sweepNext_);
    std::vector<uint32_t> seeds(take);
    for (size_t i = 0; i < take; ++i) seeds[i] = sweepNext_ + uint32_t(i);
    sweepNext_ += uint32_t(take);
    if (sweepNext_ >= sweepEnd_) sweepNext_ = sweepEnd_ = 0;
    const auto started = std::chrono::steady_clock::now();
    constexpr size_t kShadeSlice = 16384; // (as shadePending)
    size_t shaded = 0;
    for (size_t at = 0; at < seeds.size(); at += kShadeSlice)
        shaded += shadeSeeds(mesh, std::span<const uint32_t>(seeds).subspan(at, std::min(kShadeSlice, seeds.size() - at)), nullptr);
    if (shaded) {
        const double ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - started).count() / double(shaded * S);
        shadeNsPerPoint_ = shadeNsPerPoint_ > 0.0 ? shadeNsPerPoint_ * 0.7 + ns * 0.3 : ns;
    }
    if (sweepNext_ == sweepEnd_ && staging_.capacity() > kShadeSlice * S * 4 * 2) std::vector<uint8_t>().swap(staging_); // (as shadePending)
}

// Shades `seeds` (sorted) alone and sends them; `outer` gets their neighbours to write later. Returns how many.
size_t MicroRenderer::shadeSeeds(const Mesh& mesh, std::span<const uint32_t> seeds, std::vector<uint32_t>* outer) {
    const MicroMesh& mm = *mesh.micro;
    const size_t S = mm.samples;
    std::vector<uint32_t> sorted;
    if (stageIndex_.size() != mm.baseTriangles) stageIndex_.assign(mm.baseTriangles, 0);
    shader_.shade(mesh, seeds, false, written_, [&](uint32_t t) -> uint32_t* {
        return reinterpret_cast<uint32_t*>(staging_.data()) + size_t(stageIndex_[t]) * S;
    }, [&](std::span<const uint32_t> tris) {
        sorted.assign(tris.begin(), tris.end());
        std::sort(sorted.begin(), sorted.end(), [&](uint32_t a, uint32_t b) { return slotOf_[a] < slotOf_[b]; });
        for (size_t i = 0; i < sorted.size(); ++i) stageIndex_[sorted[i]] = uint32_t(i);
        staging_.resize(sorted.size() * S * 4);
    }, false, outer);
    if (!sorted.empty()) upload_.stage(staging_.data(), sorted.size() * S * 4);
    for (size_t i = 0; i < sorted.size();) {
        const uint32_t s0 = slotOf_[sorted[i]], chunk = s0 / chunkSlots_;
        size_t j = i + 1;
        while (j < sorted.size() && slotOf_[sorted[j]] == slotOf_[sorted[j - 1]] + 1 && slotOf_[sorted[j]] / chunkSlots_ == chunk) ++j;
        const Chunk& c = chunks_[chunk];
        upload_.copy(c.shade, i * S * 4, size_t(s0 - c.firstSlot) * S * 4, (j - i) * S * 4);
        i = j;
    }
    BufferUpload::done();
    for (uint32_t t : written_) { // (written whole and current: neither pending nor stale)
        const uint64_t bit = uint64_t(1) << (t & 63);
        uint64_t& w = pending_[t >> 6];
        if (w & bit) w &= ~bit, --pendingCount_;
        uint64_t& v = stale_[t >> 6];
        if (v & bit) v &= ~bit, --staleCount_;
    }
    return written_.size();
}

bool MicroRenderer::sync(Mesh& mesh) {
    MicroMesh& mm = *mesh.micro;
    // (tests: SF_MICRO_COUNT_SIDES=1 counts the dirty and the shaded patches by the mesh's side; any other value clears the counts)
    const char* countEnv = std::getenv("SF_MICRO_COUNT_SIDES");
    countSides = countEnv && countEnv[0] == '1';
    if (!countSides) sideDirty_[0] = sideDirty_[1] = sideShaded_[0] = sideShaded_[1] = 0;
    mm.ensureTopology(mesh);
    if (mm.dirtyBits.size() != (size_t(mm.baseTriangles) + 63) / 64) mm.dirtyBits.assign((size_t(mm.baseTriangles) + 63) / 64, 0);
    const bool baseMoved = mesh.dirtyBegin < mesh.dirtyEnd;
    const bool full = serial_ != mm.serial || baseTriangles_ != mm.baseTriangles || baseVertices_ != mm.baseVertices ||
                      level_ != mm.level || mesh.topologyDirty;
    for (int i = 0; i < 16 && gl::GetError() != GL_NO_ERROR; ++i) {
    }
    // A stroke's range widen that took its frame's budget (MicroMesh::resendLater, App::drainStrokeDabs) shows one frame
    // later: this frame the GPU keeps the old heights and step (the same surface), and the next re-sends them, placing no
    // dabs. #184: both in one frame were 0.7-1 s on a 2.6M base on the floor tier.
    if (!full && focus_ && mm.rescaled && mm.resendLater && !rescaleDeferred_) {
        rescaleDeferred_ = true;
        ++widenDeferrals_;
        return true;
    }
    rescaleDeferred_ = false;
    if (full) {
        serial_ = mm.serial;
        baseTriangles_ = mm.baseTriangles;
        baseVertices_ = mm.baseVertices;
        level_ = mm.level;
        n_ = mm.n;
        samples_ = mm.samples;
        // A mesh whose tables (two texels a triangle or vertex) fit neither a buffer texture nor a 2D texture of this GPU isn't drawn.
        const size_t tableTexels = 2 * std::max<size_t>(mm.baseTriangles, mesh.vertexCount());
        if (!TexelStore::fitsBuffer(tableTexels) && !TexelStore::fitsWide(tableTexels)) {
            SDL_Log("Micro level not drawn: %zu table texels are past this GPU's texture buffer and texture limits", tableTexels);
            return false;
        }
        buildLayout(mesh);
        uploadBase(mesh);
        if (focus_) {
            focus_->syncAll(mesh, *this);
        } else {
            uploadDispTiles(mesh, scratch_, true);
            if (tilePages_) tilePages_->sync(mesh, *this, scratch_, true);
            shadePending(mesh, true);
            sweepNext_ = sweepEnd_ = 0;
        }
    } else {
        if (mesh.facesDirty) uploadTris(mesh); // (face groups: the group colours)
        // The base cage moved (dual-scale Move, big brushes on a dense base, a transform, undo of any): the detail
        // rides along on the GPU (it is relative to the base); what changes is the base, the bounds and the shading
        // around moved vertices. Their triangles in a bitset (millions on a scan: no lists to sort).
        bool baseEverywhere = false;
        const size_t words = mm.dirtyBits.size();
        baseBits_.assign(words, 0);
        bool anyBase = false;
        if (baseMoved) {
            const uint32_t b0 = mesh.dirtyBegin, b1 = std::min<uint32_t>(mesh.dirtyEnd, uint32_t(mesh.vertexCount()));
            // ... and the runs of moved vertices to send: a scan's vertex order isn't spatial, so a small dab's few
            // thousand vertices can lie anywhere between the first and the last of 14M (Lucy: sending that span,
            // ~450 MB, was a 25 px stroke's slowest frames). Gaps shorter than kGap are sent with the run.
            constexpr uint32_t kGap = 64, kBlock = 1u << 14;
            std::atomic<size_t> moved{0};
            baseRuns_.assign((size_t(b1 - b0) + kBlock - 1) / kBlock, {});
            poolFor(size_t(b1 - b0), [&](size_t b, size_t e) {
                size_t count = 0;
                auto& runs = baseRuns_[b / kBlock];
                for (size_t i = b; i < e; ++i) {
                    const uint32_t v = b0 + uint32_t(i);
                    if (!mesh.vertexDirty(v)) continue;
                    ++count;
                    if (!runs.empty() && v - runs.back().second <= kGap) runs.back().second = v + 1;
                    else runs.push_back({v, v + 1});
                    for (uint32_t t : mesh.vertexTriangles(v))
                        AtomicRef<uint64_t>(baseBits_[t >> 6]).fetch_or(uint64_t(1) << (t & 63), std::memory_order_relaxed);
                }
                moved.fetch_add(count, std::memory_order_relaxed);
            }, kBlock);
            anyBase = moved.load() > 0;
            baseEverywhere = moved.load() * 4 > mesh.vertexCount();
            if (baseEverywhere) {
                uploadBase(mesh);
                bytes_ -= mesh.vertexCount() * 2 * sizeof(glm::vec4);
            } else if (anyBase) {
                std::vector<std::pair<uint32_t, uint32_t>> runs;
                for (const auto& block : baseRuns_) runs.insert(runs.end(), block.begin(), block.end());
                std::vector<size_t> at(runs.size() + 1, 0);
                for (size_t k = 0; k < runs.size(); ++k) at[k + 1] = at[k] + (runs[k].second - runs[k].first);
                std::vector<glm::vec4> part(at.back() * 2);
                poolFor(runs.size(), [&](size_t b, size_t e) {
                    for (size_t k = b; k < e; ++k)
                        for (uint32_t v = runs[k].first, o = 0; v < runs[k].second; ++v, ++o) {
                            part[(at[k] + o) * 2] = glm::vec4(mesh.positions[v], 1.0f);
                            part[(at[k] + o) * 2 + 1] = glm::vec4(mesh.normals[v], 0.0f);
                        }
                }, 64);
                if (wide_) {
                    for (size_t k = 0; k < runs.size(); ++k)
                        baseStore_.writeWide(size_t(runs[k].first) * 2, size_t(runs[k].second - runs[k].first) * 2, part.data() + at[k] * 2);
                } else {
                    upload_.stage(part.data(), part.size() * sizeof(glm::vec4));
                    for (size_t k = 0; k < runs.size(); ++k)
                        upload_.copy(baseStore_.buffer(), at[k] * 2 * sizeof(glm::vec4), size_t(runs[k].first) * 2 * sizeof(glm::vec4),
                                     (runs[k].second - runs[k].first) * 2 * sizeof(glm::vec4));
                    BufferUpload::done();
                }
            }
        }
        // This sync's triangles whose heights changed: their tiles go to the GPU (a moved base sends no heights).
        scratch_.clear();
        for (size_t w = 0; w < words; ++w)
            for (uint64_t bits = mm.dirtyBits[w]; bits; bits &= bits - 1) scratch_.push_back(uint32_t(w * 64 + size_t(std::countr_zero(bits))));
        if (focus_) {
            static const std::vector<uint64_t> none;
            if (mm.allDirty) focus_->syncAll(mesh, *this);
            else {
                if (mm.rescaled) focus_->resendHeights(mesh, *this); // (the same surface: then this sync's tiles as usual)
                focus_->cameraMoving = cameraMoving;
                // Undo, redo, a Move and a base moved by anything but a stroke (a transform, its undo) show whole on this frame.
                focus_->shadeAll = mm.shadeNow || mm.grabbing || (anyBase && !mm.stroking && !mm.strokeEnded);
                focus_->sync(mesh, *this, scratch_, anyBase ? baseBits_ : none, mm.stroking, viewMoving);
            }
        } else if (mm.allDirty || mm.rescaled) {
            uploadDispTiles(mesh, scratch_, true);
        } else if (!scratch_.empty()) {
            std::vector<uint32_t> slots(scratch_.size());
            for (size_t i = 0; i < scratch_.size(); ++i) slots[i] = slotOf_[scratch_[i]];
            uploadDispTiles(mesh, slots, false);
        }
        if (tilePages_) { // (before the shading below: it reuses scratch_)
            const bool relevel = tilePages_->pageLevel() != tilePageLevel(); // (drawAbove changed: pages at the new finest level)
            if (relevel) tilePages_->setup(baseTriangles_, tilePageLevel(), wide_);
            tilePages_->sync(mesh, *this, scratch_, relevel || mm.allDirty || mm.rescaled);
        }
        // Bounds: the clusters whose base moved in full, those whose heights alone changed by their range.
        if (!scratch_.empty() || anyBase) {
            std::vector<uint32_t> moved, heights;
            clusterSeen_.assign(bounds_.size(), 0);
            for (size_t w = 0; w < words; ++w)
                for (uint64_t bits = baseBits_[w]; bits; bits &= bits - 1) {
                    const uint32_t c = slotOf_[uint32_t(w * 64 + size_t(std::countr_zero(bits)))] >> clusterShift_;
                    if (clusterSeen_[c] != 1) clusterSeen_[c] = 1, moved.push_back(c);
                }
            for (uint32_t t : scratch_) {
                const uint32_t c = slotOf_[t] >> clusterShift_;
                if (!clusterSeen_[c]) clusterSeen_[c] = 2, heights.push_back(c);
            }
            if (!moved.empty()) updateClusterBounds(mesh, moved);
            if (!heights.empty()) updateClusterRanges(mesh, heights);
        }
        // Their shading follows within the frame's budget (moved base included: a stroke that moves a quarter of a
        // scan's base no longer re-shades all of it at once).
        if (anyBase && !focus_) // (MicroFocus shaded above)
            for (size_t w = 0; w < words; ++w)
                if (const uint64_t add = baseBits_[w] & ~pending_[w]) {
                    pending_[w] |= add;
                    pendingCount_ += size_t(std::popcount(add));
                }
        if (focus_) {
        } else if (mm.allDirty) {
            shadePending(mesh, true);
            sweepNext_ = sweepEnd_ = 0;
        } else {
            if (mm.rescaled) sweepNext_ = 0, sweepEnd_ = baseTriangles_; // (from the start again: all of it is a step off)
            for (uint32_t t : scratch_) {
                uint64_t& w = pending_[t >> 6];
                const uint64_t bit = uint64_t(1) << (t & 63);
                if (!(w & bit)) w |= bit, ++pendingCount_;
            }
            // TierConfig (microShadeBudget): the budget every sync, a quarter of it while a draft stroke runs; while a
            // stroke runs or the view moves, no more than strokeShadeMs of it (at least one patch and its ring), so a
            // slower CPU doesn't spend the frame the dabs or the orbit need on shading; the rest follows.
            shadeBudget = microShadeBudget(currentTierConfig(), mm.stroking, viewMoving, shadeNsPerPoint_, size_t(mm.samples) * 3);
            deferStale = mm.stroking;
            keepPace = mm.stroking && strokeShadeKeepsPace(currentTierConfig());
            // Undo, redo, a Move and a base moved by anything but a stroke show whole on this frame (#184; the same as
            // MicroFocus's shadeAll: a level without Focus Detail, Windows and macOS among them, caught up over frames).
            // When that is more than a frame can hold (undo of a big stroke on a dense base: 13 s at 450M, 21 s at 1.8 billion) they are
            // drawn live instead and shaded over the next frames.
            if (mm.shadeNow || mm.grabbing || (anyBase && !mm.stroking && !mm.strokeEnded)) {
                deferStale = false;
                if (tooMuchForAFrame(mm)) deferShading(mesh);
                else shadeBudget = 0;
            } else if (liveCount_ && (anyBase || mm.rescaled || !scratch_.empty())) { // (a stroke while clusters wait)
                if (!scratch_.empty() || mm.rescaled) sendGhosts(mesh, std::span<const int16_t>(mm.disp.data(), mm.disp.size()), samples_);
                sendCorners(mesh, mm.rescaled); // (a widened step: every value in steps is another)
            }
            if (liveCount_) {
                const bool smooth = mm.stroking || viewMoving;
                const double points = liveBudgetMs(smooth) * 1e6 / livePrice_.or_(20.0);
                livePatches_ = std::max(size_t(points / double(mm.samples)), (liveWait_.atLeast(smooth) + mm.samples - 1) / mm.samples);
                if (std::getenv("SF_SHADE_BUDGET_POINTS")) livePatches_ = std::max<size_t>(1, shadeBudget / (size_t(mm.samples) * 3)); // (tests)
                const size_t most = std::max(size_t(points), size_t(mm.samples) * 3);
                shadeBudget = shadeBudget ? std::min(shadeBudget, most) : most;
            }
            const auto before = std::chrono::steady_clock::now();
            if (pendingCount_ || staleCount_) shadePending(mesh, false);
            liveShadeMs_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - before).count();
            if (sweepNext_ < sweepEnd_ && !mm.stroking && !pendingCount_ && !staleCount_) sweepShading(mesh, viewMoving);
        }
    }
    if (!liveCount_ && !corners_.empty()) std::vector<uint32_t>().swap(corners_), cornerStore_.release();
    step_ = mm.step;
    mm.clearDirty();
    mesh.clearDirty();
    mesh.topologyDirty = false;
    mesh.facesDirty = false;
    bool oom = false;
    for (int i = 0; i < 16; ++i) {
        const GLenum e = gl::GetError();
        if (e == GL_NO_ERROR) break;
        oom = oom || e == GL_OUT_OF_MEMORY;
    }
    return !oom;
}

size_t MicroRenderer::draw(GLuint program, GLuint liveProgram, const CullView& cullIn, const glm::mat4& proj, const glm::vec4& viewport, size_t budget,
                           float targetPx) {
    if (chunks_.empty() || bounds_.empty()) return 0;
    const uint32_t clusters = uint32_t(bounds_.size()), size = 1u << clusterShift_;
    CullView cull = cullIn;
    // Clusters facing away can go when the mesh is closed and the eye is outside it.
    const glm::vec3 grow(box_.extent() * 0.1f);
    const bool eyeInside = glm::all(glm::greaterThanEqual(cull.eye, box_.min - grow)) && glm::all(glm::lessThanEqual(cull.eye, box_.max + grow));
    cull.backfaces = closed_ && !eyeInside && !cull.ortho;
    want_.resize(clusters);
    const int maxDraw = maxDrawLevel(); // (drawAbove may have changed since the sync)
    ensurePatches(maxDraw);
    std::vector<uint8_t>& visible = visible_;
    visible.resize(clusters);
    const float h = std::max(viewport.w, 1.0f);
    const bool ortho = proj[3][3] == 1.0f;
    const float scale = h * proj[1][1] * 0.5f;
    std::vector<float> pxEdge(clusters);
    for (uint32_t c = 0; c < clusters; ++c) {
        const ClusterBounds& b = bounds_[c];
        visible[c] = insideFrustum(cull, b) && !facingAway(cull, b);
        const float dist = ortho ? 1.0f : std::max(glm::distance(cull.eye, b.center) - b.radius, std::max(cull.nearDistance, 1e-6f));
        pxEdge[c] = clusterEdge_[c] * scale / dist; // a base edge in pixels
    }
    auto choose = [&](float target) {
        size_t total = 0;
        for (uint32_t c = 0; c < clusters; ++c) {
            const float ratio = pxEdge[c] / target;
            int l = ratio <= 1.0f ? 0 : int(std::ceil(std::log2(ratio)));
            l = std::clamp(l, 0, maxDraw);
            want_[c] = int8_t(l);
            if (visible[c]) total += size_t(std::min(size, baseTriangles_ - (c << clusterShift_))) << (2 * l);
        }
        return total;
    };
    float target = std::max(targetPx, 0.25f);
    size_t total = choose(target);
    for (int it = 0; it < 24 && budget && total > budget; ++it) total = choose(target *= 1.4142f);
    lastTargetPx = target;
    if (static const bool dbg = std::getenv("SF_MICRO_DRAW_DEBUG") != nullptr; dbg) { // (research: the levels chosen this frame)
        int hist[kMaxDrawLevel + 1] = {};
        for (uint32_t c = 0; c < clusters; ++c)
            if (visible[c]) ++hist[want_[c]];
        const char* ev = std::getenv("SF_TIER_MICRO_DRAW_ABOVE");
        std::fprintf(stderr, "micro draw: stored %d drawAbove %d (tier %d, env %s) maxDraw %d target %.2f px total %zu budget %zu levels:", level_, drawAbove,
                     currentTierConfig().budgets.microDrawAbove, ev ? ev : "-", maxDraw, double(target), total, budget);
        for (int l = 0; l <= kMaxDrawLevel; ++l)
            if (hist[l]) std::fprintf(stderr, " L%d=%d", l, hist[l]);
        std::fprintf(stderr, "\n");
    }
    if (live_.size() != clusters) live_.assign(clusters, 0), liveCount_ = 0;
    if (liveCount_) // (nothing above the stored level: that reads the stored normals, posBase)
        for (uint32_t c = 0; c < clusters; ++c)
            if (live_[c]) want_[c] = int8_t(std::min(int(want_[c]), level_));
    for (uint32_t c = 0; c < clusters; ++c) levels_[c] = uint32_t(want_[c]);
    if (wide_) levelStore_.writeWide(0, levels_.size(), levels_.data());
    else upload_.write(levelStore_.buffer(), 0, levels_.data(), levels_.size() * 4);

    const auto enter = [&](GLuint program, Uniforms& u) {
        gl::UseProgram(program);
        if (u.program != program) {
            u.program = program;
            auto at = [&](const char* name) { return gl::GetUniformLocation(program, name); };
            u.slotBase = at("uSlotBase");
            u.chunkSlot = at("uChunkSlot");
            u.level = at("uLevel");
            u.stored = at("uStored");
            u.n = at("uN");
            u.samples = at("uSamples");
            u.step = at("uStep");
            u.unrolled = at("uUnrolled");
            u.corners = at("uCorners");
            u.clusterShift = at("uClusterShift");
            u.chunkSlots = at("uChunkSlots");
            u.ghosts = at("uGhosts");
            gl::Uniform1i(at("uGhost"), 16);
            gl::Uniform1i(at("uGhost2D"), 16);
            u.ghostWide = at("uGhost2D") >= 0;
            gl::Uniform1i(at("uCorner"), 17);
            gl::Uniform1i(at("uTris"), 8);
            gl::Uniform1i(at("uBase"), 9);
            gl::Uniform1i(at("uDisp"), 10);
            gl::Uniform1i(at("uLevels"), 11);
            gl::Uniform1i(at("uShade"), 12);
            // (always set: samplers of another type left on unit 0 make draws fail on some drivers)
            gl::Uniform1i(at("uPages"), 13);
            gl::Uniform1i(at("uPool"), 14);
            gl::Uniform1i(at("uPoolShade"), 15);
            gl::Uniform1i(at("uTilePages"), 13); // (the plain program's: Adaptive Detail tiles)
            gl::Uniform1i(at("uTilePool"), 14);
            gl::Uniform1i(at("uTileSlope"), 15);
        }
        gl::Uniform1i(u.clusterShift, int(clusterShift_));
        const bool ghosts = liveCount_ && ghostStore_ && !tryNoGhosts && u.ghostWide == ghostStore_.wide(); // (the table as this program reads it, or none)
        gl::Uniform1i(u.ghosts, ghosts ? int(ghosts_.size()) : 0);
        if (program == liveProgram) ghostWay_ = ghosts ? int(u.ghostWide) : -1;
        gl::Uniform1i(u.n, int(n_));
        gl::Uniform1i(u.stored, level_);
        gl::Uniform1i(u.samples, int(samples_));
        gl::Uniform1f(u.step, step_);
        if (focus_) focus_->bind(program, visible, want_);
        if (tilePages_) tilePages_->bind(program, visible, want_, maxDraw);
    };
    ghostWay_ = -1;
    if (liveProgram) enter(liveProgram, liveU_);
    enter(program, u_);
    if (liveCount_ && ghostStore_) {
        gl::ActiveTexture(kUnitGhost);
        ghostStore_.bind();
    }
    if (liveCount_) {
        gl::ActiveTexture(kUnitCorner);
        cornerStore_.bind();
    }
    gl::ActiveTexture(kUnitTris);
    triStore_.bind();
    gl::ActiveTexture(kUnitBase);
    baseStore_.bind();
    gl::ActiveTexture(kUnitLevels);
    levelStore_.bind();
    if (closed_) gl::Enable(GL_CULL_FACE);
    size_t drawn = 0;
    int boundChunk = -1;
    int unrolledLevel = -2; // the patch uCorners holds (-1: instanced draws)
    // (in the clusters' order all the same, from one program to the other and back: what is drawn over what stays as it was)
    Uniforms* u = &u_;
    const auto turnTo = [&](Uniforms& next) {
        if (u == &next) return;
        u = &next, boundChunk = -1, unrolledLevel = -2;
        gl::UseProgram(next.program);
    };
    for (uint32_t c = 0; c < clusters;) {
        if (!visible[c]) {
            ++c;
            continue;
        }
        const int l = want_[c];
        const uint32_t chunk = (c << clusterShift_) / chunkSlots_;
        uint32_t e = c + 1;
        while (e < clusters && visible[e] && want_[e] == l && live_[e] == live_[c] && (e << clusterShift_) / chunkSlots_ == chunk) ++e;
        const uint32_t s0 = c << clusterShift_, s1 = std::min(baseTriangles_, e << clusterShift_);
        turnTo(liveProgram && live_[c] ? liveU_ : u_);
        if (int(chunk) != boundChunk) {
            boundChunk = int(chunk);
            gl::ActiveTexture(kUnitDisp);
            gl::BindTexture(GL_TEXTURE_BUFFER, chunks_[chunk].dispTex);
            gl::ActiveTexture(kUnitShade);
            gl::BindTexture(GL_TEXTURE_BUFFER, chunks_[chunk].shadeTex);
            gl::Uniform1i(u->chunkSlot, int(chunks_[chunk].firstSlot));
            gl::Uniform1i(u->chunkSlots, int(chunks_[chunk].slots));
        }
        gl::Uniform1i(u->level, l);
        gl::Uniform1i(u->slotBase, int(s0));
        const Patch& p = patches_[size_t(l)];
        if (l <= kUnrolledLevels) {
            if (!emptyVao_) gl::GenVertexArrays(1, &emptyVao_);
            if (l != unrolledLevel) {
                gl::Uniform1i(u->unrolled, GLsizei(p.corners.size()));
                gl::Uniform1iv(u->corners, GLsizei(p.corners.size()), p.corners.data());
                unrolledLevel = l;
            }
            gl::BindVertexArray(emptyVao_);
            gl::DrawArrays(GL_TRIANGLES, 0, GLsizei(size_t(s1 - s0) * p.corners.size()));
        } else {
            if (unrolledLevel != -1) gl::Uniform1i(u->unrolled, 0), unrolledLevel = -1;
            gl::BindVertexArray(p.vao);
            gl::DrawElementsInstanced(GL_TRIANGLES, p.indices, GL_UNSIGNED_SHORT, nullptr, GLsizei(s1 - s0));
        }
        drawn += size_t(s1 - s0) << (2 * l);
        c = e;
    }
    if (liveProgram && !liveCount_ && clusters) { // (made ready: its matrix lets nothing show; both ways a patch is drawn)
        turnTo(liveU_);
        gl::Uniform1i(u->slotBase, 0), gl::Uniform1i(u->chunkSlot, 0), gl::Uniform1i(u->chunkSlots, int(chunks_[0].slots));
        for (const int l : {std::min(kUnrolledLevels, maxDraw), maxDraw}) {
            const Patch& p = patches_[size_t(l)];
            const bool unrolled = l <= kUnrolledLevels;
            gl::Uniform1i(u->level, l);
            gl::Uniform1i(u->unrolled, unrolled ? GLsizei(p.corners.size()) : 0);
            if (unrolled) gl::Uniform1iv(u->corners, GLsizei(p.corners.size()), p.corners.data());
            if (unrolled && !emptyVao_) gl::GenVertexArrays(1, &emptyVao_);
            gl::BindVertexArray(unrolled ? emptyVao_ : p.vao);
            if (unrolled) gl::DrawArrays(GL_TRIANGLES, 0, 3);
            else gl::DrawElementsInstanced(GL_TRIANGLES, 3, GL_UNSIGNED_SHORT, nullptr, 1);
        }
    }
    turnTo(u_);
    gl::Disable(GL_CULL_FACE);
    gl::BindVertexArray(0);
    if (focus_) MicroFocus::unbind();
    if (tilePages_) MicroTilePages::unbind();
    for (GLenum unit : {kUnitTris, kUnitBase, kUnitDisp, kUnitLevels, kUnitShade, kUnitGhost, kUnitCorner}) {
        gl::ActiveTexture(unit);
        gl::BindTexture(GL_TEXTURE_BUFFER, 0);
        gl::BindTexture(GL_TEXTURE_2D, 0);
    }
    gl::ActiveTexture(GL_TEXTURE0);
    return drawn;
}

} // namespace sf
