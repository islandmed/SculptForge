// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The update check's feed: website/latest.json names the newest release, where to get it and what's in it. The
// app downloads it at most once a day (app/PanelProject.cpp); nothing about the user is sent.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace sf {

inline constexpr const char* kUpdateFeedUrl = "https://sculptforge.app/latest.json";
// The same file on the website's GitHub copy, for networks that block sculptforge.app (new domains often are).
inline constexpr const char* kUpdateFeedMirrorUrl = "https://islandmed.github.io/latest.json";
inline constexpr int64_t kUpdateCheckInterval = 24 * 60 * 60; // seconds

// The membership card's honest line (the feed's optional "support" block, app/Support.h): {"funded_this_month":
// ["Cloth brush", ...], "founding": {"taken": 2, "limit": 100}, "member_requests_this_release": 3}. Only real
// numbers the coordinator writes by hand; anything missing or odd stays unset (-1, empty) and the card keeps its
// usual words. Names printable text (48 bytes at most, 5 at most).
struct SupportFeed {
    bool present = false;              // the feed had a "support" object
    std::vector<std::string> funded;   // funded this month
    int foundingTaken = -1, foundingLimit = -1;
    int memberRequests = -1;           // features in this release that members asked for
};

// How the free Hugging Face Spaces behind Generate 3D are doing (the feed's optional "ai3d" block, ai/SpaceHealth.h):
// {"ai3d": {"spaces": {"trellis-2": {"state": "off", "note": "Switched off by its author"}}}}. A script checks the
// Spaces and writes it; the app only reads what the update check already fetched (no extra request). state is "up",
// "slow" or "off"; anything else is dropped. id: letters, digits, '.', '-' (40 at most); note printable text (96 bytes).
struct SpaceHealthFeed {
    std::string id, state, note;
};

struct UpdateInfo {
    std::string version;                 // "0.6.0"
    std::string downloadUrl;             // the download page
    std::string notesUrl;                // what's new
    std::vector<std::string> highlights; // a few short lines for the banner
    bool member = false;                 // a member build (core/MemberBuilds.h)
    std::map<std::string, std::string> files; // member builds: release file name -> its API URL
    // The monthly challenge whose results are out (the feed's optional "challenge": {"id": "2026-11", "title":
    // "Creatures"}): the membership card's moment, once per id. Empty when missing or odd; id letters, digits and
    // '-' (32 at most), title printable text (48 bytes at most).
    std::string challengeId, challengeTitle;
    // The feed's hold on the macOS in-app update (the top-level "self_update": {"macos": true}): the Update button
    // replaces a Mac bundle only when this is true; missing, unreadable or anything but a JSON true = the banner's
    // Download link on a Mac (core/SelfUpdate.h). The site lane turns it on for everyone once the swap has been
    // tested on a real Mac against a public release. Linux and Windows don't read it.
    bool macSelfUpdate = false;
    SupportFeed support;
    std::vector<SpaceHealthFeed> spaceHealth; // at most 16
};

// Which releases the update check offers (Preferences > Updates): Stable, or Preview, which adds the betas
// (the feed's channels.preview, published by scripts/release.sh X.Y.Z-beta.N).
enum class UpdateChannel { Stable, Preview };

// Reads the feed; false (with `error`) when it isn't one: the version and an https download link are required.
// On Preview the feed's channels.preview entry is offered when it is newer than the stable release; otherwise (and
// when the entry is missing or broken) the top level, which is what Stable reads.
bool parseUpdateFeed(const std::string& json, UpdateInfo& out, std::string& error,
                     UpdateChannel channel = UpdateChannel::Stable);

// Compares dotted version numbers ("0.10.0" > "0.9.2"; a missing part counts as 0): < 0, 0 or > 0. A prerelease
// sorts below its version, and its parts compare like SemVer's: 0.11.0-beta.1 < 0.11.0-beta.2 < 0.11.0-rc.1 < 0.11.0.
// "+build" text is ignored.
int compareVersions(const std::string& a, const std::string& b);

// What people read: "0.11.0" and "beta.1" make "0.11.0 Beta 1" (title bar, About); no prerelease, the version.
std::string versionLabel(const std::string& version, const std::string& prerelease);

// The version as the window title and the top bar show it, for support screenshots: the number, and a tag the top bar
// draws in the accent colour: "0.11.13"; "0.12.0" + "beta.2"; a developer's build "0.11.13" + "dev 1a2b3c4".
struct ShownVersion {
    std::string number, tag;
    std::string text() const { return tag.empty() ? number : number + " " + tag; }
};
ShownVersion shownVersion(const std::string& version, const std::string& prerelease, const std::string& devCommit);

// The check runs when the last one is a day old (or in the future: the clock was changed).
inline bool updateCheckDue(int64_t lastCheck, int64_t now) {
    return lastCheck <= 0 || now < lastCheck || now - lastCheck >= kUpdateCheckInterval;
}

// Runs that never ask at start: a UI test or a take, and a throwaway profile (an agent's, script's or benchmark run:
// main.cpp isolateSettings) that would ask the public feed. Its "once a day" never holds (every launch is a first
// run), so automated runs would ask on every launch. A feed it names (SF_UPDATE_FEED, a studio's) is still read.
inline bool updateCheckLocalOnly(bool testOrTake, bool throwawayProfile, std::string_view feed) {
    return testOrTake || (throwawayProfile && feed == kUpdateFeedUrl);
}

// Whether the start-up check runs: the Preferences > Updates switch is on, SF_NO_UPDATE_CHECK is not set, it is not a
// UI test or a take (local only), and the last check is a day old. The switch and the day gate apply on every platform
// (Android included).
inline bool updateCheckWanted(bool switchOn, bool envOff, bool localOnly, int64_t lastCheck, int64_t now) {
    return switchOn && !envOff && !localOnly && updateCheckDue(lastCheck, now);
}

// The Windows installer's "Check for updates once a day" box: the installer writes bin/installer.json
// ({"check_updates": true|false, "discord_presence": true|false}) next to the program. The app applies the choice once per installer run, so a reinstall
// sets it again and the Preferences > Updates switch is free to change it in between. `stamp` is the file's modification
// time (seconds), `appliedStamp` the one already applied (kept in the preferences). Returns true when the setting
// changed or a new run was recorded (the preferences need saving). A portable build has no file: nothing happens.
struct InstallerChoice {
    bool present = false;       // the file exists and has the key
    bool checkUpdates = true;
    bool discordPresence = false; // "Show SculptForge on Discord" ticked (a new install only: DiscordPresence.h)
};
InstallerChoice parseInstallerChoice(const std::string& json);
bool applyInstallerChoice(const InstallerChoice& choice, int64_t stamp, int64_t& appliedStamp, bool& checkUpdates);

} // namespace sf
