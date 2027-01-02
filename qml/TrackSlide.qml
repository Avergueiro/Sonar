import QtQuick

Item {
 id:slide
 required property var playback
 required property real travel
 property bool animated:true
 property real offset:0
 property int direction:0
 property var preview:({})
 property string origin:""
 property bool commit:false
 function drag(delta){
  if(settle.running)return
  if(!playback.current.id)return
  if(!origin)origin=playback.current.id
  const nextDirection=delta<0?1:-1
  if(direction!==nextDirection){direction=nextDirection;preview=playback.neighbor(direction)}
  offset=Math.max(-travel,Math.min(travel,delta))/(preview.id?1:4)
 }
 function release(delta){
  if(settle.running||!origin)return
  commit=!!preview.id&&Math.abs(delta)>=Math.min(64,travel*.28)
  settle.to=commit?-direction*travel:0
  settle.start()
 }
 NumberAnimation {
  id:settle
  target:slide;property:"offset";duration:slide.animated?150:0;easing.type:Easing.OutCubic
  onFinished:{
   const canCommit=slide.commit&&slide.playback.current.id===slide.origin&&
      slide.playback.neighbor(slide.direction).id===slide.preview.id
   const direction=slide.direction
   slide.offset=0;slide.direction=0;slide.preview=({});slide.origin="";slide.commit=false
   if(canCommit){
    if(direction>0)slide.playback.next()
    else slide.playback.previous()
   }
  }
 }
}
