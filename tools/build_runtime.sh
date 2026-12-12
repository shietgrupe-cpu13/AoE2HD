#!/usr/bin/env bash
set -euo pipefail
llvm="$ANDROID_HOME/ndk/28.2.13676358/toolchains/llvm/prebuilt/linux-x86_64/bin"
rt=upstream/recomp/runtime
mkdir -p bundle/{archive,jni,core} build/redirect
# Match the provider alias generation in the pinned recompapp/CMakeLists.txt.
sed -nE 's/^BR_(EGL|GL)\(((egl|gl)[A-Z][A-Za-z0-9]+)\).*/#define \2 br_gpu.\2/p' \
  "$rt/gles_calls.inc" > build/redirect/gles_redirect.h
test "$(grep -c '^BR_' "$rt/gles_calls.inc")" = "$(wc -l < build/redirect/gles_redirect.h)"
common=(--target=aarch64-linux-android24 -fno-strict-aliasing -fwrapv
        -Wno-unused-label -ffunction-sections -fdata-sections -I"$rt" -Iinclude)
units=(android_perfhint com gles_queue hardware_input recomp_diag recomp_profile win32_archive x86_flags
       d3d9_ffp d3d9_formats d3d9_object d3d9_present d3d9_resource d3d9_stream
       gles_blob_cache gles_extensions gles_platform)
for mode in archive jni; do
    sources=()
    for unit in "${units[@]}"; do sources+=("$rt/$unit.c"); done
    sources+=(src/recomp/win32_extra.c src/graphics/texture_upload.c)
    if [[ $mode == jni ]]; then
        flags=(-O3 -fPIC -DRECOMP_PACKAGED_GPU=1 -Ibuild/redirect)
        sources+=("$rt/gles_provider.c")
    else
        flags=(-O2 -Wno-unused-variable -Wno-unused-but-set-variable)
    fi
    for src in "${sources[@]}"; do
        name=$(basename "$src" .c)
        obj="bundle/$mode/$name.o"
        ccache "$llvm/clang" "${common[@]}" "${flags[@]}" -c "$src" -o "$obj"
        readelf -h "$obj" | grep -q AArch64
    done
    "$llvm/llvm-nm" --defined-only "bundle/$mode/win32_extra.o" > "build/$mode-symbols"
    for sym in GetSystemTime GetTickCount64 CompareFileTime MulDiv; do
        grep -q " T imp_kernel32__$sym$" "build/$mode-symbols"
    done
done
# Keep the packed-provider objects independent from system GLES symbols.
"$llvm/llvm-nm" -u bundle/jni/*.o > build/jni-undefined
if grep -E ' U (egl|gl)[A-Z]' build/jni-undefined; then exit 1; fi
cp build/android-arm64/export/*.a bundle/core/
test "$(find bundle/core -name '*.a' | wc -l)" = 4
test -s bundle/core/liblan_discovery.a
cp upstream/LICENSE bundle/LICENSE
cp LICENSES/MojoShader-zlib.txt bundle/core/
ccache --show-stats
cd bundle
echo "$GITHUB_SHA" > REVISION
sha256sum archive/*.o jni/*.o core/* LICENSE REVISION > SHA256SUMS
sha256sum -c SHA256SUMS
