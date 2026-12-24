// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Saved camera angles (View > Views) and the lens in millimetres. Pure: the project file's "views" array to and from
// named cameras, the built-in 3/4 view, and the focal length <-> field of view maths, so it can be unit tested without
// the app. Old projects (no "views", or entries from before roll / ortho / lens shift) open; a newer file's extra keys
// are ignored by older versions because every key is read by name.
#pragma once

#include "core/Json.h"
#include "render/Camera.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace sf {

// The lens, as on a full-frame camera: the frame is 36 x 24 mm and the field of view is the vertical one.
constexpr float kFrameHeightMm = 24.0f;
constexpr float kMinFocalMm = 15.0f, kMaxFocalMm = 300.0f;
constexpr float kFocalPresetsMm[] = {24.0f, 35.0f, 50.0f, 85.0f, 135.0f};

inline float focalToFov(float mm) { return 2.0f * std::atan(0.5f * kFrameHeightMm / std::max(mm, 1.0f)); }
inline float fovToFocal(float fovY) { return 0.5f * kFrameHeightMm / std::tan(std::max(fovY, 0.01f) * 0.5f); }
// The focal length a view can have: what the lens slider and the `lens` command allow.
inline float clampFocal(float mm) { return std::clamp(mm, kMinFocalMm, kMaxFocalMm); }

struct NamedCamera {
    std::string name;
    Camera camera;
};

// The project's "views" entries: name, target, distance, yaw, pitch, roll, fov_y, ortho, shift_x, shift_y.
inline Json savedViewsToJson(const std::vector<NamedCamera>& views) {
    auto vec3 = [](const glm::vec3& v) {
        Json a = Json::array();
        a.push(double(v.x));
        a.push(double(v.y));
        a.push(double(v.z));
        return a;
    };
    Json out = Json::array();
    for (const NamedCamera& v : views) {
        Json o = Json::object();
        o.set("name", v.name);
        o.set("target", vec3(v.camera.target));
        o.set("distance", double(v.camera.distance));
        o.set("yaw", double(v.camera.yaw));
        o.set("pitch", double(v.camera.pitch));
        o.set("roll", double(v.camera.roll));
        o.set("fov_y", double(v.camera.fovY));
        o.set("ortho", v.camera.ortho);
        o.set("shift_x", double(v.camera.shift.x));
        o.set("shift_y", double(v.camera.shift.y));
        out.push(std::move(o));
    }
    return out;
}

// Entries without a name are skipped; a missing key keeps `base`'s value (a project from before the key); numbers
// are kept in the ranges the camera can have, so a damaged file can't make a view that shows nothing.
inline std::vector<NamedCamera> savedViewsFromJson(const Json& views, const Camera& base) {
    std::vector<NamedCamera> out;
    if (!views.isArray()) return out;
    for (size_t i = 0; i < views.size(); ++i) {
        const Json& o = views[i];
        if (!o.isObject() || !o["name"].isString() || o["name"].asString().empty()) continue;
        NamedCamera v{o["name"].asString(), base};
        Camera& c = v.camera;
        if (const Json& t = o["target"]; t.isArray() && t.size() >= 3)
            c.target = glm::vec3(float(t[0].asNumber(c.target.x)), float(t[1].asNumber(c.target.y)), float(t[2].asNumber(c.target.z)));
        c.distance = float(o["distance"].asNumber(c.distance));
        c.yaw = float(o["yaw"].asNumber(c.yaw));
        c.pitch = float(o["pitch"].asNumber(c.pitch));
        c.roll = float(o["roll"].asNumber(0.0)); // (from before free rotation: upright)
        c.fovY = float(o["fov_y"].asNumber(c.fovY));
        c.ortho = o["ortho"].asBool(false);
        c.shift = glm::clamp(glm::vec2(float(o["shift_x"].asNumber(0.0)), float(o["shift_y"].asNumber(0.0))), glm::vec2(-1.0f),
                             glm::vec2(1.0f));
        c.distance = std::max(c.distance, 1e-4f);
        c.fovY = std::clamp(c.fovY, 0.05f, 3.0f);
        out.push_back(std::move(v));
    }
    return out;
}

// The built-in 3/4 view (Front, Side and Top are the numpad axis views): a quarter turn from the front, a little
// above, in perspective. Only the direction: the target, distance and lens stay the camera's own.
inline void lookThreeQuarter(Camera& c) {
    c.yaw = glm::radians(35.0f);
    c.pitch = glm::radians(-20.0f);
    c.roll = 0.0f;
    c.ortho = false;
}

// A silhouette's own camera: the direction (and lens) of `from`, refitted to the scene so the outline fills the
// window whatever the zoom or pan of the main view.
inline Camera silhouetteCamera(const Camera& from, const AABB& scene, float aspect) {
    Camera c = from;
    c.aspect = aspect;
    c.shift = glm::vec2(0.0f);
    if (!scene.valid()) return c;
    c.target = scene.center();
    Camera::SilhouetteFit fit(c, glm::vec4(0.0f, 0.0f, 1.0f, 1.0f), 0.06f); // (the box's corners, a little air round them)
    for (int i = 0; i < 8; ++i)
        fit.add(glm::vec3(i & 1 ? scene.max.x : scene.min.x, i & 2 ? scene.max.y : scene.min.y, i & 4 ? scene.max.z : scene.min.z));
    if (!fit.apply(c)) c.frame(scene);
    return c;
}

} // namespace sf
