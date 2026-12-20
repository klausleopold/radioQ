import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtCore
import QtQuick.Dialogs
import "Suite.js" as Suite
import "RadioIcons.js" as RadioIcons
ApplicationWindow {
    id: win
    readonly property color textSelectionBackground: !theme.light ? "#584361" : "#d9c6eb"
    readonly property color textSelectionForeground: !theme.light ? "#efe6dc" : "#292334"
    visible: true
    title: "radioQ"
    width: 820; height: 460
    minimumWidth: 520; minimumHeight: 320
    font.family: "Noto Sans"
    font.pixelSize: Suite.sizes.body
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
        property string add: "Ctrl+N"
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
        property string details: "Ctrl+I"
        property string contextMenu: "Shift+F10"
        property string areaNext: "F6"
        property string areaPrevious: "Shift+F6"
        property string undo: "Ctrl+Z"
        property string redo: "Ctrl+Shift+Z"
        property string coverEdit: "Ctrl+E"
        property string coverRefresh: "Ctrl+R"
        property string coverReset: "Ctrl+Shift+R"
    }
    readonly property var shortcutDefaults: {"search": "Ctrl+F", "quit": "Ctrl+Q", "play": "Space", "add": "Ctrl+N", "help": "F1", "down": "Down", "up": "Up", "select": "Return", "favorite": "Ctrl+B", "settings": "Ctrl+,", "moveUp": "Ctrl+Shift+Up", "moveDown": "Ctrl+Shift+Down", "favoritesTab": "1", "discoverTab": "2", "recentTab": "3", "details": "Ctrl+I", "contextMenu": "Shift+F10", "areaNext": "F6", "areaPrevious": "Shift+F6", "undo": "Ctrl+Z", "redo": "Ctrl+Shift+Z", "coverEdit": "Ctrl+E", "coverRefresh": "Ctrl+R", "coverReset": "Ctrl+Shift+R"}
    Settings { id: countryPrefs; category: "countries"; property var favorites: [] }
    property string countryScope: ""
    property string regionScope: ""
    property string genreScope: ""
    property int browseView: 0
    readonly property var browseViews: [
        {key: "top", label: qsTr("Top today"), hint: qsTr("Most Radio Browser clicks in the past 24 hours")},
        {key: "trend", label: qsTr("Trending"), hint: qsTr("Biggest rise in Radio Browser clicks compared with the previous 24 hours")},
        {key: "votes", label: qsTr("Most votes"), hint: qsTr("Most votes from the Radio Browser community")},
        {key: "random", label: qsTr("Random"), hint: qsTr("Pick Random again to show another selection")}
    ]
    readonly property bool searchingDirectory: mode === 1 && search.text.trim().length > 0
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
    readonly property var genreLabels: ({"rock": qsTr("Rock"), "classic rock": qsTr("Classic Rock"), "indie": qsTr("Indie"), "alternative": qsTr("Alternative"), "metal": qsTr("Metal"), "jazz": qsTr("Jazz"), "smooth jazz": qsTr("Smooth Jazz"), "bebop": qsTr("Bebop"), "blues": qsTr("Blues"), "swing": qsTr("Swing"), "pop": qsTr("Pop"), "top 40": qsTr("Top 40"), "hits": qsTr("Hits"), "80s": qsTr("80s"), "90s": qsTr("90s"), "electronic": qsTr("Electronic"), "house": qsTr("House"), "techno": qsTr("Techno"), "ambient": qsTr("Ambient"), "trance": qsTr("Trance"), "classical": qsTr("Classical"), "baroque": qsTr("Baroque"), "opera": qsTr("Opera"), "contemporary": qsTr("Contemporary"), "world": qsTr("World Music"), "latin": qsTr("Latin"), "reggae": qsTr("Reggae"), "folk": qsTr("Folk"), "news": qsTr("News"), "talk": qsTr("Talk"), "culture": qsTr("Culture"), "sports": qsTr("Sports"), "soul": qsTr("Soul"), "funk": qsTr("Funk"), "r&b": qsTr("R&B"), "hip hop": qsTr("Hip Hop")})
    onCountryScopeChanged: { regionScope = ""; backend.loadRegions(countryScope) }
    readonly property bool browsingFilters: browseButton.activeFocus || browseMenu.opened || countryPopup.opened || regionPopup.opened || genreFlow.activeFocus || regionButton.activeFocus || genreButton.activeFocus

    property int mode: 0
    property bool keyboardNavigation: false
    readonly property var suitePalette: Suite.palette(!theme.light)
    property color muted: Qt.alpha(theme.foreground, 0.72)
    property color line: Qt.alpha(theme.foreground, 0.24)
    property var station: backend.current
    property string selectedUrl: ""
    property int selectedRow: 0
    property bool restoringSelection: false
    property int dragFrom: -1
    property int dragTarget: -1
    function cancelDrag() { dragFrom = -1; dragTarget = -1 }
    function openStationMenu() {
        if (list.currentIndex >= 0 && list.count > 0) stationMenu.popup()
    }
    function selectedStation() { return backend.stations[list.currentIndex] || ({}) }
    function restoreSelection() {
        if (!list.count) { restoringSelection = false; if (infoPanel.visible) infoPanel.entry = ({}); return }
        let index = backend.stations.findIndex(s => backend.stationId(s) === selectedUrl)
        restoringSelection = true
        list.currentIndex = index >= 0 ? index : Math.min(selectedRow, list.count - 1)
        restoringSelection = false
        selectedRow = list.currentIndex
        selectedUrl = backend.stationId(selectedStation())
        updateSelectedInfo()
    }
    function refresh() {
        debounce.stop()
        const directory = mode === 1
        const countries = countryScope === "*" ? countryPrefs.favorites.join(",") : countryScope
        backend.browse(mode, directory ? search.text.trim() : search.text, directory ? countries : "",
                       directory ? regionScope : "", directory ? genreScope : "", browseViews[browseView].key)
    }
    function clearSearch() {
        debounce.stop()
        backend.cancelSearch()
        search.clear()
        refresh()
        list.forceActiveFocus()
    }
    function cycleArea(direction) {
        const areas = [list, search].concat(browseButton.visible ? [browseButton] : [])
                      .concat(infoPanel.visible ? [infoPanel] : []).concat([playerControls])
        let index = areas.findIndex(area => area.activeFocus)
        const target = areas[(index + direction + areas.length) % areas.length]
        target.forceActiveFocus(direction > 0 ? Qt.TabFocusReason : Qt.BacktabFocusReason)

    }
    function favoriteSelection() {
        if (list.activeFocus && list.currentIndex >= 0) backend.toggleStationFavorite(selectedStation())
        else if (playerControls.activeFocus) backend.toggleFavorite()
        else if (list.currentIndex >= 0) backend.toggleStationFavorite(selectedStation())
    }
    Connections {
        target: backend
        function onStationsAboutToChange() {
            if (list.currentIndex >= 0 && list.count > 0) {
                win.selectedUrl = backend.stationId(win.selectedStation())
                win.selectedRow = list.currentIndex
            }
            win.restoringSelection = true
        }
        function onStationsChanged() { Qt.callLater(win.restoreSelection) }
    }
    Component.onCompleted: refresh()
    Shortcut { enabled: !editStationDialog.opened && !preferences.opened && !coverDialog.opened; sequence: keys.search; onActivated: search.forceActiveFocus() }
    Shortcut { enabled: !editStationDialog.opened && !preferences.opened && !coverDialog.opened; sequence: keys.quit; onActivated: Qt.quit() }
    Shortcut { sequence: keys.play; enabled: !playerControls.activeFocus && !infoPanel.activeFocus && !browsingFilters && !search.activeFocus && !editStationDialog.opened && !add.opened && !preferences.opened && !help.opened && !coverDialog.opened; onActivated: backend.toggle() }
    Shortcut { enabled: !editStationDialog.opened && !preferences.opened && !coverDialog.opened; sequence: keys.add; onActivated: add.open() }
    Shortcut { enabled: !editStationDialog.opened && !preferences.opened && !coverDialog.opened; sequence: keys.help; onActivated: help.open() }
    Shortcut { sequence: keys.down; enabled: !coverDialog.opened && !search.activeFocus && !editStationDialog.opened && !add.opened && !preferences.opened && !help.opened && !country.activeFocus && !browsingFilters && list.activeFocus; onActivated: { keyboardNavigation = true; list.forceActiveFocus(); list.incrementCurrentIndex(); updateSelectedInfo() } }
    Shortcut { sequence: keys.up; enabled: !coverDialog.opened && !search.activeFocus && !editStationDialog.opened && !add.opened && !preferences.opened && !help.opened && !country.activeFocus && !browsingFilters && list.activeFocus; onActivated: { keyboardNavigation = true; list.forceActiveFocus(); list.decrementCurrentIndex(); updateSelectedInfo() } }
    Shortcut { sequence: keys.select; enabled: list.activeFocus && !editStationDialog.opened && !preferences.opened && !coverDialog.opened; onActivated: backend.play(list.currentIndex) }
    Shortcut { sequence: keys.favorite; enabled: usableKeys; onActivated: favoriteSelection() }
    Shortcut { sequence: keys.settings; enabled: !editStationDialog.opened && !preferences.opened; onActivated: preferences.open() }
    readonly property bool usableKeys: !stationMenu.opened && !search.activeFocus && !editStationDialog.opened && !preferences.opened && !add.opened && !help.opened && !coverDialog.opened && !browsingFilters
    Shortcut { sequence: keys.areaNext; enabled: !editStationDialog.opened && !preferences.opened && !add.opened && !help.opened && !coverDialog.opened && !countryPopup.opened && !regionPopup.opened && !browseMenu.opened; onActivated: cycleArea(1) }
    Shortcut { sequence: keys.areaPrevious; enabled: !editStationDialog.opened && !preferences.opened && !add.opened && !help.opened && !coverDialog.opened && !countryPopup.opened && !regionPopup.opened && !browseMenu.opened; onActivated: cycleArea(-1) }
    Shortcut { sequence: keys.undo; enabled: usableKeys && backend.canUndo; onActivated: backend.undo() }
    Shortcut { sequence: keys.contextMenu; enabled: usableKeys && list.activeFocus; onActivated: openStationMenu() }
    Shortcut { sequence: "Esc"; enabled: dragFrom >= 0; onActivated: cancelDrag() }
    Shortcut { sequence: keys.redo; enabled: usableKeys && backend.canRedo; onActivated: backend.redo() }
    function moveStation(from,to) {
        if (mode !== 0 || from < 0 || to < 0 || to >= list.count) return
        backend.moveFavorite(from,to)
        list.currentIndex = to
        selectedUrl = backend.stationId(selectedStation())
        selectedRow = to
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
        property string iconName: ""
        property bool iconFilled: false
        property color iconColor: enabled ? theme.foreground : win.muted
        Accessible.name: hint
        hoverEnabled: true
        ToolTip.visible: quiet.hovered || quiet.visualFocus
        ToolTip.delay: 150
        ToolTip.timeout: -1
        ToolTip.text: hint + (keyHint ? " (" + keyHint + ")" : "")
        implicitHeight: Suite.sizes.field
        implicitWidth: iconName ? 28 : implicitContentWidth + leftPadding + rightPadding
        padding: 5
        flat: true
        background: Rectangle {
            radius: Math.min(3, theme.radius)
            color: quiet.down ? Qt.alpha(theme.accent, .18) : quiet.hovered ? Qt.alpha(theme.foreground, .08) : "transparent"
            border.width: quiet.visualFocus ? 1 : 0
            border.color: theme.accent
        }
        contentItem: Item {
            implicitWidth: quiet.iconName ? Suite.sizes.icon : quietLabel.implicitWidth
            implicitHeight: quiet.iconName ? Suite.sizes.icon : quietLabel.implicitHeight
            Label {
                id: quietLabel
                anchors.fill: parent
                visible: !quiet.iconName
                text: quiet.text; font: quiet.font
                color: quiet.enabled ? theme.foreground : win.muted
                horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
            }
            SuiteIcon {
                anchors.centerIn: parent
                visible: !!quiet.iconName && !RadioIcons.icons[quiet.iconName]
                name: visible ? quiet.iconName : ""
                color: quiet.iconColor
            }
            Image {
                anchors.centerIn: parent
                width: Suite.sizes.icon; height: width
                visible: !!RadioIcons.icons[quiet.iconName]
                source: visible ? RadioIcons.source(quiet.iconName, quiet.iconColor, quiet.iconFilled) : ""
                sourceSize.width: 32; sourceSize.height: 32
            }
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
        selectionColor: win.textSelectionBackground
        selectedTextColor: win.textSelectionForeground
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
    component Caption: Label { color: win.muted; font.pixelSize: Suite.sizes.secondary }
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
                Layout.fillWidth: true; Layout.preferredHeight: Suite.sizes.header
                Layout.leftMargin: 12; Layout.rightMargin: 12
                Image { source: "qrc:/radioq.svg"; Layout.preferredWidth: 24; Layout.preferredHeight: 24 }
                Label { text: "radioQ"; font.pixelSize: Suite.sizes.title; font.bold: true; visible: win.width >= 680 }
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
                QuietButton { iconName: "search"; hint: qsTr("Search stations"); keyHint: keys.search; onClicked: search.forceActiveFocus() }
                QuietButton { iconName: "plus"; hint: qsTr("Add station"); keyHint: keys.add; Accessible.name: hint; onClicked: add.open() }
                QuietButton { iconName: "settings"; hint: qsTr("Settings"); keyHint: keys.settings; Accessible.name: hint; onClicked: preferences.open() }
                QuietButton { iconName: "details"; hint: qsTr("Station information"); keyHint: keys.details; Accessible.name: hint; highlighted: infoPanel.visible; enabled: infoPanel.visible || list.count > 0; onClicked: win.toggleInfo() }
            }
            Rule { Layout.fillWidth: true }
            RowLayout {
                Layout.fillWidth: true; Layout.fillHeight: true; spacing: 0
                ColumnLayout {
                    Layout.fillWidth: true; Layout.fillHeight: true
                    Layout.margins: 12; spacing: 6
                    RowLayout {
                        Layout.fillWidth: true
                        TextField {
                            selectionColor: win.textSelectionBackground
                            selectedTextColor: win.textSelectionForeground
                            id: search; objectName: "stationSearch"
                            implicitHeight: 30; Layout.fillWidth: true
                            placeholderText: [qsTr("Search favorites"), qsTr("Search station directory"), qsTr("Search recently played")][win.mode]
                            onTextEdited: {
                                if (mode === 1 && !searchingDirectory) refresh()
                                else {
                                    if (mode === 1) backend.cancelSearch()
                                    debounce.restart()
                                }
                            }
                            onAccepted: { refresh(); list.forceActiveFocus() }
                            Keys.onEscapePressed: clearSearch()
                        }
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
                                    TextField {
                                        selectionColor: win.textSelectionBackground
                                        selectedTextColor: win.textSelectionForeground
                                        id: countrySearch; Layout.fillWidth: true; placeholderText: qsTr("Search countries"); Keys.onDownPressed: { countryList.currentIndex = 0; countryList.forceActiveFocus() } }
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
                                                iconName: "star"; iconFilled: countryPrefs.favorites.includes(modelData.code)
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
                                    TextField {
                                        selectionColor: win.textSelectionBackground
                                        selectedTextColor: win.textSelectionForeground
                                        id: regionSearch; Layout.fillWidth: true; placeholderText: qsTr("Search regions"); Keys.onDownPressed: { regionList.currentIndex = 0; regionList.forceActiveFocus() } }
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
                            text: (genreLabels[genreScope] || qsTr("Browse genres")) + (genresExpanded ? " ▴" : " ▾")
                            onClicked: genresExpanded = !genresExpanded
                        }
                        QuietButton {
                            iconName: "close"; hint: qsTr("Clear filters")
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
                                        text: genreLabels[modelData] || qsTr("All genres")
                                        background: Rectangle { color: genreScope === modelData ? Qt.alpha(theme.accent,.22) : "transparent"; border.color: theme.accent; border.width: parent.visualFocus ? 1 : 0 }
                                        onClicked: { genreScope = modelData; refresh() }
                                    }
                                }
                            }
                        }
                    }
                    RowLayout {
                        visible: mode === 1
                        Layout.fillWidth: true
                        Layout.preferredHeight: Suite.sizes.field
                        Caption {
                            objectName: "discoverHeading"
                            text: searchingDirectory ? qsTr("Search results") : qsTr("Browse")
                        }
                        QuietButton {
                            id: browseButton
                            objectName: "browseView"
                            visible: mode === 1 && !searchingDirectory
                            text: browseViews[browseView].label + " ▾"
                            hint: browseViews[browseView].hint
                            Accessible.name: browseViews[browseView].label
                            Accessible.description: hint
                            Keys.onReturnPressed: browseMenu.open()
                            Keys.onEnterPressed: browseMenu.open()
                            onClicked: browseMenu.open()
                            Menu {
                                id: browseMenu
                                objectName: "browseViewMenu"
                                y: browseButton.height
                                focus: true
                                onOpened: currentIndex = browseView
                                onClosed: Qt.callLater(() => { if (browseButton.visible) browseButton.forceActiveFocus(Qt.TabFocusReason) })
                                Repeater {
                                    model: browseViews
                                    delegate: MenuItem {
                                        required property int index
                                        required property var modelData
                                        text: modelData.label
                                        checkable: true
                                        checked: browseView === index
                                        onTriggered: {
                                            browseView = index
                                            refresh()
                                        }
                                    }
                                }
                            }
                        }
                        Item { Layout.fillWidth: true }
                    }
                    Timer { id: debounce; interval: 350; onTriggered: refresh() }
                    RowLayout {
                        Layout.fillWidth: true; Layout.leftMargin: 10; Layout.rightMargin: 10; spacing: 10
                        Item { Layout.preferredWidth: 28 }
                        Caption { text: qsTr("Station"); Layout.fillWidth: true }
                        Caption { text: qsTr("Country"); Layout.preferredWidth: 125; visible: list.width >= 650 }
                        Caption { text: qsTr("Quality"); Layout.preferredWidth: 85; visible: list.width >= 740 }
                        QuietButton { iconName: "edit"; hint: qsTr("Edit cover"); keyHint: keys.coverEdit; Accessible.name: hint; enabled: list.currentIndex >= 0 && list.count > 0; onClicked: openCover() }
                    }
                    ListView {
                        id: list; objectName: "stations"
                        Layout.fillWidth: true; Layout.fillHeight: true; clip: true; focus: true
                        model: backend.stations
                        onCurrentIndexChanged: {
                            if (!restoringSelection && activeFocus && currentIndex >= 0 && currentIndex < backend.stations.length) {
                                selectedUrl = backend.stationId(selectedStation())
                                selectedRow = currentIndex
                                updateSelectedInfo()
                            }
                        }
                        Keys.onPressed: event => {
                            if (event.key === Qt.Key_Home || event.key === Qt.Key_End) {
                                currentIndex = event.key === Qt.Key_Home ? 0 : count - 1
                                updateSelectedInfo(); event.accepted = true
                            }
                        }
                        Menu {
                            id: stationMenu
                            MenuItem { text: qsTr("Play station"); onTriggered: backend.play(list.currentIndex) }
                            MenuItem { text: qsTr("Toggle favorite"); onTriggered: backend.toggleStationFavorite(selectedStation()) }
                            MenuItem { text: qsTr("Station information"); onTriggered: showInfo(selectedStation()) }
                            MenuItem { text: qsTr("Edit cover"); onTriggered: openCover() }
                            MenuItem { text: qsTr("Edit saved station"); enabled: backend.isFavorite(selectedStation()); onTriggered: editStationDialog.open() }
                            MenuItem { text: qsTr("Copy stream URL"); onTriggered: backend.copyStreamUrl(selectedStation()) }
                        }
                        delegate: Rectangle {
                            id: stationRow
                            required property var modelData
                            required property int index
                            width: list.width; height: 46
                            readonly property bool live: backend.playing && backend.stationId(modelData) === backend.stationId(win.station)
                            function activateStation() {
                                win.keyboardNavigation = false
                                list.currentIndex = index
                                list.forceActiveFocus()
                                win.updateSelectedInfo()
                                backend.play(index)
                            }
                            HoverHandler { id: rowHover }
                            color: ListView.isCurrentItem ? Qt.alpha(theme.accent,.10) : "transparent"; radius: Math.min(4,theme.radius)
                            border.width: ListView.isCurrentItem ? 1 : 0; border.color: theme.accent
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 6; spacing: 10
                                Item { Layout.preferredWidth: 28 }
                                StationLogo { entry: modelData; Layout.preferredWidth: 85; Layout.preferredHeight: 34 }
                                Label { text: modelData.name || ""; Layout.fillWidth: true; elide: Text.ElideRight }
                                Caption { text: modelData.country || "—"; Layout.preferredWidth: 125; elide: Text.ElideRight; visible: list.width >= 650 }
                                Caption { text: modelData.bitrate > 0 ? modelData.bitrate + " kbps" : "—"; Layout.preferredWidth: 85; visible: list.width >= 740 }
                                Item { Layout.preferredWidth: 32 }
                            }
                            Rule { anchors.bottom: parent.bottom; width: parent.width; visible: !parent.ListView.isCurrentItem }
                            Rectangle {
                                visible: win.dragFrom >= 0 && win.dragTarget === index && win.dragFrom !== index
                                anchors.left: parent.left; anchors.right: parent.right
                                y: win.dragFrom < index ? parent.height - height : 0
                                height: 3; color: theme.accent; z: 3
                            }
                            MouseArea {
                                anchors.fill: parent
                                acceptedButtons: Qt.LeftButton | Qt.RightButton
                                preventStealing: win.mode === 0
                                property real startY
                                onPressed: mouse => {
                                    win.keyboardNavigation = false; startY = mouse.y; list.currentIndex = index; list.forceActiveFocus(); selectedUrl = backend.stationId(selectedStation()); selectedRow = index
                                    if (mouse.button === Qt.RightButton) { win.openStationMenu(); return }
                                    if (win.mode === 0) { win.dragFrom = index; win.dragTarget = index }
                                }
                                onPositionChanged: mouse => {
                                    if (pressed && win.dragFrom === index)
                                        win.dragTarget = Math.max(0, Math.min(list.count - 1, index + Math.round((mouse.y - startY) / stationRow.height)))
                                }
                                onCanceled: win.cancelDrag()
                                onClicked: if (infoPanel.visible) infoPanel.entry = modelData
                                onDoubleClicked: mouse => {
                                    if (mouse.button !== Qt.LeftButton) return
                                    win.cancelDrag()
                                    stationRow.activateStation()
                                }
                                onReleased: mouse => {
                                    const target = win.dragTarget
                                    const from = win.dragFrom
                                    win.cancelDrag()
                                    if (mouse.button === Qt.LeftButton && from === index && target >= 0 && target !== from)
                                        win.moveStation(from, target)
                                }
                            }
                            QuietButton {
                                objectName: "stationPlay"
                                anchors.left: parent.left; anchors.leftMargin: 6; anchors.verticalCenter: parent.verticalCenter
                                width: 28; iconName: "play"
                                visible: stationRow.live || (!win.keyboardNavigation && (rowHover.hovered || hovered)) || (list.activeFocus && list.currentIndex === index) || activeFocus
                                hint: qsTr("Play station"); keyHint: keys.select; Accessible.name: hint
                                iconColor: stationRow.live ? theme.accent : win.muted; iconFilled: stationRow.live
                                onClicked: stationRow.activateStation()
                            }
                            QuietButton {
                                anchors.right: parent.right; anchors.rightMargin: 5; anchors.verticalCenter: parent.verticalCenter
                                width: 32; iconName: "star"; iconFilled: { let revision = backend.revision; return backend.isFavorite(modelData) }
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
        focus: false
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
                StationLogo { entry: infoPanel.entry; Layout.preferredWidth: 100; Layout.preferredHeight: 60 }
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
            Caption { visible: !!backend.storageError; text: backend.storageError; Layout.fillWidth: true; Layout.leftMargin: 12; color: win.suitePalette.danger }
            Rule { Layout.fillWidth: true }
            FocusScope {
                id: playerControls
                Layout.fillWidth: true; Layout.preferredHeight: 60
                RowLayout { anchors.fill: parent; anchors.leftMargin: 14; anchors.rightMargin: 14; spacing: 10
                StationLogo { entry: win.station; Layout.preferredWidth: 38; Layout.preferredHeight: 38 }
                ColumnLayout {
                    id: footerStation
                    objectName: "footerStation"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 48
                    Layout.preferredWidth: 120
                    Label { text: win.station.name || "radioQ"; textFormat: Text.PlainText; font.bold: true; font.pixelSize: 14; Layout.fillWidth: true; elide: Text.ElideRight }
                    Caption { text: backend.playbackStatus; textFormat: Text.PlainText; Layout.fillWidth: true; elide: Text.ElideRight }
                }
                Label {
                    id: footerTrack
                    objectName: "footerTrack"
                    text: backend.title
                    visible: text.length > 0
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    Layout.minimumWidth: 60
                    Layout.preferredWidth: 240
                    font.pixelSize: 13
                    wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    Accessible.name: text
                    HoverHandler { id: trackHover }
                    ToolTip.visible: trackHover.hovered && footerTrack.truncated
                    ToolTip.text: footerTrack.text
                }
                QuietButton { iconName: "skip-back"; hint: qsTr("Previous station"); enabled: backend.canPrevious; onClicked: backend.previous() }
                QuietButton { objectName: "playButton"; iconName: backend.playing ? "square" : "play"; hint: backend.playing ? qsTr("Stop playback") : qsTr("Play or stop"); keyHint: keys.play; focus: true; Accessible.name: hint; font.pixelSize: 16; onClicked: backend.toggle() }
                QuietButton { iconName: "skip-forward"; hint: qsTr("Next station"); enabled: backend.canNext; onClicked: backend.next() }
                QuietButton { iconName: "star"; iconFilled: backend.favorite; hint: qsTr("Toggle favorite"); keyHint: keys.favorite; Accessible.name: hint; font.pixelSize: 16; enabled: !!win.station.name; onClicked: backend.toggleFavorite() }
                QuietButton { iconName: backend.volume > 0 ? "volume-2" : "volume-x"; hint: backend.volume > 0 ? qsTr("Mute") : qsTr("Unmute"); onClicked: backend.toggleMute() }
                Slider { objectName: "footerVolume"; Layout.preferredWidth: win.width < 650 ? 75 : 110; from: 0; to: 1; value: backend.volume; onMoved: backend.volume = value; Accessible.name: qsTr("Volume") }
                Caption { text: Math.round(backend.volume * 100) + "%" }
                }
            }
        }
    }
    Shortcut { sequence: keys.details; enabled: usableKeys && (infoPanel.visible || list.count > 0); onActivated: win.toggleInfo() }
    Dialog {
        id: coverDialog
        objectName: "coverDialog"
        property var entry: ({})
        title: qsTr("Edit cover")
        anchors.centerIn: parent
        modal: true; focus: true
        standardButtons: Dialog.Close
        Binding { target: coverDialog.standardButton(Dialog.Close); property: "text"; value: qsTr("Close") }
        onClosed: backend.cancelCovers()
        onOpened: { coverUrl.text = backend.cover(entry); custom.checked = false; coverKeywords.text = (entry.name || "").split("|")[0].trim() + " logo"; backend.findCovers(entry); coverKeywords.forceActiveFocus(); coverKeywords.selectAll() }
        Shortcut { sequence: keys.coverRefresh; enabled: coverDialog.opened; onActivated: backend.findCovers(coverDialog.entry,coverKeywords.text) }
        Shortcut { sequence: keys.coverReset; enabled: coverDialog.opened; onActivated: { backend.setCover(coverDialog.entry,""); coverUrl.text = backend.cover(coverDialog.entry) } }
        ColumnLayout {
            Label { text: coverDialog.entry.name || "" }
            RowLayout {
                Layout.fillWidth: true
                TextField {
                    selectionColor: win.textSelectionBackground
                    selectedTextColor: win.textSelectionForeground
                    id: coverKeywords
                    objectName: "coverKeywords"
                    KeyNavigation.tab: coverList
                    Layout.fillWidth: true
                    placeholderText: qsTr("Search images by keywords")
                    onAccepted: { backend.findCovers(coverDialog.entry,text); coverList.forceActiveFocus() }
                }
                QuietButton { focusPolicy: Qt.ClickFocus; iconName: "search"; hint: qsTr("Search images by keywords"); keyHint: keys.coverRefresh; Accessible.name: hint; onClicked: { backend.findCovers(coverDialog.entry,coverKeywords.text); coverList.forceActiveFocus() } }
            }
            RowLayout {
                Label { text: qsTr("Choose a station logo"); font.bold: true; Layout.fillWidth: true }
                Caption { text: backend.coverStatus }
            }
            GridView {
                id: coverList
                objectName: "coverList"
                activeFocusOnTab: true
                KeyNavigation.backtab: coverKeywords
                Layout.preferredWidth: Math.min(420, win.width - 70); Layout.preferredHeight: Math.min(240, win.height - 160)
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
                TextField {
                    selectionColor: win.textSelectionBackground
                    selectedTextColor: win.textSelectionForeground
                    id: coverUrl; visible: custom.checked; Layout.preferredWidth: 260; placeholderText: qsTr("Image URL or local path"); onAccepted: backend.setCover(coverDialog.entry,text) }
                QuietButton { visible: custom.checked; iconName: "check"; hint: qsTr("Apply cover"); keyHint: "Enter"; Accessible.name: hint; onClicked: backend.setCover(coverDialog.entry,coverUrl.text) }

                QuietButton { iconName: "undo"; hint: qsTr("Restore default"); keyHint: keys.coverReset; Accessible.name: hint; onClicked: { backend.setCover(coverDialog.entry,""); coverUrl.text = backend.cover(coverDialog.entry) } }
            }
            RowLayout {
                CheckBox { id: custom; text: qsTr("Custom image") }
                QuietButton { text: qsTr("Choose image file"); onClicked: coverFile.open() }
            }
            FileDialog {
                id: coverFile
                title: qsTr("Choose image file")
                nameFilters: ["Images (*.png *.jpg *.jpeg *.svg *.webp *.ico)"]
                onAccepted: {
                    if (backend.setCover(coverDialog.entry, selectedFile.toString()))
                        coverUrl.text = backend.cover(coverDialog.entry)
                }
            }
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
                iconName: "close"; hint: qsTr("Close"); Accessible.name: hint
                onClicked: preferences.close()
                Keys.onReturnPressed: preferences.close()
            }
        }
        property string shortcutError: ""
        function assignShortcut(entry, sequence) {
            const conflict = shortcutRepeater.model.find(other => other.key !== entry.key &&
                shortcutKeys.conflicts(sequence, keys[other.key]))
            const action = conflict ? conflict.label : ""
            if (action) {
                shortcutError = qsTr("%1 is already assigned to %2.").arg(sequence).arg(action)
                return
            }
            shortcutError = ""
            keys[entry.key] = sequence
        }
        function resetShortcuts() {
            for (const key in win.shortcutDefaults) keys[key] = win.shortcutDefaults[key]
            shortcutError = ""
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
            RowLayout {
                Layout.fillWidth: true
                Caption { text: qsTr("Shortcuts"); font.bold: true; Layout.fillWidth: true }
                QuietButton { text: qsTr("Reset all shortcuts"); onClicked: preferences.resetShortcuts() }
            }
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
                        model: [{label:qsTr("Station information"),key:"details"},{label:qsTr("Station actions"),key:"contextMenu"},{label:qsTr("Next area"),key:"areaNext"},{label:qsTr("Previous area"),key:"areaPrevious"},{label:qsTr("Undo"),key:"undo"},{label:qsTr("Redo"),key:"redo"},{label:qsTr("Move favorite up"),key:"moveUp"},{label:qsTr("Move favorite down"),key:"moveDown"},{label:qsTr("Favorites"),key:"favoritesTab"},{label:qsTr("Discover"),key:"discoverTab"},{label:qsTr("Recently played"),key:"recentTab"},{label:qsTr("Edit cover"),key:"coverEdit"},{label:qsTr("Refresh cover"),key:"coverRefresh"},{label:qsTr("Restore default"),key:"coverReset"},{label:qsTr("Search stations"),key:"search"},{label:qsTr("Play or stop"),key:"play"},{label:qsTr("Add station"),key:"add"},{label:qsTr("Toggle favorite"),key:"favorite"},{label:qsTr("Shortcuts"),key:"help"},{label:qsTr("Settings"),key:"settings"},{label:qsTr("Quit"),key:"quit"},{label:qsTr("Next station"),key:"down"},{label:qsTr("Previous station"),key:"up"},{label:qsTr("Choose a station"),key:"select"}]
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
                                ToolTip.visible: hovered || visualFocus
                                ToolTip.text: qsTr("Enter to record, Delete to disable")
                                text: recording ? qsTr("Press keys…") : keys[modelData.key] || qsTr("Disabled")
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
                                        if (event.key === Qt.Key_Delete) {
                                            event.accepted = true
                                            preferences.assignShortcut(modelData, "")
                                            return
                                        }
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
        id: add; property string error: ""; title: qsTr("Add station"); anchors.centerIn: parent; modal: true
        onOpened: { nameField.forceActiveFocus(); error = "" }
        function submit() {
            if (!backend.addStation(nameField.text, urlField.text)) {
                error = qsTr("Enter a name and a unique HTTP(S) stream URL.")
                return
            }
            win.mode=0; search.clear(); countryScope=""; refresh(); nameField.clear(); urlField.clear(); close()
            list.forceActiveFocus()
        }
        standardButtons: Dialog.NoButton
        footer: DialogButtonBox {
            Button { text: qsTr("Cancel"); onClicked: add.reject() }
            Button { text: qsTr("OK"); onClicked: add.submit() }
        }
        ColumnLayout {
            TextField {
                selectionColor: win.textSelectionBackground
                selectedTextColor: win.textSelectionForeground
                id: nameField; placeholderText: qsTr("Name"); Layout.preferredWidth: 330; onAccepted: urlField.forceActiveFocus() }
            TextField {
                selectionColor: win.textSelectionBackground
                selectedTextColor: win.textSelectionForeground
                id: urlField; placeholderText: qsTr("Stream URL"); Layout.fillWidth: true; onAccepted: add.submit() }
            Label { text: add.error; visible: !!text; Layout.fillWidth: true; wrapMode: Text.Wrap }
        }
    }
    Dialog {
        id: editStationDialog
        property var entry: ({})
        property string error: ""
        title: qsTr("Edit saved station")
        anchors.centerIn: parent
        modal: true; focus: true
        onOpened: {
            entry = selectedStation()
            editName.text = entry.name || ""
            editUrl.text = entry.url_resolved || ""
            editWebsite.text = entry.homepage || ""
            error = ""
            editName.forceActiveFocus()
        }
        onClosed: list.forceActiveFocus()
        function submit() {
            if (!backend.editStation(entry, editName.text, editUrl.text, editWebsite.text)) {
                error = qsTr("Enter a valid name and unique stream URL; the website is optional.")
                return
            }
            close()
        }
        footer: DialogButtonBox {
            Button { text: qsTr("Cancel"); onClicked: editStationDialog.reject() }
            Button { text: qsTr("OK"); onClicked: editStationDialog.submit() }
        }
        ColumnLayout {
            Label { text: qsTr("Name") }
            TextField {
                selectionColor: win.textSelectionBackground
                selectedTextColor: win.textSelectionForeground
                id: editName; Layout.preferredWidth: 330; onAccepted: editUrl.forceActiveFocus() }
            Label { text: qsTr("Stream URL") }
            TextField {
                selectionColor: win.textSelectionBackground
                selectedTextColor: win.textSelectionForeground
                id: editUrl; Layout.fillWidth: true; onAccepted: editWebsite.forceActiveFocus() }
            Label { text: qsTr("Website") }
            TextField {
                selectionColor: win.textSelectionBackground
                selectedTextColor: win.textSelectionForeground
                id: editWebsite; Layout.fillWidth: true; onAccepted: editStationDialog.submit() }
            Label { text: editStationDialog.error; visible: !!text; Layout.fillWidth: true; wrapMode: Text.Wrap }
        }
    }
    Dialog { id: help; objectName: "help"; title: qsTr("Shortcuts"); anchors.centerIn: parent; modal: true; standardButtons: Dialog.Close
        Binding { target: help.standardButton(Dialog.Close); property: "text"; value: qsTr("Close") }
        width: Math.min(360, win.width - 24)
        height: Math.min(440, win.height - 24)
        ScrollView {
            anchors.fill: parent
            contentWidth: availableWidth
            ColumnLayout {
                width: parent.width
                Repeater {
                    model: shortcutRepeater.model
                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        Label { text: modelData.label; Layout.fillWidth: true }
                        Caption { text: keys[modelData.key] || qsTr("Disabled") }
                    }
                }
            }
        }
    }
}
