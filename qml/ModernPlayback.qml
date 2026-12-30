import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Sonar 1.0

SquircleSurface {
 id:modernPlayback
 objectName:"playerPanel"
 required property var appearance
 required property var playback
 required property var catalogSource
 signal collapseRequested()
 // Exclusivity: the update panel, the volume panel and the playlist popup are
 // never open at the same time. ModernPlayback emits this when the volume or
 // the playlist popup opens so the shell can close the update panel.
 signal exclusiveOverlayRequested()
 function closeTransientOverlays(){
  if(appearance.volumeExpanded){appearance.volumeExpanded=false;volumeDismiss.stop()}
  if(addPlaylistPopup.visible){addPlaylistPopup.close();playlistDismiss.stop()}
 }
 property real availableArtworkWidth:width
 property int previousVolumeClick:0
 property string playlistNotice:""
 function handleVolumeClick(){
  const now=Date.now()
  if(previousVolumeClick&&now-previousVolumeClick<360){
   if(appearance.soundVolume>0){appearance.previousVolume=appearance.soundVolume;appearance.soundVolume=0}
   else appearance.soundVolume=appearance.previousVolume>0?appearance.previousVolume:70
   previousVolumeClick=0;volumeDismiss.restart();return
  }
  previousVolumeClick=now
  appearance.volumeExpanded=!appearance.volumeExpanded
  if(appearance.volumeExpanded){
   // Opening the volume closes the playlist popup and asks the shell to close
   // the update panel: only one transient overlay at a time.
   if(addPlaylistPopup.visible){addPlaylistPopup.close();playlistDismiss.stop()}
   exclusiveOverlayRequested()
   volumeDismiss.restart()
  }
 }
 readonly property alias artworkPanel:albumArtwork
 color:"transparent";border.width:0;radius:0
 component TrackSwipe:PlayerSwipe {
    onVertical:function(direction){if(direction>0)modernPlayback.collapseRequested()}
    onHorizontalDragged:function(delta){artSlide.drag(delta)}
    onHorizontalReleased:function(delta){artSlide.release(delta)}
   }
 ColumnLayout {
  id:playbackStack;objectName:"playbackStack";anchors.horizontalCenter:parent.horizontalCenter;anchors.verticalCenter:parent.verticalCenter;width:Math.max(0,parent.width-48);height:implicitHeight;spacing:modernPlayback.height<580?10:22
  ToolButton {
   id:albumArtwork;objectName:"albumArt";Layout.alignment:Qt.AlignHCenter
   readonly property real artworkSide:Math.max(64,Math.min(playbackStack.width,availableArtworkWidth-184,modernPlayback.height-32-playbackStack.spacing-trackDetails.implicitHeight))
   Layout.minimumWidth:64;Layout.preferredWidth:artworkSide;Layout.maximumWidth:artworkSide
   Layout.minimumHeight:64;Layout.preferredHeight:artworkSide;Layout.maximumHeight:artworkSide;padding:0
   background:null
   TrackSlide {id:artSlide;objectName:"artSlide";playback:modernPlayback.playback;travel:albumArtwork.width;animated:!appearance.reducedMotion}
   contentItem:SquircleClip {maskingEnabled:true;cornerRadii:[22,22,22,22]
    Item {anchors.fill:parent;clip:true
     StableArtwork {
      objectName:"modernArtworkImage";width:parent.width;height:parent.height;x:artSlide.offset
      identity:appearance.identity;identityBounds:appearance.themeSpec.iconBounds
      preferredSource:playback.current.fileUrl&&playback.current.artworkKey?"image://artwork/"+playback.current.artworkKey+"/full":""
      fallbackSource:playback.current.cover||"";settled:!playback.loading
     }
     Loader {
      active:!!artSlide.preview.id;width:parent.width;height:parent.height
      x:artSlide.offset+artSlide.direction*width
      sourceComponent:StableArtwork {
       identity:appearance.identity;identityBounds:appearance.themeSpec.iconBounds
       preferredSource:artSlide.preview.artworkKey?"image://artwork/"+artSlide.preview.artworkKey+"/full":""
       fallbackSource:artSlide.preview.cover||""
      }
     }
    }
   }
   TrackSwipe {}
   Accessible.name:appearance.tr("Pesquisar esta música no YouTube");DesktopToolTip.visible:hovered;DesktopToolTip.text:Accessible.name
   enabled:playback.current.id!=="";onClicked:appearance.openCurrentArtworkLink()
  }
  ColumnLayout {
   id:trackDetails;Layout.fillWidth:true;Layout.minimumHeight:implicitHeight;Layout.maximumHeight:implicitHeight;Layout.minimumWidth:0;spacing:modernPlayback.height<580?6:12
   RowLayout {objectName:"modernTrackInfo";
    TrackSwipe {}
    ColumnLayout {
     Layout.fillWidth:true;Layout.minimumWidth:0;spacing:3
     Label {text:playback.current.title;color:appearance.primaryText;font.pixelSize:appearance.compactShowcase?32:24;horizontalAlignment:appearance.compactShowcase?Text.AlignHCenter:Text.AlignLeft;font.bold:true;elide:Text.ElideRight;Layout.fillWidth:true}
     Label {text:appearance.artistText(playback.current.artist);color:appearance.secondaryText;font.pixelSize:appearance.compactShowcase?16:13;horizontalAlignment:appearance.compactShowcase?Text.AlignHCenter:Text.AlignLeft;elide:Text.ElideRight;Layout.fillWidth:true}
     Label {text:playback.current.album+(playback.current.year?" ("+playback.current.year+")":"");color:appearance.secondaryText;visible:text!=="";font.pixelSize:appearance.compactShowcase?14:12;horizontalAlignment:appearance.compactShowcase?Text.AlignHCenter:Text.AlignLeft;Layout.fillWidth:true;Layout.minimumWidth:0;elide:Text.ElideRight}
    }
    Spectrum {visible:false;objectName:"playerSpectrum";simulated:appearance.demoMode;sourceLevels:playback.spectrum;accent:appearance.accent;running:playback.playing;Layout.preferredWidth:appearance.compact?105:155;Layout.preferredHeight:0;clip:true}
   }
   Label {text:playback.technicalInfo();horizontalAlignment:appearance.compactShowcase?Text.AlignHCenter:Text.AlignLeft;elide:Text.ElideRight;Layout.fillWidth:true;color:appearance.secondaryText;font.pixelSize:10;visible:!appearance.compact&&modernPlayback.height>=580}
   Item {
    objectName:"modernVolumePanel";parent:modernPlayback;z:5;x:28;width:Math.max(0,parent.width-56);property real expandedHeight:appearance.volumeExpanded?54:0;height:expandedHeight;y:modernActions.mapToItem(modernPlayback,0,0).y-height-8+0*(playbackStack.y+modernActions.y+modernPlayback.height);clip:true
    opacity:appearance.volumeExpanded?1:0;enabled:appearance.volumeExpanded
    Behavior on expandedHeight {NumberAnimation {duration:!appearance.effectsEnabled?0:240;easing.type:Easing.InOutCubic}}
    Behavior on opacity {NumberAnimation {duration:!appearance.effectsEnabled?0:180}}
    SquircleSurface {anchors.fill:parent;radius:12;color:Qt.rgba(appearance.surface.r,appearance.surface.g,appearance.surface.b,.82);border.color:appearance.themeRoles.border}
    RowLayout {anchors.left:parent.left;anchors.right:parent.right;y:parent.height-46;anchors.margins:8;height:38;spacing:8
     VolumeButton {objectName:"modernMuteButton";implicitWidth:32;implicitHeight:32;ink:appearance.accent;accent:appearance.accent;level:appearance.soundVolume;renderScale:appearance.uiScale;onClicked:{if(appearance.soundVolume>0){appearance.previousVolume=appearance.soundVolume;appearance.soundVolume=0}else appearance.soundVolume=appearance.previousVolume>0?appearance.previousVolume:70;volumeDismiss.restart()}}
     MetalSlider {accent:appearance.accent;id:volume;objectName:"volumeSlider";Layout.fillWidth:true;from:0;to:100;value:appearance.soundVolume;onMoved:{appearance.soundVolume=value;volumeDismiss.restart()}}
     Label {text:Math.round(appearance.soundVolume)+"%";color:appearance.accent;Layout.preferredWidth:42;horizontalAlignment:Text.AlignRight}
    }
   }
   RowLayout {id:modernActions;objectName:"modernActions";spacing:8;Layout.alignment:Qt.AlignHCenter;Layout.preferredWidth:implicitWidth;Layout.maximumWidth:implicitWidth
    TransportButton {implicitWidth:modernTransport.controlSize;implicitHeight:modernTransport.controlSize;padding:5;renderScale:appearance.uiScale;goldFinish:appearance.goldTheme;id:modernFavoriteAction;clickFeedbackAllowed:!appearance.reducedMotion;objectName:"transportFavorite";text:playback.current.favorite?"★":"☆";lit:!!playback.current.favorite;accent:appearance.accent;enabled:!!playback.current.id;onClicked:playback.toggleFavorite();Accessible.name:playback.current.favorite?appearance.tr("Remover dos favoritos"):appearance.tr("Adicionar aos favoritos");DesktopToolTip.visible:hovered;DesktopToolTip.text:Accessible.name}
    MetalButton {implicitWidth:modernTransport.controlSize;implicitHeight:modernTransport.controlSize;padding:5;goldFinish:appearance.goldTheme;objectName:"addCurrentToPlaylist";clickFeedbackAllowed:!appearance.reducedMotion;symbol:"addPlaylist";accent:appearance.accent;lit:addPlaylistPopup.visible;enabled:!!playback.current.id&&!catalogSource.scanning;Accessible.name:appearance.tr(addPlaylistPopup.visible?"Fechar Adicionar à playlist":"Adicionar à playlist");DesktopToolTip.visible:hovered;DesktopToolTip.text:appearance.tr(addPlaylistPopup.visible?"Fechar Adicionar à playlist":"Salvar na playlist");onClicked:{playlistNotice="";if(addPlaylistPopup.visible){addPlaylistPopup.close();playlistDismiss.stop()}else{if(appearance.volumeExpanded){appearance.volumeExpanded=false;volumeDismiss.stop()}exclusiveOverlayRequested();addPlaylistPopup.open();playlistDismiss.restart()}}}
    VolumeButton {implicitWidth:modernTransport.controlSize;implicitHeight:modernTransport.controlSize;ink:appearance.accent;id:modernVolumeAction;objectName:"volumeButton";clickFeedbackAllowed:!appearance.reducedMotion;accent:appearance.accent;lit:appearance.volumeExpanded;renderScale:appearance.uiScale;level:appearance.soundVolume;Accessible.name:appearance.tr(appearance.volumeExpanded?"Ocultar volume":"Mostrar volume");DesktopToolTip.text:Accessible.name;onClicked:modernPlayback.handleVolumeClick()}
   }
   MetalSlider {accent:appearance.accent;Layout.fillWidth:true;Layout.preferredHeight:16;objectName:"seekSlider";from:0;to:Math.max(1,playback.trackDuration);value:playback.position;enabled:playback.seekable;onMoved:playback.seek(value)}
   RowLayout {Layout.fillWidth:true;Label {text:appearance.time(playback.position);color:appearance.secondaryText;font.pixelSize:11} Item {Layout.fillWidth:true} Label {text:appearance.time(playback.trackDuration);color:appearance.secondaryText;font.pixelSize:11}}
   RowLayout {
    id:modernTransport;objectName:"normalTransport";spacing:4;Layout.alignment:Qt.AlignHCenter;Layout.preferredWidth:implicitWidth;Layout.maximumWidth:implicitWidth
    property real controlSize:Math.max(26,Math.min(40,(modernPlayback.width-94)/8))
    TransportButton {implicitWidth:modernTransport.controlSize;implicitHeight:modernTransport.controlSize;padding:5;renderScale:appearance.uiScale;font.bold:true;sheenEnabled:true;goldFinish:appearance.goldTheme;text:"⤨";lit:playback.shuffle;accent:appearance.accent;onClicked:playback.toggleShuffle();DesktopToolTip.visible:hovered;DesktopToolTip.text:appearance.tr("Shuffle")}
    TransportButton {implicitWidth:modernTransport.controlSize;implicitHeight:modernTransport.controlSize;padding:5;renderScale:appearance.uiScale;font.bold:true;sheenEnabled:true;goldFinish:appearance.goldTheme;accent:appearance.accent;text:"|◀";onClicked:playback.previous()}
    TransportButton {padding:5;renderScale:appearance.uiScale;font.bold:true;sheenEnabled:true;objectName:appearance.immersive?"immersivePlayButton":"playButton";goldFinish:appearance.goldTheme;text:playback.playing?"Ⅱ":"▶";lit:true;accent:appearance.accent;implicitWidth:modernTransport.controlSize+10;implicitHeight:modernTransport.controlSize+10;onClicked:playback.toggle()}
    TransportButton {implicitWidth:modernTransport.controlSize;implicitHeight:modernTransport.controlSize;padding:5;renderScale:appearance.uiScale;font.bold:true;sheenEnabled:true;goldFinish:appearance.goldTheme;accent:appearance.accent;text:"▶|";onClicked:playback.next()}
    TransportButton {implicitWidth:modernTransport.controlSize;implicitHeight:modernTransport.controlSize;padding:5;renderScale:appearance.uiScale;font.bold:true;sheenEnabled:true;goldFinish:appearance.goldTheme;text:playback.repeatMode===1?"↻1":"↻";lit:playback.repeatMode!==0;accent:appearance.accent;onClicked:playback.cycleRepeat();DesktopToolTip.visible:hovered;DesktopToolTip.text:[appearance.tr("Repetir: desligado"),appearance.tr("Repetir faixa"),appearance.tr("Repetir tudo")][playback.repeatMode]}
   }
  }
 }
 Timer {id:volumeDismiss;interval:2800;onTriggered:if(volume.pressed)restart();else appearance.volumeExpanded=false}
 Timer {id:playlistDismiss;interval:2800;onTriggered:addPlaylistPopup.close()}
 Popup {
  id:addPlaylistPopup;objectName:"addPlaylistPopup";parent:Overlay.overlay;width:280;height:Math.min(340,playlistOptions.implicitHeight+20);padding:10
  closePolicy:Popup.CloseOnEscape
  property var entries:[]
  function refresh(){entries=catalogSource.playlistEntries().filter(entry=>!entry.rule||!entry.rule.criterion)}
  function positionAboveButton(){
   if(!visible||!parent)return
   const point=modernActions.mapToItem(parent,modernActions.width/2,0)
   x=Math.max(8,Math.min(parent.width-width-8,point.x-width/2))
   y=Math.max(8,point.y-height-8)
  }
  onOpened:{refresh();Qt.callLater(positionAboveButton);playlistDismiss.restart()}
  onHeightChanged:if(visible)Qt.callLater(positionAboveButton)
  onClosed:playlistDismiss.stop()
  Connections {target:modernPlayback.catalogSource;function onPlaylistsChanged(){addPlaylistPopup.refresh()}}
  background:SquircleSurface {radius:14;color:Qt.rgba(appearance.surface.r,appearance.surface.g,appearance.surface.b,.82);border.color:appearance.themeRoles.border}
  ColumnLayout {id:playlistOptions;anchors.fill:parent;spacing:6
   Label {Layout.fillWidth:true;horizontalAlignment:Text.AlignHCenter;text:appearance.tr("Adicionar à playlist");font.bold:true;color:appearance.accent}
   ListView {objectName:"addToPlaylistOptions";Layout.fillWidth:true;Layout.preferredHeight:Math.min(220,contentHeight);clip:true;model:addPlaylistPopup.entries;spacing:3
    delegate:MetalButton {required property var modelData;objectName:"addTrackToPlaylist-"+modelData.id;width:ListView.view.width;text:modelData.name;accent:appearance.accent;onClicked:{if(catalogSource.addTracksToPlaylist(modelData.id,[playback.current.id]))addPlaylistPopup.close();else modernPlayback.playlistNotice=appearance.tr("Não foi possível adicionar a faixa.")}}
   }
   Label {Layout.fillWidth:true;visible:modernPlayback.playlistNotice!=="";text:modernPlayback.playlistNotice;wrapMode:Text.Wrap;color:appearance.secondaryText}
   MetalButton {objectName:"createPlaylistFromPlayer";Layout.fillWidth:true;text:appearance.tr("Nova playlist…");accent:appearance.accent;onClicked:{playlistName.text="";addPlaylistPopup.close();createPlaylistDialog.open()}}
  }
 }
 Dialog {
  id:createPlaylistDialog;objectName:"createPlaylistFromPlayerDialog";parent:Overlay.overlay;modal:true;anchors.centerIn:parent;width:Math.min(360,parent.width-24);title:appearance.tr("Criar playlist")
  background:SquircleSurface {radius:14;color:appearance.themeRoles.menu;border.color:appearance.themeRoles.border}
  contentItem:ColumnLayout {
   TextField {id:playlistName;objectName:"playerNewPlaylistName";Layout.fillWidth:true;maximumLength:120;placeholderText:appearance.tr("Nome da playlist");onAccepted:createPlaylistDialog.submit()}
   Label {Layout.fillWidth:true;visible:createPlaylistDialog.failed;text:appearance.tr("Escolha um nome único, com até 120 caracteres.");wrapMode:Text.Wrap;color:appearance.secondaryText}
  }
  property bool failed:false
  function submit(){failed=!catalogSource.saveSelection(playlistName.text,[playback.current.id],{});if(!failed){addPlaylistPopup.refresh();close()}}
  onOpened:{failed=false;playlistName.forceActiveFocus()}
  footer:RowLayout {
   Item {Layout.fillWidth:true}
   MetalButton {text:appearance.tr("Cancelar");implicitWidth:92;accent:appearance.accent;onClicked:createPlaylistDialog.close()}
   MetalButton {objectName:"confirmPlayerPlaylistCreate";text:appearance.tr("Criar");implicitWidth:92;accent:appearance.accent;onClicked:createPlaylistDialog.submit()}
  }
 }
}
