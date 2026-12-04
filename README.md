# Sweatch

**Experimental Android ARM64 virtual-console research project targeting the first-generation Nintendo Switch (Tegra X1 family).**

> v0.3.0 is a development preview, not a playable Nintendo Switch emulator.

## Latest preview — v0.3.0
- Isolated AArch64 stage-1 TTBR0 MMU bring-up for 4 KiB pages and 39-bit lower virtual addresses.
- Three-level L1/L2/L3 translation walk.
- AP permissions, Access Flag, PXN/UXN checks and explicit translation faults.
- Virtual reads/writes split at page boundaries.
- Dedicated MMU regression tests.

The MMU is **not yet connected** to guest instruction fetch or CPU data accesses. TCR decoding, TTBR1, TLB/ASIDs, exception delivery, MMIO, JIT, Tegra/Maxwell GPU, Vulkan, firmware boot, game execution, audio/HID and QNN are future work.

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

Android CI uses JDK 17, Android SDK Platform 35, NDK 27.2.12479018 and Gradle 8.9. Preview APKs are debug-signed and not production-signed.

CPU execution/code translation must remain deterministic in the interpreter/JIT. The NPU is not a general-purpose code translator; Qualcomm QNN may later accelerate optional image-space upscaling or denoising after profiling on supported physical hardware.

No Nintendo firmware, keys, game images or proprietary SDK components are included. Users must supply only materials they are legally entitled to use. Sweatch is independent and is not affiliated with Nintendo.
