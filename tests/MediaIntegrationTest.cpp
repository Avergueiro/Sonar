// Sonar Windows — Phase 3D focused media-integration tests (project-owned).
// Runtime validation on a real Windows desktop session (no offscreen, like
// platform-test) covering:
//  - SMTC session lifecycle repeated with event pumping (init/shutdown churn).
//  - WM_APPCOMMAND -> mediaCommand(action) seam: every mapped key dispatches
//    exactly once; unmapped/foreign messages are ignored; a window without the
//    seam never claims the message.
//  - Real publication readback through GlobalSystemMediaTransportControlsSession:
//    title/artist/album refresh on track change, Playing/Paused/Closed status
//    synchronization and timeline position while playing (production silent-sink
//    AudioEngine with deterministic WAV fixtures).
//  - Artwork extraction/publication helper: embedded-or-sibling cover found,
//    scaled PNG written, tracks without artwork return empty (clear path).
//  - Tray lifecycle through the production DesktopServices seam:
//    ensureTrayIcon/Shell_NotifyIconW readiness, close-to-tray interception,
//    showPlayer restore, hideTrayIcon deregistration.
#include <QtTest>
#include <QGuiApplication>
#include <QCoreApplication>
#include <QBuffer>
#include <QCloseEvent>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QDir>
#include <QImage>
#include <QTemporaryDir>
#include <QThread>
#include <QVariantMap>
#include <QWindow>
#include <atomic>
#include <optional>
#ifdef Q_OS_WIN
#include <windows.h>
#include <shobjidl.h>
#include <objbase.h>
#include "WindowsMediaIntegration.h"
#include "DesktopServices.h"
#include "AudioEngine.h"
#include "TagLibPath.h"
#include "WaveFixture.h"
#include <taglib/tfilestream.h>
#include <taglib/mpegfile.h>
#include <taglib/id3v2tag.h>
#include <taglib/attachedpictureframe.h>
#include <taglib/flacfile.h>
#include <taglib/flacpicture.h>
#include <taglib/tbytevector.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>

using namespace winrt::Windows::Foundation;
using namespace winrt::Windows::Media;
using namespace winrt::Windows::Media::Control;

// Test double mirroring the production QML window contract: the seam reads
// window->property("current") (QVariantMap here, QJSValue map in production)
// and the dispatch calls invokeMethod(window,"mediaCommand",QVariant,QVariant).
class MediaWindow final : public QWindow {
 Q_OBJECT
public:
 QStringList commands;
 MediaWindow():m_current{{QStringLiteral("title"),QString()},
                         {QStringLiteral("artist"),QString()},
                         {QStringLiteral("album"),QString()}}{}
 Q_PROPERTY(QVariantMap current READ current WRITE setCurrent NOTIFY currentChanged)
 QVariantMap current() const {return m_current;}
 void setCurrent(const QVariantMap &value){m_current=value;emit currentChanged();}
 Q_INVOKABLE bool mediaCommand(const QVariant &action,const QVariant &){commands.append(action.toString());return true;}
signals:
 void currentChanged();
private:
 QVariantMap m_current;
};

// Plain window WITHOUT the mediaCommand seam: the dispatch must fail and the
// native filter must not claim the message (no phantom consumption).
class PlainWindow final : public QWindow {
 Q_OBJECT
};

