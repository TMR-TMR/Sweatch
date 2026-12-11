# Sweatch v0.8.5 — Rootfs extraction stability

- Throttle rootfs installer progress events to at most one update per second per stage.
- Avoid flooding Android notifications, SharedPreferences and the Activity while tar/gzip extraction reports frequent 128 KiB I/O callbacks.
- Preserve immediate updates when the installation stage changes and when the operation completes or fails.

The Android release build does not replace real-device validation. This is still an experimental Linux Runtime preview, not a Nintendo Switch game-running release.
