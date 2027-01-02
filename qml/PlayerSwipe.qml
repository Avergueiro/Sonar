import QtQuick

DragHandler {
 id:swipe
 target:null
 property int axis:0
 property real distance:0
 signal horizontalDragged(real delta)
 signal horizontalReleased(real delta)
 signal vertical(int direction)
 onActiveChanged:{
  if(active){axis=0;distance=0}
  else if(axis===1)horizontalReleased(distance)
 }
 onTranslationChanged:{
  if(!active)return
  const x=activeTranslation.x,y=activeTranslation.y
  if(axis===0&&Math.abs(x)>=10&&Math.abs(x)>Math.abs(y)*1.25)axis=1
  if(axis===1){distance=x;horizontalDragged(x)}
  else if(axis===0&&Math.abs(y)>=32&&Math.abs(y)>Math.abs(x)*1.25){
   axis=2
   vertical(y<0?-1:1)
  }
 }
}
