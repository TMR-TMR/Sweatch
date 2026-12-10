# Sweatch v0.3.0 — AArch64 MMU bring-up preview

## Changes
- Added an isolated AArch64 stage-1 TTBR0 address translator for 4 KiB pages and a 39-bit lower VA region.
- Added a three-level L1/L2/L3 walk with table, block and page descriptor handling.
- Added Access Flag, AP permission, PXN/UXN checks and explicit translation faults.
- Added virtual read/write helpers that split accesses at page boundaries.
- Added regression tests for translations, permission faults, AF faults, non-TTBR0 addresses and cross-page reads/writes.
- Added ADR-005 and RFC-004.

## Limitations
The MMU is not connected to CPU instruction fetch or data accesses yet. TCR decoding, TTBR1, TLBs, ASIDs, 16/64 KiB granules, complete memory attributes, exception delivery and device MMIO remain future work. This is not a playable Switch emulator.
