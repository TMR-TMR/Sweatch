# Nintendo Switch engine integration

Sweatch uses **Lemon-Project** as the initial Android Switch engine source.

- Upstream: https://github.com/Ghael-V/Lemon-Project
- Pinned revision: `a9e96c26d28068424e07e76743700218553f0d9e`
- License: GPL-3.0-or-later (with inherited yuzu components retaining their original notices/licenses)
- Target: Android ARM64, Vulkan; upstream explicitly targets Adreno and also supports Mali.
- Why this engine: it is an Android-first Switch 1 emulator with a maintained Android/NDK build, unlike desktop-only candidates.

## Current integration status

This commit adds the engine source as a pinned Git submodule. **It does not yet link the engine into Sweatch, produce a game-running APK, or make NSP launch functional.** The current Sweatch NSP code remains a PFS0 container inspector.

## Required integration work

1. Build the upstream native core for `arm64-v8a` with its Android CMake configuration and NDK.
2. Keep Sweatch's Kotlin/Compose UI and SAF file picker; adapt the selected document URI to the engine's content/file abstraction without copying large NSP files into a byte array.
3. Add a narrow JNI session API for initialize, install/open NSP, attach/detach Android `Surface`, pause/resume, controller input, and shutdown. Do not copy the upstream application wholesale or duplicate its UI.
4. Route title/update/DLC NCA handling through the engine's own loader and content provider. Preserve the existing parser as a diagnostic/test utility, not as the game runtime.
5. Keep user-supplied keys and firmware outside the repository and APK. Never bundle game content, keys, or firmware.
6. Add native CI for the pinned engine, then an Android ARM64 build. Verify on a real Adreno device before claiming game compatibility.

## Build note

The upstream Android project is under `engine/lemon/src/android`. Its documented toolchain currently uses Android SDK 36, NDK `28.2.13676358`, JDK 17, and an ARM64-only native build. The upstream Gradle app is a separate application; Sweatch must integrate the native core/JNI layer rather than include a second launcher application.

## License and notices

Lemon is GPL-3.0-or-later and includes code inherited from Eden/yuzu with their own copyright and license notices. Any distributed Sweatch build that links this engine must comply with the applicable GPL terms and preserve upstream notices and corresponding source. Review all third-party licenses before publishing binaries.
