#include "UpdateService.h"
#include "ProfilePaths.h"
#ifdef Q_OS_WIN
#include "UpdateHandoff.h"
#include <QCoreApplication>
#include <QTimer>
#endif
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QRegularExpression>
#include <QStringList>
#include <QVersionNumber>
#include <QDesktopServices>
#include <QFileInfo>
#include <QDir>
#include <QSysInfo>
namespace {
QVersionNumber stableVersion(QString value){
 if(value.startsWith("linux-v"))value.remove(0,7);
 else if(value.startsWith("modern-v"))value.remove(0,8);
 else if(value.startsWith('v'))value.remove(0,1);
 if(!QRegularExpression("^[0-9]+\\.[0-9]+\\.[0-9]+$").match(value).hasMatch())return {};
 return QVersionNumber::fromString(value);
}
#ifdef Q_OS_WIN
bool isWindowsInstaller(const QString &name){const auto lower=name.toLower();return lower.endsWith(".exe")&&lower.contains("setup");}
QVersionNumber assetVersion(const QString &name){const auto match=QRegularExpression("([0-9]+\\.[0-9]+\\.[0-9]+)").match(name);return match.hasMatch()?QVersionNumber::fromString(match.captured(1)):QVersionNumber{};}
#endif
}
UpdateService::UpdateService(QObject *parent):QObject(parent){}
UpdateService::UpdateService(QObject *parent,QNetworkAccessManager *transport):UpdateService(parent){if(transport)m_transport=transport;}
UpdateService::~UpdateService(){cancel();}
QString UpdateService::normalizeRepository(QString value){
 value=value.trimmed();
 if(value.startsWith("https://github.com/")){
  const QUrl url(value);if(url.host()!="github.com"||!url.userInfo().isEmpty()||url.hasQuery()||url.hasFragment()||url.port()!=-1)return {};
  value=url.path().mid(1);if(value.endsWith('/'))value.chop(1);
 }
 if(value.endsWith(".git"))value.chop(4);
 if(!QRegularExpression("^[A-Za-z0-9][A-Za-z0-9-]*/[A-Za-z0-9_][A-Za-z0-9_.-]*$").match(value).hasMatch())return {};
 return value;
}
bool UpdateService::parseRelease(const QByteArray &json,const QString &repository,const QString &current,ReleaseUpdate *release,QString *error){
 *release={};error->clear();QJsonParseError parseError;
 const auto document=QJsonDocument::fromJson(json,&parseError);
 if(parseError.error!=QJsonParseError::NoError||!document.isObject()){*error="Resposta inválida do GitHub.";return false;}
 const auto root=document.object();const auto tag=root["tag_name"].toString();const auto published=root["published_at"].toString();const auto notes=root["body"].toString();
#ifdef Q_OS_WIN
 if(root["draft"].toBool()||root["prerelease"].toBool()){*error="A release não é uma versão estável válida.";return false;}
 auto version=stableVersion(tag);
 int matches=0;ReleaseUpdate candidate;
 for(const auto &value:root["assets"].toArray()){
  const auto asset=value.toObject();const auto name=asset["name"].toString();
  if(!isWindowsInstaller(name))continue;++matches;
  if(version.isNull())version=assetVersion(name);
  const auto url=QUrl(asset["browser_download_url"].toString());
  const QString expected="/"+repository+"/releases/download/"+tag+"/"+name;
  const auto digest=asset["digest"].toString();const double bytes=asset["size"].toDouble(-1);
  if(url.scheme()!="https"||url.host()!="github.com"||!url.userInfo().isEmpty()||url.port()!=-1||url.hasQuery()||url.hasFragment()||url.path()!=expected||!QRegularExpression("^sha256:[a-fA-F0-9]{64}$").match(digest).hasMatch()||bytes<=0||bytes>512*1024*1024||bytes!=qint64(bytes)){
   *error="Pacote da release sem URL, tamanho ou SHA-256 válido.";return false;
  }
  candidate={version.toString(),name,notes,published,url,QUrl("https://github.com/"+repository+"/releases/tag/"+tag),digest.mid(7).toLatin1().toLower(),qint64(bytes)};
 }
 if(version.isNull()){*error="A release não é uma versão estável válida.";return false;}
 if(matches!=1){*error="A release precisa de um único pacote Windows x64 compatível.";return false;}
 if(QVersionNumber::compare(version,stableVersion(current))<=0)return true;
 *release=candidate;return true;
#else
 const auto version=stableVersion(tag);
 if(root["draft"].toBool()||root["prerelease"].toBool()||version.isNull()){*error="A release não é uma versão estável válida.";return false;}
 if(QVersionNumber::compare(version,stableVersion(current))<=0)return true;
 const auto name="sonar-modern-player_"+version.toString()+"_amd64.deb";
 int matches=0;ReleaseUpdate candidate;
 for(const auto &value:root["assets"].toArray()){
  const auto asset=value.toObject();if(asset["name"].toString()!=name)continue;++matches;
  const auto url=QUrl(asset["browser_download_url"].toString());
  const QString expected="/"+repository+"/releases/download/"+tag+"/"+name;
  const auto digest=asset["digest"].toString();const double bytes=asset["size"].toDouble(-1);
  if(url.scheme()!="https"||url.host()!="github.com"||!url.userInfo().isEmpty()||url.port()!=-1||url.hasQuery()||url.hasFragment()||url.path()!=expected||!QRegularExpression("^sha256:[a-fA-F0-9]{64}$").match(digest).hasMatch()||bytes<=0||bytes>512*1024*1024||bytes!=qint64(bytes)){
   *error="Pacote da release sem URL, tamanho ou SHA-256 válido.";return false;
  }
  candidate={version.toString(),name,notes,published,url,QUrl("https://github.com/"+repository+"/releases/tag/"+tag),digest.mid(7).toLatin1().toLower(),qint64(bytes)};
 }
 if(matches!=1){*error="A release precisa de um único pacote Linux amd64 compatível.";return false;}
 *release=candidate;return true;
#endif
}
bool UpdateService::parseReleases(const QByteArray &json,const QString &repository,const QString &current,ReleaseUpdate *release,QString *error){
 *release={};error->clear();QJsonParseError parseError;const auto document=QJsonDocument::fromJson(json,&parseError);
 if(parseError.error!=QJsonParseError::NoError||!document.isArray()){*error="Resposta inválida do GitHub.";return false;}
 ReleaseUpdate newest;
 for(const auto &value:document.array()){
  if(!value.isObject()){*error="Resposta inválida do GitHub.";return false;}
  const auto object=value.toObject();if(object["draft"].toBool()||object["prerelease"].toBool())continue;
  #ifdef Q_OS_WIN
  const auto tag=object["tag_name"].toString();
  bool installer=false;
  for(const auto &asset:object["assets"].toArray()){
   const auto name=asset.toObject()["name"].toString();
   if(isWindowsInstaller(name)){installer=true;break;}
  }
  if(!installer)continue;
  QVersionNumber version=stableVersion(tag);
  if(version.isNull())for(const auto &asset:object["assets"].toArray()){const auto name=asset.toObject()["name"].toString();if(isWindowsInstaller(name)){version=assetVersion(name);break;}}
  if(version.isNull())continue;
  #else
  bool linuxAsset=false;
  for(const auto &asset:object["assets"].toArray()){
   const auto name=asset.toObject()["name"].toString();
   if(name.startsWith("sonar-modern-player_")&&name.endsWith("_amd64.deb")){linuxAsset=true;break;}
  }
  if(!linuxAsset)continue;
  #endif
  ReleaseUpdate candidate;
  if(!parseRelease(QJsonDocument(object).toJson(QJsonDocument::Compact),repository,current,&candidate,error))return false;
  if(!candidate.version.isEmpty()&&(newest.version.isEmpty()||QVersionNumber::compare(stableVersion(candidate.version),stableVersion(newest.version))>0))newest=candidate;
 }
 *release=newest;return true;
}
QNetworkRequest UpdateService::request(const QUrl &url)const{
 QNetworkRequest result(url);result.setRawHeader("User-Agent","SonarLinuxPlayer/" SONAR_VERSION);result.setRawHeader("Accept","application/vnd.github+json");result.setTransferTimeout(30000);result.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::NoLessSafeRedirectPolicy);return result;
}
void UpdateService::setRepository(QString value){
 const auto normalized=normalizeRepository(value);
 if(!value.trimmed().isEmpty()&&normalized.isEmpty()){m_status="Informe o repositório como dono/projeto ou URL do GitHub.";emit changed();return;}
 if(m_repository==normalized)return;cancel();m_repository=normalized;m_release={};m_downloaded.clear();m_status.clear();emit changed();}
