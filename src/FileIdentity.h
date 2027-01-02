#pragma once
#include <QString>
#include <QFile>
#ifdef Q_OS_WIN
#include <QDir>
#include <windows.h>
#else
#include <sys/stat.h>
#endif
inline QString nativeFileIdentity(const QString &path) {
#ifdef Q_OS_WIN
 QString native=QDir::toNativeSeparators(QDir(path).absolutePath());
 if(!native.startsWith(QStringLiteral("\\\\?\\"))) {
  if(native.startsWith(QStringLiteral("\\\\"))) native=QStringLiteral("\\\\?\\UNC\\")+native.mid(2);
  else native=QStringLiteral("\\\\?\\")+native;
 }
 HANDLE h=CreateFileW(reinterpret_cast<LPCWSTR>(native.utf16()),FILE_READ_ATTRIBUTES,
  FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,nullptr);
 if(h==INVALID_HANDLE_VALUE)return {};
 BY_HANDLE_FILE_INFORMATION info{};const bool ok=GetFileInformationByHandle(h,&info);CloseHandle(h);
 if(!ok)return {};
 return QStringLiteral("win:%1:%2:%3").arg(info.dwVolumeSerialNumber).arg(info.nFileIndexHigh).arg(info.nFileIndexLow);
#else
 struct stat st{};if(::stat(QFile::encodeName(path).constData(),&st)!=0)return {};
 return QString::number(qulonglong(st.st_dev))+":"+QString::number(qulonglong(st.st_ino));
#endif
}
