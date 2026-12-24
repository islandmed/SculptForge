// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Project files in the app: Save / Save As (.sfproj), the unsaved-changes
// prompt (Save / Don't Save / Cancel) before new, open and quit, File > Open
// Recent and autosave with crash recovery. Prompts only appear in interactive
// sessions; --render, --record and demos run straight through.
#include "ai/SpaceHealth.h"
#include "app/App.h"
#include "app/Demo.h"
#include "app/NativeDialog.h"
#include "app/StoreBilling.h"
#include "app/Support.h"
#include "app/BackgroundRestore.h"
#include "app/RecoveryFiles.h"
#include "app/BigMeshTip.h"
#include "core/FileReplace.h"
#include "core/BuildStamp.h"
#include "app/LookSchemes.h"
#include "core/ManagedPolicy.h"
#include "app/CrashLog.h"
#include "core/LegacyNames.h"
#include "core/SplatCapture.h"
#include "app/Ui.h"
#include "app/I18n.h"
#include "app/UserData.h"

#include "ai/Http.h"

#include "core/LitSphere.h"
#include "core/Project.h"
#include "core/SingleInstance.h"
#include "render/CameraViews.h"

#include <SDL3/SDL_platform.h>
#include <imgui.h>
#include <imgui_internal.h> // (BringWindowToDisplayFront: the update banner)

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>
#include <thread>

