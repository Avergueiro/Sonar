#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include "FileIdentity.h"
#include "Catalog.h"
#include "ProfilePaths.h"
#include "PlaylistFile.h"
#include "MetadataReader.h"
#include "LibraryStore.h"
#include <QUuid>
#include <QDateTime>

#include <QHash>
#include <QDirIterator>
#include <QThread>
#include <algorithm>
#include <tuple>
#include <limits>
#include <QFileInfo>
#include <QFile>
#include <QCollator>
namespace {
QString fileKey(const QString &path){return nativeFileIdentity(path);}
QVariantMap probeFile(const QUrl &url){
 if(!url.isLocalFile())return {};
 QFileInfo file(url.toLocalFile());if(!file.isFile()||!file.isReadable())return {};
 const auto path=file.canonicalFilePath();
 return {{"fileUrl",QUrl::fromLocalFile(path)},{"fileKey",fileKey(path)},{"modified",QString::number(file.lastModified().toMSecsSinceEpoch())},{"fileSize",QString::number(file.size())},{"title",file.completeBaseName()},{"format",file.suffix().toUpper()}};
}

}
Catalog::Catalog(QObject *parent,bool demo,const QString &databasePath) : QObject(parent),m_demo(demo) {
 m_saveTimer.setSingleShot(true);m_saveTimer.setInterval(400);connect(&m_saveTimer,&QTimer::timeout,this,&Catalog::flushPersist);
 if(!demo){
  if(databasePath.isEmpty())return;
  m_ready=false;m_store=new LibraryStore(databasePath,this);
  connect(m_store,&LibraryStore::loaded,this,[this](const QVariantList &tracks,const QStringList &roots,const QVariantMap &playlists){
   m_tracks=tracks;m_folders=roots;
   for(auto &entry:m_tracks){auto track=entry.toMap();if(track.take("favorite").toBool())m_favorites.insert(track["id"].toString());entry=track;}
   restorePlaylists(playlists);m_storeUsable=true;m_ready=true;emit storageChanged();emit foldersChanged();notifyChanged();
   QList<QUrl> pending;for(const auto &entry:m_tracks){const auto track=entry.toMap();if(track["metadataStatus"]=="pending")pending.append(track["fileUrl"].toUrl());}readMetadata(pending);
  });
  connect(m_store,&LibraryStore::saved,this,[this](quint64 revision){if(revision==m_revision){m_saving=false;m_storageError.clear();emit storageChanged();}});
  connect(m_store,&LibraryStore::failed,this,[this](const QString &error,bool fatal){m_storageError=error;m_saving=false;if(fatal){m_storeUsable=false;m_ready=true;m_storageError+=" As alterações desta sessão não serão salvas.";}emit storageChanged();});
  connect(this,&Catalog::changed,this,&Catalog::persist);connect(this,&Catalog::foldersChanged,this,&Catalog::persist);
  m_store->start();return;
 }
 const QStringList titles{"Airbag", "Paranoid Android", "Subterranean Homesick Alien", "Exit Music (For a Film)", "Let Down", "No Surprises", "Lucky", "The Tourist"};
 const QList<int> durations{284,387,268,264,299,229,259,324};
 for(int i=0;i<titles.size();++i)
  m_tracks.append(QVariantMap{{"id",QString("demo:ok-computer:%1").arg(i+1)}, {"title",titles[i]}, {"artist","Radiohead"}, {"album","OK Computer"}, {"seconds",durations[i]}, {"number",i+1}, {"year",1997}, {"trackNumber",QList<int>{1,2,3,4,5,10,11,12}[i]}, {"inPlaylist",true}});
 m_orderedPlaylistIds=orderedPlaylistIds();
}
Catalog::~Catalog(){if(m_scanner){m_scanner->requestInterruption();m_scanner->wait();delete m_scanner;}delete m_reader;if(m_storeUsable)flushPersist();delete m_store;}
QVariantList Catalog::tracks() const {
 if(m_cacheDirty){m_cachedTracks=m_tracks;m_byId.clear();m_playlistIds.clear();for(auto &entry:m_cachedTracks){auto t=entry.toMap();t["artworkKey"]=QString::fromLatin1(t["fileUrl"].toUrl().toLocalFile().toUtf8().toBase64(QByteArray::Base64UrlEncoding|QByteArray::OmitTrailingEquals))+"/"+t["modified"].toString()+"-"+t["fileSize"].toString();t["favorite"]=m_favorites.contains(t["id"].toString());entry=t;m_byId.insert(t["id"].toString(),entry);if(t["inPlaylist"].toBool())m_playlistIds.insert(t["id"].toString());}m_cacheDirty=false;}
 return m_cachedTracks;
}
QVariantList Catalog::resolveIds(const QStringList &ids) const {tracks();QVariantList result;result.reserve(ids.size());for(const auto &id:ids)if(m_byId.contains(id)&&!m_byId.value(id).toMap()["missing"].toBool())result.append(m_byId.value(id));return result;}
QVariantList Catalog::filterTracks(const QVariantList &input,int view,const QString &query,int column,bool ascending) const {
 struct Row {QVariant value;QVariantList keys;};QList<Row> rows;rows.reserve(input.size());
 QStringList keys;
 switch(column){case 1:keys={"title"};break;case 2:keys={"artist"};break;case 3:keys={"album"};break;case 4:keys={"seconds"};break;case 5:keys={"artist","year","album","trackNumber","title","id"};break;case 6:keys={"artist","title","id"};break;default:break;}
 QList<bool> numeric;for(const auto &key:keys)numeric.append(key=="year"||key=="trackNumber"||key=="seconds");
 for(const auto &entry:input){const auto t=entry.toMap();if((view==0&&!t["inPlaylist"].toBool())||(view==2&&!t["favorite"].toBool())||(view==3&&!t["liked"].toBool()))continue;
  if(!query.isEmpty()&&!(t["title"].toString()+" "+t["artist"].toString()+" "+t["album"].toString()).contains(query,Qt::CaseInsensitive))continue;
  Row row{entry,{}};for(const auto &key:keys)row.keys.append(t.value(key));rows.append(std::move(row));
 }
 QCollator collator;collator.setCaseSensitivity(Qt::CaseInsensitive);
 if(!keys.isEmpty())std::stable_sort(rows.begin(),rows.end(),[&](const Row &a,const Row &b){for(int i=0;i<keys.size();++i){int result;if(numeric[i]){auto x=a.keys[i].toLongLong(),y=b.keys[i].toLongLong();result=(x>y)-(x<y);}else result=collator.compare(a.keys[i].toString(),b.keys[i].toString());if(result)return ascending?result<0:result>0;}return false;});
 if(keys.isEmpty()&&!ascending)std::reverse(rows.begin(),rows.end());
 QVariantList result;result.reserve(rows.size());for(const auto &row:rows)result.append(row.value);return result;
}
void Catalog::prioritizeMetadata(const QStringList &ids){if(!m_reader)return;tracks();QList<QUrl> files;for(const auto &id:ids){const auto url=m_byId.value(id).toMap()["fileUrl"].toUrl();if(m_pendingSources.contains(url))files.append(url);}m_reader->prioritize(files);}
void Catalog::setMetadataPaused(bool paused){if(m_metadataPaused==paused)return;m_metadataPaused=paused;if(m_reader)m_reader->setPaused(paused);}
void Catalog::toggleLiked(const QString &id) {
 if(!m_ready)return;
 for(auto &entry:m_tracks){auto track=entry.toMap();if(track["id"].toString()==id){track["liked"]=!track.value("liked",false).toBool();entry=track;notifyChanged();return;}}
}
void Catalog::toggleFavorite(const QString &id) {
 if(!m_ready)return;
 bool exists=false;
 for(const auto &entry:m_tracks) if(entry.toMap()["id"].toString()==id) {exists=true;break;}
 if(!exists)return;
 if(m_favorites.contains(id)) m_favorites.remove(id); else m_favorites.insert(id);
 notifyChanged();
}
void Catalog::move(const QString &id,int delta) {
 if(!m_ready)return;
 for(int i=0;i<m_tracks.size();++i) if(m_tracks[i].toMap()["id"].toString()==id) {
  const int target=qBound(0,i+delta,int(m_tracks.size())-1);
  if(target!=i){m_tracks.move(i,target);notifyChanged();} return;
 }
}

