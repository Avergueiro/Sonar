import QtQuick
Item {
 id:control
 required property var node
 required property var api
 objectName:"wmpMappedVolume-"+node.id
 focus:true
 Accessible.name:node.label
 Image {anchors.fill:parent;smooth:false;source:control.node.frames[Math.round(Math.max(0,Math.min(100,control.api.volume))/100*(control.node.frames.length-1))]}
 function setFromPoint(x,y){
  let ix=Math.floor(x/width*node.mapWidth),iy=Math.floor(y/height*node.mapHeight)
  if(ix<0||iy<0||ix>=node.mapWidth||iy>=node.mapHeight)return false
  let value=node.mapValues[iy*node.mapWidth+ix]
  if(value<0)return false
  return api.execute("volume",value*100/255)
 }
 MouseArea {
  anchors.fill:parent;hoverEnabled:true;id:mouse
  onPressed:event=>{control.forceActiveFocus();event.accepted=control.setFromPoint(event.x,event.y)}
  onPositionChanged:event=>{if(pressed)control.setFromPoint(event.x,event.y)}
 }
 Keys.onPressed:event=>{
  if(event.key===Qt.Key_Left||event.key===Qt.Key_Down){control.api.execute("volumeStep",-5);event.accepted=true}
  else if(event.key===Qt.Key_Right||event.key===Qt.Key_Up){control.api.execute("volumeStep",5);event.accepted=true}
 }
 SkinToolTip {visible:mouse.containsMouse;text:control.node.label+": "+Math.round(control.api.volume)+"%"}
}
