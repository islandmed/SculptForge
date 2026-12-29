// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// mac_driver_probe DRIVER KIND COMMAND [ARGS...]: runs COMMAND, unless this is a virtual Mac whose graphics driver DRIVER is gone: then it says so and ends
// with 77 (ctest: skipped). A hosted Mac loses it now and then, and the system's video encoder crashes there (12-22, twice, right after its own line
// "IOServiceMatchingfailed for: AppleM2ScalerParavirtDriver"). It only asks the system's list of drivers and never touches the encoder: a crash of COMMAND
// is COMMAND's own (it takes this process over, so ctest sees its signal). A real Mac has other drivers: there COMMAND always runs.
// Before it skips it lists the virtual Mac's drivers ("Paravirt" in the name). Is one of them of the same KIND, the driver has another name now: red, not
// skipped, or the test would never run again and nobody would see it.
#include <IOKit/IOKitLib.h>
#include <sys/sysctl.h>
#include <unistd.h>

#include <cstdio>
#include <set>
#include <string>

int main(int argc, char** argv) {
    if (argc < 4) return std::fprintf(stderr, "usage: mac_driver_probe DRIVER KIND COMMAND [ARGS...]\n"), 2;
    int isVirtual = 0;
    size_t size = sizeof isVirtual;
    if (sysctlbyname("kern.hv_vmm_present", &isVirtual, &size, nullptr, 0) != 0) isVirtual = 0;
    const io_service_t driver = IOServiceGetMatchingService(MACH_PORT_NULL, IOServiceMatching(argv[1])); // (takes the dictionary over)
    std::printf("mac_driver_probe: %s Mac, %s %s\n", isVirtual ? "virtual" : "real", argv[1], driver ? "is there" : "is not there");
    if (isVirtual && !driver) {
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
        std::string renamed;
        for (const std::string& n : names) {
            std::printf("mac_driver_probe: has %s\n", n.c_str());
            if (n != argv[1] && n.find(argv[2]) != std::string::npos) renamed = n; // (DRIVER itself: listed, but it doesn't answer: gone)
        }
        if (!renamed.empty()) return std::printf("mac_driver_probe: FAIL %s: renamed? there is %s\n", argv[1], renamed.c_str()), 1;
        return std::printf("mac_driver_probe: SKIPPED, the driver is gone (%zu others)\n", names.size()), 77;
    }
    std::fflush(stdout);
    if (driver) IOObjectRelease(driver);
    execv(argv[3], argv + 3);
    std::perror(argv[3]);
    return 2;
}
