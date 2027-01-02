// Phase 3E — focused tests for Discord Rich Presence (Windows).
// Everything runs against an in-process fake Discord RPC pipe server that
// speaks the documented frame protocol, so no Discord client or network is
// required. Coverage: activity payload generation, playing/paused states,
// track changes, stop/cleanup, Discord-unavailable, handshake rejection and
// reconnection.
#include "DiscordRichPresence.h"
#include "DiscordIpc.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTest>

#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace {

template<typename Predicate>
bool waitUntil(Predicate predicate,int timeoutMs=6000){
 QElapsedTimer timer;timer.start();
 while(!predicate()&&timer.elapsed()<timeoutMs)QTest::qWait(20);
 return predicate();
}

quint32 readLe32(const char *source){
 return static_cast<quint8>(source[0])|(static_cast<quint8>(source[1])<<8)|
        (static_cast<quint8>(source[2])<<16)|(static_cast<quint8>(source[3])<<24);
}

QByteArray encodeTestFrame(quint32 opcode,const QByteArray &payload){
 QByteArray frame;
 frame.resize(8+payload.size());
 char *raw=frame.data();
 for(int i=0;i<4;++i){
  raw[i]=static_cast<char>((opcode>>(8*i))&0xFF);
  raw[4+i]=static_cast<char>((static_cast<quint32>(payload.size())>>(8*i))&0xFF);
 }
 if(!payload.isEmpty())memcpy(raw+8,payload.constData(),static_cast<size_t>(payload.size()));
 return frame;
}

// Minimal fake of Discord's RPC server: one named-pipe instance speaking the
// documented protocol (HANDSHAKE -> READY, PING keep-alive, recorded frames).
// Recreates the pipe while running so reconnect scenarios can proceed.
class FakeDiscordServer final {
public:
 FakeDiscordServer():m_stopEvent(CreateEventW(nullptr,TRUE,FALSE,nullptr)){}
 ~FakeDiscordServer(){stop();if(m_stopEvent){CloseHandle(m_stopEvent);m_stopEvent=nullptr;}}

 void start(QString pipeName){
  stop();
  m_pipeName=std::move(pipeName);
  m_running.store(true);
  m_thread=std::thread([this]{run();});
 }

 void stopWithoutJoin(){
  // Simulates the real Discord client vanishing: signal the worker and let
  // it exit asynchronously (the join happens on the next start()/destructor).
  m_running.store(false);
  if(m_stopEvent)SetEvent(m_stopEvent);
 }

 void stop(){
  // The worker owns every handle; stopping only signals it. All of its
  // blocking points are interruptible: the overlapped connect and the
  // overlapped reads (stop event) and the sleeps.
  m_running.store(false);
  if(m_stopEvent)SetEvent(m_stopEvent);
  if(m_thread.joinable()&&m_thread.get_id()!=std::this_thread::get_id())m_thread.join();
 }

 void failHandshake(){std::lock_guard<std::mutex> lock(m_mutex);m_failHandshake=true;}

