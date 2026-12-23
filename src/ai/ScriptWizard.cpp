// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/ScriptWizard.h"

#include "ai/AiPolicy.h"
#include "ai/Http.h"
#include "ai/Oidc.h"
#include "ai/Providers.h"
#include "core/Json.h"
#include "core/ManagedPolicy.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <set>

#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <sys/stat.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace sf::ai::wizard {

namespace {

namespace fs = std::filesystem;

// ---- text ------------------------------------------------------------------

// The code point at S[I] (I moves past it); -1 for a byte that isn't UTF-8.
long decode(const std::string& s, size_t& i) {
    const unsigned char c = s[i];
    const int n = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
    if (n < 0 || i + size_t(n) >= s.size()) return ++i, -1;
    long cp = n == 0 ? c : c & (0x3F >> n);
    for (int k = 1; k <= n; ++k) {
        const unsigned char b = s[i + k];
        if ((b & 0xC0) != 0x80) return ++i, -1;
        cp = (cp << 6) | (b & 0x3F);
    }
    i += size_t(n) + 1;
    return cp;
}

bool hidden(long c) {
    if (c < 32) return c != '\n' && c != '\t';
    return (c >= 0x7F && c <= 0xA0) || c == 0xAD || c == 0x61C || c == 0x115F || c == 0x1160 || c == 0x17B4 || c == 0x17B5 ||
           c == 0x180E || (c >= 0x2000 && c <= 0x200F) || (c >= 0x2028 && c <= 0x202F) || (c >= 0x205F && c <= 0x206F) ||
           c == 0x3164 || (c >= 0xFE00 && c <= 0xFE0F) || c == 0xFEFF || c == 0xFFA0 || (c >= 0xFFF9 && c <= 0xFFFB) ||
           (c >= 0xE0000 && c <= 0xE01EF);
}

std::string newlines(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i)
        if (s[i] != '\r') out += s[i];
        else if (i + 1 >= s.size() || s[i + 1] != '\n') out += '\n';
    return out;
}

