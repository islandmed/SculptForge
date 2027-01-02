// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A finished stroke on the picture, written onto the mesh: which points it moves and how far (ScreenSculpt::lay).
#include "core/ScreenSculptWeights.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptAhead.h"
#include "core/ScreenSculptPairs.h"
#include "core/ScreenSculptCells.h"
#include "core/ScreenSculptLeans.h"
#include "core/ScreenSculptRide.h"

#include "core/Micro.h"
#include "core/ShownPoint.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <mutex>
#include <utility>

namespace sf {

namespace {

constexpr float kTogether = 0.3f;  // dabs are taken as one up to this share of a whole one
constexpr size_t kSample = 4096;   // points a dab's plane is taken from, about
constexpr size_t kSamples = 1 << 18; // ... all of a stroke's, at most
constexpr size_t kPart = 1 << 14;
constexpr float kOff = 0.25f;      // radii the surface under the pen may lie before or behind what the picture shows

using OnMesh = ScreenSculpt::OnMesh;

} // namespace

const ScreenSculpt::Rule* ScreenSculpt::ruleOf(BrushType brush) {
    switch (brush) {
    // (a brush with a formula of its own: case BrushType::X: return its Rule)
    default: return nullptr;
    }
}

bool ScreenSculpt::takes(BrushType brush) {
    switch (brush) {
    case BrushType::Standard: case BrushType::Clay: case BrushType::Flatten: case BrushType::Trim: case BrushType::Crease: case BrushType::Pinch: case BrushType::SharpCrease: return true;
    default: return ruleOf(brush) != nullptr;
    }
}

// Clay and Flatten pull to a plane from both sides of it: on a thin sheet they would bring both walls onto one, so there they take a far wall's height from
// farBehind further forward. Trim cuts one side only: plain it takes what stands over its plane, which a far wall never does, and needs no shift; inverted it lifts
// what lies under, which a far wall always does, and needs it.
constexpr double kTrimFloor = 0.025; // (of the radius: what a plain Trim leaves of a thin sheet. At .02 ten strokes left a .1 r sheet 9 % where the bar is 10.)
static bool sheetShifts(const PlaneKernel& k) { return k.type == BrushType::Clay || k.type == BrushType::Flatten || (k.type == BrushType::Trim && k.sign < 0.0f); }

float ScreenSculpt::OnMesh::reach() const { return rule ? kernel.r * rule->reach : kernel.r; }

bool ScreenSculpt::OnMesh::offset(const Point& p, glm::vec3& by) const {
    if (!(p.weight > 0.0f)) return false;
    const glm::vec3 o = p.x - kernel.center;
    const float far = glm::dot(o, o), most = reach();
    if (!(far < most * most)) return false;
    if (rule) {
        if (std::isnan(p.from.x)) { // (asked without being moved: no dab has been here, so it stands where the stroke found it)
            Point q = p;
            q.from = q.x;
            by = rule->offset(*this, q);
            p.note = q.note;
        } else
            by = rule->offset(*this, p);
        if (!rule->weighs) by *= p.weight;
        return true;
    }
    float away = std::sqrt(far);
    if (const float t = kernel.byStart(p.from); t > 0.0f) away = glm::length(o + (p.from - p.x) * t);
    glm::vec3 at = p.x; // (where its height is taken; its distance from the dab is the point's own)
    // Which points count as the far side, by which way they face. The rim's side points (at right angles) go with the wall that moves away from them: raising, a
    // hard switch at right angles; carving, they are the far side's already, with a ramp from .3 down to 0. Measured at a .1 r sheet's edge, after the figures.
    if (farBehind > 0.0f && sheetShifts(kernel)) {
        const float d = glm::dot(p.normal, kernel.areaNormal);
        const float t = kernel.sign < 0.0f ? std::clamp((0.3f - d) / 0.3f, 0.0f, 1.0f) : d < 0.0f ? 1.0f : 0.0f;
        at += kernel.areaNormal * (farBehind * t * t * (3.0f - 2.0f * t));
    }
    by = away < kernel.r ? kernel.offsetWith(at, brushFalloff(away, kernel.r, kernel.focal)) * (share * p.weight) : glm::vec3(0.0f);
    return true;
}

bool ScreenSculpt::OnMesh::offset(const Point& p, const Image* image, glm::vec3& by) const {
    if (!image) return offset(p, by);
    const SymCopy& c = *image->copy;
    Point q{c.point(p.x), c.point(p.from), c.dir(p.normal), image->weight, p.index, p.note};
    const float was = p.note;
    glm::vec3 own(0.0f), other(0.0f);
    const bool a = offset(p, own), b = !alone && (uneven ? this->other().offset(q, other) : offset(q, other));
    p.note = was + ((p.note - was) + (q.note - was)); // (whichever comes first: the point's image has them the other way round)
    by = own + c.dir(other);
    return a || b;
}

void ScreenSculpt::OnMesh::remember(Point& p, const Image* image) const {
    if (!std::isnan(p.from.x)) return;
    if (rule) { // (a rule's Point::from is the place as the stroke began: the first a dab asks it at, before any has moved it)
        p.from = p.x;
        return;
    }
    if (kernel.type != BrushType::Clay || !tryKeep) return;
    const auto deep = [](const PlaneKernel& k, const glm::vec3& x) { return k.reaches(x) && k.byStart(x) > 0.0f; };
    if (deep(kernel, p.x)) {
        p.from = p.x;
    } else if (image && !alone) {
        PlaneKernel there = kernel;
        if (uneven) there.areaNormal = otherNormal, there.areaCenter = otherCenter;
        if (deep(there, image->copy->point(p.x))) p.from = p.x;
    }
}

bool ScreenSculpt::OnMesh::take(Point& p, bool normals, const glm::vec3& leans, const Image* image) const {
    remember(p, image);
    glm::vec3 by(0.0f);
    const Point was = p;
    const bool in = offset(p, image, by), held = normals && leans != glm::vec3(0.0f), other = normals && image && image->leans != glm::vec3(0.0f);
    if (!in && !held && !other) return false;
    if (normals) {
        const auto of = [&](Point q, const Image* m) { // (a rule's note is the point's own, not the places' beside it)
            q.note = was.note;
            glm::vec3 there;
            return offset(q, m, there) ? there : glm::vec3(0.0f);
        };
        glm::vec3 t1, t2, more(0.0f), moreOther(0.0f);
        PlaneKernel::tangents(p.normal, t1, t2);
        const float step = 0.01f * kernel.r;
        if (held) {
            Point q = was;
            const float dw = q.weight < 0.5f ? 0.01f : -0.01f;
            q.weight += dw, more = (of(q, image) - by) / dw;
        }
        if (other) {
            Image q = *image;
            const float dw = q.weight < 0.5f ? 0.01f : -0.01f;
            q.weight += dw, moreOther = (of(was, &q) - by) / dw;
        }
        const auto carried = [&](const glm::vec3& t) { // (the move a little further on, against the move here)
            Point q = was;
            q.x += t * step, q.from += t * step;
            const glm::vec3 there = t + (of(q, image) - by) / step + more * glm::dot(leans, t);
            return other ? there + moreOther * glm::dot(image->leans, t) : there;
        };
        const glm::vec3 a = carried(t1), b = carried(t2);
        // (A point the dab doesn't reach, with no move beside it either: nothing is written. Sent through carriedNormal() a normal is made of unit length
        // again and loses its last bits, so a point would depend on which far dabs it was offered.)
        if (!in && a == t1 && b == t2) return false;
        p.normal = PlaneKernel::carriedNormal(a, b, p.normal);
    }
    p.x += by;
    return in;
}

bool ScreenSculpt::OnMesh::carry(Point& p, float kexp, const glm::vec3& leans, const Image* image) const {
    const bool mine = p.weight > 0.0f || leans != glm::vec3(0.0f), others = image && !alone && (image->weight > 0.0f || image->leans != glm::vec3(0.0f));
    if (!mine && !others) return false; // (a held point beside a free one: its normal turns)
    PlaneKernel there; // (the image's, where it has a plane of its own)
    if (others && uneven) there = kernel, there.areaNormal = otherNormal, there.areaCenter = otherCenter;
    const PlaneKernel& far = uneven ? there : kernel;
    remember(p, image);
    if (rule || (sheetShifts(kernel) && (farBehind > 0.0f || (others && uneven && otherFarBehind > 0.0f))) || (kernel.type == BrushType::Clay && ((mine && kernel.byStart(p.from) > 0.0f) || (others && far.byStart(image->copy->point(p.from)) > 0.0f))))
        return take(p, true, leans, image);
    glm::vec3 a, c, by(0.0f), d1(0.0f), d2(0.0f);
    bool in = false;
    PlaneKernel::tangents(p.normal, a, c);
    const auto side = [&](const PlaneKernel& k, const glm::vec3& x, const SymCopy* turn, float weight, const glm::vec3& lean) {
        if (!k.reaches(x)) return;
        glm::vec3 to, t1 = turn ? turn->dir(a) : a, t2 = turn ? turn->dir(c) : c;
        if (!k.offsetAndCarry(x, kexp, to, t1, t2)) return;
        if (turn) to = turn->dir(to), t1 = turn->dir(t1), t2 = turn->dir(t2);
        weight = std::max(weight, 0.0f), in = true;
        by += to * (share * weight), d1 += (t1 - a) * weight + to * glm::dot(lean, a), d2 += (t2 - c) * weight + to * glm::dot(lean, c);
    };
    if (mine) side(kernel, p.x, nullptr, p.weight, leans);
    if (others) side(far, image->copy->point(p.x), image->copy, image->weight, image->leans);
    if (!in) return false;
    p.normal = PlaneKernel::carriedNormal(a + d1 * share, c + d2 * share, p.normal); // (a share of the dab: of its slope too)
    p.x += by;
    return true;
}

namespace {

// One of `one` points, by its number alone, so it leans no way.
bool scattered(uint32_t v, size_t one) { return one <= 1 || (uint64_t(v) * 0x9E3779B97F4A7C15ull >> 32) % one == 0; }

} // namespace

std::vector<ScreenSculpt::OnMesh> ScreenSculpt::settled(size_t from) const {
    std::vector<OnMesh> dabs;
    for (size_t i = from; planned() && i < laid_.size(); ++i) dabs.push_back(laid_[i].mesh);
    return dabs;
}

std::vector<ScreenSculpt::OnMesh> ScreenSculpt::onMesh(const Mesh* mesh, Scratch* scratch) const {
    // A slow pen lays many small shares of a dab close together: they are taken as one.
    std::vector<OnMesh> dabs;
    if (planned()) { // (they had their planes from the mesh as they were laid)
        for (const Laid& l : laid_) dabs.push_back(l.mesh);
        return dabs;
    }
    for (size_t i = 0; i < laid_.size();) {
        const OnMesh& a = laid_[i].mesh;
        size_t end = i + 1;
        float share = a.share;
        if (laid_[i].brush == BrushType::Standard && !a.rule && !(scratch && scratch->apart)) // (the others go toward a plane or a height: their dabs don't add up)
            for (; end < laid_.size(); ++end) {
                const OnMesh& b = laid_[end].mesh;
                const glm::vec3 way = b.kernel.center - a.kernel.center;
                if (b.rule || b.kernel.type != a.kernel.type || b.kernel.invert != a.kernel.invert || b.kernel.focal != a.kernel.focal || share + b.share > kTogether ||
                    std::abs(b.kernel.r - a.kernel.r) > 0.05f * a.kernel.r || glm::dot(way, way) > 0.01f * a.kernel.r * a.kernel.r)
                    break;
                share += b.share;
            }
        OnMesh one = a;
        if (end - i > 1) {
            float r = 0.0f, push = 0.0f, all = 0.0f;
            glm::vec3 center(0.0f), normal(0.0f), area(0.0f);
            for (size_t k = i; k < end; ++k) {
                const OnMesh& b = laid_[k].mesh;
                center += b.kernel.center * b.share, normal += b.kernel.areaNormal * b.share, area += b.kernel.areaCenter * b.share;
                r += b.kernel.r * b.share, push += b.kernel.s * b.share, all += b.share;
            }
            one.kernel.center = center / all, one.kernel.areaCenter = area / all, one.kernel.r = r / all, one.kernel.s = push / all, one.share = all;
            if (const float len = glm::length(normal); len > 1e-12f) one.kernel.areaNormal = normal / len;
        }
        dabs.push_back(one);
        i = end;
    }
    if (!mesh || !scratch || dabs.empty() || mesh->normals.size() != mesh->vertexCount()) return dabs;

    // Even among the points in reach, by their numbers alone, so it leans no way: as many as give the dab that reaches the fewest its share.
    const std::vector<uint32_t>& reached = scratch->reached;
    Ground g;
    const Shown shownAt(*mesh);
    g.sampled = true;
    // With an image each point brings its twin, chosen by the lower number of the two: the sums of both sides have the same terms in the same order.
    const Twins* const twins = twice_ && scratch->twins && scratch->twins->fits(*mesh, copy_) ? scratch->twins : nullptr;
    const auto take = [&](size_t one) {
        std::vector<std::vector<uint32_t>> parts((reached.size() + kPart - 1) / kPart);
        poolFor(reached.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i)
                if (const uint32_t v = twins ? std::min(reached[i], twins->at(*mesh, reached[i])) : reached[i]; scattered(v, one)) parts[b / kPart].push_back(v);
        }, kPart);
        g.pos.clear(), g.nrm.clear(), g.who.clear(), g.was.clear(), g.wasNrm.clear();
        const auto put = [&](uint32_t v) { g.pos.push_back(shownAt(v)), g.nrm.push_back(mesh->normals[v]), g.who.push_back(v); };
        if (!twins) {
            for (const auto& part : parts)
                for (uint32_t v : part) put(v);
            return;
        }
        std::vector<uint32_t> lower; // (both of a pair have named it)
        for (const auto& part : parts) lower.insert(lower.end(), part.begin(), part.end());
        std::sort(lower.begin(), lower.end());
        lower.erase(std::unique(lower.begin(), lower.end()), lower.end());
        g.twin.clear();
        for (uint32_t v : lower) {
            const uint32_t t = twins->at(*mesh, v), at = uint32_t(g.who.size());
            put(v);
            if (t == v) g.twin.push_back(at);
            else put(t), g.twin.push_back(at + 1), g.twin.push_back(at);
        }
    };
    const size_t thin = std::max<size_t>(1, reached.size() / (4 * kSample));
    take(thin);
    std::vector<size_t> count(dabs.size(), 0);
    poolFor(dabs.size(), [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) {
            for (const glm::vec3& x : g.pos) count[k] += glm::distance(x, dabs[k].kernel.center) < dabs[k].reach();
            if (!twice_ || !(planned_ || twins)) continue;
            size_t there = 0; // (the image's plane needs its own)
            const glm::vec3 middle = copy_.point(dabs[k].kernel.center);
            for (const glm::vec3& x : g.pos) there += glm::distance(x, middle) < dabs[k].reach();
            if (there > 0) count[k] = std::min(count[k], there);
        }
    }, 8);
    size_t fewest = reached.size();
    for (size_t c : count) fewest = std::min(fewest, std::max<size_t>(c, 1) * thin);
    g.thin = std::max<size_t>({1, fewest / kSample, reached.size() / kSamples});
    take(g.thin);
    const auto any = [&](auto is) { return std::any_of(dabs.begin(), dabs.end(), is); };
    g.twice = twice_, g.copy = copy_, g.sides = twice_ && (planned_ || twins);
    if (any([](const OnMesh& d) { return d.rule || d.kernel.type == BrushType::Clay; })) g.first.assign(g.pos.size(), Point{}.from);
    if (any([](const OnMesh& d) { return d.rule && d.rule->remembers; })) g.notes.assign(g.pos.size(), 0.0f);
    const auto function = [&](std::span<const float> all) { return all.size() == mesh->vertexCount() ? Weight([all](uint32_t v) { return all[v]; }) : Weight(); };
    g.know(*mesh, function(scratch->weights), any([](const OnMesh& d) { return d.rule && d.rule->edges; }), function(scratch->imageWeights));
    PickSmoother steadier;
    // Dab after dab on the sample: the plane as the dabs before left it, then the dab.
    for (size_t i = 0; i < dabs.size(); ++i) {
        OnMesh& d = dabs[i];
        const glm::vec3 at = d.from == OnMesh::From::Asked ? d.kernel.center : steady(steadier, meanPlace(g, d, true), d.full); // (asked of the mesh: that is the place)
        const bool on = planeOn(g, d, true, &at) > 0; // (nothing of the sample there: what the picture showed)
        if (i > 0)
            if (const glm::vec3 way = d.kernel.center - dabs[i - 1].kernel.center; glm::length(way) > 1e-12f) d.kernel.strokeDir = glm::normalize(way);
        if (on) {
            if (d.rule) d.rule->onPlane(d, g.sample());
            moveGround(g, d);
        }
    }
    return dabs;
}

