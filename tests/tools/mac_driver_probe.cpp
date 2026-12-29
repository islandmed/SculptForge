// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// mac_driver_probe DRIVER KIND COMMAND [ARGS...]: always runs COMMAND, in a process of its own, and passes on how it ended. One end is excused: COMMAND
// crashed (a signal) on a virtual Mac without its graphics driver DRIVER. That is 77, ctest's skipped. (12-22: the system's video encoder crashed on two
// hosted Macs, right after its own line "IOServiceMatchingfailed for: AppleM2ScalerParavirtDriver".) With the driver there, on a real Mac, or with a driver
// of the same KIND under another name, the crash is COMMAND's: this process ends by the same signal, so ctest sees a crash.
// It says every time whether the driver is there and how COMMAND ended, also when all is well (tools/ci/slowest_tests.py: the Mac job's summary). A COMMAND
// that passes WITHOUT the driver doesn't need it: then the driver excuses nothing, and the skip has to go.
#include <IOKit/IOKitLib.h>
#include <spawn.h>
#include <sys/sysctl.h>
#include <sys/wait.h>

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>

extern char** environ;

int main(int argc, char** argv) {
    if (argc < 4) return std::fprintf(stderr, "usage: mac_driver_probe DRIVER KIND COMMAND [ARGS...]\n"), 2;
    std::setvbuf(stdout, nullptr, _IONBF, 0); // (its lines before COMMAND's, and none lost when it ends by a signal)
    int isVirtual = 0;
    size_t size = sizeof isVirtual;
    if (sysctlbyname("kern.hv_vmm_present", &isVirtual, &size, nullptr, 0) != 0) isVirtual = 0;
    const io_service_t driver = IOServiceGetMatchingService(MACH_PORT_NULL, IOServiceMatching(argv[1])); // (takes the dictionary over)
    const char* there = driver ? "yes" : "no";
    std::printf("mac_driver_probe: %s Mac, driver %s: %s\n", isVirtual ? "virtual" : "real", argv[1], there);
    std::string renamed;
    if (isVirtual && !driver) { // the virtual Mac's drivers, by name
        std::set<std::string> names;
        io_iterator_t all = 0;
        if (IORegistryCreateIterator(MACH_PORT_NULL, kIOServicePlane, kIORegistryIterateRecursively, &all) == KERN_SUCCESS) {
            while (const io_object_t o = IOIteratorNext(all)) {
                io_name_t name = {};
                if (IOObjectGetClass(o, name) == KERN_SUCCESS && std::string(name).find("Paravirt") != std::string::npos) names.insert(name);
                IOObjectRelease(o);
            }
            IOObjectRelease(all);
        }
        for (const std::string& n : names) {
            std::printf("mac_driver_probe: has %s\n", n.c_str());
            if (n != argv[1] && n.find(argv[2]) != std::string::npos) renamed = n; // (DRIVER itself: listed, but it doesn't answer: gone)
        }
    }
    if (driver) IOObjectRelease(driver);

    pid_t child = 0;
    if (const int e = posix_spawn(&child, argv[3], nullptr, nullptr, argv + 3, environ)) return std::fprintf(stderr, "%s: %s\n", argv[3], std::strerror(e)), 2;
    int status = 0;
    while (waitpid(child, &status, 0) < 0)
        if (errno != EINTR) return std::perror("waitpid"), 2;
    if (!WIFSIGNALED(status)) {
        const int code = WEXITSTATUS(status);
        if (code != 0) std::printf("mac_driver_probe: result: FAILED, exit code %d, driver %s\n", code, there);
        else if (isVirtual && !driver) std::printf("mac_driver_probe: result: PASSED without the driver: it excuses no crash, take the skip out\n");
        else std::printf("mac_driver_probe: result: PASSED, driver %s\n", there);
        return code == 77 ? 1 : code; // (only a crash is ever skipped)
    }
    const int sig = WTERMSIG(status);
    if (isVirtual && !driver && renamed.empty()) {
        std::printf("mac_driver_probe: result: SKIPPED, crashed by signal %d (%s) without the driver\n", sig, strsignal(sig));
        return 77;
    }
    std::printf("mac_driver_probe: result: CRASHED by signal %d (%s), driver %s%s%s\n", sig, strsignal(sig), there, renamed.empty() ? "" : ", renamed? there is ", renamed.c_str());
    std::signal(sig, SIG_DFL);
    std::raise(sig);
    return 128 + sig;
}
