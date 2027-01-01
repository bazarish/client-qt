// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import Bazarish

Popup {
    id: root
    property url source
    property string e2eId
    property string name
    property bool saved: false
    onE2eIdChanged: root.saved = false
    property var session: null

    readonly property real kMaxZoom: 4
    readonly property real kTapZoom: 2.5
    readonly property real kWheelStep: 1.25
    // One wheel notch in angleDelta, in eighths of a degree.
    readonly property int kWheelNotch: 120
    readonly property int kMaxDecodeEdge: 2048
    readonly property int kTurnPull: 80
    readonly property int kSettleMs: 180
    readonly property int kSlideMs: 220
    readonly property int kSlideGap: 24
    readonly property real kEdgeResistance: 0.35
    readonly property int kDismissLift: 60
    readonly property int kDismissMs: 110
    readonly property int kButtonSize: 44
    readonly property int kButtonMargin: 12
    property real pull: 0
    property real lift: 0
    property var before: ({found: false})
    property var after: ({found: false})
    property string beforeSource: ""
    property string afterSource: ""

    function pictureUrl(e2eId) {
        return root.session ? "image://picture/" + root.session.accountId + "/" + e2eId : ""
    }
    function show(url, e2eId, name) {
        root.source = url
        root.e2eId = e2eId
        root.name = name
        root.before = root.session ? root.session.pictureBeside(e2eId, -1) : {found: false}
        root.after = root.session ? root.session.pictureBeside(e2eId, 1) : {found: false}
        root.beforeSource = root.before.found ? root.pictureUrl(root.before.e2eId) : ""
        root.afterSource = root.after.found ? root.pictureUrl(root.after.e2eId) : ""
        root.pull = 0
        root.lift = 0
        zoomChange.stop()
        view.fit()
        root.open()
    }
    component PageButton: PhotoButton {
        property int step: 0
        visible: !App.mobile && (step > 0 ? root.after : root.before).found
        anchors.verticalCenter: parent.verticalCenter
        width: root.kButtonSize
        height: root.kButtonSize
        focusPolicy: Qt.NoFocus
        iconName: step > 0 ? "forward" : "back"
        onClicked: root.turn(step)
    }

    readonly property int lead: root.mirrored ? -1 : 1

    function turn(step) {
        if (slide.running || !(step > 0 ? root.after : root.before).found) {
            return false
        }
        settle.stop()
        slide.step = step
        slide.to = -root.lead * step * (view.width + root.kSlideGap)
        slide.start()
        return true
    }

    parent: Overlay.overlay
    modal: true
    focus: true
    dim: true
    padding: 0
    x: 0
    y: 0
    width: parent ? parent.width : 0
    height: parent ? parent.height : 0
    closePolicy: Popup.CloseOnEscape

    background: Rectangle {
        color: Qt.rgba(0, 0, 0, 0.92)
        opacity: 1 - Math.min(1, -root.lift / Math.max(1, root.height))
    }

    FileDialog {
        id: saveDialog
        fileMode: FileDialog.SaveFile
        onAccepted: root.session.savePictureAs(root.e2eId, selectedFile)
    }

    contentItem: Item {
        focus: true
        Keys.onLeftPressed: root.turn(-root.lead)
        Keys.onRightPressed: root.turn(root.lead)

        // Takes every press the picture leaves, so none reaches the chat behind.
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
            hoverEnabled: true
            onWheel: function(wheel) { wheel.accepted = true }
        }

        Flickable {
            id: view
            objectName: "pictureView"
            anchors.fill: parent
            anchors.margins: 16
            contentWidth: width
            contentHeight: height
            readonly property bool zoomed: contentWidth > width + 1
            interactive: zoomed
            boundsBehavior: Flickable.StopAtBounds
            function fit() {
                contentWidth = width
                contentHeight = height
                contentX = 0
                contentY = 0
            }
            onWidthChanged: fit()
            onHeightChanged: fit()
            // at is a point of the content: it stays under the finger.
            function toggleZoom(at) {
                zoomChange.stop()
                zoomChange.spotX = at.x - contentX
                zoomChange.spotY = at.y - contentY
                zoomChange.shareX = at.x / contentWidth
                zoomChange.shareY = at.y / contentHeight
                zoomChange.from = contentWidth / width
                zoomChange.to = zoomed ? 1 : root.kTapZoom
                zoomChange.start()
            }
            property real tapZoom: 1
            onTapZoomChanged: {
                if (!zoomChange.running) {
                    return
                }
                contentWidth = width * tapZoom
                contentHeight = height * tapZoom
                contentX = Math.max(0, Math.min(contentWidth - width, zoomChange.shareX * contentWidth - zoomChange.spotX))
                contentY = Math.max(0, Math.min(contentHeight - height, zoomChange.shareY * contentHeight - zoomChange.spotY))
            }
            NumberAnimation {
                id: zoomChange
                property real spotX: 0
                property real spotY: 0
                property real shareX: 0
                property real shareY: 0
                target: view
                property: "tapZoom"
                duration: root.kSettleMs
                easing.type: Easing.OutCubic
                onFinished: {
                    if (to === 1) {
                        view.fit()
                    }
                }
            }
            function zoomTo(zoom, at) {
                const bounded = Math.max(1, Math.min(root.kMaxZoom, zoom))
                resizeContent(width * bounded, height * bounded, at)
                returnToBounds()
            }

            Image {
                id: picture
                width: view.contentWidth
                height: view.contentHeight
                transform: Translate { x: root.pull; y: root.lift }
                source: root.source
                fillMode: Image.PreserveAspectFit
                horizontalAlignment: Image.AlignHCenter
                verticalAlignment: Image.AlignVCenter
                asynchronous: true
                sourceSize.width: root.kMaxDecodeEdge
                sourceSize.height: root.kMaxDecodeEdge

                // The press stops here, before anything behind could see it; the gestures ride on it.
                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    onClicked: function(mouse) {
                        if (mouse.button === Qt.RightButton) {
                            pictureMenu.popup()
                        }
                    }
                    onDoubleClicked: function(mouse) {
                        if (mouse.button === Qt.LeftButton) {
                            view.toggleZoom(Qt.point(mouse.x, mouse.y))
                        }
                    }
                    onPressAndHold: pictureMenu.popup()
                    onWheel: function(wheel) {
                        const notches = wheel.angleDelta.y / root.kWheelNotch
                        view.zoomTo(view.contentWidth / view.width * Math.pow(root.kWheelStep, notches),
                            Qt.point(wheel.x, wheel.y))
                    }

                    PinchHandler {
                        target: null
                        rotationAxis.enabled: false
                        property real fromZoom: 1
                        onActiveChanged: {
                            if (active) {
                                fromZoom = view.contentWidth / view.width
                            } else {
                                view.returnToBounds()
                            }
                        }
                        onActiveScaleChanged: {
                            const zoom = Math.max(1, Math.min(root.kMaxZoom, fromZoom * activeScale))
                            view.resizeContent(view.width * zoom, view.height * zoom, centroid.position)
                        }
                    }
                    DragHandler {
                        target: null
                        enabled: !view.zoomed && !slide.running && !dismiss.running
                        xAxis.enabled: false
                        onActiveTranslationChanged: {
                            const dy = activeTranslation.y
                            root.lift = dy < 0 ? dy : dy * root.kEdgeResistance
                        }
                        onActiveChanged: {
                            if (active) {
                                drop.stop()
                            } else if (root.lift <= -root.kDismissLift) {
                                dismiss.start()
                            } else {
                                drop.start()
                            }
                        }
                    }
                    DragHandler {
                        target: null
                        enabled: !view.zoomed && !slide.running
                        yAxis.enabled: false
                        onActiveTranslationChanged: {
                            const dx = activeTranslation.x
                            const open = dx * root.lead < 0 ? root.after.found : root.before.found
                            root.pull = open ? dx : dx * root.kEdgeResistance
                        }
                        onActiveChanged: {
                            if (active) {
                                settle.stop()
                                return
                            }
                            const step = Math.abs(root.pull) < root.kTurnPull ? 0
                                : (root.pull * root.lead < 0 ? 1 : -1)
                            if (step === 0 || !root.turn(step)) {
                                settle.start()
                            }
                        }
                    }
                }
            }
        }
        Image {
            x: view.x + root.pull - root.lead * (view.width + root.kSlideGap)
            y: view.y
            width: view.width
            height: view.height
            visible: root.pull * root.lead > 0
            source: root.beforeSource
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            sourceSize.width: root.kMaxDecodeEdge
            sourceSize.height: root.kMaxDecodeEdge
        }
        Image {
            x: view.x + root.pull + root.lead * (view.width + root.kSlideGap)
            y: view.y
            width: view.width
            height: view.height
            visible: root.pull * root.lead < 0
            source: root.afterSource
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            sourceSize.width: root.kMaxDecodeEdge
            sourceSize.height: root.kMaxDecodeEdge
        }

        PageButton {
            objectName: "previousPicture"
            step: -1
            anchors.left: parent.left
            anchors.leftMargin: root.kButtonMargin
            Accessible.name: qsTr("Previous picture")
        }
        PageButton {
            objectName: "nextPicture"
            step: 1
            anchors.right: parent.right
            anchors.rightMargin: root.kButtonMargin
            Accessible.name: qsTr("Next picture")
        }

        PhotoButton {
            objectName: "closePicture"
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: root.kButtonMargin
            width: root.kButtonSize
            height: root.kButtonSize
            iconName: "close"
            Accessible.name: qsTr("Close")
            onClicked: root.close()
        }
        PhotoButton {
            objectName: "savePicture"
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.topMargin: root.kButtonMargin
            anchors.rightMargin: 2 * root.kButtonMargin + root.kButtonSize
            width: root.kButtonSize
            height: root.kButtonSize
            iconName: root.saved ? "check" : "save"
            Accessible.name: qsTr("Save to Downloads")
            onClicked: {
                if (root.session.savePictureToDownloads(root.e2eId, root.name)) {
                    root.saved = true
                }
            }
        }
        NumberAnimation {
            id: slide
            property int step: 0
            target: root
            property: "pull"
            duration: root.kSlideMs
            easing.type: Easing.OutCubic
            onFinished: {
                const beside = step > 0 ? root.after : root.before
                root.show(step > 0 ? root.afterSource : root.beforeSource, beside.e2eId, beside.name)
            }
        }
        NumberAnimation {
            id: drop
            target: root
            property: "lift"
            to: 0
            duration: root.kSettleMs
            easing.type: Easing.OutCubic
        }
        SequentialAnimation {
            id: dismiss
            NumberAnimation {
                target: root
                property: "lift"
                to: -root.height
                duration: root.kDismissMs
                easing.type: Easing.InCubic
            }
            ScriptAction { script: root.close() }
        }
        NumberAnimation {
            id: settle
            target: root
            property: "pull"
            to: 0
            duration: root.kSettleMs
            easing.type: Easing.OutCubic
        }

        ContextMenu {
            id: pictureMenu
            overDark: true
            ContextMenuItem {
                text: qsTr("Copy")
                onTriggered: root.session.copyPicture(root.e2eId)
            }
            ContextMenuItem {
                text: qsTr("Save as")
                onTriggered: {
                    saveDialog.currentFile
                        = root.session.defaultPictureSaveUrl(root.e2eId, root.name)
                    saveDialog.open()
                }
            }
        }
    }
}
