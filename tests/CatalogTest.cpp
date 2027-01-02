#include "TestTools.h"
#include "TagLibPath.h"
#include <QtTest>
#include "Catalog.h"
#include "PlaylistFile.h"
#include "MetadataReader.h"
#include <QTemporaryDir>
#include <QFile>
#include <QTimer>
#include <QProcess>
#include <QSqlDatabase>
#include <QSqlQuery>
#include "WaveFixture.h"
#include <taglib/fileref.h>
#include <taglib/tag.h>
class CatalogTest : public QObject {
 Q_OBJECT
private slots:
 void detachedQueuePreservesSavedDefinitionsAcrossRestarts(){
  QTemporaryDir dir;const auto db=dir.filePath("library.sqlite");
  QString first,second,smart;
  {
   Catalog catalog(nullptr,false,db);QTRY_VERIFY(catalog.libraryReady());
   first=catalog.addFiles({QUrl::fromLocalFile(wave(dir.filePath("first.wav"),.1))});
   second=catalog.addFiles({QUrl::fromLocalFile(wave(dir.filePath("second.wav"),.1))});
   QTRY_COMPARE(catalog.metadataPending(),0);
   QVERIFY(!first.isEmpty()&&!second.isEmpty());
   QVERIFY(catalog.saveSelection("Smart",{first},{{"criterion","least"},{"days",30}}));
   smart=catalog.playlistEntries().last().toMap().value("id").toString();
   catalog.detachPlayback();
   QCOMPARE(catalog.replacePlaybackIds({second,first}),QStringList({second,first}));
   QCOMPARE(catalog.playlistTrackIds("default"),QStringList({first,second}));
  }
  {
   Catalog catalog(nullptr,false,db);QTRY_VERIFY(catalog.libraryReady());
   QCOMPARE(catalog.playlistTrackIds("default"),QStringList({first,second}));
   QCOMPARE(catalog.playbackNeighbor("",1,false).value("track").toMap().value("id").toString(),second);
   QCOMPARE(catalog.playlistEntries().last().toMap().value("id").toString(),smart);
   QCOMPARE(catalog.playlistEntries().last().toMap().value("rule").toMap().value("days").toInt(),30);
   QVERIFY(catalog.selectPlaylist(0));
   QCOMPARE(catalog.playbackNeighbor("",1,false).value("track").toMap().value("id").toString(),first);
  }
 }

