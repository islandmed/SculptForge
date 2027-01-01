// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A stroke's dabs laid beside the mesh while the pen draws (ScreenSculptAhead): wherever the stroke is cut, the same points and the same moves as laid at once, to the bit.
#include "TestHarness.h"

#include "app/PicturePick.h"
#include "core/BVH.h"
#include "core/PictureMemory.h"
#include "core/Primitives.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptAhead.h"
#include "core/ScreenSculptAheadWorker.h"
#include "core/ScreenSculptMet.h"
#include "core/ScreenSculptRayBoxes.h"
#include "core/ScreenSculptWeights.h"
#include "core/Sculpt.h"
#include "core/ThreadPool.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <new>
#include <string>
#include <thread>
#include <vector>

using namespace sf;

namespace {

constexpr int kSize = 512;

// All a rule can ask for: the normal gone along, the stroke's start, a note.
struct Asks final : ScreenSculpt::Rule {
    Asks() { normals = true, remembers = true; }
    glm::vec3 offset(const ScreenSculpt::OnMesh& d, const ScreenSculpt::Point& p) const override {
        const float f = brushFalloff(glm::distance(p.x, d.kernel.center), d.kernel.r, d.kernel.focal);
        p.note += f;
        return (p.normal * (0.02f * d.kernel.r * f) + (p.x - p.from) * (0.01f * f)) / (1.0f + 0.1f * p.note);
    }
};

struct Ball {
    Mesh mesh = makeQuadSphere(160, 2.0f);
    ScreenSculpt::View v;
    std::vector<float> depth = std::vector<float>(size_t(kSize) * kSize, 1.0f);
    Ball() {
        mesh.clearDirty();
        v.view = glm::lookAt(glm::vec3(0.4f, 0.3f, 4.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        v.proj = glm::perspective(2.0f * std::atan(1.3f / 4.0f), 1.0f, 0.1f, 10.0f), v.width = v.height = kSize;
        const glm::mat4 back = glm::inverse(v.proj * v.view);
        for (int y = 0; y < kSize; ++y)
            for (int x = 0; x < kSize; ++x) {
                const glm::vec2 ndc((float(x) + 0.5f) / kSize * 2.0f - 1.0f, (float(y) + 0.5f) / kSize * 2.0f - 1.0f);
                const glm::vec4 a = back * glm::vec4(ndc, -1.0f, 1.0f), b = back * glm::vec4(ndc, 1.0f, 1.0f);
                const glm::vec3 o = glm::vec3(a) / a.w, d = glm::normalize(glm::vec3(b) / b.w - o);
                const float od = glm::dot(o, d), q = od * od - glm::dot(o, o) + 1.0f;
                if (q < 0.0f) continue;
                const glm::vec4 c = v.proj * v.view * glm::vec4(o + d * (-od - std::sqrt(q)), 1.0f);
                depth[size_t(y) * kSize + size_t(x)] = c.z / c.w * 0.5f + 0.5f;
            }
    }
};

struct Way {
    const char* name;
    BrushType brush = BrushType::Standard;
    bool invert = false, asks = false, held = false, mirrored = false;
};

// 120 dabs to and fro in one place, so points are carried from dab to dab, and slowly on; and what lay() makes of them at once.
struct Stroke {
    const Mesh& mesh;
    const SymCopy copy = symmetryCopies(Symmetry{true, false, false}).at(1);
    const SymCopy* image;
    std::vector<float> weights;
    ScreenSculpt pic;
    std::shared_ptr<const ScreenSculpt::Twins> twins;
    ScreenSculpt::Scratch scratch;
    std::vector<ScreenSculpt::OnMesh> all;
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves;
    Stroke(const Stroke&) = delete;
    Stroke(const Ball& ball, const Way& way) : mesh(ball.mesh), image(way.mirrored ? &copy : nullptr) {
        if (way.held) // a mask's slope, a hidden stripe, a covered one
            for (const glm::vec3& p : mesh.positions) weights.push_back(std::abs(p.y - 0.12f) < 0.02f ? PictureWeights::kNotThere : std::abs(p.y + 0.1f) < 0.02f ? PictureWeights::kCovered : glm::clamp(0.5f + 2.0f * p.y, 0.0f, 1.0f));
        CHECK(pic.begin(ball.v, ball.depth));
        if (image) {
            CHECK(pic.mirror(copy));
            twins = ScreenSculpt::twins(mesh, copy);
        }
        pic.ground(mesh, 1, nullptr, way.held ? ScreenSculpt::Weight([&](uint32_t v) { return weights[v]; }) : ScreenSculpt::Weight(), false, {}, nullptr, twins.get());
        ScreenSculpt::Dab d;
        d.radius = 70.0f, d.strength = 0.5f, d.brush = way.brush, d.invert = way.invert;
        if (way.asks) d.rule = std::make_shared<Asks>();
        for (int i = 0; i < 120; ++i) {
            const float t = float(i) / 119.0f;
            d.x = kSize * (0.5f + 0.17f * std::sin(9.0f * t)), d.y = kSize * (0.4f + 0.2f * t);
            CHECK(pic.dab(d));
        }
        CHECK(pic.stand());
        scratch.weights = weights, scratch.twins = twins.get();
        pic.lay(mesh, scratch, points, moves);
        CHECK(points.size() > 1000);
        all = pic.onMesh(nullptr, nullptr);
    }
};

void cuts(const Ball& ball, const Way& way) {
    Stroke s(ball, way);
    const Mesh& mesh = s.mesh;
    const std::vector<ScreenSculpt::OnMesh>& all = s.all;
    const size_t deep = s.pic.keptDeep();
    float most = 0.0f;
    for (const glm::vec3& m : s.moves) most = std::max(most, glm::length(m));
    const auto same = [&](const std::vector<uint32_t>& p, const std::vector<glm::vec3>& m) { return p == s.points && m == s.moves; };
    size_t unlike = 0, kept = 0;
    for (const size_t cut : {size_t(1), size_t(7), size_t(64), all.size()}) // so many dabs at a time
        for (const bool rest : {false, true}) { // the last third by lay()
            LayAhead ahead;
            ahead.begin(mesh, s.scratch, s.image);
            const size_t until = rest ? all.size() * 2 / 3 : all.size();
            for (size_t k = 0; k < until;) {
                k = std::min(k + cut, until);
                ahead.add({all.begin(), all.begin() + std::ptrdiff_t(k)});
            }
            CHECK(ahead.dabs() == until);
            std::vector<uint32_t> p;
            std::vector<glm::vec3> m;
            if (rest) {
                s.pic.lay(mesh, s.scratch, p, m, &ahead);
                CHECK(s.pic.keptDeep() == deep);
            } else CHECK(ahead.hand(p, m) == 0);
            unlike += !same(p, m), kept = std::max(kept, ahead.bytes());
        }
    std::printf("  %s: %zu points, up to %.3f of the radius; %zu ways of cutting unlike; %.1f MB kept\n", way.name, s.points.size(), double(most / all[0].kernel.r), unlike, double(kept) * 1e-6);
    CHECK(unlike == 0);
    // (it would show: without the stroke's first dab)
    LayAhead less;
    less.begin(mesh, s.scratch, s.image);
    less.add({all.begin() + 1, all.end()});
    std::vector<uint32_t> p;
    std::vector<glm::vec3> m;
    less.hand(p, m);
    CHECK(!same(p, m));
}

// What add() hands over is the points after so many dabs, to the bit, however the dabs came; it stays so while the next ones are laid, and a page is never half new.
void views(const Ball& ball, const Way& way) {
    const Stroke s(ball, way);
    const Mesh& mesh = s.mesh;
    const std::vector<ScreenSculpt::OnMesh>& all = s.all;
    // By the plain way, every dab for every point.
    const LayWay plain(mesh, s.scratch, s.image);
    const auto after = [&](size_t n) {
        std::vector<ScreenSculpt::Point> out(mesh.positions.size());
        LayWay w = plain;
        w.reads(all);
        const std::vector<ScreenSculpt::OnMesh> dabs(all.begin(), all.begin() + std::ptrdiff_t(n));
        const DabCells cells(dabs, w.wider());
        for (uint32_t v = 0; v < out.size(); ++v) {
            out[v] = w.point(v);
            if (w.near(cells, mesh.positions[v], v)) w.go(cells, dabs, out[v]);
        }
        return out;
    };
    const auto bits = [](const auto& a, const auto& b) { return std::memcmp(&a, &b, sizeof a) == 0; };
    size_t unnoted = 0, starts = 0;
    const auto unlike = [&](const LayAhead::Seen& seen, const std::vector<ScreenSculpt::Point>& want) {
        size_t n = 0;
        const bool rest = std::any_of(all.begin(), all.end(), [](const ScreenSculpt::OnMesh& d) { return d.rule && (d.rule->normals || d.rule->remembers); });
        for (uint32_t v = 0; v < want.size(); ++v) {
            ScreenSculpt::Point p = plain.point(v);
            const bool reached = seen.at(v, p);
            // A rule's start is noted when a dab first asks, reached or not, so by how the dabs came. One not noted says the same as the place the point still
            // stands at (OnMesh::offset), and no more than that is let through: Clay's says something else, and is the same to the bit.
            const auto start = [&](const ScreenSculpt::Point& q) { return way.asks && std::isnan(q.from.x) ? q.x : q.from; };
            const glm::vec3 a = start(p), b = start(want[v]);
            const bool from = std::isnan(a.x) ? std::isnan(b.x) : bits(a, b);
            unnoted += from && std::isnan(p.from.x) != std::isnan(want[v].from.x);
            starts += !from;
            n += !bits(p.x, want[v].x) || !from || (rest && (!bits(p.normal, want[v].normal) || p.note != want[v].note));
            if (!reached) continue;
            const LayAhead::Page& page = *seen.pages[v / LayAhead::kPage];
            n += glm::any(glm::lessThan(p.x, page.lo)) || glm::any(glm::greaterThan(p.x, page.hi)) || page.at > seen.dabs;
        }
        return n;
    };
    const std::vector<ScreenSculpt::Point> third = after(40), end = after(all.size());
    for (const size_t cut : {size_t(1), size_t(7), size_t(16), size_t(40)}) {
        LayAhead ahead;
        size_t made = 0, unordered = 0, unmarked = 0;
        ahead.begin(mesh, s.scratch, s.image, true, [&](const LayAhead::Seen* before, const LayAhead::Seen& now, const std::function<bool()>&) {
            unordered += (before ? before->dabs : 0) >= now.dabs || (before != nullptr) != (made > 0), ++made;
            for (size_t i = 0; before && i < now.pages.size(); ++i) // (another page than before: marked as new, and the other way round)
                unmarked += (now.pages[i] != before->pages[i]) != (now.pages[i] && now.pages[i]->at > before->dabs);
            return std::make_shared<const size_t>(now.dabs);
        });
        CHECK(ahead.seen() == nullptr);
        std::atomic<bool> over{false};
        std::atomic<size_t> torn{0}, astray{0}, looks{0};
        std::thread reader([&] { // a page keeps its bits as long as somebody holds it
            while (!over) {
                const auto seen = ahead.seen();
                if (!seen) continue;
                const auto sum = [&] {
                    uint64_t h = seen->dabs;
                    for (const auto& page : seen->pages)
                        for (size_t k = 0; page && k < page->x.size(); k += 37) h = h * 1099511628211ull ^ std::bit_cast<uint32_t>(page->x[k].x) ^ page->at;
                    return h;
                };
                const uint64_t once = sum();
                std::this_thread::yield();
                torn += sum() != once;
                // (what is made beside them is not made of each batch: it says of which dab it is, and is never further behind than it may be)
                astray += *static_cast<const size_t*>(seen->beside.get()) != seen->besideDabs || seen->besideDabs > seen->dabs || seen->dabs - seen->besideDabs >= LayAhead::kBesideIdle;
                ++looks;
            }
        });
        std::shared_ptr<const LayAhead::Seen> early;
        for (size_t k = 0; k < all.size();) {
            const size_t stop = k < 40 ? 40 : all.size();
            k = std::min(k + cut, stop);
            ahead.add({all.begin(), all.begin() + std::ptrdiff_t(k)});
            CHECK(ahead.seen()->dabs == k);
            if (k == 40) early = ahead.seen();
        }
        while (looks == 0) std::this_thread::yield();
        over = true;
        reader.join();
        const size_t atThird = unlike(*early, third), atEnd = unlike(*ahead.seen(), end), sees = unlike(*early, end);
        if (starts > 0 && (atThird || atEnd)) std::printf("  %s, %zu at a time: %zu starts unlike (the end's against dab 40 too)\n", way.name, cut, starts);
        if (atThird || atEnd || torn || astray || unordered || unmarked) std::printf("  %s, %zu at a time: unlike %zu at dab 40, %zu at the end; torn %zu, made beside of another dab %zu, out of order %zu, pages marked wrong %zu\n", way.name, cut, atThird, atEnd, torn.load(), astray.load(), unordered, unmarked);
        CHECK(atThird == 0 && atEnd == 0 && torn == 0 && astray == 0 && unordered == 0 && unmarked == 0);
        CHECK(sees > 100); // (it would show: the points after 40 dabs aren't those at the end)
        CHECK(early->mesh == &mesh);
        std::vector<uint32_t> p;
        std::vector<glm::vec3> m;
        CHECK(ahead.hand(p, m) == 0 && p == s.points && m == s.moves);
        ahead.clear();
        CHECK(ahead.seen() == nullptr && unlike(*early, third) == 0); // (what somebody still holds stays)
    }
    CHECK(way.asks || unnoted == 0);
    if (unnoted) std::printf("  %s: %zu starts noted in one and not in the other, each where the point still stands\n", way.name, unnoted);
}

} // namespace

TEST(screen_sculpt_what_is_laid_ahead_can_be_read_meanwhile) {
    const Ball ball;
    for (Way way : {Way{"Standard"}, Way{"Clay", BrushType::Clay}, Way{"Crease", BrushType::Crease}, Way{"a rule that asks all", BrushType::Standard, false, true}})
        for (const bool mirrored : {false, true}) {
            way.held = mirrored, way.mirrored = mirrored;
            views(ball, way);
        }
}

TEST(screen_sculpt_a_thread_beside_the_pen_lays_ahead) {
    const Ball ball;
    LayAheadWorker worker(2);
    size_t ahead = 0;
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay})
        for (const bool slow : {false, true}) { // a hand quicker than the thread, and one it keeps up with
            const auto s = std::make_shared<Stroke>(ball, Way{"", brush});
            CHECK(s->pic.settled(0).size() == s->all.size());
            LayAheadWorker::Stroke w;
            w.held = s, w.mesh = &s->mesh, w.scratch = s->scratch, w.shows = true;
            CHECK(worker.begin(w) && !worker.begin(w));
            for (size_t k = 0; k < s->all.size(); ++k) {
                worker.feed(s.get(), {s->all[k]});
                worker.feed(&ball, {s->all[k]}); // (somebody else's: nothing)
                CHECK(worker.fed(s.get()) == k + 1);
                if (const auto seen = worker.seen(s.get())) CHECK(seen->dabs <= k + 1 && seen->mesh == &s->mesh);
                if (slow) std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
            if (slow)
                for (int i = 0; i < 5000 && !(worker.seen(s.get()) && worker.seen(s.get())->dabs == s->all.size()); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(1));
            LayAhead* laid = worker.take(s.get());
            CHECK(!slow || (laid && laid->dabs() == s->all.size()));
            ahead += laid ? laid->dabs() : 0;
            std::vector<uint32_t> p;
            std::vector<glm::vec3> m;
            s->pic.lay(s->mesh, s->scratch, p, m, laid);
            CHECK(p == s->points && m == s->moves);
            worker.rest(s.get());
            CHECK(worker.take(s.get()) == nullptr && worker.seen(s.get()) == nullptr && worker.fed(s.get()) == 0);
        }
    CHECK(ahead >= 240);
    // A mirrored stroke: both halves from what is laid beside the pen. And a store that was never told of the image, or has one the stroke hasn't, is not taken.
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) {
        Way both{"", brush};
        both.mirrored = true;
        const auto twin = std::make_shared<Stroke>(ball, both), single = std::make_shared<Stroke>(ball, Way{"", brush});
        CHECK(twin->pic.image() && !single->pic.image() && twin->points.size() > single->points.size());
        for (const auto& stroke : {twin, single})
            for (const bool told : {true, false}) {
                LayAheadWorker::Stroke b;
                b.held = stroke, b.mesh = &stroke->mesh, b.scratch = stroke->scratch, b.shows = true;
                b.image = told ? stroke->pic.image() : stroke == twin ? nullptr : twin->pic.image();
                CHECK(worker.begin(b));
                worker.feed(stroke.get(), stroke->all);
                for (int i = 0; i < 5000 && !worker.seen(stroke.get()); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(1));
                LayAhead* const has = worker.take(stroke.get());
                CHECK(has && has->dabs() > 0 && has->images(stroke->pic.image()) == told);
                std::vector<uint32_t> p;
                std::vector<glm::vec3> m;
                stroke->pic.lay(stroke->mesh, stroke->scratch, p, m, has);
                CHECK(p == stroke->points && m == stroke->moves);
                worker.rest(stroke.get());
            }
    }
    // Dropped in the middle of it: the mesh is free again at once, and the next stroke may begin.
    const auto s = std::make_shared<Stroke>(ball, Way{"", BrushType::Clay});
    LayAheadWorker::Stroke w;
    w.held = s, w.mesh = &s->mesh, w.scratch = s->scratch;
    double longest = 0.0;
    for (int i = 0; i < 20; ++i) {
        CHECK(worker.begin(w));
        worker.feed(s.get(), s->all);
        std::this_thread::sleep_for(std::chrono::milliseconds(i));
        const auto t0 = std::chrono::steady_clock::now();
        worker.drop(s.get());
        longest = std::max(longest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    }
    std::printf("  %zu dabs of 480 ahead; dropped: back in at most %.2f ms\n", ahead, longest);
    // Too much of it: laid without.
    w.limit = 1000;
    CHECK(worker.begin(w));
    worker.feed(s.get(), s->all);
    for (int i = 0; i < 5000 && !worker.figures().over; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    CHECK(worker.figures().over && worker.take(s.get()) == nullptr);
}

// What a mask and hidden faces hold, listed by the thread itself: once a stroke, before its first points, and not at all for one taken too early.
TEST(screen_sculpt_the_thread_lists_what_is_held_itself) {
    const Ball ball;
    LayAheadWorker worker(2);
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) {
        const auto s = std::make_shared<Stroke>(ball, Way{.name = "", .brush = brush, .held = true});
        std::vector<float> list; // (the thread's until take() is back)
        int made = 0;
        std::thread::id by;
        LayAheadWorker::Stroke w;
        w.held = s, w.mesh = &s->mesh, w.scratch = s->scratch, w.scratch.weights = {}, w.shows = true;
        w.weigh = [&] { return ++made, by = std::this_thread::get_id(), list = s->weights, std::span<const float>(list); };
        CHECK(worker.begin(w));
        worker.feed(s.get(), s->all);
        for (int i = 0; i < 5000 && !(worker.seen(s.get()) && worker.seen(s.get())->dabs == s->all.size()); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        LayAhead* laid = worker.take(s.get());
        CHECK(laid && laid->dabs() == s->all.size());
        CHECK(made == 1 && by != std::this_thread::get_id());
        std::vector<uint32_t> p;
        std::vector<glm::vec3> m;
        s->pic.lay(s->mesh, s->scratch, p, m, laid);
        CHECK(p == s->points && m == s->moves);
        worker.rest(s.get());
        CHECK(worker.begin(w)); // taken or dropped at any moment: the list is whole or was never begun
        worker.take(s.get());
        CHECK(made == 1 || list == s->weights);
        worker.rest(s.get());
        CHECK(worker.begin(w));
        worker.drop(s.get());
        CHECK(made <= 3 && list == s->weights);
    }
}

// A pen that asks the mesh, its ray and its planes' normals starting from what the thread has laid by then: each dab as without, to the bit, whenever the thread gets there.
TEST(screen_sculpt_a_pen_reads_what_the_thread_has_laid) {
    const Ball ball;
    BVH tree;
    tree.build(ball.mesh);
    tree.addVertexOwners(ball.mesh);
    PicturePickFrom from;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize));
    const glm::mat4 back = glm::inverse(ball.v.view);
    Camera& c = from.pick.camera;
    c.setOrientation(glm::normalize(glm::quat_cast(glm::mat3(back))));
    c.distance = glm::length(glm::vec3(back[3])), c.fovY = 2.0f * std::atan(1.3f / 4.0f), c.aspect = 1.0f, c.target = glm::vec3(0.0f);
    struct Drawn {
        std::vector<ScreenSculpt::OnMesh> dabs;
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        size_t read = 0; // dabs that started from laid ones
    };
    LayAheadWorker worker(2);
    const auto draw = [&](BrushType brush, bool with, int wait) {
        Drawn out;
        const auto pick = std::make_shared<PicturePick>(from, ball.mesh, tree);
        ScreenSculpt pic;
        CHECK(pic.begin(ball.v, ball.depth));
        pic.ground(ball.mesh, 1);
        pic.pickWith(pick);
        const auto held = std::make_shared<int>(0);
        if (with) {
            LayAheadWorker::Stroke w;
            w.held = held, w.mesh = &ball.mesh, w.shows = true;
            w.beside = [maker = std::make_shared<RayBoxesMaker>(ball.mesh, tree)](const LayAhead::Seen* before, const LayAhead::Seen& now, const std::function<bool()>& unread) { return maker->make(before, now, unread); };
            CHECK(worker.begin(std::move(w)));
        }
        ScreenSculpt::Dab d;
        d.radius = 60.0f, d.strength = 0.5f, d.brush = brush, d.share = 1.0f;
        for (int i = 0; i < 150; ++i) {
            const float t = float(i) / 149.0f;
            d.x = kSize * (0.5f + 0.17f * std::sin(9.0f * t)), d.y = kSize * (0.4f + 0.2f * t);
            if (with) {
                const auto seen = worker.seen(held.get());
                out.read += seen && seen->dabs > 0;
                pick->ahead(seen);
            }
            CHECK(pic.dab(d));
            if (with) worker.feed(held.get(), pic.settled(worker.fed(held.get())));
            if (with && wait) std::this_thread::sleep_for(std::chrono::microseconds(wait));
        }
        CHECK(pic.stand());
        out.dabs = pic.onMesh(nullptr, nullptr);
        pick->ahead(nullptr), pic.pickWith(nullptr);
        ScreenSculpt::Scratch scratch;
        pic.lay(ball.mesh, scratch, out.points, out.moves, with ? worker.take(held.get()) : nullptr);
        if (with) worker.rest(held.get());
        return out;
    };
    const auto bits = [](const glm::vec3& a, const glm::vec3& b) { return std::memcmp(&a, &b, sizeof a) == 0; };
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) {
        const Drawn plain = draw(brush, false, 0);
        CHECK(plain.points.size() > 1000);
        for (const int wait : {0, 300, 4000}) {
            const Drawn read = draw(brush, true, wait);
            size_t unlike = read.dabs.size() != plain.dabs.size();
            for (size_t i = 0; i < std::min(read.dabs.size(), plain.dabs.size()); ++i) {
                const PlaneKernel &a = read.dabs[i].kernel, &b = plain.dabs[i].kernel;
                unlike += !bits(a.center, b.center) || !bits(a.areaNormal, b.areaNormal) || !bits(a.areaCenter, b.areaCenter) || a.r != b.r;
            }
            std::printf("  %s, %d us between dabs: %zu of 150 dabs read what was laid, %zu unlike\n", brush == BrushType::Clay ? "Clay" : "Standard", wait, read.read, unlike);
            CHECK(unlike == 0 && read.points == plain.points && read.moves == plain.moves);
            CHECK(wait < 4000 || read.read > 75);
        }
    }
}

