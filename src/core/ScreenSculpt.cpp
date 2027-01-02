// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculpt.h"

#include "core/Sculpt.h"
#include "core/Stroke.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <limits>
#include <utility>

namespace sf {

namespace {

constexpr float kLeastFacing = 0.35f; // moving out from a surface seen from the side is far in depth: at most 1 / this
constexpr int kSheetCells = 24;       // from the dab's middle to its edge

// The slope between two neighbours; across a jump only the side that belongs to this surface counts.
float slope(float l, float c, float r, float step) {
    const float a = c - l, b = r - c;
    const float s = std::abs(a) < step && std::abs(b) < step ? (a + b) * 0.5f : std::abs(a) < std::abs(b) ? a : b;
    return std::clamp(s, -30.0f, 30.0f);
}

float ease(float v, float a, float b) {
    const float t = std::clamp((v - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

void spline(float t, float (&w)[3]) { // t: 0..1 across the middle one
    w[0] = 0.5f * (1.0f - t) * (1.0f - t), w[2] = 0.5f * t * t, w[1] = 1.0f - w[0] - w[2];
}

} // namespace

void ScreenSculpt::Rect::add(const Rect& o) {
    if (o.empty()) return;
    if (empty()) {
        *this = o;
        return;
    }
    x0 = std::min(x0, o.x0), y0 = std::min(y0, o.y0), x1 = std::max(x1, o.x1), y1 = std::max(y1, o.y1);
}

bool ScreenSculpt::reserve(size_t pixels) {
    for (std::vector<float>* v : {&z0_, &z_, &moved_})
        if (v->size() < pixels) return v->assign(pixels, 0.0f), false; // (written to: memory only asked for is taken at the first write)
    return true;
}

void ScreenSculpt::clear() {
    dabs_ = 0, strokesOn_ = 1;
    laid_.clear(), asked_.clear(), others_.clear(), cast_ = {}, later_ = nullptr, drew_ = false;
    run_.down = run_.waits = run_.stamp = false, run_.way = 0.0, run_.box = {};
    ground_.reset(), planned_ = false, scarce_ = 0, unpaired_ = false, doubted_ = letGo_ = false, steady_.reset();
    changed_ = {};
    for (auto& of : dabParts_) std::fill_n(of, 4, 0.0);
    roams_ = twice_ = false, aside_ = 0.0f, handed_ = 0, reached_[0] = reached_[1] = {}, grid_.reset(), spare_.reset(), carried_ = 0, earlier_.clear(), takes_.reset();
    before_.clear(), shown_.clear(), kept_.clear(), notes_.clear();
    picker_.reset(), asking_ = {}, gathered_ = {}, planeStep_ = kNoStep, planeShare_ = 1.0f;
    now_.reset(), atEdges_ = 0, atEdgeMs_ = atEdgeMost_ = 0.0;
}

bool ScreenSculpt::begin(const View& v, std::span<const float> depth, std::span<const uint8_t> takes) {
    clear();
    const size_t n = size_t(std::max(v.width, 0)) * size_t(std::max(v.height, 0));
    if (n == 0 || depth.size() < n) return false;
    v_ = v, back_ = glm::inverse(v.view);
    ortho_ = v.proj[3][3] == 1.0f;
    f_ = v.proj[1][1] * 0.5f * float(v.height);
    if (!(f_ > 0.0f)) return false;
    const float a = v.proj[2][2], b = v.proj[3][2];
    const auto distance = [&](float s) { return ortho_ ? (b - (2.0f * s - 1.0f)) / a : b / ((2.0f * s - 1.0f) + a); };
    std::atomic<float> nearest{1.0f};
    poolFor(n, [&](size_t from, size_t to) {
        float here = 1.0f, all = nearest.load();
        for (size_t i = from; i < to; ++i) here = std::min(here, depth[i]);
        while (here < all && !nearest.compare_exchange_weak(all, here)) {}
    }, 1 << 16);
    if (nearest >= 1.0f) return false;
    // (from the nearest thing shown, so the numbers stay small)
    d0_ = distance(nearest);
    z0_.resize(n), z_.resize(n), moved_.resize(n);
    poolFor(n, [&](size_t from, size_t to) {
        for (size_t i = from; i < to; ++i) {
            if (depth[i] >= 1.0f) z0_[i] = kBackground;
            else z0_[i] = ortho_ ? (d0_ - distance(depth[i])) * f_ : -f_ * std::log(distance(depth[i]) / d0_);
            z_[i] = z0_[i], moved_[i] = 0.0f;
        }
    }, 1 << 14);
    if (takes.size() == n) takes_ = std::make_shared<const std::vector<uint8_t>>(takes.begin(), takes.end());
    return true;
}

// What goes from a stroke to the one after it, whatever that one is drawn on.
void ScreenSculpt::after(const ScreenSculpt& b) {
    ground_ = b.ground_, planned_ = b.planned_;
    if (ground_ ? ground_->few : b.doubted_) doubt(); // (too few points for its planes, or none at all, and no mesh to ask)
    strokesOn_ = b.strokesOn_ + 1;
    others_ = b.others_;
    for (const Laid& l : b.laid_) {
        others_.emplace_back(l.mesh.kernel.center, l.mesh.reach());
        if (b.twice_) others_.emplace_back(b.copy_.point(l.mesh.kernel.center), l.mesh.reach());
    }
    if (ground_) ground_->first.clear(), ground_->notes.clear(), ground_->was.clear(), ground_->wasNrm.clear(), ground_->strokes.push_back(ground_->past.size()), ground_->twice = false, ground_->listRadius = 0.0f; // (mirror() again, if this one has an image)
    // (The stroke before may be moving the mesh meanwhile: nothing is asked of it, and this stroke is done again at the lay.)
    if (ground_ && ground_->asked) ground_->asked->of = {}, ground_->asked->ofImage = {}, doubt();
}

bool ScreenSculpt::goesOnFrom(const ScreenSculpt& b, const Dab* brush) {
    if (!roams_ || dabs() || !b.ground_) return false;
    if (b.ground_->strokes.size() + 1 != size_t(b.strokesOn_)) return false; // (a stroke since taken back has moved them)
    // A point lies on the model, whatever the view. What is known of them by the old one goes: all there are in the view, and where on the picture each one is.
    // (First whether it goes on: if not, the stroke before keeps all it had.)
    Ground& g = *b.ground_;
    const bool other = g.seen.size() != z0_.size() || v_.width != b.v_.width || v_.view != b.v_.view || v_.proj != b.v_.proj;
    const float beside = g.denseBeside, radius = g.denseRadius;
    if (other && beside > 0.0f) g.denseBeside = g.denseRadius = 0.0f;
    // (On another view the drawing alone counts by what shows of each side: even a few of the points know better. So few under the brush are asked about there whatever
    // the first press had.)
    if (brush && (other || !g.few)) {
        ground_ = b.ground_;
        const bool enough = grounded(*brush, other ? kLeastTurned : kLeast);
        ground_.reset();
        if (!enough) {
            g.denseBeside = beside, g.denseRadius = radius;
            return false;
        }
    }
    if (other) g.byPixel.reset(), g.turned = true;
    after(b);
    ground_->seen = z0_, ground_->drawn = ground_->past.size(); // (this drawing has them all)
    return true;
}

void ScreenSculpt::beginOn(const ScreenSculpt& b) {
    clear();
    v_ = b.v_, back_ = b.back_, ortho_ = b.ortho_, f_ = b.f_, d0_ = b.d0_;
    after(b);
    if (b.roams_) { // (the grid is laid anew, for this stroke's brush: the first picture and all the dabs since say where everything is)
        z0_ = z_ = b.z0_, moved_.assign(z0_.size(), 0.0f);
        earlier_ = b.strokes(), aside_ = b.aside_, takes_ = b.takes_;
        if (handOn && b.grid_ && b.grid_.use_count() == 1) b.carried_ = b.laid_.size(), b.carriedR_ = gridRadius(*b.grid_), spare_ = std::move(b.grid_);
        return;
    }
    const std::span<const float> moved = b.moved();
    const size_t n = b.z_.size();
    z0_.resize(n), z_.resize(n), before_.resize(n), shown_.resize(n), moved_.resize(n);
    poolFor(n, [&](size_t from, size_t to) {
        for (size_t i = from; i < to; ++i) z0_[i] = z_[i] = b.z_[i], before_[i] = shown_[i] = moved[i], moved_[i] = 0.0f;
    }, 1 << 16);
}

bool ScreenSculpt::shows(float x, float y) const {
    if (!(x >= 0.0f && y >= 0.0f && x < float(v_.width) && y < float(v_.height))) return false;
    if (!grid_ && carried_) layGrid(carriedR_); // (its grid went on to the stroke after: one of its own again)
    if (!roams_ || grid_) return depthNow(x, y) > kBackground;
    // (No dab of this one has found anything: as the strokes before it left the picture.)
    if (earlier_.empty()) return z_[size_t(int(y)) * size_t(v_.width) + size_t(int(x))] > kBackground;
    return surfaceIn({int(x), int(y), int(x) + 1, int(y) + 1})[0] > kBackground;
}

bool ScreenSculpt::unseen(float x, float y) const {
    if (!roams_ || !(x >= 0.0f && y >= 0.0f && x < float(v_.width) && y < float(v_.height))) return false;
    return z0_[size_t(int(y)) * size_t(v_.width) + size_t(int(x))] > kBackground && !shows(x, y);
}

glm::vec3 ScreenSculpt::inMesh(float x, float y, float z) const {
    const float nx = 2.0f * x / float(v_.width) - 1.0f, ny = 2.0f * y / float(v_.height) - 1.0f;
    const float far = ortho_ ? d0_ - z / f_ : d0_ * std::exp(-z / f_); // along the view's axis
    const glm::vec3 p = ortho_ ? glm::vec3((nx - v_.proj[3][0]) / v_.proj[0][0], (ny - v_.proj[3][1]) / v_.proj[1][1], -far)
                               : glm::vec3((nx + v_.proj[2][0]) / v_.proj[0][0] * far, (ny + v_.proj[2][1]) / v_.proj[1][1] * far, -far);
    return glm::vec3(back_ * glm::vec4(p, 1.0f));
}

float ScreenSculpt::Laid::add(float dx, float dy, float z) const {
    const float dz = z - at;
    const float far = dx * dx + dy * dy + dz * dz;
    if (!(far < r * r)) return 0.0f; // (most of what lies under a stroke is too deep: before anything dear)
    const float t = 1.0f - std::sqrt(far) * invR;
    if (!(t > 0.0f)) return 0.0f;
    const float f = focal == 0.0f ? t * t * (3.0f - 2.0f * t) : brushFalloff(1.0f - t, 1.0f, focal);
    float d;
    if (brush == BrushType::Clay) {
        const float gap = std::min(sign * (plane(dx, dy) - z), deepest);
        if (gap <= 0.0f) return 0.0f;
        d = sign * gap * std::min(f * pull, 1.0f);
    } else {
        d = push * f;
    }
    return sheet ? d * sheet->share(dx + ox, dy + oy, z) : d;
}

std::shared_ptr<const ScreenSculpt::Sheet> ScreenSculpt::sheetUnder(float x, float y, float r, float at, bool clay) const {
    const float cell = std::max(r / float(kSheetCells), 1.0f);
    const int half = int(std::ceil(r / cell)) + 1, n = 2 * half + 1;
    auto s = std::make_shared<Sheet>();
    s->n = n, s->from = -float(half) * cell, s->inv = 1.0f / cell;
    std::vector<float> z(size_t(n * n)), step(size_t(n * n), 1.0e30f);
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            const float px = x + s->from + float(i) * cell, py = y + s->from + float(j) * cell;
            const bool in = px >= 0.0f && py >= 0.0f && px < float(v_.width) && py < float(v_.height);
            z[size_t(j * n + i)] = in ? z_[size_t(int(py)) * size_t(v_.width) + size_t(int(px))] : kBackground;
        }
    const int mid = half * n + half;
    z[size_t(mid)] = at, step[size_t(mid)] = 0.0f;
    // The largest step in depth that can't be avoided on the way from the pen to each cell.
    const float free = 3.0f * cell;
    for (bool again = true; again;) {
        again = false;
        const auto visit = [&](int k, const int (&others)[4]) {
            if (z[size_t(k)] <= kBackground) return;
            for (int o : others) {
                const float way = std::max(step[size_t(k + o)], std::abs(z[size_t(k)] - z[size_t(k + o)]) - free);
                if (way < step[size_t(k)]) step[size_t(k)] = way, again = true;
            }
        };
        for (int j = 1; j < n - 1; ++j)
            for (int i = 1; i < n - 1; ++i) visit(j * n + i, {-1, -n - 1, -n, -n + 1});
        for (int j = n - 2; j >= 1; --j)
            for (int i = n - 2; i >= 1; --i) visit(j * n + i, {1, n - 1, n, n + 1});
    }
    bool whole = true;
    s->cells.resize(size_t(n * n));
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            const size_t k = size_t(j * n + i);
            s->cells[k] = {z[k], 1.0f - (clay ? ease(step[k], 0.25f * r, 0.6f * r) : ease(step[k], 0.04f * r, 0.2f * r))};
            if (i > 0 && j > 0 && i < n - 1 && j < n - 1 && z[k] > kBackground && s->cells[k].y < 1.0f) whole = false;
        }
    if (whole) return nullptr;
    return s;
}

float ScreenSculpt::Sheet::share(float dx, float dy, float z) const {
    const float u = (dx - from) * inv + 0.5f, v = (dy - from) * inv + 0.5f; // (a cell's value belongs to its corner: half a cell on, its middle)
    const int i = std::clamp(int(u), 1, n - 2), j = std::clamp(int(v), 1, n - 2);
    const glm::vec2* c = &cells[size_t((j - 1) * n + i - 1)];
    bool full = true;
    for (int q = 0; q < 3 && full; ++q)
        for (int k = 0; k < 3; ++k) full = full && c[q * n + k].y >= 1.0f;
    if (full) return 1.0f;
    float a[3], b[3], sum = 0.0f, all = 0.0f;
    spline(std::clamp(u - float(i), 0.0f, 1.0f), a), spline(std::clamp(v - float(j), 0.0f, 1.0f), b);
    for (int q = 0; q < 3; ++q)
        for (int k = 0; k < 3; ++k) {
            const glm::vec2 o = c[q * n + k];
            if (o.x <= kBackground) continue; // (it says nothing about the surface before it)
            const float d = (z - o.x) * inv * 0.5f, w = (a[k] * b[q] + 0.001f) / (1.0f + d * d * d * d);
            sum += w * o.y, all += w;
        }
    return all > 0.0f ? sum / all : 1.0f;
}

glm::vec3 ScreenSculpt::toPicture(const glm::vec3& p) const {
    const glm::vec4 seen = v_.view * glm::vec4(p, 1.0f), c = v_.proj * seen;
    const float far = std::max(-seen.z, 1e-6f * d0_), inv = 1.0f / (ortho_ ? c.w : far);
    return {(c.x * inv + 1.0f) * 0.5f * float(v_.width), (c.y * inv + 1.0f) * 0.5f * float(v_.height), ortho_ ? (d0_ - far) * f_ : -f_ * std::log(far / d0_)};
}

bool ScreenSculpt::settle(float& ax, float& ay, float r, const std::vector<float>* on) const {
    const std::vector<float>& z = on && on->size() == z_.size() ? *on : z_;
    const auto there = [&](float x, float y) { return x >= 0.0f && y >= 0.0f && x < float(v_.width) && y < float(v_.height) && z[size_t(int(y)) * size_t(v_.width) + size_t(int(x))] > kBackground; };
    if (there(ax, ay)) return true; // (else sliding over an outline: as pickNearCursor does on the mesh)
    const int w = v_.width, h = v_.height;
    const float fromX = ax, fromY = ay;
    float best = r * r;
    const int x0 = std::max(0, int(ax - r)), y0 = std::max(0, int(ay - r)), x1 = std::min(w, int(ax + r) + 1), y1 = std::min(h, int(ay + r) + 1);
    for (int y = y0; y < y1; ++y) {
        const float dy = float(y) + 0.5f - fromY;
        if (dy * dy >= best) continue;
        for (int x = x0; x < x1; ++x) {
            const float dx = float(x) + 0.5f - fromX, far = dx * dx + dy * dy;
            if (far < best && z[size_t(y) * size_t(w) + size_t(x)] > kBackground) best = far, ax = float(x) + 0.5f, ay = float(y) + 0.5f;
        }
    }
    return there(ax, ay);
}

bool ScreenSculpt::touches(float x, float y, float r, glm::vec3& at, const glm::vec2* start) const {
    const Ground& g = *ground_;
    const int w = v_.width, h = v_.height;
    if (g.masked || g.seen.size() != z_.size() || !(x >= 0.0f && y >= 0.0f && x < float(w) && y < float(h))) return false;
    const auto seen = [&](int i, int j) { return g.seen[size_t(std::clamp(j, 0, h - 1)) * size_t(w) + size_t(std::clamp(i, 0, w - 1))]; };
    glm::vec2 from(x, y), best(0.0f);
    if (!(seen(int(x), int(y)) > kBackground)) { // (beside the first picture's outline)
        if (!start) return false;
        from = *start;
    }
    float off = std::numeric_limits<float>::max(), depth = 0.0f;
    for (int k = 0; k < 16 && off > 0.02f; ++k) {
        const int px = int(std::floor(from.x)), py = int(std::floor(from.y));
        const float z0 = px >= 0 && py >= 0 && px < w && py < h ? seen(px, py) : kBackground;
        if (!(z0 > kBackground)) { // (over the outline: half as far)
            from = 0.5f * (from + best);
            continue;
        }
        const float jump = 4.0f;
        const float sx = slope(seen(px - 1, py), z0, seen(px + 1, py), jump), sy = slope(seen(px, py - 1), z0, seen(px, py + 1), jump);
        Point p;
        p.x = inMesh(from.x, from.y, z0 + sx * (from.x - float(px) - 0.5f) + sy * (from.y - float(py) - 0.5f));
        if (const glm::vec3 n = glm::mat3(back_) * glm::vec3(-sx, -sy, 1.0f); glm::length(n) > 0.0f) p.normal = glm::normalize(n);
        size_t next = size_t(std::lower_bound(g.strokes.begin(), g.strokes.end(), g.drawn) - g.strokes.begin());
        for (size_t i = g.drawn; i < g.past.size(); ++i) {
            while (next < g.strokes.size() && g.strokes[next] <= i) p.from = Point{}.from, p.note = 0.0f, ++next;
            const OnMesh& d = g.past[i];
            const OnMesh::Image image{g.images[i].get()};
            d.take(p, d.rule && d.rule->normals, glm::vec3(0.0f), image.copy ? &image : nullptr);
        }
        const glm::vec3 now = toPicture(p.x);
        const glm::vec2 beside(now.x - x, now.y - y);
        if (const float far = glm::length(beside); far < off) {
            off = far, depth = now.z, best = from;
            from -= beside;
        } else {
            from = 0.5f * (from + best); // (it went past: half as far)
        }
    }
    // (Behind what the picture shows by more than a drift: another sheet. A quarter of a pixel beside: not found.)
    if (!(off < 0.25f)) return false;
    if (const float z = depthNow(x, y); z > kBackground && std::abs(depth - z) > 0.5f * r) return false;
    at = inMesh(x, y, depth);
    return true;
}

glm::vec3 ScreenSculpt::steady(PickSmoother& s, const glm::vec3& at, float radius) const {
    const glm::vec3 eye(back_[3]), way = ortho_ ? -glm::normalize(glm::vec3(back_[2])) : glm::normalize(at - eye);
    const float far = glm::dot(at - eye, way);
    return at + way * (s.filter(far, 0.5f * radius) - far);
}

ScreenSculpt::Edge ScreenSculpt::askEdge(float& x, float& y, float r, glm::vec3& at, bool found) const {
    const auto since = std::chrono::steady_clock::now();
    const size_t asked = atEdges_;
    const glm::vec3 there = at;
    const Edge edge = atEdge(x, y, r, at, found ? &there : nullptr);
    if (edge == Edge::No) at = there;
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - since).count();
    atEdgeMs_ += ms, atEdgeMost_ = std::max(atEdgeMost_, ms), byMesh_ = atEdges_ != asked;
    return edge;
}

bool ScreenSculpt::place(float& x, float& y, float r, glm::vec3& at, bool& known) const {
    known = byMesh_ = false;
    if (told_) {
        at = *told_, known = true;
        const glm::vec4 c = v_.proj * v_.view * glm::vec4(at, 1.0f);
        x = (c.x / c.w * 0.5f + 0.5f) * float(v_.width), y = (c.y / c.w * 0.5f + 0.5f) * float(v_.height);
        return roams_ || settle(x, y, r);
    }
    if (!ground_ || ground_->masked) { // (what held points do to a pixel isn't known: with a mesh to ask, it says)
        if (const Edge edge = ground_ && now_ ? askEdge(x, y, r, at, false) : Edge::No; edge != Edge::No) {
            known = edge == Edge::Met;
            return known && (roams_ || settle(x, y, r));
        }
        return settle(x, y, r);
    }
    // (Beside the first picture's outline the search begins at its nearest place.)
    glm::vec2 start(x, y);
    const glm::vec2* const near = settle(start.x, start.y, r, &ground_->seen) ? &start : nullptr;
    const bool touched = touches(x, y, r, at, near);
    if (const Edge edge = now_ ? askEdge(x, y, r, at, touched) : Edge::No; edge != Edge::No) {
        known = edge == Edge::Met;
        return known && (roams_ || settle(x, y, r));
    }
    if (touched) {
        known = true;
        return roams_ || settle(x, y, r);
    }
    if (const float z = depthNow(x, y); z > kBackground) { // it came from where the picture couldn't see, or the outline has gone in: are there points on the line of sight?
        const glm::vec3 c = inMesh(x, y, z), way = glm::normalize(ortho_ ? -glm::vec3(back_[2]) : c - glm::vec3(back_[3]));
        const float reach = r * (ortho_ ? 1.0f : glm::distance(c, glm::vec3(back_[3]))) / f_;
        for (uint32_t i : ground_->near(c, reach, false)) {
            const glm::vec3 o = ground_->pos[i] - c;
            const float along = glm::dot(o, way);
            if (glm::dot(o, o) - along * along < 0.01f * reach * reach && std::abs(along) < 0.5f * reach) return true;
        }
    }
    struct Found {
        float x = 0.0f, y = 0.0f;
        glm::vec3 at{0.0f};
    } found;
    // (It looks round in a fixed order and takes the first it finds: y down, as in the window, or that is another place.)
    const bool any = pickNearCursor(x, -y, r, [&](float px, float down, Found& f) {
        const float py = -down;
        glm::vec3 p;
        if (!touches(px, py, r, p, near)) return false;
        f = {px, py, p};
        return true;
    }, found);
    if (!any) return false;
    x = found.x, y = found.y, at = found.at, known = true;
    return roams_ || settle(x, y, r); // (the picture's own outline stands where it stood)
}

float ScreenSculpt::depthNow(float x, float y) const {
    if (!(x >= 0.0f && y >= 0.0f && x < float(v_.width) && y < float(v_.height))) return kBackground;
    if (!roams_) return z_[size_t(int(y)) * size_t(v_.width) + size_t(int(x))];
    std::vector<float> one;
    surfaceAt(int(x), int(y), 1, 0, one);
    return one[0];
}

bool ScreenSculpt::allThere(const glm::vec3& center, float reach, float pixels) const {
    return ground_->thin == 1 || (ground_->each == 1 && covered(center, reach, pixels));
}

bool ScreenSculpt::covered(const glm::vec3& center, float reach, float pixels) const {
    const Ground& g = *ground_;
    if (!(g.denseBeside > 0.0f)) return glm::distance(center, g.denseAt) + reach <= g.denseRadius;
    return 1.5f * pixels <= g.denseBeside && (ortho_ || 3.0f * reach < -(v_.view * glm::vec4(center, 1.0f)).z); // (what is nearer than its middle shows wider)
}

size_t ScreenSculpt::groundBytes() const {
    if (!ground_) return 0;
    const Ground& g = *ground_;
    const auto of = [](const auto& v) { return v.capacity() * sizeof(v[0]); };
    return of(g.pos) + of(g.nrm) + of(g.first) + of(g.leans) + of(g.who) + of(g.weights) + of(g.notes) + of(g.edges) + of(g.list) + of(g.once) + of(g.seen) + of(g.past) + of(g.images) + of(g.twin) + of(g.others) + of(g.otherLeans);
}

size_t ScreenSculpt::pointsUnder(const Dab& d, const ScreenSculpt& of) const {
    float x = d.x, y = d.y;
    const float r = std::max(d.radius, 1.0f);
    if (!of.ground_ || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(r) || !settle(x, y, r)) return 0;
    const float at = z_[size_t(int(y)) * size_t(v_.width) + size_t(int(x))], reach = r * (ortho_ ? 1.0f : d0_ * std::exp(-at / f_)) / f_;
    const glm::vec3 center = inMesh(x, y, at);
    return size_t(std::count_if(of.ground_->pos.begin(), of.ground_->pos.end(), [&](const glm::vec3& p) { return glm::dot(p - center, p - center) < reach * reach; }));
}

bool ScreenSculpt::grounded(const Dab& d, size_t least) const {
    if (!ground_) return false;
    const Ground& g = *ground_;
    if (g.thin == 1) return true;
    float x = d.x, y = d.y;
    const float r = std::max(d.radius, 1.0f);
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(r) || !settle(x, y, r)) return true; // (no dab there)
    const float at = z_[size_t(int(y)) * size_t(v_.width) + size_t(int(x))], reach = r * (ortho_ ? 1.0f : d0_ * std::exp(-at / f_)) / f_;
    const glm::vec3 center = inMesh(x, y, at);
    if (allThere(center, reach, r)) return true;
    const auto under = [&](const glm::vec3& middle) {
        std::atomic<size_t> in{0}; // (up to a million of them: on all cores, and no further than it takes)
        poolFor(g.pos.size(), [&](size_t from, size_t to) {
            if (in.load(std::memory_order_relaxed) >= least) return;
            size_t near = 0;
            for (size_t i = from; i < to; ++i) {
                const glm::vec3 o = g.pos[i] - middle;
                near += glm::dot(o, o) < reach * reach;
            }
            in += near;
        }, 1 << 14);
        return in.load();
    };
    if (under(center) < least) return false;
    if (!g.twice) return true;
    const size_t there = under(g.copy.point(center));
    return there >= least || (there == 0 && covered(center, reach, r)); // (as many there as here would be, and none: the model has nothing on that side)
}

