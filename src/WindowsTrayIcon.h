#pragma once
#include <QtGlobal>
#ifdef Q_OS_WIN
#include <QIcon>
#include <QRect>
#include <QVariantMap>
#include <functional>
#include <memory>
class QMenu;
// Dedicated notification host, independent of the main window/virtual desktop lifecycle.
class WindowsTrayIcon final {
public:
 WindowsTrayIcon(QMenu *menu,std::function<void()> restore);
 ~WindowsTrayIcon();
 void setIcon(const QIcon &icon);
 bool show();
 void hide();
 bool ready() const;
 QVariantMap diagnostics() const;
private:
 struct State;
 std::unique_ptr<State> m_state;
};
#endif
