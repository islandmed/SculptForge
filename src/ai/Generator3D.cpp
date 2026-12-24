// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/Generator3D.h"

#include "io/GltfIO.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

#if !defined(_WIN32)
#include <sys/wait.h>
#endif

namespace sf::ai {

namespace {

std::string shellQuote(const std::string& s) {
#if defined(_WIN32)
    std::string out = "\"";
    for (char c : s) {
        if (c == '"') out += "\\\"";
        else out += c;
    }
    return out + "\"";
#else
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') out += "'\\''";
        else out += c;
    }
    return out + "'";
#endif
}

void replaceAll(std::string& s, const std::string& from, const std::string& to) {
    for (size_t pos = s.find(from); pos != std::string::npos; pos = s.find(from, pos + to.size()))
        s.replace(pos, from.size(), to);
}

// The last `lines` lines of the command's stderr, as written to `path`.
std::string tailOf(const std::filesystem::path& path, size_t lines) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    std::vector<std::string> all;
    for (std::string line; std::getline(f, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (all.size() > 4000) all.erase(all.begin()); // (a chatty model: only the end matters)
        all.push_back(line.substr(0, 500));
    }
    while (!all.empty() && all.back().empty()) all.pop_back();
    if (all.size() > lines) all.erase(all.begin(), all.end() - long(lines));
    std::string out;
    for (const std::string& l : all) out += l + "\n";
    return out;
}

// What a person can act on from the tail: its last non-empty line (a traceback's first line only says "Traceback").
std::string reasonFrom(const std::string& tail) {
    std::istringstream in(tail);
    std::string last;
    for (std::string line; std::getline(in, line);)
        if (line.find_first_not_of(" \t") != std::string::npos) last = line;
    std::string clean;
    for (char c : last.substr(0, 200)) clean += (unsigned char)c < 32 ? ' ' : c;
    return clean;
}

} // namespace

std::string generatorExitText(int status) {
#if defined(_WIN32)
    return "exited with code " + std::to_string(status);
#else
    if (status == -1) return "could not be started";
    if (WIFSIGNALED(status)) return "was stopped by signal " + std::to_string(WTERMSIG(status));
    if (WIFEXITED(status)) {
        const int code = WEXITSTATUS(status);
        // (the shell reports a child that died on a signal as 128 + the signal)
        if (code > 128 && code < 128 + 65)
            return "exited with code " + std::to_string(code) + " (stopped by signal " + std::to_string(code - 128) + ")";
        return "exited with code " + std::to_string(code);
    }
    return "ended with status " + std::to_string(status);
#endif
}

std::string defaultGeneratorCommand(const std::string& cliPath) {
#if defined(_WIN32)
    return shellQuote(cliPath) +
           " --set input={input} --set output={output} -c \"image_inflate path=$input subdivisions=2; export_glb "
           "path=$output\"";
#else
    return shellQuote(cliPath) +
           " --set input={input} --set output={output} -c 'image_inflate path=$input subdivisions=2; export_glb "
           "path=$output'";
#endif
}

std::string expandGeneratorCommand(const std::string& commandTemplate, const std::string& input,
                                   const std::string& output) {
    std::string cmd = commandTemplate;
    replaceAll(cmd, "{input}", shellQuote(input));
    replaceAll(cmd, "{output}", shellQuote(output));
    return cmd;
}

GeneratorResult runGenerator(const std::string& commandTemplate, const std::string& imagePath,
                             const std::string& outputPath) {
    GeneratorResult r;
    if (commandTemplate.find("{input}") == std::string::npos || commandTemplate.find("{output}") == std::string::npos) {
        r.error = "The generator command must contain {input} and {output}";
        return r;
    }
    const std::filesystem::path out(std::u8string(outputPath.begin(), outputPath.end()));
    std::error_code ec;
    std::filesystem::remove(out, ec);
    std::string cmd = expandGeneratorCommand(commandTemplate, imagePath, outputPath);
    // stderr goes to a file next to the output, so the log can say why a command failed (same shell, same std::system).
    const std::string errPath = outputPath + ".err";
    const std::filesystem::path errFile(std::u8string(errPath.begin(), errPath.end()));
    std::filesystem::remove(errFile, ec);
#if defined(_WIN32)
    // cmd.exe strips one level of outer quotes. No ( ) group around the command: an unquoted ")" in the user's command (or a
    // path like "Program Files (x86)") would end it early; so the redirect covers the last command of a chain.
    cmd = "\"" + cmd + " 2>" + shellQuote(errPath) + "\"";
#else
    cmd = "{ " + cmd + "\n} 2>" + shellQuote(errPath);
#endif
#ifdef SF_IOS
    const int status = -1; // (iPadOS runs no other programs: std::system is unavailable there)
    r.error = "Local generator commands can't run on the iPad";
    return r;
#else
    const int status = std::system(cmd.c_str());
#endif
    const std::string tail = tailOf(errFile, 20);
    std::filesystem::remove(errFile, ec);
    if (!tail.empty()) std::fprintf(stderr, "Generate 3D: your generator wrote this to stderr (last lines):\n%s", tail.c_str());
    const bool wrote = std::filesystem::exists(out, ec) && std::filesystem::file_size(out, ec) > 0;
    if (status != 0) {
        const std::string what = "Your generator " + generatorExitText(status);
        std::fprintf(stderr, "Generate 3D: %s\n", what.c_str());
        if (wrote) { // a script that fails at the very end (a cleanup, a closing message) still made its mesh
            Mesh probe;
            std::string loadError;
            if (loadGltf(outputPath, probe, loadError) && probe.triangleCount() > 0) {
                r.ok = true;
                r.outputPath = outputPath;
                r.note = what + " but wrote a mesh; it was imported.";
                return r;
            }
        }
        const std::string reason = reasonFrom(tail);
        r.error = what + (reason.empty() ? std::string() : ": " + reason);
        return r;
    }
    if (!wrote) {
        r.error = "The generator finished but did not write " + outputPath;
        return r;
    }
    r.ok = true;
    r.outputPath = outputPath;
    return r;
}

} // namespace sf::ai
