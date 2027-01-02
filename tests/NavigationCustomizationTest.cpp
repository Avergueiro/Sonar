// Navigation-customization behaviour test (customizable bottom navigation).
//
// Contract under test:
//  - Tracks (modernNav1), Artists (modernNav7) and Settings (modernNav5) are
//    mandatory: always visible, never configurable.
//  - Playlists (modernNav9), Lyrics (modernNav2), Waves (modernNav4),
//    Equalizer (modernNav10) and Visualizer (modernNav11) are optional: visible by default, individually toggleable
//    through the persisted navigation*Enabled settings, hidden without
//    placeholders, and evenly redistributed.
//  - Hiding the selected optional destination falls back safely to Tracks.
//  - Preferences survive a restart (flushed settings are read back by a new
//    engine on the same isolated profile).
//  - Equalizer/Visualizer nav buttons still work after moving out of the
//    three-dot menu (playerUtilities is removed).
//  - Nav destination changes animate at runtime: the ListView model is an
//    incrementally synced ListModel, so add/remove/move transitions fire on
//    every toggle; the Equalizer and Visualizer icons each play a short
//    click-triggered microanimation (no ambient animation, no audio).
//
// Same harness pattern as NavigationRootTest: real qrc:/qml/Main.qml +
// real Catalog (empty library - navigation state is the contract, not
// content) + silent AudioEngine + isolated profile settings. The isolated
// profile is shared by the whole run, so slots that depend on flag state
// start from resetNavFlags().
#include <QtTest>
#include <QTemporaryDir>
#include <QSettings>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QQuickStyle>
#include <QQuickItem>
#include <QJSValue>
#include <algorithm>
#include <functional>
#include <QVector>
#include <QPair>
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

