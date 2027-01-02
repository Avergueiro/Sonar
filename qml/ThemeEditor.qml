import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "ThemeColors.js" as Colors
Dialog {
 id:editor;objectName:"themeEditor"
 required property var player
 modal:true;title:player.tr("Cores personalizadas")
 width:Math.min(480,player.width/player.uiScale-24)
 height:Math.min(410,player.height/player.uiScale-32)
 palette:player.palette
 property var validation:Colors.validate(accentInput.text,baseInput.text,surfaceInput.text)
 background:SquircleSurface {color:player.themeRoles.menu;border.color:player.themeRoles.border;radius:desktop.fullSquircle?12:4}
 onOpened:{accentInput.text=player.customTheme.accent;baseInput.text=player.customTheme.base;surfaceInput.text=player.customTheme.surface;accentInput.forceActiveFocus()}
 contentItem:ColumnLayout {
  spacing:8
  Label {text:player.tr("Destaque · #RRGGBB");color:player.primaryText}
  TextField {id:accentInput;objectName:"customAccentInput";Layout.fillWidth:true;maximumLength:7;background:SquircleSurface {radius:desktop.fullSquircle?12:2;color:player.base;border.color:player.accent} selectByMouse:true;Accessible.name:player.tr("Cor de destaque")}
  Label {text:player.tr("Fundo · #RRGGBB");color:player.primaryText}
  TextField {id:baseInput;objectName:"customBaseInput";Layout.fillWidth:true;maximumLength:7;background:SquircleSurface {radius:desktop.fullSquircle?12:2;color:player.base;border.color:player.accent} selectByMouse:true;Accessible.name:player.tr("Cor de fundo")}
  Label {text:player.tr("Painéis · #RRGGBB");color:player.primaryText}
  TextField {id:surfaceInput;objectName:"customSurfaceInput";Layout.fillWidth:true;maximumLength:7;background:SquircleSurface {radius:desktop.fullSquircle?12:2;color:player.base;border.color:player.accent} selectByMouse:true;Accessible.name:player.tr("Cor dos painéis")}
  Rectangle {Layout.fillWidth:true;Layout.fillHeight:true;Layout.minimumHeight:28;color:editor.validation.valid?editor.validation.base:player.base;border.color:player.accent;radius:desktop.fullSquircle?12:3
   Rectangle {anchors.fill:parent;anchors.margins:6;color:editor.validation.valid?editor.validation.surface:player.surface
    Text {anchors.centerIn:parent;text:"SONAR";font.bold:true;color:editor.validation.valid?editor.validation.accent:player.accent}
   }
  }
  Label {text:player.tr(editor.validation.error);visible:!editor.validation.valid;wrapMode:Text.Wrap;Layout.fillWidth:true;color:"#e4a267";font.pixelSize:11}
  RowLayout {
   MetalButton {objectName:"applyCustomThemeButton";text:player.tr("Aplicar");accent:player.accent;implicitWidth:120;enabled:editor.validation.valid;onClicked:{player.applyCustomTheme(editor.validation.accent,editor.validation.base,editor.validation.surface);editor.close()}}
   Item {Layout.fillWidth:true}
   MetalButton {objectName:"cancelCustomThemeButton";text:player.tr("Cancelar");accent:player.accent;implicitWidth:120;onClicked:editor.close()}
  }
 }
}