namespace {
// Generic WinRT async await with event polling (never block the UI thread on
// a WinRT awaitable; completions may arrive on the thread pool).
template<typename T>
bool awaitOperation(auto const &operation,int timeoutMs,T &result){
 std::atomic<bool> done{false};
 bool ok=false;
 operation.Completed([&](auto const &info,AsyncStatus status){
  if(status==AsyncStatus::Completed){try{result=info.GetResults();ok=true;}catch(const winrt::hresult_error &){}}
  done=true;});
 QElapsedTimer clock;clock.start();
 while(!done.load()&&clock.elapsed()<timeoutMs)QCoreApplication::processEvents(QEventLoop::AllEvents,50);
 return ok&&done.load();
}
// SMTC manager requests are async; poll with event pumping instead of blocking
// the UI thread on a WinRT awaitable.
GlobalSystemMediaTransportControlsSessionManager requestSessionManager(int timeoutMs){
 GlobalSystemMediaTransportControlsSessionManager manager{nullptr};
 awaitOperation(GlobalSystemMediaTransportControlsSessionManager::RequestAsync(),timeoutMs,manager);
 return manager;
}
// Sessions carry no HWND; identify ours by the unique published title.
// (The projected session type has no default constructor; optional it is.)
std::optional<GlobalSystemMediaTransportControlsSession> findSessionByTitle(const QString &title,int timeoutMs){
 QElapsedTimer clock;clock.start();
 int missingPolls=0;
 while(clock.elapsed()<timeoutMs){
  QCoreApplication::processEvents(QEventLoop::AllEvents,20);
  const auto manager=requestSessionManager(500);
  if(manager){
   for(auto session:manager.GetSessions()){
    try{
     GlobalSystemMediaTransportControlsSessionMediaProperties properties{nullptr};
     if(awaitOperation(session.TryGetMediaPropertiesAsync(),500,properties)){
      if(QString::fromWCharArray(properties.Title().c_str())==title)return session;
     }
    }catch(const winrt::hresult_error &){}
   }
  }
  ++missingPolls;
  if(missingPolls>30)return std::nullopt;
  QThread::msleep(100);
 }
 return std::nullopt;
}
GlobalSystemMediaTransportControlsSessionPlaybackStatus sessionStatus(GlobalSystemMediaTransportControlsSession const &session){
 try{return session.GetPlaybackInfo().PlaybackStatus();}catch(const winrt::hresult_error &){return GlobalSystemMediaTransportControlsSessionPlaybackStatus::Closed;}
}
// Session timeline Position is a 100 ns chrono duration; convert to seconds.
double timelinePositionSeconds(GlobalSystemMediaTransportControlsSession const &session){
 try{
  const auto position=session.GetTimelineProperties().Position();
  return std::chrono::duration<double,std::milli>(position).count()/1000.0;
 }catch(const winrt::hresult_error &){return -1;}
}
} // namespace

class MediaIntegrationTest final : public QObject {
 Q_OBJECT
private slots:
 void appCommandSeamSingleDispatch();
 void seamMissingOnWindowWithoutHandler();
 void smtcRepeatedLifecycleWithPumping();
 void metadataAndStatusPublication();
 void artworkExtractionPublicationAndClearing();
 void appIdentityRegisteredForShell();
 void embeddedArtworkExtractionFromFixtures();
 void artworkPublicationStagingAndUriReadability();
 void trayLifecycleViaDesktopServices();
};

