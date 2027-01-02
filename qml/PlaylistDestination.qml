import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
 id:panel
 required property var player
 required property var catalogSource
 property string detailId:""
 property var entries:[]
 property var tracks:[]
 property var coverOverrides:player.readExploreCovers()
 property bool playOnReady:false
 property string playlistAction:""
 property var playCounts:({})
 property int statsToken:Math.floor(Date.now()%1000000000)
 signal playbackStarted()
 readonly property bool smart:!!(detail&&detail.rule&&detail.rule.criterion)
 ExploreSelection {
  id:selection;player:panel.player;catalogSource:panel.catalogSource
  onCompleted:{
   panel.tracks=panel.catalogSource.resolveIds(selection.ids)
   panel.requestPlayCounts()
   if(panel.playOnReady){
    panel.playOnReady=false
    if(panel.visible&&selection.available&&panel.tracks.length&&panel.player.playCollection(selection.ids,false,""))panel.playbackStarted()
   }
  }
 }
 function loadSmart(play){
  playOnReady=play
  selection.load(detail.rule,true)
 }

 readonly property var detail:entries.find(entry=>entry.id===detailId)
 signal playlistOpened(string id)
 signal backRequested()
 function refreshEntries(){
  const next=catalogSource.playlistEntries()
  if(next.length!==entries.length||next.some((entry,i)=>entry.id!==entries[i].id||entry.name!==entries[i].name))
   entries=next
 }
 function chooseCover(id){
  if(!id)return
  const chosen=player.chooseExploreCover("playlist:"+id)
  if(String(chosen)==="")return
  const next=Object.assign({},coverOverrides);next["playlist:"+id]=String(chosen)
  coverOverrides=next;player.saveExploreCovers(next)
 }
 function runPlaylistAction(){
  let ok=false
  if(playlistAction==="rename")ok=catalogSource.renamePlaylistById(detailId,playlistActionName.text)
  else if(playlistAction==="duplicate")ok=catalogSource.duplicatePlaylist(detailId,playlistActionName.text)
  if(ok)playlistActionDialog.close();else playlistActionError.text=player.tr("Escolha um nome único, com até 120 caracteres.")
 }
 function refreshTracks(){
  if(!visible||!detailId||smart)return
  const next=catalogSource.resolveIds(catalogSource.playlistTrackIds(detailId))
  if(next.length!==tracks.length||next.some((track,i)=>track.id!==tracks[i].id||track.title!==tracks[i].title||track.artist!==tracks[i].artist))tracks=next
 }
 function requestPlayCounts(){
  statsToken=(statsToken+1)%1000000000;playCounts={}
  const ids=tracks.map(track=>track.id)
  if(ids.length)player.statisticsSource.requestTrackSummary(statsToken,ids)
 }
 function refreshDetail(){
  if(!visible||!detailId)return
  if(smart)loadSmart(false)
  else refreshTracks()
 }
 onDetailIdChanged:{
  tracks=[];playOnReady=false;selection.clear();trackList.positionViewAtBeginning()
  Qt.callLater(refreshDetail)
 }
 onVisibleChanged:{
  if(visible){refreshEntries();Qt.callLater(refreshDetail)}
  else{playOnReady=false;selection.clear()}
 }
 Component.onCompleted:refreshEntries()
 Connections {
  target:panel.catalogSource
  function onPlaylistsChanged(){panel.refreshEntries();panel.refreshTracks()}
  function onChanged(){if(panel.smart&&panel.visible)panel.loadSmart(false);else panel.refreshTracks()}
 }
 Connections {target:panel.player.statisticsSource;function onTrackSummaryReady(request,rows,available){if(request===panel.statsToken)panel.playCounts=rows}}
 onTracksChanged:requestPlayCounts()
 ColumnLayout {
  anchors.top:parent.top;anchors.bottom:parent.bottom;anchors.horizontalCenter:parent.horizontalCenter
  width:Math.min(parent.width,900);spacing:10
  CollectionHeader {
   visible:!!panel.detailId;Layout.fillWidth:true;player:panel.player
   contentItem:RowLayout {spacing:10
    MetalButton {objectName:"playlistBack";text:"‹";textSize:30;implicitWidth:40;implicitHeight:48;focusPolicy:Qt.NoFocus;palette.buttonText:"white";Accessible.name:panel.player.tr("Voltar");onClicked:panel.backRequested()}
    PlaylistArtwork {
     id:playlistCover
     Layout.preferredWidth:64;Layout.preferredHeight:64
     player:panel.player;catalogSource:panel.catalogSource;playlistId:panel.detailId;trackOverride:panel.tracks
     customSource:panel.coverOverrides["playlist:"+panel.detailId]||""
     Accessible.name:panel.player.tr("Escolher capa da playlist")
    }
    ColumnLayout {Layout.fillWidth:true;Layout.minimumWidth:0;spacing:3
     Label {Layout.fillWidth:true;textFormat:Text.PlainText;elide:Text.ElideRight;text:panel.detail?panel.detail.name:"";font.bold:true;font.pixelSize:18;color:panel.player.primaryText}
     Label {text:panel.player.tr(panel.tracks.length===1?"%1 música":"%1 músicas").arg(panel.tracks.length);color:panel.player.secondaryText;font.pixelSize:12}
    }
    Item {Layout.fillWidth:true}
    MetalButton {id:playlistActions;objectName:"playlistActionsButton";visible:!!panel.detail;implicitWidth:36;implicitHeight:42;accent:panel.player.accent;Accessible.name:panel.player.tr("Ações da playlist");onClicked:playlistActionsMenu.popup(this,0,height)
     contentItem:Column {anchors.centerIn:parent;spacing:3;Repeater {model:3;delegate:Rectangle {width:3;height:3;radius:1.5;color:playlistActions.accent}}}
    }
   }
  }
  ThemeMenu {id:playlistCoverMenu;roles:panel.player.themeRoles;accent:panel.player.accent;surface:panel.player.surface
   ThemeMenuItem {text:panel.player.tr("Escolher capa…");accent:panel.player.accent;surface:panel.player.surface;onTriggered:panel.chooseCover(panel.detailId)}
   ThemeMenuItem {text:panel.player.tr("Restaurar capa padrão");accent:panel.player.accent;surface:panel.player.surface;enabled:!!panel.coverOverrides["playlist:"+panel.detailId];onTriggered:{const next=Object.assign({},panel.coverOverrides);delete next["playlist:"+panel.detailId];panel.coverOverrides=next;panel.player.saveExploreCovers(next)}}
  }
  ThemeMenu {id:playlistActionsMenu;roles:panel.player.themeRoles;accent:panel.player.accent;surface:panel.player.surface
   ThemeMenuItem {text:panel.player.tr("Exportar");accent:panel.player.accent;surface:panel.player.surface;enabled:panel.tracks.length>0&&!selection.loading;onTriggered:panel.player.exportSelection(panel.smart?selection.ids:panel.catalogSource.playlistTrackIds(panel.detailId))}
   MenuSeparator {}
   ThemeMenuItem {text:panel.player.tr("Escolher capa…");accent:panel.player.accent;surface:panel.player.surface;onTriggered:panel.chooseCover(panel.detailId)}
   ThemeMenuItem {text:panel.player.tr("Restaurar capa padrão");accent:panel.player.accent;surface:panel.player.surface;enabled:!!panel.coverOverrides["playlist:"+panel.detailId];onTriggered:{const next=Object.assign({},panel.coverOverrides);delete next["playlist:"+panel.detailId];panel.coverOverrides=next;panel.player.saveExploreCovers(next)}}
   MenuSeparator {visible:!panel.smart}
   ThemeMenuItem {text:panel.player.tr("Renomear playlist…");accent:panel.player.accent;surface:panel.player.surface;onTriggered:{panel.playlistAction="rename";playlistActionDialog.open()}}
   ThemeMenuItem {text:panel.player.tr("Duplicar playlist…");accent:panel.player.accent;surface:panel.player.surface;onTriggered:{panel.playlistAction="duplicate";playlistActionDialog.open()}}
   ThemeMenuItem {text:panel.player.tr("Excluir playlist…");accent:panel.player.accent;surface:panel.player.surface;enabled:panel.catalogSource.playlistEntries().length>1;onTriggered:playlistDeleteDialog.open()}
  }
  RowLayout {
   visible:!panel.detailId;Layout.fillWidth:true
   Label {Layout.fillWidth:true;text:panel.player.tr("Playlists");font.bold:true;color:panel.player.accent}
  }
  SonarSearchField {clearLabel:panel.player.tr("Limpar pesquisa");
   id:search;objectName:"savedPlaylistsSearch";visible:!panel.detailId;Layout.fillWidth:true
   placeholderText:panel.player.tr("Pesquisar…")
  }
  Item {
   Layout.fillWidth:true;Layout.fillHeight:true
   ListView {
    ScrollBar.vertical:OverflowScrollBar {}
    id:playlistList;objectName:"savedPlaylistsList";anchors.fill:parent;clip:true;spacing:6;visible:!panel.detailId
    model:panel.entries.filter(entry=>entry.name.toLocaleLowerCase().includes(search.text.toLocaleLowerCase()))
    delegate:ItemDelegate {
     required property var modelData
     objectName:"savedPlaylist-"+modelData.id
     width:ListView.view.width;text:modelData.rule&&modelData.rule.criterion?modelData.name+" · "+panel.player.tr("Playlist inteligente"):modelData.name
     contentItem:Label {text:parent.text;textFormat:Text.PlainText;elide:Text.ElideRight;color:panel.player.primaryText}
     background:SquircleSurface {radius:10;color:parent.down?panel.player.themeRoles.pressed:parent.hovered||parent.visualFocus?panel.player.themeRoles.hover:"transparent"}
     onClicked:panel.playlistOpened(modelData.id)
    }
   }
   ListView {
    ScrollBar.vertical:OverflowScrollBar {palette.mid:panel.player.accent}
    id:trackList;objectName:"savedPlaylistTracks";anchors.fill:parent;anchors.margins:8;clip:true;spacing:2;visible:!!panel.detail
    model:panel.tracks
    delegate:ItemDelegate {
     required property var modelData
     objectName:"savedPlaylistTrack-"+modelData.id
     width:ListView.view.width-8;enabled:!modelData.missing
     onClicked:{const ids=panel.smart?selection.ids:panel.catalogSource.playlistTrackIds(panel.detailId);if(panel.player.playCollection(ids,false,modelData.id))panel.playbackStarted()}
     contentItem:RowLayout {spacing:10
      ColumnLayout {Layout.fillWidth:true;spacing:2
       Label {Layout.fillWidth:true;elide:Text.ElideRight;textFormat:Text.PlainText;color:panel.player.primaryText;text:modelData.title||""}
       Label {Layout.fillWidth:true;elide:Text.ElideRight;textFormat:Text.PlainText;color:panel.player.secondaryText;text:panel.player.artistText(modelData.artist||"")}
      }
      Label {text:panel.player.tr("%1 reproduções").arg(Number((panel.playCounts[modelData.id]||{}).plays||0));color:panel.player.secondaryText;font.pixelSize:11}
     }
     background:SquircleSurface {radius:9;color:parent.hovered?panel.player.themeRoles.hover:"transparent";border.width:0}
    }
   }
   Label {
    anchors.centerIn:parent;visible:!!panel.detailId&&(!panel.detail||panel.tracks.length===0)
    text:panel.player.tr(selection.loading?"Carregando estatísticas…":selection.available?"Nenhuma faixa disponível":"Estatísticas indisponíveis");color:panel.player.secondaryText
   }
  }
 }
 Dialog {id:playlistActionDialog;modal:true;anchors.centerIn:parent;width:Math.min(420,panel.width-24);padding:20;spacing:12;title:panel.player.tr(panel.playlistAction==="rename"?"Renomear playlist":"Duplicar playlist")
  onOpened:{playlistActionName.text=panel.playlistAction==="rename"?panel.detail.name:panel.detail.name+" (cópia)";playlistActionError.text="";playlistActionName.forceActiveFocus()}
  background:SquircleSurface {color:panel.player.surface;radius:12;border.color:panel.player.themeRoles.border}
  ColumnLayout {width:parent.width;spacing:10
   TextField {id:playlistActionName;Layout.fillWidth:true;maximumLength:120;placeholderText:panel.player.tr("Nome da playlist");onAccepted:panel.runPlaylistAction()}
   Label {id:playlistActionError;Layout.fillWidth:true;visible:text!=="";color:panel.player.secondaryText;wrapMode:Text.Wrap}
  }
  footer:RowLayout {Item {Layout.fillWidth:true} MetalButton {text:panel.player.tr("Cancelar");implicitWidth:96;textSize:13;onClicked:playlistActionDialog.close()} MetalButton {text:panel.player.tr("Salvar");implicitWidth:96;textSize:13;accent:panel.player.accent;onClicked:panel.runPlaylistAction()}}
 }
 Dialog {id:playlistDeleteDialog;modal:true;anchors.centerIn:parent;width:Math.min(420,panel.width-24);padding:20;spacing:12;title:panel.player.tr("Excluir playlist?")
  background:SquircleSurface {color:panel.player.surface;radius:12;border.color:panel.player.themeRoles.border}
  contentItem:Label {text:panel.player.tr("A playlist será removida. As faixas da biblioteca serão mantidas.");color:panel.player.primaryText;wrapMode:Text.Wrap}
  footer:RowLayout {Item {Layout.fillWidth:true} MetalButton {text:panel.player.tr("Não");implicitWidth:96;textSize:13;onClicked:playlistDeleteDialog.close()} MetalButton {text:panel.player.tr("Sim");implicitWidth:96;textSize:13;accent:panel.player.accent;onClicked:{panel.catalogSource.deletePlaylistById(panel.detailId);playlistDeleteDialog.close();panel.backRequested()}}}
 }
}
