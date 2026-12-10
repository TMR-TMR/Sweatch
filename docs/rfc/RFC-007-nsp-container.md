# RFC-007 — NSP/PFS0 container inspection
**Status:** PFS0 directory, decrypted NCA header and NSO0 section parsers implemented; NCA decryption and game launch are not implemented.

## Supported in this milestone
- Parse PFS0 header, entry table and string table in a user-provided NSP.
- Validate integer arithmetic, entry-name termination and payload bounds.
- Expose bounded views of contained files, commonly NCAs and metadata files.
- Parse NSO0 section metadata and validate file/virtual-memory ranges; expose compressed or raw section bytes without decompressing them.
- Parse a decrypted 0xC00-byte NCA header, validate NCA0-NCA3 magic, content metadata and up to four media-unit section ranges.
- Identify NCA program content by its content-type field; expose section offsets and sizes without reading encrypted section payloads.

## Explicitly not supported
- Decrypting the raw NCA header or section payloads, key derivation, ticket handling or title-rights management. The raw header is encrypted; the new parser accepts only a decrypted header.
- CNMT parsing, ExeFS extraction, NSO decompression, relocations or process bootstrap.
- Horizon OS services, GPU command processing, firmware boot or retail game execution.

## Path to a first launch
1. Load a user-provided keyset and decrypt/validate NCA headers (not implemented yet).
2. Parse CNMT metadata and resolve program/content NCA relationships.
3. Decrypt and validate ExeFS, extract the main NSO, and validate its sections.
4. Implement NSO decompression, relocation and guest process mapping.
5. Connect CPU fetch/data accesses to mapped guest memory and implement a minimal, testable Horizon service set.
6. Verify with a redistributable homebrew title before claiming any NSP launch support.

No keys, firmware or game content are distributed by this project.