void Catalog::moveBefore(const QString &id,const QString &beforeId) {
 if(!m_ready)return;
 if(id==beforeId)return;
 int from=-1,to=-1;
 for(int i=0;i<m_tracks.size();++i){auto key=m_tracks[i].toMap()["id"].toString();if(key==id)from=i;if(key==beforeId)to=i;}
 if(from<0 || (!beforeId.isEmpty()&&to<0))return;
 auto track=m_tracks.takeAt(from);
 if(beforeId.isEmpty())m_tracks.append(track);else m_tracks.insert(to-(from<to?1:0),track);
 notifyChanged();
}
void Catalog::setInPlaylist(const QString &id,bool included) {
 if(!m_ready)return;
 for(auto &v:m_tracks){auto t=v.toMap();if(t["id"].toString()==id){t["inPlaylist"]=included;v=t;notifyChanged();return;}}
}
void Catalog::reset(){if(!m_ready)return;m_detachedPlayback=false;m_favorites.clear();for(auto &v:m_tracks){auto t=v.toMap();t["inPlaylist"]=true;t["liked"]=false;v=t;}
 std::sort(m_tracks.begin(),m_tracks.end(),[](const QVariant &a,const QVariant &b){return a.toMap()["number"].toInt()<b.toMap()["number"].toInt();});notifyChanged();}

