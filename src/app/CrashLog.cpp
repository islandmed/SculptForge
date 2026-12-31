// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/CrashLog.h"
#include "app/UserData.h"

#include <SDL3/SDL.h>

#include <atomic>
#include <chrono>
#include <thread>
#include <cctype>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <exception>
#include <filesystem>
#include <fstream>
#include <string_view>
#include <mutex>
#include <vector>
#include <algorithm>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <io.h>
#else
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#if defined(__linux__)
#include <sys/prctl.h>
#endif
#if defined(__linux__) && !defined(__ANDROID__)
#include <elf.h>
#include <link.h>
#include <pthread.h>
#define SF_HAVE_STALL_STACK 1
#endif
// (Android: bionic declares backtrace() from API 33 only; we build for 28)
#if __has_include(<execinfo.h>) && (!defined(__ANDROID__) || __ANDROID_API__ >= 33)
#include <execinfo.h>
#define SF_HAVE_BACKTRACE 1
#endif
#endif

namespace sf::crashlog {

namespace {

constexpr const char* kClosed = kClosedLine;
constexpr size_t kMaxBytes = 8u << 20; // a runaway log stops growing here (crash notes are still written)

std::mutex g_mutex;
FILE* g_file = nullptr;
int g_fd = -1; // the same file, for the crash handlers (which can't take locks or allocate)
std::string g_path, g_previous;
bool g_previousCrashed = false;
bool g_previousNoNote = false; // ... and it left no crash note: ended from outside
size_t g_bytes = 0;
SDL_LogOutputFunction g_sdlDefault = nullptr;
void* g_sdlDefaultData = nullptr;
// The last command, as a C string the crash handlers can read without allocating.
char g_last[256] = "(none yet)";
std::string g_lastLogged; // action(): the last one written
std::atomic<bool> g_crashing{false};
// Busy: how many commands hold the window, since when (steady clock ms; 0 = none), and which log session the watcher belongs to.
std::atomic<int> g_busyDepth{0};
std::atomic<long long> g_busySince{0};
std::atomic<unsigned> g_watchGeneration{0};

long long steadyMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
// The frame loop's heartbeat (beat()): steady-clock ms of the last turn of the loop, 0 until the first. A gap with no command holding
// the window is a hang: the stall watcher says so and asks the main thread for its stack (SIGUSR2).
std::atomic<long long> g_beat{0};
std::atomic<bool> g_open{false}; // a log is open and stop() has not run: leaving through exit() now is not a normal end
char g_buildId[80] = "";         // the program's GNU build id (symbolizes an AppImage's stripped backtrace), set in start()
char g_exePath[260] = "";
std::string g_vitalsPath;        // sculptforge-vitals.txt: rewritten every few seconds, removed by a normal end
#if defined(SF_HAVE_STALL_STACK)
pthread_t g_mainThread{};
#endif
// What a crash note says about the machine, as C strings the handlers read without allocating (setGraphics, start).
char g_graphics[200] = "";
unsigned long long g_ramMb = 0;
long g_pageSize = 4096; // the memory page size, read once in start() (sysconf is not async-signal-safe)

std::filesystem::path fsPath(const std::string& utf8) {
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(utf8.data()), utf8.size()));
}

std::string timeStamp() {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", &tm);
    return buf;
}

void writeLocked(const std::string& line) {
    if (!g_file || (g_bytes > kMaxBytes && line.rfind("CRASH", 0) != 0)) return;
    const std::string text = timeStamp() + "  " + line + "\n";
    std::fwrite(text.data(), 1, text.size(), g_file);
    std::fflush(g_file);
    g_bytes += text.size();
}

// --- Crash handlers: async-signal-safe writes of fixed text to g_fd ---

void rawWrite(const char* s) {
    if (g_fd < 0 || !s) return;
#if defined(_WIN32)
    _write(g_fd, s, unsigned(std::strlen(s)));
#else
    size_t n = std::strlen(s);
    while (n > 0) {
        const ssize_t w = ::write(g_fd, s, n);
        if (w <= 0) break;
        s += w;
        n -= size_t(w);
    }
#endif
}