 QString handshakeClientId()const{std::lock_guard<std::mutex> lock(m_mutex);return m_clientId;}
 int handshakeCount()const{std::lock_guard<std::mutex> lock(m_mutex);return m_handshakeCount;}
 bool sawPong()const{std::lock_guard<std::mutex> lock(m_mutex);return m_sawPong;}
 bool sawClose()const{std::lock_guard<std::mutex> lock(m_mutex);return m_sawClose;}
 QList<QJsonObject> frames()const{std::lock_guard<std::mutex> lock(m_mutex);return m_frames;}
 QList<QJsonObject> setActivityFrames()const{
  QList<QJsonObject> result;
  for(const auto &frame:frames())
   if(frame.value(QStringLiteral("cmd")).toString()==QStringLiteral("SET_ACTIVITY"))result.append(frame);
  return result;
 }

private:
 // Overlapped read segment: interruptible by the stop event so stop() can
 // always join the worker (a blocking ReadFile would ignore the pipe's
 // default time-out under FILE_FLAG_OVERLAPPED).
 bool readExact(HANDLE pipe,char *buffer,qint64 size){
  qint64 done=0;
  while(done<size&&m_running.load()){
   OVERLAPPED overlapped={};
   HANDLE event=CreateEventW(nullptr,FALSE,FALSE,nullptr);
   if(!event)return false;
   overlapped.hEvent=event;
   const DWORD count=static_cast<DWORD>(size-done);
   if(!ReadFile(pipe,buffer+static_cast<DWORD>(done),count,nullptr,&overlapped)){
    if(GetLastError()!=ERROR_IO_PENDING){
     CloseHandle(event);
     return false;
    }
    HANDLE waits[2]={event,m_stopEvent};
    if(WaitForMultipleObjects(2,waits,FALSE,INFINITE)!=WAIT_OBJECT_0){
     CancelIoEx(pipe,&overlapped);
     DWORD transferred=0;
     GetOverlappedResult(pipe,&overlapped,&transferred,TRUE);
     CloseHandle(event);
     return false;
    }
    DWORD transferred=0;
    const bool completed=GetOverlappedResult(pipe,&overlapped,&transferred,FALSE);
    CloseHandle(event);
    if(!completed||transferred==0)return false;
    done+=transferred;
   }else{
    done+=count;
   }
  }
  return done>=size&&m_running.load();
 }

 bool writeExact(HANDLE pipe,const QByteArray &frame){
  // NOTE: overlapped writes are NOT used here; a synchronous WriteFile on a
  // duplex pipe is fine because the peer (the client) always drains. A
  // blocking write on an un-drained buffer would ignore the 200 ms default
  // time-out and could hang a joining worker, so keep this synchronous.
  qint64 done=0;
  while(done<frame.size()){
   DWORD chunk=0;
   if(!WriteFile(pipe,frame.constData()+static_cast<DWORD>(done),static_cast<DWORD>(frame.size()-done),&chunk,nullptr))
    return false;
   if(chunk==0)return false;
   done+=chunk;
  }
  return true;
 }

 void serveConnection(HANDLE pipe){
  for(;;){
   char header[8]={0};
   const bool headerOk=readExact(pipe,header,8);
   if(!headerOk)return;
   const quint32 opcode=readLe32(header);
   const quint32 length=readLe32(header+4);
   if(length>4*1024*1024)return;
   QByteArray payload(static_cast<int>(length),Qt::Uninitialized);
   if(length>0&&!readExact(pipe,payload.data(),length)){
    return;
   }
   if(opcode==4){  // PONG: keep-alive reply from the client.
    {std::lock_guard<std::mutex> lock(m_mutex);m_sawPong=true;}
    continue;
   }
   if(opcode==2){  // CLOSE from the client (shutdown cleanup).
    {std::lock_guard<std::mutex> lock(m_mutex);m_sawClose=true;}
    return;
   }
   if(opcode==1){
    const auto document=QJsonDocument::fromJson(payload);
    if(!document.isObject())return;  // Corrupt frame: drop the connection.
    {std::lock_guard<std::mutex> lock(m_mutex);m_frames.append(document.object());}
   }
  }
 }

