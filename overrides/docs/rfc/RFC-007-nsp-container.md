# RFC-007 — NSP/PFS0 container inspection
**Status:** PFS0 directory and NSO0 section parsers implemented; NCA handling and game launch are not implemented.

## Supported in this milestone
- Parse PFS0 header, entry table and string table in a user-provided NSP.
- Validate integer arithmetic, entry-name termination and payload bounds.
- Expose bounded views of contained files, commonly NCAs and metadata files.
- Parse NSO0 section metadata and validate file/virtual-memory ranges; expose compressed or raw section bytes without decompressing them.

## Explicitly not supported
- NCA decryption, key derivation, ticket handling or title-rights management.
- CNMT parsing, ExeFS extraction, NSO decompression, relocations or process bootstrap.
- Horizon OS services, GPU command processing, firmware boot or retail game execution.

## Path to a first launch
1. Add robust CNMT metadata parsing and identify program/content NCAs.
2. Implement documented NCA header/content parsing and user-supplied key loading without bundling keys.
3. Decrypt and validate ExeFS, extract the main NSO, and validate its sections.
4. Implement NSO decompression, relocation and guest process mapping.
5. Connect CPU fetch/data accesses to mapped guest memory and implement a minimal, testable Horizon service set.
6. Verify with a redistributable homebrew title before claiming any NSP launch support.

No keys, firmware or game content are distributed by this project.
