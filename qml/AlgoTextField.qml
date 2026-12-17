import QtQuick
import AlgoIDE 1.0
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: root
    property alias text: field.text
    property alias placeholderText: field.placeholderText
    property var uiTheme: null
    property bool enabled: true
    signal textEdited(string text)
    signal accepted()

    implicitHeight: 32
    implicitWidth: 160
    Layout.minimumHeight: 32
    Layout.preferredHeight: 32
    Layout.fillWidth: true

    readonly property bool ctxOk: uiTheme != null
    // 依赖 revision 强制在切主题时重绑
    readonly property int _rev: uiTheme ? uiTheme.revision : 0
    readonly property color fill: ctxOk ? (enabled ? uiTheme.bg0 : uiTheme.bg2) : "#F4F4F2"
    readonly property color ink: ctxOk ? (enabled ? uiTheme.text0 : uiTheme.text2) : "#1A1A1A"
    readonly property color muted: ctxOk ? uiTheme.text2 : "#8A8A84"
    readonly property color stroke: ctxOk ? uiTheme.bg3 : "#D8D8D4"
    readonly property color accent: ctxOk ? uiTheme.lineAccent : "#1A8FD6"

    Squircle {
        anchors.fill: parent
        radius: 5
        color: root.fill
        border.width: 1
        border.color: field.activeFocus ? root.accent : root.stroke
        Behavior on border.color { ColorAnimation { duration: root.ctxOk ? uiTheme.motionFast : 90 } }
        Behavior on color { ColorAnimation { duration: root.ctxOk ? uiTheme.motionFast : 90 } }
    }

    TextField {
        id: field
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        enabled: root.enabled
        color: root.ink
        placeholderTextColor: root.muted
        font.pixelSize: 12
        selectedTextColor: root.ink
        selectionColor: root.ctxOk ? uiTheme.bg3 : "#D8D8D4"
        background: Item {}
        selectByMouse: true
        palette.window: root.fill
        palette.base: root.fill
        palette.text: root.ink
        palette.placeholderText: root.muted
        activeFocusOnTab: root.enabled
        Accessible.role: Accessible.EditableText
        Accessible.name: placeholderText
        Accessible.focusable: root.enabled
        onTextEdited: root.textEdited(text)
        onAccepted: root.accepted()
        Keys.onEscapePressed: {
            clear()
            event.accepted = true
        }
    }
}
