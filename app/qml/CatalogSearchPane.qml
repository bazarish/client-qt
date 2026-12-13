// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: root
    property var session: null
    property string call: ""
    property var hits: []
    property string problem: ""
    property bool searched: false
    readonly property bool busy: root.call.length > 0
    readonly property int kHeadGroups: 2
    readonly property int kGroupChars: 4
    signal chosen(string invite)

    spacing: 8

    function search() {
        const query = field.text.trim()
        if (!root.session || query.length === 0 || root.busy) {
            return
        }
        root.problem = ""
        root.call = root.session.searchCatalog(query)
    }

    function shortFingerprint(value) {
        const groups = value.match(new RegExp(".{1," + root.kGroupChars + "}", "g")) || []
        if (groups.length <= 2 * root.kHeadGroups) {
            return groups.join(" ")
        }
        return groups.slice(0, root.kHeadGroups).join(" ") + " ... "
            + groups.slice(groups.length - root.kHeadGroups).join(" ")
    }

    function focusField() {
        if (!App.mobile) {
            field.forceActiveFocus()
        }
    }

    Connections {
        target: root.session
        function onCatalogResult(call, hits, problem) {
            if (call !== root.call) {
                return
            }
            root.call = ""
            root.hits = hits
            root.problem = problem
            root.searched = true
        }
    }

    TextField {
        id: field
        Layout.fillWidth: true
        placeholderText: qsTr("Name or description")
        color: Theme.text
        placeholderTextColor: Theme.textDim
        leftPadding: 10
        rightPadding: go.width
        selectByMouse: true
        onAccepted: root.search()
        background: Rectangle {
            radius: 8
            color: Theme.control
            border.color: field.activeFocus ? Theme.green : Theme.controlEdge
        }
        IconButton {
            id: go
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            height: parent.height
            width: height
            enabled: !root.busy && field.text.trim().length > 0
            iconName: "search"
            tint: enabled ? Theme.text : Theme.textDim
            focusPolicy: Qt.NoFocus
            Accessible.name: qsTr("Find")
            onClicked: root.search()
        }
    }

    Label {
        Layout.fillWidth: true
        visible: text.length > 0
        text: root.busy ? qsTr("Searching...")
            : root.problem.length > 0 ? root.problem
            : (root.searched && root.hits.length === 0 ? qsTr("Nothing found") : "")
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.WordWrap
    }

    ListView {
        id: list
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        spacing: 2
        model: root.hits
        delegate: ItemDelegate {
            id: row
            required property var modelData
            width: ListView.view.width
            padding: 10
            focusPolicy: Theme.pressFocus
            Accessible.name: row.modelData.name
            onClicked: root.chosen(row.modelData.invite)
            background: Rectangle {
                radius: Theme.radius
                color: row.down ? Theme.pressed : (row.hovered ? Theme.rowHover : "transparent")
            }
            contentItem: ColumnLayout {
                spacing: 4
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Icon {
                        name: row.modelData.kind === "group" ? "people" : "robot"
                        color: Theme.textDim
                        size: Theme.iconInline
                    }
                    Label {
                        Layout.fillWidth: true
                        text: row.modelData.name
                        color: Theme.text
                        elide: Text.ElideRight
                    }
                }
                Flow {
                    Layout.fillWidth: true
                    visible: row.modelData.aliases.length > 0
                    spacing: 4
                    Repeater {
                        model: row.modelData.aliases
                        delegate: Rectangle {
                            required property string modelData
                            implicitWidth: chipText.implicitWidth + 12
                            implicitHeight: chipText.implicitHeight + 4
                            radius: Theme.radiusSmall
                            color: "transparent"
                            border.color: Theme.border
                            Label {
                                id: chipText
                                anchors.centerIn: parent
                                text: App.aliasSigil + parent.modelData
                                color: Theme.text
                                font.pixelSize: Theme.fontSmall
                            }
                        }
                    }
                }
                Label {
                    Layout.fillWidth: true
                    visible: row.modelData.about.length > 0
                    text: row.modelData.about
                    color: Theme.text
                    wrapMode: Text.Wrap
                    maximumLineCount: 3
                    elide: Text.ElideRight
                }
                Label {
                    Layout.fillWidth: true
                    text: root.shortFingerprint(row.modelData.fingerprint)
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }
            }
        }
    }
}
