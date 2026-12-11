#!/usr/bin/env bash
set -euo pipefail

: "${ANDROID_NDK_HOME:?`ANDROID_NDK_HOME` must point to the installed Android NDK}"
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
NDK_BIN="$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin"
API_LEVEL="${ANDROID_API_LEVEL:-26}"
TARGET="aarch64-linux-android"
CC="$NDK_BIN/${TARGET}${API_LEVEL}-clang"
AR="$NDK_BIN/llvm-ar"
RANLIB="$NDK_BIN/llvm-ranlib"
STRIP="$NDK_BIN/llvm-strip"
OBJCOPY="$NDK_BIN/llvm-objcopy"
OBJDUMP="$NDK_BIN/llvm-objdump"
WORK="$ROOT_DIR/build/proot-android"
TALLOC_VERSION="2.5.0"
TALLOC_SHA256="912afa237510ae542a7733998eb18a12bcda35ab6729c8e2ddb43e8d0ebab007"
TALLOC_ARCHIVE="$WORK/talloc-${TALLOC_VERSION}.tar.gz"
TALLOC_PREFIX="$WORK/talloc-install"

mkdir -p "$WORK"
# Never reuse a possibly host-built or stale talloc library from a previous run.
rm -rf "$WORK/talloc-src" "$TALLOC_PREFIX"
mkdir -p "$TALLOC_PREFIX/include" "$TALLOC_PREFIX/lib"
if [[ ! -f "$TALLOC_ARCHIVE" ]]; then
  curl --fail --location --retry 3 \
    "https://www.samba.org/ftp/talloc/talloc-${TALLOC_VERSION}.tar.gz" \
    --output "$TALLOC_ARCHIVE"
fi
echo "$TALLOC_SHA256  $TALLOC_ARCHIVE" | sha256sum --check -

if true; then
  mkdir -p "$WORK/talloc-src"
  tar -xzf "$TALLOC_ARCHIVE" -C "$WORK/talloc-src" --strip-components=1
  cd "$WORK/talloc-src"
  cat > cross-answers.txt <<'ANSWERS'
Checking uname sysname type: "Linux"
Checking uname machine type: "dontcare"
Checking uname release type: "dontcare"
Checking uname version type: "dontcare"
Checking simple C program: OK
building library support: OK
Checking for large file support: OK
Checking for -D_FILE_OFFSET_BITS=64: OK
Checking for WORDS_BIGENDIAN: OK
Checking for C99 vsnprintf: OK
Checking for HAVE_SECURE_MKSTEMP: OK
rpath library support: OK
-Wl,--version-script support: FAIL
Checking correct behavior of strtoll: OK
Checking correct behavior of strptime: OK
Checking for HAVE_IFACE_GETIFADDRS: OK
Checking for HAVE_IFACE_IFCONF: OK
Checking for HAVE_IFACE_IFREQ: OK
Checking getconf LFS_CFLAGS: OK
Checking for large file support without additional flags: OK
Checking for working strptime: OK
Checking for HAVE_SHARED_MMAP: OK
Checking for HAVE_MREMAP: OK
Checking for HAVE_INCOHERENT_MMAP: OK
Checking getconf large file support flags work: OK
ANSWERS
  TOOLCHAIN_BIN="$WORK/toolchain-bin"
  mkdir -p "$TOOLCHAIN_BIN"
  printf '#!/usr/bin/env sh\nexec "%s" "$@"\n' "$CC" > "$TOOLCHAIN_BIN/gcc"
  cp "$TOOLCHAIN_BIN/gcc" "$TOOLCHAIN_BIN/cc"
  chmod 0755 "$TOOLCHAIN_BIN/gcc" "$TOOLCHAIN_BIN/cc"
  export PATH="$TOOLCHAIN_BIN:$PATH"
  # Waf's configure script reads CC from the environment, not from PATH alone.
  # Without this export it silently selects the runner's host gcc (x86_64).
  export CC AR RANLIB
  export CFLAGS="-O2 -fPIC"
  ./configure --prefix="$TALLOC_PREFIX" --disable-rpath \
    --disable-python --cross-compile --cross-answers=cross-answers.txt
  make -j2
  test -f bin/default/libtalloc.so
  "$NDK_BIN/llvm-readelf" -h bin/default/libtalloc.so | grep -q 'Machine:.*AArch64' || {
    echo "ERROR: libtalloc was not cross-compiled for Android ARM64" >&2
    "$NDK_BIN/llvm-readelf" -h bin/default/libtalloc.so >&2 || true
    exit 1
  }
  # Build a static archive from the cross-compiled PIC objects (same approach as Termux).
  # This avoids Bionic runtime-loader/SONAME issues for PRoot's private dependency.
  "$AR" rcs "$TALLOC_PREFIX/lib/libtalloc.a" bin/default/talloc*.o
  # talloc 2.5.0 now calls Samba's rep_memset_explicit() compatibility symbol.
  # Build a small Android-safe implementation into the archive to satisfy it.
  cat > "$WORK/rep_memset_explicit.c" <<'EOF'
