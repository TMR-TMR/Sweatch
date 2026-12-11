# Sweatch v0.8.9 — Rootfs extraction path fix

- Use a consistent normalized absolute path basis when validating TAR extraction destinations.
- Avoid false path-escape failures caused by Android canonical path aliases such as /data/user/0 and /data/data.
- Keep traversal and symlink-parent protections enabled.
- Add the offending TAR entry and compared paths to extraction errors for diagnosis.
- Retain mandatory PGP verification and persistent rootfs download caching.
