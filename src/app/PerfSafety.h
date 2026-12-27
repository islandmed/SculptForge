// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The three experimental Performance settings (Keep Strokes Editable, Background Preview, Fast Upload) and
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
// A Micro level is not a mesh of that many triangles: its fine points are heights and shading. Peak of the whole app, 12-26:
//   Windows, RTX 3060: 28.0M base at Micro 2 (420M points) 8.79 GB, at Micro 3 (1,261M points) 13.56 GB (GB = 1e9 bytes);
//   the same computer, small bases: 0.44M at Micro 3 0.62 GB, 1.75M at Micro 2 0.86 GB, 7.0M at Micro 1 2.38 GB
//   (so it is an amount per base triangle, not a fixed one);
//   shared memory, 1.75M base at Micro 4 (268M points): M1 Pro 3.82 GB, a Linux laptop 3.29 GB less free than before the start.
// The numbers below give 9.7, 14.8; 0.72, 1.08, 2.43; 4.0: never under what was measured (tests/test_perf_safety.cpp holds them to it).
#pragma once

#include "core/HardwareProfile.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

namespace sf {

struct PerfFlags {
    bool keepStrokesEditable = false;
    bool backgroundPreview = false;
    bool fastUpload = false;

    bool any() const { return keepStrokesEditable || backgroundPreview || fastUpload; }
    bool operator==(const PerfFlags&) const = default;
};

// What the check needs to know. Unknown memory (0) is treated as plenty: the check only refuses on evidence.
struct PerfMachine {
    size_t sceneTriangles = 0;  // base meshes plus micro levels (App::sceneTrianglesWithMicro)
    size_t microTriangles = 0;  // of those: the ones of micro levels, ...
    size_t microBase = 0;       // ... the base triangles under them,
    size_t microPoints = 0;     // and the fine points they are stored as (MicroMesh::samples a base triangle)
    size_t microMaskPoints = 0; // of those: the ones with a stored mask (MicroMesh::mask)
    size_t totalRamBytes = 0;
    size_t freeRamBytes = 0;    // available now
    bool unifiedMemory = false; // the GPU's buffers live in the same memory
    bool bufferStorage = true;  // GL_ARB_buffer_storage (Fast Upload's persistent mapping)
};

inline constexpr size_t kPerfBytesPerTriangle = 148;     // the scene, its BVH and normals
inline constexpr size_t kPerfGpuBytesPerTriangle = 16;   // the GPU's copy (counted only when it shares the memory)
inline constexpr size_t kPerfMicroBytesPerBase = 240;       // a base triangle under a micro level: the mesh, the level's tables, the GPU's
inline constexpr size_t kPerfMicroBytesPerPoint = 6;        // a fine point: its height and its shading
inline constexpr size_t kPerfMicroBytesPerPointShared = 10; // ... where the GPU's buffers lie in the same memory
inline constexpr size_t kPerfMicroMaskBytesPerPoint = 1;    // ... its mask, where the level has one (in the app's memory only)
inline constexpr size_t kPerfMicroFixedBytes = 500'000'000; // whatever the level's size: the app itself
inline constexpr size_t kPerfMicroFixedBytesShared = 900'000'000; // ... with the window's pictures in the same memory
inline constexpr size_t kPerfFloorTotalBytes = size_t(8) << 30; // under 8 GB the settings stay off whatever the mesh
inline constexpr double kPerfMaxShareOfFree = 0.6;       // the scene and the settings may take this much of what is free
inline constexpr double kPerfMaxShareOfTotal = 0.5;      // ... and this much of all memory

// Built-in graphics (Intel, AMD) use the computer's memory just as an Apple chip does.
inline bool perfSharesMemory(GpuKind kind) { return kind == GpuKind::Unified || kind == GpuKind::Integrated; }

// One Part's Micro level: `samples` fine points on each of its `base` triangles.
inline void perfAddMicro(PerfMachine& m, size_t base, size_t triangles, size_t samples, bool masked) {
    m.microTriangles += triangles;
    m.microBase += base;
    m.microPoints += base * samples;
    if (masked) m.microMaskPoints += base * samples;
}

// Bytes the scene needs with the wanted settings on, the benchmark's headroom excluded.
inline size_t perfWorkingSetBytes(const PerfMachine& m, const PerfFlags& f) {
    const double plain = double(m.sceneTriangles - std::min(m.sceneTriangles, m.microTriangles));
    double bytes = plain * double(kPerfBytesPerTriangle);
    if (m.unifiedMemory) bytes += plain * double(kPerfGpuBytesPerTriangle);
    if (m.microPoints)
        bytes += double(m.unifiedMemory ? kPerfMicroFixedBytesShared : kPerfMicroFixedBytes) + double(m.microBase) * double(kPerfMicroBytesPerBase) +
                 double(m.microPoints) * double(m.unifiedMemory ? kPerfMicroBytesPerPointShared : kPerfMicroBytesPerPoint) +
                 double(m.microMaskPoints) * double(kPerfMicroMaskBytesPerPoint);
    const double base = bytes;
    if (f.keepStrokesEditable) bytes += base * 0.40; // the replay's working set (App::keepStrokesEditable's guard, in numbers)
    if (f.backgroundPreview) bytes += base * 0.10;   // the preview's own copy of what the dabs touch
    if (f.fastUpload) bytes += double((size_t(2) * 48) << 20); // two persistent staging buffers (Renderer::bindStrokeUpload)
    return size_t(bytes);
}

// Why a setting is refused, in numbers (Preferences > Performance says it in the user's language).
struct PerfRefusal {
    enum class Why { Driver, SmallComputer, Free, Total };
    Why why = Why::Free;
    size_t need = 0; // what the scene takes with the setting on
    size_t may = 0;  // what it may take: a share ...
    size_t of = 0;   // ... of the free memory, or of all of it
};

struct PerfVerdict {
    PerfFlags allowed;                 // `wanted` less what is refused
    std::vector<std::string> reasons;  // one plain sentence per refused setting ("Keep Strokes Editable: ...")
    std::vector<PerfRefusal> refusals; // the same, in the same order
};

inline std::string perfGigabytes(size_t bytes) {
    char buf[32];
    const double gb = double(bytes) / double(size_t(1) << 30);
    if (gb < 0.95) std::snprintf(buf, sizeof buf, "%.0f MB", gb * 1024.0);
    else std::snprintf(buf, sizeof buf, gb < 9.95 ? "%.1f GB" : "%.0f GB", gb);
    return buf;
}

// The settings in `wanted` this machine and scene can carry. Order of refusal: the setting that costs the most memory goes
// first, so the cheap ones survive when only the expensive one does not fit.
inline PerfVerdict perfSafety(const PerfMachine& m, PerfFlags wanted) {
    PerfVerdict v;
    v.allowed = wanted;
    PerfRefusal because;
    auto refuse = [&](bool& flag, const char* name, const std::string& why) {
        flag = false;
        v.refusals.push_back(because);
        v.reasons.push_back(std::string(name) + ": " + why);
    };
    because.why = PerfRefusal::Why::Driver;
    if (wanted.fastUpload && !m.bufferStorage) refuse(v.allowed.fastUpload, "Fast Upload", "this graphics driver has no persistent buffers");
    if (m.totalRamBytes > 0 && m.totalRamBytes < kPerfFloorTotalBytes) {
        because = {PerfRefusal::Why::SmallComputer, 0, 0, m.totalRamBytes};
        const std::string why = "this computer has " + perfGigabytes(m.totalRamBytes) + " of memory; these settings need 8 GB or more";
        if (v.allowed.keepStrokesEditable) refuse(v.allowed.keepStrokesEditable, "Keep Strokes Editable", why);
        if (v.allowed.backgroundPreview) refuse(v.allowed.backgroundPreview, "Background Preview", why);
        if (v.allowed.fastUpload) refuse(v.allowed.fastUpload, "Fast Upload", why);
        return v;
    }
    auto fits = [&](const PerfFlags& f) {
        const size_t need = perfWorkingSetBytes(m, f);
        const bool freeOk = m.freeRamBytes == 0 || double(need) <= double(m.freeRamBytes) * kPerfMaxShareOfFree;
        const bool totalOk = m.totalRamBytes == 0 || double(need) <= double(m.totalRamBytes) * kPerfMaxShareOfTotal;
        return freeOk && totalOk;
    };
    // Drop the most expensive setting first until what is left fits.
    auto why = [&] { // (the tighter of the two limits)
        const size_t ofFree = size_t(double(m.freeRamBytes) * kPerfMaxShareOfFree), ofTotal = size_t(double(m.totalRamBytes) * kPerfMaxShareOfTotal);
        const bool free = m.freeRamBytes && (!m.totalRamBytes || ofFree <= ofTotal);
        because = {free ? PerfRefusal::Why::Free : PerfRefusal::Why::Total, perfWorkingSetBytes(m, v.allowed), free ? ofFree : ofTotal,
                   free ? m.freeRamBytes : m.totalRamBytes};
        return "needs about " + perfGigabytes(because.need) + ", and only " + perfGigabytes(because.may) + " of " +
               (free ? "the " + perfGigabytes(because.of) + " free may be used" : "this computer's " + perfGigabytes(because.of) + " may be used");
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
    return s;
}

// What a benchmark may suggest for this machine and scene: the settings worth turning on (a dense mesh: from 5M triangles
// up) that perfSafety lets through. Never more than the check allows, whatever the numbers said.
inline PerfFlags perfSuggestion(const PerfMachine& m, std::vector<std::string>* refused = nullptr) {
    PerfFlags want;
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
    return trial;
}

// What the start after a crash turns back off: the trial's settings that are still on.
inline PerfFlags perfRollback(const PerfFlags& current, const PerfFlags& trial) {
    PerfFlags off;
    off.keepStrokesEditable = current.keepStrokesEditable && trial.keepStrokesEditable;
    off.backgroundPreview = current.backgroundPreview && trial.backgroundPreview;
    off.fastUpload = current.fastUpload && trial.fastUpload;
    return off;
}

} // namespace sf
