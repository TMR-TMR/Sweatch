# ADR-006 — NRO image parsing boundary
**Status:** Accepted for prototype milestone v0.4.0

## Decision
Add a bounded, allocation-free NRO0 header parser that returns views of the text, read-only and data segments plus the BSS size. The parser must reject malformed magic, truncated headers, invalid declared lengths, misaligned segments, out-of-range segments and overlapping segment ranges.

## Explicit non-goals
This is not an NSO/NSP/PFS0/XCI parser, does not resolve NRO relocations, does not construct a Horizon OS process, does not map guest pages, and does not execute homebrew. Segment views borrow the caller's input buffer; callers must keep that buffer alive.

## Rationale
A file-format boundary with strict bounds checking is a prerequisite for a safe loader. Parsing and process creation are separate milestones so malformed files cannot partially mutate guest memory.

## Follow-up
1. Add NRO asset-header and module metadata validation.
2. Implement checked segment mapping and BSS zero-fill into a guest address space.
3. Add relocation support and entry-point validation.
4. Introduce a minimal homebrew process bootstrap only after syscall and exception contracts exist.
