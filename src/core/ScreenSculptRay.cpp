// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculptRay.h"

#include "core/Micro.h"
#include "core/ScreenSculptRide.h"
#include "core/RayTriangle.h"
#include "core/Sculpt.h"
#include "core/ScreenSculptLeans.h"
#include "core/ScreenSculptMet.h"
#include "core/ShownPoint.h"
#include "core/ThreadPool.h"

#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <algorithm>
#include <functional>
#include <memory>
#include <limits>
#include <unordered_map>
#include <vector>

namespace sf {
namespace {

constexpr uint32_t kBoth = 0x80000000u; // on the stack: the node's two children have been looked at
constexpr size_t kBatch = 256; // leaves the ray entered, whose corners are brought up together (at most: enough to be worth the threads)
constexpr size_t kBlock = 16; // dabs, in the order laid, under one ball: a point outside it passes them all

struct Ball {
    glm::vec3 center{0.0f};
    float radius = 0.0f; // of everything its dabs reach
};

// A point of the start mesh, as far as it has been taken.
struct Corner {
    glm::vec3 x{0.0f}, normal{0.0f, 0.0f, 1.0f}, from = ScreenSculpt::Point{}.from;
    float note = 0.0f;
    uint32_t done = 0; // dabs; 0: not met yet
    bool met = false, moved = false; // moved: it is not where it started
    bool due = false;                // listed for the threads
};

// A box round a tree node's triangles: where their corners were when it was last taken from them (or the start's), widened by the dabs since.
struct Around {
    glm::vec3 lo{0.0f}, hi{0.0f};
    uint32_t done = 0; // dabs it has room for
    bool met = false;
    bool bunch = false; // looked at as one leaf (RayBoxes)
    uint32_t walked = 0;  // taken from its points after this many dabs (or from two children that were); 0: from the start or the store
    bool allKept = false; // every point of it keeps a place already (a point keeps one once): its from-box holds for good
    // Round every place a point of it may have kept (Point::from): where the box was at each Clay dab that could find a point far below its plane. Empty: none.
    glm::vec3 fromLo{std::numeric_limits<float>::max()}, fromHi{-std::numeric_limits<float>::max()};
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

// The dab's image as a dab of its own, for boxes: what it does at a point is what the dab does at the point's image, turned back. (Its own plane where the two
// sides' ground differs.) The points themselves go through OnMesh::take with the image, as lay() has it.
ScreenSculpt::OnMesh turned(const ScreenSculpt::OnMesh& d, const SymCopy& c) {
    ScreenSculpt::OnMesh m = d.uneven ? d.other() : d;
    PlaneKernel& k = m.kernel;
    k.center = c.point(k.center), k.areaCenter = c.point(k.areaCenter);
    k.areaNormal = c.dir(k.areaNormal), k.viewDir = c.dir(k.viewDir), k.strokeDir = c.dir(k.strokeDir);
    return m;
}

bool meets(const glm::vec3& centre, float radius, const glm::vec3& lo, const glm::vec3& hi) {
    const glm::vec3 off = centre - glm::clamp(centre, lo, hi);
    return glm::dot(off, off) < radius * radius;
}

// The box (lo, hi) taken along by this dab, so that it still holds every point that was in it: each brush's formula (PlaneKernel::offsetWith), with the
// falloff between what the box's farthest and nearest point get. So the box goes with the dab, and grows only by how differently its points can go.
// `held`: a point may be held back (a mask, a covered shell), so none need move.
// `room`: a point asks the dab up to this far from where it is (a Micro level's base points ask at their heights).
// `moves`: where given, gets the range of the dab's offset over the box as well (two corners), for a second offset taken from the same places.
void carry(const ScreenSculpt::OnMesh& d, bool held, bool allKept, glm::vec3& fromLo, glm::vec3& fromHi, glm::vec3& lo, glm::vec3& hi, glm::vec3* moves = nullptr, float room = 0.0f) {
    const PlaneKernel& k = d.kernel;
    const float reach = d.reach();
    glm::vec3 mid = 0.5f * (lo + hi), half = 0.5f * (hi - lo);
    const glm::vec3 farthest = glm::max(glm::abs(lo), glm::abs(hi));
    const float spare = 1e-6f * (std::max({farthest.x, farthest.y, farthest.z}) + reach); // (a point's way and the box's are summed in another order)
    if (d.rule) { // nothing is known of a rule but that it reaches no farther than it reaches
        lo -= glm::vec3(reach + spare), hi += glm::vec3(reach + spare);
        if (moves) moves[0] = glm::vec3(-reach), moves[1] = glm::vec3(reach);
        return;
    }
    const glm::vec3 n = k.areaNormal;
    const float share = d.share, s = k.s;
    const glm::vec3 low = lo - room, high = hi + room; // where they ask
    float nearest = glm::length(k.center - glm::clamp(k.center, low, high)), far = glm::length(glm::max(glm::abs(k.center - low), glm::abs(k.center - high)));
    // the height over a plane through p, anywhere in the box
    const auto height = [&](const glm::vec3& p, float& least, float& most) {
        const float at = glm::dot(mid - p, n), by = glm::dot(half, glm::abs(n)) + spare + room;
        least = at - by, most = at + by;
    };
    bool none = held; // the box may hold a point that stays
    if (k.type == BrushType::Clay) { // (far below its plane Clay measures a point between where it is and a place it kept)
        float over, least, most;
        const glm::vec3 plane = k.clayPlane(over);
        height(plane, least, most);
        // (deep now, or in a box that could hold a point some dab found deep: it may have kept that place, wherever it has been brought since)
        if (!allKept && std::max(std::abs(least), std::abs(most)) > 0.5f * PlaneKernel::kStartDeep * k.r) fromLo = glm::min(fromLo, low), fromHi = glm::max(fromHi, high);
        // A point that keeps a place is measured part of the way from where it is to there, by a part that goes by how deep that place lies (byStart()). So:
        // the box of the places, the range of that part over it, and the box those two give. (One box round both, as if the part were anything, takes in places
        // between them that no point is measured at.)
        if (fromLo.x <= fromHi.x) {
            const float at = glm::dot(0.5f * (fromLo + fromHi) - plane, n), by = glm::dot(0.5f * (fromHi - fromLo), glm::abs(n)) + spare;
            const float shallow = std::max(0.0f, std::abs(at) - by), deep = std::abs(at) + by;
            const auto part = [&](float h) {
                const float t = std::clamp((h / k.r - PlaneKernel::kStartDeep) * 4.0f, 0.0f, 1.0f);
                return t * t * (3.0f - 2.0f * t);
            };
            const float t0 = allKept ? std::max(0.0f, part(shallow) - 1e-6f) : 0.0f, t1 = std::min(1.0f, part(deep) + 1e-6f); // (one that keeps none: not at all)
            const glm::vec3 a = glm::min(low + (fromLo - low) * t0, low + (fromLo - low) * t1) - spare, b = glm::max(high + (fromHi - high) * t0, high + (fromHi - high) * t1) + spare;
            // (a point beyond the dab's reach where it is doesn't move, from wherever it would be measured)
            none = none || far >= reach;
            nearest = glm::length(k.center - glm::clamp(k.center, a, b)), far = glm::length(glm::max(glm::abs(k.center - a), glm::abs(k.center - b)));
        }
    }
    const float greatest = std::min(1.0f, brushFalloff(nearest, k.r, k.focal) * 1.001f);
    const float fewest = none ? 0.0f : std::max(0.0f, brushFalloff(far, k.r, k.focal) * 0.999f - 1e-6f);
    glm::vec3 down(0.0f), up(0.0f); // the offset's range so far
    // every point of the box goes toward `M` of the way to `to`, by a part between t0 and t1 of that way
    const auto pull = [&](const glm::mat3& M, const glm::vec3& to, float t0, float t1) {
        const float t = 0.5f * (t0 + t1), by = 0.5f * std::abs(t1 - t0);
        const glm::vec3 way = M * (to - mid);
        const glm::mat3 left = glm::mat3(1.0f) - M * t;
        const glm::mat3 wide(glm::abs(M[0]), glm::abs(M[1]), glm::abs(M[2])), stays(glm::abs(left[0]), glm::abs(left[1]), glm::abs(left[2]));
        const glm::vec3 spread = wide * (half + room), a = (way - spread) * t0, b = (way - spread) * t1, e = (way + spread) * t0, f = (way + spread) * t1;
        down += glm::min(glm::min(a, b), glm::min(e, f)), up += glm::max(glm::max(a, b), glm::max(e, f));
        half = stays * half + (glm::abs(way) + wide * half) * by + wide * glm::vec3(room * std::max(std::abs(t0), std::abs(t1)));
        mid += way * t;
    };
    // every point of the box moves by v times anything from t0 to t1
    const auto push = [&](const glm::vec3& v, float t0, float t1) {
        down += glm::min(v * t0, v * t1), up += glm::max(v * t0, v * t1);
        mid += v * (0.5f * (t0 + t1)), half += glm::abs(v) * (0.5f * std::abs(t1 - t0));
    };
    const glm::mat3 along = glm::outerProduct(n, n), across = glm::mat3(1.0f) - along;
    float least = 0.0f, most = 0.0f;
    // A pull toward the plane through `plane`, by a part between t0 and t1 of a point's height h0..h1 over it. It is bounded twice, and a point is in both, so in
    // what they share: as above (each axis of the box mapped), and as a move along n by -part * height. The first alone widens a box dab after dab when n is
    // aslant (its columns' sizes add up to more than 1), by parts that multiply.
    const auto toPlane = [&](const glm::vec3& plane, float t0, float t1, float h0, float h1) {
        const glm::vec3 was = mid, wide = half, lowest = down, highest = up;
        pull(along, plane, t0, t1);
        const float a = -t0 * h0, b = -t1 * h0, c = -t0 * h1, e = -t1 * h1, from = std::min({a, b, c, e}), to = std::max({a, b, c, e});
        const glm::vec3 m = was + n * (0.5f * (from + to)), w = wide + glm::abs(n) * (0.5f * (to - from));
        const glm::vec3 low = glm::max(mid - half, m - w), high = glm::max(low, glm::min(mid + half, m + w));
        mid = 0.5f * (low + high), half = 0.5f * (high - low);
        // (its offset is in both ranges too)
        down = glm::max(down, lowest + glm::min(n * from, n * to)), up = glm::max(down, glm::min(up, highest + glm::max(n * from, n * to)));
    };
    switch (k.type) {
    case BrushType::Standard:
        push(n * (k.sign * s * k.r * 0.06f * share), fewest, greatest);
        break;
    case BrushType::Clay: {
        float over;
        const glm::vec3 plane = k.clayPlane(over);
        height(plane, least, most);
        // (on a thin sheet a far point's height is taken from farBehind further forward: it goes by that much more, away)
        most += d.farBehind;
        const float all = clayPull(s) * over * share;
        const bool every = k.sign > 0.0f ? most < 0.0f : least > 0.0f; // (the whole box is on the side that is filled)
        const bool any = k.sign > 0.0f ? least < 0.0f : most > 0.0f;
        // (a point on the other side stays: where the box reaches there the parts go from 0, and only the filled side's heights count)
        if (any) toPlane(plane, every ? fewest * all : 0.0f, greatest * all, k.sign > 0.0f ? std::min(least, 0.0f) : std::max(least, 0.0f), k.sign > 0.0f ? std::min(most, 0.0f) : std::max(most, 0.0f));
        if (any && d.farBehind > 0.0f) push(n * -d.farBehind, 0.0f, greatest * all);
        break;
    }
    case BrushType::Flatten: {
        const float all = s * (k.invert ? -0.5f : 1.0f) * share;
        height(k.areaCenter, least, most);
        toPlane(k.areaCenter, fewest * all, greatest * all, least, most);
        if (d.farBehind > 0.0f) push(n * (-d.farBehind * all), 0.0f, greatest); // (a thin sheet's far wall: its height is taken from farBehind further forward)
        break;
    }
    case BrushType::Trim: {
        const glm::vec3 plane = k.areaCenter - n * (k.sign * k.r * 0.02f * s);
        height(plane, least, most);
        const float behind = k.sign < 0.0f ? d.farBehind : 0.0f; // (a thin sheet's far wall, inverted: its height is taken from farBehind further forward)
        most += behind;
        const bool every = k.sign > 0.0f ? least > 0.0f : most < 0.0f, any = k.sign > 0.0f ? most > 0.0f : least < 0.0f;
        const float low = std::min(1.0f, std::sqrt(fewest) * trimGain(s)), high = std::min(1.0f, std::sqrt(greatest) * trimGain(s));
        if (any) toPlane(plane, every ? low * share : 0.0f, high * share, k.sign > 0.0f ? std::max(least, 0.0f) : std::min(least, 0.0f), k.sign > 0.0f ? std::max(most, 0.0f) : std::min(most, 0.0f)); // (the cut side's)
        if (any && behind > 0.0f) push(n * -behind, 0.0f, high * share);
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
        half += glm::vec3(reach), down -= glm::vec3(reach), up += glm::vec3(reach);
        break;
    }
    if (moves) moves[0] = down, moves[1] = up;
    half += glm::vec3(spare);
    lo = mid - half, hi = mid + half;
}

// The rays of a Micro level: they meet its heights, on the base as the dabs leave it, before the first dab too (the mesh's own ray gives up where the line misses
// the bare base: beside an outline). A way of its own beside the plain mesh's: a base point hangs on its neighbours' normals at every dab before, so all those a
// dab comes to go along as lay() takes them (Ride), not only those a line looks at, and nothing of it can be laid ahead.
struct Heights {
    const Mesh& start;
    const BVH& tree;
    const std::vector<ScreenSculpt::OnMesh>& dabs;
    const std::vector<Ball>& balls;
    std::function<float(uint32_t)> weightOf; // empty: nothing holds a point
    Ride ride;
    size_t rode = 0;             // dabs it has been through
    std::vector<uint64_t> whole; // tree nodes with all their points in it
    std::unordered_map<uint32_t, Around> nodes;
    std::vector<uint32_t> stack;
    size_t opened = 0; // (tests) leaves met by lines
    uint32_t lastLeaf = ~0u;

    Heights(const Mesh& m, const BVH& t, const std::vector<ScreenSculpt::OnMesh>& d, const std::vector<Ball>& b, std::function<float(uint32_t)> w)
        : start(m), tree(t), dabs(d), balls(b), weightOf(std::move(w)), ride(m), whole(t.nodeCount() / 64 + 1, 0) { microNodeRoomReady(m, t); }

    bool isWhole(uint32_t n) const { return whole[n / 64] >> (n % 64) & 1; }
    // The points a dab may come to that ride doesn't have yet: a point is seen its height off the base, and one no dab has moved still stands where the tree has it.
    void reach(const ScreenSculpt::OnMesh& d, std::vector<uint32_t>& out) {
        out.clear();
        const float wide = d.reach() * 1.001f;
        stack.assign(1, 0);
        while (!stack.empty()) {
            const uint32_t n = stack.back();
            stack.pop_back();
            if (n & kBoth) {
                const uint32_t at = n & ~kBoth, left = tree.leftChild(at);
                if (isWhole(left) && isWhole(left + 1)) whole[at / 64] |= uint64_t(1) << (at % 64);
                continue;
            }
            const AABB& box = tree.nodeBox(n);
            if (isWhole(n) || !meets(d.kernel.center, wide + microNodeRoom(start, tree, n) * 1.001f, box.min, box.max)) continue;
            if (tree.isInner(n)) {
                const uint32_t left = tree.leftChild(n);
                stack.push_back(n | kBoth), stack.push_back(left + 1), stack.push_back(left);
                continue;
            }
            for (const uint32_t id : tree.leafTriangles(n)) {
                if (id >= start.triangles.size()) continue;
                const glm::uvec3 t = start.triangles[id];
                for (const uint32_t v : {t.x, t.y, t.z})
                    if (!ride.has(v)) out.push_back(v);
            }
            whole[n / 64] |= uint64_t(1) << (n % 64);
        }
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
    }
    void follow() {
        std::vector<uint32_t> fresh;
        std::vector<float> holds;
        for (; rode < dabs.size(); ++rode) {
            fresh.clear();
            if (tree.nodeCount() > 0) reach(dabs[rode], fresh);
            if (!fresh.empty()) {
                holds.assign(weightOf ? fresh.size() : 0, 1.0f);
                poolFor(holds.size(), [&](size_t b, size_t e) {
                    for (size_t i = b; i < e; ++i) holds[i] = weightOf(fresh[i]);
                }, 32); // (a covered point's answer is a ray)
                ride.add(fresh, holds);
            }
            ride.through(std::span(&dabs[rode], 1));
        }
    }
    // Triangle `id` as the dabs so far leave it: its heights stand on this.
    MicroTriangle standing(uint32_t id) {
        MicroTriangle T;
        T.set(start, id, start.micro->n);
        const glm::uvec3 t = start.triangles[id];
        for (int c = 0; c < 3; ++c) {
            const uint32_t v = t[T.slot[c]];
            size_t k = 0;
            while (k < seen.size() && seen[k].first != v) ++k;
            if (k == seen.size()) seen.emplace_back(v, ride.normalNow(v));
            T.p[c] = ride.footOf(v), T.nrm[c] = seen[k].second;
        }
        return T;
    }
    std::vector<std::pair<uint32_t, glm::vec3>> seen; // the normals of the leaf in hand
    // Node n's heights and what the surface may bow out of its triangles: at most a third of a triangle's longest edge, which is no longer than its points' box.
    float room(uint32_t n, const Around& c) const { return microNodeRoom(start, tree, n) * 1.001f + glm::length(c.hi - c.lo) * (MicroMesh::kPhong * 2.0f / 3.0f * 1.001f); }
    // Node n's box with room for every dab added: round the base's points. What is seen of them lies within room() of it.
    Around& box(uint32_t n) {
        Around& c = nodes[n];
        if (!c.met) c.met = true, c.lo = tree.nodeBox(n).min, c.hi = tree.nodeBox(n).max;
        size_t k = c.done;
        if (k == dabs.size()) return c;
        const float off = microNodeRoom(start, tree, n) * 1.001f; // its points ask this far from where they are
        while (k < dabs.size()) {
            const size_t at = k / kBlock, end = std::min((at + 1) * kBlock, dabs.size());
            if (at < balls.size() && !meets(balls[at].center, balls[at].radius + off, c.lo, c.hi)) {
                k = end;
                continue;
            }
            for (; k < end; ++k)
                if (meets(dabs[k].kernel.center, dabs[k].reach() + off, c.lo, c.hi)) carry(dabs[k], bool(weightOf), c.allKept, c.fromLo, c.fromHi, c.lo, c.hi, nullptr, off);
        }
        c.done = uint32_t(dabs.size());
        return c;
    }

    bool cast(const glm::vec3& from, const glm::vec3& way, RayHit& hit, bool frontOnly) {
        if (tree.nodeCount() == 0) return false;
        const Mesh& mesh = start;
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
        const auto meetLeaf = [&](uint32_t n) { // (a Micro level's)
            const auto ids = tree.leafTriangles(n);
            if (ids.empty()) return;
            ++opened;
            seen.clear();
            glm::vec3 lo(std::numeric_limits<float>::max()), hi(-std::numeric_limits<float>::max());
            size_t k = 0;
            for (const uint32_t id : ids) {
                if (id >= mesh.triangles.size()) continue;
                const MicroTriangle T = standing(id);
                for (const glm::vec3& x : T.p) lo = glm::min(lo, x), hi = glm::max(hi, x);
                if (!skipHidden || !mesh.triangleHidden(id)) meetHeights(id, T);
                ++k;
            }
            if (k == 0) return;
            Around& leaf = box(n);
            leaf.lo = lo, leaf.hi = hi;
        };
        follow();
        const uint32_t before = lastLeaf; // (the next ray's hit is nearly always beside it: little behind need be looked at)
        uint32_t bestLeaf = before;
        if (before != ~0u) meetLeaf(before);
        stack.assign(1, 0);
        while (!stack.empty()) {
            const uint32_t n = stack.back();
            stack.pop_back();
            if (n & kBoth) { // both children have room for every dab: a box round the two has none of the width this one has gathered
                const uint32_t at = n & ~kBoth, left = tree.leftChild(at);
                const Around a = nodes[left], b = nodes[left + 1];
                Around& c = nodes[at];
                c.lo = glm::min(a.lo, b.lo), c.hi = glm::max(a.hi, b.hi);
                continue;
            }
            const Around& c = box(n);
            const float off = room(n, c);
            if (!slabs.meets(c.lo - off, c.hi + off, reach)) continue;
            if (tree.isInner(n)) {
                // The nearer child last, so it is looked at first and what lies behind a hit need not be: the answer is the same either way.
                const uint32_t left = tree.leftChild(n);
                const AABB &a = tree.nodeBox(left), &b = tree.nodeBox(left + 1);
                const bool leftNearer = glm::dot((a.min + a.max) - (b.min + b.max), way) < 0.0f;
                stack.push_back(n | kBoth);
                stack.push_back(left + (leftNearer ? 1 : 0));
                stack.push_back(left + (leftNearer ? 0 : 1));
                continue;
            }
            const float was = best;
            if (n != before) meetLeaf(n);
            if (best < was) bestLeaf = n;
        }
        if (!any) return false;
        lastLeaf = bestLeaf;
        hit.t = best, hit.triangle = bestTri, hit.position = from + way * best;
        const glm::vec3 n = glm::cross(found[1] - found[0], found[2] - found[0]);
        const float len = glm::length(n);
        hit.normal = len > 0.0f ? n / len : -way;
        return true;
    }

    size_t outside() { // (tests)
        follow();
        size_t out = 0;
        std::vector<std::pair<glm::vec3, glm::vec3>> over;
        const std::function<void(uint32_t)> down = [&](uint32_t n) {
            const Around& c = box(n);
            const float off = room(n, c);
            over.emplace_back(c.lo - off, c.hi + off);
            seen.clear();
            if (tree.isInner(n)) down(tree.leftChild(n)), down(tree.leftChild(n) + 1);
            else
                for (const uint32_t id : tree.leafTriangles(n)) {
                    if (id >= start.triangles.size()) continue;
                    const MicroMesh& mm = *start.micro;
                    const MicroTriangle T = standing(id);
                    for (uint32_t j = 0; j <= mm.n; ++j)
                        for (uint32_t i = 0; i + j <= mm.n; ++i) {
                            glm::vec3 x, normal;
                            T.eval(i, j, x, normal);
                            x += normal * (float(mm.disp[size_t(id) * mm.samples + MicroMesh::index(i, j, mm.n)]) * mm.step);
                            for (const auto& [lo, hi] : over) out += glm::any(glm::lessThan(x, lo)) || glm::any(glm::greaterThan(x, hi));
                        }
                }
            over.pop_back();
        };
        if (tree.nodeCount() > 0) down(0);
        return out;
    }
};

} // namespace

struct MeshRay::State {
    const Mesh* start = nullptr;
    const BVH* tree = nullptr;
    ScreenSculpt::Weight weight, atReach, imageWeight, imageAtReach;
    struct Held { // what holds a point back: asked once a stroke, the ray's corners and the planes' points alike
        float weight = 1.0f, other = 1.0f; // other: for what the dabs' images do
        glm::vec3 lean{0.0f}, otherLean{0.0f};
        bool leans = false;
    };
    Met<Held> held;
    std::vector<ScreenSculpt::OnMesh> dabs;
    bool carries = false;                 // a rule reads normals
    bool ruled = false, sheets = false;   // some dab has a rule; some dab met a thin Part
    Met<Corner> pages; // made as they are met: begin() costs next to nothing
    std::unordered_map<uint32_t, Around> nodes;
    uint32_t last = ~0u; // the triangle hit last
    struct Ground { // a plane's point: apart from the ray's corners, which go as lay() takes them
        At at;
        glm::vec3 from = ScreenSculpt::Point{}.from;
        glm::vec3 carried{0.0f, 0.0f, 1.0f}; // the normal a rule reads: gone along with the dabs, as lay() has it
        uint32_t done = 0, upright = 0; // dabs the place has been through; dabs the normal knows of
        bool met = false, turned = false; // turned: a corner of its triangles has moved
        // The corners of its triangles, each once, and three of them for each triangle in the mesh's order: its own, side by side. (The points of a plane lie far
        // apart; shared with the ray's they were looked up all over the memory, twenty a point and dab.) Made when its normal is first asked for.
        struct Of {
            uint32_t v = 0;
            Corner corner;
        };
        std::unique_ptr<Of[]> ring;
        // The same for the brushes without a rule, whose corners are a place and little else: all of it in one piece, so that a point is two or three lines of
        // memory; `froms` only once Clay has kept a place of one of them.
        std::unique_ptr<std::byte[]> piece; // the corners' places, their numbers, the threes
        std::unique_ptr<glm::vec3[]> froms;
        uint32_t n = 0, sides = 0; // corners; three for each triangle
        uint32_t leanDone = 0;     // dabs the places have been through
        glm::vec3* places() const { return reinterpret_cast<glm::vec3*>(piece.get()); }
        uint32_t* corners() const { return reinterpret_cast<uint32_t*>(piece.get() + n * sizeof(glm::vec3)); }
        uint16_t* threes() const { return reinterpret_cast<uint16_t*>(piece.get() + n * (sizeof(glm::vec3) + sizeof(uint32_t))); }
    };
    Met<Ground> ground;
    std::atomic<size_t> pieces{0}; // bytes of what they hold beside themselves
    std::vector<uint32_t> stack;
    Walked walked;
    std::vector<uint64_t> listed; // within(): the points it has met
    std::vector<uint32_t> entered, joined; // cast()'s: leaves whose corners are still to be brought up, nodes to take from their children then
    std::vector<std::pair<uint32_t, Corner*>> due;
    std::vector<Ball> balls; // one per full block
    std::unique_ptr<Heights> heights; // on a Micro level: its rays go that way
    std::vector<Ball> imageBalls;  // the same round the dabs' images, with a mirror
    std::optional<SymCopy> copy;
    std::shared_ptr<const LayAhead::Seen> seen; // the points after its first dabs
    const RayBoxes* boxes = nullptr;            // ... and the boxes round them, kept with it
    size_t from = 0;                            // how many dabs those are

