// Focused suite: Waves (statistics) scroll stability during live updates.
//
// The Waves panel republishes its report summary every few seconds
// (StatisticsReport's 5 s timer -> ListeningStats::reportReady). Historically
// each republish assigned a brand-new JS array to the ListView model, which
// reset the view to the top and destroyed/recreated every delegate while the
// user was browsing. These scenarios drive the REAL qrc:/qml/StatisticsPanel.qml
// against a fake statistics source (no audio/database stack needed) and assert:
//  - the initial navigation position is still the top;
//  - live republishes (changed and identical payloads) preserve the scroll;
//  - a row prepended before the visible content shifts the anchor by exactly
//    one row so the same content stays visible;
//  - explicit user scrolling and section switching keep working.
#include <QtTest>
#include <QQmlEngine>
#include <QQmlContext>
#include <QQmlComponent>
#include <QQmlExpression>
#include <QJSValue>
#include <QQuickWindow>
#include <QQuickItem>
#include <QQuickStyle>
#include <cmath>
#include <memory>

// Mirrors the ListeningStats report seam used by StatisticsReport.qml
// (Q_INVOKABLE requestReport + reportReady(request, summary) signal).
class FakeStatsSource final : public QObject {
 Q_OBJECT
 Q_PROPERTY(QString error READ error CONSTANT)
public:
 explicit FakeStatsSource(const QVariantMap &initial=QVariantMap()):m_summary(initial){}
 QString error()const{return QString();}
 Q_INVOKABLE int requestReport(int days,int limit){
  Q_UNUSED(days);Q_UNUSED(limit);
  const int request=++m_request;
  const QVariantMap summary=m_summary;
  QMetaObject::invokeMethod(this,[this,request,summary]{emit reportReady(request,summary);},Qt::QueuedConnection);
  return request;
 }
 // Keeps the auto-completed report payload current (the 5 s timer republishes
 // whatever this holds); live-update scenarios assign through publish().
 void setSummary(const QVariantMap &summary){m_summary=summary;}
signals:
 void reportReady(int request,const QVariantMap &summary);
private:
 int m_request=0;
 QVariantMap m_summary;
};

// Minimal stand-in for the app-wide `desktop` context object; the Waves
// delegates only read desktop.fullSquircle.
class DesktopStub final : public QObject {
 Q_OBJECT
 Q_PROPERTY(bool fullSquircle READ fullSquircle CONSTANT)
public:
 bool fullSquircle()const{return false;}
};

static QVariantMap makeSummary(int count,int playsOffset=0){
 QVariantList artists;
 for(int i=0;i<count;++i){
  QVariantMap row;
  row.insert("artist",QString("Artist %1").arg(i,3,10,QChar('0')));
  row.insert("seconds",10000-i);
  row.insert("plays",i%7+1+playsOffset);
  artists.append(row);
 }
 QVariantMap summary;
 summary.insert("artists",artists);
 summary.insert("albums",QVariantList());
 summary.insert("tracks",QVariantList());
 summary.insert("seconds",count*100);
 summary.insert("plays",count);
 summary.insert("uniqueTracks",count);
 return summary;
}

static QQuickItem *findByName(QQuickItem *item,const QString &name){
 if(item->objectName()==name)return item;
 for(auto *child:item->childItems())if(auto *found=findByName(child,name))return found;
 return nullptr;
}

// Builds the real StatisticsPanel with a JS-object player facade and a stub
// `desktop` context object (the delegates only read desktop.fullSquircle).
struct PanelHarness {
 // Destruction order matters: engine/view must die before the objects they
 // reference through context properties.
 DesktopStub desktopStub;
 std::unique_ptr<FakeStatsSource> source;
 QQmlEngine engine;
 QQuickWindow window;
 QQuickItem *panel=nullptr;
 QQuickItem *list=nullptr;
 QObject *report=nullptr; // the inner StatisticsReport (pending+summary props)
 // Live republish exactly like ListeningStats::reportReady does on the QML
 // side: replace report.summary with a brand-new payload object.
 void publish(const QVariantMap &summary){
  source->setSummary(summary);
  report->setProperty("summary",QVariant::fromValue(summary));
 }
 bool setup(const QVariantMap &initial){
  engine.rootContext()->setContextProperty("desktop",&desktopStub);
  source=std::make_unique<FakeStatsSource>(initial);
  engine.rootContext()->setContextProperty("fakeSource",source.get());
  // QQmlEngine::evaluate would not see context properties; QQmlExpression
  // bound to the root context does.
  QQmlExpression expression(engine.rootContext(),nullptr,"(function(){return {"
   "tr:function(s){return s},artistText:function(s){return s},"
   "accent:'#adf400',surface:'#070e0a',base:'#101c13',goldTheme:false,"
   "secondaryText:'#aebca3',statisticsSource:fakeSource}})()");
  const QVariant evaluated=expression.evaluate();
  if(expression.hasError()){qWarning()<<"player evaluate failed:"<<expression.error().toString();return false;}
  // Qt versions can expose JS objects as QJSValue or plain QVariant (UiTest idiom).
  const QJSValue player=evaluated.metaType()==QMetaType::fromType<QJSValue>()
   ?evaluated.value<QJSValue>():engine.toScriptValue(evaluated);
  if(player.isError()||!player.isObject()){qWarning()<<"player object invalid";return false;}
  QQmlComponent component(&engine,QUrl("qrc:/qml/StatisticsPanel.qml"));
  if(!component.isReady()){qWarning()<<"component not ready:"<<component.errorString();return false;}
  panel=qobject_cast<QQuickItem*>(component.createWithInitialProperties({{"player",QVariant::fromValue(player)}}));
  if(!panel){qWarning()<<"panel create failed";return false;}
  // StatisticsReport is the only child carrying both `pending` and `summary`.
  for(auto *o:panel->findChildren<QObject*>())
   if(o->metaObject()->indexOfProperty("pending")>=0&&o->metaObject()->indexOfProperty("summary")>=0){report=o;break;}
  if(!report){qWarning()<<"StatisticsReport not found";return false;}
  window.resize(640,720);
  window.show();
  const bool exposed=QTest::qWaitForWindowExposed(&window);
  if(!exposed)qWarning()<<"window not exposed";
  panel->setParentItem(window.contentItem());
  panel->setWidth(window.width());
  panel->setHeight(window.height());
  return exposed;
 }
};

