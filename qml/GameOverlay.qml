import Sonar 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQml.Models

Item {
 id:overlay
 required property var player
 required property var lyrics
 opacity:player.modeOpacity
 property real discAngle:0
 NumberAnimation on discAngle {
  objectName:"gameDiscAnimation";from:0;to:360;duration:8000;loops:Animation.Infinite
  running:overlay.visible&&overlay.player.visible&&overlay.player.gameMode&&overlay.player.effectsEnabled&&overlay.player.visibility!==Window.Minimized
  paused:running&&!overlay.player.playing
 }
 readonly property bool rightSide:player.gameCorner===1||player.gameCorner===2
 readonly property bool bottomSide:player.gameCorner>=2
 readonly property real band:player.gameThickness
 readonly property real knobX:rightSide?width-band:0
 readonly property real knobY:bottomSide?height-band:0
 function holdOpen(){hideDelay.stop()}
 function leaveControls(){if(player.gameOpenAction===0&&player.gameExpanded)hideDelay.restart()}
 Timer {id:hideDelay;interval:650;onTriggered:if(!hover.hovered&&overlay.player.gameOpenAction===0)overlay.player.gameExpanded=false}
 HoverHandler {id:hover;onHoveredChanged:{if(hovered)overlay.holdOpen();else overlay.leaveControls()}}
 Item {
  id:controls;anchors.fill:parent;visible:overlay.player.gameReveal>0.001;opacity:overlay.player.gameReveal
  transform:Scale {origin.x:overlay.knobX+overlay.band/2;origin.y:overlay.knobY+overlay.band/2;xScale:overlay.player.gameReveal;yScale:overlay.player.gameReveal}
  SquircleSurface {objectName:"gameHorizontalStrip";x:0;y:overlay.bottomSide?parent.height-overlay.band:0;width:parent.width;height:overlay.band;radius:6;color:overlay.player.base;border.color:overlay.player.accent}
  SquircleSurface {objectName:"gameVerticalStrip";x:overlay.knobX;y:0;width:overlay.band;height:parent.height;radius:6;color:overlay.player.base;border.color:overlay.player.accent}
  RowLayout {
   x:overlay.rightSide?6:overlay.band+6;y:overlay.knobY;width:parent.width-overlay.band-12;height:overlay.band;spacing:3
   TransportButton {objectName:"gamePreviousButton";implicitWidth:28;implicitHeight:30;padding:4;accent:overlay.player.accent;text:"|◀";Accessible.name:overlay.player.tr("Faixa anterior");onClicked:overlay.player.advance(-1,false)}
   TransportButton {objectName:"gamePlayButton";implicitWidth:30;implicitHeight:30;padding:4;accent:overlay.player.accent;lit:overlay.player.playing;text:overlay.player.playing?"Ⅱ":"▶";Accessible.name:overlay.player.tr("Reproduzir ou pausar");onClicked:overlay.player.togglePlayback()}
   TransportButton {objectName:"gameNextButton";implicitWidth:28;implicitHeight:30;padding:4;accent:overlay.player.accent;text:"▶|";Accessible.name:overlay.player.tr("Próxima faixa");onClicked:overlay.player.advance(1,false)}
   Label {objectName:"gameTrackTitle";text:overlay.player.current.title;textFormat:Text.PlainText;Layout.fillWidth:true;Layout.minimumWidth:32;elide:Text.ElideRight;color:overlay.player.primaryText;font.pixelSize:10}
   TransportButton {objectName:"gameLikedButton";implicitWidth:26;implicitHeight:30;padding:4;accent:overlay.player.accent;text:overlay.player.current.liked?"♥":"♡";lit:!!overlay.player.current.liked;enabled:!!overlay.player.current.id;Accessible.name:overlay.player.current.liked?overlay.player.tr("Remover de Gostei"):overlay.player.tr("Curtir");DesktopToolTip.visible:hovered;DesktopToolTip.text:Accessible.name;onClicked:catalog.toggleLiked(overlay.player.current.id)}
   TransportButton {objectName:"gameFavoriteButton";implicitWidth:26;implicitHeight:30;padding:4;accent:overlay.player.accent;text:overlay.player.current.favorite?"★":"☆";lit:!!overlay.player.current.favorite;enabled:!!overlay.player.current.id;Accessible.name:overlay.player.current.favorite?overlay.player.tr("Remover dos favoritos"):overlay.player.tr("Adicionar aos favoritos");DesktopToolTip.visible:hovered;DesktopToolTip.text:Accessible.name;onClicked:catalog.toggleFavorite(overlay.player.current.id)}
   MetalSlider {objectName:"gameSeekSlider";Layout.preferredWidth:64;Layout.minimumWidth:48;from:0;to:Math.max(1,overlay.player.trackDuration);value:overlay.player.position;enabled:overlay.player.demoMode||audioEngine.seekable;accent:overlay.player.accent;onMoved:overlay.player.seekPosition(value)}
  }
  ColumnLayout {
   x:overlay.knobX;y:overlay.bottomSide?4:overlay.band+4;width:overlay.band;height:parent.height-overlay.band-8;spacing:3
   MetalButton {objectName:"gameReturnButton";Layout.alignment:Qt.AlignHCenter;implicitWidth:30;implicitHeight:30;symbol:"compact";accent:overlay.player.accent;Accessible.name:overlay.player.tr("Voltar ao player");DesktopToolTip.visible:hovered;DesktopToolTip.text:Accessible.name;onClicked:overlay.player.exitGameMode()}
   MetalButton {objectName:"gameCornerButton";Layout.alignment:Qt.AlignHCenter;implicitWidth:30;implicitHeight:30;text:"↻";textSize:20;accent:overlay.player.accent;Accessible.name:overlay.player.tr("Mudar canto");DesktopToolTip.visible:hovered;DesktopToolTip.text:Accessible.name;onClicked:overlay.player.gameCorner=(overlay.player.gameCorner+1)%4}
   MetalButton {objectName:"gameInfoButton";Layout.alignment:Qt.AlignHCenter;implicitWidth:30;implicitHeight:30;symbol:overlay.player.gameInfoMode===2?"library":"lyrics";lit:overlay.player.gameInfoMode>0;accent:overlay.player.accent;Accessible.name:overlay.player.tr("Painel: nada, letras ou a seguir");DesktopToolTip.visible:hovered;DesktopToolTip.text:Accessible.name;onClicked:overlay.player.gameInfoMode=(overlay.player.gameInfoMode+1)%3}
   MetalButton {objectName:"gameOptionsButton";Layout.alignment:Qt.AlignHCenter;implicitWidth:30;implicitHeight:30;text:"⚙";accent:overlay.player.accent;Accessible.name:overlay.player.tr("Opções do modo L");onClicked:gameMenu.popup()}
   VolumeButton {objectName:"gameMuteButton";Layout.alignment:Qt.AlignHCenter;implicitWidth:30;implicitHeight:30;ink:overlay.player.accent;accent:overlay.player.accent;level:overlay.player.soundVolume;onClicked:{if(overlay.player.soundVolume>0){overlay.player.previousVolume=overlay.player.soundVolume;overlay.player.soundVolume=0}else overlay.player.soundVolume=overlay.player.previousVolume>0?overlay.player.previousVolume:70}}
   MetalSlider {objectName:"gameVolumeSlider";Layout.alignment:Qt.AlignHCenter;Layout.fillHeight:true;Layout.minimumHeight:42;width:24;orientation:Qt.Vertical;from:0;to:100;value:overlay.player.soundVolume;accent:overlay.player.accent;onMoved:overlay.player.soundVolume=value}
  }
 }
 Rectangle {
  id:knob;objectName:"gameKnob";x:overlay.knobX;y:overlay.knobY;width:overlay.band;height:overlay.band;radius:width/2;z:10
  color:overlay.player.base;border.color:overlay.player.accent;border.width:1
  SquircleClip {anchors.fill:parent;anchors.margins:4;cornerRadii:[16,16,16,16];Image {objectName:"gameThemeIcon";anchors.fill:parent;rotation:overlay.player.reducedMotion?0:overlay.discAngle;transformOrigin:Item.Center;source:"qrc:/references/"+overlay.player.identity;fillMode:Image.PreserveAspectFit;mipmap:true}}
  Accessible.role:Accessible.Button;Accessible.name:overlay.player.tr("Expandir ou recolher controles");Accessible.onPressAction:overlay.player.gameExpanded=!overlay.player.gameExpanded
  MouseArea {
   objectName:"gameKnobMouse";anchors.fill:parent;hoverEnabled:true;cursorShape:Qt.PointingHandCursor
   property point pressPoint;property bool dragged:false
   onEntered:if(overlay.player.gameOpenAction===0){overlay.holdOpen();overlay.player.gameExpanded=true}
   onPressed:mouse=>{pressPoint=Qt.point(mouse.x,mouse.y);dragged=false}
   onPositionChanged:mouse=>{if(pressed&&!dragged&&(Math.abs(mouse.x-pressPoint.x)+Math.abs(mouse.y-pressPoint.y)>8)){dragged=true;overlay.player.startSystemMove()}}
   onClicked:if(!dragged)overlay.player.gameExpanded=!overlay.player.gameExpanded
  }
 }
 TapHandler {acceptedButtons:Qt.RightButton;onTapped:gameMenu.popup()}
 ThemeMenu {roles:overlay.player.themeRoles;id:gameMenu;objectName:"gameOptionsMenu";accent:overlay.player.accent;surface:overlay.player.surface
  Component.onCompleted:if("popupType" in gameMenu)gameMenu.popupType=Popup.Window
  ThemeMenuItem {objectName:"gameSettingsAction";text:overlay.player.tr("Configurações");accent:overlay.player.accent;surface:overlay.player.surface;onTriggered:overlay.player.openGamePreferences()}
  ThemeMenu {roles:overlay.player.themeRoles;id:gameOpenMenu;objectName:"gameOpenMenu";title:overlay.player.tr("Abrir controles do L");accent:overlay.player.accent;surface:overlay.player.surface
   Instantiator {model:[overlay.player.tr("Ao passar o mouse"),overlay.player.tr("Ao clicar")];delegate:ThemeMenuItem {accent:overlay.player.accent;surface:overlay.player.surface;required property string modelData;required property int index;text:modelData;checkable:true;checked:overlay.player.gameOpenAction===index;onTriggered:overlay.player.gameOpenAction=index}
    onObjectAdded:(index,object)=>gameOpenMenu.insertItem(index,object)
    onObjectRemoved:(index,object)=>gameOpenMenu.removeItem(object)
   }
  }
  ThemeMenu {roles:overlay.player.themeRoles;id:gamePanelMenu;objectName:"gamePanelMenu";title:overlay.player.tr("Painel do modo L");accent:overlay.player.accent;surface:overlay.player.surface
   Instantiator {model:[overlay.player.tr("Nada"),overlay.player.tr("Letras"),overlay.player.tr("A seguir")];delegate:ThemeMenuItem {accent:overlay.player.accent;surface:overlay.player.surface;required property string modelData;required property int index;text:modelData;checkable:true;checked:overlay.player.gameInfoMode===index;onTriggered:overlay.player.gameInfoMode=index}
    onObjectAdded:(index,object)=>gamePanelMenu.insertItem(index,object)
    onObjectRemoved:(index,object)=>gamePanelMenu.removeItem(object)
   }
  }
  ThemeMenu {roles:overlay.player.themeRoles;id:gameBackgroundMenu;objectName:"gameBackgroundMenu";title:overlay.player.tr("Fundo do painel");accent:overlay.player.accent;surface:overlay.player.surface
   Instantiator {model:[overlay.player.tr("Fundo em degradê"),overlay.player.tr("Fundo transparente"),overlay.player.tr("Fundo sólido")];delegate:ThemeMenuItem {accent:overlay.player.accent;surface:overlay.player.surface;required property string modelData;required property int index;text:modelData;checkable:true;checked:overlay.player.gameInfoBackground===index;onTriggered:overlay.player.gameInfoBackground=index}
    onObjectAdded:(index,object)=>gameBackgroundMenu.insertItem(index,object)
    onObjectRemoved:(index,object)=>gameBackgroundMenu.removeItem(object)
   }
  }
  ThemeMenuItem {accent:overlay.player.accent;surface:overlay.player.surface;text:overlay.player.tr("Mostrar somente três linhas da letra");checkable:true;checked:overlay.player.gameThreeLines;onTriggered:overlay.player.gameThreeLines=!overlay.player.gameThreeLines}
  ThemeMenu {roles:overlay.player.themeRoles;id:gameThemesMenu;objectName:"gameThemesMenu";title:overlay.player.tr("Temas");accent:overlay.player.accent;surface:overlay.player.surface
   Instantiator {model:overlay.player.themeNames;delegate:ThemeMenuItem {accent:overlay.player.accent;surface:overlay.player.surface;required property string modelData;required property int index;objectName:"gameThemeAction"+index;text:modelData;checkable:true;checked:overlay.player.theme===overlay.player.themeIds[index];onTriggered:overlay.player.theme=overlay.player.themeIds[index]}
    onObjectAdded:(index,object)=>gameThemesMenu.insertItem(index,object)
    onObjectRemoved:(index,object)=>gameThemesMenu.removeItem(object)
   }
  }
 }
 Item {
  id:info;objectName:"gameInfoPanel";visible:overlay.player.gameInfoMode>0
  x:overlay.player.gameInfoRect.x;y:overlay.player.gameInfoRect.y;width:overlay.player.gameInfoRect.width;height:overlay.player.gameInfoRect.height
  Rectangle {anchors.fill:parent;radius:10;visible:overlay.player.gameInfoBackground!==1;color:overlay.player.surface
   gradient:overlay.player.gameInfoBackground===0?fade:null
   Gradient {id:fade;GradientStop {position:0;color:overlay.bottomSide?"transparent":overlay.player.surface} GradientStop {position:1;color:overlay.bottomSide?overlay.player.surface:"transparent"}}
  }
  ColumnLayout {anchors.fill:parent;anchors.margins:10;spacing:6
   RowLayout {Layout.fillWidth:true
    Label {Layout.fillWidth:true;text:overlay.player.gameInfoMode===1?overlay.player.tr("Letras"):overlay.player.tr("A seguir");color:overlay.player.accent;font.bold:true}
    MetalButton {objectName:"gameLyricsModeButton";visible:overlay.player.gameInfoMode===1;text:overlay.player.gameThreeLines?"3":"≡";implicitWidth:28;implicitHeight:26;accent:overlay.player.accent;Accessible.name:overlay.player.tr("Alternar três linhas ou letra inteira");onClicked:overlay.player.gameThreeLines=!overlay.player.gameThreeLines}
    MetalButton {objectName:"gamePanelBackgroundButton";text:"◐";implicitWidth:28;implicitHeight:26;accent:overlay.player.accent;Accessible.name:overlay.player.tr("Mudar fundo do painel");onClicked:overlay.player.gameInfoBackground=(overlay.player.gameInfoBackground+1)%3}
    MetalButton {objectName:"gamePanelCloseButton";text:"×";implicitWidth:28;implicitHeight:26;accent:overlay.player.accent;Accessible.name:overlay.player.tr("Ocultar painel");onClicked:overlay.player.gameInfoMode=0}
   }
   Label {visible:overlay.player.gameInfoMode===1&&(!overlay.lyrics.lines.length||!overlay.lyrics.synchronized);text:overlay.lyrics.lines.length?overlay.player.tr("Letra sem sincronização"):overlay.player.tr(overlay.lyrics.message)||overlay.player.tr("Nenhuma letra encontrada.");Layout.fillWidth:true;wrapMode:Text.Wrap;color:overlay.player.primaryText;font.pixelSize:11}
   ListView {
    id:words;objectName:"gameLyricsList";visible:overlay.player.gameInfoMode===1;Layout.fillWidth:true;Layout.fillHeight:true;clip:true;spacing:8
    readonly property int firstLine:overlay.player.gameThreeLines?Math.max(0,overlay.lyrics.activeIndex-1):0
    model:overlay.player.gameThreeLines?overlay.lyrics.lines.slice(firstLine,firstLine+3):overlay.lyrics.lines
    property bool following:true
    function follow(){if(!overlay.player.gameThreeLines&&following&&overlay.lyrics.activeIndex>=0)positionViewAtIndex(overlay.lyrics.activeIndex,ListView.Center)}
    onMovementStarted:following=false
    onModelChanged:{following=true;Qt.callLater(follow)}
    Connections {target:overlay.lyrics;function onActiveIndexChanged(){words.follow()}}
    ScrollBar.vertical:OverflowScrollBar {available:!overlay.player.gameThreeLines}
    delegate:Text {required property var modelData;required property int index;width:words.width-12;height:implicitHeight;text:modelData.text;textFormat:Text.PlainText;wrapMode:Text.Wrap;font.pixelSize:15;font.bold:words.firstLine+index===overlay.lyrics.activeIndex;color:font.bold?overlay.player.accent:overlay.player.primaryText;style:Text.Outline;styleColor:"#90000000"}
   }
   ListView {id:upcoming;objectName:"gameUpcomingList";visible:overlay.player.gameInfoMode===2;Layout.fillWidth:true;Layout.fillHeight:true;clip:true;spacing:8;model:visible&&overlay.player.gameMode?overlay.player.upcomingTracks():[]
    ScrollBar.vertical:OverflowScrollBar {}
    delegate:Item {required property var modelData;width:upcoming.width-12;height:title.implicitHeight+10
     Text {id:title;width:parent.width;text:modelData.title+"\n"+modelData.artist;textFormat:Text.PlainText;wrapMode:Text.Wrap;color:overlay.player.primaryText;font.pixelSize:12;style:Text.Outline;styleColor:"#90000000"}
     MouseArea {anchors.fill:parent;onClicked:overlay.player.playTrack(parent.modelData,false)}
    }
    Label {anchors.centerIn:parent;visible:upcoming.count===0;text:overlay.player.tr("Fim da fila");color:overlay.player.primaryText}
   }
  }
 }
}