 void run(){
  ResetEvent(m_stopEvent);
  while(m_running.load()){
   HANDLE pipe=CreateNamedPipeW(reinterpret_cast<const wchar_t*>(m_pipeName.utf16()),
    PIPE_ACCESS_DUPLEX|FILE_FLAG_OVERLAPPED,PIPE_TYPE_BYTE,1,8192,8192,200,nullptr);
   if(pipe==INVALID_HANDLE_VALUE){
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    continue;
   }
   // Overlapped connect: a blocking ConnectNamedPipe ignores the pipe's
   // default time-out, which would make stop() unable to join the thread.
   OVERLAPPED connectOverlapped={};
   HANDLE connectEvent=CreateEventW(nullptr,FALSE,FALSE,nullptr);
   if(!connectEvent){
    CloseHandle(pipe);
    if(!m_running.load())return;
    continue;
   }
   connectOverlapped.hEvent=connectEvent;
   bool connectedOk=false;
   if(ConnectNamedPipe(pipe,&connectOverlapped)){
    connectedOk=true;
   }else{
    const DWORD connectError=GetLastError();
    if(connectError==ERROR_PIPE_CONNECTED){
     connectedOk=true;
    }else if(connectError==ERROR_IO_PENDING){
     HANDLE connectWaits[2]={connectEvent,m_stopEvent};
     if(WaitForMultipleObjects(2,connectWaits,FALSE,INFINITE)==WAIT_OBJECT_0){
      DWORD transferred=0;
      connectedOk=GetOverlappedResult(pipe,&connectOverlapped,&transferred,FALSE)!=0;
     }else{
      CancelIoEx(pipe,&connectOverlapped);
      DWORD transferred=0;
      GetOverlappedResult(pipe,&connectOverlapped,&transferred,TRUE);
      connectedOk=false;
     }
    }
   }
   CloseHandle(connectEvent);
   if(!connectedOk){
    CloseHandle(pipe);
    if(!m_running.load())return;
    continue;
   }
   // Handshake frame (opcode 0).
   char header[8]={0};
   bool ok=readExact(pipe,header,8);
   QByteArray payload;
   QString clientId;
   if(ok&&readLe32(header)==0){
    const quint32 length=readLe32(header+4);
    if(length<=4*1024*1024){
     payload.resize(static_cast<int>(length));
     if(length>0)ok=readExact(pipe,payload.data(),length);
    }else ok=false;
   }
   if(!ok){
    CloseHandle(pipe);
    continue;
   }
   const auto handshake=QJsonDocument::fromJson(payload).object();
   clientId=handshake.value(QStringLiteral("client_id")).toString();
   bool shouldFail=false;
   {
    std::lock_guard<std::mutex> lock(m_mutex);
    ++m_handshakeCount;
    m_clientId=clientId;
    shouldFail=m_failHandshake;
   }
   if(shouldFail){
    QJsonObject error;
    error.insert(QStringLiteral("cmd"),QStringLiteral("ERROR"));
    error.insert(QStringLiteral("evt"),QStringLiteral("ERROR"));
    QJsonObject data;
    data.insert(QStringLiteral("message"),QStringLiteral("Test rejection"));
    error.insert(QStringLiteral("data"),data);
    writeExact(pipe,encodeTestFrame(1,QJsonDocument(error).toJson(QJsonDocument::Compact)));
    CloseHandle(pipe);
    continue;  // Keep rejecting so the client-side "error" status stays stable.
   }
   QJsonObject ready;
   ready.insert(QStringLiteral("cmd"),QStringLiteral("DISPATCH"));
   ready.insert(QStringLiteral("evt"),QStringLiteral("READY"));
   QJsonObject readyData;
   readyData.insert(QStringLiteral("v"),1);
   ready.insert(QStringLiteral("data"),readyData);
   writeExact(pipe,encodeTestFrame(1,QJsonDocument(ready).toJson(QJsonDocument::Compact)));
   writeExact(pipe,encodeTestFrame(3,QByteArray()));  // PING -> client must PONG.
   serveConnection(pipe);
   CloseHandle(pipe);
   if(!m_running.load())return;
  }
 }

