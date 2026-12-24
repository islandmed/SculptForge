// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Mesh.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace sf {

// Orbit camera around a target. Turntable orbiting keeps the world upright (yaw / pitch); free orbiting
// turns about the screen's axes and can roll over the top, which shows up as roll.
class Camera {
public:
    glm::vec3 target{0.0f};
    float distance = 4.0f;
    float yaw = 0.0f;   // radians around world Y
    float pitch = 0.0f; // radians around the camera's X; a turntable clamps it short of +-90 degrees
    float roll = 0.0f;  // radians around the view direction; only free orbiting makes it non-zero
    float fovY = glm::radians(35.0f);
    float aspect = 1.0f;
    bool ortho = false; // orthographic: shows what a perspective view would at the target's depth (Numpad 5)
    // Lens shift in normalised device units: where the target lands off the view's centre. frame() sets it to the
    // centre of the free area it fits into (the canvas less the bands that cover it), so orbiting still turns about
    // the model and opening or closing a band doesn't move the view.
    glm::vec2 shift{0.0f};
    // Set by inSpaceOf for a mirrored space (a Mirror Copy's local frame, det < 0): the view is the proper one seen through
    // a flip of local x. target stays the true local point; position(), forward(), view(), screenRay() and rotate() apply the flip.
    bool mirrored = false;
    bool operator==(const Camera&) const = default;

    glm::quat orientation() const;
    glm::vec3 rotate(const glm::vec3& v) const; // orientation() * v, flipped for a mirrored space (screen right / up in this space)
    glm::vec3 position() const;
    glm::vec3 forward() const;
    glm::mat4 view() const;
    glm::mat4 projection() const;

    void orbit(float dxPixels, float dyPixels);     // turntable
    void orbitFree(float dxPixels, float dyPixels); // trackball about the screen axes
    // Orbit lock X or Z: the view turns about one world axis only. The drag's part across the axis on screen turns
    // it (as free orbiting would), `rollRadians` (the cursor's sweep around the view's centre) when it points at you.
    void orbitAbout(const glm::vec3& worldAxis, float dxPixels, float dyPixels, float rollRadians);
    void setOrientation(const glm::quat& q);        // as yaw / pitch / roll
    // Orbit around the pointer: turned to `q` about `pivot` instead of the target. The eye swings round the pivot,
    // so the pivot stays where it was on screen.
    void turnAbout(const glm::quat& q, const glm::vec3& pivot);
    // The target moved along the view axis to the depth of `point` (perspective only): the view stays exactly as it
    // is, and orbiting and zooming toward the middle work at that depth afterwards (auto depth).
    void targetDepthOf(const glm::vec3& point);
    // The nearest of the 24 views looking along a world axis with another world axis up (the classic
    // Shift while rotating).
    static glm::quat snapped(const glm::quat& q);
    void pan(float dxPixels, float dyPixels, float viewportHeight);
    void zoom(float steps);
    // The whole box in view, centred. `area` is the part of the view to fit it into, as fractions of the view's
    // width and height from its top left (x0, y0, x1, y1): the box is fitted to that and centred on it.
    // pad: the margin round the box (1.1 = 10%; a second F in a row passes kTightFramePad, half of it).
    static constexpr float kTightFramePad = 1.05f;
    void frame(const AABB& box, const glm::vec4& area = glm::vec4(0.0f, 0.0f, 1.0f, 1.0f), float pad = 1.1f);
    // The same for a sphere (centre, radius): it fills the tighter of the area's height and width, `margin` times its size
    // (1.07 = a 7% border; a second F passes kTightShownMargin, half of it). What Frame uses, with the sphere round the
    // shown vertices (tighter than the box's diagonal).
    static constexpr float kShownMargin = 1.07f, kTightShownMargin = 1.035f;
    void frameSphere(const glm::vec3& centre, float radius, const glm::vec4& area = glm::vec4(0.0f, 0.0f, 1.0f, 1.0f),
                     float margin = 1.1f);

    // A turntable view of a box (the timelapse): a fresh upright perspective camera, nothing of the live view in it, at one
    // distance that keeps the whole box in the frame (6% to spare) as the camera turns once round it, `yaw` the start,
    // `pitch` (kept within 60 degrees) the angle above the box. The orbit centre is the box's centre.
    static Camera turntable(const AABB& box, float aspect, float yaw, float pitch);

    // The tightest view (this angle, this lens) with a set of points inside `area`, `margin` of the area's half
    // width / height to spare on each side (a second F in a row): the eye slides and backs off until the points'
    // projected outline touches the area on its limiting axis. Add every point, then apply().
    class SilhouetteFit {
    public:
        static constexpr float kMargin = 0.01f; // 1% of the area's width (height) empty in all, split over its two sides
        SilhouetteFit(const Camera& cam, const glm::vec4& area, float margin = kMargin);
        void add(const glm::vec3& p);
        bool empty() const { return !any_; }
        bool apply(Camera& cam) const; // false: no points, or nothing finite to fit
    private:
        glm::vec3 origin_, right_, up_, fwd_;
        float a_ = 1.0f, b_ = 1.0f;  // perspective: tan(half fov) x the share of the view's width / height x (1 - margin)
        bool ortho_ = false;
        glm::vec2 shift_{0.0f};
        float maxXm_ = -1e30f, minXp_ = 1e30f, maxYm_ = -1e30f, minYp_ = 1e30f; // x - a z, x + a z, y - b z, y + b z
        float minX_ = 1e30f, maxX_ = -1e30f, minY_ = 1e30f, maxY_ = -1e30f, minZ_ = 1e30f, maxZ_ = -1e30f;
        bool any_ = false;
    };

    // Ray through a window coordinate (origin top-left).
    void screenRay(float x, float y, float width, float height, glm::vec3& origin, glm::vec3& dir) const;
    // The same view as seen from a space placed by `place` (a similarity: rotation, translation, uniform scale;
    // e.g. a linked Part's transform): view() becomes view() * place up to a uniform scale, which the projection
    // ignores, so rays, projections and pixel sizes in that space match the view's. A reflecting `place` (det < 0, a
    // Mirror Copy) gives a `mirrored` camera.
    Camera inSpaceOf(const glm::mat4& place) const;
    // World units covered by one window pixel at the depth of `point`.
    float worldPerPixel(const glm::vec3& point, float viewportHeight) const;

private:
    float nearPlane() const { return distance * 0.01f; }
    float farPlane() const { return distance * 100.0f; }
};

} // namespace sf
