import QtQuick
Item {
 id:root
 property color accent:"#c7d95b"
 property bool running:false
 property bool simulated:true
 property var sourceLevels:[]
 property real phase:0
 property int barCount:Math.max(8,Math.min(40,Math.floor(width/4)))
 property real activity:running?1:0
 property var levels:[]
 property var peaks:[]
 property var holds:[]
 property var bandOrder:shuffledBands(barCount)
 function shuffledBands(count){let a=[];for(let i=0;i<count;i++)a.push(i);for(let i=count-1;i>0;i--){let j=Math.floor(Math.random()*(i+1)),v=a[i];a[i]=a[j];a[j]=v}return a}
 function bounded(value){const n=Number(value);return isFinite(n)?Math.max(0,Math.min(1,n)):0}
 Behavior on activity {NumberAnimation {duration:380;easing.type:Easing.OutCubic}}
 function tick(){
  if(running)phase+=0.063
  let values=[],tops=[],timers=[]
  for(let i=0;i<barCount;i++){
   let target=0
   if(running){
    if(simulated)target=0.12+0.74*Math.abs(Math.sin(i*0.61+phase)*Math.sin(i*0.13+phase*0.3))
    else {let begin=Math.floor(i*sourceLevels.length/barCount),end=Math.max(begin+1,Math.floor((i+1)*sourceLevels.length/barCount));for(let j=begin;j<end;j++)target=Math.max(target,bounded(sourceLevels[j]))}
   }
   const previous=bounded(levels[i]),level=previous+(target-previous)*(target>previous?0.55:0.16)
   let peak=bounded(peaks[i]),hold=holds[i]||0
   if(level>=peak){peak=level;hold=0.22}else if(hold>0)hold-=0.016;else peak=Math.max(level,peak-0.007)
   values.push(level<0.001?0:level);tops.push(peak<0.001?0:peak);timers.push(hold)
  }
  levels=values;peaks=tops;holds=timers
 }
 Timer {interval:16;running:root.visible&&(root.running||root.activity>0||root.peaks.some(p=>p>0));repeat:true;onTriggered:root.tick()}
 onLevelsChanged:bars.requestPaint()
 onPeaksChanged:bars.requestPaint()
 onActivityChanged:bars.requestPaint()
 onAccentChanged:bars.requestPaint()
 onBandOrderChanged:bars.requestPaint()
 Canvas {
  id:bars;objectName:"spectrumBars";anchors.fill:parent
  onWidthChanged:requestPaint();onHeightChanged:requestPaint()
  onPaint:{
   // A single bounded image avoids separate animated gradient scene-graph geometry.
   const c=getContext("2d");c.clearRect(0,0,width,height)
   if(width<=0||height<=0)return
   const gap=2,bw=Math.max(1,(width-gap*(root.barCount-1))/root.barCount),minimum=Math.min(2,height)
   const gradient=c.createLinearGradient(0,0,0,height);gradient.addColorStop(0,root.accent);gradient.addColorStop(1,Qt.darker(root.accent,2.6))
   for(let i=0;i<root.barCount;i++){
    const band=root.bandOrder[i]===undefined?i:root.bandOrder[i],x=Math.round(i*(bw+gap)),right=Math.min(width,Math.round(i*(bw+gap)+bw))
    const h=Math.max(minimum,root.activity*root.bounded(root.levels[band])*height)
    c.fillStyle=h<=minimum?Qt.darker(root.accent,1.4):gradient;c.fillRect(x,Math.max(0,height-h),Math.max(1,right-x),h)
    if(root.activity>0&&root.bounded(root.peaks[band])>0){c.globalAlpha=root.activity;c.fillStyle=Qt.lighter(root.accent,1.35);c.fillRect(x,Math.max(0,height-root.bounded(root.peaks[band])*height-2),Math.max(1,right-x),Math.min(2,height));c.globalAlpha=1}
   }
  }
 }
}
