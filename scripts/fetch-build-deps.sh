#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
deps="${NEUTRON_DEPS_ROOT:-$root/.deps}"
mkdir -p "$deps"/{stb,libusb}
cd "$deps"

download() {
  curl -fsSL --retry 3 "$1" -o "$2"
  echo "$3  $2" | sha256sum --check -
}

toolchain=llvm-mingw-20261117-ucrt-ubuntu-22.04-x86_64
download "https://github.com/mstorsjo/llvm-mingw/releases/download/20261117/$toolchain.tar.xz" toolchain.tar.xz e7a15a49a2ea95e9f3d8a9d0cfabe5052a4b10fb4777cc54de5a8c27b64bb701
mkdir -p llvm-mingw libtommath
tar -xf toolchain.tar.xz --strip-components=1 -C llvm-mingw
download https://codeload.github.com/libtom/libtommath/tar.gz/refs/tags/v1.3.0 tommath.tar.gz 6d099e93ff00fa9b18346f4bcd97dcc48c3e91286f7e16c4ac5515a7171c3149
tar -xf tommath.tar.gz --strip-components=1 -C libtommath
download https://github.com/libusb/libusb/releases/download/v1.0.27/libusb-1.0.27.7z libusb.7z 19835e290f46fab6bd8ce4be6ab7dc5209f1c04bad177065df485e51dc4118c8
7z x -y -olibusb libusb.7z >/dev/null
stb=https://raw.githubusercontent.com/nothings/stb/6b5799bae8a1fe3792691ef4b72ae26434c3e799
download "$stb/stb_image.h" stb/stb_image.h dfc2aadda6295f67f677587773f25e5bf8c8ad427ed0db7c518525c91e72e020
download "$stb/deprecated/stb_image_resize.h" stb/stb_image_resize.h 6a0e75adbabb48df9031c2e39ccd97437bb226fe31e7d4a01c7bf70a18d32ec6
download "$stb/stb_image_write.h" stb/stb_image_write.h 5d89edc8bffd848f3e138b2a1dbec67aadbed591894bde16ade7c83dc233af9b
