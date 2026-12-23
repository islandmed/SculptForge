// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "render/CoarsePreview.h"

#include "core/BrushAlpha.h"
#include "core/SculptKernel.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <limits>

namespace sf {

namespace {
constexpr size_t kGrain = 16384; // cells a piece: also the pieces whose sums are added in order (the same bits on any thread count)
} // namespace

bool CoarsePreview::supports(BrushType type, const DabParams& p) {
    // (Clay and the other plane brushes pull only what lies on one side of their plane: a cell's mean isn't moved as its vertices are,
    // 6.8 px off on one spot of nine in nightly_coarse_points_per_dab. Accumulate off caps each vertex on its own.)
    return type == BrushType::Standard && p.accumulate && !(p.alpha && !p.alpha->empty()) && !p.stencil.active() && !p.frontFacesOnly && !p.visibleOnly &&
           !p.connectedOnly && !p.viewFalloff && !p.contactFacing && !p.surfaceDistance && !p.autoMask && !p.stampFootprint;
}

void CoarsePreview::begin(const CoarseLevels& levels, int level) {
    end();
    endGroups();
    if (level < 0 || size_t(level) >= levels.levels.size()) return;
    const CoarseLevels::Level& lv = levels.levels[size_t(level)];
    const size_t n = lv.keys.size();
    if (n == 0 || levels.positions.size() < lv.base + n || levels.normals.size() < lv.base + n || levels.weight.size() < lv.base + n) return;
    levels_ = &levels;
    level_ = level;
    base_ = lv.base;
    cell_ = levels.cell * float(1u << level);
    exact_.assign(levels.positions.begin() + base_, levels.positions.begin() + std::ptrdiff_t(base_ + n));
    exactN_.assign(levels.normals.begin() + base_, levels.normals.begin() + std::ptrdiff_t(base_ + n));
    shown_ = exact_;
    shownN_ = exactN_;
    mark_.assign(n, 0);
    changedFlag_.assign(n, 0);
    reachMs = planeMs = moveMs = 0.0;
    glm::dvec3 sum(0.0);
    for (const glm::vec3& p : shown_) sum += glm::dvec3(p);
    middle_ = glm::vec3(sum / double(n));
    if (!beginGround()) end(); // (no triangles to pick on: today's path)
}

void CoarsePreview::end() {
    levels_ = nullptr;
    for (auto* v : {&exact_, &exactN_, &shown_, &shownN_}) std::vector<glm::vec3>().swap(*v);
    std::vector<uint64_t>().swap(mark_);
    std::vector<uint8_t>().swap(changedFlag_);
    waiting_.clear();
    changed_.clear();
    reached_.clear();
    groundMoved_.clear();
    groundFlag_.clear();
    ground_.reset();
    endGroups();
    keep();
}

size_t CoarsePreview::dab(BrushType type, const DabParams& p, Symmetry symmetry, uint64_t number) {
    if (!active() || number == 0 || !supports(type, p)) return 0;
    size_t moved = 0;
    for (const SymCopy& m : Sculptor::copies(symmetry)) {
        const DabParams q = m.identity() ? p : transformed(p, m);
        moved += dabSingle(type, q, number);
    }
    group_.insert(group_.end(), dabKernels_.begin(), dabKernels_.end()); // (a dab's own copies don't carry one another)
    dabKernels_.clear();
    if (!grouped_) group_.clear();
    return moved;
}

size_t CoarsePreview::dabSingle(BrushType type, const DabParams& picked, uint64_t number) {
    DabParams p = picked;
    p.center = carried(picked);
    lastCentre_ = p.center;
    const size_t n = shown_.size(), pieces = (n + kGrain - 1) / kGrain;
    const float r2 = p.radius * p.radius;
    using Clock = std::chrono::steady_clock;
    const auto ms = [](Clock::time_point from) { return std::chrono::duration<double, std::milli>(Clock::now() - from).count(); };
    auto t = Clock::now();
    std::vector<std::vector<uint32_t>> part(pieces);
    poolFor(pieces, [&](size_t a, size_t b) {
        for (size_t i = a; i < b; ++i)
            for (size_t k = i * kGrain, e = std::min(n, k + kGrain); k < e; ++k)
                if (const glm::vec3 o = shown_[k] - p.center; glm::dot(o, o) < r2) part[i].push_back(uint32_t(k));
    }, 1);
    reached_.clear();
    for (const auto& cells : part) reached_.insert(reached_.end(), cells.begin(), cells.end());
    reachMs += ms(t), t = Clock::now();
    // The dab's frame from an even sample of them, each for the vertices it stands for (the solver samples its own on a dense mesh too).
    struct {
        glm::dvec3 normal{0.0}, center{0.0};
        double weight = 0.0;
    } all;
    for (size_t i = 0, step = std::max<size_t>(1, reached_.size() / 32768); i < reached_.size(); i += step) {
        const uint32_t k = reached_[i];
        const double w = double(brushFalloff(glm::distance(shown_[k], p.center), p.radius, p.focal)) * double(levels_->weight[base_ + k]);
        all.normal += glm::dvec3(shownN_[k]) * w;
        all.center += glm::dvec3(shown_[k]) * w;
        all.weight += w;
    }
    planeMs += ms(t), t = Clock::now();
    if (reached_.empty() || !(all.weight > 0.0) || !std::isfinite(all.weight)) return 0;
    glm::vec3 areaNormal, areaCenter;
    PlaneKernel::frameFromSums(all.normal, all.center, all.weight, p.viewDir, areaNormal, areaCenter);
    const PlaneKernel kernel = PlaneKernel::forDab(type, p, areaNormal, areaCenter);
    dabKernels_.push_back(kernel);
    if (trying_)
        for (const uint32_t k : reached_)
            if (!beforeFlag_[k]) beforeFlag_[k] = 1, before_.push_back({k, shown_[k], shownN_[k], mark_[k]});
    const float focalPower = std::exp2(2.0f * p.focal);
    poolFor(reached_.size(), [&](size_t a, size_t b) {
        for (size_t i = a; i < b; ++i) {
            const uint32_t k = reached_[i];
            glm::vec3 d;
            shownN_[k] = kernel.offsetAndNormal(shown_[k], shownN_[k], focalPower, d);
            shown_[k] += d;
        }
    }, 4096);
    for (const uint32_t k : reached_) {
        if (mark_[k] == 0) waiting_.push_back(k);
        mark_[k] = number;
        changed(k);
    }
    moveMs += ms(t);
    return reached_.size();
}

void CoarsePreview::show(uint32_t k, const glm::vec3& p, const glm::vec3& n) {
    if (shown_[k] == p && shownN_[k] == n) return;
    shown_[k] = p;
    shownN_[k] = n;
    changed(k);
}

void CoarsePreview::exact(std::span<const uint32_t> cells, std::span<const glm::vec3> positions, std::span<const glm::vec3> normals, uint64_t lastDab) {
    if (!active()) return;
    const size_t count = std::min(cells.size(), positions.size());
    for (size_t i = 0; i < count; ++i) {
        if (cells[i] < base_ || cells[i] - base_ >= exact_.size()) continue; // (another level's)
        const uint32_t k = cells[i] - base_;
        exact_[k] = positions[i];
        if (i < normals.size()) exactN_[k] = normals[i];
        if (mark_[k] == 0) show(k, exact_[k], exactN_[k]);
    }
    release(lastDab);
}

void CoarsePreview::release(uint64_t lastDab) {
    size_t kept = 0;
    for (const uint32_t k : waiting_) {
        if (lastDab != 0 && mark_[k] > lastDab) {
            waiting_[kept++] = k;
            continue;
        }
        mark_[k] = 0;
        show(k, exact_[k], exactN_[k]);
    }
    waiting_.resize(kept);
}

void CoarsePreview::takeChanged(std::vector<std::pair<uint32_t, uint32_t>>& runs) {
    runs.clear();
    std::sort(changed_.begin(), changed_.end());
    constexpr uint32_t kGap = 64; // (sending a few unchanged ones between costs less than another call)
    for (const uint32_t k : changed_) {
        changedFlag_[k] = 0;
        if (!runs.empty() && k < runs.back().second + kGap) runs.back().second = k + 1;
        else runs.emplace_back(k, k + 1);
    }
    changed_.clear();
}

namespace {
std::shared_ptr<PickSurface> pickSurface(const CoarseLevels& levels, int level) {
    if (levels.indices.empty() || level < 0 || size_t(level) >= levels.levels.size()) return nullptr;
    const CoarseLevels::Level& lv = levels.levels[size_t(level)];
    auto out = std::make_shared<PickSurface>();
    out->mesh.positions.assign(levels.positions.begin() + lv.base, levels.positions.begin() + std::ptrdiff_t(lv.base + lv.keys.size()));
    for (const CoarseLevels::Lod& c : levels.clusters) {
        if (c.levels <= level) continue;
        for (uint32_t i = 0; i + 2 < c.count[level]; i += 3) {
            const uint32_t* t = &levels.indices[size_t(c.first[level]) + i];
            out->mesh.triangles.push_back(glm::uvec3(t[0], t[1], t[2]) - lv.base);
        }
    }
    if (out->mesh.triangles.empty()) return nullptr;
    out->mesh.rebuildTopology(); // (the tree follows moved points by their triangles)
    out->tree.build(out->mesh);
    return out;
}
} // namespace

bool CoarsePreview::wanted() {
    static const bool on = [] {
        const char* v = std::getenv("SF_COARSE_PREVIEW");
        return v && *v && *v != '0';
    }();
    return on;
}

bool CoarsePreview::dabByDabToo() {
    static const bool on = [] {
        const char* v = std::getenv("SF_COARSE_PREVIEW");
        return v && *v == '2';
    }();
    return on;
}

void CoarsePreview::prepare(CoarseLevels& levels) { levels.pick = pickSurface(levels, 0); }

// The pick surface as the shown points are now: strokes, undo and edits have moved some since it was made or last used.
bool CoarsePreview::beginGround() {
    const auto t0 = std::chrono::steady_clock::now();
    ground_ = level_ == 0 && levels_->pick ? levels_->pick : pickSurface(*levels_, level_);
    if (!ground_ || ground_->mesh.positions.size() != shown_.size()) return false;
    groundFlag_.assign(shown_.size(), 0);
    groundMoved_.clear();
    for (size_t k = 0; k < shown_.size(); ++k)
        if (ground_->mesh.positions[k] != shown_[k]) groundFlag_[k] = 1, groundMoved_.push_back(uint32_t(k));
    followGround();
    treeMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    refitMs = 0.0;
    return true;
}

void CoarsePreview::followGround() {
    if (groundMoved_.empty()) return;
    const auto t0 = std::chrono::steady_clock::now();
    for (const uint32_t k : groundMoved_) ground_->mesh.positions[k] = shown_[k], groundFlag_[k] = 0;
    ground_->tree.refit(ground_->mesh, groundMoved_);
    groundMoved_.clear();
    refitMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

void CoarsePreview::beginGroup() {
    if (!active()) return;
    followGround();
    group_.clear();
    grouped_ = true;
}

void CoarsePreview::tryOut() {
    keep();
    if (!active()) return;
    trying_ = true;
    beforeFlag_.assign(shown_.size(), 0);
}

void CoarsePreview::takeBack() {
    if (active() && trying_) {
        for (const Before& b : before_) {
            mark_[b.cell] = b.mark;
            show(b.cell, b.position, b.normal);
        }
        std::erase_if(waiting_, [&](uint32_t k) { return mark_[k] == 0; });
        endGroups();
    }
    keep();
}

void CoarsePreview::keep() {
    trying_ = false;
    std::vector<Before>().swap(before_);
    std::vector<uint8_t>().swap(beforeFlag_);
}

void CoarsePreview::endGroups() {
    group_.clear();
    grouped_ = false;
}

// core/SculptBatch.cpp step 2, "The centre": the picked point goes where the group's earlier dabs move it, and back onto the pen's ray.
glm::vec3 CoarsePreview::carried(const DabParams& p) const {
    glm::vec3 c = p.center, n = p.pickNormal;
    bool moved = false;
    for (const PlaneKernel& k : group_) {
        if (glm::length(n) == 0.0f) n = k.areaNormal;
        if (!k.reaches(c)) continue;
        glm::vec3 d;
        n = k.offsetAndNormal(c, n, std::exp2(2.0f * std::clamp(k.focal, -1.0f, 1.0f)), d);
        c += d;
        moved = true;
    }
    if (!moved) return c;
    const glm::vec3 ray = glm::length(p.pickDir) > 0.0f ? glm::normalize(p.pickDir) : glm::normalize(p.viewDir);
    const float across = glm::dot(ray, n);
    return std::abs(across) > 0.2f ? p.center + ray * (glm::dot(c - p.center, n) / across) : c;
}

bool CoarsePreview::pick(const glm::vec3& origin, const glm::vec3& direction, glm::vec3& position, glm::vec3& normal, bool front) {
    if (!active() || !(glm::length(direction) > 0.0f)) return false;
    if (!grouped_) followGround();
    const glm::vec3 dir = glm::normalize(direction);
    RayHit hit;
    if (!ground_->tree.raycast(ground_->mesh, origin, dir, hit)) return false;
    if (front) {
        for (int i = 0; i < 16 && glm::dot(hit.normal, dir) > 0.0f; ++i) {
            const glm::vec3 past = hit.position + dir * std::max(1e-6f, 1e-5f * glm::distance(origin, hit.position));
            if (!ground_->tree.raycast(ground_->mesh, past, dir, hit)) return false;
        }
        if (glm::dot(hit.normal, dir) > 0.0f) return false;
    }
    position = hit.position;
    normal = hit.normal;
    return true;
}

} // namespace sf
