import QtQuick
import QtQuick.Controls
// Qt 6.8+ owns its popup window. Older Qt uses the shared native presentation
// adapter, while the QML menu remains the sole owner of actions and checked state.
Menu {
 id:control
 Component.onCompleted:if("popupType" in control)control.popupType=Popup.Window
 onAboutToShow:if(!("popupType" in control))Qt.callLater(function(){
  if(control.visible){desktop.showNativeMenu(control);control.close()}
 })
}
