# Runtime and Nintendo Switch engine sources

## Linux compatibility runtime

Sweatch pins the Android-focused PRoot fork from Termux:

- Upstream: https://github.com/termux/proot
- Pinned revision: `313522956f1b189a231ae26e06b345c323eb8f44`
- License: GPL-2.0
- Purpose: unprivileged Linux rootfs path/identity compatibility via ptrace.

The Android workflow builds PRoot for `arm64-v8a` using the pinned Termux fork and a SHA-256-pinned `libtalloc` source release, then packages the executable as `libproot.so` in the APK's native library directory. Build entry point: `scripts/build-proot-android.sh`.

PRoot is not a VM, does not add kernel features, and does not provide direct Android Vulkan access. It intercepts guest syscalls with ptrace, so syscall-heavy workloads can be slower. Android sandbox/SELinux/seccomp behavior must be validated on the target device.

The app-side Linux Runtime manager checks the ARM64 ELF header and executable bit, checks for a minimally valid AArch64 rootfs, and contains a bounded argv-based smoke-test supervisor. The rootfs installer and on-device PRoot execution test are still pending; CI packaging alone does not prove ptrace works on the target phone.

## Nintendo Switch engine integration

Sweatch uses **Lemon-Project** as the initial Android Switch engine source.

- Upstream: https://github.com/Ghael-V/Lemon-Project
- Pinned revision: `a9e96c26d28068424e07e76743700218553f0d9e`
- License: GPL-3.0-or-later (with inherited yuzu components retaining their original notices/licenses)
- Target: Android ARM64, Vulkan; upstream explicitly targets Adreno and also supports Mali.

This is a pinned source tree only. It is not linked into Sweatch, does not produce a game-running APK, and does not make NSP launch functional.

## Integration order

1. Build and package PRoot ARM64 with its dependency and license notices.
2. Implement signed/versioned rootfs manifest verification, safe extraction, staging and rollback.
3. Run a harmless Linux ARM64 smoke executable under the app sandbox on real hardware.
4. Implement a versioned IPC control plane and shared-memory data plane.
5. Connect Android Vulkan resources through an explicit host-side renderer API; do not assume a Linux process can load Android's Vulkan driver directly.
6. Build Lemon's native core for ARM64 and integrate it through a narrow JNI/backend session API.
7. Route NSP/NCA content through the engine's loader and verify on Adreno hardware.

User-provided games, firmware and keys remain outside the repository and APK. Do not bundle them.
