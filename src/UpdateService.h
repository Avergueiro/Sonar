#pragma once
#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QSaveFile>
#include <QCryptographicHash>
#include <memory>
struct ReleaseUpdate {
 QString version,fileName,notes,isoDate;QUrl downloadUrl,releaseUrl;QByteArray sha256;qint64 size=0;
};
class UpdateService:public QObject {
 Q_OBJECT
 Q_PROPERTY(QString defaultRepository READ defaultRepository CONSTANT)
 Q_PROPERTY(QString repository READ repository WRITE setRepository NOTIFY changed)
 Q_PROPERTY(bool automatic READ automatic WRITE setAutomatic NOTIFY changed)
 Q_PROPERTY(QString status READ status NOTIFY changed)
 Q_PROPERTY(bool busy READ busy NOTIFY changed)
 Q_PROPERTY(bool available READ available NOTIFY changed)
 Q_PROPERTY(QString latestVersion READ latestVersion NOTIFY changed)
 Q_PROPERTY(double progress READ progress NOTIFY changed)
 Q_PROPERTY(bool downloaded READ downloaded NOTIFY changed)
 Q_PROPERTY(QString currentVersion READ currentVersion CONSTANT)
 Q_PROPERTY(QString releaseNotes READ releaseNotes NOTIFY changed)
 Q_PROPERTY(QString releaseDate READ releaseDate NOTIFY changed)
 Q_PROPERTY(qint64 updateSize READ updateSize NOTIFY changed)
public:
 explicit UpdateService(QObject *parent=nullptr);
 UpdateService(QObject *parent,QNetworkAccessManager *transport);
 ~UpdateService() override;
 QString defaultRepository()const{return QString::fromLatin1(SONAR_UPDATE_REPOSITORY);}
 QString repository()const{return m_repository;}void setRepository(QString value);
 bool automatic()const{return m_automatic;}void setAutomatic(bool value);
 QString status()const{return m_status;}bool busy()const{return !m_reply.isNull();}
 bool available()const{return !m_release.version.isEmpty();}QString latestVersion()const{return m_release.version;}
 double progress()const{return m_progress;}bool downloaded()const{return !m_downloaded.isEmpty();}
 QString currentVersion()const{return QString::fromLatin1(SONAR_VERSION);}
 QString releaseNotes()const{return m_release.notes;}QString releaseDate()const{return m_release.isoDate;}
 qint64 updateSize()const{return m_release.size;}
 Q_INVOKABLE void check();Q_INVOKABLE void download();Q_INVOKABLE void install();Q_INVOKABLE void openRelease();Q_INVOKABLE void cancel();
 static QString normalizeRepository(QString value);
 static bool parseReleases(const QByteArray &json,const QString &repository,const QString &current,ReleaseUpdate *release,QString *error);
 static bool parseRelease(const QByteArray &json,const QString &repository,const QString &current,ReleaseUpdate *release,QString *error);
signals:void changed();
private:
 void fail(QString status);void fetchPage(int page);void fetchSidecar(const QString &fileHash);void commitDownload();
 QNetworkRequest request(const QUrl &url)const;
 QNetworkAccessManager m_network;QNetworkAccessManager *m_transport=&m_network;QPointer<QNetworkReply> m_reply;
 QString m_repository,m_status,m_downloaded;bool m_automatic=true;double m_progress=0;
 ReleaseUpdate m_release;QByteArray m_json;QByteArray m_sidecar;std::unique_ptr<QSaveFile> m_file;
 QCryptographicHash m_hash{QCryptographicHash::Sha256};qint64 m_received=0;
};