std::string trimmed(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\n"), b = s.find_last_not_of(" \t\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

// ---- a small Python tokenizer -----------------------------------------------

struct Token {
    enum class Type { Name, String, Number, Op, Newline } type;
    std::string text;   // a String: its contents
    bool plain = true;  // a String with no prefix and no backslash (its contents are its value)
};

bool nameStart(unsigned char c) { return std::isalpha(c) || c == '_' || c >= 0x80; }
bool nameChar(unsigned char c) { return nameStart(c) || std::isdigit(c); }

// The end (past the closing quote) of the string whose quote is at S[I]; npos when it never ends. In an f-string the
// {expressions} may hold quotes of their own; they are collected into EXPRESSIONS.
size_t stringEnd(const std::string& s, size_t i, bool format, std::vector<std::string>* expressions, int depth) {
    const char q = s[i];
    const bool triple = s.compare(i, 3, std::string(3, q)) == 0;
    i += triple ? 3 : 1;
    int braces = 0;
    size_t exprStart = 0;
    while (i < s.size()) {
        const char c = s[i];
        if (braces == 0) {
            if (c == '\\') { i += 2; continue; }
            if (c == q && (!triple || s.compare(i, 3, std::string(3, q)) == 0)) return i + (triple ? 3 : 1);
            if (c == '\n' && !triple) return std::string::npos;
            if (format && c == '{') {
                if (i + 1 < s.size() && s[i + 1] == '{') { i += 2; continue; }
                braces = 1, exprStart = i + 1;
            }
        } else {
            if (c == '"' || c == '\'') {
                if (depth > 4) return std::string::npos;
                i = stringEnd(s, i, false, nullptr, depth + 1);
                if (i == std::string::npos) return i;
                continue;
            }
            if (c == '{') ++braces;
            else if (c == '}' && --braces == 0 && expressions) expressions->push_back(s.substr(exprStart, i - exprStart));
        }
        ++i;
    }
    return std::string::npos;
}

// False when the text doesn't tokenize (OUT holds what did).
bool tokenize(const std::string& s, std::vector<Token>& out, int depth = 0) {
    std::string open;
    bool ok = true;
    size_t i = 0;
    while (i < s.size()) {
        const unsigned char c = s[i];
        if (c == '#') {
            while (i < s.size() && s[i] != '\n') ++i;
        } else if (c == '\\') {
            if (i + 1 >= s.size() || s[i + 1] != '\n') ok = false;
            i += 2;
        } else if (c == '\n') {
            if (open.empty()) out.push_back({Token::Type::Newline, ""});
            ++i;
        } else if (c == ' ' || c == '\t' || c == '\f') {
            ++i;
        } else if (nameStart(c) || c == '"' || c == '\'') {
            size_t j = i;
            while (j < s.size() && nameChar(s[j])) ++j;
            std::string word = s.substr(i, j - i), lower = word;
            for (char& ch : lower) ch = char(std::tolower(static_cast<unsigned char>(ch)));
            const bool prefix = lower.size() <= 2 && lower.find_first_not_of("rbuft") == std::string::npos;
            if (j < s.size() && (s[j] == '"' || s[j] == '\'') && prefix) {
                const bool format = lower.find_first_of("ft") != std::string::npos;
                std::vector<std::string> expressions;
                const size_t end = stringEnd(s, j, format, &expressions, depth);
                if (end == std::string::npos) return false;
                const size_t q = s.compare(j, 3, std::string(3, s[j])) == 0 && end - j >= 6 ? 3 : 1;
                Token t{Token::Type::String, s.substr(j + q, end - j - 2 * q)};
                t.plain = word.empty() && t.text.find('\\') == std::string::npos;
                out.push_back(std::move(t));
                for (const std::string& e : expressions) {
                    out.push_back({Token::Type::Op, "("});
                    if (depth > 4 || !tokenize(e, out, depth + 1)) ok = false;
                    out.push_back({Token::Type::Op, ")"});
                }
                i = end;
            } else {
                out.push_back({Token::Type::Name, word});
                i = j;
            }
        } else if (std::isdigit(c) || (c == '.' && i + 1 < s.size() && std::isdigit(static_cast<unsigned char>(s[i + 1])))) {
            // Only what a number is: `1..__class__` and `1if x` must leave the name to be seen.
            auto digits = [&](bool hex) {
                while (i < s.size() && (s[i] == '_' || (hex ? std::isxdigit(static_cast<unsigned char>(s[i]))
                                                           : std::isdigit(static_cast<unsigned char>(s[i])))))
                    ++i;
            };
            if (c == '0' && i + 1 < s.size() && std::string("xXoObB").find(s[i + 1]) != std::string::npos) {
                i += 2;
                digits(true);
            } else {
                digits(false);
                if (i < s.size() && s[i] == '.') ++i, digits(false);
                if (i + 1 < s.size() && (s[i] == 'e' || s[i] == 'E') &&
                    (std::isdigit(static_cast<unsigned char>(s[i + 1])) || s[i + 1] == '+' || s[i + 1] == '-'))
                    i += 2, digits(false);
                if (i < s.size() && (s[i] == 'j' || s[i] == 'J')) ++i;
            }
            out.push_back({Token::Type::Number, ""});
        } else if (std::string("+-*/%@&|^~<>=!.,:;()[]{}").find(char(c)) != std::string::npos) {
            if (c == '(' || c == '[' || c == '{') open += char(c);
            if (c == ')' || c == ']' || c == '}') {
                const char want = c == ')' ? '(' : c == ']' ? '[' : '{';
                if (open.empty() || open.back() != want) ok = false;
                else open.pop_back();
            }
            out.push_back({Token::Type::Op, std::string(1, char(c))});
            ++i;
        } else {
            ok = false;
            ++i;
        }
    }
    return ok && open.empty();
}

const std::set<std::string> kModules = {"sculptforge", "math",        "random",     "numpy",       "itertools", "functools",
                                        "colorsys",    "collections", "statistics", "dataclasses", "typing"};

// Names that reach files, other programs or Python's insides, wherever they stand (so `o = open` is seen too).
const std::set<std::string> kNames = {
    "exec", "eval", "compile", "getattr", "setattr", "delattr", "globals", "locals", "vars", "breakpoint", "input", "help",
    "open", "os", "sys", "builtins", "subprocess", "socket", "ctypes", "shutil", "pathlib", "importlib", "inspect", "pickle",
    "modules",
    // NumPy's files and code, the module's own file methods and its interface
    "load", "save", "savez", "savez_compressed", "savetxt", "loadtxt", "genfromtxt", "fromfile", "fromregex", "tofile", "dump",
    "memmap", "open_memmap", "DataSource", "ctypeslib", "f2py", "distutils", "lib", "testing", "test", "export", "export_lods", "add_part",
    "run_script", "ui",
    // frames lead to the builtins; these evaluate strings
    "f_globals", "f_builtins", "f_locals", "f_back", "gi_frame", "cr_frame", "ag_frame", "tb_frame", "get_type_hints",
    "ForwardRef", "singledispatch",
    // ways to an attribute, a function or the shell by another road
    "operator", "attrgetter", "methodcaller", "types", "FunctionType", "CodeType", "copyreg", "system", "popen"};

} // namespace

