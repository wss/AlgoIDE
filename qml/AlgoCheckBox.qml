import QtQuick
import AlgoIDE 1.0
import QtQuick.Layouts

Item {
    id: root
    property string text: ""
    property bool checked: false
    property var uiTheme: null
    property bool enabled: true
    signal toggled(bool checked)

    implicitWidth: box.width + 8 + label.implicitWidth
    implicitHeight: 28
    Layout.minimumHeight: 28
    Layout.preferredHeight: 28
    Layout.preferredWidth: implicitWidth

    readonly property bool ctxOk: uiTheme != null
    readonly property int _rev: uiTheme ? uiTheme.revision : 0
    readonly property color fill: {
        var r = _rev
        if (!root.ctxOk) return "#F4F4F2"
        if (root.checked) return uiTheme.bg2
        return uiTheme.bg0
    }
    readonly property color stroke: {
        var r = _rev
        if (!root.ctxOk) return "#D8D8D4"
        return root.checked ? uiTheme.lineAccent : uiTheme.bg3
    }
    readonly property color mark: (_rev, ctxOk ? uiTheme.lineAccent : "#1A8FD6")
    readonly property color ink: {
        var r = _rev
        if (!root.ctxOk) return "#1A1A1A"
        return root.enabled ? uiTheme.text0 : uiTheme.text2
    }

    Squircle {
        id: box
        width: 16
        height: 16
        radius: 3
        anchors.verticalCenter: parent.verticalCenter
        color: root.fill
        border.width: 1
        border.color: root.stroke
        Behavior on border.color { ColorAnimation { duration: root.ctxOk ? uiTheme.motionFast : 90 } }
        Behavior on color { ColorAnimation { duration: root.ctxOk ? uiTheme.motionFast : 90 } }

        Text {
            anchors.centerIn: parent
            text: "✓"
            visible: opacity > 0
            opacity: root.checked ? 1 : 0
            color: root.mark
            font.pixelSize: 12
            font.bold: true
            Behavior on opacity {
                NumberAnimation { duration: root.ctxOk ? uiTheme.motionFast : 90; easing.type: Easing.OutCubic }
            }
        }
    }

    Text {
        id: label
        anchors.left: box.right
        anchors.leftMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        text: root.text
        color: root.ink
        font.pixelSize: 12
    }

    MouseArea {
        anchors.fill: parent
        enabled: root.enabled
        hoverEnabled: true
        cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: {
            root.checked = !root.checked
            root.toggled(root.checked)
        }
    }
}