 void removeLibraryAndFolderPersist(){
  QTemporaryDir dir;QDir root(dir.path());QVERIFY(root.mkpath("music/sub"));QVERIFY(root.mkpath("music-other"));
  const auto a=wave(dir.filePath("music/a.wav"),.1),b=wave(dir.filePath("music/sub/b.wav"),.1),c=wave(dir.filePath("music-other/c.wav"),.1);const auto db=dir.filePath("remove.sqlite");QString keep;
  {Catalog cat(nullptr,false,db);QTRY_VERIFY(cat.libraryReady());QVERIFY(cat.addFolder(QUrl::fromLocalFile(dir.filePath("music"))));QTRY_VERIFY(!cat.scanning());QTRY_COMPARE(cat.metadataPending(),0);QCOMPARE(cat.tracks().size(),2);keep=cat.addFiles({QUrl::fromLocalFile(c)});QTRY_COMPARE(cat.metadataPending(),0);
   QVERIFY(cat.createPlaylist("copy",true));cat.removeFolder(QDir(dir.filePath("music")).canonicalPath());QCOMPARE(cat.tracks().size(),1);QCOMPARE(cat.trackById(keep)["fileUrl"].toUrl(),QUrl::fromLocalFile(c));QVERIFY(cat.folders().isEmpty());QVERIFY(cat.selectPlaylist(0));QCOMPARE(cat.playlistCount(),1);QVERIFY(QFile::exists(a));QVERIFY(QFile::exists(b));QTRY_VERIFY(!cat.saving());}
  {Catalog cat(nullptr,false,db);QTRY_VERIFY(cat.libraryReady());QCOMPARE(cat.tracks().size(),1);QVERIFY(cat.folders().isEmpty());cat.removeFromLibrary({keep});QCOMPARE(cat.tracks().size(),0);QVERIFY(QFile::exists(c));QTRY_VERIFY(!cat.saving());}
  {Catalog cat(nullptr,false,db);QTRY_VERIFY(cat.libraryReady());QVERIFY(cat.tracks().isEmpty());}
 }
 void manualOrderDirection(){
  Catalog c;auto a=c.filteredTracks(0,"",0,true),b=c.filteredTracks(0,"",0,false);QCOMPARE(a.first(),b.last());QCOMPARE(a.last(),b.first());
 }
 void likedAndFavoritesPersistIndependently(){
  QTemporaryDir dir;QString id;const auto db=dir.filePath("library.sqlite"),song=wave(dir.filePath("song.wav"),1);
  {Catalog c(nullptr,false,db);QTRY_VERIFY(c.libraryReady());id=c.addFiles({QUrl::fromLocalFile(song)});QTRY_COMPARE(c.metadataPending(),0);
   c.toggleLiked(id);QCOMPARE(c.filteredTracks(3,"",5,true).size(),1);QCOMPARE(c.filteredTracks(2,"",5,true).size(),0);
   c.toggleFavorite(id);QCOMPARE(c.filteredTracks(2,"",5,true).size(),1);c.clearPlaylist();QCOMPARE(c.filteredTracks(3,"",5,true).size(),1);}
  {Catalog c(nullptr,false,db);QTRY_VERIFY(c.libraryReady());QVERIFY(c.trackById(id)["liked"].toBool());QVERIFY(c.trackById(id)["favorite"].toBool());c.toggleLiked(id);QCOMPARE(c.filteredTracks(3,"",5,true).size(),0);QCOMPARE(c.filteredTracks(2,"",5,true).size(),1);}
  {Catalog c(nullptr,false,db);QTRY_VERIFY(c.libraryReady());QVERIFY(!c.trackById(id)["liked"].toBool());QVERIFY(c.trackById(id)["favorite"].toBool());}
 }
 void migrateLegacyPlaylists(){
  QTemporaryDir dir;const auto path=dir.filePath("legacy.sqlite"),song=wave(dir.filePath("song.wav"),1);QString id;
  {Catalog catalog(nullptr,false,path);QTRY_VERIFY(catalog.libraryReady());id=catalog.addFiles({QUrl::fromLocalFile(song)});catalog.toggleFavorite(id);QTRY_COMPARE(catalog.metadataPending(),0);QTRY_VERIFY(!catalog.saving());}
  {auto db=QSqlDatabase::addDatabase("QSQLITE","legacy-fixture");db.setDatabaseName(path);QVERIFY(db.open());QSqlQuery query(db);QVERIFY(query.exec("DROP TABLE app_state"));QVERIFY(query.exec("PRAGMA user_version=1"));db.close();}QSqlDatabase::removeDatabase("legacy-fixture");
  {Catalog catalog(nullptr,false,path);QTRY_VERIFY(catalog.libraryReady());QVERIFY(catalog.storageError().isEmpty());QCOMPARE(catalog.playlistNames(),QStringList{"Playlist"});QCOMPARE(catalog.playlistCount(),1);QVERIFY(catalog.trackById(id)["favorite"].toBool());QVERIFY(catalog.createPlaylist("Migrated",true));QTRY_VERIFY(!catalog.saving());}
  {Catalog catalog(nullptr,false,path);QTRY_VERIFY(catalog.libraryReady());QCOMPARE(catalog.playlistNames().size(),2);QCOMPARE(catalog.playlistCount(),1);QVERIFY(catalog.trackById(id)["favorite"].toBool());}
 }
 void namedPlaylistsPersist(){
  QTemporaryDir dir;const auto db=dir.filePath("lists.sqlite");const auto a=QUrl::fromLocalFile(wave(dir.filePath("first.wav"),1)),b=QUrl::fromLocalFile(wave(dir.filePath("second.wav"),1));QString first,second;
  {Catalog catalog(nullptr,false,db);QTRY_VERIFY(catalog.libraryReady());first=catalog.addFiles({a});second=catalog.addFiles({b});QTRY_COMPARE(catalog.metadataPending(),0);catalog.toggleFavorite(first);
   QVERIFY(catalog.renamePlaylist("Original"));QVERIFY(catalog.createPlaylist("Copy",true));QCOMPARE(catalog.playlistCount(),2);catalog.reorderPlaylist({second,first});
   QVERIFY(catalog.createPlaylist("Empty"));QCOMPARE(catalog.playlistCount(),0);catalog.addFiles({a});QCOMPARE(catalog.playlistCount(),1);QVERIFY(catalog.trackById(first)["favorite"].toBool());
   QVERIFY(!catalog.createPlaylist("copy"));QVERIFY(!catalog.renamePlaylist("Original"));QVERIFY(catalog.renamePlaylist("Single"));QVERIFY(catalog.selectPlaylist(1));QCOMPARE(catalog.filteredTracks(0,"",0,true).first().toMap()["id"].toString(),second);
   QTRY_VERIFY(!catalog.saving());}
  {Catalog catalog(nullptr,false,db);QTRY_VERIFY(catalog.libraryReady());QCOMPARE(catalog.playlistNames(),QStringList({"Original","Copy","Single"}));QCOMPARE(catalog.activePlaylistIndex(),1);QCOMPARE(catalog.playlistCount(),2);QCOMPARE(catalog.filteredTracks(0,"",0,true).first().toMap()["id"].toString(),second);QVERIFY(catalog.selectPlaylist(2));QCOMPARE(catalog.playlistCount(),1);QVERIFY(catalog.trackById(first)["favorite"].toBool());QVERIFY(catalog.deletePlaylist());QCOMPARE(catalog.playlistNames().size(),2);QCOMPARE(catalog.tracks().size(),2);QVERIFY(QFile::exists(a.toLocalFile()));QVERIFY(catalog.selectPlaylist(0));QCOMPARE(catalog.playlistCount(),2);}
 }
 void playlistActionsById(){
  QTemporaryDir dir;Catalog catalog(nullptr,false,dir.filePath("lists.sqlite"));QTRY_VERIFY(catalog.libraryReady());
  QVERIFY(catalog.createPlaylist("Mixtape"));
  const auto original=catalog.playlistEntries().last().toMap();const auto id=original.value("id").toString();
  QVERIFY(catalog.duplicatePlaylist(id,"Mixtape copy"));
  QCOMPARE(catalog.playlistEntries().last().toMap().value("name").toString(),QString("Mixtape copy"));
  QVERIFY(catalog.renamePlaylistById(id,"Evening mix"));
  QCOMPARE(catalog.playlistEntries().at(1).toMap().value("name").toString(),QString("Evening mix"));
  QVERIFY(catalog.deletePlaylistById(id));
  bool found=false;for(const auto &entry:catalog.playlistEntries())if(entry.toMap().value("id").toString()==id)found=true;QVERIFY(!found);
 }