namespace sf {

namespace {

const SDL_DialogFileFilter kProjectFilters[] = {{"SculptForge project", "sfproj"}, {"All files", "*"}};
constexpr const char* kUnsavedPopup = "Unsaved Changes";

std::filesystem::path fsPath(const std::string& p) { return std::filesystem::path(std::u8string(p.begin(), p.end())); }
std::string utf8(const std::filesystem::path& p) {
    auto s = p.u8string();
    return std::string(s.begin(), s.end());
}
std::string autosavePath(const std::string& prefDir) { return prefDir + "autosave.sfproj"; }
std::string autosavePrevPath(const std::string& prefDir) { return prefDir + "autosave.prev.sfproj"; }
bool fileExists(const std::string& p) {
    std::error_code ec;
    return std::filesystem::is_regular_file(fsPath(p), ec);
}

Json vec3Json(const glm::vec3& v) {
    Json a = Json::array();
    for (int i = 0; i < 3; ++i) a.push(double(v[i]));
    return a;
}
void readVec3(const Json& a, glm::vec3& v) {
    if (a.size() != 3) return;
    for (int i = 0; i < 3; ++i) v[i] = float(a[size_t(i)].asNumber(v[i]));
}
void readFloat(const Json& j, const char* key, float& v) { v = float(j[key].asNumber(v)); }
void readBool(const Json& j, const char* key, bool& v) { v = j[key].asBool(v); }

// Save As dialog: a cancelled dialog is reported as an empty path so a pending
// "save, then quit/open/new" is dropped instead of firing on a later save.
void SDLCALL onProjectChosen(void* userdata, const char* const* files, int) {
    wakeMainLoop(); // a file dialog answered (maybe on another thread): redraw now
    auto* req = static_cast<App::DialogRequest*>(userdata);
    req->app->queueFile(req->action, files && files[0] ? std::string(files[0]) : std::string());
}

// What was typed as a file name: no folders or characters a file system refuses, no spaces at either end, the format's extension.
std::string saveNameFile(const char* typed, const std::string& extension) {
    std::string name;
    for (const char* c = typed; *c; ++c)
        if (!std::strchr("/\\:*?\"<>|", *c) && static_cast<unsigned char>(*c) >= 32) name += *c;
    while (!name.empty() && (name.back() == ' ' || name.back() == '.')) name.pop_back();
    while (!name.empty() && name.front() == ' ') name.erase(name.begin());
    const std::string dotted = "." + extension;
    if (name.empty() || name == dotted || name.front() == '.') return {}; // (no name, or a hidden file: ".sfproj" alone)
    if (!extension.empty() &&
        (name.size() < dotted.size() || !std::equal(dotted.rbegin(), dotted.rend(), name.rbegin(), [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
        })))
        name += dotted;
    return name;
}

} // namespace

bool App::interactive() const { return projectTest_ || (options_.renderPath.empty() && options_.recordPath.empty() && !demo_); }

// The Windows installer's "Check for updates once a day" box (bin/installer.json next to the program, written by the
// installer): applied once per installer run, so a reinstall sets it again and Preferences > Updates stays free in between. Returns what the file says (the Discord box).
InstallerChoice App::applyInstallerChoices() {
    const char* base = SDL_GetBasePath();
    if (!base) return {};
    const std::string path = std::string(base) + "installer.json";
    std::string text;
    std::error_code ec;
    {
        std::ifstream f(fsPath(path), std::ios::binary);
        if (!f) return {};
        text.assign(std::istreambuf_iterator<char>(f), {});
    }
    const auto when = std::filesystem::last_write_time(fsPath(path), ec);
    if (ec) return {};
    const int64_t stamp = std::chrono::duration_cast<std::chrono::seconds>(when.time_since_epoch()).count();
    const InstallerChoice choice = parseInstallerChoice(text);
    applyInstallerChoice(choice, stamp, installerStamp_, checkUpdates_);
    return choice;
}

void App::initProject() {
    if (!interactive()) return;
    prefDir_ = userDataDir();
    setProjectAutosaveFolder(prefDir_); // (its autosave may name a streamed level's file by path: core/Project.h)
    if (prefDir_.empty()) return;
    std::string prefsText;
    bool readable = false;
    { // (closed before anything is written: on Windows a file held open can't be replaced, "Access is denied")
        std::ifstream f(fsPath(prefDir_ + "project.json"), std::ios::binary);
        readable = bool(f);
        if (f) prefsText.assign(std::istreambuf_iterator<char>(f), {});
    }
    Json prefs;
    std::string err;
    const bool hadPrefs = readable && Json::parse(prefsText, prefs, err);
    if (hadPrefs) {
        // An install from before SculptForge-style keys were the default, that never stored its key style: it had
        // the Classic sculpting keys, and keeps them (initActions applies the style).
        if (prefs["input_style"].isNumber()) startInputStyle_ = std::clamp(int(prefs["input_style"].asNumber(1)), 0, 3);
        if (!uiPrefs_.inputStyleSaved && !uiConfigDeterministic_) uiPrefs_.inputStyle = startInputStyle_ >= 0 ? startInputStyle_ : 0;
        for (const auto& p : prefs["recent_files"].items())
            if (p.isString()) recentFiles_.push_back(p.asString());
        autosaveMinutes_ = std::clamp(int(prefs["autosave_minutes"].asNumber(autosaveMinutes_)), 0, 120);
        if (prefs["startup_project"].isString()) startupProject_ = prefs["startup_project"].asString().substr(0, 1024);
        // Our own copy is kept by name alone: the settings folder moves (an iPad update, a USB stick's drive letter).
        const std::string own = std::string("startup") + kProjectExtension;
        if (startupProject_ == own || (startupProject_.size() > own.size() && !fileExists(startupProject_) &&
                                       (startupProject_.ends_with("/" + own) || startupProject_.ends_with("\\" + own)) && fileExists(prefDir_ + own)))
            startupProject_ = prefDir_ + own;
        // Updated since the last start (a new install has no prefs yet and gets the Library instead).
        const std::string lastSeen = prefs["last_seen_version"].isString() ? prefs["last_seen_version"].asString() : "";
        showWhatsNew_ = lastSeen != SCULPTFORGE_VERSION;
        // (the membership card's update moment: a newer version than the last start's)
        updatedThisStart_ = !lastSeen.empty() && compareVersions(SCULPTFORGE_VERSION, lastSeen) > 0;
        if (updatedThisStart_) whatsNewSince_ = lastSeen; // What's New then shows every version since that one
        checkUpdates_ = prefs["check_updates"].asBool(checkUpdates_);
        updateCheckedAt_ = int64_t(prefs["update_checked_at"].asNumber(0));
        installerStamp_ = int64_t(prefs["installer_stamp"].asNumber(0));
        if (prefs["update_skipped"].isString()) updateSkipped_ = prefs["update_skipped"].asString();
        memberBuilds_ = prefs["member_builds"].asBool(false); // (the token itself is in the keychain only)
        if (prefs["member_login"].isString()) memberLogin_ = prefs["member_login"].asString().substr(0, 39);
        if (prefs["update_channel"].isString())
            updateChannel_ = prefs["update_channel"].asString() == "preview" ? UpdateChannel::Preview : UpdateChannel::Stable;
        applyUpdatePolicy();
        featuredLaunch_ = uint64_t(std::clamp(prefs["featured_launch"].asNumber(0), 0.0, 1e12));
        for (const Json& h : prefs["featured_hidden"].items())
            if (h.isString() && featuredHidden_.size() < 64) featuredHidden_.push_back(h.asString());
        // The membership cards (Support.h). ("support_card": false, the old switch, and "supporter" from before
        // 0.11.1 are honoured as they were: a member said so.)
        supportCardPrefs_.supporter = prefs["supporter"].asBool(false) || !prefs["support_card"].asBool(true);
        bigMeshTipDone_ = prefs["big_mesh_tip_done"].asBool(false);
        firstCardOwed_ = prefs["first_card_owed"].asBool(false);
        supportCardPrefs_.shownAt = int64_t(prefs["support_card_shown_at"].asNumber(0));
        supportCardPrefs_.updateOwed = prefs["update_card_owed"].asBool(false);
        if (prefs["appeal_version"].isString()) supportCardPrefs_.appealVersion = prefs["appeal_version"].asString().substr(0, 40);
        supportCardPrefs_.hiddenUntil = int64_t(prefs["member_card_hidden_until"].asNumber(0));
        supportCardPrefs_.appealHiddenUntil = int64_t(prefs["appeal_hidden_until"].asNumber(0));
        supportCardPrefs_.appealHero = int(prefs["appeal_hero"].asNumber(-1));
        // A store build's remembered membership (core/StoreMembership.h; the store's own answer replaces it at each start).
        storeCache_.confirmedAt = int64_t(prefs["store_member_confirmed_at"].asNumber(0));
        storeCache_.highestSeen = int64_t(prefs["store_clock_seen"].asNumber(0));
        if (prefs["store_member_product"].isString() && store::isMemberProduct(prefs["store_member_product"].asString()))
            storeCache_.product = prefs["store_member_product"].asString();
        storeCache_.ended = prefs["store_member_ended"].asBool(false);
        if (storebilling::ownOffered()) { // (members only: nothing remembered counts)
            storeCache_.confirmedAt = 0; // (no plan bought in a store opens this build: store::ownOnce)
            storeCache_.unlocked = prefs["store_app_unlocked"].asBool(false);
            storeCache_.trialStart = int64_t(prefs["store_trial_start"].asNumber(0));
            storeCache_.trialSeen = int64_t(prefs["store_trial_seen"].asNumber(0));
        }
        // Member sign-in's token (core/MemberToken.h): counts only once it verifies for this install (tickMemberSignin).
        if (prefs["signin_token"].isString() && prefs["signin_token"].asString().size() <= membertoken::kAnswerMax)
            signinToken_.token = prefs["signin_token"].asString();
        if (prefs["signin_own"].isString() && prefs["signin_own"].asString().size() <= membertoken::kAnswerMax)
            signinToken_.own = prefs["signin_own"].asString(); // (verified like the token)
        signinToken_.iat = int64_t(prefs["signin_iat"].asNumber(0));
        signinToken_.highestSeen = int64_t(prefs["signin_clock_seen"].asNumber(0));
        signinToken_.revoked = prefs["signin_revoked"].asBool(false);
        signinToken_.ended = prefs["signin_ended"].asBool(false);
        // A pasted member key, verified again now (Support.h restoreMemberKey): an edited one counts as none.
        restoreMemberKey(supportCardPrefs_, prefs["member_key"].isString() ? prefs["member_key"].asString() : std::string(),
                         memberkey::dayFromUnix(memberClock()));
        if (prefs["member_card_challenge"].isString())
            supportCardPrefs_.challengeSeen = prefs["member_card_challenge"].asString().substr(0, 32);
        { // the backoff and the milestones' counts (this computer only: never sent)
            auto count = [&](const char* key) { return int(std::clamp(prefs[key].asNumber(0), 0.0, 1e8)); };
            supportCardPrefs_.notNow = count("member_card_not_now");
            supportCardPrefs_.shownCount = count("member_card_shown");
            supportCardPrefs_.starts = count("member_card_starts");
            supportCardPrefs_.saves = count("member_card_saves");
            supportCardPrefs_.milestonesShown = unsigned(count("member_card_milestones")) & 7u;
            supportCardPrefs_.sculptSeconds = std::clamp(prefs["member_card_sculpt_seconds"].asNumber(0), 0.0, 1e9);
            // The last update check's "support" block (core/UpdateCheck.h), for the card's honest line.
            if (const Json& f = prefs["member_card_feed"]; f.isObject()) {
                SupportFeed& feed = supportCardPrefs_.feed;
                feed.present = true;
                for (const Json& n : f["funded"].items())
                    if (n.isString() && feed.funded.size() < 5) feed.funded.push_back(sanitizeSupporterName(n.asString()));
                feed.foundingTaken = int(std::clamp(f["founding_taken"].asNumber(-1), -1.0, 1e5));
                feed.foundingLimit = int(std::clamp(f["founding_limit"].asNumber(-1), -1.0, 1e5));
                feed.memberRequests = int(std::clamp(f["member_requests"].asNumber(-1), -1.0, 1e5));
            }
        }
        discordPrefs_.enabled = prefs["discord_presence"].asBool(false); // Preferences > Integrations (PanelIntegrations.cpp)
        // The file-name and challenge options of 0.11 to 0.14.0 are gone: whoever had one on gets a note until dismissed
        // (their keys are never written again; the note's own key keeps it across sessions until then).
        discordPrefs_.optionsNote = prefs["discord_options_note"].asBool(false) || prefs["discord_challenge_shown"].asBool(false) ||
                                    prefs["discord_file_name_shown"].asBool(false);
        // The look (0.10.7): what the last session used, unless ui.json names one. An install from before 0.10.7
        // remembers neither and keeps the Classic look with the Classic layout; the new-look card offers the
        // new default once (PanelSupport.cpp).
        newLookCardDone_ = prefs["new_look_card_done"].asBool(false);
        quickTourDone_ = prefs["quick_tour_done"].asBool(false);
        uiPrefs_.confirmSubdivide = prefs["confirm_subdivide"].asBool(uiPrefs_.confirmSubdivide); // (Don't ask again)
        uiPrefs_.confirmRemeshLevels = prefs["confirm_remesh_levels"].asBool(uiPrefs_.confirmRemeshLevels);
        uiPrefs_.confirmPartDelete = prefs["confirm_part_delete"].asBool(uiPrefs_.confirmPartDelete);
        uiPrefs_.confirmPartMerge = prefs["confirm_part_merge"].asBool(uiPrefs_.confirmPartMerge);
        recentColors_.clear();
        for (const auto& c : prefs["recent_colors"].items()) {
            if (recentColors_.size() >= kRecentColorsMax || !c.isArray()) break;
            glm::vec3 v(0.0f);
            readVec3(c, v);
            recentColors_.push_back(glm::clamp(v, glm::vec3(0.0f), glm::vec3(1.0f)));
        }
        if (!uiPrefs_.lookSaved && !uiConfigDeterministic_) {
            UiPrefs saved = uiPrefs_;
            if (!lookFromJson(prefs["ui_look"], saved)) {
                saved.look.look = int(looks::LookId::Classic);
                saved.shellLayout = 0;
            }
            uiPrefs_.look = saved.look;
            setShellLayout(saved.shellLayout);
            lookDirty_ = true;
        }
        const bool onNewLook = uiPrefs_.look.look == int(looks::LookId::ForgeTerminal) && uiPrefs_.shellLayout == 1;
        newLookCard_ = !newLookCardDone_ && !onNewLook && !uiConfigDeterministic_;
    } else {
        // The first start (no prefs yet) opens straight on the scene: no welcome in front of it (Help > Getting started brings it up).
        const bool realStart = options_.uiTest.empty() && options_.demo.empty() && !options_.benchmark;
        calmFirstStart_ = calmStartAllowed();
#if SF_UPDATE_CHECK && defined(__ANDROID__)
        showWelcome_ = realStart; // (the Android app's one network request is said in the welcome's first start: it stays there until it moves to a note of its own)
#endif
        startInputStyle_ = uiPrefs_.inputStyle; // a new install: SculptForge's keys until the welcome's choice
        // The OS language, if SculptForge has it (PanelSupport.cpp). Never for a headless display, a test, a demo, a
        // studio build (its profile sets the language) or a ui.json someone already made.
        const char* driver = SDL_GetCurrentVideoDriver();
        const bool noScreen = driver && (std::strcmp(driver, "offscreen") == 0 || std::strcmp(driver, "dummy") == 0);
        if (realStart && !noScreen && !uiConfigDeterministic_ && !studioMembership() && !fileExists(uiConfigPath()))
            offerFirstRunLanguage(osLanguageTag());
        newLookCardDone_ = true; // a new install starts in the new look (or ui.json's): nothing to announce
    }
    const InstallerChoice installer = applyInstallerChoices();
    // Show SculptForge on Discord. A project.json that is there but unreadable or broken may hold "off": not new.
    discordPrefs_.enabled = discord::enabledAtStart(!fileExists(prefDir_ + "project.json"), discordPrefs_.enabled,
                                                    SDL_GetPlatform(), studioMode().setup, installer.discordPresence);
    initSelfUpdate(); // a just-installed version counts its start (PanelUpdate.cpp)
    recentFiles_ = pruneRecentFiles(std::move(recentFiles_), fileExists);
    // (the starts milestone: counted on this computer only, never sent)
    if (!supportCardTestMode()) supportCardPrefs_.starts = std::min(supportCardPrefs_.starts + 1, 100000000);
    ++featuredLaunch_; // (the featured creator card moves on a start: core/Featured.h)
    loadFeaturedCache();
    saveProjectPrefs(); // records this version, so What's New shows once
    updateDiscordPresence(); // on if it was left on (PanelIntegrations.cpp)
    // The full membership card on the first start (Support.h); after an update, the small card's moment; then a
    // milestone due (the starts are counted above).
    startupUpdateMoment();
    launchSupportCard(!hadPrefs || firstCardOwed_,
                      std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count(),
                      supportCardTestMode());
    memberMilestoneCheck();

#if SF_UPDATE_CHECK
    const int64_t now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    applyUpdatePolicy();
    std::string mirror;
    const bool localOnly = updateCheckLocalOnly(!options_.uiTest.empty() || !options_.benchmarkScript.empty(),
                                                options_.throwawayProfile,
                                                updateFeedSource(studioMode(), std::getenv("SF_UPDATE_FEED"), mirror));
    if (updateCheckWanted(checkUpdates_, std::getenv("SF_NO_UPDATE_CHECK") != nullptr, localOnly,
                          updateCheckedAt_, now))
        startUpdateCheck(false);
#endif
    { // The launch appeal waits half an hour after a crash (recovery first): the crash log's marker (CrashLog.h
      // previousCrashed) and the time of its last line (the previous log's last write).
        const int64_t nowSec =
            std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
        int64_t crashedAt = 0;
        std::error_code ec;
        if (crashlog::previousCrashed() && !crashlog::previousPath().empty()) {
            const auto written = std::filesystem::last_write_time(fsPath(crashlog::previousPath()), ec);
            if (!ec)
                crashedAt = nowSec - int64_t(std::chrono::duration_cast<std::chrono::seconds>(
                                                 std::filesystem::file_time_type::clock::now() - written).count());
        }
        launchAppealCrashRecent_ = crashRestartRecent(crashlog::previousCrashed(), crashedAt, nowSec);
    }
    launchAppeal(); // (after the update policy: a studio's update lock counts)

    rollBackPerfTrial(); // (PerfSettings.cpp: the last session crashed with experimental settings on: back off, and a note)
    findRecovery();
}

// An autosave newer than the last clean exit means the previous session ended unexpectedly (app/RecoveryFiles.h).
void App::findRecovery() {
    recoveryFile_ = recovery::offered(prefDir_);
    offerRestore_ = recoveryUnanswered_ = !recoveryFile_.empty();
    // (iPadOS and Android end apps without a clean quit; a sculpt saved on the way to the background comes back without the crash
    // prompt. Only those two write the marker: App::saveForBackground)
    std::error_code ec, ec3;
    const auto saved = std::filesystem::last_write_time(fsPath(recoveryFile_), ec);
    const auto bgSaved = std::filesystem::last_write_time(fsPath(prefDir_ + "background_saved"), ec3);
    if (background::restoresQuietly(offerRestore_, !ec3, saved, bgSaved)) offerRestore_ = false, restoreQuietly_ = true;
    recoveryHeld_ = offerRestore_ || restoreQuietly_;
}

// The offered autosave; with none offered, the current one, else the one before a skipped prompt.
std::string App::recoveryPath() const {
    if (!recoveryFile_.empty()) return recoveryFile_;
    return fileExists(autosavePath(prefDir_)) ? autosavePath(prefDir_) : autosavePrevPath(prefDir_);
}

// The offered autosave opened as unsaved work.
void App::restoreAutosave() {
    std::string autosave = recoveryPath();
    recovery::takeBack(prefDir_, autosave);
    recoveryFile_ = autosave;
    lastCommandOk_ = false;
    runCommand("open_project", {{"path", autosave}});
    if (lastCommandOk_) {
        doc_.path.clear();     // Save asks where to put it
        doc_.modified = true;  // still unsaved work
        autosaveWritten_ = true;
        recoveryUnanswered_ = false;
    }
}

void App::markBackgroundSaved() {
    if (prefDir_.empty() || instanceLockWaiting_ || autosaveHeld() || recoveryUnanswered_) return; // (unanswered: ask again, never restore quietly)
    std::ofstream(fsPath(prefDir_ + "background_saved"), std::ios::binary | std::ios::trunc) << "saved on the way to the background\n";
}

void App::finishProject() {
    if (startupMarkerFrames_ > 0) clearStartupMarker(); // (quit before the frames: it did open. A stale marker stays.)
    if (!interactive() || prefDir_.empty()) return;
    finishSelfUpdate(); // an update left for Later installs now
    saveProjectPrefs();
    dropKeptAutosave();
    // (no clean_exit while the Welcome back card is unanswered, or a closed store gate holds the autosave: offered again)
    if (!recoveryUnanswered_ && !autosaveHeld()) recovery::markCleanExit(prefDir_);
}

void App::saveProjectPrefs() {
    if (prefDir_.empty() || instanceLockWaiting_) return; // (a copy without the one-copy lock never writes what the other one owns)
    Json prefs = Json::object(), recent = Json::array();
    for (const auto& p : recentFiles_) recent.push(p);
    prefs.set("recent_files", std::move(recent));
    prefs.set("autosave_minutes", autosaveMinutes_);
    if (!startupProject_.empty())
        prefs.set("startup_project", startupProject_ == prefDir_ + "startup" + kProjectExtension ? std::string("startup") + kProjectExtension : startupProject_);
    if (startInputStyle_ >= 0) prefs.set("input_style", startInputStyle_);
    prefs.set("last_seen_version", std::string(SCULPTFORGE_VERSION));
    prefs.set("check_updates", checkUpdates_);
    prefs.set("installer_stamp", double(installerStamp_));
    prefs.set("update_checked_at", double(updateCheckedAt_));
    prefs.set("featured_launch", double(featuredLaunch_));
    if (!featuredHidden_.empty()) {
        Json hidden = Json::array();
        for (const std::string& h : featuredHidden_) hidden.push(h);
        prefs.set("featured_hidden", std::move(hidden));
    }
    if (!updateSkipped_.empty()) prefs.set("update_skipped", updateSkipped_);
    prefs.set("update_channel", std::string(updateChannel_ == UpdateChannel::Preview ? "preview" : "stable"));
    prefs.set("member_builds", memberBuilds_ && !memberSessionOnly_);
    if (memberBuilds_ && !memberSessionOnly_ && !memberLogin_.empty()) prefs.set("member_login", memberLogin_);
    prefs.set("supporter", supportCardPrefs_.supporter); // the membership cards (Support.h)
    if (firstCardOwed_) prefs.set("first_card_owed", true);
    prefs.set("big_mesh_tip_done", bigMeshTipDone_); // the one big-mesh tip (BigMeshTip.h)
    prefs.set("support_card_shown_at", double(supportCardPrefs_.shownAt));
    if (!supportCardPrefs_.appealVersion.empty()) prefs.set("appeal_version", supportCardPrefs_.appealVersion);
    if (supportCardPrefs_.updateOwed) prefs.set("update_card_owed", true);
    prefs.set("member_card_hidden_until", double(supportCardPrefs_.hiddenUntil));
    if (supportCardPrefs_.appealHiddenUntil > 0) prefs.set("appeal_hidden_until", double(supportCardPrefs_.appealHiddenUntil));
    if (supportCardPrefs_.appealHero >= 0) prefs.set("appeal_hero", supportCardPrefs_.appealHero);
    if (storeCache_.confirmedAt > 0) prefs.set("store_member_confirmed_at", double(storeCache_.confirmedAt));
    if (storeCache_.highestSeen > 0) prefs.set("store_clock_seen", double(storeCache_.highestSeen));
    if (!storeCache_.product.empty()) prefs.set("store_member_product", storeCache_.product);
    if (storeCache_.ended) prefs.set("store_member_ended", true);
    if (storeCache_.unlocked) prefs.set("store_app_unlocked", true);
    if (storeCache_.trialStart > 0) prefs.set("store_trial_start", double(storeCache_.trialStart));
    if (storeCache_.trialSeen > 0) prefs.set("store_trial_seen", double(storeCache_.trialSeen));
    if (!signinToken_.token.empty()) prefs.set("signin_token", signinToken_.token); // (signed, bound to this install: not secret)
    if (!signinToken_.own.empty()) prefs.set("signin_own", signinToken_.own);
    if (signinToken_.iat > 0) prefs.set("signin_iat", double(signinToken_.iat));
    if (signinToken_.highestSeen > 0) prefs.set("signin_clock_seen", double(signinToken_.highestSeen));
    if (signinToken_.revoked) prefs.set("signin_revoked", true);
    if (signinToken_.ended) prefs.set("signin_ended", true);
    if (!supportCardPrefs_.memberKey.empty()) prefs.set("member_key", supportCardPrefs_.memberKey);
    if (!supportCardPrefs_.challengeSeen.empty()) prefs.set("member_card_challenge", supportCardPrefs_.challengeSeen);
    {
        const SupportCardPrefs& c = supportCardPrefs_;
        prefs.set("member_card_not_now", c.notNow);
        prefs.set("member_card_shown", c.shownCount);
        prefs.set("member_card_starts", c.starts);
        prefs.set("member_card_saves", c.saves);
        prefs.set("member_card_milestones", int(c.milestonesShown));
        prefs.set("member_card_sculpt_seconds", std::floor(c.sculptSeconds));
        if (c.feed.present) {
            Json f = Json::object(), funded = Json::array();
            for (const auto& n : c.feed.funded) funded.push(n);
            f.set("funded", std::move(funded));
            f.set("founding_taken", c.feed.foundingTaken);
            f.set("founding_limit", c.feed.foundingLimit);
            f.set("member_requests", c.feed.memberRequests);
            prefs.set("member_card_feed", std::move(f));
        }
    }
    prefs.set("discord_presence", discordPrefs_.enabled); // Preferences > Integrations (PanelIntegrations.cpp)
    if (discordPrefs_.optionsNote) prefs.set("discord_options_note", true);
    if (!uiConfigDeterministic_) {
        Json look = Json::object();
        lookToJson(uiPrefs_, look);
        prefs.set("ui_look", std::move(look));
    }
    prefs.set("new_look_card_done", newLookCardDone_);
    prefs.set("quick_tour_done", quickTourDone_);
    prefs.set("confirm_subdivide", uiPrefs_.confirmSubdivide);
    prefs.set("confirm_remesh_levels", uiPrefs_.confirmRemeshLevels);
    prefs.set("confirm_part_delete", uiPrefs_.confirmPartDelete);
    prefs.set("confirm_part_merge", uiPrefs_.confirmPartMerge);
    Json colours = Json::array(); // the left shelf's recent colours, newest first
    for (const glm::vec3& c : recentColors_) colours.push(vec3Json(c));
    prefs.set("recent_colors", std::move(colours));
    std::string err; // (temp file, then rename: a quit that ends mid-write leaves the last one whole)
    if (!writeJsonAtomic(prefDir_ + "project.json", prefs, err)) {
        SDL_Log("%s", err.c_str());
        status_ = "Recent projects couldn't be saved. " + err;
    }
}

void App::rememberPaintColor(const glm::vec3& linear) {
    // Already the newest: nothing to move or save (each stroke with the same colour lands here).
    auto same = [&](const glm::vec3& c) { return glm::all(glm::lessThan(glm::abs(c - linear), glm::vec3(0.5f / 255.0f))); };
    if (!recentColors_.empty() && same(recentColors_.front())) return;
    recentColors_.erase(std::remove_if(recentColors_.begin(), recentColors_.end(), same), recentColors_.end());
    recentColors_.insert(recentColors_.begin(), linear);
    if (recentColors_.size() > kRecentColorsMax) recentColors_.resize(kRecentColorsMax);
    saveProjectPrefs();
}

std::string App::aiReplacedPath(int k) const {
    return prefDir_.empty() ? std::string() : prefDir_ + (k ? "ai-replaced." + std::to_string(k) + ".sfproj" : "ai-replaced.sfproj");
}

bool App::aiKeepReplacedScene() {
    if (prefDir_.empty()) return false;
    if (!settleStrokes()) return false; // (before the older copies move up)
    std::error_code ec;
    for (int k = 2; k >= 1; --k) // ai-replaced.sfproj -> .1 -> .2 (the oldest of 3 goes)
        if (std::filesystem::is_regular_file(fsPath(aiReplacedPath(k - 1)), ec))
            std::filesystem::rename(fsPath(aiReplacedPath(k - 1)), fsPath(aiReplacedPath(k)), ec);
    storeProjectSettings();
    std::string err;
    if (!saveProject(aiReplacedPath(), doc_, err, /*autosave*/ true)) {
        SDL_Log("AI-replaced scene not kept: %s", err.c_str());
        return false;
    }
    return true;
}

void App::recoverAiReplaced() {
    const std::string path = aiReplacedPath();
    std::error_code ec;
    if (path.empty() || !std::filesystem::is_regular_file(fsPath(path), ec)) {
        status_ = tr("No AI-replaced scene to recover");
        return;
    }
    confirmDiscard([this, path] {
        lastCommandOk_ = false;
        runCommand("open_project", {{"path", path}});
        if (lastCommandOk_) { // as Restore does with an autosave
            doc_.path.clear();    // Save asks where to put it
            doc_.modified = true; // still unsaved work
            status_ = tr("AI-replaced scene recovered: save it to keep it");
        }
    });
}

void App::rememberRecent(const std::string& path) {
    if (path.empty() || prefDir_.empty()) return;
    std::error_code ec;
    std::string full = utf8(std::filesystem::absolute(fsPath(path), ec).lexically_normal());
    if (ec) full = path;
    if (isRecoveryCopy(full)) return; // (the app's own autosaves and AI-replaced copies)
    recentFiles_ = addRecentFile(std::move(recentFiles_), full);
    saveProjectPrefs();
}

void App::tickBigMeshTip() {
    // Not in renders, recordings, demos or benchmarks; UI tests (a demo script) only when they set the threshold
    // (tests/ui/big_mesh_tip.sfui), so it never sits over another test's clicks.
    const char* testThreshold = std::getenv("SF_BIG_MESH_TIP_TRIANGLES");
    const bool uiTest = !options_.uiTest.empty();
    if (!options_.renderPath.empty() || !options_.recordPath.empty() || (demo_ && !uiTest) ||
        (uiTest && !(testThreshold && *testThreshold)) || options_.benchmark || proof_)
        return;
    // It waits for a quiet moment (no stroke, no card or tour), then shows once.
    const bool busy = doc_.sculptor.strokeActive() || showWelcome_ || showWhatsNew_ || whatsNewOpen() || supportCardOpen() ||
                      quickTourOpen_;
    if (bigMeshTipDue(sceneTrianglesWithMicro(), bigMeshTipTriangles(), bigMeshTipDone_, busy)) {
        bigMeshTipDone_ = true; // once only, written now: a crash or a forced quit doesn't bring it back
        bigMeshTipOpen_ = true;
        saveProjectPrefs();
        redrawAt_ = double(SDL_GetTicksNS()) * 1e-9; // (a frame to show it, asleep or not)
    }
}

// A second launch left a request (core/SingleInstance.h): come to the front and open its file, as if it had been dropped
// on the window (it asks about unsaved work first). Asleep or awake, a few times a second.
void App::pollInstanceRequest(float dt) {
    instancePollTimer_ += dt;
    if (instancePollTimer_ < 0.2f) return;
    instancePollTimer_ = 0.0f;
    if (selfUpdateStage_ == SelfUpdateStage::Restarting) return; // (the new version is starting: a request left now is its to take)
    if (instanceLockWaiting_) { // an update's restart: the old version closes, then this copy is the one (never blocks, a few checks a second)
        bool raise = false;
        const bool got = single_instance::pollWithoutLock(prefDir_, instanceQueuedOpen_, raise); // (a file opened meanwhile is kept for the lock)
        if (raise && window_) SDL_RaiseWindow(window_);
        if (got) {
            instanceLockWaiting_ = false;
            SDL_Log("single instance: the previous version has closed; this copy holds the lock now");
            if (!instanceQueuedOpen_.empty()) { // once, as the dropped file it is
                const std::string path = std::move(instanceQueuedOpen_);
                instanceQueuedOpen_.clear();
                std::error_code ec;
                if (std::filesystem::is_regular_file(fsPath(path), ec) && !capture::isVideoFile(path)) openPathConfirmed(path);
            }
        } else if (double(SDL_GetTicksNS()) * 1e-9 - instanceLockSince_ > 30.0 && instanceLockSince_ > 0.0) {
            SDL_Log("single instance: the previous version still holds the lock after 30 s; waiting (prefs and autosave are not written meanwhile)");
            instanceLockSince_ = -1.0; // (said once)
        }
        return;
    }
    if (!single_instance::requestPending(prefDir_)) return;
    std::string path;
    if (!single_instance::takeRequest(prefDir_, path)) return;
    if (window_) {
        SDL_ShowWindow(window_);
        SDL_RestoreWindow(window_);
        SDL_RaiseWindow(window_);
    }
    activeUntil_ = std::max(activeUntil_, double(SDL_GetTicksNS()) * 1e-9 + 1.0);
    std::error_code ec;
    if (!path.empty() && std::filesystem::is_regular_file(fsPath(path), ec) && !capture::isVideoFile(path)) openPathConfirmed(path);
}

void App::tickProject(float dt) {
    updateTitle();
    if (saveQueuedNs_ && !saveQueued()) saveQueuedNs_ = 0;
    if (saveQueuedNs_ && SDL_GetTicksNS() - saveQueuedNs_ > 10 * SDL_NS_PER_SECOND) {
        saveQueuedNs_ = 0;
        status_ = "Not saved yet: still finishing your strokes";
    }
    if (!interactive() || prefDir_.empty()) return;
    pollInstanceRequest(dt);
    if (!unsaved()) {
        autosaveTimer_ = 0.0f;
        if (autosaveWritten_ && !autosaveHeld()) { // nothing left to recover
            std::error_code ec;
            std::filesystem::remove(fsPath(autosavePath(prefDir_)), ec);
            std::filesystem::remove(fsPath(recovery::infoPath(autosavePath(prefDir_))), ec);
            autosaveWritten_ = false;
            autosaveRevision_ = ~uint64_t(0);
        }
        return;
    }
    autosaveTimer_ += dt;
    const uint64_t revision = doc_.undo.revision() * 1000003u + doc_.splatsVersion;
    // Edits only `modified` tracks (layer weights, Python setters) leave the revision alone, so
    // while it is set autosave every interval rather than trusting an unchanged revision.
    if (autosaveMinutes_ <= 0 || autosaveTimer_ < float(autosaveMinutes_) * 60.0f || doc_.sculptor.strokeActive() || strokesWaiting() ||
        drag_ == Drag::Tube || // (a tube point drag shows a coarse preview, not the Part)
        panel_.hiding() ||     // (Make panel's preview holds the Part's faces hidden while a slider is held)
        (revision == autosaveRevision_ && !doc_.modified))
        return;
    autosaveTimer_ = 0.0f;
    autosaveNow();
}

// The first autosave of a session never replaces the one a session before it left: that one is kept as
// autosave.prev.sfproj (a crash, then a start whose Restore prompt was skipped or declined, must not cost the work).
bool App::autosaveNow() {
    // (UI tests run as a demo script, so interactive() is false there; they set prefDir_ before it and write the file too.)
    const bool recording = !options_.renderPath.empty() || !options_.recordPath.empty() || (demo_ && options_.uiTest.empty());
    if (recording || prefDir_.empty() || instanceLockWaiting_ || autosaveHeld()) return false;
    if (!settleStrokes()) return false; // (before dirty() is asked: a model's first stroke counts only once it is done)
    if (!doc_.dirty()) return false;
    const uint64_t revision = doc_.undo.revision() * 1000003u + doc_.splatsVersion;
    std::error_code ec;
    if (recoveryUnanswered_ && !recovery::setAside(prefDir_, recoveryFile_)) { // (never written over)
        status_ = "Autosave failed: the autosave waiting to be restored couldn't be set aside";
        return false;
    }
    if (!autosaveWritten_ && std::filesystem::is_regular_file(fsPath(autosavePath(prefDir_)), ec)) {
        std::filesystem::rename(fsPath(autosavePath(prefDir_)), fsPath(autosavePrevPath(prefDir_)), ec);
        std::filesystem::rename(fsPath(recovery::infoPath(autosavePath(prefDir_))), fsPath(recovery::infoPath(autosavePrevPath(prefDir_))), ec);
    }
    autosaveTimer_ = 0.0f;
    storeProjectSettings();
    std::string err;
    if (!saveProject(autosavePath(prefDir_), doc_, err, /*autosave*/ true)) {
        status_ = "Autosave failed: " + err;
        autosaveTimer_ = std::max(0.0f, float(autosaveMinutes_) * 60.0f - 10.0f); // (again in 10 s, not in a whole interval)
        return false;
    }
    autosaveRevision_ = revision;
    autosaveWritten_ = true;
    // The project's name rides beside it, so the Welcome back card can say what is saved.
    std::ofstream(fsPath(recovery::infoPath(autosavePath(prefDir_))), std::ios::binary | std::ios::trunc) << recovery::infoText(autosaveProjectName());
    SDL_Log("Autosaved to %s", autosavePath(prefDir_).c_str());
    return true;
}

// The name the Welcome back card shows for the autosave: the project's file name, else its Part's (never the default "Sculpt").
std::string App::autosaveProjectName() const {
    if (!doc_.path.empty()) return utf8(fsPath(doc_.path).stem());
    if (!recoveryName_.empty()) return recoveryName_;
    const std::string& part = doc_.activePartInfo().name;
    return part == "Sculpt" ? std::string() : part;
}

// "Start fresh" kept the old autosave; the next save or a normal quit lets it go (the session's own autosave is the tick's to remove).
void App::dropKeptAutosave() {
    if (!recoveryKept_ || prefDir_.empty() || autosaveHeld()) return;
    recoveryKept_ = false;
    if (recoveryFile_ == recovery::heldFile(prefDir_)) { // the one declined; a later crash's autosave stays
        recovery::removeAutosave(recoveryFile_);
        return;
    }
    std::error_code ec;
    for (const std::string& f : {autosavePrevPath(prefDir_), autosaveWritten_ ? std::string() : autosavePath(prefDir_)}) {
        if (f.empty()) continue;
        std::filesystem::remove(fsPath(f), ec);
        std::filesystem::remove(fsPath(recovery::infoPath(f)), ec);
    }
}

void App::saveProjectAs(bool forceDialog) {
    if (!forceDialog && isProjectPath(doc_.path)) {
        saveProjectTo(doc_.path);
        return;
    }
    std::string suggestion;
    if (!doc_.path.empty()) suggestion = utf8(fsPath(doc_.path).replace_extension(kProjectExtension));
    else if (const std::string name = saveNameFile(recoveryName_.c_str(), "sfproj"); !name.empty()) { // a recovery copy's name
        const char* docs = SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS);
        const std::filesystem::path folder = !recentFiles_.empty() ? fsPath(recentFiles_.front()).parent_path()
                                             : docs                ? fsPath(docs)
                                                                   : std::filesystem::path();
        suggestion = utf8(folder / fsPath(name));
    }
    sf::dialogs::saveFile(onProjectChosen, &dialogRequests_[int(FileAction::SaveProject)], window_, kProjectFilters, 2,
                           suggestion.empty() ? nullptr : suggestion.c_str());
}

