// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

ColumnLayout {
    id: form
    property var session: null
    property string actionText: qsTr("Connect")
    property var initialFacades: []
    property string initialFingerprint: ""
    property var initialReseeds: []
    property string shownFingerprint: ""
    property var shownReseeds: []
    signal submitted()

    property color linkBorderColor: Theme.controlEdge

    spacing: 14
    Layout.fillWidth: true

    Component.onCompleted: reset()
    onInitialFingerprintChanged: {
        if (linkField.text.length === 0 && fpField.text.length === 0
                && facadeList().length === 0 && reseedList().length === 0) {
            reset()
        }
    }

    function reset() {
        fillFrom(initialFacades, initialFingerprint, initialReseeds)
        linkField.text = ""
        flashRevert.stop()
        form.linkBorderColor = Theme.controlEdge
    }

    function fillFrom(facades, fingerprint, reseeds) {
        fillModel(facadeModel, facades)
        fillModel(reseedModel, reseeds)
        fpField.text = fingerprint
        form.shownFingerprint = fingerprint
        form.shownReseeds = reseeds
    }

    function fillModel(model, urls) {
        model.clear()
        for (var i = 0; i < urls.length; ++i) {
            model.append({ url: urls[i] })
        }
        if (model.count === 0) {
            model.append({ url: "" })
        }
    }

    function listOf(model) {
        var urls = []
        for (var i = 0; i < model.count; ++i) {
            var u = model.get(i).url.trim()
            if (u.length > 0) urls.push(u)
        }
        return urls
    }

    function facadeList() { return listOf(facadeModel) }
    function reseedList() { return listOf(reseedModel) }

    function flashRed() {
        flashRevert.stop()
        form.linkBorderColor = Theme.danger
        flashRevert.interval = 2000
        flashRevert.start()
    }
    function flashGreen() {
        flashRevert.stop()
        form.linkBorderColor = Theme.success
        flashRevert.interval = 1000
        flashRevert.start()
    }

    function connect() {
        form.session.connectServer(form.facadeList(), fpField.text.trim(), form.reseedList())
        form.submitted()
    }

    function takeLink(uri) {
        linkField.text = uri
        form.parseLink()
    }

    function parseLink() {
        var t = linkField.text.trim()
        if (t.length === 0) {
            flashRevert.stop()
            form.linkBorderColor = Theme.controlEdge
            return
        }
        var info = form.session ? form.session.parseServerLink(t) : null
        if (info && info.serverFp && info.serverFp.length > 0) {
            form.fillFrom(info.facades || [], info.serverFp, info.reseeds || [])
            flashGreen()
        } else {
            flashRed()
        }
    }

    Timer { id: parseTimer; interval: 300; onTriggered: form.parseLink() }
    Timer { id: flashRevert; onTriggered: form.linkBorderColor = Theme.controlEdge }

    ServerMoveDialog {
        id: moveDialog
        parent: Overlay.overlay
        onConfirmed: form.connect()
    }

    ListModel { id: facadeModel }
    ListModel { id: reseedModel }

    RowLayout {
        Layout.fillWidth: true
        TextField {
            id: linkField
            Layout.fillWidth: true
            placeholderText: qsTr("Paste a server link")
            color: Theme.text
            placeholderTextColor: Theme.textDim
            selectByMouse: true
            onTextChanged: parseTimer.restart()
            background: Rectangle {
                radius: 8
                color: Theme.control
                border.color: Qt.colorEqual(form.linkBorderColor, Theme.controlEdge)
                    ? (linkField.activeFocus ? Theme.accent : Theme.controlEdge)
                    : form.linkBorderColor
                border.width: 1
                Behavior on border.color { ColorAnimation { duration: 300 } }
            }
        }
        QrScanButton {
            onDecoded: function(text) { linkField.text = text }
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 4
        visible: form.shownFingerprint.length > 0

        Label {
            text: qsTr("Server fingerprint")
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
        }
        Fingerprint {
            whole: true
            value: form.shownFingerprint
            color: Theme.text
            Layout.fillWidth: true
        }
        Label {
            visible: form.shownReseeds.length > 0
            Layout.topMargin: 6
            text: qsTr("Reseeds")
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
        }
        Repeater {
            model: form.shownReseeds
            Label {
                required property string modelData
                text: modelData
                color: Theme.text
                wrapMode: Text.WrapAnywhere
                Layout.fillWidth: true
            }
        }
    }

    Label {
        text: qsTr("More details")
        color: Theme.accent
        font.pixelSize: Theme.fontSmall
        font.underline: manualMa.containsMouse
        Layout.alignment: Qt.AlignHCenter
        MouseArea {
            id: manualMa
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: details.open()
        }
        wrapMode: Text.Wrap
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignHCenter
    }

    KeyboardDialog {
        id: details
        padding: 0
        property var before: null
        height: Math.min(implicitHeight, (parent ? parent.height : implicitHeight) - 2 * Theme.spacing)
        header: WindowHeader {
            title: qsTr("More details")
            showClose: false
        }
        footer: DialogButtons {
            acceptText: qsTr("Save")
            onAccepted: details.accept()
            onRejected: details.reject()
        }
        onAboutToShow: details.before = {facades: form.facadeList(), fingerprint: fpField.text, reseeds: form.reseedList()}
        onAccepted: form.fillFrom(form.facadeList(), fpField.text.trim(), form.reseedList())
        onRejected: form.fillFrom(details.before.facades, details.before.fingerprint, details.before.reseeds)
        contentItem: ScrollColumn {
            inset: Theme.contentInset
            spacing: 14

            Label {
                text: qsTr("Facade addresses, tried in order:")
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Repeater {
                model: facadeModel
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    TextField {
                        Layout.fillWidth: true
                        text: model.url
                        placeholderText: qsTr("<dest>.b32.i2p")
                        color: Theme.text
                        placeholderTextColor: Theme.textDim
                        selectByMouse: true
                        onTextChanged: facadeModel.setProperty(index, "url", text)
                    }
                    IconButton {
                        Accessible.name: qsTr("Remove")
                        iconName: "close"
                        visible: facadeModel.count > 1
                        onClicked: facadeModel.remove(index)
                    }
                }
            }
            MenuButton {
                Layout.fillWidth: true
                iconName: "plus"
                text: qsTr("Add a facade")
                onClicked: facadeModel.append({ url: "" })
            }

            Label {
                text: qsTr("Reseeds — fetched over the regular network to start the built-in I2P router:")
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Repeater {
                model: reseedModel
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    TextField {
                        Layout.fillWidth: true
                        text: model.url
                        placeholderText: "https://host/"
                        color: Theme.text
                        placeholderTextColor: Theme.textDim
                        selectByMouse: true
                        onTextChanged: reseedModel.setProperty(index, "url", text)
                    }
                    IconButton {
                        Accessible.name: qsTr("Remove")
                        iconName: "close"
                        visible: reseedModel.count > 1
                        onClicked: reseedModel.remove(index)
                    }
                }
            }
            MenuButton {
                Layout.fillWidth: true
                iconName: "plus"
                text: qsTr("Add a reseed")
                onClicked: reseedModel.append({ url: "" })
            }

            FormField { id: fpField; label: qsTr("Server fingerprint") }
        }
    }

    Button {
        id: actionButton
        visible: form.shownFingerprint.length > 0
        focusPolicy: Theme.pressFocus
        Layout.fillWidth: true
        text: (form.session && form.session.connecting) ? qsTr("Connecting...")
            : form.actionText
        hoverEnabled: true
        enabled: form.session && !form.session.connecting
            && form.facadeList().length > 0 && fpField.displayText.trim().length > 0
        onClicked: {
            if (form.session.connected && form.session.primaryDevice
                    && fpField.text.trim() !== form.session.serverFingerprint) {
                moveDialog.ask(fpField.text.trim())
                return
            }
            form.connect()
        }
        background: Rectangle { radius: 10; color: !parent.enabled ? Theme.surfaceAlt : (parent.hovered ? Theme.accentHover : Theme.accent) }
        contentItem: IconLabel {
            name: "server"
            color: actionButton.enabled ? Theme.accentText : Theme.textDim
        }
    }
}
