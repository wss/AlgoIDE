import QtQuick
import AlgoIDE 1.0
import QtQuick.Controls.Basic
import QtQuick.Layouts

// 上下文：debugBridge / stackModel / localsModel / watchModel / theme
Rectangle {
    id: root
    readonly property bool ctxOk: theme != null && debugBridge != null
    color: ctxOk ? theme.bg1 : "transparent"

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            Layout.preferredHeight: 32
            Layout.minimumHeight: 32
            spacing: 6
            AlgoButton { text: "开始调试"; uiTheme: theme; enabled: root.ctxOk && debugBridge.startEnabled; primary: true; toolTip: "开始调试（F5）"; onClicked: debugBridge.start() }
            AlgoButton { text: "继续"; uiTheme: theme; enabled: root.ctxOk && debugBridge.continueEnabled; toolTip: "继续运行"; onClicked: debugBridge.cont() }
            AlgoButton { text: "暂停"; uiTheme: theme; enabled: root.ctxOk && debugBridge.pauseEnabled; toolTip: "暂停"; onClicked: debugBridge.pause() }
            AlgoButton { text: "单步"; uiTheme: theme; enabled: root.ctxOk && debugBridge.stepEnabled; toolTip: "单步跳过"; onClicked: debugBridge.stepOver() }
            AlgoButton { text: "步入"; uiTheme: theme; enabled: root.ctxOk && debugBridge.stepEnabled; toolTip: "步入"; onClicked: debugBridge.stepInto() }
            AlgoButton { text: "步出"; uiTheme: theme; enabled: root.ctxOk && debugBridge.stepEnabled; toolTip: "步出"; onClicked: debugBridge.stepOut() }
            AlgoButton { text: "停止"; uiTheme: theme; enabled: root.ctxOk && debugBridge.stopEnabled; toolTip: "停止调试"; onClicked: debugBridge.stop() }
            Item { Layout.fillWidth: true }
        }

        Text {
            Layout.fillWidth: true
            Layout.fillHeight: false
            text: root.ctxOk ? debugBridge.statusText : ""
            color: root.ctxOk ? theme.text1 : "#cccccc"
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 8

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Text { text: "调用栈"; color: root.ctxOk ? theme.text1 : "transparent"; font.pixelSize: 11 }
                ListView {
                    id: stackList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: stackModel
                    delegate: Item {
                        required property int index
                        required property string display
                        required property int level
                        width: stackList.width
                        height: 28
                        Squircle {
                            anchors.fill: parent
                            radius: 3
                            color: stackList.currentIndex === index && root.ctxOk ? theme.bg2 : "transparent"
                        }
                        Text {
                            anchors.fill: parent
                            anchors.margins: 6
                            text: display
                            color: root.ctxOk ? theme.text0 : "transparent"
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            verticalAlignment: Text.AlignVCenter
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                stackList.currentIndex = index
                                if (debugBridge) debugBridge.selectFrame(level)
                            }
                        }
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Text { text: "局部变量"; color: root.ctxOk ? theme.text1 : "transparent"; font.pixelSize: 11 }
                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: localsModel
                    delegate: Text {
                        required property string display
                        width: ListView.view.width
                        text: display
                        wrapMode: Text.WrapAnywhere
                        color: root.ctxOk ? theme.text0 : "transparent"
                        font.family: "Consolas"
                        font.pixelSize: 11
                        leftPadding: 6
                        rightPadding: 6
                        topPadding: 4
                        bottomPadding: 4
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Text { text: "监视"; color: root.ctxOk ? theme.text1 : "transparent"; font.pixelSize: 11 }
                ListView {
                    id: watchList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: watchModel
                    delegate: Item {
                        required property int index
                        required property string display
                        width: watchList.width
                        height: Math.max(28, label.implicitHeight + 8)
                        Text {
                            id: label
                            anchors.fill: parent
                            anchors.margins: 6
                            text: display
                            wrapMode: Text.WrapAnywhere
                            color: root.ctxOk ? theme.text0 : "transparent"
                            font.family: "Consolas"
                            font.pixelSize: 11
                        }
                        MouseArea {
                            anchors.fill: parent
                            onDoubleClicked: { if (debugBridge) debugBridge.removeWatch(index) }
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            Layout.preferredHeight: 32
            Layout.minimumHeight: 32
            spacing: 8
            AlgoTextField {
                Layout.fillWidth: true
                uiTheme: theme
                placeholderText: "监视表达式，如 nums.size()"
                text: root.ctxOk ? debugBridge.watchDraft : ""
                onTextEdited: function (t) { if (debugBridge) debugBridge.watchDraft = t }
                onAccepted: { if (debugBridge) debugBridge.addWatch() }
            }
            AlgoButton {
                text: "添加监视"
                uiTheme: theme
                toolTip: "添加监视表达式"
                onClicked: { if (debugBridge) debugBridge.addWatch() }
            }
        }
    }
}
