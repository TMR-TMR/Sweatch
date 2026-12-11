# Sweatch Linux Runtime Roadmap

## Current milestone — v0.9.0: Linux userspace entry

Verified on the reference Android device:
- PRoot preflight succeeds.
- The guest /usr/bin/env executes.
- The ARM64 Linux dynamic loader resolves.
- /usr/bin/uname -m returns aarch64.
- The smoke test exits with status 0.

This proves basic execution inside the ARM64 Linux userspace. It does not prove complete distro functionality, GPU access, or Switch game compatibility.

## Next implementation sequence

### L1 — Interactive shell and process lifecycle
- [ ] Launch a persistent interactive shell (PTY where supported).
- [ ] Stream stdout/stderr without blocking the UI.
- [ ] Support stdin, Ctrl+C, graceful termination and process cleanup.
- [ ] Survive activity recreation and report orphaned sessions.

### L2 — Rootfs health and execution environment
- [ ] Verify required directories, loader, libc and core utilities.
- [ ] Standardize HOME, TMPDIR, PATH, LANG and working directory.
- [ ] Create and validate /tmp with safe permissions.
- [ ] Add smoke tests for sh, env, uname, id, pwd, ls and shared-library loading.

### L3 — Package manager and bootstrap reliability
- [ ] Verify rootfs release metadata and archive SHA-256 before extraction.
- [ ] Make installation transactional with rollback.
- [ ] Implement mirror selection/fallback and retry policy.
- [ ] Show real download/extraction progress and actionable errors.
- [ ] Validate package database and install/update a small test package.

### L4 — Android filesystem integration
- [ ] Add explicit, user-approved SAF document/tree access.
- [ ] Bind selected directories into Linux at controlled mount points.
- [ ] Keep private rootfs and app data isolated.
- [ ] Test Unicode paths, spaces, large files and read/write permissions.

### L5 — Networking and diagnostics
- [ ] Validate DNS, HTTPS downloads and package repository access.
- [ ] Export complete logs with copy/share actions.
- [ ] Ensure log view scrolls to the latest output and preserves user scroll position.
- [ ] Redact sensitive paths and never log key-file contents.

### L6 — Performance and compatibility baseline
- [ ] Benchmark syscall-heavy and CPU-heavy Linux workloads.
- [ ] Measure PRoot overhead against native Android ARM64 execution.
- [ ] Test signals, subprocesses, threads, mmap and shared libraries.
- [ ] Document unsupported syscalls and compatibility limits.

### L7 — Graphics research (separate gated track)
- [ ] Inventory Android Vulkan capabilities and device access constraints.
- [ ] Design a safe Android-owned graphics bridge.
- [ ] Prototype Linux-to-Android graphics interoperability only after the CPU/runtime baseline is stable.
- [ ] Never claim Linux Vulkan/Turnip acceleration until a real Linux workload demonstrates it on-device.

## Explicit non-goals for v0.9.x
- No claim that PRoot is a virtual machine or provides a Linux kernel.
- No automatic GPU passthrough or kernel driver replacement.
- No promise of Nintendo Switch game launching.
- No bundled Nintendo firmware, keys or copyrighted game images.