std::string hostShown(const std::string& url) {
    const size_t at = url.find("://");
    const size_t start = at == std::string::npos ? 0 : at + 3;
    const std::string authority = url.substr(start, url.find_first_of("/?#", start) - start);
    return authority.substr(authority.rfind('@') + 1); // (no '@': npos + 1, the whole of it)
}

std::string visible(const std::string& text, bool* changed) {
    const std::string s = newlines(text);
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        const size_t at = i;
        const long c = decode(s, i);
        if (c >= 0 && !hidden(c)) {
            out.append(s, at, i - at);
            continue;
        }
        char esc[16];
        if (c < 0) std::snprintf(esc, sizeof esc, "\\x%02X", static_cast<unsigned char>(s[at]));
        else if (c <= 0xFFFF) std::snprintf(esc, sizeof esc, "\\u%04lX", c);
        else std::snprintf(esc, sizeof esc, "\\U%08lX", c);
        out += esc;
        if (changed) *changed = true;
    }
    return out;
}

std::string Warning::text() const {
    std::string s = format;
    if (const size_t at = s.find("%s"); at != std::string::npos) s.replace(at, 2, subject);
    return s;
}

std::vector<Warning> warnings(const std::string& source, const std::function<bool(const std::string&, const Args&)>& sceneOnly) {
    std::vector<Warning> out;
    auto add = [&](const char* format, const std::string& subject = {}) {
        const Warning w{format, subject};
        if (std::find(out.begin(), out.end(), w) == out.end()) out.push_back(w);
    };
    bool changed = false;
    visible(source, &changed);
    if (changed) add("Has hidden characters");
    const std::string code = newlines(source);

    // Code pushed out of view.
    size_t line = 0, spaces = 0, blank = 0;
    bool wide = false, empty = true;
    for (char c : code) {
        if (c == '\n') {
            blank = empty ? blank + 1 : 0;
            line = spaces = 0, empty = true;
            wide = wide || blank >= 30;
            continue;
        }
        spaces = c == ' ' || c == '\t' || c == '\f' ? spaces + (c == '\t' ? 4 : 1) : 0;
        if (c != ' ' && c != '\t') empty = false;
        if (++line > 200 || spaces >= 40) wide = true;
    }
    if (wide) add("Has code out of view (a very long line or a big gap): scroll to read all of it");

    // A coding comment makes Python read the file as something else than what is shown.
    size_t start = 0;
    for (int n = 0; n < 2 && start < code.size(); ++n) {
        const size_t end = std::min(code.find('\n', start), code.size());
        const std::string l = code.substr(start, end - start);
        const size_t hash = l.find('#'), at = l.find("coding");
        if (hash != std::string::npos && at != std::string::npos && at > hash && at + 6 < l.size() && (l[at + 6] == ':' || l[at + 6] == '=')) {
            size_t a = l.find_first_not_of(" \t", at + 7);
            std::string name = a == std::string::npos ? std::string() : l.substr(a, l.find_first_of(" \t;*", a) - a);
            for (char& ch : name) ch = char(std::tolower(static_cast<unsigned char>(ch)));
            if (name != "utf-8" && name != "utf8") add("Tells Python to read the text as %s, not as shown", name);
        }
        start = end + 1;
    }

    std::vector<Token> t;
    if (!tokenize(code, t)) add("Doesn't read as Python, so this list may miss things");

    using T = Token::Type;
    auto is = [&](size_t i, T type, const char* text) { return i < t.size() && t[i].type == type && t[i].text == text; };
    auto op = [&](size_t i, const char* text) { return is(i, T::Op, text); };
    auto name = [&](size_t i) { return i < t.size() && t[i].type == T::Name; };
    auto statementStart = [&](size_t i) { return i == 0 || t[i - 1].type == T::Newline || op(i - 1, ";") || op(i - 1, ":"); };
    std::set<size_t> imported; // tokens inside an import statement

    // `a.b.c` from I; returns the whole name, I ends past it.
    auto dotted = [&](size_t& i) {
        std::string whole;
        while (name(i)) {
            whole += (whole.empty() ? "" : ".") + t[i].text;
            imported.insert(i++);
            if (!op(i, ".")) break;
            ++i;
        }
        return whole;
    };
    // Of NumPy's own modules only these: others reach further (numpy.distutils runs programs).
    auto module = [&](const std::string& m) {
        const std::string first = m.substr(0, m.find('.'));
        const bool numpyPart = first == "numpy" && m != "numpy" && m != "numpy.random" && m != "numpy.linalg" && m != "numpy.fft";
        if (!m.empty() && (!kModules.count(first) || numpyPart)) add("Imports %s", numpyPart ? m : first);
    };
    for (size_t i = 0; i < t.size(); ++i) {
        if (is(i, T::Name, "from") && statementStart(i)) {
            size_t j = i + 1;
            if (op(j, ".")) add("Imports a file from the Scripts folder");
            while (op(j, ".")) ++j;
            if (!is(j, T::Name, "import")) module(dotted(j));
            if (!is(j, T::Name, "import")) continue;
            imported.insert(j++);
            int depth = 0;
            for (; j < t.size() && !(depth == 0 && (t[j].type == T::Newline || op(j, ";"))); ++j) {
                if (op(j, "(")) ++depth;
                if (op(j, ")")) --depth;
                if (op(j, "*")) add("Imports everything (*), so names can mean anything");
                if (name(j)) imported.insert(j);
                if (is(j, T::Name, "run") && is(j + 1, T::Name, "as")) add("Runs a command under another name");
            }
            i = j - 1;
        } else if (is(i, T::Name, "import") && !imported.count(i)) {
            size_t j = i + 1;
            while (name(j)) {
                module(dotted(j));
                if (is(j, T::Name, "as")) imported.insert(j), imported.insert(j + 1), j += 2;
                if (!op(j, ",")) break;
                ++j;
            }
        }
    }

    // The call's keyword texts from I (past the command's name) to its ")". What can't be read stands as "/", which is
    // never a plain name. SPREAD: a "**", which may hand over any of them.
    auto writtenArgs = [&](size_t i, bool& spread) {
        Args written;
        int depth = 0;
        for (; i < t.size(); ++i) {
            if (op(i, "(") || op(i, "[") || op(i, "{")) ++depth;
            else if (op(i, ")") || op(i, "]") || op(i, "}")) {
                if (depth-- == 0) break;
            } else if (depth == 0 && op(i, "*") && op(i + 1, "*") && (op(i - 1, ",") || op(i - 1, "("))) {
                spread = true;
            } else if (depth == 0 && name(i) && op(i - 1, ",") && op(i + 1, "=")) {
                const bool plain = i + 2 < t.size() && t[i + 2].type == T::String && t[i + 2].plain && (op(i + 3, ",") || op(i + 3, ")"));
                written[t[i].text] = plain ? t[i + 2].text : std::string("/");
            }
        }
        return written;
    };

    for (size_t i = 0; i < t.size(); ++i) {
        // (a text with "__" can name Python's insides to whatever takes a name as text)
        if (t[i].type == T::String && t[i].text.find("__") != std::string::npos)
            add("Uses %s, which can reach files, other programs or Python itself", "__");
        if (t[i].type != T::Name) continue;
        const std::string& n = t[i].text;
        const bool attribute = i > 0 && op(i - 1, ".");
        if (std::any_of(n.begin(), n.end(), [](unsigned char c) { return c >= 0x80; }))
            add("Has names with letters that can look like others: %s", n);
        else if (n.find("__") != std::string::npos || (attribute && n[0] == '_') || kNames.count(n))
            add("Uses %s, which can reach files, other programs or Python itself", n);
        if (n != "run" || imported.count(i) || (i > 0 && is(i - 1, T::Name, "def"))) continue;
        // sf.run("name", ...) or sf.run(doc, "name", ...), with the name written out: anything else can't be read.
        size_t a = i + 2;
        if (name(a) && op(a + 1, ",")) a += 2;
        if (op(i + 1, "(") && a < t.size() && t[a].type == T::String && t[a].plain && (op(a + 1, ",") || op(a + 1, ")"))) {
            bool spread = false;
            const Args written = writtenArgs(a + 1, spread);
            if (spread || !sceneOnly || !sceneOnly(t[a].text, written)) add("Runs the command %s, which can do more than change the scene", t[a].text);
        } else {
            add("Runs a command whose name can't be read here");
        }
    }
    return out;
}

