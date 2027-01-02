#include "DesktopServices.h"
#include "LauncherIcon.h"
#include <QMutex>
#include <QMutexLocker>
#ifdef Q_OS_WIN
#include "WindowsTrayIcon.h"
#include <windows.h>
#endif
#include "ProfileSettings.h"
#include "ProfilePaths.h"
#include "PresetStore.h"
#include "ProjectMPaths.h"
#include "PlaylistFile.h"
#include <QApplication>
#include <QFile>
#include <QScreen>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QBitmap>
#include <QRegion>
#include <QLibraryInfo>
#include <QLocale>
#include <QCloseEvent>
#include <QIcon>
#include <QPainterPath>
#include <cmath>
#include <algorithm>
#include <QJSEngine>
#include <QQmlEngine>
#include <QQuickItem>
#include <QCursor>
#include <functional>
#include <utility>
#include <QFileDialog>
#include <QSaveFile>
#include <QCryptographicHash>
#include <QDebug>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QUrlQuery>
#include <QStandardPaths>
// Own file writes on one thread. A single mailbox coalesces slider/history bursts
// even while the destination is slow; the GUI reads its authoritative session map.
class SettingsWriter:public QObject {
public:
 SettingsWriter(QString path,QSettings::Format format,std::function<void(QString)> failure):m_path(std::move(path)),m_format(format),m_failure(std::move(failure)){}
 void enqueue(QVariantMap values,bool reset){
  QMutexLocker lock(&m_mutex);if(reset){m_pending.clear();m_reset=true;}for(auto it=values.begin();it!=values.end();++it)m_pending[it.key()]=it.value();
  if(!m_scheduled){m_scheduled=true;QMetaObject::invokeMethod(this,[this]{drain();},Qt::QueuedConnection);}
 }
 void drain(){
  for(;;){
   QVariantMap values;bool reset;
   {QMutexLocker lock(&m_mutex);if(m_pending.isEmpty()&&!m_reset){m_scheduled=false;return;}values=std::move(m_pending);m_pending.clear();reset=std::exchange(m_reset,false);}
   if(!m_store)m_store=std::make_unique<QSettings>(m_path,m_format);
   const bool malformed=m_store->status()==QSettings::FormatError;
   if(reset&&!malformed)m_store->remove("interface");
   if(!malformed)for(auto it=values.begin();it!=values.end();++it)m_store->setValue("interface/"+it.key(),it.value());
   if(!malformed)m_store->sync();
   if(m_store->status()!=QSettings::NoError){
    {QMutexLocker lock(&m_mutex);for(auto it=values.begin();it!=values.end();++it)if(!m_pending.contains(it.key()))m_pending[it.key()]=it.value();m_reset=m_reset||reset;m_scheduled=false;}
    m_store.reset();m_failure("Não foi possível salvar as preferências.");return;
   }
   m_failure("");
  }
 }
private:
 QMutex m_mutex;QVariantMap m_pending;bool m_reset=false,m_scheduled=false;
 QString m_path;QSettings::Format m_format;std::function<void(QString)> m_failure;std::unique_ptr<QSettings> m_store;
};
DesktopServices::DesktopServices(bool persistent,QObject *parent):QObject(parent),m_persistent(persistent),m_settings(QSettings::defaultFormat(),QSettings::UserScope,"SonarModern","SonarModern") {
 const bool isolatedTest=qEnvironmentVariableIsSet("SONAR_TEST_ISOLATED_SETTINGS");
 if(isolatedTest||!qEnvironmentVariable("SONAR_MODERN_PROFILE_DIR").isEmpty())m_settings.setFallbacksEnabled(false);
#ifdef Q_OS_WIN
 if(persistent&&!isolatedTest&&m_settings.format()==QSettings::IniFormat&&!QFileInfo::exists(m_settings.fileName())){
  QSettings legacy(QSettings::NativeFormat,QSettings::UserScope,"SonarModern","SonarModern");
  migrateLegacyPreferences(legacy,m_settings);
 }
#endif
 m_settings.beginGroup("interface");for(const auto &key:m_settings.allKeys())m_values[key]=m_settings.value(key);m_settings.endGroup();
 m_settingsTimer.setSingleShot(true);m_settingsTimer.setInterval(250);connect(&m_settingsTimer,&QTimer::timeout,this,&DesktopServices::submitSettings);
 setLanguage(read("language","en").toString());
 QPalette palette;
 palette.setColor(QPalette::Window,QColor("#101c13"));palette.setColor(QPalette::WindowText,QColor("#e5ecdf"));
 palette.setColor(QPalette::Base,QColor("#070e0a"));palette.setColor(QPalette::Text,QColor("#e5ecdf"));
 palette.setColor(QPalette::Button,QColor("#283323"));palette.setColor(QPalette::ButtonText,QColor("#e5ecdf"));
 palette.setColor(QPalette::Highlight,QColor("#adf400"));palette.setColor(QPalette::HighlightedText,QColor("#10170b"));
 palette.setColor(QPalette::PlaceholderText,QColor("#aebda4"));qApp->setPalette(palette);
 m_menu.addAction(text("Mostrar Sonar"),this,&DesktopServices::showPlayer);
 m_menu.addAction(text("Reproduzir / pausar"),this,[this]{if(m_window)QMetaObject::invokeMethod(m_window,"togglePlayback");});
 m_menu.addSeparator();m_menu.addAction(text("Sair do Sonar"),this,&DesktopServices::quit);
 m_tray.setParent(this);
 m_tray.setContextMenu(&m_menu);m_tray.setToolTip("Sonar");
 connect(&m_tray,&QSystemTrayIcon::activated,this,&DesktopServices::activateTray);
 m_trayWatch.setInterval(1500);
 connect(&m_trayWatch,&QTimer::timeout,this,[this]{
  const bool available=trayAvailable(),ready=trayReady();
  if(available!=m_lastTrayAvailable||ready!=m_lastTrayReady){m_lastTrayAvailable=available;m_lastTrayReady=ready;emit trayStateChanged();}
  // A lost Explorer/tray registration must never strand a hidden, playing window.
  if(m_window&&m_window->visibility()==QWindow::Hidden&&m_window->property("closeToTray").toBool()&&!ready)m_window->showMinimized();
 });
 m_trayWatch.start();
}
DesktopServices::~DesktopServices(){flushSettings();if(m_settingsWriter){m_settingsThread.quit();m_settingsThread.wait();}if(m_popupMenu)delete m_popupMenu.data();qApp->removeNativeEventFilter(this);}
void DesktopServices::setSnapEnabled(QWindow *window,bool enabled){
#ifdef Q_OS_WIN
 if(!window)return;const auto handle=reinterpret_cast<HWND>(window->winId());m_snapHandle=handle;
 const LONG_PTR bits=WS_THICKFRAME|WS_CAPTION|WS_MAXIMIZEBOX|WS_MINIMIZEBOX|WS_SYSMENU;
 const auto old=GetWindowLongPtrW(handle,GWL_STYLE),style=enabled?(old|bits):(old&~bits);
 if(old!=style){SetWindowLongPtrW(handle,GWL_STYLE,style);SetWindowPos(handle,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);}
#else
 Q_UNUSED(window);Q_UNUSED(enabled);
#endif
}
bool DesktopServices::nativeEventFilter(const QByteArray &,void *message,qintptr *result){
#ifdef Q_OS_WIN
 const auto *msg=static_cast<MSG*>(message);
 if(m_window&&msg->hwnd==m_snapHandle&&msg->message==WM_NCCALCSIZE){*result=0;return true;}
#else
 Q_UNUSED(message);Q_UNUSED(result);
#endif
 return false;
}
QString DesktopServices::manifestoUrl() const {
 QString value=qEnvironmentVariable("SONAR_MANIFESTO_URL").trimmed();
 if(value.isEmpty()){
  QFile file(QCoreApplication::applicationDirPath()+"/data/manifesto-url.txt");
  if(file.open(QIODevice::ReadOnly) && file.size()<=4096)value=QString::fromUtf8(file.readAll()).trimmed();
 }
 if(value.isEmpty())value=QStringLiteral("https://sonar-music.pages.dev/manifesto/");
 const QUrl url(value,QUrl::StrictMode);
 if(!url.isValid()||url.scheme()!=QStringLiteral("https")||url.host().isEmpty()||!url.userInfo().isEmpty())return {};
 return url.toString(QUrl::FullyEncoded);
}
QString DesktopServices::manifestoText() const {
 QFile file(QStringLiteral(":/assets/manifesto.md"));
 if(!file.open(QIODevice::ReadOnly))return text("Manifesto unavailable.");
 return QString::fromUtf8(file.readAll());
}
void DesktopServices::showPlayer(){if(!m_window)return;if(m_window->visibility()==QWindow::Minimized)m_window->showNormal();else m_window->show();m_window->raise();m_window->requestActivate();}
void DesktopServices::activateTray(QSystemTrayIcon::ActivationReason reason){
 // Some StatusNotifier hosts report two Trigger events, never DoubleClick.
 if(reason==QSystemTrayIcon::DoubleClick){m_trayClick.invalidate();showPlayer();}
 else if(reason==QSystemTrayIcon::Trigger){m_trayClick.invalidate();showPlayer();}
 else m_trayClick.invalidate();
}
QVariant DesktopServices::read(const QString &key,const QVariant &fallback) const {const auto value=m_persistent?m_values.value(key,fallback):fallback;return fallback.metaType().id()==QMetaType::Bool?QVariant(value.toBool()):value;}
void DesktopServices::write(const QString &key,const QVariant &value){
 if(!m_persistent)return;
 // Detach JavaScript values at the GUI boundary before they reach another thread.
 const auto stored=value.metaType()==QMetaType::fromType<QJSValue>()?value.value<QJSValue>().toVariant():value;
 if(m_values.contains(key)&&m_values.value(key)==stored)return;
 if(key=="exploreCovers"){
  const auto covers=stored.toMap();QStringList sources;int sharedSources=0;
  for(auto it=covers.cbegin();it!=covers.cend();++it){const auto source=it.value().toString();if(source.isEmpty())continue;if(sources.contains(source))++sharedSources;else sources.append(source);}
  qInfo().noquote()<<"[Sonar] Saving playlist artwork settings:"<<covers.size()<<"entries,"<<sources.size()<<"unique image sources,"<<sharedSources<<"reused image source(s). Paths omitted.";
 }
 m_values[key]=stored;m_dirtySettings[key]=stored;m_settingsTimer.start();
}
void DesktopServices::ensureSettingsWriter(){
 if(!m_settingsWriter){
  m_settingsWriter=new SettingsWriter(m_settings.fileName(),m_settings.format(),[this](QString error){QMetaObject::invokeMethod(this,[this,error]{if(m_settingsError!=error){m_settingsError=error;emit settingsErrorChanged();}},Qt::QueuedConnection);});
  m_settingsWriter->moveToThread(&m_settingsThread);connect(&m_settingsThread,&QThread::finished,m_settingsWriter,&QObject::deleteLater);m_settingsThread.setObjectName("SonarPreferences");m_settingsThread.start();
 }
}
void DesktopServices::submitSettings(){
 m_settingsTimer.stop();if(!m_persistent||(m_dirtySettings.isEmpty()&&!m_resetSettings))return;
 ensureSettingsWriter();
 m_settingsWriter->enqueue(std::move(m_dirtySettings),std::exchange(m_resetSettings,false));m_dirtySettings.clear();
}
void DesktopServices::flushSettings(){submitSettings();if(m_settingsWriter)QMetaObject::invokeMethod(m_settingsWriter,[this]{m_settingsWriter->drain();},Qt::BlockingQueuedConnection);}
void DesktopServices::reset(){if(m_persistent){m_values.clear();m_dirtySettings.clear();m_resetSettings=true;m_settingsTimer.start();}setLanguage("en");}
void DesktopServices::hideTrayIcon(){
#ifdef Q_OS_WIN
 if(m_nativeTray)m_nativeTray->hide();
#endif
 m_tray.hide();emit trayStateChanged();
}
void DesktopServices::quit(){hideTrayIcon();qApp->quit();}
bool DesktopServices::trayAvailable() const {return QSystemTrayIcon::isSystemTrayAvailable();}
bool DesktopServices::trayReady() const {
#ifdef Q_OS_WIN
 return m_nativeTray&&m_nativeTray->ready();
#else
 return trayAvailable()&&m_tray.isVisible()&&!m_tray.icon().isNull();
#endif
}
bool DesktopServices::ensureTrayIcon(){
 if(m_tray.icon().isNull())updateIcon(m_window?m_window->property("identity").toString():QString());
#ifdef Q_OS_WIN
 if(!m_nativeTray){m_nativeTray=std::make_unique<WindowsTrayIcon>(&m_menu,[this]{showPlayer();});m_nativeTray->setIcon(m_tray.icon());}
 m_nativeTray->show();
#else
 if(trayAvailable()){
  if(!m_tray.isVisible())m_tray.show();
 }
#endif
 emit trayStateChanged();return trayReady();
}
QVariantMap DesktopServices::trayDiagnostics() const{
#ifdef Q_OS_WIN
 return m_nativeTray?m_nativeTray->diagnostics():QVariantMap{{"backend","uninitialized"},{"ready",false}};
#else
 return {{"backend","QSystemTrayIcon"},{"ready",trayReady()}};
#endif
}
void DesktopServices::updateIcon(const QString &file){
 Q_UNUSED(file);
 const QIcon launcher(":/references/icons-modes/sonar-brand-unified.png");
 const QIcon icon=launcher;
 m_tray.setIcon(icon);QApplication::setWindowIcon(icon);if(m_window)m_window->setIcon(icon);
#ifdef Q_OS_LINUX
 // The pinned launcher has one identity; only the tray/window follow the theme.
 // Rewrite once per launch to migrate the previous themed user override.
 if(m_persistent&&!m_launcherIconScheduled){
  m_launcherIconScheduled=true;
  const auto profile=qEnvironmentVariable("SONAR_MODERN_PROFILE_DIR");
  const auto root=profile.isEmpty()?QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation):QDir(profile).absoluteFilePath("desktop-data");
  QFile templateFile(":/packaging/SonarModern.desktop");templateFile.open(QIODevice::ReadOnly);const auto desktopTemplate=templateFile.readAll();
  const auto image=launcher.pixmap(256,256).toImage().scaled(256,256,Qt::KeepAspectRatio,Qt::SmoothTransformation);
  ensureSettingsWriter();QMetaObject::invokeMethod(m_settingsWriter,[this,root,desktopTemplate,image]{
   const auto error=LauncherIcon::update(root,desktopTemplate,image);
   QMetaObject::invokeMethod(this,[this,error]{if(!error.isEmpty())m_launcherIconScheduled=false;if(m_launcherIconError!=error){m_launcherIconError=error;emit launcherIconErrorChanged();}},Qt::QueuedConnection);
  },Qt::QueuedConnection);
 }
