#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DEPS_ROOT="${NEUTRON_DEPS_ROOT:-$REPO_ROOT/.deps}"
TOOLCHAIN_ROOT="${LLVM_MINGW_ROOT:-$DEPS_ROOT/llvm-mingw}"
LIBUSB_ROOT="${LIBUSB_ROOT:-$DEPS_ROOT/libusb}"
LTM_ROOT="${LIBTOMMATH_ROOT:-$DEPS_ROOT/libtommath}"
STB_ROOT="${STB_ROOT:-$DEPS_ROOT/stb}"
IMAGEMAGICK="${IMAGEMAGICK:-magick}"

CC="$TOOLCHAIN_ROOT/bin/x86_64-w64-mingw32-clang"
CXX="$TOOLCHAIN_ROOT/bin/x86_64-w64-mingw32-clang++"
WINDRES="$TOOLCHAIN_ROOT/bin/x86_64-w64-mingw32-windres"
OBJ="$REPO_ROOT/build"
OUT="$REPO_ROOT/out/Portable"

for required in "$CC" "$CXX" "$WINDRES" \
  "$LIBUSB_ROOT/include/libusb.h" \
  "$LIBUSB_ROOT/MinGW64/static/libusb-1.0.dll.a" \
  "$LIBUSB_ROOT/MinGW64/dll/libusb-1.0.dll" \
  "$LTM_ROOT/tommath.h" "$STB_ROOT/stb_image.h"; do
  if [[ ! -e "$required" ]]; then
    echo "Missing dependency: $required" >&2
    echo "Populate .deps or set the dependency environment variables documented in this script." >&2
    exit 1
  fi
done

mkdir -p "$OBJ" "$OUT/LICENSES" "$OUT/Source/assets"
rm -f "$OBJ"/*.o "$OUT/NeutronScreenMagic.exe"

if ! command -v "$IMAGEMAGICK" >/dev/null 2>&1; then
  IMAGEMAGICK=convert
fi

"$IMAGEMAGICK" -size 512x512 xc:none \
  -fill '#07102c' -draw 'roundrectangle 76,22 436,490 70,70' \
  -fill '#0b3f9f' -stroke '#f5d28c' -strokewidth 12 -draw 'roundrectangle 100,46 412,466 48,48' \
  -stroke none -fill '#ff287f' -draw 'circle 342,116 381,116' \
  -fill white -draw 'polygon 146,386 238,386 238,274 184,274 280,124 280,238 356,238 244,404 244,300 196,300' \
  -stroke '#f5a623' -strokewidth 18 -draw 'line 126,418 386,418' \
  -define icon:auto-resize=256,128,64,48,32,24,16 "$REPO_ROOT/assets/neutron-screen.ico"

(cd "$REPO_ROOT/src" && "$WINDRES" -I. resource.rc -O coff -o "$OBJ/resource.o")

for source in "$LTM_ROOT"/*.c; do
  name="$(basename "${source%.c}")"
  "$CC" -O2 -DMP_NO_FILE -I"$LTM_ROOT" -c "$source" -o "$OBJ/$name.o"
done

"$CXX" -std=c++20 -O2 -municode -mwindows \
  -I"$LIBUSB_ROOT/include" -I"$LTM_ROOT" -I"$STB_ROOT" \
  "$REPO_ROOT/src/main.cpp" "$OBJ"/*.o \
  "$LIBUSB_ROOT/MinGW64/static/libusb-1.0.dll.a" \
  -lcomctl32 -lcomdlg32 -lshell32 -ladvapi32 -lbcrypt -lole32 -luuid \
  -static-libgcc -static-libstdc++ -o "$OUT/NeutronScreenMagic.exe"

cp "$LIBUSB_ROOT/MinGW64/dll/libusb-1.0.dll" "$OUT/"
cp "$REPO_ROOT/NOTICE.txt" "$OUT/"
cp "$REPO_ROOT/src/"* "$OUT/Source/"
cp "$REPO_ROOT/scripts/build-windows.sh" "$OUT/Source/"
cp "$REPO_ROOT/assets/neutron-screen-icon.svg" "$OUT/Source/assets/"
cp "$REPO_ROOT/LICENSES/"*.txt "$OUT/LICENSES/"

dotnet publish "$REPO_ROOT/telemetry-helper/NeutronTelemetryHelper.csproj" \
  -c Release -r win-x64 --self-contained true \
  -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true \
  -o "$REPO_ROOT/telemetry-helper/publish"
cp "$REPO_ROOT/telemetry-helper/publish/NeutronTelemetryHelper.exe" "$OUT/"

if [[ -f "$REPO_ROOT/PawnIO_setup.exe" ]]; then
  cp "$REPO_ROOT/PawnIO_setup.exe" "$OUT/"
else
  echo "PawnIO_setup.exe not found; copy the official PawnIO setup utility into the repository root before packaging." >&2
fi

echo "Built $OUT/NeutronScreenMagic.exe"