void App::chooseStartupProject() {
    static const SDL_DialogFileFilter kFilters[] = {{"SculptForge projects", "sfproj"}, {"All files", "*"}};
    sf::dialogs::openFile(onProjectChosen, &dialogRequests_[int(FileAction::StartupProject)], window_, kFilters, 2, nullptr, false);
}

// A save that must not run while strokes are being placed: the whole step waits for them, as Ctrl+S does (saveProjectTo).
void App::holdSaveStep(const char* step) {
    if (!saveQueued() && !runningQueue_) saveQueuedNs_ = SDL_GetTicksNS();
    drainQueue_.emplace_back(step, Args{});
    status_ = drainStatus();
    lastCommandOk_ = true;
}

// A copy of the scene as it is now, in the settings folder; the open project keeps its name and its unsaved mark.
void App::saveAsStartupProject() {
    if (strokesWaiting()) return holdSaveStep(kHeldStartup);
    if (!settleStrokes()) return; // (a stroke with the pen still down ends first: the mesh is never read while it moves)
    if (prefDir_.empty()) {
        status_ = "The startup project needs the settings folder, and there is none on this computer";
        return;
    }
    const std::string path = prefDir_ + "startup" + kProjectExtension;
    storeProjectSettings();
    std::string err;
    if (!saveProject(path, doc_, err, /*autosave*/ true)) {
        status_ = "The startup project wasn't saved. " + err;
        return;
    }
    startupProject_ = path;
    clearStartupMarker();
    saveProjectPrefs();
    status_ = "Saved as your startup project: it opens at each start";
}

