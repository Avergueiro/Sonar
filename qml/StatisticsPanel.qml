import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Item {
 id:stats;objectName:"wavesPanel"
 required property var player
 signal closeRequested()
 readonly property var sourceStats:player.statisticsSource
 function translate(s){return player.tr(s)}
 readonly property color accent:player.accent
 readonly property color surface:player.surface
 readonly property color base:player.base
 readonly property bool gold:player.goldTheme
 property int days:0
 property int section:0
 readonly property var summary:reportModel.summary
 StatisticsReport {id:reportModel;source:stats.sourceStats;days:stats.days;active:stats.visible}
 function artistName(s){return player.artistText(s)}
 function duration(s){s=Math.floor(s||0);return Math.floor(s/3600)+"h "+Math.floor(s%3600/60)+"m "+s%60+"s"}
 ColumnLayout {anchors.fill:parent;anchors.margins:0;anchors.topMargin:0;spacing:12
  Label {text:stats.translate("Versão em desenvolvimento. Mais recursos e refinamentos virão nas próximas atualizações.");wrapMode:Text.Wrap;Layout.fillWidth:true;color:stats.player.secondaryText;font.pixelSize:11}
  RowLayout {Layout.fillWidth:true
   ThemeCombo {objectName:"statisticsPeriod";accent:stats.accent;surface:stats.surface;base:stats.base;model:reportModel.periods.map(period=>stats.translate(period.label));currentIndex:reportModel.periods.findIndex(period=>period.days===stats.days);implicitWidth:145;onActivated:stats.days=reportModel.periods[currentIndex].days}
  }
  Label {text:stats.translate("Tempo ouvido")+": "+stats.duration(stats.summary.seconds);font.pixelSize:16;Layout.fillWidth:true;wrapMode:Text.Wrap}
  Label {text:(stats.summary.plays||0)+" "+stats.translate("execuções ouvidas")+" · "+(stats.summary.uniqueTracks||0)+" "+stats.translate("músicas distintas");Layout.fillWidth:true;wrapMode:Text.Wrap}
  Label {objectName:"wavesPrivacyNote";text:stats.translate("Dados salvos somente neste computador.");Layout.fillWidth:true;wrapMode:Text.Wrap;font.pixelSize:12;color:stats.player.secondaryText}
  RowLayout {Layout.fillWidth:true
   Repeater {model:[stats.translate("Artistas"),stats.translate("Álbuns"),stats.translate("Músicas")]
    MetalButton {required property int index;required property string modelData;text:modelData;accent:stats.accent;goldFinish:stats.gold;lit:stats.section===index;Layout.fillWidth:true;onClicked:stats.section=index}
   }
  }
  Label {text:stats.translate("Mais ouvidos por tempo · até 100 resultados");font.pixelSize:12;color:stats.player.secondaryText}
  ListView {id:list;objectName:"wavesList";Layout.fillWidth:true;Layout.fillHeight:true;clip:true;spacing:5
   // Scroll stability under live updates: StatisticsReport republishes the
   // summary every few seconds and every publish is a brand-new JS array.
   // Feeding that straight to `model` resets the view to the top mid-browse.
   // Rows are therefore swapped manually: an unchanged republish keeps the
   // model identity (no reset, no delegate churn) and a changed one restores
   // the user's anchor - first visible row by content key plus pixel offset -
   // right after the swap, so rows prepended above the viewport shift the
   // view instead of jumping back to the top.
   property var currentRows:[]
   property string anchorKey:""
   property real anchorOffset:0
   readonly property real rowStride:73 // delegate height 68 + spacing 5
   function rowKey(row){return row?String(row.artist||row.album||row.title||""):""}
   function rowsEqual(a,b){
    if(a.length!==b.length)return false
    for(var i=0;i<a.length;++i)
     if(rowKey(a[i])!==rowKey(b[i])||(a[i].seconds||0)!==(b[i].seconds||0)||(a[i].plays||0)!==(b[i].plays||0))return false
    return true
   }
   function applyRows(){
    const next=stats.summary[["artists","albums","tracks"][stats.section]]||[]
    if(rowsEqual(currentRows,next))return
    // Remember what the user is looking at before the model swap.
    const first=count>0?Math.max(0,Math.min(count-1,Math.floor(contentY/rowStride))):-1
    list.anchorKey=first>=0?rowKey(currentRows[first]):""
    list.anchorOffset=first>=0?contentY-first*rowStride:0
    currentRows=next
    if(list.anchorKey==="")return
    Qt.callLater(function(){
     var row=-1
     for(var i=0;i<currentRows.length;++i)if(rowKey(currentRows[i])===list.anchorKey){row=i;break}
     if(row<0)return
     contentY=Math.max(0,Math.min(Math.max(0,contentHeight-height),row*rowStride+list.anchorOffset))
    })
   }
   // Live-update reactions. Signal handlers here would bind to the ListView's
   // own properties, so both go through Connections on the panel root; a bare
   // onSectionChanged would additionally collide with ListView.section.
   Connections {target:stats;function onSummaryChanged(){list.applyRows()}function onSectionChanged(){list.anchorKey="";list.currentRows=stats.summary[["artists","albums","tracks"][stats.section]]||[]}}
   Component.onCompleted:applyRows()
   model:list.currentRows
   ScrollBar.vertical:OverflowScrollBar {palette.mid:stats.accent;palette.dark:stats.accent}
   delegate:SquircleSurface {required property var modelData;required property int index;width:list.width-15;height:68;color:index%2?stats.base:stats.surface;radius:desktop.fullSquircle?12:3
    ColumnLayout {anchors.fill:parent;anchors.margins:8;spacing:3
     Label {text:(index+1)+". "+(stats.section===0?stats.artistName(modelData.artist):stats.section===1?modelData.album:modelData.title);textFormat:Text.PlainText;elide:Text.ElideRight;Layout.fillWidth:true;color:stats.accent}
     Label {text:(stats.section!==0?stats.artistName(modelData.artist)+" · ":"")+stats.duration(modelData.seconds)+" · "+modelData.plays+" "+stats.translate("execuções ouvidas");textFormat:Text.PlainText;elide:Text.ElideRight;Layout.fillWidth:true;font.pixelSize:12}
    }
   }
   Label {anchors.centerIn:parent;visible:list.count===0;text:reportModel.loading?stats.translate("Carregando estatísticas…"):stats.translate("Nenhuma reprodução registrada neste período.");wrapMode:Text.Wrap;width:parent.width-20;horizontalAlignment:Text.AlignHCenter}
  }
  Label {visible:stats.sourceStats&&stats.sourceStats.error!=="";text:stats.sourceStats?stats.sourceStats.error:"";wrapMode:Text.Wrap;Layout.fillWidth:true;color:"#f5b099"}
 }
}
