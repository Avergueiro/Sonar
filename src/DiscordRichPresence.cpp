#include "DiscordRichPresence.h"

#include <QJsonArray>
#include <QJsonObject>

#ifdef Q_OS_LINUX
#define DISCORDPP_IMPLEMENTATION
#include <discordpp.h>
#include <QPointer>
#endif

#ifdef Q_OS_WIN
#include "DiscordIpc.h"
#include <QDateTime>
#endif

namespace {
QString limitedText(const QString &value,int limit){
 const auto points=value.toUcs4();
 if(points.size()<=limit)return value;
 return QString::fromUcs4(reinterpret_cast<const char32_t*>(points.constData()),limit);
}
}

QString DiscordRichPresence::formatState(const QString &artist,bool playing){
 QString state=limitedText(artist.trimmed(),128);
 if(!playing)state=state.isEmpty()?QStringLiteral("Paused"):QStringLiteral("Paused · ")+state;
 return limitedText(state,128);
}

void DiscordRichPresence::setStatus(const QString &status,const QString &error){
 if(m_status==status&&m_errorMessage==error)return;
 m_status=status;m_errorMessage=error;emit statusChanged();
}

QJsonObject DiscordRichPresence::activityPayload(const QString &title,const QString &artist,const QString &album,
 bool playing,double elapsedSeconds,double durationSeconds,qint64 nowEpochMs,const QString &artworkUrl){
 QJsonObject activity;
 const QString cleanTitle=limitedText(title.trimmed(),128);
 if(cleanTitle.trimmed().size()<2)return activity; // Nothing meaningful to publish (parity with the Linux >=2 rule).
 activity.insert(QStringLiteral("details"),cleanTitle);
 const QString state=formatState(artist,playing);
 if(state.trimmed().size()>=2)activity.insert(QStringLiteral("state"),state);
 // Assets: album tooltip + optional artwork (Developer Portal asset key or public URL,
 // 1-300 chars per Discord). Local file paths are never sent: Discord cannot read them.
 QJsonObject assets;
 const QString albumText=limitedText(album.trimmed(),128);
 if(albumText.size()>=2)assets.insert(QStringLiteral("large_text"),albumText);
 const QString art=artworkUrl.trimmed();
 if(!art.isEmpty()&&art.size()<=300)assets.insert(QStringLiteral("large_image"),art);
 if(!assets.isEmpty())activity.insert(QStringLiteral("assets"),assets);
 // Timestamps: milliseconds since the Unix epoch (Discord SDK/IPC semantics).
 // Playing only — a paused presence omits them so the client-side timer does
 // not advance; on resume the caller passes the position and the timer
 // continues from the paused point. Only `start` is sent: with `end` the
 // Discord client renders a countdown toward the track end, while `start`
 // alone counts the elapsed time up (validated manually in Phase 3E).
 // `durationSeconds` is deliberately unused for now (kept for API parity).
 if(playing&&nowEpochMs>0){
  const qint64 elapsedMs=qRound64(qMax(0.0,elapsedSeconds)*1000.0);
  const qint64 start=nowEpochMs-elapsedMs;
  Q_UNUSED(durationSeconds);
  QJsonObject timestamps;
  timestamps.insert(QStringLiteral("start"),static_cast<double>(start));
  activity.insert(QStringLiteral("timestamps"),timestamps);
 }
 QJsonArray buttons;
 buttons.append(QJsonObject{
  {QStringLiteral("label"),QStringLiteral("Sonar Player")},
  {QStringLiteral("url"),QStringLiteral("https://sonar-music.pages.dev/")}
 });
 activity.insert(QStringLiteral("buttons"),QJsonValue(buttons));
 return activity;
}

#ifdef Q_OS_LINUX
DiscordRichPresence::DiscordRichPresence(QString applicationId,QObject *parent)
 :QObject(parent),m_applicationId(std::move(applicationId)){
 m_callbacksTimer.setInterval(50);
 connect(&m_callbacksTimer,&QTimer::timeout,this,[]{discordpp::RunCallbacks();});
 m_retryTimer.setSingleShot(true);
 m_retryTimer.setInterval(15000);
 connect(&m_retryTimer,&QTimer::timeout,this,[this]{if(m_enabled&&m_hasTrack)publish();});
}

DiscordRichPresence::~DiscordRichPresence(){
 m_shuttingDown=true;
 m_callbacksTimer.stop();
 m_retryTimer.stop();
 if(m_client&&m_enabled){m_client->ClearRichPresence();discordpp::RunCallbacks();}
}

