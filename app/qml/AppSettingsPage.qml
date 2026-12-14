// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

WindowPopup {
    id: root
    bottomMargin: typing ? App.keyboardInset : 0
    signal showRouterStatus()

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("Global settings")
            onCloseClicked: root.close()
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.bottomMargin: Theme.radius
            ColumnLayout {
                id: body
                Layout.fillWidth: true
                spacing: 14

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.margins: Theme.contentInset
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: qsTr("Theme")
                            color: Theme.text
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                        }
                        TabBar {
                            currentIndex: App.lightTheme ? 1 : 0
                            Layout.preferredWidth: implicitWidth
                            background: Rectangle {
                                radius: Theme.radius
                                color: Theme.surface
                                border.color: Theme.border
                            }
                            IconTab {
                                iconName: "moon"
                                text: qsTr("Dark")
                                onClicked: App.lightTheme = false
                            }
                            IconTab {
                                iconName: "sun"
                                text: qsTr("Light")
                                onClicked: App.lightTheme = true
                            }
                        }
                    }
                }
                Hairline { }

                ColumnLayout {
                    visible: !App.mobile
                    Layout.fillWidth: true
                    Layout.margins: Theme.contentInset
                    spacing: 10

                    RowLayout {
                        visible: !App.mobile
                        Layout.fillWidth: true
                        ColumnLayout {
                            Layout.fillWidth: true
                            Label { text: qsTr("Portable mode"); color: Theme.text }
                            Label {
                                text: qsTr("All account data and the router's state live next to the app. Switching moves them, closes every account and needs the app started again.")
                                color: Theme.textDim; font.pixelSize: Theme.fontSmall
                                wrapMode: Text.Wrap; Layout.fillWidth: true
                            }
                            Label {
                                text: qsTr("Now at: %1").arg(App.dataLocation)
                                color: Theme.textFaint; font.pixelSize: Theme.fontSmall
                                wrapMode: Text.Wrap; Layout.fillWidth: true
                            }
                        }
                        Toggle {
                            checked: App.portable
                            onToggled: {
                                portableConfirm.turningOn = checked
                                checked = App.portable
                                portableConfirm.open()
                            }
                        }
                    }
                }
                Hairline { visible: !App.mobile }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.margins: Theme.contentInset
                    spacing: 10

                    MenuButton {
                        visible: !App.linksHandled
                        primary: true
                        text: qsTr("Open links in the app")
                        Layout.fillWidth: true
                        onClicked: App.openLinkSettings()
                    }
                    Label {
                        visible: !App.linksHandled
                        text: qsTr("In the phone's settings, find the app's links section and check bazari.sh")
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: qsTr("Notifications")
                            color: Theme.text
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                        Toggle {
                            checked: App.notificationsEnabled
                            onToggled: App.notificationsEnabled = checked
                        }
                    }
                    RowLayout {
                        visible: App.mobile
                        Layout.fillWidth: true
                        ColumnLayout {
                            Layout.fillWidth: true
                            Label {
                                text: qsTr("System notifications")
                                color: Theme.text
                                wrapMode: Text.Wrap
                                Layout.fillWidth: true
                            }
                            Label {
                                text: qsTr("Incoming calls and messages use the system sound")
                                color: Theme.textDim; font.pixelSize: Theme.fontSmall
                                wrapMode: Text.Wrap; Layout.fillWidth: true
                            }
                        }
                        Toggle {
                            checked: App.systemNotifications
                            onToggled: App.systemNotifications = checked
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        ColumnLayout {
                            Layout.fillWidth: true
                            Label {
                                text: qsTr("Text in notifications")
                                color: Theme.text
                                wrapMode: Text.Wrap
                                Layout.fillWidth: true
                            }
                            Label {
                                text: qsTr("Pop-up notifications show the message text")
                                color: Theme.textDim; font.pixelSize: Theme.fontSmall
                                wrapMode: Text.Wrap; Layout.fillWidth: true
                            }
                        }
                        Toggle {
                            checked: App.notificationText
                            onToggled: App.notificationText = checked
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        ColumnLayout {
                            Layout.fillWidth: true
                            Label {
                                text: qsTr("Background tasks")
                                color: Theme.text
                                wrapMode: Text.Wrap
                                Layout.fillWidth: true
                            }
                            Label {
                                text: qsTr("A panel on the right edge lists the background operations and the stage each one has reached")
                                color: Theme.textDim; font.pixelSize: Theme.fontSmall
                                wrapMode: Text.Wrap; Layout.fillWidth: true
                            }
                        }
                        Toggle {
                            checked: App.backgroundTasksVisible
                            onToggled: App.backgroundTasksVisible = checked
                        }
                    }
                    RowLayout {
                        visible: App.mobile
                        Layout.fillWidth: true
                        Label {
                            text: qsTr("Allow screen capture")
                            color: Theme.text
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                        Toggle {
                            checked: App.screenCapture
                            onToggled: App.screenCapture = checked
                        }
                    }
                    MenuButton {
                        Layout.fillWidth: true
                        Layout.topMargin: 12
                        iconName: "lock"
                        text: qsTr("App lock")
                        onClicked: { root.close(); appLockPage.openFrom(root) }
                    }
                }
                Hairline { }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.margins: Theme.contentInset
                    spacing: 8

                    Label {
                        text: qsTr("How this application connects to I2P")
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                    Label {
                        text: qsTr("The I2P backend is chosen at startup: changing it takes a restart")
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }

                    TabBar {
                        id: transportTabs
                        Layout.fillWidth: true
                        currentIndex: I2p.transport === "gateway" ? 0
                            : I2p.transport === "sam" ? 2 : 1
                        background: Rectangle {
                            radius: Theme.radius
                            color: Theme.surface
                            border.color: Theme.border
                        }
                        ModeTab { text: qsTr("External gateway") }
                        ModeTab { text: qsTr("Embedded") }
                        ModeTab {
                            text: qsTr("SAM API")
                            onClicked: {
                                if (I2p.transport !== "sam") {
                                    samLimits.open()
                                }
                            }
                        }
                    }

                    StackLayout {
                        Layout.fillWidth: true
                        currentIndex: transportTabs.currentIndex

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            RowLayout {
                                Layout.fillWidth: true
                                Label { text: qsTr("Enabled"); color: Theme.text; Layout.fillWidth: true }
                                Toggle {
                                    checked: I2p.transport === "gateway"
                                    enabled: !I2p.gatewayChecking
                                    onToggled: {
                                        if (checked) {
                                            root.gatewayProblem = ""
                                            I2p.useGateway(true)
                                            checked = I2p.transport === "gateway"
                                        } else {
                                            checked = true
                                        }
                                    }
                                }
                            }
                            Label {
                                text: qsTr("The gateway takes connections over HTTP; with TLS, this application looks like ordinary web traffic. It removes the need for a local I2P router. The gateway sees the I2P addresses you reach, so it has to be one you trust. End-to-end protection of your data is unaffected.")
                                color: Theme.textDim; font.pixelSize: Theme.fontSmall
                                wrapMode: Text.Wrap; Layout.fillWidth: true
                            }
                            RowLayout {
                                visible: !root.gatewayInput
                                Layout.fillWidth: true
                                Label {
                                    text: I2p.gatewayOrigin
                                    color: Theme.text
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                                IconButton {
                                    iconName: "edit"
                                    Accessible.name: qsTr("Edit")
                                    onClicked: {
                                        gatewayField.text = I2p.gatewayAddress
                                        root.editingGateway = true
                                    }
                                }
                            }
                            FormField {
                                id: gatewayField
                                visible: root.gatewayInput
                                Layout.fillWidth: true
                                placeholder: "https://bazari.sh/#gateway?..."
                                text: I2p.gatewayAddress
                            }
                            Label {
                                visible: root.gatewayProblem.length > 0
                                text: root.gatewayProblem
                                color: Theme.danger
                                font.pixelSize: Theme.fontSmall
                                wrapMode: Text.Wrap; Layout.fillWidth: true
                            }
                            RowLayout {
                                Layout.alignment: Qt.AlignRight
                                spacing: 8
                                MenuButton {
                                    visible: root.gatewayInput
                                    iconName: "qr"
                                    leftPadding: 0
                                    rightPadding: 0
                                    Layout.preferredWidth: height
                                    onClicked: gatewayScan.open()
                                }
                                MenuButton {
                                    visible: !root.gatewayInput
                                    iconName: "link"
                                    text: qsTr("Share")
                                    onClicked: gatewayShare.open()
                                }
                                MenuButton {
                                    visible: root.editingGateway
                                    iconName: "close"
                                    text: qsTr("Cancel")
                                    enabled: !I2p.gatewayChecking
                                    onClicked: {
                                        root.gatewayProblem = ""
                                        root.editingGateway = false
                                    }
                                }
                                MenuButton {
                                    visible: root.gatewayInput
                                    iconName: "check"
                                    text: I2p.gatewayChecking ? qsTr("Checking...") : qsTr("Save")
                                    enabled: !I2p.gatewayChecking
                                        && gatewayField.displayText.trim().length > 0
                                        && gatewayField.displayText.trim() !== I2p.gatewayAddress
                                    onClicked: {
                                        root.gatewayProblem = ""
                                        I2p.checkAndSaveGateway(gatewayField.text)
                                    }
                                }
                            }
                            QrScanSheet {
                                id: gatewayScan
                                onDecoded: function(text) {
                                    gatewayField.text = text
                                    root.editingGateway = true
                                }
                            }
                            ShareLinkSheet {
                                id: gatewayShare
                                title: qsTr("Share gateway")
                                note: qsTr("The link connects another device to this gateway")
                                link: I2p.gatewayAddress
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            RowLayout {
                                Layout.fillWidth: true
                                Label { text: qsTr("Enabled"); color: Theme.text; Layout.fillWidth: true }
                                Toggle {
                                    checked: I2p.transport === "embedded"
                                    onToggled: {
                                        if (checked) {
                                            I2p.useEmbedded()
                                        } else {
                                            checked = true
                                        }
                                    }
                                }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Label { text: qsTr("Version"); color: Theme.textDim; font.pixelSize: Theme.fontSmall; Layout.fillWidth: true }
                                Label { text: App.i2pdVersion; color: Theme.text; font.pixelSize: Theme.fontSmall }
                            }

                            Label {
                                Layout.topMargin: 8
                                text: qsTr("Proxy")
                                color: Theme.textDim
                                font.pixelSize: Theme.fontSmall
                            }
                            Label {
                                text: qsTr("A SOCKS5 proxy the router reaches the I2P network "
                                    + "through. Leave empty to connect straight out.")
                                color: Theme.textFaint; font.pixelSize: Theme.fontSmall
                                wrapMode: Text.Wrap; Layout.fillWidth: true
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                FormField {
                                    id: proxyHostField
                                    Layout.fillWidth: true
                                    placeholder: qsTr("Host or address")
                                    text: I2p.proxyHost
                                }
                                FormField {
                                    id: proxyPortField
                                    Layout.preferredWidth: 90
                                    placeholder: qsTr("Port")
                                    text: I2p.proxyPort > 0 ? String(I2p.proxyPort) : ""
                                    inputField.validator: IntValidator { bottom: 1; top: 65535 }
                                }
                            }
                            Label {
                                visible: root.proxyProblem.length > 0
                                text: root.proxyProblem
                                color: Theme.danger
                                font.pixelSize: Theme.fontSmall
                                wrapMode: Text.Wrap; Layout.fillWidth: true
                            }
                            MenuButton {
                                iconName: "check"
                                text: I2p.proxyChecking ? qsTr("Checking...") : qsTr("Save")
                                Layout.alignment: Qt.AlignRight
                                enabled: !I2p.proxyChecking
                                    && (proxyHostField.displayText.trim() !== I2p.proxyHost
                                        || parseInt(proxyPortField.displayText || "0") !== I2p.proxyPort)
                                onClicked: {
                                    root.proxyProblem = ""
                                    I2p.checkAndSaveProxy(proxyHostField.text,
                                        parseInt(proxyPortField.text || "0"))
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            RowLayout {
                                Layout.fillWidth: true
                                Label { text: qsTr("Enabled"); color: Theme.text; Layout.fillWidth: true }
                                Toggle {
                                    checked: I2p.transport === "sam"
                                    enabled: !I2p.samChecking
                                    onToggled: {
                                        if (checked) {
                                            I2p.useSam(true)
                                            checked = I2p.transport === "sam"
                                        } else {
                                            checked = true
                                        }
                                    }
                                }
                            }
                            Label {
                                text: qsTr("Use an external I2P router")
                                color: Theme.textDim; font.pixelSize: Theme.fontSmall
                                wrapMode: Text.Wrap; Layout.fillWidth: true
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                FormField {
                                    id: samHostField
                                    Layout.fillWidth: true
                                    placeholder: qsTr("Host or address")
                                    text: I2p.samHost
                                }
                                FormField {
                                    id: samPortField
                                    Layout.preferredWidth: 90
                                    placeholder: qsTr("Port")
                                    text: String(I2p.samPort)
                                    inputField.validator: IntValidator { bottom: 1; top: 65535 }
                                }
                            }
                            Label {
                                visible: root.samNote.length > 0
                                text: root.samNote
                                color: root.samAnswered ? Theme.success : Theme.danger
                                font.pixelSize: Theme.fontSmall
                                wrapMode: Text.Wrap; Layout.fillWidth: true
                            }
                            MenuButton {
                                iconName: "check"
                                text: I2p.samChecking ? qsTr("Checking...") : qsTr("Save")
                                Layout.alignment: Qt.AlignRight
                                enabled: !I2p.samChecking
                                    && samHostField.displayText.trim().length > 0
                                    && (samHostField.displayText.trim() !== I2p.samHost
                                        || parseInt(samPortField.displayText || "0") !== I2p.samPort)
                                onClicked: {
                                    root.samNote = ""
                                    I2p.checkAndSaveSam(samHostField.text,
                                        parseInt(samPortField.text || "0"))
                                }
                            }
                        }
                    }

                    MenuButton {
                        visible: transportTabs.currentIndex === 0
                        Layout.fillWidth: true
                        Layout.topMargin: 8
                        iconName: "server"
                        text: App.ownGateways.length === 0 ? qsTr("Add your own server") : qsTr("Gateway server")
                        enabled: App.session !== null
                        onClicked: root.openOwnGateway()
                    }

                    MenuButton {
                        Layout.fillWidth: true
                        Layout.topMargin: transportTabs.currentIndex === 0 ? 0 : 8
                        iconName: "info"
                        text: qsTr("I2P status")
                        onClicked: { root.close(); root.showRouterStatus() }
                    }
                }

                Hairline { }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.margins: Theme.contentInset
                    spacing: 8

                    Label {
                        text: qsTr("Stories")
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                        Layout.fillWidth: true
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        ColumnLayout {
                            Layout.fillWidth: true
                            Label {
                                text: qsTr("Download in the background")
                                color: Theme.text
                                wrapMode: Text.Wrap
                                Layout.fillWidth: true
                            }
                            Label {
                                text: qsTr("Stories download on their own and appear once whole")
                                color: Theme.textDim; font.pixelSize: Theme.fontSmall
                                wrapMode: Text.Wrap; Layout.fillWidth: true
                            }
                        }
                        Toggle {
                            checked: App.storiesInBackground
                            onToggled: App.storiesInBackground = checked
                        }
                    }
                    RowLayout {
                        visible: App.mobile
                        Layout.fillWidth: true
                        Label {
                            text: qsTr("Download only over Wi-Fi")
                            color: Theme.text
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                        Toggle {
                            enabled: App.storiesInBackground
                            checked: App.storiesWifiOnly
                            onToggled: App.storiesWifiOnly = checked
                        }
                    }
                }

                Hairline { }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.margins: Theme.contentInset
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: qsTr("Interface language")
                            color: Theme.text
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                        }
                        Dropdown {
                            id: languageBox
                            model: Tr.languages
                            textRole: "name"
                            valueRole: "code"
                            Layout.preferredWidth: implicitWidth
                            Component.onCompleted: currentIndex = indexOfValue(Tr.language)
                            onActivated: Tr.language = currentValue
                            Connections {
                                target: Tr
                                function onLanguageChanged() {
                                    languageBox.currentIndex = languageBox.indexOfValue(Tr.language)
                                }
                            }
                        }
                    }
                    Label {
                        text: qsTr("Version %1").arg(App.appVersion)
                        color: Theme.textFaint
                        font.pixelSize: Theme.fontSmall
                    }
                    Label {
                        text: qsTr("Licenses")
                        color: Theme.green
                        font.pixelSize: Theme.fontSmall
                        font.underline: licensesHover.hovered
                        TapHandler { onTapped: { root.close(); licensesPage.openFrom(root) } }
                        HoverHandler { id: licensesHover; cursorShape: Qt.PointingHandCursor }
                    }
                }
            }
        }
    }

    property string gatewayProblem: ""
    property bool editingGateway: false
    function openGateway(entry) {
        gatewayWindow.session = App.accountSession(entry.accountId)
        gatewayWindow.host = entry.host
        gatewayWindow.name = entry.name
        root.close()
        gatewayWindow.openFrom(root)
    }
    function openOwnGateway() {
        const owned = App.ownGateways
        if (owned.length === 0) {
            root.close()
            gatewayConnect.openLink("", root)
        } else if (owned.length === 1) {
            root.openGateway(owned[0])
        } else {
            root.close()
            gatewayPick.openFrom(root)
        }
    }
    function openGatewayAdmin(link) {
        gatewayConnect.openLink(link, null)
    }
    GatewayConnectWindow {
        id: gatewayConnect
        session: App.session
        onConnected: function(host, name) {
            root.openGateway({accountId: App.session.accountId, host: host, name: name})
        }
    }
    GatewayWindow {
        id: gatewayWindow
    }
    WindowPopup {
        id: gatewayPick
        hugsContent: true
        margins: Theme.spacing
        contentItem: ColumnLayout {
            spacing: 0
            WindowHeader {
                title: qsTr("Gateway server")
                showBack: gatewayPick.returnTo !== null
                onBackClicked: gatewayPick.goBack()
                onCloseClicked: gatewayPick.close()
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.margins: Theme.contentInset
                spacing: 6
                Repeater {
                    model: App.ownGateways
                    delegate: MenuButton {
                        required property var modelData
                        Layout.fillWidth: true
                        text: modelData.name + " - " + modelData.accountName
                        onClicked: {
                            gatewayPick.close()
                            gatewayWindow.session = App.accountSession(modelData.accountId)
                            gatewayWindow.host = modelData.host
                            gatewayWindow.name = modelData.name
                            gatewayWindow.openFrom(gatewayPick)
                        }
                    }
                }
                MenuButton {
                    Layout.fillWidth: true
                    iconName: "plus"
                    text: qsTr("Add your own server")
                    onClicked: {
                        gatewayPick.close()
                        gatewayConnect.openLink("", gatewayPick)
                    }
                }
            }
        }
    }
    function offerGateway(link) {
        open()
        transportTabs.currentIndex = 0
        gatewayProblem = ""
        editingGateway = true
        gatewayField.text = link
    }
    onClosed: root.editingGateway = false
    readonly property bool gatewayInput: I2p.gatewayAddress.length === 0 || root.editingGateway
    property string proxyProblem: ""
    property string samNote: ""
    property bool samAnswered: false
    Connections {
        target: I2p
        function onGatewayRefused(reason) { root.gatewayProblem = reason }
        function onGatewaySaved() {
            root.gatewayProblem = ""
            root.editingGateway = false
        }
        function onProxyRefused(reason) { root.proxyProblem = reason }
        function onSamRefused(reason) {
            root.samAnswered = false
            root.samNote = reason
        }
        function onSamSaved() {
            root.samAnswered = true
            root.samNote = qsTr("The router answered")
        }
    }

    Dialog {
        id: samLimits
        objectName: "samLimits"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        width: Math.min(Theme.dialogWidth, parent ? parent.width - Theme.windowSideRoom : Theme.dialogWidth)
        background: DialogFrame { }
        header: WindowHeader {
            title: qsTr("SAM API limits")
            showClose: false
        }
        footer: DialogButtons {
            acceptText: qsTr("Got it")
            showReject: false
            onAccepted: samLimits.close()
        }
        contentItem: Label {
            wrapMode: Text.Wrap
            color: Theme.textDim
            padding: 14
            text: qsTr("Over SAM:") + "\n- "
                + qsTr("files and videos over %1 KiB and folders are neither sent nor received").arg(App.maxMediaKiB)
                + "\n- " + qsTr("video stories are neither published nor shown")
                + "\n- " + qsTr("torrents and the seeder do not run")
                + "\n- " + qsTr("the proxy and the private reseed belong to the router")
                + "\n- " + qsTr("the router window shows no network counters")
        }
    }

    Dialog {
        id: portableConfirm
        property bool turningOn: false
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        width: Math.min(Theme.dialogWidth, parent ? parent.width - Theme.windowSideRoom : Theme.dialogWidth)
        background: DialogFrame { }
        header: WindowHeader {
            title: portableConfirm.turningOn ? qsTr("Move data beside the app?") : qsTr("Move data back?")
            showClose: false
        }
        footer: DialogButtons {
            acceptText: qsTr("Move")
            onAccepted: portableConfirm.accept()
            onRejected: portableConfirm.reject()
        }
        onAccepted: App.setPortable(portableConfirm.turningOn)
        contentItem: Label {
            wrapMode: Text.Wrap
            color: Theme.textDim
            padding: 14
            text: qsTr("Every account closes, the data is moved, and Bazarish has to be started again")
        }
    }
}