void ScreenSculpt::Ground::know(const Mesh& mesh, const Weight& of, bool wantEdges, const Weight& ofImage) {
    const bool held = bool(of), apart = twice && bool(ofImage);
    weights.resize(held ? who.size() : 0), leans.resize(held ? who.size() : 0), edges.resize(wantEdges ? who.size() : 0);
    others.resize(apart ? who.size() : 0), otherLeans.resize(apart ? who.size() : 0);
    if (!held && !wantEdges && !apart) return;
    poolFor(who.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            const uint32_t v = who[i];
            if (held) weights[i] = of(v), leans[i] = weightLeans(mesh, of, v);
            if (apart) others[i] = ofImage(v), otherLeans[i] = weightLeans(mesh, ofImage, v);
            if (!wantEdges) continue;
            float least = std::numeric_limits<float>::max();
            for (uint32_t n : mesh.neighbors(v)) least = std::min(least, glm::distance(mesh.positions[n], mesh.positions[v]));
            edges[i] = least < std::numeric_limits<float>::max() ? least : 0.0f;
        }
    }, 1 << 12);
}

namespace {

// The point of row `i` that is taken when each row has 2^level: by going down into one half or the other, by a rule of the numbers alone, so rows of points
// make no pattern.
uint32_t chosen(uint64_t i, uint32_t level, size_t n) {
    uint64_t v = i;
    for (uint32_t l = level; l > 0; --l) v = 2 * v + ((((v << 5) + l) * 0x9E3779B97F4A7C15ull) >> 63);
    return uint32_t(v < n ? v : i << level); // (the last row isn't full)
}

uint64_t heightsOf(const Mesh& m) { return m.micro ? m.micro->revision : 0; }

uint32_t levelOf(size_t each) {
    uint32_t level = 0;
    while (level < 31 && (size_t(2) << level) <= each) ++level;
    return level;
}

// The sets a plane is made of go by quarters between one halving and the next: `step` / 4, rounded up, is the level whose points are all in it, and of the level
// below a quarter, a half or three quarters of the points that are new there, by the row's number. So each set lies in the next denser one.
struct Step {
    uint32_t level, more;
    explicit Step(uint32_t step) : level((step + 3) / 4), more(4 * level - step) {}
    float each() const { return 4.0f * float(size_t(1) << level) / float(4 + more); } // one of so many points
    bool both(uint64_t row) const { return ((((row << 5) + level) * 0xC2B2AE3D27D4EB4Full) >> 62) < more; }
    bool has(uint32_t v, size_t n) const {
        const uint64_t row = uint64_t(v) >> level;
        return chosen(row, level, n) == v || (more > 0 && both(row) && chosen(uint64_t(v) >> (level - 1), level - 1, n) == v);
    }
    // What a walk for this set brings, so that every coarser one lies in it: its points, and those a coarser set falls back on where its last row isn't full
    // (chosen(): i << level, n - 1 without its last bits). They are few, one a level at most.
    bool brings(uint32_t v, size_t n) const {
        const uint32_t low = std::max(level, uint32_t(std::bit_width((uint64_t(n) - 1) ^ v)));
        return has(v, n) || (uint64_t(v) & ((uint64_t(1) << low) - 1)) == 0;
    }
    // Those brings() has besides has(): of ever coarser sets the last row's first point.
    template <class One> void besides(size_t n, One&& one) const {
        uint32_t last = ~0u;
        for (uint32_t l = level; l <= 32; ++l)
            if (const uint32_t v = uint32_t(((uint64_t(n) - 1) >> l) << l); v != last && !has(v, n)) one(last = v);
    }
    size_t rows(size_t n) const { return (n + (size_t(1) << level) - 1) >> level; }
    template <class One> void of(uint64_t row, size_t n, One&& one) const { // the row's points
        const uint32_t v = chosen(row, level, n);
        one(v);
        if (more == 0 || !both(row)) return;
        for (const uint64_t half : {2 * row, 2 * row + 1})
            if ((half << (level - 1)) < n)
                if (const uint32_t w = chosen(half, level - 1, n); w != v) one(w);
    }
    // The coarsest set that has `many` where this one has `few`.
    static uint32_t with(uint32_t step, double few, double many) {
        const double all = few * double(Step(step).each());
        uint32_t s = 4 * 31;
        while (s > 0 && all < many * double(Step(s).each())) --s;
        return s;
    }
};

} // namespace

bool ScreenSculpt::inSet(uint32_t v, uint32_t step, size_t n) { return Step(step).has(v, n); }
bool ScreenSculpt::walkBrings(uint32_t v, uint32_t step, size_t n) { return Step(step).brings(v, n); }
void ScreenSculpt::setNames(uint32_t step, size_t n, uint64_t row, const std::function<void(uint32_t)>& one) {
    const Step set(step);
    for (; row < set.rows(n); ++row) set.of(row, n, one);
    set.besides(n, one);
}

void ScreenSculpt::Taken::start(const Mesh& mesh, size_t every) {
    const uint32_t level = levelOf(every);
    who.clear(), pos.clear(), nrm.clear(), weights.clear(), leans.clear();
    held = mesh.hasMask() || mesh.hasHidden(), faces = mesh.facesStamp;
    each = size_t(1) << level, points = mesh.vertexCount(), stamp = mesh.dirty() ? 0 : mesh.changeStamp, heights = heightsOf(mesh), parted = false;
    const size_t rows = (points + each - 1) >> level;
    who.reserve(rows), pos.reserve(rows), nrm.reserve(rows);
    for (std::vector<glm::vec3>& r : room) r.clear(), r.reserve(rows);
    if (held) weights.reserve(rows), leans.reserve(rows);
}

