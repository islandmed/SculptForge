// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The cavity terms that go to the graphics card with a stroke (Sculptor::strokeCurvature) are the mesh's own for every point the stroke marked, however it
// moved them: by dabs, laid at the lift (moveVertices, layElastic) or as a grab. An older stroke's stood there: after an undo its shading came back
// under the next stroke that was laid, and a smaller model's list is not one for this model.
#include "TestHarness.h"
#include "core/Commands.h"
#include "core/ElasticPath.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace sf;

namespace {

struct Terms {
    size_t marked = 0, off = 0;
    float most = 0.0f;
};

Terms termsOff(const Document& d) {
    Terms t;
    const float* c = d.sculptor.strokeCurvature();
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        if (!d.mesh.vertexDirty(v)) continue;
        ++t.marked;
        const float by = c ? std::abs(c[v] - d.mesh.curvatureAt(v)) : 0.0f; // (no list: the renderer works them out)
        if (!(by <= 1e-6f)) ++t.off;
        t.most = std::max(t.most, by);
    }
    return t;
}

} // namespace

TEST(a_laid_stroke_after_an_undo_sends_its_own_cavity_terms) {
    for (const std::string row : {"dabs", "laid", "grab", "dabs, symmetry", "laid, symmetry", "grab, symmetry",
                                  "dabs, a smaller model before", "laid, a smaller model before", "grab, a smaller model before"}) {
        const std::string by = row.substr(0, 4);
        const bool twice = row.find("symmetry") != std::string::npos, other = row.find("smaller") != std::string::npos;
        const Symmetry sym{twice, false, false}; // (across X: both sides go through the same lay)
        Document d = makeDoc(makeIcosphere(other ? 4 : 5));
        const std::vector<glm::vec3> whole = d.mesh.positions;
        DabParams p;
        p.center = glm::vec3(0.1f, 0, std::sqrt(0.99f));
        p.radius = 0.3f;
        p.strength = 1.0f;
        d.sculptor.beginStroke(d.mesh, "Inflate");
        for (int i = 0; i < 3; ++i) d.sculptor.dab(d.mesh, d.bvh, BrushType::Inflate, p, sym);
        CHECK(d.sculptor.strokeCurvature());
        const UndoRecord r = d.sculptor.endStroke();
        CHECK(!r.empty());
        if (other) d.mesh = makeIcosphere(6), d.bvh.build(d.mesh);
        else d.mesh.positions = whole, d.mesh.recomputeAllNormals(), d.bvh.refitAll(d.mesh); // (undone)
        d.mesh.clearDirty();

        CHECK(d.sculptor.beginStroke(d.mesh, "Next"));
        p.center = glm::vec3(0.4f, 0, std::sqrt(0.84f));
        if (by == "dabs") {
            d.sculptor.dab(d.mesh, d.bvh, BrushType::Standard, p, sym);
        } else if (by == "laid") {
            std::vector<uint32_t> points;
            std::vector<glm::vec3> moves;
            for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
                glm::vec3 x = d.mesh.positions[v];
                if (twice) x.x = std::abs(x.x);
                if (const float at = glm::distance(x, p.center); at < p.radius) points.push_back(v), moves.push_back(d.mesh.normals[v] * 0.02f * (1.0f - at / p.radius));
            }
            d.sculptor.moveVertices(d.mesh, d.bvh, points, moves);
        } else {
            d.sculptor.beginGrab(d.mesh, d.bvh, p, sym);
            d.sculptor.grabMove(d.mesh, glm::vec3(0.0f, 0.05f, 0.05f));
            d.sculptor.grabFinish(d.mesh, d.bvh);
        }
        const Terms t = termsOff(d);
        std::printf("  %s: %zu points marked, %zu with another cavity term than the mesh's, at most %.4f\n", row.c_str(), t.marked, t.off, double(t.most));
        CHECK(t.marked > 100);
        CHECK(t.off == 0);
        if (twice) { // (the image's points are among them)
            size_t left = 0;
            for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) left += d.mesh.vertexDirty(v) && d.mesh.positions[v].x < -0.2f;
            CHECK(left > 100);
        }
        d.sculptor.endStroke();
    }
}

