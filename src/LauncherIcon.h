#pragma once
#include <QString>
#include <QImage>
#include <QByteArray>
namespace LauncherIcon {
// Owns only SonarModern.desktop and its content-addressed icon files under root.
QString update(const QString &root,const QByteArray &desktopTemplate,const QImage &icon);
}