bool ScreenSculpt::Taken::makeRoom(size_t more) {
    const size_t to = std::min(who.size(), room[0].size() + more);
    for (std::vector<glm::vec3>& r : room) r.resize(to);
    return to == who.size();
}

bool ScreenSculpt::Taken::take(const Mesh& mesh, size_t more) {
    if (!holds(mesh, each)) return false;
    const uint32_t level = levelOf(each);
    const size_t rows = (points + each - 1) >> level, from = who.size(), to = std::min(rows, from + more);
    who.resize(to), pos.resize(to), nrm.resize(to);
    if (held) weights.resize(to), leans.resize(to);
    const auto of = [&mesh](uint32_t v) { return PictureWeights::of(mesh, v); };
    const Shown shownAt(mesh);
    std::atomic<bool> some{false};
    poolFor(to - from, [&](size_t b, size_t e) {
        bool any = false;
        for (size_t i = from + b; i < from + e; ++i) {
            const uint32_t v = chosen(i, level, points);
            who[i] = v, pos[i] = shownAt(v), nrm[i] = mesh.normals[v];
            if (held) weights[i] = of(v), leans[i] = weightLeans(mesh, of, v);
            any = any || loose(mesh, v);
        }
        if (any) some = true;
    }, 1 << 14);
    parted = parted || some;
    return to == rows;
}

bool ScreenSculpt::Taken::holds(const Mesh& mesh, size_t every) const {
    return stamp != 0 && stamp == mesh.changeStamp && heights == heightsOf(mesh) && !mesh.dirty() && faces == mesh.facesStamp && !mesh.facesDirty && each == size_t(1) << levelOf(every) && points == mesh.vertexCount() && mesh.normals.size() == points;
}

void ScreenSculpt::ground(const Mesh& mesh, size_t each, const Dab* brush, const Weight& weight, bool edges, const std::function<void(uint32_t, glm::vec3&, glm::vec3&)>& shown,
                          Taken* taken, const Twins* twins, const Weight& imageWeight) {
    constexpr size_t kAim = 1500, kDense = size_t(1) << 20; // under the brush (up to twice as many and a margin); of the denser ones, at most
    ground_.reset(), planned_ = false;
    if (mesh.vertexCount() == 0 || mesh.normals.size() != mesh.vertexCount()) return;
    auto g = std::make_shared<Ground>();
    g->of = mesh.vertexCount(), planeStep_ = kNoStep, planeShare_ = 1.0f;
    asking_ = {};
    if (picker_ && !shown && picker_->holds() && !Shown(mesh).micro && (!twice_ || (pairs_ && pairs_->fits(mesh, copy_))))
        asking_.could = &mesh, asking_.edges = edges, asking_.twins = twice_ ? pairs_ : nullptr;
    const uint32_t level = levelOf(each);
    const size_t n = mesh.vertexCount(), rows = (n + (size_t(1) << level) - 1) >> level;
    const Shown shownAt(mesh);
    const auto put = [&](size_t i, uint32_t v) {
        g->who[i] = v, g->pos[i] = shownAt(v), g->nrm[i] = mesh.normals[v];
        if (shown) shown(v, g->pos[i], g->nrm[i]);
    };
    const auto size = [&](size_t to) { g->who.resize(to), g->pos.resize(to), g->nrm.resize(to); };
    g->each = g->thin = size_t(1) << level;
    const auto t0 = std::chrono::steady_clock::now();
    const auto spent = [&] { return std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count(); };
    bool whole = false; // none of the thin ones is of no triangle: looked at already
    bool known = false; // what holds them back came with them, and they are still the same points
    if (taken && !shown && taken->holds(mesh, each)) {
        taken->take(mesh, rows);
        whole = !taken->parted;
        g->who = std::move(taken->who), g->pos = std::move(taken->pos), g->nrm = std::move(taken->nrm);
        g->was = std::move(taken->room[0]), g->wasNrm = std::move(taken->room[1]), g->first = std::move(taken->room[2]);
        g->was.clear(), g->wasNrm.clear(), g->first.clear(); // (empty as ever: only their room stays)
        known = weight && taken->held && !edges && !imageWeight;
        if (known) g->weights = std::move(taken->weights), g->leans = std::move(taken->leans);
    } else {
        size(rows);
        poolFor(rows, [&](size_t from, size_t to) {
            for (size_t i = from; i < to; ++i) put(i, chosen(i, level, n));
        }, 1 << 14);
    }
    if (taken) *taken = {};
    g->twice = twice_, g->copy = copy_, g->sides = twice_;
    ground_ = g, planned_ = true;
    groundMs_[0] = spent();
    std::fill(std::begin(denserMs_), std::end(denserMs_), 0.0f);
    float before = groundMs_[0];
    const auto piece = [&](int i) { denserMs_[i] = spent() - before, before += denserMs_[i]; };
    const bool enough = !brush || grounded(*brush);
    piece(0);
    if (!enough) {
        // One of fewer: of all that the view shows and what a brush at its edge reaches beside it. More than a million: round the brush, as far out as that
        // gives. Elsewhere those there are. (Coarse ground: all of them, however few.)
        float x = brush->x, y = brush->y;
        const float r = std::max(brush->radius, 1.0f);
        settle(x, y, r);
        const float at = z_[size_t(int(y)) * size_t(v_.width) + size_t(int(x))], reach = r * (ortho_ ? 1.0f : d0_ * std::exp(-at / f_)) / f_;
        const glm::vec3 middle = inMesh(x, y, at);
        constexpr int kRings = 40;
        std::vector<size_t> within(kRings + 1, 0); // thin ones nearer than reach * 2^(ring / 2), to the brush or to its image
        size_t under[2] = {0, 0};
        const size_t most = twice_ ? 2 * kDense : kDense; // (as many for the image)
        const float beside = 1.5f * r;
        const glm::mat4 see = v_.proj * v_.view;
        const glm::vec2 edge(1.0f + 2.0f * beside / float(v_.width), 1.0f + 2.0f * beside / float(v_.height));
        const auto seen = [&](const glm::vec3& p) {
            const glm::vec4 c = see * glm::vec4(p, 1.0f);
            return c.w > 0.0f && std::abs(c.x) <= c.w * edge.x && std::abs(c.y) <= c.w * edge.y;
        };
        const auto here = [&](const auto& is, const glm::vec3& p) { return is(p) || (twice_ && is(copy_.point(p))); }; // (a point and its twin: both or none)
        size_t inView = 0;
        std::mutex adding;
        poolFor(g->pos.size(), [&](size_t from, size_t to) {
            size_t shows = 0, below[2] = {0, 0};
            std::array<size_t, size_t(kRings) + 1> in{};
            for (size_t i = from; i < to; ++i) {
                const glm::vec3& p = g->pos[i];
                shows += here(seen, p);
                float far = glm::distance(p, middle) / reach;
                below[0] += far < 1.0f;
                if (twice_) {
                    const float there = glm::distance(copy_.point(p), middle) / reach;
                    below[1] += there < 1.0f, far = std::min(far, there);
                }
                ++in[size_t(far < 1.0f ? 0 : std::min(int(2.0f * std::log2(far)) + 1, kRings))];
            }
            const std::lock_guard<std::mutex> lock(adding);
            inView += shows, under[0] += below[0], under[1] += below[1];
            for (size_t i = 0; i < in.size(); ++i) within[i] += in[i];
        }, 1 << 14);
        piece(1);
        uint32_t dense = level;
        const size_t fewest = under[1] > 0 ? std::min(under[0], under[1]) : under[0]; // (none by the image: most likely the model has nothing there)
        // (Counted from few: as many more as that may be off by, or grounded() says no to what was just taken.)
        const float aim = std::max(2000.0f, float(kAim) * (1.0f + 3.0f / std::sqrt(float(std::max<size_t>(fewest, 1)))));
        while (dense > 0 && float(fewest << (level - dense)) < aim) --dense;
        if (asking_.could) { // (what a dab needs is asked when its turn comes: gather())
            asking_.mesh = &mesh;
            g->few = true;
        } else {
        int ring = 2; // (at least two radii)
        size_t in = within[0] + within[1] + within[2];
        while (ring + 1 < kRings && ((in + within[size_t(ring) + 1]) << (level - dense)) <= most) in += within[size_t(++ring)];
        const float wide = reach * std::exp2(0.5f * float(ring));
        const bool all = (inView << (level - dense)) <= most;
        const auto close = [&](const glm::vec3& p) {
            const glm::vec3 o = p - middle;
            return glm::dot(o, o) < wide * wide;
        };
        const auto inside = [&](const glm::vec3& p) { return all ? here(seen, p) : here(close, p); };
        const size_t denser = (n + (size_t(1) << dense) - 1) >> dense;
        std::vector<std::vector<uint32_t>> parts((denser + kPart - 1) / kPart);
        poolFor(denser, [&](size_t from, size_t to) {
            for (size_t i = from; i < to; ++i) {
                const uint32_t v = chosen(i, dense, n);
                glm::vec3 p = shownAt(v), normal;
                if (shown) shown(v, p, normal);
                if (inside(p)) parts[from / kPart].push_back(v);
            }
        }, kPart);
        piece(2);
        // One after the other, as they were walked.
        std::vector<uint32_t> list;
        const auto add = [&](const std::vector<std::vector<uint32_t>>& lists) {
            std::vector<size_t> at(lists.size() + 1, list.size());
            for (size_t i = 0; i < lists.size(); ++i) at[i + 1] = at[i] + lists[i].size();
            list.resize(at.back());
            poolFor(lists.size(), [&](size_t from, size_t to) {
                for (size_t i = from; i < to; ++i) std::copy(lists[i].begin(), lists[i].end(), list.begin() + ptrdiff_t(at[i]));
            }, 1);
        };
        add(parts);
        piece(3);
        g->denseBeside = all ? beside : 0.0f;
        g->dense = list.size(), g->each = size_t(1) << dense, g->denseAt = middle, g->denseRadius = wide;
        parts.assign((rows + kPart - 1) / kPart, {});
        poolFor(rows, [&](size_t from, size_t to) {
            for (size_t i = from; i < to; ++i)
                if (!inside(g->pos[i])) parts[from / kPart].push_back(g->who[i]);
        }, kPart);
        add(parts);
        piece(4);
        size(list.size());
        known = false;
        piece(5);
        poolFor(list.size(), [&](size_t from, size_t to) {
            for (size_t i = from; i < to; ++i) put(i, list[i]);
        }, 1 << 14);
        piece(6);
        }
    }
    groundMs_[1] = spent();
    const size_t look = whole ? g->dense : g->who.size();
    std::vector<uint8_t> parted((look + kPart - 1) / kPart, 0);
    poolFor(look, [&](size_t from, size_t to) {
        for (size_t i = from; i < to && !parted[from / kPart]; ++i) parted[from / kPart] = loose(mesh, g->who[i]);
    }, kPart);
    if (std::any_of(parted.begin(), parted.end(), [](uint8_t p) { return p != 0; })) {
        size_t kept = 0, dense = 0;
        for (size_t i = 0; i < g->who.size(); ++i) {
            if (!loose(mesh, g->who[i])) {
                g->who[kept] = g->who[i], g->pos[kept] = g->pos[i], g->nrm[kept] = g->nrm[i];
                if (known) g->weights[kept] = g->weights[i], g->leans[kept] = g->leans[i];
                ++kept;
            }
            if (i + 1 == g->dense) dense = kept;
        }
        g->dense = dense;
        size(kept);
        if (known) g->weights.resize(kept), g->leans.resize(kept);
    }
    groundMs_[2] = spent();
    if (twice_ && twins && twins->fits(mesh, copy_)) {
        // Each point with its twin. Of two twins only the one with the lower number brings the pair along, so every point of the model is as likely to be here as
        // any other among its like, twin or none.
        const size_t had = g->who.size();
        std::vector<uint32_t> who;
        who.reserve(had + had / 8), g->twin.reserve(had + had / 8);
        size_t dense = 0;
        for (size_t i = 0; i < had; ++i) {
            const uint32_t v = g->who[i], t = twins->at(mesh, v), at = uint32_t(who.size());
            if (t == v) who.push_back(v), g->twin.push_back(at);
            else if (v < t) who.push_back(v), who.push_back(t), g->twin.push_back(at + 1), g->twin.push_back(at);
            if (i + 1 == g->dense) dense = who.size();
        }
        g->dense = dense;
        size(who.size());
        known = false;
        poolFor(who.size(), [&](size_t from, size_t to) {
            for (size_t i = from; i < to; ++i) put(i, who[i]);
        }, 1 << 14);
    }
    if (!known) g->know(mesh, weight, edges, imageWeight);
    const auto held = [](const std::vector<float>& all) { return std::any_of(all.begin(), all.end(), [](float w) { return w >= 0.0f && w < 1.0f; }); };
    g->masked = held(g->weights) || held(g->others);
    g->seen = z_;
    groundMs_[3] = spent();
}

