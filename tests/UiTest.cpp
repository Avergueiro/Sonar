// Phase 2H - focused UiTest subset port (Windows).
//
// Provenance: verbatim line-range extraction of the Linux reference suite
// "Linux/tests/UiTest.cpp" (read-only), assembled without scenario edits so
// every assertion keeps its original intent. Upstream line ranges, in file
// order below:
//   1-132      includes, platform helpers, class header
//   1496-1513  initTestCase (Sonar type registration + isolated profile)
//   204-208    sessionQueueModelPreservesHistory         (areas 6/7 session-queue model)
//   797-821    queueSourcesAndAppend                     (areas 1/2/3 insert, append, order, shuffle)
//   1133-1162  droppedAudioReplacesQueue                 (areas 1/4 replacement, invalid drops, repeat stop)
//   1391-1403  playingTrackFollowsQueue                  (areas 7/2 queue<->list sync)
//   1414-1436  nowPlayingOwnsPlaybackOrder               (areas 2/3/4/7 order ownership)
//   3001-3028  realPlaybackQueueAndModes                 (areas 2/3/4 repeat one/all, shuffle advance)
//   2898-2944  restoredPlaybackKeepsCurrentTrackAndQueue (areas 6/3/7 session save/restore)
//   2945-2958  restoredLibraryDoesNotAutoplay            (areas 6/1 library restore, no autoplay)
//   1764-1784  shuffleHistoryAndVisualOptions            (areas 5/3 history-cursor navigation)
//   762-789    presentationModesAndHistory               (area 5 recent-history persistence)
//   3085-3096  class close + QTEST_MAIN
//
// Scenario bodies are byte-identical to upstream; the only additions are this
// header and the CMake target wiring (CMakeLists.txt "Phase 2H" block).
// Linux-only scenarios (X11/D-Bus/projectM/skins/LauncherIcon/SMTC) are out
// of scope for this milestone - see PHASE2H_REPORT.md.
#include "SessionQueue.h"
#include "ArtworkProvider.h"
#include "DesktopToolTip.h"
#include "UpdateService.h"
#include "TagLibPath.h"
#include "ProfilePaths.h"
#include <QtTest>
#include <QToolTip>
#include <QMenu>
#include <QMetaProperty>
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QScreen>
#include <QQuickItem>
#include <QQuickStyle>
#include <QJSValue>
#include <QJSValueIterator>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QUrlQuery>
#include <QFileDialog>
#include <QTimer>
#include <QScopeGuard>
#include <functional>
#include <taglib/fileref.h>
#include <taglib/tag.h>
#include <taglib/wavfile.h>
#include <taglib/id3v2tag.h>
#include <taglib/attachedpictureframe.h>
#include "Catalog.h"
#include "ListeningStats.h"
#include "EasterEggController.h"
#include "AudioEngine.h"
#if SONAR_ENABLE_MPRIS
#include "MprisService.h"
#endif
#include <QDir>
#include <QProcess>
#include <QRegularExpression>
#include "ProjectMView.h"
#include <QSurfaceFormat>
#include "LocalLyrics.h"
#include "WaveFixture.h"
#include "DesktopServices.h"
#include "LauncherIcon.h"
#ifdef Q_OS_WIN
#include <windows.h>
#include "WindowsMediaIntegration.h"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Media.Control.h>
#include <systemmediatransportcontrolsinterop.h>
#include <future>
#ifdef small
#undef small
#endif
#endif
#include <QMimeData>
#include <QDropEvent>
#include <QDragEnterEvent>
#if SONAR_ENABLE_MPRIS
class TestNotifications final : public QObject {
 Q_OBJECT
 Q_CLASSINFO("D-Bus Interface","org.freedesktop.Notifications")
public:
 QStringList bodies,summaries;
public slots:
 uint Notify(const QString &,uint,const QString &,const QString &summary,const QString &body,const QStringList &,const QVariantMap &,int){summaries.append(summary);bodies.append(body);return uint(bodies.size());}
};
class TestMediaKeys final : public QObject {
 Q_OBJECT
 Q_CLASSINFO("D-Bus Interface","org.gnome.SettingsDaemon.MediaKeys")
public:
 int grabs=0,releases=0;
 QString application;
public slots:
 void GrabMediaPlayerKeys(const QString &app,uint){application=app;++grabs;}
 void ReleaseMediaPlayerKeys(const QString &app){if(app==application)++releases;}
signals:
 void MediaPlayerKeyPressed(const QString &application,const QString &key);
};
#endif
QList<QRect> nativeWorkareas(){
 // On multi-monitor X11, QScreen may report the physical screen as its workarea.
 // Read the window manager's per-monitor reservations once at this boundary.
 QProcess query;query.start("xprop",{"-root","_NET_CURRENT_DESKTOP"});if(!query.waitForFinished(3000)||query.exitCode()!=0)return {};
 const auto desktop=QRegularExpression("=\\s*([0-9]+)").match(QString::fromUtf8(query.readAllStandardOutput()));if(!desktop.hasMatch())return {};
 query.start("xprop",{"-root","_GTK_WORKAREAS_D"+desktop.captured(1)});if(!query.waitForFinished(3000)||query.exitCode()!=0)return {};
 const auto values=QString::fromUtf8(query.readAllStandardOutput()).section('=',1).split(',',Qt::SkipEmptyParts);if(values.isEmpty()||values.size()%4)return {};
 QList<QRect> result;for(int offset=0;offset<values.size();offset+=4){qint64 coordinates[4];for(int field=0;field<4;++field){bool ok=false;coordinates[field]=values[offset+field].trimmed().toLongLong(&ok);if(!ok)return {};}const QRect area{int(coordinates[0]),int(coordinates[1]),int(coordinates[2]),int(coordinates[3])};if(!area.isValid())return {};result.append(area);}return result;
}
QMenu *nativeMenuFor(QObject *source){
 for(auto *widget:QApplication::topLevelWidgets())if(widget->objectName()=="sonarNativeMenu"&&widget->property("sourceMenuName").toString()==source->objectName()&&widget->isVisible())return qobject_cast<QMenu*>(widget);
 return nullptr;
}
bool presentedMenuVisible(QObject *source){return source->property("visible").toBool()||nativeMenuFor(source);}
bool closePresentedMenu(QObject *source){if(auto *menu=nativeMenuFor(source)){menu->close();return true;}return QMetaObject::invokeMethod(source,"close");}
// Qt versions can expose QML var arrays as QVariantList or QJSValue.
QJSValue jsProperty(QObject *object,const char *name){
 const auto value=object->property(name);
 if(value.metaType()==QMetaType::fromType<QJSValue>())return value.value<QJSValue>();
 return qmlEngine(object)->toScriptValue(value);
}
QImage grabItem(QQuickWindow *window,QQuickItem *item){
 const auto bounds=item->mapRectToScene(item->boundingRect());
 const auto frame=window->grabWindow();const auto dpr=frame.devicePixelRatio();
 return frame.copy(QRect(qRound(bounds.x()*dpr),qRound(bounds.y()*dpr),qRound(bounds.width()*dpr),qRound(bounds.height()*dpr)));
}
void dragMouse(QWindow *window,const QPoint &start,const QPoint &end){
 QTest::mousePress(window,Qt::LeftButton,Qt::NoModifier,start);
 for(int step=1;step<=8;++step)QTest::mouseMove(window,start+(end-start)*step/8,15);
 QTest::mouseRelease(window,Qt::LeftButton,Qt::NoModifier,end);
}
QQuickItem *findItemTree(QQuickItem *item,const QString &name) {
 if(item->objectName()==name)return item;
 for(auto *child:item->childItems())if(auto *found=findItemTree(child,name))return found;
 return nullptr;
}
QQuickItem *findItem(QQuickItem *item,const QString &name) {
 if(auto *found=findItemTree(item,name))return found;
 if(item->window())for(auto *window:item->window()->findChildren<QQuickWindow*>())if(auto *found=findItemTree(window->contentItem(),name))return found;
 return nullptr;
}
class UiTest : public QObject {
 Q_OBJECT
 QTemporaryDir m_isolatedProfile;
private slots:

