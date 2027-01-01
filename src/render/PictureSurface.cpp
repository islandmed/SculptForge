// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "render/PictureSurface.h"

#include "render/DabShader.h"

#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace sf {

namespace {

constexpr int kMostDabs = 16; // a pass

const char* kFullVS = R"(#version 330 core
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

// The held picture's points: shared by the start and the drawing.
const char* kPointSH = R"(
uniform sampler2D uDepth;
uniform mat4 uBack;  // from the picture's clip space to the mesh's
uniform ivec4 uRect; // the picture within the target
float depthAt(ivec2 p) { return texelFetch(uDepth, uRect.xy + clamp(p, ivec2(0), uRect.zw - 1), 0).r; }
vec3 pointAt(ivec2 p) {
    p = clamp(p, ivec2(0), uRect.zw - 1);
    vec4 q = uBack * vec4((vec2(p) + 0.5) / vec2(uRect.zw) * 2.0 - 1.0, depthAt(p) * 2.0 - 1.0, 1.0);
    return q.xyz / q.w;
}
)";

const char* kNormalSH = R"(
uniform mat4 uSee;     // the mesh to the picture's clip space
uniform vec3 uEye;     // in the mesh's space: where the eye is, or (flat view) the way to it
uniform bool uOrtho;
uniform float uPixel;  // a pixel's width there: at distance 1, or (flat view) anywhere
// The surface's normal at a pixel, from the depths over baselines of 1 to 3, each pair left out across a jump in depth.
vec3 normalAt(ivec2 p) {
    vec3 P = pointAt(p), to = uOrtho ? uEye : normalize(uEye - P), sum = vec3(0.0);
    float jump = uPixel * (uOrtho ? 1.0 : distance(uEye, P)) * 10.0;
    for (int k = 1; k <= 3; ++k) {
        vec3 l = pointAt(p - ivec2(k, 0)), r = pointAt(p + ivec2(k, 0)), d = pointAt(p - ivec2(0, k)), u = pointAt(p + ivec2(0, k));
        float most = jump * float(k);
        if (abs(dot(l - P, to)) > most) l = P;
        if (abs(dot(r - P, to)) > most) r = P;
        if (abs(dot(d - P, to)) > most) d = P;
        if (abs(dot(u - P, to)) > most) u = P;
        sum += cross(r - l, u - d);
    }
    float len = length(sum);
    if (!(len > 0.0)) return to;
    sum /= len;
    return dot(sum, to) < 0.0 ? -sum : sum;
}
// The normal the model was drawn with at the press, where the view was drawn for it (Renderer::drawFacts); else the depths'.
uniform bool uKnown;
uniform highp usampler2D uFacts;
uniform mat3 uFromView; // turns a direction of the view into the mesh's
vec3 firstNormal(ivec2 p) {
    if (!uKnown) return normalAt(p);
    vec2 e = vec2(texelFetch(uFacts, uRect.xy + clamp(p, ivec2(0), uRect.zw - 1), 0).xy) / 65535.0 * 2.0 - 1.0;
    vec3 n = vec3(e, 1.0 - abs(e.x) - abs(e.y));
    float t = max(-n.z, 0.0);
    n.x += n.x >= 0.0 ? -t : t;
    n.y += n.y >= 0.0 ? -t : t;
    return normalize(uFromView * n);
}
)";

const char* kStartFS = R"(
layout(location = 0) out vec4 oPlace;  // in the mesh's space; w: 0 where nothing is, else 1 + how much a dab moves it (1: all, 0: masked)
layout(location = 1) out vec4 oNormal;
void main() {
    ivec2 p = ivec2(gl_FragCoord.xy);
    if (depthAt(p) >= 1.0) {
        oPlace = vec4(0.0);
        oNormal = vec4(0.0);
        return;
    }
    oPlace = vec4(pointAt(p), uKnown ? 2.0 - float(texelFetch(uFacts, uRect.xy + p, 0).z & 255u) / 255.0 : 2.0);
    oNormal = vec4(firstNormal(p), 0.0);
}
)";

// One dab of a row on a picture point (dabNext) that may take less than all of it. `weight`: how much, `lean`: how that grows along the surface
// (core/ScreenSculptLay.cpp, weightLeans). Needs kDabSH.
const char* kHeldSH = R"(
uniform bool uWeights; // some points take less than a whole dab (a mask)
bool dabHeld(inout vec3 at, inout vec3 t1, inout vec3 t2, inout vec3 was, inout vec3 w1, inout vec3 w2, bool after, float weight, vec3 lean, vec3 from, vec3 f1, vec3 f2,
             vec4 a, vec4 b, vec4 c, vec4 d, vec4 e) {
    if (!uWeights) return dabNext(at, t1, t2, was, w1, w2, after, from, f1, f2, a, b, c, d, e);
    vec3 x = at, a1 = t1, a2 = t2;
    if (!dabNext(at, t1, t2, was, w1, w2, after, from, f1, f2, a, b, c, d, e)) return false;
    vec3 by = at - x;
    at = x + by * weight;
    t1 = a1 + (t1 - a1) * weight + by * dot(lean, w1);
    t2 = a2 + (t2 - a2) * weight + by * dot(lean, w2);
    return true;
}
// The steepest plane through the weights around a pixel, as the points lie now: t1 and t2 are the surface's of now. (Where they lay as the stroke began, two pixels
// that a steep wall has pulled apart are next to nothing along it, and the slope came out too great by as much, more with each frame, and with it every step of
// the weights: speckle on the wall at a mask's soft edge.) A mask has 8 bits a point, so where it is soft it
// mostly stands still from one pixel to the next and then jumps: there it takes neighbours 1, 2 and 4 pixels off, on each side until the weight has changed by 4 of
// its steps, and not one farther. (A mask's edge seen at a slant is a few pixels wide: 4 pixels off is past it, and it came out too flat, a light streak.) A
// neighbour 2 or 4 pixels off that has jumped by more than 16 isn't taken: half as far off there were fewer than 4, so it lies beyond a hard edge, not on a
// slope. (With it the pixels beside a mask that isn't blurred tilted as if the edge ran under them: a band in the wrong light, 4 pixels wide.) What
// lies more than 45 degrees out of the surface is of another one, behind a fold or in front, as in keptAlong.
vec3 leanAt(sampler2D places, ivec2 p, vec3 t1, vec3 t2) {
    if (!uWeights) return vec3(0.0);
    vec4 here = texelFetch(places, p, 0);
    float aa = 0.0, ab = 0.0, bb = 0.0, ga = 0.0, gb = 0.0;
    bool any = false;
    vec3 up = cross(t1, t2);
    ivec2 last = textureSize(places, 0) - 1;
    for (int side = 0; side < 4; ++side) {
        ivec2 way = side == 0 ? ivec2(1, 0) : side == 1 ? ivec2(-1, 0) : side == 2 ? ivec2(0, 1) : ivec2(0, -1);
        for (int far = 1; far <= 4; far *= 2) {
            vec4 q = texelFetch(places, clamp(p + way * far, ivec2(0), last), 0);
            vec3 to = q.xyz - here.xyz;
            float off = dot(to, up);
            if (q.w <= 0.0 || off * off > 0.5 * dot(to, to)) break;
            float a = dot(to, t1), b = dot(to, t2), dw = q.w - here.w;
            if (far > 1 && abs(dw) * 255.0 > 16.0) break;
            aa += a * a;
            ab += a * b;
            bb += b * b;
            ga += a * dw;
            gb += b * dw;
            any = any || dw != 0.0;
            if (abs(dw) * 255.0 >= 3.5) break;
        }
    }
    float det = aa * bb - ab * ab;
    if (!any || !(det > 1e-4 * aa * bb)) return vec3(0.0);
    return t1 * ((ga * bb - gb * ab) / det) + t2 * ((gb * aa - ga * ab) / det);
}
// Clay's memory, as the mesh has it (OnMesh::remember): the place where a dab of this stroke first found the point far below its plane, and none for a point
// never found there. The start of the stroke in its place is the same in one pass, but the plane rises with every pass: in ten nearly every start lies far below it.
// Kept in uBegan, w below 0. `x`, x1, x2: the point and its directions as this dab finds them.
void remember(inout bool kept, inout vec3 from, inout vec3 f1, inout vec3 f2, vec3 x, vec3 x1, vec3 x2, vec4 a, vec4 b, vec4 p, vec4 e) {
    if (kept) return;
    from = x;
    f1 = x1;
    f2 = x2;
    vec3 o = x - a.xyz;
    kept = p.w != 0.0 && e.w > 0.0 && e.z != 0.0 && dot(o, o) < a.w * a.w && abs(dot(x - p.xyz, b.xyz)) > 0.6 * a.w; // (0.6: PlaneKernel::kStartDeep)
}
// Two directions on the surface as it is, taken back to the kept places: how the pixels around lay from this one there and lie now. With today's directions in
// their place each frame's error stayed in the normal. Unchanged where the pixels around keep none or are of another surface.
void keptAlong(sampler2D place, sampler2D began, ivec2 p, vec3 t1, vec3 t2, out vec3 f1, out vec3 f2) {
    f1 = t1;
    f2 = t2;
    vec3 here = texelFetch(place, p, 0).xyz, was = texelFetch(began, p, 0).xyz, n = cross(t1, t2), wa = vec3(0.0), wb = vec3(0.0);
    float aa = 0.0, ab = 0.0, bb = 0.0;
    for (int k = 0; k < 4; ++k) {
        ivec2 at = clamp(p + (k == 0 ? ivec2(1, 0) : k == 1 ? ivec2(-1, 0) : k == 2 ? ivec2(0, 1) : ivec2(0, -1)), ivec2(0), textureSize(place, 0) - 1);
        vec4 q = texelFetch(began, at, 0);
        if (q.w >= 0.0) continue;
        vec3 now = texelFetch(place, at, 0).xyz - here, then = q.xyz - was;
        float a = dot(now, t1), b = dot(now, t2), off = dot(now, n), along = a * a + b * b;
        if (!(along > 0.0) || off * off > along || dot(then, then) > 64.0 * along) continue; // (a step in depth, now or then)
        float w = 1.0 / along;
        aa += w * a * a;
        ab += w * a * b;
        bb += w * b * b;
        wa += w * a * then;
        wb += w * b * then;
    }
    float det = aa * bb - ab * ab;
    if (!(det > 1e-3 * (aa + bb) * (aa + bb))) return;
    f1 = (wa * bb - wb * ab) / det;
    f2 = (wb * aa - wa * ab) / det;
}
void across(vec3 n, out vec3 t1, out vec3 t2) {
    t1 = normalize(abs(n.x) < 0.9 ? cross(n, vec3(1.0, 0.0, 0.0)) : cross(n, vec3(0.0, 1.0, 0.0)));
    t2 = cross(n, t1);
}
)";

