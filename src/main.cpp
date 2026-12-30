#include "SessionQueue.h"
#include "ArtworkProvider.h"
#include "DesktopToolTip.h"
#include "UpdateService.h"
#include "UpdateHandoff.h"
#include "ProfilePaths.h"
#include <QApplication>
#include "DesktopServices.h"
#include "WindowsMediaIntegration.h"
#include "StartupIntro.h"
#if SONAR_ENABLE_MPRIS
#include "MprisService.h"
#endif
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QIcon>
#include <QStandardPaths>
#include "Catalog.h"
#include "AudioEngine.h"
#include "ProjectMView.h"
#include <QSurfaceFormat>
#include <QQuickWindow>
#include "LocalLyrics.h"
#include "ListeningStats.h"
#include "EasterEggController.h"
#include "DiscordRichPresence.h"
#include <cmath>
#include <QTimer>
#include <QThread>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUrl>
#include <QVariantList>
#if SONAR_ENABLE_MPRIS
#include <QDBusInterface>
#endif
#include <QCryptographicHash>
#include <QSettings>
int main(int argc,char **argv) {
 QQuickWindow::setDefaultAlphaBuffer(true);
#if SONAR_ENABLE_PROJECTM
#if SONAR_PROJECTM_MODERN
 QSurfaceFormat format;format.setVersion(3,3);format.setProfile(QSurfaceFormat::CoreProfile);format.setDepthBufferSize(24);format.setStencilBufferSize(8);format.setAlphaBufferSize(8);QSurfaceFormat::setDefaultFormat(format);
#else
 QSurfaceFormat format;format.setVersion(2,1);format.setProfile(QSurfaceFormat::CompatibilityProfile);format.setDepthBufferSize(24);format.setStencilBufferSize(8);format.setAlphaBufferSize(8);QSurfaceFormat::setDefaultFormat(format);
#endif
 QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
#endif
 QApplication app(argc,argv);
#ifdef Q_OS_WIN
 // Shell identity before any window or SMTC session exists: the media flyout
 // resolves the app name from the process AppUserModelID (registry
 // DisplayName), never from track metadata.
 WindowsMediaIntegration::ensureAppIdentity();
#endif
 app.setApplicationName("SonarModern"); app.setApplicationDisplayName("Sonar"); app.setDesktopFileName("SonarModern"); app.setOrganizationName("SonarModern");
 const QString profile=qEnvironmentVariable("SONAR_MODERN_PROFILE_DIR");
 if(!profile.isEmpty()){
  const QString settings=QDir(profile).absoluteFilePath("settings");
  if(!QDir().mkpath(settings)){qWarning("Cannot create isolated profile.");return 1;}
  QSettings::setDefaultFormat(QSettings::IniFormat);
  QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,settings);
 }
 app.setWindowIcon(QIcon(":/references/icons-modes/sonar-brand-unified.png"));
 QQuickStyle::setStyle("Basic");
 qmlRegisterType<SessionQueue>("Sonar",1,0,"SessionQueue");
 qmlRegisterType<UpdateService>("Sonar",1,0,"UpdateService");
 qmlRegisterUncreatableType<DesktopToolTip>("Sonar",1,0,"DesktopToolTip","Attached tooltip properties");
 qmlRegisterType<ProjectMView>("Sonar",1,0,"ProjectMView");
 qmlRegisterType<ListeningStats>("Sonar",1,0,"ListeningStats");
 qmlRegisterType<EasterEggController>("Sonar",1,0,"EasterEggController");
 qmlRegisterType<LocalLyrics>("Sonar",1,0,"LocalLyrics");
 // Reserve the instance before opening SQLite, including concurrent launches.
#ifdef Q_OS_WIN
 const QString runtime=sonarPath(QStandardPaths::AppLocalDataLocation)+"/runtime";
 const QString endpoint="sonar-modern-player-"+QString::fromLatin1(QCryptographicHash::hash(runtime.toUtf8(),QCryptographicHash::Sha256).toHex().left(24));
#else
 const QString runtime=sonarPath(QStandardPaths::RuntimeLocation);
 // Unix socket paths have a small byte limit. Keep isolated profiles in
 // arbitrary directories while placing only their socket in the user runtime.
 const QString socketRoot=QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
 const QString endpoint=socketRoot+"/sonar-modern-"+QString::fromLatin1(QCryptographicHash::hash(runtime.toUtf8(),QCryptographicHash::Sha256).toHex().left(24));
#endif
 if(runtime.isEmpty()||!QDir().mkpath(runtime)){qWarning("Cannot create Sonar runtime directory.");return 1;}
 QLockFile instanceLock(runtime+"/sonar-modern-player.lock");
 if(!instanceLock.tryLock(0)){
  // Windows file associations: a second launch carrying audio file paths
  // (Explorer "Open with" / "Open") forwards them to the running instance
  // over the existing socket instead of only raising its window.
  QStringList openFiles;
  for(const auto &argument:app.arguments().mid(1)){
   if(argument.startsWith(QLatin1Char('-')))continue;
   const QFileInfo info(argument);
   if(info.isFile())openFiles<<info.absoluteFilePath();
  }
  QLocalSocket client;
  for(int attempt=0;attempt<20;++attempt){client.abort();client.connectToServer(endpoint);if(client.waitForConnected(100))break;QThread::msleep(100);}
  if(client.state()!=QLocalSocket::ConnectedState){qWarning("Sonar is already starting or running.");return 0;}
  if(openFiles.isEmpty())client.write("raise");
  else{QJsonArray files;for(const auto &path:openFiles)files.append(path);client.write("open\n"+QJsonDocument(files).toJson(QJsonDocument::Compact));}
  client.waitForBytesWritten(1000);return 0;
 }
