// Navigation-root behaviour test (ModernShell section routes).
//
// Verifies that clicking an already-selected navigation section that has a
// nested page open (Artists / Playlists) returns to that section's root via
// the existing per-section pageRoutes stack, that clicking the selected item
// while already at the root keeps the previous close/restore behaviour
// without re-navigating, and that sections without nested routes (Tracks,
// Lyrics, Waves) are unaffected.
//
// Same harness pattern as UiTest/QueueSessionTest: real qrc:/qml/Main.qml +
// real Catalog (empty library - navigation state is the contract, not
// content) + silent AudioEngine + isolated profile settings.
#include <QtTest>
#include <QTemporaryDir>
#include <QSettings>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QQuickStyle>
#include <QQuickItem>
#include <QJSValue>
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

class NavigationRootTest : public QObject {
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
 QJSValue jsProperty(QObject *object,const char *name){
  const auto value=object->property(name);
  if(value.metaType()==QMetaType::fromType<QJSValue>())return value.value<QJSValue>();
  return qmlEngine(object)->toScriptValue(value);
 }
 // pageRoutes is a JS object of arrays; currentRoute is the selected page's stack.
 int routeLength(Harness &h){return jsProperty(h.shell,"currentRoute").property("length").toInt();}
 void showSection(Harness &h,int page){QVERIFY(QMetaObject::invokeMethod(h.shell,"showSection",Q_ARG(QVariant,QVariant(page))));}
 void pushRoute(Harness &h,const QString &segment){QVERIFY(QMetaObject::invokeMethod(h.shell,"pushRoute",Q_ARG(QVariant,QVariant(segment))));}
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
 // --- tests -------------------------------------------------------------------
 // Artists: nested detail -> click selected Artists -> back to the artist list
 // root, panel stays open; at root the previous close-panel behaviour holds.
 void artistsNestedSectionReturnsToRoot(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  showSection(h,5);
  QTRY_COMPARE_WITH_TIMEOUT(h.shell->property("page").toInt(),5,2000);
  auto *artists=findItemTree(h.window->contentItem(),"artistsDestination");QVERIFY(artists);
  QTRY_COMPARE_WITH_TIMEOUT(artists->property("artistId").toString(),QString(),2000);
  QVERIFY(artists->property("visible").toBool());
  pushRoute(h,"artist-nav");
  QTRY_COMPARE_WITH_TIMEOUT(artists->property("artistId").toString(),QString("artist-nav"),2000);
  QCOMPARE(routeLength(h),1);
  showSection(h,5);
  QTRY_COMPARE_WITH_TIMEOUT(routeLength(h),0,2000);
  QTRY_COMPARE_WITH_TIMEOUT(artists->property("artistId").toString(),QString(),2000);
  QCOMPARE(h.shell->property("page").toInt(),5);
  QVERIFY(artists->property("visible").toBool());
  showSection(h,5);
  QTRY_COMPARE_WITH_TIMEOUT(h.shell->property("page").toInt(),-1,2000);
  QCOMPARE(routeLength(h),0);
  stopApp(h);
 }
 // Playlists: saved-playlist detail -> click selected Playlists -> back to the
 // explore/playlists root; at root the previous close-panel behaviour holds.
 void playlistsNestedSectionReturnsToRoot(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  QVERIFY(h.catalog->createPlaylist("NavRoot",true));
  QString playlistId;
  for(const auto &entry:h.catalog->playlistEntries()){const auto map=entry.toMap();if(map["name"].toString()=="NavRoot")playlistId=map["id"].toString();}
  QVERIFY(!playlistId.isEmpty());
  showSection(h,6);
  QTRY_COMPARE_WITH_TIMEOUT(h.shell->property("page").toInt(),6,2000);
  auto *explore=findItemTree(h.window->contentItem(),"exploreDestination");QVERIFY(explore);
  QTRY_COMPARE_WITH_TIMEOUT(explore->property("detailId").toString(),QString(),2000);
  pushRoute(h,"playlist:"+playlistId);
  QTRY_COMPARE_WITH_TIMEOUT(explore->property("detailId").toString(),QString("playlist:"+playlistId),2000);
  showSection(h,6);
  QTRY_COMPARE_WITH_TIMEOUT(routeLength(h),0,2000);
  QTRY_COMPARE_WITH_TIMEOUT(explore->property("detailId").toString(),QString(),2000);
  QCOMPARE(h.shell->property("page").toInt(),6);
  showSection(h,6);
  QTRY_COMPARE_WITH_TIMEOUT(h.shell->property("page").toInt(),-1,2000);
  stopApp(h);
 }
 // Sections without nested routes keep the exact previous behaviour.
 void otherSectionsKeepBehavior(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  const QList<int> sections{0,1,3}; // Tracks, Lyrics, Waves.
  for(const int page:sections){
   // Split layout opens on Tracks by default; start every cycle from closed.
   QVERIFY(QMetaObject::invokeMethod(h.shell,"closePanels"));
   showSection(h,page);
   QTRY_COMPARE_WITH_TIMEOUT(h.shell->property("page").toInt(),page,2000);
   QCOMPARE(routeLength(h),0);
   showSection(h,page); // selected at root: previous close-panel behaviour.
   QTRY_COMPARE_WITH_TIMEOUT(h.shell->property("page").toInt(),-1,2000);
   QCOMPARE(routeLength(h),0);
  }
  stopApp(h);
 }
 // Mobile (non-split): the same root navigation applies, and clicking at the
 // root still restores the expanded player instead of closing anything.
 void selectedSectionRootNavigationOnMobile(){
  Harness h;QVERIFY(launch(h,2));
  QTRY_VERIFY_WITH_TIMEOUT(!h.shell->property("split").toBool(),5000);
  showSection(h,5);
  QTRY_COMPARE_WITH_TIMEOUT(h.shell->property("page").toInt(),5,2000);
  QVERIFY(!h.shell->property("mobileExpanded").toBool());
  pushRoute(h,"artist-nav");
  showSection(h,5);
  QTRY_COMPARE_WITH_TIMEOUT(routeLength(h),0,2000);
  QCOMPARE(h.shell->property("page").toInt(),5);
  QVERIFY(!h.shell->property("mobileExpanded").toBool());
  showSection(h,5);
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("mobileExpanded").toBool(),2000);
  stopApp(h);
 }
};

QTEST_MAIN(NavigationRootTest)
#include "NavigationRootTest.moc"