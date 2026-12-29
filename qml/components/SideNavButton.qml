import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl as Impl
import QtQuick.Layouts

Button {
    id: control

    property var theme
    property url iconSource
    property bool selected: false
    property bool collapsed: false
    property bool sessionOwned: false

    checkable: true
    checked: selected
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    leftPadding: collapsed ? 0 : theme.space12
    rightPadding: collapsed ? 0 : theme.space12
    implicitHeight: 42

    Accessible.name: text
    ToolTip.visible: collapsed && hovered
    ToolTip.text: sessionOwned ? text + qsTr("\n当前总线任务") : text
    ToolTip.delay: 450

    background: Rectangle {
        radius: 10
        color: control.selected
               ? (control.down ? control.theme.accentPressed : control.theme.accent)
               : control.down || control.hovered ? control.theme.controlBackground : "transparent"
        border.width: control.visualFocus ? 2 : 0
        border.color: control.selected ? control.theme.textOnAccent : control.theme.accent

        Behavior on color {
            ColorAnimation { duration: control.theme.animationFast }
        }
    }

    contentItem: RowLayout {
        spacing: control.theme.space10

        Impl.IconImage {
            source: control.iconSource
            sourceSize.width: 20
            sourceSize.height: 20
            Layout.preferredWidth: 20
            Layout.preferredHeight: 20
            Layout.alignment: Qt.AlignCenter
            color: control.selected ? control.theme.textOnAccent : control.theme.accent
        }

        Text {
            visible: !control.collapsed
            Layout.fillWidth: true
            text: control.text
            color: control.selected ? control.theme.textOnAccent : control.theme.textPrimary
            font.pixelSize: 14
            font.weight: control.selected ? Font.DemiBold : Font.Medium
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        Rectangle {
            visible: control.sessionOwned
            Layout.preferredWidth: 8
            Layout.preferredHeight: 8
            radius: 4
            color: control.theme.success
            border.color: control.selected ? control.theme.textOnAccent : "transparent"
        }
    }
}