std::string App::startupMarkerPath() const { return prefDir_.empty() ? std::string() : prefDir_ + "startup.opening"; }

void App::clearStartupMarker() {
    startupMarkerFrames_ = 0;
    std::error_code ec;
    if (!prefDir_.empty()) std::filesystem::remove(fsPath(startupMarkerPath()), ec);
}

// At the start, before anything the person asked for (a file named on the command line, a crash's Welcome back) is in front.
void App::openStartupProject() {
    if (startupProject_.empty() || !interactive() || recoveryHeld_ || offerRestore_ || restoreQuietly_) return;
    if (!prefDir_.empty() && fileExists(startupMarkerPath())) {
        status_ = "SculptForge stopped while the startup project " + fileNameUtf8(startupProject_) +
                  " was opening: starting with a sphere. Preferences > Files opens it.";
        return;
    }
    openStartupCopy();
}

void App::openStartupCopy() {
    if (startupProject_.empty()) return;
    const std::string path = startupProject_;
    if (!isProjectPath(path) || !fileExists(path)) {
        status_ = "The startup project " + fileNameUtf8(path) + " isn't there: starting with a sphere. Preferences > Files changes it.";
        return;
    }
    if (!prefDir_.empty()) std::ofstream(fsPath(startupMarkerPath()), std::ios::binary | std::ios::trunc) << "opening\n";
    const std::vector<std::string> recent = recentFiles_;
    lastCommandOk_ = false;
    runCommand("open_project", {{"path", path}});
    if (!lastCommandOk_) {
        clearStartupMarker(); // (it failed with a message: nothing stopped)
        status_ = "The startup project " + fileNameUtf8(path) + " couldn't be opened: starting with a sphere. Preferences > Files changes it.";
        return;
    }
    startupMarkerFrames_ = 10;
    doc_.path.clear(); // an untitled copy: Save asks for a name, the startup file stays as it is
    recentFiles_ = recent; // (opening it at a start doesn't move or drop an entry)
    saveProjectPrefs();
    status_ = "Started from your startup project " + fileNameUtf8(path) + ". Save asks for a name.";
}

void App::drawFilesPrefs() {
    ImGui::TextUnformatted(tr("Startup project"));
    if (startupProject_.empty()) ImGui::TextDisabled("%s", tr("None: SculptForge starts with a sphere."));
    else {
        ImGui::TextWrapped("%s", fileNameUtf8(startupProject_).c_str());
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", startupProject_.c_str());
        if (!fileExists(startupProject_)) {
            ImGui::PushStyleColor(ImGuiCol_Text, theme::danger);
            ImGui::TextWrapped("%s", tr("This file isn't there any more: SculptForge starts with a sphere."));
            ImGui::PopStyleColor();
        }
    }
    if (!startupProject_.empty() && !startupMarkerFrames_ && !prefDir_.empty() && fileExists(startupMarkerPath())) {
        ImGui::PushStyleColor(ImGuiCol_Text, theme::danger);
        ImGui::TextWrapped("%s", tr("SculptForge stopped while this project was opening, so it is not opened at start. Open it here to try again."));
        ImGui::PopStyleColor();
        ui::ActionButton(*this, "file.startup_open", ImVec2(-1, 0));
    }
    ui::ActionButton(*this, "file.startup_choose", ImVec2(-1, 0));
    ui::ActionButton(*this, "file.startup_save_current", ImVec2(-1, 0));
    ui::ActionButton(*this, "file.startup_clear", ImVec2(-1, 0));
    ui::HelpText("Startup project", nullptr,
                 "Opens at each start as an untitled copy, so Save asks for a name and the startup file is never written over. "
                 "A missing file falls back to the normal start, with a note in the status line. Clear goes back to a sphere.",
                 "Preferences > Files");
}

// One click: the project goes to the next free name beside it (core/Project.h nextVersionPath). The earlier file stays as it was
// last saved; an untitled scene has no name to count from, so it asks for one as Save As does.
void App::saveVersionUp() {
    if (strokesWaiting()) return holdSaveStep(kHeldVersionUp); // (the name is picked when it runs: a second press gets the next one)
    if (!settleStrokes()) return;
    if (!isProjectPath(doc_.path)) {
        saveProjectAs(true);
        return;
    }
    for (int tries = 0; tries < 8; ++tries) {
        const std::string next = nextVersionPath(doc_.path, fileExists);
        if (next.empty()) {
            status_ = "Save Version Up found no free name beside " + utf8(fsPath(doc_.path).filename()) + ". Use Save As.";
            return;
        }
        saveProjectTo(next, /*newFile*/ true);
        if (lastCommandOk_) {
            status_ = "Saved as " + utf8(fsPath(next).filename()) + ". The earlier version is as you last saved it.";
            return;
        }
        if (!fileExists(next)) return; // (not a name somebody else just took: the reason is in the status line)
    }
}

void App::saveVisiblePartsAs() {
    std::string suggestion;
    if (!doc_.path.empty()) suggestion = utf8(fsPath(doc_.path).replace_extension().concat("-visible").replace_extension(kProjectExtension));
    sf::dialogs::saveFile(onProjectChosen, &dialogRequests_[int(FileAction::SaveVisibleParts)], window_, kProjectFilters, 2,
                           suggestion.empty() ? nullptr : suggestion.c_str());
}

void App::saveProjectTo(const std::string& path, bool newFile) {
    if (path.empty()) { // dialog cancelled
        continueAfterSave_ = false;
        discardAction_ = nullptr;
        return;
    }
    if (strokesWaiting()) { // by button, menu, key or dialog alike: the window goes on, the file is written once the strokes are in
        if (!saveQueued() && !runningQueue_) saveQueuedNs_ = SDL_GetTicksNS();
        drainQueue_.emplace_back(kHeldSave, Args{{"path", path}}); // (newFile is never asked for while strokes wait: saveVersionUp)
        status_ = drainStatus();
        lastCommandOk_ = true;
        return;
    }
    Args args{{"path", path}};
    if (newFile) args.emplace("new_file", true);
    runCommand("save_project", args);
    if (!lastCommandOk_ && isRecoveryCopy(path)) { // one of the recovery copies was picked: ask for another name
        saveProjectAs(true);
        return;
    }
    if (!lastCommandOk_ && status_.find("Not saved over ") != std::string::npos) { // (core/FileReplace.h: held by another program, or read-only)
        notSavedOver_ = utf8(fsPath(path).filename());
        notSavedKept_ = utf8(keptBeside(fsPath(path)));
    }
    if (lastCommandOk_) {
        countMemberSave(); // (the 100th save milestone: counted on this computer only)
        dropKeptAutosave();
    }
    if (continueAfterSave_) {
        continueAfterSave_ = false;
        auto action = std::move(discardAction_);
        discardAction_ = nullptr;
        if (doc_.dirty() || !action) return; // only once the work is really saved
        if (runningQueue_) afterQueue_ = std::move(action); // (runDrainQueue goes on with it)
        else askUnsaved(std::move(action));
    }
}

