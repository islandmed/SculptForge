// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One-click update (the update banner's Update button, app/PanelProject.cpp). What it trusts, in order:
//   1. Files come only from https://github.com/islandmed/SculptForge/releases/download/<tag>/<file>, and a redirect
//      only to GitHub's release asset hosts (ai::httpGetRestricted checks every hop; certificates are checked).
//   2. The release's SHA256SUMS.txt must carry a valid Ed25519 signature (SHA256SUMS.txt.sig, made by the release
//      workflow) under the public key compiled into the app (kUpdatePublicKeyHex below).
//   3. The package's SHA-256 must be the one SHA256SUMS.txt names; it is checked again right before installing.
// Until all three pass nothing is written in place and nothing downloaded runs. The package goes to a temporary
// file next to what it replaces (same folder, so the final rename is one atomic step); the old version is kept as
// "<name>.old" until the new one has started once, and put back when it doesn't start.
// Package-managed installs (Flatpak, pacman/AUR, .deb/.rpm, Homebrew) are never replaced: the banner names the
// command instead. Linux AppImage, Windows (installer and portable zip) and the macOS app bundle update themselves
// (see docs/design/one-click-update.md). macOS adds a fourth step before the swap: the bundle copied out of the
// verified disk image must pass codesign --verify --deep --strict, and its team identifier must be the running app's
// own (read at run time, never stored).
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace sf::update {

inline constexpr const char* kReleaseDownloadPrefix = "https://github.com/islandmed/SculptForge/releases/download/";
inline constexpr uint64_t kMaxPackageBytes = uint64_t(1) << 30; // 1 GiB (an AppImage is ~150 MB)
inline constexpr size_t kMaxSumsBytes = 256 * 1024;
inline constexpr int kMaxUnconfirmedStarts = 3; // a new version that never got going this often is rolled back
inline constexpr double kRestartWaitSeconds = 90.0; // how long the old version waits for the new one to say so

// The public half of the release signing key (Ed25519, 32 bytes as hex; created 11-05). Empty would mean no key: the
// Update button off (the banner's Download link still works). The private half is the repository secret UPDATE_SIGNING_KEY,
// used only by .github/workflows/release.yml.
inline constexpr const char* kUpdatePublicKeyHex = "f6f8f8e9e02123a759a974bffaa07db8ebaa0c70ba746a0a86c644eba6a68642";

// --- Where files may come from ---

// https://github.com/islandmed/SculptForge/releases/download/<tag>/<file>: nothing else (no port, user, query,
// "..", backslash or percent-escape).
bool isReleaseDownloadUrl(const std::string& url);
// GitHub's release asset hosts, where the URL above redirects (https only, exact host names).
bool isReleaseAssetHostUrl(const std::string& url);
// (Member builds add their API URLs: member::isMemberApiUrl.)
bool allowedUpdateUrl(const std::string& url);
// A release version safe to put in a URL ("0.12.0", "0.12.0-beta.1").
bool safeVersion(const std::string& version);
// The download URL of `file` in release v<version>; "" when the version or file name isn't safe.
std::string releaseFileUrl(const std::string& version, const std::string& file);

// --- What a release must prove ---

// The release file that is downloaded for `asset` (a version-less name such as SculptForge-linux-x86_64.AppImage):
// its versioned twin, SculptForge-0.12.0-x86_64.AppImage (macOS: SculptForge-0.12.0-darwin-universal.dmg). Its line in the signed SHA256SUMS.txt ties the package to
// that version, so an older release's signed files can't be passed off as a newer one's. "" for unknown assets.
std::string versionedAsset(const std::string& asset, const std::string& version);

bool parseHexKey(const std::string& hex, uint8_t key[32]);
// The signature (64 raw bytes) over SHA256SUMS.txt's exact bytes.
bool sumsSignatureValid(const std::string& sums, const std::string& signature, const uint8_t key[32]);
// The lowercase SHA-256 SHA256SUMS.txt lists for `file` ("" when it isn't listed exactly once).
std::string sumFor(const std::string& sums, const std::string& file);

// --- What kind of install this is ---

enum class InstallKind {
    None,             // built from source, or somewhere that can't be told apart: the Download link only
    AppImage,         // target: the .AppImage file
    WindowsInstaller, // target: the install folder (bin\sculptforge.exe, Uninstall.exe)
    WindowsPortable,  // target: the unzipped folder (bin\sculptforge.exe, no uninstaller)
    MacApp,           // target: the .app bundle (the versioned universal .dmg; staged in ~/Library/Caches/SculptForge/updates)
    PackageManager,   // Flatpak, pacman/AUR, .deb/.rpm, Homebrew: `command` says what to run
};

struct Install {
    InstallKind kind = InstallKind::None;
    std::string target;  // what gets replaced
    std::string stagingDir; // where the download goes when not next to the target (Windows installer: %LOCALAPPDATA%)
    std::string asset;   // the release file that replaces it (version-less; versionedAsset names the download)
    std::string command; // PackageManager: the update command, "" when there is none (e.g. a downloaded .deb)
    std::string manager; // PackageManager: "Flatpak", "pacman", ...
};

// What detectInstall looks at, so tests can describe any machine.
struct InstallProbe {
    std::string os;      // "linux", "windows", "macos"
    std::string arch;    // "x86_64", "arm64"
    std::string exePath; // this program, absolute
    std::string appImage;  // $APPIMAGE (set by the AppImage runtime)
    std::string flatpakId; // $FLATPAK_ID
    std::string localAppData; // %LOCALAPPDATA% (Windows)
    std::string home;         // $HOME (macOS: the download's cache folder)
    std::function<bool(const std::string&)> exists;
};
InstallProbe currentInstallProbe(); // this process
Install detectInstall(const InstallProbe& probe);
// The macOS leg can be built out (CMake SCULPTFORGE_MAC_SELF_UPDATE=OFF, SF_MAC_SELF_UPDATE=0): a Mac then gets the
// banner's Download link as before, and downloadUpdate refuses a MacApp install. Everything else is unchanged.
#if !defined(SF_MAC_SELF_UPDATE)
#define SF_MAC_SELF_UPDATE 1
#endif
inline constexpr bool kMacSelfUpdate = SF_MAC_SELF_UPDATE != 0;
inline bool selfUpdates(InstallKind k, bool macSelfUpdate = kMacSelfUpdate) {
    return k == InstallKind::AppImage || k == InstallKind::WindowsInstaller || k == InstallKind::WindowsPortable ||
           (k == InstallKind::MacApp && macSelfUpdate);
}
// What to start for an install's target: the AppImage file itself, a bundle's Contents/MacOS/sculptforge.
std::string appExecutable(const std::string& target);

// --- The download (a worker thread) ---

struct FetchResult {
    long status = 0;
    std::string error;
};
// GET `url` (the app: ai::httpGetRestricted with allowedUpdateUrl). onData false or onProgress false stop it.
using Fetch = std::function<FetchResult(const std::string& url, const std::function<bool(const char*, size_t)>& onData,
                                        const std::function<bool(uint64_t received, uint64_t total)>& onProgress)>;

struct Download {
    std::atomic<uint64_t> received{0}, total{0};
    std::atomic<bool> cancel{false};
    std::atomic<bool> done{false};
    bool ok = false;
    std::string error;
    std::string staged; // the verified package, next to the install's target
    std::string sha256; // what SHA256SUMS.txt says it is (checked again before installing)
};

// SHA256SUMS.txt, its signature, then the package into a temporary file in the target's folder, hashed as it
// arrives. Fails (removing the temporary file) on any doubt; on success `out.staged` is ready to install.
// `memberFiles` (a member build, core/MemberBuilds.h): the files by name as member API URLs; empty: the public release.
void downloadUpdate(const std::string& version, const Install& install, const uint8_t key[32], const Fetch& fetch,
                    Download& out, const std::map<std::string, std::string>& memberFiles = {});

// The temporary file a package is downloaded to: ".download-<version>-<asset>" (the asset's extension last) next to
// the target, inside the portable folder, or in the installer's staging folder.
std::string stagingPath(const Install& install, const std::string& version);

// --- Installing, the first start, rolling back ---

// The note an install leaves for the next start (<prefs>/update_pending.json).
struct Pending {
    std::string version; // the new one
    std::string from;    // the one it replaced
    std::string target;
    std::string backup;  // target + ".old"
    int starts = 0;      // starts of `version` that haven't been confirmed yet
    int pid = 0;         // the process that wrote the note (the old copy, which starts the update); 0 = a note from 0.15.7 or older
};
int currentProcessId(); // for Pending::pid (0 where unknown)
int parentProcessId(int pid); // the parent of `pid` (Linux: /proc/<pid>/stat); 0 where unknown
bool processAlive(int pid); // a process with this id exists (POSIX; false on Windows, where a helper starts the new version after the old one ended)
bool readPending(const std::string& notePath, Pending& out);
bool writePending(const std::string& notePath, const Pending& p);

// Linux AppImage: checks the staged file's hash again, makes it executable, keeps the current file as <target>.old
// and renames the new one over the target (one atomic step; the running app keeps its open file). Writes the note.
bool installAppImage(const Install& install, const Download& d, const std::string& version,
                     const std::string& fromVersion, const std::string& notePath, std::string& error);

// Puts the backup back over the target. The note is removed.
bool rollback(const Pending& p, const std::string& notePath, std::string& error);

enum class StartCheck {
    Nothing,    // no note
    Counting,   // this is the new version's start number p.starts: confirmStarted() once it is up
    RolledBack, // it never got going (kMaxUnconfirmedStarts): the old version is back, run p.target again
    Abandoned,  // another version is running (the user started the .old one): the note is dropped
};
// At startup, before anything that could crash.
StartCheck checkPendingAtStart(const std::string& notePath, const std::string& runningVersion, Pending& p,
                               std::string& error);
// The new version is up: the backup and the note go.
void confirmStarted(const std::string& notePath);

// How a launch that finds the single-instance lock held (core/SingleInstance.h) goes on.
enum class HeldLock {
    HandOver,        // an ordinary second launch: ask the running copy to come to the front and quit
    StartAndWaitLock // the restart of an update: the old version still holds the lock while it closes; start anyway
};
// The note at `notePath` is this version's own pending update (`runningVersion`) and was written at most
// `maxAgeSeconds` ago (the old version waits kRestartWaitSeconds for the start to be confirmed; an older note is a
// leftover): this launch is the update's restart. Handing over would end it at once (exit 0) and the old version
// would call that a failed start and roll back.
// `parentPid`: this process's parent; `grandparentPid`: the parent's parent (0 if unknown). A note with the old copy's pid:
// the restart is the launch whose parent is that copy (or, in the AppImage's extract-and-run mode, where the runtime sits
// between, whose grandparent is) and which still runs (a file the user opens meanwhile is another launch: it hands over). A note without a pid
// (0.15.7 and older wrote them): the parent just has to be a live process (> 1).
HeldLock launchWithLockHeld(const std::string& notePath, const std::string& runningVersion, double maxAgeSeconds, int parentPid,
                            int grandparentPid = 0, bool (*alive)(int) = processAlive);

// --- macOS ---
//
// The bundle out of the verified .dmg replaces the running one (installMacApp). The system tools run by absolute path
// (/usr/bin/hdiutil, ditto, codesign) through `run`, so tests can stand in for them; the signature check and the
// team identifiers come from the Security framework (macBundleSignature, runningTeamIdentifier).
struct MacTools {
    // Runs a tool (argv[0] its absolute path); its exit code, -1 when it couldn't start.
    std::function<int(const std::vector<std::string>& argv)> run;
    // The bundle's code signature is valid (as codesign --verify --deep --strict: strict, nested code, every
    // architecture); `identifier` is its signing identifier (the bundle identifier) and `teamId` its team identifier
    // ("" when it has none: ad-hoc signed). False with `error` otherwise.
    std::function<bool(const std::string& bundle, std::string& identifier, std::string& teamId, std::string& error)> signature;
    std::string runningIdentifier; // this app's signing identifier, read at run time
    std::string runningTeamId;     // this app's team identifier, read at run time ("" when ad-hoc signed)
};
// The policy: a running app with a team identifier accepts only a download with the very same one; an ad-hoc signed
// app (no team identifier) has nothing to compare and relies on the signed checksum list and the signature's
// validity. Neither identifier is ever written anywhere (`why` names no identifier).
bool teamIdsAcceptable(const std::string& running, const std::string& downloaded, std::string& why);
// Both: the signing identifier must be the running app's own (when it has one), then teamIdsAcceptable.
bool signerAcceptable(const MacTools& tools, const std::string& identifier, const std::string& teamId, std::string& why);
// The one <name> bundle at the root of a mounted image: "<mountDir>/<name>" when it is the only .app there, else "".
std::string bundleInMount(const std::string& mountDir, const std::string& name);
// Puts `fresh` in the target's place and the target at `backup`, in one atomic swap where the file system can
// (macOS renamex_np RENAME_SWAP), else two renames (the second undone when it fails). `backup` is removed first.
// False: nothing changed and `fresh` is still the new bundle, except when `targetIsNew` is set true: the swap held
// but could not be undone after the backup step failed, so the target IS the new bundle and `fresh` holds the old
// one (the caller must keep both).
bool swapDirectories(const std::string& fresh, const std::string& target, const std::string& backup, std::string& error,
                     bool* targetIsNew = nullptr);
// The folder the image is mounted at, beside the download: "<staging folder>/mount-<version>".
std::string mountPath(const Install& install, const std::string& version);
// Checks the staged .dmg's hash again, mounts it read-only (hdiutil attach -nobrowse -readonly -noautoopen -noverify: the
// hash is the check), copies its one SculptForge.app to "<target>.new" (ditto), detaches, runs codesign --verify --deep
// --strict on the copy, reads its identifiers and compares them with the running app's (signerAcceptable), writes the note and swaps the bundles
// (swapDirectories; the old one becomes "<target>.old"). On any doubt the copy and the download are deleted and nothing
// in place changes. `dryRun`: everything up to and including the checks, then the copy and the download are removed
// and nothing is swapped (true, `error` empty). No elevated privileges: a folder this user can't write to is an error.
bool installMacApp(const Install& install, const Download& d, const std::string& version, const std::string& fromVersion,
                   const std::string& notePath, const MacTools& tools, bool dryRun, std::string& error);
#if (defined(__APPLE__) && !defined(SF_IOS))
// The Security framework's view of a bundle: SecStaticCodeCheckValidity with kSecCSStrictValidate | kSecCSCheckNestedCode |
// kSecCSCheckAllArchitectures, then the identifiers out of its signing information. (MacTools::signature.)
bool macBundleSignature(const std::string& bundle, std::string& identifier, std::string& teamId, std::string& error);
// This process's own identifiers (SecCodeCopySelf + SecCodeCopyStaticCode); the team "" when ad-hoc signed. False
// when they can't be read at all: the caller then refuses to update (nothing to compare against is not "anything goes").
bool runningCodeIdentity(std::string& identifier, std::string& teamId);
#endif

// Linux AppImage: the process at procDir (/proc/<pid>) is an earlier SculptForge run from the same AppImage file:
// ours (same user), its program is named sculptforge, and its APPIMAGE is appImage. Anything else (the file manager,
// a shell, another user's process, another copy of SculptForge): false. Always false off Linux.
bool isOldAppImage(const std::string& procDir, const std::string& appImage);

// Windows: the PowerShell helper that waits for this process (`pid`) to end, checks the staged package's hash again,
// installs it (the installer silently, or the zip unpacked beside the folder and swapped in, the old folder kept
// as .old), starts the new version when `relaunch`, and rolls a portable folder back if the new one exits at once.
std::string windowsHelperScript(const Install& install, const Download& d, unsigned long pid, bool relaunch);

} // namespace sf::update
