#include "ProfilePaths.h"
#include "ListeningStats.h"
#include <QStandardPaths>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSqlQuery>
#include <QSet>
#include <QSqlDatabase>
#include <functional>
#include <QSqlError>
#include <QUuid>
#include <algorithm>
#include <cmath>
#include <random>

// SQLite and durable commits belong exclusively to this worker. Snapshots keep
// segment/session identity, and failed snapshots remain owned for a later retry.
class StatsDatabase:public QObject {
public:
 StatsDatabase(QString path,QSemaphore *credits,std::function<void(QString)> failure):m_path(std::move(path)),m_credits(credits),m_failure(std::move(failure)){}
 ~StatsDatabase(){flushPending();const auto name=m_connection;m_db.close();m_db=QSqlDatabase();if(!name.isEmpty())QSqlDatabase::removeDatabase(name);}
 QString error;
 void fail(const QString &value){error=value;m_failure(value);}
bool open(){
 if(m_db.isOpen())return true;
 if(!QDir().mkpath(QFileInfo(m_path).absolutePath())){fail("Não foi possível abrir as estatísticas.");return false;}
 if(m_connection.isEmpty()){m_connection=QUuid::createUuid().toString();m_db=QSqlDatabase::addDatabase("QSQLITE",m_connection);m_db.setDatabaseName(m_path);m_db.setConnectOptions("QSQLITE_BUSY_TIMEOUT=1000");}
 if(!m_db.open()){fail(m_db.lastError().text());return false;}
 QSqlQuery q(m_db);
 for(const auto &sql:{"PRAGMA journal_mode=WAL","CREATE TABLE IF NOT EXISTS sessions(id TEXT PRIMARY KEY,track_id TEXT,title TEXT,artist TEXT,album TEXT,started INTEGER,duration REAL,listened REAL,qualified INTEGER)","CREATE TABLE IF NOT EXISTS segments(id TEXT PRIMARY KEY,session_id TEXT,start_ms INTEGER,end_ms INTEGER,seconds REAL)","CREATE INDEX IF NOT EXISTS segment_end ON segments(end_ms)","CREATE INDEX IF NOT EXISTS session_qualified ON sessions(qualified)"})if(!q.exec(sql)){fail(q.lastError().text());return false;}
 return true;
}

