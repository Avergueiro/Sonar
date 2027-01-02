.pragma library
function trace(c,width,height,radii,inset){
 var x=inset,y=inset,w=Math.max(0,width-inset*2),h=Math.max(0,height-inset*2),k=.82;
 var r=radii.map(v=>Math.max(0,Math.min(v-inset,Math.min(w,h)/2))),tl=r[0],tr=r[1],br=r[2],bl=r[3];
 c.beginPath();c.moveTo(x+tl,y);c.lineTo(x+w-tr,y);c.bezierCurveTo(x+w-tr+k*tr,y,x+w,y+tr-k*tr,x+w,y+tr);c.lineTo(x+w,y+h-br);c.bezierCurveTo(x+w,y+h-br+k*br,x+w-br+k*br,y+h,x+w-br,y+h);c.lineTo(x+bl,y+h);c.bezierCurveTo(x+bl-k*bl,y+h,x,y+h-bl+k*bl,x,y+h-bl);c.lineTo(x,y+tl);c.bezierCurveTo(x,y+tl-k*tl,x+tl-k*tl,y,x+tl,y);c.closePath();
}
