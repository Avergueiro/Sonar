#include "AudioEngine.h"
#include <QFileInfo>
#include <QTimer>
#include <QElapsedTimer>
#include <QImage>
#include <QBuffer>
#include <gst/gst.h>
#include <cmath>
#include <algorithm>
#include <mutex>

// All pipeline operations and bus reads stay off the GUI thread. Each load owns a
// new generation; already queued events from the previous file are ignored.
class AudioWorker final : public QObject {
 Q_OBJECT
public:
 explicit AudioWorker(bool silent,std::shared_ptr<VisualizationAudio> visual):m_visual(std::move(visual)),m_silent(silent){}
public slots:
 void shutdown(){release();}
 void clear(quint64 generation){release();m_generation=generation;}
 void load(QUrl source,quint64 generation,double volume,double transitionSeconds){
  // File-system metadata can block on mounted music volumes; it belongs here,
  // alongside decoder creation, rather than on the GUI load() call path.
  m_generation=generation;QFileInfo file(source.toLocalFile());
  if(!file.isFile()||!file.isReadable()){fail("Arquivo local inexistente ou sem permissão de leitura.");return;}
  source=QUrl::fromLocalFile(file.canonicalFilePath());emit resolvedSource(generation,source);
  GstElement *previous=nullptr;
  if(m_player&&m_active&&!m_finished&&transitionSeconds>0){stopOutgoing();previous=m_player;m_player=nullptr;}
  release();m_outgoing=previous;m_fadeDuration=transitionSeconds;m_fadeElapsed=0;m_fadeClock.invalidate();m_generation=generation;m_volume=volume;
  m_player=gst_element_factory_make("playbin",nullptr);
  if(!m_player){fail("GStreamer: elemento playbin indisponível.");return;}
  gst_object_ref_sink(m_player);
  // Audio + software volume; never spawn a video window or play network streams.
  g_object_set(m_player,"uri",source.toEncoded().constData(),"flags",guint(0x12),"volume",m_outgoing?0.0:volume,nullptr);
  if(m_silent){
   auto *sink=gst_element_factory_make("fakesink",nullptr);
   if(!sink){fail("GStreamer: fakesink indisponível para o teste.");return;}
   gst_object_ref_sink(sink);g_object_set(sink,"sync",TRUE,nullptr);g_object_set(m_player,"audio-sink",sink,nullptr);gst_object_unref(sink);
  }
  // Keep events and preroll flowing on both tee branches, even when the
  // visualizer is hidden; dropping buffers here breaks paused seeks.
  // Only the analysis branch converts format; the audible path stays native.
  GError *filterError=nullptr;
  auto *filter=gst_parse_bin_from_description(
   "audioconvert ! audio/x-raw,format=F32LE ! volume name=eqPreamp ! equalizer-nbands name=equalizer num-bands=10 ! tee name=split split. ! queue max-size-buffers=8 ! spectrum bands=1024 interval=40000000 threshold=-80 post-messages=true "
   "split. ! queue leaky=downstream max-size-buffers=2 max-size-bytes=0 max-size-time=0 ! audioconvert ! audioresample ! audio/x-raw,format=S16LE,rate=44100,channels=2,layout=interleaved ! fakesink name=visualSink sync=true async=false signal-handoffs=true",TRUE,&filterError);
  if(filterError){g_error_free(filterError);if(filter)gst_object_unref(filter);filter=nullptr;}
  if(filter){
   gst_object_ref_sink(filter);m_equalizer=gst_bin_get_by_name(GST_BIN(filter),"equalizer");m_eqPreamp=gst_bin_get_by_name(GST_BIN(filter),"eqPreamp");applyEqualizer();auto *sink=gst_bin_get_by_name(GST_BIN(filter),"visualSink");
   if(sink){g_signal_connect(sink,"handoff",G_CALLBACK(+[](GstElement*,GstBuffer *buffer,GstPad*,gpointer user){
    auto *visual=static_cast<VisualizationAudio*>(user);if(!visual->enabled.load())return;GstMapInfo map;
    if(gst_buffer_map(buffer,&map,GST_MAP_READ)){const auto size=qMin(qsizetype(map.size/4*4),qsizetype(8192));QMutexLocker lock(&visual->mutex);visual->pcm=QByteArray(reinterpret_cast<const char*>(map.data+map.size-size),size);++visual->revision;gst_buffer_unmap(buffer,&map);}
   }),m_visual.get());gst_object_unref(sink);}
   g_object_set(m_player,"audio-filter",filter,nullptr);gst_object_unref(filter);
  }else {
   auto *spectrum=gst_element_factory_make("spectrum",nullptr);if(spectrum){gst_object_ref_sink(spectrum);g_object_set(spectrum,"bands",guint(1024),"interval",guint64(40000000),"threshold",gint(-80),nullptr);g_object_set(m_player,"audio-filter",spectrum,nullptr);gst_object_unref(spectrum);}
  }
  m_bus=gst_element_get_bus(m_player);m_active=true;
  if(!m_timer){m_timer=new QTimer(this);connect(m_timer,&QTimer::timeout,this,&AudioWorker::poll);}
  m_timer->start(8);
  if(gst_element_set_state(m_player,GST_STATE_PLAYING)==GST_STATE_CHANGE_FAILURE)fail("Não foi possível iniciar a reprodução. Verifique o arquivo e a saída de áudio.");
 }
 void setPlaying(bool playing,quint64 generation){
  if(!m_player||generation!=m_generation)return;
  if(playing&&m_finished){gst_element_seek_simple(m_player,GST_FORMAT_TIME,GstSeekFlags(GST_SEEK_FLAG_FLUSH|GST_SEEK_FLAG_ACCURATE),0);m_finished=false;}
  m_active=playing;m_fadeClock.invalidate();
  if(m_outgoing)gst_element_set_state(m_outgoing,playing?GST_STATE_PLAYING:GST_STATE_PAUSED);
  if(gst_element_set_state(m_player,playing?GST_STATE_PLAYING:GST_STATE_PAUSED)==GST_STATE_CHANGE_FAILURE)fail("Falha ao alterar o estado da reprodução.");else if(m_timer)m_timer->start(8);
 }
 void seek(double seconds,quint64 generation){
  if(!m_player||generation!=m_generation||!std::isfinite(seconds))return;
  stopOutgoing();applyVolumes();
  const gint64 target=gint64(std::max(0.0,seconds)*GST_SECOND);
  if(!gst_element_seek_simple(m_player,GST_FORMAT_TIME,GstSeekFlags(GST_SEEK_FLAG_FLUSH|GST_SEEK_FLAG_ACCURATE),target))emit seekFailed(m_generation);
 }
 void setEqualizer(QVariantList gains,double preamp,bool enabled){m_gains=gains;m_preamp=preamp;m_eqEnabled=enabled;applyEqualizer();}
 void setVolume(double volume){m_volume=volume;applyVolumes();}
signals:
 void resolvedSource(quint64 generation,QUrl source);
 void status(quint64 generation,bool playing,bool loading,bool seekable,double position,double duration,bool transitioning,double transitionProgress);
 void tags(quint64 generation,QVariantMap metadata);
 void levels(quint64 generation,QVariantList values);
 void failed(quint64 generation,QString message);
 void seekFailed(quint64 generation);
 void finished(quint64 generation);
private:
 int m_spectrumRate=44100;
 GstElement *m_outgoing=nullptr;
 QElapsedTimer m_fadeClock;double m_fadeElapsed=0,m_fadeDuration=0;
 double fadeProgress() const {return m_outgoing&&m_fadeDuration>0?std::clamp(m_fadeElapsed/m_fadeDuration,0.0,1.0):1.0;}
 void stopOutgoing(){if(m_outgoing){gst_element_set_state(m_outgoing,GST_STATE_NULL);gst_object_unref(m_outgoing);m_outgoing=nullptr;}m_fadeClock.invalidate();}
 void applyVolumes(){const double progress=fadeProgress();if(m_player)g_object_set(m_player,"volume",m_volume*progress,nullptr);if(m_outgoing)g_object_set(m_outgoing,"volume",m_volume*(1-progress),nullptr);}
 void advanceFade(bool playing){
  if(!m_outgoing)return;
  // Start only after the incoming decoder is audible; pause freezes both sides.
  if(!playing){m_fadeClock.invalidate();return;}
  if(m_fadeClock.isValid())m_fadeElapsed+=m_fadeClock.restart()/1000.0;else m_fadeClock.start();
  if(fadeProgress()>=1)stopOutgoing();applyVolumes();
 }
 void applyEqualizer(){
  static const double frequencies[]={60,170,310,600,1000,3000,6000,12000,14000,16000};
  static const double widths[]={100,180,260,500,1400,3500,5000,5000,3000,3000};
  if(m_equalizer)for(int i=0;i<10;++i){auto *band=gst_child_proxy_get_child_by_index(GST_CHILD_PROXY(m_equalizer),i);if(band){g_object_set(band,"freq",frequencies[i],"bandwidth",widths[i],"gain",m_eqEnabled?m_gains.value(i).toDouble():0.0,nullptr);g_object_unref(band);}}
  if(m_eqPreamp)g_object_set(m_eqPreamp,"volume",m_eqEnabled?std::pow(10.0,m_preamp/20.0):1.0,nullptr);
 }
 void release(){
  stopOutgoing();
  if(m_timer)m_timer->stop();
  if(m_player){gst_element_set_state(m_player,GST_STATE_NULL);gst_object_unref(m_player);m_player=nullptr;}
  if(m_bus){gst_object_unref(m_bus);m_bus=nullptr;}
  if(m_equalizer){gst_object_unref(m_equalizer);m_equalizer=nullptr;}if(m_eqPreamp){gst_object_unref(m_eqPreamp);m_eqPreamp=nullptr;}
  m_visual->clear();
  m_active=false;m_finished=false;m_capsRead=false;
 }
 void fail(const QString &message){const auto generation=m_generation;release();emit failed(generation,message);}
 void readTags(GstTagList *list){
  QVariantMap values;
  const std::pair<const char*,const char*> fields[]={{GST_TAG_TITLE,"title"},{GST_TAG_ARTIST,"artist"},{GST_TAG_ALBUM,"album"},{GST_TAG_AUDIO_CODEC,"codec"}};
  for(const auto &[tag,key]:fields){gchar *value=nullptr;if(gst_tag_list_get_string(list,tag,&value)){values[key]=QString::fromUtf8(value);g_free(value);}}
  guint number=0;if(gst_tag_list_get_uint(list,GST_TAG_TRACK_NUMBER,&number))values["trackNumber"]=number;
  if(gst_tag_list_get_uint(list,GST_TAG_BITRATE,&number)||gst_tag_list_get_uint(list,GST_TAG_NOMINAL_BITRATE,&number))values["bitrate"]=number;
  GstDateTime *dateTime=nullptr;
  if(gst_tag_list_get_date_time(list,GST_TAG_DATE_TIME,&dateTime)){if(gst_date_time_has_year(dateTime))values["year"]=gst_date_time_get_year(dateTime);gst_date_time_unref(dateTime);}
  else {GDate *date=nullptr;if(gst_tag_list_get_date(list,GST_TAG_DATE,&date)){values["year"]=g_date_get_year(date);g_date_free(date);}}
  GstSample *sample=nullptr;
  if(gst_tag_list_get_sample(list,GST_TAG_IMAGE,&sample)||gst_tag_list_get_sample(list,GST_TAG_PREVIEW_IMAGE,&sample)){
   auto *buffer=gst_sample_get_buffer(sample);GstMapInfo map;
   if(buffer&&gst_buffer_get_size(buffer)<8*1024*1024&&gst_buffer_map(buffer,&map,GST_MAP_READ)){
    auto image=QImage::fromData(map.data,int(map.size));gst_buffer_unmap(buffer,&map);
    if(!image.isNull()){image=image.scaled(512,512,Qt::KeepAspectRatio,Qt::SmoothTransformation);QByteArray bytes;QBuffer out(&bytes);out.open(QIODevice::WriteOnly);image.save(&out,"PNG");values["cover"]="data:image/png;base64,"+QString::fromLatin1(bytes.toBase64());}
   }gst_sample_unref(sample);
  }
  if(!values.isEmpty())emit tags(m_generation,values);
 }
 void readCaps(){
  if(m_capsRead)return;
  GstPad *pad=nullptr;g_signal_emit_by_name(m_player,"get-audio-pad",0,&pad);
  if(!pad)return;
  auto *caps=gst_pad_get_current_caps(pad);gst_object_unref(pad);
  if(!caps)return;
  if(!gst_caps_is_empty(caps)){
   const auto *structure=gst_caps_get_structure(caps,0);gint rate=0,channels=0;QVariantMap values;
   if(gst_structure_get_int(structure,"rate",&rate)){values["sampleRate"]=rate;m_spectrumRate=rate;}
   if(gst_structure_get_int(structure,"channels",&channels))values["channels"]=channels;
   if(!values.isEmpty()){emit tags(m_generation,values);m_capsRead=true;}
  }gst_caps_unref(caps);
 }
 void poll(){
  if(!m_player||!m_bus)return;
  for(int count=0;count<128;++count){
   auto *message=gst_bus_pop(m_bus);if(!message)break;
   if(GST_MESSAGE_TYPE(message)==GST_MESSAGE_ERROR){GError *error=nullptr;gchar *debug=nullptr;gst_message_parse_error(message,&error,&debug);QString text=error?QString::fromUtf8(error->message):QString("Erro desconhecido de áudio.");g_clear_error(&error);g_free(debug);gst_message_unref(message);fail(text);return;}
   if(GST_MESSAGE_TYPE(message)==GST_MESSAGE_TAG){GstTagList *list=nullptr;gst_message_parse_tag(message,&list);readTags(list);gst_tag_list_unref(list);}
   if(GST_MESSAGE_TYPE(message)==GST_MESSAGE_ELEMENT){
    const auto *structure=gst_message_get_structure(message);
    if(structure&&gst_structure_has_name(structure,"spectrum")){
     const auto *magnitudes=gst_structure_get_value(structure,"magnitude");QVariantList values;
     if(magnitudes&&GST_VALUE_HOLDS_LIST(magnitudes)){
      const int bins=gst_value_list_get_size(magnitudes);const double nyquist=m_spectrumRate/2.0;
      for(int band=0;band<40;++band){
       const double low=30*std::pow(16000.0/30,band/40.0),high=30*std::pow(16000.0/30,(band+1)/40.0);
       const int begin=std::clamp(int(low/nyquist*bins),0,bins-1),end=std::clamp(int(std::ceil(high/nyquist*bins)),begin+1,bins);
       double db=-80;for(int bin=begin;bin<end;++bin)db=std::max(db,double(g_value_get_float(gst_value_list_get_value(magnitudes,bin))));
       values.append(std::pow(std::clamp((db+65.0)/65.0,0.0,1.0),1.4));
      }emit levels(m_generation,values);
     }
    }
   }
   if(GST_MESSAGE_TYPE(message)==GST_MESSAGE_EOS){m_active=false;m_finished=true;gst_element_set_state(m_player,GST_STATE_PAUSED);gst_message_unref(message);stopOutgoing();emit status(m_generation,false,false,true,0,0,false,1);emit finished(m_generation);return;}
   gst_message_unref(message);
  }
  GstState state=GST_STATE_NULL,pending=GST_STATE_VOID_PENDING;gst_element_get_state(m_player,&state,&pending,0);
  gint64 position=0,duration=0;gst_element_query_position(m_player,GST_FORMAT_TIME,&position);gst_element_query_duration(m_player,GST_FORMAT_TIME,&duration);
  auto *query=gst_query_new_seeking(GST_FORMAT_TIME);gboolean seekable=FALSE;
  if(gst_element_query(m_player,query))gst_query_parse_seeking(query,nullptr,&seekable,nullptr,nullptr);gst_query_unref(query);
  if(state>=GST_STATE_PAUSED)readCaps();
  advanceFade(m_active&&state==GST_STATE_PLAYING);
  emit status(m_generation,state==GST_STATE_PLAYING,m_active&&state<GST_STATE_PLAYING,seekable,std::max(gint64(0),position)/double(GST_SECOND),std::max(gint64(0),duration)/double(GST_SECOND),m_outgoing!=nullptr,fadeProgress());
  m_timer->setInterval(m_active&&state<GST_STATE_PLAYING?8:state==GST_STATE_PLAYING?33:120);
 }
 std::shared_ptr<VisualizationAudio> m_visual;
 bool m_silent=false,m_active=false,m_finished=false,m_capsRead=false;
 double m_volume=0.7;
 quint64 m_generation=0;
 QVariantList m_gains;double m_preamp=0;bool m_eqEnabled=false;
 GstElement *m_equalizer=nullptr,*m_eqPreamp=nullptr;
 GstElement *m_player=nullptr;
 GstBus *m_bus=nullptr;
 QTimer *m_timer=nullptr;
};

