// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Head from face (core/FaceFit.h). The promises, on synthetic heads only (no real faces):
// - the embedded landmark table parses, every point lands on a Head/eye/teeth/tongue vertex, the front-face points
//   sit on the face side of the head;
// - perfect points from 3 views give back the head they came from (face skin within 0.3 mm), far better than the
//   average head; one view is worse than three but still better than the average;
// - noisy points with gross outliers (a sure but wrong point) stay close (Huber): a 2% outlier rate moves the face
//   by under 0.5 mm extra;
// - the fit is unchanged by where the face is in the picture and how far away (pose absorbs it);
// - live: with the shape fixed, the expression follows a new frame from a warm start in 2 steps;
// - bad input (no views, wrong point count, no points, NaN points, no camera) is refused or skipped, never a crash;
// - a damaged table is refused.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/FaceFit.h"
#include "core/GnmHead.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using namespace sf;

namespace {

const GnmHeadModel& model() { return *gnmHeadModel(); }
const FaceLandmarkTable& table() { return *faceLandmarkTable(); }

// A head looking at a camera from `yawDeg` (turned about the neck), 40 cm away, in a 1080 x 1440 picture.
FacePose poseAt(double yawDeg, glm::vec3 shift = glm::vec3(0.0f), float dist = 40.0f) {
    const float a = float(yawDeg * M_PI / 180.0);
    const glm::mat3 toCam(glm::vec3(1, 0, 0), glm::vec3(0, -1, 0), glm::vec3(0, 0, -1)); // columns
    const glm::mat3 yaw(glm::vec3(std::cos(a), 0, -std::sin(a)), glm::vec3(0, 1, 0), glm::vec3(std::sin(a), 0, std::cos(a)));
    FacePose p;
    p.rotation = toCam * yaw;
    const glm::vec3 headCentre(0.0f, 20.0f, 2.0f); // roughly mid-face, model cm
    p.translation = glm::vec3(0.0f, 0.0f, dist) + shift - p.rotation * headCentre;
    return p;
}

GnmHeadParams randomHead(uint32_t seed, float exprSpread = 0.15f) {
    std::mt19937 rng(seed);
    std::normal_distribution<float> N(0.0f, 1.0f);
    GnmHeadParams p;
    p.identity.resize(model().identity.size());
    for (float& x : p.identity) x = std::clamp(0.8f * N(rng), -2.0f, 2.0f);
    p.expression.resize(model().expression.size());
    for (float& x : p.expression) x = std::clamp(exprSpread * N(rng), -2.0f, 2.0f);
    return p;
}

FaceLandmarkView view(const GnmHeadParams& head, const FacePose& pose, float noise = 0.0f, float outliers = 0.0f,
                      uint32_t seed = 1) {
    FaceLandmarkView v;
    v.camera = defaultFaceCamera(1080, 1440);
    projectFaceLandmarks(model(), table(), head, pose, v.camera, FaceLandmarkModel::Small, v.points);
    std::mt19937 rng(seed);
    std::normal_distribution<float> N(0.0f, 1.0f);
    std::uniform_real_distribution<float> U(0.0f, 1.0f);
    v.sigma.assign(v.points.size(), 1.0f);
    for (glm::vec2& p : v.points) {
        if (noise > 0) p += noise * glm::vec2(N(rng), N(rng));
        if (outliers > 0 && U(rng) < outliers) p += 25.0f * glm::vec2(N(rng), N(rng));
    }
    if (noise > 0)
        for (float& s : v.sigma) s = noise;
    return v;
}

// RMS over the front-face skin, mm, after removing the offset (scale and position are what the pose absorbs).
double faceError(const GnmHeadParams& a, const GnmHeadParams& b) {
    std::vector<glm::vec3> va, vb;
    evaluateGnmHead(model(), a, va);
    evaluateGnmHead(model(), b, vb);
    // Front of the Head Part: z above the head's middle and between the ears.
    const GnmHeadPart& head = model().parts[0];
    std::vector<uint32_t> idx;
    for (uint32_t i = head.firstVertex; i < head.firstVertex + head.vertexCount; ++i)
        if (va[i].z > 4.0f && va[i].y > 12.0f && std::fabs(va[i].x) < 6.5f) idx.push_back(i);
    glm::dvec3 ca(0), cb(0);
    for (uint32_t i : idx) ca += glm::dvec3(va[i]), cb += glm::dvec3(vb[i]);
    ca /= double(idx.size()), cb /= double(idx.size());
    double s = 0;
    for (uint32_t i : idx) {
        const glm::dvec3 d = (glm::dvec3(va[i]) - ca) - (glm::dvec3(vb[i]) - cb);
        s += glm::dot(d, d);
    }
    return std::sqrt(s / double(idx.size())) * 10.0;
}

GnmHeadParams average() {
    GnmHeadParams p;
    p.identity.assign(model().identity.size(), 0.0f);
    p.expression.assign(model().expression.size(), 0.0f);
    return p;
}

} // namespace

