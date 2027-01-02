// Phase 3A - music-library integration tests.
//
// Deterministic STORED fixtures (tests/fixtures/, generated once by
// scripts/make-library-fixtures.ps1 with the project's GStreamer runtime):
// sonar-import-alpha.mp3, sonar-import-beta.flac, sonar-import-gamma.m4a -
// 1 s 48 kHz mono sine, tagged. WAV cases use the runtime WaveFixture.
// mp4mux does not store taginject tags where TagLib reads them, so the M4A
// case tags a COPY of the stored payload through TagLib (same precedent as
// CatalogTest metadataFormats).
//
// Covers the Phase 3A journey on the existing infrastructure (Catalog,
// MetadataReader, LibraryStore and the real qrc:/qml/Main.qml library view):
// metadata extraction per format (title/artist/album/album artist/track/
// genre/year/duration/path/format), recursive folder scan with graceful
// invalid-file handling, duplicate prevention on re-import, SQLite
// persistence with restart restoration, progress reporting and imported
// tracks appearing in the QML interface.
#include "TagLibPath.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QJSValue>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QQuickStyle>
#include <QQuickItem>
#include "WaveFixture.h"
#include "Catalog.h"
#include "AudioEngine.h"
#include "DesktopServices.h"
#include "ArtworkProvider.h"
#include "SessionQueue.h"
#include "UpdateService.h"
#include "DesktopToolTip.h"
#include "ListeningStats.h"
#include "EasterEggController.h"
#include "ProjectMView.h"
#include "LocalLyrics.h"
#include <taglib/fileref.h>
#include <taglib/tag.h>
#include <taglib/mp4tag.h>
#include <taglib/flacfile.h>
#include <taglib/tpropertymap.h>

