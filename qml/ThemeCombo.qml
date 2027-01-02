import QtQuick
import QtQuick.Controls
ComboBox {
 id:control
 property bool alwaysScroll:false
 property color accent:"#adf400"
 property color surface:"#070e0a"
 property color base:"#101c13"
 implicitHeight:32
 contentItem:Text {text:control.displayText;color:control.palette.text;verticalAlignment:Text.AlignVCenter;leftPadding:10;rightPadding:28;elide:Text.ElideRight;font.pixelSize:12}
 background:SquircleSurface {radius:desktop.fullSquircle?12:3;border.color:control.activeFocus?control.accent:Qt.lighter(control.base,2);topColor:Qt.lighter(control.base,1.5);bottomColor:control.base}
 indicator:Text {text:"▾";color:control.accent;x:control.width-width-10;y:(control.height-height)/2}
 delegate:ItemDelegate {required property var modelData;required property int index;width:control.width-(control.alwaysScroll?18:0);text:modelData;contentItem:Text {text:parent.text;color:control.highlightedIndex===parent.index?control.accent:control.palette.text;verticalAlignment:Text.AlignVCenter} background:SquircleSurface {radius:desktop.fullSquircle?10:0;color:control.highlightedIndex===parent.index?control.base:control.surface}}
 popup.contentItem:ListView {
  clip:true;implicitHeight:contentHeight;model:control.popup.visible?control.delegateModel:null
  currentIndex:control.highlightedIndex;boundsBehavior:Flickable.StopAtBounds
  ScrollBar.vertical:OverflowScrollBar {objectName:"comboScrollBar";width:14;minimumSize:0.08
   contentItem:Rectangle {implicitWidth:10;radius:desktop.fullSquircle?12:4;color:control.accent}
   background:SquircleSurface {color:control.base;radius:desktop.fullSquircle?12:4}
  }
 }
 popup.background:SquircleSurface {color:control.surface;border.color:control.accent;radius:desktop.fullSquircle?12:3}
}
