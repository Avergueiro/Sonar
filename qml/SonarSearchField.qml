import QtQuick
import QtQuick.Controls

TextField {
 id:field
 required property string clearLabel
 // Phase 2A Windows/Qt 6.12 shim (sanctioned divergence, see PHASE2_REPORT.md):
 // QQC2 TextField lacks selectedTextColor (it exists on QtQuick TextEdit).
 // Absorb caller assignments from Main.qml and PresetBrowser.qml.
 property color selectedTextColor: "transparent"
 rightPadding:leftPadding+(clearButton.visible?clearButton.width+4:0)

 MetalButton {
  id:clearButton
  objectName:"clearSearchButton"
  anchors.right:parent.right
  anchors.rightMargin:3
  anchors.verticalCenter:parent.verticalCenter
  width:26
  height:Math.min(parent.height,28)
  visible:field.text.length>0
  text:"×"
  textSize:18
  Accessible.name:field.clearLabel
  onClicked:{
   field.clear()
   field.forceActiveFocus()
  }
 }
}
