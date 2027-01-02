import QtQuick
import QtQuick.Controls

Item {
 id:visual
 required property var node
 required property var sceneHost
 readonly property var api:sceneHost.api
 objectName:"wmp-"+node.id
 x:sceneHost.geometry(node,"left");y:sceneHost.geometry(node,"top")
 width:Math.max(0,sceneHost.geometry(node,"width"));height:Math.max(0,sceneHost.geometry(node,"height"))
 z:node.z||0;visible:sceneHost.nodeVisible(node)
 opacity:node.opacity!==undefined?node.opacity:1
 HoverHandler {id:unsupportedHover;enabled:visual.node.action==="unsupportedBalance"}
 SkinToolTip {visible:unsupportedHover.hovered;text:visual.node.label||""}
 Rectangle {anchors.fill:parent;color:visual.node.backgroundColor||"transparent"}
 Image {objectName:"wmpImage-"+visual.node.id;anchors.fill:parent;source:visual.node.kind==="albumart"?visual.api.coverUrl:visual.node.image||"";fillMode:visual.node.kind==="albumart"?Image.PreserveAspectFit:Image.Stretch;visible:visual.node.kind!=="button"&&visual.node.kind!=="slider"&&visual.node.kind!=="mappedVolume";smooth:visual.node.kind==="albumart"}
 Loader {
  anchors.fill:parent
  sourceComponent:visual.node.kind==="button"?buttonComponent:visual.node.kind==="slider"?sliderComponent:
                  visual.node.kind==="text"?textComponent:visual.node.kind==="spectrum"?spectrumComponent:
                  visual.node.kind==="playlist"?(visual.node.playlistDropdown?playlistDropdownComponent:playlistComponent):visual.node.kind==="mappedVolume"?mappedVolumeComponent:null
 }
 Component {id:mappedVolumeComponent;WmpMappedVolume {node:visual.node;api:visual.api}}
 Component {
  id:buttonComponent
  ToolButton {
   id:button;objectName:"wmpButton-"+visual.node.id;padding:0
   readonly property string commandName:visual.node.event?visual.node.event.command||"":""
   checked:!!visual.sceneHost.nodeProperty(visual.node,"checked")||!!(visual.node.activeCommand&&visual.api.active(visual.node.activeCommand))
   enabled:!!visual.node.event&&(commandName==="play"?visual.api.canPlay:commandName==="pause"?visual.api.canPause:true)
   Accessible.name:visual.sceneHost.nodeProperty(visual.node,"label")||commandName
   contentItem:Image {
    objectName:"wmpSprite-"+visual.node.id
    source:!button.enabled&&visual.node.disabledImage?visual.node.disabledImage:(button.down||button.checked)&&visual.sceneHost.nodeProperty(visual.node,"downImage")?visual.sceneHost.nodeProperty(visual.node,"downImage"):button.hovered&&visual.sceneHost.nodeProperty(visual.node,"hoverImage")?visual.sceneHost.nodeProperty(visual.node,"hoverImage"):visual.sceneHost.nodeProperty(visual.node,"image")||""
    smooth:false
   }
   SkinToolTip {visible:parent.hovered;text:parent.Accessible.name}
   containmentMask:QtObject {function contains(point: point): bool {return visual.sceneHost.contains(visual,point)}}
   background:Item {}
   onClicked:visual.sceneHost.dispatch(visual.node.event)
  }
 }
 Component {
  id:sliderComponent
  Slider {
   id:slider;objectName:"wmpSlider-"+visual.node.id;padding:0
   orientation:visual.node.vertical?Qt.Vertical:Qt.Horizontal
   from:visual.node.minimum||0;to:visual.node.maximum!==undefined?visual.node.maximum:visual.node.action==="volume"?100:Math.max(1,visual.api.duration)
   value:visual.api.binding(visual.node.valueBinding,0)
   enabled:visual.node.action==="volume"||visual.node.action==="eqBand"||visual.node.action==="eqTone"||(visual.node.action==="seek"&&visual.api.canSeek)
   opacity:enabled?1:0.4
   Accessible.name:visual.node.label
   SkinToolTip {visible:parent.hovered;text:parent.Accessible.name}
   onMoved:visual.api.execute(visual.node.action,(visual.node.action==="eqBand"||visual.node.action==="eqTone")?({band:visual.node.band,gain:value}):value)
   background:Item {
    BorderImage {
     objectName:"wmpSliderTrack-"+visual.node.id
     anchors.fill:parent;source:visual.node.image||"";smooth:false
     readonly property real cap:visual.node.trackBorderSize!==undefined?visual.node.trackBorderSize:visual.node.borderSize||0
     border.left:visual.node.vertical?0:cap
     border.right:border.left
     border.top:visual.node.vertical?cap:0
     border.bottom:border.top
     horizontalTileMode:visual.node.tiled?BorderImage.Repeat:BorderImage.Stretch
     verticalTileMode:visual.node.tiled?BorderImage.Repeat:BorderImage.Stretch
    }
    Item {
     clip:true;x:0;y:visual.node.vertical?parent.height*(1-slider.position):0
     width:visual.node.vertical?parent.width:parent.width*slider.position
     height:visual.node.vertical?parent.height*slider.position:parent.height
     Image {x:0;y:-parent.y;width:slider.width;height:slider.height;source:visual.node.foregroundImage||"";fillMode:visual.node.tiled?Image.Tile:Image.Stretch;smooth:false}
    }
   }
   handle:Image {
    width:visual.node.handleWidth||1;height:visual.node.handleHeight||1
    x:visual.node.vertical?(slider.width-width)/2:slider.visualPosition*(slider.width-width)
    y:visual.node.vertical?slider.visualPosition*(slider.height-height):(slider.height-height)/2
    source:slider.pressed&&visual.node.handleDownImage?visual.node.handleDownImage:slider.hovered&&visual.node.handleHoverImage?visual.node.handleHoverImage:visual.node.handleImage||""
    smooth:false
   }
  }
 }
 Component {
  id:textComponent
  Label {
   objectName:"wmpText-"+visual.node.id;text:visual.api.binding(visual.node.valueBinding,visual.node.literal||"")
   color:visual.node.color||"white";font.pixelSize:visual.node.size||10;textFormat:Text.PlainText;elide:Text.ElideRight
   horizontalAlignment:visual.node.alignment==="center"?Text.AlignHCenter:visual.node.alignment==="right"?Text.AlignRight:Text.AlignLeft
   TapHandler {enabled:!!visual.node.event;onTapped:visual.sceneHost.dispatch(visual.node.event)}
  }
 }
 Component {
  id:spectrumComponent
  Item {
   WmpVisualization {anchors.fill:parent;player:visual.sceneHost.player;maskSource:visual.node.visualMask||""}
   MouseArea {anchors.fill:parent;acceptedButtons:Qt.LeftButton;cursorShape:Qt.PointingHandCursor;onClicked:visual.sceneHost.dispatch(visual.node.event)}
  }
 }
 Component {
  id:playlistDropdownComponent
  ComboBox {
   objectName:"wmpPlaylistDropdown-"+visual.node.id
   model:visual.api.playlistTracks;textRole:"title"
   currentIndex:Math.max(0,Array.from(visual.api.playlistTracks).findIndex(track=>track.id===visual.api.currentId))
   palette.base:"#101820";palette.text:"#e5faff";palette.button:"#101820";palette.buttonText:"#e5faff"
   onActivated:index=>{let track=model[index];if(track&&!track.missing)visual.api.execute("track",track.id)}
  }
 }
 Component {
  id:playlistComponent
  ListView {
   id:playlist;objectName:"wmpPlaylist-"+visual.node.id;clip:true;model:visual.api.playlistTracks;spacing:0
   delegate:ItemDelegate {
    required property var modelData;required property int index
    objectName:"wmpPlaylistTrack"+index;width:playlist.width;height:21;padding:2
    Accessible.name:modelData.title;enabled:!modelData.missing
    background:Rectangle {color:visual.api.currentId===modelData.id?(visual.node.playlistPalette?visual.node.playlistPalette.current:"#304c26"):parent.hovered?(visual.node.playlistPalette?visual.node.playlistPalette.hover:"#182216"):(visual.node.playlistPalette?visual.node.playlistPalette.background:"black")}
    contentItem:Text {text:parent.modelData.title;color:visual.api.currentId===parent.modelData.id?(visual.node.playlistPalette?visual.node.playlistPalette.currentText:"#b7ff92"):(visual.node.playlistPalette?visual.node.playlistPalette.text:"white");font.pixelSize:10;elide:Text.ElideRight}
    onClicked:visual.api.execute("track",modelData.id)
   }
   ScrollBar.vertical:ScrollBar {}
  }
 }
}
