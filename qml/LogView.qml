import QtQuick
import AlgoIDE 1.0
import QtQuick.Controls.Basic

// 上下文：logModel / logBridge / theme
Rectangle {
    id: root
    readonly property bool ctxOk: theme != null && logModel != null && logBridge != null
    color: ctxOk ? theme.bg1 : "transparent"

    function scrollToEndIfFollow() {
        if (root.ctxOk && logBridge.follow)
            Qt.callLater(function () { list.positionViewAtEnd() })
    }

    Row {
        id: bar
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: 6
        spacing: 8

        Squircle {
            id: followBtn
            width: followLabel.implicitWidth + 16
            height: 24
            radius: 3
            color: root.ctxOk ? theme.bg2 : "transparent"
            border.color: root.ctxOk ? theme.bg3 : "transparent"
            border.width: 1
            Text {
                id: followLabel
                anchors.centerIn: parent
                text: {
                    if (!root.ctxOk)
                        return ""
                    return logBridge.follow ? "跟随滚动：开" : "跟随滚动：关"
                }
                color: root.ctxOk ? theme.text0 : "transparent"
                font.pixelSize: 12
            }
            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    if (logBridge)
                        logBridge.follow = !logBridge.follow
                }
            }
        }

        Squircle {
            id: clearBtn
            width: clearLabel.implicitWidth + 16
            height: 24
            radius: 3
            color: root.ctxOk ? theme.bg2 : "transparent"
            border.color: root.ctxOk ? theme.bg3 : "transparent"
            border.width: 1
            Text {
                id: clearLabel
                anchors.centerIn: parent
                text: "清空显示"
                color: root.ctxOk ? theme.text0 : "transparent"
                font.pixelSize: 12
            }
            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    if (logBridge)
                        logBridge.clearDisplay()
                }
            }
        }
    }

    ListView {
        id: list
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: bar.bottom
        anchors.bottom: parent.bottom
        anchors.leftMargin: 6
        anchors.rightMargin: 4
        anchors.topMargin: 6
        anchors.bottomMargin: 4
        clip: true
        model: root.ctxOk ? logModel : null
        boundsBehavior: Flickable.StopAtBounds
        pixelAligned: true
        reuseItems: true
        cacheBuffer: 240

        ScrollBar.vertical: ScrollBar {
            id: vbar
            policy: list.contentHeight > list.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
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

        delegate: Item {
            id: del
            required property string lineText
            required property color lineColor
            width: list.width
            height: lineLabel.implicitHeight + 2

            // Model 按等级提供整行颜色：INFO 绿、WARNING 黄、ERROR 红、DEBUG/TRACE 灰。
            Text {
                id: lineLabel
                anchors.left: parent.left
                anchors.right: parent.right
                text: del.lineText
                color: del.lineColor
                font.family: "Consolas"
                font.pixelSize: 12
                wrapMode: Text.NoWrap
                elide: Text.ElideRight
            }
        }
    }

    Text {
        anchors.fill: list
        visible: root.ctxOk && list.count === 0
        text: "尚无日志。运行、网络与提交事件会出现在这里。"
        color: root.ctxOk ? theme.text2 : "transparent"
        font.family: "Consolas"
        font.pixelSize: 13
        wrapMode: Text.Wrap
    }

    Connections {
        target: root.ctxOk ? logModel : null
        function onRowsInserted() { root.scrollToEndIfFollow() }
        function onModelReset() { root.scrollToEndIfFollow() }
    }
    Connections {
        target: root.ctxOk ? logBridge : null
        function onFollowChanged() { root.scrollToEndIfFollow() }
    }
}
