import QtQuick

Item {
 id:selection
 required property var player
 required property var catalogSource
 property int pending:0
 property var ids:[]
 property bool available:true
 readonly property bool loading:pending!==0
 property int seed:Math.floor(Math.random()*2147483647)
 signal completed()

 function clear(){
  pending=0
  ids=[]
  available=true
 }
 function load(rule,newSession){
  clear()
  if(newSession)seed=Math.floor(Math.random()*2147483647)
  const criterion=rule.criterion
  if(criterion==="favorite"){
   const view=2
   ids=catalogSource.idsForTracks(catalogSource.filteredTracks(view,"",0,true))
   available=true
   Qt.callLater(function(){selection.completed()})
   return
  }
  pending=player.statisticsSource.requestExplore(rule,catalogSource.exploreCandidates(),seed)
 }
 Connections {
  target:selection.player.statisticsSource
  function onExploreReady(request,ids,available){
   if(request!==selection.pending)return
   selection.ids=ids
   selection.available=available
   selection.pending=0
   selection.completed()
  }
 }
}