#include <stddef.h>
void *rep_memset_explicit(void *block, int value, size_t size)
{
    volatile unsigned char *p = (volatile unsigned char *)block;
    size_t i;
    for (i = 0; i < size; ++i) {
        p[i] = (unsigned char)value;
    }
    return block;
}
EOF
  "$CC" -O2 -fPIC -c "$WORK/rep_memset_explicit.c" -o "$WORK/rep_memset_explicit.o"
  "$AR" rcs "$TALLOC_PREFIX/lib/libtalloc.a" "$WORK/rep_memset_explicit.o"
  "$NDK_BIN/llvm-nm" -g "$TALLOC_PREFIX/lib/libtalloc.a" | grep -q ' T rep_memset_explicit
  find . -maxdepth 2 -name talloc.h -exec cp {} "$TALLOC_PREFIX/include/talloc.h" \;
fi

# Fail before building PRoot if the dependency ABI is wrong.
"$NDK_BIN/llvm-ar" t "$TALLOC_PREFIX/lib/libtalloc.a" | grep -q '^talloc'

cd "$ROOT_DIR/engine/proot/src"
# Keep Android libc headers out of the freestanding loader translation unit.
# The ashmem extension uses strcmp/memset and needs its own declarations.
ASHMEM_SOURCE="$ROOT_DIR/engine/proot/src/extension/ashmem_memfd/ashmem_memfd.c"
LOADER_SOURCE="$ROOT_DIR/engine/proot/src/loader/loader.c"
grep -q '^#include <string.h>' "$ASHMEM_SOURCE" || sed -i '/^#include <stdlib.h>/a #include <string.h>' "$ASHMEM_SOURCE"
# Android's string.h declares basename(char *); PRoot's loader has a
# different address-based helper, so give the local helper a private name.
sed -i 's/\<basename\>/proot_loader_basename/g' "$LOADER_SOURCE"
make clean || true
make -j2 CC="$CC" STRIP="$STRIP" OBJCOPY="$OBJCOPY" OBJDUMP="$OBJDUMP" \
  CPPFLAGS="-D_FILE_OFFSET_BITS=64 -D_GNU_SOURCE -DARG_MAX=131072 -DVERSION=\\\"5.1.107-sweatch\\\" -I. -I$ROOT_DIR/engine/proot/src -I$TALLOC_PREFIX/include" \
  CFLAGS="-O2 -fPIE -fno-omit-frame-pointer" \
  LDFLAGS="-L$TALLOC_PREFIX/lib -Wl,-Bstatic -ltalloc -Wl,-Bdynamic -Wl,-z,noexecstack -pie"

# libtalloc is linked statically; PRoot has no private shared-library dependency.

OUTPUT="$ROOT_DIR/app/src/main/jniLibs/arm64-v8a"
mkdir -p "$OUTPUT"
install -m 0755 proot "$OUTPUT/libproot.so"

# Package tiny executables to isolate Android exec, Bionic loading, and talloc
# from PRoot's own startup. These are diagnostic helpers, not runtime engines.
"$CC" -O2 -fPIE -fno-omit-frame-pointer "$ROOT_DIR/scripts/proot-native-probe.c" -pie -o "$OUTPUT/libnativeprobe.so"
"$CC" -O2 -fPIE -fno-omit-frame-pointer -I"$TALLOC_PREFIX/include" \
  "$ROOT_DIR/scripts/proot-talloc-probe.c" -L"$TALLOC_PREFIX/lib" \
  -Wl,-Bstatic -ltalloc -Wl,-Bdynamic -pie -o "$OUTPUT/libtallocprobe.so"

