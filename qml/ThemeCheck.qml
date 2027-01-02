import QtQuick
import QtQuick.Controls
CheckBox {
 id:control
 property color accent:"#adf400"
 property color surface:"#070e0a"
 implicitHeight:30
 indicator:SquircleSurface {x:control.leftPadding;y:(control.height-height)/2;width:19;height:19;radius:desktop.fullSquircle?12:3;color:control.checked?control.accent:control.surface;border.color:control.accent
  Text {anchors.centerIn:parent;text:control.checked?"✓":"";color:control.palette.highlightedText;font.pixelSize:15}
 }
 contentItem:Text {text:control.text;leftPadding:27;color:control.palette.text;verticalAlignment:Text.AlignVCenter;font.pixelSize:12}
}
