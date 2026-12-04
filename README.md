# Sweatch

**Experimental Android ARM64 virtual-console research project targeting the first-generation Nintendo Switch (Tegra X1 family).**

> v0.4.0 is under development. The current milestone adds bounded NRO0 parsing; it does not yet load or execute Switch homebrew or retail games.

## Current development milestone — v0.4.0
- Parse the NRO0 header and expose bounded text, read-only and data segment views.
- Read BSS size.
- Reject invalid magic, truncated headers, invalid declared lengths, misaligned/out-of-range segments and overlapping segments.
- Add dedicated parser regression tests.

The parser borrows the caller's file buffer. It does not map guest memory, process relocations, construct a Horizon OS process or execute the image. NSO/NSP/PFS0/XCI are not supported.

## Existing core
- Partial AArch64 instruction interpreter.
- Partial, isolated TTBR0 stage-1 MMU model.
- Memory bus, runtime lifecycle and virtual SoC scaffolding.

The MMU is not yet a complete architectural implementation and is not connected to all CPU fetch/data accesses. TLB/ASIDs, exception delivery, process mapping, Horizon services, Tegra/Maxwell GPU, Vulkan, firmware boot, game execution, audio/HID and QNN remain future work.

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
