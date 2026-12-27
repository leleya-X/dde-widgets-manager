// SPDX-License-Identifier: MIT
// DDE 插件管理器 — dde-shell QML-only 面板插件
// DTK(DWindow/StyledBehindWindowBlur/控件) + HIG/行云设计令牌 + DConfig
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

import org.deepin.ds 1.0
import org.deepin.dtk 1.0 as D
import "Theme.js" as Theme

Window {
    id: root
    visible: true
    width: Theme.windowWidth
    height: Theme.windowHeight
    color: "transparent"
    flags: Qt.FramelessWindowHint
    title: "DDE 插件管理器"

    readonly property bool isDark: D.DTK.themeType === D.ApplicationHelper.DarkType

    // ---- DTK 窗口外观（HIG：大圆角、毛玻璃、轻阴影） ----
    D.DWindow.enabled: true
    D.DWindow.windowRadius: Theme.radiusPanel
    D.DWindow.enableBlurWindow: true
    D.DWindow.shadowOffset: Qt.point(0, 8)
    D.DWindow.shadowColor: Qt.rgba(0, 0, 0, isDark ? 0.35 : 0.15)
    D.DWindow.borderColor: Qt.rgba(0, 0, 0, isDark ? 0.7 : 0.1)
    palette: D.DTK.palette

    // ---- dde-shell 层壳定位：顶层覆盖、居中、可按需聚焦搜索框 ----
    DLayerShellWindow.anchors: DLayerShellWindow.AnchorTop | DLayerShellWindow.AnchorLeft
    DLayerShellWindow.layer: DLayerShellWindow.LayerOverlay
    DLayerShellWindow.leftMargin: Math.max(0, Math.round((Screen.width - width) / 2))
    DLayerShellWindow.topMargin: Math.max(0, Math.round((Screen.height - height) / 2))
    DLayerShellWindow.keyboardInteractivity: DLayerShellWindow.KeyboardInteractivityOnDemand

    property var allApplets: []
    property string loadError: ""

    function loadApplets() {
        var xhr = new XMLHttpRequest()
        try {
            xhr.open("GET", Qt.resolvedUrl("applets.json"), false)
            xhr.send()
        } catch (e) {
            loadError = String(e)
            return
        }
        if (xhr.status !== 200) {
            loadError = "applets.json 不可用 (status " + xhr.status + ")"
            return
        }
        try {
            var data = JSON.parse(xhr.responseText)
            allApplets = data.applets || []
            loadError = ""
            applyFilter()
        } catch (e2) {
            loadError = "清单解析失败: " + e2
        }
    }

    function applyFilter() {
        filteredModel.clear()
        var q = searchField.text.trim().toLowerCase()
        for (var i = 0; i < allApplets.length; ++i) {
            var a = allApplets[i]
            if (q !== "" && (a.pluginId + " " + a.category + " " + a.parent).toLowerCase().indexOf(q) === -1)
                continue
            filteredModel.append(a)
        }
    }

    Component.onCompleted: {
        console.warn("PLUGINMGR loaded applets=" + allApplets.length + " error=" + loadError)
        loadApplets()
        console.warn("PLUGINMGR after scan applets=" + allApplets.length + " error=" + loadError
                     + " model=" + filteredModel.count)
    }

    D.StyledBehindWindowBlur {
        control: parent
        anchors.fill: parent
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacingLg
        spacing: Theme.spacingMd

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacingMd

            ColumnLayout {
                spacing: 2
                D.Label {
                    text: "插件管理器"
                    font: D.DTK.fontManager.t5
                    color: D.DTK.palette.windowText
                }
                D.Label {
                    text: "dde-shell Applet 启用状态 · DConfig (org.deepin.dde.shell)"
                    font: D.DTK.fontManager.t9
                    color: D.DTK.palette.windowText
                    opacity: 0.6
                }
            }
            Item { Layout.fillWidth: true }
            D.SearchEdit {
                id: searchField
                Layout.preferredWidth: 220
                Layout.preferredHeight: Theme.controlHeight
                placeholderText: "搜索插件 ID / 分类"
                onTextChanged: root.applyFilter()
            }
            D.Button {
                text: "刷新"
                Layout.preferredHeight: Theme.controlHeight
                onClicked: root.loadApplets()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacingSm
            D.Label {
                text: "共 " + filteredModel.count + " 个插件"
                font: D.DTK.fontManager.t9
                color: D.DTK.palette.windowText
                opacity: 0.6
            }
            D.Label {
                visible: root.loadError !== ""
                text: root.loadError
                font: D.DTK.fontManager.t9
                color: "#d94c4c"
            }
        }

        ListView {
            id: appletList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: filteredModel
            delegate: AppletRow {
                width: appletList.width
                pluginId: model.pluginId
                version: model.version
                parentId: model.parent
                isRoot: model.isRoot
                source: model.source
                category: model.category
                path: model.path
            }
        }

        D.Label {
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            wrapMode: Text.WordWrap
            font: D.DTK.fontManager.t10
            color: D.DTK.palette.windowText
            opacity: 0.5
            text: "启用状态读写 DConfig: appid=org.deepin.dde.shell / resource=org.deepin.dde.shell / subpath=/<pluginId>，与 dde-shell 的 AppletConfigManager 使用同一配置源。"
        }
    }

    ListModel { id: filteredModel }
}