#!/usr/bin/env bash
set -e

ROOT="$(pwd)"
NDK="${ANDROID_NDK_HOME:-$HOME/android-ndk-r26b}"

if [ ! -d "$NDK" ]; then
    echo "ANDROID_NDK_HOME not found: $NDK"
    exit 1
fi

mkdir -p include
if [ ! -f include/zygisk.hpp ]; then
    curl -L "https://raw.githubusercontent.com/topjohnwu/Magisk/master/native/src/include/zygisk.hpp" -o include/zygisk.hpp
fi

if [ ! -d third_party/shadowhook ]; then
    mkdir -p third_party
    git clone --depth=1 https://github.com/bytedance/android-inline-hook.git third_party/shadowhook
fi
grep -rl -- '-Werror' third_party/shadowhook | xargs -r sed -i 's/-Werror//g'

cmake -S . -B build \
    -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI=arm64-v8a \
    -DANDROID_PLATFORM=android-29 \
    -DCMAKE_BUILD_TYPE=Release

cmake --build build -j

SO_PATH="$(find build -name 'libhide_lsp_io.so' | head -n 1)"
if [ -z "$SO_PATH" ]; then
    echo "libhide_lsp_io.so not found"
    exit 1
fi

rm -rf out
mkdir -p out/hide_lsp_io/zygisk
cp module.prop out/hide_lsp_io/
cp "$SO_PATH" out/hide_lsp_io/zygisk/arm64-v8a.so

cd out/hide_lsp_io
zip -r "$ROOT/hide_lsp_io.zip" .