    // `one`(dab) for the dabs from `k` on that can reach x as it is by then; x is `one`'s to move. The others cannot move it, so every bit is as if all were asked.
    template <class One> void through(const glm::vec3& x, size_t k, One&& one) const {
        while (k < dabs.size()) {
            const size_t b = k / kBlock, end = std::min((b + 1) * kBlock, dabs.size());
            if (b < balls.size()) {
                const auto outOf = [&](const Ball& ball) {
                    const glm::vec3 o = x - ball.center;
                    return glm::dot(o, o) >= ball.radius * ball.radius;
                };
                if (outOf(balls[b]) && (!copy || outOf(imageBalls[b]))) {
                    k = end;
                    continue;
                }
            }
            for (; k < end; ++k) one(dabs[k]);
        }
    }

    bool holds() const { return weight || atReach || imageWeight || imageAtReach; }
    // What holds v back, on the pen's side and on the image's: as Press's four have it in ground() and lay().
    const Held& holdOf(uint32_t v) {
        static const Held free;
        if (!holds()) return free;
        return held.once(v, [&](Held& h) {
            if (weight) h.weight = weight(v);
            h.other = imageWeight ? imageWeight(v) : h.weight; // (what the pen's eye doesn't see is not hidden from the image's)
            if (atReach && h.weight >= 0.0f && atReach(v) < 0.0f) h.weight = PictureWeights::kCovered;
            if (imageAtReach && h.other >= 0.0f && imageAtReach(v) < 0.0f) h.other = PictureWeights::kCovered;
        });
    }
    // ... and how fast it grows there.
    const Held& leansOf(uint32_t v) { // (one thread a point)
        const Held& had = holdOf(v);
        if (!weight && !imageWeight) return had;
        Held& h = held.at(v);
        if (!h.leans) {
            h.leans = true;
            if (weight) h.lean = weightLeans(*start, weight, v);
            h.otherLean = imageWeight ? weightLeans(*start, imageWeight, v) : h.lean;
        }
        return h;
    }

