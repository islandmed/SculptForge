// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ElasticPath.h"

#include <algorithm>
#include <cmath>

namespace sf {

void ElasticPath::begin(KelvinletKind kind, const glm::vec3& center, float radius, const glm::vec3& axis, const KelvinletSettings& settings, bool tendril) {
    kernel_ = makeKelvinletKernel(kind, radius, settings, tendril);
    tendril_ = tendril;
    size_ = 1.0f;
    travel_ = since_ = 0.0f;
    radius_ = std::max(radius, 1e-6f);
    axis_ = axis;
    center_ = from_ = to_ = center;
    moved_ = glm::vec3(0.0f);
    rest_ = 0.0f;
    whole_.clear();
    // Where the field ends (Sculptor::kelvinletSingle): at 4 % of its peak, a Grab at the brush circle at the latest.
    float peak = 0.0f;
    for (int i = 0; i <= 32; ++i) peak = std::max(peak, kernel_.envelope(1.5f * radius_ * float(i) / 32.0f));
    cut_ = kernel_.cutoff(1.0f, 0.04f * peak, (kind == KelvinletKind::Grab ? 1.0f : 3.0f) * radius_);
}

float ElasticPath::pieceSize(float travel) const { return tendril_ ? size_ * std::max(0.4f, 1.0f / (1.0f + travel / (4.0f * radius_ * size_))) : 1.0f; }

void ElasticPath::dragTo(const glm::vec3& to, float share, float size) {
    if (tendril_) size_ = std::clamp(size, 0.05f, 1.0f);
    // `from_` is where the last whole piece ended, `to_` the pen, `moved_` what the surface was asked to move between them.
    const float step = (tendril_ ? kTug * size_ : kWay) * radius_;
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
            since_ += left;
            break;
        }
        at += dir * t;
        moved_ += dir * (t * share);
        left -= t;
        travel_ += since_ + t;
        since_ = 0.0f;
        whole_.push_back({from_, moved_, 0.0f, pieceSize(travel_)});
        from_ = at;
        moved_ = glm::vec3(0.0f);
    }
    to_ = to;
}

void ElasticPath::turnBy(float amount) {
    const float step = kernel_.kind == KelvinletKind::Twist ? kTurn : kSwell;
    rest_ += amount;
    while (std::abs(rest_) >= step) {
        const float now = std::copysign(step, rest_);
        whole_.push_back({center_, glm::vec3(0.0f), now});
        rest_ -= now;
    }
}

std::vector<ElasticPiece> ElasticPath::pieces() const {
    std::vector<ElasticPiece> out = whole_;
    if (kernel_.kind == KelvinletKind::Grab ? glm::dot(moved_, moved_) > 0.0f : rest_ != 0.0f) out.push_back({from_, moved_, rest_, pieceSize(travel_ + since_)});
    return out;
}

namespace {

// The kernel's radial terms and their derivatives in r^2 (KelvinletKernel::grabTerms, profile).
void grabTerms(const KelvinletKernel& k, float r2, float& A, float& B, float& dA, float& dB) {
    A = B = dA = dB = 0.0f;
    for (int i = 0; i < k.scales; ++i) {
        const float e2 = k.eps[i] * k.eps[i], inv = 1.0f / std::sqrt(r2 + e2), inv3 = inv * inv * inv, inv5 = inv3 * inv * inv;
        A += k.w[i] * ((1.0f - k.beta) * inv + 0.5f * e2 * inv3);
        B += k.w[i] * (k.beta * inv3);
        dA += k.w[i] * (-0.5f * (1.0f - k.beta) * inv3 - 0.75f * e2 * inv5);
        dB += k.w[i] * (-1.5f * k.beta * inv5);
    }
    A *= k.norm, B *= k.norm, dA *= k.norm, dB *= k.norm;
}
void profile(const KelvinletKernel& k, float r2, float& T, float& dT) {
    T = dT = 0.0f;
    for (int i = 0; i < k.scales; ++i) {
        const float e2 = k.eps[i] * k.eps[i], inv = 1.0f / std::sqrt(r2 + e2), inv3 = inv * inv * inv, inv5 = inv3 * inv * inv;
        T += k.w[i] * (inv3 + 1.5f * e2 * inv5);
        dT += k.w[i] * (-1.5f * inv5 - 3.75f * e2 * inv5 * inv * inv);
    }
    T *= k.norm, dT *= k.norm;
}
// 1 inside 70 % of the cutoff, then a smoothstep to 0 at the cutoff; its derivative in r^2.
void window(float r2, float cut, float& W, float& dW) {
    const float r = std::sqrt(r2), t = std::clamp((r - 0.7f * cut) / (0.3f * cut), 0.0f, 1.0f);
    W = 1.0f - t * t * (3.0f - 2.0f * t);
    dW = t > 0.0f && t < 1.0f ? -6.0f * t * (1.0f - t) / (0.3f * cut) * 0.5f / r : 0.0f;
}

} // namespace

