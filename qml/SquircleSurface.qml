import QtQuick
import QtQuick.Shapes

// CurveRenderer keeps subpixel coverage at the edge instead of a binary pixel mask.
Item {
 id: surface
 property color color:"transparent"
 property real radius:3
 property var cornerRadii:[radius,radius,radius,radius] // TL, TR, BR, BL
 property color topColor:color
 property color bottomColor:color
 component Outline:QtObject {property color color:"transparent";property real width:1}
 property Outline border:Outline {}
 function outline(){
  let inset=border.width/2,w=Math.max(0,width-inset*2),h=Math.max(0,height-inset*2)
  let r=cornerRadii.map(v=>Math.max(0,Math.min(v,Math.min(w,h)/2))),k=0.82
  let [tl,tr,br,bl]=r,x=inset,y=inset
  return `M ${x+tl} ${y} H ${x+w-tr} C ${x+w-tr+k*tr} ${y} ${x+w} ${y+tr-k*tr} ${x+w} ${y+tr} V ${y+h-br} C ${x+w} ${y+h-br+k*br} ${x+w-br+k*br} ${y+h} ${x+w-br} ${y+h} H ${x+bl} C ${x+bl-k*bl} ${y+h} ${x} ${y+h-bl+k*bl} ${x} ${y+h-bl} V ${y+tl} C ${x} ${y+tl-k*tl} ${x+tl-k*tl} ${y} ${x+tl} ${y} Z`
 }
 Shape {
  anchors.fill:parent;preferredRendererType:Shape.CurveRenderer
  ShapePath {
   strokeColor:surface.border.color;strokeWidth:surface.border.width
   fillGradient:LinearGradient {x1:0;y1:0;x2:0;y2:surface.height
    GradientStop {position:0;color:surface.topColor}
    GradientStop {position:1;color:surface.bottomColor}
   }
   PathSvg {path:surface.outline()}
  }
 }
}
