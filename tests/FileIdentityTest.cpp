#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include "FileIdentity.h"
class FileIdentityTest : public QObject {
 Q_OBJECT
private slots:
 void unicodeRenamePreservesIdentity(){
  QTemporaryDir dir;QVERIFY(dir.isValid());
  const auto original=dir.filePath(QStringLiteral("m\u00fasica-\u6771\u4eac.wav"));
  QFile file(original);QVERIFY(file.open(QIODevice::WriteOnly));file.write("sample");file.close();
  const auto identity=nativeFileIdentity(original);QVERIFY(!identity.isEmpty());
  const auto renamed=dir.filePath(QStringLiteral("renomeada-\u00e7\u00e3o.wav"));
  QVERIFY(QFile::rename(original,renamed));QCOMPARE(nativeFileIdentity(renamed),identity);
  QVERIFY(nativeFileIdentity(original).isEmpty());
 }
};
QTEST_GUILESS_MAIN(FileIdentityTest)
#include "FileIdentityTest.moc"