#endif
#ifdef Q_OS_WIN
 if(m_nativeTray)m_nativeTray->setIcon(icon);
#endif
}
void DesktopServices::setRoundedWindowMask(QWindow *window,qreal radius) const {
 if(!window)return;
#ifdef Q_OS_LINUX
 // X11 can retain an obsolete bounding shape after compositor-driven tiling.
 // Regular windows use the visual QML mask; only game/skin windows need input shapes.
 window->setMask(QRegion());return;
#endif
 if(radius<=0){window->setMask(QRegion());return;}
 // Keep the binary input region slightly outside the antialiased visual edge.
 const qreal width=window->width(),height=window->height(),r=qMin(qMax(1.0,radius-3),qMin(width,height)/2);
 QPolygon polygon;
 const QPointF centers[]={{width-r,r},{width-r,height-r},{r,height-r},{r,r}};
 // Quarter superellipses with exponent 4: flatter edges and fuller corners than a circle.
 for(int corner=0;corner<4;++corner)for(int step=0;step<=24;++step){
  const double angle=(-90+corner*90+step*90.0/24)*std::acos(-1.0)/180;
  const auto c=std::cos(angle),s=std::sin(angle);
  polygon.append(QPoint(qRound(centers[corner].x()+r*std::copysign(std::sqrt(std::abs(c)),c)),qRound(centers[corner].y()+r*std::copysign(std::sqrt(std::abs(s)),s))));
 }
 window->setMask(QRegion(polygon));
}
QRect DesktopServices::screenGeometry(QWindow *window) const {
 auto *screen=window?window->screen():nullptr;
 if(!screen)screen=QGuiApplication::primaryScreen();
 return screen?screen->geometry():QRect();
}
void DesktopServices::setGameWindowMask(QWindow *window,int corner,qreal thickness,bool expanded,const QRect &infoRect) const {
 if(!window)return;
 const int width=window->width(),height=window->height();
 if(width<=0||height<=0)return;
 const int band=qBound(1,qRound(thickness),qMin(width,height));
 corner=qBound(0,corner,3);
 const bool right=corner==1||corner==2,bottom=corner==2||corner==3;
 QRegion region(QRect(right?width-band:0,bottom?height-band:0,band,band),QRegion::Ellipse);
 if(expanded){region|=QRect(0,bottom?height-band:0,width,band);region|=QRect(right?width-band:0,0,band,height);}
 if(!infoRect.isEmpty())region|=infoRect.intersected(QRect(0,0,width,height));
 window->setMask(region);
}
QRect DesktopServices::availableGeometry(QWindow *window) const {
 auto *screen=window?window->screen():nullptr;
 if(!screen)screen=QGuiApplication::primaryScreen();
 return screen?screen->availableGeometry():QRect();
}
bool DesktopServices::setSkinWindowMask(QWindow *window,const QUrl &url) const {
 if(!window)return false;
 if(url.isEmpty()){window->setMask(QRegion());return true;}
 if(url.scheme()!=QStringLiteral("qrc"))return false;
 QImage image(":"+url.path());
 if(image.isNull()||!image.hasAlphaChannel()||window->width()<=0||window->height()<=0)return false;
 image=image.scaled(window->size(),Qt::IgnoreAspectRatio,Qt::FastTransformation);
 window->setMask(QRegion(QBitmap::fromImage(image.createAlphaMask())));
 return true;
}
bool DesktopServices::skinControlContains(const QUrl &url,const QPointF &point) const {
 if(url.scheme()!=QStringLiteral("qrc")||point.x()<0||point.y()<0||point.x()>=1||point.y()>=1)return false;
 const auto path=":"+url.path();
 if(!m_skinHitMasks.contains(path))m_skinHitMasks.insert(path,QImage(path));
 const auto &image=m_skinHitMasks[path];
 if(image.isNull())return false;
 return image.pixelColor(int(point.x()*image.width()),int(point.y()*image.height())).alpha()>0;
}
QPointF DesktopServices::boundedWindowPosition(const QRectF &geometry,const QRect &area) const {
 if(!area.isValid())return geometry.topLeft();
 // QScreen rectangles use global coordinates: origins can be positive or negative.
 return {qMax(qreal(area.x()),qMin(geometry.x(),qreal(area.x()+area.width())-geometry.width())),
         qMax(qreal(area.y()),qMin(geometry.y(),qreal(area.y()+area.height())-geometry.height()))};
}
void DesktopServices::attach(QWindow *window){m_window=window;qApp->installNativeEventFilter(this);setSnapEnabled(window,!window->property("gameMode").toBool());window->installEventFilter(this);updateIcon(window->property("identity").toString());ensureTrayIcon();}
bool DesktopServices::eventFilter(QObject *object,QEvent *event){
 if(object==m_window && event->type()==QEvent::Close && m_window->property("closeToTray").toBool()) {
  static_cast<QCloseEvent*>(event)->ignore();
  if(ensureTrayIcon())m_window->hide();else m_window->showMinimized();
  return true;
 }
 return QObject::eventFilter(object,event);
}

