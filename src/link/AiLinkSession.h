// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Live mode's rules, one connection at a time (link/AiLink.h is the channel). Pure logic, no window or socket, so
// the tests drive every path:
//   1. Pairing. The client says hello; the app shows an Approve dialog with a one-time 6-digit code. The user
//      clicks Approve, or reads the code to the AI tool, which sends it back (3 tries, then the connection closes).
//      Approval lasts for this connection only. Before it, every request is refused.
//   2. Requests are JSON-RPC (MCP tools/list, tools/call). They are data: a tool name is looked up, its arguments
//      become typed values; nothing is evaluated. A token bucket limits the rate; a flood closes the connection.
//   3. The policy (AiLinkPolicy) sorts every call: allowed, asked first in the app (files outside the project
//      folder and what the user picked, overwrites, saving over the project, deleting library files, scripts and
//      macros, anything that reaches the network), or refused (packs, the AI switch).
//   4. Reconnect. Approval hands the client a random 128-bit resume secret (memory only: the attach process and the
//      app). After an unexpected drop the app keeps it 10 minutes; a new connection that says hello with it is paired
//      again without the dialog, once (a wrong or late secret: the Approve dialog as usual). Disconnect, the switch, a
//      new pairing or quitting voids it; a restarted client never had it.
#pragma once

#include "core/Commands.h"
#include "core/Json.h"

#include <set>
#include <string>
#include <vector>

namespace sf::link {

enum class AiVerdict { Allow, Confirm, Deny };

struct AiDecision {
    AiVerdict verdict = AiVerdict::Allow;
    std::string reason; // Confirm: what the dialog says ("Overwrites C:/x.glb"); Deny: the error. English, also for the tool
    // Confirm: the reason's English template with one %s for `subject` ("Overwrites %s"), so the app shows it through
    // tr() (shownReason); the templates are listed in tools/i18n/coverage.py (DYNAMIC).
    const char* format = nullptr;
    std::string subject;
    std::vector<AiDecision> more; // Confirm: the other reasons, a line each in the same question
};
// A Confirm decision whose reason is `format` with `subject` in place of its %s.
AiDecision confirmBecause(const char* format, const std::string& subject = {});

// One more reason in the same question (the first one makes `d` a Confirm).
void alsoConfirm(AiDecision& d, const char* format, const std::string& subject = {});

// The asks the app adds itself (App::pollAiLink): a new scene while there are unsaved changes.
extern const char* const kAskReplacesScene;

// "Allow for this session" on the Allow dialog: the kinds of ask it may cover, sculpt and edit steps only. Exports,
// deleting, writing or reading files outside the project, overwrites, saving over the project, scripts, macros,
// plugins, outside programs and the network always ask. A grant lives in the app's memory for one paired link.
struct AiSessionClass {
    const char* id;    // stable key ("replace_scene")
    const char* label; // English, shown through tr() in the AI panel
};
// The class a Confirm decision belongs to, or null: that ask can't be allowed for the session.
const AiSessionClass* sessionClassOf(const AiDecision& d);
const AiSessionClass* sessionClassById(const std::string& id);

struct AiLinkPolicy {
    std::string projectDir;          // the saved project's folder ("" when none)
    std::vector<std::string> picked; // files and folders the user chose in a file dialog this session
    std::set<std::string> approved;  // single files allowed in a question

    void addPicked(const std::string& path);
    // Gives every file argument its full path (a relative one is in the project folder, or with no project in the
    // current folder) and the extension the command adds: one path for the question, the log and the command.
    void placePaths(const std::string& name, Args& args) const;
    // The single files among the arguments (link/AiFiles.h), as they stand in `args`; never a folder.
    static std::vector<std::string> singleFiles(const std::string& name, const Args& args);
    // The user said yes to this file: no question about reading it again on this link. Exactly this file.
    void addApproved(const std::string& file);
    // plainFileNames(), on Windows, for what comes after the project folder or a pick; true elsewhere.
    bool plainNames(const std::string& path) const;
    // False for a network share neither the project nor a pick is on: asked about without a look at it.
    bool reachable(const std::string& path) const;
    // `cmd` null: a live-window tool (viewport_image, view_set...), always allowed.
    AiDecision classify(const Command* cmd, const std::string& name, const Args& args) const;
    // A command that changes the scene and nothing else: no ask by classify(), no file parameter, not of a family that
    // reaches files, the network, other programs, the library or preferences (the script wizard's sf.run warning).
    bool sceneOnly(const Command& cmd, const Args& written = {}) const;
    // Never offered to an AI tool: installing / switching packs and the AI switch stay the user's.
    static bool hidden(const std::string& name);
    // True when `path` is inside the project folder, is a picked file, or is inside a picked folder.
    bool allowedPath(const std::string& path) const;
};

class RateLimiter {
public:
    RateLimiter(double perSecond, double burst) : rate_(perSecond), burst_(burst), tokens_(burst) {}
    bool take(double now);

private:
    double rate_, burst_, tokens_, last_ = -1.0;
};

struct AiLinkCall {
    Json id;
    std::string name;
    Args args;
};

class AiLinkSession {
public:
    enum class State { Hello, Pairing, Paired, Closed };

