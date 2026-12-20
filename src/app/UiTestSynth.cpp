// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Human-like strokes in UI tests (core/StrokeSynth.h), and seed sweeps that run a scenario for many seeds as a
// property test (docs/testing-flow.md, "Human-like strokes and seed sweeps").
//
//   stroke_synth U0 V0 U1 V1 [U V ...] [seed=N] [profile=mouse|pen] [stop=smooth|abrupt] [seconds=S] [pressure=P]
//                [tremor=PX] [overshoot=F]
//                            a stroke through the waypoints (points on the model, as for stroke) as a hand makes it:
//                            minimum-jerk path with a slight bow and a skewed speed profile, 8-12 Hz tremor, samples
//                            4-16 ms apart (each event carries its sample's time), then an overshoot and its correction
//                            (smooth, the default) or a release at speed (abrupt). profile=mouse (the default) sends
//                            whole-pixel mouse moves; pen sends pen samples (motion, then pressure) with the pressure
//                            ramping in and out around P (default 0.7) with noise. A sample plays in the frame its time
//                            falls in (the script's frames are 1/60 s), so a frame gets 1-4 mouse or ~4 pen samples. The
//                            same seed gives the same samples on every platform (tests/test_stroke_synth.cpp); where they
//                            land depends on the view. Values: synth_samples, synth_end_speed (px/s at the release),
//                            synth_hash (the stream's hash, low 24 bits)
//   sweep FROM TO | LINE | LINE ...   the LINEs once per seed FROM..TO, {seed} in them replaced by the seed. Each seed is
//                            a generated case: a failure names the seed ("seed 17: ..."), the next seed runs, and the
//                            failing seed's lines go to --ui-out/replay-*.sfui. SF_SWEEP_SEEDS=N runs N seeds from FROM
//                            instead (the night window's long sweep: tests/ui/stroke_synth_sweep.sfui in CMakeLists.txt)
// Values (the active Part's mesh): folded_edges (edges whose two triangles face more than 120 degrees apart: a fold or a
// flip), spike_verts (vertices further from their neighbours' centre than 2.5 times their mean edge: a needle),
// last_stroke_ms (the last finished stroke's sculpting time: dabs, normals, BVH, dynamic topology).
#include "app/App.h"
#include "app/Demo.h"
#include "core/StrokeSynth.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>

