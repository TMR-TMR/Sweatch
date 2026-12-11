# Sweatch v0.8.3 — Linux Runtime Preview

- Fix Android cleartext policy for all official Arch Linux ARM mirror subdomains, including regional GeoIP redirect targets.
- Start rootfs downloads through the documented os.archlinuxarm.org GeoIP rootfs endpoint, then fall back across official regional mirrors if a host fails.
- Fetch the detached PGP signature from the exact mirror endpoint that served the archive; verify it against the pinned Arch Linux ARM signing-key fingerprint before extraction.
- Use a curated fallback set of currently listed regional mirrors (Europe first, then US and Asia) after the GeoIP endpoint.
- Add a live installation progress panel with download percentage when the server provides content length, transfer size, selected mirror, and indeterminate verification/extraction phases.
- This remains an experimental Linux Runtime preview and is not yet a Nintendo Switch game-running release.