    struct Step {
        enum class Kind {
            None,         // nothing to do
            Reply,        // send `reply`
            Close,        // send `reply` (if any), then close the connection
            ShowApproval, // show the Approve dialog (code(), client())
            Resumed,      // paired again by the resume secret: send `reply`, say so in the status line and the audit log
            ListTools,    // answer tools/list for `call.id` (listReply)
            Execute,      // run `call`, then send resultReply / contentReply
            Confirm,      // ask the user (`reason`), then Execute or send declinedReply
        } kind = Kind::None;
        std::string reply;
        AiLinkCall call;
        std::string reason;
    };

    explicit AiLinkSession(std::string code);

    // A new connection after an unexpected drop: a hello carrying `secret` before `validUntil` (the clock handle()
    // gets) is paired at once. One try: any hello uses it up. The app passes its ticket here and forgets it.
    void expectResume(std::string secret, double validUntil);
    bool resumed() const { return resumed_; }       // paired by the resume secret (no dialog)
    bool resumeTried() const { return resumeTried_; } // the hello carried a secret (right or not)
    // The secret this link's client holds (issued at approval, a new one at each resume); "" before.
    const std::string& resumeSecret() const { return resume_; }

    Step handle(const std::string& line, double now);
    std::string approve(); // the user clicked Approve: the line to send
    std::string deny();    // the user clicked Deny (or the dialog timed out): the line to send, then close

    State state() const { return state_; }
    const std::string& code() const { return code_; }
    const std::string& client() const { return client_; }
    int attemptsLeft() const { return attemptsLeft_; }

    AiLinkPolicy policy;

    static std::string listReply(const Json& id, Json tools);
    static std::string resultReply(const Json& id, bool ok, const std::string& text);
    static std::string contentReply(const Json& id, Json content, bool isError);
    static std::string errorReply(const Json& id, int code, const std::string& message);
    static std::string declinedReply(const Json& id, const std::string& name);

    static constexpr int kCodeTries = 3;
    static constexpr int kMaxRejected = 50; // refused or malformed messages before the connection closes

private:
    Step reject(Step s);

    std::string issueResume();

    State state_ = State::Hello;
    std::string code_, client_;
    std::string resume_, expected_;
    double expectedUntil_ = 0.0;
    bool resumed_ = false, resumeTried_ = false;
    int attemptsLeft_ = kCodeTries;
    int rejected_ = 0;
    RateLimiter limiter_{10.0, 30.0};
};

// A fresh 6-digit code from the system's random source.
std::string makePairingCode();
// 128 random bits from the system's random source, as 32 hex digits.
std::string makeResumeSecret();
// Compares without stopping at the first difference (nothing ignored; an empty `expected` never matches).
bool sameSecret(const std::string& given, const std::string& expected);
// Compares without stopping at the first difference.
bool sameCode(const std::string& a, const std::string& b);
// What the client calls itself, shown in the dialog as data: printable characters only, at most 40.
std::string sanitizeClientName(const std::string& name);
// JSON arguments as command arguments (objects and arrays as their JSON text). False: not an object, or too many.
bool jsonToArgs(const Json& arguments, Args& out);
// "brush=Clay, radius=0.1": a call's arguments for the confirm dialog, each value cut to `maxValue` characters.
std::string describeArgs(const Args& args, size_t maxValue = 80);

} // namespace sf::link
