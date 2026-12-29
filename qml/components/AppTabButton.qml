import QtQuick
import QtQuick.Controls

TabButton {
    id: tab
    required property var theme

    hoverEnabled: true
    implicitHeight: theme.controlHeightSmall
    padding: 0

    contentItem: Text {
        text: tab.text
        color: !tab.enabled ? tab.theme.textDisabled
               : tab.checked ? tab.theme.textPrimary : tab.theme.textSecondary
        font.pixelSize: tab.theme.fontBody
        font.weight: tab.checked ? Font.DemiBold : Font.Medium
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: tab.theme.radiusMedium - 3
        color: tab.checked ? tab.theme.segmentSelected
               : tab.hovered || tab.down ? tab.theme.controlHover : "transparent"
        border.width: tab.visualFocus ? 2 : 0
        border.color: tab.theme.accent
    }
}
