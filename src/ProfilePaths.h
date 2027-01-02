#pragma once
#include <QStandardPaths>
#include <QDir>
// Optional isolated profile for validation; unset preserves all existing locations.
inline QString sonarPath(QStandardPaths::StandardLocation location) {
 const QString profile=qEnvironmentVariable("SONAR_MODERN_PROFILE_DIR");
 if(profile.isEmpty())return QStandardPaths::writableLocation(location);
 const QString root=QDir(profile).absolutePath();
 switch(location){
 case QStandardPaths::AppDataLocation:return root+"/data";
 case QStandardPaths::AppLocalDataLocation:return root+"/local";
 case QStandardPaths::CacheLocation:return root+"/cache";
 case QStandardPaths::RuntimeLocation:return root+"/runtime";
 default:return QStandardPaths::writableLocation(location);
 }
}
