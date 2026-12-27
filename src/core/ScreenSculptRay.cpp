// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculptRay.h"

#include "core/RayTriangle.h"
#include "core/ScreenSculptLeans.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <array>
#include <limits>
#include <unordered_map>
#include <vector>

namespace sf {
namespace {

constexpr float kCarried = 0.35f; // a box is carried by its points where its half diagonal is under this much of the smallest dab; else padded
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

// A tree node's box, as the dabs leave what was in it.
struct Carried {
    std::array<glm::vec3, 9> at{}; // its corners and middle
    uint32_t done = 0;
    glm::vec3 lo{0.0f}, hi{0.0f};
    float pad = 0.0f;
    uint32_t padded = 0; // dabs counted into pad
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

bool touches(const ScreenSculpt::OnMesh& d, const glm::vec3& lo, const glm::vec3& hi) {
    const glm::vec3 off = d.kernel.center - glm::clamp(d.kernel.center, lo, hi);
    const float r = d.reach();
    return glm::dot(off, off) < r * r;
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
    ScreenSculpt::Weight weight, atReach;
    struct Held { // what holds a point back: asked once a stroke, the ray's corners and the planes' points alike
        float weight = 1.0f;
        glm::vec3 lean{0.0f};
        bool met = false, leans = false;
    };
    std::vector<std::unique_ptr<std::array<Held, kPage>>> held;
    std::vector<ScreenSculpt::OnMesh> dabs;
    bool carries = false;                 // a rule reads normals
    float least = std::numeric_limits<float>::max(); // the smallest dab's reach
    std::vector<std::unique_ptr<std::array<Corner, kPage>>> pages; // made as they are met: begin() costs next to nothing
    std::unordered_map<uint32_t, Carried> nodes;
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
            c.met = true, c.x = start->positions[v];
            if (start->normals.size() == start->positions.size()) c.normal = start->normals[v];
        }
        if (c.done == dabs.size()) return c;
        ScreenSculpt::Point p;
        p.x = c.x, p.from = start->positions[v], p.normal = c.normal, p.index = v, p.note = c.note;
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