// A pixel's point and normal with the begun dab over them, which is never kept.
const char* kShownSH = R"(
uniform sampler2D uPlace, uNormal, uBegan;
uniform int uShown;    // it, and its image
uniform vec4 uShow[10];
void shownAt(ivec2 p, out vec4 place, out vec3 n) {
    place = texelFetch(uPlace, p, 0);
    n = texelFetch(uNormal, p, 0).xyz;
    if (uShown == 0 || place.w <= 1.0) return;
    vec3 at = place.xyz, t1, t2;
    across(n, t1, t2);
    vec4 began = texelFetch(uBegan, p, 0);
    vec3 from = began.xyz, lean = leanAt(uPlace, p, t1, t2), f1 = t1, f2 = t2, was = at, w1 = t1, w2 = t2;
    bool moved = false, kept = began.w < 0.0;
    if (kept) keptAlong(uPlace, uBegan, p, t1, t2, f1, f2);
    for (int k = 0; k < uShown; ++k) {
        bool after = k > 0 && uShow[5 * k + 4].y >= 8.0;
        remember(kept, from, f1, f2, after ? was : at, after ? w1 : t1, after ? w2 : t2, uShow[5 * k], uShow[5 * k + 1], uShow[5 * k + 2], uShow[5 * k + 4]);
        if (dabHeld(at, t1, t2, was, w1, w2, k > 0, place.w - 1.0, lean, from, f1, f2, uShow[5 * k], uShow[5 * k + 1], uShow[5 * k + 2], uShow[5 * k + 3], uShow[5 * k + 4])) moved = true;
    }
    if (!moved) return;
    place.xyz = at;
    vec3 now = cross(t1, t2);
    float len = length(now);
    if (len > 1e-10) n = now / len;
}
)";

const char* kDabFS = R"(
uniform sampler2D uPlace, uNormal, uBegan; // uBegan: the places as this stroke began, or the kept ones (remember)
uniform ivec2 uFrom; // the box's corner
uniform int uCount;
uniform vec4 uDabs[80]; // five a dab
uniform ivec4 uSkip;    // x0, y0, x1, y1: the other box, which has had its turn
layout(location = 0) out vec4 oPlace;
layout(location = 1) out vec4 oNormal;
layout(location = 2) out vec4 oBegan; // (drawn for Clay alone)
void main() {
    ivec2 p = ivec2(gl_FragCoord.xy) + uFrom;
    oBegan = texelFetch(uBegan, p, 0);
    oPlace = texelFetch(uPlace, p, 0);
    oNormal = texelFetch(uNormal, p, 0);
    if (oPlace.w <= 1.0 || (all(greaterThanEqual(p, uSkip.xy)) && all(lessThan(p, uSkip.zw)))) return;
    vec3 at = oPlace.xyz, t1, t2;
    across(oNormal.xyz, t1, t2);
    vec3 from = oBegan.xyz, f1 = t1, f2 = t2, lean = leanAt(uPlace, p, t1, t2), was = at, w1 = t1, w2 = t2;
    bool moved = false, before = oBegan.w < 0.0, kept = before;
    if (kept) keptAlong(uPlace, uBegan, p, t1, t2, f1, f2);
    for (int k = 0; k < uCount; ++k) {
        bool after = k > 0 && uDabs[5 * k + 4].y >= 8.0; // (an image goes from where its own dab went from: dabNext)
        remember(kept, from, f1, f2, after ? was : at, after ? w1 : t1, after ? w2 : t2, uDabs[5 * k], uDabs[5 * k + 1], uDabs[5 * k + 2], uDabs[5 * k + 4]);
        if (dabHeld(at, t1, t2, was, w1, w2, k > 0, oPlace.w - 1.0, lean, from, f1, f2, uDabs[5 * k], uDabs[5 * k + 1], uDabs[5 * k + 2], uDabs[5 * k + 3], uDabs[5 * k + 4])) moved = true;
    }
    if (kept && !before) oBegan = vec4(from, -oBegan.w);
    if (!moved) return;
    oPlace.xyz = at;
    vec3 now = cross(t1, t2);
    float len = length(now);
    if (len > 1e-10) oNormal.xyz = now / len;
}
)";

