import QtQuick

Item {
 id:art
 property string preferredSource:""
 property string fallbackSource:""
 property string identity:""
 property var identityBounds
 property bool settled:true
 property string displayedSource:""
 property bool hasArtwork:false
 property bool primaryMissing:false
 property string wantedSource:""
 property bool initialized:false
 property int displayedIndex:-1
 property int pendingIndex:0
 readonly property var buffers:[first,second]
 readonly property int status:hasArtwork?buffers[displayedIndex].status:(buffers[pendingIndex]?buffers[pendingIndex].status:Image.Null)
 readonly property url source:displayedSource
 implicitWidth:hasArtwork?buffers[displayedIndex].implicitWidth:0
 implicitHeight:hasArtwork?buffers[displayedIndex].implicitHeight:0
 function load(url){
  wantedSource=url;pendingIndex=displayedIndex===0?1:0
  buffers[pendingIndex].source=url
  if(buffers[pendingIndex].status===Image.Ready||buffers[pendingIndex].status===Image.Error)Qt.callLater(finish)
 }
 function resolve(){
  primaryMissing=false
  if(preferredSource)load(preferredSource)
  else if(fallbackSource)load(fallbackSource)
  else if(settled){wantedSource="";hasArtwork=false;displayedSource=""}
 }
 function finish(){
  const pending=buffers[pendingIndex];if(!pending)return
  if(pending.status!==Image.Ready&&pending.status!==Image.Error)return
  if(String(pending.source)!==wantedSource)return
  if(pending.status===Image.Ready&&pending.implicitWidth>1){displayedIndex=pendingIndex;displayedSource=wantedSource;hasArtwork=true;return}
  primaryMissing=true
  if(fallbackSource&&wantedSource!==fallbackSource){load(fallbackSource);return}
  if(settled){hasArtwork=false;displayedSource=""}
 }
 onPreferredSourceChanged:if(initialized)resolve()
 onFallbackSourceChanged:{if(!initialized)return;if(primaryMissing&&fallbackSource)load(fallbackSource);else if(!preferredSource)resolve()}
 onSettledChanged:if(settled&&primaryMissing)finish()
 Component.onCompleted:{initialized=true;resolve()}
 Image {
  anchors.fill:parent
  anchors.margins:art.identityBounds?Math.min(art.width,art.height)*0.03:0
  source:"qrc:/references/"+art.identity
  sourceClipRect:art.identityBounds?Qt.rect(...art.identityBounds):Qt.rect(0,0,0,0)
  fillMode:Image.PreserveAspectFit
  horizontalAlignment:Image.AlignHCenter
  verticalAlignment:Image.AlignVCenter
  mipmap:true
  visible:!art.hasArtwork
 }
 Image {id:first;anchors.fill:parent;sourceSize:Qt.size(1024,1024);asynchronous:true;fillMode:Image.PreserveAspectCrop;mipmap:true;visible:art.hasArtwork&&art.displayedIndex===0;onStatusChanged:if(art.pendingIndex===0)art.finish()}
 Image {id:second;anchors.fill:parent;sourceSize:Qt.size(1024,1024);asynchronous:true;fillMode:Image.PreserveAspectCrop;mipmap:true;visible:art.hasArtwork&&art.displayedIndex===1;onStatusChanged:if(art.pendingIndex===1)art.finish()}
}