// ---- the request -----------------------------------------------------------

bool providerReady(const AiSettings& s) {
    if (s.provider == AiSettings::Provider::Free || s.endpoint.empty() || s.model.empty()) return false;
    const std::string id = providerId(s);
    if (!policy::aiProviderAllowed(id) || !policy::aiEndpointAllowed(requestUrl(s))) return false;
    const ProviderPreset* p = findProviderPreset(id);
    return !(p && p->needsKey) || oidc::usesSignIn(requestUrl(s)) || !s.resolvedKey().empty();
}

SendTarget target(const AiSettings& s) {
    SendTarget t = brushTarget(s);
    t.what = "your script description and, when you ask for a change, the script shown";
    return t;
}

// A local model's context is small (Ollama's default is 4096 tokens, reply included): the modelling commands only.
const std::set<std::string>& localCommands() {
    static const std::set<std::string> kLocal = {
        "new_sphere", "new_plane", "part_append", "part_list", "part_select", "part_duplicate", "part_delete", "part_rename",
        "part_visibility", "part_mirror_copy", "part_merge_visible", "part_array", "boolean_parts", "transform",
        "center_on_origin", "drop_to_floor", "remesh", "subdivide", "decimate", "close_holes", "mirror_and_weld", "solidify",
        "extract", "deform_smooth", "deform_balloon", "deform_bend", "deform_twist", "deform_taper", "deform_scale",
        "deform_flatten", "noise_apply", "mask_clear", "mask_all", "mask_invert", "mask_blur", "mask_by_facing",
        "mask_by_noise", "show_all", "paint_fill", "paint_gradient", "paint_clear", "mesh_info"};
    return kLocal;
}

