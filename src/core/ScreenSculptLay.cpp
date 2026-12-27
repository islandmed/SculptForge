// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A finished stroke on the picture, written onto the mesh: which points it moves and how far (ScreenSculpt::lay).
#include "core/ScreenSculpt.h"

#include "core/ThreadPool.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

namespace sf {

namespace {

constexpr float kTogether = 0.3f;  // dabs are taken as one up to this share of a whole one
constexpr size_t kSample = 4096;   // points a dab's plane is taken from, about
constexpr size_t kSamples = 1 << 18; // ... all of a stroke's, at most
constexpr size_t kPart = 1 << 14;
constexpr float kOff = 0.25f;      // radii the surface under the pen may lie before or behind what the picture shows

using OnMesh = ScreenSculpt::OnMesh;

// Which dabs reach a place: cells over the stroke's box, each with its dabs in order.
struct Cells {
    glm::vec3 from{0.0f}, to{0.0f};
    float inv = 1.0f;
    glm::ivec3 n{1};
    std::vector<uint32_t> first, at;

    Cells(const std::vector<OnMesh>& dabs, float wider) { // wider: of a dab's radius
        from = glm::vec3(1e30f), to = glm::vec3(-1e30f);
        float widest = 0.0f;
        for (const OnMesh& d : dabs) {
            const float reach = d.reach() * wider;
            from = glm::min(from, d.kernel.center - reach), to = glm::max(to, d.kernel.center + reach);
            widest = std::max(widest, reach);
        }
        const glm::vec3 box = to - from;
        const float cell = std::max({widest / 3.0f, std::max({box.x, box.y, box.z}) / 48.0f, 1e-20f});
        inv = 1.0f / cell;
        n = glm::ivec3(box * inv) + 1;
        std::vector<std::vector<uint32_t>> in(size_t(n.x) * size_t(n.y) * size_t(n.z));
        for (size_t k = 0; k < dabs.size(); ++k) {
            const PlaneKernel& d = dabs[k].kernel;
            const float reach = dabs[k].reach() * wider;
            const glm::ivec3 a = cell3(d.center - reach), b = cell3(d.center + reach);
            for (int z = a.z; z <= b.z; ++z)
                for (int y = a.y; y <= b.y; ++y)
                    for (int x = a.x; x <= b.x; ++x) {
                        const glm::vec3 c = from + glm::vec3(x, y, z) * cell, gap = d.center - glm::clamp(d.center, c, c + cell);
                        if (glm::dot(gap, gap) < reach * reach * 1.001f) in[index({x, y, z})].push_back(uint32_t(k)); // (a hair more: the cells' borders are rounded)
                    }
        }
        first.reserve(in.size() + 1);
        first.push_back(0);
        for (const auto& list : in) at.insert(at.end(), list.begin(), list.end()), first.push_back(uint32_t(at.size()));
    }
    glm::ivec3 cell3(const glm::vec3& p) const { return glm::clamp(glm::ivec3((p - from) * inv), glm::ivec3(0), n - 1); }
    size_t index(const glm::ivec3& c) const { return (size_t(c.z) * size_t(n.y) + size_t(c.y)) * size_t(n.x) + size_t(c.x); }
    // The cell of a point, or none where no dab reaches at first (only what a dab reaches moves, so then none ever does).
    bool start(const glm::vec3& p, size_t& cell) const {
        if (!(p.x >= from.x && p.y >= from.y && p.z >= from.z && p.x <= to.x && p.y <= to.y && p.z <= to.z)) return false;
        cell = index(cell3(p));
        return first[cell] < first[cell + 1];
    }
};

} // namespace

const ScreenSculpt::Rule* ScreenSculpt::ruleOf(BrushType brush) {
    switch (brush) {
    // (a brush with a formula of its own: case BrushType::X: return its Rule)
    default: return nullptr;
    }
}

bool ScreenSculpt::takes(BrushType brush) {
    switch (brush) {
    case BrushType::Standard: case BrushType::Clay: case BrushType::Flatten: case BrushType::Trim: case BrushType::Crease: case BrushType::Pinch: case BrushType::SharpCrease: return true;
    default: return ruleOf(brush) != nullptr;
    }
}

float ScreenSculpt::OnMesh::reach() const { return rule ? kernel.r * rule->reach : kernel.r; }

bool ScreenSculpt::OnMesh::offset(const glm::vec3& x, const glm::vec3& from, glm::vec3& by) const {
    const glm::vec3 o = x - kernel.center;
    const float far = glm::dot(o, o), most = reach();
    if (!(far < most * most)) return false;
    by = rule ? rule->offset(*this, x, from) : kernel.offsetWith(x, brushFalloff(std::sqrt(far), kernel.r, kernel.focal)) * share;
    return true;
}

std::vector<ScreenSculpt::OnMesh> ScreenSculpt::onMesh(const Mesh* mesh, Scratch* scratch) const {
    // A slow pen lays many small shares of a dab close together: they are taken as one.
    std::vector<OnMesh> dabs;
    for (size_t i = 0; i < laid_.size();) {
        const OnMesh& a = laid_[i].mesh;
        size_t end = i + 1;
        float share = a.share;
        if (laid_[i].brush == BrushType::Standard && !(scratch && scratch->apart)) // (the others go toward a plane or a height: their dabs don't add up)
            for (; end < laid_.size(); ++end) {
                const OnMesh& b = laid_[end].mesh;
                const glm::vec3 way = b.kernel.center - a.kernel.center;
                if (b.kernel.type != a.kernel.type || b.kernel.invert != a.kernel.invert || b.kernel.focal != a.kernel.focal || share + b.share > kTogether ||
                    std::abs(b.kernel.r - a.kernel.r) > 0.05f * a.kernel.r || glm::dot(way, way) > 0.01f * a.kernel.r * a.kernel.r)
                    break;
                share += b.share;
            }
        OnMesh one = a;
        if (end - i > 1) {
            float r = 0.0f, push = 0.0f, all = 0.0f;
            glm::vec3 center(0.0f), normal(0.0f), area(0.0f);
            for (size_t k = i; k < end; ++k) {
                const OnMesh& b = laid_[k].mesh;
                center += b.kernel.center * b.share, normal += b.kernel.areaNormal * b.share, area += b.kernel.areaCenter * b.share;
                r += b.kernel.r * b.share, push += b.kernel.s * b.share, all += b.share;
            }
            one.kernel.center = center / all, one.kernel.areaCenter = area / all, one.kernel.r = r / all, one.kernel.s = push / all, one.share = all;
            if (const float len = glm::length(normal); len > 1e-12f) one.kernel.areaNormal = normal / len;
        }
        dabs.push_back(one);
        i = end;
    }
    if (!mesh || !scratch || dabs.empty() || mesh->normals.size() != mesh->vertexCount()) return dabs;

    // Even among the points in reach, by their numbers alone, so it leans no way: as many as give the dab that reaches the fewest its share.
    const std::vector<uint32_t>& reached = scratch->reached;
    const auto scattered = [](uint32_t v, size_t one) { return one <= 1 || (uint64_t(v) * 0x9E3779B97F4A7C15ull >> 32) % one == 0; };
    std::vector<glm::vec3> pos, nrm, first; // first: before the stroke
    const auto take = [&](size_t one) {
        std::vector<std::vector<uint32_t>> parts((reached.size() + kPart - 1) / kPart);
        poolFor(reached.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i)
                if (scattered(reached[i], one)) parts[b / kPart].push_back(reached[i]);
        }, kPart);
        pos.clear(), nrm.clear();
        for (const auto& part : parts)
            for (uint32_t v : part) pos.push_back(mesh->positions[v]), nrm.push_back(mesh->normals[v]);
    };
    const size_t thin = std::max<size_t>(1, reached.size() / (4 * kSample));
    take(thin);
    std::vector<size_t> count(dabs.size(), 0);
    poolFor(dabs.size(), [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k)
            for (const glm::vec3& x : pos) count[k] += glm::distance(x, dabs[k].kernel.center) < dabs[k].reach();
    }, 8);
    size_t fewest = reached.size();
    for (size_t c : count) fewest = std::min(fewest, std::max<size_t>(c, 1) * thin);
    take(std::max<size_t>({1, fewest / kSample, reached.size() / kSamples}));
    if (dabs.front().rule) first = pos;

    // Dab after dab on the sample: the plane as the dabs before left it, then the dab.
    struct Sums {
        glm::dvec3 normal{0.0}, center{0.0};
        double weight = 0.0;
    };
    constexpr size_t kBlock = 1 << 13;
    std::vector<uint32_t> under;
    std::vector<Sums> parts((pos.size() + kBlock - 1) / kBlock);
    for (OnMesh& d : dabs) {
        PlaneKernel& k = d.kernel;
        {
            // Where the pen touches: the surface as the dabs before left it, on the pen's line of sight, near where the picture shows it. (A picture that
            // stands for several strokes moves away from the mesh little by little: there points go along the line of sight, here out of the surface.)
            constexpr float kBeside = 0.1f, kSheet = 0.2f; // radii
            float at = kOff * k.r;
            bool any = false;
            const auto beside = [&](const glm::vec3& x, float& along) { // 0: not there
                const glm::vec3 o = x - k.center;
                along = glm::dot(o, k.viewDir);
                return 1.0f - (glm::dot(o, o) - along * along) / (kBeside * kBeside * k.r * k.r);
            };
            under.clear();
            for (size_t i = 0; i < pos.size(); ++i) {
                float along;
                if (!(beside(pos[i], along) > 0.0f) || std::abs(along) > 2.0f * kOff * k.r) continue;
                under.push_back(uint32_t(i));
                if (!any || std::abs(along) < std::abs(at)) at = along, any = true;
            }
            glm::vec3 middle(0.0f), normal(0.0f);
            float all = 0.0f;
            for (uint32_t i : under) {
                float along;
                const float w = beside(pos[i], along);
                if (std::abs(along - at) < kSheet * k.r) middle += pos[i] * w, normal += nrm[i] * w, all += w;
            }
            if (const float len = glm::length(normal); all > 0.0f && len > 0.0f)
                if (const float across = glm::dot(normal / len, k.viewDir); std::abs(across) > 0.2f)
                    k.center += k.viewDir * std::clamp(glm::dot(middle / all - k.center, normal / len) / across, -kOff * k.r, kOff * k.r);
        }
        poolFor(pos.size(), [&](size_t b, size_t e) {
            Sums& s = parts[b / kBlock] = {};
            for (size_t i = b; i < e; ++i) {
                const glm::vec3 o = pos[i] - k.center;
                const float far = glm::dot(o, o);
                if (!(far < k.r * k.r)) continue;
                const float w = brushFalloff(std::sqrt(far), k.r, k.focal);
                s.normal += glm::dvec3(nrm[i] * w), s.center += glm::dvec3(pos[i] * w), s.weight += double(w);
            }
        }, kBlock);
        Sums all;
        for (const Sums& s : parts) all.normal += s.normal, all.center += s.center, all.weight += s.weight;
        if (!(all.weight > 0.0)) continue; // (nothing of the sample there: what the picture showed)
        PlaneKernel::frameFromSums(all.normal, all.center, all.weight, k.viewDir, k.areaNormal, k.areaCenter);
        const float kexp = std::exp2(2.0f * std::clamp(k.focal, -1.0f, 1.0f));
        poolFor(pos.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) {
                glm::vec3 by, t1, t2;
                if (d.rule) {
                    if (!d.offset(pos[i], first[i], by)) continue;
                    PlaneKernel::tangents(nrm[i], t1, t2);
                    const float step = 0.01f * k.r;
                    const auto carried = [&](const glm::vec3& t) { // (the move a little further on, against the move here)
                        glm::vec3 there;
                        if (!d.offset(pos[i] + t * step, first[i] + t * step, there)) there = glm::vec3(0.0f);
                        return t + (there - by) / step;
                    };
                    nrm[i] = PlaneKernel::carriedNormal(carried(t1), carried(t2), nrm[i]);
                    pos[i] += by;
                    continue;
                }
                if (!k.reaches(pos[i])) continue;
                PlaneKernel::tangents(nrm[i], t1, t2);
                const glm::vec3 a = t1, c = t2;
                if (!k.offsetAndCarry(pos[i], kexp, by, t1, t2)) continue;
                nrm[i] = PlaneKernel::carriedNormal(a + (t1 - a) * d.share, c + (t2 - c) * d.share, nrm[i]); // (a share of the dab: of its slope too)
                pos[i] += by * d.share;
            }
        }, kBlock);
    }
    return dabs;
}

