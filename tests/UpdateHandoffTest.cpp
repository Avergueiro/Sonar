// F4/F5 update-handoff suite: the native sonar-update-helper.exe command-line
// contract (argument parsing, malformed/missing arguments, invalid installer
// and marker paths — observed through the helper exit codes pinned in
// src/UpdateContract.h), application-side startup-marker creation/read/
// validation, F5 startup confirmation (confirmStartupIfPending), process-
// creation failure (the handoff must not report success and must not invoke
// the shutdown callback) and duplicate-handoff prevention.
// Isolation: marker writes are redirected into a temporary profile via
// SONAR_MODERN_PROFILE_DIR (ProfilePaths.h sonarPath); the real user profile
// and installation are never touched. The helper exe lives next to this test
// exe in the same build tree and is guaranteed by add_dependencies.
#include <QtTest>
#include <QCoreApplication>
#include <QProcess>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include "UpdateHandoff.h"
#include "UpdateContract.h"
#include "UpdateFixtures.h"
namespace {
using updateFixture::helperExe;
int runHelper(const QStringList &arguments){return updateFixture::runHelper(arguments);}
// A plausible .exe file for installer-path validation (content is irrelevant:
// F4 never executes it).
QString fakeInstaller(QTemporaryDir &dir,const QString &name=QStringLiteral("sonar-setup-9.9.9.exe")){
 const QString path=dir.filePath(name);
 QFile file(path);
 // QVERIFY cannot be used in value-returning helpers (it expands to return;).
 if(!file.open(QIODevice::WriteOnly))return {};
 file.write("MZ-fixture");
 file.close();
 return path;
}
QString writeMarkerJson(QTemporaryDir &dir,const QString &version,qint64 pid,const QString &subdir=QStringLiteral("marker")){
 const QString path=dir.filePath(subdir+QStringLiteral("/sonar-startup-marker.json"));
 QDir().mkpath(QFileInfo(path).absolutePath());
 QFile file(path);
 if(!file.open(QIODevice::WriteOnly))return {};
 file.write(QString::fromLatin1("{\"schema\":1,\"expectedVersion\":\"%1\",\"timestampUtc\":\"2026-01-02T03:04:05.678Z\",\"parentPid\":%2,\"installerSha256\":\"%3\"}").arg(version).arg(pid).arg(QString(64,'a')).toUtf8());
 file.close();
 return path;
}
// Redirects sonarPath() into a temporary profile for the duration of a slot.
class ProfileGuard {
public:
 explicit ProfileGuard(QTemporaryDir &dir){m_previous=qEnvironmentVariable("SONAR_MODERN_PROFILE_DIR").toUtf8();qputenv("SONAR_MODERN_PROFILE_DIR",dir.path().toUtf8());UpdateHandoff::resetHandoffGuard();}
 ~ProfileGuard(){if(m_previous.isEmpty())qputenv("SONAR_MODERN_PROFILE_DIR","");else qputenv("SONAR_MODERN_PROFILE_DIR",m_previous.constData());UpdateHandoff::resetHandoffGuard();}
private:
 QByteArray m_previous;
};
}
class UpdateHandoffTest:public QObject {
 Q_OBJECT
private slots:
 // --- helper command-line contract (exit codes) -------------------------------
 // Full F5 contract accepted end to end: a short-lived child acts as the
 // handing-off parent; the fixture installer succeeds and the fixture
 // application confirms startup, so the helper must reach Ok.
 void helperAcceptsValidArguments(){
  QVERIFY(QFile::exists(helperExe()));
  QVERIFY(QFile::exists(updateFixture::fixtureExe()));
  QTemporaryDir dir;QVERIFY(dir.isValid());
  QProcess *sleeper=updateFixture::startSleeper(2);
  QVERIFY(sleeper->processId()>0);
  updateFixture::Set set;
  QVERIFY(updateFixture::buildSet(dir,&set,QStringLiteral("9.9.9"),sleeper->processId()));
  QMap<QString,QString> environment=updateFixture::testEnvironment();
  environment.insert(QStringLiteral("SONAR_FIXTURE_INSTALLER_EXIT"),QStringLiteral("0"));
  const int code=updateFixture::runHelper(updateFixture::contractArguments(set),environment);
  sleeper->waitForFinished(15000);
  delete sleeper;
  QCOMPARE(code,int(sonar::contract::ExitCode::Ok));
 }
 void helperRejectsMalformedArguments(){
  const int usage=int(sonar::contract::ExitCode::Usage);
  QCOMPARE(runHelper({}),usage); // no arguments at all
  QTemporaryDir dir;QVERIFY(dir.isValid());
  const QString installer=fakeInstaller(dir);
  const QString marker=writeMarkerJson(dir,"9.9.9",QCoreApplication::applicationPid());
  const QString pid=QString::number(QCoreApplication::applicationPid());
  // Missing key: every argument set minus one required key.
  QCOMPARE(runHelper({QStringLiteral("--parent-pid"),pid,QStringLiteral("--installer"),installer,QStringLiteral("--version"),"9.9.9"}),usage);
  QCOMPARE(runHelper({QStringLiteral("--installer"),installer,QStringLiteral("--version"),"9.9.9",QStringLiteral("--marker"),marker}),usage);
  // Unknown key.
  QCOMPARE(runHelper({QStringLiteral("--parent-pid"),pid,QStringLiteral("--installer"),installer,QStringLiteral("--version"),"9.9.9",QStringLiteral("--marker"),marker,QStringLiteral("--surprise"),"1"}),usage);
  // Value-less key (last argument is a key).
  QCOMPARE(runHelper({QStringLiteral("--parent-pid"),pid,QStringLiteral("--installer"),installer,QStringLiteral("--version"),"9.9.9",QStringLiteral("--marker")}),usage);
  // Duplicated key.
  QCOMPARE(runHelper({QStringLiteral("--parent-pid"),pid,QStringLiteral("--parent-pid"),pid,QStringLiteral("--installer"),installer,QStringLiteral("--version"),"9.9.9",QStringLiteral("--marker"),marker}),usage);
  // Malformed pid (zero, non-numeric) and malformed versions.
  QCOMPARE(runHelper({QStringLiteral("--parent-pid"),"0",QStringLiteral("--installer"),installer,QStringLiteral("--version"),"9.9.9",QStringLiteral("--marker"),marker}),usage);
  QCOMPARE(runHelper({QStringLiteral("--parent-pid"),"abc",QStringLiteral("--installer"),installer,QStringLiteral("--version"),"9.9.9",QStringLiteral("--marker"),marker}),usage);
  QCOMPARE(runHelper({QStringLiteral("--parent-pid"),pid,QStringLiteral("--installer"),installer,QStringLiteral("--version"),"9.9",QStringLiteral("--marker"),marker}),usage);
  QCOMPARE(runHelper({QStringLiteral("--parent-pid"),pid,QStringLiteral("--installer"),installer,QStringLiteral("--version"),"9.9.9.1",QStringLiteral("--marker"),marker}),usage);
 }
 void helperRejectsInvalidPaths(){
  QTemporaryDir dir;QVERIFY(dir.isValid());
  updateFixture::Set set;
  QVERIFY(updateFixture::buildSet(dir,&set));
  // Missing / non-executable / relative installer paths (F4 semantics: the
  // installer is checked before path absoluteness of the other keys).
  QStringList arguments=updateFixture::contractArguments(set);
  arguments[3]=dir.filePath("missing.exe");
  QCOMPARE(runHelper(arguments),int(sonar::contract::ExitCode::InstallerInvalid));
  arguments=updateFixture::contractArguments(set);
  arguments[3]=fakeInstaller(dir,"installer.txt");
  QCOMPARE(runHelper(arguments),int(sonar::contract::ExitCode::InstallerInvalid));
  arguments=updateFixture::contractArguments(set);
  arguments[3]="sonar-setup.exe";
  QCOMPARE(runHelper(arguments),int(sonar::contract::ExitCode::InstallerInvalid));
  // Marker parent directory that does not exist.
  arguments=updateFixture::contractArguments(set);
  arguments[7]=dir.filePath("nope/sonar-startup-marker.json");
  QCOMPARE(runHelper(arguments),int(sonar::contract::ExitCode::MarkerInvalid));
  // Installer outside the update cache (exists, .exe, but wrong location;
  // transaction metadata is rewritten to match so the cache check fires).
  const QString outside=dir.filePath("elsewhere/sonar-setup-9.9.9.exe");
  QDir().mkpath(QFileInfo(outside).absolutePath());
  QVERIFY(QFile::copy(set.installer,outside));
  arguments=updateFixture::contractArguments(set);
  arguments[3]=outside;
  QString transactionText;
  {
   QFile file(set.transaction+"/transaction.json");
   QVERIFY(file.open(QIODevice::ReadOnly));
   transactionText=QString::fromUtf8(file.readAll());
   file.close();
   QVERIFY(file.open(QIODevice::WriteOnly));
   file.write(transactionText.replace(set.installer,outside).toUtf8());
   file.close();
  }
  QCOMPARE(runHelper(arguments),int(sonar::contract::ExitCode::InstallerInvalid));
  {
   QFile file(set.transaction+"/transaction.json");
   QVERIFY(file.open(QIODevice::WriteOnly));
   file.write(transactionText.toUtf8());
   file.close();
  }
  // Dead parent process: capture the PID while the child is still started
  // (QProcess::processId() may already report -1 once it has been reaped).
  QProcess cmd;cmd.start("cmd.exe",{QStringLiteral("/c"),QStringLiteral("exit 0")});
  QVERIFY(cmd.waitForStarted(5000));
  const QString deadPid=QString::number(cmd.processId());
  QVERIFY(cmd.waitForFinished(10000));
  arguments=updateFixture::contractArguments(set);
  arguments[1]=deadPid;
  QCOMPARE(runHelper(arguments),int(sonar::contract::ExitCode::ParentGone));
 }
 void helperRejectsMarkerMismatch(){
  QTemporaryDir dir;QVERIFY(dir.isValid());
  updateFixture::Set set;
  QVERIFY(updateFixture::buildSet(dir,&set));
  // Version mismatch between --version and the marker.
  QVERIFY(updateFixture::writeText(set.marker,QString::fromLatin1("{\"schema\":1,\"expectedVersion\":\"8.8.8\",\"timestampUtc\":\"2026-01-02T03:04:05.678Z\",\"parentPid\":%1,\"installerSha256\":\"%2\"}").arg(set.parentPid).arg(QString(64,'a'))));
  QCOMPARE(runHelper(updateFixture::contractArguments(set)),int(sonar::contract::ExitCode::MarkerInvalid));
  // Corrupted marker JSON.
  const QString corruptPath=dir.filePath("corrupt/sonar-startup-marker.json");
  QDir().mkpath(QFileInfo(corruptPath).absolutePath());
  QVERIFY(updateFixture::writeText(corruptPath,"{not json"));
  QStringList arguments=updateFixture::contractArguments(set);
  arguments[7]=corruptPath;
  QCOMPARE(runHelper(arguments),int(sonar::contract::ExitCode::MarkerInvalid));
 }
 // --- application-side marker creation/read/validation ------------------------
 void markerCreationAndValidation(){
  QTemporaryDir dir;QVERIFY(dir.isValid());
  ProfileGuard guard(dir);
  QString error;
  QVERIFY(UpdateHandoff::writeMarker("9.9.9",QString(64,'B'),&error));
  QVERIFY(QFile::exists(UpdateHandoff::markerFilePath()));
  StartupMarkerData marker;
  QVERIFY(UpdateHandoff::readMarker(&marker,&error));
  QCOMPARE(marker.schema,int(sonar::contract::kSchema));
  QCOMPARE(marker.expectedVersion,QStringLiteral("9.9.9"));
  QCOMPARE(marker.parentPid,qint64(QCoreApplication::applicationPid()));
  QCOMPARE(marker.installerSha256,QString(64,'b'));
  QVERIFY(marker.timestampUtc.endsWith('Z'));
QVERIFY(UpdateHandoff::validateMarker(marker,"9.9.9",QCoreApplication::applicationPid(),&error));
  QVERIFY(UpdateHandoff::validateMarker(marker,"9.9.9",QCoreApplication::applicationPid(),&error));
  // Wrong expected version / wrong parent pid / unknown schema all fail.
  StartupMarkerData tampered=marker;tampered.expectedVersion="8.8.8";
  QVERIFY(!UpdateHandoff::validateMarker(tampered,"9.9.9",QCoreApplication::applicationPid(),&error));
  tampered=marker;tampered.parentPid=marker.parentPid+1;
  QVERIFY(!UpdateHandoff::validateMarker(tampered,"9.9.9",QCoreApplication::applicationPid(),&error));
  tampered=marker;tampered.schema=int(sonar::contract::kSchema)+1;
  QVERIFY(!UpdateHandoff::validateMarker(tampered,"9.9.9",QCoreApplication::applicationPid(),&error));
  tampered=marker;tampered.installerSha256="not-a-hash";
  QVERIFY(!UpdateHandoff::validateMarker(tampered,"9.9.9",QCoreApplication::applicationPid(),&error));
  // Corrupted marker file fails to read.
  QFile file(UpdateHandoff::markerFilePath());QVERIFY(file.open(QIODevice::WriteOnly));file.write("{broken");file.close();
  QVERIFY(!UpdateHandoff::readMarker(&marker,&error));
 }
 // --- handoff lifecycle --------------------------------------------------------
 // Process creation failure: no success, no shutdown callback, guard unconsumed
 // (the player keeps running and a later valid handoff still works).
 void handoffProcessCreationFailure(){
  QTemporaryDir dir;QVERIFY(dir.isValid());
  ProfileGuard guard(dir);
  UpdateHandoff::setHelperPathOverride(dir.filePath("missing-helper.exe"));
  const QString installer=fakeInstaller(dir);
  QString error;int shutdownCalls=0;
  QVERIFY(!UpdateHandoff::start(installer,"9.9.9",QString(64,'c'),[&]{++shutdownCalls;},&error));
  QVERIFY(!error.isEmpty());
  QCOMPARE(shutdownCalls,0);
  QVERIFY(!UpdateHandoff::handoffStarted());
  // The failure consumed nothing: a second attempt with the same (still
  // broken) helper location fails the same clean way, not via the guard.
  QVERIFY(!UpdateHandoff::start(installer,"9.9.9",QString(64,'c'),[&]{++shutdownCalls;},&error));
  QVERIFY(!error.isEmpty());
  QCOMPARE(shutdownCalls,0);
  UpdateHandoff::setHelperPathOverride(QString());
 }
 // Duplicate prevention on the real helper: first handoff spawns and reports
 // success (shutdown callback fires, transaction directory created), the second
 // is refused with a clear error while the guard is still set.
 void duplicateHandoffPrevention(){
  QTemporaryDir dir;QVERIFY(dir.isValid());
  ProfileGuard guard(dir);
  QVERIFY(QFile::exists(helperExe()));
  // The spawned helper must not linger: it waits for THIS process to exit, so
  // shorten the wait and disable elevation for the stray invocation.
  const QByteArray previousWait=qEnvironmentVariable("SONAR_UPDATE_HELPER_WAIT_MS").toUtf8();
  const QByteArray previousElevate=qEnvironmentVariable("SONAR_UPDATE_HELPER_NO_ELEVATE").toUtf8();
  qputenv("SONAR_UPDATE_HELPER_WAIT_MS","1000");
  qputenv("SONAR_UPDATE_HELPER_NO_ELEVATE","1");
  const QString installer=fakeInstaller(dir);
  QString error;int shutdownCalls=0;
  const auto onShutdown=[&]{++shutdownCalls;};
  QVERIFY(UpdateHandoff::start(installer,"9.9.9",QString(64,'d'),onShutdown,&error));
  QCOMPARE(shutdownCalls,1);
  QVERIFY(UpdateHandoff::handoffStarted());
  // F5: start() creates the transaction directory + metadata before spawning.
  const QDir transactions(UpdateHandoff::transactionsDirectory());
  QVERIFY(transactions.exists());
  QVERIFY(!transactions.entryList(QDir::Dirs|QDir::NoDotAndDotDot).isEmpty());
  QVERIFY(!UpdateHandoff::start(installer,"9.9.9",QString(64,'d'),onShutdown,&error));
  QCOMPARE(shutdownCalls,1); // the refused duplicate never fires shutdown
  QVERIFY(UpdateHandoff::handoffStarted());
  if(previousWait.isEmpty())qputenv("SONAR_UPDATE_HELPER_WAIT_MS","");else qputenv("SONAR_UPDATE_HELPER_WAIT_MS",previousWait.constData());
  if(previousElevate.isEmpty())qputenv("SONAR_UPDATE_HELPER_NO_ELEVATE","");else qputenv("SONAR_UPDATE_HELPER_NO_ELEVATE",previousElevate.constData());
 }
 // F5 startup confirmation: no pending transaction → silent false; a pointer
 // to a transaction expecting exactly SONAR_VERSION → startup-confirmed.json
 // written inside the transaction directory; version mismatch or garbage
 // pointer → false and nothing written.
 void confirmStartupIfPending(){
  QTemporaryDir dir;QVERIFY(dir.isValid());
  ProfileGuard guard(dir);
  QString error;
  QVERIFY(!UpdateHandoff::confirmStartupIfPending(&error)); // no pointer yet
  const QString version=QString::fromLatin1(SONAR_VERSION);
  const QString transactionDir=UpdateHandoff::transactionsDirectory()+"/"+version+"-20260102-030405-678-1";
  QDir().mkpath(transactionDir);
  const QString transactionJson=QString::fromLatin1("{\"schema\":1,\"transactionId\":\"t\",\"expectedVersion\":\"%1\",\"parentPid\":1,\"installerSha256\":\"%2\",\"installerPath\":\"c:\\x.exe\",\"installDir\":\"c:\\y\",\"cacheRoot\":\"c:\\z\",\"markerPath\":\"c:\\m.json\",\"stateUtc\":\"2026-01-02T03:04:05.678Z\",\"state\":\"handoff\"}").arg(version,QString(64,'a'));
  QVERIFY(updateFixture::writeText(transactionDir+"/transaction.json",transactionJson));
  QVERIFY(updateFixture::writeText(UpdateHandoff::activePointerPath(),transactionDir));
  QVERIFY(UpdateHandoff::confirmStartupIfPending(&error));
  QFile confirmed(transactionDir+"/startup-confirmed.json");
  QVERIFY(confirmed.open(QIODevice::ReadOnly));
  const QJsonDocument document=QJsonDocument::fromJson(confirmed.readAll());
  confirmed.close();
  QCOMPARE(document.object().value(QStringLiteral("schema")).toInt(),int(sonar::contract::kSchema));
  QCOMPARE(document.object().value(QStringLiteral("version")).toString(),version);
  QCOMPARE(document.object().value(QStringLiteral("pid")).toDouble(),double(QCoreApplication::applicationPid()));
  // Version mismatch: the confirmation is removed and not re-written.
  QVERIFY(confirmed.remove());
  QString mismatched=transactionJson;
  mismatched.replace(version,QStringLiteral("0.0.1"));
  QVERIFY(updateFixture::writeText(transactionDir+"/transaction.json",mismatched));
  QVERIFY(!UpdateHandoff::confirmStartupIfPending(&error));
  QVERIFY(!QFile::exists(transactionDir+"/startup-confirmed.json"));
  // Garbage pointer: false, no crash.
  QVERIFY(updateFixture::writeText(UpdateHandoff::activePointerPath(),dir.filePath("nowhere")));
  QVERIFY(!UpdateHandoff::confirmStartupIfPending(&error));
 }
};

QTEST_GUILESS_MAIN(UpdateHandoffTest)
#include "UpdateHandoffTest.moc"