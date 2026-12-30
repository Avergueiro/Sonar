#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QTimer>
#include <cstring>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include "UpdateService.h"
class FixtureReply:public QNetworkReply {
 QByteArray m_bytes;qsizetype m_offset=0;QNetworkReply::NetworkError m_error=QNetworkReply::NoError;
public:
 FixtureReply(const QNetworkRequest &request,QByteArray bytes,QObject *parent,QByteArray link={},QNetworkReply::NetworkError error=QNetworkReply::NoError):QNetworkReply(parent),m_bytes(std::move(bytes)),m_error(error){
  setRequest(request);setUrl(request.url());if(!link.isEmpty())setRawHeader("Link",link);setAttribute(QNetworkRequest::HttpStatusCodeAttribute,200);open(QIODevice::ReadOnly);
  QTimer::singleShot(0,this,[this]{if(isFinished())return;if(m_error!=QNetworkReply::NoError)setError(m_error,"Fixture network error");emit readyRead();setFinished(true);emit finished();});
 }
 void abort()override{if(isFinished())return;setError(QNetworkReply::OperationCanceledError,"Cancelled");setFinished(true);emit finished();}
 qint64 bytesAvailable()const override{return m_bytes.size()-m_offset+QNetworkReply::bytesAvailable();}
protected:
 qint64 readData(char *data,qint64 count)override{const auto size=qMin(count,qint64(m_bytes.size()-m_offset));if(!size)return -1;memcpy(data,m_bytes.constData()+m_offset,size_t(size));m_offset+=size;return size;}
};
class FixtureNetwork:public QNetworkAccessManager {
public:
 QList<QByteArray> payloads,links;QList<QUrl> urls;QList<QNetworkReply::NetworkError> errorQueue;
protected:
 QNetworkReply *createRequest(Operation,const QNetworkRequest &request,QIODevice*)override{
  urls.append(request.url());const auto error=errorQueue.isEmpty()?QNetworkReply::NoError:errorQueue.takeFirst();return new FixtureReply(request,payloads.isEmpty()?QByteArray():payloads.takeFirst(),this,links.isEmpty()?QByteArray():links.takeFirst(),error);
 }
};
class UpdateServiceTest:public QObject {
 Q_OBJECT
 QByteArray release(QString version="v1.2.0",QString digest="sha256:"+QString(64,'a'),QString url={},QString published={},QString body={}){
  QString numeric=version;if(numeric.startsWith("linux-v"))numeric.remove(0,7);else if(numeric.startsWith("modern-v"))numeric.remove(0,8);else if(numeric.startsWith('v'))numeric.remove(0,1);
  QString name="sonar-setup-"+numeric+".exe";
  if(url.isEmpty())url="https://github.com/sonar/player/releases/download/"+version+"/"+name;
  QJsonObject object{{"tag_name",version},{"draft",false},{"prerelease",false},{"assets",QJsonArray{QJsonObject{{"name",name},{"browser_download_url",url},{"size",1234},{"digest",digest}}}}};
  if(!published.isEmpty())object.insert("published_at",published);
  if(!body.isEmpty())object.insert("body",body);
  return QJsonDocument(object).toJson();
 }
 QByteArray releases(std::initializer_list<QByteArray> values){QJsonArray array;for(const auto &value:values)array.append(QJsonDocument::fromJson(value).object());return QJsonDocument(array).toJson();}
private slots:
 void repositoryIdentity(){
  QCOMPARE(UpdateService::normalizeRepository("https://github.com/sonar/player.git"),QString("sonar/player"));
  QCOMPARE(UpdateService::normalizeRepository("sonar/player"),QString("sonar/player"));
  for(const auto &value:{"https://github.com.evil/sonar/player","../player","sonar/player?token=x","https://github.com/sonar/player#x","https://user@github.com/sonar/player"})QVERIFY(UpdateService::normalizeRepository(value).isEmpty());
 }
 void stableReleaseAndAsset(){
  ReleaseUpdate update;QString error;QVERIFY(UpdateService::parseRelease(release(),"sonar/player","1.1.0",&update,&error));QCOMPARE(update.version,QString("1.2.0"));QCOMPARE(update.size,1234);QCOMPARE(update.sha256,QByteArray(64,'a'));
  QVERIFY(UpdateService::parseRelease(release("v1.0.0"),"sonar/player","1.1.0",&update,&error));QVERIFY(update.version.isEmpty());
  QVERIFY(!UpdateService::parseRelease(release("v1.2.0",""),"sonar/player","1.1.0",&update,&error));
  QVERIFY(!UpdateService::parseRelease(release("v1.2.0","sha256:"+QString(64,'a'),"https://example.com/package.deb"),"sonar/player","1.1.0",&update,&error));
  QVERIFY(!UpdateService::parseRelease("not json","sonar/player","1.1.0",&update,&error));
 }
 void duplicateAndPrerelease(){
  auto obj=QJsonDocument::fromJson(release()).object();auto assets=obj["assets"].toArray();assets.append(assets.first());obj["assets"]=assets;ReleaseUpdate update;QString error;
  QVERIFY(!UpdateService::parseRelease(QJsonDocument(obj).toJson(),"sonar/player","1.1.0",&update,&error));QVERIFY(update.version.isEmpty());
  obj=QJsonDocument::fromJson(release()).object();obj["prerelease"]=true;QVERIFY(!UpdateService::parseRelease(QJsonDocument(obj).toJson(),"sonar/player","1.1.0",&update,&error));
 }
 void downloadIntegrityAndCancellation(){
  QTemporaryDir dir;const auto original=qgetenv("SONAR_MODERN_PROFILE_DIR");qputenv("SONAR_MODERN_PROFILE_DIR",dir.path().toUtf8());
  const auto restore=qScopeGuard([&]{if(original.isNull())qunsetenv("SONAR_MODERN_PROFILE_DIR");else qputenv("SONAR_MODERN_PROFILE_DIR",original);});
  QByteArray package="test package bytes";const auto fileHash=QString::fromLatin1(QCryptographicHash::hash(package,QCryptographicHash::Sha256).toHex());auto document=QJsonDocument::fromJson(release("v99.0.0")).object();auto asset=document["assets"].toArray().first().toObject();asset["size"]=package.size();asset["digest"]="sha256:"+fileHash;document["assets"]=QJsonArray{asset};const auto sidecar=(fileHash+"  sonar-setup-99.0.0.exe").toUtf8();
  FixtureNetwork network;network.payloads={releases({QJsonDocument(document).toJson()}),package,sidecar};UpdateService updater(nullptr,&network);updater.setAutomatic(false);updater.setRepository("sonar/player");updater.check();QTRY_VERIFY(!updater.busy());QVERIFY(updater.available());
  updater.download();QTRY_VERIFY(!updater.busy());QVERIFY(updater.downloaded());QCOMPARE(network.urls.first(),QUrl("https://api.github.com/repos/sonar/player/releases?per_page=100&page=1"));
  QFile saved(dir.filePath("cache/updates/99.0.0/sonar-setup-99.0.0.exe"));QVERIFY(saved.open(QIODevice::ReadWrite));QCOMPARE(saved.readAll(),package);saved.resize(0);saved.write("tampered");saved.close();updater.install();QVERIFY(!updater.downloaded());
  network.payloads={package.left(3)};updater.download();QTRY_VERIFY(!updater.busy());QVERIFY(!updater.downloaded());
  network.payloads={QByteArray(package.size(),'x')};updater.download();QTRY_VERIFY(!updater.busy());QVERIFY(!updater.downloaded());
  network.payloads={package};updater.download();updater.cancel();QTest::qWait(10);QVERIFY(!updater.busy());QVERIFY(!updater.downloaded());
 }
 void releaseMetadataAndCurrentVersion(){
  // F2: body/published_at survive parsing and surface as service properties.
  ReleaseUpdate update;QString error;
  QVERIFY(UpdateService::parseRelease(release("v1.2.0","sha256:"+QString(64,'a'),"","2026-01-02T03:04:05Z","# Notas de lancamento"),"sonar/player","1.1.0",&update,&error));
  QCOMPARE(update.version,QString("1.2.0"));QCOMPARE(update.isoDate,QString("2026-01-02T03:04:05Z"));QCOMPARE(update.notes,QString("# Notas de lancamento"));
  QVERIFY(UpdateService::parseRelease(release(),"sonar/player","1.1.0",&update,&error));QVERIFY(update.notes.isEmpty());QVERIFY(update.isoDate.isEmpty());
  UpdateService updater;QCOMPARE(updater.currentVersion(),QString::fromLatin1(SONAR_VERSION));QCOMPARE(updater.updateSize(),qint64(0));QVERIFY(updater.releaseNotes().isEmpty());QVERIFY(updater.releaseDate().isEmpty());
  FixtureNetwork network;network.payloads={releases({release("v99.0.0","sha256:"+QString(64,'a'),"","2026-03-04T05:06:07Z","Notas da release 99")})};
  UpdateService service(nullptr,&network);service.setAutomatic(false);service.setRepository("sonar/player");service.check();QTRY_VERIFY(!service.busy());
  QVERIFY(service.available());QCOMPARE(service.latestVersion(),QString("99.0.0"));QCOMPARE(service.releaseNotes(),QString("Notas da release 99"));QCOMPARE(service.releaseDate(),QString("2026-03-04T05:06:07Z"));QCOMPARE(service.updateSize(),qint64(1234));
 }
 void sidecarChecksumVerification(){
  // F2: the published .sha256 sidecar must match the API digest and the downloaded file.
  // Any missing, malformed or inconsistent checksum rejects the package and leaves nothing on disk.
  QTemporaryDir dir;const auto original=qgetenv("SONAR_MODERN_PROFILE_DIR");qputenv("SONAR_MODERN_PROFILE_DIR",dir.path().toUtf8());
  const auto restore=qScopeGuard([&]{if(original.isNull())qunsetenv("SONAR_MODERN_PROFILE_DIR");else qputenv("SONAR_MODERN_PROFILE_DIR",original);});
  const auto target=dir.filePath("cache/updates/99.0.0/sonar-setup-99.0.0.exe");
  QByteArray package="test package bytes";const auto fileHash=QString::fromLatin1(QCryptographicHash::hash(package,QCryptographicHash::Sha256).toHex());
  auto document=QJsonDocument::fromJson(release("v99.0.0")).object();auto asset=document["assets"].toArray().first().toObject();asset["size"]=package.size();asset["digest"]="sha256:"+fileHash;document["assets"]=QJsonArray{asset};
  const QByteArray releasesJson=releases({QJsonDocument(document).toJson()});
  const auto ok=(fileHash+"  sonar-setup-99.0.0.exe").toUtf8();
  FixtureNetwork network;UpdateService updater(nullptr,&network);updater.setAutomatic(false);updater.setRepository("sonar/player");
  network.payloads={releasesJson,package,ok};updater.check();QTRY_VERIFY(!updater.busy());QVERIFY(updater.available());
  updater.download();QTRY_VERIFY(!updater.busy());QVERIFY(updater.downloaded());QVERIFY(updater.status().startsWith("Pacote verificado"));QVERIFY(QFile::exists(target));
  QFile::remove(target);
  network.payloads={package};network.errorQueue={QNetworkReply::NoError,QNetworkReply::RemoteHostClosedError};
  updater.download();QTRY_VERIFY(!updater.busy());QVERIFY(!updater.downloaded());QVERIFY(updater.status().startsWith("Checksum oficial indispon"));QVERIFY(!QFile::exists(target));
  network.errorQueue.clear();
  network.payloads={package,(QString(64,'z')+"  sonar-setup-99.0.0.exe").toUtf8()};
  updater.download();QTRY_VERIFY(!updater.busy());QVERIFY(!updater.downloaded());QVERIFY(updater.status().startsWith("Checksum oficial inv"));
  network.payloads={package,(fileHash+"  outro-nome.exe").toUtf8()};
  updater.download();QTRY_VERIFY(!updater.busy());QVERIFY(!updater.downloaded());QVERIFY(updater.status().startsWith("Checksum oficial inv"));
  network.payloads={package,(QString(64,'b')+"  sonar-setup-99.0.0.exe").toUtf8()};
  updater.download();QTRY_VERIFY(!updater.busy());QVERIFY(!updater.downloaded());QVERIFY(updater.status().startsWith("Checksum oficial inv"));
  network.payloads={package,fileHash.toUtf8()};
  updater.download();QTRY_VERIFY(!updater.busy());QVERIFY(updater.downloaded());QVERIFY(updater.status().startsWith("Pacote verificado"));
  QFile::remove(target);
  network.payloads={package,QByteArray()};
  updater.download();QTRY_VERIFY(!updater.busy());QVERIFY(!updater.downloaded());QVERIFY(updater.status().startsWith("Checksum oficial inv"));QVERIFY(!QFile::exists(target));
 }
 void changingRepositoryDiscardsOffer(){
  FixtureNetwork network;network.payloads={releases({release("v99.0.0")})};UpdateService updater(nullptr,&network);updater.setAutomatic(false);updater.setRepository("sonar/player");updater.check();QTRY_VERIFY(!updater.busy());QVERIFY(updater.available());updater.setRepository("other/player");QVERIFY(!updater.available());QVERIFY(!updater.downloaded());
 }
 void mixedPlatformsAndReleaseOrdering(){
  // Windows builds detect the setup installer; sidecar .sha256 files never match,
  // Linux-only packages are skipped, and non-semver tags fall back to the
  // version embedded in the installer asset name.
  const auto installer=QJsonObject{{"name","Sonar-Modern-99.0.0-windows-x64-setup.exe"},{"browser_download_url","https://github.com/sonar/player/releases/download/modern-v99.0.0/Sonar-Modern-99.0.0-windows-x64-setup.exe"},{"size",1234},{"digest","sha256:"+QString(64,'a')}};
  const auto sidecar=QJsonObject{{"name","Sonar-Modern-99.0.0-windows-x64-setup.exe.sha256"},{"browser_download_url","https://github.com/sonar/player/releases/download/modern-v99.0.0/Sonar-Modern-99.0.0-windows-x64-setup.exe.sha256"},{"size",88},{"digest","sha256:"+QString(64,'b')}};
  const auto windows=QJsonDocument(QJsonObject{{"tag_name","modern-v99.0.0"},{"assets",QJsonArray{installer,sidecar}}}).toJson();
  const auto oddTag=QJsonDocument(QJsonObject{{"tag_name","Windows"},{"assets",QJsonArray{QJsonObject{{"name","sonar-setup-1.23.0.exe"},{"browser_download_url","https://github.com/sonar/player/releases/download/Windows/sonar-setup-1.23.0.exe"},{"size",1234},{"digest","sha256:"+QString(64,'c')}}}}}).toJson();
  const auto linuxOnly=QJsonDocument(QJsonObject{{"tag_name","v1.50.0"},{"assets",QJsonArray{QJsonObject{{"name","sonar-modern-player_1.50.0_amd64.deb"},{"browser_download_url","https://github.com/sonar/player/releases/download/v1.50.0/sonar-modern-player_1.50.0_amd64.deb"},{"size",1234},{"digest","sha256:"+QString(64,'d')}}}}}).toJson();
  ReleaseUpdate update;QString error;
  QVERIFY(UpdateService::parseReleases(releases({windows,release("linux-v1.3.0"),release("v1.2.0")}),"sonar/player","1.1.0",&update,&error));QCOMPARE(update.version,QString("99.0.0"));
  QVERIFY(UpdateService::parseReleases(releases({windows}),"sonar/player","1.1.0",&update,&error));QCOMPARE(update.version,QString("99.0.0"));
  QVERIFY(UpdateService::parseReleases(releases({oddTag}),"sonar/player","1.1.0",&update,&error));QCOMPARE(update.version,QString("1.23.0"));
  QVERIFY(UpdateService::parseReleases(releases({linuxOnly}),"sonar/player","1.1.0",&update,&error));QVERIFY(update.version.isEmpty());
  QVERIFY(!UpdateService::parseReleases(releases({windows,release("linux-v1.2.0","")}),"sonar/player","1.1.0",&update,&error));QVERIFY(update.version.isEmpty());
 }
 void paginationAndCoverageLimit(){
  FixtureNetwork network;network.payloads={"[]",releases({release("linux-v99.0.0")})};network.links={"<https://api.github.com/ignored>; rel=\"next\"",{}};
  UpdateService updater(nullptr,&network);updater.setAutomatic(false);updater.setRepository("sonar/player");updater.check();QTRY_VERIFY(!updater.busy());QVERIFY(updater.available());QCOMPARE(network.urls.size(),2);QVERIFY(network.urls.last().query().contains("page=2"));
  network.payloads={"[]","[]","[]","[]","[]"};network.links=QList<QByteArray>(5,"<https://api.github.com/ignored>; rel=\"next\"");updater.check();QTRY_VERIFY(!updater.busy());QVERIFY(!updater.available());QVERIFY(updater.status().contains("500"));
 }
 void liveRepository(){
  if(!qEnvironmentVariableIsSet("SONAR_TEST_GITHUB"))QSKIP("Optional live GitHub repository check");
  UpdateService updater;updater.setAutomatic(false);updater.setRepository("Avergueiro/Sonar");updater.check();QTRY_VERIFY_WITH_TIMEOUT(!updater.busy(),35000);
  qInfo().noquote()<<updater.status();QVERIFY(updater.status().contains("dispon")||updater.status().startsWith("Nova"));
 }
 void unconfiguredDoesNotRequest(){UpdateService updater;updater.check();QVERIFY(!updater.busy());QVERIFY(!updater.available());QVERIFY(!updater.status().isEmpty());}
};
QTEST_GUILESS_MAIN(UpdateServiceTest)
#include "UpdateServiceTest.moc"
