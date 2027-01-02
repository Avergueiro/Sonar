// Phase 3C - queue, history and session-management tests.
//
// In-process journey on the REAL stack (same harness pattern as
// LibraryImportTest): qrc:/qml/Main.qml + Catalog/LibraryStore (SQLite) +
// silent AudioEngine + real QueueController/PlaybackControls/SessionQueue
// logic. The library is six deterministic 15 s WaveFixture WAVs (the 1 s
// stored fixtures would fire EOS auto-advancement mid-interaction; stored
// format coverage is Phase 3A's territory).
//
// Covers: queue add/remove/reorder with the current track preserved,
// duplicate-append semantics, navigation at queue boundaries, behaviour
// when the current track is removed or its file disappears (rescan marks
// it missing; queue neighbors skip it), shuffle traversal without
// repetition, repeat-one/all/off, playback-history chronology without
// duplicates, and session save -> restart -> restore (current, shuffle,
// repeat, no autoplay) with a missing file handled gracefully.
#include <QtTest>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QFileInfo>
#include <algorithm>
#include <QJSValue>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QQuickStyle>
#include <QQuickItem>
#include "WaveFixture.h"
#include "Catalog.h"
#include "AudioEngine.h"
#include "DesktopServices.h"
#include "ArtworkProvider.h"
#include "SessionQueue.h"
#include "UpdateService.h"
#include "DesktopToolTip.h"
#include "ListeningStats.h"
#include "EasterEggController.h"
#include "ProjectMView.h"
#include "LocalLyrics.h"

class QueueSessionTest : public QObject {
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
 };