class WavesScrollTest final : public QObject {
 Q_OBJECT
private slots:

 void initTestCase(){
  // Must happen before any QML that imports Qt Quick Controls 2 is loaded.
  QQuickStyle::setStyle("Basic");
  QQuickWindow::setDefaultAlphaBuffer(true);
 }

 void initialNavigationStartsAtTop(){
  PanelHarness h;
  QVERIFY(h.setup(makeSummary(30)));
  h.panel->setVisible(true);
  h.list=findByName(h.panel,"wavesList");
  QVERIFY(h.list);
  QTRY_COMPARE(h.list->property("count").toInt(),30);
  QTest::qWait(100);
  QCOMPARE(h.list->property("contentY").toDouble(),0.0);
 }

 void scrollStableDuringLiveUpdates(){
  PanelHarness h;
  QVERIFY(h.setup(makeSummary(30)));
  h.panel->setVisible(true);
  h.list=findByName(h.panel,"wavesList");
  QVERIFY(h.list);
  QTRY_COMPARE(h.list->property("count").toInt(),30);
  QTest::qWait(100);
  const double rowStride=73.0; // delegate height 68 + spacing 5
  // User scrolls to row 5 (an explicit, ordinary scroll action).
  h.list->setProperty("contentY",5*rowStride);
  QTest::qWait(50);
  QCOMPARE(h.list->property("contentY").toDouble(),5*rowStride);
  // Live republish with changed play counts: the view must not move.
  h.publish(makeSummary(30,99));
  QTest::qWait(300);
  QVERIFY(std::abs(h.list->property("contentY").toDouble()-5*rowStride)<2);
  // A new leader is prepended before the visible content: the same content
  // must stay visible, i.e. the scroll shifts by exactly one row.
  QVariantMap updated=makeSummary(30);
  QVariantList artists=updated.value("artists").toList();
  QVariantMap leader;
  leader.insert("artist","Artist NEW");
  leader.insert("seconds",99999);
  leader.insert("plays",42);
  artists.prepend(leader);
  updated.insert("artists",artists);
  h.publish(updated);
  QTest::qWait(300);
  QVERIFY(std::abs(h.list->property("contentY").toDouble()-6*rowStride)<2);
  // Identical republish: the scroll must not move at all.
  const double before=h.list->property("contentY").toDouble();
  h.publish(updated);
  QTest::qWait(300);
  QCOMPARE(h.list->property("contentY").toDouble(),before);
  // Explicit user actions still work: a manual scroll sticks across updates.
  h.list->setProperty("contentY",2*rowStride);
  h.publish(updated);
  QTest::qWait(300);
  QVERIFY(std::abs(h.list->property("contentY").toDouble()-2*rowStride)<2);
 }

 void wheelScrollingAndSectionSwitchKeepWorking(){
  PanelHarness h;
  QVERIFY(h.setup(makeSummary(30)));
  h.panel->setVisible(true);
  h.list=findByName(h.panel,"wavesList");
  QVERIFY(h.list);
  QTRY_COMPARE(h.list->property("count").toInt(),30);
  QTest::qWait(100);
  // Real wheel events scroll the list normally.
  QTest::wheelEvent(&h.window,QPointF(320,400),QPoint(0,-360));
  QTest::qWait(400);
  QVERIFY(h.list->property("contentY").toDouble()>0);
  // Switching section is a user action: the list changes and starts at top.
  h.panel->setProperty("section",1);
  QTest::qWait(100);
  QCOMPARE(h.list->property("count").toInt(),0);
  QCOMPARE(h.list->property("contentY").toDouble(),0.0);
  h.panel->setProperty("section",0);
  QTest::qWait(100);
  QTRY_COMPARE(h.list->property("count").toInt(),30);
  QCOMPARE(h.list->property("contentY").toDouble(),0.0);
 }
};

QTEST_MAIN(WavesScrollTest)
#include "WavesScrollTest.moc"