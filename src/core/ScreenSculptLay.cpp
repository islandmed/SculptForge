// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A finished stroke on the picture, written onto the mesh: which points it moves and how far (ScreenSculpt::lay).
#include "core/ScreenSculptWeights.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptLeans.h"

#include "core/ThreadPool.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <mutex>

namespace sf {

namespace {

constexpr float kTogether = 0.3f;  // dabs are taken as one up to this share of a whole one
constexpr size_t kSample = 4096;   // points a dab's plane is taken from, about
constexpr size_t kSamples = 1 << 18; // ... all of a stroke's, at most
constexpr size_t kPart = 1 << 14;
constexpr float kOff = 0.25f;      // radii the surface under the pen may lie before or behind what the picture shows

using OnMesh = ScreenSculpt::OnMesh;

// Which dabs reach a place: cells over the stroke's box, each with its dabs in order.
struct Cells {
    glm::vec3 from{0.0f}, to{0.0f};
    float inv = 1.0f;
    glm::ivec3 n{1};
    std::vector<uint32_t> first, at;

    Cells(const std::vector<OnMesh>& dabs, float wider) { // wider: of a dab's radius
        from = glm::vec3(1e30f), to = glm::vec3(-1e30f);
        float widest = 0.0f;
        for (const OnMesh& d : dabs) {
            const float reach = d.reach() * wider;
            from = glm::min(from, d.kernel.center - reach), to = glm::max(to, d.kernel.center + reach);
            widest = std::max(widest, reach);
        }
        const glm::vec3 box = to - from;
        const float cell = std::max({widest / 3.0f, std::max({box.x, box.y, box.z}) / 48.0f, 1e-20f});
        inv = 1.0f / cell;
        n = glm::ivec3(box * inv) + 1;
        std::vector<std::vector<uint32_t>> in(size_t(n.x) * size_t(n.y) * size_t(n.z));
        for (size_t k = 0; k < dabs.size(); ++k) {
            const PlaneKernel& d = dabs[k].kernel;
            const float reach = dabs[k].reach() * wider;
            const glm::ivec3 a = cell3(d.center - reach), b = cell3(d.center + reach);
            for (int z = a.z; z <= b.z; ++z)
                for (int y = a.y; y <= b.y; ++y)
                    for (int x = a.x; x <= b.x; ++x) {
                        const glm::vec3 c = from + glm::vec3(x, y, z) * cell, gap = d.center - glm::clamp(d.center, c, c + cell);
                        if (glm::dot(gap, gap) < reach * reach * 1.001f) in[index({x, y, z})].push_back(uint32_t(k)); // (a hair more: the cells' borders are rounded)
                    }
        }
        first.reserve(in.size() + 1);
        first.push_back(0);
        for (const auto& list : in) at.insert(at.end(), list.begin(), list.end()), first.push_back(uint32_t(at.size()));
    }
    glm::ivec3 cell3(const glm::vec3& p) const { return glm::clamp(glm::ivec3((p - from) * inv), glm::ivec3(0), n - 1); }
    size_t index(const glm::ivec3& c) const { return (size_t(c.z) * size_t(n.y) + size_t(c.y)) * size_t(n.x) + size_t(c.x); }
    // The cell of a point, or none where no dab reaches at first (only what a dab reaches moves, so then none ever does).
    bool start(const glm::vec3& p, size_t& cell) const {
        if (!(p.x >= from.x && p.y >= from.y && p.z >= from.z && p.x <= to.x && p.y <= to.y && p.z <= to.z)) return false;
        cell = index(cell3(p));
        return first[cell] < first[cell + 1];
    }
    // p through the dabs, and with `image` through their images too, each dab's two moves together, in the dabs' order.
    void through(const std::vector<OnMesh>& dabs, ScreenSculpt::Point& p, bool normals, const glm::vec3& leans, const OnMesh::Image& image) const {
        struct List {
            size_t cell = ~size_t(0);
            const uint32_t *next = nullptr, *end = nullptr;
        } own, other;
        const auto go = [&](List& l, const glm::vec3& x, uint32_t from) { // to the first dab from `from` on that reaches the cell of x
            const size_t c = index(cell3(x));
            if (c != l.cell) l.cell = c, l.end = at.data() + first[c + 1], l.next = std::lower_bound(at.data() + first[c], l.end, from);
        };
        go(own, p.x, 0), go(other, image.copy->point(p.x), 0);
        while (own.next != own.end || other.next != other.end) {
            const uint32_t k = std::min(own.next != own.end ? *own.next : ~0u, other.next != other.end ? *other.next : ~0u);
            if (own.next != own.end && *own.next == k) ++own.next;
            if (other.next != other.end && *other.next == k) ++other.next;
            if (dabs[k].take(p, normals, leans, &image)) go(own, p.x, k + 1), go(other, image.copy->point(p.x), k + 1);
        }
    }
};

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
    if (farBehind > 0.0f && kernel.type == BrushType::Clay) {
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
    if (kernel.type != BrushType::Clay) return;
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
    if (rule || (kernel.type == BrushType::Clay && (farBehind > 0.0f || (others && uneven && otherFarBehind > 0.0f))) || (kernel.type == BrushType::Clay && ((mine && kernel.byStart(p.from) > 0.0f) || (others && far.byStart(image->copy->point(p.from)) > 0.0f))))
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

// A point of no triangle: no brush reaches it on the mesh (its tree has the triangles' points only), and nobody sees it.
bool loose(const Mesh& mesh, uint32_t v) {
    const auto ring = mesh.neighbors(v);
    return ring.begin() == ring.end();
}

// One of `one` points, by its number alone, so it leans no way.
bool scattered(uint32_t v, size_t one) { return one <= 1 || (uint64_t(v) * 0x9E3779B97F4A7C15ull >> 32) % one == 0; }

} // namespace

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
    // With an image each point brings its twin, chosen by the lower number of the two: the sums of both sides have the same terms in the same order.
    const Twins* const twins = twice_ && scratch->twins && scratch->twins->fits(*mesh, copy_) ? scratch->twins : nullptr;
    const auto take = [&](size_t one) {
        std::vector<std::vector<uint32_t>> parts((reached.size() + kPart - 1) / kPart);
        poolFor(reached.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i)
                if (const uint32_t v = twins ? std::min(reached[i], twins->at(*mesh, reached[i])) : reached[i]; scattered(v, one)) parts[b / kPart].push_back(v);
        }, kPart);
        g.pos.clear(), g.nrm.clear(), g.who.clear();
        const auto put = [&](uint32_t v) { g.pos.push_back(mesh->positions[v]), g.nrm.push_back(mesh->normals[v]), g.who.push_back(v); };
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
        const glm::vec3 at = d.from == OnMesh::From::Asked ? d.kernel.center : steady(steadier, meanPlace(g, d, true), d.kernel.r); // (asked of the mesh: that is the place)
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

uint32_t levelOf(size_t each) {
    uint32_t level = 0;
    while (level < 31 && (size_t(2) << level) <= each) ++level;
    return level;
}

} // namespace

