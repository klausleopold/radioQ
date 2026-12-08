import QtQuick
import "Suite.js" as Suite
Item {
 id: icon
 property string name: ""
 property color color: "#606875"
 property alias status: artwork.status
 property alias source: artwork.source
 property alias sourceSize: artwork.sourceSize
 implicitWidth:16;implicitHeight:16
 Image {
  id:artwork;anchors.fill:parent
  sourceSize.width:Math.max(1,Math.round(icon.width*2))
  sourceSize.height:Math.max(1,Math.round(icon.height*2))
  source:icon.name ? Suite.icon(icon.name,icon.color) : ""
  fillMode:Image.PreserveAspectFit
 }
}