// Two triangles between four pixels' points, or (uPoints) each point alone, for one beside a step in depth.
const char* kDrawVS = R"(
uniform mat4 uSee;
uniform vec3 uEye;
uniform bool uOrtho, uPoints;
uniform float uPixel, uStep; // uStep: pixels of depth between neighbours that aren't one surface any more
uniform ivec3 uCells; // the first cell, cells a row
out vec2 vFrom;       // the pixel its point came from
void main() {
    int cell = uPoints ? gl_VertexID : gl_VertexID / 6, corner = uPoints ? 0 : gl_VertexID - cell * 6;
    ivec2 at = uCells.xy + ivec2(cell % uCells.z, cell / uCells.z);
    // The first triangle: corners 0, 1, 2; the second: 1, 3, 2 (0: here, 1: beside, 2: above, 3: both). Where 1 or 2 shows nothing the other two: 0, 3, 2 and 0, 1, 3.
    ivec3 three = corner < 3 ? ivec3(0, 1, 2) : ivec3(1, 3, 2);
    if (!uPoints && (depthAt(at + ivec2(1, 0)) >= 1.0 || depthAt(at + ivec2(0, 1)) >= 1.0)) three = corner < 3 ? ivec3(0, 3, 2) : ivec3(0, 1, 3);
    int which = uPoints ? 0 : three[corner % 3];
    ivec2 p = at + ivec2(which & 1, which >> 1);
    vFrom = vec2(p);
    vec4 here;
    vec3 n;
    shownAt(p, here, n);
    bool drawn = here.w > 0.0;
    if (drawn && !uPoints) { // (nobody has seen what lies between the two sides of a step that was there at the press: core/ScreenSculptMirror.cpp, kStep times the diagonal)
        float near = 1e30, far = -1e30;
        for (int k = 0; k < 3; ++k) {
            ivec2 q = at + ivec2(three[k] & 1, three[k] >> 1);
            if (depthAt(q) >= 1.0) drawn = false;
            vec3 P = pointAt(q);
            float d = uOrtho ? -dot(P, uEye) : log(distance(P, uEye));
            near = min(near, d);
            far = max(far, d);
        }
        if (far - near > uPixel * uStep) drawn = false;
    }
    gl_Position = drawn ? uSee * vec4(here.xyz, 1.0) : vec4(2.0, 2.0, 2.0, 1.0);
    if (uPoints && drawn) gl_Position.z = mix(gl_Position.w, gl_Position.z, 2e-4); // (behind every triangle: a point is drawn at its pixel's middle, on a steep side it would stand in front)
    gl_PointSize = 1.0;
}
)";

const char* kValuesSH = R"(
#define PICTURE_VALUES
uniform sampler2D uTint;
uniform bool uPixelColour, uPixelSurface;
void pictureValues(ivec2 p, inout vec3 colour, inout float rough, inout float metal, inout float curvature) {
    if (!uKnown) return;
    vec4 tint = texelFetch(uTint, uRect.xy + p, 0);
    curvature = tint.a;
    if (uPixelColour) colour = tint.rgb;
    if (uPixelSurface) {
        uint w = texelFetch(uFacts, uRect.xy + p, 0).w;
        rough = float(w & 255u) / 255.0;
        metal = float(w >> 8) / 255.0;
    }
}
)";

