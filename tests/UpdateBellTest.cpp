// F3 update-bell suite: title bar update UX and the notification panel.
//
// Contract under test:
//  - Title bar control order, left to right: Updates (updateBell),
//    Always-on-Top (modernPin), Minimize (modernMinimize).
//  - Clicking the bell immediately runs a manual update check (independent of
//    the automatic setting and of the notification preference) and opens the
//    update panel.
//  - updateNotifications defaults to enabled, persists across restarts and
//    never disables manual checks.
//  - Settings section 0 exposes the F2 metadata (installed version, latest
//    version, release date, size, notes) plus the new toggle, sharing the
//    single UpdateService instance with the panel.
//  - UpdatePanel states (idle, checking, no update, available, downloading,
//    verified, failures), the Update Now and Install-and-restart actions,
//    close-does-not-cancel and reopen-keeps-state, driven by a stub player
//    (no network involved).
//
// Harness pattern: NavigationCustomizationTest (real qrc:/qml/Main.qml +
// empty Catalog + silent AudioEngine + isolated profile) plus a standalone
// UpdatePanel harness on a stub player. Assertions use ASCII markers only:
// the stub tr() returns the source string unchanged.
#include <QtTest>
#include <QTemporaryDir>
#include <QSettings>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QQuickStyle>
#include <QQuickItem>
#include <QColor>
#include <QVariantMap>
#include "Catalog.h"
#include "AudioEngine.h"
#include "DesktopServices.h"
#include "SessionQueue.h"
#include "UpdateService.h"
#include "DesktopToolTip.h"
#include "ListeningStats.h"
#include "EasterEggController.h"
#include "ProjectMView.h"
#include "LocalLyrics.h"

// --- Stub player for the standalone UpdatePanel harness ----------------------
// Mirrors the read-only surface UpdatePanel.qml consumes from the Main.qml
// root. tr() returns the source string so tests never need non-ASCII literals.
class StubPlayer:public QObject {
 Q_OBJECT
public:
 StubPlayer(){m_surface=QColor(QStringLiteral("#131716"));m_accent=QColor(QStringLiteral("#c6d85b"));m_secondary=QColor(QStringLiteral("#8a948a"));m_primary=QColor(QStringLiteral("#e8f0e8"));}
 Q_PROPERTY(bool updateAvailable READ updateAvailable NOTIFY stubChanged)
 Q_PROPERTY(bool updateBusy READ updateBusy NOTIFY stubChanged)
 Q_PROPERTY(bool updateDownloaded READ updateDownloaded NOTIFY stubChanged)
 Q_PROPERTY(QString updateStatusText READ updateStatusText NOTIFY stubChanged)
 Q_PROPERTY(QString updateLatestVersion READ updateLatestVersion NOTIFY stubChanged)
 Q_PROPERTY(QString updateCurrentVersion READ updateCurrentVersion NOTIFY stubChanged)
 Q_PROPERTY(QString updateNotes READ updateNotes NOTIFY stubChanged)
 Q_PROPERTY(QString updateDate READ updateDate NOTIFY stubChanged)
 Q_PROPERTY(qint64 updateSize READ updateSize NOTIFY stubChanged)
 Q_PROPERTY(double updateProgress READ updateProgress NOTIFY stubChanged)
 Q_PROPERTY(bool lite READ lite CONSTANT)
 Q_PROPERTY(bool effectsEnabled READ effectsEnabled CONSTANT)
 Q_PROPERTY(QColor surface READ surface CONSTANT)
 Q_PROPERTY(QColor accent READ accent CONSTANT)
 Q_PROPERTY(QColor secondaryText READ secondaryText CONSTANT)
 Q_PROPERTY(QColor primaryText READ primaryText CONSTANT)
 Q_PROPERTY(QVariantMap themeRoles READ themeRoles CONSTANT)
 bool updateAvailable()const{return m_available;}
 bool updateBusy()const{return m_busy;}
 bool updateDownloaded()const{return m_downloaded;}
 QString updateStatusText()const{return m_status;}
 QString updateLatestVersion()const{return m_latest;}
 QString updateCurrentVersion()const{return m_current;}
 QString updateNotes()const{return m_notes;}
 QString updateDate()const{return m_date;}
 qint64 updateSize()const{return m_size;}
 double updateProgress()const{return m_progress;}
 bool lite()const{return false;}
 // Effects off keeps the open/close animation durations at zero so the panel
 // height changes land synchronously in tests.
 bool effectsEnabled()const{return false;}
 QColor surface()const{return m_surface;}
 QColor accent()const{return m_accent;}
 QColor secondaryText()const{return m_secondary;}
 QColor primaryText()const{return m_primary;}
 QVariantMap themeRoles()const{return QVariantMap{{QStringLiteral("border"),QVariant::fromValue(QColor(QStringLiteral("#3a4a3a")))}};}
 Q_INVOKABLE QString tr(const QString &value){return value;}
 Q_INVOKABLE QString formatReleaseDate(const QString &value){return value;}
 Q_INVOKABLE QString formatUpdateSize(qint64 bytes){return QString::number(double(bytes)/1048576.0,'f',1)+QStringLiteral(" MB");}
 Q_INVOKABLE void startUpdateDownload(){++downloadCalls;}
 Q_INVOKABLE void startUpdateInstall(){++installCalls;}
 int downloadCalls=0;
 int installCalls=0;
 void setAvailable(bool value){if(m_available!=value){m_available=value;emit stubChanged();}}
 void setBusy(bool value){if(m_busy!=value){m_busy=value;emit stubChanged();}}
 void setDownloaded(bool value){if(m_downloaded!=value){m_downloaded=value;emit stubChanged();}}
 void setStatus(QString value){if(m_status!=value){m_status=std::move(value);emit stubChanged();}}
 void setLatest(QString value){if(m_latest!=value){m_latest=std::move(value);emit stubChanged();}}
 void setNotes(QString value){if(m_notes!=value){m_notes=std::move(value);emit stubChanged();}}
 void setDate(QString value){if(m_date!=value){m_date=std::move(value);emit stubChanged();}}
 void setSize(qint64 value){if(m_size!=value){m_size=value;emit stubChanged();}}
 void setProgress(double value){if(m_progress!=value){m_progress=value;emit stubChanged();}}
signals:void stubChanged();
private:
 bool m_available=false,m_busy=false,m_downloaded=false;
 QString m_status,m_latest,m_current=QStringLiteral("1.0.0"),m_notes,m_date;
 qint64 m_size=0;double m_progress=0;
 QColor m_surface,m_accent,m_secondary,m_primary;
};

