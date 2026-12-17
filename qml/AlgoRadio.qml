import QtQuick
import QtQuick.Layouts

Item {
    id: root
    property string text: ""
    property bool checked: false
    property var uiTheme: null
    property bool enabled: true
    signal clicked()

    implicitWidth: circle.width + 8 + label.implicitWidth
    implicitHeight: 28
    Layout.minimumHeight: 28
    Layout.preferredHeight: 28
    Layout.preferredWidth: implicitWidth

    readonly property bool ctxOk: uiTheme != null
    readonly property int _rev: uiTheme ? uiTheme.revision : 0
    readonly property color fill: (_rev, ctxOk ? uiTheme.bg0 : "#F4F4F2")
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

    Rectangle {
        id: circle
        width: 16
        height: 16
        radius: 8
        anchors.verticalCenter: parent.verticalCenter
        color: root.fill
        border.width: 1
        border.color: root.stroke
        Behavior on border.color { ColorAnimation { duration: root.ctxOk ? uiTheme.motionFast : 90 } }

        Rectangle {
            width: 8
            height: 8
            radius: 4
            anchors.centerIn: parent
            visible: opacity > 0
            opacity: root.checked ? 1 : 0
            color: root.mark
            Behavior on opacity {
                NumberAnimation { duration: root.ctxOk ? uiTheme.motionFast : 90; easing.type: Easing.OutCubic }
            }
        }
    }

    Text {
        id: label
        anchors.left: circle.right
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
        onClicked: root.clicked()
    }
}