[[maybe_unused]] void rawWriteNumber(unsigned long long v, int base) {
    char buf[24];
    int i = sizeof buf - 1;
    buf[i] = 0;
    do {
        buf[--i] = "0123456789abcdef"[v % unsigned(base)];
        v /= unsigned(base);
    } while (v && i > 0);
    if (base == 16) rawWrite("0x");
    rawWrite(buf + i);
}

// The resident memory of this process in MB (-1: not known here). Only read()s on a /proc file: safe in a signal handler.
long long residentMb() {
#if defined(__linux__)
    const int fd = ::open("/proc/self/statm", O_RDONLY);
    if (fd < 0) return -1;
    char buf[96];
    const ssize_t n = ::read(fd, buf, sizeof buf - 1);
    ::close(fd);
    if (n <= 0) return -1;
    buf[n] = 0;
    const char* c = buf;
    while (*c && *c != ' ') ++c; // size, then resident (pages)
    while (*c == ' ') ++c;
    unsigned long long pages = 0;
    for (; *c >= '0' && *c <= '9'; ++c) pages = pages * 10 + unsigned(*c - '0');
    return g_pageSize > 0 ? (long long)(pages * (unsigned long long)g_pageSize >> 20) : -1;
#else
    return -1;
#endif
}

void crashHeader(const char* what, const char* detail = nullptr) {
    rawWrite("\nCRASH: SculptForge " SCULPTFORGE_VERSION " crashed: ");
    rawWrite(what);
    rawWrite(detail);
    rawWrite("\nCRASH: last thing done: ");
    rawWrite(g_last);
    rawWrite("\n");
    if (g_buildId[0]) {
        rawWrite("CRASH: build id: ");
        rawWrite(g_buildId);
        rawWrite(" (");
        rawWrite(g_exePath);
        rawWrite(")\n");
    }
    // What a person needs first, in one line, then the same as fields (the recovery card reads those): which graphics card,
    // how much memory was in use, and what the app was doing.
    const long long mb = residentMb();
    if (g_graphics[0]) {
        rawWrite("CRASH: graphics: ");
        rawWrite(g_graphics);
        rawWrite("\n");
    }
    if (mb >= 0) {
        rawWrite("CRASH: memory: ");
        rawWriteNumber((unsigned long long)mb, 10);
        rawWrite(" MB in use of ");
        rawWriteNumber(g_ramMb, 10);
        rawWrite(" MB\n");
    }
    rawWrite("CRASH: summary: SculptForge " SCULPTFORGE_VERSION " stopped (");
    rawWrite(what);
    rawWrite(detail);
    rawWrite(") after \"");
    rawWrite(g_last);
    rawWrite("\"");
    if (g_graphics[0]) {
        rawWrite("; graphics ");
        rawWrite(g_graphics);
    }
    if (mb >= 0) {
        rawWrite("; memory ");
        rawWriteNumber((unsigned long long)mb, 10);
        rawWrite(" of ");
        rawWriteNumber(g_ramMb, 10);
        rawWrite(" MB");
    }
    rawWrite("\n");
}

