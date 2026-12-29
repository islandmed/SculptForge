// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculptRayBoxes.h"

#include "core/ThreadPool.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>

namespace sf {

namespace {
// Node numbers, each once and in order, without a sort: a sort of all the pages' bunches took some 50 ms at 28M, and nothing can break off a sort.
class NodeSet {
public:
    explicit NodeSet(size_t nodes) : bits_((nodes + 63) / 64) {}
    bool put(uint32_t n) { // (whether it is new)
        uint64_t& word = bits_[n / 64];
        const uint64_t bit = uint64_t(1) << (n % 64);
        const bool fresh = !(word & bit);
        word |= bit, count_ += fresh;
        return fresh;
    }
    std::vector<uint32_t> list() const {
        std::vector<uint32_t> all;
        all.reserve(count_);
        for (size_t i = 0; i < bits_.size(); ++i)
            for (uint64_t w = bits_[i]; w; w &= w - 1) all.push_back(uint32_t(i * 64 + size_t(std::countr_zero(w))));
        return all;
    }

private:
    std::vector<uint64_t> bits_;
    size_t count_ = 0;
};
} // namespace

const RayBoxes::Box* RayBoxes::of(uint32_t node) const {
    const size_t p = node / kPart;
    if (p >= parts_.size() || !parts_[p]) return nullptr;
    const Part& part = *parts_[p];
    const uint16_t in = uint16_t(node % kPart);
    const auto at = std::lower_bound(part.which.begin(), part.which.end(), in);
    return at != part.which.end() && *at == in ? &part.box[size_t(at - part.which.begin())] : nullptr;
}

size_t RayBoxes::bytes() const {
    size_t all = parts_.capacity() * sizeof(parts_[0]);
    for (const auto& p : parts_)
        if (p) all += sizeof(Part) + p->which.capacity() * sizeof(uint16_t) + p->box.capacity() * sizeof(Box);
    return all;
}

size_t RayBoxesMaker::under(uint32_t node, size_t atMost) const {
    if (!tree_.isInner(node)) return tree_.leafTriangles(node).size();
    const uint32_t left = tree_.leftChild(node);
    const size_t one = under(left, atMost);
    return one > atMost ? one : one + under(left + 1, atMost - one);
}

uint32_t RayBoxesMaker::bunchOf(uint32_t leaf) const {
    uint32_t n = leaf;
    size_t in = tree_.leafTriangles(leaf).size();
    while (n != 0) {
        const uint32_t up = tree_.parentOf(n), left = tree_.leftChild(up), other = n == left ? left + 1 : left;
        if (in > RayBoxes::kBunch) break;
        in += under(other, RayBoxes::kBunch - in);
        if (in > RayBoxes::kBunch) break;
        n = up;
    }
    return n;
}

std::shared_ptr<const RayBoxes> RayBoxesMaker::make(const LayAhead::Seen* last, const LayAhead::Seen& now, const std::function<bool()>& unread) {
    const auto out = [&unread] { return unread && unread(); };
    const RayBoxes* before = last ? static_cast<const RayBoxes*>(last->beside.get()) : nullptr;
    const size_t old = before ? before->dabs_ : 0;
    auto made = std::make_shared<RayBoxes>();
    if (before) made->parts_ = before->parts_;
    made->parts_.resize((tree_.nodeCount() + RayBoxes::kPart - 1) / RayBoxes::kPart);
    made->dabs_ = now.dabs;
    if (tree_.nodeCount() == 0) return made;
    bunches_.resize(now.pages.size());
    std::vector<uint32_t> pages;
    for (size_t i = 0; i < now.pages.size(); ++i)
        if (now.pages[i] && (!before || now.pages[i]->at > old)) pages.push_back(uint32_t(i));
    poolFor(pages.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e && !out(); ++i) {
            std::vector<uint32_t>& in = bunches_[pages[i]];
            if (!in.empty()) continue;
            std::vector<uint32_t> leaves;
            const size_t from = size_t(pages[i]) * LayAhead::kPage, to = std::min(from + LayAhead::kPage, mesh_.vertexCount());
            for (size_t v = from; v < to; ++v)
                for (const uint32_t t : mesh_.vertexTriangles(uint32_t(v)))
                    if (const uint32_t leaf = tree_.leafOf(t); leaf < tree_.nodeCount()) leaves.push_back(leaf);
            std::sort(leaves.begin(), leaves.end());
            leaves.erase(std::unique(leaves.begin(), leaves.end()), leaves.end());
            for (const uint32_t leaf : leaves) in.push_back(bunchOf(leaf));
            std::sort(in.begin(), in.end());
            in.erase(std::unique(in.begin(), in.end()), in.end());
            in.shrink_to_fit();
        }
    }, 1);
    if (out()) return nullptr; // (a page's bunches are all there or none: the rest is made when it is asked again)
    NodeSet met(tree_.nodeCount());
    for (size_t i = 0; i < pages.size(); ++i) {
        if (i % 64 == 0 && out()) return nullptr;
        for (const uint32_t n : bunches_[pages[i]]) met.put(n);
    }
    const std::vector<uint32_t> nodes = met.list();
    const size_t bunches = nodes.size();
    std::vector<RayBoxes::Box> boxes(bunches);
    poolFor(bunches, [&](size_t b, size_t e) {
        // Some six triangles meet in a point, and it is far away in memory: looked up once a bunch, but for the few that push one another out here.
        std::array<uint32_t, 256> had;
        if (out()) return;
        for (size_t i = b; i < e; ++i) {
            had.fill(~0u);
            RayBoxes::Box& box = boxes[i];
            box.bunch = box.allKept = true;
            trianglesUnder(tree_, nodes[i], [&](uint32_t id) {
                if (id >= mesh_.triangles.size()) return;
                const auto& t = mesh_.triangles[id];
                for (const uint32_t v : {t.x, t.y, t.z}) {
                    uint32_t& slot = had[(v ^ v >> 8) & 255];
                    if (slot == v) continue;
                    slot = v;
                    ScreenSculpt::Point p;
                    p.x = mesh_.positions[v];
                    now.at(v, p);
                    box.lo = glm::min(box.lo, p.x), box.hi = glm::max(box.hi, p.x);
                    if (std::isnan(p.from.x)) box.allKept = false;
                    else box.fromLo = glm::min(box.fromLo, p.from), box.fromHi = glm::max(box.fromHi, p.from);
                }
            });
        }
    }, 64);
    if (out()) return nullptr;
    // What is above them, each after both its children (a child has the larger number).
    NodeSet higher(tree_.nodeCount());
    for (size_t i = 0; i < nodes.size(); ++i) {
        if (i % 4096 == 0 && out()) return nullptr;
        for (uint32_t n = nodes[i]; n != 0 && higher.put(tree_.parentOf(n));) n = tree_.parentOf(n); // (up to where another has been)
    }
    const std::vector<uint32_t> above = higher.list();
    std::vector<RayBoxes::Box> over(above.size());
    const auto known = [&](uint32_t n) -> RayBoxes::Box {
        if (const auto a = std::lower_bound(above.begin(), above.end(), n); a != above.end() && *a == n) return over[size_t(a - above.begin())];
        if (const auto a = std::lower_bound(nodes.begin(), nodes.end(), n); a != nodes.end() && *a == n) return boxes[size_t(a - nodes.begin())];
        if (before)
            if (const RayBoxes::Box* was = before->of(n)) return *was;
        RayBoxes::Box own;
        own.lo = tree_.nodeBox(n).min, own.hi = tree_.nodeBox(n).max;
        return own;
    };
    for (size_t i = above.size(); i-- > 0;) {
        if (i % 4096 == 0 && out()) return nullptr;
        const RayBoxes::Box a = known(tree_.leftChild(above[i])), b = known(tree_.leftChild(above[i]) + 1);
        over[i] = {glm::min(a.lo, b.lo), glm::max(a.hi, b.hi), glm::min(a.fromLo, b.fromLo), glm::max(a.fromHi, b.fromHi), false, a.allKept && b.allKept};
    }
    if (out()) return nullptr;
    // Into the parts: those with a new box are new ones, the rest stay shared.
    std::vector<std::pair<uint32_t, const RayBoxes::Box*>> all;
    all.reserve(nodes.size() + above.size());
    for (size_t i = 0, k = 0; i < bunches || k < above.size();) { // (both are in order, and no bunch lies above another)
        if (k == above.size() || (i < bunches && nodes[i] < above[k])) all.emplace_back(nodes[i], &boxes[i]), ++i;
        else all.emplace_back(above[k], &over[k]), ++k;
    }
    for (size_t i = 0; i < all.size();) {
        if (out()) return nullptr;
        const size_t p = all[i].first / RayBoxes::kPart;
        const RayBoxes::Part* was = made->parts_[p].get();
        auto part = std::make_shared<RayBoxes::Part>();
        size_t k = 0;
        const auto old_ = [&](uint32_t before_) { // the ones it had that come before this one
            for (; was && k < was->which.size() && was->which[k] < before_; ++k) part->which.push_back(was->which[k]), part->box.push_back(was->box[k]);
        };
        for (; i < all.size() && all[i].first / RayBoxes::kPart == p; ++i) {
            const uint16_t in = uint16_t(all[i].first % RayBoxes::kPart);
            old_(in);
            if (was && k < was->which.size() && was->which[k] == in) ++k;
            part->which.push_back(in), part->box.push_back(*all[i].second);
        }
        old_(RayBoxes::kPart);
        part->which.shrink_to_fit(), part->box.shrink_to_fit();
        made->parts_[p] = std::move(part);
    }
    return made;
}

} // namespace sf
