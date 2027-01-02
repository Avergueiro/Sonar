#include "EasterEggController.h"
#include <QCoreApplication>
#include <QKeyEvent>
#include <QQuickItem>
EasterEggController::EasterEggController(QObject *parent):QObject(parent){
 qApp->installEventFilter(this);m_timeout.setSingleShot(true);m_timeout.setInterval(2200);m_cooldown.setSingleShot(true);m_cooldown.setInterval(5000);
 connect(&m_timeout,&QTimer::timeout,this,[this]{reset(true);});
}
EasterEggController::~EasterEggController(){qApp->removeEventFilter(this);}
bool EasterEggController::editable()const {auto *item=m_window?m_window->activeFocusItem():nullptr;return item&&(item->flags().testFlag(QQuickItem::ItemAcceptsInputMethod)||item->inherits("QQuickTextInput")||item->inherits("QQuickTextEdit"));}
void EasterEggController::reset(bool replay){m_timeout.stop();const int seek=m_seek;m_index=0;m_seek=0;if(replay&&seek)emit fallbackSeek(seek);}
bool EasterEggController::eventFilter(QObject *object,QEvent *event){
 if(object!=m_window)return false;
 if(event->type()==QEvent::FocusOut){reset(false);return false;}
 if(event->type()!=QEvent::ShortcutOverride&&event->type()!=QEvent::KeyPress)return false;
 if(!m_enabled||!m_window||!m_window->isActive()||editable()||m_cooldown.isActive()){reset(false);return false;}
 auto *key=static_cast<QKeyEvent*>(event);
 if(key->modifiers()&(Qt::ControlModifier|Qt::AltModifier|Qt::MetaModifier)||key->isAutoRepeat()){reset(true);return false;}
 const int code=key->key();const bool arrow=code==Qt::Key_Left||code==Qt::Key_Right;
 // Only reserve seek keys after the distinctive Up Up Down Down prefix.
 // Incomplete sequences release their pending seek, ordinary shortcuts pass through.
 if(event->type()==QEvent::ShortcutOverride){if(m_index>=4&&arrow){key->accept();return true;}return false;}
 const int sequence[]={Qt::Key_Up,Qt::Key_Up,Qt::Key_Down,Qt::Key_Down,Qt::Key_Left,Qt::Key_Right,Qt::Key_Left,Qt::Key_Right,Qt::Key_B,Qt::Key_A};
 if(code!=sequence[m_index]){const bool reserved=m_index>=4&&arrow;reset(true);if(reserved){emit fallbackSeek(code==Qt::Key_Left?-5:5);return true;}if(code==Qt::Key_Up){m_index=1;m_timeout.start();}return false;}
 const bool consume=m_index>=4;
 if(arrow)m_seek+=code==Qt::Key_Left?-5:5;
 ++m_index;m_timeout.start();
 if(m_index==10){reset(false);m_cooldown.start();emit found();}
 return consume;
}
