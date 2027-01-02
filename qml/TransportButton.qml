import QtQuick
import QtQuick.Controls
MetalButton {
 id:control
 property real renderScale:1
 property string symbol:text
 property color ink:clickFeedback>0?Qt.lighter(accent,1.5):objectName==="playButton"?palette.highlightedText:lit?accent:palette.buttonText
 implicitWidth:40;implicitHeight:36;padding:8
 sheenEnabled:true
 contentItem:Item {
 Canvas {
  id:icon
  property real density:Math.max(1,control.renderScale*Screen.devicePixelRatio)
  property real side:Math.min(parent.width,parent.height)
  width:Math.ceil(side*density);height:width
  x:(parent.width-side)/2;y:(parent.height-side)/2
  scale:1/density;transformOrigin:Item.TopLeft
  onCanvasSizeChanged:requestPaint()
  Connections {target:control;function onSymbolChanged(){icon.requestPaint()} function onInkChanged(){icon.requestPaint()}}
  onPaint:{
   let c=getContext("2d");c.reset();c.scale(canvasSize.width/24,canvasSize.height/24)
   c.fillStyle=control.ink;c.strokeStyle=control.ink;c.lineWidth=2.2;c.lineCap="round";c.lineJoin="round"
   let s=control.symbol
   function triangle(x1,y1,x2,y2,x3,y3){c.beginPath();c.moveTo(x1,y1);c.lineTo(x2,y2);c.lineTo(x3,y3);c.closePath();c.fill()}
   function arrow(x,y,d){c.beginPath();c.moveTo(x-d*3,y-3);c.lineTo(x,y);c.lineTo(x-d*3,y+3);c.stroke()}
   if(s==="▶")triangle(6,3,21,12,6,21)
   else if(s==="Ⅱ"){c.fillRect(5,3,5,18);c.fillRect(14,3,5,18)}
   else if(s==="|◀"){c.fillRect(3,4,3,16);triangle(20,4,7,12,20,20)}
   else if(s==="▶|"){c.fillRect(18,4,3,16);triangle(4,4,17,12,4,20)}
   else if(s==="♥"||s==="♡"){
    c.beginPath();c.moveTo(12,21);c.bezierCurveTo(9,18,2,13,2,7);c.bezierCurveTo(2,1,9,1,12,6);c.bezierCurveTo(15,1,22,1,22,7);c.bezierCurveTo(22,13,15,18,12,21);c.closePath();if(s==="♥")c.fill();else c.stroke()
   }else if(s==="★"||s==="☆"){
    c.beginPath();for(let i=0;i<10;i++){let a=-Math.PI/2+i*Math.PI/5,r=i%2?4.6:10;let x=12+Math.cos(a)*r,y=12+Math.sin(a)*r;if(i===0)c.moveTo(x,y);else c.lineTo(x,y)}c.closePath();if(s==="★")c.fill();else c.stroke()
   }else if(s==="⤨"){
    c.beginPath();c.moveTo(3,6);c.bezierCurveTo(10,6,13,18,21,18);c.stroke();arrow(21,18,1)
    c.beginPath();c.moveTo(3,18);c.bezierCurveTo(10,18,13,6,21,6);c.stroke();arrow(21,6,1)
   }else{
    c.beginPath();c.moveTo(5,10);c.lineTo(5,8);c.quadraticCurveTo(5,5,9,5);c.lineTo(20,5);c.stroke();arrow(20,5,1)
    c.beginPath();c.moveTo(19,14);c.lineTo(19,16);c.quadraticCurveTo(19,19,15,19);c.lineTo(4,19);c.stroke();arrow(4,19,-1)
    if(s==="↻1"){c.font="bold 11px sans-serif";c.textAlign="center";c.fillText("1",12,16)}
   }
  }
 }
 }
 background:SquircleSurface {
  objectName:"transportSurface"
  radius:control.objectName==="playButton"?16:12
  color:control.objectName==="playButton"?control.accent:control.lit?Qt.rgba(control.accent.r,control.accent.g,control.accent.b,0.13):control.hovered?Qt.rgba(control.accent.r,control.accent.g,control.accent.b,.12):"transparent"
  topColor:control.objectName==="playButton"&&control.fullSquircle?Qt.lighter(control.accent,1.06):color
  bottomColor:control.objectName==="playButton"&&control.fullSquircle?control.palette.light:color
  border.color:control.visualFocus?control.accent:"transparent"
 }
}