TEST(head_from_face_table_parses_and_lands_on_the_head) {
    std::string err;
    const FaceLandmarkTable* t = faceLandmarkTable(&err);
    CHECK(t != nullptr);
    if (!t) {
        std::printf("  %s\n", err.c_str());
        return;
    }
    CHECK(t->points.size() == size_t(kFaceLandmarkCount));
    int front = 0, frontForward = 0, eyes = 0;
    for (const auto& p : t->points) {
        CHECK(p.vertex < model().vertexCount());
        if (p.flags & FaceLandmarkTable::FrontFace) {
            ++front;
            frontForward += model().templatePositions[p.vertex].z > 0.0f;
        }
        eyes += (p.flags & FaceLandmarkTable::Eyeball) != 0;
        for (int m = 0; m < 2; ++m) CHECK(glm::length(p.offset[m]) < 3.0f && p.sigmaScale[m] > 0.1f);
    }
    CHECK(front > 300);
    CHECK(frontForward == front); // the face mask is on the face side
    CHECK(eyes == 16);
}

TEST(head_from_face_perfect_points_give_back_the_head) {
    const GnmHeadParams truth = randomHead(7);
    std::vector<FaceLandmarkView> views = {view(truth, poseAt(-30)), view(truth, poseAt(0)), view(truth, poseAt(30))};
    FaceFitResult r;
    std::string err;
    FaceFitOptions o;
    o.priorExpression = 4.0f; // the truth has an expression; don't hold it back
    CHECK(fitGnmHeadToLandmarks(model(), table(), views, o, r, err));
    const double eFit = faceError(r.params, truth), eMean = faceError(average(), truth);
    std::printf("  3 views perfect: %.3f mm (average head %.3f mm), rms %.3f px, %d its\n", eFit, eMean, r.rmsPixels,
                r.iterations);
    CHECK(eFit < 0.3);
    CHECK(eFit < 0.15 * eMean);
    CHECK(r.poses.size() == 3);
    CHECK(r.rmsPixels < 0.5f);

    FaceFitResult one;
    CHECK(fitGnmHeadToLandmarks(model(), table(), {views[1]}, o, one, err));
    const double eOne = faceError(one.params, truth);
    std::printf("  1 view perfect: %.3f mm\n", eOne);
    CHECK(eOne < 0.6 * eMean);
}

