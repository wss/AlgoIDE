import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// 上下文：settingsBridge / theme
Rectangle {
    id: root
    readonly property bool ctxOk: theme != null && settingsBridge != null
    color: ctxOk ? theme.bg1 : "transparent"

    function rowLabel(t) {
        return t
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 10

        Text {
            text: "设置"
            color: root.ctxOk ? theme.text0 : "transparent"
            font.pixelSize: 16
            font.bold: true
        }

        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            ScrollBar.vertical.policy: ScrollBar.AsNeeded

            GridLayout {
                width: parent.availableWidth
                columns: 2
                columnSpacing: 12
                rowSpacing: 10

                Text { text: "自动保存间隔"; color: root.ctxOk ? theme.text1 : "transparent"; font.pixelSize: 12 }
                AlgoSpinBox {
                    Layout.fillWidth: true
                    uiTheme: root.ctxOk ? theme : null
                    from: 30; to: 600; suffix: " 秒"
                    value: root.ctxOk ? settingsBridge.autosaveSec : 60
                    onValueModified: function (v) { if (settingsBridge) settingsBridge.autosaveSec = v }
                }

                Text { text: "本地运行超时"; color: root.ctxOk ? theme.text1 : "transparent"; font.pixelSize: 12 }
                AlgoSpinBox {
                    Layout.fillWidth: true
                    uiTheme: root.ctxOk ? theme : null
                    from: 1; to: 120; suffix: " 秒"
                    value: root.ctxOk ? settingsBridge.runTimeoutSec : 15
                    onValueModified: function (v) { if (settingsBridge) settingsBridge.runTimeoutSec = v }
                }

                Text { text: "编译超时"; color: root.ctxOk ? theme.text1 : "transparent"; font.pixelSize: 12 }
                AlgoSpinBox {
                    Layout.fillWidth: true
                    uiTheme: root.ctxOk ? theme : null
                    from: 5; to: 120; suffix: " 秒"
                    value: root.ctxOk ? settingsBridge.compileTimeoutSec : 30
                    onValueModified: function (v) { if (settingsBridge) settingsBridge.compileTimeoutSec = v }
                }

                Text { text: "判题首轮轮询"; color: root.ctxOk ? theme.text1 : "transparent"; font.pixelSize: 12 }
                AlgoSpinBox {
                    Layout.fillWidth: true
                    uiTheme: root.ctxOk ? theme : null
                    from: 1; to: 30; suffix: " 秒"
                    value: root.ctxOk ? settingsBridge.judgeFastSec : 2
                    onValueModified: function (v) { if (settingsBridge) settingsBridge.judgeFastSec = v }
                }

                Text { text: "判题慢轮询间隔"; color: root.ctxOk ? theme.text1 : "transparent"; font.pixelSize: 12 }
                AlgoSpinBox {
                    Layout.fillWidth: true
                    uiTheme: root.ctxOk ? theme : null
                    from: 10; to: 300; suffix: " 秒"
                    value: root.ctxOk ? settingsBridge.judgeIntervalSec : 60
                    onValueModified: function (v) { if (settingsBridge) settingsBridge.judgeIntervalSec = v }
                }

                Text { text: "判题兜底轮询次数"; color: root.ctxOk ? theme.text1 : "transparent"; font.pixelSize: 12 }
                AlgoSpinBox {
                    Layout.fillWidth: true
                    uiTheme: root.ctxOk ? theme : null
                    from: 1; to: 10; suffix: " 次"
                    value: root.ctxOk ? settingsBridge.judgeRetries : 5
                    onValueModified: function (v) { if (settingsBridge) settingsBridge.judgeRetries = v }
                }

                Text { text: "题库缓存新鲜度"; color: root.ctxOk ? theme.text1 : "transparent"; font.pixelSize: 12 }
                AlgoSpinBox {
                    Layout.fillWidth: true
                    uiTheme: root.ctxOk ? theme : null
                    from: 1; to: 168; suffix: " 小时"
                    value: root.ctxOk ? settingsBridge.freshnessHours : 24
                    onValueModified: function (v) { if (settingsBridge) settingsBridge.freshnessHours = v }
                }

                Text { text: "主题"; color: root.ctxOk ? theme.text1 : "transparent"; font.pixelSize: 12 }
                Row {
                    spacing: 16
                    AlgoRadio {
                        text: "深色（默认）"
                        uiTheme: root.ctxOk ? theme : null
                        checked: root.ctxOk ? settingsBridge.darkTheme : true
                        onClicked: { if (settingsBridge) settingsBridge.darkTheme = true }
                    }
                    AlgoRadio {
                        text: "浅色"
                        uiTheme: root.ctxOk ? theme : null
                        checked: root.ctxOk ? !settingsBridge.darkTheme : false
                        onClicked: { if (settingsBridge) settingsBridge.darkTheme = false }
                    }
                }

                Text { text: "界面字体大小"; color: root.ctxOk ? theme.text1 : "transparent"; font.pixelSize: 12 }
                AlgoSpinBox {
                    Layout.fillWidth: true
                    uiTheme: root.ctxOk ? theme : null
                    from: 8; to: 16; suffix: " pt"
                    value: root.ctxOk ? settingsBridge.ideFontPt : 10
                    onValueModified: function (v) { if (settingsBridge) settingsBridge.ideFontPt = v }
                }

                Text { text: "编辑器字体大小"; color: root.ctxOk ? theme.text1 : "transparent"; font.pixelSize: 12 }
                AlgoSpinBox {
                    Layout.fillWidth: true
                    uiTheme: root.ctxOk ? theme : null
                    from: 10; to: 24; suffix: " pt"
                    value: root.ctxOk ? settingsBridge.editorFontPt : 12
                    onValueModified: function (v) { if (settingsBridge) settingsBridge.editorFontPt = v }
                }

                Text { text: "编辑器正文颜色"; color: root.ctxOk ? theme.text1 : "transparent"; font.pixelSize: 12 }
                Row {
                    spacing: 10
                    AlgoCheckBox {
                        text: "跟随主题"
                        uiTheme: root.ctxOk ? theme : null
                        checked: root.ctxOk ? settingsBridge.editorFgFollow : true
                        onToggled: function (c) { if (settingsBridge) settingsBridge.editorFgFollow = c }
                    }
                    AlgoButton {
                        text: root.ctxOk ? settingsBridge.editorFgName : "选择颜色…"
                        uiTheme: root.ctxOk ? theme : null
                        enabled: root.ctxOk && !settingsBridge.editorFgFollow
                        onClicked: { if (settingsBridge) settingsBridge.pickEditorFg() }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            spacing: 8
            AlgoButton {
                text: "打开日志目录"
                uiTheme: theme
                toolTip: "打开应用日志目录"
                onClicked: { if (settingsBridge) settingsBridge.openLogs() }
            }
            Item { Layout.fillWidth: true }
            AlgoButton {
                text: "取消"
                uiTheme: theme
                onClicked: { if (settingsBridge) settingsBridge.reject() }
            }
            AlgoButton {
                text: "确定"
                primary: true
                uiTheme: theme
                toolTip: "保存设置并关闭"
                onClicked: { if (settingsBridge) settingsBridge.accept() }
            }
        }
    }
}
