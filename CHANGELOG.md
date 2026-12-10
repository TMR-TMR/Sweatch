# Changelog

## v0.4.0 — NRO parser foundation
- Add a bounds-checked NRO0 parser with borrowed views of text, rodata and data segments.
- Reject invalid magic, truncated headers, invalid declared sizes, misaligned/out-of-bounds segments and overlaps.
- Add a dedicated parser regression test executable and CI target.
- Document the boundary between file parsing and future guest process loading.

## v0.3.0 — AArch64 MMU bring-up preview
- Add a partial TTBR0 stage-1 4 KiB / 39-bit page-table walker.
- Add permission, AF and execute-never checks with regression tests.
- Keep the MMU isolated from CPU fetch/data until architectural integration is verified.
