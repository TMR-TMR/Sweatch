# RFC-003 — CPU bring-up and optional neural post-processing

**Status:** In progress

## Implemented interpreter subset

- MOVN, MOVZ, MOVK (32/64-bit).
- ADR / ADRP.
- ADD/SUB immediate with optional NZCV flags.
- B, B.cond, CBZ, CBNZ.
- Unsigned-offset scalar LDR/STR for byte, halfword, word and doubleword, plus sign-extending byte/halfword/word loads.

## Remaining CPU milestones

- Register arithmetic/logical families, shifts, multiply/divide, bitfield and additional addressing modes.
- Exceptions, exception levels, system registers, barriers, atomics and precise fault metadata.
- MMU/page-table walks, TLB, cache/coherency model and isolated guest address spaces.
- Differential tests, assembler-generated fixtures and fuzzing.
- Correctness-first AArch64 JIT with invalidation, bounded code cache and interpreter fallback.

The current flat MemoryBus is not a Switch MMU and has no device MMIO semantics. Unsupported instructions must fail explicitly, never silently act as NOPs.

## NPU milestones

1. Provider-independent capability interface and runtime probe.
2. Benchmark a licensed image-space model with Qualcomm QNN on supported Snapdragon Android builds.
3. Compare NPU, Vulkan and CPU paths for end-to-end latency, sustained frame pacing, memory, heat and energy.
4. Only then expose optional neural upscaling/denoising. Frame interpolation is deferred until timing and frame history are reliable.

NPU must not participate in guest instruction translation or guest-state execution.
