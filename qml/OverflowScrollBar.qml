import QtQuick
import QtQuick.Controls

ScrollBar {
 property bool available:true
 readonly property bool overflowing:available&&size<0.9999
 policy:overflowing?ScrollBar.AlwaysOn:ScrollBar.AlwaysOff
 visible:overflowing
 active:overflowing
}
