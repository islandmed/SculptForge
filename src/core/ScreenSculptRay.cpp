// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculptRay.h"

#include "core/RayTriangle.h"
#include "core/ScreenSculptLeans.h"
#include "core/ShownPoint.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <functional>
#include <array>
#include <limits>
#include <optional>
#include <unordered_map>
#include <vector>

namespace sf {
namespace {

constexpr uint32_t kBoth = 0x80000000u; // on the stack: the node's two children have been looked at
constexpr size_t kPage = 256;
constexpr size_t kBlock = 16; // dabs, in the order laid, under one ball: a point outside it passes them all

struct Ball {
    glm::vec3 center{0.0f};
    float radius = 0.0f; // of everything its dabs reach
};

// A point of the start mesh, as far as it has been taken.
struct Corner {
    glm::vec3 x{0.0f}, normal{0.0f, 0.0f, 1.0f};
    float note = 0.0f;
    uint32_t done = 0; // dabs; 0: not met yet
    bool met = false;
};

// A box round a tree node's triangles: where their corners were when it was last taken from them (or the start's), widened by the dabs since.
struct Around {
    glm::vec3 lo{0.0f}, hi{0.0f};
    uint32_t done = 0; // dabs it has room for
    bool met = false;
};

// No point goes farther by this dab.
float most(const ScreenSculpt::OnMesh& d) {
    const PlaneKernel& k = d.kernel;
    if (d.rule) return d.reach();
    const float s = k.s * d.share;
    switch (k.type) {
    case BrushType::Standard: return s * k.r * 0.06f;
    case BrushType::Crease: return s * k.r * 0.30f;
    case BrushType::Pinch: return s * k.r * 0.20f;
    case BrushType::SharpCrease: return s * k.r * 0.38f;
    default: return (k.r + glm::length(k.center - k.areaCenter) + 0.05f * k.r) * d.share; // toward a plane: no farther than it is
    }
}

bool meets(const glm::vec3& centre, float radius, const glm::vec3& lo, const glm::vec3& hi) {
    const glm::vec3 off = centre - glm::clamp(centre, lo, hi);
    return glm::dot(off, off) < radius * radius;
}

// The box (lo, hi) widened so that it holds wherever this dab can move a point that is in it: each brush's formula (PlaneKernel::offsetWith) with its
// falloff and the point's weight anywhere from 0 to 1. A move along the dab's normal widens the box that way only, and a pull onto its plane no farther
// than to the plane, however many dabs pull.
void widen(const ScreenSculpt::OnMesh& d, glm::vec3& lo, glm::vec3& hi) {
    const PlaneKernel& k = d.kernel;
    const float reach = d.reach();
    glm::vec3 down(0.0f), up(0.0f);
    const auto to = [&](const glm::vec3& a, const glm::vec3& b) { down += glm::min(glm::min(a, b), glm::vec3(0.0f)), up += glm::max(glm::max(a, b), glm::vec3(0.0f)); };
    const glm::vec3 n = k.areaNormal, mid = 0.5f * (lo + hi), half = 0.5f * (hi - lo);
    const float share = d.share, s = k.s;
    // the height over a plane through p, anywhere in the box
    const auto height = [&](const glm::vec3& p, float& least, float& most) {
        const float at = glm::dot(mid - p, n), by = glm::dot(half, glm::abs(n)), far = reach + glm::length(k.center - p);
        least = std::clamp(at - by, -far, far), most = std::clamp(at + by, -far, far);
    };
    // the way from the box to the dab's middle line, times anything from t0 to t1
    const auto in = [&](float t0, float t1, const glm::vec3& along) {
        const glm::vec3 flat = PlaneKernel::flat(k.center - mid, n);
        glm::vec3 by(0.0f);
        for (int j = 0; j < 3; ++j) {
            glm::vec3 axis(0.0f);
            axis[j] = half[j];
            glm::vec3 turned = PlaneKernel::flat(axis, n);
            turned -= along * glm::dot(turned, along);
            by += glm::abs(turned);
        }
        const glm::vec3 middle = flat - along * glm::dot(flat, along);
        const glm::vec3 a = glm::clamp(middle - by, -reach, reach), b = glm::clamp(middle + by, -reach, reach);
        // (a factor below 0 turns the ends about: all four products)
        to(glm::min(glm::min(a * t0, a * t1), glm::min(b * t0, b * t1)), glm::max(glm::max(a * t0, a * t1), glm::max(b * t0, b * t1)));
    };
    float least = 0.0f, most = 0.0f;
    switch (d.rule ? BrushType::Move : k.type) {
    case BrushType::Standard:
        to(glm::vec3(0.0f), n * (k.sign * s * k.r * 0.06f * share));
        break;
    case BrushType::Clay: {
        float over;
        height(k.clayPlane(over), least, most);
        const float u = k.sign > 0.0f ? -std::min(least, 0.0f) : -std::max(most, 0.0f);
        to(glm::vec3(0.0f), n * (u * clayPull(s) * over * share));
        break;
    }
    case BrushType::Flatten:
        height(k.areaCenter, least, most);
        to(-n * (least * s * (k.invert ? -0.5f : 1.0f) * share), -n * (most * s * (k.invert ? -0.5f : 1.0f) * share));
        break;
    case BrushType::Trim:
        height(k.areaCenter - n * (k.sign * k.r * 0.02f * s), least, most);
        to(glm::vec3(0.0f), -n * ((k.sign > 0.0f ? std::max(most, 0.0f) : std::min(least, 0.0f)) * share));
        break;
    case BrushType::Crease:
        to(glm::vec3(0.0f), n * (-k.sign * s * k.r * 0.05f * share));
        in(0.0f, 0.25f * s * share, glm::vec3(0.0f));
        break;
    case BrushType::Pinch:
        in(std::min(0.0f, k.sign * 0.2f * s * share), std::max(0.0f, k.sign * 0.2f * s * share), glm::vec3(0.0f));
        break;
    case BrushType::SharpCrease:
        to(glm::vec3(0.0f), n * (-k.sign * s * k.r * 0.08f * share));
        in(0.0f, 0.3f * s * share, k.strokeDir);
        break;
    default: // a rule: nothing is known but that it reaches no farther than it reaches
        down = glm::vec3(-reach), up = glm::vec3(reach);
        break;
    }
    const glm::vec3 farthest = glm::max(glm::abs(lo), glm::abs(hi));
    const float spare = 1e-6f * (std::max({farthest.x, farthest.y, farthest.z}) + reach); // (a point's way and the box's are summed in another order: their last bits)
    lo += down * 1.001f - spare, hi += up * 1.001f + spare;
}

// A page of the start mesh's points, made as one of them is met.
template <class T> T& paged(std::vector<std::unique_ptr<std::array<T, kPage>>>& pages, uint32_t v) {
    auto& page = pages[v / kPage];
    if (!page) page = std::make_unique<std::array<T, kPage>>();
    return (*page)[v % kPage];
}

} // namespace

struct MeshRay::State {
    const Mesh* start = nullptr;
    const BVH* tree = nullptr;
    std::optional<Shown> shown; // the ray's corners stand there, now and as the stroke began: as lay() has them. at()'s don't (yet)
    ScreenSculpt::Weight weight, atReach;
    struct Held { // what holds a point back: asked once a stroke, the ray's corners and the planes' points alike
        float weight = 1.0f;
        glm::vec3 lean{0.0f};
        bool met = false, leans = false;
    };
    std::vector<std::unique_ptr<std::array<Held, kPage>>> held;
    std::vector<ScreenSculpt::OnMesh> dabs;
    bool carries = false;                 // a rule reads normals
    std::vector<std::unique_ptr<std::array<Corner, kPage>>> pages; // made as they are met: begin() costs next to nothing
    std::unordered_map<uint32_t, Around> nodes;
    uint32_t last = ~0u; // the triangle hit last
    struct Ground { // a plane's point: apart from the ray's corners, which go as lay() takes them
        At at;
        uint32_t done = 0;
        bool met = false;
    };
    std::vector<std::unique_ptr<std::array<Ground, kPage>>> ground;
    std::vector<uint32_t> stack;
    std::vector<Ball> balls; // one per full block

