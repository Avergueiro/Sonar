import Sonar 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

Item {
 id:shell
 required property var player
 required property var playback
 required property Item playbackPanel
 required property Item collectionPanel
 required property Item wordsPanel
 required property Item artworkPanel
 required property Item equalizerPanel
 required property Item visualizationPanel
 property alias collectionToolsHost:toolsHost

 // The shell is measured in logical units after the user's interface scale.
 // Page changes never request a native resize or recreate a mounted panel.
 readonly property bool split:player.layoutMode!==2 && player.width/player.uiScale>=960
                              && (player.layoutMode===1 || player.width>=player.height*1.15)
 // Keep a separate route stack for each destination so changing tabs does not
 // discard a nested page. Subpages in later phases can reuse this history.
 property var pageRoutes:({})
 readonly property var currentRoute:pageRoutes[page]||[]
 function pushRoute(segment){
  if(!segment)return
  const next=Object.assign({},pageRoutes)
  next[page]=currentRoute.concat([segment]);pageRoutes=next
 }
 function goBack(){
  if(currentRoute.length===0)return
  const next=Object.assign({},pageRoutes)
  next[page]=currentRoute.slice(0,-1);pageRoutes=next
 }
 // Clicking the already-selected section pops its nested pages back to the
 // section root; sections without a route keep the previous close/restore.
 function clearRoute(){
  if(currentRoute.length===0)return
  const next=Object.assign({},pageRoutes)
  next[page]=[];pageRoutes=next
 }
 Shortcut {sequence:"Alt+Left";enabled:shell.visible&&!shell.player.gameMode&&!shell.player.skinWindow&&shell.currentRoute.length>0&&(shell.split||!shell.fullPlayerVisible);onActivated:shell.goBack()}
 property int page:-1
 property bool mobileExpanded:false
 property bool updatePanelOpen:false
 property bool updateBellAnnounced:false
 // Bell visibility: fully opaque whenever an update is available, otherwise
 // a subdued 30%. The busy pulse animates bellPulseScale (multiplied into the
 // bell opacity) so it never breaks the base binding.
 property real bellPulseScale:1
 function syncUpdateBellAnnouncement(){
  if(shell.player.updateAvailable&&!shell.updateBellAnnounced&&shell.player.effectsEnabled&&shell.player.updateNotifications&&!shell.player.reducedMotion)bellSwing.start()
  shell.updateBellAnnounced=shell.player.updateAvailable
 }
 readonly property int rightSection:(split||!mobileExpanded)&&(page===0||page===1)?page:-1
 readonly property int leftSection:(split||!mobileExpanded)&&(page===2||page===3)?page:-1
 readonly property bool fullPlayerVisible:split||page===-1||mobileExpanded
 property real playerProgress:fullPlayerVisible?1:0
 Behavior on playerProgress {
  enabled:!shell.split&&shell.duration>0
  NumberAnimation {id:slideAnimation;duration:shell.duration;easing.type:Easing.InOutCubic}
 }
 readonly property real coreWidth:split?Math.min(640,Math.max(390,width*.41)):width
 property bool upNextEnabled:false
 property bool upNextOpen:false
 property real queueExtent:upNextEnabled&&upNextOpen?Math.max(0,Math.min(544,body.height-420)):0
 Behavior on queueExtent {
  NumberAnimation {id:queueAnimation;duration:shell.duration;easing.type:Easing.InOutCubic}
 }
 readonly property bool animating:queueAnimation.running||pageAnimation.running||slideAnimation.running
 readonly property int duration:player.reducedMotion?0:player.moduleAnimationMs
 readonly property color line:player.themeRoles.divider
 onSplitChanged:if(split){mobileExpanded=false;if(page===-1)page=0}
 // Bottom navigation destinations: Tracks, Artists and Settings are mandatory
 // and always present; the optional entries follow the persisted
 // navigation*Enabled flags on the player root (Main.qml). The visible list
 // is rebuilt by refreshNavModel() and kept reactive through explicit signal
 // handlers (dependency-safe for the var-typed player reference).
 property var navModel:[]
 property bool navMotionReady:false
 readonly property bool navMotion:navMotionReady&&player.navigationIconMotion&&!player.reducedMotion
 // Rapid toggles must not interrupt running add/remove/move transitions:
 // overlapping mutations orphan fading delegates and collide the x displacement
 // animations, leaving ghost buttons until a later clean change relayouts the
 // view. The first toggle applies immediately; further toggles inside the
 // animation window coalesce into one trailing refresh. With animations off
 // (navMotion false) every refresh stays immediate.
 property real lastNavRefreshMs:0
 function requestNavRefresh(){
  if(!shell.navMotion||Date.now()-shell.lastNavRefreshMs>=330){shell.refreshNavModel();return}
  navSettleTimer.start()
 }
 Timer {id:navSettleTimer;interval:330;onTriggered:shell.refreshNavModel()}
 function refreshNavModel(){shell.lastNavRefreshMs=Date.now()
  const root=shell.player
  const destinations=[
   {id:1,page:0,icon:"tracks",label:"Músicas · navegação",enabled:true},
   {id:7,page:5,icon:"artists",label:"Artistas",enabled:true},
   {id:9,page:6,icon:"playlists",label:"Playlists",enabled:root.navigationPlaylistsEnabled!==false},
   {id:2,page:1,icon:"lyrics",label:"Letras",enabled:root.navigationLyricsEnabled!==false},
   {id:4,page:3,icon:"waves",label:"Waves",enabled:root.navigationWavesEnabled!==false},
   {id:10,page:2,icon:"equalizer",label:"Equalizador",enabled:root.navigationEqualizerEnabled!==false},
   {id:11,page:4,icon:"visualizer",label:"Visualização",enabled:root.navigationVisualizerEnabled!==false},
   {id:5,page:-2,icon:"settings",label:"Preferências",enabled:true}
  ]
  const next=destinations.filter(destination=>destination.enabled)
  navModel=next
  // Incremental ListModel sync: the ListView model is mutated with row-level
  // operations so the view fires item-level add/remove/move transitions
  // instead of treating every toggle as a wholesale model reset.
  for(let i=navListModel.count-1;i>=0;i--){
   const currentId=navListModel.get(i).id
   if(!next.some(destination=>destination.id===currentId))navListModel.remove(i)
  }
  for(let i=0;i<next.length;i++){
   const destination=next[i]
   let position=-1
   for(let j=0;j<navListModel.count;j++){if(navListModel.get(j).id===destination.id){position=j;break}}
   if(position<0)navListModel.insert(i,{id:destination.id,page:destination.page,icon:destination.icon,label:destination.label})
   else if(position!==i)navListModel.move(position,i)
  }
 }
 // View-side model for the navigation ListView, incrementally synced
 // by refreshNavModel(). navModel (var) remains the source of truth
 // for the page-fallback logic, row geometry and tests.
 ListModel {
  id:navListModel
  ListElement {property int id:0;property int page:0;property string icon:"";property string label:""}
 }
 Connections {
  target:shell.player
  function onNavigationPlaylistsEnabledChanged(){shell.requestNavRefresh()}
  function onNavigationLyricsEnabledChanged(){shell.requestNavRefresh()}
  function onNavigationWavesEnabledChanged(){shell.requestNavRefresh()}
  function onNavigationEqualizerEnabledChanged(){shell.requestNavRefresh()}
  function onNavigationVisualizerEnabledChanged(){shell.requestNavRefresh()}
  function onUpdateAvailableChanged(){shell.syncUpdateBellAnnouncement()}
 }
 // Hiding the selected optional destination must not leave a disabled page on
 // screen: fall back to Tracks, which is mandatory and always enabled.
 onNavModelChanged:{
  if(geometryReady&&page>=0&&!navModel.some(destination=>destination.page===page))openPage(0)
 }
 function openPage(value){page=value;mobileExpanded=false}
 function pageTitleKey(){
  if(page===0)return "Músicas"
  if(page===5)return "Artistas"
  if(page===6)return "Playlists"
  if(page===1)return "Letras"
  if(page===3)return "Waves"
  if(page===2)return "Equalizador"
  if(page===4)return "Visualização"
  return ""
 }
 readonly property string currentTitleKey:pageTitleKey()
 function showSection(value){
  if(!split&&mobileExpanded)openPage(value)
  else if(page!==value)openPage(value)
  else if(currentRoute.length>0)clearRoute()
  else if(split)openPage(-1)
  else restorePlayer()
 }
 function restorePlayer(){if(!split&&page>=0)mobileExpanded=true}
 function collapsePlayer(){
  if(split||!fullPlayerVisible)return
  if(page>=0)mobileExpanded=false
  else openPage(0)
 }
 function togglePlayer(){
  if(split){closePanels();return}
  if(!fullPlayerVisible)restorePlayer()
  else collapsePlayer()
 }
 function closeLeft(){if(leftSection>=0){if(split)openPage(-1);else restorePlayer()}}
 function closeRight(){if(rightSection>=0){if(split)openPage(-1);else restorePlayer()}}
 function closePanels(){openPage(-1);upNextOpen=false}
 function toggleUpNext(){upNextOpen=!upNextOpen}
 function finishDrawers(){queueAnimation.complete();pageAnimation.complete();slideAnimation.complete()}
 onPageChanged:if(geometryReady){updatePanels();if(duration>0)pageAnimation.restart()}
 property bool geometryReady:false
 NumberAnimation {id:pageAnimation;target:contentPane;property:"opacity";from:.65;to:1;duration:shell.duration}
 function mount(panel,host,shown){
  if(panel.parent!==host){panel.parent=host;panel.anchors.fill=host}
  panel.visible=shown
 }
 function updatePanels(){
  mount(playbackPanel,playbackHost,true)
  mount(collectionPanel,contentHost,page===0)
  mount(wordsPanel,contentHost,page===1)
  mount(equalizerPanel,contentHost,page===2)
  mount(visualizationPanel,contentHost,page===4)
 }
 Component.onCompleted:{if(split&&page===-1)page=0;geometryReady=true;updatePanels();refreshNavModel();Qt.callLater(function(){navMotionReady=true})}
 OceanBackdrop {id:backgroundOcean;anchors.fill:parent;z:-1;player:shell.player}
 Item {
  id:header;objectName:"modernHeader";width:parent.width;height:54
  Rectangle {anchors.fill:parent;color:shell.player.themeRoles.titleBar}
  MouseArea {anchors.fill:parent;onPressed:shell.player.startSystemMove();onDoubleClicked:shell.player.toggleMaximized()}
  Row {anchors.left:parent.left;anchors.leftMargin:22;anchors.verticalCenter:parent.verticalCenter;spacing:10
   Image {width:24;height:24;source:"qrc:/references/icons-modes/sonar-brand-unified.png";fillMode:Image.PreserveAspectFit}
   Text {text:"SONAR";color:shell.player.accent;font.pixelSize:13;font.bold:true;font.letterSpacing:2;anchors.verticalCenter:parent.verticalCenter}
  }
  Row {id:titleControls;anchors.right:parent.right;anchors.rightMargin:12;anchors.verticalCenter:parent.verticalCenter;spacing:6
   MetalButton {id:bellButton;objectName:"updateBell";symbol:"bell";transformOrigin:Item.Top;opacity:(shell.player.updateAvailable?1:.3)*shell.bellPulseScale;lit:shell.player.updateAvailable&&shell.player.updateNotifications;accent:shell.player.accent;Accessible.name:shell.player.updateAvailable&&shell.player.updateNotifications?shell.player.tr("Atualização disponível"):shell.player.tr("Atualizações");DesktopToolTip.visible:hovered;DesktopToolTip.text:Accessible.name;onClicked:{if(shell.updatePanelOpen){shell.updatePanelOpen=false}else{shell.player.checkForUpdates();if(shell.playbackPanel)shell.playbackPanel.closeTransientOverlays();shell.updatePanelOpen=true}}}
   MetalButton {objectName:"modernPin";text:"⌖";lit:shell.player.pinned;accent:shell.player.accent;Accessible.name:shell.player.tr("Sempre no topo");DesktopToolTip.visible:hovered;DesktopToolTip.text:Accessible.name;onClicked:{shell.player.pinned=!shell.player.pinned;desktop.setAlwaysOnTop(shell.player.pinned)}}
   MetalButton {objectName:"modernMinimize";text:"−";Accessible.name:shell.player.tr("Minimizar");onClicked:shell.player.showMinimized()}
   MetalButton {text:"□";Accessible.name:shell.player.tr("Maximizar ou restaurar");onClicked:shell.player.toggleMaximized()}
   MetalButton {text:"×";Accessible.name:shell.player.tr("Fechar");onClicked:shell.player.close()}
  }
  Rectangle {anchors.bottom:parent.bottom;width:parent.width;height:1;color:shell.line}
  // Update bell (F3): one subtle swing when a newer release is detected,
  // gated by the updateNotifications preference; a soft opacity pulse runs while
  // a check or download is busy. The detection swing itself never repeats.
  SequentialAnimation {
   id:bellSwing
   NumberAnimation {target:bellButton;property:"rotation";from:0;to:16;duration:90;easing.type:Easing.InOutSine}
   NumberAnimation {target:bellButton;property:"rotation";to:-12;duration:110;easing.type:Easing.InOutSine}
   NumberAnimation {target:bellButton;property:"rotation";to:8;duration:100;easing.type:Easing.InOutSine}
   NumberAnimation {target:bellButton;property:"rotation";to:-4;duration:90;easing.type:Easing.InOutSine}
   NumberAnimation {target:bellButton;property:"rotation";to:0;duration:120;easing.type:Easing.InOutSine}
  }
  // Busy feedback: soft opacity pulse while a check or download runs; reduced
  // motion and disabled effects keep the bell static. The pulse scales the
  // bell's base opacity (see bellPulseScale) instead of replacing it.
  SequentialAnimation {
   id:bellBusyPulse;loops:Animation.Infinite
   running:shell.player.updateBusy&&shell.player.effectsEnabled&&!shell.player.reducedMotion
   NumberAnimation {target:shell;property:"bellPulseScale";to:.45;duration:620;easing.type:Easing.InOutSine}
   NumberAnimation {target:shell;property:"bellPulseScale";to:1;duration:620;easing.type:Easing.InOutSine}
   onStopped:shell.bellPulseScale=1
  }
 }
 // F3: compact update information panel anchored directly below the bell.
 // Pure view over the shared UpdateService state exposed on the player root.
 UpdatePanel {
  id:updatePanelInstance
  player:shell.player
  open:shell.updatePanelOpen
  z:10
  x:Math.max(8,Math.min(titleControls.x+bellButton.x+bellButton.width/2-width/2,shell.width-width-8))
  y:header.height+6
 }
 Item {
  id:body;clip:true;anchors.top:header.bottom;anchors.bottom:nav.top;anchors.left:parent.left;anchors.right:parent.right
  Item {id:core;objectName:"modernCore";width:shell.coreWidth;height:parent.height;y:shell.split?0:(1-shell.playerProgress)*height;z:1;visible:shell.split||shell.playerProgress>0;enabled:shell.fullPlayerVisible
   Item {id:playbackHost;objectName:"modernPlaybackHost";width:Math.min(900,parent.width);height:Math.max(0,parent.height-(shell.upNextEnabled?upcoming.height:0));anchors.horizontalCenter:parent.horizontalCenter}
   UpcomingQueue {id:upcoming;objectName:"upcomingQueue";player:shell.player;backdrop:backgroundOcean;visible:shell.upNextEnabled&&shell.fullPlayerVisible;x:16;y:playbackHost.height;width:parent.width-32;height:40+shell.queueExtent;expanded:shell.upNextEnabled&&shell.upNextOpen;onToggleRequested:if(shell.upNextEnabled)shell.toggleUpNext()}
   Repeater {
    model:[0,1]
    delegate:Item {id:neighborCard;required property int modelData;required property int index;readonly property var track:index===0?shell.player.showcasePrevious:shell.player.showcaseNext;objectName:index===0?"showcasePrevious":"showcaseNext"
     readonly property real lane:Math.max(0,(core.width-shell.artworkPanel.width)/2)
     readonly property real gap:(lane-width)/2
     width:Math.max(0,Math.min(shell.artworkPanel.width*.68,130,lane-16));height:width
     x:index===0?gap:core.width-gap-width
     y:shell.artworkPanel.mapToItem(core,0,0).y+(shell.artworkPanel.height-height)/2+0*playbackHost.height
     z:3;opacity:shell.player.neighborOpacity;enabled:opacity>.01;visible:!!track.id&&width>=36
     SquircleClip {anchors.fill:parent;maskingEnabled:true;cornerRadii:[12,12,12,12]
      StableArtwork {anchors.fill:parent;identity:shell.player.identity;identityBounds:shell.player.themeSpec.iconBounds;preferredSource:neighborCard.track.fileUrl&&neighborCard.track.artworkKey?"image://artwork/"+neighborCard.track.artworkKey+"/preview":"";fallbackSource:neighborCard.track.cover||"";settled:true}
     }
     TapHandler {onTapped:shell.player.playTrack(neighborCard.track,false,false)}
    }
   }
  }
  Item {
   id:contentPane;objectName:"modernContentPane";visible:shell.split||(shell.page>=0&&shell.playerProgress<1);enabled:shell.split||!shell.fullPlayerVisible
   x:shell.split?core.width:0;width:parent.width-x;height:parent.height;clip:true
   Rectangle {visible:shell.split;width:1;height:parent.height;color:shell.line}
   Item {
    id:contentHost;opacity:shell.split?1:1-shell.playerProgress;anchors.fill:parent;anchors.margins:16
     anchors.topMargin:56
    anchors.bottomMargin:16+(toolsHost.visible?toolsHost.height:0)+(!shell.split?returnBar.height:0)
    PlaylistDestination {
     objectName:"playlistsDestination";anchors.fill:parent;visible:shell.page===7
     player:shell.player;catalogSource:catalog
     detailId:(shell.pageRoutes[7]||[]).slice(-1)[0]||""
     onPlaylistOpened:function(id){shell.pushRoute(id)}
     onBackRequested:shell.goBack()
    }
    ArtistDestination {
     anchors.fill:parent;visible:shell.page===5
     player:shell.player;catalogSource:catalog;route:shell.pageRoutes[5]||[]
     onOpened:function(id){shell.pushRoute(id)}
     onBackRequested:shell.goBack()
     onCollectionStarted:if(shell.split)shell.openPage(-1);else shell.restorePlayer()
    }
    ExploreDestination {
     anchors.fill:parent;visible:shell.page===6
     player:shell.player;catalogSource:catalog
     detailId:(shell.pageRoutes[6]||[])[0]||""
     onOpened:function(id){shell.pushRoute(id)}
     onBackRequested:shell.goBack()
     onPlaybackStarted:if(!shell.split)shell.restorePlayer()
    }
    StatisticsPanel {anchors.fill:parent;visible:shell.page===3;player:shell.player;onCloseRequested:shell.closeLeft()}
   }
    Label {
     objectName:"modernPageTitle";z:6;anchors.left:parent.left;anchors.leftMargin:16;anchors.top:parent.top;anchors.topMargin:14
     text:shell.currentTitleKey===""?"":shell.player.tr(shell.currentTitleKey);visible:text!==""
     font.pixelSize:21;font.bold:true;color:shell.player.accent
    }
   Item {
    id:toolsHost;objectName:"collectionToolsHost";visible:shell.page===0;opacity:contentHost.opacity;height:42
    anchors.left:parent.left;anchors.right:parent.right;anchors.margins:12
    anchors.bottom:returnBar.top
   }
   Item {
    id:returnBar;height:shell.split?0:68
    anchors.bottom:parent.bottom;anchors.left:parent.left;anchors.right:parent.right
    MiniPlayback {
     appearance:shell.player;playback:shell.playback
     x:12;y:4+shell.playerProgress*parent.height
     width:parent.width-24;height:implicitHeight
     visible:!shell.split&&!shell.fullPlayerVisible
     onRestoreRequested:shell.restorePlayer()
    }
   }
  }
 }
 Rectangle {anchors.left:parent.left;anchors.right:parent.right;anchors.bottom:parent.bottom;height:nav.height;z:-.1;color:shell.player.themeRoles.navigation}
 Rectangle {objectName:"modernNavigationDivider";anchors.left:parent.left;anchors.right:parent.right;y:nav.y;height:1;color:shell.line;z:3}
 Item {id:nav;objectName:"modernNavigation";height:62;x:shell.split?core.width:0;width:parent.width-x;anchors.bottom:parent.bottom
  Item {
   id:navRow
   // Center the buttons on the whole window so the bottom bar reads centered when
   // maximized (split view offsets the nav area right of the player panel); narrow
   // split windows fall back to nav-area centering instead of overlapping the player.
   anchors.verticalCenter:parent.verticalCenter;x:(shell.width-width)/2-parent.x<6?(parent.width-width)/2:(shell.width-width)/2-parent.x;width:Math.min(parent.width-12,560);height:parent.height
   readonly property real itemWidth:width/Math.max(1,shell.navModel.length)
   // QQuickItemView relayouts only on model changes; when the row width
   // changes (window resize) the delegate width binding updates without
   // one, leaving stale x positions. forceLayout() repositions them.
   onWidthChanged:navList.forceLayout()
    ListView {id:navList
    anchors.fill:parent
    orientation:Qt.Horizontal
    spacing:0
    interactive:false
    clip:true
    boundsBehavior:Flickable.StopAtBounds
    model:navListModel
    delegate:Item {
     width:navRow.itemWidth
     height:navRow.height
     MetalButton {
      id:navButton
      anchors.horizontalCenter:parent.horizontalCenter
      y:shell.player.navLabelsHidden?(parent.height-implicitHeight)/2:8
      objectName:"modernNav"+model.id
      implicitWidth:36;implicitHeight:32;symbol:model.icon;accent:shell.player.accent
      symbolMotionEnabled:shell.player.navigationIconMotion&&!shell.player.reducedMotion;clickFeedbackAllowed:!shell.player.reducedMotion
      lit:shell.page===model.page&&(shell.split||!shell.fullPlayerVisible)
      Accessible.name:shell.player.tr(model.label)
      DesktopToolTip.visible:hovered;DesktopToolTip.text:Accessible.name
      onClicked:{if(model.page===-2)shell.player.openModernPreferences();else shell.showSection(model.page)}
     }
     Label {
      anchors.top:navButton.bottom
      anchors.horizontalCenter:parent.horizontalCenter
      width:parent.width
      horizontalAlignment:Text.AlignHCenter
      text:shell.player.tr(model.label==="Preferências"?"Ajustes":model.label)
      visible:!shell.player.navLabelsHidden;elide:Text.ElideRight;font.pixelSize:10;color:shell.player.secondaryText
      TapHandler {onTapped:navButton.clicked()}
     }
    }
    add:Transition {
     ParallelAnimation {
      NumberAnimation {property:"opacity";from:0;to:1;duration:shell.navMotion?240:0;easing.type:Easing.OutCubic}
      NumberAnimation {property:"scale";from:.78;to:1;duration:shell.navMotion?280:0;easing.type:Easing.OutQuint}
     }
    }
    remove:Transition {
     ParallelAnimation {
      NumberAnimation {property:"opacity";to:0;duration:shell.navMotion?170:0;easing.type:Easing.InOutCubic}
      NumberAnimation {property:"scale";to:.78;duration:shell.navMotion?170:0;easing.type:Easing.InOutCubic}
     }
    }
    // Repositioning: Qt 6.12 splits displacement transitions by cause -
    // addDisplaced/removeDisplaced fire for items shifted by insertions or
    // removals, moveDisplaced for shifts caused by moves; move covers the
    // reordered items themselves. Insertions use a spring-like OutBack.
    addDisplaced:Transition {
     NumberAnimation {properties:"x";duration:shell.navMotion?240:0;easing.type:Easing.OutBack}
    }
    removeDisplaced:Transition {
     NumberAnimation {properties:"x";duration:shell.navMotion?240:0;easing.type:Easing.OutCubic}
    }
    moveDisplaced:Transition {
     NumberAnimation {properties:"x";duration:shell.navMotion?240:0;easing.type:Easing.OutBack}
    }
    move:Transition {
     NumberAnimation {properties:"x";duration:shell.navMotion?240:0;easing.type:Easing.OutCubic}
    }
   }
  }
 }
}