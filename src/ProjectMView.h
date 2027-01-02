#pragma once
#if SONAR_ENABLE_PROJECTM
#include <QQuickFramebufferObject>
using ProjectMViewBase=QQuickFramebufferObject;
#else
#include <QQuickItem>
using ProjectMViewBase=QQuickItem;
#endif
#include <QTimer>
#include <QPointer>
#include "AudioEngine.h"
class ProjectMView : public ProjectMViewBase {
 Q_OBJECT
 Q_PROPERTY(AudioEngine* audio READ audio WRITE setAudio NOTIFY audioChanged)
 Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged)
 Q_PROPERTY(int quality READ quality WRITE setQuality NOTIFY qualityChanged)
 Q_PROPERTY(QSize renderSize READ renderSize NOTIFY renderSizeChanged)
 Q_PROPERTY(int presetIndex READ presetIndex WRITE setPresetIndex NOTIFY presetIndexChanged)
 Q_PROPERTY(QStringList presetNames READ presetNames NOTIFY presetCatalogChanged)
 Q_PROPERTY(bool presetImportAvailable READ presetImportAvailable CONSTANT)
 Q_PROPERTY(QString error READ error NOTIFY statusChanged)
 Q_PROPERTY(bool initialized READ initialized NOTIFY statusChanged)
public:
 explicit ProjectMView(QQuickItem *parent=nullptr);
#if SONAR_ENABLE_PROJECTM
 Renderer *createRenderer() const override;
#endif
 AudioEngine *audio() const {return m_audio;}
 void setAudio(AudioEngine *audio){if(audio==m_audio)return;m_audio=audio;emit audioChanged();update();}
 bool running() const {return m_running;}
 void setRunning(bool running){if(running==m_running)return;m_running=running;emit runningChanged();update();}
 int quality() const {return m_quality;}
 void setQuality(int quality){quality=qBound(25,quality,100);if(m_quality==quality)return;m_quality=quality;emit qualityChanged();update();}
 QSize renderSize() const {return m_renderSize;}
 void reportSize(QSize size){if(size==m_renderSize)return;m_renderSize=size;emit renderSizeChanged();}
 int presetIndex() const {return m_preset;}
 void setPresetIndex(int index){index=qBound(0,index,qMax(0,int(m_names.size())-1));if(index==m_preset)return;m_preset=index;emit presetIndexChanged();update();}
 QStringList presetNames() const {return m_names;}
 QStringList presetPaths() const {return m_paths;}
 bool presetImportAvailable() const {return SONAR_ENABLE_PROJECTM && SONAR_PROJECTM_MODERN;}
 Q_INVOKABLE QString presetPath(int index) const {return m_paths.value(index);}
 Q_INVOKABLE int presetIndexForPath(const QString &path) const {return m_paths.indexOf(path);}
#if SONAR_ENABLE_PROJECTM && SONAR_PROJECTM_MODERN
 Q_INVOKABLE QVariantMap importPresets(const QVariantList &files);
#else
 Q_INVOKABLE QVariantMap importPresets(const QVariantList &) {return {{"imported",0},{"duplicates",0},{"errors",QVariantList{QVariantMap{{"file",""},{"message",QStringLiteral("Importação disponível no build projectM 4.")}}}}};}
#endif
 QString error() const {return m_error;}
 bool initialized() const {return m_initialized;}
 void report(const QString &error){m_error=error;m_initialized=error.isEmpty();emit statusChanged();}
signals:
 void qualityChanged();void renderSizeChanged();
 void audioChanged();void runningChanged();void presetIndexChanged();void statusChanged();void presetCatalogChanged();
private:
 QPointer<AudioEngine> m_audio;
 bool m_running=false,m_initialized=false;
 int m_preset=0,m_quality=50;
 QSize m_renderSize;
 QString m_error;
 QStringList m_names,m_paths;
 QTimer m_timer;
};