void ScreenSculpt::lay(const Mesh& mesh, Scratch& scratch, std::vector<uint32_t>& points, std::vector<glm::vec3>& moves) {
    points.clear();
    moves.clear();
    layLog_.clear();
    beyond_ = 0;
    if (laid_.empty()) return;
    const std::vector<glm::vec3>& positions = mesh.positions;
    const auto t0 = std::chrono::steady_clock::now();
    std::vector<OnMesh> dabs = onMesh(nullptr, nullptr);
    const Cells wide(dabs, 1.0f + kOff);
    // What a dab can reach at all. (The brush is a ball around what it touches, seen or not, inside the view or beyond it: as on the mesh.)
    {
        std::vector<std::vector<uint32_t>> parts((positions.size() + kPart - 1) / kPart);
        poolFor(positions.size(), [&](size_t from, size_t to) {
            size_t cell = 0;
            for (size_t i = from; i < to; ++i)
                if (wide.start(positions[i], cell)) parts[from / kPart].push_back(uint32_t(i));
        }, kPart);
        size_t total = 0;
        for (const auto& p : parts) total += p.size();
        scratch.reached.clear();
        scratch.reached.reserve(total);
        for (const auto& p : parts) scratch.reached.insert(scratch.reached.end(), p.begin(), p.end());
    }
    const std::vector<uint32_t>& reached = scratch.reached;
    const auto t1 = std::chrono::steady_clock::now();
    dabs = onMesh(&mesh, &scratch);
    const Cells cells(dabs, 1.0f);
    const auto t2 = std::chrono::steady_clock::now();
    struct Part {
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        size_t beyond = 0;
    };
    std::vector<Part> parts((reached.size() + kPart - 1) / kPart);
    poolFor(reached.size(), [&](size_t from, size_t to) {
        Part& out = parts[from / kPart];
        for (size_t i = from; i < to; ++i) {
            const glm::vec3 p = positions[reached[i]];
            size_t cell = cells.index(cells.cell3(p));
            glm::vec3 x = p, by;
            for (uint32_t a = cells.first[cell]; a < cells.first[cell + 1]; ++a) {
                const uint32_t k = cells.at[a];
                if (!dabs[k].offset(x, p, by)) continue;
                x += by;
                if (const size_t now = cells.index(cells.cell3(x)); now != cell) { // (it wandered: the dabs after this one that reach the next cell)
                    cell = now;
                    a = uint32_t(std::upper_bound(cells.at.begin() + cells.first[cell], cells.at.begin() + cells.first[cell + 1], k) - cells.at.begin()) - 1;
                }
            }
            const glm::vec3 move = x - p;
            if (move == glm::vec3(0.0f)) continue;
            if (!std::isfinite(move.x + move.y + move.z)) {
                ++out.beyond;
                continue;
            }
            out.points.push_back(reached[i]);
            out.moves.push_back(move);
        }
    }, kPart);
    size_t total = 0;
    for (const Part& p : parts) total += p.points.size(), beyond_ += p.beyond;
    points.reserve(total);
    moves.reserve(total);
    for (Part& p : parts) {
        points.insert(points.end(), p.points.begin(), p.points.end()), moves.insert(moves.end(), p.moves.begin(), p.moves.end());
        p = {}; // (its memory at once: on a heavy mesh the two together are hundreds of megabytes)
    }
    const auto t3 = std::chrono::steady_clock::now();
    const auto ms = [](auto a, auto b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
    char text[192];
    std::snprintf(text, sizeof text, "%zu dabs as %zu, %zu points in reach %.1f, planes %.1f, moves %.1f", laid_.size(), dabs.size(), reached.size(), ms(t0, t1), ms(t1, t2), ms(t2, t3));
    layLog_ = text;
    if (beyond_) layLog_ += ", WRONG: " + std::to_string(beyond_) + " points with no number for a way";
}

} // namespace sf
