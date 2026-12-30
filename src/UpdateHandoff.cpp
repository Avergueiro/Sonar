#include "UpdateHandoff.h"
#include "UpdateContract.h"
#include "ProfilePaths.h"
#include <QCoreApplication>
#include <QProcess>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QDateTime>
#include <QRegularExpression>
namespace {
QString s_helperOverride;
bool s_handoffStarted=false;
const QRegularExpression kVersionPattern("^\\d+\\.\\d+\\.\\d+$");
const QRegularExpression kTimestampPattern("^\\d{4}-\\d{2}-\\d{2}T\\d{2}:\\d{2}:\\d{2}(\\.\\d{1,3})?Z$");
const QRegularExpression kSha256Pattern("^[a-f0-9]{64}$");
}
QString UpdateHandoff::helperPath(){
 if(!s_helperOverride.isEmpty())return s_helperOverride;
 return QCoreApplication::applicationDirPath()+"/sonar-update-helper.exe";
}
QString UpdateHandoff::markerDirectory(){return sonarPath(QStandardPaths::AppLocalDataLocation)+"/update";}
QString UpdateHandoff::markerFilePath(){return markerDirectory()+QString::fromLatin1(sonar::contract::kMarkerFileName);}
QString UpdateHandoff::transactionsDirectory(){return markerDirectory()+QString::fromLatin1(sonar::contract::kTransactionDirName);}
QString UpdateHandoff::activePointerPath(){return markerDirectory()+QString::fromLatin1(sonar::contract::kActivePointerFileName);}
bool UpdateHandoff::writeMarker(const QString &expectedVersion,const QString &installerSha256,QString *error){
 error->clear();
 if(!QDir().mkpath(markerDirectory())){*error="Não foi possível criar a pasta de atualização.";return false;}
 QSaveFile file(markerFilePath());
 if(!file.open(QIODevice::WriteOnly)){*error="Não foi possível gravar o marcador de atualização.";return false;}
 QJsonObject json{
  {QStringLiteral("schema"),sonar::contract::kSchema},
  {QStringLiteral("expectedVersion"),expectedVersion},
  // Qt 6.8+ ISODateWithMs already carries the UTC "Z" designator; keep the
  // format pinned regardless of the Qt version in use.
  {QStringLiteral("timestampUtc"),[&]{auto stamp=QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);if(!stamp.endsWith(QLatin1Char('Z')))stamp+=QLatin1Char('Z');return stamp;}()},
  {QStringLiteral("parentPid"),static_cast<qint64>(QCoreApplication::applicationPid())},
  {QStringLiteral("installerSha256"),installerSha256.toLower()},
 };
 if(file.write(QJsonDocument(json).toJson(QJsonDocument::Compact))<0||!file.commit()){*error="Não foi possível gravar o marcador de atualização.";return false;}
 return true;
}
bool UpdateHandoff::readMarker(StartupMarkerData *marker,QString *error){
 error->clear();*marker={};
 QFile file(markerFilePath());
 if(!file.open(QIODevice::ReadOnly)){*error="Marcador de atualização ausente.";return false;}
 QJsonParseError parseError;
 const auto document=QJsonDocument::fromJson(file.readAll(),&parseError);
 if(parseError.error!=QJsonParseError::NoError||!document.isObject()){*error="Marcador de atualização inválido.";return false;}
 const auto object=document.object();
 marker->schema=object.value(QStringLiteral("schema")).toInt(-1);
 marker->expectedVersion=object.value(QStringLiteral("expectedVersion")).toString();
 marker->timestampUtc=object.value(QStringLiteral("timestampUtc")).toString();
 marker->installerSha256=object.value(QStringLiteral("installerSha256")).toString();
 marker->parentPid=static_cast<qint64>(object.value(QStringLiteral("parentPid")).toDouble(-1));
 return true;
}
bool UpdateHandoff::validateMarker(const StartupMarkerData &marker,const QString &expectedVersion,qint64 parentPid,QString *error){
 error->clear();
 if(marker.schema!=sonar::contract::kSchema){*error="Marcador de atualização com esquema desconhecido.";return false;}
 if(!kVersionPattern.match(marker.expectedVersion).hasMatch()||marker.expectedVersion!=expectedVersion){*error="Marcador de atualização com versão divergente.";return false;}
 if(!kTimestampPattern.match(marker.timestampUtc).hasMatch()){*error="Marcador de atualização com timestamp inválido.";return false;}
 if(marker.parentPid!=parentPid){*error="Marcador de atualização de outro processo.";return false;}
 if(!kSha256Pattern.match(marker.installerSha256).hasMatch()){*error="Marcador de atualização com checksum inválido.";return false;}
 return true;
}
bool UpdateHandoff::start(const QString &installerPath,const QString &expectedVersion,const QString &installerSha256,const std::function<void()> &onShutdown,QString *error){
 error->clear();
 if(s_handoffStarted){*error="Uma transferência de atualização já está em andamento.";return false;}
 const QFileInfo helper(helperPath());
 if(!helper.isFile()||helper.size()<=0){*error="Helper de atualização não encontrado junto à aplicação.";return false;}
 const QFileInfo installer(installerPath);
 if(!installer.isAbsolute()||!installer.isFile()||installer.suffix().compare("exe",Qt::CaseInsensitive)!=0){*error="Instalador inválido para a transferência.";return false;}
 if(!kVersionPattern.match(expectedVersion).hasMatch()){*error="Versão esperada inválida.";return false;}
 if(!writeMarker(expectedVersion,installerSha256,error))return false;
 StartupMarkerData probe;
 if(!readMarker(&probe,error))return false;
 if(!validateMarker(probe,expectedVersion,QCoreApplication::applicationPid(),error))return false;
 // F5: transaction directory + metadata, created before the spawn so the
 // helper (and the new application's startup confirmation) can rely on it.
 // Location convention mirrors the marker: update/transactions/<id>/.
 const QString transactionRoot=transactionsDirectory();
 if(!QDir().mkpath(transactionRoot)){*error="Não foi possível criar a transação de atualização.";return false;}
 const QString transactionId=expectedVersion+"-"+QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"))+"-"+QString::number(QCoreApplication::applicationPid());
 QString transactionDir=transactionRoot+"/"+transactionId;
 for(int suffix=2;QFileInfo(transactionDir).exists();++suffix)transactionDir=transactionRoot+"/"+transactionId+"-"+QString::number(suffix);
 if(!QDir().mkpath(transactionDir)){*error="Não foi possível criar a transação de atualização.";return false;}
 const QString cacheRoot=sonarPath(QStandardPaths::CacheLocation);
 const QString installDir=QCoreApplication::applicationDirPath();
 {
  QSaveFile file(transactionDir+QString::fromLatin1(sonar::contract::kTransactionFileName));
  if(!file.open(QIODevice::WriteOnly)){*error="Não foi possível gravar a transação de atualização.";return false;}
  QJsonObject json{
   {QStringLiteral("schema"),sonar::contract::kSchema},
   {QStringLiteral("transactionId"),QFileInfo(transactionDir).fileName()},
   {QStringLiteral("expectedVersion"),expectedVersion},
   {QStringLiteral("parentPid"),static_cast<qint64>(QCoreApplication::applicationPid())},
   {QStringLiteral("installerSha256"),installerSha256.toLower()},
   {QStringLiteral("installerPath"),installer.absoluteFilePath()},
   {QStringLiteral("installDir"),installDir},
   {QStringLiteral("cacheRoot"),cacheRoot},
   {QStringLiteral("markerPath"),markerFilePath()},
   // Qt 6.8+ ISODateWithMs already carries the UTC "Z" designator (F4 note).
   {QStringLiteral("stateUtc"),[&]{auto stamp=QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);if(!stamp.endsWith(QLatin1Char('Z')))stamp+=QLatin1Char('Z');return stamp;}()},
   {QStringLiteral("state"),QStringLiteral("handoff")},
  };
  if(file.write(QJsonDocument(json).toJson(QJsonDocument::Compact))<0||!file.commit()){*error="Não foi possível gravar a transação de atualização.";return false;}
 }
 const QStringList arguments{
  QString::fromLatin1(sonar::contract::kParentPid),QString::number(QCoreApplication::applicationPid()),
  QString::fromLatin1(sonar::contract::kInstaller),installer.absoluteFilePath(),
  QString::fromLatin1(sonar::contract::kVersion),expectedVersion,
  QString::fromLatin1(sonar::contract::kMarker),markerFilePath(),
  QString::fromLatin1(sonar::contract::kTransaction),transactionDir,
  QString::fromLatin1(sonar::contract::kCacheRoot),cacheRoot,
  QString::fromLatin1(sonar::contract::kInstallDir),installDir,
 };
 // startDetached is CreateProcessW-based on Windows: no shell, no command
 // string construction. The guard is only consumed after a real creation.
 if(!QProcess::startDetached(helper.absoluteFilePath(),arguments)){*error="Não foi possível iniciar o helper de atualização.";return false;}
 s_handoffStarted=true;
 if(onShutdown)onShutdown();
 return true;
}
bool UpdateHandoff::handoffStarted(){return s_handoffStarted;}
bool UpdateHandoff::confirmStartupIfPending(QString *error){
 error->clear();
 // The helper points the update root at the live transaction after the backup
 // is verified; a pending confirmation exists only while that pointer resolves
 // to a transaction expecting exactly the running application version.
 QFile pointer(activePointerPath());
 if(!pointer.open(QIODevice::ReadOnly))return false;
 const QString transactionDir=QString::fromUtf8(pointer.readAll()).trimmed();
 if(transactionDir.isEmpty())return false;
 QFile transaction(transactionDir+"/"+QString::fromLatin1(sonar::contract::kTransactionFileName));
 if(!transaction.open(QIODevice::ReadOnly))return false;
 QJsonParseError parseError;
 const auto document=QJsonDocument::fromJson(transaction.readAll(),&parseError);
 if(parseError.error!=QJsonParseError::NoError||!document.isObject())return false;
 const QString expectedVersion=document.object().value(QStringLiteral("expectedVersion")).toString();
 if(expectedVersion.isEmpty()||expectedVersion!=QString::fromLatin1(SONAR_VERSION))return false;
 QSaveFile file(transactionDir+"/"+QString::fromLatin1(sonar::contract::kStartupConfirmedFileName));
 if(!file.open(QIODevice::WriteOnly))return false;
 QJsonObject json{
  {QStringLiteral("schema"),sonar::contract::kSchema},
  {QStringLiteral("version"),QString::fromLatin1(SONAR_VERSION)},
  // Qt 6.8+ ISODateWithMs already carries the UTC "Z" designator (F4 note).
  {QStringLiteral("timestampUtc"),[&]{auto stamp=QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);if(!stamp.endsWith(QLatin1Char('Z')))stamp+=QLatin1Char('Z');return stamp;}()},
  {QStringLiteral("pid"),static_cast<qint64>(QCoreApplication::applicationPid())},
 };
 if(file.write(QJsonDocument(json).toJson(QJsonDocument::Compact))<0||!file.commit())return false;
 return true;
}
void UpdateHandoff::setHelperPathOverride(QString path){s_helperOverride=std::move(path);}
void UpdateHandoff::resetHandoffGuard(){s_handoffStarted=false;}