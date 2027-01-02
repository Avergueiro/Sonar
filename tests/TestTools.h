#pragma once
#include <QString>
#include <QStandardPaths>
inline QString gstLaunchExecutable(){
#ifdef Q_OS_WIN
 return QStandardPaths::findExecutable(QStringLiteral("gst-launch-1.0.exe"));
#else
 return QStandardPaths::findExecutable(QStringLiteral("gst-launch-1.0"));
#endif
}
