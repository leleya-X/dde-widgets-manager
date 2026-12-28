# DDE 桌面小组件插件快速创建指南

本指南用于快速创建、修改、校验和打包 DDE 桌面小组件（dde-shell QML-only 插件）。
适用于 dde-plugin-manager 管理的桌面小组件插件。

## 1. 最终产物

插件目录：

```
<插件Id>/
├── metadata.json      # 必需
├── main.qml           # 必需，由 Plugin.Url 指向
├── settings.json      # 可选
├── preview.png        # 可选，管理器卡片预览图
└── translations/      # 可选
```

插件 Id 示例：`org.example.weather`。插件 Id 必须与目录名一致，不能用
`org.deepin.ds.` 或 `org.deepin.dde.` 前缀。

## 2. metadata.json

最小可用示例：

```json
{
  "Plugin": {
    "Version": "1.0",
    "Id": "org.example.mywidget",
    "Url": "main.qml",
    "ContainmentType": "Panel",
    "Category": "DesktopWidget",
    "Visibility": "Public",
    "Name": "我的小组件",
    "Description": "可选说明",
    "Width": 320,
    "Height": 160,
    "MinWidth": 260,
    "MinHeight": 120,
    "Preview": "preview.png"
  }
}
```

必须字段：

- `Version`、`Id`、`Url`、`ContainmentType`
- 推荐同时声明 `Category: "DesktopWidget"`、`Visibility: "Public"`、`Name`

注意：

- `Category` 必须使用 `DesktopWidget`，不能用 `DDE`，否则 dde-shell 会把它当作
  系统 applet 自动加载，绕过管理器。
- `Width`/`Height` 是新实例默认尺寸；`MinWidth`/`MinHeight` 是编辑模式缩放下限。
- `Preview` 可选；不声明时管理器自动查找 `preview.png`、`preview.jpg`、
  `preview.jpeg`、`preview.webp`、`preview.svg`。
- 不要在插件目录中放自动生成的 `applets.json`。

## 3. QML 入口

插件由常驻在 `dde-shell@DDE` 中的 `org.deepin.ds.widgetshost` 宿主加载。宿主通过
`DPluginLoader`/`DApplet`/`DQmlEngine` 为每个实例创建独立窗口，并在根窗口上注入
`hostManaged` 和 `hostState` 属性。

QML 必须做三件事：

1. 声明 `hostManaged` 和 `hostState` 属性，并把 `hostState` 中的 `x`、`y`、`width`、
   `height`、`config` 应用到窗口。
2. 没有 `hostManaged` 且没有旧实例参数时保持隐藏，不读取任何文件。
3. 兼容旧 `dde-shell -p` 启动方式时，从 `Qt.application.arguments` 读取
   `dde-plugin-manager-instance=file://....json`；宿主方式不需要文件访问。

最小结构示例：

```qml
import QtQuick
import QtQuick.Layouts
import QtQuick.Window
import org.deepin.ds 1.0
import org.deepin.dtk 1.0 as D

Window {
    id: root
    width: 320
    height: 160
    color: "transparent"
    flags: Qt.FramelessWindowHint
         | Qt.WindowTransparentForInput
         | Qt.WindowDoesNotAcceptFocus

    property bool hostManaged: false
    property var hostState: ({})
    readonly property string instancePrefix: "dde-plugin-manager-instance="
    readonly property string stateUrl: {
        var args = Qt.application.arguments
        for (var i = 0; i < args.length; ++i) {
            if (args[i].indexOf(instancePrefix) === 0)
                return args[i].substring(instancePrefix.length)
        }
        return ""
    }
    readonly property bool managerManaged: hostManaged || stateUrl.length > 0
    visible: managerManaged
    property real posX: -1
    property real posY: -1
    readonly property bool hasPlacement: posX >= 0 && posY >= 0

    function readPlacement() {
        if (hostManaged)
            return hostState
        if (stateUrl.length === 0)
            return null
        var xhr = new XMLHttpRequest()
        try {
            xhr.open("GET", root.stateUrl, false)
            xhr.send()
            if (xhr.status === 200)
                return JSON.parse(xhr.responseText)
        } catch (e) { }
        return null
    }

    function loadPlacement() {
        var p = readPlacement()
        if (!p)
            return
        var w = root.width
        var h = root.height
        if (typeof p.width === "number" && p.width > 0)
            w = Math.round(p.width)
        if (typeof p.height === "number" && p.height > 0)
            h = Math.round(p.height)
        if (w !== root.width) root.width = w
        if (h !== root.height) root.height = h
        if (typeof p.x === "number" && typeof p.y === "number") {
            var nx = Math.max(0, Math.round(p.x - w / 2))
            var ny = Math.max(0, Math.round(p.y - h / 2))
            if (nx !== posX) posX = nx
            if (ny !== posY) posY = ny
        }
        // 读取 p.config，例如 p.config.mywidget.general.showHint
    }

    Timer {
        interval: 30
        running: root.managerManaged
        repeat: true
        onTriggered: root.loadPlacement()
    }
    Component.onCompleted: {
        if (root.managerManaged)
            loadPlacement()
    }

    D.DWindow.enabled: true
    D.DWindow.windowRadius: 18
    D.DWindow.enableBlurWindow: true
    D.DWindow.shadowOffset: Qt.point(0, 6)
    palette: D.DTK.palette

    DLayerShellWindow.anchors: hasPlacement
        ? (DLayerShellWindow.AnchorTop | DLayerShellWindow.AnchorLeft)
        : (DLayerShellWindow.AnchorBottom | DLayerShellWindow.AnchorLeft)
    DLayerShellWindow.layer: DLayerShellWindow.LayerBackground
    DLayerShellWindow.topMargin: hasPlacement ? posY : 0
    DLayerShellWindow.bottomMargin: hasPlacement ? 0 : 96
    DLayerShellWindow.leftMargin: hasPlacement ? posX : 40
    DLayerShellWindow.keyboardInteractivity:
        DLayerShellWindow.KeyboardInteractivityNone

    D.StyledBehindWindowBlur {
        control: parent
        anchors.fill: parent
    }

    D.Label {
        anchors.centerIn: parent
        text: qsTr("我的小组件")
        font: D.DTK.fontManager.t4
        color: D.DTK.palette.windowText
    }
}
```

