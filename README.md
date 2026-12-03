# Sweatch

**Experimental Android ARM64 virtual-console research project targeting the first-generation Nintendo Switch (Tegra X1 family).**

> Sweatch 0.1.0 is an early development preview: a branded Android shell, first-run file selection, a game-file browser, saved graphics/input preferences, and a small native C++ foundation. It is **not yet a playable Nintendo Switch emulator**.

## Repository publication status

The repository is bootstrapped with this project overview. The complete renamed source tree, app resources, documentation, and CI/release workflow definitions are prepared in the Sweatch v0.1.0 source bundle, but have **not yet been imported into this GitHub repository**. Consequently, no GitHub Actions build or APK release has run from this repository yet.

## Included in the preview source
- Kotlin + Jetpack Compose Android shell with a dark graphite, lime, and cyan visual identity.
- First-launch wizard for firmware, `prod.keys`, and games folder; the same paths can be changed later.
- Persistent Android Storage Access Framework permissions and basic discovery of `.nsp`, `.xci`, `.nro`, and `.nso` files.
- Performance settings UI: thermal target, requested GPU percentage, upscaler profile, LSFG DLL file selection.
- Controller preferences and on-screen controls preview.
- HUD preference UI for future runtime telemetry.
- Native C++20 core, partial AArch64 interpreter, checked guest memory mapping, virtual clock, and runtime lifecycle.

## Actual implementation status

| Feature | Status |
|---|---|
| Android shell, navigation, setup wizard, saved file/folder URIs | Implemented in prepared source |
| Basic game-file discovery | Implemented; does not load or boot games |
| Native C++20 core and host tests | Implemented; tests passed locally |
| AArch64 interpreter | Partial: NOP, HLT, MOVZ X, ADD/SUB immediate, B |
| Firmware install / Switch boot | Not implemented |
| Full ARMv8 CPU, MMU, privileged state, JIT | Not implemented |
| Tegra X1 / Maxwell GPU and Vulkan renderer | Not implemented |
| Audio, system services, commercial game compatibility | Not implemented |
| Actual thermal limiting / GPU clock control | Not connected; Android/OEM/driver permissions vary |
| FSR / NIS image processing | UI profiles only; filters not implemented |
| LSFG DLL frame generation | Not supported on Android; Windows DLL cannot be loaded as an Android module |
| PS / Xbox / generic controller mapping | UI presets only; backend not implemented |
| Live FPS / CPU / GPU / RAM / temperature / power HUD | UI preference only; telemetry source not implemented |
| QNN / NPU acceleration | Not implemented; optional future research |

Settings without a working backend are explicitly documented as preferences or future integration points. They do not change device clocks, generate frames, or display fabricated telemetry.

## Architecture
- Hybrid emulation fidelity.
- Hybrid GPU strategy; Vulkan is a planned Android backend.
- First-generation Nintendo Switch / Tegra X1 only; Switch 2 is out of scope.
- C++20 core, Kotlin/Compose Android shell, `arm64-v8a`.
- QNN is optional research, not a correctness-critical dependency.

## Native build and tests
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Android build
Requirements: JDK 17, Android SDK Platform 35, NDK 27.2.12479018, CMake 3.22.1, and Gradle 8.9-compatible tooling.
```bash
gradle :app:assembleDebug --no-daemon
```

The prepared source bundle includes an Android workflow that builds an ARM64 debug APK and publishes it as a GitHub Actions artifact. Android APK generation and installation have not yet been verified locally or on a physical device.

## Legal
No Nintendo firmware, keys, game images, copyrighted game assets, or proprietary SDK components are included. Users are responsible for supplying only materials they are legally entitled to use. Sweatch is independent and is not affiliated with or endorsed by Nintendo.

## License
Apache-2.0. See `LICENSE`.
