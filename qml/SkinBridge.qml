import QtQuick

// A presentation-independent facade over the existing Sonar controller.
// Its lifetime belongs to Main, so replacing a skin never replaces playback.
QtObject {
 id: bridge
 required property var host
 objectName: "skinBridge"
 readonly property bool playing: host.playing
 readonly property bool loading: !host.demoMode && audioEngine.loading
 readonly property real position: host.position
 readonly property real duration: host.trackDuration
 readonly property real volume: host.soundVolume
 readonly property bool muted: volume === 0
 readonly property bool shuffle: host.shuffle
 readonly property int repeatMode: host.repeatMode
 readonly property string title: host.current.title || ""
 readonly property string artist: host.artistText(host.current.artist || "")
 readonly property string metadata: artist ? artist + " -- " + title : title
 readonly property string positionText: host.time(position)
 readonly property string currentId:host.current.id||""
 readonly property url coverUrl:host.current.cover||("qrc:/references/"+host.identity)
 readonly property var playlistTracks:catalog.filterTracks(host.allTracks,0,"",0,true)
 readonly property bool canPlay: !!host.current.id || host.rows.some(function(t){return !t.missing})
 readonly property bool canPause: playing || loading
 readonly property bool canSeek: host.demoMode ? !!host.current.id : audioEngine.seekable
 readonly property var equalizerBands: host.eqValues
 readonly property string visualTitle:host.activeVisualizationView&&host.activeVisualizationView.presetNames.length?host.activeVisualizationView.presetNames[host.visualPreset]||"projectM":"Spectrum"
 signal panelRequested(string panel)
 signal commandRejected(string command)

 function legacySearchUrl(value){let query=String(value||"").trim();return query.length>0&&query.length<=400?"https://www.google.com/search?q="+encodeURIComponent(query):""}
 function execute(command, value) {
  switch (command) {
   case "legacySearch":let url=legacySearchUrl(value);return url!==""&&Qt.openUrlExternally(url)
   case "play":
    if (!canPlay) return false
    if (!host.current.id) host.start(host.rows.find(function(t){return !t.missing}))
    else host.mediaCommand("Play", 0)
    return true
   case "pause":host.mediaCommand("Pause", 0);return true
   case "track":
    let track=catalog.trackById(String(value))
    if(!track.id||track.missing)return false
    // Native playlist selection follows its own full list, not a search/filter
    // left behind in the hidden modern presentation.
    host.queue=catalog.idsForTracks(playlistTracks);host.queueView=0
    host.playTrack(track,false);return true
   case "playPause":host.togglePlayback();return true
   case "stop":host.mediaCommand("Stop", 0);return true
   case "seekRelative":
    if(!isFinite(Number(value)))return false
    return execute("seek",position+Number(value))
   case "volumeStep":
    if(!isFinite(Number(value)))return false
    return execute("volume",volume+Number(value))
   case "eqPresetPrevious":host.cycleEqualizerPreset(-1);return true
   case "eqPresetNext":host.cycleEqualizerPreset(1);return true
   case "previous":host.advance(-1, false);return true
   case "next":host.advance(1, false);return true
   case "seek":
    if (!canSeek || !isFinite(Number(value))) return false
    host.seekPosition(Math.max(0, Math.min(duration, Number(value))));return true
   case "volume":
    if (!isFinite(Number(value))) return false
    host.soundVolume=Math.max(0, Math.min(100, Number(value)));return true
   case "eqTone":
    if(!value || ![0,9].includes(Number(value.band)) || !isFinite(Number(value.gain)))return false
    let bass=Number(value.band)===0?Number(value.gain):Number(host.eqValues[0])
    let treble=Number(value.band)===9?Number(value.gain):Number(host.eqValues[9])
    bass=Math.max(-12,Math.min(12,bass));treble=Math.max(-12,Math.min(12,treble))
    host.eqValues=Array.from({length:10},(_,i)=>bass+(treble-bass)*i/9)
    return true
   case "eqBand":
    if(!value || !Number.isInteger(Number(value.band)) || Number(value.band)<0 || Number(value.band)>9 || !isFinite(Number(value.gain)))return false
    let bands=Array.from(host.eqValues)
    bands[Number(value.band)]=Math.max(-12,Math.min(12,Number(value.gain)))
    host.eqValues=bands;return true
   case "eqReset":host.resetEqualizer();return true
   case "mute":
    if (!muted) {host.previousVolume=volume;host.soundVolume=0}
    else host.soundVolume=host.previousVolume>0?host.previousVolume:70
    return true
   case "shuffle":host.shuffle=!host.shuffle;return true
   case "repeat":host.repeatMode=(host.repeatMode+1)%3;return true
   case "library":panelRequested("playlist");return true
   case "eq":case "lyrics":panelRequested(command);return true
   case "import":host.importAudio();return true
   case "settings":host.openSkinSettings();return true
   case "modern":host.selectSkin(0);return true
   case "visualization":host.setMode(2);return true
   case "visualNext":return host.cycleSkinVisual(1)
   case "visualPrevious":return host.cycleSkinVisual(-1)
   case "minimize":host.showMinimized();return true
   case "close":host.close();return true
  }
  commandRejected(command)
  return false
 }

 // Explicitly supported WMP bindings. No eval(), COM or legacy DLLs.
 function binding(expression, fallback) {
  let gain=/^wmpprop:eq\.gainlevel(10|[1-9])$/.exec(String(expression).toLowerCase())
  if(gain)return equalizerBands[Number(gain[1])-1]
  switch (String(expression).toLowerCase()) {
   case "wmpprop:player.controls.currentposition":return position
   case "wmpprop:player.controls.currentpositionstring":return positionText
   case "wmpprop:player.currentmedia.duration":return duration
   case "wmpprop:player.currentmedia.name":return title
   case "wmpprop:player.settings.volume":return volume
   case "wmpprop:player.settings.mute":return muted
   case "wmpenabled:player.controls.pause":return canPause
   case "wmpenabled:player.controls.play":return canPlay
   case "sonar:metadata":return metadata
   case "sonar:artist":return artist
   case "sonar:album":return host.current.album||""
   case "sonar:notplaying":return !canPause
   case "sonar:durationtext":return host.time(duration)
   case "sonar:playbackstatus":return playing?host.tr("Reproduzindo"):host.tr("Pausado / parado")
   case "sonar:eqpresettitle":
    let index=host.matchedEqualizerPreset()
    return index<0?host.tr("Personalizado"):[host.tr("Flat"),"Rock","Vocal",host.tr("Graves"),host.tr("Agudos"),host.tr("Eletrônica")][index]
   case "sonar:visualtitle":return visualTitle
   case "true":return true
   case "false":return false
  }
  return fallback
 }
 function active(command) {
  return command==="shuffle"?shuffle:command==="repeat"?repeatMode!==0:command==="mute"?muted:
         command==="playPause"||command==="pause"?playing:false
 }
}
