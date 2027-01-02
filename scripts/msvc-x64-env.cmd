@echo off
rem Sonar Windows Phase 0 — MSVC x64 build environment (process-scoped only).
rem SDK roots default to the exact paths from SDK_DISCOVERY.md; override by
rem pre-setting the variables before calling this script.
if not defined SONAR_QT_ROOT set "SONAR_QT_ROOT=C:\Qt\6.12.0\msvc2022_64"
if not defined SONAR_GSTREAMER_ROOT set "SONAR_GSTREAMER_ROOT=C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64"
if not defined SONAR_TAGLIB_ROOT set "SONAR_TAGLIB_ROOT=C:\vcpkg\installed\x64-windows"
if not defined SONAR_NINJA set "SONAR_NINJA=C:\Qt\Tools\Ninja\ninja.exe"
if not defined SONAR_VCVARS set "SONAR_VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if not defined SONAR_CMAKE set "SONAR_CMAKE=C:\Qt\Tools\CMake_64\bin"
call "%SONAR_VCVARS%" >nul || (echo vcvars64 failed & exit /b 1)
set "PATH=%SONAR_CMAKE%;%PATH%"
echo [env] QT=%SONAR_QT_ROOT%
echo [env] GST=%SONAR_GSTREAMER_ROOT%
echo [env] TAGLIB=%SONAR_TAGLIB_ROOT%
echo [env] NINJA=%SONAR_NINJA%