// SPDX-License-Identifier: MIT
// 单条插件卡片：尺寸/层级/透明度严格对照 dde-clipboard ItemWidget
//   - 卡片圆角 8；背景 Base alpha 80(常态)/200(悬停)
//   - 标题区高 36，底色 Base alpha 80；左右边距 10
//   - 内容区左右边距 21，居中
//   - 状态栏高 30，居中，T8
// DConfig 绑定：name=org.deepin.dde.shell, subpath=/<pluginId>, key=enable
import QtQuick
import QtQuick.Layouts
import org.deepin.dtk 1.0 as D
import "Theme.js" as Theme

Rectangle {
    id: card

    property string pluginId: ""
    property string version: ""
    property string parentId: ""
    property bool isRoot: false
    property string source: "system"
    property string category: ""
    property string path: ""
    property bool hovered: false

    readonly property color baseColor: D.DTK.palette.base
    readonly property bool dconfigReady: cfg.enable !== undefined
    readonly property bool enabled: dconfigReady ? cfg.enable : true

    radius: Theme.itemRadius
    color: Qt.rgba(baseColor.r, baseColor.g, baseColor.b,
                   (hovered ? Theme.hoverAlpha : Theme.unHoverAlpha) / 255)

    D.Config {
        id: cfg
        name: "org.deepin.dde.shell"
        subpath: "/" + card.pluginId
    }

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.NoButton
        onEntered: card.hovered = true
        onExited: card.hovered = false
    }

    // 标题区底色（对应 paintEvent 中先绘制的高 36 的标题区域）
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: Theme.itemTitleHeight
        radius: Theme.itemRadius
        color: Qt.rgba(card.baseColor.r, card.baseColor.g, card.baseColor.b, Theme.titleAlpha / 255)
    }
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: Theme.itemTitleHeight - Theme.itemRadius
        height: Theme.itemRadius
        color: Qt.rgba(card.baseColor.r, card.baseColor.g, card.baseColor.b, Theme.titleAlpha / 255)
    }

    // 标题行：左边距 10、右边距 10；名称 T4，右侧操作区
    RowLayout {
        id: titleRow
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        height: Theme.itemTitleHeight
        spacing: 0

        D.Label {
            Layout.fillWidth: true
            text: card.pluginId
            font: D.DTK.fontManager.t4
            color: D.DTK.palette.windowText
            elide: Text.ElideMiddle
            verticalAlignment: Text.AlignVCenter
        }
        D.Label {
            visible: card.isRoot
            text: "受保护"
            font: D.DTK.fontManager.t8
            color: D.DTK.palette.windowText
            Layout.alignment: Qt.AlignVCenter | Qt.AlignRight
        }
        D.Switch {
            visible: !card.isRoot
            Layout.alignment: Qt.AlignVCenter | Qt.AlignRight
            checked: card.enabled
            enabled: card.dconfigReady
            onToggled: {
                if (card.dconfigReady)
                    cfg.enable = checked
            }
        }
    }

    // 内容区：左右边距 21，居中（对应 contentLabel 所在布局）
    Item {
        id: contentArea
        anchors.top: titleRow.bottom
        anchors.bottom: statusLabel.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: Theme.contentMargin
        anchors.rightMargin: Theme.contentMargin

        Column {
            anchors.centerIn: parent
            width: parent.width
            spacing: Theme.textLineSpacing

            D.Label {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: card.parentId ? ("父级: " + card.parentId) : "根面板 (Panel)"
                font: D.DTK.fontManager.t8
                color: D.DTK.palette.windowText
            }
            D.Label {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: "版本 " + (card.version || "-") + " · " + (card.category || "dde-shell")
                font: D.DTK.fontManager.t8
                color: D.DTK.palette.windowText
            }
            D.Label {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideMiddle
                text: card.path || ""
                font: D.DTK.fontManager.t8
                color: D.DTK.palette.windowText
                opacity: 0.6
            }
        }
    }

    // 状态栏：高 30，居中，T8
    D.Label {
        id: statusLabel
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Theme.itemStatusBarHeight
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        font: D.DTK.fontManager.t8
        color: D.DTK.palette.windowText
        text: {
            if (!card.dconfigReady)
                return "DConfig 不可用（请检查 DSG_APP_ID）"
            var parts = [
                card.isRoot ? "根面板" : "Applet",
                card.source === "user" ? "用户" : "系统",
                card.enabled ? "已启用" : "已禁用"
            ]
            return parts.join(" · ")
        }
    }
}
