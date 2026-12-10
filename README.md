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

The current branch contains an early Android Switch research prototype: NRO/NSO/PFS0 inspection, key-file validation, partial AArch64 interpreter/MMU research, and an Android shell. It is not yet a playable Switch emulator.

The active C++/Kotlin source, CMake project and native tests have been copied from `overrides/` into conventional repository-root paths. CI now overlays those migrated root sources onto the archived Gradle/Android project scaffold. The archive is retained temporarily as a build scaffold; removing that final dependency is the next migration task. See:
- [Hybrid architecture](docs/ARCHITECTURE-HYBRID.md)
- [Bootstrap 0.1 plan](docs/BOOTSTRAP-0.1.md)
- [Architecture decisions](docs/DECISIONS.md)

## Build

See the existing GitHub Actions workflows for the current reproducible build process. Do not treat old release APKs as proof of the new hybrid runtime.

No Nintendo firmware, keys, game images or proprietary SDK components are included. Users must supply only materials they are legally entitled to use. Sweatch is independent and is not affiliated with Nintendo.
