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
LINK=(); [ -n "$MAC" ] || LINK=(-DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc" -DCMAKE_SHARED_LINKER_FLAGS="-static-libstdc++ -static-libgcc")

cfg() { cmake -S "$1" -B "$W/$2" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 ${LINK[@]+"${LINK[@]}"} "${@:3}"; }
clone() {  # url commit folder
    [ -d "$3/.git" ] || git init -q "$3"
    git -C "$3" fetch -q --depth 1 "$1" "$2" && git -C "$3" checkout -q FETCH_HEAD
}

echo "== uam"
cfg "$ROOT/app/thirdparty/uam" uam
cmake --build "$W/uam" --target uam_tool
cp "$W/uam/uam" "$OUT/"

echo "== args_late"
"$CXX" -std=c++20 -O2 ${MAC:+-mmacosx-version-min=${MACOSX_DEPLOYMENT_TARGET:-13.3}} $([ -n "$MAC" ] || echo -static-libstdc++ -static-libgcc) \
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
cfg "$W/xenos-src" xenos -DXENOS_RECOMP_RENUT=ON -DXENOS_RECOMP_DXIL=OFF -DCMAKE_BUILD_RPATH="$RPATH" -DCMAKE_SKIP_BUILD_RPATH=OFF \
    -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON -DCMAKE_INSTALL_RPATH="$RPATH"
cmake --build "$W/xenos" --target XenosRecomp
cp "$W/xenos/XenosRecomp/XenosRecomp" "$OUT/"
if [ -n "$MAC" ]; then cp "$W/dxc-bin/lib/$A/libdxcompiler.dylib" "$OUT/"; else cp "$W/dxc-bin/lib/$A/libdxcompiler.so" "$OUT/"; fi

echo "== rexglue"
cfg "$ROOT/sdk" sdk -DREXGLUE_HEADLESS_TOOL=ON -DREXGLUE_OUTPUT_IN_BUILD=ON -DREXGLUE_ENABLE_TRACY=OFF \
    -DREXGLUE_ENABLE_PERF_COUNTERS=OFF -DCMAKE_C_FLAGS="$FLAGS" -DCMAKE_CXX_FLAGS="$FLAGS"
cmake --build "$W/sdk" --target rexglue
cp "$W"/sdk/out/rexglue "$OUT/"
cp "$W"/sdk/out/librexruntime.* "$OUT/"

strip ${MAC:+-x} "$OUT"/{uam,args_late,spirv-cross,glslangValidator,XenosRecomp,rexglue} "$OUT"/librexruntime.*
if [ -n "$MAC" ]; then codesign -f -s - "$OUT"/*; fi   # a changed program needs a new (ad hoc) signature on Apple Silicon

echo "== each program starts"
cd "$OUT"
./uam --version
./spirv-cross --help >/dev/null 2>&1 || [ $? -le 1 ]
./glslangValidator --version | head -1
./rexglue --help >/dev/null
printf '#version 460\nlayout(location=0) out vec4 c; void main(){c=vec4(1.0);}\n' > "$W/t.frag"
./glslangValidator -V "$W/t.frag" -o "$W/t.spv" >/dev/null && ./spirv-cross "$W/t.spv" --version 460 --output "$W/t.glsl"
./uam -s frag -o "$W/t.dksh" "$W/t.glsl" && test -s "$W/t.dksh"
ls -la "$OUT"