QString Catalog::addFiles(const QVariantList &files){return importFiles(files,true);}
QStringList Catalog::replacePlaybackFiles(const QVariantList &files){
 // Validate everything before touching the current playlist. Never read tags on the GUI thread.
 if(!m_ready||scanning())return {};
 static const QSet<QString> extensions{"mp3","flac","ogg","opus","wav","m4a","aac","aiff","aif","wma","ape","wv"};
 QVariantList records;QSet<QUrl> seen;
 for(const auto &file:files){
  const auto url=file.toUrl();if(!url.isLocalFile()||!extensions.contains(QFileInfo(url.toLocalFile()).suffix().toLower()))continue;
  const auto record=probeFile(url);if(record.isEmpty())continue;
  const auto canonical=record["fileUrl"].toUrl();if(seen.contains(canonical))continue;
  seen.insert(canonical);records.append(record);
 }
 if(records.isEmpty())return {};
 detachPlayback();
 importPrepared(records,false);
 QStringList ids;QHash<QUrl,QVariant> byUrl;
 for(auto &entry:m_tracks){auto track=entry.toMap();track["inPlaylist"]=false;entry=track;byUrl.insert(track["fileUrl"].toUrl(),entry);}
 QVariantList ordered;
 for(const auto &record:records){auto track=byUrl.value(record.toMap()["fileUrl"].toUrl()).toMap();if(track.isEmpty())continue;track["inPlaylist"]=true;ids.append(track["id"].toString());ordered.append(track);}
 const QSet<QString> selected(ids.begin(),ids.end());
 for(const auto &entry:m_tracks)if(!selected.contains(entry.toMap()["id"].toString()))ordered.append(entry);
 m_tracks=ordered;notifyChanged();return ids;
}
QStringList Catalog::replacePlaybackIds(const QStringList &requested){
 if(!m_ready||scanning())return {};
 const auto resolved=resolveIds(requested);QStringList ids;QSet<QString> seen;QVariantList ordered;
 for(const auto &entry:resolved){auto track=entry.toMap();const auto id=track["id"].toString();if(seen.contains(id))continue;seen.insert(id);ids.append(id);track["inPlaylist"]=true;ordered.append(track);}
 if(ids.isEmpty())return {};
 for(const auto &entry:m_tracks){auto track=entry.toMap();if(seen.contains(track["id"].toString()))continue;track["inPlaylist"]=false;ordered.append(track);}
 m_tracks=ordered;notifyChanged();return ids;
}
bool Catalog::appendPlaybackId(const QString &id){
 if(!m_ready)return false;
 for(int i=0;i<m_tracks.size();++i){
  auto track=m_tracks[i].toMap();if(track["id"].toString()!=id)continue;
  if(track["missing"].toBool())return false;if(track["inPlaylist"].toBool())return true;
  track["inPlaylist"]=true;m_tracks.removeAt(i);int after=0;
  for(int j=0;j<m_tracks.size();++j)if(m_tracks[j].toMap()["inPlaylist"].toBool())after=j+1;
  m_tracks.insert(after,track);notifyChanged();return true;
 }
 return false;
}
QString Catalog::importFiles(const QVariantList &files,bool includeInPlaylist){QVariantList records;for(const auto &entry:files){auto record=probeFile(entry.toUrl());if(!record.isEmpty())records.append(record);}return importPrepared(records,includeInPlaylist);}
QString Catalog::importPrepared(const QVariantList &records,bool includeInPlaylist){
 if(!m_ready)return {};
 QString first;QList<QUrl> pending;QHash<QUrl,int> paths;QMultiHash<QString,int> keys;
 for(int i=0;i<m_tracks.size();++i){const auto t=m_tracks[i].toMap();paths.insert(t["fileUrl"].toUrl(),i);keys.insert(t["fileKey"].toString(),i);}
 for(const auto &entry:records){
  const auto record=entry.toMap();const auto canonical=record["fileUrl"].toUrl();const auto key=record["fileKey"].toString();
  const auto modified=record["modified"].toString(),size=record["fileSize"].toString();
  int row=paths.value(canonical,-1);
  if(row<0&&!key.isEmpty())for(int candidate:keys.values(key)){
   auto old=m_tracks[candidate].toMap();
   if(old["fileSize"].toString()==size&&old["modified"].toString()==modified&&!QFileInfo::exists(old["fileUrl"].toUrl().toLocalFile())){row=candidate;break;}
  }
  const bool newlyAdded=row<0;
  QVariantMap track;bool needsTags=true;
  if(row>=0){track=m_tracks[row].toMap();needsTags=track["fileSize"].toString()!=size||track["modified"].toString()!=modified||track["metadataStatus"]!="ready";
   paths.remove(track["fileUrl"].toUrl());
  }else {row=m_tracks.size();track={{"id","local:"+QUuid::createUuid().toString(QUuid::WithoutBraces)},{"number",row+1},{"inPlaylist",includeInPlaylist}};m_tracks.append(QVariantMap{});keys.insert(key,row);}
  if(includeInPlaylist)track["inPlaylist"]=true;
  track["fileUrl"]=canonical;
  if(newlyAdded)track["addedAt"]=QDateTime::currentMSecsSinceEpoch();
  if(!record["missing"].toBool()){track["fileKey"]=key;track["fileSize"]=size;track["modified"]=modified;}
  track["missing"]=record.value("missing",false);track["format"]=record["format"];
  if(record["missing"].toBool()){
   if(track["title"].toString().isEmpty()){
    for(const auto &field:{"title","artist","album","seconds","year","trackNumber"})if(record.contains(field))track[field]=record[field];
   }
   track["metadataStatus"]="missing";
  }else if(needsTags&&!m_pendingSources.contains(canonical)){
   for(const auto &name:{"codec","bitrate","sampleRate","channels","cover","genre","discNumber","albumArtist","artistMusicBrainzId","releaseMusicBrainzId","extendedTags"})track.remove(name);
   track["title"]=record["title"];track["artist"]=record.value("artist","Artista desconhecido");track["album"]=record.value("album","");track["year"]=record.value("year",0);track["trackNumber"]=record.value("trackNumber",0);track["seconds"]=record.value("seconds",0);track["metadataStatus"]="pending";pending.append(canonical);
  }else if(!track.value("extendedTags").toBool()&&!m_pendingSources.contains(canonical)){
   // Enrich old records on rescan without replacing already-known metadata.
   pending.append(canonical);
  }
  paths.insert(canonical,row);m_tracks[row]=track;if(first.isEmpty())first=track["id"].toString();
 }
 readMetadata(pending);if(!first.isEmpty())notifyChanged();return first;
}
void Catalog::readMetadata(const QList<QUrl> &files){
 QList<QUrl> pending;for(const auto &url:files)if(!m_pendingSources.contains(url)){m_pendingSources.insert(url);pending.append(url);}
 if(pending.isEmpty())return;
 if(!m_reader){m_reader=new MetadataReader(this);connect(m_reader,&MetadataReader::batchReady,this,&Catalog::applyMetadataBatch);m_reader->setPaused(m_metadataPaused);m_reader->start(QThread::LowPriority);}
 m_metadataPending+=pending.size();emit metadataProgressChanged();m_reader->enqueue(pending);
}
void Catalog::updateMetadata(const QUrl &source,const QVariantMap &metadata){
 if(source.isEmpty()||metadata.isEmpty())return;
 const QStringList allowed{"title","artist","album","year","trackNumber","discNumber","albumArtist","artistMusicBrainzId","releaseMusicBrainzId","genre","seconds","codec","bitrate","sampleRate","channels","cover"};
 for(auto &entry:m_tracks){auto value=entry.toMap();if(value["fileUrl"].toUrl()!=source)continue;bool modified=false;
  for(auto it=metadata.begin();it!=metadata.end();++it)if(allowed.contains(it.key())&&value[it.key()]!=it.value()){value[it.key()]=it.value();modified=true;}
  if(modified){entry=value;notifyChanged();}return;
 }
}