// A stroke begun on others' picture is done again once they are on the mesh. The thread does that while the pen still draws, from whenever they are there:
// the same places, planes and moves as again() at the lift, to the bit.
TEST(screen_sculpt_a_stroke_on_a_standing_picture_is_done_again_beside_the_pen) {
    const Ball ball;
    PicturePickFrom from;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize));
    const glm::mat4 back = glm::inverse(ball.v.view);
    Camera& c = from.pick.camera;
    c.setOrientation(glm::normalize(glm::quat_cast(glm::mat3(back))));
    c.distance = glm::length(glm::vec3(back[3])), c.fovY = 2.0f * std::atan(1.3f / 4.0f), c.aspect = 1.0f, c.target = glm::vec3(0.0f);
    const auto bits = [](const glm::vec3& a, const glm::vec3& b) { return std::memcmp(&a, &b, sizeof a) == 0; };
    LayAheadWorker worker(2);
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay, BrushType::Crease}) {
        ScreenSculpt::Dab d;
        d.radius = 50.0f, d.strength = 0.6f, d.brush = brush, d.share = 1.0f;
        constexpr int kDabs = 120;
        const auto at = [&](int stroke, int i) {
            const float t = float(i) / float(kDabs - 1);
            d.x = kSize * (stroke ? 0.36f + 0.28f * t : 0.5f + 0.05f * std::sin(9.0f * t)), d.y = kSize * (stroke ? 0.52f + 0.06f * std::sin(7.0f * t) : 0.35f + 0.3f * t);
        };
        // The one before, on the mesh now; its picture still stands.
        ScreenSculpt first;
        CHECK(first.begin(ball.v, ball.depth));
        first.ground(ball.mesh, 1);
        for (int i = 0; i < kDabs; ++i) at(0, i), first.pen(d);
        first.lift();
        Mesh mesh = ball.mesh;
        ScreenSculpt::Scratch scratch;
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        first.lay(mesh, scratch, points, moves);
        for (size_t i = 0; i < points.size(); ++i) mesh.positions[points[i]] += moves[i];
        mesh.recomputeAllNormals();
        BVH tree;
        tree.build(mesh);
        tree.addVertexOwners(mesh);
        const ScreenSculpt::Cast cast = [&](const glm::vec3& o, const glm::vec3& way, glm::vec3& hitAt) {
            RayHit hit;
            if (!tree.raycast(mesh, o, way, hit)) return false;
            hitAt = hit.position;
            return true;
        };
        at(1, 0);
        const ScreenSculpt::Press press{1, d, {}, false, {}, {}, {}};
        ScreenSculpt plain;
        std::vector<uint32_t> wants;
        std::vector<glm::vec3> wantMoves;
        for (const int there : {-1, 0, 70}) // -1: at the lift; else they are on the mesh by that dab
            for (const int wait : {0, 3000}) {
                if (there < 0 && wait) continue;
                ScreenSculpt pic;
                pic.beginOn(first);
                const auto held = std::make_shared<int>(0);
                const auto pick = std::make_shared<PicturePick>(from, mesh, tree);
                for (int i = 0; i < kDabs; ++i) {
                    at(1, i);
                    pic.pen(d);
                    if (i == there) {
                        LayAheadWorker::Stroke w;
                        w.held = held, w.mesh = &mesh, w.shows = true;
                        w.beside = [maker = std::make_shared<RayBoxesMaker>(mesh, tree)](const LayAhead::Seen* before, const LayAhead::Seen& now, const std::function<bool()>& unread) { return maker->make(before, now, unread); };
                        w.anew = [&, how = pic.anew()](ScreenSculpt& to, const std::vector<ScreenSculpt::Dab>& some) { return how.begin(to, some, mesh, press, cast, pick) == ScreenSculpt::Again::Done; };
                        w.tell = [pick](std::shared_ptr<const LayAhead::Seen> seen) { pick->ahead(std::move(seen)); };
                        CHECK(worker.begin(std::move(w)));
                    }
                    if (there >= 0 && i >= there) worker.ask(held.get(), pic.askedFrom(worker.asked(held.get())));
                    if (wait) std::this_thread::sleep_for(std::chrono::microseconds(wait));
                }
                pic.lift();
                CHECK(pic.crosses());
                if (there < 0) {
                    CHECK(pic.again(plain, mesh, press, cast, std::make_shared<PicturePick>(from, mesh, tree)) == ScreenSculpt::Again::Done);
                    CHECK(plain.stand());
                    ScreenSculpt::Scratch s;
                    plain.lay(mesh, s, wants, wantMoves);
                    CHECK(wants.size() > 1000);
                    continue;
                }
                LayAhead* const laid = worker.take(held.get());
                size_t done = 0;
                ScreenSculpt* const anew = worker.again(held.get(), done);
                if (wait) CHECK(anew && laid && done > size_t(kDabs) / 4);
                if (anew) {
                    for (const ScreenSculpt::Dab& rest : pic.askedFrom(done)) anew->dab(rest);
                    CHECK(anew->stand());
                    const std::vector<ScreenSculpt::OnMesh> a = plain.onMesh(nullptr, nullptr), b = anew->onMesh(nullptr, nullptr);
                    size_t unlike = a.size() != b.size();
                    for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) {
                        const PlaneKernel &x = a[i].kernel, &y = b[i].kernel;
                        unlike += !bits(x.center, y.center) || !bits(x.areaNormal, y.areaNormal) || !bits(x.areaCenter, y.areaCenter) || x.r != y.r;
                    }
                    std::vector<uint32_t> which;
                    std::vector<glm::vec3> how;
                    ScreenSculpt::Scratch s;
                    const size_t ahead = laid ? laid->dabs() : 0;
                    anew->lay(mesh, s, which, how, laid);
                    std::printf("  %s, on the mesh by dab %d, %d us between dabs: %zu of %d done again beside the pen, %zu laid, %zu unlike\n", brushName(brush), there, wait, done, kDabs, ahead, unlike);
                    CHECK(unlike == 0 && which == wants && how == wantMoves);
                }
                pick->ahead(nullptr);
                worker.rest(held.get());
            }
    }
}

