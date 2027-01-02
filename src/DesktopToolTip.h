#pragma once
#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QTimer>
#include <QtQml/qqml.h>
// One shared native tooltip owns presentation, outside every shaped QQuickWindow.
class DesktopToolTip final:public QObject {
 Q_OBJECT
 Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)
 Q_PROPERTY(bool visible READ visible WRITE setVisible NOTIFY visibleChanged)
 Q_PROPERTY(int delay MEMBER m_delay NOTIFY delayChanged)
 Q_PROPERTY(int timeout MEMBER m_timeout NOTIFY timeoutChanged)
public:
 explicit DesktopToolTip(QObject *parent=nullptr);
 ~DesktopToolTip() override;
 static DesktopToolTip *qmlAttachedProperties(QObject *object){return new DesktopToolTip(object);}
 QString text() const{return m_text;}
 bool visible() const{return m_visible;}
 void setText(const QString &text);
 void setVisible(bool visible);
signals:
 void textChanged();void visibleChanged();void delayChanged();void timeoutChanged();
protected:
 bool eventFilter(QObject *,QEvent *) override;
private:
 void show();void hide();
 QString m_text;bool m_visible=false;int m_delay=450,m_timeout=8000;
 QTimer m_timer;QPointer<QQuickItem> m_item;
 static QPointer<DesktopToolTip> s_owner;
};
QML_DECLARE_TYPEINFO(DesktopToolTip,QML_HAS_ATTACHED_PROPERTIES)
