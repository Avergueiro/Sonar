#include "TagLibPath.h"
#include "LocalLyrics.h"
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QRegularExpression>
#include <QStringDecoder>
#include <algorithm>
#include <taglib/fileref.h>
#include <taglib/tpropertymap.h>
#include <taglib/mpegfile.h>
#include <taglib/id3v2tag.h>
#include <taglib/unsynchronizedlyricsframe.h>
#include <taglib/synchronizedlyricsframe.h>
#include <cmath>

namespace {
QVariantMap failure(const QString &message){return {{"status","error"},{"message",message}};}
constexpr int maxBytes=1024*1024,maxLines=10000;
}
QVariantMap LyricsFile::parse(const QByteArray &bytes,bool synced){
 if(bytes.size()>maxBytes)return failure("Arquivo de letras maior que 1 MiB.");
 QString text;
 if(bytes.startsWith("\xff\xfe")){QStringDecoder decoder(QStringDecoder::Utf16LE);text=decoder(bytes);}
 else if(bytes.startsWith("\xfe\xff")){QStringDecoder decoder(QStringDecoder::Utf16BE);text=decoder(bytes);}
 else {QStringDecoder decoder(QStringDecoder::Utf8);text=decoder(bytes);if(decoder.hasError())text=QString::fromLatin1(bytes);}
 if(text.startsWith(QChar(0xfeff)))text.remove(0,1);
 if(text.contains(QChar::Null))return failure("O arquivo não contém texto de letras válido.");
 text.replace("\r\n","\n");text.replace('\r','\n');
 const auto rawLines=text.split('\n');if(rawLines.size()>maxLines)return failure("Arquivo de letras excede 10.000 linhas.");
 QVariantList lines;
 if(!synced){
  if(text.trimmed().isEmpty())return failure("O arquivo de letras está vazio.");
  for(const auto &line:rawLines)lines.append(QVariantMap{{"text",line},{"seconds",0.0}});
 }else {
  struct Line{qint64 time;QString text;};QList<Line> parsed;qint64 offset=0;
  const QRegularExpression stamp(R"(^\[(\d{1,6}):([0-5]\d)(?:[\.:](\d{1,3}))?\])");
  const QRegularExpression offsetTag(R"(^\[offset:([+-]?\d{1,9})\]$)",QRegularExpression::CaseInsensitiveOption);
  const QRegularExpression wordStamp(R"(<\d{1,6}:[0-5]\d(?:[\.:]\d{1,3})?>)");
  for(auto line:rawLines){
   line=line.trimmed();const auto adjustment=offsetTag.match(line);if(adjustment.hasMatch()){offset=adjustment.captured(1).toLongLong();continue;}
   QList<qint64> times;
   while(true){const auto match=stamp.match(line);if(!match.hasMatch())break;
    auto fraction=match.captured(3);const qint64 ms=fraction.isEmpty()?0:fraction.leftJustified(3,'0').toInt();
    times.append((match.captured(1).toLongLong()*60+match.captured(2).toInt())*1000+ms);line.remove(0,match.capturedLength());
    if(times.size()+parsed.size()>maxLines)return failure("Arquivo LRC excede 10.000 marcações.");
   }
   // Enhanced word timestamps are rendered as ordinary line-synchronized lyrics.
   line.remove(wordStamp);for(auto time:times)parsed.append({time,line.trimmed()});
  }
  if(parsed.isEmpty())return failure("Nenhuma marcação de tempo válida no arquivo LRC.");
  // A positive LRC offset advances the lyric relative to the audio.
  for(auto &line:parsed)line.time=qMax(qint64(0),line.time-offset);
  std::stable_sort(parsed.begin(),parsed.end(),[](const Line &a,const Line &b){return a.time<b.time;});
  qint64 previous=-1;
  for(const auto &line:parsed){
   if(line.time==previous){auto value=lines.last().toMap();const auto old=value["text"].toString();if(!line.text.isEmpty()&&line.text!=old)value["text"]=old.isEmpty()?line.text:old+"\n"+line.text;lines.last()=value;}
   else {lines.append(QVariantMap{{"text",line.text},{"seconds",line.time/1000.0}});previous=line.time;}
  }
 }
 return {{"status","ready"},{"lines",lines},{"synchronized",synced}};
}
namespace {
QVariantMap embeddedLyrics(const QString &path){
 TagLib::FileRef file(TagLibPath(path).data(),false);
 if(file.isNull()||!file.file())return {};
 if(auto *mpeg=dynamic_cast<TagLib::MPEG::File*>(file.file()))if(auto *tag=mpeg->ID3v2Tag()){
  for(auto *frame:tag->frameList("SYLT")){
   auto *lyrics=dynamic_cast<TagLib::ID3v2::SynchronizedLyricsFrame*>(frame);
   if(!lyrics||lyrics->timestampFormat()!=TagLib::ID3v2::SynchronizedLyricsFrame::AbsoluteMilliseconds||lyrics->type()!=TagLib::ID3v2::SynchronizedLyricsFrame::Lyrics)continue;
   QByteArray text;int count=0;
   for(const auto &line:lyrics->synchedText()){
    if(++count>maxLines)break;
    text+=QString("[%1:%2.%3]%4\n").arg(line.time/60000).arg((line.time/1000)%60,2,10,QChar('0')).arg(line.time%1000,3,10,QChar('0')).arg(QString::fromStdString(line.text.to8Bit(true))).toUtf8();
    if(text.size()>maxBytes)break;
   }
   auto result=LyricsFile::parse(text,true);if(result["status"]=="ready"){result["fileName"]="SYLT";return result;}
  }
  for(auto *frame:tag->frameList("USLT"))if(auto *lyrics=dynamic_cast<TagLib::ID3v2::UnsynchronizedLyricsFrame*>(frame)){
   auto text=QByteArray::fromStdString(lyrics->text().to8Bit(true));
   auto result=LyricsFile::parse(text,true);if(result["status"]!="ready")result=LyricsFile::parse(text,false);
   if(result["status"]=="ready"){result["fileName"]="USLT";return result;}
  }
 }
 const auto properties=file.file()->properties();
 for(const auto &key:{"LYRICS","UNSYNCEDLYRICS","SYNCEDLYRICS"})if(properties.contains(key))for(const auto &value:properties[key]){
  const auto text=QByteArray::fromStdString(value.to8Bit(true));auto result=LyricsFile::parse(text,true);if(result["status"]!="ready")result=LyricsFile::parse(text,false);
  if(result["status"]=="ready"){result["fileName"]=QString::fromLatin1(key);return result;}
 }
 return {};
}
}
QVariantMap LyricsFile::read(const QUrl &source){
 if(!source.isLocalFile())return {{"status","empty"}};
 const auto embedded=embeddedLyrics(source.toLocalFile());if(embedded["status"]=="ready")return embedded;
 const QFileInfo audio(source.toLocalFile());const auto stem=audio.dir().filePath(audio.completeBaseName());
 QString error;
 for(const auto &extension:{".lrc",".LRC",".txt",".TXT"}){
  const auto path=stem+extension;const QFileInfo info(path);if(!info.exists())continue;
  if(!info.isFile()){error="O caminho das letras não é um arquivo regular.";continue;}
  QFile file(path);if(!file.open(QIODevice::ReadOnly)){error="Não foi possível ler o arquivo de letras: "+file.errorString();continue;}
  if(file.size()>maxBytes){error="Arquivo de letras maior que 1 MiB.";continue;}
  const auto bytes=file.read(maxBytes+1);if(file.error()!=QFile::NoError){error=file.errorString();continue;}
  auto result=parse(bytes,QString(extension).compare(".lrc",Qt::CaseInsensitive)==0);
  if(result["status"]=="ready"){result["fileName"]=info.fileName();return result;}
  error=result["message"].toString();
 }
 return error.isEmpty()?QVariantMap{{"status","missing"}}:failure(error);
}
LyricsReader::~LyricsReader(){{QMutexLocker lock(&m_mutex);m_stop=true;m_wake.wakeAll();}wait();}
void LyricsReader::request(const QUrl &source,quint64 generation){QMutexLocker lock(&m_mutex);m_source=source;m_generation=generation;m_pending=true;m_wake.wakeOne();}
void LyricsReader::run(){
 while(true){QUrl source;quint64 generation;
  {QMutexLocker lock(&m_mutex);while(!m_pending&&!m_stop)m_wake.wait(&m_mutex);if(m_stop)return;source=m_source;generation=m_generation;m_pending=false;}
  auto result=LyricsFile::read(source);
  {QMutexLocker lock(&m_mutex);if(m_stop)return;if(m_pending)continue;}
  emit completed(generation,result);
 }
}
LocalLyrics::LocalLyrics(QObject *parent,const QUrl &service,const QString &cacheDirectory):QObject(parent),m_online(nullptr,service,cacheDirectory){
 m_onlineDelay.setSingleShot(true);m_onlineDelay.setInterval(700);
 connect(&m_onlineDelay,&QTimer::timeout,this,[this]{if(!m_onlineEnabled||m_sourceMode=="local"||!m_source.isLocalFile())return;apply({{"status","searching"}});m_online.lookup(m_metadata,m_bypassCache);m_bypassCache=false;});
 connect(&m_online,&OnlineLyrics::completed,this,[this](const QVariantMap &result){if(m_onlineEnabled&&m_sourceMode!="local")apply(result);});
 connect(&m_reader,&LyricsReader::completed,this,[this](quint64 generation,const QVariantMap &result){
  if(generation!=m_generation)return;m_localResult=result;if(m_sourceMode!="online")apply(result);scheduleOnline();
 });
 m_reader.start(QThread::LowPriority);
}
void LocalLyrics::apply(const QVariantMap &result){
 m_lines=result["lines"].toList();m_times.clear();for(const auto &line:m_lines)m_times.append(qRound64(line.toMap()["seconds"].toDouble()*1000));
 m_synchronized=result["synchronized"].toBool();m_status=result["status"].toString();m_message=result["message"].toString();m_fileName=result["fileName"].toString();emit changed();updateActive();
}
void LocalLyrics::scheduleOnline(){
 if(m_onlineEnabled&&m_sourceMode=="online"&&m_source.isLocalFile()&&!m_localResult.isEmpty()){m_online.cancel();apply({{"status","searching"}});m_onlineDelay.start();}
}
void LocalLyrics::setSourceMode(const QString &mode){
 if((mode!="local"&&mode!="online")||mode==m_sourceMode)return;
 m_onlineDelay.stop();m_online.cancel();m_sourceMode=mode;m_bypassCache=mode=="online";emit sourceModeChanged();
 if(mode=="online")scheduleOnline();else apply(m_localResult.isEmpty()?QVariantMap{{"status",m_source.isLocalFile()?"loading":"empty"}}:m_localResult);
}
void LocalLyrics::setMetadata(const QVariantMap &metadata){const auto prepared=OnlineLyrics::prepare(metadata);if(prepared==m_metadata)return;m_metadata=prepared;emit metadataChanged();scheduleOnline();}
void LocalLyrics::setOnlineEnabled(bool enabled){if(enabled==m_onlineEnabled)return;m_onlineEnabled=enabled;emit onlineEnabledChanged();if(enabled){if(m_sourceMode=="online"||(m_status!="ready"&&m_status!="instrumental"))scheduleOnline();}else{m_onlineDelay.stop();m_online.cancel();if(m_status=="searching")apply(m_localResult);}}
void LocalLyrics::setSource(const QUrl &source){if(source==m_source)return;m_onlineDelay.stop();m_online.cancel();m_source=source;emit sourceChanged();reload();m_bypassCache=false;}
void LocalLyrics::reload(){
 m_onlineDelay.stop();m_online.cancel();m_localResult.clear();m_bypassCache=true;
 ++m_generation;m_lines.clear();m_times.clear();m_synchronized=false;m_message.clear();m_fileName.clear();m_status=m_source.isLocalFile()?"loading":"empty";
 emit changed();updateActive();m_reader.request(m_source,m_generation);
}
void LocalLyrics::setPosition(double position){if(!std::isfinite(position))position=0;position=qMax(0.0,position);if(position==m_position)return;m_position=position;emit positionChanged();updateActive();}
void LocalLyrics::updateActive(){
 const auto ms=qint64(qMin(m_position,1.0e12)*1000);
 const int active=m_synchronized?int(std::upper_bound(m_times.begin(),m_times.end(),ms)-m_times.begin())-1:-1;
 if(active!=m_active){m_active=active;emit activeIndexChanged();}
}
