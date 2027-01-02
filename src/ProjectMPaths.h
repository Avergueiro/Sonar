#pragma once
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
inline QString projectMPresetDirectory(){
 const QString override=qEnvironmentVariable("SONAR_PROJECTM_PRESET_DIR");if(!override.isEmpty())return override;
 const QString local=QCoreApplication::applicationDirPath()+"/data/projectM/presets";
 if(QDir(local).exists())return local;
#ifdef Q_OS_UNIX
 return QStringLiteral("/usr/share/projectM/presets");
#else
 return local;
#endif
}
inline QString projectMFontFile(){
 const QString override=qEnvironmentVariable("SONAR_PROJECTM_FONT_FILE");if(!override.isEmpty())return override;
 const QString local=QCoreApplication::applicationDirPath()+"/data/projectM/DejaVuSans.ttf";
 if(QFileInfo::exists(local))return local;
#ifdef Q_OS_UNIX
 return QStringLiteral("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf");
#else
 return local;
#endif
}
