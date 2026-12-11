# Sweatch v0.8.8 — Android SHA-512 provider fix

- Replace Android's platform provider named BC when it shadows the bundled Bouncy Castle implementation or lacks SHA-512.
- Verify that the selected BC provider exposes SHA-512 before starting OpenPGP verification.
- Keep the pinned-key PGP signature check mandatory.
- Preserve the downloaded rootfs archive and signature across retry attempts.
