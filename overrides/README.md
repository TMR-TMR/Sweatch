# Sweatch

**Experimental Android ARM64 virtual-console research project targeting the first-generation Nintendo Switch (Tegra X1 family).**

> v0.4.0 is a development prototype milestone. It adds safe parsing of the NRO0 header; it does not yet load or execute Switch homebrew or retail games.

## v0.4.0 — NRO parser foundation
- Parse the NRO0 header and expose bounded text, read-only and data segment views.
- Read the BSS size.
- Reject malformed headers, invalid lengths, misaligned/out-of-range segments and overlapping segment ranges.
- Add dedicated regression tests.

The parser borrows the input buffer and does not map guest memory, process relocations, bootstrap Horizon OS, or execute the image. NSO/NSP/PFS0/XCI are not supported.

## Existing core
- A partial AArch64 instruction interpreter.
- An isolated partial TTBR0 stage-1 MMU model.
- Memory bus, runtime lifecycle and virtual SoC scaffolding.

The MMU is not yet a complete architectural implementation and should not be treated as a finished guest CPU memory system. Full AArch64 coverage, TLB/ASIDs, exception delivery, process mapping, Horizon services, Tegra/Maxwell GPU, Vulkan, firmware boot, game execution, audio/HID and QNN are future work.

## CPU and NPU
CPU execution and code translation belong in a deterministic interpreter/JIT. The NPU is not a general-purpose code translator. Qualcomm QNN may later accelerate optional image-space tasks such as upscaling or denoising after profiling on supported physical hardware.

## Build
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

Android builds use JDK 17, Android SDK Platform 35, NDK 27.2.12479018 and Gradle 8.9. GitHub Actions produces debug-signed ARM64 development APKs; these are not production-signed releases and require physical-device testing.

No Nintendo firmware, keys, game images or proprietary SDK components are included. Users must supply only materials they are legally entitled to use. Sweatch is independent and is not affiliated with Nintendo.
