# Sweatch v0.2.0 development increment

This increment expands the partial AArch64 interpreter with MOVN/MOVZ/MOVK, ADR/ADRP, ADD/SUB immediate with NZCV, B.cond, CBZ/CBNZ, and unsigned-offset scalar LDR/STR (plus sign-extending loads).

It remains a bring-up interpreter, not a complete ARMv8-A CPU. The flat MemoryBus is not an MMU and no Switch firmware/game boot is claimed.

NPU design: optional neural image post-processing only (upscaling, denoising/reconstruction, later possibly frame interpolation). CPU instruction execution, JIT, guest memory, synchronization, GPU command processing and shader compilation remain deterministic CPU/Vulkan responsibilities. QNN/NNAPI provider availability must be probed at runtime; no vendor runtime is a mandatory dependency. See docs/adr/ADR-004-npu-offload.md and docs/rfc/RFC-003-cpu-and-npu-roadmap.md.
