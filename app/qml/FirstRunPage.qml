// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

Item {
    id: root
    objectName: "firstRun"

    signal finished()

    readonly property int kColumnWidth: 420
    readonly property int kStepLanguage: 0
    readonly property int kStepManifesto: 1
    readonly property int kStepGateway: 2
    property int step: root.kStepLanguage
    readonly property bool busy: I2p.gatewayChecking
    property string problem: ""

    function offerGateway(link) {
        root.problem = ""
        addressField.text = link
    }
    function saveGateway() {
        root.problem = ""
        I2p.checkAndSaveGateway(addressField.text)
    }

    Connections {
        target: I2p
        enabled: root.step === root.kStepGateway
        function onGatewaySaved() {
            I2p.useGateway(true)
            root.finished()
        }
        function onGatewayRefused(reason) {
            root.problem = reason
        }
    }

    component PageButton: Button {
        id: button
        property bool primary: false
        focusPolicy: Theme.pressFocus
        hoverEnabled: true
        background: Rectangle {
            radius: 10
            color: !button.primary ? Theme.surface
                : !button.enabled ? Theme.surfaceAlt
                : button.hovered ? Theme.accentHover : Theme.accent
            border.color: button.primary ? "transparent" : Theme.border
        }
        contentItem: Label {
            text: button.text
            color: !button.primary ? Theme.accent : button.enabled ? Theme.accentText : Theme.textDim
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.weight: Font.Medium
        }
    }

    ScrollColumn {
        visible: root.step === root.kStepLanguage
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: languageBar.top
        centered: true
        columnWidth: Math.min(availableWidth - 2 * Theme.spacing, root.kColumnWidth)
        spacing: 24

        Label {
            text: qsTr("Welcome to Bazarish")
            color: Theme.green
            font.pixelSize: 24
            font.weight: Font.DemiBold
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            Layout.fillWidth: true
        }
        Dropdown {
            model: Tr.languages
            textRole: "name"
            valueRole: "code"
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: implicitWidth
            Component.onCompleted: currentIndex = indexOfValue(Tr.language)
            onActivated: Tr.language = currentValue
        }
    }
    RowLayout {
        id: languageBar
        visible: root.step === root.kStepLanguage
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottomMargin: Theme.spacing
        width: Math.min(parent.width - 2 * Theme.spacing, root.kColumnWidth)
        PageButton {
            primary: true
            text: qsTr("Next")
            Layout.fillWidth: true
            onClicked: root.step = root.kStepManifesto
        }
    }

    ScrollColumn {
        visible: root.step === root.kStepManifesto
        anchors.fill: parent
        inset: Theme.spacing
        columnWidth: Math.min(availableWidth - 2 * Theme.spacing, root.kColumnWidth)
        spacing: 16

        Label {
            text: qsTr("Manifesto")
            color: Theme.green
            font.pixelSize: 24
            font.weight: Font.DemiBold
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            Layout.fillWidth: true
        }
        Repeater {
            model: [
                qsTr("Freedom of communication is the foundation of a free society. Bazarish is built as a "
                    + "messenger in which this freedom is ensured by the design of the network, not by "
                    + "promises in the terms of service. The project opposes censorship and bans imposed under "
                    + "the pretext of protection."),
                qsTr("Hidden networks are often called the darknet and seen as a place for criminals. But a "
                    + "hidden network only transmits data in a particular way, whose purpose is to conceal the "
                    + "identities of the people communicating. This says nothing about a person's intentions. "
                    + "Wanting to keep your privacy online is as natural as wanting to close a door. If "
                    + "anonymity is treated as a crime, everyone becomes a suspect."),
                qsTr("On the ordinary internet, a connection leaves a trace: the IP addresses of both sides, "
                    + "the time and the amount of data. On their own, these are trifles. Together they show "
                    + "who a person talks to, how their day goes, what interests them and what they think. "
                    + "End-to-end encryption does not hide this trace. Network-level anonymity does. That is "
                    + "why it is as much a part of online hygiene as a password on your device."),
                qsTr("Mass surveillance used to be limited by the fact that people could not sort through all "
                    + "the collected data by hand. Artificial intelligence does it quickly and cheaply. It "
                    + "finds connections between people and predicts their behavior. Censorship is also "
                    + "becoming ever more automated and effective. Uncontrolled surveillance no longer looks "
                    + "like an exaggeration. Protection from it must come from the basic design of the "
                    + "network, not from trust in the developer."),
                qsTr("Bazarish has no weak points through which users can be controlled. An account is a key "
                    + "on the device, with no phone number or email. Messages are protected by end-to-end "
                    + "encryption. Servers cannot build a global social graph. Aliases (the only paid feature) "
                    + "rule out censorship at the level of the consensus protocol and are paid for anonymously "
                    + "in Monero. This is deliberate - a tool that can be controlled will sooner or later be "
                    + "used against its users."),
                qsTr("The platform does not decide who talks to whom. Using Bazarish is a personal decision "
                    + "for everyone. Complying with the laws of one's own country is the user's "
                    + "responsibility.")
            ]
            delegate: Label {
                required property string modelData
                text: modelData
                color: Theme.text
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
        }
        Label {
            text: qsTr("Version of 22 December 2026")
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.spacing
            spacing: Theme.spacing
            PageButton {
                text: qsTr("Exit")
                Layout.fillWidth: true
                Layout.horizontalStretchFactor: 1
                Layout.preferredWidth: 1
                onClicked: App.prepareForExit()
            }
            PageButton {
                primary: true
                text: qsTr("I agree")
                Layout.fillWidth: true
                Layout.horizontalStretchFactor: 1
                Layout.preferredWidth: 1
                onClicked: root.step = root.kStepGateway
            }
        }
    }

    ScrollColumn {
        visible: root.step === root.kStepGateway
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: gatewayBar.top
        centered: true
        columnWidth: Math.min(availableWidth - 2 * Theme.spacing, root.kColumnWidth)
        spacing: 16

        Label {
            text: qsTr("Use an external gateway?")
            color: Theme.green
            font.pixelSize: 24
            font.weight: Font.DemiBold
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            Layout.fillWidth: true
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: Theme.text
            text: qsTr("A gateway lowers the load on the processor and the battery. Enter a trusted gateway's link, or skip this step to use the built-in I2P router.")
        }
        RowLayout {
            Layout.fillWidth: true
            FormField {
                id: addressField
                objectName: "gatewayAddress"
                Layout.fillWidth: true
                enabled: !root.busy
                label: qsTr("Address")
                placeholder: "https://bazari.sh/#gateway?..."
                inputField.onAccepted:
                    if (!root.busy && addressField.text.trim().length > 0) {
                        root.saveGateway()
                    }
            }
            QrScanButton {
                enabled: !root.busy
                Layout.alignment: Qt.AlignBottom
                onDecoded: function(text) { addressField.text = text }
            }
        }
        Label {
            visible: root.problem.length > 0
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: root.problem
            color: Theme.danger
            font.weight: Font.Medium
        }
    }
    RowLayout {
        id: gatewayBar
        visible: root.step === root.kStepGateway
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottomMargin: Theme.spacing
        width: Math.min(parent.width - 2 * Theme.spacing, root.kColumnWidth)
        spacing: Theme.spacing
        PageButton {
            text: qsTr("Skip")
            enabled: !root.busy
            Layout.fillWidth: true
            Layout.horizontalStretchFactor: 1
            Layout.preferredWidth: 1
            onClicked: {
                I2p.skipGateway()
                root.finished()
            }
        }
        PageButton {
            primary: true
            text: root.busy ? qsTr("Checking...") : qsTr("OK")
            enabled: !root.busy && addressField.displayText.trim().length > 0
            Layout.fillWidth: true
            Layout.horizontalStretchFactor: 1
            Layout.preferredWidth: 1
            onClicked: root.saveGateway()
        }
    }
}
