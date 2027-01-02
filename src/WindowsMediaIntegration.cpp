#include "WindowsMediaIntegration.h"
#ifdef Q_OS_WIN
#include "AudioEngine.h"
#include "TagLibPath.h"
#include <QCoreApplication>
#include <QPointer>
#include <QWindow>
#include <QDebug>
#include <QVariant>
#include <QJSValue>
#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <windows.h>
#include <shobjidl.h>
#include <string>
#include <atomic>
#include <roapi.h>
#include <systemmediatransportcontrolsinterop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
#include <taglib/fileref.h>
#include <taglib/tfilestream.h>
#include <taglib/tbytevector.h>
#if TAGLIB_MAJOR_VERSION >= 2
#include <taglib/tvariant.h>
#endif
#if TAGLIB_MAJOR_VERSION < 2
#include <taglib/mpegfile.h>
#include <taglib/wavfile.h>
#include <taglib/flacfile.h>
#include <taglib/vorbisfile.h>
#include <taglib/opusfile.h>
#include <taglib/mp4file.h>
#include <taglib/mp4tag.h>
#include <taglib/mp4coverart.h>
#include <taglib/attachedpictureframe.h>
#include <taglib/id3v2tag.h>
#endif
#include <QUrl>
#include <algorithm>
#include <cmath>

using namespace winrt::Windows::Media;
namespace {
bool dispatch(QWindow *window,const char *command){
 return window&&QMetaObject::invokeMethod(window,"mediaCommand",Q_ARG(QVariant,QVariant(QString::fromLatin1(command))),Q_ARG(QVariant,QVariant()));
}
// Windows.Foundation.TimeSpan is a 100 ns chrono duration; SMTC timelines use it.
winrt::Windows::Foundation::TimeSpan toTimeSpan(double seconds){
 return winrt::Windows::Foundation::TimeSpan{static_cast<int64_t>(std::llround(std::max(0.0,seconds)*1e7))};
}
// Per-content staging target. The shell fetches published thumbnails
// asynchronously and may keep the previous file open; a single stable name
// would turn remove/rewrite into a Windows sharing violation and silently
// clear the cover. The content hash gives every distinct artwork its own
// file (and URI) while identical artwork keeps one stable target.
QString artworkTargetPath(const QByteArray &png){
 return QDir::tempPath()+QStringLiteral("/sonar-smtc-artwork-")+QString::number(QCoreApplication::applicationPid())+QStringLiteral("-")+QString::fromLatin1(QCryptographicHash::hash(png,QCryptographicHash::Sha1).toHex().left(12))+QStringLiteral(".png");
}
// Unpackaged processes without an explicit AppUserModelID render as
// "Unknown app" in Windows shell surfaces (media flyout, notifications).
// The shell resolves the AppID's human-readable name from the registry
// DisplayName below (HKCU — no elevation needed).
constexpr wchar_t kAppModelId[]=L"Sonar.SonarPlayer";
constexpr wchar_t kAppDisplayName[]=L"Sonar";
} // namespace