bool ScreenSculpt::askPicker(const Dab& asked, bool shown) {
    told_ = asked.touch, toldRadius_ = 0.0f;
    if (picker_ && !picker_->holds()) picker_.reset(), asking_ = {}, letGo_ = true, doubt(); // (the rest of the stroke from the picture)
    if (!picker_ || told_) return true;
    if (twice_) picker_->mirrored(copy_);
    Picked got;
    if (!picker_->pick(asked, shown, got)) return false;
    told_ = got.at, toldRadius_ = got.radius;
    return true;
}

bool ScreenSculpt::dab(const Dab& asked) {
    if (!run_.showing) asked_.push_back(asked), asked_.back().touch.reset(); // (done again it finds its place anew)
    auto since = std::chrono::steady_clock::now();
    const auto lap = [&](int part) {
        const auto now = std::chrono::steady_clock::now();
        dabParts_[run_.showing][part] += std::chrono::duration<double, std::milli>(now - since).count();
        since = now;
    };
    Dab d = asked;
    const int w = v_.width, h = v_.height;
    const float r = std::max(d.radius, 1.0f);
    if (!std::isfinite(d.x) || !std::isfinite(d.y) || !std::isfinite(d.strength) || !std::isfinite(r)) return false;
    if (roams_) return roamingDab(d);
    if (!askPicker(asked, run_.showing)) return false;
    glm::vec3 touched;
    bool known = false;
    const float full = std::isfinite(d.full) ? std::max(d.full, r) : r;
    if (!place(d.x, d.y, full, touched, known)) return false;
    const float at = z_[size_t(int(d.y)) * size_t(w) + size_t(int(d.x))];
    const Rule* rule = d.rule ? d.rule.get() : ruleOf(d.brush);
    const bool clay = !rule && d.brush == BrushType::Clay, standard = !rule && d.brush == BrushType::Standard;
    Laid l;
    l.held = d.rule, l.brush = d.brush, l.x = d.x, l.y = d.y, l.r = r, l.at = at, l.invR = 1.0f / r, l.focal = d.focal, l.share = d.share;
    // Standard is a plain ball, as on the mesh: all that lies in it moves, whichever sheet it is on. (Kept to the sheet under the pen, its hold
    // on what lies behind a rim changed from cell to cell: stairs on the mesh.) Clay fills up to a plane and needs to know which sheet.
    if (clay) l.sheet = sheetUnder(d.x, d.y, r, at, true);
    // The mean surface under the brush: how far it leans from the line of sight, and for Clay its height.
    // (Standard needs only the direction; the others weigh all of it by the brush's falloff, as on the mesh.)
    const float reach = standard ? r * 0.5f : r, inv = 1.0f / (reach * reach);
    const int step = std::max(1, int(reach / 12.0f)), count = int(reach / float(step)), cx = int(d.x), cy = int(d.y);
    const auto get = [&](int x, int y) { return z_[size_t(std::clamp(y, 0, h - 1)) * size_t(w) + size_t(std::clamp(x, 0, w - 1))]; };
    float sum = 0.0f, sz = 0.0f, gx = 0.0f, gy = 0.0f, mx = 0.0f, my = 0.0f;
    float xx = 0.0f, xy = 0.0f, yy = 0.0f, xz = 0.0f, yz = 0.0f;
    for (int j = -count; j <= count; ++j)
        for (int i = -count; i <= count; ++i) {
            const int px = cx + i * step, py = cy + j * step;
            if (px < 0 || py < 0 || px >= w || py >= h) continue;
            const float dx = float(px) + 0.5f - d.x, dy = float(py) + 0.5f - d.y, c = get(px, py); // (from the pen's exact place, not its pixel's)
            const float far = (dx * dx + dy * dy + (c - at) * (c - at)) * inv;
            float weight = standard ? 1.0f - far : far < 1.0f ? brushFalloff(std::sqrt(far), 1.0f, d.focal) : 0.0f;
            if (!(weight > 0.0f)) continue;
            if (l.sheet) weight *= l.sheet->share(dx, dy, c);
            const float jump = 4.0f * float(step);
            sum += weight, sz += weight * c;
            mx += weight * dx, my += weight * dy;
            xx += weight * dx * dx, xy += weight * dx * dy, yy += weight * dy * dy, xz += weight * dx * (c - at), yz += weight * dy * (c - at);
            gx += weight * slope(get(px - step, py), c, get(px + step, py), jump) / float(step);
            gy += weight * slope(get(px, py - step), c, get(px, py + step), jump) / float(step);
        }
    if (!(sum > 0.0f)) return false;
    l.sx = gx / sum, l.sy = gy / sum;
    glm::vec2 lean(l.sx, l.sy);
    if (!clay) {
        // The slopes leave the jumps in depth out, and of folds that lean the picture shows one side only: level ground under them would count as
        // a steep hillside, each dab lifting it up to 1 / kLeastFacing too far. The plane through the same pixels knows the jumps: the flatter one.
        const float ax = mx / sum, ay = my / sum, az = sz / sum - at;
        const float cxx = xx / sum - ax * ax, cxy = xy / sum - ax * ay, cyy = yy / sum - ay * ay, cxz = xz / sum - ax * az, cyz = yz / sum - ay * az;
        const float det = cxx * cyy - cxy * cxy;
        if (det > 1e-3f * cxx * cyy && det > 0.0f) {
            const float px = (cxz * cyy - cyz * cxy) / det, py = (cyz * cxx - cxz * cxy) / det;
            if (px * px + py * py < glm::dot(lean, lean)) lean = {px, py};
        }
    }
    const float strength = std::clamp(d.strength, 0.0f, 1.0f);
    l.sign = d.invert ? -1.0f : 1.0f;
    if (clay) l.at += l.sx * (d.x - std::floor(d.x) - 0.5f) + l.sy * (d.y - std::floor(d.y) - 0.5f); // (the pen is beside its pixel's middle: a ring per dab on a steep side)
    float z0 = (sz - l.sx * mx - l.sy * my) / sum;
    {
        // The same dab for the mesh. (Going toward the eye a point keeps its pixel, and beside the middle of a perspective view that way isn't
        // square to the picture: the ray leans by `ray`.)
        const glm::vec2 ray = ortho_ ? glm::vec2(0.0f) : glm::vec2((2.0f * d.x / float(w) - 1.0f + v_.proj[2][0]) / v_.proj[0][0], (2.0f * d.y / float(h) - 1.0f + v_.proj[2][1]) / v_.proj[1][1]);
        const glm::mat3 turn(back_);
        DabParams p;
        p.center = inMesh(d.x, d.y, l.at);
        p.viewDir = -glm::normalize(turn[2]);
        const float deep = known && byMesh_ ? toPicture(touched).z : l.at;
        p.radius = toldRadius_ > 0.0f ? toldRadius_ : r * (ortho_ ? 1.0f : d0_ * std::exp(-(std::abs(deep - l.at) > 0.02f * full ? deep : l.at) / f_)) / f_;
        p.strength = strength, p.invert = d.invert, p.focal = d.focal;
        p.strokeDelta = laid_.empty() ? glm::vec3(0.0f) : p.center - laid_.back().mesh.kernel.center;
        const glm::vec3 n = glm::normalize(turn * glm::vec3(-lean, 1.0f - glm::dot(lean, ray)));
        l.mesh = {PlaneKernel::forDab(d.brush, p, n, inMesh(d.x + mx / sum, d.y + my / sum, sz / sum)), d.share, rule, glm::normalize(turn[1])};
        l.mesh.ray = ortho_ ? p.viewDir : glm::normalize(p.center - glm::vec3(back_[3]));
        l.mesh.full = p.radius * full / r;
        lap(0);
        if (ground_) {
            // Too few of them: the picture's plane for now, and the mesh's for the whole stroke at lay(). None in the mesh either: no dab, as on the mesh.
            l.mesh.from = told_ ? OnMesh::From::Asked : known ? OnMesh::From::Pixel : OnMesh::From::Mean;
            const OnMesh seen = l.mesh;
            if (!known) touched = meanPlace(*ground_, l.mesh, !run_.showing);
            PickSmoother shown = steady_; // (a dab only shown reads it and doesn't feed it)
            if (!(toldRadius_ > 0.0f)) touched = steady(run_.showing ? shown : steady_, touched, l.mesh.full); // (else the picker has)
            const Under under = planeUnder(l.mesh, touched, r, run_.showing);
            if (under.on < kFew && !under.all) {
                l.mesh = seen;
                if (told_) l.mesh.kernel.center = touched; // (only the plane is the picture's: a place asked of the mesh stays, here and at the lay)
                if (!run_.showing) ++scarce_, doubt(); // (its plane leads the dabs after it, and another picture of the same mesh has another)
            } else if (under.on == 0) {
                return false;
            }
            if (!laid_.empty()) // (from where it touched before to where it touches now, not to where the picture shows it)
                if (const glm::vec3 way = l.mesh.kernel.center - laid_.back().mesh.kernel.center; glm::length(way) > 1e-12f) l.mesh.kernel.strokeDir = glm::normalize(way);
            if (rule) rule->onPlane(l.mesh, sampleUnder(l.mesh, touched, under, run_.showing));
            // ... and that plane in the picture, for the formulas there.
            const glm::vec3 m = glm::normalize(v_.view * glm::vec4(l.mesh.kernel.areaNormal, 0.0f)), mid = toPicture(l.mesh.kernel.areaCenter);
            lean = -glm::vec2(m) / std::max(m.z - glm::dot(glm::vec2(m), ray), kLeastFacing);
            l.sx = lean.x, l.sy = lean.y;
            z0 = mid.z - l.sx * (mid.x - d.x) - l.sy * (mid.y - d.y);
            if (clay) l.at = toPicture(l.mesh.kernel.center).z;
        }
    }
    const float facing = std::max(1.0f / std::sqrt(1.0f + glm::dot(lean, lean)), kLeastFacing);
    l.push = l.sign * strength * r * 0.06f / facing * d.share; // (as the Standard brush: PlaneKernel::offsetWith)
    // Clay (clayPlaneAt): a plane a little above the mean, never below the surface under the pen; the higher that is, the less
    // the dab pulls, so that it lifts its middle on a round form by what it does on a flat one.
    const float standoff = r * 0.05f * strength / facing;
    const float up = std::max(standoff, l.sign * (l.at - z0));
    l.base = z0 + l.sign * up;
    l.deepest = 0.35f * r;
    l.pull = clayPull(strength) * (up > 1e-6f ? standoff / up : 1.0f) * d.share;

    laid_.push_back(l);
    lap(1);
    if (picker_ && !run_.showing) {
        if (twice_) picker_->mirrored(copy_);
        picker_->laid(l.mesh);
    }
    if (ground_ && !run_.showing) { // (what is only shown hasn't happened)
        if (rule && rule->remembers && ground_->notes.empty()) ground_->notes.assign(ground_->pos.size(), 0.0f);
        if ((rule || clay) && ground_->first.empty()) ground_->first.assign(ground_->pos.size(), Point{}.from);
        moveGround(*ground_, l.mesh);
        ground_->past.push_back(l.mesh), ground_->images.emplace_back();
        if (d.rule) ground_->held.push_back(d.rule);
    }
    lap(2);
    if (clay && kept_.empty()) kept_.assign(z_.size(), 1.0f);
    // Another brush: its own formula at the place each pixel shows, and as far toward the eye as brings the surface out by the same (as push / facing).
    const bool other = !clay && !standard;
    const glm::vec3 eye(back_[3]), sight = l.mesh.ray, out = l.mesh.kernel.areaNormal;
    const float across = 1.0f / std::max(-glm::dot(sight, out), kLeastFacing);
    const bool leans = l.mesh.rule && l.mesh.rule->normals;
    if (l.mesh.rule && l.mesh.rule->remembers && notes_.empty()) notes_.assign(z_.size(), 0.0f);
    const auto otherAdd = [&](int x, int y, float z, float z0) {
        const float px = float(x) + 0.5f, py = float(y) + 0.5f;
        const glm::vec3 at3 = inMesh(px, py, z);
        float* note = notes_.empty() ? nullptr : &notes_[size_t(y) * size_t(w) + size_t(x)];
        Point p{at3, inMesh(px, py, z0), out, 1.0f, kNoPoint, note ? *note : 0.0f};
        if (leans) { // (as it was before the stroke: the rows beside this one are being moved)
            const auto first = [&](int i, int j) { return z0_[size_t(std::clamp(j, 0, h - 1)) * size_t(w) + size_t(std::clamp(i, 0, w - 1))]; };
            const glm::vec3 n = glm::mat3(back_) * glm::vec3(-slope(first(x - 1, y), z0, first(x + 1, y), 4.0f), -slope(first(x, y - 1), z0, first(x, y + 1), 4.0f), 1.0f);
            if (const float len = glm::length(n); len > 0.0f) p.normal = n / len;
        }
        glm::vec3 by;
        if (!l.mesh.offset(p, by)) return 0.0f;
        if (note) *note = p.note;
        const float way = glm::dot(by, out) * across;
        return ortho_ ? way * f_ : -f_ * std::log(std::max(1.0f - way / glm::distance(at3, eye), 0.01f));
    };
    const float wide = other && l.mesh.rule ? r * l.mesh.rule->reach : r; // pixels
    Rect box{std::max(0, int(std::floor(d.x - wide))), std::max(0, int(std::floor(d.y - wide))), std::min(w, int(std::ceil(d.x + wide)) + 1),
             std::min(h, int(std::ceil(d.y + wide)) + 1)};
    if (run_.showing) {
        run_.box = box;
        const auto keep = [&](const std::vector<float>& from, std::vector<float>& to) {
            to.clear();
            if (from.empty() || box.empty()) return;
            for (int y = box.y0; y < box.y1; ++y) to.insert(to.end(), from.begin() + ptrdiff_t(y) * w + box.x0, from.begin() + ptrdiff_t(y) * w + box.x1);
        };
        keep(z_, run_.z), keep(moved_, run_.moved), keep(shown_, run_.shown), keep(kept_, run_.kept), keep(notes_, run_.notes);
    }
    poolFor(size_t(box.y1 - box.y0), [&](size_t from, size_t to) {
        for (int y = box.y0 + int(from); y < box.y0 + int(to); ++y) {
            const float dy = float(y) + 0.5f - d.y, half = std::sqrt(std::max(0.0f, wide * wide - dy * dy));
            const int a = std::max(box.x0, int(std::floor(d.x - half))), b = std::min(box.x1, int(std::ceil(d.x + half)) + 1);
            float* z = &z_[size_t(y) * size_t(w)];
            const float* z0r = &z0_[size_t(y) * size_t(w)];
            float* m = &moved_[size_t(y) * size_t(w)];
            float* all = shown_.empty() ? nullptr : &shown_[size_t(y) * size_t(w)];
            const float* was = shown_.empty() ? nullptr : &before_[size_t(y) * size_t(w)];
            float* kept = clay ? &kept_[size_t(y) * size_t(w)] : nullptr;
            for (int x = a; x < b; ++x) {
                if (z[x] <= kBackground) continue;
                const float add = other ? otherAdd(x, y, z[x], z0r[x]) : l.add(float(x) + 0.5f - d.x, dy, z[x]);
                if (add == 0.0f) continue;
                if (kept)
                    if (const float gap = l.plane(float(x) + 0.5f - d.x, dy) - z[x]; gap * add > 0.0f) kept[x] *= 1.0f - std::min(add / gap, 1.0f);
                z[x] += add;
                m[x] = z[x] - z0r[x];
                if (all) all[x] = was[x] + m[x];
            }
        }
    }, 16);
    lap(3);
    changed_.add(box);
    ++dabs_;
    return true;
}

