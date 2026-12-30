@echo off
setlocal
rem FFXIII-2: the optimised NRO (PGO + LTO) from the profile in pgo-inplace. The shaders are built in, as in
rem ffxiii2_pgo_gen.bat: tools\renut_release_shaders.py does not know this game's shader file.
set "PATH=%PATH%;C:\devkitPro\msys2\usr\bin"
set "BUILD_DIR=%~dp0..\app\out\switch-pgo-use"
set "CMAKE_EXTRA=-DBANJO_PGO=use -DBANJO_SWITCH_LTO=ON -DBANJO_RENUT_RELEASE_SHADERS=OFF"
set "GUARD_FORMS=OFF"
set "IN_PLACE=ON"
if "%JOBS%"=="" set "JOBS=8"
call "%~dp0build_switch.bat" %*