ScreenSculpt::Points ScreenSculpt::pointsNow(const Mesh& mesh, const Press& press) const {
    Points out;
    if (twice_) return out;
    ScreenSculpt at; // (the picture this stroke began with: only to find where the brush is)
    at.v_ = v_, at.back_ = back_, at.ortho_ = ortho_, at.f_ = f_, at.d0_ = d0_, at.z_ = z0_;
    at.ground(mesh, press);
    out.ground_ = std::move(at.ground_), out.strokes_ = strokesOn_ - 1;
    return out;
}

bool ScreenSculpt::through(Points& points, int number) const {
    if (!points || number != points.strokes_ + 1) return false;
    Ground& g = *points.ground_;
    g.was.clear(), g.wasNrm.clear(), g.byPixel.reset(); // (the next stroke's start is where these dabs leave them)
    const std::vector<OnMesh> dabs = onMesh(nullptr, nullptr);
    std::vector<float> kexp;
    glm::vec3 lo(std::numeric_limits<float>::max()), hi(-lo);
    for (const OnMesh& d : dabs) {
        lo = glm::min(lo, d.kernel.center - d.reach()), hi = glm::max(hi, d.kernel.center + d.reach());
        kexp.push_back(std::exp2(2.0f * std::clamp(d.kernel.focal, -1.0f, 1.0f)));
    }
    // (A point no dab has moved yet stands where it did: outside the box it never moves. Each by itself through all of them, as moveGround() has it dab by dab.)
    poolFor(g.pos.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            const glm::vec3 from = g.pos[i];
            if (glm::any(glm::lessThan(from, lo)) || glm::any(glm::greaterThan(from, hi))) continue;
            const glm::vec3 lean = g.leans.empty() ? glm::vec3(0.0f) : g.leans[i];
            Point p{from, Point{}.from, g.nrm[i], g.weights.empty() ? 1.0f : g.weights[i], g.who[i], 0.0f};
            for (size_t k = 0; k < dabs.size(); ++k) dabs[k].carry(p, kexp[k], lean);
            g.pos[i] = p.x, g.nrm[i] = p.normal;
        }
    }, 1 << 14);
    points.strokes_ = number;
    return true;
}

bool ScreenSculpt::goOnWith(Points& points, const Dab& brush) {
    if (!points || !ground_ || twice_ || points.strokes_ + 1 != strokesOn_ || !laid_.empty()) return false;
    const std::shared_ptr<Ground> had = std::exchange(ground_, points.ground_);
    if (!grounded(brush)) {
        ground_ = had;
        return false;
    }
    // (The picture they are looked up in and all the dabs since are the old ones', which no other stroke looks at from here on.)
    Ground& g = *ground_;
    g.seen = std::move(had->seen), g.drawn = had->drawn, g.past = std::move(had->past), g.images = std::move(had->images), g.held = std::move(had->held), g.strokes = std::move(had->strokes);
    g.first.clear(), g.notes.clear(), g.was.clear(), g.wasNrm.clear(), g.listRadius = 0.0f;
    points = {};
    planned_ = true, doubted_ = false;
    return true;
}

// In the order of `key` (one for each, all different, under 2^bits), as std::sort has them, in a tenth of its time: a list is some twenty thousand and more, made anew
// for many a dab. Each goes with its key through as many rounds as the keys have elevens of bits.
template <class Key> static void sorted(std::vector<uint32_t>& all, std::vector<uint64_t>& room, std::vector<uint64_t>& other, int bits, Key&& key) {
    room.resize(all.size()), other.resize(all.size());
    for (size_t i = 0; i < all.size(); ++i) room[i] = uint64_t(key(all[i])) << 32 | all[i];
    if (all.size() < 2048) std::sort(room.begin(), room.end());
    else
        for (int shift = 32; shift < 32 + bits; shift += 11) {
            std::array<uint32_t, 2048> at{};
            for (const uint64_t v : room) ++at[(v >> shift) & 2047u];
            uint32_t sum = 0;
            for (uint32_t& n : at) sum += std::exchange(n, sum);
            for (const uint64_t v : room) other[at[(v >> shift) & 2047u]++] = v;
            room.swap(other);
        }
    for (size_t i = 0; i < all.size(); ++i) all[i] = uint32_t(room[i]);
}

void ScreenSculpt::inOrder(std::vector<uint32_t>& points, uint32_t level, size_t n, std::vector<uint64_t>& room, std::vector<uint64_t>& other) {
    if ((n + (size_t(1) << level) - 1) >> level <= size_t(1) << 18 && level > 0)
        sorted(points, room, other, 20, [&](uint32_t v) {
            const uint64_t row = uint64_t(v) >> level;
            return uint32_t(row * 4 + (chosen(row, level, n) == v ? 0u : 1u + uint32_t((uint64_t(v) >> (level - 1)) & 1u)));
        });
    else sorted(points, room, other, std::bit_width(n), [](uint32_t v) { return v; });
}