    // Whether the dab, or its image, can move a point at x.
    bool comesTo(const ScreenSculpt::OnMesh& d, const glm::vec3& x) const {
        const auto near = [&](const glm::vec3& at) {
            const glm::vec3 o = at - d.kernel.center;
            return glm::dot(o, o) < d.reach() * d.reach();
        };
        return near(x) || (copy && near(copy->point(x)));
    }
    // p.weight is the pen's side's, `other` the image's.
    void took(const ScreenSculpt::OnMesh& d, ScreenSculpt::Point& p, float other, bool normals) const {
        if (!copy) {
            if (p.weight > 0.0f) d.take(p, normals);
            return;
        }
        const ScreenSculpt::OnMesh::Image image{&*copy, other};
        if (p.weight > 0.0f || other > 0.0f) d.take(p, normals, glm::vec3(0.0f), &image);
    }

    const Corner& corner(uint32_t v) { return go(v, pages.at(v)); }
    const Corner& go(uint32_t v, Corner& c) {
        if (!c.met) {
            c.met = true, c.x = start->positions[v];
            if (start->normals.size() == start->positions.size()) c.normal = start->normals[v];
        }
        if (c.done == dabs.size()) return c;
        ScreenSculpt::Point p;
        p.x = c.x, p.from = c.from, p.normal = c.normal, p.index = v, p.note = c.note;
        if (c.done < from) seen->at(v, p), c.done = uint32_t(from); // (not there: none of those dabs has come near, it is as it was)
        bool asked = carries; // (as good as every corner a ray looks at lies outside most dabs: nothing asked for those)
        float other = 1.0f;
        const auto ask = [&] {
            const Held& h = holdOf(v);
            p.weight = h.weight, other = h.other, asked = true;
        };
        if (asked) ask();
        through(p.x, c.done, [&](const ScreenSculpt::OnMesh& d) {
            if (!asked) {
                if (!comesTo(d, p.x)) return;
                ask();
            }
            took(d, p, other, carries);
        });
        if (p.x != c.x) c.moved = p.x != start->positions[v];
        c.x = p.x, c.from = p.from, c.normal = p.normal, c.note = p.note, c.done = uint32_t(dabs.size());
        return c;
    }