void MediaIntegrationTest::appCommandSeamSingleDispatch()
{
 MediaWindow window;
 window.create();
 AudioEngine audio(nullptr,true);
 WindowsMediaIntegration integration(&window,&audio);
 // Every mapped app command dispatches exactly once through the seam.
 const struct {int code;const char *action;} mapping[]{
  {APPCOMMAND_MEDIA_PLAY_PAUSE,"PlayPause"},
  {APPCOMMAND_MEDIA_NEXTTRACK,"Next"},
  {APPCOMMAND_MEDIA_PREVIOUSTRACK,"Previous"},
  {APPCOMMAND_MEDIA_STOP,"Stop"},
  {APPCOMMAND_MEDIA_PLAY,"Play"},
  {APPCOMMAND_MEDIA_PAUSE,"Pause"},
 };
 for(const auto &entry:mapping){
  const auto before=window.commands.size();
  MSG msg{};
  msg.hwnd=reinterpret_cast<HWND>(window.winId());
  msg.message=WM_APPCOMMAND;
  msg.lParam=static_cast<LPARAM>(entry.code<<16);
  qintptr result=0;
  QVERIFY2(integration.nativeEventFilter("windows_generic_MSG",&msg,&result),entry.action);
  QCOMPARE(result,qintptr(TRUE));
  // Each message yields exactly one seam call (no overlapping dispatch).
  QCOMPARE(window.commands.size(),before+1);
 }
 const QStringList expected{QStringLiteral("PlayPause"),QStringLiteral("Next"),QStringLiteral("Previous"),
                            QStringLiteral("Stop"),QStringLiteral("Play"),QStringLiteral("Pause")};
 QCOMPARE(window.commands,expected);
 // Unmapped id, foreign handle and foreign message are never claimed.
 MSG msg{};
 msg.hwnd=reinterpret_cast<HWND>(window.winId());
 msg.message=WM_APPCOMMAND;
 msg.lParam=static_cast<LPARAM>(999<<16);
 qintptr result=0;
 QVERIFY(!integration.nativeEventFilter("windows_generic_MSG",&msg,&result));
 msg.hwnd=reinterpret_cast<HWND>(0x1234);
 msg.lParam=static_cast<LPARAM>(APPCOMMAND_MEDIA_PLAY<<16);
 result=0;
 QVERIFY(!integration.nativeEventFilter("windows_generic_MSG",&msg,&result));
 msg.hwnd=reinterpret_cast<HWND>(window.winId());
 msg.message=WM_PAINT;
 QVERIFY(!integration.nativeEventFilter("windows_generic_MSG",&msg,&result));
 QCOMPARE(window.commands,expected);
}

void MediaIntegrationTest::seamMissingOnWindowWithoutHandler()
{
 PlainWindow window;
 window.create();
 AudioEngine audio(nullptr,true);
 WindowsMediaIntegration integration(&window,&audio);
 MSG msg{};
 msg.hwnd=reinterpret_cast<HWND>(window.winId());
 msg.message=WM_APPCOMMAND;
 msg.lParam=static_cast<LPARAM>(APPCOMMAND_MEDIA_PLAY_PAUSE<<16);
 qintptr result=0;
 // invokeMethod finds no mediaCommand -> dispatch fails -> message not claimed.
 QVERIFY(!integration.nativeEventFilter("windows_generic_MSG",&msg,&result));
 QCOMPARE(result,qintptr(0));
}

void MediaIntegrationTest::smtcRepeatedLifecycleWithPumping()
{
 // Phase 3C observed transient crashes when SMTC/AudioEngine cycles ran
 // without pumping the event loop. With pumping the create/destroy churn must
 // be stable; session availability may differ per desktop and is only logged.
 std::optional<bool> firstSession;
 bool sessionAvailabilitySettled=true;
 for(int cycle=0;cycle<8;++cycle){
  MediaWindow window;
  window.create();
  AudioEngine audio(nullptr,true);
  {
   WindowsMediaIntegration integration(&window,&audio);
   const bool hasSession=integration.hasSystemSession();
   if(!firstSession)firstSession=hasSession;
   else if(hasSession!=*firstSession)sessionAvailabilitySettled=false;
   MSG msg{};
   msg.hwnd=reinterpret_cast<HWND>(window.winId());
   msg.message=WM_APPCOMMAND;
   msg.lParam=static_cast<LPARAM>(APPCOMMAND_MEDIA_NEXTTRACK<<16);
   qintptr result=0;
   QVERIFY(integration.nativeEventFilter("windows_generic_MSG",&msg,&result));
   QCOMPARE(window.commands,QStringList{QStringLiteral("Next")});
  }
  QCoreApplication::processEvents(QEventLoop::AllEvents,30);
 }
 QVERIFY(sessionAvailabilitySettled);
 // The seam keeps working after the churn.
 MediaWindow window;
 window.create();
 AudioEngine audio(nullptr,true);
 WindowsMediaIntegration integration(&window,&audio);
 MSG msg{};
 msg.hwnd=reinterpret_cast<HWND>(window.winId());
 msg.message=WM_APPCOMMAND;
 msg.lParam=static_cast<LPARAM>(APPCOMMAND_MEDIA_PLAY_PAUSE<<16);
 qintptr result=0;
 QVERIFY(integration.nativeEventFilter("windows_generic_MSG",&msg,&result));
 QCOMPARE(window.commands,QStringList{QStringLiteral("PlayPause")});
}

