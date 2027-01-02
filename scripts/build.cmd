@echo off
call "%~dp0msvc-x64-env.cmd" || exit /b 1
cmake --build "%~dp0..\build" --parallel 4 || exit /b 1