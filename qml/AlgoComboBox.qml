import QtQuick
import AlgoIDE 1.0
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: root
    property var model: []
    property int currentIndex: 0
    property var uiTheme: null
    property bool enabled: true
    signal activated(int index)

    implicitWidth: 120
    implicitHeight: 32
    Layout.minimumHeight: 32
    Layout.preferredHeight: 32
    Layout.preferredWidth: implicitWidth
    Layout.minimumWidth: 100

    readonly property bool ctxOk: uiTheme != null
    readonly property int _rev: uiTheme ? uiTheme.revision : 0
    readonly property color fill: ctxOk ? (enabled ? uiTheme.bg0 : uiTheme.bg2) : "#F4F4F2"
    readonly property color ink: ctxOk ? (enabled ? uiTheme.text0 : uiTheme.text2) : "#1A1A1A"
    readonly property color muted: ctxOk ? uiTheme.text1 : "#5A5A54"
    readonly property color stroke: ctxOk ? uiTheme.bg3 : "#D8D8D4"
    readonly property color accent: ctxOk ? uiTheme.lineAccent : "#1A8FD6"
    readonly property color panel: ctxOk ? uiTheme.bg1 : "#FAFAF8"
    readonly property color hover: ctxOk ? uiTheme.bg2 : "#FFFFFF"

    ComboBox {
        id: box
        objectName: "comboBox"
        anchors.fill: parent
        model: root.model
        currentIndex: root.currentIndex
        enabled: root.enabled
        activeFocusOnTab: root.enabled
        Accessible.role: Accessible.ComboBox
        Accessible.name: displayText
        Accessible.focusable: root.enabled
        font.pixelSize: 12
        palette.window: root.fill
        palette.base: root.fill
        palette.text: root.ink
        palette.button: root.fill
        palette.buttonText: root.ink
        onActivated: function (i) {
            root.currentIndex = i
            root.activated(i)
        }

        background: Squircle {
            radius: 5
            color: root.fill
            border.width: 1
            border.color: box.activeFocus ? root.accent : (box.hovered || box.down ? root.accent : root.stroke)
            Behavior on border.color {
                ColorAnimation { duration: root.ctxOk ? uiTheme.motionFast : 90; easing.type: Easing.OutCubic }
            }
            Behavior on color {
                ColorAnimation { duration: root.ctxOk ? uiTheme.motionFast : 90; easing.type: Easing.OutCubic }
            }
        }
        contentItem: Text {
            leftPadding: 8
            rightPadding: box.indicator.width + 8
            text: box.displayText
            font: box.font
            color: root.ink
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        indicator: Text {
            x: box.width - width - 8
            y: (box.height - height) / 2
            text: "▾"
            color: root.muted
            font.pixelSize: 10
            rotation: box.popup.visible ? 180 : 0
            Behavior on rotation {
                NumberAnimation { duration: root.ctxOk ? uiTheme.motionFast : 90; easing.type: Easing.OutCubic }
            }
        }
        popup: Popup {
            objectName: "comboPopup"
            y: box.height + 2
            width: Math.max(box.width, 120)
            implicitHeight: Math.min(240, contentItem.implicitHeight + 12)
            padding: 6
            enter: Transition {
                NumberAnimation { property: "opacity"; from: 0; to: 1; duration: root.ctxOk ? uiTheme.motionFast : 90; easing.type: Easing.OutCubic }
            }
            exit: Transition {
                NumberAnimation { property: "opacity"; from: 1; to: 0; duration: root.ctxOk ? uiTheme.motionFast : 90; easing.type: Easing.OutCubic }
            }
            background: Squircle {
                radius: 8
                color: root.panel
                border.color: root.stroke
                border.width: 1
            }
            contentItem: ListView {
                clip: true
                implicitHeight: contentHeight
                model: box.popup.visible ? box.delegateModel : null
                currentIndex: box.highlightedIndex
                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                }
            }
        }
        delegate: ItemDelegate {
            width: ListView.view ? ListView.view.width : box.width
            height: 28
            required property int index
            required property var modelData
            highlighted: box.highlightedIndex === index
            contentItem: Text {
                text: modelData
                color: root.ink
                font.pixelSize: 12
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
            }
            background: Squircle {
                color: parent.highlighted ? root.hover : "transparent"
                radius: 5
            }
        }
    }

    Binding {
        target: box
        property: "currentIndex"
        value: root.currentIndex
    }
}