 void save(QVariantList session,QVariantList segment){m_pending.append({std::move(session),std::move(segment)});flushPending();}
 bool flushPending(){
  if(m_pending.isEmpty())return true;if(!open())return false;if(!m_db.transaction()){fail(m_db.lastError().text());return false;}
  QSqlQuery q(m_db);bool ok=true;
  for(const auto &snapshot:m_pending){
   q.prepare("INSERT INTO sessions VALUES(?,?,?,?,?,?,?,?,?) ON CONFLICT(id) DO UPDATE SET title=excluded.title,artist=excluded.artist,album=excluded.album,duration=excluded.duration,listened=excluded.listened,qualified=excluded.qualified");
   for(const auto &v:snapshot.first)q.addBindValue(v);if(!(ok=q.exec()))break;
   if(!snapshot.second.isEmpty()){
    q.prepare("INSERT INTO segments VALUES(?,?,?,?,?) ON CONFLICT(id) DO UPDATE SET end_ms=excluded.end_ms,seconds=excluded.seconds");for(const auto &v:snapshot.second)q.addBindValue(v);if(!(ok=q.exec()))break;
   }
  }
  if(!ok){fail(q.lastError().text());m_db.rollback();return false;}
  if(!m_db.commit()){fail(m_db.lastError().text());return false;}
  m_credits->release(m_pending.size());m_pending.clear();if(!error.isEmpty()){error.clear();m_failure("");}return true;
 }
QVariantMap trackSummary(const QSet<QString> &ids,bool &ok){
 ok=false;
 if(!flushPending()||!open())return {};
 QSqlQuery query(m_db);
 if(!query.exec("SELECT track_id,COUNT(*),MAX(qualified) FROM sessions WHERE qualified>0 GROUP BY track_id")){
  fail(query.lastError().text());return {};
 }
 QVariantMap tracks;
 while(query.next()){
  const auto id=query.value(0).toString();
  if(ids.contains(id))tracks.insert(id,QVariantMap{{"plays",query.value(1)},{"lastPlayed",query.value(2)}});
 }
 ok=!query.lastError().isValid();
 if(!ok)fail(query.lastError().text());
 return tracks;
}
 // The provisional thresholds can be tuned without changing stored rules.
 QStringList explore(const QVariantMap &rule,const QVariantList &candidates,int seed,bool enabled,bool &ok){
  constexpr qint64 day=86400000;
  constexpr int gemMinimum=3,gemRecentMaximum=1,repeatMinimum=3;
  constexpr int forgottenDays=90,repeatDays=30;
  const auto now=QDateTime::currentMSecsSinceEpoch();
  int days=rule.value("days").toInt();
  const auto mode=rule.value("criterion").toString();
  if(mode=="repeat"&&days==0)days=repeatDays;
  const qint64 cutoff=days>0?now-qint64(days)*day:1;
  const qint64 forgotten=now-forgottenDays*day;
  struct History {qint64 total=0,inWindow=0,last=0,recent=0;};
  QHash<QString,History> history;
  ok=false;
  if(enabled&&mode!="added"){
   if(!flushPending()||!open())return {};
   QSqlQuery query(m_db);
   query.prepare("SELECT track_id, COUNT(*), SUM(qualified>=:cutoff), MAX(qualified), SUM(qualified>=:forgotten) FROM sessions WHERE qualified>0 GROUP BY track_id");
   query.bindValue(":cutoff",cutoff);query.bindValue(":forgotten",forgotten);
   if(!query.exec()){fail(query.lastError().text());return {};}
   while(query.next())history.insert(query.value(0).toString(),{query.value(1).toLongLong(),query.value(2).toLongLong(),query.value(3).toLongLong(),query.value(4).toLongLong()});
   if(query.lastError().isValid()){fail(query.lastError().text());return {};}
  }
  struct Ranked {QString id;qint64 score;};
  QList<Ranked> ranked;ranked.reserve(candidates.size());
  for(const auto &item:candidates){
   const auto track=item.toMap();const auto id=track.value("id").toString();
   const auto h=history.value(id);const auto added=track.value("addedAt").toLongLong();
   if(mode=="most"&&h.inWindow>0)ranked.append({id,h.inWindow});
   else if(mode=="least")ranked.append({id,-h.inWindow});
   else if(mode=="never"&&h.total==0)ranked.append({id,0});
   else if(mode=="played"&&h.last>=cutoff)ranked.append({id,h.last});
   else if(mode=="added"&&added>=cutoff)ranked.append({id,added});
   else if(mode=="gems"&&h.total>=gemMinimum&&h.recent<=gemRecentMaximum)ranked.append({id,h.total});
   else if(mode=="favorites"&&track.value("favorite").toBool()&&h.last<forgotten)ranked.append({id,h.last});
   else if(mode=="repeat"&&h.inWindow>=repeatMinimum)ranked.append({id,h.inWindow});
  }
  // Canonicalize first so catalog reorderings do not reseed ties within a session.
  std::sort(ranked.begin(),ranked.end(),[](const auto &a,const auto &b){return a.id<b.id;});
  std::mt19937 random{static_cast<std::mt19937::result_type>(seed)};
  std::shuffle(ranked.begin(),ranked.end(),random);
  std::stable_sort(ranked.begin(),ranked.end(),[](const auto &a,const auto &b){return a.score>b.score;});
  QStringList result;result.reserve(ranked.size());
  for(const auto &row:ranked)result.append(row.id);
  ok=true;
  return result;
 }
QVariantMap report(int days,int limit=100){
 if(days!=0&&days!=7&&days!=30&&days!=90&&days!=180&&days!=365)days=7;
 flushPending();QVariantMap result{{"seconds",0.0},{"plays",0},{"uniqueTracks",0},{"tracks",QVariantList{}},{"artists",QVariantList{}},{"albums",QVariantList{}}};if(!open())return result;
 const qint64 cutoff=days==0?1:QDateTime::currentMSecsSinceEpoch()-qint64(days)*86400000;
 // Clip segments crossing the rolling window boundary; seeks and pauses split them.
 const QString span="SELECT session_id,SUM(seconds*MIN(1.0,MAX(0.0,(end_ms-:cutoff)*1.0/MAX(1,end_ms-start_ms)))) AS heard FROM segments WHERE end_ms>:cutoff GROUP BY session_id";
 // Public totals and rankings share the same admitted-session filter. Partial plays
 // remain private records and never contribute seconds, rows, artists or albums.
 const QString base=" FROM sessions s LEFT JOIN ("+span+") l ON l.session_id=s.id WHERE s.qualified>=:cutoff ";
 QSqlQuery q(m_db);q.prepare("SELECT COALESCE(SUM(l.heard),0)"+base);q.bindValue(":cutoff",cutoff);if(q.exec()&&q.next())result["seconds"]=q.value(0);
 q.prepare("SELECT COUNT(*),COUNT(DISTINCT track_id) FROM sessions WHERE qualified>=?");q.addBindValue(cutoff);if(q.exec()&&q.next()){result["plays"]=q.value(0);result["uniqueTracks"]=q.value(1);}
 for(const auto &kind:QStringList{"tracks","artists","albums"}){
  const QString group=kind=="tracks"?"s.track_id":kind=="artists"?"s.artist":"s.artist,s.album";
  q.prepare("SELECT s.title,s.artist,s.album,COALESCE(SUM(l.heard),0),COUNT(*),MAX(s.started)"+base+"GROUP BY "+group+" ORDER BY 4 DESC,5 DESC LIMIT :limit");q.bindValue(":cutoff",cutoff);q.bindValue(":limit",limit>0?limit:-1);QVariantList rows;
  if(q.exec())while(q.next())rows.append(QVariantMap{{"title",q.value(0)},{"artist",q.value(1)},{"album",q.value(2)},{"seconds",q.value(3)},{"plays",q.value(4)},{"lastPlayed",q.value(5)}});else fail(q.lastError().text());result[kind]=rows;
 }
 return result;
}

private:
 QString m_path,m_connection;QSqlDatabase m_db;QSemaphore *m_credits;
 std::function<void(QString)> m_failure;QList<QPair<QVariantList,QVariantList>> m_pending;
};

