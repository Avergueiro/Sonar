@echo off
rem --\
rem sonar-open.cmd - dev wrapper used by scripts\register-file-associations.ps1
rem so Windows "Open with" / file associations can be validated WITHOUT an
rem install. Unlike sonar-dev.cmd it NEVER kills running instances: a second
rem launch with file arguments hands the paths to the running instance over
rem the existing single-instance socket (the production forwarding path), or a
rem fresh instance opens them once its library is ready.
rem Environment mirrors sonar-dev.cmd (Qt/GStreamer/TagLib PATH, GST registry)
rem but leaves SONAR_MODERN_PROFILE_DIR unset -> the REAL user library.
set "BP=D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\build"
set "PATH=C:\Qt\6.12.0\msvc2022_64\bin;C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\bin;C:\vcpkg\installed\x64-windows\bin;%PATH%"
set "GST_PLUGIN_PATH=C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\lib\gstreamer-1.0"
set "GST_REGISTRY=%BP%\gst-registry-app.xml"
set "QML_DISABLE_DISK_CACHE=1"
start "" "%BP%\sonar-modern.exe" %*