void ScreenSculpt::Taken::start(const Mesh& mesh, size_t every) {
    const uint32_t level = levelOf(every);
    who.clear(), pos.clear(), nrm.clear();
    each = size_t(1) << level, points = mesh.vertexCount(), stamp = mesh.dirty() ? 0 : mesh.changeStamp, parted = false;
    const size_t rows = (points + each - 1) >> level;
    who.reserve(rows), pos.reserve(rows), nrm.reserve(rows);
}

bool ScreenSculpt::Taken::take(const Mesh& mesh, size_t more) {
    if (!holds(mesh, each)) return false;
    const uint32_t level = levelOf(each);
    const size_t rows = (points + each - 1) >> level, from = who.size(), to = std::min(rows, from + more);
    who.resize(to), pos.resize(to), nrm.resize(to);
    std::atomic<bool> some{false};
    poolFor(to - from, [&](size_t b, size_t e) {
        bool any = false;
        for (size_t i = from + b; i < from + e; ++i) {
            const uint32_t v = chosen(i, level, points);
            who[i] = v, pos[i] = mesh.positions[v], nrm[i] = mesh.normals[v];
            any = any || loose(mesh, v);
        }
        if (any) some = true;
    }, 1 << 14);
    parted = parted || some;
    return to == rows;
}

