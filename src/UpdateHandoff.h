#pragma once
// F4 — application-side update handoff (Windows).
// Locates and validates the native sonar-update-helper.exe next to the
// application, writes the startup marker, and spawns the helper through
// QProcess::startDetached (CreateProcessW on Windows — never a shell).
// onShutdown is invoked ONLY after the helper process was created; callers
// wire it to the ~1s graceful quit in UpdateService::install(). A process
// creation failure leaves the player running and the guard unconsumed.
// Contract/marker schema: src/UpdateContract.h.
#include <QString>
#include <functional>
struct StartupMarkerData {
 int schema=0;
 QString expectedVersion,timestampUtc,installerSha256;
 qint64 parentPid=0;
};
class UpdateHandoff {
public:
 // Installed helper location: next to the running application executable.
 static QString helperPath();
 // Marker location under sonarPath(AppLocalDataLocation)+"/update".
 static QString markerDirectory();
 static QString markerFilePath();
 static bool writeMarker(const QString &expectedVersion,const QString &installerSha256,QString *error);
 static bool readMarker(StartupMarkerData *marker,QString *error);
 static bool validateMarker(const StartupMarkerData &marker,const QString &expectedVersion,qint64 parentPid,QString *error);
 // Full handoff: guard -> helper validation -> installer/version validation
 // -> marker write+readback -> transaction creation -> detached spawn.
 // Returns true only when the helper process was created; onShutdown runs
 // only then.
 static bool start(const QString &installerPath,const QString &expectedVersion,const QString &installerSha256,const std::function<void()> &onShutdown,QString *error);
 static bool handoffStarted();
 // F5 transaction/startup-validation paths (all under the update root).
 static QString transactionsDirectory();
 static QString activePointerPath();
 // F5 startup validation: when an active update transaction expects exactly
 // this application version, confirms the startup by writing
 // startup-confirmed.json inside the transaction directory (atomic QSaveFile).
 // Returns true only when the confirmation was written; silently false when no
 // transaction is pending or the version does not match. Never touches user
 // data and never fails the application startup.
 static bool confirmStartupIfPending(QString *error);
 // Test seams (never called by production code).
 static void setHelperPathOverride(QString path);
 static void resetHandoffGuard();
};