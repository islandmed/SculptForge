// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A finished stroke on the picture, written onto the mesh: which points it moves and how far (ScreenSculpt::lay).
#include "core/ScreenSculpt.h"

#include "core/ThreadPool.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>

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

bool ScreenSculpt::OnMesh::take(Point& p, bool normals, const glm::vec3& leans) const {
    glm::vec3 by(0.0f);
    const Point was = p;
    const bool in = offset(p, by), held = normals && leans != glm::vec3(0.0f);
    if (!in && !held) return false;
    if (normals) {
        const auto of = [&](Point q) { // (a rule's note is the point's own, not the places' beside it)
            q.note = was.note;
            glm::vec3 there;
            return offset(q, there) ? there : glm::vec3(0.0f);
        };
        glm::vec3 t1, t2, more(0.0f);
        PlaneKernel::tangents(p.normal, t1, t2);
        const float step = 0.01f * kernel.r;
        if (held) {
            Point q = was;
            const float dw = q.weight < 0.5f ? 0.01f : -0.01f;
            q.weight += dw, more = (of(q) - by) / dw;
        }
        const auto carried = [&](const glm::vec3& t) { // (the move a little further on, against the move here)
            Point q = was;
            q.x += t * step, q.from += t * step;
            return t + (of(q) - by) / step + more * glm::dot(leans, t);
        };
        p.normal = PlaneKernel::carriedNormal(carried(t1), carried(t2), p.normal);
    }
    p.x += by;
    return in;
}

