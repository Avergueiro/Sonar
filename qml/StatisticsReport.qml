import QtQuick

Item {
 id:report
 required property var source
 required property int days
 required property bool active
 readonly property var periods:[
  {days:0,label:"Todo o período"},
  {days:365,label:"1 ano"},
  {days:180,label:"6 meses"},
  {days:90,label:"3 meses"},
  {days:30,label:"1 mês"},
  {days:7,label:"1 semana"}
 ]
 property var summary:({})
 property int pending:0
 readonly property bool loading:pending!==0
 function refresh(){
  if(!report.active||!report.source||report.loading)return
  pending=report.source.requestReport(report.days,100)
 }
 function invalidate(){
  pending=0
  summary={}
  Qt.callLater(refresh)
 }
 onDaysChanged:invalidate()
 onSourceChanged:invalidate()
 onActiveChanged:invalidate()
 Connections {
  target:report.source
  function onReportReady(request,summary){
   if(request!==report.pending)return
   report.summary=summary
   report.pending=0
  }
 }
 Timer {interval:5000;repeat:true;running:report.active;onTriggered:report.refresh()}
}
