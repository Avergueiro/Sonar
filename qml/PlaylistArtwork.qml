import QtQuick

SquircleClip {
 id:artwork
 objectName:"playlistArtwork"
 required property var player
 required property var catalogSource
 property string playlistId:""
 property string customSource:""
 property var trackOverride:undefined
 readonly property var tracks:trackOverride!==undefined?trackOverride.slice(0,4):(playlistId?catalogSource.resolveIds(catalogSource.playlistTrackIds(playlistId)).slice(0,4):[])
 maskingEnabled:true;cornerRadii:[14,14,14,14]
 Rectangle {anchors.fill:parent;color:artwork.player.surface}
 Grid {
  anchors.fill:parent;columns:2;rows:2
  Repeater {
   model:4
   delegate:Item {
    required property int index
    width:artwork.width/2;height:artwork.height/2
    readonly property var track:index<artwork.tracks.length?artwork.tracks[index]:null
    Rectangle {anchors.fill:parent;color:Qt.darker(artwork.player.surface,1.15)}
    StableArtwork {
     anchors.fill:parent;visible:!!parent.track
     identity:artwork.player.identity;identityBounds:artwork.player.themeSpec.iconBounds
     preferredSource:parent.track&&parent.track.fileUrl&&parent.track.artworkKey?"image://artwork/"+parent.track.artworkKey+"/preview":""
     fallbackSource:parent.track?parent.track.cover||"":"";settled:true
    }
   }
  }
 }
 Image {anchors.fill:parent;visible:artwork.customSource!=="";source:artwork.customSource;asynchronous:true;cache:false;fillMode:Image.PreserveAspectCrop;sourceSize:Qt.size(320,320);onStatusChanged:if(status===Image.Error)console.warn("[Sonar] Playlist artwork failed to load for playlist",artwork.playlistId||"(smart playlist)")}
 Image {
  anchors.centerIn:parent;width:parent.width*.38;height:width
  source:"qrc:/references/"+artwork.player.identity;fillMode:Image.PreserveAspectFit
  visible:artwork.customSource===""&&artwork.tracks.length===0
 }
}
