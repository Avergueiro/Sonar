#include <QtTest>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QUrlQuery>
#include <QTimer>
#include <QFile>
#include "OnlineLyrics.h"
#include "LocalLyrics.h"
class FakeService : public QTcpServer {
public:
 struct Response {int status;QByteArray body;int delay=0;};QList<Response> responses;QList<QByteArray> requests;
 FakeService(){connect(this,&QTcpServer::newConnection,this,[this]{while(hasPendingConnections()){auto *socket=nextPendingConnection();connect(socket,&QTcpSocket::disconnected,socket,&QObject::deleteLater);connect(socket,&QTcpSocket::readyRead,socket,[this,socket]{auto data=socket->property("request").toByteArray()+socket->readAll();socket->setProperty("request",data);if(!data.contains("\r\n\r\n")||socket->property("handled").toBool())return;socket->setProperty("handled",true);requests.append(data);auto response=responses.isEmpty()?Response{500,"{}"}:responses.takeFirst();QTimer::singleShot(response.delay,socket,[socket,response]{socket->write("HTTP/1.1 "+QByteArray::number(response.status)+" Response\r\nContent-Type: application/json\r\nRetry-After: 60\r\nContent-Length: "+QByteArray::number(response.body.size())+"\r\nConnection: close\r\n\r\n"+response.body);socket->disconnectFromHost();});});}});listen(QHostAddress::LocalHost);}
 QUrl base() const {return QUrl("http://127.0.0.1:"+QString::number(serverPort())+"/api/");}
};
class OnlineLyricsTest : public QObject {
 Q_OBJECT
 static QVariantMap metadata(){return {{"title","Test Song"},{"artist","Test Artist - Topic"},{"album","Album"},{"seconds",120}};}
 static QJsonObject record(QString title="Test Song"){return {{"trackName",title},{"artistName","Test Artist"},{"albumName","Album"},{"duration",120},{"plainLyrics","Original fixture text"},{"syncedLyrics","[00:01.00]Original fixture text"},{"instrumental",false}};}
private slots:
 void explicitOnlineOverridesAndReturnsToLocal(){
  QTemporaryDir files,cache;FakeService service;
  QFile local(files.filePath("song.txt"));QVERIFY(local.open(QIODevice::WriteOnly));local.write("Local fixture lyrics");local.close();
  service.responses={{200,QJsonDocument(record()).toJson()}};
  LocalLyrics lyrics(nullptr,service.base(),cache.path());lyrics.setMetadata(metadata());lyrics.setSource(QUrl::fromLocalFile(files.filePath("song.flac")));lyrics.setOnlineEnabled(true);
  QTRY_COMPARE(lyrics.status(),QString("ready"));QCOMPARE(lyrics.lines()[0].toMap()["text"].toString(),QString("Local fixture lyrics"));QTest::qWait(800);QVERIFY(service.requests.isEmpty());
  lyrics.setSourceMode("online");QTRY_COMPARE_WITH_TIMEOUT(service.requests.size(),1,3000);QTRY_COMPARE(lyrics.status(),QString("ready"));QVERIFY(lyrics.synchronized());QCOMPARE(lyrics.lines()[0].toMap()["text"].toString(),QString("Original fixture text"));
  lyrics.setSourceMode("local");QCOMPARE(lyrics.lines()[0].toMap()["text"].toString(),QString("Local fixture lyrics"));QVERIFY(!lyrics.synchronized());
  // Cancel an in-flight result, then keep local lyrics even after its delayed response.
  service.responses={{200,QJsonDocument(record()).toJson(),250}};lyrics.setSourceMode("online");QTRY_COMPARE_WITH_TIMEOUT(service.requests.size(),2,3000);lyrics.setSourceMode("local");QTest::qWait(400);QCOMPARE(lyrics.lines()[0].toMap()["text"].toString(),QString("Local fixture lyrics"));
  lyrics.setSource(QUrl::fromLocalFile(files.filePath("other.flac")));QCOMPARE(lyrics.sourceMode(),QString("local"));
 }
 void disablingLookupCancelsPendingRequest(){
  QTemporaryDir files,cache;FakeService service;LocalLyrics lyrics(nullptr,service.base(),cache.path());lyrics.setMetadata(metadata());lyrics.setSource(QUrl::fromLocalFile(files.filePath("song.mp3")));QTRY_COMPARE(lyrics.status(),QString("missing"));lyrics.setSourceMode("online");lyrics.setOnlineEnabled(true);lyrics.setOnlineEnabled(false);QTest::qWait(850);QVERIFY(service.requests.isEmpty());
 }
 void matching(){
  auto good=record(),wrongArtist=record(),wrongVersion=record("Test Song (Live)"),wrongDuration=record();wrongArtist["artistName"]="Someone Else";wrongDuration["duration"]=180;
  auto selected=OnlineLyrics::select({wrongArtist,wrongVersion,wrongDuration,good},metadata());QCOMPARE(selected,good);
  auto query=metadata();query["seconds"]=0;selected=OnlineLyrics::select({good},query);QVERIFY(selected["syncedLyrics"].isNull());QVERIFY(!selected["plainLyrics"].toString().isEmpty());
  auto remaster=record("Test Song - 2020 Remaster");QVERIFY(!OnlineLyrics::select({remaster},metadata()).isEmpty());
 }
 void fallbackCacheAndRetry(){
  QTemporaryDir cache;FakeService service;service.responses={{404,"{}"},{200,QJsonDocument(QJsonArray{record()}).toJson()}};
  OnlineLyrics client(nullptr,service.base(),cache.path());QSignalSpy done(&client,&OnlineLyrics::completed);client.lookup(metadata());QTRY_COMPARE(done.count(),1);auto result=done[0][0].toMap();QCOMPARE(result["status"].toString(),QString("ready"));QVERIFY(result["synchronized"].toBool());QCOMPARE(service.requests.size(),2);QVERIFY(service.requests[0].startsWith("GET /api/get?"));QVERIFY(service.requests[1].startsWith("GET /api/search?"));QVERIFY(service.requests[0].contains("duration=120"));QVERIFY(!service.requests[0].contains("Topic"));
  OnlineLyrics cached(nullptr,service.base(),cache.path());QSignalSpy hit(&cached,&OnlineLyrics::completed);cached.lookup(metadata());QCOMPARE(hit.count(),1);QVERIFY(hit[0][0].toMap()["fileName"].toString().contains("cache"));QCOMPARE(service.requests.size(),2);
  service.responses={{200,QJsonDocument(record()).toJson()}};cached.lookup(metadata(),true);QTRY_COMPARE(hit.count(),2);QCOMPARE(service.requests.size(),3);
 }
 void errorsAndNoResult(){
  QTemporaryDir cache;FakeService service;OnlineLyrics client(nullptr,service.base(),cache.path());QSignalSpy done(&client,&OnlineLyrics::completed);
  service.responses={{200,"invalid JSON"}};client.lookup(metadata());QTRY_COMPARE(done.count(),1);QCOMPARE(done.last()[0].toMap()["status"].toString(),QString("error"));
  service.responses={{404,"{}"},{200,"[]"}};client.lookup(metadata());QTRY_COMPARE(done.count(),2);QCOMPARE(done.last()[0].toMap()["status"].toString(),QString("missing"));
  service.responses={{429,"{}"}};client.lookup(metadata());QTRY_COMPARE(done.count(),3);QCOMPARE(done.last()[0].toMap()["status"].toString(),QString("error"));const auto count=service.requests.size();client.lookup(metadata());QCOMPARE(done.count(),4);QCOMPARE(service.requests.size(),count);
 }
 void cancellationAndPlainFallback(){
  QTemporaryDir cache;FakeService service;auto plain=record("Other Song");plain["syncedLyrics"]="broken LRC";service.responses={{200,QJsonDocument(record()).toJson(),150},{200,QJsonDocument(plain).toJson()}};
  OnlineLyrics client(nullptr,service.base(),cache.path());QSignalSpy done(&client,&OnlineLyrics::completed);client.lookup(metadata());QTRY_COMPARE(service.requests.size(),1);auto query=metadata();query["title"]="Other Song";client.lookup(query);QTRY_COMPARE(done.count(),1);QCOMPARE(done[0][0].toMap()["status"].toString(),QString("ready"));QVERIFY(!done[0][0].toMap()["synchronized"].toBool());QTest::qWait(200);QCOMPARE(done.count(),1);
 }
 void controllerWaitsForMetadataAndPanel(){
  QTemporaryDir files,cache;FakeService service;service.responses={{200,QJsonDocument(record()).toJson()}};
  LocalLyrics lyrics(nullptr,service.base(),cache.path());lyrics.setSource(QUrl::fromLocalFile(files.filePath("song.flac")));QTRY_COMPARE(lyrics.status(),QString("missing"));lyrics.setMetadata(metadata());QTest::qWait(750);QVERIFY(service.requests.isEmpty());
  lyrics.setSourceMode("online");lyrics.setOnlineEnabled(true);QTRY_COMPARE_WITH_TIMEOUT(lyrics.status(),QString("ready"),3000);QCOMPARE(service.requests.size(),1);QVERIFY(lyrics.synchronized());lyrics.setPosition(1.1);QCOMPARE(lyrics.activeIndex(),0);
  lyrics.setOnlineEnabled(false);lyrics.setOnlineEnabled(true);QTest::qWait(750);QCOMPARE(service.requests.size(),1);
  lyrics.setSource(QUrl::fromLocalFile(files.filePath("other.flac")));QCOMPARE(lyrics.sourceMode(),QString("online"));QVERIFY(lyrics.lines().isEmpty());auto unknown=metadata();unknown["artist"]="Artista desconhecido";lyrics.setMetadata(unknown);QTRY_COMPARE_WITH_TIMEOUT(lyrics.status(),QString("missing"),3000);QCOMPARE(service.requests.size(),1);
 }
 void liveService(){
  if(!qEnvironmentVariableIsSet("SONAR_LYRICS_LIVE"))QSKIP("Optional live provider check");QTemporaryDir cache;OnlineLyrics client(nullptr,QUrl("https://lrclib.net/api/"),cache.path());QSignalSpy done(&client,&OnlineLyrics::completed);client.lookup({{"title","No Surprises"},{"artist","Radiohead"},{"album","OK Computer"},{"seconds",229}});QTRY_COMPARE_WITH_TIMEOUT(done.count(),1,40000);const auto result=done[0][0].toMap();qInfo()<<"provider status"<<result["status"]<<"synced"<<result["synchronized"]<<"line count"<<result["lines"].toList().size();QVERIFY2(result["status"]=="ready",qPrintable(result["message"].toString()));
 }
};
QTEST_GUILESS_MAIN(OnlineLyricsTest)
#include "OnlineLyricsTest.moc"