private slots:
 void initTestCase(){
  qmlRegisterType<SessionQueue>("Sonar",1,0,"SessionQueue");
  qmlRegisterType<UpdateService>("Sonar",1,0,"UpdateService");
  qmlRegisterUncreatableType<DesktopToolTip>("Sonar",1,0,"DesktopToolTip","Attached tooltip properties");
  QQuickWindow::setDefaultAlphaBuffer(true);
  QQuickStyle::setStyle("Basic");
  QVERIFY(m_isolatedProfile.isValid());
  const auto root=m_isolatedProfile.filePath("settings");
  qputenv("SONAR_MODERN_PROFILE_DIR",m_isolatedProfile.path().toUtf8());
  qputenv("SONAR_TEST_ISOLATED_SETTINGS","1");qputenv("SONAR_TEST_SETTINGS_DIR",root.toUtf8());
  QSettings::setDefaultFormat(QSettings::IniFormat);
  QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,root);
  qmlRegisterType<ListeningStats>("Sonar",1,0,"ListeningStats");qmlRegisterType<EasterEggController>("Sonar",1,0,"EasterEggController");
  qmlRegisterType<ProjectMView>("Sonar",1,0,"ProjectMView");qmlRegisterType<LocalLyrics>("Sonar",1,0,"LocalLyrics");
 }
 // --- helpers -----------------------------------------------------------------
 // Six deterministic 15 s WaveFixture WAVs. (The 1 s stored fixtures would
 // fire EOS auto-advancement mid-interaction; queue semantics need tracks
 // longer than the test interaction window. Stored-format metadata coverage
 // is Phase 3A's territory.)
 void buildLibrary(QTemporaryDir &library,Catalog &catalog){
  QDir dir(library.path());QVERIFY(dir.mkpath("."));
  wave(library.filePath("faixa-alfa.wav"),15.0);
  wave(library.filePath("faixa-beta.wav"),15.0);
  wave(library.filePath("faixa-gamma.wav"),15.0);
  wave(library.filePath("faixa-onda.wav"),15.0);
  wave(library.filePath("faixa-pico.wav"),15.0);
  wave(library.filePath("faixa-crista.wav"),15.0);
  QVERIFY(catalog.addFolder(QUrl::fromLocalFile(library.path())));
  QTRY_VERIFY_WITH_TIMEOUT(!catalog.scanning(),10000);
  QTRY_COMPARE_WITH_TIMEOUT(catalog.metadataPending(),0,10000);
  QCOMPARE(catalog.tracks().size(),6);
 }
 bool launchApp(Harness &h,bool persistent,const QString &dbPath=QString(),const QString &libraryDir=QString()){
  const auto base=libraryDir.isEmpty()?h.library.filePath("."):libraryDir;
  h.db=dbPath.isEmpty()?base+"/library.sqlite":dbPath;
  h.catalog=new Catalog(nullptr,false,h.db);
  h.audio=new AudioEngine(nullptr,true);
  h.desktop=new DesktopServices(persistent);
  h.engine=new QQmlApplicationEngine;
  h.engine->addImageProvider("artwork",new ArtworkProvider(base+"/artwork-cache"));
  h.engine->rootContext()->setContextProperty("audioEngine",h.audio);
  h.engine->rootContext()->setContextProperty("catalog",h.catalog);
  h.engine->rootContext()->setContextProperty("desktop",h.desktop);
  h.engine->load(QUrl("qrc:/qml/Main.qml"));
  if(h.engine->rootObjects().isEmpty())return false;
  h.window=qobject_cast<QQuickWindow*>(h.engine->rootObjects().first());
  if(!h.window)return false;
  // QVERIFY expands to `return;`, illegal in a value-returning function.
  if(!QTest::qWaitForWindowExposed(h.window))return false;
  h.window->resize(1100,800);
  // Manual queue order: column 0 preserves order so reorder assertions are
  // deterministic (applyQueueOrder re-sorts by the sort column otherwise).
  h.window->setProperty("queueSortColumn",0);
  return true;
 }
 void stopApp(Harness &h){
  delete h.engine;h.engine=nullptr;
  delete h.desktop;h.desktop=nullptr;
  delete h.audio;h.audio=nullptr;
  delete h.catalog;h.catalog=nullptr;
 }
 QVariantMap jsMap(QQuickWindow *window,const char *property){
  const auto value=window->property(property);
  if(value.metaType()==QMetaType::fromType<QVariantMap>())return value.toMap();
  if(value.metaType()==QMetaType::fromType<QJSValue>()){const QJSValue js=value.value<QJSValue>();return js.toVariant().toMap();}
  return {};
 }
 QStringList jsIds(QQuickWindow *window,const char *property){
  QStringList result;
  const auto value=window->property(property);
  if(value.metaType()==QMetaType::fromType<QJSValue>()){const QJSValue js=value.value<QJSValue>();for(int i=0;i<js.property("length").toInt();++i)result<<js.property(i).toString();}
  else for(const auto &entry:value.toList())result<<entry.toString();
  return result;
 }
 QString currentId(Harness &h){return jsMap(h.window,"current")["id"].toString();}
 QVariantMap trackById(Harness &h,const QString &id){return h.catalog->trackById(id);}
 void playById(Harness &h,const QString &id){
  QVERIFY(QMetaObject::invokeMethod(h.window,"playTrack",Q_ARG(QVariant,QVariant::fromValue(trackById(h,id))),Q_ARG(QVariant,false),Q_ARG(QVariant,false)));
 }
 void advanceTo(Harness &h,int delta,bool automatic){
  QVERIFY(QMetaObject::invokeMethod(h.window,"advance",Q_ARG(QVariant,delta),Q_ARG(QVariant,automatic)));
 }
 QString idByFileName(Harness &h,const QString &fileName){
  for(const auto &entry:h.catalog->tracks()){const auto track=entry.toMap();
   if(QFileInfo(track["fileUrl"].toUrl().toLocalFile()).fileName()==fileName)return track["id"].toString();}
  throw QString("no track for file: "+fileName);
 }
 QStringList playlistIds(Harness &h){
  QStringList result;
  for(const auto &entry:h.catalog->tracks())if(entry.toMap()["inPlaylist"].toBool())result<<entry.toMap()["id"].toString();
  return result;
 }
 // --- slot 1: queue management on a populated real library -------------------
 void queueOperationsPreserveCurrent(){
  Harness h;QVERIFY(h.library.isValid());
  QVERIFY(launchApp(h,false));
  buildLibrary(h.library,*h.catalog);
  const auto alfa=idByFileName(h,"faixa-alfa.wav"),beta=idByFileName(h,"faixa-beta.wav");
  const auto gamma=idByFileName(h,"faixa-gamma.wav"),onda=idByFileName(h,"faixa-onda.wav");
  const auto pico=idByFileName(h,"faixa-pico.wav"),crista=idByFileName(h,"faixa-crista.wav");
  // Start from a selected track (tab 0 = playlist view).
  QVERIFY(QMetaObject::invokeMethod(h.window,"start",Q_ARG(QVariant,QVariant::fromValue(trackById(h,alfa)))));
  QTRY_COMPARE_WITH_TIMEOUT(currentId(h),alfa,5000);
  QTRY_VERIFY_WITH_TIMEOUT(h.audio->playing(),5000);
  // The queue mirrors the canonical playlist order.
  QTRY_COMPARE_WITH_TIMEOUT(jsIds(h.window,"queue").size(),6,5000);
  // Remove two non-current tracks: queue shrinks, current stays.
  h.catalog->removeFromPlaylist(QStringList{pico,crista});
  QTRY_COMPARE_WITH_TIMEOUT(jsIds(h.window,"queue").size(),4,5000);
  QCOMPARE(currentId(h),alfa);
  QVERIFY(h.audio->playing());
  // Add a track back through the UI selection seam; duplicates are ignored.
  // (appendSelection only appends ids not already in the queue; applyQueueOrder
  // then reconciles against naturalQueue order, so assert membership/size.)
  h.window->setProperty("selectedIds",QVariant::fromValue(QStringList{pico}));
  QVERIFY(QMetaObject::invokeMethod(h.window,"appendSelection"));
  QTRY_COMPARE_WITH_TIMEOUT(jsIds(h.window,"queue").size(),5,5000);
  QVERIFY(jsIds(h.window,"queue").contains(pico));
  h.window->setProperty("selectedIds",QVariant::fromValue(QStringList{alfa}));
  QVERIFY(QMetaObject::invokeMethod(h.window,"appendSelection"));
  QTest::qWait(250);
  QCOMPARE(jsIds(h.window,"queue").size(),5);
  QCOMPARE(currentId(h),alfa);
  // Reorder (manual order preserved with queueSortColumn=0); current unchanged.
  auto queue=jsIds(h.window,"queue");std::reverse(queue.begin(),queue.end());
  QVERIFY(QMetaObject::invokeMethod(h.window,"setQueueOrder",Q_ARG(QVariant,QVariant::fromValue(queue))));
  QTRY_COMPARE_WITH_TIMEOUT(jsIds(h.window,"queue"),queue,5000);
  QCOMPARE(currentId(h),alfa);
  QVERIFY(h.audio->playing());
  stopApp(h);
 }
 // --- slot 2: navigation, boundaries, removed/missing current ----------------
 void navigationBoundariesAndRemoval(){
  Harness h;QVERIFY(h.library.isValid());
  QVERIFY(launchApp(h,false));
  buildLibrary(h.library,*h.catalog);
  const auto alfa=idByFileName(h,"faixa-alfa.wav"),beta=idByFileName(h,"faixa-beta.wav");
  const auto gamma=idByFileName(h,"faixa-gamma.wav"),onda=idByFileName(h,"faixa-onda.wav");
  h.catalog->removeFromPlaylist(QStringList{idByFileName(h,"faixa-pico.wav"),idByFileName(h,"faixa-crista.wav")});
  // Pin a deterministic queue order for the navigation assertions.
  // (Named list: braces with commas would split QTest macro arguments.)
  const QStringList pinned{alfa,beta,gamma,onda};
  QVERIFY(QMetaObject::invokeMethod(h.window,"setQueueOrder",Q_ARG(QVariant,QVariant::fromValue(pinned))));
  QTRY_COMPARE_WITH_TIMEOUT(jsIds(h.window,"queue"),pinned,5000);
  playById(h,alfa);QTRY_COMPARE_WITH_TIMEOUT(currentId(h),alfa,5000);
  // Next through the queue to the end; Next at the end is a no-op (repeat off).
  advanceTo(h,1,false);QTRY_COMPARE_WITH_TIMEOUT(currentId(h),beta,5000);
  advanceTo(h,1,false);QTRY_COMPARE_WITH_TIMEOUT(currentId(h),gamma,5000);
  advanceTo(h,1,false);QTRY_COMPARE_WITH_TIMEOUT(currentId(h),onda,5000);
  advanceTo(h,1,false);QTest::qWait(300);
  QCOMPARE(currentId(h),onda);
  // Previous walks back through the queue to the beginning.
  advanceTo(h,-1,false);QTRY_COMPARE_WITH_TIMEOUT(currentId(h),gamma,5000);
  advanceTo(h,-1,false);QTRY_COMPARE_WITH_TIMEOUT(currentId(h),beta,5000);
  advanceTo(h,-1,false);QTRY_COMPARE_WITH_TIMEOUT(currentId(h),alfa,5000);
  // Previous at the beginning is a no-op without wrap (repeat off).
  advanceTo(h,-1,false);QTest::qWait(300);
  QCOMPARE(currentId(h),alfa);
  // Removing the CURRENT track: navigation falls back to the queue.
  h.catalog->removeFromPlaylist(QStringList{alfa});
  QTRY_COMPARE_WITH_TIMEOUT(jsIds(h.window,"queue").size(),3,5000);
  QCOMPARE(currentId(h),alfa);
  advanceTo(h,1,false);QTRY_COMPARE_WITH_TIMEOUT(currentId(h),beta,5000);
  // Previous from the (new) first track stays put (no wrap, repeat off).
  advanceTo(h,-1,false);QTest::qWait(300);
  QCOMPARE(currentId(h),beta);
  // A queued file that disappears is marked missing by the rescan and the
  // queue neighbors skip it.
  QVERIFY(QFile::remove(h.library.filePath("faixa-gamma.wav")));
  h.catalog->rescanFolders();QTRY_VERIFY_WITH_TIMEOUT(!h.catalog->scanning(),10000);
  QVERIFY(h.catalog->trackById(gamma)["missing"].toBool());
  advanceTo(h,1,false);QTRY_COMPARE_WITH_TIMEOUT(currentId(h),onda,5000);
  QVERIFY(!h.catalog->eligiblePlaybackIdsJson(playlistIds(h)).contains(gamma));
  stopApp(h);
 }
 // --- slot 3: shuffle traversal and repeat modes ------------------------------
 void shuffleTraversalAndRepeatModes(){
  Harness h;QVERIFY(h.library.isValid());
  QVERIFY(launchApp(h,false));
  buildLibrary(h.library,*h.catalog);
  const auto alfa=idByFileName(h,"faixa-alfa.wav"),beta=idByFileName(h,"faixa-beta.wav");
  h.catalog->removeFromPlaylist(QStringList{idByFileName(h,"faixa-pico.wav"),idByFileName(h,"faixa-crista.wav")});
  const QStringList pinned{alfa,beta,idByFileName(h,"faixa-gamma.wav"),idByFileName(h,"faixa-onda.wav")};
  QVERIFY(QMetaObject::invokeMethod(h.window,"setQueueOrder",Q_ARG(QVariant,QVariant::fromValue(pinned))));
  QTRY_COMPARE_WITH_TIMEOUT(jsIds(h.window,"queue").size(),4,5000);
  playById(h,alfa);QTRY_COMPARE_WITH_TIMEOUT(currentId(h),alfa,5000);
  // Shuffle: current moves to the front, the rest is permuted - same set.
  const auto before=jsIds(h.window,"queue");
  h.window->setProperty("shuffle",true);
  QTRY_COMPARE_WITH_TIMEOUT(jsIds(h.window,"queue").first(),alfa,5000);
  auto shuffled=jsIds(h.window,"queue");
  QCOMPARE(shuffled.size(),4);
  // (The permutation may legitimately equal the pinned order for small queues.)
  auto sameSet=[&](const QStringList &a,const QStringList &b){auto x=a,toCopy=b;std::sort(x.begin(),x.end());std::sort(toCopy.begin(),toCopy.end());return x==toCopy;};
  QVERIFY(sameSet(shuffled,before));
  // Traversal with repeat OFF visits every track exactly once, then stops.
  QStringList visited{alfa};
  for(int step=0;step<6;++step){
   advanceTo(h,1,true);QTest::qWait(250);
   const auto now=currentId(h);
   if(now==visited.last())break;
   QVERIFY(!visited.contains(now));visited<<now;
  }
  QVERIFY(sameSet(visited,shuffled));
  QCOMPARE(currentId(h),visited.last());
  // Repeat-one replays the current track (and does not duplicate history).
  h.window->setProperty("repeatMode",1);
  const auto repeatTarget=currentId(h);
  const auto historyBefore=jsIds(h.window,"playbackHistory");
  advanceTo(h,1,true);QTest::qWait(300);
  QCOMPARE(currentId(h),repeatTarget);
  QCOMPARE(jsIds(h.window,"playbackHistory"),historyBefore);
  QVERIFY(h.audio->playing());
  // Repeat-all wraps from the last track back to the first.
  h.window->setProperty("repeatMode",2);
  advanceTo(h,1,true);QTest::qWait(300);
  QCOMPARE(currentId(h),visited.first());
  // Repeat-off: walk back to the end, then no automatic advancement happens.
  h.window->setProperty("repeatMode",0);
  for(int step=0;step<visited.size();++step){advanceTo(h,1,true);QTest::qWait(200);}
  QCOMPARE(currentId(h),visited.last());
  advanceTo(h,1,true);QTest::qWait(300);
  QCOMPARE(currentId(h),visited.last());
  // Disabling shuffle restores sequential semantics without corrupting state.
  h.window->setProperty("shuffle",false);
  QTRY_VERIFY_WITH_TIMEOUT(!h.window->property("shuffle").toBool(),5000);
  QCOMPARE(jsIds(h.window,"queue").size(),4);
  QVERIFY(sameSet(jsIds(h.window,"queue"),before));
  QVERIFY(jsIds(h.window,"queue").contains(currentId(h)));
  stopApp(h);
 }
 // --- slot 4: playback-history chronology -------------------------------------
 void historyChronologyWithoutDuplicates(){
  Harness h;QVERIFY(h.library.isValid());
  QVERIFY(launchApp(h,false));
  buildLibrary(h.library,*h.catalog);
  const auto alfa=idByFileName(h,"faixa-alfa.wav"),beta=idByFileName(h,"faixa-beta.wav");
  const auto gamma=idByFileName(h,"faixa-gamma.wav");
  playById(h,alfa);QTRY_COMPARE_WITH_TIMEOUT(currentId(h),alfa,5000);
  // Named lists: braces with commas would split QTest macro arguments.
  // History semantics (Main.qml playTrack): the cursor always ends at the
  // tail, so a backwards play APPENDS a branch; consecutive duplicates are
  // suppressed by the adjacent-equality guard.
  const QStringList one{alfa},two{alfa,beta},three{alfa,beta,gamma},four{alfa,beta,gamma,beta},five{alfa,beta,gamma,beta,alfa};
  QTRY_COMPARE_WITH_TIMEOUT(jsIds(h.window,"playbackHistory"),one,5000);
  playById(h,beta);QTRY_COMPARE_WITH_TIMEOUT(jsIds(h.window,"playbackHistory"),two,5000);
  playById(h,gamma);QTRY_COMPARE_WITH_TIMEOUT(jsIds(h.window,"playbackHistory"),three,5000);
  QCOMPARE(h.window->property("historyCursor").toInt(),2);
  playById(h,beta);QTRY_COMPARE_WITH_TIMEOUT(jsIds(h.window,"playbackHistory"),four,5000);
  QCOMPARE(h.window->property("historyCursor").toInt(),3);
  // The same track twice in a row adds no duplicate entry.
  playById(h,beta);QTest::qWait(300);
  QCOMPARE(jsIds(h.window,"playbackHistory"),four);
  QCOMPARE(h.window->property("historyCursor").toInt(),3);
  playById(h,alfa);QTRY_COMPARE_WITH_TIMEOUT(jsIds(h.window,"playbackHistory"),five,5000);
  QCOMPARE(h.window->property("historyCursor").toInt(),4);
  stopApp(h);
 }
 // --- slot 5: session save -> restart -> restore (real settings file) --------
 void sessionSaveRestoreAcrossRestart(){
  // Isolated settings dir for this slot only: no other slot writes sessions.
  const auto settingsDir=m_isolatedProfile.filePath("session-"+QString(QTest::currentTestFunction()));
  QDir().mkpath(settingsDir);
  qputenv("SONAR_TEST_SETTINGS_DIR",settingsDir.toUtf8());
  QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,settingsDir);
  QTemporaryDir library;QVERIFY(library.isValid());
  const auto db=library.filePath("library.sqlite");
  QString beta;
  // Phase A: persistent profile, real session saved through the app seam.
  {
   Harness h;QVERIFY(launchApp(h,true,db,library.path()));
   buildLibrary(library,*h.catalog);
   beta=idByFileName(h,"faixa-beta.wav");
   playById(h,beta);QTRY_COMPARE_WITH_TIMEOUT(currentId(h),beta,5000);
   h.window->setProperty("shuffle",true);
   h.window->setProperty("repeatMode",2);
   QVERIFY(QMetaObject::invokeMethod(h.window,"savePlaybackSession"));
   QVERIFY(h.desktop->read("playbackSession",QVariant()).isValid());
   QTest::qWait(400); // settings debounce
   // The settings file is flushed when the persistent DesktopServices goes
   // away (writer-thread drain at teardown) - the Phase 2H precedent.
   // QSettings(Ini, UserScope, org, app) resolves to <dir>/org/app.ini.
   stopApp(h);
   QSettings saved(settingsDir+"/SonarModern/SonarModern.ini",QSettings::IniFormat);
   QVERIFY(saved.contains("interface/playbackSession"));
  }
  // Phase B: "restart" - fresh engine/desktop, same SQLite + settings files.
  {
   Harness h;QVERIFY(launchApp(h,true,db,library.path()));
   // The library restores from SQLite; Main.qml onCompleted restores the
   // saved session (current, shuffle, repeat) without autoplaying.
   QTRY_COMPARE_WITH_TIMEOUT(jsIds(h.window,"queue").size(),6,5000);
   QTRY_COMPARE_WITH_TIMEOUT(currentId(h),beta,5000);
   QTRY_VERIFY_WITH_TIMEOUT(h.window->property("shuffle").toBool(),5000);
   QCOMPARE(h.window->property("repeatMode").toInt(),2);
   QVERIFY(!h.window->property("playing").toBool());
   QVERIFY(!h.audio->playing());
   QCOMPARE(h.audio->source(),QUrl{});
   QVERIFY(h.catalog->storageError().isEmpty());
   // Missing-file tolerance: beta disappears before a rescan; the restored
   // queue keeps the entry but eligible playback ids drop it gracefully.
   QVERIFY(QFile::remove(library.filePath("faixa-beta.wav")));
   h.catalog->rescanFolders();QTRY_VERIFY_WITH_TIMEOUT(!h.catalog->scanning(),10000);
   QVERIFY(h.catalog->trackById(beta)["missing"].toBool());
   QVERIFY(!h.catalog->eligiblePlaybackIdsJson(playlistIds(h)).contains(beta));
   stopApp(h);
  }
 }
};
QTEST_MAIN(QueueSessionTest)
#include "QueueSessionTest.moc"

