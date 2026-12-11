# Sweatch v0.8.4 — Background Linux Runtime Installer

- Move Arch Linux ARM64 rootfs installation out of the Activity into an Android foreground service.
- Keep the transfer and extraction running when Sweatch is minimized or the screen is locked.
- Hold a partial WakeLock during installation so the CPU is not suspended during download and extraction.
- Show a persistent notification with the current phase and download percentage.
- Persist the current phase and progress so the UI can restore the status when reopened.
- Keep PGP signature verification mandatory before extracting the downloaded rootfs.

This remains an experimental Linux Runtime preview and is not yet a Nintendo Switch game-running release. Background execution is not guaranteed after the user force-stops Sweatch or the OS terminates it under exceptional conditions.