void Catalog::applyMetadataBatch(const QVariantList &batch){
 QHash<QUrl,int> rows;for(int i=0;i<m_tracks.size();++i)rows.insert(m_tracks[i].toMap()["fileUrl"].toUrl(),i);
 for(const auto &entry:batch){auto data=entry.toMap();const auto source=data.take("source").toUrl();m_pendingSources.remove(source);if(!rows.contains(source))continue;
  auto track=m_tracks[rows[source]].toMap();for(auto it=data.begin();it!=data.end();++it)track[it.key()]=it.value();m_tracks[rows[source]]=track;
 }
 m_metadataPending=qMax(0,m_metadataPending-int(batch.size()));emit metadataProgressChanged();notifyChanged();
}

void Catalog::removeFromLibrary(const QStringList &ids){
 if(!m_ready||scanning())return;
 const QSet<QString> removed(ids.begin(),ids.end());
 capturePlaylist();
 m_tracks.removeIf([&](const QVariant &v){return removed.contains(v.toMap()["id"].toString());});
 for(const auto &id:removed)m_favorites.remove(id);
 for(auto &entry:m_playlists){auto list=entry.toMap();auto tracks=list["tracks"].toStringList();tracks.removeIf([&](const QString &id){return removed.contains(id);});list["tracks"]=tracks;entry=list;}
 notifyChanged();
}
void Catalog::removeFromPlaylist(const QStringList &ids){
 if(!m_ready)return;
 const QSet<QString> selected(ids.begin(),ids.end());bool modified=false;
 for(auto &entry:m_tracks){auto track=entry.toMap();if(track["inPlaylist"].toBool()&&selected.contains(track["id"].toString())){track["inPlaylist"]=false;entry=track;modified=true;}}
 if(modified)notifyChanged();
}
void Catalog::clearPlaylist(){
 QStringList ids;for(const auto &entry:m_tracks)ids.append(entry.toMap()["id"].toString());removeFromPlaylist(ids);
}
void Catalog::reorderPlaylist(const QStringList &ids){
 if(!m_ready)return;
 QHash<QString,QVariant> tracks;for(const auto &entry:m_tracks)if(entry.toMap()["inPlaylist"].toBool())tracks.insert(entry.toMap()["id"].toString(),entry);
 const QSet<QString> requested(ids.begin(),ids.end());if(requested.size()!=ids.size()||requested.size()!=tracks.size())return;
 for(const auto &id:ids)if(!tracks.contains(id))return;
 QVariantList reordered;for(const auto &id:ids)reordered.append(tracks[id]);
 for(const auto &entry:m_tracks)if(!entry.toMap()["inPlaylist"].toBool())reordered.append(entry);
 m_tracks=reordered;notifyChanged();
}
void Catalog::persist(){
 if(!m_storeUsable||!m_ready)return;
 if(!m_saving){m_saving=true;emit storageChanged();}++m_revision;if(!m_saveTimer.isActive())m_saveTimer.start();
}
void Catalog::flushPersist(){m_saveTimer.stop();if(m_storeUsable)m_store->save(tracks(),m_folders,m_revision,playlistState());}
void Catalog::retrySave(){persist();flushPersist();}
bool Catalog::addFolder(const QUrl &folder){
 const QFileInfo root(folder.toLocalFile());if(!m_ready||scanning()||!folder.isLocalFile()||!root.isDir()||!root.isReadable())return false;
 const auto path=root.canonicalFilePath();if(!m_folders.contains(path)){m_folders.append(path);emit foldersChanged();}
 scanFolder(path,true);return true;
}
void Catalog::removeFolder(const QString &path){
 if(!m_ready||scanning()||!m_folders.contains(path))return;
 const auto prefix=QDir::cleanPath(QDir::fromNativeSeparators(path))+"/";
#ifdef Q_OS_WIN
 const auto sensitivity=Qt::CaseInsensitive;
#else
 const auto sensitivity=Qt::CaseSensitive;
#endif
 QStringList ids;
 for(const auto &entry:m_tracks){const auto t=entry.toMap();const auto file=QDir::cleanPath(QDir::fromNativeSeparators(t["fileUrl"].toUrl().toLocalFile()));if(file.startsWith(prefix,sensitivity))ids.append(t["id"].toString());}
 removeFromLibrary(ids);m_folders.removeAll(path);emit foldersChanged();
}
void Catalog::rescanFolders(){if(!m_ready||scanning())return;m_scanQueue=m_folders;nextScan();}
void Catalog::nextScan(){if(m_scanQueue.isEmpty()){emit scanningChanged();return;}const auto path=m_scanQueue.takeFirst();scanFolder(path,false);}
void Catalog::scanFolder(const QString &path,bool includeInPlaylist){
 const auto knownTracks=m_tracks;
 m_scanner=QThread::create([this,path,includeInPlaylist,knownTracks]{
  const QSet<QString> extensions{"mp3","flac","ogg","opus","wav","m4a","aac","aiff","aif","wma","ape","wv"};
  QDirIterator iterator(path,QDir::Files|QDir::Readable|QDir::NoDotAndDotDot,QDirIterator::Subdirectories);
  QVariantList batch;
  auto flush=[this,&batch,includeInPlaylist]{deliverRecords(batch,includeInPlaylist);batch.clear();};
  while(!QThread::currentThread()->isInterruptionRequested()&&iterator.hasNext()){
   iterator.next();auto file=iterator.fileInfo();if(!extensions.contains(file.suffix().toLower()))continue;
   const auto record=probeFile(QUrl::fromLocalFile(file.absoluteFilePath()));if(!record.isEmpty())batch.append(record);if(batch.size()>=64)flush();
  }
  if(!batch.isEmpty()&&!QThread::currentThread()->isInterruptionRequested())flush();
  QHash<QUrl,bool> availability;const auto prefix=path.endsWith('/')?path:path+"/";
  for(const auto &entry:knownTracks){if(QThread::currentThread()->isInterruptionRequested())return;const auto url=entry.toMap()["fileUrl"].toUrl();if(url.toLocalFile().startsWith(prefix))availability.insert(url,QFileInfo(url.toLocalFile()).isFile());}
  QMetaObject::invokeMethod(this,[this,availability]{
   for(auto &entry:m_tracks){auto track=entry.toMap();const auto url=track["fileUrl"].toUrl();if(availability.contains(url)){track["missing"]=!availability[url];entry=track;}}
   notifyChanged();
  },Qt::QueuedConnection);
 });
 connect(m_scanner,&QThread::finished,this,[this,path]{
  auto *finished=m_scanner;m_scanner=nullptr;finished->deleteLater();
  nextScan();
 });
 emit scanningChanged();m_scanner->start();
}

