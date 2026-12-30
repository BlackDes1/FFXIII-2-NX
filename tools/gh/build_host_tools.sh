#!/usr/bin/env bash
# The PC tools of the builder for Linux and macOS, built from this repository's sources (no game data in any of them):
# rexglue (PowerPC -> C++), XenosRecomp + DXC (Xenos shaders -> SPIR-V), spirv-cross (-> GLSL), uam (GLSL -> Switch GPU
# code), glslangValidator (the host shaders' check) and args_late (the last step on the generated code).
# The Windows ones are in tools/gh/bin. build_switch.py downloads the finished archive for your system; this script is
# what makes it (.github/workflows/host-tools.yml), and what you run for a system that has none.
#
#   tools/gh/build_host_tools.sh [output folder]      default: .tools/host
# Needs: git, CMake 3.25+, Ninja, Python 3, clang 19 or newer (CC / CXX name another one).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="${1:-$ROOT/.tools/host}"
W="${HOST_WORK:-$ROOT/work/host_tools}"
export CC="${CC:-clang}" CXX="${CXX:-clang++}"
SPIRV_CROSS=41c2648c7d1d45b9c97922af2f6ad75e26802c29   # KhronosGroup/SPIRV-Cross
DXC_BIN=12395e36295f950361ca842d8cc461492412facc       # renderbag/dxc-bin: Microsoft's compiler for Linux and macOS

case "$(uname -s)" in Darwin) MAC=1 ;; Linux) MAC= ;; *) echo "only Linux and macOS; Windows uses tools/gh/bin" >&2; exit 1 ;; esac
case "$(uname -m)" in x86_64|amd64) A=x64 FLAGS=-march=x86-64-v2 ;; arm64|aarch64) A=arm64 FLAGS=-march=armv8-a ;;
    *) echo "no compiler for $(uname -m)" >&2; exit 1 ;; esac
mkdir -p "$OUT" "$W"
OUT="$(cd "$OUT" && pwd)"

cfg() { cmake -S "$1" -B "$W/$2" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 "${@:3}"; }
clone() {  # url commit folder
    [ -d "$3/.git" ] || git init -q "$3"
    git -C "$3" fetch -q --depth 1 "$1" "$2" && git -C "$3" checkout -q FETCH_HEAD
}

echo "== uam"
cfg "$ROOT/app/thirdparty/uam" uam
cmake --build "$W/uam" --target uam_tool
cp "$W/uam/uam" "$OUT/"

echo "== zstd, fnv1a64"
cfg "$ROOT/app/thirdparty/reblue-XenosRecomp/thirdparty/zstd/build/cmake" zstd -DZSTD_BUILD_PROGRAMS=ON -DZSTD_BUILD_SHARED=OFF \
    -DZSTD_BUILD_TESTS=OFF -DZSTD_PROGRAMS_LINK_SHARED=OFF
cmake --build "$W/zstd" --target zstd
cp "$W/zstd/programs/zstd" "$OUT/"
"$CC" -O2 -shared -fPIC "$ROOT/tools/fnv1a64.c" -o "$OUT/fnv1a64.so"

echo "== args_late"
"$CXX" -std=c++20 -O2 ${MAC:+-mmacosx-version-min=${MACOSX_DEPLOYMENT_TARGET:-13.3}} \
    -I "$ROOT/sdk/thirdparty/fmt/include" "$ROOT/tools/args_late.cpp" -o "$OUT/args_late"

echo "== spirv-cross"
clone https://github.com/KhronosGroup/SPIRV-Cross.git $SPIRV_CROSS "$W/spirv-cross-src"
cfg "$W/spirv-cross-src" spirv-cross -DSPIRV_CROSS_ENABLE_TESTS=OFF -DSPIRV_CROSS_SHARED=OFF -DSPIRV_CROSS_ENABLE_C_API=OFF
cmake --build "$W/spirv-cross" --target spirv-cross
cp "$W/spirv-cross/spirv-cross" "$OUT/"

echo "== glslangValidator"
cfg "$ROOT/sdk/thirdparty/glslang" glslang -DENABLE_OPT=OFF -DGLSLANG_TESTS=OFF -DBUILD_SHARED_LIBS=OFF -DENABLE_GLSLANG_BINARIES=ON \
    -DENABLE_HLSL=OFF -DGLSLANG_ENABLE_INSTALL=OFF
cmake --build "$W/glslang" --target glslangValidator
cp "$W/glslang/StandAlone/glslangValidator" "$OUT/"

echo "== XenosRecomp"
clone https://github.com/renderbag/dxc-bin.git $DXC_BIN "$W/dxc-bin"
rm -rf "$W/xenos-src" && cp -R "$ROOT/app/thirdparty/reblue-XenosRecomp" "$W/xenos-src"
rm -rf "$W/xenos-src/thirdparty/dxc-bin" && cp -R "$W/dxc-bin" "$W/xenos-src/thirdparty/dxc-bin"
RPATH='$ORIGIN'; [ -z "$MAC" ] || RPATH='@loader_path'
cfg "$W/xenos-src" xenos -DBUILD_SHARED_LIBS=OFF -DXENOS_RECOMP_RENUT=ON -DXENOS_RECOMP_DXIL=OFF -DCMAKE_BUILD_RPATH="$RPATH" -DCMAKE_SKIP_BUILD_RPATH=OFF \
    -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON -DCMAKE_INSTALL_RPATH="$RPATH"
