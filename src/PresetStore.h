#pragma once
#include <QStringList>
#include <QVariantMap>
#include <QVariantList>
namespace PresetStore {
struct Catalog {QStringList paths,names;};
QString userDirectory();
Catalog scan(const QString &builtins,const QString &imported);
QVariantMap importFiles(const QVariantList &urls,const QString &builtins,const QString &destination);
}