TEST(invariant_what_was_sculpted_before_never_changes_a_laid_stroke) {
    // On a dense ball: Cloth, laid points and a grab leave the same surface to the bit whether or not a smaller model was sculpted before, move nothing
    // far from the brush, keep every normal of length one, keep both sides of a symmetric stroke alike, and send the mesh's own cavity terms.
    for (const std::string by : {"cloth", "laid", "grab"}) {
        std::vector<glm::vec3> first;
        for (const bool before : {false, true}) {
            Document d = makeDoc(makeIcosphere(before ? 4 : 6));
            const Symmetry x{true, false, false};
            DabParams p;
            p.center = glm::vec3(0.4f, 0.0f, std::sqrt(0.84f));
            p.radius = 0.25f;
            p.strength = 0.8f;
            if (before) {
                d.sculptor.beginStroke(d.mesh, "Small");
                d.sculptor.dab(d.mesh, d.bvh, BrushType::Standard, p, x);
                d.sculptor.endStroke();
                d.mesh = makeIcosphere(6), d.bvh.build(d.mesh);
            }
            d.mesh.clearDirty();
            const std::vector<glm::vec3> start = d.mesh.positions;
            CHECK(d.sculptor.beginStroke(d.mesh, "Next"));
            if (by == "cloth") {
                p.strokeDelta = glm::vec3(0.0f, 0.05f, 0.0f);
                for (int i = 0; i < 3; ++i) d.sculptor.dab(d.mesh, d.bvh, BrushType::Cloth, p, x), p.center.y += 0.05f;
            } else if (by == "laid") {
                std::vector<uint32_t> points;
                std::vector<glm::vec3> moves;
                for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v)
                    if (const float at = glm::distance(glm::vec3(std::abs(start[v].x), start[v].y, start[v].z), p.center); at < p.radius)
                        points.push_back(v), moves.push_back(d.mesh.normals[v] * 0.02f * (1.0f - at / p.radius));
                d.sculptor.moveVertices(d.mesh, d.bvh, points, moves);
            } else {
                d.sculptor.beginGrab(d.mesh, d.bvh, p, x);
                d.sculptor.grab(d.mesh, d.bvh, glm::vec3(0.0f, 0.05f, 0.05f));
            }
            const Terms t = termsOff(d);
            size_t moved = 0, far = 0, left = 0, right = 0, bent = 0;
            for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
                bent += std::abs(glm::length(d.mesh.normals[v]) - 1.0f) > 1e-3f;
                if (d.mesh.positions[v] == start[v]) continue;
                ++moved, ++(start[v].x < 0.0f ? left : right);
                far += glm::distance(glm::vec3(std::abs(start[v].x), start[v].y, start[v].z), glm::vec3(0.4f, 0.0f, std::sqrt(0.84f))) > 4.0f * p.radius;
            }
            std::printf("  %s, %s: %zu points moved (%zu left, %zu right), %zu far away, %zu terms off\n", by.c_str(), before ? "a smaller model before" : "alone", moved, left, right,
                        far, t.off);
            CHECK(moved > 100 && far == 0 && bent == 0);
            CHECK(std::max(left, right) - std::min(left, right) <= std::max(left, right) / 50);
            CHECK(t.marked > 100 && t.off == 0);
            if (before) CHECK(d.mesh.positions == first);
            else first = d.mesh.positions;
            d.sculptor.endStroke();
        }
    }
}

TEST(an_elastic_drag_laid_at_the_lift_sends_its_own_cavity_terms) {
    // After dabs that were undone, and after dabs on another model with fewer points (its list is too short for this one: dark faces at random).
    struct Row {
        const char* name;
        KelvinletKind kind;
        bool twice, other;
    };
    for (const Row& row : {Row{"grab", KelvinletKind::Grab, false, false}, Row{"twist, symmetry", KelvinletKind::Twist, true, false}, Row{"scale", KelvinletKind::Scale, false, false},
                           Row{"grab, another model before", KelvinletKind::Grab, false, true}, Row{"twist, symmetry, another model before", KelvinletKind::Twist, true, true}}) {
        const Symmetry sym{row.twice, false, false};
        Document d = makeDoc(makeIcosphere(row.other ? 4 : 5));
        const std::vector<glm::vec3> whole = d.mesh.positions;
        DabParams p;
        p.center = glm::vec3(0.1f, 0, std::sqrt(0.99f));
        p.radius = 0.3f;
        p.strength = 1.0f;
        d.sculptor.beginStroke(d.mesh, "Inflate");
        for (int i = 0; i < 3; ++i) d.sculptor.dab(d.mesh, d.bvh, BrushType::Inflate, p, sym);
        CHECK(d.sculptor.strokeCurvature());
        d.sculptor.endStroke();
        if (row.other) d.mesh = makeIcosphere(6), d.bvh.build(d.mesh);
        else d.mesh.positions = whole, d.mesh.recomputeAllNormals(), d.bvh.refitAll(d.mesh); // (undone)
        d.mesh.clearDirty();

        CHECK(d.sculptor.beginStroke(d.mesh, "Elastic"));
        const glm::vec3 press(0.4f, 0.0f, std::sqrt(0.84f));
        ElasticPath path;
        path.begin(row.kind, press, 0.4f, press, KelvinletSettings{});
        if (row.kind == KelvinletKind::Grab) path.dragTo(press + glm::vec3(0.0f, 0.2f, 0.1f), 1.0f);
        else path.turnBy(row.kind == KelvinletKind::Twist ? 1.0f : 0.5f);
        CHECK(d.sculptor.layElastic(d.mesh, d.bvh, path, KelvinletStep{}, sym));
        const Terms t = termsOff(d);
        std::printf("  elastic %s: %zu points marked, %zu with another cavity term than the mesh's, at most %.4f\n", row.name, t.marked, t.off, double(t.most));
        CHECK(t.marked > 100);
        CHECK(t.off == 0);
        d.sculptor.endStroke();
    }
}