void UpdateService::setAutomatic(bool value){if(m_automatic==value)return;m_automatic=value;emit changed();}
void UpdateService::cancel(){if(m_reply){auto reply=m_reply;m_reply=nullptr;disconnect(reply,nullptr,this,nullptr);reply->abort();reply->deleteLater();}m_file.reset();m_json.clear();m_sidecar.clear();m_status="Operação cancelada.";emit changed();}
void UpdateService::fail(QString status){m_status=std::move(status);m_file.reset();m_sidecar.clear();m_progress=0;emit changed();}
void UpdateService::check(){
 if(busy())return;
 if(m_repository.isEmpty()){fail("Configure o repositório GitHub para buscar atualizações.");return;}
#ifdef Q_OS_WIN
 if(QSysInfo::buildCpuArchitecture()!="x86_64"){fail("Atualizações disponíveis apenas para Windows x64.");return;}
#else
 if(QSysInfo::buildCpuArchitecture()!="x86_64"){fail("Atualizações disponíveis apenas para Linux amd64.");return;}
#endif
 m_release={};m_downloaded.clear();m_json.clear();m_status="Buscando atualização…";
 fetchPage(1);
}
void UpdateService::fetchPage(int page){
 m_json.clear();
 auto *reply=m_transport->get(request(QUrl("https://api.github.com/repos/"+m_repository+"/releases?per_page=100&page="+QString::number(page))));m_reply=reply;reply->setReadBufferSize(64*1024);
 connect(reply,&QIODevice::readyRead,this,[this,reply]{if(m_reply!=reply)return;auto bytes=reply->readAll();if(m_json.size()+bytes.size()>2*1024*1024){reply->abort();return;}m_json+=bytes;});
 connect(reply,&QNetworkReply::finished,this,[this,reply,page]{
  if(m_reply!=reply){reply->deleteLater();return;}m_reply=nullptr;reply->deleteLater();
  if(reply->error()!=QNetworkReply::NoError){m_release={};fail(reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()==404?"Repositório público não encontrado.":"Não foi possível consultar o GitHub. Tente novamente.");return;}
  QString error;ReleaseUpdate candidate;
  if(!parseReleases(m_json,m_repository,QString::fromLatin1(SONAR_VERSION),&candidate,&error)){m_release={};fail(error);return;}
  if(!candidate.version.isEmpty()&&(m_release.version.isEmpty()||QVersionNumber::compare(stableVersion(candidate.version),stableVersion(m_release.version))>0))m_release=candidate;
  // Follow GitHub pagination without accepting a server-provided transport URL.
  // Bound total work; report incomplete coverage rather than claim no updates.
  if(reply->rawHeader("Link").contains("rel=\"next\"")){
   if(page>=5){m_release={};fail("A busca atingiu 500 releases. Verifique as releases Windows no GitHub.");return;}
   fetchPage(page+1);return;
  }
  m_status=available()?"Nova versão disponível: "+m_release.version:"Nenhuma atualização Windows disponível.";emit changed();
 });emit changed();
}

