// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculptAhead.h"

#include "core/ThreadPool.h"

#include <algorithm>
#include <cmath>

namespace sf {

void LayAhead::clear() {
    pages_ = {}; // (its memory at once)
    way_ = {}, copy_.reset(), dabs_ = 0;
}

void LayAhead::begin(const Mesh& mesh, const ScreenSculpt::Scratch& scratch, const SymCopy* image) {
    clear();
    if (image) copy_ = std::make_unique<SymCopy>(*image);
    way_ = LayWay(mesh, scratch, copy_.get());
    const std::vector<glm::vec3>& positions = mesh.positions;
    pages_.resize((positions.size() + kPage - 1) / kPage);
    poolFor(pages_.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            Page& page = pages_[i];
            page.from = glm::vec3(1e30f), page.to = glm::vec3(-1e30f);
            for (size_t v = i * kPage, end = std::min(v + kPage, positions.size()); v < end; ++v) page.from = glm::min(page.from, positions[v]), page.to = glm::max(page.to, positions[v]);
        }
    }, 64);
}

void LayAhead::add(const std::vector<ScreenSculpt::OnMesh>& all) {
    if (!way_.mesh || all.size() <= dabs_) return;
    const std::vector<ScreenSculpt::OnMesh> dabs(all.begin() + std::ptrdiff_t(dabs_), all.end());
    dabs_ = all.size();
    way_.reads(dabs);
    const DabCells cells(dabs, way_.wider());
    const bool more = way_.carries || std::any_of(dabs.begin(), dabs.end(), [](const ScreenSculpt::OnMesh& d) { return d.rule || d.kernel.type == BrushType::Clay; });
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
            const Page& page = pages_[i];
            is[i] = reached(page.from, page.to);
            if (is[i] || !copy_) continue;
            glm::vec3 from(1e30f), to(-1e30f); // the box round its image
            for (int k = 0; k < 8; ++k) {
                const glm::vec3 c = copy_->point({k & 1 ? page.to.x : page.from.x, k & 2 ? page.to.y : page.from.y, k & 4 ? page.to.z : page.from.z});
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
        for (size_t i = b; i < e; ++i) lay(pages_[near[i]], near[i], cells, dabs, more);
    }, 1);
}

void LayAhead::lay(Page& page, size_t number, const DabCells& cells, const std::vector<ScreenSculpt::OnMesh>& dabs, bool more) const {
    const Mesh& mesh = *way_.mesh;
    const size_t first = number * kPage, count = std::min(kPage, mesh.positions.size() - first);
    for (size_t i = 0; i < count; ++i) {
        const uint32_t v = uint32_t(first + i);
        if (!way_.near(cells, page.x.empty() ? mesh.positions[v] : page.x[i], v) || loose(mesh, v)) continue;
        if (page.x.empty()) page.x.assign(mesh.positions.begin() + std::ptrdiff_t(first), mesh.positions.begin() + std::ptrdiff_t(first + count));
        if (more && page.more.empty()) {
            page.more.resize(count);
            for (size_t k = 0; k < count; ++k) {
                const ScreenSculpt::Point p = way_.point(uint32_t(first + k));
                page.more[k] = {p.from, p.normal, p.note};
            }
        }
        ScreenSculpt::Point p = way_.point(v);
        p.x = page.x[i];
        if (more) p.from = page.more[i].from, p.normal = page.more[i].normal, p.note = page.more[i].note;
        way_.go(cells, dabs, p);
        page.x[i] = p.x;
        if (more) page.more[i] = {p.from, p.normal, p.note};
        if (std::isfinite(p.x.x + p.x.y + p.x.z)) page.from = glm::min(page.from, p.x), page.to = glm::max(page.to, p.x);
    }
}

size_t LayAhead::bytes() const {
    size_t all = pages_.capacity() * sizeof(Page);
    for (const Page& p : pages_) all += p.x.capacity() * sizeof(glm::vec3) + p.more.capacity() * sizeof(More);
    return all;
}

size_t LayAhead::deep() const {
    size_t n = 0;
    for (const Page& p : pages_) n += size_t(std::count_if(p.more.begin(), p.more.end(), [](const More& m) { return !std::isnan(m.from.x); }));
    return n;
}

size_t LayAhead::hand(std::vector<uint32_t>& points, std::vector<glm::vec3>& moves) const {
    points.clear(), moves.clear();
    if (!way_.mesh) return 0;
    const std::vector<glm::vec3>& positions = way_.mesh->positions;
    // Counted first, so every page knows its place in the list.
    std::vector<size_t> at(pages_.size() + 1, 0);
    std::vector<uint32_t> beyond(pages_.size(), 0);
    const auto each = [&](size_t i, const auto& moved) {
        const Page& page = pages_[i];
        for (size_t k = 0; k < page.x.size(); ++k) {
            const glm::vec3 move = page.x[k] - positions[i * kPage + k];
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
