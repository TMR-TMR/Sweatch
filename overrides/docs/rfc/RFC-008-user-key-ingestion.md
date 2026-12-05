# RFC-008: User key-file ingestion

## Status

Implemented through the Android SAF picker, native parser bridge, and in-memory merge validation. NCA cryptography is not implemented.

## Scope

Sweatch accepts user-selected `prod.keys` and `title.keys` files. This RFC defines the first safe ingestion boundary; it does not distribute keys, derive keys, decrypt NCA data, or validate that a key is cryptographically correct.

## Text format

- UTF-8/ASCII-compatible lines in `name = hexadecimal-value` form.
- Empty lines and lines whose first non-whitespace character is `#` or `;` are ignored.
- Names are limited to ASCII letters, digits, underscore and hyphen.
- Values must decode to 16 or 32 bytes.
- Duplicate names, malformed hex, missing separators and invalid lengths reject the whole file.
- Limits: 1 MiB per file, 4096 bytes per line and 4096 entries.
- CRLF and surrounding spaces/tabs are accepted.

## Security requirements

- Never log key names together with values, raw file contents, or key bytes.
- Treat picker URIs and file contents as untrusted input.
- Keep keys in memory only as long as needed; call `clear_key_file` when releasing a key set.
- The parser's clear routine overwrites its owned value buffers before clearing the vector. This is best-effort hygiene, not a guarantee against compiler copies, allocator remnants, paging, crash dumps, or process snapshots.
- A syntactically valid key is not proof that it is the correct key.
- Android integration uses only the persisted user-granted Storage Access Framework URI and does not search arbitrary storage locations.
- The Android bridge enforces the same 1 MiB bound, reports only parse status and entry count, clears the temporary Kotlin byte arrays, clears parsed native entries, and overwrites the JNI byte buffer before releasing it. These measures reduce exposure but do not guarantee removal of all runtime copies.
- Android preferences store the selected document URI and a non-secret validation summary; key values are not persisted by Sweatch.

## In-memory merge behavior

- Once both persisted SAF documents are selected, the app reads each within the 1 MiB bound, parses them, and merges their entries in native memory.
- Same-name entries with identical byte values are deduplicated. Same-name entries with different values reject the entire merge and clear the partial store.
- The merged store is cleared immediately after reporting the unique entry count. It is not persisted and is not yet connected to NCA decryption.
- The UI stores only the non-secret merge summary. Temporary Kotlin arrays, parsed key-file views, the merged store, and JNI input buffers are cleared on the normal processing path.

## Next steps

1. Verify2. Verify the exact NCA header encryption mode and key derivation against authoritative format documentation and known-good test vectors.
3. Add a vetted AES-XTS implementation behind a narrow interface and test it against published test vectors.
4. Decrypt the 0xC00-byte NCA header, then pass only the plaintext header to `parse_nca_header`.
5. Parse section filesystem headers and CNMT only after their encryption/authentication requirements are handled.

The parser deliberately does not pretend that key-file parsing performs any decryption.
