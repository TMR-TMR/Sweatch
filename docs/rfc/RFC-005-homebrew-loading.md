# RFC-005 — Homebrew loading prototype
**Status:** Parser foundation implemented; loading and execution pending.

## Scope
Target a first, legally user-supplied NRO homebrew image. Do not bundle Nintendo firmware, prod.keys, copyrighted games or proprietary SDK components.

## Stages
1. Parse NRO0 header and expose bounded segment views. (Implemented in v0.4.0 source.)
2. Validate module metadata, entry point and optional asset header.
3. Allocate a guest process address space; map text RX, rodata R, data RW and zero-filled BSS.
4. Implement required relocations and a minimal process bootstrap.
5. Deliver CPU exceptions and implement the small, explicitly documented set of Horizon services required by a known open homebrew test.
6. Add a real test ROM/homebrew fixture that is redistributable and verify it on an Android ARM64 device.

## Safety and correctness
- Parsing must not write into guest memory.
- Every segment range is validated before any mapping is committed.
- No execution of arbitrary file bytes during the parser stage.
- Fail closed on unsupported relocations, metadata or services.
- Do not claim compatibility with retail games or general Switch software based on a single homebrew test.