std::string systemPrompt(bool compact) {
    std::string p =
        "You write Python scripts for SculptForge, a digital sculpting app. The script runs inside the app against the "
        "open scene, as one undo step, after the artist has read it.\n\n"
        "API:\n"
        "import sculptforge as sf\n"
        "doc = sf.document()          # the open scene\n"
        "sf.run('command_name', param=value)  # one command on it; the name is always written out, never a variable\n"
        "doc.parts                    # [{'name', 'visible', 'triangles'}, ...]\n"
        "doc.active_part              # the index of the Part that commands act on; assign an index or a name\n"
        "doc.vertices, doc.normals, doc.triangles   # the active Part's mesh (NumPy arrays when NumPy is there, else lists)\n"
        "doc.set_mesh(vertices, triangles)          # replace the active Part's mesh\n"
        "print(...)                   # shows in the app's console\n\n"
        "Rules:\n"
        "- Import only sculptforge, math, random, colorsys, itertools and other plain math modules.\n"
        "- No files, network or other programs unless the artist asks for it in words.\n"
        "- No names with double underscores (no if __name__ == '__main__'), no input().\n"
        "- Short and readable, with a comment or two.\n\n"
        "Answer with one or two plain sentences saying what the script does, then the whole script in one ```python block. "
        "When asked for a change, send the whole script again.\n\n"
        "Example (Y is up; a new sphere has radius 1; x,y,z values are text):\n"
        "import sculptforge as sf  # always the first line\n"
        "doc = sf.document()\n"
        "sf.run('part_append', type='sphere', size=0.7, at_origin=True, name='Head')  # a new Part, now the active one\n"
        "sf.run('transform', translate='0,1.5,0')  # moves the active Part\n"
        "sf.run('paint_fill', color='#ff8800')\n"
        "part_append's size is relative to the largest Part. new_sphere and new_plane replace the whole scene: only when "
        "asked to start over.\n\n"
        "Commands:\n";
    const std::set<std::string>& local = localCommands();
    const CommandRegistry builtin; // never the app's: no plugin's or user's names
    for (const Command& c : builtin.all()) {
        if (c.name.rfind("ui_", 0) == 0 || c.name.rfind("plugin_", 0) == 0 || c.name.rfind("pack_", 0) == 0 || c.name == "ai_features")
            continue;
        if (compact && !local.count(c.name)) continue;
        p += c.name + "(";
        for (size_t i = 0; i < c.params.size(); ++i) p += (i ? ", " : "") + c.params[i].name;
        p += ")";
        if (!compact) {
            const size_t stop = std::min(c.description.find(". "), size_t(90));
            p += " - " + c.description.substr(0, stop);
        }
        p += "\n";
    }
    return visible(p); // (a description cut mid-character stays valid UTF-8)
}

