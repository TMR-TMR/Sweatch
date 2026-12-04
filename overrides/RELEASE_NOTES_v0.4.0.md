# Sweatch v0.4.0 — NRO parser foundation

## Included
- Bounded NRO0 header parsing with text/rodata/data segment views and BSS size.
- Validation for magic, header size, declared file size, 4 KiB segment alignment, segment bounds and overlap.
- Dedicated malformed-input regression tests.
- CI updated to compile the loader and run the NRO test target.

## Not included
- NSO/NSP/PFS0/XCI parsing.
- NRO relocation or guest process mapping.
- Horizon OS services, exception delivery, full AArch64 execution, Tegra X1 GPU, Vulkan, audio or HID.
- Running retail games or general homebrew.
- Physical-device verification.

The Android artifact built by CI remains a debug-signed development shell. Do not present it as a playable Switch emulator.