void DesktopServices::setAlwaysOnTop(bool enabled) {
 if(!m_window)return;
 auto geometry=m_window->geometry();auto state=m_window->visibility();
 m_window->setFlag(Qt::WindowStaysOnTopHint,enabled);
 m_window->setGeometry(geometry);m_window->setVisibility(state);
 if(state!=QWindow::Hidden)m_window->raise();
}
QString DesktopServices::youtubeUrl(const QString &artist,const QString &title) const {
 QUrl url("https://www.youtube.com/results");QUrlQuery query;query.addQueryItem("search_query",artist+" "+title);url.setQuery(query);return url.toString(QUrl::FullyEncoded);
}
bool DesktopServices::writePlaylist(const QString &fileName,const QVariantList &tracks,QString *error) {
 return PlaylistFile::write(fileName,tracks,error);
}
QVariantMap DesktopServices::savePlaylist(const QVariantList &tracks) {
 QFileDialog dialog(nullptr,text("Salvar playlist Sonar"),QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),"Playlist Sonar (*.sonar.json);;Playlist M3U8 (*.m3u8);;Playlist M3U (*.m3u)");
 dialog.winId();auto *dialogParent=QGuiApplication::focusWindow();if(!dialogParent)dialogParent=m_window;if(dialogParent)dialog.windowHandle()->setTransientParent(dialogParent);
 dialog.setAcceptMode(QFileDialog::AcceptSave);dialog.setDefaultSuffix("sonar.json");dialog.selectFile("Playlist");
 connect(&dialog,&QFileDialog::filterSelected,&dialog,[&dialog](const QString &filter){dialog.setDefaultSuffix(filter.contains("*.m3u8")?"m3u8":filter.contains("*.m3u)")?"m3u":"sonar.json");});
 if(dialog.exec()!=QDialog::Accepted || dialog.selectedFiles().isEmpty())return {{"status","cancelled"}};
 const QString path=dialog.selectedFiles().first();
 QString error;if(!writePlaylist(path,tracks,&error))return {{"status","error"},{"message",error}};
 return {{"status","saved"},{"path",path}};
}

