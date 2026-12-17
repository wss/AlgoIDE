import QtQuick
import AlgoIDE 1.0
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: root
    property int value: 0
    property int from: 0
    property int to: 100
    property string suffix: ""
    property var uiTheme: null
    property bool enabled: true
    signal valueModified(int value)

    implicitWidth: 140
    implicitHeight: 32
    Layout.minimumHeight: 32
    Layout.preferredHeight: 32
    Layout.fillWidth: true

    readonly property bool ctxOk: uiTheme != null
    readonly property int _rev: uiTheme ? uiTheme.revision : 0
    readonly property color fill: (_rev, ctxOk ? uiTheme.bg0 : "#F4F4F2")
    readonly property color ink: (_rev, ctxOk ? uiTheme.text0 : "#1A1A1A")
    readonly property color muted: (_rev, ctxOk ? uiTheme.text1 : "#5A5A54")
    readonly property color stroke: (_rev, ctxOk ? uiTheme.bg3 : "#D8D8D4")
    readonly property color accent: (_rev, ctxOk ? uiTheme.lineAccent : "#1A8FD6")
    readonly property color panel: (_rev, ctxOk ? uiTheme.bg1 : "#FAFAF8")
    readonly property color hover: (_rev, ctxOk ? uiTheme.bg2 : "#FFFFFF")
    readonly property color press: (_rev, ctxOk ? uiTheme.bg3 : "#E8E8E4")

    SpinBox {
        id: spin
        anchors.fill: parent
        from: root.from
        to: root.to
        value: root.value
        enabled: root.enabled
        editable: true
        font.pixelSize: 12
        textFromValue: function (v) { return v + root.suffix }
        valueFromText: function (t) {
            const n = parseInt(String(t).replace(/[^\d-]/g, ""), 10)
            return isNaN(n) ? root.value : n
        }
        onValueModified: {
            root.value = value
            root.valueModified(value)
        }

        background: Squircle {
            radius: 5
            color: root.fill
            border.width: 1
            border.color: spin.activeFocus ? root.accent : root.stroke
            Behavior on border.color { ColorAnimation { duration: root.ctxOk ? uiTheme.motionFast : 90 } }
        }
        contentItem: TextInput {
            text: spin.textFromValue(spin.value, spin.locale)
            font: spin.font
            color: root.ink
            selectionColor: root.ctxOk ? uiTheme.bg3 : "#D8D8D4"
            selectedTextColor: root.ink
            horizontalAlignment: Qt.AlignHCenter
            verticalAlignment: Qt.AlignVCenter
            readOnly: !spin.editable
            validator: spin.validator
            inputMethodHints: Qt.ImhFormattedNumbersOnly
        }
        up.indicator: Squircle {
            x: parent.width - width - 1
            y: 1
            height: parent.height / 2 - 1
            width: 22
            radius: 4
            color: spin.up.pressed ? root.press : (spin.up.hovered ? root.hover : root.panel)
            Text {
                anchors.centerIn: parent
                text: "▴"
                color: root.muted
                font.pixelSize: 9
            }
        }
        down.indicator: Squircle {
            x: parent.width - width - 1
            y: parent.height / 2
            height: parent.height / 2 - 1
            width: 22
            radius: 4
            color: spin.down.pressed ? root.press : (spin.down.hovered ? root.hover : root.panel)
            Text {
                anchors.centerIn: parent
                text: "▾"
                color: root.muted
                font.pixelSize: 9
            }
        }
    }

    Binding {
        target: spin
        property: "value"
        value: root.value
    }
}
