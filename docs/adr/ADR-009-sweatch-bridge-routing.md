# ADR-009: Sweatch Bridge routing core

- Status: Accepted
- Date: 2026-12-11

## Context

Sweatch needs a hybrid execution model: Android remains the device host and Linux ARM64 userspace supplies Linux ABI/glibc compatibility for components that need it. A Linux root filesystem does not grant access to Android's GPU driver, kernel modules, or unrestricted Linux system calls.

## Decision

Introduce a capability-driven routing policy in `sweatch::bridge::Dispatcher`.

- Android owns Vulkan rendering, audio, input, SAF document access, shared-memory allocation/transport, and Android lifecycle.
- Linux userspace receives POSIX filesystem and Linux syscall work only when the Linux runtime is actually available.
- Linux ELF launch additionally requires a separately verified ELF loader.
- Unknown or unavailable operations fail closed with an explicit reason.
- Routing policy is independent from process execution, IPC, and backend implementations.

The first implementation is a pure C++ component so it can be tested in host CI without Android or a root filesystem.

## Consequences

This creates a testable boundary for later Linux runtime and Android JNI integration. It does not yet execute Linux binaries, emulate missing kernel interfaces, provide Linux Vulkan passthrough, or launch Nintendo Switch games. Those capabilities must be implemented and validated independently.
