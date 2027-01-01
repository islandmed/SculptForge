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
#include <utility>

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

bool ScreenSculpt::crosses(size_t first) const {
    if (strokesOn_ < 2 || asked_.size() <= first) return false;
    // On the view: all that an earlier dab moved, seen or not, uncovered or in front now, lies within its own reach as the view shows it.
    const auto near = [&](const glm::vec3& middle, float reach) {
        const glm::vec3 at = toPicture(middle);
        const float far = -(v_.view * glm::vec4(middle, 1.0f)).z - reach; // (its nearest: there it is widest)
        if (!ortho_ && !(far > reach)) return true; // (the eye is almost in it)
        const float wide = reach * f_ / (ortho_ ? 1.0f : far);
        for (size_t i = first; i < asked_.size(); ++i)
            if (const Dab& d = asked_[i]; !(glm::distance(glm::vec2(at), glm::vec2(d.x, d.y)) >= wide + looksAt(d))) return true;
        return false;
    };
    // (With an image of its own: that image comes near a dab just where this one comes near the dab's.)
    for (const glm::vec4& o : others_)
        if (near(glm::vec3(o), o.w) || (twice_ && near(copy_.point(glm::vec3(o)), o.w))) return true;
    return false;
}

ScreenSculpt::Again ScreenSculpt::Anew::begin(ScreenSculpt& to, const std::vector<Dab>& first, const Mesh& mesh, const Press& press, const Cast& cast, std::shared_ptr<Picker> picker) const {
    to.clear();
    to.v_ = view; // (around() asks its size)
    Rect box = press.brush ? to.around(*press.brush) : Rect{};
    for (const Dab& d : first) box.add(to.around(d));
    if (first.empty()) return Again::Nothing;
    // With a mesh to ask, all it takes of a picture is where the press lies: one pixel. (None there: beside an outline it looks round, and has the whole one.)
    const Dab& press1 = press.brush ? *press.brush : first.front();
    const bool asks = !kDrawAtOnce && picker && roams && grounded && !takes && press1.x >= 0.0f && press1.y >= 0.0f && press1.x < float(view.width) && press1.y < float(view.height);
    const Rect one = asks ? Rect{int(press1.x), int(press1.y), int(press1.x) + 1, int(press1.y) + 1} : Rect{};
    const bool spot = asks && to.begin(view, castDepth(view, one, cast));
    if (!spot && !to.begin(view, castDepth(view, box, cast))) return Again::Nothing;
    if (spot) to.later_ = cast;
    to.drew_ = !spot;
    to.cast_ = box, to.picker_ = std::move(picker);
    if (roams) to.roam();
    if (twice && !to.mirror(copy)) return Again::Wrong;
    if (grounded) to.ground(mesh, press); // (doubted: it may have begun where the mesh could give it no points)
    if (to.roams_ != roams || to.twice_ != twice || (takes && !to.takes_)) return Again::Wrong; // (half a stroke lost must never go unsaid)
    return Again::Done;
}

ScreenSculpt::Again ScreenSculpt::again(ScreenSculpt& to, const Mesh& mesh, const Press& press, const Cast& cast, std::shared_ptr<Picker> picker, const std::function<bool()>& stopped) const {
    if (const Again how = anew().begin(to, asked_, mesh, press, cast, std::move(picker)); how != Again::Done) return how;
    for (const Dab& d : asked_) {
        if (stopped && stopped()) return Again::Nothing;
        to.dab(d);
    }
    return to.dabs() > 0 ? Again::Done : Again::Nothing;
}

void ScreenSculpt::draw() {
    if (!later_) return;
    const Cast cast = std::exchange(later_, nullptr);
    drew_ = true;
    for (const Dab& d : asked_) cast_.add(around(d));
    ScreenSculpt whole;
    if (!whole.begin(v_, castDepth(v_, cast_, cast))) return;
    // (Depths count from the nearest thing shown: from here on this picture's, as if it had been there from the start. The dabs so far lie in the mesh's space.)
    d0_ = whole.d0_, z0_ = std::move(whole.z0_), z_ = z0_;
    for (Laid& l : laid_) l.at = toPicture(l.mesh.kernel.center).z;
    if (ground_) ground_->seen = z0_;
    if (laid_.empty()) return;
    layGrid(laid_.front().r);
    for (const Laid& l : laid_) moveGrid(l.mesh);
}

std::vector<float> ScreenSculpt::surfaceIn(const Rect& box) const {
    const size_t w = size_t(box.x1 - box.x0), h = size_t(box.y1 - box.y0);
    std::vector<float> out(w * h);
    if (!roams_) {
        for (size_t y = 0; y < h; ++y) std::copy_n(z_.begin() + ptrdiff_t((size_t(box.y0) + y) * size_t(v_.width) + size_t(box.x0)), w, out.begin() + ptrdiff_t(y * w));
        return out;
    }
    // Its points have left their pixels. On a grid of its own: this one's may be another stroke's too by now, and that one is being painted.
    ScreenSculpt own;
    own.v_ = v_, own.back_ = back_, own.ortho_ = ortho_, own.f_ = f_, own.d0_ = d0_, own.vp_ = vp_;
    own.z0_ = z0_, own.takes_ = takes_, own.aside_ = aside_, own.earlier_ = strokes(), own.roams_ = true;
    float r = 1.0f;
    for (const Laid& l : laid_) r = std::max(r, l.r);
    own.layGrid(r);
    const int count = int(std::max(w, h) / 2) + 1, cx = (box.x0 + box.x1) / 2, cy = (box.y0 + box.y1) / 2, n = 2 * count + 1;
    std::vector<float> all;
    own.surfaceAt(cx, cy, 1, count, all);
    for (size_t y = 0; y < h; ++y) std::copy_n(all.begin() + ptrdiff_t(size_t(box.y0 - (cy - count) + int(y)) * size_t(n) + size_t(box.x0 - (cx - count))), w, out.begin() + ptrdiff_t(y * w));
    return out;
}

ScreenSculpt::Apart ScreenSculpt::apart(const ScreenSculpt& o) const {
    Apart sum;
    const Rect box = !o.cast_.empty() ? o.cast_ : !cast_.empty() ? cast_ : Rect{0, 0, v_.width, v_.height};
    if (o.v_.width != v_.width || o.v_.height != v_.height || box.empty()) return sum;
    const float shift = f_ * (ortho_ ? d0_ - o.d0_ : std::log(d0_ / o.d0_)); // (each counts from the nearest thing it shows)
    const std::vector<float> here = surfaceIn(box), there = o.surfaceIn(box);
    for (size_t i = 0; i < here.size(); ++i) {
        const bool a = here[i] > kBackground, b = there[i] > kBackground;
        if (!a && !b) continue;
        ++sum.pixels;
        if (a != b) {
            ++sum.oneOnly;
            continue;
        }
        const float off = std::abs(here[i] - there[i] - shift);
        sum.most = std::max(sum.most, off), sum.over += off > 1.0f;
    }
    return sum;
}

} // namespace sf
