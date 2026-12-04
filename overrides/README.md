# Sweatch

**Experimental Android ARM64 virtual-console research project targeting the first-generation Nintendo Switch (Tegra X1 family).**

> Sweatch 0.3.0 is an early development preview. It is not yet a playable Nintendo Switch emulator.

## v0.3.0 — MMU bring-up preview
- Added an isolated AArch64 stage-1 TTBR0 walker for 4 KiB pages and 39-bit lower virtual addresses.
- Added L1/L2/L3 page-table traversal, AP permissions, Access Flag checks and PXN/UXN checks.
- Added virtual reads and writes that split at page boundaries.
- Added MMU regression coverage and architecture notes.
- Native Release and ASan/UBSan test suites pass locally; CI validates the uploaded source.

The MMU is **not yet connected** to guest instruction fetch or CPU data accesses. TCR_EL1 decoding, TTBR1, TLB/ASIDs, exception delivery, MMIO, JIT, Tegra/Maxwell GPU, Vulkan, firmware boot, game execution, audio/HID and QNN are still future work.

## CPU and NPU
CPU execution and code translation belong in a deterministic interpreter/JIT. The NPU is not a general-purpose code translator. Qualcomm QNN may later accelerate optional image-space tasks such as upscaling or denoising, after profiling on supported physical hardware.

## Build
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

Android builds use JDK 17, Android SDK Platform 35, NDK 27.2.12479018 and Gradle 8.9. GitHub Actions publishes debug-signed ARM64 preview APKs. They are test builds, not production-signed releases.

No Nintendo firmware, keys, game images or proprietary SDK components are included. Users must supply only materials they are legally entitled to use. Sweatch is independent and is not affiliated with Nintendo.
