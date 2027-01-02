@echo off
call "%~dp0msvc-x64-env.cmd" || exit /b 1
ctest --test-dir "%~dp0..\build" --output-on-failure || exit /b 1