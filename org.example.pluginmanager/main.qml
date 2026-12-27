// SPDX-License-Identifier: MIT
// 插件管理器：前端结构/尺寸/行为对照 dde-clipboard
//   mainwindow.cpp  initUI()/geometryChanged()/showAni()/hideAni()/event()
//   itemwidget.cpp  initUI()/paintEvent()
//   tipswidget.cpp  initUI()/paintEvent()
//   constants.h
import QtQuick
import QtQuick.Layouts
import QtQuick.Window
import org.deepin.ds 1.0
import org.deepin.dtk 1.0 as D
import "Theme.js" as Theme

Window {
    id: root
    visible: true
    width: Theme.windowWidth
    height: Screen.height - Theme.windowMargin * 2
    color: "transparent"
    flags: Qt.FramelessWindowHint
    title: "插件管理器"

    readonly property bool isDark: D.DTK.themeType === D.ApplicationHelper.DarkType
    readonly property color baseColor: D.DTK.palette.base
    property bool tipsVisible: true
    property bool panelShown: false
    property bool everActive: false
    property string loadError: ""

    // DBlurEffectWidget + 主题窗口圆角 + 1px 边框
    D.DWindow.enabled: true
    D.DWindow.windowRadius: D.DTK.platformTheme.windowRadius
    D.DWindow.enableBlurWindow: true
    D.DWindow.shadowOffset: Qt.point(0, 8)
    D.DWindow.shadowColor: Qt.rgba(0, 0, 0, isDark ? 0.35 : 0.15)
    D.DWindow.borderColor: Qt.rgba(0, 0, 0, isDark ? 0.7 : 0.15)
    palette: D.DTK.palette

    // 与 dde-clipboard 相同：上/右/下锚定，边距 10，宽 300，LayerOverlay
    DLayerShellWindow.anchors: DLayerShellWindow.AnchorTop | DLayerShellWindow.AnchorRight | DLayerShellWindow.AnchorBottom
    DLayerShellWindow.layer: DLayerShellWindow.LayerOverlay
    DLayerShellWindow.exclusionZone: 0
    DLayerShellWindow.topMargin: Theme.windowMargin
    DLayerShellWindow.rightMargin: Theme.windowMargin
    DLayerShellWindow.bottomMargin: Theme.windowMargin
    DLayerShellWindow.keyboardInteractivity: DLayerShellWindow.KeyboardInteractivityOnDemand

    function reloadApplets() {
        var xhr = new XMLHttpRequest()
        try {
            xhr.open("GET", Qt.resolvedUrl("applets.json"), false)
            xhr.send()
        } catch (e) {
            loadError = String(e)
            appletModel.clear()
            return
        }
        if (xhr.status !== 200) {
            loadError = "applets.json 不可用 (status " + xhr.status + ")"
            appletModel.clear()
            return
        }
        try {
            var list = JSON.parse(xhr.responseText).applets || []
            appletModel.clear()
            for (var i = 0; i < list.length; ++i)
                appletModel.append(list[i])
            loadError = ""
        } catch (e2) {
            loadError = "清单解析失败: " + e2
        }
    }

    // 对应 MainWindow::Show / showAni：从右侧弹出并激活窗口
    function showPanel() {
        visible = true
        panelShown = true
        requestActivate()
    }

    // 对应 MainWindow::Hide / hideAni：从右侧滑出并隐藏
    function hidePanel() {
        if (!panelShown)
            return
        panelShown = false
        hideTimer.restart()
    }

    // 对应 MainWindow::event(WindowDeactivate) -> hideAni()
    onActiveChanged: {
        if (active)
            everActive = true
        else if (everActive)
            hidePanel()
    }

    Component.onCompleted: {
        reloadApplets()
        Qt.callLater(showPanel)
    }

    Timer {
        id: hideTimer
        interval: Theme.animationTime
        onTriggered: {
            if (!root.panelShown)
                root.visible = false
        }
    }

    D.StyledBehindWindowBlur {
        control: parent
        anchors.fill: parent
    }

    // 滑入/滑出容器（对应 showAni/hideAni 的 x/width 动画，AnimationTime=300ms）
    Item {
        id: slideRoot
        width: root.width
        height: root.height
        x: root.panelShown ? 0 : root.width

        Behavior on x {
            NumberAnimation {
                duration: Theme.animationTime
                easing.type: Easing.OutCubic
            }
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.bottomMargin: Theme.itemMargin   // mainLayout contentsMargins(0, 0, 0, 10)
            spacing: 0

            // 标题栏：高 56，左 20 右 10；标题 T3；右侧按钮高 36、圆角 8、backOpacity 200
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.titleHeight

                D.Label {
                    anchors.left: parent.left
                    anchors.leftMargin: 20
                    anchors.verticalCenter: parent.verticalCenter
                    text: "插件管理器"
                    font: D.DTK.fontManager.t3
                    color: D.DTK.palette.windowText
                }
                IconButton {
                    visible: appletModel.count > 0
                    anchors.right: parent.right
                    anchors.rightMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    height: 36
                    text: "刷新"
                    backOpacity: 200
                    onClicked: root.reloadApplets()
                }
            }

            // 提示条（对应 TipsWidget）：280x30，居中，圆角 6，Base alpha 60；下方间距 5
            Item {
                visible: root.tipsVisible && appletModel.count > 0
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: Theme.tipWidth
                Layout.preferredHeight: Theme.tipHeight
                Layout.bottomMargin: 5

                Rectangle {
                    anchors.fill: parent
                    radius: Theme.tipRadius
                    color: Qt.rgba(root.baseColor.r, root.baseColor.g, root.baseColor.b, Theme.tipAlpha / 255)
                }
                D.Label {
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    text: "点击卡片右侧开关切换启用状态"
                    font: D.DTK.fontManager.t7
                    color: D.DTK.palette.windowText
                    opacity: 0.7
                }
                MouseArea {
                    id: tipHover
                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.NoButton
                }
                IconButton {
                    visible: tipHover.containsMouse
                    anchors.right: parent.right
                    anchors.rightMargin: 3
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.closeButtonSize
                    height: Theme.closeButtonSize
                    text: "×"
                    radius: Theme.itemTitleHeight
                    onClicked: root.tipsVisible = false
                }
            }

            // ListView：宽 300，卡片宽 280（左右各 10），卡片高 200 + 下方间距 10
            ListView {
                id: appletList
                visible: appletModel.count > 0
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 0
                model: appletModel
                delegate: Item {
                    width: appletList.width
                    height: Theme.itemHeight + Theme.itemMargin
                    PluginCard {
                        x: Theme.itemMargin
                        y: 0
                        width: Theme.itemWidth
                        height: Theme.itemHeight
                        pluginId: model.pluginId
                        version: model.version
                        parentId: model.parent
                        isRoot: model.isRoot
                        source: model.source
                        category: model.category
                        path: model.path
                    }
                }
            }

            // 占位（对应 clipboard placeholder）：T8 居中
            Item {
                visible: appletModel.count === 0
                Layout.fillWidth: true
                Layout.fillHeight: true
                D.Label {
                    anchors.centerIn: parent
                    text: root.loadError !== "" ? root.loadError : "暂无插件"
                    font: D.DTK.fontManager.t8
                    color: D.DTK.palette.windowText
                }
            }
        }
    }

    ListModel { id: appletModel }
}