    // The corners' places on through the dabs since: as go() moves them, to the bit, where no dab has a rule.
    void lean(Ground& g) {
        const size_t all = dabs.size(), n = g.n;
        if (g.leanDone == all) return;
        glm::vec3* const places = g.places();
        const uint32_t* const corners = g.corners();
        for (size_t i = 0; i < n; ++i) {
            ScreenSculpt::Point p;
            p.x = places[i];
            if (g.froms) p.from = g.froms[i];
            size_t k = g.leanDone;
            if (k < from) {
                p.index = corners[i];
                seen->at(p.index, p), k = from;
            }
            bool asked = false;
            float other = 1.0f;
            through(p.x, k, [&](const ScreenSculpt::OnMesh& d) {
                if (!comesTo(d, p.x)) return;
                if (!asked) {
                    asked = true, p.index = corners[i];
                    const Held& h = holdOf(p.index);
                    p.weight = h.weight, other = h.other;
                    if (sheets && start->normals.size() == start->positions.size()) p.normal = start->normals[p.index]; // (only a thin Part's far side is told by it)
                }
                took(d, p, other, false);
            });
            if (!std::isnan(p.from.x)) {
                if (!g.froms) {
                    g.froms = std::make_unique<glm::vec3[]>(n), pieces.fetch_add(n * sizeof(glm::vec3), std::memory_order_relaxed);
                    std::fill_n(g.froms.get(), n, ScreenSculpt::Point{}.from);
                }
                g.froms[i] = p.from;
            }
            if (p.x != places[i]) g.turned = g.turned || p.x != start->positions[corners[i]], places[i] = p.x;
        }
        g.leanDone = uint32_t(all);
    }

