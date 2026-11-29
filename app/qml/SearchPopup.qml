// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

Popup {
    id: popup
    property var session: null
    signal jumpRequested(var localId)
    signal pictureRequested(url source, string e2eId)

    readonly property int kThumbSize: 56
    readonly property int kChipInset: 8
    readonly property real kDisabledOpacity: 0.5

    parent: Overlay.overlay
    modal: true
    focus: true
    bottomMargin: activeFocus ? App.keyboardInset : 0
    readonly property real room: parent ? parent.height - popup.bottomMargin : 0
    x: parent ? (parent.width - width) / 2 : 0
    y: Theme.windowTopRoom / 2
    width: Math.min(Theme.windowWidth, parent ? parent.width - Theme.windowSideRoom : Theme.windowWidth)
    height: parent ? popup.room - Theme.windowTopRoom : implicitHeight
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: DialogFrame { }

    readonly property var kinds: [SearchKind.All, SearchKind.Pictures, SearchKind.Files, SearchKind.Voice,
        SearchKind.Links]
    readonly property int kind: kinds[kindTabs.currentIndex]
    readonly property bool textless: popup.kind === SearchKind.Voice
    onKindChanged: runSearch()

    function openSearch() {
        kindTabs.currentIndex = 0
        field.text = ""
        runSearch()
        open()
        field.forceActiveFocus()
    }
    function runSearch() {
        // A keyboard holds the word being typed outside text until it commits it.
        if (session) {
            session.searchMessages(popup.textless ? "" : field.displayText, popup.kind)
        }
    }
    // Reads on while the end of what is found is within a screen of the bottom.
    function readOn() {
        if (popup.session && !popup.session.searchDone && popup.opened
                && list.contentY + 2 * list.height >= list.originY + list.contentHeight) {
            popup.session.searchMore()
        }
    }
    Connections {
        target: popup.session
        function onSearchProgressed() { Qt.callLater(popup.readOn) }
    }

    Timer { id: searchDebounce; interval: 200; onTriggered: popup.runSearch() }

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        WindowHeader {
            title: popup.session && popup.session.activePeerName
                ? qsTr("Search • %1").arg(popup.session.activePeerName) : qsTr("Search")
            onCloseClicked: popup.close()
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.contentInset
            Layout.rightMargin: Theme.contentInset
            spacing: 8

            // Sized by the word: an equal split broke words at phone width.
            TabBar {
                id: kindTabs
                Layout.fillWidth: true
                readonly property real spare: {
                    let taken = 0
                    for (let i = 0; i < kindTabs.count; ++i) {
                        taken += kindTabs.itemAt(i).steadyWidth
                    }
                    const gaps = kindTabs.spacing * Math.max(0, kindTabs.count - 1)
                    return Math.max(0, (kindTabs.availableWidth - gaps - taken) / Math.max(1, kindTabs.count))
                }
                background: Rectangle {
                    radius: Theme.radius
                    color: Theme.surface
                    border.color: Theme.border
                }
                ModeTab { text: qsTr("All"); width: steadyWidth + kindTabs.spare }
                ModeTab { text: qsTr("Pictures"); width: steadyWidth + kindTabs.spare }
                ModeTab { text: qsTr("Files"); width: steadyWidth + kindTabs.spare }
                ModeTab { text: qsTr("Voice"); width: steadyWidth + kindTabs.spare }
                ModeTab { text: qsTr("Links"); width: steadyWidth + kindTabs.spare }
            }

            TextField {
                id: field
                Layout.fillWidth: true
                enabled: !popup.textless
                opacity: enabled ? 1 : popup.kDisabledOpacity
                placeholderText: qsTr("Search in conversation...")
                color: Theme.text
                placeholderTextColor: Theme.textDim
                leftPadding: 10
                rightPadding: clearField.width
                selectByMouse: true
                onDisplayTextChanged: searchDebounce.restart()
                background: Rectangle {
                    radius: 8
                    color: Theme.control
                    border.color: field.activeFocus ? Theme.green : Theme.controlEdge
                }
                IconButton {
                    id: clearField
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    height: parent.height
                    width: height
                    readonly property bool clears: field.enabled && field.displayText.length > 0
                    enabled: clearField.clears
                    iconName: clearField.clears ? "close" : "search"
                    tint: clearField.clears ? Theme.text : Theme.textDim
                    focusPolicy: Qt.NoFocus
                    Accessible.name: qsTr("Clear")
                    onClicked: field.clear()
                }
            }
        }

        Label {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.contentInset
            Layout.rightMargin: Theme.contentInset
            visible: (field.displayText.length > 0 && !popup.textless) || popup.kind !== SearchKind.All
            readonly property bool done: !!popup.session && popup.session.searchDone
            text: list.count === 0 ? (done ? qsTr("No matches") : qsTr("Searching..."))
                : done ? qsTr("Matches: %1").arg(list.count) : qsTr("Matches: %1+").arg(list.count)
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: Theme.contentInset
            Layout.rightMargin: Theme.contentInset
            Layout.bottomMargin: Theme.contentInset
            clip: true
            spacing: 6
            model: popup.session ? popup.session.searchResults : null
            onContentYChanged: Qt.callLater(popup.readOn)
            ScrollBar.vertical: ScrollBar {}
            delegate: ItemDelegate {
                id: hitDelegate
                width: list.width
                onClicked: popup.jumpRequested(modelData.id)
                padding: 10
                background: Rectangle {
                    radius: 8
                    color: hitDelegate.hovered ? Theme.surfaceAlt : Theme.surface
                    border.color: Theme.border
                }
                contentItem: ColumnLayout {
                    spacing: 4
                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true
                            text: modelData.author
                            color: Theme.authorName
                            font.pixelSize: Theme.fontSmall
                            font.weight: Font.Medium
                            elide: Text.ElideRight
                        }
                        Label {
                            text: modelData.time
                                ? new Date(modelData.time).toLocaleString(
                                    Qt.locale(Tr.language), "dd MMM hh:mm")
                                : ""
                            color: Theme.textDim
                            font.pixelSize: 10
                        }
                    }
                    Flow {
                        Layout.fillWidth: true
                        visible: modelData.pictures.length > 0
                        spacing: 4
                        Repeater {
                            model: modelData.pictures
                            delegate: Rectangle {
                                id: thumb
                                required property string modelData
                                property bool filled: false
                                width: popup.kThumbSize
                                height: popup.kThumbSize
                                radius: Theme.radiusSmall
                                color: Theme.deep
                                clip: true
                                Component.onCompleted: {
                                    if (popup.session) {
                                        popup.session.refillPicture(thumb.modelData)
                                    }
                                    thumb.filled = true
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: popup.pictureRequested("image://picture/" + thumb.modelData,
                                        thumb.modelData)
                                }
                                Image {
                                    anchors.fill: parent
                                    source: thumb.filled ? "image://picture/" + thumb.modelData : ""
                                    asynchronous: true
                                    fillMode: Image.PreserveAspectCrop
                                    sourceSize.width: popup.kThumbSize * 2
                                    sourceSize.height: popup.kThumbSize * 2
                                }
                            }
                        }
                    }
                    Repeater {
                        model: modelData.files
                        delegate: Rectangle {
                            id: fileChip
                            required property var modelData
                            readonly property bool saved: modelData.savedPath.length > 0
                                && !!popup.session && popup.session.fileExists(modelData.savedPath)
                            Layout.preferredWidth: fileLine.implicitWidth + 2 * popup.kChipInset
                            Layout.maximumWidth: hitDelegate.availableWidth
                            implicitHeight: fileLine.implicitHeight + 2 * popup.kChipInset
                            radius: Theme.radiusSmall
                            color: fileHover.hovered && fileChip.saved ? Theme.surfaceAlt : Theme.bg
                            border.color: Theme.border
                            RowLayout {
                                id: fileLine
                                anchors.fill: parent
                                anchors.margins: popup.kChipInset
                                spacing: 8
                                Icon { name: "file"; color: Theme.accent; size: 20 }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 0
                                    Label {
                                        Layout.fillWidth: true
                                        text: fileChip.modelData.name
                                        color: Theme.text
                                        font.weight: Font.Medium
                                        elide: Text.ElideMiddle
                                    }
                                    Label {
                                        visible: fileChip.modelData.size > 0
                                        text: App.humanBytes(fileChip.modelData.size)
                                        color: Theme.textDim
                                        font.pixelSize: Theme.fontSmall
                                    }
                                }
                            }
                            HoverHandler {
                                id: fileHover
                                cursorShape: fileChip.saved ? Qt.PointingHandCursor : Qt.ArrowCursor
                            }
                            MouseArea {
                                anchors.fill: parent
                                enabled: fileChip.saved
                                onClicked: popup.session.showInFolder(fileChip.modelData.savedPath)
                            }
                        }
                    }
                    Repeater {
                        model: modelData.voices
                        delegate: RowLayout {
                            id: voiceLine
                            required property var modelData
                            readonly property bool playing: !!popup.session
                                && popup.session.voicePlaying === modelData.e2eId
                            readonly property bool paused: voiceLine.playing && popup.session.voicePaused
                            Layout.fillWidth: true
                            spacing: 8
                            IconButton {
                                iconName: voiceLine.playing && !voiceLine.paused ? "close" : "play"
                                tint: Theme.accent
                                onClicked: voiceLine.paused ? popup.session.toggleVoicePause()
                                    : popup.session.playVoice(voiceLine.modelData.e2eId)
                            }
                            VoiceTrack {
                                Layout.fillWidth: true
                                stretched: true
                                session: popup.session
                                e2eId: voiceLine.modelData.e2eId
                                durationMs: voiceLine.modelData.durationMs
                                wave: voiceLine.modelData.wave
                            }
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        visible: text.length > 0
                        text: App.markupPlain(modelData.text)
                        color: Theme.text
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
}