bool ScreenSculpt::gather(const glm::vec3& center, float reach, uint32_t step, size_t most, uint32_t finer) {
    const Step set(step);
    const uint32_t level = set.level;
    Asking& a = asking_;
    const Mesh& mesh = *a.mesh;
    const size_t n = mesh.vertexCount();
    const Twins* const twins = a.twins.get();
    const glm::vec3 image = twins ? copy_.point(center) : center;
    const auto near = [&](const glm::vec3& x, float radius) {
        const glm::vec3 o = x - center, there = x - image;
        return glm::dot(o, o) < radius * radius || (twins && glm::dot(there, there) < radius * radius);
    };
    // Every point that may lie in the ball now, or in the image's (Picker::within: by the boxes as the dabs so far leave them, asked anew for every dab).
    // Two bounds, both safe, and a point passes both: the boxes (within) and the way it may have come from where it started (moved). Crease moves little,
    // so the second is far the tighter there; Clay moves much, and there only the boxes hold the number down.
    const auto moved = [&](float radius, size_t since) {
        return twins ? std::max(picker_->moved(center, radius, since), picker_->moved(image, radius, since)) : picker_->moved(center, radius, since);
    };
    const float wide = reach + moved(reach, 0);
    // The list of an earlier dab serves while this one's ball lies inside it, with what the dabs since may have moved: a point here now was in it then.
    const auto serves = [&](const glm::vec3& at, float radius, size_t dabs) {
        return radius > 0.0f && glm::distance(center, at) + reach + moved(reach, dabs) <= radius;
    };
    if (!(a.step == step && serves(a.at, a.radius, a.dabs))) {
        // The walk serves only its own question: the same ball, no dab laid since, any set as coarse as its own or coarser. For another ball it would still hold every
        // point there, but some more besides than a walk of now: they count as asked, and by that count (planeShare_) a later dab would choose another set.
        Asking::Walked& w = a.walked;
        const bool same = w.radius > 0.0f && w.at == center && w.reach == reach && w.dabs == picker_->dabsLaid();
        if (walkAnew || !same || w.step > step) {
            // A walk brings the boxes near the dab through the dabs so far and looks at every point in there, whatever the set. So one for all the sets this dab may ask for.
            // Half a reach to spare for the dabs that follow, where the last one moved little; else they ask anew whatever there is to spare.
            const size_t told = picker_->dabsLaid();
            const float spare = told > 0 && moved(reach, told - 1) < 0.1f * reach ? 0.5f * reach : 0.0f, radius = reach + spare, drift = moved(radius, 0), from = radius + drift;
            // A walk looks at every point in the ball, millions under a wide brush, to keep some ten thousand. A coarse set names its own: where it has fewer than the ball
            // holds, go through the set. By the numbers of points alone, never by the clock: every computer takes the same way.
            // Where no dab has moved anything the set finds all the walk would. Else it finds those that started so far inside that they can't have left the ball,
            // and the walk is for the rim alone: there the boxes say who counts, as they always did, so the list is the same whichever way it was made.
            constexpr size_t kUnderBrush = 1 << 14; // (about what a set has in the ball once it is dense enough)
            const auto fewer = [&](uint32_t s) {
                const Step by(s);
                return by.level > 0 && by.rows(n) <= kUnderBrush << by.level;
            };
            const uint32_t alone = walkAnew ? step : step - std::min(step, finer);
            const bool still = drift == 0.0f && bySets && !walkAnew && fewer(step); // (a set goes by quickly: each its own, none finer than asked for)
            const float known = still ? radius : bySets && !walkAnew && fewer(alone) ? 0.9999f * radius - 1.0001f * drift : 0.0f;
            w.at = center, w.step = still ? step : alone, w.dabs = told, w.reach = reach, w.radius = 0.9999f * radius; // (a hair within what was asked, for the rounding)
            const Step all(w.step);
            const auto keep = [&](uint32_t v) {
                uint32_t t = twins ? twins->at(mesh, v) : v;
                if (t < v) std::swap(v, t); // (the lower one of a pair brings both)
                return all.brings(v, n) && (near(mesh.positions[v], from) || (t != v && near(mesh.positions[t], from))) && !loose(mesh, v);
            };
            w.points.clear();
            std::vector<uint32_t> named; // (some of them the walk of the rim finds too: once in the list, sorted below)
            if (known > 0.0f) {
                const auto look = [&](uint32_t v, std::vector<uint32_t>& to) {
                    const uint32_t t = twins ? twins->at(mesh, v) : v;
                    if (t >= v && (near(mesh.positions[v], known) || (t != v && near(mesh.positions[t], known))) && !loose(mesh, v)) to.push_back(v);
                };
                constexpr size_t kRows = 1 << 12;
                const size_t rows = all.rows(n);
                std::vector<std::vector<uint32_t>> found((rows + kRows - 1) / kRows);
                poolFor(rows, [&](size_t b, size_t e) {
                    for (size_t row = b; row < e; ++row) all.of(row, n, [&](uint32_t v) { look(v, found[b / kRows]); });
                }, kRows);
                for (const auto& of : found) named.insert(named.end(), of.begin(), of.end());
                all.besides(n, [&](uint32_t v) { look(v, named); });
                ++gathered_.sets;
            }
            if (!still) picker_->within(center, radius, keep, w.points, known);
            if (twins && !still) {
                std::vector<uint32_t> there;
                picker_->within(image, radius, keep, there, known);
                w.points.insert(w.points.end(), there.begin(), there.end());
                for (uint32_t& v : w.points) v = std::min(v, twins->at(mesh, v));
            }
            w.points.insert(w.points.end(), named.begin(), named.end());
            gathered_.walks += !still;
        }
        a.at = w.at, a.step = step, a.dabs = w.dabs, a.radius = w.radius;
        a.around.clear();
        // (Sifted for the walk's own set too: it brought a few points besides.)
        constexpr size_t kSift = 1 << 13;
        std::vector<std::vector<uint32_t>> parts((w.points.size() + kSift - 1) / kSift);
        poolFor(w.points.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i)
                if (set.has(w.points[i], n)) parts[b / kSift].push_back(w.points[i]);
        }, kSift);
        for (const auto& of : parts) a.around.insert(a.around.end(), of.begin(), of.end());
        ++gathered_.lists;
        inOrder(a.around, level, n, a.sorting, a.sortedTo);
        a.around.erase(std::unique(a.around.begin(), a.around.end()), a.around.end());
        a.twin.clear();
        if (twins) { // (each beside its twin, as ground() has them: the sums of both sides have the same terms in the same order)
            std::vector<uint32_t> both;
            both.reserve(2 * a.around.size()), a.twin.reserve(2 * a.around.size());
            for (const uint32_t v : a.around) {
                const uint32_t t = twins->at(mesh, v), at = uint32_t(both.size());
                both.push_back(v);
                if (t == v) a.twin.push_back(at);
                else both.push_back(t), a.twin.push_back(at + 1), a.twin.push_back(at);
            }
            a.around = std::move(both);
        }
    }
    Ground& g = a.near;
    g.who.clear(), g.pos.clear(), g.nrm.clear(), g.was.clear(), g.wasNrm.clear(), g.listRadius = 0.0f;
    const bool weighs = picker_->weighs();
    std::vector<float> weights = std::move(g.weights), others = std::move(g.others);
    std::vector<glm::vec3> leans = std::move(g.leans), otherLeans = std::move(g.otherLeans);
    weights.clear(), leans.clear(), others.clear(), otherLeans.clear();
    std::vector<uint32_t>& next = g.once;
    next.clear();
    // Tens of thousands a dab where a stroke is done again, so each is looked at on the threads, and what they found is gathered in the list's own order.
    constexpr size_t kLook = 1024;
    std::vector<uint8_t>& here = a.here;
    here.resize(a.around.size());
    poolFor(a.around.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) here[i] = near(mesh.positions[a.around[i]], wide);
    }, kLook);
    for (size_t i = 0; i < a.around.size(); ++i) { // (of the list, those that may have come here)
        const bool pair = twins && a.twin[i] == i + 1; // (the next one is its twin: both or none)
        if (here[i] || (pair && here[i + 1])) {
            next.push_back(a.around[i]);
            if (pair) next.push_back(a.around[i + 1]);
        }
        i += pair;
    }
    if (next.size() > most) return false;
    gathered_.asked = next.size();
    picker_->ask(next, center, reach);
    if (twins) picker_->ask(next, image, reach);
    g.twice = g.sides = twins != nullptr, g.twin.clear();
    if (twins) g.copy = copy_;
    here.resize(next.size());
    poolFor(next.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) here[i] = near(picker_->place(next[i]), reach);
    }, kLook);
    std::vector<uint32_t>& taken = a.taken; // where in `next` those are that are under the brush, in its order
    taken.clear();
    for (size_t i = 0; i < next.size(); ++i) {
        const bool pair = twins && twins->at(mesh, next[i]) != next[i]; // (the next one is its twin: both or none)
        if (here[i] || (pair && here[i + 1])) {
            const uint32_t at = uint32_t(taken.size());
            taken.push_back(uint32_t(i));
            if (pair) taken.push_back(uint32_t(i + 1));
            if (twins) g.twin.push_back(at + pair);
            if (pair) g.twin.push_back(at);
        }
        i += pair;
    }
    const size_t count = taken.size();
    g.who.resize(count), g.pos.resize(count), g.nrm.resize(count), g.was.resize(count), g.wasNrm.resize(count);
    if (weighs) weights.resize(count), leans.resize(count);
    if (weighs && twins) others.resize(count), otherLeans.resize(count);
    poolFor(count, [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) { // (a normal is asked only here: with many dabs on, most of the list lies outside)
            const uint32_t v = next[taken[k]];
            const Picker::Stands p = picker_->point(v);
            g.who[k] = v, g.pos[k] = p.x, g.nrm[k] = p.normal;
            // The start, for planeOn()'s thin Parts: the mesh stands as the press found it. (A stroke that follows one still waiting for the mesh has no mesh to ask.)
            g.was[k] = mesh.positions[v], g.wasNrm[k] = mesh.normals[v];
            if (weighs) weights[k] = p.weight, leans[k] = p.lean;
            if (weighs && twins) others[k] = p.otherWeight, otherLeans[k] = p.otherLean;
        }
    }, kLook);
    g.of = n, g.dense = g.who.size(), g.each = g.thin = size_t(1) << level;
    g.know(mesh, {}, a.edges);
    g.weights = std::move(weights), g.leans = std::move(leans), g.others = std::move(others), g.otherLeans = std::move(otherLeans);
    gathered_.reached = g.who.size();
    if (heard) heard->push_back(a.around), heard->push_back(next), heard->push_back(g.who);
    return true;
}

bool ScreenSculpt::Ground::kept(size_t i, uint32_t step) const {
    if (step == 0) return true;
    const uint32_t v = twin.empty() ? who[i] : std::min(who[i], who[twin[i]]);
    return Step(step).has(v, of);
}

ScreenSculpt::Under ScreenSculpt::planeUnder(OnMesh& d, const glm::vec3& at, float pixels, bool shown) {
    const OnMesh bare = d;
    const size_t enough = enoughFor(d.kernel.type);
    const Mesh* const was = asking_.mesh;
    const uint32_t least = 4 * levelOf(ground_->each), before = planeStep_;
    const bool asks = picker_ && toldRadius_ > 0.0f;
    // The last dab's set, while this one stands on much the same ground. After a jump it may hold a hundred times too many (sparse ground, then dense: 1.65 of 3.6 million
    // points for one plane): there it begins as a stroke's first does, from the coarsest. A set that is too coarse costs next to nothing.
    const bool anew = before == kNoStep || (!laid_.empty() && glm::distance(at, laid_.back().mesh.kernel.center) > 0.5f * d.kernel.r);
    uint32_t step = anew ? Step::with(0, double(ground_->of), double(enough)) : before;
    Under u;
    size_t fewest = 0;
    // (Counted from few: rather one step too short than one too far.)
    const auto denser = [&] { return step > 0 ? std::min(step - 1, Step::with(step, double(fewest) + 2.0 * std::sqrt(double(fewest)) + 2.0, double(enough))) : 0; };
    // The first set is nearly always too coarse. Of the points that go along it is only counted: a denser one has all of its points and asks their normals anyway.
    bool count = anew && countFirst;
    // Sliding on to denser ground there is no jump: a dab that lists far more than its plane needs takes a coarser set before it asks for any of them. Once: after
    // that it is counted, not reckoned.
    constexpr double kFarTooMany = 3.0;
    bool coarser = anew;
    // How much denser a set the search may end at: from the coarsest it went up to 14 steps on a 3.6 million point head (four to a doubling), from the last dab's one or two.
    constexpr uint32_t kFromCoarsest = 16, kFromLast = 2;
    for (;;) {
        d = bare;
        u.asked = asks && asking_.mesh;
        if (!u.asked) step = std::max(step, least);
        if (d.rule) step &= ~3u; // (a rule is told one of how many it is given: a whole number)
        u.step = step, u.there = 0;
        if (u.asked) { // (a rule may read beside the brush; a plane alone doesn't)
            const float reach = d.rule ? std::max(d.reach(), 1.5f * d.kernel.r) : d.kernel.r;
            if (!gather(at, reach, step, coarser ? ~size_t(0) : size_t(kFarTooMany * double(enough) / double(planeShare_)), anew ? kFromCoarsest : kFromLast)) {
                coarser = true;
                step = std::max(step + 1, Step::with(step, double(asking_.near.once.size()) * double(planeShare_), 1.1 * double(enough)));
                continue;
            }
        } else {
            if (std::exchange(count, false) && step > least && (fewest = countOn(*ground_, d, !shown, at, step)) < enough) {
                ++countedOut;
                step = denser();
                continue;
            }
            upright(d, at, !shown, step);
        }
        u.on = planeOn(u.asked ? asking_.near : *ground_, d, !u.asked && !shown, &at, &u.there, u.asked ? 0 : step);
        u.all = u.asked ? step == 0 : step == least && allThere(d.kernel.center, d.kernel.r, pixels);
        fewest = u.there > 0 ? std::min(u.on, u.there) : u.on;
        if (fewest >= enough || u.all) break;
        if (!u.asked && step == least) { // (no more of them go along)
            if (!asks || !asking_.could) break;
            asking_.mesh = asking_.could;
        }
        step = denser();
    }
    if (!shown && u.asked && gathered_.asked > 0) planeShare_ = std::clamp(float(fewest) / float(gathered_.asked), 0.05f, 1.0f);
    if (shown) asking_.mesh = was, planeStep_ = before;
    else planeStep_ = 2 * fewest >= 3 * enough ? std::max(step, Step::with(step, double(fewest), 1.1 * double(enough))) : step; // (not to and fro between two)
    return u;
}

