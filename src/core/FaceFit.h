// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Head from face: fits the Parametric Head (core/GnmHead.h) to dense face points seen in one or more pictures or
// camera frames, all on the user's machine. The points are Google's GLR v4 landmarks (729 per face, each with a sigma
// in pixels: how sure the landmark model is); a landmark model run (core/FaceLandmarker.h) or a landmarks file gives
// them. The fitter itself needs no model, no network and no new library.
//
// Maths: Levenberg-Marquardt on the reprojection residuals divided by each point's sigma (Huber-robust), one shared
// face shape (40 parameters) and expression (32) for every view, a rigid pose per view, optionally the focal length,
// and a unit-Gaussian prior on the parameters (they are unit-variance in the model). The prior keeps whatever the
// pictures can't see (the back of the head, depth from one front picture) at the average. After a first fit, one
// noise scale is re-estimated from the residuals (the landmark model's sigmas are only roughly right overall) and the
// fit runs again. Analytic Jacobians, dense normal equations (about 80 + 6 per view unknowns).
//
// The landmark table (assets/gnm/face-landmarks.tsv, tools/gnm/bake_face_landmarks.py) maps each landmark to its
// head vertex and holds a calibration per landmark model: where the model really puts the point on a head (an offset
// from the vertex) and how far to trust its sigma, learned once from synthetic renders of heads with known shape.
//
// No recognition: the parameters describe a shape; nothing here compares faces or identifies anyone.
#pragma once

#include "core/GnmHead.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace sf {

inline constexpr int kFaceLandmarkCount = 729;

// Which landmark model produced the points (its calibration differs): Small runs live; Large is the optional detailed
// scan (desktop only).
enum class FaceLandmarkModel { Small = 0, Large = 1 };

struct FaceLandmarkTable {
    enum Flags : uint8_t { FrontFace = 1, Eyeball = 2 };
    struct Point {
        uint32_t vertex = 0;     // Parametric Head vertex (the model's order)
        uint8_t flags = 0;
        glm::vec3 offset[2];     // calibration per FaceLandmarkModel, centimetres, model frame
        float sigmaScale[2] = {1.0f, 1.0f};
    };
    std::vector<Point> points; // kFaceLandmarkCount, in the landmark model's order
};

// Parses the table text against `model` (Part, position -> vertex). False with `error` on anything malformed.
bool parseFaceLandmarkTable(const char* text, size_t size, const GnmHeadModel& model, FaceLandmarkTable& out,
                            std::string& error);
// The embedded table for the embedded model, parsed once (thread-safe); null with `error` if either is damaged.
const FaceLandmarkTable* faceLandmarkTable(std::string* error = nullptr);

// A pinhole camera in image pixels (x right, y down).
struct FaceCamera {
    float focal = 0.0f, cx = 0.0f, cy = 0.0f;
};
// A typical camera for a picture of w x h pixels when nothing better is known (a phone's ~65 degree field of view
// across the longer side).
FaceCamera defaultFaceCamera(int width, int height);

// One picture's points: kFaceLandmarkCount points in image pixels and their sigmas (pixels). A sigma that is <= 0 or
// not finite, or a point that is not finite, means "not seen" and is skipped.
struct FaceLandmarkView {
    FaceCamera camera;
    std::vector<glm::vec2> points;
    std::vector<float> sigma;
};

// Model (centimetres, Y up, face towards +Z) -> camera (x right, y down, z away from the camera).
struct FacePose {
    glm::mat3 rotation{1.0f};
    glm::vec3 translation{0.0f};
};

struct FaceFitOptions {
    FaceLandmarkModel landmarks = FaceLandmarkModel::Small;
    int identityCount = 40;        // face-shape parameters to fit (the rest stay 0)
    bool fitExpression = true;     // fit the 32 expression parameters (else they stay 0)
    // Prior weights (measured best on 20 held-out synthetic heads, round 3 of the spike): 4 for the shape; 16 for the
    // expression when the guide asks for a relaxed face with the mouth closed, 4 for any expression.
    float priorIdentity = 4.0f, priorExpression = 16.0f;
    bool fitFocal = false;         // the focal length too (all views share it); start from the views' cameras
    int iterations = 30;
    float huber = 3.0f;            // in sigmas
};

struct FaceFitResult {
    GnmHeadParams params;          // identity + expression; feminine 0, an even ancestry mix, strength 1
    std::vector<FacePose> poses;   // one per view
    float focalScale = 1.0f;       // fitted focal / given focal (1 unless fitFocal)
    float rmsPixels = 0.0f;        // reprojection error over the seen points, after the fit
    int seenPoints = 0;            // points used, all views
    int iterations = 0;
};

// Fits the head to the views. False with `error` if there are no views or too few seen points (fewer than 50 in
// every view), or the model and table don't agree.
bool fitGnmHeadToLandmarks(const GnmHeadModel& model, const FaceLandmarkTable& table,
                           const std::vector<FaceLandmarkView>& views, const FaceFitOptions& options,
                           FaceFitResult& result, std::string& error);

// Live: one frame, the face shape fixed (`identity`), the expression and pose warm-started from `expression` and
// `pose` and updated in place (`iterations` Levenberg-Marquardt steps; 1-2 is enough at camera rate). False (nothing
// changed) if the frame has too few seen points.
bool fitGnmHeadExpressionFrame(const GnmHeadModel& model, const FaceLandmarkTable& table, const FaceLandmarkView& view,
                               const std::vector<float>& identity, const FaceFitOptions& options, FacePose& pose,
                               std::vector<float>& expression, int iterations = 2);

// The landmarks of the head at `params` seen through `pose` and `camera` (image pixels), with the calibration of
// `landmarks` applied: what a perfect landmark model would report. Tests and the landmark overlay use it.
void projectFaceLandmarks(const GnmHeadModel& model, const FaceLandmarkTable& table, const GnmHeadParams& params,
                          const FacePose& pose, const FaceCamera& camera, FaceLandmarkModel landmarks,
                          std::vector<glm::vec2>& out);

// A landmarks file (the format Export landmarks writes, docs/head-from-face.md):
//   {"model": "GLR v4 small" | "GLR v4 large", "image": {"w": px, "h": px}, "camera": {"f", "cx", "cy"} (optional),
//    "frames": [{"points": [{"i": 0..728, "uv": [x, y], "sigma": px}, ...]}, ...]}
// Each frame becomes one view (a point left out is not seen); no camera = defaultFaceCamera of the image. Limits: 4 MiB
// of text, 1-16 frames. False with `error` on anything else.
inline constexpr size_t kFaceLandmarksMaxBytes = size_t(4) << 20;
inline constexpr int kFaceLandmarksMaxFrames = 16;
bool parseFaceLandmarksJson(const std::string& text, std::vector<FaceLandmarkView>& views, FaceLandmarkModel& which,
                            std::string& error);

// parametric_head_from_landmarks (called by registerGnmHeadCommands).
void registerFaceFitCommands(CommandRegistry& registry);

} // namespace sf
