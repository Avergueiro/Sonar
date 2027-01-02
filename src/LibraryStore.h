#pragma once
#include <QThread>
#include <QMutex>
#include <QWaitCondition>
#include <QVariantList>
#include <QVariantMap>

// The SQLite connection and all serialization live exclusively on this thread.
class LibraryStore final : public QThread {
 Q_OBJECT
public:
 explicit LibraryStore(QString path,QObject *parent=nullptr);
 ~LibraryStore() override;
 void save(QVariantList tracks,QStringList roots,quint64 revision,QVariantMap playlists);
 void finish();
signals:
 void loaded(QVariantList tracks,QStringList roots,QVariantMap playlists);
 void saved(quint64 revision);
 void failed(QString message,bool fatal);
protected:
 void run() override;
private:
 QString m_path;
 QMutex m_mutex;
 QWaitCondition m_wake;
 QVariantList m_tracks;
 QVariantMap m_playlists;
 QStringList m_roots;
 quint64 m_revision=0;
 bool m_dirty=false,m_stop=false;
};
