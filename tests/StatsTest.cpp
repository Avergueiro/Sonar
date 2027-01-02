#include <QtTest>
#include <QTemporaryDir>
#include <QDateTime>
#include <QFile>
#include <QDir>
#include "ListeningStats.h"
class StatsTest:public QObject {
 Q_OBJECT
private slots:
 void incompleteSessionsStayOutOfEveryAggregate(){
  QTemporaryDir dir;const auto path=dir.filePath("filtered.sqlite");const auto utc=QDateTime::currentMSecsSinceEpoch();
  {
   ListeningStats stats;stats.setDatabasePath(path);stats.setEnabled(true);
   auto play=[&](const QString &id,const QString &artist,int heard){stats.begin({{"id",id},{"title",id},{"artist",artist},{"album",id+" album"},{"seconds",30}});stats.observe(0,utc,0,true,30);for(int i=1;i<=heard;++i)stats.observe(i*1000,utc+i*1000,i,true,30);stats.finish();};
   play("Skipped","Skipped artist",4);auto empty=stats.report(7);QCOMPARE(empty["plays"].toInt(),0);QCOMPARE(empty["seconds"].toDouble(),0.0);QVERIFY(empty["tracks"].toList().isEmpty());
   play("Counted","Counted artist",10);play("Counted","Counted artist",3);
   auto data=stats.report(7);QCOMPARE(data["plays"].toInt(),1);QCOMPARE(data["seconds"].toDouble(),10.0);QCOMPARE(data["uniqueTracks"].toInt(),1);
   for(const auto &kind:{"tracks","artists","albums"}){const auto rows=data[kind].toList();QCOMPARE(rows.size(),1);QCOMPARE(rows[0].toMap()["plays"].toInt(),1);QCOMPARE(rows[0].toMap()["seconds"].toDouble(),10.0);}
  }
  ListeningStats reopened;reopened.setDatabasePath(path);reopened.setEnabled(true);QCOMPARE(reopened.report(7)["seconds"].toDouble(),10.0);QCOMPARE(reopened.report(7)["tracks"].toList().size(),1);
 }
 void countsOnlyActualPlayback(){
  QTemporaryDir dir;const auto path=dir.filePath("stats.sqlite");const qint64 utc=QDateTime::currentMSecsSinceEpoch();
  {ListeningStats stats;stats.setDatabasePath(path);stats.setEnabled(true);stats.begin({{"id","one"},{"title","Song"},{"artist","Artist"},{"album","Album"},{"seconds",30}});
   stats.observe(0,utc,0,true,30);for(int i=1;i<=9;++i)stats.observe(i*1000,utc+i*1000,i,true,30);
   auto data=stats.report(7);QCOMPARE(data["plays"].toInt(),0);QCOMPARE(data["seconds"].toDouble(),0.0);QVERIFY(data["tracks"].toList().isEmpty());QVERIFY(data["artists"].toList().isEmpty());QVERIFY(data["albums"].toList().isEmpty());
   stats.observe(10000,utc+10000,10,true,30);QCOMPARE(stats.report(7)["plays"].toInt(),1);
   stats.observe(11000,utc+11000,25,true,30); // seek does not manufacture 15 seconds
   stats.observe(12000,utc+12000,26,false,30); // final played second before pause
   stats.observe(22000,utc+22000,26,false,30);stats.observe(23000,utc+23000,26,true,30);stats.observe(24000,utc+24000,27,true,30);
   data=stats.report(7);QCOMPARE(data["seconds"].toDouble(),12.0);QCOMPARE(data["plays"].toInt(),1);stats.finish();
   stats.begin({{"id","one"},{"title","Song"},{"artist","Artist"},{"album","Album"},{"seconds",30}});stats.observe(0,utc,0,true,30);for(int i=1;i<=10;++i)stats.observe(i*1000,utc+i*1000,i,true,30);QCOMPARE(stats.report(7)["plays"].toInt(),2);
  }
  {ListeningStats stats;stats.setDatabasePath(path);stats.setEnabled(true);auto data=stats.report(7);QCOMPARE(data["plays"].toInt(),2);QCOMPARE(data["uniqueTracks"].toInt(),1);QCOMPARE(data["seconds"].toDouble(),22.0);QCOMPARE(data["artists"].toList().size(),1);QCOMPARE(data["albums"].toList().size(),1);}
 }
 void failedWritesRemainOwnedUntilRecovery(){
  QTemporaryDir dir;const auto blocker=dir.filePath("blocked");{QFile file(blocker);QVERIFY(file.open(QIODevice::WriteOnly));file.write("keep");}
  const auto path=blocker+"/stats.sqlite";const auto utc=QDateTime::currentMSecsSinceEpoch();
  {ListeningStats stats;stats.setDatabasePath(path);stats.setEnabled(true);stats.begin({{"id","recover"},{"seconds",3}});stats.observe(0,utc,0,true,3);stats.observe(1000,utc+1000,1,true,3);stats.finish();QTRY_VERIFY(!stats.error().isEmpty());
   QVERIFY(QFile::remove(blocker));QVERIFY(QDir().mkpath(blocker));QCOMPARE(stats.report(7)["plays"].toInt(),1);QTRY_VERIFY(stats.error().isEmpty());}
  ListeningStats reopened;reopened.setDatabasePath(path);reopened.setEnabled(true);QCOMPARE(reopened.report(7)["seconds"].toDouble(),1.0);
 }
 void shutdownDrainsPendingSessions(){
  QTemporaryDir dir;const auto path=dir.filePath("queued.sqlite");const auto utc=QDateTime::currentMSecsSinceEpoch();
  {ListeningStats stats;stats.setDatabasePath(path);stats.setEnabled(true);for(int i=0;i<16;++i){stats.begin({{"id",QString::number(i)},{"seconds",3}});stats.observe(0,utc,0,true,3);stats.observe(1000,utc+1000,1,true,3);stats.finish();}}
  ListeningStats reopened;reopened.setDatabasePath(path);reopened.setEnabled(true);QCOMPARE(reopened.report(7)["plays"].toInt(),16);
 }
 void rollingPeriods(){
  QTemporaryDir dir;ListeningStats stats;stats.setDatabasePath(dir.filePath("stats.sqlite"));stats.setEnabled(true);const auto utc=QDateTime::currentMSecsSinceEpoch()-qint64(40)*86400000;
  stats.begin({{"id","old"},{"title","Old"},{"artist","Old artist"},{"seconds",9}});stats.observe(0,utc,0,true,9);for(int i=1;i<=3;++i)stats.observe(i*1000,utc+i*1000,i,true,9);stats.finish();
  QCOMPARE(stats.report(7)["plays"].toInt(),0);QCOMPARE(stats.report(30)["seconds"].toDouble(),0.0);QCOMPARE(stats.report(90)["plays"].toInt(),1);QCOMPARE(stats.report(180)["plays"].toInt(),1);QCOMPARE(stats.report(365)["seconds"].toDouble(),3.0);
  const auto older=utc-qint64(400)*86400000;
  stats.begin({{"id","older"},{"title","Older"},{"artist","Older artist"},{"seconds",9}});
  for(int i=0;i<=3;++i)stats.observe(i*1000,older+i*1000,i,true,9);
  stats.finish();
  QCOMPARE(stats.report(365)["plays"].toInt(),1);
  QCOMPARE(stats.report(0)["plays"].toInt(),2);
  QCOMPARE(stats.report(0)["seconds"].toDouble(),6.0);
 }
 void asynchronousReportsKeepRequestIdentityAndLimit(){
  QTemporaryDir dir;ListeningStats stats;stats.setDatabasePath(dir.filePath("stats.sqlite"));stats.setEnabled(true);
  const auto utc=QDateTime::currentMSecsSinceEpoch();
  for(const auto &id:{"one","two"}){
   stats.begin({{"id",id},{"title",id},{"artist",id},{"album",id},{"seconds",9}});
   for(int i=0;i<=3;++i)stats.observe(i*1000,utc+i*1000,i,true,9);
   stats.finish();
  }
  QSignalSpy ready(&stats,&ListeningStats::reportReady);
  const auto limited=stats.requestReport(365,1),all=stats.requestReport(0,0);
  QCOMPARE(ready.size(),0);
  QTRY_COMPARE(ready.size(),2);
  QCOMPARE(ready[0][0].toInt(),limited);
  QCOMPARE(ready[1][0].toInt(),all);
  QCOMPARE(ready[0][1].toMap().value("tracks").toList().size(),1);
  QCOMPARE(ready[1][1].toMap().value("tracks").toList().size(),2);
  QCOMPARE(ready[1][1].toMap().value("seconds").toDouble(),6.0);
 }

