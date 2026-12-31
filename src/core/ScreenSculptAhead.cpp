// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculptAhead.h"

#include "core/ScreenSculptPairs.h"

#include "core/ThreadPool.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <utility>

namespace sf {

void LayAhead::clear() {
    pages_ = {}, boxes_ = {}; // (their memory at once)
    cost_ = {}, copying_ = 0, copied_ = 0;
    way_ = {}, copy_.reset(), dabs_ = 0, shows_ = false, beside_ = {};
    std::lock_guard lock(handing_);
    seen_.reset();
}

void LayAhead::unshow() {
    shows_ = false, beside_ = {};
    std::shared_ptr<const Seen> last;
    std::lock_guard lock(handing_);
    last.swap(seen_);
}

std::shared_ptr<const LayAhead::Seen> LayAhead::seen() const {
    std::lock_guard lock(handing_);
    return seen_;
}

bool LayAhead::Seen::at(uint32_t v, ScreenSculpt::Point& p) const {
    const Page* page = pages[v / kPage].get();
    if (!page) return false;
    const size_t i = v % kPage;
    p.x = page->x[i];
    if (!page->from.empty()) p.from = page->from[i];
    if (!page->rest.empty()) p.normal = page->rest[i].normal, p.note = page->rest[i].note;
    return true;
}

void LayAhead::begin(const Mesh& mesh, const ScreenSculpt::Scratch& scratch, const SymCopy* image, bool shows, Beside beside) {
    clear();
    shows_ = shows, beside_ = std::move(beside);
    if (image) copy_ = std::make_unique<SymCopy>(*image);
    way_ = LayWay(mesh, scratch, copy_.get());
    const std::vector<glm::vec3>& positions = mesh.positions;
    boxes_.resize((positions.size() + kPage - 1) / kPage), pages_.resize(boxes_.size());
    poolFor(boxes_.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            Box box{glm::vec3(1e30f), glm::vec3(-1e30f)};
            for (size_t v = i * kPage, end = std::min(v + kPage, positions.size()); v < end; ++v) box.lo = glm::min(box.lo, positions[v]), box.hi = glm::max(box.hi, positions[v]);
            boxes_[i] = box;
        }
    }, 64);
}