void ScreenSculpt::unshow() {
    const Rect box = std::exchange(run_.box, Rect{});
    if (box.empty()) return;
    const size_t w = size_t(v_.width), n = size_t(box.x1 - box.x0);
    const auto back = [&](std::vector<float>& to, const std::vector<float>& from) {
        for (size_t y = 0; y * n < from.size(); ++y) std::copy_n(from.begin() + ptrdiff_t(y * n), n, to.begin() + ptrdiff_t((size_t(box.y0) + y) * w + size_t(box.x0)));
    };
    back(z_, run_.z), back(moved_, run_.moved), back(shown_, run_.shown), back(kept_, run_.kept), back(notes_, run_.notes);
    changed_.add(box);
}

bool ScreenSculpt::pen(const Dab& to) {
    constexpr double kHair = 1e-3; // (five fifths are one)
    unshow();
    run_.waits = false;
    bool any = false;
    const double way = std::isfinite(to.share) ? std::clamp(double(to.share), 0.0, 64.0) : 0.0;
    const auto whole = [&](float t) {
        Dab d = to;
        d.x = glm::mix(run_.last.x, to.x, t), d.y = glm::mix(run_.last.y, to.y, t);
        d.radius = glm::mix(run_.last.radius, to.radius, t), d.strength = glm::mix(run_.last.strength, to.strength, t);
        d.share = 1.0f;
        any = dab(d) || any;
    };
    if (!run_.down) {
        run_.down = true, run_.last = to, run_.way = 0.0;
        whole(1.0f);
    } else {
        double next = 1.0 - run_.way; // on this piece of the way
        for (; way >= next - kHair && way > 0.0; next += 1.0) whole(way - next < kHair ? 1.0f : float(std::clamp(next / way, 0.0, 1.0)));
        run_.way = std::max(way - (next - 1.0), 0.0);
        run_.last = to;
    }
    if (run_.way > kHair) {
        run_.next = to, run_.next.share = float(std::min(run_.way, 1.0)), run_.waits = true;
    }
    if (!any && std::isfinite(to.x) && std::isfinite(to.y) && std::isfinite(to.radius)) { // (no whole dab yet)
        float x = to.x, y = to.y;
        any = settle(x, y, std::max(to.radius, 1.0f));
    }
    return any;
}