 void exploreCountsQualifiedPlaysAndIncludesUnheardTracks(){
  QTemporaryDir dir;ListeningStats stats;stats.setDatabasePath(dir.filePath("stats.sqlite"));stats.setEnabled(true);
  const auto utc=QDateTime::currentMSecsSinceEpoch();
  auto play=[&](const QString &id,int duration,int heard){
   stats.begin({{"id",id},{"title",id},{"seconds",duration}});
   for(int i=0;i<=heard;++i)stats.observe(i*1000,utc+i*1000,i,true,duration);
   stats.finish();
  };
  play("popular",9,3);play("popular",9,3);play("long",30,12);play("skipped",30,2);
  QVariantList tracks;
  for(const auto &id:{"popular","long","skipped"})tracks.append(QVariantMap{{"id",id}});
  for(int i=0;i<120;++i)tracks.append(QVariantMap{{"id",QString("unheard%1").arg(i)}});
  QSignalSpy ready(&stats,&ListeningStats::exploreReady);
  auto request=[&](const QString &criterion){return stats.requestExplore({{"criterion",criterion},{"days",7}},tracks,42);};
  const auto most=request("most"),least=request("least"),never=request("never"),repeatLeast=request("least");
  QTRY_COMPARE(ready.size(),4);
  QCOMPARE(ready[0][0].toInt(),most);QVERIFY(ready[0][2].toBool());
  QCOMPARE(ready[0][1].toStringList(),QStringList({"popular","long"}));
  QCOMPARE(ready[1][0].toInt(),least);QCOMPARE(ready[1][1].toStringList().size(),123);
  QCOMPARE(ready[1][1].toStringList().last(),QString("popular"));
  QCOMPARE(ready[2][0].toInt(),never);QCOMPARE(ready[2][1].toStringList().size(),121);
  QVERIFY(ready[2][1].toStringList().contains("skipped"));
  QCOMPARE(ready[3][0].toInt(),repeatLeast);QCOMPARE(ready[3][1],ready[1][1]);
 }

};
QTEST_GUILESS_MAIN(StatsTest)
#include "StatsTest.moc"
