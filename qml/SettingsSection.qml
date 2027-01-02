import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
ColumnLayout {
 property string title:""
 property color accent:"#b6f52a"
 spacing:10
 Layout.topMargin:16
 Rectangle {Layout.fillWidth:true;implicitHeight:1;color:Qt.rgba(accent.r,accent.g,accent.b,.28)}
 Label {text:parent.title;color:parent.accent;font.bold:true;font.pixelSize:13}
}
