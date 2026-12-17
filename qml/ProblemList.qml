import QtQuick
import AlgoIDE 1.0
import QtQuick.Controls.Basic
import QtQuick.Layouts

// 上下文：problemModel / problemBridge / theme
Rectangle {
    id: root
    readonly property bool ctxOk: theme != null && problemBridge != null
    readonly property int _rev: theme ? theme.revision : 0
    color: (_rev, ctxOk ? theme.bg1 : "#F4F4F2")

    function difficultyLabel(d) {
        const x = (d || "").toLowerCase()
        if (x === "easy") return "简单"
        if (x === "medium") return "中等"
        if (x === "hard") return "困难"
        return ""
    }
    function difficultyColor(d) {
        if (!root.ctxOk) return "#888888"
        const x = (d || "").toLowerCase()
        if (x === "easy") return theme.easy
        if (x === "medium") return theme.medium
        if (x === "hard") return theme.hard
        return theme.text1
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        anchors.bottomMargin: 0
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            Layout.preferredHeight: 28
            Layout.minimumHeight: 28
            Text {
                text: "题库"
                color: (root._rev, root.ctxOk ? theme.text0 : "#1A1A1A")
                font.pixelSize: 14
                font.bold: true
            }
            Item { Layout.fillWidth: true }
            AlgoButton {
                text: "刷新"
                flat: true
                uiTheme: theme
                toolTip: "重新拉取题目列表（离线时仍可用本地缓存）"
                onClicked: { if (problemBridge) problemBridge.refresh() }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 32
            Layout.minimumHeight: 32
            AlgoTextField {
                id: searchField
                Layout.fillWidth: true
                uiTheme: theme
                placeholderText: "搜索题号 / 中英文标题 / slug"
                text: root.ctxOk ? problemBridge.keyword : ""
                onTextEdited: function (t) {
                    if (problemBridge) problemBridge.keyword = t
                }
                onAccepted: list.forceActiveFocus()
            }
        }

        RowLayout {
            id: filterRow
            Layout.fillWidth: true
            Layout.preferredHeight: 32
            Layout.minimumHeight: 32
            spacing: 8
            AlgoComboBox {
                Layout.preferredWidth: 104
                uiTheme: theme
                model: ["全部难度", "简单", "中等", "困难"]
                currentIndex: root.ctxOk ? problemBridge.difficultyIndex : 0
                onActivated: function (i) {
                    if (problemBridge) problemBridge.difficultyIndex = i
                }
            }
            AlgoComboBox {
                Layout.fillWidth: true
                Layout.minimumWidth: 120
                uiTheme: theme
                model: root.ctxOk ? problemBridge.availableTags : ["全部标签"]
                currentIndex: root.ctxOk ? problemBridge.tagIndex : 0
                onActivated: function (i) {
                    if (problemBridge) problemBridge.tagIndex = i
                }
            }
            AlgoButton {
                text: "清空"
                flat: true
                uiTheme: theme
                toolTip: "清空关键词、难度和标签筛选"
                onClicked: {
                    if (problemBridge) problemBridge.clearFilters()
                    searchField.forceActiveFocus()
                }
            }
        }

        Text {
            visible: root.ctxOk && problemBridge.progressVisible
            text: root.ctxOk ? problemBridge.progressText : ""
            color: root.ctxOk ? theme.text2 : "#888888"
            font.pixelSize: 11
            Layout.fillWidth: true
            elide: Text.ElideRight
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: problemModel
            boundsBehavior: Flickable.StopAtBounds
            pixelAligned: true
            reuseItems: true
            cacheBuffer: 240
            maximumFlickVelocity: 2500
            flickDeceleration: 2500
            focus: true
            activeFocusOnTab: true
            keyNavigationWraps: false
            highlightFollowsCurrentItem: true

            function activateCurrent() {
                if (currentIndex >= 0 && currentItem && problemBridge)
                    problemBridge.select(currentItem.titleSlug)
            }
            onCountChanged: {
                if (count <= 0) currentIndex = -1
                else if (currentIndex < 0 || currentIndex >= count) currentIndex = 0
            }
            Keys.onUpPressed: function (event) {
                if (currentIndex > 0) --currentIndex
                event.accepted = true
            }
            Keys.onDownPressed: function (event) {
                if (currentIndex < count - 1) ++currentIndex
                event.accepted = true
            }
            Keys.onReturnPressed: function (event) {
                activateCurrent()
                event.accepted = true
            }
            Keys.onEnterPressed: function (event) {
                activateCurrent()
                event.accepted = true
            }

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
                        if (!root.ctxOk) return "transparent"
                        return vbar.pressed || vbar.hovered ? theme.scrollHandleHover : theme.scrollHandle
                    }
                }
            }

            delegate: Item {
                id: del
                required property string titleSlug
                required property string frontendId
                required property string translatedTitle
                required property string difficulty
                required property string status
                required property bool paidOnly
                required property int index

                width: list.width
                height: 40
                readonly property bool selected: list.currentIndex === del.index
                readonly property bool ac: (del.status || "").toUpperCase() === "AC"
                Accessible.role: Accessible.ListItem
                Accessible.name: del.frontendId + " " + del.translatedTitle +
                                 (del.paidOnly ? "，会员题，将在官方页面打开" : "")
                Accessible.focusable: true

                Squircle {
                    anchors.fill: parent
                    radius: 4
                    color: {
                        if (!root.ctxOk) return "transparent"
                        if (del.selected) return theme.bg2
                        return delMouse.containsMouse ? theme.bg2 : "transparent"
                    }
                    Behavior on color {
                        ColorAnimation { duration: root.ctxOk ? theme.motionFast : 90; easing.type: Easing.OutCubic }
                    }

                    Squircle {
                        objectName: "problemSelectionIndicator"
                        width: 3
                        height: parent.height - 8
                        anchors.verticalCenter: parent.verticalCenter
                        radius: 1
                        color: root.ctxOk ? theme.lineAccent : "transparent"
                        opacity: del.selected ? 1 : 0
                        // 保留几何，只淡入选中指示，不让题库行随选择发生位移。
                        Behavior on opacity {
                            NumberAnimation { duration: root.ctxOk ? theme.motionFast : 90; easing.type: Easing.OutCubic }
                        }
                    }

                    Text {
                        x: 10
                        width: 40
                        anchors.verticalCenter: parent.verticalCenter
                        text: del.frontendId
                        color: root.ctxOk ? theme.text2 : "transparent"
                        font.pixelSize: 12
                        elide: Text.ElideRight
                    }
                    Text {
                        x: 54
                        width: parent.width - 54 - 112
                        anchors.verticalCenter: parent.verticalCenter
                        text: del.translatedTitle
                        color: root.ctxOk ? theme.text0 : "transparent"
                        font.pixelSize: 13
                        elide: Text.ElideRight
                    }
                    Text {
                        visible: del.paidOnly
                        anchors.right: parent.right
                        anchors.rightMargin: 74
                        width: 28
                        anchors.verticalCenter: parent.verticalCenter
                        horizontalAlignment: Text.AlignHCenter
                        text: "VIP"
                        color: root.ctxOk ? theme.medium : "#9A6700"
                        font.pixelSize: 10
                        font.bold: true
                    }
                    Text {
                        anchors.right: parent.right
                        anchors.rightMargin: 28
                        width: 40
                        anchors.verticalCenter: parent.verticalCenter
                        horizontalAlignment: Text.AlignRight
                        text: root.difficultyLabel(del.difficulty)
                        color: root.difficultyColor(del.difficulty)
                        font.pixelSize: 12
                    }
                    Text {
                        anchors.right: parent.right
                        anchors.rightMargin: 8
                        width: 16
                        anchors.verticalCenter: parent.verticalCenter
                        horizontalAlignment: Text.AlignHCenter
                        text: del.ac ? "✓" : ""
                        color: root.ctxOk ? theme.easy : "transparent"
                        font.pixelSize: 13
                        font.bold: true
                    }

                    MouseArea {
                        id: delMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (!problemBridge) return
                            list.currentIndex = del.index
                            problemBridge.select(del.titleSlug)
                        }
                    }
                }
            }
        }

        Column {
            anchors.centerIn: list
            width: Math.max(180, list.width - 32)
            spacing: 10
            visible: list.count === 0
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: "未找到匹配题目\n试试清空关键词、难度或标签筛选"
                color: root.ctxOk ? theme.text2 : "#888888"
                font.pixelSize: 13
                lineHeight: 1.4
            }
            AlgoButton {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "清空筛选"
                primary: true
                uiTheme: theme
                onClicked: {
                    if (problemBridge) problemBridge.clearFilters()
                    searchField.forceActiveFocus()
                }
            }
        }
    }
}
