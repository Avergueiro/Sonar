#pragma once
#include <QObject>
#include <QThread>
#include <QAbstractNativeEventFilter>
#include <QElapsedTimer>
#include "Localization.h"
#include <QSettings>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QWindow>
#include <QRectF>
#include <QPointF>
#include <QImage>
#include <QHash>
#include <QStringList>
#include <QTimer>
#include <QPointer>
#include <memory>
#ifdef Q_OS_WIN
class WindowsTrayIcon;
#endif
class SettingsWriter;
class DesktopServices final : public QObject, public QAbstractNativeEventFilter {
 Q_OBJECT
 Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
 Q_PROPERTY(bool fullSquircle READ fullSquircle WRITE setFullSquircle NOTIFY fullSquircleChanged)
 Q_PROPERTY(bool modernAppearance READ modernAppearance CONSTANT)
 Q_PROPERTY(bool persistent READ persistent CONSTANT)
 Q_PROPERTY(QString version READ version CONSTANT)
 Q_PROPERTY(QString manifestoUrl READ manifestoUrl CONSTANT)
 Q_PROPERTY(QString manifestoText READ manifestoText CONSTANT)
 Q_PROPERTY(bool trayAvailable READ trayAvailable NOTIFY trayStateChanged)
 Q_PROPERTY(bool trayReady READ trayReady NOTIFY trayStateChanged)
 Q_PROPERTY(bool smoothCornersAvailable READ smoothCornersAvailable CONSTANT)
 Q_PROPERTY(bool modernVisualizationAvailable READ modernVisualizationAvailable CONSTANT)
public:
 bool modernAppearance() const {return true;}
 bool fullSquircle() const {return m_fullSquircle;}
 void setFullSquircle(bool value){if(m_fullSquircle==value)return;m_fullSquircle=value;emit fullSquircleChanged();}
 explicit DesktopServices(bool persistent=true, QObject *parent=nullptr);
 ~DesktopServices() override;
 bool persistent() const {return m_persistent;}
 QString version() const {return QString::fromLatin1(SONAR_VERSION);}
 QString manifestoUrl() const;
 QString manifestoText() const;
 QString language() const {return m_localization.language;}
 void setLanguage(const QString &language);
 Q_INVOKABLE QString text(const QString &source) const {return m_localization.text(source);}
signals:
 void settingsErrorChanged();
 void menuOpenChanged();
 void launcherIconErrorChanged();
 void fullSquircleChanged();
 void languageChanged();
 void trayStateChanged();
public:
 Q_INVOKABLE QVariant read(const QString &key,const QVariant &fallback) const;
 Q_INVOKABLE void write(const QString &key,const QVariant &value);
 Q_INVOKABLE void reset();
 void flushSettings();
 Q_PROPERTY(QString launcherIconError READ launcherIconError NOTIFY launcherIconErrorChanged)
 QString launcherIconError()const{return m_launcherIconError;}
 Q_PROPERTY(QString settingsError READ settingsError NOTIFY settingsErrorChanged)
 QString settingsError()const{return m_settingsError;}
 Q_INVOKABLE void quit();
 Q_INVOKABLE void showPlayer();
 Q_INVOKABLE void setSnapEnabled(QWindow *window,bool enabled);
 bool nativeEventFilter(const QByteArray &,void *,qintptr *) override;
 Q_INVOKABLE bool ensureTrayIcon();
 Q_INVOKABLE QVariantMap trayDiagnostics() const;
 void hideTrayIcon();
 void activateTray(QSystemTrayIcon::ActivationReason reason);
 Q_INVOKABLE void updateIcon(const QString &file);
 Q_INVOKABLE QVariantList chooseAudioFiles();
 Q_INVOKABLE QVariantList chooseVisualPresets();
 Q_INVOKABLE QStringList visualPresetNames() const;
 Q_INVOKABLE QUrl chooseAudioFolder();
 Q_INVOKABLE QUrl chooseExploreCover(const QString &key);
 Q_INVOKABLE QUrl storeExploreCover(const QUrl &source,const QString &key);
 Q_INVOKABLE QVariantMap normalizeExploreCovers(const QVariantMap &covers);
 Q_INVOKABLE QUrl choosePlaylist();
 Q_INVOKABLE void setAlwaysOnTop(bool enabled);
 Q_INVOKABLE void showNativeMenu(QObject *menu);
 Q_PROPERTY(bool menuOpen READ menuOpen NOTIFY menuOpenChanged)
 bool menuOpen() const {return !m_popupMenu.isNull();}
 Q_INVOKABLE QString youtubeUrl(const QString &artist,const QString &title) const;
 Q_INVOKABLE QVariantMap savePlaylist(const QVariantList &tracks);
 static bool writePlaylist(const QString &fileName,const QVariantList &tracks,QString *error);
 bool trayAvailable() const;
 bool trayReady() const;
 bool smoothCornersAvailable() const {return QT_VERSION>=QT_VERSION_CHECK(6,6,0);}
 bool modernVisualizationAvailable() const {return SONAR_ENABLE_PROJECTM && SONAR_PROJECTM_MODERN;}
 Q_INVOKABLE QRect availableGeometry(QWindow *window) const;
 Q_INVOKABLE QRect screenGeometry(QWindow *window) const;
 Q_INVOKABLE void setGameWindowMask(QWindow *window,int corner,qreal thickness,bool expanded=true,const QRect &infoRect=QRect()) const;
 Q_INVOKABLE bool setSkinWindowMask(QWindow *window,const QUrl &image) const;
 Q_INVOKABLE void setRoundedWindowMask(QWindow *window,qreal radius) const;
 Q_INVOKABLE bool skinControlContains(const QUrl &image,const QPointF &normalizedPoint) const;
 Q_INVOKABLE QPointF boundedWindowPosition(const QRectF &geometry,const QRect &area) const;
 void attach(QWindow *window);
protected:
 bool eventFilter(QObject *object,QEvent *event) override;
private:
 QPointer<QMenu> m_popupMenu;
 bool m_fullSquircle=false;
 void updateMenuLanguage();
 Localization m_localization;
 QTranslator m_qtBase,m_qtQuick;
 bool m_persistent;
 QSettings m_settings;
 QVariantMap m_values,m_dirtySettings;
 bool m_resetSettings=false;
 QString m_settingsError,m_launcherIconError;
 bool m_launcherIconScheduled=false;
 QTimer m_settingsTimer;QThread m_settingsThread;SettingsWriter *m_settingsWriter=nullptr;
 void submitSettings();
 void ensureSettingsWriter();
 QSystemTrayIcon m_tray;
 QMenu m_menu;
 QPointer<QWindow> m_window;
 QTimer m_trayWatch;
 bool m_lastTrayAvailable=false,m_lastTrayReady=false;
 QElapsedTimer m_trayClick;
 mutable QHash<QString,QImage> m_skinHitMasks;
#ifdef Q_OS_WIN
 void *m_snapHandle=nullptr;
 std::unique_ptr<WindowsTrayIcon> m_nativeTray;
#endif
};
