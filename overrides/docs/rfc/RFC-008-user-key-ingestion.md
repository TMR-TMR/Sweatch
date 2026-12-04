# RFC-008: User key-file ingestion

## Status

Implemented as a native parsing primitive. Not yet connected to NCA cryptography or the Android SAF key-file flow.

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
- Android integration must use the persisted user-granted Storage Access Framework URI and must not silently search arbitrary storage locations.

## Next steps

1. Read the selected SAF documents into bounded buffers without logging contents.
2. Merge production and title key sets with explicit duplicate/conflict handling.
3. Add a vetted AES-XTS implementation behind a narrow interface and test it against published test vectors.
4. Decrypt the 0xC00-byte NCA header, then pass only the plaintext header to `parse_nca_header`.
5. Parse section filesystem headers and CNMT only after their encryption/authentication requirements are handled.

The parser deliberately does not pretend that key-file parsing performs any decryption.
