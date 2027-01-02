#include <windows.h>
#include <shellapi.h>
#include <filesystem>
#include <string>
#include <stdexcept>
#include <vector>

namespace fs = std::filesystem;
static std::wstring quote(const std::wstring &s) {
    std::wstring out=L"\""; unsigned slashes=0;
    for (auto c:s) {
        if(c==L'\\') { ++slashes; continue; }
        out.append(slashes*(c==L'"'?2:1),L'\\');
        if(c==L'"') out+=L'\\';
        out+=c; slashes=0;
    }
    out.append(slashes*2,L'\\'); return out+L'"';
}
static std::wstring env(const wchar_t *name) {
    auto size=GetEnvironmentVariableW(name,nullptr,0);
    if(!size) return {};
    std::wstring value(size,L'\0');
    value.resize(GetEnvironmentVariableW(name,value.data(),size)); return value;
}
static void set(const wchar_t *name,const fs::path &value) {
    SetEnvironmentVariableW(name,value.c_str());
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int) {
    try {
        std::vector<wchar_t> module(32768);
        auto length=GetModuleFileNameW(nullptr,module.data(),DWORD(module.size()));
        if(!length || length==module.size()) throw std::runtime_error("Launcher path");
        const fs::path app=fs::path(std::wstring(module.data(),length)).parent_path();
        const fs::path root=app.parent_path(), gst=root/L"gstreamer";
        int argc=0; auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
        if(!argv) throw std::runtime_error("Arguments");
        fs::path profile=env(L"SONAR_MODERN_PROFILE_DIR");
        std::wstring arguments;
        for(int i=1;i<argc;++i) {
            if(std::wstring(argv[i])==L"--profile" && i+1<argc) profile=argv[++i];
            else arguments+=L" "+quote(argv[i]);
        }
        LocalFree(argv);
        if(profile.empty()) profile=root/L"profile";
        profile=fs::absolute(profile); fs::create_directories(profile);
        const auto exe=app/L"sonar-modern.exe";
        if(!fs::exists(exe)||!fs::exists(gst/L"bin")) throw std::runtime_error("Incomplete package");
        set(L"SONAR_MODERN_PROFILE_DIR",profile);
        SetEnvironmentVariableW(L"PATH",(app.wstring()+L";"+(gst/L"bin").wstring()+L";"+env(L"SystemRoot")+L"\\System32;"+env(L"SystemRoot")).c_str());
        set(L"QT_PLUGIN_PATH",app); set(L"QML_IMPORT_PATH",app/L"qml");
        SetEnvironmentVariableW(L"QT_QUICK_CONTROLS_STYLE",L"Basic");
        SetEnvironmentVariableW(L"QT_FORCE_STDERR_LOGGING",L"1");
        set(L"GST_PLUGIN_PATH_1_0",gst/L"lib/gstreamer-1.0");
        set(L"GST_PLUGIN_SYSTEM_PATH_1_0",gst/L"lib/gstreamer-1.0");
        set(L"GST_PLUGIN_SCANNER_1_0",gst/L"libexec/gstreamer-1.0/gst-plugin-scanner.exe");
        set(L"GST_REGISTRY_1_0",profile/L"gstreamer-registry.bin");
        std::wstring command=quote(exe.wstring())+arguments;
        STARTUPINFOW startup{sizeof(startup)}; PROCESS_INFORMATION process{};
        if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,app.c_str(),&startup,&process))
            throw std::runtime_error("CreateProcess");
        CloseHandle(process.hThread); CloseHandle(process.hProcess); return 0;
    } catch(...) {
        MessageBoxW(nullptr,L"Nao foi possivel abrir o Sonar. Mantenha o pacote completo e verifique a permissao de escrita na pasta do perfil.",L"Sonar Modern (provisional)",MB_OK|MB_ICONERROR);
        return 1;
    }
}
