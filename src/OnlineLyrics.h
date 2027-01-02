#pragma once
#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QVariantMap>
#include <QJsonObject>
#include <QJsonArray>

class OnlineLyrics final : public QObject {
 Q_OBJECT
public:
 explicit OnlineLyrics(QObject *parent=nullptr,const QUrl &base=QUrl("https://lrclib.net/api/"),const QString &cacheDirectory={});
 ~OnlineLyrics() override {cancel();}
 void lookup(const QVariantMap &metadata,bool bypassCache=false);
 void cancel();
 static QJsonObject select(const QJsonArray &candidates,const QVariantMap &metadata);
 static QVariantMap prepare(const QVariantMap &metadata);
signals:
 void completed(QVariantMap result);
private:
 void request(bool search,quint64 generation);
 void finish(const QJsonObject &record,bool cached=false);
 void fail(const QString &message);
 QString cachePath() const;
 QNetworkAccessManager m_network;
 QPointer<QNetworkReply> m_reply;
 QUrl m_base;
 QString m_cache;
 QVariantMap m_metadata;
 quint64 m_generation=0;
 qint64 m_retryAfter=0;
};
