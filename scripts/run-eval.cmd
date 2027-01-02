@echo off
rem run-eval.cmd — inicia o sonar-modern.exe com o ambiente correto (Qt/GStreamer/
rem vcpkg no PATH + plugins) e perfil isolado de avaliacao manual.
rem Mesma configuracao de app-smoke.ps1/run-app.cmd; nada do build e alterado.
set "BP=D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\build"
set SONAR_MODERN_PROFILE_DIR=%BP%\manual-evaluation-profile
set PATH=C:\Qt\6.12.0\msvc2022_64\bin;C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\bin;C:\vcpkg\installed\x64-windows\bin;%PATH%
set GST_PLUGIN_PATH=C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\lib\gstreamer-1.0
set GST_REGISTRY=%BP%\gst-registry-app.xml
set QT_FORCE_STDERR_LOGGING=1
set QML_DISABLE_DISK_CACHE=1
if not exist "%SONAR_MODERN_PROFILE_DIR%" mkdir "%SONAR_MODERN_PROFILE_DIR%"
"%BP%\sonar-modern.exe"
echo EXITCODE=%ERRORLEVEL%