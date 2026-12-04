# Changelog

## [0.3.0] - 2026-12-04
- Add isolated AArch64 TTBR0 stage-1 MMU bring-up for 4 KiB / 39-bit lower VA.
- Add AP, AF, PXN/UXN permission checks and explicit translation faults.
- Add virtual read/write helpers that split accesses at page boundaries.
- Add MMU regression coverage and architecture notes.

## [0.2.0] - 2026-12-04
- Expand the partial AArch64 interpreter instruction subset.
- Add CPU/NPU architecture notes and CI build/release workflows.
