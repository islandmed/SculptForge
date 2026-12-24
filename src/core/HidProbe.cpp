// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The device-free part of `sculptforge --hid-probe` (#110): see core/HidProbe.h.
#include "core/HidProbe.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace sf {

namespace {

int16_t le16(const uint8_t* p) { return int16_t(uint16_t(p[0]) | uint16_t(p[1]) << 8); }

std::string clean(const std::string& s, size_t maxLen) { // printable ASCII, no quotes: a device's name is not trusted
    std::string out;
    for (char c : s) {
        if (out.size() >= maxLen) break;
        out += (c >= 0x20 && c < 0x7f && c != '"') ? c : '?';
    }
    return out;
}

void put(std::string& out, const char* fmt, int a = 0, int b = 0, int c = 0, int d = 0, int e = 0, int f = 0) {
    char buf[200];
    std::snprintf(buf, sizeof buf, fmt, a, b, c, d, e, f);
    out += buf;
}

} // namespace

HidParsed parseSpaceMouseReport(uint8_t reportId, const uint8_t* data, size_t len) {
    HidParsed p;
    if (!data || len == 0) return p;
    size_t off = 0;
    // With the id as the first byte the payload is one byte shorter than the report; a 1-2 byte button report may be
    // just the id and the mask, so the id is only dropped when the first byte is the id and the payload still fits.
    const size_t need = (reportId == 1 || reportId == 2) ? 6 : 1;
    if (data[0] == reportId && len >= need + 1) {
        off = 1;
        p.idPrefixed = true;
    }
    if (len < off + need) return p;
    if (reportId == 1 || reportId == 2) {
        p.kind = reportId == 1 ? HidParsed::kTranslation : HidParsed::kRotation;
        for (size_t i = 0; i < 3; ++i) p.v[i] = le16(data + off + 2 * i);
    } else if (reportId == 3) {
        p.kind = HidParsed::kButtons;
        for (size_t i = 0; i < 4 && off + i < len; ++i) p.buttons |= uint32_t(data[off + i]) << (8 * i);
    }
    return p;
}

void HidProbeLog::add(uint8_t reportId, const uint8_t* data, size_t len) {
    if (!data) len = 0;
    ++total_;
    const bool first = counts_[reportId] == 0;
    if (counts_[reportId] != UINT32_MAX) ++counts_[reportId];
    lastLen_[reportId] = uint8_t(std::min<size_t>(len, 255));
    const HidParsed parsed = parseSpaceMouseReport(reportId, data, len);
    if (parsed.kind == HidParsed::kTranslation || parsed.kind == HidParsed::kRotation) {
        const size_t base = parsed.kind == HidParsed::kTranslation ? 0 : 3;
        for (size_t i = 0; i < 3; ++i) peaks_[base + i] = std::max(peaks_[base + i], std::abs(parsed.v[i]));
    } else if (parsed.kind == HidParsed::kButtons) {
        buttonsSeen_ |= parsed.buttons;
    }
    // The first twelve, then only the first of an id not seen yet (an id the device rarely sends still shows its bytes).
    if (int(shown_.size()) >= kHidProbeMaxShown && !(first && int(shown_.size()) < kHidProbeMaxShown + 16)) return;
    Shown s;
    s.firstOfId = first;
    s.id = reportId;
    s.len = uint8_t(std::min<size_t>(len, 255));
    s.stored = uint8_t(std::min<size_t>(len, s.bytes.size()));
    for (size_t i = 0; i < s.stored; ++i) s.bytes[i] = data[i];
    s.parsed = parsed;
    shown_.push_back(s);
}

