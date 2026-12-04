# Sweatch

**Experimental Android ARM64 virtual-console research project targeting the first-generation Nintendo Switch (Tegra X1 family).**

 > Current main branch adds bounded PFS0/NSP directory inspection and NSO0 section validation in addition to the v0.4.0 NRO0 parser. It still does not decrypt NCA content, map a guest process, or execute Switch homebrew or retail games.

## Current development — NSP / NSO loading foundations
- Parse NSP's PFS0 directory and safely expose contained file ranges.
- Validate NSO0 headers and Text/RO/Data stored sections, including compression flags, BSS and memory/file overlap.
- Android can inspect user-selected NSP and NSO files; reads are capped at 256 MiB while streaming.
- Android lets users select `prod.keys` and `title.keys` through the system document picker and persist read access to those local files across app restarts. Key contents are not yet parsed or used for decryption.
- These are structural inspection stages only: no NCA decryption, CNMT resolution, ExeFS extraction, NSO decompression, relocation, process launch or game execution. Selecting key files is only a storage/access setup step and does not enable encrypted NSP loading yet.

## v0.4.0 — NRO parser foundation
- Parse the NRO0 header and expose bounded text, read-only and data segment views.
- Read the BSS size.
- Reject malformed headers, invalid lengths, misaligned/out-of-range segments and overlapping segment ranges.
- Add dedicated regression tests.

The parsers borrow the input buffer and do not map guest memory, process relocations, bootstrap Horizon OS, or execute images. XCI is not supported.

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
