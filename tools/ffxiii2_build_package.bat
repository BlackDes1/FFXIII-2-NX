@echo off
rem FFXIII-2: builds the NRO, compiles the shader cache (deko3d_shaders.bin) on the PC and puts both into
rem dist\switch\ffxiii2-nx. The NRO before is kept as ffxiii2_previous.nro.
rem Optional: copy pipeline_list.bin from the SD card (switch\ffxiii2-nx) to out\console\ first; it holds the exact
rem shaders your play asked for. The lists in app\config\ffxiii2\pipeline_lists are of the old renderer (version 4).
setlocal enabledelayedexpansion
cd /d "%~dp0.."
if "%PYROOT%"=="" set "PYROOT=C:\Python314"
set "DIST=dist\switch\ffxiii2-nx"
call tools\build_switch.bat || goto fail
"%PYROOT%\python.exe" tools\hook_bypass_check.py || goto fail
if exist "%DIST%\ffxiii2.nro" copy /y "%DIST%\ffxiii2.nro" "%DIST%\ffxiii2_previous.nro" >nul || goto fail
copy /y app\out\switch\renut.nro "%DIST%\ffxiii2.nro" >nul || goto fail
set "LISTS="
for %%f in (app\config\ffxiii2\pipeline_lists\*.bin) do set "LISTS=!LISTS! --list %%f"
if exist out\console\pipeline_list.bin set "LISTS=!LISTS! --list out\console\pipeline_list.bin"
"%PYROOT%\python.exe" tools\deko3d_variant_cache.py !LISTS! --shipped-only --res-copies --generic --out "%DIST%\deko3d_shaders.bin" || goto fail
echo DONE: copy ffxiii2.nro and deko3d_shaders.bin from %DIST% to the SD card.
if not defined FFXIII2_NOPAUSE pause
exit /b 0
:fail
echo FAILED: see the lines above.
if not defined FFXIII2_NOPAUSE pause
exit /b 1
