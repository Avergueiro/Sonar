@echo off
rem Abre o Sonar de desenvolvimento (build mais recente) para testes manuais.
rem Fecha instancias antigas primeiro para evitar o bloqueio de instancia unica.
taskkill /IM sonar-modern.exe /F >nul 2>&1
timeout /t 1 /nobreak >nul
set "BP=D:\Projetos\Apps\Sonar Player\Sonar-Cline\windows-project\build"
set "PATH=C:\Qt\6.12.0\msvc2022_64\bin;C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\bin;C:\vcpkg\installed\x64-windows\bin;%PATH%"
set "GST_PLUGIN_PATH=C:\Users\ArthurWork\AppData\Local\Programs\gstreamer\1.0\mingw_x86_64\lib\gstreamer-1.0"
set "GST_REGISTRY=%BP%\gst-registry-app.xml"
rem Sem SONAR_MODERN_PROFILE_DIR: usa o perfil real (sua biblioteca/configuracoes).
set "QML_DISABLE_DISK_CACHE=1"
rem Argumentos extras (caminhos de arquivo do "Abrir com" do Windows) sao repassados ao app.
start "" "%BP%\sonar-modern.exe" %*