class LibraryImportTest : public QObject {
 Q_OBJECT
 QTemporaryDir m_isolatedProfile;
private slots:
 void initTestCase(){
  qmlRegisterType<SessionQueue>("Sonar",1,0,"SessionQueue");
  qmlRegisterType<UpdateService>("Sonar",1,0,"UpdateService");
  qmlRegisterUncreatableType<DesktopToolTip>("Sonar",1,0,"DesktopToolTip","Attached tooltip properties");
  QQuickWindow::setDefaultAlphaBuffer(true);
  QQuickStyle::setStyle("Basic");
  // Never let a direct invocation touch real application settings.
  QVERIFY(m_isolatedProfile.isValid());
  const auto root=m_isolatedProfile.filePath("settings");
  qputenv("SONAR_MODERN_PROFILE_DIR",m_isolatedProfile.path().toUtf8());
  qputenv("SONAR_TEST_ISOLATED_SETTINGS","1");qputenv("SONAR_TEST_SETTINGS_DIR",root.toUtf8());
  QSettings::setDefaultFormat(QSettings::IniFormat);
  QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,root);
  qmlRegisterType<ListeningStats>("Sonar",1,0,"ListeningStats");qmlRegisterType<EasterEggController>("Sonar",1,0,"EasterEggController");
  qmlRegisterType<ProjectMView>("Sonar",1,0,"ProjectMView");qmlRegisterType<LocalLyrics>("Sonar",1,0,"LocalLyrics");
 }
 QString fixture(const QString &name){
  const QString path=QString::fromUtf8(SONAR_TEST_FIXTURE_DIR)+"/"+name;
  // QVERIFY expands to `return;` (QTEST_FAIL_ACTION), which is illegal in a
  // value-returning helper; QTest reports a thrown QString as a failure.
  if(!QFile::exists(path))throw QString("missing stored fixture: "+path);
  return path;
 }
 // Tag a COPY of each stored payload through TagLib (CatalogTest metadataFormats
 // precedent, extended): deterministic values, Unicode-safe, container-native
 // mappings (ID3v2 / Vorbis comments / MP4 ilst). FLAC goes through
 // FLAC::File::setProperties, which always creates/updates the Xiph comment
 // (the encoded payload may carry an ID3v2 block instead). This TagLib
 // configuration has no album-artist API for ID3v2, so the MP3 field stays
 // empty - the model must not invent metadata (existing fallback behavior).
 void tagCopy(const QString &path,const QString &extension){
  if(extension=="flac"){
   TagLib::FLAC::File file(TagLibPath(path).data());QVERIFY(file.isOpen());
   auto props=file.properties();
   auto put=[&](const char *key,const QString &value){props.replace(TagLib::String(key),TagLib::StringList(TagLib::String(value.toUtf8().constData())));};
   put("TITLE","Beta Faixa");put("ARTIST","Artista Dois");put("ALBUM","Album Dois");
   put("ALBUMARTIST","Companhia Dois");put("GENRE","Ambiente");put("DATE","2001");put("TRACKNUMBER","7");
   file.setProperties(props);
   QVERIFY(file.save());
   return;
  }
  TagLib::FileRef file(TagLibPath(path).data());QVERIFY(!file.isNull());
  auto *tag=file.tag();QVERIFY(tag);
  const bool mp3=extension=="mp3";
  tag->setTitle(mp3?"Alpha Faixa":"Gamma Faixa");
  tag->setArtist(mp3?"Artista Um":"Artista Tres");
  tag->setAlbum(mp3?"Album Um":"Album Tres");
  tag->setGenre(mp3?"Eletronica":"Hip-Hop");
  tag->setYear(mp3?1999u:2003u);
  tag->setTrack(mp3?3u:11u);
  if(extension=="m4a"){if(auto *mp4=dynamic_cast<TagLib::MP4::Tag*>(tag))mp4->setItem("aART",TagLib::MP4::Item(TagLib::StringList(TagLib::String("Produtor Tres"))));else QFAIL("M4A copy has no MP4 tag");}
  QVERIFY(file.save());
 }
 // A realistic import tree: three stored formats (one nested two levels deep),
 // a runtime WAV, an unsupported file and an invalid audio file.
 void buildImportTree(const QString &root){
  QDir dir(root);QVERIFY(dir.mkpath("artista/album"));QVERIFY(dir.mkpath("sub"));
  const auto alpha=root+"/alpha.mp3";QVERIFY(QFile::copy(fixture("sonar-import-alpha.mp3"),alpha));tagCopy(alpha,"mp3");
  const auto beta=root+"/artista/album/beta.flac";QVERIFY(QFile::copy(fixture("sonar-import-beta.flac"),beta));tagCopy(beta,"flac");
  const auto gamma=root+"/artista/album/gamma.m4a";QVERIFY(QFile::copy(fixture("sonar-import-gamma.m4a"),gamma));tagCopy(gamma,"m4a");
  wave(root+"/sub/onda.wav",1.0);
  QFile text(root+"/notas.txt");QVERIFY(text.open(QIODevice::WriteOnly));text.write("nao e audio");text.close();
  QFile broken(root+"/quebrado.mp3");QVERIFY(broken.open(QIODevice::WriteOnly));broken.write("lixo-invalido-3a");broken.close();
 }
 QVariantList windowRows(QQuickWindow *window){
  const auto value=window->property("rows");QVariantList result;
  if(value.metaType()==QMetaType::fromType<QJSValue>()){const QJSValue js=value.value<QJSValue>();for(int i=0;i<js.property("length").toInt();++i)result<<js.property(i).toVariant();}
  else result=value.toList();
  return result;
 }
 void metadataFromStoredFixtures_data(){
  QTest::addColumn<QString>("extension");
  QTest::newRow("MP3")<<QString("mp3");
  QTest::newRow("FLAC")<<QString("flac");
  QTest::newRow("M4A")<<QString("m4a");
 }
 void metadataFromStoredFixtures(){
  QFETCH(QString,extension);
  QTemporaryDir directory;QVERIFY(directory.isValid());
  const auto path=copyFixture(directory.path(),extension);
  Catalog catalog(nullptr,false);
  catalog.addFiles({QUrl::fromLocalFile(path)});
  QTRY_COMPARE_WITH_TIMEOUT(catalog.metadataPending(),0,5000);
  QCOMPARE(catalog.tracks().size(),1);
  const auto track=catalog.tracks()[0].toMap();
  QCOMPARE(track["metadataStatus"].toString(),QString("ready"));
  // FilePath + Windows file identity, straight from the probe record.
  QCOMPARE(track["fileUrl"].toUrl(),QUrl::fromLocalFile(QFileInfo(path).canonicalFilePath()));
  QCOMPARE(track["format"].toString(),QString(extension.toUpper()));
  QVERIFY(track["fileKey"].toString().startsWith("win:"));
  QVERIFY(track["seconds"].toInt()>=0&&track["seconds"].toInt()<=2);
  const bool mp3=extension=="mp3",flac=extension=="flac";
  QCOMPARE(track["title"].toString(),QString(mp3?"Alpha Faixa":flac?"Beta Faixa":"Gamma Faixa"));
  QCOMPARE(track["artist"].toString(),QString(mp3?"Artista Um":flac?"Artista Dois":"Artista Tres"));
  QCOMPARE(track["album"].toString(),QString(mp3?"Album Um":flac?"Album Dois":"Album Tres"));
  if(mp3)QCOMPARE(track["albumArtist"].toString(),QString());
  else QCOMPARE(track["albumArtist"].toString(),QString(flac?"Companhia Dois":"Produtor Tres"));
  QCOMPARE(track["trackNumber"].toInt(),mp3?3:flac?7:11);
  QCOMPARE(track["genre"].toString(),QString(mp3?"Eletronica":flac?"Ambiente":"Hip-Hop"));
  QCOMPARE(track["year"].toInt(),mp3?1999:flac?2001:2003);
 }
 void wavFallbackUsesFileName(){
  QTemporaryDir directory;QVERIFY(directory.isValid());
  const auto path=wave(directory.filePath("nome-do-arquivo.wav"),2.0);
  Catalog catalog(nullptr,false);catalog.addFiles({QUrl::fromLocalFile(path)});
  QTRY_COMPARE_WITH_TIMEOUT(catalog.metadataPending(),0,5000);
  QCOMPARE(catalog.tracks().size(),1);
  const auto track=catalog.tracks()[0].toMap();
  // No tags: the model keeps the file-name fallback and the unknown-artist default.
  QCOMPARE(track["title"].toString(),QString("nome-do-arquivo"));
  QCOMPARE(track["artist"].toString(),QString("Artista desconhecido"));
  QCOMPARE(track["format"].toString(),QString("WAV"));
  QCOMPARE(track["metadataStatus"].toString(),QString("ready"));
  QVERIFY(track["seconds"].toInt()>=1&&track["seconds"].toInt()<=3);
 }
 QString copyFixture(const QString &directory,const QString &extension){
  const QString name=extension=="mp3"?"sonar-import-alpha.mp3":extension=="flac"?"sonar-import-beta.flac":"sonar-import-gamma.m4a";
  const QString path=directory+"/faixa-importada."+extension;
  if(!QFile::copy(fixture(name),path))throw QString("fixture copy failed: "+path);
  tagCopy(path,extension);
  return path;
 }
 void folderImportEndToEnd(){
  QTemporaryDir directory;QVERIFY(directory.isValid());
  buildImportTree(directory.path());
  Catalog catalog(nullptr,false);
  QSignalSpy scanning(&catalog,&Catalog::scanningChanged);
  QSignalSpy progress(&catalog,&Catalog::metadataProgressChanged);
  QVERIFY(catalog.addFolder(QUrl::fromLocalFile(directory.path())));
  QVERIFY(catalog.scanning());
  // The QTRY loops keep the event loop spinning: the scan never blocks the UI thread.
  QTRY_VERIFY_WITH_TIMEOUT(!catalog.scanning(),10000);
  QTRY_COMPARE_WITH_TIMEOUT(catalog.metadataPending(),0,10000);
  QCOMPARE(catalog.tracks().size(),5);
  QCOMPARE(catalog.folders(),QStringList{QDir(directory.path()).canonicalPath()});
  QVERIFY(scanning.count()>0);QVERIFY(progress.count()>0);
  auto byTitle=[&](const QString &title){for(const auto &entry:catalog.tracks())if(entry.toMap()["title"].toString()==title)return entry.toMap();return QVariantMap{};};
  const auto alpha=byTitle("Alpha Faixa");QVERIFY(!alpha.isEmpty());
  QCOMPARE(alpha["format"].toString(),QString("MP3"));QCOMPARE(alpha["metadataStatus"].toString(),QString("ready"));
  QCOMPARE(alpha["artist"].toString(),QString("Artista Um"));QCOMPARE(alpha["year"].toInt(),1999);
  const auto beta=byTitle("Beta Faixa");QVERIFY(!beta.isEmpty());
  QCOMPARE(beta["format"].toString(),QString("FLAC"));QCOMPARE(beta["metadataStatus"].toString(),QString("ready"));
  const auto gamma=byTitle("Gamma Faixa");QVERIFY(!gamma.isEmpty());
  QCOMPARE(gamma["format"].toString(),QString("M4A"));QCOMPARE(gamma["metadataStatus"].toString(),QString("ready"));
  QCOMPARE(gamma["albumArtist"].toString(),QString("Produtor Tres"));
  const auto onda=byTitle("onda");QVERIFY(!onda.isEmpty());
  QCOMPARE(onda["format"].toString(),QString("WAV"));QCOMPARE(onda["metadataStatus"].toString(),QString("ready"));
  // Invalid audio keeps the fallback title and an unreadable status; the scan survives.
  const auto broken=byTitle("quebrado");QVERIFY(!broken.isEmpty());
  QCOMPARE(broken["metadataStatus"].toString(),QString("unreadable"));
  // Unsupported extensions are never imported.
  for(const auto &entry:catalog.tracks())QVERIFY(entry.toMap()["fileUrl"].toUrl().toLocalFile().right(4)!=".txt");
 }
 void duplicateFolderImportPrevented(){
  QTemporaryDir directory;QVERIFY(directory.isValid());
  buildImportTree(directory.path());
  const auto folder=QUrl::fromLocalFile(directory.path());
  Catalog catalog(nullptr,false);
  QVERIFY(catalog.addFolder(folder));QTRY_VERIFY_WITH_TIMEOUT(!catalog.scanning(),10000);
  QTRY_COMPARE_WITH_TIMEOUT(catalog.metadataPending(),0,10000);
  QCOMPARE(catalog.tracks().size(),5);
  QString favorite;for(const auto &entry:catalog.tracks())if(entry.toMap()["title"].toString()=="Alpha Faixa")favorite=entry.toMap()["id"].toString();
  QVERIFY(!favorite.isEmpty());catalog.toggleFavorite(favorite);
  // Re-importing the same folder adds nothing and preserves user state.
  QVERIFY(catalog.addFolder(folder));QTRY_VERIFY(!catalog.scanning());
  QCOMPARE(catalog.tracks().size(),5);
  QVERIFY(catalog.trackById(favorite)["favorite"].toBool());
  QCOMPARE(catalog.folders().size(),1);
  // A full rescan deduplicates as well.
  catalog.rescanFolders();QTRY_VERIFY(!catalog.scanning());
  QTRY_COMPARE_WITH_TIMEOUT(catalog.metadataPending(),0,10000);
  QCOMPARE(catalog.tracks().size(),5);
  QVERIFY(catalog.trackById(favorite)["favorite"].toBool());
 }
 void restartRestoresImportedCatalog(){
  QTemporaryDir directory;QVERIFY(directory.isValid());
  buildImportTree(directory.path());
  const auto db=directory.filePath("library.sqlite");
  QString favorite;QVariantMap alphaBefore;
  {
   Catalog catalog(nullptr,false,db);
   QTRY_VERIFY(catalog.libraryReady());QVERIFY(catalog.storageError().isEmpty());
   QVERIFY(catalog.addFolder(QUrl::fromLocalFile(directory.path())));
   QTRY_VERIFY_WITH_TIMEOUT(!catalog.scanning(),10000);
   QTRY_COMPARE_WITH_TIMEOUT(catalog.metadataPending(),0,10000);
   QCOMPARE(catalog.tracks().size(),5);
   for(const auto &entry:catalog.tracks())if(entry.toMap()["title"].toString()=="Alpha Faixa"){favorite=entry.toMap()["id"].toString();alphaBefore=entry.toMap();}
   QVERIFY(!favorite.isEmpty());catalog.toggleFavorite(favorite);
   QTRY_VERIFY_WITH_TIMEOUT(!catalog.saving(),5000);
  }
  {
   Catalog restored(nullptr,false,db);
   QTRY_VERIFY(restored.libraryReady());QVERIFY2(restored.storageError().isEmpty(),qPrintable(restored.storageError()));
   QCOMPARE(restored.tracks().size(),5);
   QCOMPARE(restored.folders(),QStringList{QDir(directory.path()).canonicalPath()});
   const auto alpha=restored.trackById(favorite);
   QVERIFY(!alpha.isEmpty());
   QCOMPARE(alpha["title"].toString(),QString("Alpha Faixa"));
   QCOMPARE(alpha["artist"].toString(),alphaBefore["artist"].toString());
   QCOMPARE(alpha["album"].toString(),alphaBefore["album"].toString());
   QCOMPARE(alpha["albumArtist"].toString(),alphaBefore["albumArtist"].toString());
   QCOMPARE(alpha["genre"].toString(),alphaBefore["genre"].toString());
   QCOMPARE(alpha["year"].toInt(),alphaBefore["year"].toInt());
   QCOMPARE(alpha["trackNumber"].toInt(),alphaBefore["trackNumber"].toInt());
   QCOMPARE(alpha["seconds"].toInt(),alphaBefore["seconds"].toInt());
   QCOMPARE(alpha["format"].toString(),QString("MP3"));
   QVERIFY(alpha["favorite"].toBool());
   // Re-importing after a restart still creates no duplicates.
   QVERIFY(restored.addFolder(QUrl::fromLocalFile(directory.path())));
   QTRY_VERIFY(!restored.scanning());
   QTRY_COMPARE_WITH_TIMEOUT(restored.metadataPending(),0,10000);
   QCOMPARE(restored.tracks().size(),5);
   QVERIFY(restored.trackById(favorite)["favorite"].toBool());
  }
 }
 void importedTracksAppearInLibraryQml(){
  QTemporaryDir directory;QVERIFY(directory.isValid());
  buildImportTree(directory.path());
  const auto db=directory.filePath("library.sqlite");
  Catalog catalog(nullptr,false,db);QTRY_VERIFY(catalog.libraryReady());
  AudioEngine audio(nullptr,true);
  DesktopServices desktop(false);
  QQmlApplicationEngine engine;
  engine.addImageProvider("artwork",new ArtworkProvider(directory.filePath("artwork-cache")));
  engine.rootContext()->setContextProperty("audioEngine",&audio);
  engine.rootContext()->setContextProperty("catalog",&catalog);
  engine.rootContext()->setContextProperty("desktop",&desktop);
  engine.load(QUrl("qrc:/qml/Main.qml"));QVERIFY(!engine.rootObjects().isEmpty());
  auto *window=qobject_cast<QQuickWindow*>(engine.rootObjects().first());QVERIFY(window);
  QVERIFY(QTest::qWaitForWindowExposed(window));window->resize(1100,800);
  // Main.qml importFolder() feeds the picker result straight into
  // catalog.addFolder(); drive the same seam the "Adicionar pasta" action uses.
  QVERIFY(catalog.addFolder(QUrl::fromLocalFile(directory.path())));
  QTRY_VERIFY_WITH_TIMEOUT(!catalog.scanning(),10000);
  QTRY_COMPARE_WITH_TIMEOUT(catalog.metadataPending(),0,10000);
  // Playlist view (tab 0) lists every imported track; the scan delivers
  // fallback titles first, so wait for the metadata batches to refresh rows.
  auto titlesNow=[&]{QStringList result;for(const auto &entry:windowRows(window))result<<entry.toMap()["title"].toString();return result;};
  QTRY_VERIFY_WITH_TIMEOUT(titlesNow().contains("Alpha Faixa"),10000);
  const QStringList titles=titlesNow();
  QVERIFY(titles.contains("Beta Faixa"));
  QVERIFY(titles.contains("Gamma Faixa"));
  QVERIFY(titles.contains("onda"));
  QVariantMap gamma;for(const auto &entry:windowRows(window))if(entry.toMap()["title"].toString()=="Gamma Faixa")gamma=entry.toMap();
  QCOMPARE(gamma["format"].toString(),QString("M4A"));
  QCOMPARE(gamma["artist"].toString(),QString("Artista Tres"));
  // The library view (tab 1) shows the same imported catalog.
  window->setProperty("tab",1);QTest::qWait(200);
  QTRY_COMPARE_WITH_TIMEOUT(windowRows(window).size(),5,5000);
 }
};
QTEST_MAIN(LibraryImportTest)
#include "LibraryImportTest.moc"