    // `one`(dab) for the dabs from `k` on that can reach x as it is by then; x is `one`'s to move. The others cannot move it, so every bit is as if all were asked.
    template <class One> void through(const glm::vec3& x, size_t k, One&& one) const {
        while (k < dabs.size()) {
            const size_t b = k / kBlock, end = std::min((b + 1) * kBlock, dabs.size());
            if (b < balls.size()) {
                const glm::vec3 o = x - balls[b].center;
                if (glm::dot(o, o) >= balls[b].radius * balls[b].radius) {
                    k = end;
                    continue;
                }
            }
            for (; k < end; ++k) one(dabs[k]);
        }
    }

    float weightOf(uint32_t v) {
        if (!weight && !atReach) return 1.0f;
        Held& h = paged(held, v);
        if (!h.met) {
            h.met = true;
            if (weight) h.weight = weight(v);
            if (atReach && h.weight >= 0.0f && atReach(v) < 0.0f) h.weight = -1.0f;
        }
        return h.weight;
    }
    glm::vec3 leanOf(uint32_t v) {
        if (!weight) return glm::vec3(0.0f);
        Held& h = paged(held, v);
        if (!h.leans) h.leans = true, h.lean = weightLeans(*start, weight, v);
        return h.lean;
    }

    const Corner& corner(uint32_t v) {
        Corner& c = paged(pages, v);
        if (!c.met) {
            c.met = true, c.x = (*shown)(v);
            if (start->normals.size() == start->positions.size()) c.normal = start->normals[v];
        }
        if (c.done == dabs.size()) return c;
        ScreenSculpt::Point p;
        p.x = c.x, p.from = (*shown)(v), p.normal = c.normal, p.index = v, p.note = c.note;
        bool asked = carries; // (as good as every corner a ray looks at lies outside most dabs: nothing asked for those)
        if (asked) p.weight = weightOf(v);
        through(p.x, c.done, [&](const ScreenSculpt::OnMesh& d) {
            if (!asked) {
                const glm::vec3 o = p.x - d.kernel.center;
                if (!(glm::dot(o, o) < d.reach() * d.reach())) return;
                asked = true, p.weight = weightOf(v);
            }
            if (p.weight > 0.0f) d.take(p, carries);
        });
        c.x = p.x, c.normal = p.normal, c.note = p.note, c.done = uint32_t(dabs.size());
        return c;
    }

