import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
 id:panels
 required property var player
 required property var lyrics
 property var appearance:({})
 property color panelText:appearance.text||"#234f1c"
 property alias playlistOpen:playlist.requested
 property alias equalizerOpen:equalizer.requested
 property alias lyricsOpen:lyricsWindow.requested
 function toggle(kind){if(kind==="playlist")playlist.toggle();else if(kind==="eq")equalizer.toggle();else if(kind==="lyrics")lyricsWindow.toggle()}
 function closeAll(){playlist.requested=false;equalizer.requested=false;lyricsWindow.requested=false}
 component Button:MetalButton {accent:"#65c346";implicitWidth:100}
 ClassicPanelWindow {
  id:playlist;objectName:"classicPlaylistWindow";player:panels.player;appearance:panels.appearance;caption:player.tr("Biblioteca e playlists");logicalWidth:560;logicalHeight:470
  panelContent:ColumnLayout {
   id:playlistContent
   property var displayedTracks:catalog.filterTracks(player.allTracks,[0,1,3,2][view.currentIndex],query.text,player.sortColumn,player.ascending)
   spacing:7
   RowLayout {
    ThemeCombo {objectName:"classicPlaylistChooser";Layout.fillWidth:true;model:catalog.playlistNames;currentIndex:catalog.activePlaylistIndex;onActivated:catalog.selectPlaylist(currentIndex);accent:"#65c346";base:"#214a1d";surface:"#092a09"}
    Button {text:player.tr("Adicionar músicas");implicitWidth:145;onClicked:player.importAudio()}
   }
   RowLayout {
    SonarSearchField {clearLabel:player.tr("Limpar pesquisa");id:query;objectName:"classicPlaylistSearch";Layout.fillWidth:true;placeholderText:player.tr("Pesquisar");selectByMouse:true}
    ThemeCombo {id:view;objectName:"classicLibraryFilter";model:[player.tr("Now Playing"),player.tr("Biblioteca"),player.tr("Gostei"),player.tr("Favoritos")];accent:"#65c346";base:"#214a1d";surface:"#092a09";Layout.preferredWidth:150}
   }
   RowLayout {
    TextField {id:playlistName;objectName:"classicPlaylistName";Layout.fillWidth:true;placeholderText:player.tr("Nome da playlist");maximumLength:120;selectByMouse:true}
    Button {objectName:"classicPlaylistCreate";text:player.tr("Nova");implicitWidth:65;onClicked:{if(catalog.createPlaylist(playlistName.text,false))playlistName.clear();else player.saveMessage=player.tr("Escolha um nome único, com até 120 caracteres.")}}
    Button {objectName:"classicPlaylistRename";text:player.tr("Renomear");implicitWidth:85;onClicked:{if(catalog.renamePlaylist(playlistName.text))playlistName.clear();else player.saveMessage=player.tr("Escolha um nome único, com até 120 caracteres.")}}
    Button {objectName:"classicPlaylistDelete";text:player.tr("Excluir");implicitWidth:65;enabled:catalog.playlistNames.length>1;onClicked:deleteConfirm.open()}
   }
   Dialog {id:deleteConfirm;objectName:"classicPlaylistDeleteConfirm";parent:Overlay.overlay;anchors.centerIn:parent;modal:true;title:player.tr("Excluir playlist?");standardButtons:Dialog.Yes|Dialog.No;onAccepted:catalog.deletePlaylist()}
   Rectangle {
    Layout.fillWidth:true;Layout.fillHeight:true;color:"#092309";border.color:"#6e8d63";radius:3
    ListView {
     id:tracks;objectName:"classicTrackList";anchors.fill:parent;anchors.margins:4;clip:true;spacing:2
     model:playlistContent.displayedTracks
     ScrollBar.vertical:ScrollBar {policy:ScrollBar.AsNeeded}
     delegate:Rectangle {
      required property var modelData
      required property int index
      objectName:"classicTrackRow"+index
      width:tracks.width-14;height:42;radius:3;color:player.current.id===modelData.id?"#315f22":index%2?"#102f0c":"#092309"
      RowLayout {
       anchors.fill:parent;anchors.margins:3;spacing:5
       ToolButton {objectName:"classicTrackPlay"+parent.parent.index;text:player.current.id===modelData.id&&player.playing?"Ⅱ":"▶";enabled:!modelData.missing;Accessible.name:player.tr("Reproduzir");onClicked:{if(view.currentIndex===0){if(player.current.id===modelData.id)player.togglePlayback();else player.skinApi.execute("track",modelData.id)}else{player.tab=[0,1,3,2][view.currentIndex];player.start(modelData);view.currentIndex=0}}}
       ColumnLayout {Layout.fillWidth:true;Layout.minimumWidth:0;spacing:1
        Label {text:modelData.title;textFormat:Text.PlainText;elide:Text.ElideRight;Layout.fillWidth:true;color:"#ecffe8";font.bold:player.current.id===modelData.id}
        Label {text:player.artistText(modelData.artist);textFormat:Text.PlainText;elide:Text.ElideRight;Layout.fillWidth:true;color:"#accea1";font.pixelSize:11}
       }
       ToolButton {objectName:"classicTrackFavorite"+parent.parent.index;text:modelData.favorite?"★":"☆";Accessible.name:player.tr("Favoritos");onClicked:catalog.toggleFavorite(modelData.id)}
       ToolButton {text:"↑";visible:view.currentIndex===0&&query.text==="";Accessible.name:player.tr("Mover para cima");onClicked:{player.sortColumn=0;player.ascending=true;catalog.move(modelData.id,-1)}}
       ToolButton {text:"↓";visible:view.currentIndex===0&&query.text==="";Accessible.name:player.tr("Mover para baixo");onClicked:{player.sortColumn=0;player.ascending=true;catalog.move(modelData.id,1)}}
       ToolButton {text:modelData.inPlaylist?"−":"+";Accessible.name:modelData.inPlaylist?player.tr("Remover da playlist"):player.tr("Adicionar à playlist");onClicked:{catalog.setInPlaylist(modelData.id,!modelData.inPlaylist);if(catalog.playlistCount===0)player.resetPlayback()}}
      }
     }
    }
   }
   RowLayout {
    Button {text:player.tr("Importar playlist");implicitWidth:135;onClicked:player.importPlaylist()}
    Button {text:player.tr("Salvar playlist");implicitWidth:125;onClicked:{let result=desktop.savePlaylist(catalog.filteredTracks(0,"",player.sortColumn,player.ascending));player.saveMessage=result.status==="error"?result.message:result.status==="saved"?result.path:""}}
    Label {Layout.fillWidth:true;text:playlistContent.displayedTracks.length+" · "+player.playlistTime(catalog.totalSeconds(playlistContent.displayedTracks));elide:Text.ElideRight;color:panels.panelText}
   }
   Label {visible:player.saveMessage!=="";text:player.saveMessage;textFormat:Text.PlainText;Layout.fillWidth:true;elide:Text.ElideMiddle;color:panels.panelText}
  }
 }
 ClassicPanelWindow {
  id:equalizer;objectName:"classicEqualizerWindow";player:panels.player;appearance:panels.appearance;caption:player.tr("Equalizador");logicalWidth:480;logicalHeight:380
  panelContent:ColumnLayout {
   spacing:8
   RowLayout {
    ThemeCheck {objectName:"classicEqEnabled";implicitWidth:25;Layout.preferredWidth:25;text:"";Accessible.name:player.tr("Equalizador ativo");checked:player.eqEnabled;onToggled:player.eqEnabled=checked;accent:"#65c346";surface:"#194b12"}
    Label {text:player.tr("Equalizador ativo");color:panels.panelText;font.pixelSize:12;TapHandler {onTapped:player.eqEnabled=!player.eqEnabled}}
    ThemeCombo {objectName:"classicEqPreset";Layout.fillWidth:true;model:[player.tr("Flat"),"Rock","Vocal",player.tr("Graves"),player.tr("Agudos"),player.tr("Eletrônica")];currentIndex:Math.max(0,player.matchedEqualizerPreset());displayText:player.matchedEqualizerPreset()<0?player.tr("Personalizado"):model[currentIndex];onActivated:player.applyPreset(currentIndex);accent:"#65c346";base:"#214a1d";surface:"#092a09"}
   }
   Row {
    id:bandsRow;Layout.fillWidth:true;Layout.fillHeight:true;spacing:4
    Repeater {model:["60","170","310","600","1K","3K","6K","12K","14K","16K"]
     ColumnLayout {required property string modelData;required property int index;width:(bandsRow.width-9*bandsRow.spacing)/10;height:bandsRow.height
      Label {text:Math.round(player.eqValues[parent.index])+" dB";font.pixelSize:10;color:panels.panelText;Layout.alignment:Qt.AlignHCenter}
      MetalSlider {objectName:"classicEqBand"+parent.index;from:-12;to:12;value:player.eqValues[parent.index];orientation:Qt.Vertical;Layout.fillHeight:true;Layout.alignment:Qt.AlignHCenter;accent:"#4caf26";Accessible.name:parent.modelData+" Hz";onMoved:{let values=player.eqValues.slice();values[parent.index]=value;player.eqValues=values}}
      Label {text:parent.modelData;color:panels.panelText;Layout.alignment:Qt.AlignHCenter;font.pixelSize:11}
     }
    }
   }
   Label {text:player.tr("Pré-amplificação")+": "+player.preamp.toFixed(1)+" dB";color:panels.panelText}
   MetalSlider {objectName:"classicEqPreamp";Layout.fillWidth:true;from:-12;to:12;value:player.preamp;accent:"#4caf26";onMoved:player.preamp=value}
   Button {objectName:"classicEqReset";text:player.tr("Reset");onClicked:player.applyPreset(0)}
  }
 }
 ClassicPanelWindow {
  id:lyricsWindow;objectName:"classicLyricsWindow";player:panels.player;appearance:panels.appearance;caption:player.tr("Letras");logicalWidth:450;logicalHeight:460
  panelContent:ColumnLayout {
   Label {text:player.current.title;textFormat:Text.PlainText;Layout.fillWidth:true;elide:Text.ElideRight;color:panels.panelText;font.bold:true}
   Button {objectName:"classicLyricsSourceButton";Layout.fillWidth:true;lit:panels.lyrics.sourceMode==="online";text:panels.lyrics.sourceMode==="online"?player.tr("Usar letras locais"):player.tr("Buscar letras online");enabled:!player.demoMode&&panels.lyrics.source.toString()!=="";onClicked:panels.lyrics.sourceMode=panels.lyrics.sourceMode==="online"?"local":"online"}
   RowLayout {
    Label {text:panels.lyrics.message||panels.lyrics.fileName||player.tr("Letras");textFormat:Text.PlainText;color:panels.panelText;Layout.fillWidth:true;elide:Text.ElideMiddle}
    Button {text:"↻";implicitWidth:36;onClicked:panels.lyrics.reload()}
   }
   Rectangle {Layout.fillWidth:true;Layout.fillHeight:true;color:"#092309";radius:3
    ListView {
     id:lines;objectName:"classicLyricsList";anchors.fill:parent;anchors.margins:8;clip:true;spacing:8;model:panels.lyrics.lines
     property bool following:true
     onMovementStarted:following=false
     onModelChanged:following=true
     Connections {target:panels.lyrics;function onActiveIndexChanged(){if(lines.following&&panels.lyrics.activeIndex>=0)lines.positionViewAtIndex(panels.lyrics.activeIndex,ListView.Center)}}
     ScrollBar.vertical:ScrollBar {}
     delegate:Text {required property var modelData;required property int index;width:lines.width-16;text:modelData.text;textFormat:Text.PlainText;wrapMode:Text.Wrap;color:panels.lyrics.activeIndex===index?"#85eb57":"#d0e5c7";font.bold:panels.lyrics.activeIndex===index
      MouseArea {anchors.fill:parent;enabled:panels.lyrics.synchronized&&audioEngine.seekable;onClicked:{lines.following=true;player.seekPosition(parent.modelData.seconds)}}
     }
    }
   }
   Button {text:player.tr("Acompanhar música");implicitWidth:190;visible:!lines.following;onClicked:{lines.following=true;if(panels.lyrics.activeIndex>=0)lines.positionViewAtIndex(panels.lyrics.activeIndex,ListView.Center)}}
  }
 }
}
