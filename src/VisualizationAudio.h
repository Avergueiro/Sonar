#pragma once
#include <QByteArray>
#include <QMutex>
#include <atomic>
struct VisualizationAudio {
 std::atomic_bool enabled{false};
 QMutex mutex;
 QByteArray pcm;
 quint64 revision=0;
 void clear(){QMutexLocker lock(&mutex);pcm.clear();++revision;}
};
