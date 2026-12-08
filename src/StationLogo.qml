import QtQuick
import QtQuick.Controls

Item {
    id: logo
    property var entry: ({})
    Label {
        visible: artwork.status !== Image.Ready
        anchors.fill: parent
        anchors.margins: 3
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        text: logo.entry.name || "—"
        font.bold: true
        font.pixelSize: Math.min(14, logo.width / 4)
    }
    Image {
        id: artwork
        anchors.fill: parent
        source: { let revision = backend.revision; return backend.cover(logo.entry) }
        sourceSize.width: Math.ceil(width * 2)
        sourceSize.height: Math.ceil(height * 2)
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        visible: status === Image.Ready
    }
}
