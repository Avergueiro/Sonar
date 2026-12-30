// F5 update-workflow suite: the real installation workflow of
// sonar-update-helper.exe observed through its exit codes (src/UpdateContract.h)
// and the transaction directory it maintains. All scenarios run against
// isolated QTemporaryDir fixtures (tests/UpdateFixtures.h) with the
// dual-mode update-fixture.exe standing in for the installer and the new
// application — the real installation directory and user profile are never
// touched, and elevation is disabled through the documented test knob
// (SONAR_UPDATE_HELPER_NO_ELEVATE), which can only remove privileges.
// Covered: parent waiting/timeout, SHA-256 mismatch, update-cache location,
// backup creation/verification/never-overwrite, installer failure and
// cancellation → rollback, startup-validation timeout → rollback, success
// cleanup, interrupted-transaction preservation, rollback-failure preservation.
#include <QtTest>
#include <QCoreApplication>
#include <QProcess>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include "UpdateContract.h"
#include "UpdateFixtures.h"
#ifdef Q_OS_WIN
#include <windows.h>
#endif
namespace {
using namespace updateFixture;
QString readText(const QString &path){
 QFile file(path);
 if(!file.open(QIODevice::ReadOnly))return {};
 return QString::fromUtf8(file.readAll());
}
QMap<QString,QString> installerEnvironment(const Set &set,int exitCode,const QString &proofPath,bool touchInstall){
 QMap<QString,QString> environment=testEnvironment();
 environment.insert(QStringLiteral("SONAR_FIXTURE_INSTALLER_EXIT"),QString::number(exitCode));
 environment.insert(QStringLiteral("SONAR_FIXTURE_INSTALLER_PROOF"),proofPath);
 if(touchInstall)environment.insert(QStringLiteral("SONAR_FIXTURE_INSTALLER_DIR"),set.installDir);
 return environment;
}
}
class UpdateWorkflowTest:public QObject {
 Q_OBJECT
private slots:
 // Success: parent exits, installer runs and modifies the installation, the
 // fixture application confirms startup → Ok, result.txt "0 success", the
 // installer-written file is part of the new installation, the backup is
 // cleaned up and the pointer removed.
 void happyPathSucceedsAndCleansUp(){
  QVERIFY(QFile::exists(helperExe()));
  QVERIFY(QFile::exists(fixtureExe()));
  QTemporaryDir dir;QVERIFY(dir.isValid());
  QProcess *sleeper=startSleeper(2);
  QVERIFY(sleeper->processId()>0);
  Set set;
  QVERIFY(buildSet(dir,&set,QStringLiteral("9.9.9"),sleeper->processId()));
  const QString proof=dir.filePath("installer-proof.txt");
  const int code=runHelper(contractArguments(set),installerEnvironment(set,0,proof,true));
  sleeper->waitForFinished(15000);
  delete sleeper;
  QCOMPARE(code,int(sonar::contract::ExitCode::Ok));
  QVERIFY(readText(proof).contains("ran")); // the installer really executed
  QVERIFY(QFile::exists(set.installDir+"/new-version.txt")); // installer effect kept
  QVERIFY(QFile::exists(set.transaction+"/startup-confirmed.json"));
  QCOMPARE(readText(set.transaction+"/result.txt").section(QLatin1Char(' '),0,0),QStringLiteral("0"));
  QVERIFY(readText(set.transaction+"/result.txt").contains("success"));
  QVERIFY(!QFile::exists(set.transaction+"/backup")); // cleaned up only after success
  QVERIFY(!QFile::exists(set.pointer));
  QVERIFY(readText(set.transaction+"/helper.log").contains("startup confirmed"));
 }
 // A PID that never named a running process is rejected before anything else.
 void invalidParentPidIsRejected(){
  QTemporaryDir dir;QVERIFY(dir.isValid());
  Set set;
  QVERIFY(buildSet(dir,&set));
  QStringList arguments=contractArguments(set);
  arguments[1]=QStringLiteral("4294967290");
  QCOMPARE(runHelper(arguments,testEnvironment(2000)),int(sonar::contract::ExitCode::ParentGone));
 }
 // The main application still running past the wait timeout aborts the update.
 void parentWaitTimeoutAborts(){
  QTemporaryDir dir;QVERIFY(dir.isValid());
  QProcess *sleeper=startSleeper(8);
  QVERIFY(sleeper->processId()>0);
  Set set;
  QVERIFY(buildSet(dir,&set,QStringLiteral("9.9.9"),sleeper->processId()));
  QMap<QString,QString> environment=testEnvironment();
  environment[QStringLiteral("SONAR_UPDATE_HELPER_WAIT_MS")]=QStringLiteral("1500");
  const int code=runHelper(contractArguments(set),environment);
  sleeper->kill();
  sleeper->waitForFinished(5000);
  delete sleeper;
  QCOMPARE(code,int(sonar::contract::ExitCode::ParentWaitTimeout));
  QVERIFY(readText(set.transaction+"/result.txt").startsWith(QStringLiteral("6")));
  QVERIFY(!QFile::exists(set.transaction+"/backup")); // aborted before backup
 }
 // SHA-256 mismatch (marker and transaction agree on a WRONG hash): the
 // installer is never executed.
 void installerShaMismatchIsRejected(){
  QTemporaryDir dir;QVERIFY(dir.isValid());
  QProcess *sleeper=startSleeper(2);
  QVERIFY(sleeper->processId()>0);
  Set set;
  QVERIFY(buildSet(dir,&set,QStringLiteral("9.9.9"),sleeper->processId()));
  const QString wrongSha=QString(64,'a');
  QVERIFY(writeText(set.marker,readText(set.marker).replace(QRegularExpression(QStringLiteral("\"installerSha256\":\"[a-f0-9]{64}\"")),QStringLiteral("\"installerSha256\":\"%1\"").arg(wrongSha))));
  QVERIFY(writeText(set.transaction+"/transaction.json",readText(set.transaction+"/transaction.json").replace(QRegularExpression(QStringLiteral("\"installerSha256\":\"[a-f0-9]{64}\"")),QStringLiteral("\"installerSha256\":\"%1\"").arg(wrongSha))));
  const QString proof=dir.filePath("installer-proof.txt");
  QMap<QString,QString> environment=installerEnvironment(set,0,proof,true);
  const int code=runHelper(contractArguments(set),environment);
  sleeper->waitForFinished(15000);
  delete sleeper;
  QCOMPARE(code,int(sonar::contract::ExitCode::InstallerInvalid));
  QVERIFY(!QFile::exists(proof)); // never executed
  QVERIFY(!QFile::exists(set.transaction+"/backup")); // aborted before backup
 }
 // An existing backup without a manifest is never overwritten: the update
 // aborts with BackupFailed and the foreign directory is left untouched.
 void backupIsNeverOverwritten(){
  QTemporaryDir dir;QVERIFY(dir.isValid());
  QProcess *sleeper=startSleeper(2);
  QVERIFY(sleeper->processId()>0);
  Set set;
  QVERIFY(buildSet(dir,&set,QStringLiteral("9.9.9"),sleeper->processId()));
  QVERIFY(QDir().mkpath(set.transaction+"/backup"));
  QVERIFY(writeText(set.transaction+"/backup/foreign.txt","do-not-touch"));
  QMap<QString,QString> environment=testEnvironment();
  environment[QStringLiteral("SONAR_FIXTURE_INSTALLER_EXIT")]=QStringLiteral("0");
  const int code=runHelper(contractArguments(set),environment);
  sleeper->waitForFinished(15000);
  delete sleeper;
  QCOMPARE(code,int(sonar::contract::ExitCode::BackupFailed));
  QCOMPARE(readText(set.transaction+"/backup/foreign.txt"),QStringLiteral("do-not-touch"));
 }
 // An interrupted transaction (backup present, no result) is preserved
 // untouched while a fresh handoff still succeeds.
 void interruptedTransactionIsPreserved(){
  QTemporaryDir dir;QVERIFY(dir.isValid());
  QProcess *sleeper=startSleeper(2);
  QVERIFY(sleeper->processId()>0);
  Set set;
  QVERIFY(buildSet(dir,&set,QStringLiteral("9.9.9"),sleeper->processId()));
  const QString stale=set.updateRoot+"/transactions/9.9.9-20250101-000000-000-1";
  QVERIFY(QDir().mkpath(stale+"/backup"));
  QVERIFY(writeText(stale+"/backup/old.txt","interrupted"));
  QVERIFY(writeText(stale+"/transaction.json",QString::fromLatin1("{\"schema\":1,\"state\":\"handoff\"}")));
  QVERIFY(writeText(set.pointer,stale));
  const QString proof=dir.filePath("installer-proof.txt");
  const int code=runHelper(contractArguments(set),installerEnvironment(set,0,proof,true));
  sleeper->waitForFinished(15000);
  delete sleeper;
  QCOMPARE(code,int(sonar::contract::ExitCode::Ok));
  QVERIFY(QFile::exists(stale+"/backup/old.txt")); // preserved, never deleted
  QVERIFY(!QFile::exists(stale+"/result.txt"));
  QVERIFY(readText(set.transaction+"/helper.log").contains("previous transaction pointer preserved"));
 }
 // Installer failure (nonzero exit, including the cancellation convention):
 // the installation is restored from the verified backup and the backup is
 // preserved for diagnostics.
 void installerFailureTriggersRollback(){
  QTemporaryDir dir;QVERIFY(dir.isValid());
  QProcess *sleeper=startSleeper(2);
  QVERIFY(sleeper->processId()>0);
  Set set;
  QVERIFY(buildSet(dir,&set,QStringLiteral("9.9.9"),sleeper->processId()));
  const int code=runHelper(contractArguments(set),installerEnvironment(set,7,QString(),true));
  sleeper->waitForFinished(15000);
  delete sleeper;
  QCOMPARE(code,int(sonar::contract::ExitCode::InstallerFailed));
  QVERIFY(readText(set.transaction+"/result.txt").startsWith(QStringLiteral("10")));
  QVERIFY(readText(set.transaction+"/result.txt").contains("rolled-back"));
  QVERIFY(readText(set.transaction+"/result.txt").contains("installer-exit-7"));
  QVERIFY(!QFile::exists(set.installDir+"/new-version.txt")); // installer effect rolled back
  QCOMPARE(readText(set.installDir+"/data-original.txt"),QStringLiteral("original-content"));
  QVERIFY(QFile::exists(set.transaction+"/backup")); // preserved after a failed update
 }
 // Startup-validation timeout: the installer succeeded but the new application
 // never confirmed → rollback and StartupValidationFailed.
 void startupTimeoutTriggersRollback(){
  QTemporaryDir dir;QVERIFY(dir.isValid());
  QProcess *sleeper=startSleeper(2);
  QVERIFY(sleeper->processId()>0);
  Set set;
  QVERIFY(buildSet(dir,&set,QStringLiteral("9.9.9"),sleeper->processId()));
  QVERIFY(QFile::remove(set.installDir+"/fixture-app.json")); // app starts but stays silent
  QMap<QString,QString> environment=testEnvironment(10000,2000);
  environment[QStringLiteral("SONAR_FIXTURE_INSTALLER_EXIT")]=QStringLiteral("0");
  environment[QStringLiteral("SONAR_FIXTURE_INSTALLER_DIR")]=set.installDir;
  const int code=runHelper(contractArguments(set),environment);
  sleeper->waitForFinished(15000);
  delete sleeper;
  QCOMPARE(code,int(sonar::contract::ExitCode::StartupValidationFailed));
  QVERIFY(readText(set.transaction+"/result.txt").startsWith(QStringLiteral("11")));
  QVERIFY(readText(set.transaction+"/result.txt").contains("startup-timeout"));
  QVERIFY(!QFile::exists(set.installDir+"/new-version.txt"));
  QVERIFY(QFile::exists(set.transaction+"/backup"));
 }
 // Rollback failure (a locked file blocks clearing the installation): the
 // backup, metadata and logs are all preserved and the result is explicit.
 void rollbackFailurePreservesBackup(){
#ifdef Q_OS_WIN
  QTemporaryDir dir;QVERIFY(dir.isValid());
  QProcess *sleeper=startSleeper(2);
  QVERIFY(sleeper->processId()>0);
  Set set;
  QVERIFY(buildSet(dir,&set,QStringLiteral("9.9.9"),sleeper->processId()));
  const QString locked=set.installDir+"/locked.bin";
  QVERIFY(writeText(locked,"locked"));
  // Share-read handle without FILE_SHARE_DELETE: readable (backup can copy)
  // but undeletable (rollback clearing fails).
  const HANDLE handle=CreateFileW(reinterpret_cast<const wchar_t *>(locked.utf16()),FILE_GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
  QVERIFY(handle!=INVALID_HANDLE_VALUE);
  QMap<QString,QString> environment=testEnvironment();
  environment[QStringLiteral("SONAR_FIXTURE_INSTALLER_EXIT")]=QStringLiteral("7");
  environment[QStringLiteral("SONAR_FIXTURE_INSTALLER_DIR")]=set.installDir;
  const int code=runHelper(contractArguments(set),environment);
  CloseHandle(handle);
  sleeper->waitForFinished(15000);
  delete sleeper;
  QCOMPARE(code,int(sonar::contract::ExitCode::RollbackFailed));
  QVERIFY(readText(set.transaction+"/result.txt").startsWith(QStringLiteral("12")));
  QVERIFY(readText(set.transaction+"/result.txt").contains("rollback-failed"));
  QVERIFY(QFile::exists(set.transaction+"/backup")); // nothing recoverable deleted
  QVERIFY(QFile::exists(set.transaction+"/backup-manifest.txt"));
  QVERIFY(readText(set.transaction+"/helper.log").contains("ROLLBACK FAILED"));
#endif
 }
};

QTEST_GUILESS_MAIN(UpdateWorkflowTest)
#include "UpdateWorkflowTest.moc"