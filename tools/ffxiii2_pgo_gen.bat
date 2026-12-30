@echo off
rem FFXIII-2: the instrumented NRO for a new PGO profile (docs/building.md, step 1). Next: play it on the console (opening
rem battle, New Bodhum), copy its pgo folder to out\console\pgo_streams, python tools/pgo_merge.py out/console/pgo_streams pgo-inplace,
rem then tools\ffxiii2_pgo_use.bat.
setlocal
set "PATH=%PATH%;C:\devkitPro\msys2\usr\bin"
set "BUILD_DIR=%~dp0..\app\out\switch-pgo-gen"
set "CMAKE_EXTRA=-DBANJO_PGO=generate -DBANJO_SWITCH_LTO=ON"
set "GUARD_FORMS=OFF"
set "IN_PLACE=ON"
if "%JOBS%"=="" set "JOBS=8"
call "%~dp0build_switch.bat" %*
