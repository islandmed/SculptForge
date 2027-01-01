// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The word that the mesh is right for a stroke, and who reads the mesh from then on (app/MeshRight.h). In the app: tests/takes/mesh_right.sfui.
#include "TestHarness.h"

#include "app/MeshRight.h"

#include <atomic>
#include <string>
#include <thread>

using namespace sf;

TEST(mesh_right_is_said_once_and_only_while_the_round_is_wanted) {
    MeshRight r;
    CHECK(r.stroke() == 0);
    CHECK(!r.right(7)); // no round
    r.begin(7);
    CHECK(r.stroke() == 0); // under way
    CHECK(!r.right(6));     // another's
    CHECK(r.stroke() == 0);
    CHECK(r.right(7));
    CHECK(r.stroke() == 7);
    CHECK(!r.right(7)); // said already
    CHECK(r.stroke() == 7);
    r.none();
    CHECK(r.stroke() == 0);
    r.begin(0); // a round that says nothing
    CHECK(!r.right(0));
    CHECK(r.stroke() == 0);
}

TEST(mesh_right_is_not_heard_after_the_stroke_was_taken_back) {
    MeshRight r;
    r.begin(7);
    r.none(); // Undo, between the thread's last look and its word
    CHECK(!r.right(7));
    CHECK(r.stroke() == 0);
    r.begin(8); // ... or the next stroke's round has begun as well
    CHECK(!r.right(7));
    CHECK(r.stroke() == 0);
    CHECK(r.right(8));
    r.begin(7), r.none(), r.rightWhateverCame(7); // what a plain store would do: this is what the test is there for
    CHECK(r.stroke() == 7);
}

TEST(mesh_right_and_undo_at_the_same_moment) {
    MeshRight r;
    std::atomic<uint64_t> round{0}, over{0};
    constexpr uint64_t rounds = 20000;
    std::thread thread([&] {
        for (uint64_t i = 1; i <= rounds; ++i) {
            while (round.load() < i) std::this_thread::yield();
            r.right(i);
            over = i;
        }
    });
    uint64_t heard = 0;
    for (uint64_t i = 1; i <= rounds; ++i) {
        r.begin(i);
        round = i;
        if (i & 1) std::this_thread::yield();
        r.none(); // the word came before this, or never
        while (over.load() < i) std::this_thread::yield();
        heard += r.stroke() != 0;
    }
    thread.join();
    CHECK(heard == 0);
}

namespace {
struct Said {
    int asked = 0, finished = 0;
};
MeshReaders::Reader reader(const char* name, Said& s, double seconds, bool undoEnds = false) {
    MeshReaders::Reader r;
    r.name = name, r.seconds = seconds, r.undoEnds = undoEnds;
    r.ask = [&s] { ++s.asked; };
    r.finish = [&s] { ++s.finished; };
    return r;
}
} // namespace

TEST(mesh_readers_are_asked_once_and_ended_when_their_time_is_up) {
    MeshReaders m;
    CHECK(m.mayWrite(0.0));
    Said a, b;
    m.hold(reader("a", a, 0.5)), m.hold(reader("b", b, 2.0));
    CHECK(!m.mayWrite(10.0));
    CHECK(!m.mayWrite(10.25));
    CHECK(a.asked == 1 && b.asked == 1 && a.finished == 0);
    CHECK(!m.mayWrite(10.5)); // a's time is up, b's isn't
    CHECK(a.finished == 1 && b.finished == 0 && m.count() == 1);
    m.release("b"); // (let go by itself: nothing to end)
    CHECK(m.mayWrite(10.75));
    CHECK(b.finished == 0);
    m.release("nobody");
}

TEST(mesh_readers_one_that_lets_go_when_asked_holds_nobody_up) {
    MeshReaders m;
    Said b;
    MeshReaders::Reader r;
    r.name = "a", r.ask = [&m] { m.release("a"); };
    m.hold(r);
    CHECK(m.mayWrite(1.0));
    m.hold(reader("b", b, 5.0)), m.hold(r); // beside another
    CHECK(!m.mayWrite(1.0));
    CHECK(m.count() == 1 && b.asked == 1);
    m.hold(reader("b", b, 5.0)); // begun anew: asked anew
    CHECK(m.count() == 1);
    CHECK(!m.mayWrite(2.0));
    CHECK(b.asked == 2);
}

TEST(mesh_readers_undo_ends_those_that_say_so_and_no_other) {
    MeshReaders m;
    CHECK(m.finishForUndo());
    Said save, smooth;
    m.hold(reader("save", save, 5.0, true));
    CHECK(m.finishForUndo());
    CHECK(save.finished == 1 && save.asked == 0 && m.none());
    m.hold(reader("save", save, 5.0, true)), m.hold(reader("smooth", smooth, 5.0));
    CHECK(!m.finishForUndo()); // it waits for the landing: then there is no need to end anything
    CHECK(save.finished == 1 && smooth.finished == 0 && m.count() == 2);
    m.finishAll();
    CHECK(save.finished == 2 && smooth.finished == 1 && m.none());
}