#if !defined(_WIN32)
void onSignal(int sig, siginfo_t* info, void*) {
    if (!g_crashing.exchange(true)) {
        const char* name = sig == SIGSEGV ? "segmentation fault (SIGSEGV)"
                           : sig == SIGABRT ? "aborted (SIGABRT)"
                           : sig == SIGFPE  ? "arithmetic error (SIGFPE)"
                           : sig == SIGILL  ? "illegal instruction (SIGILL)"
                           : sig == SIGBUS  ? "bus error (SIGBUS)"
                           : sig == SIGHUP  ? "ended by the terminal or session closing (SIGHUP)"
                           : sig == SIGQUIT ? "ended by SIGQUIT"
                           : sig == SIGSYS  ? "blocked system call (SIGSYS)"
                           : sig == SIGXCPU ? "ran past its CPU limit (SIGXCPU)"
                                            : "signal";
        crashHeader(name);
        if (info) { // where it hit, or who sent it: what the signal's own fields say
            rawWrite("CRASH: signal ");
            rawWriteNumber((unsigned long long)sig, 10);
            rawWrite(", code ");
            rawWriteNumber((unsigned long long)(info->si_code < 0 ? -info->si_code : info->si_code), 10);
            rawWrite(info->si_code <= 0 ? " (sent by a process, pid " : " (from the program, address "); // (0: a plain kill)
            if (info->si_code <= 0) rawWriteNumber((unsigned long long)info->si_pid, 10);
            else rawWriteNumber(reinterpret_cast<unsigned long long>(info->si_addr), 16);
            rawWrite(")\n");
        }
#if defined(SF_HAVE_BACKTRACE)
        // (the thread that crashed, by name: a worker's stack reads differently from the frame loop's)
#if defined(__linux__)
        char tname[32] = {};
        if (prctl(PR_GET_NAME, reinterpret_cast<unsigned long>(tname), 0, 0, 0) == 0 && tname[0]) {
            rawWrite("CRASH: thread: ");
            rawWrite(tname);
            rawWrite("\n");
        }
#endif
        void* frames[64];
        const int n = backtrace(frames, 64);
        rawWrite("CRASH: stack:\n");
        if (g_fd >= 0) backtrace_symbols_fd(frames, n, g_fd);
#endif
    }
    std::signal(sig, SIG_DFL); // the system's own handling (core dump, crash reporter) follows
    std::raise(sig);
}
#else
LPTOP_LEVEL_EXCEPTION_FILTER g_previousFilter = nullptr;

LONG WINAPI onException(EXCEPTION_POINTERS* info) {
    // An uncaught C++ exception (MSVC's code 0xE06D7363): the C runtime's own filter, which this one replaced,
    // turns it into std::terminate, where onTerminate writes the exception's text. Hand it on.
    constexpr DWORD kCppException = 0xE06D7363;
    if (info && info->ExceptionRecord && info->ExceptionRecord->ExceptionCode == kCppException && g_previousFilter)
        return g_previousFilter(info);
    if (!g_crashing.exchange(true)) {
        crashHeader("unhandled exception");
        const EXCEPTION_RECORD* r = info ? info->ExceptionRecord : nullptr;
        if (r) {
            rawWrite("CRASH: code ");
            rawWriteNumber(r->ExceptionCode, 16);
            rawWrite(" at ");
            rawWriteNumber(reinterpret_cast<uintptr_t>(r->ExceptionAddress), 16);
            HMODULE module = nullptr;
            if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                   reinterpret_cast<LPCWSTR>(r->ExceptionAddress), &module) && module) {
                char name[MAX_PATH] = {};
                GetModuleFileNameA(module, name, MAX_PATH);
                const char* base = std::strrchr(name, '\\');
                rawWrite(" (");
                rawWrite(base ? base + 1 : name);
                rawWrite(" + ");
                rawWriteNumber(reinterpret_cast<uintptr_t>(r->ExceptionAddress) - reinterpret_cast<uintptr_t>(module), 16);
                rawWrite(")");
            }
            rawWrite("\n");
        }
    }
    return EXCEPTION_CONTINUE_SEARCH; // Windows' own crash handling follows
}

void onAbortSignal(int) {
    if (!g_crashing.exchange(true)) crashHeader("aborted (abort() or a failed check)");
    std::signal(SIGABRT, SIG_DFL);
    std::raise(SIGABRT);
}
#endif

void onTerminate() {
    if (!g_crashing.exchange(true)) {
        const char* what = "uncaught exception";
        try {
            if (std::exception_ptr e = std::current_exception()) std::rethrow_exception(e);
        } catch (const std::exception& e) {
            crashHeader("uncaught exception: ", e.what());
            what = nullptr;
        } catch (...) {
        }
        if (what) crashHeader(what);
    }
    std::abort();
}

// A process that ends through exit() while the log is open (stop() not run) left no crash and no closing line before this: a
// library calling exit() on a lost display connection or a protocol error, or code that quits from a worker thread. Says so, with
// who called it.
void onExit() {
    if (!g_open.load() || g_crashing.load()) return;
    g_crashing.store(true);
    crashHeader("left through exit() before closing normally");
#if defined(SF_HAVE_BACKTRACE)
    void* frames[64];
    const int n = backtrace(frames, 64);
    rawWrite("CRASH: stack:\n");
    if (g_fd >= 0) backtrace_symbols_fd(frames, n, g_fd);
#endif
}