void MediaIntegrationTest::metadataAndStatusPublication()
{
 QTemporaryDir dir;
 QVERIFY(dir.isValid());
 const QString first=wave(dir.path()+"/sonard-alpha.wav",5.0,440.0);
 const QString second=wave(dir.path()+"/sonard-beta.wav",5.0,880.0);
 QVERIFY(!first.isEmpty()&&!second.isEmpty());
 MediaWindow window;
 window.create();
 window.setCurrent({{QStringLiteral("title"),QStringLiteral("SonarD Alpha")},
                    {QStringLiteral("artist"),QStringLiteral("SonarD Artist")},
                    {QStringLiteral("album"),QStringLiteral("SonarD Album")}});
 AudioEngine audio(nullptr,true);
 {
  WindowsMediaIntegration integration(&window,&audio);
  if(!integration.hasSystemSession()){
   QSKIP("No SMTC session on this desktop; publication cannot be read back");
  }
  audio.load(QUrl::fromLocalFile(first));
  QTRY_VERIFY_WITH_TIMEOUT(!audio.source().isEmpty(),10000);
  audio.play();
  QTRY_VERIFY_WITH_TIMEOUT(audio.playing(),10000);
  auto session=findSessionByTitle(QStringLiteral("SonarD Alpha"),15000);
  QVERIFY2(session.has_value(),"Published session not found by title");
  GlobalSystemMediaTransportControlsSessionMediaProperties properties{nullptr};
  QVERIFY(awaitOperation(session->TryGetMediaPropertiesAsync(),2000,properties));
  QCOMPARE(QString::fromWCharArray(properties.Artist().c_str()),QStringLiteral("SonarD Artist"));
  QCOMPARE(QString::fromWCharArray(properties.AlbumTitle().c_str()),QStringLiteral("SonarD Album"));
  QTRY_VERIFY_WITH_TIMEOUT(sessionStatus(*session)==GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing,8000);
  // Timeline position progresses while playing (throttled ~0.4 s publication).
  QTRY_VERIFY_WITH_TIMEOUT(timelinePositionSeconds(*session)>0.05,10000);
  audio.pause();
  QTRY_VERIFY_WITH_TIMEOUT(sessionStatus(*session)==GlobalSystemMediaTransportControlsSessionPlaybackStatus::Paused,8000);
  // Track change refreshes metadata on the same session.
  window.setCurrent({{QStringLiteral("title"),QStringLiteral("SonarD Beta")},
                     {QStringLiteral("artist"),QStringLiteral("SonarD Artist")},
                     {QStringLiteral("album"),QStringLiteral("SonarD Album")}});
  audio.load(QUrl::fromLocalFile(second));
  audio.play();
  QTRY_VERIFY_WITH_TIMEOUT(audio.playing(),10000);
  session=findSessionByTitle(QStringLiteral("SonarD Beta"),15000);
  QVERIFY2(session.has_value(),"Track-change metadata not republished");
  QTRY_VERIFY_WITH_TIMEOUT(sessionStatus(*session)==GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing,8000);
  GlobalSystemMediaTransportControlsSessionMediaProperties betaProperties{nullptr};
  QVERIFY(awaitOperation(session->TryGetMediaPropertiesAsync(),2000,betaProperties));
  QCOMPARE(QString::fromWCharArray(betaProperties.Title().c_str()),QStringLiteral("SonarD Beta"));
  // Shutdown: status Closed, or the session is withdrawn from the manager.
  audio.clear();
  bool settled=false;
  QElapsedTimer clock;clock.start();
  while(!settled&&clock.elapsed()<10000){
   QCoreApplication::processEvents(QEventLoop::AllEvents,50);
   const auto manager=requestSessionManager(500);
   bool listed=false;
   if(manager)for(auto candidate:manager.GetSessions()){
    try{
     GlobalSystemMediaTransportControlsSessionMediaProperties candidateProperties{nullptr};
     if(awaitOperation(candidate.TryGetMediaPropertiesAsync(),500,candidateProperties)&&
        QString::fromWCharArray(candidateProperties.Title().c_str())==QStringLiteral("SonarD Beta")){
      listed=true;
      if(sessionStatus(candidate)==GlobalSystemMediaTransportControlsSessionPlaybackStatus::Closed)settled=true;
     }
    }catch(const winrt::hresult_error &){}
   }
   if(!listed&&clock.elapsed()>2000)settled=true; // session withdrawn
   if(!settled)QThread::msleep(100);
  }
  QVERIFY(settled);
 } // destructor: unsubscribe, disable, RoUninitialize, artwork temp cleanup
 QVERIFY(true); // reaching here without crash is the assertion
}

