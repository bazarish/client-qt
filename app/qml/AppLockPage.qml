// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtMultimedia
import Bazarish

WindowPopup {
    id: root
    property bool turningOn: false
    property bool fingerprintReady: false

    onAboutToShow: root.fingerprintReady = App.mobile && App.fingerprintReady()

    function turn(on) {
        root.turningOn = on
        App.confirmOwner()
    }
    function askCamera() {
        if (App.cameraAllowed()) {
            App.setUiLockPhoto(true)
            return
        }
        App.askForCamera()
    }
    Connections {
        target: App
        function onOwnerConfirmed(ok, problem) {
            if (!root.opened) {
                return
            }
            if (!ok) {
                if (problem.length > 0) {
                    window.showToast(problem)
                }
                return
            }
            if (root.turningOn) {
                pinSet.open()
            } else {
                App.disableUiLock()
            }
        }
    }
    Connections {
        target: App
        function onCameraAnswered(granted) {
            if (!root.opened) {
                return
            }
            App.setUiLockPhoto(granted)
            if (!granted) {
                window.showToast(qsTr("No access to the camera"))
            }
        }
        function onInFrontChanged() {
            if (App.inFront && App.uiLockPhoto && !App.cameraAllowed()) {
                App.setUiLockPhoto(false)
            }
        }
    }
    MediaDevices { id: devices }
    PinSetDialog {
        id: pinSet
        onChosen: (pin) => {
            App.enableUiLock(pin)
            if (App.uiLockPhoto) {
                root.askCamera()
            }
        }
    }

    contentItem: ColumnLayout {
        spacing: 0

        WindowHeader {
            title: qsTr("App lock")
            showBack: root.returnTo !== null
            onBackClicked: root.goBack()
            onCloseClicked: root.close()
        }

        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.bottomMargin: Theme.radius
            ColumnLayout {
                Layout.fillWidth: true
                Layout.margins: Theme.contentInset
                spacing: 14

                Label {
                    text: qsTr("The interface lock is an extra privacy option for cases when your device may fall into unwanted hands in everyday situations. It protects against being seen and does not replace the encryption of the account database on disk.")
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        text: qsTr("Enabled")
                        color: Theme.text
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                    Toggle {
                        checked: App.uiLockEnabled
                        onToggled: {
                            checked = Qt.binding(() => App.uiLockEnabled)
                            root.turn(!App.uiLockEnabled)
                        }
                    }
                }
                RowLayout {
                    visible: App.uiLockEnabled && App.mobile
                    Layout.fillWidth: true
                    Label {
                        text: qsTr("Unlock by fingerprint")
                        color: root.fingerprintReady ? Theme.text : Theme.textDim
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                    Toggle {
                        enabled: root.fingerprintReady
                        checked: App.uiLockFingerprint && root.fingerprintReady
                        onToggled: App.setUiLockFingerprint(checked)
                    }
                }
                RowLayout {
                    visible: App.uiLockEnabled && (App.mobile || devices.videoInputs.length > 0)
                    Layout.fillWidth: true
                    ColumnLayout {
                        Layout.fillWidth: true
                        Label {
                            text: qsTr("Take a photo")
                            color: Theme.text
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                        Label {
                            text: App.mobile
                                ? qsTr("After the third attempt with a wrong PIN, take a photo with the front camera")
                                : qsTr("After the third attempt with a wrong PIN, take a photo with the webcam")
                            color: Theme.textDim; font.pixelSize: Theme.fontSmall
                            wrapMode: Text.Wrap; Layout.fillWidth: true
                        }
                    }
                    Toggle {
                        checked: App.uiLockPhoto
                        onToggled: {
                            checked = Qt.binding(() => App.uiLockPhoto)
                            if (App.uiLockPhoto) {
                                App.setUiLockPhoto(false)
                            } else {
                                root.askCamera()
                            }
                        }
                    }
                }
                RowLayout {
                    visible: App.uiLockEnabled
                    Layout.fillWidth: true
                    ColumnLayout {
                        Layout.fillWidth: true
                        Label {
                            text: qsTr("Automatic lock")
                            color: Theme.text
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                        Label {
                            text: qsTr("Lock the app after its window stays inactive for the set time")
                            color: Theme.textDim; font.pixelSize: Theme.fontSmall
                            wrapMode: Text.Wrap; Layout.fillWidth: true
                        }
                    }
                    Dropdown {
                        id: autoLockBox
                        model: App.uiAutoLockChoices.map(seconds => ({
                            seconds: seconds,
                            label: Tr.language.length >= 0 ? App.autoLockLabel(seconds) : ""
                        }))
                        textRole: "label"
                        valueRole: "seconds"
                        Layout.preferredWidth: implicitWidth
                        Layout.alignment: Qt.AlignTop
                        function follow() { currentIndex = indexOfValue(App.uiAutoLockSeconds) }
                        onModelChanged: follow()
                        Component.onCompleted: follow()
                        onActivated: App.setUiAutoLock(currentValue)
                        Connections {
                            target: App
                            function onUiLockChanged() { autoLockBox.follow() }
                        }
                    }
                }
                RowLayout {
                    visible: App.uiLockEnabled
                    Layout.fillWidth: true
                    ColumnLayout {
                        Layout.fillWidth: true
                        Label {
                            text: qsTr("Hide all notification text")
                            color: Theme.text
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                        Label {
                            text: qsTr("While the app is locked, a notification pops up with no text or name")
                            color: Theme.textDim; font.pixelSize: Theme.fontSmall
                            wrapMode: Text.Wrap; Layout.fillWidth: true
                        }
                    }
                    Toggle {
                        checked: App.uiLockHidesAll
                        onToggled: App.setUiLockHidesAll(checked)
                    }
                }
            }
        }
    }
}