 QString m_pipeName;
 std::thread m_thread;
 std::atomic<bool> m_running{false};
 HANDLE m_stopEvent=nullptr;
 mutable std::mutex m_mutex;
 bool m_failHandshake=false;
 QString m_clientId;
 int m_handshakeCount=0;
 bool m_sawPong=false;
 bool m_sawClose=false;
 QList<QJsonObject> m_frames;
};

}  // namespace
class DiscordPresenceTest final : public QObject {
 Q_OBJECT
private slots:
 // Ported from the Linux reference suite: the shared state formatting contract.
 void formatsPresenceState(){
  QCOMPARE(DiscordRichPresence::formatState(QStringLiteral("Artist name"),true),QStringLiteral("Artist name"));
  QCOMPARE(DiscordRichPresence::formatState(QString(),true),QString());
  QCOMPARE(DiscordRichPresence::formatState(QStringLiteral("Artist name"),false),QStringLiteral("Paused · Artist name"));
  QCOMPARE(DiscordRichPresence::formatState(QString(),false),QStringLiteral("Paused"));
 }

 void activityPayloadGeneration(){
  const qint64 now=1762500000123LL;
  const auto playing=DiscordRichPresence::activityPayload(QStringLiteral("Song Title"),QStringLiteral("Some Artist"),
   QStringLiteral("Some Album"),true,30.0,240.0,now,QString());
  QCOMPARE(playing.value(QStringLiteral("details")).toString(),QStringLiteral("Song Title"));
  QCOMPARE(playing.value(QStringLiteral("state")).toString(),QStringLiteral("Some Artist"));
  QCOMPARE(playing.value(QStringLiteral("assets")).toObject().value(QStringLiteral("large_text")).toString(),
   QStringLiteral("Some Album"));
  QVERIFY(!playing.value(QStringLiteral("assets")).toObject().contains(QStringLiteral("large_image")));
  // Timestamps: milliseconds since epoch; start = now - elapsed. `end` is
  // deliberately never sent: Discord renders a countdown toward `end`,
  // while `start` alone counts the elapsed time up (manual 3E validation).
  const auto timestamps=playing.value(QStringLiteral("timestamps")).toObject();
  const qint64 start=qRound64(timestamps.value(QStringLiteral("start")).toDouble());
  QCOMPARE(start,now-30000);
  QVERIFY(!timestamps.contains(QStringLiteral("end")));
  // Wire round-trip: compact JSON must preserve the integer millisecond values exactly.
  const QByteArray wire=QJsonDocument(playing).toJson(QJsonDocument::Compact);
  const auto reparsed=QJsonDocument::fromJson(wire).object().value(QStringLiteral("timestamps")).toObject();
  QCOMPARE(qRound64(reparsed.value(QStringLiteral("start")).toDouble()),now-30000);
  QVERIFY(!reparsed.contains(QStringLiteral("end")));
  // Buttons parity with the Linux implementation.
  QCOMPARE(playing.value(QStringLiteral("buttons")).toArray().size(),1);
  QCOMPARE(playing.value(QStringLiteral("buttons")).toArray().at(0).toObject().value(QStringLiteral("label")).toString(),
   QStringLiteral("Sonar Player"));
  QCOMPARE(playing.value(QStringLiteral("buttons")).toArray().at(0).toObject().value(QStringLiteral("url")).toString(),
   QStringLiteral("https://sonar-music.pages.dev/"));
  // Paused: no timestamps (the client-side timer must not advance), Paused prefix.
  const auto paused=DiscordRichPresence::activityPayload(QStringLiteral("Song Title"),QStringLiteral("Some Artist"),
   QString(),false,10.0,240.0,now,QString());
  QCOMPARE(paused.value(QStringLiteral("state")).toString(),QStringLiteral("Paused · Some Artist"));
  QVERIFY(!paused.contains(QStringLiteral("timestamps")));
  QVERIFY(!paused.contains(QStringLiteral("assets")));
  // Artwork pass-through (Developer Portal asset key or public URL).
  const auto artwork=DiscordRichPresence::activityPayload(QStringLiteral("Track"),QStringLiteral("Artist"),QString(),true,0.0,100.0,
   now,QStringLiteral("https://example.com/cover.png"));
  QCOMPARE(artwork.value(QStringLiteral("assets")).toObject().value(QStringLiteral("large_image")).toString(),
   QStringLiteral("https://example.com/cover.png"));
  // Degenerate title -> nothing to publish.
  QVERIFY(DiscordRichPresence::activityPayload(QStringLiteral("S"),QStringLiteral("A"),QString(),true,0.0,100.0,now,
   QString()).isEmpty());
  // 128-char truncation parity with the Linux implementation.
  const QString longTitle=QString(200,QChar('x'));
  QCOMPARE(DiscordRichPresence::activityPayload(longTitle,QStringLiteral("A"),QString(),true,0.0,100.0,now,QString())
    .value(QStringLiteral("details")).toString().size(),128);
  // Any duration -> start only (no `end`: the client must count up, not down).
  const auto noDuration=DiscordRichPresence::activityPayload(QStringLiteral("Track"),QStringLiteral("Artist"),QString(),true,5.0,0.0,
   now,QString());
  QVERIFY(!noDuration.value(QStringLiteral("timestamps")).toObject().contains(QStringLiteral("end")));
 }

