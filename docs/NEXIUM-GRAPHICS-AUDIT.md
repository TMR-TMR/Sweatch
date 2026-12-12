# NeXium graphics and host-integration audit

Audit target: `nexium-emu/nexium` commit `b3cb82e706c9197e1935bae082f35e1aa9d210bf`, the submodule revision pinned by Sweatch.

## Findings from source

### 1. The Android entry point is an application shell, not an engine API

- `nexium-android/src/lib.rs` exports `android_main(AndroidApp)` and owns the Android NativeActivity event loop.
- The entry point initializes settings, audio, text/UI resources, library scanning, touch overlay and controller state before starting the game.
- It handles `InitWindow`, `TerminateWindow`, focus and destroy events itself.
- The Android crate is a `cdylib` built with `android-activity`'s `native-activity` feature.
- The emulation engine is started through `nexium_runner::boot::EmulationHandle`; the UI polls its frame receiver and forwards input/HID state.

Conclusion: the current library cannot simply be loaded into Sweatch as-is. The engine is already separated behind a runner handle, but the Android app shell and engine lifecycle are fused in the NativeActivity entry point. The first integration seam is a host-owned session API around the runner, not rewriting the GPU backend.

### 2. NeXium already uses a native Vulkan backend

- `nexium-gpu/src/adapter.rs` loads Vulkan through `ash::Entry::load()` on Android and enumerates physical devices.
- `nexium-gpu/src/renderer.rs` creates the Vulkan instance, selects a physical device, creates the logical device and queue, and optionally enables presentation extensions and swapchain.
- The renderer requests Vulkan API 1.3. It detects extension availability and has fallbacks when native presentation or swapchain extensions are unavailable.
- The renderer's presentation target is optional: `Renderer::new()` delegates to `new_with_presentation(None)`; a supplied `PresentationTarget` can enable a native surface path, while GUI frame delivery remains a fallback.

Conclusion: Vulkan is not an abstract Android-only wrapper. NeXium directly owns Vulkan instance/device/queue and GPU resources. A Linux helper process cannot safely take over those live objects. Any future backend split must preserve Vulkan resource ownership on the process that owns the Android Vulkan device.

### 3. Shader and pipeline path

- `nexium-gpu/src/shader.rs` validates SPIR-V and creates Vulkan shader modules with `ash`.
- `nexium-gpu/src/pipeline.rs` builds graphics pipelines with Vulkan and maintains persistent shader-spec/pipeline cache data under the NeXium data root's `shader_cache` directory.
- Pipeline cache keys include shader hashes, topology, render formats, vertex layout, blend/raster/depth/stencil state and related pipeline state.
- Pipeline creation has driver-sensitive handling, including a known hostile shader-pair guard.

Conclusion: the shader translation/validation that produces SPIR-V and the Vulkan pipeline creation path must be instrumented separately. Moving pipeline creation to Linux would be invalid because the resulting Vulkan handles belong to the Android Vulkan device. Linux may assist with offline analysis or CPU-side preprocessing only if profiling proves that transfer overhead is worthwhile.

### 4. Texture and ASTC paths already have multiple execution modes

- `nexium-gpu/src/texture.rs` maps Maxwell texture formats, swizzles and component types, and contains CPU-side texture/ASTC decoding helpers.
- `nexium-gpu/src/astc_gpu.rs` implements Vulkan compute decode/upload and supports configurable decode modes.
- ASTC decode modes include GPU, CPU and asynchronous CPU paths. Recompression to BC1/BC3 is conditional on the physical device supporting the required formats; otherwise it falls back to uncompressed output.
- `nexium-gpu/src/astc_async.rs` provides a worker-thread job queue for asynchronous decode work.

Conclusion: this is the strongest existing example of explicit workload routing. We should expose and measure these existing modes before inventing a Linux ASTC worker. Linux execution is not automatically faster than native ARM64 CPU worker threads on the same Android kernel.

### 5. Runner already has a presentation seam

- `nexium-runner/src/boot.rs` exposes `EmulationHandle::new_with_presentation(..., Option<Arc<PresentationTarget>>)`.
- The handle exposes stop/pause flags, a frame receiver, emulation thread handle, CPU snapshot, memory request and stats.
- The runner passes the presentation target into the guest kernel's NVDRV state before boot.

