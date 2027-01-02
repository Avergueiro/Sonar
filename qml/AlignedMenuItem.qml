import QtQuick
import QtQuick.Controls
MenuItem {
 id:entry
 property var roles:null
 property Item themedBackground: SquircleSurface {visible:!!entry.roles;radius:desktop.fullSquircle?10:2
  color:!entry.roles?"transparent":entry.down?entry.roles.pressed:entry.highlighted?entry.roles.hover:entry.roles.menu
 }
 Binding {target:entry;property:"background";value:themedBackground;when:!!entry.roles}
 implicitWidth:Math.max(220,implicitContentWidth+leftPadding+rightPadding)
 implicitHeight:32
 padding:6
 contentItem:Text {
  text:entry.text
  font:entry.font
  color:entry.roles?(entry.enabled?entry.roles.primaryText:entry.roles.disabledText):entry.enabled?entry.palette.windowText:entry.palette.mid
  leftPadding:24
  rightPadding:24
  verticalAlignment:Text.AlignVCenter
 }
 indicator:Text {
  x:entry.leftPadding+2
  anchors.verticalCenter:parent.verticalCenter
  text:entry.checked?"✓":""
  color:entry.roles?entry.roles.primaryText:entry.palette.windowText
  font:entry.font
 }
}
