#include "TagLibPath.h"
#include "MetadataReader.h"
#include <taglib/tpropertymap.h>
#include <QElapsedTimer>
#include <QFile>
#include <taglib/fileref.h>
#include <taglib/tfilestream.h>
#include <taglib/tag.h>
#include <taglib/audioproperties.h>
#include <cmath>
MetadataReader::~MetadataReader(){
 {QMutexLocker lock(&m_mutex);requestInterruption();m_available.wakeAll();}
 wait();
}
void MetadataReader::enqueue(const QList<QUrl> &files){QMutexLocker lock(&m_mutex);for(const auto &file:files)m_files.enqueue(file);m_available.wakeOne();}
void MetadataReader::prioritize(const QList<QUrl> &files){
 QMutexLocker lock(&m_mutex);QQueue<QUrl> first;m_urgent.clear();for(const auto &url:files)if(m_files.removeOne(url)){first.enqueue(url);m_urgent.insert(url);}while(!m_files.isEmpty())first.enqueue(m_files.dequeue());m_files.swap(first);m_available.wakeOne();
}
void MetadataReader::setPaused(bool paused){QMutexLocker lock(&m_mutex);m_paused=paused;m_available.wakeOne();}
void MetadataReader::run(){
 QVariantList batch;QElapsedTimer flush;flush.start();
 while(!isInterruptionRequested()){
  QUrl url;bool urgent=false;
  {QMutexLocker lock(&m_mutex);while((m_files.isEmpty()||m_paused)&&!isInterruptionRequested())m_available.wait(&m_mutex);if(isInterruptionRequested())break;url=m_files.dequeue();urgent=m_urgent.remove(url);}
  auto read=[&]{
  QVariantMap result{{"source",url},{"metadataStatus","ready"}};
  const TagLibPath fileName(url.toLocalFile());
  // Metadata inspection never needs a writable handle. Close the stream before
  // publishing the batch, and retry transient opens/reads on this worker only.
  TagLib::FileStream stream(fileName.data(),true);
  TagLib::FileRef file(&stream,true,TagLib::AudioProperties::Fast);
  if(file.isNull()||!file.file()->isValid())result["metadataStatus"]="unreadable";
  else {
   if(auto *tag=file.tag()){
    auto put=[&](const char *key,const TagLib::String &value){if(!value.isEmpty())result[key]=QString::fromUtf8(value.toCString(true));};
    put("title",tag->title());put("artist",tag->artist());put("album",tag->album());put("genre",tag->genre());
    const auto properties=file.file()->properties();
    auto readFirst=[&](const char *key){
     const auto values=properties[key];
     return values.isEmpty()?QString():QString::fromUtf8(values.front().toCString(true)).trimmed();
    };
    result["albumArtist"]=readFirst("ALBUMARTIST");
    // A multi-valued credit remains one credit until artist roles are modeled.
    const auto artistIds=properties["MUSICBRAINZ_ARTISTID"];
    result["artistMusicBrainzId"]=artistIds.size()==1?readFirst("MUSICBRAINZ_ARTISTID"):QString();
    result["releaseMusicBrainzId"]=readFirst("MUSICBRAINZ_ALBUMID");
    const int disc=readFirst("DISCNUMBER").section('/',0,0).toInt();
    result["discNumber"]=disc>0?disc:0;
    result["extendedTags"]=true;
    if(tag->year())result["year"]=tag->year();if(tag->track())result["trackNumber"]=tag->track();
   }
   if(auto *audio=file.audioProperties();audio && audio->sampleRate()>0){
    result["seconds"]=int(std::ceil(audio->lengthInMilliseconds()/1000.0));
    if(audio->bitrate()>0)result["bitrate"]=audio->bitrate()*1000;
    if(audio->sampleRate()>0)result["sampleRate"]=audio->sampleRate();
    if(audio->channels()>0)result["channels"]=audio->channels();
   }else result["metadataStatus"]="unreadable";
  }
  return result;
  };
  auto result=read();
  for(unsigned long delay:{20UL,80UL}){
   if(result["metadataStatus"]=="ready"||isInterruptionRequested())break;
   QThread::msleep(delay);if(isInterruptionRequested())break;
   result=read();
  }
  if(isInterruptionRequested())break;
  batch.append(result);
  if(!urgent)QThread::msleep(3);
  bool empty;{QMutexLocker lock(&m_mutex);empty=m_files.isEmpty();}
  if(empty||batch.size()>=64||flush.elapsed()>=200){emit batchReady(batch);batch.clear();flush.restart();}
 }
}
