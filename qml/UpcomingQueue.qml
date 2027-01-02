import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
Item {
 id:upcoming
 required property var player
 required property Item backdrop
 property bool expanded:false
 signal toggleRequested()
 SquircleClip {objectName:"upNextGlass";anchors.fill:parent;maskingEnabled:true;cornerRadii:[20,20,20,20]
  Loader {anchors.fill:parent;active:!upcoming.player.lite&&upcoming.expanded
   sourceComponent:Component {Item {
    ShaderEffectSource {id:glassSource;sourceItem:upcoming.backdrop;hideSource:false;visible:false
     readonly property point origin:{let x=upcoming.x,y=upcoming.y,w=upcoming.player.width,h=upcoming.player.height;return upcoming.mapToItem(upcoming.backdrop,0,0)}
     sourceRect:Qt.rect(origin.x,origin.y,upcoming.width,upcoming.height)
     textureSize:Qt.size(Math.max(1,Math.min(384,upcoming.width)),Math.max(1,Math.min(256,upcoming.height)))
     live:upcoming.player.backgroundMotion&&upcoming.player.effectsEnabled&&upcoming.player.visible&&upcoming.player.visibility!==Window.Minimized
    }
    ShaderEffect {anchors.fill:parent;property variant source:glassSource;property vector2d texel:Qt.vector2d(1/glassSource.textureSize.width,1/glassSource.textureSize.height);fragmentShader:"qrc:/assets/shaders/glass-blur.frag.qsb"}
   }}
  }
  Rectangle {anchors.fill:parent;gradient:Gradient {GradientStop {position:0;color:Qt.rgba(upcoming.player.surface.r,upcoming.player.surface.g,upcoming.player.surface.b,.82)} GradientStop {position:1;color:Qt.rgba(upcoming.player.base.r,upcoming.player.base.g,upcoming.player.base.b,.90)}}}
 }
 SquircleBorder {anchors.fill:parent;ink:Qt.rgba(upcoming.player.accent.r,upcoming.player.accent.g,upcoming.player.accent.b,.25);strokeWidth:1;radii:[20,20,20,20]}

 ItemDelegate {id:heading;objectName:"upNextToggle";width:parent.width;height:40;padding:12
  Accessible.name:"Up Next";Accessible.description:upcoming.player.tr("Fila de reprodução")
  contentItem:RowLayout {
   Label {text:"Up Next";color:upcoming.player.accent;font.bold:true;Layout.fillWidth:true}
   Label {text:upcoming.player.sessionQueueModel.count+" "+upcoming.player.tr("faixas");color:upcoming.player.secondaryText;font.pixelSize:11}
  }
  background:Item {}
  PlayerSwipe {
   onVertical:function(direction){
    if((direction<0&&!upcoming.expanded)||(direction>0&&upcoming.expanded))upcoming.toggleRequested()
   }
  }
  onClicked:upcoming.toggleRequested()
 }
 ListView {id:list;objectName:"upcomingList";anchors.top:heading.bottom;anchors.bottom:parent.bottom;anchors.left:parent.left;anchors.right:parent.right;anchors.margins:8;clip:true;visible:height>1;model:upcoming.player.sessionQueueModel
  ScrollBar.vertical:OverflowScrollBar {}
  function follow(){if(count&&upcoming.expanded)positionViewAtIndex(upcoming.player.sessionQueueModel.currentIndex,ListView.Beginning)}
  onCountChanged:Qt.callLater(follow)
  Connections {target:upcoming.player.sessionQueueModel;function onCurrentIndexChanged(){Qt.callLater(list.follow)}}
  Connections {target:upcoming;function onExpandedChanged(){Qt.callLater(list.follow)}}
  delegate:ItemDelegate {required property var trackData;required property int index;required property int ordinal;objectName:"upcomingTrack"+index;width:list.width-12;height:48;padding:5
   readonly property bool playing:index===upcoming.player.sessionQueueModel.currentIndex
   contentItem:RowLayout {spacing:9
    Label {text:playing?"▶":String(ordinal);color:playing?upcoming.player.accent:upcoming.player.secondaryText;font.pixelSize:11;Layout.preferredWidth:24}
    ColumnLayout {Layout.fillWidth:true;spacing:2
     Label {text:trackData.title||"";textFormat:Text.PlainText;color:playing?upcoming.player.accent:upcoming.player.primaryText;elide:Text.ElideRight;Layout.fillWidth:true;font.pixelSize:12}
     Label {text:upcoming.player.artistText(trackData.artist||"");textFormat:Text.PlainText;color:upcoming.player.secondaryText;elide:Text.ElideRight;Layout.fillWidth:true;font.pixelSize:10}
    }
    Label {text:upcoming.player.time(trackData.seconds||0);color:upcoming.player.secondaryText;font.pixelSize:10}
   }
   background:Rectangle {color:parent.playing||parent.hovered?Qt.rgba(upcoming.player.accent.r,upcoming.player.accent.g,upcoming.player.accent.b,.12):"transparent";radius:8}
   enabled:!trackData.missing;onClicked:upcoming.player.playSessionTrack(trackData)
  }
  Label {anchors.centerIn:parent;visible:list.count===0;text:upcoming.player.tr("Escolha uma música na biblioteca");color:upcoming.player.secondaryText;font.pixelSize:12}
 }
}