void App::storeProjectSettings() {
    Json& s = doc_.projectSettings;
    if (!s.isObject()) s = Json::object();
    Json cam = Json::object();
    cam.set("target", vec3Json(camera_.target));
    cam.set("distance", double(camera_.distance));
    cam.set("yaw", double(camera_.yaw));
    cam.set("pitch", double(camera_.pitch));
    cam.set("roll", double(camera_.roll));
    cam.set("fov_y", double(camera_.fovY));
    cam.set("shift_x", double(camera_.shift.x));
    cam.set("shift_y", double(camera_.shift.y));
    s.set("camera", std::move(cam));
    std::vector<NamedCamera> views;
    for (const SavedView& v : savedViews_) views.push_back({v.name, v.camera});
    s.set("views", savedViewsToJson(views));

    Json render = Json::object();
    render.set("wireframe", renderSettings_.wireframe);
    render.set("xray", renderSettings_.xray); // (display only: see-through, with its strength)
    render.set("xray_opacity", double(renderSettings_.xrayOpacity));
    render.set("base_color", vec3Json(renderSettings_.baseColor));
    render.set("show_vertexpaint", renderSettings_.showVertexPaint);
    render.set("color_tints_material", renderSettings_.colorTintsMaterial);
    render.set("show_mask", renderSettings_.showMask);
    render.set("show_facegroups", renderSettings_.showFaceGroups);
    render.set("show_mesh", renderSettings_.showMesh);
    render.set("show_splats", renderSettings_.showSplats);
    render.set("splat_opacity", double(renderSettings_.splatOpacity));
    render.set("flat_shading", renderSettings_.flatShading);
    render.set("unlit", renderSettings_.unlit);
    render.set("backface_culling", renderSettings_.backfaceCulling);
    render.set("background", std::string(renderSettings_.gradientBackground ? "gradient" : "flat"));
    render.set("background_color", vec3Json(renderSettings_.backgroundColor));
    {
        Json light = Json::object(); // the Lit Sphere / studio light (#80)
        light.set("yaw", double(renderSettings_.lightYaw));
        light.set("pitch", double(renderSettings_.lightPitch));
        light.set("intensity", double(renderSettings_.lightIntensity));
        light.set("ambient", double(renderSettings_.lightAmbient));
        render.set("light", light);
    }
    if (!renderSettings_.lights.empty()) { // the added lights (Material > Light > Lights)
        Json lights = Json::array();
        for (const ViewLight& l : renderSettings_.lights) {
            Json o = Json::object();
            o.set("role", std::string(viewLightRoleName(l.role)));
            o.set("yaw", double(l.yaw));
            o.set("pitch", double(l.pitch));
            o.set("color", vec3Json(l.color));
            o.set("intensity", double(l.intensity));
            o.set("shadows", l.shadows);
            lights.push(o);
        }
        render.set("lights", lights);
    }
    render.set("litsphere", renderSettings_.litsphere < 0 ? std::string() : std::string(litsphereName(renderSettings_.litsphere)));
    // Viewport shading (Material > Viewport Shading): Lit Sphere or PBR with its environment.
    {
        const RenderSettings& v = renderSettings_;
        Json pbr = Json::object();
        pbr.set("shading", std::string(v.pbr() ? "pbr" : "lit_sphere"));
        pbr.set("environment", environments()[size_t(std::clamp(v.environment, 0, environmentCount() - 1))].id);
        pbr.set("rotation", double(v.environmentRotation));
        pbr.set("environment_fixed", std::string(v.environmentFixedToView ? "view" : "world"));
        pbr.set("exposure", double(v.exposure));
        pbr.set("tone_map", std::string(toneMapId(v.toneMap)));
        pbr.set("background", v.environmentBackground);
        pbr.set("background_blur", double(v.backgroundBlur));
        pbr.set("roughness", double(v.pbrRoughness));
        pbr.set("metallic", double(v.pbrMetallic));
        pbr.set("cavity", double(v.pbrCavity));
        render.set("viewport", std::move(pbr));
        // The whole lit look as one object (core/LightingPreset.h): what the Eevee render options' "Use viewport lighting" and
        // other tools read. Opening a project takes the values above; the shadows and AO stay the member's preferences.
        render.set("lighting", lightingPresetToJson(currentLighting()));
    }
    // A custom Lit Sphere travels inside the project (a PNG attachment), so the project opens with it on any machine.
    for (auto it = doc_.projectFiles.begin(); it != doc_.projectFiles.end();)
        it = it->first.rfind("litspheres/", 0) == 0 ? doc_.projectFiles.erase(it) : std::next(it);
    if (std::vector<uint8_t> png; isCustomLitSphere(renderSettings_.litsphere) && encodeLitSpherePng(renderSettings_.litsphere, png)) {
        const std::string file = litsphereAttachmentName(litsphereName(renderSettings_.litsphere));
        doc_.projectFiles[file] = std::move(png);
        render.set("litsphere_file", file);
    }
    // (each Part's own custom Lit Sphere, part_material, is embedded by core/Project.cpp's saveProject itself)
    s.set("render", std::move(render));

    Json brush = Json::object();
    brush.set("type", brushName(brush_));
    brush.set("radius_px", double(radiusPx_));
    brush.set("strength", double(strength_));
    brush.set("smooth_strength", double(smoothStrength_));
    brush.set("smooth_keep_volume", smoothKeepVolume_);
    brush.set("smooth_group_borders", smoothGroupBorders_);
    if (!accumulate_) brush.set("accumulate", false); // (on is the default: projects stay as they were)
    brush.set("rgb_intensity", double(rgbIntensity_));
    if (paintBlend_ != 0) brush.set("paint_blend", brushBlendId(paintBlend_));
    brush.set("focal_shift", double(focalShift_));
    brush.set("invert", invertToggle_);
    brush.set("front_faces_only", frontFacesOnly_);
    brush.set("connected_only", uiPrefs_.connectedOnly);
    brush.set("view_falloff", uiPrefs_.viewFalloff);
    brush.set("surface_distance", uiPrefs_.surfaceDistance);
    brush.set("contact_facing", uiPrefs_.contactFacing);
    brush.set("visible_surface_only", uiPrefs_.visibleOnly);
    if (uiPrefs_.blendParts) brush.set("blend_parts", true); // (off is the default: projects stay as they were)
    brush.set("facing_angle", double(uiPrefs_.facingAngle));
    brush.set("pressure_strength", pressureStrength_);
    brush.set("pressure_size", pressureSize_);
    brush.set("paint_color", vec3Json(doc_.paintColor));
    brush.set("dynamic", doc_.sculptor.dyntopo.enabled); // dynamic topology (core/Dyntopo.h)
    brush.set("dynamic_detail", double(doc_.sculptor.dyntopo.detail));
    brush.set("dynamic_smooth_remesh", double(doc_.sculptor.dyntopo.smoothRemesh));
    brush.set("vdm", doc_.brushVdm ? doc_.brushVdm->name : std::string()); // by name: the map stays in the library
    s.set("brush", std::move(brush));

    Json sym = Json::object();
    sym.set("x", symmetry_.x);
    sym.set("y", symmetry_.y);
    sym.set("z", symmetry_.z);
    sym.set("radial", symmetry_.radialEnabled); // radial symmetry (#63): on, its count and axis
    sym.set("radial_count", double(symmetry_.radial));
    sym.set("radial_axis", double(symmetry_.radialAxis));
    sym.set("local", symmetry_.local); // around the active Part's centre
    s.set("symmetry", std::move(sym));

    Json gizmo = Json::object(); // Transform gizmo (Gizmo.cpp): where the pivot is and the options
    gizmo.set("pivot", vec3Json(gizmo_.pivot));
    gizmo.set("pivot_placed", gizmo_.pivotPlaced);
    gizmo.set("orient_surface", gizmo_.orientSurface);
    gizmo.set("poly_local", gizmo_.polyLocal);
    gizmo.set("axis_x", vec3Json(gizmo_.frame[0]));
    gizmo.set("axis_y", vec3Json(gizmo_.frame[1]));
    gizmo.set("use_mask", gizmo_.useMask);
    gizmo.set("all_parts", gizmo_.all);
    gizmo.set("folder_parts", gizmo_.folder);
    gizmo.set("falloff", double(gizmo_.falloff));
    s.set("gizmo", std::move(gizmo));

    Json uv = Json::object(); // UV Editor > Pack: the UDIM grid (#135)
    uv.set("pack_columns", double(uvPackColumns_));
    uv.set("pack_rows", double(uvPackRows_));
    s.set("uv_editor", std::move(uv));
}

