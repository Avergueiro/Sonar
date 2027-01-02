@echo off
call "%~dp0msvc-x64-env.cmd" || exit /b 1
cmake --preset windows-msvc-x64 -S "%~dp0.." || exit /b 1