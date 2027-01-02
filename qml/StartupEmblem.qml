import QtQuick

Image {
 objectName:"startupEmblem"
 // The launcher, title bar, tray and intro share the fixed Sonar identity.
 readonly property point emblemCenter:Qt.point(355.5,355.5)
 anchors.centerIn:parent
 anchors.horizontalCenterOffset:width*(0.5-emblemCenter.x/711)
 anchors.verticalCenterOffset:height*(0.5-emblemCenter.y/711)
 width:parent.width
 height:parent.height
 source:"qrc:/references/icons-modes/sonar-brand-unified.png"
 fillMode:Image.PreserveAspectFit
 smooth:true
 mipmap:true
}