void LayAhead::add(const std::vector<ScreenSculpt::OnMesh>& all, const std::function<bool()>& stop, bool more, const std::function<bool()>& unread) {
    const auto stopped = [&stop] { return stop && stop(); };
    if (!way_.mesh || all.size() <= dabs_) return;
    auto since = std::chrono::steady_clock::now();
    const auto lap = [&](double& to) {
        const auto t = std::chrono::steady_clock::now();
        to += std::chrono::duration<double, std::milli>(t - since).count(), since = t;
    };
    const std::vector<ScreenSculpt::OnMesh> dabs(all.begin() + std::ptrdiff_t(dabs_), all.end());
    dabs_ = all.size();
    way_.reads(dabs);
    const DabCells cells(dabs, way_.wider());
    const auto any = [&](const auto& is) { return std::any_of(dabs.begin(), dabs.end(), is); };
    const Keeps keeps{any([](const ScreenSculpt::OnMesh& d) { return d.rule || d.kernel.type == BrushType::Clay; }), way_.carries || any([](const ScreenSculpt::OnMesh& d) { return d.rule && d.rule->remembers; })};
    // The pages some dab may reach, by where their points are now.
    const auto reached = [&](const glm::vec3& from, const glm::vec3& to) {
        if (glm::any(glm::greaterThan(from, cells.to)) || glm::any(glm::lessThan(to, cells.from))) return false;
        return std::any_of(dabs.begin(), dabs.end(), [&](const ScreenSculpt::OnMesh& d) {
            const glm::vec3 gap = d.kernel.center - glm::clamp(d.kernel.center, from, to);
            const float reach = d.reach() * way_.wider();
            return glm::dot(gap, gap) < reach * reach * 1.001f; // (a hair more, as the cells)
        });
    };
    std::vector<uint8_t> is(pages_.size(), 0);
    poolFor(pages_.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            const Box page = pages_[i] ? Box{pages_[i]->lo, pages_[i]->hi} : boxes_[i];
            is[i] = reached(page.lo, page.hi);
            if (is[i] || !copy_) continue;
            glm::vec3 from(1e30f), to(-1e30f); // the box round its image
            for (int k = 0; k < 8; ++k) {
                const glm::vec3 c = copy_->point({k & 1 ? page.hi.x : page.lo.x, k & 2 ? page.hi.y : page.lo.y, k & 4 ? page.hi.z : page.lo.z});
                from = glm::min(from, c), to = glm::max(to, c);
            }
            const float hair = 1e-5f * std::max({std::abs(from.x), std::abs(from.y), std::abs(from.z), std::abs(to.x), std::abs(to.y), std::abs(to.z)});
            is[i] = reached(from - hair, to + hair);
        }
    }, 256);
    std::vector<uint32_t> near;
    for (size_t i = 0; i < is.size(); ++i)
        if (is[i]) near.push_back(uint32_t(i));
    poolFor(near.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e && !stopped(); ++i) lay(pages_[near[i]], near[i], cells, dabs, keeps);
    }, 1);
    cost_.pages += near.size();
    lap(cost_.points);
    if (!shows_ || stopped()) return;
    auto now = std::make_shared<Seen>();
    now->mesh = way_.mesh, now->dabs = dabs_;
    now->pages.assign(pages_.begin(), pages_.end());
    std::shared_ptr<const Seen> last = seen();
    lap(cost_.hand);
    if (beside_) {
        if (!last || !last->beside || dabs_ - last->besideDabs >= (more ? kBesideEvery : kBesideIdle)) {
            const std::function<bool()> out = [&] { return stopped() || (unread && unread()); };
            if (!out()) now->beside = beside_(last.get(), *now, out), now->besideDabs = dabs_, ++cost_.made;
            if (stopped()) return;
        }
        if (!now->beside && last) now->beside = last->beside, now->besideDabs = last->besideDabs;
    }
    lap(cost_.boxes);
    {
        std::lock_guard lock(handing_);
        seen_ = std::move(now); // (`last` still has the one before: it goes after the lock)
    }
    last.reset();
    lap(cost_.hand);
}

void LayAhead::lay(std::shared_ptr<Page>& held, size_t number, const DabCells& cells, const std::vector<ScreenSculpt::OnMesh>& dabs, Keeps keeps) const {
    const Mesh& mesh = *way_.mesh;
    const size_t first = number * kPage, count = std::min(kPage, mesh.positions.size() - first);
    Page* page = nullptr; // to write in, from the first point on that a dab may reach
    const auto open = [&] {
        if (!held) {
            held = std::make_shared<Page>();
            held->lo = boxes_[number].lo, held->hi = boxes_[number].hi;
            held->x.assign(mesh.positions.begin() + std::ptrdiff_t(first), mesh.positions.begin() + std::ptrdiff_t(first + count));
        } else if (held.use_count() > 1) { // (somebody may be reading it)
            const auto t = std::chrono::steady_clock::now();
            held = std::make_shared<Page>(*held);
            copying_ += uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t).count()), ++copied_;
        } else std::atomic_thread_fence(std::memory_order_acquire); // (only add() gives pages out, so one that is held here alone stays so; its last reader has read)
        page = held.get();
        page->at = uint32_t(dabs_);
        if (keeps.from && page->from.empty()) page->from.assign(count, ScreenSculpt::Point{}.from);
        if (keeps.rest && page->rest.empty()) {
            page->rest.resize(count);
            for (size_t k = 0; k < count; ++k) {
                const ScreenSculpt::Point p = way_.point(uint32_t(first + k));
                page->rest[k] = {p.normal, p.note};
            }
        }
    };
    for (size_t i = 0; i < count; ++i) {
        const uint32_t v = uint32_t(first + i);
        if (!way_.near(cells, held ? held->x[i] : mesh.positions[v], v) || loose(mesh, v)) continue;
        if (!page) open();
        ScreenSculpt::Point p = way_.point(v);
        p.x = page->x[i];
        if (!page->from.empty()) p.from = page->from[i];
        if (!page->rest.empty()) p.normal = page->rest[i].normal, p.note = page->rest[i].note;
        way_.go(cells, dabs, p);
        page->x[i] = p.x;
        if (p.parted) {
            if (page->parted.empty()) page->parted.assign(count, 0);
            page->parted[i] = 1;
        }
        if (keeps.from) page->from[i] = p.from;
        if (keeps.rest) page->rest[i] = {p.normal, p.note};
        if (std::isfinite(p.x.x + p.x.y + p.x.z)) page->lo = glm::min(page->lo, p.x), page->hi = glm::max(page->hi, p.x);
    }
}

