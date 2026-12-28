// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The app's hardware profile state (PanelPerformanceProfile.cpp, PanelHardwareTier.cpp): the profile in effect,
// calibration, the frame governor, the hardware tier's memory guard and first-run card.
#pragma once

#include "app/Calibration.h"

#include "core/FrameGovernor.h"
#include "core/HardwareProfile.h"
#include "core/HardwareTier.h"
#include "core/TierConfig.h"

#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace sf {

struct HwProfileUi {
    HardwareProfile profile;
    bool active = false;           // a profile is applied: its threshold governs Fast Navigation
    bool saved = false;            // the profile came from (or went to) the cache
    std::unique_ptr<Calibrator> calibrator;
    std::string calibrationReason; // "first launch", "GPU changed", ...
    bool announce = false;         // say what calibration found in the status bar
    bool asked = false;            // Re-calibrate was pressed: the result is said on a finger screen too
    int boxFramesOnTouch = 0;      // frames the check's box was drawn on a finger screen (UI tests)
    double lastInput = 0.0;        // lastInputAt_ a frame ago (a quiet check waits for a hand-free moment)
    float idleFor = 0.0f;          // seconds with no hand on the screen
    int calibrationFrames = 0;     // frames shown since calibration started (the first shows the overlay)
    FrameGovernor governor;
    GpuFrameTimer timer;
    uint64_t frame = 0;
    double frameStartMs = 0.0, drawStartMs = -1.0; // (drawStartMs: the 3D view's draw began; -1: not this frame)
    struct Pending {
        uint64_t frame;
        FrameSample sample;
        double cpuBeforeDrawMs; // the GPU waited through it inside the frame's timer query
        bool waiting = false;   // points of strokes that wait for the mesh were drawn (Renderer::drewWaiting)
        bool full = false, tried = false;       // every mesh in full detail (Renderer::drewFull), the view at rest; the try (takeFullTry)
        bool drawn = false;                     // the view was drawn (Renderer::takeViewDrawn): only then a measurement
    };
    uint64_t framesMeasured = 0, framesLeftOut = 0; // frames that told what the view costs; the interface alone, or a picture under a stroke
    std::deque<Pending> pending;   // frames waiting for their GPU time
    uint64_t revision = 0;         // performanceSettingsRevision() when last applied
    int displayHz = 0;
    PowerSource power = PowerSource::Unknown;
    double nextPowerCheck = 0.0;   // seconds (SDL ticks)
    TierConfig tier;               // what currentTierConfig() holds
    double lastCpuMs = 0.0, lastGpuMs = -1.0;
    bool overridesOpen = false;
    // Hardware tiers (PanelHardwareTier.cpp)
    TierMemoryGuard memoryGuard;   // steps the tier in effect down when free memory runs low
    double nextMemoryCheck = 0.0;  // seconds (SDL ticks)
    bool tierCard = false;         // the first-run tier card is showing
    struct Box {
        float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
        bool contains(float x, float y) const { return x >= x0 && x < x1 && y >= y0 && y < y1; }
    };
    Box tierCardGotIt, tierCardClose; // where the card's buttons were last drawn (screen pixels)
    int tierCardPressed = 0;       // the press began on Got it (1) or the close (2): put away when let go there
    std::vector<GpuAdapter> gpus;  // the graphics cards (listed when the panel first opens)
    bool gpusListed = false;
};

} // namespace sf
