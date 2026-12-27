// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A stroke that was begun on the picture of others, done again once those are on the mesh: from a picture of the mesh as it is by then, through the very code any
// stroke goes through. So its shape doesn't depend on how soon the pen came down after the last lift.
#include "core/ScreenSculpt.h"

#include "core/ThreadPool.h"

#include <algorithm>
#include <atomic>
#include <cmath>

namespace sf {

std::vector<float> ScreenSculpt::castDepth(const View& v, const Rect& box, const Cast& cast) {
    const size_t w = size_t(std::max(v.width, 0));
    std::vector<float> depth(w * size_t(std::max(v.height, 0)), 1.0f);
    if (box.empty()) return depth;
    const glm::mat4 see = v.proj * v.view;
    const glm::dmat4 back = glm::inverse(glm::dmat4(v.proj) * glm::dmat4(v.view));
    poolFor(size_t(box.y1 - box.y0), [&](size_t from, size_t to) {
        for (size_t row = from; row < to; ++row) {
            const size_t y = size_t(box.y0) + row;
            for (int x = box.x0; x < box.x1; ++x) {
                const glm::dvec2 c((double(x) + 0.5) / double(v.width) * 2.0 - 1.0, (double(y) + 0.5) / double(v.height) * 2.0 - 1.0);
                const glm::dvec4 a = back * glm::dvec4(c, -1.0, 1.0), b = back * glm::dvec4(c, 1.0, 1.0);
                const glm::dvec3 near = glm::dvec3(a) / a.w, far = glm::dvec3(b) / b.w;
                glm::vec3 at;
                if (!cast(glm::vec3(near), glm::vec3(glm::normalize(far - near)), at)) continue;
                const glm::vec4 p = see * glm::vec4(at, 1.0f);
                depth[y * w + size_t(x)] = std::clamp(p.z / p.w * 0.5f + 0.5f, 0.0f, std::nextafter(1.0f, 0.0f));
            }
        }
    }, 4);
    return depth;
}

// What a dab may look at, in pixels: as far as it searches for the surface, and all round what it finds there.
static float looksAt(const ScreenSculpt::Dab& d) {
    const float r = std::max(d.radius, 1.0f), reach = d.rule ? d.rule->reach : ScreenSculpt::ruleOf(d.brush) ? ScreenSculpt::ruleOf(d.brush)->reach : 1.0f;
    return (std::isfinite(d.full) ? std::max(d.full, r) : r) + 1.5f * r * std::max(reach, 1.0f) + 4.0f;
}

ScreenSculpt::Rect ScreenSculpt::around(const Dab& d) const {
    if (!std::isfinite(d.x) || !std::isfinite(d.y) || !std::isfinite(d.radius)) return {};
    const float far = looksAt(d);
    const auto in = [](float at, int most) { return int(std::clamp(at, 0.0f, float(most))); };
    return {in(std::floor(d.x - far), v_.width), in(std::floor(d.y - far), v_.height), in(std::ceil(d.x + far), v_.width), in(std::ceil(d.y + far), v_.height)};
}

bool ScreenSculpt::crosses() const {
    if (strokesOn_ < 2 || asked_.empty()) return false;
    // On the view: all that an earlier dab moved, seen or not, uncovered or in front now, lies within its own reach as the view shows it.
    for (const glm::vec4& o : others_) {
        const glm::vec3 at = toPicture(glm::vec3(o));
        const float far = -(v_.view * glm::vec4(glm::vec3(o), 1.0f)).z - o.w; // (its nearest: there it is widest)
        if (!ortho_ && !(far > o.w)) return true; // (the eye is almost in it)
        const float wide = o.w * f_ / (ortho_ ? 1.0f : far);
        for (const Dab& d : asked_)
            if (!(glm::distance(glm::vec2(at), glm::vec2(d.x, d.y)) >= wide + looksAt(d))) return true;
    }
    return false;
}

bool ScreenSculpt::again(ScreenSculpt& to, const Mesh& mesh, size_t each, const Dab& first, const Cast& cast, const Weight& weight) const {
    Rect box = around(first);
    for (const Dab& d : asked_) box.add(around(d));
    if (asked_.empty() || !to.begin(v_, castDepth(v_, box, cast))) return false;
    if (ground_) to.ground(mesh, each, &first, weight);
    for (const Dab& d : asked_) to.dab(d);
    return to.dabs() > 0;
}

ScreenSculpt::Apart ScreenSculpt::apart(const ScreenSculpt& o) const {
    Apart sum;
    if (o.z_.size() != z_.size() || z_.empty()) return sum;
    const float shift = f_ * (ortho_ ? d0_ - o.d0_ : std::log(d0_ / o.d0_)); // (each counts from the nearest thing it shows)
    for (size_t i = 0; i < z_.size(); ++i) {
        const bool here = z_[i] > kBackground, there = o.z_[i] > kBackground;
        if (!here && !there) continue;
        ++sum.pixels;
        if (here != there) {
            ++sum.oneOnly;
            continue;
        }
        const float off = std::abs(z_[i] - o.z_[i] - shift);
        sum.most = std::max(sum.most, off), sum.over += off > 1.0f;
    }
    return sum;
}

} // namespace sf
