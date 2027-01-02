#pragma once
#include <QObject>
#include <QPointer>
#include <QWindow>
#include <QQmlApplicationEngine>
#include <QTemporaryFile>
#include "AudioEngine.h"
#include <memory>

// Independent from the music queue, equalizer and listening history.
class StartupIntro : public QObject {
 Q_OBJECT
public:
 explicit StartupIntro(QObject *parent=nullptr):QObject(parent){}
 void start(QWindow *player,bool reducedMotion,double volume);
public slots:
 void finish();
private:
 QPointer<QWindow> m_player;
 std::unique_ptr<QQmlApplicationEngine> m_engine;
 QTemporaryFile m_soundFile;
 std::unique_ptr<AudioEngine> m_sound;
 bool m_finished=false;
};
