// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "render/CardShader.h"

namespace sf {

namespace {

// The numbers as cardNumbers lays them out, the weights' table as a Move's (render/GrabWeights.h), the kind's own numbers of this vertex.
const char* kCardHeadSH = R"(
uniform highp samplerBuffer uCard;
uniform highp sampler2D uCardMap;
layout(location = 5) in uint aGrab;
layout(location = 6) in vec4 aCardOwn0;
layout(location = 7) in vec4 aCardOwn1;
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
void cardMove(inout vec3 x, inout vec3 n) {
    vec4 how = cardNumber(0), what = cardNumber(1);
    int steps = int(how.x), copies = int(how.y), head = int(how.z), size = int(how.w), kind = int(what.x), first = 2 + copies * head;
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
        cardKind(kind, 2 + c * head, first + i * size, p, x, F, u, G);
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
)";

} // namespace

std::string cardShader(std::span<const CardKind* const> kinds) {
    std::string out = kCardHeadSH, pick = "void cardKind(int kind, int head, int step, CardPoint p, vec3 x, mat3 way, inout vec3 u, inout mat3 G) {\n";
    for (size_t i = 0; i < kinds.size(); ++i) {
        out += kinds[i]->shader;
        pick += std::string("    ") + (i ? "else " : "") + "if (kind == " + std::to_string(i) + ") card" + kinds[i]->name + "(head, step, p, x, way, u, G);\n";
    }
    return out + pick + "}\n" + kCardSH;
}

} // namespace sf