class NavigationCustomizationTest : public QObject {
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
 bool launch(Harness &h,int layoutMode){
  if(!h.library.isValid())return false;
  h.db=h.library.filePath("library.sqlite");
  h.catalog=new Catalog(nullptr,false,h.db);
  h.audio=new AudioEngine(nullptr,true);
  // Window-geometry persistence shares this profile like the nav flags do:
  // clear the saved placement (before DesktopServices caches the INI) so
  // every slot starts from the declared default size; the resize below is
  // the slot's intended geometry.
  {QSettings geo(QSettings::IniFormat,QSettings::UserScope,"SonarModern","SonarModern");geo.setFallbacksEnabled(false);geo.remove("interface/windowGeometry");geo.sync();}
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
 void showSection(Harness &h,int page){QVERIFY(QMetaObject::invokeMethod(h.shell,"showSection",Q_ARG(QVariant,QVariant(page))));}
 int navLength(Harness &h){return jsProperty(h.shell,"navModel").property("length").toInt();}
 QQuickItem *navItem(Harness &h,const QString &name){return findItemTree(h.window->contentItem(),name);}
 QStringList optionalKeys(){
  return {QStringLiteral("navigationPlaylistsEnabled"),QStringLiteral("navigationLyricsEnabled"),
          QStringLiteral("navigationWavesEnabled"),QStringLiteral("navigationEqualizerEnabled"),
          QStringLiteral("navigationVisualizerEnabled")};
 }
 // Row adaptation: exactly `expected` delegate columns, visible, ordered left
 // to right, no overlap and no empty placeholder. The Repeater itself is an
 // invisible Item child of the RowLayout and is excluded from the count.
 void checkNavRow(Harness &h,int expected){
  QTest::qWait(500); // let add/remove/move transitions settle before geometry checks
  auto *nav=navItem(h,"modernNavigation");QVERIFY(nav);
  // The nav row is a ListView: collect destination buttons (objectName
  // modernNav<id>) anywhere below it and verify their scene-space geometry.
  QVector<QPair<double,QString>> placed;
  std::function<void(QQuickItem*)> collect=[&](QQuickItem *item){
   const auto on=item->objectName();
   if(on.startsWith(QLatin1String("modernNav"))&&on!=QStringLiteral("modernNavigation"))
    placed<<qMakePair(item->mapToScene(QPointF(0,0)).x(),on);
   for(auto *child:item->childItems())collect(child);
  };
  collect(nav);
  std::sort(placed.begin(),placed.end());
  if(int(placed.size())!=expected){
   QString info;
   for(const auto &pair:placed)info+=pair.second+QStringLiteral(", ");
   QFAIL(qPrintable(QString("navLength=%1 buttons=%2 [%3]").arg(navLength(h)).arg(int(placed.size())).arg(info)));
  }
  double prevRight=-1;
  for(const auto &pair:placed){
   auto *button=findItemTree(nav,pair.second.toUtf8().constData());QVERIFY(button);
   QVERIFY(button->isVisible());
   QVERIFY2(button->width()>0,qPrintable(QString("button width %1").arg(button->width())));
   QVERIFY2(pair.first>=prevRight-0.5,qPrintable(QString("overlap at x=%1 prevRight=%2").arg(pair.first).arg(prevRight)));
   prevRight=pair.first+button->width();
  }
 }
 // The isolated profile is shared by the whole run: slots that depend on the
 // flag state start from all-optional-enabled so previous toggles cannot
 // leak into them.
 void resetNavFlags(Harness &h){
  for(const auto &key:optionalKeys())h.window->setProperty(key.toUtf8().constData(),true);
  QTRY_COMPARE_WITH_TIMEOUT(navLength(h),8,2000);
  for(const char *name:{"modernNav9","modernNav2","modernNav4","modernNav10","modernNav11"})
   QTRY_VERIFY_WITH_TIMEOUT(navItem(h,name)!=nullptr,2000);
 }
 // --- tests -------------------------------------------------------------------
 // Fresh profile: every optional destination is visible by default, the
 // mandatory ones are present, and the three-dot menu no longer exists.
 // Runs first, before any slot has written navigation settings.
 void defaultsShowAllDestinations(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  for(const auto &key:optionalKeys())QCOMPARE(h.window->property(key.toUtf8().constData()).toBool(),true);
  QTRY_COMPARE_WITH_TIMEOUT(navLength(h),8,2000);
  for(const char *name:{"modernNav1","modernNav7","modernNav9","modernNav2","modernNav4","modernNav10","modernNav11","modernNav5"}){
   auto *item=navItem(h,name);
   QVERIFY2(item,qPrintable(name));
   QVERIFY2(item->isVisible(),qPrintable(name));
  }
  QVERIFY(!navItem(h,"playerUtilities"));
  QVERIFY(!navItem(h,"modernNav12")); // Game Mode left the navigation bar.
  QVERIFY(!h.window->property("navigationGameModeEnabled").isValid()); // setting removed
  checkNavRow(h,8);
  stopApp(h);
 }
 // Mandatory destinations survive with every optional destination hidden, and
 // the row redistributes evenly without placeholders.
 void mandatoryStayVisibleWithAllOptionalHidden(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  for(const auto &key:optionalKeys())h.window->setProperty(key.toUtf8().constData(),false);
  QTRY_COMPARE_WITH_TIMEOUT(navLength(h),3,2000);
  for(const char *name:{"modernNav1","modernNav7","modernNav5"})QVERIFY(navItem(h,name));
  for(const char *name:{"modernNav9","modernNav2","modernNav4","modernNav10","modernNav11"})
   QTRY_VERIFY_WITH_TIMEOUT(!navItem(h,name),2000);
  checkNavRow(h,3);
  stopApp(h);
 }
 // Independent toggling, driven through the real Settings checkbox
 // (Appearance section): the navigation previews the change immediately and
 // unrelated destinations stay untouched.
 void independentToggleAndSettingsPreview(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  resetNavFlags(h);
  QVERIFY(QMetaObject::invokeMethod(h.window,"openModernPreferences"));
  auto *prefs=h.window->findChild<QQuickWindow*>("preferencesDialog");QVERIFY(prefs);
  prefs->setProperty("section",1);
  QVERIFY(QTest::qWaitForWindowExposed(prefs));
  auto *toggle=h.window->findChild<QObject*>("navigationPlaylistsToggle");QVERIFY(toggle);
  auto *toggleItem=qobject_cast<QQuickItem*>(toggle);QVERIFY(toggleItem);
  QTRY_VERIFY_WITH_TIMEOUT(toggleItem->isVisible(),2000);
  QTest::qWait(120); // dialog layout settles before synthetic clicks
  const auto clickToggle=[&]{
   QTest::mouseClick(prefs,Qt::LeftButton,Qt::NoModifier,toggleItem->mapToScene(toggleItem->boundingRect().center()).toPoint());
  };
  clickToggle();
  QCOMPARE(h.window->property("navigationPlaylistsEnabled").toBool(),false);
  QTRY_COMPARE_WITH_TIMEOUT(navLength(h),7,2000);
  QTRY_VERIFY_WITH_TIMEOUT(!navItem(h,"modernNav9"),2000);
  QVERIFY(navItem(h,"modernNav2")); // Lyrics untouched: independent toggling.
  clickToggle();
  QCOMPARE(h.window->property("navigationPlaylistsEnabled").toBool(),true);
  QTRY_COMPARE_WITH_TIMEOUT(navLength(h),8,2000);
  QTRY_VERIFY_WITH_TIMEOUT(navItem(h,"modernNav9")!=nullptr,2000);
  stopApp(h);
 }
 // Preferences persist across a restart: a flushed setting is read back by a
 // brand-new engine on the same isolated profile.
 void persistenceAcrossRestart(){
  {
   Harness h;QVERIFY(launch(h,0));
   QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
   resetNavFlags(h);
   h.window->setProperty("navigationLyricsEnabled",false);
   QTest::qWait(400); // threaded settings writer debounce window
   h.desktop->flushSettings();
   DesktopServices observer(true);
   QCOMPARE(observer.read("navigationLyricsEnabled",true).toBool(),false);
   stopApp(h);
  }
  {
   Harness h;QVERIFY(launch(h,0));
   QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
   QCOMPARE(h.window->property("navigationLyricsEnabled").toBool(),false);
   QTRY_COMPARE_WITH_TIMEOUT(navLength(h),7,2000);
   QTRY_VERIFY_WITH_TIMEOUT(!navItem(h,"modernNav2"),2000);
   QVERIFY(navItem(h,"modernNav9")); // the untouched flag stays enabled
   stopApp(h);
  }
 }
 // Hiding the selected optional destination navigates safely to Tracks;
 // re-enabling makes the destination immediately accessible again.
 void disablingSelectedDestinationFallsBackToTracks(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  resetNavFlags(h);
  showSection(h,1); // Lyrics
  QTRY_COMPARE_WITH_TIMEOUT(h.shell->property("page").toInt(),1,2000);
  h.window->setProperty("navigationLyricsEnabled",false);
  QTRY_COMPARE_WITH_TIMEOUT(h.shell->property("page").toInt(),0,2000);
  showSection(h,4); // Visualizer
  QTRY_COMPARE_WITH_TIMEOUT(h.shell->property("page").toInt(),4,2000);
  h.window->setProperty("navigationVisualizerEnabled",false);
  QTRY_COMPARE_WITH_TIMEOUT(h.shell->property("page").toInt(),0,2000);
  h.window->setProperty("navigationLyricsEnabled",true);
  QTRY_VERIFY_WITH_TIMEOUT(navItem(h,"modernNav2")!=nullptr,2000);
  showSection(h,1);
  QTRY_COMPARE_WITH_TIMEOUT(h.shell->property("page").toInt(),1,2000);
  stopApp(h);
 }
 // Moved controls: the Equalizer/Visualizer nav buttons route to their pages,
 // Game Mode left the bar but enter/exit still work, and the three-dot menu is
 // gone from the title area.
 void movedControlsStillWork(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  resetNavFlags(h);
  QVERIFY(!navItem(h,"playerUtilities"));
  auto clickNav=[&](const QString &name)->bool{
   auto *button=navItem(h,name);
   if(!button){qWarning()<<"clickNav:"<<name<<"missing";return false;}
   // Harness precedent (NavigationRootTest): drive controls through
   // invokeMethod. QQuickAbstractButton::click() is Q_INVOKABLE and fires
   // the button's own clicked signal synchronously, so the nav onClicked
   // routing under test is still exercised end to end. QVERIFY cannot be
   // used here: it expands to `return;`, illegal in a bool-returning lambda.
   if(!QMetaObject::invokeMethod(button,"click")){qWarning()<<"clickNav:"<<name<<"click rejected";return false;}
   return true;
  };
  QVERIFY(clickNav("modernNav10")); // Equalizer
  QTRY_COMPARE_WITH_TIMEOUT(h.shell->property("page").toInt(),2,2000);
  QVERIFY(clickNav("modernNav11")); // Visualizer
  QTRY_COMPARE_WITH_TIMEOUT(h.shell->property("page").toInt(),4,2000);
  QVERIFY(!navItem(h,"modernNav12")); // removed from the bar
  QVERIFY(QMetaObject::invokeMethod(h.window,"enterGameMode")); // implementation preserved
  QTRY_VERIFY_WITH_TIMEOUT(h.window->property("gameMode").toBool(),3000);
  QVERIFY(QMetaObject::invokeMethod(h.window,"exitGameMode"));
  QTRY_VERIFY_WITH_TIMEOUT(!h.window->property("gameMode").toBool(),3000);
  stopApp(h);
 }
 // Nav destination changes must animate at runtime, not merely exist in the
 // source: probe the live scene while the transitions run. Hiding a
 // destination fades its delegate out and slides the remaining ones into
 // place; showing it again fades it in without sliding from x=0.
 void navTransitionsRunAtRuntime(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  resetNavFlags(h);
  QTest::qWait(600); // a previous slot may have left a flag off: the startup re-enable animates, so settle before measuring geometry
  auto *settings=navItem(h,"modernNav5");QVERIFY(settings);
  const auto sceneX=[&](QQuickItem *item){return item->mapToScene(QPointF(0,0)).x();};
  const double settingsXBefore=sceneX(settings);
  h.window->setProperty("navigationWavesEnabled",false);
  QTest::qWait(40);
  const double settingsX40=sceneX(settings);
  QTest::qWait(40); // 80ms: mid remove-transition (170ms)
  auto *waves=navItem(h,"modernNav4");
  const double wavesOpacity=waves&&waves->parent()?qobject_cast<QQuickItem*>(waves->parent())->opacity():-1.0;
  QVERIFY2(waves&&wavesOpacity<0.99,qPrintable(QString("remove transition not running (opacity=%1)").arg(wavesOpacity)));
  const double settingsX80=sceneX(settings);
  QVERIFY2(qAbs(settingsX80-settingsX40)>0.5,qPrintable(QString("no slide animation on removal: x40=%1 x80=%2").arg(settingsX40).arg(settingsX80)));
  QTRY_VERIFY_WITH_TIMEOUT(!navItem(h,"modernNav4"),2000);
  QTest::qWait(500); // let removals and slides settle
  const double settingsXAfter=sceneX(settings);
  QVERIFY2(qAbs(settingsXAfter-settingsXBefore)>0.5,qPrintable("Settings did not move after removal"));
  h.window->setProperty("navigationWavesEnabled",true);
  QTest::qWait(40);
  auto *added=navItem(h,"modernNav4");
  const double addedOpacity=added&&added->parent()?qobject_cast<QQuickItem*>(added->parent())->opacity():-1.0;
  QVERIFY2(added&&addedOpacity<0.99,qPrintable(QString("add transition not running (opacity=%1)").arg(addedOpacity)));
  auto *addedDelegate=qobject_cast<QQuickItem*>(added->parent());QVERIFY(addedDelegate);
  const double addedX40=addedDelegate->x(); // layout x: immune to the delegate scale animation
  const double settingsX40b=sceneX(settings);
  QTest::qWait(40); // 80ms: mid add-transition (240ms)
  QVERIFY2(qAbs(sceneX(settings)-settingsX40b)>0.5,qPrintable("no slide animation on insertion"));
  QTRY_COMPARE_WITH_TIMEOUT(navLength(h),8,2000);
  QTest::qWait(500); // let insertions and slides settle
  QVERIFY2(qAbs(addedDelegate->x()-addedX40)<1.0,qPrintable("added delegate must not slide from x=0"));
  QVERIFY2(qAbs(sceneX(settings)-settingsXBefore)<1.0,qPrintable("row did not return to its original geometry"));
  stopApp(h);
 }
 // Icon microanimations: short click feedback (not an active-page
 // indicator). Every click plays the symbol travel once and settles back
 // at the rest positions with nothing left running; repeat clicks
 // re-trigger it; icon-motion preferences keep it static. No audio is
 // involved. The Equalizer (modernNav10, page 2) and the Visualizer
 // (modernNav11, page 4) share the same contract.
 void checkIconMicroAnimation(Harness &h,const char *objectName,int expectedPage){
  auto *button=navItem(h,objectName);QVERIFY(button);
  std::function<QQuickItem*(QQuickItem*)> findCanvas=[&](QQuickItem *item)->QQuickItem*{
   if(item->objectName()==QLatin1String("buttonSymbol"))return item;
   for(auto *child:item->childItems()){if(auto *found=findCanvas(child))return found;}
   return nullptr;
  };
  auto *canvas=findCanvas(button);QVERIFY(canvas);
  const auto moving=[&]{const double p=canvas->property("progress").toDouble();return p>0.001&&p<0.999;};
  const auto tag=[&]{return QString::fromLatin1(objectName);};
  QVERIFY2(!button->property("symbolAnimating").toBool(),qPrintable(tag()+" must start static"));
  QVERIFY2(canvas->property("progress").toDouble()<=0.001,qPrintable(tag()+" symbol must start at rest"));
  QVERIFY(QMetaObject::invokeMethod(button,"click"));
  QTRY_COMPARE_WITH_TIMEOUT(h.shell->property("page").toInt(),expectedPage,2000);
  QTRY_VERIFY_WITH_TIMEOUT(moving(),1000); // symbol travels while the click feedback runs
  QTRY_VERIFY_WITH_TIMEOUT(!button->property("symbolAnimating").toBool(),2000); // settles, nothing left running
  QVERIFY(QMetaObject::invokeMethod(button,"click")); // already selected: still triggers
  QTRY_VERIFY_WITH_TIMEOUT(moving(),1000);
  QTRY_VERIFY_WITH_TIMEOUT(!button->property("symbolAnimating").toBool(),2000);
  QVERIFY(QMetaObject::invokeMethod(button,"click")); // third consecutive click
  QTRY_VERIFY_WITH_TIMEOUT(moving(),1000);
  QTRY_VERIFY_WITH_TIMEOUT(!button->property("symbolAnimating").toBool(),2000);
  button->setProperty("symbolMotionEnabled",false); // motion disabled: stay static
  QVERIFY(QMetaObject::invokeMethod(button,"click"));
  QTest::qWait(150);
  QVERIFY2(!button->property("symbolAnimating").toBool(),qPrintable(tag()+" must not animate with motion disabled"));
  QVERIFY2(canvas->property("progress").toDouble()<=0.001,qPrintable(tag()+" must remain at rest with motion disabled"));
 }
 void equalizerClickMicroAnimation(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  resetNavFlags(h);
  checkIconMicroAnimation(h,"modernNav10",2);
  stopApp(h);
 }
 void visualizerClickMicroAnimation(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  resetNavFlags(h);
  checkIconMicroAnimation(h,"modernNav11",4);
  stopApp(h);
 }
 // The unified player menu (right-click anywhere in the player) exposes
 // Temas, a Visualizer submenu (Effects: Auto, one checkable entry per
 // projectM preset via Instantiator+insertItem, "Adicionar efeitos…";
 // Lyrics: off/partial/full), Configurações (the Modo Jogo (L) entry is
 // temporarily hidden but kept wired). "Sair do
 // Sonar" was intentionally removed from this menu (the tray keeps it).
 // Lyrics defaults while no slot was picked in Settings: partial at
 // bottom-center (slot 7), full at mid-left (slot 3).
 void visualizerSubmenuListsPresetsAndLyrics(){
  Harness h;QVERIFY(launch(h,0));
  QTRY_VERIFY_WITH_TIMEOUT(h.shell->property("split").toBool(),5000);
  resetNavFlags(h);
  // The effect catalog is seeded at startup (desktop.visualPresetNames), so
  // the list is available even before the projectM loader ever activates.
  QVERIFY(jsProperty(h.window,"visualPresetNamesCache").property("length").toInt()>0);
  showSection(h,4); // Visualizer page: activates the projectM loader
  QTRY_COMPARE_WITH_TIMEOUT(h.shell->property("page").toInt(),4,2000);
  auto *visualizerMenu=h.window->findChild<QObject*>("contextVisualizerMenu");QVERIFY(visualizerMenu);
  auto *effectsMenu=h.window->findChild<QObject*>("contextEffectsMenu");QVERIFY(effectsMenu);
  auto *lyricsMenu=h.window->findChild<QObject*>("contextLyricsMenu");QVERIFY(lyricsMenu);
  QJSEngine *engine=qjsEngine(effectsMenu);QVERIFY(engine);
  const auto itemNames=[engine](QObject *menu)->std::function<QString(int)>{
   const auto jsMenu=engine->newQObject(menu);
   const auto itemAt=jsMenu.property("itemAt");
   return [jsMenu,itemAt](int index)->QString{
    const auto value=itemAt.callWithInstance(jsMenu,{QJSValue(index)});
    const auto *item=value.toQObject();
    return item?item->property("objectName").toString():QString();
   };
  };
  const auto view=jsProperty(h.window,"activeVisualizationView");
  const int presets=view.isObject()?view.property("presetNames").property("length").toInt():0;
  QTRY_COMPARE_WITH_TIMEOUT(effectsMenu->property("count").toInt(),4+presets,2000);
  const auto effectsName=itemNames(effectsMenu);
  QCOMPARE(effectsName(0),QStringLiteral("autoVisualPresetItem")); // Auto is first
  QVERIFY2(effectsName(1).isEmpty(),"separator expected at index 1");
  for(int i=0;i<presets;i++)QCOMPARE(effectsName(2+i),QStringLiteral("visualPresetChoice%1").arg(i));
  QVERIFY2(effectsName(2+presets).isEmpty(),"separator expected before Adicionar");
  QCOMPARE(effectsName(3+presets),QStringLiteral("addVisualPresetsItem"));
  if(presets>1){
   h.window->setProperty("visualPreset",1);
   h.window->setProperty("autoVisualPreset",true);
   h.window->setProperty("visualizationMode",0);
   const auto jsEffects=engine->newQObject(effectsMenu);
   const auto itemAt=jsEffects.property("itemAt");
   const auto value=itemAt.callWithInstance(jsEffects,{QJSValue(2)});
   auto *choice=value.toQObject();QVERIFY(choice);
   QVERIFY(QMetaObject::invokeMethod(choice,"triggered"));
   QCOMPARE(h.window->property("autoVisualPreset").toBool(),false); // pinned
   QCOMPARE(h.window->property("visualPreset").toInt(),0);
   QCOMPARE(h.window->property("visualizationMode").toInt(),1); // effect picks the renderer
  }
  // Lyrics submenu: off / partial (3 lines) / full, with the subtitle
  // defaults (partial bottom-center, full mid-left) while the user has
  // not picked a slot in Settings.
  const auto lyricsName=itemNames(lyricsMenu);
  QCOMPARE(lyricsName(0),QStringLiteral("visualLyricsOffItem"));
  QCOMPARE(lyricsName(1),QStringLiteral("visualLyricsPartialItem"));
  QCOMPARE(lyricsName(2),QStringLiteral("visualLyricsFullItem"));
  auto *fullItem=h.window->findChild<QObject*>("visualLyricsFullItem");QVERIFY(fullItem);
  QVERIFY(QMetaObject::invokeMethod(fullItem,"triggered"));
  QCOMPARE(h.window->property("visualLyricsMode").toInt(),2);
  QCOMPARE(h.window->property("visualLyricsPosition").toInt(),3); // mid-left default
  auto *partialItem=h.window->findChild<QObject*>("visualLyricsPartialItem");QVERIFY(partialItem);
  QVERIFY(QMetaObject::invokeMethod(partialItem,"triggered"));
  QCOMPARE(h.window->property("visualLyricsMode").toInt(),1);
  QCOMPARE(h.window->property("visualLyricsPosition").toInt(),7); // bottom-center default
  // Unified routing: right-click over the visualizer opens the same menu.
  auto *viewport=findItemTree(h.window->contentItem(),"visualizationViewport");QVERIFY(viewport);
  auto *genericMenu=h.window->findChild<QObject*>("playerContextMenu");QVERIFY(genericMenu);
  QTest::mouseClick(h.window,Qt::RightButton,Qt::NoModifier,viewport->mapToScene(QPointF(viewport->width()/2,viewport->height()/2)).toPoint());
  QTRY_VERIFY_WITH_TIMEOUT(genericMenu->property("visible").toBool(),2000);
  QVERIFY(QMetaObject::invokeMethod(genericMenu,"close"));
  // Left-click over the visualizer advances to the next effect in the fixed
  // catalog order while keeping the current auto/manual mode.
  if(presets>1){
   h.window->setProperty("autoVisualPreset",false);
   h.window->setProperty("visualPreset",0);
   QTest::mouseClick(h.window,Qt::LeftButton,Qt::NoModifier,viewport->mapToScene(QPointF(viewport->width()/2,viewport->height()/2)).toPoint());
   QTRY_COMPARE_WITH_TIMEOUT(h.window->property("visualPreset").toInt(),1,2000);
   QCOMPARE(h.window->property("autoVisualPreset").toBool(),false); // mode kept
  }
  // Keep the shared isolated profile neutral for the following slots.
  h.window->setProperty("autoVisualPreset",true);
  h.window->setProperty("visualPreset",0);
  h.window->setProperty("visualLyricsPositionUserSet",false);
  h.window->setProperty("visualLyricsPosition",7);
  h.window->setProperty("visualLyricsMode",0);
  stopApp(h);
 }
};

QTEST_MAIN(NavigationCustomizationTest)
#include "NavigationCustomizationTest.moc"
