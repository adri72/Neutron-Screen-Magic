#!/usr/bin/env bash
set -euo pipefail
REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SOURCE_ROOT="$REPO_ROOT/src"
DEPS_ROOT="${NEUTRON_DEPS_ROOT:-$REPO_ROOT/.deps}"
TOOLCHAIN="${LLVM_MINGW_ROOT:-$DEPS_ROOT/llvm-mingw}"
LTM="${LIBTOMMATH_ROOT:-$DEPS_ROOT/libtommath}"
USB="${LIBUSB_ROOT:-$DEPS_ROOT/libusb}"
STB="${STB_ROOT:-$DEPS_ROOT/stb}"
OBJECTS="$REPO_ROOT/build"
OUTPUT="${NEUTRON_OUTPUT:-$REPO_ROOT/out/Portable/NeutronScreenMagic.exe}"
mkdir -p "$OBJECTS" "$(dirname "$OUTPUT")"
bash "$REPO_ROOT/scripts/version-header.sh" > "$OBJECTS/version.h"
for src in "$LTM/"*.c; do
  "$TOOLCHAIN/bin/x86_64-w64-mingw32-clang" -O2 -DMP_NO_FILE -I"$LTM" -c "$src" -o "$OBJECTS/$(basename "${src%.c}").o"
done
(cd "$SOURCE_ROOT" && "$TOOLCHAIN/bin/x86_64-w64-mingw32-windres" -I"$OBJECTS" -I. resource.rc -O coff -o "$OBJECTS/resource.o")
"$TOOLCHAIN/bin/x86_64-w64-mingw32-clang++" -std=c++20 -O2 -I"$OBJECTS" -municode -mwindows -I"$USB/include" -I"$LTM" -I"$STB" "$SOURCE_ROOT/main.cpp" "$OBJECTS/"*.o "$USB/MinGW64/static/libusb-1.0.dll.a" -licu -lwinhttp -lcomctl32 -lcomdlg32 -lshell32 -ladvapi32 -lbcrypt -lole32 -luuid -static-libgcc -static-libstdc++ -o "$OUTPUT"

OUT="$(dirname "$OUTPUT")"
dotnet publish "$REPO_ROOT/telemetry-helper/NeutronTelemetryHelper.csproj" -c Release -r win-x64 --self-contained true -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true -o "$REPO_ROOT/build/helper"
cp "$REPO_ROOT/build/helper/NeutronTelemetryHelper.exe" "$OUT/"
cp "$USB/MinGW64/dll/libusb-1.0.dll" "$OUT/"
{
  cat "$REPO_ROOT/README.txt"
  printf '\r\n===== MIT License =====\r\n\r\n'
  sed 's/\r*$/\r/' "$REPO_ROOT/LICENSE"
  for license in "$REPO_ROOT"/LICENSES/*.txt; do
    [[ "$license" == */PawnIO-* ]] && continue
    printf '\r\n===== %s =====\r\n\r\n' "$(basename "$license")"
    sed 's/\r*$/\r/' "$license"
  done
} > "$OUT/README.txt"
echo "Built portable runtime in $OUT"