void WindowsMediaIntegration::ensureAppIdentity(){
 const HRESULT identity=SetCurrentProcessExplicitAppUserModelID(kAppModelId);
 if(FAILED(identity))qWarning()<<"Failed to set the process AppUserModelID"<<Qt::hex<<quint32(identity);
 const std::wstring keyPath=std::wstring(L"Software\\Classes\\AppUserModelId\\")+kAppModelId;
 HKEY key=nullptr;
 const DWORD opened=RegCreateKeyExW(HKEY_CURRENT_USER,keyPath.c_str(),0,nullptr,0,KEY_SET_VALUE,nullptr,&key,nullptr);
 if(opened!=ERROR_SUCCESS){qWarning()<<"Failed to open the AppUserModelId registry key"<<Qt::hex<<quint32(opened);return;}
 const DWORD written=RegSetValueExW(key,L"DisplayName",0,REG_SZ,reinterpret_cast<const BYTE*>(kAppDisplayName),static_cast<DWORD>((wcslen(kAppDisplayName)+1)*sizeof(wchar_t)));
 RegCloseKey(key);
 if(written!=ERROR_SUCCESS)qWarning()<<"Failed to register the Sonar display name"<<Qt::hex<<quint32(written);
}
QString WindowsMediaIntegration::extractArtworkPng(const QString &mediaPath){
 if(mediaPath.isEmpty())return {};
 QFileInfo info(mediaPath);if(!info.isFile())return {};
 QImage image;
 {
  TagLibPath name(mediaPath);TagLib::FileStream stream(name.data(),true);TagLib::FileRef file(&stream,false);
  QList<TagLib::ByteVector> pictures;
  const auto appendPicture=[&](const TagLib::ByteVector &bytes){if(!bytes.isEmpty()&&bytes.size()<=16*1024*1024&&pictures.size()<8)pictures.append(bytes);};
#if TAGLIB_MAJOR_VERSION >= 2
  if(!file.isNull())for(const auto &picture:file.file()->complexProperties("PICTURE"))appendPicture(picture["data"].toByteVector());
#else
  if(!file.isNull()){
   TagLib::ID3v2::Tag *id3=nullptr;
   if(auto *mpeg=dynamic_cast<TagLib::MPEG::File*>(file.file()))id3=mpeg->ID3v2Tag();
   if(auto *wav=dynamic_cast<TagLib::RIFF::WAV::File*>(file.file()))id3=wav->ID3v2Tag();
   if(id3)for(auto *frame:id3->frameList("APIC"))if(auto *picture=dynamic_cast<TagLib::ID3v2::AttachedPictureFrame*>(frame))appendPicture(picture->picture());
   if(auto *flac=dynamic_cast<TagLib::FLAC::File*>(file.file()))for(auto *picture:flac->pictureList())appendPicture(picture->data());
   TagLib::Ogg::XiphComment *xiph=nullptr;
   if(auto *vorbis=dynamic_cast<TagLib::Ogg::Vorbis::File*>(file.file()))xiph=vorbis->tag();
   if(auto *opus=dynamic_cast<TagLib::Ogg::Opus::File*>(file.file()))xiph=opus->tag();
   if(xiph)for(auto *picture:xiph->pictureList())appendPicture(picture->data());
   if(auto *mp4=dynamic_cast<TagLib::MP4::File*>(file.file()))for(const auto &picture:mp4->tag()->item("covr").toCoverArtList())appendPicture(picture.data());
  }
#endif
  for(const auto &bytes:pictures){
   QByteArray data(bytes.data(),int(bytes.size()));QBuffer buffer(&data);buffer.open(QIODevice::ReadOnly);
   QImageReader reader(&buffer);reader.setAutoTransform(true);
   const auto original=reader.size();if(!original.isValid()||qint64(original.width())*original.height()>64000000)continue;
   reader.setScaledSize(original.scaled(512,512,Qt::KeepAspectRatio));image=reader.read();
   if(!image.isNull())break;
  }
 }
 // Same folder fallback as the UI artwork pipeline (ArtworkProvider).
 if(image.isNull())for(const auto &name:{QStringLiteral("cover.jpg"),QStringLiteral("folder.jpg"),QStringLiteral("cover.png"),QStringLiteral("folder.png")}){
  QImageReader reader(info.absolutePath()+"/"+name);const auto original=reader.size();if(!original.isValid()||qint64(original.width())*original.height()>64000000)continue;
  reader.setScaledSize(original.scaled(512,512,Qt::KeepAspectRatio));image=reader.read();if(!image.isNull())break;
 }
 if(image.isNull())return {};
 image=image.scaled(512,512,Qt::KeepAspectRatio,Qt::SmoothTransformation);
 QBuffer encoded;
 if(!encoded.open(QIODevice::WriteOnly)||!image.save(&encoded,"PNG"))return {};
 const QByteArray png=encoded.data();
 const QString target=artworkTargetPath(png);
 // Identical artwork keeps the same per-content target (no rewrite); new
 // artwork lands in a new file instead of racing the shell's open handle.
 if(!QFile::exists(target)){
  QFile output(target);
  if(!output.open(QIODevice::WriteOnly)||output.write(png)!=png.size())return {};
  output.close();
 }
 return target;
}
struct WindowsMediaIntegration::State {
 QPointer<QWindow> window;
 AudioEngine *audio;
 HRESULT initialized=RoInitialize(RO_INIT_SINGLETHREADED);
 SystemMediaTransportControls controls{nullptr};
 winrt::event_token token{};
 bool subscribed=false;
 QUrl source;
 QString title,artist,album;
 MediaPlaybackStatus status=MediaPlaybackStatus::Closed;
 double lastPublishedPosition=-1;
 // Bumped on every thumbnail request (publish or clear) so an in-flight
 // async publication can never overwrite a newer track or a clear.
 quint64 artworkSeq=0;
};
WindowsMediaIntegration::WindowsMediaIntegration(QWindow *window,AudioEngine *audio):m_state(std::make_unique<State>()){
 auto &s=*m_state;s.window=window;s.audio=audio;
 m_artworkAlive=std::make_shared<std::atomic<bool>>(true);
 // Shell identity first: the session must never be created by a process the
 // flyout cannot name (idempotent; main() also calls it once early).
 ensureAppIdentity();
 QCoreApplication::instance()->installNativeEventFilter(this);
 try{
  auto factory=winrt::get_activation_factory<SystemMediaTransportControls,ISystemMediaTransportControlsInterop>();
  winrt::check_hresult(factory->GetForWindow(reinterpret_cast<HWND>(window->winId()),winrt::guid_of<SystemMediaTransportControls>(),winrt::put_abi(s.controls)));
  const QPointer<QWindow> target=window;
  s.token=s.controls.ButtonPressed([target](auto const &,SystemMediaTransportControlsButtonPressedEventArgs const &args){
   const char *command=nullptr;
   switch(args.Button()){
    case SystemMediaTransportControlsButton::Play:command="Play";break;
    case SystemMediaTransportControlsButton::Pause:command="Pause";break;
    case SystemMediaTransportControlsButton::Stop:command="Stop";break;
    case SystemMediaTransportControlsButton::Next:command="Next";break;
    case SystemMediaTransportControlsButton::Previous:command="Previous";break;
    default:return;
   }
   // SMTC callbacks run on a worker; all QML access belongs to the Qt UI thread.
   if(target)QMetaObject::invokeMethod(target.data(),[target,command]{dispatch(target.data(),command);},Qt::QueuedConnection);
  });s.subscribed=true;
  s.controls.IsPlayEnabled(true);s.controls.IsPauseEnabled(true);s.controls.IsStopEnabled(true);
  s.controls.IsNextEnabled(true);s.controls.IsPreviousEnabled(true);
 }catch(const winrt::hresult_error &error){qWarning()<<"Windows media session unavailable; using app commands"<<Qt::hex<<error.code().value;s.controls=nullptr;}
 connect(audio,&AudioEngine::changed,this,[this]{synchronize();});
 connect(audio,&AudioEngine::metadataChanged,this,[this]{synchronize();});
 synchronize();
}
WindowsMediaIntegration::~WindowsMediaIntegration(){
 // Invalidate any in-flight async thumbnail publication before teardown.
 if(m_artworkAlive)*m_artworkAlive=false;
 QCoreApplication::instance()->removeNativeEventFilter(this);
 auto &s=*m_state;
 try{if(s.controls){if(s.subscribed)s.controls.ButtonPressed(s.token);s.controls.IsEnabled(false);}}catch(const winrt::hresult_error &){}
 s.controls=nullptr;if(SUCCEEDED(s.initialized))RoUninitialize();
 // Remove every staged artwork file of this process (per-content names and
 // any legacy stable-name file left by earlier runs).
 const QDir temp(QDir::tempPath());
 const QStringList leftovers=temp.entryList(QStringList()<<QStringLiteral("sonar-smtc-artwork-")+QString::number(QCoreApplication::applicationPid())+QStringLiteral("*.png"),QDir::Files);
 for(const QString &leftover:leftovers)QFile::remove(temp.filePath(leftover));
}
bool WindowsMediaIntegration::hasSystemSession() const{return bool(m_state->controls);}
// Publishes a staged artwork PNG as the session thumbnail. StorageFile
// lookup is async (and its completion runs off the UI thread), so the actual
// DisplayUpdater call is queued back through the window seam — the same
// pattern the ButtonPressed handler uses. The sequence token drops stale
// publications when a newer track or a clear supersedes them.
void WindowsMediaIntegration::publishArtwork(const QString &artworkPath){
 auto &s=*m_state;if(!s.controls||!m_artworkAlive)return;
 const quint64 seq=++s.artworkSeq;
 auto controls=s.controls;
 const QPointer<QWindow> target=s.window;
 const std::shared_ptr<std::atomic<bool>> alive=m_artworkAlive;
 const winrt::hstring path(QUrl::fromLocalFile(artworkPath).toString().toStdWString());
 winrt::Windows::Storage::StorageFile::GetFileFromPathAsync(path).Completed(
  [this,controls,target,alive,seq](auto const &info,winrt::Windows::Foundation::AsyncStatus status){
   if(!*alive)return;
   winrt::Windows::Storage::IStorageFile file{nullptr};
   if(status==winrt::Windows::Foundation::AsyncStatus::Completed){
    try{file=info.GetResults();}
    catch(const winrt::hresult_error &error){qWarning()<<"Windows media thumbnail file lookup failed"<<Qt::hex<<error.code().value;}
   }
   if(!target)return;
   QMetaObject::invokeMethod(target.data(),[this,controls,file,seq,alive]{
    if(!*alive)return;
    auto &state=*m_state;
    if(!state.controls||state.artworkSeq!=seq)return; // superseded track/clear
    try{
     auto updater=state.controls.DisplayUpdater();
     updater.Type(MediaPlaybackType::Music);
     auto music=updater.MusicProperties();
     music.Title(winrt::hstring(state.title.toStdWString()));
     music.Artist(winrt::hstring(state.artist.toStdWString()));
     music.AlbumTitle(winrt::hstring(state.album.toStdWString()));
     updater.Thumbnail(file?winrt::Windows::Storage::Streams::RandomAccessStreamReference::CreateFromFile(file):nullptr);
     updater.Update();
    }catch(const winrt::hresult_error &error){qWarning()<<"Windows media thumbnail publication failed"<<Qt::hex<<error.code().value;}
   },Qt::QueuedConnection);
  });
}
void WindowsMediaIntegration::synchronize(){
 auto &s=*m_state;if(!s.controls||!s.window)return;
 try{
  const bool available=!s.audio->source().isEmpty();s.controls.IsEnabled(available);
  const auto status=!available?MediaPlaybackStatus::Closed:s.audio->loading()?MediaPlaybackStatus::Changing:s.audio->playing()?MediaPlaybackStatus::Playing:MediaPlaybackStatus::Paused;
  if(status!=s.status){s.controls.PlaybackStatus(status);s.status=status;s.lastPublishedPosition=-1;}
  const auto value=s.window->property("current");
  const auto current=value.metaType()==QMetaType::fromType<QJSValue>()?value.value<QJSValue>().toVariant().toMap():value.toMap();
  const auto title=current.value("title").toString(),artist=current.value("artist").toString(),album=current.value("album").toString();
  if(available&&(s.source!=s.audio->source()||s.title!=title||s.artist!=artist||s.album!=album)){
   auto updater=s.controls.DisplayUpdater();updater.Type(MediaPlaybackType::Music);
   auto music=updater.MusicProperties();music.Title(winrt::hstring(title.toStdWString()));music.Artist(winrt::hstring(artist.toStdWString()));music.AlbumTitle(winrt::hstring(album.toStdWString()));
   // Artwork-less tracks clear a stale thumbnail synchronously here. Tracks
   // with artwork publish through publishArtwork(): RandomAccessStreamReference
   // rejects file:// URIs ("Only http, https, ms-appx and ms-appdata URI
   // schemes are supported", 0x80004001 — the reason the flyout showed no
   // cover), so the thumbnail must go through a StorageFile-backed reference.
   const QString artwork=extractArtworkPng(s.audio->source().toLocalFile());
   if(artwork.isEmpty())updater.Thumbnail(nullptr);
   updater.Update();
   if(!artwork.isEmpty())publishArtwork(artwork);
   // Seed the timeline so the flyout shows the duration immediately.
   auto publishTimeline=[&](double position,double duration){
    SystemMediaTransportControlsTimelineProperties props;
    props.Position(toTimeSpan(position));
    if(duration>0){props.EndTime(toTimeSpan(duration));props.MaxSeekTime(toTimeSpan(duration));}
    s.controls.UpdateTimelineProperties(props);
   };
   publishTimeline(s.audio->position(),s.audio->duration());
   s.source=s.audio->source();s.title=title;s.artist=artist;s.album=album;s.lastPublishedPosition=s.audio->position();
  }else if(!available&&!s.source.isEmpty()){
   // Session teardown: drop the stale artwork so the flyout never shows an old cover.
   ++s.artworkSeq; // invalidate any in-flight thumbnail publication
   auto updater=s.controls.DisplayUpdater();updater.Thumbnail(nullptr);updater.Update();
   s.source.clear();s.lastPublishedPosition=-1;
  }else if(available&&status==MediaPlaybackStatus::Playing){
   // Throttled position for the flyout progress bar; AudioEngine::changed
   // fires up to 125 Hz while playing, so only ~0.4 s steps are published.
   const auto position=s.audio->position();
   if(s.lastPublishedPosition<0||std::abs(position-s.lastPublishedPosition)>=0.4){
    SystemMediaTransportControlsTimelineProperties props;
    props.Position(toTimeSpan(position));
    if(s.audio->duration()>0){props.EndTime(toTimeSpan(s.audio->duration()));props.MaxSeekTime(toTimeSpan(s.audio->duration()));}
    s.controls.UpdateTimelineProperties(props);
    s.lastPublishedPosition=position;
   }
  }
 }catch(const winrt::hresult_error &error){qWarning()<<"Windows media session update failed"<<Qt::hex<<error.code().value;}
}
bool WindowsMediaIntegration::nativeEventFilter(const QByteArray &type,void *message,qintptr *result){
 if((type!="windows_generic_MSG"&&type!="windows_dispatcher_MSG")||!m_state->window)return false;
 auto *msg=static_cast<MSG*>(message);
 if(msg->message!=WM_APPCOMMAND||msg->hwnd!=reinterpret_cast<HWND>(m_state->window->winId()))return false;
 const char *command=nullptr;
 switch(HIWORD(msg->lParam)&0x0fff){
  case APPCOMMAND_MEDIA_PLAY_PAUSE:command="PlayPause";break;
  case APPCOMMAND_MEDIA_NEXTTRACK:command="Next";break;
  case APPCOMMAND_MEDIA_PREVIOUSTRACK:command="Previous";break;
  case APPCOMMAND_MEDIA_STOP:command="Stop";break;
  case APPCOMMAND_MEDIA_PLAY:command="Play";break;
  case APPCOMMAND_MEDIA_PAUSE:command="Pause";break;
  default:return false;
 }
 const bool handled=dispatch(m_state->window,command);if(handled)*result=TRUE;return handled;
}
#endif
