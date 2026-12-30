import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Sonar 1.0

Item {
 id:panel
 objectName:"exploreDestination"
 required property var player
 required property var catalogSource
 signal playbackStarted()
 signal opened(string id)
 signal backRequested()
 property string detailId:""
 readonly property var detail:criteria.find(entry=>entry.id===detailId)
 readonly property bool savedDetail:detailId.startsWith("playlist:")
 readonly property string savedDetailId:savedDetail?detailId.slice("playlist:".length):""
 property var savedEntries:[]
 property var smartArtworkIds:({})
 property var playCounts:({})
 property int statsRequestToken:Math.floor(Date.now()%1000000000)
 readonly property var playlistCards:{
  const favorite=criteria.find(entry=>entry.id==="favorite")
  const ordered=[favorite].filter(Boolean).concat(criteria.filter(entry=>entry.id!=="favorite"))
  return ordered.map(entry=>({kind:"smart",id:entry.id,name:title(entry,defaultDays(entry.id))})).concat(
   savedEntries.map(entry=>({kind:"saved",id:entry.id,name:entry.name,playlistId:entry.id}))
  )
 }
 property var covers:player.readExploreCovers()
 property string contextPlaylistId:""
 property string contextPlaylistName:""
 property string playlistAction:""
 function refreshSavedEntries(){savedEntries=catalogSource.playlistEntries()}
 function title(entry,days){
  if(!entry)return ""
  const label=player.tr(entry.label)
  if(!["most","least","played","added","repeat"].includes(entry.id))return label
  const time=periods.find(item=>item.days===days)
  return player.tr("%1 · %2").arg(label).arg(player.tr(time.label))
 }
 function defaultDays(id){return id==="repeat"?30:0}
 function writeCover(url){
  if(!detailId)return
  const next=Object.assign({},covers)
  if(url)next[detailId]=String(url)
  else delete next[detailId]
  covers=next
  player.saveExploreCovers(next)
 }
 function runPlaylistAction(){
  let ok=false
  if(playlistAction==="rename")ok=catalogSource.renamePlaylistById(contextPlaylistId,playlistActionName.text)
  else if(playlistAction==="duplicate")ok=catalogSource.duplicatePlaylist(contextPlaylistId,playlistActionName.text)
  if(ok)playlistActionDialog.close();else playlistActionError.text=panel.player.tr("Escolha um nome único, com até 120 caracteres.")
 }

 readonly property var criteria:[
  {id:"favorite",label:"Favoritos"},
  {id:"most",label:"Mais tocadas"}, {id:"least",label:"Menos tocadas"},
  {id:"gems",label:"Joias esquecidas"}, {id:"never",label:"Nunca tocadas"},
  {id:"played",label:"Tocadas recentemente"}, {id:"added",label:"Adicionadas recentemente"},
  {id:"repeat",label:"Em repetição"}, {id:"favorites",label:"Favoritas esquecidas"}
 ]
 readonly property var periods:[
  {days:7,label:"Últimos 7 dias"}, {days:30,label:"Últimos 30 dias"},
  {days:90,label:"Últimos 3 meses"}, {days:180,label:"Últimos 6 meses"},
  {days:365,label:"Último ano"}, {days:0,label:"Todo o período"}
 ]
 readonly property string criterionId:detailId
 readonly property bool usesPeriod:["most","least","played","added","repeat"].includes(criterionId)
 readonly property var rule:({criterion:criterionId,days:usesPeriod?periods[Math.max(0,period.currentIndex)].days:0})
 readonly property var rows:catalogSource.resolveIds(results.ids)
 ExploreSelection {id:results;player:panel.player;catalogSource:panel.catalogSource}
 function refresh(newSession){
  if(visible&&detailId&&!savedDetail&&catalogSource.libraryReady)results.load(rule,newSession)
 }
 function requestPlayCounts(){
  statsRequestToken=(statsRequestToken+1)%1000000000;playCounts={}
  if(!savedDetail&&results.ids.length)player.statisticsSource.requestTrackSummary(statsRequestToken,results.ids)
 }
 onDetailIdChanged:{
  results.clear()
  if(!detailId)covers=player.readExploreCovers()
  if(savedDetail)return
  period.currentIndex=periods.findIndex(item=>item.days===defaultDays(detailId))
  Qt.callLater(refresh)
 }
 onRuleChanged:if(!savedDetail)Qt.callLater(refresh)
 onVisibleChanged:if(visible){refreshSavedEntries();if(!savedDetail)Qt.callLater(refresh)}
 onRowsChanged:{list.positionViewAtBeginning();requestPlayCounts()}
 Connections {
  target:panel.catalogSource
  function onStorageChanged(){if(panel.visible&&panel.catalogSource.libraryReady&&!results.loading&&!results.ids.length)Qt.callLater(panel.refresh)}
  function onPlaylistsChanged(){panel.refreshSavedEntries()}
 }
 Connections {target:panel.player.statisticsSource;function onTrackSummaryReady(request,tracks,available){if(request===panel.statsRequestToken)panel.playCounts=tracks}}
 Component.onCompleted:refreshSavedEntries()
 Repeater {
  model:panel.criteria.filter(entry=>entry.id!=="favorite")
  delegate:ExploreSelection {
   required property var modelData
   player:panel.player;catalogSource:panel.catalogSource
   function loadCover(){
    const days=panel.defaultDays(modelData.id)
    load({criterion:modelData.id,days:days},false)
   }
   onCompleted:{
    const next=Object.assign({},panel.smartArtworkIds)
    next[modelData.id]=ids.slice(0,4)
    panel.smartArtworkIds=next
   }
   Connections {target:panel;function onVisibleChanged(){if(panel.visible)Qt.callLater(loadCover)}}
   Component.onCompleted:if(panel.visible)Qt.callLater(loadCover)
  }
 }
 component Cover:SquircleClip {
  id:cover
  required property string selectionId
  readonly property var palettes:[["#226968","#102c40"],["#366795","#142643"],["#684a90","#261c47"],["#483b75","#221940"],["#a34d6b","#4e2036"],["#367958","#16372c"],["#a36543","#48283d"],["#714f92","#301e4b"],["#c98645","#4a2d24"],["#3c837e","#17363a"]]
  readonly property var tones:palettes[Math.max(0,panel.criteria.findIndex(item=>item.id===selectionId))]
  readonly property var artworkIds:panel.smartArtworkIds[selectionId]||[]
  readonly property var artworkTracks:panel.catalogSource.resolveIds(artworkIds)
  maskingEnabled:true;cornerRadii:[16,16,16,16]
  Rectangle {
   anchors.fill:parent
   gradient:Gradient {
    GradientStop {position:0;color:cover.tones[0]}
    GradientStop {position:1;color:cover.tones[1]}
   }
  }
  Grid {
   anchors.fill:parent;columns:2;rows:2
   visible:cover.selectionId!=="favorite"&&cover.artworkTracks.length>0
   Repeater {
    model:4
    delegate:Item {
     required property int index
     width:cover.width/2;height:cover.height/2
     readonly property var track:index<cover.artworkTracks.length?cover.artworkTracks[index]:null
     StableArtwork {
      anchors.fill:parent;visible:!!parent.track
      identity:panel.player.identity;identityBounds:panel.player.themeSpec.iconBounds
      preferredSource:parent.track&&parent.track.artworkKey?"image://artwork/"+parent.track.artworkKey+"/preview":""
      fallbackSource:parent.track?parent.track.cover||"":"";settled:true
     }
    }
   }
  }
  Text {
   anchors.centerIn:parent;visible:cover.selectionId==="favorite"
   text:cover.selectionId==="favorite"?"★":"♥";color:panel.player.accent
   font.pixelSize:parent.width*.48;font.bold:true
  }
  Image {
   anchors.centerIn:parent;width:parent.width*.65;height:width
   source:"qrc:/references/"+panel.player.identity;fillMode:Image.PreserveAspectFit
   sourceSize:Qt.size(128,128)
   visible:cover.selectionId!=="favorite"&&cover.artworkTracks.length===0
  }
  Image {
   anchors.fill:parent;source:panel.covers[cover.selectionId]||""
   asynchronous:true;fillMode:Image.PreserveAspectCrop
   sourceSize:Qt.size(288,288);visible:status===Image.Ready&&cover.selectionId!=="favorite"
  }
 }
 ColumnLayout {
  anchors.top:parent.top;anchors.bottom:parent.bottom;anchors.horizontalCenter:parent.horizontalCenter
  width:Math.min(parent.width,900);spacing:10;visible:!panel.detail&&!panel.savedDetail
  RowLayout {Layout.fillWidth:true
   Item {Layout.fillWidth:true}
   MetalButton {objectName:"createPlaylistInExplore";text:"+";textSize:26;implicitWidth:38;Accessible.name:panel.player.tr("Nova playlist");accent:panel.player.accent;onClicked:createDialog.open()}
  }
  Flickable {
   objectName:"exploreHomeScroll";Layout.fillWidth:true;Layout.fillHeight:true;clip:true
   contentWidth:width;contentHeight:homeCards.implicitHeight
   ScrollBar.vertical:OverflowScrollBar {palette.mid:panel.player.accent}
   ColumnLayout {
    id:homeCards;width:parent.width;spacing:8
    GridView {
     id:grid;objectName:"exploreGrid";Layout.fillWidth:true;Layout.preferredHeight:cellHeight*Math.ceil(count/columns);clip:true;interactive:false
     property int columns:Math.max(1,Math.floor(width/150))
     cellWidth:width/columns;cellHeight:166;model:panel.playlistCards
     delegate:ItemDelegate {
      required property var modelData
      objectName:modelData.kind==="smart"?"exploreCard-"+modelData.id:"exploreSavedPlaylist-"+modelData.id
      width:grid.cellWidth-12;height:grid.cellHeight-8
      Accessible.name:modelData.name
      onClicked:panel.opened(modelData.kind==="smart"?modelData.id:"playlist:"+modelData.playlistId)
      background:SquircleSurface {radius:16;color:parent.hovered?panel.player.themeRoles.hover:"transparent"}
      contentItem:ColumnLayout {
       Item {Layout.preferredWidth:98;Layout.preferredHeight:98;Layout.alignment:Qt.AlignHCenter
        Cover {anchors.fill:parent;visible:modelData.kind==="smart";selectionId:modelData.id}
        PlaylistArtwork {anchors.fill:parent;visible:modelData.kind==="saved";player:panel.player;catalogSource:panel.catalogSource;playlistId:modelData.playlistId||"";customSource:modelData.playlistId?panel.covers["playlist:"+modelData.playlistId]||"":""}
       }
       Label {Layout.fillWidth:true;text:modelData.name;horizontalAlignment:Text.AlignHCenter;wrapMode:Text.WordWrap;maximumLineCount:2;elide:Text.ElideRight;color:panel.player.primaryText}
      }
      MouseArea {
       anchors.fill:parent;acceptedButtons:Qt.RightButton
       onClicked:function(mouse){
        panel.contextPlaylistId=modelData.kind==="saved"?modelData.playlistId:modelData.id
        panel.contextPlaylistName=modelData.name
        const point=mapToItem(grid,mouse.x,mouse.y);playlistContextMenu.popup(grid,point.x,point.y)
       }
      }
     }
    }
   }
  }
 }
 PlaylistDestination {
  objectName:"unifiedSavedPlaylistDetail";anchors.fill:parent;visible:panel.savedDetail
  player:panel.player;catalogSource:panel.catalogSource;detailId:panel.savedDetailId
  onPlaylistOpened:function(id){panel.opened("playlist:"+id)}
  onBackRequested:panel.backRequested()
  onPlaybackStarted:panel.playbackStarted()
 }
 ColumnLayout {
  anchors.top:parent.top;anchors.bottom:parent.bottom;anchors.horizontalCenter:parent.horizontalCenter
  width:Math.min(parent.width,900);spacing:10;visible:!!panel.detail&&!panel.savedDetail
  CollectionHeader {
   player:panel.player
   contentItem:RowLayout {
    spacing:10
    MetalButton {objectName:"exploreBack";text:"‹";textSize:30;implicitWidth:40;implicitHeight:48;focusPolicy:Qt.NoFocus;palette.buttonText:"white";Accessible.name:panel.player.tr("Voltar");onClicked:panel.backRequested()}
    Item {id:smartCoverWrap;Layout.preferredWidth:72;Layout.preferredHeight:72
     Cover {anchors.fill:parent;selectionId:panel.detailId}
    }
    ColumnLayout {
     Layout.fillWidth:true;Layout.minimumWidth:0
     Label {objectName:"exploreDetailName";Layout.fillWidth:true;text:panel.title(panel.detail,panel.rule.days);font.bold:true;font.pixelSize:18;elide:Text.ElideRight;color:panel.player.primaryText}
     Label {text:panel.player.tr(panel.rows.length===1?"%1 música":"%1 músicas").arg(panel.rows.length);color:panel.player.secondaryText}
    }
    Item {Layout.fillWidth:true}
    MetalButton {id:smartActions;objectName:"smartActionsButton";implicitWidth:36;implicitHeight:42;accent:panel.player.accent;Accessible.name:panel.player.tr("Ações da playlist");onClicked:smartActionsMenu.popup(this,0,height)
     contentItem:Column {anchors.centerIn:parent;spacing:3;Repeater {model:3;delegate:Rectangle {width:3;height:3;radius:1.5;color:smartActions.accent}}}
    }
   }
  }
  Flow {
   Layout.fillWidth:true;spacing:6
   ThemeCombo {
    id:period;objectName:"explorePeriod";visible:panel.usesPeriod;currentIndex:5;width:146
    model:panel.periods.map(item=>panel.player.tr(item.label))
    accent:panel.player.accent;surface:panel.player.surface;base:panel.player.base
   }
  }
  ListView {
   id:list;objectName:"exploreTracks";Layout.fillWidth:true;Layout.fillHeight:true;clip:true;model:panel.rows
   ScrollBar.vertical:OverflowScrollBar {palette.mid:panel.player.accent}
   delegate:ItemDelegate {
    required property var modelData
    objectName:"exploreTrack-"+modelData.id
    width:list.width-12
    onClicked:if(panel.player.playCollection(results.ids,false,modelData.id))panel.playbackStarted()
    contentItem:RowLayout {
     ColumnLayout {Layout.fillWidth:true;spacing:2
      Label {Layout.fillWidth:true;elide:Text.ElideRight;textFormat:Text.PlainText;text:modelData.title;color:panel.player.primaryText}
      Label {Layout.fillWidth:true;elide:Text.ElideRight;textFormat:Text.PlainText;text:panel.player.artistText(modelData.artist);color:panel.player.secondaryText}
     }
     Label {text:panel.player.tr("%1 reproduções").arg(Number((panel.playCounts[modelData.id]||{}).plays||0));color:panel.player.secondaryText;font.pixelSize:11}
    }
    background:SquircleSurface {radius:8;color:parent.hovered?panel.player.themeRoles.hover:"transparent"}
   }
   Label {
    anchors.centerIn:parent;width:parent.width-12;horizontalAlignment:Text.AlignHCenter;wrapMode:Text.Wrap
    visible:list.count===0
    text:panel.player.tr(results.loading?"Carregando estatísticas…":results.available?"Nenhuma faixa disponível":"Estatísticas indisponíveis")
   }
  }
 }
 ThemeMenu {id:smartActionsMenu;roles:panel.player.themeRoles;accent:panel.player.accent;surface:panel.player.surface
  ThemeMenuItem {objectName:"saveExplore";text:panel.player.tr("Salvar");accent:panel.player.accent;surface:panel.player.surface;enabled:results.available&&!results.loading&&panel.catalogSource.libraryReady&&!panel.catalogSource.scanning;onTriggered:saveDialog.open()}
  ThemeMenuItem {objectName:"refreshExplore";text:panel.player.tr("Atualizar seleção");accent:panel.player.accent;surface:panel.player.surface;enabled:!results.loading;onTriggered:panel.refresh(true)}
  MenuSeparator {}
  ThemeMenuItem {text:panel.player.tr("Escolher capa…");accent:panel.player.accent;surface:panel.player.surface;onTriggered:{const chosen=panel.player.chooseExploreCover(panel.detailId);if(String(chosen)!=="")panel.writeCover(chosen)}}
  ThemeMenuItem {text:panel.player.tr("Restaurar capa padrão");accent:panel.player.accent;surface:panel.player.surface;enabled:!!panel.covers[panel.detailId];onTriggered:panel.writeCover("")}
 }
 ThemeMenu {id:playlistContextMenu;roles:panel.player.themeRoles;accent:panel.player.accent;surface:panel.player.surface
  ThemeMenuItem {text:panel.player.tr("Renomear playlist…");accent:panel.player.accent;surface:panel.player.surface;enabled:!!panel.contextPlaylistId&&!panel.contextPlaylistId.startsWith("favorite")&&panel.catalogSource.playlistEntries().some(entry=>entry.id===panel.contextPlaylistId&&!entry.rule.criterion);onTriggered:{panel.playlistAction="rename";playlistActionDialog.open()}}
  ThemeMenuItem {text:panel.player.tr("Duplicar playlist…");accent:panel.player.accent;surface:panel.player.surface;enabled:!!panel.contextPlaylistId&&panel.catalogSource.playlistEntries().some(entry=>entry.id===panel.contextPlaylistId&&!entry.rule.criterion);onTriggered:{panel.playlistAction="duplicate";playlistActionDialog.open()}}
  ThemeMenuItem {text:panel.player.tr("Excluir playlist…");accent:panel.player.accent;surface:panel.player.surface;enabled:!!panel.contextPlaylistId&&panel.catalogSource.playlistEntries().some(entry=>entry.id===panel.contextPlaylistId&&!entry.rule.criterion)&&panel.catalogSource.playlistEntries().length>1;onTriggered:playlistDeleteDialog.open()}
 }
 Dialog {id:playlistActionDialog;modal:true;anchors.centerIn:parent;width:Math.min(420,panel.width-24);padding:20;spacing:12;title:panel.player.tr(panel.playlistAction==="rename"?"Renomear playlist":"Duplicar playlist")
  onOpened:{playlistActionName.text=panel.playlistAction==="rename"?panel.contextPlaylistName:panel.contextPlaylistName+" (cópia)";playlistActionError.text="";playlistActionName.forceActiveFocus()}
  background:SquircleSurface {color:panel.player.surface;radius:12;border.color:panel.player.themeRoles.border}
  ColumnLayout {width:parent.width;spacing:10
   TextField {id:playlistActionName;Layout.fillWidth:true;maximumLength:120;placeholderText:panel.player.tr("Nome da playlist");onAccepted:panel.runPlaylistAction()}
   Label {id:playlistActionError;Layout.fillWidth:true;visible:text!=="";color:panel.player.secondaryText;wrapMode:Text.Wrap}
  }
  footer:RowLayout {spacing:12;Item {Layout.fillWidth:true} MetalButton {text:panel.player.tr("Cancelar");implicitWidth:96;textSize:13;onClicked:playlistActionDialog.close()} MetalButton {text:panel.player.tr("Salvar");implicitWidth:96;textSize:13;accent:panel.player.accent;onClicked:panel.runPlaylistAction()}}
 }
 Dialog {id:playlistDeleteDialog;modal:true;anchors.centerIn:parent;width:Math.min(420,panel.width-24);padding:20;spacing:12;title:panel.player.tr("Excluir playlist?")
  background:SquircleSurface {color:panel.player.surface;radius:12;border.color:panel.player.themeRoles.border}
  contentItem:Label {text:panel.player.tr("A playlist será removida. As faixas da biblioteca serão mantidas.");color:panel.player.primaryText;wrapMode:Text.Wrap}
  footer:RowLayout {Item {Layout.fillWidth:true} MetalButton {text:panel.player.tr("Não");implicitWidth:96;textSize:13;onClicked:playlistDeleteDialog.close()} MetalButton {text:panel.player.tr("Sim");implicitWidth:96;textSize:13;accent:panel.player.accent;onClicked:{panel.catalogSource.deletePlaylistById(panel.contextPlaylistId);playlistDeleteDialog.close()}}}
 }
  Dialog {
  id:saveDialog;modal:true;anchors.centerIn:parent;width:Math.min(420,panel.width-24);padding:20;spacing:12;title:panel.player.tr("Salvar seleção")
  property bool failed:false
  function save(){
   failed=!panel.catalogSource.saveSelection(name.text,results.ids,smart.checked?panel.rule:{})
   if(!failed)close()
  }
  onOpened:{name.text="";failed=false;smart.checked=panel.rows.length===0||panel.detailId==="favorite";name.forceActiveFocus()}
  background:SquircleSurface {color:panel.player.surface;radius:12;border.color:panel.player.themeRoles.divider}
  ColumnLayout {
   width:parent.width
   TextField {id:name;objectName:"explorePlaylistName";Layout.fillWidth:true;maximumLength:120;placeholderText:panel.player.tr("Nome da playlist");onAccepted:saveDialog.save()}
   ThemeCheck {id:smart;objectName:"saveSmartSelection";accent:panel.player.accent;surface:panel.player.surface;text:panel.player.tr("Salvar como smart playlist")}
   Label {Layout.fillWidth:true;visible:smart.checked;text:panel.player.tr("As faixas são atualizadas automaticamente conforme as regras desta seleção.");color:panel.player.secondaryText;font.pixelSize:12;wrapMode:Text.Wrap}
   Label {visible:saveDialog.failed;Layout.fillWidth:true;wrapMode:Text.Wrap;text:panel.player.tr("Não foi possível salvar a seleção.");color:panel.player.secondaryText}
  }
  footer:RowLayout {
   spacing:12
   Item {Layout.fillWidth:true}
   MetalButton {text:panel.player.tr("Cancelar");implicitWidth:96;textSize:13;onClicked:saveDialog.close()}
   MetalButton {objectName:"confirmExploreSave";text:panel.player.tr("Salvar");implicitWidth:96;textSize:13;enabled:smart.checked||panel.rows.length>0;onClicked:saveDialog.save()}
  }
 }
 Dialog {
  id:createDialog;objectName:"createPlaylistInExploreDialog";modal:true;anchors.centerIn:parent;width:Math.min(420,panel.width-24);padding:20;spacing:12;title:panel.player.tr("Nova playlist")
  property bool failed:false
  function submit(){failed=!panel.catalogSource.createPlaylist(newName.text,false);if(!failed){panel.refreshSavedEntries();close()}}
  onOpened:{newName.text="";failed=false;newName.forceActiveFocus()}
  background:SquircleSurface {color:panel.player.surface;radius:12;border.color:panel.player.themeRoles.divider}
  ColumnLayout {
   width:parent.width;spacing:10
   TextField {id:newName;objectName:"newPlaylistNameInExplore";Layout.fillWidth:true;maximumLength:120;placeholderText:panel.player.tr("Nome da playlist");onAccepted:createDialog.submit()}
   Label {Layout.fillWidth:true;visible:createDialog.failed;wrapMode:Text.Wrap;text:panel.player.tr("Escolha um nome único, com até 120 caracteres.");color:panel.player.secondaryText}
  }
  footer:RowLayout {
   spacing:12
   Item {Layout.fillWidth:true}
   MetalButton {text:panel.player.tr("Cancelar");implicitWidth:96;textSize:13;onClicked:createDialog.close()}
   MetalButton {objectName:"confirmCreatePlaylistInExplore";text:panel.player.tr("Criar");implicitWidth:96;textSize:13;onClicked:createDialog.submit()}
  }
 }
}