void ScreenSculpt::lift() {
    unshow();
    run_.down = run_.waits = run_.stamp = false, run_.way = 0.0;
}

ScreenSculpt::Rect ScreenSculpt::takeChanged() {
    if (!roams_ && !run_.held && std::exchange(run_.waits, false)) { // (once a frame, however often the pen reports)
        run_.showing = true;
        if (dab(run_.next)) laid_.pop_back(), --dabs_;
        run_.showing = false;
    }
    const Rect r = changed_;
    changed_ = {};
    return r;
}

ScreenSculpt::News ScreenSculpt::takeNews() {
    News n;
    for (; handed_ < laid_.size(); ++handed_) {
        n.dabs.push_back(laid_[handed_].mesh);
        if (laid_[handed_].held) n.held.push_back(laid_[handed_].held);
    }
    n.twice = twice_, n.copy = copy_, n.aside = aside_;
    for (int k = 0; k < 2; ++k) n.points[k] = reached_[k], reached_[k] = {};
    if (Laid l; roams_ && run_.waits && !run_.held && roamingDab(run_.next, &l)) {
        n.showing.push_back(l.mesh);
        if (l.held) n.held.push_back(l.held);
        n.aside = std::max(n.aside, asideWith(l.mesh));
        for (int k = 0; k < (twice_ ? 2 : 1); ++k)
            if (const Rect r = ballBox(k ? copy_.point(l.mesh.kernel.center) : l.mesh.kernel.center, l.mesh.reach()); !r.empty())
                n.over[k] = {r.x0 * stepOfGrid(), r.y0 * stepOfGrid(), std::min(r.x1 * stepOfGrid(), v_.width), std::min(r.y1 * stepOfGrid(), v_.height)};
    }
    return n;
}

} // namespace sf
