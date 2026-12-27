// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculptRay.h"

#include "core/Micro.h"
#include "core/RayTriangle.h"
#include "core/Sculpt.h"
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

// A base point of a Micro level that goes by the dabs' slopes alone.
struct Slope {
    glm::vec3 foot{0.0f}, t1{0.0f}, t2{0.0f}; // the base's point and its tangents, both taken along
    glm::vec3 s1{0.0f}, s2{0.0f};             // the seen surface's way along them: the heights beside it differ, and a dab gives each its own move
    float height = 0.0f;

    // (the steepest plane through its neighbours' places; where they don't tell: as the base goes)
    Slope(const Mesh& mesh, uint32_t v) : foot(mesh.positions[v]) {
        glm::vec3 n;
        const glm::vec3 here = microShownCorner(mesh, v, &n);
        height = glm::dot(here - foot, n);
        PlaneKernel::tangents(n, t1, t2);
        s1 = t1, s2 = t2;
        float aa = 0.0f, ab = 0.0f, bb = 0.0f;
        glm::vec3 ga(0.0f), gb(0.0f);
        for (const uint32_t u : mesh.neighbors(v)) {
            const glm::vec3 to = mesh.positions[u] - foot, more = (microShownCorner(mesh, u) - here) - to;
            const float a = glm::dot(to, t1), b = glm::dot(to, t2);
            aa += a * a, ab += a * b, bb += b * b, ga += a * more, gb += b * more;
        }
        const float det = aa * bb - ab * ab;
        if (det > 1e-4f * aa * bb) s1 += (ga * bb - gb * ab) / det, s2 += (gb * aa - ga * ab) / det;
    }
    void take(const ScreenSculpt::OnMesh& d, ScreenSculpt::Point& p, const glm::vec3& leans) {
        const PlaneKernel& k = d.kernel;
        if (d.rule || k.byStart(p.from) > 0.0f) {
            const glm::vec3 was = p.x;
            d.take(p, true, leans);
            foot += p.x - was;
            PlaneKernel::tangents(p.normal, t1, t2);
            s1 = t1, s2 = t2; // (the heights beside it are forgotten: one far below Clay's plane, or a formula of a brush's own)
            return;
        }
        const bool held = leans != glm::vec3(0.0f);
        if (!(p.weight > 0.0f) && !held) return;
        glm::vec3 by, a = s1, b = s2;
        if (!k.offsetAndCarry(p.x, std::exp2(2.0f * std::clamp(k.focal, -1.0f, 1.0f)), by, a, b)) return;
        const float w = std::max(p.weight, 0.0f);
        const glm::vec3 more1 = ((a - s1) * w + (held ? by * glm::dot(leans, t1) : glm::vec3(0.0f))) * d.share, more2 = ((b - s2) * w + (held ? by * glm::dot(leans, t2) : glm::vec3(0.0f))) * d.share;
        t1 += more1, t2 += more2, s1 += more1, s2 += more2;
        p.normal = PlaneKernel::carriedNormal(t1, t2, p.normal);
        foot += by * (d.share * w);
    }
};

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

