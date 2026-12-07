// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// `sculptforge --hid-probe` (#110): reading 3Dconnexion input reports as six axes and buttons, the bounded log, the
// vid:pid argument and the text a tester pastes (at most 1500 characters, whatever a device sends). Synthetic
// reports only: no hardware.
#include "TestHarness.h"

#include "core/HidProbe.h"

using namespace sf;

namespace {
// A report with its id first, then three little-endian int16.
std::vector<uint8_t> withId(uint8_t id, int a, int b, int c) {
    std::vector<uint8_t> v{id};
    for (int x : {a, b, c}) {
        v.push_back(uint8_t(x & 0xff));
        v.push_back(uint8_t((x >> 8) & 0xff));
    }
    return v;
}
} // namespace

TEST(hidprobe_parse_translation_and_rotation) {
    const auto t = withId(1, 120, -350, 7);
    const HidParsed p = parseSpaceMouseReport(1, t.data(), t.size());
    CHECK(p.kind == HidParsed::kTranslation);
    CHECK(p.idPrefixed);
    CHECK(p.v[0] == 120 && p.v[1] == -350 && p.v[2] == 7);
    const auto r = withId(2, -1, 2, -300);
    const HidParsed q = parseSpaceMouseReport(2, r.data(), r.size());
    CHECK(q.kind == HidParsed::kRotation && q.v[2] == -300);
    // The same bytes without the id first (six bytes): read from the start.
    const HidParsed bare = parseSpaceMouseReport(1, t.data() + 1, 6);
    CHECK(bare.kind == HidParsed::kTranslation && !bare.idPrefixed);
    CHECK(bare.v[0] == 120 && bare.v[1] == -350);
}

TEST(hidprobe_parse_buttons_and_unknown) {
    const uint8_t b[] = {3, 0x05, 0x00, 0x00}; // id, buttons 0 and 2
    const HidParsed p = parseSpaceMouseReport(3, b, sizeof b);
    CHECK(p.kind == HidParsed::kButtons && p.buttons == 5u);
    const uint8_t b3[] = {0x06, 0x01, 0x00}; // 24-bit report, no id: three mask bytes
    CHECK(parseSpaceMouseReport(3, b3, sizeof b3).buttons == 0x106u);
    const uint8_t other[] = {4, 9};
    CHECK(parseSpaceMouseReport(4, other, sizeof other).kind == HidParsed::kUnknown);
}

TEST(hidprobe_parse_is_bounded) {
    const uint8_t two[] = {1, 0xff};
    CHECK(parseSpaceMouseReport(1, two, 2).kind == HidParsed::kUnknown); // too short for three int16
    CHECK(parseSpaceMouseReport(1, two, 0).kind == HidParsed::kUnknown);
    CHECK(parseSpaceMouseReport(1, nullptr, 7).kind == HidParsed::kUnknown);
    CHECK(parseSpaceMouseReport(3, nullptr, 0).kind == HidParsed::kUnknown);
    const uint8_t five[] = {1, 1, 0, 2, 0}; // id + 4 bytes: not enough
    CHECK(parseSpaceMouseReport(1, five, 5).kind == HidParsed::kUnknown);
    // int16 extremes
    const auto e = withId(1, -32768, 32767, 0);
    const HidParsed p = parseSpaceMouseReport(1, e.data(), e.size());
    CHECK(p.v[0] == -32768 && p.v[1] == 32767);
}

TEST(hidprobe_log_counts_every_id_and_keeps_the_first_twelve) {
    HidProbeLog log;
    const auto t = withId(1, 10, -20, 30), r = withId(2, 0, 0, -400);
    for (int i = 0; i < 20; ++i) log.add(1, t.data(), t.size());
    for (int i = 0; i < 3; ++i) log.add(2, r.data(), r.size());
    const uint8_t eight[] = {26, 0x7f};
    log.add(26, eight, sizeof eight);
    CHECK(log.total() == 24);
    CHECK(log.count(1) == 20 && log.count(2) == 3 && log.count(26) == 1 && log.count(5) == 0);
    CHECK(log.lastLen(1) == 7 && log.lastLen(26) == 2);
    CHECK(int(log.shown().size()) == kHidProbeMaxShown + 2); // the first twelve (all id 1), then the first of ids 2 and 26
    CHECK(log.peaks()[1] == 20 && log.peaks()[5] == 400);
    HidProbeLog big; // a huge report is cut to the bytes we keep, but its length is told
    std::vector<uint8_t> huge(5000, 0xab);
    big.add(9, huge.data(), huge.size());
    CHECK(big.shown()[0].len == 255 && big.shown()[0].stored == kHidProbeMaxHex);
    big.add(9, nullptr, 10); // a null buffer counts as empty
    CHECK(big.total() == 2 && big.shown()[1].len == 0);
}