### 点击穿透与交互

- 展示型插件：使用 `Qt.WindowTransparentForInput` 和
  `DLayerShellWindow.LayerBackground`，点击穿透。
- 需要按钮、开关、面板的插件：必须去掉 `Qt.WindowTransparentForInput`，并使用
  `DLayerShellWindow.LayerButtom`（桌面图标之上、普通应用窗口之下）。仍可使用
  `Qt.WindowDoesNotAcceptFocus` 避免抢焦点。
- 编辑模式的拖动、缩放和输入捕获由 dde-plugin-manager 负责，插件 QML 不写编辑逻辑。

### 状态文件

管理器写入的状态文件：

```json
{
  "id": "<uuid>",
  "pluginId": "org.example.mywidget",
  "x": 500,
  "y": 300,
  "width": 320,
  "height": 160,
  "config": {}
}
```

宿主方式直接读取 `hostState`，不需要 `QML_XHR_ALLOW_FILE_READ`。旧
`dde-shell -p` 方式的 XMLHttpRequest 读取状态文件才需要该环境变量。

## 4. settings.json

设置页使用 DTK DSettings JSON：

```json
{
  "groups": [
    {
      "key": "mywidget",
      "name": "我的小组件",
      "groups": [
        {
          "key": "general",
          "name": "通用",
          "options": [
            {
              "key": "showHint",
              "name": "显示提示",
              "type": "switchbutton",
              "default": true
            }
          ]
        }
      ]
    }
  ]
}
```

对应的实例配置路径：

```
config.mywidget.general.showHint
```

在 `loadPlacement()` 读取 `p.config` 后应用配置：

```qml
var cfg = p.config || {}
var group = cfg.mywidget || {}
var general = group.general || {}
if (typeof general.showHint === "boolean")
    root.showHint = general.showHint
```

没有 settings.json 的插件不会显示“配置”入口。

## 5. 预览图

管理器卡片显示插件预览图，不再显示描述文字和底部拖动提示。

- 将 `preview.png` 放在插件根目录即可。
- 或在 `metadata.json` 的 `Plugin.Preview` 指定路径。
- 缺少预览图时管理器显示占位图。
- 建议比例约 5:3，例如 600×360。

## 6. 校验规则

创建后应检查：

- 目录名与 `Id` 一致。
- `Id` 不以 `org.deepin.ds.` 或 `org.deepin.dde.` 开头。
- `Category` 为 `DesktopWidget`，不是 `DDE`。
- `Url` 指向存在的 QML 文件；QML 引入 `org.deepin.ds 1.0`。
- `Width`/`Height` 为正数；`MinWidth`/`MinHeight` 不大于默认尺寸。
- 若提供 `Preview`，图片文件存在。
- `settings.json` 的 `groups` 是非空数组。
- QML 在无实例参数时隐藏，并能读取和应用实例状态。
- 交互型插件没有设置 `WindowTransparentForInput`。

## 7. 快速创建流程

推荐使用“DDE 桌面小组件插件创建”技能自带脚本：

```bash
python3 <skill目录>/scripts/new_plugin.py \
  --id org.example.mywidget \
  --name "我的小组件" \
  --out ./widgets \
  --interactive

python3 <skill目录>/scripts/validate_plugin.py ./widgets/org.example.mywidget
```

生成后根据用户需求修改 `main.qml`，必要时添加 `settings.json` 和预览图。

打包：

```bash
tar -czf org.example.mywidget-1.0.tar.gz -C ./widgets org.example.mywidget
```

安装方式：

1. 打开 dde-plugin-manager，单击 **新插件**，选择生成的 `.tar.gz` 或 `.zip`。
2. 或把 `<插件Id>` 目录放到 `~/.local/share/dde-shell/`。
3. 重启管理器，把卡片拖到桌面创建实例。

## 8. 常见错误

- **插件不出现**：检查目录名与 `Id`、system 前缀、`Category: DesktopWidget`。
- **拖出后看不到**：根窗口缺少 `hostManaged`/`hostState` 属性，或没有旧
  `dde-plugin-manager-instance=...` 参数时 QML 必须隐藏；实例只能由管理器/宿主创建。
- **按钮无法点击**：检查是否误用了 `WindowTransparentForInput`，交互插件必须放在
  `LayerButtom` 并允许鼠标输入。
- **拖动/缩放不跟手**：QML 没有把状态文件中的 `width`/`height` 应用到窗口。
- **设置不生效**：`settings.json` 的 group 路径与 QML 读取的 `config` 路径不一致。
- **卡片没有预览**：确认预览图在插件根目录，或检查 `Preview` 路径。

## 9. 参考示例

示例源码仓库 `dde-desktop-widget-demo` 提供两个插件：

- `org.example.dtkwidget`：时钟，点击穿透展示型插件，带 settings.json。
- `org.example.dtkcontrols`：控件演示，底部按钮 + 向外展开的独立面板窗口，
  含亮暗模式开关、单选题和复选项。

可以复制这两个示例的目录结构、实例状态读取逻辑和 packaging 脚本作为起点。
