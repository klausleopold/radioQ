import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtCore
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
    Settings {
        id: keys
        category: "shortcuts"
        property string search: "Ctrl+F"
        property string quit: "Ctrl+Q"
        property string play: "Space"
        property string add: "Ctrl+D"
        property string help: "F1"
        property string down: "Down"
        property string up: "Up"
        property string select: "Return"
        property string favorite: "Ctrl+B"
        property string settings: "Ctrl+,"
        property string moveUp: "Ctrl+Shift+Up"
        property string moveDown: "Ctrl+Shift+Down"
        property string favoritesTab: "1"
        property string discoverTab: "2"
        property string recentTab: "3"
        property string coverEdit: "Ctrl+E"
        property string coverRefresh: "Ctrl+R"
        property string coverReset: "Ctrl+Shift+R"
    }
    property int mode: 0
    property color muted: Qt.alpha(theme.foreground, 0.65)
    property color line: Qt.alpha(theme.foreground, 0.24)
    property var station: backend.current
    function refresh() { backend.browse(mode, search.text, country.currentValue); list.currentIndex = 0 }
    Component.onCompleted: refresh()
    Shortcut { enabled: !preferences.opened && !coverDialog.opened; sequence: keys.search; onActivated: search.forceActiveFocus() }
    Shortcut { enabled: !preferences.opened && !coverDialog.opened; sequence: keys.quit; onActivated: Qt.quit() }
    Shortcut { sequence: keys.play; enabled: !search.activeFocus && !add.opened && !preferences.opened && !help.opened && !coverDialog.opened; onActivated: backend.toggle() }
    Shortcut { enabled: !preferences.opened && !coverDialog.opened; sequence: keys.add; onActivated: add.open() }
    Shortcut { enabled: !preferences.opened && !coverDialog.opened; sequence: keys.help; onActivated: help.open() }
    Shortcut { sequence: keys.down; enabled: !search.activeFocus && !add.opened && !preferences.opened && !help.opened && !country.activeFocus; onActivated: { list.forceActiveFocus(); list.incrementCurrentIndex() } }
    Shortcut { sequence: keys.up; enabled: !search.activeFocus && !add.opened && !preferences.opened && !help.opened && !country.activeFocus; onActivated: { list.forceActiveFocus(); list.decrementCurrentIndex() } }
    Shortcut { sequence: keys.select; enabled: list.activeFocus && !preferences.opened && !coverDialog.opened; onActivated: backend.play(list.currentIndex) }
    Shortcut { sequence: keys.favorite; enabled: !preferences.opened && !add.opened && !help.opened && !coverDialog.opened; onActivated: backend.toggleFavorite() }
    Shortcut { sequence: keys.settings; onActivated: preferences.open() }
    readonly property bool usableKeys: !search.activeFocus && !preferences.opened && !add.opened && !help.opened && !coverDialog.opened
    function moveStation(from,to) {
        if (mode !== 0 || from < 0 || to < 0 || to >= list.count) return
        backend.moveFavorite(from,to)
        list.currentIndex = to
        list.forceActiveFocus()
    }
    function openCover() {
        if (list.currentIndex < 0 || list.currentIndex >= backend.stations.length) return
        coverDialog.entry = backend.stations[list.currentIndex]
        coverDialog.open()
    }
    Shortcut { sequence: keys.moveUp; enabled: usableKeys && mode === 0; onActivated: moveStation(list.currentIndex,list.currentIndex-1) }
    Shortcut { sequence: keys.moveDown; enabled: usableKeys && mode === 0; onActivated: moveStation(list.currentIndex,list.currentIndex+1) }
    Shortcut { sequence: keys.favoritesTab; enabled: usableKeys; onActivated: { mode=0; refresh() } }
    Shortcut { sequence: keys.discoverTab; enabled: usableKeys; onActivated: { mode=1; refresh() } }
    Shortcut { sequence: keys.recentTab; enabled: usableKeys; onActivated: { mode=2; refresh() } }
    Shortcut { sequence: keys.coverEdit; enabled: usableKeys; onActivated: openCover() }
    component QuietButton: Button {
        id: quiet
        property string hint: text
        property string keyHint: ""
        hoverEnabled: true
        ToolTip.visible: quiet.hovered || quiet.visualFocus
        ToolTip.delay: 150
        ToolTip.timeout: -1
        ToolTip.text: hint + (keyHint ? " (" + keyHint + ")" : "")
        implicitHeight: 28
        padding: 5
        flat: true
        background: Rectangle {
            radius: Math.min(3, theme.radius)
            color: quiet.down ? Qt.alpha(theme.accent, .18) : quiet.hovered ? Qt.alpha(theme.foreground, .08) : "transparent"
            border.width: quiet.visualFocus ? 1 : 0
            border.color: theme.accent
        }
        contentItem: Label {
            text: quiet.text; font: quiet.font
            color: quiet.enabled ? theme.foreground : win.muted
            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        }
    }
    component Rule: Rectangle { color: win.line; implicitHeight: 1 }
    component Caption: Label { color: win.muted; font.pixelSize: 12 }
    component Logo: Rectangle {
        property var entry: ({})
        color: Qt.alpha(theme.foreground, .10)
        radius: theme.radius
        Label { visible: logoImage.status !== Image.Ready; anchors.centerIn: parent; width: parent.width - 8; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: (parent.entry.name || "—").slice(0, 12); font.bold: true; font.pixelSize: Math.min(16, parent.width / 4) }
        Image { id: logoImage; anchors.fill: parent; source: { let revision = backend.stations; return backend.cover(parent.entry) }
            fillMode: Image.PreserveAspectFit; asynchronous: true; visible: status === Image.Ready }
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
                    delegate: QuietButton { id: tabButton
                        required property int index
                        required property string modelData
                        text: modelData
                        keyHint: [keys.favoritesTab,keys.discoverTab,keys.recentTab][index]
                        flat: true
                        implicitHeight: 28
                        font.bold: win.mode === index
                        onClicked: { win.mode = index; refresh() }
                        background: Rectangle {
                            color: tabButton.visualFocus ? Qt.alpha(theme.accent,.15) : "transparent"
                            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 2; color: theme.accent; visible: win.mode === index }
                        }
                    }
                }
                Item { Layout.fillWidth: true }
                QuietButton { text: "⚙"; hint: qsTr("Settings"); keyHint: keys.settings; Accessible.name: hint; onClicked: preferences.open() }
                QuietButton { text: "+"; hint: qsTr("Add station"); keyHint: keys.add; Accessible.name: hint; onClicked: add.open() }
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
                            id: stationRow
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
                            MouseArea {
                                anchors.fill: parent
                                preventStealing: win.mode === 0
                                property real startY
                                onPressed: mouse => { startY = mouse.y; list.currentIndex = index; list.forceActiveFocus() }
                                onReleased: mouse => {
                                    const delta = mouse.y-startY
                                    if (win.mode === 0 && Math.abs(delta)>20)
                                        win.moveStation(index, Math.max(0,Math.min(list.count-1,index+Math.round(delta/stationRow.height))))
                                    else backend.play(index)
                                }
                            }
                        }
                        ScrollBar.vertical: ScrollBar {}
                        Caption { anchors.centerIn: parent; width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; visible: list.count === 0; text: backend.status || (win.mode === 0 ? qsTr("Find stations in Discover and save them here.") : qsTr("No stations found")) }
                    }
                }
                Rectangle { Layout.fillHeight: true; Layout.preferredWidth: 1; color: win.line }
                ColumnLayout {
                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 20; spacing: 12
                    Item { Layout.preferredHeight: 12 }
                    RowLayout {
                        Layout.fillWidth: true
                        Caption { text: qsTr("NOW PLAYING"); font.bold: true; Layout.fillWidth: true }
                        QuietButton { text: "✎"; hint: qsTr("Edit cover"); keyHint: keys.coverEdit; Accessible.name: hint; enabled: list.currentIndex >= 0; onClicked: openCover() }
                    }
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
                QuietButton { objectName: "playButton"; text: backend.playing ? "Ⅱ" : "▶"; hint: qsTr("Play or stop"); keyHint: keys.play; Accessible.name: hint; font.pixelSize: 16; onClicked: backend.toggle() }
                QuietButton { text: backend.favorite ? "♥" : "♡"; hint: qsTr("Toggle favorite"); keyHint: keys.favorite; Accessible.name: hint; font.pixelSize: 16; enabled: !!win.station.name; onClicked: backend.toggleFavorite() }
                Item { Layout.fillWidth: true }
                Label { text: "◖))"; font.pixelSize: 18 }
                Slider { Layout.preferredWidth: 150; from: 0; to: 1; value: backend.volume; onMoved: backend.volume = value; Accessible.name: qsTr("Volume") }
            }
        }
    }
    Dialog {
        id: coverDialog
        property var entry: ({})
        title: qsTr("Edit cover")
        anchors.centerIn: parent
        modal: true; focus: true
        standardButtons: Dialog.Close
        onOpened: { coverUrl.text = backend.cover(entry); custom.checked = false; backend.findCovers(entry); coverList.forceActiveFocus() }
        Shortcut { sequence: keys.coverRefresh; enabled: coverDialog.opened; onActivated: backend.findCovers(coverDialog.entry) }
        Shortcut { sequence: keys.coverReset; enabled: coverDialog.opened; onActivated: { backend.setCover(coverDialog.entry,""); coverUrl.text = backend.cover(coverDialog.entry) } }
        ColumnLayout {
            Label { text: coverDialog.entry.name || "" }
            RowLayout {
                TextField { id: coverUrl; visible: custom.checked; Layout.preferredWidth: 260; placeholderText: qsTr("Image URL or local path"); onAccepted: backend.setCover(coverDialog.entry,text) }
                QuietButton { visible: custom.checked; text: "✓"; hint: qsTr("Apply cover"); keyHint: "Enter"; Accessible.name: hint; onClicked: backend.setCover(coverDialog.entry,coverUrl.text) }
                QuietButton { text: "↻"; hint: qsTr("Refresh cover"); keyHint: keys.coverRefresh; Accessible.name: hint; onClicked: backend.findCovers(coverDialog.entry) }
                QuietButton { text: "↶"; hint: qsTr("Restore default"); keyHint: keys.coverReset; Accessible.name: hint; onClicked: { backend.setCover(coverDialog.entry,""); coverUrl.text = backend.cover(coverDialog.entry) } }
            }
            CheckBox { id: custom; text: qsTr("Custom image") }
            Label { text: qsTr("Choose a station logo"); font.bold: true }
            GridView {
                id: coverList
                Layout.preferredWidth: 420; Layout.preferredHeight: 240
                cellWidth: 104; cellHeight: 104
                clip: true; model: backend.covers
                Keys.onReturnPressed: if(currentIndex >= 0) backend.setCover(coverDialog.entry,backend.covers[currentIndex])
                delegate: ItemDelegate {
                    required property var modelData
                    width: 100; height: 100
                    highlighted: GridView.isCurrentItem
                    contentItem: Image { source: modelData; fillMode: Image.PreserveAspectFit; asynchronous: true }
                    onClicked: { backend.setCover(coverDialog.entry,modelData); coverUrl.text = modelData }
                }
            }
        }
    }
    Dialog {
        id: preferences
        title: qsTr("Settings")
        anchors.centerIn: parent
        modal: true
        focus: true
        standardButtons: Dialog.Close
        onOpened: themeChoice.forceActiveFocus()
        ScrollView { implicitWidth: 350; implicitHeight: Math.min(440,win.height-100); ColumnLayout { width: 330
            Label { text: qsTr("Appearance") }
            ComboBox {
                id: themeChoice
                Layout.preferredWidth: 240
                textRole: "label"; valueRole: "value"
                model: [{label:qsTr("Light"),value:"light"},{label:qsTr("Dark"),value:"dark"},{label:qsTr("Follow system"),value:"system"},{label:qsTr("Omarchy / system theme"),value:"omarchy"}]
                currentIndex: ["light","dark","system","omarchy"].indexOf(theme.mode)
                onActivated: theme.mode = currentValue
            }
            Label { text: qsTr("Shortcuts"); font.bold: true }
            Repeater {
                model: [{label:qsTr("Move favorite up"),key:"moveUp"},{label:qsTr("Move favorite down"),key:"moveDown"},{label:qsTr("Favorites"),key:"favoritesTab"},{label:qsTr("Discover"),key:"discoverTab"},{label:qsTr("Recently played"),key:"recentTab"},{label:qsTr("Edit cover"),key:"coverEdit"},{label:qsTr("Refresh cover"),key:"coverRefresh"},{label:qsTr("Restore default"),key:"coverReset"},{label:qsTr("Search stations"),key:"search"},{label:qsTr("Play or stop"),key:"play"},{label:qsTr("Add station"),key:"add"},{label:qsTr("Toggle favorite"),key:"favorite"},{label:qsTr("Shortcuts"),key:"help"},{label:qsTr("Settings"),key:"settings"},{label:qsTr("Quit"),key:"quit"},{label:qsTr("Next station"),key:"down"},{label:qsTr("Previous station"),key:"up"},{label:qsTr("Choose a station"),key:"select"}]
                delegate: RowLayout {
                    required property var modelData
                    Label { text: modelData.label; Layout.fillWidth: true }
                    TextField {
                        implicitHeight: 30
                        Layout.preferredWidth: 120
                        text: keys[modelData.key]
                        onEditingFinished: {
                            let value = text.trim()
                            if (value.length && !["search","play","add","favorite","help","settings","quit","down","up","select","moveUp","moveDown","favoritesTab","discoverTab","recentTab","coverEdit","coverRefresh","coverReset"].some(k => k !== modelData.key && keys[k].toLowerCase() === value.toLowerCase()))
                                keys[modelData.key] = value
                            text = keys[modelData.key]
                        }
                    }
                }
            }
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
        Label { text: keys.search + "   " + qsTr("Search stations") + "\n" + keys.add + "   " + qsTr("Add station") + "\n" + keys.play + "   " + qsTr("Play or stop") + "\n" + keys.up + " / " + keys.down + " / " + keys.select + "   " + qsTr("Choose a station") + "\n" + keys.quit + "   " + qsTr("Quit") }
    }
}
