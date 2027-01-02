#include "StartupIntro.h"
#include <QFile>
#include <QScreen>
#include <QTimer>
#include <algorithm>
void StartupIntro::start(QWindow *player,bool reducedMotion,double volume){
 m_player=player;
 m_engine=std::make_unique<QQmlApplicationEngine>();
 m_engine->setInitialProperties({{"reducedMotion",reducedMotion},{"goldTheme",player->property("goldTheme").toBool()}});
 m_engine->load(QUrl("qrc:/qml/StartupIntro.qml"));
 if(m_engine->rootObjects().isEmpty()){finish();return;}
 auto *splash=qobject_cast<QWindow*>(m_engine->rootObjects().first());
 if(!splash){finish();return;}
 if(player->screen())splash->setScreen(player->screen());
 const auto area=splash->screen()->availableGeometry();
 splash->setPosition(area.center()-QPoint(splash->width()/2,splash->height()/2));
 connect(splash,SIGNAL(finished()),this,SLOT(finish()),Qt::QueuedConnection);
 splash->show();
 // Local ping follows the player's volume; missing devices never delay the reveal.
 QTimer::singleShot(100,this,[this,volume]{
  if(m_finished||volume<=0)return;
  QFile resource(":/assets/sonar-startup.wav");
  if(!resource.open(QIODevice::ReadOnly)||!m_soundFile.open())return;
  const auto bytes=resource.readAll();if(m_soundFile.write(bytes)!=bytes.size()||!m_soundFile.flush())return;
  m_sound=std::make_unique<AudioEngine>();m_sound->setVolume(std::clamp(volume,0.0,1.0)*0.9);
  m_soundFile.close(); // Allow the decoder to reopen the file on Windows.
  m_sound->load(QUrl::fromLocalFile(m_soundFile.fileName()));
 });
 // Also recover if a platform cannot run the QML animation.
 QTimer::singleShot(2500,this,&StartupIntro::finish);
}
void StartupIntro::finish(){
 if(m_finished)return;m_finished=true;
 if(m_player){m_player->show();m_player->raise();m_player->requestActivate();}
 if(m_engine)for(auto *root:m_engine->rootObjects())if(auto *window=qobject_cast<QWindow*>(root))window->hide();
 m_sound.reset();m_engine.reset();
}
