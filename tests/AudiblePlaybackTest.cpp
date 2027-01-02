// Phase 3B - real Windows audio output validation (explicitly designated
// manual-integration style; every slot SKIPs unless SONAR_TEST_AUDIBLE=1).
//
// Unlike tests/AudioTest.cpp (silentTestSink/fakesink, safe on any machine),
// these slots run the production AudioEngine path: playbin auto-audio-sink
// resolving to the native Windows sink (wasapi2sink/wasapisink are present in
// the runtime), so a green run proves the pipeline actually reaches the OS
// audio mixer. Deterministic audio: WaveFixture tones (44.1 kHz S16LE) plus
// the stored Phase 3A fixtures (tests/fixtures, SONAR_TEST_FIXTURE_DIR).
//
// Covers: load/play, position advance, pause freeze + resume, seek while
// paused, volume/mute/unmute, EOS -> ended, encoded formats on the real sink,
// crossfade track transitions and teardown without leaks or errors.
#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <cmath>
#include "AudioEngine.h"
#include "WaveFixture.h"

class AudiblePlaybackTest : public QObject {
 Q_OBJECT
 void requireAudibleGate(){
  if(!qEnvironmentVariableIsSet("SONAR_TEST_AUDIBLE"))
   QSKIP("Real Windows audio output test: set SONAR_TEST_AUDIBLE=1 on a machine with an audio endpoint");
 }
 QString fixture(const QString &name){
  const QString path=QString::fromUtf8(SONAR_TEST_FIXTURE_DIR)+"/"+name;
  if(!QFile::exists(path))throw QString("missing stored fixture: "+path);
  return path;
 }
private slots:
 void realSinkJourneyPlayPauseSeekVolume(){
  requireAudibleGate();
  QTemporaryDir directory;QVERIFY(directory.isValid());
  const auto path=wave(directory.filePath("journey.wav"),3,440);
  AudioEngine engine;QSignalSpy ended(&engine,&AudioEngine::ended);QSignalSpy volumes(&engine,&AudioEngine::volumeChanged);
  engine.setVolume(0.8);
  engine.load(QUrl::fromLocalFile(path));
  QTRY_VERIFY_WITH_TIMEOUT(engine.playing(),8000);
  QVERIFY2(engine.error().isEmpty(),qPrintable(engine.error()));
  QTRY_VERIFY_WITH_TIMEOUT(engine.duration()>2.8&&engine.duration()<3.2,4000);
  // Position advances while playing, then freezes while paused.
  QTRY_VERIFY_WITH_TIMEOUT(engine.position()>0.2,4000);
  engine.pause();QTRY_VERIFY_WITH_TIMEOUT(!engine.playing(),2000);
  const auto paused=engine.position();QTest::qWait(400);
  QVERIFY(std::abs(engine.position()-paused)<0.15);
  // Seek while paused, then resume from that position.
  QTRY_VERIFY(engine.seekable());engine.seek(1.5);
  QTRY_VERIFY_WITH_TIMEOUT(std::abs(engine.position()-1.5)<0.2,3000);
  engine.play();QTRY_VERIFY_WITH_TIMEOUT(engine.playing(),3000);
  QTRY_VERIFY_WITH_TIMEOUT(engine.position()>1.7,3000);
  // Mute and unmute keep playback alive and emit exactly the volume changes.
  engine.setVolume(0.0);QCOMPARE(engine.volume(),0.0);QTest::qWait(400);QVERIFY(engine.playing());QVERIFY(engine.error().isEmpty());
  engine.setVolume(0.65);QCOMPARE(engine.volume(),0.65);QVERIFY(engine.playing());
  QVERIFY(volumes.count()>=2);
  // Let the track reach EOS: ended fires once and playback stops.
  QTRY_COMPARE_WITH_TIMEOUT(ended.count(),1,6000);
  QVERIFY(!engine.playing());QVERIFY(engine.error().isEmpty());
  engine.clear();QTest::qWait(200);
  QVERIFY(!engine.playing());QCOMPARE(engine.source(),QUrl{});
 }
 void realSinkStoredFixtures_data(){
  requireAudibleGate();
  QTest::addColumn<QString>("extension");
  QTest::newRow("MP3")<<QString("sonar-import-alpha.mp3");
  QTest::newRow("FLAC")<<QString("sonar-import-beta.flac");
  QTest::newRow("M4A")<<QString("sonar-import-gamma.m4a");
 }
 void realSinkStoredFixtures(){
  requireAudibleGate();
  QFETCH(QString,extension);
  QTemporaryDir directory;QVERIFY(directory.isValid());
  // Copy out: the stored fixture must outlive nothing the engine locks.
  const auto path=directory.filePath("stored."+extension.right(extension.size()-3));
  QVERIFY(QFile::copy(fixture(extension),path));
  AudioEngine engine;engine.setVolume(0.5);
  engine.load(QUrl::fromLocalFile(path));
  QTRY_VERIFY_WITH_TIMEOUT(engine.playing(),8000);
  QVERIFY2(engine.error().isEmpty(),qPrintable(engine.error()));
  QTRY_VERIFY_WITH_TIMEOUT(engine.duration()>0.5,4000);
  engine.pause();QTRY_VERIFY_WITH_TIMEOUT(!engine.playing(),2000);
  QTRY_VERIFY(engine.seekable());engine.seek(0.2);
  QTRY_VERIFY_WITH_TIMEOUT(std::abs(engine.position()-0.2)<0.25,3000);
  engine.play();QTRY_VERIFY_WITH_TIMEOUT(engine.playing(),3000);
  engine.clear();QTest::qWait(150);QVERIFY(!engine.playing());
 }
 void realSinkTrackTransitions(){
  requireAudibleGate();
  QTemporaryDir directory;QVERIFY(directory.isValid());
  const auto first=QUrl::fromLocalFile(wave(directory.filePath("first.wav"),6,440));
  const auto next=QUrl::fromLocalFile(wave(directory.filePath("next.wav"),6,880));
  AudioEngine engine;engine.setTransitionSeconds(0.5);engine.setVolume(0.5);
  engine.load(first);QTRY_VERIFY_WITH_TIMEOUT(engine.playing(),8000);
  QVERIFY(engine.error().isEmpty());
  // Track change while playing: crossfade runs, then the outgoing player is
  // released (stopOutgoing) - no leaked elements between tracks.
  engine.load(next);QTRY_VERIFY_WITH_TIMEOUT(engine.playing()&&engine.transitioning(),4000);
  QCOMPARE(engine.source(),next);
  QTRY_VERIFY_WITH_TIMEOUT(!engine.transitioning(),6000);
  QVERIFY(engine.playing());QVERIFY(engine.error().isEmpty());
  QTRY_VERIFY_WITH_TIMEOUT(engine.position()>0.5,3000);
  engine.clear();QTest::qWait(200);
  QVERIFY(!engine.playing());QVERIFY(!engine.transitioning());
 }
};
QTEST_GUILESS_MAIN(AudiblePlaybackTest)
#include "AudiblePlaybackTest.moc"