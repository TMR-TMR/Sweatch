# Sweatch Hybrid Command Bridge

## Purpose

The bridge gives Sweatch features one typed boundary for work that belongs on Android and work that requires Linux userland. It does not pretend that PRoot is a Linux kernel or a GPU passthrough layer.

## Routing contract

HybridCommandBridge.Request is routed as follows:
- android.* executes a registered Android handler or one of the built-in Android operations.
- linux.* executes the named ARM64 Linux executable inside the installed Arch rootfs.
- An unqualified executable name defaults to Linux userland.

The command and each argument are separate argv entries. The bridge never concatenates user arguments into a host shell command.

### Built-in Android routes

- android.device.info: Android model, OS version and supported ABIs.
- android.storage.info: app-private filesystem capacity.
- android.vulkan.probe: system Vulkan probe registered by MainActivity.
- android.vulkan.diagnostics: native Vulkan diagnostics registered by MainActivity.

Android feature modules can register additional typed handlers with registerAndroidHandler. Android retains ownership of SAF, Vulkan, Surface, input, audio, permissions and Activity lifecycle.

### Linux routes

Examples:
- linux.uname -m
- linux.ls -la /
- linux.sha256sum /sweatch/input/file.bin

Linux commands run under PRoot with the app-private exchange directory bind-mounted at /sweatch. The bridge supplies a controlled guest environment, working directory, optional stdin, timeout and bounded stdout/stderr capture.

## Android ↔ Linux file exchange

- Android can stage a small SAF helper input with stageDocument(uri, name, maxBytes). Default limit is 256 MiB; maximum accepted limit is 1 GiB.
- `executeDocument(request, uri, guestPath)` opens a seekable SAF descriptor, bind-mounts `/proc/<pid>/fd/<n>` into PRoot at `/sweatch/input/<name>`, keeps the descriptor open for the command lifetime, and closes it afterward. The game bytes are not copied.
- The guest sees staged files under /sweatch/input/.
- Linux can write results under /sweatch/output/.
- Android can export a result with copyOutputTo(name, destinationUri).
- sharedPath(file) converts an app-private bridge file to its guest path after checking that it remains inside the exchange directory.

Large NSP/XCI/NRO game files are not copied. The NeXium launch path opens the SAF URI as a seekable regular-file descriptor, exposes it through a temporary `/proc/<pid>/fd/<n>` symlink in the NeXium ROM folder, and keeps the `ParcelFileDescriptor` open while NativeActivity runs. NeXium discovers the symlink through its existing `rom_folders` filesystem scan. This works only when the document provider supplies a seekable regular file descriptor; pipe-backed/non-seekable providers are rejected rather than silently copied. The NativeActivity and Sweatch remain in the same Android process so the descriptor path remains valid.

## Execution and safety limits

- Linux command timeout: 1–3600 seconds.
- Maximum 128 argv entries and 64 KiB combined argument bytes.
- Maximum 64 extra environment variables; variable names are validated.
- Optional stdin is forwarded to the Linux process and capped at 1 MiB; larger payloads use the shared file exchange.
- stdout and stderr are each capped at 1 MiB while streams continue to drain.
- Commands are invoked as argv; a shell is available only if a caller explicitly invokes a shell executable.
- The Android app process owns and launches PRoot. Linux helper commands do not own Android UI or lifecycle.

## Verification

The Linux Runtime screen includes the button Проверить гибридный мост Android ↔ Linux. It exercises Android device-info, Android Vulkan probe, Linux uname -m, expected to report aarch64, and the shared `/sweatch` mount. `executeDocument` is the descriptor-backed Linux file route; game launch uses the same SAF descriptor principle with NeXium.

A successful build does not prove that the installed rootfs, PRoot, shared mount or Vulkan driver work on a particular handset; run the in-app bridge check on-device.

## Explicit non-goals

This bridge does not translate Switch instructions, implement Horizon services, expose Android Vulkan handles to arbitrary Linux binaries, or embed NeXium's current NativeActivity. Those belong to the separate NeXium Engine Session + host Surface + SAF descriptor integration.