class UpdateBellTest:public QObject {
 Q_OBJECT
 QTemporaryDir m_isolatedProfile;
 struct Harness {
  QTemporaryDir library;
  QString db;
  Catalog *catalog=nullptr;
  AudioEngine *audio=nullptr;
  DesktopServices *desktop=nullptr;
  QQmlApplicationEngine *engine=nullptr;
  QQuickWindow *window=nullptr;
  QQuickItem *shell=nullptr;
 };
 struct PanelHarness {
  QQmlEngine *engine=nullptr;
  StubPlayer *stub=nullptr;
  QQuickWindow *window=nullptr;
  QQuickItem *panel=nullptr;
 };
private slots:
 void initTestCase(){
  qmlRegisterType<SessionQueue>("Sonar",1,0,"SessionQueue");
  qmlRegisterType<UpdateService>("Sonar",1,0,"UpdateService");
  qmlRegisterUncreatableType<DesktopToolTip>("Sonar",1,0,"DesktopToolTip","Attached tooltip properties");
  qmlRegisterType<ListeningStats>("Sonar",1,0,"ListeningStats");qmlRegisterType<EasterEggController>("Sonar",1,0,"EasterEggController");
  qmlRegisterType<ProjectMView>("Sonar",1,0,"ProjectMView");qmlRegisterType<LocalLyrics>("Sonar",1,0,"LocalLyrics");
  QQuickWindow::setDefaultAlphaBuffer(true);
  QQuickStyle::setStyle("Basic");
  QVERIFY(m_isolatedProfile.isValid());
  const auto root=m_isolatedProfile.filePath("settings");
  qputenv("SONAR_MODERN_PROFILE_DIR",m_isolatedProfile.path().toUtf8());
  qputenv("SONAR_TEST_ISOLATED_SETTINGS","1");qputenv("SONAR_TEST_SETTINGS_DIR",root.toUtf8());
  QSettings::setDefaultFormat(QSettings::IniFormat);
  QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,root);
 }
 // --- helpers -----------------------------------------------------------------
 static QQuickItem *findItemTree(QQuickItem *item,const QString &name){
  if(item->objectName()==name)return item;
  for(auto *child:item->childItems())if(auto *found=findItemTree(child,name))return found;
  return nullptr;
 }
 bool launch(Harness &h,int layoutMode){
  if(!h.library.isValid())return false;
  h.db=h.library.filePath("library.sqlite");
  h.catalog=new Catalog(nullptr,false,h.db);
  h.audio=new AudioEngine(nullptr,true);
  h.desktop=new DesktopServices(true);
  h.engine=new QQmlApplicationEngine;
  h.engine->rootContext()->setContextProperty("audioEngine",h.audio);
  h.engine->rootContext()->setContextProperty("catalog",h.catalog);
  h.engine->rootContext()->setContextProperty("desktop",h.desktop);
  h.engine->load(QUrl("qrc:/qml/Main.qml"));
  if(h.engine->rootObjects().isEmpty())return false;
  h.window=qobject_cast<QQuickWindow*>(h.engine->rootObjects().first());
  if(!h.window)return false;
  // QVERIFY expands to `return;`, illegal in a value-returning function.
  if(!QTest::qWaitForWindowExposed(h.window))return false;
  h.window->resize(1320,900);
  h.window->setProperty("layoutMode",layoutMode);
  h.shell=findItemTree(h.window->contentItem(),"modernShell");
  return h.shell!=nullptr;
 }
 void stopApp(Harness &h){
  delete h.engine;h.engine=nullptr;
  delete h.desktop;h.desktop=nullptr;
  delete h.audio;h.audio=nullptr;
  delete h.catalog;h.catalog=nullptr;
 }
 QObject *updateService(Harness &h){return h.window->findChild<QObject*>(QStringLiteral("updateService"));}
 QQuickItem *sceneItem(Harness &h,const QString &name){return findItemTree(h.window->contentItem(),name);}
 // Deterministic network-free check setup: an empty repository fails at once
 // and the automatic startup check is disabled for the slot.
 void armManualCheck(Harness &h){
  auto *service=updateService(h);QVERIFY(service);
  service->setProperty("repository",QString());
  service->setProperty("automatic",false);
 }
 void clickBell(Harness &h){
  auto *bell=sceneItem(h,"updateBell");QVERIFY(bell);
  // Harness precedent (NavigationCustomizationTest): drive controls through
  // invokeMethod; QVERIFY cannot be used inside a void helper's expression.
  QVERIFY(QMetaObject::invokeMethod(bell,"click"));
 }
 // --- app-level tests ---------------------------------------------------------
 // First slot on the fresh isolated profile: the preference defaults to on.
 void updateNotificationsDefaultEnabled(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  QCOMPARE(h.window->property("updateNotifications").toBool(),true);
  stopApp(h);
 }
 // Title bar controls run Updates / Always-on-Top / Minimize left to right,
 // and the update panel starts closed.
 void titleBarControlOrder(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  auto *bell=sceneItem(h,"updateBell");
  auto *pin=sceneItem(h,"modernPin");
  auto *minimize=sceneItem(h,"modernMinimize");
  QVERIFY(bell&&pin&&minimize);
  QVERIFY(bell->isVisible()&&pin->isVisible()&&minimize->isVisible());
  const double bx=bell->mapToScene(QPointF(0,0)).x();
  const double px=pin->mapToScene(QPointF(0,0)).x();
  const double mx=minimize->mapToScene(QPointF(0,0)).x();
  QVERIFY2(bx<px&&px<mx,qPrintable(QString("order bell=%1 pin=%2 minimize=%3").arg(bx).arg(px).arg(mx)));
  auto *panel=sceneItem(h,"updatePanel");
  QVERIFY(panel);
  QVERIFY(!panel->property("open").toBool()); // closed: collapsed height, no fade
  QCOMPARE(panel->property("height").toDouble(),0.0);
  stopApp(h);
 }
 // Bell click = immediate manual check + panel opens anchored below the bell.
 void bellClickRunsImmediateCheckAndOpensPanel(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  armManualCheck(h);
  clickBell(h);
  auto *panel=sceneItem(h,"updatePanel");QVERIFY(panel);
  QTRY_VERIFY_WITH_TIMEOUT(panel->property("open").toBool(),2000);
  // Anchored directly below the bell: lower than the bell top, close to it,
  // and horizontally covering the bell centre.
  auto *bell=sceneItem(h,"updateBell");QVERIFY(bell);
  const QPointF bellTop=bell->mapToScene(QPointF(0,0));
  const QPointF bellCentre=bell->mapToScene(QPointF(bell->width()/2,bell->height()/2));
  const QPointF panelTop=panel->mapToScene(QPointF(0,0));
  QVERIFY2(panelTop.y()>bellTop.y()&&panelTop.y()-bellTop.y()<80,qPrintable(QString("panelTop=%1 bellTop=%2").arg(panelTop.y()).arg(bellTop.y())));
  QVERIFY2(panelTop.x()<=bellCentre.x()&&bellCentre.x()<=panelTop.x()+panel->width(),qPrintable(QString("panel x=%1 w=%2 bell cx=%3").arg(panelTop.x()).arg(panel->width()).arg(bellCentre.x())));
  // The click ran the check: with an empty repository the status fails fast.
  auto *service=updateService(h);QVERIFY(service);
  QTRY_VERIFY_WITH_TIMEOUT(!service->property("status").toString().isEmpty(),8000);
  stopApp(h);
 }
 // The bell itself toggles the panel: a second click closes it, a third click
 // reopens it; closing never resets service state and the X close button is
 // gone from the panel.
 void bellToggleClosesAndReopensPanel(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  armManualCheck(h);
  auto *panel=sceneItem(h,"updatePanel");QVERIFY(panel);
  QVERIFY(!findItemTree(panel,"updatePanelClose")); // X close button removed
  clickBell(h); // first click: opens + runs the manual check
  QTRY_VERIFY_WITH_TIMEOUT(panel->property("open").toBool(),2000);
  auto *service=updateService(h);QVERIFY(service);
  QTRY_VERIFY_WITH_TIMEOUT(!service->property("status").toString().isEmpty(),8000);
  const QString statusAfterCheck=service->property("status").toString();
  clickBell(h); // second click: closes the panel
  QTRY_VERIFY_WITH_TIMEOUT(!panel->property("open").toBool(),2000);
  QTRY_VERIFY_WITH_TIMEOUT(panel->property("height").toDouble()==0.0,2000); // collapsed, not destroyed
  QCOMPARE(service->property("status").toString(),statusAfterCheck); // state kept
  clickBell(h); // third click: reopens with the state intact
  QTRY_VERIFY_WITH_TIMEOUT(panel->property("open").toBool(),2000);
  QTRY_VERIFY_WITH_TIMEOUT(panel->property("height").toDouble()>1.0,2000); // grows back
  QCOMPARE(service->property("status").toString(),statusAfterCheck);
  stopApp(h);
 }
 // One transient overlay at a time: opening the volume closes the update panel
 // and reopening the update panel collapses the volume. (The playlist popup
 // follows the same rule through the same signal; its button needs a loaded
 // track to be enabled, so the shared path is covered by the volume case.)
 void transientOverlaysAreExclusive(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  armManualCheck(h);
  auto *panel=sceneItem(h,"updatePanel");QVERIFY(panel);
  clickBell(h); // open the update panel
  QTRY_VERIFY_WITH_TIMEOUT(panel->property("open").toBool(),2000);
  auto *volume=sceneItem(h,"volumeButton");QVERIFY(volume);
  QVERIFY(QMetaObject::invokeMethod(volume,"click")); // open the volume
  QTRY_VERIFY_WITH_TIMEOUT(!panel->property("open").toBool(),2000); // panel closed
  QCOMPARE(h.window->property("volumeExpanded").toBool(),true);
  clickBell(h); // reopen the update panel
  QTRY_VERIFY_WITH_TIMEOUT(panel->property("open").toBool(),2000);
  QCOMPARE(h.window->property("volumeExpanded").toBool(),false); // volume collapsed
  stopApp(h);
 }
 // Bell visibility follows update availability: 30% opacity while no update
 // is known (initial state and after a failed check), 100% once available.
 // The available=true leg cannot be driven offline (the app-level updater has
 // no network injection), so it is covered by the same ternary as `lit`.
 void bellOpacityFollowsUpdateAvailability(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  auto *bell=sceneItem(h,"updateBell");QVERIFY(bell);
  QCOMPARE(bell->property("opacity").toDouble(),0.3); // no update: subdued
  armManualCheck(h);
  clickBell(h); // failed check (empty repository) still means no update
  auto *service=updateService(h);QVERIFY(service);
  QTRY_VERIFY_WITH_TIMEOUT(!service->property("status").toString().isEmpty(),8000);
  QTRY_VERIFY_WITH_TIMEOUT(!service->property("busy").toBool(),8000);
  QTest::qWait(120); // the busy pulse stops and resets its scale
  QCOMPARE(h.shell->property("bellPulseScale").toDouble(),1.0);
  QCOMPARE(bell->property("opacity").toDouble(),0.3); // base binding intact
  stopApp(h);
 }
 // Notifications disabled: emphasis stays subdued, but the manual check and
 // the panel keep working (the toggle never disables the update service).
 void manualCheckWorksWithNotificationsDisabled(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  h.window->setProperty("updateNotifications",false);
  armManualCheck(h);
  clickBell(h);
  auto *panel=sceneItem(h,"updatePanel");QVERIFY(panel);
  QTRY_VERIFY_WITH_TIMEOUT(panel->property("open").toBool(),2000);
  auto *bell=sceneItem(h,"updateBell");QVERIFY(bell);
  QCOMPARE(bell->property("lit").toBool(),false);
  auto *service=updateService(h);QVERIFY(service);
  QTRY_VERIFY_WITH_TIMEOUT(!service->property("status").toString().isEmpty(),8000);
  // Restore the default so the persistence slot below writes a real change.
  h.window->setProperty("updateNotifications",true);
  stopApp(h);
 }
 // The preference survives a restart: a flushed setting is read back by a
 // brand-new engine on the same isolated profile.
 void notificationsPersistAcrossRestart(){
  {
   Harness h;QVERIFY(launch(h,0));
   QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
   h.window->setProperty("updateNotifications",false);
   QTest::qWait(400); // threaded settings writer debounce window
   h.desktop->flushSettings();
   DesktopServices observer(true);
   QCOMPARE(observer.read("updateNotifications",true).toBool(),false);
   stopApp(h);
  }
  {
   Harness h;QVERIFY(launch(h,0));
   QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
   QCOMPARE(h.window->property("updateNotifications").toBool(),false);
   stopApp(h);
  }
 }
 // Settings section 0: the toggle drives the preference through real clicks,
 // the F2 metadata widgets exist and reflect the shared UpdateService state.
 void settingsUpdateSectionEnrichment(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  h.window->setProperty("updateNotifications",true);
  QTest::qWait(50);
  QVERIFY(QMetaObject::invokeMethod(h.window,"openModernPreferences"));
  auto *prefs=h.window->findChild<QQuickWindow*>(QStringLiteral("preferencesDialog"));QVERIFY(prefs);
  prefs->setProperty("section",0);
  QVERIFY(QTest::qWaitForWindowExposed(prefs));
  auto *toggle=h.window->findChild<QObject*>(QStringLiteral("updateNotificationsToggle"));QVERIFY(toggle);
  auto *toggleItem=qobject_cast<QQuickItem*>(toggle);QVERIFY(toggleItem);
  QTRY_VERIFY_WITH_TIMEOUT(toggleItem->isVisible(),2000);
  QTest::qWait(120); // dialog layout settles before synthetic clicks
  // Harness precedent (NavigationCustomizationTest movedControlsStillWork):
  // drive controls through invokeMethod; the dialog's contentScale and the
  // section scroll make geometry clicks unreliable here.
  const auto clickToggle=[&]{QVERIFY(QMetaObject::invokeMethod(toggleItem,"click"));};
  clickToggle();
  QCOMPARE(h.window->property("updateNotifications").toBool(),false);
  clickToggle();
  QCOMPARE(h.window->property("updateNotifications").toBool(),true);
  for(const char *name:{"updateCurrentVersionLabel","updateLatestVersionLabel","updateReleaseDateLabel","updateSizeLabel","updateReleaseNotesLabel","updateStatus","automaticUpdatesToggle","updateRepository","checkUpdatesButton","downloadUpdateButton"}){
   auto *item=h.window->findChild<QObject*>(QString::fromLatin1(name));
   QVERIFY2(item,name);
  }
  auto *service=updateService(h);QVERIFY(service);
  const QString current=service->property("currentVersion").toString();
  QVERIFY(!current.isEmpty());
  auto *versionLabel=qobject_cast<QQuickItem*>(h.window->findChild<QObject*>(QStringLiteral("updateCurrentVersionLabel")));
  QVERIFY(versionLabel);
  QTRY_VERIFY_WITH_TIMEOUT(versionLabel->property("text").toString().contains(current),2000);
  stopApp(h);
 }
 // --- standalone UpdatePanel harness ------------------------------------------
 // The panel is a pure view: it is instantiated directly with a stub player so
 // every state can be exercised without network, downloads or the full app.
 bool buildPanel(PanelHarness &ph){
  ph.engine=new QQmlEngine;
  ph.stub=new StubPlayer;
  ph.engine->rootContext()->setContextProperty("stub",ph.stub);
  QQmlComponent component(ph.engine,QUrl("qrc:/qml/UpdatePanel.qml"));
  if(component.isError()){qWarning()<<"panel component error";return false;}
  // The panel declares `required property var player`: initial properties are
  // the documented way to satisfy it outside a QML instantiation site.
  QObject *object=component.createWithInitialProperties(QVariantMap{{QStringLiteral("player"),QVariant::fromValue(static_cast<QObject*>(ph.stub))}});
  if(component.isError()){qWarning()<<"panel create error";return false;}
  ph.panel=qobject_cast<QQuickItem*>(object);
  if(!ph.panel)return false;
  // A parentless QQuickItem cannot round-trip visible false->true (the
  // property stays false without a window), so the panel is hosted in a real
  // window exactly like the app does.
  ph.window=new QQuickWindow;
  ph.window->setColor(QColor(QStringLiteral("#101410")));
  ph.window->create();
  ph.panel->setParentItem(ph.window->contentItem());
  ph.window->resize(420,720);
  ph.window->show();
  if(!QTest::qWaitForWindowExposed(ph.window)){qWarning()<<"panel window not exposed";return false;}
  // The panel starts closed (open:false collapses height and disables the
  // content); open it so the standalone state tests exercise a live panel.
  // The stub reports effectsEnabled=false, so heights land without animation.
  ph.panel->setProperty("open",true);
  QTest::qWait(60);
  return true;
 }
 void stopPanel(PanelHarness &ph){
  // The panel is a visual child of the window content item: delete it first
  // so the window teardown can never touch it again.
  delete ph.panel;ph.panel=nullptr;
  delete ph.window;ph.window=nullptr;
  delete ph.engine;ph.engine=nullptr;
  delete ph.stub;ph.stub=nullptr;
 }
 // Idle and no-update states: only the installed version shows; the service
 // status surfaces when a check finds nothing.
 void panelIdleAndNoUpdateState(){
  PanelHarness ph;QVERIFY(buildPanel(ph));
  auto *status=findItemTree(ph.panel,"updatePanelStatus");
  auto *current=findItemTree(ph.panel,"updatePanelCurrentVersion");
  auto *latest=findItemTree(ph.panel,"updatePanelLatestVersion");
  auto *progress=findItemTree(ph.panel,"updatePanelProgress");
  auto *action=findItemTree(ph.panel,"updatePanelAction");
  auto *ready=findItemTree(ph.panel,"updatePanelReady");
  QVERIFY(status&&current&&latest&&progress&&action&&ready);
  QTest::qWait(60);
  QVERIFY(!status->property("visible").toBool());
  QVERIFY(!progress->property("visible").toBool());
  QVERIFY(!action->property("visible").toBool());
  QVERIFY(!ready->property("visible").toBool());
  QVERIFY(!latest->property("visible").toBool());
  QVERIFY(current->property("text").toString().contains("1.0.0"));
  ph.stub->setStatus("NoUpdateMarker");
  QTest::qWait(60);
  QVERIFY(status->property("visible").toBool());
  QVERIFY(status->property("text").toString().contains("NoUpdateMarker"));
  QVERIFY(current->property("text").toString().contains("1.0.0"));
  stopPanel(ph);
 }
 // Checking and downloading states: indeterminate then determinate progress,
 // with Update Now hidden while busy (no duplicate requests from the UI).
 void panelCheckingAndDownloadingState(){
  PanelHarness ph;QVERIFY(buildPanel(ph));
  auto *status=findItemTree(ph.panel,"updatePanelStatus");
  auto *progress=findItemTree(ph.panel,"updatePanelProgress");
  auto *action=findItemTree(ph.panel,"updatePanelAction");
  QVERIFY(status&&progress&&action);
  ph.stub->setBusy(true);
  ph.stub->setStatus("CheckingMarker");
  ph.stub->setProgress(0);
  QTest::qWait(60);
  QVERIFY(progress->property("visible").toBool());
  QVERIFY(progress->property("indeterminate").toBool());
  QVERIFY(status->property("text").toString().contains("CheckingMarker"));
  ph.stub->setAvailable(true);
  ph.stub->setLatest("2.0.0");
  ph.stub->setStatus("DownloadingMarker");
  ph.stub->setProgress(0.42);
  QTest::qWait(60);
  QVERIFY(!progress->property("indeterminate").toBool());
  QVERIFY(qAbs(progress->property("value").toDouble()-0.42)<0.01);
  QVERIFY(!action->property("visible").toBool());
  stopPanel(ph);
 }
 // Update-available state: current/new versions, notes, date and size, plus
 // the Update Now action delegating to the shared service surface.
 void panelAvailableMetadataAndAction(){
  PanelHarness ph;QVERIFY(buildPanel(ph));
  auto *latest=findItemTree(ph.panel,"updatePanelLatestVersion");
  auto *date=findItemTree(ph.panel,"updatePanelReleaseDate");
  auto *size=findItemTree(ph.panel,"updatePanelSize");
  auto *notes=findItemTree(ph.panel,"updatePanelNotes");
  auto *status=findItemTree(ph.panel,"updatePanelStatus");
  auto *action=findItemTree(ph.panel,"updatePanelAction");
  auto *ready=findItemTree(ph.panel,"updatePanelReady");
  QVERIFY(latest&&date&&size&&notes&&status&&action&&ready);
  ph.stub->setAvailable(true);
  ph.stub->setLatest("2.0.0");
  ph.stub->setNotes("NotesMarker");
  ph.stub->setDate("2026-01-02T03:04:05Z");
  ph.stub->setSize(5242880);
  ph.stub->setStatus("NewVersionMarker");
  ph.stub->setBusy(false);
  ph.stub->setDownloaded(false);
  QTest::qWait(60);
  QVERIFY(latest->property("visible").toBool());
  QVERIFY(latest->property("text").toString().contains("2.0.0"));
  QVERIFY(date->property("visible").toBool());
  QVERIFY(date->property("text").toString().contains("2026-01-02"));
  QVERIFY(size->property("visible").toBool());
  QVERIFY(size->property("text").toString().contains("5.0 MB"));
  QVERIFY(notes->property("visible").toBool());
  QVERIFY(notes->property("text").toString().contains("NotesMarker"));
  QVERIFY(status->property("text").toString().contains("NewVersionMarker"));
  QVERIFY(action->property("visible").toBool());
  QVERIFY(!ready->property("visible").toBool());
  QVERIFY(QMetaObject::invokeMethod(action,"click"));
  QCOMPARE(ph.stub->downloadCalls,1);
  stopPanel(ph);
 }
 // Hiding the panel (the bell toggles visibility; the X button is gone) never
 // cancels an ongoing download and reopening shows the exact same state;
 // verified and failure states surface clearly with a retry path.
 void panelCloseReopenAndFailureStates(){
  PanelHarness ph;QVERIFY(buildPanel(ph));
  auto *progress=findItemTree(ph.panel,"updatePanelProgress");
  auto *ready=findItemTree(ph.panel,"updatePanelReady");
  auto *status=findItemTree(ph.panel,"updatePanelStatus");
  auto *action=findItemTree(ph.panel,"updatePanelAction");
  QVERIFY(progress&&ready&&status&&action);
  QVERIFY(!findItemTree(ph.panel,"updatePanelClose")); // X close button removed
  ph.stub->setBusy(true);
  ph.stub->setAvailable(true);
  ph.stub->setProgress(0.42);
  ph.stub->setStatus("DownloadingMarker");
  QTest::qWait(60);
  QVERIFY(progress->property("visible").toBool());
  QCOMPARE(ph.stub->downloadCalls,0); // hiding never triggers or cancels work
  QVERIFY(ph.stub->updateBusy());
  ph.panel->setProperty("open",false); // the shell closes the panel
  QTest::qWait(60);
  QCOMPARE(ph.panel->property("height").toDouble(),0.0); // collapsed, not hidden
  QVERIFY(ph.stub->updateBusy()); // the download keeps running while closed
  ph.panel->setProperty("open",true); // ...and the user reopens it
  QTest::qWait(60);
  QVERIFY(ph.panel->property("height").toDouble()>0);
  QVERIFY(progress->property("visible").toBool());
  QVERIFY(qAbs(progress->property("value").toDouble()-0.42)<0.01);
  // Download verified: ready state; nothing implies the app was updated.
  ph.stub->setBusy(false);
  ph.stub->setDownloaded(true);
  ph.stub->setStatus("VerifiedMarker");
  QTest::qWait(60);
  QVERIFY(ready->property("visible").toBool());
  QVERIFY(!action->property("visible").toBool());
  QVERIFY(status->property("text").toString().contains("VerifiedMarker"));
  // Checksum/download failure: status surfaces, Update Now offers a retry.
  ph.stub->setDownloaded(false);
  ph.stub->setStatus("ChecksumMarker");
  QTest::qWait(60);
  QVERIFY(status->property("text").toString().contains("ChecksumMarker"));
  QVERIFY(action->property("visible").toBool());
  QVERIFY(!ready->property("visible").toBool());
  stopPanel(ph);
 }
 // Install-and-restart lifecycle: the action appears only in the verified
 // state (download complete and SHA-256 checked), invokes the existing
 // handoff API through the player, stays hidden while downloading and after
 // failures, and duplicate clicks cannot stack handoff requests.
 void panelInstallActionLifecycle(){
  PanelHarness ph;QVERIFY(buildPanel(ph));
  auto *action=findItemTree(ph.panel,"updatePanelAction");
  auto *install=findItemTree(ph.panel,"updatePanelInstall");
  auto *ready=findItemTree(ph.panel,"updatePanelReady");
  auto *status=findItemTree(ph.panel,"updatePanelStatus");
  auto *progress=findItemTree(ph.panel,"updatePanelProgress");
  QVERIFY(action&&install&&ready&&status&&progress);
  // Available state: Update Now starts the download; no install action yet.
  ph.stub->setAvailable(true);
  ph.stub->setLatest("2.0.0");
  ph.stub->setStatus("NewVersionMarker");
  QTest::qWait(60);
  QVERIFY(action->property("visible").toBool());
  QVERIFY(!install->property("visible").toBool());
  QVERIFY(QMetaObject::invokeMethod(action,"click"));
  QCOMPARE(ph.stub->downloadCalls,1);
  // Downloading: install action hidden, progress visible.
  ph.stub->setBusy(true);
  ph.stub->setStatus("DownloadingMarker");
  ph.stub->setProgress(0.42);
  QTest::qWait(60);
  QVERIFY(progress->property("visible").toBool());
  QVERIFY(!install->property("visible").toBool());
  // Download/checksum failure: install action stays unavailable.
  ph.stub->setBusy(false);
  ph.stub->setStatus("ChecksumMarker");
  QTest::qWait(60);
  QVERIFY(!install->property("visible").toBool());
  // Verified: install action visible, Update Now hidden, ready label shows.
  ph.stub->setDownloaded(true);
  ph.stub->setStatus("VerifiedMarker");
  QTest::qWait(60);
  QVERIFY(install->property("visible").toBool());
  QVERIFY(!action->property("visible").toBool());
  QVERIFY(ready->property("visible").toBool());
  QVERIFY(status->property("text").toString().contains("VerifiedMarker"));
  // Clicking the action invokes the installation handoff through the player.
  QVERIFY(QMetaObject::invokeMethod(install,"click"));
  QCOMPARE(ph.stub->installCalls,1);
  // The guard hides the button immediately: a duplicate click cannot stack a
  // second handoff request (the service and UpdateHandoff guards remain the
  // authoritative backstop in the real app).
  QVERIFY(!install->property("visible").toBool());
  QVERIFY(QMetaObject::invokeMethod(install,"click"));
  QCOMPARE(ph.stub->installCalls,1);
  // After the guard window the retry path is restored (a failed handoff must
  // not dead-end the user).
  QTest::qWait(1700);
  QVERIFY(install->property("visible").toBool());
  QVERIFY(QMetaObject::invokeMethod(install,"click"));
  QCOMPARE(ph.stub->installCalls,2);
  stopPanel(ph);
 }
};

QTEST_MAIN(UpdateBellTest)
#include "UpdateBellTest.moc"