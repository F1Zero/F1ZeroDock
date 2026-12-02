@echo off
rem ============================================================
rem  Compila F1Zero Dock (x64, estatico /MT, sin DLLs)
rem    build\F1ZeroDock.exe        el dock
rem    build\F1ZeroDock-Setup.exe  instalador (lleva el dock dentro)
rem  Requiere Visual Studio 2022 o Build Tools 2022 con C++
rem ============================================================
setlocal
cd /d "%~dp0"
set "VSPATH="
for %%e in (BuildTools Community Professional Enterprise) do call :buscavs "%%e"
if not defined VSPATH (
  echo [ERROR] No se encontro Visual Studio 2022 con C++.
  exit /b 1
)
call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if not exist build mkdir build
set "CFLAGS=/nologo /O2 /MT /utf-8 /EHsc /std:c++17 /W3 /DUNICODE /D_UNICODE /Fo:build\"
set "LFLAGS=/SUBSYSTEM:WINDOWS /OPT:REF /OPT:ICF /MANIFEST:EMBED"
rc /nologo /fo build\app.res src\app.rc || exit /b 1
cl %CFLAGS% /Fe:build\F1ZeroDock.exe src\main.cpp build\app.res /link %LFLAGS% || exit /b 1
rem --- instalador (lleva el .exe incrustado) ---
rc /nologo /fo build\setup.res src\setup.rc || exit /b 1
cl %CFLAGS% /Fe:build\F1ZeroDock-Setup.exe src\setup.cpp build\setup.res /link %LFLAGS% || exit /b 1
echo === OK: build\F1ZeroDock.exe y build\F1ZeroDock-Setup.exe ===
exit /b 0

:buscavs
if defined VSPATH exit /b 0
if exist "%ProgramFiles%\Microsoft Visual Studio\2022\%~1\VC\Auxiliary\Build\vcvars64.bat" set "VSPATH=%ProgramFiles%\Microsoft Visual Studio\2022\%~1"
if defined VSPATH exit /b 0
if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\%~1\VC\Auxiliary\Build\vcvars64.bat" set "VSPATH=%ProgramFiles(x86)%\Microsoft Visual Studio\2022\%~1"
exit /b 0
