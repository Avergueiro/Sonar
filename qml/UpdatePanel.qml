import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// F3: compact update information panel anchored directly below the title bar
// update bell. Pure view over the UpdateService state exposed through the
// player root (Main.qml): no networking, download or checksum logic lives here.
Item {
 id:panel
 objectName:"updatePanel"
 required property var player
 // Animated open/close mirroring the volume panel (ModernPlayback.qml): the
 // item stays visible while height collapses to 0 and opacity fades, both
 // gated by effectsEnabled.
 property bool open:false
 width:330
 height:panel.open?cardColumn.implicitHeight+24:0
 clip:true
 opacity:panel.open?1:0
 enabled:panel.open
 Behavior on height {NumberAnimation {duration:!panel.player.effectsEnabled?0:240;easing.type:Easing.InOutCubic}}
 Behavior on opacity {NumberAnimation {duration:!panel.player.effectsEnabled?0:180}}
 readonly property bool checking:panel.player.updateBusy&&!panel.player.updateAvailable
 readonly property bool downloading:panel.player.updateBusy&&panel.player.updateAvailable
 Rectangle {
  id:panelCard
  anchors.fill:parent
  anchors.margins:2
  radius:panel.player.lite?5:16
  color:Qt.rgba(panel.player.surface.r,panel.player.surface.g,panel.player.surface.b,.94)
  border.width:1
  border.color:panel.player.themeRoles.border
  ColumnLayout {
   id:cardColumn
   anchors.fill:parent
   anchors.margins:12
   spacing:8
   RowLayout {
    Layout.fillWidth:true
    spacing:8
    Label {
     objectName:"updatePanelTitle"
     Layout.fillWidth:true
     text:panel.player.tr("Atualizações")
     color:panel.player.accent
     font.pixelSize:14
     font.bold:true
     elide:Text.ElideRight
    }
   }
   Label {
    objectName:"updatePanelStatus"
    Layout.fillWidth:true
    visible:text!==""
    wrapMode:Text.Wrap
    font.pixelSize:11
    color:panel.player.secondaryText
    text:panel.player.updateStatusText!==""?panel.player.tr(panel.player.updateStatusText):panel.checking?panel.player.tr("Buscando atualização…"):""
   }
   ProgressBar {
    objectName:"updatePanelProgress"
    Layout.fillWidth:true
    visible:panel.checking||panel.downloading
    value:panel.player.updateProgress
    indeterminate:panel.player.updateProgress===0
   }
   ColumnLayout {
    Layout.fillWidth:true
    spacing:2
    Label {
     objectName:"updatePanelCurrentVersion"
     Layout.fillWidth:true
     text:panel.player.tr("Versão instalada")+": "+panel.player.updateCurrentVersion
     font.pixelSize:11
     color:panel.player.secondaryText
     elide:Text.ElideRight
    }
    Label {
     objectName:"updatePanelLatestVersion"
     Layout.fillWidth:true
     visible:panel.player.updateAvailable
     text:panel.player.tr("Nova versão")+": "+panel.player.updateLatestVersion
     font.pixelSize:12
     font.bold:true
     color:panel.player.accent
     elide:Text.ElideRight
    }
    Label {
     objectName:"updatePanelReleaseDate"
     Layout.fillWidth:true
     visible:panel.player.updateDate!==""
     text:panel.player.tr("Publicada em")+": "+panel.player.formatReleaseDate(panel.player.updateDate)
     font.pixelSize:11
     color:panel.player.secondaryText
     elide:Text.ElideRight
    }
    Label {
     objectName:"updatePanelSize"
     Layout.fillWidth:true
     visible:panel.player.updateSize>0
     text:panel.player.tr("Tamanho")+": "+panel.player.formatUpdateSize(panel.player.updateSize)
     font.pixelSize:11
     color:panel.player.secondaryText
     elide:Text.ElideRight
    }
    Label {
     objectName:"updatePanelNotes"
     Layout.fillWidth:true
     visible:panel.player.updateNotes!==""
     wrapMode:Text.Wrap
     maximumLineCount:5
     elide:Text.ElideMiddle
     font.pixelSize:11
     color:panel.player.primaryText
     text:panel.player.updateNotes
    }
   }
   Label {
    objectName:"updatePanelReady"
    Layout.fillWidth:true
    visible:panel.player.updateDownloaded
    wrapMode:Text.Wrap
    font.pixelSize:11
    color:panel.player.accent
    text:panel.player.tr("Pacote verificado e pronto para instalar.")
   }
   RowLayout {
    Layout.fillWidth:true
    MetalButton {
     objectName:"updatePanelAction"
     text:panel.player.tr("Atualizar agora")
     accent:panel.player.accent
     Layout.fillWidth:true
     visible:panel.player.updateAvailable&&!panel.player.updateDownloaded&&!panel.player.updateBusy
     onClicked:panel.player.startUpdateDownload()
    }
   }
  }
 }
}
