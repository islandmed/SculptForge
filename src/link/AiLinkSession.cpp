// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "link/AiLinkSession.h"

#include "core/Project.h"
#include "link/AiFiles.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <iterator>
#include <cstdint>
#include <random>
#include <utility>

namespace sf::link {

namespace fs = std::filesystem;

namespace {

fs::path toPath(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }

std::string fromPath(const fs::path& p) {
    const std::u8string u = p.generic_u8string();
    return std::string(u.begin(), u.end());
}

// "//server/share" and the "\\\\?\\" forms, on Windows: a place that answers over the network. Elsewhere "//" is just "/".
bool isShare([[maybe_unused]] const std::string& s) {
#if defined(_WIN32)
    auto slash = [&](size_t i) { return i < s.size() && (s[i] == '/' || s[i] == '\\'); };
    return slash(0) && (slash(1) || (s.size() > 2 && s[1] == '?'));
#else
    return false;
#endif
}

// Absolute, with "." / ".." and symlinks resolved as far as the path exists. Relative paths are relative to the
// project folder. Empty when it can't be placed: no project, or a folder on the way that can't be read.
fs::path resolved(const std::string& path, const std::string& projectDir) {
    std::error_code ec;
    fs::path p = toPath(path);
    if (p.is_relative()) {
        if (projectDir.empty()) return {};
        p = toPath(projectDir) / p;
    }
#if !defined(_WIN32)
    if (path.rfind("//", 0) == 0) p = toPath(path.substr(std::min(path.find_first_not_of('/'), path.size()) - 1));
#endif
    fs::path r = fs::weakly_canonical(p, ec);
    return ec ? fs::path() : r;
}

bool inside(const fs::path& path, const fs::path& folder) {
    if (folder.empty() || path.empty()) return false;
    auto f = folder.begin(), p = path.begin();
    for (; f != folder.end(); ++f, ++p) {
        if (f->empty()) continue; // a trailing separator
        if (p == path.end() || *p != *f) return false;
    }
    return true;
}

std::string lowerExt(const fs::path& p) {
    std::string ext = fromPath(p.extension());
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return ext;
}

// A file a later program might run: an AI tool may not write one without asking.
bool runnable(const fs::path& named) {
    std::string whole = fromPath(named);
    while (!whole.empty() && (whole.back() == '.' || whole.back() == ' ')) whole.pop_back(); // (Windows drops them)
    const fs::path p = toPath(whole);
    const std::string ext = lowerExt(p);
    static const char* const kExt[] = {".exe", ".bat", ".cmd", ".com", ".ps1", ".vbs", ".js", ".sh", ".py", ".pl",
                                       ".rb", ".desktop", ".so", ".dll", ".dylib", ".lnk", ".app", ".command", ".scr", ".msi"};
    for (const char* e : kExt)
        if (ext == e) return true;
    const std::string file = fromPath(p.filename());
    return !file.empty() && file[0] == '.'; // dot-files: shell profiles, configs
}

} // namespace

// ---------------------------------------------------------------------------
// Policy
// ---------------------------------------------------------------------------

void AiLinkPolicy::addPicked(const std::string& path) {
    if (path.empty()) return;
    const std::string p = fromPath(resolved(path, {}));
    if (!p.empty() && std::find(picked.begin(), picked.end(), p) == picked.end()) picked.push_back(p);
}

bool AiLinkPolicy::hidden(const std::string& name) {
    return name == "pack_install" || name == "pack_remove" || name == "pack_enable" || name == "pack_disable" ||
           name == "ai_features" || name.rfind("plugin_", 0) == 0; // plugins run only when the user runs them
}

void AiLinkPolicy::placePaths(const std::string& name, Args& args) const {
    if (name == "bake" && !args.contains("out")) args["out"] = projectDir.empty() ? std::string(".") : projectDir;
    for (auto& [key, value] : args) {
        std::string* s = std::get_if<std::string>(&value);
        const AiFileUse use = aiFileUse(name, key, args);
        if (!s || s->empty() || use == AiFileUse::None || use == AiFileUse::Unknown || isPlainName(key, *s)) continue;
        const fs::path p = toPath(*s);
        if (!p.is_absolute()) {
            std::error_code ec;
            fs::path full = projectDir.empty() ? p : toPath(projectDir) / p;
            if (!full.is_absolute()) full = fs::absolute(full, ec); // (on Windows this changes a name's end: only where it is needed)
            if (!ec) *s = fromPath(full.lexically_normal());
        }
        if ((name == "save_project" || name == "save_visible_parts") && key == "path" && !isProjectPath(*s)) *s += kProjectExtension;
        if (name == "lighting_preset" && use == AiFileUse::Write && lowerExt(toPath(*s)) != ".json") *s += ".json";
    }
}

std::vector<std::string> AiLinkPolicy::singleFiles(const std::string& name, const Args& args) {
    std::vector<std::string> out;
    for (const auto& [key, value] : args) {
        const std::string* s = std::get_if<std::string>(&value);
        const AiFileUse use = aiFileUse(name, key, args);
        if (!s || s->empty() || (use != AiFileUse::Read && use != AiFileUse::Write) || isPlainName(key, *s)) continue;
        std::error_code ec;
        if (!fs::is_directory(toPath(*s), ec)) out.push_back(*s);
    }
    return out;
}

bool AiLinkPolicy::plainNames([[maybe_unused]] const std::string& path) const {
#if defined(_WIN32)
    std::vector<std::string> known = picked;
    if (!projectDir.empty()) known.insert(known.end(), {projectDir, fromPath(resolved(projectDir, {}))});
    return plainFileNames(path, known);
#else
    return true;
#endif
}

void AiLinkPolicy::addApproved(const std::string& file) {
    if (!plainNames(file)) return; // (asked about each time)
    const std::string p = fromPath(resolved(file, {}));
    if (!p.empty()) approved.insert(p);
}

// A share is looked at only when the project or something the user picked is on it.
bool AiLinkPolicy::reachable(const std::string& path) const {
    if (!isShare(path)) return true;
    const fs::path root = toPath(path).root_name();
    if (isShare(projectDir) && toPath(projectDir).root_name() == root) return true;
    return std::any_of(picked.begin(), picked.end(), [&](const std::string& k) { return isShare(k) && toPath(k).root_name() == root; });
}

bool AiLinkPolicy::sceneOnly(const Command& cmd, const Args& written) const {
    if (classify(&cmd, cmd.name, {}).verdict != AiVerdict::Allow) return false;
    // Files, by link/AiFiles.h. A name that may also be a file (an alpha, an insert set) and a text the table doesn't
    // know are fine only when not given, or written out as a plain name.
    for (const ParamSpec& p : cmd.params) {
        if (p.type != ParamSpec::Type::String) continue;
        const AiFileUse use = aiFileUse(cmd.name, p.name, written);
        if (use == AiFileUse::None) continue;
        // part_append opens a file only when it is given one; this argument alone, others may default to a file.
        if (cmd.name == "part_append" && p.name == "path" && !written.count(p.name)) continue;
        const bool named = p.name == "alpha" || p.name == "set";
        if (!named && use != AiFileUse::Unknown) return false;
        const auto it = written.find(p.name);
        if (it == written.end()) continue;
        const std::string* v = std::get_if<std::string>(&it->second);
        if (!v) return false;
        if (named ? !isPlainName(p.name, *v) : looksLikePath(*v) || !plainText(*v)) return false; // (as live mode judges it)
    }
    // (asks classify() has no need of: an AI tool's call is logged and shown, a script's is not)
    static const char* const kFamilies[] = {
        "brush_", "pack_",  "macro_",  "plugin_", "ui_",        "render",     "still_render", "turntable", "unreal_",    "bridge_",
        "blender_", "maya_", "max_",   "live_",   "image_",     "text_to_",   "comfyui",      "ai_",       "set_perf",   "set_multi",
        "performance_", "save", "load", "export", "import",     "open",       "_send",        "_receive",  "_detect",    "_generate",
        "capture_", "vdm_",  "hdri",   "litsphere", "cutter_",  "stencil_",   "reference",    "pose_save", "splat_train", "run"};
    for (const char* f : kFamilies)
        if (cmd.name.find(f) != std::string::npos) return false;
    return true;
}

bool AiLinkPolicy::allowedPath(const std::string& path) const {
    if (!reachable(path)) return false;
    const fs::path p = resolved(path, projectDir);
    if (p.empty()) return false;
    if (!projectDir.empty() && inside(p, resolved(projectDir, {}))) return true;
    if (approved.count(fromPath(p))) return true;
    for (const std::string& pick : picked)
        if (p == toPath(pick) || inside(p, toPath(pick))) return true;
    return false;
}

const char* const kAskReplacesScene = "Replaces the scene: your unsaved changes would be lost";

namespace {
// Each entry: the ask's English template (AiDecision::format) and its class. Only sculpt/edit asks belong here.
struct SessionAsk {
    const char* const* format;
    AiSessionClass cls;
};
const SessionAsk kSessionAsks[] = {
    {&kAskReplacesScene, {"replace_scene", "Start a new scene over unsaved changes"}},
};
} // namespace

const AiSessionClass* sessionClassOf(const AiDecision& d) {
    if (d.verdict != AiVerdict::Confirm || !d.format || !d.more.empty()) return nullptr;
    for (const SessionAsk& a : kSessionAsks)
        if (std::string(d.format) == *a.format) return &a.cls;
    return nullptr;
}

const AiSessionClass* sessionClassById(const std::string& id) {
    for (const SessionAsk& a : kSessionAsks)
        if (id == a.cls.id) return &a.cls;
    return nullptr;
}

AiDecision confirmBecause(const char* format, const std::string& subject) {
    AiDecision d{AiVerdict::Confirm, format, format, subject};
    if (const size_t at = d.reason.find("%s"); at != std::string::npos) d.reason.replace(at, 2, subject);
    return d;
}

void alsoConfirm(AiDecision& d, const char* format, const std::string& subject) {
    AiDecision next = confirmBecause(format, subject);
    if (d.verdict != AiVerdict::Confirm) d = std::move(next);
    else d.more.push_back(std::move(next));
}

// Every reason to ask, in one question: a line each.
AiDecision AiLinkPolicy::classify(const Command* cmd, const std::string& name, const Args& args) const {
    if (hidden(name)) return {AiVerdict::Deny, "Unknown tool: " + name};
    if (!cmd) return {}; // a live-window tool: the viewport, the camera, screen strokes

    AiDecision d;
    auto ask = [&d](const char* format, const std::string& subject = {}) { alsoConfirm(d, format, subject); };
    static const char* const kNetwork[] = {"image_to_3d", "text_to_3d", "brush_ai", "comfyui_check",
                                           "brush_gallery_search", "brush_gallery_install", "unreal_editors",
                                           "unreal_send"};
    if (args.contains("url") || std::any_of(std::begin(kNetwork), std::end(kNetwork), [&](const char* n) { return name == n; }))
        ask("Connects to the network");
    if (name == "macro_run" || name.rfind("script", 0) == 0 || name.rfind("python", 0) == 0) ask("Runs a macro or script");
    if (name == "splat_train") ask("Runs outside programs (splat training)");
    if (name == "brush_delete" || name == "vdm_delete" || name == "brush_set_delete") ask("Deletes a file from your library");

    static const char* const kReads = "Reads %s (outside the project folder and the files you picked)";
    static const char* const kWrites = "Writes %s (outside the project folder and the files you picked)";
    for (const auto& [key, value] : args) {
        const std::string* s = std::get_if<std::string>(&value);
        if (!s || s->empty() || key == "url") continue;
        const AiFileUse use = aiFileUse(name, key, args);
        if (use == AiFileUse::None) continue;
        if (use == AiFileUse::Unknown) {
            bool plain = true;
#if defined(_WIN32)
            plain = plainText(*s);
#endif
            if (!plain || looksLikePath(*s)) ask(kWrites, *s);
            continue;
        }
        const bool builtin = key == "set" && s->rfind("builtin:", 0) == 0;
        if (!builtin && !plainNames(*s)) {
            ask(use == AiFileUse::Read ? kReads : kWrites, *s);
            continue;
        }
        if (isPlainName(key, *s)) continue;
        const bool writer = use != AiFileUse::Read;
        const fs::path p = reachable(*s) ? resolved(*s, projectDir) : fs::path();
        const std::string shown = p.empty() ? *s : fromPath(p);
        bool named = false; // this file has its line
        std::string beside;
        if (writer && !p.empty()) {
            std::error_code ec;
            if (use == AiFileUse::Write) {
                if (runnable(p)) ask("Writes a program or settings file: %s", shown), named = true;
                else if (name != "timeline_save" && fs::exists(p, ec) && !fs::is_directory(p, ec)) ask("Overwrites %s", shown), named = true;
                beside = existingBeside(name, fromPath(p));
            } else if (name == "export_forge_notes") { // one page, under its own name
                if (fs::exists(p / "notes.html", ec)) ask("Overwrites %s", fromPath(p / "notes.html")), named = true;
            } else if (fs::exists(p, ec) && (!fs::is_empty(p, ec) || ec)) {
                ask("Overwrites %s", shown), named = true;
            }
        }
        if (!named && !allowedPath(*s)) ask(writer ? kWrites : kReads, shown);
        if (!beside.empty()) ask("Overwrites %s", beside);
    }
    if (name == "save_project" || name == "save_obj" || name == "timeline_save") {
        const auto it = args.find("path");
        if (it == args.end() || std::get_if<std::string>(&it->second) == nullptr || std::get<std::string>(it->second).empty())
            ask("Saves over the project");
    }
    return d;
}

// ---------------------------------------------------------------------------
// Session
// ---------------------------------------------------------------------------

bool RateLimiter::take(double now) {
    if (last_ >= 0.0) tokens_ = std::min(burst_, tokens_ + (now - last_) * rate_);
    last_ = now;
    if (tokens_ < 1.0) return false;
    tokens_ -= 1.0;
    return true;
}

AiLinkSession::AiLinkSession(std::string code) : code_(std::move(code)) {}

void AiLinkSession::expectResume(std::string secret, double validUntil) {
    expected_ = std::move(secret);
    expectedUntil_ = validUntil;
}

std::string AiLinkSession::issueResume() {
    resume_ = makeResumeSecret();
    Json r = Json::object();
    r.set("paired", true);
    if (resumed_) r.set("resumed", true);
    r.set("resume", resume_);
    return r.dump();
}

AiLinkSession::Step AiLinkSession::reject(Step s) {
    if (++rejected_ >= kMaxRejected) {
        s.kind = Step::Kind::Close;
        state_ = State::Closed;
    }
    return s;
}

AiLinkSession::Step AiLinkSession::handle(const std::string& line, double now) {
    Step s;
    if (state_ == State::Closed) return s;
    Json msg;
    std::string err;
    if (!Json::parse(line, msg, err) || !msg.isObject()) {
        s.kind = Step::Kind::Reply;
        s.reply = errorReply(Json(), -32700, "Parse error");
        return reject(std::move(s));
    }

    if (state_ == State::Hello) {
        if (msg["hello"].asString() != "sculptforge-live") {
            s.kind = Step::Kind::Close;
            s.reply = R"({"error":"say hello first"})";
            state_ = State::Closed;
            return s;
        }
        client_ = sanitizeClientName(msg["client"].asString());
        // One try at the resume secret, whatever the hello says: a second connection never gets another.
        const std::string expected = std::exchange(expected_, std::string());
        if (msg.has("resume")) {
            resumeTried_ = true;
            if (!expected.empty() && now <= expectedUntil_ && sameSecret(msg["resume"].asString(), expected)) {
                state_ = State::Paired;
                attemptsLeft_ = 0;
                resumed_ = true;
                s.kind = Step::Kind::Resumed;
                s.reply = issueResume();
                return s;
            }
        }
        state_ = State::Pairing;
        s.kind = Step::Kind::ShowApproval;
        s.reply = resumeTried_ ? R"({"pairing":"waiting","resume":"refused"})" : R"({"pairing":"waiting"})";
        return s;
    }

    if (state_ == State::Pairing) {
        if (msg.has("pair")) {
            if (sameCode(msg["pair"].asString(), code_)) {
                s.kind = Step::Kind::Reply;
                s.reply = approve();
                return s;
            }
            if (--attemptsLeft_ <= 0) {
                state_ = State::Closed;
                s.kind = Step::Kind::Close;
                s.reply = R"({"paired":false,"error":"wrong code: the connection is closed","attempts_left":0})";
                return s;
            }
            Json r = Json::object();
            r.set("paired", false);
            r.set("error", "wrong code");
            r.set("attempts_left", attemptsLeft_);
            s.kind = Step::Kind::Reply;
            s.reply = r.dump();
            return s;
        }
        s.kind = Step::Kind::Reply;
        s.reply = msg.has("id") ? errorReply(msg["id"], -32001, "Not approved yet: click Approve in SculptForge, or "
                                                                "send the code it shows")
                                : R"({"pairing":"waiting"})";
        return reject(std::move(s));
    }

    // Paired: MCP requests.
    if (msg.has("bye")) { // the client disconnects on purpose (live_disconnect): no reconnect after this
        state_ = State::Closed;
        s.kind = Step::Kind::Close;
        return s;
    }
    if (!msg.has("id")) return s; // a notification
    const Json& id = msg["id"];
    const std::string method = msg["method"].asString();
    s.kind = Step::Kind::Reply;
    if (method == "ping") {
        Json r = Json::object();
        r.set("jsonrpc", "2.0");
        r.set("id", id);
        r.set("result", Json::object());
        s.reply = r.dump();
        return s;
    }
    if (method != "tools/list" && method != "tools/call") {
        s.reply = errorReply(id, -32601, "Method not found: " + method);
        return reject(std::move(s));
    }
    if (!limiter_.take(now)) {
        s.reply = errorReply(id, -32000, "Too many requests: slow down");
        return reject(std::move(s));
    }
    if (method == "tools/list") {
        s.kind = Step::Kind::ListTools;
        s.call.id = id;
        return s;
    }
    s.call.id = id;
    s.call.name = msg["params"]["name"].asString();
    if (s.call.name.empty() || !jsonToArgs(msg["params"]["arguments"], s.call.args)) {
        s.reply = errorReply(id, -32602, "Bad tool call");
        return reject(std::move(s));
    }
    s.kind = Step::Kind::Execute; // the app classifies it (it knows the registry): AiLinkPolicy::classify
    return s;
}

std::string AiLinkSession::approve() {
    if (state_ != State::Pairing) return {};
    state_ = State::Paired;
    attemptsLeft_ = 0;
    return issueResume();
}

std::string AiLinkSession::deny() {
    state_ = State::Closed;
    return R"({"paired":false,"error":"the user declined the connection"})";
}

std::string AiLinkSession::listReply(const Json& id, Json tools) {
    Json result = Json::object();
    result.set("tools", std::move(tools));
    Json r = Json::object();
    r.set("jsonrpc", "2.0");
    r.set("id", id);
    r.set("result", std::move(result));
    return r.dump();
}

std::string AiLinkSession::resultReply(const Json& id, bool ok, const std::string& text) {
    Json t = Json::object();
    t.set("type", "text");
    t.set("text", text);
    Json content = Json::array();
    content.push(std::move(t));
    return contentReply(id, std::move(content), !ok);
}

std::string AiLinkSession::contentReply(const Json& id, Json content, bool isError) {
    Json result = Json::object();
    result.set("content", std::move(content));
    result.set("isError", isError);
    Json r = Json::object();
    r.set("jsonrpc", "2.0");
    r.set("id", id);
    r.set("result", std::move(result));
    return r.dump();
}

std::string AiLinkSession::errorReply(const Json& id, int code, const std::string& message) {
    Json e = Json::object();
    e.set("code", code);
    e.set("message", message);
    Json r = Json::object();
    r.set("jsonrpc", "2.0");
    r.set("id", id);
    r.set("error", std::move(e));
    return r.dump();
}

std::string AiLinkSession::declinedReply(const Json& id, const std::string& name) {
    return resultReply(id, false, "The user declined " + name + " in SculptForge. Don't retry it; ask them what to do instead.");
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

std::string makePairingCode() {
    std::random_device rd; // the OS's random source
    std::uniform_int_distribution<int> digit(0, 9);
    std::string code;
    for (int i = 0; i < 6; ++i) code += char('0' + digit(rd));
    return code;
}

bool sameCode(const std::string& a, const std::string& b) {
    // Spaces are ignored ("482 913" as the dialog shows it).
    auto digits = [](const std::string& s) {
        std::string d;
        for (char c : s)
            if (c != ' ') d += c;
        return d;
    };
    const std::string x = digits(a), y = digits(b);
    unsigned diff = unsigned(x.size() ^ y.size());
    for (size_t i = 0; i < y.size(); ++i) diff |= unsigned(i < x.size() ? x[i] ^ y[i] : 0xff);
    return diff == 0 && !y.empty();
}

std::string makeResumeSecret() {
    std::random_device rd; // the OS's random source (32 bits a call)
    static const char kHex[] = "0123456789abcdef";
    std::string out;
    for (int i = 0; i < 4; ++i) {
        const uint32_t v = uint32_t(rd());
        for (int b = 28; b >= 0; b -= 4) out += kHex[(v >> b) & 0xf];
    }
    return out;
}

bool sameSecret(const std::string& a, const std::string& b) {
    unsigned diff = unsigned(a.size() ^ b.size());
    for (size_t i = 0; i < b.size(); ++i) diff |= unsigned(i < a.size() ? a[i] ^ b[i] : 0xff);
    return diff == 0 && !b.empty();
}

std::string sanitizeClientName(const std::string& name) {
    std::string out;
    for (unsigned char c : name) {
        if (out.size() >= 40) break;
        if (c >= 0x20 && c < 0x7f) out += char(c);
    }
    return out.empty() ? "An AI tool" : out;
}

bool jsonToArgs(const Json& arguments, Args& out) {
    out.clear();
    if (arguments.isNull()) return true;
    if (!arguments.isObject() || arguments.members().size() > 64) return false;
    for (const auto& [key, value] : arguments.members()) {
        if (value.isBool()) out[key] = value.asBool();
        else if (value.isNumber()) out[key] = value.asNumber();
        else if (value.isString()) out[key] = value.asString();
        else out[key] = value.dump();
    }
    return true;
}

std::string describeArgs(const Args& args, size_t maxValue) {
    std::string out;
    for (const auto& [key, value] : args) {
        std::string v;
        if (const bool* b = std::get_if<bool>(&value)) v = *b ? "true" : "false";
        else if (const double* d = std::get_if<double>(&value)) {
            char buf[32];
            std::snprintf(buf, sizeof buf, "%g", *d);
            v = buf;
        } else v = std::get<std::string>(value);
        if (v.size() > maxValue) v = v.substr(0, maxValue) + "...";
        for (char& c : v)
            if (static_cast<unsigned char>(c) < 0x20) c = ' ';
        out += (out.empty() ? "" : ", ") + key + "=" + v;
    }
    return out;
}

} // namespace sf::link
