# V-Console

**Experimental Android virtual-console research project targeting the first-generation Nintendo Switch (Tegra X1 family).**

> `v0.1.0` is an engineering foundation, not a playable Switch emulator. It includes a C++20 core, a deliberately small AArch64 interpreter subset, guest memory mapping, virtual time, a minimal runtime lifecycle, an Android/Kotlin shell, and native tests.

## Source package

The complete source tree and project documentation are packaged in [`V-Console-v0.1.0-source.zip`](V-Console-v0.1.0-source.zip). The package excludes generated build directories and proprietary Nintendo materials.

## Status

| Component | v0.1.0 |
|---|---|
| Android app shell | Source included; APK not yet verified |
| Native C++20 core | Implemented |
| AArch64 interpreter | Partial: NOP, HLT, MOVZ X, ADD/SUB immediate, B |
| Guest memory / virtual clock / runtime | Minimal P0 implementation |
| Switch MMU / privileged CPU state | Not implemented |
| Maxwell GPU / Vulkan | Not implemented |
| Firmware boot / system services | Not implemented |
| Audio / HID | Not implemented |
| JIT / QNN | Not implemented |

## Architecture decisions

- Hybrid fidelity model.
- Hybrid GPU strategy; Vulkan is a planned Android backend.
- First-generation Nintendo Switch / Tegra X1 only. Switch 2 is out of scope.
- C++20 core, Kotlin Android shell, `arm64-v8a` target.
- QNN is an optional future experiment, never a correctness-critical dependency.

See the RFC and ADR documents inside the source archive (`docs/rfc/`, `docs/adr/`).

## Build native core

Requirements: CMake 3.22+ and a C++20 compiler.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Build Android APK

Requirements: JDK 17, Android SDK, Android NDK, CMake 3.22.1 and Android Gradle tooling. Open the extracted project in Android Studio and build the `app` configuration. The APK has not been built or device-tested yet; do not treat this source release as an installable app.

## Legal

No Nintendo firmware, keys, game images, copyrighted assets, or proprietary SDK components are included. Users are responsible for supplying only materials they are legally entitled to use. This project is independent and is not affiliated with or endorsed by Nintendo.

## License

Apache-2.0. See `LICENSE` in the source package.
