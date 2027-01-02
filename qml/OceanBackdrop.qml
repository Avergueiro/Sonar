import QtQuick
import QtQuick.Window

Item {
 id:ocean
 objectName:"oceanBackdrop"
 required property var player
 clip:true
 readonly property bool windowRenderable:player.visibility===Window.Windowed||player.visibility===Window.Maximized||player.visibility===Window.FullScreen
 readonly property bool motionActive:!player.lite&&player.backgroundEffect!==0&&player.backgroundMotion&&player.effectsEnabled&&player.visible&&windowRenderable&&visible
 readonly property bool lightActive:motionActive&&(player.backgroundEffect===2||player.backgroundEffect===3)
 property real drift:0
 SequentialAnimation on drift {
  running:ocean.motionActive&&ocean.player.backgroundEffect===1;loops:Animation.Infinite
  NumberAnimation {from:0;to:1;duration:26000;easing.type:Easing.InOutSine}
  NumberAnimation {from:1;to:0;duration:31000;easing.type:Easing.InOutSine}
 }
 Rectangle {anchors.fill:parent;gradient:Gradient {GradientStop {position:0;color:ocean.player.themeSpec.gradientTop||ocean.player.base} GradientStop {position:1;color:ocean.player.themeSpec.gradientBottom||ocean.player.base}}}
 Image {
  id:sceneImage;objectName:"oceanScenery";visible:!ocean.player.lite
  width:parent.width*1.06;height:parent.height*1.06
  x:-parent.width*.03+(ocean.drift-.5)*14;y:-parent.height*.03+(ocean.drift-.5)*8
  source:ocean.player.lite?"":"qrc:/assets/themes/"+ocean.player.themeSpec.ocean+"-ocean.png"
  sourceSize:Qt.size(1672,941);asynchronous:true;mipmap:true;fillMode:Image.PreserveAspectCrop
  horizontalAlignment:ocean.player.themeSpec.alignment==="right"?Image.AlignRight:Image.AlignLeft
 }
 // Smoky glass keeps scenery visible while controlling contrast beneath content.
 Rectangle {visible:!ocean.player.lite;anchors.fill:parent;color:Qt.rgba(ocean.player.base.r,ocean.player.base.g,ocean.player.base.b,.38)}
 Rectangle {visible:!ocean.player.lite;anchors.fill:parent
  gradient:Gradient {
   GradientStop {position:0;color:Qt.rgba(1,1,1,.065)}
   GradientStop {position:.45;color:"transparent"}
   GradientStop {position:1;color:Qt.rgba(ocean.player.accent.r,ocean.player.accent.g,ocean.player.accent.b,.035)}
  }
 }
 Loader {anchors.fill:parent;active:!ocean.player.lite&&ocean.player.backgroundEffect===2;sourceComponent:Component {OceanLight {player:ocean.player;scenery:sceneImage;active:ocean.lightActive}}}
 Loader {anchors.fill:parent;active:!ocean.player.lite&&ocean.player.backgroundEffect===3;sourceComponent:Component {MovingWater {player:ocean.player;scenery:sceneImage;active:ocean.lightActive}}}
}

