// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Finished strokes on the picture that are not on the mesh yet, as numbers a shader reads: a turned view moves the mesh's own points by
// lay()'s rule until the mesh has them. waitedMove() is that shader (render/Renderer.cpp, kWaitSH) on the CPU: keep the two in step.
#include "core/ScreenSculpt.h"

#include "core/Sculpt.h"

#include <algorithm>
#include <cmath>

namespace sf {

namespace {

constexpr int kDabs = 3;                // texels before the first dab, two a dab
constexpr int kCell = 8, kTile = 32;    // pixels: as in ScreenSculpt.cpp

} // namespace

ScreenSculpt::Waiting ScreenSculpt::waiting(std::span<const ScreenSculpt* const> strokes) {
    Waiting out;
    if (strokes.empty() || strokes[0]->z0_.empty()) return out;
    const ScreenSculpt& a = *strokes[0];
    std::vector<Together> all;
    size_t dabs = 0;
    for (const ScreenSculpt* s : strokes) {
        all.push_back(s->together());
        dabs += all.back().dabs.size();
        for (const Laid& l : all.back().dabs)
            if (l.clay) return out; // (needs its sheet: it shows once the mesh has it)
        out.box.add(s->painted_);
    }
    if (dabs == 0) return out;
    out.view = a.v_.view, out.proj = a.v_.proj;
    const int nx = all[0].nx, ny = int(all[0].first.size() - 1) / nx;
    std::vector<glm::vec4>& d = out.data;
    d.resize(size_t(kDabs) + dabs * 2 + size_t(nx) * size_t(ny));
    const auto pack = [&](size_t n, auto&& value) { // four numbers a texel
        const size_t from = d.size();
        d.resize(from + (n + 3) / 4, glm::vec4(0.0f));
        for (size_t i = 0; i < n; ++i) d[from + i / 4][int(i % 4)] = value(i);
        return float(from);
    };
    size_t k = size_t(kDabs);
    for (size_t s = 0; s < strokes.size(); ++s) {
        const Edges& e = strokes[s]->edges_;
        float edges = -1.0f, reach = 0.0f;
        for (const Laid& l : all[s].dabs) {
            if (l.held && edges < 0.0f) edges = pack(e.most.size(), [&](size_t i) { return e.most[i]; });
            d[k++] = {l.x, l.y, l.at, l.r};
            d[k++] = {l.push, l.focal, l.held ? edges : -1.0f, float(s)};
            reach = std::max(reach, l.r);
        }
        float longest = 0.0f;
        for (float m : strokes[s]->moved_) longest = std::max(longest, std::abs(m));
        out.most += longest;
    }
    const size_t tiles = k;
    std::vector<uint32_t> list;
    for (size_t t = 0; t < size_t(nx) * size_t(ny); ++t) {
        const size_t first = list.size();
        uint32_t base = 0;
        for (const Together& s : all) {
            for (uint32_t q = s.first[t]; q < s.first[t + 1]; ++q) list.push_back(base + s.at[q]);
            base += uint32_t(s.dabs.size());
        }
        d[tiles + t] = {float(first), float(list.size() - first), 0.0f, 0.0f};
    }
    const float from = pack(list.size(), [&](size_t i) { return float(list[i]); });
    const int w = a.v_.width, h = a.v_.height;
    d[0] = {float(nx), float(ny), float(kTile), float(tiles)};
    d[1] = {float(w), float(h), a.f_, a.d0_};
    d[2] = {from, float((w + kCell - 1) / kCell), float((h + kCell - 1) / kCell), a.ortho_ ? 1.0f : 0.0f};
    return out;
}

void ScreenSculpt::waitedMove(const Waiting& w, glm::vec3& at, glm::vec3& normal) {
    if (w.data.empty()) return;
    const std::vector<glm::vec4>& d = w.data;
    const glm::vec4 h0 = d[0], h1 = d[1], h2 = d[2];
    const auto item = [&](int from, int i) { return d[size_t(from + i / 4)][i % 4]; };
    const bool ortho = h2.w > 0.5f;
    const glm::vec3 P(w.view * glm::vec4(at, 1.0f));
    const glm::vec4 c = w.proj * glm::vec4(P, 1.0f);
    if (!(c.w > 0.0f)) return;
    const glm::vec2 q = (glm::vec2(c) / c.w + 1.0f) * 0.5f * glm::vec2(h1);
    if (!(q.x >= 0.0f && q.y >= 0.0f && q.x < h1.x && q.y < h1.y)) return;
    const glm::vec4 tile = d[size_t(h0.w) + size_t(int(q.y / h0.z) * int(h0.x) + int(q.x / h0.z))];
    const float f = h1.z;
    float z = ortho ? (P.z + h1.w) * f : -f * std::log(c.w / h1.w);
    const float z0 = z;
    float start = z, stroke = -1.0f;
    glm::vec3 g(0.0f); // how the way changes with the place
    const auto edge = [&](int from) {
        const int nx = int(h2.y), ny = int(h2.z);
        const glm::vec2 u = q / 8.0f;
        const int i = std::min(int(u.x), nx - 1), j = std::min(int(u.y), ny - 1);
        const auto spline = [](float t) { const float a = 0.5f * (1.0f - t) * (1.0f - t), b = 0.5f * t * t; return glm::vec3(a, 1.0f - a - b, b); };
        const glm::vec3 a = spline(u.x - float(i)), b = spline(u.y - float(j));
        float sum = 0.0f;
        for (int y = 0; y < 3; ++y)
            for (int x = 0; x < 3; ++x) sum += a[x] * b[y] * item(from, std::clamp(j + y - 1, 0, ny - 1) * nx + std::clamp(i + x - 1, 0, nx - 1));
        return sum;
    };
    for (int k = 0; k < int(tile.y); ++k) {
        const int dab = kDabs + 2 * int(item(int(h2.x), int(tile.x) + k));
        const glm::vec4 a = d[size_t(dab)], b = d[size_t(dab) + 1];
        if (b.w != stroke) stroke = b.w, start = z;
        const glm::vec3 away(q.x - a.x, q.y - a.y, z - a.z);
        const float far = glm::dot(away, away);
        if (!(far < a.w * a.w)) continue;
        const float len = std::sqrt(far), u = 1.0f - len / a.w;
        if (!(u > 0.0f)) continue;
        const float e = b.y == 0.0f ? 1.0f : std::exp2(2.0f * std::clamp(b.y, -1.0f, 1.0f)), t = e == 1.0f ? u : std::pow(u, e);
        float add = b.x * t * t * (3.0f - 2.0f * t), slope = -b.x * 6.0f * t * (1.0f - t) * (e * t / u) / (a.w * std::max(len, 1e-3f));
        if (b.z >= 0.0f) {
            const float most = edge(int(b.z)), moved = z - start, used = std::clamp((add < 0.0f ? -moved : moved) / most, 0.0f, 1.0f), less = 1.0f - used * used;
            add = std::clamp(moved + add * less, -most, most) - moved;
            slope *= less;
        }
        g += slope * (away + away.z * g);
        z += add;
    }
    const float way = z - z0;
    if (way == 0.0f) return;
    const glm::mat4 back = glm::inverse(w.view);
    glm::vec3 n = glm::mat3(w.view) * normal;
    const float fx = 0.5f * h1.x * w.proj[0][0], fy = 0.5f * h1.y * w.proj[1][1];
    if (ortho) {
        const glm::vec3 G = glm::vec3(g.x * fx, g.y * fy, g.z * f) / f;
        n -= G * (n.z / std::max(1.0f + G.z, 0.05f));
        at += glm::vec3(back[2]) * (way / f);
    } else {
        const float D = -P.z;
        const glm::vec3 G = glm::vec3(g.x * fx, g.y * fy, (g.x * fx * P.x + g.y * fy * P.y) / D + g.z * f) / (D * f);
        n += G * (glm::dot(P, n) / std::max(1.0f - glm::dot(P, G), 0.05f));
        at += (at - glm::vec3(back[3])) * std::expm1(-way / f);
    }
    normal = glm::normalize(glm::mat3(back) * n);
}

} // namespace sf
