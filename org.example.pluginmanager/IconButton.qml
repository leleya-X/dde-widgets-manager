// SPDX-License-Identifier: MIT
// 对照 dde-clipboard IconButton：圆角矩形底色 + 居中文字
import QtQuick
import org.deepin.dtk 1.0 as D

Rectangle {
    id: btn

    property string text: ""
    property int backOpacity: 0      // >0 时使用 Base 色底色（对应 setBackOpacity）
    property bool hovered: false
    signal clicked()

    readonly property color baseColor: D.DTK.palette.base
    readonly property color textColor: D.DTK.palette.windowText

    radius: 8
    implicitWidth: label.implicitWidth + 20
    implicitHeight: 36
    color: {
        if (backOpacity > 0) {
            return Qt.rgba(baseColor.r, baseColor.g, baseColor.b,
                           (hovered ? backOpacity : backOpacity / 2) / 255)
        }
        return Qt.rgba(textColor.r, textColor.g, textColor.b, (hovered ? 50 : 20) / 255)
    }

    D.Label {
        id: label
        anchors.centerIn: parent
        text: btn.text
        font: D.DTK.fontManager.t8
        color: btn.textColor
    }

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        onEntered: btn.hovered = true
        onExited: btn.hovered = false
        onClicked: btn.clicked()
    }
}
