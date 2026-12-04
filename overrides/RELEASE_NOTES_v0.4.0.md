# Sweatch v0.4.0 — Android NRO Inspector prototype

## Included
- Android document picker for user-selected NRO files.
- Native C++ NRO0 parser exposed to Kotlin through JNI.
- Reports file size, text/rodata/data segment sizes and BSS size.
- Rejects malformed magic, truncated headers, invalid declared sizes, misaligned/out-of-bounds segments and overlaps.
- Three selectable UI themes: Liquid Glass (first-run default), Material and Sweatch Classic. Selection persists across restarts.
- Native CI tests are a release prerequisite.

## Not included
- NRO relocation, guest address-space mapping or process bootstrap.
- Horizon OS services, exception delivery, full AArch64 execution, Tegra X1 GPU, Vulkan, audio or HID.
- Running homebrew or retail Switch games.
- Physical-device verification.

This is a working NRO inspection application and an emulator-development prototype, not a playable Nintendo Switch emulator. APK is debug-signed.
