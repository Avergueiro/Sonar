// projectM 4 host. Engine ownership and every GL call stay on Qt's render thread.
#ifdef _WIN32
#include <GL/glew.h>
#endif
#include "ProjectMView.h"
#include "ProjectMPaths.h"
#include "PresetStore.h"
#include <projectM-4/projectM.h>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions>
#include <QQuickOpenGLUtils>
#include <QQuickWindow>
#include <QDirIterator>
#include <QFile>
#include <array>
#include <cstring>
#include <stdexcept>

class ModernProjectMRenderer final : public QQuickFramebufferObject::Renderer {
 projectm_handle m_engine=nullptr;
 QPointer<ProjectMView> m_item;
 std::shared_ptr<VisualizationAudio> m_audio;
 QStringList m_paths;
 QString m_presetError;
 QString m_loadedPath;
 QSize m_size;
 quint64 m_revision=0;
 int m_requested=0,m_selected=-1,m_quality=50;
 bool m_running=false,m_failed=false,m_reported=false;
 void report(const QString &error){const auto item=m_item;if(item)QMetaObject::invokeMethod(item,[item,error]{if(item)item->report(error);},Qt::QueuedConnection);}
public:
 ~ModernProjectMRenderer() override {if(m_engine)projectm_destroy(m_engine);}
 QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override {
  // Tiny classic-skin slots still need a useful internal render target.
  QSize limited(qMax(64,size.width()*m_quality/100),qMax(64,size.height()*m_quality/100));
  GLint maximum=0;QOpenGLContext::currentContext()->functions()->glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maximum);
  const int cap=qMax(1,qMin(4096,maximum));if(limited.width()>cap||limited.height()>cap)limited.scale(cap,cap,Qt::KeepAspectRatio);
  QOpenGLFramebufferObjectFormat format;format.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
  return new QOpenGLFramebufferObject(limited,format);
 }
 void synchronize(QQuickFramebufferObject *item) override {
  auto *view=static_cast<ProjectMView*>(item);m_item=view;
  if(m_quality!=view->quality()){m_quality=view->quality();invalidateFramebufferObject();}
  if(m_requested!=view->presetIndex()){m_requested=view->presetIndex();m_failed=false;m_reported=false;}
  if(m_paths!=view->presetPaths()){m_failed=false;m_reported=false;}
  m_paths=view->presetPaths();m_running=view->running();
  m_audio=view->audio()?view->audio()->visualizationAudio():nullptr;
 }
 void render() override {
  auto *context=QOpenGLContext::currentContext();auto *gl=context->functions();
  QQuickOpenGLUtils::resetOpenGLState();
  if(m_failed){framebufferObject()->bind();gl->glClearColor(0,0,0,1);gl->glClear(GL_COLOR_BUFFER_BIT);QQuickOpenGLUtils::resetOpenGLState();return;}
  try {
   const auto format=context->format();
   if(context->isOpenGLES()||format.majorVersion()<3||(format.majorVersion()==3&&format.minorVersion()<3))throw std::runtime_error("projectM 4 requer OpenGL 3.3; usando o espectro.");
   if(m_paths.isEmpty())throw std::runtime_error("Presets projectM não encontrados.");
   if(!m_engine){
#ifdef Q_OS_WIN
    glewExperimental=GL_TRUE;
    if(glewInit()!=GLEW_OK)throw std::runtime_error("Falha ao inicializar OpenGL para projectM.");
    while(gl->glGetError()!=GL_NO_ERROR){}
#endif
    m_engine=projectm_create();if(!m_engine)throw std::runtime_error("Falha ao criar projectM 4.");
    projectm_set_preset_switch_failed_event_callback(m_engine,[](const char*,const char *message,void *data){static_cast<ModernProjectMRenderer*>(data)->m_presetError=message&&*message?QString::fromUtf8(message):QStringLiteral("Falha ao carregar o preset.");},this);
    projectm_set_preset_locked(m_engine,true);projectm_set_hard_cut_enabled(m_engine,false);
    projectm_set_fps(m_engine,30);projectm_set_soft_cut_duration(m_engine,3);
    projectm_set_aspect_correction(m_engine,true);
    const auto textureDir=QDir(projectMPresetDirectory()).absoluteFilePath("../textures").toUtf8();
    const char *paths[]={textureDir.constData()};projectm_set_texture_search_paths(m_engine,paths,1);
   }
   const auto size=framebufferObject()->size();
   if(size!=m_size){projectm_set_window_size(m_engine,size.width(),size.height());projectm_set_mesh_size(m_engine,m_quality>=75?64:32,m_quality>=75?48:24);m_size=size;const auto item=m_item;if(item)QMetaObject::invokeMethod(item,[item,size]{if(item)item->reportSize(size);},Qt::QueuedConnection);}
   const auto requestedPath=m_paths.value(m_requested);
   if(requestedPath.isEmpty())throw std::runtime_error("Preset indisponível.");
   if(m_loadedPath!=requestedPath){
    QFile file(requestedPath);if(!file.open(QIODevice::ReadOnly))throw std::runtime_error("Não foi possível abrir o preset.");
    auto data=file.read(4*1024*1024+1);if(data.size()>4*1024*1024)throw std::runtime_error("Preset maior que 4 MiB.");
    if(data.startsWith("\xEF\xBB\xBF"))data.remove(0,3);
    m_presetError.clear();projectm_load_preset_data(m_engine,data.constData(),m_selected>=0);
    if(!m_presetError.isEmpty())throw std::runtime_error(m_presetError.toStdString());
    m_selected=m_requested;m_loadedPath=requestedPath;
   }
   QByteArray pcm;
   if(m_running&&m_audio){QMutexLocker lock(&m_audio->mutex);if(m_audio->revision!=m_revision){m_revision=m_audio->revision;pcm=m_audio->pcm;}}
   if(!pcm.isEmpty()){
    std::array<int16_t,4096> samples{};const auto bytes=qMin(pcm.size()/4*4,qsizetype(sizeof(samples)));std::memcpy(samples.data(),pcm.constData(),size_t(bytes));
    projectm_pcm_add_int16(m_engine,samples.data(),unsigned(bytes/4),PROJECTM_STEREO);
   }else if(!m_running){std::array<int16_t,1024> silence{};projectm_pcm_add_int16(m_engine,silence.data(),512,PROJECTM_STEREO);}
   // The local projectM patch preserves this target (upstream 4.1.8 uses FBO 0).
   framebufferObject()->bind();gl->glViewport(0,0,size.width(),size.height());
   gl->glDisable(GL_SCISSOR_TEST);gl->glDisable(GL_DEPTH_TEST);gl->glDisable(GL_STENCIL_TEST);gl->glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
   projectm_opengl_render_frame(m_engine);
   if(!m_reported){m_reported=true;report({});}
  }catch(const std::exception &error){m_failed=true;report(QString::fromUtf8(error.what()));}
   catch(...){m_failed=true;report("Falha na visualização projectM 4; usando o espectro.");}
  QQuickOpenGLUtils::resetOpenGLState();
 }
};

