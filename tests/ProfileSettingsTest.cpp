#include "ProfileSettings.h"
#include <QtTest>
#include <QTemporaryDir>
class ProfileSettingsTest:public QObject {
 Q_OBJECT
private slots:
 void migrateOnlyPreferences(){
  QTemporaryDir directory;QVERIFY(directory.isValid());QSettings source(directory.filePath("legacy.ini"),QSettings::IniFormat),destination(directory.filePath("profile.ini"),QSettings::IniFormat);
  source.setValue("interface/theme",2);source.setValue("interface/volume",37);source.setValue("interface/customTheme",QVariantMap{{"enabled",true},{"accent","#72d6ff"}});source.setValue("unrelated/key",123);source.sync();
  const auto original=source.allKeys();QVERIFY(migrateLegacyPreferences(source,destination));QCOMPARE(destination.value("interface/theme").toInt(),2);QCOMPARE(destination.value("interface/volume").toInt(),37);QCOMPARE(destination.value("interface/customTheme").toMap()["accent"].toString(),QString("#72d6ff"));QVERIFY(!destination.contains("unrelated/key"));QCOMPARE(source.allKeys(),original);
  source.setValue("interface/theme",4);source.sync();QVERIFY(!migrateLegacyPreferences(source,destination));QCOMPARE(destination.value("interface/theme").toInt(),2);
  QSettings reloaded(directory.filePath("profile.ini"),QSettings::IniFormat);QCOMPARE(reloaded.value("interface/volume").toInt(),37);QVERIFY(reloaded.value("profile/legacyRegistryImported").toBool());
 }
 void existingProfileWins(){
  QTemporaryDir directory;QSettings source(directory.filePath("legacy.ini"),QSettings::IniFormat),destination(directory.filePath("profile.ini"),QSettings::IniFormat);
  source.setValue("interface/volume",90);destination.setValue("interface/volume",0);QVERIFY(!migrateLegacyPreferences(source,destination));QCOMPARE(destination.value("interface/volume").toInt(),0);
 }
 void explicitIniIsIsolated(){
  QTemporaryDir directory;QVERIFY(directory.isValid());const auto previous=QSettings::defaultFormat();QSettings::setDefaultFormat(QSettings::IniFormat);
  QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,directory.path());
  QSettings settings(QSettings::defaultFormat(),QSettings::UserScope,"Sonar","Sonar");settings.setFallbacksEnabled(false);QCOMPARE(settings.format(),QSettings::IniFormat);QVERIFY(settings.fileName().startsWith(directory.path()+"/"));settings.setValue("interface/theme",3);settings.sync();QVERIFY(QFileInfo::exists(settings.fileName()));
  QSettings::setDefaultFormat(previous);
 }
};
QTEST_GUILESS_MAIN(ProfileSettingsTest)
#include "ProfileSettingsTest.moc"
