// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Finished strokes on the picture that the mesh on the card does not have yet, as numbers a shader reads: a turned view moves the mesh's own
// points by the strokes' dabs (OnMesh) until it has them. Every PlaneKernel brush is one formula of three parts: a push along the plane's
// normal, a pull toward a plane, a pinch toward the middle. waitedMove() is that shader (render/Renderer.cpp, kWaitSH) on the CPU: keep the two in step.
#include "core/ScreenSculpt.h"

#include "core/Sculpt.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <cmath>

namespace sf {

namespace {

constexpr int kDabs = 3, kTexels = 5; // texels before the first dab; a dab's
constexpr int kMostCells = 24;        // along each side

} // namespace

bool ScreenSculpt::packed(const OnMesh& dab, std::array<glm::vec4, 5>& out, const SymCopy* copy) {
    if (dab.rule) return false;
    if (copy) {
        if (!packed(dab.uneven ? dab.other() : dab, out)) return false;
        for (int i : {0, 2}) out[size_t(i)] = glm::vec4(copy->inversePoint(glm::vec3(out[size_t(i)])), out[size_t(i)].w);
        for (int i : {1, 3}) out[size_t(i)] = glm::vec4(copy->inverseDir(glm::vec3(out[size_t(i)])), out[size_t(i)].w);
        out[4].y += kImage;
        return true;
    }
    const PlaneKernel& k = dab.kernel;
    const float share = dab.share;
    float push = 0.0f, power = 1.0f, pull = 0.0f, side = 0.0f, trim = 0.0f, pinch = 0.0f;
    glm::vec3 plane = k.areaCenter, along(0.0f);
    switch (k.type) { // PlaneKernel::offsetWith, taken apart
    case BrushType::Standard: push = k.sign * k.s * k.r * 0.06f; break;
    case BrushType::Flatten: pull = k.s * (k.invert ? -0.5f : 1.0f); break;
    case BrushType::Clay: {
        float less;
        plane = k.clayPlane(less), pull = clayPull(k.s) * less, side = -k.sign;
        break;
    }
    case BrushType::Crease: push = -k.sign * k.s * k.r * 0.05f, power = 2.0f, pinch = 0.25f * k.s; break;
    case BrushType::Pinch: pinch = k.sign * 0.2f * k.s; break;
    case BrushType::SharpCrease: push = -k.sign * k.s * k.r * 0.08f, power = 4.0f, pinch = 0.3f * k.s, along = k.strokeDir; break;
    case BrushType::Trim: plane = k.areaCenter - k.areaNormal * (k.sign * k.r * 0.02f * k.s), pull = trimGain(k.s), side = k.sign, trim = 1.0f; break;
    default: return false;
    }
    out = {glm::vec4(k.center, k.r), glm::vec4(k.areaNormal, push * share), glm::vec4(plane, pull), glm::vec4(along, pinch * share),
           glm::vec4(k.focal != 0.0f ? std::exp2(2.0f * std::clamp(k.focal, -1.0f, 1.0f)) : 1.0f, power, side, trim > 0.0f ? -share : share)};
    return true;
}

ScreenSculpt::Waiting ScreenSculpt::waiting(std::span<const ScreenSculpt* const> strokes) {
    struct One {
        std::array<glm::vec4, 5> five;
        float focal;
    };
    std::vector<One> dabs; // each followed by its image, if it has one
    float number = 0.0f;   // the stroke's
    size_t left = 0;
    for (const ScreenSculpt* s : strokes) {
        const std::vector<OnMesh> one = s->onMesh(nullptr, nullptr);
        // (a brush with a formula of its own, which the shader doesn't have: that stroke shows once the mesh has it)
        if (std::any_of(one.begin(), one.end(), [](const OnMesh& d) { return d.rule != nullptr; })) {
            ++left;
            continue;
        }
        for (const OnMesh& d : one)
            for (const SymCopy* copy : {static_cast<const SymCopy*>(nullptr), &s->copy_}) {
                if (copy && (!s->twice_ || d.alone)) continue;
                One o{{}, d.kernel.focal};
                if (!packed(d, o.five, copy)) {
                    Waiting none;
                    none.left = strokes.size();
                    return none;
                }
                o.five[4].y += kNextStroke * number;
                dabs.push_back(o);
            }
        number += 1.0f;
    }
    Waiting out;
    out.left = left;
    if (dabs.empty()) return out;

    std::vector<glm::vec4>& data = out.data;
    data.reserve(size_t(kDabs) + dabs.size() * size_t(kTexels) + 4096);
    data.resize(size_t(kDabs));
    std::vector<glm::vec3> far(dabs.size()); // how far one dab moves anything: pushed, pulled, pinched
    float least = 1e30f;
    out.lo = glm::vec3(1e30f), out.hi = glm::vec3(-1e30f);
    for (size_t i = 0; i < dabs.size(); ++i) {
        const auto& five = dabs[i].five;
        data.insert(data.end(), five.begin(), five.end());
        const glm::vec3 center(five[0]);
        const float r = five[0].w, push = std::abs(five[1].w), pull = std::abs(five[2].w * five[4].w), pinch = std::abs(five[3].w); // (their share taken)
        far[i] = glm::vec3(push, pull * (r + glm::distance(glm::vec3(five[2]), center)), pinch * r);
        least = std::min(least, r);
        out.lo = glm::min(out.lo, center - r), out.hi = glm::max(out.hi, center + r);
    }
    // Which dabs a point may meet, by the cell it starts in. The dabs come one after the other: one counts when it reaches the cell widened by all that those
    // before it can have done to a point from there, each with its falloff at the nearest such a point can be. (One bound for the whole stroke put
    // nearly every dab of a long one in every cell.) A pull or a pinch goes part of the way to its plane or its middle, never past it, so what comes before it
    // and that place bound where a point is: no sum, which ten strokes of Clay in one spot, each on a higher plane, would outgrow.
    const glm::vec3 size = out.hi - out.lo;
    const float cell = std::max(0.5f * least, std::max({size.x, size.y, size.z}) / float(kMostCells) * 1.0001f);
    const glm::ivec3 n = glm::max(glm::ivec3(glm::ceil(size / cell)), glm::ivec3(1));
    const size_t cells = data.size();
    data.resize(cells + size_t(n.x) * size_t(n.y) * size_t(n.z));
    struct Row { // of cells: what they name, one after the other
        std::vector<uint32_t> list;
        float most = 0.0f;
    };
    std::vector<Row> rows(size_t(n.y) * size_t(n.z));
    poolFor(rows.size(), [&](size_t begin, size_t end) {
        for (size_t row = begin; row < end; ++row) {
            const int y = int(row % size_t(n.y)), z = int(row / size_t(n.y));
            std::vector<uint32_t>& list = rows[row].list;
            for (int x = 0; x < n.x; ++x) {
                const glm::vec3 a = out.lo + glm::vec3(x, y, z) * cell, b = a + cell;
                const size_t first = list.size();
                float goes = 0.0f; // the farthest a point from this cell can be from where it began
                const auto farthest = [&](const glm::vec3& p) { return glm::length(glm::max(glm::abs(p - a), glm::abs(p - b))); }; // from a place to the cell
                for (size_t i = 0; i < dabs.size(); ++i) {
                    const glm::vec3 center(dabs[i].five[0]), o = glm::clamp(center, a, b) - center;
                    const float r = dabs[i].five[0].w, d2 = glm::dot(o, o), reach = r + goes;
                    if (!(d2 < reach * reach)) continue;
                    list.push_back(uint32_t(i));
                    const auto& five = dabs[i].five;
                    const float f = brushFalloff(std::max(std::sqrt(d2) - goes, 0.0f), r, dabs[i].focal), share = std::abs(five[4].w);
                    const float pull = five[2].w * share, pinch = five[3].w, before = goes;
                    const glm::vec3 N(five[1]), foot = center - N * glm::dot(center - glm::vec3(five[2]), N); // on the plane, under the dab's middle
                    const bool image = std::fmod(five[4].y, kNextStroke) >= kImage;
                    // (toward its end by no more than the whole way: between here and there; else, and for an image, whose move comes on top of its dab's, all of it)
                    const auto by = [&](float way, float part, const glm::vec3& end) {
                        const float sum = goes + way;
                        goes = !image && part >= 0.0f && part <= 1.0f ? std::min(sum, std::max(goes, farthest(end) + r)) : sum;
                    };
                    if (pull != 0.0f && pinch != 0.0f) goes += far[i].y * f + far[i].z * f; // (no brush has both)
                    else if (pull != 0.0f) by(far[i].y * (five[4].w < 0.0f ? std::sqrt(f) : f), pull, foot); // (Trim)
                    else if (pinch != 0.0f) by(far[i].z * f, pinch, center);
                    goes = std::max(goes, before) + far[i].x * f;
                }
                rows[row].most = std::max(rows[row].most, goes);
                data[cells + row * size_t(n.x) + size_t(x)] = {float(first), float(list.size() - first), 0.0f, 0.0f}; // (within its row, for now)
            }
        }
    }, 1);
    const size_t from = data.size();
    size_t named = 0;
    for (size_t row = 0; row < rows.size(); ++row) {
        for (int x = 0; x < n.x; ++x) data[cells + row * size_t(n.x) + size_t(x)].x += float(named);
        named += rows[row].list.size(), out.most = std::max(out.most, rows[row].most);
    }
    data.resize(from + (named + 3) / 4, glm::vec4(0.0f));
    size_t at = 0;
    for (const Row& row : rows)
        for (uint32_t i : row.list) data[from + at / 4][int(at % 4)] = float(i), ++at;
    data[0] = {out.lo, cell};
    data[1] = {glm::vec3(n), float(cells)};
    data[2] = {float(from), 0.0f, 0.0f, 0.0f};
    return out;
}

void ScreenSculpt::waitedMove(const Waiting& w, glm::vec3& at, glm::vec3& normal) {
    if (w.data.empty()) return;
    const std::vector<glm::vec4>& data = w.data;
    const glm::vec4 h0 = data[0], h1 = data[1];
    const glm::vec3 c = (at - glm::vec3(h0)) / h0.w;
    if (!(c.x >= 0.0f && c.y >= 0.0f && c.z >= 0.0f && c.x < h1.x && c.y < h1.y && c.z < h1.z)) return;
    const glm::ivec3 i(c);
    const glm::vec4 cell = data[size_t(int(h1.w) + (i.z * int(h1.y) + i.y) * int(h1.x) + i.x)];
    if (cell.y == 0.0f) return;
    // The normal goes along as two directions on the surface, each carried by the moves.
    glm::vec3 t1 = glm::normalize(std::abs(normal.x) < 0.9f ? glm::cross(normal, glm::vec3(1.0f, 0.0f, 0.0f)) : glm::cross(normal, glm::vec3(0.0f, 1.0f, 0.0f)));
    glm::vec3 t2 = glm::cross(normal, t1);
    // Clay's memory (Point::from, OnMesh::remember): the place, and the two directions there, as a dab of the stroke first found the point far below its plane.
    glm::vec3 from = at, f1 = t1, f2 = t2;
    bool kept = false;
    glm::vec3 was = at, w1 = t1, w2 = t2; // before the pen's dab: its image goes from there too
    float stroke = -1.0f;
    int last = -2;
    bool moved = false;
    for (int k = 0; k < int(cell.y); ++k) {
        const int item = int(cell.x) + k, number = int(data[size_t(int(data[2].x) + item / 4)][item % 4]), dab = kDabs + kTexels * number;
        const glm::vec4 a = data[size_t(dab)];
        glm::vec4 e = data[size_t(dab) + 4];
        const float now = std::floor(e.y / kNextStroke);
        e.y -= kNextStroke * now;
        if (now != stroke) stroke = now, kept = false;
        const bool pair = e.y >= kImage && last == number - 1; // (its own dab may not reach this cell)
        if (e.y >= kImage) e.y -= kImage;
        if (!pair) was = at, w1 = t1, w2 = t2;
        last = number;
        const glm::vec3 o = was - glm::vec3(a);
        float far = glm::dot(o, o);
        if (!(far < a.w * a.w)) continue;
        const glm::vec4 b = data[size_t(dab) + 1], p = data[size_t(dab) + 2], s = data[size_t(dab) + 3];
        const glm::vec3 N(b), S(s);
        const bool clay = p.w != 0.0f && e.w > 0.0f && e.z != 0.0f;
        if (clay && !kept && std::abs(glm::dot(was - glm::vec3(p), N)) > PlaneKernel::kStartDeep * a.w) from = was, f1 = w1, f2 = w2, kept = true;
        const glm::vec3 back = kept ? from - was : glm::vec3(0.0f);
        glm::vec3 away = o, byRise(0.0f);
        float by = 0.0f;
        if (clay && kept) { // (far below its plane by that place: PlaneKernel::byStart)
            const float deep = glm::dot(from - glm::vec3(p), N), x = std::clamp((std::abs(deep) / a.w - PlaneKernel::kStartDeep) * 4.0f, 0.0f, 1.0f);
            by = x * x * (3.0f - 2.0f * x);
            byRise = N * (24.0f * x * (1.0f - x) / a.w * (deep < 0.0f ? -1.0f : 1.0f));
            away = o + back * by;
            far = glm::dot(away, away);
        }
        const float dist = std::sqrt(far), u = 1.0f - dist / a.w;
        if (!(u > 0.0f)) continue;
        const float g = e.x == 1.0f ? u : std::pow(u, e.x), f = g * g * (3.0f - 2.0f * g);
        const float falls = (dist > 1e-6f * a.w ? -6.0f * g * (1.0f - g) * (e.x * g / u) / (a.w * dist) : 0.0f); // the falloff's, along `away`
        const float share = std::abs(e.w), rise = e.y == 1.0f ? 1.0f : e.y == 2.0f ? f : f * f * f; // f^power = rise * f
        float h = glm::dot(was - glm::vec3(p), N), pull = 0.0f, steeper = 0.0f; // the share of the way to the plane, and by the falloff
        if (p.w != 0.0f && !(e.z * h < 0.0f)) {
            if (e.w > 0.0f) pull = p.w * f, steeper = p.w;
            else if (const float root = std::sqrt(f); root * p.w < 1.0f) pull = root * p.w, steeper = root > 1e-6f ? 0.5f * p.w / root : 0.0f;
            else pull = 1.0f;
            pull *= share, steeper *= share;
        }
        glm::vec3 q = -o + N * glm::dot(o, N);
        q -= S * glm::dot(q, S);
        const auto carry = [&](glm::vec3& to, const glm::vec3& t, const glm::vec3& t0) {
            const float gf = falls * glm::dot(away, by == 0.0f ? t : t * (1.0f - by) + t0 * by + back * glm::dot(byRise, t0)), up = glm::dot(N, t);
            glm::vec3 flat = t - N * up;
            flat -= S * glm::dot(flat, S);
            to += N * (b.w * e.y * rise * gf - pull * up - h * steeper * gf) + (q * gf - flat * f) * s.w;
        };
        carry(t1, w1, kept ? f1 : w1), carry(t2, w2, kept ? f2 : w2);
        at += N * (b.w * rise * f - h * pull) + q * (s.w * f);
        moved = true;
    }
    if (!moved) return;
    const glm::vec3 now = glm::cross(t1, t2);
    if (glm::dot(now, now) > 1e-20f) normal = glm::normalize(now);
}

} // namespace sf
