// Update-workflow test fixture (F5). Native Win32, no Qt — copied into
// temporary fixture trees by the test suites under two identities:
//
//  sonar-modern.exe (name contains "sonar-modern") — APPLICATION mode:
//    reads fixture-app.json next to the executable:
//      {"confirmPath":"<abs path>","version":"x.y.z"}
//    and, when both fields are present, writes a startup-confirmed.json
//    document to confirmPath (simulating the real application's F5 startup
//    confirmation) and exits 0. Missing/malformed config = silent no-op,
//    exit 0 (simulates an application that starts but does not confirm).
//
//  any other name (e.g. sonar-setup-9.9.9.exe) — INSTALLER mode:
//    SONAR_FIXTURE_INSTALLER_EXIT  process exit code (default 0; nonzero
//                                  simulates installer failure/cancellation)
//    SONAR_FIXTURE_INSTALLER_PROOF file path written with "ran" (proof the
//                                  installer actually executed)
//    SONAR_FIXTURE_INSTALLER_DIR   directory in which "new-version.txt" is
//                                  written (simulates the installer modifying
//                                  the installation, so rollback has work)
#include <windows.h>
#include <string>
#include <vector>
namespace {
std::wstring moduleDirectory(){
 wchar_t path[MAX_PATH]={};
 if(GetModuleFileNameW(nullptr,path,MAX_PATH)==0)return {};
 const std::wstring full(path,path+wcslen(path));
 const size_t slash=full.find_last_of(L"\\/");
 return slash==std::wstring::npos?std::wstring():full.substr(0,slash);
}
std::wstring baseNameLower(const std::wstring &path){
 const size_t slash=path.find_last_of(L"\\/");
 std::wstring name=slash==std::wstring::npos?path:path.substr(slash+1);
 for(wchar_t &ch:name)if(ch>=L'A'&&ch<=L'Z')ch+=32;
 return name;
}
bool writeFile(const std::wstring &path,const std::string &content){
 const HANDLE file=CreateFileW(path.c_str(),FILE_GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(file==INVALID_HANDLE_VALUE)return false;
 DWORD written=0;
 const BOOL ok=WriteFile(file,content.data(),static_cast<DWORD>(content.size()),&written,nullptr);
 CloseHandle(file);
 return ok&&written==content.size();
}
std::string widen(const std::wstring &value){
 if(value.empty())return {};
 const int size=WideCharToMultiByte(CP_UTF8,0,value.data(),static_cast<int>(value.size()),nullptr,0,nullptr,nullptr);
 if(size<=0)return {};
 std::string result(static_cast<size_t>(size),'\0');
 WideCharToMultiByte(CP_UTF8,0,value.data(),static_cast<int>(value.size()),result.data(),size,nullptr,nullptr);
 return result;
}
std::wstring readFile(const std::wstring &path){
 const HANDLE file=CreateFileW(path.c_str(),FILE_GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(file==INVALID_HANDLE_VALUE)return {};
 std::string text;
 char buffer[4096];
 DWORD read=0;
 while(ReadFile(file,buffer,sizeof(buffer),&read,nullptr)&&read>0)text.append(buffer,read);
 CloseHandle(file);
 const int size=MultiByteToWideChar(CP_UTF8,0,text.data(),static_cast<int>(text.size()),nullptr,0);
 if(size<=0)return {};
 std::wstring result(static_cast<size_t>(size),L'\0');
 MultiByteToWideChar(CP_UTF8,0,text.data(),static_cast<int>(text.size()),result.data(),size);
 return result;
}
std::wstring jsonField(const std::wstring &json,const std::wstring &key){
 const std::wstring token=L"\""+key+L"\":\"";
 const size_t start=json.find(token);
 if(start==std::wstring::npos)return {};
 const size_t from=start+token.size();
 const size_t end=json.find(L'\"',from);
 if(end==std::wstring::npos)return {};
 return json.substr(from,end-from);
}
int applicationMode(){
 const std::wstring config=readFile(moduleDirectory()+L"\\fixture-app.json");
 const std::wstring confirmPath=jsonField(config,L"confirmPath");
 const std::wstring version=jsonField(config,L"version");
 if(confirmPath.empty()||version.empty())return 0;
 SYSTEMTIME st;
 GetSystemTime(&st);
 wchar_t stamp[40];
 swprintf(stamp,40,L"%04u-%02u-%02uT%02u:%02u:%02u.%03uZ",st.wYear,st.wMonth,st.wDay,st.wHour,st.wMinute,st.wSecond,st.wMilliseconds);
 const std::string document="{"
  "\"schema\":1,"
  "\"version\":\""+widen(version)+"\","
  "\"timestampUtc\":\""+widen(stamp)+"\","
  "\"pid\":"+std::to_string(GetCurrentProcessId())+"}";
 writeFile(confirmPath,document);
 return 0;
}
int installerMode(){
 // Side effects first, exit code last: a zero exit code must NOT short-circuit
 // the proof/installation effects the tests assert on.
 int exitCode=0;
 wchar_t buffer[64]={};
 if(GetEnvironmentVariableW(L"SONAR_FIXTURE_INSTALLER_EXIT",buffer,64)>0){
  wchar_t *end=nullptr;
  const long code=wcstol(buffer,&end,10);
  if(end&&*end==L'\0'&&code>=0&&code<=1000)exitCode=static_cast<int>(code);
 }
 const std::wstring proof=[]{wchar_t b[32768]={};GetEnvironmentVariableW(L"SONAR_FIXTURE_INSTALLER_PROOF",b,32768);return std::wstring(b);}();
 if(!proof.empty())writeFile(proof,"ran");
 const std::wstring target=[]{wchar_t b[32768]={};GetEnvironmentVariableW(L"SONAR_FIXTURE_INSTALLER_DIR",b,32768);return std::wstring(b);}();
 if(!target.empty())writeFile(target+L"\\new-version.txt","installed-new-version");
 return exitCode;
}
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
 wchar_t path[MAX_PATH]={};
 GetModuleFileNameW(nullptr,path,MAX_PATH);
 const std::wstring self(path,path+wcslen(path));
 return baseNameLower(self).find(L"sonar-modern")!=std::wstring::npos?applicationMode():installerMode();
}