ScreenSculpt::Rule::Sample ScreenSculpt::sampleUnder(const OnMesh& d, const glm::vec3& at, const Under& u, bool shown) {
    if (u.asked) return asking_.near.sample();
    Ground& g = *ground_;
    if (u.step <= 4 * levelOf(g.each)) return g.sample();
    const uint32_t level = Step(u.step).level;
    Ground& t = thinned_;
    t.who.clear(), t.pos.clear(), t.nrm.clear(), t.weights.clear(), t.edges.clear(), t.dense = 0;
    const float reach = std::max(d.reach(), 1.5f * d.kernel.r);
    for (const uint32_t i : g.near(at, reach, !shown)) {
        if (!g.kept(i, u.step)) continue;
        t.who.push_back(g.who[i]), t.pos.push_back(g.pos[i]), t.nrm.push_back(g.nrm[i]);
        if (!g.weights.empty()) t.weights.push_back(g.weights[i]);
        if (!g.edges.empty()) t.edges.push_back(g.edges[i]);
        if (i < g.dense) t.dense = t.who.size();
    }
    t.of = g.of, t.each = std::max(g.each, size_t(1) << level), t.thin = std::max(g.thin, size_t(1) << level);
    return t.sample();
}

void ScreenSculpt::upright(const OnMesh& d, const glm::vec3& at, bool keep, uint32_t step) {
    if (!picker_ || strokesOn_ != 1 || !picker_->holds()) return;
    Ground& g = *ground_;
    if (step <= 4 * levelOf(g.each)) step = 0;
    const float reach = std::max(d.reach(), (1.0f + kOff) * d.kernel.r), least = d.rule ? reach : d.kernel.r; // (as planeOn() looks; a rule may read beside the brush)
    const auto within = [&](const glm::vec3& x) {
        const glm::vec3 o = x - at;
        return glm::dot(o, o) < least * least;
    };
    const std::vector<uint32_t>& near = g.near(at, reach, keep);
    std::vector<std::vector<uint32_t>> parts((near.size() + kPart - 1) / kPart);
    poolFor(near.size(), [&](size_t b, size_t e) {
        for (size_t n = b; n < e; ++n)
            if (const uint32_t i = near[n]; (within(g.pos[i]) || (g.twice && within(g.copy.point(g.pos[i])))) && g.kept(i, step)) parts[b / kPart].push_back(i);
    }, kPart);
    std::vector<uint32_t> points, numbers;
    for (const auto& p : parts) points.insert(points.end(), p.begin(), p.end());
    for (const uint32_t i : points) numbers.push_back(g.who[i]);
    std::vector<glm::vec3> normals(points.size());
    picker_->normals(numbers, normals.data());
    for (size_t n = 0; n < points.size(); ++n) g.nrm[points[n]] = normals[n];
}

const std::vector<uint32_t>& ScreenSculpt::Ground::near(const glm::vec3& at, float radius, bool keep) {
    if (listRadius > 0.0f && glm::distance(at, listAt) + radius <= listRadius) {
        ask(list, at, radius);
        return list;
    }
    const float wide = keep ? 2.0f * radius : radius;
    std::vector<std::vector<uint32_t>> parts((pos.size() + kPart - 1) / kPart);
    poolFor(pos.size(), [&](size_t b, size_t e) {
        std::vector<uint32_t>& in = parts[b / kPart];
        const auto within = [&](size_t i) {
            const glm::vec3 o = pos[i] - at;
            if (glm::dot(o, o) < wide * wide) return true;
            if (!twice) return false;
            const glm::vec3 there = copy.point(pos[i]) - at;
            return glm::dot(there, there) < wide * wide;
        };
        for (size_t i = b; i < e; ++i)
            if (within(i) || (twice && !twin.empty() && twin[i] != i && within(twin[i]))) in.push_back(uint32_t(i));
    }, kPart);
    std::vector<uint32_t>& out = keep ? list : once;
    out.clear();
    for (const auto& p : parts) out.insert(out.end(), p.begin(), p.end());
    if (keep) listAt = at, listRadius = wide * 0.9999f; // (a hair within what was asked, for the rounding)
    ask(out, at, radius);
    return out;
}

void ScreenSculpt::askAtReach(const Weight& of, const Weight& ofImage, size_t points) {
    if (!ground_) return;
    Ground& g = *ground_;
    g.asked = std::make_shared<Asked>();
    if (g.weights.empty()) g.weights.assign(g.who.size(), 1.0f);
    if (g.twice && g.others.empty()) g.others = g.weights; // (a list of its own from here on: what the pen's eye doesn't see is not hidden from the image's)
    const auto open = [&](Asked::Answers& by) {
        by.reset(static_cast<uint8_t*>(std::calloc(std::max<size_t>(points, 1), 1)));
        if (!by) throw std::bad_alloc();
    };
    if (of) g.asked->of = of, open(g.asked->by);
    if (g.twice && ofImage) g.asked->ofImage = ofImage, open(g.asked->byImage);
}

ScreenSculpt::Weight ScreenSculpt::askedOnce(Weight of, size_t points) {
    const std::shared_ptr<uint8_t> kept(static_cast<uint8_t*>(std::calloc(std::max<size_t>(points, 1), 1)), std::free); // (0: not asked yet)
    if (!kept) throw std::bad_alloc();
    return [of = std::move(of), kept](uint32_t v) {
        uint8_t& a = kept.get()[v];
        if (a == 0) a = of(v) < 0.0f ? 2 : 1;
        return a == 2 ? PictureWeights::kCovered : 1.0f;
    };
}

void ScreenSculpt::Ground::ask(std::span<const uint32_t> in, const glm::vec3& at, float radius) {
    if (!asked) return;
    const auto near = [&](const glm::vec3& p) {
        const glm::vec3 o = p - at;
        return glm::dot(o, o) < radius * radius;
    };
    // The kept answers first; then the points nobody has asked yet, all together: each asks a ray (some 10 us), so on all threads.
    struct New {
        uint32_t i;
        bool image;
    };
    std::vector<std::vector<New>> parts((in.size() + kPart - 1) / kPart);
    poolFor(in.size(), [&](size_t b, size_t e) {
        const auto side = [&](size_t i, bool image, const Weight& of, const Asked::Answers& by, float& weight) {
            if (!by || weight < 0.0f) return;
            const uint8_t kept = by[who[i]];
            if (kept == 2) weight = PictureWeights::kCovered;
            else if (kept == 0 && of) parts[b / kPart].push_back({uint32_t(i), image});
        };
        for (size_t n = b; n < e; ++n) {
            const size_t i = in[n];
            if (near(pos[i])) side(i, false, asked->of, asked->by, weights[i]);
            if (twice && near(copy.point(pos[i]))) side(i, true, asked->ofImage, asked->byImage, others[i]);
        }
    }, kPart);
    std::vector<New> todo;
    for (const auto& p : parts) todo.insert(todo.end(), p.begin(), p.end());
    poolFor(todo.size(), [&](size_t b, size_t e) {
        for (size_t n = b; n < e; ++n) {
            const auto [i, image] = todo[n]; // (a list names a point once, so no two threads write one byte)
            const bool there = !((image ? asked->ofImage : asked->of)(who[i]) < 0.0f);
            (image ? asked->byImage : asked->by)[who[i]] = there ? 1 : 2;
            if (!there) (image ? others[i] : weights[i]) = PictureWeights::kCovered;
        }
    }, 16);
}

glm::vec3 ScreenSculpt::meanPlace(Ground& g, const OnMesh& d, bool keep) {
    const PlaneKernel& k = d.kernel;
    const float more = float(g.thin) / float(g.each);
    const auto stands = [&](size_t i) { return i < g.dense ? 1.0f : more; };
    const auto gone = [&](size_t i) { return !g.weights.empty() && g.weights[i] < 0.0f; };
    glm::vec3 center = k.center;
    const std::vector<uint32_t>& near = g.near(k.center, std::max(d.reach(), (1.0f + kOff) * k.r), keep);
    // Where the pen touches: the surface as the dabs before left it, on the pen's line of sight, near where the picture shows it. (A picture that
    // stands for several strokes moves away from the mesh little by little: there points go along the line of sight, here out of the surface.)
    constexpr float kBeside = 0.1f, kSheet = 0.2f; // radii
    float at = kOff * k.r;
    bool any = false;
    const auto beside = [&](const glm::vec3& x, float& along) { // 0: not there
        const glm::vec3 o = x - k.center;
        along = glm::dot(o, d.ray);
        return 1.0f - (glm::dot(o, o) - along * along) / (kBeside * kBeside * k.r * k.r);
    };
    std::vector<uint32_t> under;
    for (uint32_t i : near) {
        float along;
        if (!(beside(g.pos[i], along) > 0.0f) || std::abs(along) > 2.0f * kOff * k.r || gone(i)) continue;
        under.push_back(i);
        if (!any || std::abs(along) < std::abs(at)) at = along, any = true;
    }
    glm::vec3 middle(0.0f), normal(0.0f);
    float all = 0.0f, out = 0.0f, tilted = 0.0f;
    for (uint32_t i : under) {
        float along;
        const float w = beside(g.pos[i], along) * stands(i);
        if (std::abs(along - at) < kSheet * k.r) {
            middle += g.pos[i] * w, normal += g.nrm[i] * w, all += w;
            if (const float to = glm::dot(g.nrm[i], d.ray); std::abs(to) >= 0.2f) out += w * glm::dot(g.pos[i] - k.center, g.nrm[i]) / to, tilted += w;
        }
    }
    if (const float len = glm::length(normal); all > 0.0f && len > 0.0f)
        if (const float across = glm::dot(normal / len, d.ray); std::abs(across) > 0.2f) {
            // The points' mean lies inside a curve; where their own planes meet the line of sight, outside it by as much: halfway.
            float to = glm::dot(middle / all - k.center, normal / len) / across;
            if (tilted > 0.0f) to = 0.5f * (to + out / tilted);
            center += d.ray * std::clamp(to, -kOff * k.r, kOff * k.r);
        }
    return center;
}

size_t ScreenSculpt::countOn(Ground& g, const OnMesh& d, bool keep, const glm::vec3& center, uint32_t step) {
    const PlaneKernel& k = d.kernel;
    if (step <= 4 * levelOf(g.each)) step = 0;
    const bool sides = g.twice && g.sides;
    const std::vector<uint32_t>& around = g.near(center, std::max(d.reach(), (1.0f + kOff) * k.r), keep);
    struct Many {
        size_t own = 0, image = 0;
        bool holds = false; // one of the pen's own weighs something: else planeOn() has none
    };
    std::vector<Many> parts((around.size() + kPart - 1) / kPart);
    poolFor(around.size(), [&](size_t b, size_t e) {
        Many m;
        const auto far = [&](const glm::vec3& x) {
            const glm::vec3 o = x - center;
            return glm::dot(o, o);
        };
        for (size_t n = b; n < e; ++n) {
            const uint32_t i = around[n], t = !sides || g.twin.empty() ? i : g.twin[i];
            const float own = far(g.pos[i]);
            const bool here = own < k.r * k.r, there = sides && far(g.copy.point(g.pos[t])) < k.r * k.r;
            if ((!here && !there) || !g.kept(i, step)) continue;
            if (here && !g.gone(i)) ++m.own, m.holds = m.holds || brushFalloff(std::sqrt(own), k.r, k.focal) > 0.0f;
            if (there && !g.goneThere(t)) ++m.image;
        }
        parts[b / kPart] = m;
    }, kPart);
    Many all;
    for (const Many& m : parts) all.own += m.own, all.image += m.image, all.holds = all.holds || m.holds;
    if (!all.holds) all.own = 0;
    return all.image > 0 ? std::min(all.own, all.image) : all.own;
}