void Catalog::deliverRecords(const QVariantList &records,bool includeInPlaylist){
 while(!m_scanCredits.tryAcquire(1,50))if(QThread::currentThread()->isInterruptionRequested())return;
 if(QThread::currentThread()->isInterruptionRequested()){m_scanCredits.release();return;}
 QMetaObject::invokeMethod(this,[this,records,includeInPlaylist]{importPrepared(records,includeInPlaylist);m_scanCredits.release();},Qt::QueuedConnection);
}
bool Catalog::addFilesAsync(const QVariantList &files){
 if(!m_ready||scanning()||files.isEmpty())return false;
 m_scanner=QThread::create([this,files]{QVariantList batch;for(const auto &entry:files){if(QThread::currentThread()->isInterruptionRequested())return;auto record=probeFile(entry.toUrl());if(record.isEmpty())continue;batch.append(record);if(batch.size()>=64){deliverRecords(batch,true);batch.clear();}}if(!batch.isEmpty())deliverRecords(batch,true);});
 connect(m_scanner,&QThread::finished,this,[this]{auto *finished=m_scanner;m_scanner=nullptr;finished->deleteLater();emit scanningChanged();});emit scanningChanged();m_scanner->start();return true;
}

QStringList Catalog::orderedPlaylistIds() const {
 QStringList ids;
 for(const auto &value:m_tracks){
  const auto track=value.toMap();
  if(track.value("inPlaylist").toBool())ids.append(track.value("id").toString());
 }
 return ids;
}
void Catalog::notifyChanged(){
 m_cacheDirty=true;m_artistIndexDirty=true;
 auto next=orderedPlaylistIds();
 if(next!=m_orderedPlaylistIds){m_orderedPlaylistIds=std::move(next);emit playbackQueueChanged();}
 emit changed();
}
int Catalog::playlistCount() const {return m_orderedPlaylistIds.size();}
QString Catalog::playbackIdsJson() const {
 return QString::fromUtf8(QJsonDocument(QJsonArray::fromStringList(m_orderedPlaylistIds)).toJson(QJsonDocument::Compact));
}
QString Catalog::eligiblePlaybackIdsJson(const QStringList &ids) const {
 tracks();
 QStringList result;result.reserve(ids.size());
 for(const auto &id:ids){
  const auto it=m_byId.constFind(id);
  if(it!=m_byId.cend()&&!it.value().toMap().value("missing").toBool())result.append(id);
 }
 return QString::fromUtf8(QJsonDocument(QJsonArray::fromStringList(result)).toJson(QJsonDocument::Compact));
}
QStringList Catalog::orderPlaybackIds(const QStringList &ids,int column,bool ascending) const {
 if(column==0){
  auto result=ids;
  if(!ascending)std::reverse(result.begin(),result.end());
  return result;
 }
 tracks();
 QVariantList input;input.reserve(ids.size());
 for(const auto &id:ids)input.append(m_byId.value(id));
 return idsForTracks(filterTracks(input,1,"",column,ascending));
}
QVariantMap Catalog::playbackNeighbor(const QString &current,int direction,bool wrap) const {
 return queueNeighbor(m_orderedPlaylistIds,current,direction,wrap);
}
// Resolve only the requested neighbor at the catalog boundary. Do not serialize
// every track in the queue through QML merely to choose one item.
QVariantMap Catalog::queueNeighbor(const QStringList &ids,const QString &current,int direction,bool wrap) const {
 tracks();if(ids.isEmpty()||(direction!=1&&direction!=-1))return {};
 int index=ids.indexOf(current);if(index<0&&direction<0){if(!wrap)return {};index=ids.size();}
 bool wrapped=false;
 for(int examined=0;examined<ids.size();++examined){
  index+=direction;
  if(index<0||index>=ids.size()){if(!wrap)return {};index=direction>0?0:ids.size()-1;wrapped=true;}
  const auto track=m_byId.value(ids[index]).toMap();if(!track.isEmpty()&&!track.value("missing").toBool())return {{"track",track},{"wrapped",wrapped}};
 }
 return {};
}
QVariantMap Catalog::trackById(const QString &id) const {tracks();return m_byId.value(id).toMap();}
QStringList Catalog::retainPlaylistIds(const QStringList &ids) const {tracks();QStringList result;for(const auto &id:ids)if(m_playlistIds.contains(id))result.append(id);return result;}
QStringList Catalog::idsForTracks(const QVariantList &input) const {QStringList result;result.reserve(input.size());for(const auto &entry:input)result.append(entry.toMap()["id"].toString());return result;}
int Catalog::indexOfTrack(const QVariantList &input,const QString &id) const {for(int i=0;i<input.size();++i)if(input[i].toMap()["id"].toString()==id)return i;return -1;}
int Catalog::totalSeconds(const QVariantList &input) const {int total=0;for(const auto &entry:input)total+=entry.toMap()["seconds"].toInt();return total;}
QVariantMap Catalog::firstTrack(int view,const QString &query,int column,bool ascending) const {const auto filtered=filterTracks(tracks(),view,query,column,ascending);for(const auto &entry:filtered)if(!entry.toMap()["missing"].toBool())return entry.toMap();return {};}

