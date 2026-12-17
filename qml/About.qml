import QtQuick
import AlgoIDE 1.0
import QtQuick.Controls.Basic
import QtQuick.Layouts

// 上下文：aboutModel / theme
Rectangle {
    id: root
    readonly property bool ctxOk: theme != null && aboutModel != null
    readonly property int tab: root.ctxOk ? aboutModel.currentTab : 0
    color: ctxOk ? theme.bg1 : "transparent"

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 0

        Row {
            id: tabRow
            Layout.fillWidth: true
            height: 28
            spacing: 0

            Repeater {
                model: ["简介", "许可证"]

                delegate: Item {
                    required property int index
                    required property string modelData
                    width: Math.max(72, label.implicitWidth + 24)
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
                        font.pixelSize: 13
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
                            if (aboutModel)
                                aboutModel.currentTab = index
                        }
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: root.ctxOk ? theme.bg3 : "transparent"
        }

        // 简介页
        Column {
            visible: root.tab === 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: 16
            spacing: 12

            Text {
                width: parent.width
                text: {
                    if (!root.ctxOk)
                        return ""
                    return aboutModel.title + " " + aboutModel.version
                }
                color: root.ctxOk ? theme.text0 : "transparent"
                font.pixelSize: 18
                font.bold: true
                wrapMode: Text.WordWrap
            }

            Text {
                width: parent.width
                text: root.ctxOk ? aboutModel.tagline : ""
                color: root.ctxOk ? theme.text0 : "transparent"
                font.pixelSize: 13
                wrapMode: Text.WordWrap
            }

            Text {
                width: parent.width
                text: root.ctxOk ? aboutModel.licenseLine : ""
                color: root.ctxOk ? theme.text1 : "transparent"
                font.pixelSize: 12
                wrapMode: Text.WordWrap
            }

            Text {
                width: parent.width
                text: root.ctxOk ? aboutModel.uiLine : ""
                color: root.ctxOk ? theme.text1 : "transparent"
                font.pixelSize: 12
                wrapMode: Text.WordWrap
            }

            Text {
                width: parent.width
                text: root.ctxOk ? aboutModel.noteLine : ""
                color: root.ctxOk ? theme.text1 : "transparent"
                font.pixelSize: 12
                wrapMode: Text.WordWrap
            }

            Text {
                width: parent.width
                text: "可切换到「许可证」页查看 GPL-3.0 全文。"
                color: root.ctxOk ? theme.text2 : "transparent"
                font.pixelSize: 11
                wrapMode: Text.WordWrap
            }
        }

        // 许可证全文
        ScrollView {
            visible: root.tab === 1
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: 8
            clip: true
            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
                contentItem: Squircle {
                    implicitWidth: 8
                    radius: 4
                    color: root.ctxOk
                           ? (parent.hovered || parent.pressed ? theme.scrollHandleHover
                                                              : theme.scrollHandle)
                           : "transparent"
                }
                background: Rectangle {
                    implicitWidth: 8
                    color: root.ctxOk ? theme.scrollTrack : "transparent"
                }
            }

            TextArea {
                width: parent.availableWidth
                wrapMode: TextEdit.Wrap
                readOnly: true
                selectByMouse: true
                text: root.ctxOk ? aboutModel.licenseText : ""
                color: root.ctxOk ? theme.text0 : "transparent"
                font.family: "Consolas"
                font.pixelSize: 11
                background: Rectangle { color: "transparent" }
            }
        }
    }
}
