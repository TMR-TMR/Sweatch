# Sweatch v0.8.10 — Android hardlink extraction fallback

- Fix rootfs extraction on Android filesystems that deny hard-link creation.
- Materialize TAR hard links as regular file copies when the platform returns EACCES, EPERM, EXDEV, ENOSYS, or EOPNOTSUPP.
- Preserve target file mode and enforce the existing 8 GiB expanded-rootfs limit during fallback copying.
- Keep mandatory PGP verification and path/symlink traversal protections enabled.