void UpdateService::download(){
 if(busy()||!available())return;
 const auto folder=sonarPath(QStandardPaths::CacheLocation)+"/updates/"+m_release.version;
 if(!QDir().mkpath(folder)){fail("Não foi possível criar a pasta de atualização.");return;}
 m_file=std::make_unique<QSaveFile>(folder+"/"+m_release.fileName);
 if(!m_file->open(QIODevice::WriteOnly)){fail("Não foi possível gravar a atualização.");return;}
 m_hash.reset();m_sidecar.clear();m_received=0;m_progress=0;m_downloaded.clear();m_status="Baixando atualização…";
 auto *reply=m_transport->get(request(m_release.downloadUrl));m_reply=reply;reply->setReadBufferSize(64*1024);
 connect(reply,&QIODevice::readyRead,this,[this,reply]{
  if(m_reply!=reply||!m_file)return;auto bytes=reply->readAll();m_received+=bytes.size();
  if(m_received>m_release.size||m_file->write(bytes)!=bytes.size()){reply->abort();return;}
  m_hash.addData(bytes);m_progress=double(m_received)/m_release.size;emit changed();
 });
 connect(reply,&QNetworkReply::finished,this,[this,reply]{
  if(m_reply!=reply){reply->deleteLater();return;}m_reply=nullptr;reply->deleteLater();
  if(reply->error()!=QNetworkReply::NoError||m_received!=m_release.size||m_hash.result().toHex()!=m_release.sha256){fail("Download incompleto ou SHA-256 divergente. Nenhum pacote foi instalado.");return;}
  const QString fileHash=QString::fromLatin1(m_hash.result().toHex());
#ifdef Q_OS_WIN
  fetchSidecar(fileHash);
#else
  commitDownload();
#endif
 });emit changed();
}
void UpdateService::commitDownload(){
 const auto name=m_file->fileName();if(!m_file->commit()){fail("Não foi possível salvar o pacote verificado.");return;}
 m_file.reset();m_downloaded=name;m_status="Pacote verificado. Abra o instalador para concluir a atualização.";emit changed();}
