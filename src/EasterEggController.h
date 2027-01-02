#pragma once
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QElapsedTimer>
#include <QTimer>
class EasterEggController:public QObject {
 Q_OBJECT
 Q_PROPERTY(QQuickWindow* window READ window WRITE setWindow)
 Q_PROPERTY(bool enabled READ enabled WRITE setEnabled)
public:
 explicit EasterEggController(QObject *parent=nullptr);
 ~EasterEggController() override;
 QQuickWindow *window()const{return m_window;}
 void setWindow(QQuickWindow *window){m_window=window;}
 bool enabled()const{return m_enabled;}
 void setEnabled(bool enabled){m_enabled=enabled;if(!enabled)reset(false);}
signals:void found();void fallbackSeek(int seconds);
protected:bool eventFilter(QObject *object,QEvent *event) override;
private:
 void reset(bool replay);
 bool editable()const;
 QPointer<QQuickWindow> m_window;
 QTimer m_timeout,m_cooldown;
 bool m_enabled=true;
 int m_index=0,m_seek=0;
};