// Parse and inspect on the import thread. Only bounded batches touch the GUI catalog.
bool Catalog::addPlaylist(const QUrl &file){
 if(!m_ready||m_demo||scanning()||!file.isLocalFile())return false;
 const auto initialOrder=idsForTracks(filteredTracks(0,"",0,true));
 m_scanner=QThread::create([this,file,initialOrder]{
  const auto playlist=PlaylistFile::read(file.toLocalFile());
  if(!playlist.error.isEmpty()){
   QMetaObject::invokeMethod(this,[this,error=playlist.error]{emit playlistImported(0,0,0,error);},Qt::QueuedConnection);return;
  }
  QVariantList batch;QList<QUrl> locations;QSet<QUrl> seen;int missing=0;
  for(const auto &entry:playlist.tracks){
   if(QThread::currentThread()->isInterruptionRequested())return;
   const auto hint=entry.toMap();const auto url=hint["fileUrl"].toUrl();auto record=probeFile(url);
   if(record.isEmpty()){
    record=QVariantMap{{"artist",""},{"album",""},{"seconds",0},{"year",0},{"trackNumber",0}};for(auto it=hint.begin();it!=hint.end();++it)record[it.key()]=it.value();record["missing"]=true;record["format"]=QFileInfo(url.toLocalFile()).suffix().toUpper();
    if(record["title"].toString().isEmpty())record["title"]=QFileInfo(url.toLocalFile()).completeBaseName();
   }
   // Imported text is only a fallback; actual file tags take precedence when read.
   for(const auto &field:{"title","artist","album"})if(!hint[field].toString().isEmpty())record[field]=hint[field];
   for(const auto &field:{"seconds","year","trackNumber"})if(hint[field].toInt()>0)record[field]=hint[field];
   const auto canonical=record["fileUrl"].toUrl();if(seen.contains(canonical))continue;seen.insert(canonical);locations.append(canonical);
   if(record["missing"].toBool())++missing;
   batch.append(record);if(batch.size()>=64){deliverRecords(batch,true);batch.clear();}
  }
  if(!batch.isEmpty())deliverRecords(batch,true);
  if(QThread::currentThread()->isInterruptionRequested())return;
  QMetaObject::invokeMethod(this,[this,locations,initialOrder,missing,skipped=playlist.skipped]{
   QHash<QUrl,QString> ids;for(const auto &entry:m_tracks){auto track=entry.toMap();ids.insert(track["fileUrl"].toUrl(),track["id"].toString());}
   auto order=retainPlaylistIds(initialOrder);QSet<QString> included(order.begin(),order.end());
   for(const auto &url:locations){const auto id=ids.value(url);if(!id.isEmpty()&&!included.contains(id)){included.insert(id);order.append(id);}}
   // Preserve user additions/edits that occurred while the worker was inspecting files.
   for(const auto &id:idsForTracks(filteredTracks(0,"",0,true)))if(!included.contains(id)){included.insert(id);order.append(id);}
   reorderPlaylist(order);emit playlistImported(locations.size(),missing,skipped,{});
  },Qt::QueuedConnection);
 });
 connect(m_scanner,&QThread::finished,this,[this]{auto *finished=m_scanner;m_scanner=nullptr;finished->deleteLater();emit scanningChanged();});emit scanningChanged();m_scanner->start();return true;
}

namespace {
QString tagText(const QVariantMap &track,const char *key){
 return track.value(key).toString().trimmed().normalized(QString::NormalizationForm_C);
}
QString groupId(const QStringList &parts){
 const auto json=QJsonDocument(QJsonArray::fromStringList(parts)).toJson(QJsonDocument::Compact);
 return QString::fromLatin1(QCryptographicHash::hash(json,QCryptographicHash::Sha256).toHex());
}
QString artistKey(const QVariantMap &track){
 const auto name=tagText(track,"artist"),id=tagText(track,"artistMusicBrainzId");
 if(!id.isEmpty())return groupId({"mb-artist",id.toLower()});
 if(name.isEmpty()||name==QStringLiteral("Artista desconhecido"))return groupId({"unknown"});
 return groupId({"artist-credit",name});
}
QString albumKey(const QVariantMap &track){
 const auto title=tagText(track,"album"),id=tagText(track,"releaseMusicBrainzId");
 if(!id.isEmpty())return groupId({"mb-release",id.toLower()});
 auto credit=tagText(track,"albumArtist");
 if(credit.isEmpty())credit=tagText(track,"artist");
 return groupId({"album",credit,title,track.value("year").toString()});
}
int positionOrLast(const QVariantMap &track,const char *key){
 const int value=track.value(key).toInt();
 return value>0?value:std::numeric_limits<int>::max();
}
}
void Catalog::ensureArtistIndex() const {
 if(!m_artistIndexDirty)return;
 m_artistEntries.clear();m_artistTracks.clear();
 QSet<QString> seen;
 QHash<QPair<QString,QString>,QString> keys;
 for(const auto &entry:m_tracks){
  const auto track=entry.toMap();
  const auto credit=qMakePair(tagText(track,"artist"),tagText(track,"artistMusicBrainzId"));
  auto it=keys.find(credit);
  if(it==keys.end())it=keys.insert(credit,artistKey(track));
  const auto &key=it.value();
  const auto trackId=track.value("id").toString();
  m_artistTracks[key].append(trackId);
  if(seen.contains(key))continue;
  seen.insert(key);
  m_artistEntries.append(QVariantMap{{"id",key},{"name",credit.first.isEmpty()?QStringLiteral("Artista desconhecido"):credit.first},{"representativeId",trackId}});
 }
 m_artistIndexDirty=false;
}
QVariantList Catalog::artistEntries() const {ensureArtistIndex();return m_artistEntries;}