size_t ScreenSculpt::planeOn(Ground& g, OnMesh& d, bool keep, const glm::vec3* touched, size_t* there, uint32_t step) {
    struct Sums {
        glm::dvec3 normal{0.0}, center{0.0};
        // The two sides by themselves, those that faced the eye as the stroke began and those that faced away: their normals, places (from the centre) and weights.
        glm::dvec3 facing{0.0}, facingAt{0.0};
        // The same as the start found them, which is what a thin Part is told by: a fold the stroke itself made is none.
        glm::dvec3 was{0.0}, wasFacing{0.0}, wasAway{0.0}, wasFacingAt{0.0}, wasAwayAt{0.0};
        double facingWeight = 0.0, awayWeight = 0.0;
        double weight = 0.0;
        size_t points = 0;
        Sums& operator+=(const Sums& o) {
            normal += o.normal, center += o.center, facing += o.facing, facingAt += o.facingAt;
            was += o.was, wasFacing += o.wasFacing, wasAway += o.wasAway, wasFacingAt += o.wasFacingAt, wasAwayAt += o.wasAwayAt;
            facingWeight += o.facingWeight, awayWeight += o.awayWeight, weight += o.weight, points += o.points;
            return *this;
        }
    };
    constexpr size_t kBlock = 1 << 13;
    PlaneKernel& k = d.kernel;
    if (step <= 4 * levelOf(g.each)) step = 0;
    const float of = Step(step).each(), more = std::max(float(g.thin), of) / std::max(float(g.each), of);
    const auto stands = [&](size_t i) { return i < g.dense ? 1.0f : more; };
    const bool sides = g.twice && g.sides;
    // Where the image is rounded (Twins::exactly) two twins hardly ever lie at each other's image to the bit: a hair apart they count as there. Their own normals differ by
    // far more than rounding (a quad's diagonal isn't mirrored), and each side by its own leaned the two planes by 1e-3 against each other.
    const float hair = sides && !Twins::exactly(g.copy) ? 1.0e-4f * k.r : 0.0f;
    const auto sameSpot = [hair](const glm::vec3& a, const glm::vec3& b) {
        const glm::vec3 o = a - b;
        return a == b || glm::dot(o, o) < hair * hair;
    };
    const glm::vec3 center = touched ? *touched : meanPlace(g, d, keep);
    // Those under the brush or its image: listed first, so that the sums below are the same whatever else goes along.
    std::vector<uint32_t> near;
    {
        const std::vector<uint32_t>& around = g.near(center, std::max(d.reach(), (1.0f + kOff) * k.r), keep);
        const auto under = [&](const glm::vec3& x) {
            const glm::vec3 o = x - center;
            return glm::dot(o, o) < k.r * k.r;
        };
        std::vector<std::vector<uint32_t>> lists((around.size() + kPart - 1) / kPart);
        poolFor(around.size(), [&](size_t b, size_t e) {
            for (size_t n = b; n < e; ++n) {
                const uint32_t i = around[n];
                if ((under(g.pos[i]) || (sides && under(g.copy.point(g.pos[g.twin.empty() ? i : g.twin[i]])))) && g.kept(i, step)) lists[b / kPart].push_back(i);
            }
        }, kPart);
        for (const auto& p : lists) near.insert(near.end(), p.begin(), p.end());
    }
    struct Both {
        Sums own, image;
    };
    std::vector<Both> parts((near.size() + kBlock - 1) / kBlock);
    poolFor(near.size(), [&](size_t b, size_t e) {
        Both s;
        const auto add = [&](Sums& to, size_t i, const glm::vec3& x, const glm::vec3& n, const glm::vec3& x0, const glm::vec3& n0) {
            const glm::vec3 o = x - center;
            const float far = glm::dot(o, o);
            if (!(far < k.r * k.r)) return;
            const float w = brushFalloff(std::sqrt(far), k.r, k.focal) * stands(i);
            to.normal += glm::dvec3(n * w), to.center += glm::dvec3(x * w), to.weight += double(w), ++to.points;
            to.was += glm::dvec3(n0 * w);
            const float eye = glm::dot(n0, -d.ray); // (the image's are mirrored here: the same as facing the mirrored eye there)
            const glm::vec3 o0 = x0 - center;
            if (eye > 0.0f) {
                to.facing += glm::dvec3(n * w), to.facingAt += glm::dvec3(o * w), to.facingWeight += double(w);
                to.wasFacing += glm::dvec3(n0 * w), to.wasFacingAt += glm::dvec3(o0 * w);
            } else if (eye < 0.0f)
                to.wasAway += glm::dvec3(n0 * w), to.wasAwayAt += glm::dvec3(o0 * w), to.awayWeight += double(w);
        };
        const bool moved = g.was.size() == g.pos.size();
        const std::vector<glm::vec3> &pos0 = moved ? g.was : g.pos, &nrm0 = moved ? g.wasNrm : g.nrm;
        for (size_t n = b; n < e; ++n) {
            const uint32_t i = near[n];
            if (!g.gone(i)) add(s.own, i, g.pos[i], g.nrm[i], pos0[i], nrm0[i]);
            if (!sides) continue;
            // The image's, each point where its twin is in the order of the pen's. (Exactly the twin's image: its normal too, whose last bits differ from side to side.)
            const uint32_t t = g.twin.empty() ? i : g.twin[i];
            if (g.goneThere(t)) continue;
            const glm::vec3 x = g.copy.point(g.pos[t]), x0 = g.copy.point(pos0[t]);
            add(s.image, t, x, sameSpot(x, g.pos[i]) ? g.nrm[i] : g.copy.dir(g.nrm[t]), x0, sameSpot(x0, pos0[i]) ? nrm0[i] : g.copy.dir(nrm0[t]));
        }
        parts[b / kBlock] = s;
    }, kBlock);
    Sums all, image;
    for (const Both& s : parts) {
        all += s.own, image += s.image;
    }
    if (there) *there = image.points;
    if (!(all.weight > 0.0)) return 0;
    k.center = center;
    // A thin Part has both walls in the brush and their normals cancel: what is left points outward only by a hair, less than the noise of thinned
    // points. There the side is the facing points'. Only there: the walls of a groove cancel too and are no sheet's. A sheet has each side of one mind,
    // the two against each other, and the far one behind the near one, along the facing side's normal (a groove's overhang lies in front of its floor).
    // Every bar is a ramp, so no dab flips. 'Held' ramps from .1 to .2: thinned points toss the side only under about .1 (noise of some .03), and real folds hold
    // .27 to .30 (Lucy), where today's plane is right. All of it is asked of the surface as the stroke's start found it: where a stroke folds the surface over itself
    // the normals cancel as a sheet's do.
    const auto side = [&](Sums& of, float& far, float* sheetOut) { // -> OnMesh::side
        glm::vec3 found(1.0f, 0.0f, 0.0f);
        far = 0.0f;
        if (sheetOut) *sheetOut = 0.0f;
        if (!(of.weight > 0.0)) return found;
        const double held = glm::length(of.was) / of.weight, seen = glm::length(of.wasFacing), unseen = glm::length(of.wasAway);
        found.x = float(held);
        if (!(seen > 0.0 && unseen > 0.0)) return found;
        const auto ramp = [](double from, double to, double x) {
            const double t = std::clamp((x - from) / (to - from), 0.0, 1.0);
            return t * t * (3.0 - 2.0 * t);
        };
        const glm::dvec3 wasFront = of.wasFacing / seen;
        const double behind = glm::dot(of.wasFacingAt / of.facingWeight - of.wasAwayAt / of.awayWeight, wasFront);
        const double sheet = ramp(0.5, 0.6, seen / of.facingWeight) * ramp(0.5, 0.6, unseen / of.awayWeight) * ramp(0.75, 0.85, -glm::dot(wasFront, of.wasAway / unseen)) *
                             ramp(0.0, 0.01 * double(k.r), behind);
        // Standard, the creases and Pinch go without it where the plane is made of the pen's own points (some 16,000): with it they carved through a sheet and parted
        // from today's on lips and the high cap's rim. A plane sampled at the lay is still tossed by a thin Part (the skin under a strap): there they keep it.
        // Clay goes without it everywhere: a cheek with the mouth behind it was taken for a sheet too, and Clay's planes there lay up to 48 degrees off today's. A
        // thin sheet is then taken as today takes it. Flatten (not on the picture yet) and Trim keep it.
        const bool never = k.type == BrushType::Clay;
        const bool plain = never || (!g.sampled && (k.type == BrushType::Standard || k.type == BrushType::Crease || k.type == BrushType::SharpCrease || k.type == BrushType::Pinch));
        const double take = plain ? 0.0 : (1.0 - ramp(0.1, 0.2, held)) * sheet;
        found = {float(held), float(behind / double(k.r)), float(take)};
        if (sheetOut) *sheetOut = float(sheet);
        far = float(take * std::max(behind, 0.0));
        if (take > 0.0) {
            const glm::dvec3 front = glm::length(of.facing) > 0.0 ? glm::normalize(of.facing) : wasFront; // (the plane itself goes with the surface as it is now)
            const glm::dvec3 mixed = glm::mix(glm::length(of.normal) > 0.0 ? glm::normalize(of.normal) : front, front, take);
            if (glm::length(mixed) > 1e-6) of.normal = mixed;
            // And the plane's place from the facing side by as much: between the two walls, Clay would find the near one hardly below it.
            // Trim too: it cuts one side only, so it shifts nothing for the far wall, but its plane's place from both walls would cut the near one down to between them.
            if (k.type == BrushType::Clay || k.type == BrushType::Flatten || k.type == BrushType::Trim)
                of.center = glm::mix(of.center / of.weight, glm::dvec3(center) + of.facingAt / of.facingWeight, take) * of.weight;
            // A floor under plain Trim: each dab cuts a little under its plane, and with the plane on the near wall alone stroke after stroke would walk through the
            // sheet. The cut stays kTrimFloor of the radius off the far wall (which it never moves). Continuous: no dab flips.
            if (k.type == BrushType::Trim && k.sign > 0.0f) {
                const double under = double(k.r) * (kTrimFloor + 0.02 * double(k.s)); // (the cut lies 0.02 s r under the plane's place)
                const double stands = glm::dot(of.center / of.weight - (glm::dvec3(center) + of.wasAwayAt / of.awayWeight), front);
                if (stands < under) of.center += front * (take * (under - stands) * of.weight);
            }
        }
        return found;
    };
    d.side = side(all, d.farBehind, &d.sheet), side(image, d.otherFarBehind, nullptr);
    PlaneKernel::frameFromSums(all.normal, all.center, all.weight, k.viewDir, k.areaNormal, k.areaCenter);
    if (sides) {
        d.alone = !(image.weight > 0.0);
        d.uneven = !d.alone && (image.normal != all.normal || image.center != all.center || image.weight != all.weight);
        if (d.uneven) PlaneKernel::frameFromSums(image.normal, image.center, image.weight, k.viewDir, d.otherNormal, d.otherCenter);
    }
    return all.points;
}

