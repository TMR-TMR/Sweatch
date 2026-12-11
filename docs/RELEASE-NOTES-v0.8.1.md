# Sweatch v0.8.1 — Linux Runtime Preview

- Fix Arch Linux ARM rootfs download: use the upstream documented HTTP endpoint because its TLS certificate does not cover `os.archlinuxarm.org`.
- Permit cleartext traffic only to `os.archlinuxarm.org`; all other hosts retain the default cleartext prohibition.
- Authenticate the downloaded rootfs archive with the pinned Arch Linux ARM OpenPGP signing-key fingerprint before extraction.
- Accept both singleton and list-form OpenPGP signature packets.
- This remains an experimental Linux Runtime preview. Rootfs installation and PRoot execution still require device validation; this is not yet a Nintendo Switch game-running release.