QVariantMap Catalog::artistCollection(const QString &artistId) const {
 ensureArtistIndex();
 const auto ids=m_artistTracks.value(artistId);
 if(ids.isEmpty())return {};
 auto representative=trackById(ids.first());
 auto name=tagText(representative,"artist");
 if(name.isEmpty())name=QStringLiteral("Artista desconhecido");
 QMap<QString,QVariantMap> albums;
 QVariantList trackRows;
 for(const auto &id:ids){
  const auto track=trackById(id);
  const auto album=tagText(track,"album");
  const auto key=album.isEmpty()?QString():albumKey(track);
  const auto year=track.value("year").toInt();
  QVariantMap row{{"id",id},{"title",track.value("title")},{"album",album},{"albumId",key},
   {"year",year},{"discNumber",track.value("discNumber")},{"trackNumber",track.value("trackNumber")},
   {"favorite",track.value("favorite")},{"liked",track.value("liked")},{"missing",track.value("missing")}};
  trackRows.append(row);
  if(key.isEmpty())continue;
  auto &group=albums[key];
  if(group.isEmpty())group={{"id",key},{"name",album},{"year",year},{"representativeId",id}};
  else if(trackById(group.value("representativeId").toString()).value("missing").toBool()&&!row.value("missing").toBool())
   group["representativeId"]=id;
 }
 QVariantList albumRows;
 for(const auto &album:std::as_const(albums))albumRows.append(album);
 return {{"id",artistId},{"name",name},{"representativeId",ids.first()},
         {"tracks",trackRows},{"albums",albumRows}};
}

QVariantList Catalog::albumTracks(const QString &albumId) const {
 QVariantList result;
 if(albumId.isEmpty())return result;
 for(const auto &entry:m_tracks){
  const auto track=entry.toMap();
  if(!tagText(track,"album").isEmpty()&&albumKey(track)==albumId)result.append(track);
 }
 std::sort(result.begin(),result.end(),[](const auto &a,const auto &b){
  const auto order=[](const QVariant &entry){
   const auto row=entry.toMap();
   return std::make_tuple(positionOrLast(row,"discNumber"),positionOrLast(row,"trackNumber"),
    row.value("title").toString().toCaseFolded(),row.value("id").toString());
  };
  return order(a)<order(b);
 });
 return result;
}
QUrl Catalog::artistPhoto(const QString &artistId) const {
 if(artistId.size()!=64)return {};
 for(const auto ch:artistId)if(!QStringLiteral("0123456789abcdef").contains(ch))return {};
 const QDir cache(sonarPath(QStandardPaths::CacheLocation)+"/artist-photos-v1");
 for(const auto &suffix:{QStringLiteral(".png"),QStringLiteral(".jpg")}){
  const QFileInfo file(cache.filePath(artistId+suffix));
  if(file.isFile()&&file.isReadable())return QUrl::fromLocalFile(file.absoluteFilePath());
 }
 return {};
}

QVariantList Catalog::exploreCandidates() const {
 QVariantList result;
 result.reserve(m_tracks.size());
 for(const auto &entry:m_tracks){
  const auto track=entry.toMap();
  if(track.value("missing").toBool())continue;
  const auto id=track.value("id").toString();
  result.append(QVariantMap{{"id",id},{"favorite",m_favorites.contains(id)},{"liked",track.value("liked",false)},{"addedAt",track.value("addedAt")}});
 }
 return result;
}
void Catalog::detachPlayback(){
 if(m_detachedPlayback)return;
 capturePlaylist();
 m_detachedPlayback=true;
 persist();
}
bool Catalog::saveSelection(const QString &raw,const QStringList &ids,const QVariantMap &rule){
 const auto name=raw.trimmed();
 if(!m_ready||scanning()||name.isEmpty()||name.size()>120)return false;
 for(const auto &existing:playlistNames())if(existing.compare(name,Qt::CaseInsensitive)==0)return false;
 QStringList ordered=rule.isEmpty()?idsForTracks(resolveIds(ids)):QStringList{};
 ordered.removeDuplicates();
 if(ordered.isEmpty()&&rule.isEmpty())return false;
 const auto id=QUuid::createUuid().toString(QUuid::WithoutBraces);
 m_playlists.append(QVariantMap{{"id",id},{"name",name},{"tracks",ordered},{"rule",rule}});
 emit playlistsChanged();persist();return true;
}

bool Catalog::addTracksToPlaylist(const QString &playlistId,const QStringList &ids){
 if(!m_ready||scanning()||playlistId.isEmpty()||ids.isEmpty())return false;
 capturePlaylist();
 const auto valid=idsForTracks(resolveIds(ids));
 if(valid.isEmpty())return false;
 for(auto &value:m_playlists){
  auto entry=value.toMap();
  if(entry.value("id").toString()!=playlistId)continue;
  if(!entry.value("rule").toMap().isEmpty())return false;
  auto members=entry.value("tracks").toStringList();QSet<QString> known(members.begin(),members.end());
  bool changed=false;
  for(const auto &id:valid)if(!known.contains(id)){members.append(id);known.insert(id);changed=true;}
  if(changed){entry["tracks"]=members;value=entry;emit playlistsChanged();persist();}
  return true;
 }
 return false;
}

