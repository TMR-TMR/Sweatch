#pragma once

#include <cstdint>
#include <string_view>

namespace sweatch::bridge {

// A routing decision is deliberately separate from execution. The dispatcher
// never pretends that a Linux feature exists just because a rootfs is present.
enum class Domain : std::uint8_t {
    AndroidNative,
    LinuxUserspace,
    Unsupported
};

enum class Operation : std::uint8_t {
    VulkanRender,
    AudioOutput,
    ControllerInput,
    AndroidFileAccess,
    PosixFilesystem,
    LinuxElfLaunch,
    LinuxSyscall,
    SharedMemory,
    AndroidLifecycle,
    Unknown
};

struct Capabilities {
    bool android_vulkan{false};
    bool android_audio{false};
    bool android_input{false};
    bool android_saf{false};
    bool shared_memory{false};
    bool linux_userspace{false};
    bool linux_elf_loader{false};
};

struct Decision {
    Domain domain{Domain::Unsupported};
    const char* reason{"operation is not supported"};
    constexpr explicit operator bool() const noexcept {
        return domain != Domain::Unsupported;
    }
};

class Dispatcher final {
public:
    explicit constexpr Dispatcher(Capabilities capabilities) noexcept
        : capabilities_(capabilities) {}

    [[nodiscard]] constexpr Decision route(Operation operation) const noexcept {
        switch (operation) {
        case Operation::VulkanRender:
            return capabilities_.android_vulkan
                ? Decision{Domain::AndroidNative, "render through Android Vulkan"}
                : Decision{Domain::Unsupported, "Android Vulkan is unavailable"};
        case Operation::AudioOutput:
            return capabilities_.android_audio
                ? Decision{Domain::AndroidNative, "audio is owned by Android"}
                : Decision{Domain::Unsupported, "Android audio is unavailable"};
        case Operation::ControllerInput:
            return capabilities_.android_input
                ? Decision{Domain::AndroidNative, "input is owned by Android"}
                : Decision{Domain::Unsupported, "Android input is unavailable"};
        case Operation::AndroidFileAccess:
            return capabilities_.android_saf
                ? Decision{Domain::AndroidNative, "use Android Storage Access Framework"}
                : Decision{Domain::Unsupported, "Android document access is unavailable"};
        case Operation::PosixFilesystem:
        case Operation::LinuxSyscall:
            return capabilities_.linux_userspace
                ? Decision{Domain::LinuxUserspace, "execute inside the Linux userspace"}
                : Decision{Domain::Unsupported, "Linux userspace is not installed"};
        case Operation::LinuxElfLaunch:
            if (!capabilities_.linux_userspace)
                return {Domain::Unsupported, "Linux userspace is not installed"};
            return capabilities_.linux_elf_loader
                ? Decision{Domain::LinuxUserspace, "launch through the Linux ELF loader"}
                : Decision{Domain::Unsupported, "Linux ELF loader is not available"};
        case Operation::SharedMemory:
            return capabilities_.shared_memory
                ? Decision{Domain::AndroidNative, "use the Android shared-memory bridge"}
                : Decision{Domain::Unsupported, "shared-memory transport is unavailable"};
        case Operation::AndroidLifecycle:
            return {Domain::AndroidNative, "Android owns process and activity lifecycle"};
        case Operation::Unknown:
            return {Domain::Unsupported, "unknown operation"};
        }
        return {Domain::Unsupported, "unhandled operation"};
    }

    [[nodiscard]] constexpr const Capabilities& capabilities() const noexcept {
        return capabilities_;
    }

private:
    Capabilities capabilities_;
};

[[nodiscard]] constexpr std::string_view to_string(Domain domain) noexcept {
    switch (domain) {
    case Domain::AndroidNative: return "android-native";
    case Domain::LinuxUserspace: return "linux-userspace";
    case Domain::Unsupported: return "unsupported";
    }
    return "unsupported";
}

} // namespace sweatch::bridge
