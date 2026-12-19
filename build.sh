#!/usr/bin/env bash
set -e

ROOT="$(pwd)"
NDK="${ANDROID_NDK_HOME:-$HOME/android-ndk-r26b}"

if [ ! -d "$NDK" ]; then
    echo "ANDROID_NDK_HOME not found: $NDK"
    exit 1
fi

mkdir -p include

if [ ! -f include/zygisk.hpp ] || ! grep -q "namespace zygisk" include/zygisk.hpp || grep -q '#include <core.hpp>' include/zygisk.hpp; then
    rm -f include/zygisk.hpp
    if [ ! -d third_party/zygisk-sample ]; then
        git clone --depth=1 https://github.com/topjohnwu/zygisk-module-sample.git third_party/zygisk-sample
    fi
    ZYGISK_HPP="$(find third_party/zygisk-sample -name zygisk.hpp | head -n 1)"
    if [ -z "$ZYGISK_HPP" ]; then
        echo "zygisk.hpp from sample not found"
        exit 1
    fi
    cp "$ZYGISK_HPP" include/zygisk.hpp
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

if readelf -d "$SO_PATH" 2>/dev/null | grep -q 'libshadowhook.so'; then
    SHLIB_PATH="$(find build -name 'libshadowhook.so' | head -n 1)"
    if [ -n "$SHLIB_PATH" ]; then
        cp "$SHLIB_PATH" out/hide_lsp_io/zygisk/libshadowhook.so
    fi
fi

cd out/hide_lsp_io
zip -r "$ROOT/hide_lsp_io.zip" .
