import QtQuick
import QtQuick.Controls
MenuItem {
 id:control
 hoverEnabled:true
 readonly property var roles:menu&&menu.roles!==undefined?menu.roles:null
 property color accent:"#adf400"
 property color surface:"#070e0a"
 implicitWidth:Math.max(220,implicitContentWidth+leftPadding+rightPadding+24)
 implicitHeight:32
 contentItem:Text {
  text:control.text;leftPadding:24;rightPadding:8
  color:control.roles?(!control.enabled?control.roles.disabledText:control.roles.primaryText):!control.enabled?"#7f897d":control.highlighted?"#10170b":"#e5ecdf"
  font.pixelSize:12;verticalAlignment:Text.AlignVCenter
 }
 indicator:Text {x:6;anchors.verticalCenter:parent.verticalCenter;text:control.checked?"✓":"";color:control.roles?control.menu.accent:control.highlighted?"#10170b":control.accent}
 background:SquircleSurface {color:control.roles?(control.down?control.roles.pressed:control.highlighted?control.roles.hover:control.roles.menu):control.highlighted&&control.enabled?control.accent:control.surface;radius:desktop.fullSquircle?10:2}
}