    // Node n's box with room for every dab added.
    Around& box(uint32_t n) {
        Around& c = nodes[n];
        if (!c.met) {
            const AABB& b = tree->nodeBox(n);
            c.met = true, c.lo = b.min, c.hi = b.max;
            if (shown->micro) { // (the tree's boxes hold the base's points)
                const float room = microNodeRoom(*start, *tree, n) * 1.001f;
                c.lo -= room, c.hi += room;
            }
        }
        size_t k = c.done;
        while (k < dabs.size()) {
            const size_t at = k / kBlock, end = std::min((at + 1) * kBlock, dabs.size());
            if (at < balls.size() && !meets(balls[at].center, balls[at].radius, c.lo, c.hi)) {
                k = end;
                continue;
            }
            for (; k < end; ++k)
                if (meets(dabs[k].kernel.center, dabs[k].reach(), c.lo, c.hi)) widen(dabs[k], c.lo, c.hi);
        }
        c.done = uint32_t(dabs.size());
        return c;
    }
};

MeshRay::MeshRay() = default;
MeshRay::~MeshRay() = default;

void MeshRay::begin(const Mesh& start, const BVH& tree, const ScreenSculpt::Weight& weight, const ScreenSculpt::Weight& atReach) {
    s_ = std::make_unique<State>();
    s_->start = &start, s_->tree = &tree, s_->weight = weight, s_->atReach = atReach;
    s_->shown.emplace(start);
    if (s_->shown->micro) microNodeRoomReady(start, tree);
    s_->pages.resize(start.vertexCount() / kPage + 1);
    s_->ground.resize(start.vertexCount() / kPage + 1);
    if (weight || atReach) s_->held.resize(start.vertexCount() / kPage + 1);
}

void MeshRay::add(const ScreenSculpt::OnMesh& dab) {
    if (!s_) return;
    s_->dabs.push_back(dab);
    s_->carries = s_->carries || (dab.rule && dab.rule->normals);
    if (const std::vector<ScreenSculpt::OnMesh>& all = s_->dabs; all.size() % kBlock == 0) {
        Ball ball;
        for (size_t k = all.size() - kBlock; k < all.size(); ++k) ball.center += all[k].kernel.center / float(kBlock);
        for (size_t k = all.size() - kBlock; k < all.size(); ++k) // (a hundredth of the radius beside its reach a dab still turns a normal at a mask's edge: take() looks that far)
            ball.radius = std::max(ball.radius, 1.0001f * (glm::distance(ball.center, all[k].kernel.center) + all[k].reach() + 0.02f * all[k].kernel.r));
        s_->balls.push_back(ball);
    }
}

bool MeshRay::cast(const glm::vec3& from, const glm::vec3& way, RayHit& hit, bool frontOnly) {
    if (!s_) return false;
    State& s = *s_;
    const Mesh& mesh = *s.start;
    if (s.dabs.empty()) return surfaceRaycast(mesh, *s.tree, from, way, hit, frontOnly);
    if (s.tree->nodeCount() == 0) return false;
    const bool skipHidden = mesh.hasHidden();
    const RaySlabs slabs(from, way);
    float best = std::numeric_limits<float>::max(), reach = best;
    uint32_t bestTri = 0;
    glm::vec3 found[3];
    bool any = false;
    const auto meet = [&](uint32_t id) {
        if (id >= mesh.triangles.size() || (skipHidden && mesh.triangleHidden(id))) return;
        const auto& t = mesh.triangles[id];
        const glm::vec3 a = s.corner(t.x).x, b = s.corner(t.y).x, c = s.corner(t.z).x;
        RayTriangleHit at;
        if (rayTriangle(from, way, a, b, c, at) && at.t > 0.0f && (at.t < best || (at.t == best && id < bestTri)) && !(frontOnly && looksAway(a, b, c, way))) {
            best = at.t, reach = RaySlabs::farther(best), bestTri = id, any = true;
            found[0] = a, found[1] = b, found[2] = c;
        }
    };
    if (s.last != ~0u) meet(s.last); // (the next ray's hit is nearly always beside it: little behind need be looked at)
    s.stack.assign(1, 0);
    while (!s.stack.empty()) {
        const uint32_t n = s.stack.back();
        s.stack.pop_back();
        if (n & kBoth) { // both children have room for every dab: so has a box round the two, and none of the width this one has gathered
            const uint32_t left = s.tree->leftChild(n & ~kBoth);
            const Around &a = s.nodes[left], &b = s.nodes[left + 1];
            const glm::vec3 lo = glm::min(a.lo, b.lo), hi = glm::max(a.hi, b.hi);
            Around& c = s.nodes[n & ~kBoth];
            c.lo = lo, c.hi = hi;
            continue;
        }
        const Around& c = s.box(n);
        if (!slabs.meets(c.lo, c.hi, reach)) continue;
        if (s.tree->isInner(n)) {
            // The nearer child last, so it is looked at first and what lies behind a hit need not be: the answer is the same either way.
            const uint32_t left = s.tree->leftChild(n);
            const AABB &a = s.tree->nodeBox(left), &b = s.tree->nodeBox(left + 1);
            const bool leftNearer = glm::dot((a.min + a.max) - (b.min + b.max), way) < 0.0f;
            s.stack.push_back(n | kBoth);
            s.stack.push_back(left + (leftNearer ? 1 : 0));
            s.stack.push_back(left + (leftNearer ? 0 : 1));
            continue;
        }
        const auto ids = s.tree->leafTriangles(n);
        if (ids.empty()) continue;
        glm::vec3 lo(std::numeric_limits<float>::max()), hi(-std::numeric_limits<float>::max());
        for (const uint32_t id : ids) {
            if (id >= mesh.triangles.size()) continue;
            const auto& t = mesh.triangles[id];
            for (const uint32_t v : {t.x, t.y, t.z}) {
                const glm::vec3 x = s.corner(v).x;
                lo = glm::min(lo, x), hi = glm::max(hi, x);
            }
            meet(id);
        }
        Around& leaf = s.nodes[n];
        leaf.lo = lo, leaf.hi = hi;
    }
    if (!any) return false;
    s.last = bestTri;
    hit.t = best, hit.triangle = bestTri, hit.position = from + way * best;
    const glm::vec3 n = glm::cross(found[1] - found[0], found[2] - found[0]);
    const float len = glm::length(n);
    hit.normal = len > 0.0f ? n / len : -way;
    return true;
}

void MeshRay::ask(std::span<const uint32_t> points) {
    State& s = *s_;
    if (!s.weight && !s.atReach) return;
    std::vector<uint32_t> open;
    for (const uint32_t v : points) { // (the pages are made here: no thread makes one)
        const State::Held& h = paged(s.held, v);
        if (!h.met || (s.weight && !h.leans)) open.push_back(v);
    }
    poolFor(open.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) s.weightOf(open[i]), s.leanOf(open[i]);
    }, s.atReach ? 32 : 1024); // (a covered point's answer is a ray)
}

