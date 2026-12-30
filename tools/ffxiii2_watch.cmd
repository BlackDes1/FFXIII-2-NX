@echo off
title FFXIII-2 watcher
if "%PYROOT%"=="" set "PYROOT=C:\Python314"
"%PYROOT%\python.exe" "%~dp0ffxiii2_watch.py"
pause
