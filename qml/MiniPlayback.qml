import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Sonar 1.0

SquircleSurface {
 id:mini
 required property var appearance
 required property var playback
 signal restoreRequested()
 objectName:"miniPlayer"
 implicitHeight:60
 radius:14
 color:appearance.themeRoles.menu
 border.color:appearance.themeRoles.border
 RowLayout {
  anchors.fill:parent
  anchors.margins:6
  spacing:4
  Button {
   id:info
   objectName:"miniPlayerRestore"
   Layout.fillWidth:true
   Layout.fillHeight:true
   padding:0
   Accessible.name:mini.appearance.tr("Voltar ao player")
   onClicked:mini.restoreRequested()
   background:SquircleSurface {
    radius:10
    color:info.down?mini.appearance.themeRoles.pressed:
          (info.hovered||info.visualFocus)?mini.appearance.themeRoles.hover:"transparent"
   }
   component TrackSummary:RowLayout {
    required property var track
    property bool preview:false
    spacing:8
    SquircleClip {
     Layout.preferredWidth:44;Layout.preferredHeight:44
     Layout.leftMargin:2
     maskingEnabled:true;cornerRadii:[8,8,8,8]
     StableArtwork {
      anchors.fill:parent
      preferredSource:track.artworkKey?"image://artwork/"+track.artworkKey:""
      fallbackSource:track.cover||""
      identity:mini.appearance.identity
      identityBounds:mini.appearance.themeSpec.iconBounds
      settled:!mini.playback.loading
     }
    }
    ColumnLayout {
     Layout.fillWidth:true;Layout.minimumWidth:0;spacing:2
     Label {
      objectName:preview?"miniPreviewTitle":"miniPlayerTitle"
      Layout.fillWidth:true;elide:Text.ElideRight;textFormat:Text.PlainText
      text:track.title||"";color:mini.appearance.primaryText;font.bold:true
     }
     Label {
      objectName:preview?"miniPreviewArtist":"miniPlayerArtist"
      Layout.fillWidth:true;elide:Text.ElideRight;textFormat:Text.PlainText
      text:mini.appearance.artistText(track.artist||"");color:mini.appearance.secondaryText
     }
    }
   }
   TrackSlide {id:slide;objectName:"miniSlide";playback:mini.playback;travel:info.width;animated:!mini.appearance.reducedMotion}
   contentItem:Item {
    clip:true
    TrackSummary {track:mini.playback.current;width:parent.width;height:parent.height;x:slide.offset}
    Item {
     clip:true;width:Math.abs(slide.offset);height:parent.height
     x:slide.direction>0?parent.width-width:0
     Loader {
      active:!!slide.preview.id;width:info.width;height:parent.height
      sourceComponent:TrackSummary {track:slide.preview;preview:true}
     }
    }
   }
   PlayerSwipe {
    onVertical:function(direction){if(direction<0)mini.restoreRequested()}
    onHorizontalDragged:function(delta){slide.drag(delta)}
    onHorizontalReleased:function(delta){slide.release(delta)}
   }
  }
  Repeater {
   model:["miniPrevious","miniPlayPause","miniNext"]
   TransportButton {
    required property int index
    required property string modelData
    objectName:modelData
    Layout.preferredWidth:42;Layout.preferredHeight:44
    padding:4;accent:mini.appearance.accent
    text:index===0?"|◀":index===2?"▶|":mini.playback.playing?"Ⅱ":"▶"
    lit:index===1
    enabled:!!mini.playback.current.id
    Accessible.name:mini.appearance.tr(index===0?"Faixa anterior":index===2?"Próxima faixa":"Reproduzir ou pausar")
    DesktopToolTip.visible:hovered
    DesktopToolTip.text:Accessible.name
    onClicked:{
     if(index===0)mini.playback.previous()
     else if(index===2)mini.playback.next()
     else mini.playback.toggle()
    }
   }
  }
 }
}
