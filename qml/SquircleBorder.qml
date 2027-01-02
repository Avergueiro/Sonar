import QtQuick
import "SquirclePath.js" as Path
Item {
 id:border
 property color ink:"white"
 property real strokeWidth:2
 property real renderScale:1
 property var radii:[24,24,24,24]
 Canvas {
  id:drawing;width:border.width*border.renderScale;height:border.height*border.renderScale;scale:1/border.renderScale;transformOrigin:Item.TopLeft
  onCanvasSizeChanged:requestPaint()
  Connections {target:border;function onInkChanged(){drawing.requestPaint()} function onStrokeWidthChanged(){drawing.requestPaint()} function onRadiiChanged(){drawing.requestPaint()}}
  onPaint:{const c=getContext("2d");c.reset();c.scale(border.renderScale,border.renderScale);Path.trace(c,border.width,border.height,border.radii,border.strokeWidth/2+1);c.strokeStyle=border.ink;c.lineWidth=border.strokeWidth;c.stroke()}
 }
}
