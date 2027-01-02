import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Sonar 1.0
import "ThemeColors.js" as ThemeColors
import "ThemeCatalog.js" as ThemeCatalog
import "ExpansionDefinitions.js" as Expansion

ApplicationWindow {
 id: win
 function tr(source) { let language = desktop.language; return desktop.text(source) }
 function artistText(value) { return value === "Artista desconhecido" ? tr(value) : value }
 Connections {target:desktop;function onLanguageChanged(){win.saveMessage="";if(!win.current.id)win.current=win.emptyTrack}}
 SettingsBridge { id: settings; service: desktop }

 UpdateService {
  id:updater;objectName:"updateService"
  repository:String(settings.read("updateRepository",updater.defaultRepository))
  automatic:desktop.persistent&&settings.read("automaticUpdates",true)
 }
 Timer {id:updateStartupCheck;interval:5000;repeat:false;running:true;onTriggered:{if(updater.automatic)updater.check()}}
 readonly property color tooltipSurface:skinWindow?"transparent":themeRoles.menu
 readonly property color tooltipInk:primaryText
 readonly property bool updateAvailable:updater.available
 readonly property bool updateBusy:updater.busy
 readonly property bool updateDownloaded:updater.downloaded
 readonly property string updateStatusText:updater.status
 readonly property string updateLatestVersion:updater.latestVersion
 readonly property string updateCurrentVersion:updater.currentVersion
 readonly property string updateNotes:updater.releaseNotes
 readonly property string updateDate:updater.releaseDate
 readonly property real updateSize:updater.updateSize
 readonly property real updateProgress:updater.progress
 function checkForUpdates(){updater.check()}
 function startUpdateDownload(){updater.download()}
 function startUpdateInstall(){updater.install()}
 function formatReleaseDate(value){if(!value)return "";const parsed=new Date(value);return isNaN(parsed.getTime())?String(value):Qt.formatDateTime(parsed,Qt.TextDateShortFormat)}
 function formatUpdateSize(bytes){const value=Number(bytes)||0;return value>0?(value/1048576).toFixed(1)+" MB":""}
 property bool startupHidden:false
 visible: !startupHidden; width: 540; height: 760
 flags: Qt.Window | Qt.FramelessWindowHint | Qt.WindowMinMaxButtonsHint | Qt.WindowCloseButtonHint
 palette.window: base; palette.base: surface; palette.text: primaryText; palette.windowText: primaryText; palette.button: base; palette.buttonText: secondaryText; palette.light: themeSpec.soft; palette.highlight: accent; palette.highlightedText: themeRoles.accentText; palette.mid: themeRoles.divider; palette.toolTipBase: themeRoles.menu; palette.toolTipText: primaryText
 property real logicalMinimumWidth:360
 property real logicalMinimumHeight:640
 property int layoutMode:Math.max(0,Math.min(2,Number(settings.read("layoutMode",0))||0))
 onLayoutModeChanged:if(ready)settings.write("layoutMode",layoutMode)
 property real uiScale: 1
 readonly property real effectiveUiScale:Math.min(uiScale,width/logicalMinimumWidth,height/logicalMinimumHeight)
 property real skinScale:1
 readonly property real presentationScale:skinWindow?skinScale:uiScale
 readonly property var scaleChoices:Array.from({length:13},(_,i)=>100+i*25)
 readonly property var skinNames:[win.tr("Sonar (padrão)"),"QMP Classic","WMP Headspace","WMP Miniplayer","WMP Goo","WMP Polygon","WMP Roundlet","WMP Toothy","WMP Rad","WMP Age of Kings","WMP Claw","WMP Bluegrid","WMP Classic","WMP Grinch","WMP Jaws","WMP Thomas","WMP Radio","WMP YIL!OMA2K","WMP Plus! Aquarium","WMP Plus! da Vinci","WMP Plus! Nature","WMP Plus! Space","WMP Gnome","WMP NPR","WMP Optik","WMP Rusty","WMP Josie","WMP Gorillaz","WMP Robbie","WMP Zengarden"].concat(Expansion.names)
 readonly property var themeChoices:ThemeCatalog.choices()
 readonly property var themeIds:themeChoices.map(t=>t.id)
 readonly property var themeNames:themeChoices.map(t=>win.tr(t.name))
 readonly property var themeSpec:ThemeCatalog.at(theme)
 readonly property bool lite:themeSpec.lite===true
 readonly property bool effectsEnabled:!lite&&!reducedMotion
 readonly property bool fullSquircle:!skinWindow
 Binding {target:desktop;property:"fullSquircle";value:win.fullSquircle}
 readonly property bool roundedWindow:!skinWindow
 property real modeOpacity:1
 NumberAnimation {id:modeFade;target:win;property:"modeOpacity";from:0.25;to:1;duration:!win.effectsEnabled?0:220}
 function cueModeTransition(){modeFade.restart()}
 // Panel transition keeps the playback surface opaque and stationary.
 onGameModeChanged:cueModeTransition()
 function openGamePreferences(){if(gameMode)exitGameMode();preferences.section=0;preferences.open()}
 property bool gameMode:false
 property int gameCorner:Math.max(0,Math.min(3,Number(settings.read("gameCorner",3))))
 property int gameOpenAction:Math.max(0,Math.min(1,Number(settings.read("gameOpenAction",0))))
 property int gameInfoMode:Math.max(0,Math.min(2,Number(settings.read("gameInfoMode",0))))
 property int gameInfoBackground:Math.max(0,Math.min(2,Number(settings.read("gameInfoBackground",0))))
 property bool gameThreeLines:settings.read("gameThreeLines",true)
 property bool gameExpanded:false
 property real gameReveal:gameExpanded?1:0
 Behavior on gameReveal {NumberAnimation {duration:!win.effectsEnabled?0:220;easing.type:Easing.InOutCubic}}
 onGameRevealChanged:modernMaskTimer.restart()
 readonly property int gameWindowHeight:268
 readonly property rect gameInfoRect:Qt.rect(gameCorner===1||gameCorner===2?12:52,gameCorner>=2?gameWindowHeight-40-188:52,376,176)
 onGameOpenActionChanged:if(ready)settings.write("gameOpenAction",gameOpenAction)
 onGameInfoBackgroundChanged:if(ready)settings.write("gameInfoBackground",gameInfoBackground)
 onGameThreeLinesChanged:if(ready)settings.write("gameThreeLines",gameThreeLines)
 onGameInfoModeChanged:{if(ready)settings.write("gameInfoMode",gameInfoMode);if(gameMode)modernMaskTimer.restart()}
 readonly property real gameThickness:40
 readonly property var gameCornerNames:[win.tr("Superior esquerdo"),win.tr("Superior direito"),win.tr("Inferior direito"),win.tr("Inferior esquerdo")]
 property rect gameRestoreGeometry:Qt.rect(0,0,1320,800)
 property bool gameWasFullscreen:false
 property bool gameWasMaximized:false
 property bool pinnedBeforeGame:false
 onGameCornerChanged:{if(ready)settings.write("gameCorner",gameCorner);if(gameMode){positionGameAtCorner();modernMaskTimer.restart()}}
 function positionGameAtCorner(){
  if(!gameMode)return
  const area=desktop.screenGeometry(win),right=gameCorner===1||gameCorner===2,bottom=gameCorner===2||gameCorner===3
  x=right?area.x+area.width-width:area.x;y=bottom?area.y+area.height-height:area.y
 }
 function enterGameMode(){
  if(gameMode)return
  modernShell.finishDrawers()
  gameRestoreGeometry=Qt.rect(x,y,compact?modernDesktopSize.width:width,compact?modernDesktopSize.height:height)
  if(compact){const area=desktop.availableGeometry(win),rw=Math.min(area.width,modernDesktopSize.width),rh=Math.min(area.height,modernDesktopSize.height);const pos=desktop.boundedWindowPosition(Qt.rect(x,y,rw,rh),area);gameRestoreGeometry=Qt.rect(pos.x,pos.y,rw,rh)}
  gameWasFullscreen=visibility===Window.FullScreen;gameWasMaximized=visibility===Window.Maximized;pinnedBeforeGame=pinned
  if(visibility===Window.Maximized||visibility===Window.FullScreen)showNormal()
  compact=false;immersive=false;activeSkin=0;gameExpanded=false;gameMode=true;width=440;height=gameWindowHeight
  pinned=true;desktop.setAlwaysOnTop(true)
  Qt.callLater(function(){positionGameAtCorner();updateModernMask()})
 }
 function exitGameMode(){
  if(!gameMode)return
  gameMode=false;updateModernMask();pinned=pinnedBeforeGame;desktop.setAlwaysOnTop(pinned)
  width=Math.max(minimumWidth,gameRestoreGeometry.width);height=Math.max(minimumHeight,gameRestoreGeometry.height)
  x=gameRestoreGeometry.x;y=gameRestoreGeometry.y
  if(gameWasFullscreen)showFullScreen();else if(gameWasMaximized)showMaximized()
 }
 function updateModernMask(){desktop.setSnapEnabled(win,!gameMode);if(gameMode){desktop.setGameWindowMask(win,gameCorner,gameThickness,gameReveal>0.01,gameInfoMode>0?gameInfoRect:Qt.rect(0,0,0,0));return}if(!skinWindow)desktop.setRoundedWindowMask(win,!desktop.smoothCornersAvailable&&roundedWindow&&visibility!==Window.Maximized&&visibility!==Window.FullScreen?28*uiScale:0)}
 Timer {id:modernMaskTimer;interval:0;onTriggered:win.updateModernMask()}
 // Window geometry persistence: remember the last modern-mode placement
 // (position, size, maximized/fullscreen state) across launches through the
 // settings INI (same seam as every other preference; desktop.persistent
 // keeps non-persistent test/demo services write-free). Game, skin, compact
 // and immersive presentations are excluded, mirroring rememberModernGeometry.
 Timer {id:geometrySaveTimer;interval:250;repeat:false;onTriggered:win.persistWindowGeometry()}
 property rect lastNormalWindowGeometry:Qt.rect(0,0,540,760)
 property int pendingRestoreWindowState:0
 property bool hadSavedWindowGeometry:false
 property bool windowPlacementVerified:false
 function persistWindowGeometry(){
  if(!desktop.persistent||gameMode||skinWindow||compact||immersive)return
  const state=visibility
  if(state===Window.Windowed||state===Window.AutomaticVisibility)lastNormalWindowGeometry=Qt.rect(x,y,width,height)
  else if(state!==Window.Maximized&&state!==Window.FullScreen)return
  settings.write("windowGeometry",lastNormalWindowGeometry.x+","+lastNormalWindowGeometry.y+","+lastNormalWindowGeometry.width+","+lastNormalWindowGeometry.height+","+(state===Window.Maximized?1:state===Window.FullScreen?2:0))
 }
 function restoreWindowGeometry(){
  const parts=String(settings.read("windowGeometry","")).split(",")
  if(parts.length!==5)return
  const sx=Number(parts[0]),sy=Number(parts[1]),sw=Number(parts[2]),sh=Number(parts[3])
  const state=Math.max(0,Math.min(2,Math.round(Number(parts[4])||0)))
  if(!isFinite(sx)||!isFinite(sy)||!isFinite(sw)||!isFinite(sh)||sw<1||sh<1)return
  const area=desktop.availableGeometry(win)
  if(area.width>0&&area.height>0){width=Math.max(minimumWidth,Math.min(area.width,sw));height=Math.max(minimumHeight,Math.min(area.height,sh))}
  x=sx;y=sy
  hadSavedWindowGeometry=true
  lastNormalWindowGeometry=Qt.rect(sx,sy,width,height)
  if(state>0)pendingRestoreWindowState=state
 }
 function applyPendingRestoreWindowState(){
  if(!pendingRestoreWindowState)return
  const state=pendingRestoreWindowState;pendingRestoreWindowState=0
  if(state===1)showMaximized();else if(state===2)showFullScreen()
 }
 // Placement verification runs once after the first show: with no saved
 // placement at all (first run after the persistence update) the window
 // opens centered; with a saved placement that no longer lies on the screen
 // the window landed on (monitor removed or arrangement changed) it is
 // re-centered there too — both via the same bounded-position helper used
 // elsewhere in this file.
 function verifyWindowPlacement(){
  if(windowPlacementVerified||!visible)return
  windowPlacementVerified=true
  const area=desktop.screenGeometry(win)
  if(!(area.width>0&&area.height>0))return
  if(hadSavedWindowGeometry&&x>=area.x&&x<area.x+area.width&&y>=area.y&&y<area.y+area.height)return
  const av=desktop.availableGeometry(win)
  if(!(av.width>0&&av.height>0))return
  const pos=desktop.boundedWindowPosition(Qt.rect(av.x+Math.max(0,(av.width-width)/2),av.y+Math.max(0,(av.height-height)/2),width,height),av)
  x=pos.x;y=pos.y
 }
 onWidthChanged:{modernMaskTimer.restart();geometrySaveTimer.restart()}
 onHeightChanged:{modernMaskTimer.restart();geometrySaveTimer.restart()}
 onUiScaleChanged:modernMaskTimer.restart()
 onXChanged:geometrySaveTimer.restart()
 onYChanged:geometrySaveTimer.restart()
 function setSkinScale(percent){skinScale=Math.max(100,Math.min(400,Math.round(percent/25)*25))/100;if(ready)settings.write("skinScale",Math.round(skinScale*100));if(skinWindow)fitSkinWindow()}
 maximumWidth:gameMode?440:skinWindow?Math.round(classicSkin.definition.window.width*skinScale):16777215
 maximumHeight:gameMode?gameWindowHeight:skinWindow?Math.round(classicSkin.definition.window.height*skinScale):16777215
 onVisibilityChanged:{const state=win.visibility;if(state===Window.Windowed||state===Window.AutomaticVisibility)win.lastNormalWindowGeometry=Qt.rect(win.x,win.y,win.width,win.height);if(gameMode&&(state===Window.Maximized||state===Window.FullScreen)){showNormal();Qt.callLater(positionGameAtCorner)}geometrySaveTimer.restart();if(win.visible)Qt.callLater(function(){win.applyPendingRestoreWindowState();win.verifyWindowPlacement()});modernMaskTimer.restart()}
 onClosing:{persistWindowGeometry()}
 minimumWidth:gameMode?440:skinWindow?Math.round(classicSkin.definition.window.width*skinScale):Math.round(Math.min(logicalMinimumWidth,desktop.availableGeometry(win).width))
 minimumHeight:gameMode?gameWindowHeight:skinWindow?Math.round(classicSkin.definition.window.height*skinScale):Math.round(Math.min(logicalMinimumHeight,desktop.availableGeometry(win).height))
 title: demoMode ? win.tr("Sonar — demonstração") : "Sonar"; color: roundedWindow?"transparent":base
 property bool demoMode: catalog.demo
 property var emptyTrack: ({id:"",title:win.tr("Adicione suas músicas"),artist:"",album:"",seconds:0,year:0})
 property alias trackDuration:playbackControls.trackDuration
 // The modern Sonar interface is always the startup presentation.
 property int activeSkin: 0
 SkinBridge {id:skinBridge;host:win}
 property alias skinApi:skinBridge
 property bool skinWindow:activeSkin!==0&&!immersive&&!compact
 onSkinWindowChanged:if(!skinWindow)modernMaskTimer.restart()
 property rect modernGeometry:Qt.rect(0,0,1120,610)
 property bool changingSkin:false
 function rememberModernGeometry(){
  if(!skinWindow&&!compact&&!immersive){modernGeometry=Qt.rect(x,y,width,height);savedSize=Qt.size(width/uiScale,height/uiScale)}
 }
 function fitSkinWindow(){
  if(!skinWindow)return
  let area=desktop.availableGeometry(win)
  width=Math.round(classicSkin.definition.window.width*skinScale);height=Math.round(classicSkin.definition.window.height*skinScale)
  let point=desktop.boundedWindowPosition(Qt.rect(x,y,width,height),area);x=point.x;y=point.y
  Qt.callLater(classicSkin.updateMask)
 }
 function selectSkin(index){
  if(index<0||index>=skinNames.length||Math.floor(index)!==index)return
  preferences.close()
  if(index!==0&&activeSkin===0)rememberModernGeometry()
  let wasSkin=skinWindow
  changingSkin=true;activeSkin=index;setMode(0)
  if(index===0&&wasSkin){
   let area=desktop.availableGeometry(win);width=Math.max(minimumWidth,Math.min(area.width,modernGeometry.width));height=Math.max(minimumHeight,Math.min(area.height,modernGeometry.height))
   let point=desktop.boundedWindowPosition(Qt.rect(modernGeometry.x,modernGeometry.y,width,height),area);x=point.x;y=point.y
  }
  changingSkin=false;win.contentItem.forceActiveFocus()
 }
 function openSkinSettings(){preferences.section=1;preferences.open()}
 function openSkinPanel(panel){
  selectSkin(0);let area=desktop.availableGeometry(win)
  if(panel==="lyrics")lyricsOpen=true
  if(panel==="eq")eqOpen=true
  fitScaleInArea(uiScale*100,area)
 }
 property int theme: 0
 property var customTheme: ({enabled:false,accent:"#c6d85b",base:"#292c29",surface:"#131716"})
 property bool goldTheme:theme===4&&!customTheme.enabled
 function applyCustomTheme(accent,base,surface){
  let result=ThemeColors.validate(accent,base,surface);if(!result.valid)return false
  customTheme={enabled:true,accent:result.accent,base:result.base,surface:result.surface};return true
 }
 function enableCustomTheme(enabled){customTheme={enabled:enabled,accent:customTheme.accent,base:customTheme.base,surface:customTheme.surface}}
 onCustomThemeChanged:if(ready)settings.write("customTheme",customTheme)
 property int railMode:1 // auto, always visible, hidden
 property bool railHover:false
 onRailModeChanged:if(ready)settings.write("railMode",railMode)
 property int backgroundEffect:Math.max(0,Math.min(3,Number(settings.read("backgroundEffect",3))))
 onBackgroundEffectChanged:if(ready)settings.write("backgroundEffect",backgroundEffect)
 property bool backgroundMotion:settings.read("backgroundMotion",true)
 onBackgroundMotionChanged:if(ready)settings.write("backgroundMotion",backgroundMotion)
 property bool navigationIconMotion:settings.read("navigationIconMotion",true)
 onNavigationIconMotionChanged:if(ready)settings.write("navigationIconMotion",navigationIconMotion)
 property bool navLabelsHidden:settings.read("navLabelsHidden",false)
 onNavLabelsHiddenChanged:if(ready)settings.write("navLabelsHidden",navLabelsHidden)
 property bool reducedMotion:false
 onReducedMotionChanged:if(ready)settings.write("reducedMotion",reducedMotion)
 property int moduleAnimationMs:Math.max(0,Math.min(2500,Number(settings.read("moduleAnimationMs",400))||0))
 onModuleAnimationMsChanged:if(ready)settings.write("moduleAnimationMs",moduleAnimationMs)
 property bool developerMode:false
 property real collectionGlassOpacity:Math.max(0,Math.min(1,Number(settings.read("collectionGlassOpacity",.42))))
 property real collectionGlassSaturation:Math.max(0,Math.min(1,Number(settings.read("collectionGlassSaturation",1))))
 onCollectionGlassOpacityChanged:if(ready)settings.write("collectionGlassOpacity",collectionGlassOpacity)
 onCollectionGlassSaturationChanged:if(ready)settings.write("collectionGlassSaturation",collectionGlassSaturation)
 property real neighborOpacity:Math.max(0,Math.min(1,Number(settings.read("neighborOpacity",.35))))
 onNeighborOpacityChanged:if(ready)settings.write("neighborOpacity",neighborOpacity)
 readonly property int upcomingCount:10
 property int nowPlayingDurationMs:Math.max(800,Math.min(20000,Number(settings.read("nowPlayingDurationMs",3600))||3600))
 onNowPlayingDurationMsChanged:if(ready)settings.write("nowPlayingDurationMs",nowPlayingDurationMs)
 property int nowPlayingPosition:Math.max(0,Math.min(5,Number(settings.read("nowPlayingPosition",0))||0))
 property int nowPlayingEffect:Math.max(0,Math.min(6,Number(settings.read("nowPlayingEffect",0))||0))
 property int nowPlayingBottomOffset:Math.max(0,Math.min(240,Number(settings.read("nowPlayingBottomOffset",24))||0))
 onNowPlayingEffectChanged:if(ready)settings.write("nowPlayingEffect",nowPlayingEffect)
 onNowPlayingBottomOffsetChanged:if(ready)settings.write("nowPlayingBottomOffset",nowPlayingBottomOffset)
 onNowPlayingPositionChanged:if(ready)settings.write("nowPlayingPosition",nowPlayingPosition)
 property bool nowPlayingNotifications:settings.read("nowPlayingNotifications",true)
 onNowPlayingNotificationsChanged:if(ready)settings.write("nowPlayingNotifications",nowPlayingNotifications)
 property bool updateNotifications:settings.read("updateNotifications",true)
 onUpdateNotificationsChanged:if(ready)settings.write("updateNotifications",updateNotifications)
 property bool discordRichPresenceEnabled:settings.read("discordRichPresenceEnabled",false)
 onDiscordRichPresenceEnabledChanged:{if(ready)settings.write("discordRichPresenceEnabled",discordRichPresenceEnabled);if(typeof discordPresence!=="undefined")discordPresence.enabled=discordRichPresenceEnabled}
 function syncDiscordPresence(){
  if(typeof discordPresence==="undefined")return
  const active=!demoMode&&!!current.id&&!!String(audioEngine.source)&&String(audioEngine.source)===String(current.fileUrl)
  // Phase 3E: album + position/duration feed the Discord activity timestamps
  // (the paused state omits them so the client-side timer does not advance).
  discordPresence.update(String(current.title||""),String(current.artist||""),playing,active,String(current.album||""),Number(audioEngine.position)||0,Number(audioEngine.duration)||0)
 }
 function discordPresenceStatus(){
  if(!discordRichPresenceEnabled)return tr("Desativado")
  if(typeof discordPresence==="undefined")return tr("Indisponível")
  if(discordPresence.status==="connected")return tr("Envio aceito pelo SDK do Discord")
  if(discordPresence.status==="sending")return tr("Enviando atividade ao Discord")
  if(discordPresence.status==="error")return tr("Discord recusou a atividade")+": "+discordPresence.errorMessage
  return tr("Aguardando o Discord")
 }
 property string pendingNotificationId:""
 function maybeNotifyNowPlaying(){
  if(!audioEngine.playing||audioEngine.loading||!pendingNotificationId||pendingNotificationId!==current.id||String(audioEngine.source)!==String(current.fileUrl))return
  pendingNotificationId=""
  if(nowPlayingNotifications&&!demoMode&&desktop.persistent){let seconds=audioEngine.duration||Number(current.seconds)||0;nowPlayingToast.present(artistText(current.artist||"Artista desconhecido"),current.title,seconds>0?playlistTime(seconds):"--:--")}
 }
 property bool smoothTransitions:settings.read("smoothTransitions",false)
 property int transitionMs:Math.max(50,Math.min(3000,Number(settings.read("transitionMs",400))||400))
 onSmoothTransitionsChanged:if(ready)settings.write("smoothTransitions",smoothTransitions)
 onTransitionMsChanged:if(ready)settings.write("transitionMs",transitionMs)
 Binding {target:audioEngine;property:"transitionSeconds";value:win.smoothTransitions?win.transitionMs/1000:0}
 property bool closeToTray: false
 property bool pinned: false
 property string saveMessage: ""
 property real soundVolume: 70
 property real previousVolume: 70
 property bool ready: false
 property var eqValues: [0,0,0,0,0,0,0,0,0,0]
 property bool eqEnabled:true
 property real preamp: 0
 onEqValuesChanged:syncEqualizer()
 onPreampChanged:syncEqualizer()
 onEqEnabledChanged:syncEqualizer()
 function syncEqualizer(){
  audioEngine.configureEqualizer(eqValues,preamp,eqEnabled)
  if(ready){settings.write("eqValues",eqValues);settings.write("eqPreamp",preamp);settings.write("eqEnabled",eqEnabled)}
 }
 property string dragId: ""
 property real dragY: 0
 property int dropIndex: -1
 property var eqPresetDefinitions:[[0,0,0,0,0,0,0,0,0,0],[5,4,2,-1,-2,1,3,4,3,2],[-4,-3,-1,2,4,3,1,-1,-2,-3],[6,5,3,1,0,-1,-1,0,0,0],[0,0,0,0,0,2,3,4,4,3],[4,3,0,-2,-1,2,3,4,3,2]]
 function matchedEqualizerPreset(){
  for(let i=0;i<eqPresetDefinitions.length;i++){
   let candidate=eqPresetDefinitions[i]
   if(candidate.every((value,index)=>Math.abs(value-eqValues[index])<0.01)&&Math.abs(preamp+Math.max(0,...candidate))<0.01)return i
  }
  return -1
 }
 function applyPreset(index) {
  let presets=eqPresetDefinitions
  eqValues=presets[index]||presets[0];preamp=-Math.max(0,...eqValues)
 }
 function resetEqualizer(){preset.currentIndex=0;applyPreset(0)}
 function cycleEqualizerPreset(step){
  let current=matchedEqualizerPreset()
  let next=current<0?0:(current+step+eqPresetDefinitions.length)%eqPresetDefinitions.length
  preset.currentIndex=next;applyPreset(next)
 }
 function scaleLimit(area) {
  return Math.max(100,Math.min(400,Math.floor(Math.min(area.width/logicalMinimumWidth,(area.height-40)/logicalMinimumHeight)*4)*25))
 }
 property int maximumScalePercent: {
  let area=desktop.availableGeometry(win)
  // Attached-screen metrics keep this binding current when the window changes monitor.
  return scaleLimit(Qt.rect(Screen.virtualX,Screen.virtualY,Math.min(Screen.width,area.width),Math.min(Screen.height,area.height)))
 }
 function fitScale(percent) {
  fitScaleInArea(percent,desktop.availableGeometry(win))
 }
 function fitScaleInArea(percent,area) {
  if(ready)modernShell.finishDrawers()
  if(area.width<=0||area.height<=40)return
  let requested=Math.max(100,Math.min(scaleLimit(area),Math.round(percent/25)*25))/100
  // Capture geometry before changing minimum sizes: the window manager may resize immediately.
  let logicalWidth=width/uiScale;let logicalHeight=height/uiScale
  uiScale=requested
  if(skinWindow){if(ready)settings.write("scale",Math.round(uiScale*100));fitSkinWindow();return}
  width=Math.min(area.width,Math.max(minimumWidth,logicalWidth*uiScale))
  height=Math.min(area.height-40,Math.max(minimumHeight,logicalHeight*uiScale))
  let position=desktop.boundedWindowPosition(Qt.rect(x,y,width,height),area)
  x=position.x;y=position.y
  if(ready)settings.write("scale",Math.round(uiScale*100))
 }
 function restoreFactory() {
  activeSkin=0;desktop.reset();developerMode=false;collectionGlassOpacity=.42;collectionGlassSaturation=1;moduleAnimationMs=400;neighborOpacity=.35;nowPlayingDurationMs=3600;nowPlayingPosition=0;nowPlayingEffect=0;nowPlayingBottomOffset=24;nowPlayingNotifications=true;updateNotifications=true;discordRichPresenceEnabled=false;backgroundMotion=true;backgroundEffect=3;smoothTransitions=false;transitionMs=400;navigationIconMotion=true;navLabelsHidden=false;reducedMotion=false;railMode=1;theme=0;closeToTray=false;soundVolume=70;previousVolume=70
  playing=false;position=0;naturalQueue=[];playbackHistory=[];historyCursor=-1;tab=0;selectedId="";selectedIds=[];selectionAnchor="";sortColumn=5;ascending=true;search.text="";pinned=false;desktop.setAlwaysOnTop(false)
  visualLyricsMode=1;visualLyricsPosition=7;visualLyricsPositionUserSet=false;visualLyricsOpacity=0.9;compact=false;immersive=false;eqOpen=false;lyricsOpen=false;lyricsWidth=340;visualQuality=50;visualizationMode=1;visualPreset=0;autoVisualPreset=true;visualInterval=20;shuffle=false;repeatMode=0;navigationPlaylistsEnabled=true;navigationLyricsEnabled=true;navigationWavesEnabled=true;navigationEqualizerEnabled=true;navigationVisualizerEnabled=true
  customTheme={enabled:false,accent:"#c6d85b",base:"#292c29",surface:"#131716"};visualPresetPath="";eqEnabled=true;preset.currentIndex=0;applyPreset(0);audioEngine.clear();catalog.reset();let restoredTracks=catalog.tracks;current=restoredTracks[5]||restoredTracks[0]||emptyTrack
  layoutMode=0;fitScale(100);modernShell.closePanels();width=540;height=760;savedSize=Qt.size(540,760)
 }
 Component.onCompleted: {
  if(!settings.read("movingWaterIntroduced",false)){if(backgroundEffect===2)backgroundEffect=3;settings.write("movingWaterIntroduced",true)}
  setSkinScale(Number(settings.read("skinScale",100)))
  current=demoMode?(win.allTracks[5]||win.allTracks[0]||emptyTrack):(catalog.playbackNeighbor("",1,false).track||emptyTrack)
  sortColumn=Math.max(0,Math.min(6,Number(settings.read("sortColumn",5))));ascending=settings.read("ascending",true)
  let savedTheme=Number(settings.read("theme",0)),migratedTheme=ThemeCatalog.migrate(savedTheme);theme=themeIds.includes(migratedTheme)?migratedTheme:0;if(savedTheme!==theme)settings.write("theme",theme)
  let savedColors=settings.read("customTheme",{})||{};let checkedColors=ThemeColors.validate(savedColors.accent,savedColors.base,savedColors.surface)
  if(checkedColors.valid)customTheme={enabled:savedColors.enabled===true,accent:checkedColors.accent,base:checkedColors.base,surface:checkedColors.surface}
  railMode=Math.max(0,Math.min(2,Number(settings.read("railMode",1))))
  reducedMotion=settings.read("reducedMotion",false)
  closeToTray=settings.read("closeToTray",false)
  soundVolume=Math.max(0,Math.min(100,Number(settings.read("volume",70))))
  visualizationMode=Math.max(0,Math.min(1,Number(settings.read("visualizationMode",1))));visualPreset=Math.max(0,Number(settings.read("visualPreset",0)));autoVisualPreset=settings.read("autoVisualPreset",true)
  visualPresetPath=String(settings.read("visualPresetPath",""))
  visualInterval=Math.max(10,Math.min(60,Number(settings.read("visualInterval",20))||20))
  visualQuality=Math.max(25,Math.min(100,Math.round((Number(settings.read("visualQuality",50))||50)/25)*25))
  let legacyLyricsEnabled=settings.read("visualLyricsEnabled",false),legacyLyricsCompact=settings.read("visualLyricsCompact",true)
  visualLyricsMode=Math.max(0,Math.min(2,Number(settings.read("visualLyricsMode",legacyLyricsEnabled?(legacyLyricsCompact?1:2):1))))
  visualLyricsPosition=Math.max(0,Math.min(8,Number(settings.read("visualLyricsPosition",visualLyricsMode===2?3:7))))
  visualLyricsPositionUserSet=settings.read("visualLyricsPositionUserSet",false)
  visualLyricsOpacity=Math.max(0.15,Math.min(1,Number(settings.read("visualLyricsOpacity",0.9))))
  lyricsWidth=Math.max(260,Math.min(800,Number(settings.read("lyricsWidth",340))||340))
  navigationPlaylistsEnabled=settings.read("navigationPlaylistsEnabled",true);navigationLyricsEnabled=settings.read("navigationLyricsEnabled",true)
  navigationWavesEnabled=settings.read("navigationWavesEnabled",true);navigationEqualizerEnabled=settings.read("navigationEqualizerEnabled",true)
  navigationVisualizerEnabled=settings.read("navigationVisualizerEnabled",true)
  scheduleRows()
  let savedEq=settings.read("eqValues",[0,0,0,0,0,0,0,0,0,0]);if(savedEq&&savedEq.length===10)eqValues=Array.from(savedEq,v=>Math.max(-12,Math.min(12,Number(v)||0)))
  preamp=Math.max(-12,Math.min(12,Number(settings.read("eqPreamp",0))||0));eqEnabled=settings.read("eqEnabled",true);syncEqualizer()
  fitScale(Number(settings.read("scale",100)));restoreWindowGeometry();audioEngine.volume=soundVolume/100;queueSortColumn=Math.max(0,Math.min(6,Number(settings.read("queueSortColumn",sortColumn))));queueAscending=settings.read("queueAscending",ascending);sortColumn=queueSortColumn;ascending=queueAscending;ready=true;restorePlaybackSession();if(typeof discordPresence!=="undefined"){discordPresence.enabled=discordRichPresenceEnabled;syncDiscordPresence()}
 }
 onThemeChanged:{if(ready)settings.write("theme",theme);modernMaskTimer.restart()}
 onIdentityChanged:if(ready)desktop.updateIcon(identity)
 onCloseToTrayChanged:{if(closeToTray)desktop.ensureTrayIcon();if(ready)settings.write("closeToTray",closeToTray)}
 onSoundVolumeChanged:{audioEngine.volume=soundVolume/100;if(ready)settings.write("volume",soundVolume)}
 property color accent:customTheme.enabled&&!lite?customTheme.accent:themeSpec.accent
 property color base:customTheme.enabled&&!lite?customTheme.base:themeSpec.base
 property color surface:customTheme.enabled&&!lite?customTheme.surface:(themeSpec.surface||themeSpec.base)
 readonly property color primaryText:themeSpec.text
 readonly property color secondaryText:themeSpec.muted
 readonly property var themeRoles:ThemeColors.roles(themeSpec,accent,surface,primaryText,secondaryText,customTheme.enabled)
 property string identity:"icons-modes/"+themeSpec.icon
 property bool volumeExpanded:false
 property size modernDesktopSize:Qt.size(1320,800)
 readonly property bool compactShowcase:!gameMode&&modernShell.coreWidth>=850&&height/effectiveUiScale>=720
 property var showcasePrevious:adjacentTrack(-1)
 property var showcaseNext:adjacentTrack(1)
 property int adjacentRevision:0
 function adjacentTrack(delta){
  if(gameMode||!catalog.playlistCount)return ({})
  const revision=adjacentRevision // Artwork and missing-file changes need a refresh even if the order is unchanged.
  return catalog.playbackNeighbor(current.id,delta,repeatMode===2).track||({})
 }

 // Retained for legacy skin adapters; modern presentation uses independent drawers.
 property bool compact: false
 property bool immersive: false
 readonly property bool modernVisualization:!gameMode&&!skinWindow&&modernShell.page===4&&(modernShell.split||!modernShell.fullPlayerVisible)
 property int visualizationMode:1
 property int visualInterval:20
 onVisualIntervalChanged:{if(visualInterval<10||visualInterval>60){visualInterval=Math.max(10,Math.min(60,visualInterval));return}if(ready)settings.write("visualInterval",visualInterval)}
 property int visualQuality:50
 onVisualQualityChanged:if(ready)settings.write("visualQuality",visualQuality)
 property int visualPreset:0
 property string visualPresetPath:""
 property var skinVisualizationSlot:null
 readonly property var skinVisualizationView:visualizationLoader.item
 property int pendingSkinPresetStep:0
 readonly property var activeVisualizationView:(immersive||modernVisualization||skinWindow&&skinVisualizationSlot)?visualizationLoader.item:null
 function registerSkinSlot(slot){
  skinVisualizationSlot=slot;restoreVisualPreset(visualizationLoader.item);applyPendingSkinPreset()
 }
 function applyPendingSkinPreset(){let view=visualizationLoader.item;if(pendingSkinPresetStep&&skinWindow&&skinVisualizationSlot&&view&&view.presetNames.length){let step=pendingSkinPresetStep;pendingSkinPresetStep=0;cycleSkinVisual(step)}}
 function cycleSkinVisual(direction){
  if(!skinWindow)return false
  visualizationMode=1
  let view=skinVisualizationView
  if(!view||!view.presetNames.length){pendingSkinPresetStep=direction;return true}
  visualPreset=(visualPreset+direction+view.presetNames.length)%view.presetNames.length
  return true
 }
 function restoreVisualPreset(candidate){
  let view=candidate||activeVisualizationView;if(!view||!view.presetNames.length)return
  if(view.presetNames.length)visualPresetNamesCache=view.presetNames
  let index=view.presetIndexForPath(visualPresetPath)
  visualPreset=index>=0?index:Math.min(visualPreset,view.presetNames.length-1)
  visualPresetPath=view.presetPath(visualPreset)
  if(ready)settings.write("visualPresetPath",visualPresetPath)
 }
 function openPresetBrowser(){preferences.close();visualizationMode=1;setMode(2);Qt.callLater(function(){presetBrowser.open()})}
 property bool autoVisualPreset:true
 // Cache of the preset catalog: seeded from the PresetStore at startup so
 // the right-click effect list is populated from the first moment - the
 // projectM loader (and thus the live view) only activates in the
 // visualizer/immersive slots. restoreVisualPreset refreshes it whenever
 // the live catalog is available.
 property var visualPresetNamesCache:desktop.visualPresetNames()
 onVisualizationModeChanged:if(ready)settings.write("visualizationMode",visualizationMode)
 onVisualPresetChanged:if(ready){settings.write("visualPreset",visualPreset);if(activeVisualizationView){visualPresetPath=activeVisualizationView.presetPath(visualPreset);settings.write("visualPresetPath",visualPresetPath)}}
 onAutoVisualPresetChanged:if(ready)settings.write("autoVisualPreset",autoVisualPreset)
 function nextVisualPreset(){let view=activeVisualizationView;if(view&&view.presetNames.length>1)visualPreset=(visualPreset+1+Math.floor(Math.random()*(view.presetNames.length-1)))%view.presetNames.length}
 // Left-click over the visualizer: sequential next effect in the fixed
 // catalog order; the auto/manual mode is never changed here (auto keeps
 // its random 20 s rotation, manual keeps the stable catalog sequence).
 function advanceVisualPreset(){let view=activeVisualizationView||visualizationLoader.item;let count=view&&view.presetNames&&view.presetNames.length?view.presetNames.length:visualPresetNamesCache.length;if(count>1)visualPreset=(visualPreset+1)%count}
 Binding {target:audioEngine;property:"visualizationEnabled";value:(win.immersive||win.modernVisualization||win.skinWindow)&&win.visualizationMode===1&&win.visible&&win.visibility!==Window.Minimized&&win.playing&&win.activeVisualizationView!==null&&win.activeVisualizationView.initialized}
 Timer {objectName:"visualPresetTimer";interval:win.visualInterval*1000;repeat:true;running:(win.immersive||win.modernVisualization||win.skinWindow)&&win.visualizationMode===1&&win.autoVisualPreset&&win.playing&&win.visible&&win.visibility!==Window.Minimized&&!presetBrowser.visible&&!themeEditor.visible;onTriggered:win.nextVisualPreset()}
 // One renderer follows the presentation slot; changing skins never recreates it.
 Loader {
  id:visualizationLoader;objectName:"visualizationLoader"
  parent:(win.immersive||win.modernVisualization)?visualizerClipContent:win.skinVisualizationSlot||win.contentItem
  anchors.fill:parent
  active:win.visualizationMode===1&&(win.immersive||win.modernVisualization||win.activeSkin!==0)
  visible:(win.immersive||win.modernVisualization||win.skinWindow&&win.skinVisualizationSlot!==null)&&(!item||item.error==="")
  sourceComponent:Component {
   ProjectMView {
    objectName:(win.immersive||win.modernVisualization)?"projectMView":"skinProjectMView";audio:audioEngine
    running:win.playing&&(win.immersive||win.modernVisualization||win.skinWindow&&win.skinVisualizationSlot!==null)
    presetIndex:win.visualPreset;quality:win.visualQuality
    onPresetCatalogChanged:win.restoreVisualPreset(visualizationLoader.item)
   }
  }
  onLoaded:{win.restoreVisualPreset(item);win.applyPendingSkinPreset()}
 }
 // Lyrics over the visualizer: mode 0 off / 1 partial (3 lines, subtitle
 // style) / 2 full. Position is a 3x3 slot grid (0 top-left ... 8 bottom-
 // right); defaults until the user picks one in Settings: partial behaves
 // like movie subtitles (bottom-center, 7), full sits mid-left (3).
 property int visualLyricsMode:1 // partial lyrics over the visualizer is the shipping default
 property int visualLyricsPosition:7
 property bool visualLyricsPositionUserSet:false
 property real visualLyricsOpacity:0.9
 onVisualLyricsModeChanged:if(ready)settings.write("visualLyricsMode",visualLyricsMode)
 onVisualLyricsPositionChanged:if(ready)settings.write("visualLyricsPosition",visualLyricsPosition)
 onVisualLyricsPositionUserSetChanged:if(ready)settings.write("visualLyricsPositionUserSet",visualLyricsPositionUserSet)
 onVisualLyricsOpacityChanged:if(ready)settings.write("visualLyricsOpacity",visualLyricsOpacity)
 function setVisualLyricsMode(mode){
  visualLyricsMode=Math.max(0,Math.min(2,mode))
  if(!visualLyricsPositionUserSet)visualLyricsPosition=visualLyricsMode===2?3:7
 }
 // Bottom navigation customization (Settings > Aparência > Navegação). All
 // optional destinations default to visible; Tracks/Artists/Settings are
 // mandatory and intentionally not configurable here.
 property bool navigationPlaylistsEnabled:true
 property bool navigationLyricsEnabled:true
 property bool navigationWavesEnabled:true
 property bool navigationEqualizerEnabled:true
 property bool navigationVisualizerEnabled:true
 onNavigationPlaylistsEnabledChanged:if(ready)settings.write("navigationPlaylistsEnabled",navigationPlaylistsEnabled)
 onNavigationLyricsEnabledChanged:if(ready)settings.write("navigationLyricsEnabled",navigationLyricsEnabled)
 onNavigationWavesEnabledChanged:if(ready)settings.write("navigationWavesEnabled",navigationWavesEnabled)
 onNavigationEqualizerEnabledChanged:if(ready)settings.write("navigationEqualizerEnabled",navigationEqualizerEnabled)
 onNavigationVisualizerEnabledChanged:if(ready)settings.write("navigationVisualizerEnabled",navigationVisualizerEnabled)
 property bool eqOpen: false
 property bool lyricsOpen: false
 property real lyricsWidth: 340
 property bool resizingLyrics: false
 function resizeLyrics(value){lyricsWidth=Math.max(260,Math.min(800,ui.width-770-(eqOpen?211:0),value))}
 onLyricsWidthChanged:if(ready&&!resizingLyrics)settings.write("lyricsWidth",Math.round(lyricsWidth))
 property size savedSize: Qt.size(1120,610)
 property alias playing:playbackControls.playing
 property alias shuffle:playbackControls.shuffle
 onShuffleChanged:queueController.handleShuffleChanged()
 property alias repeatMode:playbackControls.repeatMode
 property alias position:playbackControls.position
 // Phase 2I: application-level UI state (library tab/browser view + selection)
 // lives in AppState.qml; Main.qml keeps the instance and these aliases, so
 // every existing read/write, binding and C++/UiTest property access is unchanged.
 property alias tab:appState.tab
 property alias selectedId:appState.selectedId
 property alias selectedIds:appState.selectedIds
 property alias selectionAnchor:appState.selectionAnchor
 property alias browserStates:appState.browserStates
 property alias previousBrowserTab:appState.previousBrowserTab
 property alias restoringBrowser:appState.restoringBrowser
 property alias pendingBrowserState:appState.pendingBrowserState
 onTabChanged:{
  if(!ready){previousBrowserTab=tab;return}
  const view=trackList.captureState();view.query=search.text;view.sort=sortColumn;view.ascending=ascending;view.selected=selectedIds.slice();view.selectedId=selectedId;view.selectionAnchor=selectionAnchor
  browserStates[previousBrowserTab]=view
  const state=browserStates[tab]||{y:0,anchor:"",offset:0,query:"",sort:5,ascending:true,selected:[],selectedId:"",selectionAnchor:""}
  pendingBrowserState=state;restoringBrowser=true;search.text=state.query;sortColumn=tab===0?queueSortColumn:state.sort;ascending=tab===0?queueAscending:state.ascending;selectedIds=state.selected;selectedId=state.selectedId;selectionAnchor=state.selectionAnchor;previousBrowserTab=tab;restoringBrowser=false;refreshRows()
 }
 function isSelected(id){return appState.isSelected(id)}
 function trackDescription(t){
  const artist=artistText(t.artist||""),title=t.title||"",album=t.album||""
  let parts
  switch(sortColumn){
   case 1:parts=[title,artist,album];break
   case 2:parts=[artist,title];break
   case 3:parts=[album,artist,title];break
   case 4:parts=[time(t.seconds),artist,title];break
   case 6:parts=[artist,title];break
   default:parts=[artist,album,title];break
  }
  return (t.missing?tr("[Indisponível] "):"")+parts.filter(v=>v!=="").join("   ·   ")
 }
 function moveSelection(delta){
  if(!rows.length)return
  let index=rows.findIndex(t=>t.id===selectedId);index=Math.max(0,Math.min(rows.length-1,index<0?0:index+delta))
  selectTrack(rows[index].id,0);trackList.positionViewAtIndex(index,ListView.Contain)
 }
 function nudgeSeek(delta){if(current.id)seekPosition(Math.max(0,Math.min(trackDuration,position+delta)))}
 function selectTrack(id,modifiers){
  const ctrl=(modifiers&Qt.ControlModifier)!==0,shift=(modifiers&Qt.ShiftModifier)!==0
  let result=ctrl?selectedIds.slice():[]
  if(shift && selectionAnchor!==""){
   let a=rows.findIndex(t=>t.id===selectionAnchor),b=rows.findIndex(t=>t.id===id)
   if(a>=0&&b>=0)result=result.concat(rows.slice(Math.min(a,b),Math.max(a,b)+1).map(t=>t.id))
   else result.push(id)
  }else if(ctrl){let index=result.indexOf(id);if(index>=0)result.splice(index,1);else result.push(id);selectionAnchor=id}
  else {result=[id];selectionAnchor=id}
  selectedIds=Array.from(new Set(result));selectedId=selectedIds.includes(id)?id:(selectedIds[0]||"")
 }
 function dropTrack(sourceId,beforeId){
  let order=queue.filter(id=>id!==sourceId)
  dragId="";dropIndex=-1
  if(beforeId===sourceId)return
  let insertion=order.indexOf(beforeId);order.splice(insertion<0?order.length:insertion,0,sourceId)
  changingQueue=true;shuffle=false;sortColumn=0;ascending=true;queueSortColumn=0;queueAscending=true;naturalQueue=order.slice();catalog.detachPlayback();catalog.reorderPlaylist(order);changingQueue=false;refreshRows()
 }
 ThemeMenu { roles:win.themeRoles;id:trackContextMenu;objectName:"trackContextMenu";accent:win.accent;surface:win.surface
  Component.onCompleted:if("popupType" in trackContextMenu)trackContextMenu.popupType=Popup.Window
  ThemeMenuItem {objectName:"playSelectionAction";text:win.tr("Tocar seleção agora");accent:win.accent;surface:win.surface;enabled:win.selectedTrackIds().length>0;onTriggered:win.playSelection()}
  ThemeMenuItem {objectName:"appendQueueAction";text:win.tr("Adicionar ao Now Playing");accent:win.accent;surface:win.surface;enabled:win.selectedTrackIds().length>0;onTriggered:win.appendSelection()}
 }
 function removeSelected(){const ids=selectedIds.length?selectedIds:[selectedId];if(tab===1)catalog.removeFromLibrary(ids);else if(tab===2)ids.forEach(id=>catalog.toggleFavorite(id));else if(tab===3)ids.forEach(id=>catalog.toggleLiked(id));else if(tab===4){recentHistory=recentHistory.filter(t=>!ids.includes(t.id));settings.write("recentHistory",JSON.stringify(recentHistory));refreshRows()}else catalog.removeFromPlaylist(ids);if(catalog.playlistCount===0)resetPlayback();selectedIds=[];selectedId="";selectionAnchor=""}
 function importPlaylist(){
  let file=desktop.choosePlaylist();if(file.toString()!==""&&!catalog.addPlaylist(file))saveMessage=win.tr("Aguarde a importação em andamento para adicionar uma playlist.")
 }
 function importFolder(){let folder=desktop.chooseAudioFolder();if(folder.toString()!==""&&!catalog.addFolder(folder))saveMessage=win.tr("Não foi possível abrir a pasta ou já existe uma importação em andamento.")}

 ListeningStats {id:listeningStats;objectName:"listeningStats";enabled:desktop.persistent&&!win.demoMode;audio:audioEngine}
 onCurrentChanged:listeningStats.updateTrack(current)
 EasterEggController {window:win;enabled:win.navigationKeysEnabled;onFound:{win.developerMode=true;preferences.section=3;pirateToast.show()}
  onFallbackSeek:seconds=>win.nudgeSeek(seconds)}
 AboutWindow {id:aboutWindow;objectName:"aboutWindow";transientParent:win;roles:win.themeRoles;translate:win.tr;accent:win.accent;surface:win.surface;base:win.base;gold:win.goldTheme;version:desktop.version;declarationText:desktop.manifestoText;declarationUrl:desktop.manifestoUrl}
 StatisticsWindow {id:statisticsWindow;objectName:"statisticsWindow";transientParent:win;roles:win.themeRoles;sourceStats:listeningStats;translate:win.tr;accent:win.accent;surface:win.surface;base:win.base;gold:win.goldTheme}
 LocalLyrics {
  id:localLyrics;objectName:"localLyrics"
  metadata:({title:win.current.title||"",artist:win.current.artist||"",album:win.current.album||"",seconds:win.current.seconds||0})
  onlineEnabled:sourceMode==="online"&&(win.lyricsOpen||(!win.gameMode&&modernWords.visible&&modernShell.rightSection===1)||(win.gameMode&&win.gameInfoMode===1)||(win.skinWindow&&classicSkin.lyricsOpen)||((win.immersive||win.modernVisualization)&&win.visualLyricsMode!==0))&&!win.demoMode
  source:win.demoMode?"":(win.current.fileUrl||"")
  position:String(audioEngine.source)===String(source)?audioEngine.position:0
 }
 property alias current:playbackControls.current
 function readRecentHistory(){try {let v=JSON.parse(String(settings.read("recentHistory","[]")));return Array.isArray(v)?v.filter(t=>t&&t.id).slice(-100):[]}catch(e){return []}}
 property var recentHistory:readRecentHistory()
 property int historySerial:recentHistory.reduce((n,t)=>Math.max(n,Number(t.historyKey)||0),0)
 function recordRecent(t){
  if(recentHistory.length&&recentHistory[recentHistory.length-1].id===t.id)return
  let entry={id:t.id,title:t.title,artist:t.artist,album:t.album,seconds:t.seconds,year:t.year,fileUrl:String(t.fileUrl||""),historyKey:++historySerial}
  recentHistory=recentHistory.concat([entry]).slice(-100)
  if(ready)settings.write("recentHistory",JSON.stringify(recentHistory))
  if(tab===4)refreshRows()
 }
 // Phase 2G: queue-management state lives in QueueController; Main keeps the
 // public aliases and thin delegates so every existing call-site is unchanged.
 property alias playbackHistory:queueController.playbackHistory
 property alias historyCursor:queueController.historyCursor
 // The catalog owns the physical playlist order; UI and playback consume it.
 property alias queue:playbackControls.queue
 onQueueChanged:queueController.handleQueueChanged()
 property alias queueOrderPending:queueController.queueOrderPending
 property alias changingQueue:queueController.changingQueue
 property alias queueSortColumn:queueController.queueSortColumn
 property alias queueAscending:queueController.queueAscending
 function resetPlayback(){pendingNotificationId="";sessionQueue.clear();audioEngine.clear();playing=false;position=0;naturalQueue=[];playbackHistory=[];historyCursor=-1;current=emptyTrack}
 function clearPlaylist(){resetPlayback();catalog.clearPlaylist();selectedIds=[];selectedId="";selectionAnchor=""}
 property int sortColumn: 5
 property bool ascending: true
 onSortColumnChanged:{if(ready)settings.write("sortColumn",sortColumn);if(ready&&tab===0&&!restoringBrowser&&!changingQueue){queueSortColumn=sortColumn;applyQueueOrder()}}
 onAscendingChanged:{if(ready)settings.write("ascending",ascending);if(ready&&tab===0&&!restoringBrowser&&!changingQueue){queueAscending=ascending;applyQueueOrder()}}
 Dialog {
  palette:win.palette
  id:clearPlaylistConfirm;objectName:"clearPlaylistConfirm";implicitWidth:Math.max(320,Math.min(480,ui.width-20));contentWidth:implicitWidth-leftPadding-rightPadding;title:win.tr("Limpar playlist?");modal:true;anchors.centerIn:parent
  background:SquircleSurface {color:win.themeRoles.menu;border.color:win.themeRoles.border;radius:desktop.fullSquircle?12:4}
  Component.onCompleted:if("popupType" in clearPlaylistConfirm)clearPlaylistConfirm.popupType=Popup.Window
  footer:DialogButtonBox {
   MetalButton {goldFinish:win.goldTheme;text:win.tr("Sim");implicitWidth:100;accent:win.accent;DialogButtonBox.buttonRole:DialogButtonBox.AcceptRole}
   MetalButton {goldFinish:win.goldTheme;text:win.tr("Não");implicitWidth:100;accent:win.accent;DialogButtonBox.buttonRole:DialogButtonBox.RejectRole}
   onAccepted:clearPlaylistConfirm.accept();onRejected:clearPlaylistConfirm.reject()
  }
  contentItem:Label {wrapMode:Text.Wrap;text:win.tr("Remove todas as faixas da playlist.\nA biblioteca, os favoritos e os arquivos são mantidos.");color:win.palette.text}
  onAccepted:win.clearPlaylist()
 }
 property var allTracks:demoMode||skinWindow?catalog.tracks:[]
 property var rows: []
 property int trackSortRequest:0
 property var trackSortKey:[]
 property var trackSortBase:[]
 readonly property bool sortingByPlays:tab===1&&sortColumn>=7
 Connections {
  target:listeningStats
  function onExploreReady(request,ids,available){
   if(request!==win.trackSortRequest||!win.sortingByPlays)return
   const tracks=new Map(win.trackSortBase.map(track=>[track.id,track]))
   const ordered=(win.sortColumn===7?ids.slice().reverse():ids).map(id=>tracks.get(id)).filter(track=>!!track)
   const known=new Set(ids)
   win.rows=available?ordered.concat(win.trackSortBase.filter(track=>!known.has(track.id))):win.trackSortBase
  }
 }

 function scheduleRows(){if(!rowRefresh.running)rowRefresh.start()}
 function refreshRows(){
  if(restoringBrowser)return
  rowRefresh.stop()
  if(sortingByPlays){
   const base=catalog.filteredTracks(tab,search.text,0,true)
   const ids=base.filter(track=>!track.missing).map(track=>track.id)
   const key=[sortColumn,search.text,ids.join("|")]
   trackSortBase=base
   if(key.join("\n")!==trackSortKey.join("\n")){
    trackSortKey=key
    rows=base
    trackSortRequest=listeningStats.requestExplore({criterion:"least",days:0},ids.map(id=>({id:id})),0)
   }else if(rows.length===base.length){
    const updated=new Map(base.map(track=>[track.id,track]))
    rows=rows.map(track=>updated.get(track.id)).filter(track=>!!track)
   }
   return
  }
  trackSortRequest=0;trackSortKey=[]
  if(tab===4){
   const items=recentHistory.map(h=>{const t=catalog.trackById(h.id);return Object.assign({},t.id?t:h,{historyKey:h.historyKey})})
   rows=catalog.filterTracks(items,1,search.text,0,false)
  }else rows=catalog.filteredTracks(tab,search.text,tab===0?0:sortColumn,tab===0?true:ascending)
 }

 Timer {id:rowRefresh;interval:100;onTriggered:{if(win.dragId!=="")restart();else win.refreshRows()}}
 Connections {target:catalog;function onChanged(){win.scheduleRows()}}
 Connections {target:win;function onTabChanged(){win.refreshRows()}function onSortColumnChanged(){win.refreshRows()}function onAscendingChanged(){win.refreshRows()}}
 Connections {target:search;function onTextChanged(){win.scheduleRows()}}
 function playlistTime(seconds) {
  const total=Math.max(0,Math.floor(seconds||0))
  if(total<3600)return time(total)
  const hours=Math.floor(total/3600),minutes=Math.floor(total%3600/60),secs=total%60
  return hours+":"+String(minutes).padStart(2,"0")+":"+String(secs).padStart(2,"0")
 }
 function time(s) { s=Math.max(0,Math.floor(s||0));return Math.floor(s/60)+":"+(s%60<10?"0":"")+(s%60) }
 function filterRows(tracks,view,query,column,asc) {return catalog.filterTracks(tracks,view,query,column,asc)}
 function importAudio() {
  let files=desktop.chooseAudioFiles();if(files.length&&!catalog.addFilesAsync(files))saveMessage=win.tr("Aguarde a importação em andamento para adicionar mais músicas.")
 }
 function playDroppedFiles(files) {
  let ids=catalog.replacePlaybackFiles(files)
  if(!ids.length)return false
  resetPlayback();naturalQueue=ids.slice();changingQueue=true;catalog.reorderPlaylist(shuffle?[ids[0]].concat(mixed(ids.slice(1))):ids);queueSortColumn=0;queueAscending=true;changingQueue=false;selectedIds=[];selectionAnchor=""
  tab=0;search.text="";sortColumn=0;ascending=true;refreshRows()
  playTrack(catalog.trackById(ids[0]),false)
  return true
 }
 DropArea {
  objectName:"audioDropArea";parent:win.contentItem;anchors.fill:parent;z:100000
  onEntered:drag=>{drag.accepted=drag.hasUrls&&!catalog.scanning&&catalog.libraryReady}
  onDropped:drop=>{if(drop.hasUrls&&win.playDroppedFiles(drop.urls))drop.accept(Qt.CopyAction);else drop.accepted=false}
 }
 function playTrack(t,rebuildQueue,fromHistory) {
  if(!t||!t.id)return
  if(t.missing){saveMessage=win.tr("Arquivo indisponível. Verifique a pasta e atualize a biblioteca.");return}
  if(!fromHistory){
   let history=playbackHistory.slice(0,historyCursor+1)
   if(history.length===0||history[history.length-1]!==t.id)history.push(t.id)
   playbackHistory=history;historyCursor=history.length-1
  }
  sessionQueue.visit(t.id,queue)
  recordRecent(t)
  listeningStats.begin(t)
  current=t;if(tab===0)selectedId=t.id;position=0;trackList.pendingPlayingId=t.id;Qt.callLater(trackList.revealPlayingTrack)
  if(demoMode)playing=true
  else {pendingNotificationId=t.id;audioEngine.load(t.fileUrl)}
 }
 function notifyNowPlaying(){if(lite){nowPlayingPulse=0;return}nowPlayingPulse=6;queueNotice.restart()}
 property int nowPlayingPulse:0
 Timer {id:queueNotice;interval:180;repeat:true;onTriggered:{win.nowPlayingPulse--;if(win.nowPlayingPulse<=0)stop()}}
 SessionQueue {id:sessionQueue;objectName:"sessionQueue";catalogSource:catalog}
 property alias sessionQueueModel:sessionQueue
 function playSessionTrack(t){if(t&&!t.missing)playTrack(t,false,false)}
 property alias playbackSessionRestored:queueController.playbackSessionRestored
 // Phase 2G delegates: session persistence lives in QueueController.
 // setPendingPlayingTrack is the host helper for the trackList id (ids are
 // not reachable from QueueController through host).
 function savePlaybackSession(){queueController.savePlaybackSession()}
 function setPendingPlayingTrack(id){trackList.pendingPlayingId=id}
 function restorePlaybackSession(){queueController.restorePlaybackSession()}
 property alias naturalQueue:queueController.naturalQueue
 // Phase 2G delegates: queue ordering lives in QueueController.
 function mixed(ids){return queueController.mixed(ids)}
 function setQueueOrder(ids){queueController.setQueueOrder(ids)}
 function applyQueueOrder(force){queueController.applyQueueOrder(force)}
 function startIds(ids,first){startOrderedSelection(ids,first,null)}
 function playCollection(ids,randomize,first){return startOrderedSelection(ids,first,randomize)}
 function startOrderedSelection(ids,first,collectionShuffle){
  const valid=JSON.parse(catalog.eligiblePlaybackIdsJson(ids));if(!valid.length)return false
  resetPlayback();naturalQueue=valid.slice()
  if(collectionShuffle!==null){
   changingQueue=true;shuffle=collectionShuffle;changingQueue=false
   queueSortColumn=0;queueAscending=true
  }else{queueSortColumn=tab===4?0:sortColumn;queueAscending=ascending}
  const firstId=valid.includes(first)?first:valid[0]
  const order=collectionShuffle===true?mixed(valid):shuffle?[firstId].concat(mixed(valid.filter(id=>id!==firstId))):valid
  changingQueue=true;catalog.detachPlayback();const replaced=catalog.replacePlaybackIds(order);changingQueue=false;if(!replaced.length)return false
  if(!shuffle)applyQueueOrder()
  playTrack(catalog.trackById(collectionShuffle===true?order[0]:firstId),false);notifyNowPlaying();return true
 }
 function start(t){
  if(!t||!t.id||t.missing)return
  if(tab===4){startIds([t.id],t.id);return}
  if(tab===0){sessionQueue.resetFrom(t.id,queue);playTrack(t,false);return}
  if(sortingByPlays)playCollection(catalog.idsForTracks(rows),false,t.id)
  else startIds(catalog.idsForTracks(rows),t.id)
 }
 function selectedTrackIds(){
  const ids=new Set(selectedIds.length?selectedIds:[selectedId])
  return rows.filter(t=>!t.missing&&ids.has(t.id)).map(t=>t.id)
 }
 function playSelection(){let ids=selectedTrackIds();if(ids.length)startIds(ids,ids[0])}
 function appendSelection(){
  let ids=selectedTrackIds();if(!ids.length)return
  let base=queue.slice()
  const added=ids.filter(id=>!base.includes(id));if(!added.length)return
  naturalQueue=(naturalQueue.length?naturalQueue:base).concat(added)
  changingQueue=true;catalog.detachPlayback();catalog.replacePlaybackIds(base.concat(added));changingQueue=false;applyQueueOrder()
  notifyNowPlaying();refreshRows()
 }
 // Phase 2G delegates: shuffle reordering and the upcoming view live in
 // QueueController. GameOverlay consumes upcomingTracks() through `player`.
 function reorderForShuffle(){queueController.reorderForShuffle()}
 function upcomingTracks(limit){return queueController.upcomingTracks(limit)}
 // Shared playback state and command contract. Playback policy, media keys and the
 // existing mode adapters all keep using the same commands and queue.
 // Phase 2D: the state/queue/command implementation lives in PlaybackControls.qml;
 // Main.qml keeps the instance, the aliases and thin delegates below.
 PlaybackControls {
  id:playbackControls
  objectName:"playbackControls"
  host:win
 }
 // Phase 2G: queue-management implementation; Main keeps the aliases above.
 QueueController {
  id:queueController
  objectName:"queueController"
  host:win
  settingsBridge:settings
  sessionQueue:sessionQueue
 }
 // Phase 2I: application-level UI state (library tab/browser view + selection);
 // Main keeps the aliases and the thin isSelected delegate above.
 AppState {
  id:appState
  objectName:"appState"
  host:win
 }
 Connections {target:playbackControls
  function onCurrentChanged(){win.syncDiscordPresence()}
  function onPlayingChanged(){win.syncDiscordPresence()}
 }
 function openCurrentArtworkLink(){
  if(current.id)Qt.openUrlExternally(desktop.youtubeUrl(current.artist,current.title))
 }
 // Thin delegates: the implementation lives in PlaybackControls.qml. These keep
 // every existing call-site (transport buttons, nudgeSeek, timers, the
 // audioEngine sync Connections) and the WindowsMediaIntegration/SMTC
 // invokeMethod("mediaCommand") routing on the window working unchanged.
 function togglePlayback(){playbackControls.togglePlayback()}
 function mediaCommand(action, value) { playbackControls.mediaCommand(action, value) }
 function seekPosition(value){playbackControls.seekPosition(value)}
 function technicalInfo(){return playbackControls.technicalInfo()}
 function advance(delta,automatic){playbackControls.advance(delta,automatic)}
 function advanceQueue(delta,automatic,early){playbackControls.advanceQueue(delta,automatic,early)}
 Connections {
  target:audioEngine
  function onChanged(){if(!win.demoMode){catalog.setMetadataPaused(audioEngine.loading);win.playing=audioEngine.playing;win.position=Math.floor(audioEngine.position);win.maybeNotifyNowPlaying();win.syncDiscordPresence();
   if(win.smoothTransitions&&audioEngine.playing&&!audioEngine.loading&&!audioEngine.transitioning&&audioEngine.duration>0&&audioEngine.duration-audioEngine.position<=Math.min(audioEngine.transitionSeconds,audioEngine.duration/2))win.advanceQueue(1,true,true)
  }}
  function onEnded(){if(!win.demoMode)win.advance(1,true)}
 }
 Connections {
  target:catalog
  function onActivePlaylistChanged(){win.resetPlayback();win.selectedIds=[];win.selectedId="";win.selectionAnchor="";win.tab=0;search.text="";win.sortColumn=0;win.ascending=true;win.queueSortColumn=0;win.queueAscending=true;win.applyQueueOrder();win.refreshRows()}
  function onPlaylistImported(count,missing,skipped,error){
   if(error!==""){win.saveMessage=win.tr("Não foi possível abrir a playlist: ")+win.tr(error);return}
   win.tab=0;search.text="";win.sortColumn=0;win.ascending=true;win.queueSortColumn=0;win.queueAscending=true;win.applyQueueOrder();win.refreshRows()
   win.saveMessage=win.tr("Playlist importada: ")+count+win.tr(" faixas locais · ")+missing+win.tr(" indisponíveis")+(skipped?" · "+skipped+win.tr(" entradas não locais ignoradas"):"")
  }
  function onChanged(){
   win.adjacentRevision++
   if(win.ready&&!win.demoMode&&!win.playbackSessionRestored)win.restorePlaybackSession()
   if(win.queueOrderPending){win.queueOrderPending=false;if(!win.changingQueue)win.applyQueueOrder(false)}
   if(catalog.playlistCount===0){win.resetPlayback();return}
   let updated=catalog.trackById(win.current.id);if(updated.id)win.current=updated
   else if(!win.current.id){let first=catalog.firstTrack(0,"",win.sortColumn,win.ascending);win.current=first.id?first:win.emptyTrack}
  }
 }
 function setMode(mode) {
  if(gameMode)exitGameMode()
  immersive=false;activeSkin=0;compact=false
  if(mode===2)modernShell.openPage(4);else modernShell.closePanels()
 }
 function toggleMaximized(){if(visibility===Window.Maximized){showNormal()}else{desktop.setRoundedWindowMask(win,0);showMaximized()}}
 function toggleFullscreen(){if(visibility===Window.FullScreen)showNormal();else showFullScreen()}
 Shortcut {sequence:"Ctrl+Shift+V";enabled:!win.gameMode&&!win.skinWindow;onActivated:modernShell.showSection(4)}
 Shortcut {sequence:"F11";onActivated:win.toggleFullscreen()}
 function openModernPreferences(){preferences.open()}
 function openUpdatePreferences(){preferences.section=0;preferences.open()}
 readonly property var statisticsSource:listeningStats
 function chooseExploreCover(key){return desktop.chooseExploreCover(key)}
 function readExploreCovers(){const normalized=desktop.normalizeExploreCovers(settings.read("exploreCovers",{})||({}));settings.write("exploreCovers",normalized);return normalized}
 function saveExploreCovers(value){settings.write("exploreCovers",value)}
 function exportSelection(ids){
  const tracks=ids.map(id=>catalog.trackById(id)).filter(track=>!!track.id)
  const result=desktop.savePlaylist(tracks)
  if(result.status==="error")saveMessage=result.message
 }
 function playSavedPlaylist(id){
  const index=catalog.playlistEntries().findIndex(entry=>entry.id===id)
  const available=catalog.resolveIds(catalog.playlistTrackIds(id))
  if(index<0||!available.length||!catalog.selectPlaylist(index))return
  catalog.detachPlayback();sessionQueue.resetFrom(available[0].id,queue);playTrack(available[0],false)
 }
 function openModernStatistics(){modernShell.showSection(3)}
 function toggleCompact(){modernShell.togglePlayer()}
 Timer { interval:1000; repeat:true; running:win.playing&&win.demoMode; onTriggered:{if(win.position+1>=win.current.seconds)win.advance(1,true);else win.position++} }
 property bool navigationKeysEnabled:!desktop.menuOpen&&!preferences.visible&&!presetBrowser.visible&&!themeEditor.visible&&!search.activeFocus&&!playlistNameDialog.visible&&!clearPlaylistConfirm.visible&&!factoryConfirm.visible&&!addTracks.visible&&!deletePlaylistDialog.visible&&!contextMenu.visible&&!orderMenu.visible&&!addMenu.visible&&!removeMenu.visible
 Shortcut {sequence:"Left";autoRepeat:true;enabled:win.navigationKeysEnabled;onActivated:win.nudgeSeek(-5)}
 Shortcut {sequence:"Right";autoRepeat:true;enabled:win.navigationKeysEnabled;onActivated:win.nudgeSeek(5)}
 Shortcut { sequence:"Escape"; enabled:!preferences.visible&&!presetBrowser.visible&&!themeEditor.visible;onActivated:win.setMode(0) }
 Shortcut {sequence:"Ctrl+0";onActivated:win.skinWindow?win.setSkinScale(100):win.fitScale(100)}
 Shortcut {sequence:"Ctrl+M";enabled:!presetBrowser.visible&&!themeEditor.visible;onActivated:win.toggleCompact()}
 SquircleClip {
 id:ui; opacity:win.modeOpacity;visible:!win.gameMode&&(win.activeSkin===0||win.immersive); enabled:catalog.libraryReady; width:win.width/win.effectiveUiScale;height:win.height/win.effectiveUiScale;scale:win.effectiveUiScale;transformOrigin:Item.TopLeft
 maskingEnabled:win.roundedWindow&&win.visibility!==Window.Maximized&&win.visibility!==Window.FullScreen
 cornerRadii:[28,28,28,28]
 Rectangle {anchors.fill:parent;color:win.base;z:-1}
 HoverHandler {
  property point lastPosition:Qt.point(-1,-1)
  onPointChanged:{let p=point.position;if(p.x!==lastPosition.x||p.y!==lastPosition.y){lastPosition=p;win.railHover=p.x<56&&p.y>34}}
  onHoveredChanged:{if(!hovered)win.railHover=false;}
 }
 // Right-click anywhere in the player opens the same unified menu
 // (themes, visualizer submenu, game mode, settings).
 TapHandler {acceptedButtons:Qt.RightButton;onTapped:(point,button)=>contextMenu.popup(point.position.x,point.position.y)}
 ThemeMenu { roles:win.themeRoles;id:contextMenu;objectName:"playerContextMenu";accent:win.accent;surface:win.surface
  // Unified player menu (right-click anywhere): Temas, a Visualizer submenu
  // (Effects + Lyrics), Modo Jogo (L, temporarily hidden) and Configurações. "Sair do Sonar" was
  // intentionally removed from here - the tray menu still offers quit.
  PresentationMenu {player:win;category:"themes";roles:win.themeRoles}
  ThemeMenu {roles:win.themeRoles;id:contextVisualizerMenu;objectName:"contextVisualizerMenu";title:win.tr("Visualização");accent:win.accent;surface:win.surface
   ThemeMenu {roles:win.themeRoles;id:contextEffectsMenu;objectName:"contextEffectsMenu";title:win.tr("Efeitos");accent:win.accent;surface:win.surface
    // Auto rotation is the first item; the effect list follows. Selecting an
    // effect pins it (auto off) and switches to the projectM renderer.
    ThemeMenuItem {objectName:"autoVisualPresetItem";text:win.tr("Auto");accent:win.accent;surface:win.surface;checkable:true;checked:win.autoVisualPreset;onTriggered:win.autoVisualPreset=!win.autoVisualPreset}
    MenuSeparator {}
    // Dynamic items follow the Instantiator+insertItem pattern used by the
    // GameOverlay menus (a plain Repeater does not populate Menu count/width
    // correctly). Offset 2: Auto(0), separator(1). Display strips the
    // "Sonar - " branding prefix so the list reads as plain effect names.
    Instantiator {
     model:win.visualPresetNamesCache
     delegate:ThemeMenuItem {accent:win.accent;surface:win.surface;objectName:"visualPresetChoice"+index;required property var modelData;required property int index;text:modelData.indexOf("Sonar - ")===0?modelData.substring(8):modelData;checkable:true;checked:!win.autoVisualPreset&&win.activeVisualizationView!==null&&win.activeVisualizationView.presetIndex===index;onTriggered:{win.visualizationMode=1;win.visualPreset=index;win.autoVisualPreset=false}}
     onObjectAdded:(index,object)=>contextEffectsMenu.insertItem(2+index,object)
     onObjectRemoved:(index,object)=>contextEffectsMenu.removeItem(object)
    }
    MenuSeparator {}
    // Opens the file picker directly (no intermediate browser dialog).
    ThemeMenuItem {objectName:"addVisualPresetsItem";text:win.tr("Adicionar efeitos…");accent:win.accent;surface:win.surface;onTriggered:{let view=win.activeVisualizationView;if(!view||!view.presetImportAvailable)return;let files=desktop.chooseVisualPresets();if(files&&files.length){view.importPresets(files);win.visualPresetNamesCache=view.presetNames}}}
   }
   ThemeMenu {roles:win.themeRoles;id:contextLyricsMenu;objectName:"contextLyricsMenu";title:win.tr("Letras");accent:win.accent;surface:win.surface
    // Lyrics ride over the visualizer, movie-subtitle style. Slot position is
    // configurable in Settings > Biblioteca > Letras sobre a visualização.
    ThemeMenuItem {objectName:"visualLyricsOffItem";text:win.tr("Desligado");accent:win.accent;surface:win.surface;checkable:true;checked:win.visualLyricsMode===0;onTriggered:win.setVisualLyricsMode(0)}
    ThemeMenuItem {objectName:"visualLyricsPartialItem";text:win.tr("Parcial (3 linhas)");accent:win.accent;surface:win.surface;checkable:true;checked:win.visualLyricsMode===1;onTriggered:win.setVisualLyricsMode(1)}
    ThemeMenuItem {objectName:"visualLyricsFullItem";text:win.tr("Letra completa");accent:win.accent;surface:win.surface;checkable:true;checked:win.visualLyricsMode===2;onTriggered:win.setVisualLyricsMode(2)}
   }
  }
  // Game-mode entry temporarily hidden on user request: the feature stays
  // fully wired (Settings > Modo Jogo, GameOverlay) - remove visible:false
  // below to restore it.
  ThemeMenuItem {objectName:"gameContextEntry";visible:false;text:win.tr("Modo Jogo (L)");accent:win.accent;surface:win.surface;onTriggered:win.enterGameMode()}
  ThemeMenuItem {text:win.tr("Configurações");accent:win.accent;surface:win.surface;onTriggered:preferences.open()}
 }

 PirateToast {id:pirateToast;objectName:"pirateToast";z:200;anchors.horizontalCenter:parent.horizontalCenter;anchors.top:parent.top;anchors.topMargin:52;translate:win.tr;accent:win.accent;surface:win.surface;reducedMotion:win.reducedMotion}
 Rectangle {
  id:titleBar;visible:false;objectName:"titleBar";anchors.top:parent.top;width:parent.width;height:40;color:win.base;border.color:"#4a5542"
  MouseArea {anchors.fill:parent;onPressed:win.startSystemMove();onDoubleClicked:win.toggleMaximized()}
  RowLayout {
   anchors.fill:parent;anchors.margins:5;spacing:7
   SquircleClip {objectName:"headerLogo";Layout.preferredWidth:26;Layout.preferredHeight:26;maskingEnabled:win.roundedWindow;cornerRadii:[9,9,9,9];Rectangle {anchors.fill:parent;color:"black"} Image {anchors.fill:parent;source:"qrc:/references/icons-modes/sonar-brand-unified.png";fillMode:Image.PreserveAspectFit;mipmap:true}}
   Label {text:"SONAR MODERN";color:win.accent;font.bold:true;font.letterSpacing:2}
   Item {Layout.fillWidth:true}
   MetalButton {goldFinish:win.goldTheme;objectName:"pinButton";Layout.alignment:Qt.AlignVCenter;text:"⌖";lit:win.pinned;accent:win.accent;Accessible.name:win.tr("Sempre no topo");DesktopToolTip.visible:hovered;DesktopToolTip.text:win.pinned?win.tr("Desafixar do topo"):win.tr("Sempre no topo");onClicked:{win.pinned=!win.pinned;desktop.setAlwaysOnTop(win.pinned)}}
   MetalButton {goldFinish:win.goldTheme;objectName:"minimizeButton";Layout.alignment:Qt.AlignVCenter;text:"−";Accessible.name:win.tr("Minimizar");onClicked:win.showMinimized()}
   MetalButton {goldFinish:win.goldTheme;objectName:"maximizeButton";Layout.alignment:Qt.AlignVCenter;text:"□";Accessible.name:win.tr("Maximizar ou restaurar");onClicked:win.toggleMaximized()}
   MetalButton {goldFinish:win.goldTheme;objectName:"closeButton";cornerRadii:win.fullSquircle?[12,12,12,12]:win.roundedWindow?[3,16,3,3]:[3,3,3,3];Layout.alignment:Qt.AlignVCenter;text:"×";Accessible.name:win.tr("Fechar");onClicked:win.close()}
  }
 }
 ApplicationWindow {
  id:preferences;objectName:"preferencesDialog";title:win.tr("Preferências");visible:false
  transientParent:win;flags:Qt.Window|Qt.FramelessWindowHint;color:"transparent";palette:win.palette
  readonly property color tooltipSurface:win.themeRoles.menu
  readonly property color tooltipInk:win.primaryText
  property int section:0
  property int manifestoClicks:0
  function manifestoClue(){
   if(!manifestoClickWindow.running){manifestoClicks=0;manifestoClickWindow.start()}
   if(++manifestoClicks===3){manifestoClicks=0;manifestoClickWindow.stop();aboutWindow.readDeclaration()}
  }
  Timer {id:manifestoClickWindow;interval:3000;onTriggered:preferences.manifestoClicks=0}
  property bool positioned:false
  property real contentScale:Math.min(win.uiScale,(Screen.desktopAvailableWidth/860),((Screen.desktopAvailableHeight-60)/600))
  width:Math.min(Screen.desktopAvailableWidth,860*contentScale);height:Math.min(Screen.desktopAvailableHeight-40,720*contentScale)
  function open(){
   const area=desktop.availableGeometry(win)
   const requested=Qt.rect(positioned?x:win.x+(win.width-width)/2,positioned?y:win.y+(win.height-height)/2,width,height)
   const pos=desktop.boundedWindowPosition(requested,area);x=pos.x;y=pos.y;positioned=true
   show();raise();requestActivate()
  }
  onClosing:function(close){close.accepted=false;hide()}
  SquircleClip {
   maskingEnabled:true;cornerRadii:[24,24,24,24]
   anchors.left:parent.left;anchors.top:parent.top;width:preferences.width/preferences.contentScale;height:preferences.height/preferences.contentScale;scale:preferences.contentScale;transformOrigin:Item.TopLeft
   Rectangle {anchors.fill:parent;color:win.surface}
   ColumnLayout {anchors.fill:parent;anchors.margins:1;spacing:0
    Rectangle {Layout.fillWidth:true;objectName:"settingsTitleBar";Layout.preferredHeight:42;color:win.themeRoles.titleBar
     MouseArea {objectName:"settingsDragHandle";anchors.fill:parent;onPressed:preferences.startSystemMove()}
     RowLayout {anchors.fill:parent;anchors.margins:6
      Label {text:win.tr("Preferências");color:win.accent;font.bold:true;Layout.fillWidth:true;leftPadding:6}
      MetalButton {goldFinish:win.goldTheme;objectName:"settingsX";cornerRadii:win.fullSquircle?[12,12,12,12]:[3,3,3,3];text:"×";accent:win.accent;Accessible.name:win.tr("Fechar preferências");onClicked:preferences.close()}
     }
    }
    GridLayout {columns:6;Layout.fillWidth:true;Layout.margins:12;columnSpacing:6;rowSpacing:6
     Repeater {model:[win.tr("Geral"),win.tr("Aparência"),win.tr("Biblioteca"),"Dev",win.tr("Modo Jogo"),win.tr("About")]
      MetalButton {required property string modelData;required property int index;readonly property int targetSection:index;objectName:"settingsTab"+targetSection;text:modelData;goldFinish:win.goldTheme;accent:win.accent;lit:preferences.section===targetSection;Layout.fillWidth:true;implicitWidth:100;onClicked:{preferences.section=targetSection;settingsScroll.contentItem.contentY=0}}
     }
    }
    ScrollView {
     id:settingsScroll;objectName:"settingsScroll";Layout.fillWidth:true;Layout.fillHeight:true;Layout.leftMargin:16;Layout.rightMargin:10;Layout.bottomMargin:12;clip:true
     contentWidth:availableWidth;contentHeight:settingsContent.implicitHeight
     ScrollBar.horizontal.policy:ScrollBar.AlwaysOff
     ScrollBar.vertical:OverflowScrollBar {palette.mid:win.accent;palette.dark:win.accent;id:settingsBar;objectName:"settingsScrollbar";width:12;parent:settingsScroll;anchors.top:parent.top;anchors.bottom:parent.bottom;anchors.right:parent.right
      contentItem:Rectangle {implicitWidth:8;implicitHeight:36;radius:win.fullSquircle?12:4;color:settingsBar.pressed||win.goldTheme?win.accent:win.secondaryText}
     }
     ColumnLayout {id:settingsContent;width:settingsScroll.availableWidth-18;spacing:14
      ColumnLayout {visible:preferences.section===0;Layout.fillWidth:true;spacing:12

    Label {visible:desktop.launcherIconError!=="";text:win.tr("Não foi possível atualizar o ícone do atalho.")+" "+desktop.launcherIconError;wrapMode:Text.Wrap;Layout.fillWidth:true;color:"#f5b099"}
    Label {visible:desktop.settingsError!=="";text:win.tr(desktop.settingsError);wrapMode:Text.Wrap;Layout.fillWidth:true;color:"#f5b099"}
    SettingsSection {title:win.tr("Idioma");accent:win.accent;Layout.fillWidth:true}
    ThemeCombo {objectName:"languageCombo";accent:win.accent;surface:win.surface;base:win.base;model:["English","Português (Brasil)"];currentIndex:desktop.language==="pt_BR"?1:0;onActivated:desktop.language=currentIndex===1?"pt_BR":"en";Layout.fillWidth:true}
    SettingsSection {title:win.tr("Aviso de reprodução");accent:win.accent;Layout.fillWidth:true}
    ThemeCheck {objectName:"nowPlayingNotificationsToggle";accent:win.accent;surface:win.surface;text:win.tr("Mostrar aviso de Now Playing");checked:win.nowPlayingNotifications;onToggled:win.nowPlayingNotifications=checked}
    RowLayout {Layout.fillWidth:true;enabled:win.nowPlayingNotifications
     Label {text:win.tr("Posição do aviso");Layout.fillWidth:true}
     ThemeCombo {objectName:"nowPlayingPositionSetting";Accessible.name:win.tr("Posição do aviso");accent:win.accent;surface:win.surface;base:win.base;implicitWidth:190
      model:[win.tr("Topo central"),win.tr("Canto inferior direito"),win.tr("Canto inferior esquerdo"),win.tr("Centro inferior"),win.tr("Canto superior esquerdo"),win.tr("Canto superior direito")];currentIndex:win.nowPlayingPosition;onActivated:win.nowPlayingPosition=currentIndex}
    }
    RowLayout {Layout.fillWidth:true;enabled:win.nowPlayingNotifications
     Label {text:win.tr("Efeito do aviso");Layout.fillWidth:true}
     ThemeCombo {objectName:"nowPlayingEffectSetting";Accessible.name:win.tr("Efeito do aviso");accent:win.accent;surface:win.surface;base:win.base;implicitWidth:190
      model:["Automático","Da direita","Da esquerda","De baixo","De cima","Fade","Sem animação"].map(label=>win.tr(label));currentIndex:win.nowPlayingEffect;onActivated:win.nowPlayingEffect=currentIndex}
    }
    RowLayout {Layout.fillWidth:true
     Label {text:win.tr("Duração do aviso (ms)");Layout.fillWidth:true}
     SpinBox {objectName:"nowPlayingDurationSetting";from:800;to:20000;stepSize:200;editable:true;value:win.nowPlayingDurationMs;onValueModified:win.nowPlayingDurationMs=value}
    }
    SettingsSection {title:win.tr("Discord Rich Presence");accent:win.accent;Layout.fillWidth:true}
    ThemeCheck {objectName:"discordPresenceToggle";accent:win.accent;surface:win.surface;text:win.tr("Mostrar a faixa atual no Discord");checked:win.discordRichPresenceEnabled;onToggled:win.discordRichPresenceEnabled=checked}
    Label {objectName:"discordPresenceStatus";text:win.discordPresenceStatus();color:win.secondaryText;wrapMode:Text.Wrap;Layout.fillWidth:true;font.pixelSize:11}
    Label {text:win.tr("Quando ativado, compartilha título, artista e álbum no seu perfil. O Discord desktop precisa estar aberto; nenhum áudio é enviado.");color:win.secondaryText;wrapMode:Text.Wrap;Layout.fillWidth:true;font.pixelSize:11}

      }
      ColumnLayout {visible:preferences.section===3;Layout.fillWidth:true;spacing:12
    SettingsSection {title:win.tr("Aviso de reprodução");accent:win.accent;Layout.fillWidth:true}
    Label {text:win.tr("Distância adicional da borda inferior")+" · "+win.nowPlayingBottomOffset+" px";color:win.accent}
    RowLayout {Layout.fillWidth:true
     MetalSlider {objectName:"nowPlayingOffsetSetting";Accessible.name:win.tr("Distância adicional da borda inferior");accent:win.accent;Layout.fillWidth:true;from:0;to:240;stepSize:1;value:win.nowPlayingBottomOffset;onMoved:win.nowPlayingBottomOffset=value}
     MetalButton {objectName:"nowPlayingPreview";text:win.tr("Prévia");implicitWidth:90;accent:win.accent
      onClicked:{nowPlayingToast.dismiss();nowPlayingToast.present(win.current.id?win.artistText(win.current.artist):"Sonar",win.current.title||win.tr("Aviso de reprodução"),win.current.id?win.playlistTime(win.current.seconds):"--:--")}}
    }
    SettingsSection {title:win.tr("Vidro de artista e álbum");accent:win.accent;Layout.fillWidth:true}
    Label {text:win.tr("Opacidade do vidro")+" · "+Math.round(win.collectionGlassOpacity*100)+"%";color:win.accent}
    MetalSlider {objectName:"collectionGlassOpacitySlider";Accessible.name:win.tr("Opacidade do vidro");accent:win.accent;Layout.fillWidth:true;from:0;to:100;stepSize:1;value:win.collectionGlassOpacity*100;onMoved:win.collectionGlassOpacity=value/100}
    Label {text:win.tr("Saturação do vidro")+" · "+Math.round(win.collectionGlassSaturation*100)+"%";color:win.accent}
    MetalSlider {objectName:"collectionGlassSaturationSlider";Accessible.name:win.tr("Saturação do vidro");accent:win.accent;Layout.fillWidth:true;from:0;to:100;stepSize:1;value:win.collectionGlassSaturation*100;onMoved:win.collectionGlassSaturation=value/100}
    SettingsSection {title:win.tr("Áudio");accent:win.accent;Layout.fillWidth:true}
    Label {text:win.tr("Transição entre músicas");color:win.accent;font.bold:true}
    ThemeCheck {objectName:"smoothTransitionsToggle";accent:win.accent;surface:win.surface;text:win.tr("Transição suave entre músicas");checked:win.smoothTransitions;onToggled:win.smoothTransitions=checked}
    RowLayout {Layout.fillWidth:true
     Label {text:win.tr("Duração (ms)");Layout.fillWidth:true}
     SpinBox {objectName:"transitionDuration";from:50;to:3000;stepSize:50;editable:true;value:win.transitionMs;enabled:win.smoothTransitions;onValueModified:win.transitionMs=value}
    }
    Label {text:win.tr("A faixa anterior diminui enquanto a próxima aumenta. Comece com 400 ms e ajuste para comparar.");font.pixelSize:11;wrapMode:Text.Wrap;Layout.fillWidth:true}
    SettingsSection {title:win.tr("Navegação");accent:win.accent;Layout.fillWidth:true}
    ThemeCheck {objectName:"navLabelsToggle";accent:win.accent;surface:win.surface;text:win.tr("Ocultar nomes dos botões da navegação");checked:win.navLabelsHidden;onToggled:win.navLabelsHidden=checked}
      }
      ColumnLayout {visible:preferences.section===0;Layout.fillWidth:true;spacing:12
    SettingsSection {title:win.tr("Atualizações");accent:win.accent;Layout.fillWidth:true}
    TextField {objectName:"updateRepository";Layout.fillWidth:true;placeholderText:"https://github.com/dono/projeto";text:updater.repository;enabled:!updater.busy;selectByMouse:true;onEditingFinished:{updater.repository=text;text=updater.repository;settings.write("updateRepository",updater.repository)}}
    ThemeCheck {objectName:"automaticUpdatesToggle";accent:win.accent;surface:win.surface;text:win.tr("Buscar atualizações automaticamente");checked:updater.automatic;onToggled:{updater.automatic=checked;settings.write("automaticUpdates",checked)}}
    ThemeCheck {objectName:"updateNotificationsToggle";accent:win.accent;surface:win.surface;text:win.tr("Notificações de atualização");checked:win.updateNotifications;onToggled:win.updateNotifications=checked}
    Label {objectName:"updateStatus";Layout.fillWidth:true;wrapMode:Text.Wrap;font.pixelSize:11;text:updater.status!==""?win.tr(updater.status):win.tr("Configure o repositório GitHub das releases do Sonar Linux.")}
    ProgressBar {Layout.fillWidth:true;visible:updater.busy;value:updater.progress;indeterminate:updater.progress===0}
    Label {objectName:"updateCurrentVersionLabel";Layout.fillWidth:true;font.pixelSize:11;color:win.secondaryText;text:win.tr("Versão instalada")+": "+updater.currentVersion}
    Label {objectName:"updateLatestVersionLabel";Layout.fillWidth:true;visible:updater.latestVersion!=="";font.pixelSize:11;color:win.accent;text:win.tr("Nova versão")+": "+updater.latestVersion}
    Label {objectName:"updateReleaseDateLabel";Layout.fillWidth:true;visible:updater.releaseDate!=="";font.pixelSize:11;color:win.secondaryText;text:win.tr("Publicada em")+": "+win.formatReleaseDate(updater.releaseDate)}
    Label {objectName:"updateSizeLabel";Layout.fillWidth:true;visible:updater.updateSize>0;font.pixelSize:11;color:win.secondaryText;text:win.tr("Tamanho")+": "+win.formatUpdateSize(updater.updateSize)}
    Label {objectName:"updateReleaseNotesLabel";Layout.fillWidth:true;visible:updater.releaseNotes!=="";wrapMode:Text.Wrap;maximumLineCount:6;elide:Text.ElideMiddle;font.pixelSize:11;color:win.secondaryText;text:updater.releaseNotes}
    RowLayout {Layout.fillWidth:true
     MetalButton {objectName:"checkUpdatesButton";text:win.tr("Verificar agora");implicitWidth:150;enabled:!updater.busy;onClicked:updater.check()}
     MetalButton {objectName:"downloadUpdateButton";text:win.tr("Baixar atualização");implicitWidth:160;visible:updater.available&&!updater.downloaded;enabled:!updater.busy;onClicked:updater.download()}
     MetalButton {objectName:"installUpdateButton";text:win.tr("Abrir instalador");implicitWidth:150;visible:updater.downloaded;onClicked:updater.install()}
     MetalButton {text:win.tr("Cancelar");implicitWidth:100;visible:updater.busy;onClicked:updater.cancel()}
    }
    Label {text:win.tr("A busca ocorre ao abrir o aplicativo. O download é validado contra o checksum oficial da release.");font.pixelSize:11;wrapMode:Text.Wrap;Layout.fillWidth:true}
    SettingsSection {title:win.tr("Janela e bandeja");accent:win.accent;Layout.fillWidth:true}
    ThemeCheck {objectName:"closeToTrayToggle";accent:win.accent;surface:win.surface;text:win.tr("Ao fechar, continuar na bandeja");checked:win.closeToTray;onToggled:win.closeToTray=checked}
    Label {objectName:"trayStatus";text:desktop.trayReady?win.tr("Ícone registrado na bandeja do sistema."):win.tr("Ícone não confirmado: fechar minimizará para a barra de tarefas.");font.pixelSize:11;wrapMode:Text.Wrap;Layout.fillWidth:true}

      }
      ColumnLayout {visible:preferences.section===1;Layout.fillWidth:true;spacing:12
    SettingsSection {title:win.tr("Animação");accent:win.accent;Layout.fillWidth:true}
    ThemeCheck {objectName:"navigationIconMotionToggle";accent:win.accent;surface:win.surface;text:win.tr("Animar ícones da navegação");checked:win.navigationIconMotion;onToggled:win.navigationIconMotion=checked}
    ThemeCheck {accent:win.accent;surface:win.surface;text:win.tr("Reduzir movimento");checked:win.reducedMotion;onToggled:win.reducedMotion=checked}

    ThemeCombo {visible:false;objectName:"railModeCombo";accent:win.accent;surface:win.surface;base:win.base;model:[win.tr("Ocultar automaticamente"),win.tr("Sempre visível"),win.tr("Oculto")];currentIndex:win.railMode;onActivated:win.railMode=currentIndex;Layout.fillWidth:true}
    Label {text:win.tr("Duração da animação dos módulos")+": "+win.moduleAnimationMs+" ms";color:win.accent}
    MetalSlider {objectName:"moduleAnimationSlider";accent:win.accent;Layout.fillWidth:true;from:0;to:2500;stepSize:50;value:win.moduleAnimationMs;onMoved:win.moduleAnimationMs=Math.round(value/50)*50}
    Label {text:win.tr("0 desativa a animação. Valores maiores deixam a abertura e o fechamento mais lentos. Reduzir movimento também a desativa.");wrapMode:Text.Wrap;Layout.fillWidth:true;font.pixelSize:11}
    SettingsSection {title:win.tr("Navegação");accent:win.accent;Layout.fillWidth:true}
    Label {text:win.tr("Destinos opcionais da navegação inferior. Músicas, Artistas e Ajustes permanecem sempre visíveis.");wrapMode:Text.Wrap;Layout.fillWidth:true;font.pixelSize:11}
    ThemeCheck {objectName:"navigationPlaylistsToggle";accent:win.accent;surface:win.surface;text:win.tr("Mostrar Playlists");checked:win.navigationPlaylistsEnabled;onToggled:win.navigationPlaylistsEnabled=checked}
    ThemeCheck {objectName:"navigationLyricsToggle";accent:win.accent;surface:win.surface;text:win.tr("Mostrar Letras");checked:win.navigationLyricsEnabled;onToggled:win.navigationLyricsEnabled=checked}
    ThemeCheck {objectName:"navigationWavesToggle";accent:win.accent;surface:win.surface;text:win.tr("Mostrar Waves");checked:win.navigationWavesEnabled;onToggled:win.navigationWavesEnabled=checked}
    ThemeCheck {objectName:"navigationEqualizerToggle";accent:win.accent;surface:win.surface;text:win.tr("Mostrar Equalizador");checked:win.navigationEqualizerEnabled;onToggled:win.navigationEqualizerEnabled=checked}
    ThemeCheck {objectName:"navigationVisualizerToggle";accent:win.accent;surface:win.surface;text:win.tr("Mostrar Visualização");checked:win.navigationVisualizerEnabled;onToggled:win.navigationVisualizerEnabled=checked}
    SettingsSection {title:win.tr("Capas vizinhas");accent:win.accent;Layout.fillWidth:true}
    Label {text:win.tr("Opacidade das capas vizinhas")+": "+Math.round(win.neighborOpacity*100)+"%";color:win.accent}
    MetalSlider {objectName:"neighborOpacitySlider";accent:win.accent;Layout.fillWidth:true;from:0;to:100;stepSize:1;value:win.neighborOpacity*100;onMoved:win.neighborOpacity=value/100}
    SettingsSection {title:win.tr("Iluminação e movimento do fundo");accent:win.accent;Layout.fillWidth:true}
    ThemeCheck {objectName:"backgroundMotionToggle";enabled:!win.lite;accent:win.accent;surface:win.surface;text:win.tr("Movimento suave no fundo");checked:win.backgroundMotion;onToggled:win.backgroundMotion=checked}
    ThemeCombo {objectName:"backgroundEffectSelector";accent:win.accent;surface:win.surface;base:win.base;model:[win.tr("Estático (sem animação)"),win.tr("Movimento anterior (rollback)"),win.tr("Luz anterior (rollback)"),win.tr("Raios e água em movimento")];currentIndex:win.backgroundEffect;enabled:!win.lite;onActivated:win.backgroundEffect=currentIndex;Layout.fillWidth:true}
    SettingsSection {title:win.tr("Tema");accent:win.accent;Layout.fillWidth:true}
    ThemeCombo {objectName:"themeSelector";accent:win.accent;surface:win.surface;base:win.base;model:win.themeNames;currentIndex:win.themeIds.indexOf(win.theme);onActivated:win.theme=win.themeIds[currentIndex];Layout.fillWidth:true}
    SettingsSection {title:win.tr("Proporção e leitura");accent:win.accent;Layout.fillWidth:true}
    SettingsSection {title:win.tr("Modo de layout");accent:win.accent;Layout.fillWidth:true}
    ThemeCombo {objectName:"layoutModeSelector";Accessible.name:win.tr("Modo de layout");accent:win.accent;surface:win.surface;base:win.base;model:["Adaptive","Desktop","Mobile"];currentIndex:win.layoutMode;onActivated:function(index){win.layoutMode=index};Layout.fillWidth:true}
    Label {text:win.tr("Escala da interface: ")+Math.round(win.uiScale*100)+"%"}
    ThemeCombo {objectName:"scaleSelector";accent:win.accent;surface:win.surface;base:win.base;model:win.scaleChoices.map(value=>value+"%");currentIndex:Math.max(0,Math.round((win.uiScale*100-100)/25));onActivated:win.fitScale(win.scaleChoices[currentIndex]);Layout.fillWidth:true}

    Label {text:win.tr("Passos de 25%. A escala do Sonar respeita o espaço da tela. Ctrl+0 restaura a apresentação atual para 100%.");font.pixelSize:11;wrapMode:Text.Wrap;Layout.fillWidth:true}
    SettingsSection {title:win.tr("Cores personalizadas");accent:win.accent;Layout.fillWidth:true}
    ThemeCheck {objectName:"customThemeToggle";accent:win.accent;surface:win.surface;text:win.tr("Usar cores personalizadas");checked:win.customTheme.enabled;onToggled:win.enableCustomTheme(checked)}
    MetalButton {objectName:"editCustomThemeButton";text:win.tr("Ajustar cores");implicitWidth:180;accent:win.accent;onClicked:{preferences.close();themeEditor.open()}}




      }
      ColumnLayout {visible:preferences.section===2;Layout.fillWidth:true;spacing:12
    SettingsSection {title:win.tr("Pastas monitoradas");accent:win.accent;Layout.fillWidth:true;visible:!win.demoMode}
    Label {text:win.tr("Remover uma pasta interrompe seu acompanhamento; músicas e favoritos são mantidos.");visible:!win.demoMode;font.pixelSize:11;wrapMode:Text.Wrap;Layout.fillWidth:true}
    Repeater {model:catalog.folders
     RowLayout {required property string modelData;Layout.fillWidth:true
      Label {text:modelData;elide:Text.ElideMiddle;Layout.fillWidth:true;DesktopToolTip.visible:folderHover.hovered;DesktopToolTip.text:modelData;HoverHandler {id:folderHover}}
      MetalButton {goldFinish:win.goldTheme;text:"−";accent:win.accent;enabled:!catalog.scanning;Accessible.name:win.tr("Remover pasta cadastrada");onClicked:catalog.removeFolder(parent.modelData)}
     }
    }
    RowLayout {visible:!win.demoMode
     MetalButton {goldFinish:win.goldTheme;text:win.tr("Adicionar pasta");implicitWidth:135;accent:win.accent;enabled:!catalog.scanning;onClicked:win.importFolder()}
     MetalButton {goldFinish:win.goldTheme;objectName:"rescanLibraryButton";text:win.tr("Atualizar biblioteca");implicitWidth:160;accent:win.accent;enabled:!catalog.scanning&&catalog.folders.length>0;onClicked:catalog.rescanFolders()}
    }

      }
      ColumnLayout {visible:preferences.section===2;Layout.fillWidth:true;spacing:12
    SettingsSection {title:win.tr("Letras");accent:win.accent;Layout.fillWidth:true}
    Label {text:win.tr("O modo local procura letras embutidas e arquivos locais. Use o botão em Letras para alternar para a busca online.");wrapMode:Text.Wrap;Layout.fillWidth:true;font.pixelSize:12}
    SettingsSection {title:win.tr("Letras sobre a visualização");accent:win.accent;Layout.fillWidth:true}
    Label {text:win.tr("Escolha o slot onde as legendas aparecem sobre o visualizador. Padrão: parcial no inferior centralizado, completa no meio esquerdo.");wrapMode:Text.Wrap;Layout.fillWidth:true;font.pixelSize:11}
    Grid {columns:3;rowSpacing:4;columnSpacing:4
     Repeater {model:[{glyph:"↖",name:"Canto superior esquerdo"},{glyph:"↑",name:"Topo central"},{glyph:"↗",name:"Canto superior direito"},{glyph:"←",name:"Meio esquerdo"},{glyph:"·",name:"Meio centro"},{glyph:"→",name:"Meio direito"},{glyph:"↙",name:"Canto inferior esquerdo"},{glyph:"↓",name:"Centro inferior"},{glyph:"↘",name:"Canto inferior direito"}]
      MetalButton {required property var modelData;required property int index;objectName:"visualLyricsPosition"+index;text:modelData.glyph;accent:win.accent;goldFinish:win.goldTheme;lit:win.visualLyricsPosition===index;implicitWidth:64;implicitHeight:38;Accessible.name:win.tr(modelData.name);DesktopToolTip.visible:hovered;DesktopToolTip.text:win.tr(modelData.name);onClicked:{win.visualLyricsPosition=index;win.visualLyricsPositionUserSet=true}}
     }
    }
      }
      ColumnLayout {visible:preferences.section===4;Layout.fillWidth:true;spacing:12
    SettingsSection {title:win.tr("Posição e abertura");accent:win.accent;Layout.fillWidth:true}
    Label {text:win.tr("Modo Jogo (L)");color:win.accent;font.bold:true;Layout.topMargin:12}
    ThemeCombo {objectName:"gameCornerSelector";Layout.fillWidth:true;accent:win.accent;surface:win.surface;base:win.base;model:win.gameCornerNames;currentIndex:win.gameCorner;onActivated:win.gameCorner=currentIndex}
    Label {text:win.tr("Abrir controles do L");color:win.palette.text}
    ThemeCombo {objectName:"gameOpenActionSelector";Layout.fillWidth:true;accent:win.accent;surface:win.surface;base:win.base;model:[win.tr("Ao passar o mouse"),win.tr("Ao clicar")];currentIndex:win.gameOpenAction;onActivated:win.gameOpenAction=currentIndex}
    SettingsSection {title:win.tr("Painéis e informações");accent:win.accent;Layout.fillWidth:true}
    Label {text:win.tr("Painel do modo L");color:win.palette.text}
    ThemeCombo {objectName:"gameInfoSelector";Layout.fillWidth:true;accent:win.accent;surface:win.surface;base:win.base;model:[win.tr("Nada"),win.tr("Letras"),win.tr("A seguir")];currentIndex:win.gameInfoMode;onActivated:win.gameInfoMode=currentIndex}
    ThemeCombo {objectName:"gameBackgroundSelector";Layout.fillWidth:true;accent:win.accent;surface:win.surface;base:win.base;model:[win.tr("Fundo em degradê"),win.tr("Fundo transparente"),win.tr("Fundo sólido")];currentIndex:win.gameInfoBackground;onActivated:win.gameInfoBackground=currentIndex}
    ThemeCheck {objectName:"gameThreeLinesToggle";accent:win.accent;surface:win.surface;text:win.tr("Mostrar somente três linhas da letra");checked:win.gameThreeLines;onToggled:win.gameThreeLines=checked}
    Label {text:win.tr("No círculo: arraste para mover. O painel de texto aceita o mouse para rolagem; escolha Nada para liberar essa área ao jogo.");wrapMode:Text.Wrap;Layout.fillWidth:true;font.pixelSize:11}
    MetalButton {objectName:"enterGameModeButton";text:win.tr("Entrar no modo L");implicitWidth:180;accent:win.accent;onClicked:{preferences.close();win.enterGameMode()}}

      }
      ColumnLayout {visible:preferences.section===5;Layout.fillWidth:true;spacing:16
    Label {text:"SONAR MODERN";color:win.accent;font.bold:true;font.pixelSize:20}
    Label {text:win.tr("Versão")+" "+desktop.version}
    Label {objectName:"manifestoClue";text:win.tr("Your music. Your rules.");wrapMode:Text.Wrap;Layout.fillWidth:true;activeFocusOnTab:true;font.underline:clueHover.hovered
     Accessible.role:Accessible.Button;Accessible.name:text;Accessible.onPressAction:preferences.manifestoClue()
     Keys.onReturnPressed:preferences.manifestoClue();Keys.onSpacePressed:preferences.manifestoClue()
     HoverHandler {id:clueHover;cursorShape:Qt.PointingHandCursor}
     TapHandler {onTapped:preferences.manifestoClue()}
     DesktopToolTip.visible:clueHover.hovered;DesktopToolTip.text:win.tr("Algumas ideias merecem mais de um clique.")
    }
    MetalButton {objectName:"aboutButton";text:win.tr("About");accent:win.accent;goldFinish:win.goldTheme;implicitWidth:140;onClicked:aboutWindow.open()}
    SettingsSection {title:win.tr("Dados e restauração");accent:win.accent;Layout.fillWidth:true}
    MetalButton {goldFinish:win.goldTheme;accent:win.accent;objectName:"factoryResetButton";text:win.tr("Restaurar modo de fábrica");implicitWidth:240;onClicked:{preferences.hide();factoryConfirm.open()}}
      }
     }
    }

   }
   SquircleBorder {objectName:"settingsBorder";anchors.fill:parent;ink:win.accent;strokeWidth:2;radii:[24,24,24,24];renderScale:preferences.contentScale*Screen.devicePixelRatio;z:10}

  }
 }
 ThemeEditor {id:themeEditor;player:win;parent:Overlay.overlay;scale:win.uiScale;anchors.centerIn:parent}
 PresetBrowser {id:presetBrowser;objectName:"presetBrowser";player:win;view:visualizationLoader.item;parent:Overlay.overlay;scale:win.uiScale;anchors.centerIn:parent}
 Dialog {
  palette:win.palette
  id:playlistNameDialog;objectName:"playlistNameDialog";parent:Overlay.overlay;scale:win.uiScale;anchors.centerIn:parent;modal:true;width:Math.min(420,ui.width-20)
  property bool renaming:false
  property string errorText:""
  title:renaming?win.tr("Renomear playlist"):win.tr("Nova playlist")
  function submit(){let ok=renaming?catalog.renamePlaylist(playlistName.text):catalog.createPlaylist(playlistName.text,copyPlaylist.checked);if(ok)close();else errorText=win.tr("Escolha um nome único, com até 120 caracteres.")}
  onOpened:{errorText="";playlistName.text=renaming?catalog.playlistNames[catalog.activePlaylistIndex]:"";copyPlaylist.checked=false;playlistName.forceActiveFocus()}
  background:SquircleSurface {color:win.themeRoles.menu;border.color:win.themeRoles.border;radius:desktop.fullSquircle?12:4}
  ColumnLayout {width:parent.width
   TextField {id:playlistName;objectName:"playlistNameField";Layout.fillWidth:true;maximumLength:120;color:win.palette.text;placeholderText:win.tr("Nome da playlist");onAccepted:playlistNameDialog.submit();background:SquircleSurface {color:win.base;border.color:win.accent;radius:desktop.fullSquircle?12:3}}
   ThemeCheck {id:copyPlaylist;accent:win.accent;surface:win.surface;visible:!playlistNameDialog.renaming;text:win.tr("Copiar músicas da playlist atual")}
   Label {text:playlistNameDialog.errorText;visible:text!=="";color:"#ffb08e";Layout.fillWidth:true;wrapMode:Text.Wrap}
  }
  footer:RowLayout {
   Item {Layout.fillWidth:true}
   MetalButton {text:win.tr("Cancelar");implicitWidth:100;accent:win.accent;goldFinish:win.goldTheme;onClicked:playlistNameDialog.close()}
   MetalButton {text:win.tr("Salvar");implicitWidth:100;accent:win.accent;goldFinish:win.goldTheme;onClicked:playlistNameDialog.submit()}
  }
 }
 Dialog {
  palette:win.palette
  id:deletePlaylistDialog;parent:Overlay.overlay;scale:win.uiScale;anchors.centerIn:parent;modal:true;implicitWidth:Math.max(300,Math.min(420,ui.width-20));contentWidth:implicitWidth-leftPadding-rightPadding;title:win.tr("Excluir playlist?")
  background:SquircleSurface {color:win.themeRoles.menu;border.color:win.themeRoles.border;radius:desktop.fullSquircle?12:4}
  Component.onCompleted:if("popupType" in deletePlaylistDialog)deletePlaylistDialog.popupType=Popup.Window
  contentItem:Label {text:win.tr("A biblioteca, os favoritos e os arquivos serão mantidos.");color:win.palette.text;wrapMode:Text.Wrap}
  footer:DialogButtonBox {
   MetalButton {text:win.tr("Sim");implicitWidth:90;accent:win.accent;goldFinish:win.goldTheme;DialogButtonBox.buttonRole:DialogButtonBox.AcceptRole}
   MetalButton {text:win.tr("Não");implicitWidth:90;accent:win.accent;goldFinish:win.goldTheme;DialogButtonBox.buttonRole:DialogButtonBox.RejectRole}
   onAccepted:deletePlaylistDialog.accept();onRejected:deletePlaylistDialog.reject()
  }
  onAccepted:catalog.deletePlaylist()
 }
 Dialog {
  palette:win.palette
   id:factoryConfirm;objectName:"factoryConfirm";implicitWidth:480;parent:Overlay.overlay;scale:win.uiScale;title:win.tr("Restaurar modo de fábrica?");transformOrigin:Popup.TopLeft;x:(win.width-width*scale)/2;y:(win.height-height*scale)/2;modal:true
  background:SquircleSurface {color:win.themeRoles.menu;border.color:win.themeRoles.border;radius:desktop.fullSquircle?12:4}
  footer:DialogButtonBox {
   MetalButton {goldFinish:win.goldTheme;text:win.tr("OK");implicitWidth:100;accent:win.accent;DialogButtonBox.buttonRole:DialogButtonBox.AcceptRole}
   MetalButton {goldFinish:win.goldTheme;text:win.tr("Cancelar");implicitWidth:100;accent:win.accent;DialogButtonBox.buttonRole:DialogButtonBox.RejectRole}
   onAccepted:factoryConfirm.accept();onRejected:factoryConfirm.reject()
  }
  contentItem:Label {wrapMode:Text.Wrap;text:win.tr("Restaura preferências e ordem inicial, recoloca o catálogo\nna playlist e limpa os favoritos, inclusive os salvos.\nA biblioteca, as pastas e os arquivos são mantidos.")}
  onAccepted:win.restoreFactory()
 }
 Dialog {
  palette:win.palette
  id:addTracks;parent:Overlay.overlay;scale:win.uiScale;title:win.tr("Adicionar à playlist · demonstração");transformOrigin:Popup.TopLeft;x:(win.width-width*scale)/2;y:(win.height-height*scale)/2;modal:true
  background:SquircleSurface {color:win.themeRoles.menu;border.color:win.themeRoles.border;radius:desktop.fullSquircle?12:4}
  footer:DialogButtonBox {
   MetalButton {goldFinish:win.goldTheme;text:win.tr("Fechar");implicitWidth:100;accent:win.accent;DialogButtonBox.buttonRole:DialogButtonBox.RejectRole}
   onAccepted:addTracks.accept();onRejected:addTracks.reject()
  }
  ColumnLayout {
   Label {text:win.tr("Selecione uma faixa do catálogo simulado.\nImportação de arquivos e pastas recursivas: Fase 3.")}
   Repeater {objectName:"demoTracksRepeater";model:win.demoMode&&addTracks.visible?win.allTracks:[]
    CheckBox {required property var modelData;text:modelData.title;checked:modelData.inPlaylist;onToggled:catalog.setInPlaylist(modelData.id,checked)}
   }
  }
 }
 RowLayout {
  id:legacyWorkspace;visible:false
  anchors.top:titleBar.bottom;anchors.bottom:parent.bottom;anchors.left:parent.left;anchors.right:parent.right;anchors.margins:6;spacing:6
  ColumnLayout {
   objectName:"actionRail";property real animatedWidth:win.railMode===2?0:win.railMode===0&&!win.railHover?0:40;visible:animatedWidth>0.5
   Behavior on animatedWidth {NumberAnimation {duration:win.effectsEnabled?550:0;easing.type:Easing.InOutCubic}}
   Layout.preferredWidth:animatedWidth;Layout.minimumWidth:0;Layout.maximumWidth:animatedWidth;Layout.fillHeight:true;clip:true
   opacity:win.railMode!==2&&(win.railMode===1||win.railHover)?1:0;enabled:opacity>0.95;Behavior on opacity {NumberAnimation {duration:win.effectsEnabled?500:0;easing.type:Easing.InOutQuad}} spacing:6
   MetalButton {implicitHeight:win.compact?28:36;objectName:"statisticsSoon";symbol:"waves";goldFinish:win.goldTheme;text:"≋";accent:win.accent;onClicked:statisticsWindow.open();Accessible.name:win.tr("Estatísticas");DesktopToolTip.visible:hovered;DesktopToolTip.text:Accessible.name}
   MetalButton {implicitHeight:win.compact?28:36;goldFinish:win.goldTheme;objectName:"equalizerButton";text:"☷";visible:!win.compact&&!win.immersive;lit:win.eqOpen;accent:win.accent;onClicked:{let area=desktop.availableGeometry(win);win.eqOpen=!win.eqOpen;win.fitScaleInArea(win.uiScale*100,area)} DesktopToolTip.visible:hovered;DesktopToolTip.text:win.tr("Equalizador")}
   MetalButton {implicitHeight:win.compact?28:36;goldFinish:win.goldTheme;objectName:"lyricsButton";symbol:"lyrics";text:"♫";visible:!win.compact;lit:win.immersive?win.visualLyricsMode!==0:win.lyricsOpen;accent:win.accent;onClicked:{if(win.immersive)win.setVisualLyricsMode(win.visualLyricsMode===0?1:0);else{let area=desktop.availableGeometry(win);win.lyricsOpen=!win.lyricsOpen;win.fitScaleInArea(win.uiScale*100,area)}} DesktopToolTip.visible:hovered;DesktopToolTip.text:win.tr("Letras")}
   MetalButton {implicitHeight:win.compact?28:36;goldFinish:win.goldTheme;objectName:"visualModeButton";symbol:"visualizer";text:"▧";lit:win.immersive;accent:win.accent;onClicked:win.setMode(win.immersive?0:2);Accessible.name:win.tr("Visualização / normal (Ctrl+Shift+V)");DesktopToolTip.visible:hovered;DesktopToolTip.text:Accessible.name}
   Item {Layout.preferredHeight:0}
   MetalButton {implicitHeight:win.compact?28:36;objectName:"railAutoHide";goldFinish:win.goldTheme;text:"↔";lit:win.railMode===0;accent:win.accent;onClicked:win.railMode=win.railMode===0?1:0;Accessible.name:win.railMode===0?win.tr("Auto-hide: on"):win.tr("Auto-hide: off");DesktopToolTip.visible:hovered;DesktopToolTip.text:Accessible.name}
   MetalButton {implicitHeight:win.compact?28:36;goldFinish:win.goldTheme;objectName:"settingsButton";cornerRadii:win.fullSquircle?[12,12,12,12]:win.roundedWindow?[3,3,3,17]:[3,3,3,3];text:"⚙";accent:win.accent;onClicked:preferences.open();DesktopToolTip.visible:hovered;DesktopToolTip.text:win.tr("Preferências")}
  }
  SquircleSurface {
   id:modernEqualizer;objectName: "equalizerPanel"
   visible:false;clip:true;color:"transparent";border.color:"transparent";radius:0
   ColumnLayout {
    width:Math.min(430,parent.width-32);anchors.horizontalCenter:parent.horizontalCenter;anchors.verticalCenter:parent.verticalCenter;spacing:20
    ThemeCheck {objectName:"eqEnabled";accent:win.accent;surface:win.surface;text:win.tr("Equalizador ativo");checked:win.eqEnabled;onToggled:win.eqEnabled=checked}
    ThemeCombo {accent:win.accent;surface:win.surface;base:win.base;id:preset;objectName:"eqPreset";model:[win.tr("Flat"),"Rock","Vocal",win.tr("Graves"),win.tr("Agudos"),win.tr("Eletrônica")];Layout.fillWidth:true;onActivated:win.applyPreset(currentIndex)}
    Row {
     Layout.fillWidth:true;spacing:Math.max(1,(width-180)/9)
     Repeater {model:["60","170","310","600","1K","3K","6K","12K","14K","16K"]
      Column {required property string modelData;required property int index;width:18
       MetalSlider {accent:win.accent;orientation:Qt.Vertical;height:200;width:18;from:-12;to:12;objectName:"eqBand"+index;value:win.eqValues[index];onMoved:{let values=win.eqValues.slice();values[index]=value;win.eqValues=values} Behavior on value {NumberAnimation {duration:win.effectsEnabled?260:0;easing.type:Easing.InOutQuad}}}
       Text {text:parent.modelData;color:win.secondaryText;font.pixelSize:9;anchors.horizontalCenter:parent.horizontalCenter}
      }
     }
    }
    Label {text:win.tr("Pré-amplificação");color:win.secondaryText}
    MetalSlider {accent:win.accent;from:-12;to:12;value:win.preamp;onMoved:win.preamp=value;Layout.fillWidth:true;Behavior on value {NumberAnimation {duration:win.effectsEnabled?260:0}}}
    MetalButton {goldFinish:win.goldTheme;objectName:"eqReset";text:win.tr("Reset");implicitWidth:80;onClicked:{preset.currentIndex=0;win.applyPreset(0)}}
    Label {text:"−12 dB                  0                  +12 dB";color:win.secondaryText;font.pixelSize:10}
   }
  }
  ColumnLayout {
   Layout.fillWidth:true;Layout.minimumWidth:win.compact?0:700;Layout.fillHeight:true;spacing:6
   Label {objectName:"audioError";text:win.tr(audioEngine.error);visible:!win.demoMode&&text!=="";color:"#f5b099";wrapMode:Text.Wrap;Layout.fillWidth:true;font.pixelSize:12}
   ModernPlayback {
    id:modernPlayback
    appearance:win
    playback:playbackControls
    catalogSource:catalog
    availableArtworkWidth:modernShell.coreWidth
    onCollapseRequested:modernShell.collapsePlayer()
    // Only one transient overlay at a time: opening the volume or the playlist
    // popup closes the update panel (Settings is a page and stays unaffected).
    onExclusiveOverlayRequested:modernShell.updatePanelOpen=false
    Layout.fillWidth:true;Layout.preferredHeight:188;Layout.fillHeight:win.compact
    visible:!win.immersive
   }
   Item {
    id:visualizationViewport;objectName:"visualizationViewport"
    visible:win.modernVisualization;Layout.fillWidth:true;Layout.fillHeight:true
    readonly property var visCornerRadii:win.fullSquircle?[16,16,16,16]:[3,3,3,3]
    SquircleSurface {anchors.fill:parent;color:win.surface;radius:0;cornerRadii:visualizationViewport.visCornerRadii}
    // projectM fills the whole viewport, so it is clipped to the squircle; the
    // spectrum, lyrics and title keep inner margins and stay outside the clip.
    SquircleClip {
     anchors.fill:parent;maskingEnabled:true;cornerRadii:visualizationViewport.visCornerRadii
     Item {id:visualizerClipContent;anchors.fill:parent}
    }
    Spectrum {visible:win.visualizationMode===0||(visualizationLoader.item&&visualizationLoader.item.error!=="");simulated:win.demoMode;sourceLevels:audioEngine.spectrum;anchors.fill:parent;anchors.leftMargin:35;anchors.rightMargin:35;anchors.topMargin:130;anchors.bottomMargin:65;accent:win.accent;running:win.playing}
    Label {visible:visualizationLoader.item&&visualizationLoader.item.error!=="";text:visualizationLoader.item?win.tr(visualizationLoader.item.error):"";anchors.top:parent.top;anchors.topMargin:50;anchors.horizontalCenter:parent.horizontalCenter;color:win.accent}
    // Lyrics ride over the visualizer without being boxed into a cell: the
    // overlay spans the viewport safe area (small inset from the window
    // edges) and the chosen slot only orients the block - columns align the
    // text left/center/right, rows place it top/middle/bottom. Defaults
    // until the user picks a slot: partial behaves like movie subtitles
    // (bottom-center), full lyrics sit mid-left.
    Item {id:visualLyricsPlacement;objectName:"visualLyricsPlacement";z:1
     readonly property real safeX:Math.max(45,visualizationViewport.width*0.06)
     readonly property real safeW:Math.max(120,visualizationViewport.width-2*safeX)
     readonly property real safeY:60
     readonly property real safeH:Math.max(120,visualizationViewport.height-safeY-45)
     readonly property int lyricCol:win.visualLyricsPosition%3
     readonly property int lyricRow:Math.floor(win.visualLyricsPosition/3)
     readonly property bool lyricPartial:win.visualLyricsMode===1
     readonly property real boxH:lyricPartial?Math.min(130,safeH):safeH*0.82
     x:safeX;y:lyricRow===0?safeY:lyricRow===1?safeY+(safeH-boxH)/2:visualizationViewport.height-45-boxH;width:safeW;height:boxH
     visible:win.visualLyricsMode!==0&&localLyrics.lines.length>0
     VisualLyrics {anchors.fill:parent;objectName:"visualLyricsOverlay";lyrics:localLyrics;compact:visualLyricsPlacement.lyricPartial;alignment:visualLyricsPlacement.lyricCol;opacity:win.visualLyricsOpacity;accent:win.accent;emptyText:win.tr(localLyrics.message)||win.tr("Buscando letras…");unsyncedText:win.tr("Letra sem sincronização");recenterText:win.tr("Centralizar lyrics");fontScale:win.uiScale}
    }
    // Left-click over the visualizer advances to the next effect while
     // keeping the current auto/manual mode.
     TapHandler {acceptedButtons:Qt.LeftButton;onSingleTapped:win.advanceVisualPreset()}

   }
   SquircleSurface {
    id:modernCollection;objectName:"libraryPanel";visible:!win.compact&&!win.immersive;Layout.fillWidth:true;Layout.fillHeight:true;color:"transparent";border.color:"transparent";radius:0
    ColumnLayout {
     id:collectionLayout
     anchors.fill:parent;anchors.margins:5;spacing:4
     GridLayout {columns:modernCollection.width<620?4:5;columnSpacing:6;rowSpacing:8;Layout.fillWidth:true
      Repeater {model:[win.tr("Now Playing"),win.tr("Músicas · navegação"),win.tr("Favoritos"),win.tr("Histórico")]
       MetalButton {goldFinish:win.goldTheme;required property string modelData;required property int index;objectName:"libraryTab"+index;cornerRadii:win.fullSquircle?[12,12,12,12]:win.roundedWindow&&index===0?[16,3,3,3]:[3,3,3,3];text:modelData;Layout.fillWidth:true;Layout.minimumWidth:0;implicitWidth:modernCollection.width<620?94:110;lit:index===0&&win.nowPlayingPulse>0?win.nowPlayingPulse%2===1:win.tab===[0,1,2,4][index];accent:win.accent;onClicked:win.tab=[0,1,2,4][index]}
      }
      SonarSearchField {clearLabel:win.tr("Limpar pesquisa");Layout.columnSpan:modernCollection.width<620?4:1;objectName:"searchField";id:search;onTextChanged:if(!win.restoringBrowser){win.selectedIds=[];win.selectedId="";win.selectionAnchor=""} Layout.fillWidth:true;Layout.minimumWidth:100;Layout.preferredWidth:150;Layout.preferredHeight:29;placeholderText:win.tr("Pesquisar…");placeholderTextColor:win.secondaryText;selectionColor:win.accent;selectedTextColor:win.themeRoles.accentText;color:win.primaryText;font.pixelSize:12;background:SquircleSurface {color:win.surface;border.color:Qt.rgba(win.accent.r,win.accent.g,win.accent.b,.25);cornerRadii:win.fullSquircle?[12,12,12,12]:win.roundedWindow?[3,14,3,3]:[3,3,3,3]}}
     }
     ListView {
      objectName:"trackList";id:trackList;Layout.fillWidth:true;Layout.fillHeight:true;clip:true;model:displayedRows;spacing:1
      property var displayedRows: []
      Keys.onReturnPressed:event=>{let track=win.rows.find(t=>t.id===win.selectedId);if(track)win.start(track);event.accepted=true}
      Keys.onEnterPressed:event=>{let track=win.rows.find(t=>t.id===win.selectedId);if(track)win.start(track);event.accepted=true}
      Keys.onUpPressed:event=>{win.moveSelection(-1);event.accepted=true}
      Keys.onDownPressed:event=>{win.moveSelection(1);event.accepted=true}
      property string pendingPlayingId:""
      onVisibleChanged:if(visible)Qt.callLater(revealPlayingTrack)
      function revealPlayingTrack(){
       if(!visible||win.compact||win.immersive||win.tab!==0||!pendingPlayingId)return
       let index=catalog.indexOfTrack(displayedRows,win.current.id)
       if(index>=0){forceLayout();positionViewAtIndex(index,ListView.Center);pendingPlayingId=""}
      }

      readonly property real rowExtent:73
      property int refreshRevision:0
      function rowKey(t){return t.historyKey!==undefined?"h"+t.historyKey:t.id}
      function captureState(){const y=contentY-originY,top=Math.max(0,Math.floor(y/rowExtent));return {y:y,anchor:top<displayedRows.length?rowKey(displayedRows[top]):"",offset:y-top*rowExtent}}
      function replaceRows(next){
       const saved=win.pendingBrowserState||captureState();win.pendingBrowserState=null
       const oldY=saved.y,anchor=saved.anchor,offset=saved.offset,revision=++refreshRevision
       displayedRows=next;forceLayout()
       const index=next.findIndex(t=>rowKey(t)===anchor),relative=index>=0?index*rowExtent+offset:oldY
       function restore(){if(revision!==trackList.refreshRevision)return;trackList.forceLayout();trackList.contentY=Math.max(trackList.originY,Math.min(Math.max(trackList.originY,trackList.contentHeight-trackList.height+trackList.originY),trackList.originY+relative))}
       restore();Qt.callLater(function(){if(!trackList.moving)restore();trackList.revealPlayingTrack()})
      }
      Timer {interval:150;repeat:true;running:win.visible&&trackList.visible
       property string lastIds:""
       onTriggered:{let first=Math.max(0,Math.floor((trackList.contentY-trackList.originY)/trackList.rowExtent));let ids=win.rows.slice(first,first+Math.ceil(trackList.height/trackList.rowExtent)+4).map(t=>t.id);let key=ids.join("|");if(key!==lastIds){lastIds=key;catalog.prioritizeMetadata(ids)}}
      }
      Component.onCompleted:replaceRows(win.rows)
      Connections {target:win;function onRowsChanged(){trackList.replaceRows(win.rows)}}
      ScrollBar.vertical:OverflowScrollBar {palette.mid:win.accent;palette.dark:win.accent;id:listScroll;objectName:"playlistScroll";width:12}
      Timer {interval:35;repeat:true;running:win.dragId!=="";onTriggered:{let dy=win.dragY<30?-12:win.dragY>trackList.height-30?12:0;trackList.contentY=Math.max(0,Math.min(Math.max(0,trackList.contentHeight-trackList.height),trackList.contentY+dy));win.dropIndex=trackList.indexAt(5,win.dragY+trackList.contentY)}}
      delegate:SquircleSurface {
       id:trackRow;radius:win.fullSquircle?10:0;required property var modelData;required property int index
       width:trackList.width-14;height:72
       border.width:win.dragId!==""&&win.dropIndex===index?1:0;border.color:win.accent
       property bool isPlaying:win.playing&&win.current.id===modelData.id
       property real pulseAlpha:0.28
       color:hover.hovered?win.themeRoles.hover:Qt.rgba(win.surface.r,win.surface.g,win.surface.b,index%2?.32:.15)
       SquircleSurface {objectName:"playingHighlight-"+trackRow.modelData.id;radius:win.fullSquircle?10:0;anchors.fill:parent;color:win.lite?win.themeRoles.selection:win.accent;opacity:trackRow.isPlaying?(win.lite?1:trackRow.pulseAlpha):win.isSelected(trackRow.modelData.id)?(win.lite?1:.24):0}
       SequentialAnimation on pulseAlpha {
        running:win.effectsEnabled&&trackRow.isPlaying&&trackRow.visible&&win.visible;loops:Animation.Infinite
        NumberAnimation {from:0.28;to:0.13;duration:win.effectsEnabled?850:0;easing.type:Easing.InOutSine}
        NumberAnimation {from:0.13;to:0.28;duration:win.effectsEnabled?850:0;easing.type:Easing.InOutSine}
       }
       HoverHandler {id:hover}
        // preventStealing:false lets the ListView steal touch drags so the track
        // list flick-scrolls like the artists/playlists lists; mouse gestures are
        // unaffected (left-drag still reorders, right-click still opens the menu).
       MouseArea {
        anchors.fill:parent;preventStealing:false;acceptedButtons:Qt.LeftButton|Qt.RightButton
        property real pressY:0
        onPressed:mouse=>{pressY=mouse.y;trackList.forceActiveFocus();if(mouse.button===Qt.LeftButton||!win.selectedIds.includes(trackRow.modelData.id))win.selectTrack(trackRow.modelData.id,mouse.modifiers)}
        onClicked:mouse=>{if(mouse.button===Qt.RightButton)trackContextMenu.popup()}
        onPositionChanged:mouse=>{
         if(!(pressedButtons&Qt.LeftButton)||win.tab!==0||search.text!==""||(mouse.modifiers&(Qt.ControlModifier|Qt.ShiftModifier)))return
         if(win.dragId===""&&Math.abs(mouse.y-pressY)>8)win.dragId=trackRow.modelData.id
         if(win.dragId!==""){win.dragY=mapToItem(trackList,mouse.x,mouse.y).y;win.dropIndex=trackList.indexAt(5,win.dragY+trackList.contentY)}
        }
        onReleased:mouse=>{
         if(win.dragId!==""){
          let point=mapToItem(trackList,mouse.x,mouse.y);let target=trackList.indexAt(5,point.y+trackList.contentY)
          if(target>=0 && (point.y+trackList.contentY)%73>36)target++
          let sourceId=win.dragId;let beforeId=target>=0&&target<win.rows.length?win.rows[target].id:""
          win.dropTrack(sourceId,beforeId)
         }
        }
        onCanceled:{win.dragId="";win.dropIndex=-1}
        onDoubleClicked:win.start(trackRow.modelData)
       }
       RowLayout {
        anchors.fill:parent;spacing:0
        Rectangle {Layout.preferredWidth:42;Layout.preferredHeight:42;Layout.leftMargin:10;radius:6;color:Qt.rgba(win.accent.r,win.accent.g,win.accent.b,0.12)
         Image {id:rowArtwork;objectName:"artwork-"+trackRow.modelData.id;anchors.fill:parent;source:trackRow.modelData.artworkKey&&trackRow.modelData.fileUrl?"image://artwork/"+trackRow.modelData.artworkKey : trackRow.modelData.cover||"";fillMode:Image.PreserveAspectCrop;asynchronous:true;mipmap:true}
         Text {anchors.centerIn:parent;visible:rowArtwork.status!==Image.Ready||rowArtwork.implicitWidth<=1;text:trackRow.isPlaying?"▶":"♫";color:win.accent;font.pixelSize:18}
        }
        ColumnLayout {Layout.fillWidth:true;Layout.minimumWidth:0;Layout.leftMargin:16;spacing:5
         Label {objectName:"trackText-"+trackRow.modelData.id;text:trackRow.modelData.title;textFormat:Text.PlainText;Layout.fillWidth:true;elide:Text.ElideRight;color:win.primaryText;font.pixelSize:13;font.bold:true}
         Label {text:win.artistText(trackRow.modelData.artist)+(trackRow.modelData.album?" · "+trackRow.modelData.album:"");textFormat:Text.PlainText;Layout.fillWidth:true;elide:Text.ElideRight;color:win.secondaryText;font.pixelSize:10}
        }
        Label {text:trackRow.modelData.seconds>0?win.time(trackRow.modelData.seconds):"—";horizontalAlignment:Text.AlignRight;color:win.secondaryText;font.pixelSize:12;rightPadding:5}
        Item {Layout.preferredWidth:28;Layout.fillHeight:true
         ToolButton {anchors.centerIn:parent;width:parent.width;height:28;text:trackRow.modelData.favorite?"★":"☆";visible:trackRow.modelData.favorite||hover.hovered||activeFocus;hoverEnabled:true;padding:0
          background:SquircleSurface {radius:8;color:parent.down?win.themeRoles.pressed:parent.hovered||parent.visualFocus?win.themeRoles.hover:"transparent"}
          contentItem:Text {text:parent.text;color:win.accent;font.pixelSize:19;horizontalAlignment:Text.AlignHCenter;verticalAlignment:Text.AlignVCenter}
          objectName: "favorite-"+trackRow.modelData.id
          onClicked:catalog.toggleFavorite(trackRow.modelData.id)
          Accessible.name:trackRow.modelData.favorite?win.tr("Remover dos favoritos"):win.tr("Adicionar aos favoritos")
          DesktopToolTip.visible:hovered;DesktopToolTip.text:Accessible.name
         }
        }
       }
      }
      Label {anchors.centerIn:parent;visible:trackList.count===0;text:win.tab===3?win.tr("Marque o coração para adicionar a Gostei."):win.tab===2?win.tr("Marque uma estrela para adicionar favoritos.\nNenhum favorito corresponde à pesquisa."):win.tr("Adicione arquivos com o botão + ou ajuste a pesquisa.");color:win.secondaryText;horizontalAlignment:Text.AlignHCenter}
     }
     Label {text:win.tr("Carregando biblioteca…");visible:!catalog.libraryReady;color:win.accent}
     RowLayout {visible:catalog.storageError!=="";Layout.fillWidth:true
      Label {text:win.tr(catalog.storageError);wrapMode:Text.Wrap;color:"#ffb08e";Layout.fillWidth:true}
      MetalButton {goldFinish:win.goldTheme;text:win.tr("Tentar salvar");implicitWidth:100;visible:catalog.storageWritable;onClicked:catalog.retrySave()}
     }
     Label {text:win.tr("Salvando biblioteca…");visible:catalog.saving;color:win.accent;font.pixelSize:11}
     Label {text:win.tr("Adicionando músicas…");visible:catalog.scanning;color:win.accent;font.pixelSize:11}
     Label {text:win.tr(catalog.metadataPending===1?"Lendo metadados… %1 arquivo restante":"Lendo metadados… %1 arquivos restantes").arg(catalog.metadataPending);visible:catalog.metadataPending>0;color:win.accent;font.pixelSize:11;Layout.fillWidth:true}
     Label {text:win.saveMessage;visible:text!=="";color:win.accent;font.pixelSize:11;elide:Text.ElideMiddle;Layout.fillWidth:true}
     RowLayout {
      id:collectionTools;objectName:"playlistTools";Layout.fillWidth:true
      parent:modernShell.collectionToolsHost
      anchors.fill:parent;anchors.margins:5
      MetalButton {goldFinish:win.goldTheme;accent:win.accent;objectName:"addPlaylistButton";cornerRadii:win.fullSquircle?[12,12,12,12]:win.roundedWindow?[3,3,3,14]:[3,3,3,3];text:"+";onClicked:win.demoMode?addTracks.open():addMenu.open();DesktopToolTip.visible:hovered;DesktopToolTip.text:win.tr("Adicionar músicas, pasta ou playlist")
       ThemeMenu { roles:win.themeRoles;scale:win.uiScale;accent:win.accent;surface:win.surface;objectName:"addMenu";id:addMenu
        ThemeMenuItem {accent:win.accent;surface:win.surface;objectName:"addFilesAction";text:win.tr("Adicionar músicas…");enabled:!catalog.scanning;onTriggered:win.importAudio()}
        ThemeMenuItem {accent:win.accent;surface:win.surface;text:win.tr("Adicionar pasta e subpastas…");enabled:!catalog.scanning;onTriggered:win.importFolder()}
        ThemeMenuItem {objectName:"importPlaylistAction";accent:win.accent;surface:win.surface;text:win.tr("Adicionar playlist…");enabled:!catalog.scanning;onTriggered:win.importPlaylist()}
        MenuSeparator {}
        ThemeMenuItem {objectName:"newNamedPlaylist";text:win.tr("Nova playlist…");enabled:!catalog.scanning;onTriggered:{playlistNameDialog.renaming=false;playlistNameDialog.open()}}
        ThemeMenuItem {objectName:"renameNamedPlaylist";text:win.tr("Renomear playlist…");enabled:!catalog.scanning;onTriggered:{playlistNameDialog.renaming=true;playlistNameDialog.open()}}
        ThemeMenuItem {objectName:"deleteNamedPlaylist";text:win.tr("Excluir playlist…");enabled:!catalog.scanning&&catalog.playlistNames.length>1;onTriggered:deletePlaylistDialog.open()}

       }
      }
      MetalButton {goldFinish:win.goldTheme;accent:win.accent;objectName:"removePlaylistButton";text:"−";enabled:!catalog.scanning;onClicked:removeMenu.open();DesktopToolTip.visible:hovered;DesktopToolTip.text:win.tr(win.tab===1?"Remover da biblioteca":"Remover da lista atual")
       ThemeMenu { roles:win.themeRoles;scale:win.uiScale;accent:win.accent;surface:win.surface;id:removeMenu;objectName:"removeTracksMenu"
        ThemeMenuItem {accent:win.accent;surface:win.surface;objectName:"removeSelectedAction";text:win.tr("Remover selecionadas (")+(win.selectedIds.length||Number(win.selectedId!==""))+")";enabled:win.selectedIds.length>0||win.selectedId!=="";onTriggered:win.removeSelected()}
        ThemeMenuItem {accent:win.accent;surface:win.surface;text:win.tr("Remover tudo da playlist…");enabled:win.tab===0&&!catalog.scanning;onTriggered:clearPlaylistConfirm.open()}
       }
      }
      MetalButton {goldFinish:win.goldTheme;objectName:"orderPlaylistButton";DesktopToolTip.visible:hovered;DesktopToolTip.text:search.text===""?win.tr("Arraste para reordenar · Ctrl/Shift para selecionar"):win.tr("Limpe a pesquisa para arrastar");text:win.tr("Ordenar");implicitWidth:80;onClicked:orderMenu.open()
       ThemeMenu { roles:win.themeRoles;scale:win.uiScale;accent:win.accent;surface:win.surface;id:orderMenu
        Repeater {model:[win.tr("Ordem manual"),win.tr("Título"),win.tr("Artista"),win.tr("Álbum"),win.tr("Duração"),win.tr("Artista → Ano → Álbum → Nº da faixa → Título (padrão)"),win.tr("Artista → Título")]
         ThemeMenuItem {accent:win.accent;surface:win.surface;required property string modelData;required property int index;text:modelData;checkable:true;checked:win.sortColumn===index;onTriggered:win.sortColumn=index}
        }
        ThemeMenuItem {objectName:"sortTracksMostPlayed";visible:win.tab===1;text:win.tr("Mais tocadas");checkable:true;checked:win.sortColumn===7;onTriggered:win.sortColumn=7}
        ThemeMenuItem {objectName:"sortTracksLeastPlayed";visible:win.tab===1;text:win.tr("Menos tocadas");checkable:true;checked:win.sortColumn===8;onTriggered:win.sortColumn=8}
        MenuSeparator {}
        ThemeMenuItem {accent:win.accent;surface:win.surface;text:win.ascending?win.tr("Decrescente"):win.tr("Crescente");onTriggered:win.ascending=!win.ascending}
       }
      }
      MetalButton {goldFinish:win.goldTheme;objectName:"sortDirection";text:win.ascending?"↑":"↓";enabled:!win.sortingByPlays;implicitWidth:36;accent:win.accent;onClicked:win.ascending=!win.ascending;DesktopToolTip.visible:hovered;DesktopToolTip.text:win.ascending?win.tr("Crescente"):win.tr("Decrescente");Accessible.name:DesktopToolTip.text}
      MetalButton {goldFinish:win.goldTheme;objectName:"savePlaylistButton";text:win.tr("Salvar");implicitWidth:60;onClicked:{
       let result=desktop.savePlaylist(catalog.filteredTracks(0,"",0,true))
       if(result.status==="saved")win.saveMessage=win.tr("Playlist salva: ")+result.path
       else if(result.status==="error")win.saveMessage=win.tr("Não foi possível salvar: ")+win.tr(result.message)
      } DesktopToolTip.visible:hovered;DesktopToolTip.text:win.tr("Salvar playlist Sonar, M3U ou M3U8")}
      Item {Layout.fillWidth:true;Layout.minimumWidth:0;implicitWidth:40;implicitHeight:20}

      Label {Layout.maximumWidth:modernCollection.width<560?90:180;elide:Text.ElideRight;text:win.tr(win.rows.length===1?"%1 música":"%1 músicas").arg(win.rows.length)+"  |  "+win.playlistTime(catalog.totalSeconds(win.rows));color:win.secondaryText;font.pixelSize:11}
     }
    }
   }
  }
  SquircleSurface {
   id:modernWords;objectName: "lyricsPanel"
   property real animatedWidth: win.lyricsOpen&&!win.compact&&!win.immersive?Math.max(260,Math.min(win.lyricsWidth,ui.width-770-(win.eqOpen?211:0))):0
   Layout.preferredWidth:animatedWidth;Layout.fillHeight:true;clip:true;visible:animatedWidth>0;color:"transparent";border.color:"transparent";radius:0
   Behavior on animatedWidth {enabled:!win.resizingLyrics;NumberAnimation {duration:win.effectsEnabled?190:0;easing.type:Easing.InOutQuad}}
   MouseArea {
    visible:false;enabled:false;objectName:"lyricsResizeHandle";anchors.left:parent.left;anchors.top:parent.top;anchors.bottom:parent.bottom;width:8;z:10
    cursorShape:Qt.SplitHCursor;hoverEnabled:true;preventStealing:true
    property real startX:0;property real startWidth:0
    onPressed:mouse=>{startX=mapToItem(ui,mouse.x,mouse.y).x;startWidth=parent.width;win.resizingLyrics=true}
    onPositionChanged:mouse=>{if(pressed)win.resizeLyrics(startWidth+startX-mapToItem(ui,mouse.x,mouse.y).x)}
    onReleased:{win.resizingLyrics=false;settings.write("lyricsWidth",Math.round(win.lyricsWidth))}
    onCanceled:win.resizingLyrics=false
    onDoubleClicked:win.lyricsWidth=340
    Rectangle {anchors.centerIn:parent;width:2;height:Math.min(64,parent.height);radius:1;color:win.accent;opacity:parent.pressed?1:parent.containsMouse?0.8:0.35}
    DesktopToolTip.visible:containsMouse&&!pressed;DesktopToolTip.text:win.tr("Arraste para ajustar a largura das letras")
   }
   ColumnLayout {
    anchors.fill:parent;anchors.margins:10;spacing:8
    RowLayout {Layout.fillWidth:true
     Item {Layout.fillWidth:true}
     MetalButton {
      objectName:"lyricsSourceButton";implicitWidth:36;goldFinish:win.goldTheme;accent:win.accent
      readonly property bool local:localLyrics.sourceMode==="local"
      lit:localLyrics.sourceMode==="online";symbol:local?"localLyrics":"online"
      Accessible.name:local?win.tr("Letras locais — buscar online"):win.tr("Letras online — usar a letra local")
      enabled:!win.demoMode&&localLyrics.source.toString()!==""
      onClicked:localLyrics.sourceMode=localLyrics.sourceMode==="online"?"local":"online"
      DesktopToolTip.visible:hovered
      DesktopToolTip.text:local?win.tr("Letras locais — clique para buscar a letra desta faixa online."):win.tr("Letras online — alterne entre a busca online e a letra local desta faixa.")
     }
     MetalButton {goldFinish:win.goldTheme;objectName:"reloadLyricsButton";text:"↻";accent:win.accent;enabled:!win.demoMode&&localLyrics.source.toString()!=="";Accessible.name:win.tr("Buscar letras novamente");DesktopToolTip.visible:hovered;DesktopToolTip.text:win.tr("Buscar letras novamente");onClicked:localLyrics.reload()}
    }
    Label {text:win.current.title;textFormat:Text.PlainText;color:win.primaryText;font.bold:true;wrapMode:Text.Wrap;maximumLineCount:2;elide:Text.ElideRight;Layout.fillWidth:true}
    Label {text:win.artistText(win.current.artist);textFormat:Text.PlainText;color:win.secondaryText;elide:Text.ElideRight;Layout.fillWidth:true}

    Rectangle {Layout.fillWidth:true;height:1;color:win.themeRoles.divider}
    Label {
     objectName:"lyricsStatus";Layout.fillWidth:true;wrapMode:Text.Wrap;font.pixelSize:11;color:win.secondaryText;textFormat:Text.PlainText
     text:win.demoMode?win.tr("Letras disponíveis para músicas locais."):localLyrics.status==="loading"?win.tr("Carregando letras…"):localLyrics.status==="searching"?win.tr("Buscando letras no LRCLIB…"):localLyrics.status==="empty"?win.tr("Selecione uma música para ver as letras."):localLyrics.status==="missing"?(win.tr(localLyrics.message)||win.tr("Nenhuma letra encontrada.")):(localLyrics.status==="error"||localLyrics.status==="instrumental")?win.tr(localLyrics.message):localLyrics.synchronized?win.tr("Letra sincronizada · ")+localLyrics.fileName:win.tr("Letra sem sincronização · ")+localLyrics.fileName
    }
    ListView {
     id:lyricsList;objectName:"lyricsList";Layout.fillWidth:true;Layout.fillHeight:true;clip:true;spacing:8;boundsBehavior:Flickable.StopAtBounds
     model:localLyrics.lines
     property bool following:true
     function followCurrent(){if(following&&localLyrics.activeIndex>=0)positionViewAtIndex(localLyrics.activeIndex,ListView.Center)}
     onMovementStarted:following=false
     onVisibleChanged:if(visible)Qt.callLater(followCurrent)
     onModelChanged:{following=true;positionViewAtBeginning();Qt.callLater(followCurrent)}
     Connections {target:localLyrics;function onActiveIndexChanged(){lyricsList.followCurrent()}function onSourceChanged(){lyricsList.following=true}}
     ScrollBar.vertical:OverflowScrollBar {palette.mid:win.accent;palette.dark:win.accent;objectName:"lyricsScrollbar";onPressedChanged:if(pressed)lyricsList.following=false}
     delegate:Item {
      required property var modelData;required property int index
      objectName:"lyricLine"+index
      width:lyricsList.width-14;height:Math.max(16,lyricText.implicitHeight+8)
      Rectangle {anchors.fill:parent;color:win.accent;opacity:localLyrics.activeIndex===parent.index?0.12:0;radius:desktop.fullSquircle?12:3}
      Text {id:lyricText;anchors.left:parent.left;anchors.right:parent.right;anchors.verticalCenter:parent.verticalCenter;anchors.margins:4
       text:parent.modelData.text===""&&localLyrics.synchronized?"♪":parent.modelData.text;textFormat:Text.PlainText;wrapMode:Text.Wrap;font.pixelSize:13;lineHeight:1.3
       color:localLyrics.activeIndex===parent.index?win.accent:win.secondaryText;font.bold:localLyrics.activeIndex===parent.index
      }
      MouseArea {anchors.fill:parent;enabled:localLyrics.synchronized&&audioEngine.seekable;cursorShape:Qt.PointingHandCursor;onClicked:{lyricsList.following=true;win.seekPosition(parent.modelData.seconds)}}
     }
    }
    MetalButton {goldFinish:win.goldTheme;objectName:"followLyricsButton";text:win.tr("Acompanhar música");implicitWidth:180;accent:win.accent;visible:localLyrics.synchronized&&!lyricsList.following;onClicked:{lyricsList.following=true;lyricsList.followCurrent()}}
   }
  }
 }
 ModernShell {id:modernShell;objectName:"modernShell";anchors.fill:parent;player:win;playback:playbackControls;artworkPanel:modernPlayback.artworkPanel;playbackPanel:modernPlayback;collectionPanel:modernCollection;wordsPanel:modernWords;equalizerPanel:modernEqualizer;visualizationPanel:visualizationViewport}
 // Native system resize keeps window manager behavior despite frameless decoration.
 Repeater {
  model:[Qt.LeftEdge,Qt.RightEdge,Qt.TopEdge,Qt.BottomEdge,Qt.LeftEdge|Qt.TopEdge,Qt.RightEdge|Qt.TopEdge,Qt.LeftEdge|Qt.BottomEdge,Qt.RightEdge|Qt.BottomEdge]
  MouseArea {
   required property int modelData
   objectName:"windowResize-"+modelData
   property bool horizontalEdge: (modelData & (Qt.LeftEdge|Qt.RightEdge))!==0
   property bool verticalEdge: (modelData & (Qt.TopEdge|Qt.BottomEdge))!==0
   x:(modelData & Qt.RightEdge)?ui.width-width:0;y:(modelData & Qt.BottomEdge)?ui.height-height:0
   width:horizontalEdge?5:ui.width;height:verticalEdge?5:ui.height;z:100
   cursorShape:horizontalEdge&&verticalEdge?(((modelData & Qt.LeftEdge)!==0)===((modelData & Qt.TopEdge)!==0)?Qt.SizeFDiagCursor:Qt.SizeBDiagCursor):horizontalEdge?Qt.SizeHorCursor:Qt.SizeVerCursor
   enabled:!win.gameMode&&!win.skinWindow&&win.visibility!==Window.Maximized&&win.visibility!==Window.FullScreen;onPressed:{modernShell.finishDrawers();win.startSystemResize(modelData)}
  }
 }
 }
 NowPlayingToast {id:nowPlayingToast;player:win}
 GameOverlay {id:gameOverlay;objectName:"gameOverlay";player:win;lyrics:localLyrics;anchors.fill:parent;visible:win.gameMode;enabled:win.gameMode}
 ClassicSkin {id:classicSkin;player:win;lyrics:localLyrics;anchors.fill:parent;visible:win.skinWindow;enabled:catalog.libraryReady}
}