bool LayAhead::images(const SymCopy* image) const {
    if (!image || !copy_) return !image && !copy_;
    for (const glm::vec3& p : {glm::vec3(0.0f), glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f)}) // (where these go says all of it)
        if (image->point(p) != copy_->point(p)) return false;
    return true;
}

size_t LayAhead::bytes() const {
    const auto of = [](const Page& p) { return sizeof(Page) + (p.x.capacity() + p.from.capacity()) * sizeof(glm::vec3) + p.rest.capacity() * sizeof(Page::Rest) + p.parted.capacity(); };
    size_t all = pages_.capacity() * (sizeof(Box) + sizeof(void*) * 2);
    for (const auto& p : pages_) all += p ? of(*p) : 0;
    return all;
}

size_t LayAhead::copies() const {
    const size_t used = size_t(std::count_if(pages_.begin(), pages_.end(), [](const auto& p) { return p != nullptr; })), alive = Alive::all.load(std::memory_order_relaxed);
    return used && alive > used ? size_t(double(bytes()) / double(used) * double(alive - used)) : 0;
}

size_t LayAhead::deep() const {
    size_t n = 0;
    for (const auto& p : pages_)
        if (p) n += size_t(std::count_if(p->from.begin(), p->from.end(), [](const glm::vec3& f) { return !std::isnan(f.x); }));
    return n;
}

size_t LayAhead::hand(std::vector<uint32_t>& points, std::vector<glm::vec3>& moves, const LayPairs* pairs) const {
    points.clear(), moves.clear();
    if (!way_.mesh) return 0;
    const std::vector<glm::vec3>& positions = way_.mesh->positions;
    // Counted first, so every page knows its place in the list.
    std::vector<size_t> at(pages_.size() + 1, 0);
    std::vector<uint32_t> beyond(pages_.size(), 0);
    const auto moveOf = [&](size_t v) {
        const Page* page = pages_[v / kPage].get();
        return page ? page->x[v % kPage] - positions[v] : glm::vec3(0.0f);
    };
    const auto parted = [&](size_t v) {
        const Page* page = pairs->two ? pages_[v / kPage].get() : nullptr;
        return page && !page->parted.empty() && page->parted[v % kPage] != 0;
    };
    const auto paired = [&](uint32_t v, const glm::vec3& move) {
        const uint32_t listed = pairs->twins->of[v];
        if (listed == v) return pairs->alone(v, move, parted(v));
        const glm::vec3 there = moveOf(listed);
        if (move == glm::vec3(0.0f) && there == glm::vec3(0.0f)) return move;
        const uint32_t t = pairs->with(v);
        return t == v || pairs->reckoned(v, t) || parted(t) ? move : pairs->beside(v, t, there);
    };
    const bool twice = pairs && *pairs;
    const auto each = [&](size_t i, const auto& moved) {
        const Page* page = pages_[i].get();
        for (size_t k = 0; page && k < page->x.size(); ++k) {
            glm::vec3 move = page->x[k] - positions[i * kPage + k];
            if (twice) move = paired(uint32_t(i * kPage + k), move);
            if (move != glm::vec3(0.0f)) moved(uint32_t(i * kPage + k), move, std::isfinite(move.x + move.y + move.z));
        }
    };
    poolFor(pages_.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) each(i, [&](uint32_t, const glm::vec3&, bool number) { number ? void(++at[i + 1]) : void(++beyond[i]); });
    }, 64);
    size_t left = 0;
    for (size_t i = 0; i < pages_.size(); ++i) at[i + 1] += at[i], left += beyond[i];
    points.resize(at.back()), moves.resize(at.back());
    poolFor(pages_.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            size_t to = at[i];
            each(i, [&](uint32_t v, const glm::vec3& move, bool number) { if (number) points[to] = v, moves[to++] = move; });
        }
    }, 64);
    return left;
}

} // namespace sf
