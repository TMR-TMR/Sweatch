# Architecture decisions

## ADR-001 — Hybrid Android host + minimal Linux userspace
**Status:** Accepted

Android remains the host OS. Sweatch provides a native Android backend and an optional Arch Linux ARM64 userspace. Linux is not a VM and shares the Android kernel. The project will not require root.

## ADR-002 — Android Vulkan is the baseline
**Status:** Accepted

Use the Android NDK Vulkan loader for the first hardware-acceleration path. Do not assume that a Linux process inside PRoot can use Android Vulkan. Linux GPU support is a separate experiment and must pass a real-device probe.

## ADR-003 — Android Switch backend first; Linux backend experimental
**Status:** Accepted

Prefer an existing Android ARM64 Switch emulator backend for the first actual game execution. A Linux ARM64 backend is optional and cannot be selected until its binary, graphics, input and lifecycle integration are demonstrated. Existing Sweatch parsers remain import/inspection utilities.

## ADR-004 — Preserve history; migrate source incrementally
**Status:** Accepted

The active project now lives in conventional repository-root paths. Android, native CI and release workflows build from that tree directly. The v0.1.0 source archive remains only as a historical release asset and is not used by current build workflows. Git history is retained; the archive has not been deleted.
