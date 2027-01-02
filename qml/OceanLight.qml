import QtQuick
Item {
 id:light;objectName:"oceanLight"
 required property var player
 required property Item scenery
 property bool active:false
 readonly property bool bioluminescent:player.themeSpec.lightSource==="jellyfish"
 readonly property real imageScale:Math.max(scenery.width/1672,scenery.height/941)
 readonly property real paintedWidth:1672*imageScale
 readonly property real paintedHeight:941*imageScale
 readonly property real offsetX:scenery.horizontalAlignment===Image.AlignRight?scenery.width-paintedWidth:0
 property real pulse:0
 SequentialAnimation on pulse {
  running:light.active;loops:Animation.Infinite
  NumberAnimation {from:0;to:1;duration:light.bioluminescent?3400:4600;easing.type:Easing.InOutSine}
  NumberAnimation {from:1;to:0;duration:light.bioluminescent?4100:5900;easing.type:Easing.InOutSine}
 }
 Canvas {
  id:shade;visible:light.bioluminescent;width:960;height:540
  x:light.scenery.x+light.offsetX;y:light.scenery.y+(light.scenery.height-light.paintedHeight)/2
  scale:light.paintedWidth/960;transformOrigin:Item.TopLeft
  property color base:light.player.base
  onBaseChanged:requestPaint()
  onPaint:{const c=getContext("2d");c.reset();let g=c.createRadialGradient(0,0,0,0,0,700);g.addColorStop(0,Qt.rgba(base.r,base.g,base.b,.96));g.addColorStop(.5,Qt.rgba(base.r,base.g,base.b,.65));g.addColorStop(1,"transparent");c.fillStyle=g;c.fillRect(0,0,width,height)}
 }
 Canvas {
  id:glow;objectName:"oceanLightTexture";width:960;height:540
  x:light.scenery.x+light.offsetX;y:light.scenery.y+(light.scenery.height-light.paintedHeight)/2
  scale:light.paintedWidth/960;transformOrigin:Item.TopLeft
  opacity:light.bioluminescent?.12+light.pulse*.23:.10+light.pulse*.18
  property bool selfLit:light.bioluminescent
  property color tint:light.player.accent
  onSelfLitChanged:requestPaint();onTintChanged:requestPaint()
  onPaint:{
   const c=getContext("2d");c.reset()
   function halo(x,y,r,color){let g=c.createRadialGradient(x,y,0,x,y,r);g.addColorStop(0,color);g.addColorStop(.35,Qt.rgba(color.r,color.g,color.b,.5));g.addColorStop(1,"transparent");c.fillStyle=g;c.fillRect(x-r,y-r,r*2,r*2)}
   if(selfLit){halo(864,78,104,Qt.rgba(.78,.66,1,1));halo(750,130,62,Qt.rgba(.58,.45,1,1))}
   else {
    // Feather each beam laterally as well as vertically; cache this texture once.
    for(let ray=0;ray<4;ray++)for(let y=0;y<540;y+=3){
     const t=y/540,center=32+ray*19+(135+ray*78)*t,radius=9+44*t,alpha=.78*(1-t)*(1-t)*(ray%2?.72:1)
     const color=Qt.rgba(.65+tint.r*.35,.65+tint.g*.35,.65+tint.b*.35,alpha)
     const g=c.createLinearGradient(center-radius,y,center+radius,y);g.addColorStop(0,"transparent");g.addColorStop(.5,color);g.addColorStop(1,"transparent");c.fillStyle=g;c.fillRect(center-radius,y,radius*2,3)
    }
    halo(70,10,175,Qt.rgba(tint.r,tint.g,tint.b,.8))
   }
  }
 }
}