// Lenient: anything missing keeps its current value.
void App::applyProjectSettings() {
    const Json& s = doc_.projectSettings;
    if (const Json& cam = s["camera"]; cam.isObject()) {
        readVec3(cam["target"], camera_.target);
        readFloat(cam, "distance", camera_.distance);
        readFloat(cam, "yaw", camera_.yaw);
        readFloat(cam, "pitch", camera_.pitch);
        camera_.roll = 0.0f; // projects from before free rotation have none
        readFloat(cam, "roll", camera_.roll);
        readFloat(cam, "fov_y", camera_.fovY);
        camera_.shift = glm::vec2(0.0f); // projects from before the lens shift have none
        readFloat(cam, "shift_x", camera_.shift.x);
        readFloat(cam, "shift_y", camera_.shift.y);
        camera_.shift = glm::clamp(camera_.shift, glm::vec2(-1.0f), glm::vec2(1.0f));
        camera_.distance = std::max(camera_.distance, 1e-4f);
        camera_.fovY = std::clamp(camera_.fovY, 0.05f, 3.0f);
    }
    savedViews_.clear();
    lastSavedView_ = silhouetteSource_ = -1;
    for (NamedCamera& v : savedViewsFromJson(s["views"], camera_)) savedViews_.push_back({std::move(v.name), v.camera});
    if (const Json& r = s["render"]; r.isObject()) {
        readBool(r, "wireframe", renderSettings_.wireframe);
        renderSettings_.xray = r["xray"].asBool(false); // (per scene: projects from before it open solid, at the default strength)
        renderSettings_.xrayOpacity = float(r["xray_opacity"].asNumber(RenderSettings().xrayOpacity));
        renderSettings_.xrayOpacity = std::clamp(renderSettings_.xrayOpacity, kXrayMinOpacity, 1.0f);
        readVec3(r["base_color"], renderSettings_.baseColor);
        readBool(r, "show_vertexpaint", renderSettings_.showVertexPaint);
        readBool(r, "color_tints_material", renderSettings_.colorTintsMaterial);
        readBool(r, "show_mask", renderSettings_.showMask);
        readBool(r, "show_facegroups", renderSettings_.showFaceGroups);
        readBool(r, "show_mesh", renderSettings_.showMesh);
        readBool(r, "show_splats", renderSettings_.showSplats);
        readFloat(r, "splat_opacity", renderSettings_.splatOpacity);
        // Projects from before the setting: the preferred shading.
        renderSettings_.flatShading = r["flat_shading"].asBool(uiPrefs_.flatShading);
        renderSettings_.unlit = r["unlit"].asBool(false); // (projects from before it: shaded)
        renderSettings_.backfaceCulling = r["backface_culling"].asBool(uiPrefs_.backfaceCulling);
        // Viewport shading; projects from before it: Lit Sphere.
        {
            RenderSettings& v = renderSettings_;
            const RenderSettings defaults;
            const Json& pbr = r["viewport"];
            auto num = [&](const char* key, float def, float lo, float hi) {
                return pbr.isObject() && pbr[key].isNumber() ? std::clamp(float(pbr[key].asNumber()), lo, hi) : def;
            };
            v.shading = pbr.isObject() && pbr["shading"].isString() && pbr["shading"].asString() == "pbr"
                            ? RenderSettings::Shading::Pbr
                            : RenderSettings::Shading::LitSphere;
            const int env = pbr.isObject() && pbr["environment"].isString() ? findEnvironment(pbr["environment"].asString()) : -1;
            v.environment = env >= 0 ? env : 0;
            v.environmentRotation = num("rotation", defaults.environmentRotation, -360.0f, 360.0f);
            v.environmentFixedToView = pbr.isObject() && pbr["environment_fixed"].isString()
                                           ? pbr["environment_fixed"].asString() == "view"
                                           : defaults.environmentFixedToView;
            v.exposure = num("exposure", defaults.exposure, -10.0f, 10.0f);
            v.toneMap = defaults.toneMap;
            if (pbr.isObject() && pbr["tone_map"].isString()) parseToneMap(pbr["tone_map"].asString(), v.toneMap);
            v.environmentBackground = pbr.isObject() && pbr["background"].isBool() ? pbr["background"].asBool() : defaults.environmentBackground;
            v.backgroundBlur = num("background_blur", defaults.backgroundBlur, 0.0f, 1.0f);
            v.pbrRoughness = num("roughness", defaults.pbrRoughness, 0.0f, 1.0f);
            v.pbrMetallic = num("metallic", defaults.pbrMetallic, 0.0f, 1.0f);
            v.pbrCavity = num("cavity", defaults.pbrCavity, 0.0f, 1.0f);
        }
        // The light (#80); projects from before it: the material's own.
        {
            RenderSettings& v = renderSettings_;
            const RenderSettings defaults;
            const Json& light = r["light"];
            auto num = [&](const char* key, float def, float lo, float hi) {
                return light.isObject() && light[key].isNumber() ? std::clamp(float(light[key].asNumber()), lo, hi) : def;
            };
            v.lightYaw = num("yaw", defaults.lightYaw, -180.0f, 180.0f);
            v.lightPitch = num("pitch", defaults.lightPitch, -90.0f, 90.0f);
            v.lightIntensity = num("intensity", defaults.lightIntensity, 0.0f, 3.0f);
            v.lightAmbient = num("ambient", defaults.lightAmbient, 0.0f, 1.0f);
        }
        // The added lights; projects from before them (or without any): none.
        {
            std::vector<ViewLight>& lights = renderSettings_.lights;
            lights.clear();
            const Json& list = r["lights"];
            for (size_t i = 0; list.isArray() && i < list.size() && int(lights.size()) < kMaxViewLights; ++i) {
                const Json& o = list[i];
                if (!o.isObject()) continue;
                ViewLight::Role role = ViewLight::Role::Key;
                if (o["role"].isString()) parseViewLightRole(o["role"].asString(), role);
                ViewLight l = viewLightPreset(role);
                l.yaw = std::clamp(float(o["yaw"].asNumber(l.yaw)), -180.0f, 180.0f);
                l.pitch = std::clamp(float(o["pitch"].asNumber(l.pitch)), -90.0f, 90.0f);
                readVec3(o["color"], l.color);
                l.color = glm::clamp(l.color, 0.0f, 1.0f);
                l.intensity = std::clamp(float(o["intensity"].asNumber(l.intensity)), 0.0f, 3.0f);
                l.shadows = o["shadows"].asBool(l.shadows);
                for (const ViewLight& other : lights)
                    if (other.shadows) l.shadows = false; // (one light casts the shadows)
                lights.push_back(l);
            }
        }
        // The background (#21); projects from before it: the preferred one.
        renderSettings_.gradientBackground =
            r["background"].isString() ? r["background"].asString() != "flat" : uiPrefs_.gradientBackground;
        renderSettings_.backgroundColor = uiPrefs_.backgroundColor;
        readVec3(r["background_color"], renderSettings_.backgroundColor);
        renderSettings_.backgroundColor = glm::clamp(renderSettings_.backgroundColor, 0.0f, 1.0f);
        // Unknown, empty or missing (projects from before Lit Spheres): studio lighting, as they were saved.
        renderSettings_.litsphere = -1;
        const std::string name = r["litsphere"].isString() ? r["litsphere"].asString() : std::string();
        for (int i = 0; i < litsphereCount(); ++i)
            if (!name.empty() && name == litsphereName(i)) renderSettings_.litsphere = i;
        // A custom Lit Sphere the project carries: the one with the same pixels if this machine has it, else added for
        // the session (renamed when a different Lit Sphere here already has its name).
        const auto file = r["litsphere_file"].isString() ? doc_.projectFiles.find(legacy::modernize(r["litsphere_file"].asString()))
                                                      : doc_.projectFiles.end();
        CustomLitSphere m;
        std::string err;
        if (file != doc_.projectFiles.end() && decodeLitSpherePng(file->second, m, err)) {
            int index = findLitSphereByHash(m.hash);
            if (index < 0) {
                m.name = name.empty() ? std::string("Lit Sphere") : name;
                for (int n = 2; findLitSphere(m.name) >= 0; ++n) m.name = name + " " + std::to_string(n);
                index = addCustomLitSphere(std::move(m));
            }
            renderSettings_.litsphere = index;
        }
    }
    if (const Json& b = s["brush"]; b.isObject()) {
        for (int i = 0; i < int(BrushType::Count); ++i)
            if (b["type"].asString() == brushName(BrushType(i))) brush_ = BrushType(i);
        readFloat(b, "radius_px", radiusPx_);
        readFloat(b, "strength", strength_);
        readFloat(b, "smooth_strength", smoothStrength_);
        readFloat(b, "rgb_intensity", rgbIntensity_);
        if (!parseBrushBlend(b["paint_blend"].asString(), paintBlend_)) paintBlend_ = 0;
        readFloat(b, "focal_shift", focalShift_);
        radiusPx_ = clampDrawSize(radiusPx_);
        strength_ = std::clamp(strength_, 0.0f, 1.0f);
        smoothStrength_ = std::clamp(smoothStrength_, 0.0f, 1.0f);
        rgbIntensity_ = std::clamp(rgbIntensity_, 0.0f, 1.0f);
        focalShift_ = std::clamp(focalShift_, -1.0f, 1.0f);
        readBool(b, "invert", invertToggle_);
        readBool(b, "smooth_keep_volume", smoothKeepVolume_);
        readBool(b, "smooth_group_borders", smoothGroupBorders_);
        accumulate_ = true;
        readBool(b, "accumulate", accumulate_);
        readBool(b, "front_faces_only", frontFacesOnly_);
        readBool(b, "connected_only", uiPrefs_.connectedOnly);
        readBool(b, "view_falloff", uiPrefs_.viewFalloff);
        readBool(b, "surface_distance", uiPrefs_.surfaceDistance);
        readBool(b, "contact_facing", uiPrefs_.contactFacing);
        readBool(b, "visible_surface_only", uiPrefs_.visibleOnly);
        uiPrefs_.blendParts = false;
        readBool(b, "blend_parts", uiPrefs_.blendParts);
        readFloat(b, "facing_angle", uiPrefs_.facingAngle);
        uiPrefs_.facingAngle = std::clamp(uiPrefs_.facingAngle, 30.0f, 180.0f);
        readBool(b, "pressure_strength", pressureStrength_);
        readVec3(b["paint_color"], doc_.paintColor);
        readBool(b, "pressure_size", pressureSize_);
        readBool(b, "dynamic", doc_.sculptor.dyntopo.enabled);
        readFloat(b, "dynamic_detail", doc_.sculptor.dyntopo.detail);
        doc_.sculptor.dyntopo.detail = std::clamp(doc_.sculptor.dyntopo.detail, 0.0f, 1.0f);
        readFloat(b, "dynamic_smooth_remesh", doc_.sculptor.dyntopo.smoothRemesh);
        doc_.sculptor.dyntopo.smoothRemesh = std::clamp(doc_.sculptor.dyntopo.smoothRemesh, 0.0f, 1.0f);
        if (const int vdm = b["vdm"].isString() ? findVdm(doc_, b["vdm"].asString()) : -1; vdm >= 0)
            doc_.brushVdm = doc_.vdms[size_t(vdm)];
        brushSettingsKey_ = currentBrushKey(); // the project's values belong to its brush (#78), nothing to swap
    }
    if (const Json& sym = s["symmetry"]; sym.isObject()) {
        readBool(sym, "x", symmetry_.x);
        readBool(sym, "y", symmetry_.y);
        readBool(sym, "z", symmetry_.z);
        symmetry_.radialEnabled = false; // (older projects have none)
        symmetry_.local = false;
        readBool(sym, "radial", symmetry_.radialEnabled);
        readBool(sym, "local", symmetry_.local);
        float count = float(symmetry_.radial), axis = float(symmetry_.radialAxis);
        readFloat(sym, "radial_count", count);
        readFloat(sym, "radial_axis", axis);
        symmetry_.radial = std::clamp(int(std::lround(count)), 2, Symmetry::kMaxRadial);
        symmetry_.radialAxis = std::clamp(int(std::lround(axis)), 0, 2);
        symmetryPivotKey_ = ~uint64_t(0);
    }
    if (const Json& g = s["gizmo"]; g.isObject()) {
        gizmo_.centreKey = ~uint64_t(0);
        updateGizmoPivot(); // the opened scene's centre, then the saved pivot over it
        glm::vec3 x = gizmo_.frame[0], y = gizmo_.frame[1];
        readVec3(g["pivot"], gizmo_.pivot);
        readBool(g, "pivot_placed", gizmo_.pivotPlaced);
        readBool(g, "orient_surface", gizmo_.orientSurface);
        readBool(g, "poly_local", gizmo_.polyLocal);
        readVec3(g["axis_x"], x);
        readVec3(g["axis_y"], y);
        if (glm::length(glm::cross(x, y)) > 1e-3f) { // orthonormal again, whatever the file holds
            x = glm::normalize(x);
            const glm::vec3 z = glm::normalize(glm::cross(x, y));
            gizmo_.frame = glm::mat3(x, glm::cross(z, x), z);
        }
        readBool(g, "use_mask", gizmo_.useMask);
        readBool(g, "all_parts", gizmo_.all);
        readBool(g, "folder_parts", gizmo_.folder);
        readFloat(g, "falloff", gizmo_.falloff);
        gizmo_.falloff = std::clamp(gizmo_.falloff, 0.0f, 1.0f);
        if (!gizmo_.pivotPlaced) updateGizmoPivot();
        gizmo_.undoSteps.clear();
        gizmo_.redoSteps.clear();
    }
    // Projects from before the grid: the preference.
    const Json& uv = s["uv_editor"];
    uvPackColumns_ = std::clamp(int(uv["pack_columns"].asNumber(uiPrefs_.uvPackColumns)), 1, 10);
    uvPackRows_ = std::clamp(int(uv["pack_rows"].asNumber(uiPrefs_.uvPackRows)), 1, 10);
}

void App::afterCommand(const std::string& name, const Args& args, const CommandResult& r) {
    if (!r.ok) return;
    if (name == "undo" || name == "redo") gizmoAfterUndo(name == "redo");
    // Where the Gizmo's pivot lands after a placed piece (pivot= base, click or centre); the surface choices turn its
    // axes to the surface and the drag too.
    if (r.placedCentre && args.contains("pivot")) {
        const std::string at = argString(args, "pivot");
        const glm::vec3 before = gizmo_.pivot;
        const glm::mat3 frameBefore = gizmo_.frame;
        const bool surfaceBefore = gizmo_.orientSurface, placedBefore = gizmo_.pivotPlaced;
        const glm::mat4& place = doc_.activePartInfo().transform;
        const glm::vec3 local = at == "base" ? r.placedBase : at == "click" ? r.placedPoint : *r.placedCentre;
        placeGizmoPivot(glm::vec3(place * glm::vec4(local, 1.0f)));
        if (at != "centre") {
            glm::mat3 frame = glm::mat3(place) * r.placedFrame;
            for (int i = 0; i < 3; ++i) frame[i] = glm::normalize(frame[i]);
            gizmo_.frame = frame;
            gizmo_.surfaceNormal = frame[1];
            gizmo_.orientSurface = true;
        }
        rememberGizmoStep(before, frameBefore, surfaceBefore, placedBefore);
    }
    if (name == "uv_pack" || name == "uv_unwrap") uvPackGridUsed(args);
    const std::string path = argString(args, "path", doc_.path);
    const bool project = name == "open_project" || (name == "open" && isProjectPath(path));
    if (name == "save_project") recoveryName_.clear(); // (saved: it has a file name of its own now)
    if (project) {
        recoveryName_.clear(); // a recovery copy opens untitled: Save suggests the name it was autosaved with
        if (isRecoveryCopy(path)) {
            std::ifstream in(fsPath(recovery::infoPath(path)), std::ios::binary);
            recoveryName_ = recovery::infoName(std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()));
        }
        if (!doc_.projectSettings["camera"].isObject()) frameView(sceneBounds()); // e.g. saved by the CLI
        applyProjectSettings(); // after runCommand framed the camera, so the saved view wins
    }
    if (project || name == "open" || name == "open_obj" || name == "save_project" || name == "save_obj")
        rememberRecent(path);
}

void App::confirmDiscard(std::function<void()> action) {
    if (interactive()) askUnsaved(std::move(action));
    else action();
}

void App::askUnsaved(std::function<void()> action) {
    settleStrokes(); // (a stroke still being placed is unsaved work too; stuck: the question comes all the same)
    if (!unsaved()) {
        action();
        return;
    }
    discardAction_ = std::move(action);
    continueAfterSave_ = false;
    openUnsavedPopup_ = true;
}

void App::requestQuit() {
    confirmDiscard([this] { running_ = false; });
}