 void ipcHandshakeActivityAndClear(){
  const QString prefix=QStringLiteral("\\\\.\\pipe\\sonar-rpc-test-a-")+QString::number(QCoreApplication::applicationPid());
  FakeDiscordServer server;
  server.start(prefix+QStringLiteral("-0"));
  DiscordIpc ipc(QStringLiteral("1585520706047840423"));
  ipc.setPipeTemplate(prefix+QStringLiteral("-%1"));
  ipc.setRetryInterval(100);
  ipc.start();
  const bool isConnected=waitUntil([&]{return ipc.status()==QStringLiteral("connected");});
  if(!isConnected){
   qInfo()<<"ipc status:"<<ipc.status()<<"error:"<<ipc.errorMessage()<<"handshakes:"<<server.handshakeCount();
   QFAIL("client did not reach connected");
  }
  QVERIFY(ipc.isConnected());
  QCOMPARE(server.handshakeClientId(),QStringLiteral("1585520706047840423"));
  const qint64 before=QDateTime::currentMSecsSinceEpoch();
  const auto activity=DiscordRichPresence::activityPayload(QStringLiteral("Test Song"),QStringLiteral("Test Artist"),
   QStringLiteral("Test Album"),true,12.0,180.0,before,QString());
  ipc.publishActivity(activity);
  QVERIFY(waitUntil([&]{return server.setActivityFrames().size()>=1;}));
  const auto frame=server.setActivityFrames().first();
  QCOMPARE(frame.value(QStringLiteral("cmd")).toString(),QStringLiteral("SET_ACTIVITY"));
  QVERIFY(frame.contains(QStringLiteral("nonce")));
  const auto args=frame.value(QStringLiteral("args")).toObject();
  QCOMPARE(qRound64(args.value(QStringLiteral("pid")).toDouble()),static_cast<qint64>(::GetCurrentProcessId()));
  const auto sent=args.value(QStringLiteral("activity")).toObject();
  QCOMPARE(sent.value(QStringLiteral("details")).toString(),QStringLiteral("Test Song"));
  QCOMPARE(sent.value(QStringLiteral("state")).toString(),QStringLiteral("Test Artist"));
  QCOMPARE(qRound64(sent.value(QStringLiteral("timestamps")).toObject().value(QStringLiteral("start")).toDouble()),
   before-12000);
  // Clear: SET_ACTIVITY without the activity field.
  ipc.clearActivity();
  QVERIFY(waitUntil([&]{return server.setActivityFrames().size()>=2;}));
  QVERIFY(!server.setActivityFrames().at(1).value(QStringLiteral("args")).toObject().contains(QStringLiteral("activity")));
  // Keep-alive: the server PING must be answered with a PONG.
  QVERIFY(waitUntil([&]{return server.sawPong();}));
  // Shutdown: best-effort clear + CLOSE frame, then the pipe closes.
  ipc.shutdown();
  QVERIFY(waitUntil([&]{return server.sawClose();}));
  QVERIFY(!ipc.isConnected());
  ipc.shutdown();  // Idempotent.
 }

