import QtQuick
import AlgoIDE 1.0
import QtQuick.Controls.Basic

// 上下文：runModel / buildModel / errorModel / outputBridge / theme
Rectangle {
    id: root
    readonly property bool ctxOk: theme != null && runModel != null && buildModel != null
                                  && errorModel != null && outputBridge != null
    readonly property int tab: root.ctxOk ? outputBridge.currentTab : 0
    color: ctxOk ? theme.bg1 : "transparent"

    Row {
        id: tabRow
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 28
        spacing: 0

        Repeater {
            model: ["输出", "编译"]

            delegate: Item {
                objectName: "outputTab"
                required property int index
                required property string modelData
                width: Math.max(64, label.implicitWidth + 24)
                height: tabRow.height

                readonly property bool selected: root.tab === index

                Text {
                    id: label
                    anchors.centerIn: parent
                    text: modelData
                    color: {
                        if (!root.ctxOk)
                            return "transparent"
                        return parent.selected ? theme.text0 : theme.text1
                    }
                    font.pixelSize: 12
                    font.bold: parent.selected
                }
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 2
                    color: root.ctxOk && parent.selected ? theme.lineAccent : "transparent"
                }
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        if (outputBridge)
                            outputBridge.currentTab = index
                    }
                }
            }
        }
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: tabRow.bottom
        height: 1
        color: root.ctxOk ? theme.bg3 : "transparent"
    }

    OutputText {
        id: runPage
        objectName: "runPage"
        visible: root.tab === 0
        opacity: visible ? 1.0 : 0.0
        Behavior on opacity {
            NumberAnimation {
                id: runPageFade
                duration: root.ctxOk ? theme.motionNormal : 160
                easing.type: Easing.OutCubic
            }
        }
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: tabRow.bottom
        anchors.bottom: parent.bottom
        anchors.topMargin: 1
        textModel: root.ctxOk ? runModel : null
    }

    Item {
        id: buildPage
        objectName: "buildPage"
        visible: root.tab === 1
        opacity: visible ? 1.0 : 0.0
        Behavior on opacity {
            NumberAnimation {
                id: buildPageFade
                duration: root.ctxOk ? theme.motionNormal : 160
                easing.type: Easing.OutCubic
            }
        }
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: tabRow.bottom
        anchors.bottom: parent.bottom
        anchors.topMargin: 1

        OutputText {
            id: buildText
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: errorList.top
            textModel: root.ctxOk ? buildModel : null
        }

        ListView {
            id: errorList
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: count > 0 ? Math.min(120, count * 24) : 0
            clip: true
            model: root.ctxOk ? errorModel : null
            boundsBehavior: Flickable.StopAtBounds
            pixelAligned: true

            ScrollBar.vertical: ScrollBar {
                id: ebar
                policy: errorList.contentHeight > errorList.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                implicitWidth: 10
                padding: 2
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
                        return ebar.pressed || ebar.hovered ? theme.scrollHandleHover : theme.scrollHandle
                    }
                }
            }

            delegate: Item {
                id: errDel
                required property int index
                required property string file
                required property int line
                required property string message
                width: errorList.width
                height: 24

                Rectangle {
                    anchors.fill: parent
                    color: errMouse.containsMouse && root.ctxOk ? theme.bg2 : "transparent"
                    Text {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                        font.family: "Consolas"
                        font.pixelSize: 12
                        color: root.ctxOk ? theme.hard : "transparent"
                        text: errDel.file + ":" + errDel.line + ": " + errDel.message
                    }
                    MouseArea {
                        id: errMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (outputBridge)
                                outputBridge.clickError(errDel.index)
                        }
                    }
                }
            }
        }
    }
}
