#pragma once
#include <QString>
#include <QVariantList>

namespace PlaylistFile {
struct Result {QVariantList tracks;QString error;int skipped=0;};
Result read(const QString &path);
bool write(const QString &path,const QVariantList &tracks,QString *error);
}