AudioEngine::AudioEngine(QObject *parent,bool silentTestSink):QObject(parent),m_worker(new AudioWorker(silentTestSink,m_visualAudio)){
 static std::once_flag once;std::call_once(once,[]{gst_init(nullptr,nullptr);});
 m_worker->moveToThread(&m_thread);connect(&m_thread,&QThread::finished,m_worker,&QObject::deleteLater);
 connect(this,&AudioEngine::requestEqualizer,m_worker,&AudioWorker::setEqualizer);
 connect(this,&AudioEngine::requestLoad,m_worker,&AudioWorker::load);
 connect(this,&AudioEngine::requestPlaying,m_worker,&AudioWorker::setPlaying);
 connect(this,&AudioEngine::requestSeek,m_worker,&AudioWorker::seek);
 connect(this,&AudioEngine::requestVolume,m_worker,&AudioWorker::setVolume);
 connect(this,&AudioEngine::requestClear,m_worker,&AudioWorker::clear);
 connect(m_worker,&AudioWorker::resolvedSource,this,[this](quint64 generation,const QUrl &source){if(generation!=m_generation)return;m_sourceValidated=true;if(m_source!=source){m_source=source;emit changed();}});
 connect(m_worker,&AudioWorker::status,this,[this](quint64 generation,bool playing,bool loading,bool seekable,double position,double duration,bool transitioning,double transitionProgress){
  if(generation!=m_generation)return;
  m_playing=playing;m_loading=loading;m_seekable=seekable;m_position=position;m_transitioning=transitioning;m_transitionProgress=transitionProgress;
  if(duration>0&&std::abs(m_duration-duration)>0.01){m_duration=duration;emit durationChanged();}
  emit changed();
 });
 connect(m_worker,&AudioWorker::tags,this,[this](quint64 generation,const QVariantMap &tags){if(generation!=m_generation)return;for(auto it=tags.begin();it!=tags.end();++it)m_metadata[it.key()]=it.value();emit metadataChanged();});
 connect(m_worker,&AudioWorker::levels,this,[this](quint64 generation,const QVariantList &values){if(generation!=m_generation)return;m_spectrum=values;emit spectrumChanged();});
 connect(m_worker,&AudioWorker::failed,this,[this](quint64 generation,const QString &message){if(generation!=m_generation)return;m_error=message;if(!m_sourceValidated)m_source=QUrl{};m_transitioning=false;m_transitionProgress=1;m_playing=false;m_loading=false;m_seekable=false;m_spectrum.clear();emit changed();emit spectrumChanged();});
 connect(m_worker,&AudioWorker::seekFailed,this,[this](quint64 generation){if(generation!=m_generation)return;m_error="Este arquivo não permite avançar para essa posição.";emit changed();});
 connect(m_worker,&AudioWorker::finished,this,[this](quint64 generation){if(generation!=m_generation)return;m_position=m_duration;m_playing=false;m_loading=false;emit changed();emit ended();});
 m_thread.setObjectName("SonarAudio");m_thread.start();
}
AudioEngine::~AudioEngine(){QMetaObject::invokeMethod(m_worker,"shutdown",Qt::BlockingQueuedConnection);m_thread.quit();m_thread.wait();}
void AudioEngine::setVisualizationEnabled(bool enabled){if(enabled==m_visualAudio->enabled.exchange(enabled))return;if(!enabled)m_visualAudio->clear();emit visualizationEnabledChanged();}
void AudioEngine::clear(){resetState();emit requestClear(m_generation);}
void AudioEngine::resetState(){m_sourceValidated=false;m_transitioning=false;m_transitionProgress=1;m_visualAudio->clear();++m_generation;m_source=QUrl{};m_position=0;m_duration=0;m_playing=false;m_loading=false;m_seekable=false;m_metadata.clear();m_spectrum.clear();m_error.clear();emit changed();emit durationChanged();emit metadataChanged();emit spectrumChanged();}
void AudioEngine::configureEqualizer(const QVariantList &gains,double preamp,bool enabled){
 if(gains.size()!=10||!std::isfinite(preamp))return;QVariantList safe;
 for(const auto &value:gains){bool ok=false;const double gain=value.toDouble(&ok);if(!ok||!std::isfinite(gain))return;safe.append(std::clamp(gain,-12.0,12.0));}
 emit requestEqualizer(safe,std::clamp(preamp,-12.0,12.0),enabled);
}
void AudioEngine::load(const QUrl &source){
 const QUrl requested=source;const double fade=m_playing?m_transitionSeconds:0;resetState();
 if(!requested.isLocalFile()||requested.toLocalFile().isEmpty()){emit requestClear(m_generation);m_error="Arquivo local inexistente ou sem permissão de leitura.";emit changed();return;}
 m_source=requested;m_loading=true;emit changed();emit requestLoad(m_source,m_generation,m_volume,fade);
}
void AudioEngine::play(){if(m_source.isEmpty())return;if(!m_error.isEmpty()){load(m_source);return;}emit requestPlaying(true,m_generation);}
void AudioEngine::pause(){emit requestPlaying(false,m_generation);}
void AudioEngine::seek(double seconds){if(m_seekable&&std::isfinite(seconds))emit requestSeek(std::clamp(seconds,0.0,m_duration),m_generation);}
void AudioEngine::setVolume(double volume){if(!std::isfinite(volume))return;volume=std::clamp(volume,0.0,1.0);if(m_volume==volume)return;m_volume=volume;emit volumeChanged();emit requestVolume(volume);}
#include "AudioEngine.moc"

void AudioEngine::setTransitionSeconds(double seconds){if(!std::isfinite(seconds))return;seconds=std::clamp(seconds,0.0,3.0);if(m_transitionSeconds==seconds)return;m_transitionSeconds=seconds;emit transitionSecondsChanged();}