#if defined(SF_HAVE_STALL_STACK)
// SIGUSR2, sent by the stall watcher to the main thread: its stack as it is now, while the window is not drawing.
void onStallSignal(int) {
    if (g_fd < 0) return;
    rawWrite("STALL: the main thread is at:\n");
#if defined(SF_HAVE_BACKTRACE)
    void* frames[48];
    const int n = backtrace(frames, 48);
    backtrace_symbols_fd(frames, n, g_fd);
#endif
}

int findBuildId(struct dl_phdr_info* info, size_t, void*) {
    for (int i = 0; i < info->dlpi_phnum; ++i) {
        const ElfW(Phdr)& ph = info->dlpi_phdr[i];
        if (ph.p_type != PT_NOTE) continue;
        const char* p = reinterpret_cast<const char*>(info->dlpi_addr + ph.p_vaddr);
        const char* end = p + ph.p_memsz;
        while (p + sizeof(ElfW(Nhdr)) <= end) {
            const auto* nh = reinterpret_cast<const ElfW(Nhdr)*>(p);
            const char* name = p + sizeof(*nh);
            const char* desc = name + ((nh->n_namesz + 3) & ~3u);
            if (nh->n_type == NT_GNU_BUILD_ID && nh->n_namesz == 4 && std::memcmp(name, "GNU", 4) == 0) {
                size_t k = 0;
                for (ElfW(Word) b = 0; b < nh->n_descsz && k + 2 < sizeof g_buildId; ++b) {
                    g_buildId[k++] = "0123456789abcdef"[(unsigned char)desc[b] >> 4];
                    g_buildId[k++] = "0123456789abcdef"[(unsigned char)desc[b] & 15];
                }
                g_buildId[k] = 0;
                return 1;
            }
            p = desc + ((nh->n_descsz + 3) & ~3u);
        }
    }
    return 1; // (the first object is the program: stop there)
}
#endif

// What the process is using now, for sculptforge-vitals.txt (read by the next start when this one ends without closing).
std::string vitalsText(long long beatGapMs) {
    std::string s = timeStamp() + "  last command: ";
    {
        std::lock_guard lock(g_mutex);
        s += g_last;
    }
    s += "\n";
    const long long mb = residentMb();
    if (mb >= 0) s += "memory in use: " + std::to_string(mb) + " MB of " + std::to_string(g_ramMb) + " MB\n";
#if defined(__linux__)
    {
        std::ifstream in("/proc/meminfo");
        std::string line;
        while (std::getline(in, line))
            if (line.rfind("MemAvailable:", 0) == 0) s += "free memory: " + line.substr(13) + "\n";
    }
#endif
    s += "frame loop: " + (g_beat.load() == 0 ? std::string("not started") : std::to_string(beatGapMs / 1000.0).substr(0, 4) + " s since the last frame") + "\n";
    s += std::string("a command holds the window: ") + (g_busyDepth.load() > 0 ? "yes" : "no") + "\n";
    return s;
}

void SDLCALL onSdlLog(void*, int category, SDL_LogPriority priority, const char* message) {
    if (g_sdlDefault) g_sdlDefault(g_sdlDefaultData, category, priority, message);
    static const char* const names[] = {"", "trace", "verbose", "debug", "info", "warning", "error", "critical"};
    const int p = int(priority);
    std::lock_guard lock(g_mutex);
    writeLocked(p >= 5 && p <= 7 ? std::string(names[p]) + ": " + (message ? message : "") : (message ? message : ""));
}

} // namespace

