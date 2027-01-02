import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
 id:browser
 required property var player
 property var view:null
 property string statusMessage:""
 property var filteredPresets: {
  let names=view?view.presetNames:[]
  let query=presetSearch.text.trim().toLowerCase()
  let result=[]
  for(let i=0;i<names.length;i++)if(!query||names[i].toLowerCase().indexOf(query)>=0)result.push({name:names[i],presetIndex:i})
  return result
 }
 modal:true;title:player.tr("Efeitos projectM")
 width:Math.min(620,player.width/player.uiScale-24)
 height:Math.min(440,player.height/player.uiScale-32)
 palette:player.palette
 background:SquircleSurface {color:player.themeRoles.menu;border.color:player.themeRoles.border;radius:desktop.fullSquircle?12:4}
 onOpened:{statusMessage="";presetSearch.text="";presetSearch.forceActiveFocus()}
 function importFiles(files){
  if(!view||!view.presetImportAvailable||!files.length)return
  let result=view.importPresets(files)
  statusMessage=player.tr("Importados: %1 · Já disponíveis: %2").arg(result.imported).arg(result.duplicates)
  let errors=Array.from(result.errors||[])
  if(errors.length)statusMessage+="\n"+errors.map(e=>e.file+": "+player.tr(e.message)).join("\n")
 }
 contentItem:ColumnLayout {
  spacing:8
  SonarSearchField {clearLabel:player.tr("Limpar pesquisa");id:presetSearch;objectName:"presetSearch";Layout.fillWidth:true;placeholderText:player.tr("Buscar efeito…");color:player.primaryText;selectionColor:player.accent;selectedTextColor:player.themeRoles.accentText;background:SquircleSurface {color:player.base;border.color:player.accent;radius:desktop.fullSquircle?12:3}}
  Label {text:player.tr("Efeitos encontrados: %1").arg(browser.filteredPresets.length);color:player.accent}
  ListView {
   objectName:"presetBrowserList";Layout.fillWidth:true;Layout.fillHeight:true;clip:true
   model:browser.filteredPresets;spacing:2
   delegate:ItemDelegate {
    id:presetRow;objectName:"presetBrowserEntry";required property var modelData;width:ListView.view.width-16;height:36
    highlighted:browser.player.visualPreset===modelData.presetIndex
    contentItem:Text {text:presetRow.modelData.name;textFormat:Text.PlainText;color:presetRow.highlighted?browser.player.accent:browser.player.primaryText;elide:Text.ElideRight;verticalAlignment:Text.AlignVCenter}
    background:SquircleSurface {color:presetRow.highlighted?browser.player.themeRoles.hover:browser.player.themeRoles.menu;border.color:presetRow.highlighted?browser.player.accent:"transparent";radius:desktop.fullSquircle?12:3}
    onClicked:{browser.player.visualPreset=modelData.presetIndex;browser.player.autoVisualPreset=false}
    Accessible.name:modelData.name
   }
   ScrollBar.vertical:OverflowScrollBar {contentItem:Rectangle {implicitWidth:10;radius:desktop.fullSquircle?12:4;color:browser.player.accent}}
  }
  Label {visible:browser.filteredPresets.length===0;text:player.tr("Nenhum efeito encontrado.");color:player.primaryText}
  Label {text:player.tr("A importação copia apenas .milk. Texturas externas não são importadas.");wrapMode:Text.Wrap;Layout.fillWidth:true;color:player.secondaryText;font.pixelSize:11}
  ScrollView {visible:browser.statusMessage!=="";Layout.fillWidth:true;Layout.preferredHeight:Math.min(70,statusText.implicitHeight)
   Label {id:statusText;text:browser.statusMessage;textFormat:Text.PlainText;wrapMode:Text.Wrap;width:browser.availableWidth;color:browser.player.accent;font.pixelSize:11}
  }
  RowLayout {
   MetalButton {objectName:"importPresetsButton";text:player.tr("Importar .milk…");implicitWidth:150;accent:player.accent;goldFinish:player.theme===4;enabled:!!view&&view.presetImportAvailable;onClicked:browser.importFiles(desktop.chooseVisualPresets())}
   Item {Layout.fillWidth:true}
   MetalButton {objectName:"closePresetBrowserButton";text:player.tr("Fechar");implicitWidth:100;accent:player.accent;goldFinish:player.theme===4;onClicked:browser.close()}
  }
 }
}
