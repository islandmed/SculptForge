// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "render/CardShader.h"
#include "render/DabShader.h"
#include "render/Renderer.h"
#include "core/FrameSpans.h"
#include "render/MicroRenderer.h"

#include "core/LitMaterial.h"
#include "core/LitSphere.h"
#include "core/Tangents.h"
#include "core/Texture.h"
#include "core/TextureChannels.h"
#include "core/ThreadPool.h"
#include "core/HardwareProfile.h"
#include "core/TierConfig.h"
#include "core/UploadOrder.h"

#include <SDL3/SDL_log.h>

#include <glm/gtc/packing.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <climits>
#include <new>
#include <atomic>
#include <bit>
#include <cctype>
#include <chrono>
#include <cmath>
#include <thread>
#include <unordered_map>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <utility>
#include <vector>

namespace sf {

namespace {

static_assert(PlaneKernel::kStartDeep == 0.6f, "written out below: change both");

// Strokes painted on the picture that the mesh does not have yet (core/ScreenSculptWait.cpp): a view that is not the picture's own moves
// the mesh's points as laying them will. The rule is ScreenSculpt::waitedMove, line by line: keep the two in step.
const char* kWaitSH = R"(
uniform bool uWaiting;
uniform samplerBuffer uWait;
void waitedMove(inout vec3 at, inout vec3 normal) {
    vec4 h0 = texelFetch(uWait, 0), h1 = texelFetch(uWait, 1);
    vec3 c = (at - h0.xyz) / h0.w;
    if (!(c.x >= 0.0 && c.y >= 0.0 && c.z >= 0.0 && c.x < h1.x && c.y < h1.y && c.z < h1.z)) return;
    ivec3 i = ivec3(c);
    vec4 cell = texelFetch(uWait, int(h1.w) + (i.z * int(h1.y) + i.y) * int(h1.x) + i.x);
    int count = int(cell.y), list = int(texelFetch(uWait, 2).x);
    if (count == 0) return;
    // The normal goes along as two directions on the surface, each carried by the moves.
    vec3 t1 = normalize(abs(normal.x) < 0.9 ? cross(normal, vec3(1.0, 0.0, 0.0)) : cross(normal, vec3(0.0, 1.0, 0.0))), t2 = cross(normal, t1);
    vec3 from = at, f1 = t1, f2 = t2, was = at, w1 = t1, w2 = t2;
    bool kept = false; // Clay's memory: from, f1, f2 are the place and directions as a dab of the stroke first found the point far below its plane
    float stroke = -1.0;
    int last = -2;
    bool moved = false;
    for (int k = 0; k < count; ++k) {
        int item = int(cell.x) + k, here = int(texelFetch(uWait, list + (item >> 2))[item & 3]), dab = 3 + 5 * here;
        vec4 e = texelFetch(uWait, dab + 4);
        float number = floor(e.y / 16.0); // the stroke's
        e.y -= 16.0 * number;
        if (number != stroke) stroke = number, kept = false;
        bool after = last == here - 1; // (its own dab may not reach this cell)
        last = here;
        vec4 a = texelFetch(uWait, dab), b = texelFetch(uWait, dab + 1), p = texelFetch(uWait, dab + 2), s = texelFetch(uWait, dab + 3);
        bool second = e.y >= 8.0 && after; // (an image goes from where its own dab went from)
        vec3 base = second ? was : at, b1 = second ? w1 : t1, b2 = second ? w2 : t2;
        if (!kept && p.w != 0.0 && e.w > 0.0 && e.z != 0.0 && dot(base - a.xyz, base - a.xyz) < a.w * a.w && abs(dot(base - p.xyz, b.xyz)) > 0.6 * a.w)
            from = base, f1 = b1, f2 = b2, kept = true;
        if (dabNext(at, t1, t2, was, w1, w2, after, kept ? from : base, kept ? f1 : b1, kept ? f2 : b2, a, b, p, s, e)) moved = true;
    }
    vec3 now = cross(t1, t2);
    if (moved && dot(now, now) > 1e-20) normal = normalize(now);
}
)";

// Mesh vertices are PackedVertex (render/Clusters.h): the position on the slot's grid (21 bits per axis in two
// words), an octahedral normal and the (companded) curvature in a third. Decoded here exactly as Clusters.cpp does.
// Compiled per feature set: PAINT (vertex paint colour and mask attributes), PRIM (per-triangle data: the first
// drawn triangle of the vertex's cluster, from a per-block table indexed by gl_VertexID, or uPrimBase when the
// clusters are drawn one by one), TEXTURED and NORMALMAP (with a geometry shader, below), and FLAT (flat
// shading: the view-space position goes along, so the fragment shader takes each triangle's own normal from it).
const char* kMeshVS = R"(
layout(location = 0) in uvec2 aPos;
layout(location = 1) in uint aNormal;
#ifdef PAINT
layout(location = 2) in vec4 aColor; // vertex paint, gamma 2.2 encoded (constant white when the mesh has none)
layout(location = 3) in float aMask; // constant 0 when the mesh has no mask
out vec4 vPaint;                     // linear colour, mask
#endif
uniform mat4 uView;
uniform mat3 uNormalFix; // normals of a Part drawn by a stretching matrix (Renderer::drawItem); identity otherwise
uniform mat4 uProj;
uniform vec3 uGridOrigin;
uniform float uGridStep;
#ifdef PRIM
uniform usamplerBuffer uClusterPrims;
uniform int uPrimBase; // >= 0: this cluster's first drawn triangle (clusters drawn one by one)
flat out int vPrimBase;
#if !defined(TEXTURED) && !defined(MICRO)
layout(location = 4) in uint aGroup; // a coarse level's cell: its face group (the coarse draw sets uCoarseGroups)
uniform int uCoarseGroups;
flat out int vGroupId;
#endif
#endif
out vec4 vNormalCurv; // view-space normal, curvature
#ifdef FLAT
out vec3 vViewPos;
#endif
vec3 decodeNormal(uint a) {
    vec2 e = vec2(float(int(a & 2047u) - 1024), float(int((a >> 11) & 2047u) - 1024)) / 1023.0;
    vec3 n = vec3(e, 1.0 - abs(e.x) - abs(e.y));
    float t = max(-n.z, 0.0);
    n.x += n.x >= 0.0 ? -t : t;
    n.y += n.y >= 0.0 ? -t : t;
    return normalize(n);
}
#ifdef GHOST
// The predictive stroke preview (render/Ghost.h): the dabs the solver hasn't placed yet move the vertices as the
// brush would. Keep in step with sf::ghostMove (Ghost.cpp).
uniform vec4 uGhostA[64];    // centre, radius
uniform vec4 uGhostB[64];    // area normal, strength x pressure
uniform vec4 uGhostC[64];    // area centre, weight
uniform vec4 uGhostD[64];    // Clay Block: the square tip's top edge (0: round)
uniform int uGhostGroups;    // runs of dabs (one per mirror), each with a sphere holding its dabs
uniform vec4 uGhostBound[8];
uniform ivec2 uGhostRange[8]; // [first, end) of each run
uniform ivec2 uGhostKind;    // kernel (sf::GhostKind), inverted
uniform float uGhostFocal;
uniform float uGhostEdge;    // the mesh's edge length under the brush (the cavity term's scale)
// A Move drag from the grab's own weights (core/GrabField.h, render/GrabWeights.h; in step with unpackGrabEntry, grabFieldNormal). aGrab, uGrabWords: CardShader.cpp.
uniform int uGhostWeights;
void grabMove(inout vec3 x, inout vec3 n) {
    uint count = aGrab & 63u, first = aGrab >> 6;
    if (count == 0u) return;
    mat3 F = mat3(1.0); // what the drag does to the surface here; a normal goes through its cofactors
    for (uint i = first; i < first + count; ++i) {
        uvec2 e = texelFetch(uGrabWords, ivec2(int(i & 4095u), int(i >> 12)), 0).rg;
        vec3 d = uGhostB[int((e.x >> 20) & 255u)].xyz;
        x += d * (float(e.x & 0xFFFFFu) / 1048575.0);
        uint size = (e.x >> 28) | ((e.y >> 22) << 4);
        if (size == 0u) continue;
        vec3 slope = decodeNormal(e.y) * (exp2(-10.0 + float(size - 1u) * (20.0 / 16382.0)) / uGhostA[0].w);
        F += outerProduct(d, slope);
    }
    vec3 m = cross(F[1], F[2]) * n.x + cross(F[2], F[0]) * n.y + cross(F[0], F[1]) * n.z;
    float len = length(m);
    if (len > 1e-12) n = m / len;
}
uniform vec4 uGrabHow;
#define GRAB_AT(i) uGhostA[i].xyz
#define GRAB_BY(i) uGhostB[i].xyz
// Such a drag from the falloff's formula: a big grab that nothing else shapes (core/GrabField.h grabFormula: in step with it). GRAB_AT(i):
// copy i's centre; GRAB_BY(i): its drag; how: the copies, the radius, the falloff's exponent, the grab's strength.
vec4 grabFalloff(vec3 o, vec4 how) {
    float d = length(o), u = clamp(1.0 - d / how.y, 0.0, 1.0);
    if (u <= 0.0) return vec4(0.0);
    float t = how.z == 1.0 ? u : pow(u, how.z);
    return vec4(d > 0.0 ? o * (-6.0 * t * (1.0 - t) * (how.z * t / u) / (d * how.y)) : vec3(0.0), t * t * (3.0 - 2.0 * t));
}
void grabFormula(inout vec3 x, inout vec3 n, vec4 how) {
    int copies = int(how.x);
    vec3 start = x;
    float most = 0.0, sum = 0.0;
    for (int i = 0; i < copies; ++i) most = max(most, grabFalloff(start - GRAB_AT(i), how).w);
    if (most <= 0.0) return;
    vec3 rise = vec3(0.0);
    for (int i = 0; i < copies; ++i) {
        vec4 f = grabFalloff(start - GRAB_AT(i), how);
        float q = f.w / most;
        sum += q * q * q * q;
        rise += f.xyz * (q * q * q);
    }
    mat3 F = mat3(1.0);
    for (int i = 0; i < copies; ++i) {
        vec4 f = grabFalloff(start - GRAB_AT(i), how);
        if (f.w <= 0.0) continue;
        float q = f.w / most, share = q * q * q * q / sum;
        vec3 g = (f.xyz * 5.0 - rise * (4.0 * f.w / (most * sum))) * (how.w * share);
        x += GRAB_BY(i) * (how.w * f.w * share);
        F += outerProduct(GRAB_BY(i), g - n * dot(g, n));
    }
    vec3 m = cross(F[1], F[2]) * n.x + cross(F[2], F[0]) * n.y + cross(F[0], F[1]) * n.z;
    float len = length(m);
    if (len > 1e-12) n = m / len;
}
vec3 ghostStart;             // the vertex as uploaded (Live Move measures its falloff there)
// The falloff and its first two derivatives in the distance (brushFalloff with Falloff).
vec3 ghostFalloff(float d, float r) {
    float u = clamp(1.0 - d / r, 0.0, 1.0);
    if (u <= 0.0) return vec3(0.0);
    if (uGhostFocal == 0.0) // (the plain smoothstep: t = u)
        return vec3(u * u * (3.0 - 2.0 * u), -6.0 * u * (1.0 - u) / r, (6.0 - 12.0 * u) / (r * r));
    float k = exp2(2.0 * clamp(uGhostFocal, -1.0, 1.0));
    float t = pow(u, k), dt = -k * t / (u * r), ddt = k * (k - 1.0) * t / (u * u * r * r);
    return vec3(t * t * (3.0 - 2.0 * t), 6.0 * t * (1.0 - t) * dt, (6.0 - 12.0 * t) * dt * dt + 6.0 * t * (1.0 - t) * ddt);
}
vec3 onPlane(vec3 v, vec3 n) { return v - n * dot(v, n); }
// How far a Clay / Clay Block dab pulls (sf::clayPull, core/Sculpt.h): all the way from Intensity 0.5 up, less below.
float clayPull(float s) { return s >= 0.5 ? 1.0 : 2.0 * max(s, 0.0); }
// Moves x as the dabs [first, end) would, and follows what the moves do to the surface seen as a height field
// over the vertex's tangent plane (normal n): the height's gradient g (in that plane) and its Laplacian lap
// (forward differentiation of each kernel's height change; lateral moves don't count). The shading normal is
// then n - g, and the cavity term changes by the edge length over four times lap (curvatureAt).
vec3 ghostMove(vec3 x, vec3 n, int first, int end, inout vec3 g, inout float lap) {
    float sgn = uGhostKind.y != 0 ? -1.0 : 1.0;
    int kind = uGhostKind.x;
    float share4 = 0.0;
    if (kind == 10) { // Live Move: the copies' falloffs at the grab's start (each takes f^4 / sum f^4, Sculptor::beginGrab)
        for (int j = 0; j < uGhostRange[uGhostGroups - 1].y; ++j) {
            float f = ghostFalloff(length(ghostStart - uGhostA[j].xyz), uGhostA[j].w).x;
            share4 += f * f * f * f;
        }
    }
    for (int i = first; i < end; ++i) {
        vec3 c = uGhostA[i].xyz;
        float r = uGhostA[i].w;
        float dist = length((kind == 10 ? ghostStart : x) - c);
        if (dist >= (kind == 4 ? 1.3 * r : r)) continue; // (Clay Block's square corners reach 1.3 radii)
        float w = uGhostC[i].w;
        vec3 F = ghostFalloff(dist, r) * w; // f, f', f'' in the distance
        float f = F.x;
        float s = uGhostB[i].w;
        vec3 an = uGhostB[i].xyz;
        vec3 ac = uGhostC[i].xyz;
        vec3 radial = onPlane(x - c, n);
        float rl = length(radial);
        radial = rl > 1e-12 ? radial / rl : vec3(0.0);
        float inv = 1.0 / max(dist, r * 1e-3);
        float cn = dot(an, n);              // the kernel moves along an: the height changes by cn per unit
        vec3 dh = onPlane(an, n) + cn * g;  // gradient of dot(x, an) over the surface
        float radialLap = F.z + F.y * inv;  // Laplacian of f
        if (kind == 1 || kind == 2) {       // Standard (along the area normal), Inflate (along the vertex's)
            float a = sgn * s * r * (kind == 1 ? 0.06 : 0.05);
            float k = kind == 1 ? cn : 1.0;
            x += (kind == 1 ? an : n) * (a * f);
            g += radial * (k * a * F.y);
            lap += k * a * radialLap;
        } else if (kind == 3 || kind == 4) { // Clay, Clay Block: everything below a plane pulled up to it
            float standoff = r * (kind == 3 ? 0.05 : 0.08) * s, lift = standoff, pull = clayPull(s);
            if (kind == 3) { // (PlaneKernel::clayPlaneAt: the plane reaches the cursor, the pull shrinks by how much higher that is)
                lift = max(standoff, sgn * dot(c - ac, an));
                if (lift > 1e-12) pull *= standoff / lift;
            }
            float h = dot(x - (ac + an * (sgn * lift)), an);
            if (sgn * h < 0.0) {
                vec3 W = F * pull; // the pull's profile and its derivatives
                if (kind == 4) {
                    // (the round tip, its edge measured in the brush's plane, the corners in space: Ghost.cpp)
                    float lat = length(onPlane(x - c, an));
                    vec3 tipUp = onPlane(uGhostD[i].xyz, an);
                    if (dot(tipUp, tipUp) > 1e-12) {
                        tipUp = normalize(tipUp);
                        lat = max(abs(dot(x - c, tipUp)), abs(dot(x - c, cross(tipUp, an))));
                    }
                    float e = clamp((1.0 - lat / r) / 0.35, 0.0, 1.0), de = e > 0.0 && e < 1.0 ? -1.0 / (0.35 * r) : 0.0;
                    float corner = clamp((1.3 - dist / r) / 0.3, 0.0, 1.0);
                    W = vec3(e * e * (3.0 - 2.0 * e), 6.0 * e * (1.0 - e) * de, (6.0 - 12.0 * e) * de * de) * (w * pull * corner);
                }
                x -= an * (h * W.x);
                lap -= cn * (2.0 * W.y * dot(radial, dh) + W.x * cn * lap + h * (W.z + W.y * inv));
                g -= cn * (W.x * dh + h * W.y * radial);
            }
        } else if (kind == 5) { // Flatten
            float m = s * (uGhostKind.y != 0 ? -0.5 : 1.0);
            float h = dot(x - ac, an);
            x -= an * (h * m * f);
            lap -= cn * m * (2.0 * F.y * dot(radial, dh) + f * cn * lap + h * radialLap);
            g -= cn * m * (f * dh + h * F.y * radial);
        } else if (kind == 6) { // Crease: a valley of f^2, the sides pinched in
            float a = -sgn * s * r * 0.05;
            x += an * (a * f * f) + onPlane(c - x, an) * (0.25 * s * f);
            g += radial * (cn * a * 2.0 * f * F.y);
            lap += cn * a * (2.0 * (F.y * F.y + f * F.z) + 2.0 * f * F.y * inv);
        } else if (kind == 7) { // Pinch: sideways only
            x += onPlane(c - x, an) * (sgn * 0.2 * s * f);
        } else if (kind == 8) { // Sharp Crease: f^4, the sides pinched in
            float a = -sgn * s * r * 0.08;
            float f3 = f * f * f;
            x += an * (a * f3 * f) + onPlane(c - x, an) * (0.3 * s * f);
            g += radial * (cn * a * 4.0 * f3 * F.y);
            lap += cn * a * (12.0 * f * f * F.y * F.y + 4.0 * f3 * F.z + 4.0 * f3 * F.y * inv);
        } else if (kind == 10) { // Live Move: x0 + d w(x0) (dist from x0), normals by the inverse transpose
            float q = f * f * f * f / max(share4, 1e-30); // (the mirrors' share here; its slope in the distance is left out)
            f *= q;
            F.y *= q;
            vec3 gw = (ghostStart - c) * (s * F.y * inv);
            x += an * (s * f);
            g += gw * (cn / max(1.0 + dot(gw, an), 1e-3));
            lap += cn * s * radialLap; // (the height change along the normal, as Standard's)
        } else if (kind == 9) { // Trim: what sticks out above a plane cut off
            float h = dot(x - (ac - an * (sgn * r * 0.02 * s)), an);
            if (sgn * h > 0.0) {
                float gain = s < 0.5 ? 2.0 * s : 0.5 + s; // (trimGain, core/SculptKernel.h)
                float q = sqrt(max(f, 0.0)) * gain;
                float m = min(1.0, q), dm = q < 1.0 && f > 1e-6 ? gain * F.y / (2.0 * sqrt(f)) : 0.0;
                x -= an * (h * m);
                lap -= cn * (2.0 * dm * dot(radial, dh) + m * cn * lap + h * dm * inv);
                g -= cn * (m * dh + h * dm * radial);
            }
        }
    }
    return x;
}
#endif
void main() {
    uvec3 q = uvec3(aPos.x & 0x1FFFFFu, (aPos.x >> 21) | ((aPos.y & 0x3FFu) << 11), (aPos.y >> 10) & 0x1FFFFFu);
    vec3 world = uGridOrigin + vec3(q) * uGridStep;
    vec3 normal = decodeNormal(aNormal);
    float curvature = float(int(aNormal >> 22) - 512) / 511.0; // sign(c) sqrt(|c|), render/Clusters.h
    curvature *= abs(curvature);
#ifdef GHOST
    // The moved position, normal and cavity term (one evaluation per vertex, no extra varyings: a tiled GPU
    // writes every vertex's outputs to memory and reads them back).
    if (uWaiting) waitedMove(world, normal);
    ghostStart = world;
    if (uGhostWeights == 3) cardStart(world, normal), cardMove(world, normal);
    else if (uGhostWeights == 2) grabFormula(world, normal, uGrabHow);
    else if (uGhostWeights != 0) grabMove(world, normal);
    else for (int k = 0; k < uGhostGroups; ++k) {
        if (distance(uGhostKind.x == 10 ? ghostStart : world, uGhostBound[k].xyz) >= uGhostBound[k].w) continue;
        vec3 g = vec3(0.0);
        float lap = 0.0;
        world = ghostMove(world, normal, uGhostRange[k].x, uGhostRange[k].y, g, lap);
        normal = normalize(normal - g);
        curvature = clamp(curvature + 0.25 * uGhostEdge * lap, -1.0, 1.0);
    }
#endif
    vec4 p = uView * vec4(world, 1.0);
    vNormalCurv = vec4(mat3(uView) * (uNormalFix * normal), curvature);
#ifdef FLAT
    vViewPos = p.xyz;
#endif
#ifdef PAINT
    vPaint = vec4(pow(aColor.rgb, vec3(2.2)), aMask);
#endif
#ifdef PRIM
    vPrimBase = uPrimBase >= 0 ? uPrimBase : int(texelFetch(uClusterPrims, gl_VertexID >> 7).r);
#if !defined(TEXTURED) && !defined(MICRO)
    vGroupId = uCoarseGroups != 0 ? int(aGroup) : -1;
#endif
#endif
    gl_Position = uProj * p;
}
)";

// Texture painting (core/Texture.h): the same shading with the per-corner UVs of each drawn triangle
// fetched from a texture buffer by primitive id (the vertices are shared, the UVs are not). Only meshes
// with a texture use it, so sculpting plain meshes keeps the geometry-shader-free path.
// With NORMALMAP, a baked normal map preview (core/Bake.h): each corner's MikkTSpace tangent (xyz, bitangent
// sign in w) too, fetched like the UVs and turned into view space.
const char* kMeshGS = R"(
layout(triangles) in;
layout(triangle_strip, max_vertices = 3) out;
in vec4 vNormalCurv[];
#ifdef PAINT
in vec4 vPaint[];
#endif
#ifdef FLAT
in vec3 vViewPos[];
#endif
flat in int vPrimBase[];
uniform samplerBuffer uUvs; // RG32F, 3 corners per drawn triangle
uniform sampler2D uUvs2D;   // the same, as rows of uUvWidth texels, when the GPU's texture buffers are too small for the mesh
uniform int uUvWidth;       // 0: uUvs
#ifdef NORMALMAP
uniform samplerBuffer uTangents; // RGBA32F, 3 corners per drawn triangle
uniform mat4 uView;
uniform mat3 uNormalFix; // normals of a Part drawn by a stretching matrix (Renderer::drawItem); identity otherwise
#endif
out FragData {
    vec4 vNormalCurv;
#ifdef PAINT
    vec4 vPaint;
#endif
    vec2 vUv;
#ifdef NORMALMAP
    vec4 vTangent;
#endif
#ifdef FLAT
    vec3 vViewPos;
#endif
    flat int vPrimBase;
} o;
void main() {
    int prim = vPrimBase[0] + gl_PrimitiveIDIn;
    for (int i = 0; i < 3; ++i) {
        o.vNormalCurv = vNormalCurv[i];
#ifdef FLAT
        o.vViewPos = vViewPos[i];
#endif
#ifdef PAINT
        o.vPaint = vPaint[i];
#endif
        int corner = prim * 3 + i;
        o.vUv = uUvWidth == 0 ? texelFetch(uUvs, corner).xy : texelFetch(uUvs2D, ivec2(corner % uUvWidth, corner / uUvWidth), 0).xy;
#ifdef NORMALMAP
        vec4 t = texelFetch(uTangents, prim * 3 + i);
        o.vTangent = vec4(mat3(uView) * (uNormalFix * t.xyz), t.w);
#endif
        o.vPrimBase = vPrimBase[0];
        gl_PrimitiveID = gl_PrimitiveIDIn;
        gl_Position = gl_in[i].gl_Position;
        EmitVertex();
    }
    EndPrimitive();
}
)";

// Studio "clay" shading: wrapped key light, cool fill, rim, soft spec, and curvature-based
// cavity/ridge shading so sculpted detail reads at a glance. The view direction comes from the pixel's
// position (uViewport, uProjScale) rather than an interpolated position, which saves the vertices a varying.
const char* kMeshFS = R"(
#ifdef TEXTURED
in FragData {
    vec4 vNormalCurv;
#ifdef PAINT
    vec4 vPaint;
#endif
    vec2 vUv;
#ifdef NORMALMAP
    vec4 vTangent;
#endif
#ifdef FLAT
    vec3 vViewPos;
#endif
    flat int vPrimBase;
};
uniform sampler2D uPaintTex; // sRGB texture: samples come back linear
#ifdef PBR
uniform sampler2D uOrmTex;      // PBR view: AO, roughness, metallic, opacity (linear)
uniform sampler2D uEmissiveTex; // PBR view: emissive (sRGB)
uniform int uHasOrm;
uniform int uHasEmissive;
#endif
#ifdef NORMALMAP
uniform sampler2D uNormalTex; // baked tangent-space normal map (linear RGB)
uniform int uHasPaint;        // 1: a painted texture is bound to uPaintTex too
uniform int uNormalFlipY;     // 1: DirectX convention (green down)
#endif
#else
#ifndef MICRO
in vec4 vNormalCurv;
#endif
#ifdef FLAT
in vec3 vViewPos;
#endif
#ifdef PAINT
in vec4 vPaint;
#endif
#ifdef PRIM
flat in int vPrimBase;
#if !defined(MICRO)
flat in int vGroupId; // >= 0: a coarse level's cell group (no per-triangle table for those)
#endif
#endif
#endif
#ifdef PAINT
#define V_COLOR vPaint.rgb
#define V_MASK vPaint.a
#else
#define V_COLOR vec3(1.0)
#define V_MASK 0.0
#endif
#ifdef MICRO
// Micro-displacement levels (render/MicroRenderer.cpp): the full-resolution shading grid of the base triangle,
// interpolated on the micro triangle under the pixel (normal, curvature, mask), whatever level the geometry drew.
flat in int vSlot;
flat in int vEdges;
flat in int vGroup;
in vec2 vIJ;
uniform samplerBuffer uShade;
uniform int uN;
uniform int uSamples;
uniform mat4 uView;
uniform mat3 uNormalFix; // normals of a Part drawn by a stretching matrix (Renderer::drawItem); identity otherwise
uniform int uMicroWire; // 1: the wireframe of the base (the level below the micro level) on the micro surface
vec4 gNC;
float gMask;
float gWire = 0.0;
#ifdef FOCUS
// A streamed level (Focus Detail, render/MicroFocus.h; its own program, so levels in memory run the plain shader)
flat in int vStale; // 1: that shading waits to be made again (its mask holds)
flat in int vPage; // the page with the full shading grid (-1: uShade holds the coarse one)
uniform samplerBuffer uPoolShade;
uniform int uCN, uCSamples;
bool gCoarse = false;
vec4 shadeAt(int i, int j) {
    if (gCoarse) return texelFetch(uShade, vSlot * uCSamples + j * (uCN + 1) - (j * (j - 1)) / 2 + i);
    return texelFetch(uPoolShade, vPage * uSamples + j * (uN + 1) - (j * (j - 1)) / 2 + i);
}
#else
vec4 shadeAt(int i, int j) { return texelFetch(uShade, vSlot * uSamples + j * (uN + 1) - (j * (j - 1)) / 2 + i); }
#endif
#ifdef TILES
// Adaptive Detail tiles (render/MicroTilePages.h): on a tiled slot the stored normal tilts by the tiles' surface
// gradient, interpolated from the page's slopes like the shading grid (so it does not depend on the drawn level),
// and detail finer than the stored grid catches the light.
flat in int vTilePage;
flat in vec3 vTileGi, vTileGj;
uniform samplerBuffer uTileSlope;
uniform int uTilePageLevel, uTileSamples;
vec2 tileSlopeAt(int i, int j, int m) { return texelFetch(uTileSlope, vTilePage * uTileSamples + j * (m + 1) - (j * (j - 1)) / 2 + i).rg; }
vec3 tileGradient() {
    int m = 1 << uTilePageLevel;
    vec2 g = vIJ * (float(m) / float(uN));
    float fi = clamp(g.x, 0.0, float(m)), fj = clamp(g.y, 0.0, float(m));
    int i0 = min(int(fi), m - 1), j0 = min(int(fj), m - 1);
    if (i0 + j0 > m - 1) {
        if (fi >= fj) i0 = m - 1 - j0;
        else j0 = m - 1 - i0;
    }
    float a = fi - float(i0), b = fj - float(j0);
    vec2 s;
    if (a + b <= 1.0 || i0 + j0 + 2 > m) {
        vec3 w = clamp(vec3(1.0 - a - b, a, b), 0.0, 1.0);
        s = tileSlopeAt(i0, j0, m) * w.x + tileSlopeAt(i0 + 1, j0, m) * w.y + tileSlopeAt(i0, j0 + 1, m) * w.z;
    } else {
        vec3 w = clamp(vec3(1.0 - b, a + b - 1.0, 1.0 - a), 0.0, 1.0);
        s = tileSlopeAt(i0 + 1, j0, m) * w.x + tileSlopeAt(i0 + 1, j0 + 1, m) * w.y + tileSlopeAt(i0, j0 + 1, m) * w.z;
    }
    return vTileGi * s.x + vTileGj * s.y;
}
#endif
vec3 octNormal(vec2 v) {
    vec2 e = v * 2.0 - 1.0;
    vec3 n = vec3(e, 1.0 - abs(e.x) - abs(e.y));
    float t = max(-n.z, 0.0);
    n.x += n.x >= 0.0 ? -t : t;
    n.y += n.y >= 0.0 ? -t : t;
    return normalize(n);
}
)" // (split here: check_literals.py)
R"(#ifdef LIVE
// A cluster whose shading waits (MicroRenderer::deferShading, a big undo), in its own program: the normal and the curvature are worked out here from the
// base and the heights as they are now, as MicroShader does, so nothing shows when the stored shading takes over.
uniform int uChunkSlot;
uniform float uStep;
uniform isamplerBuffer uDisp;
#ifdef WIDE
uniform usampler2D uTris;
uniform sampler2D uBase;
#ifdef FOCUS
uniform usampler2D uPages;
int livePage(int i) { return int(texelFetch(uPages, ivec2(i & 4095, i >> 12), 0).r & 0x3FFFFFFFu) - 1; }
#endif
uniform usampler2D uCorner; // per base vertex: microCornerShade (core/Micro.h)
uint liveCorner(int i) { return texelFetch(uCorner, ivec2(i & 4095, i >> 12), 0).r; }
uvec4 liveTri(int i) { return texelFetch(uTris, ivec2(i & 4095, i >> 12), 0); }
vec3 liveBase(int i) { return texelFetch(uBase, ivec2(i & 4095, i >> 12), 0).xyz; }
#else
uniform usamplerBuffer uTris;
uniform samplerBuffer uBase;
#ifdef FOCUS
uniform usamplerBuffer uPages;
int livePage(int i) { return int(texelFetch(uPages, i).r & 0x3FFFFFFFu) - 1; }
#endif
uniform usamplerBuffer uCorner;
uint liveCorner(int i) { return texelFetch(uCorner, i).r; }
uvec4 liveTri(int i) { return texelFetch(uTris, i); }
vec3 liveBase(int i) { return texelFetch(uBase, i).xyz; }
#endif
)" // (split here: check_literals.py)
R"(// The heights of a triangle of another chunk come from uGhost (MicroRenderer::sendGhosts): uGhosts slots in order, then their grids. On a card
// whose buffer textures hold less than a whole chunk a 2D texture of 4096-texel rows, whatever WIDE says (MicroRenderer::ghostsWide).
uniform int uChunkSlots, uGhosts;
#ifdef GHOST_WIDE
uniform isampler2D uGhost2D;
int liveGhost(int i) { return texelFetch(uGhost2D, ivec2(i & 4095, i >> 12), 0).r; }
#else
uniform isamplerBuffer uGhost;
int liveGhost(int i) { return texelFetch(uGhost, i).r; }
#endif
int gLN; // the grid's segments: uN, or on a streamed level the coarse grid's for a tile without a page
#ifdef FOCUS
uniform isamplerBuffer uPool;
uniform int uRecord, uCShift;
#define LIVE_GRID uRecord
#define LIVE_GHOST uCSamples
#else
#define LIVE_GRID uSamples
#define LIVE_GHOST uSamples
#endif
struct LiveTri {
    ivec3 v;
    vec3 p0, p1, p2, n0, n1, n2;
    int at;      // where its grid starts, in uDisp or uGhost
    bool ghost;
#ifdef FOCUS
    bool page;   // ... or its full grid, in uPool
#endif
};
bool liveLoad(int slot, out LiveTri t) {
    uvec4 c = liveTri(slot * 2);
    t.v = ivec3(c.xyz);
    t.p0 = liveBase(t.v.x * 2); t.p1 = liveBase(t.v.y * 2); t.p2 = liveBase(t.v.z * 2);
    t.n0 = liveBase(t.v.x * 2 + 1); t.n1 = liveBase(t.v.y * 2 + 1); t.n2 = liveBase(t.v.z * 2 + 1);
    int local = slot - uChunkSlot;
    t.ghost = local < 0 || local >= uChunkSlots;
#ifdef FOCUS
    int pg = gLN == uN ? livePage(slot) : -1;
    t.page = pg >= 0;
    if (t.page) {
        t.ghost = false;
        t.at = pg * uSamples;
        return true;
    }
#endif
    t.at = local * LIVE_GRID;
    if (!t.ghost) return true;
    int lo = 0, hi = uGhosts;
    for (int k = 0; k < 28 && lo < hi; ++k) {
        int mid = (lo + hi) >> 1;
        if (liveGhost(mid) < slot) lo = mid + 1;
        else hi = mid;
    }
    if (lo >= uGhosts || liveGhost(lo) != slot) return false;
    t.at = uGhosts + lo * LIVE_GHOST;
    return true;
}
int liveAt(LiveTri t, int k) { return t.ghost ? liveGhost(t.at + k) : texelFetch(uDisp, t.at + k).r; }
float liveH(LiveTri t, ivec2 g) {
    int k = g.y * (gLN + 1) - (g.y * (g.y - 1)) / 2 + g.x;
#ifdef FOCUS
    if (t.page) return float(texelFetch(uPool, t.at + k).r);
    if (gLN != uCN) { // (a tile without a page beside one with: as the vertex stage draws it, coarseAt)
        int e = g.y == 0 ? 0 : g.x + g.y == uN ? 1 : g.x == 0 ? 2 : -1, m = e == 0 ? g.x : e == 1 ? g.y : uN - g.y;
        if (!t.ghost && e >= 0 && m > 0 && m < uN) return float(liveAt(t, uCSamples + e * (uN - 1) + m - 1));
        int s = 1 << uCShift, ci = g.x >> uCShift, cj = g.y >> uCShift, fi = g.x & (s - 1), fj = g.y & (s - 1);
        int r0 = cj * (uCN + 1) - (cj * (cj - 1)) / 2 + ci, r1 = r0 + uCN + 1 - cj; // (the rows cj and cj + 1)
        int sum = 0;
        if (fi + fj <= s) {
            sum = (s - fi - fj) * liveAt(t, r0);
            if (fi > 0) sum += fi * liveAt(t, r0 + 1);
            if (fj > 0) sum += fj * liveAt(t, r1);
        } else {
            sum = (fi + fj - s) * liveAt(t, r1 + 1) + (s - fi) * liveAt(t, r1) + (s - fj) * liveAt(t, r0 + 1);
        }
        return float(sum) / float(s);
    }
#endif
    return float(liveAt(t, k));
}
vec3 livePos(LiveTri t, ivec2 g, float h) { // (microSurf of the vertex stage)
    vec3 w = vec3(float(gLN - g.x - g.y), float(g.x), float(g.y)) / float(gLN);
    vec3 f = t.p0 * w.x + t.p1 * w.y + t.p2 * w.z;
    vec3 nn = t.n0 * w.x + t.n1 * w.y + t.n2 * w.z;
    vec3 pull = t.n0 * (w.x * dot(f - t.p0, t.n0)) + t.n1 * (w.y * dot(f - t.p1, t.n1)) + t.n2 * (w.z * dot(f - t.p2, t.n2));
    float len = length(nn);
    return f - pull * 0.75 + (len > 1e-20 ? nn / len : vec3(0.0, 0.0, 1.0)) * (h * uStep);
}
// The fine triangles of `t` around its grid point g: the sum of their normals (area weighted), the heights beside g and how many.
// A fine triangle's sides are Si + N a and Sj + N b (Si, Sj: a step along i and j on the base's surface, N its normal, a and b the
// heights' steps), so their cross products sum to count * Si x Sj + sum(a) * N x Sj + sum(b) * Si x N: heights and one frame.
void liveFan(LiveTri t, ivec2 g, float h, inout vec3 ns, inout vec2 dc) {
    bool e = g.x + g.y < gLN, w = g.x > 0, s = g.y > 0; // (is there a grid point to the east and north, west, south)
    float E = e ? liveH(t, g + ivec2(1, 0)) : 0.0, N = e ? liveH(t, g + ivec2(0, 1)) : 0.0;
    float W = w ? liveH(t, g + ivec2(-1, 0)) : 0.0, NW = w ? liveH(t, g + ivec2(-1, 1)) : 0.0;
    float S = s ? liveH(t, g + ivec2(0, -1)) : 0.0, SE = s ? liveH(t, g + ivec2(1, -1)) : 0.0;
    vec3 k = vec3(0.0); // count, sum a, sum b
    if (e) k += vec3(1.0, E - h, N - h);
    if (e && w) k += vec3(1.0, N - NW, N - h);
    if (w) k += vec3(1.0, h - W, NW - W);
    if (w && s) k += vec3(1.0, h - W, h - S);
    if (s) k += vec3(1.0, SE - S, h - S);
    if (s && e) k += vec3(1.0, E - h, E - SE);
    dc += vec2(E + N + W + NW + S + SE, 2.0 * (float(e) + float(w) + float(s)));
    vec3 p = livePos(t, g, h), si = livePos(t, g + ivec2(1, 0), h) - p, sj = livePos(t, g + ivec2(0, 1), h) - p;
    vec3 c = cross(si, sj), n = normalize(c);
    ns += c * k.x + cross(n, sj) * (k.y * uStep) + cross(si, n) * (k.z * uStep);
}
ivec2 liveEdge(int e, int k) { return e == 0 ? ivec2(k, 0) : e == 1 ? ivec2(gLN - k, k) : ivec2(0, gLN - k); }
// A grid point as MicroShader sums it: this triangle's part and the one's across the edge; a corner comes from the base vertex's own
// value (walking around it here took three quarters of the time). Its unit normal, and the curvature's signed square root.
vec4 livePoint(LiveTri own, uvec4 across, ivec2 g, float edge) {
    int corner = g == ivec2(0) ? 0 : g.x == gLN ? 1 : g.y == gLN ? 2 : -1;
    if (corner >= 0) {
        #ifdef FOCUS
        uint v = liveCorner(own.v[corner] * 2 + (gLN == uN ? 1 : 0));
#else
        uint v = liveCorner(own.v[corner]);
#endif
        float s = (float(v >> 16u) - 32768.0) / 127.0;
        float c = clamp(s * abs(s) * uStep / edge, -1.0, 1.0);
        return vec4(octNormal(vec2(float(v & 255u), float((v >> 8u) & 255u)) / 255.0), sign(c) * sqrt(abs(c)));
    }
    vec3 ns = vec3(0.0);
    vec2 dc = vec2(0.0);
    float h = liveH(own, g); // (the same point in both triangles that hold it)
    liveFan(own, g, h, ns, dc);
    int e = g.y == 0 ? 0 : g.x + g.y == gLN ? 1 : g.x == 0 ? 2 : -1;
    LiveTri t;
    if (e >= 0 && across[e] != 0xFFFFFFFFu && liveLoad(int(across[e] >> 2u), t)) {
        int f = int(across[e] & 3u), k = e == 0 ? g.x : e == 1 ? g.y : gLN - g.y;
        liveFan(t, liveEdge(f, t.v[f] != own.v[e] ? gLN - k : k), h, ns, dc);
    }
    float len = length(ns);
    float curv = dc.y > 0.0 ? clamp((dc.x / dc.y - h) * uStep / edge, -1.0, 1.0) : 0.0;
    return vec4(len > 0.0 ? ns / len : vec3(0.0, 0.0, 1.0), sign(curv) * sqrt(abs(curv)));
}
// (cell corners a, b, c with weights w) -> normal, curvature
vec4 liveShade(ivec2 a, ivec2 b, ivec2 c, vec3 w) {
    LiveTri t;
    liveLoad(vSlot + uChunkSlot, t);
    uvec4 across = liveTri((vSlot + uChunkSlot) * 2 + 1);
    float edge = max((distance(t.p0, t.p1) + distance(t.p1, t.p2) + distance(t.p2, t.p0)) / (3.0 * float(gLN)), 1e-20);
    vec4 r = vec4(0.0);
    if (w.x > 0.004) r += livePoint(t, across, a, edge) * w.x; // (less than the picture's own steps)
    if (w.y > 0.004) r += livePoint(t, across, b, edge) * w.y;
    if (w.z > 0.004) r += livePoint(t, across, c, edge) * w.z;
    return r;
}
#ifdef FOCUS
// A streamed level: on the full grid where the tile has its page (even one whose shading isn't in yet), else on the coarse one.
vec4 liveFocus() {
    gLN = livePage(vSlot + uChunkSlot) >= 0 ? uN : uCN;
    vec2 p = clamp(vIJ * (float(gLN) / float(uN)), vec2(0.0), vec2(float(gLN)));
    ivec2 c = min(ivec2(p), ivec2(gLN - 1));
    if (c.x + c.y > gLN - 1) {
        if (p.x >= p.y) c.x = gLN - 1 - c.y;
        else c.y = gLN - 1 - c.x;
    }
    vec2 f = p - vec2(c);
    if (f.x + f.y <= 1.0 || c.x + c.y + 2 > gLN)
        return liveShade(c, c + ivec2(1, 0), c + ivec2(0, 1), clamp(vec3(1.0 - f.x - f.y, f.x, f.y), 0.0, 1.0));
    return liveShade(c + ivec2(1, 0), c + ivec2(1, 1), c + ivec2(0, 1), clamp(vec3(1.0 - f.y, f.x + f.y - 1.0, 1.0 - f.x), 0.0, 1.0));
}
#endif
#endif
void microFetch() {
#ifdef FOCUS
    // (a tile without its full shading interpolates the coarse grid's, gn segments)
    gCoarse = vPage < 0;
    int gn = gCoarse ? uCN : uN;
    vec2 gij = gCoarse ? vIJ * (float(uCN) / float(uN)) : vIJ;
#else
    int gn = uN;
    vec2 gij = vIJ;
#endif
    float fi = clamp(gij.x, 0.0, float(gn)), fj = clamp(gij.y, 0.0, float(gn));
    int i0 = min(int(fi), gn - 1), j0 = min(int(fj), gn - 1);
    if (i0 + j0 > gn - 1) {
        if (fi >= fj) i0 = gn - 1 - j0;
        else j0 = gn - 1 - i0;
    }
    float a = fi - float(i0), b = fj - float(j0);
    vec4 s0, s1, s2;
    vec3 w;
    ivec2 g0, g1, g2 = ivec2(i0, j0 + 1);
    if (a + b <= 1.0 || i0 + j0 + 2 > gn) {
        g0 = ivec2(i0, j0); g1 = ivec2(i0 + 1, j0);
        s0 = shadeAt(i0, j0); s1 = shadeAt(i0 + 1, j0); s2 = shadeAt(i0, j0 + 1);
        w = vec3(1.0 - a - b, a, b);
    } else {
        s0 = shadeAt(i0 + 1, j0); s1 = shadeAt(i0 + 1, j0 + 1); s2 = shadeAt(i0, j0 + 1);
        w = vec3(1.0 - b, a + b - 1.0, 1.0 - a);
        g0 = ivec2(i0 + 1, j0); g1 = ivec2(i0 + 1, j0 + 1);
    }
    w = clamp(w, 0.0, 1.0);
    vec3 n = octNormal(s0.xy) * w.x + octNormal(s1.xy) * w.y + octNormal(s2.xy) * w.z;
#ifdef TILES
    if (vTilePage >= 0) n = normalize(n) - tileGradient();
#endif
    vec3 c3 = (vec3(s0.z, s1.z, s2.z) * 255.0 - 128.0) / 127.0;
    float c = dot(c3, w);
    c *= abs(c);
#ifdef LIVE
#ifdef FOCUS
    // (a tile whose own full shading is current keeps it; its neighbours wait)
    if (vPage < 0 || vStale == 1) {
        vec4 live = liveFocus();
        n = live.xyz, c = live.w * abs(live.w);
    }
#else
    gLN = uN;
    vec4 live = liveShade(g0, g1, g2, w);
    n = live.xyz, c = live.w * abs(live.w);
#ifdef TILES
    if (vTilePage >= 0) n = normalize(n) - tileGradient();
#endif
#endif
#endif
    gNC = vec4(mat3(uView) * normalize(uNormalFix * normalize(n)), c);
    gMask = dot(vec3(s0.w, s1.w, s2.w), w);
    if (uMicroWire == 1) {
        // The base triangle's barycentric weights, in pixels from each edge: about a pixel wide line on its edges.
        vec3 b = vec3(float(uN) - vIJ.x - vIJ.y, vIJ.x, vIJ.y) / float(uN);
        vec3 px = b / max(fwidth(b), vec3(1e-6));
        float d = 1e9;
        if ((vEdges & 1) != 0) d = min(d, px.z); // edge 0: corners 0 -> 1
        if ((vEdges & 2) != 0) d = min(d, px.x); // edge 1: 1 -> 2
        if ((vEdges & 4) != 0) d = min(d, px.y); // edge 2: 2 -> 0
        gWire = 1.0 - smoothstep(0.0, 1.0, d);
    }
}
#define vNormalCurv gNC
#undef V_MASK
#define V_MASK gMask
#endif
uniform vec4 uViewport;  // the view's rectangle in window pixels
uniform vec2 uProjScale; // projection x and y scale
uniform vec3 uBaseColor;
uniform vec3 uTintShift; // the material tint less 1 (0, the default, is no tint): the active colour, no vertex paint
uniform int uPaint;      // 1: vertex colours replace the base colour
uniform int uShowMask;   // 1: darken masked areas
uniform float uMaskDarkness; // RenderSettings::maskDarkness, 0..1
uniform vec4 uMaskColor;     // RenderSettings::maskColor (linear), w = 1 when the user picked one
uniform int uGroups;     // 0: off, 1: per-triangle ids from uGroupIds, 2: everything is group 0, 3: per-triangle
                         // colours (0xBBGGRR) from uGroupIds (the UV Editor's overlay)
uniform usamplerBuffer uGroupIds;
uniform int uChecker;        // 1: a checker on the UVs (TEXTURED), tinted per UDIM tile
uniform float uCheckerScale; // checker squares per UV unit
uniform int uUnlit;              // 1: the colour as it is, no lighting (RenderSettings::unlit)
uniform int uLitSphere;          // 1: shade with the lit sphere texture instead of the studio lights
uniform sampler2D uLitSphereTex; // sRGB-encoded lit sphere (core/Lit Sphere.h)
uniform vec2 uLitSphereCavity;   // crease darkening, ridge lift (sf::lit sphereCavity)
uniform int uDim;             // 1: an inactive Part, shown a little darker and greyer
uniform mat3 uLightRot;       // turns the light (Lit Sphere and studio) in view space (RenderSettings::lightYaw / Pitch)
uniform vec2 uLightLevels;    // light intensity, ambient
uniform float uAlpha;         // X-Ray: the see-through Parts' opacity (1 = opaque)
uniform int uOccAlpha;        // 1: alpha carries the shading normal's facing to the shadow light (render/Occlusion.h)
uniform vec3 uOccLight;       // that light, view space
uniform int uLightCount;      // added lights (RenderSettings::lights; 0 = none, the view as it always drew)
uniform vec3 uLightDir[4];    // towards each one, view space
uniform vec3 uLightCol[4];    // its linear colour times its intensity
vec3 gShadeN = vec3(0.0, 0.0, 1.0); // (main sets it: the normal the pixel is shaded with)
uniform int uTwoSided;        // 1: back faces shade with the normal turned; 0: the coarse levels and motion proxy, whose
                              // folds face backwards on the outside of the surface: turned only where it points away
#ifdef FACTS
layout(location = 0) out uvec4 oFacts; // the normal (view space, octahedral, 16 bits each), mask 0..255 with flags above it (256: micro levels, 512: a back face), roughness + 256 * metal
layout(location = 1) out vec4 oTint;   // what the light falls on: its colour (linear), curvature
vec4 fragColor;
uvec2 factNormal(vec3 n) {
    n /= abs(n.x) + abs(n.y) + abs(n.z);
    vec2 e = n.z >= 0.0 ? n.xy : (1.0 - abs(n.yx)) * vec2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
    return uvec2(round(clamp(e * 0.5 + 0.5, 0.0, 1.0) * 65535.0));
}
#else
out vec4 fragColor;
#endif
// Masked areas: a cool dark tint that keeps the form readable (darkest at 1). The vertex mask is eased so its
// edge is a soft band rather than a hard, stepped one along the triangles.
vec3 maskTint(vec3 c, float m) {
    float k = smoothstep(0.0, 1.0, clamp(m, 0.0, 1.0)) * uMaskDarkness;
    vec3 tinted = uMaskColor.w > 0.5 ? uMaskColor.rgb : c * vec3(0.20, 0.22, 0.30) + vec3(0.006, 0.008, 0.016);
    return mix(c, tinted, k);
}
vec4 finish(vec3 c) {
    if (uDim == 1) c = mix(c, vec3(dot(c, vec3(0.2126, 0.7152, 0.0722))), 0.25) * 0.72;
    vec3 g = pow(c, vec3(1.0 / 2.2));
#ifdef MICRO
    g = mix(g, vec3(0.05, 0.05, 0.08), 0.5775 * gWire); // (the wireframe program's colour and opacity)
#endif
    // Opaque Parts under view shadows: alpha = the smooth normal's facing to the light (0.5 + 0.5 N.L), which the
    // shadow pass reads instead of the faceted normal it would rebuild from the depth, then sets back to 1.
    if (uOccAlpha == 1 && uAlpha >= 1.0) return vec4(g, 0.5 + 0.5 * dot(gShadeN, uOccLight));
    return vec4(g, uAlpha);
}
)" // (two literals: MSVC stops at ~16K characters a literal, C2026; tools/dev/check_literals.py)
R"(// Keep in sync with sf::face groupColor.
vec3 groupColor(uint id) {
    uint h = id * 0x9E3779B1u;
    h ^= h >> 15;
    h *= 0x85EBCA77u;
    h ^= h >> 13;
    float hue = float(h & 0xFFFFu) / 65536.0;
    float sat = 0.45 + 0.25 * float((h >> 16) & 0xFFu) / 255.0;
    float val = 0.70 + 0.25 * float((h >> 24) & 0xFFu) / 255.0;
    vec3 rgb = clamp(abs(fract(hue + vec3(0.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
    return val * mix(vec3(1.0), rgb, sat);
}
vec3 faceColor(uint c) {
    return pow(vec3(float(c & 255u), float((c >> 8) & 255u), float((c >> 16) & 255u)) / 255.0, vec3(2.2));
}
// The added lights on the Lit Sphere and studio shading: Lambert diffuse in the surface's colour and a small
// Blinn highlight per light, in the material's own units (no tone map here, so a light at 1 adds about half
// the surface colour on a facing surface, like the studio key does).
vec3 addedLights(vec3 n, vec3 v, vec3 albedo, float shine) {
    vec3 sum = vec3(0.0);
    for (int i = 0; i < uLightCount; ++i) {
        vec3 L = uLightDir[i];
        float ndl = max(dot(n, L), 0.0);
        // (the highlight fades out as the surface turns away from the light: no glint from a light behind it)
        float sp = pow(max(dot(n, normalize(L + v)), 0.0), shine) * 0.18 * smoothstep(0.0, 0.08, dot(n, L));
        sum += uLightCol[i] * (albedo * ndl * 0.55 + sp);
    }
    return sum;
}
// The UV checker: light and dark squares, the whole tile tinted by its UDIM number so tiles tell apart.
vec3 checkerColor(vec2 uv) {
    vec2 cell = floor(uv * uCheckerScale);
    float odd = mod(cell.x + cell.y, 2.0);
    vec2 tile = floor(uv);
    float hue = fract(0.13 + 0.37 * (tile.x + 10.0 * tile.y));
    vec3 tint = clamp(abs(fract(hue + vec3(0.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
    vec3 light = mix(vec3(0.86), tint, 0.18), dark = mix(vec3(0.16), tint * 0.45, 0.35);
    return mix(light, dark, odd);
}
// The unit vector from the pixel's point towards the eye, in view space.
vec3 viewRay() {
    vec2 ndc = (gl_FragCoord.xy - uViewport.xy) / uViewport.zw * 2.0 - 1.0;
    return normalize(vec3(-ndc / uProjScale, 1.0));
}
)"
R"(#ifdef GLASS
// Glass (core/PartGlass.h): Fresnel-weighted, tinted deeper where it is thicker, and the opaque scene behind it seen
// through the refracted view ray (screen space: a copy of the frame before the glass pass, uSceneColor, mipmapped so a
// frosted Part blurs it). Where that ray leaves the view there is no data: the pixel's own unbent view stays, as a pane.
// uGlass = transmission, F0, the length of full tint in view units (0 = none) and 1 when the back faces' depth
// (uBackDepth) is there for the thickness; uProjZ = the projection's [2][2], [3][2] and 1 for an orthographic view;
// uRefract = 1 when uSceneColor holds this frame, the thickness to assume where no back face is behind (view units),
// the roughness, and 1 / ior (uRefract.x = 2 when uSceneDepth holds the frame's depth too).
uniform vec4 uGlass;
uniform vec3 uGlassTint;
uniform vec3 uProjZ;
uniform vec4 uRefract;
uniform mat4 uProj;
uniform mat4 uInvProj;
uniform sampler2D uBackDepth;
uniform sampler2D uSceneColor;
uniform sampler2D uSceneDepth; // the opaque scene's depth (uRefract.x = 2: there; 1: the colour alone)
float gGlassThick = -1.0; // the glass behind this pixel along the view axis (-1: no back face found)
float gDebug = 0.0; // (SF_GLASS_DEBUG: 1 where the depth check turned the refraction down)
float gSampleDepth = 1.0;
float eyeDistance(float zw) {
    float zn = zw * 2.0 - 1.0;
    return uProjZ.z > 0.5 ? (uProjZ.y - zn) / uProjZ.x : uProjZ.y / (zn + uProjZ.x);
}
// n faces the viewer. base: the Part's own surface (its weight is 1 - transmission), refl: the light the surface
// mirrors, body: the light the tint catches inside. Returns the colour (linear, not premultiplied) and its cover; the
// rest of the pixel is what is behind the glass (glassCompose).
vec4 glassOut(vec3 n, vec3 v, vec3 base, vec3 refl, vec3 body) {
    float k = 1.0 - max(dot(n, v), 1e-4);
    float F = uGlass.y + (1.0 - uGlass.y) * k * k * k * k * k;
    if (!gl_FrontFacing) F *= 0.5; // (the far side seen from inside: a fainter mirror)
    float absorbed = 0.0;
    if (gl_FrontFacing && uGlass.w > 0.5) {
        float back = texelFetch(uBackDepth, ivec2(gl_FragCoord.xy), 0).r;
        // (no back face behind: an open sheet has no thickness)
        if (back < 0.99999) gGlassThick = max(eyeDistance(back) - eyeDistance(gl_FragCoord.z), 0.0);
    }
    if (gGlassThick > 0.0 && uGlass.z > 0.0) {
        vec3 att = -log(max(uGlassTint, vec3(0.002)));
        // (never fully opaque: tinted glass gets darker where it is thick, but what is behind it still shows)
        absorbed = min(1.0 - dot(exp(-att * (gGlassThick / uGlass.z)), vec3(1.0 / 3.0)), 0.7);
    }
    float a = F + (1.0 - F) * absorbed;
    vec3 rgb = F * refl + (1.0 - F) * absorbed * body;
    float t = uGlass.x;
    float cover = 1.0 - t * (1.0 - a);
    return vec4((t * rgb + (1.0 - t) * base) / max(cover, 1e-4), cover);
}
// (a masked glass Part keeps its mask tint: the tint is applied to the glass colour and the mask raises the cover
// by the same amount, so the dark area reads on a see-through Part)
vec4 glassFinish(vec3 c, float cover) {
    if (uShowMask == 1) {
        float k = smoothstep(0.0, 1.0, clamp(V_MASK, 0.0, 1.0)) * uMaskDarkness;
        c = maskTint(c, V_MASK);
        cover = mix(cover, 1.0, k);
    }
    return vec4(pow(clamp(c, 0.0, 1.0), vec3(1.0 / 2.2)), cover);
}
)" // (two literals: MSVC stops at ~16K characters a literal, C2026; tools/dev/check_literals.py)
R"(// The opaque scene where the view ray, bent by the index at this surface (Snell: refract with 1 / ior), leaves the
// glass (gGlassThick behind the point, or uRefract.y where no back face was found), blurred by the roughness. False
// where that lands outside the view. The CPU twin is sf::glassRefractShift (core/PartGlass.cpp).
bool refractedScene(vec3 n, vec3 v, out vec3 scene) {
    vec2 ndc = (gl_FragCoord.xy - uViewport.xy) / uViewport.zw * 2.0 - 1.0;
    vec4 ph = uInvProj * vec4(ndc, gl_FragCoord.z * 2.0 - 1.0, 1.0);
    vec3 p = ph.xyz / ph.w;
    vec3 r = refract(-v, n, uRefract.w);
    if (dot(r, r) < 1e-6) r = -v;
    vec4 q = uProj * vec4(p + r * (gGlassThick >= 0.0 ? gGlassThick : uRefract.y), 1.0);
    if (q.w <= 1e-6) return false;
    vec2 px = uViewport.xy + (q.xy / q.w * 0.5 + 0.5) * uViewport.zw;
    if (any(lessThan(px, uViewport.xy + 0.5)) || any(greaterThan(px, uViewport.xy + uViewport.zw - 0.5))) return false;
    // What is there must be behind this surface: a Part standing in front of the glass must not be bent onto it (a Part
    // inside the glass, or a backdrop the glass reaches into, is seen bent: compared at the entry, not the exit). The
    // neighbouring texels too: the colour copy is a multisample resolve, so a pixel just outside a Part's silhouette
    // carries a trace of its colour while its own depth is the background's (the "fin" of 11-29).
    if (uRefract.x > 1.5) {
        ivec2 ip = ivec2(px);
        gSampleDepth = min(min(texelFetch(uSceneDepth, ip, 0).r, texelFetch(uSceneDepth, ip + ivec2(1, 0), 0).r),
                           min(min(texelFetch(uSceneDepth, ip - ivec2(1, 0), 0).r, texelFetch(uSceneDepth, ip + ivec2(0, 1), 0).r),
                               texelFetch(uSceneDepth, ip - ivec2(0, 1), 0).r));
        if (gSampleDepth < gl_FragCoord.z - 1e-5) { gDebug = 1.0; return false; }
    }
    vec2 size = vec2(textureSize(uSceneColor, 0));
    float rough = uRefract.z;
    vec3 c;
    if (rough > 0.01) {
        // Frosted: the mip level the roughness picks (scaled with the view's height, so the frost looks the same on a 4K
        // monitor as at 1080p), four taps half a level's texel apart so one level's blocks don't show.
        float lod = clamp(rough * 7.0 + log2(max(uViewport.w, 1.0) / 1000.0), 0.0, log2(max(size.x, size.y)));
        vec2 uv = px / size, d = exp2(lod) * 0.5 / size;
        c = (textureLod(uSceneColor, uv + d, lod).rgb + textureLod(uSceneColor, uv - d, lod).rgb +
             textureLod(uSceneColor, uv + vec2(d.x, -d.y), lod).rgb + textureLod(uSceneColor, uv + vec2(-d.x, d.y), lod).rgb) * 0.25;
    } else {
        c = texelFetch(uSceneColor, ivec2(px), 0).rgb;
    }
    scene = pow(c, vec3(2.2)); // (the frame is display-encoded: finish() and glassFinish() gamma)
    return true;
}
// The glass colour `c` (display-linear, the tone map done) with its cover over what is behind it: the refracted scene
// where there is one (the pixel is then replaced), else the frame's own pixel, through blending.
vec4 glassCompose(vec3 n, vec3 v, vec3 c, float cover) {
    vec3 scene;
    if (gl_FrontFacing && uRefract.x > 0.5 && refractedScene(n, v, scene)) {
        c = c * cover + scene * (1.0 - cover);
        cover = 1.0;
        if (uRefract.x > 2.5) c = mix(c, vec3(0.0, 1.0, 0.0), 0.3); // (debug: refracted)
    } else if (uRefract.x > 2.5 && gDebug > 0.5) {
        c = vec3(1.0, 0.0, 1.0); // (debug: the depth check turned it down)
        cover = 1.0;
    }
    return glassFinish(c, cover);
}
#endif
#ifdef PBR
// PBR viewport (core/EnvironmentMath.h): Cook-Torrance GGX through the split sum (the environment prefiltered per
// roughness level in the mips of uEnvTex, the BRDF's scale and bias in uBrdfLut), diffuse from the environment's
// SH9 (already cosine-convolved and divided by pi), exposure, then a tone map. Directions are turned from view
// space into the environment's with uViewToEnv (the inverse view rotation and the environment's yaw).
uniform sampler2D uEnvTex;
uniform sampler2D uBrdfLut;
uniform vec3 uSH[9];
uniform mat3 uViewToEnv;
uniform float uEnvLevels; // the roughest level's mip
uniform float uExposure;  // stops
uniform int uToneMap;     // sf::ToneMap: 0 ACES, 1 AgX, 2 Reinhard, 3 none
uniform vec2 uMaterial;   // roughness, metallic of a mesh without a PBR texture
uniform float uPbrCavity; // how much creases darken (the sculpt's curvature), 0 = none
vec3 envSample(vec3 dirView, float lod) {
    vec3 d = uViewToEnv * dirView;
    vec2 uv = vec2(atan(d.x, -d.z) / 6.2831853 + 0.5, acos(clamp(d.y, -1.0, 1.0)) / 3.14159265);
    return textureLod(uEnvTex, uv, lod).rgb;
}
vec3 shIrradiance(vec3 dirView) {
    vec3 d = uViewToEnv * dirView;
    vec3 r = uSH[0] * 0.282095 + uSH[1] * (0.488603 * d.y) + uSH[2] * (0.488603 * d.z) + uSH[3] * (0.488603 * d.x) +
             uSH[4] * (1.092548 * d.x * d.y) + uSH[5] * (1.092548 * d.y * d.z) + uSH[6] * (0.315392 * (3.0 * d.z * d.z - 1.0)) +
             uSH[7] * (1.092548 * d.x * d.z) + uSH[8] * (0.546274 * (d.x * d.x - d.y * d.y));
    return max(r, vec3(0.0));
}
// Keep in sync with sf::toneMap (core/EnvironmentMath.cpp).
vec3 toneMapped(vec3 c) {
    c = max(c, vec3(0.0));
    if (uToneMap == 0) return clamp((c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14), 0.0, 1.0);
    if (uToneMap == 1) {
        mat3 inset = mat3(0.842479, 0.0423282, 0.0423756, 0.0784336, 0.878468, 0.0784336, 0.0792237, 0.0791661, 0.879142);
        mat3 outset = mat3(1.19688, -0.0528968, -0.0529716, -0.0980209, 1.15190, -0.0980435, -0.0990297, -0.0989612, 1.15107);
        vec3 x = inset * c;
        x = clamp((log2(max(x, vec3(1e-10))) + 12.47393) / 16.5, 0.0, 1.0);
        const float p = 0.6060606;
        vec3 lo = 0.5 * pow(x / p, vec3(2.2)), hi = 1.0 - 0.5 * pow((1.0 - x) / (1.0 - p), vec3(1.6));
        x = mix(lo, hi, step(vec3(p), x));
        return clamp(pow(max(outset * x, vec3(0.0)), vec3(2.2)), 0.0, 1.0);
    }
    if (uToneMap == 2) {
        float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
        return l > 0.0 ? clamp(c * (l * (1.0 + l / 36.0) / (1.0 + l) / l), 0.0, 1.0) : vec3(0.0);
    }
    return clamp(c, 0.0, 1.0);
}
// The added lights in the PBR view: GGX (Smith height-correlated visibility, Schlick Fresnel) plus Lambert, each
// light's colour as its radiance over pi, so a light at 1 on a facing white surface adds its colour once.
vec3 directLights(vec3 albedo, vec3 n, vec3 v, float rough, float metal, vec3 F0, float NdotV) {
    vec3 sum = vec3(0.0);
    float a = max(rough * rough, 0.002), a2 = a * a;
    for (int i = 0; i < uLightCount; ++i) {
        vec3 L = uLightDir[i];
        float NdotL = dot(n, L);
        if (NdotL <= 0.0) continue;
        vec3 H = normalize(L + v);
        float NdotH = max(dot(n, H), 0.0), VdotH = max(dot(v, H), 0.0);
        float d = NdotH * NdotH * (a2 - 1.0) + 1.0;
        float D = a2 / (3.14159265 * d * d);
        float Vis = 0.5 / (NdotL * sqrt(NdotV * NdotV * (1.0 - a2) + a2) + NdotV * sqrt(NdotL * NdotL * (1.0 - a2) + a2) + 1e-5);
        vec3 F = F0 + (1.0 - F0) * pow(clamp(1.0 - VdotH, 0.0, 1.0), 5.0);
        vec3 kd = (1.0 - F) * (1.0 - metal);
        sum += (kd * albedo + D * Vis * F * 3.14159265) * uLightCol[i] * NdotL;
    }
    return sum;
}
vec3 pbrShade(vec3 albedo, vec3 n, vec3 v, float rough, float metal, float ao, float curvature, vec3 emissive) {
    rough = clamp(rough, 0.03, 1.0);
    metal = clamp(metal, 0.0, 1.0);
    float NdotV = clamp(dot(n, v), 1e-4, 1.0); // (a hair over 1 where the surface faces the eye: pow(negative) there is no number)
    vec3 F0 = mix(vec3(0.04), albedo, metal);
    vec3 F = F0 + (max(vec3(1.0 - rough), F0) - F0) * pow(1.0 - NdotV, 5.0);
    vec2 ab = texture(uBrdfLut, vec2(NdotV, rough)).rg;
    vec3 irr = shIrradiance(n);
    vec3 spec = envSample(reflect(-v, n), rough * uEnvLevels) * (F0 * ab.x + ab.y);
    // Multiple scattering (Fdez-Aguera 2019): rough metals keep the energy single scattering loses.
    float ess = ab.x + ab.y;
    spec += (F0 * ab.x + ab.y) * (1.0 - ess) / max(ess, 1e-3) * F0 * irr;
    vec3 diffuse = (1.0 - F) * (1.0 - metal) * albedo * irr;
    float specOcc = clamp(pow(NdotV + ao, exp2(-16.0 * rough - 1.0)) - 1.0 + ao, 0.0, 1.0); // Lagarde & de Rousiers
    float cavity = 1.0 - uPbrCavity * 0.6 * smoothstep(0.0, 0.16, curvature);
    vec3 direct = uLightCount > 0 ? directLights(albedo, n, v, rough, metal, F0, NdotV) : vec3(0.0);
    return ((diffuse * ao + spec * specOcc + direct) * cavity + emissive) * exp2(uExposure);
}
#endif
)" // (split here: check_literals.py)
R"(void main() {
#ifdef MICRO
    microFetch();
#endif
    vec3 tint = vec3(1.0) + uTintShift; // multiplies a lit sphere: vertex paint or face group colours, or the active colour
    vec3 albedo = uBaseColor * tint;
#ifdef MICRO
    if (uGroups == 1) albedo = tint = groupColor(uint(vGroup)); // (each base triangle's, render/MicroRenderer.cpp)
    else
#endif
#ifdef PRIM
    if (uGroups == 3) albedo = tint = faceColor(texelFetch(uGroupIds, vPrimBase + gl_PrimitiveID).r);
    else if (uGroups == 1) {
#if defined(TEXTURED) || defined(MICRO)
        albedo = tint = groupColor(texelFetch(uGroupIds, vPrimBase + gl_PrimitiveID).r);
#else
        albedo = tint = groupColor(vGroupId >= 0 ? uint(vGroupId) : texelFetch(uGroupIds, vPrimBase + gl_PrimitiveID).r);
#endif
    }
    else
#endif
    if (uGroups == 2 || uGroups == 1) albedo = tint = groupColor(0u);
    else if (uPaint == 1) albedo = tint = V_COLOR;
#if defined(NORMALMAP)
    if (uChecker == 1) albedo = tint = (uGroups == 3 ? albedo : vec3(1.0)) * checkerColor(vUv);
    else if (uGroups == 0 && uHasPaint == 1) albedo = tint = (uPaint == 1 ? V_COLOR : vec3(1.0)) * texture(uPaintTex, vUv).rgb;
#elif defined(TEXTURED)
    if (uChecker == 1) albedo = tint = (uGroups == 3 ? albedo : vec3(1.0)) * checkerColor(vUv);
    else if (uGroups == 0) albedo = tint = (uPaint == 1 ? V_COLOR : vec3(1.0)) * texture(uPaintTex, vUv).rgb;
#endif
#ifdef FLAT
    // The triangle's own normal, from its plane's screen-space slopes, turned towards the viewer, a back face's too (seen
    // through a hole, a sheet's underside), at full detail and on the coarse levels and motion proxy alike: turned away
    // there, the coarse frames of an orbit shaded such faces unlike the still frame's.
    vec3 n = cross(dFdx(vViewPos), dFdy(vViewPos));
    n = dot(n, n) > 1e-30 ? normalize(n) : normalize(vNormalCurv.xyz);
    // Towards the viewer: against the pixel's view ray (in an orthographic view the eye can sit inside the
    // model, where the direction from it to the point would turn the facet the wrong way).
    if (dot(n, viewRay()) < 0.0) n = -n;
#else
    vec3 n = normalize(vNormalCurv.xyz);
#endif
    float curvature = vNormalCurv.w;
#ifdef NORMALMAP
    // MikkTSpace's pixel shader: bitangent rebuilt per pixel, n = normalize(tn.x T + tn.y B + tn.z N).
    vec3 tn = texture(uNormalTex, vUv).xyz * 2.0 - 1.0;
    if (uNormalFlipY == 1) tn.y = -tn.y;
    vec3 T = vTangent.xyz - n * dot(n, vTangent.xyz);
    T = dot(T, T) > 1e-12 ? normalize(T) : vec3(1.0, 0.0, 0.0);
    vec3 B = (vTangent.w < 0.0 ? -1.0 : 1.0) * cross(n, T);
    n = normalize(tn.x * T + tn.y * B + tn.z * n);
#endif
#ifndef FLAT
    // A back face shades with its normal turned: towards the viewer, as the front faces it stands for. On the coarse levels
    // and the motion proxy (uTwoSided 0) only where it points away: a fold of those faces backwards on the outside of the
    // surface with its normal already outward, while a real back face (a sheet's underside, inside a sleeve or a visor)
    // turns as at full detail. Kept unturned there, such faces drew lit while the view moved and dark at rest: patches
    // swapping on every orbit (rand_gogh, after a Quad Remesh, 0.16.11 to 0.16.14).
    if (!gl_FrontFacing && (uTwoSided == 1 || dot(n, viewRay()) < 0.0)) n = -n;
#endif
    gShadeN = n;
#ifdef FACTS // (what the pixel is, before the light: render/PictureSurface.h)
    {
        vec2 rm = vec2(1.0, 0.0);
#ifdef PBR
        rm = uMaterial;
#ifdef TEXTURED
        if (uHasOrm == 1) rm = texture(uOrmTex, vUv).gb;
#endif
#endif
        uvec2 m = uvec2(round(clamp(rm, 0.0, 1.0) * 255.0));
        uint flags = gl_FrontFacing ? 0u : 512u;
#ifdef MICRO
        flags |= 256u;
#endif
        oFacts = uvec4(factNormal(n), uint(round(clamp(V_MASK, 0.0, 1.0) * 255.0)) | flags, m.x | (m.y << 8));
        oTint = vec4(albedo, curvature);
        return;
    }
#endif
    if (uUnlit == 1) { // the base colour alone: vertex paint, texture or face groups, plus the mask tint
        vec3 c = albedo;
        if (uShowMask == 1) c = maskTint(c, V_MASK);
        fragColor = finish(c);
        return;
    }
    vec3 v = viewRay();
#ifdef PBR
    {
        float rough = uMaterial.x, metal = uMaterial.y, ao = 1.0;
        vec3 emissive = vec3(0.0);
#ifdef TEXTURED
        if (uHasOrm == 1) {
            vec4 orm = texture(uOrmTex, vUv);
            ao = orm.r;
            rough = orm.g;
            metal = orm.b;
        }
        if (uHasEmissive == 1) emissive = texture(uEmissiveTex, vUv).rgb;
#endif
#ifdef GLASS
        {
            float ex = exp2(uExposure);
            vec3 base = uGlass.x < 0.999 ? pbrShade(albedo, n, v, rough, metal, ao, curvature, emissive) : vec3(0.0);
            vec4 g = glassOut(n, v, base, envSample(reflect(-v, n), mix(0.04, 0.8, uRefract.z) * uEnvLevels) * ex, uGlassTint * shIrradiance(n) * ex);
            fragColor = glassCompose(n, v, toneMapped(g.rgb), g.a);
            return;
        }
#endif
        vec3 c = toneMapped(pbrShade(albedo, n, v, rough, metal, ao, curvature, emissive));
        if (uShowMask == 1) c = maskTint(c, V_MASK);
        fragColor = finish(c);
        return;
    }
#endif
    if (uLitSphere == 1) {
        // View-aligned basis so the material stays put towards the edges of a perspective view.
        vec3 bx = normalize(vec3(v.z, 0.0, -v.x));
        vec3 by = cross(v, bx);
        vec3 ln = transpose(uLightRot) * n; // the normal turned against the light: the material's light turns
        vec2 uv = vec2(dot(bx, ln), dot(by, ln)) * 0.495 + 0.5;
        vec3 mc = pow(texture(uLitSphereTex, uv).rgb, vec3(2.2)) * uLightLevels.x + uLightLevels.y * 0.6;
        // Starts above the curvature of a smooth sphere's own facets, so only real creases darken and a broad
        // stroke doesn't pool into a smear.
        float mcrease = smoothstep(0.03, 0.18, curvature);
        float mridge = smoothstep(0.03, 0.2, -curvature);
        vec3 c = mc * tint * (1.0 - uLitSphereCavity.x * mcrease) * (1.0 + uLitSphereCavity.y * mridge);
        if (uLightCount > 0) c += addedLights(n, v, tint, 40.0) * (1.0 - uLitSphereCavity.x * mcrease);
#ifdef GLASS
        {
            vec4 g = glassOut(n, v, c, mc, mc * uGlassTint);
            fragColor = glassCompose(n, v, g.rgb, g.a);
            return;
        }
#endif
        if (uShowMask == 1) c = maskTint(c, V_MASK);
        fragColor = finish(c);
        return;
    }
    vec3 key = uLightRot * normalize(vec3(0.45, 0.65, 0.6));
    vec3 fill = uLightRot * normalize(vec3(-0.7, -0.1, 0.4));
    float diff = max((dot(n, key) + 0.25) / 1.25, 0.0);
    float fillL = max(dot(n, fill), 0.0) * 0.25;
    float hemi = 0.5 + 0.5 * n.y;
    vec3 h = normalize(key + v);
    float spec = pow(max(dot(n, h), 0.0), 40.0) * 0.18;
    float rim = pow(1.0 - max(dot(n, v), 0.0), 3.0) * 0.3;
    float facing = smoothstep(-0.2, 0.6, dot(n, v));
    // curvature > 0 in creases, < 0 on ridges (see curvatureAt in Renderer.cpp).
    float crease = smoothstep(0.0, 0.16, curvature);
    float ridge = smoothstep(0.0, 0.2, -curvature);
    float cavity = 1.0 - 0.62 * crease;
    vec3 c = albedo * (0.12 * hemi + 0.95 * diff * diff + fillL * vec3(0.7, 0.8, 1.0)) * mix(0.7, 1.0, facing) * cavity;
    c *= mix(vec3(1.0), vec3(0.72, 0.55, 0.5), crease * 0.7); // warm, deeper colour in the cracks
    c += albedo * ridge * 0.3 * diff;                           // ridges catch the key light
    c += vec3(spec) * (1.0 - crease) + rim * vec3(0.8, 0.85, 1.0);
    c = c * uLightLevels.x + albedo * uLightLevels.y * 0.6;
    if (uLightCount > 0) c += addedLights(n, v, albedo, 40.0) * cavity;
#ifdef GLASS
    {
        vec3 lit = vec3(0.12 * hemi + 0.95 * diff * diff + fillL) * uLightLevels.x + vec3(uLightLevels.y * 0.6);
        vec4 g = glassOut(n, v, c, lit + vec3(spec * 2.0), lit * uGlassTint);
        fragColor = glassCompose(n, v, g.rgb, g.a);
        return;
    }
#endif
    if (uShowMask == 1) c = maskTint(c, V_MASK);
    fragColor = finish(c);
}
)";

// The wireframe. Every edge is drawn once; the old overlay drew each edge twice (once per triangle) at 0.35 opacity,
// which this alpha matches. The lines win the depth test against the fills (their own Part's and near-coplanar Parts')
// by moving toward the eye in depth by a slope-aware bias: pixel size in the world * (0.3 px * tan(angle between the
// normal and the view direction) + 0.1 px), measured against the old fill offset on a thin rod and a head at 1440. A constant
// bias or glDepthRange fails at grazing angles (lines vanish into the fill, or shine through it at silhouettes), so the
// slope is clamped and the bias fades to zero at the silhouette.
// In perspective the shift is a true view-depth one (see the code), so it stays a few pixels' worth at any distance from the eye.
const char* kWireVS = R"(
layout(location = 0) in uvec2 aPos;
layout(location = 1) in uint aNormal;
uniform mat4 uView;
uniform mat4 uProj;
uniform vec3 uGridOrigin;
uniform float uGridStep;
uniform vec2 uViewportPx;
vec3 decodeNormal(uint a) {
    vec2 e = vec2(float(int(a & 2047u) - 1024), float(int((a >> 11) & 2047u) - 1024)) / 1023.0;
    vec3 n = vec3(e, 1.0 - abs(e.x) - abs(e.y));
    float t = max(-n.z, 0.0);
    n.x += n.x >= 0.0 ? -t : t;
    n.y += n.y >= 0.0 ? -t : t;
    return normalize(n);
}
// A Move drag drawn from the grab's weights (kMeshVS grabMove: in step with it).
uniform vec4 uGrab[65]; // [0]: 1 when it is on, the radius; then each copy's drag
void grabMove(inout vec3 x, inout vec3 n) {
    uint count = aGrab & 63u, first = aGrab >> 6;
    if (count == 0u) return;
    mat3 F = mat3(1.0);
    for (uint i = first; i < first + count; ++i) {
        uvec2 e = texelFetch(uGrabWords, ivec2(int(i & 4095u), int(i >> 12)), 0).rg;
        vec3 d = uGrab[1 + int((e.x >> 20) & 255u)].xyz;
        x += d * (float(e.x & 0xFFFFFu) / 1048575.0);
        uint size = (e.x >> 28) | ((e.y >> 22) << 4);
        if (size == 0u) continue;
        F += outerProduct(d, decodeNormal(e.y) * (exp2(-10.0 + float(size - 1u) * (20.0 / 16382.0)) / uGrab[0].y));
    }
    vec3 m = cross(F[1], F[2]) * n.x + cross(F[2], F[0]) * n.y + cross(F[0], F[1]) * n.z;
    float len = length(m);
    if (len > 1e-12) n = m / len;
}
uniform vec4 uGrabHow;
uniform vec4 uGrabAt[64];
#define GRAB_AT(i) uGrabAt[i].xyz
#define GRAB_BY(i) uGrab[1 + (i)].xyz
// Such a drag from the falloff's formula: a big grab that nothing else shapes (core/GrabField.h grabFormula: in step with it). GRAB_AT(i):
// copy i's centre; GRAB_BY(i): its drag; how: the copies, the radius, the falloff's exponent, the grab's strength.
vec4 grabFalloff(vec3 o, vec4 how) {
    float d = length(o), u = clamp(1.0 - d / how.y, 0.0, 1.0);
    if (u <= 0.0) return vec4(0.0);
    float t = how.z == 1.0 ? u : pow(u, how.z);
    return vec4(d > 0.0 ? o * (-6.0 * t * (1.0 - t) * (how.z * t / u) / (d * how.y)) : vec3(0.0), t * t * (3.0 - 2.0 * t));
}
void grabFormula(inout vec3 x, inout vec3 n, vec4 how) {
    int copies = int(how.x);
    vec3 start = x;
    float most = 0.0, sum = 0.0;
    for (int i = 0; i < copies; ++i) most = max(most, grabFalloff(start - GRAB_AT(i), how).w);
    if (most <= 0.0) return;
    vec3 rise = vec3(0.0);
    for (int i = 0; i < copies; ++i) {
        vec4 f = grabFalloff(start - GRAB_AT(i), how);
        float q = f.w / most;
        sum += q * q * q * q;
        rise += f.xyz * (q * q * q);
    }
    mat3 F = mat3(1.0);
    for (int i = 0; i < copies; ++i) {
        vec4 f = grabFalloff(start - GRAB_AT(i), how);
        if (f.w <= 0.0) continue;
        float q = f.w / most, share = q * q * q * q / sum;
        vec3 g = (f.xyz * 5.0 - rise * (4.0 * f.w / (most * sum))) * (how.w * share);
        x += GRAB_BY(i) * (how.w * f.w * share);
        F += outerProduct(GRAB_BY(i), g - n * dot(g, n));
    }
    vec3 m = cross(F[1], F[2]) * n.x + cross(F[2], F[0]) * n.y + cross(F[0], F[1]) * n.z;
    float len = length(m);
    if (len > 1e-12) n = m / len;
}
void main() {
    uvec3 q = uvec3(aPos.x & 0x1FFFFFu, (aPos.x >> 21) | ((aPos.y & 0x3FFu) << 11), (aPos.y >> 10) & 0x1FFFFFu);
    vec3 world = uGridOrigin + vec3(q) * uGridStep, normal = decodeNormal(aNormal);
    if (uWaiting) waitedMove(world, normal);
    if (uGrab[0].x > 2.5) cardStart(world, normal), cardMove(world, normal);
    else if (uGrab[0].x > 1.5) grabFormula(world, normal, uGrabHow);
    else if (uGrab[0].x > 0.5) grabMove(world, normal);
    vec4 p = uView * vec4(world, 1.0);
    bool ortho = uProj[3][3] > 0.5;
    vec3 n = mat3(uView) * normal;
    vec3 v = ortho ? vec3(0.0, 0.0, 1.0) : normalize(-p.xyz);
    float facing = dot(n, v);
    float c = abs(facing);
    float slope = min(sqrt(max(1.0 - c * c, 0.0)) / max(c, 1e-3), 4.0);
    float w = ortho ? 1.0 : max(-p.z, 1e-6);
    float pixel = 2.0 * w / (uProj[1][1] * max(uViewportPx.y, 1.0)); // world size of a pixel at this depth
    // Front faces take the whole bias. Back faces a quarter: a Part's inside (an open mesh, a cut neck) still shows its
    // lines, but the far side of a thin form (lips, eyelids, a rod's back) doesn't shine through.
    float side = facing > 0.0 ? smoothstep(0.0, 0.12, facing) : 0.25 * smoothstep(0.0, 0.12, -facing);
    float bias = pixel * (0.3 * slope + 0.1) * side;
    vec4 clip = uProj * p;
    if (ortho) {
        clip.z += uProj[2][2] * bias; // toward the eye in depth only: x, y and w stay, so the line doesn't slide on screen
    } else {
        // The same in perspective: x, y and w stay, and z becomes the depth of a point `s` nearer the eye. (Adding
        // uProj[2][2] * bias to clip z, as the orthographic view does, moves the depth by bias * w / |uProj[3][2]| of view
        // space there: with the pixel-sized bias that grows with the square of the distance, past half the way to the eye
        // when the model is ~30x the orbit distance away, so lines of the far side shone through the front: the wireframe
        // "leaked" after a pan or a pivot set on a near surface.) 50 = 1 / (2 x the near plane's share of the orbit
        // distance, 0.01, Camera::nearPlane): s equals the old shift at the orbit distance, and grows with w from there.
        float s = min(bias * 50.0, 0.5 * w); // never past the eye
        clip.z += uProj[3][2] * s / (w - s);
    }
    gl_Position = clip;
}
)";

const char* kWireFS = R"(#version 330 core
uniform float uAlpha;
out vec4 fragColor;
void main() { fragColor = vec4(0.05, 0.05, 0.08, uAlpha); }
)";

// The edge list's variant: edges shorter than a few pixels on screen fade out, so a dense mesh (1M+ triangles on a
// sphere) shows its wireframe as a light veil instead of a dark moire that hides the form and the mask.
const char* kWireLineGS = R"(#version 330 core
layout(lines) in;
layout(line_strip, max_vertices = 2) out;
uniform vec2 uViewportPx;
uniform float uAlpha;
out float gAlpha;
void main() {
    vec4 a = gl_in[0].gl_Position, b = gl_in[1].gl_Position;
    float fade = 1.0;
    if (a.w > 0.0 && b.w > 0.0) {
        float px = length((b.xy / b.w - a.xy / a.w) * 0.5 * uViewportPx);
        fade = mix(0.18, 1.0, smoothstep(2.0, 7.0, px));
    }
    gAlpha = uAlpha * fade;
    gl_Position = a;
    EmitVertex();
    gl_Position = b;
    EmitVertex();
    EndPrimitive();
}
)";

const char* kWireLineFS = R"(#version 330 core
in float gAlpha;
out vec4 fragColor;
void main() { fragColor = vec4(0.05, 0.05, 0.08, gAlpha); }
)";

// checkVertexIdBase: does gl_VertexID include the base vertex of glDrawElementsBaseVertex (it should)?
const char* kVertexIdVS = R"(#version 330 core
flat out uint vId;
void main() {
    vId = uint(gl_VertexID);
    gl_Position = vec4(0.0, 0.0, 0.0, 1.0);
}
)";
const char* kVertexIdFS = R"(#version 330 core
flat in uint vId;
out uint fragId;
void main() { fragId = vId; }
)";

const char* kBgVS = R"(#version 330 core
out vec2 vUv;
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    vUv = p;
    gl_Position = vec4(p * 2.0 - 1.0, 1.0, 1.0);
}
)";

// Reference images (core/Reference.h): one textured quad, its corners given in clip space (perspective-correct).
const char* kReferenceVS = R"(#version 330 core
uniform vec4 uClip[4];
uniform vec4 uUv[4];
out vec2 vUv;
void main() {
    vUv = uUv[gl_VertexID].xy;
    gl_Position = uClip[gl_VertexID];
}
)";

const char* kReferenceFS = R"(#version 330 core
in vec2 vUv;
out vec4 fragColor;
uniform sampler2D uTex;
uniform float uAlpha;
void main() {
    vec4 c = texture(uTex, vUv);
    fragColor = vec4(c.rgb, c.a * uAlpha);
}
)";

const char* kBgFS = R"(#version 330 core
in vec2 vUv;
out vec4 fragColor;
// Neutral charcoal, lightest a little above the middle (behind the model) and falling off in a soft
// radial vignette down to the shade of the shelves around it, so the model reads against it without a
// coloured cast and the canvas meets the shell without a darker band. A little noise hides banding.
uniform vec3 uCentre; // RenderSettings::gradientCentre: vec3(0.215, 0.215, 0.222) in the Classic look
uniform vec3 uEdge;   // gradientEdge: the shell's shade (Theme shellBg #1b1b1d), so there's no step at the seams
void main() {
    vec3 centre = uCentre;
    vec3 edge = uEdge;
    float d = length((vUv - vec2(0.5, 0.56)) * vec2(1.0, 1.15));
    float t = smoothstep(0.05, 0.85, d);
    vec3 c = mix(centre, edge, t);
    float noise = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
    fragColor = vec4(c + (noise - 0.5) / 255.0, 1.0);
}
)";

// The floor grid (#115, View > Floor grid): one quad on the floor (y = RenderSettings::floorHeight) around the eye,
// its lines drawn in the fragment shader. Three levels of 10x steps, the finest fading out as the view zooms out
// (uBlend) so a zoom never pops; cells under a few pixels fade too (no moire at grazing angles), and all of it fades
// with the distance from the eye. X (red) and Z (blue) mark the axes through the origin.
const char* kFloorVS = R"(#version 330 core
uniform mat4 uView;
uniform mat4 uProj;
uniform vec2 uCentre;
uniform float uHalf;
uniform float uFloor;
out vec3 vWorld;
void main() {
    vec2 c = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.0 - 1.0;
    vWorld = vec3(uCentre.x + c.x * uHalf, uFloor, uCentre.y + c.y * uHalf);
    gl_Position = uProj * (uView * vec4(vWorld, 1.0));
}
)";

const char* kFloorFS = R"(#version 330 core
in vec3 vWorld;
out vec4 fragColor;
uniform vec3 uEye;
uniform float uStep;  // the finest level's cell
uniform float uBlend; // 0..1: how far the view has zoomed out of that level
uniform float uFade;  // the distance from the eye where the grid is gone
uniform vec3 uLine;
float lines(vec2 p, float step, float px) {
    vec2 c = p / step;
    vec2 w = max(fwidth(c), vec2(1e-6));
    vec2 g = abs(fract(c - 0.5) - 0.5) / w; // distance to the nearest line, in pixels
    float l = 1.0 - min(min(g.x, g.y) / px, 1.0);
    return l * (1.0 - smoothstep(0.08, 0.3, max(w.x, w.y))); // cells under ~12 px fade out
}
void main() {
    vec2 p = vWorld.xz;
    float a = max(lines(p, uStep, 1.0) * 0.10 * (1.0 - uBlend), lines(p, uStep * 10.0, 1.0) * mix(0.22, 0.10, uBlend));
    a = max(a, lines(p, uStep * 100.0, 1.2) * 0.22);
    vec2 w = max(fwidth(p), vec2(1e-6));
    float onX = 1.0 - min(abs(p.y) / w.y / 1.5, 1.0), onZ = 1.0 - min(abs(p.x) / w.x / 1.5, 1.0);
    vec3 c = uLine;
    float axis = max(onX, onZ) * 0.5;
    if (axis > a) {
        c = onX >= onZ ? vec3(0.86, 0.36, 0.36) : vec3(0.36, 0.55, 0.92);
        a = axis;
    }
    a *= 1.0 - smoothstep(0.3 * uFade, uFade, distance(vWorld, uEye));
    if (a < 1.0 / 255.0) discard;
    fragColor = vec4(c, a);
}
)";

// The PBR view's environment behind the model: the view ray of each pixel into the prefiltered environment at
// the background's blur, exposed and tone mapped like the shading.
const char* kEnvBgFS = R"(#version 330 core
in vec2 vUv;
out vec4 fragColor;
uniform mat4 uInvProj;
uniform float uLod;
uniform sampler2D uEnvTex;
uniform mat3 uViewToEnv;
uniform float uExposure;
uniform int uToneMap;
vec3 envSample(vec3 dirView, float lod) {
    vec3 d = uViewToEnv * dirView;
    vec2 uv = vec2(atan(d.x, -d.z) / 6.2831853 + 0.5, acos(clamp(d.y, -1.0, 1.0)) / 3.14159265);
    return textureLod(uEnvTex, uv, lod).rgb;
}
// Keep in sync with sf::toneMap (core/EnvironmentMath.cpp).
vec3 toneMapped(vec3 c) {
    c = max(c, vec3(0.0));
    if (uToneMap == 0) return clamp((c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14), 0.0, 1.0);
    if (uToneMap == 1) {
        mat3 inset = mat3(0.842479, 0.0423282, 0.0423756, 0.0784336, 0.878468, 0.0784336, 0.0792237, 0.0791661, 0.879142);
        mat3 outset = mat3(1.19688, -0.0528968, -0.0529716, -0.0980209, 1.15190, -0.0980435, -0.0990297, -0.0989612, 1.15107);
        vec3 x = inset * c;
        x = clamp((log2(max(x, vec3(1e-10))) + 12.47393) / 16.5, 0.0, 1.0);
        const float p = 0.6060606;
        vec3 lo = 0.5 * pow(x / p, vec3(2.2)), hi = 1.0 - 0.5 * pow((1.0 - x) / (1.0 - p), vec3(1.6));
        x = mix(lo, hi, step(vec3(p), x));
        return clamp(pow(max(outset * x, vec3(0.0)), vec3(2.2)), 0.0, 1.0);
    }
    if (uToneMap == 2) {
        float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
        return l > 0.0 ? clamp(c * (l * (1.0 + l / 36.0) / (1.0 + l) / l), 0.0, 1.0) : vec3(0.0);
    }
    return clamp(c, 0.0, 1.0);
}
void main() {
    vec4 p = uInvProj * vec4(vUv * 2.0 - 1.0, 1.0, 1.0);
    vec3 dir = abs(p.w) > 1e-6 ? normalize(p.xyz / p.w) : vec3(0.0, 0.0, -1.0);
    vec3 c = toneMapped(envSample(dir, uLod) * exp2(uExposure));
    float noise = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
    fragColor = vec4(pow(c, vec3(1.0 / 2.2)) + (noise - 0.5) / 255.0, 1.0);
}
)";

// 3D Gaussian splats (EWA projection of each 3D covariance to a screen-space ellipse), with the view-dependent
// colour of their spherical harmonics (the 3DGS basis, core/Splats.h evalSH) for the direction they are seen from.
// That colour is evaluated once per splat by a pre-pass (kSplatColorFS: one RGBA32F texel a splat) when the eye moves,
// not per quad corner; the splat shader reads it (uColorSource 1) or, to compare, evaluates it itself (2).
const char* kSplatSH = R"(
uniform samplerBuffer uSplatSH; // bands 1-3: coefficient-major rgb, packed 4 to a texel (half floats)
uniform int uShDegree;          // 1-3
uniform int uShTexels;          // texels per splat in uSplatSH
uniform mat3 uShFrame;          // world -> the cloud's own frame (the one its SH were captured in)
uniform vec3 uEye;
uniform int uSplatColorWidth;   // texels a row of the pre-pass's colour texture
vec3 viewColor(vec3 base, vec3 centre, int splat) {
    float f[48];
    for (int i = 0; i < uShTexels; ++i) {
        vec4 v = texelFetch(uSplatSH, splat * uShTexels + i);
        f[4 * i] = v.x; f[4 * i + 1] = v.y; f[4 * i + 2] = v.z; f[4 * i + 3] = v.w;
    }
    vec3 d = normalize(uShFrame * (centre - uEye));
    float x = d.x, y = d.y, z = d.z, xx = x * x, yy = y * y, zz = z * z;
    #define SH(j) vec3(f[3 * (j) - 3], f[3 * (j) - 2], f[3 * (j) - 1])
    vec3 c = base + 0.4886025119029199 * (-y * SH(1) + z * SH(2) - x * SH(3));
    if (uShDegree > 1) {
        c += 1.0925484305920792 * x * y * SH(4) - 1.0925484305920792 * y * z * SH(5) +
             0.31539156525252005 * (2.0 * zz - xx - yy) * SH(6) - 1.0925484305920792 * x * z * SH(7) +
             0.5462742152960396 * (xx - yy) * SH(8);
        if (uShDegree > 2)
            c += -0.5900435899266435 * y * (3.0 * xx - yy) * SH(9) + 2.890611442640554 * x * y * z * SH(10) -
                 0.4570457994644658 * y * (4.0 * zz - xx - yy) * SH(11) +
                 0.3731763325901154 * z * (2.0 * zz - 3.0 * xx - 3.0 * yy) * SH(12) -
                 0.4570457994644658 * x * (4.0 * zz - xx - yy) * SH(13) + 1.445305721320277 * z * (xx - yy) * SH(14) -
                 0.5900435899266435 * x * (xx - 3.0 * yy) * SH(15);
    }
    #undef SH
    return c;
}
)";

// The pre-pass (drawn over the colour texture with kBgVS): texel (x, y) = splat y * width + x, its view colour unclamped.
// (A fragment pass: transform feedback stalled 100-400 ms a frame on Mesa while orbiting.)
const char* kSplatColorFS = R"(
uniform samplerBuffer uSplats;
uniform int uSplatCount;
out vec4 fragColor;
void main() {
    int i = int(gl_FragCoord.y) * uSplatColorWidth + int(gl_FragCoord.x);
    if (i >= uSplatCount) discard;
    vec4 t0 = texelFetch(uSplats, i * 4);
    vec4 t3 = texelFetch(uSplats, i * 4 + 3);
    fragColor = vec4(viewColor(t3.rgb, t0.xyz, i), 1.0);
}
)";

const char* kSplatVS = R"(
layout(location = 0) in uint aIndex;
uniform samplerBuffer uSplats;
uniform sampler2D uSplatColor;     // the pre-pass's view colours, one RGBA32F texel per splat
uniform int uColorSource;          // 0: the plain colour, 1: the pre-pass's, 2: evaluated here (per corner)
uniform mat4 uView;
uniform mat4 uProj;
uniform vec2 uViewport;
uniform float uOpacity;
out vec4 vColor;
out vec2 vOffset;
const vec2 kCorners[4] = vec2[4](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(-1.0, 1.0), vec2(1.0, 1.0));
void main() {
    int base = int(aIndex) * 4;
    vec4 t0 = texelFetch(uSplats, base);     // centre, opacity
    vec4 t1 = texelFetch(uSplats, base + 1); // covariance xx xy xz yy
    vec4 t2 = texelFetch(uSplats, base + 2); // covariance yz zz
    vec4 t3 = texelFetch(uSplats, base + 3); // plain colour (unclamped)
    vec4 cam = uView * vec4(t0.xyz, 1.0);
    vec4 clip = uProj * cam;
    float depth = -cam.z;
    if (depth <= 0.0 || abs(clip.x) > 1.3 * clip.w || abs(clip.y) > 1.3 * clip.w) {
        gl_Position = vec4(0.0, 0.0, 2.0, 1.0);
        return;
    }
    mat3 sigma = mat3(t1.x, t1.y, t1.z, t1.y, t1.w, t2.x, t1.z, t2.x, t2.y);
    vec2 focal = vec2(uProj[0][0], uProj[1][1]) * uViewport * 0.5;
    mat3 J = mat3(focal.x / depth, 0.0, 0.0,
                  0.0, focal.y / depth, 0.0,
                  focal.x * cam.x / (depth * depth), focal.y * cam.y / (depth * depth), 0.0);
    mat3 T = J * mat3(uView);
    mat3 cov = T * sigma * transpose(T);
    float a = cov[0][0] + 0.3, b = cov[0][1], c = cov[1][1] + 0.3;
    float mid = 0.5 * (a + c);
    float rad = length(vec2(0.5 * (a - c), b));
    float l1 = mid + rad, l2 = max(mid - rad, 0.1);
    vec2 axis1 = abs(b) > 1e-6 ? normalize(vec2(b, l1 - a)) : (a >= c ? vec2(1.0, 0.0) : vec2(0.0, 1.0));
    vec2 axis2 = vec2(-axis1.y, axis1.x);
    vec2 corner = kCorners[gl_VertexID];
    vec2 px = corner.x * 3.0 * min(sqrt(l1), 1024.0) * axis1 + corner.y * 3.0 * min(sqrt(l2), 1024.0) * axis2;
    gl_Position = clip + vec4(px / uViewport * 2.0 * clip.w, 0.0, 0.0);
    vOffset = corner * 3.0;
    vec3 color = uColorSource == 1
                     ? texelFetch(uSplatColor, ivec2(int(aIndex) % uSplatColorWidth, int(aIndex) / uSplatColorWidth), 0).rgb
               : uColorSource == 2 ? viewColor(t3.rgb, t0.xyz, int(aIndex)) : t3.rgb;
    vColor = vec4(clamp(color, 0.0, 1.0), t0.w * uOpacity);
}
)";

const char* kSplatFS = R"(#version 330 core
in vec4 vColor;
in vec2 vOffset;
out vec4 fragColor;
void main() {
    float alpha = min(vColor.a * exp(-0.5 * dot(vOffset, vOffset)), 0.99);
    if (alpha < 1.0 / 255.0) discard;
    fragColor = vec4(vColor.rgb, alpha);
}
)";

constexpr GLenum kTexture7 = 0x84C7; // GL_TEXTURE7 (the cluster table)
constexpr GLenum kTexture2 = 0x84C2; // GL_TEXTURE2 (lit sphere)
constexpr GLenum kTexture5 = 0x84C5; // kTexture5 (baked normal map)
constexpr GLenum kTexture6 = 0x84C6; // kTexture6 (its tangents)
constexpr GLenum kRgb = 0x1907, kRgb8 = 0x8051; // GL_RGB, GL_RGB8
// PBR view: ORM 8, emissive 9, environment 10, BRDF table 11.
constexpr GLenum kTexture13 = 0x84CD, kTexture14 = 0x84CE, kTexture15 = 0x84CF; // (glass: the back faces' depth, the scene colour and depth; a micro level's program: 6, 7, 5)
constexpr GLint kCardUnit = 18; // (a drag of steps, render/CardShader.h; 17: GrabWeights::kUnit, 19: its map, GrabWeights::kMapUnit)
constexpr GLint kWaitUnit = 16; // (the strokes that wait for the mesh, kWaitSH: past every other sampler, of either program)
constexpr GLenum kTexture8 = 0x84C8, kTexture9 = 0x84C9, kTexture10 = 0x84CA, kTexture11 = 0x84CB;
constexpr GLenum kRgba16f = 0x881A, kRgb16f = 0x881B, kRg16f = 0x822F, kRg = 0x8227, kRepeat = 0x2901, kMaxLevel = 0x813D;

// Renderer::keepPrograms: every program linked, by its sources, kept for the next Renderer in the same GL context.
bool g_keepPrograms = false;
std::unordered_map<std::string, GLuint> g_keptPrograms;
int g_keptVertexIdBase = -1; // checkVertexIdBase's answer (-1: not asked yet)
std::vector<GLuint> g_keptLitSpheres; // the built-in lit spheres' textures
std::vector<char> g_keptLitSpheresFilled; // and which of them hold their pixels
constexpr int kLitSphereSize = 256;

std::string programText(const char* vs, const char* fs, const char* fsPrefix, const char* gs) {
    return std::string(vs) + '\x1f' + (fsPrefix ? fsPrefix : "") + '\x1f' + fs + '\x1f' + (gs ? gs : "");
}

// `fsPrefix` goes before the fragment source (the #version line and defines); `gs` is an optional geometry shader.
GLuint link(const char* vs, const char* fs, std::string& error, const char* fsPrefix = nullptr, const char* gs = nullptr) {
    ProgramMaking m;
    if (!g_keepPrograms) return m = handProgram(vs, fs, fsPrefix, gs), takeProgram(m, error);
    std::string key = programText(vs, fs, fsPrefix, gs);
    if (const auto it = g_keptPrograms.find(key); it != g_keptPrograms.end()) return it->second;
    m = handProgram(vs, fs, fsPrefix, gs);
    const GLuint p = takeProgram(m, error);
    if (p) g_keptPrograms.emplace(std::move(key), p);
    return p;
}

void deleteProgram(GLuint p) {
    if (!p) return;
    if (g_keepPrograms)
        for (const auto& [key, kept] : g_keptPrograms)
            if (kept == p) return;
    gl::DeleteProgram(p);
}

} // namespace

glm::vec3 facegroupColor(uint32_t id) {
    uint32_t h = id * 0x9E3779B1u;
    h ^= h >> 15;
    h *= 0x85EBCA77u;
    h ^= h >> 13;
    const float hue = float(h & 0xFFFFu) / 65536.0f;
    const float sat = 0.45f + 0.25f * float((h >> 16) & 0xFFu) / 255.0f;
    const float val = 0.70f + 0.25f * float((h >> 24) & 0xFFu) / 255.0f;
    const glm::vec3 rgb = glm::clamp(glm::abs(glm::fract(hue + glm::vec3(0.0f, 2.0f / 3.0f, 1.0f / 3.0f)) * 6.0f - 3.0f) - 1.0f,
                                     0.0f, 1.0f);
    return val * glm::mix(glm::vec3(1.0f), rgb, sat);
}

void Renderer::keepPrograms(bool keep) {
    g_keepPrograms = keep;
    if (!keep) {
        for (const auto& [key, p] : g_keptPrograms) gl::DeleteProgram(p);
        g_keptPrograms.clear();
        g_keptVertexIdBase = -1;
        if (!g_keptLitSpheres.empty()) gl::DeleteTextures(GLsizei(g_keptLitSpheres.size()), g_keptLitSpheres.data());
        g_keptLitSpheres.clear();
        g_keptLitSpheresFilled.clear();
    }
}

static GLenum noteGlError(const char* what);

struct Renderer::LitSphereBake {
    explicit LitSphereBake(size_t n) : pixels(n), ready(n) {}
    std::vector<std::vector<uint8_t>> pixels;
    std::vector<std::atomic<bool>> ready; // set after pixels[i] is written
    std::atomic<bool> stop{false};
};

bool Renderer::init(std::string& error) {
    gl::enableDebugLog();
    {   // (the lines a graphics-driver report needs: who made it, which shader language, the limits the renderer leans on)
        GLint samples = 0, texels = 0, vecs = 0;
        gl::GetIntegerv(GL_MAX_SAMPLES, &samples);
        gl::GetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE, &texels); // (the driver's own, not a test's lowered one)
        gl::GetIntegerv(0x8DFD /* GL_MAX_FRAGMENT_UNIFORM_VECTORS */, &vecs);
        const auto str = [](GLenum n) { const GLubyte* v = gl::GetString(n); return v ? reinterpret_cast<const char*>(v) : "?"; };
        SDL_Log("GL vendor %s, GLSL %s, max samples %d, texture buffer %d texels, fragment uniforms %d", str(0x1F00),
                str(0x8B8C), samples, texels, vecs);
    }
    { // what this card allows a texture side to be: 16K textures are offered only where it is 16384 or more (core/Texture.h)
        GLint maxTexture = 0;
        gl::GetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTexture);
        setTextureHardware(int(maxTexture));
    }
    for (int f : {0, kPaint}) // the common ones up front, so a broken driver fails here rather than mid-session
        if (!meshProgram(f)) {
            error = programError_;
            return false;
        }
    const std::string wireVS = std::string("#version 330 core\n") + kDabSH + kWaitSH + cardShader() + kWireVS;
    wireProgram_ = link(wireVS.c_str(), kWireFS, error);
    if (!wireProgram_) return false;
    // (the ES 3.0 tier has no geometry shader: edge lists draw without the sub-pixel fade)
    wireLineProgram_ = gl::es30Tier() ? link(wireVS.c_str(), kWireFS, error) : link(wireVS.c_str(), kWireLineFS, error, nullptr, kWireLineGS);
    if (!wireLineProgram_) return false;
    bgProgram_ = link(kBgVS, kBgFS, error);
    if (!bgProgram_) return false;
    {
        const std::string head = std::string("#version 330 core\n") + kSplatSH;
        splatProgram_ = link((head + kSplatVS).c_str(), kSplatFS, error);
        if (!splatProgram_) return false;
        splatColorProgram_ = link(kBgVS, (head + kSplatColorFS).c_str(), error);
        if (!splatColorProgram_) return false;
    }
    gl::GenVertexArrays(1, &splatVao_);
    gl::GenBuffers(1, &splatData_);
    gl::GenBuffers(1, &splatOrder_);
    gl::GenTextures(1, &splatTexture_);
    gl::GenBuffers(1, &splatShData_);
    gl::GenTextures(1, &splatShTexture_);
    gl::GenFramebuffers(1, &splatColorFbo_);
    gl::GenTextures(1, &splatColorTexture_);
    gl::BindVertexArray(splatVao_);
    gl::BindBuffer(GL_ARRAY_BUFFER, splatOrder_);
    gl::EnableVertexAttribArray(0);
    gl::VertexAttribIPointer(0, 1, GL_UNSIGNED_INT, sizeof(uint32_t), nullptr);
    gl::VertexAttribDivisor(0, 1);
    gl::BindVertexArray(0);
    gl::BindBuffer(GL_ARRAY_BUFFER, 0);

    gl::GenVertexArrays(1, &emptyVao_);
    {
        const float zero[2] = {0.0f, 0.0f};
        gl::GenBuffers(1, &dummyUvBufferData_);
        gl::BindBuffer(GL_TEXTURE_BUFFER, dummyUvBufferData_);
        gl::BufferData(GL_TEXTURE_BUFFER, sizeof zero, zero, GL_STATIC_DRAW);
        gl::GenTextures(1, &dummyUvBufferTexture_);
        gl::BindTexture(GL_TEXTURE_BUFFER, dummyUvBufferTexture_);
        gl::TexBuffer(GL_TEXTURE_BUFFER, GL_RG32F, dummyUvBufferData_);
        gl::BindTexture(GL_TEXTURE_BUFFER, 0);
        gl::BindBuffer(GL_TEXTURE_BUFFER, 0);
        const uint32_t zeroUint = 0;
        gl::GenBuffers(1, &dummyUintBufferData_);
        gl::BindBuffer(GL_TEXTURE_BUFFER, dummyUintBufferData_);
        gl::BufferData(GL_TEXTURE_BUFFER, sizeof zeroUint, &zeroUint, GL_STATIC_DRAW);
        gl::GenTextures(1, &dummyUintBufferTexture_);
        gl::BindTexture(GL_TEXTURE_BUFFER, dummyUintBufferTexture_);
        gl::TexBuffer(GL_TEXTURE_BUFFER, GL_R32UI, dummyUintBufferData_);
        gl::BindTexture(GL_TEXTURE_BUFFER, 0);
        gl::BindBuffer(GL_TEXTURE_BUFFER, 0);
        gl::GenTextures(1, &dummyUv2D_);
        gl::BindTexture(GL_TEXTURE_2D, dummyUv2D_);
        gl::PixelStorei(GL_UNPACK_ALIGNMENT, 1);
        gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RG32F), 1, 1, 0, GL_RG, GL_FLOAT, zero);
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_NEAREST));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_NEAREST));
        gl::BindTexture(GL_TEXTURE_2D, 0);
    }

    // Built-in lit spheres (256 KB each): names now, pixels on first use (fillLitSphere), drawn ahead on a thread.
    // With keepPrograms the textures are kept for the next Renderer: an upload is slow on some drivers, WSL's d3d12.
    // Custom ones upload in syncLitSpheres.
    if (g_keepPrograms && !g_keptLitSpheres.empty()) {
        litsphereTextures_ = g_keptLitSpheres;
        litsphereFilled_ = g_keptLitSpheresFilled;
    } else {
        litsphereTextures_.assign(size_t(builtinLitSphereCount()), 0);
        gl::GenTextures(GLsizei(litsphereTextures_.size()), litsphereTextures_.data());
        litsphereFilled_.assign(litsphereTextures_.size(), 0);
        if (g_keepPrograms) g_keptLitSpheres = litsphereTextures_, g_keptLitSpheresFilled = litsphereFilled_;
    }
    litsphereBake_ = std::make_shared<LitSphereBake>(litsphereFilled_.size());
    litsphereBakeJob_ = std::async(std::launch::async, [bake = litsphereBake_, filled = litsphereFilled_] {
        for (size_t i = 0; i < filled.size() && !bake->stop; ++i) {
            if (filled[i]) continue;
            bake->pixels[i] = generateLitMaterial(litMaterialPresets()[i], kLitSphereSize);
            bake->ready[i] = true;
        }
    });
    litsphereHashes_.assign(size_t(builtinLitSphereCount()), 0);
    syncLitSpheres();
    noteGlError("start-up (shader programs, Lit Spheres)");
    // SF_NO_VERTEXID_BASE=1 takes the other path, to check it on drivers that don't need it.
    if (g_keptVertexIdBase < 0 || !g_keepPrograms) g_keptVertexIdBase = checkVertexIdBase() ? 1 : 0;
    vertexIdHasBase_ = g_keptVertexIdBase == 1 && !std::getenv("SF_NO_VERTEXID_BASE");
    return true;
}

namespace {
struct MeshTexts { std::string vs, fs, gs; };
MeshTexts meshTexts(int features, bool micro, bool ghost, bool textured) {
    const std::string prefix = "#version 330 core\n" + Renderer::meshProgramDefines(features);
    return {prefix + (micro ? microVertexShaderSource() : (ghost ? std::string(kDabSH) + kWaitSH + cardShader() : std::string()) + std::string(kMeshVS)), prefix + kMeshFS, textured ? prefix + kMeshGS : std::string()};
}
} // namespace

// To the driver now, nothing asked back; meshProgram takes it.
void Renderer::handMesh(int features) {
    features = meshProgramKey(features);
    if (programs_[features].id || programs_[features].failed || handed_.contains(features)) return;
    const MeshTexts t = meshTexts(features, features & kMicro, features & kGhost, features & kTextured);
    const char* gs = t.gs.empty() ? nullptr : t.gs.c_str();
    if (g_keepPrograms && g_keptPrograms.contains(programText(t.vs.c_str(), t.fs.c_str(), nullptr, gs))) return; // (linked already)
    handed_.emplace(features, handProgram(t.vs.c_str(), t.fs.c_str(), nullptr, gs));
}

bool Renderer::meshHanded(int features) const { // the driver is done with it, or it was never handed over
    const auto it = handed_.find(meshProgramKey(features));
    return it == handed_.end() || programDone(it->second);
}

const Renderer::MeshProgram* Renderer::meshProgram(int features) {
    features = meshProgramKey(features);
    MeshProgram& p = programs_[features];
    if (p.id) return &p;
    const auto simpler = [&]() -> const MeshProgram* {
        const int next = simplerMeshFeatures(features);
        return next == features ? nullptr : meshProgram(next);
    };
    if (p.failed) return simpler(); // (not every frame again)
    const MeshTexts t = meshTexts(features, features & kMicro, features & kGhost, features & kTextured);
    const char* gs = t.gs.empty() ? nullptr : t.gs.c_str();
    if (auto handed = handed_.extract(features)) {
        p.id = takeProgram(handed.mapped(), programError_);
        if (p.id && g_keepPrograms) g_keptPrograms.emplace(programText(t.vs.c_str(), t.fs.c_str(), nullptr, gs), p.id);
    } else {
        p.id = link(t.vs.c_str(), t.fs.c_str(), programError_, nullptr, gs);
    }
    if (!p.id) {
        // A mesh variant the driver won't build (a mobile GLSL compiler's limit, say) used to leave the mesh undrawn
        // with nothing in the log; now it says so once and the next simpler variant draws.
        p.failed = true;
        SDL_Log("Mesh shader variant %d failed to build, drawing with a simpler one: %.400s", features, programError_.c_str());
        return simpler();
    }
    auto at = [&](const char* name) { return gl::GetUniformLocation(p.id, name); };
    p.view = at("uView");
    p.normalFix = at("uNormalFix");
    if (p.normalFix >= 0) { // (an unset mat3 is all zeros: every draw sets it, and this is the safe default)
        gl::UseProgram(p.id);
        gl::UniformMatrix3fv(p.normalFix, 1, GL_FALSE, glm::value_ptr(glm::mat3(1.0f)));
    }
    p.proj = at("uProj");
    p.gridOrigin = at("uGridOrigin");
    p.gridStep = at("uGridStep");
    p.viewport = at("uViewport");
    p.projScale = at("uProjScale");
    p.baseColor = at("uBaseColor");
    p.tintShift = at("uTintShift");
    p.paint = at("uPaint");
    p.showMask = at("uShowMask");
    p.maskDarkness = at("uMaskDarkness");
    p.maskColor = at("uMaskColor");
    p.groups = at("uGroups");
    p.litsphere = at("uLitSphere");
    p.unlit = at("uUnlit");
    p.litsphereCavity = at("uLitSphereCavity");
    p.dim = at("uDim");
    p.lightRot = at("uLightRot");
    p.lightLevels = at("uLightLevels");
    p.alpha = at("uAlpha");
    p.occAlpha = at("uOccAlpha");
    p.occLight = at("uOccLight");
    p.lightCount = at("uLightCount");
    p.lightDirs = at("uLightDir[0]"); // (an array's location: by its first element; some drivers want the bare name)
    if (p.lightDirs < 0) p.lightDirs = at("uLightDir");
    p.lightCols = at("uLightCol[0]");
    if (p.lightCols < 0) p.lightCols = at("uLightCol");
    p.microWire = at("uMicroWire");
    p.primBase = at("uPrimBase");
    p.coarseGroups = at("uCoarseGroups");
    p.hasPaint = at("uHasPaint");
    p.normalFlipY = at("uNormalFlipY");
    p.twoSided = at("uTwoSided");
    p.checker = at("uChecker");
    p.checkerScale = at("uCheckerScale");
    p.ghostGroups = at("uGhostGroups");
    p.ghostRange = at("uGhostRange");
    p.ghostEdge = at("uGhostEdge");
    p.ghostA = at("uGhostA");
    p.ghostB = at("uGhostB");
    p.ghostC = at("uGhostC");
    p.ghostD = at("uGhostD");
    p.ghostBound = at("uGhostBound");
    p.ghostKind = at("uGhostKind");
    p.ghostFocal = at("uGhostFocal");
    p.ghostWeights = at("uGhostWeights");
    p.grabHow = at("uGrabHow");
    gl::Uniform1i(at("uGrabWords"), GrabWeights::kUnit);
    p.waiting = at("uWaiting");
    p.hasOrm = at("uHasOrm");
    p.hasEmissive = at("uHasEmissive");
    p.envLevels = at("uEnvLevels");
    p.exposure = at("uExposure");
    p.toneMap = at("uToneMap");
    p.material = at("uMaterial");
    p.pbrCavity = at("uPbrCavity");
    p.viewToEnv = at("uViewToEnv");
    p.sh = at("uSH");
    p.glass = at("uGlass");
    p.glassTint = at("uGlassTint");
    p.projZ = at("uProjZ");
    p.refract = at("uRefract");
    p.invProj = at("uInvProj");
    // Texture units: groups 1, lit sphere 2, UVs 3, painted texture 4, normal map 5, tangents 6, cluster table 7.
    gl::UseProgram(p.id);
    gl::Uniform1i(at("uGroupIds"), 1);
    gl::Uniform1i(at("uLitSphereTex"), 2);
    gl::Uniform1i(at("uUvs"), 3);
    gl::Uniform1i(at("uUvs2D"), 12);
    p.uvWidth = at("uUvWidth");
    gl::Uniform1i(at("uPaintTex"), 4);
    gl::Uniform1i(at("uNormalTex"), 5);
    gl::Uniform1i(at("uTangents"), 6);
    gl::Uniform1i(at("uClusterPrims"), 7);
    gl::Uniform1i(at("uWait"), kWaitUnit);
    gl::Uniform1i(at("uCard"), kCardUnit);
    gl::Uniform1i(at("uCardMap"), GrabWeights::kMapUnit);
    gl::Uniform1i(at("uCardKept"), CardKept::kUnit);
    gl::Uniform1i(at("uOrmTex"), 8);
    gl::Uniform1i(at("uEmissiveTex"), 9);
    // A micro level's buffer textures take units 8-15 (render/MicroRenderer.cpp, MicroFocus.cpp): two samplers of
    // different types on one unit fail every draw, and a micro mesh in the PBR view drew nothing at all. Its program has
    // no UVs, painted texture, normal map, tangents or cluster table, so the environment and BRDF table go on their units
    // (3, 4) there, and the glass pass's back-face depth and scene colour on 6 and 7 (13 and 14 in the plain programs).
    const bool micro = (features & kMicro) != 0;
    p.envUnit = micro ? GL_TEXTURE3 : kTexture10;
    p.brdfUnit = micro ? GL_TEXTURE4 : kTexture11;
    p.backDepthUnit = micro ? kTexture6 : kTexture13;
    p.sceneUnit = micro ? kTexture7 : kTexture14;
    p.sceneDepthUnit = micro ? kTexture5 : kTexture15;
    gl::Uniform1i(at("uBackDepth"), GLint(p.backDepthUnit - GL_TEXTURE0));   // (glass: this Part's back faces' depth)
    gl::Uniform1i(at("uSceneColor"), GLint(p.sceneUnit - GL_TEXTURE0));      // (glass: the opaque scene, for the refraction)
    gl::Uniform1i(at("uSceneDepth"), GLint(p.sceneDepthUnit - GL_TEXTURE0)); // (glass: ... and its depth)
    gl::Uniform1i(at("uEnvTex"), GLint(p.envUnit - GL_TEXTURE0));
    gl::Uniform1i(at("uBrdfLut"), GLint(p.brdfUnit - GL_TEXTURE0));
    gl::UseProgram(0);
    return &p;
}

// Draws one point with index 2 and base vertex 1000 into a 1x1 integer target and reads back the gl_VertexID
// the shader saw: 1002 as the spec says, or 2 on drivers that leave the base out (then the per-triangle data of
// face groups and textures is drawn cluster by cluster with the base as a uniform).
bool Renderer::checkVertexIdBase() {
    std::string error;
    const GLuint prog = link(kVertexIdVS, kVertexIdFS, error);
    if (!prog) return false;
    GLuint fbo = 0, rb = 0, vao = 0, ibo = 0;
    gl::GenFramebuffers(1, &fbo);
    gl::GenRenderbuffers(1, &rb);
    gl::BindRenderbuffer(GL_RENDERBUFFER, rb);
    gl::RenderbufferStorage(GL_RENDERBUFFER, GL_R32UI, 1, 1);
    gl::BindFramebuffer(GL_FRAMEBUFFER, fbo);
    gl::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb);
    uint32_t id = 0;
    if (gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) {
        gl::GenVertexArrays(1, &vao);
        gl::GenBuffers(1, &ibo);
        gl::BindVertexArray(vao);
        const uint16_t indices[4] = {0, 1, 2, 3};
        gl::BindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
        gl::BufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof indices, indices, GL_STATIC_DRAW);
        gl::Viewport(0, 0, 1, 1);
        gl::Disable(GL_DEPTH_TEST);
        gl::UseProgram(prog);
        gl::DrawElementsBaseVertex(GL_POINTS, 1, GL_UNSIGNED_SHORT, reinterpret_cast<const void*>(2 * sizeof(uint16_t)), 1000);
        gl::PixelStorei(GL_PACK_ALIGNMENT, 1);
        gl::ReadPixels(0, 0, 1, 1, GL_RED_INTEGER, GL_UNSIGNED_INT, &id);
        gl::UseProgram(0);
        gl::BindVertexArray(0);
        gl::DeleteBuffers(1, &ibo);
        gl::DeleteVertexArrays(1, &vao);
    }
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    gl::DeleteFramebuffers(1, &fbo);
    gl::DeleteRenderbuffers(1, &rb);
    deleteProgram(prog);
    noteGlError("the gl_VertexID probe");
    return id == 1002;
}

void Renderer::uploadLitSphere(GLuint texture, int size, const std::vector<uint8_t>& pixels) {
    gl::PixelStorei(GL_UNPACK_ALIGNMENT, 1);
    gl::BindTexture(GL_TEXTURE_2D, texture);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_LINEAR));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_LINEAR));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GLint(GL_CLAMP_TO_EDGE));
    gl::BindTexture(GL_TEXTURE_2D, 0);
}

// Custom Lit Spheres (core/Lit Sphere.h) added or changed since the last call: a texture each, at their own size.
void Renderer::syncLitSpheres() {
    if (litsphereTextures_.empty() || litsphereRevision_ == litsphereRevision()) return;
    litsphereRevision_ = litsphereRevision();
    for (int i = builtinLitSphereCount(); i < litsphereCount(); ++i) {
        const CustomLitSphere* c = customLitSphere(i);
        if (size_t(i) >= litsphereTextures_.size()) {
            GLuint t = 0;
            gl::GenTextures(1, &t);
            litsphereTextures_.push_back(t);
            litsphereHashes_.push_back(0);
        }
        if (litsphereHashes_[size_t(i)] == c->hash) continue;
        uploadLitSphere(litsphereTextures_[size_t(i)], c->size, c->rgba);
        litsphereHashes_[size_t(i)] = c->hash;
    }
}

void Renderer::fillLitSphere(int index) const {
    const size_t i = size_t(index);
    if (i >= litsphereFilled_.size() || litsphereFilled_[i]) return;
    GLint bound = 0; // (asked for mid-draw: leave the active unit's texture as it was)
    gl::GetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    if (litsphereBake_ && litsphereBake_->ready[i]) {
        uploadLitSphere(litsphereTextures_[i], kLitSphereSize, litsphereBake_->pixels[i]);
        litsphereBake_->pixels[i] = std::vector<uint8_t>(); // the texture has them now (the thread is done with this one)
    } else
        uploadLitSphere(litsphereTextures_[i], kLitSphereSize, generateLitMaterial(litMaterialPresets()[i], kLitSphereSize));
    gl::BindTexture(GL_TEXTURE_2D, GLuint(bound));
    litsphereFilled_[i] = 1;
    if (i < g_keptLitSpheres.size() && g_keptLitSpheres[i] == litsphereTextures_[i]) g_keptLitSpheresFilled[i] = 1;
}

GLuint Renderer::litsphereTexture(int index) const {
    if (index < 0 || index >= int(litsphereTextures_.size())) return 0;
    fillLitSphere(index);
    return litsphereTextures_[size_t(index)];
}

Renderer::MeshSlot& Renderer::slot(uint32_t id) {
    for (auto& s : slots_)
        if (s.id == id) return s;
    MeshSlot& s = slots_.emplace_back();
    s.id = id;
    gl::GenVertexArrays(1, &s.vao);
    gl::GenVertexArrays(1, &s.lineVao);
    gl::GenBuffers(1, &s.vertexBuffer);
    gl::GenBuffers(1, &s.indexBuffer);
    gl::GenBuffers(1, &s.lineBuffer);
    gl::GenBuffers(1, &s.colorBuffer);
    gl::GenBuffers(1, &s.maskBuffer);
    gl::GenBuffers(1, &s.groupData);
    gl::GenTextures(1, &s.groupTexture);
    gl::GenBuffers(1, &s.primData);
    gl::GenTextures(1, &s.primTexture);
    gl::GenBuffers(1, &s.uvData);
    gl::GenTextures(1, &s.uvTexture);
    gl::GenTextures(1, &s.uvTexture2D);
    gl::GenVertexArrays(1, &s.proxyVao);
    gl::GenBuffers(1, &s.proxyBuffer);
    for (GLuint vao : {s.vao, s.lineVao, s.proxyVao}) {
        gl::BindVertexArray(vao);
        gl::BindBuffer(GL_ARRAY_BUFFER, s.vertexBuffer);
        gl::EnableVertexAttribArray(0);
        gl::VertexAttribIPointer(0, 2, GL_UNSIGNED_INT, sizeof(PackedVertex), nullptr);
        gl::EnableVertexAttribArray(1); // (the wire's lines take the normal too: their depth bias)
        gl::VertexAttribIPointer(1, 1, GL_UNSIGNED_INT, sizeof(PackedVertex), reinterpret_cast<const void*>(2 * sizeof(uint32_t)));
        if (vao == s.lineVao) {
            gl::BindBuffer(GL_ELEMENT_ARRAY_BUFFER, s.lineBuffer);
            continue;
        }
        // Colour (2) and mask (3) arrays are only enabled while the mesh has them.
        gl::BindBuffer(GL_ARRAY_BUFFER, s.colorBuffer);
        gl::VertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, 4, nullptr);
        gl::BindBuffer(GL_ARRAY_BUFFER, s.maskBuffer);
        gl::VertexAttribPointer(3, 1, GL_UNSIGNED_BYTE, GL_TRUE, 1, nullptr);
        gl::BindBuffer(GL_ELEMENT_ARRAY_BUFFER, vao == s.proxyVao ? s.proxyBuffer : s.indexBuffer);
    }
    gl::BindVertexArray(0);
    gl::BindBuffer(GL_ARRAY_BUFFER, 0);
    return s;
}

void Renderer::freeSlot(MeshSlot& s) {
    for (GLuint* b : {&s.vertexBuffer, &s.indexBuffer, &s.lineBuffer, &s.proxyBuffer, &s.colorBuffer, &s.maskBuffer, &s.groupData,
                      &s.primData, &s.uvData})
        gl::DeleteBuffers(1, b);
    gl::DeleteTextures(1, &s.groupTexture);
    gl::DeleteTextures(1, &s.primTexture);
    gl::DeleteTextures(1, &s.uvTexture);
    gl::DeleteTextures(1, &s.uvTexture2D);
    if (s.paintTexture) gl::DeleteTextures(1, &s.paintTexture);
    if (s.normalTexture) gl::DeleteTextures(1, &s.normalTexture);
    for (GLuint* t : {&s.ormTexture, &s.matNormalTexture, &s.emissiveTexture})
        if (*t) gl::DeleteTextures(1, t);
    if (s.tangentData) gl::DeleteBuffers(1, &s.tangentData);
    if (s.tangentTexture) gl::DeleteTextures(1, &s.tangentTexture);
    gl::DeleteVertexArrays(1, &s.vao);
    gl::DeleteVertexArrays(1, &s.lineVao);
    gl::DeleteVertexArrays(1, &s.proxyVao);
    if (s.coarseVao) {
        gl::DeleteBuffers(1, &s.coarseVertices);
        gl::DeleteBuffers(1, &s.coarseIndices);
        gl::DeleteBuffers(1, &s.coarseColors);
        gl::DeleteBuffers(1, &s.coarseMask);
        if (s.coarseGroupBuf) gl::DeleteBuffers(1, &s.coarseGroupBuf);
        gl::DeleteVertexArrays(1, &s.coarseVao);
    }
    s.micro.reset();
    if (s.patchVao) {
        for (GLuint* b : {&s.patchVertices, &s.patchIndices, &s.patchLines, &s.patchColors, &s.patchMask, &s.patchGroupData, &s.patchUvData})
            gl::DeleteBuffers(1, b);
        gl::DeleteTextures(1, &s.patchGroupTexture);
        gl::DeleteTextures(1, &s.patchUvTexture);
        s.patchUvAlloc = false;
        s.patchParts = 0;
        gl::DeleteVertexArrays(1, &s.patchVao);
        gl::DeleteVertexArrays(1, &s.patchLineVao);
    }
    s = MeshSlot();
}

LiveWait Renderer::microLiveWait() const {
    LiveWait longest;
    for (const MeshSlot& s : slots_)
        if (s.micro && s.micro->liveWait().frames > longest.frames) longest = s.micro->liveWait();
    return longest;
}

size_t Renderer::microLiveClusters() const {
    size_t total = 0;
    for (const MeshSlot& s : slots_)
        if (s.micro) total += s.micro->liveClusters();
    return total;
}

std::vector<uint32_t> Renderer::readMicroShading() const {
    for (const MeshSlot& s : slots_)
        if (s.micro) return s.micro->readShading();
    return {};
}

size_t Renderer::microPagesShaded() const {
    for (const MeshSlot& m : slots_)
        if (m.micro && m.micro->focus()) return m.micro->focus()->pagesShaded();
    return 0;
}

size_t Renderer::microFocusShadingOff(const Mesh& mesh) {
    for (MeshSlot& s : slots_)
        if (s.micro) return s.micro->focusShadingOff(mesh);
    return 0;
}

size_t Renderer::microPendingShading() const {
    size_t total = 0;
    for (const MeshSlot& s : slots_)
        if (s.micro) total += s.micro->pendingShading();
    return total;
}

size_t Renderer::microSideCount(bool shaded, int side) const {
    size_t total = 0;
    for (const MeshSlot& s : slots_)
        if (s.micro) total += shaded ? s.micro->sideShaded(side) : s.micro->sideDirty(side);
    return total;
}

size_t Renderer::microPendingCoarse() const {
    size_t total = 0;
    for (const MeshSlot& s : slots_)
        if (s.micro) total += s.micro->pendingCoarse();
    return total;
}

size_t Renderer::microWidenDeferrals() const {
    size_t total = 0;
    for (const MeshSlot& s : slots_)
        if (s.micro) total += s.micro->widenDeferrals();
    return total;
}

size_t Renderer::microPendingPages() const {
    size_t total = 0;
    for (const MeshSlot& s : slots_)
        if (s.micro) total += s.micro->pendingPages();
    return total;
}

size_t Renderer::microTilePages() const {
    size_t total = 0;
    for (const MeshSlot& s : slots_)
        if (s.micro && s.micro->tilePages()) total += s.micro->tilePages()->pages();
    return total;
}

bool Renderer::microShadingWantsFrame() const { // (the Parts drawn last sync only: a hidden one's waits until it's shown)
    for (const MeshSlot& s : slots_)
        if (s.micro && s.micro->pendingShading() &&
            std::any_of(drawList_.begin(), drawList_.end(), [&](const DrawItem& d) { return d.id == s.id; }))
            return true;
    return false;
}

bool Renderer::textureMipsWantFrame() const {
    if (stroking_) return false;
    for (const MeshSlot& s : slots_)
        if (s.mipsStale) return true;
    return false;
}

bool Renderer::microTilePagesWantFrame() const {
    for (const MeshSlot& s : slots_)
        if (s.micro && s.micro->tilePagesWantFrame()) return true;
    return false;
}

size_t Renderer::microTilePageBytes() const {
    size_t total = 0;
    for (const MeshSlot& s : slots_)
        if (s.micro && s.micro->tilePages()) total += s.micro->tilePages()->gpuBytes();
    return total;
}

void Renderer::takeFocusSplit(double* out) {
    for (MeshSlot& s : slots_)
        if (s.micro && s.micro->focus()) s.micro->focus()->takeSplit(out);
}

size_t Renderer::gpuBytes() const {
    size_t total = 0;
    for (const MeshSlot& s : slots_) {
        for (size_t b : s.bytes) total += b;
        total += s.patchBytes;
        if (s.proxyAllocated) total += (s.order.triangleCount() / 4) * 3 * sizeof(uint16_t);
        if (s.paintTexture) total += size_t(s.textureW) * size_t(s.textureH) * 4 * 4 / 3; // with mipmaps
        total += size_t(std::popcount(s.pbrPlanes)) * size_t(s.textureW) * size_t(s.textureH) * 4 * 4 / 3;
        if (s.micro) total += s.micro->gpuBytes();
    }
    return total;
}

void Renderer::shutdown() {
    screenPass_.release();
    grab_.release();
    cardKept_.release();
    cardPick_.release();
    picture_.release();
    pictureHeld_ = false;
    if (paneFbo_) gl::DeleteFramebuffers(1, &paneFbo_), gl::DeleteTextures(1, &paneTex_);
    paneFbo_ = paneTex_ = 0;
    occlusion_.release();
    stillRelease();
    spreadOver = nullptr;
    if (spreading()) spreadEnd("the graphics go");
    for (auto& s : slots_) freeSlot(s);
    for (Staging& st : persist_) {
        if (st.fence) gl::DeleteSync(st.fence);
        if (st.buffer) gl::DeleteBuffers(1, &st.buffer); // (unmaps it)
        st = Staging();
    }
    slots_.clear();
    drawList_.clear();
    for (GLuint& t : litsphereTextures_) // (not the kept built-ins: keepPrograms)
        if (std::find(g_keptLitSpheres.begin(), g_keptLitSpheres.end(), t) == g_keptLitSpheres.end()) gl::DeleteTextures(1, &t);
    litsphereTextures_.clear();
    if (litsphereBake_) litsphereBake_->stop = true;
    litsphereBakeJob_ = {};
    litsphereBake_.reset();
    litsphereFilled_.clear();
    litsphereHashes_.clear();
    litsphereRevision_ = 0;
    freeBackDepth();
    for (GLuint* t : {&envTexture_, &brdfTexture_})
        if (*t) gl::DeleteTextures(1, t);
    envIndex_ = envFailedIndex_ = -1;
    deleteProgram(envBgProgram_);
    envBgProgram_ = 0;
    deleteProgram(floorProgram_);
    floorProgram_ = 0;
    deleteProgram(referenceProgram_);
    referenceProgram_ = 0;
    for (ReferenceTexture& t : referenceTextures_) gl::DeleteTextures(1, &t.tex);
    referenceTextures_.clear();
    references_.clear();
    gl::DeleteVertexArrays(1, &emptyVao_);
    gl::DeleteBuffers(1, &dummyUvBufferData_);
    gl::DeleteTextures(1, &dummyUvBufferTexture_);
    if (waitTexture_) gl::DeleteTextures(1, &waitTexture_);
    if (waitBuffer_) gl::DeleteBuffers(1, &waitBuffer_);
    waitTexture_ = waitBuffer_ = 0;
    if (cardTexture_) gl::DeleteTextures(1, &cardTexture_);
    if (cardBuffer_) gl::DeleteBuffers(1, &cardBuffer_);
    cardTexture_ = cardBuffer_ = 0;
    gl::DeleteBuffers(1, &dummyUintBufferData_);
    gl::DeleteTextures(1, &dummyUintBufferTexture_);
    gl::DeleteTextures(1, &dummyUv2D_);
    for (auto& [key, m] : handed_) dropProgram(m);
    handed_.clear();
    for (MeshProgram& p : programs_) {
        deleteProgram(p.id);
        p = MeshProgram();
    }
    deleteProgram(wireProgram_);
    deleteProgram(wireLineProgram_);
    deleteProgram(bgProgram_);
    deleteProgram(splatProgram_);
    deleteProgram(splatColorProgram_);
    gl::DeleteBuffers(1, &splatData_);
    gl::DeleteBuffers(1, &splatOrder_);
    gl::DeleteTextures(1, &splatTexture_);
    gl::DeleteBuffers(1, &splatShData_);
    gl::DeleteTextures(1, &splatShTexture_);
    gl::DeleteFramebuffers(1, &splatColorFbo_);
    gl::DeleteTextures(1, &splatColorTexture_);
    gl::DeleteVertexArrays(1, &splatVao_);
    viewTargetDrop();
    viewTargetSwap();
    viewTargetDrop();
    if (captureFbo_[0]) { // (screenshots and recordings; --ui-serve's context outlives the Renderer)
        gl::DeleteFramebuffers(2, captureFbo_);
        gl::DeleteRenderbuffers(3, captureRb_);
        captureFbo_[0] = captureFbo_[1] = 0;
        captureW_ = captureH_ = 0;
    }
}

void Renderer::syncSplats(const SplatCloud& c, uint64_t version, bool viewColor) {
    if (version == splatVersion_ && viewColor == splatShWanted_) return;
    splatVersion_ = version;
    splatShWanted_ = viewColor;
    const GLint maxTexels = gl::maxTextureBufferTexels();
    const size_t n = std::min(c.size(), size_t(std::max(maxTexels, 0)) / 4);
    std::vector<glm::vec4> texels(n * 4);
    splatCenters_.resize(n);
    const glm::mat3 M(c.transform);
    for (size_t i = 0; i < n; ++i) {
        const glm::vec3 p = c.worldPosition(i);
        const glm::mat3 A = M * glm::mat3_cast(c.rotations[i]) *
                            glm::mat3(glm::vec3(c.scales[i].x, 0, 0), glm::vec3(0, c.scales[i].y, 0), glm::vec3(0, 0, c.scales[i].z));
        const glm::mat3 S = A * glm::transpose(A);
        splatCenters_[i] = p;
        texels[i * 4 + 0] = glm::vec4(p, c.opacities[i]);
        texels[i * 4 + 1] = glm::vec4(S[0][0], S[0][1], S[0][2], S[1][1]);
        texels[i * 4 + 2] = glm::vec4(S[1][2], S[2][2], 0.0f, 0.0f);
        texels[i * 4 + 3] = glm::vec4(c.color(i), 1.0f); // (clamped in the shader, after the view-dependent part)
    }
    gl::BindBuffer(GL_TEXTURE_BUFFER, splatData_);
    gl::BufferData(GL_TEXTURE_BUFFER, GLsizeiptr(texels.size() * sizeof(glm::vec4)), texels.data(), GL_STATIC_DRAW);
    gl::BindTexture(GL_TEXTURE_BUFFER, splatTexture_);
    gl::TexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, splatData_);
    // Bands 1-3 as half floats, 4 to a texel: 96 bytes a splat at degree 3. A cloud whose SH don't fit the buffer
    // limit shows its plain colour (never fewer splats).
    const size_t perSplat = size_t(3 * (c.shCount() - 1)), shTexels = (perSplat + 3) / 4;
    splatShDegree_ = 0;
    if (viewColor && shTexels > 0 && n * shTexels <= size_t(std::max(maxTexels, 0))) {
        std::vector<uint16_t> halves(n * shTexels * 4, 0);
        const size_t K = size_t(c.shCount());
        for (size_t i = 0; i < n; ++i)
            for (size_t j = 1; j < K; ++j)
                for (int ch = 0; ch < 3; ++ch)
                    halves[i * shTexels * 4 + (j - 1) * 3 + size_t(ch)] = glm::packHalf1x16(c.sh[i * K + j][ch]);
        gl::BindBuffer(GL_TEXTURE_BUFFER, splatShData_);
        gl::BufferData(GL_TEXTURE_BUFFER, GLsizeiptr(halves.size() * sizeof(uint16_t)), halves.data(), GL_STATIC_DRAW);
        gl::BindTexture(GL_TEXTURE_BUFFER, splatShTexture_);
        gl::TexBuffer(GL_TEXTURE_BUFFER, kRgba16f, splatShData_);
        splatShDegree_ = c.shDegree;
        splatShTexels_ = int(shTexels);
        splatShFrame_ = glm::transpose(glm::mat3_cast(c.transformRotation()));
    } else {
        gl::BindBuffer(GL_TEXTURE_BUFFER, splatShData_);
        gl::BufferData(GL_TEXTURE_BUFFER, 0, nullptr, GL_STATIC_DRAW); // (frees the last cloud's)
    }
    // The pre-pass's output: one view colour a splat (16 bytes), rows of up to 4096, refilled when the eye moves. Too many
    // rows for the driver: the splat shader evaluates the colour per corner (as before the pre-pass).
    GLint maxSize = 0;
    gl::GetIntegerv(0x0D33 /* GL_MAX_TEXTURE_SIZE */, &maxSize);
    const int width = std::max(1, std::min(4096, int(maxSize))), rows = int((n + size_t(width) - 1) / size_t(width));
    splatColorWidth_ = splatShDegree_ > 0 && rows <= maxSize ? width : 0;
    gl::BindTexture(GL_TEXTURE_2D, splatColorTexture_);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA32F), splatColorWidth_, splatColorWidth_ ? std::max(rows, 1) : 0, 0, GL_RGBA,
                   GL_FLOAT, nullptr);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    gl::BindTexture(GL_TEXTURE_2D, 0);
    if (splatColorWidth_) {
        GLint fbo = 0;
        gl::GetIntegerv(0x8CA6 /* GL_FRAMEBUFFER_BINDING */, &fbo);
        gl::BindFramebuffer(GL_FRAMEBUFFER, splatColorFbo_);
        gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, splatColorTexture_, 0);
        if (gl::CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) splatColorWidth_ = 0;
        gl::BindFramebuffer(GL_FRAMEBUFFER, GLuint(fbo));
    }
    splatColorFresh_ = false;
    gl::BindTexture(GL_TEXTURE_BUFFER, 0);
    gl::BindBuffer(GL_TEXTURE_BUFFER, 0);
    splatCount_ = GLsizei(n);
    lastSortView_ = glm::mat4(0.0f); // force a re-sort
}

void Renderer::drawSplats(const glm::mat4& view, const glm::mat4& proj, int fbWidth, int fbHeight, float opacity,
                          bool viewColor, bool perVertexSh) {
    if (splatCount_ == 0) return;
    // Back-to-front order, re-sorted only when the camera moves (16-bit counting sort).
    if (view != lastSortView_) {
        lastSortView_ = view;
        const size_t n = size_t(splatCount_);
        std::vector<float> depth(n);
        float lo = std::numeric_limits<float>::max(), hi = std::numeric_limits<float>::lowest();
        for (size_t i = 0; i < n; ++i) {
            const glm::vec3& p = splatCenters_[i];
            depth[i] = -(view[0][2] * p.x + view[1][2] * p.y + view[2][2] * p.z + view[3][2]);
            lo = std::min(lo, depth[i]);
            hi = std::max(hi, depth[i]);
        }
        const float scale = hi > lo ? 65535.0f / (hi - lo) : 0.0f;
        std::vector<uint32_t> count(65537, 0);
        std::vector<uint16_t> key(n);
        for (size_t i = 0; i < n; ++i) {
            key[i] = uint16_t(65535 - int((depth[i] - lo) * scale)); // far first
            ++count[size_t(key[i]) + 1];
        }
        for (size_t k = 1; k < count.size(); ++k) count[k] += count[k - 1];
        splatSorted_.resize(n);
        for (size_t i = 0; i < n; ++i) splatSorted_[count[key[i]]++] = uint32_t(i);
        gl::BindBuffer(GL_ARRAY_BUFFER, splatOrder_);
        gl::BufferData(GL_ARRAY_BUFFER, GLsizeiptr(n * sizeof(uint32_t)), splatSorted_.data(), GL_STREAM_DRAW);
        gl::BindBuffer(GL_ARRAY_BUFFER, 0);
    }
    const int shDegree = viewColor ? splatShDegree_ : 0;
    const int colorSource = shDegree == 0 ? 0 : perVertexSh || splatColorWidth_ == 0 ? 2 : 1;
    const glm::vec3 eye(glm::inverse(view)[3]);
    const auto shUniforms = [&](GLuint prog) {
        gl::Uniform1i(gl::GetUniformLocation(prog, "uSplats"), 0);
        gl::Uniform1i(gl::GetUniformLocation(prog, "uSplatSH"), 1);
        gl::Uniform1i(gl::GetUniformLocation(prog, "uShDegree"), shDegree);
        gl::Uniform1i(gl::GetUniformLocation(prog, "uShTexels"), splatShTexels_);
        gl::UniformMatrix3fv(gl::GetUniformLocation(prog, "uShFrame"), 1, GL_FALSE, glm::value_ptr(splatShFrame_));
        gl::Uniform3fv(gl::GetUniformLocation(prog, "uEye"), 1, glm::value_ptr(eye));
        gl::Uniform1i(gl::GetUniformLocation(prog, "uSplatColorWidth"), std::max(splatColorWidth_, 1));
    };
    if (shDegree > 0) {
        gl::ActiveTexture(GL_TEXTURE1);
        gl::BindTexture(GL_TEXTURE_BUFFER, splatShTexture_);
        gl::ActiveTexture(GL_TEXTURE0);
        gl::BindTexture(GL_TEXTURE_BUFFER, splatTexture_);
    }
    // The view colours, once a splat, when the eye has moved (they depend on nothing else the camera does).
    if (colorSource == 1 && (!splatColorFresh_ || eye != splatColorEye_)) {
        splatColorFresh_ = true;
        splatColorEye_ = eye;
        GLint fbo = 0, viewport[4] = {}, scissor = 0;
        gl::GetIntegerv(0x8CA6 /* GL_FRAMEBUFFER_BINDING */, &fbo);
        gl::GetIntegerv(0x0BA2 /* GL_VIEWPORT */, viewport);
        gl::GetIntegerv(GL_SCISSOR_TEST, &scissor);
        gl::BindFramebuffer(GL_FRAMEBUFFER, splatColorFbo_);
        gl::Viewport(0, 0, splatColorWidth_, (splatCount_ + splatColorWidth_ - 1) / splatColorWidth_);
        gl::Disable(GL_SCISSOR_TEST);
        gl::Disable(GL_DEPTH_TEST);
        gl::Disable(GL_BLEND);
        gl::UseProgram(splatColorProgram_);
        shUniforms(splatColorProgram_);
        gl::Uniform1i(gl::GetUniformLocation(splatColorProgram_, "uSplatCount"), splatCount_);
        gl::BindVertexArray(emptyVao_);
        gl::DrawArrays(GL_TRIANGLES, 0, 3);
        gl::BindFramebuffer(GL_FRAMEBUFFER, GLuint(fbo));
        gl::Viewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        if (scissor) gl::Enable(GL_SCISSOR_TEST);
    }
    gl::UseProgram(splatProgram_);
    gl::UniformMatrix4fv(gl::GetUniformLocation(splatProgram_, "uView"), 1, GL_FALSE, glm::value_ptr(view));
    gl::UniformMatrix4fv(gl::GetUniformLocation(splatProgram_, "uProj"), 1, GL_FALSE, glm::value_ptr(proj));
    gl::Uniform2f(gl::GetUniformLocation(splatProgram_, "uViewport"), float(fbWidth), float(fbHeight));
    gl::Uniform1f(gl::GetUniformLocation(splatProgram_, "uOpacity"), opacity);
    gl::Uniform1i(gl::GetUniformLocation(splatProgram_, "uColorSource"), colorSource);
    shUniforms(splatProgram_);
    gl::Uniform1i(gl::GetUniformLocation(splatProgram_, "uSplatColor"), 2);
    if (colorSource == 1) {
        gl::ActiveTexture(kTexture2);
        gl::BindTexture(GL_TEXTURE_2D, splatColorTexture_);
        gl::ActiveTexture(GL_TEXTURE0);
    }
    gl::ActiveTexture(GL_TEXTURE0);
    gl::BindTexture(GL_TEXTURE_BUFFER, splatTexture_);
    gl::Enable(GL_DEPTH_TEST);
    gl::DepthMask(GL_FALSE);
    gl::Enable(GL_BLEND);
    gl::BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    gl::BindVertexArray(splatVao_);
    gl::DrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, splatCount_);
    gl::BindVertexArray(0);
    gl::Disable(GL_BLEND);
    gl::DepthMask(GL_TRUE);
    gl::BindTexture(GL_TEXTURE_BUFFER, 0);
    if (shDegree > 0) {
        gl::ActiveTexture(GL_TEXTURE1);
        gl::BindTexture(GL_TEXTURE_BUFFER, 0);
        gl::ActiveTexture(kTexture2);
        gl::BindTexture(GL_TEXTURE_2D, 0);
        gl::ActiveTexture(GL_TEXTURE0);
    }
}

namespace {

// Signed curvature at vertex `v`: how far the neighbour average sits above (crease, > 0) or below (ridge, < 0)
// the surface, relative to the local edge length (Mesh::curvatureAt).
float curvatureAt(const Mesh& mesh, uint32_t v) { return mesh.curvatureAt(v); }

using Runs = std::vector<std::pair<uint32_t, uint32_t>>;

// Uploads the GPU index ranges `runs` of one vertex array (`allocate` sizes it to `count` elements first):
// fill(begin, end, dst) writes those elements, in GPU order, to dst. The runs are cut into pieces of a few
// thousand elements filled in parallel (a dab's runs are short, so per run would be one thread), batched
// through `staging` so a full upload never copies the whole array at once. Pieces start on block boundaries.
// With `changed` (a flag per UploadOrder block, set by fill), only the blocks flagged are sent.
template <class Fill>
void uploadGathered(std::vector<uint8_t>& staging, GLuint buffer, size_t elementSize, size_t count, bool allocate,
                    const Runs& runs, const Fill& fill, const std::vector<uint8_t>* changed = nullptr, GLenum usage = GL_DYNAMIC_DRAW) {
    constexpr uint32_t kPiece = 2048, kBatch = 1u << 18;
    gl::BindBuffer(GL_ARRAY_BUFFER, buffer);
    if (allocate) gl::BufferData(GL_ARRAY_BUFFER, GLsizeiptr(count * elementSize), nullptr, usage);
    struct Piece {
        uint32_t begin, end;
        size_t offset; // in staging, bytes
    };
    std::vector<Piece> pieces;
    auto flush = [&]() {
        if (pieces.empty()) return;
        poolFor(pieces.size(), [&](size_t i0, size_t i1) {
            for (size_t i = i0; i < i1; ++i) fill(pieces[i].begin, pieces[i].end, staging.data() + pieces[i].offset);
        }, 1, 2);
        // One upload per stretch of adjacent (changed) elements; adjacent pieces are adjacent in staging too.
        uint32_t from = 0, to = 0;
        size_t fromOffset = 0;
        auto send = [&]() {
            if (to > from)
                gl::BufferSubData(GL_ARRAY_BUFFER, GLintptr(size_t(from) * elementSize), GLsizeiptr(size_t(to - from) * elementSize),
                                  staging.data() + fromOffset);
            from = to = 0;
        };
        for (const Piece& p : pieces)
            for (uint32_t b = p.begin; b < p.end; b = std::min(p.end, (b & ~(UploadOrder::kBlock - 1)) + UploadOrder::kBlock)) {
                const uint32_t e = std::min(p.end, (b & ~(UploadOrder::kBlock - 1)) + UploadOrder::kBlock);
                if (changed && !(*changed)[b >> UploadOrder::kBlockShift]) continue;
                if (b != to || to == from) {
                    send();
                    from = b;
                    fromOffset = p.offset + size_t(b - p.begin) * elementSize;
                }
                to = e;
            }
        send();
        pieces.clear();
    };
    // A whole array: written straight into the mapped buffer, in parallel (no staging copy).
    if (allocate && runs.size() == 1 && runs[0].first == 0 && runs[0].second == count && count > 0) {
        if (auto* dst = static_cast<uint8_t*>(gl::MapBufferRange(GL_ARRAY_BUFFER, 0, GLsizeiptr(count * elementSize),
                                                                 GL_MAP_WRITE_BIT | GL_MAP_INVALIDATE_BUFFER_BIT))) {
            poolFor(count, [&](size_t b, size_t e) { fill(uint32_t(b), uint32_t(e), dst + b * elementSize); }, kPiece);
            if (gl::UnmapBuffer(GL_ARRAY_BUFFER)) return;
            // (The data was lost, which drivers may do on a mode switch: sent the usual way below.)
        }
    }
    size_t used = 0;
    staging.resize(size_t(std::min<size_t>(kBatch, count)) * elementSize);
    for (const auto& [b, e] : runs)
        for (uint32_t c = b; c < e; c += kPiece) {
            const uint32_t ce = std::min(e, c + kPiece);
            if (used + (ce - c) > kBatch) {
                flush();
                used = 0;
            }
            if ((used + (ce - c)) * elementSize > staging.size()) staging.resize((used + (ce - c)) * elementSize);
            pieces.push_back({c, ce, used * elementSize});
            used += ce - c;
        }
    flush();
}

// fill() for uploadGathered: fn(mesh vertex) for every slot.
template <class T, class F>
auto gatherWith(std::span<const uint32_t> order, F fn) {
    return [order, fn](uint32_t b, uint32_t e, void* dst) {
        T* out = static_cast<T*>(dst);
        for (uint32_t i = b; i < e; ++i) out[i - b] = fn(order[i]);
    };
}

// The mesh's bounding box (every vertex), in parallel.
AABB meshBounds(const Mesh& mesh) {
    constexpr size_t kBlock = size_t(1) << 16;
    const size_t n = mesh.vertexCount();
    std::vector<AABB> parts((n + kBlock - 1) / kBlock);
    poolFor(n, [&](size_t b, size_t e) {
        AABB box;
        for (size_t i = b; i < e; ++i) box.expand(mesh.positions[i]);
        parts[b / kBlock] = box;
    }, kBlock);
    AABB box;
    for (const AABB& p : parts)
        if (p.valid()) box.expand(p);
    return box;
}

// Index of the edge a-b (either direction) in triangle `tri` (edge k joins corners k and k + 1), or -1.
int edgeIndex(const glm::uvec3& tri, uint32_t a, uint32_t b) {
    for (int k = 0; k < 3; ++k)
        if ((tri[k] == a && tri[(k + 1) % 3] == b) || (tri[k] == b && tri[(k + 1) % 3] == a)) return k;
    return -1;
}

// The edge of triangle t the wireframe leaves out: the diagonal inside its quad, unless the other half is
// hidden (then it is the visible outline). -1: none.
int hiddenDiagonal(const Mesh& mesh, uint32_t t) {
    const uint32_t u = mesh.quadPartnerAt(t);
    return u != Mesh::kNoQuad && !mesh.triangleHidden(u) ? mesh.quadDiagonal(t, u) : -1;
}

} // namespace

// The lighting of an environment is built on a worker thread (decode, prefilter, SH9: a few hundred ms); the view
// keeps the environment it has until the new one is ready (the very first one is waited for).
struct Renderer::EnvJob {
    int index = -1;
    EnvironmentInfo info; // (a copy: the list may change while the worker reads the file)
    std::string error;
    std::atomic<bool> done{false};
    bool ok = false;
    EnvironmentLighting light;
};

size_t Renderer::cardRoomBytes(uint32_t id) const {
    for (const MeshSlot& s : slots_)
        if (s.id == id && s.order.size()) return CardKept::bytesFor(s.order.size());
    return 0;
}

bool Renderer::outOfMemory(uint32_t id) const {
    for (const MeshSlot& s : slots_)
        if (s.id == id) return s.outOfMemory;
    return false;
}

void Renderer::syncScene(const std::vector<SceneMesh>& scene) {
    syncLitSpheres();
    if (envJob_ && envJob_->done) ensureEnvironment(envJob_->index); // (a new environment is ready: upload it)
    // Free the slots of Parts that are gone (deleted, merged, a new scene).
    for (auto it = slots_.begin(); it != slots_.end();) {
        const bool live = std::any_of(scene.begin(), scene.end(), [&](const SceneMesh& m) { return m.id == it->id; });
        if (live) {
            ++it;
            continue;
        }
        if (spreading() && spread_.up.id == it->id) spreadEnd("the Part is gone"); // (its number may come again)
        freeSlot(*it);
        it = slots_.erase(it);
    }
    drawList_.clear();
    proxyPending_ = false;
    activeLitSphere_ = kLitSphereScene;
    std::vector<uint32_t> synced; // linked Parts (#94): one mesh, uploaded once (as the active one, if it's one of them)
    for (const SceneMesh& m : scene) {
        if (m.active) activeLitSphere_ = m.litsphere; // (hidden or not: the screen stroke follows the active Part's material)
        if (!m.visible || !m.mesh) continue; // hidden: keeps its dirty state until shown
        if (std::find(synced.begin(), synced.end(), m.id) == synced.end()) {
            synced.push_back(m.id);
            const SceneMesh* first = &m;
            for (const SceneMesh& o : scene)
                if (o.id == m.id && o.visible && o.active) first = &o;
            MeshSlot& ms = slot(m.id);
            ms.overlay = first->active ? first->overlay : nullptr;
            ms.textureIgnoresColors = first->mesh->texture && first->mesh->texture->ignoreVertexColor; // (Texture.h)
            sync(ms, *first->mesh, first->normalMap, first->wireframe && first->active, first->pbr, first->hideMicro);
        }
        drawList_.push_back({m.id, m.active, m.flat, m.litsphere, m.model != glm::mat4(1.0f), m.model, m.glass, m.glass.active() ? 0.0f : m.ghost});
    }
}

// What turns normals (carried by the model's matrix as if it were a rotation and an even scale) into the true ones
// when the matrix stretches: (M^T M)^-1 times its geometric mean, so a rotation or an even scale gives the identity.
glm::mat3 Renderer::normalFixFor(const glm::mat3& m) {
    const glm::mat3 mtm = glm::transpose(m) * m;
    const float det = glm::determinant(mtm);
    if (!(det > 1e-20f)) return glm::mat3(1.0f);
    const glm::mat3 fix = glm::inverse(mtm) * std::cbrt(det);
    const glm::mat3 one(1.0f);
    float off = 0.0f;
    for (int c = 0; c < 3; ++c)
        for (int r = 0; r < 3; ++r) off = std::max(off, std::abs(fix[c][r] - one[c][r]));
    return off < 1e-5f ? one : fix; // (even scales keep exactly the identity the shaders were given before)
}

void Renderer::drawItem(const MeshSlot& s, const DrawItem& item, const RenderSettings& settings) {
    // Glass has its own passes (drawGlassParts): the opaque passes skip the glass Parts and they skip the opaque ones; the
    // opaque depth pass before the glass pass (3) draws the opaque Parts again, depth only.
    if (item.glassDraw != (glassPass_ != 0 && glassPass_ != 3)) return;
    if (!item.moved) {
        drawSlot(s, item.active, item.flat, item.litsphere, settings);
        return;
    }
    const glm::mat4 view = frameView_;
    const CullView cull = frameCull_;
    frameView_ = view * item.model;
    frameNormalFix_ = normalFixFor(glm::mat3(item.model));
    frameCull_ = CullView::from(frameView_, frameProj_);
    frameCull_.backfaces = cull.backfaces;
    // A mirror copy (its matrix reflects): its triangles wind the other way on screen, so the front face turns with it.
    const bool mirrored = glm::determinant(glm::mat3(item.model)) < 0.0f;
    if (mirrored) gl::FrontFace(GL_CW);
    drawSlot(s, item.active, item.flat, item.litsphere, settings);
    if (mirrored) gl::FrontFace(GL_CCW);
    frameView_ = view;
    frameNormalFix_ = glm::mat3(1.0f);
    frameCull_ = cull;
}

// ---------------------------------------------------------------------------
// Glass (core/PartGlass.h)
// ---------------------------------------------------------------------------

namespace {
constexpr GLenum kGlassLess = 0x0201, kGlassDepthComponent = 0x1902, kGlassR8 = 0x8229, kDrawFramebufferBinding = 0x8CA6;
} // namespace

void Renderer::freeBackDepth() {
    if (backDepthFbo_) gl::DeleteFramebuffers(1, &backDepthFbo_);
    if (backDepthRb_) gl::DeleteRenderbuffers(1, &backDepthRb_);
    if (backDepthTex_) gl::DeleteTextures(1, &backDepthTex_);
    backDepthFbo_ = backDepthRb_ = backDepthTex_ = 0;
    backDepthW_ = backDepthH_ = 0;
    backDepthReady_ = false;
}

// The target the glass Parts' back faces draw their depth into: a depth texture the size of the view (a one-channel
// colour target beside it, so the target is complete on every driver). Made when glass first shows, freed when the
// last glass Part goes. False when the driver can't (or SF_GLASS_NO_THICKNESS=1, to try that path): the glass is then
// clear, without the thickness tint.
bool Renderer::ensureBackDepth(int width, int height) {
    const char* noThickness = std::getenv("SF_GLASS_NO_THICKNESS"); // =1: try the path of a chip that can't (tests)
    if (noThickness && *noThickness && *noThickness != '0') {
        if (backDepthTex_) freeBackDepth();
        return false;
    }
    if (backDepthTex_ && width == backDepthW_ && height == backDepthH_) return true;
    if (width == backDepthFailedW_ && height == backDepthFailedH_) return false; // (not every frame again)
    freeBackDepth();
    bool ok = width > 0 && height > 0;
    if (ok) {
        GLint previous = 0;
        gl::GetIntegerv(kDrawFramebufferBinding, &previous);
        gl::ActiveTexture(kTexture13);
        gl::GenTextures(1, &backDepthTex_);
        gl::BindTexture(GL_TEXTURE_2D, backDepthTex_);
        gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_DEPTH_COMPONENT24), width, height, 0, kGlassDepthComponent, GL_UNSIGNED_INT, nullptr);
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_NEAREST));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_NEAREST));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GLint(GL_CLAMP_TO_EDGE));
        gl::BindTexture(GL_TEXTURE_2D, 0);
        gl::ActiveTexture(GL_TEXTURE0);
        gl::GenRenderbuffers(1, &backDepthRb_);
        gl::BindRenderbuffer(GL_RENDERBUFFER, backDepthRb_);
        gl::RenderbufferStorage(GL_RENDERBUFFER, kGlassR8, width, height);
        gl::GenFramebuffers(1, &backDepthFbo_);
        gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, backDepthFbo_);
        gl::FramebufferRenderbuffer(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, backDepthRb_);
        gl::FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, backDepthTex_, 0);
        ok = gl::CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE && gl::GetError() == GL_NO_ERROR;
        gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(previous));
    }
    if (!ok) {
        freeBackDepth();
        backDepthFailedW_ = width;
        backDepthFailedH_ = height;
        SDL_Log("Glass: no depth target for the thickness tint on this graphics chip; glass draws clear");
        return false;
    }
    backDepthW_ = width;
    backDepthH_ = height;
    backDepthFailedW_ = backDepthFailedH_ = 0;
    return true;
}

void Renderer::freeSceneColor() {
    if (sceneColorFbo_) gl::DeleteFramebuffers(1, &sceneColorFbo_);
    if (sceneColorTex_) gl::DeleteTextures(1, &sceneColorTex_);
    sceneColorFbo_ = sceneColorTex_ = 0;
    sceneColorW_ = sceneColorH_ = 0;
    sceneColorReady_ = false;
}

void Renderer::freeSceneDepth() {
    if (sceneDepthFbo_) gl::DeleteFramebuffers(1, &sceneDepthFbo_);
    if (sceneDepthRb_) gl::DeleteRenderbuffers(1, &sceneDepthRb_);
    if (sceneDepthTex_) gl::DeleteTextures(1, &sceneDepthTex_);
    sceneDepthFbo_ = sceneDepthRb_ = sceneDepthTex_ = 0;
    sceneDepthW_ = sceneDepthH_ = 0;
    sceneDepthReady_ = false;
}

// The target the opaque Parts' depth pass draws into while a glass Part is visible (draw(): glassPass_ 3): a depth texture
// the size of the target, depth-only with no draw buffer (the shadow pass's shape, render/Occlusion.cpp), with a one-channel
// colour target added only if the driver wants one to be complete. False when it can't: the colour alone refracts.
bool Renderer::ensureSceneDepth(int width, int height) {
    if (sceneDepthTex_ && width == sceneDepthW_ && height == sceneDepthH_) return true;
    if (width == sceneDepthFailedW_ && height == sceneDepthFailedH_) return false; // (not every frame again)
    freeSceneDepth();
    bool ok = width > 0 && height > 0;
    if (ok) {
        GLint previous = 0;
        gl::GetIntegerv(kDrawFramebufferBinding, &previous);
        gl::ActiveTexture(kTexture15);
        gl::GenTextures(1, &sceneDepthTex_);
        gl::BindTexture(GL_TEXTURE_2D, sceneDepthTex_);
        gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_DEPTH_COMPONENT24), width, height, 0, kGlassDepthComponent, GL_UNSIGNED_INT, nullptr);
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_NEAREST));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_NEAREST));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GLint(GL_CLAMP_TO_EDGE));
        gl::BindTexture(GL_TEXTURE_2D, 0);
        gl::ActiveTexture(GL_TEXTURE0);
        gl::GenFramebuffers(1, &sceneDepthFbo_);
        gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, sceneDepthFbo_);
        gl::FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, sceneDepthTex_, 0);
        const GLenum none = 0;
        gl::DrawBuffers(1, &none);
        ok = gl::CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        if (!ok) { // (a driver that wants a colour buffer: the back-depth target's shape)
            gl::GenRenderbuffers(1, &sceneDepthRb_);
            gl::BindRenderbuffer(GL_RENDERBUFFER, sceneDepthRb_);
            gl::RenderbufferStorage(GL_RENDERBUFFER, kGlassR8, width, height);
            gl::FramebufferRenderbuffer(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, sceneDepthRb_);
            const GLenum first = GL_COLOR_ATTACHMENT0;
            gl::DrawBuffers(1, &first);
            ok = gl::CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        }
        ok = ok && gl::GetError() == GL_NO_ERROR;
        gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(previous));
    }
    if (!ok) {
        freeSceneDepth();
        sceneDepthFailedW_ = width;
        sceneDepthFailedH_ = height;
        SDL_Log("Glass: no depth target for the refraction on this graphics chip; a Part in front of glass may show through it bent");
        return false;
    }
    sceneDepthW_ = width;
    sceneDepthH_ = height;
    sceneDepthFailedW_ = sceneDepthFailedH_ = 0;
    return true;
}

// The opaque scene for the refraction: the frame so far (readFbo, the target draw() is drawing into, multisampled or
// not) copied into an RGBA8 texture the size of the target, the view's rectangle only; with `mips` (a frosted Part is
// visible) its mip chain is built for the blur. Made when glass first shows, freed when the last glass Part goes.
// False when the driver can't (SF_GLASS_NO_REFRACTION=1 tries that path): the scene behind is then seen straight.
bool Renderer::copySceneColor(GLuint readFbo, int width, int height, bool mips) {
    const char* off = std::getenv("SF_GLASS_NO_REFRACTION"); // =1: the look without refraction (tests, a chip that can't copy)
    if (off && *off && *off != '0') {
        if (sceneColorTex_) freeSceneColor();
        return false;
    }
    if (width == sceneColorFailedW_ && height == sceneColorFailedH_ && readFbo == sceneColorFailedFbo_) return false; // (not every frame again)
    if (!sceneColorTex_ || width != sceneColorW_ || height != sceneColorH_) {
        freeSceneColor();
        if (width <= 0 || height <= 0) return false;
        gl::ActiveTexture(kTexture14);
        gl::GenTextures(1, &sceneColorTex_);
        gl::BindTexture(GL_TEXTURE_2D, sceneColorTex_);
        gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_LINEAR_MIPMAP_LINEAR));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_LINEAR));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GLint(GL_CLAMP_TO_EDGE));
        gl::GenerateMipmap(GL_TEXTURE_2D); // (allocates the chain: a sample at a level never built reads nothing)
        gl::BindTexture(GL_TEXTURE_2D, 0);
        gl::ActiveTexture(GL_TEXTURE0);
        gl::GenFramebuffers(1, &sceneColorFbo_);
        gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, sceneColorFbo_);
        gl::FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sceneColorTex_, 0);
        const bool ok = gl::CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE && gl::GetError() == GL_NO_ERROR;
        gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, readFbo);
        if (!ok) {
            freeSceneColor();
            sceneColorFailedW_ = width;
            sceneColorFailedH_ = height;
            sceneColorFailedFbo_ = readFbo;
            SDL_Log("Glass: no colour target for the refraction on this graphics chip; the scene behind glass is seen straight");
            return false;
        }
        sceneColorW_ = width;
        sceneColorH_ = height;
    }
    // The view's rectangle, same size both sides (a multisampled frame resolves in the copy).
    const int x = int(frameViewport_.x), y = int(frameViewport_.y), w = int(frameViewport_.z), h = int(frameViewport_.w);
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, readFbo);
    gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, sceneColorFbo_);
    gl::Disable(GL_SCISSOR_TEST);
    gl::BlitFramebuffer(x, y, x + w, y + h, x, y, x + w, y + h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    const GLenum e = gl::GetError();
    gl::BindFramebuffer(GL_FRAMEBUFFER, readFbo);
    if (frameViewport_.z < float(width) || frameViewport_.w < float(height)) gl::Enable(GL_SCISSOR_TEST); // (draw(): an inset view keeps its scissor)
    if (e != GL_NO_ERROR) { // (a window target whose format the driver won't resolve into a texture: as slice 1 drew it)
        freeSceneColor();
        sceneColorFailedW_ = width;
        sceneColorFailedH_ = height;
        sceneColorFailedFbo_ = readFbo;
        SDL_Log("Glass: copying the frame for the refraction failed (GL error 0x%04x); the scene behind glass is seen straight", unsigned(e));
        return false;
    }
    if (mips) {
        gl::ActiveTexture(kTexture14);
        gl::BindTexture(GL_TEXTURE_2D, sceneColorTex_);
        gl::GenerateMipmap(GL_TEXTURE_2D);
        gl::BindTexture(GL_TEXTURE_2D, 0);
        gl::ActiveTexture(GL_TEXTURE0);
    }
    sceneColorFailedW_ = sceneColorFailedH_ = 0;
    sceneColorFailedFbo_ = 0;
    return true;
}

void Renderer::setGlassUniforms(const MeshProgram& p, const MeshSlot& s) const {
    const PartGlass& g = glassCur_;
    const float size = s.box.valid() ? glm::length(s.box.max - s.box.min) : 1.0f;
    const bool thickness = glassPass_ == 1 && backDepthReady_;
    // The length of glass that gives the full tint: `depth` quarter-sizes of the Part, in view-space units.
    const float length = thickness ? g.depth * kGlassWallFraction * size * glassScale_ : 0.0f;
    gl::Uniform4fv(p.glass, 1, glm::value_ptr(glm::vec4(g.transmission, glassF0(g.ior), length, thickness ? 1.0f : 0.0f)));
    gl::Uniform3fv(p.glassTint, 1, glm::value_ptr(g.tint));
    const bool orthographic = frameProj_[3][3] == 1.0f;
    gl::Uniform3fv(p.projZ, 1, glm::value_ptr(glm::vec3(frameProj_[2][2], frameProj_[3][2], orthographic ? 1.0f : 0.0f)));
    // The refraction: the scene copy is there, the thickness to assume where no back face is behind (a wall's worth of
    // this Part), the roughness, and 1 / ior for refract().
    const bool refraction = glassPass_ == 1 && sceneColorReady_;
    static const bool debug = std::getenv("SF_GLASS_DEBUG") != nullptr; // =1: green where the scene refracts, magenta where the depth check stopped it
    gl::Uniform4fv(p.refract, 1, glm::value_ptr(glm::vec4(refraction ? (sceneDepthReady_ ? (debug ? 3.0f : 2.0f) : 1.0f) : 0.0f, kGlassWallFraction * size * glassScale_,
                                                          std::clamp(g.roughness, 0.0f, 1.0f), 1.0f / std::max(g.ior, 1.0f))));
    gl::UniformMatrix4fv(p.invProj, 1, GL_FALSE, glm::value_ptr(glm::inverse(frameProj_)));
    gl::ActiveTexture(p.backDepthUnit);
    gl::BindTexture(GL_TEXTURE_2D, thickness ? backDepthTex_ : 0);
    gl::ActiveTexture(p.sceneUnit);
    gl::BindTexture(GL_TEXTURE_2D, refraction ? sceneColorTex_ : 0);
    gl::ActiveTexture(p.sceneDepthUnit);
    gl::BindTexture(GL_TEXTURE_2D, refraction && sceneDepthReady_ ? sceneDepthTex_ : 0);
    gl::ActiveTexture(GL_TEXTURE0);
}

// The glass Parts, farthest first (by where their bounds' centre is in front of the eye: exact for Parts that don't
// interleave, which is what a one-sort-per-Part pass can give): each draws its back faces' depth (for the tint),
// then its back faces and its front faces blended over everything drawn so far. Nothing is written to the depth
// buffer, so what is behind one glass Part stays visible through the next.
void Renderer::drawGlassParts(std::vector<DrawItem*>& items, int targetWidth, int targetHeight, const RenderSettings& settings) {
    auto findSlot = [this](uint32_t id) -> const MeshSlot* {
        for (const auto& s : slots_)
            if (s.id == id) return &s;
        return nullptr;
    };
    std::vector<float> distance;
    distance.reserve(items.size());
    for (const DrawItem* item : items) {
        const MeshSlot* s = findSlot(item->id);
        const glm::vec3 centre = s && s->box.valid() ? 0.5f * (s->box.min + s->box.max) : glm::vec3(0.0f);
        distance.push_back(-(frameView_ * item->model * glm::vec4(centre, 1.0f)).z);
    }
    GLint previous = 0;
    gl::GetIntegerv(kDrawFramebufferBinding, &previous);
    backDepthReady_ = ensureBackDepth(targetWidth, targetHeight);
    // The opaque scene so far, once, for every glass Part's refraction (a glass Part seen through another shows the
    // opaque scene behind both: no glass through glass); its mips only when a frosted one is visible.
    bool frosted = false;
    for (const DrawItem* item : items) frosted = frosted || item->glass.roughness > 0.01f;
    sceneColorReady_ = settings.glassRefraction && !thumbnailPass_ && copySceneColor(GLuint(previous), targetWidth, targetHeight, frosted);
    if (!settings.glassRefraction) {
        if (sceneColorTex_) freeSceneColor();
        if (sceneDepthTex_) freeSceneDepth();
    }
    sceneDepthReady_ = sceneDepthReady_ && sceneColorReady_; // (the depth pass ran in draw(); only worth anything with the colour)
    glassRefractionLast_ = sceneColorReady_;
    if (static const bool log = std::getenv("SF_GLASS_LOG") != nullptr; log) // SF_GLASS_LOG=1: what each glass pass did
        SDL_Log("glass pass: %zu Parts, refraction setting %d, frame copy %d (depth %d), frosted %d, thumbnail %d", items.size(),
                int(settings.glassRefraction), int(sceneColorReady_), int(sceneDepthReady_), int(frosted), int(thumbnailPass_));
    keepBackfaces_ = true;
    for (const size_t k : glassDrawOrder(distance)) {
        const DrawItem& item = *items[k];
        const MeshSlot* s = findSlot(item.id);
        if (!s) continue;
        glassCur_ = item.glass;
        glassScale_ = item.moved ? std::cbrt(std::abs(glm::determinant(glm::mat3(item.model)))) : 1.0f;
        if (backDepthReady_) { // the back faces' depth alone, this Part's
            gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, backDepthFbo_);
            gl::ColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
            gl::DepthMask(GL_TRUE);
            gl::Clear(GL_DEPTH_BUFFER_BIT);
            gl::DepthFunc(kGlassLess);
            glassPass_ = 2;
            xrayCull_ = GL_FRONT;
            drawItem(*s, item, settings);
            gl::DepthFunc(GL_LEQUAL);
            gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(previous));
        }
        gl::Enable(GL_BLEND);
        gl::BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        gl::ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE); // (the alpha channel carries the shadows' facing: left alone)
        gl::DepthMask(GL_FALSE);
        glassPass_ = 1;
        for (GLenum cull : {GL_FRONT, GL_BACK}) { // back faces, then front faces
            xrayCull_ = cull;
            drawItem(*s, item, settings);
        }
    }
    xrayCull_ = 0;
    glassPass_ = 0;
    keepBackfaces_ = false;
    gl::ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl::DepthMask(GL_TRUE);
    gl::Disable(GL_BLEND);
    gl::CullFace(GL_BACK);
    sceneColorReady_ = sceneDepthReady_ = false; // (the copy is this frame's)
    for (GLenum unit : {kTexture15, kTexture14, kTexture13, kTexture7, kTexture6, kTexture5}) {
        gl::ActiveTexture(unit);
        gl::BindTexture(GL_TEXTURE_2D, 0);
    }
    gl::ActiveTexture(GL_TEXTURE0);
}

// The packed vertices of dirtyRuns_ (all of them when `full`, which also sizes the buffer). A vertex that left
// the position grid (sculpting outwards) gets the mesh a new grid and every vertex re-sent.
void Renderer::uploadVertices(MeshSlot& s, const Mesh& mesh, bool full) {
    const size_t ns = s.order.size();
    const size_t nb = (ns + UploadOrder::kBlock - 1) / UploadOrder::kBlock;
    const std::span<const uint32_t> order = s.order.fromGpu();
    std::atomic<bool> outside{false};
    const bool normals = mesh.normals.size() == mesh.vertexCount();
    const uint32_t nv = uint32_t(mesh.vertexCount());
    for (const auto& [b, e] : dirtyRuns_) s.packedSlots += e - b;
    s.sentCurvature.resize(nv);
    uint16_t* sent = s.sentCurvature.data();
    // Per block, hashes of what it last sent (positions; normals and curvature): a block a dab marked but didn't
    // change (paint, mask) isn't sent again, and a cluster whose positions didn't move keeps its bounds and proxy.
    s.blockHash.resize(nb * 2, 0);
    s.blockBox.resize(nb);
    blockChanged_.assign(nb, 0);
    blockMoved_.assign(nb, 0);
    bool everything = full;
    const float* ready = full ? nullptr : mesh.dirtyCurvature(); // (made with an undo's normals)
    auto fill = [&](uint32_t b, uint32_t e, void* dst) {
        PackedVertex* out = static_cast<PackedVertex*>(dst);
        bool inside = true;
        uint64_t hp = 0, hn = 0;
        AABB box;
        for (uint32_t i = b; i < e; ++i) {
            const uint32_t v = order[i];
            PackedVertex pv{}; // packed here and stored once: `out` may be mapped GPU memory, slow to read back
            if (v < nv) { // (else a vertex dynamic topology removed, which only patched clusters named)
                inside &= packVertex(s.grid, mesh.positions[v], normals ? mesh.normals[v] : glm::vec3(0.0f, 0.0f, 1.0f),
                                     ready && mesh.vertexDirty(v) ? ready[v] : curvatureAt(mesh, v), pv);
                // Only the vertex's first slot writes: its copies in other clusters may be packed on another thread
                // at the same time (the same value, but a data race; ThreadSanitizer, 11-05).
                if (s.order.toGpu(v) == i) sent[v] = uint16_t(pv.normal >> 22);
                box.expand(mesh.positions[v]);
            }
            out[i - b] = pv;
            hp = (hp ^ (uint64_t(pv.pos[0]) | uint64_t(pv.pos[1]) << 32)) * 0x100000001B3ull + i;
            hn = (hn ^ pv.normal) * 0x100000001B3ull + i;
            if ((i + 1) % UploadOrder::kBlock == 0 || i + 1 == e) {
                const size_t g = i >> UploadOrder::kBlockShift;
                blockMoved_[g] = everything || s.blockHash[g * 2] != hp;
                blockChanged_[g] = blockMoved_[g] || s.blockHash[g * 2 + 1] != hn;
                s.blockHash[g * 2] = hp;
                s.blockHash[g * 2 + 1] = hn;
                s.blockBox[g] = box;
                hp = hn = 0;
                box = AABB();
            }
        }
        if (!inside) outside.store(true, std::memory_order_relaxed);
    };
    // STATIC_DRAW: a stroke lands in this buffer by a copy inside the card (spreadSwap). With DYNAMIC_DRAW the first draw after each such copy took 34 to 40 ms
    // at 28M, however little was copied (Windows, NVIDIA); with STATIC_DRAW 0.4.
    uploadGathered(staging_, s.vertexBuffer, sizeof(PackedVertex), ns, full, dirtyRuns_, fill, &blockChanged_, GL_STATIC_DRAW);
    if (outside.load()) {
        // A vertex left the grid: a new grid, and everything sent again.
        s.grid = PositionGrid::around(meshBounds(mesh));
        dirtyRuns_.assign(1, {0u, uint32_t(ns)});
        everything = true;
        uploadGathered(staging_, s.vertexBuffer, sizeof(PackedVertex), ns, false, dirtyRuns_, fill, &blockChanged_);
    }
    // The runs whose positions moved, for the culling bounds and motion proxies.
    movedRuns_.clear();
    for (const auto& [b, e] : dirtyRuns_)
        for (uint32_t g = b >> UploadOrder::kBlockShift; g < (e + UploadOrder::kBlock - 1) >> UploadOrder::kBlockShift; ++g) {
            if (!blockMoved_[g]) continue;
            const uint32_t lo = g << UploadOrder::kBlockShift, hi = std::min(uint32_t(ns), lo + UploadOrder::kBlock);
            if (!movedRuns_.empty() && movedRuns_.back().second == lo) movedRuns_.back().second = hi;
            else movedRuns_.emplace_back(lo, hi);
        }
    s.bytes[0] = ns * sizeof(PackedVertex);
}

// Culling bounds of the clusters movedRuns_ touches (every copy of a moved vertex is in a run, so every cluster
// with a moved triangle is), or of all.
void Renderer::updateBounds(MeshSlot& s, const Mesh& mesh, bool all, bool computed) {
    const auto clusters = s.order.clusters();
    s.bounds.resize(clusters.size());
    cullScratch_.clear();
    if (all) {
        for (uint32_t c = 0; c < clusters.size(); ++c) cullScratch_.push_back(c);
    } else {
        for (const auto& [b, e] : movedRuns_) {
            if (b >= e) continue;
            const uint32_t c0 = s.order.clusterOfSlot(b), c1 = s.order.clusterOfSlot(e - 1);
            for (uint32_t c = c0; c <= c1; ++c)
                if (cullScratch_.empty() || c > cullScratch_.back()) cullScratch_.push_back(c);
        }
    }
    s.proxyStale.resize(clusters.size(), 1);
    for (uint32_t c : cullScratch_) s.proxyStale[c] = 1, markCoarseDirty(s, c);
    if (computed) cullScratch_.clear();
    poolFor(cullScratch_.size(), [&](size_t i0, size_t i1) {
        for (size_t i = i0; i < i1; ++i) {
            const uint32_t c = cullScratch_[i];
            const bool patched = c < s.clusterPatch.size() && s.clusterPatch[c] != ~0u; // (drawn by its patch)
            s.bounds[c] = patched ? ClusterBounds() : clusterBounds(mesh, s.order, c);
        }
    }, 1, 2);
    s.box = AABB();
    s.volume = 0.0;
    for (const ClusterBounds& b : s.bounds) s.volume += b.volume;
    for (const ClusterBounds& b : s.bounds)
        if (b.radius >= 0.0f) {
            s.box.expand(b.center - glm::vec3(b.radius));
            s.box.expand(b.center + glm::vec3(b.radius));
        }
}

// The index buffer: each cluster's drawn triangles (hidden ones left out) first in its part of the buffer.
void Renderer::uploadIndices(MeshSlot& s, const Mesh& mesh) {
    const size_t nt = mesh.triangleCount();
    const bool hidden = mesh.hidden.size() == nt && nt > 0;
    const size_t nc = s.order.clusters().size();
    s.drawCount.assign(nc, 0);
    // The buffer holds the layout's slots, not the mesh's current triangles: dynamic topology collapses leave the mesh
    // with fewer than the layout was made for (the clusters over the missing slots are patched and draw nothing here), and
    // a buffer sized for the mesh refused the upload of the layout's last chunk (GL_INVALID_VALUE: the whole chunk
    // stayed unset, and the surface drew as shards of spiky triangles after a hide, #244).
    const size_t slots = std::max<size_t>(nt, s.layoutTriangles);
    gl::BindVertexArray(s.vao);
    gl::BufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(slots * 3 * sizeof(uint16_t)), nullptr, GL_STATIC_DRAW);
    constexpr size_t kChunk = 64; // clusters per upload
    std::vector<uint16_t> staging;
    for (size_t c0 = 0; c0 < nc; c0 += kChunk) {
        const size_t c1 = std::min(nc, c0 + kChunk);
        const size_t t0 = s.order.firstTriangle(uint32_t(c0));
        const size_t t1 = s.order.firstTriangle(uint32_t(c1 - 1)) + s.order.clusterTriangles(uint32_t(c1 - 1));
        staging.resize((t1 - t0) * 3);
        poolFor(c1 - c0, [&](size_t i0, size_t i1) {
            thread_local std::vector<uint16_t> local;
            for (size_t i = i0; i < i1; ++i) {
                const uint32_t c = uint32_t(c0 + i);
                const size_t first = s.order.firstTriangle(c);
                const uint32_t count = s.order.clusterTriangles(c);
                uint16_t* out = staging.data() + (first - t0) * 3;
                if (c < s.clusterPatch.size() && s.clusterPatch[c] != ~0u) { // drawn by its patch
                    s.drawCount[c] = 0;
                    continue;
                }
                if (!hidden) {
                    s.order.localTriangles(mesh, c, out);
                    s.drawCount[c] = GLsizei(count * 3);
                    continue;
                }
                local.resize(count * 3);
                s.order.localTriangles(mesh, c, local.data());
                size_t drawn = 0;
                for (uint32_t t = 0; t < count; ++t) {
                    const uint32_t id = s.order.triangle(c, t);
                    if (id < nt && mesh.hidden[id]) continue; // (a slot past the mesh's end is a degenerate triangle, as localTriangles makes it)
                    std::copy_n(local.data() + t * 3, 3, out + drawn * 3);
                    ++drawn;
                }
                s.drawCount[c] = GLsizei(drawn * 3);
            }
        }, 1, 2);
        gl::BufferSubData(GL_ELEMENT_ARRAY_BUFFER, GLintptr(t0 * 3 * sizeof(uint16_t)), GLsizeiptr(staging.size() * sizeof(uint16_t)),
                          staging.data());
    }
    gl::BindVertexArray(0);
}

// A GL error after one of the calls a mesh upload or a textured draw makes, named once per call and code (Mali-G72, 11-22:
// a textured mesh drew nothing and the log had only "GL error 0x0501 after drawing the view", from no call in particular;
// that check stops after 300 frames, long before a texture exists). Returns the first error, GL_NO_ERROR when there was none.
static std::atomic<size_t> g_glErrors{0};
size_t Renderer::glErrorCount() { return g_glErrors.load(); }
static void noteGlErrorCode(const char* what, GLenum e) {
    ++g_glErrors;
    static std::vector<std::pair<const char*, GLenum>> seen;
    const std::pair<const char*, GLenum> key{what, e};
    if (seen.size() < 64 && std::find(seen.begin(), seen.end(), key) == seen.end()) {
        seen.push_back(key);
        SDL_Log("GL error 0x%04x after %s (logged once per call and code)", unsigned(e), what);
    }
}
static GLenum noteGlError(const char* what) {
    GLenum first = GL_NO_ERROR;
    for (int i = 0; i < 16; ++i) {
        const GLenum e = gl::GetError();
        if (e == GL_NO_ERROR) break;
        if (first == GL_NO_ERROR) first = e;
        noteGlErrorCode(what, e);
    }
    return first;
}

// The index buffer (unless `indicesDone`), the first drawn triangle of each cluster, and the face group id and
// UVs of every drawn triangle in draw order (looked up by that plus gl_PrimitiveID). The wireframe's edges and
// motion proxies are rebuilt on next need.
void Renderer::uploadFaces(MeshSlot& s, const Mesh& mesh, bool wantUvs, bool indicesDone) {
    ++s.faceUploads;
    s.coarseGroupsStale = true; // (the coarse levels' groups follow the next sync)
    const size_t nt = mesh.triangleCount();
    const bool hidden = mesh.hidden.size() == nt && nt > 0;
    const bool overlay = s.overlay && s.overlay->colors.size() == nt && nt > 0;
    const bool groups = (mesh.facegroups.size() == nt || overlay) && nt > 0;
    const auto clusters = s.order.clusters();
    const size_t nc = clusters.size();
    s.primBase.assign(nc, 0);
    s.bytes[1] = nt * 3 * sizeof(uint16_t);
    if (!indicesDone) uploadIndices(s, mesh);
    size_t drawn = 0;
    for (size_t c = 0; c < nc; ++c) {
        s.primBase[c] = uint32_t(drawn);
        drawn += size_t(s.drawCount[c]) / 3;
    }
    s.drawnTriangles = drawn;
    s.anyHidden = hidden && drawn < nt;
    // Per GPU block (clusters are block aligned): its cluster's first drawn triangle.
    {
        std::vector<uint32_t> table((s.order.size() + UploadOrder::kBlock - 1) / UploadOrder::kBlock, 0);
        for (size_t c = 0; c < nc; ++c) {
            const size_t g0 = clusters[c].firstVertex / UploadOrder::kBlock;
            const size_t g1 = c + 1 < nc ? clusters[c + 1].firstVertex / UploadOrder::kBlock : table.size();
            std::fill(table.begin() + std::ptrdiff_t(g0), table.begin() + std::ptrdiff_t(g1), s.primBase[c]);
        }
        gl::BindBuffer(GL_TEXTURE_BUFFER, s.primData);
        gl::BufferData(GL_TEXTURE_BUFFER, GLsizeiptr(table.size() * sizeof(uint32_t)), table.data(), GL_STATIC_DRAW);
        gl::BindTexture(GL_TEXTURE_BUFFER, s.primTexture);
        gl::TexBuffer(GL_TEXTURE_BUFFER, GL_R32UI, s.primData);
        gl::BindTexture(GL_TEXTURE_BUFFER, 0);
        gl::BindBuffer(GL_TEXTURE_BUFFER, 0);
        s.bytes[6] = table.size() * sizeof(uint32_t);
    }

    // The drawn triangles in draw order (the clusters' order), for the per-triangle data.
    const GLint maxTexels = gl::maxTextureBufferTexels();
    // UVs go in a texture buffer; past the GPU's limit for those (Mali: 65536 texels) in a 2D texture, rows of uvWidth.
    const bool uvsExist = wantUvs && mesh.hasUvs();
    const bool uvInBuffer = uvsExist && drawn * 3 <= size_t(std::max(maxTexels, 0));
    int uvWidth = 0;
    if (uvsExist && !uvInBuffer) {
        GLint maxSize = 0;
        gl::GetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
        const int w = std::min(maxSize, 4096);
        if (w >= 2048 && !gl::testTinyGpu() && drawn * 3 <= size_t(w) * size_t(maxSize)) uvWidth = w;
    }
    const bool textured = uvInBuffer || uvWidth > 0;
    s.uvsWanted = wantUvs;
    s.uvsLost = uvsExist && !textured;
    if (s.uvsLost) SDL_Log("Texture not shown: %zu triangles need %zu UV texels, past this GPU's limits (texture buffer %d texels)", drawn, drawn * 3, maxTexels);
    // The drawn triangles in draw order are kept only for the UVs (and the normal map's tangents); the groups are read as the
    // order is walked: a copy of the order the size of the mesh (112 MB on Lucy 28M) is not made for them.
    std::vector<uint32_t> drawnTris(textured ? drawn : 0);
    // Ids that all fit 16 bits (nearly always) are written straight into the 16-bit buffer: no 32-bit copy of the draw order
    // (112 MB on Lucy 28M) beside it.
    bool small = false;
    if (groups && !overlay) {
        std::atomic<uint32_t> top{0};
        poolFor(mesh.facegroups.size(), [&](size_t b, size_t e) {
            uint32_t m = 0;
            for (size_t i = b; i < e; ++i) m = std::max(m, mesh.facegroups[i]);
            uint32_t cur = top.load();
            while (m > cur && !top.compare_exchange_weak(cur, m)) {}
        }, 1 << 16);
        small = top.load() <= 0xFFFFu;
    }
    std::vector<uint16_t> ids16(groups && small ? drawn : 0);
    visibleGroups_.resize(groups && !small ? drawn : 0);
    if (textured || groups) poolFor(nc, [&](size_t c0, size_t c1) {
        for (size_t c = c0; c < c1; ++c) {
            if (s.drawCount[c] == 0) continue; // (nothing drawn: hidden, or drawn by a patch)
            size_t at = s.primBase[c];
            for (uint32_t i = 0; i < s.order.clusterTriangles(uint32_t(c)); ++i) {
                const uint32_t t = s.order.triangle(uint32_t(c), i);
                if (hidden && mesh.hidden[t]) continue;
                if (textured) drawnTris[at] = t;
                if (groups) {
                    if (small) ids16[at] = uint16_t(mesh.facegroups[t]);
                    else visibleGroups_[at] = overlay ? s.overlay->colors[t] : mesh.facegroups[t];
                }
                ++at;
            }
        }
    }, 16);
    const size_t groupCount = small ? ids16.size() : visibleGroups_.size();
    s.hasGroups = groups && groupCount > 0 && groupCount <= size_t(std::max(maxTexels, 0));
    std::vector<uint32_t>().swap(s.groupChunk); // (built again by the next updateGroups)
    s.overlayColors = overlay && s.hasGroups;
    s.overlaySerial = s.overlay ? s.overlay->serial : 0;
    s.bytes[5] = 0;
    if (s.hasGroups) {
        s.groupsSmall = small;
        gl::BindBuffer(GL_TEXTURE_BUFFER, s.groupData);
        if (small) gl::BufferData(GL_TEXTURE_BUFFER, GLsizeiptr(ids16.size() * sizeof(uint16_t)), ids16.data(), GL_STATIC_DRAW);
        else gl::BufferData(GL_TEXTURE_BUFFER, GLsizeiptr(visibleGroups_.size() * sizeof(uint32_t)), visibleGroups_.data(), GL_STATIC_DRAW);
        gl::BindTexture(GL_TEXTURE_BUFFER, s.groupTexture);
        gl::TexBuffer(GL_TEXTURE_BUFFER, small ? GL_R16UI : GL_R32UI, s.groupData);
        gl::BindTexture(GL_TEXTURE_BUFFER, 0);
        gl::BindBuffer(GL_TEXTURE_BUFFER, 0);
        s.bytes[5] = groupCount * (small ? 2 : 4);
    }
    // Texture painting (and a baked normal map preview): the UVs of every drawn triangle's corners, looked up
    // by the drawn triangle's index.
    s.tangentsStale = true;
    s.bytes[7] = 0;
    if (textured) {
        visibleUvs_.resize(drawn * 3);
        poolFor(drawn, [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) std::copy_n(mesh.uvs.data() + size_t(drawnTris[i]) * 3, 3, visibleUvs_.data() + i * 3);
        }, 1 << 16);
        const std::vector<glm::vec2>& uvs = visibleUvs_;
        if (uvWidth > 0) {
            const size_t height = (uvs.size() + size_t(uvWidth) - 1) / size_t(uvWidth);
            visibleUvs_.resize(height * size_t(uvWidth)); // (the last row's unused texels)
            gl::BindTexture(GL_TEXTURE_2D, s.uvTexture2D);
            gl::PixelStorei(GL_UNPACK_ALIGNMENT, 1);
            gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RG32F), uvWidth, GLsizei(height), 0, GL_RG, GL_FLOAT, uvs.data());
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_NEAREST));
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_NEAREST));
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GLint(GL_CLAMP_TO_EDGE));
            gl::BindTexture(GL_TEXTURE_2D, 0);
            gl::BindBuffer(GL_TEXTURE_BUFFER, s.uvData); // (the buffer texture keeps nothing: it is not sampled)
            gl::BufferData(GL_TEXTURE_BUFFER, 0, nullptr, GL_STATIC_DRAW);
            gl::BindBuffer(GL_TEXTURE_BUFFER, 0);
            noteGlError("the UV texture upload");
            s.bytes[7] = uvs.size() * sizeof(glm::vec2);
        } else {
            gl::BindBuffer(GL_TEXTURE_BUFFER, s.uvData);
            gl::BufferData(GL_TEXTURE_BUFFER, GLsizeiptr(uvs.size() * sizeof(glm::vec2)), uvs.data(), GL_STATIC_DRAW);
            gl::BindTexture(GL_TEXTURE_BUFFER, s.uvTexture);
            gl::TexBuffer(GL_TEXTURE_BUFFER, GL_RG32F, s.uvData);
            gl::BindTexture(GL_TEXTURE_BUFFER, 0);
            gl::BindBuffer(GL_TEXTURE_BUFFER, 0);
            noteGlError("the UV texture buffer");
            s.bytes[7] = uvs.size() * sizeof(glm::vec2);
        }
        s.uvWidth = uvWidth;
    } else if (s.hasUvs) {
        gl::BindBuffer(GL_TEXTURE_BUFFER, s.uvData);
        gl::BufferData(GL_TEXTURE_BUFFER, 0, nullptr, GL_STATIC_DRAW);
        gl::BindBuffer(GL_TEXTURE_BUFFER, 0);
    }
    if (!textured) s.uvWidth = 0;
    s.hasUvs = textured;
    s.linesValid = false;
    s.proxyStale.assign(nc, 1);
    if (textured) s.drawnOrder = std::move(drawnTris); // the normal map's tangents follow it
    else std::vector<uint32_t>().swap(s.drawnOrder);
    if (visibleUvs_.capacity() > (size_t(1) << 16)) std::vector<glm::vec2>().swap(visibleUvs_);
    // Scratch only: don't keep a big mesh's copy around.
    if (visibleGroups_.capacity() > (size_t(1) << 16)) std::vector<uint32_t>().swap(visibleGroups_);
}

bool Renderer::updateGroups(MeshSlot& s, const Mesh& mesh) {
    const size_t nt = mesh.triangleCount();
    if (!s.hasGroups || s.overlayColors || s.anyHidden || !s.patches.empty() || mesh.facegroups.size() != nt || nt == 0 ||
        mesh.hasQuads() || s.drawnTriangles != nt || s.outOfMemory)
        return false;
    constexpr uint32_t kChunk = UploadOrder::kChunkTriangles;
    const size_t chunks = (nt + kChunk - 1) / kChunk;
    // A chunk's triangles are consecutive in the draw order: UploadOrder keeps whole chunks in a cluster (triangle(c, i) is
    // chunk << 6 + (i & 63)), and nothing is hidden or patched here. ui/facegroup_brush_gpu.sfui reads the buffer back to prove it.
    if (s.groupChunk.size() != chunks) { // (the draw order's position of each chunk's first triangle)
        s.groupChunk.assign(chunks, ~0u);
        const size_t nc = s.order.clusters().size();
        for (size_t c = 0; c < nc; ++c)
            for (uint32_t i = 0; i < s.order.clusterTriangles(uint32_t(c)); i += kChunk) {
                const uint32_t chunk = s.order.triangle(uint32_t(c), i) / kChunk;
                if (chunk >= chunks || s.drawCount[c] == 0) return std::vector<uint32_t>().swap(s.groupChunk), false;
                s.groupChunk[chunk] = s.primBase[c] + i;
            }
    }
    // The chunks the changed triangles are in (a flag per chunk, not a sort: a big brush changes millions of triangles a frame).
    static thread_local std::vector<uint8_t> marked;
    static thread_local std::vector<uint32_t> changed;
    marked.assign(chunks, 0);
    for (uint32_t t : mesh.groupChanged) {
        if (t / kChunk >= chunks) return false;
        marked[t / kChunk] = 1;
    }
    changed.clear();
    for (size_t c = 0; c < chunks; ++c)
        if (marked[c]) changed.push_back(uint32_t(c));
    const size_t bytesPerId = s.groupsSmall ? 2 : 4;
    static thread_local std::vector<uint8_t> staging;
    staging.clear();
    for (uint32_t chunk : changed) {
        if (chunk >= chunks || s.groupChunk[chunk] == ~0u) return false;
        const uint32_t first = chunk * kChunk, count = uint32_t(std::min<size_t>(kChunk, nt - first));
        const size_t at = staging.size();
        staging.resize(at + count * bytesPerId);
        for (uint32_t j = 0; j < count; ++j) {
            const uint32_t g = mesh.facegroups[first + j];
            if (s.groupsSmall) {
                if (g > 0xFFFFu) return false; // (the buffer holds 16 bits: a full upload widens it)
                const uint16_t id = uint16_t(g);
                std::memcpy(staging.data() + at + j * 2, &id, 2);
            } else {
                std::memcpy(staging.data() + at + j * 4, &g, 4);
            }
        }
    }
    if (staging.empty()) return true;
    upload_.stage(staging.data(), staging.size()); // (render/BufferUpload.h: copies on the GPU where BufferSubData loses the device)
    // One copy per run of changed chunks that follow each other on the GPU too (a big brush changes thousands of them).
    auto chunkCount = [&](uint32_t chunk) { return size_t(std::min<size_t>(kChunk, nt - size_t(chunk) * kChunk)); };
    size_t from = 0;
    for (size_t k = 0; k < changed.size();) {
        const size_t dst = s.groupChunk[changed[k]];
        size_t count = chunkCount(changed[k]);
        for (++k; k < changed.size() && s.groupChunk[changed[k]] == dst + count; ++k) count += chunkCount(changed[k]);
        upload_.copy(s.groupData, from, dst * bytesPerId, count * bytesPerId);
        from += count * bytesPerId;
    }
    BufferUpload::done();
    ++s.groupUpdates;
    return true;
}

size_t Renderer::groupErrors(uint32_t id, const Mesh& mesh) {
    const size_t nt = mesh.triangleCount();
    for (MeshSlot& s : slots_) {
        if (s.id != id || !s.hasGroups || s.overlayColors || mesh.facegroups.size() != nt) continue;
        const bool hidden = mesh.hidden.size() == nt && nt > 0;
        std::vector<uint32_t> want; // what uploadFaces sends: the drawn triangles' groups in the clusters' order
        for (size_t c = 0; c < s.order.clusters().size(); ++c)
            for (uint32_t i = 0; i < s.order.clusterTriangles(uint32_t(c)); ++i) {
                const uint32_t t = s.order.triangle(uint32_t(c), i);
                if (!hidden || !mesh.hidden[t]) want.push_back(mesh.facegroups[t]);
            }
        const size_t bytes = want.size() * (s.groupsSmall ? 2 : 4);
        std::vector<uint8_t> got(bytes);
        gl::BindBuffer(GL_TEXTURE_BUFFER, s.groupData);
        gl::GetBufferSubData(GL_TEXTURE_BUFFER, 0, GLsizeiptr(bytes), got.data());
        gl::BindBuffer(GL_TEXTURE_BUFFER, 0);
        size_t errors = 0;
        for (size_t i = 0; i < want.size(); ++i) {
            uint32_t g = 0;
            if (s.groupsSmall) g = uint32_t(got[i * 2]) | uint32_t(got[i * 2 + 1]) << 8;
            else std::memcpy(&g, got.data() + i * 4, 4);
            errors += g != want[i];
        }
        return errors;
    }
    return 0;
}

// The wireframe's edges, each once (from the lowest-numbered drawn triangle using it), without quad diagonals;
// per cluster, in the cluster's local indices like its triangles.
void Renderer::buildLines(MeshSlot& s, const Mesh& mesh) {
    const size_t nt = mesh.triangleCount();
    const size_t nc = s.order.clusters().size();
    std::vector<std::vector<uint16_t>> lines(nc);
    poolFor(nc, [&](size_t c0, size_t c1) {
        thread_local std::vector<uint16_t> local;
        for (size_t c = c0; c < c1; ++c) {
            if (c < s.clusterPatch.size() && s.clusterPatch[c] != ~0u) continue; // drawn by its patch
            const uint32_t count = s.order.clusterTriangles(uint32_t(c));
            local.resize(size_t(count) * 3);
            s.order.localTriangles(mesh, uint32_t(c), local.data());
            std::vector<uint16_t>& out = lines[c];
            for (uint32_t i = 0; i < count; ++i) {
                const uint32_t t = s.order.triangle(uint32_t(c), i);
                if (mesh.triangleHidden(t)) continue;
                const glm::uvec3& tri = mesh.triangles[t];
                const int diagonal = hiddenDiagonal(mesh, t);
                for (int e = 0; e < 3; ++e) {
                    if (e == diagonal) continue;
                    const uint32_t a = tri[e], b = tri[(e + 1) % 3];
                    if (a >= mesh.vertexCount() || b >= mesh.vertexCount()) continue;
                    bool owner = true;
                    for (uint32_t u : mesh.vertexTriangles(a)) {
                        if (u >= t || u >= nt || mesh.triangleHidden(u)) continue;
                        const int k = edgeIndex(mesh.triangles[u], a, b);
                        if (k >= 0 && k != hiddenDiagonal(mesh, u)) {
                            owner = false;
                            break;
                        }
                    }
                    if (owner) out.insert(out.end(), {local[i * 3 + size_t(e)], local[i * 3 + size_t((e + 1) % 3)]});
                }
            }
        }
    }, 1);
    s.lineFirst.assign(nc, 0);
    s.lineCount.assign(nc, 0);
    size_t total = 0;
    for (size_t c = 0; c < nc; ++c) {
        s.lineFirst[c] = uint32_t(total);
        s.lineCount[c] = uint32_t(lines[c].size());
        total += lines[c].size();
    }
    gl::BindVertexArray(s.lineVao);
    gl::BufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(total * sizeof(uint16_t)), nullptr, GL_STATIC_DRAW);
    for (size_t c = 0; c < nc; ++c)
        if (!lines[c].empty())
            gl::BufferSubData(GL_ELEMENT_ARRAY_BUFFER, GLintptr(size_t(s.lineFirst[c]) * sizeof(uint16_t)),
                              GLsizeiptr(lines[c].size() * sizeof(uint16_t)), lines[c].data());
    gl::BindVertexArray(0);
    s.bytes[2] = total * sizeof(uint16_t);
    s.linesValid = true;
}

// The motion proxies of the clusters that changed since they were built (all of them at first), each in its
// own part of the proxy buffer.
void Renderer::buildProxies(MeshSlot& s, const Mesh& mesh) {
    SF_SPAN("motion proxies");
    const size_t nc = s.order.clusters().size();
    s.proxyStale.resize(nc, 1);
    s.proxyCount.resize(nc, 0);
    s.proxyBounds.resize(nc);
    cullScratch_.clear();
    for (uint32_t c = 0; c < nc; ++c) {
        if (c < s.clusterPatch.size() && s.clusterPatch[c] != ~0u) { // drawn by its patch
            s.proxyStale[c] = 0;
            s.proxyCount[c] = 0;
        }
        if (s.proxyStale[c]) cullScratch_.push_back(c);
    }
    if (cullScratch_.empty()) return;
    if (!s.proxyAllocated) {
        gl::BindVertexArray(s.proxyVao);
        gl::BufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr((s.order.triangleCount() / 4) * 3 * sizeof(uint16_t)), nullptr, GL_STATIC_DRAW);
        gl::BindVertexArray(0);
        s.proxyAllocated = true;
    }
    // A few milliseconds a frame: after a long stroke most of the front is stale, and building all of it in the first
    // moving frame stalled the view (180-300 ms at 33M). Stale clusters draw in full detail until theirs is built.
    // Batches are sized from the measured cost per cluster: a fixed 1024 took 157 ms a frame on two slow cores.
    // Still frames (proxyPrebuild_) get less, as nothing waits for them.
    const double budgetMs = proxyUsed_ ? 8.0 : 4.0;
    constexpr size_t kProxyBatchMin = 16, kProxyBatchMax = 1024; // clusters per parallel batch
    const auto start = std::chrono::steady_clock::now();
    auto elapsedMs = [&] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count(); };
    std::vector<std::vector<uint16_t>> built;
    gl::BindVertexArray(s.proxyVao);
    for (size_t at = 0; at < cullScratch_.size();) {
        const double left = budgetMs - elapsedMs();
        if (at > 0 && left <= 0.0) {
            proxyPending_ = true;
            break;
        }
        const size_t fit = proxyMsPerCluster_ > 0.0 ? size_t(std::max(left, 0.0) / proxyMsPerCluster_) : 64;
        const size_t n = std::min(std::clamp(fit, kProxyBatchMin, kProxyBatchMax), cullScratch_.size() - at);
        const double batchStart = elapsedMs();
        built.assign(n, {});
        poolFor(n, [&](size_t i0, size_t i1) {
            for (size_t i = i0; i < i1; ++i) {
                const uint32_t c = cullScratch_[at + i];
                ClusterBounds b = s.bounds[c];
                if (!clusterProxy(mesh, s.order, c, s.order.clusterTriangles(c) / 4, built[i], b)) built[i].clear();
                s.proxyBounds[c] = b;
            }
        }, 1, 2);
        for (size_t i = 0; i < n; ++i) {
            const uint32_t c = cullScratch_[at + i];
            s.proxyCount[c] = uint32_t(built[i].size());
            s.proxyStale[c] = 0;
            if (!built[i].empty())
                gl::BufferSubData(GL_ELEMENT_ARRAY_BUFFER, GLintptr(size_t(s.order.firstTriangle(c) / 4) * 3 * sizeof(uint16_t)),
                                  GLsizeiptr(built[i].size() * sizeof(uint16_t)), built[i].data());
        }
        at += n;
        const double perCluster = (elapsedMs() - batchStart) / double(n);
        proxyMsPerCluster_ = proxyMsPerCluster_ > 0.0 ? 0.7 * proxyMsPerCluster_ + 0.3 * perCluster : perCluster;
    }
    gl::BindVertexArray(0);
}

// ---------------------------------------------------------------------------
// Dynamic topology patches (MeshSlot::patches)
// ---------------------------------------------------------------------------

namespace {

constexpr uint32_t kPatchTriangles = UploadOrder::kClusterTriangles; // per part: a cluster's worth
constexpr uint32_t kPatchVertices = 3 * kPatchTriangles;            // (local indices stay 16-bit)
constexpr uint32_t kPatchLineIndices = 6 * kPatchTriangles;         // 2 per edge, 3 edges per triangle at most
constexpr uint32_t kTailPatch = 0x80000000u;
constexpr uint32_t kNoPatch = ~0u;

} // namespace

void Renderer::resetPatches(MeshSlot& s) {
    s.patches.clear();
    s.clusterPatch.clear();
    s.tailPatch.clear();
}

bool Renderer::notePatches(MeshSlot& s, const Mesh& mesh) {
    const size_t nc = s.order.clusters().size();
    if (s.clusterPatch.size() != nc) s.clusterPatch.assign(nc, kNoPatch);
    if (s.chunkCluster.empty() && s.layoutTriangles > 0) { // which cluster each chunk of the layout went to
        s.chunkCluster.assign((size_t(s.layoutTriangles) + UploadOrder::kChunkTriangles - 1) >> UploadOrder::kChunkShift, 0);
        for (uint32_t c = 0; c < nc; ++c)
            for (uint32_t i = 0; i < s.order.clusterTriangles(c); i += UploadOrder::kChunkTriangles)
                s.chunkCluster[s.order.triangle(c, i) >> UploadOrder::kChunkShift] = c;
    }
    // More than this many and a full upload (a fresh layout) is cheaper to keep drawing. (Only a remeshing stroke gets
    // here: changedTriangles is dynamic topology's.) While one runs the limit is higher: a big brush over a dense Part
    // changes clusters all over its disc every dab, and a full upload each frame (its layout, bounds and, at the next
    // sync, coarse levels made again) was the first stroke's stall.
    const size_t limit = stroking_ ? std::max<size_t>(256, nc * 3 / 4) : std::max<size_t>(64, nc / 4);
    for (uint32_t t : mesh.changedTriangles) {
        uint32_t* slotOfPatch;
        uint32_t key;
        if (t < s.layoutTriangles) {
            const uint32_t chunk = t >> UploadOrder::kChunkShift;
            if (chunk >= s.chunkCluster.size()) return false;
            key = s.chunkCluster[chunk];
            slotOfPatch = &s.clusterPatch[key];
        } else {
            const uint32_t block = (t - s.layoutTriangles) / kPatchTriangles;
            if (block >= s.tailPatch.size()) s.tailPatch.resize(size_t(block) + 1, kNoPatch);
            key = kTailPatch + block;
            slotOfPatch = &s.tailPatch[block];
        }
        if (*slotOfPatch == kNoPatch) {
            if (s.patches.size() >= limit) return false;
            *slotOfPatch = uint32_t(s.patches.size());
            MeshSlot::Patch& p = s.patches.emplace_back();
            p.key = key;
            p.part = uint32_t(s.patches.size() - 1);
            if (key < kTailPatch) { // the layout no longer draws this cluster
                s.drawnTriangles -= std::min<size_t>(s.drawnTriangles, size_t(s.drawCount[key]) / 3);
                s.drawCount[key] = 0;
                if (key < s.lineCount.size()) s.lineCount[key] = 0;
                if (key < s.proxyCount.size()) s.proxyCount[key] = 0;
                if (key < s.bounds.size()) s.bounds[key] = ClusterBounds();
            }
        }
        s.patches[*slotOfPatch].stale = true;
    }
    return true;
}

bool Renderer::preparePatches(MeshSlot& s, const Mesh& mesh, bool wireframe) {
    const uint32_t nt = uint32_t(mesh.triangleCount()), nv = uint32_t(mesh.vertexCount());
    if (patchLocal_.size() < nv) {
        patchLocal_.resize(nv + nv / 4);
        patchStamp_.resize(nv + nv / 4, 0);
    }
    if (wireframe && !s.patchLinesOn)
        for (MeshSlot::Patch& p : s.patches) p.stale = true; // (their edges weren't built)
    // More patches than the buffers have room for: uploadPatches makes new, empty ones, so every patch's triangles,
    // edges and face groups go up again, and those already uploaded kept only their vertices (#153: they drew
    // whatever the new index buffer held, spikes and broken faces until the next full upload).
    if (s.patches.size() > s.patchParts)
        for (MeshSlot::Patch& p : s.patches) p.stale = true;
    const bool hidden = mesh.hidden.size() == nt && nt > 0;
    const bool groups = mesh.facegroups.size() == nt && nt > 0;
    const bool uvs = mesh.uvs.size() == size_t(nt) * 3 && nt > 0;
    for (MeshSlot::Patch& p : s.patches) {
        if (!p.stale) continue;
        if (++patchStampValue_ == 0) {
            std::fill(patchStamp_.begin(), patchStamp_.end(), 0);
            patchStampValue_ = 1;
        }
        p.verts.clear();
        p.local.clear();
        p.groups.clear();
        p.uvs.clear();
        auto add = [&](uint32_t t) {
            if (t >= nt || (hidden && mesh.hidden[t])) return;
            const glm::uvec3& tri = mesh.triangles[t];
            for (int c = 0; c < 3; ++c) {
                const uint32_t v = tri[c];
                if (patchStamp_[v] != patchStampValue_) {
                    patchStamp_[v] = patchStampValue_;
                    patchLocal_[v] = uint32_t(p.verts.size());
                    p.verts.push_back(v);
                }
                p.local.push_back(uint16_t(std::min<uint32_t>(patchLocal_[v], 0xFFFF)));
            }
            if (groups) p.groups.push_back(mesh.facegroups[t]);
            if (uvs) p.uvs.insert(p.uvs.end(), mesh.uvs.begin() + std::ptrdiff_t(t) * 3, mesh.uvs.begin() + std::ptrdiff_t(t) * 3 + 3);
        };
        if (p.key < kTailPatch) {
            for (uint32_t i = 0; i < s.order.clusterTriangles(p.key); ++i) add(s.order.triangle(p.key, i));
        } else {
            const uint32_t first = s.layoutTriangles + (p.key - kTailPatch) * kPatchTriangles;
            for (uint32_t t = first; t < first + kPatchTriangles && t < nt; ++t) add(t);
        }
        if (p.verts.size() > kPatchVertices) return false; // scattered triangles: time for a fresh layout
    }
    return true;
}

void Renderer::uploadPatches(MeshSlot& s, const Mesh& mesh, bool wireframe) {
    if (s.patches.empty()) return;
    const uint32_t nv = uint32_t(mesh.vertexCount());
    const bool colors = nv > 0 && mesh.colors.size() == nv, mask = nv > 0 && mesh.mask.size() == nv;
    const bool normals = mesh.normals.size() == nv;
    bool all = s.patchGrid.step != s.grid.step || s.patchGrid.origin != s.grid.origin || colors != s.patchColorsOn ||
               mask != s.patchMaskOn;
    if (!s.patchVao) {
        gl::GenVertexArrays(1, &s.patchVao);
        gl::GenVertexArrays(1, &s.patchLineVao);
        for (GLuint* b : {&s.patchVertices, &s.patchIndices, &s.patchLines, &s.patchColors, &s.patchMask, &s.patchGroupData, &s.patchUvData})
            gl::GenBuffers(1, b);
        gl::GenTextures(1, &s.patchGroupTexture);
        gl::GenTextures(1, &s.patchUvTexture);
        for (GLuint vao : {s.patchVao, s.patchLineVao}) {
            gl::BindVertexArray(vao);
            gl::BindBuffer(GL_ARRAY_BUFFER, s.patchVertices);
            gl::EnableVertexAttribArray(0);
            gl::VertexAttribIPointer(0, 2, GL_UNSIGNED_INT, sizeof(PackedVertex), nullptr);
            gl::EnableVertexAttribArray(1);
            gl::VertexAttribIPointer(1, 1, GL_UNSIGNED_INT, sizeof(PackedVertex), reinterpret_cast<const void*>(2 * sizeof(uint32_t)));
            if (vao == s.patchLineVao) {
                gl::BindBuffer(GL_ELEMENT_ARRAY_BUFFER, s.patchLines);
                continue;
            }
            gl::BindBuffer(GL_ARRAY_BUFFER, s.patchColors);
            gl::VertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, 4, nullptr);
            gl::BindBuffer(GL_ARRAY_BUFFER, s.patchMask);
            gl::VertexAttribPointer(3, 1, GL_UNSIGNED_BYTE, GL_TRUE, 1, nullptr);
            gl::BindBuffer(GL_ELEMENT_ARRAY_BUFFER, s.patchIndices);
        }
        gl::BindVertexArray(0);
    }
    // The patches' UVs are a texture buffer of 3 texels a triangle: a Part with UVs keeps its patches' parts under the driver's limit
    // (sync() sends a Part that needs more to a full upload); a Part without UVs has no such buffer.
    const bool meshUvs = !mesh.uvs.empty() && mesh.uvs.size() == mesh.triangleCount() * 3;
    const size_t uvPartsMax = size_t(std::max(gl::maxTextureBufferTexels(), 0)) / (kPatchTriangles * 3);
    if (s.patches.size() > s.patchParts || (meshUvs && !s.patchUvAlloc)) { // room for more parts: new buffers, everything sent again
        s.patchParts = std::max<size_t>({s.patches.size(), s.patchParts * 2, 8});
        if (meshUvs) s.patchParts = std::max(s.patches.size(), std::min(s.patchParts, std::max<size_t>(uvPartsMax, 1)));
        const size_t parts = s.patchParts;
        auto alloc = [](GLenum target, GLuint buffer, size_t bytes) {
            gl::BindBuffer(target, buffer);
            gl::BufferData(target, GLsizeiptr(bytes), nullptr, GL_DYNAMIC_DRAW);
        };
        alloc(GL_ARRAY_BUFFER, s.patchVertices, parts * kPatchVertices * sizeof(PackedVertex));
        alloc(GL_ARRAY_BUFFER, s.patchColors, parts * kPatchVertices * sizeof(uint32_t));
        alloc(GL_ARRAY_BUFFER, s.patchMask, parts * kPatchVertices);
        alloc(GL_TEXTURE_BUFFER, s.patchGroupData, parts * kPatchTriangles * sizeof(uint32_t));
        s.patchUvAlloc = meshUvs && parts <= uvPartsMax;
        if (s.patchUvAlloc) alloc(GL_TEXTURE_BUFFER, s.patchUvData, parts * kPatchTriangles * 3 * sizeof(glm::vec2));
        gl::BindBuffer(GL_TEXTURE_BUFFER, 0);
        gl::BindTexture(GL_TEXTURE_BUFFER, s.patchGroupTexture);
        gl::TexBuffer(GL_TEXTURE_BUFFER, GL_R32UI, s.patchGroupData);
        if (s.patchUvAlloc) { // (never a buffer past the limit: the driver rejects the draw that samples it)
            gl::BindTexture(GL_TEXTURE_BUFFER, s.patchUvTexture);
            gl::TexBuffer(GL_TEXTURE_BUFFER, GL_RG32F, s.patchUvData);
        }
        gl::BindTexture(GL_TEXTURE_BUFFER, 0);
        gl::BindVertexArray(s.patchVao);
        gl::BufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(parts * kPatchTriangles * 3 * sizeof(uint16_t)), nullptr, GL_DYNAMIC_DRAW);
        gl::BindVertexArray(s.patchLineVao);
        gl::BufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(parts * kPatchLineIndices * sizeof(uint16_t)), nullptr, GL_DYNAMIC_DRAW);
        gl::BindVertexArray(0);
        s.patchBytes = parts * (kPatchVertices * (sizeof(PackedVertex) + 5) + kPatchTriangles * (3 * 2 + 4 + (s.patchUvAlloc ? 3 * sizeof(glm::vec2) : 0)) + kPatchLineIndices * 2);
        for (MeshSlot::Patch& p : s.patches) p.uploaded = false;
        all = true;
    }
    if (colors != s.patchColorsOn || mask != s.patchMaskOn) {
        gl::BindVertexArray(s.patchVao);
        if (colors) gl::EnableVertexAttribArray(2);
        else gl::DisableVertexAttribArray(2);
        if (mask) gl::EnableVertexAttribArray(3);
        else gl::DisableVertexAttribArray(3);
        gl::BindVertexArray(0);
        s.patchColorsOn = colors;
        s.patchMaskOn = mask;
    }
    std::vector<PackedVertex> packed;
    std::vector<uint32_t> packedColors;
    std::vector<uint8_t> packedMask;
    std::vector<uint16_t> lines;
    std::vector<uint64_t> edges;
    bool outside = false;
    const bool anyDirty = mesh.dirtyBegin < mesh.dirtyEnd;
    for (MeshSlot::Patch& p : s.patches) {
        const bool topology = p.stale || !p.uploaded;
        bool verts = topology || all;
        if (!verts && anyDirty)
            for (uint32_t v : p.verts)
                if (mesh.vertexDirty(v)) {
                    verts = true;
                    break;
                }
        if (topology) {
            if (p.stale) {
                p.indices = uint32_t(p.local.size());
                // The wireframe: each edge of the patch once, quad diagonals left out as the layout does.
                p.lines = 0;
                if (wireframe) {
                    edges.clear();
                    const uint32_t nt = uint32_t(mesh.triangleCount());
                    size_t k = 0;
                    auto addEdges = [&](uint32_t t) {
                        if (t >= nt || mesh.triangleHidden(t)) return;
                        const int diagonal = hiddenDiagonal(mesh, t);
                        for (int e = 0; e < 3; ++e) {
                            const uint64_t a = p.local[k + size_t(e)], b = p.local[k + size_t((e + 1) % 3)];
                            if (e != diagonal) edges.push_back(std::min(a, b) << 16 | std::max(a, b));
                        }
                        k += 3;
                    };
                    if (p.key < kTailPatch) {
                        for (uint32_t i = 0; i < s.order.clusterTriangles(p.key); ++i) addEdges(s.order.triangle(p.key, i));
                    } else {
                        const uint32_t first = s.layoutTriangles + (p.key - kTailPatch) * kPatchTriangles;
                        for (uint32_t t = first; t < first + kPatchTriangles && t < nt; ++t) addEdges(t);
                    }
                    std::sort(edges.begin(), edges.end());
                    edges.erase(std::unique(edges.begin(), edges.end()), edges.end());
                    lines.clear();
                    for (uint64_t e : edges) {
                        lines.push_back(uint16_t(e >> 16));
                        lines.push_back(uint16_t(e & 0xFFFF));
                    }
                    p.lines = uint32_t(std::min<size_t>(lines.size(), kPatchLineIndices));
                }
            }
            gl::BindVertexArray(s.patchVao);
            if (!p.local.empty())
                gl::BufferSubData(GL_ELEMENT_ARRAY_BUFFER, GLintptr(size_t(p.part) * kPatchTriangles * 3 * sizeof(uint16_t)),
                                  GLsizeiptr(p.local.size() * sizeof(uint16_t)), p.local.data());
            if (wireframe && p.lines > 0) {
                gl::BindVertexArray(s.patchLineVao);
                gl::BufferSubData(GL_ELEMENT_ARRAY_BUFFER, GLintptr(size_t(p.part) * kPatchLineIndices * sizeof(uint16_t)),
                                  GLsizeiptr(size_t(p.lines) * sizeof(uint16_t)), lines.data());
            }
            gl::BindVertexArray(0);
            if (!p.groups.empty()) {
                gl::BindBuffer(GL_TEXTURE_BUFFER, s.patchGroupData);
                gl::BufferSubData(GL_TEXTURE_BUFFER, GLintptr(size_t(p.part) * kPatchTriangles * sizeof(uint32_t)),
                                  GLsizeiptr(p.groups.size() * sizeof(uint32_t)), p.groups.data());
                gl::BindBuffer(GL_TEXTURE_BUFFER, 0);
            }
            if (!p.uvs.empty() && s.patchUvAlloc) { // (into the shadow; sent after the loop in runs of neighbouring parts: a call per patch is slow)
                if (s.patchUvShadow.size() < s.patchParts * kPatchTriangles * 3) s.patchUvShadow.resize(s.patchParts * kPatchTriangles * 3);
                std::copy(p.uvs.begin(), p.uvs.end(), s.patchUvShadow.begin() + std::ptrdiff_t(p.part) * kPatchTriangles * 3);
                s.patchUvParts.push_back(p.part);
            }
            if (p.stale) {
                std::vector<uint16_t>().swap(p.local);
                std::vector<uint32_t>().swap(p.groups);
                std::vector<glm::vec2>().swap(p.uvs);
            }
            p.stale = false;
            p.uploaded = true;
        }
        if (!verts || p.verts.empty()) continue;
        const size_t n = p.verts.size();
        packed.resize(n);
        glm::vec3 lo(std::numeric_limits<float>::max()), hi(std::numeric_limits<float>::lowest());
        for (size_t i = 0; i < n; ++i) {
            const uint32_t v = p.verts[i];
            const glm::vec3& pos = mesh.positions[v];
            outside |= !packVertex(s.grid, pos, normals ? mesh.normals[v] : glm::vec3(0.0f, 0.0f, 1.0f), curvatureAt(mesh, v), packed[i]);
            if (v < s.sentCurvature.size()) s.sentCurvature[v] = uint16_t(packed[i].normal >> 22);
            lo = glm::min(lo, pos);
            hi = glm::max(hi, pos);
        }
        p.bounds = ClusterBounds();
        p.bounds.center = (lo + hi) * 0.5f;
        p.bounds.radius = glm::length(hi - lo) * 0.5f;
        gl::BindBuffer(GL_ARRAY_BUFFER, s.patchVertices);
        gl::BufferSubData(GL_ARRAY_BUFFER, GLintptr(size_t(p.part) * kPatchVertices * sizeof(PackedVertex)), GLsizeiptr(n * sizeof(PackedVertex)),
                          packed.data());
        if (colors) {
            packedColors.resize(n);
            for (size_t i = 0; i < n; ++i) packedColors[i] = packColor(mesh.colors[p.verts[i]]);
            gl::BindBuffer(GL_ARRAY_BUFFER, s.patchColors);
            gl::BufferSubData(GL_ARRAY_BUFFER, GLintptr(size_t(p.part) * kPatchVertices * sizeof(uint32_t)), GLsizeiptr(n * sizeof(uint32_t)),
                              packedColors.data());
        }
        if (mask) {
            packedMask.resize(n);
            for (size_t i = 0; i < n; ++i) packedMask[i] = packMask(mesh.mask[p.verts[i]]);
            gl::BindBuffer(GL_ARRAY_BUFFER, s.patchMask);
            gl::BufferSubData(GL_ARRAY_BUFFER, GLintptr(size_t(p.part) * kPatchVertices), GLsizeiptr(n), packedMask.data());
        }
    }
    if (!s.patchUvParts.empty() && !s.patchUvAlloc) s.patchUvParts.clear();
    if (!s.patchUvParts.empty()) {
        std::sort(s.patchUvParts.begin(), s.patchUvParts.end());
        gl::BindBuffer(GL_TEXTURE_BUFFER, s.patchUvData);
        for (size_t i = 0; i < s.patchUvParts.size();) {
            size_t j = i + 1;
            while (j < s.patchUvParts.size() && s.patchUvParts[j] <= s.patchUvParts[j - 1] + 1) ++j; // (or the same part again)
            const size_t first = size_t(s.patchUvParts[i]) * kPatchTriangles * 3, last = (size_t(s.patchUvParts[j - 1]) + 1) * kPatchTriangles * 3;
            gl::BufferSubData(GL_TEXTURE_BUFFER, GLintptr(first * sizeof(glm::vec2)), GLsizeiptr((last - first) * sizeof(glm::vec2)),
                              s.patchUvShadow.data() + first);
            i = j;
        }
        gl::BindBuffer(GL_TEXTURE_BUFFER, 0);
        s.patchUvParts.clear();
    }
    gl::BindBuffer(GL_ARRAY_BUFFER, 0);
    s.patchGrid = s.grid;
    s.patchLinesOn = wireframe;
    if (outside) s.fresh = true; // a vertex left the position grid: a full upload (with a new grid) next time
    // The totals the culling and drawing use: the drawn triangles, the closed mesh's volume, its box.
    size_t drawn = 0;
    for (size_t c = 0; c < s.drawCount.size(); ++c) drawn += size_t(s.drawCount[c]) / 3;
    for (const MeshSlot::Patch& p : s.patches) {
        drawn += p.indices / 3;
        if (p.bounds.radius >= 0.0f) {
            s.box.expand(p.bounds.center - glm::vec3(p.bounds.radius));
            s.box.expand(p.bounds.center + glm::vec3(p.bounds.radius));
        }
    }
    s.drawnTriangles = drawn;
}

void Renderer::drawPatches(const MeshSlot& s, GLenum mode, DrawPart part, GLint primBaseLocation) {
    for (const MeshSlot::Patch& p : s.patches) {
        const uint32_t count = part == DrawPart::Lines ? p.lines : p.indices;
        if (count == 0 || !insideFrustum(frameCull_, p.bounds)) continue;
        if (primBaseLocation >= 0) gl::Uniform1i(primBaseLocation, GLint(p.part * kPatchTriangles));
        const size_t first = part == DrawPart::Lines ? size_t(p.part) * kPatchLineIndices : size_t(p.part) * kPatchTriangles * 3;
        gl::DrawElementsBaseVertex(mode, GLsizei(count), GL_UNSIGNED_SHORT, reinterpret_cast<const void*>(first * sizeof(uint16_t)),
                                   GLint(p.part * kPatchVertices));
        if (part != DrawPart::Lines) lastDrawn_ += count / 3;
    }
    if (primBaseLocation >= 0) gl::Uniform1i(primBaseLocation, -1);
}

void Renderer::sync(MeshSlot& s, Mesh& mesh, const NormalMapView* normalMap, bool wireframe, bool pbr, bool hideMicro) {
    if (mesh.micro && !hideMicro && microMatches(mesh)) { // a micro level draws its own way (render/MicroRenderer.h)
        if (!s.micro) s.micro = std::make_shared<MicroRenderer>();
        s.micro->viewMoving = proxyUsed_; // (the last draw's: the view moving)
        s.micro->cameraMoving = cameraMoved_;
        s.micro->drawAbove = currentTierConfig().budgets.microDrawAbove; // close-ups past the stored level (SF_TIER_MICRO_DRAW_ABOVE)
        s.outOfMemory = !s.micro->sync(mesh);
        s.drawnTriangles = s.outOfMemory ? 0 : 1; // (draw() skips empty slots)
        s.fresh = true;                           // (back to a mesh: a full upload)
        return;
    }
    if (s.micro) {
        s.micro.reset();
        s.fresh = true;
    }
    const size_t nv = mesh.vertexCount();
    if (normalMap && (!normalMap->rgb || !normalMap->tangents || normalMap->tangents->size() != mesh.uvs.size() ||
                      !mesh.hasUvs() || normalMap->rgb->size() != size_t(normalMap->width) * size_t(normalMap->height) * 3))
        normalMap = nullptr; // made for another mesh
    const bool wantUvs = hasTexture(mesh) || normalMap || (s.overlay && s.overlay->checker);
    const bool overlayChanged = (s.overlay ? s.overlay->serial : 0) != s.overlaySerial;
    // Dynamic topology changes topology a little at a time: patches (notePatches) instead of a full upload,
    // until there are too many of them.
    const bool patched = !s.patches.empty() || !mesh.changedTriangles.empty();
    // What is still on its way to this Part (spreadStrokeUpload) goes first: it is older than what this sync sends. Not into a layout about to go.
    if (spreading() && spread_.up.id == s.id) {
        if (s.fresh || mesh.topologyDirty) spreadEnd("the Part is laid out anew");
        else if (mesh.dirty()) spreadFinish("an edit of the mesh");
    }
    // A stroke that remeshes (dynamic topology: only it fills changedTriangles) is under way on this mesh.
    if (!stroking_) s.remeshing = false;
    else if (!mesh.changedTriangles.empty()) s.remeshing = true;
    // A Part with UVs patches too (the patches carry their triangles' UVs), unless the UVs are in a 2D texture, a
    // normal map or the material's tangents (PBR) need per-triangle data of the layout.
    const size_t patchPartsWanted = std::max<size_t>({s.patches.size() + 1, s.patchParts * 2, 8}); // (the patch UV buffer is a texture buffer too)
    const bool patchUvs = s.hasUvs && s.uvWidth == 0 && !normalMap && !pbr && mesh.uvs.size() == mesh.triangleCount() * 3 &&
                          patchPartsWanted * kPatchTriangles * 3 <= size_t(std::max(gl::maxTextureBufferTexels(), 0));
    bool full = s.fresh || mesh.topologyDirty || (nv != s.vertexCapacity && !patched) || (patched && wantUvs && !patchUvs);
    if (!full && !mesh.changedTriangles.empty() && !notePatches(s, mesh)) full = true;
    // A Part with UVs whose patches would need a UV buffer past the driver's texture buffer limit (65536 texels on a Mali-G72)
    // takes the full upload, as it did before patches carried UVs: never a buffer past the limit.
    if (!full && !s.patches.empty() && mesh.uvs.size() == mesh.triangleCount() * 3 && !mesh.uvs.empty() &&
        s.patches.size() * kPatchTriangles * 3 > size_t(std::max(gl::maxTextureBufferTexels(), 0)))
        full = true;
    if (!full && !s.patches.empty() && mesh.facesDirty)
        for (MeshSlot::Patch& p : s.patches) p.stale = true; // (groups or hidden triangles changed)
    if (!full && !s.patches.empty() && !preparePatches(s, mesh, wireframe)) full = true;
    // The GPU keeps the vertices in the slot's cluster layout (core/UploadOrder.h), so a dab re-sends a few
    // short ranges holding what it changed, gathered from the mesh arrays.
    bool indicesDone = false;
    if (full) ++fullUploads_, ++s.fullUploads;
    if (full || mesh.dirtyBegin < mesh.dirtyEnd) ++s.vertexSyncs;
    if (full) {
        // The index buffer is written while the layout is made (mapped: the build's threads write each
        // cluster's drawn triangles straight into it).
        const size_t nt = mesh.triangleCount();
        const bool hidden = mesh.hidden.size() == nt && nt > 0;
        s.drawCount.assign(UploadOrder::clusterCount(nt), 0);
        gl::BindVertexArray(s.vao);
        gl::BufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(nt * 3 * sizeof(uint16_t)), nullptr, GL_STATIC_DRAW);
        auto* indices = nt ? static_cast<uint16_t*>(gl::MapBufferRange(GL_ELEMENT_ARRAY_BUFFER, 0, GLsizeiptr(nt * 3 * sizeof(uint16_t)),
                                                                        GL_MAP_WRITE_BIT | GL_MAP_INVALIDATE_BUFFER_BIT))
                           : nullptr;
        // The culling bounds too, while each cluster's triangles are at hand.
        s.bounds.assign(UploadOrder::clusterCount(nt), ClusterBounds());
        UploadOrder::ClusterCallback write = [&](uint32_t c, const uint16_t* local) {
            s.bounds[c] = clusterBounds(mesh, s.order, c);
            if (!indices) return;
            const uint32_t count = s.order.clusterTriangles(c);
            uint16_t* out = indices + size_t(s.order.firstTriangle(c)) * 3;
            size_t drawn = count;
            if (!hidden) {
                std::copy_n(local, size_t(count) * 3, out);
            } else {
                drawn = 0;
                for (uint32_t t = 0; t < count; ++t)
                    if (!mesh.hidden[s.order.triangle(c, t)]) std::copy_n(local + size_t(t) * 3, 3, out + 3 * drawn++);
            }
            s.drawCount[c] = GLsizei(drawn * 3);
        };
        resetPatches(s);
        s.order.build(mesh, write);
        s.layoutTriangles = uint32_t(nt);
        std::vector<uint32_t>().swap(s.chunkCluster); // (made when patches first need it)
        indicesDone = indices && gl::UnmapBuffer(GL_ELEMENT_ARRAY_BUFFER);
        gl::BindVertexArray(0);
        s.grid = PositionGrid::around(meshBounds(mesh));
        dirtyRuns_.assign(1, {0u, uint32_t(s.order.size())});
    } else if (s.regrid) { // a stroke's vertex left the grid (prepareStrokeUpload): a new one, everything sent
        s.grid = PositionGrid::around(meshBounds(mesh));
        dirtyRuns_.assign(1, {0u, uint32_t(s.order.size())});
        std::fill(s.blockHash.begin(), s.blockHash.end(), ~uint64_t(0) >> 1); // (no block keeps its hash)
    } else {
        s.order.dirtyRuns(mesh, dirtyRuns_);
    }
    const bool regrid = std::exchange(s.regrid, false);
    const size_t ns = s.order.size();
    const bool ranged = !full && !dirtyRuns_.empty();
    const std::span<const uint32_t> order = s.order.fromGpu();
    static const bool syncLog = std::getenv("SF_SYNC_LOG") != nullptr; // where a vertex upload's time went
    auto lap = std::chrono::steady_clock::now();
    const auto lapStart = lap;
    double vertsMs = 0, boundsMs = 0, proxyMs = 0;
    const auto lapMs = [](std::chrono::steady_clock::time_point& t) {
        const auto now = std::chrono::steady_clock::now();
        const double ms = std::chrono::duration<double, std::milli>(now - t).count();
        t = now;
        return ms;
    };
    // A mask alone moved no point and turned no normal: the vertices on the GPU stand (the mask goes up with the attributes below).
    if (full && s.id == cardAhead_ && !grab_.steps()) cardKept_.release(); // (made for the old layout: its room is free before the new one asks for its own)
    if (full || (ranged && (regrid || !mesh.maskOnlyDirty))) {
        uploadVertices(s, mesh, full);
        noteGlError("the vertex upload");
        if (syncLog) vertsMs = lapMs(lap);
        updateBounds(s, mesh, full, full); // (a full upload computed them while building)
        if (syncLog) boundsMs = lapMs(lap);
    }
    if (full) ++s.layoutSerial;
    else if (ranged) ++s.editSerial;
    if (full) {
        s.proxyAllocated = false; // sized for the old mesh
        if (spreading() && spread_.up.id == s.id) spreadEnd("the Part is laid out anew"); // (its levels are being made)
        s.coarse.reset(), s.coarseTried = false, s.coarseDirty.clear(), s.coarsePending.clear();
        s.proxyCount.clear();
        // (closedOriented also accepts unwelded seams, the same point twice, which the layout's check doesn't.)
        s.closed = s.order.closed() || closedOriented(mesh);
        uploadFaces(s, mesh, wantUvs, indicesDone);
        s.texturedChecked = s.texturedFailed = false; // (a new layout: the next textured draw is looked at again)
        s.vertexCapacity = nv;
        // A mesh too big for the GPU's memory isn't drawn (rather than taking the driver down); the next full
        // upload (e.g. after Lower Level or a decimation) tries again.
        s.outOfMemory = false;
        for (int i = 0; i < 16; ++i) {
            const GLenum e = gl::GetError();
            if (e == GL_NO_ERROR) break;
            noteGlErrorCode("the mesh upload (vertices, indices, face data)", e);
            s.outOfMemory = s.outOfMemory || e == GL_OUT_OF_MEMORY;
        }
        if (s.outOfMemory) {
            gl::BindBuffer(GL_ARRAY_BUFFER, s.vertexBuffer);
            gl::BufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);
            gl::BindVertexArray(s.vao);
            gl::BufferData(GL_ELEMENT_ARRAY_BUFFER, 0, nullptr, GL_STATIC_DRAW);
            gl::BindVertexArray(0);
            s.drawCount.assign(s.drawCount.size(), 0);
            s.drawnTriangles = 0;
            s.bytes[0] = s.bytes[1] = 0;
        }
    }
    if (!full && (mesh.facesDirty || wantUvs != s.uvsWanted || overlayChanged)) uploadFaces(s, mesh, wantUvs);
    else if (!full && !mesh.groupChanged.empty() && !updateGroups(s, mesh)) uploadFaces(s, mesh, wantUvs); // (Face group brush)
    if (wireframe && !s.linesValid && !s.outOfMemory) buildLines(s, mesh);
    // Small meshes draw in full while the view moves too (their proxy would save little).
    constexpr size_t kProxyMinTriangles = size_t(1) << 18;
    if (syncLog) lapMs(lap);
    if ((proxyUsed_ || (proxyPrebuild_ && s.proxyAllocated)) && !s.outOfMemory && s.drawnTriangles >= kProxyMinTriangles)
        buildProxies(s, mesh);
    // Colour and mask edits move no point, so they mark the coarse levels here (as moves do in updateBounds): the
    // edited clusters draw in full until the edits stop, then their cells take the new values. Colours or a mask
    // appearing or going: every cluster.
    if (s.coarse && !full) {
        const bool attributes = (nv > 0 && mesh.colors.size() == nv) || (nv > 0 && mesh.mask.size() == nv) ||
                                !s.coarse->colors.empty() || !s.coarse->mask.empty();
        if (!coarseAttributesMatch(*s.coarse, mesh)) {
            if (s.coarsePending.size() < s.coarseDirty.size()) // (once: then the next quiet sync updates them)
                for (uint32_t c = 0; c < s.coarseDirty.size(); ++c) markCoarseDirty(s, c);
        } else if (attributes && ranged) {
            for (const auto& [b, e] : dirtyRuns_) {
                if (b >= e) continue;
                for (uint32_t c = s.order.clusterOfSlot(b), c1 = s.order.clusterOfSlot(e - 1); c <= c1; ++c) markCoarseDirty(s, c);
            }
        }
    }
    // (Not while a stroke remeshes this mesh: its full uploads would each rebuild them, and they are for the view moving.)
    if (s.coarseJob.valid() && s.coarseJob.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        std::unique_ptr<CoarseLevels> levels = s.coarseJob.get();
        const bool current = s.coarseJobLayout == s.layoutSerial && s.coarseJobEdits == s.editSerial;
        if (levels && current && !s.coarse && coarseLod_ && !s.outOfMemory) {
            const double buildMs = levels->buildMs;
            if (std::getenv("SF_COARSE_LOG")) std::fprintf(stderr, "coarse lod: built on another thread, the main thread copied for %.0f ms\n", levels->copyMs);
            installCoarse(s, std::move(levels), buildMs);
        } else if (levels && !current && !s.coarse) {
            s.coarseTried = false; // (made for points that have moved since: again, from these)
        }
    }
    if (coarseLod_ && !s.remeshing && !s.coarseTried && !s.outOfMemory && s.drawnTriangles > (lodBudget_ ? lodBudget_ : triangleBudget(RenderSettings())))
        buildCoarse(s, mesh);
    if (s.coarse && !s.coarsePending.empty() && !s.coarseEdited && !stroking_ && !coarseHold_ && !(spreading() && spread_.up.id == s.id))
        updateCoarse(s, mesh); // (the stroke is over)
    s.coarseEdited = false;
    if (s.coarse) syncCoarseGroups(s, mesh);
    if (syncLog) proxyMs = lapMs(lap);
    syncTexture(s, mesh, pbr);
    syncNormalMap(s, mesh, normalMap);

    // Optional per-vertex attributes: a full upload when they appear (or the
    // mesh changed), the dirty runs otherwise, and a disabled array when absent.
    const Runs everything{{0u, uint32_t(ns)}};
    auto syncAttribute = [&](GLuint buffer, GLuint location, bool& uploaded, auto gather, size_t elementSize, bool present,
                             size_t& bytes) {
        gl::BindBuffer(GL_ARRAY_BUFFER, buffer);
        if (present && (full || !uploaded)) {
            uploadGathered(staging_, buffer, elementSize, ns, true, everything, gather);
        } else if (present && ranged) {
            uploadGathered(staging_, buffer, elementSize, ns, false, dirtyRuns_, gather);
        } else if (!present && uploaded) {
            gl::BufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);
        }
        if (present != uploaded) {
            for (GLuint vao : {s.vao, s.proxyVao}) {
                gl::BindVertexArray(vao);
                if (present) gl::EnableVertexAttribArray(location);
                else gl::DisableVertexAttribArray(location);
            }
            gl::BindVertexArray(0);
        }
        uploaded = present;
        bytes = present ? ns * elementSize : 0;
    };
    // (A slot may name a vertex dynamic topology removed since the layout was made: only patched clusters use it.)
    syncAttribute(s.colorBuffer, 2, s.hasColors,
                  gatherWith<uint32_t>(order, [&](uint32_t v) { return v < nv ? packColor(mesh.colors[v]) : 0u; }),
                  sizeof(uint32_t), nv > 0 && mesh.colors.size() == nv, s.bytes[3]);
    syncAttribute(s.maskBuffer, 3, s.hasMask, gatherWith<uint8_t>(order, [&](uint32_t v) { return v < nv ? packMask(mesh.mask[v]) : uint8_t(0); }),
                  sizeof(uint8_t), nv > 0 && mesh.mask.size() == nv, s.bytes[4]);
    // Scratch only: don't keep a big upload's staging copy around.
    if (staging_.capacity() > (size_t(1) << 22)) std::vector<uint8_t>().swap(staging_);
    gl::BindBuffer(GL_ARRAY_BUFFER, 0);
    s.fresh = false;
    uploadPatches(s, mesh, wireframe); // (may ask for a full upload next time)
    mesh.clearDirty();
    if (syncLog && (full || ranged || proxyMs > 1.0)) {
        size_t sent = 0;
        for (const auto& [b0, e0] : dirtyRuns_) sent += e0 - b0;
        SDL_Log("sync: %s %zu slots in %zu runs, %.1f ms (vertices %.1f, bounds %.1f, proxy %.1f)", full ? "full" : "ranged",
                sent, dirtyRuns_.size(), std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - lapStart).count(),
                vertsMs, boundsMs, proxyMs);
    }
}

// The painted texture (core/Texture.h): a full upload when it is new or replaced, then only the rectangle
// painted since this slot's last upload (PaintTexture::revision / dirtyFrom), with fresh mipmaps. In the PBR view
// the material channels go up the same way as packed planes (pbrViewTexels): ORM, normal and emissive.
namespace {
constexpr size_t kDeferMipTexels = size_t(8192) * size_t(8192); // textures this big keep their mipmaps for after a stroke
}

void Renderer::syncTexture(MeshSlot& s, Mesh& mesh, bool pbr) {
    PaintTexture* tex = s.hasUvs ? mesh.texture.get() : nullptr;
    GLuint* planeTex[3] = {&s.ormTexture, &s.matNormalTexture, &s.emissiveTexture};
    const uint32_t want = tex && pbr ? pbrViewPlanes(*tex) : 0u;
    for (int b = 0; b < 3; ++b)
        if (!(want & (1u << b)) && *planeTex[b]) {
            gl::DeleteTextures(1, planeTex[b]);
            *planeTex[b] = 0;
        }
    if (!tex) {
        if (s.paintTexture) gl::DeleteTextures(1, &s.paintTexture);
        s.paintTexture = 0;
        s.textureSerial = 0;
        s.pbrPlanes = 0;
        return;
    }
    const bool fresh = !s.paintTexture || s.textureSerial != tex->serial || s.textureW != tex->width || s.textureH != tex->height;
    // Planes to send whole: new ones, or all of them with a new texture.
    const uint32_t wholePlanes = fresh || s.pbrSerial != tex->serial ? want : want & ~s.pbrPlanes;
    s.pbrPlanes &= want;
    // 8K and up: the mipmaps of the whole texture cost ~8 ms at 16K, so while a stroke paints they are left (the minifying
    // filter drops to plain linear, which shows the newest texels at once) and rebuilt when the stroke ends.
    const bool bigTexture = size_t(tex->width) * size_t(tex->height) >= kDeferMipTexels;
    const bool deferMips = bigTexture && stroking_;
    auto setMinFilter = [&](GLuint t, bool mipped) {
        gl::BindTexture(GL_TEXTURE_2D, t);
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(mipped ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR));
    };
    GLuint* planes[3] = {&s.ormTexture, &s.matNormalTexture, &s.emissiveTexture};
    auto finishMips = [&](GLuint t) { // (t is bound)
        if (deferMips) {
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_LINEAR));
            s.mipsStale = true;
        } else {
            gl::GenerateMipmap(GL_TEXTURE_2D);
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_LINEAR_MIPMAP_LINEAR));
        }
        (void)t;
    };
    if (s.mipsStale && !deferMips && !fresh) { // the stroke ended: the mipmaps catch up with what it painted
        for (GLuint t : {s.paintTexture, *planes[0], *planes[1], *planes[2]}) {
            if (!t) continue;
            gl::BindTexture(GL_TEXTURE_2D, t);
            gl::GenerateMipmap(GL_TEXTURE_2D);
            setMinFilter(t, true);
        }
        gl::BindTexture(GL_TEXTURE_2D, 0);
        s.mipsStale = false;
    }
    if (!fresh && s.textureRevision == tex->revision && !wholePlanes) return;
    gl::PixelStorei(GL_UNPACK_ALIGNMENT, 1);
    const bool rect = !fresh && s.textureRevision >= tex->dirtyFrom && tex->dirtyMin.x < tex->dirtyMax.x && tex->dirtyMin.y < tex->dirtyMax.y;
    const bool changed = fresh || s.textureRevision != tex->revision;
    // Calls fn(x0, y0, x1, y1) for the runs of dirty tiles along each tile row of the dirty rectangle.
    auto dirtyRuns = [&](auto&& fn) {
        const int tx0 = tex->dirtyMin.x / kTextureTile, tx1 = (tex->dirtyMax.x - 1) / kTextureTile;
        for (int ty = tex->dirtyMin.y / kTextureTile; ty <= (tex->dirtyMax.y - 1) / kTextureTile; ++ty)
            for (int tx = tx0; tx <= tx1;) {
                if (!tex->tileDirty(tx, ty)) {
                    ++tx;
                    continue;
                }
                const int start = tx;
                while (tx <= tx1 && tex->tileDirty(tx, ty)) ++tx;
                fn(start * kTextureTile, ty * kTextureTile, std::min(tx * kTextureTile, tex->width),
                   std::min((ty + 1) * kTextureTile, tex->height));
            }
    };
    auto setParams = [] {
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_LINEAR_MIPMAP_LINEAR));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_LINEAR));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GLint(GL_CLAMP_TO_EDGE));
    };
    if (fresh) {
        if (!s.paintTexture) gl::GenTextures(1, &s.paintTexture);
        gl::BindTexture(GL_TEXTURE_2D, s.paintTexture);
        gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_SRGB8_ALPHA8), tex->width, tex->height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                       tex->shown().data());
        setParams();
        s.textureSerial = tex->serial;
        s.textureW = tex->width;
        s.textureH = tex->height;
        s.mipsStale = false;
        gl::GenerateMipmap(GL_TEXTURE_2D); // (a whole upload: once)
        noteGlError("the paint texture's upload");
    } else if (changed) {
        gl::BindTexture(GL_TEXTURE_2D, s.paintTexture);
        gl::PixelStorei(GL_UNPACK_ROW_LENGTH, tex->width);
        auto upload = [&](int x0, int y0, int x1, int y1) {
            x1 = std::min(x1, tex->width), y1 = std::min(y1, tex->height);
            gl::TexSubImage2D(GL_TEXTURE_2D, 0, x0, y0, x1 - x0, y1 - y0, GL_RGBA, GL_UNSIGNED_BYTE,
                              tex->shown().data() + (size_t(y0) * size_t(tex->width) + size_t(x0)) * 4);
        };
        if (!rect) upload(0, 0, tex->width, tex->height);
        else dirtyRuns(upload); // only the dirty tiles of the rectangle, as runs along each tile row
        gl::PixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        finishMips(s.paintTexture);
        noteGlError("the paint texture's update");
    }
    // PBR planes: packed rectangle by rectangle (a staging buffer the size of what is sent).
    std::vector<uint8_t> staging;
    for (int b = 0; b < 3; ++b) {
        const uint32_t bit = 1u << b;
        if (!(want & bit)) continue;
        const bool whole = (wholePlanes & bit) || !rect;
        if (!whole && !changed) continue;
        GLuint& t = *planeTex[b];
        const GLint format = b == 2 ? GLint(GL_SRGB8_ALPHA8) : GLint(GL_RGBA8);
        auto pack = [&](int x0, int y0, int x1, int y1) {
            staging.assign(size_t(x1 - x0) * size_t(y1 - y0) * 4, 0);
            pbrViewTexels(*tex, x0, y0, x1, y1, b == 0 ? staging.data() : nullptr, b == 1 ? staging.data() : nullptr,
                          b == 2 ? staging.data() : nullptr);
        };
        if (whole) {
            if (!t) gl::GenTextures(1, &t);
            gl::BindTexture(GL_TEXTURE_2D, t);
            pack(0, 0, tex->width, tex->height);
            gl::TexImage2D(GL_TEXTURE_2D, 0, format, tex->width, tex->height, 0, GL_RGBA, GL_UNSIGNED_BYTE, staging.data());
            setParams();
            gl::GenerateMipmap(GL_TEXTURE_2D);
        } else {
            gl::BindTexture(GL_TEXTURE_2D, t);
            // (one texel wider for the normal: the height's normal reads its neighbours)
            const int pad = b == 1 ? 1 : 0;
            dirtyRuns([&](int x0, int y0, int x1, int y1) {
                x0 = std::max(0, x0 - pad), y0 = std::max(0, y0 - pad);
                x1 = std::min(tex->width, x1 + pad), y1 = std::min(tex->height, y1 + pad);
                pack(x0, y0, x1, y1);
                gl::TexSubImage2D(GL_TEXTURE_2D, 0, x0, y0, x1 - x0, y1 - y0, GL_RGBA, GL_UNSIGNED_BYTE, staging.data());
            });
        }
        if (!whole) finishMips(t);
        s.pbrPlanes |= bit;
    }
    s.pbrSerial = tex->serial;
    gl::BindTexture(GL_TEXTURE_2D, 0);
    s.textureRevision = tex->revision;
    tex->clearDirty();
}

// Tangents (MikkTSpace, per mesh corner) into the slot's texture buffer, in draw order (the clusters' order,
// without hidden triangles), like the UVs.
void Renderer::uploadTangents(MeshSlot& s, const std::vector<glm::vec4>& all) {
    if (s.drawnOrder.size() * 3 > size_t(std::max(gl::maxTextureBufferTexels(), 0))) { // (past a small GPU's buffer limit: no normal map shading)
        s.hasTangents = false;
        s.tangentsStale = false;
        return;
    }
    if (!s.tangentData) gl::GenBuffers(1, &s.tangentData);
    if (!s.tangentTexture) gl::GenTextures(1, &s.tangentTexture);
    std::vector<glm::vec4> tans(s.drawnOrder.size() * 3);
    for (size_t i = 0; i < s.drawnOrder.size(); ++i)
        if (size_t(s.drawnOrder[i]) * 3 + 3 <= all.size()) std::copy_n(all.data() + size_t(s.drawnOrder[i]) * 3, 3, tans.data() + i * 3);
    gl::BindBuffer(GL_TEXTURE_BUFFER, s.tangentData);
    gl::BufferData(GL_TEXTURE_BUFFER, GLsizeiptr(tans.size() * sizeof(glm::vec4)), tans.data(), GL_STATIC_DRAW);
    gl::BindTexture(GL_TEXTURE_BUFFER, s.tangentTexture);
    gl::TexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, s.tangentData);
    gl::BindTexture(GL_TEXTURE_BUFFER, 0);
    gl::BindBuffer(GL_TEXTURE_BUFFER, 0);
    s.hasTangents = true;
    s.tangentsStale = false;
    s.bytes[7] = s.drawnOrder.size() * 3 * (sizeof(glm::vec2) + sizeof(glm::vec4));
}

// The baked normal map preview: the map uploads when its serial changes, the tangents (in draw order, without
// hidden triangles, like the UVs) whenever the faces were re-uploaded too. Without a preview, the PBR view's
// material normal (syncTexture) gets tangents computed here, once per UV layout.
void Renderer::syncNormalMap(MeshSlot& s, const Mesh& mesh, const NormalMapView* nm) {
    if (!nm || !s.hasUvs) {
        if (s.normalTexture) gl::DeleteTextures(1, &s.normalTexture);
        s.normalTexture = 0;
        s.normalSerial = 0;
        if (!s.hasUvs || !(s.pbrPlanes & 2u)) {
            s.hasTangents = false;
            s.tangentsFromMaterial = false;
            std::vector<glm::vec4>().swap(s.matTangents);
            s.matTangentKey = 0;
            return;
        }
        const uint64_t key = meshUvFingerprint(mesh) ^ (uint64_t(mesh.vertexCount()) << 32) ^ uint64_t(mesh.triangleCount());
        if (s.matTangentKey != key || s.matTangents.size() != mesh.uvs.size()) {
            s.matTangents = computeTangents(mesh);
            s.matTangentKey = key;
            s.tangentsStale = true;
        }
        if (!s.tangentsFromMaterial) s.tangentsStale = true;
        s.tangentsFromMaterial = true;
        s.normalFlipGreen = false;
        if (s.tangentsStale || !s.hasTangents) uploadTangents(s, s.matTangents);
        return;
    }
    if (!s.normalTexture || s.normalSerial != nm->serial) {
        if (!s.normalTexture) gl::GenTextures(1, &s.normalTexture);
        gl::BindTexture(GL_TEXTURE_2D, s.normalTexture);
        gl::PixelStorei(GL_UNPACK_ALIGNMENT, 1);
        gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(kRgb8), nm->width, nm->height, 0, kRgb, GL_UNSIGNED_BYTE, nm->rgb->data());
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_LINEAR_MIPMAP_LINEAR));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_LINEAR));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GLint(GL_CLAMP_TO_EDGE));
        gl::GenerateMipmap(GL_TEXTURE_2D);
        gl::BindTexture(GL_TEXTURE_2D, 0);
        s.normalSerial = nm->serial;
        s.tangentsStale = true;
    }
    if (s.tangentsFromMaterial) s.tangentsStale = true;
    s.tangentsFromMaterial = false;
    s.normalFlipGreen = nm->flipGreen;
    if (!s.tangentsStale && s.hasTangents) return;
    uploadTangents(s, *nm->tangents);
}

// ---------------------------------------------------------------------------
// PBR view: image-based lighting
// ---------------------------------------------------------------------------

bool Renderer::ensureEnvironment(int index) {
    if (envRevision_ != environmentsRevision()) { // entries were added or removed: what was kept by index may be another entry
        envRevision_ = environmentsRevision();
        envIndex_ = envFailedIndex_ = envErrorIndex_ = -1;
        envError_.clear();
        envJob_.reset();
    }
    if (index < 0 || index >= environmentCount()) index = 0;
    if (envFailedIndex_ == index) index = 0; // (a file that failed once: the built-in studio instead)
    if (!brdfTexture_) {
        const std::vector<glm::vec2> lut = brdfLut(kBrdfLutSize);
        gl::GenTextures(1, &brdfTexture_);
        gl::BindTexture(GL_TEXTURE_2D, brdfTexture_);
        gl::PixelStorei(GL_UNPACK_ALIGNMENT, 4);
        gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(kRg16f), kBrdfLutSize, kBrdfLutSize, 0, kRg, GL_FLOAT, lut.data());
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_LINEAR));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_LINEAR));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GLint(GL_CLAMP_TO_EDGE));
    }
    if (envIndex_ == index && envTexture_ && !envJob_) return true;
    if (!envJob_ || envJob_->index != index) {
        auto job = std::make_shared<EnvJob>();
        job->index = index;
        job->info = environments()[size_t(index)];
        envJob_ = job;
        std::thread([job, wake = envWake_] {
            job->ok = buildEnvironmentLighting(job->info, job->index, job->light, job->error);
            job->done = true;
            if (wake) wake();
        }).detach();
    }
    if (!envJob_->done) {
        if (envTexture_) return true; // the old one meanwhile
        while (!envJob_->done) std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    std::shared_ptr<EnvJob> job = std::move(envJob_);
    if (!job->ok) {
        envFailedIndex_ = job->index;
        envError_ = job->error;
        envErrorIndex_ = job->index;
        if (job->index == 0) return envTexture_ != 0;
        return ensureEnvironment(0);
    }
    const EnvironmentLighting& light = job->light;
    if (!envTexture_) gl::GenTextures(1, &envTexture_);
    gl::BindTexture(GL_TEXTURE_2D, envTexture_);
    gl::PixelStorei(GL_UNPACK_ALIGNMENT, 4);
    for (size_t k = 0; k < light.levels.size(); ++k) {
        const EnvImage& l = light.levels[k];
        gl::TexImage2D(GL_TEXTURE_2D, GLint(k), GLint(kRgb16f), l.width, l.height, 0, kRgb, GL_FLOAT, l.texels.data());
    }
    gl::TexParameteri(GL_TEXTURE_2D, kMaxLevel, GLint(light.levels.size()) - 1);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_LINEAR_MIPMAP_LINEAR));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_LINEAR));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(kRepeat));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GLint(GL_CLAMP_TO_EDGE));
    gl::BindTexture(GL_TEXTURE_2D, 0);
    envSh_ = light.sh;
    envIndex_ = job->index;
    return true;
}

bool Renderer::environmentPending() const { return envJob_ != nullptr; }

uint32_t Renderer::pbrPlanes(uint32_t id) const {
    for (const auto& s : slots_)
        if (s.id == id) return s.pbrPlanes;
    return 0;
}

void Renderer::setPbrUniforms(const MeshProgram& p, const RenderSettings& settings, bool textured, const MeshSlot& s) {
    if (p.envLevels < 0 && p.material < 0) return; // (not a PBR program)
    gl::ActiveTexture(p.envUnit);
    gl::BindTexture(GL_TEXTURE_2D, envTexture_);
    gl::ActiveTexture(p.brdfUnit);
    gl::BindTexture(GL_TEXTURE_2D, brdfTexture_);
    gl::ActiveTexture(kTexture8);
    gl::BindTexture(GL_TEXTURE_2D, textured ? s.ormTexture : 0);
    gl::ActiveTexture(kTexture9);
    gl::BindTexture(GL_TEXTURE_2D, textured ? s.emissiveTexture : 0);
    gl::ActiveTexture(GL_TEXTURE0);
    gl::Uniform1i(p.hasOrm, textured && s.ormTexture ? 1 : 0);
    gl::Uniform1i(p.hasEmissive, textured && s.emissiveTexture ? 1 : 0);
    gl::Uniform1f(p.envLevels, float(kEnvLevels - 1));
    gl::Uniform1f(p.exposure, settings.exposure);
    gl::Uniform1i(p.toneMap, int(settings.toneMap));
    gl::Uniform2f(p.material, std::clamp(settings.pbrRoughness, 0.0f, 1.0f), std::clamp(settings.pbrMetallic, 0.0f, 1.0f));
    gl::Uniform1f(p.pbrCavity, std::clamp(settings.pbrCavity, 0.0f, 1.0f));
    gl::UniformMatrix3fv(p.viewToEnv, 1, GL_FALSE, glm::value_ptr(frameViewToEnv_));
    gl::Uniform3fv(p.sh, 9, glm::value_ptr(envSh_.c[0]));
}

int Renderer::textureUvWidth(uint32_t id) const {
    for (const auto& s : slots_)
        if (s.id == id) return s.uvWidth;
    return 0;
}

bool Renderer::textureRejected(uint32_t id) const {
    for (const auto& s : slots_)
        if (s.id == id) return s.texturedFailed;
    return false;
}

int Renderer::liveBits() { return kLive | (MicroRenderer::ghostsWide() ? kGhostWide : 0); }

int Renderer::microGhostWay(uint32_t id) const {
    for (const auto& s : slots_)
        if (s.id == id) return s.micro ? s.micro->ghostWay() : -1;
    return -1;
}

bool Renderer::microWide(uint32_t id) const {
    for (const auto& s : slots_)
        if (s.id == id) return s.micro && s.micro->wide();
    return false;
}

bool Renderer::textureNotShown(uint32_t id) const {
    for (const auto& s : slots_)
        if (s.id == id) return s.uvsLost;
    return false;
}

GLuint Renderer::paintTexture(uint32_t id) const {
    for (const auto& s : slots_)
        if (s.id == id) return s.paintTexture;
    return 0;
}

bool Renderer::renderToImage(const Camera& camera, int width, int height, const RenderSettings& settings,
                             std::vector<uint8_t>& rgba, std::string& error) {
    // A picture of the mesh as it is: what is on its way goes first, all of it. Only where that Part is in the picture (a brush's own little one goes on).
    const bool shown = std::any_of(drawList_.begin(), drawList_.end(), [&](const DrawItem& item) { return item.id == spread_.up.id; });
    if (shown) spreadFinish("a picture of the mesh");
    if (const MeshSlot* s = shown ? slotOf(spread_.up.id) : nullptr; s && s->fresh && spread_.pace.why() == AfterLift::Why::Refused) { // (its points wait for a full sync)
        error = "The graphics card had no room for the last stroke";
        return false;
    }
    GLuint fbo[2] = {}, rb[3] = {};
    gl::GenFramebuffers(2, fbo);
    gl::GenRenderbuffers(3, rb);
    // Multisampled colour + depth for drawing, plain colour for resolving.
    gl::BindRenderbuffer(GL_RENDERBUFFER, rb[0]);
    gl::RenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_RGBA8, width, height);
    gl::BindRenderbuffer(GL_RENDERBUFFER, rb[1]);
    gl::RenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_DEPTH_COMPONENT24, width, height);
    gl::BindRenderbuffer(GL_RENDERBUFFER, rb[2]);
    gl::RenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, width, height);
    gl::BindFramebuffer(GL_FRAMEBUFFER, fbo[0]);
    gl::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb[0]);
    gl::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb[1]);
    bool ok = gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    gl::BindFramebuffer(GL_FRAMEBUFFER, fbo[1]);
    gl::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb[2]);
    ok = ok && gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (ok) {
        gl::BindFramebuffer(GL_FRAMEBUFFER, fbo[0]);
        const bool viewReferences = viewReferences_;
        viewReferences_ = false; // (renders show only the references marked "Show in renders")
        draw(camera, width, height, settings);
        viewReferences_ = viewReferences;
        gl::BindFramebuffer(GL_READ_FRAMEBUFFER, fbo[0]);
        gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo[1]);
        gl::BlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        applyOcclusion(fbo[0], fbo[1], width, height);
        gl::BindFramebuffer(GL_READ_FRAMEBUFFER, fbo[1]);
        std::vector<uint8_t> pixels(size_t(width) * size_t(height) * 4);
        gl::PixelStorei(GL_PACK_ALIGNMENT, 1);
        gl::ReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        rgba.resize(pixels.size());
        const size_t row = size_t(width) * 4;
        for (int y = 0; y < height; ++y) // GL rows are bottom-up
            std::copy_n(pixels.data() + size_t(height - 1 - y) * row, row, rgba.data() + size_t(y) * row);
    } else {
        error = "Offscreen framebuffer is not supported by this GPU/driver";
    }
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    gl::DeleteFramebuffers(2, fbo);
    gl::DeleteRenderbuffers(3, rb);
    return ok;
}

void Renderer::viewTargetDrop() {
    if (viewFbo_) {
        gl::DeleteFramebuffers(1, &viewFbo_);
        gl::DeleteFramebuffers(1, &viewResolveFbo_);
        gl::DeleteRenderbuffers(3, viewRb_);
    }
    viewFbo_ = viewResolveFbo_ = 0;
    viewW_ = viewH_ = viewSamples_ = 0;
}

void Renderer::viewTargetSwap() {
    std::swap(viewFbo_, viewKept_.fbo);
    std::swap(viewResolveFbo_, viewKept_.resolve);
    std::swap(viewRb_, viewKept_.rb);
    std::swap(viewW_, viewKept_.w);
    std::swap(viewH_, viewKept_.h);
    std::swap(viewSamples_, viewKept_.samples);
}

bool Renderer::viewTarget(int width, int height, int samples) {
    if (viewFbo_ && width == viewW_ && height == viewH_ && samples == viewSamples_) return true;
    if (width == viewW_ && height == viewH_ && samples == viewFailed_) return false; // don't retry every frame
    viewTargetSwap();
    if (viewFbo_ && width == viewW_ && height == viewH_ && samples == viewSamples_) return true;
    viewTargetDrop(); // (the one before the last: a new one takes its place)
    noteGlError("the frame's draws before the view target was made");
    gl::GenFramebuffers(1, &viewFbo_);
    gl::GenFramebuffers(1, &viewResolveFbo_);
    gl::GenRenderbuffers(3, viewRb_);
    gl::BindRenderbuffer(GL_RENDERBUFFER, viewRb_[0]);
    gl::RenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_RGBA8, width, height);
    gl::BindRenderbuffer(GL_RENDERBUFFER, viewRb_[1]);
    gl::RenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH_COMPONENT24, width, height);
    gl::BindRenderbuffer(GL_RENDERBUFFER, viewRb_[2]);
    gl::RenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, width, height);
    gl::BindFramebuffer(GL_FRAMEBUFFER, viewFbo_);
    gl::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, viewRb_[0]);
    gl::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, viewRb_[1]);
    bool ok = gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    gl::BindFramebuffer(GL_FRAMEBUFFER, viewResolveFbo_);
    gl::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, viewRb_[2]);
    ok = ok && gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE && gl::GetError() == GL_NO_ERROR;
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    viewW_ = width;
    viewH_ = height;
    if (!ok) {
        gl::DeleteFramebuffers(1, &viewFbo_);
        gl::DeleteFramebuffers(1, &viewResolveFbo_);
        gl::DeleteRenderbuffers(3, viewRb_);
        viewFbo_ = viewResolveFbo_ = 0;
        viewSamples_ = 0;
        if (viewKept_.fbo) { // (no room for both: without the one kept, once more)
            viewTargetSwap();
            viewTargetDrop();
            return viewTarget(width, height, samples);
        }
        viewFailed_ = samples;
        return false;
    }
    viewSamples_ = samples;
    viewFailed_ = 0;
    ++viewTargetsMade_;
    return true;
}


// What a report needs when the view stays empty on a phone (Mali-G72 tablet, 81.9k triangles in the bar and nothing drawn,
// 11-13): the first GL error a view draw raised (each code once; the draw's errors are otherwise cleared unlogged), and a line
// for each of the first frames: the target, the triangles asked for, the draw calls' count.
static void logViewFrame(const char* what, int width, int height, int samples, float scale, size_t triangles, bool fbo) {
    static int frames = 0;
    static unsigned seen = 0;
    if (frames >= 300) { // (the per-frame lines stop; an error is still named once per code, a texture comes long after the first seconds)
        if (fbo) noteGlError("drawing the view, after the first seconds");
        return;
    }
    for (int i = 0; i < 16; ++i) {
        const GLenum e = gl::GetError();
        if (e == GL_NO_ERROR) break;
        const unsigned bit = 1u << (e & 15u);
        if (!(seen & bit)) {
            seen |= bit;
            SDL_Log("GL error 0x%04x after drawing the view (%s; logged once per code)", unsigned(e), what);
        }
    }
    if (frames < 4 || frames == 60) // (a few at the start, one a second later)
        SDL_Log("View frame %d: %dx%d, %d samples, scale %.2f, %zu triangles drawn%s", frames, width, height, samples, double(scale), triangles,
                fbo ? " (through the view target)" : "");
    ++frames;
}

// View shadows and AO: what the pass needs from this frame (its light, the scene's size), or nothing when it is off.
void Renderer::prepareOcclusion(const RenderSettings& settings, bool pbr, const glm::mat4& view) {
    frameOcclusionWanted_ = false;
    if (thumbnailPass_ || !occlusionWanted(settings) || (!pbr && !settings.occlusionInLitSphere)) return;
    // The drawn Parts' bounds, in view space: the AO's reach and the shadows' length go with the model's size.
    AABB box;
    for (const DrawItem& item : drawList_)
        for (const auto& s : slots_)
            if (s.id == item.id && s.drawnTriangles > 0 && s.box.valid()) {
                const glm::mat4 mv = item.moved ? view * item.model : view;
                for (int c = 0; c < 8; ++c)
                    box.expand(glm::vec3(mv * glm::vec4(c & 1 ? s.box.max.x : s.box.min.x, c & 2 ? s.box.max.y : s.box.min.y,
                                                        c & 4 ? s.box.max.z : s.box.min.z, 1.0f)));
            }
    if (!box.valid()) return;
    const float r = std::max(0.5f * glm::length(box.max - box.min), 1e-5f);
    OcclusionParams& o = frameOcclusion_;
    o.ao = settings.ambientOcclusion;
    o.shadows = settings.shadows;
    o.aoStrength = settings.aoStrength;
    o.aoSoftness = settings.aoSoftness;
    o.shadowSoftness = settings.shadowSoftness;
    o.aoRadius = 0.06f * r;
    o.shadowLength = 0.4f * r;
    o.thickness = 0.06f * r;
    o.depthRange = std::max(-box.min.z, 1e-4f) * 1.05f + 1e-4f;
    if (pbr) {
        // The environment's brightest direction (its SH9's linear band, by luminance), and how much of the light
        // comes from there: a sun casts dark shadows, an even sky light ones.
        const glm::vec3 lum(0.2126f, 0.7152f, 0.0722f);
        const glm::vec3 dirEnv(glm::dot(envSh_.c[3], lum), glm::dot(envSh_.c[1], lum), glm::dot(envSh_.c[2], lum));
        const float l0 = 0.282095f * glm::dot(envSh_.c[0], lum), l1 = 0.488603f * glm::length(dirEnv);
        o.light = l1 > 1e-6f ? glm::transpose(frameViewToEnv_) * (dirEnv / glm::length(dirEnv)) : glm::vec3(0.0f, 1.0f, 0.0f);
        o.shadowDarkness = std::clamp(l1 / std::max(l0 + l1, 1e-6f), 0.3f, 0.55f);
    } else {
        o.light = lightRotation(settings.lightYaw, settings.lightPitch) * glm::normalize(glm::vec3(0.45f, 0.65f, 0.6f));
        o.shadowDarkness = 0.6f; // (the studio key's share of the light)
    }
    // An added light with Shadows on is where the shadows come from: its share of the light grows with its
    // intensity against the rest (the environment's even part, or the studio's fill and ambient).
    for (const ViewLight& l : settings.lights)
        if (l.shadows) {
            const float k = std::max(l.intensity, 0.0f) * glm::dot(glm::max(l.color, glm::vec3(0.0f)), glm::vec3(0.2126f, 0.7152f, 0.0722f));
            o.light = viewLightDirection(l.yaw, l.pitch);
            o.shadowDarkness = std::clamp(k / (k + 0.5f), 0.3f, 0.75f);
            break;
        }
    o.shadowDarkness = shadowDarknessFor(o.shadowDarkness, settings.shadowStrength);
    frameOcclusionWanted_ = true;
}

void Renderer::applyOcclusion(GLuint drawFbo, GLuint resolveFbo, int width, int height) {
    if (!frameOcclusionWanted_) return;
    if (occlusion_.apply(frameOcclusion_, drawFbo, resolveFbo, width, height, frameProj_, frameViewport_)) {
        occlusionDrawn_ = true;
    } else if (frameOcclusion_.shadows) { // (the pass couldn't run: the meshes' facing in the alpha back to opaque)
        gl::BindFramebuffer(GL_FRAMEBUFFER, resolveFbo);
        gl::Disable(GL_SCISSOR_TEST);
        gl::ColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_TRUE);
        gl::ClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        gl::Clear(GL_COLOR_BUFFER_BIT);
        gl::ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    }
    gl::Viewport(int(frameViewport_.x), int(frameViewport_.y), int(frameViewport_.z), int(frameViewport_.w)); // (as draw() left it)
}

bool Renderer::holdPicture(const Camera& camera, std::vector<float>& depth, int& w, int& h, glm::mat4& view, glm::mat4& proj, bool facts,
                           std::vector<uint8_t>* takes, uint64_t scene) {
    pictureHeld_ = wasAhead_ = false;
    viewAsDrawn_.reset();
    if (takes) takes->clear();
    if (facts && !takes && takeAhead(camera, scene, depth)) {
        w = pictureRect_.z, h = pictureRect_.w, view = pictureView_ = frameView_, proj = pictureProj_ = frameProj_;
        return pictureHeld_ = wasAhead_ = true;
    }
    ahead_ = Ahead::None;
    if (viewSpoiled_) return false; // (the next frame's)
    if (pictureFrom_.z == 0 || !viewFbo_ || pictureFrom_ != glm::ivec3(viewW_, viewH_, viewSamples_) || camera.view() != frameView_ ||
        camera.projection() != frameProj_ || !pictureLook_.material.drawable())
        return false;
    const glm::ivec4 rect = pictureRect_;
    cardNote("before the picture");
    if (!picture_.hold(viewFbo_, viewResolveFbo_, viewW_, viewH_, rect, depth, facts ? std::function<bool()>([this] { return drawFacts(); }) : nullptr, activeMasked() ? takes : nullptr)) return false;
    cardNote("with the picture");
    if (drawList_.size() > 1 && !(picture_.hasFacts() ? drawBehind(camera) : activeDepth(depth))) { // (the card knows what is behind the active Part, the processor only what is in front)
        pictureFrom_ = glm::ivec3(0); // (the view's depth is no longer the whole scene's)
        return false;
    }
    w = rect.z, h = rect.w, view = pictureView_ = frameView_, proj = pictureProj_ = frameProj_;
    return pictureHeld_ = true;
}

bool Renderer::pictureByDabs(const glm::mat4& view, const glm::mat4& proj) {
    if (drawList_.size() > 1 && !picture_.hasBehind()) return false;
    return pictureHeld_ && (picture_.knowsPixels() || pictureSettings_.unlit || !pictureLook_.needsPixels()) && picture_.byDabs(view, proj, activeMasked());
}

bool Renderer::pictureByDabsAhead(const glm::mat4& view, const glm::mat4& proj, int side) {
    if (ahead_ != Ahead::Ready || pictureHeld_ || (drawList_.size() > 1 && !picture_.hasBehind())) return true;
    if (!picture_.knowsPixels() && !pictureSettings_.unlit && pictureLook_.needsPixels()) return true;
    return picture_.byDabsAhead(view, proj, activeMasked(), side);
}

bool Renderer::activeMasked() const {
    for (const DrawItem& i : drawList_)
        for (const MeshSlot& s : slots_)
            if (i.active && s.id == i.id && s.hasMask) return true;
    return false;
}

// The Part under the brush once more, one sample a pixel, into the target ScreenPicture::hold has bound: what each pixel is, before the light.
bool Renderer::drawFacts() {
    const DrawItem* item = nullptr;
    const MeshSlot* s = nullptr;
    for (const DrawItem& i : drawList_)
        if (i.active) item = &i;
    for (const MeshSlot& m : slots_)
        if (item && m.id == item->id) s = &m;
    if (!s || s->drawnTriangles == 0 || item->glassDraw || !meshProgram(kFacts) || programs_[kFacts].failed) return false;
    const size_t drawn = lastDrawn_;
    const glm::vec4 viewport = frameViewport_;
    const bool preview = previewOnly_, still = stillWanted_;
    frameViewport_ = glm::vec4(pictureRect_);
    gl::Viewport(pictureRect_.x, pictureRect_.y, pictureRect_.z, pictureRect_.w);
    gl::Enable(GL_DEPTH_TEST);
    gl::DepthFunc(GL_LEQUAL);
    drawAlpha_ = 1.0f;
    const Aside aside(*this);
    viewPass_ = false; // (its own pass, not through draw())
    factsPass_ = true;
    drawItem(*s, *item, pictureSettings_);
    factsPass_ = false;
    gl::UseProgram(0);
    gl::ActiveTexture(kTexture2);
    gl::BindTexture(GL_TEXTURE_2D, 0);
    gl::ActiveTexture(GL_TEXTURE0);
    gl::BindVertexArray(0);
    gl::Disable(GL_DEPTH_TEST);
    frameViewport_ = viewport;
    lastDrawn_ = drawn, previewOnly_ = preview, stillWanted_ = still;
    return true;
}

void Renderer::addPictureDabs(const ScreenSculpt::News& news) {
    std::vector<std::array<glm::vec4, 5>> dabs, showing;
    const auto pack = [&](const std::vector<ScreenSculpt::OnMesh>& from, std::vector<std::array<glm::vec4, 5>>& to) { // each with its image behind it
        for (const ScreenSculpt::OnMesh& d : from)
            for (const SymCopy* copy : {static_cast<const SymCopy*>(nullptr), &news.copy}) {
                if (copy && (!news.twice || d.alone)) continue;
                if (!ScreenSculpt::packed(d, to.emplace_back(), copy)) return false;
            }
        return true;
    };
    if (!pack(news.dabs, dabs) || !pack(news.showing, showing)) return; // (a formula of its own: the app doesn't bring those here)
    PictureSurface::News n;
    n.dabs = dabs, n.showing = showing, n.twice = news.twice, n.aside = news.aside;
    const auto box = [](const ScreenSculpt::Rect& r) { return PictureSurface::Box{r.x0, r.y0, r.x1, r.y1}; };
    for (int k = 0; k < 2; ++k) n.boxes[k] = box(news.points[k]), n.over[k] = box(news.over[k]);
    picture_.surface().dabs(n);
}

// The other pane of a scaled split view as it goes to the window, kept for the frames a picture stands.
void Renderer::keepPaneForPicture(const Viewport& pane, const Viewport& small) {
    const glm::ivec4 at(pane.x, pane.y, pane.w, pane.h);
    if (!paneFbo_) gl::GenFramebuffers(1, &paneFbo_), gl::GenTextures(1, &paneTex_), paneAt_ = glm::ivec4(0);
    if (paneAt_.z != at.z || paneAt_.w != at.w) {
        gl::BindTexture(GL_TEXTURE_2D, paneTex_);
        gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), at.z, at.w, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_NEAREST));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_NEAREST));
        gl::BindTexture(GL_TEXTURE_2D, 0);
        gl::BindFramebuffer(GL_FRAMEBUFFER, paneFbo_);
        gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, paneTex_, 0);
    }
    paneAt_ = at;
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, viewResolveFbo_);
    gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, paneFbo_);
    gl::BlitFramebuffer(small.x, small.y, small.x + small.w, small.y + small.h, 0, 0, at.z, at.w, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
}

// The view as it was drawn, without the Part under the brush: what comes to light where that sinks behind another Part. In the view's own target,
// whose picture is kept already.
bool Renderer::drawBehind(const Camera& camera) {
    const std::vector<DrawItem> scene = drawList_;
    std::erase_if(drawList_, [](const DrawItem& i) { return i.active; });
    const Aside aside(*this);
    const bool moved = cameraMoved_, grid = floorGridDrawn_, occluded = occlusionDrawn_;
    gl::BindFramebuffer(GL_FRAMEBUFFER, viewFbo_);
    draw(camera, viewW_, viewH_, pictureSettings_, pictureViewport_);
    gl::Disable(GL_SCISSOR_TEST);
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, viewFbo_); // (the whole target: samples resolve only at one size and place)
    gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, viewResolveFbo_);
    gl::BlitFramebuffer(0, 0, viewW_, viewH_, 0, 0, viewW_, viewH_, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    if (occlusionWanted(pictureSettings_)) applyOcclusion(viewFbo_, viewResolveFbo_, viewW_, viewH_);
    drawList_ = scene;
    cameraMoved_ = moved;
    floorGridDrawn_ = grid, occlusionDrawn_ = occluded;
    return picture_.holdBehind(viewFbo_, viewResolveFbo_);
}

bool Renderer::pictureTakesParts(bool xray) const {
    if (drawList_.size() < 2) return true;
    int active = 0;
    for (const DrawItem& item : drawList_) {
        if (item.ghost > 0.0f || (item.active && item.glass.active())) return false;
        active += item.active;
    }
    return active == 1 && !xray;
}

bool Renderer::readPicture(std::vector<uint8_t>& rgba, int& w, int& h) const {
    if (!pictureHeld_ || !viewResolveFbo_) return false;
    w = pictureRect_.z, h = pictureRect_.w;
    const size_t row = size_t(w) * 4;
    std::vector<uint8_t> up(row * size_t(h));
    gl::BindFramebuffer(GL_FRAMEBUFFER, viewResolveFbo_);
    gl::PixelStorei(GL_PACK_ALIGNMENT, 1);
    gl::ReadPixels(pictureRect_.x, pictureRect_.y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, up.data());
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    rgba.resize(up.size());
    for (int y = 0; y < h; ++y) std::copy_n(up.data() + size_t(y) * row, row, rgba.data() + size_t(h - 1 - y) * row);
    return true;
}

bool Renderer::activeDepth(std::vector<float>& depth) {
    const DrawItem* item = nullptr;
    const MeshSlot* s = nullptr;
    for (const DrawItem& i : drawList_)
        if (i.active) item = &i;
    for (const MeshSlot& m : slots_)
        if (item && m.id == item->id) s = &m;
    if (!s || s->drawnTriangles == 0 || item->glassDraw) return false;
    // Into the view's own target, whose picture is already kept: the same samples and matrices, so the same triangles give the same depths.
    const size_t drawn = lastDrawn_;
    const glm::vec4 viewport = frameViewport_;
    frameViewport_ = glm::vec4(pictureRect_);
    gl::BindFramebuffer(GL_FRAMEBUFFER, viewFbo_);
    gl::Disable(GL_SCISSOR_TEST);
    gl::Disable(GL_BLEND);
    gl::Viewport(pictureRect_.x, pictureRect_.y, pictureRect_.z, pictureRect_.w);
    gl::DepthMask(GL_TRUE);
    gl::Clear(GL_DEPTH_BUFFER_BIT);
    gl::ColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    gl::Enable(GL_DEPTH_TEST);
    gl::DepthFunc(GL_LEQUAL);
    gl::ActiveTexture(kTexture2);
    gl::BindTexture(GL_TEXTURE_2D, litsphereTexture(pictureSettings_.litsphere));
    gl::ActiveTexture(GL_TEXTURE0);
    drawAlpha_ = 1.0f;
    drawItem(*s, *item, pictureSettings_);
    gl::UseProgram(0);
    gl::ActiveTexture(kTexture2);
    gl::BindTexture(GL_TEXTURE_2D, 0);
    gl::ActiveTexture(GL_TEXTURE0);
    gl::ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl::Disable(GL_DEPTH_TEST);
    frameViewport_ = viewport;
    lastDrawn_ = drawn;
    return picture_.holdAlone(viewFbo_, depth);
}

int Renderer::drawView(const Camera& camera, int width, int height, const RenderSettings& settings, const Viewport& viewport,
                       int samples) {
    GLint maxSamples = 1;
    gl::GetIntegerv(GL_MAX_SAMPLES, &maxSamples);
    samples = std::clamp(samples, 1, std::max(1, int(maxSamples)));
    if (directView_) samples = 1;
    // Resolution scale (#80): the view drawn into a smaller target and scaled up into the window.
    const float scale = std::clamp(settings.resolutionScale, 0.25f, 1.0f);
    const bool pane = viewport.multi && viewport.w > 0 && viewport.h > 0; // one pane of a split view (RenderViewport)
    const auto showResolved = [&] { // the view target's picture into the window, as the frame that made it did
        if (pictureSurround_.w > 0.0f) { // the window around a view drawn smaller, as the scaled view leaves it
            gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
            gl::Disable(GL_SCISSOR_TEST);
            gl::Viewport(0, 0, width, height);
            gl::ClearColor(pictureSurround_.x, pictureSurround_.y, pictureSurround_.z, 1.0f);
            gl::Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        }
        gl::BindFramebuffer(GL_READ_FRAMEBUFFER, viewResolveFbo_);
        gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        gl::BlitFramebuffer(pictureSource_.x, pictureSource_.y, pictureSource_.x + pictureSource_.z, pictureSource_.y + pictureSource_.w,
                            pictureTo_.x, pictureTo_.y, pictureTo_.x + pictureTo_.z, pictureTo_.y + pictureTo_.w, GL_COLOR_BUFFER_BIT,
                            scale < 0.999f ? GL_LINEAR : GL_NEAREST);
        gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    };
    const glm::ivec4 window(width, height, pane, settings.unlit);
    std::vector<uint8_t> stood; // (SF_VIEW_STANDS=check)
    if (!pictureHeld_ && !viewport.multi && viewStands(camera, window, viewport, samples, scale, settings)) {
        ++viewStood_;
        static const bool check = [] { const char* v = std::getenv("SF_VIEW_STANDS"); return v && (std::string_view(v) == "check" || std::string_view(v) == "blind"); }();
        if (!check) {
            occlusionDrawn_ = viewOccluded_;
            showResolved();
            return pictureFrom_.z;
        }
        stood = resolvedView();
    }
    viewAsDrawn_.reset();
    occlusionDrawn_ = false;
    // A picture that stands (holdPicture) is shown instead of the scene. In a split view it has both panes: the other one
    // stays as it was until the picture is dropped.
    if (pictureHeld_) {
        pictureLook_.contents = gl::textureUploads(); // (the drawing kept from the last frame is shaded with what was in them then)
        if (viewport.secondary) {
            if (scale < 0.999f && paneFbo_ && paneAt_ == glm::ivec4(viewport.x, viewport.y, viewport.w, viewport.h)) {
                gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
                gl::Disable(GL_SCISSOR_TEST);
                gl::Viewport(0, 0, width, height);
                gl::ClearColor(viewport.surround.x, viewport.surround.y, viewport.surround.z, 1.0f);
                gl::Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                gl::BindFramebuffer(GL_READ_FRAMEBUFFER, paneFbo_);
                gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
                gl::BlitFramebuffer(0, 0, viewport.w, viewport.h, viewport.x, viewport.y, viewport.x + viewport.w, viewport.y + viewport.h,
                                    GL_COLOR_BUFFER_BIT, GL_NEAREST);
                gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
            }
            return samples;
        }
        if (pictureWindow_ == glm::ivec4(width, height, pane, settings.unlit) && pictureScale_ == scale && camera.view() == pictureView_ &&
            camera.projection() == pictureProj_ && viewResolveFbo_ && glm::ivec2(viewW_, viewH_) == glm::ivec2(pictureFrom_) && sameLook(pictureSettings_, settings) &&
            picture_.draw(viewResolveFbo_, pictureProj_, pictureLook_, settings.unlit)) {
            showResolved();
            screenStrokeDrawn_ = true;
            return pictureFrom_.z;
        }
        pictureHeld_ = false; // (the view or the window changed: the scene again)
    }
    if (!viewport.secondary) aheadOfPicture(settings), aheadOfCard(settings);
    pictureFrom_ = glm::ivec3(0);
    viewDrawnWaiting_ += viewMayStand_ && stood.empty();
    // The view target as this frame left it, for holdPicture: what of it goes where in the window.
    const auto keepForPicture = [&](int w, int h, const glm::ivec4& source, const glm::ivec4& to, const glm::vec4& surround, const Viewport& as) {
        if (!pictureWanted_ || viewport.secondary) return;
        pictureFrom_ = glm::ivec3(w, h, viewSamples_);
        pictureWindow_ = glm::ivec4(width, height, pane, settings.unlit);
        pictureScale_ = scale;
        pictureSource_ = source, pictureTo_ = to, pictureSurround_ = surround;
        pictureLook_ = pictureLook(settings);
        pictureSettings_ = settings, pictureViewport_ = as;
        pictureRect_ = glm::ivec4(frameViewport_);
        viewSpoiled_ = false;
        if (!viewport.multi) keepViewDrawn(camera, window, viewport, samples, scale, settings);
        if (!stood.empty() && stood != resolvedView()) ++viewStoodWrong_, SDL_Log("view: WRONG: the one that stands is not the one drawn now");
    };
    if (scale < 0.999f && !directView_ && !scaleFailed_ && pane) {
        // Split view: the pane drawn smaller in its own corner of the frame-size target (the same target every pane
        // uses: a target per size would be remade twice a frame), then stretched into its place in the window.
        Viewport small = viewport;
        small.w = std::max(1, int(std::lround(viewport.w * scale)));
        small.h = std::max(1, int(std::lround(viewport.h * scale)));
        int s = samples;
        while (s > 1 && !viewTarget(width, height, s)) s /= 2;
        if (s > 1 || viewTarget(width, height, 1)) {
            gl::BindFramebuffer(GL_FRAMEBUFFER, viewFbo_);
            draw(camera, width, height, settings, small);
            logViewFrame("scaled pane", small.w, small.h, s, scale, lastDrawn_, true);
            gl::BindFramebuffer(GL_READ_FRAMEBUFFER, viewFbo_);
            gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, viewResolveFbo_);
            gl::BlitFramebuffer(small.x, small.y, small.x + small.w, small.y + small.h, small.x, small.y, small.x + small.w,
                                small.y + small.h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            applyOcclusion(viewFbo_, viewResolveFbo_, width, height);
            keepForPicture(width, height, glm::ivec4(small.x, small.y, small.w, small.h), glm::ivec4(viewport.x, viewport.y, viewport.w, viewport.h),
                           glm::vec4(0.0f), small);
            if (viewport.secondary && pictureWanted_) keepPaneForPicture(viewport, small);
            gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
            gl::Disable(GL_SCISSOR_TEST);
            gl::Viewport(0, 0, width, height);
            if (!viewport.keep) { // the window around the panes, once a frame (as draw() leaves it)
                gl::ClearColor(viewport.surround.x, viewport.surround.y, viewport.surround.z, 1.0f);
                gl::Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            }
            gl::BindFramebuffer(GL_READ_FRAMEBUFFER, viewResolveFbo_);
            gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
            gl::BlitFramebuffer(small.x, small.y, small.x + small.w, small.y + small.h, viewport.x, viewport.y,
                                viewport.x + viewport.w, viewport.y + viewport.h, GL_COLOR_BUFFER_BIT, GL_LINEAR);
            const GLenum blitError = gl::GetError();
            gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
            if (blitError == GL_NO_ERROR) return s;
            scaleFailed_ = true;
            SDL_Log("Scaled pane copy to the window failed (GL error 0x%04x); drawing at full resolution", unsigned(blitError));
        }
    } else if (scale < 0.999f && !directView_ && !scaleFailed_) {
        const int sw = std::max(1, int(std::lround(width * scale))), sh = std::max(1, int(std::lround(height * scale)));
        const bool inset = viewport.w > 0 && viewport.h > 0;
        Viewport small = viewport;
        if (inset) {
            small.x = int(std::lround(viewport.x * scale));
            small.y = int(std::lround(viewport.y * scale));
            small.w = std::max(1, int(std::lround(viewport.w * scale)));
            small.h = std::max(1, int(std::lround(viewport.h * scale)));
        }
        int s = samples;
        while (s > 1 && !viewTarget(sw, sh, s)) s /= 2;
        if (s > 1 || viewTarget(sw, sh, 1)) {
            gl::BindFramebuffer(GL_FRAMEBUFFER, viewFbo_);
            draw(camera, sw, sh, settings, small);
            logViewFrame("scaled view", sw, sh, s, scale, lastDrawn_, true);
            gl::BindFramebuffer(GL_READ_FRAMEBUFFER, viewFbo_);
            gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, viewResolveFbo_);
            gl::BlitFramebuffer(0, 0, sw, sh, 0, 0, sw, sh, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            applyOcclusion(viewFbo_, viewResolveFbo_, sw, sh);
            keepForPicture(sw, sh, inset ? glm::ivec4(small.x, small.y, small.w, small.h) : glm::ivec4(0, 0, sw, sh),
                           inset ? glm::ivec4(viewport.x, viewport.y, viewport.w, viewport.h) : glm::ivec4(0, 0, width, height),
                           inset ? glm::vec4(viewport.surround, 1.0f) : glm::vec4(0.0f), small);
            gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
            gl::Disable(GL_SCISSOR_TEST);
            gl::Viewport(0, 0, width, height);
            if (inset) { // the window around the view, as draw() leaves it
                gl::ClearColor(viewport.surround.x, viewport.surround.y, viewport.surround.z, 1.0f);
                gl::Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            }
            gl::BindFramebuffer(GL_READ_FRAMEBUFFER, viewResolveFbo_);
            gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
            if (inset)
                gl::BlitFramebuffer(small.x, small.y, small.x + small.w, small.y + small.h, viewport.x, viewport.y,
                                    viewport.x + viewport.w, viewport.y + viewport.h, GL_COLOR_BUFFER_BIT, GL_LINEAR);
            else gl::BlitFramebuffer(0, 0, sw, sh, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_LINEAR);
            const GLenum blitError = gl::GetError();
            gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
            if (blitError == GL_NO_ERROR) return s;
            scaleFailed_ = true; // (don't try every frame)
            SDL_Log("Scaled view copy to the window failed (GL error 0x%04x); drawing at full resolution", unsigned(blitError));
        }
    }
    while (samples > 1 && !viewTarget(width, height, samples)) samples /= 2;
    screenStrokeDrawn_ = false;
    // A screen stroke needs the view in a target it can read back: through the single-sample one when no AA.
    const int activeLitSphere = litsphereOf(activeLitSphere_, settings); // (the active Part's own material, if it has one)
    const bool screen = !viewport.secondary && !screenStroke_.dabs.empty() && activeLitSphere >= 0 && !settings.pbr() && !settings.unlit;
    // ... and so do the view's shadows and AO (they read its depth).
    const bool occlusion = occlusionWanted(settings);
    // ... and a glass Part's refraction copies the frame (core/PartGlass.h): from the view target, whose format the copy
    // always matches (the window's may not: last frame's glass decides, one frame late at most).
    const bool glass = glassDrawnLast_ && settings.glassRefraction;
    if (samples <= 1 && !((screen || occlusion || glass || pictureWanted_) && viewTarget(width, height, 1))) {
        gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
        draw(camera, width, height, settings, viewport);
        logViewFrame("window", width, height, 1, 1.0f, lastDrawn_, false);
        return 1;
    }
    gl::BindFramebuffer(GL_FRAMEBUFFER, viewFbo_);
    draw(camera, width, height, settings, viewport);
    logViewFrame("view target", width, height, samples, 1.0f, lastDrawn_, true);
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, viewFbo_); // resolve: same format and size on both sides
    gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, viewResolveFbo_);
    // A later pane of a split view copies only its own rect: the rest of the target is the panes before it (or stale).
    const bool keepPane = pane && viewport.keep;
    if (keepPane)
        gl::BlitFramebuffer(viewport.x, viewport.y, viewport.x + viewport.w, viewport.y + viewport.h, viewport.x, viewport.y,
                            viewport.x + viewport.w, viewport.y + viewport.h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    else gl::BlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    if (occlusion) applyOcclusion(viewFbo_, viewResolveFbo_, width, height);
    keepForPicture(width, height, glm::ivec4(0, 0, width, height), glm::ivec4(0, 0, width, height), glm::vec4(0.0f), viewport);
    if (screen)
        screenStrokeDrawn_ = screenPass_.apply(screenStroke_, viewFbo_, viewResolveFbo_, width, height, frameView_, frameProj_,
                                               frameViewport_, litsphereTexture(activeLitSphere),
                                               lightRotation(settings.lightYaw, settings.lightPitch));
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, viewResolveFbo_); // single-sample blit: may convert to the window's format
    gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    if (keepPane)
        gl::BlitFramebuffer(viewport.x, viewport.y, viewport.x + viewport.w, viewport.y + viewport.h, viewport.x, viewport.y,
                            viewport.x + viewport.w, viewport.y + viewport.h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    else gl::BlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    const GLenum blitError = gl::GetError();
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    if (blitError != GL_NO_ERROR) { // the view never reached the window: draw this frame and later ones directly
        directView_ = true;
        SDL_Log("View copy to the window failed (GL error 0x%04x); drawing the view directly without antialiasing",
                unsigned(blitError));
        draw(camera, width, height, settings, viewport);
        return 1;
    }
    return samples;
}

bool Renderer::beginCapture(int width, int height, std::string& error) {
    if (width != captureW_ || height != captureH_) {
        if (captureFbo_[0]) {
            gl::DeleteFramebuffers(2, captureFbo_);
            gl::DeleteRenderbuffers(3, captureRb_);
        }
        gl::GenFramebuffers(2, captureFbo_);
        gl::GenRenderbuffers(3, captureRb_);
        gl::BindRenderbuffer(GL_RENDERBUFFER, captureRb_[0]);
        gl::RenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_RGBA8, width, height);
        gl::BindRenderbuffer(GL_RENDERBUFFER, captureRb_[1]);
        gl::RenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_DEPTH_COMPONENT24, width, height);
        gl::BindRenderbuffer(GL_RENDERBUFFER, captureRb_[2]);
        gl::RenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, width, height);
        gl::BindFramebuffer(GL_FRAMEBUFFER, captureFbo_[0]);
        gl::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, captureRb_[0]);
        gl::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, captureRb_[1]);
        bool ok = gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        gl::BindFramebuffer(GL_FRAMEBUFFER, captureFbo_[1]);
        gl::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, captureRb_[2]);
        ok = ok && gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        if (!ok) {
            error = "Offscreen framebuffer is not supported by this GPU/driver";
            return false;
        }
        captureW_ = width;
        captureH_ = height;
    }
    gl::BindFramebuffer(GL_FRAMEBUFFER, captureFbo_[0]);
    return true;
}

void Renderer::captureViewDrawn() {
    occlusionDrawn_ = false;
    applyOcclusion(captureFbo_[0], captureFbo_[0], captureW_, captureH_); // (into the multisample target itself)
    gl::BindFramebuffer(GL_FRAMEBUFFER, captureFbo_[0]);
}

void Renderer::endCapture(std::vector<uint8_t>& rgba) {
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, captureFbo_[0]);
    gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, captureFbo_[1]);
    gl::BlitFramebuffer(0, 0, captureW_, captureH_, 0, 0, captureW_, captureH_, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, captureFbo_[1]);
    rgba.resize(size_t(captureW_) * size_t(captureH_) * 4);
    gl::PixelStorei(GL_PACK_ALIGNMENT, 1);
    gl::ReadPixels(0, 0, captureW_, captureH_, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    // Flip to top-down rows for video encoders.
    const size_t row = size_t(captureW_) * 4;
    std::vector<uint8_t> tmp(row);
    for (int y = 0; y < captureH_ / 2; ++y) {
        uint8_t* a = rgba.data() + size_t(y) * row;
        uint8_t* b = rgba.data() + size_t(captureH_ - 1 - y) * row;
        std::copy_n(a, row, tmp.data());
        std::copy_n(b, row, a);
        std::copy_n(tmp.data(), row, b);
    }
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::setReferences(const std::vector<ReferenceImage>& refs) {
    if (refs.empty() && references_.empty() && referenceTextures_.empty()) return; // (every frame: nothing to copy)
    references_ = refs;
    for (size_t i = 0; i < referenceTextures_.size();) { // textures of images no longer in the list go
        const Image* img = referenceTextures_[i].image.get();
        const bool used = std::any_of(refs.begin(), refs.end(), [&](const ReferenceImage& r) { return r.image.get() == img; });
        if (used) {
            ++i;
            continue;
        }
        gl::DeleteTextures(1, &referenceTextures_[i].tex);
        referenceTextures_.erase(referenceTextures_.begin() + std::ptrdiff_t(i));
    }
}

void Renderer::drawReferences(bool behind, const glm::mat4& view, const glm::mat4& proj, bool ortho, float aspect) {
    if (thumbnailPass_) return;
    bool started = false;
    for (const ReferenceImage& r : references_) {
        if (!r.shown() || behind != (r.mode == ReferenceMode::Behind) || (!viewReferences_ && !r.inRenders)) continue;
        const float alpha = std::clamp(r.opacity, 0.0f, 1.0f) * r.facing(view, ortho);
        if (alpha < 1.0f / 255.0f) continue;
        auto t = std::find_if(referenceTextures_.begin(), referenceTextures_.end(),
                              [&](const ReferenceTexture& x) { return x.image == r.image; });
        if (t == referenceTextures_.end()) { // uploaded once per image, with mip levels (zoomed out it stays smooth)
            ReferenceTexture nt{r.image, 0};
            gl::GenTextures(1, &nt.tex);
            gl::BindTexture(GL_TEXTURE_2D, nt.tex);
            gl::PixelStorei(GL_UNPACK_ALIGNMENT, 1);
            gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), r.image->width, r.image->height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                           r.image->rgba.data());
            gl::GenerateMipmap(GL_TEXTURE_2D);
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_LINEAR_MIPMAP_LINEAR));
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_LINEAR));
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
            gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GLint(GL_CLAMP_TO_EDGE));
            referenceTextures_.push_back(nt);
            t = referenceTextures_.end() - 1;
        }
        if (!started) {
            if (!referenceProgram_) { // linked when the first reference is drawn: none shown costs nothing
                std::string error;
                referenceProgram_ = link(kReferenceVS, kReferenceFS, error);
                if (!referenceProgram_) {
                    SDL_Log("reference images: %s", error.c_str());
                    return;
                }
            }
            started = true;
            gl::UseProgram(referenceProgram_);
            gl::BindVertexArray(emptyVao_);
            gl::Enable(GL_BLEND);
            gl::BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            gl::DepthMask(GL_FALSE); // (never in the depth: nothing it covers is hidden from picks or later passes)
            if (behind) gl::Disable(GL_DEPTH_TEST);
            gl::Uniform1i(gl::GetUniformLocation(referenceProgram_, "uTex"), 0);
            gl::ActiveTexture(GL_TEXTURE0);
        }
        const std::array<glm::vec3, 4> c = r.corners(aspect);
        glm::vec4 clip[4], uv[4];
        static constexpr int kStrip[4] = {0, 1, 3, 2}; // (the corners as a triangle strip)
        for (int k = 0; k < 4; ++k) {
            const glm::vec3& p = c[size_t(kStrip[k])];
            clip[k] = behind ? glm::vec4(p.x * 2.0f - 1.0f, 1.0f - p.y * 2.0f, 0.0f, 1.0f) : proj * view * glm::vec4(p, 1.0f);
            uv[k] = glm::vec4(r.cornerUv(kStrip[k]), 0.0f, 0.0f);
        }
        gl::Uniform4fv(gl::GetUniformLocation(referenceProgram_, "uClip"), 4, glm::value_ptr(clip[0]));
        gl::Uniform4fv(gl::GetUniformLocation(referenceProgram_, "uUv"), 4, glm::value_ptr(uv[0]));
        gl::Uniform1f(gl::GetUniformLocation(referenceProgram_, "uAlpha"), alpha);
        gl::BindTexture(GL_TEXTURE_2D, t->tex);
        gl::DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    if (!started) return;
    gl::BindTexture(GL_TEXTURE_2D, 0);
    gl::Disable(GL_BLEND);
    gl::DepthMask(GL_TRUE);
    if (behind) gl::Disable(GL_DEPTH_TEST); // (the background pass runs with it off; draw() turns it on next)
    else gl::Enable(GL_DEPTH_TEST);
}

void Renderer::draw(const Camera& camera, int targetWidth, int targetHeight, const RenderSettings& settings,
                    const Viewport& viewport) {
    drawnTwice_ += waitingOnMesh_ > 0 && !spreading();
    if (!thumbnailPass_) aheadWanted_ = false, aheadSpent_ = std::exchange(aheadCarried_, 0.0), aheadHand(settings); // (RendererAhead.cpp)
    if (!settings.motionProxy) lodBudget_ = triangleBudget(settings); // (sync builds coarse levels of meshes over it)
    // SF_FRAME_LOG=ms (App.cpp): a draw slower than that says where its time went (lit spheres, environment, Parts).
    static const double drawLogMs = std::getenv("SF_FRAME_LOG") ? std::atof(std::getenv("SF_FRAME_LOG")) : -1.0;
    const auto drawStart = std::chrono::steady_clock::now();
    double drawMarks[4] = {};
    const auto drawMark = [&](int i) {
        if (drawLogMs >= 0.0) drawMarks[i] = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - drawStart).count();
    };
    struct DrawLog {
        const double& limit;
        const double* marks;
        std::chrono::steady_clock::time_point start;
        ~DrawLog() {
            if (limit < 0.0) return;
            const double total = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            if (total > limit)
                SDL_Log("draw %.1f ms: lit spheres %.1f, environment %.1f, Parts %.1f, the rest %.1f", total, marks[0],
                        marks[1] - marks[0], marks[2] - marks[1], total - marks[2]);
        }
    } drawLog{drawLogMs, drawMarks, drawStart};
    syncLitSpheres();
    drawMark(0);
    forceBackfaces_ = settings.backfaceCulling && !thumbnailPass_; // (#68; thumbnails show the whole Part)
    // Known state before the clears: a scissor box, colour mask or depth mask left over from another pass (UI,
    // overlays, calibration) makes glClear partial. Some drivers (NVIDIA on Windows, #29) then show old frames
    // under the cursor and stale depth hides the mesh.
    gl::Disable(GL_SCISSOR_TEST);
    gl::ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl::DepthMask(GL_TRUE);
    gl::Viewport(0, 0, targetWidth, targetHeight);
    const bool inset = viewport.w > 0 && viewport.h > 0;
    if (inset) {
        if (!viewport.keep) { // (a second pane of a split view keeps what the first drew around it)
            gl::ClearColor(viewport.surround.x, viewport.surround.y, viewport.surround.z, 1.0f);
            gl::Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        }
        gl::Viewport(viewport.x, viewport.y, viewport.w, viewport.h);
        gl::Scissor(viewport.x, viewport.y, viewport.w, viewport.h);
        gl::Enable(GL_SCISSOR_TEST);
    }
    const int fbWidth = inset ? viewport.w : targetWidth, fbHeight = inset ? viewport.h : targetHeight;
    if (thumbnailPass_) gl::ClearColor(0.0f, 0.0f, 0.0f, 0.0f); // renderMeshThumbnail: transparent background
    else if (!settings.gradientBackground)
        gl::ClearColor(settings.backgroundColor.x, settings.backgroundColor.y, settings.backgroundColor.z, 1.0f);
    else gl::ClearColor(0.075f, 0.075f, 0.08f, 1.0f);
    gl::Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    gl::Enable(GL_MULTISAMPLE);
    struct ScissorOff {
        bool on;
        ~ScissorOff() {
            if (on) gl::Disable(GL_SCISSOR_TEST);
        }
    } scissorOff{inset};

    const glm::mat4 view = camera.view(), proj = camera.projection();
    // PBR view: the environment's lighting (built when it first shows), and the rotation from view space into it.
    // (Thumbnails use whatever environment the view has: their settings must not start another build.)
    const bool pbr = settings.pbr() && (thumbnailPass_ ? envTexture_ != 0 : ensureEnvironment(settings.environment));
    drawMark(1);
    if (pbr) {
        const float yaw = glm::radians(settings.environmentRotation);
        const glm::mat3 spin(glm::vec3(std::cos(yaw), 0.0f, -std::sin(yaw)), glm::vec3(0.0f, 1.0f, 0.0f),
                             glm::vec3(std::sin(yaw), 0.0f, std::cos(yaw)));
        // Fixed in the world: view space -> world -> the environment's yaw, so the environment stays where it is as the
        // camera orbits. Fixed to the view: view space straight into the environment, which turns with the camera.
        frameViewToEnv_ = settings.environmentFixedToView ? spin : spin * glm::transpose(glm::mat3(view));
        if (!thumbnailPass_) envLookDirection_ = frameViewToEnv_ * glm::vec3(0.0f, 0.0f, -1.0f); // (not the Parts' thumbnails)
    }

    // Background: charcoal with a radial vignette (or the flat colour cleared above); in the PBR view optionally
    // the environment itself, blurred.
    gl::Disable(GL_DEPTH_TEST);
    gl::BindVertexArray(emptyVao_);
    if (!thumbnailPass_ && pbr && settings.environmentBackground) {
        if (!envBgProgram_) {
            std::string error;
            envBgProgram_ = link(kBgVS, kEnvBgFS, error);
        }
        if (envBgProgram_) {
            gl::UseProgram(envBgProgram_);
            auto at = [&](const char* n) { return gl::GetUniformLocation(envBgProgram_, n); };
            const glm::mat4 invProj = glm::inverse(proj);
            gl::UniformMatrix4fv(at("uInvProj"), 1, GL_FALSE, glm::value_ptr(invProj));
            gl::UniformMatrix3fv(at("uViewToEnv"), 1, GL_FALSE, glm::value_ptr(frameViewToEnv_));
            gl::Uniform1f(at("uLod"), std::clamp(settings.backgroundBlur, 0.0f, 1.0f) * float(kEnvLevels - 1));
            gl::Uniform1f(at("uExposure"), settings.exposure);
            gl::Uniform1i(at("uToneMap"), int(settings.toneMap));
            gl::Uniform1i(at("uEnvTex"), 10);
            gl::ActiveTexture(kTexture10);
            gl::BindTexture(GL_TEXTURE_2D, envTexture_);
            gl::ActiveTexture(GL_TEXTURE0);
            gl::DrawArrays(GL_TRIANGLES, 0, 3);
        }
    } else if (!thumbnailPass_ && settings.gradientBackground) {
        gl::UseProgram(bgProgram_);
        gl::Uniform3fv(gl::GetUniformLocation(bgProgram_, "uCentre"), 1, glm::value_ptr(settings.gradientCentre));
        gl::Uniform3fv(gl::GetUniformLocation(bgProgram_, "uEdge"), 1, glm::value_ptr(settings.gradientEdge));
        gl::DrawArrays(GL_TRIANGLES, 0, 3);
    }

    const float viewAspect = float(fbWidth) / float(std::max(fbHeight, 1));
    if (!references_.empty()) drawReferences(true, view, proj, camera.ortho, viewAspect); // (Behind the model)

    frameView_ = view;
    frameProj_ = proj;
    frameViewport_ = inset ? glm::vec4(float(viewport.x), float(viewport.y), float(viewport.w), float(viewport.h))
                           : glm::vec4(0.0f, 0.0f, float(targetWidth), float(targetHeight));
    frameCull_ = CullView::from(view, proj);
    cameraMoved_ = frameCull_.eye != prevEye_ || frameCull_.forward != prevForward_;
    prevEye_ = frameCull_.eye, prevForward_ = frameCull_.forward;
    lastDrawn_ = 0;
    lastCoarseClusters_ = 0;
    previewOnly_ = stillWanted_ = false;
    viewPass_ = !aside_ && !settings.fullDetail; // (a thumbnail or an offline frame says nothing of the view)
    if (viewPass_) {
        viewDrawn_ = true;
        viewCoarse_ = false;
        StillRate& rate = previewWaits_ && waitRate_.any > 0.0 ? waitRate_ : stillRate_;
        const bool wanted = !settings.motionProxy && !settings.stroking &&
                            rate.tryWanted(previewMs_, previewLimitMs_, previewTriangles_);
        // (not under a hand: the pen that comes down in a slow frame waits for it)
        fullTry_ = wanted && std::min(settings.stillSeconds, settings.idleSeconds) >= StillRate::kFullTryDelay;
        if (fullTry_) rate.tried = previewTriangles_;
        stillWanted_ = wanted && !fullTry_; // (the frames go on until it is due)
        previewMs_ = 0.0;
        previewWaits_ = false;
        previewTriangles_ = 0;
    }
    gl::Enable(GL_DEPTH_TEST);
    gl::DepthFunc(GL_LEQUAL);
    floorGridDrawn_ = false;
    prepareOcclusion(settings, pbr, view);
    if (settings.floorGrid) drawFloorGrid(camera, view, proj, settings); // (under everything: the Parts paint over it)
    if (drawList_.empty() || !settings.showMesh) {
        if (!references_.empty()) drawReferences(false, view, proj, camera.ortho, viewAspect);
        if (settings.showSplats) drawSplats(view, proj, fbWidth, fbHeight, settings.splatOpacity, settings.splatViewColor,
                                          settings.splatShPerVertex);
        gl::UseProgram(0);
        return;
    }

    auto findSlot = [this](uint32_t id) -> const MeshSlot* {
        for (const auto& s : slots_)
            if (s.id == id) return &s;
        return nullptr;
    };

    gl::ActiveTexture(kTexture2);
    gl::BindTexture(GL_TEXTURE_2D, litsphereTexture(settings.litsphere));
    gl::ActiveTexture(GL_TEXTURE0);
    // (No polygon offset on the fills: under the wireframe its lines move toward the eye instead, kWireVS. Stepping every
    // Part back by its own triangles' slope made a garment or a copy 0.5-2% off the body fight at rest.)
    // X-Ray (#80, #91): the other Parts are see-through, or the active one when it is the only one shown.
    const bool xray = settings.xray && !thumbnailPass_;
    bool others = false;
    for (const DrawItem& item : drawList_)
        if (const MeshSlot* s = findSlot(item.id); s && s->drawnTriangles > 0 && !item.active) others = true;
    auto seeThrough = [&](const DrawItem& item) { return xray && (others ? !item.active : true); };
    bool ghosts = false; // (SceneMesh::ghost: after the opaque Parts and X-Ray, below)
    for (const DrawItem& item : drawList_) ghosts = ghosts || (item.ghost > 0.0f && !seeThrough(item));
    drawAlpha_ = 1.0f;
    // Glass Parts (core/PartGlass.h) wait for their own pass after the opaque ones (a micro-displaced Part too: drawMicro
    // takes the pass's cull and program); a thumbnail shows the Part as it is, not see-through.
    std::vector<DrawItem*> glassItems;
    for (DrawItem& item : drawList_) {
        const MeshSlot* s = thumbnailPass_ || !item.glass.active() ? nullptr : findSlot(item.id);
        item.glassDraw = s && s->drawnTriangles > 0;
        if (item.glassDraw) glassItems.push_back(&item);
    }
    if (!thumbnailPass_) { // (a Part thumbnail's draw has no glass: it must not end the view's)
        glassDrawnLast_ = !glassItems.empty();
        glassItemsLast_ = int(glassItems.size());
        if (glassItems.empty()) { // (no glass: nothing of it stays in memory)
            if (backDepthTex_) freeBackDepth();
            if (sceneColorTex_) freeSceneColor();
            if (sceneDepthTex_) freeSceneDepth();
            glassRefractionLast_ = false;
        }
    }
    for (const DrawItem& item : drawList_)
        if (const MeshSlot* s = findSlot(item.id); s && s->drawnTriangles > 0 && !seeThrough(item) && !(item.ghost > 0.0f))
            drawItem(*s, item, settings);
    drawMark(2);
    if (!references_.empty()) { // In the scene: behind or in front of the opaque Parts, under the see-through ones
        drawReferences(false, view, proj, camera.ortho, viewAspect);
    }
    if (xray) {
        gl::Enable(GL_BLEND);
        gl::BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        const float opacity = std::clamp(settings.xrayOpacity, kXrayMinOpacity, 1.0f);
        if (others) {
            // Only each see-through Part's nearest surface: its depth first, then its colour where that depth is
            // (no inside folds or back faces piling up), over the opaque active Part.
            gl::ColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
            for (const DrawItem& item : drawList_)
                if (const MeshSlot* s = findSlot(item.id); s && s->drawnTriangles > 0 && seeThrough(item))
                    drawItem(*s, item, settings);
            gl::ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            gl::DepthMask(GL_FALSE);
            drawAlpha_ = opacity;
            for (const DrawItem& item : drawList_)
                if (const MeshSlot* s = findSlot(item.id); s && s->drawnTriangles > 0 && seeThrough(item))
                    drawItem(*s, item, settings);
        } else {
            // The lone active Part: its nearest back faces, then its nearest front faces over them, so the far side and
            // insides show through in order and a dense Part doesn't pile its folds into soup: each layer is a depth
            // pre-pass (colour off) and then its colour where that depth is. The same sorted blended path any later
            // see-through material (glass) can reuse: depth first, colour at equal depth, no depth write while blending.
            keepBackfaces_ = true;
            for (GLenum cull : {GL_FRONT, GL_BACK}) {
                xrayCull_ = cull;
                gl::ColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
                gl::DepthMask(GL_TRUE);
                for (const DrawItem& item : drawList_)
                    if (const MeshSlot* s = findSlot(item.id); s && s->drawnTriangles > 0)
                        drawItem(*s, item, settings);
                gl::ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
                gl::DepthMask(GL_FALSE);
                drawAlpha_ = opacity;
                for (const DrawItem& item : drawList_)
                    if (const MeshSlot* s = findSlot(item.id); s && s->drawnTriangles > 0)
                        drawItem(*s, item, settings);
                drawAlpha_ = 1.0f;
            }
            xrayCull_ = 0;
            keepBackfaces_ = false;
        }
        drawAlpha_ = 1.0f;
        gl::DepthMask(GL_TRUE);
        gl::Disable(GL_BLEND);
    }
    if (ghosts) { // as X-Ray draws the other Parts: each ghost's nearest surface, depth first, then its colour there, blended
        gl::Enable(GL_BLEND);
        gl::BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        for (int pass = 0; pass < 2; ++pass) {
            gl::ColorMask(pass ? GL_TRUE : GL_FALSE, pass ? GL_TRUE : GL_FALSE, pass ? GL_TRUE : GL_FALSE, pass ? GL_TRUE : GL_FALSE);
            gl::DepthMask(pass ? GL_FALSE : GL_TRUE);
            for (const DrawItem& item : drawList_) {
                if (!(item.ghost > 0.0f) || seeThrough(item)) continue;
                const MeshSlot* s = findSlot(item.id);
                if (!s || s->drawnTriangles == 0) continue;
                drawAlpha_ = pass ? item.ghost : 1.0f;
                drawItem(*s, item, settings);
            }
        }
        // Where it is hidden (inside or behind the other Parts): faintly, so a cutter sunk into the base still shows where it is.
        gl::DepthFunc(GL_GREATER);
        for (const DrawItem& item : drawList_) {
            if (!(item.ghost > 0.0f) || seeThrough(item)) continue;
            const MeshSlot* s = findSlot(item.id);
            if (!s || s->drawnTriangles == 0) continue;
            drawAlpha_ = item.ghost * 0.35f;
            drawItem(*s, item, settings);
        }
        gl::DepthFunc(GL_LEQUAL);
        drawAlpha_ = 1.0f;
        gl::DepthMask(GL_TRUE);
        gl::Disable(GL_BLEND);
    }
    if (!glassItems.empty()) {
        // The opaque Parts' depth, for the refraction (a sample that lands on a Part in front of the glass is not bent onto
        // it): a depth-only pass into its own target, the same draws as above. Only while a glass Part is visible.
        sceneDepthReady_ = false;
        if (settings.glassRefraction && !thumbnailPass_ && ensureSceneDepth(targetWidth, targetHeight)) {
            GLint previous = 0;
            gl::GetIntegerv(kDrawFramebufferBinding, &previous);
            gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, sceneDepthFbo_);
            gl::ColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
            gl::DepthMask(GL_TRUE);
            gl::Clear(GL_DEPTH_BUFFER_BIT);
            glassPass_ = 3;
            for (const DrawItem& item : drawList_)
                if (const MeshSlot* s = findSlot(item.id); s && s->drawnTriangles > 0 && !item.glassDraw && !seeThrough(item) && !(item.ghost > 0.0f))
                    drawItem(*s, item, settings);
            glassPass_ = 0;
            gl::ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            if (static const char* row = std::getenv("SF_GLASS_DEPTH_ROW"); row) { // SF_GLASS_DEPTH_ROW=y: the depth pass's values along that row (debug)
                gl::BindFramebuffer(GL_READ_FRAMEBUFFER, sceneDepthFbo_);
                std::string line;
                for (int x = 520; x <= 760; x += 20) {
                    float d = -1.0f;
                    gl::ReadPixels(x, std::atoi(row), 1, 1, kGlassDepthComponent, GL_FLOAT, &d);
                    line += " " + std::to_string(x) + ":" + std::to_string(d).substr(0, 7);
                }
                SDL_Log("glass depth pass row %s:%s (GL error 0x%04x)", row, line.c_str(), unsigned(gl::GetError()));
                gl::BindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(previous));
            }
            gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(previous));
            sceneDepthReady_ = true;
        }
        drawGlassParts(glassItems, targetWidth, targetHeight, settings);
    }
    proxyUsed_ = settings.motionProxy;
    for (GLenum unit : {kTexture7, kTexture6, GL_TEXTURE3, GL_TEXTURE1}) {
        gl::ActiveTexture(unit);
        gl::BindTexture(GL_TEXTURE_BUFFER, 0);
    }
    for (GLenum unit : {kTexture15, kTexture14, kTexture13, kTexture11, kTexture10, kTexture9, kTexture8, kTexture7, kTexture6, kTexture5, GL_TEXTURE4, GL_TEXTURE3, kTexture2}) {
        gl::ActiveTexture(unit);
        gl::BindTexture(GL_TEXTURE_2D, 0);
    }
    gl::ActiveTexture(GL_TEXTURE0);

    if (settings.wireframe) { // the active Part only
        // Two programs: edge lists fade their sub-pixel edges (kWireLineGS); triangle outlines draw as before.
        glm::mat4 wireView = view; // the item's (view * model for a moved linked copy)
        static const glm::vec4 kGrabOff(0.0f, 1.0f, 0.0f, 0.0f);
        auto use = [&](GLuint prog, const MeshSlot& slot) {
            gl::UseProgram(prog);
            gl::UniformMatrix4fv(gl::GetUniformLocation(prog, "uView"), 1, GL_FALSE, glm::value_ptr(wireView));
            gl::UniformMatrix4fv(gl::GetUniformLocation(prog, "uProj"), 1, GL_FALSE, glm::value_ptr(proj));
            gl::Uniform3fv(gl::GetUniformLocation(prog, "uGridOrigin"), 1, glm::value_ptr(slot.grid.origin));
            gl::Uniform1f(gl::GetUniformLocation(prog, "uGridStep"), slot.grid.step);
            gl::Uniform2f(gl::GetUniformLocation(prog, "uViewportPx"), float(fbWidth), float(fbHeight));
            gl::Uniform1i(gl::GetUniformLocation(prog, "uGrabWords"), GrabWeights::kUnit);
            gl::Uniform4fv(gl::GetUniformLocation(prog, "uGrab"), 1, glm::value_ptr(kGrabOff));
            const auto at = [&](const char* name) { return gl::GetUniformLocation(prog, name); };
            gl::Uniform1i(at("uWait"), kWaitUnit);
            gl::Uniform1i(at("uCard"), kCardUnit);
            gl::Uniform1i(at("uCardMap"), GrabWeights::kMapUnit);
            gl::Uniform1i(at("uCardKept"), CardKept::kUnit);
            bindWaiting(slot.id, at("uWaiting"));
            return prog;
        };
        // The clusters a Move drag moves (setGrab), with the drag; the rest as they are.
        const auto drawWire = [&](const MeshSlot& s, GLuint prog, GLenum mode, DrawPart part) {
            if (s.id != ghostId_ || s.id != grabId_ || ghost_.empty() || !ghost_.weights || !grab_.fits(s.order))
                return drawClusters(s, drawClusters_, mode, part, -1);
            std::vector<uint32_t> moved;
            std::erase_if(drawClusters_, [&](uint32_t c) {
                if (grab_.reaches(c)) moved.push_back(c);
                return grab_.reaches(c);
            });
            drawClusters(s, drawClusters_, mode, part, -1);
            std::vector<glm::vec4> grab{glm::vec4(grab_.steps() ? 3.0f : grab_.formula() ? 2.0f : 1.0f, ghost_.dabs[0].radius, 0.0f, 0.0f)};
            for (const GhostDab& d : ghost_.dabs) grab.push_back(glm::vec4(d.normal, 0.0f));
            const GLint at = gl::GetUniformLocation(prog, "uGrab");
            if (grab_.formula() && !grab_.steps()) {
                gl::Uniform4fv(gl::GetUniformLocation(prog, "uGrabHow"), 1, glm::value_ptr(grabHow_));
                gl::Uniform4fv(gl::GetUniformLocation(prog, "uGrabAt"), GLsizei(grabAt_.size()), glm::value_ptr(grabAt_[0]));
            }
            gl::Uniform4fv(at, GLsizei(grab.size()), glm::value_ptr(grab[0]));
            grab_.bind();
            drawClusters(s, moved, mode, part, -1);
            grab_.unbind();
            gl::Uniform4fv(at, 1, glm::value_ptr(kGrabOff));
        };
        gl::Enable(GL_BLEND);
        gl::BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        gl::DepthMask(GL_FALSE);
        for (const DrawItem& item : drawList_) {
            const MeshSlot* s = item.active ? findSlot(item.id) : nullptr;
            if (!s || s->drawnTriangles == 0 || s->micro) continue; // (micro levels: drawMicro draws theirs)
            wireView = item.moved ? view * item.model : view; // (a linked copy, #94)
            const CullView frameCull = frameCull_;
            if (item.moved) frameCull_ = CullView::from(wireView, proj);
            cull(*s, frameCull_);
            if (!s->patches.empty() && s->patchVao) { // dynamic topology's patches
                const bool lines = s->patchLinesOn;
                const GLuint prog = use(lines ? wireLineProgram_ : wireProgram_, *s);
                gl::Uniform1f(gl::GetUniformLocation(prog, "uAlpha"), lines ? 0.5775f : 0.35f);
                if (!lines) gl::PolygonMode(GL_FRONT_AND_BACK, GL_LINE);
                gl::BindVertexArray(lines ? s->patchLineVao : s->patchVao);
                drawPatches(*s, lines ? GL_LINES : GL_TRIANGLES, lines ? DrawPart::Lines : DrawPart::Triangles, -1);
                if (!lines) gl::PolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            }
            if (s->linesValid) {
                const GLuint prog = use(wireLineProgram_, *s);
                gl::Uniform1f(gl::GetUniformLocation(prog, "uAlpha"), 0.5775f); // 1 - (1 - 0.35)^2
                gl::BindVertexArray(s->lineVao);
                drawWire(*s, prog, GL_LINES, DrawPart::Lines);
            } else { // edges not built (a mesh not synced for the wireframe): outline the triangles
                const GLuint prog = use(wireProgram_, *s);
                gl::Uniform1f(gl::GetUniformLocation(prog, "uAlpha"), 0.35f);
                gl::PolygonMode(GL_FRONT_AND_BACK, GL_LINE);
                gl::BindVertexArray(s->vao);
                drawWire(*s, prog, GL_TRIANGLES, DrawPart::Triangles);
                gl::PolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            }
            frameCull_ = frameCull;
        }
        gl::DepthMask(GL_TRUE);
        gl::Disable(GL_BLEND);
    }
    gl::BindVertexArray(0);
    if (settings.showSplats) drawSplats(view, proj, fbWidth, fbHeight, settings.splatOpacity, settings.splatViewColor,
                                          settings.splatShPerVertex);
    gl::UseProgram(0);
}

// The clusters of `s` inside the view, less those facing away when that can't open a hole: the mesh is closed
// and wound consistently (closedOriented) with nothing hidden, the eye is outside its bounds, and no cluster
// reaches into the near plane's slab (a cut-open front would show the back faces behind it).
void Renderer::cull(const MeshSlot& s, const CullView& frame, bool proxy) {
    drawClusters_.clear();
    proxyClusters_.clear();
    proxy = proxy && s.proxyCount.size() == s.drawCount.size() && s.proxyBounds.size() == s.drawCount.size();
    CullView v = frame;
    const glm::vec3 e = v.eye;
    // Backface culling on (#68): back faces go on any mesh from any view, the GPU skipping each one and whole
    // clusters facing away going first (in perspective: an orthographic view has no eye to judge them from).
    if (forceBackfaces_) {
        v.backfaces = !v.ortho;
        cullBackfaces_ = true;
        const size_t n = std::min(s.bounds.size(), s.drawCount.size());
        for (uint32_t c = 0; c < n; ++c) {
            if (s.drawCount[c] == 0 || !insideFrustum(v, drawnBounds(s, c, s.bounds[c]))) continue;
            if (proxy && s.proxyCount[c] > 0 && !s.proxyStale[c]) {
                if (!facingAway(v, drawnBounds(s, c, s.proxyBounds[c]))) proxyClusters_.push_back(c);
            } else if (!facingAway(v, drawnBounds(s, c, s.bounds[c]))) {
                drawClusters_.push_back(c);
            }
        }
        return;
    }
    v.backfaces = !keepBackfaces_ && !v.ortho && s.closed && s.volume > 0.0 && !s.anyHidden && s.box.valid() &&
                  (e.x < s.box.min.x || e.y < s.box.min.y || e.z < s.box.min.z || e.x > s.box.max.x || e.y > s.box.max.y ||
                   e.z > s.box.max.z);
    auto reachesNear = [&](const ClusterBounds& b) {
        if (b.radius < 0.0f) return false;
        const float z = glm::dot(b.center - e, v.forward);
        return z - b.radius < v.nearDistance * 1.01f && z + b.radius > 0.0f;
    };
    if (v.backfaces)
        for (uint32_t c = 0; c < uint32_t(s.bounds.size()); ++c)
            if (reachesNear(drawnBounds(s, c, s.bounds[c]))) {
                v.backfaces = false;
                break;
            }
    if (v.backfaces)
        for (const MeshSlot::Patch& p : s.patches)
            if (reachesNear(p.bounds)) {
                v.backfaces = false;
                break;
            }
    cullBackfaces_ = v.backfaces;
    const size_t nc = std::min(s.bounds.size(), s.drawCount.size());
    for (uint32_t c = 0; c < nc; ++c) {
        if (s.drawCount[c] == 0) continue;
        const ClusterBounds b = drawnBounds(s, c, s.bounds[c]);
        if (!insideFrustum(v, b)) continue;
        if (proxy && s.proxyCount[c] > 0 && !s.proxyStale[c]) {
            if (!facingAway(v, drawnBounds(s, c, s.proxyBounds[c]))) proxyClusters_.push_back(c);
        } else if (!facingAway(v, b)) {
            drawClusters_.push_back(c);
        }
    }
}

// Clark 1976: the detail from what the screen can hold. Everything in full detail if it fits the budget; else every
// visible cluster at one level, the finest that fits (the coarsest if none does): one level for all keeps the surface
// closed (render/Clusters.h). Clusters an edit moved draw in full until updated (their seams may gap until then).
void Renderer::cullCoarse(const MeshSlot& s, const CullView& frame, size_t budget, bool proxy) {
    cull(s, frame, false); // (the visible clusters, in full)
    coarseClusters_.clear();
    coarseLevel_.clear();
    size_t full = 0;
    for (uint32_t c : drawClusters_) full += size_t(s.drawCount[c]) / 3;
    if (full <= budget) return;
    // (clusters facing away stay out: the coarse ones go to the GPU's culling as the full ones)
    const CoarseLevels& L = *s.coarse;
    const int pick = coarsePickLevel(L, drawClusters_, s.coarseDirty, budget);
    if (pick < 0) { // (a visible cluster has no level: no coarse one beside it, the motion proxy while the view moves)
        if (proxy) cull(s, frame, true);
        return;
    }
    size_t kept = 0;
    for (uint32_t c : drawClusters_) {
        if (s.coarseDirty[c] || L.clusters[c].levels <= pick) {
            drawClusters_[kept++] = c;
        } else {
            coarseClusters_.push_back(c);
            coarseLevel_.push_back(uint8_t(pick));
        }
    }
    drawClusters_.resize(kept);
}

// Draws `clusters` of `s` (the VAO for `part` bound): their triangles, the wireframe's edges, or their motion
// proxies. One multi-draw, or with per-triangle data on a driver whose gl_VertexID lacks the base vertex, one
// draw per cluster with its first drawn triangle in `primBaseLocation`.
// The floor grid (#115): drawn right after the background, before any Part, with no depth: every Part (and splat)
// paints over it, so it never shows on the model, from above or below. Its cell is a power of ten of the zoom: 0.1
// at the default view of a new model, 1 from ten times further out.
void Renderer::drawFloorGrid(const Camera& camera, const glm::mat4& view, const glm::mat4& proj,
                             const RenderSettings& settings) {
    if (thumbnailPass_) return;
    if (!floorProgram_) {
        std::string error;
        floorProgram_ = link(kFloorVS, kFloorFS, error);
        if (!floorProgram_) {
            SDL_Log("Floor grid: %s", error.c_str());
            return;
        }
    }
    const glm::vec3 eye = glm::vec3(glm::inverse(view)[3]);
    const float zoom = std::log10(std::max(camera.distance, 1e-4f)) - 0.3f, level = std::floor(zoom);
    const float fade = std::max(camera.distance * 6.0f, std::abs(eye.y - settings.floorHeight) * 2.0f);
    // Lines a little lighter than a dark background, darker than a light one.
    const glm::vec3 bg = settings.gradientBackground ? settings.gradientCentre : settings.backgroundColor;
    const float luma = glm::dot(bg, glm::vec3(0.2126f, 0.7152f, 0.0722f));
    const glm::vec3 line = luma > 0.5f ? glm::vec3(0.08f) : glm::vec3(0.86f);
    gl::UseProgram(floorProgram_);
    auto at = [&](const char* n) { return gl::GetUniformLocation(floorProgram_, n); };
    gl::UniformMatrix4fv(at("uView"), 1, GL_FALSE, glm::value_ptr(view));
    gl::UniformMatrix4fv(at("uProj"), 1, GL_FALSE, glm::value_ptr(proj));
    gl::Uniform2f(at("uCentre"), eye.x, eye.z);
    gl::Uniform1f(at("uHalf"), fade);
    gl::Uniform1f(at("uFloor"), settings.floorHeight);
    gl::Uniform3fv(at("uEye"), 1, glm::value_ptr(eye));
    gl::Uniform1f(at("uStep"), std::pow(10.0f, level - 1.0f));
    gl::Uniform1f(at("uBlend"), zoom - level);
    gl::Uniform1f(at("uFade"), fade);
    gl::Uniform3fv(at("uLine"), 1, glm::value_ptr(line));
    gl::BindVertexArray(emptyVao_);
    gl::Disable(GL_DEPTH_TEST);
    gl::Enable(GL_BLEND);
    gl::BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    gl::Disable(GL_CULL_FACE);
    gl::DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    gl::Disable(GL_BLEND);
    gl::Enable(GL_DEPTH_TEST);
    floorGridDrawn_ = true;
}

void Renderer::drawClusters(const MeshSlot& s, const std::vector<uint32_t>& clusters, GLenum mode, DrawPart part, GLint primBaseLocation) {
    drawCounts_.clear();
    drawOffsets_.clear();
    drawBases_.clear();
    const auto layout = s.order.clusters();
    size_t indices = 0;
    for (uint32_t c : clusters) {
        GLsizei count = 0;
        size_t first = 0;
        switch (part) {
        case DrawPart::Triangles:
            count = s.drawCount[c];
            first = size_t(s.order.firstTriangle(c)) * 3;
            break;
        case DrawPart::Lines:
            count = GLsizei(s.lineCount[c]);
            first = s.lineFirst[c];
            break;
        case DrawPart::Proxy:
            count = GLsizei(s.proxyCount[c]);
            first = size_t(s.order.firstTriangle(c) / 4) * 3;
            break;
        }
        drawCounts_.push_back(count);
        drawOffsets_.push_back(reinterpret_cast<const void*>(first * sizeof(uint16_t)));
        drawBases_.push_back(GLint(layout[c].firstVertex));
        indices += size_t(count);
    }
    if (drawCounts_.empty()) return;
    if (part != DrawPart::Lines) lastDrawn_ += indices / 3;
    if (primBaseLocation >= 0 && !vertexIdHasBase_) {
        for (size_t i = 0; i < clusters.size(); ++i) {
            if (drawCounts_[i] == 0) continue;
            gl::Uniform1i(primBaseLocation, GLint(s.primBase[clusters[i]]));
            gl::DrawElementsBaseVertex(mode, drawCounts_[i], GL_UNSIGNED_SHORT, drawOffsets_[i], drawBases_[i]);
        }
        return;
    }
    if (primBaseLocation >= 0) gl::Uniform1i(primBaseLocation, -1);
    gl::MultiDrawElementsBaseVertex(mode, drawCounts_.data(), GL_UNSIGNED_SHORT, drawOffsets_.data(), GLsizei(drawCounts_.size()),
                                    drawBases_.data());
}

// One mesh. Mask and face group colours are for the Part being edited; vertex paint shows on all of them.
// The material tint a mesh gets (RenderSettings::colorTintsMaterial), less 1: Lit Sphere shading, no vertex paint.
static glm::vec3 materialTintShift(const RenderSettings& settings, bool hasColors) {
    if (!settings.colorTintsMaterial || settings.pbr() || hasColors) return glm::vec3(0.0f);
    return settings.materialTint - glm::vec3(1.0f);
}

// The triangles a frame may draw (render/Clusters.h viewTriangleBudget): the view budget, governed (core/HardwareProfile.h:
// the frame governor, SF_HW_SIMULATE=floor), else the tier's; half of it while the view moves (Fast Navigation), so
// orbiting stays smooth. RenderSettings::renderTriangleBudget and SF_TRIANGLE_BUDGET (tests) set it outright.
size_t Renderer::triangleBudget(const RenderSettings& settings) const {
    const TierConfig& tier = currentTierConfig();
    size_t full = viewTriangleBudget(renderTriangleBudget(), tier.activeTriangleBudget, tier.tier == ProfileTier::Software, false);
    if (settings.renderTriangleBudget) full = settings.renderTriangleBudget;
    if (const char* forced = std::getenv("SF_TRIANGLE_BUDGET"); forced && std::atoll(forced) > 0) full = size_t(std::atoll(forced)); // (tests)
    return settings.motionProxy ? full / 2 : full;
}

// The coarse levels (render/Clusters.h): their own vertices and 32-bit indices. Built at once, timed; for a big mesh on
// another thread from copies of its points and triangles (a third of a second on 5M triangles: a frame that long when a
// big mesh, such as a Boolean result, comes in), the mesh drawn in full meanwhile; not while a stroke runs. Not above 16M
// triangles: the copies would be 0.4 GB and more at the peak (a 28M scan: 0.7 GB) for a floor machine, so those build at
// once as they always did. Destroying a slot while its job runs waits for the job (the future's destructor): a new scene
// or a deleted Part during the build; the build was synchronous before, so it is no new wait, a shorter one than before.
void Renderer::buildCoarse(MeshSlot& s, const Mesh& mesh) {
    constexpr size_t kAsideMax = size_t(1) << 24;
    size_t aside = size_t(1) << 21; // (2M: smaller ones build in a few tens of ms)
    if (const char* n = std::getenv("SF_COARSE_ASIDE_TRIANGLES"); n && *n) aside = size_t(std::atoll(n)); // (tests)
    if (s.coarseJob.valid()) return; // (one under way: it lands first)
    if (mesh.triangleCount() >= aside && mesh.triangleCount() < kAsideMax) {
        if (stroking_) return;
        s.coarseTried = true;
        const auto copyStart = std::chrono::steady_clock::now();
        auto copy = std::make_shared<Mesh>();
        copy->positions = mesh.positions;
        copy->triangles = mesh.triangles;
        if (mesh.normals.size() == mesh.positions.size()) copy->normals = mesh.normals;
        const double copyMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - copyStart).count();
        s.coarseJobLayout = s.layoutSerial, s.coarseJobEdits = s.editSerial;
        s.coarseJob = std::async(std::launch::async, [copy, order = s.order, copyMs]() mutable {
            const auto start = std::chrono::steady_clock::now();
            std::unique_ptr<CoarseLevels> levels;
            try {
                levels = std::make_unique<CoarseLevels>(buildCoarseLevels(*copy, order));
                levels->buildMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
                levels->copyMs = copyMs;
            } catch (const std::bad_alloc&) {
                levels.reset(); // (out of memory: drawn in full, as when the levels can't be made)
            }
            copy.reset(); // (the copies go now, not when the slot picks the levels up)
            order = UploadOrder();
            return levels;
        });
        return;
    }
    s.coarseTried = true;
    const auto start = std::chrono::steady_clock::now();
    auto levels = std::make_unique<CoarseLevels>(buildCoarseLevels(mesh, s.order));
    installCoarse(s, std::move(levels), std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
}

void Renderer::installCoarse(MeshSlot& s, std::unique_ptr<CoarseLevels> levels, double buildMs) {
    if (levels->clusters.size() != s.order.clusters().size() || levels->indices.empty()) return;
    if (!s.coarseVao) {
        gl::GenVertexArrays(1, &s.coarseVao);
        gl::GenBuffers(1, &s.coarseVertices);
        gl::GenBuffers(1, &s.coarseIndices);
        gl::GenBuffers(1, &s.coarseColors);
        gl::GenBuffers(1, &s.coarseMask);
    }
    if (!s.coarseGroupBuf) gl::GenBuffers(1, &s.coarseGroupBuf);
    s.coarse = std::move(levels);
    s.coarseGroupsStale = true, s.coarseGroupsOn = false;
    s.coarseDirty.assign(s.coarse->clusters.size(), 0);
    s.coarsePending.clear();
    gl::BindVertexArray(s.coarseVao);
    uploadCoarsePoints(s);
    uploadCoarseAttributes(s);
    gl::EnableVertexAttribArray(0);
    gl::VertexAttribIPointer(0, 2, GL_UNSIGNED_INT, sizeof(PackedVertex), nullptr);
    gl::EnableVertexAttribArray(1);
    gl::VertexAttribIPointer(1, 1, GL_UNSIGNED_INT, sizeof(PackedVertex), reinterpret_cast<const void*>(2 * sizeof(uint32_t)));
    gl::BindBuffer(GL_ELEMENT_ARRAY_BUFFER, s.coarseIndices);
    gl::BufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(s.coarse->indices.size() * sizeof(uint32_t)), s.coarse->indices.data(), GL_STATIC_DRAW);
    const size_t indexCount = s.coarse->indices.size();
    std::vector<uint32_t>().swap(s.coarse->indices); // (on the GPU; an edit moves points, never triangles)
    gl::BindVertexArray(0);
    gl::BindBuffer(GL_ARRAY_BUFFER, 0);
    if (std::getenv("SF_COARSE_LOG")) {
        size_t first = 0, coarsest = 0, withLevels = 0;
        for (const CoarseLevels::Lod& l : s.coarse->clusters)
            if (l.levels > 0) first += l.count[0] / 3, coarsest += l.count[l.levels - 1] / 3, ++withLevels;
        std::fprintf(stderr, "coarse lod: %zu of %zu clusters, built in %.0f ms; %zu cells, %zu indices (%.0f MB); level 0 %zu, coarsest %zu of %zu triangles\n",
                     withLevels, s.coarse->clusters.size(), buildMs, s.coarse->positions.size(), indexCount,
                     double(s.coarse->positions.size() * sizeof(PackedVertex) + indexCount * 4) / 1048576.0, first, coarsest,
                     s.order.triangleCount());
    }
}

// The cells' points, packed on the mesh's position grid (whole: a few MB).
void Renderer::uploadCoarsePoints(MeshSlot& s) {
    const CoarseLevels& L = *s.coarse;
    std::vector<PackedVertex> packed(L.positions.size());
    poolFor(packed.size(), [&](size_t i0, size_t i1) {
        for (size_t i = i0; i < i1; ++i) packVertex(s.grid, L.positions[i], L.normals[i], 0.0f, packed[i]);
    });
    gl::BindBuffer(GL_ARRAY_BUFFER, s.coarseVertices);
    gl::BufferData(GL_ARRAY_BUFFER, GLsizeiptr(packed.size() * sizeof(PackedVertex)), packed.data(), GL_STATIC_DRAW);
}

// The coarse cells' face groups (render/Clusters.h coarseGroups): built whole when stale, else the cells of the edited triangles
// (a Face group brush stroke) sent as runs. Not while the groups can't show (hidden triangles, patches, colour overlays).
void Renderer::syncCoarseGroups(MeshSlot& s, const Mesh& mesh) {
    constexpr size_t kWholeAbove = size_t(1) << 19; // (edited triangles: more than this, the cells are built and go up whole)
    CoarseLevels& L = *s.coarse;
    const size_t nt = mesh.triangleCount();
    const bool wanted = s.hasGroups && !s.overlayColors && !s.anyHidden && s.patches.empty() && mesh.facegroups.size() == nt && nt > 0 &&
                        !mesh.hasQuads() && s.coarseGroupBuf != 0;
    if (!wanted) {
        s.coarseGroupsOn = false;
        s.coarseGroupsStale = true;
        return;
    }
    if (!s.coarseGroupsStale && s.coarseGroupsOn && mesh.groupChanged.empty()) return;
    // A stroke's frames draw in full anyway (the coarse levels are for the view moving): building the cells' groups whole waits
    // for its end (the first press's full upload, a brush too big for the partial update), so no stroke frame pays for it.
    if (stroking_ && (s.coarseGroupsStale || !s.coarseGroupsOn || L.groups.size() != L.positions.size() || mesh.groupChanged.size() > kWholeAbove)) {
        s.coarseGroupsOn = false;
        s.coarseGroupsStale = true;
        return;
    }
    gl::BindVertexArray(s.coarseVao);
    gl::BindBuffer(GL_ARRAY_BUFFER, s.coarseGroupBuf);
    if (s.coarseGroupsStale || !s.coarseGroupsOn || L.groups.size() != L.positions.size() || mesh.groupChanged.size() > kWholeAbove) {
        coarseGroups(L, mesh);
        if (L.groups.empty()) {
            s.coarseGroupsOn = false;
            gl::DisableVertexAttribArray(4);
        } else {
            gl::BufferData(GL_ARRAY_BUFFER, GLsizeiptr(L.groups.size() * sizeof(uint32_t)), L.groups.data(), GL_DYNAMIC_DRAW);
            gl::VertexAttribIPointer(4, 1, GL_UNSIGNED_INT, 0, nullptr);
            gl::EnableVertexAttribArray(4);
            s.coarseGroupsOn = true;
        }
        s.coarseGroupsStale = false;
    } else if (!mesh.groupChanged.empty()) {
        const std::vector<uint32_t> cells = coarseGroupsUpdate(L, mesh, mesh.groupChanged);
        if (cells.size() * 4 > L.groups.size())
            gl::BufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(L.groups.size() * sizeof(uint32_t)), L.groups.data());
        else for (size_t i = 0; i < cells.size();) {
            size_t j = i + 1;
            while (j < cells.size() && cells[j] == cells[j - 1] + 1) ++j;
            gl::BufferSubData(GL_ARRAY_BUFFER, GLintptr(cells[i]) * GLintptr(sizeof(uint32_t)), GLsizeiptr((j - i) * sizeof(uint32_t)), &L.groups[cells[i]]);
            i = j;
        }
    }
    gl::BindVertexArray(0);
    gl::BindBuffer(GL_ARRAY_BUFFER, 0);
}

// The cells' colours and mask as the full mesh's go up (whole: a few MB), or the arrays off where it has none.
void Renderer::uploadCoarseAttributes(MeshSlot& s) {
    const CoarseLevels& L = *s.coarse;
    if (!L.colors.empty()) {
        std::vector<uint32_t> packed(L.colors.size());
        poolFor(packed.size(), [&](size_t i0, size_t i1) {
            for (size_t i = i0; i < i1; ++i) packed[i] = packColor(L.colors[i]);
        });
        gl::BindBuffer(GL_ARRAY_BUFFER, s.coarseColors);
        gl::BufferData(GL_ARRAY_BUFFER, GLsizeiptr(packed.size() * sizeof(uint32_t)), packed.data(), GL_STATIC_DRAW);
        gl::VertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, 4, nullptr);
        gl::EnableVertexAttribArray(2);
    } else {
        gl::DisableVertexAttribArray(2);
    }
    if (!L.mask.empty()) {
        std::vector<uint8_t> packed(L.mask.size());
        for (size_t i = 0; i < packed.size(); ++i) packed[i] = packMask(L.mask[i]);
        gl::BindBuffer(GL_ARRAY_BUFFER, s.coarseMask);
        gl::BufferData(GL_ARRAY_BUFFER, GLsizeiptr(packed.size()), packed.data(), GL_STATIC_DRAW);
        gl::VertexAttribPointer(3, 1, GL_UNSIGNED_BYTE, GL_TRUE, 1, nullptr);
        gl::EnableVertexAttribArray(3);
    } else {
        gl::DisableVertexAttribArray(3);
    }
    gl::BindBuffer(GL_ARRAY_BUFFER, s.coarseVertices); // (the points' attributes are set up against it)
}

void Renderer::noteGpuFrame(double gpuMs, uint64_t drawnTriangles, double cpuBeforeDrawMs, bool waiting, bool full, bool wasTry) {
    if (waiting) {
        const double ms = gpuMs - std::max(cpuBeforeDrawMs, 0.0);
        waitSlow_ = ms > 100.0 ? waitSlow_ + 1 : 0;
        if (drawnTriangles >= 200000 && ms > 0.0) {
            const double now = ms / double(drawnTriangles);
            waitMsPerTriangle_ = waitMsPerTriangle_ > 0.0 ? std::clamp(now, waitMsPerTriangle_ * 0.7, waitMsPerTriangle_ * 4.0) : now; // (sooner up than down)
        }
    }
    StillRate& rate = waiting ? waitRate_ : stillRate_;
    rate.note(gpuMs, cpuBeforeDrawMs, drawnTriangles, full, wasTry, previewLimitMs_);
    if (static const bool log = std::getenv("SF_COARSE_LOG") != nullptr; log)
        std::fprintf(stderr, "coarse lod: a frame took %.2f ms, %.2f of the CPU's before it, %llu triangles%s%s: %.3g ms each, full %.3g\n", gpuMs, cpuBeforeDrawMs,
                     static_cast<unsigned long long>(drawnTriangles), waiting ? ", strokes waiting" : full ? ", full" : "", wasTry ? ", the try" : "", rate.any, rate.full);
}

size_t Renderer::waitingBudget(size_t budget) const {
    constexpr double kFrameMs = 25.0; // with the rest of a frame under 33
    return std::min(budget, waitMsPerTriangle_ > 0.0 ? size_t(kFrameMs / waitMsPerTriangle_) : std::max<size_t>(budget / 16, 500000));
}

size_t Renderer::coarsePendingClusters() const {
    size_t n = 0;
    for (const MeshSlot& s : slots_) n += s.coarsePending.size();
    return n;
}

size_t Renderer::patchErrors(uint32_t id, const Mesh& mesh) {
    size_t errors = 0;
    const uint32_t nt = uint32_t(mesh.triangleCount());
    const bool hidden = mesh.hidden.size() == nt && nt > 0;
    std::vector<uint16_t> got;
    std::vector<uint32_t> want;
    for (MeshSlot& s : slots_) {
        if (s.id != id) continue;
        for (const MeshSlot::Patch& p : s.patches) {
            if (p.stale || !p.uploaded) continue;
            // The mesh vertices of the patch's triangles now, as preparePatches lists them.
            want.clear();
            auto add = [&](uint32_t t) {
                if (t >= nt || (hidden && mesh.hidden[t])) return;
                for (int c = 0; c < 3; ++c) want.push_back(mesh.triangles[t][c]);
            };
            if (p.key < kTailPatch) {
                for (uint32_t i = 0; i < s.order.clusterTriangles(p.key); ++i) add(s.order.triangle(p.key, i));
            } else {
                const uint32_t first = s.layoutTriangles + (p.key - kTailPatch) * kPatchTriangles;
                for (uint32_t t = first; t < first + kPatchTriangles && t < nt; ++t) add(t);
            }
            got.assign(p.indices, 0);
            if (!got.empty()) {
                gl::BindVertexArray(s.patchVao);
                gl::GetBufferSubData(GL_ELEMENT_ARRAY_BUFFER, GLintptr(size_t(p.part) * kPatchTriangles * 3 * sizeof(uint16_t)),
                                     GLsizeiptr(got.size() * sizeof(uint16_t)), got.data());
                gl::BindVertexArray(0);
            }
            if (got.size() != want.size()) {
                errors += std::max(got.size(), want.size()) / 3;
                continue;
            }
            for (size_t i = 0; i < got.size(); i += 3) {
                bool same = true;
                for (size_t c = i; c < i + 3; ++c) same = same && got[c] < p.verts.size() && p.verts[got[c]] == want[c];
                errors += same ? 0 : 1;
            }
        }
    }
    return errors;
}

void Renderer::markCoarseDirty(MeshSlot& s, uint32_t c) {
    if (!s.coarse || c >= s.coarseDirty.size()) return;
    s.coarseEdited = true;
    if (!s.coarseDirty[c]) s.coarseDirty[c] = 1, s.coarsePending.push_back(c);
}

// After a stroke: the points of the cells the edited clusters' vertices are in, and up the levels
// (updateCoarseLevels), sent up whole (a few MB).
void Renderer::updateCoarse(MeshSlot& s, const Mesh& mesh) {
    SF_SPAN("coarse levels");
    ++coarseMadeOnMain_;
    const auto start = std::chrono::steady_clock::now();
    framespans::Span worked("coarse: worked out");
    const std::vector<uint32_t> changed = updateCoarseLevels(*s.coarse, mesh, s.order, s.coarsePending);
    worked.end();
    SF_SPAN("coarse: sent");
    gl::BindVertexArray(s.coarseVao);
    if (!changed.empty()) uploadCoarsePoints(s), uploadCoarseAttributes(s);
    gl::BindVertexArray(0);
    gl::BindBuffer(GL_ARRAY_BUFFER, 0);
    for (uint32_t c : s.coarsePending) s.coarseDirty[c] = 0;
    if (std::getenv("SF_COARSE_LOG"))
        std::fprintf(stderr, "coarse lod: %zu clusters, %zu points updated in %.1f ms\n", s.coarsePending.size(), changed.size(),
                     std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    s.coarsePending.clear();
}

void Renderer::drawMicro(const MeshSlot& s, bool active, bool flat, int litsphere, const RenderSettings& settings) {
    const int features = kMicro | (flat ? kFlat : 0) | (settings.pbr() && envTexture_ ? kPbr : 0) |
                         (s.micro && s.micro->focus() ? kFocus : 0) | (s.micro && s.micro->tilePagesOn() ? kTiles : 0) | (s.micro && s.micro->wide() ? kWide : 0) |
                         (glassPass_ == 1 ? kGlass : 0) | (factsPass_ ? kFacts : 0);
    const MeshProgram* p = meshProgram(features);
    if (!p) return;
    // Clusters whose shading waits draw with a program of their own, made ready at rest by a draw that shows nothing (RendererAhead.cpp): the first big
    // undo must not wait for it.
    const int liveFeatures = features | liveBits();
    const bool lives = s.micro->liveClusters() > 0;
    MeshProgram& own = programs_[meshProgramKey(liveFeatures)];
    std::vector<AheadStep> needs;
    if (!factsPass_ && !thumbnailPass_ && !settings.fullDetail) needs = strokeNeeds(s, features, drawnSamples());
    if (lives && !needs.empty()) aheadUsed(liveFeatures);
    if (!needs.empty() && !aheadWaits_) handMesh(liveFeatures);
    const bool wanted = !lives && !needs.empty(), opens = aheadOpens(s, settings), warms = wanted && (opens || (aheadMay(settings) && meshHanded(liveFeatures)));
    if (!factsPass_ && !thumbnailPass_) ++s.strokeFrames;
    const auto warmStart = std::chrono::steady_clock::now();
    const MeshProgram* live = lives || warms ? meshProgram(liveFeatures) : nullptr;
    if (live == p) live = nullptr; // (the driver won't have it: the stored shading, late)
    const int material = litsphereOf(litsphere, settings); // this Part's Lit Sphere (its own or the view's)
    gl::ActiveTexture(kTexture2);
    gl::BindTexture(GL_TEXTURE_2D, litsphereTexture(material));
    gl::ActiveTexture(GL_TEXTURE0);
    const auto uniforms = [&](const MeshProgram* p, const glm::mat4& proj) {
        gl::UseProgram(p->id);
        setPbrUniforms(*p, settings, false, s);
        if (glassPass_ == 1) setGlassUniforms(*p, s); // (a glass Part with levels: core/PartGlass.h, drawGlassParts)
        gl::UniformMatrix4fv(p->view, 1, GL_FALSE, glm::value_ptr(frameView_));
        gl::UniformMatrix3fv(p->normalFix, 1, GL_FALSE, glm::value_ptr(frameNormalFix_));
        gl::UniformMatrix4fv(p->proj, 1, GL_FALSE, glm::value_ptr(proj));
        gl::Uniform4fv(p->viewport, 1, glm::value_ptr(frameViewport_));
        const bool orthographic = frameProj_[3][3] == 1.0f;
        gl::Uniform2f(p->projScale, orthographic ? 1e20f : frameProj_[0][0], orthographic ? 1e20f : frameProj_[1][1]);
        gl::Uniform3fv(p->baseColor, 1, glm::value_ptr(settings.baseColor));
        gl::Uniform3fv(p->tintShift, 1, glm::value_ptr(materialTintShift(settings, s.hasColors)));
        gl::Uniform1i(p->litsphere, litsphereTexture(material) ? 1 : 0);
        gl::Uniform1i(p->unlit, settings.unlit ? 1 : 0);
        const LitSphereCavity cavity = litsphereCavity(material);
        gl::Uniform2f(p->litsphereCavity, cavity.crease, cavity.ridge);
        gl::Uniform1i(p->paint, 0);
        gl::Uniform1i(p->showMask, active && settings.showMask ? 1 : 0);
        gl::Uniform1f(p->maskDarkness, std::clamp(settings.maskDarkness, 0.0f, 1.0f));
        gl::Uniform4fv(p->maskColor, 1, glm::value_ptr(glm::vec4(settings.maskColor, settings.maskColorCustom ? 1.0f : 0.0f)));
        gl::Uniform1i(p->groups, active && settings.showFaceGroups ? 1 : 0);
        gl::Uniform1i(p->dim, !active && settings.dimInactive ? 1 : 0);
        gl::Uniform1i(p->microWire, active && settings.wireframe ? 1 : 0); // (#128: the wireframe pass skips micro levels)
        setLightUniforms(*p, settings);
        gl::Uniform1i(p->twoSided, 1);
    };
    glm::mat4 nowhere(0.0f); // every point behind the far plane
    nowhere[3] = glm::vec4(0.0f, 0.0f, 2.0f, 1.0f);
    if (live) uniforms(live, lives ? frameProj_ : nowhere);
    uniforms(p, frameProj_);
    // Moving (Fast Navigation): a coarser target and half the budget, so orbiting stays smooth.
    const bool moving = settings.motionProxy;
    const size_t budget = triangleBudget(settings);
    const float target = settings.microTargetPx * (moving ? 2.0f : 1.0f);
    // (the budget is shared by the micro Parts on screen: each gets it whole; one is the usual case)
    s.micro->flatShading = flat; // (flat shading draws the stored grid, nothing above it: MicroRenderer::maxDrawLevel)
    // The glass pass draws the back faces' depth, the back faces, then the front faces: its cull (the micro draw turns
    // culling on only for a closed level, and off after; it leaves the face it culls to the caller).
    if (xrayCull_) {
        gl::Enable(GL_CULL_FACE);
        gl::CullFace(xrayCull_);
    }
    const_cast<MeshSlot&>(s).microDrawn = s.micro->draw(p->id, live ? live->id : 0, frameCull_, frameProj_, frameViewport_, budget, target);
    if (live && s.microDrawn) own.warm = true;
    if (warms && live && s.microDrawn) aheadTook(needs.front(), std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - warmStart).count());
    else if (wanted && !own.failed && s.microDrawn) aheadWanted_ = true;
    if (xrayCull_) gl::CullFace(GL_BACK);
    lastDrawn_ += s.microDrawn;
}

glm::mat3 lightRotation(float yawDegrees, float pitchDegrees) {
    const float y = glm::radians(yawDegrees), p = glm::radians(pitchDegrees);
    // Yaw about the view's up axis (+: the light moves right), then pitch about its side axis (+: up).
    const glm::mat3 yaw(glm::vec3(std::cos(y), 0.0f, -std::sin(y)), glm::vec3(0.0f, 1.0f, 0.0f),
                        glm::vec3(std::sin(y), 0.0f, std::cos(y)));
    const glm::mat3 pitch(glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f, std::cos(p), -std::sin(p)),
                          glm::vec3(0.0f, std::sin(p), std::cos(p)));
    return yaw * pitch;
}

void Renderer::setLightUniforms(const MeshProgram& p, const RenderSettings& settings) const {
    const glm::mat3 r = lightRotation(settings.lightYaw, settings.lightPitch);
    gl::UniformMatrix3fv(p.lightRot, 1, GL_FALSE, glm::value_ptr(r));
    gl::Uniform2f(p.lightLevels, std::max(settings.lightIntensity, 0.0f), std::max(settings.lightAmbient, 0.0f));
    gl::Uniform1f(p.alpha, drawAlpha_);
    const bool occ = frameOcclusionWanted_ && frameOcclusion_.shadows;
    gl::Uniform1i(p.occAlpha, occ ? 1 : 0);
    if (occ) gl::Uniform3fv(p.occLight, 1, glm::value_ptr(glm::normalize(frameOcclusion_.light)));
    // The added lights: direction towards each (view space) and colour times intensity; none = the shader's old path.
    const int count = std::min(int(settings.lights.size()), kMaxViewLights);
    gl::Uniform1i(p.lightCount, count);
    if (count > 0) {
        glm::vec3 dirs[kMaxViewLights], cols[kMaxViewLights];
        const float balance = viewLightsBalance(settings.lights);
        for (int i = 0; i < count; ++i) {
            const ViewLight& l = settings.lights[size_t(i)];
            dirs[i] = viewLightDirection(l.yaw, l.pitch);
            cols[i] = glm::max(l.color, glm::vec3(0.0f)) * (std::max(l.intensity, 0.0f) * balance);
        }
        gl::Uniform3fv(p.lightDirs, count, glm::value_ptr(dirs[0]));
        gl::Uniform3fv(p.lightCols, count, glm::value_ptr(cols[0]));
    }
}

glm::vec3 viewLightDirection(float yawDegrees, float pitchDegrees) {
    return lightRotation(yawDegrees, pitchDegrees) * glm::vec3(0.0f, 0.0f, 1.0f);
}

float viewLightsBalance(const std::vector<ViewLight>& lights) {
    const glm::vec3 lum(0.2126f, 0.7152f, 0.0722f);
    float total = 0.0f, strongest = 0.0f;
    int n = 0;
    for (const ViewLight& l : lights) {
        if (++n > kMaxViewLights) break;
        const float k = std::max(l.intensity, 0.0f) * glm::dot(glm::clamp(l.color, 0.0f, 1.0f), lum);
        total += k;
        strongest = std::max(strongest, k);
    }
    const float cap = std::max(strongest, 1.0f);
    return total > cap ? cap / total : 1.0f;
}

float shadowDarknessFor(float base, float strength) {
    return std::clamp(std::clamp(base, 0.0f, 1.0f) * std::clamp(strength, 0.0f, 2.0f), 0.0f, 1.0f);
}

ViewLight viewLightPreset(ViewLight::Role role) {
    ViewLight l;
    l.role = role;
    switch (role) {
    case ViewLight::Role::Key: // warm, from the upper left in front; it casts the shadows
        l.yaw = -35.0f, l.pitch = 30.0f, l.color = glm::vec3(1.0f, 0.95f, 0.88f), l.intensity = 1.0f, l.shadows = true;
        break;
    case ViewLight::Role::Fill: // cool and soft, from the right, a little low
        l.yaw = 55.0f, l.pitch = -5.0f, l.color = glm::vec3(0.78f, 0.86f, 1.0f), l.intensity = 0.4f;
        break;
    case ViewLight::Role::Rim: // from behind and above: it catches the silhouette
        l.yaw = 145.0f, l.pitch = 35.0f, l.color = glm::vec3(1.0f), l.intensity = 0.9f;
        break;
    }
    return l;
}

const char* viewLightRoleName(ViewLight::Role role) {
    switch (role) {
    case ViewLight::Role::Fill: return "Fill";
    case ViewLight::Role::Rim: return "Rim";
    default: return "Key";
    }
}

bool parseViewLightRole(const std::string& text, ViewLight::Role& out) {
    std::string s;
    for (char c : text) s += char(std::tolower(static_cast<unsigned char>(c)));
    if (s == "key") out = ViewLight::Role::Key;
    else if (s == "fill") out = ViewLight::Role::Fill;
    else if (s == "rim") out = ViewLight::Role::Rim;
    else return false;
    return true;
}

void Renderer::drawSlot(const MeshSlot& s, bool active, bool flat, int litsphere, const RenderSettings& settings) {
    // (three frames over 100 ms even from the coarse levels: the surface as the mesh has it, whole, until the view rests or the strokes change)
    waitHidden_ = settings.motionProxy && waitSlow_ >= 3;
    const bool waits = waitsFor(s.id);
    if (s.micro) {
        drawMicro(s, active, flat, litsphere, settings);
        return;
    }
    const int material = litsphereOf(litsphere, settings); // this Part's Lit Sphere (its own or the view's)
    gl::ActiveTexture(kTexture2);
    gl::BindTexture(GL_TEXTURE_2D, litsphereTexture(material));
    gl::ActiveTexture(GL_TEXTURE0);
    // The UV Editor's checker on the model.
    const bool checker = active && s.hasUvs && !s.texturedFailed && s.overlay && s.overlay->checker;
    // A painted texture shows through the textured program (vertex paint still multiplies it).
    // (the ES 3.0 tier has neither the geometry shader nor gl_PrimitiveID: no texture preview, no face group colours; the
    // View panel says so, Renderer::perTriangleViews)
    const bool triangleViews = perTriangleViews();
    const bool textured = triangleViews && s.hasUvs && !s.texturedFailed && ((s.paintTexture && settings.showVertexPaint && settings.showTexture) || checker);
    const bool pbr = settings.pbr() && envTexture_;
    // A baked normal map preview bends the shading normal (core/Bake.h), and in the PBR view the texture's
    // Normal / Height channels do (syncTexture's material normal, with tangents from syncNormalMap).
    const GLuint normalTex = s.normalTexture ? s.normalTexture : (pbr && textured ? s.matNormalTexture : 0);
    const bool normalMapped = triangleViews && s.hasUvs && normalTex && s.hasTangents;
    const int groups = !triangleViews                             ? 0
                       : active && s.overlayColors                 ? 3
                       : active && settings.showFaceGroups && !s.overlayColors ? (s.hasGroups ? 1 : 2)
                                                                               : 0;
    // (Not through the textured program's geometry shader: those meshes are sculpted without the preview.)
    // A Move drag is the mesh the pen left until the mesh has it: drawn whatever the Part shows, while
    // the view turns, and in every copy of the Part (they share its mesh).
    const bool liveMove = s.id == ghostId_ && !ghost_.empty() && ghost_.kind == GhostKind::Move;
    const bool grabbed = liveMove && ghost_.weights && s.id == grabId_ && grab_.fits(s.order);
    const bool ghost = liveMove || (active && s.id == ghostId_ && !ghost_.empty() && !settings.motionProxy && !textured && !normalMapped);
    const int features = (s.hasColors || s.hasMask ? kPaint : 0) | (groups == 1 || groups == 3 ? kPrim : 0) |
                         (textured ? kTextured : 0) | (normalMapped ? kNormalMap : 0) | (flat ? kFlat : 0) | (pbr ? kPbr : 0) |
                         (glassPass_ == 1 ? kGlass : 0) | (waitsFor(s.id) ? kGhost : 0) | (factsPass_ ? kFacts : 0); // (strokes on their way to it move its points)
    const MeshProgram* p = meshProgram(features);
    if (!p) return;
    const auto bind = [&](const MeshProgram* p) {
    gl::UseProgram(p->id);
    gl::UniformMatrix4fv(p->view, 1, GL_FALSE, glm::value_ptr(frameView_));
    gl::UniformMatrix3fv(p->normalFix, 1, GL_FALSE, glm::value_ptr(frameNormalFix_));
    gl::UniformMatrix4fv(p->proj, 1, GL_FALSE, glm::value_ptr(frameProj_));
    gl::Uniform3fv(p->gridOrigin, 1, glm::value_ptr(s.grid.origin));
    gl::Uniform1f(p->gridStep, s.grid.step);
    gl::Uniform4fv(p->viewport, 1, glm::value_ptr(frameViewport_));
    // The shader turns a pixel into its view ray as (-ndc / scale, 1): right for perspective. An orthographic
    // view (Numpad 5) looks straight along the axis at every pixel, which an unbounded scale gives (its own
    // scale tilted the ray at the edges until the lit sphere and the lights came from the other side, #24).
    const bool orthographic = frameProj_[3][3] == 1.0f;
    gl::Uniform2f(p->projScale, orthographic ? 1e20f : frameProj_[0][0], orthographic ? 1e20f : frameProj_[1][1]);
    gl::Uniform3fv(p->baseColor, 1, glm::value_ptr(settings.baseColor));
    gl::Uniform3fv(p->tintShift, 1, glm::value_ptr(materialTintShift(settings, s.hasColors)));
    gl::Uniform1i(p->litsphere, litsphereTexture(material) ? 1 : 0);
    gl::Uniform1i(p->unlit, settings.unlit ? 1 : 0);
    const LitSphereCavity cavity = litsphereCavity(material);
    gl::Uniform2f(p->litsphereCavity, cavity.crease, cavity.ridge);
    if (textured || normalMapped) {
        gl::ActiveTexture(GL_TEXTURE3);
        gl::BindTexture(GL_TEXTURE_BUFFER, s.uvWidth > 0 || !s.uvTexture ? dummyUvBufferTexture_ : s.uvTexture);
        gl::ActiveTexture(GL_TEXTURE0 + 12);
        gl::BindTexture(GL_TEXTURE_2D, s.uvWidth > 0 ? s.uvTexture2D : dummyUv2D_);
        gl::Uniform1i(p->uvWidth, s.uvWidth);
        gl::ActiveTexture(GL_TEXTURE4);
        gl::BindTexture(GL_TEXTURE_2D, textured ? s.paintTexture : 0);
    }
    if (normalMapped) {
        gl::ActiveTexture(kTexture5);
        gl::BindTexture(GL_TEXTURE_2D, normalTex);
        gl::ActiveTexture(kTexture6);
        gl::BindTexture(GL_TEXTURE_BUFFER, s.tangentTexture);
        gl::Uniform1i(p->hasPaint, textured ? 1 : 0);
        gl::Uniform1i(p->normalFlipY, s.normalTexture && s.normalFlipGreen ? 1 : 0);
    }
    if (pbr) setPbrUniforms(*p, settings, textured, s);
    gl::ActiveTexture(kTexture7);
    gl::BindTexture(GL_TEXTURE_BUFFER, s.primTexture);
    gl::ActiveTexture(GL_TEXTURE1);
    gl::BindTexture(GL_TEXTURE_BUFFER, s.hasGroups ? s.groupTexture : dummyUintBufferTexture_);
    gl::ActiveTexture(GL_TEXTURE0);
    gl::Uniform1i(p->paint, settings.showVertexPaint && s.hasColors && !(textured && s.textureIgnoresColors) ? 1 : 0);
    gl::Uniform1i(p->showMask, active && settings.showMask && s.hasMask ? 1 : 0);
    gl::Uniform1f(p->maskDarkness, std::clamp(settings.maskDarkness, 0.0f, 1.0f));
    gl::Uniform4fv(p->maskColor, 1, glm::value_ptr(glm::vec4(settings.maskColor, settings.maskColorCustom ? 1.0f : 0.0f)));
    gl::Uniform1i(p->groups, groups);
    if (p->coarseGroups >= 0) gl::Uniform1i(p->coarseGroups, 0); // (the coarse draw sets it)
    gl::Uniform1i(p->dim, !active && settings.dimInactive ? 1 : 0);
    setLightUniforms(*p, settings);
    if (features & kGlass) setGlassUniforms(*p, s);
    if (p->waiting >= 0) {
        gl::Uniform1i(p->ghostGroups, 0);
        gl::Uniform1i(p->ghostWeights, 0);
        bindWaiting(s.id, p->waiting);
    }
    gl::Uniform1i(p->twoSided, 1);
    gl::Uniform1i(p->checker, checker ? 1 : 0);
    gl::Uniform1f(p->checkerScale, checker ? s.overlay->checkerScale : 8.0f);
    if (gl::testTexelLimitSet()) { // (a UI test: a driver that checks every sampler, Mali, rejects the draw when one buffer unit is empty)
        for (const GLenum unit : {kTexture7, GL_TEXTURE1, textured || normalMapped ? GL_TEXTURE3 : kTexture7, normalMapped ? kTexture6 : kTexture7}) {
            GLint bound = 0;
            gl::ActiveTexture(unit);
            gl::GetIntegerv(0x8C2C /* GL_TEXTURE_BINDING_BUFFER */, &bound);
            if (!bound) ++emptyBufferSamplers_;
        }
        gl::ActiveTexture(GL_TEXTURE0);
    }
    };
    bind(p);
    gl::BindVertexArray(s.vao);
    // Constant values for the attribute arrays that are disabled.
    if (!s.hasColors) gl::VertexAttrib4f(2, 1.0f, 1.0f, 1.0f, 1.0f);
    if (!s.hasMask) gl::VertexAttrib1f(3, 0.0f);
    // While the view moves, the motion proxy where it is built: not with per-triangle data, which follows the
    // full triangles, nor under the wireframe, whose edges would sink into it.
    const bool perTriangle = features & (kPrim | kTextured | kNormalMap); // (not kFlat: no per-triangle data)
    // Face group colours ride the coarse levels' cells (their own group per cell, attribute 4): the other per-triangle data don't.
    const bool coarseGroups = (features & kPrim) && !(features & (kTextured | kNormalMap)) && groups == 1 && s.coarseGroupsOn && s.coarse &&
                              !s.coarse->groups.empty() && p->coarseGroups >= 0;
    const bool coarseAllowed = (!perTriangle || coarseGroups) && !(active && settings.wireframe);
    if (waits && !factsPass_) waitDrawn_ = true;
    if (features & (kGhost | kFacts)) aheadUsed(features);
    const size_t budget = !coarseLod_ ? 0 : waits && settings.motionProxy ? waitingBudget(triangleBudget(settings)) : triangleBudget(settings);
    // (While a stroke's edits wait for their levels, all of it in full: edited clusters in full beside coarse ones
    // would leave seams, and squeeze the rest to the coarsest level.)
    // A Live Move drag (GhostKind::Move) draws in full: it edits nothing until the pen lifts, and only full clusters go
    // through the GHOST program (coarse, a dense mesh showed no drag at all; a mix of the two leaves seams).
    bool coarse = coarseLod_ && coarseAllowed && s.coarse && s.coarse->clusters.size() == s.drawCount.size() &&
                  s.coarsePending.empty() && !settings.fullDetail && !liveMove && (settings.motionProxy || s.drawnTriangles > budget);
    // At rest the real detail, if one full frame fits the still-frame budget (a single slow frame is fine).
    if (static const bool log = std::getenv("SF_COARSE_LOG") != nullptr; log && coarse)
        std::fprintf(stderr, "coarse lod: still %.2f s, moving %d, stroking %d, pending %zu, per triangle %.3g ms\n", settings.stillSeconds,
                     int(settings.motionProxy), int(settings.stroking), s.coarsePending.size(), stillRate_.rate());
    if (coarse && s.coarsePending.empty()) { // (a stroke with the view still decides as at rest: coarseDraw, gh#184)
        CoarseFrame f;
        f.moving = settings.motionProxy;
        f.stroking = settings.stroking;
        f.stillSeconds = settings.stillSeconds;
        if (const char* e = std::getenv("SF_STILL_FRAME_MS"); e && std::atof(e) > 0.0) f.stillFrameMs = std::atof(e); // (tests)
        // (no frame measured yet: the calibrated rate, else the budget as half a 60 Hz frame's worth of triangles)
        const double measured = (waits && waitRate_.any > 0.0 ? waitRate_ : stillRate_).rate();
        const double perTriangle = measured > 0.0 ? measured
                                   : triangleRateM_ > 0.0 ? 1e-3 / triangleRateM_
                                                          : (1000.0 / 60.0 * 0.5) / double(std::max<size_t>(budget, 1));
        size_t inView = s.drawnTriangles;
        if (!f.moving) { // (what a full frame of this view draws: the culling leaves out the rest)
            cull(s, frameCull_, false);
            inView = 0;
            for (uint32_t c : drawClusters_) inView += size_t(s.drawCount[c]) / 3;
        }
        f.fullFrameMs = double(inView) * perTriangle;
        switch (coarseDraw(f)) {
        case CoarseDraw::Full: coarse = false; break;
        case CoarseDraw::Preview:
            if (fullTry_ && viewPass_) {
                coarse = false;
                SDL_Log("Full detail tried at rest: %zu triangles, estimated %.0f ms", inView, f.fullFrameMs);
                break;
            }
            previewOnly_ = true;
            if (viewPass_) {
                previewMs_ += f.fullFrameMs;
                previewTriangles_ += inView;
                previewWaits_ = previewWaits_ || waits;
                previewLimitMs_ = f.stillFrameMs;
            }
            break;
        case CoarseDraw::UntilStill: stillWanted_ = true; break;
        case CoarseDraw::Coarse: break;
        }
    }
    if (static const bool log = std::getenv("SF_COARSE_LOG") != nullptr; log && s.coarse && !coarse)
        std::fprintf(stderr, "coarse lod: not drawn (per-triangle %d, wireframe %d, drawn %zu, budget %zu)\n", int(perTriangle),
                     int(active && settings.wireframe), s.drawnTriangles, budget);
    if (coarse) {
        cullCoarse(s, frameCull_, budget, settings.motionProxy && !perTriangle);
    } else {
        coarseClusters_.clear();
        cull(s, frameCull_, settings.motionProxy && coarseAllowed && !perTriangle && !liveMove);
    }
    lastCoarseClusters_ += coarseClusters_.size();
    if (viewPass_ && !coarseClusters_.empty()) viewCoarse_ = true;
    // The back faces left in clusters along the silhouette: the GPU skips them too when they can't show.
    if (cullBackfaces_ || xrayCull_) gl::Enable(GL_CULL_FACE);
    if (xrayCull_) gl::CullFace(xrayCull_);
    // What a stroke will draw with, made now while nobody waits for it (RendererAhead.cpp: the list, and why).
    if (active && !factsPass_ && !waits && drawAlpha_ >= 1.0f && !xrayCull_ && !(features & kGlass)) {
        aheadOfStroke(s, features, settings, bind);
        bind(p);
        gl::BindVertexArray(s.vao);
    }
    // The predictive preview (render/Ghost.h): the clusters a ghost dab reaches draw with the GHOST program, the
    // rest as usual (most of the mesh, which then doesn't pay for the preview).
    // A draft stroke (Sculptor::draftStrokes) left the normals of the clusters it moved as they were: those draw
    // with normals from the moved triangles themselves (the FLAT program's per-pixel face normals) until it ends.
    const bool draft = active && s.id == draftId_ && !perTriangle && s.looseMark.size() == s.bounds.size();
    for (auto& list : extraClusters_) list.clear();
    if (ghost || draft) {
        size_t kept = 0;
        for (uint32_t c : drawClusters_) {
            const ClusterBounds& b = s.bounds[c];
            bool reached = false;
            if (grabbed) reached = grab_.reaches(c);
            else if (ghost) {
                reached = b.radius < 0.0f;
                for (size_t i = 0; i < ghost_.dabs.size() && !reached; ++i)
                    reached = glm::distance(b.center, ghost_.dabs[i].center) < b.radius + ghost_.dabs[i].radius * 1.05f;
            }
            const bool rough = draft && s.looseMark[c];
            if (reached || rough) extraClusters_[(reached ? 1 : 0) | (rough ? 2 : 0)].push_back(c);
            else drawClusters_[kept++] = c;
        }
        drawClusters_.resize(kept);
    }
    // A textured draw the driver rejects (Mali-G72, 11-22: the model vanished after New Texture and the log said nothing) names
    // its error once and the Part draws without the texture from the next frame, with a status, instead of not at all.
    if (textured && !s.texturedChecked) noteGlError("the frame's earlier draws, before the first textured draw");
    drawClusters(s, drawClusters_, GL_TRIANGLES, DrawPart::Triangles, perTriangle ? p->primBase : -1);
    if (textured && !s.texturedChecked) {
        s.texturedChecked = true;
        GLenum e = noteGlError("the first textured draw");
        if (!e && gl::testRejectTextured()) e = 0x0502; // GL_INVALID_OPERATION
        if (e) {
            s.texturedFailed = true;
            SDL_Log("Texture not shown: the GPU rejected the textured draw (GL error 0x%04x, %zu triangles, UVs in %s)", unsigned(e),
                    s.drawnTriangles, s.uvWidth > 0 ? "a 2D texture" : "a texture buffer");
        }
    }
    for (int k = 1; k < 4; ++k) {
        if (extraClusters_[k].empty()) continue;
        if (const MeshProgram* pg = meshProgram(features | ((k & 1) ? kGhost : 0) | ((k & 2) ? kFlat : 0))) {
            aheadUsed(features | ((k & 1) ? kGhost : 0) | ((k & 2) ? kFlat : 0));
            bind(pg);
            if (k & 1) setGhostUniforms(*pg);
            if ((k & 1) && grabbed) grab_.bind();
            drawClusters(s, extraClusters_[k], GL_TRIANGLES, DrawPart::Triangles, perTriangle ? pg->primBase : -1);
            if ((k & 1) && grabbed) grab_.unbind();
            bind(p);
        }
    }
    if (!s.patches.empty() && s.patchVao) { // dynamic topology: what changed since the layout (in full while moving)
        gl::BindVertexArray(s.patchVao);
        if (!s.patchColorsOn) gl::VertexAttrib4f(2, 1.0f, 1.0f, 1.0f, 1.0f);
        if (!s.patchMaskOn) gl::VertexAttrib1f(3, 0.0f);
        if (perTriangle) {
            gl::ActiveTexture(GL_TEXTURE1);
            gl::BindTexture(GL_TEXTURE_BUFFER, s.hasGroups ? s.patchGroupTexture : dummyUintBufferTexture_);
            gl::ActiveTexture(GL_TEXTURE3); // (the patches' triangles have their UVs in their own buffer; a dummy where there are none)
            gl::BindTexture(GL_TEXTURE_BUFFER, s.hasUvs && s.patchUvAlloc ? s.patchUvTexture : dummyUvBufferTexture_);
            gl::ActiveTexture(GL_TEXTURE0);
        }
        drawPatches(s, GL_TRIANGLES, DrawPart::Triangles, perTriangle ? p->primBase : -1);
        if (perTriangle) {
            gl::ActiveTexture(GL_TEXTURE3);
            gl::BindTexture(GL_TEXTURE_BUFFER, s.uvTexture);
            gl::ActiveTexture(GL_TEXTURE0);
        }
        gl::BindVertexArray(s.vao);
    }
    if (coarse && !coarseClusters_.empty()) { // the spike's coarse levels: one multi-draw, 32-bit indices
        gl::BindVertexArray(s.coarseVao);
        if (s.coarse->colors.empty()) gl::VertexAttrib4f(2, 1.0f, 1.0f, 1.0f, 1.0f);
        if (s.coarse->mask.empty()) gl::VertexAttrib1f(3, 0.0f);
        gl::Uniform1i(p->twoSided, 0);
        if (coarseGroups) gl::Uniform1i(p->coarseGroups, 1);
        drawCounts_.clear();
        drawOffsets_.clear();
        size_t indices = 0;
        for (size_t i = 0; i < coarseClusters_.size(); ++i) {
            const CoarseLevels::Lod& l = s.coarse->clusters[coarseClusters_[i]];
            drawCounts_.push_back(GLsizei(l.count[coarseLevel_[i]]));
            drawOffsets_.push_back(reinterpret_cast<const void*>(size_t(l.first[coarseLevel_[i]]) * sizeof(uint32_t)));
            indices += l.count[coarseLevel_[i]];
        }
        lastDrawn_ += indices / 3;
        drawBases_.assign(drawCounts_.size(), 0);
        gl::MultiDrawElementsBaseVertex(GL_TRIANGLES, drawCounts_.data(), GL_UNSIGNED_INT, drawOffsets_.data(), GLsizei(drawCounts_.size()),
                                        drawBases_.data());
        if (coarseGroups) gl::Uniform1i(p->coarseGroups, 0);
        gl::BindVertexArray(s.vao);
    }
    if (!proxyClusters_.empty()) {
        gl::BindVertexArray(s.proxyVao);
        if (!s.hasColors) gl::VertexAttrib4f(2, 1.0f, 1.0f, 1.0f, 1.0f);
        if (!s.hasMask) gl::VertexAttrib1f(3, 0.0f);
        gl::Uniform1i(p->twoSided, 0);
        drawClusters(s, proxyClusters_, GL_TRIANGLES, DrawPart::Proxy, -1);
    }
    gl::Disable(GL_CULL_FACE);
    if (xrayCull_) gl::CullFace(GL_BACK);
}

// ---------------------------------------------------------------------------
// Strokes on heavy meshes: the ghost and the two-part upload (app/AsyncStroke.cpp)
// ---------------------------------------------------------------------------

void Renderer::setGhost(uint32_t id, const GhostStroke& ghost) {
    if (ghost.empty() && grab_.steps()) { // (a drag of steps has ended, on the mesh or taken back)
        grab_.dropSteps();
        grabId_ = 0;
    }
    ghostId_ = id;
    ghost_.kind = ghost.kind;
    ghost_.invert = ghost.invert;
    ghost_.focal = ghost.focal;
    ghost_.edge = ghost.edge;
    ghost_.weights = ghost.weights;
    ghost_.dabs.assign(ghost.dabs.begin(), ghost.dabs.begin() + std::ptrdiff_t(std::min(ghost.dabs.size(), GhostStroke::kMaxDabs)));
}

bool Renderer::setGrab(uint32_t id, const GrabField& field) { return setGrabMore(id, field, true, 1e9) == GrabWeights::Sent::Done; }

GrabWeights::Sent Renderer::setGrabMore(uint32_t id, const GrabField& field, bool first, double ms, bool steps) {
    using Sent = GrabWeights::Sent;
    if (first) grab_.drop(), grabId_ = 0;
    for (const MeshSlot& s : slots_)
        if (s.id == id && !s.fresh && !s.micro && !s.outOfMemory && s.patches.empty()) {
            if (field.formula) {
                grab_.setFormula(field, s.order, s.bounds);
                grabHow_ = glm::vec4(float(field.centers.size()), field.radius, field.power, field.scale);
                grabAt_.clear();
                for (const glm::vec3& c : field.centers) grabAt_.push_back(glm::vec4(c, field.radius));
            } else {
                if (s.vertexCapacity != field.code.size() || (first && !grab_.begin(field, s.order, steps))) return Sent::Refused;
                if (const Sent sent = grab_.more(field, s.order, ms); sent != Sent::Done) return sent;
            }
            grabId_ = id;
            return Sent::Done;
        }
    return Sent::Refused;
}

bool Renderer::setCardRun(uint32_t id, const CardRun& all, std::span<const SymCopy> copies, CardRunAt at, const GrabField* shares) {
    // More steps than the card holds: it draws the first that fit, a stretch of the drag as it was; the rest comes with the lay on the solver thread, under way
    // or, for a kind that keeps its steps open, at the lift. Never all of it on the main thread. (SF_CARD_NUMBERS: tests, a card that holds so few.)
    const char* v = std::getenv("SF_CARD_NUMBERS");
    const size_t room = size_t(std::max(std::min(v && *v ? std::atoi(v) : INT_MAX, int(gl::maxTextureBufferTexels())), 0));
    const auto numbers = [](const CardRun& r, size_t n) { return kCardHead + n * (r.kind->head.size() + r.steps.size()); };
    if (at == CardRunAt::Press) cardBefore_.clear(), cardMostBefore_ = 0.0f, cardWhole_ = false;
    if (at == CardRunAt::Behind && (copies.empty() || !all.kind || !cardBehind(id, all, room > numbers(all, copies.size()) ? room - numbers(all, copies.size()) : 0))) return false;
    size_t taken = 0; // (by the drags before)
    for (const CardDrag& d : cardBefore_) taken += numbers(d.run, d.copies.size());
    const size_t each = all.kind ? copies.size() * all.kind->step.size() : 0, fixed = all.kind ? taken + kCardHead + copies.size() * all.kind->head.size() : 0;
    const size_t fit = each > 0 && room > fixed ? (room - fixed) / each : 0;
    CardRun part;
    if (all.kind && all.count() > fit) {
        part = all;
        part.steps.resize(fit * all.kind->step.size());
        part.whole = std::min(all.whole, fit);
    }
    const CardRun& run = part.kind ? part : all;
    const auto off = [&] {
        grab_.drop();
        grabId_ = 0;
        cardBefore_.clear(), cardWhole_ = false;
        return false;
    };
    const MeshSlot* slot = nullptr;
    for (const MeshSlot& s : slots_)
        if (s.id == id && !s.fresh && !s.micro && !s.outOfMemory && s.patches.empty()) slot = &s;
    const auto kinds = cardKinds();
    const auto kind = std::find(kinds.begin(), kinds.end(), run.kind);
    framespans::Span fits("drag: does its layout still fit");
    if (!slot || copies.empty() || kind == kinds.end() || fit == 0) return off();
    if (at == CardRunAt::Press) {
        if (shares && (grabId_ != id || !grab_.fits(slot->order))) return off();
        if (!grab_.setSteps(run, slot->order, shares != nullptr)) return off();
        cardShares_ = shares;
        cardSeen_ = 0;
        grabId_ = id;
        // Each whole step is worked out once (render/CardKept.h), if the room for it was taken at rest; else a frame goes through all of them. (SF_CARD_KEEP=0: always so.)
        const char* keep = std::getenv("SF_CARD_KEEP");
        if (!(keep && *keep == '0') && !shares && run.kind->own == 0 && run.kind->pieces && vertexIdHasBase_ && !waitsFor(id) && cardKept_.ready(slot->order.size()))
            cardKept_.begin(slot->order.clusters().size());
        else cardKept_.end();
    } else if (grabId_ != id || !grab_.steps() || !grab_.fits(slot->order)) return false;
    fits.end();
    framespans::Span reached("drag: which clusters it reaches");
    if (at == CardRunAt::NewStart && cardKept_.on()) cardSeen_ -= std::min(cardSeen_, run.before - cardLanded_); // (the places are the drag's: a lay changes nothing in them)
    else if (at == CardRunAt::NewStart) grab_.restartSteps(), cardSeen_ = 0;
    cardLanded_ = run.before;
    grab_.reachSteps(slot->bounds, cardReaches(run, copies, cardSeen_));
    cardMost_ = cardMostBefore_ + run.kind->most(run, copies.size());
    cardLast_.run = run, cardLast_.copies.assign(copies.begin(), copies.end()), cardLast_.kind = int(kind - kinds.begin());
    cardWhole_ = !part.kind;
    cardSeen_ = run.whole;
    reached.end();
    if (cardKept_.on()) {
        CardRun part = run;
        const size_t each = run.kind->step.size(), to = cardKept_.to() - std::min(cardKept_.to(), run.before), fresh = run.whole - std::min(to, run.whole);
        const auto stretch = [&](size_t from, size_t end) {
            part.steps.assign(run.steps.begin() + std::ptrdiff_t(from * each), run.steps.begin() + std::ptrdiff_t(end * each));
            return cardNumbers(part, copies, nullptr, int(kind - kinds.begin()));
        };
        if (fresh) {
            sendCardNumbers(stretch(to, run.whole));
            gl::ActiveTexture(GL_TEXTURE0 + GLenum(kCardUnit));
            gl::BindTexture(GL_TEXTURE_BUFFER, cardTexture_);
            gl::ActiveTexture(GL_TEXTURE0);
        }
        SF_SPAN("drag: places kept");
        if (!cardKept_.take(slot->order, [&](uint32_t c) { return grab_.reaches(c); }, {slot->vao, slot->grid.origin, slot->grid.step}, kCardUnit, fresh)) return off();
        std::vector<glm::vec4> open = stretch(run.whole, run.count());
        open[1].z = float(CardKept::kWide);
        { SF_SPAN("drag: kept places bound"); cardKept_.bind(); }
        sendCardNumbers(open);
        return true;
    }
    if (cardBefore_.empty()) sendCardNumbers(cardNumbers(run, copies, cardShares_, int(kind - kinds.begin())));
    else {
        cardBefore_.push_back(cardLast_);
        sendCardNumbers(cardNumbers(cardBefore_));
        cardBefore_.pop_back();
    }
    return true;
}

CardPick::Said Renderer::dragPlace(uint32_t id, const Camera& camera, glm::vec2 at, glm::vec2 pixels, bool fronts, glm::vec3& place) {
    SF_SPAN("drag: where a press meets it");
    using Said = CardPick::Said;
    if (!cardPick_.ready() || grabId_ != id || !grab_.steps() || cardShares_ || !cardWhole_ || !cardLast_.run.kind || cardLast_.run.kind->own != 0 || cardLast_.run.map) return Said::Failed;
    const MeshSlot* s = nullptr;
    for (const MeshSlot& m : slots_)
        if (m.id == id && !m.fresh && !m.micro && !m.outOfMemory && m.patches.empty()) s = &m;
    if (!s || waitsFor(id) || !grab_.fits(s->order)) return Said::Failed;
    const glm::mat4 view = camera.view(), proj = CardPick::narrowed(camera.projection(), at, pixels);
    const CullView cull = CullView::from(view, proj);
    std::vector<uint32_t> met, still; // (as a frame draws them: the clusters the drag reaches, and the rest, for which no places are kept)
    const size_t n = std::min(s->bounds.size(), s->drawCount.size());
    for (uint32_t c = 0; c < n; ++c) {
        if (s->drawCount[c] == 0) continue;
        ClusterBounds b = s->bounds[c];
        const bool reached = grab_.reaches(c);
        if (b.radius >= 0.0f && reached) b.radius += cardMost_ * 1.001f;
        if (insideFrustum(cull, b)) (reached ? met : still).push_back(c);
    }
    if (met.empty() && still.empty()) return Said::Nothing;
    gl::ActiveTexture(GL_TEXTURE0 + GLenum(kCardUnit));
    gl::BindTexture(GL_TEXTURE_BUFFER, cardTexture_);
    gl::ActiveTexture(GL_TEXTURE0);
    if (cardKept_.on()) cardKept_.bind();
    const size_t drawn = lastDrawn_;
    const Said said = cardPick_.at({s->vao, s->grid.origin, s->grid.step}, view, proj, kCardUnit, fronts, [&](bool reached) { drawClusters(*s, reached ? met : still, GL_TRIANGLES, DrawPart::Triangles, -1); }, place);
    lastDrawn_ = drawn;
    return said;
}

bool Renderer::cardKeepBeside(uint32_t id) {
    SF_SPAN("drag: the last one's places kept beside");
    if (grabId_ != id || !grab_.steps() || !cardKept_.on()) return false;
    for (const MeshSlot& s : slots_)
        if (s.id == id && grab_.fits(s.order)) return cardKept_.keepBeside(s.order);
    return false;
}

bool Renderer::cardGoBack(uint32_t id) {
    if (grabId_ != id || !grab_.steps() || !cardKept_.goBack()) return false;
    cardMostBefore_ = 0.0f;
    cardSeen_ = 0; // (what only the dropped drag reached stays marked: those points are taken in from the mesh, where they stand)
    return true;
}

// The last drag is done (the pen is up): what it still had open goes nowhere from here on, and the next one begins where it left the points.
bool Renderer::cardBehind(uint32_t id, const CardRun& next, size_t room) {
    const CardDrag& last = cardLast_;
    const auto plain = [](const CardRun& r) { return r.kind && r.kind->own == 0 && !r.own && !r.map; };
    if (room == 0 || grabId_ != id || !grab_.steps() || cardShares_ || !cardWhole_ || !plain(last.run) || !plain(next)) return false;
    const MeshSlot* slot = nullptr;
    for (const MeshSlot& s : slots_)
        if (s.id == id && !s.fresh && !s.micro && !s.outOfMemory && s.patches.empty()) slot = &s;
    if (!slot || !grab_.fits(slot->order)) return false;
    if (cardKept_.on()) {
        if (!next.kind->pieces || !cardKept_.ready(slot->order.size())) return false; // (its steps are not worked out one by one | no room: asked before the card gets other numbers)
        const size_t each = last.run.kind->step.size(), all = last.run.count(), to = std::min(cardKept_.to() - std::min(cardKept_.to(), last.run.before), all);
        if (to < all) {
            CardRun rest = last.run;
            rest.steps.assign(last.run.steps.begin() + std::ptrdiff_t(to * each), last.run.steps.end());
            sendCardNumbers(cardNumbers(rest, last.copies, nullptr, last.kind));
            gl::ActiveTexture(GL_TEXTURE0 + GLenum(kCardUnit));
            gl::BindTexture(GL_TEXTURE_BUFFER, cardTexture_);
            gl::ActiveTexture(GL_TEXTURE0);
            if (!cardKept_.take(slot->order, [&](uint32_t c) { return grab_.reaches(c); }, {slot->vao, slot->grid.origin, slot->grid.step}, kCardUnit, all - to)) return false;
        }
        cardKept_.behind();
    } else {
        size_t all = kCardHead + last.copies.size() * (last.run.kind->head.size() + last.run.steps.size());
        for (const CardDrag& d : cardBefore_) all += kCardHead + d.copies.size() * (d.run.kind->head.size() + d.run.steps.size());
        if (all > room / 2) return false; // (the next one has a way to go yet)
        cardBefore_.push_back(last);
    }
    cardMostBefore_ = cardMost_;
    cardSeen_ = cardLanded_ = 0;
    return true;
}

void Renderer::sendCardNumbers(const std::vector<glm::vec4>& data) {
    SF_SPAN("drag: numbers to the card");
    if (!cardBuffer_) {
        gl::GenBuffers(1, &cardBuffer_);
        gl::GenTextures(1, &cardTexture_);
    }
    gl::BindBuffer(GL_TEXTURE_BUFFER, cardBuffer_);
    gl::BufferData(GL_TEXTURE_BUFFER, GLsizeiptr(data.size() * sizeof(glm::vec4)), data.data(), GL_DYNAMIC_DRAW);
    gl::BindTexture(GL_TEXTURE_BUFFER, cardTexture_);
    gl::TexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, cardBuffer_);
    gl::BindTexture(GL_TEXTURE_BUFFER, 0);
    gl::BindBuffer(GL_TEXTURE_BUFFER, 0);
}

void Renderer::setWaiting(uint32_t id, const ScreenSculpt::Waiting& w, size_t onMesh) {
    waitingOnMesh_ = onMesh;
    waitId_ = id, waitSlow_ = 0;
    ++waitingSets_;
    waiting_ = w;
    if (w.data.empty()) return;
    if (const GLint most = gl::maxTextureBufferTexels(); most < 0 || w.data.size() > size_t(most)) { // (cut off, the shader would read noughts for dabs)
        SDL_Log("picture stroke: %zu numbers for the strokes that wait, the card reads %d: they show once they are on the mesh", w.data.size(), most);
        waiting_ = {};
        return;
    }
    if (!waitBuffer_) {
        gl::GenBuffers(1, &waitBuffer_);
        gl::GenTextures(1, &waitTexture_);
    }
    gl::BindBuffer(GL_TEXTURE_BUFFER, waitBuffer_);
    gl::BufferData(GL_TEXTURE_BUFFER, GLsizeiptr(w.data.size() * sizeof(glm::vec4)), w.data.data(), GL_STATIC_DRAW);
    gl::BindTexture(GL_TEXTURE_BUFFER, waitTexture_);
    gl::TexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, waitBuffer_);
    gl::BindTexture(GL_TEXTURE_BUFFER, 0);
    gl::BindBuffer(GL_TEXTURE_BUFFER, 0);
}

// (Off, the unit still holds a buffer: a driver may refuse a draw with an empty one.)
void Renderer::bindWaiting(uint32_t id, GLint on) {
    const bool waits = waitsFor(id);
    gl::ActiveTexture(GL_TEXTURE0 + GLenum(kWaitUnit));
    gl::BindTexture(GL_TEXTURE_BUFFER, waits ? waitTexture_ : dummyUvBufferTexture_);
    gl::ActiveTexture(GL_TEXTURE0 + GLenum(kCardUnit)); // (the same programs read a drag's steps)
    gl::BindTexture(GL_TEXTURE_BUFFER, cardTexture_ ? cardTexture_ : dummyUvBufferTexture_);
    gl::ActiveTexture(GL_TEXTURE0);
    gl::Uniform1i(on, waits ? 1 : 0);
}

// Where a cluster is drawn while something moves its points on the card: culled by where it stood, it would leave a hole.
ClusterBounds Renderer::drawnBounds(const MeshSlot& s, uint32_t cluster, const ClusterBounds& b) const {
    if (b.radius >= 0.0f && s.id == grabId_ && s.id == ghostId_ && ghost_.weights && !ghost_.empty() && grab_.fits(s.order) && grab_.reaches(cluster)) {
        // A Move drag: no point goes farther than the drag (each keeps at most all of it, over the copies too: Sculptor::beginGrab).
        ClusterBounds out = b;
        float most = 0.0f;
        for (const GhostDab& d : ghost_.dabs) most = std::max(most, glm::length(d.normal));
        if (grab_.steps()) most = cardMost_;
        out.radius += most * 1.001f;
        out.coneAngle = -1.0f;
        return out;
    }
    if (!waitsFor(s.id) || b.radius < 0.0f) return b;
    if (glm::distance(glm::clamp(b.center, waiting_.lo, waiting_.hi), b.center) >= b.radius) return b;
    ClusterBounds out = b;
    out.radius += waiting_.most;
    out.coneAngle = -1.0f; // (its triangles lean another way now: never culled as facing away)
    return out;
}

void Renderer::setGhostUniforms(const MeshProgram& p) {
    glm::vec4 a[GhostStroke::kMaxDabs], b[GhostStroke::kMaxDabs], c[GhostStroke::kMaxDabs], u[GhostStroke::kMaxDabs];
    glm::vec4 bound[GhostStroke::kMaxMirrors];
    GLint range[GhostStroke::kMaxMirrors * 2];
    int groups = 0;
    const size_t n = ghost_.dabs.size();
    for (size_t i = 0; i < n; ++i) {
        const GhostDab& d = ghost_.dabs[i];
        a[i] = glm::vec4(d.center, d.radius);
        b[i] = glm::vec4(d.normal, d.strength);
        c[i] = glm::vec4(d.areaCenter, d.weight);
        u[i] = glm::vec4(d.up, 0.0f);
        const bool next = i == 0 || d.mirror != ghost_.dabs[i - 1].mirror;
        if (next) {
            if (groups == int(GhostStroke::kMaxMirrors)) break;
            range[groups * 2] = range[groups * 2 + 1] = GLint(i);
            ++groups;
        }
        range[groups * 2 - 1] = GLint(i + 1);
    }
    // Each run's bounding sphere (around its dabs' spheres, a little wider: the moves reach out a little).
    for (int g = 0; g < groups; ++g) {
        AABB box;
        for (GLint i = range[g * 2]; i < range[g * 2 + 1]; ++i) {
            box.expand(glm::vec3(a[i]) - glm::vec3(a[i].w));
            box.expand(glm::vec3(a[i]) + glm::vec3(a[i].w));
        }
        bound[g] = glm::vec4(box.center(), glm::length(box.max - box.min) * 0.5f * 1.1f);
    }
    gl::Uniform1i(p.ghostGroups, groups);
    gl::Uniform4fv(p.ghostBound, groups, glm::value_ptr(bound[0]));
    gl::Uniform2iv(p.ghostRange, groups, range);
    gl::Uniform4fv(p.ghostA, GLsizei(n), glm::value_ptr(a[0]));
    gl::Uniform4fv(p.ghostB, GLsizei(n), glm::value_ptr(b[0]));
    gl::Uniform4fv(p.ghostC, GLsizei(n), glm::value_ptr(c[0]));
    gl::Uniform4fv(p.ghostD, GLsizei(n), glm::value_ptr(u[0]));
    gl::Uniform2i(p.ghostKind, GLint(ghost_.kind), ghost_.invert ? 1 : 0);
    gl::Uniform1f(p.ghostFocal, ghost_.focal);
    const bool weights = ghost_.weights && grabId_ == ghostId_;
    gl::Uniform1i(p.ghostWeights, !weights ? 0 : grab_.steps() ? 3 : grab_.formula() ? 2 : 1);
    if (weights && grab_.formula() && !grab_.steps()) {
        gl::Uniform4fv(p.grabHow, 1, glm::value_ptr(grabHow_));
        gl::Uniform4fv(p.ghostA, GLsizei(grabAt_.size()), glm::value_ptr(grabAt_[0])); // (each copy's own centre)
    }
    gl::Uniform1f(p.ghostEdge, ghost_.edge);
}

bool Renderer::prepareStrokeUpload(uint32_t id, Mesh& mesh, StrokeUpload& out, const float* curvature) {
    out.id = id;
    out.ready = false;
    out.before.kept = false;
    out.data.clear();
    out.packed = 0;
    out.staged = false;
    out.ranges.clear();
    out.movedClusters.clear();
    out.bounds.clear();
    out.exactClusters.clear();
    out.exactBounds.clear();
    out.coarseClusters.clear();
    out.coarseCells.clear();
    out.regrid = false;
    out.packMs = out.boundsMs = 0.0;
    const auto clock = std::chrono::steady_clock::now();
    MeshSlot* found = static_cast<MeshSlot*>(out.slot); // (bindStrokeUpload: never the list from this thread)
    if (!found || found->id != id) return false;
    MeshSlot& s = *found;
    const size_t nv = mesh.vertexCount();
    // What only the regular sync handles: a new layout, faces, attributes appearing, dynamic topology, textures.
    if (s.micro || s.fresh || s.outOfMemory || s.regrid || mesh.topologyDirty || mesh.facesDirty || nv != s.vertexCapacity ||
        !mesh.changedTriangles.empty() || !s.patches.empty() || mesh.normals.size() != nv || s.hasUvs ||
        s.hasColors != (nv > 0 && mesh.colors.size() == nv) || s.hasMask != (nv > 0 && mesh.mask.size() == nv))
        return false;
    std::vector<std::pair<uint32_t, uint32_t>> runs;
    s.order.dirtyRuns(mesh, runs);
    if (runs.empty()) {
        out.ready = true;
        return true;
    }
    // The colours and mask of the dirty runs would go up too (a sculpt stroke doesn't change them; a stroke that
    // does takes the regular sync).
    const size_t ns = s.order.size();
    const size_t nb = (ns + UploadOrder::kBlock - 1) / UploadOrder::kBlock;
    const std::span<const uint32_t> order = s.order.fromGpu();
    s.blockHash.resize(nb * 2, 0);
    out.blockChanged.assign(nb, 0);
    out.blockMoved.assign(nb, 0);
    // Pieces of a few thousand slots packed in parallel, each at its offset in `data`.
    constexpr uint32_t kPiece = 2048;
    struct Piece {
        uint32_t begin, end;
        size_t offset;
    };
    std::vector<Piece> pieces;
    const auto cut = [&] {
        pieces.clear();
        size_t total = 0;
        for (const auto& [b, e] : runs)
            for (uint32_t c = b; c < e; c += kPiece) {
                const uint32_t ce = std::min(e, c + kPiece);
                pieces.push_back({c, ce, total});
                total += ce - c;
            }
        out.staged = out.stagingPtr && total <= out.stagingCap;
        out.packed = total;
        out.data.resize(out.staged ? 0 : total);
    };
    cut();
    std::atomic<bool> outside{false};
    std::vector<uint64_t> hashes(nb * 2, 0); // (written per block, then compared: a failed prepare keeps the old)
    std::vector<AABB> boxes(nb);
    s.blockBox.resize(nb);
    PositionGrid grid = s.grid;
    bool everything = false;
    // The cavity bits each vertex last went up with: kKeepCurvature (a scale-adaptive dab) sends them again.
    uint16_t* sent = s.sentCurvature.size() == nv ? s.sentCurvature.data() : nullptr;
    std::atomic<bool> givenUp{false};
    StrokeUpload::Before& before = out.before;
    before.kept = false;
    if (out.stopped) before.hash = s.blockHash, before.box = s.blockBox;
    const auto keepSent = [&] { // (what `sent` said of these pieces, before a new value is written)
        if (!out.stopped) return;
        before.kept = true;
        before.pieces.clear(), before.starts.clear();
        before.sent.resize(sent ? out.packed : 0);
        for (const Piece& pc : pieces) before.pieces.insert(before.pieces.end(), {pc.begin, pc.end}), before.starts.push_back(uint32_t(pc.offset));
        if (!sent) return;
        poolFor(pieces.size(), [&](size_t i0, size_t i1) {
            for (size_t pi = i0; pi < i1; ++pi)
                for (uint32_t i = pieces[pi].begin; i < pieces[pi].end; ++i) before.sent[pieces[pi].offset + (i - pieces[pi].begin)] = order[i] < nv ? sent[order[i]] : uint16_t(0);
        }, 1, 2);
    };
    const auto pack = [&] {
    keepSent();
    poolFor(pieces.size(), [&](size_t i0, size_t i1) {
        for (size_t pi = i0; pi < i1; ++pi) {
            if (out.stopped && (givenUp.load(std::memory_order_relaxed) || out.stopped())) {
                givenUp.store(true, std::memory_order_relaxed);
                return;
            }
            const Piece& pc = pieces[pi];
            PackedVertex* dst = out.dst() + pc.offset;
            bool inside = true;
            uint64_t hp = 0, hn = 0;
            AABB box;
            for (uint32_t i = pc.begin; i < pc.end; ++i) {
                const uint32_t v = order[i];
                PackedVertex pv{};
                if (v < nv) {
                    float c = curvature ? curvature[v] : curvatureAt(mesh, v);
                    // (strokeCurvature is exact for the vertices the stroke marked only: a clean vertex sharing a block with
                    // them goes up with the bits it already has, all its copies the same.)
                    const bool keep = std::isnan(c) || (curvature && sent && !mesh.vertexDirty(v));
                    if (keep && !sent) c = curvatureAt(mesh, v);
                    inside &= packVertex(grid, mesh.positions[v], mesh.normals[v], keep && sent ? 0.0f : c, pv);
                    if (sent) {
                        if (keep) pv.normal = (pv.normal & 0x003FFFFFu) | uint32_t(sent[v]) << 22;
                        else if (s.order.toGpu(v) == i) sent[v] = uint16_t(pv.normal >> 22); // (first slot only, as uploadVertices)
                    }
                    box.expand(mesh.positions[v]);
                }
                dst[i - pc.begin] = pv;
                hp = (hp ^ (uint64_t(pv.pos[0]) | uint64_t(pv.pos[1]) << 32)) * 0x100000001B3ull + i;
                hn = (hn ^ pv.normal) * 0x100000001B3ull + i;
                if ((i + 1) % UploadOrder::kBlock == 0 || i + 1 == pc.end) {
                    const size_t g = i >> UploadOrder::kBlockShift;
                    hashes[g * 2] = hp;
                    hashes[g * 2 + 1] = hn;
                    out.blockMoved[g] = everything || s.blockHash[g * 2] != hp;
                    out.blockChanged[g] = out.blockMoved[g] || s.blockHash[g * 2 + 1] != hn;
                    boxes[g] = box;
                    hp = hn = 0;
                    box = AABB();
                }
            }
            if (!inside) outside.store(true, std::memory_order_relaxed);
        }
    }, 1, 2);
    };
    pack();
    if (givenUp.load()) return takeBackUpload(id, mesh, out), false;
    if (outside.load()) {
        if (out.stopped) takeBackUpload(id, mesh, out); // (the first pieces' values: the second time keeps those of all)
        // A vertex left the position grid: a new one round the mesh, and every vertex packed again, here on this
        // thread (the GL thread keeps drawing with the old grid and data until the commit swaps both; the
        // regular sync did this in the frame, a stall of seconds at 33M triangles).
        grid = PositionGrid::around(meshBounds(mesh));
        runs.assign(1, {0u, uint32_t(ns)});
        cut();
        everything = true;
        outside = false;
        pack();
        if (givenUp.load()) return takeBackUpload(id, mesh, out), false;
        if (outside.load()) return false; // (can't happen: the grid holds the mesh)
        out.regrid = true;
        out.grid = grid;
    }
    out.packMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - clock).count();
    // The changed blocks' GPU ranges and where they are in `data`.
    for (const Piece& pc : pieces)
        for (uint32_t b = pc.begin; b < pc.end;) {
            const uint32_t e = std::min(pc.end, (b & ~(UploadOrder::kBlock - 1)) + UploadOrder::kBlock);
            const size_t g = b >> UploadOrder::kBlockShift;
            s.blockBox[g] = boxes[g];
            if (out.blockChanged[g]) {
                s.blockHash[g * 2] = hashes[g * 2];
                s.blockHash[g * 2 + 1] = hashes[g * 2 + 1];
                const size_t offset = pc.offset + (b - pc.begin);
                if (!out.ranges.empty() && out.ranges.back().end == b && out.ranges.back().offset +
                                                                          (out.ranges.back().end - out.ranges.back().begin) == offset)
                    out.ranges.back().end = e;
                else out.ranges.push_back({b, e, offset});
            }
            b = e;
        }
    // The clusters with a block that moved, and their culling bounds.
    for (const auto& [b, e] : runs)
        for (uint32_t g = b >> UploadOrder::kBlockShift; g < (e + UploadOrder::kBlock - 1) >> UploadOrder::kBlockShift; ++g) {
            if (!out.blockMoved[g]) continue;
            const uint32_t c = s.order.clusterOfSlot(g << UploadOrder::kBlockShift);
            if (out.movedClusters.empty() || c > out.movedClusters.back()) out.movedClusters.push_back(c);
        }
    // Their quick bounds: a sphere round their blocks' boxes, no normal cone (never culled as facing away), the
    // volume as it was (a stroke doesn't turn the mesh inside out); refineStrokeBounds makes them exact.
    out.bounds.resize(out.movedClusters.size());
    const auto layout = s.order.clusters();
    for (size_t i = 0; i < out.movedClusters.size(); ++i) {
        const uint32_t c = out.movedClusters[i];
        AABB box;
        for (uint32_t g = layout[c].firstVertex >> UploadOrder::kBlockShift,
                      ge = (layout[c].firstVertex + layout[c].vertexCount + UploadOrder::kBlock - 1) >> UploadOrder::kBlockShift;
             g < ge && g < nb; ++g)
            if (s.blockBox[g].valid()) box.expand(s.blockBox[g]);
        ClusterBounds& cb = out.bounds[i];
        cb = ClusterBounds();
        if (box.valid()) {
            cb.center = box.center();
            cb.radius = glm::length(box.max - box.min) * 0.5f;
        }
        cb.coneAngle = -1.0f;
        cb.volume = c < s.bounds.size() ? s.bounds[c].volume : 0.0;
    }
    mesh.clearDirty();
    out.boundsMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - clock).count() - out.packMs;
    out.ready = true;
    return true;
}

void Renderer::takeBackUpload(uint32_t id, const Mesh& mesh, StrokeUpload& up) {
    MeshSlot* s = static_cast<MeshSlot*>(up.slot);
    StrokeUpload::Before& b = up.before;
    up.ready = up.exact = up.regrid = false;
    if (!s || s->id != id || !std::exchange(b.kept, false)) return;
    s->blockHash = b.hash, s->blockBox = b.box;
    const std::span<const uint32_t> order = s->order.fromGpu();
    if (!b.sent.empty() && s->sentCurvature.size() == mesh.vertexCount())
        poolFor(b.starts.size(), [&](size_t i0, size_t i1) {
            for (size_t p = i0; p < i1; ++p)
                for (uint32_t i = b.pieces[p * 2]; i < b.pieces[p * 2 + 1]; ++i) // (first slot only, as it was written)
                    if (const uint32_t v = order[i]; v < mesh.vertexCount() && s->order.toGpu(v) == i) s->sentCurvature[v] = b.sent[b.starts[p] + (i - b.pieces[p * 2])];
        }, 1, 2);
    if (!up.coarseCells.empty() && s->coarse) updateCoarseBase(*s->coarse, mesh, s->order, up.coarseClusters, false);
    up.coarseClusters.clear(), up.coarseCells.clear();
}

void Renderer::commitStrokeUpload(StrokeUpload& up) {
    SF_SPAN("hand over the upload");
    if (!up.ready) return;
    up.ready = false;
    MeshSlot* found = nullptr;
    for (MeshSlot& s : slots_)
        if (s.id == up.id) found = &s;
    if (!found) return;
    MeshSlot& s = *found;
    if (up.regrid) s.grid = up.grid; // (with every vertex, packed on it)
    if (static const bool idle = std::getenv("SF_FRAME_SPANS_IDLE") != nullptr; idle && framespans::on()) { // (what the copy then loses was waiting)
        SF_SPAN("card emptied first (glFinish)");
        gl::Finish();
    }
    double longestCall = 0.0, firstCall = -1.0;
    framespans::Span sending(up.staged ? "send: GPU copies from staging" : "send: from main memory");
    if (!up.ranges.empty() && up.staged && up.stagingIndex >= 0) { // (packed into a staging buffer: the GPU copies)
        Staging& st = persist_[up.stagingIndex];
        gl::BindBuffer(GL_COPY_READ_BUFFER, st.buffer);
        gl::BindBuffer(GL_COPY_WRITE_BUFFER, s.vertexBuffer);
        for (const StrokeUpload::Range& r : up.ranges)
            gl::CopyBufferSubData(GL_COPY_READ_BUFFER, GL_COPY_WRITE_BUFFER, GLintptr(r.offset * sizeof(PackedVertex)),
                                  GLintptr(size_t(r.begin) * sizeof(PackedVertex)),
                                  GLsizeiptr(size_t(r.end - r.begin) * sizeof(PackedVertex)));
        gl::BindBuffer(GL_COPY_READ_BUFFER, 0);
        gl::BindBuffer(GL_COPY_WRITE_BUFFER, 0);
        st.fence = gl::FenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0); // (bindStrokeUpload waits before it's reused)
    } else if (!up.ranges.empty()) {
        gl::BindBuffer(GL_ARRAY_BUFFER, s.vertexBuffer);
        for (const StrokeUpload::Range& r : up.ranges) {
            const auto call = std::chrono::steady_clock::now();
            gl::BufferSubData(GL_ARRAY_BUFFER, GLintptr(size_t(r.begin) * sizeof(PackedVertex)),
                              GLsizeiptr(size_t(r.end - r.begin) * sizeof(PackedVertex)), up.data.data() + r.offset);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - call).count();
            if (firstCall < 0.0) firstCall = ms;
            longestCall = std::max(longestCall, ms);
        }
        gl::BindBuffer(GL_ARRAY_BUFFER, 0);
    }
    sending.end();
    if (framespans::on()) {
        size_t sent = 0;
        for (const StrokeUpload::Range& r : up.ranges) sent += r.end - r.begin;
        SDL_Log("hand over: %zu calls, %.1f MB of %.1f packed, first call %.1f ms, longest %.1f", up.ranges.size(), double(sent * sizeof(PackedVertex)) * 1e-6, double(up.bytes()) * 1e-6, firstCall, longestCall);
    }
    applyStrokeBounds(s, up);
}

void Renderer::applyStrokeBounds(MeshSlot& s, StrokeUpload& up) {
    ++s.strokesIn;
    SF_SPAN("cluster boxes and marks");
    if (!up.movedClusters.empty()) {
        s.bounds.resize(s.order.clusters().size());
        s.proxyStale.resize(s.bounds.size(), 1);
        for (size_t i = 0; i < up.movedClusters.size(); ++i) {
            s.bounds[up.movedClusters[i]] = up.bounds[i];
            s.proxyStale[up.movedClusters[i]] = 1, markCoarseDirty(s, up.movedClusters[i]);
        }
        s.looseClusters.insert(s.looseClusters.end(), up.movedClusters.begin(), up.movedClusters.end());
        s.looseMark.resize(s.bounds.size(), 0);
        for (uint32_t c : up.movedClusters) s.looseMark[c] = 1;
    }
    if (up.exact) { // the stroke's end (refineStrokeBoundsInto): exact bounds for every cluster it moved
        s.bounds.resize(s.order.clusters().size());
        for (size_t i = 0; i < up.exactClusters.size(); ++i)
            if (up.exactClusters[i] < s.bounds.size()) s.bounds[up.exactClusters[i]] = up.exactBounds[i];
        s.looseClusters.clear();
        std::fill(s.looseMark.begin(), s.looseMark.end(), 0);
    }
    if (!up.movedClusters.empty() || up.exact) {
        s.box = AABB();
        s.volume = 0.0;
        for (const ClusterBounds& b : s.bounds) {
            s.volume += b.volume;
            if (b.radius >= 0.0f) {
                s.box.expand(b.center - glm::vec3(b.radius));
                s.box.expand(b.center + glm::vec3(b.radius));
            }
        }
    }
}

namespace {
double steadyMs() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
bool fixedPieces() { // (SF_SPREAD_PLAIN: tests, the way of a driver without fixed storage: macOS, OpenGL 3.3)
    static const bool plain = std::getenv("SF_SPREAD_PLAIN") != nullptr;
    return !plain && gl::BufferStorage != nullptr;
}
bool cardRefused() { // (reads every error waiting: the calls before this one have none of their own by now)
    bool refused = false;
    for (int i = 0; i < 16; ++i) {
        const GLenum e = gl::GetError();
        if (e == GL_NO_ERROR) break;
        refused = true;
    }
    return refused;
}
size_t shareVertices(bool big, bool drawing) { // (28M, PC: 64 MB take 20 to 29 ms; drawing takes its part of the frame; SF_SPREAD_SHARE_KB: tests, a small mesh in many shares)
    static const size_t bytes = [] {
        const char* v = std::getenv("SF_SPREAD_SHARE_KB");
        return v && std::atoll(v) > 0 ? size_t(std::atoll(v)) << 10 : size_t(64) << 20;
    }();
    return bytes / sizeof(PackedVertex) * (big && !drawing ? 3 : 1) / (drawing ? 3 : 1);
}
} // namespace

Renderer::MeshSlot* Renderer::slotOf(uint32_t id) {
    for (MeshSlot& s : slots_)
        if (s.id == id) return &s;
    return nullptr;
}

// SF_CARD_LOG=1: what the card has left (NVIDIA says it) and what of ours is on it, at the moments that take or give back.
void Renderer::cardNote(const char* when) {
    static const bool on = std::getenv("SF_CARD_LOG") != nullptr;
    if (!on) return;
    GLint kb = 0;
    gl::GetIntegerv(0x9049 /* GPU_MEMORY_INFO_CURRENT_AVAILABLE_VIDMEM_NVX */, &kb);
    cardRefused(); // (another maker's driver doesn't know the question)
    size_t pieces = 0, staging = 0;
    for (const Spread::Share& b : spread_.shares) pieces += b.buffer ? b.count * sizeof(PackedVertex) : 0;
    for (const Staging& st : persist_) staging += st.cap * sizeof(PackedVertex);
    const MeshSlot* s = slotOf(spread_.up.id);
    const size_t level = s && s->coarse ? s->coarse->positions.size() * sizeof(PackedVertex) : 0;
    const auto mb = [](size_t b) { return double(b) * 1e-6; };
    SDL_Log("card: %d MB left %s; model %.0f, pieces %.0f, levels %.0f and new ones %.0f, staging %.0f, view %d x %d, %d samples, kept %d x %d, %d", kb / 1024, when, mb(gpuBytes()), mb(pieces), mb(level),
            mb(spread_.cells ? spread_.packed.size() * sizeof(PackedVertex) : 0), mb(staging), viewW_, viewH_, viewSamples_, viewKept_.w, viewKept_.h, viewKept_.samples);
}

bool Renderer::spreadStrokeUpload(StrokeUpload& up, uint64_t freeVideoMB) {
    spreadFinish("the next stroke");
    const MeshSlot* s = slotOf(up.id);
    if (!s || !up.ready || up.staged || up.ranges.empty()) return false;
    if (spread_.of != up.id || spread_.layout != s->layoutSerial) spread_.pace.laidOutAnew(), spread_.of = up.id, spread_.layout = s->layoutSerial;
    if (!spread_.pace.spreads() || (freeVideoMB && (uint64_t(up.bytes()) >> 20) * 2 > freeVideoMB)) return false;
    std::swap(spread_.up, up);
    if (const char* v = std::getenv("SF_SPREAD_REFUSE")) { // tests: "2" the card refuses the third share, "-1" the swap, "2 go" the rest in one go too
        spread_.refuseAt = std::atoi(v);
        spread_.refuseGo = std::strstr(v, "go") != nullptr;
    }
    up.ready = false;
    spread_.made = 0, spread_.big = spread_.refused = 0, spread_.longest = 0.0;
    spread_.began = steadyMs();
    Spread& sp = spread_;
    sp.levelsDone = false, sp.cellsSent = 0, sp.frame.handedOver = true;
    const bool levels = s->coarse && !sp.up.coarseCells.empty();
    if (levels) {
        sp.stop = std::getenv("SF_SPREAD_GIVE_UP") != nullptr; // (tests: every stroke's levels given up, as when the next stroke waits)
        CoarseLevels* L = s->coarse.get();
        const PositionGrid grid = sp.up.regrid ? sp.up.grid : s->grid; // (what the swap sets)
        sp.levels = std::async(std::launch::async, [&sp, L, grid] {
            if (!updateCoarseAbove(*L, sp.up.coarseCells, &sp.stop)) return false;
            SF_SPAN("coarse: packed");
            sp.packed.resize(L->positions.size());
            poolFor(sp.packed.size(), [&](size_t i0, size_t i1) {
                if (sp.stop.load(std::memory_order_relaxed)) return;
                for (size_t i = i0; i < i1; ++i) packVertex(grid, L->positions[i], L->normals[i], 0.0f, sp.packed[i]);
            });
            return !sp.stop.load(std::memory_order_relaxed);
        });
    }
    if (const char* v = std::getenv("SF_SPREAD_LAST_MS")) sp.pace.lastAfter(std::atof(v));
    if (const char* v = std::getenv("SF_SPREAD_HOLD_MS")) sp.holdMs = std::atof(v); // (tests: the swap not before this: a landing on a fast machine that lasts)
    cardNote("before the pieces");
    sp.pace.begin(sp.up.packed, levels ? AfterLift::Levels::Running : AfterLift::Levels::None, sp.began);
    return true;
}

void Renderer::coarseBaseInto(uint32_t id, const Mesh& mesh, StrokeUpload& up) {
    MeshSlot* s = static_cast<MeshSlot*>(up.slot);
    if (!s || s->id != id || !up.ready || up.movedClusters.empty() || !s->coarse || s->coarseJob.valid() || s->remeshing || !spread_.pace.spreads()) return;
    // (With colours or a mask on the cells, clusters owed from before may owe those too: then the quiet sync does all.)
    const bool attributes = !s->coarse->colors.empty() || !s->coarse->mask.empty();
    if (!coarseAttributesMatch(*s->coarse, mesh) || (attributes && !s->coarsePending.empty())) return;
    up.coarseClusters = up.movedClusters;
    up.coarseClusters.insert(up.coarseClusters.end(), s->coarsePending.begin(), s->coarsePending.end());
    std::sort(up.coarseClusters.begin(), up.coarseClusters.end());
    up.coarseClusters.erase(std::unique(up.coarseClusters.begin(), up.coarseClusters.end()), up.coarseClusters.end());
    up.coarseCells = updateCoarseBase(*s->coarse, mesh, s->order, up.coarseClusters, false);
}

void Renderer::spreadLevels() {
    Spread& sp = spread_;
    if (!sp.levels.valid() || sp.levels.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    sp.levelsDone = sp.levels.get();
    if (sp.levelsDone) sp.pace.add(sp.packed.size());
    sp.pace.levels(sp.levelsDone ? AfterLift::Levels::Done : AfterLift::Levels::GivenUp);
}

void Renderer::spreadLevelsDrop() {
    Spread& sp = spread_;
    if (sp.levels.valid()) {
        SF_SPAN("coarse: waits for the levels to stop");
        sp.stop = true;
        sp.levels.get();
    }
    if (sp.cells) gl::DeleteBuffers(1, &sp.cells), sp.cells = 0;
    std::vector<PackedVertex>().swap(sp.packed);
    sp.levelsDone = false, sp.cellsSent = 0;
}

bool Renderer::spreadCells(size_t vertices) {
    SF_SPAN("spread: a share of the levels");
    Spread& sp = spread_;
    const double t0 = steadyMs();
    const size_t n = std::min(vertices, sp.packed.size() - sp.cellsSent);
    cardRefused(); // (older errors, not these calls')
    const bool first = !sp.cells;
    if (first) gl::GenBuffers(1, &sp.cells);
    gl::BindBuffer(GL_COPY_WRITE_BUFFER, sp.cells);
    if (first) gl::BufferData(GL_COPY_WRITE_BUFFER, GLsizeiptr(sp.packed.size() * sizeof(PackedVertex)), nullptr, GL_STATIC_DRAW);
    gl::BufferSubData(GL_COPY_WRITE_BUFFER, GLintptr(sp.cellsSent * sizeof(PackedVertex)), GLsizeiptr(n * sizeof(PackedVertex)), sp.packed.data() + sp.cellsSent);
    gl::BindBuffer(GL_COPY_WRITE_BUFFER, 0);
    if (cardRefused()) return false;
    sp.cellsSent += n;
    const double ms = steadyMs() - t0;
    sp.longest = std::max(sp.longest, ms);
    sp.pace.sent(n, ms);
    return true;
}

bool Renderer::spreadShare(size_t vertices) {
    SF_SPAN("spread: a share");
    struct Unseen { // (nothing draws from a share before the swap: a view that stands may go on standing)
        uint64_t& sum;
        const uint64_t before = gl::bufferUploads();
        ~Unseen() { sum += gl::bufferUploads() - before; }
    } unseen{sentUnseen_};
    Spread& sp = spread_;
    const double t0 = steadyMs();
    if (sp.made >= sp.up.packed) return spreadCells(vertices);
    const size_t n = std::min(vertices, sp.up.packed - sp.made);
    cardRefused(); // (older errors, not these calls'; bounded: a lost card may never stop answering with one)
    Spread::Share share{0, sp.made, n};
    gl::GenBuffers(1, &share.buffer);
    gl::BindBuffer(GL_COPY_WRITE_BUFFER, share.buffer);
    // (never written again: fixed storage where the driver has it, a third of the time of BufferData there: 64 MB in 6 to 8 ms, not 20)
    const auto bytes = GLsizeiptr(n * sizeof(PackedVertex));
    if (fixedPieces()) gl::BufferStorage(GL_COPY_WRITE_BUFFER, bytes, sp.up.data.data() + sp.made, 0);
    else gl::BufferData(GL_COPY_WRITE_BUFFER, bytes, sp.up.data.data() + sp.made, GL_STATIC_DRAW);
    gl::BindBuffer(GL_COPY_WRITE_BUFFER, 0);
    if (cardRefused() || sp.refuseAt == int(sp.shares.size())) {
        gl::DeleteBuffers(1, &share.buffer);
        return false;
    }
    sp.shares.push_back(share);
    sp.made += n;
    const double ms = steadyMs() - t0;
    sp.longest = std::max(sp.longest, ms);
    sp.pace.sent(n, ms);
    return true;
}

bool Renderer::spreadSwap() {
    SF_SPAN("spread: the swap");
    cardNote("with all pieces");
    Spread& sp = spread_;
    MeshSlot& s = *slotOf(sp.up.id);
    cardRefused(); // (older errors, not these calls'; bounded: a lost card may never stop answering with one)
    gl::BindBuffer(GL_COPY_WRITE_BUFFER, s.vertexBuffer);
    size_t k = 0;
    for (const StrokeUpload::Range& r : sp.up.ranges) // (in the order they were packed in, as the shares are)
        for (size_t at = r.offset, end = r.offset + (r.end - r.begin); at < end;) {
            while (at >= sp.shares[k].first + sp.shares[k].count) ++k;
            const Spread::Share& from = sp.shares[k];
            const size_t n = std::min(end, from.first + from.count) - at;
            gl::BindBuffer(GL_COPY_READ_BUFFER, from.buffer);
            gl::CopyBufferSubData(GL_COPY_READ_BUFFER, GL_COPY_WRITE_BUFFER, GLintptr((at - from.first) * sizeof(PackedVertex)),
                                  GLintptr((r.begin + (at - r.offset)) * sizeof(PackedVertex)), GLsizeiptr(n * sizeof(PackedVertex)));
            at += n;
        }
    gl::BindBuffer(GL_COPY_READ_BUFFER, 0);
    gl::BindBuffer(GL_COPY_WRITE_BUFFER, 0);
    if (cardRefused() || sp.refuseAt == -1) return false;
    if (sp.up.regrid) s.grid = sp.up.grid;
    const bool wasEdited = s.coarseEdited;
    applyStrokeBounds(s, sp.up); // (marks the clusters it moved: their levels are owed)
    if (sp.levelsDone && s.coarse && sp.cells && sp.cellsSent == sp.packed.size()) { // ... but these came with it
        gl::BindVertexArray(s.coarseVao);
        gl::BindBuffer(GL_ARRAY_BUFFER, sp.cells);
        gl::VertexAttribIPointer(0, 2, GL_UNSIGNED_INT, sizeof(PackedVertex), nullptr);
        gl::VertexAttribIPointer(1, 1, GL_UNSIGNED_INT, sizeof(PackedVertex), reinterpret_cast<const void*>(2 * sizeof(uint32_t)));
        gl::BindVertexArray(0);
        gl::BindBuffer(GL_ARRAY_BUFFER, 0);
        std::swap(s.coarseVertices, sp.cells); // (the old one goes with the shares)
        for (const uint32_t c : sp.up.coarseClusters)
            if (c < s.coarseDirty.size()) s.coarseDirty[c] = 0;
        std::erase_if(s.coarsePending, [&](uint32_t c) { return !s.coarseDirty[c]; });
        s.coarseEdited = wasEdited;
        ++coarseMadeBeside_;
        coarseNewGrid_ += sp.up.regrid;
    } else if (!sp.up.coarseCells.empty()) {
        ++coarseGivenUp_;
    }
    return true;
}

void Renderer::spreadEnd(const char* how) {
    Spread& sp = spread_;
    const char* levels = !sp.up.coarseCells.empty() ? (sp.levelsDone && sp.cellsSent == sp.packed.size() ? ", levels with it" : ", levels owed") : "";
    const size_t cells = sp.packed.size();
    spreadLevelsDrop();
    for (Spread::Share& b : sp.shares) gl::DeleteBuffers(1, &b.buffer);
    static constexpr const char* kWhy[] = {"", ", no shares for this model from now on: refused", ", no shares for this model from now on: two slow ones in one landing",
                                           ", no shares for this model from now on: a slow one in two landings running"};
    char line[320];
    std::snprintf(line, sizeof line, "landing: %s after %.0f ms, %zu shares (%d big), %d refused, longest share %.1f ms, %.1f MB%s (%.1f MB)%s%s%s", how, steadyMs() - sp.began,
                  sp.shares.size(), sp.big, sp.refused, sp.longest, double(sp.up.bytes()) * 1e-6, levels, *levels ? double(cells * sizeof(PackedVertex)) * 1e-6 : 0.0, sp.up.regrid ? ", new grid" : "", kWhy[int(sp.pace.why())], fixedPieces() ? "" : ", no fixed storage");
    sp.said = line;
    static const bool log = std::getenv("SF_STROKE_LOG") != nullptr;
    if (log || !sp.pace.spreads()) SDL_Log("%s", line);
    sp.shares.clear();
    sp.up.ready = false;
    sp.made = 0;
    cardNote("after the landing");
    ++sp.landings, sp.lasted = steadyMs() - sp.began;
    sp.pace.end();
    if (spreadOver) spreadOver();
}

void Renderer::spreadStep(bool calm, bool drawing, bool pressed) {
    spread_.drawing = drawing;
    // (The frame that took the stroke over also moves the coarse levels' points: with a share on top it was 35 ms once in 87 landings of a 28M model.)
    if (!spread_.frame.sends(pressed)) return;
    spreadSteps(calm, nullptr);
}

void Renderer::spreadSteps(bool calm, const char* asked) {
    Spread& sp = spread_;
    if (!sp.pace.busy()) return;
    if (!slotOf(sp.up.id)) return spreadEnd("the Part is gone");
    while (sp.pace.busy()) { // (again in this frame only after a refusal: nothing is drawn with half a stroke in it)
        spreadLevels();
        switch (sp.pace.next(steadyMs(), calm)) {
        case AfterLift::Do::Share:
            if (spreadShare(shareVertices(false, sp.drawing))) return;
            break;
        case AfterLift::Do::BigShare:
            ++sp.big;
            if (spreadShare(shareVertices(true, sp.drawing))) return;
            --sp.big;
            break;
        case AfterLift::Do::Swap:
            if (!asked && steadyMs() - sp.began < sp.holdMs) return;
            if (spreadSwap()) return spreadEnd("swapped");
            break;
        case AfterLift::Do::AllAtOnce: {
            spreadLevelsDrop(); // (the clusters count as edited then: a quiet sync makes their levels)
            for (Spread::Share& b : sp.shares) gl::DeleteBuffers(1, &b.buffer), b.buffer = 0; // (they may be what took the room)
            cardRefused(); // (older errors, not these calls'; bounded: a lost card may never stop answering with one)
            sp.up.ready = true;
            commitStrokeUpload(sp.up);
            if (!cardRefused() && !(sp.refuseGo && sp.refused)) return asked ? (++sp.early, spreadEnd((std::string("finished early for ") + asked).c_str())) : (++sp.inOneGo, spreadEnd("the rest in one go"));
            break;
        }
        case AfterLift::Do::FullSync:
            slotOf(sp.up.id)->fresh = true; // (the next sync, in this frame, sends the whole Part)
            sp.layout = slotOf(sp.up.id)->layoutSerial + 1; // (that sync counts as a new layout and isn't one: the model stays without shares)
            ++sp.fullSyncs;
            return spreadEnd("a full sync");
        default: return;
        }
        ++sp.refused;
        sp.pace.failed();
    }
}

void Renderer::spreadFinish(const char* why) {
    Spread& sp = spread_;
    if (!sp.pace.busy()) return;
    if (!slotOf(sp.up.id)) return spreadEnd("the Part is gone");
    sp.pace.failed(); // (its next step is the rest in one go)
    spreadSteps(true, why);
}

void Renderer::setDraftNormals(uint32_t id) { draftId_ = id; }

long long Renderer::coarseOff(uint32_t id, const Mesh& mesh) {
    const MeshSlot* s = slotOf(id);
    if (!s || !s->coarse || !s->coarsePending.empty() || (spreading() && spread_.up.id == id)) return -1;
    CoarseLevels anew = *s->coarse;
    std::vector<uint32_t> all(s->order.clusters().size());
    for (uint32_t c = 0; c < all.size(); ++c) all[c] = c;
    updateCoarseLevels(anew, mesh, s->order, all);
    std::vector<PackedVertex> card(anew.positions.size());
    gl::BindBuffer(GL_ARRAY_BUFFER, s->coarseVertices);
    gl::GetBufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(card.size() * sizeof(PackedVertex)), card.data());
    gl::BindBuffer(GL_ARRAY_BUFFER, 0);
    // (The first build adds its points up in blocks, an update one by one: the last digit differs. The card holds what is held here, to the bit.)
    glm::vec3 lo(std::numeric_limits<float>::max()), hi(-lo);
    for (const glm::vec3& p : anew.positions) lo = glm::min(lo, p), hi = glm::max(hi, p);
    const float allowed = 1e-6f * glm::distance(lo, hi);
    float most = 0.0f, mostTurned = 0.0f; // (a turn: half a step of the normal the card holds)
    size_t worst = 0;
    long long off = 0;
    for (size_t i = 0; i < card.size(); ++i) {
        PackedVertex is{};
        packVertex(s->grid, s->coarse->positions[i], s->coarse->normals[i], 0.0f, is);
        const float moved = glm::distance(anew.positions[i], s->coarse->positions[i]), turned = glm::distance(anew.normals[i], s->coarse->normals[i]);
        most = std::max(most, moved);
        if (turned > mostTurned) mostTurned = turned, worst = i;
        off += !(moved <= allowed) || !(turned <= 5e-4f) || is.pos[0] != card[i].pos[0] || is.pos[1] != card[i].pos[1] || is.normal != card[i].normal;
    }
    if (std::getenv("SF_COARSE_LOG"))
        SDL_Log("coarse levels against levels made anew: %lld of %zu off, at most %.3g moved (allowed %.3g), %.3g turned (a cell of %u points)", off, card.size(), double(most), double(allowed), double(mostTurned), anew.weight.empty() ? 0u : unsigned(anew.weight[worst]));
    return off;
}

long long Renderer::pointsOff(uint32_t id, const Mesh& mesh) {
    const MeshSlot* s = slotOf(id);
    if (!s || s->micro || s->fresh || !s->patches.empty() || !s->vertexBuffer) return -1;
    std::vector<PackedVertex> slots(s->order.size());
    gl::BindBuffer(GL_ARRAY_BUFFER, s->vertexBuffer);
    gl::GetBufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(slots.size() * sizeof(PackedVertex)), slots.data());
    gl::BindBuffer(GL_ARRAY_BUFFER, 0);
    long long off = 0;
    for (size_t i = 0; i < slots.size(); ++i) {
        const uint32_t v = s->order.fromGpu()[i];
        if (v >= mesh.vertexCount()) continue;
        PackedVertex is{};
        packVertex(s->grid, mesh.positions[v], mesh.normals[v], 0.0f, is);
        off += is.pos[0] != slots[i].pos[0] || is.pos[1] != slots[i].pos[1] || ((is.normal ^ slots[i].normal) & 0x003FFFFFu); // (the cavity bits: cavityCopyMismatches)
    }
    return off;
}

long long Renderer::boundsOff(uint32_t id, const Mesh& mesh) {
    const MeshSlot* s = slotOf(id);
    if (!s || s->micro || s->fresh || s->bounds.size() != s->order.clusters().size()) return -1;
    long long off = 0;
    for (uint32_t c = 0; c < s->bounds.size(); ++c) {
        const ClusterBounds is = clusterBounds(mesh, s->order, c), &has = s->bounds[c];
        off += is.center != has.center || is.radius != has.radius || is.axis != has.axis || is.coneAngle != has.coneAngle;
    }
    return off;
}

long long Renderer::cavityCopyMismatches(uint32_t id, const Mesh& mesh) {
    MeshSlot* found = nullptr;
    for (MeshSlot& s : slots_)
        if (s.id == id) found = &s;
    if (!found || found->micro || found->fresh || !found->patches.empty() || !found->vertexBuffer) return -1;
    MeshSlot& s = *found;
    const size_t ns = s.order.size(), nv = mesh.vertexCount();
    std::vector<PackedVertex> slots(ns);
    gl::BindBuffer(GL_ARRAY_BUFFER, s.vertexBuffer);
    gl::GetBufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(ns * sizeof(PackedVertex)), slots.data());
    gl::BindBuffer(GL_ARRAY_BUFFER, 0);
    const std::span<const uint32_t> order = s.order.fromGpu();
    long long bad = 0;
    for (size_t i = 0; i < ns; ++i) {
        const uint32_t v = order[i];
        if (v >= nv || s.order.toGpu(v) == i) continue;
        bad += (slots[i].normal >> 22) != (slots[s.order.toGpu(v)].normal >> 22);
    }
    if (bad) SDL_Log("cavity bits: %lld slots differ from their vertex's first slot", bad);
    return bad;
}

bool Renderer::persistentUpload() const {
    static const int env = [] {
        const char* v = std::getenv("SF_PERSISTENT_UPLOAD");
        return v && *v ? (*v == '0' ? 0 : 1) : -1;
    }();
    static const bool floor = [] { // SF_HW_SIMULATE=floor (core/HardwareProfile.h): GL 3.3, no buffer storage
        const char* v = std::getenv("SF_HW_SIMULATE");
        return v && std::string(v) == "floor";
    }();
    return (env >= 0 ? env == 1 : persistentUpload_) && gl::BufferStorage != nullptr && !floor;
}

void Renderer::bindStrokeUpload(uint32_t id, StrokeUpload& up) {
    spreadFinish("the next stroke"); // (the thread packs on the grid the last stroke left, which may be on its way)
    up.slot = nullptr;
    for (MeshSlot& s : slots_)
        if (s.id == id) up.slot = &s;
    up.stagingPtr = nullptr;
    up.stagingCap = 0;
    up.stagingIndex = -1;
    up.staged = false;
    if (!persistentUpload()) return;
    // Two buffers in turn: the one lent now was last copied from two commits ago (its fence has nearly always
    // passed). 4M vertices (48 MB) each; a bigger batch packs into `data` as before.
    constexpr size_t kCap = size_t(4) << 20;
    const int k = stagingNext_;
    stagingNext_ ^= 1;
    Staging& st = persist_[k];
    if (st.fence) {
        SF_SPAN("wait: staging buffer's fence");
        gl::ClientWaitSync(st.fence, GL_SYNC_FLUSH_COMMANDS_BIT, 1'000'000'000ull);
        gl::DeleteSync(st.fence);
        st.fence = nullptr;
    }
    if (!st.buffer) {
        gl::GenBuffers(1, &st.buffer);
        gl::BindBuffer(GL_COPY_READ_BUFFER, st.buffer);
        const GLbitfield flags = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
        gl::BufferStorage(GL_COPY_READ_BUFFER, GLsizeiptr(kCap * sizeof(PackedVertex)), nullptr, flags);
        st.ptr = gl::MapBufferRange(GL_COPY_READ_BUFFER, 0, GLsizeiptr(kCap * sizeof(PackedVertex)), flags);
        gl::BindBuffer(GL_COPY_READ_BUFFER, 0);
        st.cap = st.ptr ? kCap : 0;
    }
    if (!st.ptr) return;
    up.stagingPtr = static_cast<PackedVertex*>(st.ptr);
    up.stagingCap = st.cap;
    up.stagingIndex = k;
}

void Renderer::refineStrokeBoundsInto(uint32_t id, const Mesh& mesh, StrokeUpload& up) {
    up.exact = false;
    up.exactClusters.clear();
    up.exactBounds.clear();
    MeshSlot* found = static_cast<MeshSlot*>(up.slot);
    if (!found || found->id != id) return;
    MeshSlot& s = *found;
    const size_t nc = s.order.clusters().size();
    if (s.fresh || mesh.topologyDirty || s.bounds.size() != nc) return;
    // Those moved before and those this upload moves (the main thread doesn't touch the list while we run).
    up.exactClusters = s.looseClusters;
    up.exactClusters.insert(up.exactClusters.end(), up.movedClusters.begin(), up.movedClusters.end());
    std::sort(up.exactClusters.begin(), up.exactClusters.end());
    up.exactClusters.erase(std::unique(up.exactClusters.begin(), up.exactClusters.end()), up.exactClusters.end());
    while (!up.exactClusters.empty() && up.exactClusters.back() >= nc) up.exactClusters.pop_back();
    up.exactBounds.resize(up.exactClusters.size());
    poolFor(up.exactClusters.size(), [&](size_t i0, size_t i1) {
        for (size_t i = i0; i < i1; ++i) up.exactBounds[i] = clusterBounds(mesh, s.order, up.exactClusters[i]);
    }, 1, 2);
    up.exact = true;
    up.ready = true;
}

void Renderer::refineStrokeBounds(uint32_t id, const Mesh& mesh) {
    MeshSlot* found = nullptr;
    for (MeshSlot& s : slots_)
        if (s.id == id) found = &s;
    if (!found) return;
    // The stroke's last points are on their way in shares, with the exact bounds of all it moved (refineStrokeBoundsInto): the swap sets both. Until then
    // the card draws from the points it has, which the quick bounds are of. (Worked out here once more: 30 to 100 ms of the lift at 28 million triangles.)
    if (spreading() && spread_.up.id == id && spread_.up.exact) return;
    std::fill(found->looseMark.begin(), found->looseMark.end(), 0);
    if (found->looseClusters.empty()) return;
    ++boundsMadeOnMain_;
    MeshSlot& s = *found;
    std::sort(s.looseClusters.begin(), s.looseClusters.end());
    s.looseClusters.erase(std::unique(s.looseClusters.begin(), s.looseClusters.end()), s.looseClusters.end());
    const size_t nc = s.order.clusters().size();
    if (s.fresh || mesh.topologyDirty || s.bounds.size() != nc) { // (a full upload since makes them anyway)
        s.looseClusters.clear();
        return;
    }
    poolFor(s.looseClusters.size(), [&](size_t i0, size_t i1) {
        for (size_t i = i0; i < i1; ++i)
            if (s.looseClusters[i] < nc) s.bounds[s.looseClusters[i]] = clusterBounds(mesh, s.order, s.looseClusters[i]);
    }, 1, 2);
    s.looseClusters.clear();
    s.volume = 0.0;
    s.box = AABB();
    for (const ClusterBounds& b : s.bounds) {
        s.volume += b.volume;
        if (b.radius >= 0.0f) {
            s.box.expand(b.center - glm::vec3(b.radius));
            s.box.expand(b.center + glm::vec3(b.radius));
        }
    }
}

// ---------------------------------------------------------------------------
// Thumbnails (Library / pickers)
// ---------------------------------------------------------------------------

bool Renderer::renderMeshThumbnail(Mesh& mesh, const Camera& camera, int size, const RenderSettings& settings,
                                   std::vector<uint8_t>& rgba, std::string& error) {
    constexpr GLenum kFramebufferBinding = 0x8CA6, kViewport = 0x0BA2;
    GLint fbo = 0, viewport[4] = {};
    gl::GetIntegerv(kFramebufferBinding, &fbo);
    gl::GetIntegerv(kViewport, viewport);

    // A scratch slot outside the Part id range; the scene's draw list is put back afterwards.
    constexpr uint32_t kThumbnailSlot = 0xFFFFFFF0u;
    mesh.topologyDirty = true;
    sync(slot(kThumbnailSlot), mesh);
    std::vector<DrawItem> scene;
    scene.swap(drawList_);
    drawList_.push_back({kThumbnailSlot, true});
    const Aside aside(*this);
    thumbnailPass_ = true;
    const bool ok = renderToImage(camera, size, size, settings, rgba, error);
    thumbnailPass_ = false;
    drawList_.swap(scene);
    for (auto it = slots_.begin(); it != slots_.end(); ++it)
        if (it->id == kThumbnailSlot) {
            freeSlot(*it);
            slots_.erase(it);
            break;
        }

    gl::BindFramebuffer(GL_FRAMEBUFFER, GLuint(fbo));
    gl::Viewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    return ok;
}

bool Renderer::renderPartThumbnail(uint32_t id, float yaw, float pitch, int size, const RenderSettings& settings,
                                      std::vector<uint8_t>& rgba, std::string& error) {
    const MeshSlot* s = nullptr;
    for (const MeshSlot& slot : slots_)
        if (slot.id == id) s = &slot;
    if (!s || s->fresh || s->outOfMemory || (!s->micro && s->drawnTriangles == 0) || !s->box.valid()) return false;
    constexpr GLenum kFramebufferBinding = 0x8CA6, kViewport = 0x0BA2;
    GLint fbo = 0, viewport[4] = {};
    gl::GetIntegerv(kFramebufferBinding, &fbo);
    gl::GetIntegerv(kViewport, viewport);

    Camera camera;
    camera.aspect = 1.0f;
    camera.yaw = glm::radians(yaw);
    camera.pitch = glm::radians(pitch);
    camera.frame(s->box);
    camera.distance *= 0.6f; // (frame leaves room around the model for the view; a thumbnail fills its tile)
    RenderSettings thumb = settings;
    thumb.showMask = thumb.showFaceGroups = thumb.wireframe = false;
    thumb.dimInactive = false;
    constexpr size_t kProxyTriangles = size_t(1) << 20; // a big mesh: its lighter proxy, where current, is plenty at this size
    thumb.motionProxy = s->drawnTriangles >= kProxyTriangles;
    bool flat = false;
    int litsphere = kLitSphereScene;
    for (const DrawItem& item : drawList_)
        if (item.id == id) { // (linked Parts, #94: the first one shown, as App::updatePartThumbnails keys it)
            flat = item.flat;
            litsphere = item.litsphere;
            break;
        }
    std::vector<DrawItem> scene;
    scene.swap(drawList_);
    drawList_.push_back({id, false, flat, litsphere}); // (not active: no ghost, draft or mask on it; its own material)
    const Aside aside(*this); // (what the view drew decides which proxies sync keeps current)
    thumbnailPass_ = true;
    const bool ok = renderToImage(camera, size, size, thumb, rgba, error);
    thumbnailPass_ = false;
    drawList_.swap(scene);

    gl::BindFramebuffer(GL_FRAMEBUFFER, GLuint(fbo));
    gl::Viewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    return ok;
}

uint64_t Renderer::shapeRevision() const {
    uint64_t h = 1469598103934665603ull;
    auto mix = [&h](uint64_t v) { h = (h ^ v) * 1099511628211ull; };
    for (const DrawItem& item : drawList_) {
        mix(item.id);
        if (item.moved) {
            const float* m = &item.model[0][0];
            for (int k = 0; k < 16; ++k) {
                uint32_t u;
                std::memcpy(&u, m + k, sizeof u);
                mix(u);
            }
        }
        for (const MeshSlot& s : slots_)
            if (s.id == item.id) {
                mix(s.fullUploads);
                mix(s.vertexSyncs);
                mix(s.strokesIn);
                mix(uint64_t(s.drawnTriangles));
            }
    }
    return h;
}

bool Renderer::renderSilhouette(const Camera& camera, int width, int height, const RenderSettings& settings,
                                std::vector<uint8_t>& rgba, std::string& error) {
    if (drawList_.empty()) return false;
    constexpr GLenum kFramebufferBinding = 0x8CA6, kViewport = 0x0BA2;
    GLint fbo = 0, viewport[4] = {};
    gl::GetIntegerv(kFramebufferBinding, &fbo);
    gl::GetIntegerv(kViewport, viewport);

    RenderSettings sil = settings;
    sil.showMask = sil.showFaceGroups = sil.wireframe = false;
    sil.dimInactive = false;
    sil.showMesh = true; // (the outline is the mesh's even while the view shows only splats or wireframe)
    size_t triangles = 0;
    for (const MeshSlot& s : slots_)
        for (const DrawItem& item : drawList_)
            if (item.id == s.id) triangles += size_t(s.drawnTriangles);
    constexpr size_t kProxyTriangles = size_t(1) << 20; // a big scene: the lighter proxies, where current, are plenty at this size
    sil.motionProxy = triangles >= kProxyTriangles;
    std::vector<DrawItem> scene = drawList_; // (every visible Part, none active: no ghost, draft or mask)
    for (DrawItem& item : drawList_) item.active = false;
    const Aside aside(*this); // (what the view drew decides which proxies sync keeps current)
    thumbnailPass_ = true; // (transparent background, no grid; the picture's alpha is the coverage)
    const bool ok = renderToImage(camera, width, height, sil, rgba, error);
    thumbnailPass_ = false;
    drawList_.swap(scene);

    gl::BindFramebuffer(GL_FRAMEBUFFER, GLuint(fbo));
    gl::Viewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    return ok;
}

} // namespace sf