cmake --build "$W/xenos" --target XenosRecomp
cp "$W/xenos/XenosRecomp/XenosRecomp" "$OUT/"
if [ -n "$MAC" ]; then cp "$W/dxc-bin/lib/$A/libdxcompiler.dylib" "$OUT/"; else cp "$W/dxc-bin/lib/$A/libdxcompiler.so" "$OUT/"; fi
cp "$W/dxc-bin/bin/$A/dxc-$([ -n "$MAC" ] && echo macos || echo linux)" "$OUT/dxc.bin"   # the renderer's own shaders are HLSL
printf '%s\n' '#!/bin/sh' 'D="$(cd "$(dirname "$0")" && pwd)"' 'export LD_LIBRARY_PATH="$D" DYLD_LIBRARY_PATH="$D"' 'exec "$D/dxc.bin" "$@"' > "$OUT/dxc"
chmod +x "$OUT/dxc" "$OUT/dxc.bin"

echo "== rexglue"
cfg "$ROOT/sdk" sdk -DREXGLUE_HEADLESS_TOOL=ON -DREXGLUE_OUTPUT_IN_BUILD=ON -DREXGLUE_ENABLE_TRACY=OFF \
    -DREXGLUE_ENABLE_PERF_COUNTERS=OFF -DCMAKE_C_FLAGS="$FLAGS" -DCMAKE_CXX_FLAGS="$FLAGS"
cmake --build "$W/sdk" --target rexglue
cp "$W"/sdk/out/rexglue "$OUT/"
cp "$W"/sdk/out/librexruntime.* "$OUT/"

strip ${MAC:+-x} "$OUT"/{uam,zstd,args_late,spirv-cross,glslangValidator,XenosRecomp,rexglue} "$OUT"/librexruntime.*
if [ -n "$MAC" ]; then   # a changed program needs a new (ad hoc) signature on Apple Silicon
    for f in "$OUT"/{uam,zstd,args_late,spirv-cross,glslangValidator,XenosRecomp,rexglue,dxc.bin} "$OUT"/*.dylib "$OUT"/fnv1a64.so; do codesign -f -s - "$f"; done
fi

echo "== Python 3.14 with the modules the scripts use, CMake and Ninja"
rm -rf "$W/python" "$OUT/python"
command -v uv >/dev/null || python3 -m pip install -q uv || python3 -m pip install -q --break-system-packages uv
UV="$(command -v uv || echo "python3 -m uv")"
$UV python install 3.14 --install-dir "$W/python"
cp -R "$(ls -d "$W"/python/cpython-3.14*/ | head -1)" "$OUT/python"
"$OUT/python/bin/python3" -m pip install -q --break-system-packages --no-warn-script-location 'xxhash>=3.5' 'zstandard>=0.25' 'pillow>=11.3' \
    'cmake==3.31.6' 'ninja==1.13.0'
rm -rf "$OUT"/python/lib/python3.14/test "$OUT"/python/share
find "$OUT/python" -name __pycache__ -type d -prune -exec rm -rf {} +

echo "== each program starts"
cd "$OUT"
./uam --version
./spirv-cross --help >/dev/null 2>&1 || [ $? -le 1 ]
./glslangValidator --version | head -1
./zstd --version
python/bin/python3 -c 'import cmake, ninja, xxhash, zstandard, PIL, os, subprocess, ctypes; from compression import zstd
subprocess.run([os.path.join(cmake.CMAKE_BIN_DIR, "cmake"), "--version"], check=True); subprocess.run([os.path.join(ninja.BIN_DIR, "ninja"), "--version"], check=True)
ctypes.CDLL("./fnv1a64.so").fnv1a64'
./rexglue --help >/dev/null
printf '#version 460\nlayout(location=0) out vec4 c; void main(){c=vec4(1.0);}\n' > "$W/t.frag"
./glslangValidator -V "$W/t.frag" -o "$W/t.spv" >/dev/null && ./spirv-cross "$W/t.spv" --version 460 --output "$W/t.glsl"
printf 'float4 main(float4 p : SV_Position) : SV_Target { return p; }\n' > "$W/t.hlsl"
./dxc -T ps_6_0 -E main -spirv -Fo "$W/h.spv" "$W/t.hlsl" && ./spirv-cross "$W/h.spv" --version 460 >/dev/null
./uam -s frag -o "$W/t.dksh" "$W/t.glsl" && test -s "$W/t.dksh"
echo "== and the code generator works (a tiny program of our own)"
python/bin/python3 "$ROOT/tools/tests/tiny_xex.py" ./rexglue "$W/tiny"
mkdir -p "$W/none"; ./XenosRecomp "$W/none" "$W/none.cpp" "$ROOT/app/thirdparty/reblue-XenosRecomp/XenosRecomp/shader_common.h" >/dev/null || [ $? -le 2 ]
ls -la "$OUT"