 void ipcUnavailableAndReconnect(){
  const QString prefix=QStringLiteral("\\\\.\\pipe\\sonar-rpc-test-b-")+QString::number(QCoreApplication::applicationPid());
  const QString serverName=prefix+QStringLiteral("-0");
  FakeDiscordServer server;  // Not started: Discord "closed".
  DiscordIpc ipc(QStringLiteral("1585520706047840423"));
  ipc.setPipeTemplate(prefix+QStringLiteral("-%1"));
  ipc.setRetryInterval(100);
  ipc.start();
  // Discord unavailable: the client degrades gracefully and keeps retrying.
  QVERIFY(waitUntil([&]{return ipc.status()==QStringLiteral("unavailable");}));
  QVERIFY(!ipc.isConnected());
  // Discord becomes available: the client reconnects on its own.
  server.start(serverName);
  QVERIFY(waitUntil([&]{return ipc.status()==QStringLiteral("connected");},8000));
  QCOMPARE(server.handshakeCount(),1);
  const auto activity=DiscordRichPresence::activityPayload(QStringLiteral("Reconnect Song"),QStringLiteral("Artist"),
   QString(),true,3.0,100.0,QDateTime::currentMSecsSinceEpoch(),QString());
  ipc.publishActivity(activity);
  QVERIFY(waitUntil([&]{return server.setActivityFrames().size()>=1;}));
  // Discord goes away: the client notices and degrades to unavailable.
  server.stop();
  QVERIFY(waitUntil([&]{return ipc.status()==QStringLiteral("unavailable");},8000));
  // Discord returns: reconnect with a fresh handshake; publishing works again.
  server.start(serverName);
  QVERIFY(waitUntil([&]{return ipc.status()==QStringLiteral("connected");},8000));
  QCOMPARE(server.handshakeCount(),2);
  ipc.publishActivity(activity);
  QVERIFY(waitUntil([&]{return server.setActivityFrames().size()>=2;}));
  ipc.shutdown();
 }