void MediaIntegrationTest::artworkExtractionPublicationAndClearing()
{
 QTemporaryDir dir;
 QVERIFY(dir.isValid());
 QDir().mkpath(dir.path()+"/empty");
 const QString media=wave(dir.path()+"/sonard-art.wav",1.0);
 QVERIFY(!media.isEmpty());
 // No embedded picture and no sibling cover yet -> empty (clear path).
 QVERIFY(WindowsMediaIntegration::extractArtworkPng(media).isEmpty());
 QVERIFY(WindowsMediaIntegration::extractArtworkPng(QString()).isEmpty());
 QVERIFY(WindowsMediaIntegration::extractArtworkPng(dir.path()+"/missing.wav").isEmpty());
 // Sibling cover image (same fallback list as the UI artwork pipeline).
 QImage cover(640,400,QImage::Format_RGB32);
 cover.fill(QColor("#adf400"));
 QVERIFY(cover.save(dir.path()+"/cover.jpg"));
 const QString published=WindowsMediaIntegration::extractArtworkPng(media);
 QVERIFY(!published.isEmpty());
 QImage loaded(published);
 QVERIFY(!loaded.isNull());
 QVERIFY(loaded.width()<=512&&loaded.height()<=512);
 // Repeated publication overwrites the stable per-process target.
 QCOMPARE(WindowsMediaIntegration::extractArtworkPng(media),published);
 // A track in a folder without any cover yields empty (thumbnail cleared).
 const QString plain=wave(dir.path()+"/empty/plain.wav",1.0);
 QVERIFY(!plain.isEmpty());
 QVERIFY(WindowsMediaIntegration::extractArtworkPng(plain).isEmpty());
}

void MediaIntegrationTest::appIdentityRegisteredForShell()
{
 // Idempotent registration; the WindowsMediaIntegration constructor also
 // calls it, so every host process ends up with the same shell identity.
 WindowsMediaIntegration::ensureAppIdentity();
 WindowsMediaIntegration::ensureAppIdentity();
 wchar_t *appId=nullptr;
 const HRESULT got=GetCurrentProcessExplicitAppUserModelID(&appId);
 QCOMPARE(got,S_OK);
 QVERIFY(appId!=nullptr);
 const QString identity=QString::fromWCharArray(appId);
 ::CoTaskMemFree(appId);
 QCOMPARE(identity,QStringLiteral("Sonar.SonarPlayer"));
 // The shell resolves the display name from the HKCU AppUserModelId key
 // (no elevation needed); this is what replaces "Unknown app" in the flyout.
 HKEY key=nullptr;
 QCOMPARE(RegOpenKeyExW(HKEY_CURRENT_USER,L"Software\\Classes\\AppUserModelId\\Sonar.SonarPlayer",0,KEY_READ,&key),ERROR_SUCCESS);
 wchar_t name[128]={};
 DWORD size=sizeof(name),type=0;
 QCOMPARE(RegQueryValueExW(key,L"DisplayName",nullptr,&type,reinterpret_cast<BYTE*>(name),&size),ERROR_SUCCESS);
 QCOMPARE(type,DWORD(REG_SZ));
 QCOMPARE(QString::fromWCharArray(name),QStringLiteral("Sonar"));
 RegCloseKey(key);
}

