# Runtime and Nintendo Switch engine sources

## Linux compatibility runtime

Sweatch pins the Android-focused PRoot fork from Termux:

- Upstream: https://github.com/termux/proot
- Pinned revision: `313522956f1b189a231ae26e06b345c323eb8f44`
- License: GPL-2.0
- Purpose: unprivileged Linux rootfs path/identity compatibility via ptrace.

The Android workflow builds PRoot for `arm64-v8a` using the pinned Termux fork and a SHA-256-pinned `libtalloc` source release, then packages the executable as `libproot.so` in the APK's native library directory. Build entry point: `scripts/build-proot-android.sh`.

PRoot is not a VM, does not add kernel features, and does not provide direct Android Vulkan access. It intercepts guest syscalls with ptrace, so syscall-heavy workloads can be slower. Android sandbox/SELinux/seccomp behavior must be validated on the target device.

## Nintendo Switch engines

### NeXium — selected experimental candidate

- Upstream: https://github.com/nexium-emu/nexium
- Pinned revision: `b3cb82e706c9197e1935bae082f35e1aa9d210bf`
- Submodule: `engine/nexium`
- Upstream workspace license: MIT; preserve third-party notices and dependency licenses.
- Android target: `nexium-android`, built for `aarch64-linux-android` / `arm64-v8a` with `cargo-ndk`.
- Linux desktop target currently documented by upstream CI: x86-64.

Important: the desktop Linux binary is not directly executable on the ARM64 Android reference device. The first practical integration target is NeXium's Android ARM64 native crate, which uses the same emulator core crates and an Android NativeActivity entry point. This does not yet embed NeXium into Sweatch's Kotlin Activity and does not run the desktop Linux build under PRoot.

See [NeXium integration plan](../docs/NEXIUM-INTEGRATION.md) for build gates, packaging and the separate Linux ARM64 comparison track.

### Lemon — retained fallback/reference

- Upstream: https://github.com/Ghael-V/Lemon-Project
- Pinned revision: `a9e96c26d28068424e07e76743700218553f0d9e`
- License: GPL-3.0-or-later (with inherited yuzu components retaining their original notices/licenses).
- Target: Android ARM64, Vulkan.

Lemon remains pinned until NeXium passes reproducible build and on-device launch gates. Neither source tree is currently a functional game-launch backend in Sweatch.

## Integration principles

1. Keep the Android UI, SAF permissions, app lifecycle and game library owned by Sweatch.
2. Build the emulator core for the actual host ABI; do not run x86-64 Linux binaries on ARM64 through an extra translation layer as the default path.
3. Treat Linux ARM64 as a separate backend experiment. PRoot does not supply a kernel, GPU device or transparent Vulkan passthrough.
4. Use a versioned engine-session API for launch, status, input, surface and shutdown.
5. Keep firmware, keys and game images user-provided and outside the repository/APK.
