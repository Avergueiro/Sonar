#pragma once
#include <QString>
#include <QFile>
#include <string>
class TagLibPath {
public:
 explicit TagLibPath(const QString &path)
#ifdef Q_OS_WIN
 : m_path(path.toStdWString()) {}
 const wchar_t *data() const { return m_path.c_str(); }
private:
 std::wstring m_path;
#else
 : m_path(QFile::encodeName(path)) {}
 const char *data() const { return m_path.constData(); }
private:
 QByteArray m_path;
#endif
};
