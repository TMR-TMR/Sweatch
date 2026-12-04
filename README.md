# Sweatch

**Experimental Android ARM64 virtual-console research project targeting the first-generation Nintendo Switch (Tegra X1 family).**

> v0.4.0 release candidate: NRO inspection prototype, not a playable Switch emulator.

## v0.4.0 prototype
- Choose a user-supplied NRO file with Android's document picker.
- Validate the NRO0 header and bounded text/rodata/data segments in native C++.
- Display segment sizes and BSS size.
- Select Liquid Glass (default), Material or Sweatch Classic UI. The selected theme persists.

## Emulator core roadmap
- Partial AArch64 interpreter and partial stage-1 TTBR0 MMU bring-up.
- NRO parser is implemented, but NRO relocation, process memory mapping, Horizon OS bootstrap and system services are not.
- Tegra X1/Maxwell GPU, Vulkan, audio, HID, firmware boot and real game execution remain future work.

## Releases
- [Sweatch v0.3.0 — AArch64 MMU bring-up preview](https://github.com/TMR-TMR/Sweatch/releases/tag/v0.3.0)
- [Sweatch v0.2.0 — CPU interpreter expansion preview](https://github.com/TMR-TMR/Sweatch/releases/tag/v0.2.0)
- [Sweatch v0.1.0 — Android shell preview](https://github.com/TMR-TMR/Sweatch/releases/tag/v0.1.0)

## Build native core
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

Android CI uses JDK 17, Android SDK Platform 35, NDK 27.2.12479018 and Gradle 8.9. APKs are debug-signed development builds.

No Nintendo firmware, keys, game images or proprietary SDK components are included. Users must supply only materials they are legally entitled to use. Sweatch is independent and is not affiliated with Nintendo.
