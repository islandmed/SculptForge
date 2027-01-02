// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Where the pen touches the mesh at an edge while strokes before its own wait (ScreenSculpt::place). The picture knows what it saw at the first press: an edge the waiting
// strokes push over what lay behind it, or draw back, is there or not by half a pixel, and the pen lands on the wrong surface. The points that go along say which
// surfaces are near the line of sight; from them it is a few steps along the mesh to the faces the line meets.
#include "core/RayTriangle.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptNow.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <limits>
#include <unordered_set>

namespace sf {
namespace {
constexpr float kBeside = 4.0f; // px: so near the line another surface makes an edge
constexpr float kApart = 3.0f;  // ... or so many times as far as the fourth nearest point
constexpr float kMost = 32.0f;  // px: never farther
constexpr float kStep = 0.04f;  // of the brush's radius: so far before or behind
constexpr float kSame = 0.02f;  // of the brush's radius: no other place
constexpr float kReach = 1.25f; // of a dab's: what it moved is within that of its middle
constexpr size_t kSample = 1 << 16, kCorners = 1 << 16; // points: looked through, kept at the most
constexpr float kNear = 9.0f;   // ... that far from the line, squared, in the width of their own faces
constexpr size_t kAlong = 1024; // points followed at an outline, at most
constexpr int kWalk = 64;       // steps from a point to the line, at most
constexpr size_t kToShown = 4;  // points from which the place the picture shows is looked for
constexpr float kFine = 4.0f;   // px: a coarse surface's points needn't stand closer (of those farther apart by themselves, all)
} // namespace

struct ScreenSculpt::AtEdge {
    explicit AtEdge(const ScreenSculpt& of) : s(of), g(*of.ground_), look(*of.now_), now_(*of.now_), mesh(of.now_->mesh()), corners(kept(g)) {
        eye = glm::vec3(s.back_[3]), axis = -glm::normalize(glm::vec3(s.back_[2]));
        const size_t on = size_t(look.strokes());
        from = on == 0 ? 0 : on <= g.strokes.size() ? g.strokes[on - 1] : g.past.size();
        if (corners.strokes != look.strokes() || corners.of.size() > kCorners || corners.beside.size() > kCorners) corners.of.clear(), corners.beside.clear(), corners.strokes = look.strokes();
        for (size_t i = from; i < g.past.size(); ++i) {
            const OnMesh& d = g.past[i];
            const float far = kReach * d.reach();
            Ball& b = balls.emplace_back();
            b.at = d.kernel.center, b.far = far * far;
            if (g.images[i]) b.other = g.images[i]->inversePoint(d.kernel.center), b.twice = true;
            b.across = d.kernel.viewFalloff || kEveryDab; // (it reaches along the line of sight: no ball holds all it can touch)
        }
    }
    // Where a dab, and its image, can do anything to a point. Most points are in hardly any dab's: asked first, for they are many times as quick to ask as the dab.
    struct Ball {
        glm::vec3 at{0.0f}, other{0.0f};
        float far = 0.0f; // squared
        bool twice = false, across = false;
        bool holds(const glm::vec3& x) const {
            const glm::vec3 o = x - at, t = x - other;
            return across || glm::dot(o, o) < far || (twice && glm::dot(t, t) < far);
        }
    };
    static Ground::Corners& kept(Ground& g) {
        if (!g.corners) g.corners = std::make_unique<Ground::Corners>();
        return *g.corners;
    }
    struct Line {
        glm::vec3 from, way;
    };
    Line line(float x, float y) const {
        const glm::vec3 c = s.inMesh(x, y, 0.0f);
        if (!s.ortho_) return {eye, glm::normalize(c - eye)};
        return {c - axis * (2.0f * std::abs(s.d0_)), axis};
    }
    float pixelAt(float along) const { return (s.ortho_ ? 1.0f : along) / s.f_; }
    // The stretch of the line at x, y that the dabs since the first picture can have moved something onto or off, `r` px round it. False: none, the picture has it right.
    bool reached(float x, float y, float r) {
        const Line l = line(x, y);
        float lo = std::numeric_limits<float>::max(), hi = -lo;
        const auto by = [&](const glm::vec3& centre, float reach) {
            const glm::vec3 o = centre - l.from;
            const float along = glm::dot(o, l.way), all = kReach * reach, wide = all + r * pixelAt(std::max(along, 0.0f)), off = glm::dot(o, o) - along * along;
            if (along + all > 0.0f && off < wide * wide) lo = std::min(lo, along - all), hi = std::max(hi, along + all);
        };
        for (size_t i = 0; i < g.past.size(); ++i) {
            by(g.past[i].kernel.center, g.past[i].reach());
            if (g.images[i]) by(g.images[i]->point(g.past[i].kernel.center), g.past[i].reach());
        }
        if (!(lo < hi)) return false;
        lo = std::max(lo, 0.0f);
        nearest = lo;
        return true;
    }
    // The points whose pixel is within `r` of x, y: of a sample of them all, which is enough to say what surfaces are there.
    struct Seen {
        float x, y, along;
        uint32_t i;
        bool facing;
    };
    // `faces`: which way they look is wanted too (of a coarse surface's: by the faces round it).
    std::vector<Seen> gather(float x, float y, float r, bool faces) {
        const float close = std::max(nearest, 0.5f * std::abs(s.d0_)); // (no point is nearer to the eye than the nearest the picture showed, but for what has come up since)
        const auto since = [&] { return (g.shifted - g.byPixel->shifted) / pixelAt(close); };
        if (!g.byPixel || g.byPixel->points != g.pos.size() || since() > 2.0f * kMost) index();
        const Ground::ByPixel& cells = *g.byPixel;
        const Line l = line(x, y);
        const glm::mat4 way = s.v_.proj * s.v_.view;
        const float far = r + since() + 1.0f; // (nothing has moved farther since)
        const auto cell = [&](float v, int n) { return int(std::clamp(std::floor(v / kMost) + 1.0f, 0.0f, float(n - 1))); };
        const Dabs dabs = cells.sparse.empty() ? Dabs{} : dabsSince(cells.past);
        std::vector<Seen> out;
        for (int cy = cell(y - far, cells.high); cy <= cell(y + far, cells.high); ++cy) {
            const size_t row = size_t(cy) * size_t(cells.wide);
            for (uint32_t n = cells.from[row + size_t(cell(x - far, cells.wide))]; n < cells.from[row + size_t(cell(x + far, cells.wide)) + 1]; ++n) {
                const uint32_t i = cells.who[n];
                const float along = glm::dot(g.pos[i] - l.from, l.way);
                if (!(along > 0.0f)) continue; // (all of the line: what the dabs moved away may show what they never came near)
                const glm::vec4 c = way * glm::vec4(g.pos[i], 1.0f);
                const float px = (c.x / c.w * 0.5f + 0.5f) * float(s.v_.width), py = (c.y / c.w * 0.5f + 0.5f) * float(s.v_.height);
                if (std::abs(px - x) < r && std::abs(py - y) < r) out.push_back({px, py, along, i, glm::dot(g.nrm[i], l.way) < 0.0f});
            }
            if (cells.sparse.empty()) continue;
            for (uint32_t n = cells.sparseFrom[row + size_t(cell(x - far, cells.wide))]; n < cells.sparseFrom[row + size_t(cell(x + far, cells.wide)) + 1]; ++n) {
                const uint32_t v = cells.sparse[n], i = uint32_t(g.pos.size()) + n;
                const glm::vec3 at = dabs.reach(cells.sparseAt[n]) ? place(v, goneAt(i)) : cells.sparseAt[n];
                const float along = glm::dot(at - l.from, l.way);
                if (!(along > 0.0f)) continue;
                const glm::vec4 c = way * glm::vec4(at, 1.0f);
                const float px = (c.x / c.w * 0.5f + 0.5f) * float(s.v_.width), py = (c.y / c.w * 0.5f + 0.5f) * float(s.v_.height);
                if (std::abs(px - x) < r && std::abs(py - y) < r) out.push_back({px, py, along, i, faces && looksHere(v, goneAt(i), l.way)});
            }
        }
        return out;
    }
    // A Seen's point: one of those that go along, or behind them one of the coarse surfaces'.
    uint32_t whoIs(uint32_t i) const { return i < g.pos.size() ? g.who[i] : g.byPixel->sparse[i - g.pos.size()]; }
    bool goneAt(uint32_t i) const {
        if (i < g.pos.size()) return g.gone(i);
        const uint32_t v = whoIs(i);
        return (g.asked && g.asked->by && g.asked->by[v] == 2) || now_.weight(v) < 0.0f;
    }
    // Can a dab from `since` on have moved what is at a place? Asked by many: some dabs in a row, which mostly lie together, have a box round them.
    struct Dabs {
        static constexpr size_t kRow = 16;
        struct Box {
            glm::vec3 low{std::numeric_limits<float>::max()}, high{-std::numeric_limits<float>::max()};
        };
        std::vector<glm::vec4> balls; // (the middle, the reach squared)
        std::vector<Box> boxes;
        bool reach(const glm::vec3& at) const {
            for (size_t b = 0; b < boxes.size(); ++b) {
                if (glm::any(glm::lessThan(at, boxes[b].low)) || glm::any(glm::greaterThan(at, boxes[b].high))) continue;
                for (size_t i = b * kRow; i < std::min(balls.size(), (b + 1) * kRow); ++i) {
                    const glm::vec3 o = at - glm::vec3(balls[i]);
                    if (glm::dot(o, o) < balls[i].w) return true;
                }
            }
            return false;
        }
    };
    Dabs dabsSince(size_t since) const {
        Dabs all;
        const auto add = [&](const glm::vec3& centre, float reach) {
            if (all.balls.size() % Dabs::kRow == 0) all.boxes.emplace_back();
            all.balls.emplace_back(centre, reach * reach);
            all.boxes.back().low = glm::min(all.boxes.back().low, centre - reach), all.boxes.back().high = glm::max(all.boxes.back().high, centre + reach);
        };
        for (size_t i = since; i < g.past.size(); ++i) add(g.past[i].kernel.center, kReach * g.past[i].reach());
        for (size_t i = since; i < g.past.size(); ++i)
            if (g.images[i]) add(g.images[i]->point(g.past[i].kernel.center), kReach * g.past[i].reach());
        return all;
    }
    bool looksHere(uint32_t v, bool gone, const glm::vec3& way) {
        glm::vec3 n(0.0f);
        for (const uint32_t t : mesh.vertexTriangles(v)) {
            const glm::uvec3 c = mesh.triangles[t];
            const glm::vec3 a = place(c.x, gone);
            n += glm::cross(place(c.y, gone) - a, place(c.z, gone) - a);
        }
        return glm::dot(n, way) < 0.0f;
    }
    // About kSample of the points, by the square of kMost pixels each is in now; those outside the view in a rim round it.
    void index() const {
        const auto t0 = std::chrono::steady_clock::now();
        const size_t each = std::max<size_t>(1, g.pos.size() / kSample), n = g.pos.size() / each;
        const auto one = [&](size_t k) { return k * each + (k * 2654435761u >> 7) % each; }; // (scattered: a mesh in rows has whole rows of any fixed step)
        auto by = std::make_unique<Ground::ByPixel>();
        by->points = g.pos.size(), by->shifted = g.shifted;
        by->wide = int(float(s.v_.width) / kMost) + 3, by->high = int(float(s.v_.height) / kMost) + 3;
        const glm::mat4 way = s.v_.proj * s.v_.view;
        std::vector<uint32_t> in(n);
        poolFor(n, [&](size_t b, size_t e) {
            for (size_t k = b; k < e; ++k) {
                const glm::vec4 c = way * glm::vec4(g.pos[one(k)], 1.0f);
                const auto cell = [](float v, float all, int most) { return int(std::clamp(std::floor((v * 0.5f + 0.5f) * all / kMost) + 1.0f, 0.0f, float(most - 1))); };
                in[k] = c.w > 0.0f ? uint32_t(cell(c.y / c.w, float(s.v_.height), by->high) * by->wide + cell(c.x / c.w, float(s.v_.width), by->wide)) : 0;
            }
        }, 1 << 13);
        by->from.assign(size_t(by->wide) * size_t(by->high) + 1, 0);
        for (const uint32_t c : in) ++by->from[c + 1];
        for (size_t c = 1; c < by->from.size(); ++c) by->from[c] += by->from[c - 1];
        by->who.resize(n);
        std::vector<uint32_t> next(by->from.begin(), by->from.end() - 1);
        for (size_t k = 0; k < n; ++k) by->who[next[in[k]]++] = uint32_t(one(k));
        by->past = g.past.size();
        if (now_.sparse && now_.sparse->fits(mesh)) coarse(*by, way);
        g.byPixel = std::move(by);
        ++s.edgeCells_.times, s.edgeCells_.along = g.pos.size(), s.edgeCells_.looked = n, s.edgeCells_.sparse = g.byPixel->sparse.size();
        s.edgeCells_.most = std::max(s.edgeCells_.most, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    }
    // The coarse surfaces' points into the same cells: those in the picture, of each kind so many that they stand kFine pixels apart, SparsePoints::kEach in all.
    // (Not of a kind of which the points that go along stand no more than twice as far apart as the list's own would, nor of the next kind, where they again stand
    // twice as far: an even model is all of that, and would be looked through twice.)
    void coarse(Ground::ByPixel& by, const glm::mat4& way) const {
        const SparsePoints& all = *now_.sparse;
        int held = SparsePoints::kNone;
        for (const SparsePoints::Kind& kind : all.kinds)
            if (4.0 * double(by.who.size()) * double(kind.found) >= double(all.points) * double(kind.to - kind.from)) held = std::max(held, kind.wide);
        std::vector<SparsePoints::Kind> kinds;
        for (const SparsePoints::Kind& kind : all.kinds)
            if (held == SparsePoints::kNone || kind.wide > held + 1) kinds.push_back(kind);
        if (kinds.empty()) return;
        const size_t cells = size_t(by.wide) * size_t(by.high);
        std::vector<uint32_t> in(all.who.size());
        std::vector<glm::vec3> at(all.who.size());
        const Dabs dabs = dabsSince(from);
        const auto cell = [&](const glm::vec3& p) {
            const glm::vec4 c = way * glm::vec4(p, 1.0f);
            const float cx = std::floor((c.x / c.w * 0.5f + 0.5f) * float(s.v_.width) / kMost) + 1.0f, cy = std::floor((c.y / c.w * 0.5f + 0.5f) * float(s.v_.height) / kMost) + 1.0f;
            return c.w > 0.0f && cx >= 0.0f && cy >= 0.0f && cx < float(by.wide) && cy < float(by.high) ? uint32_t(cy) * uint32_t(by.wide) + uint32_t(cx) : uint32_t(cells);
        };
        std::vector<uint32_t> ask;
        for (const SparsePoints::Kind& kind : kinds)
            for (uint32_t k = kind.from; k < kind.to; ++k) ask.push_back(k);
        poolFor(ask.size(), [&](size_t b, size_t e) {
            for (size_t n = b; n < e; ++n) {
                const uint32_t k = ask[n];
                at[k] = look.place(all.who[k]), in[k] = cell(at[k]);
                if (in[k] < cells && dabs.reach(at[k])) at[k] = through(all.who[k]), in[k] = cell(at[k]);
            }
        }, 1 << 11);
        const glm::vec3 eyeTo = glm::vec3(s.back_[3]);
        std::vector<size_t> wants;
        std::vector<float> apartPx, needs;
        for (const SparsePoints::Kind& kind : kinds) {
            size_t here = 0;
            double deep = 0.0;
            for (uint32_t k = kind.from; k < kind.to; ++k)
                if (in[k] < cells) ++here, deep += double(glm::distance(at[k], eyeTo));
            const float px = here ? 1.5f * std::exp2(float(kind.wide)) / pixelAt(float(deep / double(here))) : 0.0f;
            const float share = std::min(1.0f, px * px / (kFine * kFine)), held = float(kind.to - kind.from) / float(std::max<size_t>(kind.found, 1));
            wants.push_back(size_t(std::ceil(float(here) * std::min(1.0f, share / held)))), apartPx.push_back(px), needs.push_back(here ? share / held : 0.0f);
        }
        const std::vector<size_t> gets = SparsePoints::shared(wants, SparsePoints::kEach);
        std::vector<uint32_t> took;
        s.edgeCells_.shortOf = 0.0f;
        for (size_t c = 0; c < gets.size(); ++c) {
            size_t left = gets[c];
            for (uint32_t k = kinds[c].from; k < kinds[c].to && left; ++k)
                if (in[k] < cells) took.push_back(k), --left;
            if (needs[c] > 1.001f || gets[c] < wants[c]) s.edgeCells_.shortOf = std::max(s.edgeCells_.shortOf, apartPx[c]);
        }
        by.sparseFrom.assign(cells + 1, 0);
        for (const uint32_t k : took) ++by.sparseFrom[in[k] + 1];
        for (size_t c = 1; c <= cells; ++c) by.sparseFrom[c] += by.sparseFrom[c - 1];
        by.sparse.resize(took.size()), by.sparseAt.resize(took.size());
        std::vector<uint32_t> next(by.sparseFrom.begin(), by.sparseFrom.end() - 1);
        for (const uint32_t k : took) {
            const uint32_t to = next[in[k]]++;
            by.sparse[to] = all.who[k], by.sparseAt[to] = at[k];
        }
    }
    // Is there an edge beside the line: a surface that faces the eye before `at` by more than a step, or one behind it where `at`'s own doesn't lie all round the line?
    // (Beside: a few times as far as the points here lie apart.)
    bool edge(float x, float y, const glm::vec3& at, float radiusPx, const std::vector<Seen>& seen) const {
        const Line l = line(x, y);
        const float there = glm::dot(at - l.from, l.way), step = kStep * radiusPx * pixelAt(there);
        float with[4], other[2] = {kMost * kMost, kMost * kMost}, round[4]; // the nearest ones, squared: of its own surface, of one before and one behind it, of its own on each side
        std::fill_n(with, 4, kMost * kMost), std::fill_n(round, 4, kMost * kMost);
        for (const Seen& p : seen) {
            if (!p.facing) continue;
            const float dx = p.x - x, dy = p.y - y, off = dx * dx + dy * dy;
            if (std::abs(p.along - there) > step) {
                float& o = other[p.along > there];
                o = std::min(o, off);
                continue;
            }
            float& side = round[(dx < 0.0f ? 1 : 0) + (dy < 0.0f ? 2 : 0)];
            side = std::min(side, off);
            if (off < with[3]) with[3] = off, std::sort(with, with + 4);
        }
        const float beside = std::clamp(kApart * std::sqrt(with[3]), kBeside, kMost), all = beside * beside;
        return other[0] < all || (other[1] < all && *std::max_element(round, round + 4) >= all);
    }
    glm::vec3 place(uint32_t v, bool gone) {
        const auto [it, anew] = corners.of.try_emplace(v);
        Ground::Corners::Corner& c = it->second;
        Point& p = c.p;
        if (anew) p.x = look.place(v), p.index = v, p.weight = gone ? -1.0f : now_.weight(v), c.done = from;
        bring(v, c);
        return p.x;
    }
    // SparsePoints::apart() where the dabs so far leave the point and its neighbour: the mesh itself may be half way through a stroke, and has those that wait only later.
    int wideAt(uint32_t i) {
        const uint32_t v = whoIs(i);
        const auto at = [&](uint32_t u) {
            const auto [it, anew] = corners.beside.try_emplace(u);
            Ground::Corners::Corner& c = it->second;
            if (anew) c.p.x = look.place(u), c.p.index = u, c.p.weight = g.asked && g.asked->by && g.asked->by[u] == 2 ? -1.0f : now_.weight(u), c.done = from;
            bring(u, c);
            return c.p.x;
        };
        const int wide = SparsePoints::apart(mesh, v, at);
        s.edgeCells_.wides += wide;
        return wide;
    }
    glm::vec3 through(uint32_t v) const { // (the same with nothing kept: for many at once, on all threads)
        Ground::Corners::Corner c;
        c.p.x = look.place(v), c.p.index = v, c.p.weight = g.asked && g.asked->by && g.asked->by[v] == 2 ? -1.0f : now_.weight(v), c.done = from;
        bring(v, c);
        return c.p.x;
    }
    void bring(uint32_t v, Ground::Corners::Corner& c) const { // through the dabs it hasn't been through
        Point& p = c.p;
        if (p.weight < 0.0f || c.done == g.past.size()) return;
        size_t next = size_t(std::lower_bound(g.strokes.begin(), g.strokes.end(), c.done) - g.strokes.begin());
        for (size_t i = c.done; i < g.past.size(); ++i) {
            while (next < g.strokes.size() && g.strokes[next] <= i) p.from = Point{}.from, p.note = 0.0f, ++next;
            const OnMesh& d = g.past[i];
            if (!balls[i - from].holds(p.x)) { // (it writes nothing there, but for where a brush with a rule found the point: OnMesh::remember())
                if (d.rule && std::isnan(p.from.x)) p.from = p.x;
                continue;
            }
            const bool normals = d.rule && d.rule->normals;
            if (normals && !c.turned) p.normal = normal(v), c.turned = true; // (asked for only by a dab that reads it)
            const OnMesh::Image image{g.images[i].get(), p.weight}; // (held on this side is held for the image too)
            d.take(p, normals, glm::vec3(0.0f), image.copy ? &image : nullptr);
        }
        c.done = g.past.size();
    }
    glm::vec3 normal(uint32_t v) const {
        glm::vec3 n(0.0f);
        for (const uint32_t t : mesh.vertexTriangles(v)) {
            const glm::uvec3 c = mesh.triangles[t];
            const glm::vec3 a = look.place(c.x);
            n += glm::cross(look.place(c.y) - a, look.place(c.z) - a);
        }
        return glm::length(n) > 0.0f ? glm::normalize(n) : glm::vec3(0.0f, 0.0f, 1.0f);
    }
    // The first of the mesh on the line. (From the points beside it, the nearest to the eye first: once one of its faces is met, those well behind it needn't be asked.)
    // `shows`: where the picture has the surface there, if it has one. It is looked for there too: what the picture shows is only gone if its own faces miss the line.
    template <class Each> bool meets(float x, float y, const Each& each, glm::vec3& at, const glm::vec3* shows) {
        const Line l = line(x, y);
        struct Start {
            float along; // in steps
            uint32_t i;
            uint8_t side; // of the line: which quarter round it
            int wide;     // how far its surface's own points lie apart, doubled or halved so many times
            bool first = false;
        };
        const auto off2 = [&](const Seen& p) { return (p.x - x) * (p.x - x) + (p.y - y) * (p.y - y); };
        // (Of each depth the nearest in each quarter round the line, the first depth first: a surface the line meets lies all round it, one that ends beside it doesn't.
        // How near is near, each depth says for itself, by its fourth nearest point, and at one depth the fine surface and the coarse one each: the fine one's points
        // are always nearer, and say nothing of the other's. Fewer than four, and it is as far as they are looked for: too far takes a walk for nothing, too near misses
        // the surface.)
        const float step = std::max(kBeside, kApart * kStep * brush) * pixelAt(nearest);
        std::vector<std::pair<float, Start>> all;
        each([&](const Seen& p) {
            if (const float d = off2(p); d < kMost * kMost) all.push_back({d, {std::floor(p.along / step), p.i, uint8_t((p.x < x ? 1 : 0) + (p.y < y ? 2 : 0)), wideAt(p.i)}});
        });
        std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) {
            return a.second.along != b.second.along ? a.second.along < b.second.along : a.second.wide != b.second.wide ? a.second.wide < b.second.wide : a.first != b.first ? a.first < b.first : a.second.i < b.second.i;
        });
        float beside = 0.0f;
        for (size_t i = 0, had = 0; i < all.size(); ++i) {
            Start& start = all[i].second;
            const auto same = [&](size_t o) { return all[o].second.along == start.along && all[o].second.wide == start.wide; };
            if (i == 0 || !same(i - 1)) {
                had = 0;
                const bool four = i + 3 < all.size() && same(i + 3);
                beside = four ? std::clamp(kApart * std::sqrt(all[i + 3].first), kBeside, kMost) : kMost;
            }
            if (all[i].first >= beside * beside) continue;
            start.first = !(had >> start.side & 1), had |= size_t(1) << start.side;
        }
        float best = std::numeric_limits<float>::max();
        std::unordered_set<uint32_t> tried, stood;
        const auto off = [&](const glm::vec3& p) {
            const glm::vec3 o = p - l.from;
            const float along = glm::dot(o, l.way);
            return (glm::dot(o, o) - along * along) / (s.ortho_ ? 1.0f : std::max(along * along, 1e-20f));
        };
        struct End {
            uint32_t v;
            bool gone;
        };
        std::vector<End> ends;
        const auto round = [&](uint32_t u, bool gone) {
            for (const uint32_t t : mesh.vertexTriangles(u)) {
                if (!tried.insert(t).second || mesh.triangleHidden(t)) continue;
                const glm::uvec3 c = mesh.triangles[t];
                const glm::vec3 a = place(c.x, gone), b = place(c.y, gone), e = place(c.z, gone);
                RayTriangleHit hit;
                if (!rayTriangle(l.from, l.way, a, b, e, hit) || !(hit.t > 0.0f && hit.t < best)) continue;
                if (!s.now_->frontOnly() || !looksAway(a, b, e, l.way)) best = hit.t;
            }
        };
        const auto walk = [&](const Start& start) {
            const bool gone = goneAt(start.i);
            uint32_t v = whoIs(start.i);
            float far = off(place(v, gone)), wide = 0.0f;
            for (int k = 0; k < kWalk && !stood.contains(v); ++k) {
                stood.insert(v);
                uint32_t to = v;
                wide = 0.0f;
                for (const uint32_t u : mesh.neighbors(v)) {
                    const float d = off(place(u, gone));
                    wide = std::max(wide, d);
                    if (d < far) far = d, to = u;
                }
                if (to == v) break;
                v = to;
            }
            const float had = best;
            round(v, gone);
            if (best == had && far > wide) return; // (its faces don't come near the line)
            for (const uint32_t u : mesh.neighbors(v)) round(u, gone);
            ends.push_back({v, gone});
        };
        const auto behind = [&](const Start& start) { return start.along * step > best + 2.0f * kBeside * pixelAt(best) + step; };
        for (const auto& [d, start] : all) {
            if (behind(start)) break;
            if (start.first) walk(start);
        }
        // At a narrow rim no point beside the line may lead to its faces, but one near that place in space does: by the mesh's points to the nearest one.
        if (shows && best > glm::dot(*shows - l.from, l.way) + kSame * brush * pixelAt(nearest)) {
            std::array<std::pair<float, uint32_t>, kToShown> close;
            close.fill({std::numeric_limits<float>::max(), 0});
            each([&](const Seen& p) {
                const glm::vec3 o = (p.i < g.pos.size() ? g.pos[p.i] : place(whoIs(p.i), goneAt(p.i))) - *shows;
                if (const float d = glm::dot(o, o); d < close.back().first) close.back() = {d, p.i}, std::sort(close.begin(), close.end());
            });
            for (const auto& [d, i] : close) {
                if (d == std::numeric_limits<float>::max()) break;
                const bool gone = goneAt(i);
                const auto from = [&](uint32_t u) {
                    const glm::vec3 o = place(u, gone) - *shows;
                    return glm::dot(o, o);
                };
                uint32_t v = whoIs(i);
                float far = from(v);
                for (int k = 0; k < kWalk; ++k) {
                    uint32_t to = v;
                    for (const uint32_t u : mesh.neighbors(v))
                        if (const float o = from(u); o < far) far = o, to = u;
                    if (to == v) break;
                    v = to;
                }
                round(v, gone);
                for (const uint32_t u : mesh.neighbors(v)) round(u, gone);
                ends.push_back({v, gone});
            }
        }
        // At an outline the front and the back of one surface lie on the line within a pixel of each other, and a walk ends at either: from there the surface is followed
        // along the line, the points nearest to it first and only those before the face met.
        std::unordered_set<uint32_t> been;
        struct Next {
            float off; // from the line, in the width of the faces it was reached over
            uint32_t v;
            bool gone;
            bool operator<(const Next& o) const { return off != o.off ? off > o.off : v > o.v; }
        };
        std::vector<Next> next; // (a heap: the nearest to the line first)
        for (const End& end : ends) next.push_back({0.0f, end.v, end.gone});
        std::make_heap(next.begin(), next.end());
        while (!next.empty() && been.size() < kAlong) {
            std::pop_heap(next.begin(), next.end());
            const Next at = next.back();
            next.pop_back();
            if (!been.insert(at.v).second) continue;
            round(at.v, at.gone);
            const glm::vec3 here = place(at.v, at.gone);
            const float along = glm::dot(here - l.from, l.way), scale = s.ortho_ ? 1.0f : 1.0f / std::max(along * along, 1e-20f);
            float wide = 1e-30f; // this point's own faces, across the line
            for (const uint32_t u : mesh.neighbors(at.v)) {
                const glm::vec3 o = place(u, at.gone) - here;
                const float deep = glm::dot(o, l.way);
                wide = std::max(wide, (glm::dot(o, o) - deep * deep) * scale);
            }
            for (const uint32_t u : mesh.neighbors(at.v)) {
                if (been.contains(u)) continue;
                const glm::vec3 p = place(u, at.gone);
                if (const float d = off(p) / wide; d < kNear && glm::dot(p - l.from, l.way) < best + glm::distance(p, here)) next.push_back({d, u, at.gone}), std::push_heap(next.begin(), next.end());
            }
        }
        if (best == std::numeric_limits<float>::max()) return false;
        at = l.from + l.way * best;
        return true;
    }
    const ScreenSculpt& s;
    Ground& g;
    MeshNow::Look look;
    const MeshNow& now_;
    const Mesh& mesh;
    glm::vec3 eye, axis;
    float brush = 0.0f;                    // its radius, px
    float nearest = 0.0f; // reached(): where the dabs' reach begins on the line
    size_t from = 0; // the first dab in g.past that isn't on the mesh
    std::vector<Ball> balls; // of those from there on
    Ground::Corners& corners; // kept from dab to dab
};

