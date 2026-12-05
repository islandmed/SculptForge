// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Brush auto-masking (Sculpt > Brush > Auto-masking): each brush can hold back, dab by dab, the surface it would
// otherwise reach, without painting a mask. Every kind has its own Strength (how much it holds back) and Curve (the
// exponent its weight takes: above 1 tightens what it lets through, below 1 widens it). A dab's vertex moves by the
// product of the kinds that are on, on top of the painted mask. Kept with the brush's own settings (core/BrushSettings.h).
#pragma once

#include "core/Json.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace sf {

class Mesh;
struct ConnectedScratch;

struct AutoMaskChannel {
    bool on = false;
    float strength = 1.0f; // 0..1
    float curve = 1.0f;    // 0.25..4
    bool operator==(const AutoMaskChannel&) const = default;
};

struct AutoMask {
    enum Kind : int {
        Backface,    // surface turned away from the view stays
        Cavity,      // only the cavities move (Invert: only ridges and peaks)
        FaceGroup,   // only the face group under the cursor moves
        Topological, // only the surface joined to the point under the cursor, within the brush, moves
        ViewAngle,   // surface turning away from the view fades out by the Limit angle
        Count
    };
    AutoMaskChannel channel[Count];
    bool cavityInvert = false;
    float viewAngle = 60.0f; // degrees, 10..90: full strength facing the view up to half of it, none from it on

    bool any() const;
    bool operator==(const AutoMask&) const = default;
    void clamp();
    Json toJson() const;           // {"cavity": {"strength": 1, "curve": 1}, ...}: only the kinds that are on
    void applyJson(const Json& j); // lenient; a kind missing from `j` is off
};

// What a stroke reads once per vertex, the first time one of its dabs reaches it: the normal (Back faces, View angle) and
// the cavity reading (blurred over a couple of edges around it). Read again every dab, they follow what the
// stroke itself did: a crease Cavity let through deepens, reads deeper and takes more on the next dab, and a rim View
// angle let through turns toward the view; both run away into spikes. begin() at every stroke.
struct AutoMaskStroke {
    // Taken where a kind that needs it is on (4 bytes a vertex each, kept between strokes; only the entries a stroke took
    // are reset at begin()): the normal packed in 4 bytes (~0: not taken), the Cavity reading (NaN: not taken).
    std::vector<uint32_t> normal;
    std::vector<float> cavity;
    std::vector<uint32_t> touchedNormal, touchedCavity;
    // Scratch: which of a dab's vertices were taken new; the Cavity blur's vertices (the new ones first, then the margin
    // round them), their vertex -> place table, each one's neighbours in it, and the blur's values.
    std::vector<uint8_t> fresh;
    std::vector<uint32_t> band, adjStart, adj;
    std::vector<uint64_t> bandTable;
    std::vector<float> value, next;
    void begin();
};

// The Back faces and View angle weights (0..1) of a vertex whose normal has cosine `c` with the direction towards the viewer:
// what applyAutoMask multiplies in, shared by the Mask rectangle and lasso (core/Masking.h) so every brush and shape honours the
// two the same way. 1 when neither is on.
struct FacingWeight {
    explicit FacingWeight(const AutoMask& am);
    bool any() const { return backOn || angleOn; }
    float operator()(float c) const;

private:
    AutoMaskChannel back, angle;
    bool backOn = false, angleOn = false;
    float viewLo = 0.0f, viewHi = 0.0f;
};

const char* autoMaskId(AutoMask::Kind k); // "backface", "cavity", "face_group", "topological", "view_angle"

// Multiplies out[i] by the auto-mask weight (0..1) of verts[i] for a dab at `center` seen along `viewDir` (into the
// scene). `scratch` is the Topological flood's (core/Sculpt.h keepConnected). Normals must be current. `group` (Face
// group): the stroke's group; below 0 it is taken here (the shown triangle nearest `center`) and stored, so a stroke
// that runs onto another group keeps to the one it began on.
void applyAutoMask(const Mesh& mesh, const AutoMask& am, const glm::vec3& center, const glm::vec3& viewDir,
                   std::span<const uint32_t> verts, std::span<float> out, ConnectedScratch& scratch, int64_t& group,
                   AutoMaskStroke& stroke);

} // namespace sf