    // v's normal from its triangles as the dabs have left them, summed as Mesh::updateNormals does: the brush on the mesh has it anew after each dab. Until one of
    // their corners moves it is the mesh's own.
    void upright(uint32_t v, Ground& g) {
        const size_t all = dabs.size();
        if (g.upright == all) return;
        g.upright = uint32_t(all);
        if (!g.piece) {
            thread_local std::vector<uint32_t> corners;
            thread_local std::vector<uint16_t> threes;
            corners.clear(), threes.clear();
            for (const uint32_t t : start->vertexTriangles(v))
                for (int k = 0; k < 3; ++k) {
                    const uint32_t c = start->triangles[t][k];
                    const auto had = std::find(corners.begin(), corners.end(), c);
                    threes.push_back(uint16_t(had - corners.begin()));
                    if (had == corners.end()) corners.push_back(c);
                }
            const size_t bytes = corners.size() * (sizeof(glm::vec3) + sizeof(uint32_t)) + threes.size() * sizeof(uint16_t);
            g.piece = std::make_unique<std::byte[]>(std::max<size_t>(bytes, 1)), pieces.fetch_add(bytes, std::memory_order_relaxed);
            g.n = uint32_t(corners.size()), g.sides = uint32_t(threes.size());
            for (size_t i = 0; i < corners.size(); ++i) g.places()[i] = start->positions[corners[i]];
            std::copy(corners.begin(), corners.end(), g.corners());
            std::copy(threes.begin(), threes.end(), g.threes());
        }
        const uint16_t* const threes = g.threes();
        if (!ruled) {
            lean(g);
            glm::vec3 sum(0.0f);
            const glm::vec3* const places = g.places();
            for (size_t t = 0; t < g.sides; t += 3) {
                const glm::vec3 &a = places[threes[t]], &b = places[threes[t + 1]], &c = places[threes[t + 2]];
                sum += glm::cross(b - a, c - a);
            }
            const float long_ = glm::length(sum);
            if (g.turned && long_ > 1e-20f) g.at.normal = sum / long_;
            return;
        }
        if (!g.ring) {
            g.ring = std::make_unique<Ground::Of[]>(g.n), pieces.fetch_add(g.n * sizeof(Ground::Of), std::memory_order_relaxed);
            for (size_t i = 0; i < g.n; ++i) g.ring[i].v = g.corners()[i];
        }
        for (size_t i = 0; i < g.n; ++i) g.turned = go(g.ring[i].v, g.ring[i].corner).moved || g.turned;
        glm::vec3 sum(0.0f);
        for (size_t t = 0; t < g.sides; t += 3) {
            const glm::vec3 &a = g.ring[threes[t]].corner.x, &b = g.ring[threes[t + 1]].corner.x, &c = g.ring[threes[t + 2]].corner.x;
            sum += glm::cross(b - a, c - a);
        }
        const float long_ = glm::length(sum);
        if (g.turned && long_ > 1e-20f) g.at.normal = sum / long_;
    }

