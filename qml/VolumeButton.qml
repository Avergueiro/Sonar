import Sonar 1.0
import QtQuick
import QtQuick.Controls
MetalButton {
 id: control
 property real level:70
 property color ink:palette.buttonText
 // Render the curved outline at physical UI resolution, including user zoom.
 property real renderScale:1
 implicitWidth:36;implicitHeight:30;padding:3;clip:true
 Accessible.name:{let language=desktop.language;return desktop.text(level===0?"Restaurar volume":"Silenciar")}
 DesktopToolTip.visible:hovered;DesktopToolTip.text:Accessible.name
 contentItem:Item {
 Canvas {
  id:drawing
  property real resolution:Math.max(1,control.renderScale*Screen.devicePixelRatio)
  width:parent.width*resolution;height:parent.height*resolution
  scale:1/resolution;transformOrigin:Item.TopLeft
  onCanvasSizeChanged:requestPaint()
  Connections {target:control;function onLevelChanged(){drawing.requestPaint()} function onInkChanged(){drawing.requestPaint()}}
  onPaint:{
   let c=getContext("2d");c.reset();c.scale(canvasSize.width/24,canvasSize.height/24)
   c.strokeStyle=control.ink;c.lineWidth=1.7;c.lineCap="round";c.lineJoin="round"
   c.beginPath();c.moveTo(10.5,4.5);c.quadraticCurveTo(11.5,3.8,11.5,5);c.lineTo(11.5,19)
   c.quadraticCurveTo(11.5,20.2,10.5,19.5);c.lineTo(6,16);c.lineTo(3.5,16)
   c.quadraticCurveTo(2.5,16,2.5,15);c.lineTo(2.5,9);c.quadraticCurveTo(2.5,8,3.5,8);c.lineTo(6,8);c.closePath();c.stroke()
   if(control.level>0){
    let count=control.level<34?1:control.level<67?2:3
    for(let i=0;i<count;i++){let x=14+i*2.7,d=2+i*2;c.beginPath();c.moveTo(x,12-d);c.bezierCurveTo(x+1.8,12-d/2,x+1.8,12+d/2,x,12+d);c.stroke()}
   }else{
    c.beginPath();c.arc(17.5,14.5,4.5,0,Math.PI*2);c.stroke();c.beginPath();c.moveTo(14.3,17.7);c.lineTo(20.7,11.3);c.stroke()
   }
  }
 }
}
}