Important blocker found in the presentation implementation: `nexium-gpu/src/presentation.rs` currently defines only `SurfaceKind::Win32` and `SurfaceKind::Xcb`. Its extension selection supports `VK_KHR_win32_surface` and `VK_KHR_xcb_surface`; the worker creates only Win32 or XCB surfaces. There is no `VK_KHR_android_surface` / `ANativeWindow` implementation in this pinned revision. Therefore the generic `PresentationTarget` seam exists, but it is not yet usable with an Android Surface. Sweatch must add an Android surface kind, retain/release the `ANativeWindow` safely across renderer lifetime, enable `VK_KHR_android_surface`, and create the Vulkan Android surface before an embedded direct-present path can work.

## Implementation order

1. **Instrument before changing graphics behavior.** Add a graphics diagnostics snapshot containing Vulkan device/driver/API, enabled extensions/features, presentation mode, ASTC mode/recompression, shader/pipeline cache hits/misses, pipeline creation failures and texture-format fallback counters. Do not log game data or keys.
2. **Build a host-owned engine session.** Extract the runner lifecycle from `android_main` into a callable session interface with start/pause/resume/stop, input/HID, frame/presentation and diagnostics. Keep the existing NativeActivity path as a temporary compatibility frontend.
3. **Add and prove Android Surface presentation.** Extend `SurfaceKind`, extension negotiation and the presenter worker with `VK_KHR_android_surface` and `ANativeWindow`; tie native-window acquire/release to `PresentationTarget` lifetime. Feed a Sweatch-owned Android Surface, verify lifecycle and synchronization, and retain frame-delivery fallback.
4. **Investigate graphics correctness using evidence.** Add reproducible tests for format mapping, swizzles, ASTC decode, depth/stencil conversion and pipeline state. Correlate game-specific artifacts with counters and validation output.
5. **Add backend choices only where a measured operation can move safely.** Android owns Vulkan handles, queues, swapchain, Surface, input and audio. CPU-only decode/analysis may use native worker threads first; a Linux helper is considered only after benchmark comparison and a defined IPC data contract.

## Explicit non-goals

- Do not route Vulkan commands or live Vulkan handles through PRoot.
- Do not claim that Linux PRoot has direct Adreno/Vulkan access.
- Do not move shader module or graphics pipeline creation to another process.
- Do not change default ASTC behavior or shader compiler behavior without correctness tests and device measurements.
- Do not remove NativeActivity until the host-owned Surface/session path is proven on a real Android device.

## Source references

All references below point to the exact pinned upstream revision:

- [Android entry point](https://github.com/nexium-emu/nexium/blob/b3cb82e706c9197e1935bae082f35e1aa9d210bf/nexium-android/src/lib.rs)
- [Android crate manifest](https://github.com/nexium-emu/nexium/blob/b3cb82e706c9197e1935bae082f35e1aa9d210bf/nexium-android/Cargo.toml)
- [Runner lifecycle](https://github.com/nexium-emu/nexium/blob/b3cb82e706c9197e1935bae082f35e1aa9d210bf/nexium-runner/src/boot.rs)
- [Vulkan renderer](https://github.com/nexium-emu/nexium/blob/b3cb82e706c9197e1935bae082f35e1aa9d210bf/nexium-gpu/src/renderer.rs)
- [Presentation target and surface implementations](https://github.com/nexium-emu/nexium/blob/b3cb82e706c9197e1935bae082f35e1aa9d210bf/nexium-gpu/src/presentation.rs)
- [Vulkan adapter discovery](https://github.com/nexium-emu/nexium/blob/b3cb82e706c9197e1935bae082f35e1aa9d210bf/nexium-gpu/src/adapter.rs)
- [Shader module validation](https://github.com/nexium-emu/nexium/blob/b3cb82e706c9197e1935bae082f35e1aa9d210bf/nexium-gpu/src/shader.rs)
- [Pipeline and shader-spec cache](https://github.com/nexium-emu/nexium/blob/b3cb82e706c9197e1935bae082f35e1aa9d210bf/nexium-gpu/src/pipeline.rs)
- [Texture format and CPU decode paths](https://github.com/nexium-emu/nexium/blob/b3cb82e706c9197e1935bae082f35e1aa9d210bf/nexium-gpu/src/texture.rs)
- [ASTC Vulkan compute path](https://github.com/nexium-emu/nexium/blob/b3cb82e706c9197e1935bae082f35e1aa9d210bf/nexium-gpu/src/astc_gpu.rs)
- [ASTC worker queue](https://github.com/nexium-emu/nexium/blob/b3cb82e706c9197e1935bae082f35e1aa9d210bf/nexium-gpu/src/astc_async.rs)

This audit is source-based. It is not a device validation report and does not claim that a particular graphical artifact has already been fixed.
