import QtQuick

Item {
 id:clipper
 default property alias content:contentLayer.data
 property bool maskingEnabled:false
 property var cornerRadii:[28,28,28,28]
 Item {
  id:contentLayer;anchors.fill:parent
  layer.enabled:clipper.maskingEnabled
  layer.smooth:true
  layer.effect:ShaderEffect {
   property variant source
   property variant maskSource:alphaMask
   fragmentShader:Qt.resolvedUrl("../assets/shaders/squircle-mask.frag.qsb")
  }
 }
 SquircleSurface {
  id:alphaMask;anchors.fill:parent;visible:false
  layer.enabled:clipper.maskingEnabled;layer.smooth:true
  color:"white";border.width:0;cornerRadii:clipper.cornerRadii
 }
}