QVariantList DesktopServices::chooseVisualPresets(){
 QFileDialog dialog(nullptr,text("Importar efeitos"),QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),"MilkDrop (*.milk)");
 dialog.setFileMode(QFileDialog::ExistingFiles);dialog.winId();auto *dialogParent=QGuiApplication::focusWindow();if(!dialogParent)dialogParent=m_window;if(dialogParent)dialog.windowHandle()->setTransientParent(dialogParent);
 if(dialog.exec()!=QDialog::Accepted)return {};
 QVariantList files;for(const auto &file:dialog.selectedFiles())files.append(QUrl::fromLocalFile(file));return files;
}
QStringList DesktopServices::visualPresetNames() const{
 // Light startup catalog for the effect menu: the projectM loader only
 // activates in the visualizer/immersive slots, so the list cannot depend
 // on a live view. Same scan PresetStore feeds ProjectMView with.
 return PresetStore::scan(projectMPresetDirectory(),PresetStore::userDirectory()).names;
}
QVariantList DesktopServices::chooseAudioFiles(){
 QFileDialog dialog(nullptr,text("Adicionar músicas"),QStandardPaths::writableLocation(QStandardPaths::MusicLocation));
 dialog.setFileMode(QFileDialog::ExistingFiles);
 dialog.setNameFilters({text("Áudio (*.mp3 *.flac *.ogg *.opus *.wav *.m4a *.aac *.aiff *.aif *.wma *.ape *.wv)"),text("Todos os arquivos (*)")});
 dialog.winId();auto *dialogParent=QGuiApplication::focusWindow();if(!dialogParent)dialogParent=m_window;if(dialogParent)dialog.windowHandle()->setTransientParent(dialogParent);
 if(dialog.exec()!=QDialog::Accepted)return {};
 QVariantList files;for(const auto &file:dialog.selectedFiles())files.append(QUrl::fromLocalFile(file));return files;
}