TEST(head_from_face_noise_and_outliers_stay_close) {
    double sumClean = 0, sumOut = 0, sumMean = 0;
    for (uint32_t seed = 1; seed <= 3; ++seed) {
        const GnmHeadParams truth = randomHead(100 + seed);
        std::vector<FaceLandmarkView> clean, dirty;
        int k = 0;
        for (double y : {-30.0, 0.0, 30.0}) {
            clean.push_back(view(truth, poseAt(y), 2.0f, 0.0f, seed * 10 + k));
            dirty.push_back(view(truth, poseAt(y), 2.0f, 0.02f, seed * 10 + k));
            ++k;
        }
        FaceFitResult a, b;
        std::string err;
        CHECK(fitGnmHeadToLandmarks(model(), table(), clean, {}, a, err));
        CHECK(fitGnmHeadToLandmarks(model(), table(), dirty, {}, b, err));
        sumClean += faceError(a.params, truth), sumOut += faceError(b.params, truth);
        sumMean += faceError(average(), truth);
    }
    std::printf("  2 px noise: %.3f mm, + 2%% outliers: %.3f mm, average head %.3f mm\n", sumClean / 3, sumOut / 3,
                sumMean / 3);
    CHECK(sumClean / 3 < 0.5 * sumMean / 3);
    CHECK(sumOut / 3 < sumClean / 3 + 0.5);
}

// Many outliers: the robust cost (Huber, consistent with its gradient) keeps the fit near the clean one.
TEST(head_from_face_heavy_outliers) {
    const GnmHeadParams truth = randomHead(131);
    std::vector<FaceLandmarkView> dirty;
    uint32_t k = 0;
    for (double y : {-30.0, 0.0, 30.0}) dirty.push_back(view(truth, poseAt(y), 1.0f, 0.15f, 700 + k++));
    FaceFitResult r;
    std::string err;
    CHECK(fitGnmHeadToLandmarks(model(), table(), dirty, {}, r, err));
    const double e = faceError(r.params, truth), m = faceError(average(), truth);
    std::printf("  15%% outliers: %.3f mm, average head %.3f mm\n", e, m);
    CHECK(e < 0.35 * m);
    // Options that would break the solver are refused.
    FaceFitOptions o;
    o.huber = 0.0f;
    CHECK(!fitGnmHeadToLandmarks(model(), table(), dirty, o, r, err));
    o = {};
    o.priorIdentity = -1.0f;
    CHECK(!fitGnmHeadToLandmarks(model(), table(), dirty, o, r, err));
    // A focal fit stays within its bounds.
    o = {};
    o.fitFocal = true;
    CHECK(fitGnmHeadToLandmarks(model(), table(), dirty, o, r, err));
    CHECK(r.focalScale >= 0.25f && r.focalScale <= 4.0f);
}

TEST(head_from_face_placement_does_not_change_the_shape) {
    const GnmHeadParams truth = randomHead(21);
    FaceFitResult a, b;
    std::string err;
    CHECK(fitGnmHeadToLandmarks(model(), table(), {view(truth, poseAt(0)), view(truth, poseAt(25))}, {}, a, err));
    CHECK(fitGnmHeadToLandmarks(model(), table(),
                                {view(truth, poseAt(0, glm::vec3(6, -4, 0), 55.0f)),
                                 view(truth, poseAt(25, glm::vec3(-5, 3, 0), 32.0f))},
                                {}, b, err));
    const double d = faceError(a.params, b.params);
    std::printf("  moved and nearer/further: %.3f mm apart\n", d);
    CHECK(d < 0.2);
}

TEST(head_from_face_live_expression_follows) {
    const GnmHeadParams neutral = randomHead(33, 0.0f);
    GnmHeadParams smile = neutral;
    const GnmHeadModel::Preset* p = findGnmPreset(model(), "Smile");
    CHECK(p != nullptr);
    if (!p) return;
    smile.expression = p->expression;
    for (float& x : smile.expression) x *= 0.6f;
    FacePose pose = poseAt(0);
    std::vector<float> expr(model().expression.size(), 0.0f);
    FaceFitOptions o;
    o.priorExpression = 1.0f;
    CHECK(fitGnmHeadExpressionFrame(model(), table(), view(smile, poseAt(5)), neutral.identity, o, pose, expr, 2));
    GnmHeadParams got = neutral;
    got.expression = expr;
    const double e = faceError(got, smile), e0 = faceError(neutral, smile);
    std::printf("  live, 2 steps: %.3f mm (no expression %.3f mm)\n", e, e0);
    CHECK(e < 0.35 * e0);
}

