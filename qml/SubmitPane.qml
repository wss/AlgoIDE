import QtQuick
import AlgoIDE 1.0
import QtQuick.Controls.Basic
import QtQuick.Layouts

// 上下文：historyModel / submitBridge / theme
Rectangle {
    id: root
    readonly property bool ctxOk: theme != null && historyModel != null && submitBridge != null
    color: ctxOk ? theme.bg1 : "transparent"

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 4
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            Layout.preferredHeight: 32
            Layout.minimumHeight: 32
            spacing: 10
            AlgoButton {
                text: root.ctxOk ? submitBridge.submitLabel : "提交"
                primary: true
                uiTheme: theme
                toolTip: "提交到 OJ 判题（Ctrl+Enter）"
                enabled: root.ctxOk && submitBridge.submitEnabled
                onClicked: { if (submitBridge) submitBridge.requestSubmit() }
            }
            AlgoCheckBox {
                text: "提交前先跑本地测试"
                uiTheme: theme
                checked: root.ctxOk ? submitBridge.autoTestEnabled : true
                onToggled: function (c) { if (submitBridge) submitBridge.autoTestEnabled = c }
            }
            Item { Layout.fillWidth: true }
        }

        Text {
            Layout.fillWidth: true
            Layout.fillHeight: false
            text: root.ctxOk ? submitBridge.statusText : ""
            color: root.ctxOk ? submitBridge.statusColor : "#cccccc"
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }

        Squircle {
            Layout.fillWidth: true
            visible: root.ctxOk && submitBridge.errorVisible
            color: root.ctxOk ? theme.bg2 : "transparent"
            border.color: root.ctxOk ? theme.hard : "transparent"
            border.width: 1
            radius: 3
            implicitHeight: errLabel.implicitHeight + 12

            Text {
                id: errLabel
                anchors.fill: parent
                anchors.margins: 6
                text: root.ctxOk ? submitBridge.errorText : ""
                color: root.ctxOk ? theme.hard : "transparent"
                font.pixelSize: 12
                wrapMode: Text.WordWrap
            }
        }

        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: 2
            clip: true
            TextArea {
                id: detailArea
                width: parent.availableWidth
                wrapMode: TextEdit.Wrap
                readOnly: true
                selectByMouse: true
                text: root.ctxOk ? submitBridge.detailText : ""
                color: root.ctxOk ? theme.text0 : "transparent"
                font.family: "Consolas"
                font.pixelSize: 11
                placeholderText: "尚未提交。提交后在此显示判题状态、通过用例、耗时与失败输出。"
                placeholderTextColor: root.ctxOk ? theme.text2 : "transparent"
                background: Squircle {
                    color: root.ctxOk ? theme.bg0 : "transparent"
                    border.color: root.ctxOk ? theme.bg3 : "transparent"
                    border.width: 1
                    radius: 3
                }
            }
        }

        Text {
            text: "提交历史"
            color: root.ctxOk ? theme.text1 : "transparent"
            font.pixelSize: 12
        }

        ListView {
            id: historyList
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: 3
            clip: true
            model: root.ctxOk ? historyModel : null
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

            delegate: Item {
                id: histRow
                required property int index
                required property string display
                required property int recordId
                width: historyList.width
                height: 28

                readonly property bool selected: historyList.currentIndex === index

                Rectangle {
                    anchors.fill: parent
                    color: {
                        if (!root.ctxOk)
                            return "transparent"
                        return histRow.selected ? theme.bg2 : "transparent"
                    }
                }

                Text {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    verticalAlignment: Text.AlignVCenter
                    text: histRow.display
                    color: root.ctxOk ? theme.text0 : "transparent"
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }

                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        historyList.currentIndex = histRow.index
                        if (submitBridge)
                            submitBridge.activateHistory(histRow.recordId)
                    }
                }
            }
        }
    }
}