void MediaIntegrationTest::embeddedArtworkExtractionFromFixtures()
{
 // Deterministic artwork bytes: a 300x200 PNG.
 QImage art(300,200,QImage::Format_RGB32);
 art.fill(QColor("#2266cc"));
 QBuffer png;
 QVERIFY(png.open(QIODevice::WriteOnly));
 QVERIFY(art.save(&png,"PNG"));
 const QByteArray bytes=png.data();
 QVERIFY(!bytes.isEmpty());
 const QString fixture=QString::fromLatin1(SONAR_TEST_FIXTURE_DIR)+"/sonar-import-alpha.mp3";
 QVERIFY(QFile::exists(fixture));
 QTemporaryDir dir;
 QVERIFY(dir.isValid());
 // MP3: inject an ID3v2 APIC frame with TagLib into a fixture copy.
 const QString mp3=dir.path()+"/embedded.mp3";
 QVERIFY(QFile::copy(fixture,mp3));
 {
  TagLibPath name(mp3);
  TagLib::FileStream stream(name.data(),false);
  QVERIFY(stream.isOpen());
  TagLib::MPEG::File file(&stream);
  auto *tag=file.ID3v2Tag(true);
  QVERIFY(tag!=nullptr);
  // addFrame transfers ownership to the tag: the frame must be heap-allocated.
  auto *frame=new TagLib::ID3v2::AttachedPictureFrame;
  frame->setMimeType(TagLib::String("image/png"));
  frame->setType(TagLib::ID3v2::AttachedPictureFrame::FrontCover);
  frame->setDescription(TagLib::String("cover"));
  frame->setPicture(TagLib::ByteVector(bytes.data(),bytes.size()));
  tag->addFrame(frame);
  QVERIFY(file.save());
 }
 // FLAC: inject a METADATA_BLOCK_PICTURE the same way.
 const QString flac=dir.path()+"/embedded.flac";
 QVERIFY(QFile::copy(QString::fromLatin1(SONAR_TEST_FIXTURE_DIR)+"/sonar-import-beta.flac",flac));
 {
  TagLibPath name(flac);
  TagLib::FileStream stream(name.data(),false);
  QVERIFY(stream.isOpen());
  TagLib::FLAC::File file(&stream);
  // addPicture transfers ownership to the file: heap-allocate the picture.
  auto *picture=new TagLib::FLAC::Picture;
  picture->setType(TagLib::FLAC::Picture::FrontCover);
  picture->setMimeType(TagLib::String("image/png"));
  picture->setDescription(TagLib::String("cover"));
  picture->setData(TagLib::ByteVector(bytes.data(),bytes.size()));
  file.addPicture(picture);
  QVERIFY(file.save());
 }
 // The production extractor reads both embedded pictures back (TagLib 2.x
 // complexProperties path on this toolchain) and stages them as PNGs.
 for(const QString &path:{mp3,flac}){
  const QString staged=WindowsMediaIntegration::extractArtworkPng(path);
  QVERIFY(!staged.isEmpty());
  const QImage loaded(staged);
  QVERIFY(!loaded.isNull());
  QVERIFY(loaded.width()<=512&&loaded.height()<=512);
 }
 // Distinct artwork content stages to a distinct per-content target, so the
 // shell never races a still-open handle on the previous cover file.
 QImage other(300,200,QImage::Format_RGB32);
 other.fill(QColor("#cc6622"));
 QBuffer otherPng;
 QVERIFY(otherPng.open(QIODevice::WriteOnly));
 QVERIFY(other.save(&otherPng,"PNG"));
 const QByteArray otherBytes=otherPng.data();
 const QString distinct=dir.path()+"/embedded-distinct.mp3";
 QVERIFY(QFile::copy(fixture,distinct));
 {
  TagLibPath name(distinct);
  TagLib::FileStream stream(name.data(),false);
  QVERIFY(stream.isOpen());
  TagLib::MPEG::File file(&stream);
  auto *tag=file.ID3v2Tag(true);
  auto *frame=new TagLib::ID3v2::AttachedPictureFrame; // tag owns the frame
  frame->setMimeType(TagLib::String("image/png"));
  frame->setType(TagLib::ID3v2::AttachedPictureFrame::FrontCover);
  frame->setPicture(TagLib::ByteVector(otherBytes.data(),otherBytes.size()));
  tag->addFrame(frame);
  QVERIFY(file.save());
 }
 const QString firstStage=WindowsMediaIntegration::extractArtworkPng(mp3);
 const QString secondStage=WindowsMediaIntegration::extractArtworkPng(distinct);
 QVERIFY(!firstStage.isEmpty()&&!secondStage.isEmpty());
 QVERIFY(firstStage!=secondStage);
 QVERIFY(QFile::exists(firstStage)&&QFile::exists(secondStage));
}