namespace sf {

std::string restOfLine(const std::string& line, int skip); // (UiTest.cpp)

namespace {

// Edges (as vertex pairs) whose two triangles' normals point more than 120 degrees apart.
size_t foldedEdges(const Mesh& m) {
    const size_t nt = m.triangles.size();
    std::vector<glm::vec3> normal(nt);
    for (size_t t = 0; t < nt; ++t) {
        const glm::uvec3 f = m.triangles[t];
        if (f.x >= m.positions.size() || f.y >= m.positions.size() || f.z >= m.positions.size()) continue;
        const glm::vec3 n = glm::cross(m.positions[f.y] - m.positions[f.x], m.positions[f.z] - m.positions[f.x]);
        const float len = glm::length(n);
        normal[t] = len > 0.0f ? n / len : glm::vec3(0.0f);
    }
    struct Edge {
        uint64_t key;
        uint32_t tri;
    };
    std::vector<Edge> edges;
    edges.reserve(nt * 3);
    for (size_t t = 0; t < nt; ++t) {
        const glm::uvec3 f = m.triangles[t];
        const uint32_t v[3] = {f.x, f.y, f.z};
        for (int k = 0; k < 3; ++k) {
            const uint64_t a = std::min(v[k], v[(k + 1) % 3]), b = std::max(v[k], v[(k + 1) % 3]);
            edges.push_back({(a << 32) | b, uint32_t(t)});
        }
    }
    std::sort(edges.begin(), edges.end(), [](const Edge& x, const Edge& y) { return x.key < y.key; });
    size_t folded = 0;
    for (size_t i = 0; i + 1 < edges.size(); ++i)
        if (edges[i].key == edges[i + 1].key && glm::dot(normal[edges[i].tri], normal[edges[i + 1].tri]) < -0.5f) ++folded;
    return folded;
}

// Vertices further from the centre of their neighbours than 2.5 times their mean edge length (a needle sticking out
// or in; a smooth surface, a crease's floor or a ridge stays well under 1).
size_t spikeVerts(const Mesh& m) {
    const size_t nv = m.positions.size();
    std::vector<glm::dvec3> sum(nv, glm::dvec3(0.0));
    std::vector<double> edge(nv, 0.0);
    std::vector<uint32_t> count(nv, 0);
    for (const glm::uvec3& f : m.triangles) {
        const uint32_t v[3] = {f.x, f.y, f.z};
        if (v[0] >= nv || v[1] >= nv || v[2] >= nv) continue;
        for (int k = 0; k < 3; ++k) { // each neighbour twice on a closed surface: the centre is the same
            const uint32_t a = v[k], b = v[(k + 1) % 3], c = v[(k + 2) % 3];
            sum[a] += glm::dvec3(m.positions[b]) + glm::dvec3(m.positions[c]);
            edge[a] += double(glm::length(m.positions[b] - m.positions[a])) + double(glm::length(m.positions[c] - m.positions[a]));
            count[a] += 2;
        }
    }
    size_t spikes = 0;
    for (size_t i = 0; i < nv; ++i) {
        if (count[i] < 6) continue; // (a loose or boundary-corner vertex)
        const glm::dvec3 centre = sum[i] / double(count[i]);
        const double mean = edge[i] / double(count[i]);
        if (mean > 0.0 && glm::length(glm::dvec3(m.positions[i]) - centre) > 2.5 * mean) ++spikes;
    }
    return spikes;
}

} // namespace

double Demo::querySynth(const std::string& name, bool& known) const {
    known = true;
    if (name == "folded_edges") return double(foldedEdges(app_.doc_.mesh));
    if (name == "spike_verts") return double(spikeVerts(app_.doc_.mesh));
    if (name == "last_stroke_ms") {
        const SculptTimings& s = app_.perf_.lastStroke;
        return s.kernelMs + s.normalsMs + s.bvhMs + s.remeshMs;
    }
    if (name == "synth_samples") return double(synthSamples_);
    if (name == "synth_end_speed") return synthEndSpeed_;
    if (name == "synth_hash") return double(synthHash_ & 0xffffffu);
    known = false;
    return 0.0;
}

bool Demo::parseSynthStep(int line, const std::vector<std::string>& w, std::string& error, bool& handled) {
    const std::string& verb = w[0];
    if (verb == "sweep") {
        handled = true;
        // sweep FROM TO | LINE | LINE ...
        const std::string rest = restOfLine(lineText_, 3);
        if (w.size() < 5 || rest.rfind("| ", 0) != 0) {
            error = "'sweep' needs FROM TO | LINE [| LINE ...]";
            return false;
        }
        std::vector<std::string> body;
        for (size_t at = 2;;) {
            const size_t bar = rest.find(" | ", at);
            body.push_back(rest.substr(at, bar == std::string::npos ? std::string::npos : bar - at));
            if (bar == std::string::npos) break;
            at = bar + 3;
        }
        const long from = std::strtol(w[1].c_str(), nullptr, 10);
        long to = std::strtol(w[2].c_str(), nullptr, 10);
        if (const char* n = std::getenv("SF_SWEEP_SEEDS"); n && std::atol(n) > 0) to = from + std::atol(n) - 1;
        if (to < from || to - from > 100000) {
            error = "'sweep' needs FROM <= TO";
            return false;
        }
        const std::string saved = lineText_;
        for (long seed = from; seed <= to; ++seed) {
            std::vector<std::string> lines;
            for (std::string l : body) {
                for (size_t at = l.find("{seed}"); at != std::string::npos; at = l.find("{seed}", at))
                    l.replace(at, 6, std::to_string(seed));
                lines.push_back(l);
            }
            if (!addCase(line, "seed " + std::to_string(seed), nullptr, lines, error)) return false;
        }
        lineText_ = saved;
        return true;
    }
    if (verb != "stroke_synth") return true;
    handled = true;

    StrokeSynthParams params;
    std::vector<float> uv;
    for (size_t i = 1; i < w.size(); ++i) {
        const std::string& a = w[i];
        const size_t eq = a.find('=');
        if (eq == std::string::npos) {
            char* end = nullptr;
            const float v = std::strtof(a.c_str(), &end);
            if (end == a.c_str() || *end) {
                error = "stroke_synth: '" + a + "' is neither a number nor KEY=VALUE";
                return false;
            }
            uv.push_back(v);
            continue;
        }
        const std::string key = a.substr(0, eq), value = a.substr(eq + 1);
        if (key == "seed") params.seed = std::strtoull(value.c_str(), nullptr, 10);
        else if (key == "profile" && (value == "mouse" || value == "pen")) params.profile = value == "pen" ? SynthProfile::Pen : SynthProfile::Mouse;
        else if (key == "stop" && (value == "smooth" || value == "abrupt")) params.stop = value == "abrupt" ? SynthStop::Abrupt : SynthStop::Smooth;
        else if (key == "seconds") params.seconds = std::strtod(value.c_str(), nullptr);
        else if (key == "pressure") params.pressure = std::strtod(value.c_str(), nullptr);
        else if (key == "tremor") params.tremorPx = std::strtod(value.c_str(), nullptr);
        else if (key == "overshoot") params.overshoot = std::strtod(value.c_str(), nullptr);
        else {
            error = "stroke_synth: unknown option '" + a + "' (seed=, profile=mouse|pen, stop=smooth|abrupt, seconds=, pressure=, tremor=, overshoot=)";
            return false;
        }
    }
    if (uv.size() < 4 || uv.size() % 2) {
        error = "stroke_synth needs at least two waypoints U V (fractions of the model's on-screen bounds)";
        return false;
    }
    const bool pen = params.profile == SynthProfile::Pen;
    auto stream = std::make_shared<StrokeSynthResult>();
    run([this, stream, params, uv]() mutable { // (where the waypoints are on screen now, as stroke finds them)
        for (size_t i = 0; i + 1 < uv.size(); i += 2) {
            const ImVec2 p = onModel(uv[i], uv[i + 1]);
            params.waypoints.push_back({double(p.x), double(p.y)});
        }
        *stream = synthesizeStroke(params);
        synthSamples_ = stream->samples.size();
        synthEndSpeed_ = stream->endSpeed;
        synthHash_ = stream->hash;
    });
    // Glide (or hover) to the first sample, as stroke and pen_stroke do.
    auto from = std::make_shared<ImVec2>();
    steps_.push_back([this, stream, from, pen](float t) {
        if (stream->samples.empty()) return true;
        const float glide = pen ? 0.25f : 0.35f;
        if (t == 0.0f) {
            *from = pen && penIn_ ? penAt_ : mouse_;
            if (pen && !penIn_) penProximity(true);
        }
        const SynthSample& s = stream->samples.front();
        const float k = std::min(t / glide, 1.0f), u = k * k * (3.0f - 2.0f * k);
        const float x = from->x + (s.x - from->x) * u, y = from->y + (s.y - from->y) * u;
        if (pen) penMove(x, y);
        else mouseMotion(x, y);
        return t >= glide;
    });
    auto next = std::make_shared<size_t>(0);
    auto base = std::make_shared<uint64_t>(0);
    steps_.push_back([this, stream, next, base, pen, line](float t) {
        const auto& s = stream->samples;
        if (s.empty()) {
            fail(line, "stroke_synth made no samples");
            return true;
        }
        if (*next == 0) *base = SDL_GetTicksNS();
        const int64_t now = int64_t(double(t) * 1e6 + 0.5);
        for (; *next < s.size() && (s[*next].us <= now || *next == 0); ++*next) {
            const SynthSample& q = s[*next];
            eventNs_ = *base + uint64_t(q.us) * 1000u;
            if (*next == 0) { // the press, on the first sample
                if (pen) {
                    penMove(q.x, q.y);
                    penTouch(true, false);
                    penPressure(q.pressure); // (the first pressure sample comes after the touch)
                } else {
                    mouseMotion(q.x, q.y);
                    mouseButton(true, SDL_BUTTON_LEFT);
                }
                continue;
            }
            if (pen) {
                penMove(q.x, q.y); // (each sample as SDL sends it: the motion, then its pressure)
                penPressure(q.pressure);
            } else {
                mouseMotion(q.x, q.y);
            }
        }
        const bool done = *next >= s.size();
        if (done) { // the release, right after the last sample (an abrupt stop lifts while still moving)
            if (pen) {
                penTouch(false, false);
                penPressure(0.0f);
            } else {
                mouseButton(false, SDL_BUTTON_LEFT);
            }
            *next = 0;
        }
        eventNs_ = 0;
        return done;
    });
    run([this] { SDL_SetModState(held_); });
    wait(0.1f);
    return true;
}

} // namespace sf