void start(const std::string& folder) {
    std::unique_lock lock(g_mutex);
    if (g_file) return;
    g_previousCrashed = false; // (the warm UI test server starts a log for every script)
    g_lastLogged.clear();
    std::string dir = folder;
    if (dir.empty()) {
        dir = userDataDir();
    }
    if (dir.empty()) return;
    if (dir.back() != '/' && dir.back() != '\\') dir += '/';
    g_path = dir + "sculptforge.log";
    g_previous = dir + "sculptforge-previous.log";

    std::error_code ec;
    std::filesystem::create_directories(fsPath(dir), ec);
    // The last session's log: kept beside, and a crash if it didn't end with the closing line.
    if (std::filesystem::exists(fsPath(g_path), ec)) {
        std::ifstream in(fsPath(g_path), std::ios::binary);
        std::string text((std::istreambuf_iterator<char>(in)), {});
        in.close();
        g_previousCrashed = text.find(kClosed) == std::string::npos;
        g_previousNoNote = g_previousCrashed && text.find("CRASH:") == std::string::npos;
        std::filesystem::remove(fsPath(g_previous), ec);
        std::filesystem::rename(fsPath(g_path), fsPath(g_previous), ec);
    }
#if defined(_WIN32)
    g_file = _wfopen(fsPath(g_path).c_str(), L"wb");
    if (g_file) g_fd = _fileno(g_file);
#else
    g_file = std::fopen(g_path.c_str(), "wb");
    if (g_file) g_fd = fileno(g_file);
#endif
    if (!g_file) {
        g_path.clear();
        return;
    }
    g_ramMb = (unsigned long long)std::max(0, SDL_GetSystemRAM());
    // The vitals file of a session that ended without closing: what it was using in its last seconds (a Force Quit, the
    // out-of-memory killer and a lost power leave no note, so this is the evidence). Kept in the log, then replaced.
    g_vitalsPath = dir + "sculptforge-vitals.txt";
    std::string lastVitals;
    {
        std::ifstream vin(fsPath(g_vitalsPath), std::ios::binary);
        lastVitals.assign((std::istreambuf_iterator<char>(vin)), {});
    }
    g_open.store(true);
    g_beat.store(0);
#if defined(SF_HAVE_STALL_STACK)
    g_mainThread = pthread_self();
    g_buildId[0] = 0;
    dl_iterate_phdr(findBuildId, nullptr);
    if (const ssize_t n = ::readlink("/proc/self/exe", g_exePath, sizeof g_exePath - 1); n > 0) g_exePath[n] = 0;
#endif
    // The stall watcher: a command that holds the window for more than 10 s is written to the log (then at 30 s, 60 s, 2 min,
    // doubling), and so is the window answering again. It reads nothing the UI thread owns.
    const unsigned generation = ++g_watchGeneration;
    std::thread([generation] {
        long long next = 10000;
        bool said = false;
        const long long stallFirst = [] { // (tests: SF_STALL_SECONDS=1)
            const char* e = std::getenv("SF_STALL_SECONDS");
            return e && std::atof(e) > 0 ? (long long)(std::atof(e) * 1000.0) : 15000LL;
        }();
        long long vitalsAt = 0, stallBeat = 0, stallNext = stallFirst;
        while (g_watchGeneration.load() == generation) {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            if (g_watchGeneration.load() != generation) return;
            // The frame loop has not turned for a while and no command holds the window: a hang. Said once at 15 s and again
            // at 60 s, with the main thread's stack (Linux), so a window that never answered and was then force-quit leaves
            // what it was waiting in.
            if (const long long beat = g_beat.load(); beat != 0) {
                if (beat != stallBeat) stallBeat = beat, stallNext = stallFirst;
                const long long gap = steadyMs() - beat;
                if (g_busyDepth.load() == 0 && gap >= stallNext) {
                    note("STALL: the window has not drawn for " + std::to_string(gap / 1000) + " s and no command holds it");
#if defined(SF_HAVE_STALL_STACK)
                    pthread_kill(g_mainThread, SIGUSR2);
#endif
                    stallNext = stallNext < stallFirst * 4 ? stallFirst * 4 : stallNext * 2;
                }
            }
            if (!g_vitalsPath.empty() && steadyMs() - vitalsAt >= 10000) {
                vitalsAt = steadyMs();
                const long long b = g_beat.load();
                std::ofstream out(fsPath(g_vitalsPath), std::ios::binary | std::ios::trunc);
                out << vitalsText(b ? vitalsAt - b : 0);
            }
            const long long since = g_busySince.load();
            if (since == 0) {
                if (said) note("The window is answering again");
                said = false;
                next = 10000;
                continue;
            }
            const long long ms = steadyMs() - since;
            if (ms < next) continue;
            std::string what;
            {
                std::lock_guard lock(g_mutex);
                what = g_last;
            }
            note("The window is held by \"" + what + "\": still running after " + std::to_string(ms / 1000) + " s");
            said = true;
            next = next < 30000 ? 30000 : next * 2;
        }
    }).detach();
#if defined(__linux__)
    g_pageSize = ::sysconf(_SC_PAGESIZE);
#endif
    writeLocked(std::string("SculptForge ") + SCULPTFORGE_VERSION + " on " + SDL_GetPlatform() + ", " +
                std::to_string(SDL_GetNumLogicalCPUCores()) + " CPU threads, " + std::to_string(SDL_GetSystemRAM()) +
                " MB RAM, SDL " + std::to_string(SDL_MAJOR_VERSION) + "." + std::to_string(SDL_MINOR_VERSION) + "." +
                std::to_string(SDL_MICRO_VERSION) + " (linked " + std::to_string(SDL_VERSIONNUM_MAJOR(SDL_GetVersion())) +
                "." + std::to_string(SDL_VERSIONNUM_MINOR(SDL_GetVersion())) + "." +
                std::to_string(SDL_VERSIONNUM_MICRO(SDL_GetVersion())) + ")");
    if (g_previousCrashed && !lastVitals.empty() && g_previousNoNote)
        writeLocked("What the last session was doing in its final seconds (sculptforge-vitals.txt):\n" + lastVitals);
    if (g_buildId[0]) writeLocked(std::string("Build id ") + g_buildId + " (" + g_exePath + ")");
    if (g_previousCrashed)
        writeLocked("The last session did not close normally: its log, with the last command it ran, is " + g_previous +
                    (g_previousNoNote ? " (it left no crash note: something ended it from outside, such as Force Quit, the system's"
                                        " out-of-memory killer, a window that did not answer being closed, or a power loss)"
                                      : std::string()));

    lock.unlock(); // SDL calls onSdlLog with its own lock held, which then takes ours: never SDL's log functions while ours is held.
    SDL_GetLogOutputFunction(&g_sdlDefault, &g_sdlDefaultData);
    SDL_SetLogOutputFunction(onSdlLog, nullptr);
    std::set_terminate(onTerminate);
    static bool exitHooked = false;
    if (!exitHooked) {
        exitHooked = true;
        std::atexit(onExit);
    }
#if defined(_WIN32)
    g_previousFilter = SetUnhandledExceptionFilter(onException);
    ULONG guarantee = 64 * 1024; // room for the note after a stack overflow
    SetThreadStackGuarantee(&guarantee);
    std::signal(SIGABRT, onAbortSignal);
#if defined(_MSC_VER)
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT); // our note instead of a dialog box
#endif
#else
    // On a stack of their own, so a stack overflow can still write its note.
    static std::vector<char> altStack(std::max<size_t>(64 * 1024, size_t(SIGSTKSZ)));
    stack_t ss{};
    ss.ss_sp = altStack.data();
    ss.ss_size = altStack.size();
    sigaltstack(&ss, nullptr);
    struct sigaction sa{};
    sa.sa_sigaction = onSignal;
    sa.sa_flags = SA_ONSTACK | SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    // The signals that end a process without a core dump, the way the app once vanished (11-13: no note at all).
    for (int sig : {SIGSEGV, SIGABRT, SIGFPE, SIGILL, SIGBUS, SIGHUP, SIGQUIT, SIGSYS, SIGXCPU}) sigaction(sig, &sa, nullptr);
