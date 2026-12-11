#include "sweatch/bridge/dispatcher.hpp"

#include <iostream>

namespace {
int failures = 0;
void check(bool condition, const char* name) {
    std::cout << (condition ? "[PASS] " : "[FAIL] ") << name << '\n';
    if (!condition) ++failures;
}
}

int main() {
    using namespace sweatch::bridge;
    const Capabilities android_only{
        .android_vulkan = true,
        .android_audio = true,
        .android_input = true,
        .android_saf = true,
        .shared_memory = true,
        .linux_userspace = false,
        .linux_elf_loader = false
    };
    const Dispatcher native(android_only);
    check(native.route(Operation::VulkanRender).domain == Domain::AndroidNative,
          "Vulkan stays on Android native backend");
    check(native.route(Operation::AudioOutput).domain == Domain::AndroidNative,
          "audio stays on Android");
    check(native.route(Operation::ControllerInput).domain == Domain::AndroidNative,
          "controller input stays on Android");
    check(native.route(Operation::AndroidFileAccess).domain == Domain::AndroidNative,
          "user files use Android SAF");
    check(native.route(Operation::SharedMemory).domain == Domain::AndroidNative,
          "shared memory is hosted by Android");
    check(native.route(Operation::AndroidLifecycle).domain == Domain::AndroidNative,
          "Android owns lifecycle");
    check(native.route(Operation::PosixFilesystem).domain == Domain::Unsupported,
          "POSIX is unavailable before Linux rootfs installation");
    check(native.route(Operation::LinuxElfLaunch).domain == Domain::Unsupported,
          "Linux ELF launch is unavailable before Linux rootfs installation");

    const Capabilities hybrid_caps{
        .android_vulkan = true,
        .android_audio = true,
        .android_input = true,
        .android_saf = true,
        .shared_memory = true,
        .linux_userspace = true,
        .linux_elf_loader = false
    };
    const Dispatcher hybrid(hybrid_caps);
    check(hybrid.route(Operation::PosixFilesystem).domain == Domain::LinuxUserspace,
          "POSIX filesystem routes to Linux userspace");
    check(hybrid.route(Operation::LinuxSyscall).domain == Domain::LinuxUserspace,
          "Linux syscall work routes to Linux userspace");
    check(hybrid.route(Operation::LinuxElfLaunch).domain == Domain::Unsupported,
          "ELF launch requires a verified loader");

    const Capabilities full_linux_caps{
        .android_vulkan = true,
        .android_audio = true,
        .android_input = true,
        .android_saf = true,
        .shared_memory = true,
        .linux_userspace = true,
        .linux_elf_loader = true
    };
    const Dispatcher full(full_linux_caps);
    check(full.route(Operation::LinuxElfLaunch).domain == Domain::LinuxUserspace,
          "ELF launch routes only when loader is present");
    check(full.route(Operation::VulkanRender).domain == Domain::AndroidNative,
          "Linux availability never steals the Android Vulkan path");
    check(full.route(Operation::Unknown).domain == Domain::Unsupported,
          "unknown operations fail closed");
    check(to_string(Domain::LinuxUserspace) == "linux-userspace",
          "domain names are stable");

    std::cout << "Failures: " << failures << '\n';
    return failures == 0 ? 0 : 1;
}