const char* kDrawFS = R"(
uniform sampler2D uColor;
uniform mat3 uToView;
uniform vec2 uProjScale;
uniform bool uUnlit;
uniform bool uOthers; // other Parts are shown: uBehind, uBehindDepth is the view without this surface
uniform sampler2D uBehind, uBehindDepth;
uniform float uStep;
in vec2 vFrom;
out vec4 fragColor;
// The way to pixel `at` in the view, as the mesh shader's viewRay.
vec3 rayAt(vec2 at) {
    vec2 a = at / vec2(uRect.zw) * 2.0 - 1.0;
    return uOrtho ? vec3(0.0, 0.0, 1.0) : normalize(vec3(-a / uProjScale, 1.0));
}
// Pixel q's held colour c in the light of here and now (unlit: as it is).
vec3 litAnew(vec3 c, ivec2 q, vec3 n, vec3 v) { return uUnlit ? c : reshaded(c, q, normalize(uToView * firstNormal(q)), rayAt(vec2(q) + 0.5), n, v); }
float farAt(ivec2 q) { vec3 P = pointAt(q); return uOrtho ? -dot(P, uEye) : log(distance(P, uEye)); }
// Between the pixels: the held colour of the four around where this spot came from, each lit anew by itself (its colour and material are its own). The nearest alone
// had an edge of paint a pixel off while it moved. Only where they differ: elsewhere, and on whatever has not moved, the nearest as it is.
bool between(ivec2 p, vec3 c, vec3 n, vec3 v, out vec3 mixed) {
    vec2 off = vFrom - vec2(p);
    if (max(abs(off.x), abs(off.y)) < 0.02) return false;
    ivec2 to = ivec2(off.x < 0.0 ? -1 : 1, off.y < 0.0 ? -1 : 1);
    off = abs(off);
    ivec2 q[3];
    q[0] = p + ivec2(to.x, 0);
    q[1] = p + ivec2(0, to.y);
    q[2] = p + to;
    vec3 colours[3];
    float w[3], differ = 0.0;
    w[0] = off.x * (1.0 - off.y);
    w[1] = off.y * (1.0 - off.x);
    w[2] = off.x * off.y;
    for (int k = 0; k < 3; ++k) {
        colours[k] = c;
        if (w[k] < 0.004 || any(lessThan(q[k], ivec2(0))) || any(greaterThanEqual(q[k], uRect.zw))) { w[k] = 0.0; continue; }
        colours[k] = texelFetch(uColor, uRect.xy + q[k], 0).rgb;
        vec3 d = abs(colours[k] - c);
        differ = max(differ, max(d.x, max(d.y, d.z)));
    }
    if (differ < 0.03) return false;
    float here = farAt(p), all = (1.0 - off.x) * (1.0 - off.y);
    mixed = all * litAnew(c, p, n, v);
    for (int k = 0; k < 3; ++k) {
        if (w[k] <= 0.0) continue;
        float depth = depthAt(q[k]);
        // (another surface, or another Part in front of it at the press: that colour isn't this one's)
        if (depth >= 1.0 || abs(farAt(q[k]) - here) > uPixel * uStep || (uOthers && texelFetch(uBehindDepth, uRect.xy + q[k], 0).r < depth)) continue;
        mixed += w[k] * litAnew(colours[k], q[k], n, v);
        all += w[k];
    }
    mixed /= all;
    return true;
}
#ifdef PULLED
// How far the strokes have pulled this cell apart, 0 (up to 3 pixels: as before to the bit) to 1 (12 and more); x, y: vFrom's steps to the pixels beside this one.
float pulled(vec2 x, vec2 y) {
    float a = dot(x, x), d = dot(y, y), b = dot(x, y), turn = x.x * y.y - x.y * y.x;
    if (!(turn > 1e-9)) return 0.0; // (a point alone; a cell folded over, seen from behind)
    return smoothstep(3.0, 12.0, sqrt(0.5 * (a + d + sqrt((a - d) * (a - d) + 4.0 * b * b))) / turn);
}
vec3 placeOf(vec2 pixel, float depth) {
    vec4 q = uBack * vec4((pixel - vec2(uRect.xy)) / vec2(uRect.zw) * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    return q.xyz / q.w;
}
// The way its triangle faces, from how its depth changes to the pixels beside. The nearest pixel alone gives both ends' halves one facing and one colour each: a wall at
// a mask's hard edge, one cell pulled over 70 pixels, had a tooth for every step of that edge. The mesh's own points there face as the wall does too: it is by far the
// largest face round them.
vec3 facingOf(vec2 slope, vec3 n) {
    vec3 at = placeOf(gl_FragCoord.xy, gl_FragCoord.z);
    vec3 side = cross(placeOf(gl_FragCoord.xy + vec2(1.0, 0.0), gl_FragCoord.z + slope.x) - at, placeOf(gl_FragCoord.xy + vec2(0.0, 1.0), gl_FragCoord.z + slope.y) - at);
    float len = length(side);
    if (!(len > 0.0)) return n;
    return dot(side, uOrtho ? uEye : uEye - at) < 0.0 ? -side / len : side / len;
}
// The held colours of the cell's corners, mixed from end to end as the mesh shader would: in linear light, the mask's tint eased (maskTint). They are lit anew as one, by the
// light of the nearest: neighbours at the press, they had nearly the same. (Each in its own light is four times the shader, and that alone cost every pixel, pulled apart or not.)
vec3 alongCell(ivec2 p, vec3 c) {
    ivec2 at = clamp(ivec2(floor(vFrom)), ivec2(0), uRect.zw - 2);
    vec2 to = clamp(vFrom - vec2(at), 0.0, 1.0);
    float here = farAt(p), all = 0.0, least = 1.0, most = 0.0, mean = 0.0, f = 0.0, g = 0.0;
    vec4 held = vec4(0.0), w = vec4(0.0);
    vec3 lit[4], free = vec3(0.0), kept = vec3(0.0), mixed = vec3(0.0);
    for (int k = 0; k < 4; ++k) {
        ivec2 off = ivec2(k & 1, k >> 1), q = at + off;
        float depth = depthAt(q), much = (off.x == 1 ? to.x : 1.0 - to.x) * (off.y == 1 ? to.y : 1.0 - to.y);
        lit[k] = vec3(0.0);
        if (q != p && (much < 0.004 || depth >= 1.0 || abs(farAt(q) - here) > uPixel * uStep || (uOthers && texelFetch(uBehindDepth, uRect.xy + q, 0).r < depth))) continue;
        w[k] = max(much, 0.004), all += w[k];
        lit[k] = pow(texelFetch(uColor, uRect.xy + q, 0).rgb, vec3(2.2)), mixed += w[k] * lit[k];
        held[k] = clamp(2.0 - texelFetch(uPlace, q, 0).w, 0.0, 1.0);
        least = min(least, held[k]), most = max(most, held[k]), mean += w[k] * held[k];
    }
    if (all <= 0.0) return c;
    mixed /= all;
    if (most - least > 0.01) {
        for (int k = 0; k < 4; ++k) {
            float t = (held[k] - least) / (most - least);
            free += w[k] * (1.0 - t) * lit[k], f += w[k] * (1.0 - t);
            kept += w[k] * t * lit[k], g += w[k] * t;
        }
        float from = smoothstep(0.0, 1.0, least), till = smoothstep(0.0, 1.0, most), t = (smoothstep(0.0, 1.0, mean / all) - from) / max(till - from, 1e-4);
        if (f > 0.0 && g > 0.0) mixed = mix(free / f, kept / g, t);
    }
    return pow(mixed, vec3(1.0 / 2.2));
}
#endif
void main() {
    ivec2 p = clamp(ivec2(floor(vFrom + 0.5)), ivec2(0), uRect.zw - 1);
#ifdef PULLED
    float by = pulled(dFdx(vFrom), dFdy(vFrom)); // (before anything returns: they ask the pixels beside this one)
    vec2 slope = vec2(dFdx(gl_FragCoord.z), dFdy(gl_FragCoord.z));
#else
    const float by = 0.0;
#endif
    vec4 c = texelFetch(uColor, uRect.xy + p, 0);
    vec4 here;
    vec3 n;
    shownAt(p, here, n);
    bool covered = false; // at the press another Part was in front here: the held colour is that one's
    if (uOthers) {
        covered = texelFetch(uBehindDepth, uRect.xy + p, 0).r < depthAt(p);
        // Before it moves a point stays in front or behind as it was held (its own depth and the others' are not of the same spot in the pixel).
        vec3 began = pointAt(p);
        bool still = distance(here.xyz, began) < 0.02 * uPixel * (uOrtho ? 1.0 : distance(uEye, began));
        vec4 q = uSee * vec4(here.xyz, 1.0); // (not gl_FragCoord.z: a point alone is drawn behind everything)
        ivec2 at = ivec2(gl_FragCoord.xy);
        float other = texelFetch(uBehindDepth, at, 0).r;
        if (still ? covered : q.z / q.w * 0.5 + 0.5 > other) { // behind another Part: that one, from the held picture where it was in front already
            fragColor = vec4((other < texelFetch(uDepth, at, 0).r ? texelFetch(uColor, at, 0) : texelFetch(uBehind, at, 0)).rgb, 1.0);
            return;
        }
    }
    vec3 colour = uShadeColour;
    float rough = uMaterial.x, metal = uMaterial.y, curvature = 0.0;
    if (covered) { // (nobody has seen it: lit from what it is; a covered pixel's facts are the surface's own)
        pictureValues(p, colour, rough, metal, curvature);
        colour = texelFetch(uTint, uRect.xy + p, 0).rgb;
    }
    vec3 v = rayAt(gl_FragCoord.xy - vec2(uRect.xy)), between4;
    if (uUnlit && covered) {
        fragColor = vec4(pow(colour, vec3(1.0 / 2.2)), 1.0);
        return;
    }
    if (covered) fragColor = vec4(pow(shaded(colour, rough, metal, curvature, normalize(uToView * n), v), vec3(1.0 / 2.2)), 1.0);
    else if (by <= 0.0 && between(p, c.rgb, normalize(uToView * n), v, between4)) fragColor = vec4(between4, 1.0);
    else {
#ifdef PULLED
        if (by > 0.0) c.rgb = alongCell(p, c.rgb), n = normalize(n), n = mix(n, facingOf(slope, n), by);
#endif
        fragColor = vec4(litAnew(c.rgb, p, normalize(uToView * n), v), 1.0);
    }
}
)";

constexpr GLenum kRgba16F = 0x881A, kHalfFloat = 0x140B, kDepth24 = 0x81A6, kColor1 = GL_COLOR_ATTACHMENT0 + 1, kProgramPointSize = 0x8642;

// Onto what the target shows: where nothing is known (a pixel the surface has left) that stays.
const char* kCopyFS = R"(#version 330 core
uniform sampler2D uColor;
out vec4 fragColor;
void main() {
    fragColor = texelFetch(uColor, ivec2(gl_FragCoord.xy), 0);
    if (fragColor.a < 0.5) discard;
}
)";

void bindTexture(int unit, GLuint id) {
    gl::ActiveTexture(GL_TEXTURE0 + GLenum(unit));
    gl::BindTexture(GL_TEXTURE_2D, id);
}

} // namespace

void PictureSurface::release() {
    for (ProgramMaking& m : making_) dropProgram(m);
    for (GLuint* p : {&start_, &dab_, &draw_, &copy_, &drawPulled_})
        if (*p) gl::DeleteProgram(*p), *p = 0;
    if (vao_) gl::DeleteVertexArrays(1, &vao_), vao_ = 0;
    forget();
}

