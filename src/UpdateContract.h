#pragma once
// F5 — Sonar Windows update handoff contract.
// Shared, Qt-free header between the native helper (sonar-update-helper.exe)
// and the application-side UpdateHandoff module. It documents and pins:
//  - the helper command-line contract,
//  - the helper exit codes (the only result channel: the helper is a WIN32
//    GUI-subsystem executable with no reliable stdout),
//  - the startup-marker / transaction / confirmation file schemas.
// Locations (application side, all under sonarPath(AppLocalDataLocation)):
//   update/sonar-startup-marker.json        marker written at handoff
//   update/active-transaction.txt           pointer to the live transaction
//   update/transactions/<id>/               per-update transaction directory
// SONAR_MODERN_PROFILE_DIR redirects every location (ProfilePaths.h).
namespace sonar::contract {
// Schema version shared by marker, transaction.json and startup-confirmed.json.
inline constexpr int kSchema=1;
inline constexpr const char *kMarkerFileName="sonar-startup-marker.json";
inline constexpr const char *kTransactionDirName="transactions";
inline constexpr const char *kTransactionFileName="transaction.json";
inline constexpr const char *kActivePointerFileName="active-transaction.txt";
inline constexpr const char *kStartupConfirmedFileName="startup-confirmed.json";
inline constexpr const char *kResultFileName="result.txt";
inline constexpr const char *kHelperLogFileName="helper.log";
// Transaction state files written by the helper (presence = phase reached):
//   parent-exited     the main application exited (written before elevation)
//   backup-verified   the installation backup passed manifest verification
//   installer-exit    the installer finished (content: its exit code)
//   app-launched      the new application was launched for startup validation
// result.txt content: "<exit-code> <detail>" — the elevated inner helper
// communicates its final code to the waiting outer helper through it.
inline constexpr const char *kStateParentExited="parent-exited";
inline constexpr const char *kStateBackupVerified="backup-verified";
inline constexpr const char *kStateInstallerExit="installer-exit";
inline constexpr const char *kStateAppLaunched="app-launched";
// Command-line keys. Every key takes exactly one value and is required;
// unknown, duplicated, missing, value-less or quote-containing values are
// usage errors (quotes would break the elevated self-relaunch command line).
inline constexpr const char *kParentPid="--parent-pid"; // PID of the main app (helper waits for its exit)
inline constexpr const char *kInstaller="--installer"; // verified installer under <cache-root>/updates/<version>/
inline constexpr const char *kVersion="--version"; // expected version of the new application, x.y.z
inline constexpr const char *kMarker="--marker"; // absolute path of the startup marker
inline constexpr const char *kTransaction="--transaction"; // transaction directory created at handoff
inline constexpr const char *kCacheRoot="--cache-root"; // app cache root; installer must live under <cache-root>/updates/<version>/
inline constexpr const char *kInstallDir="--install-dir"; // current installation directory (app applicationDirPath)
// Helper exit codes. Nonzero means the update was NOT completed successfully.
// Rollback outcomes: InstallerFailed/StartupValidationFailed with result.txt
// detail "rolled-back" (previous installation restored) or RollbackFailed
// (backup and metadata preserved for manual recovery).
enum ExitCode:unsigned{
 Ok=0, // update installed and startup validated; backup cleaned up
 InternalError=1, // unexpected internal failure
 Usage=2, // malformed command line
 ParentGone=3, // --parent-pid does not name a running process (and no parent-exited state)
 InstallerInvalid=4, // installer missing, outside the update cache, bad extension or SHA-256 mismatch
 MarkerInvalid=5, // marker missing/unusable or content mismatch
 ParentWaitTimeout=6, // the main application did not exit within the wait timeout
 TransactionInvalid=7, // transaction directory/metadata missing, mismatched or unsafe
 BackupFailed=8, // backup creation or verification failed; installer was NOT executed
 ElevationDenied=9, // the user declined the standard UAC prompt
 InstallerFailed=10, // the installer exited nonzero (including user cancellation)
 StartupValidationFailed=11, // the new version did not confirm startup in time
 RollbackFailed=12 // restoration from the backup failed; backup preserved
};
// Startup-marker JSON fields (flat, fixed schema):
//  schema          int             kSchema
//  expectedVersion string          x.y.z the new application must report
//  timestampUtc    string          ISO-8601 UTC, e.g. 2026-01-02T03:04:05.678Z
//  parentPid       int             PID of the handing-off application process
//  installerSha256 string          lowercase hex SHA-256 of the installer
// transaction.json adds (same schema constant):
//  transactionId   string          "<version>-<yyyyMMdd-HHmmss-zzz>-<pid>[-n]"
//  installerPath   string          absolute installer path (must equal --installer)
//  installDir      string          absolute installation directory (must equal --install-dir)
//  cacheRoot       string          absolute cache root (must equal --cache-root)
//  markerPath      string          absolute marker path (must equal --marker)
//  stateUtc        string          ISO-8601 UTC creation time
//  state           string          "handoff" at creation
// startup-confirmed.json (written by the new application at startup):
//  schema          int             kSchema
//  version         string          the running application version
//  timestampUtc    string          ISO-8601 UTC confirmation time
//  pid             int             PID of the confirming application process
}