ListeningStats::ListeningStats(QObject *parent):QObject(parent),m_path(sonarPath(QStandardPaths::AppDataLocation)+"/listening.sqlite"){m_clock.start();}
ListeningStats::~ListeningStats(){finish();if(m_database){QMetaObject::invokeMethod(m_database,[this]{m_database->flushPending();},Qt::BlockingQueuedConnection);m_storageThread.quit();m_storageThread.wait();}}
void ListeningStats::fail(const QString &message){if(m_error==message)return;m_error=message;emit errorChanged();}
void ListeningStats::setAudio(AudioEngine *audio){
 if(m_audio)disconnect(m_audio,nullptr,this,nullptr);m_audio=audio;if(!audio)return;
 connect(audio,&AudioEngine::changed,this,[this]{observe(m_clock.elapsed(),QDateTime::currentMSecsSinceEpoch(),m_audio->position(),m_audio->playing(),m_audio->duration());});
 connect(audio,&AudioEngine::requestSeek,this,[this]{endSegment();m_valid=false;});
 connect(audio,&AudioEngine::requestClear,this,&ListeningStats::finish);
 connect(audio,&AudioEngine::ended,this,&ListeningStats::finish);
}
void ListeningStats::begin(const QVariantMap &track){
 finish();if(!m_enabled||track.value("id").toString().isEmpty())return;
 m_track=track;m_session=QUuid::createUuid().toString();m_started=QDateTime::currentMSecsSinceEpoch();m_duration=track.value("seconds").toDouble();m_listened=0;m_qualified=0;m_valid=false;m_lastFlush=m_clock.elapsed();
}
void ListeningStats::updateTrack(const QVariantMap &track){if(track.value("id")==m_track.value("id"))m_track=track;}
void ListeningStats::observe(qint64 now,qint64 utc,double position,bool playing,double duration){
 if(!m_enabled)return;
 if(m_session.isEmpty()&&playing&&!m_track.value("id").toString().isEmpty()){const auto track=m_track;begin(track);}
 if(m_session.isEmpty())return;
 if(duration>0&&std::isfinite(duration))m_duration=duration;
 const double elapsed=(now-m_lastMs)/1000.0,delta=position-m_position;
 if(m_valid&&m_previousPlaying&&elapsed>0&&elapsed<5&&delta>=0&&delta<=elapsed+0.25){
  const double heard=std::min(delta,elapsed);
  if(heard>0){
   if(m_segment.isEmpty()){m_segment=QUuid::createUuid().toString();m_segmentStart=utc-qRound64(heard*1000);m_segmentSeconds=0;}
   m_segmentEnd=utc;m_segmentSeconds+=heard;m_listened+=heard;
   if(!m_qualified&&m_duration>0&&m_listened+0.001>=m_duration/3)m_qualified=utc;
  }
 }else if(m_valid)endSegment();
 if(!playing&&m_previousPlaying)endSegment();
 m_valid=true;m_lastMs=now;m_position=position;m_previousPlaying=playing;
 if(now-m_lastFlush>=5000){flush();m_lastFlush=now;}
}
void ListeningStats::ensureStorage(){
 if(m_database)return;
 m_database=new StatsDatabase(m_path,&m_storageCredits,[this](QString error){QMetaObject::invokeMethod(this,[this,error]{fail(error);},Qt::QueuedConnection);});
 m_database->moveToThread(&m_storageThread);connect(&m_storageThread,&QThread::finished,m_database,&QObject::deleteLater);m_storageThread.setObjectName("SonarStatistics");m_storageThread.start();
}
bool ListeningStats::flush(){
 if(m_session.isEmpty()||m_listened<=0)return true;ensureStorage();
 if(!m_storageCredits.tryAcquire()){m_enabled=false;m_valid=false;fail("A gravação das estatísticas está indisponível; há 256 registros pendentes.");return false;}
 const QVariantList session{m_session,m_track.value("id"),m_track.value("title"),m_track.value("artist"),m_track.value("album"),m_started,m_duration,m_listened,m_qualified};
 const QVariantList segment=m_segment.isEmpty()?QVariantList{}:QVariantList{m_segment,m_session,m_segmentStart,m_segmentEnd,m_segmentSeconds};
 QMetaObject::invokeMethod(m_database,[this,session,segment]{m_database->save(session,segment);},Qt::QueuedConnection);return true;
}
void ListeningStats::endSegment(){if(flush()){m_segment.clear();m_segmentSeconds=0;}}
void ListeningStats::finish(){endSegment();m_session.clear();m_valid=false;m_previousPlaying=false;}
QVariantMap ListeningStats::report(int days){
 if(!m_enabled&&!m_database)return {{"seconds",0.0},{"plays",0},{"uniqueTracks",0},{"tracks",QVariantList{}},{"artists",QVariantList{}},{"albums",QVariantList{}}};
 flush();ensureStorage();QVariantMap result;QString error;
 QMetaObject::invokeMethod(m_database,[&]{result=m_database->report(days);error=m_database->error;},Qt::BlockingQueuedConnection);
 if(!error.isEmpty())fail(error);return result;
}

