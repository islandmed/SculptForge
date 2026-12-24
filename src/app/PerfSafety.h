// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The four experimental Performance settings (Keep Strokes Editable, Background Preview, Fast Upload, Fast Big Brushes) and
// when each is safe: plain functions, no window, so the rule is one place and a unit test (tests/test_perf_safety.cpp).
//
//  * perfSafety(machine, wanted): which of the wanted settings this scene and this computer can carry. Every setting
//    keeps something extra in memory (the stroke replay set, the preview's second copy, a pair of staging buffers); on a
//    dense mesh the sum has to fit what is FREE now, with room left for the benchmark's own scenes (Help > Benchmark builds
//    5M .. 33M .. 100M triangle meshes while the open scene stays in the undo history). The app asks before it turns a
//    setting on (the checkboxes), every second while one is on, and for anything that suggests them.
//  * perfTrial*: the settings turned on since the last session that ended normally. The next start that finds the last
//    session ended without closing (crashlog::previousCrashed) turns them back off and says so (App::rollBackPerfTrial).
//
// Numbers are measured: bench json 12-20 (M1 Pro, 33.2M triangles): peak RAM 4.9 GB = 148 bytes a triangle with the
// scene's buffers; GPU buffers 515 MB = 16 bytes a triangle (shared memory counts twice on a unified computer).
#pragma once

#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

namespace sf {

struct PerfFlags {
    bool keepStrokesEditable = false;
    bool backgroundPreview = false;
    bool fastUpload = false;
    bool fastBigBrushes = false;

