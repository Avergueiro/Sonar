import QtQuick
import QtQuick.Controls
import Sonar 1.0 // DesktopToolTip attached properties
Item {
 id:root
 property var lyrics
 property bool compact:true
 property int alignment:1
 property color accent:"#adf400"
 property string emptyText:""
 property string unsyncedText:""
 property string recenterText:"Re-center lyrics"
 property real fontScale:1
 property bool userHeld:false // full-lyrics following pauses while the user scrolls/drags
 readonly property int textAlignment:alignment===0?Text.AlignLeft:alignment===2?Text.AlignRight:Text.AlignHCenter
 readonly property bool threeLines:compact&&lyrics&&lyrics.synchronized
 clip:true
 Column {
  visible:root.threeLines;anchors.bottom:parent.bottom;anchors.bottomMargin:Math.max(20,parent.height*0.06);width:parent.width;spacing:10
  Repeater {
   model:3
   Text {
    required property int index
    property int lineIndex:root.lyrics?root.lyrics.activeIndex+index-1:-1
    objectName:"visualLyricSlot"+index
    width:parent.width;horizontalAlignment:root.textAlignment;wrapMode:Text.Wrap
    text:root.lyrics&&lineIndex>=0&&lineIndex<root.lyrics.lines.length?root.lyrics.lines[lineIndex].text:index===1?"♪":""
    textFormat:Text.PlainText;font.pixelSize:index===1?26:19;font.bold:index===1
    color:"#ffee58";opacity:index===1?1:0.65 // movie-subtitle yellow
    style:Text.Outline;styleColor:"#000000"
    Behavior on opacity {NumberAnimation {duration:200}}
   }
  }
 }
 ListView {
  id:full;objectName:"visualFullLyrics";anchors.fill:parent;anchors.topMargin:root.lyrics&&!root.lyrics.synchronized?30:0
  visible:!root.threeLines;clip:true;spacing:14;model:root.lyrics?root.lyrics.lines:[]
  // No visible scrollbar: wheel and click-drag scroll the list. Following
  // the sung line pauses while the user interacts (moving) and resumes on
  // the next track (source change or index reset).
  function follow(){if(!root.userHeld&&visible&&root.lyrics&&root.lyrics.activeIndex>=0)positionViewAtIndex(root.lyrics.activeIndex,ListView.Center)}
  onVisibleChanged:if(visible)Qt.callLater(follow)
  onModelChanged:Qt.callLater(follow)
  onMovingChanged:if(moving)root.userHeld=true
  Connections {target:root.lyrics;function onActiveIndexChanged(){if(root.lyrics.activeIndex<=0)root.userHeld=false;full.follow()}function onSourceChanged(){root.userHeld=false}}
  ScrollBar.vertical:OverflowScrollBar {palette.mid:root.accent;palette.dark:root.accent;policy:ScrollBar.AlwaysOff;visible:false}
  delegate:Text {
   required property var modelData
   required property int index
   width:full.width-14;text:modelData.text;textFormat:Text.PlainText;wrapMode:Text.Wrap
   horizontalAlignment:root.textAlignment;font.pixelSize:22
   color:"#ffee58"
   font.bold:root.lyrics.activeIndex===index;opacity:root.lyrics.activeIndex===index?1:0.75
   style:Text.Outline;styleColor:"#000000"
  }
 }
 Text {visible:root.lyrics&&root.lyrics.lines.length>0&&!root.lyrics.synchronized;text:root.unsyncedText;color:"#ffee58";style:Text.Outline;styleColor:"black";font.pixelSize:13;anchors.top:parent.top;width:parent.width;horizontalAlignment:root.textAlignment}
 // Re-center control: while following is paused (the user scrolled or
 // dragged the full list), one click recenters on the sung line and
 // resumes following it.
 MetalButton {objectName:"visualLyricsRecenter";visible:root.userHeld&&!root.threeLines
  anchors.right:parent.right;anchors.top:parent.top;anchors.margins:8;implicitWidth:36;implicitHeight:36
  text:"\u25ce";textSize:18;accent:root.accent;DesktopToolTip.visible:hovered;DesktopToolTip.text:root.recenterText
  onClicked:{root.userHeld=false;full.follow()}}

}
