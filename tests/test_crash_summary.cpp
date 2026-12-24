// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// app/CrashSummary.h: the last session's log read as a short summary (the recovery card's Details), and the card's small
// pieces (how long ago, what time, the project name beside an autosave).
#include "TestHarness.h"

#include "app/CrashSummary.h"

using namespace sf;

namespace {

const char* const kHeader =
    "2026-12-08 21:04:11  SculptForge 0.16.3 on Linux, 8 CPU threads, 16000 MB RAM, SDL 3.2.0 (linked 3.2.0)\n"
    "2026-12-08 21:04:12  OpenGL 4.6.0 NVIDIA 550.1 on NVIDIA GeForce RTX 3060/PCIe/SSE2\n"
    "2026-12-08 21:05:40  stroke points=\"0,0,1\" brush=Inflate\n";

} // namespace

TEST(a_crash_note_becomes_a_plain_summary) {
    const std::string log = std::string(kHeader) +
                            "\nCRASH: SculptForge 0.16.3 crashed: segmentation fault (SIGSEGV)\n"
                            "CRASH: last thing done: voxel_remesh resolution=512\n"
                            "CRASH: graphics: NVIDIA GeForce RTX 3060/PCIe/SSE2, OpenGL 4.6.0 NVIDIA 550.1\n"
                            "CRASH: memory: 3120 MB in use of 16000 MB\n"
                            "CRASH: summary: SculptForge 0.16.3 stopped (segmentation fault (SIGSEGV)) after \"voxel_remesh resolution=512\"\n"
                            "CRASH: stack:\n./sculptforge(+0x1234)\n";
    const crashlog::PreviousSession s = crashlog::parsePreviousLog(log);
    CHECK(s.crashed);
    CHECK(s.leftNote);
    CHECK(s.what == "segmentation fault (SIGSEGV)");
    CHECK(s.lastThing == "voxel_remesh resolution=512");
    CHECK(s.version == "0.16.3");
    CHECK(s.platform == "Linux");
    CHECK(s.graphics == "NVIDIA GeForce RTX 3060/PCIe/SSE2, OpenGL 4.6.0 NVIDIA 550.1");
    CHECK(s.memory == "3120 MB in use of 16000 MB");
}

TEST(a_session_ended_from_outside_names_its_last_line) {
    const crashlog::PreviousSession s = crashlog::parsePreviousLog(kHeader);
    CHECK(s.crashed);
    CHECK(!s.leftNote);
    CHECK(s.what.empty());
    CHECK(s.lastThing.empty());
    CHECK(s.lastLine == "stroke points=\"0,0,1\" brush=Inflate");
    CHECK(s.version == "0.16.3");
    CHECK(s.graphics == "NVIDIA GeForce RTX 3060/PCIe/SSE2, OpenGL 4.6.0 NVIDIA 550.1"); // from the start-up line
}

TEST(a_clean_session_is_not_a_crash) {
    const crashlog::PreviousSession s =
        crashlog::parsePreviousLog(std::string(kHeader) + "2026-12-08 21:06:00  SculptForge closed normally.\n");
    CHECK(!s.crashed);
}

TEST(how_long_ago_is_worded_in_the_biggest_unit) {
    using K = recovery::Ago::Kind;
    CHECK(recovery::agoOf(5).kind == K::Moment);
    CHECK(recovery::agoOf(59).kind == K::Moment);
    CHECK(recovery::agoOf(60).kind == K::Minutes && recovery::agoOf(60).n == 1);
    CHECK(recovery::agoOf(12 * 60 + 5).n == 12);
    const recovery::Ago h = recovery::agoOf(3 * 3600 + 20 * 60);
    CHECK(h.kind == K::Hours && h.n == 3 && h.m == 20);
    const recovery::Ago d = recovery::agoOf(2 * 86400 + 3600);
    CHECK(d.kind == K::Days && d.n == 2);
    CHECK(recovery::agoOf(-30).kind == K::Moment); // a clock that moved back
}

TEST(the_autosave_time_shows_the_day_only_when_it_is_not_today) {
    const int64_t now = 1796760000; // some moment
    const std::string today = recovery::clockText(now - 600, now);
    CHECK(today.size() == 5 && today[2] == ':');
    const std::string older = recovery::clockText(now - 3 * 86400, now);
    CHECK(older.size() == 16 && older[4] == '-');
}

TEST(the_project_name_rides_beside_its_autosave) {
    CHECK(recovery::infoPath("/a/autosave.sfproj") == "/a/autosave.sfproj.info");
    CHECK(recovery::infoName(recovery::infoText("Dragon head")) == "Dragon head");
    CHECK(recovery::infoName(recovery::infoText("two\nlines")) == "two lines");
    CHECK(recovery::infoName("").empty());
}
