import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
 id:view
 objectName:"artistsDestination"
 required property var player
 required property var catalogSource
 required property var route
 signal opened(string id)
 signal backRequested()
 signal collectionStarted()
 readonly property real pageWidth:Math.min(width,900)
 readonly property string artistId:route[0]||""
 readonly property string albumId:route[1]||""
 property var artists:[]
 property var artist:({})
 property var albumRows:[]
 property var stats:({})
 property bool statsAvailable:false
 property bool statsLoading:false
 property int token:0
 property var ordering:({})
 readonly property var modes:["Most Played","Least Played","Favorites","Alphabetical","Album Order","Recently Played","Shuffle"]
 readonly property int mode:ordering[artistId]||0
 readonly property var album:(artist.albums||[]).find(a=>a.id===albumId)
 readonly property var ranked:rank(artist.tracks||[],mode)
 readonly property var albums:(artist.albums||[]).slice().sort((a,b)=>(a.year||9999)-(b.year||9999)||compare(a.name,b.name))
 readonly property var smartCollections:[
  {id:"favorites",title:"Favoritos",mode:2,tracks:(artist.tracks||[]).filter(t=>t.favorite)}
 ]
 readonly property string alphabet:"ABCDEFGHIJKLMNOPQRSTUVWXYZ#"
 readonly property var artistRows:{
  const needle=search.text.trim().toLocaleLowerCase()
  const direction=artistSort.currentIndex===1?-1:1
  return artists.map(artist=>{
   const name=player.artistText(artist.name)
   const initial=name.trim().normalize("NFD").charAt(0).toUpperCase()
   const letter=/^[A-Z]$/.test(initial)?initial:"#"
   return {artist:artist,name:name,letter:letter}
  }).filter(row=>row.name.toLocaleLowerCase().includes(needle)).sort((a,b)=>{
   if(a.letter!==b.letter){
    if(a.letter==="#")return 1
    if(b.letter==="#")return -1
    return direction*compare(a.letter,b.letter)
   }
   return direction*(compare(a.name,b.name)||compare(a.artist.id,b.artist.id))
  })
 }
 readonly property var artistGroups:{
  const groups=[]
  let current=null
  for(const row of artistRows){
   if(!current||current.letter!==row.letter){current={letter:row.letter,rows:[]};groups.push(current)}
   current.rows.push(row)
  }
  return groups
 }
 readonly property var letterGroupPositions:{
  const positions={}
  artistGroups.forEach((group,index)=>{if(positions[group.letter]===undefined)positions[group.letter]=index})
  return positions
 }
 function compare(a,b){return String(a||"").localeCompare(String(b||""))}
 function plays(t){return stats[t.id]?Number(stats[t.id].plays):0}
 function rank(input,criterion){
  let rows=input.slice()
  if(criterion===2)rows=rows.filter(t=>t.favorite)
  const title=(a,b)=>compare(a.title,b.title)||compare(a.id,b.id)
  const number=(v)=>Number(v)>0?Number(v):999999
  const chronology=(a,b)=>number(a.year)-number(b.year)||compare(a.album,b.album)||compare(a.albumId,b.albumId)||number(a.discNumber)-number(b.discNumber)||number(a.trackNumber)-number(b.trackNumber)||title(a,b)
  if(criterion===0||criterion===1)rows.sort((a,b)=>(criterion===0?plays(b)-plays(a):plays(a)-plays(b))||chronology(a,b))
  else if(criterion===3)rows.sort(title)
  else if(criterion===5)rows.sort((a,b)=>((stats[b.id]||{}).lastPlayed||0)-((stats[a.id]||{}).lastPlayed||0)||chronology(a,b))
  else rows.sort(chronology)
  return rows
 }
 function play(rows,randomize,expand,first){
  if(catalogSource.scanning)return
  const started=player.playCollection(rows.filter(t=>!t.missing).map(t=>t.id),randomize,first)
  if(started&&expand)collectionStarted()
 }
 function refresh(){
  if(!visible)return
  if(!artistId){artists=catalogSource.artistEntries();return}
  artist=catalogSource.artistCollection(artistId)
  if(albumId)albumRows=catalogSource.albumTracks(albumId)
 }
 function readStats(){
  ++token;stats={};statsAvailable=false
  statsDelay.stop()
  statsLoading=!!(visible&&artistId&&(artist.tracks||[]).length)
  if(statsLoading)statsDelay.restart()
 }
 onArtistIdChanged:{artistPage.positionViewAtBeginning();refresh();readStats()}
 onAlbumIdChanged:if(visible)albumRows=albumId?catalogSource.albumTracks(albumId):[]
 onVisibleChanged:if(visible){refresh();readStats()}
 Component.onCompleted:if(visible){refresh();readStats()}
 Timer {id:statsDelay;interval:100;onTriggered:view.player.statisticsSource.requestTrackSummary(view.token,view.artist.tracks.map(t=>t.id))}
 Timer {id:refreshDelay;interval:180;onTriggered:view.refresh()}
 Connections {target:view.catalogSource;function onChanged(){if(view.visible&&!refreshDelay.running)refreshDelay.start()}}
 Connections {
  target:view.player.statisticsSource
  function onTrackSummaryReady(request,rows,available){
   if(request===view.token){view.stats=rows;view.statsAvailable=available;view.statsLoading=false}
  }
 }
 component BackButton:MetalButton {
  text:"‹  "+view.player.tr("Voltar")
  implicitWidth:104;implicitHeight:44;lit:true;font.bold:true
  accent:view.player.accent;Accessible.name:view.player.tr("Voltar")
  onClicked:view.backRequested()
 }
 component Cover:SquircleClip {
  id:cover
  maskingEnabled:true
  readonly property real corner:Math.min(width,height)*.18
  cornerRadii:[corner,corner,corner,corner]
  required property string trackId
  property url portrait:""
  property int edge:256
  readonly property var track:view.catalogSource.trackById(trackId)
  StableArtwork {
   anchors.fill:parent;visible:photo.status!==Image.Ready
   preferredSource:cover.track.artworkKey?"image://artwork/"+cover.track.artworkKey+"/preview":""
   fallbackSource:cover.track.cover||""
   identity:view.player.identity;identityBounds:view.player.themeSpec.iconBounds
  }
  Image {
   id:photo;anchors.fill:parent;source:cover.portrait
   asynchronous:true;fillMode:Image.PreserveAspectCrop
   sourceSize:Qt.size(cover.edge,cover.edge)
  }
 }
 component TrackRow:ItemDelegate {
  required property var track
  width:ListView.view?ListView.view.width:parent.width
  enabled:!track.missing
  contentItem:RowLayout {
   Label {Layout.fillWidth:true;elide:Text.ElideRight;textFormat:Text.PlainText;text:track.title||"";color:view.player.primaryText}
   Label {visible:view.statsAvailable&&!view.albumId;text:String(view.plays(track));color:view.player.secondaryText}
  }
  background:SquircleSurface {radius:8;color:parent.hovered?view.player.themeRoles.hover:"transparent"}
 }
 ColumnLayout {
   // Artist list page spans the whole pane (no 900px page cap) so the card
 // Flow packs as many columns as the available width allows.
 anchors.top:parent.top;anchors.bottom:parent.bottom;anchors.horizontalCenter:parent.horizontalCenter;width:view.width;visible:!view.artistId;spacing:8
  RowLayout {
   Layout.fillWidth:true
   SonarSearchField {clearLabel:view.player.tr("Limpar pesquisa");id:search;objectName:"artistSearch";Layout.fillWidth:true;placeholderText:view.player.tr("Pesquisar artistas…")
    color:view.player.primaryText;placeholderTextColor:view.player.secondaryText
    background:SquircleSurface {radius:12;color:view.player.surface;border.color:view.player.themeRoles.divider}
   }
   ThemeCombo {id:artistSort;objectName:"artistSort";Layout.preferredWidth:132;accent:view.player.accent;surface:view.player.surface;base:view.player.base;model:["A–Z","Z–A"]}
  }
  RowLayout {
   Layout.fillWidth:true;Layout.fillHeight:true;spacing:8
   ListView {
    id:alphabetIndex;objectName:"artistAlphabet"
    Layout.preferredWidth:28;Layout.fillHeight:true;clip:true;boundsBehavior:Flickable.StopAtBounds
    model:view.alphabet.split("")
    delegate:MetalButton {
     required property string modelData
     objectName:"artistLetter"+modelData
     width:alphabetIndex.width;height:Math.max(18,Math.floor(alphabetIndex.height/view.alphabet.length))
     text:modelData;textSize:12;accent:view.player.accent
     enabled:view.letterGroupPositions[modelData]!==undefined
     opacity:enabled?1:.42
     onClicked:artistGrid.positionViewAtIndex(view.letterGroupPositions[modelData],ListView.Beginning)
    }
   }
    ListView {
     id:artistGrid;objectName:"artistGrid"
     Layout.fillWidth:true;Layout.fillHeight:true;clip:true;spacing:18
     model:view.artistGroups
     ScrollBar.vertical:OverflowScrollBar {objectName:"artistGridScroll";palette.mid:view.player.accent;palette.dark:view.player.accent}
     delegate:ColumnLayout {
      required property var modelData
      readonly property var group:modelData
      width:artistGrid.width
      spacing:8
      Label {text:group.letter;font.bold:true;font.pixelSize:15;color:view.player.accent}
      Rectangle {Layout.preferredHeight:1;Layout.fillWidth:true;color:view.player.themeRoles.divider}
      Flow {
       id:cardFlow
       Layout.fillWidth:true
       spacing:8
       readonly property int cardWidth:140
       readonly property int columns:Math.max(1,Math.floor((width+spacing)/(cardWidth+spacing)))
       Layout.preferredHeight:Math.max(0,Math.ceil(group.rows.length/columns)*(132+spacing)-spacing)
       Repeater {
        model:group.rows
        delegate:ItemDelegate {
         required property var modelData
         objectName:"artistCard";width:cardFlow.cardWidth;height:132
         Accessible.name:modelData.name
         onClicked:view.opened(modelData.artist.id)
         contentItem:ColumnLayout {
          Cover {Layout.alignment:Qt.AlignHCenter;Layout.preferredWidth:82;Layout.preferredHeight:82;trackId:modelData.artist.representativeId;portrait:view.catalogSource.artistPhoto(modelData.artist.id);edge:256}
          Label {Layout.fillWidth:true;horizontalAlignment:Text.AlignHCenter;elide:Text.ElideRight;textFormat:Text.PlainText;text:modelData.name;color:view.player.primaryText}
         }
         background:SquircleSurface {radius:12;color:parent.hovered?view.player.themeRoles.hover:"transparent"}
        }
       }
      }
     }
    }
  }
 }
 ColumnLayout {
  anchors.top:parent.top;anchors.bottom:parent.bottom;anchors.horizontalCenter:parent.horizontalCenter
  width:view.pageWidth;visible:!!view.artistId&&!view.albumId;spacing:12
  CollectionHeader {
   player:view.player
   objectName:"artistHeader"
   contentItem:RowLayout {
    spacing:12
    BackButton {objectName:"artistBack"}
    Cover {objectName:"artistPortrait";Layout.preferredWidth:72;Layout.preferredHeight:72;trackId:view.artist.representativeId||"";portrait:view.catalogSource.artistPhoto(view.artistId);edge:512}
    ColumnLayout {
     Layout.fillWidth:true
     Label {objectName:"artistName";Layout.fillWidth:true;font.bold:true;font.pixelSize:22;elide:Text.ElideRight;textFormat:Text.PlainText;text:view.player.artistText(view.artist.name||"");color:view.player.primaryText}
     Label {Layout.fillWidth:true;elide:Text.ElideRight;color:view.player.secondaryText
      text:(view.artist.tracks||[]).length+" "+view.player.tr("Músicas")+" · "+view.albums.length+" "+view.player.tr("Álbuns")}
     Label {Layout.fillWidth:true;elide:Text.ElideRight;color:view.player.secondaryText
      text:view.statsAvailable?Object.values(view.stats).reduce((n,t)=>n+Number(t.plays),0)+" "+view.player.tr("reproduções válidas"):view.statsLoading?view.player.tr("Carregando estatísticas…"):view.player.tr("Estatísticas indisponíveis")}
    }
   }
  }
  ListView {
   id:artistPage;objectName:"artistDetail"
   Layout.fillWidth:true;Layout.fillHeight:true;clip:true;model:view.ranked
   ScrollBar.vertical:OverflowScrollBar {objectName:"artistDetailScroll";palette.mid:view.player.accent;palette.dark:view.player.accent}
   header:ColumnLayout {
    width:artistPage.width;spacing:12
    Flow {
     Layout.fillWidth:true;spacing:6
     MetalButton {objectName:"artistPlayAll";text:view.player.tr("Play All");implicitWidth:105;accent:view.player.accent;onClicked:view.play(view.rank(view.artist.tracks||[],0),false,true)}
     MetalButton {objectName:"artistShuffle";text:view.player.tr("Shuffle");implicitWidth:92;accent:view.player.accent;onClicked:view.play(view.artist.tracks||[],true,true)}
     ThemeCombo {
      objectName:"artistPlaybackOrder";width:145;model:view.modes.map(s=>view.player.tr(s));currentIndex:view.mode
      accent:view.player.accent;surface:view.player.surface;base:view.player.base
      onActivated:function(index){const next=Object.assign({},view.ordering);next[view.artistId]=index;view.ordering=next}
     }
     MetalButton {objectName:"artistPlayOrder";text:view.player.tr("Reproduzir");implicitWidth:100;accent:view.player.accent;onClicked:view.play(view.ranked,view.mode===6,true)}
    }
    Label {visible:view.smartCollections.some(c=>c.tracks.length>0);text:view.player.tr("Playlists inteligentes");color:view.player.accent}
    ListView {
     objectName:"artistSmartPlaylists";Layout.fillWidth:true
     readonly property var availableCollections:view.smartCollections.filter(c=>c.tracks.length>0)
     Layout.preferredHeight:availableCollections.length?116:0
     orientation:ListView.Horizontal;clip:true;spacing:6;model:availableCollections
     delegate:ItemDelegate {
      required property var modelData
      objectName:"artistSmartPlaylist-"+modelData.id;width:112;height:110
      contentItem:ColumnLayout {
       Cover {Layout.alignment:Qt.AlignHCenter;Layout.preferredWidth:64;Layout.preferredHeight:64;trackId:modelData.tracks[0].id}
       Label {Layout.fillWidth:true;elide:Text.ElideRight;textFormat:Text.PlainText;text:view.player.tr(modelData.title)+" · "+modelData.tracks.length;color:view.player.primaryText}
      }
      onClicked:{const next=Object.assign({},view.ordering);next[view.artistId]=modelData.mode;view.ordering=next;artistPage.positionViewAtIndex(0,ListView.Beginning)}
     }
    }
    Label {visible:view.albums.length>0;text:view.player.tr("Álbuns");color:view.player.accent}
    ListView {
     objectName:"artistAlbums";Layout.fillWidth:true;Layout.preferredHeight:view.albums.length?116:0
     orientation:ListView.Horizontal;clip:true;spacing:6;model:view.albums
     delegate:ItemDelegate {
      required property var modelData
      objectName:"albumCard";width:112;height:110
      contentItem:ColumnLayout {
       Cover {Layout.alignment:Qt.AlignHCenter;Layout.preferredWidth:64;Layout.preferredHeight:64;trackId:modelData.representativeId}
       Label {Layout.fillWidth:true;elide:Text.ElideRight;textFormat:Text.PlainText;text:modelData.name+(modelData.year?" ("+modelData.year+")":"");color:view.player.primaryText}
      }
      onClicked:view.opened(modelData.id)
     }
    }
    Label {text:view.player.tr("Músicas");color:view.player.accent}
   }
   delegate:TrackRow {required property int index;objectName:"artistTrackRow"+index;required property var modelData;track:modelData;onClicked:view.play(view.ranked,false,false,modelData.id)}
  }
 }
 ColumnLayout {
  anchors.top:parent.top;anchors.bottom:parent.bottom;anchors.horizontalCenter:parent.horizontalCenter;width:view.pageWidth;visible:!!view.albumId;spacing:8
  CollectionHeader {
   player:view.player
   id:albumHeader
   objectName:"albumHeader"
   readonly property var representative:view.catalogSource.trackById(view.album?view.album.representativeId:"")
   contentItem:RowLayout {
    spacing:12
    BackButton {objectName:"albumBack"}
    Cover {Layout.preferredWidth:72;Layout.preferredHeight:72;trackId:view.album?view.album.representativeId:""}
    ColumnLayout {
     Layout.fillWidth:true;spacing:3
     Label {Layout.fillWidth:true;elide:Text.ElideRight;textFormat:Text.PlainText;color:view.player.primaryText;font.bold:true;font.pixelSize:22
      text:view.player.artistText(albumHeader.representative.albumArtist||albumHeader.representative.artist||view.artist.name||"")}
     Label {Layout.fillWidth:true;elide:Text.ElideRight;textFormat:Text.PlainText;color:view.player.primaryText;font.pixelSize:13;text:view.album?view.album.name:""}
     Label {Layout.fillWidth:true;elide:Text.ElideRight;color:view.player.secondaryText;font.pixelSize:10;visible:text!=="";text:view.album&&view.album.year?String(view.album.year):""}
    }
    MetalButton {objectName:"albumPlay";text:view.player.tr("Reproduzir");implicitWidth:100;accent:view.player.accent;onClicked:view.play(view.albumRows,false,true)}
   }
  }
  ListView {
   objectName:"albumTrackList";Layout.fillWidth:true;Layout.fillHeight:true;clip:true;model:view.albumRows
   ScrollBar.vertical:OverflowScrollBar {objectName:"albumTrackScroll";palette.mid:view.player.accent;palette.dark:view.player.accent}
   delegate:TrackRow {required property int index;objectName:"albumTrackRow"+index;required property var modelData;track:modelData;onClicked:view.play(view.albumRows,false,false,modelData.id)}
  }
 }
}