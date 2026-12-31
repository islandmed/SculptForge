// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "render/CardShader.h"

namespace sf {

namespace {

// The numbers as cardNumbers lays them out, the weights' table as a Move's (render/GrabWeights.h), the kind's own numbers of this vertex.
const char* kCardHeadSH = R"(
uniform highp samplerBuffer uCard;
uniform highp sampler2D uCardMap;
uniform highp usampler2D uCardKept;
uniform highp usampler2D uGrabWords;
struct CardPoint {
    vec3 start, normal; // at the press
    vec4 own0, own1;
};
vec3 decodeNormal(uint a);
vec4 cardNumber(int i) { return texelFetch(uCard, i); }
vec4 cardTexel(ivec2 at, ivec2 last) { return texelFetch(uCardMap, clamp(at, ivec2(0), last), 0); }
vec4 cardMap(vec2 uv) { // (CardMap::at)
    ivec2 last = textureSize(uCardMap, 0) - 1;
    vec2 p = clamp(uv, 0.0, 1.0) * vec2(last + 1) - 0.5, low = floor(p), f = p - low;
    ivec2 a = ivec2(low);
    return mix(mix(cardTexel(a, last), cardTexel(a + ivec2(1, 0), last), f.x), mix(cardTexel(a + ivec2(0, 1), last), cardTexel(a + ivec2(1, 1), last), f.x), f.y);
}
)";

const char* kVertexSH = R"(
layout(location = 5) in uint aGrab;
layout(location = 6) in vec4 aCardOwn0;
layout(location = 7) in vec4 aCardOwn1;
)";
const char* kFragmentSH = R"(
const uint aGrab = 0u;
const vec4 aCardOwn0 = vec4(0.0), aCardOwn1 = vec4(0.0);
)";
const char* kPlaceSH = R"(
uvec4 cardPlace(vec3 x, vec3 n) {
    n /= max(abs(n.x) + abs(n.y) + abs(n.z), 1e-20);
    vec2 e = n.z >= 0.0 ? n.xy : (1.0 - abs(n.yx)) * vec2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
    uvec2 q = uvec2(clamp(floor((e * 0.5 + 0.5) * 65534.0 + 0.5), 0.0, 65534.0));
    return uvec4(floatBitsToUint(x), q.x | (q.y << 16));
}
void cardPlaceOf(uvec4 k, out vec3 x, out vec3 n) {
    x = uintBitsToFloat(k.xyz);
    vec2 e = vec2(float(k.w & 65535u), float(k.w >> 16)) / 65534.0 * 2.0 - 1.0;
    n = vec3(e, 1.0 - abs(e.x) - abs(e.y));
    float t = max(-n.z, 0.0);
    n.x += n.x >= 0.0 ? -t : t;
    n.y += n.y >= 0.0 ? -t : t;
    n = normalize(n);
}
)";
// Where the drag's kept steps have taken this vertex (cardNumber(1).z: points a row; 0: none are kept).
const char* kStartSH = R"(
void cardStart(inout vec3 x, inout vec3 n) {
    int wide = int(cardNumber(1).z);
    if (wide > 0) cardPlaceOf(texelFetch(uCardKept, ivec2(gl_VertexID % wide, gl_VertexID / wide), 0), x, n);
}
)";

// core/CardSteps.cpp cardShare and cardMove, line by line: keep them in step.
const char* kCardSH = R"(
void cardShare(int c, float radius, out float w, out vec3 slope) {
    w = 1.0;
    slope = vec3(0.0);
    uint count = aGrab & 63u, first = aGrab >> 6;
    for (uint i = first; i < first + count; ++i) {
        uvec2 e = texelFetch(uGrabWords, ivec2(int(i & 4095u), int(i >> 12)), 0).rg;
        uint whose = (e.x >> 20) & 255u;
        if (whose != 255u && int(whose) != c) continue;
        w = float(e.x & 0xFFFFFu) / 1048575.0;
        uint size = (e.x >> 28) | ((e.y >> 22) << 4);
        if (size != 0u) slope = decodeNormal(e.y) * (exp2(-10.0 + float(size - 1u) * (20.0 / 16382.0)) / radius);
        return;
    }
}
void cardDrag(int at, inout vec3 x, inout vec3 n) { // (at: where its numbers begin)
    vec4 how = cardNumber(at), what = cardNumber(at + 1);
    int steps = int(how.x), copies = int(how.y), head = int(how.z), size = int(how.w), kind = int(what.x), first = at + 2 + copies * head;
    float held = what.y, share = 1.0; // (held: the radius when points have weights of their own, else 0)
    vec3 slope = vec3(0.0);
    if (held > 0.0) {
        if (aGrab == 1u) return; // (the table's first entry: nothing, for every copy)
        cardShare(0, held, share, slope);
    }
    CardPoint p = CardPoint(x, n, aCardOwn0, aCardOwn1);
    mat3 F = mat3(1.0);
    bool moved = false;
    for (int i = 0; i < steps * copies; ++i) {
        int c = i % copies;
        if (held > 0.0 && copies > 1) cardShare(c, held, share, slope);
        if (share <= 0.0 && slope == vec3(0.0)) continue;
        vec3 u = vec3(0.0);
        mat3 G = mat3(0.0);
        cardKind(kind, at + 2 + c * head, first + i * size, p, x, F, u, G);
        if (u == vec3(0.0) && G == mat3(0.0)) continue;
        x += u * share;
        F += (G * F) * share + outerProduct(u, slope);
        moved = true;
    }
    if (!moved) return;
    vec3 m = cross(F[1], F[2]) * n.x + cross(F[2], F[0]) * n.y + cross(F[0], F[1]) * n.z;
    float len = length(m);
    if (len > 1e-12) n = m / len;
}
void cardMove(inout vec3 x, inout vec3 n) { // each drag from where the one before it left the point
    int at = 0;
    do {
        cardDrag(at, x, n);
        at = int(cardNumber(at + 1).w);
    } while (at > 0);
}
)";

} // namespace

std::string cardPlaceShader() { return kPlaceSH; }

std::string cardShader(std::span<const CardKind* const> kinds, CardStage stage) {
    std::string out = std::string(kCardHeadSH) + (stage == CardStage::Vertex ? kVertexSH : kFragmentSH) + kPlaceSH, pick = "void cardKind(int kind, int head, int step, CardPoint p, vec3 x, mat3 way, inout vec3 u, inout mat3 G) {\n";
    for (size_t i = 0; i < kinds.size(); ++i) {
        out += kinds[i]->shader;
        pick += std::string("    ") + (i ? "else " : "") + "if (kind == " + std::to_string(i) + ") card" + kinds[i]->name + "(head, step, p, x, way, u, G);\n";
    }
    return out + pick + "}\n" + kCardSH + (stage == CardStage::Vertex ? kStartSH : "");
}

} // namespace sf
