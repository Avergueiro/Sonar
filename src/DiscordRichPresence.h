#pragma once

#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <QString>
#include <memory>

namespace discordpp { class Client; }
#ifdef Q_OS_WIN
class DiscordIpc;
#endif

class DiscordRichPresence final : public QObject {
 Q_OBJECT
 Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
 Q_PROPERTY(bool connected READ connected NOTIFY statusChanged)
 Q_PROPERTY(QString status READ status NOTIFY statusChanged)
 Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY statusChanged)
public:
 explicit DiscordRichPresence(QString applicationId,QObject *parent=nullptr);
 ~DiscordRichPresence() override;
 bool enabled() const{return m_enabled;}
 bool connected() const{return m_status==QStringLiteral("connected");}
 QString status() const{return m_status;}
 QString errorMessage() const{return m_errorMessage;}
 void setEnabled(bool enabled);
 // Phase 3E: album/elapsed/duration/artwork extend the centralized playback
 // state seam; defaults keep every existing call-site (including the Linux
 // reference) source-compatible. artworkUrl accepts a Discord Developer
 // Portal asset key or a public URL — Discord cannot read local file paths.
 Q_INVOKABLE void update(const QString &title,const QString &artist,bool playing,bool hasTrack,
  const QString &album=QString(),double elapsedSeconds=-1.0,double durationSeconds=-1.0,
  const QString &artworkUrl=QString());
 Q_INVOKABLE void clear();
 static QString formatState(const QString &artist,bool playing);
 // Builds the Discord "activity" object for SET_ACTIVITY. Pure/static so it
 // is unit-testable without Discord. Timestamps are milliseconds since the
 // Unix epoch (Discord SDK/IPC semantics); a paused presence deliberately
 // omits timestamps so the client-side timer does not advance.
 static QJsonObject activityPayload(const QString &title,const QString &artist,const QString &album,bool playing,
  double elapsedSeconds,double durationSeconds,qint64 nowEpochMs,const QString &artworkUrl=QString());
#ifdef Q_OS_WIN
 // Test/diagnostic seams for the IPC transport (no-ops elsewhere).
 void setIpcPipeTemplate(QString template_){m_ipcPipeTemplate=std::move(template_);}
 void setIpcRetryInterval(int milliseconds){m_ipcRetryIntervalMs=milliseconds;}
#endif
signals:
 void enabledChanged();
 void statusChanged();
private:
 void setStatus(const QString &status,const QString &error={});
 void publish();
 void clearPresence();
#ifdef Q_OS_WIN
 void onIpcStatus(const QString &status,const QString &error);
 void pumpIpcStatus();
#endif
 QString m_applicationId,m_status=QStringLiteral("disabled"),m_errorMessage,m_title,m_artist,m_lastActivityKey;
 QString m_album,m_artworkUrl;
 double m_elapsedSeconds=-1.0,m_durationSeconds=-1.0;
 std::unique_ptr<discordpp::Client> m_client;
 QTimer m_callbacksTimer,m_retryTimer;
 quint64 m_requestGeneration=0;
 bool m_enabled=false,m_hasTrack=false,m_playing=false,m_requestPending=false,m_shuttingDown=false;
#ifdef Q_OS_WIN
 std::unique_ptr<DiscordIpc> m_ipc;
 QTimer m_ipcStatusTimer;
 quint64 m_lastIpcStatusSeq=0;
 QString m_ipcPipeTemplate;
 int m_ipcRetryIntervalMs=15000;
#endif
};