    // c with room for one dab more, and for its image's.
    void widen(Around& c, const ScreenSculpt::OnMesh& d) const {
        const bool held = holds();
        const bool here = meets(d.kernel.center, d.reach(), c.lo, c.hi);
        if (!copy || d.alone) {
            if (here) carry(d, held, c.allKept, c.fromLo, c.fromHi, c.lo, c.hi);
            return;
        }
        const ScreenSculpt::OnMesh image = turned(d, *copy);
        const bool there = meets(image.kernel.center, image.reach(), c.lo, c.hi);
        if (here && there) { // both offsets are taken from the same places, and summed
            glm::vec3 lo = c.lo, hi = c.hi, lo2 = c.lo, hi2 = c.hi, one[2], two[2];
            carry(d, held, c.allKept, c.fromLo, c.fromHi, lo, hi, one);
            carry(image, held, c.allKept, c.fromLo, c.fromHi, lo2, hi2, two);
            const glm::vec3 farthest = glm::max(glm::abs(c.lo), glm::abs(c.hi));
            const float spare = 2e-6f * (std::max({farthest.x, farthest.y, farthest.z}) + d.reach());
            c.lo += one[0] + two[0] - spare, c.hi += one[1] + two[1] + spare;
        } else if (here) {
            carry(d, held, c.allKept, c.fromLo, c.fromHi, c.lo, c.hi);
        } else if (there) {
            carry(image, held, c.allKept, c.fromLo, c.fromHi, c.lo, c.hi);
        }
    }