ScreenSculpt::Edge ScreenSculpt::atEdge(float& x, float& y, float r, glm::vec3& at, const glm::vec3* found) const {
    const Ground& g = *ground_;
    if (!now_ || g.pos.empty() || g.images.size() != g.past.size() || now_->mesh().micro) return Edge::No;
    AtEdge e(*this);
    e.brush = r;
    if (!e.look || !e.reached(x, y, found ? kMost : r)) return Edge::No;
    const std::vector<AtEdge::Seen> here = e.gather(x, y, kMost, true);
    if (found && !e.edge(x, y, *found, r, here)) return Edge::No;
    ++atEdges_;
    // (Where the points don't say it, the picture as it is now: near enough to begin at.)
    const auto shows = [&](float px, float py, glm::vec3& there) {
        const float z = depthNow(px, py);
        if (z > kBackground) there = inMesh(px, py, z);
        return z > kBackground ? &there : nullptr;
    };
    glm::vec3 there;
    if (e.meets(x, y, [&](const auto& take) { for (const auto& p : here) take(p); }, at, found ? found : shows(x, y, there))) {
        if (!found) return Edge::Met;
        const float px = e.pixelAt(glm::distance(*found, glm::vec3(back_[3])));
        return glm::distance(at, *found) > kSame * r * px ? Edge::Met : Edge::No; // (the same surface: its place stays as it was)
    }
    // As place() looks round, and the brush on the mesh: the same faces, found from the points in cells of kMost pixels.
    if (found) e.reached(x, y, r);
    const float x0 = x - r - 2.0f * kMost, y0 = y - r - 2.0f * kMost;
    const int side = int((2.0f * r + 4.0f * kMost) / kMost) + 1;
    std::vector<std::vector<AtEdge::Seen>> cells(size_t(side) * size_t(side));
    const auto cell = [&](float v, float v0) { return std::clamp(int((v - v0) / kMost), 0, side - 1); };
    for (const AtEdge::Seen& p : e.gather(x, y, r + kMost, false)) cells[size_t(cell(p.y, y0)) * size_t(side) + size_t(cell(p.x, x0))].push_back(p);
    struct Found {
        float x = 0.0f, y = 0.0f;
        glm::vec3 at{0.0f};
    } first;
    const bool any = pickNearCursor(x, -y, r, [&](float px, float down, Found& f) {
        f.x = px, f.y = -down;
        const int cx = cell(f.x, x0), cy = cell(f.y, y0);
        return e.meets(f.x, f.y, [&](const auto& take) {
            for (int j = std::max(cy - 1, 0); j <= std::min(cy + 1, side - 1); ++j)
                for (int i = std::max(cx - 1, 0); i <= std::min(cx + 1, side - 1); ++i)
                    for (const auto& p : cells[size_t(j) * size_t(side) + size_t(i)]) take(p);
        }, f.at, shows(f.x, f.y, there));
    }, first);
    if (!any) return Edge::Nothing;
    x = first.x, y = first.y, at = first.at;
    return Edge::Met;
}

} // namespace sf
