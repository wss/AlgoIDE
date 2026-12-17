import QtQuick
import AlgoIDE 1.0
import QtQuick.Layouts
import QtQuick.Controls.Basic

// 用法：AlgoButton { text: "确定"; primary: true; uiTheme: theme; onClicked: ... }
// 注意：属性名必须是 uiTheme，不可写 theme: theme（会遮蔽上下文 theme → Binding loop）。
Item {
    id: root
    property string text: ""
    property string toolTip: ""
    property bool primary: false
    property bool flat: false
    property bool enabled: true
    property var uiTheme: null
    property bool keyboardPressed: false
    signal clicked()

    implicitWidth: Math.max(flat ? 48 : 72, label.implicitWidth + (flat ? 16 : 24))
    implicitHeight: flat ? 28 : 32
    Layout.minimumHeight: implicitHeight
    Layout.preferredHeight: implicitHeight
    Layout.minimumWidth: implicitWidth
    Layout.preferredWidth: implicitWidth
    activeFocusOnTab: enabled
    Accessible.role: Accessible.Button
    Accessible.name: text
    Accessible.description: toolTip
    Accessible.focusable: enabled

    readonly property bool ctxOk: uiTheme != null
    readonly property int _rev: uiTheme ? uiTheme.revision : 0
    readonly property bool hovered: area.containsMouse && enabled
    readonly property bool pressed: (area.pressed || keyboardPressed) && enabled
    readonly property color primaryFill: root.ctxOk ? uiTheme.solid : "#1A1A1A"
    readonly property color fill: {
        var r = _rev
        if (!root.ctxOk) return root.primary ? "#1A1A1A" : "#F4F4F2"
        if (!root.enabled) return uiTheme.bg2
        if (root.primary) {
            if (root.pressed) return Qt.darker(primaryFill, 1.18)
            if (root.hovered || root.activeFocus) return Qt.darker(primaryFill, 1.08)
            return primaryFill
        }
        if (root.flat) {
            if (root.pressed) return uiTheme.bg3
            if (root.hovered) return uiTheme.bg2
            return "transparent"
        }
        if (root.pressed) return uiTheme.bg3
        if (root.hovered) return uiTheme.bg2
        return uiTheme.bg1
    }
    readonly property color stroke: {
        var r = _rev
        if (!root.ctxOk) return root.primary ? "#1A1A1A" : "#D8D8D4"
        if (!root.enabled) return uiTheme.bg3
        if (root.activeFocus) return uiTheme.lineAccent
        if (root.primary) return primaryFill
        return uiTheme.bg3
    }
    readonly property color ink: {
        var r = _rev
        if (!root.ctxOk) return root.primary ? "#FAFAF8" : "#1A1A1A"
        if (!root.enabled) return uiTheme.text2
        return root.primary ? uiTheme.solidInk : uiTheme.text0
    }

    function keyboardPress(event) {
        if (!event.isAutoRepeat)
            keyboardPressed = true
        event.accepted = true
    }
    function keyboardRelease(event) {
        if (!event.isAutoRepeat && keyboardPressed && enabled) {
            keyboardPressed = false
            clicked()
        }
        event.accepted = true
    }

    onActiveFocusChanged: keyboardPressed = false
    onEnabledChanged: keyboardPressed = false
    Keys.onSpacePressed: keyboardPress
    Keys.onReturnPressed: keyboardPress
    Keys.onEnterPressed: keyboardPress
    Keys.onReleased: function(event) {
        if (event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
            keyboardRelease(event)
    }

    Squircle {
        id: focusRing
        objectName: "focusRing"
        anchors.fill: parent
        anchors.margins: -3
        radius: 7
        visible: root.activeFocus && root.enabled
        color: "transparent"
        border.width: 1
        border.color: root.ctxOk ? uiTheme.lineAccent : "#1A8FD6"
    }

    Squircle {
        id: bg
        objectName: "buttonSurface"
        anchors.fill: parent
        radius: 5
        border.width: root.flat && !root.activeFocus ? 0 : 1
        border.color: root.stroke
        color: root.fill
        // 只缩放绘制表面；根 Item 和 MouseArea 几何不变，避免按压时丢失点击。
        scale: root.pressed && root.ctxOk ? uiTheme.pressScale : 1.0
        Behavior on color {
            ColorAnimation { duration: root.ctxOk ? uiTheme.motionFast : 90; easing.type: Easing.OutCubic }
        }
        Behavior on border.color {
            ColorAnimation { duration: root.ctxOk ? uiTheme.motionFast : 90; easing.type: Easing.OutCubic }
        }
        Behavior on scale {
            NumberAnimation {
                id: buttonPressAnimation
                duration: root.ctxOk ? uiTheme.motionFast : 90
                easing.type: Easing.OutCubic
            }
        }
    }

    Text {
        id: label
        objectName: "buttonLabel"
        anchors.centerIn: parent
        anchors.verticalCenterOffset: root.pressed ? 1 : 0
        text: root.text
        font.pixelSize: 12
        font.bold: root.primary
        color: root.ink
        Behavior on color {
            ColorAnimation { duration: root.ctxOk ? uiTheme.motionFast : 90; easing.type: Easing.OutCubic }
        }
        Behavior on anchors.verticalCenterOffset {
            NumberAnimation { duration: root.ctxOk ? uiTheme.motionFast : 90; easing.type: Easing.OutCubic }
        }
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        enabled: root.enabled
        cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        onPressed: root.forceActiveFocus(Qt.MouseFocusReason)
        onClicked: root.clicked()
    }

    ToolTip.visible: root.toolTip.length > 0 && (area.containsMouse || root.activeFocus)
    ToolTip.delay: 400
    ToolTip.text: root.toolTip
}