// Memory runs out in the middle of a dab that is done again beside the pen: nothing of it is handed on, and the lay does all of it again.
TEST(screen_sculpt_a_stroke_done_again_that_ran_out_of_memory_is_not_handed_on) {
    const Ball ball;
    PicturePickFrom from;
    from.pick.canvas = glm::vec4(0.0f, 0.0f, float(kSize), float(kSize));
    const glm::mat4 back = glm::inverse(ball.v.view);
    Camera& c = from.pick.camera;
    c.setOrientation(glm::normalize(glm::quat_cast(glm::mat3(back))));
    c.distance = glm::length(glm::vec3(back[3])), c.fovY = 2.0f * std::atan(1.3f / 4.0f), c.aspect = 1.0f, c.target = glm::vec3(0.0f);
    struct RunsOut final : PicturePick {
        using PicturePick::PicturePick;
        int dabs = 0, at = 0;
        void laid(const ScreenSculpt::OnMesh& dab) override { // (the place is found and told; the points are not moved yet)
            PicturePick::laid(dab);
            if (++dabs == at) throw std::bad_alloc();
        }
    };
    BVH tree;
    tree.build(ball.mesh);
    const ScreenSculpt::Cast cast = [&](const glm::vec3& o, const glm::vec3& way, glm::vec3& hitAt) {
        RayHit hit;
        if (!tree.raycast(ball.mesh, o, way, hit)) return false;
        hitAt = hit.position;
        return true;
    };
    ScreenSculpt::Dab d;
    d.radius = 50.0f, d.strength = 0.6f, d.share = 1.0f;
    const auto at = [&](int i) { d.x = kSize * (0.4f + 0.01f * float(i)), d.y = kSize * 0.5f; };
    ScreenSculpt first;
    CHECK(first.begin(ball.v, ball.depth));
    first.ground(ball.mesh, 1);
    for (int i = 0; i < 20; ++i) at(i), first.pen(d);
    first.lift();
    at(0);
    const ScreenSculpt::Press press{1, d, {}, false, {}, {}, {}};
    LayAheadWorker worker(2);
    for (const int out : {0, 2}) { // 0: never
        ScreenSculpt pic;
        pic.beginOn(first);
        for (int i = 0; i < 20; ++i) at(i), pic.pen(d);
        const auto held = std::make_shared<int>(0);
        const auto pick = std::make_shared<RunsOut>(from, ball.mesh, tree);
        pick->at = out;
        LayAheadWorker::Stroke w;
        w.held = held, w.mesh = &ball.mesh, w.shows = true;
        w.anew = [&, how = pic.anew()](ScreenSculpt& to, const std::vector<ScreenSculpt::Dab>& some) { return how.begin(to, some, ball.mesh, press, cast, pick) == ScreenSculpt::Again::Done; };
        CHECK(worker.begin(std::move(w)));
        worker.ask(held.get(), pic.askedFrom(0));
        for (int i = 0; i < 5000 && !(out ? worker.figures().over : worker.figures().dabs > 0); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        CHECK(out == 0 || pick->dabs == out);
        CHECK(worker.figures().over == (out > 0));
        LayAhead* const laid = worker.take(held.get());
        size_t done = 0;
        CHECK((worker.again(held.get(), done) != nullptr) == (out == 0));
        CHECK((laid != nullptr) == (out == 0));
        worker.rest(held.get());
        CHECK(worker.fed(held.get()) == 0); // (free for the next stroke)
    }
}

// Undo of a stroke whose batch is in the thread's hand: told to stop, it is out long before the batch would be done.
TEST(screen_sculpt_a_batch_in_hand_ends_when_the_stroke_is_not_wanted) {
    const Ball ball;
    struct Slow final : ScreenSculpt::Rule { // (every point takes its time)
        mutable std::atomic<size_t> asked{0};
        glm::vec3 offset(const ScreenSculpt::OnMesh& d, const ScreenSculpt::Point& p) const override {
            ++asked;
            std::this_thread::sleep_for(std::chrono::microseconds(5));
            return d.kernel.areaNormal * (0.001f * brushFalloff(glm::distance(p.x, d.kernel.center), d.kernel.r, d.kernel.focal));
        }
    };
    const auto s = std::make_shared<Stroke>(ball, Way{""});
    std::vector<ScreenSculpt::OnMesh> dabs;
    const auto slow = std::make_shared<Slow>();
    for (ScreenSculpt::OnMesh d : s->all) d.rule = slow.get(), dabs.push_back(d);
    LayAheadWorker worker(2);
    LayAheadWorker::Stroke w;
    w.held = s, w.mesh = &s->mesh, w.batch = 1000;
    CHECK(worker.begin(w));
    worker.feed(s.get(), dabs);
    for (int i = 0; i < 5000 && slow->asked == 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    CHECK(slow->asked > 0);
    worker.stop(&ball); // (somebody else's: nothing)
    CHECK(worker.fed(s.get()) == dabs.size());
    worker.stop(s.get());
    CHECK(worker.fed(s.get()) == dabs.size()); // (still in hand)
    CHECK(worker.take(s.get()) == nullptr);
    size_t whole = 0;
    for (const ScreenSculpt::OnMesh& d : dabs)
        for (const glm::vec3& x : s->mesh.positions) whole += glm::distance(x, d.kernel.center) < d.reach();
    std::printf("  stopped: %zu of some %zu points asked\n", slow->asked.load(), whole);
    CHECK(slow->asked * 2 < whole);
    worker.rest(s.get());
    CHECK(worker.fed(s.get()) == 0 && worker.begin(w)); // (free for the next)
    worker.drop(s.get());
}

// The boxes for the pen's ray are being made (a big model: longer than a stroke): the lift and an undo are not kept waiting for them, and the points are there all the same.
TEST(screen_sculpt_boxes_nobody_reads_any_more_are_not_waited_for) {
    const Ball ball;
    for (const bool undone : {false, true}) {
        const auto s = std::make_shared<Stroke>(ball, Way{""});
        std::atomic<bool> making{false}, let{false};
        LayAheadWorker worker(2);
        LayAheadWorker::Stroke w;
        w.held = s, w.mesh = &s->mesh, w.shows = true, w.batch = 1000;
        w.beside = [&](const LayAhead::Seen*, const LayAhead::Seen&, const std::function<bool()>& unread) -> std::shared_ptr<const void> {
            making = true;
            for (int i = 0; i < 10000 && !unread(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(1));
            let = unread();
            return nullptr;
        };
        CHECK(worker.begin(std::move(w)));
        worker.feed(s.get(), s->all);
        for (int i = 0; i < 5000 && !making; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        CHECK(making);
        if (undone) worker.stop(s.get());
        LayAhead* const laid = worker.take(s.get());
        CHECK(let);
        CHECK((laid != nullptr) == !undone);
        if (laid) CHECK(laid->dabs() == s->all.size());
        worker.rest(s.get());
    }
}

// Given up at any point, the next making has every box the undisturbed one has.
TEST(screen_sculpt_boxes_given_up_halfway_are_made_whole_the_next_time) {
    const Ball ball;
    const Stroke s(ball, Way{""});
    BVH tree;
    tree.build(s.mesh);
    LayAhead ahead;
    const ScreenSculpt::Scratch none;
    ahead.begin(s.mesh, none, nullptr, true);
    ahead.add(s.all);
    const auto seen = ahead.seen();
    CHECK(seen);
    RayBoxesMaker whole(s.mesh, tree);
    const auto want = whole.make(nullptr, *seen);
    size_t none_ = 0;
    for (const int after : {0, 1, 3, 10, 30, 100, 300}) {
        RayBoxesMaker maker(s.mesh, tree);
        std::atomic<int> asked{0};
        const auto first = maker.make(nullptr, *seen, [&] { return asked++ >= after; });
        none_ += !first;
        const auto made = first ? first : maker.make(nullptr, *seen);
        CHECK(made && made->dabs() == want->dabs());
        size_t differ = 0, boxes = 0;
        for (uint32_t n = 0; n < tree.nodeCount(); ++n) {
            const RayBoxes::Box *a = want->of(n), *b = made->of(n);
            boxes += a != nullptr;
            differ += (a == nullptr) != (b == nullptr) || (a && (a->lo != b->lo || a->hi != b->hi || a->fromLo != b->fromLo || a->fromHi != b->fromHi || a->bunch != b->bunch || a->allKept != b->allKept));
        }
        CHECK(boxes > 0 && differ == 0);
    }
    CHECK(none_ >= 2);
}

// Given up in mid-stroke, the boxes made before go on in the new page: they are still held, and that is what the account is told.
TEST(screen_sculpt_boxes_given_up_are_still_counted) {
    const Ball ball;
    const Stroke s(ball, Way{""});
    BVH tree;
    tree.build(s.mesh);
    const ScreenSculpt::Scratch none;
    const size_t half = s.all.size() / 2;
    const std::vector<ScreenSculpt::OnMesh> first(s.all.begin(), s.all.begin() + std::ptrdiff_t(half));
    for (const bool before : {true, false}) {
        RayBoxesMaker maker(s.mesh, tree);
        size_t told = 1, made = 0, null = 0;
        bool give = !before;
        LayAhead ahead;
        ahead.begin(s.mesh, none, nullptr, true, [&](const LayAhead::Seen* last, const LayAhead::Seen& now, const std::function<bool()>&) {
            const auto boxes = maker.make(last, now, [&] { return give; });
            told = RayBoxes::kept(boxes.get(), last), made += boxes != nullptr, null += boxes == nullptr;
            return boxes;
        });
        ahead.add(first);
        CHECK(made == size_t(before) && null == size_t(!before) && (told > 0) == before);
        const auto old = ahead.seen();
        give = true;
        ahead.add(s.all);
        const auto now = ahead.seen();
        CHECK(old && now && now != old && now->dabs == s.all.size() && null == size_t(before ? 1 : 2));
        CHECK(now->beside == old->beside && (now->beside != nullptr) == before);
        CHECK(told == (now->beside ? static_cast<const RayBoxes*>(now->beside.get())->bytes() : 0)); // (what is really held)
    }
}

// What strokes leave behind is given back when the caller says so, on the thread, and never with a stroke in hand.
TEST(screen_sculpt_what_strokes_leave_is_given_back_at_rest) {
    using namespace std::chrono_literals;
    const Ball ball;
    LayAheadWorker worker(2);
    std::atomic<int> back{0};
    std::atomic<bool> here{false};
    const auto me = std::this_thread::get_id();
    const auto give = [&] { here = here || std::this_thread::get_id() == me, ++back; };
    const auto until = [](const auto& is) { for (int i = 0; i < 5000 && !is(); ++i) std::this_thread::sleep_for(1ms); return is(); };
    size_t before = 0;
    for (int stroke = 0; stroke < 2; ++stroke) {
        const auto s = std::make_shared<Stroke>(ball, Way{"", BrushType::Clay});
        LayAheadWorker::Stroke w;
        w.held = s, w.mesh = &s->mesh, w.scratch = s->scratch;
        CHECK(worker.begin(w));
        worker.feed(s.get(), s->all);
        CHECK(until([&] { return worker.figures().dabs == s->all.size(); }));
        worker.giveBack(give); // (no: in hand)
        CHECK(worker.take(s.get()) != nullptr);
        worker.giveBack(give); // (no: being laid)
        CHECK(worker.owed() == before);
        worker.rest(s.get());
        CHECK(until([&] { return worker.owed() > before; })); // (it adds up over the strokes)
        CHECK(back == 0);
        before = worker.owed();
    }
    worker.giveBack(give);
    CHECK(until([&] { return back == 1; }));
    CHECK(worker.owed() == 0 && !here);
    std::this_thread::sleep_for(20ms);
    CHECK(back == 1);
}

// Making a point throws while others wait for it: they don't wait for ever, and the next to ask makes it.
TEST(screen_sculpt_a_point_whose_making_throws_is_made_by_the_next) {
    for (int round = 0; round < 50; ++round) {
        Met<int> met;
        met.begin(10000);
        std::atomic<int> tries{0}, thrown{0}, right{0};
        std::atomic<bool> go{false};
        const auto ask = [&] {
            while (!go.load()) std::this_thread::yield();
            for (int again = 0; again < 2; ++again)
                try {
                    const int& it = met.once(7, [&](int& made) {
                        if (tries.fetch_add(1) == 0) {
                            std::this_thread::sleep_for(std::chrono::microseconds(200)); // (the other one is waiting by now)
                            throw std::bad_alloc();
                        }
                        made = 42;
                    });
                    right += it == 42;
                } catch (const std::bad_alloc&) {
                    ++thrown;
                }
        };
        std::thread a(ask), b(ask);
        go = true;
        a.join(), b.join();
        CHECK(thrown == 1 && right == 3 && tries == 2);
        CHECK(met.at(7) == 42 && met.at(9999) == 0);
    }
}

// A thread with a pool of its own leaves the shared one to the frame.
TEST(pool_instead_of_the_shared_one) {
    ThreadPool own(2);
    std::thread([&] {
        const PoolInstead instead(own);
        std::atomic<size_t> n{0}, shared{0};
        poolFor(64, [&](size_t from, size_t to) { n += to - from, shared += ThreadPool::shared().busy(); }, 1);
        CHECK(n == 64 && shared == 0);
    }).join();
    CHECK(PoolInstead::current() == nullptr);
}

// The lay's pool takes no further block while the pen places a stroke's first dab; every other pool goes on, and the block's work is all done once it is let go.
TEST(pool_that_gives_way_waits_for_the_pen) {
    ThreadPool lay(2), other(2);
    lay.giveWay();
    std::atomic<size_t> laid{0}, rest{0};
    std::optional<PenFirst> first;
    first.emplace();
    std::thread laying([&] {
        const PoolInstead instead(lay);
        poolFor(64, [&](size_t from, size_t to) { laid += to - from; }, 1);
    });
    std::thread([&] {
        const PoolInstead instead(other);
        poolFor(64, [&](size_t from, size_t to) { rest += to - from; }, 1);
    }).join();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    CHECK(rest == 64 && laid == 0);
    first.reset();
    laying.join();
    CHECK(laid == 64);
}

TEST(screen_sculpt_laid_ahead_is_laid_at_once) {
    const Ball ball;
    for (const Way& way : {Way{"Standard"}, Way{"Standard carved", BrushType::Standard, true}, Way{"Clay", BrushType::Clay}, Way{"Clay carved", BrushType::Clay, true}, Way{"Crease", BrushType::Crease},
                           Way{"Pinch", BrushType::Pinch}, Way{"Flatten", BrushType::Flatten}, Way{"a rule that asks all", BrushType::Standard, false, true}})
        for (const bool held : {false, true})
            for (const bool mirrored : {false, true}) {
                Way w = way;
                w.held = held, w.mirrored = mirrored;
                const std::string name = std::string(way.name) + (held ? ", held" : "") + (mirrored ? ", mirrored" : "");
                w.name = name.c_str();
                cuts(ball, w);
            }
}

// One sum with one order: what was read at rest goes first, then the ray's corners, then older pages, and the points laid ahead last.
TEST(picture_memory_goes_in_one_order) {
    using Kind = PictureMemory::Kind;
    constexpr size_t mb = size_t(1) << 20;
    PictureMemory m;
    CHECK(m.limit() == 1536 * mb && m.all() == 0 && !m.restMustGo());
    m.press(2000 * mb);
    CHECK(m.limit() == 500 * mb); // (a quarter of what is free)
    m.press(64000 * mb);
    CHECK(m.limit() == 1536 * mb);
    CHECK(m.room(Kind::Rest, 1472 * mb) && !m.room(Kind::Rest, 1473 * mb)); // (the spare part is kept free)
    m.has(Kind::Rest, 100 * mb), m.has(Kind::Corners, 500 * mb), m.has(Kind::Copies, 300 * mb), m.has(Kind::Boxes, 60 * mb), m.has(Kind::Ahead, 340 * mb);
    CHECK(m.all() == 1300 * mb && !m.restMustGo());
    m.has(Kind::Lists, 224 * mb); // 1524: at rest has to go, and that is enough
    CHECK(m.restMustGo() && !m.mustGo(Kind::Corners) && !m.mustGo(Kind::Copies));
    m.has(Kind::Ahead, 500 * mb); // now the corners too, as if the first had gone already
    CHECK(m.restMustGo() && m.mustGo(Kind::Corners) && !m.mustGo(Kind::Copies) && m.room(Kind::Ahead, 500 * mb));
    m.has(Kind::Rest, 0), m.has(Kind::Corners, 0);
    CHECK(!m.restMustGo() && !m.mustGo(Kind::Corners) && m.all() == 1084 * mb && m.peak() == 1684 * mb);
    m.press(4000 * mb - m.all()); // 1000 MB in all: what is kept already is no longer free, and counts as before
    CHECK(m.limit() == 1000 * mb);
    CHECK(m.mustGo(Kind::Copies) && !m.mustGo(Kind::Ahead) && m.peak() == 1084 * mb);
    CHECK(m.room(Kind::Ahead, 776 * mb) && !m.room(Kind::Ahead, 777 * mb)); // (beside the lay's lists alone)
}

// Two rays say what they have at once: a sum of both, nothing left when both are gone. And the boxes one keeps when its corners go don't ask for them again.
TEST(picture_memory_adds_up_what_several_keep) {
    using Kind = PictureMemory::Kind;
    constexpr std::ptrdiff_t mb = std::ptrdiff_t(1) << 20;
    PictureMemory m;
    std::vector<std::thread> rays;
    for (int r = 0; r < 4; ++r)
        rays.emplace_back([&m, r] {
            std::ptrdiff_t said = 0;
            for (int i = 0; i < 20000; ++i) {
                const std::ptrdiff_t now = (i * 7919 + r) % 1000;
                m.add(Kind::Corners, now - said), said = now;
            }
            m.add(Kind::Corners, r - said); // r left
        });
    for (std::thread& r : rays) r.join();
    CHECK(m.of(Kind::Corners) == 6);
    m.add(Kind::Corners, -6);
    CHECK(m.all() == 0);
    m.press(size_t(2400 * mb)); // 600 in all
    m.add(Kind::RayBoxes, 88 * mb), m.add(Kind::Corners, 520 * mb);
    CHECK(m.mustGo(Kind::Corners));
    m.add(Kind::Corners, -520 * mb);
    CHECK(!m.mustGo(Kind::Corners) && !m.mustGo(Kind::RayBoxes) && m.of(Kind::RayBoxes) == size_t(88 * mb));
    m.add(Kind::Corners, 40 * mb); // (filling up again near the pen)
    CHECK(!m.mustGo(Kind::Corners));
    // Corners that fill up and go again and again: then older pages go for them, until the next press. The points laid ahead stay.
    m.has(Kind::Ahead, size_t(100 * mb)), m.has(Kind::Copies, size_t(200 * mb)), m.add(Kind::Corners, 110 * mb);
    CHECK(m.mustGo(Kind::Corners) && !m.mustGo(Kind::Copies));
    m.cornersNeeded(m.of(Kind::Corners)), m.add(Kind::Corners, -150 * mb);
    CHECK(m.mustGo(Kind::Copies) && m.room(Kind::Ahead, size_t(100 * mb)));
    m.has(Kind::Copies, 0), m.add(Kind::Corners, 150 * mb);
    CHECK(!m.mustGo(Kind::Corners));
    // The peak says what it was made of. (608: the corners of the first press, with the boxes.) A mask's list counts and doesn't go.
    CHECK(m.peak() == size_t(608 * mb) && m.atPeak(Kind::Corners) == size_t(520 * mb) && m.atPeak(Kind::RayBoxes) == size_t(88 * mb) && m.atPeak(Kind::Ahead) == 0);
    m.add(Kind::Weights, 56 * mb), m.has(Kind::Lists, 7), m.has(Kind::Lists, 0);
    { // what never goes is asked for beside everything there is, and the others see it
        PictureMemory full;
        full.press(size_t(4 * (300 * mb)));
        full.has(Kind::Rest, size_t(100 * mb));
        CHECK(full.roomBeside(size_t(200 * mb) - PictureMemory::kSpare));
        CHECK(!full.roomBeside(size_t(200 * mb) - PictureMemory::kSpare + 1));
        full.add(Kind::Places, std::ptrdiff_t(200 * mb));
        CHECK(full.restMustGo());
        full.add(Kind::Places, -std::ptrdiff_t(200 * mb));
        CHECK(!full.restMustGo());
    }
    CHECK(m.of(Kind::Weights) == size_t(56 * mb) && !m.room(Kind::Ahead, size_t(457 * mb)) && m.room(Kind::Ahead, size_t(456 * mb)));
    m.add(Kind::Weights, -56 * mb);
    m.press(size_t(2400 * mb) - m.all()), m.add(Kind::Corners, -150 * mb), m.has(Kind::Copies, size_t(200 * mb));
    CHECK(!m.mustGo(Kind::Copies));
}

// The thread beside the pen tells the account what it keeps, all of it is off again when the stroke is laid, and a full account says no as its own limit does.
TEST(picture_memory_is_told_what_is_laid_ahead) {
    using Kind = PictureMemory::Kind;
    const Ball ball;
    PictureMemory account;
    LayAheadWorker worker(2);
    for (const bool full : {false, true}) {
        const auto s = std::make_shared<Stroke>(ball, Way{"", BrushType::Clay});
        account.has(Kind::Lists, full ? PictureMemory::kMost : 0);
        account.has(Kind::Rest, 5);
        LayAheadWorker::Stroke w;
        w.held = s, w.mesh = &s->mesh, w.scratch = s->scratch, w.shows = true, w.account = &account;
        CHECK(worker.begin(std::move(w)));
        worker.feed(s.get(), s->all);
        for (int i = 0; i < 5000 && !(full ? worker.figures().over : worker.seen(s.get()) && worker.seen(s.get())->dabs == s->all.size()); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        LayAhead* laid = worker.take(s.get());
        CHECK((laid == nullptr) == full && worker.figures().over == full);
        if (laid) CHECK(account.of(Kind::Ahead) == laid->bytes() && laid->bytes() > 0);
        std::vector<uint32_t> p;
        std::vector<glm::vec3> m;
        s->pic.lay(s->mesh, s->scratch, p, m, laid);
        CHECK(p == s->points && m == s->moves);
        worker.rest(s.get());
        for (int i = 0; i < 5000 && account.of(Kind::Ahead) + account.of(Kind::Copies) > 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        CHECK(account.of(Kind::Ahead) == 0 && account.of(Kind::Copies) == 0 && account.of(Kind::Rest) == 5); // (what others keep is not touched)
    }
}

// Short of memory in mid-stroke, but not for the points themselves: the reader is given nothing newer, lets go, and the stroke is laid from them all the same.
TEST(picture_memory_short_the_pen_is_given_no_newer_pages) {
    using Kind = PictureMemory::Kind;
    const Ball ball;
    PictureMemory account;
    LayAheadWorker worker(2);
    const auto s = std::make_shared<Stroke>(ball, Way{"", BrushType::Clay});
    LayAheadWorker::Stroke w;
    w.held = s, w.mesh = &s->mesh, w.scratch = s->scratch, w.shows = true, w.batch = 5, w.account = &account;
    CHECK(worker.begin(std::move(w)));
    std::shared_ptr<const LayAhead::Seen> has;
    size_t with = 0, k = 0;
    for (; k < s->all.size() && !worker.figures().unshown; ++k) {
        worker.feed(s.get(), {s->all[k]});
        for (int i = 0; i < 5000 && worker.figures().dabs < k + 1; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        if (k % 7 == 0) has = worker.seen(s.get()), with += has != nullptr; // (a slow one: it keeps older pages)
        if (k == 30) account.press(4 * (account.of(Kind::Ahead) + account.of(Kind::Lists) + PictureMemory::kSpare) - account.all()); // room for the points, for no copies
    }
    CHECK(with > 0 && worker.figures().unshown && !worker.figures().over && !worker.seen(s.get()));
    has.reset();
    worker.feed(s.get(), {s->all.begin() + std::ptrdiff_t(k), s->all.end()});
    LayAhead* laid = worker.take(s.get());
    CHECK(laid && laid->dabs() > 30);
    std::vector<uint32_t> p;
    std::vector<glm::vec3> m;
    s->pic.lay(s->mesh, s->scratch, p, m, laid);
    CHECK(p == s->points && m == s->moves);
    worker.rest(s.get());
}

// The stroke before is laid ahead beside the pen while the next one takes its grid (ScreenSculpt::beginOn()): the same lay to the bit as without.
TEST(screen_sculpt_a_stroke_is_laid_ahead_the_same_while_its_grid_is_handed_on) {
    const Ball ball;
    const bool was = ScreenSculpt::handOn;
    const auto dab = [](int stroke, int i, BrushType brush) {
        const float t = float(i) / 59.0f;
        ScreenSculpt::Dab d;
        d.radius = 60.0f, d.strength = 0.5f, d.brush = brush;
        d.x = kSize * (0.5f + 0.1f * std::sin(9.0f * t)), d.y = kSize * (0.38f + 0.1f * float(stroke) + 0.15f * t);
        return d;
    };
    LayAheadWorker worker(2);
    for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) {
        Mesh first;
        for (const bool on : {false, true}) {
            ScreenSculpt::handOn = on;
            Mesh mesh = ball.mesh;
            ScreenSculpt::Scratch scratch;
            ScreenSculpt a, b;
            CHECK(a.begin(ball.v, ball.depth));
            a.roam();
            a.ground(mesh, 1);
            for (int i = 0; i < 60; ++i) CHECK(a.dab(dab(0, i, brush)));
            const auto held = std::make_shared<int>(0);
            LayAheadWorker::Stroke w;
            w.held = held, w.mesh = &mesh, w.scratch = scratch, w.shows = true;
            CHECK(worker.begin(w));
            worker.feed(held.get(), a.onMesh(nullptr, nullptr));
            b.beginOn(a), b.roam();
            for (int i = 0; i < 60; ++i) CHECK(b.dab(dab(1, i, brush)));
            CHECK(b.handedGrid() == on && b.gridOff() == 0);
            LayAhead* const laid = worker.take(held.get());
            for (ScreenSculpt* pic : {&a, &b}) {
                std::vector<uint32_t> points;
                std::vector<glm::vec3> moves;
                pic->lay(mesh, scratch, points, moves, pic == &a ? laid : nullptr);
                CHECK(!points.empty());
                for (size_t i = 0; i < points.size(); ++i) mesh.positions[points[i]] += moves[i];
                mesh.recomputeAllNormals();
            }
            worker.rest(held.get());
            if (!on) first = mesh;
            else CHECK(std::memcmp(mesh.positions.data(), first.positions.data(), first.positions.size() * sizeof first.positions[0]) == 0);
        }
    }
    ScreenSculpt::handOn = was;
}

// The pen trails: the thread takes no further block till it doesn't, or somebody wants the stroke, and then with all its threads. What comes of it is the same to the bit.
TEST(screen_sculpt_laying_ahead_gives_way_while_the_pen_trails) {
    const Ball ball;
    for (const int threads : {1, 2, 8}) {
        const auto s = std::make_shared<Stroke>(ball, Way{"", BrushType::Clay});
        LayAheadWorker worker(threads, 8, threads == 2 ? 1 : 0); // (one of them keeps one thread)
        LayAheadWorker::Stroke w;
        w.held = s, w.mesh = &s->mesh, w.scratch = s->scratch, w.shows = true;
        CHECK(worker.begin(w));
        for (size_t k = 0; k < s->all.size(); ++k) {
            worker.trails(k % 7 < 4);
            worker.feed(s.get(), {s->all[k]});
            if (k % 16 == 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        worker.trails(true); // (taken while it trails: nothing holds take() up)
        LayAhead* const laid = worker.take(s.get());
        std::vector<uint32_t> p;
        std::vector<glm::vec3> m;
        s->pic.lay(s->mesh, s->scratch, p, m, laid);
        CHECK(p == s->points && m == s->moves);
        worker.rest(s.get());
        // Trailing from the start, no thread kept: nothing is laid, and drop() and the end come back all the same.
        CHECK(worker.begin(w));
        worker.trails(true);
        worker.feed(s.get(), s->all);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        CHECK(threads == 2 || worker.figures().batches == 0);
        if (threads != 8) {
            worker.drop(s.get());
            CHECK(worker.fed(s.get()) == 0 && worker.begin(w));
            worker.trails(true);
            worker.feed(s.get(), s->all);
        }
    } // (the last one still trails here)
}
