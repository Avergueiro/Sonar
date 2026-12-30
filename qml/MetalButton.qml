import QtQuick
import QtQuick.Controls
Button {
 id: control
 property color accent: "#c7d95b"
 property bool lit: false
 property bool goldFinish: false
 property bool sheenEnabled: false
 property string symbol: ""
 property real textSize:14
 property bool fullSquircle:typeof desktop!=="undefined"&&desktop.fullSquircle
 property var cornerRadii:[12,12,12,12]
 property bool symbolMotionEnabled:false
 readonly property bool symbolAnimating:symbolMotion.running
 function animateSymbol(){
  if(symbolMotionEnabled&&enabled&&visible&&!symbolMotion.running)symbolMotion.start()
 }
 onSymbolMotionEnabledChanged:if(!symbolMotionEnabled){symbolMotion.stop();symbolCanvas.progress=0}
 onVisibleChanged:if(!visible){symbolMotion.stop();symbolCanvas.progress=0}
 NumberAnimation {
  id:symbolMotion;target:symbolCanvas;property:"progress";from:0;to:1;duration:480
 }
 Connections {target:control;function onClicked(){control.runClickFeedback();control.animateSymbol();control.shine()}}
 property real sheenPosition: -0.5
 property real clickFeedback:0
 property bool clickFeedbackAllowed:true
 function runClickFeedback(){if(!clickFeedbackAllowed){clickFeedback=0;return}clickAnimation.stop();clickFeedback=0;clickAnimation.start()}
 SequentialAnimation {id:clickAnimation;NumberAnimation {target:control;property:"clickFeedback";to:1;duration:75;easing.type:Easing.OutCubic}NumberAnimation {target:control;property:"clickFeedback";to:0;duration:190;easing.type:Easing.OutCubic}}
 scale:(objectName.toLowerCase().indexOf("liked")>=0||objectName.toLowerCase().indexOf("favorite")>=0)?1+.18*clickFeedback:1-.045*clickFeedback
 function shine(){if(sheenEnabled && control.fullSquircle && visible && enabled) sheen.restart()}
 NumberAnimation {id:sheen;target:control;property:"sheenPosition";from:-0.5;to:1.5;duration:850;easing.type:Easing.InOutQuad}
 implicitWidth: 36; implicitHeight: 30
 hoverEnabled: true
 contentItem: Item {
  Text {anchors.fill:parent;visible:control.symbol==="";text:control.text;color:control.clickFeedback>0?Qt.lighter(control.accent,1.45):control.lit?control.accent:control.goldFinish?"#ffd32a":control.palette.buttonText;font.pixelSize:control.textSize;font.bold:control.font.bold;horizontalAlignment:Text.AlignHCenter;verticalAlignment:Text.AlignVCenter;elide:Text.ElideRight}
  Canvas {
   id:symbolCanvas;objectName:"buttonSymbol";anchors.centerIn:parent;width:24;height:24;visible:control.symbol!==""
   property color ink:control.clickFeedback>0?Qt.lighter(control.accent,1.45):control.lit?control.accent:control.goldFinish?"#ffd32a":control.palette.buttonText
   property string kind:control.symbol
   property real progress:0
   function staggered(index){
    const t=Math.max(0,Math.min(1,(progress-index*.12)/.76))
    return Math.sin(Math.PI*t)
   }
   onProgressChanged:requestPaint()
   onInkChanged:requestPaint();onKindChanged:requestPaint()
   onPaint:{
    const c=getContext("2d");c.clearRect(0,0,width,height);c.strokeStyle=ink;c.fillStyle=ink;c.lineWidth=1.8;c.lineCap="round";c.lineJoin="round";c.beginPath()
    const pulse=Math.sin(Math.PI*progress)
    if(kind==="online") {c.ellipse(3,3,18,18);c.moveTo(3,12);c.lineTo(21,12);c.moveTo(12,3);c.bezierCurveTo(5,9,5,15,12,21);c.bezierCurveTo(19,15,19,9,12,3);c.stroke();return}
    if(kind==="localLyrics") {c.moveTo(12,3);c.lineTo(12,15);c.moveTo(7,10);c.lineTo(12,15);c.lineTo(17,10);c.moveTo(4,20);c.lineTo(20,20);c.stroke();return}
    if(kind==="lyrics") {c.save();c.translate(12,12);c.rotate(.18*pulse);c.scale(.88+.08*pulse,.88+.08*pulse);c.translate(-12,-12);c.moveTo(9,17);c.lineTo(9,5);c.lineTo(19,3);c.lineTo(19,15);c.stroke();c.beginPath();c.ellipse(3,15,6,4);c.ellipse(13,13,6,4);c.fill();c.restore();return}
    if(kind==="library") {c.rect(2,4,5,16);c.rect(9,4,5,16);c.moveTo(17,5);c.lineTo(21,4);c.lineTo(23,19);c.lineTo(19,20);c.closePath()}
    else if(kind==="tracks"){
     for(let i=0;i<3;i++){
      const y=6+i*6,shift=2.2*staggered(i)
      c.moveTo(7+shift,y);c.lineTo(21-shift*.5,y);c.moveTo(3,y);c.lineTo(3.2,y)
     }
    }
    else if(kind==="addPlaylist"){
     // Clean, centred list-plus: three even list lines and a balanced
     // plus sign, kept inside the same visual bounds as the siblings.
     for(let i=0;i<3;i++){const y=6+i*6;c.moveTo(3,y);c.lineTo(13,y)}
     c.moveTo(18,8.5);c.lineTo(18,15.5);c.moveTo(14.5,12);c.lineTo(21.5,12);c.stroke();return
    }
    else if(kind==="artists"){
     // Figure rock: the person sways around the base - a damped sine
     // (spring-settling back to the exact resting layout) - while the
     // signal arcs hold still at their resting offsets.
     const rock=Math.sin(2*Math.PI*progress)*(1-.4*progress)*.14
     c.save();c.translate(9,20);c.rotate(rock);c.translate(-9,-20)
     c.arc(9,7,3.5,0,Math.PI*2);c.moveTo(2,20);c.quadraticCurveTo(3,13,9,13);c.quadraticCurveTo(15,13,16,20)
     c.stroke();c.beginPath()
     c.restore()
     c.moveTo(17.8,4);c.quadraticCurveTo(23.8,7,17.8,11);c.moveTo(18.8,14);c.quadraticCurveTo(22.8,15,22.8,20)
    }
    else if(kind==="explore"){
     c.arc(12,12,9,0,Math.PI*2)
     c.save();c.translate(12,12);c.rotate(.34*pulse*Math.cos(2*Math.PI*progress));c.translate(-12,-12)
     c.moveTo(16,8);c.lineTo(14,14);c.lineTo(8,16);c.lineTo(10,10);c.closePath()
     c.restore()
    }
    else if(kind==="playlists"){
     const shift=2.8*pulse
     c.rect(5+shift,7,15,13);c.moveTo(2,16-shift);c.lineTo(2,4-shift);c.lineTo(16,4-shift)
     c.moveTo(9+shift,11);c.lineTo(16+shift,11);c.moveTo(9+shift,15);c.lineTo(16+shift,15)
    }
    else if(kind==="settings"){
     c.save();c.translate(12,12);c.rotate(.25*pulse)
     for(let i=0;i<32;i++){
      const a=i*Math.PI/16,r=[7,7,9,9][i%4]
      const x=Math.cos(a)*r,y=Math.sin(a)*r
      if(i===0)c.moveTo(x,y);else c.lineTo(x,y)
     }
     c.closePath();c.stroke();c.beginPath();c.arc(0,0,3,0,Math.PI*2);c.stroke();c.restore();return
    }
    else if(kind==="waves"){
     for(let r=0;r<3;r++){
      const y=7+r*5,shift=6*staggered(r)
      c.moveTo(3,y);c.bezierCurveTo(8,y-6-shift,13,y+6+shift,21,y)
     }
    }
     else if(kind==="equalizer"){
      c.moveTo(6,4);c.lineTo(6,20);c.moveTo(12,4);c.lineTo(12,20);c.moveTo(18,4);c.lineTo(18,20)
       // Click feedback only: `progress` (symbolMotion, 480ms) drives each
       // fader along its track - staggered starts, distinct travel distances
       // and a spring-like easeOutBack envelope that ends exactly at the
       // resting positions (the old phase-0 layout). Static otherwise.
       const rest=[9,18.8,4.4],travel=[5,3.2,3.6],dir=[1,-1,1],xs=[[3.5,8.5],[9.5,14.5],[15.5,20.5]]
       const c1=1.70158,c3=c1+1,back=u=>1+c3*Math.pow(u-1,3)+c1*Math.pow(u-1,2)
       for(let i=0;i<3;i++){
        const t=Math.max(0,Math.min(1,(progress-i*.10)/.80))
        const env=(t>0&&t<1)?(t<.5?back(t*2):1-back(t*2-1)):0
        const y=rest[i]+dir[i]*travel[i]*env
        c.moveTo(xs[i][0],y);c.lineTo(xs[i][1],y)
       }
     }
     else if(kind==="game"){
      c.rect(3.5,7.5,17,10)
      c.moveTo(7,10.5);c.lineTo(7,14.5);c.moveTo(5,12.5);c.lineTo(9,12.5)
      c.moveTo(15.5,11);c.lineTo(15.7,11);c.moveTo(18,14);c.lineTo(18.2,14)
     }
      else if(kind==="visualizer") {
       // Click feedback only (same philosophy as the equalizer): `progress`
       // (symbolMotion, 480ms) makes each bar travel with staggered starts
       // and a spring-like easeOutBack envelope that ends exactly at the
       // resting heights (the old phase-0 layout). Static otherwise.
       const rest=[6,18.01,19.5,7.01,2.5],travel=[4,4.5,5.5,4.5,4],dir=[1,-1,-1,1,1]
       const c1=1.70158,c3=c1+1,back=u=>1+c3*Math.pow(u-1,3)+c1*Math.pow(u-1,2)
       for(let i=0;i<5;i++){
        const t=Math.max(0,Math.min(1,(progress-i*.08)/.68))
        const env=(t>0&&t<1)?(t<.5?back(t*2):1-back(t*2-1)):0
        const h=Math.max(2.5,Math.min(19.5,rest[i]+dir[i]*travel[i]*env))
        c.moveTo(4+i*4,21);c.lineTo(4+i*4,21-h)
       }
      }
    else if(kind==="bell") {
      // Notification bell: knob, dome, flared rim and clapper.
      c.moveTo(13.2,4.6);c.arc(12,4.6,1.2,0,Math.PI*2)
      c.moveTo(7,16.8);c.lineTo(7,11);c.bezierCurveTo(7,7,9.2,5.6,12,5.6);c.bezierCurveTo(14.8,5.6,17,7,17,11);c.lineTo(17,16.8)
      c.moveTo(5.2,16.8);c.lineTo(18.8,16.8)
      c.moveTo(13.7,18.6);c.arc(12,18.6,1.7,0,Math.PI)
     }
     else if(kind==="compact") {c.rect(3,5,18,14);c.moveTo(3,10);c.lineTo(21,10);c.moveTo(14,15);c.lineTo(18,15)}
    else if(kind==="corner") {c.moveTo(4,3);c.lineTo(4,20);c.lineTo(21,20);c.lineTo(21,15);c.lineTo(9,15);c.lineTo(9,3);c.closePath()}
    c.stroke()
   }
  }
 }
 background: SquircleClip {
  maskingEnabled:control.fullSquircle&&control.cornerRadii.some(v=>v>3);cornerRadii:control.cornerRadii
  SquircleSurface {
   anchors.fill:parent;cornerRadii:control.cornerRadii
   border.color:control.visualFocus?control.accent:"transparent"
   topColor:control.lit?Qt.rgba(control.accent.r,control.accent.g,control.accent.b,0.13):control.down?Qt.rgba(control.accent.r,control.accent.g,control.accent.b,.22):control.hovered?Qt.rgba(control.accent.r,control.accent.g,control.accent.b,.10):"transparent"
   bottomColor:topColor
  }
  Rectangle {
   visible:sheen.running&&control.fullSquircle
   x:control.sheenPosition*parent.width-width/2;y:-parent.height/2
   width:Math.max(16,parent.width*0.35);height:parent.height*2;rotation:18
   gradient:Gradient {orientation:Gradient.Horizontal
    GradientStop {position:0;color:"transparent"}
    GradientStop {position:0.5;color:Qt.rgba(1,1,1,0.44)}
    GradientStop {position:1;color:"transparent"}
   }
  }
 }
}