    // Node n's box with room for every dab added.
    Around& box(uint32_t n) {
        Around& c = nodes[n];
        if (!c.met) {
            c.met = true, c.done = uint32_t(boxes ? boxes->dabs() : from); // (the boxes may be of an earlier dab than the points)
            if (const RayBoxes::Box* b = boxes ? boxes->of(n) : nullptr) c.lo = b->lo, c.hi = b->hi, c.fromLo = b->fromLo, c.fromHi = b->fromHi, c.bunch = b->bunch, c.allKept = b->allKept;
            else c.lo = tree->nodeBox(n).min, c.hi = tree->nodeBox(n).max;
        }
        size_t k = c.done;
        while (k < dabs.size()) {
            const size_t at = k / kBlock, end = std::min((at + 1) * kBlock, dabs.size());
            if (at < balls.size() && !meets(balls[at].center, balls[at].radius, c.lo, c.hi) && !(copy && meets(imageBalls[at].center, imageBalls[at].radius, c.lo, c.hi))) {
                k = end;
                continue;
            }
            for (; k < end; ++k) widen(c, dabs[k]), ++walked.widened;
        }
        c.done = uint32_t(dabs.size());
        return c;
    }
};

MeshRay::MeshRay() = default;
MeshRay::~MeshRay() = default;

void MeshRay::begin(const Mesh& start, const BVH& tree, const ScreenSculpt::Weight& weight, const ScreenSculpt::Weight& atReach, const ScreenSculpt::Weight& imageWeight, const ScreenSculpt::Weight& imageAtReach) {
    s_ = std::make_unique<State>();
    s_->start = &start, s_->tree = &tree, s_->weight = weight, s_->atReach = atReach, s_->imageWeight = imageWeight, s_->imageAtReach = imageAtReach;
    s_->pages.begin(start.vertexCount()), s_->ground.begin(start.vertexCount());
    if (s_->holds()) s_->held.begin(start.vertexCount());
    if (Shown(start).micro) {
        State& s = *s_;
        s.heights = std::make_unique<Heights>(start, tree, s.dabs, s.balls, s.holds() ? [&s](uint32_t v) { return s.holdOf(v).weight; } : std::function<float(uint32_t)>());
    }
}

size_t MeshRay::bytes() const { return s_ ? s_->pages.bytes() + s_->ground.bytes() + s_->pieces.load(std::memory_order_relaxed) + s_->held.bytes() + s_->nodes.size() * (sizeof(Around) + 32) + s_->dabs.size() * sizeof(ScreenSculpt::OnMesh) : 0; }

void MeshRay::mirror(const SymCopy& copy) {
    if (s_ && s_->dabs.empty()) s_->copy = copy;
}

void MeshRay::add(const ScreenSculpt::OnMesh& dab) {
    if (!s_) return;
    s_->dabs.push_back(dab);
    s_->carries = s_->carries || (dab.rule && dab.rule->normals);
    s_->ruled = s_->ruled || dab.rule, s_->sheets = s_->sheets || dab.farBehind > 0.0f || dab.otherFarBehind > 0.0f;
    if (const std::vector<ScreenSculpt::OnMesh>& all = s_->dabs; all.size() % kBlock == 0) {
        Ball ball;
        for (size_t k = all.size() - kBlock; k < all.size(); ++k) ball.center += all[k].kernel.center / float(kBlock);
        for (size_t k = all.size() - kBlock; k < all.size(); ++k) // (a hundredth of the radius beside its reach a dab still turns a normal at a mask's edge: take() looks that far)
            ball.radius = std::max(ball.radius, 1.0001f * (glm::distance(ball.center, all[k].kernel.center) + all[k].reach() + 0.02f * all[k].kernel.r));
        s_->balls.push_back(ball);
        if (s_->copy) s_->imageBalls.push_back({s_->copy->point(ball.center), ball.radius});
    }
}

void MeshRay::laid(std::shared_ptr<const LayAhead::Seen> seen) {
    if (!s_ || seen == s_->seen || s_->heights) return;
    State& s = *s_;
    const RayBoxes* boxes = seen ? static_cast<const RayBoxes*>(seen->beside.get()) : nullptr;
    if (seen && (seen->mesh != s.start || !boxes || boxes->dabs() > seen->dabs || seen->dabs > s.dabs.size())) return; // (not this stroke's)
    const bool kept = boxes && boxes == s.boxes;    // the same boxes as before: what was carried on from them holds
    s.from = seen ? seen->dabs : 0, s.boxes = boxes, s.seen = std::move(seen);
    // (each from its new box, but one taken from its points at a later dab than these boxes is the better one; the points stay, those behind take their place
    // from what is laid when next asked for)
    if (!kept) std::erase_if(s.nodes, [&](const auto& node) { return !boxes || node.second.walked <= boxes->dabs(); });
}

bool MeshRay::cast(const glm::vec3& from, const glm::vec3& way, RayHit& hit, bool frontOnly) {
    if (!s_) return false;
    State& s = *s_;
    const Mesh& mesh = *s.start;
    if (s.heights) return s.heights->cast(from, way, hit, frontOnly);
    if (s.dabs.empty()) return s.tree->raycast(mesh, from, way, hit, frontOnly);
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
    // The leaves the ray entered, together: their corners on all threads (each once, so no bit depends on how they are shared out), then the triangles and the
    // boxes one after the other.
    const auto walk = [&] {
        s.due.clear(), s.walked.entered += s.entered.size();
        for (const uint32_t n : s.entered)
            trianglesUnder(*s.tree, n, [&](uint32_t id) {
                if (id >= mesh.triangles.size()) return;
                const auto& t = mesh.triangles[id];
                for (const uint32_t v : {t.x, t.y, t.z})
                    if (Corner& c = s.pages.at(v); !c.due && c.done != s.dabs.size()) c.due = true, s.due.emplace_back(v, &c);
            });
        s.walked.corners += s.due.size();
        for (const auto& d : s.due) s.walked.moved += s.dabs.size() - d.second->done;
        poolFor(s.due.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) s.go(s.due[i].first, *s.due[i].second), s.due[i].second->due = false;
        }, 64);
        for (const uint32_t n : s.entered) {
            glm::vec3 lo(std::numeric_limits<float>::max()), hi(-std::numeric_limits<float>::max());
            glm::vec3 fromLo(std::numeric_limits<float>::max()), fromHi(-std::numeric_limits<float>::max());
            bool allKept = true;
            trianglesUnder(*s.tree, n, [&](uint32_t id) {
                if (id >= mesh.triangles.size()) return;
                const auto& t = mesh.triangles[id];
                for (const uint32_t v : {t.x, t.y, t.z}) {
                    const Corner& p = s.corner(v);
                    lo = glm::min(lo, p.x), hi = glm::max(hi, p.x);
                    if (std::isnan(p.from.x)) allKept = false;
                    else fromLo = glm::min(fromLo, p.from), fromHi = glm::max(fromHi, p.from);
                }
                meet(id);
            });
            if (lo.x > hi.x) continue; // (no triangle in it)
            Around& leaf = s.nodes[n];
            leaf.lo = lo, leaf.hi = hi, leaf.fromLo = fromLo, leaf.fromHi = fromHi, leaf.allKept = allKept, leaf.walked = uint32_t(s.dabs.size());
        }
        s.entered.clear();
    };
    s.stack.assign(1, 0), s.entered.clear(), s.joined.clear();
    size_t batch = 4; // (the first few alone: the hit spares what lies behind it. Twice as many each time after)
    while (!s.stack.empty()) {
        const uint32_t n = s.stack.back();
        s.stack.pop_back();
        if (n & kBoth) { // both children have room for every dab: taken from them once their leaves are walked
            s.joined.push_back(n & ~kBoth);
            continue;
        }
        const Around& c = s.box(n);
        if (!slabs.meets(c.lo, c.hi, reach)) continue;
        if (!c.bunch && s.tree->isInner(n)) {
            // The nearer child last, so it is looked at first and what lies behind a hit need not be: the answer is the same either way.
            const uint32_t left = s.tree->leftChild(n);
            const AABB &a = s.tree->nodeBox(left), &b = s.tree->nodeBox(left + 1);
            const bool leftNearer = glm::dot((a.min + a.max) - (b.min + b.max), way) < 0.0f;
            s.stack.push_back(n | kBoth);
            s.stack.push_back(left + (leftNearer ? 1 : 0));
            s.stack.push_back(left + (leftNearer ? 0 : 1));
            continue;
        }
        s.entered.push_back(n);
        if (s.entered.size() >= batch) walk(), batch = std::min(kBatch, batch * 2);
    }
    walk();
    for (const uint32_t n : s.joined) { // (children before their parents)
        // (a box round the two has none of the width this one has gathered)
        const uint32_t left = s.tree->leftChild(n);
        const Around &a = s.nodes[left], &b = s.nodes[left + 1];
        const glm::vec3 lo = glm::min(a.lo, b.lo), hi = glm::max(a.hi, b.hi);
        Around& c = s.nodes[n];
        c.lo = lo, c.hi = hi;
        c.fromLo = glm::min(a.fromLo, b.fromLo), c.fromHi = glm::max(a.fromHi, b.fromHi), c.allKept = a.allKept && b.allKept;
        c.walked = std::min(a.walked, b.walked);
    }
    if (!any) return false;
    s.last = bestTri;
    hit.t = best, hit.triangle = bestTri, hit.position = from + way * best;
    const glm::vec3 n = glm::cross(found[1] - found[0], found[2] - found[0]);
    const float len = glm::length(n);
    hit.normal = len > 0.0f ? n / len : -way;
    return true;
}

void MeshRay::ask(std::span<const uint32_t> points, const glm::vec3& centre, float radius) {
    State& s = *s_;
    // Where each is and, if it is in the ball, its normal. Each writes its own place alone, so how they are shared out changes no bit.
    poolFor(points.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            const glm::vec3 o = place(points[i]) - centre;
            if (glm::dot(o, o) < radius * radius) at(points[i]);
        }
    }, s.atReach || s.imageAtReach ? 64 : 512); // (a covered point's answer is a ray)
}

void MeshRay::normals(std::span<const uint32_t> points, glm::vec3* out) {
    State& s = *s_;
    const Mesh& mesh = *s.start;
    if (s.heights) {
        s.heights->follow();
        poolFor(points.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) out[i] = s.heights->ride.normalNow(points[i]);
        }, 512);
        return;
    }
    const bool rings = mesh.hasRings();
    poolFor(points.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            const uint32_t v = points[i];
            if (!rings) {
                out[i] = at(v).normal;
                continue;
            }
            State::Ground& g = s.ground.at(v); // (its corners are asked, the point itself is one of them: not where it stands and what holds it)
            if (!g.met && g.upright == 0 && mesh.normals.size() == mesh.positions.size()) g.at.normal = mesh.normals[v];
            s.upright(v, g);
            out[i] = g.at.normal;
        }
    }, s.atReach || s.imageAtReach ? 64 : 512);
}

