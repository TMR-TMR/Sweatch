# ADR-005 — AArch64 stage-1 MMU bring-up
**Status:** Accepted, partial implementation in progress.
## Initial scope
- TTBR0 lower virtual-address region only; 39-bit VA and 4 KiB granule.
- Three-level L1/L2/L3 walk with table descriptors, L1/L2 block descriptors and L3 page descriptors.
- Access Flag checks; AP-based EL0/EL1 read/write permissions; PXN/UXN execute restrictions.
- Explicit translation, permission, access-flag and physical-memory faults.
- Virtual reads and writes split at page boundaries.
## Deliberate omissions
This is not a complete ARMv8-A translation regime. TCR_EL1 field decoding, TTBR1, 16/64 KiB granules, ASIDs, TLBs, stage-2 translation, MAIR memory attributes, shareability/cacheability, hardware AF/dirty-bit updates, exception syndrome generation, table-walk caching, and atomic cross-page writes are not implemented. Block descriptor and high-physical-address validation still need expanded architectural tests.
Do not connect this to guest instruction fetch until fault delivery and CPU exception state are designed. The interpreter continues using the flat bus until that integration is correct and tested.