int ListeningStats::requestReport(int days,int limit){
 const int request=++m_reportRequest;
 if(!m_enabled&&!m_database){
  QMetaObject::invokeMethod(this,[this,request]{emit reportReady(request,{});},Qt::QueuedConnection);
  return request;
 }
 flush();ensureStorage();
 QMetaObject::invokeMethod(m_database,[this,request,days,limit]{
  auto summary=m_database->report(days,limit);
  QMetaObject::invokeMethod(this,[this,request,summary=std::move(summary)]{
   emit reportReady(request,summary);
  },Qt::QueuedConnection);
 },Qt::QueuedConnection);
 return request;
}

int ListeningStats::requestExplore(const QVariantMap &rule,const QVariantList &candidates,int seed){
 const int request=++m_reportRequest;
 const bool useHistory=m_enabled;
 flush();ensureStorage();
 QMetaObject::invokeMethod(m_database,[this,request,rule,candidates,seed,useHistory]{
  bool available=false;
  auto ids=m_database->explore(rule,candidates,seed,useHistory,available);
  QMetaObject::invokeMethod(this,[this,request,ids=std::move(ids),available]{
   emit exploreReady(request,ids,available);
  },Qt::QueuedConnection);
 },Qt::QueuedConnection);
 return request;
}

void ListeningStats::requestTrackSummary(int token,const QStringList &ids){
 if(!m_enabled&&!m_database){emit trackSummaryReady(token,{},false);return;}
 flush();ensureStorage();
 QSet<QString> wanted(ids.begin(),ids.end());
 QMetaObject::invokeMethod(m_database,[this,token,wanted=std::move(wanted)]{
  bool available=false;
  auto tracks=m_database->trackSummary(wanted,available);
  QMetaObject::invokeMethod(this,[this,token,tracks=std::move(tracks),available]{
   emit trackSummaryReady(token,tracks,available);
  },Qt::QueuedConnection);
 },Qt::QueuedConnection);
}
