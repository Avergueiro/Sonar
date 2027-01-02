import QtQuick.Effects
import QtQuick
import QtQuick.Controls

Item {
 id:slot
 property url maskSource:""
 layer.enabled:maskSource.toString()!==""
 layer.effect:MultiEffect {maskEnabled:true;maskSource:clipMask;maskThresholdMin:0.5;maskSpreadAtMin:0.0}
 Image {id:clipMask;source:slot.maskSource;visible:false;width:slot.width;height:slot.height}
 required property var player
 objectName:"wmpVisualizationSlot"
 clip:true
 function registerSlot(){
  if(visible&&player.skinWindow)player.registerSkinSlot(slot)
  else if(player.skinVisualizationSlot===slot)player.skinVisualizationSlot=null
 }
 Component.onCompleted:Qt.callLater(registerSlot)
 onVisibleChanged:registerSlot()
 Component.onDestruction:if(player.skinVisualizationSlot===slot)player.skinVisualizationSlot=null
 Rectangle {anchors.fill:parent;color:"black"}
 Spectrum {
  anchors.fill:parent;accent:"#80ee60";simulated:slot.player.demoMode;sourceLevels:audioEngine.spectrum
  visible:slot.player.visualizationMode!==1||!slot.player.skinVisualizationView||slot.player.skinVisualizationView.error!==""
  running:visible&&slot.visible&&slot.player.playing
 }
 HoverHandler {id:hover}
 SkinToolTip {visible:hover.hovered;text:slot.player.skinVisualizationView&&slot.player.skinVisualizationView.error?slot.player.skinVisualizationView.error:slot.player.skinApi.visualTitle}
}
