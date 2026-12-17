import QtQuick
import AlgoIDE 1.0
import QtQuick.Controls.Basic

// 上下文：detailModel / detailActions / theme（C++ setContextProperty）
Rectangle {
    id: root
    readonly property bool ctxOk: theme != null && detailModel != null
    color: ctxOk ? theme.bg1 : "transparent"

    Column {
        id: chrome
        visible: root.ctxOk
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 12
        anchors.bottomMargin: 0
        spacing: 8

        Text {
            text: "题目"
            color: root.ctxOk ? theme.text1 : "transparent"
            font.pixelSize: 12
            font.bold: true
        }

        Row {
            width: parent.width
            spacing: 12

            Text {
                id: titleText
                width: Math.max(40, parent.width - diffText.implicitWidth - 12)
                text: root.ctxOk && detailModel.hasDetail ? detailModel.titleLine : "AlgoIDE"
                color: root.ctxOk ? theme.text0 : "transparent"
                font.pixelSize: 16
                font.bold: true
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
            }
            Text {
                id: diffText
                anchors.top: parent.top
                text: root.ctxOk && detailModel.hasDetail ? detailModel.difficultyLabel : ""
                color: root.ctxOk ? detailModel.difficultyColor : "transparent"
                font.pixelSize: 13
                font.bold: true
                visible: root.ctxOk && detailModel.hasDetail && text.length > 0
            }
        }
    }

    Text {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: chrome.bottom
        anchors.margins: 12
        visible: root.ctxOk && !detailModel.hasDetail
        text: root.ctxOk ? detailModel.emptyHint : ""
        color: root.ctxOk ? theme.text2 : "transparent"
        font.pixelSize: 15
        wrapMode: Text.Wrap
    }

    Flickable {
        id: flick
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: chrome.bottom
        anchors.bottom: parent.bottom
        anchors.leftMargin: 12
        anchors.rightMargin: 4
        anchors.topMargin: 8
        anchors.bottomMargin: 8
        visible: root.ctxOk && detailModel.hasDetail
        clip: true
        contentWidth: width
        contentHeight: bodyCol.height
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

        Column {
            id: bodyCol
            width: flick.width - 8
            spacing: 10

            Flow {
                width: parent.width
                spacing: 6
                visible: root.ctxOk && detailModel.tags.length > 0

                Repeater {
                    model: root.ctxOk ? detailModel.tags : []
                    delegate: Squircle {
                        required property var modelData
                        height: 24
                        width: chipText.implicitWidth + 16
                        radius: 4
                        color: root.ctxOk ? theme.bg2 : "#EEEEEA"
                        border.color: root.ctxOk ? theme.bg3 : "#D8D8D4"
                        border.width: 1
                        Text {
                            id: chipText
                            anchors.centerIn: parent
                            text: modelData
                            color: root.ctxOk ? theme.text1 : "#5A5A54"
                            font.pixelSize: 11
                        }
                    }
                }
            }

            Text {
                width: parent.width
                wrapMode: Text.Wrap
                textFormat: Text.RichText
                color: root.ctxOk ? theme.text0 : "transparent"
                text: root.ctxOk ? detailModel.descriptionHtml : ""
                onLinkActivated: (link) => {
                    if (typeof detailActions !== "undefined") detailActions.openExternalLink(link)
                }
            }

            Column {
                width: parent.width
                spacing: 8
                visible: root.ctxOk && detailModel.examples.length > 0

                Text {
                    text: "示例"
                    color: root.ctxOk ? theme.text1 : "transparent"
                    font.pixelSize: 13
                    font.bold: true
                }

                Repeater {
                    model: root.ctxOk ? detailModel.examples : []

                    delegate: Column {
                        required property var modelData
                        required property int index
                        width: bodyCol.width
                        spacing: 4

                        Text {
                            visible: root.ctxOk && detailModel.examples.length > 1
                            text: "示例 " + (index + 1)
                            color: root.ctxOk ? theme.text1 : "transparent"
                            font.pixelSize: 12
                        }
                        Text {
                            visible: (modelData.input || "").length > 0
                            text: "输入"
                            color: root.ctxOk ? theme.text1 : "transparent"
                            font.pixelSize: 12
                        }
                        Squircle {
                            visible: (modelData.input || "").length > 0
                            width: parent.width
                            height: inText.implicitHeight + 20
                            color: root.ctxOk ? theme.bg2 : "transparent"
                            border.color: root.ctxOk ? theme.bg3 : "transparent"
                            border.width: 1
                            radius: 4
                            Text {
                                id: inText
                                anchors.fill: parent
                                anchors.margins: 10
                                text: modelData.input || ""
                                color: root.ctxOk ? theme.text0 : "transparent"
                                font.family: "Consolas"
                                font.pixelSize: 12
                                wrapMode: Text.Wrap
                            }
                        }
                        Text {
                            visible: (modelData.output || "").length > 0
                            text: "输出"
                            color: root.ctxOk ? theme.text1 : "transparent"
                            font.pixelSize: 12
                        }
                        Squircle {
                            visible: (modelData.output || "").length > 0
                            width: parent.width
                            height: outText.implicitHeight + 20
                            color: root.ctxOk ? theme.bg2 : "transparent"
                            border.color: root.ctxOk ? theme.bg3 : "transparent"
                            border.width: 1
                            radius: 4
                            Text {
                                id: outText
                                anchors.fill: parent
                                anchors.margins: 10
                                text: modelData.output || ""
                                color: root.ctxOk ? theme.text0 : "transparent"
                                font.family: "Consolas"
                                font.pixelSize: 12
                                wrapMode: Text.Wrap
                            }
                        }
                        Flow {
                            width: parent.width
                            spacing: 4
                            visible: (modelData.input || "").trim().length > 0

                            AlgoButton {
                                objectName: "copyExampleButton"
                                property int exampleIndex: index
                                text: "复制输入"
                                enabled: (modelData.input || "").trim().length > 0
                                flat: true
                                uiTheme: theme
                                toolTip: "复制本组示例输入到剪贴板"
                                onClicked: detailActions.copyExampleInput(exampleIndex)
                            }
                            AlgoButton {
                                objectName: "fillExampleButton"
                                property int exampleIndex: index
                                text: "填入输入"
                                enabled: (modelData.input || "").trim().length > 0
                                flat: true
                                uiTheme: theme
                                toolTip: "输入框为空时填入本组示例，不覆盖已有内容"
                                onClicked: detailActions.fillExampleInput(exampleIndex)
                            }
                            AlgoButton {
                                objectName: "addExampleCaseButton"
                                property int exampleIndex: index
                                text: "添加为用例"
                                enabled: (modelData.input || "").trim().length > 0
                                flat: true
                                uiTheme: theme
                                toolTip: "把本组输入与期望输出保存为启用的自定义用例"
                                onClicked: detailActions.addExampleCase(exampleIndex)
                            }
                        }
                    }
                }
            }

            Column {
                width: parent.width
                spacing: 6
                visible: root.ctxOk && detailModel.cppTemplate.length > 0

                Text {
                    text: "C++ 模板"
                    color: root.ctxOk ? theme.text1 : "transparent"
                    font.pixelSize: 13
                    font.bold: true
                }
                Squircle {
                    width: parent.width
                    height: tplText.implicitHeight + 20
                    color: root.ctxOk ? theme.bg2 : "transparent"
                    border.color: root.ctxOk ? theme.bg3 : "transparent"
                    border.width: 1
                    radius: 4
                    Text {
                        id: tplText
                        anchors.fill: parent
                        anchors.margins: 10
                        text: root.ctxOk ? detailModel.cppTemplate : ""
                        color: root.ctxOk ? theme.text0 : "transparent"
                        font.family: "Consolas"
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                    }
                }
            }
        }
    }
}
