#pragma once
#include <QThread>
#include <QMutex>
#include <QWaitCondition>
#include <QQueue>
#include <QUrl>
#include <QVariantList>
#include <QSet>

// A bounded-concurrency reader: one file at a time, batch notifications to avoid
// re-sorting thousands of visible rows once for every individual tag.
class MetadataReader final : public QThread {
 Q_OBJECT
public:
 explicit MetadataReader(QObject *parent=nullptr):QThread(parent){}
 ~MetadataReader() override;
 void prioritize(const QList<QUrl> &files);
 void setPaused(bool paused);
 void enqueue(const QList<QUrl> &files);
signals:
 void batchReady(QVariantList batch);
protected:
 void run() override;
private:
 QMutex m_mutex;
 QWaitCondition m_available;
 QQueue<QUrl> m_files;
 QSet<QUrl> m_urgent;
 bool m_paused=false;
};