void UpdateService::fetchSidecar(const QString &fileHash){
 QUrl sidecarUrl=m_release.downloadUrl;sidecarUrl.setPath(sidecarUrl.path()+".sha256");
 if(sidecarUrl.scheme()!="https"||sidecarUrl.host()!="github.com"){fail("Checksum oficial indisponível. A atualização não foi instalada.");return;}
 m_sidecar.clear();
 auto *reply=m_transport->get(request(sidecarUrl));m_reply=reply;
 connect(reply,&QIODevice::readyRead,this,[this,reply]{if(m_reply!=reply)return;const auto room=4097-m_sidecar.size();if(room<=0)return;m_sidecar+=reply->readAll().left(room);});
 connect(reply,&QNetworkReply::finished,this,[this,reply,fileHash]{
  if(m_reply!=reply){reply->deleteLater();return;}m_reply=nullptr;reply->deleteLater();
  if(reply->error()!=QNetworkReply::NoError){fail("Checksum oficial indisponível. A atualização não foi instalada.");return;}
  const auto text=QString::fromUtf8(m_sidecar).trimmed();
  const auto parts=text.isEmpty()?QStringList():text.split(QRegularExpression("\\s+"));
  const bool shape=parts.size()>=1&&parts.size()<=2&&QRegularExpression("^[a-fA-F0-9]{64}$").match(parts.value(0)).hasMatch()&&(parts.size()<2||parts.at(1)==m_release.fileName);
  const auto token=parts.isEmpty()?QString():parts.first().toLower();
  if(!shape||token!=QString::fromLatin1(m_release.sha256)||token!=fileHash){fail("Checksum oficial inválido ou inconsistente. A atualização não foi instalada.");return;}
  commitDownload();});
 emit changed();}
void UpdateService::install(){
 if(m_downloaded.isEmpty()||busy())return;
 // Revalidate the retained local package before handing it to the system installer.
 QFile file(m_downloaded);QCryptographicHash hash(QCryptographicHash::Sha256);
 if(!file.open(QIODevice::ReadOnly)||file.size()!=m_release.size||!hash.addData(&file)||hash.result().toHex()!=m_release.sha256){m_downloaded.clear();fail("O pacote local mudou. Baixe novamente.");return;}
#ifdef Q_OS_WIN
 // F4 handoff: the native helper receives the verified package and shuts the
 // player down gracefully ~1s after the helper process was created. A creation
 // failure keeps the player running (fail path above); Linux keeps the
 // system-installer behavior unchanged (see #else below).
 QString handoffError;
 if(!UpdateHandoff::start(m_downloaded,m_release.version,QString::fromLatin1(m_release.sha256),[](){QTimer::singleShot(1000,qApp,[](){qApp->quit();});},&handoffError)){fail(handoffError);return;}
 m_status="Helper de atualização iniciado. O Sonar será fechado em instantes.";
 emit changed();
#else
 if(!QDesktopServices::openUrl(QUrl::fromLocalFile(m_downloaded)))fail("Não foi possível abrir o instalador do sistema.");
#endif
}
void UpdateService::openRelease(){if(available())QDesktopServices::openUrl(m_release.releaseUrl);}