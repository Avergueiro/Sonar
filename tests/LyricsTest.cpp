#include "TestTools.h"
#include "TagLibPath.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QProcess>
#include <taglib/mpegfile.h>
#include <taglib/id3v2tag.h>
#include <taglib/unsynchronizedlyricsframe.h>
#include <taglib/synchronizedlyricsframe.h>
#include "LocalLyrics.h"
class LyricsTest : public QObject {
 Q_OBJECT
private:
 static void put(const QString &path,const QByteArray &text){QFile file(path);QVERIFY(file.open(QIODevice::WriteOnly));QCOMPARE(file.write(text),text.size());}
private slots:
 void embeddedLyricsTakePriority(){
  QTemporaryDir dir;const auto path=dir.filePath("embedded.mp3");QProcess encoder;encoder.start(gstLaunchExecutable(),{"-q","audiotestsrc","num-buffers=20","!","lamemp3enc","!","filesink","location="+path});QVERIFY2(encoder.waitForFinished(),qPrintable(encoder.errorString()));QCOMPARE(encoder.exitCode(),0);
  put(dir.filePath("embedded.lrc"),"[00:00]Sidecar");
  {TagLib::MPEG::File file(TagLibPath(path).data());auto *frame=new TagLib::ID3v2::UnsynchronizedLyricsFrame(TagLib::String::UTF8);frame->setText("Embedded words");file.ID3v2Tag(true)->addFrame(frame);QVERIFY(file.save());}
  auto result=LyricsFile::read(QUrl::fromLocalFile(path));QCOMPARE(result["lines"].toList()[0].toMap()["text"].toString(),QString("Embedded words"));QVERIFY(!result["synchronized"].toBool());
  {TagLib::MPEG::File file(TagLibPath(path).data());auto *frame=new TagLib::ID3v2::SynchronizedLyricsFrame(TagLib::String::UTF8);frame->setTimestampFormat(TagLib::ID3v2::SynchronizedLyricsFrame::AbsoluteMilliseconds);frame->setType(TagLib::ID3v2::SynchronizedLyricsFrame::Lyrics);TagLib::ID3v2::SynchronizedLyricsFrame::SynchedTextList lines;lines.append(TagLib::ID3v2::SynchronizedLyricsFrame::SynchedText(1250,"Timed embedded"));frame->setSynchedText(lines);file.ID3v2Tag(true)->addFrame(frame);QVERIFY(file.save());}
  result=LyricsFile::read(QUrl::fromLocalFile(path));QVERIFY(result["synchronized"].toBool());QCOMPARE(result["lines"].toList()[0].toMap()["seconds"].toDouble(),1.25);QCOMPARE(result["lines"].toList()[0].toMap()["text"].toString(),QString("Timed embedded"));
 }
 void parsesTimedLyrics(){
  const auto result=LyricsFile::parse("[ar:Artist]\r\n[00:05.250]Second\r\n[00:01.5][00:03.50]Refrain\n[offset:+250]\n[00:03.50]Translation\n[00:06.00]\n[00:08.00]<00:08.00>Word <00:08.25>timing",true);
  QCOMPARE(result["status"].toString(),QString("ready"));QVERIFY(result["synchronized"].toBool());const auto lines=result["lines"].toList();QCOMPARE(lines.size(),5);QCOMPARE(lines[0].toMap()["seconds"].toDouble(),1.25);QCOMPARE(lines[1].toMap()["seconds"].toDouble(),3.25);QCOMPARE(lines[1].toMap()["text"].toString(),QString("Refrain\nTranslation"));QCOMPARE(lines[2].toMap()["seconds"].toDouble(),5.0);QCOMPARE(lines[3].toMap()["text"].toString(),QString());QCOMPARE(lines[4].toMap()["text"].toString(),QString("Word timing"));
  auto negative=LyricsFile::parse("[offset:-500]\n[00:01.00]Delayed",true);QCOMPARE(negative["lines"].toList()[0].toMap()["seconds"].toDouble(),1.5);
 }
 void plainTextAndErrors(){
  const auto plain=LyricsFile::parse(QByteArray::fromHex("efbbbf")+"<b>Original text</b>\n\nOutro verso",false);QCOMPARE(plain["status"].toString(),QString("ready"));QVERIFY(!plain["synchronized"].toBool());QCOMPARE(plain["lines"].toList().size(),3);QCOMPARE(plain["lines"].toList()[0].toMap()["text"].toString(),QString("<b>Original text</b>"));
  QCOMPARE(LyricsFile::parse("[00:99]Bad\n[ar:Artist]",true)["status"].toString(),QString("error"));QCOMPARE(LyricsFile::parse(" \n ",false)["status"].toString(),QString("error"));QCOMPARE(LyricsFile::parse(QByteArray(1024*1024+1,'a'),false)["status"].toString(),QString("error"));
  auto utf16=LyricsFile::parse(QByteArray::fromHex("fffe4100e700e3006f00"),false);QCOMPARE(utf16["lines"].toList()[0].toMap()["text"].toString(),QString::fromUtf8("Ação"));
 }
 void localFallbackAndReload(){
  QTemporaryDir dir;QVERIFY(dir.isValid());auto url=QUrl::fromLocalFile(dir.filePath("song.mix.flac"));LocalLyrics lyrics;lyrics.setSource(url);QTRY_COMPARE(lyrics.status(),QString("missing"));
  put(dir.filePath("song.mix.txt"),"Texto local");lyrics.reload();QTRY_COMPARE(lyrics.status(),QString("ready"));QVERIFY(!lyrics.synchronized());QCOMPARE(lyrics.fileName(),QString("song.mix.txt"));
  put(dir.filePath("song.mix.lrc"),"[00:01.00]First\n[00:03.50]Second");lyrics.reload();QTRY_VERIFY(lyrics.synchronized());QCOMPARE(lyrics.activeIndex(),-1);lyrics.setPosition(1);QCOMPARE(lyrics.activeIndex(),0);lyrics.setPosition(3.5);QCOMPARE(lyrics.activeIndex(),1);lyrics.setPosition(2);QCOMPARE(lyrics.activeIndex(),0);lyrics.setPosition(0);QCOMPARE(lyrics.activeIndex(),-1);
  put(dir.filePath("song.mix.lrc"),"invalid");lyrics.reload();QTRY_COMPARE(lyrics.status(),QString("ready"));QVERIFY(!lyrics.synchronized());QCOMPARE(lyrics.activeIndex(),-1);
  lyrics.setSource({});QCOMPARE(lyrics.status(),QString("empty"));QVERIFY(lyrics.lines().isEmpty());
 }
 void rapidTrackChanges(){
  QTemporaryDir dir;QVERIFY(dir.isValid());put(dir.filePath("a.lrc"),"[00:00.00]First song");put(dir.filePath("b.lrc"),"[00:00.00]Second song");LocalLyrics lyrics;
  for(int i=0;i<20;++i)lyrics.setSource(QUrl::fromLocalFile(dir.filePath(i%2?"b.flac":"a.flac")));
  QTRY_COMPARE(lyrics.status(),QString("ready"));QCOMPARE(lyrics.lines()[0].toMap()["text"].toString(),QString("Second song"));QTest::qWait(50);QCOMPARE(lyrics.lines()[0].toMap()["text"].toString(),QString("Second song"));
 }
};
QTEST_GUILESS_MAIN(LyricsTest)
#include "LyricsTest.moc"