const glm::vec3& MeshRay::place(uint32_t v) {
    State& s = *s_;
    const Mesh& mesh = *s.start;
    State::Ground& g = s.ground.at(v);
    if (!g.met) {
        g.met = true, g.at.x = mesh.positions[v];
        if (mesh.normals.size() == mesh.positions.size()) {
            g.carried = mesh.normals[v];
            if (g.upright == 0) g.at.normal = g.carried; // (normals() may have been here before)
        }
        const State::Held& h = s.leansOf(v);
        g.at.weight = h.weight, g.at.lean = h.lean, g.at.otherWeight = h.other, g.at.otherLean = h.otherLean;
    }
    if (g.done == s.dabs.size()) return g.at.x;
    ScreenSculpt::Point p{g.at.x, g.from, g.carried, g.at.weight, v, g.at.note};
    const ScreenSculpt::OnMesh::Image image{s.copy ? &*s.copy : nullptr, g.at.otherWeight, g.at.otherLean};
    s.through(p.x, g.done, [&](const ScreenSculpt::OnMesh& d) { d.carry(p, std::exp2(2.0f * std::clamp(d.kernel.focal, -1.0f, 1.0f)), g.at.lean, s.copy ? &image : nullptr); });
    g.from = p.from, g.at.x = p.x, g.carried = p.normal, g.at.note = p.note, g.done = uint32_t(s.dabs.size());
    return g.at.x;
}

const MeshRay::At& MeshRay::at(uint32_t v) {
    State& s = *s_;
    place(v);
    State::Ground& g = s.ground.at(v);
    if (s.start->hasRings()) s.upright(v, g);
    else g.at.normal = g.carried; // (nobody has built its rings)
    return g.at;
}

MeshRay::Walked MeshRay::walked() const { return s_ ? s_->walked : Walked{}; }
size_t MeshRay::dabsLaid() const { return s_ ? s_->dabs.size() : 0; }

float MeshRay::moved(const glm::vec3& centre, float radius, size_t since) const {
    float pad = 0.0f;
    if (!s_) return pad;
    for (size_t i = s_->dabs.size(); i-- > since;) {
        const auto* d = &s_->dabs[i];
        const float go = most(*d), reach = d->reach() + radius + pad + 2.0f * go;
        const auto near = [&](const glm::vec3& at) {
            const glm::vec3 off = at - centre;
            return glm::dot(off, off) < reach * reach;
        };
        if (near(d->kernel.center)) pad += go;
        if (s_->copy && !d->alone && near(s_->copy->point(d->kernel.center))) pad += go;
    }
    return pad;
}

void MeshRay::within(const glm::vec3& centre, float radius, const std::function<bool(uint32_t)>& keep, std::vector<uint32_t>& points, size_t few, float known) {
    points.clear();
    if (!s_ || s_->tree->nodeCount() == 0) return;
    State& s = *s_;
    const Mesh& mesh = *s.start;
    s.listed.resize((mesh.vertexCount() + 63) / 64, 0); // (a bit for every point listed or turned down, all clear again at the end)
    size_t low = s.listed.size(), high = 0;
    const auto one = [&](uint32_t v) {
        const size_t w = v / 64;
        const uint64_t bit = uint64_t(1) << (v % 64);
        if (s.listed[w] & bit) return;
        s.listed[w] |= bit, low = std::min(low, w), high = std::max(high, w + 1);
        if (keep(v)) points.push_back(v);
    };
    // (With the tree's owner list each point is met once, in its own leaf; else at every corner of every triangle.)
    const bool owned = s.tree->ownsFor(mesh);
    std::vector<uint32_t> met; // (owned: the nodes whose own points are looked at, on the threads, after the walk)
    s.stack.assign(1, 0);
    while (!s.stack.empty()) {
        const uint32_t n = s.stack.back();
        s.stack.pop_back();
        if (known > 0.0f) {
            const AABB& own = s.tree->nodeBox(n);
            const glm::vec3 far = glm::max(glm::abs(own.min - centre), glm::abs(own.max - centre));
            if (glm::dot(far, far) < known * known) continue;
        }
        const Around& c = s.box(n);
        if (!meets(centre, radius, c.lo, c.hi)) continue;
        ++s.walked.nodes;
        // (no finer than `few` points: `keep` looks at each of them on the threads, a node's box is brought through every dab here. Some more points come along
        // at the edge; where each one is now says who is in the ball. Only where the ball holds many: a small brush's walk is short down to the leaves, and a node
        // of some hundred points would bring many times what it finds. How many: as dense as this node was at the start, its points on half its box's diagonal squared.)
        const size_t under = owned ? s.tree->ownedUnder(n).size() : 0;
        const AABB& own = s.tree->nodeBox(n);
        const glm::vec3 wide = own.max - own.min;
        const bool closed = owned && under <= few && float(under) * 6.2832f * radius * radius >= kManyInBall * glm::dot(wide, wide);
        if (!c.bunch && s.tree->isInner(n) && !closed) {
            s.stack.push_back(s.tree->leftChild(n)), s.stack.push_back(s.tree->leftChild(n) + 1);
            continue;
        }
        if (owned) {
            met.push_back(n);
            continue;
        }
        trianglesUnder(*s.tree, n, [&](uint32_t id) {
            if (id >= mesh.triangles.size()) return;
            const auto& t = mesh.triangles[id];
            one(t.x), one(t.y), one(t.z);
        });
    }
    constexpr size_t kNodes = 64;
    std::vector<std::vector<uint32_t>> parts((met.size() + kNodes - 1) / kNodes);
    poolFor(met.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i)
            for (const uint32_t v : s.tree->ownedUnder(met[i]))
                if (keep(v)) parts[b / kNodes].push_back(v);
    }, kNodes);
    for (const auto& p : parts) points.insert(points.end(), p.begin(), p.end());
    if (low < high) std::fill(s.listed.begin() + ptrdiff_t(low), s.listed.begin() + ptrdiff_t(high), 0);
}

size_t MeshRay::outside() {
    if (!s_) return 0;
    State& s = *s_;
    if (s.heights) return s.heights->outside();
    const Mesh& mesh = *s.start;
    size_t out = 0;
    std::vector<std::pair<glm::vec3, glm::vec3>> over; // the boxes of the node and all above it
    const std::function<void(uint32_t)> down = [&](uint32_t n) {
        const Around& c = s.box(n);
        over.emplace_back(c.lo, c.hi);
        if (!c.bunch && s.tree->isInner(n)) down(s.tree->leftChild(n)), down(s.tree->leftChild(n) + 1);
        else
            trianglesUnder(*s.tree, n, [&](uint32_t id) {
                if (id >= mesh.triangles.size()) return;
                const auto& t = mesh.triangles[id];
                for (const uint32_t v : {t.x, t.y, t.z}) {
                    const glm::vec3 x = s.corner(v).x;
                    for (const auto& [lo, hi] : over) out += glm::any(glm::lessThan(x, lo)) || glm::any(glm::greaterThan(x, hi));
                }
            });
        over.pop_back();
    };
    if (s.tree->nodeCount() > 0) down(0);
    return out;
}

const std::vector<ScreenSculpt::OnMesh>& MeshRay::dabs() const { return s_->dabs; }
glm::uvec3 MeshRay::work() const {
    const Heights* h = s_->heights.get();
    return h ? glm::uvec3(h->nodes.size(), h->opened, h->ride.taken) : glm::uvec3(s_->nodes.size(), 0, 0);
}

bool MeshRay::ready() const { return s_ != nullptr; }
void MeshRay::end() { s_.reset(); }

} // namespace sf