TEST(head_from_face_refuses_bad_input) {
    FaceFitResult r;
    std::string err;
    CHECK(!fitGnmHeadToLandmarks(model(), table(), {}, {}, r, err));
    FaceLandmarkView v = view(randomHead(5), poseAt(0));
    FaceLandmarkView shortV = v;
    shortV.points.resize(100);
    CHECK(!fitGnmHeadToLandmarks(model(), table(), {shortV}, {}, r, err));
    FaceLandmarkView none = v;
    for (float& s : none.sigma) s = 0.0f;
    CHECK(!fitGnmHeadToLandmarks(model(), table(), {none}, {}, r, err));
    FaceLandmarkView noCam = v;
    noCam.camera.focal = 0.0f;
    CHECK(!fitGnmHeadToLandmarks(model(), table(), {noCam}, {}, r, err));
    // NaN points and a view with nothing seen next to a good one: skipped, the fit still works.
    FaceLandmarkView holes = v;
    for (size_t i = 0; i < holes.points.size(); i += 3) holes.points[i] = glm::vec2(NAN, NAN);
    CHECK(fitGnmHeadToLandmarks(model(), table(), {holes, none}, {}, r, err));
    CHECK(r.poses.size() == 2);
    CHECK(std::isfinite(r.rmsPixels));
    for (float x : r.params.identity) CHECK(std::isfinite(x) && std::fabs(x) <= kGnmParamLimit);
    // Live with nothing seen: refused, nothing changed.
    FacePose pose = poseAt(0);
    std::vector<float> expr(32, 0.25f);
    CHECK(!fitGnmHeadExpressionFrame(model(), table(), none, {}, {}, pose, expr));
    CHECK(expr.size() == 32 && expr[0] == 0.25f);
}

TEST(head_from_face_damaged_table_is_refused) {
    FaceLandmarkTable t;
    std::string err;
    const std::string good = "0\t0\t5\t1\t0\t0\t0\t1\t0\t0\t0\t1\n";
    CHECK(!parseFaceLandmarkTable(good.data(), good.size(), model(), t, err)); // 1 row, not 729
    const char* bad[] = {"0\t9\t5\t1\t0\t0\t0\t1\t0\t0\t0\t1\n",          // no such Part
                         "0\t0\t99999999\t1\t0\t0\t0\t1\t0\t0\t0\t1\n",   // past the Part
                         "0\t0\t5\t1\tnan\t0\t0\t1\t0\t0\t0\t1\n",        // not a number
                         "0\t0\t5\t1\t0\t0\t0\t0\t0\t0\t0\t1\n",          // sigma scale 0
                         "800\t0\t5\t1\t0\t0\t0\t1\t0\t0\t0\t1\n",        // no such landmark
                         "0\t0\t5\t1\t0\t0\n",                            // short row
                         "0\t0\t4294967301\t1\t0\t0\t0\t1\t0\t0\t0\t1\n",  // wraps to 5 in 32 bits
                         "0\t0\t5\t1\t0\t0\t0\t1\t0\t0\t0\t1\t7\n"};      // a 13th column
    for (const char* b : bad) {
        err.clear();
        CHECK(!parseFaceLandmarkTable(b, std::strlen(b), model(), t, err));
        CHECK(!err.empty());
    }
}

