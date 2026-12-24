// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The script console (the classic "script window", backtick key): every command
// the app runs is echoed as a script line with its result, and the input line
// runs script statements (see core/Script.h) with Tab completion and history.
#pragma once

#include "app/UiLayout.h"
#include "core/Commands.h"
#include "core/Script.h"

#include <imgui.h>

#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace sf {

class App;

class Console {
public:
    enum class Kind { Command, Result, Error, Status, Info };

    // A command ran (from any source): "> name args" then its result.
    void echo(const std::string& statement, const CommandResult& result, const std::string& source = {});
    void print(Kind kind, const std::string& text);
    // Status messages that didn't come from a command appear dim.
    void watchStatus(const std::string& status);
    void seenStatus(const std::string& status) { lastStatus_ = status; } // already shown as a command result
    void clear();
    // The log as plain text, one line per row as it is drawn (errors and warnings included); the selected rows only, or all.
    std::string logText(bool selectionOnly) const;
    void copyLog(App& app, bool selectionOnly); // to the clipboard, with a status line
    bool hasSelection() const { return selA_ >= 0; }
    // The commands run this session, one per line, ready to paste back in (a macro recorder).
    std::string sessionScript() const;

    void focusInput();
    void prefill(const std::string& text);
    void runLine(App& app, const std::string& line);
    void runFile(App& app, const std::string& path); // a .py file runs as Python (app/Python.h)
    // Python mode (app/Python.h): the input line runs Python instead of script statements.
    bool pythonMode() const { return pythonMode_; }
    void setPythonMode(App& app, bool on);
    void queueScriptFile(std::string path); // from the file dialog thread

    void loadHistory(const std::string& path);
    void draw(App& app, const CanvasRect& rect);
    void update(App& app); // every frame: statements held behind a command on a worker go on once it's done

private:
    struct Line {
        Kind kind;
        std::string text;
        std::string source;
    };
    void runStatements(App& app, std::vector<ScriptStatement> statements, size_t from, bool file);
    void addHistory(const std::string& line);
    void runPythonLine(App& app, const std::string& line);
    void completePython(App& app, ImGuiInputTextCallbackData* data);
    void complete(App& app, ImGuiInputTextCallbackData* data);
    void printHelp(App& app, const std::string& topic);
    static int inputCallback(ImGuiInputTextCallbackData* data);

    struct Resume {
        std::vector<ScriptStatement> statements;
        size_t next = 0;
        bool file = false; // a script file (its errors name the line)
    };
    std::optional<Resume> resume_; // the rest of a line or file, waiting on a command running on a worker
    std::vector<Line> lines_;
    static std::string lineText(const Line& l);
    bool selecting_ = false; // a drag over the log rows is in progress
    int selA_ = -1, selB_ = -1; // the selected log rows (anchor, other end; either order); -1: none
    std::vector<std::string> session_;
    std::vector<std::string> history_;
    std::string historyPath_;
    int historyPos_ = -1; // -1: editing a new line
    std::string lastStatus_;
    std::string lastEcho_;     // coalesces a slider that runs the same command every frame
    double lastEchoTime_ = -1.0;
    size_t lastEchoLine_ = 0;
    char input_[1024] = "";
    bool focusInput_ = false;
    bool bringToFront_ = false; // when opened: above any floating window that covers the strip
    int focusFrame_ = -100;     // the backtick that opened the console arrives as text too: ignore it
    bool cursorToEnd_ = false;
    bool scrollToBottom_ = false;
    std::string lastTab_; // the input when Tab was last pressed (a second Tab lists candidates)
    std::string pendingText_; // replaces the input on the next frame (prefill)
    bool hasPendingText_ = false;
    App* app_ = nullptr; // for the input callback
    bool closeRequested_ = false; // backtick typed into the input
    bool pythonMode_ = false;
    bool pythonMore_ = false;
    bool startupChecked_ = false; // Run at start-up scripts were looked for // a Python block is open: the next line continues it ("..." prompt)
    std::mutex pendingMutex_;
    std::vector<std::string> pendingFiles_;
};

} // namespace sf
