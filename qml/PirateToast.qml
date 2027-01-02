import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Rectangle {
 id:toast
 property var translate:function(s){return s}
 property color accent:"#adf400"
 property color surface:"#070e0a"
 property bool reducedMotion:false
 property real phase:0
 width:Math.min(420,parent.width-32);height:155;radius:8;color:surface;border.color:accent
 opacity:expiry.running?1:0
 visible:expiry.running||opacity>0
 Behavior on opacity {
  NumberAnimation {duration:toast.reducedMotion?0:220;easing.type:Easing.InOutQuad}
 }
 function show(){expiry.restart()}
 Accessible.role:Accessible.AlertMessage;Accessible.name:translate("Captain, your music is safely aboard.")
 Timer {id:expiry;interval:5000}
 NumberAnimation on phase {from:0;to:Math.PI*2;duration:1800;loops:Animation.Infinite;running:toast.visible&&!toast.reducedMotion}
 onPhaseChanged:waves.requestPaint()
 Canvas {id:waves;anchors.fill:parent;anchors.margins:10;onPaint:{let c=getContext("2d");c.reset();c.strokeStyle=toast.accent;c.lineWidth=1.4;c.globalAlpha=0.4;for(let row=0;row<2;row++){c.beginPath();for(let x=0;x<width;x+=3){let y=height-12+row*6+Math.sin(x/25+toast.phase)*4;if(x===0)c.moveTo(x,y);else c.lineTo(x,y)}c.stroke()}}}
 ColumnLayout {anchors.fill:parent;anchors.margins:18;spacing:8
  Label {text:"YARRR!";color:toast.accent;font.pixelSize:20;font.bold:true}
  Label {text:toast.translate("Captain, your music is safely aboard.");color:"#e5ecdf";wrapMode:Text.Wrap;Layout.fillWidth:true}
  Label {text:toast.translate("No trackers on this ship. Only good tunes.");color:"#aebca3";wrapMode:Text.Wrap;Layout.fillWidth:true;font.pixelSize:12}
  Item {Layout.fillHeight:true}
 }
}
