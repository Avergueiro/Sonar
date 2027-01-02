#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QDataStream>
#include <cmath>
#include <cstring>
#include "AudioEngine.h"
#include <gst/gst.h>
#include "WaveFixture.h"
class AudioTest:public QObject {
 Q_OBJECT
private slots:
 void spectrumSeparatesFrequencies(){
  QTemporaryDir dir;AudioEngine engine(nullptr,true);
  auto peak=[&]{const auto levels=engine.spectrum();int index=-1;double maximum=0;for(int i=0;i<levels.size();++i)if(levels[i].toDouble()>maximum){index=i;maximum=levels[i].toDouble();}return index;};
  engine.load(QUrl::fromLocalFile(wave(dir.filePath("bass.wav"),3,100)));QTRY_VERIFY(engine.playing());QTRY_COMPARE(engine.spectrum().size(),40);QTRY_VERIFY(peak()>=4&&peak()<12);const int bass=peak();
  engine.load(QUrl::fromLocalFile(wave(dir.filePath("treble.wav"),3,6000)));QTRY_VERIFY(engine.playing());QTRY_VERIFY(peak()>30);QVERIFY(peak()>bass+15);
 }
 void equalizerChangesAudio(){
  QTemporaryDir dir;AudioEngine engine(nullptr,true);engine.setVisualizationEnabled(true);
  QVariantList flat;for(int i=0;i<10;++i)flat.append(0.0);engine.configureEqualizer(flat,0,true);
  engine.load(QUrl::fromLocalFile(wave(dir.filePath("tone.wav"),10,1000)));QTRY_VERIFY(engine.playing());
  auto rms=[&]{auto buffer=engine.visualizationAudio();QMutexLocker lock(&buffer->mutex);double energy=0;int count=buffer->pcm.size()/2;for(int i=0;i<count;++i){qint16 value;memcpy(&value,buffer->pcm.constData()+i*2,2);energy+=double(value)*value;}return count?std::sqrt(energy/count):0;};
  QTRY_VERIFY(rms()>1000);QTest::qWait(100);const auto baseline=rms();
  auto cut=flat;cut[4]=-12.0;engine.configureEqualizer(cut,0,true);QTRY_VERIFY(rms()<baseline*0.4);QVERIFY(engine.playing());
  engine.configureEqualizer(cut,0,false);QTRY_VERIFY(rms()>baseline*0.9);
  engine.configureEqualizer(flat,-6,true);QTRY_VERIFY(rms()<baseline*0.56&&rms()>baseline*0.44);
  engine.pause();QTRY_VERIFY(!engine.playing());engine.seek(3);QTRY_VERIFY(std::abs(engine.position()-3)<0.15);engine.play();QTRY_VERIFY(engine.playing());
 }
 void localPlaybackPauseSeekAndEnd(){
  QTemporaryDir directory;QVERIFY(directory.isValid());const auto path=wave(directory.filePath("áudio teste.wav"),3);
  AudioEngine engine(nullptr,true);QSignalSpy ended(&engine,&AudioEngine::ended);
  engine.setVolume(0.23);QCOMPARE(engine.volume(),0.23);
  engine.load(QUrl::fromLocalFile(path));QTRY_VERIFY_WITH_TIMEOUT(engine.playing(),5000);
  QTRY_VERIFY_WITH_TIMEOUT(engine.duration()>2.9,3000);QVERIFY(engine.duration()<3.1);QTRY_VERIFY(engine.position()>0.1);
  QTRY_VERIFY_WITH_TIMEOUT(!engine.spectrum().isEmpty(),3000);QVERIFY(engine.error().isEmpty());
  engine.pause();QTRY_VERIFY(!engine.playing());auto paused=engine.position();QTest::qWait(300);QVERIFY(std::abs(engine.position()-paused)<0.1);
  QTRY_VERIFY(engine.seekable());engine.seek(2.2);QTRY_VERIFY_WITH_TIMEOUT(std::abs(engine.position()-2.2)<0.15,3000);
  engine.play();QTRY_COMPARE_WITH_TIMEOUT(ended.count(),1,5000);QVERIFY(!engine.playing());
  engine.play();QTRY_VERIFY_WITH_TIMEOUT(engine.playing(),3000);engine.clear();QVERIFY(!engine.playing());QVERIFY(engine.source().isEmpty());
 }
 void encodedFormats_data(){
  QTest::addColumn<QString>("encoding");QTest::addColumn<QStringList>("plugins");QTest::addColumn<QString>("extension");
  QTest::newRow("FLAC")<<QString("flacenc")<<QStringList{"flacenc"}<<QString("flac");
  QTest::newRow("MP3")<<QString("lamemp3enc ! id3v2mux")<<QStringList{"lamemp3enc","id3v2mux"}<<QString("mp3");
  QTest::newRow("Vorbis")<<QString("vorbisenc ! oggmux")<<QStringList{"vorbisenc","oggmux"}<<QString("ogg");
  QTest::newRow("Opus")<<QString("opusenc ! oggmux")<<QStringList{"opusenc","oggmux"}<<QString("opus");
  QTest::newRow("AAC")<<QString("avenc_aac ! aacparse ! mp4mux")<<QStringList{"avenc_aac","aacparse","mp4mux"}<<QString("m4a");
 }
 void encodedFormats(){
  QFETCH(QString,encoding);QFETCH(QStringList,plugins);QFETCH(QString,extension);
  // Destroy the decoder before its temporary directory on Windows.
  QTemporaryDir directory;QVERIFY(directory.isValid());
  AudioEngine engine(nullptr,true);
  for(const auto &plugin:plugins){auto *factory=gst_element_factory_find(plugin.toUtf8().constData());if(!factory)QSKIP(qPrintable("Test encoder unavailable: "+plugin));gst_object_unref(factory);}
  const auto path=directory.filePath("tagged."+extension);
  const auto description=QString("audiotestsrc num-buffers=30 samplesperbuffer=4800 ! audio/x-raw,rate=48000,channels=1 ! taginject tags=title=Sonar-Test,artist=Sonar,album=Test-Album ! %1 ! filesink name=fixtureSink").arg(encoding);
  GError *error=nullptr;auto *pipeline=gst_parse_launch(description.toUtf8().constData(),&error);QVERIFY2(pipeline&&!error,error?error->message:"Unable to encode fixture");
  auto *sink=gst_bin_get_by_name(GST_BIN(pipeline),"fixtureSink");QVERIFY(sink);g_object_set(sink,"location",path.toUtf8().constData(),nullptr);gst_object_unref(sink);
  auto *bus=gst_element_get_bus(pipeline);gst_element_set_state(pipeline,GST_STATE_PLAYING);
  auto *message=gst_bus_timed_pop_filtered(bus,10*GST_SECOND,GstMessageType(GST_MESSAGE_ERROR|GST_MESSAGE_EOS));
  const bool encoded=message&&GST_MESSAGE_TYPE(message)==GST_MESSAGE_EOS;
  if(message)gst_message_unref(message);gst_element_set_state(pipeline,GST_STATE_NULL);gst_object_unref(bus);gst_object_unref(pipeline);QVERIFY(encoded);
  engine.load(QUrl::fromLocalFile(path));QTRY_VERIFY_WITH_TIMEOUT(engine.playing(),5000);
  QTRY_VERIFY(engine.duration()>2.8&&engine.duration()<3.3);
  QTRY_COMPARE_WITH_TIMEOUT(engine.metadata()["title"].toString(),QString("Sonar-Test"),3000);
  QTRY_COMPARE_WITH_TIMEOUT(engine.metadata()["artist"].toString(),QString("Sonar"),3000);
  engine.pause();QTRY_VERIFY(!engine.playing());QTRY_VERIFY(engine.seekable());engine.seek(1.5);QTRY_VERIFY(std::abs(engine.position()-1.5)<0.2);
 }
 void crossfadeLifecycle(){
  QTemporaryDir dir;AudioEngine audio(nullptr,true);audio.setTransitionSeconds(.6);audio.setVolume(.31);
  const auto first=QUrl::fromLocalFile(wave(dir.filePath("first.wav"),8,220));const auto next=QUrl::fromLocalFile(wave(dir.filePath("next.wav"),8,880));
  audio.load(first);QTRY_VERIFY(audio.playing());QVERIFY(!audio.transitioning());
  audio.load(next);QTRY_VERIFY(audio.playing()&&audio.transitioning());QVERIFY(audio.transitionProgress()<1);QCOMPARE(audio.volume(),.31);QCOMPARE(audio.source(),next);
  QTRY_VERIFY(audio.transitionProgress()>.15);audio.pause();QTRY_VERIFY(!audio.playing());const double paused=audio.transitionProgress();QTest::qWait(180);QVERIFY(std::abs(audio.transitionProgress()-paused)<.07);
  audio.play();QTRY_VERIFY(audio.playing());QTRY_VERIFY(!audio.transitioning());QCOMPARE(audio.transitionProgress(),1.0);QCOMPARE(audio.volume(),.31);
  audio.load(first);QTRY_VERIFY(audio.transitioning());QTRY_VERIFY(audio.seekable());audio.seek(2);QTRY_VERIFY(!audio.transitioning());QTRY_VERIFY(std::abs(audio.position()-2)<.2);
  audio.load(next);QTRY_VERIFY(audio.transitioning());audio.clear();QTest::qWait(150);QVERIFY(!audio.transitioning());QVERIFY(audio.source().isEmpty());QVERIFY(!audio.playing());
  audio.setTransitionSeconds(0);audio.load(first);QTRY_VERIFY(audio.playing());audio.load(next);QTRY_VERIFY(audio.playing());QVERIFY(!audio.transitioning());
 }
 void systemOutput(){
  if(!qEnvironmentVariableIsSet("SONAR_TEST_SYSTEM_AUDIO"))QSKIP("Enable explicitly to test the system output at zero volume");
  QTemporaryDir directory;QVERIFY(directory.isValid());auto path=wave(directory.filePath("output.wav"),0.4);
  AudioEngine engine;engine.setVolume(0);QSignalSpy ended(&engine,&AudioEngine::ended);
  engine.load(QUrl::fromLocalFile(path));QTRY_VERIFY_WITH_TIMEOUT(engine.playing(),5000);QTRY_COMPARE_WITH_TIMEOUT(ended.count(),1,3000);QVERIFY(engine.error().isEmpty());
 }
 void errorsAndRapidSwitching(){
  QTemporaryDir directory;QVERIFY(directory.isValid());auto first=wave(directory.filePath("first.wav"),3);auto second=wave(directory.filePath("second.wav"),1,880);
  AudioEngine engine(nullptr,true);
  engine.load(QUrl("https://example.com/music.mp3"));QVERIFY(!engine.error().isEmpty());QVERIFY(!engine.loading());
  engine.load(QUrl::fromLocalFile(directory.filePath("missing.wav")));QTRY_VERIFY(!engine.error().isEmpty());QVERIFY(engine.source().isEmpty());
  QFile invalid(directory.filePath("invalid.wav"));QVERIFY(invalid.open(QIODevice::WriteOnly));invalid.write("not audio");invalid.close();
  engine.load(QUrl::fromLocalFile(invalid.fileName()));QTRY_VERIFY_WITH_TIMEOUT(!engine.error().isEmpty(),5000);
  engine.load(QUrl::fromLocalFile(first));engine.load(QUrl::fromLocalFile(second));
  QTRY_VERIFY_WITH_TIMEOUT(engine.playing(),5000);QCOMPARE(engine.source(),QUrl::fromLocalFile(second));QTRY_VERIFY(engine.duration()>0.9&&engine.duration()<1.1);QVERIFY(engine.error().isEmpty());
  engine.clear();QTest::qWait(150);QVERIFY(engine.metadata().isEmpty());QVERIFY(engine.spectrum().isEmpty());QCOMPARE(engine.duration(),0.0);
 }
};
QTEST_GUILESS_MAIN(AudioTest)
#include "AudioTest.moc"