void App::openPathConfirmed(const std::string& path) {
    // Images go to the Image to 3D panel and brushes into the library: no scene change.
    std::string ext = utf8(fsPath(path).extension());
    for (auto& c : ext) c = char(std::tolower(static_cast<unsigned char>(c)));
    if (capture::isVideoFile(path)) { // a phone video of an object: train a splat from it (PanelSplatTrain.cpp)
        runCommand("splat_train", {{"source", path}});
        return;
    }
    if (Image::isImagePath(path) || ext == ".sfbrush" || ext == ".exr" || ext == ".sfvdm" || ext == kPackExtension)
        openPath(path); // (a pack opens its review screen: the scene stays)
    else confirmDiscard([this, path] { openPathShown(path); });
}

void App::drawFileMenuProjectItems() {
    std::optional<ui::TouchRows> rows(std::in_place, ui::kTouchRowPitch * uiScale_); // (fingers: 48 dp rows, up to the slider)
    if (ImGui::BeginMenu(tr("Open Recent"), !recentFiles_.empty())) {
        const size_t before = recentFiles_.size();
        recentFiles_ = pruneRecentFiles(std::move(recentFiles_), fileExists);
        if (recentFiles_.size() != before) saveProjectPrefs();
        std::string chosen;
        for (size_t i = 0; i < recentFiles_.size(); ++i) {
            const std::string label = utf8(fsPath(recentFiles_[i]).filename()) + "##recent" + std::to_string(i);
            if (ImGui::MenuItem(label.c_str())) chosen = recentFiles_[i];
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", recentFiles_[i].c_str());
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Clear Recent"))) {
            recentFiles_.clear();
            saveProjectPrefs();
        }
        ImGui::EndMenu();
        if (!chosen.empty()) openPathConfirmed(chosen);
    }
    const bool keys = !ui::TouchShortcutsHidden(uiScale_);
    if (ImGui::MenuItem(tr("Save"), keys ? "Ctrl+S" : nullptr)) saveProjectAs(false);
    if (ImGui::MenuItem(tr("Save As..."), keys ? "Ctrl+Shift+S" : nullptr)) saveProjectAs(true);
    if (ImGui::MenuItem(tr("Save Version Up"), keys ? "Ctrl+Alt+Shift+S" : nullptr)) saveVersionUp();
    if (ImGui::MenuItem(tr("Save Visible Parts As..."))) saveVisiblePartsAs();
    rows.reset();
    ImGui::SetNextItemWidth(120.0f * uiScale_);
    ImGui::SliderInt(tr("Autosave (min)"), &autosaveMinutes_, 0, 60, tr(autosaveMinutes_ ? "%d" : "off"));
    ui::PinControl("Autosave (min)");
    if (ImGui::IsItemDeactivatedAfterEdit()) saveProjectPrefs();
}

void App::drawProjectPopups() {
    const ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    // The card of a very large model about to load (openPathShown). A plain window, not a pop-up: opening one would close
    // whichever pop-up is up (the Welcome back card after a crash, which takes that for an answer).
    if (!heavyOpen_.empty()) {
        ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        if (ImGui::Begin("##project.heavy_open", nullptr,
                         ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoInputs)) {
            ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow()); // (over a pop-up's dimmed screen too)
            ImGui::Text(tr("Opening %s"), heavyOpenName_.c_str());
            ImGui::TextDisabled("%s", tr("This can take a minute. If your system says the app is not responding, choose Wait."));
            const char* once = std::getenv("SF_HEAVY_OPEN_ONCE"); // (tests: counted once, then as if it were no longer drawn)
            const bool gone = once && *once == '1' && heavyOpenFrames_ >= 1;
            if (!ImGui::IsWindowAppearing() && !gone) heavyOpenDrawn_ = true; // (its first frame is not shown: an auto-sized window)
        }
        ImGui::End();
    }
    const std::string notSaved = std::string(tr("Not Saved")) + "###project.not_saved";
    if (!notSavedOver_.empty() && !ImGui::IsPopupOpen(notSaved.c_str())) ImGui::OpenPopup(notSaved.c_str());
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal(notSaved.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ui::RoleStrip(theme::Role::Danger);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 460.0f * uiScale_);
        ImGui::TextWrapped(tr("%s was not replaced: another program has it open, or it is read-only. It is as it was."), notSavedOver_.c_str());
        if (!notSavedKept_.empty()) ImGui::TextWrapped(tr("Your work is saved beside it: %s"), notSavedKept_.c_str());
        ImGui::PopTextWrapPos();
        ImGui::Spacing();
        if (ImGui::Button((std::string(tr("OK")) + "##notsaved").c_str(), ImVec2(110.0f * uiScale_, 0)) || ImGui::IsKeyPressed(ImGuiKey_Enter) ||
            ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            notSavedOver_.clear();
            notSavedKept_.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    if (openUnsavedPopup_) {
        ImGui::OpenPopup(kUnsavedPopup);
        openUnsavedPopup_ = false;
    }
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ui::PushRole(theme::Role::Danger);
    const bool unsavedOpen = ImGui::BeginPopupModal(kUnsavedPopup, nullptr, ImGuiWindowFlags_AlwaysAutoResize);
    ui::PopRole();
    if (unsavedOpen) {
        ui::RoleStrip(theme::Role::Danger);
        const std::string name = doc_.path.empty() ? std::string("Untitled") : utf8(fsPath(doc_.path).filename());
        ImGui::Text(tr("Save changes to %s before continuing?"), name.c_str());
        ImGui::TextDisabled("%s", tr("Your changes will be lost if you don't save them."));
        ImGui::Spacing();
        const float w = 110.0f * uiScale_;
        if (ImGui::Button((std::string(tr("Save")) + "##unsaved").c_str(), ImVec2(w, 0)) || ImGui::IsKeyPressed(ImGuiKey_Enter)) {
            ImGui::CloseCurrentPopup();
            if (isProjectPath(doc_.path)) {
                continueAfterSave_ = true; // (saveProjectTo goes on once the file is written)
                saveProjectTo(doc_.path);
            } else {
                continueAfterSave_ = true;
                saveProjectAs(true);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Don't Save"), ImVec2(w, 0))) {
            ImGui::CloseCurrentPopup();
            auto action = std::move(discardAction_);
            discardAction_ = nullptr;
            if (action) action();
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Cancel"), ImVec2(w, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            ImGui::CloseCurrentPopup();
            discardAction_ = nullptr;
        }
        ImGui::EndPopup();
    }

    if (restoreQuietly_) { // (the iPad, Android: saved on the way to the background, BackgroundRestore.h)
        restoreQuietly_ = false;
        restoreAutosave();
    }
    if (recoveryLater_ && !storeGateBlocking()) recoveryLater_ = false, offerRestore_ = true; // (the gate opened)
    // (while the store's first answer is awaited the card waits: its buttons depend on it)
    if (offerRestore_ && !(storeGateBlocking() && !storeGateLocked_)) { // the "Welcome back" card (PanelRecovery.cpp)
        openRecoveryCard(recoveryPath());
        offerRestore_ = false;
    }
    if (showWhatsNew_ && !supportCard_ && !showWelcome_ && !switch2027Pending_ && !quietStart()) { // after the membership card, if it showed
        showWhatsNew(whatsNewSince_);
        showWhatsNew_ = false;
    }
    if (startupMarkerFrames_ > 0 && --startupMarkerFrames_ == 0) clearStartupMarker(); // (frames drawn: it opened)
    drawUpdateBanner();
    drawRecoveryCard(center);
    drawSaveNameSheet();
    // The offer is settled (restored, or Start fresh) and the gate is open: the hold ends. From here the autosave is this
    // session's own, also if the gate closes later, so a membership that lapses mid-session still saves the newest edits.
    if (recoveryHeld_ && !storeGateBlocking() && !offerRestore_ && !restoreQuietly_ && !recoveryLater_ && !recoveryCardUp_)
        recoveryHeld_ = false;
}

// --- Save name sheet (a phone, an iPad) ---

void App::askSaveName(void* app, const dialogs::SaveNameRequest& request) {
    App* self = static_cast<App*>(app);
    // No way past the gate screen: while it is closed, a save asked by anything but its own buttons is cancelled at once.
    if (self->storeGateBlocking() && !self->gateAsking_) return dialogs::answerSaveName(request, "");
    if (self->saveName_) self->answerSaveNameSheet(false); // (one at a time: the older one is cancelled)
    self->saveName_ = request;
    std::string stem = request.name; // the name without the format's extension ("v1.2" stays "v1.2")
    const std::string dotted = "." + request.extension;
    if (!request.extension.empty() && stem.size() > dotted.size() && stem.compare(stem.size() - dotted.size(), dotted.size(), dotted) == 0)
        stem.resize(stem.size() - dotted.size());
    if (stem.empty()) stem = "Untitled";
    self->saveNameChecked_.clear();
    std::snprintf(self->saveNameBuf_, sizeof self->saveNameBuf_, "%s", stem.c_str());
    self->saveNameOpen_ = true;
    self->redrawIn(0.0);
}

void App::answerSaveNameSheet(bool save) {
    if (!saveName_) return;
    const dialogs::SaveNameRequest request = std::move(*saveName_);
    saveName_.reset();
    const std::string file = save ? saveNameFile(saveNameBuf_, request.extension) : std::string();
    const std::string path = file.empty() ? std::string() : utf8(fsPath(request.folder) / fsPath(file));
    dialogs::answerSaveName(request, path);
    redrawIn(0.0);
}

bool App::saveSheetShowing() const {
    return saveName_ && (saveNameOpen_ || ImGui::IsPopupOpen(ImGuiID(saveNamePopupId_), 0));
}

// Save As on a phone (owner 12-13: "make them better, more intuitive"): the name, where it goes, Replace when that name is
// taken, Cancel and Save at finger size. Near the top, so the on-screen keyboard never covers the field or the buttons.
void App::drawSaveNameSheet() {
    const std::string title = std::string(tr("Save As...")) + "###savename"; // (### : the same popup in every language)
    const char* kId = title.c_str();
    if (!saveName_) { // answered from outside (Back): only the sheet closes
        const ImGuiID id = ImGui::GetID(kId);
        const ImGuiContext* g = ImGui::GetCurrentContext();
        for (int i = 0; g && i < g->OpenPopupStack.Size; ++i)
            if (g->OpenPopupStack[i].PopupId == id) {
                ImGui::ClosePopupToLevel(i, false);
                break;
            }
        return;
    }
    if (saveNameOpen_) {
        ImGui::OpenPopup(kId);
        saveNamePopupId_ = ImGui::GetID(kId); // (the gate asks from another place in the frame)
        saveNameOpen_ = false;
    }
    const float s = uiScale_;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const CanvasRect safe = safeRect();
    const float w = std::min(safe.w - 32.0f * s, 440.0f * s);
    ImGui::SetNextWindowPos(ImVec2(safe.x + (safe.w - w) * 0.5f, std::max(safe.y, shell_.title.y + shell_.title.h) + 12.0f * s));
    ImGui::SetNextWindowSize(ImVec2(w, 0.0f));
    (void)vp;
    if (!ImGui::BeginPopupModal(kId, nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_AlwaysAutoResize)) {
        if (!ImGui::IsPopupOpen(kId)) answerSaveNameSheet(false); // (closed some other way: as Cancel)
        return;
    }
    struct SheetScope { // (what the sheet draws, for UI tests: clipped_labels@SaveSheet)
        SheetScope() { Demo::pushScope("SaveSheet"); }
        ~SheetScope() { Demo::popScope(); }
    } const scope;
    const float rowH = std::max(ImGui::GetFrameHeight(), ui::kTouchRowPitch * s * (ui::TouchLayout() ? 1.0f : 0.6f));
    ImGui::TextUnformatted(tr("Name"));
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    const float paste = ui::PasteButtonWidth("Paste##savename.paste");
    ImGui::SetNextItemWidth(-(paste > 0.0f ? paste + ImGui::GetStyle().ItemSpacing.x : 0.0f));
    const bool enter = ImGui::InputText("##savename.name", saveNameBuf_, sizeof saveNameBuf_, ImGuiInputTextFlags_EnterReturnsTrue);
    if (paste > 0.0f) {
        ImGui::SameLine();
        ui::PasteButton("Paste##savename.paste", saveNameBuf_, sizeof saveNameBuf_);
    }
    const std::string file = saveNameFile(saveNameBuf_, saveName_->extension);
    if (file != saveNameChecked_) { // (the folder is looked at once per name typed, not every frame)
        saveNameChecked_ = file;
        std::error_code ec;
        saveNameTaken_ = !file.empty() && std::filesystem::exists(fsPath(saveName_->folder) / fsPath(file), ec);
    }
    const bool taken = saveNameTaken_;
    ImGui::PushTextWrapPos(0.0f);
    char where[512];
    std::snprintf(where, sizeof where, tr("Folder: %s"), (saveName_->where + (file.empty() ? "" : " / " + file)).c_str());
    ImGui::TextDisabled("%s", where);
    if (taken) {
        ImGui::TextColored(theme::danger, "%s", tr("A file with this name is already there: Replace writes over it."));
    }
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
    const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    bool cancel = ImGui::Button(tr("Cancel##savename.cancel"), ImVec2(half, rowH)) || ImGui::IsKeyPressed(ImGuiKey_Escape);
    ImGui::SameLine();
    ImGui::BeginDisabled(file.empty());
    if (taken) ui::PushRole(theme::Role::Danger);
    const bool save = ImGui::Button(taken ? tr("Replace##savename.save") : tr("Save##savename.save"), ImVec2(half, rowH)) ||
                      (enter && !file.empty() && !taken); // (Enter never writes over a file: Replace is a tap)
    if (taken) ui::PopRole();
    ImGui::EndDisabled();
    if (save || cancel) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        answerSaveNameSheet(save);
        return;
    }
    ImGui::EndPopup();
}

