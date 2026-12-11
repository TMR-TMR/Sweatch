# Sweatch

**Hybrid Android + Linux ARM64 runtime for Nintendo Switch emulation research.**

Sweatch is an Android-first application with a native Android execution path and a minimal Arch Linux ARM64 userspace for compatible Linux tools and experimental emulator backends.

## Direction

- **Hybrid architecture:** Android remains the host OS; Arch ARM64 runs as an app-private userspace, not a virtual machine.
- **Switch-first:** Android ARM64 emulator backend first; Linux ARM64 backend is experimental.
- **GPU-first diagnostics:** Android Vulkan is the baseline. Turnip/Linux GPU integration is not assumed and must be validated on real hardware.
- **No root:** no kernel replacement, system driver modification or privileged setup.
- **Local-first:** games and keys remain on-device and are selected through Android's Storage Access Framework.

## Current repository status

The current branch contains an early Android Switch research prototype: NRO/NSO/PFS0 inspection, key-file validation, partial AArch64 interpreter/MMU research, a Vulkan physical-device probe and an Android shell. The pinned Android Switch engine source (Lemon-Project) is tracked as a Git submodule under `engine/lemon`; its native core and Android surface/session bridge are **not yet wired into Sweatch**, so game launch is not functional yet. The first capability-driven Sweatch Bridge routing core is now in `core/include/sweatch/bridge`: Android-owned Vulkan/audio/input/SAF operations stay on Android, while POSIX/Linux work is routed to Linux only when the corresponding runtime capabilities are present. Host CI covers the routing policy; the Linux rootfs, process supervisor, IPC and GPU resource bridge are still future integration work.

The active C++/Kotlin source, Android Gradle project, manifest/resources, CMake project and native tests now live in conventional repository-root paths. Android, native CI and release workflows build directly from the repository root; the historical v0.1.0 source archive is no longer used as a build scaffold. See:
- [Hybrid architecture](docs/ARCHITECTURE-HYBRID.md)
- [Bootstrap 0.1 plan](docs/BOOTSTRAP-0.1.md)
- [Architecture decisions](docs/DECISIONS.md)
- [Source migration notes](docs/SOURCE-MIGRATION.md)

## Checkout engine source

Clone with the pinned Switch engine source:

```sh
git clone --recurse-submodules https://github.com/TMR-TMR/Sweatch.git
cd Sweatch
```

If Sweatch is already cloned without submodules, run `git submodule update --init --recursive`.

## Build

- Native core: `cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure`
- Android ARM64 debug APK: `gradle :app:assembleDebug` (requires Android SDK 35, NDK 27.2.12479018 and CMake 3.22.1).

No Nintendo firmware, keys, game images or proprietary SDK components are included. Users must supply only materials they are legally entitled to use. Sweatch is independent and is not affiliated with Nintendo.

## Experimental Linux Runtime diagnostics

The v0.8.11 prerelease includes staged Android ARM64 checks for native ELF execution, `libtalloc`, and PRoot startup. Device validation is still required; this build does not yet run Nintendo Switch games.
