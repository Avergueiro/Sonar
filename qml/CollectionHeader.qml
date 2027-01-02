import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Pane {
 id:header
 required property var player
 Layout.fillWidth:true
 padding:12
 Layout.preferredHeight:96
 Layout.minimumHeight:96
 Layout.maximumHeight:96
 background:SquircleSurface {
  function glassTint(source,light,alpha){
   const gray=.2126*source.r+.7152*source.g+.0722*source.b
   const saturation=header.player.collectionGlassSaturation
   const neutral=(1-light)*gray+light
   const tint=(channel)=>neutral+(channel-gray)*saturation*(1-light)
   return Qt.rgba(tint(source.r),tint(source.g),tint(source.b),alpha*header.player.collectionGlassOpacity)
  }
  radius:20
  topColor:glassTint(header.player.surface,.28,1)
  bottomColor:glassTint(header.player.base,.12,.8)
  border.color:glassTint(header.player.surface,.7,.85)
 }
}
