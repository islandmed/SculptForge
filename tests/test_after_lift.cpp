// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What a laid stroke still owes the graphics card (render/AfterLift.h): it always ends, in time, and never under the pen in one go.
#include "TestHarness.h"

#include "render/AfterLift.h"

#include <algorithm>
#include <initializer_list>
#include <random>

using namespace sf;
using Do = AfterLift::Do;
using Levels = AfterLift::Levels;

TEST(after_lift_always_ends_in_time_and_never_in_one_go_under_the_pen) {
    std::mt19937 rng(1);
    const auto u = [&](double a, double b) { return std::uniform_real_distribution<double>(a, b)(rng); };
    long stuck = 0, late = 0, under = 0, half = 0;
    for (int n = 0; n < 40000; ++n) {
        const bool pen = n % 2, dead = rng() % 5 == 0, never = rng() % 5 == 0, levels = rng() % 2;
        const size_t total = 1 + rng() % 700;
        const double frame = u(7, 40), ready = u(5, 400), down = pen ? u(0, 320) : 1e9, up = pen ? down + u(5, 1500) : 0.0;
        AfterLift a;
        double t = 0.0;
        size_t given = 0;
        a.begin(total, levels ? Levels::Running : Levels::None, t);
        for (int f = 0; a.busy(); ++f, t += frame) {
            if (f > 5000) {
                ++stuck;
                break;
            }
            const bool calm = t < down || t >= up;
            if (levels && !never && t >= ready) a.levels(rng() % 4 ? Levels::Done : Levels::GivenUp);
            const Do d = a.next(t, calm);
            if ((d == Do::Share || d == Do::BigShare) && !dead) {
                const size_t b = d == Do::Share ? 64 : 192;
                a.sent(b), given += b;
            }
            if (d == Do::AllAtOnce) under += !calm;
            if (d == Do::Swap) half += given < total;
            if (d == Do::Swap || d == Do::AllAtOnce) a.end();
            else if (calm && t >= AfterLift::kLast) ++late;
        }
    }
    CHECK(stuck == 0);
    CHECK(late == 0);
    CHECK(under == 0);
    CHECK(half == 0);
}

TEST(after_lift_a_card_that_refuses_gets_the_whole_stroke_or_a_full_sync) {
    // Refused at the first share, any other, the last, the swap, and the one go too or not; asked again in the same frame, as the renderer does.
    for (int shares = 1; shares <= 6; ++shares)
        for (int at = 0; at <= shares; ++at)
            for (const bool goToo : {false, true})
                for (const bool calm : {false, true}) {
                    AfterLift a;
                    a.begin(size_t(shares) * 64, Levels::None, 0.0);
                    int made = 0;
                    bool whole = false, half = false, full = false;
                    for (int f = 0; a.busy() && f < 100; ++f) {
                        bool touched = false; // the buffer that is drawn holds a part of the stroke
                        for (int again = 0; again < 4; ++again) {
                            const Do d = a.next(f * 16.7, calm);
                            if (d == Do::Share || d == Do::BigShare) {
                                if (made == at) {
                                    a.failed();
                                    continue;
                                }
                                ++made, a.sent(64);
                            } else if ((d == Do::Swap && at == shares) || (d == Do::AllAtOnce && goToo)) {
                                touched = true, a.failed();
                                continue;
                            } else {
                                full = d == Do::FullSync;
                                whole = d == Do::Swap || d == Do::AllAtOnce || full, touched = false, a.end();
                            }
                            break;
                        }
                        half = half || touched;
                    }
                    CHECK(!a.busy());
                    CHECK(whole);
                    CHECK(!half);
                    CHECK(full == goToo);
                    CHECK(a.spreads() == !goToo);
                }
}

TEST(after_lift_slow_shares_end_the_spreading_only_when_they_come_again) {
    const auto why = [](std::initializer_list<int> landings) { // how many of a landing's three shares were slow
        AfterLift a;
        for (const int slow : landings) {
            if (!a.spreads()) break;
            a.begin(192, Levels::None, 0.0);
            for (int i = 0; i < 3; ++i) a.sent(64, i < slow ? 40.0 : 5.0);
            a.end();
        }
        return a.why();
    };
    using Why = AfterLift::Why;
    CHECK(why({1}) == Why::On);
    CHECK(why({1, 0, 1}) == Why::On);
    CHECK(why({2}) == Why::SlowTwice);
    CHECK(why({1, 1}) == Why::SlowAgain);
    CHECK(why({1, 0, 1, 1}) == Why::SlowAgain);
    AfterLift a;
    a.begin(128, Levels::None, 0.0), a.sent(64, 40.0), a.sent(64, 40.0), a.end();
    a.laidOutAnew();
    CHECK(a.spreads());
}

// A lift and a press between two frames: a stroke is being drawn at both looks, and it is still a new one.
TEST(after_lift_counts_a_press_that_follows_a_lift_in_one_frame) {
    StrokesSeen s;
    CHECK(!s.anew(0));
    CHECK(s.anew(1));
    CHECK(!s.anew(1)); // held
    CHECK(s.anew(2));  // lifted and pressed again since the last look
    CHECK(!s.anew(2));
}

// A press in the very frame that took the last stroke over: that one frame sends nothing, the next one does.
TEST(after_lift_leaves_one_frame_for_a_press_in_the_hand_over_frame) {
    SpreadFrame f;
    CHECK(f.sends(false));
    CHECK(!f.sends(true));
    CHECK(f.sends(false));
    f.handedOver = true;
    CHECK(!f.sends(true));
    CHECK(f.sends(false));
    f.handedOver = true;
    CHECK(!f.sends(false));
    CHECK(f.sends(false));
}