std::string requestBody(const AiSettings& s, const std::vector<ChatMessage>& history) {
    const ProviderPreset* preset = findProviderPreset(providerId(s));
    const std::string system = systemPrompt(preset && preset->local);
    Json body = Json::object(), messages = Json::array();
    body.set("model", s.model);
    if (s.provider == AiSettings::Provider::Anthropic) {
        body.set("max_tokens", 8000);
        body.set("system", system);
    } else {
        Json sys = Json::object();
        sys.set("role", "system");
        sys.set("content", system);
        messages.push(sys);
    }
    // Local: the last exchange and the new words (the script on show travels with a change anyway).
    const size_t from = preset && preset->local && history.size() > 3 ? history.size() - 3 : 0;
    for (size_t i = from; i < history.size(); ++i) {
        const ChatMessage& m = history[i];
        Json msg = Json::object();
        msg.set("role", m.role == ChatMessage::Role::User ? "user" : "assistant");
        msg.set("content", m.text);
        messages.push(msg);
    }
    body.set("messages", messages);
    return body.dump();
}

std::string followUp(const std::string& request, const std::string& shown, const std::string& replied) {
    if (shown.empty() || shown == replied) return request;
    return "This is the script as it is now:\n```python\n" + shown + (shown.back() == '\n' ? "" : "\n") + "```\n\n" + request;
}

