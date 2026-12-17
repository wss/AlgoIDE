import QtQuick
import AlgoIDE 1.0
import QtQuick.Controls.Basic

// 只读等宽文本（运行结果 / 编译输出）。父级传入 textModel；theme 为 context。
Item {
    id: root
    property var textModel: null
    readonly property bool ctxOk: theme != null && textModel != null

    Flickable {
        id: flick
        anchors.fill: parent
        clip: true
        contentWidth: Math.max(width, edit.implicitWidth)
        contentHeight: Math.max(height, edit.implicitHeight)
        boundsBehavior: Flickable.StopAtBounds
        pixelAligned: true
        flickDeceleration: 2500
        maximumFlickVelocity: 2500

        ScrollBar.vertical: ScrollBar {
            id: vbar
            policy: flick.contentHeight > flick.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
            implicitWidth: 10
            padding: 2
            minimumSize: 0.08
            background: Rectangle {
                implicitWidth: 10
                color: root.ctxOk ? theme.scrollTrack : "transparent"
            }
            contentItem: Squircle {
                implicitWidth: 6
                radius: 3
                color: {
                    if (!root.ctxOk)
                        return "transparent"
                    return vbar.pressed || vbar.hovered ? theme.scrollHandleHover : theme.scrollHandle
                }
            }
        }
        ScrollBar.horizontal: ScrollBar {
            id: hbar
            policy: flick.contentWidth > flick.width ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
            implicitHeight: 10
            padding: 2
            minimumSize: 0.08
            background: Rectangle {
                implicitHeight: 10
                color: root.ctxOk ? theme.scrollTrack : "transparent"
            }
            contentItem: Squircle {
                implicitHeight: 6
                radius: 3
                color: {
                    if (!root.ctxOk)
                        return "transparent"
                    return hbar.pressed || hbar.hovered ? theme.scrollHandleHover : theme.scrollHandle
                }
            }
        }

        TextEdit {
            id: edit
            readOnly: true
            selectByMouse: true
            persistentSelection: true
            cursorVisible: false
            wrapMode: TextEdit.NoWrap
            textFormat: TextEdit.PlainText
            font.family: "Consolas"
            font.pixelSize: 13
            color: root.ctxOk ? theme.text0 : "transparent"
            text: root.ctxOk ? (textModel.text || "") : ""
            selectionColor: root.ctxOk ? theme.lineAccent : "transparent"
        }
    }

    Text {
        anchors.fill: parent
        anchors.margins: 8
        visible: root.ctxOk && (!textModel.text || textModel.text.length === 0)
        text: root.ctxOk ? textModel.placeholder : ""
        color: root.ctxOk ? theme.text2 : "transparent"
        font.family: "Consolas"
        font.pixelSize: 13
        wrapMode: Text.Wrap
    }

    Connections {
        target: root.ctxOk ? textModel : null
        function onAppended() {
            Qt.callLater(function () {
                flick.contentY = Math.max(0, flick.contentHeight - flick.height)
            })
        }
        function onReplaced() {
            flick.contentX = 0
            flick.contentY = 0
        }
    }
}