 void initTestCase(){
  qmlRegisterType<SessionQueue>("Sonar",1,0,"SessionQueue");
 qmlRegisterType<UpdateService>("Sonar",1,0,"UpdateService");
 qmlRegisterUncreatableType<DesktopToolTip>("Sonar",1,0,"DesktopToolTip","Attached tooltip properties");
  QQuickWindow::setDefaultAlphaBuffer(true);
  QQuickStyle::setStyle("Basic");
  // Never let a direct UI-test/CTest invocation reset real application settings.
  QVERIFY(m_isolatedProfile.isValid());
  const auto root=m_isolatedProfile.filePath("settings");
  qputenv("SONAR_MODERN_PROFILE_DIR",m_isolatedProfile.path().toUtf8());
  qputenv("SONAR_TEST_ISOLATED_SETTINGS","1");qputenv("SONAR_TEST_SETTINGS_DIR",root.toUtf8());
  QSettings::setDefaultFormat(QSettings::IniFormat);
  QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,root);
qmlRegisterType<ListeningStats>("Sonar",1,0,"ListeningStats");qmlRegisterType<EasterEggController>("Sonar",1,0,"EasterEggController");
#if SONAR_ENABLE_PROJECTM && !SONAR_PROJECTM_MODERN
QSurfaceFormat format;format.setVersion(2,1);format.setProfile(QSurfaceFormat::CompatibilityProfile);QSurfaceFormat::setDefaultFormat(format);QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
#endif
qmlRegisterType<ProjectMView>("Sonar",1,0,"ProjectMView");qmlRegisterType<LocalLyrics>("Sonar",1,0,"LocalLyrics");}

 void sessionQueueModelPreservesHistory(){
  SessionQueue session;QStringList ids;for(int i=0;i<30;++i)ids<<QString::number(i);session.resetFrom("4",ids);QCOMPARE(session.count(),11);QCOMPARE(session.trackAt(0).value("id").toString(),QString("4"));QSignalSpy inserts(&session,&QAbstractItemModel::rowsInserted);
  for(int i=5;i<20;++i)session.visit(QString::number(i),ids);QCOMPARE(session.currentIndex(),15);QCOMPARE(session.count(),26);QCOMPARE(session.trackAt(0).value("id").toString(),QString("4"));QVERIFY(inserts.size()>0);session.visit("4",ids);QCOMPARE(session.count(),26);QCOMPARE(session.currentIndex(),0);auto reversed=ids;std::reverse(reversed.begin(),reversed.end());session.reconcile("4",reversed);QCOMPARE(session.trackAt(15).value("id").toString(),QString("19"));
  session.resetFrom("20",ids);QCOMPARE(session.count(),10);session.visit("19",ids);QCOMPARE(session.currentIndex(),10);QCOMPARE(session.trackAt(0).value("id").toString(),QString("20"));QCOMPARE(session.trackAt(10).value("id").toString(),QString("19"));session.clear();QCOMPARE(session.count(),0);QCOMPARE(session.currentIndex(),-1);
 }

 void queueSourcesAndAppend(){
  QTemporaryDir dir;AudioEngine audio(nullptr,true);Catalog catalog(nullptr,false,dir.filePath("queue.sqlite"));QTRY_VERIFY(catalog.libraryReady());DesktopServices desktop(false);QQmlApplicationEngine engine;
  QVariantList files;for(int i=0;i<8;i++)files.append(QUrl::fromLocalFile(wave(dir.filePath(QString("Queue %1.wav").arg(i,2,10,QChar('0'))),30)));
  catalog.addFiles(files);QTRY_COMPARE(catalog.metadataPending(),0);const auto all=catalog.filteredTracks(1,"",1,true);QCOMPARE(all.size(),8);
  for(int i:{0,2,4,6})catalog.toggleLiked(all[i].toMap()["id"].toString());for(int i:{1,3,5})catalog.toggleFavorite(all[i].toMap()["id"].toString());
  engine.rootContext()->setContextProperty("audioEngine",&audio);engine.rootContext()->setContextProperty("catalog",&catalog);engine.rootContext()->setContextProperty("desktop",&desktop);engine.load(QUrl("qrc:/qml/Main.qml"));QVERIFY(!engine.rootObjects().isEmpty());auto *w=qobject_cast<QQuickWindow*>(engine.rootObjects().first());QVERIFY(QTest::qWaitForWindowExposed(w));w->setProperty("theme",1);w->setProperty("sortColumn",1);
  auto ids=[&](){QStringList result;auto value=jsProperty(w,"queue");for(int i=0;i<value.property("length").toInt();i++)result<<value.property(i).toString();return result;};
  auto invoke=[&](const char *name,const QVariant &v){return QMetaObject::invokeMethod(w,name,Q_ARG(QVariant,v));};
  auto advance=[&](int delta){return QMetaObject::invokeMethod(w,"advance",Q_ARG(QVariant,QVariant(delta)),Q_ARG(QVariant,QVariant(false)));};
  w->setProperty("tab",1);QVERIFY(invoke("start",all[3]));QTRY_VERIFY(audio.playing());QCOMPARE(w->property("tab").toInt(),1);QCOMPARE(ids(),catalog.idsForTracks(all));QVERIFY(w->property("nowPlayingPulse").toInt()>0);
  QVERIFY(advance(-1));QTRY_COMPARE(audio.source(),all[2].toMap()["fileUrl"].toUrl());QVERIFY(advance(1));QTRY_COMPARE(audio.source(),all[3].toMap()["fileUrl"].toUrl());QVERIFY(advance(1));QTRY_COMPARE(audio.source(),all[4].toMap()["fileUrl"].toUrl());QCOMPARE(w->property("tab").toInt(),1);QTRY_COMPARE(w->property("nowPlayingPulse").toInt(),0);
  const auto liked=catalog.filteredTracks(3,"",1,true);w->setProperty("tab",3);QVERIFY(invoke("start",liked[1]));QTRY_COMPARE(ids(),catalog.idsForTracks(liked));QCOMPARE(w->property("tab").toInt(),3);QVERIFY(advance(-1));QTRY_COMPARE(audio.source(),liked[0].toMap()["fileUrl"].toUrl());
  w->setProperty("shuffle",true);auto shuffled=ids();auto expected=catalog.idsForTracks(liked);QSet<QString> played;played.insert(jsProperty(w,"current").property("id").toString());for(int i=1;i<shuffled.size();i++){QVERIFY(advance(1));QTRY_COMPARE(jsProperty(w,"current").property("id").toString(),shuffled[i]);played.insert(shuffled[i]);}QCOMPARE(played,QSet<QString>(expected.begin(),expected.end()));w->setProperty("shuffle",false);QCOMPARE(ids(),expected);
  const auto favorites=catalog.filteredTracks(2,"",1,true);w->setProperty("tab",2);QVERIFY(invoke("start",favorites[1]));QCOMPARE(ids(),catalog.idsForTracks(favorites));QVERIFY(advance(-1));QTRY_COMPARE(audio.source(),favorites[0].toMap()["fileUrl"].toUrl());QCOMPARE(w->property("tab").toInt(),2);
  // Play just a selection; then append a selection from a different source without a reload.
  w->setProperty("tab",3);const QStringList selected{liked[0].toMap()["id"].toString(),liked[2].toMap()["id"].toString()};w->setProperty("selectedIds",selected);QVERIFY(QMetaObject::invokeMethod(w,"playSelection"));QCOMPARE(ids(),selected);QTRY_VERIFY(audio.playing());const auto before=audio.source();
  w->setProperty("tab",1);const QStringList extra{all[1].toMap()["id"].toString(),all[3].toMap()["id"].toString(),all[7].toMap()["id"].toString()};w->setProperty("selectedIds",extra);
  auto *text=findItem(w->contentItem(),("trackText-"+extra[0]).toUtf8().constData());QVERIFY(text);QTest::mouseClick(w,Qt::RightButton,Qt::NoModifier,text->mapToScene(text->boundingRect().center()).toPoint());auto *menu=w->findChild<QObject*>("trackContextMenu");QVERIFY(menu);if(QGuiApplication::platformName()!="offscreen"){QTRY_VERIFY(presentedMenuVisible(menu));QVERIFY(closePresentedMenu(menu));}QCOMPARE(jsProperty(w,"selectedIds").property("length").toInt(),3);
  auto *action=w->findChild<QObject*>("appendQueueAction");QVERIFY(action);QVERIFY(QMetaObject::invokeMethod(action,"triggered"));QCOMPARE(ids(),(QStringList{all[0].toMap()["id"].toString(),all[1].toMap()["id"].toString(),all[3].toMap()["id"].toString(),all[4].toMap()["id"].toString(),all[7].toMap()["id"].toString()}));QCOMPARE(audio.source(),before);QVERIFY(audio.playing());QCOMPARE(w->property("tab").toInt(),1);
  QVERIFY(QMetaObject::invokeMethod(w,"appendSelection"));QCOMPARE(ids(),(QStringList{all[0].toMap()["id"].toString(),all[1].toMap()["id"].toString(),all[3].toMap()["id"].toString(),all[4].toMap()["id"].toString(),all[7].toMap()["id"].toString()})); // no duplicates
  w->setProperty("repeatMode",1);QVERIFY(QMetaObject::invokeMethod(w,"advance",Q_ARG(QVariant,QVariant(1)),Q_ARG(QVariant,QVariant(true))));QTRY_COMPARE(audio.source(),before);
  w->setProperty("repeatMode",2);
  QVERIFY(QMetaObject::invokeMethod(w,"playTrack",Q_ARG(QVariant,catalog.trackById(extra.last())),Q_ARG(QVariant,QVariant(false)),Q_ARG(QVariant,QVariant(false))));QVERIFY(advance(1));QTRY_COMPARE(audio.source(),catalog.trackById(selected.first())["fileUrl"].toUrl());
  audio.pause();
 }

 void droppedAudioReplacesQueue(){
  QTemporaryDir dir;AudioEngine audio(nullptr,true);Catalog catalog(nullptr,false);DesktopServices desktop(false);QQmlApplicationEngine engine;
  engine.rootContext()->setContextProperty("audioEngine",&audio);engine.rootContext()->setContextProperty("catalog",&catalog);engine.rootContext()->setContextProperty("desktop",&desktop);
  engine.load(QUrl("qrc:/qml/Main.qml"));QVERIFY(!engine.rootObjects().isEmpty());
  auto *w=qobject_cast<QQuickWindow*>(engine.rootObjects().first());QVERIFY(QTest::qWaitForWindowExposed(w));
  const auto old=QUrl::fromLocalFile(wave(dir.filePath("old.wav"),40));catalog.addFiles({old});
  const auto original=catalog.tracks()[0].toMap();catalog.toggleFavorite(original["id"].toString());catalog.toggleLiked(original["id"].toString());
  QVERIFY(catalog.createPlaylist("Saved",true));QVERIFY(catalog.selectPlaylist(0));
  QVERIFY(QMetaObject::invokeMethod(w,"start",Q_ARG(QVariant,original)));QTRY_VERIFY(audio.playing());
  const auto first=QUrl::fromLocalFile(wave(dir.filePath(QString::fromUtf8("primeira música.wav")),40));
  const auto second=QUrl::fromLocalFile(wave(dir.filePath("second.wav"),40));
  QMimeData mime;mime.setUrls({first,second,first,QUrl("https://example.com/remote.mp3")});
  // Deliver actual Qt drag/drop events to the window, not just its helper function.
  QDragEnterEvent enter(QPoint(200,200),Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);QCoreApplication::sendEvent(w,&enter);QVERIFY(enter.isAccepted());
  QDropEvent drop(QPointF(200,200),Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);QCoreApplication::sendEvent(w,&drop);QVERIFY(drop.isAccepted());
  QTRY_COMPARE(audio.source(),first);QTRY_VERIFY(audio.playing());
  QCOMPARE(catalog.tracks().size(),3);QCOMPARE(catalog.playlistCount(),2);QCOMPARE(jsProperty(w,"queue").property("length").toInt(),2);
  QVERIFY(catalog.trackById(original["id"].toString())["favorite"].toBool());QVERIFY(catalog.trackById(original["id"].toString())["liked"].toBool());
  QVERIFY(!catalog.trackById(original["id"].toString())["inPlaylist"].toBool());
  QVERIFY(QMetaObject::invokeMethod(w,"advance",Q_ARG(QVariant,1),Q_ARG(QVariant,false)));QTRY_COMPARE(audio.source(),second);
  QVERIFY(QMetaObject::invokeMethod(w,"advance",Q_ARG(QVariant,1),Q_ARG(QVariant,true)));QTRY_VERIFY(!w->property("playing").toBool());QCOMPARE(audio.source(),second);
  // Invalid drops never wipe the current queue or start network playback.
  auto text=dir.filePath("notes.txt");{QFile f(text);QVERIFY(f.open(QIODevice::WriteOnly));f.write("not audio");}
  QVERIFY(catalog.replacePlaybackFiles({QUrl::fromLocalFile(text),QUrl("https://example.com/song.mp3"),QUrl::fromLocalFile(dir.path())}).isEmpty());QCOMPARE(catalog.playlistCount(),2);
  QVERIFY(catalog.selectPlaylist(1));QCOMPARE(catalog.playlistCount(),1);QCOMPARE(catalog.filteredTracks(0,"",0,true)[0].toMap()["id"],original["id"]);
  // The modern player also accepts drops in the narrow layout.
  w->resize(480,760);QTest::qWait(100);
  QMimeData single;single.setUrls({first});QDragEnterEvent skinEnter(QPoint(50,50),Qt::CopyAction,&single,Qt::LeftButton,Qt::NoModifier);QCoreApplication::sendEvent(w,&skinEnter);
  QDropEvent skinDrop(QPointF(50,50),Qt::CopyAction,&single,Qt::LeftButton,Qt::NoModifier);QCoreApplication::sendEvent(w,&skinDrop);QVERIFY(skinDrop.isAccepted());QCOMPARE(w->property("activeSkin").toInt(),0);QCOMPARE(catalog.playlistCount(),1);QTRY_COMPARE(audio.source(),first);QTRY_VERIFY(audio.playing());
 }

 void playingTrackFollowsQueue(){
  QTemporaryDir dir;AudioEngine audio(nullptr,true);Catalog catalog(nullptr,false);DesktopServices desktop(false);QQmlApplicationEngine engine;
  for(int i=0;i<90;++i)catalog.addFiles({QUrl::fromLocalFile(wave(dir.filePath(QString("song-%1.wav").arg(i,3,10,QChar('0'))),1))});QTRY_COMPARE(catalog.metadataPending(),0);
  engine.rootContext()->setContextProperty("audioEngine",&audio);engine.rootContext()->setContextProperty("catalog",&catalog);engine.rootContext()->setContextProperty("desktop",&desktop);engine.load(QUrl("qrc:/qml/Main.qml"));QVERIFY(!engine.rootObjects().isEmpty());
  auto *w=qobject_cast<QQuickWindow*>(engine.rootObjects().first());QVERIFY(QTest::qWaitForWindowExposed(w));w->resize(1100,800);w->setProperty("sortColumn",0);w->setProperty("tab",0);QTest::qWait(300);
  auto *list=findItem(w->contentItem(),"trackList");QVERIFY(list);QTRY_COMPARE(list->property("count").toInt(),90);
  const auto rows=catalog.filteredTracks(0,"",0,true);const auto first=rows.first().toMap(),last=rows.last().toMap();
  // Start near the end, then scroll away: Next must reveal the actual next row.
  QVERIFY(QMetaObject::invokeMethod(w,"playTrack",Q_ARG(QVariant,rows[88]),Q_ARG(QVariant,false),Q_ARG(QVariant,false)));
  QTRY_VERIFY(audio.playing());QTest::qWait(80);list->setProperty("contentY",0);QVERIFY(QMetaObject::invokeMethod(w,"advance",Q_ARG(QVariant,1),Q_ARG(QVariant,false)));
  QTRY_COMPARE(jsProperty(w,"current").property("id").toString(),last["id"].toString());QTRY_VERIFY(list->property("contentY").toDouble()>4000);
  const double before=list->property("contentY").toDouble();catalog.toggleFavorite(last["id"].toString());QTest::qWait(250);QVERIFY(std::abs(list->property("contentY").toDouble()-before)<2);audio.clear();
 }

 void nowPlayingOwnsPlaybackOrder(){
  QTemporaryDir dir;AudioEngine audio(nullptr,true);Catalog catalog(nullptr,false);DesktopServices desktop(false);QQmlApplicationEngine engine;engine.addImageProvider("artwork",new ArtworkProvider(dir.filePath("cache")));
  QVariantList files;for(const auto &name:QStringList{"Zulu","Bravo","Echo","Alpha","Hotel","Charlie","Golf","Delta"})files.append(QUrl::fromLocalFile(wave(dir.filePath(name+".wav"),30)));catalog.addFiles(files);QTRY_COMPARE(catalog.metadataPending(),0);
  engine.rootContext()->setContextProperty("audioEngine",&audio);engine.rootContext()->setContextProperty("catalog",&catalog);engine.rootContext()->setContextProperty("desktop",&desktop);engine.load(QUrl("qrc:/qml/Main.qml"));QVERIFY(!engine.rootObjects().isEmpty());auto *w=qobject_cast<QQuickWindow*>(engine.rootObjects().first());QVERIFY(QTest::qWaitForWindowExposed(w));
  auto ids=[&](const char *property){return catalog.idsForTracks(jsProperty(w,property).toVariant().toList());};
  auto order=[&]{return catalog.idsForTracks(catalog.filteredTracks(0,"",0,true));};
  auto current=[&]{return jsProperty(w,"current").property("id").toString();};
  auto next=[&](int direction,bool automatic=false){return QMetaObject::invokeMethod(w,"advance",Q_ARG(QVariant,direction),Q_ARG(QVariant,automatic));};
  auto visibleMatches=[&]{QVERIFY(QMetaObject::invokeMethod(w,"refreshRows"));QCOMPARE(ids("rows"),order());QStringList queue;auto q=jsProperty(w,"queue");for(int i=0;i<q.property("length").toInt();++i)queue<<q.property(i).toString();QCOMPARE(queue,order());};
  w->setProperty("tab",1);w->setProperty("sortColumn",1);w->setProperty("ascending",true);QVERIFY(QMetaObject::invokeMethod(w,"refreshRows"));auto sorted=catalog.idsForTracks(catalog.filteredTracks(1,"",1,true));
  QVERIFY(QMetaObject::invokeMethod(w,"start",Q_ARG(QVariant,catalog.trackById(sorted.first()))));QTRY_VERIFY(audio.playing());w->setProperty("tab",0);visibleMatches();QCOMPARE(order(),sorted);
  for(int i=1;i<sorted.size();++i){QVERIFY(next(1,i%2));QCOMPARE(current(),sorted[i]);visibleMatches();}
  const auto source=audio.source();w->setProperty("shuffle",true);visibleMatches();auto shuffled=order();QCOMPARE(shuffled.first(),sorted.last());auto sortedShuffled=shuffled;sortedShuffled.sort();auto members=sorted;members.sort();QCOMPARE(sortedShuffled,members);QCOMPARE(audio.source(),source);
  // Order By can change while shuffle stays on, but must not silently sort the visible queue.
  w->setProperty("ascending",false);visibleMatches();QCOMPARE(order(),shuffled);catalog.toggleFavorite(shuffled[2]);visibleMatches();QCOMPARE(order(),shuffled);
  for(int i=1;i<shuffled.size();++i){QVERIFY(next(1));QCOMPARE(current(),shuffled[i]);}
  w->setProperty("repeatMode",2);QVERIFY(next(1,true));QCOMPARE(current(),shuffled.first());QCOMPARE(order(),shuffled);
  w->setProperty("shuffle",false);auto descending=sorted;std::reverse(descending.begin(),descending.end());visibleMatches();QCOMPARE(order(),descending);
  QVERIFY(QMetaObject::invokeMethod(w,"playTrack",Q_ARG(QVariant,catalog.trackById(descending.first())),Q_ARG(QVariant,false),Q_ARG(QVariant,false)));QVERIFY(next(1));QCOMPARE(current(),descending[1]);
  w->setProperty("tab",1);w->setProperty("ascending",true);w->setProperty("sortColumn",3);w->setProperty("tab",0);visibleMatches();QCOMPARE(order(),descending);QCOMPARE(w->property("sortColumn").toInt(),1);QVERIFY(!w->property("ascending").toBool());
  auto *search=findItem(w->contentItem(),"searchField");QVERIFY(search);search->setProperty("text","Alpha");QVERIFY(QMetaObject::invokeMethod(w,"refreshRows"));QCOMPARE(order(),descending);search->setProperty("text","");
  w->setProperty("shuffle",true);auto beforeRemoval=order();catalog.removeFromPlaylist({beforeRemoval[2]});QVERIFY(QMetaObject::invokeMethod(w,"refreshRows"));QCOMPARE(order().size(),7);QVERIFY(!order().contains(beforeRemoval[2]));visibleMatches();w->setProperty("shuffle",false);descending.removeAll(beforeRemoval[2]);QCOMPARE(order(),descending);visibleMatches();audio.clear();
 }

 void realPlaybackQueueAndModes(){
  QTemporaryDir directory;QVERIFY(directory.isValid());const auto first=QUrl::fromLocalFile(wave(directory.filePath("A.wav"),3));const auto second=QUrl::fromLocalFile(wave(directory.filePath("B.wav"),2,880));
  AudioEngine audio(nullptr,true);Catalog catalog(nullptr,false);DesktopServices desktop(false);QQmlApplicationEngine engine;
  connect(&audio,&AudioEngine::metadataChanged,&catalog,[&]{catalog.updateMetadata(audio.source(),audio.metadata());});
  connect(&audio,&AudioEngine::durationChanged,&catalog,[&]{if(audio.duration()>0)catalog.updateMetadata(audio.source(),{{"seconds",int(std::ceil(audio.duration()))}});});
  engine.rootContext()->setContextProperty("audioEngine",&audio);engine.rootContext()->setContextProperty("catalog",&catalog);engine.rootContext()->setContextProperty("desktop",&desktop);
  engine.load(QUrl("qrc:/qml/Main.qml"));QVERIFY(!engine.rootObjects().isEmpty());auto *w=qobject_cast<QQuickWindow*>(engine.rootObjects().first());QVERIFY(w);
  QVERIFY(!w->property("demoMode").toBool());QVERIFY(!w->property("playing").toBool());
  catalog.addFiles({first,second});const auto track=catalog.tracks()[0];const auto id=track.toMap()["id"].toString();
  QSignalSpy loads(&audio,&AudioEngine::requestLoad);
  QVERIFY(QMetaObject::invokeMethod(w,"start",Q_ARG(QVariant,track)));QTRY_VERIFY_WITH_TIMEOUT(audio.playing(),5000);QTRY_VERIFY(w->property("playing").toBool());QTRY_VERIFY(w->property("trackDuration").toDouble()>2.9);
  QTRY_VERIFY(catalog.tracks()[0].toMap()["seconds"].toInt()>=3);
  w->setProperty("soundVolume",12);QCOMPARE(audio.volume(),0.12);
  QVERIFY(QMetaObject::invokeMethod(w,"togglePlayback"));QTRY_VERIFY(!audio.playing());
  QVERIFY(QMetaObject::invokeMethod(w,"setMode",Q_ARG(QVariant,QVariant(1))));QVERIFY(w->property("compact").toBool());
  QVERIFY(QMetaObject::invokeMethod(w,"setMode",Q_ARG(QVariant,QVariant(2))));QVERIFY(w->property("immersive").toBool());QVERIFY(!audio.playing());
  QVERIFY(QMetaObject::invokeMethod(w,"togglePlayback"));QTRY_VERIFY(audio.playing());
  w->setProperty("repeatMode",1);QTRY_VERIFY(audio.seekable());audio.seek(2.85);QTRY_VERIFY_WITH_TIMEOUT(loads.count()>=2,4000);QCOMPARE(audio.source(),first);QTRY_VERIFY(audio.playing());
  w->setProperty("repeatMode",2);QTRY_VERIFY(audio.seekable());audio.seek(2.85);QTRY_COMPARE_WITH_TIMEOUT(audio.source(),second,4000);QTRY_VERIFY(audio.playing());
  QTRY_VERIFY(audio.seekable());audio.seek(1.85);QTRY_COMPARE_WITH_TIMEOUT(audio.source(),first,4000);QTRY_VERIFY(audio.playing());
  w->setProperty("shuffle",true);QVERIFY(QMetaObject::invokeMethod(w,"advance",Q_ARG(QVariant,QVariant(1)),Q_ARG(QVariant,QVariant(false))));QTRY_COMPARE(audio.source(),second);
  catalog.toggleFavorite(id);w->setProperty("tab",2);w->setProperty("shuffle",false);w->setProperty("repeatMode",0);
  QVERIFY(QMetaObject::invokeMethod(w,"start",Q_ARG(QVariant,catalog.tracks()[0])));QTRY_VERIFY(audio.playing());QCOMPARE(jsProperty(w,"queue").property("length").toInt(),1);
  QTest::qWait(200);QVERIFY(w->grabWindow().save((QDir::tempPath()+"/sonar-phase2-playback.png")));
  QTRY_VERIFY(audio.seekable());audio.seek(2.85);QTRY_VERIFY_WITH_TIMEOUT(!audio.playing(),4000);QCOMPARE(audio.source(),first);
  QString error;const auto savePath=directory.filePath("real.sonar.json");QVERIFY(DesktopServices::writePlaylist(savePath,catalog.tracks(),&error));QFile file(savePath);QVERIFY(file.open(QIODevice::ReadOnly));QVERIFY(!QJsonDocument::fromJson(file.readAll()).object()["simulated"].toBool());
  audio.clear();
 }

 void restoredPlaybackKeepsCurrentTrackAndQueue(){
  QTemporaryDir directory;QVERIFY(directory.isValid());
  QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,directory.filePath("preferences"));
  const auto settings=qScopeGuard([&]{QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,m_isolatedProfile.filePath("settings"));});
  const auto db=directory.filePath("library.sqlite");
  const auto firstUrl=QUrl::fromLocalFile(wave(directory.filePath("A.wav"),30));
  const auto secondUrl=QUrl::fromLocalFile(wave(directory.filePath("B.wav"),30));
  QString first,second;
  QStringList savedQueue;
  auto configure=[](QQmlApplicationEngine &engine,Catalog &catalog,AudioEngine &audio,DesktopServices &desktop){
   engine.rootContext()->setContextProperty("audioEngine",&audio);
   engine.rootContext()->setContextProperty("catalog",&catalog);
   engine.rootContext()->setContextProperty("desktop",&desktop);
   engine.load(QUrl("qrc:/qml/Main.qml"));
  };
  {
   AudioEngine audio(nullptr,true);Catalog catalog(nullptr,false,db);DesktopServices desktop(true);QQmlApplicationEngine engine;
   configure(engine,catalog,audio,desktop);QVERIFY(!engine.rootObjects().isEmpty());
   auto *w=engine.rootObjects().first();
   QTRY_VERIFY(catalog.libraryReady());
   first=catalog.addFiles({firstUrl});second=catalog.addFiles({secondUrl});
   QTRY_COMPARE(catalog.metadataPending(),0);
   const auto ids=QVariant(QStringList{first,second});
   QVERIFY(QMetaObject::invokeMethod(w,"playCollection",Q_ARG(QVariant,ids),Q_ARG(QVariant,false),Q_ARG(QVariant,second)));
   QTRY_COMPARE(audio.source(),secondUrl);
   w->setProperty("shuffle",true);w->setProperty("repeatMode",2);
   savedQueue=QJsonDocument::fromJson(catalog.playbackIdsJson().toUtf8()).toVariant().toStringList();
   QCOMPARE(savedQueue,QStringList({second,first}));
   QVERIFY(QMetaObject::invokeMethod(w,"savePlaybackSession"));
  }
  {
   AudioEngine audio(nullptr,true);Catalog catalog(nullptr,false,db);DesktopServices desktop(true);QQmlApplicationEngine engine;
   QSignalSpy loads(&audio,&AudioEngine::requestLoad);
   configure(engine,catalog,audio,desktop);QVERIFY(!engine.rootObjects().isEmpty());
   auto *w=engine.rootObjects().first();
   QTRY_VERIFY(w->property("playbackSessionRestored").toBool());
   QCOMPARE(QJsonDocument::fromJson(catalog.playbackIdsJson().toUtf8()).toVariant().toStringList(),savedQueue);
   QCOMPARE(jsProperty(w,"current").property("id").toString(),second);
   QVERIFY(w->property("shuffle").toBool());
   QCOMPARE(w->property("repeatMode").toInt(),2);
   QCOMPARE(loads.count(),0);
   w->setProperty("shuffle",false);
   QCOMPARE(QJsonDocument::fromJson(catalog.playbackIdsJson().toUtf8()).toVariant().toStringList(),QStringList({first,second}));
   QVERIFY(QMetaObject::invokeMethod(w,"togglePlayback"));
   QTRY_COMPARE(audio.source(),secondUrl);
  }
 }

 void restoredLibraryDoesNotAutoplay(){
  QTemporaryDir directory;QVERIFY(directory.isValid());const auto db=directory.filePath("library.sqlite");const auto url=QUrl::fromLocalFile(wave(directory.filePath("persisted.wav"),3));QString id;
  {Catalog catalog(nullptr,false,db);QTRY_VERIFY(catalog.libraryReady());id=catalog.addFiles({url});QTRY_COMPARE(catalog.metadataPending(),0);QVERIFY(catalog.addFolder(QUrl::fromLocalFile(directory.path())));QTRY_VERIFY(!catalog.scanning());catalog.toggleFavorite(id);}
  AudioEngine audio(nullptr,true);Catalog catalog(nullptr,false,db);DesktopServices desktop(false);QQmlApplicationEngine engine;
  engine.rootContext()->setContextProperty("audioEngine",&audio);engine.rootContext()->setContextProperty("catalog",&catalog);engine.rootContext()->setContextProperty("desktop",&desktop);
  QSignalSpy loads(&audio,&AudioEngine::requestLoad);engine.load(QUrl("qrc:/qml/Main.qml"));QVERIFY(!engine.rootObjects().isEmpty());auto *w=qobject_cast<QQuickWindow*>(engine.rootObjects().first());QVERIFY(w);
  QTRY_VERIFY(catalog.libraryReady());QTRY_COMPARE(jsProperty(w,"rows").property("length").toInt(),1);QVERIFY(!audio.playing());QCOMPARE(loads.count(),0);QVERIFY(audio.source().isEmpty());QCOMPARE(jsProperty(w,"current").property("id").toString(),id);
  QVERIFY(QTest::qWaitForWindowExposed(w));
  QCOMPARE(catalog.folders().size(),1);auto *preferences=w->findChild<QObject*>("preferencesDialog");QVERIFY(preferences);QVERIFY(QMetaObject::invokeMethod(preferences,"open"));QTRY_VERIFY(preferences->property("visible").toBool());preferences->setProperty("section",2);
  auto *rescan=findItem(w->contentItem(),"rescanLibraryButton");QVERIFY(rescan&&rescan->isEnabled());QVERIFY(w->grabWindow().save((QDir::tempPath()+"/sonar-library-settings.png")));QVERIFY(QMetaObject::invokeMethod(preferences,"close"));
  w->setProperty("tab",2);QTRY_COMPARE(jsProperty(w,"rows").property("length").toInt(),1);
  QVERIFY(QMetaObject::invokeMethod(w,"togglePlayback"));QTRY_VERIFY(audio.playing());QCOMPARE(audio.source(),url);
  QVERIFY(QMetaObject::invokeMethod(w,"clearPlaylist"));QVERIFY(!audio.playing());QVERIFY(audio.source().isEmpty());QVERIFY(catalog.tracks()[0].toMap()["favorite"].toBool());
 }

 void shuffleHistoryAndVisualOptions(){
  AudioEngine audio(nullptr,true);Catalog catalog;DesktopServices desktop(false);QQmlApplicationEngine engine;
  engine.rootContext()->setContextProperty("audioEngine",&audio);engine.rootContext()->setContextProperty("catalog",&catalog);engine.rootContext()->setContextProperty("desktop",&desktop);engine.load(QUrl("qrc:/qml/Main.qml"));
  auto *w=qobject_cast<QQuickWindow*>(engine.rootObjects().first());QVERIFY(QTest::qWaitForWindowExposed(w));
  QVERIFY(QMetaObject::invokeMethod(w,"refreshRows"));
  auto current=[&]{return jsProperty(w,"current").toVariant().toMap().value("id").toString();};
  auto step=[&](int delta){return QMetaObject::invokeMethod(w,"advance",Q_ARG(QVariant,QVariant(delta)),Q_ARG(QVariant,QVariant(false)));};
  QVERIFY(QMetaObject::invokeMethod(w,"start",Q_ARG(QVariant,catalog.tracks()[0])));const auto first=current();QVERIFY(!first.isEmpty());
  w->setProperty("shuffle",true);QVERIFY(step(1));const auto second=current();QVERIFY(second!=first);QVERIFY(step(1));const auto third=current();QVERIFY(third!=second);
  QVERIFY(step(-1));QCOMPARE(current(),second);QVERIFY(step(-1));QCOMPARE(current(),first);
  QVERIFY(step(-1));QCOMPARE(current(),first); // beginning never draws another random track
  QVERIFY(step(1));QCOMPARE(current(),second);QVERIFY(step(1));QCOMPARE(current(),third);
  QVERIFY(step(-1));QCOMPARE(current(),second);catalog.removeFromPlaylist({first});QVERIFY(step(-1));QCOMPARE(current(),second); // removed entry is skipped
  QCOMPARE(w->property("visualInterval").toInt(),15);w->setProperty("visualInterval",1);QCOMPARE(w->property("visualInterval").toInt(),10);w->setProperty("visualInterval",100);QCOMPARE(w->property("visualInterval").toInt(),60);
  auto *timer=w->findChild<QObject*>("visualPresetTimer");QVERIFY(timer);QCOMPARE(timer->property("interval").toInt(),60000);
  QVERIFY(QMetaObject::invokeMethod(w,"setMode",Q_ARG(QVariant,QVariant(2))));QTest::qWait(250);
  auto *combo=findItem(w->contentItem(),"visualPresetCombo");QVERIFY(combo);QVERIFY(combo->property("alwaysScroll").toBool());
  auto *popup=combo->property("popup").value<QObject*>();QVERIFY(popup);QVERIFY(QMetaObject::invokeMethod(popup,"open"));QTest::qWait(200);
  auto *scroll=popup->findChild<QQuickItem*>("comboScrollBar");QVERIFY(scroll);QVERIFY(scroll->isVisible());QVERIFY(scroll->property("active").toBool());QVERIFY(scroll->width()>=14);
  QVERIFY(QMetaObject::invokeMethod(w,"clearPlaylist"));QCOMPARE(w->property("historyCursor").toInt(),-1);QVERIFY(step(1));QVERIFY(current().isEmpty());
 }

 void presentationModesAndHistory(){
  AudioEngine audio(nullptr,true);Catalog catalog;DesktopServices desktop(true);desktop.write("recentHistory","[]");QQmlApplicationEngine engine;
  engine.rootContext()->setContextProperty("audioEngine",&audio);engine.rootContext()->setContextProperty("catalog",&catalog);engine.rootContext()->setContextProperty("desktop",&desktop);engine.load(QUrl("qrc:/qml/Main.qml"));QVERIFY(!engine.rootObjects().isEmpty());auto *w=qobject_cast<QQuickWindow*>(engine.rootObjects().first());QVERIFY(QTest::qWaitForWindowExposed(w));w->resize(1320,900);w->setProperty("reducedMotion",false);QTest::qWait(100);
  auto item=[&](const char *name){return findItem(w->contentItem(),name);};auto mode=[&](int n){return QMetaObject::invokeMethod(w,"setMode",Q_ARG(QVariant,QVariant(n)));};
  auto centered=[&](){auto *stack=item("playbackStack"),*host=item("modernPlaybackHost");QVERIFY(stack&&host);const auto y=stack->mapToScene(stack->boundingRect().center()).y(),cy=host->mapToScene(host->boundingRect().center()).y();QVERIFY2(qAbs(y-cy)<3,qPrintable(QString("Stack center %1 host %2").arg(y).arg(cy)));};
  centered();auto *nav=item("modernNavigation");QVERIFY(nav);QVERIFY(nav->mapToScene(QPointF()).y()>w->height()*.75);auto *shell=item("modernShell");QVERIFY(shell);
  w->setProperty("layoutMode",2);QVERIFY(mode(0));
  QTRY_VERIFY(!shell->property("split").toBool());centered();
  QVERIFY(QMetaObject::invokeMethod(w,"toggleFullscreen"));QTRY_COMPARE(w->visibility(),QWindow::FullScreen);
  QVERIFY(!shell->property("split").toBool());centered();
  w->showNormal();QTRY_COMPARE(w->visibility(),QWindow::Windowed);w->resize(1320,900);
  w->setProperty("layoutMode",0);QTRY_VERIFY(shell->property("split").toBool());
  QVERIFY(QMetaObject::invokeMethod(shell,"closePanels"));
  QVERIFY(QMetaObject::invokeMethod(shell,"showSection",Q_ARG(QVariant,QVariant(1))));auto *source=item("lyricsSourceButton"),*reload=item("reloadLyricsButton");QVERIFY(source&&reload);QCOMPARE(source->parentItem(),reload->parentItem());QVERIFY(qAbs(source->mapToScene(source->boundingRect().center()).y()-reload->mapToScene(reload->boundingRect().center()).y())<2);
  QVERIFY(QMetaObject::invokeMethod(shell,"showSection",Q_ARG(QVariant,QVariant(0))));w->setProperty("tab",1);const auto tracks=catalog.filteredTracks(1,"",0,true);QVERIFY(tracks.size()>=2);
  auto play=[&](int n){return QMetaObject::invokeMethod(w,"playTrack",Q_ARG(QVariant,tracks[n]),Q_ARG(QVariant,QVariant(false)),Q_ARG(QVariant,QVariant(false)));};
  for(int i=0;i<5;i++)QVERIFY(play(0));QCOMPARE(jsProperty(w,"recentHistory").property("length").toInt(),1);QStringList expected{tracks[0].toMap()["id"].toString()};
  for(int i=0;i<105;i++){const int n=i%2?0:1;QVERIFY(play(n));expected<<tracks[n].toMap()["id"].toString();if(expected.size()>100)expected.removeFirst();}
  auto history=jsProperty(w,"recentHistory");QCOMPARE(history.property("length").toInt(),100);for(int i=0;i<100;i++)QCOMPARE(history.property(i).property("id").toString(),expected[i]);
  desktop.flushSettings();DesktopServices observer(true);const auto persisted=QJsonDocument::fromJson(observer.read("recentHistory","").toString().toUtf8()).array();QCOMPARE(persisted.size(),100);QCOMPARE(persisted[0].toObject()["id"].toString(),expected.first());
  w->setProperty("tab",4);QTRY_COMPARE(jsProperty(w,"rows").property("length").toInt(),100);for(int i=0;i<100;i++){const auto row=jsProperty(w,"rows").property(i);QCOMPARE(row.property("id").toString(),expected[99-i]);QCOMPARE(row.property("historyKey").toInt(),history.property(99-i).property("historyKey").toInt());}
  auto *searchField=item("searchField");QVERIFY(searchField);searchField->setProperty("text",tracks[0].toMap()["title"].toString());QVERIFY(QMetaObject::invokeMethod(w,"refreshRows"));auto filtered=jsProperty(w,"rows");QVERIFY(filtered.property("length").toInt()>0);for(int i=1;i<filtered.property("length").toInt();++i)QVERIFY(filtered.property(i-1).property("historyKey").toInt()>filtered.property(i).property("historyKey").toInt());searchField->setProperty("text","");QVERIFY(QMetaObject::invokeMethod(w,"refreshRows"));
  auto *now=item("libraryTab0");QVERIFY(now);w->setProperty("nowPlayingPulse",5);QVERIFY(now->property("lit").toBool());QCOMPARE(now->opacity(),1.0);w->setProperty("nowPlayingPulse",4);QVERIFY(!now->property("lit").toBool());w->setProperty("nowPlayingPulse",0);
  w->setProperty("gameInfoMode",0);w->setProperty("gameOpenAction",1);QVERIFY(QMetaObject::invokeMethod(w,"enterGameMode"));QTRY_VERIFY(w->property("gameMode").toBool());const auto size=w->size();
  for(int panel=0;panel<3;panel++){w->setProperty("gameInfoMode",panel);QTest::qWait(80);QCOMPARE(w->size(),size);}
  auto *icon=item("gameThemeIcon");QVERIFY(icon);for(int theme=0;theme<5;theme++){w->setProperty("theme",theme);QTest::qWait(100);QCOMPARE(icon->property("status").toInt(),1);QVERIFY(icon->property("source").toUrl().toString().endsWith(w->property("identity").toString()));}
  w->setProperty("gameExpanded",true);QTest::qWait(300);auto *options=item("gameOptionsButton");QVERIFY(options);QTest::mouseClick(w,Qt::LeftButton,Qt::NoModifier,options->mapToScene(options->boundingRect().center()).toPoint());auto *menu=w->findChild<QObject*>("gameOptionsMenu");QVERIFY(menu);QTRY_VERIFY(presentedMenuVisible(menu));QVERIFY(closePresentedMenu(menu));auto *themesMenu=w->findChild<QObject*>("gameThemesMenu");QVERIFY(themesMenu);QCOMPARE(themesMenu->property("count").toInt(),jsProperty(w,"themeIds").property("length").toInt());auto jsMenu=engine.newQObject(themesMenu);auto *themeAction=jsMenu.property("itemAt").callWithInstance(jsMenu,{QJSValue(2)}).toQObject();QVERIFY(themeAction);QVERIFY(QMetaObject::invokeMethod(themeAction,"triggered"));QCOMPARE(w->property("theme").toInt(),jsProperty(w,"themeIds").property(2).toInt());auto *settings=w->findChild<QObject*>("gameSettingsAction");QVERIFY(settings);QVERIFY(QMetaObject::invokeMethod(settings,"triggered"));QTRY_VERIFY(!w->property("gameMode").toBool());auto *prefs=w->findChild<QQuickWindow*>("preferencesDialog");QVERIFY(prefs);QTRY_VERIFY(prefs->isVisible());prefs->close();desktop.hideTrayIcon();
 }

};
#if SONAR_ENABLE_PROJECTM && SONAR_PROJECTM_MODERN
int main(int argc,char **argv){
 QSurfaceFormat format;format.setVersion(3,3);format.setProfile(QSurfaceFormat::CoreProfile);format.setDepthBufferSize(24);format.setStencilBufferSize(8);format.setAlphaBufferSize(8);QSurfaceFormat::setDefaultFormat(format);
 QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
 QApplication app(argc,argv);app.setAttribute(Qt::AA_Use96Dpi,true);
 UiTest tests;return QTest::qExec(&tests,argc,argv);
}
#else
QTEST_MAIN(UiTest)
#endif
#include "UiTest.moc"

