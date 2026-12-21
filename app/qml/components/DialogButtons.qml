// Bazarish project (c) 2026
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Bazarish

Item {
    id: root
    readonly property int kMinButtonWidth: 104
    property string acceptText: qsTr("OK")
    property string rejectText: qsTr("Cancel")
    property bool showReject: true
    property string cancelText: qsTr("Cancel")
    property bool showCancel: false
    property bool cancelEnabled: true
    property bool cancelOnOwnLine: false
    property bool rejectBelow: false
    property bool danger: false
    property bool positive: false
    property bool acceptEnabled: true
    readonly property int kSideInset: 14
    readonly property int kGap: 8
    readonly property real rowWidth: Math.max(root.kMinButtonWidth, acceptButton.implicitWidth)
        + (root.showReject ? root.kGap + Math.max(root.kMinButtonWidth, rejectButton.implicitWidth) : 0)
        + (root.showCancel && !root.cancelOnOwnLine ? root.kGap + Math.max(root.kMinButtonWidth, cancelButton.implicitWidth) : 0)
    readonly property bool stacked: root.rejectBelow || (root.width > 0 && root.rowWidth > root.width - 2 * root.kSideInset)
    signal accepted()
    signal rejected()
    signal cancelled()

    implicitHeight: column.implicitHeight + 2 * root.kSideInset
    implicitWidth: column.implicitWidth + 2 * root.kSideInset

    ColumnLayout {
        id: column
        anchors.right: parent.right
        anchors.left: root.cancelOnOwnLine || root.stacked ? parent.left : undefined
        anchors.verticalCenter: parent.verticalCenter
        anchors.rightMargin: root.kSideInset
        anchors.leftMargin: root.kSideInset
        spacing: root.kGap

        MenuButton {
            visible: root.showCancel && root.cancelOnOwnLine
            Layout.fillWidth: true
            text: root.cancelText
            enabled: root.cancelEnabled
            onClicked: root.cancelled()
        }

        RowLayout {
            Layout.alignment: root.cancelOnOwnLine || root.stacked ? Qt.AlignLeft : Qt.AlignRight
            Layout.fillWidth: root.cancelOnOwnLine || root.stacked
            spacing: root.kGap
            MenuButton {
                id: cancelButton
                visible: root.showCancel && !root.cancelOnOwnLine
                Layout.preferredWidth: Math.max(root.kMinButtonWidth, implicitWidth)
                text: root.cancelText
                enabled: root.cancelEnabled
                onClicked: root.cancelled()
            }
            MenuButton {
                id: rejectButton
                visible: root.showReject && !root.stacked
                Layout.fillWidth: root.cancelOnOwnLine
                Layout.preferredWidth: Math.max(root.kMinButtonWidth, implicitWidth)
                text: root.rejectText
                onClicked: root.rejected()
            }
            MenuButton {
                id: acceptButton
                Layout.fillWidth: root.cancelOnOwnLine || root.stacked
                Layout.preferredWidth: Math.max(root.kMinButtonWidth, implicitWidth)
                text: root.acceptText
                danger: root.danger
                positive: root.positive
                enabled: root.acceptEnabled
                onClicked: root.accepted()
            }
        }

        MenuButton {
            visible: root.showReject && root.stacked
            Layout.fillWidth: true
            text: root.rejectText
            onClicked: root.rejected()
        }
    }
}
