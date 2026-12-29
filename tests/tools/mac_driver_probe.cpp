// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// mac_driver_probe DRIVER COMMAND [ARGS...]: runs COMMAND in a process of its own and ends as it ended: its exit code, or the same signal. It excuses
// nothing. It says each time whether this Mac has the graphics driver DRIVER and how COMMAND ended, also when all is well (tools/ci/slowest_tests.py:
// the Mac job's summary). Why: the system's video encoder crashed on two hosted Macs (12-22) right after its own line "IOServiceMatchingfailed for:
// AppleM2ScalerParavirtDriver". It also passes without that driver (12-29), so the cause is open: a crash is red, and the job keeps its report (ci.yml).
#include <IOKit/IOKitLib.h>
#include <spawn.h>
#include <sys/sysctl.h>
#include <sys/wait.h>

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstring>

extern char** environ;

int main(int argc, char** argv) {
    if (argc < 3) return std::fprintf(stderr, "usage: mac_driver_probe DRIVER COMMAND [ARGS...]\n"), 2;
    std::setvbuf(stdout, nullptr, _IONBF, 0); // (its lines before COMMAND's, and none lost when it ends by a signal)
    int isVirtual = 0;
    size_t size = sizeof isVirtual;
    if (sysctlbyname("kern.hv_vmm_present", &isVirtual, &size, nullptr, 0) != 0) isVirtual = 0;
    const io_service_t driver = IOServiceGetMatchingService(MACH_PORT_NULL, IOServiceMatching(argv[1])); // (takes the dictionary over)
    const char* there = driver ? "yes" : "no";
    if (driver) IOObjectRelease(driver);
    std::printf("mac_driver_probe: %s Mac, driver %s: %s\n", isVirtual ? "virtual" : "real", argv[1], there);

    pid_t child = 0;
    if (const int e = posix_spawn(&child, argv[2], nullptr, nullptr, argv + 2, environ)) return std::fprintf(stderr, "%s: %s\n", argv[2], std::strerror(e)), 2;
    int status = 0;
    while (waitpid(child, &status, 0) < 0)
        if (errno != EINTR) return std::perror("waitpid"), 2;
    if (!WIFSIGNALED(status)) {
        const int code = WEXITSTATUS(status);
        if (code == 0) std::printf("mac_driver_probe: result: PASSED, driver %s\n", there);
        else std::printf("mac_driver_probe: result: FAILED, exit code %d, driver %s\n", code, there);
        return code;
    }
    const int sig = WTERMSIG(status);
    std::printf("mac_driver_probe: result: CRASHED by signal %d (%s), driver %s\n", sig, strsignal(sig), there);
    std::signal(sig, SIG_DFL);
    std::raise(sig);
    return 128 + sig;
}
