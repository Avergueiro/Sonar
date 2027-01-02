import QtQuick
import QtQuick.Controls
DesktopMenu {
 id:selectionMenu
 property var roles:null
 readonly property color accent:roles?player.accent:"transparent"
 readonly property color surface:roles?roles.menu:"transparent"
 property Item themedBackground: SquircleSurface {visible:!!selectionMenu.roles;color:selectionMenu.surface;border.color:selectionMenu.roles?selectionMenu.roles.border:"transparent";radius:desktop.fullSquircle?12:3}
 Binding {target:selectionMenu;property:"background";value:themedBackground;when:!!selectionMenu.roles}

 required property var player
 required property string category
 objectName:"presentationMenu-"+category
 title:category==="skins"?player.tr("Skins"):category==="themes"?player.tr("Temas"):player.tr("Escala das skins")
 Component.onCompleted:if("popupType" in selectionMenu)selectionMenu.popupType=Popup.Window
 delegate:AlignedMenuItem {roles:selectionMenu.roles}
 Instantiator {
  model:selectionMenu.category==="skins"?selectionMenu.player.skinNames:selectionMenu.category==="themes"?selectionMenu.player.themeNames:selectionMenu.player.scaleChoices
  delegate:AlignedMenuItem {
   roles:selectionMenu.roles
   required property int index
   required property var modelData
   objectName:selectionMenu.category+"Choice"+index
   text:selectionMenu.category==="scale"?modelData+"%":modelData
   checkable:true
   checked:selectionMenu.category==="skins"?selectionMenu.player.activeSkin===index:selectionMenu.category==="themes"?selectionMenu.player.theme===selectionMenu.player.themeIds[index]&&!selectionMenu.player.customTheme.enabled:Math.round(selectionMenu.player.skinScale*100)===modelData
   onTriggered:{if(selectionMenu.category==="skins")selectionMenu.player.selectSkin(index);else if(selectionMenu.category==="themes"){selectionMenu.player.enableCustomTheme(false);selectionMenu.player.theme=selectionMenu.player.themeIds[index]}else selectionMenu.player.setSkinScale(modelData)}
  }
  onObjectAdded:(index,object)=>selectionMenu.insertItem(index,object)
  onObjectRemoved:(index,object)=>selectionMenu.removeItem(object)
 }
}
