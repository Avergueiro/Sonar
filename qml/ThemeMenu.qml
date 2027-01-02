import QtQuick
import QtQuick.Controls
DesktopMenu {
 id:control
 delegate:ThemeMenuItem {accent:control.accent;surface:control.surface}
 transformOrigin:Popup.TopLeft
 implicitWidth:{let size=220;for(let i=0;i<count;i++){let entry=itemAt(i);if(entry)size=Math.max(size,entry.implicitWidth)}return size+leftPadding+rightPadding}
 property var roles:null
 readonly property color menuSurface:roles?roles.menu:surface
 readonly property color menuInk:roles?roles.primaryText:"#e5ecdf"
 property color accent:"#adf400"
 property color surface:"#070e0a"
 palette.window:menuSurface
 palette.base:menuSurface
 palette.text:menuInk
 palette.windowText:menuInk
 palette.buttonText:menuInk
 palette.highlight:accent
 palette.highlightedText:roles?roles.accentText:"#10170b"
 background:SquircleSurface {color:control.menuSurface;border.color:control.roles?control.roles.border:control.accent;radius:desktop.fullSquircle?12:3}
}