    // Where node n's triangles are now. A small box goes through the dabs as nine points and is widened by how differently they went; a box as big as a dab
    // is widened by all that the dabs reaching it could move.
    void box(uint32_t n, glm::vec3& lo, glm::vec3& hi) {
        const AABB& b = tree->nodeBox(n);
        lo = b.min, hi = b.max;
        if (dabs.empty()) return;
        const float half = 0.5f * glm::length(b.max - b.min);
        Carried& c = nodes[n];
        if (half > kCarried * least) {
            for (; c.padded < dabs.size(); ++c.padded)
                if (touches(dabs[c.padded], b.min - c.pad, b.max + c.pad)) c.pad += most(dabs[c.padded]);
            lo -= c.pad, hi += c.pad;
            return;
        }
        if (!c.met) {
            c.met = true;
            for (int i = 0; i < 8; ++i) c.at[i] = glm::vec3(i & 1 ? b.max.x : b.min.x, i & 2 ? b.max.y : b.min.y, i & 4 ? b.max.z : b.min.z);
            c.at[8] = 0.5f * (b.min + b.max);
        }
        if (c.done < dabs.size()) {
            const auto ids = tree->isInner(n) ? std::span<const uint32_t>() : tree->leafTriangles(n);
            glm::vec3 normal(0.0f, 0.0f, 1.0f);
            if (!ids.empty() && start->normals.size() == start->positions.size()) normal = start->normals[start->triangles[ids[0]].x];
            float apart = 0.0f;
            for (int i = 0; i < 9; ++i) {
                ScreenSculpt::Point p;
                p.x = c.at[i], p.normal = normal;
                p.from = i < 8 ? glm::vec3(i & 1 ? b.max.x : b.min.x, i & 2 ? b.max.y : b.min.y, i & 4 ? b.max.z : b.min.z) : 0.5f * (b.min + b.max);
                through(p.x, c.done, [&](const ScreenSculpt::OnMesh& d) { d.take(p, false); });
                c.at[i] = p.x;
            }
            const glm::vec3 middle = c.at[8] - 0.5f * (b.min + b.max);
            c.lo = c.hi = c.at[8];
            for (int i = 0; i < 8; ++i) {
                const glm::vec3 was(i & 1 ? b.max.x : b.min.x, i & 2 ? b.max.y : b.min.y, i & 4 ? b.max.z : b.min.z);
                apart = std::max(apart, glm::length(c.at[i] - was - middle));
                c.lo = glm::min(c.lo, c.at[i]), c.hi = glm::max(c.hi, c.at[i]);
            }
            const float margin = 0.5f * apart + 0.05f * half;
            c.lo -= margin, c.hi += margin, c.done = uint32_t(dabs.size());
        }
        lo = c.lo, hi = c.hi;
        if (weight || atReach) lo = glm::min(lo, b.min), hi = glm::max(hi, b.max); // (a held point stays, its neighbour goes)
    }
};

MeshRay::MeshRay() = default;
MeshRay::~MeshRay() = default;

void MeshRay::begin(const Mesh& start, const BVH& tree, const ScreenSculpt::Weight& weight, const ScreenSculpt::Weight& atReach) {
    s_ = std::make_unique<State>();
    s_->start = &start, s_->tree = &tree, s_->weight = weight, s_->atReach = atReach;
    s_->pages.resize(start.vertexCount() / kPage + 1);
    s_->ground.resize(start.vertexCount() / kPage + 1);
    if (weight || atReach) s_->held.resize(start.vertexCount() / kPage + 1);
}

void MeshRay::add(const ScreenSculpt::OnMesh& dab) {
    if (!s_) return;
    s_->dabs.push_back(dab);
    s_->least = std::min(s_->least, dab.reach());
    s_->carries = s_->carries || (dab.rule && dab.rule->normals);
    if (const std::vector<ScreenSculpt::OnMesh>& all = s_->dabs; all.size() % kBlock == 0) {
        Ball ball;
        for (size_t k = all.size() - kBlock; k < all.size(); ++k) ball.center += all[k].kernel.center / float(kBlock);
        for (size_t k = all.size() - kBlock; k < all.size(); ++k) ball.radius = std::max(ball.radius, 1.0001f * (glm::distance(ball.center, all[k].kernel.center) + all[k].reach()));
        s_->balls.push_back(ball);
    }
}

bool MeshRay::cast(const glm::vec3& from, const glm::vec3& way, RayHit& hit, bool frontOnly) {
    if (!s_) return false;
    State& s = *s_;
    const Mesh& mesh = *s.start;
    if (s.dabs.empty()) return s.tree->raycast(mesh, from, way, hit, frontOnly);
    if (s.tree->nodeCount() == 0) return false;
    const bool skipHidden = mesh.hasHidden();
    const RaySlabs slabs(from, way);
    float best = std::numeric_limits<float>::max(), reach = best;
    uint32_t bestTri = 0;
    glm::vec3 found[3];
    bool any = false;
    s.stack.assign(1, 0);
    while (!s.stack.empty()) {
        const uint32_t n = s.stack.back();
        s.stack.pop_back();
        glm::vec3 lo, hi;
        s.box(n, lo, hi);
        if (!slabs.meets(lo, hi, reach)) continue;
        if (s.tree->isInner(n)) {
            // The nearer child last, so it is looked at first and what lies behind a hit need not be: the answer is the same either way.
            const uint32_t left = s.tree->leftChild(n);
            const AABB &a = s.tree->nodeBox(left), &b = s.tree->nodeBox(left + 1);
            const bool leftNearer = glm::dot((a.min + a.max) - (b.min + b.max), way) < 0.0f;
            s.stack.push_back(left + (leftNearer ? 1 : 0));
            s.stack.push_back(left + (leftNearer ? 0 : 1));
            continue;
        }
        for (const uint32_t id : s.tree->leafTriangles(n)) {
            if (id >= mesh.triangles.size() || (skipHidden && mesh.triangleHidden(id))) continue;
            const auto& t = mesh.triangles[id];
            const glm::vec3 a = s.corner(t.x).x, b = s.corner(t.y).x, c = s.corner(t.z).x;
            RayTriangleHit at;
            if (rayTriangle(from, way, a, b, c, at) && at.t > 0.0f && (at.t < best || (at.t == best && id < bestTri)) && !(frontOnly && looksAway(a, b, c, way))) {
                best = at.t, reach = RaySlabs::farther(best), bestTri = id, any = true;
                found[0] = a, found[1] = b, found[2] = c;
            }
        }
    }
    if (!any) return false;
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

bool MeshRay::ready() const { return s_ != nullptr; }
void MeshRay::end() { s_.reset(); }

} // namespace sf