#if defined(SF_HAVE_STALL_STACK)
    struct sigaction stall{};
    stall.sa_handler = onStallSignal;
    stall.sa_flags = SA_RESTART;
    sigemptyset(&stall.sa_mask);
    sigaction(SIGUSR2, &stall, nullptr);
#endif
    std::signal(SIGPIPE, SIG_IGN); // a closed socket or pipe is a failed write (every writer checks), never the app's death
#if defined(SF_HAVE_BACKTRACE)
    void* warm[1];
    backtrace(warm, 1); // loads the unwinder now: the first call allocates, which a crash handler must not
#endif
#endif
}

void note(const std::string& line) {
    std::lock_guard lock(g_mutex);
    writeLocked(line);
}

void action(const std::string& what) {
    std::lock_guard lock(g_mutex);
    // Commands that run on every slider step would bury the rest: a repeat of the last one isn't written again.
    std::snprintf(g_last, sizeof g_last, "%s", what.c_str());
    if (what == g_lastLogged) return;
    g_lastLogged = what;
    writeLocked(what);
}

void quietSystemCrashDialog() {
#if defined(_WIN32)
    SetErrorMode(SetErrorMode(0) | SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
#elif defined(__linux__)
    // No core dump either: systemd-coredump would store one and the desktop would pop a crash notice per test run.
    prctl(PR_SET_DUMPABLE, 0, 0, 0, 0);
#endif
}

Busy::Busy() {
    if (g_busyDepth.fetch_add(1) == 0) g_busySince.store(steadyMs());
}

Busy::~Busy() {
    if (g_busyDepth.fetch_sub(1) == 1) g_busySince.store(0);
}

void beat() { g_beat.store(steadyMs()); }

void stop() {
    ++g_watchGeneration; // (the stall watcher ends)
    g_open.store(false);
    // First, and before our lock (start()): once SDL has its own back no line is on its way to the file. One logged from here on goes to SDL's only.
    SDL_LogOutputFunction now = nullptr;
    void* data = nullptr;
    SDL_GetLogOutputFunction(&now, &data);
    if (now == onSdlLog) SDL_SetLogOutputFunction(g_sdlDefault, g_sdlDefaultData);
    std::lock_guard lock(g_mutex);
    if (!g_file) return;
    if (!g_vitalsPath.empty()) {
        std::error_code ec;
        std::filesystem::remove(fsPath(g_vitalsPath), ec); // (a normal end leaves no vitals: the next start knows)
    }
    writeLocked(kClosed);
    std::fclose(g_file);
    g_file = nullptr;
    g_fd = -1;
}

void setGraphics(const std::string& renderer, const std::string& version) {
    std::lock_guard lock(g_mutex);
    std::snprintf(g_graphics, sizeof g_graphics, "%s%s%s", renderer.c_str(), version.empty() ? "" : ", OpenGL ", version.c_str());
}

std::string path() {
    std::lock_guard lock(g_mutex);
    return g_path;
}

std::string folderUrl() {
    std::string p = path();
    if (p.empty()) return {};
    for (char& c : p)
        if (c == '\\') c = '/';
    p.erase(p.find_last_of('/') + 1);
    std::string url = p.rfind('/', 0) == 0 ? "file://" : "file:///";
    const char* hex = "0123456789ABCDEF";
    for (unsigned char c : p) {
        if (std::isalnum(c) || std::strchr("/:-_.~", c)) url += char(c);
        else url += {'%', hex[c >> 4], hex[c & 15]};
    }
    return url;
}

std::string previousPath() {
    std::lock_guard lock(g_mutex);
    return g_previous;
}

bool previousCrashed() {
    std::lock_guard lock(g_mutex);
    return g_previousCrashed;
}

namespace {

std::string readFile(const std::string& path) {
    std::ifstream in(fsPath(path), std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), {});
}

} // namespace

const PreviousSession& previousSession() {
    static PreviousSession cached;
    static bool read = false;
    std::lock_guard lock(g_mutex); // (read and parsed once, under the lock: a second caller never sees it half filled)
    if (!read) {
        if (!g_previous.empty()) cached = parsePreviousLog(readFile(g_previous));
        read = true;
    }
    return cached;
}

std::string previousTail(int lines) {
    std::string path;
    {
        std::lock_guard lock(g_mutex);
        path = g_previous;
    }
    if (path.empty()) return {};
    std::string text = readFile(path);
    size_t keep = text.size(), n = 0;
    while (keep > 0 && n <= size_t(std::max(1, lines)))
        if (text[--keep] == '\n') ++n;
    if (n > size_t(std::max(1, lines))) text.erase(0, keep + 1);
    return text;
}

} // namespace sf::crashlog