    bool any() const { return keepStrokesEditable || backgroundPreview || fastUpload || fastBigBrushes; }
    bool operator==(const PerfFlags&) const = default;
};

// What the check needs to know. Unknown memory (0) is treated as plenty: the check only refuses on evidence.
struct PerfMachine {
    size_t sceneTriangles = 0;  // base meshes plus micro levels (App::sceneTrianglesWithMicro)
    size_t totalRamBytes = 0;
    size_t freeRamBytes = 0;    // available now
    bool unifiedMemory = false; // the GPU's buffers live in the same memory
    bool bufferStorage = true;  // GL_ARB_buffer_storage (Fast Upload's persistent mapping)
};

inline constexpr size_t kPerfBytesPerTriangle = 148;     // the scene, its BVH and normals
inline constexpr size_t kPerfGpuBytesPerTriangle = 16;   // the GPU's copy (counted only when it shares the memory)
inline constexpr size_t kPerfFloorTotalBytes = size_t(8) << 30; // under 8 GB the settings stay off whatever the mesh
inline constexpr double kPerfMaxShareOfFree = 0.6;       // the scene and the settings may take this much of what is free
inline constexpr double kPerfMaxShareOfTotal = 0.5;      // ... and this much of all memory

// Bytes the scene needs with the wanted settings on, the benchmark's headroom excluded.
inline size_t perfWorkingSetBytes(const PerfMachine& m, const PerfFlags& f) {
    double bytes = double(m.sceneTriangles) * double(kPerfBytesPerTriangle);
    if (m.unifiedMemory) bytes += double(m.sceneTriangles) * double(kPerfGpuBytesPerTriangle);
    const double base = bytes;
    if (f.keepStrokesEditable) bytes += base * 0.40; // the replay's working set (App::keepStrokesEditable's guard, in numbers)
    if (f.backgroundPreview) bytes += base * 0.10;   // the preview's own copy of what the dabs touch
    if (f.fastUpload) bytes += double((size_t(2) * 48) << 20); // two persistent staging buffers (Renderer::bindStrokeUpload)
    return size_t(bytes);
}

struct PerfVerdict {
    PerfFlags allowed;                 // `wanted` less what is refused
    std::vector<std::string> reasons;  // one plain sentence per refused setting ("Keep Strokes Editable: ...")
};

inline std::string perfGigabytes(size_t bytes) {
    char buf[32];
    const double gb = double(bytes) / double(size_t(1) << 30);
    std::snprintf(buf, sizeof buf, gb < 10.0 ? "%.1f GB" : "%.0f GB", gb);
    return buf;
}

// The settings in `wanted` this machine and scene can carry. Order of refusal: the setting that costs the most memory goes
// first, so the cheap ones survive when only the expensive one does not fit.
inline PerfVerdict perfSafety(const PerfMachine& m, PerfFlags wanted) {
    PerfVerdict v;
    v.allowed = wanted;
    auto refuse = [&](bool& flag, const char* name, const std::string& why) {
        flag = false;
        v.reasons.push_back(std::string(name) + ": " + why);
    };
    if (wanted.fastUpload && !m.bufferStorage) refuse(v.allowed.fastUpload, "Fast Upload", "this graphics driver has no persistent buffers");
    if (m.totalRamBytes > 0 && m.totalRamBytes < kPerfFloorTotalBytes) {
        const std::string why = "this computer has " + perfGigabytes(m.totalRamBytes) + " of memory; these settings need 8 GB or more";
        if (v.allowed.keepStrokesEditable) refuse(v.allowed.keepStrokesEditable, "Keep Strokes Editable", why);
        if (v.allowed.backgroundPreview) refuse(v.allowed.backgroundPreview, "Background Preview", why);
        if (v.allowed.fastUpload) refuse(v.allowed.fastUpload, "Fast Upload", why);
        if (v.allowed.fastBigBrushes) refuse(v.allowed.fastBigBrushes, "Fast Big Brushes", why);
        return v;
    }
    auto fits = [&](const PerfFlags& f) {
        const size_t need = perfWorkingSetBytes(m, f);
        const bool freeOk = m.freeRamBytes == 0 || double(need) <= double(m.freeRamBytes) * kPerfMaxShareOfFree;
        const bool totalOk = m.totalRamBytes == 0 || double(need) <= double(m.totalRamBytes) * kPerfMaxShareOfTotal;
        return freeOk && totalOk;
    };
    // Drop the most expensive setting first until what is left fits.
    auto why = [&] {
        const size_t need = perfWorkingSetBytes(m, v.allowed);
        return "the scene (" + std::to_string(m.sceneTriangles / 1'000'000) + "M triangles) with these settings needs about " +
               perfGigabytes(need) + " and " + (m.freeRamBytes ? perfGigabytes(m.freeRamBytes) + " is free" : std::string("memory is short"));
    };
    if (!fits(v.allowed) && v.allowed.keepStrokesEditable) {
        const std::string w = why();
        refuse(v.allowed.keepStrokesEditable, "Keep Strokes Editable", w);
    }
    if (!fits(v.allowed) && v.allowed.backgroundPreview) {
        const std::string w = why();
        refuse(v.allowed.backgroundPreview, "Background Preview", w);
    }
    if (!fits(v.allowed) && v.allowed.fastUpload) {
        const std::string w = why();
        refuse(v.allowed.fastUpload, "Fast Upload", w);
    }
    if (!fits(v.allowed) && v.allowed.fastBigBrushes) { // (it adds no memory: refused only when the scene alone does not fit)
        const std::string w = why();
        refuse(v.allowed.fastBigBrushes, "Fast Big Brushes", w);
    }
    return v;
}

// The names of the settings in `f`, for a sentence: "Keep Strokes Editable, Fast Upload".
inline std::string perfFlagNames(const PerfFlags& f) {
    std::string s;
    auto add = [&](bool on, const char* name) {
        if (!on) return;
        if (!s.empty()) s += ", ";
        s += name;
    };
    add(f.keepStrokesEditable, "Keep Strokes Editable");
    add(f.backgroundPreview, "Background Preview");
    add(f.fastUpload, "Fast Upload");
    add(f.fastBigBrushes, "Fast Big Brushes");
    return s;
}

// What a benchmark may suggest for this machine and scene: the settings worth turning on (a dense mesh: from 5M triangles
// up) that perfSafety lets through. Never more than the check allows, whatever the numbers said.
inline PerfFlags perfSuggestion(const PerfMachine& m, std::vector<std::string>* refused = nullptr) {
    PerfFlags want;
    // (Fast Big Brushes is not suggested: its groups of dabs are being proven against the dab-by-dab stroke on rough and thin models;
    // it stays a setting to turn on by hand.)
    if (m.sceneTriangles >= 5'000'000) want.backgroundPreview = true;
    if (m.sceneTriangles >= 10'000'000) want.fastUpload = true;
    if (m.sceneTriangles >= 20'000'000) want.keepStrokesEditable = true;
    const PerfVerdict v = perfSafety(m, want);
    if (refused) *refused = v.reasons;
    return v.allowed;
}

// The trial: settings turned on and not yet proven by a session that closed normally. Stored in ui.json as a list of names.
inline PerfFlags perfTrialAdd(PerfFlags trial, const PerfFlags& turnedOn) {
    trial.keepStrokesEditable |= turnedOn.keepStrokesEditable;
    trial.backgroundPreview |= turnedOn.backgroundPreview;
    trial.fastUpload |= turnedOn.fastUpload;
    trial.fastBigBrushes |= turnedOn.fastBigBrushes;
    return trial;
}

// What the start after a crash turns back off: the trial's settings that are still on.
inline PerfFlags perfRollback(const PerfFlags& current, const PerfFlags& trial) {
    PerfFlags off;
    off.keepStrokesEditable = current.keepStrokesEditable && trial.keepStrokesEditable;
    off.backgroundPreview = current.backgroundPreview && trial.backgroundPreview;
    off.fastUpload = current.fastUpload && trial.fastUpload;
    off.fastBigBrushes = current.fastBigBrushes && trial.fastBigBrushes;
    return off;
}

} // namespace sf
