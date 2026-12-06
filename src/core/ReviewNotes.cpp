// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Forge Notes' forge-notes.json (core/ReviewPack.h): read with hard limits (it comes from outside), written back.
// On its own so the parser can be fuzzed alone (sanitizers + _GLIBCXX_ASSERTIONS) with only core/Json.cpp.
#include "core/ReviewPack.h"

#include "core/Json.h"
#include "core/Utf8Path.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace sf {
namespace {
namespace fs = std::filesystem;

bool writeNotesText(const fs::path& path, const std::string& text, std::string& error) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f || !f.write(text.data(), std::streamsize(text.size())) || !f.flush()) {
        error = "Can't write " + pathToUtf8(path.filename());
        return false;
    }
    return true;
}
} // namespace

namespace {

// Cuts UTF-8 text to at most `maxBytes` without splitting a character.
std::string cutUtf8(const std::string& s, size_t maxBytes) {
    if (s.size() <= maxBytes) return s;
    size_t n = maxBytes;
    while (n > 0 && (uint8_t(s[n]) & 0xC0) == 0x80) --n;
    return s.substr(0, n);
}

struct TextBudget {
    size_t left = 8u << 20; // cto 12-06: all text together, so a file of many long strings can't grow the tree
    bool over = false;
    std::string take(const Json& j, size_t max) {
        if (!j.isString()) return {};
        std::string s = cutUtf8(j.asString(), max);
        if (s.size() > left) {
            over = true;
            return {};
        }
        left -= s.size();
        return s;
    }
};

bool finiteIn(double v, double limit) { return std::isfinite(v) && std::fabs(v) <= limit; }

bool readVec3(const Json& j, glm::vec3& out) {
    if (!j.isArray() || j.size() != 3) return false;
    for (int i = 0; i < 3; ++i) {
        if (!j[size_t(i)].isNumber() || !finiteIn(j[size_t(i)].asNumber(), kReviewCoordMax)) return false;
        out[i] = float(j[size_t(i)].asNumber());
    }
    return true;
}

glm::vec3 unitOr(glm::vec3 n, glm::vec3 fallback) {
    const float len = glm::length(n);
    return len > 1e-6f && std::isfinite(len) ? n / len : fallback;
}

// "#rrggbb" only; anything else is the default red (cto 12-06).
uint32_t readColor(const Json& j) {
    if (!j.isString()) return 0xff4040;
    const std::string& s = j.asString();
    if (s.size() != 7 || s[0] != '#') return 0xff4040;
    uint32_t v = 0;
    for (size_t i = 1; i < 7; ++i) {
        const char c = s[i];
        const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return 0xff4040;
        v = v << 4 | uint32_t(d);
    }
    return v;
}

std::string colorText(uint32_t c) {
    char buf[8];
    std::snprintf(buf, sizeof buf, "#%06x", unsigned(c & 0xffffff));
    return buf;
}

Json vec3Json(glm::vec3 v) {
    Json a = Json::array();
    for (int i = 0; i < 3; ++i) a.push(double(v[i]));
    return a;
}

std::vector<std::string> readIds(const Json& j, size_t max, TextBudget& text) {
    std::vector<std::string> out;
    if (!j.isArray()) return out;
    for (const Json& e : j.items()) {
        if (out.size() >= max) break;
        if (e.isString()) out.push_back(text.take(e, kReviewShortMax));
    }
    return out;
}

const char* kindName(ReviewMark::Kind k) {
    switch (k) {
    case ReviewMark::Kind::Arrow: return "arrow";
    case ReviewMark::Kind::Circle: return "circle";
    case ReviewMark::Kind::Text: return "text";
    default: return "stroke";
    }
}

} // namespace

std::string reviewLabel(const std::string& text, size_t maxChars) {
    std::string out;
    size_t chars = 0;
    for (size_t i = 0; i < text.size() && chars < maxChars;) {
        const uint8_t c = uint8_t(text[i]);
        const size_t len = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
        if (i + len > text.size()) break;
        bool ok = c >= 0x20 && c != 0x7f;
        if (len == 1 && c >= 0x80) ok = false; // a stray continuation byte
        if (len == 2 && c == 0xC2 && uint8_t(text[i + 1]) < 0xA0) ok = false; // C1 controls
        for (size_t k = 1; k < len && ok; ++k) ok = (uint8_t(text[i + k]) & 0xC0) == 0x80;
        if (ok) {
            out.append(text, i, len);
            ++chars;
        }
        i += len;
    }
    return out;
}

