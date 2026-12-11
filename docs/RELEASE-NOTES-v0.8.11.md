# Sweatch v0.8.11

## Fixed
- Normalize PRoot's DT_NEEDED entry from `libtalloc.so.2` to `libtalloc.so`, because Android packages JNI libraries ending in `.so` and omitted the version-suffixed file.
- Add a CI dependency-patching step and verify the resulting ELF dependency before packaging.

## Validation
- Android ARM64 build is checked in GitHub Actions.
- Device execution still requires confirmation on hardware.
