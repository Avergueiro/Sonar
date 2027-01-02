import QtQuick
import QtQuick.Window
import QtQuick.Effects
Window {
 id:intro
 property bool reducedMotion:false
 property bool goldTheme:false
 property real glintPosition:-0.4
 signal finished()
 width:380;height:340;visible:false;color:"transparent"
 flags:Qt.SplashScreen|Qt.FramelessWindowHint
 title:"SONAR MUSIC PLAYER"
 onClosing:event=>{event.accepted=false;finished()}
 Item {
  id:card;anchors.fill:parent;opacity:0
  Rectangle {anchors.fill:parent;radius:22;color:"#050e0b";border.color:"#174637"}
  Item {
   id:emblem;anchors.horizontalCenter:parent.horizontalCenter;y:24;width:244;height:244
   StartupEmblem {id:logo}
   Text {
    id:startupPlay;objectName:"startupPlayPress";anchors.centerIn:logo
    text:"▶";color:"#eafff5";font.pixelSize:Math.max(28,logo.width*.105);font.bold:true
    opacity:.92;scale:1;transformOrigin:Item.Center
   }
   SequentialAnimation {
    running:!intro.reducedMotion
    PauseAnimation {duration:100}
    NumberAnimation {target:startupPlay;property:"scale";to:.72;duration:150;easing.type:Easing.InCubic}
    NumberAnimation {target:startupPlay;property:"scale";to:1;duration:300;easing.type:Easing.OutBack}
   }
   Item {
    objectName:"startupGoldGlint";anchors.fill:logo;visible:intro.goldTheme&&!intro.reducedMotion
    layer.enabled:visible;layer.effect:MultiEffect {maskEnabled:true;maskSource:logo;autoPaddingEnabled:false}
    Rectangle {
     x:intro.glintPosition*parent.width-width/2;y:-parent.height/2;width:parent.width*0.36;height:parent.height*2;rotation:18
     gradient:Gradient {orientation:Gradient.Horizontal
      GradientStop {position:0;color:"transparent"}
      GradientStop {position:0.5;color:"#dffff4b0"}
      GradientStop {position:1;color:"transparent"}
     }
    }
   }
   SequentialAnimation {running:intro.goldTheme&&!intro.reducedMotion;PauseAnimation {duration:160} NumberAnimation {target:intro;property:"glintPosition";from:-0.4;to:1.4;duration:850;easing.type:Easing.InOutQuad}}
   Repeater {
    model:2
    Rectangle {
     id:ring
     objectName:"startupPulse"
     required property int index
     anchors.centerIn:parent;width:180;height:180;radius:90;color:"transparent";border.width:1.5;border.color:"#53f9c6";opacity:0
      SequentialAnimation {
      running:!intro.reducedMotion
      PauseAnimation {duration:180+ring.index*250}
      ParallelAnimation {
       NumberAnimation {target:ring;property:"scale";from:0.35;to:1.32;duration:1050;easing.type:Easing.OutCubic}
       SequentialAnimation {
        NumberAnimation {target:ring;property:"opacity";from:0;to:0.65;duration:120}
        NumberAnimation {target:ring;property:"opacity";to:0;duration:930;easing.type:Easing.InQuad}
       }
      }
     }
    }
   }
   NumberAnimation on scale {from:0.91;to:1;duration:900;easing.type:Easing.OutCubic;running:!intro.reducedMotion}
  }
  Text {anchors.horizontalCenter:parent.horizontalCenter;y:279;text:"SONAR MUSIC PLAYER";color:"#c7f4df";font.pixelSize:18;font.bold:true;font.letterSpacing:2}
 }
 SequentialAnimation {
  running:true
  NumberAnimation {target:card;property:"opacity";from:0;to:1;duration:intro.reducedMotion?0:180}
  PauseAnimation {duration:intro.reducedMotion?1550:1170}
  NumberAnimation {target:card;property:"opacity";to:0;duration:intro.reducedMotion?0:200}
  ScriptAction {script:intro.finished()}
 }
}
