# Sweatch v0.8.6 — Persistent diagnostics

- Add a persistent in-app journal accessible from Settings.
- Add one-tap copy to clipboard, refresh and clear controls.
- Record rootfs installation stages and failures, including stack traces.
- Capture uncaught Kotlin/Java exceptions before the process terminates.
- Keep the journal bounded to prevent unbounded storage growth.

Native process crashes and OS-level kills may not produce a managed exception; the journal still preserves the last recorded installation stage.

This remains an experimental Linux Runtime preview, not a Nintendo Switch game-running release.
