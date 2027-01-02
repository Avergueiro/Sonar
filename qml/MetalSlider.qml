import QtQuick
import QtQuick.Controls
Slider {
 id: control
 property color accent: "#c6d85b"
 implicitHeight: orientation===Qt.Vertical ? 150 : 22
 implicitWidth: orientation===Qt.Vertical ? 20 : 120
 background: Rectangle {
  x: control.orientation===Qt.Vertical ? (control.width-width)/2 : control.leftPadding
  y: control.orientation===Qt.Vertical ? control.topPadding : (control.height-height)/2
  width: control.orientation===Qt.Vertical ? 5 : control.availableWidth
  height: control.orientation===Qt.Vertical ? control.availableHeight : 5
  radius:2;color:Qt.rgba(control.palette.buttonText.r,control.palette.buttonText.g,control.palette.buttonText.b,.18);border.color:Qt.rgba(control.palette.buttonText.r,control.palette.buttonText.g,control.palette.buttonText.b,.20)
  Rectangle {
   anchors.left:parent.left;anchors.bottom:parent.bottom
   width:control.orientation===Qt.Vertical ? parent.width : control.position*parent.width
   height:control.orientation===Qt.Vertical ? control.position*parent.height : parent.height
   radius:2;color:control.accent
  }
 }
 handle:SquircleSurface {
  x: control.orientation===Qt.Vertical ? (control.width-width)/2 : control.leftPadding+control.visualPosition*(control.availableWidth-width)
  y: control.orientation===Qt.Vertical ? control.topPadding+control.visualPosition*(control.availableHeight-height) : (control.height-height)/2
  width:control.orientation===Qt.Vertical ? 13 : 8;height:control.orientation===Qt.Vertical ? 8 : 12
  radius:desktop.fullSquircle?4:1;color:control.pressed?control.accent:control.palette.buttonText;border.color:Qt.darker(control.accent,1.4)
 }
}