QUrl DesktopServices::chooseExploreCover(const QString &key){
 QFileDialog dialog(nullptr,text("Escolher capa"),QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),"Images (*.png *.jpg *.jpeg *.webp *.bmp)");
 dialog.setFileMode(QFileDialog::ExistingFile);
 dialog.winId();
 auto *parent=QGuiApplication::focusWindow();
 if(!parent)parent=m_window;
 if(parent)dialog.windowHandle()->setTransientParent(parent);
 if(dialog.exec()!=QDialog::Accepted||dialog.selectedFiles().isEmpty())return {};
 return storeExploreCover(QUrl::fromLocalFile(dialog.selectedFiles().first()),key);
}
QUrl DesktopServices::storeExploreCover(const QUrl &source,const QString &key){
 if(!source.isLocalFile()||key.trimmed().isEmpty())return {};
 QImageReader reader(source.toLocalFile());reader.setAutoTransform(true);
 const QSize original=reader.size();
 if(original.isValid()&&(original.width()>1600||original.height()>1600))reader.setScaledSize(original.scaled(1600,1600,Qt::KeepAspectRatio));
 QImage image=reader.read();
 if(image.isNull()){
  qWarning().noquote()<<"[Sonar] Playlist artwork import failed; key="<<QString::fromLatin1(QCryptographicHash::hash(key.toUtf8(),QCryptographicHash::Sha256).toHex().left(12))<<"reason="<<reader.errorString();
  return {};
 }
 const QByteArray imageHash=QCryptographicHash::hash(QByteArrayView(reinterpret_cast<const char *>(image.constBits()),qsizetype(image.sizeInBytes())),QCryptographicHash::Sha256).toHex().left(16);
 const QByteArray keyHash=QCryptographicHash::hash(key.toUtf8(),QCryptographicHash::Sha256).toHex().left(24);
 const QString directory=sonarPath(QStandardPaths::AppLocalDataLocation)+"/playlist-covers";
 if(!QDir().mkpath(directory))return {};
 const QString path=directory+"/"+QString::fromLatin1(keyHash)+"-"+QString::fromLatin1(imageHash)+".png";
 if(!QFileInfo::exists(path)){
  QSaveFile file(path);if(!file.open(QIODevice::WriteOnly))return {};
  QImageWriter writer(&file,"png");writer.setCompression(6);
  if(!writer.write(image)||!file.commit()){
   qWarning().noquote()<<"[Sonar] Playlist artwork copy failed; key="<<QString::fromLatin1(keyHash)<<"reason="<<writer.errorString();
   file.cancelWriting();return {};
  }
 }
 qInfo().noquote()<<"[Sonar] Playlist artwork stored; key="<<QString::fromLatin1(keyHash)<<"image="<<QString::fromLatin1(imageHash)<<"size="<<image.width()<<"x"<<image.height();
 return QUrl::fromLocalFile(path);
}
QVariantMap DesktopServices::normalizeExploreCovers(const QVariantMap &covers){
 const QString managed=QDir::cleanPath(sonarPath(QStandardPaths::AppLocalDataLocation)+"/playlist-covers")+QDir::separator();
 QVariantMap normalized;
 for(auto it=covers.cbegin();it!=covers.cend();++it){
  const QString key=it.key(),value=it.value().toString();QUrl source(value);
  if(source.scheme().isEmpty())source=QUrl::fromLocalFile(value);
  if(!source.isLocalFile()){normalized.insert(key,value);continue;}
  const QString path=QDir::cleanPath(QFileInfo(source.toLocalFile()).absoluteFilePath());
  if(path.startsWith(managed)){normalized.insert(key,source.toString());continue;}
  const QUrl copy=storeExploreCover(source,key);
  normalized.insert(key,copy.isEmpty()?value:copy.toString());
 }
 return normalized;
}
QUrl DesktopServices::chooseAudioFolder(){
 QFileDialog dialog(nullptr,text("Adicionar pasta e subpastas"),QStandardPaths::writableLocation(QStandardPaths::MusicLocation));
 dialog.setFileMode(QFileDialog::Directory);dialog.setOption(QFileDialog::ShowDirsOnly);
 dialog.winId();auto *dialogParent=QGuiApplication::focusWindow();if(!dialogParent)dialogParent=m_window;if(dialogParent)dialog.windowHandle()->setTransientParent(dialogParent);
 if(dialog.exec()!=QDialog::Accepted||dialog.selectedFiles().isEmpty())return {};
 return QUrl::fromLocalFile(dialog.selectedFiles().first());
}

