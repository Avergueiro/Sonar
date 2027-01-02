// PlaybackControls.qml — shared playback state and command seam (Phase 2D).
// Extracted from Main.qml without behavior change: state, queue view and the
// media command contract move here verbatim, parameterized by the injected
// `host` (the composition-root ApplicationWindow) for the few root helpers
// this code needs: demoMode, rows, emptyTrack, tr(), playTrack(), importAudio().
// `catalog` and `audioEngine` are engine context properties and resolve here
// exactly as they did inside Main.qml.
// Main.qml keeps the instance (id/objectName "playbackControls"), all property
// aliases, and thin delegate functions, so every existing call-site and the
// WindowsMediaIntegration/SMTC invokeMethod("mediaCommand") routing on the
// window keep working unchanged.
import QtQml

QtObject {
 // The composition root (ApplicationWindow "win"). Injected by Main.qml.
 property var host:null
 property var current:host?host.emptyTrack:null
 property bool playing:false
 property int position:0
 readonly property real trackDuration:host.demoMode?(Number(current.seconds)||0):audioEngine.duration
 readonly property var queue:JSON.parse(catalog.playbackIdsJson)
 property bool shuffle:false
 property int repeatMode:0
 readonly property bool loading:audioEngine.loading
 readonly property bool seekable:host.demoMode||audioEngine.seekable
 readonly property var spectrum:audioEngine.spectrum
 function technicalInfo(){
  if(host.demoMode)return "DEMO  |  FLAC · 944 kbps · 44.1 kHz · 16 bit"
  if(audioEngine.loading)return host.tr("Carregando áudio…")
  let parts=[]
  if(current.codec||current.format)parts.push(current.codec||current.format)
  if(current.bitrate)parts.push(Math.round(current.bitrate/1000)+" kbps")
  if(current.sampleRate)parts.push((current.sampleRate/1000).toFixed(1)+" kHz")
  if(current.channels)parts.push(current.channels+host.tr(" canais"))
  return parts.join(" · ")||host.tr("Arquivos locais · GStreamer")
 }
 function toggle(){togglePlayback()}
 function seek(value){seekPosition(value)}
 function neighbor(direction){return catalog.playbackNeighbor(current.id,direction,repeatMode===2).track||({})}
 function previous(){advance(-1,false)}
 function next(){advance(1,false)}
 function toggleShuffle(){shuffle=!shuffle}
 function cycleRepeat(){repeatMode=(repeatMode+1)%3}
 function toggleLiked(){if(current.id)catalog.toggleLiked(current.id)}
 function toggleFavorite(){if(current.id)catalog.toggleFavorite(current.id)}
 // Command layer (moved verbatim; win-scope helpers now go through host).
 function togglePlayback(){
  if(host.demoMode){if(current.id)playing=!playing;return}
  if(audioEngine.playing||audioEngine.loading){audioEngine.pause();return}
  if(!current.id){current=host.rows.find(t=>!t.missing)||host.emptyTrack;if(!current.id)host.importAudio()}
  if(!current.id)return
  if(String(audioEngine.source)===String(current.fileUrl))audioEngine.play()
  else host.playTrack(current,true)
 }
 function mediaCommand(action, value) {
  if(action==="Seek"){seekPosition(value);return}
  if(action==="Stop"){if(host.demoMode){playing=false;position=0}else audioEngine.clear();return}
  if(action==="Pause"){if(host.demoMode)playing=false;else audioEngine.pause();return}
  if(action==="Next"||action==="Previous"){
   let wasPlaying=playing;advance(action==="Next"?1:-1,false)
   if(!wasPlaying){if(host.demoMode)playing=false;else audioEngine.pause()}
   return
  }
  if(action==="Play"&&playing)return
  // Media keys must not open an import dialog when the playlist is empty.
  if(!current.id||current.missing)return
  if(action==="PlayPause"&&playing){if(host.demoMode)playing=false;else audioEngine.pause();return}
  if(action==="Play"||action==="PlayPause"){
   if(host.demoMode)playing=true
   else if(String(audioEngine.source)===String(current.fileUrl))audioEngine.play()
   else host.playTrack(current,true)
  }
 }
 function seekPosition(value){if(host.demoMode)position=Math.round(value);else audioEngine.seek(value)}
 function advance(delta,automatic){
  const currentPosition=host.demoMode?position:audioEngine.position
  if(delta<0&&!automatic&&currentPosition>5){seekPosition(0);return}
  advanceQueue(delta,automatic,false)
 }
 function advanceQueue(delta,automatic,early) {
  if(automatic&&repeatMode===1){host.playTrack(current,false);return}
  let neighbor=catalog.playbackNeighbor(current.id,delta,repeatMode===2)
  if(!neighbor.track){if(early)return;if(automatic){if(host.demoMode)playing=false;else audioEngine.pause()}else if(delta<0)seekPosition(0);return}
  if(neighbor.track)host.playTrack(neighbor.track,false)
 }
}