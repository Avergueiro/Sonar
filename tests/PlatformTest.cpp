// Sonar Windows — Phase 1 focused platform tests (project-owned, not vendored).
// Runtime validation on a real Windows desktop session:
//  - WindowsTrayIcon: Shell_NotifyIconW registration (GUID), readiness, hide.
//  - WindowsMediaIntegration: WM_APPCOMMAND -> mediaCommand(action,value) routing
//    (the single upstream control seam), SMTC lifecycle without crash.
// Compile-time success alone is NOT claimed as runtime validation; these tests
// execute the native paths.
#include <QtTest>
#include <QGuiApplication>
#include <QWindow>
#include <QMenu>
#include <QImage>
#include <QPixmap>
#include <QIcon>
#include <QStringList>
#include <QVariantMap>
#ifdef Q_OS_WIN
#include <windows.h>
#include "WindowsTrayIcon.h"
#include "WindowsMediaIntegration.h"
#include "AudioEngine.h"

// Minimal receiver mirroring the QML window contract: the production dispatch
// calls invokeMethod(window,"mediaCommand",QVariant,QVariant) — a QML function
// accepts any argument types, so the C++ test double must match that signature.
class CommandWindow final : public QWindow {
 Q_OBJECT
public:
 QStringList commands;
 Q_INVOKABLE bool mediaCommand(const QVariant &action,const QVariant &) {commands.append(action.toString());return true;}
};

class PlatformTest final : public QObject {
 Q_OBJECT
private slots:
 void trayRegistersAndHides();
 void appCommandRoutesToMediaCommand();
 void appCommandIgnoresUnmappedAndForeign();
 void mediaIntegrationLifecycle();
};

void PlatformTest::trayRegistersAndHides()
{
 QMenu menu;
 WindowsTrayIcon tray(&menu,[]{});
 QImage image(24,24,QImage::Format_ARGB32);
 image.fill(Qt::red);
 tray.setIcon(QIcon(QPixmap::fromImage(image)));
 QVERIFY(tray.show());
 // Explorer must bind the GUID and report a visible tray rect.
 QTRY_VERIFY_WITH_TIMEOUT(tray.ready(),5000);
 const QVariantMap diag=tray.diagnostics();
 QCOMPARE(diag.value("backend").toString(),QStringLiteral("Shell_NotifyIconW"));
 QCOMPARE(diag.value("registered").toBool(),true);
 QCOMPARE(diag.value("independentHost").toBool(),true);
 tray.hide();
 QCOMPARE(tray.ready(),false);
 QCOMPARE(tray.diagnostics().value("registered").toBool(),false);
}

void PlatformTest::appCommandRoutesToMediaCommand()
{
 CommandWindow window;
 window.create();
 AudioEngine audio;
 WindowsMediaIntegration integration(&window,&audio);
 MSG msg{};
 msg.hwnd=reinterpret_cast<HWND>(window.winId());
 msg.message=WM_APPCOMMAND;
 msg.lParam=static_cast<LPARAM>(APPCOMMAND_MEDIA_PLAY_PAUSE<<16);
 qintptr result=0;
 QVERIFY(integration.nativeEventFilter("windows_generic_MSG",&msg,&result));
 QCOMPARE(result,qintptr(TRUE));
 const QStringList first{QStringLiteral("PlayPause")};
 QCOMPARE(window.commands,first);
 msg.lParam=static_cast<LPARAM>(APPCOMMAND_MEDIA_NEXTTRACK<<16);
 result=0;
 QVERIFY(integration.nativeEventFilter("windows_generic_MSG",&msg,&result));
 msg.lParam=static_cast<LPARAM>(APPCOMMAND_MEDIA_PREVIOUSTRACK<<16);
 result=0;
 QVERIFY(integration.nativeEventFilter("windows_generic_MSG",&msg,&result));
 const QStringList three{QStringLiteral("PlayPause"),QStringLiteral("Next"),QStringLiteral("Previous")};
 QCOMPARE(window.commands,three);
}

void PlatformTest::appCommandIgnoresUnmappedAndForeign()
{
 CommandWindow window;
 window.create();
 AudioEngine audio;
 WindowsMediaIntegration integration(&window,&audio);
 MSG msg{};
 msg.hwnd=reinterpret_cast<HWND>(window.winId());
 msg.message=WM_APPCOMMAND;
 // Unmapped app command id -> not handled.
 msg.lParam=static_cast<LPARAM>(999<<16);
 qintptr result=0;
 QVERIFY(!integration.nativeEventFilter("windows_generic_MSG",&msg,&result));
 // Foreign window handle -> not handled.
 msg.hwnd=reinterpret_cast<HWND>(0x1234);
 msg.lParam=static_cast<LPARAM>(APPCOMMAND_MEDIA_PLAY<<16);
 result=0;
 QVERIFY(!integration.nativeEventFilter("windows_generic_MSG",&msg,&result));
 // Wrong message type -> not handled.
 msg.hwnd=reinterpret_cast<HWND>(window.winId());
 msg.message=WM_PAINT;
 QVERIFY(!integration.nativeEventFilter("windows_generic_MSG",&msg,&result));
 QVERIFY(window.commands.isEmpty());
}

void PlatformTest::mediaIntegrationLifecycle()
{
 CommandWindow window;
 window.create();
 AudioEngine audio;
 {
  WindowsMediaIntegration integration(&window,&audio);
  // SMTC session may or may not be available on a given desktop; both paths
  // are acceptable (graceful fallback). What must hold: no crash, and the
  // WM_APPCOMMAND seam keeps working regardless.
  const bool hasSession=integration.hasSystemSession();
  MSG msg{};
  msg.hwnd=reinterpret_cast<HWND>(window.winId());
  msg.message=WM_APPCOMMAND;
  msg.lParam=static_cast<LPARAM>(APPCOMMAND_MEDIA_STOP<<16);
  qintptr result=0;
  QVERIFY(integration.nativeEventFilter("windows_generic_MSG",&msg,&result));
  QCOMPARE(window.commands,QStringList{QStringLiteral("Stop")});
  Q_UNUSED(hasSession);
 } // destructor: removes event filter, unsubscribes SMTC, RoUninitialize
 QVERIFY(true); // reaching here without crash is the assertion
}

QTEST_MAIN(PlatformTest)
#include "PlatformTest.moc"
#else
int main(int,char**){return 0;}
#endif