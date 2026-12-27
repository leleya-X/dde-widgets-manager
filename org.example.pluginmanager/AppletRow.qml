// SPDX-License-Identifier: MIT
// 单条 Applet 行：DTK 控件 + DConfig 双向绑定 enable
import QtQuick
import QtQuick.Layouts
import org.deepin.dtk 1.0 as D
import "Theme.js" as Theme

Rectangle {
    id: row

    property string pluginId: ""
    property string version: ""
    property string parentId: ""
    property bool isRoot: false
    property string source: "system"
    property string category: ""
    property string path: ""

    readonly property bool isDark: D.DTK.themeType === D.ApplicationHelper.DarkType

    implicitHeight: Theme.rowHeight
    radius: Theme.radiusCard
    color: Theme.surfaceColor(isDark)
    border.width: 1
    border.color: Theme.borderColor(isDark)

    // DConfig：appid 由 dde-shell 进程决定(org.deepin.dde.shell)
    // 注意：DSG 要求 subpath 以 "/" 开头（实测无前导斜杠会加载失败）
    D.Config {
        id: cfg
        name: "org.deepin.dde.shell"
        subpath: "/" + row.pluginId
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.spacingMd
        anchors.rightMargin: Theme.spacingMd
        spacing: Theme.spacingMd

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            spacing: 2

            RowLayout {
                spacing: Theme.spacingSm
                D.Label {
                    Layout.fillWidth: true
                    text: row.pluginId
                    font: D.DTK.fontManager.t7
                    color: D.DTK.palette.windowText
                    elide: Text.ElideMiddle
                }
                D.Label {
                    text: row.isRoot ? "根面板" : "Applet"
                    font: D.DTK.fontManager.t10
                    color: D.DTK.palette.highlight
                }
                D.Label {
                    text: row.source === "user" ? "用户" : "系统"
                    font: D.DTK.fontManager.t10
                    color: D.DTK.palette.windowText
                    opacity: 0.55
                }
            }

            D.Label {
                Layout.fillWidth: true
                text: (row.parentId ? ("父级: " + row.parentId) : (row.category || "dde-shell"))
                      + (row.version ? (" · " + row.version) : "")
                font: D.DTK.fontManager.t9
                color: D.DTK.palette.windowText
                opacity: 0.6
                elide: Text.ElideRight
            }
        }

        D.Label {
            visible: row.isRoot
            text: "受保护"
            font: D.DTK.fontManager.t9
            color: D.DTK.palette.windowText
            opacity: 0.6
            Layout.alignment: Qt.AlignVCenter
        }

        D.Switch {
            visible: !row.isRoot
            Layout.alignment: Qt.AlignVCenter
            checked: cfg.enable !== undefined ? cfg.enable : true
            onToggled: {
                if (cfg.enable !== undefined)
                    cfg.enable = checked
            }
        }
    }
}