#if SONAR_ENABLE_MPRIS
 QDBusInterface existing("org.mpris.MediaPlayer2.sonar_modern","/org/mpris/MediaPlayer2","org.mpris.MediaPlayer2",QDBusConnection::sessionBus());
 if(existing.isValid()){existing.call("Raise");return 0;}
#endif
 QLocalServer::removeServer(endpoint);QLocalServer instanceServer;
 if(!instanceServer.listen(endpoint)){qWarning("Cannot create Sonar instance socket.");return 1;}
#ifdef Q_OS_WIN
 // F5 startup validation: the instance lock is held, so this process IS the
 // single running application. If the update helper is waiting for a startup
 // confirmation of exactly this version, confirm it now (atomic file inside
 // the transaction directory). Silent no-op when no transaction is pending;
 // never fatal to startup.
 {QString confirmError;UpdateHandoff::confirmStartupIfPending(&confirmError);}
#endif
 const bool demo=app.arguments().contains("--demo");
 Catalog catalog(nullptr,demo,demo?QString():sonarPath(QStandardPaths::AppDataLocation)+"/library.sqlite");
 AudioEngine audio;
 QObject::connect(&audio,&AudioEngine::metadataChanged,&catalog,[&]{catalog.updateMetadata(audio.source(),audio.metadata());});
 QObject::connect(&audio,&AudioEngine::durationChanged,&catalog,[&]{if(audio.duration()>0)catalog.updateMetadata(audio.source(),{{"seconds",int(std::ceil(audio.duration()))}});});
 DesktopServices desktop;
 DiscordRichPresence discordPresence(QStringLiteral(SONAR_DISCORD_APPLICATION_ID));
 QQmlApplicationEngine engine;
 engine.addImageProvider("artwork",new ArtworkProvider);
 engine.rootContext()->setContextProperty("catalog", &catalog);
 engine.rootContext()->setContextProperty("audioEngine", &audio);
 engine.rootContext()->setContextProperty("desktop", &desktop);
 engine.rootContext()->setContextProperty("discordPresence", &discordPresence);
 engine.setInitialProperties({{"startupHidden",true}});
 engine.load(QUrl("qrc:/qml/Main.qml"));
 if(engine.rootObjects().isEmpty())return 1;
 auto *window=qobject_cast<QWindow*>(engine.rootObjects().first());
 desktop.attach(window);
 StartupIntro intro;
 if(!app.arguments().contains("--start-minimized")){
  if(window->property("lite").toBool())desktop.showPlayer();
  else intro.start(window,desktop.read("reducedMotion",false).toBool(),window->property("soundVolume").toDouble()/100.0);
 }
 // Windows file-association support: audio file paths arrive either as
 // arguments of this process at startup (first launch through "Open with")
 // or forwarded by a second instance over the socket ("open\n" + JSON array
 // of paths). Both funnel into Main.qml's playDroppedFiles — the same
 // queue-replacement path drag-and-drop uses, which preserves order, filters
 // unsupported/invalid files and never crashes on them — once the catalog is
 // ready. The plain second-instance raise behaviour is unchanged.
 QStringList pendingOpenFiles;
 for(const auto &argument:app.arguments().mid(1)){
  if(argument.startsWith(QLatin1Char('-')))continue;
  const QFileInfo info(argument);
  if(info.isFile())pendingOpenFiles<<info.absoluteFilePath();
 }
 QTimer openTimer;openTimer.setInterval(250);
 QObject::connect(&openTimer,&QTimer::timeout,&desktop,[&]{
  if(pendingOpenFiles.isEmpty()||!catalog.libraryReady()||catalog.scanning())return;
  QVariantList files;for(const auto &path:pendingOpenFiles)files.append(QUrl::fromLocalFile(path));
  QMetaObject::invokeMethod(window,"playDroppedFiles",Q_ARG(QVariant,QVariant::fromValue(files)));
  desktop.showPlayer();pendingOpenFiles.clear();openTimer.stop();
 });
 if(!pendingOpenFiles.isEmpty())openTimer.start();
 auto raisePending=[&]{while(auto *client=instanceServer.nextPendingConnection()){
  client->waitForReadyRead(200);
  const QByteArray payload=client->readAll();
  if(payload.startsWith("open\n")){
   const auto document=QJsonDocument::fromJson(payload.mid(5));
   if(document.isArray())for(const auto &value:document.array()){
    const QFileInfo info(value.toString());
    if(info.isFile()&&!pendingOpenFiles.contains(info.absoluteFilePath()))pendingOpenFiles<<info.absoluteFilePath();
   }
   if(!pendingOpenFiles.isEmpty())openTimer.start();
  }
  intro.finish();desktop.showPlayer();client->disconnectFromServer();client->deleteLater();
 }};
 QObject::connect(&instanceServer,&QLocalServer::newConnection,&desktop,raisePending);
 QTimer::singleShot(0,&desktop,raisePending);
 // A desktop without a tray must never leave the player inaccessible.
 if(app.arguments().contains("--start-minimized")){
  QTimer::singleShot(0,window,[window,&desktop]{if(desktop.trayAvailable())window->hide();else window->showMinimized();});
 }
#if SONAR_ENABLE_MPRIS
 MprisService media(qobject_cast<QWindow*>(engine.rootObjects().first()),&audio);
#endif
#ifdef Q_OS_WIN
 WindowsMediaIntegration windowsMedia(window,&audio);
#endif
 const int result=app.exec();
 QMetaObject::invokeMethod(window,"savePlaybackSession");
 return result;
}
