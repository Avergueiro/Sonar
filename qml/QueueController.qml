// QueueController.qml — queue-management seam (Phase 2G).
// Extracted from Main.qml without behavior change: natural-order bookkeeping,
// shuffle/sort reordering, the upcoming-track view, playback-session
// persistence and the SessionQueue model move here verbatim. Parameterized by
// the injected `host` (composition-root ApplicationWindow) for root helpers
// (ready, current, queue, shuffle, repeatMode, selectedId, demoMode,
// emptyTrack, refreshRows, setPendingPlayingTrack) and `settingsBridge` (the
// SettingsBridge id in Main.qml — ids are not reachable through `host`).
// `catalog` is an engine context property and resolves here exactly as in
// Main.qml. Playback state (current/playing/position/shuffle/repeatMode) and
// the queue view stay owned by PlaybackControls and are only referenced via
// host aliases — this component keeps no duplicate queue state.
// Main.qml keeps the instance (id/objectName "queueController"), the public
// aliases and thin delegate functions, so every existing call-site, the
// sessionQueueModel consumers (UpcomingQueue/GameOverlay), the
// upcomingTracks consumer (GameOverlay) and the native
// invokeMethod("savePlaybackSession") routing (main.cpp) keep working.
import QtQml

QtObject {
 // The composition root (ApplicationWindow "win"). Injected by Main.qml.
 property var host:null
 // SettingsBridge instance (id in Main.qml). Injected by Main.qml.
 property var settingsBridge:null
 // --- queue state (moved verbatim from Main.qml) ---
 property var playbackHistory: []
 property int historyCursor:-1
 property bool queueOrderPending:false
 property bool changingQueue:false
 property int queueSortColumn:5
 property bool queueAscending:true
 onQueueSortColumnChanged:if(host.ready)settingsBridge.write("queueSortColumn",queueSortColumn)
 onQueueAscendingChanged:if(host.ready)settingsBridge.write("queueAscending",queueAscending)
 property bool playbackSessionRestored:false
 property var naturalQueue:[]
 // The SessionQueue model instance stays in Main.qml (its id is not
 // addressable from here and cannot be an alias target) and is injected by
 // Main; catalog remains the source of truth for track order.
 property var sessionQueue:null
 // --- handlers forwarded from Main's alias change-signals ---
 function handleQueueChanged(){if(host.ready&&host.current.id)sessionQueue.reconcile(host.current.id,host.queue);if(host.ready&&!changingQueue)queueOrderPending=true}
 function handleShuffleChanged(){if(host.ready&&!changingQueue)reorderForShuffle()}
 // --- methods (moved verbatim; win-scope helpers now go through host) ---
 function mixed(ids){let a=ids.slice();for(let i=a.length-1;i>0;i--){let j=Math.floor(Math.random()*(i+1));let t=a[i];a[i]=a[j];a[j]=t}return a}
 function setQueueOrder(ids){
  changingQueue=true;catalog.detachPlayback();catalog.reorderPlaylist(ids);changingQueue=false
 }
 function applyQueueOrder(force){
  if(changingQueue)return
  const ids=host.queue.slice(),members=new Set(ids)
  let base=naturalQueue.filter(id=>members.has(id)),known=new Set(base)
  const added=ids.filter(id=>!known.has(id)),membershipChanged=base.length!==naturalQueue.length||added.length>0
  base=base.concat(added);naturalQueue=base
  if(host.shuffle||(force===false&&!membershipChanged))return
  const order=catalog.orderPlaybackIds(base,queueSortColumn,queueAscending)
  if(order.join("|")!==ids.join("|"))setQueueOrder(order)
 }
 function savePlaybackSession(){
  if(host.demoMode||!playbackSessionRestored)return
  settingsBridge.write("playbackSession",{trackId:host.current.id||"",shuffle:host.shuffle,repeat:host.repeatMode,naturalOrder:naturalQueue})
 }
 function restorePlaybackSession(){
  if(host.demoMode){applyQueueOrder();return}
  if(playbackSessionRestored||!catalog.libraryReady)return
  playbackSessionRestored=true
  queueOrderPending=false
  const saved=settingsBridge.read("playbackSession",null)
  if(!saved){applyQueueOrder();return}
  const members=new Set(host.queue)
  naturalQueue=Array.isArray(saved.naturalOrder)?saved.naturalOrder.filter(id=>members.has(id)):[]
  const known=new Set(naturalQueue)
  naturalQueue=naturalQueue.concat(host.queue.filter(id=>!known.has(id)))
  changingQueue=true
  host.shuffle=saved.shuffle===true
  host.repeatMode=[0,1,2].includes(saved.repeat)?saved.repeat:0
  changingQueue=false
  const track=catalog.trackById(saved.trackId||"")
  if(track.id&&!track.missing){
   host.current=track
   host.selectedId=track.id
   host.setPendingPlayingTrack(track.id)
   sessionQueue.resetFrom(track.id,host.queue)
  }else host.current=catalog.playbackNeighbor("",1,false).track||host.emptyTrack
 }
 function reorderForShuffle(){
  if(!host.queue.length)return
  if(host.shuffle){applyQueueOrder();setQueueOrder((host.current.id&&host.queue.includes(host.current.id)?[host.current.id]:[]).concat(mixed(host.queue.filter(id=>id!==host.current.id))))}
  else applyQueueOrder()
  host.refreshRows()
 }
 function upcomingTracks(limit){let i=host.queue.indexOf(host.current.id),start=Math.max(0,i+1);return catalog.resolveIds(host.queue.slice(start,limit===undefined?undefined:start+limit))}
}