bool parseReviewFeedback(const std::string& text, ReviewFeedback& out, std::string& error, size_t* skipped) {
    out = {};
    size_t bad = 0;
    if (text.size() > kReviewFeedbackMaxBytes) {
        error = "The Forge Notes file is too big (over 32 MB)";
        return false;
    }
    Json j;
    if (!Json::parseStrict(text, j, error)) {
        error = "Not a Forge Notes file: " + error;
        return false;
    }
    if (!j.isObject() || !j["format"].isString() || j["format"].asString() != "sculptforge-forge-notes") {
        error = "Not a Forge Notes file";
        return false;
    }
    if (!j["version"].isNumber() || j["version"].asNumber() != 1.0) {
        error = "These Forge Notes are from a newer SculptForge (format version " +
                (j["version"].isNumber() ? std::to_string(int(std::clamp(j["version"].asNumber(), -1e6, 1e6))) : std::string("?")) + ")";
        return false;
    }
    const Json& pins = j["pins"];
    const Json& marks = j["marks"];
    const Json& views = j["views"];
    if (pins.size() > kReviewMaxPins || marks.size() > kReviewMaxMarks || views.size() > kReviewMaxViews) {
        error = "The Forge Notes file has too many items";
        return false;
    }
    TextBudget budget;
    out.pack = budget.take(j["pack"], kReviewShortMax);
    out.title = budget.take(j["title"], kReviewShortMax);
    out.reviewer = budget.take(j["reviewer"], kReviewShortMax);
    out.saved = budget.take(j["saved"], kReviewShortMax);

    if (pins.isArray())
        for (const Json& p : pins.items()) {
            ReviewPin pin;
            if (!p.isObject() || !readVec3(p["position"], pin.position)) {
                ++bad;
                continue;
            }
            glm::vec3 n(0.0f, 1.0f, 0.0f);
            if (readVec3(p["normal"], n)) pin.normal = unitOr(n, pin.normal);
            pin.id = budget.take(p["id"], kReviewShortMax);
            pin.part = budget.take(p["part"], kReviewShortMax);
            pin.resolved = p["resolved"].asBool(false);
            const Json& thread = p["thread"];
            if (thread.size() > kReviewMaxComments) {
                error = "A pin in the Forge Notes file has too many comments";
                return false;
            }
            if (thread.isArray())
                for (const Json& c : thread.items()) {
                    if (!c.isObject()) continue;
                    ReviewComment rc{budget.take(c["author"], kReviewShortMax), budget.take(c["created"], kReviewShortMax),
                                     budget.take(c["text"], kReviewTextMax)};
                    if (!rc.text.empty()) pin.thread.push_back(std::move(rc));
                }
            out.pins.push_back(std::move(pin));
        }

    size_t points = 0;
    if (marks.isArray())
        for (const Json& m : marks.items()) {
            ReviewMark mark;
            if (!m.isObject() || !m["kind"].isString()) {
                ++bad;
                continue;
            }
            const std::string& kind = m["kind"].asString();
            if (kind == "stroke") mark.kind = ReviewMark::Kind::Stroke;
            else if (kind == "arrow") mark.kind = ReviewMark::Kind::Arrow;
            else if (kind == "circle") mark.kind = ReviewMark::Kind::Circle;
            else if (kind == "text") mark.kind = ReviewMark::Kind::Text;
            else {
                ++bad;
                continue;
            }
            const Json& pts = m["points"];
            const size_t count = pts.isArray() ? pts.size() / 3 : 0;
            if (!pts.isArray() || pts.size() % 3 != 0 || count == 0) {
                ++bad;
                continue;
            }
            points += count;
            if (points > kReviewMaxPoints) {
                error = "The Forge Notes file has too many markup points";
                return false;
            }
            bool ok = true;
            mark.points.reserve(count);
            for (size_t i = 0; i < count && ok; ++i) {
                glm::vec3 v;
                for (int c = 0; c < 3 && ok; ++c) {
                    const Json& e = pts[i * 3 + size_t(c)];
                    ok = e.isNumber() && finiteIn(e.asNumber(), kReviewCoordMax);
                    if (ok) v[c] = float(e.asNumber());
                }
                mark.points.push_back(v);
            }
            const size_t need = mark.kind == ReviewMark::Kind::Arrow ? 2 : 1;
            if (!ok || mark.points.size() < need) {
                ++bad;
                continue;
            }
            if (mark.kind == ReviewMark::Kind::Arrow) mark.points.resize(2);
            if (mark.kind == ReviewMark::Kind::Text) mark.points.resize(1);
            // (a circle: its centre, then the ring as it lies on the surface, when the page laid it there)
            glm::vec3 n(0.0f, 1.0f, 0.0f);
            if (readVec3(m["normal"], n)) mark.normal = unitOr(n, mark.normal);
            const double radius = m["radius"].asNumber(0.0);
            mark.radius = finiteIn(radius, kReviewCoordMax) ? float(std::fabs(radius)) : 0.0f;
            if (mark.kind == ReviewMark::Kind::Circle && mark.radius <= 0.0f) {
                ++bad;
                continue;
            }
            if (mark.kind == ReviewMark::Kind::Stroke && m["widths"].isArray() && m["widths"].size() == mark.points.size()) {
                mark.widths.reserve(mark.points.size());
                for (const Json& w : m["widths"].items())
                    mark.widths.push_back(w.isNumber() && std::isfinite(w.asNumber()) ? float(std::clamp(w.asNumber(), 0.05, 1.0)) : 1.0f);
            }
            const double width = m["width"].asNumber(3.0);
            mark.width = std::isfinite(width) ? float(std::clamp(width, 1.0, 24.0)) : 3.0f;
            mark.id = budget.take(m["id"], kReviewShortMax);
            mark.author = budget.take(m["author"], kReviewShortMax);
            mark.created = budget.take(m["created"], kReviewShortMax);
            mark.color = readColor(m["color"]);
            mark.text = budget.take(m["text"], kReviewTextMax);
            if (mark.kind == ReviewMark::Kind::Text && mark.text.empty()) {
                ++bad;
                continue;
            }
            out.marks.push_back(std::move(mark));
        }

    if (views.isArray())
        for (const Json& v : views.items()) {
            ReviewView view;
            if (!v.isObject() || !readVec3(v["target"], view.target)) {
                ++bad;
                continue;
            }
            // Applying a view must never break the camera (cto 12-06): finite, a real distance, a sane field of view.
            const double yaw = v["yaw"].asNumber(0.0), pitch = v["pitch"].asNumber(0.0);
            const double dist = v["distance"].asNumber(1.0), fov = v["fov"].asNumber(45.0);
            if (!std::isfinite(yaw) || !std::isfinite(pitch) || !std::isfinite(dist) || !(dist > 1e-6) || dist >= 1e7 ||
                !std::isfinite(fov)) {
                ++bad;
                continue;
            }
            view.yaw = float(std::remainder(yaw, 2.0 * 3.14159265358979));
            view.pitch = float(std::clamp(pitch, -1.55, 1.55));
            view.distance = float(dist);
            view.fovY = float(std::clamp(fov, 1.0, 179.0) * 3.14159265358979 / 180.0);
            view.id = budget.take(v["id"], kReviewShortMax);
            view.name = budget.take(v["name"], kReviewShortMax);
            view.author = budget.take(v["author"], kReviewShortMax);
            view.marks = readIds(v["marks"], kReviewMaxMarks, budget);
            view.pins = readIds(v["pins"], kReviewMaxPins, budget);
            out.views.push_back(std::move(view));
        }

    if (budget.over) {
        out = {};
        error = "The Forge Notes file has too much text";
        return false;
    }
    if (skipped) *skipped = bad;
    return true;
}

