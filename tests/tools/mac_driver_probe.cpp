// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// mac_driver_probe DRIVER COMMAND [ARGS...]: runs COMMAND, unless this is a virtual Mac whose graphics driver DRIVER is gone: then it says so and ends with
// 77 (ctest: skipped). A hosted Mac loses it now and then, and the system's video encoder crashes there (12-22, twice, right after its own line
// "IOServiceMatchingfailed for: AppleM2ScalerParavirtDriver"). It only asks the system's list of drivers and never touches the encoder: a crash of COMMAND
// is COMMAND's own (it takes this process over, so ctest sees its signal). A real Mac has other drivers: there COMMAND always runs.
#include <IOKit/IOKitLib.h>
#include <sys/sysctl.h>
#include <unistd.h>

#include <cstdio>

int main(int argc, char** argv) {
    if (argc < 3) return std::fprintf(stderr, "usage: mac_driver_probe DRIVER COMMAND [ARGS...]\n"), 2;
    int isVirtual = 0;
    size_t size = sizeof isVirtual;
    if (sysctlbyname("kern.hv_vmm_present", &isVirtual, &size, nullptr, 0) != 0) isVirtual = 0;
    const io_service_t driver = IOServiceGetMatchingService(MACH_PORT_NULL, IOServiceMatching(argv[1])); // (takes the dictionary over)
    const bool gone = isVirtual && !driver;
    std::printf("mac_driver_probe: %s Mac, %s %s%s\n", isVirtual ? "virtual" : "real", argv[1], driver ? "is there" : "is not there", gone ? ": SKIPPED" : "");
    std::fflush(stdout);
    if (driver) IOObjectRelease(driver);
    if (gone) return 77;
    execv(argv[2], argv + 2);
    std::perror(argv[2]);
    return 2;
}