const MeshRay::At& MeshRay::at(uint32_t v) {
    State& s = *s_;
    const Mesh& mesh = *s.start;
    State::Ground& g = paged(s.ground, v);
    if (!g.met) {
        g.met = true, g.at.x = mesh.positions[v];
        if (mesh.normals.size() == mesh.positions.size()) g.at.normal = mesh.normals[v];
        g.at.weight = s.weightOf(v), g.at.lean = s.leanOf(v);
    }
    if (g.done == s.dabs.size()) return g.at;
    ScreenSculpt::Point p{g.at.x, mesh.positions[v], g.at.normal, g.at.weight, v, g.at.note};
    s.through(p.x, g.done, [&](const ScreenSculpt::OnMesh& d) { d.carry(p, std::exp2(2.0f * std::clamp(d.kernel.focal, -1.0f, 1.0f)), g.at.lean); });
    g.at.x = p.x, g.at.normal = p.normal, g.at.note = p.note, g.done = uint32_t(s.dabs.size());
    return g.at;
}

float MeshRay::moved(const glm::vec3& centre, float radius) const {
    float pad = 0.0f;
    if (!s_) return pad;
    for (auto d = s_->dabs.rbegin(); d != s_->dabs.rend(); ++d) {
        const float go = most(*d), reach = d->reach() + radius + pad + go;
        const glm::vec3 off = d->kernel.center - centre;
        if (glm::dot(off, off) < reach * reach) pad += go;
    }
    return pad;
}

size_t MeshRay::outside() {
    if (!s_) return 0;
    State& s = *s_;
    const Mesh& mesh = *s.start;
    size_t out = 0;
    std::vector<std::pair<glm::vec3, glm::vec3>> over; // the boxes of the node and all above it
    const std::function<void(uint32_t)> down = [&](uint32_t n) {
        const Around& c = s.box(n);
        over.emplace_back(c.lo, c.hi);
        if (s.tree->isInner(n)) down(s.tree->leftChild(n)), down(s.tree->leftChild(n) + 1);
        else
            for (const uint32_t id : s.tree->leafTriangles(n)) {
                if (id >= mesh.triangles.size()) continue;
                const auto& t = mesh.triangles[id];
                for (const uint32_t v : {t.x, t.y, t.z}) {
                    const glm::vec3 x = s.corner(v).x;
                    for (const auto& [lo, hi] : over) out += glm::any(glm::lessThan(x, lo)) || glm::any(glm::greaterThan(x, hi));
                }
            }
        over.pop_back();
    };
    if (s.tree->nodeCount() > 0) down(0);
    return out;
}

bool MeshRay::ready() const { return s_ != nullptr; }
void MeshRay::end() { s_.reset(); }

} // namespace sf
