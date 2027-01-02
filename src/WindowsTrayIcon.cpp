#include "WindowsTrayIcon.h"
#ifdef Q_OS_WIN
#include <QCoreApplication>
#include <QMenu>
#include <QCursor>
#include <QImage>
#include <QPixmap>
#include <QUuid>
#include <QDir>
#include <QDebug>
#include <windows.h>
#include <shellapi.h>
#include <cstring>
#include <vector>

struct WindowsTrayIcon::State {
 HWND host=nullptr;HICON icon=nullptr;GUID guid{};QMenu *menu=nullptr;
 std::function<void()> restore;bool wanted=false,registered=false;
 DWORD lastError=0;UINT taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
 static constexpr UINT callback=WM_APP+99;
 NOTIFYICONDATAW data() const {
  NOTIFYICONDATAW n{};n.cbSize=sizeof(n);n.hWnd=host;n.uID=1;n.guidItem=guid;
  n.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP|NIF_GUID|NIF_SHOWTIP;n.uCallbackMessage=callback;n.hIcon=icon;
  wcscpy_s(n.szTip,L"Sonar Music Player");return n;
 }
 bool show(){
  wanted=true;if(!host||!icon)return false;
  auto n=data();BOOL result=Shell_NotifyIconW(NIM_MODIFY,&n);
  if(!result)result=Shell_NotifyIconW(NIM_ADD,&n);
  lastError=result?0:GetLastError();registered=result;
  if(result){n.uVersion=NOTIFYICON_VERSION_4;Shell_NotifyIconW(NIM_SETVERSION,&n);}
  return result;
 }
 bool ready() const {
  if(!wanted||!registered)return false;
  NOTIFYICONIDENTIFIER id{};id.cbSize=sizeof(id);id.hWnd=host;id.uID=1;id.guidItem=guid;
  RECT rect{};return SUCCEEDED(Shell_NotifyIconGetRect(&id,&rect))&&rect.right>rect.left&&rect.bottom>rect.top;
 }
 static LRESULT CALLBACK windowProc(HWND hwnd,UINT message,WPARAM wp,LPARAM lp){
  auto *state=reinterpret_cast<State*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
  if(message==WM_NCCREATE){state=static_cast<State*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(state));}
  if(state){
   if(message==state->taskbarCreated&&state->wanted){state->registered=false;state->show();return 0;}
   if(message==callback){
    const auto event=LOWORD(lp);
    if(event==NIN_SELECT||event==NIN_KEYSELECT||event==WM_LBUTTONUP||event==WM_LBUTTONDBLCLK){if(state->restore)state->restore();return 0;}
    if(event==WM_CONTEXTMENU||event==WM_RBUTTONUP){SetForegroundWindow(hwnd);if(state->menu)state->menu->popup(QCursor::pos());return 0;}
   }
  }
  return DefWindowProcW(hwnd,message,wp,lp);
 }
};
WindowsTrayIcon::WindowsTrayIcon(QMenu *menu,std::function<void()> restore):m_state(std::make_unique<State>()){
 auto &s=*m_state;s.menu=menu;s.restore=std::move(restore);
 const auto profile=QDir(qEnvironmentVariable("SONAR_MODERN_PROFILE_DIR",QCoreApplication::applicationDirPath())).absolutePath();
 // Unsigned side-by-side builds need distinct GUIDs: Explorer binds each GUID to its EXE path.
 const auto identity=(profile+"|"+QDir::cleanPath(QCoreApplication::applicationFilePath())).toCaseFolded().toUtf8();
 const auto uuid=qEnvironmentVariableIsSet("SONAR_TEST_ISOLATED_SETTINGS")?QUuid::createUuid():QUuid::createUuidV5(QUuid("{91ec5829-36af-4b44-ae5a-96922d6777ac}"),identity);
 s.guid.Data1=uuid.data1;s.guid.Data2=uuid.data2;s.guid.Data3=uuid.data3;std::memcpy(s.guid.Data4,uuid.data4,8);
 WNDCLASSEXW wc{};wc.cbSize=sizeof(wc);wc.lpfnWndProc=State::windowProc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"SonarNotificationHost";
 RegisterClassExW(&wc);
 // Hidden top-level tool window receives Explorer's broadcast after a restart.
 s.host=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,wc.lpszClassName,L"Sonar notification host",WS_POPUP,0,0,1,1,nullptr,nullptr,wc.hInstance,&s);
 if(!s.host){s.lastError=GetLastError();qWarning()<<"Cannot create Sonar notification host"<<s.lastError;}
}
WindowsTrayIcon::~WindowsTrayIcon(){hide();if(m_state->host)DestroyWindow(m_state->host);if(m_state->icon)DestroyIcon(m_state->icon);}
void WindowsTrayIcon::setIcon(const QIcon &icon){
 auto &s=*m_state;const int side=qMax(24,GetSystemMetrics(SM_CXSMICON));
 const auto image=icon.pixmap(side,side).toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
 if(image.isNull())return;
 BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=image.width();info.bmiHeader.biHeight=-image.height();info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
 void *pixels=nullptr;auto color=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
 if(!color||!pixels){if(color)DeleteObject(color);return;}
 std::memcpy(pixels,image.constBits(),size_t(image.sizeInBytes()));
 const std::vector<BYTE> maskBits(size_t((image.width()+15)/16*2)*image.height(),0);
 auto mask=CreateBitmap(image.width(),image.height(),1,1,maskBits.data());ICONINFO ii{};ii.fIcon=TRUE;ii.hbmColor=color;ii.hbmMask=mask;
 auto handle=CreateIconIndirect(&ii);DeleteObject(color);if(mask)DeleteObject(mask);if(!handle)return;
 const auto old=s.icon;s.icon=handle;if(s.wanted)s.show();if(old)DestroyIcon(old);
}
bool WindowsTrayIcon::show(){return m_state->show();}
void WindowsTrayIcon::hide(){auto &s=*m_state;s.wanted=false;auto n=s.data();Shell_NotifyIconW(NIM_DELETE,&n);s.registered=false;}
bool WindowsTrayIcon::ready() const{return m_state->ready();}
QVariantMap WindowsTrayIcon::diagnostics() const{
 const auto &s=*m_state;
 return {{"backend","Shell_NotifyIconW"},{"registered",s.registered},{"ready",s.ready()},{"lastError",quint32(s.lastError)},{"independentHost",s.host!=nullptr},{"hostHandle",qulonglong(reinterpret_cast<quintptr>(s.host))}};
}
#endif