void addRequest(std::vector<ChatMessage>& history, std::string& replied, std::string& heldWith, const std::string& url,
                const std::string& words, const std::string& shown) {
    if (url != heldWith) history.clear(), replied.clear(); // another address never gets the earlier talk
    heldWith = url;
    history.push_back({ChatMessage::Role::User, followUp(words, shown, replied), words});
}

namespace {
// A small model often leaves the setup lines out: they are added where the artist reads them.
void addSetupLines(std::string& code) {
    const bool usesDoc = code.find("doc.") != std::string::npos && code.find("doc =") == std::string::npos &&
                         code.find("doc=") == std::string::npos;
    const std::string import = "import sculptforge as sf";
    size_t at = code.find(import);
    while (at != std::string::npos && at != 0 && code[at - 1] != '\n') at = code.find(import, at + 1); // a line of its own
    if (at == std::string::npos) {
        if (usesDoc) code = "doc = sf.document()\n" + code;
        if (usesDoc || code.find("sf.") != std::string::npos) code = import + "\n" + code;
        return;
    }
    if (!usesDoc) return;
    size_t end = code.find('\n', at);
    if (end == std::string::npos) code += "\n", end = code.size() - 1;
    code.insert(end + 1, "doc = sf.document()\n");
}
} // namespace

Reply splitReply(const std::string& full) {
    Reply r;
    std::string text = newlines(full);
    // A local reasoning model's thinking is not the script.
    for (size_t a; (a = text.find("<think>")) != std::string::npos;) {
        const size_t b = text.find("</think>", a);
        text.erase(a, b == std::string::npos ? std::string::npos : b + 8 - a);
    }
    r.raw = text;
    const size_t fence = text.find("```");
    const size_t first = fence == std::string::npos ? std::string::npos : text.find('\n', fence);
    if (first == std::string::npos) {
        r.error = "The model sent no script. Try saying it another way.";
        r.summary = visible(trimmed(text.substr(0, 2000)));
        return r;
    }
    size_t end = text.find("\n```", first);
    if (end == std::string::npos) {
        r.error = "The script was cut off before its end.";
        return r;
    }
    if (end - first > kMaxCode) {
        r.error = "The script is too long (over 64 KB).";
        return r;
    }
    r.code = visible(text.substr(first + 1, end - first), &r.hadHidden);
    addSetupLines(r.code);
    const size_t after = text.find('\n', end + 1);
    std::string words = trimmed(text.substr(0, fence));
    if (after != std::string::npos) words += "\n" + trimmed(text.substr(after));
    r.summary = visible(trimmed(words).substr(0, 2000));
    r.ok = true;
    return r;
}

Reply parseReply(const AiSettings& s, long status, const std::string& body) {
    Reply r;
    Json j;
    std::string err;
    const bool parsed = Json::parse(body, j, err);
    if (status < 200 || status >= 300) {
        std::string msg = parsed ? j["error"]["message"].asString() : std::string();
        if (msg.empty()) msg = body.substr(0, 300);
        if (status == 401 || status == 403) msg = "The API key was rejected. " + msg;
        else if (status == 404) msg = "Endpoint or model not found - check the AI settings. " + msg;
        else if (status >= 300 && status < 400) msg = "The server sent a redirect, which isn't followed: use its final address.";
        r.error = "HTTP " + std::to_string(status) + ": " + visible(msg);
        return r;
    }
    if (!parsed) {
        r.error = "Unreadable response from the provider";
        return r;
    }
    std::string text;
    if (s.provider == AiSettings::Provider::Anthropic) {
        if (j["stop_reason"].asString() == "refusal") {
            r.error = "The model declined this request.";
            return r;
        }
        for (const auto& block : j["content"].items())
            if (block["type"].asString() == "text") text += block["text"].asString();
    } else {
        text = j["choices"][0]["message"]["content"].asString();
    }
    return splitReply(text);
}

