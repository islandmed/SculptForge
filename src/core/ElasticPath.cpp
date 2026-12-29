// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ElasticPath.h"

#include <algorithm>
#include <cmath>

namespace sf {

void ElasticPath::begin(const glm::vec3& center, float radius, const KelvinletSettings& settings) {
    kernel_ = makeKelvinletKernel(KelvinletKind::Grab, radius, settings);
    radius_ = std::max(radius, 1e-6f);
    from_ = to_ = center;
    moved_ = glm::vec3(0.0f);
    whole_.clear();
    // Where the field ends (Sculptor::kelvinletSingle): at 4 % of its peak, at the brush circle at the latest.
    float peak = 0.0f;
    for (int i = 0; i <= 32; ++i) peak = std::max(peak, kernel_.envelope(1.5f * radius_ * float(i) / 32.0f));
    cut_ = kernel_.cutoff(1.0f, 0.04f * peak, radius_);
}

void ElasticPath::dragTo(const glm::vec3& to, float share) {
    // `from_` is where the last whole piece ended, `to_` the pen, `moved_` what the surface was asked to move between them.
    const float step = kWay * radius_;
    glm::vec3 at = to_;
    const glm::vec3 line = to - at;
    const float length = glm::length(line);
    if (!(length > 0.0f)) return;
    const glm::vec3 dir = line / length;
    float left = length;
    while (left > 0.0f) {
        // The next point of this line that is a piece's length from where the piece began.
        const glm::vec3 o = at - from_;
        const float b = glm::dot(o, dir), c = glm::dot(o, o) - step * step;
        const float t = c >= 0.0f ? 0.0f : -b + std::sqrt(std::max(b * b - c, 0.0f));
        if (t > left) {
            at += dir * left;
            moved_ += dir * (left * share);
            break;
        }
        at += dir * t;
        moved_ += dir * (t * share);
        left -= t;
        whole_.insert(whole_.end(), {glm::vec4(from_, 0.0f), glm::vec4(moved_, 0.0f)});
        from_ = at;
        moved_ = glm::vec3(0.0f);
    }
    to_ = to;
}

CardRun ElasticPath::run() const {
    CardRun r;
    r.kind = &elasticGrabCard();
    r.head = {glm::vec4(kernel_.eps[0], kernel_.eps[1], kernel_.eps[2], kernel_.beta), glm::vec4(kernel_.w[0], kernel_.w[1], kernel_.w[2], kernel_.norm), glm::vec4(cut_, 0.0f, 0.0f, 0.0f)};
    r.steps = whole_;
    r.whole = wholePieces();
    r.radius = radius_;
    if (glm::dot(moved_, moved_) > 0.0f) r.steps.insert(r.steps.end(), {glm::vec4(from_, 0.0f), glm::vec4(moved_, 0.0f)});
    return r;
}

// `move`, line by line.
const char* const kElasticGrabSH = R"(
void cardElasticGrab(int head, int step, CardPoint p, vec3 x, mat3 way, inout vec3 u, inout mat3 G) {
    vec4 eps = cardNumber(head), w = cardNumber(head + 1);
    float cut = cardNumber(head + 2).x, beta = eps.w;
    vec3 r = x - cardNumber(step).xyz, d = cardNumber(step + 1).xyz, e2 = eps.xyz * eps.xyz;
    float r2 = dot(r, r);
    if (r2 >= cut * cut) return;
    float len = sqrt(r2), t = clamp((len - 0.7 * cut) / (0.3 * cut), 0.0, 1.0), W = 1.0 - t * t * (3.0 - 2.0 * t);
    float dW = t > 0.0 && t < 1.0 ? -6.0 * t * (1.0 - t) / (0.3 * cut) * 0.5 / len : 0.0;
    vec3 inv = 1.0 / sqrt(vec3(r2) + e2), inv3 = inv * inv * inv, inv5 = inv3 * inv * inv;
    float A = w.w * dot(w.xyz, (1.0 - beta) * inv + 0.5 * e2 * inv3), B = w.w * dot(w.xyz, beta * inv3);
    float dA = w.w * dot(w.xyz, -0.5 * (1.0 - beta) * inv3 - 0.75 * e2 * inv5), dB = w.w * dot(w.xyz, -1.5 * beta * inv5);
    float rd = dot(r, d), a = A * W, b = B * W;
    u += d * a + r * (b * rd);
    G += outerProduct(d * (2.0 * (dA * W + A * dW)) + r * (2.0 * (dB * W + B * dW) * rd), r) + outerProduct(r * b, d) + mat3(b * rd);
}
)";