void DiscordRichPresence::setEnabled(bool enabled){
 if(m_enabled==enabled)return;
 m_enabled=enabled;emit enabledChanged();
 m_retryTimer.stop();
 if(!enabled){clearPresence();m_callbacksTimer.stop();setStatus(QStringLiteral("disabled"));return;}
 if(!m_client){
  bool ok=false;const auto id=m_applicationId.toULongLong(&ok);
  if(!ok||id==0){setStatus(QStringLiteral("error"),QStringLiteral("Application ID inválida"));return;}
  m_client=std::make_unique<discordpp::Client>();
  m_client->SetApplicationId(id);
 }
 m_callbacksTimer.start();
 setStatus(QStringLiteral("waiting"));
 if(m_hasTrack)publish();
}

void DiscordRichPresence::update(const QString &title,const QString &artist,bool playing,bool hasTrack,
 const QString &,double,double,const QString &){
 const bool changed=m_title!=title||m_artist!=artist||m_playing!=playing||m_hasTrack!=hasTrack;
 m_title=title;m_artist=artist;m_playing=playing;m_hasTrack=hasTrack;
 if(!m_enabled||!changed)return;
 if(!m_hasTrack||m_title.trimmed().isEmpty()){clearPresence();setStatus(QStringLiteral("waiting"));return;}
 publish();
}

void DiscordRichPresence::clear(){
 m_title.clear();m_artist.clear();m_playing=false;m_hasTrack=false;
 clearPresence();if(m_enabled)setStatus(QStringLiteral("waiting"));
}

void DiscordRichPresence::clearPresence(){
 ++m_requestGeneration;m_requestPending=false;m_lastActivityKey.clear();m_retryTimer.stop();
 if(m_client)m_client->ClearRichPresence();
}

void DiscordRichPresence::publish(){
 if(!m_enabled||!m_hasTrack||m_title.trimmed().isEmpty()||!m_client||m_shuttingDown)return;
 const QString title=limitedText(m_title.trimmed(),128);
 const QString state=formatState(m_artist,m_playing);
 const QString activityKey=title+QChar(0x1f)+state;
 if(m_lastActivityKey==activityKey&&(m_status==QStringLiteral("connected")||m_requestPending))return;

 discordpp::Activity activity;
 activity.SetType(discordpp::ActivityTypes::Playing);
 activity.SetName("Sonar");
 discordpp::ActivityButton websiteButton;
 websiteButton.SetLabel("Sonar Player");
 websiteButton.SetUrl("https://sonar-music.pages.dev/");
 activity.AddButton(std::move(websiteButton));
 if(title.size()>=2)activity.SetDetails(title.toStdString());
 if(state.size()>=2)activity.SetState(state.toStdString());

 m_lastActivityKey=activityKey;
 m_requestPending=true;
 const quint64 generation=++m_requestGeneration;
 setStatus(QStringLiteral("sending"));
 QPointer<DiscordRichPresence> guard(this);
 m_client->UpdateRichPresence(std::move(activity),[guard,generation](discordpp::ClientResult result){
  if(!guard||guard->m_shuttingDown||generation!=guard->m_requestGeneration)return;
  guard->m_requestPending=false;
  if(result.Successful()){
   guard->m_retryTimer.stop();guard->setStatus(QStringLiteral("connected"));
  }else{
   const auto error=QString::fromStdString(result.Error()).trimmed();
   guard->setStatus(QStringLiteral("error"),error.isEmpty()?QStringLiteral("Rich Presence não foi aceito pelo Discord"):error);
   if(guard->m_enabled&&guard->m_hasTrack)guard->m_retryTimer.start();
  }
 });
}
#else
namespace discordpp { class Client {}; }

// Phase 3E: Windows transport = Discord's documented local RPC/IPC protocol
// via DiscordIpc (named pipes + JSON frames, no SDK binaries). All pipe I/O
// runs on the IPC worker thread; this class only polls a thread-safe status
// mailbox from a 50 ms timer, so the UI thread never blocks and no
// cross-thread object posts (hence no lifetime hazards) are involved.

DiscordRichPresence::DiscordRichPresence(QString applicationId,QObject *parent)
 :QObject(parent),m_applicationId(std::move(applicationId)){
 m_ipcStatusTimer.setInterval(50);
 connect(&m_ipcStatusTimer,&QTimer::timeout,this,[this]{pumpIpcStatus();});
}

DiscordRichPresence::~DiscordRichPresence(){
 m_shuttingDown=true;
 m_ipcStatusTimer.stop();
 m_retryTimer.stop();
 if(m_ipc){m_ipc->shutdown();m_ipc.reset();}
}

