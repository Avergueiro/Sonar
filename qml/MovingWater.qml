import QtQuick
Item {
 id:water;objectName:"movingWater"
 required property var player
 required property Item scenery
 property bool active:false
 property real phase:0
 readonly property real renderScale:Math.min(1,960/Math.max(1,width),960/Math.max(1,height))
 readonly property int rasterWidth:Math.max(1,Math.ceil(width*renderScale))
 readonly property int rasterHeight:Math.max(1,Math.ceil(height*renderScale))
 readonly property real imageScale:Math.max(scenery.width/1672,scenery.height/941)
 NumberAnimation on phase {from:0;to:Math.PI*2;duration:36000;loops:Animation.Infinite;running:water.active}
 ShaderEffect {
  id:shader;objectName:"waterShader";width:water.rasterWidth;height:water.rasterHeight
  property real phase:water.phase
  property real deep:water.player.themeSpec.lightSource==="jellyfish"?1:0
  property vector2d viewportSize:Qt.vector2d(water.width,water.height)
  property vector2d imageExtent:Qt.vector2d(1672*water.imageScale,941*water.imageScale)
  property vector2d imageOffset:Qt.vector2d(water.scenery.x+(water.scenery.horizontalAlignment===Image.AlignRight?water.scenery.width-imageExtent.x:0),water.scenery.y+(water.scenery.height-imageExtent.y)/2)
  property color tint:water.player.accent
  fragmentShader:"qrc:/assets/shaders/ocean-caustics.frag.qsb"
 }
 ShaderEffectSource {anchors.fill:parent;sourceItem:shader;hideSource:true;live:water.active;textureSize:Qt.size(water.rasterWidth,water.rasterHeight);smooth:true}
}
