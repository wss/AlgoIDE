import QtQuick
import QtQuick.Layouts

// 上下文：statusModel / theme
Rectangle {
    id: root
    readonly property bool ctxOk: theme != null && statusModel != null
    color: ctxOk ? theme.bg0 : "transparent"

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        spacing: 12

        Text {
            text: root.ctxOk ? statusModel.readyText : ""
            color: root.ctxOk ? statusModel.readyColor : "transparent"
            font.pixelSize: 11
        }
        Text {
            text: root.ctxOk ? statusModel.cursorText : ""
            color: root.ctxOk ? theme.text1 : "transparent"
            font.pixelSize: 11
        }
        Text {
            text: root.ctxOk ? statusModel.standardText : ""
            color: root.ctxOk ? theme.text1 : "transparent"
            font.pixelSize: 11
        }
        Item { Layout.fillWidth: true }
        Text {
            text: root.ctxOk ? statusModel.encodingText : ""
            color: root.ctxOk ? theme.text1 : "transparent"
            font.pixelSize: 11
        }
        Text {
            text: root.ctxOk ? statusModel.sessionText : ""
            color: root.ctxOk ? theme.text1 : "transparent"
            font.pixelSize: 11
        }
        Text {
            text: root.ctxOk ? statusModel.toolchainText : ""
            color: root.ctxOk ? theme.text1 : "transparent"
            font.pixelSize: 11
        }
        Text {
            visible: root.ctxOk && statusModel.networkVisible
            text: root.ctxOk ? statusModel.networkText : ""
            color: root.ctxOk ? theme.medium : "transparent"
            font.pixelSize: 11
        }
    }
}