void PictureSurface::forget() {
    for (Texture* t : {&place_, &normal_, &began_, &toPlace_, &toNormal_, &toBegan_, &out_}) {
        if (t->id) gl::DeleteTextures(1, &t->id);
        if (t->fbo) gl::DeleteFramebuffers(1, &t->fbo);
        *t = {};
    }
    for (GLuint* f : {&moveFbo_, &scratchFbo_})
        if (*f) gl::DeleteFramebuffers(1, f), *f = 0;
    if (outDepth_) gl::DeleteTextures(1, &outDepth_), outDepth_ = 0;
    held_ = {}, moved_[0] = moved_[1] = drawn_[0] = drawn_[1] = fresh_[0] = fresh_[1] = kept_[0] = kept_[1] = begun_[0] = begun_[1] = {}, shown_ = around_ = 0, whole_ = true, pieces_ = 0;
}

size_t PictureSurface::bytes() const {
    size_t all = 0;
    for (const Texture* t : {&place_, &normal_, &began_, &toPlace_, &toNormal_, &toBegan_, &out_})
        if (t->id) all += size_t(t->w) * size_t(t->h) * size_t(t->each + (t == &out_ ? 4 : 0)); // (with its depth)
    return all;
}

bool PictureSurface::make(Texture& t, GLenum format, int w, int h) {
    if (t.id && t.w == w && t.h == h) return true;
    if (!t.id) gl::GenTextures(1, &t.id), gl::GenFramebuffers(1, &t.fbo);
    gl::BindTexture(GL_TEXTURE_2D, t.id);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(format), w, h, 0, GL_RGBA, format == GL_RGBA32F ? GL_FLOAT : format == kRgba16F ? kHalfFloat : GL_UNSIGNED_BYTE, nullptr);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_NEAREST));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_NEAREST));
    gl::BindTexture(GL_TEXTURE_2D, 0);
    gl::BindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.id, 0);
    t.w = w, t.h = h, t.each = format == GL_RGBA32F ? 16 : format == kRgba16F ? 8 : 4;
    return gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

void PictureSurface::hand() {
    for (int k = 0; k < kPrograms; ++k) handOne(k);
}

void PictureSurface::handOne(int which) {
    if ((vao_ && which < kPrograms) || making_[which].program) return;
    const std::string head = "#version 330 core\n", fs = head + kPointSH;
    const auto give = [&](int k, GLuint made, const std::string& v, const std::string& f) { if (k == which && !made) making_[k] = handProgram(v.c_str(), f.c_str()); };
    give(0, start_, kFullVS, fs + kNormalSH + kStartFS);
    give(1, dab_, kFullVS, head + kDabSH + kHeldSH + kDabFS);
    give(2, draw_, fs + kDabSH + kHeldSH + kShownSH + kDrawVS, fs + kNormalSH + kDabSH + kHeldSH + kShownSH + kValuesSH + kPictureShadeSH + kDrawFS);
    // (one of its own: only where something is masked do strokes pull a cell so far apart that it shows, and in the one above its code would cost every pixel)
    give(kPrograms, drawPulled_, fs + kDabSH + kHeldSH + kShownSH + kDrawVS, head + "#define PULLED\n" + kPointSH + kNormalSH + kDabSH + kHeldSH + kShownSH + kValuesSH + kPictureShadeSH + kDrawFS);
    give(3, copy_, kFullVS, kCopyFS);
}

bool PictureSurface::handed() const { return std::all_of(making_, making_ + kPrograms, programDone); }

void PictureSurface::handMasked() {
    if (!failed_ && !maskedFailed_) handOne(kPrograms);
}

void PictureSurface::linkMasked(const Look& look) {
    if (failed_ || maskedFailed_ || drawPulled_) return;
    handOne(kPrograms);
    std::string error;
    drawPulled_ = takeProgram(making_[kPrograms], error);
    maskedFailed_ = !drawPulled_; // (the picture goes on without it)
    if (drawPulled_) rehearse(look, true);
}

bool PictureSurface::nextProgram() {
    std::string error;
    int k = 0;
    for (GLuint* p : {&start_, &dab_, &draw_, &copy_}) {
        handOne(k);
        if (!*p) return (*p = takeProgram(making_[k], error)) != 0;
        ++k;
    }
    if (!vao_) gl::GenVertexArrays(1, &vao_);
    return true;
}

bool PictureSurface::programs() {
    while (!vao_)
        if (!nextProgram()) return false;
    return true;
}

bool PictureSurface::makeOut(int w, int h) {
    if (!make(out_, GL_RGBA8, w, h)) return false;
    if (!outDepth_) gl::GenTextures(1, &outDepth_);
    gl::BindTexture(GL_TEXTURE_2D, outDepth_);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(kDepth24), w, h, 0, 0x1902, GL_UNSIGNED_INT, nullptr);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_NEAREST));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_NEAREST));
    gl::BindTexture(GL_TEXTURE_2D, 0);
    gl::BindFramebuffer(GL_FRAMEBUFFER, out_.fbo);
    gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, outDepth_, 0);
    whole_ = true;
    return gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

bool PictureSurface::atHand(const glm::ivec2& view, const glm::ivec2& picture) {
    if (failed_ || picture.x <= 1 || picture.y <= 1) return true;
    if (!vao_) return failed_ = !nextProgram();
    const auto cleared = [](GLbitfield what) { // (a driver takes the memory at the first use, not at the asking)
        gl::Disable(GL_SCISSOR_TEST);
        gl::ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        gl::DepthMask(GL_TRUE);
        gl::ClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        gl::Clear(what);
        gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    };
    for (const auto& [t, format] : {std::pair{&place_, GLenum(GL_RGBA32F)}, std::pair{&normal_, kRgba16F}, std::pair{&began_, GLenum(GL_RGBA32F)}}) {
        if (t->id && t->w == picture.x && t->h == picture.y) continue;
        failed_ = !make(*t, format, picture.x, picture.y);
        cleared(GL_COLOR_BUFFER_BIT);
        return failed_;
    }
    if (out_.id && out_.w == view.x && out_.h == view.y) return true;
    failed_ = !makeOut(view.x, view.y);
    cleared(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    return failed_;
}

void PictureSurface::rehearse(const Look& look, bool masked) {
    if (failed_ || (held_.depth && pieces_ == 0)) return; // (only begun ahead: that is done again after)
    constexpr int kSide = 16;
    GLuint textures[4] = {}, buffer = 0, target = 0; // colour, depth, facts, tint
    gl::ActiveTexture(GL_TEXTURE0);
    gl::GenTextures(4, textures);
    const auto texture = [&](int k, GLenum format, GLenum from, GLenum type, const void* pixels) {
        gl::BindTexture(GL_TEXTURE_2D, textures[k]);
        gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(format), kSide, kSide, 0, from, type, pixels);
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_NEAREST));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_NEAREST));
    };
    const std::vector<float> half(size_t(kSide * kSide), 0.5f);
    texture(0, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    texture(1, kDepth24, 0x1902 /* GL_DEPTH_COMPONENT */, GL_FLOAT, half.data());
    texture(2, 0x8D76 /* GL_RGBA16UI */, 0x8D99 /* GL_RGBA_INTEGER */, 0x1403 /* GL_UNSIGNED_SHORT */, nullptr);
    texture(3, kRgba16F, GL_RGBA, kHalfFloat, nullptr);
    gl::BindTexture(GL_TEXTURE_2D, 0);
    gl::GenRenderbuffers(1, &buffer);
    gl::BindRenderbuffer(GL_RENDERBUFFER, buffer);
    gl::RenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, kSide, kSide);
    gl::GenFramebuffers(1, &target);
    gl::BindFramebuffer(GL_FRAMEBUFFER, target);
    gl::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, buffer);
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    Held h;
    h.color = textures[0], h.depth = textures[1], h.facts = textures[2], h.tint = textures[3];
    h.width = h.height = kSide, h.rect = {0, 0, kSide, kSide};
    h.proj[2][3] = -1.0f, h.proj[3][3] = 0.0f, h.proj[2][2] = -1.0f, h.proj[3][2] = -0.1f; // (a perspective, near .05)
    h.weights = masked;
    if (begin(h)) {
        stroke();
        const std::array<glm::vec4, 5> dab{glm::vec4(0.0f, 0.0f, -0.1f, 1.0f), glm::vec4(0.0f, 0.0f, 1.0f, 0.5f), glm::vec4(0.0f, 0.0f, -0.1f, 1.0f), glm::vec4(0.0f), glm::vec4(0.0f)};
        News n;
        n.dabs = std::span(&dab, 1), n.boxes[0] = {0, 0, kSide, kSide};
        dabs(n);
        draw(target, look);
    }
    forget();
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    gl::ActiveTexture(GL_TEXTURE0);
    gl::DeleteFramebuffers(1, &target);
    gl::DeleteRenderbuffers(1, &buffer);
    gl::DeleteTextures(4, textures);
}