ProjectMView::ProjectMView(QQuickItem *parent):QQuickFramebufferObject(parent){
 setMirrorVertically(true);
 connect(this,&QQuickItem::windowChanged,this,[this](QQuickWindow *window){if(window)QTimer::singleShot(0,this,[this,window]{if(window->rendererInterface()->graphicsApi()!=QSGRendererInterface::OpenGL)report("OpenGL indisponível; usando o espectro.");});});
 const auto catalog=PresetStore::scan(projectMPresetDirectory(),PresetStore::userDirectory());m_paths=catalog.paths;m_names=catalog.names;
 m_timer.setInterval(33);connect(&m_timer,&QTimer::timeout,this,[this]{if(m_running&&isVisible()&&window()&&window()->isVisible()&&window()->visibility()!=QWindow::Minimized)update();});m_timer.start();
}
QQuickFramebufferObject::Renderer *ProjectMView::createRenderer() const{return new ModernProjectMRenderer;}
QVariantMap ProjectMView::importPresets(const QVariantList &files){
 const auto selected=m_paths.value(m_preset);
 const auto result=PresetStore::importFiles(files,projectMPresetDirectory(),PresetStore::userDirectory());
 const auto catalog=PresetStore::scan(projectMPresetDirectory(),PresetStore::userDirectory());
 if(catalog.paths!=m_paths){m_paths=catalog.paths;m_names=catalog.names;m_preset=qMax(0,m_paths.indexOf(selected));emit presetCatalogChanged();emit presetIndexChanged();update();}
 return result;
}