namespace {

// How fast the points' weights grow around v, and which way: the steepest plane through its neighbours'.
template <class Of> glm::vec3 weightLeans(const Mesh& mesh, const Of& weight, uint32_t v) {
    const glm::vec3 x = mesh.positions[v];
    const float here = std::max(float(weight(v)), 0.0f);
    glm::vec3 t1, t2;
    PlaneKernel::tangents(mesh.normals[v], t1, t2);
    float aa = 0.0f, ab = 0.0f, bb = 0.0f, ga = 0.0f, gb = 0.0f;
    bool any = false;
    for (uint32_t n : mesh.neighbors(v)) {
        const float dw = std::max(float(weight(n)), 0.0f) - here;
        const glm::vec3 to = mesh.positions[n] - x;
        const float a = glm::dot(to, t1), b = glm::dot(to, t2);
        aa += a * a, ab += a * b, bb += b * b, ga += a * dw, gb += b * dw, any = any || dw != 0.0f;
    }
    const float det = aa * bb - ab * ab;
    if (!any || !(det > 1e-4f * aa * bb)) return glm::vec3(0.0f);
    return t1 * ((ga * bb - gb * ab) / det) + t2 * ((gb * aa - ga * ab) / det);
}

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
    const auto take = [&](size_t one) {
        std::vector<std::vector<uint32_t>> parts((reached.size() + kPart - 1) / kPart);
        poolFor(reached.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i)
                if (scattered(reached[i], one)) parts[b / kPart].push_back(reached[i]);
        }, kPart);
        g.pos.clear(), g.nrm.clear(), g.who.clear();
        for (const auto& part : parts)
            for (uint32_t v : part) g.pos.push_back(mesh->positions[v]), g.nrm.push_back(mesh->normals[v]), g.who.push_back(v);
    };
    const size_t thin = std::max<size_t>(1, reached.size() / (4 * kSample));
    take(thin);
    std::vector<size_t> count(dabs.size(), 0);
    poolFor(dabs.size(), [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k)
            for (const glm::vec3& x : g.pos) count[k] += glm::distance(x, dabs[k].kernel.center) < dabs[k].reach();
    }, 8);
    size_t fewest = reached.size();
    for (size_t c : count) fewest = std::min(fewest, std::max<size_t>(c, 1) * thin);
    g.thin = std::max<size_t>({1, fewest / kSample, reached.size() / kSamples});
    take(g.thin);
    const auto any = [&](auto is) { return std::any_of(dabs.begin(), dabs.end(), is); };
    if (any([](const OnMesh& d) { return d.rule || d.kernel.type == BrushType::Clay; })) g.first = g.pos;
    if (any([](const OnMesh& d) { return d.rule && d.rule->remembers; })) g.notes.assign(g.pos.size(), 0.0f);
    const std::span<const float> given = scratch->weights;
    g.know(*mesh, given.size() == mesh->vertexCount() ? Weight([given](uint32_t v) { return given[v]; }) : Weight(), any([](const OnMesh& d) { return d.rule && d.rule->edges; }));
    PickSmoother steadier;
    // Dab after dab on the sample: the plane as the dabs before left it, then the dab.
    for (size_t i = 0; i < dabs.size(); ++i) {
        OnMesh& d = dabs[i];
        const glm::vec3 at = steady(steadier, meanPlace(g, d, true), d.kernel.r);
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

void ScreenSculpt::Ground::know(const Mesh& mesh, const Weight& of, bool wantEdges) {
    const bool held = bool(of);
    weights.resize(held ? who.size() : 0), leans.resize(held ? who.size() : 0), edges.resize(wantEdges ? who.size() : 0);
    if (!held && !wantEdges) return;
    poolFor(who.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            const uint32_t v = who[i];
            if (held) weights[i] = of(v), leans[i] = weightLeans(mesh, of, v);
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

void ScreenSculpt::ground(const Mesh& mesh, size_t each, const Dab* brush, const Weight& weight, bool edges, const std::function<void(uint32_t, glm::vec3&, glm::vec3&)>& shown, Taken* taken) {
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
    ground_ = g, planned_ = true;
    groundMs_[0] = spent();
    if (brush && !grounded(*brush)) {
        // One of fewer: of all that the view shows and what a brush at its edge reaches beside it. More than a million: round the brush, as far out as that
        // gives. Elsewhere those there are. (Coarse ground: all of them, however few.)
        float x = brush->x, y = brush->y;
        const float r = std::max(brush->radius, 1.0f);
        settle(x, y, r);
        const float at = z_[size_t(int(y)) * size_t(v_.width) + size_t(int(x))], reach = r * (ortho_ ? 1.0f : d0_ * std::exp(-at / f_)) / f_;
        const glm::vec3 middle = inMesh(x, y, at);
        constexpr int kRings = 40;
        std::vector<size_t> within(kRings + 1, 0); // thin ones nearer than reach * 2^(ring / 2)
        const float beside = 1.5f * r;
        const glm::mat4 see = v_.proj * v_.view;
        const glm::vec2 edge(1.0f + 2.0f * beside / float(v_.width), 1.0f + 2.0f * beside / float(v_.height));
        const auto seen = [&](const glm::vec3& p) {
            const glm::vec4 c = see * glm::vec4(p, 1.0f);
            return c.w > 0.0f && std::abs(c.x) <= c.w * edge.x && std::abs(c.y) <= c.w * edge.y;
        };
        size_t inView = 0;
        for (const glm::vec3& p : g->pos) {
            inView += seen(p);
            const float far = glm::distance(p, middle) / reach;
            ++within[size_t(far < 1.0f ? 0 : std::min(int(2.0f * std::log2(far)) + 1, kRings))];
        }
        uint32_t dense = level;
        // (Counted from few: as many more as that may be off by, or grounded() says no to what was just taken.)
        const float aim = std::max(2000.0f, float(kAim) * (1.0f + 3.0f / std::sqrt(float(std::max<size_t>(within[0], 1)))));
        while (dense > 0 && float(within[0] << (level - dense)) < aim) --dense;
        int ring = 2; // (at least two radii)
        size_t in = within[0] + within[1] + within[2];
        while (ring + 1 < kRings && ((in + within[size_t(ring) + 1]) << (level - dense)) <= kDense) in += within[size_t(++ring)];
        const float wide = reach * std::exp2(0.5f * float(ring));
        const bool all = (inView << (level - dense)) <= kDense;
        const auto inside = [&](const glm::vec3& p) {
            if (all) return seen(p);
            const glm::vec3 o = p - middle;
            return glm::dot(o, o) < wide * wide;
        };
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
        std::vector<uint32_t> list;
        for (const auto& p : parts) list.insert(list.end(), p.begin(), p.end());
        g->denseBeside = all ? beside : 0.0f;
        g->dense = list.size(), g->each = size_t(1) << dense, g->denseAt = middle, g->denseRadius = wide;
        for (size_t i = 0; i < rows; ++i)
            if (!inside(g->pos[i])) list.push_back(g->who[i]);
        size(list.size());
        poolFor(list.size(), [&](size_t from, size_t to) {
            for (size_t i = from; i < to; ++i) put(i, list[i]);
        }, 1 << 14);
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
    g->know(mesh, weight, edges);
    g->masked = std::any_of(g->weights.begin(), g->weights.end(), [](float w) { return w >= 0.0f && w < 1.0f; });
    g->seen = z_;
    groundMs_[3] = spent();
}

const std::vector<uint32_t>& ScreenSculpt::Ground::near(const glm::vec3& at, float radius, bool keep) {
    if (listRadius > 0.0f && glm::distance(at, listAt) + radius <= listRadius) return list;
    const float wide = keep ? 2.0f * radius : radius;
    std::vector<std::vector<uint32_t>> parts((pos.size() + kPart - 1) / kPart);
    poolFor(pos.size(), [&](size_t b, size_t e) {
        std::vector<uint32_t>& in = parts[b / kPart];
        for (size_t i = b; i < e; ++i) {
            const glm::vec3 o = pos[i] - at;
            if (glm::dot(o, o) < wide * wide) in.push_back(uint32_t(i));
        }
    }, kPart);
    std::vector<uint32_t>& out = keep ? list : once;
    out.clear();
    for (const auto& p : parts) out.insert(out.end(), p.begin(), p.end());
    if (keep) listAt = at, listRadius = wide * 0.9999f; // (a hair within what was asked, for the rounding)
    return out;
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

size_t ScreenSculpt::planeOn(Ground& g, OnMesh& d, bool keep, const glm::vec3* touched) {
    struct Sums {
        glm::dvec3 normal{0.0}, center{0.0};
        // The two sides by themselves, those that face the eye and those that face away: their normals, places (from the centre) and weights.
        glm::dvec3 facing{0.0}, away{0.0}, facingAt{0.0}, awayAt{0.0};
        double facingWeight = 0.0, awayWeight = 0.0;
        double weight = 0.0;
        size_t points = 0;
    };
    constexpr size_t kBlock = 1 << 13;
    PlaneKernel& k = d.kernel;
    const float more = float(g.thin) / float(g.each);
    const auto stands = [&](size_t i) { return i < g.dense ? 1.0f : more; };
    const auto gone = [&](size_t i) { return !g.weights.empty() && g.weights[i] < 0.0f; };
    const glm::vec3 center = touched ? *touched : meanPlace(g, d, keep);
    const std::vector<uint32_t>& near = g.near(center, std::max(d.reach(), (1.0f + kOff) * k.r), keep);
    std::vector<Sums> parts((near.size() + kBlock - 1) / kBlock);
    poolFor(near.size(), [&](size_t b, size_t e) {
        Sums s;
        for (size_t n = b; n < e; ++n) {
            const uint32_t i = near[n];
            const glm::vec3 o = g.pos[i] - center;
            const float far = glm::dot(o, o);
            if (!(far < k.r * k.r) || gone(i)) continue;
            const float w = brushFalloff(std::sqrt(far), k.r, k.focal) * stands(i);
            s.normal += glm::dvec3(g.nrm[i] * w), s.center += glm::dvec3(g.pos[i] * w), s.weight += double(w), ++s.points;
            const float to = glm::dot(g.nrm[i], -d.ray);
            if (to > 0.0f) s.facing += glm::dvec3(g.nrm[i] * w), s.facingAt += glm::dvec3(o * w), s.facingWeight += double(w);
            else if (to < 0.0f) s.away += glm::dvec3(g.nrm[i] * w), s.awayAt += glm::dvec3(o * w), s.awayWeight += double(w);
        }
        parts[b / kBlock] = s;
    }, kBlock);
    Sums all;
    for (const Sums& s : parts) {
        all.normal += s.normal, all.center += s.center, all.weight += s.weight, all.points += s.points;
        all.facing += s.facing, all.facingAt += s.facingAt, all.facingWeight += s.facingWeight;
        all.away += s.away, all.awayAt += s.awayAt, all.awayWeight += s.awayWeight;
    }
    if (!(all.weight > 0.0)) return 0;
    k.center = center;
    // A thin Part has both walls in the brush and their normals cancel: what is left points outward only by a hair, less than the noise of thinned
    // points. There the side is the facing points'. Only there: the walls of a groove cancel too and are no sheet's. A sheet has each side of one mind,
    // the two against each other, and the far one behind the near one, along the facing side's normal (a groove's overhang lies in front of its floor).
    // Every bar is a ramp, so no dab flips. 'Held' ramps from .1 to .2: thinned points toss the side only under about .1 (noise of some .03), and real folds hold
    // .27 to .30 (Lucy), where today's plane is right.
    const double held = glm::length(all.normal) / all.weight, seen = glm::length(all.facing), unseen = glm::length(all.away);
    d.side = {float(held), 0.0f, 0.0f};
    d.farBehind = d.sheet = 0.0f;
    if (seen > 0.0 && unseen > 0.0) {
        const auto ramp = [](double from, double to, double x) {
            const double t = std::clamp((x - from) / (to - from), 0.0, 1.0);
            return t * t * (3.0 - 2.0 * t);
        };
        const glm::dvec3 front = all.facing / seen;
        const double behind = glm::dot(all.facingAt / all.facingWeight - all.awayAt / all.awayWeight, front);
        const double sheet = ramp(0.5, 0.6, seen / all.facingWeight) * ramp(0.5, 0.6, unseen / all.awayWeight) * ramp(0.75, 0.85, -glm::dot(front, all.away / unseen)) *
                             ramp(0.0, 0.01 * double(k.r), behind);
        const double take = (1.0 - ramp(0.1, 0.2, held)) * sheet;
        d.side = {float(held), float(behind / double(k.r)), float(take)};
        d.sheet = float(sheet);
        d.farBehind = float(take * std::max(behind, 0.0));
        if (take > 0.0) {
            const glm::dvec3 mixed = glm::mix(held > 0.0 ? glm::normalize(all.normal) : front, front, take);
            if (glm::length(mixed) > 1e-6) all.normal = mixed;
            // And the plane's place from the facing side by as much: between the two walls, Clay would find the near one hardly below it.
            // Clay only, whose far points have a plane of their own: Flatten and Trim would pull the far wall all the way through to it.
            if (k.type == BrushType::Clay)
                all.center = glm::mix(all.center / all.weight, glm::dvec3(center) + all.facingAt / all.facingWeight, take) * all.weight;
        }
    }
    PlaneKernel::frameFromSums(all.normal, all.center, all.weight, k.viewDir, k.areaNormal, k.areaCenter);
    return all.points;
}

void ScreenSculpt::moveGround(Ground& g, const OnMesh& d) {
    const PlaneKernel& k = d.kernel;
    const float kexp = std::exp2(2.0f * std::clamp(k.focal, -1.0f, 1.0f));
    const bool byStart = !g.first.empty() && k.type == BrushType::Clay;
    const std::vector<uint32_t>& near = g.near(k.center, d.reach(), true);
    poolFor(near.size(), [&](size_t b, size_t e) {
        for (size_t n = b; n < e; ++n) {
            const uint32_t i = near[n];
            const float weight = g.weights.empty() ? 1.0f : g.weights[i];
            const glm::vec3 lean = g.leans.empty() ? glm::vec3(0.0f) : g.leans[i];
            if (!(weight > 0.0f) && lean == glm::vec3(0.0f)) continue; // (a held point beside a free one: its normal turns)
            if (d.rule || (byStart && k.byStart(g.first[i]) > 0.0f) || (d.farBehind > 0.0f && k.type == BrushType::Clay)) { // (by offset(), the one place)
                Point p{g.pos[i], g.first.empty() ? g.pos[i] : g.first[i], g.nrm[i], weight, g.who[i], g.notes.empty() ? 0.0f : g.notes[i]};
                d.take(p, true, lean);
                g.pos[i] = p.x, g.nrm[i] = p.normal;
                if (!g.notes.empty()) g.notes[i] = p.note;
                continue;
            }
            if (!k.reaches(g.pos[i])) continue;
            glm::vec3 by, t1, t2;
            PlaneKernel::tangents(g.nrm[i], t1, t2);
            const glm::vec3 a = t1, c = t2;
            if (!k.offsetAndCarry(g.pos[i], kexp, by, t1, t2)) continue;
            const float w = std::max(weight, 0.0f);
            g.nrm[i] = PlaneKernel::carriedNormal(a + ((t1 - a) * w + by * glm::dot(lean, a)) * d.share, c + ((t2 - c) * w + by * glm::dot(lean, c)) * d.share, g.nrm[i]); // (a share of the dab: of its slope too)
            g.pos[i] += by * (d.share * w);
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
    const auto t0 = std::chrono::steady_clock::now();
    std::vector<OnMesh> dabs = onMesh(nullptr, nullptr);
    const Cells wide(dabs, planned() ? 1.0f : 1.0f + kOff);
    // What a dab can reach at all. (The brush is a ball around what it touches, seen or not, inside the view or beyond it: as on the mesh.)
    {
        std::vector<std::vector<uint32_t>> parts((positions.size() + kPart - 1) / kPart);
        poolFor(positions.size(), [&](size_t from, size_t to) {
            size_t cell = 0;
            for (size_t i = from; i < to; ++i)
                if (wide.start(positions[i], cell) && !(weights.size() && weights[i] < 0.0f) && !loose(mesh, uint32_t(i))) parts[from / kPart].push_back(uint32_t(i));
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
            Point at{p, p, along ? mesh.normals[reached[i]] : glm::vec3(0.0f, 0.0f, 1.0f), weights.empty() ? 1.0f : weights[reached[i]], reached[i], 0.0f};
            if (!(at.weight > 0.0f)) continue;
            const glm::vec3 lean = carries && !weights.empty() ? weightLeans(mesh, [&](uint32_t v) { return weights[v]; }, reached[i]) : glm::vec3(0.0f);
            for (uint32_t a = cells.first[cell]; a < cells.first[cell + 1]; ++a) {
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
    if (scarce_) layLog_ += ", " + std::to_string(scarce_) + " dabs had too few points: planes from the mesh";
    if (beyond_) layLog_ += ", WRONG: " + std::to_string(beyond_) + " points with no number for a way";
}

} // namespace sf
