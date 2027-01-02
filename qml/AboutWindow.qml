import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
ApplicationWindow {
 id:about
 property var translate:function(s){return s}
 property var roles:null
 property color accent:"#adf400"
 property color surface:"#070e0a"
 property color base:"#101c13"
 property bool gold:false
 property string version:""
 // The published HTTPS URL is optional. The full declaration stays available offline.
 property string declarationText:""
 property string declarationUrl:""
 property var openManifestoUrl:function(url){return Qt.openUrlExternally(url)}
 function readDeclaration(){
  discovery.close()
  if(declarationUrl!=="" && openManifestoUrl(declarationUrl))return
  if(!visible)open()
  declaration.open()
 }
 width:520;height:450;minimumWidth:440;minimumHeight:420;visible:false;color:desktop.fullSquircle?"transparent":surface;title:translate("About")
 palette.window:base;palette.base:surface;palette.text:roles?roles.primaryText:"#e5ecdf";palette.windowText:roles?roles.primaryText:"#e5ecdf";palette.button:base;palette.buttonText:roles?roles.primaryText:"#e5ecdf";palette.highlight:accent
 property int clicks:0
 function open(){show();raise();requestActivate()}
 function secretClick(){if(discovery.visible||declaration.visible)return;if(!clickWindow.running){clicks=0;clickWindow.start()}if(++clicks===5){clicks=0;clickWindow.stop();discovery.open()}}
 Timer {id:clickWindow;interval:3000;onTriggered:about.clicks=0}
 onClosing:event=>{event.accepted=false;clicks=0;clickWindow.stop();hide()}
 flags:desktop.fullSquircle?(Qt.Window|Qt.FramelessWindowHint):Qt.Window
 SquircleClip {anchors.fill:parent;maskingEnabled:desktop.fullSquircle;cornerRadii:[24,24,24,24]
  SquircleSurface {anchors.fill:parent;visible:desktop.fullSquircle;color:about.surface;radius:24;border.color:about.accent}
  MouseArea {visible:desktop.fullSquircle;anchors.top:parent.top;width:parent.width-90;height:32;onPressed:about.startSystemMove()}
  Row {visible:desktop.fullSquircle;anchors.right:parent.right;anchors.rightMargin:10;y:6;spacing:5
   MetalButton {implicitWidth:28;implicitHeight:26;text:"−";accent:about.accent;Accessible.name:about.translate("Minimizar");onClicked:about.showMinimized()}
   MetalButton {objectName:"fullWindowClose";implicitWidth:28;implicitHeight:26;text:"×";accent:about.accent;Accessible.name:about.translate("Close");onClicked:about.close()}
  }
  MouseArea {visible:desktop.fullSquircle;anchors.right:parent.right;anchors.bottom:parent.bottom;anchors.margins:6;width:14;height:14;cursorShape:Qt.SizeFDiagCursor;onPressed:about.startSystemResize(Qt.RightEdge|Qt.BottomEdge)}
 ColumnLayout {anchors.fill:parent;anchors.margins:24;anchors.topMargin:desktop.fullSquircle?42:24;spacing:16
  Label {text:"SONAR MUSIC PLAYER";font.bold:true;font.pixelSize:22;color:about.accent}
  Label {text:about.version;color:roles?roles.secondaryText:"#aebca3"}
  Label {objectName:"aboutTagline";text:about.translate("Your music. Your rules.");font.pixelSize:18;color:roles?roles.primaryText:"#e5ecdf";activeFocusOnTab:true
   Accessible.role:Accessible.Button;Accessible.name:text;Accessible.onPressAction:about.secretClick()
   Keys.onReturnPressed:about.secretClick();Keys.onSpacePressed:about.secretClick()
   MouseArea {anchors.fill:parent;onClicked:about.secretClick()}
  }
  Label {text:about.translate("A modern music player built for those who believe their music should belong to them.");wrapMode:Text.Wrap;Layout.fillWidth:true}
  Label {text:about.translate("No subscriptions. No tracking. No unnecessary connections. Just you and your music.");wrapMode:Text.Wrap;Layout.fillWidth:true}
  Label {text:"Qt · GStreamer · TagLib · projectM\nLRCLIB";color:roles?roles.secondaryText:"#aebca3";font.pixelSize:12}
  Item {Layout.fillHeight:true}
  Label {text:about.translate("Made for listening, not watching.");font.italic:true;color:roles?roles.secondaryText:"#aebca3"}
  MetalButton {implicitWidth:100;text:about.translate("Close");accent:about.accent;goldFinish:about.gold;Layout.alignment:Qt.AlignRight;onClicked:about.close()}
 }
 Dialog {id:discovery;objectName:"discoveryDialog";anchors.centerIn:parent;width:Math.min(460,about.width-24);modal:true;title:about.translate("You found something.");padding:20
  background:SquircleSurface {color:about.surface;border.color:about.accent;radius:desktop.fullSquircle?16:5}
  contentItem:ColumnLayout {spacing:20
   Label {text:about.translate("Technology should expand your freedom, not turn your private life into a product.");wrapMode:Text.Wrap;Layout.fillWidth:true}
   MetalButton {objectName:"declarationAction";implicitWidth:100;text:about.translate("Read our Declaration of Digital Independence");accent:about.accent;goldFinish:about.gold;Layout.fillWidth:true;font.pixelSize:11;onClicked:about.readDeclaration()}
   MetalButton {objectName:"declarationOfflineAction";visible:about.declarationUrl!=="";implicitWidth:100;text:about.translate("Read offline");accent:about.accent;Layout.fillWidth:true;onClicked:{discovery.close();declaration.open()}}
   MetalButton {implicitWidth:100;text:about.translate("Close");accent:about.accent;onClicked:discovery.close()}
  }
 }
 Dialog {id:declaration;objectName:"declarationDialog";anchors.centerIn:parent;width:Math.min(640,about.width-24);height:Math.min(620,about.height-32);modal:true;title:about.translate("Declaration of Digital Independence");padding:20
  background:SquircleSurface {color:about.surface;border.color:about.accent;radius:desktop.fullSquircle?16:5}
  contentItem:ColumnLayout {spacing:20
   ScrollView {Layout.fillWidth:true;Layout.fillHeight:true;clip:true
    contentWidth:availableWidth
    Label {objectName:"manifestoOfflineText";width:parent.width;text:about.declarationText;textFormat:Text.MarkdownText;wrapMode:Text.Wrap;color:about.palette.text;font.pixelSize:13;padding:4}
   }
   MetalButton {implicitWidth:100;text:about.translate("Close");accent:about.accent;onClicked:declaration.close()}
  }
 }
 }
}