namespace {

void copyBox(GLuint from, GLuint to, const PictureSurface::Box& b) {
    gl::BindFramebuffer(GL_READ_FRAMEBUFFER, from);
    gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, to);
    gl::BlitFramebuffer(b.x0, b.y0, b.x1, b.y1, b.x0, b.y0, b.x1, b.y1, GL_COLOR_BUFFER_BIT, GL_NEAREST);
}

// `b` with `more` pixels around it, within w x h; and two boxes as one.
PictureSurface::Box wider(const PictureSurface::Box& b, int more, int w, int h) {
    if (b.empty()) return {};
    return {std::max(b.x0 - more, 0), std::max(b.y0 - more, 0), std::min(b.x1 + more, w), std::min(b.y1 + more, h)};
}
PictureSurface::Box both(const PictureSurface::Box& a, const PictureSurface::Box& b) {
    if (a.empty() || b.empty()) return a.empty() ? b : a;
    return {std::min(a.x0, b.x0), std::min(a.y0, b.y0), std::max(a.x1, b.x1), std::max(a.y1, b.y1)};
}
bool meet(const PictureSurface::Box& a, const PictureSurface::Box& b) { return !a.empty() && !b.empty() && a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1; }

// What kPointSH and kNormalSH read.
void setView(GLuint prog, const PictureSurface::Held& h) {
    const auto at = [&](const char* name) { return gl::GetUniformLocation(prog, name); };
    const glm::mat4 see = h.proj * h.view, back = glm::inverse(see), eye = glm::inverse(h.view);
    const bool ortho = h.proj[3][3] == 1.0f;
    gl::Uniform1i(at("uDepth"), 0);
    gl::Uniform4i(at("uRect"), h.rect.x, h.rect.y, h.rect.z, h.rect.w);
    gl::UniformMatrix4fv(at("uBack"), 1, GL_FALSE, glm::value_ptr(back));
    gl::UniformMatrix4fv(at("uSee"), 1, GL_FALSE, glm::value_ptr(see));
    gl::Uniform3fv(at("uEye"), 1, glm::value_ptr(ortho ? glm::normalize(glm::vec3(eye[2])) : glm::vec3(eye[3])));
    gl::Uniform1i(at("uOrtho"), ortho ? 1 : 0);
    gl::Uniform1f(at("uPixel"), 2.0f / (h.proj[1][1] * float(h.rect.w)) * (ortho ? glm::length(glm::vec3(eye[2])) : 1.0f));
    gl::Uniform1i(at("uKnown"), h.facts ? 1 : 0);
    gl::Uniform1i(at("uFacts"), 6);
    gl::UniformMatrix3fv(at("uFromView"), 1, GL_FALSE, glm::value_ptr(glm::transpose(glm::mat3(h.view)))); // (a view only turns and moves)
    bindTexture(6, h.facts);
    bindTexture(0, h.depth);
}

} // namespace

// begin() in pieces of about a millisecond or less: at the pen's side one a frame, before the press (beginAhead).
bool PictureSurface::beginPiece(const Held& held) {
    const int w = held.rect.z, h = held.rect.w;
    gl::ActiveTexture(GL_TEXTURE0);
    if (pieces_ == 0) {
        moved_[0] = moved_[1] = drawn_[0] = drawn_[1] = fresh_[0] = fresh_[1] = kept_[0] = kept_[1] = begun_[0] = begun_[1] = {}, shown_ = around_ = 0, whole_ = true, frames_ = wholes_ = 0;
        if (failed_ || w <= 1 || h <= 1) return false;
        bool whole = programs() && make(place_, GL_RGBA32F, w, h) && make(normal_, kRgba16F, w, h) && make(began_, GL_RGBA32F, w, h);
        if (whole) {
            held_ = held;
            if (!moveFbo_) gl::GenFramebuffers(1, &moveFbo_);
            const GLenum both[2] = {GL_COLOR_ATTACHMENT0, kColor1};
            gl::BindFramebuffer(GL_FRAMEBUFFER, moveFbo_);
            gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, place_.id, 0);
            gl::FramebufferTexture2D(GL_FRAMEBUFFER, kColor1, GL_TEXTURE_2D, normal_.id, 0);
            gl::DrawBuffers(2, both);
            whole = gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        }
        gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
        failed_ = !whole;
        return whole;
    }
    if (pieces_ == 1) {
        gl::BindFramebuffer(GL_FRAMEBUFFER, moveFbo_);
        gl::Disable(GL_SCISSOR_TEST);
        gl::Disable(GL_DEPTH_TEST);
        gl::Disable(GL_BLEND);
        gl::ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        gl::Viewport(0, 0, w, h);
        gl::UseProgram(start_);
        setView(start_, held_);
        gl::BindVertexArray(vao_);
        gl::DrawArrays(GL_TRIANGLES, 0, 3);
        gl::BindVertexArray(0);
        gl::UseProgram(0);
        gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
        return true;
    }
    gl::Disable(GL_SCISSOR_TEST);
    copyBox(place_.fbo, began_.fbo, {0, 0, w, h});
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    return gl::GetError() == GL_NO_ERROR;
}

bool PictureSurface::beginAhead(const Held& held, int side) {
    if (failed_) return true;
    if (pieces_ != 0 && !(held == held_)) pieces_ = 0;
    if (pieces_ < kPieces) {
        pieces_ = beginPiece(held) ? pieces_ + 1 : 0;
        return pieces_ == 0; // (not to be had: the press finds that out by itself)
    }
    side = std::min(side, std::max(held.rect.z, held.rect.w));
    if (side <= 0 || (toPlace_.w >= side && toPlace_.h >= side)) return true;
    if (!room(side, side)) return failed_ = true;
    gl::BindFramebuffer(GL_FRAMEBUFFER, scratchFbo_); // (the memory is taken at the first use)
    gl::Disable(GL_SCISSOR_TEST);
    gl::ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl::ClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    gl::Clear(GL_COLOR_BUFFER_BIT);
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    return false;
}

