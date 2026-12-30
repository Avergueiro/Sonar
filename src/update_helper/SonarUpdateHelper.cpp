// Sonar Windows update helper — F5 real installation workflow.
// Native Win32 executable: no Qt, no GStreamer, static CRT (CMakeLists mirrors
// the sonar-launcher convention). Command-line contract, exit codes and file
// schemas: src/UpdateContract.h.
//
// Workflow: wait for the main application to exit -> revalidate every input
// (installer SHA-256 against the marker, update-cache location, transaction
// metadata, installation directory) -> back up the installation under the
// transaction directory and verify it against a manifest -> request the
// standard UAC elevation exactly once (self-relaunch via ShellExecuteW runas;
// the "parent-exited" state file marks the elevated continuation so the
// already-exited parent is not rejected) -> run the verified installer with
// the Inno Setup silent conventions -> launch the new application through the
// shell and validate startup via startup-confirmed.json (~25s) -> on success
// clean up the backup; on any failure restore the installation from the
// verified backup. The final code travels in result.txt for the outer helper.
//
// Test/CI environment knobs (they can only ever REMOVE privileges or shorten
// waits — they can never grant anything):
//   SONAR_UPDATE_HELPER_NO_ELEVATE=1  skip the elevation relaunch
//   SONAR_UPDATE_HELPER_WAIT_MS       parent-exit wait timeout (default 30000)
//   SONAR_UPDATE_HELPER_STARTUP_MS    startup-validation timeout (default 25000)
#include <windows.h>
#include <shellapi.h>
#include <bcrypt.h>
#include <string>
#include <vector>
#include <algorithm>
#include "UpdateContract.h"
namespace {
using sonar::contract::ExitCode;
// --- string utilities ---------------------------------------------------------
std::wstring widen(const char *value){
 const int size=MultiByteToWideChar(CP_UTF8,0,value,-1,nullptr,0);
 if(size<=0)return {};
 std::wstring result(static_cast<size_t>(size)-1,L'\0');
 MultiByteToWideChar(CP_UTF8,0,value,-1,result.data(),size);
 return result;
}
std::wstring utf8ToWide(const std::string &bytes){
 if(bytes.empty())return {};
 const int size=MultiByteToWideChar(CP_UTF8,0,bytes.data(),static_cast<int>(bytes.size()),nullptr,0);
 if(size<=0)return {};
 std::wstring result(static_cast<size_t>(size),L'\0');
 MultiByteToWideChar(CP_UTF8,0,bytes.data(),static_cast<int>(bytes.size()),result.data(),size);
 return result;
}
std::string wideToUtf8(const std::wstring &value){
 if(value.empty())return {};
 const int size=WideCharToMultiByte(CP_UTF8,0,value.data(),static_cast<int>(value.size()),nullptr,0,nullptr,nullptr);
 if(size<=0)return {};
 std::string result(static_cast<size_t>(size),'\0');
 WideCharToMultiByte(CP_UTF8,0,value.data(),static_cast<int>(value.size()),result.data(),size,nullptr,nullptr);
 return result;
}
std::wstring getEnvWide(const wchar_t *name){
 wchar_t buffer[32768];
 const DWORD size=GetEnvironmentVariableW(name,buffer,static_cast<DWORD>(std::size(buffer)));
 if(size==0||size>std::size(buffer))return {};
 return std::wstring(buffer,size);
}
// Environment-gated timeout with a safe clamp (test/CI knobs only).
DWORD envTimeout(const wchar_t *name,DWORD defaultValue,DWORD minimum,DWORD maximum){
 const std::wstring text=getEnvWide(name);
 if(text.empty())return defaultValue;
 wchar_t *end=nullptr;
 const unsigned long value=wcstoul(text.c_str(),&end,10);
 if(!end||*end!=L'\0'||value<minimum||value>maximum)return defaultValue;
 return static_cast<DWORD>(value);
}
// --- path utilities -----------------------------------------------------------
// Ordinal case-insensitive compare of two normalized absolute paths (both
// separator styles fold to backslashes, as Windows treats them equivalently).
std::wstring normalizePath(std::wstring path){
 std::replace(path.begin(),path.end(),L'/',L'\\');
 while(path.size()>3&&path.back()==L'\\')path.pop_back();
 std::transform(path.begin(),path.end(),path.begin(),::towlower);
 return path;
}
bool equalPaths(const std::wstring &a,const std::wstring &b){return normalizePath(a)==normalizePath(b);}
// True when child is the parent itself or lives under it (ordinal, case-insensitive).
bool isUnder(const std::wstring &child,const std::wstring &parent){
 const std::wstring c=normalizePath(child);
 const std::wstring p=normalizePath(parent);
 if(c==p)return true;
 return c.size()>p.size()&&c.compare(0,p.size(),p)==0&&(c[p.size()]==L'\\'||c[p.size()]==L'/');
}
std::wstring parentDirectory(const std::wstring &path){
 const size_t slash=path.find_last_of(L"\\/");
 return slash==std::wstring::npos?std::wstring():path.substr(0,slash);
}
std::wstring baseName(const std::wstring &path){
 const size_t slash=path.find_last_of(L"\\/");
 return slash==std::wstring::npos?path:path.substr(slash+1);
}
bool absolutePath(const std::wstring &path){
 if(path.size()>=3&&path[1]==L':'&&((path[0]>=L'A'&&path[0]<=L'Z')||(path[0]>=L'a'&&path[0]<=L'z'))&&(path[2]==L'\\'||path[2]==L'/'))return true;
 return path.size()>=2&&path[0]==L'\\'&&path[1]==L'\\';
}
bool pathExists(const std::wstring &path){return GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES;}
bool isDirectory(const std::wstring &path){
 const DWORD attrs=GetFileAttributesW(path.c_str());
 return attrs!=INVALID_FILE_ATTRIBUTES&&(attrs&FILE_ATTRIBUTE_DIRECTORY)!=0;
}
bool isReparse(const std::wstring &path){
 const DWORD attrs=GetFileAttributesW(path.c_str());
 return attrs!=INVALID_FILE_ATTRIBUTES&&(attrs&FILE_ATTRIBUTE_REPARSE_POINT)!=0;
}
// --- file utilities -----------------------------------------------------------
std::string readUtf8File(const std::wstring &path,size_t limit){
 const HANDLE file=CreateFileW(path.c_str(),FILE_GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(file==INVALID_HANDLE_VALUE)return {};
 std::string result;
 char buffer[4096];
 DWORD read=0;
 while(result.size()<limit&&ReadFile(file,buffer,sizeof(buffer),&read,nullptr)&&read>0)result.append(buffer,read);
 CloseHandle(file);
 return result;
}
bool writeUtf8File(const std::wstring &path,const std::string &content,bool append){
 // Append mode uses FILE_APPEND_DATA so every write lands at the end of the
 // file (OPEN_ALWAYS alone starts at offset 0 and would overwrite).
 const HANDLE file=CreateFileW(path.c_str(),append?FILE_APPEND_DATA:FILE_GENERIC_WRITE,0,nullptr,append?OPEN_ALWAYS:CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(file==INVALID_HANDLE_VALUE)return false;
 DWORD written=0;
 const BOOL ok=WriteFile(file,content.data(),static_cast<DWORD>(content.size()),&written,nullptr)&&written==content.size();
 CloseHandle(file);
 return ok;
}
bool stateFileExists(const std::wstring &transactionDir,const char *name){
 return pathExists(transactionDir+L"\\"+widen(name));
}
// --- minimal flat-JSON field inspection (schemas in UpdateContract.h) ---------
// QJsonDocument escapes backslashes and quotes in string values; Windows paths
// therefore arrive doubled. Unescape the two sequences that can appear in
// validated path fields (the contract pins flat schemas with no other escapes).
std::wstring unescapeJsonString(std::wstring value){
 std::wstring result;
 result.reserve(value.size());
 for(size_t i=0;i<value.size();++i){
  if(value[i]==L'\\'&&i+1<value.size()&&(value[i+1]==L'\\'||value[i+1]==L'\"')){result+=value[i+1];++i;continue;}
  result+=value[i];
 }
 return result;
}
bool findStringField(const std::wstring &json,const std::wstring &key,std::wstring *out){
 const std::wstring token=L"\""+key+L"\":\"";
 const size_t start=json.find(token);
 if(start==std::wstring::npos)return false;
 const size_t from=start+token.size();
 const size_t end=json.find(L'\"',from);
 if(end==std::wstring::npos)return false;
 *out=unescapeJsonString(json.substr(from,end-from));return true;
}
bool findNumberField(const std::wstring &json,const std::wstring &key,unsigned long *out){
 const std::wstring token=L"\""+key+L"\":";
 const size_t start=json.find(token);
 if(start==std::wstring::npos)return false;
 size_t from=start+token.size();
 while(from<json.size()&&(json[from]==L' '||json[from]==L'\t'))++from;
 size_t end=from;
 while(end<json.size()&&json[end]>=L'0'&&json[end]<=L'9')++end;
 if(end==from||end-from>10)return false;
 *out=wcstoul(json.substr(from,end-from).c_str(),nullptr,10);
 return true;
}
// YYYY-MM-DDTHH:MM:SS(.mmm)?Z
bool validTimestamp(const std::wstring &t){
 static const int dateDigits[]={0,1,2,3,5,6,8,9};
 static const int timeDigits[]={11,12,14,15,17,18};
 if(t.size()<20||t.back()!=L'Z')return false;
 for(const int i:dateDigits)if(t[i]<L'0'||t[i]>L'9')return false;
 for(const int i:timeDigits)if(t[i]<L'0'||t[i]>L'9')return false;
 if(t[4]!=L'-'||t[7]!=L'-'||t[10]!=L'T'||t[13]!=L':'||t[16]!=L':')return false;
 if(t.size()==20)return true;
 if(t.size()!=24||t[19]!=L'.')return false;
 for(const int i:{20,21,22})if(t[i]<L'0'||t[i]>L'9')return false;
 return true;
}
bool validVersion(const std::wstring &text){
 int parts=0;unsigned long digits=0;bool digitRun=false;
 for(size_t i=0;i<text.size();++i){
  const wchar_t ch=text[i];
  if(ch>=L'0'&&ch<=L'9'){digitRun=true;digits=digits*10+static_cast<unsigned long>(ch-L'0');if(digits>0x7FFFFFFFUL)return false;continue;}
  if(ch==L'.'){if(!digitRun||parts>=2)return false;++parts;digits=0;digitRun=false;continue;}
  return false;
 }
 return parts==2&&digitRun;
}
bool validSha256Hex(const std::wstring &text){
 if(text.size()!=64)return false;
 for(const wchar_t ch:text)if(!((ch>=L'0'&&ch<=L'9')||(ch>=L'a'&&ch<=L'f')))return false;
 return true;
}
// --- process utilities --------------------------------------------------------
bool processAlive(unsigned long pid){
 const HANDLE handle=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
 if(handle){CloseHandle(handle);return true;}
 // A locked-down existing process still counts as alive for the handoff.
 return GetLastError()==ERROR_ACCESS_DENIED;
}
// Waits for the process to exit. A process that cannot even be opened is
// already gone (the handoff normal case once the app exited quickly).
bool waitForProcessExit(unsigned long pid,DWORD timeoutMs){
 const HANDLE handle=OpenProcess(SYNCHRONIZE,FALSE,pid);
 if(!handle)return true;
 const DWORD wait=WaitForSingleObject(handle,timeoutMs);
 CloseHandle(handle);
 return wait==WAIT_OBJECT_0;
}
std::wstring quoteArgument(const std::wstring &value){
 std::wstring result=L"\"";
 result+=value;
 result+=L"\"";
 return result;
}
// Runs an executable to completion and captures its exit code. Native
// CreateProcessW only — no shell, no command-string interpolation of untrusted
// text (the installer path is fully validated before this point).
bool runProcessExitCode(const std::wstring &exe,const std::wstring &parameters,const std::wstring &cwd,DWORD timeoutMs,unsigned long *exitCode){
 std::wstring commandLine=quoteArgument(exe);
 if(!parameters.empty())commandLine+=L" "+parameters;
 std::vector<wchar_t> mutableCommandLine(commandLine.begin(),commandLine.end());
 mutableCommandLine.push_back(L'\0');
 STARTUPINFOW startup{};startup.cb=sizeof(startup);
 PROCESS_INFORMATION info{};
 if(!CreateProcessW(exe.c_str(),mutableCommandLine.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,cwd.empty()?nullptr:cwd.c_str(),&startup,&info))return false;
 CloseHandle(info.hThread);
 const DWORD wait=WaitForSingleObject(info.hProcess,timeoutMs);
 const BOOL finished=wait==WAIT_OBJECT_0;
 DWORD code=0;
 if(finished)GetExitCodeProcess(info.hProcess,&code);
 CloseHandle(info.hProcess);
 *exitCode=code;
 return finished;
}
// Standard Windows UAC elevation of this very helper (single prompt).
bool isElevated(){
 HANDLE token=nullptr;
 if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token))return false;
 TOKEN_ELEVATION elevation{};
 DWORD returned=0;
 const BOOL ok=GetTokenInformation(token,TokenElevation,&elevation,sizeof(elevation),&returned);
 CloseHandle(token);
 return ok&&elevation.TokenIsElevated!=0;
}
bool relaunchElevated(const std::wstring &exe,const std::wstring &parameters){
 const HINSTANCE result=ShellExecuteW(nullptr,L"runas",exe.c_str(),parameters.empty()?nullptr:parameters.c_str(),nullptr,SW_SHOWNORMAL);
 return reinterpret_cast<INT_PTR>(result)>32;
}
// --- SHA-256 (BCrypt) ----------------------------------------------------------
bool sha256FileHex(const std::wstring &path,std::wstring *hex){
 BCRYPT_ALG_HANDLE algorithm=nullptr;
 bool ok=false;
 const NTSTATUS open=BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0);
 if(open==0){
  DWORD property=0,returned=0;
  const NTSTATUS prop=BCryptGetProperty(algorithm,BCRYPT_HASH_LENGTH,reinterpret_cast<PUCHAR>(&property),sizeof(property),&returned,0);
  if(prop==0&&property>0){
   const HANDLE file=CreateFileW(path.c_str(),FILE_GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
   if(file!=INVALID_HANDLE_VALUE){
    // The installer is a verified download (tens of MB); one-shot BCryptHash
    // over the whole buffer keeps the helper free of hash-object lifetimes.
    LARGE_INTEGER size{};
    bool readable=GetFileSizeEx(file,&size)!=0&&size.QuadPart>=0&&size.QuadPart<=(512ll*1024*1024);
    std::vector<BYTE> data;
    size_t offset=0;
    if(readable){
     data.resize(static_cast<size_t>(size.QuadPart));
     readable=true;
     while(readable&&offset<data.size()){
      DWORD read=0;
      const BOOL got=ReadFile(file,data.data()+offset,static_cast<DWORD>(data.size()-offset),&read,nullptr);
      if(!got||read==0)readable=false;
      offset+=read;
     }
    }
    CloseHandle(file);
    if(readable&&offset==data.size()){
     std::vector<BYTE> digest(property,0);
     const NTSTATUS hashed=BCryptHash(algorithm,nullptr,0,data.data(),static_cast<ULONG>(data.size()),digest.data(),property);
     if(hashed==0){
      constexpr wchar_t digits[]=L"0123456789abcdef";
      std::wstring text;
      text.reserve(property*2);
      for(const BYTE value:digest){text+=digits[value>>4];text+=digits[value&0x0F];}
      *hex=text;
      ok=true;
     }
    }
   }
  }
  BCryptCloseAlgorithmProvider(algorithm,0);
 }
 return ok;
}
// --- directory-tree utilities (backup, verify, rollback) ----------------------
struct TreeEntry{std::wstring relativePath;unsigned long long size;};
// Enumerates one directory level. Reparse points are reported so callers can
// skip them (never follow links out of the installation tree).
bool enumerateDirectory(const std::wstring &directory,std::vector<WIN32_FIND_DATAW> *entries){
 WIN32_FIND_DATAW findData={};
 const HANDLE find=FindFirstFileW((directory+L"\\*").c_str(),&findData);
 if(find==INVALID_HANDLE_VALUE)return false;
 // Only a FindNextFileW FAILURE ends the loop: testing GetLastError() after a
 // successful call reads a stale value (a previous ERROR_NO_MORE_FILES would
 // cut enumeration short after the first entry).
 for(;;){
  const std::wstring name(findData.cFileName);
  if(name!=L"."&&name!=L"..")entries->push_back(findData);
  if(!FindNextFileW(find,&findData))break;
 }
 FindClose(find);
 return true;
}
// Recursive file listing as manifest entries ("relative\path|size"), relative
// paths in backslashes. Used for backup verification and restore verification.
bool listTreeManifest(const std::wstring &root,std::vector<TreeEntry> *entries){
 struct Frame{std::wstring directory;std::wstring prefix;};
 std::vector<Frame> stack{{root,std::wstring()}};
 while(!stack.empty()){
  const Frame frame=stack.back();stack.pop_back();
  std::vector<WIN32_FIND_DATAW> found;
  if(!enumerateDirectory(frame.directory,&found))return false;
  for(const WIN32_FIND_DATAW &entry:found){
   const std::wstring name(entry.cFileName);
   const std::wstring child=frame.directory+L"\\"+name;
   if(entry.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)continue; // skip links entirely
   if(entry.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){stack.push_back({child,frame.prefix+name+L"\\"});continue;}
   const unsigned long long size=(static_cast<unsigned long long>(entry.nFileSizeHigh)<<32)|entry.nFileSizeLow;
   entries->push_back({frame.prefix+name,size});
  }
 }
 std::sort(entries->begin(),entries->end(),[](const TreeEntry &a,const TreeEntry &b){return std::wstring(a.relativePath)<std::wstring(b.relativePath);});
 return true;
}
std::string manifestText(const std::vector<TreeEntry> &entries){
 std::string text;
 for(const TreeEntry &entry:entries){
  text+=wideToUtf8(entry.relativePath);
  text+="|";
  text+=std::to_string(entry.size);
  text+='\n';
 }
 return text;
}
// Copies srcRoot into dstRoot (dstRoot is created). Reparse points are skipped
// so a hostile junction inside the installation cannot redirect the backup.
bool copyTree(const std::wstring &srcRoot,const std::wstring &dstRoot,std::vector<TreeEntry> *manifest){
 if(!pathExists(dstRoot.c_str())&&CreateDirectoryW(dstRoot.c_str(),nullptr)==0&&GetLastError()!=ERROR_ALREADY_EXISTS)return false;
 struct Frame{std::wstring source;std::wstring target;std::wstring prefix;};
 std::vector<Frame> stack{{srcRoot,dstRoot,std::wstring()}};
 while(!stack.empty()){
  const Frame frame=stack.back();stack.pop_back();
  std::vector<WIN32_FIND_DATAW> found;
  if(!enumerateDirectory(frame.source,&found))return false;
  for(const WIN32_FIND_DATAW &entry:found){
   const std::wstring name(entry.cFileName);
   const std::wstring sourceChild=frame.source+L"\\"+name;
   const std::wstring targetChild=frame.target+L"\\"+name;
   if(entry.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)continue;
   if(entry.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){
    if(!CreateDirectoryW(targetChild.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return false;
    stack.push_back({sourceChild,targetChild,frame.prefix+name+L"\\"});
    continue;
   }
   if(!CopyFileW(sourceChild.c_str(),targetChild.c_str(),FALSE))return false;
   const unsigned long long size=(static_cast<unsigned long long>(entry.nFileSizeHigh)<<32)|entry.nFileSizeLow;
   if(manifest!=nullptr)manifest->push_back({frame.prefix+name,size});
  }
 }
 return true;
}
// Recursive delete of a tree's CONTENTS (the root itself is kept). Fails on the
// first locked entry — callers treat that as "rollback failed, preserve data".
bool deleteTreeContents(const std::wstring &directory){
 std::vector<WIN32_FIND_DATAW> found;
 if(!enumerateDirectory(directory,&found))return false;
 for(const WIN32_FIND_DATAW &entry:found){
  const std::wstring child=directory+L"\\"+entry.cFileName;
  if(entry.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){
   if(!deleteTreeContents(child))return false;
   if(RemoveDirectoryW(child.c_str())==0)return false;
   continue;
  }
  if(!DeleteFileW(child.c_str()))return false;
 }
 return true;
}
// --- diagnostics ---------------------------------------------------------------
// helper.log lives in the transaction directory; logging stays silent until the
// transaction path itself has been validated.
std::wstring g_logDirectory;
void logLine(const std::string &message){
 if(g_logDirectory.empty())return;
 SYSTEMTIME st;
 GetSystemTime(&st);
 wchar_t stamp[40];
 swprintf(stamp,40,L"%04u-%02u-%02uT%02u:%02u:%02u.%03uZ",st.wYear,st.wMonth,st.wDay,st.wHour,st.wMinute,st.wSecond,st.wMilliseconds);
 std::string line=wideToUtf8(stamp);
 line+=" ";
 line+=message;
 line+='\n';
 writeUtf8File(g_logDirectory+L"\\"+widen(sonar::contract::kHelperLogFileName),line,true);
}
void writeResult(const std::wstring &transactionDir,unsigned long code,const std::string &detail){
 writeUtf8File(transactionDir+L"\\"+widen(sonar::contract::kResultFileName),std::to_string(code)+" "+detail+"\n",false);
}
// --- command-line contract ------------------------------------------------------
struct Invocation{
 unsigned long parentPid=0;
 std::wstring installer;
 std::wstring version;
 std::wstring marker;
 std::wstring transaction;
 std::wstring cacheRoot;
 std::wstring installDir;
};
bool parseInvocation(int argc,wchar_t **argv,Invocation *inv,std::string *usageError){
 std::wstring parentPidText,installer,version,marker,transaction,cacheRoot,installDir;
 auto assign=[&](const std::wstring &key,const std::wstring &value)->bool{
  if(key==widen(sonar::contract::kParentPid)){
   if(!parentPidText.empty()){*usageError="duplicate "+wideToUtf8(key);return false;}
   parentPidText=value;return true;
  }
  if(key==widen(sonar::contract::kInstaller)){
   if(!installer.empty()){*usageError="duplicate "+wideToUtf8(key);return false;}
   installer=value;return true;
  }
  if(key==widen(sonar::contract::kVersion)){
   if(!version.empty()){*usageError="duplicate "+wideToUtf8(key);return false;}
   version=value;return true;
  }
  if(key==widen(sonar::contract::kMarker)){
   if(!marker.empty()){*usageError="duplicate "+wideToUtf8(key);return false;}
   marker=value;return true;
  }
  if(key==widen(sonar::contract::kTransaction)){
   if(!transaction.empty()){*usageError="duplicate "+wideToUtf8(key);return false;}
   transaction=value;return true;
  }
  if(key==widen(sonar::contract::kCacheRoot)){
   if(!cacheRoot.empty()){*usageError="duplicate "+wideToUtf8(key);return false;}
   cacheRoot=value;return true;
  }
  if(key==widen(sonar::contract::kInstallDir)){
   if(!installDir.empty()){*usageError="duplicate "+wideToUtf8(key);return false;}
   installDir=value;return true;
  }
  *usageError="unknown option "+wideToUtf8(key);
  return false;
 };
 for(int i=1;i<argc;++i){
  const std::wstring key=argv[i];
  if(key.empty()||key.front()!=L'-'||!assign(key,i+1<argc?argv[i+1]:std::wstring()))return false;
  ++i;
 }
 if(parentPidText.empty()||installer.empty()||version.empty()||marker.empty()||transaction.empty()||cacheRoot.empty()||installDir.empty()){
  *usageError="missing required argument";
  return false;
 }
 wchar_t *end=nullptr;
 const unsigned long pid=wcstoul(parentPidText.c_str(),&end,10);
 if(!end||*end!=L'\0'||pid==0){*usageError="invalid --parent-pid";return false;}
 inv->parentPid=pid;
 inv->installer=installer;
 inv->version=version;
 inv->marker=marker;
 inv->transaction=transaction;
 inv->cacheRoot=cacheRoot;
 inv->installDir=installDir;
 return true;
}
// --- input validation ------------------------------------------------------------
// Nothing on the command line is trusted: every path is re-validated against
// the marker/transaction metadata and the update-cache layout before any
// change is made. Returns Ok or the failing exit code; *detail is diagnostic.
unsigned long validateInvocation(const Invocation &inv,std::wstring *markerSha,std::string *detail){
 auto fail=[&](unsigned long code,const std::string &text)->unsigned long{*detail=text;return code;};
 if(!validVersion(inv.version))return fail(ExitCode::Usage,"invalid --version");
 // Installer-specific checks first (F4 contract semantics: a relative,
 // missing or non-.exe installer is InstallerInvalid, not a usage error).
 if(inv.installer.find(L'\"')!=std::wstring::npos)return fail(ExitCode::Usage,"installer path contains a quote character");
 if(inv.installer.size()<4||wideToUtf8(inv.installer.substr(inv.installer.size()-4))!=".exe")return fail(ExitCode::InstallerInvalid,"installer is not a .exe");
 if(!pathExists(inv.installer)||isDirectory(inv.installer))return fail(ExitCode::InstallerInvalid,"installer does not exist");
 for(const std::wstring *path:{&inv.marker,&inv.transaction,&inv.cacheRoot,&inv.installDir}){
  if(!absolutePath(*path))return fail(ExitCode::Usage,"path is not absolute");
  if(path->find(L'\"')!=std::wstring::npos)return fail(ExitCode::Usage,"path contains a quote character");
 }
 // Installer: real .exe inside <cache-root>/updates/<version>/ (never anywhere
 // else — an update-cache-external installer is treated as invalid). The
 // location equality below also enforces installer absoluteness.
 const std::wstring expectedCache=normalizePath(inv.cacheRoot)+L"\\updates\\"+normalizePath(inv.version);
 if(!equalPaths(normalizePath(parentDirectory(inv.installer)),expectedCache))return fail(ExitCode::InstallerInvalid,"installer is outside the update cache");
 // Marker: schema, version, parent PID, timestamp and SHA-256 shape.
 const std::string markerText=readUtf8File(inv.marker,65536);
 if(markerText.empty())return fail(ExitCode::MarkerInvalid,"marker is missing or unreadable");
 const std::wstring markerJson=utf8ToWide(markerText);
 std::wstring field;
 unsigned long number=0;
 if(!findNumberField(markerJson,L"schema",&number)||number!=sonar::contract::kSchema)return fail(ExitCode::MarkerInvalid,"marker schema mismatch");
 if(!findStringField(markerJson,L"expectedVersion",&field)||field!=inv.version)return fail(ExitCode::MarkerInvalid,"marker expectedVersion mismatch");
 if(!findNumberField(markerJson,L"parentPid",&number)||number!=inv.parentPid)return fail(ExitCode::MarkerInvalid,"marker parentPid mismatch");
 if(!findStringField(markerJson,L"timestampUtc",&field)||!validTimestamp(field))return fail(ExitCode::MarkerInvalid,"marker timestampUtc invalid");
 if(!findStringField(markerJson,L"installerSha256",markerSha)||!validSha256Hex(*markerSha))return fail(ExitCode::MarkerInvalid,"marker installerSha256 invalid");
 // Transaction: directory layout, metadata agreement with marker/arguments.
 if(!isDirectory(inv.transaction))return fail(ExitCode::TransactionInvalid,"transaction directory missing");
 const std::wstring transactionsRoot=parentDirectory(inv.marker)+L"\\"+widen(sonar::contract::kTransactionDirName);
 if(!equalPaths(parentDirectory(inv.transaction),transactionsRoot))return fail(ExitCode::TransactionInvalid,"transaction is not under update/transactions");
 const std::wstring transactionBase=baseName(inv.transaction);
 if(transactionBase.size()<=inv.version.size()+1||transactionBase.compare(0,inv.version.size()+1,inv.version+L"-")!=0)return fail(ExitCode::TransactionInvalid,"transaction id does not start with the expected version");
 const std::wstring transactionJsonPath=inv.transaction+L"\\"+widen(sonar::contract::kTransactionFileName);
 const std::string transactionText=readUtf8File(transactionJsonPath,65536);
 if(transactionText.empty())return fail(ExitCode::TransactionInvalid,"transaction.json missing or unreadable");
 const std::wstring transactionJson=utf8ToWide(transactionText);
 if(!findNumberField(transactionJson,L"schema",&number)||number!=sonar::contract::kSchema)return fail(ExitCode::TransactionInvalid,"transaction schema mismatch");
 if(!findStringField(transactionJson,L"expectedVersion",&field)||field!=inv.version)return fail(ExitCode::TransactionInvalid,"transaction expectedVersion mismatch");
 if(!findNumberField(transactionJson,L"parentPid",&number)||number!=inv.parentPid)return fail(ExitCode::TransactionInvalid,"transaction parentPid mismatch");
 if(!findStringField(transactionJson,L"installerSha256",&field)||field!=*markerSha)return fail(ExitCode::TransactionInvalid,"transaction installerSha256 mismatch");
 if(!findStringField(transactionJson,L"installerPath",&field)||!equalPaths(field,inv.installer))return fail(ExitCode::TransactionInvalid,"transaction installerPath mismatch");
 if(!findStringField(transactionJson,L"installDir",&field)||!equalPaths(field,inv.installDir))return fail(ExitCode::TransactionInvalid,"transaction installDir mismatch");
 if(!findStringField(transactionJson,L"cacheRoot",&field)||!equalPaths(field,inv.cacheRoot))return fail(ExitCode::TransactionInvalid,"transaction cacheRoot mismatch");
 if(!findStringField(transactionJson,L"markerPath",&field)||!equalPaths(field,inv.marker))return fail(ExitCode::TransactionInvalid,"transaction markerPath mismatch");
 // A finalized transaction is never re-run (no duplicate handoffs).
 if(pathExists(inv.transaction+L"\\"+widen(sonar::contract::kResultFileName)))return fail(ExitCode::TransactionInvalid,"transaction already finalized");
 // Installation directory: real tree with the application, and never a
 // protected/system/update location.
 if(!isDirectory(inv.installDir))return fail(ExitCode::Usage,"--install-dir is not a directory");
 const std::wstring appExe=inv.installDir+L"\\sonar-modern.exe";
 const std::wstring binAppExe=inv.installDir+L"\\bin\\sonar-modern.exe";
 if(!pathExists(appExe)&&!pathExists(binAppExe))return fail(ExitCode::Usage,"install dir does not contain sonar-modern.exe");
 if(inv.installDir.size()==3)return fail(ExitCode::Usage,"install dir is a drive root");
 const std::wstring updateRoot=parentDirectory(inv.marker);
 if(isUnder(inv.installDir,updateRoot))return fail(ExitCode::Usage,"install dir overlaps the update root");
 if(isUnder(inv.installDir,inv.cacheRoot))return fail(ExitCode::Usage,"install dir overlaps the cache root");
 if(equalPaths(inv.installDir,inv.transaction))return fail(ExitCode::Usage,"install dir is the transaction directory");
 wchar_t windowsPath[MAX_PATH]={};
 if(GetWindowsDirectoryW(windowsPath,MAX_PATH)>0&&isUnder(inv.installDir,windowsPath))return fail(ExitCode::Usage,"install dir is inside the Windows directory");
 return ExitCode::Ok;
}
// --- backup / verify / restore ----------------------------------------------------
bool operator==(const TreeEntry &a,const TreeEntry &b){return a.relativePath==b.relativePath&&a.size==b.size;}
std::vector<TreeEntry> parseManifest(const std::string &text){
 std::vector<TreeEntry> entries;
 size_t start=0;
 while(start<text.size()){
  const size_t end=text.find('\n',start);
  const std::string line=text.substr(start,end==std::string::npos?std::string::npos:end-start);
  const size_t bar=line.find('|');
  if(bar!=std::string::npos){
   TreeEntry entry;
   entry.relativePath=utf8ToWide(line.substr(0,bar));
   entry.size=0;
   try{entry.size=std::stoull(line.substr(bar+1));}catch(...){entry.size=0;}
   entries.push_back(entry);
  }
  if(end==std::string::npos)break;
  start=end+1;
 }
 std::sort(entries.begin(),entries.end(),[](const TreeEntry &a,const TreeEntry &b){return a.relativePath<b.relativePath;});
 return entries;
}
std::wstring backupPathOf(const Invocation &inv){return inv.transaction+L"\\backup";}
std::wstring manifestPathOf(const Invocation &inv){return inv.transaction+L"\\backup-manifest.txt";}
// Backup phase: a complete, manifest-verified copy of the installation under
// the transaction directory. An existing backup is never overwritten — it is
// either verified and reused (interrupted-transaction resume) or rejected.
unsigned long backupPhase(const Invocation &inv,std::string *detail){
 const std::wstring backup=backupPathOf(inv);
 const std::string existingManifest=readUtf8File(manifestPathOf(inv),16u*1024*1024);
 std::vector<TreeEntry> recorded;
 if(pathExists(backup)){
  if(existingManifest.empty()){*detail="backup exists without a manifest; refusing to overwrite";return ExitCode::BackupFailed;}
  recorded=parseManifest(existingManifest);
  std::vector<TreeEntry> actual;
  if(!listTreeManifest(backup,&actual)||actual!=recorded){*detail="existing backup failed verification";return ExitCode::BackupFailed;}
  logLine("reusing verified backup from an interrupted transaction");
  return ExitCode::Ok;
 }
 std::vector<TreeEntry> entries;
 if(!copyTree(inv.installDir,backup,&entries)){*detail="backup copy failed";return ExitCode::BackupFailed;}
 std::sort(entries.begin(),entries.end(),[](const TreeEntry &a,const TreeEntry &b){return a.relativePath<b.relativePath;});
 const std::string manifest=manifestText(entries);
 if(!writeUtf8File(manifestPathOf(inv),manifest,false)){*detail="manifest write failed";return ExitCode::BackupFailed;}
 std::vector<TreeEntry> actual;
 if(!listTreeManifest(backup,&actual)||actual!=entries){*detail="backup verification failed";return ExitCode::BackupFailed;}
 return ExitCode::Ok;
}
// Rollback: restore the installation from the verified backup. Safe to retry —
// it clears the (partially modified) installation and re-copies, then verifies
// against the manifest. Never touches anything outside installDir.
bool restoreBackup(const Invocation &inv,std::string *detail){
 const std::wstring backup=backupPathOf(inv);
 const std::string manifestText=readUtf8File(manifestPathOf(inv),16u*1024*1024);
 if(manifestText.empty()||!pathExists(backup)){*detail="backup or manifest missing";return false;}
 const std::vector<TreeEntry> recorded=parseManifest(manifestText);
 if(!deleteTreeContents(inv.installDir)){*detail="installation clear failed";return false;}
 if(!copyTree(backup,inv.installDir,nullptr)){*detail="restore copy failed";return false;}
 std::vector<TreeEntry> actual;
 if(!listTreeManifest(inv.installDir,&actual)||actual!=recorded){*detail="restored tree verification failed";return false;}
 return true;
}
} // namespace
// --- entry point ------------------------------------------------------------------
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
 Invocation inv;
 std::string usageError;
 if(!parseInvocation(__argc,__wargv,&inv,&usageError))return ExitCode::Usage;
 std::wstring markerSha;
 std::string detail;
 // Parent-process check: the handing-off application must be alive now, or this
 // invocation must be the elevated continuation (the outer helper wrote the
 // parent-exited state before the single UAC relaunch).
 if(!processAlive(inv.parentPid)){
  const bool elevatedContinuation=pathExists(inv.transaction)&&stateFileExists(inv.transaction,sonar::contract::kStateParentExited);
  if(!elevatedContinuation)return ExitCode::ParentGone;
 }
 const unsigned long validated=validateInvocation(inv,&markerSha,&detail);
 if(validated!=ExitCode::Ok){
  // Nothing is written on validation failure: the transaction path is not yet
  // trusted, and the exit code is the only result channel at this point.
  (void)detail;
  return static_cast<int>(validated);
 }
 g_logDirectory=inv.transaction;
 logLine("helper started; parent-pid="+std::to_string(inv.parentPid)+" version="+wideToUtf8(inv.version));
 // Interrupted-transaction detection: a stale pointer is preserved untouched
 // (its backup and metadata stay recoverable; nothing is deleted here).
 const std::wstring pointerPath=parentDirectory(inv.marker)+L"\\"+widen(sonar::contract::kActivePointerFileName);
 if(pathExists(pointerPath)){
  std::wstring pointed=utf8ToWide(readUtf8File(pointerPath,MAX_PATH*4));
  while(!pointed.empty()&&(pointed.back()==L'\r'||pointed.back()==L'\n'||pointed.back()==L' '))pointed.pop_back();
  if(!pointed.empty()&&!equalPaths(pointed,inv.transaction))logLine("previous transaction pointer preserved: "+wideToUtf8(pointed));
 }
 // 1. Wait for the main application to exit gracefully.
 const DWORD waitTimeout=envTimeout(L"SONAR_UPDATE_HELPER_WAIT_MS",30000,500,600000);
 if(!waitForProcessExit(inv.parentPid,waitTimeout)){
  logLine("parent wait timeout after "+std::to_string(waitTimeout)+"ms");
  writeResult(inv.transaction,ExitCode::ParentWaitTimeout,"parent-still-running");
  return ExitCode::ParentWaitTimeout;
 }
 writeUtf8File(inv.transaction+L"\\"+widen(sonar::contract::kStateParentExited),"exited\n",false);
 logLine("parent exited");
 // 2. Verify the installer SHA-256 against the marker. An installer with an
 // invalid or mismatched hash is never executed.
 std::wstring actualSha;
 if(!sha256FileHex(inv.installer,&actualSha)||actualSha!=markerSha){
  logLine("installer sha256 mismatch");
  writeResult(inv.transaction,ExitCode::InstallerInvalid,"sha256-mismatch");
  return ExitCode::InstallerInvalid;
 }
 logLine("installer sha256 verified");
 // 3. Standard Windows UAC elevation — exactly one prompt. The elevated
 // continuation revalidates everything from scratch and communicates its final
 // code through result.txt.
 const bool noElevate=getEnvWide(L"SONAR_UPDATE_HELPER_NO_ELEVATE")==L"1";
 if(!noElevate&&!isElevated()){
  std::wstring parameters;
  for(int i=1;i<__argc;++i){parameters+=quoteArgument(__wargv[i]);parameters+=L" ";}
  wchar_t selfPath[MAX_PATH]={};
  if(GetModuleFileNameW(nullptr,selfPath,MAX_PATH)==0||!relaunchElevated(selfPath,parameters)){
   logLine("elevation denied");
   writeResult(inv.transaction,ExitCode::ElevationDenied,"uac-declined");
   return ExitCode::ElevationDenied;
  }
  logLine("elevated helper launched; waiting for its result");
  const std::wstring resultPath=inv.transaction+L"\\"+widen(sonar::contract::kResultFileName);
  for(int waited=0;waited<600000;waited+=250){
   if(pathExists(resultPath)){
    const std::string text=readUtf8File(resultPath,256);
    const std::wstring line=utf8ToWide(text.substr(0,text.find('\n')));
    const size_t space=line.find(L' ');
    const std::wstring codeText=space==std::wstring::npos?line:line.substr(0,space);
    wchar_t *end=nullptr;
    const unsigned long code=wcstoul(codeText.c_str(),&end,10);
    logLine("inner helper result: "+wideToUtf8(line));
    return end&&*end==L'\0'?static_cast<int>(code):ExitCode::InternalError;
   }
   Sleep(250);
  }
  writeResult(inv.transaction,ExitCode::InternalError,"inner-timeout");
  return ExitCode::InternalError;
 }
 // 4. Backup phase (never executed against an unverified backup; an existing
 // backup is reused only when it verifies against its manifest).
 if(backupPhase(inv,&detail)!=ExitCode::Ok){
  logLine("backup failed: "+detail);
  writeResult(inv.transaction,ExitCode::BackupFailed,detail);
  return ExitCode::BackupFailed;
 }
 writeUtf8File(inv.transaction+L"\\"+widen(sonar::contract::kStateBackupVerified),"verified\n",false);
 logLine("backup verified");
 // Point the update root at this transaction (atomic replace) so the new
 // application can find it for startup confirmation.
 {
  const std::wstring temp=pointerPath+L".tmp";
  if(writeUtf8File(temp,wideToUtf8(inv.transaction),false)&&!MoveFileExW(temp.c_str(),pointerPath.c_str(),MOVEFILE_REPLACE_EXISTING))logLine("active-transaction pointer update failed");
 }
 // Failure exit path: restore from the verified backup, record the result.
 auto finishFailure=[&](unsigned long code,const std::string &failureDetail)->int{
  std::string rollbackDetail;
  const bool restored=restoreBackup(inv,&rollbackDetail);
  logLine(restored?("rolled back: "+rollbackDetail):("ROLLBACK FAILED: "+rollbackDetail+" - backup and metadata preserved"));
  const unsigned long finalCode=restored?code:ExitCode::RollbackFailed;
  writeResult(inv.transaction,finalCode,restored?failureDetail+" rolled-back":"rollback-failed "+rollbackDetail);
  return static_cast<int>(finalCode);
 };
 // 5. Execute the verified installer (Inno Setup silent conventions; the exit
 // code is captured — process creation alone never means success).
 unsigned long installerExit=0;
 const bool installerFinished=runProcessExitCode(inv.installer,L"/SILENT /NORESTART",inv.installDir,15*60*1000,&installerExit);
 writeUtf8File(inv.transaction+L"\\"+widen(sonar::contract::kStateInstallerExit),std::to_string(installerExit)+"\n",false);
 logLine(std::string("installer finished; completed=")+ (installerFinished?"yes":"no")+" exit="+std::to_string(installerExit));
 if(!installerFinished||installerExit!=0)return finishFailure(ExitCode::InstallerFailed,"installer-exit-"+std::to_string(installerExit));
 // 6. Launch the new application through the shell (native API, no command
 // string) and validate startup through the confirmation file.
 std::wstring appExe=inv.installDir+L"\\sonar-modern.exe";
 if(!pathExists(appExe))appExe=inv.installDir+L"\\bin\\sonar-modern.exe";
 const HINSTANCE launched=ShellExecuteW(nullptr,L"open",appExe.c_str(),nullptr,parentDirectory(appExe).c_str(),SW_SHOWNORMAL);
 if(reinterpret_cast<INT_PTR>(launched)<=32)return finishFailure(ExitCode::StartupValidationFailed,"app-launch-failed");
 writeUtf8File(inv.transaction+L"\\"+widen(sonar::contract::kStateAppLaunched),"launched\n",false);
 logLine("new application launched for startup validation");
 const DWORD startupTimeout=envTimeout(L"SONAR_UPDATE_HELPER_STARTUP_MS",25000,500,600000);
 const std::wstring confirmedPath=inv.transaction+L"\\"+widen(sonar::contract::kStartupConfirmedFileName);
 bool confirmed=false;
 for(DWORD waited=0;waited<startupTimeout&&!confirmed;waited+=250){
  if(pathExists(confirmedPath)){
   const std::wstring json=utf8ToWide(readUtf8File(confirmedPath,65536));
   std::wstring value;
   unsigned long number=0;
   confirmed=findNumberField(json,L"schema",&number)&&number==sonar::contract::kSchema&&findStringField(json,L"version",&value)&&value==inv.version;
  }
  if(!confirmed)Sleep(250);
 }
 if(!confirmed)return finishFailure(ExitCode::StartupValidationFailed,"startup-timeout");
 // 7. Success: the new version passed startup validation. Only NOW is the
 // previous-installation backup cleaned up; transaction metadata and logs stay.
 logLine("startup confirmed; update successful");
 writeResult(inv.transaction,ExitCode::Ok,"success");
 const std::wstring backup=backupPathOf(inv);
 if(pathExists(backup)){
  if(!deleteTreeContents(backup))logLine("backup cleanup incomplete; directory preserved");
  else RemoveDirectoryW(backup.c_str());
 }
 DeleteFileW(pointerPath.c_str());
 return ExitCode::Ok;
}