QVariantList Catalog::playlistEntries() const {
 QVariantList result;
 result.reserve(m_playlists.size());
 for(const auto &entry:m_playlists){
  const auto list=entry.toMap();
  result.append(QVariantMap{{"id",list.value("id")},{"name",list.value("name")},{"rule",list.value("rule").toMap()}});
 }
 return result;
}
QStringList Catalog::playlistTrackIds(const QString &id) const {
 if(id.isEmpty())return {};
 if(id==m_activePlaylist&&!m_detachedPlayback)return orderedPlaylistIds();
 for(const auto &entry:m_playlists){
  const auto list=entry.toMap();
  if(list.value("id").toString()==id)return list.value("tracks").toStringList();
 }
 return {};
}
QStringList Catalog::playlistNames() const {QStringList result;for(const auto &entry:m_playlists)result.append(entry.toMap()["name"].toString());return result;}
int Catalog::activePlaylistIndex() const {for(int i=0;i<m_playlists.size();++i)if(m_playlists[i].toMap()["id"]==m_activePlaylist)return i;return 0;}
void Catalog::capturePlaylist(){
 if(!m_detachedPlayback&&!m_playlists.isEmpty()){auto entry=m_playlists[activePlaylistIndex()].toMap();entry["tracks"]=playlistTrackIds(m_activePlaylist);m_playlists[activePlaylistIndex()]=entry;}
}
QVariantMap Catalog::playlistState(){capturePlaylist();return {{"version",1},{"active",m_activePlaylist},{"lists",m_playlists},{"playbackDetached",m_detachedPlayback}};}
void Catalog::restorePlaylists(const QVariantMap &state){
 const auto lists=state["lists"].toList();QSet<QString> ids;QVariantList valid;
 for(const auto &v:lists){auto list=v.toMap();const auto id=list["id"].toString(),name=list["name"].toString().trimmed();if(id.isEmpty()||name.isEmpty()||ids.contains(id))continue;ids.insert(id);valid.append(list);}
 if(!valid.isEmpty()){m_playlists=valid;m_activePlaylist=ids.contains(state["active"].toString())?state["active"].toString():valid.first().toMap()["id"].toString();}
 m_detachedPlayback=state.value("version").toInt()==1&&state.value("playbackDetached").toBool();
 capturePlaylist();emit playlistsChanged();
}
bool Catalog::createPlaylist(const QString &raw,bool copyCurrent){
 const auto name=raw.trimmed();if(!m_ready||scanning()||name.isEmpty()||name.size()>120)return false;
 for(const auto &existing:playlistNames())if(existing.compare(name,Qt::CaseInsensitive)==0)return false;
 capturePlaylist();const auto ids=copyCurrent?m_playlists[activePlaylistIndex()].toMap()["tracks"].toStringList():QStringList{};
 const auto id=QUuid::createUuid().toString(QUuid::WithoutBraces);m_playlists.append(QVariantMap{{"id",id},{"name",name},{"tracks",ids}});return selectPlaylist(m_playlists.size()-1);
}
bool Catalog::renamePlaylist(const QString &raw){
 const auto name=raw.trimmed();if(!m_ready||name.isEmpty()||name.size()>120)return false;
 const auto names=playlistNames();for(int i=0;i<names.size();++i)if(i!=activePlaylistIndex()&&names[i].compare(name,Qt::CaseInsensitive)==0)return false;
 auto entry=m_playlists[activePlaylistIndex()].toMap();entry["name"]=name;m_playlists[activePlaylistIndex()]=entry;emit playlistsChanged();persist();return true;
}
bool Catalog::renamePlaylistById(const QString &id,const QString &raw){
 const auto name=raw.trimmed();if(!m_ready||scanning()||id.isEmpty()||name.isEmpty()||name.size()>120)return false;
 int index=-1;for(int i=0;i<m_playlists.size();++i){auto entry=m_playlists[i].toMap();if(entry["id"].toString()==id)index=i;else if(entry["name"].toString().compare(name,Qt::CaseInsensitive)==0)return false;}
 if(index<0)return false;auto entry=m_playlists[index].toMap();entry["name"]=name;m_playlists[index]=entry;emit playlistsChanged();persist();return true;
}
bool Catalog::duplicatePlaylist(const QString &id,const QString &raw){
 const auto name=raw.trimmed();if(!m_ready||scanning()||id.isEmpty()||name.isEmpty()||name.size()>120)return false;
 for(const auto &existing:playlistNames())if(existing.compare(name,Qt::CaseInsensitive)==0)return false;
 capturePlaylist();for(const auto &value:m_playlists){auto entry=value.toMap();if(entry["id"].toString()!=id)continue;entry["id"]=QUuid::createUuid().toString(QUuid::WithoutBraces);entry["name"]=name;m_playlists.append(entry);emit playlistsChanged();persist();return true;}return false;
}
bool Catalog::deletePlaylistById(const QString &id){
 if(!m_ready||scanning()||m_playlists.size()<2||id.isEmpty())return false;
 int index=-1;for(int i=0;i<m_playlists.size();++i)if(m_playlists[i].toMap()["id"].toString()==id){index=i;break;}
 if(index<0)return false;if(m_playlists[index].toMap()["id"].toString()==m_activePlaylist){const int replacement=index==0?1:0;if(!selectPlaylist(replacement))return false;}
 m_playlists.removeAt(index);emit playlistsChanged();persist();return true;
}
bool Catalog::selectPlaylist(int index){
 if(!m_ready||scanning()||index<0||index>=m_playlists.size())return false;
 if(m_playlists[index].toMap()["id"]==m_activePlaylist&&!m_detachedPlayback)return true;
 capturePlaylist();const auto entry=m_playlists[index].toMap();m_activePlaylist=entry["id"].toString();const auto order=entry["tracks"].toStringList();QHash<QString,QVariantMap> byId;
 for(const auto &v:m_tracks){auto t=v.toMap();t["inPlaylist"]=false;byId.insert(t["id"].toString(),t);}
 QVariantList next;QSet<QString> included;
 for(const auto &id:order)if(byId.contains(id)&&!included.contains(id)){auto t=byId[id];t["inPlaylist"]=true;next.append(t);included.insert(id);}
 for(const auto &v:m_tracks){auto id=v.toMap()["id"].toString();if(!included.contains(id))next.append(byId[id]);}
 m_tracks=next;m_detachedPlayback=false;m_cacheDirty=true;emit activePlaylistChanged();emit playlistsChanged();notifyChanged();return true;
}
bool Catalog::deletePlaylist(){
 if(!m_ready||scanning()||m_playlists.size()<2)return false;
 const auto previous=activePlaylistIndex();if(!selectPlaylist(previous==0?1:0))return false;
 m_playlists.removeAt(previous);emit playlistsChanged();persist();return true;
}
