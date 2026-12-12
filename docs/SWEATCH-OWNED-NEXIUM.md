# Sweatch-owned NeXium integration

## Findings from the pinned upstream revision

Reviewed upstream NeXium revision `b3cb82e706c9197e1935bae082f35e1aa9d210bf`.

- `nexium-android/src/lib.rs` is not just a JNI shim. It owns the Android NativeActivity event loop, native window, input dispatch, drawing, settings/library screens and emulation lifecycle.
- It starts the guest through `nexium_runner::boot::EmulationHandle::new(path, cpu_backend, None)`.
- Frames are consumed by the Android app loop and presented to the NativeActivity native window.
- Touch/controller state is fed through `nexium_core::hid_state`.
- Android settings are loaded from `config/android-settings.json`, then `Settings::apply_runtime()` maps options to core runtime state and environment variables.
- The upstream settings currently include NCE, Fastmem, multicore, async shader compilation, async rendering, docked/handheld mode, touch overlay, HUD and audio volume.
- The upstream Android library scanner uses filesystem paths and memory-mapped game files. Sweatch currently owns SAF document URIs, so a proper file-descriptor/content-provider bridge is required; passing a SAF URI as if it were a POSIX path will not work.

## Work committed in Sweatch

Sweatch now owns a Nintendo Switch emulation settings screen and writes the compatible JSON configuration to the Android app external-files config directory (the same location selected by NeXium's `AndroidApp::external_data_path()`, with internal files fallback). The config is synchronized before starting the current engine entry point.

The following options are exposed in Sweatch:
- NCE CPU backend
- Fastmem
- Multicore
- Async shaders
- Async rendering
- Touch overlay
- Performance HUD
- Docked mode

This is a first settings-ownership milestone. The upstream NativeActivity still has its own UI and currently reads settings only at engine startup. The old launch path is deliberately retained until the in-process surface path is proven.

## SAF descriptor path now implemented

When a user launches a game from the Sweatch library:
- Kotlin opens the selected SAF URI with `ContentResolver.openFileDescriptor`.
- Sweatch verifies that the provider returned a regular, seekable file descriptor.
- A temporary ROM entry is created as a symlink to `/proc/<pid>/fd/<n>` inside the NeXium data root.
- The active `ParcelFileDescriptor` remains open while NeXium's NativeActivity runs. Since both Activities use the same app process, NeXium's existing path-based scanner and loader can open the descriptor-backed symlink directly.
- On return to Sweatch, the descriptor and temporary symlink are released and the NeXium ROM folder list is reset.

The Linux helper bridge also exposes `executeDocument(request, uri, guestPath)`, which bind-mounts a seekable SAF descriptor into PRoot at `/sweatch/input/<name>` for the duration of a command. Neither route copies multi-gigabyte game images. Providers that return pipes or non-seekable descriptors are rejected with an explicit error; no implicit large-file copy is attempted.

This is a filesystem descriptor adapter, not yet a loader-native owned-FD abstraction. It does not embed NeXium's UI or transfer an Android Surface into the engine. Device validation is still required, especially for SAF providers that expose virtual documents rather than regular seekable files.

## Target architecture

Sweatch is the only frontend and lifecycle owner.

### Android-native path

Keep these services native to Android:
- Vulkan instance/device/surface and presentation on the Android GPU driver.
- Android Surface lifecycle, audio output, controller/touch input, focus, pause/resume and permissions.
- SAF document picker, persistable URI grants and file descriptors.
- App UI, library, per-game profiles, overlays and diagnostics.

### NeXium core

Keep the Switch-specific implementation in NeXium:
- Horizon/kernel services and guest process lifecycle.
- ARM64 guest CPU backend (NCE/Dynarmic), guest memory and IPC.
- NSP/XCI/NRO/NCA loading and guest filesystem.
- Maxwell-to-Vulkan translation, shader/pipeline caches and GPU scheduling.
- HID state and guest audio mixing, behind host adapters.

Do not reimplement or translate individual Switch CPU instructions through Linux. The guest CPU is emulated by NeXium; the host OS only supplies services and execution resources.

### Linux helper path

Use the PRoot Linux environment only for optional host utilities and workflows that have an actual Linux dependency (for example, command-line content inspection, archive tools, patch/build tools and reproducible diagnostics). Exchange data through explicit file-descriptor or staged-file APIs. Linux does not own the Android Vulkan surface, native audio, controller input or application lifecycle. PRoot is not a Vulkan passthrough layer.

## Required refactor to remove the NeXium window

The upstream Android entry point currently combines engine and UI in one `android_main` loop. Simply hiding its Activity or launching it invisibly is not a valid embed: it owns the only native window used by the current presentation path.

Refactor upstream integration into two layers:

1. **Engine session (Rust, no frontend):**
   - `EngineConfig` (typed settings, game URI/fd, user key/firmware roots).
   - `EngineSession::create(config, host_surface)`.
   - `start()`, `pause()`, `resume()`, `stop()`, `poll_event()`.
   - frame/presentation adapter that accepts a host-owned Android `ANativeWindow`/Surface.
   - controller, touch, audio and lifecycle callbacks.
2. **Sweatch Android host:**
   - Kotlin Activity owns a `SurfaceView`/Surface lifecycle and all UI.
   - JNI passes a retained `ANativeWindow` plus a versioned config to the Rust session.
   - Rust worker owns emulation; it never creates an Activity or draws the NeXium library/settings UI.
   - Kotlin owns game library, settings, overlays and status; session events update Sweatch screens.

Avoid copying multi-gigabyte NSP files by default. Add a content-provider bridge that opens the SAF URI and passes a duplicated file descriptor to native code; update the loader's file abstraction to accept an owned seekable descriptor/reader. If a loader subsystem requires mmap/path semantics, add a bounded cache/staging fallback with free-space checks and progress, not an unconditional full copy.

## Work sequence / acceptance gates

1. **Settings ownership (started):** Sweatch controls and persists the upstream-compatible options.
2. **Config contract:** replace ad-hoc JSON with a versioned Rust/Kotlin config schema; validate ranges and unsupported options.
3. **Host surface:** introduce SurfaceView + JNI ANativeWindow handoff; prove Vulkan surface creation and teardown across rotation/background/foreground.
4. **Engine/UI split:** extract engine session from upstream `android_main`; remove upstream library/settings/browser drawing from the production launch path.
5. **SAF file bridge (implemented, device test pending):** launch a document-backed NRO/NSP/XCI through a retained seekable SAF descriptor; verify providers, random reads and clean descriptor release.
6. **Host input/audio:** connect Android controllers/touch/audio and test pause/resume/clean shutdown.
7. **Linux helpers:** add only measured, optional Linux workflows; compare correctness/performance with Android-native operations.
8. **Homebrew gate:** launch a known-good, legally user-supplied NRO and confirm rendering, input, audio and exit before testing user-owned NSP content.

Do not claim the NeXium window is removed, same-Activity rendering works, or NSP games boot until the corresponding device tests pass. No firmware, keys or games are bundled.
