# Sweatch

**Hybrid Android + Linux ARM64 runtime for Nintendo Switch emulation research.**

Sweatch is an Android-first application with a native Android execution path and a minimal Arch Linux ARM64 userspace for compatible Linux tools and experimental emulator backends.

## Direction

- **Hybrid architecture:** Android remains the host OS; Arch ARM64 runs as an app-private userspace, not a virtual machine.
- **Switch-first:** NeXium is the selected experimental Switch backend candidate; its Android ARM64 target is the first integration path. A Linux ARM64 build remains a separate experiment.
- **GPU-first diagnostics:** Android Vulkan is the baseline. Linux GPU integration is not assumed and must be validated on real hardware.
- **No root:** no kernel replacement, system driver modification or privileged setup.
- **Local-first:** games and keys remain on-device and are selected through Android's Storage Access Framework.

## Current repository status

The current branch contains an early Android Switch research prototype: NRO/NSO/PFS0 inspection, key-file validation, partial AArch64 interpreter/MMU research, a Vulkan physical-device probe and an Android shell. NeXium is pinned as an experimental source submodule under `engine/nexium`; Lemon remains pinned as a fallback/reference under `engine/lemon`. An initial CI build-and-package path for NeXium's Android ARM64 NativeActivity has been added, together with an internal Activity entry point in the manifest and library screen. This is integration scaffolding, not yet a verified APK or a working game-launch flow: the engine build and on-device launch gates are still pending. The first capability-driven Sweatch Bridge routing core is in `core/include/sweatch/bridge`: Android-owned Vulkan/audio/input/SAF operations stay on Android, while POSIX/Linux work is routed to Linux only when the corresponding runtime capabilities are present.

See:
- [Hybrid architecture](docs/ARCHITECTURE-HYBRID.md)
- [NeXium integration plan](docs/NEXIUM-INTEGRATION.md)
- [Linux Runtime roadmap](docs/ROADMAP-LINUX-RUNTIME.md)
- [Bootstrap 0.1 plan](docs/BOOTSTRAP-0.1.md)
- [Architecture decisions](docs/DECISIONS.md)

## Checkout sources

Clone with all pinned engine/runtime sources:

```sh
git clone --recurse-submodules https://github.com/TMR-TMR/Sweatch.git
cd Sweatch
```

If already cloned without submodules:

```sh
git submodule update --init --recursive
```

## Build

- Native core: `cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure`
- Android ARM64 debug APK: `gradle :app:assembleDebug` (requires Android SDK 35, NDK 27.2.12479018 and CMake 3.22.1).

NeXium's native Android library build/package integration is the next gated milestone; the desktop Linux x86-64 binary is not used as an ARM64 Android executable.

No Nintendo firmware, keys, game images or proprietary SDK components are included. Users must supply only materials they are legally entitled to use. Sweatch is independent and is not affiliated with Nintendo.
