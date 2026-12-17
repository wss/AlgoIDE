import QtQuick
import AlgoIDE 1.0
import QtQuick.Controls.Basic
import QtQuick.Layouts

// 上下文：caseModel / testBridge / theme
Rectangle {
    id: root
    readonly property bool ctxOk: theme != null && caseModel != null && testBridge != null
    color: ctxOk ? theme.bg1 : "transparent"

    function statusColor(st) {
        if (!root.ctxOk)
            return "transparent"
        switch (st) {
        case 1: return theme.easy      // Passed
        case 2: return theme.hard      // Failed
        case 3: return theme.medium    // Warning
        default: return theme.text2    // NotRun / Disabled
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 4
        spacing: 4

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            Layout.preferredHeight: 32
            Layout.minimumHeight: 32
            spacing: 6
            AlgoButton {
                text: "运行全部用例"
                primary: true
                uiTheme: theme
                toolTip: "运行全部启用用例（F7）"
                onClicked: { if (testBridge) testBridge.requestRun() }
            }
            Item { Layout.fillWidth: true }
            AlgoButton {
                text: "添加用例"
                uiTheme: theme
                toolTip: "添加自定义测试用例"
                onClicked: { if (testBridge) testBridge.requestAdd() }
            }
            AlgoButton {
                text: "编辑"
                uiTheme: theme
                toolTip: "编辑选中用例"
                enabled: root.ctxOk && testBridge.hasSelection
                onClicked: { if (testBridge) testBridge.requestEdit() }
            }
            AlgoButton {
                text: root.ctxOk ? testBridge.toggleLabel : "启用/停用"
                uiTheme: theme
                toolTip: "启用或停用选中用例"
                enabled: root.ctxOk && testBridge.hasSelection
                onClicked: { if (testBridge) testBridge.requestToggle() }
            }
            AlgoButton {
                text: "删除"
                uiTheme: theme
                toolTip: "删除选中用例"
                enabled: root.ctxOk && testBridge.hasSelection
                onClicked: { if (testBridge) testBridge.requestDelete() }
            }
        }

        Text {
            Layout.fillWidth: true
            Layout.fillHeight: false
            text: root.ctxOk ? testBridge.summaryText : ""
            color: root.ctxOk ? testBridge.summaryColor : "#cccccc"
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 6

            ListView {
                id: caseList
                Layout.preferredWidth: Math.max(180, parent.width * 0.38)
                Layout.fillHeight: true
                clip: true
                model: root.ctxOk ? caseModel : null
                currentIndex: root.ctxOk ? testBridge.selectedRow : -1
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

                onCurrentIndexChanged: {
                    if (testBridge && testBridge.selectedRow !== currentIndex)
                        testBridge.selectedRow = currentIndex
                }

                Connections {
                    target: root.ctxOk ? testBridge : null
                    function onSelectedRowChanged() {
                        if (caseList.currentIndex !== testBridge.selectedRow)
                            caseList.currentIndex = testBridge.selectedRow
                    }
                }

                delegate: Item {
                    id: row
                    required property int index
                    required property string display
                    required property int runStatus
                    width: caseList.width
                    height: 28

                    readonly property bool selected: caseList.currentIndex === index

                    Rectangle {
                        anchors.fill: parent
                        color: {
                            if (!root.ctxOk)
                                return "transparent"
                            return row.selected ? theme.bg2 : "transparent"
                        }
                        Behavior on color {
                            ColorAnimation { duration: root.ctxOk ? theme.motionFast : 90; easing.type: Easing.OutCubic }
                        }
                    }

                    Rectangle {
                        id: dot
                        objectName: "testStatusDot"
                        width: 10
                        height: 10
                        radius: 5
                        anchors.left: parent.left
                        anchors.leftMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        color: root.statusColor(row.runStatus)
                        Behavior on color {
                            ColorAnimation { duration: root.ctxOk ? theme.motionFast : 90; easing.type: Easing.OutCubic }
                        }
                    }

                    Text {
                        anchors.left: dot.right
                        anchors.leftMargin: 8
                        anchors.right: parent.right
                        anchors.rightMargin: 6
                        anchors.verticalCenter: parent.verticalCenter
                        text: row.display
                        color: {
                            if (!root.ctxOk)
                                return "transparent"
                            return row.runStatus === 4 ? theme.text2 : theme.text0
                        }
                        font.pixelSize: 12
                        elide: Text.ElideRight
                    }

                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: caseList.currentIndex = row.index
                        onDoubleClicked: {
                            caseList.currentIndex = row.index
                            if (testBridge)
                                testBridge.requestEdit()
                        }
                    }
                }
            }

            Squircle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: root.ctxOk ? theme.bg0 : "transparent"
                radius: 3
                border.color: root.ctxOk ? theme.bg3 : "transparent"
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 4

                    Text {
                        Layout.fillWidth: true
                        text: root.ctxOk ? testBridge.detailStatusText : ""
                        color: root.ctxOk ? testBridge.detailStatusColor : "transparent"
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                    }

                    Text {
                        text: "输入"
                        color: root.ctxOk ? theme.text1 : "transparent"
                        font.pixelSize: 11
                    }
                    ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredHeight: 1
                        clip: true
                        TextArea {
                            width: parent.availableWidth
                            wrapMode: TextEdit.Wrap
                            readOnly: true
                            selectByMouse: true
                            text: root.ctxOk ? testBridge.inputText : ""
                            color: root.ctxOk ? theme.text0 : "transparent"
                            font.family: "Consolas"
                            font.pixelSize: 11
                            background: Rectangle { color: "transparent" }
                        }
                    }

                    Text {
                        text: "期望输出"
                        color: root.ctxOk ? theme.text1 : "transparent"
                        font.pixelSize: 11
                    }
                    ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredHeight: 1
                        clip: true
                        TextArea {
                            width: parent.availableWidth
                            wrapMode: TextEdit.Wrap
                            readOnly: true
                            selectByMouse: true
                            text: root.ctxOk ? testBridge.expectedText : ""
                            color: root.ctxOk ? theme.text0 : "transparent"
                            font.family: "Consolas"
                            font.pixelSize: 11
                            background: Rectangle { color: "transparent" }
                        }
                    }

                    Text {
                        text: "实际输出"
                        color: root.ctxOk ? theme.text1 : "transparent"
                        font.pixelSize: 11
                    }
                    ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredHeight: 1
                        clip: true
                        TextArea {
                            width: parent.availableWidth
                            wrapMode: TextEdit.Wrap
                            readOnly: true
                            selectByMouse: true
                            text: root.ctxOk ? testBridge.actualText : ""
                            color: root.ctxOk ? theme.text0 : "transparent"
                            font.family: "Consolas"
                            font.pixelSize: 11
                            background: Rectangle { color: "transparent" }
                        }
                    }
                }
            }
        }
    }
}
