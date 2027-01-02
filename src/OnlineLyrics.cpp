#include "ProfilePaths.h"
#include "OnlineLyrics.h"
#include "LocalLyrics.h"
#include <QUrlQuery>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QDateTime>
#include <cmath>
#include <QTimer>

namespace {
constexpr int maxResponse=2*1024*1024;
QString clean(QString text){text.remove(QRegularExpression("[\\x00-\\x1f\\x7f]"));return text.simplified().left(300);}
QString normalize(QString text){
 text=text.normalized(QString::NormalizationForm_KD).toCaseFolded();text.remove(QRegularExpression("\\p{M}"));
 text.replace(QRegularExpression("[^\\p{L}\\p{N}]+")," ");return text.simplified();
}
QString titleKey(QString text){
 // Ignore release-master annotations, but retain live/acoustic/remix distinctions.
 text.remove(QRegularExpression(R"(\s*[\(\[][^\)\]]*\bremaster(?:ed)?\b[^\)\]]*[\)\]])",QRegularExpression::CaseInsensitiveOption));
 text.remove(QRegularExpression(R"(\s*-\s*(?:\d{4}\s+)?remaster(?:ed)?(?:\s+\d{4})?\s*$)",QRegularExpression::CaseInsensitiveOption));return normalize(text);
}
}
OnlineLyrics::OnlineLyrics(QObject *parent,const QUrl &base,const QString &directory):QObject(parent),m_base(base),m_cache(directory.isEmpty()?sonarPath(QStandardPaths::CacheLocation)+"/lyrics-v1":directory){}
QVariantMap OnlineLyrics::prepare(const QVariantMap &metadata){
 auto artist=clean(metadata["artist"].toString());artist.remove(QRegularExpression("\\s*-\\s*Topic$",QRegularExpression::CaseInsensitiveOption));
 auto title=clean(metadata["title"].toString());const auto seconds=metadata["seconds"].toDouble();
 return {{"title",title},{"artist",artist.trimmed()},{"album",clean(metadata["album"].toString())},{"seconds",std::isfinite(seconds)&&seconds>0?std::round(seconds):0}};
}
QJsonObject OnlineLyrics::select(const QJsonArray &candidates,const QVariantMap &metadata){
 const auto query=prepare(metadata);const auto title=titleKey(query["title"].toString()),artist=normalize(query["artist"].toString());const auto duration=query["seconds"].toDouble();
 QJsonObject best;double bestScore=-1;
 for(const auto &value:candidates){if(!value.isObject())continue;auto record=value.toObject();
  if(titleKey(record["trackName"].toString())!=title||normalize(record["artistName"].toString())!=artist)continue;
  const auto seconds=record["duration"].toDouble();const double delta=std::abs(seconds-duration);const bool timed=duration>0&&seconds>0&&delta<=3;
  if(duration>0&&seconds>0&&delta>qMax(10.0,duration*0.05))continue;
  if(record["syncedLyrics"].toString().toUtf8().size()>1024*1024||record["plainLyrics"].toString().toUtf8().size()>1024*1024)continue;
  if(!timed)record["syncedLyrics"]=QJsonValue();
  if(record["syncedLyrics"].toString().trimmed().isEmpty()&&record["plainLyrics"].toString().trimmed().isEmpty()&&!record["instrumental"].toBool())continue;
  const double score=(timed?100:0)+(!record["syncedLyrics"].toString().isEmpty()?30:0)+(normalize(record["albumName"].toString())==normalize(query["album"].toString())?10:0)-(duration>0?delta:0);
  if(score>bestScore){best=record;bestScore=score;}
 }
 return best;
}
void OnlineLyrics::cancel(){++m_generation;if(m_reply){auto reply=m_reply;m_reply=nullptr;reply->abort();reply->deleteLater();}}
QString OnlineLyrics::cachePath() const {const auto key=QCryptographicHash::hash(QJsonDocument::fromVariant(m_metadata).toJson(QJsonDocument::Compact),QCryptographicHash::Sha256).toHex();return m_cache+"/"+QString::fromLatin1(key)+".json";}
void OnlineLyrics::lookup(const QVariantMap &metadata,bool bypass){
 cancel();m_metadata=prepare(metadata);const auto artist=normalize(m_metadata["artist"].toString());
 if(m_metadata["title"].toString().isEmpty()||artist.isEmpty()||artist=="artista desconhecido"||artist=="unknown artist"){
  emit completed({{"status","missing"},{"message","A busca online precisa do título e do artista da música."}});return;
 }
 if(!bypass){QFile file(cachePath());if(file.open(QIODevice::ReadOnly)&&file.size()<=maxResponse){const auto record=QJsonDocument::fromJson(file.readAll()).object();const auto selected=select(QJsonArray{record},m_metadata);if(!selected.isEmpty()){finish(selected,true);return;}}}
 if(QDateTime::currentSecsSinceEpoch()<m_retryAfter){fail("O serviço pediu uma pausa. Tente novamente em alguns instantes.");return;}
 request(false,m_generation);
}
void OnlineLyrics::fail(const QString &message){emit completed({{"status","error"},{"message",message}});}
void OnlineLyrics::request(bool search,quint64 generation){
 auto url=m_base.resolved(QUrl(search?"search":"get"));QUrlQuery query;query.addQueryItem("track_name",search?titleKey(m_metadata["title"].toString()):m_metadata["title"].toString());query.addQueryItem("artist_name",m_metadata["artist"].toString());
 if(!search){if(!m_metadata["album"].toString().isEmpty())query.addQueryItem("album_name",m_metadata["album"].toString());if(m_metadata["seconds"].toDouble()>0)query.addQueryItem("duration",QString::number(m_metadata["seconds"].toInt()));}
 url.setQuery(query);QNetworkRequest req(url);req.setRawHeader("User-Agent","SonarPlayer/0.1 (desktop; on-demand lyrics)");req.setRawHeader("Accept","application/json");req.setTransferTimeout(15000);req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::SameOriginRedirectPolicy);
 auto *reply=m_network.get(req);m_reply=reply;reply->setReadBufferSize(maxResponse+1);
 QTimer::singleShot(18000,reply,[reply]{if(!reply->isFinished())reply->abort();});
 connect(reply,&QIODevice::readyRead,this,[reply]{if(reply->bytesAvailable()>maxResponse){reply->setProperty("oversized",true);reply->abort();}});
 connect(reply,&QNetworkReply::finished,this,[this,reply,search,generation]{
  reply->deleteLater();if(generation!=m_generation)return;m_reply=nullptr;
  const int status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
  if(reply->property("oversized").toBool()){fail("A resposta do serviço de letras excedeu o limite permitido.");return;}
  if(status==429||status==503){bool ok=false;auto seconds=reply->rawHeader("Retry-After").toInt(&ok);m_retryAfter=QDateTime::currentSecsSinceEpoch()+(ok?qBound(1,seconds,3600):60);fail("Serviço de letras ocupado. Tente novamente mais tarde.");return;}
  if(status==404||status==204){if(!search){request(true,generation);return;}emit completed({{"status","missing"},{"message","Nenhuma letra compatível encontrada no LRCLIB."}});return;}
  if(reply->error()!=QNetworkReply::NoError){fail("Não foi possível consultar o LRCLIB. Verifique a conexão e clique em ↻ para tentar novamente.");return;}
  const auto bytes=reply->readAll();if(bytes.size()>maxResponse){fail("Resposta de letras muito grande.");return;}
  QJsonParseError error;const auto doc=QJsonDocument::fromJson(bytes,&error);
  if(error.error!=QJsonParseError::NoError||(search?!doc.isArray():!doc.isObject())){fail("O serviço de letras retornou uma resposta inválida.");return;}
  const auto selected=select(search?doc.array():QJsonArray{doc.object()},m_metadata);
  if(selected.isEmpty()){if(!search){request(true,generation);return;}emit completed({{"status","missing"},{"message","Nenhuma letra compatível com esta versão da música foi encontrada."}});return;}
  finish(selected);
 });
}
void OnlineLyrics::finish(const QJsonObject &record,bool cached){
 QVariantMap result;
 if(record["instrumental"].toBool())result={{"status","instrumental"},{"message","Esta faixa está marcada como instrumental no LRCLIB."}};
 else {
  const auto synced=record["syncedLyrics"].toString();if(!synced.trimmed().isEmpty())result=LyricsFile::parse(synced.toUtf8(),true);
  if(result["status"]!="ready"&&!record["plainLyrics"].toString().trimmed().isEmpty())result=LyricsFile::parse(record["plainLyrics"].toString().toUtf8(),false);
  if(result["status"]!="ready"){fail("A letra encontrada não pôde ser lida.");return;}
 }
 result["fileName"]=cached?"LRCLIB · cache":"LRCLIB";
 if(!cached&&QDir().mkpath(m_cache)){
  QSaveFile file(cachePath());const auto bytes=QJsonDocument(record).toJson(QJsonDocument::Compact);if(file.open(QIODevice::WriteOnly)&&file.write(bytes)==bytes.size())file.commit();
  const auto entries=QDir(m_cache).entryInfoList({"*.json"},QDir::Files,QDir::Time);for(int i=200;i<entries.size();++i)QFile::remove(entries[i].absoluteFilePath());
 }
 emit completed(result);
}
