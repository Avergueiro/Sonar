import QtQuick
import QtQuick.Controls
import "SkinDefinitions.js" as Definitions
import "HeadspaceSceneDefinition.js" as Headspace
import "MiniplayerDefinition.js" as Miniplayer
import "GooDefinition.js" as Goo
import "PolygonDefinition.js" as Polygon
import "RoundletDefinition.js" as Roundlet
import "ToothyDefinition.js" as Toothy
import "RadDefinition.js" as Rad
import "AgeOfKingsDefinition.js" as AgeOfKings
import "ClawDefinition.js" as Claw
import "BluegridDefinition.js" as Bluegrid
import "WmpClassicDefinition.js" as WmpClassic
import "GrinchDefinition.js" as Grinch
import "JawsDefinition.js" as Jaws
import "ThomasDefinition.js" as Thomas
import "RadioDefinition.js" as Radio
import "YilDefinition.js" as Yil
import "Batch3Definitions.js" as Batch3
import "ExpansionDefinitions.js" as Expansion

Item {
 id: skin
 required property var player
 required property var lyrics
 readonly property var api:player.skinApi
 property var baseDefinition:player.activeSkin>=30?Expansion.skins[player.activeSkin-30]:player.activeSkin>=18?Batch3.skins[player.activeSkin-18]:player.activeSkin===17?Yil.skin:player.activeSkin===16?Radio.skin:player.activeSkin===15?Thomas.skin:player.activeSkin===14?Jaws.skin:player.activeSkin===13?Grinch.skin:player.activeSkin===12?WmpClassic.skin:player.activeSkin===11?Bluegrid.skin:player.activeSkin===10?Claw.skin:player.activeSkin===9?AgeOfKings.skin:player.activeSkin===8?Rad.skin:player.activeSkin===7?Toothy.skin:player.activeSkin===6?Roundlet.skin:player.activeSkin===5?Polygon.skin:player.activeSkin===4?Goo.skin:player.activeSkin===3?Miniplayer.skin:player.activeSkin===2?Headspace.skin:Definitions.qmpClassic
 property var definition:baseDefinition.scene?Object.assign({},baseDefinition,{window:sceneHost.windowSize,mask:sceneHost.windowMask}):baseDefinition
 objectName:"classicSkin"
 function dispatch(action){
  return api.execute(action)
 }
 Connections {target:skin.api;function onPanelRequested(panel){if(skin.panels)skin.panels.toggle(panel)}}
 property var panels:panelLoader.item
 property bool playlistOpen:panels?panels.playlistOpen:false
 property bool equalizerOpen:panels?panels.equalizerOpen:false
 property bool lyricsOpen:panels?panels.lyricsOpen:false
 Loader {id:panelLoader;active:player.activeSkin!==0;sourceComponent:ClassicPanels {player:skin.player;lyrics:skin.lyrics;appearance:skin.definition.panelTheme||({})}}
 Connections {target:player;function onActiveSkinChanged(){if(player.activeSkin===0&&panels)panels.closeAll()}}
 function updateMask(){if(visible&&width>0&&height>0)desktop.setSkinWindowMask(player,definition.mask)}
 onVisibleChanged:if(visible)Qt.callLater(updateMask)
 onWidthChanged:Qt.callLater(updateMask)
 onHeightChanged:Qt.callLater(updateMask)
 onDefinitionChanged:Qt.callLater(updateMask)
 Image {objectName:"classicSkinImage";anchors.fill:parent;source:player.activeSkin!==0?skin.definition.background:"";smooth:false}
 WmpSceneHost {
  id:sceneHost;anchors.fill:parent;api:skin.api;player:skin.player;visible:!!skin.baseDefinition.scene
  definition:skin.baseDefinition.scene?skin.baseDefinition:null
  onGeometryChanged:if(skin.visible&&definition)Qt.callLater(skin.player.fitSkinWindow)
  onOriginShift:(deltaX,deltaY)=>{if(skin.visible){skin.player.x+=deltaX*skin.player.skinScale;skin.player.y+=deltaY*skin.player.skinScale;Qt.callLater(skin.player.fitSkinWindow)}}
 }
 Item {
  id: canvas;objectName:"classicSkinCanvas"
  visible:!skin.baseDefinition.scene
  width:skin.definition.window.width;height:skin.definition.window.height
  scale:skin.width/width;transformOrigin:Item.TopLeft
  Repeater {
   model:skin.definition.dragRegions
   MouseArea {required property var modelData;x:modelData.x;y:modelData.y;width:modelData.w;height:modelData.h;onPressed:player.startSystemMove()}
  }
  Repeater {
   model:skin.definition.images||[]
   Image {required property var modelData;x:modelData.x;y:modelData.y;width:modelData.w;height:modelData.h;z:modelData.z||0;source:modelData.image;smooth:false}
  }
  Repeater {
   model:skin.definition.texts
   Label {
    required property var modelData
    objectName:modelData.id;x:modelData.x;y:modelData.y;width:modelData.w;height:modelData.h
    text:modelData.valueBinding?skin.api.binding(modelData.valueBinding,modelData.literal||""):modelData.field==="title"?skin.api.title:modelData.field==="artist"?skin.api.artist:modelData.field==="time"?skin.api.positionText:modelData.literal||""
    z:modelData.z||0
    color:modelData.color;font.pixelSize:modelData.size;font.bold:modelData.bold===true
    elide:Text.ElideRight;textFormat:Text.PlainText;horizontalAlignment:modelData.alignRight?Text.AlignRight:Text.AlignLeft
   }
  }
  Spectrum {x:skin.definition.spectrum.x;y:skin.definition.spectrum.y;width:skin.definition.spectrum.w;height:skin.definition.spectrum.h;simulated:player.demoMode;sourceLevels:audioEngine.spectrum;running:player.playing;accent:skin.definition.spectrum.color;clip:true}
  Repeater {
   model:skin.definition.buttons
   ToolButton {
    id:button
    required property var modelData
    objectName:modelData.id;x:modelData.x;y:modelData.y;width:modelData.w;height:modelData.h;padding:0;z:modelData.z||0
    visible:modelData.visibleBinding?skin.api.binding(modelData.visibleBinding,true):true
    enabled:modelData.action==="play"?skin.api.canPlay:modelData.action==="pause"?skin.api.canPause:true
    property bool activeState:modelData.action==="library"?skin.playlistOpen:modelData.action==="eq"?skin.equalizerOpen:modelData.action==="lyrics"?skin.lyricsOpen:skin.api.active(modelData.action)
    property string stateDescription:modelData.action==="shuffle"?player.tr(player.shuffle?"Aleatório: ligado":"Aleatório: desligado"):modelData.action==="repeat"?[player.tr("Repetir: desligado"),player.tr("Repetir faixa"),player.tr("Repetir tudo")][player.repeatMode]:player.tr(modelData.action==="playPause"&&player.playing?"Pausar":modelData.label)
    Accessible.checkable:["shuffle","repeat","library","eq","lyrics","mute"].includes(modelData.action)
    Accessible.checked:activeState
    containmentMask:QtObject {
     function contains(point: point): bool {
      if(button.modelData.hitMask)return desktop.skinControlContains(button.modelData.hitMask,Qt.point(point.x/button.width,point.y/button.height))
      if(button.modelData.shape!=="ellipse")return point.x>=0&&point.y>=0&&point.x<button.width&&point.y<button.height
      let dx=(point.x-button.width/2)/(button.width/2),dy=(point.y-button.height/2)/(button.height/2)
      return dx*dx+dy*dy<=1
     }
    }
    Accessible.name:stateDescription
    SkinToolTip {visible:button.hovered;text:button.Accessible.name}
    background:Rectangle {radius:button.modelData.shape==="ellipse"?height/2:2;color:button.modelData.image?"transparent":button.down?"#99a6ff68":button.activeState?"#8864e735":button.hovered?"#44ffffff":["shuffle","repeat"].includes(button.modelData.action)?"#153d10":"transparent";border.width:button.activeState&&!button.modelData.image?1:0;border.color:"#b9ff8c"}
    Rectangle {z:2;anchors.bottom:parent.bottom;anchors.horizontalCenter:parent.horizontalCenter;width:Math.max(4,parent.width-6);height:2;radius:1;color:"#baff89";visible:button.activeState&&(!button.modelData.image||["library","eq","lyrics"].includes(button.modelData.action))}
    Text {anchors.centerIn:parent;visible:["shuffle","repeat"].includes(button.modelData.action);text:button.modelData.action==="shuffle"?"⤨":player.repeatMode===1?"↻1":player.repeatMode===2?"↻∞":"↻";color:"white";font.bold:true;font.pixelSize:button.modelData.action==="shuffle"?14:10;style:Text.Outline;styleColor:"#125000"}
    contentItem:Item {
     Image {objectName:button.objectName+"Sprite";anchors.fill:parent;visible:!!button.modelData.image;source:!button.enabled&&button.modelData.disabledImage?button.modelData.disabledImage:(button.down||button.modelData.sticky&&button.activeState)&&button.modelData.downImage?button.modelData.downImage:button.hovered&&button.modelData.hoverImage?button.modelData.hoverImage:button.modelData.image||"";smooth:false}
     Image {objectName:button.objectName+"PlayingSprite";visible:!!button.modelData.playingImage&&player.playing;source:button.down&&button.modelData.playingDownImage?button.modelData.playingDownImage:button.hovered&&button.modelData.playingHoverImage?button.modelData.playingHoverImage:button.modelData.playingImage||"";x:button.modelData.playingVisual?button.modelData.playingVisual.x:0;y:button.modelData.playingVisual?button.modelData.playingVisual.y:0;width:button.modelData.playingVisual?button.modelData.playingVisual.w:parent.width;height:button.modelData.playingVisual?button.modelData.playingVisual.h:parent.height;smooth:false}
    }
    Rectangle {anchors.centerIn:parent;width:parent.width*0.59;height:parent.height*0.57;radius:width/2;color:"#32a421";visible:button.modelData.playingOverlay===true&&player.playing
     Text {anchors.centerIn:parent;text:"Ⅱ";font.pixelSize:22;font.bold:true;color:"#d8ffd0"}
    }
    onClicked:skin.dispatch(modelData.action)
   }
  }
  Repeater {
   model:skin.definition.sliders
   Slider {
    id:slider
    required property var modelData
    objectName:modelData.id;x:modelData.x;y:modelData.y;width:modelData.w;height:modelData.h;padding:0;z:modelData.z||0
    from:0;to:modelData.action==="volume"?100:Math.max(1,skin.api.duration)
    value:modelData.valueBinding?skin.api.binding(modelData.valueBinding,0):modelData.action==="volume"?skin.api.volume:skin.api.position
    enabled:modelData.action==="volume"||skin.api.canSeek
    Accessible.name:player.tr(modelData.label)
    onMoved:skin.api.execute(modelData.action,value)
    background:Item {
     Image {anchors.fill:parent;visible:!!slider.modelData.background;source:slider.modelData.background||"";fillMode:slider.modelData.tiled?Image.Tile:Image.Stretch;smooth:false}
     Rectangle {anchors.verticalCenter:parent.verticalCenter;width:parent.width;height:3;color:"#325811";visible:slider.modelData.drawTrack===true
      Rectangle {width:parent.width*slider.position;height:parent.height;color:"#91cc2d"}
     }
    }
    handle:Item {x:slider.visualPosition*(slider.width-width);y:(slider.height-height)/2;width:slider.modelData.handleWidth;height:slider.modelData.handleHeight
     Rectangle {anchors.fill:parent;radius:2;color:slider.modelData.color;visible:!slider.modelData.handleImage}
     Image {anchors.fill:parent;visible:!!slider.modelData.handleImage;source:slider.pressed&&slider.modelData.handleDownImage?slider.modelData.handleDownImage:slider.hovered&&slider.modelData.handleHoverImage?slider.modelData.handleHoverImage:slider.modelData.handleImage||"";smooth:false}
    }
   }
  }
 }
 TapHandler {acceptedButtons:Qt.RightButton;onTapped:skinMenu.popup(point.position.x,point.position.y)}
 Menu {
  id:skinMenu;objectName:"skinContextMenu"
  delegate:AlignedMenuItem {}
  Component.onCompleted:if("popupType" in skinMenu)skinMenu.popupType=Popup.Window
  PresentationMenu {player:skin.player;category:"themes"}
  PresentationMenu {player:skin.player;category:"skins"}
  PresentationMenu {player:skin.player;category:"scale"}
  AlignedMenuItem {text:player.tr("Interface Sonar");onTriggered:player.selectSkin(0)}
  AlignedMenuItem {text:player.tr("Biblioteca e playlists");checkable:true;checked:skin.playlistOpen;onTriggered:skin.dispatch("library")}
  AlignedMenuItem {text:player.tr("Visualização");onTriggered:player.setMode(2)}
  AlignedMenuItem {text:player.tr("Letras");checkable:true;checked:skin.lyricsOpen;onTriggered:skin.dispatch("lyrics")}
  AlignedMenuItem {text:player.tr("Equalizador");checkable:true;checked:skin.equalizerOpen;onTriggered:skin.dispatch("eq")}
  AlignedMenuItem {text:player.tr("Preferências");onTriggered:player.openSkinSettings()}
  AlignedMenuItem {text:player.tr("Pesquisar origem desta skin");onTriggered:skin.api.execute("legacySearch",player.skinNames[player.activeSkin]+" Windows Media Player skin history")}
  MenuSeparator {}
  AlignedMenuItem {text:player.tr(player.shuffle?"Aleatório: ligado":"Aleatório: desligado");checkable:true;checked:player.shuffle;onTriggered:skin.dispatch("shuffle")}
  AlignedMenuItem {text:[player.tr("Repetir: desligado"),player.tr("Repetir faixa"),player.tr("Repetir tudo")][player.repeatMode];onTriggered:skin.dispatch("repeat")}
  MenuSeparator {}
  AlignedMenuItem {text:player.tr("Fechar");onTriggered:player.close()}
 }
 Shortcut {sequence:"Ctrl+Shift+S";enabled:skin.visible;onActivated:player.selectSkin(0)}
 SkinToolTip {visible:skin.visible&&audioEngine.error!=="";text:audioEngine.error;timeout:10000}
}