// The box (lo, hi) taken along by this dab, so that it still holds every point that was in it: each brush's formula (PlaneKernel::offsetWith), with the
// falloff between what the box's farthest and nearest point get. So the box goes with the dab, and grows only by how differently its points can go.
// `held`: a point may be held back (a mask, a covered shell), so none need move.
// `room`: a point asks the dab up to this far from where it is (a Micro level's base points ask at their heights); `began` has that in it already.
void carry(const ScreenSculpt::OnMesh& d, bool held, const AABB& began, float room, glm::vec3& lo, glm::vec3& hi) {
    const PlaneKernel& k = d.kernel;
    const float reach = d.reach();
    glm::vec3 mid = 0.5f * (lo + hi), half = 0.5f * (hi - lo);
    const glm::vec3 farthest = glm::max(glm::abs(lo), glm::abs(hi));
    const float spare = 1e-6f * (std::max({farthest.x, farthest.y, farthest.z}) + reach); // (a point's way and the box's are summed in another order)
    if (d.rule) { // nothing is known of a rule but that it reaches no farther than it reaches
        lo -= glm::vec3(reach + spare), hi += glm::vec3(reach + spare);
        return;
    }
    const glm::vec3 n = k.areaNormal;
    const float share = d.share, s = k.s;
    const glm::vec3 low = lo - room, high = hi + room;
    float nearest = glm::length(k.center - glm::clamp(k.center, low, high)), far = glm::length(glm::max(glm::abs(k.center - low), glm::abs(k.center - high)));
    // the height over a plane through p, anywhere in the box
    const auto height = [&](const glm::vec3& p, float& least, float& most) {
        const float at = glm::dot(mid - p, n), by = glm::dot(half, glm::abs(n)) + spare + room;
        least = at - by, most = at + by;
    };
    bool none = held; // the box may hold a point that stays
    if (k.type == BrushType::Clay) { // (far below its plane Clay measures a point by where it began: how near that is isn't known)
        float over, least, most;
        const glm::vec3 plane = k.clayPlane(over);
        height(plane, least, most);
        // (deep by where they are, or by where they began: earlier dabs may have brought them near since. The tree's box is the start's.)
        const float there = glm::dot(0.5f * (began.min + began.max) - plane, n), about = glm::dot(0.5f * (began.max - began.min), glm::abs(n));
        if (std::max({std::abs(least), std::abs(most), std::abs(there) + about}) > 0.5f * PlaneKernel::kStartDeep * k.r) nearest = 0.0f, none = true;
    }
    const float greatest = std::min(1.0f, brushFalloff(nearest, k.r, k.focal) * 1.001f);
    const float fewest = none ? 0.0f : std::max(0.0f, brushFalloff(far, k.r, k.focal) * 0.999f - 1e-6f);
    // every point of the box goes toward `M` of the way to `to`, by a part between t0 and t1 of that way
    const auto pull = [&](const glm::mat3& M, const glm::vec3& to, float t0, float t1) {
        const float t = 0.5f * (t0 + t1), by = 0.5f * std::abs(t1 - t0);
        const glm::vec3 way = M * (to - mid);
        const glm::mat3 left = glm::mat3(1.0f) - M * t;
        const glm::mat3 wide(glm::abs(M[0]), glm::abs(M[1]), glm::abs(M[2])), stays(glm::abs(left[0]), glm::abs(left[1]), glm::abs(left[2]));
        half = stays * half + (glm::abs(way) + wide * half) * by + wide * glm::vec3(room * std::max(std::abs(t0), std::abs(t1)));
        mid += way * t;
    };
    // every point of the box moves by v times anything from t0 to t1
    const auto push = [&](const glm::vec3& v, float t0, float t1) {
        mid += v * (0.5f * (t0 + t1)), half += glm::abs(v) * (0.5f * std::abs(t1 - t0));
    };
    const glm::mat3 along = glm::outerProduct(n, n), across = glm::mat3(1.0f) - along;
    float least = 0.0f, most = 0.0f;
    switch (k.type) {
    case BrushType::Standard:
        push(n * (k.sign * s * k.r * 0.06f * share), fewest, greatest);
        break;
    case BrushType::Clay: {
        float over;
        const glm::vec3 plane = k.clayPlane(over);
        height(plane, least, most);
        const float all = clayPull(s) * over * share;
        const bool every = k.sign > 0.0f ? most < 0.0f : least > 0.0f; // (the whole box is on the side that is filled)
        const bool any = k.sign > 0.0f ? least < 0.0f : most > 0.0f;
        if (any) pull(along, plane, every ? fewest * all : 0.0f, greatest * all);
        break;
    }
    case BrushType::Flatten: {
        const float all = s * (k.invert ? -0.5f : 1.0f) * share;
        pull(along, k.areaCenter, fewest * all, greatest * all);
        break;
    }
    case BrushType::Trim: {
        const glm::vec3 plane = k.areaCenter - n * (k.sign * k.r * 0.02f * s);
        height(plane, least, most);
        const bool every = k.sign > 0.0f ? least > 0.0f : most < 0.0f, any = k.sign > 0.0f ? most > 0.0f : least < 0.0f;
        const float low = std::min(1.0f, std::sqrt(fewest) * trimGain(s)), high = std::min(1.0f, std::sqrt(greatest) * trimGain(s));
        if (any) pull(along, plane, every ? low * share : 0.0f, high * share);
        break;
    }
    case BrushType::Crease:
        pull(across, k.center, 0.25f * s * fewest * share, 0.25f * s * greatest * share);
        push(n * (-k.sign * s * k.r * 0.05f * share), fewest * fewest, greatest * greatest);
        break;
    case BrushType::Pinch:
        pull(across, k.center, k.sign * 0.2f * s * fewest * share, k.sign * 0.2f * s * greatest * share);
        break;
    case BrushType::SharpCrease: {
        const glm::mat3 aside = (glm::mat3(1.0f) - glm::outerProduct(k.strokeDir, k.strokeDir)) * across;
        pull(aside, k.center, 0.3f * s * fewest * share, 0.3f * s * greatest * share);
        push(n * (-k.sign * s * k.r * 0.08f * share), fewest * fewest * fewest * fewest, greatest * greatest * greatest * greatest);
        break;
    }
    default:
        half += glm::vec3(reach);
        break;
    }
    half += glm::vec3(spare);
    lo = mid - half, hi = mid + half;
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
    std::optional<Shown> shown; // where the mesh's points are seen as the stroke began. at()'s don't stand there (yet)
    // On a Micro level: the base's points of a tree leaf and `rings` rings round them on their way through the dabs, as lay() takes them: each dab asks a point where it is
    // seen, a height off along its normal, and that normal is made before the dab from the points round it. Only the outermost ring's goes by the dabs' slopes.
    struct Patch {
        std::vector<uint32_t> who; // the leaf's own, then ring by ring
        size_t own = 0, inner = 0; // so many are the leaf's; so many have all their neighbours here
        std::vector<glm::vec3> x, normal, from, ends;
        std::vector<float> height, note;
        std::vector<uint8_t> moved;
        std::vector<uint32_t> first;                  // of each inner point's triangles in `round`, one more at the end
        std::vector<std::array<uint32_t, 3>> round, leaf; // places in `who`; leaf: of the leaf's triangles, in its order
        std::vector<Slope> slopes;                    // the outermost ring's
        glm::vec3 lo{0.0f}, hi{0.0f};                 // where they may be seen
        uint32_t done = 0;
    };
    std::unordered_map<uint32_t, Patch> patches; // by leaf
    size_t opened = 0, stepped = 0;              // (tests) leaves met by lines, points taken through a dab
    uint32_t lastLeaf = ~0u;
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
            if (atReach && h.weight >= 0.0f && atReach(v) < 0.0f) h.weight = PictureWeights::kCovered;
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

    static glm::vec3 normalOf(const Patch& p, size_t i) { // as Mesh::updateNormals makes it; one nothing has moved round keeps its own
        glm::vec3 sum(0.0f);
        bool any = false;
        for (uint32_t t = p.first[i]; t < p.first[i + 1]; ++t) {
            const auto& c = p.round[t];
            any = any || p.moved[c[0]] || p.moved[c[1]] || p.moved[c[2]];
            sum += glm::cross(p.x[c[1]] - p.x[c[0]], p.x[c[2]] - p.x[c[0]]);
        }
        const float len = glm::length(sum);
        return any && len > 1e-20f ? sum / len : p.normal[i];
    }
    static void around(Patch& p) {
        p.lo = glm::vec3(std::numeric_limits<float>::max()), p.hi = -p.lo;
        for (size_t i = 0; i < p.who.size(); ++i) p.lo = glm::min(p.lo, p.x[i] - std::abs(p.height[i])), p.hi = glm::max(p.hi, p.x[i] + std::abs(p.height[i]));
    }
    Patch& patch(uint32_t leaf) {
        Patch& p = patches[leaf];
        if (p.who.empty()) {
            std::unordered_map<uint32_t, uint32_t> at;
            const auto place = [&](uint32_t v) {
                const auto [it, fresh] = at.emplace(v, uint32_t(p.who.size()));
                if (fresh) p.who.push_back(v);
                return it->second;
            };
            for (const uint32_t id : tree->leafTriangles(leaf)) {
                if (id >= start->triangles.size()) continue;
                const glm::uvec3 t = start->triangles[id];
                p.leaf.push_back({place(t.x), place(t.y), place(t.z)});
            }
            p.own = p.who.size();
            p.first.assign(1, 0);
            for (int ring = 0; ring < std::max(1, tryRings); ++ring) {
                const size_t from = p.inner, to = p.who.size();
                for (size_t i = from; i < to; ++i) {
                    for (const uint32_t t : start->vertexTriangles(p.who[i])) {
                        const glm::uvec3 c = start->triangles[t];
                        p.round.push_back({place(c.x), place(c.y), place(c.z)});
                    }
                    p.first.push_back(uint32_t(p.round.size()));
                }
                p.inner = to;
            }
            const size_t n = p.who.size();
            p.x.resize(n), p.normal.resize(n), p.from.resize(n), p.height.resize(n), p.note.assign(n, 0.0f), p.moved.assign(n, 0), p.ends.resize(n);
            for (size_t i = 0; i < n; ++i) {
                p.x[i] = start->positions[p.who[i]], p.from[i] = microShownCorner(*start, p.who[i], &p.normal[i]);
                p.height[i] = glm::dot(p.from[i] - p.x[i], p.normal[i]);
            }
            p.slopes.reserve(n - p.inner);
            for (size_t i = p.inner; i < n; ++i) p.slopes.emplace_back(*start, p.who[i]);
            around(p);
        }
        size_t k = p.done;
        while (k < dabs.size()) {
            const size_t b = k / kBlock, end = std::min((b + 1) * kBlock, dabs.size());
            if (b < balls.size() && !meets(balls[b].center, balls[b].radius, p.lo, p.hi)) {
                k = end;
                continue;
            }
            for (; k < end; ++k)
                if (meets(dabs[k].kernel.center, 1.02f * dabs[k].reach(), p.lo, p.hi)) take(p, dabs[k]);
        }
        p.done = uint32_t(dabs.size());
        return p;
    }
    void take(Patch& p, const ScreenSculpt::OnMesh& d) {
        stepped += p.who.size();
        for (size_t i = 0; i < p.inner; ++i) {
            p.normal[i] = normalOf(p, i), p.ends[i] = p.x[i];
            ScreenSculpt::Point q{p.x[i] + p.normal[i] * p.height[i], p.from[i], p.normal[i], 1.0f, p.who[i], p.note[i]};
            const glm::vec3 o = q.x - d.kernel.center;
            if (!(glm::dot(o, o) < d.reach() * d.reach())) continue;
            q.weight = weightOf(p.who[i]);
            glm::vec3 by(0.0f);
            if (d.offset(q, by)) p.ends[i] += by;
            p.note[i] = q.note;
        }
        for (size_t i = p.inner; i < p.who.size(); ++i) {
            Slope& at = p.slopes[i - p.inner];
            ScreenSculpt::Point q{at.foot + p.normal[i] * at.height, p.from[i], p.normal[i], 1.0f, p.who[i], p.note[i]};
            const glm::vec3 o = q.x - d.kernel.center;
            const float wide = 1.02f * d.reach(); // (at a mask's edge a normal turns a little beside the dab too)
            p.ends[i] = p.x[i];
            if (!(glm::dot(o, o) < wide * wide)) continue;
            q.weight = weightOf(p.who[i]);
            at.take(d, q, leanOf(p.who[i]));
            p.ends[i] = at.foot, p.normal[i] = q.normal, p.note[i] = q.note;
        }
        for (size_t i = 0; i < p.who.size(); ++i)
            if (p.ends[i] != p.x[i] && std::isfinite(p.ends[i].x + p.ends[i].y + p.ends[i].z)) p.x[i] = p.ends[i], p.moved[i] = 1;
        around(p);
    }
    // The k-th triangle of a leaf as the dabs so far leave it: its heights stand on this. `seen`: the normals of the leaf's own points now.
    void seenNow(const Patch& p, std::vector<glm::vec3>& seen) const {
        seen.resize(p.own);
        for (size_t i = 0; i < p.own; ++i) seen[i] = normalOf(p, i);
    }
    MicroTriangle standing(const Patch& p, const std::vector<glm::vec3>& seen, size_t k, uint32_t id) const {
        MicroTriangle T;
        T.set(*start, id, start->micro->n);
        for (int c = 0; c < 3; ++c) T.p[c] = p.x[p.leaf[k][T.slot[c]]], T.nrm[c] = seen[p.leaf[k][T.slot[c]]];
        return T;
    }
    std::vector<glm::vec3> seen;
    // Node n's heights and what the surface may bow out of its triangles: at most a third of a triangle's longest edge, which is no longer than its points' box.
    float room(uint32_t n, const Around& c) const {
        return shown->micro ? microNodeRoom(*start, *tree, n) * 1.001f + glm::length(c.hi - c.lo) * (MicroMesh::kPhong * 2.0f / 3.0f * 1.001f) : 0.0f;
    }

    // Node n's box as the stroke began: round the points where they are shown. (The tree's boxes hold the base's points; a Micro level's heights stand off them.)
    AABB began(uint32_t n) const {
        AABB b = tree->nodeBox(n);
        if (shown->micro) {
            const float room = microNodeRoom(*start, *tree, n) * 1.001f;
            b.min -= room, b.max += room;
        }
        return b;
    }

    // Node n's box with room for every dab added. On a Micro level it holds the base's points; what is seen of them lies within room() of it.
    Around& box(uint32_t n) {
        Around& c = nodes[n];
        if (!c.met) {
            const AABB& b = tree->nodeBox(n);
            c.met = true, c.lo = b.min, c.hi = b.max;
        }
        size_t k = c.done;
        if (k == dabs.size()) return c;
        const AABB first = began(n);
        const float off = shown->micro ? microNodeRoom(*start, *tree, n) * 1.001f : 0.0f; // its points ask this far from where they are
        while (k < dabs.size()) {
            const size_t at = k / kBlock, end = std::min((at + 1) * kBlock, dabs.size());
            if (at < balls.size() && !meets(balls[at].center, balls[at].radius + off, c.lo, c.hi)) {
                k = end;
                continue;
            }
            for (; k < end; ++k)
                if (meets(dabs[k].kernel.center, dabs[k].reach() + off, c.lo, c.hi)) carry(dabs[k], bool(weight) || bool(atReach), first, off, c.lo, c.hi);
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
    const bool micro = s.shown->micro; // (there the mesh's own ray gives up where the line misses the bare base: beside an outline)
    if (s.dabs.empty() && !micro) return s.tree->raycast(mesh, from, way, hit, frontOnly);
    if (s.tree->nodeCount() == 0) return false;
    const bool skipHidden = mesh.hasHidden();
    const RaySlabs slabs(from, way);
    float best = std::numeric_limits<float>::max(), reach = best;
    uint32_t bestTri = 0;
    glm::vec3 found[3];
    bool any = false;
    const auto one = [&](uint32_t id, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
        RayTriangleHit at;
        if (rayTriangle(from, way, a, b, c, at) && at.t > 0.0f && (at.t < best || (at.t == best && id < bestTri)) && !(frontOnly && looksAway(a, b, c, way))) {
            best = at.t, reach = RaySlabs::farther(best), bestTri = id, any = true;
            found[0] = a, found[1] = b, found[2] = c;
        }
    };
    // A base triangle's heights, in quarters: each a triangle of the grid with corners a, b, c, `side` steps wide. Its surface leaves the plane through its corners by the
    // whole one's bow, which goes with the square of its size; a height stands on a normal that differs from the middle's by as much as the corners' do.
    struct Quarter {
        glm::ivec2 a, b, c;
        int side;
    };
    const auto meetHeights = [&](uint32_t id, const MicroTriangle& T) {
        const MicroMesh& mm = *mesh.micro;
        const int16_t* heights = mm.disp.data() + size_t(id) * mm.samples;
        const int n = int(mm.n);
        float bow = 0.0f, turn = 0.0f;
        for (int k = 0; k < 3; ++k)
            for (int q = 0; q < 3; ++q) bow = std::max(bow, std::abs(glm::dot(T.p[q] - T.p[k], T.nrm[k]))), turn = std::max(turn, glm::length(T.nrm[q] - T.nrm[k]));
        bow *= MicroMesh::kPhong * 2.0f / 3.0f * 1.001f;
        const auto height = [&](const glm::ivec2& g) { return float(heights[MicroMesh::index(uint32_t(g.x), uint32_t(g.y), mm.n)]) * mm.step; };
        const auto point = [&](const glm::ivec2& g) {
            glm::vec3 x, normal;
            T.eval(uint32_t(g.x), uint32_t(g.y), x, normal);
            return x + normal * height(g);
        };
        const auto down = [&](const auto& self, const Quarter& q) -> void {
            if (q.side == 1) return one(id, point(q.a), point(q.b), point(q.c));
            const glm::ivec2 u = (q.b - q.a) / q.side, w = (q.c - q.a) / q.side;
            float least = std::numeric_limits<float>::max(), most = -least;
            for (int i = 0; i <= q.side; ++i)
                for (int j = 0; i + j <= q.side; ++j) {
                    const float h = height(q.a + u * i + w * j);
                    least = std::min(least, h), most = std::max(most, h);
                }
            const float part = float(q.side) * T.invN;
            const glm::vec3 mean = (glm::vec3(q.a.x + q.b.x + q.c.x, q.a.y + q.b.y + q.c.y, 0.0f)) * (T.invN / 3.0f);
            const float weights[3] = {1.0f - mean.x - mean.y, mean.x, mean.y};
            glm::vec3 middle, normal, x[3], ignored;
            T.evalWeights(weights, middle, normal);
            T.eval(uint32_t(q.a.x), uint32_t(q.a.y), x[0], ignored), T.eval(uint32_t(q.b.x), uint32_t(q.b.y), x[1], ignored), T.eval(uint32_t(q.c.x), uint32_t(q.c.y), x[2], ignored);
            const glm::vec3 sum = T.nrm[0] * weights[T.slot[0]] + T.nrm[1] * weights[T.slot[1]] + T.nrm[2] * weights[T.slot[2]];
            const float apart = std::min(2.0f, 2.0f * part * turn / std::max(glm::length(sum), 1e-6f)); // (of two vectors made unit length)
            const float beside = bow * part * part + std::max(std::abs(least), std::abs(most)) * apart;
            const glm::vec3 low = normal * least, high = normal * most;
            const glm::vec3 lo = glm::min(x[0], glm::min(x[1], x[2])) + glm::min(low, high) - beside, hi = glm::max(x[0], glm::max(x[1], x[2])) + glm::max(low, high) + beside;
            const glm::vec3 spare = 1e-6f * glm::max(glm::abs(lo), glm::abs(hi));
            if (!slabs.meets(lo - spare, hi + spare, reach)) return;
            const glm::ivec2 ab = (q.a + q.b) / 2, bc = (q.b + q.c) / 2, ca = (q.c + q.a) / 2;
            const int half = q.side / 2;
            self(self, Quarter{q.a, ab, ca, half}), self(self, Quarter{ab, q.b, bc, half}), self(self, Quarter{ca, bc, q.c, half}), self(self, Quarter{bc, ca, ab, half});
        };
        down(down, Quarter{{0, 0}, {n, 0}, {0, n}, n});
    };
    const auto meet = [&](uint32_t id) {
        if (id >= mesh.triangles.size() || (skipHidden && mesh.triangleHidden(id))) return;
        const auto& t = mesh.triangles[id];
        one(id, s.corner(t.x).x, s.corner(t.y).x, s.corner(t.z).x);
    };
    const auto meetLeaf = [&](uint32_t n) { // (a Micro level's)
        const auto ids = s.tree->leafTriangles(n);
        if (ids.empty()) return;
        const State::Patch& p = s.patch(n);
        ++s.opened;
        s.seenNow(p, s.seen);
        glm::vec3 lo(std::numeric_limits<float>::max()), hi(-std::numeric_limits<float>::max());
        for (size_t i = 0; i < p.own; ++i) lo = glm::min(lo, p.x[i]), hi = glm::max(hi, p.x[i]);
        size_t k = 0;
        for (const uint32_t id : ids) {
            if (id >= mesh.triangles.size()) continue;
            if (!skipHidden || !mesh.triangleHidden(id)) meetHeights(id, s.standing(p, s.seen, k, id));
            ++k;
        }
        if (k == 0) return;
        Around& leaf = s.box(n);
        leaf.lo = lo, leaf.hi = hi;
    };
    if (micro && s.lastLeaf != ~0u) meetLeaf(s.lastLeaf);
    const uint32_t before = s.lastLeaf;
    uint32_t bestLeaf = before;
    if (s.last != ~0u && !micro) meet(s.last); // (the next ray's hit is nearly always beside it: little behind need be looked at)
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
        const float room = s.room(n, c);
        if (!slabs.meets(c.lo - room, c.hi + room, reach)) continue;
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
        if (micro) {
            const float was = best;
            if (n != before) meetLeaf(n);
            if (best < was) bestLeaf = n;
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
    s.last = bestTri, s.lastLeaf = bestLeaf;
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
        const float room = s.room(n, c);
        over.emplace_back(c.lo - room, c.hi + room);
        if (s.tree->isInner(n)) down(s.tree->leftChild(n)), down(s.tree->leftChild(n) + 1);
        else {
            const State::Patch* p = s.shown->micro ? &s.patch(n) : nullptr;
            if (p) s.seenNow(*p, s.seen);
            size_t k = 0;
            for (const uint32_t id : s.tree->leafTriangles(n)) {
                if (id >= mesh.triangles.size()) continue;
                const auto look = [&](const glm::vec3& x) {
                    for (const auto& [lo, hi] : over) out += glm::any(glm::lessThan(x, lo)) || glm::any(glm::greaterThan(x, hi));
                };
                if (s.shown->micro) {
                    const MicroMesh& mm = *mesh.micro;
                    const MicroTriangle T = s.standing(*p, s.seen, k++, id);
                    for (uint32_t j = 0; j <= mm.n; ++j)
                        for (uint32_t i = 0; i + j <= mm.n; ++i) {
                            glm::vec3 x, normal;
                            T.eval(i, j, x, normal);
                            look(x + normal * (float(mm.disp[size_t(id) * mm.samples + MicroMesh::index(i, j, mm.n)]) * mm.step));
                        }
                    continue;
                }
                const auto& t = mesh.triangles[id];
                for (const uint32_t v : {t.x, t.y, t.z}) look(s.corner(v).x);
            }
        }
        over.pop_back();
    };
    if (s.tree->nodeCount() > 0) down(0);
    return out;
}

const std::vector<ScreenSculpt::OnMesh>& MeshRay::dabs() const { return s_->dabs; }
glm::uvec3 MeshRay::work() const { return {uint32_t(s_->nodes.size()), uint32_t(s_->opened), uint32_t(s_->stepped)}; }

bool MeshRay::ready() const { return s_ != nullptr; }
void MeshRay::end() { s_.reset(); }

} // namespace sf
