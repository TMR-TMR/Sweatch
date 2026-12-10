# Bootstrap 0.1 — implementation plan

## Goal

Produce an installable ARM64 Android APK that can inspect the host GPU/Vulkan stack, install and validate a minimal Arch ARM64 userspace in app-private storage, launch a harmless Linux ARM64 test executable, and show truthful diagnostics. No Switch game launch is required for this milestone.

## Work packages

### B0 — repository/build hygiene
- [x] Move active C++/Kotlin sources, CMake project, tests, Gradle configuration, Android manifest/resources and runtime headers/sources into conventional repository-root paths.
- [x] Remove CI dependence on extracting the v0.1.0 source archive and overlaying a second source tree.
- [x] Keep CI, native tests and Android build green during migration.
- [x] Retain the old archive only as an immutable historical release asset; it is not part of the build.
- [ ] Add a Gradle wrapper or document the supported Gradle installation path for local builds.
- [ ] Review and consolidate duplicated or unused Android bridge files after confirming references.

### B1 — Android host diagnostics
- [x] Use Android NDK Vulkan headers/loader to enumerate Vulkan instance extensions and physical devices.
- [x] Record device name, vendor/device IDs, Vulkan API/driver version, device type, queue families and selected relevant extensions.
- [x] Mark CPU/software Vulkan implementations clearly; never infer hardware acceleration from a device name alone.
- [ ] Add Android device/ABI/API/CPU feature and memory diagnostics.
- [ ] Probe KGSL paths and access as diagnostic facts only; failure is expected on some unrooted/SELinux configurations.
- [ ] Validate the output on OPPO Find X9 Ultra / Adreno 840.

### B2 — Runtime manager
- Install a minimal Arch ARM64 rootfs under app-private storage.
- Verify a signed/versioned manifest and SHA-256 before extraction.
- Reject unsafe archive paths, links escaping the root, oversized entries and unexpected files.
- Keep install/update transactional and support rollback.
- Expose states: missing, downloading, verifying, extracting, ready, failed.
- First milestone may use PRoot for a shell/utility smoke test; document its overhead and limitations.

### B3 — Linux smoke test
- Run a bundled project-owned ARM64 test executable or a minimal Arch utility.
- Capture stdout/stderr, exit code, elapsed time and environment.
- Test process cancellation and app lifecycle recovery.
- Do not claim GPU access from this test.

### B4 — diagnostics UI
- Device / ABI card.
- Vulkan devices and driver card.
- KGSL accessibility card.
- Linux Runtime install/health card.
- Smoke-test output and exportable diagnostic report with sensitive paths and document names redacted.

## Acceptance criteria

1. Debug APK builds in GitHub Actions for arm64-v8a and installs on the reference device.
2. App opens reliably and does not block the UI thread during install/probes.
3. Vulkan probe returns actual physical-device data or a clear error; software Vulkan is identified.
4. Runtime installs into app-private storage and survives process death/reboot.
5. A Linux ARM64 smoke test runs and returns a verified exit code.
6. Runtime archive validation rejects traversal and corrupted hashes.
7. No game images, Nintendo firmware or keys are bundled.
8. Existing NSP/NSO/NRO/key parser tests remain green during this phase.

## Deferred until after 0.1

- Eden integration and backend packaging.
- Linux ARM64 Switch emulator builds.
- Turnip integration.
- Game-specific profiles and performance tuning.
- Controller mapping, overlays and shader-cache management.

These are deliberately deferred until host Vulkan and Linux runtime behavior are measured on the target phone.
