pragma ComponentBehavior: Bound

import QtQuick
import QtTest
import "../../qml/components" as Components
import "../../qml/theme" as Theme

TestCase {
    id: tests
    name: "Appearance"
    when: windowShown
    visible: true
    width: 420
    height: 160

    Theme.DesignTokens { id: tokens }

    Components.AppTabBar {
        id: tabs
        theme: tokens
        width: tests.width
        Components.AppTabButton { id: firstTab; theme: tokens; text: "固件 BIN" }
        Components.AppTabButton { id: secondTab; theme: tokens; text: "EEPROM HEX" }
    }

    Components.AppButton {
        id: stateButton
        y: 60
        theme: tokens
        text: "PRE-OP"
        checkable: true
    }

    function init() {
        tokens.themeMode = "system"
        tokens.systemDark = false
        tabs.enabled = true
        tabs.setCurrentIndex(0)
        stateButton.checked = false
    }

    function test_themeChangePreservesSelection() {
        mouseClick(secondTab)
        compare(tabs.currentIndex, 1)
        mouseClick(stateButton)
        verify(stateButton.checked)

        for (const mode of ["light", "dark", "system"]) {
            tokens.themeMode = mode
            for (const dark of [true, false]) {
                tokens.systemDark = dark
                compare(tokens.dark, mode === "system" ? dark : mode === "dark")
                compare(tabs.currentIndex, 1)
                verify(secondTab.checked && !firstTab.checked)
                compare(secondTab.background.color, tokens.segmentSelected)
                verify(secondTab.background.color !== tabs.background.color)
                verify(stateButton.checked)
                compare(stateButton.baseColor, tokens.selectedBackground)
            }
        }
    }

    function test_tabsRespectKeyboardAndDisabledState() {
        firstTab.forceActiveFocus()
        keyClick(Qt.Key_Right)
        tryCompare(tabs, "currentIndex", 1)
        tabs.enabled = false
        mouseClick(firstTab)
        compare(tabs.currentIndex, 1)
        tabs.enabled = true
        mouseClick(firstTab)
        compare(tabs.currentIndex, 0)
    }
}
