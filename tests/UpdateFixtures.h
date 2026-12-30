#pragma once
// Shared F5 test fixtures for the update suites (UpdateHandoffTest and
// UpdateWorkflowTest). Builds a fully self-consistent, isolated fixture set
// inside a QTemporaryDir:
//   <dir>/cache/updates/<version>/sonar-setup-<version>.exe  installer (a copy
//       of update-fixture.exe in INSTALLER mode)
//   <dir>/install/sonar-modern.exe + data-original.txt + fixture-app.json
//       installation tree (the exe copy runs in APPLICATION mode)
//   <dir>/update/sonar-startup-marker.json                   marker (real SHA)
//   <dir>/update/transactions/<id>/transaction.json          transaction
// Every path/metadata combination validates against the F5 helper contract;
// individual tests override one field to provoke one rejection. The real
// installation directory and user profile are never touched.
#include <QtTest>
#include <QCoreApplication>
#include <QProcess>
#include <QProcessEnvironment>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QCryptographicHash>
#include "UpdateContract.h"
namespace updateFixture {
inline QString fixtureExe(){return QCoreApplication::applicationDirPath()+QStringLiteral("/update-fixture.exe");}
inline QString helperExe(){return QCoreApplication::applicationDirPath()+QStringLiteral("/sonar-update-helper.exe");}
struct Set{
 QString cacheRoot;   // <dir>/cache
 QString updateRoot;  // <dir>/update (marker directory)
 QString installDir;  // <dir>/install
 QString version;
 QString installer;   // <cacheRoot>/updates/<version>/sonar-setup-<version>.exe
 QString marker;      // <updateRoot>/sonar-startup-marker.json
 QString transaction; // <updateRoot>/transactions/<id>
 QString pointer;     // <updateRoot>/active-transaction.txt
 qint64 parentPid=0;
};
inline bool writeText(const QString &path,const QString &text){
 QFile file(path);
 if(!file.open(QIODevice::WriteOnly))return false;
 const qint64 written=file.write(text.toUtf8());
 file.close();
 return written>=0;
}
// Builds the complete fixture set. parentPid defaults to the test process;
// flows that must get past the parent-wait phase pass a short-lived child
// (startSleeper) instead. The marker/transaction SHA-256 is the REAL hash of
// the copied installer fixture, so the happy path verifies end to end.
inline bool buildSet(QTemporaryDir &dir,Set *set,const QString &version=QStringLiteral("9.9.9"),qint64 parentPid=0){
 if(parentPid==0)parentPid=QCoreApplication::applicationPid();
 Set s;
 s.version=version;
 s.parentPid=parentPid;
 s.cacheRoot=dir.filePath(QStringLiteral("cache"));
 s.updateRoot=dir.filePath(QStringLiteral("update"));
 s.installDir=dir.filePath(QStringLiteral("install"));
 if(!QDir().mkpath(s.cacheRoot+"/updates/"+version))return false;
 if(!QDir().mkpath(s.updateRoot))return false;
 if(!QDir().mkpath(s.installDir))return false;
 s.installer=s.cacheRoot+"/updates/"+version+"/sonar-setup-"+version+".exe";
 if(!QFile::copy(fixtureExe(),s.installer))return false;
 if(!QFile::copy(fixtureExe(),s.installDir+"/sonar-modern.exe"))return false;
 if(!writeText(s.installDir+"/data-original.txt",QStringLiteral("original-content")))return false;
 QFile installerFile(s.installer);
 if(!installerFile.open(QIODevice::ReadOnly))return false;
 const QString sha=QString::fromLatin1(QCryptographicHash::hash(installerFile.readAll(),QCryptographicHash::Sha256).toHex());
 installerFile.close();
 s.marker=s.updateRoot+"/sonar-startup-marker.json";
 const QString pidText=QString::number(parentPid);
 if(!writeText(s.marker,QString::fromLatin1("{\"schema\":1,\"expectedVersion\":\"%1\",\"timestampUtc\":\"2026-01-02T03:04:05.678Z\",\"parentPid\":%2,\"installerSha256\":\"%3\"}").arg(version).arg(pidText).arg(sha)))return false;
 const QString transactionId=version+"-20260102-030405-678-"+pidText;
 s.transaction=s.updateRoot+"/transactions/"+transactionId;
 if(!QDir().mkpath(s.transaction))return false;
 if(!writeText(s.transaction+"/transaction.json",QString::fromLatin1("{\"schema\":1,\"transactionId\":\"%1\",\"expectedVersion\":\"%2\",\"parentPid\":%3,\"installerSha256\":\"%4\",\"installerPath\":\"%5\",\"installDir\":\"%6\",\"cacheRoot\":\"%7\",\"markerPath\":\"%8\",\"stateUtc\":\"2026-01-02T03:04:05.678Z\",\"state\":\"handoff\"}").arg(transactionId,version,pidText,sha,s.installer,s.installDir,s.cacheRoot,s.marker)))return false;
 // APPLICATION-mode configuration: the fixture copied as sonar-modern.exe
 // confirms startup into the transaction directory (helper polls it).
 if(!writeText(s.installDir+"/fixture-app.json",QString::fromLatin1("{\"confirmPath\":\"%1\",\"version\":\"%2\"}").arg(s.transaction+"/startup-confirmed.json").arg(version)))return false;
 s.pointer=s.updateRoot+"/active-transaction.txt";
 *set=s;
 return true;
}
// Flat F5 contract argument list for a fixture set.
inline QStringList contractArguments(const Set &set){
 return{
  QString::fromLatin1(sonar::contract::kParentPid),QString::number(set.parentPid),
  QString::fromLatin1(sonar::contract::kInstaller),set.installer,
  QString::fromLatin1(sonar::contract::kVersion),set.version,
  QString::fromLatin1(sonar::contract::kMarker),set.marker,
  QString::fromLatin1(sonar::contract::kTransaction),set.transaction,
  QString::fromLatin1(sonar::contract::kCacheRoot),set.cacheRoot,
  QString::fromLatin1(sonar::contract::kInstallDir),set.installDir,
 };
}
// Short-lived child process used as --parent-pid when the flow must get past
// the parent-wait phase (the test process itself never exits). Caller deletes.
inline QProcess *startSleeper(int seconds){
 auto *process=new QProcess;
 process->start("cmd.exe",{QStringLiteral("/c"),QStringLiteral("ping"),QStringLiteral("-n"),QString::number(seconds+1),QStringLiteral("127.0.0.1"),QStringLiteral(">nul")});
 process->waitForStarted(5000);
 return process;
}
// Runs the helper with an overridden environment (test/CI knobs and fixture
// installer behaviour ride on the helper's environment and are inherited by
// the installer process it creates).
inline int runHelper(const QStringList &arguments,const QMap<QString,QString> &environment={},int timeoutMs=120000){
 QProcess process;
 QProcessEnvironment env=QProcessEnvironment::systemEnvironment();
 for(auto it=environment.constBegin();it!=environment.constEnd();++it)env.insert(it.key(),it.value());
 process.setProcessEnvironment(env);
 process.start(helperExe(),arguments);
 if(!process.waitForStarted(5000))return -1;
 if(!process.waitForFinished(timeoutMs))return -2;
 return process.exitCode();
}
// Standard non-elevating test environment: the knobs can only remove
// privileges or shorten waits — they never grant anything (helper header).
inline QMap<QString,QString> testEnvironment(int waitMs=10000,int startupMs=6000){
 return{
  {QStringLiteral("SONAR_UPDATE_HELPER_NO_ELEVATE"),QStringLiteral("1")},
  {QStringLiteral("SONAR_UPDATE_HELPER_WAIT_MS"),QString::number(waitMs)},
  {QStringLiteral("SONAR_UPDATE_HELPER_STARTUP_MS"),QString::number(startupMs)},
 };
}
}