file "$OUTPUT/libproot.so"
"$NDK_BIN/llvm-readelf" -h "$OUTPUT/libproot.so" | grep -E 'Class:|Machine:'
"$NDK_BIN/llvm-readelf" -l "$OUTPUT/libproot.so" | grep -E 'Requesting program interpreter' || true
if "$NDK_BIN/llvm-readelf" -d "$OUTPUT/libproot.so" | grep -F 'libtalloc.so'; then
  echo "ERROR: PRoot unexpectedly retains a dynamic libtalloc dependency" >&2
  exit 1
fi

  test -s "$TALLOC_PREFIX/lib/libtalloc.a"
  find . -maxdepth 2 -name talloc.h -exec cp {} "$TALLOC_PREFIX/include/talloc.h" \;
fi

# Fail before building PRoot if the dependency ABI is wrong.
"$NDK_BIN/llvm-ar" t "$TALLOC_PREFIX/lib/libtalloc.a" | grep -q '^talloc'

cd "$ROOT_DIR/engine/proot/src"
# Keep Android libc headers out of the freestanding loader translation unit.
# The ashmem extension uses strcmp/memset and needs its own declarations.
ASHMEM_SOURCE="$ROOT_DIR/engine/proot/src/extension/ashmem_memfd/ashmem_memfd.c"
LOADER_SOURCE="$ROOT_DIR/engine/proot/src/loader/loader.c"
grep -q '^#include <string.h>' "$ASHMEM_SOURCE" || sed -i '/^#include <stdlib.h>/a #include <string.h>' "$ASHMEM_SOURCE"
# Android's string.h declares basename(char *); PRoot's loader has a
# different address-based helper, so give the local helper a private name.
sed -i 's/\<basename\>/proot_loader_basename/g' "$LOADER_SOURCE"
make clean || true
make -j2 CC="$CC" STRIP="$STRIP" OBJCOPY="$OBJCOPY" OBJDUMP="$OBJDUMP" \
  CPPFLAGS="-D_FILE_OFFSET_BITS=64 -D_GNU_SOURCE -DARG_MAX=131072 -DVERSION=\\\"5.1.107-sweatch\\\" -I. -I$ROOT_DIR/engine/proot/src -I$TALLOC_PREFIX/include" \
  CFLAGS="-O2 -fPIE -fno-omit-frame-pointer" \
  LDFLAGS="-L$TALLOC_PREFIX/lib -Wl,-Bstatic -ltalloc -Wl,-Bdynamic -Wl,-z,noexecstack -pie"

# libtalloc is linked statically; PRoot has no private shared-library dependency.

OUTPUT="$ROOT_DIR/app/src/main/jniLibs/arm64-v8a"
mkdir -p "$OUTPUT"
install -m 0755 proot "$OUTPUT/libproot.so"

# Package tiny executables to isolate Android exec, Bionic loading, and talloc
# from PRoot's own startup. These are diagnostic helpers, not runtime engines.
"$CC" -O2 -fPIE -fno-omit-frame-pointer "$ROOT_DIR/scripts/proot-native-probe.c" -pie -o "$OUTPUT/libnativeprobe.so"
"$CC" -O2 -fPIE -fno-omit-frame-pointer -I"$TALLOC_PREFIX/include" \
  "$ROOT_DIR/scripts/proot-talloc-probe.c" -L"$TALLOC_PREFIX/lib" \
  -Wl,-Bstatic -ltalloc -Wl,-Bdynamic -pie -o "$OUTPUT/libtallocprobe.so"

file "$OUTPUT/libproot.so"
"$NDK_BIN/llvm-readelf" -h "$OUTPUT/libproot.so" | grep -E 'Class:|Machine:'
"$NDK_BIN/llvm-readelf" -l "$OUTPUT/libproot.so" | grep -E 'Requesting program interpreter' || true
if "$NDK_BIN/llvm-readelf" -d "$OUTPUT/libproot.so" | grep -F 'libtalloc.so'; then
  echo "ERROR: PRoot unexpectedly retains a dynamic libtalloc dependency" >&2
  exit 1
fi