void DiscordRichPresence::setEnabled(bool enabled){
 if(m_enabled==enabled)return;
 m_enabled=enabled;emit enabledChanged();
 m_retryTimer.stop();
 if(!enabled){
  clearPresence();
  if(m_ipc){m_ipc->shutdown();m_ipc.reset();m_ipcStatusTimer.stop();}
  setStatus(QStringLiteral("disabled"));
  return;
 }
 if(!m_ipc){
  bool ok=false;const auto id=m_applicationId.toULongLong(&ok);
  if(!ok||id==0){setStatus(QStringLiteral("error"),QStringLiteral("Application ID inválida"));return;}
  m_ipc=std::make_unique<DiscordIpc>(m_applicationId);
  if(!m_ipcPipeTemplate.isEmpty())m_ipc->setPipeTemplate(m_ipcPipeTemplate);
  if(m_ipcRetryIntervalMs>0)m_ipc->setRetryInterval(m_ipcRetryIntervalMs);
  m_lastIpcStatusSeq=0;
  m_ipcStatusTimer.start();
  m_ipc->start();
 }
 setStatus(QStringLiteral("waiting"));
 if(m_hasTrack)publish();
}

void DiscordRichPresence::update(const QString &title,const QString &artist,bool playing,bool hasTrack,
 const QString &album,double elapsedSeconds,double durationSeconds,const QString &artworkUrl){
 const bool changed=m_title!=title||m_artist!=artist||m_album!=album||m_playing!=playing||m_hasTrack!=hasTrack;
 m_title=title;m_artist=artist;m_album=album;m_playing=playing;m_hasTrack=hasTrack;
 m_elapsedSeconds=elapsedSeconds;m_durationSeconds=durationSeconds;m_artworkUrl=artworkUrl;
 if(!m_enabled||!changed)return;
 if(!m_hasTrack||m_title.trimmed().isEmpty()){clearPresence();setStatus(QStringLiteral("waiting"));return;}
 publish();
}

void DiscordRichPresence::clear(){
 m_title.clear();m_artist.clear();m_album.clear();m_artworkUrl.clear();
 m_playing=false;m_hasTrack=false;m_elapsedSeconds=-1.0;m_durationSeconds=-1.0;
 clearPresence();if(m_enabled)setStatus(QStringLiteral("waiting"));
}

void DiscordRichPresence::clearPresence(){
 ++m_requestGeneration;m_requestPending=false;m_lastActivityKey.clear();m_retryTimer.stop();
 if(m_ipc)m_ipc->clearActivity();
}

void DiscordRichPresence::publish(){
 if(!m_enabled||!m_hasTrack||m_title.trimmed().isEmpty()||!m_ipc||m_shuttingDown)return;
 const QJsonObject activity=activityPayload(m_title,m_artist,m_album,m_playing,m_elapsedSeconds,m_durationSeconds,
  QDateTime::currentMSecsSinceEpoch(),m_artworkUrl);
 if(activity.isEmpty()){clearPresence();setStatus(QStringLiteral("waiting"));return;}
 const QString title=limitedText(m_title.trimmed(),128);
 const QString state=formatState(m_artist,m_playing);
 const QString activityKey=title+QChar(0x1f)+state+QChar(0x1f)+m_album+QChar(0x1f)+m_artworkUrl;
 if(m_lastActivityKey==activityKey&&(m_status==QStringLiteral("connected")||m_requestPending))return;
 m_lastActivityKey=activityKey;
 m_requestPending=true;
 ++m_requestGeneration;
 setStatus(QStringLiteral("sending"));
 m_ipc->publishActivity(activity);
}

void DiscordRichPresence::pumpIpcStatus(){
 if(!m_ipc||m_shuttingDown)return;
 const quint64 seq=m_ipc->statusSeq();
 if(seq==m_lastIpcStatusSeq)return;
 m_lastIpcStatusSeq=seq;
 onIpcStatus(m_ipc->status(),m_ipc->errorMessage());
}

void DiscordRichPresence::onIpcStatus(const QString &status,const QString &error){
 if(m_shuttingDown)return;
 if(status==QStringLiteral("connected")){
  m_retryTimer.stop();m_requestPending=false;
  // Discord drops the activity when the RPC session ends: force a republish
  // so timestamps/metadata are fresh after any (re)connect.
  m_lastActivityKey.clear();
  setStatus(QStringLiteral("connected"));
  if(m_enabled&&m_hasTrack)publish();
 }else if(status==QStringLiteral("sent")){
  m_requestPending=false;m_retryTimer.stop();
  setStatus(QStringLiteral("connected"));
 }else if(status==QStringLiteral("unavailable")){
  m_requestPending=false;
  setStatus(QStringLiteral("unavailable"),error);
  // Reconnection is owned by the DiscordIpc retry loop; no outer timer here.
 }else if(status==QStringLiteral("error")){
  m_requestPending=false;
  setStatus(QStringLiteral("error"),error);
  if(m_enabled&&m_hasTrack)m_retryTimer.start();
 }else if(status==QStringLiteral("waiting")){
  setStatus(QStringLiteral("waiting"),error);
 }
}
#endif