namespace {

// The regularised Kelvinlet's pull (KelvinletKernel::grabTerms) through a window that ends it at the cutoff, and the derivative.
void move(const CardRun&, const glm::vec4* head, const glm::vec4* step, const CardPoint&, const glm::vec3& x, const glm::mat3*, glm::vec3& u, glm::mat3* G) {
    const float cut = head[2].x, beta = head[0].w;
    const glm::vec3 r = x - glm::vec3(step[0]), d(step[1]), e2 = glm::vec3(head[0]) * glm::vec3(head[0]), w(head[1]);
    const float r2 = glm::dot(r, r);
    if (r2 >= cut * cut) return;
    // 1 inside 70 % of the cutoff, then a smoothstep to 0 at it; dW: by r^2, as dA and dB.
    const float len = std::sqrt(r2), t = std::clamp((len - 0.7f * cut) / (0.3f * cut), 0.0f, 1.0f), W = 1.0f - t * t * (3.0f - 2.0f * t);
    const float dW = t > 0.0f && t < 1.0f ? -6.0f * t * (1.0f - t) / (0.3f * cut) * 0.5f / len : 0.0f;
    const glm::vec3 inv = 1.0f / glm::sqrt(glm::vec3(r2) + e2), inv3 = inv * inv * inv, inv5 = inv3 * inv * inv;
    const float A = head[1].w * glm::dot(w, (1.0f - beta) * inv + 0.5f * e2 * inv3), B = head[1].w * glm::dot(w, beta * inv3);
    const float dA = head[1].w * glm::dot(w, -0.5f * (1.0f - beta) * inv3 - 0.75f * e2 * inv5), dB = head[1].w * glm::dot(w, -1.5f * beta * inv5);
    const float rd = glm::dot(r, d), a = A * W, b = B * W;
    u += d * a + r * (b * rd);
    if (G) *G += glm::outerProduct(d * (2.0f * (dA * W + A * dW)) + r * (2.0f * (dB * W + B * dW) * rd), r) + glm::outerProduct(r * b, d) + glm::mat3(b * rd);
}
// The same for kCardLanes points, operation for operation (no fused multiply-adds in this program, and a square root is exact: the same bits).
void lanes(const glm::vec4* head, const glm::vec4* step, float* x, float* y, float* z, const float* share) {
    const float cut = head[2].x, cut2 = cut * cut, beta = head[0].w, norm = head[1].w, edge = 0.7f * cut, soft = 0.3f * cut;
    const float px = step[0].x, py = step[0].y, pz = step[0].z, dx = step[1].x, dy = step[1].y, dz = step[1].z;
    alignas(64) float rx[kCardLanes], ry[kCardLanes], rz[kCardLanes], r2[kCardLanes], A[kCardLanes], B[kCardLanes];
    for (int k = 0; k < kCardLanes; ++k) rx[k] = x[k] - px, ry[k] = y[k] - py, rz[k] = z[k] - pz, r2[k] = rx[k] * rx[k] + ry[k] * ry[k] + rz[k] * rz[k];
    int in = 0;
    for (int k = 0; k < kCardLanes; ++k) in += r2[k] < cut2 ? 1 : 0;
    if (in == 0) return;
    float a3[3][kCardLanes], b3[3][kCardLanes];
    for (int j = 0; j < 3; ++j) {
        const float e2 = head[0][j] * head[0][j], w = head[1][j], one = 1.0f - beta, half = 0.5f * e2;
        for (int k = 0; k < kCardLanes; ++k) {
            const float inv = 1.0f / std::sqrt(r2[k] + e2), inv3 = inv * inv * inv;
            a3[j][k] = w * (one * inv + half * inv3), b3[j][k] = w * (beta * inv3);
        }
    }
    for (int k = 0; k < kCardLanes; ++k) A[k] = norm * (a3[0][k] + a3[1][k] + a3[2][k]), B[k] = norm * (b3[0][k] + b3[1][k] + b3[2][k]);
    for (int k = 0; k < kCardLanes; ++k) {
        float t = (std::sqrt(r2[k]) - edge) / soft;
        t = t < 0.0f ? 0.0f : t;
        t = t > 1.0f ? 1.0f : t;
        const float W = 1.0f - t * t * (3.0f - 2.0f * t), rd = rx[k] * dx + ry[k] * dy + rz[k] * dz, a = A[k] * W, brd = B[k] * W * rd;
        const float s = r2[k] < cut2 ? share[k] : 0.0f;
        x[k] += (dx * a + rx[k] * brd) * s, y[k] += (dy * a + ry[k] * brd) * s, z[k] += (dz * a + rz[k] * brd) * s;
    }
}
float reach(const CardRun& run, const glm::vec4*) { return run.head[2].x; }
float most(const CardRun& run, size_t copies) { // (the pull at the centre is the whole of it: elsewhere less)
    float way = 0.0f;
    for (size_t i = 0; i < run.count(); ++i) way += glm::length(glm::vec3(run.step(i)[1]));
    return way * float(copies) * 1.001f;
}

} // namespace

const CardKind& elasticGrabCard() {
    static const CardKind kind{"ElasticGrab", {CardNumber::Plain, CardNumber::Plain, CardNumber::Plain}, {CardNumber::Place, CardNumber::Way}, 0, true, move, reach, most, kElasticGrabSH, lanes};
    return kind;
}

} // namespace sf
