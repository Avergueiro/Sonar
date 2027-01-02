@echo off
set "BP=D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\build"
set SONAR_MODERN_PROFILE_DIR=%BP%\run-profile
set PATH=C:\Qt\6.12.0\msvc2022_64\bin;C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\bin;C:\vcpkg\installed\x64-windows\bin;%PATH%
set GST_PLUGIN_PATH=C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\lib\gstreamer-1.0
set GST_REGISTRY=%BP%\gst-registry-app.xml
set QT_FORCE_STDERR_LOGGING=1
set QT_DEBUG_PLUGINS=1
set QML_DISABLE_DISK_CACHE=1
"%BP%\sonar-modern.exe" > "%BP%\app-stdout3.log" 2> "%BP%\app-stderr3.log"
echo EXITCODE=%ERRORLEVEL% > "%BP%\app-exitcode3.txt"