QUrl DesktopServices::choosePlaylist(){
 QFileDialog dialog(nullptr,text("Adicionar playlist"),QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),text("Playlists (*.sonar.json *.m3u *.m3u8);;Todos os arquivos (*)"));
 dialog.setFileMode(QFileDialog::ExistingFile);dialog.winId();auto *dialogParent=QGuiApplication::focusWindow();if(!dialogParent)dialogParent=m_window;if(dialogParent)dialog.windowHandle()->setTransientParent(dialogParent);
 if(dialog.exec()!=QDialog::Accepted||dialog.selectedFiles().isEmpty())return {};
 return QUrl::fromLocalFile(dialog.selectedFiles().first());
}

void DesktopServices::setLanguage(const QString &requested) {
 const QString language=requested=="pt_BR"?"pt_BR":"en";
 QCoreApplication::removeTranslator(&m_localization);
 QCoreApplication::removeTranslator(&m_qtBase);
 QCoreApplication::removeTranslator(&m_qtQuick);
 m_localization.language=language;
 QLocale::setDefault(QLocale(language=="en"?"en_US":"pt_BR"));
 if(language=="pt_BR") {
  const auto path=QLibraryInfo::path(QLibraryInfo::TranslationsPath);
  if(m_qtBase.load("qtbase_pt_BR",path))QCoreApplication::installTranslator(&m_qtBase);
  if(m_qtQuick.load("qtdeclarative_pt_BR",path))QCoreApplication::installTranslator(&m_qtQuick);
 }
 QCoreApplication::installTranslator(&m_localization);
 write("language",language);
 updateMenuLanguage();
 emit languageChanged();
}
void DesktopServices::updateMenuLanguage() {
 const auto actions=m_menu.actions();
 if(actions.size()<4)return;
 actions[0]->setText(text("Mostrar Sonar"));
 actions[1]->setText(text("Reproduzir / pausar"));
 actions[3]->setText(text("Sair do Sonar"));
}

