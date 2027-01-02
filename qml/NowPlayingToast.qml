import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

Window {
 id:toast;objectName:"nowPlayingToast"
 required property var player
 transientParent:null
 screen:player.screen
 flags:Qt.Tool|Qt.FramelessWindowHint|Qt.WindowStaysOnTopHint|Qt.WindowDoesNotAcceptFocus|(Qt.platform.os==="linux"?Qt.BypassWindowManagerHint:0)
 color:"transparent";visible:false
 property string artist:"";property string song:"";property string duration:""
 property real reveal:0
 property bool resettingReveal:false
 property int deliveries:0
 property rect workarea:Qt.rect(0,0,800,600)
 readonly property int margin:24
 readonly property int positionId:player.nowPlayingPosition
 readonly property bool bottom:[1,2,3].includes(positionId)
 readonly property bool right:positionId===1||positionId===5
 readonly property bool left:positionId===2||positionId===4
 readonly property int entryEffect:player.nowPlayingEffect||([4,1,2,3,2,1][positionId])
 width:Math.max(1,Math.min(520,workarea.width-margin*2));height:88
 x:right?workarea.x+workarea.width-width-margin:left?workarea.x+margin:workarea.x+(workarea.width-width)/2
 y:bottom?workarea.y+Math.max(0,workarea.height-height-margin-player.nowPlayingBottomOffset):workarea.y+28
 Behavior on reveal {
  enabled:!toast.resettingReveal
  NumberAnimation {duration:!toast.player.reducedMotion&&toast.entryEffect!==6?210:0;easing.type:Easing.OutCubic}
 }
 function updateWorkarea(){
  const area=desktop.availableGeometry(player)
  if(area.width>0&&area.height>0)workarea=area
 }
 function present(who,title,length){
  artist=who;song=title;duration=length;updateWorkarea();deliveries++
  visible=true;reveal=1;expiry.restart()
 }
 function dismiss(){
  expiry.stop()
  resettingReveal=true
  reveal=0
  resettingReveal=false
  visible=false
 }
 Timer {id:expiry;interval:toast.player.nowPlayingDurationMs;onTriggered:toast.reveal=0}
 onRevealChanged:if(reveal===0&&!expiry.running)visible=false
 Connections {
  target:toast.player
  function onScreenChanged(){toast.updateWorkarea()}
  function onNowPlayingNotificationsChanged(){if(!toast.player.nowPlayingNotifications)toast.dismiss()}
 }
 Item {anchors.fill:parent;clip:true
 Rectangle {objectName:"nowPlayingCard";anchors.fill:parent;anchors.margins:2;opacity:toast.reveal
  transform:Translate {
   x:toast.entryEffect===1?(1-toast.reveal)*toast.width:toast.entryEffect===2?(toast.reveal-1)*toast.width:0
   y:toast.entryEffect===3?(1-toast.reveal)*toast.height:toast.entryEffect===4?(toast.reveal-1)*toast.height:0
  }
  radius:toast.player.lite?5:16;color:Qt.rgba(toast.player.surface.r,toast.player.surface.g,toast.player.surface.b,.82);border.width:1;border.color:toast.player.themeRoles.border
  RowLayout {anchors.fill:parent;anchors.margins:12;spacing:12
   Image {Layout.preferredWidth:46;Layout.preferredHeight:46;source:"qrc:/references/"+toast.player.identity;fillMode:Image.PreserveAspectFit}
   ColumnLayout {Layout.fillWidth:true;spacing:4
    Label {text:toast.artist;textFormat:Text.PlainText;color:toast.player.secondaryText;font.pixelSize:12;elide:Text.ElideRight;Layout.fillWidth:true}
    Label {text:toast.song;textFormat:Text.PlainText;color:toast.player.primaryText;font.pixelSize:15;font.bold:true;elide:Text.ElideRight;Layout.fillWidth:true}
   }
   Label {text:toast.duration;textFormat:Text.PlainText;color:toast.player.accent;font.pixelSize:13}
   ToolButton {implicitWidth:28;implicitHeight:28;onClicked:toast.dismiss();Accessible.name:toast.player.tr("Fechar")
    contentItem:Text {text:"×";color:toast.player.secondaryText;font.pixelSize:18;horizontalAlignment:Text.AlignHCenter;verticalAlignment:Text.AlignVCenter}
    background:Rectangle {radius:toast.player.lite?3:14;color:parent.hovered?Qt.rgba(toast.player.accent.r,toast.player.accent.g,toast.player.accent.b,.12):"transparent"}
   }
  }
 }
 }
}