 void playlistFormats_data(){QTest::addColumn<QString>("extension");QTest::newRow("Sonar")<<QString("sonar.json");QTest::newRow("M3U")<<QString("m3u");QTest::newRow("M3U8")<<QString("m3u8");}
 void playlistFormats(){
  QFETCH(QString,extension);QTemporaryDir directory;QVERIFY(directory.isValid());QVERIFY(QDir(directory.path()).mkpath("lists"));
  const auto first=QUrl::fromLocalFile(wave(directory.filePath("ação # 100%.wav"),0.1));const auto absent=QUrl::fromLocalFile(directory.filePath("missing.wav"));
  const QVariantList tracks{QVariantMap{{"fileUrl",first},{"title","Uma música"},{"artist","Artista"},{"seconds",123}},QVariantMap{{"fileUrl",absent},{"title","Ausente"},{"seconds",456}}};
  const auto path=directory.filePath("lists/test."+extension);QString error;QVERIFY2(PlaylistFile::write(path,tracks,&error),qPrintable(error));const auto read=PlaylistFile::read(path);QVERIFY2(read.error.isEmpty(),qPrintable(read.error));QCOMPARE(read.tracks.size(),2);QCOMPARE(read.tracks[0].toMap()["fileUrl"].toUrl(),first);QCOMPARE(read.tracks[1].toMap()["fileUrl"].toUrl(),absent);QCOMPARE(read.tracks[0].toMap()["seconds"].toInt(),123);
  if(extension!="sonar.json"){QFile file(path);QVERIFY(file.open(QIODevice::ReadOnly));QVERIFY(file.readAll().contains("../"));}
 }
 void playlistParsingErrors(){
  QTemporaryDir directory;QVERIFY(directory.isValid());auto put=[&](const QString &name,const QByteArray &bytes){const auto path=directory.filePath(name);QFile file(path);if(!file.open(QIODevice::WriteOnly))return QString();file.write(bytes);return path;};
  QVERIFY(!PlaylistFile::read(put("bad.json","{bad")).error.isEmpty());
  QVERIFY(!PlaylistFile::read(put("future.json",R"({"format":"sonar-playlist","version":2,"tracks":[]})")).error.isEmpty());
  QVERIFY(!PlaylistFile::read(put("remote.m3u8","https://example.com/track.mp3\n")).error.isEmpty());
  auto path=put("mixed.m3u8",QByteArray::fromHex("efbbbf")+"#EXTM3U\r\n#EXTINF:65,Example\r\n./song.wav\r\nhttps://example.com/a\r\nfile://server/share/a.mp3\n");
  const auto mixed=PlaylistFile::read(path);QVERIFY(mixed.error.isEmpty());QCOMPARE(mixed.tracks.size(),1);QCOMPARE(mixed.skipped,2);QCOMPARE(mixed.tracks[0].toMap()["seconds"].toInt(),65);
  const auto legacy=QByteArray("caf")+char(0xe9)+".wav\n";QVERIFY(PlaylistFile::read(put("legacy.m3u",legacy)).error.isEmpty());QVERIFY(!PlaylistFile::read(put("bad.m3u8",legacy)).error.isEmpty());
  QVERIFY(PlaylistFile::read(put("empty.m3u8","#EXTM3U\n")).error.isEmpty());
 }
 void playlistImportPreservesLibrary(){
  QTemporaryDir directory;QVERIFY(directory.isValid());const auto a=QUrl::fromLocalFile(wave(directory.filePath("a.wav"),0.1));const auto b=QUrl::fromLocalFile(wave(directory.filePath("b.wav"),0.1));const auto c=QUrl::fromLocalFile(wave(directory.filePath("c.wav"),0.1));const auto missing=QUrl::fromLocalFile(directory.filePath("missing.wav"));const auto db=directory.filePath("library.sqlite");QString favoriteId;
  const auto path=directory.filePath("mix.sonar.json");QString error;
  QVERIFY(PlaylistFile::write(path,{QVariantMap{{"fileUrl",b},{"id","untrusted-id"},{"favorite",false}},QVariantMap{{"fileUrl",missing},{"title","Missing song"}},QVariantMap{{"fileUrl",c}},QVariantMap{{"fileUrl",b}}},&error));
  {Catalog catalog(nullptr,false,db);QTRY_VERIFY(catalog.libraryReady());catalog.addFiles({a,c,b});QTRY_COMPARE(catalog.metadataPending(),0);favoriteId=catalog.tracks()[2].toMap()["id"].toString();catalog.toggleFavorite(favoriteId);catalog.clearPlaylist();catalog.setInPlaylist(catalog.tracks()[0].toMap()["id"].toString(),true);
   QSignalSpy done(&catalog,&Catalog::playlistImported);QVERIFY(catalog.addPlaylist(QUrl::fromLocalFile(path)));QTRY_VERIFY(!catalog.scanning());QCOMPARE(done.count(),1);QCOMPARE(done[0][0].toInt(),3);QCOMPARE(done[0][1].toInt(),1);QVERIFY(done[0][3].toString().isEmpty());QCOMPARE(catalog.tracks().size(),4);QVERIFY(catalog.trackById(favoriteId)["favorite"].toBool());
   auto rows=catalog.filteredTracks(0,"",0,true);QCOMPARE(rows[0].toMap()["fileUrl"].toUrl(),a);QCOMPARE(rows[1].toMap()["fileUrl"].toUrl(),b);QCOMPARE(rows[2].toMap()["fileUrl"].toUrl(),missing);QCOMPARE(rows[3].toMap()["fileUrl"].toUrl(),c);QVERIFY(rows[2].toMap()["missing"].toBool());QCOMPARE(catalog.resolveIds(catalog.idsForTracks(rows)).size(),3);
   QVERIFY(catalog.addPlaylist(QUrl::fromLocalFile(path)));QTRY_VERIFY(!catalog.scanning());QCOMPARE(catalog.tracks().size(),4);
   const auto before=catalog.tracks();QFile invalid(directory.filePath("bad.json"));QVERIFY(invalid.open(QIODevice::WriteOnly));invalid.write("{}");invalid.close();QVERIFY(catalog.addPlaylist(QUrl::fromLocalFile(invalid.fileName())));QTRY_VERIFY(!catalog.scanning());QCOMPARE(catalog.tracks(),before);QVERIFY(!done.last()[3].toString().isEmpty());
  }
  Catalog restored(nullptr,false,db);QTRY_VERIFY(restored.libraryReady());QCOMPARE(restored.playlistCount(),4);QVERIFY(restored.trackById(favoriteId)["favorite"].toBool());QVERIFY(restored.tracks()[2].toMap()["missing"].toBool());
  wave(missing.toLocalFile(),0.1);QVERIFY(restored.addPlaylist(QUrl::fromLocalFile(path)));QTRY_VERIFY(!restored.scanning());QTRY_COMPARE(restored.metadataPending(),0);QCOMPARE(restored.tracks().size(),4);QVERIFY(!restored.tracks()[2].toMap()["missing"].toBool());
  const auto fileKey=restored.trackById(favoriteId)["fileKey"];QVERIFY(QFile::remove(b.toLocalFile()));QVERIFY(restored.addPlaylist(QUrl::fromLocalFile(path)));QTRY_VERIFY(!restored.scanning());QVERIFY(restored.trackById(favoriteId)["missing"].toBool());QCOMPARE(restored.trackById(favoriteId)["fileKey"],fileKey);QVERIFY(restored.trackById(favoriteId)["favorite"].toBool());
 }
 void playlistBatch3000(){
  QTemporaryDir directory;QVERIFY(directory.isValid());QString text="#EXTM3U\n";for(int i=0;i<3000;++i)text+=QString("missing-%1.wav\n").arg(i);
  QFile file(directory.filePath("large.m3u8"));QVERIFY(file.open(QIODevice::WriteOnly));file.write(text.toUtf8());file.close();Catalog catalog(nullptr,false);QSignalSpy done(&catalog,&Catalog::playlistImported);int ticks=0;QTimer timer;timer.setInterval(1);connect(&timer,&QTimer::timeout,[&]{++ticks;});timer.start();QVERIFY(catalog.addPlaylist(QUrl::fromLocalFile(file.fileName())));QTRY_VERIFY_WITH_TIMEOUT(!catalog.scanning(),15000);QCOMPARE(catalog.tracks().size(),3000);QCOMPARE(done[0][1].toInt(),3000);QVERIFY(ticks>0);
 }
 void favoriteUsesStableIdentity() {
  Catalog c; auto id=c.tracks()[2].toMap()["id"].toString();
  c.toggleFavorite(id);c.move(id,-1);
  int favorites=0;
  for(const auto &v:c.tracks()) {auto t=v.toMap();if(t["favorite"].toBool()){++favorites;QCOMPARE(t["id"].toString(),id);}}
  QCOMPARE(favorites,1);
  c.toggleFavorite(id);
  for(const auto &v:c.tracks()) QVERIFY(!v.toMap()["favorite"].toBool());
 }
 void playlistEditsPreserveLibraryAndFavorites() {
  Catalog c;const auto id=c.tracks()[0].toMap()["id"].toString();const auto target=c.tracks()[3].toMap()["id"].toString();
  c.toggleFavorite(id);c.setInPlaylist(id,false);
  QCOMPARE(c.tracks().size(),8);QVERIFY(c.tracks()[0].toMap()["favorite"].toBool());QVERIFY(!c.tracks()[0].toMap()["inPlaylist"].toBool());
  c.setInPlaylist(id,true);c.moveBefore(id,target);QCOMPARE(c.tracks()[2].toMap()["id"].toString(),id);
  c.moveBefore(id,"");QCOMPARE(c.tracks().last().toMap()["id"].toString(),id);
  c.reset();QCOMPARE(c.tracks()[0].toMap()["id"].toString(),id);QVERIFY(!c.tracks()[0].toMap()["favorite"].toBool());
 }
 void localFilesDeduplicateAndReceiveMetadata(){
  QTemporaryDir directory;QVERIFY(directory.isValid());auto path=directory.filePath("song.wav");QFile file(path);QVERIFY(file.open(QIODevice::WriteOnly));file.write("fixture");file.close();
  Catalog catalog(nullptr,false);QVERIFY(catalog.tracks().isEmpty());
  const auto url=QUrl::fromLocalFile(path);const auto id=catalog.addFiles({url,url});QVERIFY(!id.isEmpty());QCOMPARE(catalog.tracks().size(),1);
  catalog.toggleFavorite(id);catalog.updateMetadata(url,{{"title","Tagged title"},{"seconds",123},{"id","wrong"}});
  const auto track=catalog.tracks().first().toMap();QCOMPARE(track["title"].toString(),QString("Tagged title"));QCOMPARE(track["id"].toString(),id);QVERIFY(track["favorite"].toBool());
  catalog.addFiles({QUrl("https://example.com/a.mp3"),QUrl::fromLocalFile(directory.filePath("missing.wav"))});QCOMPARE(catalog.tracks().size(),1);
 }
 void asynchronousImportAndPriority(){
  QTemporaryDir directory;QVERIFY(directory.isValid());const auto base=wave(directory.filePath("base.wav"),0.02);QVariantList files;
  for(int i=0;i<150;++i){const auto path=directory.filePath(QString::number(i)+".wav");QVERIFY(QFile::copy(base,path));files.append(QUrl::fromLocalFile(path));}
  Catalog catalog(nullptr,false);catalog.setMetadataPaused(true);QVERIFY(catalog.addFilesAsync(files));QVERIFY(catalog.scanning());QVERIFY(!catalog.addFilesAsync(files));
  QTRY_VERIFY_WITH_TIMEOUT(!catalog.scanning(),5000);QCOMPARE(catalog.tracks().size(),150);QCOMPARE(catalog.metadataPending(),150);
  const auto last=catalog.tracks().last().toMap();catalog.prioritizeMetadata({last["id"].toString()});
  catalog.setMetadataPaused(false);QTRY_COMPARE_WITH_TIMEOUT(catalog.metadataPending(),0,5000);
  QCOMPARE(catalog.trackById(last["id"].toString())["metadataStatus"].toString(),QString("ready"));
  QVERIFY(catalog.addFilesAsync(files));QTRY_VERIFY(!catalog.scanning());QCOMPARE(catalog.tracks().size(),150);
 }
 void metadataReaderPrioritizesQueue(){
  QTemporaryDir directory;QVERIFY(directory.isValid());QList<QUrl> files;
  for(int i=0;i<100;++i)files.append(QUrl::fromLocalFile(wave(directory.filePath(QString::number(i)+".wav"),0.01)));
  MetadataReader reader;reader.setPaused(true);QSignalSpy batches(&reader,&MetadataReader::batchReady);reader.enqueue(files);reader.start();
  reader.prioritize({files.last(),files[98]});QCOMPARE(batches.count(),0);reader.setPaused(false);
  QTRY_VERIFY_WITH_TIMEOUT(!batches.isEmpty(),3000);const auto first=batches.first()[0].toList();QVERIFY(first.size()>=2);QCOMPARE(first[0].toMap()["source"].toUrl(),files.last());QCOMPARE(first[1].toMap()["source"].toUrl(),files[98]);
 }
 void metadataBeforePlayback(){
  QTemporaryDir directory;QVERIFY(directory.isValid());const auto path=wave(directory.filePath("nome-do-arquivo.wav"),0.1);
  {TagLib::FileRef file(TagLibPath(path).data());QVERIFY(!file.isNull());file.tag()->setTitle(TagLib::String("Título correto",TagLib::String::UTF8));file.tag()->setArtist("Artista");file.tag()->setAlbum("Album");file.tag()->setYear(2002);file.tag()->setTrack(7);QVERIFY(file.save());}
  Catalog catalog(nullptr,false);const auto id=catalog.addFiles({QUrl::fromLocalFile(path)});catalog.toggleFavorite(id);
  QTRY_COMPARE_WITH_TIMEOUT(catalog.metadataPending(),0,5000);
  const auto track=catalog.tracks().first().toMap();QCOMPARE(track["title"].toString(),QString("Título correto"));QCOMPARE(track["artist"].toString(),QString("Artista"));QCOMPARE(track["album"].toString(),QString("Album"));QCOMPARE(track["year"].toInt(),2002);QCOMPARE(track["trackNumber"].toInt(),7);QVERIFY(track["seconds"].toInt()>0);QVERIFY(track["favorite"].toBool());QCOMPARE(track["id"].toString(),id);
 }
 void metadataFormats_data(){
  QTest::addColumn<QString>("encoding");QTest::addColumn<QString>("extension");
  QTest::newRow("FLAC")<<QString("flacenc")<<QString("flac");
  QTest::newRow("MP3")<<QString("lamemp3enc ! xingmux ! id3v2mux")<<QString("mp3");
  QTest::newRow("Vorbis")<<QString("vorbisenc ! oggmux")<<QString("ogg");
  QTest::newRow("Opus")<<QString("opusenc ! oggmux")<<QString("opus");
  QTest::newRow("AAC")<<QString("avenc_aac ! aacparse ! mp4mux")<<QString("m4a");
 }
 void metadataFormats(){
  QFETCH(QString,encoding);QFETCH(QString,extension);QTemporaryDir directory;QVERIFY(directory.isValid());const auto path=directory.filePath("tagged."+extension);
  auto args=QString("-q audiotestsrc num-buffers=30 samplesperbuffer=4800 ! audio/x-raw,rate=48000,channels=1 ! taginject tags=title=Sonar-Test,artist=Sonar,album=Test-Album ! "+encoding+" ! filesink").split(' ');args.append("location="+path);
  QProcess encoder;encoder.start(gstLaunchExecutable(),args);QVERIFY2(encoder.waitForStarted(),qPrintable(encoder.errorString()));QVERIFY(encoder.waitForFinished(15000));QCOMPARE(encoder.exitCode(),0);
  // mp4mux puts taginject tags on the track. TagLib reads standard container tags.
  if(extension=="m4a"){TagLib::FileRef file(TagLibPath(path).data());QVERIFY(!file.isNull());file.tag()->setTitle("Sonar-Test");file.tag()->setArtist("Sonar");file.tag()->setAlbum("Test-Album");QVERIFY(file.save());}
  Catalog catalog(nullptr,false);catalog.addFiles({QUrl::fromLocalFile(path)});QTRY_COMPARE_WITH_TIMEOUT(catalog.metadataPending(),0,5000);
  const auto track=catalog.tracks()[0].toMap();QCOMPARE(track["title"].toString(),QString("Sonar-Test"));QCOMPARE(track["artist"].toString(),QString("Sonar"));QCOMPARE(track["album"].toString(),QString("Test-Album"));QVERIFY(track["seconds"].toInt()>=3);QCOMPARE(track["metadataStatus"].toString(),QString("ready"));
 }
 void metadataBatch3000(){
  QTemporaryDir directory;QVERIFY(directory.isValid());const auto templatePath=wave(directory.filePath("template.wav"),0.02);
  {TagLib::FileRef file(TagLibPath(templatePath).data());file.tag()->setTitle("Batch Title");file.tag()->setArtist("Batch Artist");QVERIFY(file.save());}
  QVariantList files;for(int i=0;i<3000;++i){const auto path=directory.filePath(QString::number(i)+".wav");QVERIFY(QFile::copy(templatePath,path));files.append(QUrl::fromLocalFile(path));}
  Catalog catalog(nullptr,false);QSignalSpy changed(&catalog,&Catalog::changed);int ticks=0;QTimer heartbeat;heartbeat.setInterval(1);connect(&heartbeat,&QTimer::timeout,[&]{ticks++;});heartbeat.start();
  catalog.addFiles(files);QCOMPARE(catalog.tracks().size(),3000);QTRY_COMPARE_WITH_TIMEOUT(catalog.metadataPending(),0,30000);QVERIFY(ticks>0);QVERIFY(changed.count()<1000);
  for(const auto &entry:catalog.tracks()){const auto track=entry.toMap();QCOMPARE(track["title"].toString(),QString("Batch Title"));QCOMPARE(track["artist"].toString(),QString("Batch Artist"));}
 }
 void unreadableMetadataKeepsFallback(){
  QTemporaryDir directory;QVERIFY(directory.isValid());QFile file(directory.filePath("invalid.mp3"));QVERIFY(file.open(QIODevice::WriteOnly));file.write("invalid");file.close();
  Catalog catalog(nullptr,false);catalog.addFiles({QUrl::fromLocalFile(file.fileName())});QTRY_COMPARE(catalog.metadataPending(),0);QCOMPARE(catalog.tracks()[0].toMap()["title"].toString(),QString("invalid"));QCOMPARE(catalog.tracks()[0].toMap()["metadataStatus"].toString(),QString("unreadable"));
 }
 void recursiveFolderImport(){
  QTemporaryDir directory;QVERIFY(directory.isValid());QDir root(directory.path());QVERIFY(root.mkpath("artist/album"));
  const auto first=wave(directory.filePath("root.WAV"),0.1);wave(directory.filePath("artist/album/nested.wav"),0.1);
  QFile text(directory.filePath("notes.txt"));QVERIFY(text.open(QIODevice::WriteOnly));text.write("not music");text.close();
#ifdef Q_OS_WIN
  // QFile::link creates a Windows shortcut, which must have the .lnk suffix.
  QVERIFY(QFile::link(first,directory.filePath("duplicate.wav.lnk")));
#else
  QVERIFY(QFile::link(first,directory.filePath("duplicate.wav")));
#endif
  Catalog catalog(nullptr,false);QVERIFY(catalog.addFolder(QUrl::fromLocalFile(directory.path())));QVERIFY(catalog.scanning());
  QTRY_VERIFY_WITH_TIMEOUT(!catalog.scanning(),5000);QTRY_COMPARE(catalog.metadataPending(),0);QCOMPARE(catalog.tracks().size(),2);
  const auto id=catalog.tracks()[0].toMap()["id"].toString();catalog.toggleFavorite(id);
  QVERIFY(catalog.addFolder(QUrl::fromLocalFile(directory.path())));QTRY_VERIFY(!catalog.scanning());QCOMPARE(catalog.tracks().size(),2);QVERIFY(catalog.tracks()[0].toMap()["favorite"].toBool());
  QVERIFY(!catalog.addFolder(QUrl::fromLocalFile(directory.filePath("missing"))));QVERIFY(!catalog.addFolder(QUrl("https://example.com")));
 }
 void bulkPlaylistEdits(){
  Catalog catalog;const auto first=catalog.tracks()[0].toMap()["id"].toString();const auto second=catalog.tracks()[1].toMap()["id"].toString();catalog.toggleFavorite(first);
  QSignalSpy changed(&catalog,&Catalog::changed);catalog.removeFromPlaylist({first,second,first});QCOMPARE(changed.count(),1);
  QCOMPARE(catalog.tracks().size(),8);QVERIFY(!catalog.tracks()[0].toMap()["inPlaylist"].toBool());QVERIFY(catalog.tracks()[0].toMap()["favorite"].toBool());
  QStringList order;for(const auto &entry:catalog.tracks())if(entry.toMap()["inPlaylist"].toBool())order.prepend(entry.toMap()["id"].toString());
  catalog.reorderPlaylist(order);QCOMPARE(catalog.tracks()[0].toMap()["id"].toString(),order[0]);
  catalog.clearPlaylist();for(const auto &entry:catalog.tracks())QVERIFY(!entry.toMap()["inPlaylist"].toBool());
  QCOMPARE(catalog.tracks().size(),8);catalog.setInPlaylist(first,true);int favorites=0;for(const auto &entry:catalog.tracks())if(entry.toMap()["favorite"].toBool())++favorites;QCOMPARE(favorites,1);
 }
 void persistentLibraryRoundTrip(){
  QTemporaryDir directory;QVERIFY(directory.isValid());QDir root(directory.path());QVERIFY(root.mkpath("music/sub"));
  auto first=QUrl::fromLocalFile(wave(directory.filePath("music/a.wav"),0.1));wave(directory.filePath("music/sub/b.wav"),0.1);
  const auto db=directory.filePath("library.sqlite");QString favorite,excluded;QStringList order;
  {
   Catalog catalog(nullptr,false,db);QTRY_VERIFY(catalog.libraryReady());QVERIFY(catalog.storageError().isEmpty());
   QVERIFY(catalog.addFolder(QUrl::fromLocalFile(directory.filePath("music"))));QTRY_VERIFY(!catalog.scanning());QTRY_COMPARE(catalog.metadataPending(),0);
   QCOMPARE(catalog.tracks().size(),2);favorite=catalog.tracks()[0].toMap()["id"].toString();excluded=catalog.tracks()[1].toMap()["id"].toString();
   catalog.move(favorite,1);catalog.setInPlaylist(excluded,false);catalog.toggleFavorite(favorite);
   for(const auto &entry:catalog.tracks())order.append(entry.toMap()["id"].toString());
   // Do not wait for the saver: destruction must flush the latest user action.
  }
  {
   Catalog restored(nullptr,false,db);QTRY_VERIFY(restored.libraryReady());QVERIFY2(restored.storageError().isEmpty(),qPrintable(restored.storageError()));QCOMPARE(restored.tracks().size(),2);QCOMPARE(restored.folders().size(),1);
   for(int i=0;i<2;++i){auto t=restored.tracks()[i].toMap();QCOMPARE(t["id"].toString(),order[i]);QCOMPARE(t["favorite"].toBool(),t["id"].toString()==favorite);QCOMPARE(t["inPlaylist"].toBool(),t["id"].toString()!=excluded);QVERIFY(t["seconds"].toInt()>0);QVERIFY(t["fileUrl"].toUrl().isLocalFile());}
   restored.addFiles({first,first});QCOMPARE(restored.tracks().size(),2);restored.clearPlaylist();restored.removeFolder(restored.folders()[0]);
  }
  {
   Catalog restored(nullptr,false,db);QTRY_VERIFY(restored.libraryReady());QVERIFY(restored.folders().isEmpty());int favorites=0;
   for(const auto &entry:restored.tracks()){QVERIFY(!entry.toMap()["inPlaylist"].toBool());favorites+=entry.toMap()["favorite"].toBool();}QCOMPARE(favorites,0);QVERIFY(restored.tracks().isEmpty());
  }
 }
 void refreshAndRename(){
  QTemporaryDir directory;QVERIFY(directory.isValid());QVERIFY(QDir(directory.path()).mkpath("music"));const auto folder=directory.filePath("music");
  auto a=wave(folder+"/a.wav",0.1),b=wave(folder+"/b.wav",0.1),c=wave(folder+"/c.wav",0.1);
  Catalog catalog(nullptr,false,directory.filePath("library.sqlite"));QTRY_VERIFY(catalog.libraryReady());QVERIFY(catalog.addFolder(QUrl::fromLocalFile(folder)));QTRY_VERIFY(!catalog.scanning());QTRY_COMPARE(catalog.metadataPending(),0);
  QString id;for(const auto &entry:catalog.tracks())if(entry.toMap()["fileUrl"].toUrl().toLocalFile()==a)id=entry.toMap()["id"].toString();QVERIFY(!id.isEmpty());catalog.toggleFavorite(id);catalog.clearPlaylist();
  QVERIFY(QFile::rename(a,folder+"/renamed.wav"));QVERIFY(QFile::remove(c));wave(folder+"/new.wav",0.1);
  {TagLib::FileRef file(TagLibPath(b).data());file.tag()->setTitle("Changed title with updated tags");QVERIFY(file.save());}
  catalog.rescanFolders();QTRY_VERIFY(!catalog.scanning());QTRY_COMPARE(catalog.metadataPending(),0);QCOMPARE(catalog.tracks().size(),4);
  bool renamed=false,missing=false,updated=false;
  for(const auto &entry:catalog.tracks()){
   auto t=entry.toMap();QVERIFY(!t["inPlaylist"].toBool());const auto path=t["fileUrl"].toUrl().toLocalFile();
   if(path.endsWith("/renamed.wav")){renamed=true;QCOMPARE(t["id"].toString(),id);QVERIFY(t["favorite"].toBool());QVERIFY(!t["missing"].toBool());}
   if(path==c){missing=true;QVERIFY(t["missing"].toBool());}
   if(path==b){updated=true;QCOMPARE(t["title"].toString(),QString("Changed title with updated tags"));}
  }
  QVERIFY(renamed&&missing&&updated);QTRY_VERIFY(!catalog.saving());QVERIFY(catalog.storageError().isEmpty());
 }
 void persistentBatch3000(){
  QTemporaryDir directory;QVERIFY(directory.isValid());const auto original=wave(directory.filePath("original.wav"),0.01);QVariantList files;
  for(int i=0;i<3000;++i){const auto path=directory.filePath(QString::number(i)+".wav");QVERIFY(QFile::copy(original,path));files.append(QUrl::fromLocalFile(path));}
  const auto db=directory.filePath("library.sqlite");QString id;int ticks=0;QTimer heartbeat;heartbeat.setInterval(10);connect(&heartbeat,&QTimer::timeout,[&]{++ticks;});heartbeat.start();
  {Catalog catalog(nullptr,false,db);QTRY_VERIFY(catalog.libraryReady());catalog.addFiles(files);QTRY_COMPARE_WITH_TIMEOUT(catalog.metadataPending(),0,30000);QTRY_VERIFY_WITH_TIMEOUT(!catalog.saving(),30000);QVERIFY(catalog.storageError().isEmpty());id=catalog.tracks().last().toMap()["id"].toString();catalog.toggleFavorite(id);}
  QVERIFY(ticks>0);
  {Catalog restored(nullptr,false,db);QTRY_VERIFY_WITH_TIMEOUT(restored.libraryReady(),10000);QCOMPARE(restored.tracks().size(),3000);QCOMPARE(restored.tracks().last().toMap()["id"].toString(),id);QVERIFY(restored.tracks().last().toMap()["favorite"].toBool());QVERIFY(restored.storageError().isEmpty());}
 }
 void rejectsUnsafeDatabase(){
  QTemporaryDir directory;QVERIFY(directory.isValid());const auto corrupt=directory.filePath("corrupt.sqlite");
  {QFile file(corrupt);QVERIFY(file.open(QIODevice::WriteOnly));file.write("do not overwrite this database");}
  {Catalog catalog(nullptr,false,corrupt);QTRY_VERIFY(catalog.libraryReady());QVERIFY(!catalog.storageError().isEmpty());QVERIFY(catalog.tracks().isEmpty());}
  {QFile file(corrupt);QVERIFY(file.open(QIODevice::ReadOnly));QCOMPARE(file.readAll(),QByteArray("do not overwrite this database"));}
  const auto future=directory.filePath("future.sqlite");
  {auto db=QSqlDatabase::addDatabase("QSQLITE","future-fixture");db.setDatabaseName(future);QVERIFY(db.open());QSqlQuery q(db);QVERIFY(q.exec("PRAGMA user_version=99"));db.close();}QSqlDatabase::removeDatabase("future-fixture");
  QByteArray before;{QFile file(future);QVERIFY(file.open(QIODevice::ReadOnly));before=file.readAll();}
  {Catalog catalog(nullptr,false,future);QTRY_VERIFY(catalog.libraryReady());QVERIFY(catalog.storageError().contains("mais nova"));}
  {QFile file(future);QVERIFY(file.open(QIODevice::ReadOnly));QCOMPARE(file.readAll(),before);}
  const auto locked=directory.filePath("locked.sqlite");Catalog first(nullptr,false,locked);QTRY_VERIFY(first.libraryReady());
  {Catalog second(nullptr,false,locked);QTRY_VERIFY(second.libraryReady());QVERIFY(second.storageError().contains("outra instância"));}
  QVERIFY(first.storageError().isEmpty());
 }
 void queueNeighborsSkipMissingAndWrap(){
  Catalog catalog;const auto tracks=catalog.tracks();const auto a=tracks[0].toMap()["id"].toString(),b=tracks[1].toMap()["id"].toString();const QStringList queue{a,"unknown",b};
  auto next=catalog.queueNeighbor(queue,a,1,false);QCOMPARE(next["track"].toMap()["id"].toString(),b);QVERIFY(!next["wrapped"].toBool());
  QVERIFY(catalog.queueNeighbor(queue,b,1,false).isEmpty());next=catalog.queueNeighbor(queue,b,1,true);QCOMPARE(next["track"].toMap()["id"].toString(),a);QVERIFY(next["wrapped"].toBool());
  QCOMPARE(catalog.queueNeighbor(queue,b,-1,false)["track"].toMap()["id"].toString(),a);QVERIFY(catalog.queueNeighbor(queue,a,-1,false).isEmpty());QCOMPARE(catalog.queueNeighbor(queue,"",-1,true)["track"].toMap()["id"].toString(),b);
  QVERIFY(catalog.queueNeighbor({"unknown"},a,1,true).isEmpty());QVERIFY(catalog.queueNeighbor(queue,a,0,true).isEmpty());
 }
 void unknownIdIsIgnored() {
  Catalog c;QSignalSpy spy(&c,&Catalog::changed);c.toggleFavorite("missing");QCOMPARE(spy.count(),0);
 }
 void notifiesEveryView() {
  Catalog c;QSignalSpy spy(&c,&Catalog::changed);c.toggleFavorite(c.tracks()[0].toMap()["id"].toString());QCOMPARE(spy.count(),1);
 }
};
QTEST_GUILESS_MAIN(CatalogTest)
#include "CatalogTest.moc"
