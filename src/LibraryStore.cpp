#include "LibraryStore.h"
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDir>
#include <QFileInfo>
#include <QLockFile>
#include <QUuid>
#include <QUrl>
#include <QElapsedTimer>

LibraryStore::LibraryStore(QString path,QObject *parent):QThread(parent),m_path(std::move(path)){}
LibraryStore::~LibraryStore(){finish();}
void LibraryStore::finish(){
 {QMutexLocker lock(&m_mutex);m_stop=true;m_wake.wakeAll();}
 wait();
}
void LibraryStore::save(QVariantList tracks,QStringList roots,quint64 revision,QVariantMap playlists){
 QMutexLocker lock(&m_mutex);m_playlists=std::move(playlists);m_tracks=std::move(tracks);m_roots=std::move(roots);m_revision=revision;m_dirty=true;m_wake.wakeAll();
}
void LibraryStore::run(){
 if(!QDir().mkpath(QFileInfo(m_path).absolutePath())){emit failed("Não foi possível criar a pasta do banco de dados.",true);return;}
 QLockFile lock(m_path+".lock");lock.setStaleLockTime(0);
 if(!lock.tryLock(0)){emit failed("A biblioteca está aberta em outra instância do Sonar. Feche-a e reabra este player.",true);return;}
 const auto connection=QUuid::createUuid().toString();
 {
  auto db=QSqlDatabase::addDatabase("QSQLITE",connection);db.setDatabaseName(m_path);db.setConnectOptions("QSQLITE_BUSY_TIMEOUT=3000");
  auto execute=[&](const QString &sql){QSqlQuery query(db);if(!query.exec(sql))throw query.lastError().text();};
  try {
   if(!db.open())throw db.lastError().text();
   QSqlQuery version(db);if(!version.exec("PRAGMA user_version")||!version.next())throw version.lastError().text();
   int schema=version.value(0).toInt();version.finish();
   if(schema>2)throw QString("Este banco foi criado por uma versão mais nova do Sonar. Nenhum dado foi alterado.");
   if(schema==0){
    if(!db.transaction())throw db.lastError().text();
    try {
     execute("CREATE TABLE tracks(id TEXT PRIMARY KEY, path TEXT NOT NULL UNIQUE, metadata TEXT NOT NULL, favorite INTEGER NOT NULL, in_playlist INTEGER NOT NULL, position INTEGER NOT NULL)");
     execute("CREATE TABLE roots(path TEXT PRIMARY KEY)");execute("PRAGMA user_version=1");
     if(!db.commit())throw db.lastError().text();
    }catch(...){db.rollback();throw;}
   }
   if(schema<2){
    if(!db.transaction())throw db.lastError().text();
    try{execute("CREATE TABLE IF NOT EXISTS app_state(key TEXT PRIMARY KEY,value TEXT NOT NULL)");execute("PRAGMA user_version=2");if(!db.commit())throw db.lastError().text();}catch(...){db.rollback();throw;}
   }
   QVariantMap playlistState;
   QSqlQuery stateQuery(db);if(!stateQuery.exec("SELECT value FROM app_state WHERE key='playlists'"))throw stateQuery.lastError().text();
   if(stateQuery.next()){QJsonParseError error;auto json=QJsonDocument::fromJson(stateQuery.value(0).toByteArray(),&error);if(error.error!=QJsonParseError::NoError||!json.isObject())throw QString("Playlists inválidas no banco; o arquivo foi preservado.");playlistState=json.object().toVariantMap();}stateQuery.finish();
   QVariantList tracks;QStringList roots;QHash<QString,QVariantList> savedRows;
   QSqlQuery query(db);
   if(!query.exec("SELECT id,path,metadata,favorite,in_playlist,position FROM tracks ORDER BY position"))throw query.lastError().text();
   while(query.next()){
    QJsonParseError error;const auto json=QJsonDocument::fromJson(query.value(2).toByteArray(),&error);
    if(error.error!=QJsonParseError::NoError||!json.isObject())throw QString("Metadados inválidos no banco; o arquivo foi preservado.");
    savedRows.insert(query.value(0).toString(),{query.value(0).toString(),query.value(1).toString(),query.value(2).toString(),query.value(3).toBool(),query.value(4).toBool(),query.value(5).toInt()});
    auto track=json.object().toVariantMap();track["id"]=query.value(0);track["fileUrl"]=QUrl(query.value(1).toString());track["favorite"]=query.value(3).toBool();track["inPlaylist"]=query.value(4).toBool();tracks.append(track);
   }
   if(!query.exec("SELECT path FROM roots ORDER BY rowid"))throw query.lastError().text();
   while(query.next())roots.append(query.value(0).toString());query.finish();
   execute("PRAGMA journal_mode=WAL");execute("PRAGMA synchronous=NORMAL");
   emit loaded(tracks,roots,playlistState);
   while(true){
    QVariantList snapshot;QStringList directories;quint64 revision;QVariantMap lists;
    {
     QMutexLocker guard(&m_mutex);
     while(!m_dirty&&!m_stop)m_wake.wait(&m_mutex);
     if(!m_dirty&&m_stop)break;
     // Coalesce import batches; shutdown still flushes the last complete snapshot.
     QElapsedTimer batch;batch.start();while(!m_stop){const auto remaining=120-batch.elapsed();if(remaining<=0)break;m_wake.wait(&m_mutex,ulong(remaining));}
     lists=std::move(m_playlists);snapshot=std::move(m_tracks);directories=std::move(m_roots);revision=m_revision;m_dirty=false;
    }
    try {
     QHash<QString,QVariantList> nextRows;QList<QVariantList> updates;int position=0;
     for(const auto &entry:snapshot){
      auto track=entry.toMap();QVariantList values{track["id"].toString(),track["fileUrl"].toUrl().toString(QUrl::FullyEncoded)};
      const bool favorite=track.take("favorite").toBool(),included=track.take("inPlaylist").toBool();track.remove("cover");track.remove("fileUrl");
      values.append(QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(track)).toJson(QJsonDocument::Compact)));values.append(favorite);values.append(included);values.append(position++);
      const auto id=values[0].toString();if(savedRows.value(id)!=values)updates.append(values);nextRows.insert(id,values);
     }
     QStringList removed;for(auto it=savedRows.begin();it!=savedRows.end();++it)if(!nextRows.contains(it.key()))removed.append(it.key());
     if(!updates.isEmpty()||!removed.isEmpty()||directories!=roots||lists!=playlistState){
      if(!db.transaction())throw db.lastError().text();
      QSqlQuery insert(db);if(!insert.prepare("DELETE FROM tracks WHERE id=?"))throw insert.lastError().text();
      for(const auto &id:removed){insert.bindValue(0,id);if(!insert.exec())throw insert.lastError().text();}
      if(!insert.prepare("INSERT INTO tracks VALUES(?,?,?,?,?,?) ON CONFLICT(id) DO UPDATE SET path=excluded.path,metadata=excluded.metadata,favorite=excluded.favorite,in_playlist=excluded.in_playlist,position=excluded.position"))throw insert.lastError().text();
      for(const auto &values:updates){for(int i=0;i<values.size();++i)insert.bindValue(i,values[i]);if(!insert.exec())throw insert.lastError().text();}
      if(directories!=roots){execute("DELETE FROM roots");if(!insert.prepare("INSERT INTO roots VALUES(?)"))throw insert.lastError().text();for(const auto &root:directories){insert.bindValue(0,root);if(!insert.exec())throw insert.lastError().text();}}
      if(lists!=playlistState){if(!insert.prepare("INSERT INTO app_state VALUES('playlists',?) ON CONFLICT(key) DO UPDATE SET value=excluded.value"))throw insert.lastError().text();insert.bindValue(0,QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(lists)).toJson(QJsonDocument::Compact)));if(!insert.exec())throw insert.lastError().text();}
      if(!db.commit())throw db.lastError().text();
     }
     savedRows=std::move(nextRows);roots=directories;playlistState=lists;emit saved(revision);
    }catch(const QString &error){db.rollback();emit failed("Não foi possível salvar a biblioteca: "+error,false);}
   }
  }catch(const QString &error){emit failed("Não foi possível abrir a biblioteca: "+error,true);}
  db.close();
 }
 QSqlDatabase::removeDatabase(connection);
}
