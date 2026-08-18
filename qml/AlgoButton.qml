import QtQuick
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
    signal clicked()

    implicitWidth: Math.max(flat ? 48 : 72, label.implicitWidth + (flat ? 16 : 24))
    implicitHeight: flat ? 28 : 32
    Layout.minimumHeight: implicitHeight
    Layout.preferredHeight: implicitHeight
    Layout.minimumWidth: implicitWidth
    Layout.preferredWidth: implicitWidth

    readonly property bool ctxOk: uiTheme != null
    readonly property int _rev: uiTheme ? uiTheme.revision : 0
    readonly property bool hovered: area.containsMouse && enabled
    readonly property bool pressed: area.pressed && enabled
    // 无 theme 时用浅色友好色；primary 用 lineAccent 描边 + bg1 填充，不回退暗色。
    readonly property color fill: {
        var r = _rev
        if (!root.ctxOk) return "#F4F4F2"
        if (!root.enabled) return uiTheme.bg2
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
        if (!root.ctxOk) return root.primary ? "#1A8FD6" : "#D8D8D4"
        if (!root.enabled) return uiTheme.bg3
        if (root.primary) return uiTheme.lineAccent
        return uiTheme.bg3
    }
    readonly property color ink: {
        var r = _rev
        if (!root.ctxOk) return "#1A1A1A"
        if (!root.enabled) return uiTheme.text2
        return uiTheme.text0
    }

    Rectangle {
        id: bg
        anchors.fill: parent
        radius: 5
        border.width: root.flat ? 0 : 1
        border.color: root.stroke
        color: root.fill
        Behavior on color { ColorAnimation { duration: 90 } }
        Behavior on border.color { ColorAnimation { duration: 90 } }
    }

    Text {
        id: label
        anchors.centerIn: parent
        text: root.text
        font.pixelSize: 12
        font.bold: root.primary
        color: root.ink
        Behavior on color { ColorAnimation { duration: 90 } }
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        enabled: root.enabled
        cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: root.clicked()
        ToolTip.visible: root.toolTip.length > 0 && containsMouse
        ToolTip.delay: 400
        ToolTip.text: root.toolTip
    }
}
