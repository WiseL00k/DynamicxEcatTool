pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T

T.Switch {
    id: control
    required property var theme

    implicitWidth: implicitContentWidth + implicitIndicatorWidth + (text.length ? spacing : 0)
    implicitHeight: Math.max(theme.controlHeight, implicitContentHeight)
    spacing: theme.space8
    leftPadding: mirrored ? 0 : implicitIndicatorWidth + (text.length ? spacing : 0)
    rightPadding: mirrored ? implicitIndicatorWidth + (text.length ? spacing : 0) : 0
    font.family: theme.fontFamily
    font.pixelSize: theme.fontBody
    focusPolicy: Qt.StrongFocus
    hoverEnabled: true
    Accessible.name: text

    indicator: Item {
        implicitWidth: 46
        implicitHeight: 26
        x: control.mirrored ? control.width - width : 0
        y: (control.height - height) / 2

        Rectangle {
            anchors.fill: parent
            radius: height / 2
            color: "transparent"
            border.color: control.theme.accent
            visible: control.visualFocus
        }

        Rectangle {
            id: track
            anchors.fill: parent
            anchors.margins: control.theme.space2
            radius: height / 2
            border.width: 0
            color: {
                if (!control.enabled)
                    return control.checked ? control.theme.selectedBorder : control.theme.controlBackground
                if (control.checked)
                    return control.down ? control.theme.accentPressed
                        : control.hovered ? control.theme.accentHover : control.theme.accent
                return control.down || control.hovered ? control.theme.textDisabled : control.theme.borderStrong
            }

            Behavior on color { ColorAnimation { duration: control.theme.animationFast } }

            Rectangle {
                width: track.height - 4
                height: width
                radius: width / 2
                x: 2 + control.visualPosition * (track.width - width - 4)
                anchors.verticalCenter: parent.verticalCenter
                color: control.enabled ? "white" : control.theme.textDisabled

                Behavior on x {
                    enabled: !control.pressed
                    NumberAnimation { duration: control.theme.animationNormal; easing.type: Easing.OutCubic }
                }
                Behavior on color { ColorAnimation { duration: control.theme.animationFast } }
            }
        }
    }

    contentItem: Text {
        text: control.text
        font: control.font
        color: control.enabled ? control.theme.textPrimary : control.theme.textDisabled
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
}
