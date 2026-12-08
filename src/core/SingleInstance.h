// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One running copy per user data folder (a second launch used to open a second window and offer to Restore the
// first one's Autosave). No network port and no socket: the first copy holds an OS file lock on
// <data folder>/instance.lock (flock; LockFileEx on Windows), which the OS drops when the process ends, however it
// ends (no stale lock after a crash). A second launch that finds the lock held leaves a small request file,
// <data folder>/instance-request.txt (the path to open, if any), and quits; the running copy picks it up in its
// poller, raises its window and opens the file as a dropped one (asking about unsaved work first).
// A request is only accepted as a plain file the user owns, at most kMaxRequestBytes, one line, never a link.
#pragma once

#include <string>

namespace sf::single_instance {

constexpr size_t kMaxRequestBytes = 8192;

// The lock in `dir` (the user data folder, with or without a trailing separator). true: this process is the only copy
// (held until it ends or release()); a request file left by an earlier run is removed. false: another copy holds it.
// Asking again from the copy that holds it is still true. An unusable folder (cannot be created or written) counts as "no lock, carry on": returns true without holding one.
bool acquire(const std::string& dir);

// Another open of the lock in `dir` finds it held (a second launch asks this before it hands over).
bool isHeld(const std::string& dir);

// Gives the lock up (tests; the process ending does it too).
void release();

// Asks the copy that holds the lock in `dir` to come to the front and open `path` ("" = only come to the front).
// The path is made absolute here (the running copy's folder is another). false when the request could not be written.
bool sendRequest(const std::string& dir, const std::string& path);

// The request waiting for this copy, taken (the file is removed). true when there was one; `path` may be empty.
bool takeRequest(const std::string& dir, std::string& path);

// A request is still waiting (a second launch is waiting for the first to answer).
bool requestPending(const std::string& dir);

// A copy that started without the lock (the restart of an update, while the old version closes): one poll. A request
// that another launch left meanwhile is taken into `queued` (the newest path wins) and `raise` is set (come to the
// front); then the lock is tried. true: the lock is held now (acquire() clears requests, so `queued` is the only
// place the file is: open it once, then). false: still waiting.
// `tryLock` is acquire() (a test stands in for the other process, which this process's own lock cannot be).
bool pollWithoutLock(const std::string& dir, std::string& queued, bool& raise, bool (*tryLock)(const std::string&) = acquire);

} // namespace sf::single_instance