bool loadReviewFeedback(const std::string& path, ReviewFeedback& out, std::string& error, size_t* skipped) {
    const fs::path p = pathFromUtf8(path);
    std::error_code ec;
    const auto size = fs::file_size(p, ec);
    if (ec) {
        error = "Can't open " + fileNameUtf8(path);
        return false;
    }
    if (size > kReviewFeedbackMaxBytes) {
        error = "The Forge Notes file is too big (over 32 MB)";
        return false;
    }
    std::ifstream f(p, std::ios::binary);
    if (!f) {
        error = "Can't open " + fileNameUtf8(path);
        return false;
    }
    std::string text;
    text.resize(size_t(size));
    if (size && !f.read(text.data(), std::streamsize(size))) {
        error = "Can't read " + fileNameUtf8(path);
        return false;
    }
    return parseReviewFeedback(text, out, error, skipped);
}

std::string reviewFeedbackJson(const ReviewFeedback& fb) {
    Json j = Json::object();
    j.set("format", "sculptforge-forge-notes");
    j.set("version", 1);
    j.set("pack", fb.pack);
    j.set("title", fb.title);
    j.set("reviewer", fb.reviewer);
    j.set("saved", fb.saved);
    Json pins = Json::array();
    for (const auto& p : fb.pins) {
        Json o = Json::object();
        o.set("id", p.id);
        o.set("part", p.part);
        o.set("position", vec3Json(p.position));
        o.set("normal", vec3Json(p.normal));
        o.set("resolved", p.resolved);
        Json thread = Json::array();
        for (const auto& c : p.thread) {
            Json t = Json::object();
            t.set("author", c.author);
            t.set("created", c.created);
            t.set("text", c.text);
            thread.push(std::move(t));
        }
        o.set("thread", std::move(thread));
        pins.push(std::move(o));
    }
    j.set("pins", std::move(pins));
    Json marks = Json::array();
    for (const auto& m : fb.marks) {
        Json o = Json::object();
        o.set("id", m.id);
        o.set("kind", kindName(m.kind));
        o.set("author", m.author);
        o.set("created", m.created);
        o.set("color", colorText(m.color));
        Json pts = Json::array();
        for (const auto& p : m.points)
            for (int c = 0; c < 3; ++c) pts.push(double(p[c]));
        o.set("points", std::move(pts));
        o.set("normal", vec3Json(m.normal));
        if (m.kind == ReviewMark::Kind::Circle) o.set("radius", double(m.radius));
        o.set("width", double(m.width));
        if (!m.widths.empty() && m.widths.size() == m.points.size()) {
            Json ws = Json::array();
            for (const float w : m.widths) ws.push(double(w));
            o.set("widths", std::move(ws));
        }
        if (m.kind == ReviewMark::Kind::Text) o.set("text", m.text);
        marks.push(std::move(o));
    }
    j.set("marks", std::move(marks));
    Json views = Json::array();
    for (const auto& v : fb.views) {
        Json o = Json::object();
        o.set("id", v.id);
        o.set("name", v.name);
        o.set("author", v.author);
        o.set("target", vec3Json(v.target));
        o.set("yaw", double(v.yaw));
        o.set("pitch", double(v.pitch));
        o.set("distance", double(v.distance));
        o.set("fov", double(v.fovY * 180.0f / 3.14159265f));
        Json ms = Json::array(), ps = Json::array();
        for (const auto& id : v.marks) ms.push(id);
        for (const auto& id : v.pins) ps.push(id);
        o.set("marks", std::move(ms));
        o.set("pins", std::move(ps));
        views.push(std::move(o));
    }
    j.set("views", std::move(views));
    return j.dump(true);
}

bool saveReviewFeedback(const std::string& path, const ReviewFeedback& feedback, std::string& error) {
    const fs::path p = pathFromUtf8(path);
    fs::path temp = p;
    temp += ".tmp";
    if (!writeNotesText(temp, reviewFeedbackJson(feedback), error)) return false;
    std::error_code ec;
    fs::rename(temp, p, ec);
    if (ec) {
        fs::remove(temp, ec);
        error = "Can't write " + fileNameUtf8(path);
        return false;
    }
    return true;
}

} // namespace sf
