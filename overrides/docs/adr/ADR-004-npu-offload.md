# ADR-004 — Optional NPU offload boundary

**Status:** Accepted design; no NPU backend is implemented yet.

The NPU must never be in the correctness path for guest CPU execution, MMU translation, interrupts, GPU command processing, shader compilation, or guest synchronization. Those require exact control flow and deterministic side effects; an NPU is not a general-purpose instruction engine.

Potential optional image-space workloads:
- neural upscaling / super-resolution;
- denoising and reconstruction;
- later, frame interpolation after stable presentation timing exists.

Keep a provider-independent host interface. Probe Qualcomm QNN support at runtime on compatible Snapdragon builds; keep Vulkan/GPU and CPU fallbacks. Do not assume NNAPI exposes every Qualcomm accelerator or that an arbitrary ONNX graph is NPU-compatible. Use bounded queues and deadlines; drop optional inference rather than stalling emulation. Measure end-to-end latency, frame pacing, memory, heat and power against a deterministic reference path. No NPU output may modify guest CPU state. Proprietary runtime binaries and vendor headers are not mandatory dependencies.

Before enabling a model, record its provenance/license, test on physical hardware, validate fallback behavior, and benchmark sustained performance and thermal behavior.