void elasticStep(const KelvinletKernel& k, float cut, const glm::vec3& axis, const ElasticPiece& piece, float weight, const glm::vec3& slope, glm::vec3& x,
                 glm::mat3* way) {
    const float in = 1.0f / piece.size; // (a kernel of another radius is the same one, stretched; a Grab's pull does not stretch with it)
    const glm::vec3 r = (x - piece.center) * in;
    const float r2 = glm::dot(r, r);
    if (r2 >= cut * cut) return;
    float W, dW;
    window(r2, cut, W, dW);
    glm::vec3 u(0.0f);
    glm::mat3 G(0.0f); // d u / d x
    if (k.kind == KelvinletKind::Grab) {
        float A, B, dA, dB;
        grabTerms(k, r2, A, B, dA, dB);
        const glm::vec3& d = piece.delta;
        const float rd = glm::dot(r, d), a = A * W, b = B * W, da = 2.0f * (dA * W + A * dW), db = 2.0f * (dB * W + B * dW);
        u = d * a + r * (b * rd);
        if (way) G = glm::outerProduct(d * da + r * (db * rd), r) + glm::outerProduct(r * b, d) + glm::mat3(b * rd);
    } else if (k.kind == KelvinletKind::Twist) {
        float T, dT;
        profile(k, r2, T, dT);
        const float theta = piece.amount * T, c = std::cos(theta), s = std::sin(theta);
        const glm::vec3 turned = r * c + glm::cross(axis, r) * s + axis * (glm::dot(axis, r) * (1.0f - c));
        u = (turned - r) * W;
        if (way) {
            const glm::mat3 cross(0.0f, axis.z, -axis.y, -axis.z, 0.0f, axis.x, axis.y, -axis.x, 0.0f); // (v -> axis x v)
            const glm::mat3 R = glm::mat3(c) + cross * s + glm::outerProduct(axis, axis) * (1.0f - c);
            G = (R - glm::mat3(1.0f)) * W + glm::outerProduct(glm::cross(axis, turned) * (2.0f * W * piece.amount * dT) + (turned - r) * (2.0f * dW), r);
        }
    } else {
        // The radial flow dr/dt = amount T(r) r, one midpoint step (kelvinletScale).
        const float h = piece.amount;
        float T, dT, Tm, dTm;
        profile(k, r2, T, dT);
        const float half = std::exp(h * T); // (the half way's length, squared)
        profile(k, r2 * half, Tm, dTm);
        const float f = std::exp(h * Tm);
        u = r * ((f - 1.0f) * W);
        if (way) {
            const float dMid = half * (1.0f + r2 * h * dT);
            G = glm::mat3((f - 1.0f) * W) + glm::outerProduct(r * (2.0f * (f * h * dTm * dMid * W + (f - 1.0f) * dW)), r);
        }
    }
    x += u * weight;
    if (way) *way = *way + (G * *way) * (weight * in) + glm::outerProduct(u, slope);
}

glm::vec3 elasticNormal(const glm::mat3& F, const glm::vec3& n) {
    const glm::vec3 out = glm::cross(F[1], F[2]) * n.x + glm::cross(F[2], F[0]) * n.y + glm::cross(F[0], F[1]) * n.z;
    const float len = glm::length(out);
    return len > 1e-12f ? out / len : n;
}

} // namespace sf
