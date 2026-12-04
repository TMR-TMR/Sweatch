# Sweatch

**Experimental Android ARM64 virtual-console research project targeting the first-generation Nintendo Switch (Tegra X1 family).**

> Sweatch 0.2.0 is an early development preview: a branded Android shell, first-run file selection, a game-file browser, saved graphics/input preferences, and a small native C++ foundation. It is **not yet a playable Nintendo Switch emulator**.

![Sweatch concept art](assets/branding/sweatch-concept-art.jpg)

*Concept art only — not an actual app screenshot and not a claim that the pictured gameplay or performance features are implemented.*

## Repository and release

- Complete source tree, native core, Android project, docs, launcher resources and workflow definitions: [Sweatch v0.1.0 source archive](releases/Sweatch-v0.1.0-source.tar.gz).
- Branding: [App icon](assets/branding/sweatch-app-icon.png) · [Concept image](assets/branding/sweatch-concept-art.jpg).
- GitHub Actions runs native CI and builds an Android ARM64 debug APK on pushes. The v0.2.0 prerelease workflow packages the expanded source tree, APK, and checksums after the Android build succeeds.
- The APK is not yet verified on a physical Android device.

## Included in the preview source
- Kotlin + Jetpack Compose Android shell with a dark graphite, lime, and cyan visual identity.
- First-launch wizard for firmware, `prod.keys`, and games folder; the same paths can be changed later.
- Persistent Android Storage Access Framework permissions and basic discovery of `.nsp`, `.xci`, `.nro`, and `.nso` files.
- Performance settings UI: thermal target, requested GPU percentage, upscaler profile, LSFG DLL file selection.
- Controller preferences and on-screen controls preview.
- HUD preference UI for future runtime telemetry.
- Native C++20 core, expanded partial AArch64 interpreter (MOVN/MOVZ/MOVK, ADR/ADRP, ADD/SUB immediate + NZCV, B.cond, CBZ/CBNZ, scalar LDR/STR), checked guest memory mapping, virtual clock, and runtime lifecycle.

## Actual implementation status

| Feature | Status |
|---|---|
| Android shell, navigation, setup wizard, saved file/folder URIs | Implemented in source |
| Basic game-file discovery | Implemented; does not load or boot games |
| Native C++20 core and host tests | Implemented; tests passed locally |
| AArch64 interpreter | Partial: NOP/HLT, MOVN/MOVZ/MOVK, ADR/ADRP, ADD/SUB immediate + NZCV, B/B.cond, CBZ/CBNZ, scalar LDR/STR |
| Firmware install / Switch boot | Not implemented |
| Full ARMv8 CPU, MMU, privileged state, JIT | Not implemented |
| Tegra X1 / Maxwell GPU and Vulkan renderer | Not implemented |
| Audio, system services, commercial game compatibility | Not implemented |
| Actual thermal limiting / GPU clock control | Not connected; Android/OEM/driver permissions vary |
| FSR / NIS image processing | UI profiles only; filters not implemented |
| LSFG DLL frame generation | Not supported on Android; Windows DLL cannot be loaded as an Android module |
| PS / Xbox / generic controller mapping | UI presets only; backend not implemented |
| Live FPS / CPU / GPU / RAM / temperature / power HUD | UI preference only; telemetry source not implemented |
| QNN / NPU acceleration | Not implemented; designed only for optional image-space inference |

Settings without a working backend are explicitly documented as preferences or future integration points. They do not change device clocks, generate frames, or display fabricated telemetry.

## CPU and NPU development

CI applies the tracked `overrides/` source tree over the original v0.1.0 bootstrap archive. This increment expands the interpreter and adds regression tests. The NPU is not a general-purpose code translator: guest CPU translation belongs in a deterministic interpreter/JIT. Qualcomm QNN may later accelerate optional image upscaling or denoising after real-device benchmarking. See [CPU/NPU notes](overrides/CPU-NPU-DEVELOPMENT.md), [ADR-004](overrides/docs/adr/ADR-004-npu-offload.md), and [RFC-003](overrides/docs/rfc/RFC-003-cpu-and-npu-roadmap.md).

## Architecture
- Hybrid emulation fidelity.
- Hybrid GPU strategy; Vulkan is a planned Android backend.
- First-generation Nintendo Switch / Tegra X1 only; Switch 2 is out of scope.
- C++20 core, Kotlin/Compose Android shell, `arm64-v8a`.
- QNN is optional research, not a correctness-critical dependency; no NPU runtime is currently integrated. The NPU is reserved for optional image-space inference, never guest CPU instruction execution.

## CPU and NPU development

The tracked `overrides/` tree is applied over the initial v0.1.0 source snapshot by CI. It expands the partial AArch64 interpreter and adds tests plus the NPU design boundary. See [CPU/NPU development notes](overrides/CPU-NPU-DEVELOPMENT.md), [ADR-004](overrides/docs/adr/ADR-004-npu-offload.md), and [RFC-003](overrides/docs/rfc/RFC-003-cpu-and-npu-roadmap.md).

The NPU is not a general-purpose code translator. CPU instruction translation belongs in a deterministic interpreter/JIT; QNN may later accelerate optional upscaling or denoising after real-device benchmarking.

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

The GitHub Android workflow extracts the source archive, builds an ARM64 debug APK, and uploads it as an artifact. The release workflow publishes a prerelease only after a successful Android build.

## Legal
No Nintendo firmware, keys, game images, copyrighted game assets, or proprietary SDK components are included. Users are responsible for supplying only materials they are legally entitled to use. Sweatch is independent and is not affiliated with or endorsed by Nintendo.

## License
Apache-2.0. See `LICENSE` inside the source archive.