bool ScreenSculpt::Taken::holds(const Mesh& mesh, size_t every) const {
    return stamp != 0 && stamp == mesh.changeStamp && !mesh.dirty() && each == size_t(1) << levelOf(every) && points == mesh.vertexCount() && mesh.normals.size() == points;
}

void ScreenSculpt::ground(const Mesh& mesh, size_t each, const Dab* brush, const Weight& weight, bool edges, const std::function<void(uint32_t, glm::vec3&, glm::vec3&)>& shown,
                          Taken* taken, const Twins* twins, const Weight& imageWeight) {
    constexpr size_t kAim = 1500, kDense = size_t(1) << 20; // under the brush (up to twice as many and a margin); of the denser ones, at most
    ground_.reset(), planned_ = false;
    if (mesh.vertexCount() == 0 || mesh.normals.size() != mesh.vertexCount()) return;
    auto g = std::make_shared<Ground>();
    const uint32_t level = levelOf(each);
    const size_t n = mesh.vertexCount(), rows = (n + (size_t(1) << level) - 1) >> level;
    const auto put = [&](size_t i, uint32_t v) {
        g->who[i] = v, g->pos[i] = mesh.positions[v], g->nrm[i] = mesh.normals[v];
        if (shown) shown(v, g->pos[i], g->nrm[i]);
    };
    const auto size = [&](size_t to) { g->who.resize(to), g->pos.resize(to), g->nrm.resize(to); };
    g->each = g->thin = size_t(1) << level;
    const auto t0 = std::chrono::steady_clock::now();
    const auto spent = [&] { return std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count(); };
    bool whole = false; // none of the thin ones is of no triangle: looked at already
    if (taken && !shown && taken->holds(mesh, each)) {
        taken->take(mesh, rows);
        whole = !taken->parted;
        g->who = std::move(taken->who), g->pos = std::move(taken->pos), g->nrm = std::move(taken->nrm);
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
        if (picker_ && !shown && !twice_ && picker_->holds()) { // (what a dab needs is asked when its turn comes: gather())
            asking_ = {};
            asking_.mesh = &mesh, asking_.edges = edges, asking_.level = dense;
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
                glm::vec3 p = mesh.positions[v], normal;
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
            if (!loose(mesh, g->who[i])) g->who[kept] = g->who[i], g->pos[kept] = g->pos[i], g->nrm[kept] = g->nrm[i], ++kept;
            if (i + 1 == g->dense) dense = kept;
        }
        g->dense = dense;
        size(kept);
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
        poolFor(who.size(), [&](size_t from, size_t to) {
            for (size_t i = from; i < to; ++i) put(i, who[i]);
        }, 1 << 14);
    }
    g->know(mesh, weight, edges, imageWeight);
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
    g.seen = std::move(had->seen), g.past = std::move(had->past), g.images = std::move(had->images), g.held = std::move(had->held), g.strokes = std::move(had->strokes);
    g.first.clear(), g.notes.clear(), g.listRadius = 0.0f;
    points = {};
    planned_ = true, doubted_ = false;
    return true;
}

