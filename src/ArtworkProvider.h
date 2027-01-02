#pragma once
#include "TagLibPath.h"
#include "ProfilePaths.h"
#include <taglib/taglib.h>
#include <QQuickImageProvider>
#include <QCryptographicHash>
#include <QStandardPaths>
#include <QFileInfo>
#include <QDateTime>
#include <QDir>
#include <QImageReader>
#include <QBuffer>
#include <QSaveFile>
#include <QMutex>
#include <QMutexLocker>
#include <taglib/fileref.h>
#include <taglib/tfilestream.h>
#if TAGLIB_MAJOR_VERSION >= 2
#include <taglib/tvariant.h>
#endif
#include <taglib/tbytevector.h>
#if TAGLIB_MAJOR_VERSION < 2
#include <taglib/mpegfile.h>
#include <taglib/wavfile.h>
#include <taglib/flacfile.h>
#include <taglib/vorbisfile.h>
#include <taglib/opusfile.h>
#include <taglib/mp4file.h>
#include <taglib/mp4tag.h>
#include <taglib/mp4coverart.h>
#include <taglib/attachedpictureframe.h>
#include <taglib/id3v2tag.h>
#endif
// Qt runs ForceAsynchronousImageLoading requests away from the GUI thread.
// Only instantiated, visible list delegates request a thumbnail. Never write tags.
class ArtworkProvider final : public QQuickImageProvider {
public:
 explicit ArtworkProvider(const QString &cacheRoot={}):QQuickImageProvider(Image,ForceAsynchronousImageLoading),root(cacheRoot.isEmpty()?sonarPath(QStandardPaths::CacheLocation)+"/artwork-v1":cacheRoot){}
 QImage requestImage(const QString &id,QSize *size,const QSize &) override {
  QMutexLocker lock(&mutex);
  const auto path=QString::fromUtf8(QByteArray::fromBase64(id.section('/',0,0).toLatin1(),QByteArray::Base64UrlEncoding));
  QFileInfo info(path);
  const int edge=id.endsWith("/full")?1024:id.endsWith("/preview")?320:96;
  const auto key=QCryptographicHash::hash((info.absoluteFilePath()+"|"+QString::number(info.size())+"|"+QString::number(info.lastModified().toMSecsSinceEpoch())+(edge==1024?"|full1024":edge==320?"|preview320":"")).toUtf8(),QCryptographicHash::Sha256).toHex();
  const auto target=root+"/"+QString::fromLatin1(key)+".png";
  QImage image(target);
  if(image.isNull()){
   if(info.isFile()){
    TagLibPath name(path);TagLib::FileStream stream(name.data(),true);TagLib::FileRef file(&stream,false);
    QList<TagLib::ByteVector> pictures;
    auto appendPicture=[&](const TagLib::ByteVector &bytes){if(!bytes.isEmpty()&&bytes.size()<=16*1024*1024&&pictures.size()<64)pictures.append(bytes);};
#if TAGLIB_MAJOR_VERSION >= 2
    if(!file.isNull())for(const auto &picture:file.file()->complexProperties("PICTURE"))appendPicture(picture["data"].toByteVector());
#else
    // TagLib 1.x exposes artwork through format-specific tags.
    if(!file.isNull()){
     TagLib::ID3v2::Tag *id3=nullptr;
     if(auto *mpeg=dynamic_cast<TagLib::MPEG::File*>(file.file()))id3=mpeg->ID3v2Tag();
     if(auto *wav=dynamic_cast<TagLib::RIFF::WAV::File*>(file.file()))id3=wav->ID3v2Tag();
     if(id3)for(auto *frame:id3->frameList("APIC"))if(auto *picture=dynamic_cast<TagLib::ID3v2::AttachedPictureFrame*>(frame))appendPicture(picture->picture());
     if(auto *flac=dynamic_cast<TagLib::FLAC::File*>(file.file()))for(auto *picture:flac->pictureList())appendPicture(picture->data());
     TagLib::Ogg::XiphComment *xiph=nullptr;
     if(auto *vorbis=dynamic_cast<TagLib::Ogg::Vorbis::File*>(file.file()))xiph=vorbis->tag();
     if(auto *opus=dynamic_cast<TagLib::Ogg::Opus::File*>(file.file()))xiph=opus->tag();
     if(xiph)for(auto *picture:xiph->pictureList())appendPicture(picture->data());
     if(auto *mp4=dynamic_cast<TagLib::MP4::File*>(file.file()))for(const auto &picture:mp4->tag()->item("covr").toCoverArtList())appendPicture(picture.data());
    }
#endif
    for(const auto &bytes:pictures){
     QByteArray data(bytes.data(),int(bytes.size()));QBuffer buffer(&data);buffer.open(QIODevice::ReadOnly);QImageReader reader(&buffer);reader.setAutoTransform(true);
     const auto original=reader.size();if(!original.isValid()||qint64(original.width())*original.height()>64000000)continue;
     reader.setScaledSize(original.scaled(edge,edge,Qt::KeepAspectRatio));image=reader.read();
     if(!image.isNull()){image=image.scaled(edge,edge,Qt::KeepAspectRatio,Qt::SmoothTransformation);break;}
    }
    if(image.isNull())for(const auto &name:{"cover.jpg","folder.jpg","cover.png","folder.png"}){
     QImageReader reader(info.absolutePath()+"/"+name);const auto original=reader.size();if(!original.isValid()||qint64(original.width())*original.height()>64000000)continue;
     reader.setScaledSize(original.scaled(edge,edge,Qt::KeepAspectRatio));image=reader.read();if(!image.isNull())break;
    }
   }
   if(image.isNull()){image=QImage(1,1,QImage::Format_ARGB32);image.fill(Qt::transparent);}
   if(QDir().mkpath(root)){QSaveFile output(target);if(output.open(QIODevice::WriteOnly)&&image.save(&output,"PNG"))output.commit();}
   // Bound generated disk cache to 128 MiB; oldest generated files go first.
   if(++writes%32==1){const auto files=QDir(root).entryInfoList({"*.png"},QDir::Files,QDir::Time|QDir::Reversed);qint64 bytes=0;for(const auto &f:files)bytes+=f.size();for(const auto &f:files){if(bytes<=128*1024*1024)break;if(QFile::remove(f.absoluteFilePath()))bytes-=f.size();}}
  }
  if(size)*size=image.size();return image;
 }
private:QString root;QMutex mutex;int writes=0;
};
