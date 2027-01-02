#pragma once
#include <QObject>
#include <QThread>
#include <QUrl>
#include <QVariantMap>
#include <QVariantList>
#include <memory>
#include "VisualizationAudio.h"
class AudioWorker;
class AudioEngine final : public QObject {
 Q_OBJECT
 Q_PROPERTY(bool visualizationEnabled READ visualizationEnabled WRITE setVisualizationEnabled NOTIFY visualizationEnabledChanged)
 Q_PROPERTY(double transitionSeconds READ transitionSeconds WRITE setTransitionSeconds NOTIFY transitionSecondsChanged)
 Q_PROPERTY(bool transitioning READ transitioning NOTIFY changed)
 Q_PROPERTY(double transitionProgress READ transitionProgress NOTIFY changed)
 Q_PROPERTY(QUrl source READ source NOTIFY changed)
 Q_PROPERTY(bool playing READ playing NOTIFY changed)
 Q_PROPERTY(bool loading READ loading NOTIFY changed)
 Q_PROPERTY(bool seekable READ seekable NOTIFY changed)
 Q_PROPERTY(double position READ position NOTIFY changed)
 Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
 Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
 Q_PROPERTY(QString error READ error NOTIFY changed)
 Q_PROPERTY(QVariantMap metadata READ metadata NOTIFY metadataChanged)
 Q_PROPERTY(QVariantList spectrum READ spectrum NOTIFY spectrumChanged)
public:
 explicit AudioEngine(QObject *parent=nullptr, bool silentTestSink=false);
 ~AudioEngine() override;
 bool visualizationEnabled() const {return m_visualAudio->enabled.load();}
 void setVisualizationEnabled(bool enabled);
 std::shared_ptr<VisualizationAudio> visualizationAudio() const {return m_visualAudio;}
 double transitionSeconds() const {return m_transitionSeconds;}
 void setTransitionSeconds(double seconds);
 bool transitioning() const {return m_transitioning;}
 double transitionProgress() const {return m_transitionProgress;}
 QUrl source() const {return m_source;}
 bool playing() const {return m_playing;}
 bool loading() const {return m_loading;}
 bool seekable() const {return m_seekable;}
 double position() const {return m_position;}
 double duration() const {return m_duration;}
 double volume() const {return m_volume;}
 QString error() const {return m_error;}
 QVariantMap metadata() const {return m_metadata;}
 QVariantList spectrum() const {return m_spectrum;}
 Q_INVOKABLE void configureEqualizer(const QVariantList &gains,double preamp,bool enabled);
 Q_INVOKABLE void load(const QUrl &source);
 Q_INVOKABLE void play();
 Q_INVOKABLE void pause();
 Q_INVOKABLE void seek(double seconds);
 Q_INVOKABLE void clear();
 void setVolume(double volume);
signals:
 void transitionSecondsChanged();
 void visualizationEnabledChanged();
 void changed();
 void durationChanged();
 void metadataChanged();
 void spectrumChanged();
 void volumeChanged();
 void ended();
 void requestEqualizer(QVariantList gains,double preamp,bool enabled);
 void requestLoad(QUrl source,quint64 generation,double volume,double transitionSeconds);
 void requestPlaying(bool playing,quint64 generation);
 void requestSeek(double seconds,quint64 generation);
 void requestVolume(double volume);
 void requestClear(quint64 generation);
private:
 void resetState();
 double m_transitionSeconds=0,m_transitionProgress=1;bool m_transitioning=false;
 std::shared_ptr<VisualizationAudio> m_visualAudio=std::make_shared<VisualizationAudio>();
 QThread m_thread;
 AudioWorker *m_worker;
 quint64 m_generation=0;
 QUrl m_source;
 bool m_playing=false,m_loading=false,m_seekable=false,m_sourceValidated=false;
 double m_position=0,m_duration=0,m_volume=0.7;
 QString m_error;
 QVariantMap m_metadata;
 QVariantList m_spectrum;
};