std::vector<float> PictureSurface::begunWith() const {
    const size_t n = size_t(place_.w) * size_t(place_.h) * 4;
    std::vector<float> all(3 * n);
    size_t k = 0;
    gl::PixelStorei(GL_PACK_ALIGNMENT, 4);
    for (const Texture* t : {&place_, &normal_, &began_}) {
        gl::BindFramebuffer(GL_READ_FRAMEBUFFER, t->fbo);
        gl::ReadPixels(0, 0, t->w, t->h, GL_RGBA, GL_FLOAT, all.data() + n * k++);
    }
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    return all;
}

bool PictureSurface::begin(const Held& held) {
    if (pieces_ != 0 && !(held == held_)) pieces_ = 0;
    bool whole = true;
    while (whole && pieces_ < kPieces) whole = beginPiece(held), ++pieces_;
    pieces_ = 0; // (used: the next one is begun anew)
    return whole && !failed_;
}

void PictureSurface::stroke() {
    shown_ = 0;
    for (int k = 0; k < 2; ++k) fresh_[k] = both(fresh_[k], begun_[k]), begun_[k] = {};
    if (failed_ || !held_.depth) return;
    gl::Disable(GL_SCISSOR_TEST);
    for (const Box& b : moved_)
        if (!b.empty()) copyBox(place_.fbo, began_.fbo, b);
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
}

void PictureSurface::dabs(const News& news) {
    if (failed_ || !held_.depth) return;
    const int around = int(std::ceil(std::max(news.aside, 0.0f))) + 1;
    shown_ = int(std::min(news.showing.size(), show_.size()));
    std::copy_n(news.showing.begin(), shown_, show_.begin());
    around_ = std::max(around_, around);
    for (int k = 0; k < 2; ++k) {
        drawn_[k] = shown_ && (k == 0 || news.twice) ? wider(news.over[k], around, place_.w, place_.h) : Box{};
        fresh_[k] = both(fresh_[k], both(begun_[k], drawn_[k]));
        begun_[k] = drawn_[k];
    }
    if (!news.dabs.empty()) lay(news, around);
    if (meet(moved_[0], moved_[1])) moved_[0] = both(moved_[0], moved_[1]), moved_[1] = {};
    // What is drawn: where anything has moved, and the begun dab this once (the held picture is under it all, so the last one leaves no edge).
    for (int k = 0; k < 2; ++k) drawn_[k] = both(moved_[k], drawn_[k]);
    if (meet(drawn_[0], drawn_[1])) drawn_[0] = both(drawn_[0], drawn_[1]), drawn_[1] = {};
}

// The pair a pass of dabs draws into, at least so large; grown in steps: a brush seldom changes.
bool PictureSurface::room(int w, int h, bool clay) {
    if (toPlace_.w >= w && toPlace_.h >= h && (!clay || (toBegan_.w >= toPlace_.w && toBegan_.h >= toPlace_.h))) return true;
    const int sw = std::max(toPlace_.w, (w + 127) & ~127), sh = std::max(toPlace_.h, (h + 127) & ~127);
    bool whole = make(toPlace_, GL_RGBA32F, sw, sh) && make(toNormal_, kRgba16F, sw, sh) && (!clay || make(toBegan_, GL_RGBA32F, sw, sh));
    if (whole) {
        if (!scratchFbo_) gl::GenFramebuffers(1, &scratchFbo_);
        const GLenum both[2] = {GL_COLOR_ATTACHMENT0, kColor1};
        gl::BindFramebuffer(GL_FRAMEBUFFER, scratchFbo_);
        gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, toPlace_.id, 0);
        gl::FramebufferTexture2D(GL_FRAMEBUFFER, kColor1, GL_TEXTURE_2D, toNormal_.id, 0);
        gl::FramebufferTexture2D(GL_FRAMEBUFFER, kColor1 + 1, GL_TEXTURE_2D, clay ? toBegan_.id : 0, 0); // (one of another size would cut the pass short)
        gl::DrawBuffers(2, both);
        whole = gl::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    return whole;
}

void PictureSurface::lay(const News& news, int around) {
    Box boxes[2];
    int w = 0, h = 0;
    for (int k = 0; k < (news.twice ? 2 : 1); ++k) {
        const Box& b = news.boxes[k];
        boxes[k] = {std::max(b.x0, 0), std::max(b.y0, 0), std::min(b.x1, place_.w), std::min(b.y1, place_.h)};
        if (boxes[k].empty()) boxes[k] = {};
        w = std::max(w, boxes[k].x1 - boxes[k].x0), h = std::max(h, boxes[k].y1 - boxes[k].y0);
    }
    if (w <= 0 || h <= 0) return;
    const bool clay = std::any_of(news.dabs.begin(), news.dabs.end(), [](const auto& d) { return d[2].w != 0.0f && d[4].w > 0.0f && d[4].z != 0.0f; });
    if (!room(w, h, clay)) {
        failed_ = true;
        return;
    }
    const GLenum outs[3] = {GL_COLOR_ATTACHMENT0, kColor1, kColor1 + 1};
    gl::BindFramebuffer(GL_FRAMEBUFFER, scratchFbo_);
    gl::DrawBuffers(clay ? 3 : 2, outs);
    gl::Disable(GL_SCISSOR_TEST);
    gl::Disable(GL_DEPTH_TEST);
    gl::Disable(GL_BLEND);
    gl::UseProgram(dab_);
    const auto at = [&](const char* name) { return gl::GetUniformLocation(dab_, name); };
    gl::Uniform1i(at("uPlace"), 0);
    gl::Uniform1i(at("uNormal"), 1);
    gl::Uniform1i(at("uBegan"), 2);
    gl::Uniform1i(at("uWeights"), held_.weights ? 1 : 0);
    const GLint from = at("uFrom"), skip = at("uSkip"), count = at("uCount"), five = at("uDabs");
    gl::BindVertexArray(vao_);
    for (size_t first = 0, n = 0; first < news.dabs.size(); first += n) {
        n = std::min(news.dabs.size() - first, size_t(kMostDabs));
        if (first + n < news.dabs.size() && news.dabs[first + n][4].y >= 8.0f) --n; // (a dab and its image in one pass)
        gl::Uniform1i(count, GLint(n));
        gl::Uniform4fv(five, GLsizei(n * 5), glm::value_ptr(news.dabs[first][0]));
        for (int k = 0; k < 2; ++k) {
            const Box &b = boxes[k], other = k == 1 ? boxes[0] : Box{};
            if (b.empty()) continue;
            const int bw = b.x1 - b.x0, bh = b.y1 - b.y0;
            gl::Uniform2i(from, b.x0, b.y0);
            gl::Uniform4i(skip, other.x0, other.y0, other.x1, other.y1);
            bindTexture(2, began_.id);
            bindTexture(1, normal_.id);
            bindTexture(0, place_.id);
            gl::BindFramebuffer(GL_FRAMEBUFFER, scratchFbo_);
            gl::Viewport(0, 0, bw, bh);
            gl::DrawArrays(GL_TRIANGLES, 0, 3);
            for (const auto& [out, in] : {std::pair{&toPlace_, &place_}, std::pair{&toNormal_, &normal_}, std::pair{&toBegan_, &began_}}) {
                if (out == &toBegan_ && !clay) continue;
                gl::BindFramebuffer(GL_READ_FRAMEBUFFER, out->fbo);
                gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, in->fbo);
                gl::BlitFramebuffer(0, 0, bw, bh, b.x0, b.y0, b.x1, b.y1, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            }
        }
    }
    gl::BindVertexArray(0);
    gl::UseProgram(0);
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    for (int k = 0; k < 2; ++k) fresh_[k] = both(fresh_[k], wider(boxes[k], around, place_.w, place_.h));
    for (int k = 0; k < 2; ++k) moved_[k] = both(moved_[k], wider(boxes[k], around, place_.w, place_.h)); // (each side its own piece: between a pen and an image far away lies nothing to draw)
}

