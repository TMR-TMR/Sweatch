# Sweatch Hybrid Architecture

## Product direction

Sweatch is an Android-first hybrid game runtime for Nintendo Switch emulation research. It combines:
- a native Android backend for Switch emulators that already target Android ARM64;
- a minimal Arch Linux ARM64 userspace for Linux ARM64 tools and experimental Linux emulator builds;
- one Android shell, game library, settings/profile store, diagnostics and component manager.

Sweatch is an orchestrator/runtime, not a second Android virtual machine and not a promise that Linux automatically improves compatibility or performance.

## Device target

Initial reference device: OPPO Find X9 Ultra, Snapdragon 8 Elite Gen 5 / Adreno 840, Android 17. Hardware and OS facts must be probed at runtime; do not hardcode the reference device as the only supported target.

## Runtime boundaries

### Android host
The Android app owns UI, SAF file access, lifecycle, permissions, storage, controller input, thermal/battery signals and the system Vulkan loader. Native Android emulator backends run as Android processes/libraries and use Android-supported graphics interfaces.

### Arch ARM64 userspace
A minimal Arch ARM64 rootfs is installed under app-private storage (no root, no system partition changes). It contains only the runtime loader, required shared libraries, selected command-line tools and explicitly installed Linux backends. It is not a VM: it shares the Android kernel and device security model.

PRoot may be used for initial userspace path/identity compatibility, but it is not the final performance path and does not provide a GPU device, kernel modules, a new kernel, or transparent Vulkan passthrough. Linux GPU acceleration is a separate capability that must be demonstrated on the target device before it is advertised.

### GPU architecture
The first graphics path is Android Vulkan through the NDK/system loader. A native Vulkan probe records instance/device/API/driver/queue information and distinguishes hardware Vulkan from software implementations.

Turnip/Mesa is an optional backend only when its build, Android/Adreno generation, KGSL access model, Vulkan loader integration and licensing are verified. Sweatch must not replace Android system drivers or write to protected driver locations. Do not assume that copying Turnip libraries into Arch makes Android Vulkan available to Linux processes.

### Switch backend strategy
1. Android ARM64 emulator backend is the first practical Switch execution target.
2. Linux ARM64 emulator backend is experimental and separately gated on a compatible ARM64 build plus proven graphics/input integration.
3. Sweatch's existing NSP/PFS0, NSO, NRO and key-file parsers remain useful import/inspection components. They are not a complete emulator and must not be presented as one.
4. The in-house partial CPU/MMU work is research code, not the default game execution engine. It can be retired or isolated after the new backend works.

Backend selection is per game/profile and reports why a backend is unavailable. Never silently fall back to software rendering.

## Process model

- Android UI process: Kotlin UI and lifecycle.
- Sweatch native core: C++20 diagnostics, storage metadata, parsers and backend interfaces.
- Android emulator backend: isolated process where supported; otherwise a dedicated managed native component.
- Linux runtime process: launched through a controlled runtime manager, with explicit environment, working directory, limits and logs.
- IPC: versioned JSON/protobuf messages over local Binder/AIDL or Unix-domain sockets. No shell command strings assembled from untrusted filenames.

## Storage layout

Use app-private storage for runtime and caches:
- filesDir/runtime/arch-arm64/
- filesDir/runtime/manifests/
- filesDir/engines/<engine-id>/<version>/
- cacheDir/shaders/<gpu-driver-id>/
- filesDir/profiles/
- filesDir/library-index/

User game images and key files remain user-owned documents accessed through Android Storage Access Framework. Persist URI permissions; do not copy large images by default. Keys are never bundled, uploaded, logged or included in crash reports.

## Component distribution and integrity

Every downloadable runtime/engine component has a versioned manifest containing component ID, version, ABI, minimum Android API, dependencies, archive size, SHA-256 and source/license metadata. Verify hashes before extraction; use signed manifests for production. Extract defensively (path traversal, symlinks, size limits and decompression bombs rejected). Updates are atomic: install to a staging directory, validate, then switch the active version. Keep the last known-good component until the new one passes a health check.

## Non-goals

- No root requirement.
- No replacement of Android's kernel or system GPU driver.
- No promise of Linux Vulkan passthrough until proven.
- No bundled Nintendo firmware, prod.keys/title.keys, copyrighted game images or proprietary SDKs.
- No claim that all Switch games work.