void ScreenSculpt::moveGround(Ground& g, const OnMesh& d) {
    const float kexp = std::exp2(2.0f * std::clamp(d.kernel.focal, -1.0f, 1.0f));
    const std::vector<uint32_t>& near = g.near(d.kernel.center, d.reach(), true);
    if (g.was.size() != g.pos.size()) g.was = g.pos, g.wasNrm = g.nrm; // (before the first move: planeOn judges thin Parts by these)
    std::atomic<float> most{0.0f}; // squared
    poolFor(near.size(), [&](size_t b, size_t e) {
        float farthest = 0.0f;
        for (size_t n = b; n < e; ++n) {
            const uint32_t i = near[n];
            const glm::vec3 lean = g.leans.empty() ? glm::vec3(0.0f) : g.leans[i];
            Point p{g.pos[i], g.first.empty() ? Point{}.from : g.first[i], g.nrm[i], g.weights.empty() ? 1.0f : g.weights[i], g.who[i], g.notes.empty() ? 0.0f : g.notes[i]};
            const OnMesh::Image image{&g.copy, g.others.empty() ? p.weight : g.others[i], g.otherLeans.empty() ? lean : g.otherLeans[i]};
            const glm::vec3 normal = p.normal;
            const bool carried = d.carry(p, kexp, lean, g.twice ? &image : nullptr);
            if (!g.first.empty()) g.first[i] = p.from;
            if (!carried && p.normal == normal) continue;
            farthest = std::max(farthest, glm::dot(p.x - g.pos[i], p.x - g.pos[i]));
            g.pos[i] = p.x, g.nrm[i] = p.normal;
            if (!g.notes.empty()) g.notes[i] = p.note;
        }
        for (float had = most.load(std::memory_order_relaxed); farthest > had && !most.compare_exchange_weak(had, farthest, std::memory_order_relaxed);) {}
    }, 1 << 13);
    g.shifted += std::sqrt(most.load());
}

void ScreenSculpt::lay(const Mesh& mesh, Scratch& scratch, std::vector<uint32_t>& points, std::vector<glm::vec3>& moves, LayAhead* ahead) {
    points.clear();
    moves.clear();
    layLog_.clear();
    beyond_ = keptDeep_ = 0, inPairs_ = false;
    if (laid_.empty()) return;
    const std::vector<glm::vec3>& positions = mesh.positions;
    LayWay way(mesh, scratch, twice_ ? &copy_ : nullptr);
    const auto t0 = std::chrono::steady_clock::now();
    const Shown shownAt(mesh);
    std::vector<OnMesh> dabs = onMesh(nullptr, nullptr);
    way.reads(dabs);
    LayPairs pairs(mesh, scratch.twins, way, dabs);
    inPairs_ = pairs && !pairs.two;
    const bool clay = std::any_of(dabs.begin(), dabs.end(), [](const OnMesh& d) { return !d.rule && d.kernel.type == BrushType::Clay; });
    if (ahead && !shownAt.micro && planned() && ahead->dabs() > 0 && ahead->dabs() <= dabs.size() && ahead->images(image())) { // (settled: the dabs it has been given are these, to the bit)
        const size_t before = ahead->dabs();
        ahead->add(dabs, scratch.stopped);
        if (scratch.stopped && scratch.stopped()) return;
        const auto t1 = std::chrono::steady_clock::now();
        beyond_ = ahead->hand(points, moves, &pairs);
        if (clay) keptDeep_ = ahead->deep();
        const auto ms = [](auto a, auto b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
        char text[192];
        std::snprintf(text, sizeof text, "%zu dabs, %zu of them ahead, the rest %.1f, handed out %.1f", dabs.size(), before, ms(t0, t1), ms(t1, std::chrono::steady_clock::now()));
        layLog_ = text;
        if (beyond_) layLog_ += ", WRONG: " + std::to_string(beyond_) + " points with no number for a way";
        return;
    }
    // (Of two twins one is reckoned for both: where it is in reach the other counts as such too, though it lies a few last bits beside the image.)
    const auto hair = [&](const OnMesh& d) { return pairs ? 4.0f * Twins::within(d.kernel.center + d.reach(), d.kernel.center - d.reach(), copy_.point(d.kernel.center)) + 4.0f * Twins::within(copy_.pivot, copy_.pivot, copy_.pivot) : 0.0f; };
    const DabCells wide(dabs, [&, by = planned() ? way.wider() : 1.0f + kOff](const OnMesh& d) { return d.reach() * by + hair(d); });
    // What a dab can reach at all. (The brush is a ball around what it touches, seen or not, inside the view or beyond it: as on the mesh.)
    {
        std::vector<std::vector<uint32_t>> parts((positions.size() + kPart - 1) / kPart);
        poolFor(positions.size(), [&](size_t from, size_t to) {
            for (size_t i = from; i < to; ++i)
                if (way.near(wide, shownAt(uint32_t(i)), uint32_t(i)) && !loose(mesh, uint32_t(i))) parts[from / kPart].push_back(uint32_t(i));
        }, kPart);
        size_t total = 0;
        for (const auto& p : parts) total += p.size();
        scratch.reached.clear();
        scratch.reached.reserve(total);
        for (const auto& p : parts) scratch.reached.insert(scratch.reached.end(), p.begin(), p.end());
    }
    const std::vector<uint32_t>& reached = scratch.reached;
    const auto t1 = std::chrono::steady_clock::now();
    dabs = onMesh(&mesh, &scratch);
    pairs.planes(dabs);
    inPairs_ = pairs && !pairs.two;
    const DabCells cells(dabs, way.wider());
    const auto t2 = std::chrono::steady_clock::now();
    struct Part {
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        size_t beyond = 0, deep = 0;
    };
    const auto add = [&](Part& out, uint32_t v, const glm::vec3& move) {
        if (move == glm::vec3(0.0f)) return;
        if (!std::isfinite(move.x + move.y + move.z)) return void(++out.beyond);
        out.points.push_back(v), out.moves.push_back(move);
    };
    std::vector<Part> parts;
    const bool rides = shownAt.micro && !twice_; // (a mirrored stroke on a Micro level: its points still go by their own slopes. The app refuses it)
    if (rides) {
        Ride ride(mesh, way.weights, reached);
        ride.through(dabs);
        beyond_ = ride.beyond;
        parts.resize((ride.who.size() + kPart - 1) / kPart);
        poolFor(ride.who.size(), [&](size_t from, size_t to) {
            Part& out = parts[from / kPart];
            for (size_t s = from; s < to; ++s) {
                out.deep += clay && !ride.from.empty() && !std::isnan(ride.from[s].x);
                if (const glm::vec3 move = ride.feet[s] - positions[ride.who[s]]; move != glm::vec3(0.0f)) out.points.push_back(ride.who[s]), out.moves.push_back(move);
            }
        }, kPart);
    } else parts.resize((reached.size() + kPart - 1) / kPart);
    if (rides) {
        // (done above)
    } else if (pairs) {
        // One of two twins goes through the dabs, then the other gets its place; in the points' order.
        std::vector<glm::vec3> by(reached.size(), glm::vec3(0.0f));
        std::vector<uint32_t> with(reached.size());
        std::vector<uint8_t> kept(clay ? reached.size() : 0, 0), parted(pairs.two ? reached.size() : 0, 0);
        poolFor(reached.size(), [&](size_t from, size_t to) {
            for (size_t i = from; i < to; ++i) {
                if (i % 256 == 0 && scratch.stopped && scratch.stopped()) return;
                const uint32_t v = reached[i], t = pairs.with(v);
                with[i] = t == v || pairs.reckoned(v, t) ? v : t;
                if (with[i] != v) continue;
                Point at = way.point(v);
                const glm::vec3 p = at.x;
                way.go(cells, dabs, at);
                if (clay) kept[i] = !std::isnan(at.from.x);
                if (pairs.two) parted[i] = at.parted;
                by[i] = t == v ? pairs.alone(v, at.x - p, at.parted) : at.x - p;
            }
        }, kPart);
        if (scratch.stopped && scratch.stopped()) return;
        std::vector<uint32_t> first(positions.size() / 1024 + 2, 0); // where each 1024 points of the mesh begin in the list
        for (uint32_t v : reached) ++first[v / 1024 + 1];
        for (size_t i = 1; i < first.size(); ++i) first[i] += first[i - 1];
        poolFor(reached.size(), [&](size_t from, size_t to) {
            Part& out = parts[from / kPart];
            for (size_t i = from; i < to; ++i) {
                const uint32_t v = reached[i], t = with[i];
                size_t at = i;
                if (t != v) {
                    const auto end = reached.begin() + ptrdiff_t(first[t / 1024 + 1]), it = std::lower_bound(reached.begin() + ptrdiff_t(first[t / 1024]), end, t);
                    if (it == end || *it != t) continue; // (out of reach: nor does this one move)
                    at = size_t(it - reached.begin());
                }
                if (t != v && pairs.two && parted[at]) { // (by itself)
                    if (i % 256 == 0 && scratch.stopped && scratch.stopped()) return;
                    Point self = way.point(v);
                    const glm::vec3 p = self.x;
                    way.go(cells, dabs, self);
                    out.deep += clay && !std::isnan(self.from.x);
                    add(out, v, self.x - p);
                    continue;
                }
                out.deep += clay && kept[at];
                add(out, v, t == v ? by[i] : pairs.beside(v, t, by[at]));
            }
        }, kPart);
    } else poolFor(reached.size(), [&](size_t from, size_t to) {
        Part& out = parts[from / kPart];
        for (size_t i = from; i < to; ++i) {
            if (i % 256 == 0 && scratch.stopped && scratch.stopped()) return;
            Point at = way.point(reached[i]);
            const glm::vec3 p = at.x;
            way.go(cells, dabs, at);
            out.deep += clay && !std::isnan(at.from.x);
            add(out, reached[i], at.x - p);
        }
    }, kPart);
    if (scratch.stopped && scratch.stopped()) return;
    size_t total = 0;
    for (const Part& p : parts) total += p.points.size(), beyond_ += p.beyond, keptDeep_ += p.deep;
    points.reserve(total);
    moves.reserve(total);
    for (Part& p : parts) {
        points.insert(points.end(), p.points.begin(), p.points.end()), moves.insert(moves.end(), p.moves.begin(), p.moves.end());
        p = {}; // (its memory at once: on a heavy mesh the two together are hundreds of megabytes)
    }
    const auto t3 = std::chrono::steady_clock::now();
    const auto ms = [](auto a, auto b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
    char text[192];
    std::snprintf(text, sizeof text, "%zu dabs as %zu, %zu points in reach %.1f, planes %.1f, moves %.1f", laid_.size(), dabs.size(), reached.size(), ms(t0, t1), ms(t1, t2), ms(t2, t3));
    layLog_ = text;
    if (needsTwins() && !(scratch.twins && scratch.twins->fits(mesh, copy_))) layLog_ += ", WRONG: no list of twins";
    if (scarce_) layLog_ += ", " + std::to_string(scarce_) + " dabs had too few points: planes from the mesh";
    if (beyond_) layLog_ += ", WRONG: " + std::to_string(beyond_) + " points with no number for a way";
}

} // namespace sf
