# NeXium integration in Sweatch

## Decision

NeXium is the selected experimental Switch backend candidate. Keep the existing Lemon source pinned until NeXium passes build, packaging and on-device launch gates; do not remove or overwrite it yet.

Pinned upstream source:
- Repository: https://github.com/nexium-emu/nexium
- Revision: b3cb82e706c9197e1935bae082f35e1aa9d210bf
- License declared by upstream workspace: MIT (retain all third-party notices and each dependency's license).
- Sweatch submodule: `engine/nexium`.

## Important target distinction

The upstream Linux desktop workflow currently builds `nexium-gui` for Linux x86-64. That binary is not a native executable for Sweatch's ARM64 Android device. Running it through Box64/PRoot would add another translation and would not grant Linux direct access to Android's Vulkan driver.

NeXium also has a dedicated `nexium-android` Rust crate. Upstream CI builds it for `aarch64-linux-android` / `arm64-v8a` with `cargo-ndk`; it links the same emulator core crates and provides an Android NativeActivity entry point. This is the first integration target because it uses the device's native ABI and Android platform APIs. It does **not** mean the Linux desktop binary is running inside PRoot.

The longer-term experiment remains:
1. Build/test NeXium's core in its supported Android ARM64 target.
2. Keep Linux ARM64 as a separate experimental backend only if a real ARM64 Linux build can be produced and its process, Vulkan, input and presentation interfaces are proven on-device.
3. Compare the Android-native and Linux-native paths by capability and correctness; route individual services only when the bridge is real and tested.

## Current integration boundary

The NeXium Android crate is an Android NativeActivity (`libnexium_android.so`), not a ready-made JNI library for embedding in Sweatch's existing Kotlin Activity. The first safe milestone is to package it as an internal, non-exported NativeActivity that Sweatch can launch from its own library UI. This proves native build, APK packaging, Android lifecycle and a separate rendering surface without pretending that the emulator core is already embedded in Sweatch's process.

After that works, refactor or wrap the upstream Android entry point behind a narrow engine-session API. Only then should we attempt same-Activity rendering or a Linux process bridge.

## Staged implementation

### N0 — Source pin and reproducible build
- [x] Add NeXium as a pinned source submodule.
- [ ] Build `nexium-android` for ARM64 with the same pinned source revision.
- [ ] Verify all shared-library dependencies and 16 KiB ELF load-segment alignment.
- [ ] Preserve upstream and third-party license notices.

### N1 — Sweatch APK packaging
- [ ] Stage `libnexium_android.so` and required Android runtime libraries under `jni/arm64-v8a`.
- [ ] Declare an internal NativeActivity with an explicit engine entry point.
- [ ] Do not request broad storage access; game and key access remains under Sweatch's SAF policy.
- [ ] Add a feature/health check so builds without the engine cannot launch a missing native library.

### N2 — Engine session and game handoff
- [ ] Define a versioned launch request (content URI, persisted permission, profile, renderer options).
- [ ] Hand off only user-selected content; do not copy huge game images by default.
- [ ] Report boot, running, stopping and failure states back to Sweatch.
- [ ] Keep firmware, keys and game images user-provided and outside the repository/APK.

### N3 — Linux comparison backend
- [ ] Investigate an ARM64 Linux target for NeXium separately from its x86-64 desktop target.
- [ ] Check whether Linux ARM64 can use the Android GPU through a supported explicit bridge; never assume PRoot provides Vulkan passthrough.
- [ ] Compare behavior and compatibility against the Android-native backend using the same homebrew/test content.
- [ ] Retain Linux only for subsystems where the Linux path demonstrably improves correctness or compatibility.

## Acceptance gates

A successful Rust compile is not a successful emulator integration. Each gate needs its own evidence:
1. Rust crate builds for Android ARM64.
2. APK contains the expected ELF shared library and dependencies.
3. Sweatch installs and opens its internal engine Activity without crashing.
4. A harmless homebrew test boots and renders on the reference Adreno device.
5. Input, audio, pause/resume and clean shutdown work.
6. Only after these gates, test user-owned decrypted commercial content.

No Nintendo firmware, keys, game images or copyrighted assets may be committed or bundled.