 void ipcHandshakeErrorReported(){
  const QString prefix=QStringLiteral("\\\\.\\pipe\\sonar-rpc-test-e-")+QString::number(QCoreApplication::applicationPid());
  FakeDiscordServer server;
  server.failHandshake();
  server.start(prefix+QStringLiteral("-0"));
  DiscordIpc ipc(QStringLiteral("1585520706047840423"));
  ipc.setPipeTemplate(prefix+QStringLiteral("-%1"));
  ipc.setRetryInterval(100);
  ipc.start();
  QVERIFY(waitUntil([&]{return ipc.status()==QStringLiteral("error");}));
  QCOMPARE(ipc.errorMessage(),QStringLiteral("Test rejection"));
  QVERIFY(!ipc.isConnected());
  ipc.shutdown();
 }
 void presenceSeamStateTransitions(){
  const QString prefix=QStringLiteral("\\\\.\\pipe\\sonar-rpc-test-c-")+QString::number(QCoreApplication::applicationPid());
  FakeDiscordServer server;
  server.start(prefix+QStringLiteral("-0"));
  DiscordRichPresence presence(QStringLiteral("1585520706047840423"));
  presence.setIpcPipeTemplate(prefix+QStringLiteral("-%1"));
  presence.setIpcRetryInterval(100);
  QSignalSpy statusSpy(&presence,&DiscordRichPresence::statusChanged);
  presence.setEnabled(true);
  QCOMPARE(presence.status(),QStringLiteral("waiting"));
  QVERIFY(waitUntil([&]{return presence.status()==QStringLiteral("connected");},8000));
  QCOMPARE(server.handshakeClientId(),QStringLiteral("1585520706047840423"));
  QVERIFY(presence.connected());
  // Playing: full metadata + timestamps (start = now - elapsed).
  const qint64 before=QDateTime::currentMSecsSinceEpoch();
  presence.update(QStringLiteral("Song A"),QStringLiteral("Artist A"),true,true,QStringLiteral("Album A"),30.0,240.0);
  QVERIFY(waitUntil([&]{return server.setActivityFrames().size()>=1;}));
  auto sent=server.setActivityFrames().first().value(QStringLiteral("args")).toObject()
     .value(QStringLiteral("activity")).toObject();
  QCOMPARE(sent.value(QStringLiteral("details")).toString(),QStringLiteral("Song A"));
  QCOMPARE(sent.value(QStringLiteral("state")).toString(),QStringLiteral("Artist A"));
  QCOMPARE(sent.value(QStringLiteral("assets")).toObject().value(QStringLiteral("large_text")).toString(),
   QStringLiteral("Album A"));
  const qint64 startA=qRound64(sent.value(QStringLiteral("timestamps")).toObject().value(QStringLiteral("start")).toDouble());
  QVERIFY(startA<=before-29000&&startA>=before-33000);
  // Paused: presence updates but the timer must not advance (no timestamps).
  presence.update(QStringLiteral("Song A"),QStringLiteral("Artist A"),false,true,QStringLiteral("Album A"),30.0,240.0);
  QVERIFY(waitUntil([&]{return server.setActivityFrames().size()>=2;}));
  sent=server.setActivityFrames().at(1).value(QStringLiteral("args")).toObject()
    .value(QStringLiteral("activity")).toObject();
  QCOMPARE(sent.value(QStringLiteral("state")).toString(),QStringLiteral("Paused · Artist A"));
  QVERIFY(!sent.contains(QStringLiteral("timestamps")));
  // Track change: all metadata + timestamps refresh.
  presence.update(QStringLiteral("Song B"),QStringLiteral("Artist B"),true,true,QStringLiteral("Album B"),0.0,180.0);
  QVERIFY(waitUntil([&]{return server.setActivityFrames().size()>=3;}));
  sent=server.setActivityFrames().at(2).value(QStringLiteral("args")).toObject()
    .value(QStringLiteral("activity")).toObject();
  QCOMPARE(sent.value(QStringLiteral("details")).toString(),QStringLiteral("Song B"));
  QCOMPARE(sent.value(QStringLiteral("state")).toString(),QStringLiteral("Artist B"));
  QVERIFY(sent.contains(QStringLiteral("timestamps")));
  // Position-tick spam (audioEngine.onChanged) must not republish: dedup key.
  const int framesBefore=server.setActivityFrames().size();
  for(int i=0;i<5;++i)
   presence.update(QStringLiteral("Song B"),QStringLiteral("Artist B"),true,true,QStringLiteral("Album B"),
    double(i),180.0);
  QTest::qWait(400);
  QCOMPARE(server.setActivityFrames().size(),framesBefore);
  // Stop: clear the activity (SET_ACTIVITY without activity).
  presence.update(QString(),QString(),false,false);
  QVERIFY(waitUntil([&]{return server.setActivityFrames().size()>=framesBefore+1;}));
  QVERIFY(!server.setActivityFrames().last().value(QStringLiteral("args")).toObject().contains(QStringLiteral("activity")));
  QCOMPARE(presence.status(),QStringLiteral("waiting"));
  // Disable: shutdown clears + closes the RPC session; status disabled.
  presence.setEnabled(false);
  QCOMPARE(presence.status(),QStringLiteral("disabled"));
  QVERIFY(waitUntil([&]{return server.sawClose();},4000));
  QVERIFY(statusSpy.count()>0);
 }
};

QTEST_GUILESS_MAIN(DiscordPresenceTest)
#include "DiscordPresenceTest.moc"