TEST(head_from_face_landmarks_json_and_command) {
    const GnmHeadParams truth = randomHead(55, 0.0f);
    // Two pictures as the exporter writes them (every 2nd point only: missing points are fine).
    std::string json = "{\"model\":\"GLR v4 small\",\"image\":{\"w\":1080,\"h\":1440},\"frames\":[";
    for (int k = 0; k < 2; ++k) {
        const FaceLandmarkView v = view(truth, poseAt(k ? 30 : 0));
        json += k ? ",{\"points\":[" : "{\"points\":[";
        for (int i = 0; i < kFaceLandmarkCount; i += 2) {
            char buf[96];
            std::snprintf(buf, sizeof buf, "%s{\"i\":%d,\"uv\":[%.3f,%.3f],\"sigma\":1.5}", i ? "," : "", i,
                          v.points[i].x, v.points[i].y);
            json += buf;
        }
        json += "]}";
    }
    json += "]}";
    std::vector<FaceLandmarkView> views;
    FaceLandmarkModel which = FaceLandmarkModel::Large;
    std::string err;
    CHECK(parseFaceLandmarksJson(json, views, which, err));
    CHECK(views.size() == 2 && which == FaceLandmarkModel::Small);
    CHECK(views[0].sigma[1] == 0.0f && views[0].sigma[2] == 1.5f);

    CommandRegistry reg;
    Document doc;
    const CommandResult r = reg.execute(doc, "parametric_head_from_landmarks", {{"landmarks", json}});
    std::printf("  command: %s\n", r.message.c_str());
    CHECK(r.ok);
    CHECK(isGnmHeadScene(doc));
    // The head it opened is the fitted one, not the average head.
    Document avg;
    CHECK(newGnmHead(avg, average(), 0, err));
    if (doc.partCount() > 0 && avg.partCount() > 0) CHECK(doc.partMesh(0).positions != avg.partMesh(0).positions);

    const char* bad[] = {"[]", "{\"image\":{\"w\":10,\"h\":10},\"frames\":[{\"points\":[]}]}",
                         "{\"model\":\"other\",\"image\":{\"w\":100,\"h\":100},\"frames\":[{\"points\":[]}]}",
                         "{\"image\":{\"w\":100,\"h\":100},\"frames\":[]}",
                         "{\"image\":{\"w\":100,\"h\":100},\"frames\":[{\"points\":[{\"i\":729,\"uv\":[1,2],\"sigma\":1}]}]}",
                         "{\"image\":{\"w\":100,\"h\":100},\"frames\":[{\"points\":[{\"i\":3,\"uv\":[1],\"sigma\":1}]}]}",
                         "{\"image\":{\"w\":100,\"h\":100},\"frames\":[{\"points\":[{\"i\":3,\"uv\":[1,2],\"sigma\":0}]}]}",
                         "{\"image\":{\"w\":100,\"h\":100},\"camera\":{\"f\":0},\"frames\":[{\"points\":[]}]}",
                         "{\"model\":null,\"image\":{\"w\":100,\"h\":100},\"frames\":[{\"points\":[]}]}",
                         "{\"image\":{\"w\":100,\"h\":100},\"frames\":[{\"points\":[{\"i\":3,\"uv\":[1e39,2],\"sigma\":1}]}]}",
                         "{\"image\":{\"w\":100,\"h\":100},\"frames\":[{\"points\":[{\"i\":3,\"uv\":[1,2],\"sigma\":1e-40}]}]}",
                         "{\"image\":{\"w\":100,\"h\":100},\"frames\":[{\"points\":[{\"i\":3,\"uv\":[1,2],\"sigma\":1},"
                         "{\"i\":3,\"uv\":[5,6],\"sigma\":1}]}]}"};
    for (const char* b : bad) {
        err.clear();
        CHECK(!parseFaceLandmarksJson(b, views, which, err));
        CHECK(!err.empty());
    }
    CHECK(!parseFaceLandmarksJson(std::string(kFaceLandmarksMaxBytes + 1, ' '), views, which, err));
    // Parses but no points seen: the command refuses and the scene is untouched.
    Document doc2;
    const int before = doc2.partCount();
    CHECK(!reg.execute(doc2, "parametric_head_from_landmarks",
                       {{"landmarks", std::string("{\"image\":{\"w\":100,\"h\":100},\"frames\":[{\"points\":[]}]}")}})
               .ok);
    CHECK(doc2.partCount() == before);
}