bool parseVidPid(const std::string& text, uint16_t& vendor, uint16_t& product) {
    const size_t colon = text.find(':');
    if (colon == std::string::npos || colon == 0 || colon + 1 >= text.size()) return false;
    auto hex = [](const std::string& s, uint16_t& out) {
        std::string t = s;
        if (t.size() > 2 && t[0] == '0' && (t[1] == 'x' || t[1] == 'X')) t = t.substr(2);
        if (t.empty() || t.size() > 4) return false;
        unsigned v = 0;
        for (char c : t) {
            unsigned d;
            if (c >= '0' && c <= '9') d = unsigned(c - '0');
            else if (c >= 'a' && c <= 'f') d = unsigned(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') d = unsigned(c - 'A' + 10);
            else return false;
            v = v * 16 + d;
        }
        out = uint16_t(v);
        return true;
    };
    uint16_t v = 0, p = 0;
    if (!hex(text.substr(0, colon), v) || !hex(text.substr(colon + 1), p)) return false;
    vendor = v;
    product = p;
    return true;
}

std::string formatHidProbe(const HidProbeResult& r) {
    std::string head, mid, tail;
    head += "hid-probe " + clean(r.version, 24) + " " + clean(r.os, 16) + " " + std::to_string(r.seconds) + "s\n";
    put(head, "IOHID: %d matched, manager open=0x%x (shared)\n", int(r.devices.size()), r.managerOpen);
    for (size_t i = 0; i < r.devices.size() && i < 4; ++i) {
        const HidProbeDevice& d = r.devices[i];
        char buf[160];
        std::snprintf(buf, sizeof buf, " %04x:%04x p%d/u%d \"%s\" open=0x%x\n", d.vendor, d.product, d.usagePage, d.usage,
                      clean(d.name, 28).c_str(), d.deviceOpen);
        head += buf;
    }

    mid += "reports: " + std::to_string(r.log.total()) + " total; id:count/len";
    int ids = 0;
    for (int id = 0; id < 256 && ids < 16; ++id)
        if (r.log.count(uint8_t(id))) {
            mid += " " + std::to_string(id) + ":" + std::to_string(r.log.count(uint8_t(id))) + "/" +
                   std::to_string(int(r.log.lastLen(uint8_t(id))));
            ++ids;
        }
    if (!ids) mid += " none";
    mid += "\n";
    const auto& pk = r.log.peaks();
    put(mid, "peak |T| %d %d %d |R| %d %d %d", pk[0], pk[1], pk[2], pk[3], pk[4], pk[5]);
    put(mid, " btn 0x%x\n", int(r.log.buttonsSeen()));

    for (size_t i = 0; i < r.sdl.size() && i < 3; ++i) {
        const HidProbeSdl& s = r.sdl[i];
        char buf[220];
        std::snprintf(buf, sizeof buf, "SDL \"%s\" %04x:%04x ax%d btn%d %s", clean(s.name, 28).c_str(), s.vendor, s.product,
                      s.axes, s.buttons, s.opened ? "opened" : clean("not opened: " + s.error, 40).c_str());
        tail += buf;
        if (s.opened) {
            tail += " range";
            for (int a = 0; a < 6 && a < s.axes; ++a) {
                std::snprintf(buf, sizeof buf, " %d..%d", s.minAxis[size_t(a)], s.maxAxis[size_t(a)]);
                tail += buf;
            }
            put(tail, " presses %d", s.buttonPresses);
        }
        tail += "\n";
    }
    if (r.sdl.empty()) tail += "SDL: no matching joystick\n";

    // The raw reports fill what is left, one line each: "id len hex | parsed".
    std::string raw;
    const size_t room = kHidProbeMaxChars > head.size() + mid.size() + tail.size() + 8
                            ? kHidProbeMaxChars - head.size() - mid.size() - tail.size() - 8
                            : 0;
    // The first report of each id come first (every id's bytes), then the rest in arrival order.
    std::vector<const HidProbeLog::Shown*> order;
    for (const HidProbeLog::Shown& s : r.log.shown())
        if (s.firstOfId) order.push_back(&s);
    for (const HidProbeLog::Shown& s : r.log.shown())
        if (!s.firstOfId) order.push_back(&s);
    for (const HidProbeLog::Shown* sp : order) {
        const HidProbeLog::Shown& s = *sp;
        std::string line = "#" + std::to_string(int(s.id)) + " L" + std::to_string(int(s.len)) + " ";
        for (size_t i = 0; i < s.stored; ++i) {
            char h[4];
            std::snprintf(h, sizeof h, "%02x", s.bytes[i]);
            line += h;
        }
        if (s.len > s.stored) line += "+";
        switch (s.parsed.kind) {
        case HidParsed::kTranslation:
        case HidParsed::kRotation:
            put(line, s.parsed.kind == HidParsed::kTranslation ? " T %d %d %d" : " R %d %d %d", s.parsed.v[0], s.parsed.v[1],
                s.parsed.v[2]);
            line += s.parsed.idPrefixed ? " (id first)" : " (no id)";
            break;
        case HidParsed::kButtons:
            put(line, " B 0x%x", int(s.parsed.buttons));
            break;
        default:
            line += " ?";
        }
        line += "\n";
        if (raw.size() + line.size() > room) break;
        raw += line;
    }
    std::string out = head + mid + raw + tail;
    if (out.size() > kHidProbeMaxChars) out.resize(kHidProbeMaxChars);
    return out;
}

} // namespace sf
