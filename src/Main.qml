import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtCore
ApplicationWindow {
    id: win
    visible: true
    title: "radioQ"
    width: 820; height: 460
    minimumWidth: 520; minimumHeight: 320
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
    Settings { id: countryPrefs; category: "countries"; property var favorites: [] }
    property string countryScope: ""
    property string regionScope: ""
    property string genreScope: ""
    property bool genresExpanded: false
    property int genreGroup: 0
    readonly property var genreGroups: [
        {label: qsTr("Rock"), tags: ["rock", "classic rock", "indie", "alternative", "metal"]},
        {label: qsTr("Jazz & Blues"), tags: ["jazz", "smooth jazz", "bebop", "blues", "swing"]},
        {label: qsTr("Pop"), tags: ["pop", "top 40", "hits", "80s", "90s"]},
        {label: qsTr("Electronic"), tags: ["electronic", "house", "techno", "ambient", "trance"]},
        {label: qsTr("Classical"), tags: ["classical", "baroque", "opera", "contemporary"]},
        {label: qsTr("World Music"), tags: ["world", "latin", "reggae", "folk"]},
        {label: qsTr("News & Talk"), tags: ["news", "talk", "culture", "sports"]},
        {label: qsTr("Soul & Funk"), tags: ["soul", "funk", "r&b", "hip hop"]}
    ]
    onCountryScopeChanged: { regionScope = ""; backend.loadRegions(countryScope) }
    readonly property bool browsingFilters: countryPopup.opened || regionPopup.opened || genreFlow.activeFocus || regionButton.activeFocus || genreButton.activeFocus

    property int mode: 0
    property bool keyboardNavigation: false
    property color muted: Qt.alpha(theme.foreground, 0.65)
    property color line: Qt.alpha(theme.foreground, 0.24)
    property var station: backend.current
    function refresh() { backend.browse(mode, search.text, mode !== 1 ? "" : countryScope === "*" ? countryPrefs.favorites.join(",") : countryScope, mode === 1 ? regionScope : "", mode === 1 ? genreScope : ""); list.currentIndex = 0 }
    Component.onCompleted: refresh()
    Shortcut { enabled: !preferences.opened && !coverDialog.opened; sequence: keys.search; onActivated: search.forceActiveFocus() }
    Shortcut { enabled: !preferences.opened && !coverDialog.opened; sequence: keys.quit; onActivated: Qt.quit() }
    Shortcut { sequence: keys.play; enabled: !infoPanel.activeFocus && !browsingFilters && !search.activeFocus && !add.opened && !preferences.opened && !help.opened && !coverDialog.opened; onActivated: backend.toggle() }
    Shortcut { enabled: !preferences.opened && !coverDialog.opened; sequence: keys.add; onActivated: add.open() }
    Shortcut { enabled: !preferences.opened && !coverDialog.opened; sequence: keys.help; onActivated: help.open() }
    Shortcut { sequence: keys.down; enabled: !coverDialog.opened && !search.activeFocus && !add.opened && !preferences.opened && !help.opened && !country.activeFocus && !browsingFilters; onActivated: { keyboardNavigation = true; list.forceActiveFocus(); list.incrementCurrentIndex(); updateSelectedInfo() } }
    Shortcut { sequence: keys.up; enabled: !coverDialog.opened && !search.activeFocus && !add.opened && !preferences.opened && !help.opened && !country.activeFocus && !browsingFilters; onActivated: { keyboardNavigation = true; list.forceActiveFocus(); list.decrementCurrentIndex(); updateSelectedInfo() } }
    Shortcut { sequence: keys.select; enabled: list.activeFocus && !preferences.opened && !coverDialog.opened; onActivated: backend.play(list.currentIndex) }
    Shortcut { sequence: keys.favorite; enabled: !browsingFilters && !preferences.opened && !add.opened && !help.opened && !coverDialog.opened; onActivated: { if (win.mode === 1) { if (list.currentIndex >= 0 && list.currentIndex < backend.stations.length) backend.toggleStationFavorite(backend.stations[list.currentIndex]) } else backend.toggleFavorite() } }
    Shortcut { sequence: keys.settings; enabled: !preferences.opened; onActivated: preferences.open() }
    readonly property bool usableKeys: !search.activeFocus && !preferences.opened && !add.opened && !help.opened && !coverDialog.opened && !browsingFilters
    function moveStation(from,to) {
        if (mode !== 0 || from < 0 || to < 0 || to >= list.count) return
        backend.moveFavorite(from,to)
        list.currentIndex = to
        list.forceActiveFocus()
    }
    function showInfo(entry) {
        infoPanel.entry = entry
        infoPanel.visible = true
    }
    function updateSelectedInfo() {
        if (infoPanel.visible && list.currentIndex >= 0 && list.currentIndex < backend.stations.length)
            infoPanel.entry = backend.stations[list.currentIndex]
    }
    function toggleInfo() {
        if (infoPanel.visible) infoPanel.visible = false
        else if (list.currentIndex >= 0 && list.currentIndex < backend.stations.length)
            showInfo(backend.stations[list.currentIndex])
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
    component SettingsChoice: QuietButton {
        id: choice
        property bool selected: false
        Layout.fillWidth: true; Layout.preferredWidth: 1
        Layout.preferredHeight: 28
        topInset: 0; bottomInset: 0; leftInset: 0; rightInset: 0
        topPadding: 2; bottomPadding: 2; leftPadding: 5; rightPadding: 5
        font.bold: selected
        Accessible.checkable: true
        Accessible.checked: selected
        Accessible.name: text
        background: Rectangle {
            radius: Math.min(3, theme.radius)
            color: choice.selected ? Qt.alpha(theme.accent,.18) : choice.hovered ? Qt.alpha(theme.foreground,.08) : "transparent"
            border.width: 1
            border.color: choice.visualFocus || choice.selected ? theme.accent : win.line
        }
        contentItem: Label {
            text: choice.text; font: choice.font; color: theme.foreground
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        }
        Keys.onReturnPressed: choice.clicked()
    }
    component SettingsField: TextField {
        id: field
        Layout.preferredHeight: 24
        topInset: 0; bottomInset: 0; leftInset: 0; rightInset: 0
        topPadding: 2; bottomPadding: 2; leftPadding: 5; rightPadding: 5
        font.pixelSize: 12; color: theme.foreground
        placeholderTextColor: win.muted
        verticalAlignment: Text.AlignVCenter
        selectByMouse: true
        background: Rectangle {
            radius: Math.min(3, theme.radius)
            color: Qt.alpha(theme.foreground, field.activeFocus ? .07 : .035)
            border.width: 1
            border.color: field.activeFocus ? theme.accent : win.line
        }
    }
    component Rule: Rectangle { color: win.line; implicitHeight: 1 }
    component Caption: Label { color: win.muted; font.pixelSize: 12 }
    component Logo: Item {
        property var entry: ({})
        Label { visible: logoImage.status !== Image.Ready; anchors.centerIn: parent; width: parent.width - 8; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: (parent.entry.name || "—").slice(0, 12); font.bold: true; font.pixelSize: Math.min(16, parent.width / 4) }
        Image { id: logoImage; anchors.fill: parent; source: { let revision = backend.stations; return backend.cover(parent.entry) }
            sourceSize.width: Math.ceil(width * 2); sourceSize.height: Math.ceil(height * 2)
            fillMode: Image.PreserveAspectFit; asynchronous: true; visible: status === Image.Ready }
    }
    Item {
        anchors.fill: parent
        HoverHandler {
            // Track scene position, not delegate movement during keyboard scrolling.
            property point lastPosition: Qt.point(-1, -1)
            onPointChanged: {
                const position = point.scenePosition
                if (hovered && (position.x !== lastPosition.x || position.y !== lastPosition.y)) {
                    lastPosition = position
                    win.keyboardNavigation = false
                }
            }
        }
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true
        ColumnLayout {
            anchors.fill: parent; spacing: 0
            RowLayout {
                Layout.fillWidth: true; Layout.leftMargin: 16; Layout.rightMargin: 16; Layout.topMargin: 8; Layout.bottomMargin: 6
                Repeater {
                    model: [qsTr("Favorites"), qsTr("Discover"), qsTr("Recently played")]
                    delegate: QuietButton { id: tabButton
                        required property int index
                        required property string modelData
                        text: modelData + "   " + keyHint
                        hint: modelData
                        keyHint: [keys.favoritesTab,keys.discoverTab,keys.recentTab][index]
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
                QuietButton { text: "+"; hint: qsTr("Add station"); keyHint: keys.add; Accessible.name: hint; onClicked: add.open() }
                QuietButton { text: "⚙"; hint: qsTr("Settings"); keyHint: keys.settings; Accessible.name: hint; onClicked: preferences.open() }
                QuietButton { text: "◫"; hint: qsTr("Station information"); keyHint: "Ctrl+I"; Accessible.name: hint; highlighted: infoPanel.visible; enabled: infoPanel.visible || list.count > 0; onClicked: win.toggleInfo() }
            }
            Rule { Layout.fillWidth: true }
            RowLayout {
                Layout.fillWidth: true; Layout.fillHeight: true; spacing: 0
                ColumnLayout {
                    Layout.fillWidth: true; Layout.fillHeight: true
                    Layout.margins: 12; spacing: 6
                    RowLayout {
                        Layout.fillWidth: true
                        TextField { id: search; implicitHeight: 30; Layout.fillWidth: true; placeholderText: qsTr("Search stations"); onTextEdited: debounce.restart(); onAccepted: refresh() }
                        QuietButton {
                            id: country
                            visible: win.mode === 1
                            Layout.preferredWidth: Math.min(160, win.width * 0.3)
                            text: (countryScope === "" ? qsTr("All countries") : countryScope === "*" ? qsTr("Favorite countries") : (backend.countries.find(c => c.code === countryScope) || {}).label || countryScope) + "  ▾"
                            hint: qsTr("Country")
                            onClicked: countryPopup.open()
                            Popup {
                                id: countryPopup
                                x: country.width - width; y: country.height; width: 290; height: Math.min(380,win.height-country.height-80)
                                focus: true
                                closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
                                onOpened: { countrySearch.clear(); countrySearch.forceActiveFocus() }
                                ColumnLayout {
                                    anchors.fill: parent; spacing: 3
                                    TextField { id: countrySearch; Layout.fillWidth: true; placeholderText: qsTr("Search countries"); Keys.onDownPressed: { countryList.currentIndex = 0; countryList.forceActiveFocus() } }
                                    QuietButton { Layout.fillWidth: true; text: qsTr("All countries"); onClicked: { countryScope=""; countryPopup.close(); refresh() } }
                                    QuietButton { Layout.fillWidth: true; text: qsTr("Favorite countries"); enabled: countryPrefs.favorites.length>0; onClicked: { countryScope="*"; countryPopup.close(); refresh() } }
                                    ListView {
                                        id: countryList
                                        Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                                        model: {
                                            let matches = backend.countries.filter(c => c.label.toLowerCase().includes(countrySearch.text.toLowerCase()) || c.code.toLowerCase().includes(countrySearch.text.toLowerCase()))
                                            let fav = matches.filter(c => countryPrefs.favorites.includes(c.code))
                                            let other = matches.filter(c => !countryPrefs.favorites.includes(c.code))
                                            return fav.concat(fav.length && other.length ? [{code:"",label:"---"}] : [],other)
                                        }
                                        function selectCountry(c) { if (c && c.code) { countryScope=c.code; countryPopup.close(); refresh() } }
                                        function toggleCountry(c) {
                                            if (!c || !c.code) return
                                            let f = countryPrefs.favorites.slice()
                                            let i = f.indexOf(c.code)
                                            if (i < 0) f.push(c.code); else f.splice(i,1)
                                            countryPrefs.favorites=f
                                            if (countryScope === "*") { if (!f.length) countryScope=""; refresh() }
                                        }
                                        Keys.onReturnPressed: selectCountry(model[currentIndex])
                                        Keys.onSpacePressed: toggleCountry(model[currentIndex])
                                        delegate: RowLayout {
                                            required property var modelData
                                            required property int index
                                            width: countryList.width; height: 30
                                            Rectangle { Layout.preferredWidth: 3; Layout.fillHeight: true; color: countryList.activeFocus && countryList.currentIndex === index ? theme.accent : "transparent" }
                                            QuietButton {
                                                Layout.fillWidth: true; text: modelData.label; enabled: !!modelData.code
                                                font.bold: countryList.currentIndex === index
                                                highlighted: countryList.activeFocus && countryList.currentIndex === index
                                                onClicked: countryList.selectCountry(modelData)
                                            }
                                            QuietButton {
                                                visible: !!modelData.code
                                                text: countryPrefs.favorites.includes(modelData.code) ? "★" : "☆"
                                                hint: qsTr("Toggle favorite"); keyHint: "Space"
                                                onClicked: countryList.toggleCountry(modelData)
                                            }
                                        }
                                        ScrollBar.vertical: ScrollBar {}
                                    }
                                }
                            }
                        }
                    }
                    RowLayout {
                        visible: win.mode === 1
                        Layout.fillWidth: true
                        QuietButton {
                            id: regionButton
                            objectName: "regionFilter"
                            enabled: countryScope.length === 2
                            Layout.fillWidth: true
                            text: (regionScope || qsTr("All regions")) + " ▾"
                            onClicked: regionPopup.open()
                            Popup {
                                id: regionPopup
                                width: Math.min(280, win.width - 24); height: Math.min(280, win.height - 100)
                                focus: true
                                closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
                                onOpened: { regionSearch.clear(); regionSearch.forceActiveFocus() }
                                ColumnLayout {
                                    anchors.fill: parent
                                    TextField { id: regionSearch; Layout.fillWidth: true; placeholderText: qsTr("Search regions"); Keys.onDownPressed: { regionList.currentIndex = 0; regionList.forceActiveFocus() } }
                                    QuietButton { text: qsTr("All regions"); Layout.fillWidth: true; onClicked: { regionScope = ""; regionPopup.close(); refresh() } }
                                    Caption { visible: backend.regionsLoading || regionList.count === 0; text: backend.regionsLoading ? qsTr("Searching…") : qsTr("No regions available") }
                                    ListView {
                                        id: regionList
                                        Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                                        model: backend.regions.filter(r => r.toLowerCase().includes(regionSearch.text.toLowerCase()))
                                        function choose(r) { if (r) { regionScope = r; regionPopup.close(); refresh() } }
                                        Keys.onReturnPressed: choose(model[currentIndex])
                                        delegate: QuietButton {
                                            required property string modelData
                                            required property int index
                                            width: regionList.width; text: modelData
                                            highlighted: regionList.activeFocus && regionList.currentIndex === index
                                            onClicked: regionList.choose(modelData)
                                        }
                                        ScrollBar.vertical: ScrollBar {}
                                    }
                                }
                            }
                        }
                        QuietButton {
                            id: genreButton
                            objectName: "genreBrowser"
                            Layout.fillWidth: true
                            text: (genreScope || qsTr("Browse genres")) + (genresExpanded ? " ▴" : " ▾")
                            onClicked: genresExpanded = !genresExpanded
                        }
                        QuietButton {
                            text: "×"; hint: qsTr("Clear filters")
                            enabled: regionScope !== "" || genreScope !== ""
                            onClicked: { regionScope = ""; genreScope = ""; refresh() }
                        }
                    }
                    ScrollView {
                        id: genreFlow
                        objectName: "genrePanel"
                        visible: mode === 1 && genresExpanded
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.min(112, genreContent.implicitHeight + 8)
                        clip: true
                        contentWidth: availableWidth
                        ColumnLayout {
                            id: genreContent
                            width: genreFlow.availableWidth
                            Flow {
                                Layout.fillWidth: true; spacing: 3
                                Repeater {
                                    model: genreGroups
                                    delegate: QuietButton {
                                        required property var modelData
                                        required property int index
                                        objectName: "genreGroup" + index
                                        text: modelData.label
                                        background: Rectangle { color: genreGroup === index ? Qt.alpha(theme.accent,.22) : "transparent"; border.color: theme.accent; border.width: parent.visualFocus ? 1 : 0 }
                                        onClicked: genreGroup = index
                                    }
                                }
                            }
                            Flow {
                                Layout.fillWidth: true; spacing: 3
                                Repeater {
                                    model: [""].concat(genreGroups[genreGroup].tags)
                                    delegate: QuietButton {
                                        required property string modelData
                                        objectName: "genreTag_" + modelData
                                        text: modelData || qsTr("All genres")
                                        background: Rectangle { color: genreScope === modelData ? Qt.alpha(theme.accent,.22) : "transparent"; border.color: theme.accent; border.width: parent.visualFocus ? 1 : 0 }
                                        onClicked: { genreScope = modelData; refresh() }
                                    }
                                }
                            }
                        }
                    }
                    Timer { id: debounce; interval: 350; onTriggered: refresh() }
                    RowLayout {
                        Layout.fillWidth: true; Layout.leftMargin: 10; Layout.rightMargin: 10; spacing: 10
                        Item { Layout.preferredWidth: 28 }
                        Caption { text: qsTr("Station"); Layout.fillWidth: true }
                        Caption { text: qsTr("Country"); Layout.preferredWidth: 125; visible: list.width >= 650 }
                        Caption { text: qsTr("Quality"); Layout.preferredWidth: 85; visible: list.width >= 740 }
                        QuietButton { text: "✎"; hint: qsTr("Edit cover"); keyHint: keys.coverEdit; Accessible.name: hint; enabled: list.currentIndex >= 0 && list.count > 0; onClicked: openCover() }
                    }
                    ListView {
                        id: list; objectName: "stations"
                        Layout.fillWidth: true; Layout.fillHeight: true; clip: true; focus: true
                        model: backend.stations
                        delegate: Rectangle {
                            id: stationRow
                            required property var modelData
                            required property int index
                            width: list.width; height: 46
                            readonly property bool live: backend.playing && modelData.url_resolved === win.station.url_resolved
                            HoverHandler { id: rowHover }
                            color: ListView.isCurrentItem ? Qt.alpha(theme.accent,.10) : "transparent"; radius: Math.min(4,theme.radius)
                            border.width: ListView.isCurrentItem ? 1 : 0; border.color: theme.accent
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 6; spacing: 10
                                Item { Layout.preferredWidth: 28 }
                                Logo { entry: modelData; Layout.preferredWidth: 85; Layout.preferredHeight: 34 }
                                Label { text: modelData.name || ""; Layout.fillWidth: true; elide: Text.ElideRight }
                                Caption { text: modelData.country || "—"; Layout.preferredWidth: 125; elide: Text.ElideRight; visible: list.width >= 650 }
                                Caption { text: modelData.bitrate > 0 ? modelData.bitrate + " kbps" : "—"; Layout.preferredWidth: 85; visible: list.width >= 740 }
                                Item { Layout.preferredWidth: 32 }
                            }
                            Rule { anchors.bottom: parent.bottom; width: parent.width; visible: !parent.ListView.isCurrentItem }
                            MouseArea {
                                anchors.fill: parent
                                preventStealing: win.mode === 0
                                property real startY
                                onPressed: mouse => { win.keyboardNavigation = false; startY = mouse.y; list.currentIndex = index; list.forceActiveFocus() }
                                onClicked: if (infoPanel.visible) infoPanel.entry = modelData
                                onReleased: mouse => {
                                    const delta = mouse.y-startY
                                    if (win.mode === 0 && Math.abs(delta)>20)
                                        win.moveStation(index, Math.max(0,Math.min(list.count-1,index+Math.round(delta/stationRow.height))))
                                }
                            }
                            QuietButton {
                                objectName: "stationPlay"
                                anchors.left: parent.left; anchors.leftMargin: 6; anchors.verticalCenter: parent.verticalCenter
                                width: 28; text: "▶"
                                visible: stationRow.live || (!win.keyboardNavigation && (rowHover.hovered || hovered)) || (list.activeFocus && list.currentIndex === index) || activeFocus
                                hint: qsTr("Play station"); keyHint: keys.select; Accessible.name: hint
                                contentItem: Label { text: "▶"; color: stationRow.live ? theme.accent : win.muted; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                onClicked: { win.keyboardNavigation = false; list.currentIndex = index; list.forceActiveFocus(); updateSelectedInfo(); backend.play(index) }
                            }
                            QuietButton {
                                anchors.right: parent.right; anchors.rightMargin: 5; anchors.verticalCenter: parent.verticalCenter
                                width: 32; text: { let revision = backend.stations; return backend.isFavorite(modelData) ? "★" : "☆" }
                                hint: qsTr("Toggle favorite"); keyHint: ""
                                Accessible.name: hint
                                onClicked: backend.toggleStationFavorite(modelData)
                            }
                        }
                        ScrollBar.vertical: ScrollBar {}
                        Caption { anchors.centerIn: parent; width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; visible: list.count === 0; text: backend.status || (win.mode === 0 ? qsTr("Find stations in Discover and save them here.") : qsTr("No stations found")) }
                    }
                }
    FocusScope {
        id: infoPanel
        property var entry: ({})
        objectName: "infoSidebar"
        visible: false
        Layout.preferredWidth: Math.min(280, win.width * 0.40)
        Layout.fillHeight: true
        Rectangle { anchors.fill: parent; color: theme.background }
        Rectangle { width: 1; height: parent.height; color: win.line }
        ScrollView {
            id: infoScroll
            anchors.fill: parent; anchors.margins: 12; contentWidth: availableWidth; clip: true
            ColumnLayout {
                id: infoContents
                width: infoPanel.width - 24; spacing: 10
                Logo { entry: infoPanel.entry; Layout.preferredWidth: 100; Layout.preferredHeight: 60 }
                Label { text: infoPanel.entry.name || ""; font.bold: true; font.pixelSize: 18; Layout.fillWidth: true; wrapMode: Text.Wrap }
                Repeater {
                    model: [
                        [qsTr("Country"), infoPanel.entry.country],
                        [qsTr("Region"), infoPanel.entry.state],
                        [qsTr("Language"), infoPanel.entry.language],
                        [qsTr("Genre"), infoPanel.entry.tags],
                        [qsTr("Quality"), infoPanel.entry.bitrate > 0 ? infoPanel.entry.bitrate + " kbps" : ""],
                        [qsTr("Codec"), infoPanel.entry.codec],
                        [qsTr("Website"), infoPanel.entry.homepage, "website"],
                        [qsTr("Stream URL"), infoPanel.entry.url_resolved, "stream"]
                    ]
                    delegate: ColumnLayout {
                        id: infoRow
                        required property var modelData
                        readonly property string value: String(modelData[1] || "")
                        readonly property bool clickable: !!modelData[2] && backend.isWebUrl(value)
                        visible: !!value
                        Layout.fillWidth: true
                        Caption { text: modelData[0] }
                        Label {
                            visible: !infoRow.clickable
                            text: infoRow.value
                            Layout.fillWidth: true; wrapMode: Text.WrapAnywhere; textFormat: Text.PlainText
                        }
                        Button {
                            id: infoLink
                            objectName: "infoLink_" + (modelData[2] || "")
                            visible: infoRow.clickable
                            text: infoRow.value
                            Layout.fillWidth: true
                            flat: true
                            padding: 1
                            topInset: 0; bottomInset: 0; leftInset: 0; rightInset: 0
                            Accessible.role: Accessible.Link
                            Accessible.name: modelData[0] + ": " + text
                            contentItem: Label {
                                text: infoLink.text
                                textFormat: Text.PlainText
                                color: theme.accent
                                font.underline: true
                                wrapMode: Text.WrapAnywhere
                            }
                            background: Rectangle {
                                color: infoLink.hovered ? Qt.alpha(theme.accent, .08) : "transparent"
                                border.width: infoLink.activeFocus ? 1 : 0
                                border.color: theme.accent
                            }
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                            onClicked: Qt.openUrlExternally(text)
                            Keys.onReturnPressed: clicked()
                            onActiveFocusChanged: {
                                if (!activeFocus) return
                                const view = infoScroll.contentItem
                                const top = infoRow.mapToItem(infoContents, 0, 0).y
                                if (top < view.contentY) view.contentY = top
                                else if (top + infoRow.height > view.contentY + infoScroll.availableHeight)
                                    view.contentY = top + infoRow.height - infoScroll.availableHeight
                            }
                        }
                    }
                }
            }
        }
    }
            }
            Rule { Layout.fillWidth: true }
            RowLayout {
                Layout.fillWidth: true; Layout.preferredHeight: 60; Layout.leftMargin: 14; Layout.rightMargin: 14; spacing: 10
                Logo { entry: win.station; Layout.preferredWidth: 38; Layout.preferredHeight: 38 }
                ColumnLayout { Layout.fillWidth: true; Label { text: win.station.name || "radioQ"; font.bold: true; font.pixelSize: 14; Layout.fillWidth: true; elide: Text.ElideRight } Caption { text: backend.status || backend.title || (backend.playing ? qsTr("Live") : qsTr("Stopped")); Layout.fillWidth: true; elide: Text.ElideRight } }
                QuietButton { objectName: "playButton"; text: backend.playing ? "Ⅱ" : "▶"; hint: qsTr("Play or stop"); keyHint: keys.play; Accessible.name: hint; font.pixelSize: 16; onClicked: backend.toggle() }
                QuietButton { text: backend.favorite ? "♥" : "♡"; hint: qsTr("Toggle favorite"); keyHint: keys.favorite; Accessible.name: hint; font.pixelSize: 16; enabled: !!win.station.name; onClicked: backend.toggleFavorite() }
                Label { text: "◖))"; font.pixelSize: 18 }
                Slider { Layout.preferredWidth: 110; from: 0; to: 1; value: backend.volume; onMoved: backend.volume = value; Accessible.name: qsTr("Volume") }
                Caption { text: Math.round(backend.volume * 100) + "%" }
            }
        }
    }
    Shortcut { sequence: "Ctrl+I"; enabled: usableKeys && (infoPanel.visible || list.count > 0); onActivated: win.toggleInfo() }
    Dialog {
        id: coverDialog
        objectName: "coverDialog"
        property var entry: ({})
        title: qsTr("Edit cover")
        anchors.centerIn: parent
        modal: true; focus: true
        standardButtons: Dialog.Close
        Binding { target: coverDialog.standardButton(Dialog.Close); property: "text"; value: qsTr("Close") }
        onOpened: { coverUrl.text = backend.cover(entry); custom.checked = false; coverKeywords.text = (entry.name || "").split("|")[0].trim() + " logo"; backend.findCovers(entry); coverKeywords.forceActiveFocus(); coverKeywords.selectAll() }
        Shortcut { sequence: keys.coverRefresh; enabled: coverDialog.opened; onActivated: backend.findCovers(coverDialog.entry,coverKeywords.text) }
        Shortcut { sequence: keys.coverReset; enabled: coverDialog.opened; onActivated: { backend.setCover(coverDialog.entry,""); coverUrl.text = backend.cover(coverDialog.entry) } }
        ColumnLayout {
            Label { text: coverDialog.entry.name || "" }
            RowLayout {
                Layout.fillWidth: true
                TextField {
                    id: coverKeywords
                    objectName: "coverKeywords"
                    KeyNavigation.tab: coverList
                    Layout.fillWidth: true
                    placeholderText: qsTr("Search images by keywords")
                    onAccepted: { backend.findCovers(coverDialog.entry,text); coverList.forceActiveFocus() }
                }
                QuietButton { focusPolicy: Qt.ClickFocus; text: "⌕"; hint: qsTr("Search images by keywords"); keyHint: keys.coverRefresh; Accessible.name: hint; onClicked: { backend.findCovers(coverDialog.entry,coverKeywords.text); coverList.forceActiveFocus() } }
            }
            Label { text: qsTr("Choose a station logo"); font.bold: true }
            GridView {
                id: coverList
                objectName: "coverList"
                activeFocusOnTab: true
                KeyNavigation.backtab: coverKeywords
                Layout.preferredWidth: 420; Layout.preferredHeight: 240
                cellWidth: 104; cellHeight: 104
                clip: true; model: backend.covers
                function applyCurrent() {
                    if (currentIndex < 0 || currentIndex >= count) return
                    backend.setCover(coverDialog.entry, backend.covers[currentIndex])
                    coverUrl.text = backend.covers[currentIndex]
                }
                Keys.onReturnPressed: applyCurrent()
                Keys.onEnterPressed: applyCurrent()
                Rectangle {
                    anchors.fill: parent
                    color: "transparent"
                    border.color: theme.accent
                    border.width: coverList.activeFocus ? 1 : 0
                    z: 2
                }
                delegate: ItemDelegate {
                    required property var modelData
                    required property int index
                    width: 100; height: 100
                    focusPolicy: Qt.NoFocus
                    highlighted: GridView.isCurrentItem
                    contentItem: Image { source: modelData; fillMode: Image.PreserveAspectFit; asynchronous: true }
                    onClicked: { coverList.currentIndex = index; coverList.forceActiveFocus(); coverList.applyCurrent() }
                }
            }
            RowLayout {
                TextField { id: coverUrl; visible: custom.checked; Layout.preferredWidth: 260; placeholderText: qsTr("Image URL or local path"); onAccepted: backend.setCover(coverDialog.entry,text) }
                QuietButton { visible: custom.checked; text: "✓"; hint: qsTr("Apply cover"); keyHint: "Enter"; Accessible.name: hint; onClicked: backend.setCover(coverDialog.entry,coverUrl.text) }

                QuietButton { text: "↶"; hint: qsTr("Restore default"); keyHint: keys.coverReset; Accessible.name: hint; onClicked: { backend.setCover(coverDialog.entry,""); coverUrl.text = backend.cover(coverDialog.entry) } }
            }
            CheckBox { id: custom; text: qsTr("Custom image") }
        }
    }
    Dialog {
        id: preferences
        objectName: "preferences"
        anchors.centerIn: parent
        width: Math.min(422, win.width - 24)
        height: Math.min(650, win.height - 24)
        padding: 12
        modal: true; focus: true
        closePolicy: Popup.CloseOnEscape
        background: Rectangle {
            color: theme.background
            radius: Math.min(6, theme.radius)
            border.color: win.line
        }
        header: RowLayout {
            spacing: 8
            Label {
                Layout.fillWidth: true; Layout.leftMargin: 12
                text: qsTr("Settings"); font.bold: true
            }
            QuietButton {
                Layout.rightMargin: 8; Layout.topMargin: 4
                text: "×"; hint: qsTr("Close"); Accessible.name: hint
                onClicked: preferences.close()
                Keys.onReturnPressed: preferences.close()
            }
        }
        property string shortcutError: ""
        function assignShortcut(entry, sequence) {
            const conflict = shortcutRepeater.model.find(other => other.key !== entry.key &&
                shortcutKeys.conflicts(sequence, keys[other.key]))
            const action = conflict ? conflict.label : shortcutKeys.conflicts(sequence, "Ctrl+I") ? qsTr("Station information") : ""
            if (action) {
                shortcutError = qsTr("%1 is already assigned to %2.").arg(sequence).arg(action)
                return
            }
            shortcutError = ""
            keys[entry.key] = sequence
        }
        function matchesShortcut(entry) {
            const query = shortcutSearch.text.trim().toLowerCase()
            return !query || entry.label.toLowerCase().includes(query) || keys[entry.key].toLowerCase().includes(query)
        }
        onOpened: {
            shortcutError = ""
            shortcutSearch.clear()
            shortcutScroll.contentItem.contentY = 0
            themeOptions.itemAt(Math.max(0, ["light","dark","system"].indexOf(theme.mode))).forceActiveFocus()
        }
        ColumnLayout {
            anchors.fill: parent; spacing: 8
            Caption { text: qsTr("Appearance"); font.bold: true }
            RowLayout {
                Layout.fillWidth: true; spacing: 4
                Repeater {
                    id: themeOptions
                    model: [{label:qsTr("Light"),value:"light"},{label:qsTr("Dark"),value:"dark"},{label:qsTr("System theme"),value:"system"}]
                    delegate: SettingsChoice {
                        required property var modelData
                        objectName: "theme_" + modelData.value
                        text: modelData.label
                        selected: theme.mode === modelData.value
                        onClicked: theme.mode = modelData.value
                    }
                }
            }
            Caption { text: qsTr("Language"); font.bold: true }
            RowLayout {
                Layout.fillWidth: true; spacing: 4
                Repeater {
                    model: [{label:"English",value:"en"},{label:"Deutsch",value:"de"},{label:qsTr("System language"),value:"system"}]
                    delegate: SettingsChoice {
                        required property var modelData
                        objectName: "language_" + modelData.value
                        text: modelData.label
                        selected: translator.mode === modelData.value
                        onClicked: translator.mode = modelData.value
                    }
                }
            }
            Rule { Layout.fillWidth: true }
            Caption { text: qsTr("Shortcuts"); font.bold: true }
            SettingsField {
                id: shortcutSearch
                objectName: "shortcutSearch"
                Layout.fillWidth: true
                placeholderText: qsTr("Search shortcuts")
                Accessible.name: placeholderText
                onTextChanged: shortcutScroll.contentItem.contentY = 0
            }
            Caption {
                objectName: "shortcutError"
                Layout.fillWidth: true
                visible: preferences.shortcutError.length > 0
                text: preferences.shortcutError
                color: theme.foreground
                wrapMode: Text.Wrap
                Accessible.role: Accessible.AlertMessage
            }
            ScrollView {
                id: shortcutScroll
                objectName: "shortcutScroll"
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                ColumnLayout {
                    id: shortcutRows
                    width: shortcutScroll.availableWidth - 8
                    spacing: 1
                    Caption {
                        objectName: "noShortcutResults"
                        visible: !shortcutRepeater.model.some(entry => preferences.matchesShortcut(entry))
                        text: qsTr("No matching shortcuts")
                    }
                    Repeater {
                        id: shortcutRepeater
                        model: [{label:qsTr("Move favorite up"),key:"moveUp"},{label:qsTr("Move favorite down"),key:"moveDown"},{label:qsTr("Favorites"),key:"favoritesTab"},{label:qsTr("Discover"),key:"discoverTab"},{label:qsTr("Recently played"),key:"recentTab"},{label:qsTr("Edit cover"),key:"coverEdit"},{label:qsTr("Refresh cover"),key:"coverRefresh"},{label:qsTr("Restore default"),key:"coverReset"},{label:qsTr("Search stations"),key:"search"},{label:qsTr("Play or stop"),key:"play"},{label:qsTr("Add station"),key:"add"},{label:qsTr("Toggle favorite"),key:"favorite"},{label:qsTr("Shortcuts"),key:"help"},{label:qsTr("Settings"),key:"settings"},{label:qsTr("Quit"),key:"quit"},{label:qsTr("Next station"),key:"down"},{label:qsTr("Previous station"),key:"up"},{label:qsTr("Choose a station"),key:"select"}]
                        delegate: RowLayout {
                            id: shortcutRow
                            required property var modelData
                            visible: preferences.matchesShortcut(modelData)
                            Layout.fillWidth: true
                            spacing: 8
                            Label { text: modelData.label; Layout.fillWidth: true; elide: Text.ElideRight }
                            Button {
                                id: keyField
                                property bool recording: false
                                Connections { target: preferences; function onClosed() { keyField.recording = false } }
                                objectName: "shortcut_" + modelData.key
                                Layout.preferredWidth: 114
                                Layout.preferredHeight: 24
                                topInset: 0; bottomInset: 0; leftInset: 0; rightInset: 0
                                padding: 2
                                font.pixelSize: 12
                                Accessible.name: modelData.label + ": " + text
                                text: recording ? qsTr("Press keys…") : keys[modelData.key]
                                background: Rectangle {
                                    radius: Math.min(3, theme.radius)
                                    color: Qt.alpha(theme.foreground, keyField.activeFocus ? .07 : .035)
                                    border.width: 1
                                    border.color: keyField.activeFocus || keyField.recording ? theme.accent : win.line
                                }
                                contentItem: Label {
                                    text: keyField.text; font: keyField.font; color: theme.foreground
                                    horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                                    elide: Text.ElideRight
                                }
                                function beginRecording() {
                                    preferences.shortcutError = ""
                                    forceActiveFocus()
                                    recording = true
                                }
                                onClicked: beginRecording()
                                Keys.onShortcutOverride: event => { if (recording) event.accepted = true }
                                Keys.onPressed: event => {
                                    if (!recording) {
                                        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                                            event.accepted = true
                                            beginRecording()
                                        }
                                        return
                                    }
                                    event.accepted = true
                                    if (event.isAutoRepeat) return
                                    if (event.key === Qt.Key_Escape && event.modifiers === Qt.NoModifier) {
                                        recording = false
                                        return
                                    }
                                    const sequence = shortcutKeys.record(event.key, event.modifiers)
                                    if (!sequence) return
                                    recording = false
                                    preferences.assignShortcut(modelData, sequence)
                                }
                                onActiveFocusChanged: {
                                    if (!activeFocus) {
                                        recording = false
                                        return
                                    }
                                    const view = shortcutScroll.contentItem
                                    const top = shortcutRow.mapToItem(shortcutRows,0,0).y
                                    if (top < view.contentY) view.contentY = top
                                    else if (top + shortcutRow.height > view.contentY + shortcutScroll.availableHeight)
                                        view.contentY = top + shortcutRow.height - shortcutScroll.availableHeight
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    Dialog {
        id: add; title: qsTr("Add station"); anchors.centerIn: parent; modal: true; standardButtons: Dialog.Ok | Dialog.Cancel
        Binding { target: add.standardButton(Dialog.Ok); property: "text"; value: qsTr("OK") }
        Binding { target: add.standardButton(Dialog.Cancel); property: "text"; value: qsTr("Cancel") }
        onOpened: nameField.forceActiveFocus()
        onAccepted: { win.mode=0; search.clear(); countryScope=""; backend.addStation(nameField.text,urlField.text) }
        ColumnLayout { TextField { id: nameField; placeholderText: qsTr("Name"); Layout.preferredWidth: 330 } TextField { id: urlField; placeholderText: qsTr("Stream URL"); Layout.fillWidth: true } }
    }
    Dialog { id: help; objectName: "help"; title: qsTr("Shortcuts"); anchors.centerIn: parent; modal: true; standardButtons: Dialog.Close
        Binding { target: help.standardButton(Dialog.Close); property: "text"; value: qsTr("Close") }
        Label { text: keys.search + "   " + qsTr("Search stations") + "\n" + keys.add + "   " + qsTr("Add station") + "\n" + keys.play + "   " + qsTr("Play or stop") + "\n" + keys.up + " / " + keys.down + " / " + keys.select + "   " + qsTr("Choose a station") + "\n" + keys.quit + "   " + qsTr("Quit") }
    }
}
