# RFC-008: User key-file ingestion

## Status

Implemented through the Android SAF picker, native parser bridge, AES-backed NCA header inspection, and in-memory key handling. Section decryption and game execution are not implemented.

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
- The merged store is cleared after each operation. For NCA header inspection, the app reparses the user-selected key files for that operation, extracts `nca_header_key`, decrypts the 0xC00-byte header, parses its metadata, and then clears temporary key material.
- The UI stores only the non-secret merge summary. Temporary Kotlin arrays, parsed key-file views, the merged store, and JNI input buffers are cleared on the normal processing path.

## Next steps

1. The NCA header transform now has a narrow injected AES-128-ECB block-provider interface. It reads the 32-byte `nca_header_key` entry from the merged key store and implements six 0x200-byte XTS sectors, including the big-endian sector-number tweak used by hactool.
2. NCA3 uses physical sector numbers 0–5. NCA2 uses sector 0 for each of its four filesystem-header sectors; the implementation retries those four sectors using that layout.
3. Android now supplies AES-128 ECB blocks through `Cipher.getInstance("AES/ECB/NoPadding")`; the native XTS code composes the block operations and the NCA picker can inspect a standalone `.nca` file when both key files are selected.
4. The native suite retains a reversible mock-cipher plumbing test and adds an optional OpenSSL reference test. When OpenSSL Crypto is available, the reference test independently encrypts NCA2/NCA3 sector fixtures with AES-128-XTS and checks that Sweatch decrypts the exact original 0xC00 header. Android performs a FIPS-197 AES-128 ECB known-answer self-test before attempting an NCA header operation. These tests validate the primitive and XTS transform, but do not replace testing against a real user-owned NCA.
5. The Android inspector reads only the first 0xC00 bytes of an NCA plus the document's reported file size, so large archives are not loaded into a giant byte array just to inspect their header. It decrypts and parses the 0xC00-byte NCA header, including the four section range entries and the FS-header type bytes (filesystem, hash, and encryption modes) for present sections. For standard-crypto NCAs without a Rights ID, it also looks up the generation- and key-area-index-specific user-supplied key-area key and decrypts the 0x40-byte key area in memory. NCAs with a Rights ID are identified as requiring an external title key. The native core has a random-access AES-CTR section decryptor and a bounded streaming adapter. The adapter reads at most 16 KiB at a time through caller-supplied source/sink callbacks, validates section and file-offset arithmetic, supports partial ranges, and wipes its temporary encrypted/plaintext buffers after each chunk and on failure. Native tests cover multi-chunk reads, output equivalence, invalid ranges, and source/sink failures; the OpenSSL reference test separately validates the AES-CTR primitive. The adapter is currently a native core capability and is not yet connected to SAF-backed Android file reads or the NCA UI. FS-header SHA-256 digests are not yet verified; filesystem contents are not yet parsed or extracted; game execution is not implemented. Those stages require separate implementation and tests.

## Format references

- [Switchbrew NCA format](https://switchbrew.org/wiki/NCA): the encrypted header occupies 0xC00 bytes and uses AES-XTS with 0x200-byte sectors.
- [hactool nca.c](https://github.com/SciresM/hactool/blob/master/nca.c) and [hactool aes.c](https://github.com/SciresM/hactool/blob/master/aes.c): reference implementation for NCA2/NCA3 header-sector handling and Nintendo's sector tweak encoding.
- [nstool SWITCH_KEYS.md](https://github.com/jakcron/nstool/blob/development-tip/SWITCH_KEYS.md): documents `nca_header_key` as a 32-byte AES-128-XTS key-data value.

The parser deliberately does not pretend that key-file parsing performs any decryption.
