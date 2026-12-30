# Prebuilt PC tools (Windows x64)

The ones for Linux and macOS are made by `.github/workflows/host-tools.yml` with `tools/gh/build_host_tools.sh`; the
builder downloads them (`tools/gh/host_tools.json`).

`tools/gh/build_switch.ps1` builds only the Switch version, so it does not compile the PC tools of the code and shader
chain: they are here, built from this repository's own sources (no game data in any of them). They need the
Microsoft Visual C++ runtime (the build script installs it when it is missing).

| file | built from | used for | licence |
|---|---|---|---|
| `rexglue.exe`, `rexruntime.dll` | `sdk/` (the ReXGlue SDK fork), Release, clang 22 for the MSVC ABI | the code generator: PowerPC → C++ | BSD-3-Clause (`sdk/LICENSE`) and the licences of `sdk/thirdparty` |
| `XenosRecomp.exe` | `app/thirdparty/reblue-XenosRecomp` (reNut's XenosRecomp with this port's changes), Release | Xenos shaders → HLSL → SPIR-V (with DXC: `dxcompiler.dll` / `dxil.dll` from its `thirdparty/dxc-bin`) | MIT |
| `spirv-cross.exe` | [SPIRV-Cross](https://github.com/KhronosGroup/SPIRV-Cross) (main, 2026-11-04), MSYS2 clang64 (`tools/deko3d_build_tools.sh`) | SPIR-V → GLSL for deko3d | Apache-2.0 |
| `uam.exe` | `app/thirdparty/uam` (with the console's patches), MSYS2 clang64 (cache tag bnx7), static (`tools/deko3d_build_tools.sh`) | GLSL → deko3d shader code (the shader cache and the host shaders) | zlib, MIT, MPL-2.0 (`app/thirdparty/uam`) |
| `args_late.exe` | `tools/args_late.cpp`, MSYS2 clang64, static | the last step on the generated code (arguments in registers) | GPL-3.0 |
| `fnv1a64.dll` | `tools/fnv1a64.c`, MSYS2 clang64 | the shader cache's keys, faster than in Python | GPL-3.0 |
| `glslangValidator.exe` | `sdk/thirdparty/glslang` (`tools/build_glslang.bat`) | the host shaders' SPIR-V check in the Switch build | BSD-3-Clause and others |

SHA-256:

```text
2b5ee8122b634365ce37d2b24c062f964e822382e557182c480a2290bfcf2a65  rexglue.exe
f467ec6b32a6aa4dc62939e25bf7ceef46614f47e91283dd298723dbe63c0806  rexruntime.dll
97b9d322de22190be530f477ba2d0cef33a1080071112a036c5c5cbb1234aca9  XenosRecomp.exe
b21a4b5a3a90b8be8af0d4994c3452cd18cce99f6db096a6ae18b0baba2167d6  spirv-cross.exe
0a6db56ddd288ed3b0e2c1b0438c12f1dcea51d931164c7d2bc0ab7c38a7952d  uam.exe
da47739b44ee71ada5213302d30d021336e56a0121527f9e70429e77fccbfbe0  glslangValidator.exe
19d4b17b712912a43a35cf1c5eb128ea8499f4bebe97480aa668187100201bd5  args_late.exe
20f0c2494075d319ae66fcd7197d1e789c5ff9a5d85dca27f21d39ab9aecba1e  fnv1a64.dll
```

Licences: `spirv-cross.exe` is Apache-2.0 (`LICENSE-Apache-2.0.txt` here); the others' licence files are next to their
sources in this repository (`sdk/LICENSE`, `app/thirdparty/reblue-XenosRecomp/LICENSE.md`, `app/thirdparty/uam`,
`sdk/thirdparty/glslang/LICENSE.txt`).

To build them yourself instead: the PC build of this tree (`tools/ffxiii2_pc_job.ps1`, Visual Studio 2022 Build Tools
+ LLVM clang 20) makes `rexglue.exe`, `rexruntime.dll` and `XenosRecomp.exe`; `tools/deko3d_build_tools.sh` (devkitPro's
MSYS2 with clang64) makes `spirv-cross.exe` and `uam.exe`; `tools/build_glslang.bat` makes `glslangValidator.exe`.
Then copy them here.