void MediaIntegrationTest::artworkPublicationStagingAndUriReadability()
{
 QTemporaryDir dir;
 QVERIFY(dir.isValid());
 QDir().mkpath(dir.path()+"/plain");
 const QString media=wave(dir.path()+"/published.wav",2.0);
 QVERIFY(!media.isEmpty());
 QImage cover(400,400,QImage::Format_RGB32);
 cover.fill(QColor("#adf400"));
 QVERIFY(cover.save(dir.path()+"/cover.jpg"));
 MediaWindow window;
 window.create();
 window.setCurrent({{QStringLiteral("title"),QStringLiteral("Pub Alpha")},
                    {QStringLiteral("artist"),QStringLiteral("SonarD Artist")},
                    {QStringLiteral("album"),QStringLiteral("SonarD Album")}});
 AudioEngine audio(nullptr,true);
 {
  WindowsMediaIntegration integration(&window,&audio);
  audio.load(QUrl::fromLocalFile(media));
  QTRY_VERIFY_WITH_TIMEOUT(!audio.source().isEmpty(),10000);
  audio.play();
  QTRY_VERIFY_WITH_TIMEOUT(audio.playing(),10000);
  // The production track-change publication stages this track's artwork
  // (per-content target; identical bytes yield the identical path, so this
  // call is idempotent with what synchronize() already wrote).
  const QString staged=WindowsMediaIntegration::extractArtworkPng(media);
  QVERIFY(!staged.isEmpty());
  QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(staged),5000);
  const QImage stagedImage(staged);
  QVERIFY(!stagedImage.isNull());
  // Root-cause guard: RandomAccessStreamReference rejects file:// URIs
  // ("Only http, https, ms-appx and ms-appdata URI schemes are supported",
  // 0x80004001) — exactly why the flyout showed no cover. Production now
  // publishes the thumbnail through a StorageFile-backed reference; verify
  // that mechanism resolves and opens the staged PNG (shell-side fetch path).
  winrt::Windows::Storage::IStorageFile file{nullptr};
  QVERIFY(awaitOperation(winrt::Windows::Storage::StorageFile::GetFileFromPathAsync(winrt::hstring(QUrl::fromLocalFile(staged).toString().toStdWString())),5000,file));
  QVERIFY(file!=nullptr);
  const auto reference=winrt::Windows::Storage::Streams::RandomAccessStreamReference::CreateFromFile(file);
  winrt::Windows::Storage::Streams::IRandomAccessStreamWithContentType stream{nullptr};
  std::atomic<bool> opened{false};
  AsyncStatus finalStatus{AsyncStatus::Started};
  QString failure;
  reference.OpenReadAsync().Completed([&](auto const &info,AsyncStatus status){
   finalStatus=status;
   try{stream=info.GetResults();}
   catch(const winrt::hresult_error &error){failure=QString::fromWCharArray(error.message().c_str())+QStringLiteral(" (0x")+QString::number(quint32(error.code()),16)+QStringLiteral(")");}
   opened=true;});
  QElapsedTimer openClock;openClock.start();
  while(!opened.load()&&openClock.elapsed()<5000)QCoreApplication::processEvents(QEventLoop::AllEvents,50);
  QVERIFY2(opened.load(),"OpenReadAsync did not complete within 5 s");
  QVERIFY2(stream!=nullptr,qPrintable(failure.isEmpty()?QStringLiteral("status ")+QString::number(int(finalStatus)):failure));
  QVERIFY(stream.Size()>0);
  // Track change to a folder without artwork: the clear path yields empty,
  // so the flyout drops the previous cover instead of keeping it stale.
  const QString plain=wave(dir.path()+"/plain/second.wav",2.0);
  QVERIFY(!plain.isEmpty());
  QVERIFY(WindowsMediaIntegration::extractArtworkPng(plain).isEmpty());
  window.setCurrent({{QStringLiteral("title"),QStringLiteral("Pub Beta")},
                     {QStringLiteral("artist"),QStringLiteral("SonarD Artist")},
                     {QStringLiteral("album"),QStringLiteral("SonarD Album")}});
  audio.load(QUrl::fromLocalFile(plain));
  audio.play();
  QTRY_VERIFY_WITH_TIMEOUT(audio.playing(),10000);
 } // destructor: session teardown + staged artwork cleanup
 QVERIFY(true); // reaching here without crash is the assertion
}