TEST(hidprobe_vid_pid_argument) {
    uint16_t v = 0, p = 0;
    CHECK(parseVidPid("256f:c635", v, p) && v == 0x256F && p == 0xC635);
    CHECK(parseVidPid("0x256F:0xC635", v, p) && v == 0x256F && p == 0xC635);
    CHECK(!parseVidPid("256f", v, p));
    CHECK(!parseVidPid(":c635", v, p));
    CHECK(!parseVidPid("256f:", v, p));
    CHECK(!parseVidPid("256f:zz", v, p));
    CHECK(!parseVidPid("12345:1", v, p)); // more than 16 bits
}

TEST(hidprobe_text_fits_a_discord_paste) {
    HidProbeResult res;
    res.version = "0.16.1";
    res.os = "macOS";
    HidProbeDevice d;
    d.vendor = 0x256F;
    d.product = 0xC635;
    d.usagePage = 1;
    d.usage = 8;
    d.name = "SpaceMouse Compact";
    res.devices.push_back(d);
    HidProbeSdl s;
    s.name = "SpaceMouse Compact";
    s.vendor = 0x256F;
    s.product = 0xC635;
    s.axes = 6;
    s.buttons = 2;
    s.opened = true;
    res.sdl.push_back(s);
    const auto t = withId(1, 12, -3, 0);
    const uint8_t btn[] = {3, 1, 0, 0};
    for (int i = 0; i < 400; ++i) res.log.add(1, t.data(), t.size());
    res.log.add(3, btn, sizeof btn);
    for (int id : {4, 5, 6, 7, 8, 9, 10, 11, 19, 25, 26}) {
        const uint8_t one[] = {uint8_t(id), 1};
        res.log.add(uint8_t(id), one, sizeof one);
    }
    const std::string text = formatHidProbe(res);
    CHECK(text.size() <= kHidProbeMaxChars);
    CHECK(text.find("256f:c635") != std::string::npos);
    CHECK(text.find("manager open=0x0") != std::string::npos);
    CHECK(text.find("1:400/7") != std::string::npos);  // id 1, 400 reports, 7 bytes
    CHECK(text.find("26:1/2") != std::string::npos);   // an 8-bit id is counted too
    CHECK(text.find("T 12 -3 0") != std::string::npos); // parsed next to the raw bytes
    CHECK(text.find("(id first)") != std::string::npos);
    CHECK(text.find("B 0x1") != std::string::npos);   // the first report of id 3 is printed though 12 of id 1 came first
    CHECK(text.find("#26 L2 1a01") != std::string::npos); // and the 8-bit ids' bytes, raw
    CHECK(text.find("btn 0x1") != std::string::npos);
    CHECK(text.find("SDL \"SpaceMouse Compact\"") != std::string::npos);
    // The device's name and the error text are not trusted: long, odd bytes cannot push the text past the cap.
    res.devices[0].name = std::string(4000, 'x') + "\"\n\x01";
    res.sdl[0].opened = false;
    res.sdl[0].error = std::string(4000, 'e');
    for (int i = 0; i < 40; ++i) res.devices.push_back(res.devices[0]);
    const std::string long_ = formatHidProbe(res);
    CHECK(long_.size() <= kHidProbeMaxChars);
    CHECK(long_.find('\x01') == std::string::npos);
}

TEST(hidprobe_text_says_when_nothing_arrived) {
    HidProbeResult res;
    res.version = "0.16.1";
    res.os = "macOS";
    res.managerOpen = int(0xe00002e2); // kIOReturnNotPermitted
    const std::string text = formatHidProbe(res);
    CHECK(text.find("0 total") != std::string::npos);
    CHECK(text.find("none") != std::string::npos);
    CHECK(text.find("SDL: no matching joystick") != std::string::npos);
    CHECK(text.find("0 matched") != std::string::npos);
}
