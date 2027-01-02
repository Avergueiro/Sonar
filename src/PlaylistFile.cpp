#include "PlaylistFile.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStringDecoder>
#include <QUrl>
#include <algorithm>

namespace {
// Paths are resolved against the playlist, never against the process directory.
QUrl localUrl(const QString &text,const QDir &base){
 if(text.isEmpty()||text.contains(QChar::Null)||text.contains('\n')||text.contains('\r'))return {};
 const QUrl url(text);
 QString path;
 if(url.scheme().isEmpty())path=text;
 else if(url.isLocalFile()&&(url.host().isEmpty()||url.host()=="localhost"))path=url.path(QUrl::FullyDecoded);
 else return {};
 return QUrl::fromLocalFile(QDir::cleanPath(base.absoluteFilePath(path)));
}
QString oneLine(QString text){return text.replace('\r',' ').replace('\n',' ');}
}
PlaylistFile::Result PlaylistFile::read(const QString &path){
 Result result;QFile file(path);
 if(!file.open(QIODevice::ReadOnly)){result.error=file.errorString();return result;}
 constexpr qint64 limit=32*1024*1024;
 if(file.size()>limit){result.error="Playlist maior que o limite de 32 MiB.";return result;}
 const auto bytes=file.read(limit+1);
 if(file.error()!=QFile::NoError||bytes.size()>limit){result.error="Não foi possível ler a playlist completa.";return result;}
 const QDir base=QFileInfo(path).absoluteDir();const auto suffix=QFileInfo(path).suffix().toLower();
 auto append=[&](QVariantMap track,const QString &location){
  const auto url=localUrl(location,base);if(url.isEmpty()){++result.skipped;return;}
  QVariantMap safe{{"fileUrl",url}};
  for(const auto &key:{"title","artist","album"})if(track.contains(key))safe[key]=track[key].toString();
  for(const auto &key:{"seconds","year","trackNumber"})if(track.contains(key))safe[key]=qMax(0,track[key].toInt());
  result.tracks.append(safe);
 };
 if(suffix=="json"){
  QJsonParseError parse;const auto doc=QJsonDocument::fromJson(bytes,&parse);const auto object=doc.object();
  if(parse.error!=QJsonParseError::NoError||!doc.isObject()||object["format"]!="sonar-playlist"||object["version"].toDouble()!=1||!object["tracks"].isArray()){
   result.error="Playlist Sonar inválida ou versão não suportada.";return result;
  }
  if(object["tracks"].toArray().size()>100000){result.error="Playlist excede 100.000 entradas.";return result;}
  for(const auto &entry:object["tracks"].toArray()){
   if(!entry.isObject()){result.error="Entrada inválida na playlist Sonar.";result.tracks.clear();return result;}
   const auto track=entry.toObject();append(track.toVariantMap(),track["fileUrl"].toString());
  }
 }else if(suffix=="m3u"||suffix=="m3u8"){
  QStringDecoder decoder(QStringDecoder::Utf8);QString text=decoder(bytes);
  if(decoder.hasError()){
   if(suffix=="m3u8"){result.error="M3U8 precisa estar codificado em UTF-8.";return result;}
   text=QString::fromLatin1(bytes);
  }
  if(text.startsWith(QChar(0xfeff)))text.remove(0,1);
  QVariantMap info;int entries=0;
  for(const auto &raw:text.split('\n')){
   QString line=raw;if(line.endsWith('\r'))line.chop(1);if(line.trimmed().isEmpty())continue;
   if(line.startsWith("#EXTINF:")){
    info.clear();const auto comma=line.indexOf(',');if(comma>=0){bool ok=false;const auto seconds=line.mid(8,comma-8).toDouble(&ok);if(ok&&seconds>=0&&seconds<2147483647)info["seconds"]=int(seconds);info["title"]=line.mid(comma+1);}continue;
   }
   if(line.startsWith('#'))continue;
   if(++entries>100000){result.error="Playlist excede 100.000 entradas.";result.tracks.clear();return result;}
   append(info,line);info.clear();
  }
 }else result.error="Formato não suportado. Use .sonar.json, .m3u ou .m3u8.";
 if(result.error.isEmpty()&&result.tracks.isEmpty()&&result.skipped)result.error="A playlist não contém caminhos locais utilizáveis.";
 return result;
}
bool PlaylistFile::write(const QString &path,const QVariantList &tracks,QString *error){
 if(error)error->clear();QByteArray bytes;const auto suffix=QFileInfo(path).suffix().toLower();
 if(suffix=="m3u"||suffix=="m3u8"){
  QString text="#EXTM3U\n";const QDir base=QFileInfo(path).absoluteDir();
  for(const auto &entry:tracks){const auto track=entry.toMap();const auto url=track["fileUrl"].toUrl();
   if(!url.isLocalFile()||url.toLocalFile().contains('\n')||url.toLocalFile().contains('\r')){if(error)*error="M3U requer faixas com caminhos locais válidos.";return false;}
   auto title=track["title"].toString();if(!track["artist"].toString().isEmpty())title=track["artist"].toString()+" - "+title;
   auto relative=base.relativeFilePath(url.toLocalFile());if(!relative.startsWith('.'))relative="./"+relative;
   text+="#EXTINF:"+QString::number(track["seconds"].toInt()>0?track["seconds"].toInt():-1)+","+oneLine(title)+"\n"+relative+"\n";
  }
  bytes=text.toUtf8();
 }else if(suffix=="json"){
  const QJsonObject document{{"format","sonar-playlist"},{"version",1},{"simulated",std::all_of(tracks.begin(),tracks.end(),[](const QVariant &track){return track.toMap()["fileUrl"].toUrl().isEmpty();})},{"tracks",QJsonArray::fromVariantList(tracks)}};
  bytes=QJsonDocument(document).toJson(QJsonDocument::Indented);
 }else {if(error)*error="Use a extensão .sonar.json, .m3u ou .m3u8.";return false;}
 QSaveFile file(path);if(!file.open(QIODevice::WriteOnly)){if(error)*error=file.errorString();return false;}
 if(file.write(bytes)!=bytes.size()||!file.commit()){if(error)*error=file.errorString();return false;}return true;
}
