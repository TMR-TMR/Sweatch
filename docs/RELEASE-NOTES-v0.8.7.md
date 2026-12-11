# Sweatch v0.8.7 — Rootfs installer fix

- Add the Bouncy Castle ASN.1 utility module required by OpenPGP verification.
- Keep the downloaded rootfs archive and signature across installer retries, so a dependency or transient verification setup error does not force another large download.
- Delete cached downloads after successful installation or a cryptographic signature mismatch.
- Handle installer linkage errors without terminating the whole Sweatch process.
- Keep PGP verification mandatory; no signature checks are bypassed.
