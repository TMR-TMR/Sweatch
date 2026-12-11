# RFC-010: Sweatch Bridge

## Goal

Use Android as the high-performance device host while providing a Linux ARM64 userspace for Linux-specific application ABI and library compatibility.

## Execution split

| Workload | Owner | Rationale |
|---|---|---|
| Vulkan device, queues and presentation | Android native | Use the system Vulkan loader and Adreno driver |
| Audio and controller input | Android native | Respect Android lifecycle and device APIs |
| SAF document access | Android native | Keep user-selected game files under Android URI permissions |
| POSIX filesystem and glibc-linked Linux components | Linux userspace | Supply Linux userspace ABI and libraries |
| Linux ELF startup | Linux userspace | Only after a verified ELF loader exists |
| Shared buffers and synchronization | Android-hosted bridge | Avoid copying large frames and buffers through JSON/IPC |

## Initial implementation order

1. Capability-driven operation dispatcher (implemented in this RFC's first slice).
2. Android runtime manager: private rootfs location, versioned manifest, hash verification, safe extraction, atomic activation and health checks.
3. Linux process supervisor: explicit argv/environment/cwd, process limits, logs and clean shutdown. No shell command concatenation.
4. Versioned local IPC control plane plus shared-memory data plane.
5. Android Vulkan bridge with explicit resource ownership and synchronization; do not assume a Linux process can load Android Vulkan libraries directly.
6. Backend adapter interface for emulator engines.
7. Device validation on Adreno hardware, including thermal, memory-pressure, lifecycle and graphics correctness tests.

## Security and compatibility

- No root, kernel replacement or system-driver modification.
- Rootfs and engine components stay app-private and are hash-verified before activation.
- User-provided games and keys remain outside the repository and component packages.
- Linux userspace availability does not imply availability of arbitrary Linux syscalls: Android's kernel, SELinux policy and seccomp restrictions still apply.
- No transparent syscall forwarding in the hot path. Prefer running a Linux component in its own userspace process; use explicit adapters for Android-owned device services.
- GPU support is capability-negotiated, never inferred from the presence of Mesa/Turnip files.

## Non-goals

The Bridge is not a VM, a replacement kernel, a generic Linux-on-Android distribution, or a complete Nintendo Switch emulator.
