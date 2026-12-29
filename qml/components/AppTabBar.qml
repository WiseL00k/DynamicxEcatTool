import QtQuick
import QtQuick.Controls

TabBar {
    id: bar
    required property var theme

    padding: 3
    spacing: 2
    implicitHeight: theme.controlHeight

    background: Rectangle {
        color: bar.theme.controlBackground
        radius: bar.theme.radiusMedium
    }
}
