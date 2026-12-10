# RFC-004 — MMU, memory attributes, and guest fault model
**Status:** Initial stage-1 walker implemented; integration pending.
## Milestones
1. Establish descriptor parsing and a bounded 4 KiB TTBR0 walker. (Initial code landed.)
2. Add descriptor validity, block alignment, output-address-width, AP, PXN/UXN, AF and cross-page property tests.
3. Model TCR/TTBR registers and legal translation regimes rather than accepting a hand-authored config forever.
4. Add TLB entries keyed by ASID/VMID and explicit invalidation operations; verify stale-translation behavior.
5. Add architectural fault records (fault class, level, access type, VA, walk stage) and CPU exception delivery.
6. Route instruction fetch and data accesses through the MMU only after differential tests pass.
7. Add device-memory attributes and MMIO dispatch; RAM-only translation is not sufficient for Switch SoC emulation.
## Correctness constraints
- Never silently convert translation or permission faults into unmapped bus reads.
- Do not infer guest privilege from Android process privilege.
- Keep translation deterministic and independent of QNN/NPU.
- TLB invalidation and memory ordering must be explicit before JIT integration.
- MemoryBus is host physical-memory backing, not a complete cache-coherent Switch memory system.