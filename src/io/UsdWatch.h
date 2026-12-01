// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// File > Watch USD file: a USD file another program keeps rewriting (a Houdini or Solaris scene, a script's output)
// is opened as Parts, and each time the file is saved again its Parts reload. Local file only: the file's time and size
// are looked at about once a second (no network, no sockets, no OS notification handles), and a change is acted on
// once it has stopped changing for a moment, so a writer that is still writing is not read half way.
//
// A Part reloads as one undoable step. A Part that was changed here since it was loaded (any step in its history) is
// not touched: the user is asked, Part by Part, whether the file's version replaces it. Prims new in the file become
// new Parts; Parts whose prim left the file stay as they are.
#pragma once

#include "core/Document.h"

#include <cstdint>
#include <string>
#include <vector>

namespace sf {

class UsdWatch {
public:
    enum class Event {
        Idle,      // nothing to do
        Reloaded,  // `message` says how many Parts
        Conflict,  // Parts changed here and in the file: conflicts() lists them, resolve() answers
        Failed,    // the file could not be read; the old Parts stay (a new save tries again)
        Stopped,   // every watched Part is gone: the watch ended
    };
    struct Result {
        Event event = Event::Idle;
        std::string message;
    };

    bool active() const { return !path_.empty(); }
    const std::string& path() const { return path_; }
    // Seconds a changed file must stay unchanged before it is read.
    double debounce = 0.4;

    // Opens `path` (.usda, .usd, .usdz) as new Parts beside the scene, the first one active, and starts watching it.
    // `keepWinding`: as open's keep_winding. False with `message` the reason when the file can't be read.
    bool start(Document& doc, const std::string& path, bool keepWinding, std::string& message);
    void stop();

    // Looks at the file; `now` is a steady clock in seconds. Call it about once a second (not during a stroke).
    Result poll(Document& doc, double now, bool keepWinding);

    // The Parts (their names now) the file's new version is waiting to replace, while a Conflict is unanswered.
    std::vector<std::string> conflicts(const Document& doc) const;
    bool conflicted() const { return !conflict_.empty(); }
    // Answers the Conflict: `useFile` replaces those Parts with the file's version (one undo step each), else they
    // stay as they are until the file is saved again. Returns the status text.
    std::string resolve(Document& doc, bool useFile);

private:
    struct Stamp {
        long long time = 0;
        long long size = -1;
        bool operator==(const Stamp& o) const { return time == o.time && size == o.size; }
        bool operator!=(const Stamp& o) const { return !(*this == o); }
    };
    struct Entry {
        uint32_t part = 0;       // the Part's id
        std::string prim;        // the object's name in the file
        uint64_t revision = 0;   // the Part's history revision as the file's version left it
    };
    struct Waiting {
        size_t entry = 0;
        Mesh mesh;
    };
    static Stamp stampOf(const std::string& path);
    void replace(Document& doc, Entry& e, Mesh&& mesh);

    std::string path_;
    std::vector<Entry> entries_;
    Stamp applied_;   // the file as it was when last read
    Stamp seen_;      // a newer one that is settling
    bool settling_ = false;
    double changedAt_ = 0.0;
    std::vector<Waiting> conflict_;
};

} // namespace sf
