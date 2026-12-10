# Source migration status

## Result

The active build no longer extracts or overlays `releases/Sweatch-v0.1.0-source.tar.gz`. The repository root now contains the Gradle project and active sources.

Migrated scaffold components include:
- Gradle settings, root plugin declarations, properties and app module configuration.
- Android manifest, launcher resources and the NativeBridge Kotlin class.
- MemoryBus, CPU state/interpreter interfaces, Runtime/VirtualClock and VirtualSoC.
- Existing app resources required for an installable Android module.

Newer root versions of `MainActivity.kt`, `native_bridge.cpp`, `vulkan_probe.cpp`, root `CMakeLists.txt` and parser/test sources were preserved rather than overwritten by the older scaffold copies.

## Build workflow changes

- Android Build runs Gradle from the repository root.
- Native CI configures CMake from the repository root.
- Release workflow builds/tests and packages directly from the repository root.
- No current workflow runs `tar -xzf releases/Sweatch-v0.1.0-source.tar.gz` or copies a second source tree.

## Historical archive

The v0.1.0 source archive and its checksum file remain under `releases/` for historical provenance. They are not dependencies of the current build. They can be removed in a separate cleanup after confirming no external release process relies on the published historical asset.

## Remaining engineering work

- Add a Gradle wrapper for reproducible local Gradle invocation.
- Verify Android Build and Native CI on the direct-root workflows.
- Validate the generated APK on a physical Android device.
- Consolidate the legacy NativeBridge class if it is confirmed unused.
