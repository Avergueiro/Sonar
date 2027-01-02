import QtQuick
import QtQuick.Controls

ApplicationWindow {
 id:frame
 required property var player
 required property string caption
 property var appearance:({})
 property Component panelContent
 property bool requested:false
 property bool loaded:false
 property real logicalWidth:500
 property real logicalHeight:430
 property real panelScale:Math.min(player.uiScale,Screen.desktopAvailableWidth/logicalWidth,(Screen.desktopAvailableHeight-40)/logicalHeight)
 property bool positioned:false
 property bool rounded:(player.theme===5||player.theme===6)
 transientParent:player
 flags:Qt.Window|Qt.FramelessWindowHint
 visible:requested&&player.skinWindow&&player.visible&&player.visibility!==Window.Minimized
 width:logicalWidth*panelScale;height:logicalHeight*panelScale
 minimumWidth:Math.round(logicalWidth*panelScale);maximumWidth:minimumWidth;minimumHeight:Math.round(logicalHeight*panelScale);maximumHeight:minimumHeight
 title:"Sonar · "+caption;color:rounded?"transparent":appearance.light||"#e6e6e6"
 palette.window:appearance.light||"#e6e6e6";palette.base:"#092a09";palette.text:"#e4ffdd";palette.windowText:appearance.text||"#194d18";palette.buttonText:"#e4ffdd";palette.highlight:"#53bd32";palette.highlightedText:"#082004"
 function open(){
  loaded=true
  if(!positioned){
   let area=desktop.availableGeometry(player)
   let point=desktop.boundedWindowPosition(Qt.rect(player.x,player.y+player.height+6,width,height),area)
   x=point.x;y=point.y;positioned=true
  }
  requested=true;raise();requestActivate()
 }
 function toggle(){if(requested)requested=false;else open()}
 onClosing:close=>{close.accepted=false;requested=false}
 SquircleClip {
  anchors.fill:parent
  maskingEnabled:frame.rounded;cornerRadii:Array(4).fill(24*frame.panelScale)
  Item {
   width:frame.width/frame.panelScale;height:frame.height/frame.panelScale;scale:frame.panelScale;transformOrigin:Item.TopLeft
   SquircleSurface {anchors.fill:parent;radius:frame.rounded?24:8;border.color:"#969b94";topColor:frame.appearance.light||"#fafafa";bottomColor:frame.appearance.dark||"#c4c9c2"}
   Rectangle {
    x:1;y:1;width:parent.width-2;height:30;radius:7;color:frame.appearance.light||"#eceeeb";border.color:"#bec4ba"
    MouseArea {anchors.fill:parent;onPressed:frame.startSystemMove()}
    Label {anchors.left:parent.left;anchors.leftMargin:10;anchors.verticalCenter:parent.verticalCenter;text:frame.caption;color:frame.appearance.text||"#23581d";font.bold:true}
    ToolButton {objectName:frame.objectName+"Close";anchors.right:parent.right;width:30;height:28;text:"×";Accessible.name:player.tr("Fechar");onClicked:frame.requested=false}
   }
   Loader {active:frame.loaded;anchors.fill:parent;anchors.leftMargin:10;anchors.rightMargin:10;anchors.topMargin:40;anchors.bottomMargin:10;sourceComponent:frame.panelContent}
  }
 }
 Shortcut {sequence:"Escape";onActivated:frame.requested=false}
}
