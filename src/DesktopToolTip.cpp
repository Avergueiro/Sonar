#include "DesktopToolTip.h"
#include <QApplication>
#include <QToolTip>
#include <QCursor>
#include <QPalette>
#include <optional>
#include <QEvent>
#include <QQuickWindow>
QPointer<DesktopToolTip> DesktopToolTip::s_owner;
namespace {
std::optional<QPalette> previousTooltipPalette;
void restoreTooltipPalette(){
 if(previousTooltipPalette){QToolTip::setPalette(*previousTooltipPalette);previousTooltipPalette.reset();}
}
}
DesktopToolTip::DesktopToolTip(QObject *parent):QObject(parent),m_item(qobject_cast<QQuickItem*>(parent)){
 m_timer.setSingleShot(true);connect(&m_timer,&QTimer::timeout,this,&DesktopToolTip::show);
 if(m_item)connect(m_item,&QQuickItem::visibleChanged,this,[this]{if(!m_item->isVisible())hide();});
}
DesktopToolTip::~DesktopToolTip(){hide();}
void DesktopToolTip::hide(){qApp->removeEventFilter(this);m_timer.stop();if(s_owner==this){QToolTip::hideText();restoreTooltipPalette();s_owner=nullptr;}}
void DesktopToolTip::setVisible(bool value){if(m_visible==value)return;m_visible=value;emit visibleChanged();if(value){qApp->installEventFilter(this);m_timer.start(qMax(0,m_delay));}else hide();}
void DesktopToolTip::setText(const QString &text){if(m_text==text)return;m_text=text;emit textChanged();if(s_owner==this)show();}
void DesktopToolTip::show(){
 if(!m_visible||m_text.isEmpty()||!m_item||!m_item->isVisible()||!m_item->isEnabled()||!m_item->window()||!m_item->window()->isVisible())return;
 const auto surface=m_item->window()->property("tooltipSurface").value<QColor>();
 if(surface.isValid()&&surface.alpha()>0){
  if(!previousTooltipPalette)previousTooltipPalette=QToolTip::palette();
  auto palette=*previousTooltipPalette;
  palette.setColor(QPalette::ToolTipBase,surface);
  palette.setColor(QPalette::ToolTipText,m_item->window()->property("tooltipInk").value<QColor>());
  QToolTip::setPalette(palette);
 }else restoreTooltipPalette();
 s_owner=this;QToolTip::showText(QCursor::pos(),m_text.toHtmlEscaped(),nullptr,{},m_timeout);
}
bool DesktopToolTip::eventFilter(QObject *,QEvent *event){
 if(event->type()==QEvent::ApplicationDeactivate||event->type()==QEvent::MouseButtonPress||event->type()==QEvent::KeyPress)hide();
 return false;
}
