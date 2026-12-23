// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Where the pointer will be a frame from now, for the predictive stroke preview (render/Ghost.h): the brush
// cursor and the head of the stroke are drawn there, so they sit under the pen when the frame reaches the screen
// instead of a frame behind it. Each new sample corrects the prediction (nothing predicted is ever sculpted).
//
// An alpha-beta-gamma filter over the samples (position, velocity, acceleration; the gains of a critically
// damped tracker), extrapolated with the acceleration damped, at most kMaxAhead seconds ahead. A pointer that
// stops, or one that hasn't sent a sample for a while, predicts where it is.
//
// The prediction never goes past the real pen: it is held to the last two samples' own velocity times the look-ahead
// (the filter's velocity and acceleration lag a sudden stop or a slow machine's uneven sample times, and extrapolated
// from them the head overshot, then pulled back: the jelly cursor), and it only points the way the pen last moved.
#pragma once

#include <glm/glm.hpp>

#include <algorithm>

namespace sf {

class PenPredictor {
public:
    static constexpr double kMaxAhead = 0.025; // seconds
    static constexpr double kStale = 0.05;     // no sample for this long: the pointer has stopped
    // Samples closer together than this count as one instant: the filter's gains divide the residual by the step
    // (b / h, 2g / h^2), so a burst a fraction of a millisecond apart (a batch of events stamped as they're handled,
    // or a 1000 Hz pen) would throw the velocity to millions of pixels a second. 2 ms = a 500 Hz pen's period.
    static constexpr double kMinStep = 0.002;

    void reset(glm::vec2 p, double t) {
        pos_ = p;
        vel_ = acc_ = seg_ = glm::vec2(0.0f);
        last_ = t;
        samples_ = 1;
        rawP_ = p;
        rawT_ = t;
    }

    void add(glm::vec2 p, double t) {
        if (samples_ == 0) {
            reset(p, t);
            return;
        }
        const double dt = t - last_;
        // The pen's own last step: between the last two samples at least kMinStep apart (no filter in it).
        if (t - rawT_ >= kMinStep) {
            seg_ = (p - rawP_) / float(t - rawT_);
            rawP_ = p;
            rawT_ = t;
        }
        // Too soon after the last step: wait for the next one, which spans this sample's motion with its true time
        // (moving the position without the time would read as slower motion). predict() starts from the newest
        // sample its caller passes, so nothing is lost.
        if (dt < kMinStep) return;
        if (dt > kStale) { // after a pause the old velocity says nothing
            vel_ = (p - pos_) / float(dt);
            acc_ = glm::vec2(0.0f);
            pos_ = p;
            last_ = t;
            ++samples_;
            return;
        }
        const float h = float(dt);
        // Predict to this sample's time, then correct by the residual.
        const glm::vec2 xp = pos_ + vel_ * h + 0.5f * acc_ * h * h;
        const glm::vec2 vp = vel_ + acc_ * h;
        const glm::vec2 r = p - xp;
        constexpr float a = 0.7f, b = 0.35f, g = 0.06f; // stable, responsive gains
        pos_ = xp + a * r;
        vel_ = vp + (b / h) * r;
        acc_ = acc_ + (2.0f * g / (h * h)) * r;
        // The first samples: velocity from the difference alone.
        if (samples_ == 1) {
            vel_ = r / h;
            acc_ = glm::vec2(0.0f);
            pos_ = p;
        }
        last_ = t;
        ++samples_;
    }

    // The pointer at time t (normally a frame after the last sample); `latest` is the newest sample, returned when
    // the filter has too little to go on.
    glm::vec2 predict(double t, glm::vec2 latest) const {
        if (samples_ < 3) return latest;
        const double since = t - last_;
        if (since > kStale || since < -kStale) return latest;
        const float h = float(std::clamp(since, 0.0, kMaxAhead));
        // From the newest sample (not the filtered position, which trails it a little), with the motion the
        // filter sees; the acceleration counts half, since it is the noisiest part.
        glm::vec2 d = vel_ * h + 0.25f * acc_ * h * h;
        // Not past the real pen: only the way its last step went, and no further than that step's speed carries it
        // in h (a stopped pen, or samples repeating the same spot, predict where it is).
        const float cap = glm::length(seg_) * h, len = glm::length(d);
        if (cap < 1e-4f || glm::dot(d, seg_) <= 0.0f) return latest;
        if (len > cap) d *= cap / len;
        return latest + d;
    }

    glm::vec2 velocity() const { return vel_; }
    int samples() const { return samples_; }

private:
    glm::vec2 pos_{0.0f}, vel_{0.0f}, acc_{0.0f};
    glm::vec2 seg_{0.0f}, rawP_{0.0f}; // the last step between samples (px / s); the sample it started from
    double rawT_ = 0.0;
    double last_ = 0.0;
    int samples_ = 0;
};

} // namespace sf
