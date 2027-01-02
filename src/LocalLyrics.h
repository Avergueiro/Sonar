#pragma once
#include <QObject>
#include <QThread>
#include <QMutex>
#include <QWaitCondition>
#include <QUrl>
#include <QVariantList>
#include <QTimer>
#include "OnlineLyrics.h"

namespace LyricsFile {
QVariantMap parse(const QByteArray &bytes,bool synchronized);
QVariantMap read(const QUrl &source);
}

class LyricsReader final : public QThread {
 Q_OBJECT
public:
 explicit LyricsReader(QObject *parent=nullptr):QThread(parent){}
 ~LyricsReader() override;
 void request(const QUrl &source,quint64 generation);
signals:
 void completed(quint64 generation,QVariantMap result);
protected:
 void run() override;
private:
 QMutex m_mutex;
 QWaitCondition m_wake;
 QUrl m_source;
 quint64 m_generation=0;
 bool m_pending=false,m_stop=false;
};

class LocalLyrics : public QObject {
 Q_OBJECT
 Q_PROPERTY(QVariantMap metadata READ metadata WRITE setMetadata NOTIFY metadataChanged)
 Q_PROPERTY(bool onlineEnabled READ onlineEnabled WRITE setOnlineEnabled NOTIFY onlineEnabledChanged)
 Q_PROPERTY(QString sourceMode READ sourceMode WRITE setSourceMode NOTIFY sourceModeChanged)
 Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged)
 Q_PROPERTY(double position READ position WRITE setPosition NOTIFY positionChanged)
 Q_PROPERTY(QVariantList lines READ lines NOTIFY changed)
 Q_PROPERTY(QString status READ status NOTIFY changed)
 Q_PROPERTY(QString message READ message NOTIFY changed)
 Q_PROPERTY(QString fileName READ fileName NOTIFY changed)
 Q_PROPERTY(bool synchronized READ synchronized NOTIFY changed)
 Q_PROPERTY(int activeIndex READ activeIndex NOTIFY activeIndexChanged)
public:
 explicit LocalLyrics(QObject *parent=nullptr,const QUrl &service=QUrl("https://lrclib.net/api/"),const QString &cacheDirectory={});
 QVariantMap metadata() const {return m_metadata;}
 bool onlineEnabled() const {return m_onlineEnabled;}
 void setMetadata(const QVariantMap &metadata);
 void setOnlineEnabled(bool enabled);
 QString sourceMode() const {return m_sourceMode;}
 void setSourceMode(const QString &mode);
 QUrl source() const {return m_source;}
 double position() const {return m_position;}
 QVariantList lines() const {return m_lines;}
 QString status() const {return m_status;}
 QString message() const {return m_message;}
 QString fileName() const {return m_fileName;}
 bool synchronized() const {return m_synchronized;}
 int activeIndex() const {return m_active;}
 void setSource(const QUrl &source);
 void setPosition(double position);
 Q_INVOKABLE void reload();
signals:
 void changed();
 void metadataChanged();
 void onlineEnabledChanged();
 void sourceModeChanged();
 void sourceChanged();
 void positionChanged();
 void activeIndexChanged();
private:
 void updateActive();
 void apply(const QVariantMap &result);
 void scheduleOnline();
 OnlineLyrics m_online;
 QTimer m_onlineDelay;
 QVariantMap m_metadata,m_localResult;
 bool m_onlineEnabled=false,m_bypassCache=false;
 QString m_sourceMode="local";
 LyricsReader m_reader;
 quint64 m_generation=0;
 QUrl m_source;
 double m_position=0;
 QVariantList m_lines;
 QList<qint64> m_times;
 QString m_status="empty",m_message,m_fileName;
 bool m_synchronized=false;
 int m_active=-1;
};
