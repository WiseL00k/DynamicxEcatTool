import QtQuick

QtObject {
    id: root

    property string themeMode: "system"
    property bool systemDark: false
    property string fontFamily: ""

    readonly property bool dark: themeMode === "dark"
                                 || (themeMode === "system" && systemDark)

    readonly property color pageBackground: dark ? "#000000" : "#ffffff"
    readonly property color surface: dark ? "#1c1c1e" : "#f5f5f7"
    readonly property color surfaceRaised: dark ? "#2c2c2e" : "#ffffff"
    readonly property color surfaceMuted: dark ? "#272729" : "#ffffff"
    readonly property color inputBackground: dark ? "#101012" : "#ffffff"
    readonly property color controlBackground: dark ? "#333336" : "#e8e8ed"
    readonly property color controlHover: dark ? "#454549" : "#dedee4"
    readonly property color modalScrim: dark ? "#99000000" : "#401d1d1f"
    readonly property color segmentSelected: dark ? "#5b5b60" : "#ffffff"

    readonly property color border: dark ? "#38383a" : "#dedee3"
    readonly property color borderStrong: dark ? "#525257" : "#cbcbcf"
    readonly property color divider: dark ? "#38383a" : "#d2d2d7"

    readonly property color textPrimary: dark ? "#f5f5f7" : "#1d1d1f"
    readonly property color textSecondary: dark ? "#c7c7cc" : "#515154"
    readonly property color textMuted: dark ? "#a1a1a6" : "#6e6e73"
    readonly property color textDisabled: dark ? "#929298" : "#797980"

    readonly property color selectedBackground: dark ? "#102f4e" : "#e1efff"
    readonly property color selectedBorder: dark ? "#235d94" : "#b0d6ff"
    readonly property color accent: dark ? "#2997ff" : "#0071e3"
    readonly property color accentHover: dark ? "#50abff" : "#0066cc"
    readonly property color accentPressed: dark ? "#218bea" : "#0055b2"
    readonly property color accentText: dark ? "#65b5ff" : "#0062c4"
    readonly property color textOnAccent: dark ? "#050509" : "#ffffff"

    readonly property color success: dark ? "#30d158" : "#248a3d"
    readonly property color successText: dark ? "#63e685" : "#146c32"
    readonly property color successBackground: dark ? "#12351f" : "#def4e4"
    readonly property color successBorder: dark ? "#235839" : "#b4e3c1"

    readonly property color warning: dark ? "#ffb340" : "#b25000"
    readonly property color warningText: dark ? "#ffb340" : "#934200"
    readonly property color warningBackground: dark ? "#422b11" : "#ffefd8"
    readonly property color warningBorder: dark ? "#704917" : "#f8d29b"

    readonly property color danger: dark ? "#ff6961" : "#cf2a25"
    readonly property color dangerHover: dark ? "#ff817a" : "#bb211c"
    readonly property color dangerPressed: dark ? "#ff554d" : "#a51e17"
    readonly property color dangerText: dark ? "#ff8881" : "#b4231c"
    readonly property color dangerBackground: dark ? "#451e20" : "#ffe5e3"
    readonly property color dangerBorder: dark ? "#713137" : "#ffc4bf"

    // Shared by the orientation axes and the corresponding live traces.
    readonly property var axisColors: dark ? ["#ff827b", "#54d883", "#68b8ff"]
                                           : ["#c52c27", "#16763b", "#0062c4"]

    readonly property int space2: 2
    readonly property int space4: 4
    readonly property int space6: 6
    readonly property int space8: 8
    readonly property int space10: 10
    readonly property int space12: 12
    readonly property int space16: 16
    readonly property int space20: 20
    readonly property int space24: 24
    readonly property int space32: 32

    readonly property int radiusSmall: 8
    readonly property int radiusMedium: 12
    readonly property int radiusLarge: 18

    readonly property int controlHeightSmall: 30
    readonly property int controlHeight: 36
    readonly property int controlHeightLarge: 42
    readonly property int topBarHeight: 56
    readonly property int navigationExpandedWidth: 208
    readonly property int navigationCollapsedWidth: 68
    readonly property int logDockCollapsedHeight: 40
    readonly property int logDockExpandedHeight: 190

    readonly property int fontCaption: 11
    readonly property int fontBodySmall: 12
    readonly property int fontBody: 13
    readonly property int fontSubtitle: 15
    readonly property int fontSection: 18
    readonly property int fontTitle: 22
    readonly property int fontDisplay: 24

    readonly property int animationFast: 100
    readonly property int animationNormal: 180
}