Reply request(const AiSettings& s, const std::vector<ChatMessage>& history) {
    Reply r;
    if (!aiEnabled()) return (r.error = aiOffError(), r);
    if (!aiRequestAllowed(providerId(s), requestUrl(s), r.error)) return r;
    if (!providerReady(s)) return (r.error = "No AI provider is set up (Preferences > AI)", r);
    if (!checkSendAllowed(s, target(s), r.error)) return r; // nothing sent before Allow
    const std::string body = requestBody(s, history);
    HttpResponse http;
    {
        const NoRedirects direct; // the key and the words go to the address shown, nowhere else
        // A model on a CPU can take minutes to write one script; the window has a Cancel.
        const ProviderPreset* preset = findProviderPreset(providerId(s));
        http = httpPostJson(requestUrl(s), requestHeaders(s), body, preset && preset->local ? 600 : 180);
    }
    if (!http.error.empty()) r.error = "Couldn't reach the AI provider: " + http.error;
    else r = parseReply(s, http.status, http.body);
    // A server may echo the key back in its error: never show or log it.
    if (const std::string key = s.resolvedKey(); key.size() >= 6)
        for (size_t at; (at = r.error.find(key)) != std::string::npos;) r.error.replace(at, key.size(), "[key]");
    return r;
}

// ---- Run and Save ------------------------------------------------------------

bool RunGate::press(const std::string& code, bool warned, bool acked) {
    if (!warned && acked) return pending.clear(), true;
    pending = code;
    return false;
}

bool RunGate::confirm(const std::string& code) {
    if (pending.empty()) return false;
    if (code == pending) return true;
    pending = code;
    return false;
}

std::string cleanName(const std::string& name) {
    std::string n;
    for (char c : name)
        if (std::isalnum(static_cast<unsigned char>(c)) || c == ' ' || c == '-' || c == '_') n += c;
    n.erase(0, n.find_first_not_of(" -_")); // (a leading _ is not listed)
    n = trimmed(n.substr(0, 60));
    if (n.empty()) return "script";
    std::string lower = n;
    for (char& c : lower) c = char(std::tolower(static_cast<unsigned char>(c)));
    const bool port = lower.size() == 4 && (lower.rfind("com", 0) == 0 || lower.rfind("lpt", 0) == 0) && std::isdigit(static_cast<unsigned char>(lower[3]));
    if (port || lower == "con" || lower == "prn" || lower == "aux" || lower == "nul") n += "-script";
    return n;
}

bool save(const std::string& folder, const std::string& name, const std::string& code, std::string& path, std::string& error) {
    const fs::path dir{std::u8string(folder.begin(), folder.end())};
    std::error_code ec;
    if (folder.empty()) return (error = "No Scripts folder", false);
    fs::create_directories(dir, ec);
    const fs::path file = dir / (cleanName(name) + ".py");
    const std::u8string u = file.u8string();
    path.assign(u.begin(), u.end());
    static const std::string kHeader = "# Written by AI (SculptForge script wizard). Read it before you run it.\n";
    const std::string text = code.rfind(kHeader, 0) == 0 ? code : kHeader + code;
    // Created, never replaced (and never through a link someone left there).
#if defined(_WIN32)
    int fd = -1;
    _wsopen_s(&fd, file.c_str(), _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY, _SH_DENYRW, _S_IREAD | _S_IWRITE);
#else
    const int fd = ::open(file.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0644);
#endif
    if (fd < 0) {
        error = fs::exists(file, ec) ? "A script with that name is already there: pick another name" : "Couldn't save " + path;
        return false;
    }
#if defined(_WIN32)
    bool ok = _write(fd, text.data(), unsigned(text.size())) == int(text.size());
    ok = _close(fd) == 0 && ok;
#else
    bool ok = ::write(fd, text.data(), text.size()) == ssize_t(text.size());
    ok = ::close(fd) == 0 && ok;
#endif
    if (!ok) {
        fs::remove(file, ec); // never half a script in the Scripts folder
        error = "Couldn't save " + path;
    }
    return ok;
}

} // namespace sf::ai::wizard
