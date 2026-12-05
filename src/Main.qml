import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
ApplicationWindow {
    id: win
    visible: true
    title: "radioQ"
    width: 900; height: 590
    minimumWidth: 620; minimumHeight: 400
    font.family: "Noto Sans"
    font.pixelSize: 13
    color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground
    property int mode: 0
    property color muted: Qt.alpha(theme.foreground, 0.65)
    property color line: Qt.alpha(theme.foreground, 0.24)
    property var station: backend.current
    function refresh() { backend.browse(mode, search.text, country.currentValue); list.currentIndex = 0 }
    Component.onCompleted: refresh()
    Shortcut { sequence: "Ctrl+F"; onActivated: search.forceActiveFocus() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: Qt.quit() }
    Shortcut { sequence: "Space"; enabled: !search.activeFocus && !add.opened; onActivated: backend.toggle() }
    Shortcut { sequence: "Ctrl+D"; onActivated: add.open() }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Shortcut { sequence: "Down"; enabled: !search.activeFocus && !add.opened && !country.activeFocus; onActivated: { list.forceActiveFocus(); list.incrementCurrentIndex() } }
    Shortcut { sequence: "Up"; enabled: !search.activeFocus && !add.opened && !country.activeFocus; onActivated: { list.forceActiveFocus(); list.decrementCurrentIndex() } }
    Shortcut { sequence: "Return"; enabled: list.activeFocus; onActivated: backend.play(list.currentIndex) }
    component Rule: Rectangle { color: win.line; implicitHeight: 1 }
    component Caption: Label { color: win.muted; font.pixelSize: 12 }
    component Logo: Rectangle {
        property var entry: ({})
        color: Qt.alpha(theme.foreground, .10)
        radius: theme.radius
        Label { anchors.centerIn: parent; width: parent.width - 8; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: (parent.entry.name || "—").slice(0, 12); font.bold: true; font.pixelSize: Math.min(16, parent.width / 4) }
        Image { anchors.fill: parent; source: parent.entry.favicon || ""; fillMode: Image.PreserveAspectFit; asynchronous: true; visible: status === Image.Ready }
    }
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true
        ColumnLayout {
            anchors.fill: parent; spacing: 0
            RowLayout {
                Layout.fillWidth: true; Layout.leftMargin: 14; Layout.rightMargin: 14
                Repeater {
                    model: [qsTr("Favorites"), qsTr("Discover"), qsTr("Recently played")]
                    delegate: Button { id: tabButton
                        required property int index
                        required property string modelData
                        text: modelData
                        flat: true
                        implicitHeight: 34
                        font.bold: win.mode === index
                        onClicked: { win.mode = index; refresh() }
                        background: Rectangle {
                            color: tabButton.visualFocus ? Qt.alpha(theme.accent,.15) : "transparent"
                            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 2; color: theme.accent; visible: win.mode === index }
                        }
                    }
                }
                Item { Layout.fillWidth: true }
                Button { text: "+"; Accessible.name: qsTr("Add station"); onClicked: add.open() }
            }
            Rule { Layout.fillWidth: true }
            RowLayout {
                Layout.fillWidth: true; Layout.fillHeight: true; spacing: 0
                ColumnLayout {
                    Layout.preferredWidth: win.width * .55; Layout.fillHeight: true
                    Layout.margins: 14; spacing: 8
                    RowLayout {
                        Layout.fillWidth: true
                        TextField { id: search; implicitHeight: 36; Layout.fillWidth: true; placeholderText: qsTr("Search stations"); onTextEdited: debounce.restart(); onAccepted: refresh() }
                        ComboBox {
                            id: country
                            implicitHeight: 36
                            textRole: "label"; valueRole: "code"
                            model: [{label:qsTr("All countries"),code:""},{label:qsTr("Austria"),code:"AT"},{label:qsTr("Germany"),code:"DE"},{label:qsTr("Spain"),code:"ES"},{label:qsTr("United Kingdom"),code:"GB"},{label:qsTr("USA"),code:"US"}]
                            onActivated: refresh()
                        }
                    }
                    Timer { id: debounce; interval: 350; onTriggered: refresh() }
                    Label { text: [qsTr("Favorites"),qsTr("Discover"),qsTr("Recently played")][win.mode]; font.pixelSize: 20; font.bold: true }
                    ListView {
                        id: list; objectName: "stations"
                        Layout.fillWidth: true; Layout.fillHeight: true; clip: true; focus: true
                        model: backend.stations
                        delegate: Rectangle {
                            required property var modelData
                            required property int index
                            width: list.width; height: 54
                            color: "transparent"; radius: theme.radius
                            border.width: ListView.isCurrentItem ? 1 : 0; border.color: theme.accent
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 6; spacing: 10
                                Logo { entry: modelData; Layout.preferredWidth: 38; Layout.preferredHeight: 38 }
                                ColumnLayout {
                                    Layout.fillWidth: true; spacing: 3
                                    Label { text: modelData.name || ""; font.pixelSize: 14; font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight }
                                    Caption { text: [modelData.country,modelData.tags].filter(Boolean).join(" · "); Layout.fillWidth: true; elide: Text.ElideRight }
                                }
                                Label { text: "▮▮▮"; color: theme.accent; visible: backend.playing && modelData.url_resolved === win.station.url_resolved }
                            }
                            Rule { anchors.bottom: parent.bottom; width: parent.width; visible: !parent.ListView.isCurrentItem }
                            MouseArea { anchors.fill: parent; onClicked: { list.currentIndex = index; list.forceActiveFocus(); backend.play(index) } }
                        }
                        ScrollBar.vertical: ScrollBar {}
                        Caption { anchors.centerIn: parent; width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; visible: list.count === 0; text: backend.status || (win.mode === 0 ? qsTr("Find stations in Discover and save them here.") : qsTr("No stations found")) }
                    }
                }
                Rectangle { Layout.fillHeight: true; Layout.preferredWidth: 1; color: win.line }
                ColumnLayout {
                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 20; spacing: 12
                    Item { Layout.preferredHeight: 12 }
                    Caption { text: qsTr("NOW PLAYING"); font.bold: true }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 12
                        Logo { entry: win.station; Layout.preferredWidth: 64; Layout.preferredHeight: 64 }
                        ColumnLayout {
                            Layout.fillWidth: true
                            Label { text: win.station.name || qsTr("Choose a station"); font.pixelSize: 20; font.bold: true; Layout.fillWidth: true; wrapMode: Text.Wrap }
                            Caption { text: win.station.country || ""; Layout.fillWidth: true; wrapMode: Text.Wrap }
                        }
                    }
                    Label { text: backend.title; font.pixelSize: 18; Layout.fillWidth: true; wrapMode: Text.Wrap; visible: text.length > 0 }
                    Caption { text: backend.status || (backend.playing ? qsTr("Live") : ""); Layout.fillWidth: true; wrapMode: Text.Wrap }
                    Item { Layout.fillHeight: true }
                }
            }
            Rule { Layout.fillWidth: true }
            RowLayout {
                Layout.fillWidth: true; Layout.preferredHeight: 60; Layout.leftMargin: 14; Layout.rightMargin: 14; spacing: 10
                Logo { entry: win.station; Layout.preferredWidth: 38; Layout.preferredHeight: 38 }
                ColumnLayout { Layout.fillWidth: true; Label { text: win.station.name || "radioQ"; font.bold: true; font.pixelSize: 14 } Caption { text: backend.playing ? qsTr("Live") : qsTr("Stopped") } }
                Button { objectName: "playButton"; text: backend.playing ? "Ⅱ" : "▶"; Accessible.name: qsTr("Play or stop"); font.pixelSize: 20; onClicked: backend.toggle() }
                Button { text: backend.favorite ? "♥" : "♡"; Accessible.name: qsTr("Toggle favorite"); font.pixelSize: 20; enabled: !!win.station.name; onClicked: backend.toggleFavorite() }
                Item { Layout.fillWidth: true }
                Label { text: "◖))"; font.pixelSize: 18 }
                Slider { Layout.preferredWidth: 150; from: 0; to: 1; value: backend.volume; onMoved: backend.volume = value; Accessible.name: qsTr("Volume") }
            }
        }
    }
    Dialog {
        id: add; title: qsTr("Add station"); anchors.centerIn: parent; modal: true; standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: nameField.forceActiveFocus()
        onAccepted: { win.mode=0; search.clear(); country.currentIndex=0; backend.addStation(nameField.text,urlField.text) }
        ColumnLayout { TextField { id: nameField; placeholderText: qsTr("Name"); Layout.preferredWidth: 330 } TextField { id: urlField; placeholderText: qsTr("Stream URL"); Layout.fillWidth: true } }
    }
    Dialog { id: help; objectName: "help"; title: qsTr("Shortcuts"); anchors.centerIn: parent; modal: true; standardButtons: Dialog.Close
        Label { text: "Ctrl+F   " + qsTr("Search stations") + "\nCtrl+D   " + qsTr("Add station") + "\nSpace   " + qsTr("Play or stop") + "\n↑ ↓ Enter   " + qsTr("Choose a station") + "\nCtrl+Q   " + qsTr("Quit") }
    }
}
