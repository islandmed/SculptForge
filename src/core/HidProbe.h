// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// `sculptforge --hid-probe [vid:pid]` (macOS): a read-only diagnostic for a SpaceMouse that is listed but does not
// move (#110). For ten seconds it reads the device's raw input reports through a shared IOHIDManager (never seized,
// nothing sent to the device) next to what SDL's joystick API reports for the same device, and prints a short text a
// tester can paste into Discord. This file is the part without a device or an operating system: how a report is read
// as six axes / buttons, the bounded log of what arrived, and the text. The IOKit and SDL side is src/app/HidProbe.cpp.
//
// The reader is a parser surface for bytes from a device: every length is checked, the log is a fixed-size array,
// nothing is allocated from a device's numbers.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace sf {

// How a 3Dconnexion input report reads, by the layout every SpaceMouse that is not in driver mode uses (and the one
// spacenavd and Linux's hid-ids describe): report id 1 = translation X Y Z, id 2 = rotation Rx Ry Rz (three
// little-endian int16 each, about -350..350), id 3 = buttons (a bit mask). An operating system may hand the report
// with its id as the first byte or without; both are read and the result says which.
struct HidParsed {
    enum Kind { kUnknown, kTranslation, kRotation, kButtons } kind = kUnknown;
    bool idPrefixed = false;       // the bytes began with the report id
    std::array<int, 3> v{};        // the three values (kTranslation, kRotation)
    uint32_t buttons = 0;          // kButtons: bit n = button n
};
// `data` is the report as delivered, `len` its length. Never reads past `len`; a report too short for its kind is
// kUnknown.
HidParsed parseSpaceMouseReport(uint8_t reportId, const uint8_t* data, size_t len);

constexpr int kHidProbeMaxShown = 12;      // raw reports kept: the first twelve, plus the first of every other id (up to 16 ids)
constexpr int kHidProbeMaxHex = 12;        // bytes printed of each
constexpr size_t kHidProbeMaxChars = 1500; // the whole text (Discord takes 2000; leave room to paste around it)

// What arrived: the first reports in full, a count per report id, and the largest value seen on each of the six axes.
class HidProbeLog {
public:
    struct Shown {
        uint8_t id = 0;
        uint8_t len = 0; // the true length, up to 255
        std::array<uint8_t, kHidProbeMaxHex> bytes{};
        uint8_t stored = 0; // how many of `bytes` are valid
        HidParsed parsed;
        bool firstOfId = false; // the first report of its id (kept even when the first twelve are used up)
    };
    void add(uint8_t reportId, const uint8_t* data, size_t len);
    uint32_t total() const { return total_; }
    uint32_t count(uint8_t id) const { return counts_[id]; }
    uint8_t lastLen(uint8_t id) const { return lastLen_[id]; } // length of the latest report with this id
    const std::vector<Shown>& shown() const { return shown_; }
    // Largest |value| per axis (Tx Ty Tz Rx Ry Rz) over every parsed report, not just the printed ones.
    const std::array<int, 6>& peaks() const { return peaks_; }
    uint32_t buttonsSeen() const { return buttonsSeen_; } // OR of every button mask

private:
    uint32_t total_ = 0;
    std::array<uint32_t, 256> counts_{};
    std::array<uint8_t, 256> lastLen_{};
    std::vector<Shown> shown_ = std::vector<Shown>();
    std::array<int, 6> peaks_{};
    uint32_t buttonsSeen_ = 0;
};

// A device the IOHIDManager matched.
struct HidProbeDevice {
    uint16_t vendor = 0, product = 0;
    int usagePage = 0, usage = 0;
    std::string name;
    int deviceOpen = 0; // IOHIDDeviceOpen(kIOHIDOptionsTypeNone), an IOReturn (0 = opened, shared)
};

// What SDL's joystick API says about a device with the same ids.
struct HidProbeSdl {
    std::string name;
    uint16_t vendor = 0, product = 0;
    int axes = 0, buttons = 0;
    bool opened = false;
    std::string error;                  // when it could not be opened
    std::array<int, 6> minAxis{}, maxAxis{}; // the range each of the first six axes reached (-32768..32767)
    int buttonPresses = 0;
};

struct HidProbeResult {
    std::string version;       // "0.16.0"
    std::string os;            // "macOS"
    int managerOpen = 0;       // IOHIDManagerOpen(kIOHIDOptionsTypeNone): an IOReturn (0 = ok)
    int seconds = 10;
    std::vector<HidProbeDevice> devices;
    std::vector<HidProbeSdl> sdl;
    HidProbeLog log;
};

// "256f:c635" (hex, either case, optional 0x) -> ids. False for anything else.
bool parseVidPid(const std::string& text, uint16_t& vendor, uint16_t& product);

// The text to paste: at most kHidProbeMaxChars, whatever the device sent. Printable ASCII only (names are cleaned).
std::string formatHidProbe(const HidProbeResult& r);

} // namespace sf