bool ScreenSculpt::gather(const glm::vec3& center, float reach) {
    Asking& a = asking_;
    if (!a.mesh || !picker_ || !(toldRadius_ > 0.0f)) return false;
    const size_t n = a.mesh->vertexCount();
    const float wide = reach + picker_->moved(center, reach);
    if (!(a.radius > 0.0f && glm::distance(center, a.at) + wide <= a.radius)) { // (twice as far, for the dabs that follow)
        a.at = center, a.radius = 2.0f * wide;
        picker_->within(center, a.radius, a.around);
        std::erase_if(a.around, [&](uint32_t v) { return chosen(v >> a.level, a.level, n) != v || loose(*a.mesh, v); });
        a.radius *= 0.9999f; // (a hair within what was asked, for the rounding)
    }
    Ground& g = a.near;
    g.who.clear(), g.pos.clear(), g.nrm.clear(), g.listRadius = 0.0f;
    const bool weighs = picker_->weighs();
    std::vector<float> weights = std::move(g.weights);
    std::vector<glm::vec3> leans = std::move(g.leans);
    weights.clear(), leans.clear();
    std::vector<uint32_t>& next = g.once;
    next.clear();
    for (const uint32_t v : a.around) {
        const glm::vec3 from = a.mesh->positions[v] - center;
        if (glm::dot(from, from) < wide * wide) next.push_back(v);
    }
    if (weighs) picker_->ask(next);
    for (const uint32_t v : next) {
        const Picker::Stands p = picker_->point(v);
        const glm::vec3 o = p.x - center;
        if (!(glm::dot(o, o) < reach * reach)) continue;
        g.who.push_back(v), g.pos.push_back(p.x), g.nrm.push_back(p.normal);
        if (weighs) weights.push_back(p.weight), leans.push_back(p.lean);
    }
    g.dense = g.who.size(), g.each = g.thin = size_t(1) << a.level;
    g.know(*a.mesh, {}, a.edges);
    g.weights = std::move(weights), g.leans = std::move(leans);
    return true;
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

size_t ScreenSculpt::planeOn(Ground& g, OnMesh& d, bool keep, const glm::vec3* touched, size_t* there) {
    struct Sums {
        glm::dvec3 normal{0.0}, center{0.0};
        // The two sides by themselves, those that face the eye and those that face away: their normals, places (from the centre) and weights.
        glm::dvec3 facing{0.0}, away{0.0}, facingAt{0.0}, awayAt{0.0};
        double facingWeight = 0.0, awayWeight = 0.0;
        double weight = 0.0;
        size_t points = 0;
        Sums& operator+=(const Sums& o) {
            normal += o.normal, center += o.center, facing += o.facing, away += o.away, facingAt += o.facingAt, awayAt += o.awayAt;
            facingWeight += o.facingWeight, awayWeight += o.awayWeight, weight += o.weight, points += o.points;
            return *this;
        }
    };
    constexpr size_t kBlock = 1 << 13;
    PlaneKernel& k = d.kernel;
    const float more = float(g.thin) / float(g.each);
    const auto stands = [&](size_t i) { return i < g.dense ? 1.0f : more; };
    const bool sides = g.twice && g.sides;
    const glm::vec3 center = touched ? *touched : meanPlace(g, d, keep);
    const std::vector<uint32_t>& near = g.near(center, std::max(d.reach(), (1.0f + kOff) * k.r), keep);
    struct Both {
        Sums own, image;
    };
    std::vector<Both> parts((near.size() + kBlock - 1) / kBlock);
    poolFor(near.size(), [&](size_t b, size_t e) {
        Both s;
        const auto add = [&](Sums& to, size_t i, const glm::vec3& x, const glm::vec3& n) {
            const glm::vec3 o = x - center;
            const float far = glm::dot(o, o);
            if (!(far < k.r * k.r)) return;
            const float w = brushFalloff(std::sqrt(far), k.r, k.focal) * stands(i);
            to.normal += glm::dvec3(n * w), to.center += glm::dvec3(x * w), to.weight += double(w), ++to.points;
            const float eye = glm::dot(n, -d.ray); // (the image's are mirrored here: the same as facing the mirrored eye there)
            if (eye > 0.0f) to.facing += glm::dvec3(n * w), to.facingAt += glm::dvec3(o * w), to.facingWeight += double(w);
            else if (eye < 0.0f) to.away += glm::dvec3(n * w), to.awayAt += glm::dvec3(o * w), to.awayWeight += double(w);
        };
        for (size_t n = b; n < e; ++n) {
            const uint32_t i = near[n];
            if (!g.gone(i)) add(s.own, i, g.pos[i], g.nrm[i]);
            if (!sides) continue;
            // The image's, each point where its twin is in the order of the pen's. (Exactly the twin's image: its normal too, whose last bits differ from side to side.)
            const uint32_t t = g.twin.empty() ? i : g.twin[i];
            if (g.goneThere(t)) continue;
            const glm::vec3 x = g.copy.point(g.pos[t]);
            add(s.image, t, x, x == g.pos[i] ? g.nrm[i] : g.copy.dir(g.nrm[t]));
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
    // .27 to .30 (Lucy), where today's plane is right.
    const auto side = [&](Sums& of, float& far, float* sheetOut) { // -> OnMesh::side
        glm::vec3 found(1.0f, 0.0f, 0.0f);
        far = 0.0f;
        if (sheetOut) *sheetOut = 0.0f;
        if (!(of.weight > 0.0)) return found;
        const double held = glm::length(of.normal) / of.weight, seen = glm::length(of.facing), unseen = glm::length(of.away);
        found.x = float(held);
        if (!(seen > 0.0 && unseen > 0.0)) return found;
        const auto ramp = [](double from, double to, double x) {
            const double t = std::clamp((x - from) / (to - from), 0.0, 1.0);
            return t * t * (3.0 - 2.0 * t);
        };
        const glm::dvec3 front = of.facing / seen;
        const double behind = glm::dot(of.facingAt / of.facingWeight - of.awayAt / of.awayWeight, front);
        const double sheet = ramp(0.5, 0.6, seen / of.facingWeight) * ramp(0.5, 0.6, unseen / of.awayWeight) * ramp(0.75, 0.85, -glm::dot(front, of.away / unseen)) *
                             ramp(0.0, 0.01 * double(k.r), behind);
        const double take = (1.0 - ramp(0.1, 0.2, held)) * sheet;
        found = {float(held), float(behind / double(k.r)), float(take)};
        if (sheetOut) *sheetOut = float(sheet);
        far = float(take * std::max(behind, 0.0));
        if (take > 0.0) {
            const glm::dvec3 mixed = glm::mix(held > 0.0 ? glm::normalize(of.normal) : front, front, take);
            if (glm::length(mixed) > 1e-6) of.normal = mixed;
            // And the plane's place from the facing side by as much: between the two walls, Clay would find the near one hardly below it.
            // Clay only, whose far points have a plane of their own: Flatten and Trim would pull the far wall all the way through to it.
            if (k.type == BrushType::Clay)
                of.center = glm::mix(of.center / of.weight, glm::dvec3(center) + of.facingAt / of.facingWeight, take) * of.weight;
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
    poolFor(near.size(), [&](size_t b, size_t e) {
        for (size_t n = b; n < e; ++n) {
            const uint32_t i = near[n];
            const glm::vec3 lean = g.leans.empty() ? glm::vec3(0.0f) : g.leans[i];
            Point p{g.pos[i], g.first.empty() ? Point{}.from : g.first[i], g.nrm[i], g.weights.empty() ? 1.0f : g.weights[i], g.who[i], g.notes.empty() ? 0.0f : g.notes[i]};
            const OnMesh::Image image{&g.copy, g.others.empty() ? p.weight : g.others[i], g.otherLeans.empty() ? lean : g.otherLeans[i]};
            const glm::vec3 normal = p.normal;
            const bool carried = d.carry(p, kexp, lean, g.twice ? &image : nullptr);
            if (!g.first.empty()) g.first[i] = p.from;
            if (!carried && p.normal == normal) continue;
            g.pos[i] = p.x, g.nrm[i] = p.normal;
            if (!g.notes.empty()) g.notes[i] = p.note;
        }
    }, 1 << 13);
}

void ScreenSculpt::lay(const Mesh& mesh, Scratch& scratch, std::vector<uint32_t>& points, std::vector<glm::vec3>& moves) {
    points.clear();
    moves.clear();
    layLog_.clear();
    beyond_ = 0;
    if (laid_.empty()) return;
    const std::vector<glm::vec3>& positions = mesh.positions;
    const std::span<const float> weights = scratch.weights.size() == positions.size() ? scratch.weights : std::span<const float>();
    const std::span<const float> others = twice_ && scratch.imageWeights.size() == positions.size() ? scratch.imageWeights : weights; // (the image's)
    const auto t0 = std::chrono::steady_clock::now();
    std::vector<OnMesh> dabs = onMesh(nullptr, nullptr);
    const Cells wide(dabs, planned() ? 1.0f : 1.0f + kOff);
    // What a dab can reach at all. (The brush is a ball around what it touches, seen or not, inside the view or beyond it: as on the mesh.)
    {
        std::vector<std::vector<uint32_t>> parts((positions.size() + kPart - 1) / kPart);
        poolFor(positions.size(), [&](size_t from, size_t to) {
            size_t cell = 0;
            for (size_t i = from; i < to; ++i)
                if (((wide.start(positions[i], cell) && !(weights.size() && weights[i] < 0.0f)) ||
                     (twice_ && wide.start(copy_.point(positions[i]), cell) && !(others.size() && others[i] < 0.0f))) && !loose(mesh, uint32_t(i))) parts[from / kPart].push_back(uint32_t(i));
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
    const Cells cells(dabs, 1.0f);
    const auto t2 = std::chrono::steady_clock::now();
    const bool along = mesh.normals.size() == positions.size(), carries = along && std::any_of(dabs.begin(), dabs.end(), [](const OnMesh& d) { return d.rule && d.rule->normals; });
    struct Part {
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        size_t beyond = 0;
    };
    std::vector<Part> parts((reached.size() + kPart - 1) / kPart);
    poolFor(reached.size(), [&](size_t from, size_t to) {
        Part& out = parts[from / kPart];
        for (size_t i = from; i < to; ++i) {
            const glm::vec3 p = positions[reached[i]];
            size_t cell = cells.index(cells.cell3(p));
            Point at{p, Point{}.from, along ? mesh.normals[reached[i]] : glm::vec3(0.0f, 0.0f, 1.0f), weights.empty() ? 1.0f : weights[reached[i]], reached[i], 0.0f};
            const float other = !twice_ ? 0.0f : others.empty() ? 1.0f : others[reached[i]];
            if (!(at.weight > 0.0f) && !(other > 0.0f)) continue;
            const auto leansOf = [&](std::span<const float> all) { return weightLeans(mesh, [&](uint32_t v) { return all[v]; }, reached[i]); };
            const glm::vec3 lean = carries && !weights.empty() ? leansOf(weights) : glm::vec3(0.0f);
            if (twice_) cells.through(dabs, at, carries, lean, {&copy_, other, others.data() == weights.data() || !carries ? lean : leansOf(others)});
            else for (uint32_t a = cells.first[cell]; a < cells.first[cell + 1]; ++a) {
                const uint32_t k = cells.at[a];
                if (!dabs[k].take(at, carries, lean)) continue;
                if (const size_t now = cells.index(cells.cell3(at.x)); now != cell) { // (it wandered: the dabs after this one that reach the next cell)
                    cell = now;
                    a = uint32_t(std::upper_bound(cells.at.begin() + cells.first[cell], cells.at.begin() + cells.first[cell + 1], k) - cells.at.begin()) - 1;
                }
            }
            const glm::vec3 move = at.x - p;
            if (move == glm::vec3(0.0f)) continue;
            if (!std::isfinite(move.x + move.y + move.z)) {
                ++out.beyond;
                continue;
            }
            out.points.push_back(reached[i]);
            out.moves.push_back(move);
        }
    }, kPart);
    size_t total = 0;
    for (const Part& p : parts) total += p.points.size(), beyond_ += p.beyond;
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
