#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

NDK="${ANDROID_NDK_HOME:-${ANDROID_NDK_ROOT:-}}"
if [[ -z "$NDK" && -n "${ANDROID_HOME:-}" ]]; then
  NDK="$ANDROID_HOME/ndk/27.2.12479018"
fi
[[ -d "$NDK" ]] || { echo "Android NDK not found; set ANDROID_NDK_HOME" >&2; exit 2; }
export ANDROID_NDK_HOME="$NDK" ANDROID_NDK_ROOT="$NDK"
export CMAKE_POLICY_VERSION_MINIMUM="${CMAKE_POLICY_VERSION_MINIMUM:-3.5}"
export RUSTFLAGS="${RUSTFLAGS:-} -C link-arg=-Wl,-z,max-page-size=16384"

git submodule update --init --recursive engine/nexium
[[ -f engine/nexium/nexium-android/Cargo.toml ]] || { echo "Pinned NeXium Android crate is missing" >&2; exit 3; }

if ! command -v cargo-ndk >/dev/null 2>&1; then
  cargo install cargo-ndk --locked
fi

BOOST_STAGE="${RUNNER_TEMP:-${TMPDIR:-/tmp}}/sweatch-boost-headers"
mkdir -p "$BOOST_STAGE"
if [[ -d /usr/include/boost ]]; then
  ln -sfn /usr/include/boost "$BOOST_STAGE/boost"
  export BOOST_ROOT="$BOOST_STAGE"
fi

# Cargo must run from the NeXium workspace; the Sweatch root has no Cargo.toml.
cd "$ROOT/engine/nexium"
cargo ndk -t arm64-v8a --platform 26 build --release -p nexium-android

HOST_TAG="linux-x86_64"
READELF="$NDK/toolchains/llvm/prebuilt/$HOST_TAG/bin/llvm-readelf"
[[ -x "$READELF" ]] || { echo "llvm-readelf missing in NDK" >&2; exit 4; }
LIB="$ROOT/engine/nexium/target/aarch64-linux-android/release/libnexium_android.so"
[[ -f "$LIB" ]] || { echo "NeXium Android library was not produced: $LIB" >&2; exit 5; }

UNRESOLVED="$("$READELF" --dyn-syms "$LIB" | awk '$7 == "UND" {print $8}' | grep -c 'Dynarmic' || true)"
if [[ "$UNRESOLVED" != "0" ]]; then
  echo "Unresolved Dynarmic symbols: $UNRESOLVED" >&2
  "$READELF" --dyn-syms "$LIB" | awk '$7 == "UND" {print $8}' | grep 'Dynarmic' || true
  exit 6
fi

BAD_ALIGN="$("$READELF" -l "$LIB" | awk '$1 == "LOAD" {print $NF}' | grep -cv '0x4000' || true)"
if [[ "$BAD_ALIGN" != "0" ]]; then
  echo "NeXium ELF LOAD segments are not all 16 KiB aligned" >&2
  "$READELF" -l "$LIB" | grep LOAD || true
  exit 7
fi

STAGE="$ROOT/app/src/main/jniLibs/arm64-v8a"
mkdir -p "$STAGE"
install -m 0644 "$LIB" "$STAGE/libnexium_android.so"
install -m 0644 "$NDK/toolchains/llvm/prebuilt/$HOST_TAG/sysroot/usr/lib/aarch64-linux-android/libc++_shared.so" "$STAGE/libc++_shared.so"

echo "NeXium Android ARM64 library staged:"
file "$STAGE/libnexium_android.so"
sha256sum "$STAGE/libnexium_android.so" "$STAGE/libc++_shared.so"