// Project the existing QML action tree into a native window on Qt 6.4.
void DesktopServices::showNativeMenu(QObject *source){
 if(!source)return;
 if(m_popupMenu){m_popupMenu->close();m_popupMenu->deleteLater();}
 auto *menu=new QMenu;menu->setObjectName("sonarNativeMenu");
 menu->setProperty("sourceMenuName",source->objectName());
 auto *engine=qjsEngine(source);if(!engine){delete menu;return;}
 const auto roles=engine->newQObject(source).property("roles");
 const auto surface=source->property("surface").value<QColor>(),accent=source->property("accent").value<QColor>();
 const auto color=[&](const char *role,const QString &fallback){
  if(!roles.isObject())return fallback;
  const auto value=roles.property(QString::fromLatin1(role)).toVariant().value<QColor>();
  return value.isValid()?value.name():fallback;
 };
 const auto accentName=accent.isValid()&&accent.alpha()>0?accent.name():QStringLiteral("#adf400");
 menu->setStyleSheet(QString(
  "QMenu { background:%1; color:%2; border:1px solid %3; padding:5px; } "
  "QMenu::item { padding:7px 24px; } QMenu::item:selected { background:%4; color:%5; } "
  "QMenu::item:disabled { color:%6; }")
  .arg(color("menu",surface.isValid()&&surface.alpha()>0?surface.name():QStringLiteral("#101c13")),
       color("primaryText","#e5ecdf"),color("border",accentName),color("hover",accentName),
       roles.isObject()?color("primaryText","#e5ecdf"):QStringLiteral("#10170b"),
       color("disabledText","#7f897d")));
 const auto scale=source->property("scale").toDouble();if(scale>0){auto font=menu->font();font.setPointSizeF(font.pointSizeF()*scale);menu->setFont(font);}
 std::function<void(QObject*,QMenu*)> populate=[&](QObject *node,QMenu *target){
  auto script=engine->newQObject(node);auto itemAt=script.property("itemAt");
  for(int i=0;i<node->property("count").toInt();++i){
   auto value=itemAt.callWithInstance(script,{QJSValue(i)});auto *item=value.toQObject();if(!item)continue;
   if(!item->property("visible").toBool()&&item->property("height").toDouble()<=0)continue;
   if(auto *sub=item->property("subMenu").value<QObject*>()){
    auto *child=target->addMenu(sub->property("title").toString());child->setEnabled(item->property("enabled").toBool());populate(sub,child);continue;
   }
   if(!item->property("text").isValid()){target->addSeparator();continue;}
   auto *action=target->addAction(item->property("text").toString());action->setObjectName(item->objectName());
   action->setEnabled(item->property("enabled").toBool());action->setCheckable(item->property("checkable").toBool());action->setChecked(item->property("checked").toBool());
   QPointer<QObject> guarded=item;connect(action,&QAction::triggered,target,[guarded](bool){if(guarded)QMetaObject::invokeMethod(guarded,"triggered");});
  }
 };
 populate(source,menu);
 QPoint point=QCursor::pos();
 if(auto *parent=source->property("parent").value<QQuickItem*>())point=parent->mapToGlobal(QPointF(source->property("x").toDouble(),source->property("y").toDouble())).toPoint();
 m_popupMenu=menu;emit menuOpenChanged();
 connect(menu,&QMenu::aboutToHide,this,[this,menu]{if(m_popupMenu==menu){m_popupMenu=nullptr;emit menuOpenChanged();}menu->deleteLater();});
 menu->popup(point);
}