void MediaIntegrationTest::trayLifecycleViaDesktopServices()
{
 MediaWindow window;
 window.create();
 window.setProperty("identity",QStringLiteral("sonar-media-test"));
 window.setProperty("gameMode",false);
 window.setProperty("closeToTray",false);
 {
  DesktopServices desktop(false);
  desktop.attach(&window);
  // Explorer needs a moment to bind the tray GUID; ensureTrayIcon is idempotent.
  QTRY_VERIFY_WITH_TIMEOUT(desktop.ensureTrayIcon(),8000);
  QTRY_VERIFY_WITH_TIMEOUT(desktop.trayReady(),8000);
  const QVariantMap diag=desktop.trayDiagnostics();
  QCOMPARE(diag.value("backend").toString(),QStringLiteral("Shell_NotifyIconW"));
  QCOMPARE(diag.value("registered").toBool(),true);
  QCOMPARE(diag.value("independentHost").toBool(),true);
  // Close-to-tray interception: the close event hides instead of quitting.
  window.setProperty("closeToTray",true);
  QCloseEvent close;
  QCoreApplication::sendEvent(&window,&close);
  QTRY_VERIFY_WITH_TIMEOUT(window.visibility()==QWindow::Hidden||window.visibility()==QWindow::Minimized,5000);
  // Tray/menu restore path brings the window back.
  desktop.showPlayer();
  QTRY_VERIFY_WITH_TIMEOUT(window.visibility()!=QWindow::Hidden&&window.visibility()!=QWindow::Minimized,5000);
  // Deregistration.
  desktop.hideTrayIcon();
  QTRY_VERIFY_WITH_TIMEOUT(!desktop.trayReady(),5000);
  QCOMPARE(desktop.trayDiagnostics().value("registered").toBool(),false);
 } // destructor hides the native tray; persistent=false wrote nothing
 QVERIFY(true);
}

QTEST_MAIN(MediaIntegrationTest)
#include "MediaIntegrationTest.moc"
#else
int main(int,char**){return 0;}
#endif