// --- Update check ---

#ifndef SCULPTFORGE_PRERELEASE
#define SCULPTFORGE_PRERELEASE ""
#endif

const char* App::appPrerelease() { return SCULPTFORGE_PRERELEASE; }
std::string App::appFullVersion() {
    return std::string(SCULPTFORGE_VERSION) + (*SCULPTFORGE_PRERELEASE ? std::string("-") + SCULPTFORGE_PRERELEASE : "");
}
std::string App::appVersionLabel() { return versionLabel(SCULPTFORGE_VERSION, SCULPTFORGE_PRERELEASE); }
// (a developer's build adds the commit it was built at, core/BuildStamp.h)
ShownVersion App::appShownVersion() { return shownVersion(SCULPTFORGE_VERSION, SCULPTFORGE_PRERELEASE, devCommit()); }

void App::startUpdateCheck(bool manual) {
    if (updateJob_) return; // one at a time
    auto job = std::make_shared<UpdateJob>();
    job->manual = manual;
    updateJob_ = job;
    if (!manual) {
        updateCheckedAt_ = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
        saveProjectPrefs();
    }
    // Studio mode: only the studio's own channel, then its mirror (core/StudioProfile.h); else the public feed.
    std::string fallback;
    const std::string source = updateFeedSource(studioMode(), std::getenv("SF_UPDATE_FEED"), fallback);
    if (source.empty()) { // a studio without a channel: nothing to ask
        job->error = "this studio build has no update channel";
        job->done = true;
        return;
    }
    // On a network worker: quitting cancels it and waits for it (2 s at most, ai/HttpWorkers.h).
    const UpdateChannel channel = updateChannel_;
    // Member builds only when signed in, never in UI tests (the network) and never in studio mode (its own channel).
    const std::shared_ptr<MemberAuth> member =
        memberBuilds_ && options_.uiTest.empty() && !studioMode().active ? memberAuth_ : nullptr;
    // The featured creator card's feed rides along on the public feed only (never a studio's own channel).
#ifdef __ANDROID__
    const bool featuredToo = false; // Android fetches latest.json only (app/AndroidHttp.h)
#else
    const bool featuredToo = !studioMode().active && policy::current().updateFeed.empty() && policy::current().updateMirror.empty();
#endif
    const std::string featuredDir = prefDir_;
    const bool started = httpWorkers_.start([job, source, fallback, channel, member, featuredToo, featuredDir] {
        std::string body;
        // A URL or a local file (a studio's mirror on a share; UI tests).
        auto fetch = [&](const std::string& from) { return readFeedText(from, body, job->error); };
        if (!fetch(source) && !fallback.empty()) fetch(fallback);
        if (job->error.empty()) job->ok = parseUpdateFeed(body, job->info, job->error, channel);
        if (featuredToo && !featuredDir.empty()) fetchFeatured(*job, source, fallback, featuredDir);
        if (member && !ai::httpAborted()) checkMemberBuilds(*member, *job); // (PanelUpdate.cpp)
        job->done = true;
    });
    if (!started) job->error = "quitting", job->done = true;
}

void App::pollUpdateCheck() {
    if (!updateJob_ || !updateJob_->done) return;
    const std::shared_ptr<UpdateJob> job = std::move(updateJob_);
    updateJob_.reset();
    if (job->memberSignedOut) { // (the token is already gone from the keychain)
        memberBuilds_ = false;
        memberStatus_ = "Your member sign-in has run out: sign in again for member builds.";
        saveProjectPrefs();
    } else if (!job->memberError.empty()) {
        memberStatus_ = "Couldn't check member builds: " + job->memberError;
    }
    applyFeaturedJob(*job); // (the featured creator card: kept, or gone when the site can't be reached)
    if (!job->ok) {
        updateStatus_ = "Couldn't check for updates: " + job->error;
        if (job->manual) status_ = updateStatus_;
        return;
    }
    const UpdateInfo& u = job->info;
    ai::health::set(u.spaceHealth); // the free Spaces' health (ai/SpaceHealth.h): from the feed already fetched, no new request
    // The feed's "support" block (the card's honest line): kept until the next check, gone when the feed drops it.
    if (u.support.present || supportCardPrefs_.feed.present) {
        supportCardPrefs_.feed = u.support;
        saveProjectPrefs();
    }
    // The monthly challenge's results (latest.json's `challenge`): once per challenge, the membership card's moment.
    if (!u.challengeId.empty() && u.challengeId != supportCardPrefs_.challengeSeen) {
        supportCardPrefs_.challengeSeen = u.challengeId;
        challengeTitle_ = u.challengeTitle;
        saveProjectPrefs();
        memberMoment(MemberMoment::Challenge);
    }
    if (compareVersions(u.version, appFullVersion()) <= 0) {
        updateStatus_ = "SculptForge " + appVersionLabel() + " is the newest version";
        if (job->manual) status_ = updateStatus_;
        return;
    }
    updateStatus_ = "SculptForge " + u.version + " is available";
    // An automatic check stays quiet about a version the user chose to skip; asking again shows it.
    if (job->manual || u.version != updateSkipped_) updateAvailable_ = u;
    if (job->manual) status_ = updateStatus_;
}

void App::drawUpdateBanner() {
    pollUpdateCheck(); // (here, not in tickProject: this runs every frame, UI tests included)
    tickSelfUpdate();  // (and in run() on the passes that draw nothing: asleep, hidden for a restart)
    if (!updateAvailable_) return;
    const UpdateInfo& u = *updateAvailable_;
    const CanvasRect c = wholeCanvasRect(); // top centre of the 3D view, clear of the shelves
    ImGui::SetNextWindowPos(ImVec2(c.x + c.w * 0.5f, c.y + timelineTopInset_ + 12.0f * uiScale_), ImGuiCond_Always,
                            ImVec2(0.5f, 0.0f)); // (below the timeline strip when it is at the top)
    ImGui::SetNextWindowBgAlpha(0.96f);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                                   ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove;
    ui::PushRole(theme::Role::New);
    const bool began = ImGui::Begin("##update_banner", nullptr, flags);
    ui::PopRole();
    if (began) {
        ui::RoleStrip(theme::Role::New);
        // Above the floating panels (a Preferences window open over the canvas's top would hide its buttons), but
        // never over a modal dialog.
        if (!ImGui::GetTopMostPopupModal()) ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
        // Reading size (the guide's 17 px fonts), so the highlights are easy to read over the canvas.
        if (ImFont* title = guide_.bodyBoldFont()) ImGui::PushFont(title);
        ImGui::Text(tr("SculptForge %s is available"), u.version.c_str());
        if (guide_.bodyBoldFont()) ImGui::PopFont();
        if (ImFont* body = guide_.bodyFont()) ImGui::PushFont(body);
        ImGui::SameLine();
        ImGui::TextDisabled(tr("(you have %s)"), appVersionLabel().c_str());
        for (const auto& h : u.highlights) ImGui::BulletText("%s", h.c_str());
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled)); // wrapped: the sentence is long
#ifdef __ANDROID__
        ImGui::TextWrapped("%s", kFreeReleaseNote); // (this is the Android app: no "like SculptForge for Android")
#else
        ImGui::TextWrapped("%s %s", kFreeReleaseNote,
                           kSiteMembershipShown ? tr("Insiders will get each release about two weeks early, starting with SculptForge 2027.") : ""); // (Support.h)
#endif
        ImGui::PopStyleColor();
        if (guide_.bodyFont()) ImGui::PopFont();
        ImGui::Spacing();
        bool close = false;
        if (!drawSelfUpdate(u, close)) { // (PanelUpdate.cpp: Update, or the package manager's command)
            if (ImGui::Button(tr("What's new"))) sf::dialogs::openUrl(u.notesUrl.c_str());
            ImGui::SameLine();
            if (ImGui::Button(tr("Download"))) {
                sf::dialogs::openUrl(u.downloadUrl.c_str());
                close = true;
            }
            ImGui::SameLine();
            if (kSiteMembershipShown) {
                if (ImGui::Button(tr("Become a member"))) openSupportPage("update-banner");
                ImGui::SameLine();
            }
            if (ui::DismissButton(tr("Later"))) close = true;
            ImGui::SameLine();
            if (ImGui::Button(tr("Skip this version"))) {
                updateSkipped_ = u.version;
                saveProjectPrefs();
                close = true;
            }
        }
        if (close) updateAvailable_.reset();
    }
    ImGui::End();
}

void App::applyUpdatePolicy() {
    // A studio's policy (core/ManagedPolicy.h "updates") locks these.
    const policy::Policy& p = policy::current();
    if (p.updateCheck != policy::Lock::Unset) checkUpdates_ = p.updateCheck == policy::Lock::On;
    if (!p.updateChannel.empty()) updateChannel_ = p.updateChannel == "preview" ? UpdateChannel::Preview : UpdateChannel::Stable;
}

void App::drawUpdatesSection() {
#if SF_UPDATE_CHECK
    const policy::Policy& managed = policy::current();
    const bool checkLocked = managed.updateCheck != policy::Lock::Unset, channelLocked = !managed.updateChannel.empty();
    ImGui::BeginDisabled(checkLocked);
    if (ImGui::Checkbox(tr("Check for updates"), &checkUpdates_)) saveProjectPrefs();
    ImGui::EndDisabled();
    if (checkLocked) ui::ManagedBadge();
    ui::HelpText("Check for updates", nullptr,
                 "Once a day at startup, download a small file from the SculptForge website that names the newest "
                 "version, and show a banner when there is a newer one. The welcome window's Featured creator card "
                 "comes with it (off with this switch). Nothing about you or your computer is sent.",
                 "Preferences > Updates");
    ImGui::TextUnformatted(tr("Update channel"));
    int channel = updateChannel_ == UpdateChannel::Preview ? 1 : 0;
    ImGui::BeginDisabled(channelLocked);
    ImGui::BeginGroup(); // (both buttons are the one control the help below names)
    bool changed = ImGui::RadioButton((std::string(tr("Stable")) + "##prefs.update_stable").c_str(), &channel, 0);
    ImGui::SameLine();
    changed |= ImGui::RadioButton((std::string(tr("Preview (early builds)")) + "##prefs.update_preview").c_str(), &channel, 1);
    ImGui::EndGroup();
    ImGui::EndDisabled();
    if (channelLocked) ui::ManagedBadge();
    ui::HelpText("Update channel", nullptr,
                 kSiteMembershipShown ? "Members get early builds here when there are any. Right now this channel gets the same releases as Stable."
                                      : "Early builds come here when there are any. Right now this channel gets the same releases as Stable.",
                 "Preferences > Updates");
    if (changed) {
        updateChannel_ = channel ? UpdateChannel::Preview : UpdateChannel::Stable;
        updateSkipped_.clear();
        saveProjectPrefs();
    }
#else
#ifdef __ANDROID__ // (no update check, no network: the store, or the page the member installed from, brings new versions)
    ImGui::TextWrapped("%s", tr("This app doesn't look for updates itself: new versions come from where you installed it."));
#else
    ImGui::TextWrapped("%s", tr("This build gets its updates from your package manager."));
#endif
#endif
#if SF_UPDATE_CHECK || !defined(__ANDROID__) // (Config.cpp: an Android store build has no such action)
    ui::ActionButton(*this, "help.check_updates", ImVec2(-1, 0));
#endif
    if (updateJob_) ImGui::TextDisabled("%s", tr("Checking..."));
    else if (!updateStatus_.empty()) ImGui::TextWrapped("%s", updateStatus_.c_str());
#if SF_UPDATE_CHECK && !defined(__ANDROID__) // (no GitHub sign-in on Android: its builds come from the download page)
    drawMemberBuildsSection(); // (PanelUpdate.cpp)
#endif
}

} // namespace sf