bool PictureSurface::draw(GLuint target, const Look& look, bool unlit) {
    if (failed_ || !held_.depth || !(unlit || look.material.drawable())) return false;
    const int w = held_.width, h = held_.height;
    if (!out_.id || out_.w != w || out_.h != h) {
        if (!makeOut(w, h)) {
            gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
            return failed_ = true, false;
        }
    }
    if (drawn_[0].empty() && drawn_[1].empty()) return true; // (the caller shows the held picture)
    gl::BindFramebuffer(GL_FRAMEBUFFER, out_.fbo);
    gl::Viewport(held_.rect.x, held_.rect.y, held_.rect.z, held_.rect.w);
    gl::Enable(GL_SCISSOR_TEST);
    gl::DepthMask(GL_TRUE);
    gl::ClearColor(0.0f, 0.0f, 0.0f, 0.0f); // (alpha 0: nothing known here, the target keeps what it shows)
    gl::Enable(GL_DEPTH_TEST);
    gl::Disable(GL_BLEND);
    gl::Disable(GL_CULL_FACE);
    const GLuint with = held_.weights && drawPulled_ ? drawPulled_ : draw_;
    gl::UseProgram(with);
    setView(with, held_);
    const auto at = [&](const char* name) { return gl::GetUniformLocation(with, name); };
    gl::Uniform1i(at("uPlace"), 1);
    gl::Uniform1i(at("uNormal"), 2);
    gl::Uniform1i(at("uColor"), 3);
    gl::Uniform1i(at("uUnlit"), unlit ? 1 : 0);
    gl::Uniform1i(at("uTint"), 7);
    gl::Uniform1i(at("uPixelColour"), look.pixelColour ? 1 : 0);
    gl::Uniform1i(at("uPixelSurface"), look.pixelSurface ? 1 : 0);
    setPictureShade(with, look.material, {4, 8, 9});
    gl::Uniform1i(at("uOthers"), held_.behindDepth && held_.facts ? 1 : 0);
    gl::Uniform1i(at("uBehind"), 10);
    gl::Uniform1i(at("uBehindDepth"), 11);
    bindTexture(10, held_.behind);
    bindTexture(11, held_.behindDepth);
    gl::Uniform1i(at("uBegan"), 5);
    gl::Uniform1i(at("uShown"), shown_);
    gl::Uniform1f(at("uStep"), step);
    gl::Uniform4fv(at("uShow"), 10, glm::value_ptr(show_[0][0]));
    gl::Uniform1i(at("uWeights"), held_.weights ? 1 : 0);
    gl::UniformMatrix3fv(at("uToView"), 1, GL_FALSE, glm::value_ptr(glm::mat3(held_.view)));
    gl::Uniform2f(at("uProjScale"), held_.proj[0][0], held_.proj[1][1]);
    bindTexture(5, began_.id);
    bindTexture(7, held_.tint);
    bindTexture(3, held_.color);
    bindTexture(2, normal_.id);
    bindTexture(1, place_.id);
    bindTexture(0, held_.depth);
    gl::BindVertexArray(vao_);
    const auto scissor = [&](const Box& m) { gl::Scissor(held_.rect.x + m.x0, held_.rect.y + m.y0, m.x1 - m.x0, m.y1 - m.y0); };
    const GLint cells = at("uCells"), points = at("uPoints");
    if (anew == Anew::Everything || unlit != lastUnlit_ || step != lastStep_ || !(look == last_)) whole_ = true;
    if (kept_[1].empty() != drawn_[1].empty()) whole_ = true; // (the two sides have met, or an image has come)
    std::array<Box, 10> parts{fresh_[0], fresh_[1]};
    size_t count = 2;
    if (whole_) parts[0] = {0, 0, place_.w, place_.h}, count = 1;
    else for (int k = 0; k < 2; ++k) { // and where drawn_ has another edge: strips round what is the same
        const Box &m = drawn_[k], &was = kept_[k];
        if (m.empty()) continue;
        // Every edge that has moved, out or in, two pixels deep: the cells just beyond the old one had not been drawn, those just beyond the new one are not any more.
        const auto low = [](int now, int then) { return now == then ? now : std::max(now, then) + 2; };
        const auto high = [](int now, int then) { return now == then ? now : std::min(now, then) - 2; };
        const Box in = {low(m.x0, was.x0), low(m.y0, was.y0), high(m.x1, was.x1), high(m.y1, was.y1)};
        if (was.empty() || in.empty()) { parts[count++] = m; continue; }
        for (const Box& strip : {Box{m.x0, m.y0, m.x1, in.y0}, Box{m.x0, in.y1, m.x1, m.y1}, Box{m.x0, in.y0, in.x0, in.y1}, Box{in.x1, in.y0, m.x1, in.y1}})
            if (!strip.empty()) parts[count++] = strip;
    }
    for (size_t i = 0; i < count; ++i) // (all wiped before any is drawn: they may overlap; also where nothing is drawn any more)
        if (!parts[i].empty()) scissor(parts[i]), gl::Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    for (size_t i = 0; i < count; ++i) {
        const Box& f = parts[i];
        if (f.empty()) continue;
        const Box from = wider(f, anew == Anew::NoWay ? 0 : around_ + 2, place_.w, place_.h); // whatever can land in it
        for (const Box& m : drawn_) {
            const Box c = {std::max(m.x0, from.x0), std::max(m.y0, from.y0), std::min(m.x1, from.x1), std::min(m.y1, from.y1)}, in = {std::max(m.x0, f.x0), std::max(m.y0, f.y0), std::min(m.x1, f.x1), std::min(m.y1, f.y1)};
            const int cw = std::min(c.x1, place_.w - 1) - c.x0, ch = std::min(c.y1, place_.h - 1) - c.y0;
            if (m.empty() || in.empty() || cw <= 0 || ch <= 0) continue;
            scissor(in);
            gl::Uniform3i(cells, c.x0, c.y0, cw);
            gl::Uniform1i(points, 0);
            gl::DrawArrays(GL_TRIANGLES, 0, GLsizei(cw) * GLsizei(ch) * 6);
            gl::Uniform1i(points, 1);
            if (!gl::es30Tier()) gl::Enable(kProgramPointSize);
            gl::DrawArrays(GL_POINTS, 0, GLsizei(cw) * GLsizei(ch));
            if (!gl::es30Tier()) gl::Disable(kProgramPointSize);
        }
    }
    fresh_[0] = fresh_[1] = {}, kept_[0] = drawn_[0], kept_[1] = drawn_[1];
    ++frames_, wholes_ += whole_;
    whole_ = false, lastUnlit_ = unlit, lastStep_ = step, last_ = look;
    gl::Disable(GL_DEPTH_TEST);
    gl::BindFramebuffer(GL_FRAMEBUFFER, target);
    gl::Viewport(0, 0, w, h);
    gl::UseProgram(copy_);
    gl::Uniform1i(gl::GetUniformLocation(copy_, "uColor"), 0);
    bindTexture(0, out_.id);
    for (const Box& m : drawn_)
        if (!m.empty()) scissor(m), gl::DrawArrays(GL_TRIANGLES, 0, 3);
    gl::BindVertexArray(0);
    gl::UseProgram(0);
    gl::Disable(GL_SCISSOR_TEST);
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    return true;
}

} // namespace sf
