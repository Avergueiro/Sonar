#include "PresetStore.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QUrl>
class PresetStoreTest:public QObject {
 Q_OBJECT
 static QString write(const QString &path,const QByteArray &data){QFile file(path);if(!file.open(QIODevice::WriteOnly)||file.write(data)!=data.size())return {};file.close();return path;}
 static QVariantList urls(const QStringList &files){QVariantList result;for(const auto &file:files)result.append(QUrl::fromLocalFile(file));return result;}
private slots:
 void importUnicodeAndDeduplicate(){
  QTemporaryDir dir;QVERIFY(dir.isValid());const auto builtins=dir.filePath("builtins"),user=dir.filePath("profile");QVERIFY(QDir().mkpath(builtins));
  const QByteArray data="[preset00]\nwave_r=0.8\n";const auto file=write(dir.filePath(QString::fromUtf8("Órbita 日本.milk")),data);QVERIFY(!file.isEmpty());
  auto result=PresetStore::importFiles(urls({file}),builtins,user);QCOMPARE(result["imported"].toInt(),1);QVERIFY(result["errors"].toList().isEmpty());
  const auto path=result["selectedPath"].toString();QVERIFY(path.startsWith(user+"/"));QFile saved(path);QVERIFY(saved.open(QIODevice::ReadOnly));QCOMPARE(saved.readAll(),data);saved.close();
  const auto duplicate=write(dir.filePath("different-name.MILK"),data);result=PresetStore::importFiles(urls({duplicate}),builtins,user);QCOMPARE(result["imported"].toInt(),0);QCOMPARE(result["duplicates"].toInt(),1);
  const auto catalog=PresetStore::scan(builtins,user);QCOMPARE(catalog.paths.size(),1);QCOMPARE(catalog.names[0],QString::fromUtf8("Órbita 日本"));
  QFile original(file);QVERIFY(original.open(QIODevice::ReadOnly));QCOMPARE(original.readAll(),data);
 }
 void builtinDuplicateAndMixedFiles(){
  QTemporaryDir dir;const auto builtins=dir.filePath("builtins"),user=dir.filePath("profile");QVERIFY(QDir().mkpath(builtins));
  const QByteArray data="[preset00]\nfDecay=0.9\n";QVERIFY(!write(builtins+"/Original.milk",data).isEmpty());
  const auto duplicate=write(dir.filePath("copy.milk"),data),bad=write(dir.filePath("bad.milk"),"not a preset"),exe=write(dir.filePath("test.exe"),data),valid=write(dir.filePath("New.milk"),"[preset00]\nwave_g=0.7\n");
  auto inputs=urls({duplicate,bad,exe,valid});inputs.append(QUrl("https://example.invalid/test.milk"));
  const auto result=PresetStore::importFiles(inputs,builtins,user);QCOMPARE(result["imported"].toInt(),1);QCOMPARE(result["duplicates"].toInt(),1);QCOMPARE(result["errors"].toList().size(),3);QCOMPARE(PresetStore::scan(builtins,user).paths.size(),2);
 }
 void oversizedBinaryAndBatchLimit(){
  QTemporaryDir dir;const auto big=write(dir.filePath("big.milk"),QByteArray(4*1024*1024+1,'x'));const auto binary=write(dir.filePath("binary.milk"),QByteArray("[preset00]\0text",15));
  auto result=PresetStore::importFiles(urls({big,binary}),{},dir.filePath("profile"));QCOMPARE(result["imported"].toInt(),0);QCOMPARE(result["errors"].toList().size(),2);
  const auto good=write(dir.filePath("good.milk"),"[preset00]\nwave_b=1\n");QVariantList many;for(int i=0;i<129;++i)many.append(QUrl::fromLocalFile(good));
  result=PresetStore::importFiles(many,{},dir.filePath("profile"));QCOMPARE(result["imported"].toInt(),1);QCOMPARE(result["duplicates"].toInt(),127);QCOMPARE(result["errors"].toList().size(),1);
 }
 void scanRecursivelyAndKeepSources(){
  QTemporaryDir dir;const auto root=dir.filePath("root");QVERIFY(QDir().mkpath(root+"/nested"));
  const auto file=write(root+"/nested/Zeta.MILK","[preset00]\n");QVERIFY(!file.isEmpty());QVERIFY(!write(root+"/Alpha.milk","[preset00]\n").isEmpty());QVERIFY(!write(root+"/ignore.prjm","[preset00]\n").isEmpty());
  const auto catalog=PresetStore::scan(root,root);QCOMPARE(catalog.names,QStringList({"Alpha","Zeta"}));QVERIFY(QFileInfo::exists(file));
 }
 void noOverwriteDestination(){
  QTemporaryDir dir;const QByteArray data="[preset00]\nwave_r=1\n";const auto file=write(dir.filePath("Effect.milk"),data);const auto user=dir.filePath("profile");
  const auto result=PresetStore::importFiles(urls({file}),{},user);const auto target=result["selectedPath"].toString();QVERIFY(!target.isEmpty());QVERIFY(!write(target,"user edited this file").isEmpty());
  const auto retry=PresetStore::importFiles(urls({file}),{},user);QCOMPARE(retry["imported"].toInt(),0);QCOMPARE(retry["errors"].toList().size(),1);QFile edited(target);QVERIFY(edited.open(QIODevice::ReadOnly));QCOMPARE(edited.readAll(),QByteArray("user edited this file"));
 }
};
QTEST_GUILESS_MAIN(PresetStoreTest)
#include "PresetStoreTest.moc"
