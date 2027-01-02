#pragma once
#include <QObject>
#include <QVariantMap>
#include <QThread>
#include <QSemaphore>
#include <QElapsedTimer>
#include "AudioEngine.h"
class StatsDatabase;
class ListeningStats:public QObject {
 Q_OBJECT
 Q_PROPERTY(AudioEngine* audio READ audio WRITE setAudio)
 Q_PROPERTY(bool enabled READ enabled WRITE setEnabled)
 Q_PROPERTY(QString databasePath READ databasePath WRITE setDatabasePath)
 Q_PROPERTY(QString error READ error NOTIFY errorChanged)
public:
 explicit ListeningStats(QObject *parent=nullptr);
 ~ListeningStats() override;
 AudioEngine *audio()const{return m_audio;}
 void setAudio(AudioEngine *audio);
 bool enabled()const{return m_enabled;}
 void setEnabled(bool value){if(!value)finish();m_enabled=value;}
 QString databasePath()const{return m_path;}
 void setDatabasePath(const QString &value){if(!m_database)m_path=value;}
 QString error()const{return m_error;}
 Q_INVOKABLE void begin(const QVariantMap &track);
 Q_INVOKABLE void updateTrack(const QVariantMap &track);
 Q_INVOKABLE QVariantMap report(int days);
 Q_INVOKABLE int requestReport(int days,int limit);
 Q_INVOKABLE int requestExplore(const QVariantMap &rule,const QVariantList &candidates,int seed);
 void observe(qint64 monotonicMs,qint64 utcMs,double position,bool playing,double duration);
 void finish();
 Q_INVOKABLE void requestTrackSummary(int token,const QStringList &ids);
signals:
 void errorChanged();
 void reportReady(int request,const QVariantMap &summary);
 void exploreReady(int request,const QStringList &ids,bool available);
 void trackSummaryReady(int token,const QVariantMap &tracks,bool available);
private:
 void ensureStorage();bool flush();void endSegment();void fail(const QString &message);
 AudioEngine *m_audio=nullptr;bool m_enabled=false,m_valid=false,m_previousPlaying=false;
 QString m_path,m_error,m_session,m_segment;
 QThread m_storageThread;StatsDatabase *m_database=nullptr;QSemaphore m_storageCredits{256};
 QElapsedTimer m_clock;
 int m_reportRequest=0;
 QVariantMap m_track;
 qint64 m_lastMs=0,m_lastFlush=0,m_started=0,m_qualified=0,m_segmentStart=0,m_segmentEnd=0;
 double m_position=0,m_duration=0,m_listened=0,m_segmentSeconds=0;
};
