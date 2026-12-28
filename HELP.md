# DDE 桌面小组件：使用与插件构建帮助

本帮助随 DDE 小组件管理器和桌面小组件示例安装包一起提供。

两个示例插件：

- `org.example.dtkwidget` **时钟**：点击穿透、跟随系统主题、可在管理器设置。
- `org.example.dtkcontrols` **控件演示**：亮暗模式开关、可展开面板、单选和复选演示。

## 1. 安装与打开管理器

管理器以 deb 包分发：

```bash
sudo dpkg -i dde-plugin-manager_<版本>_<架构>.deb
```

安装后程序位于 `/usr/bin/dde-plugin-manager`。常用打开方式：

- 桌面空白处右键 → **编辑小组件**（打开管理器主界面）
- 终端执行 `dde-plugin-manager`
- 已驻留时，再次启动或通过 D-Bus `Show` 弹出右侧面板

命令行参数：

```bash
dde-plugin-manager           # 显示右侧面板
dde-plugin-manager --hidden  # 只驻留，不显示面板（自启动使用）
dde-plugin-manager --edit    # 直接进入桌面小组件编辑模式
```

管理器面板失去焦点时会自动收起；再次从桌面右键菜单或启动器打开即可。

## 2. 安装和管理插件

### 通过管理器安装

在管理器标题栏点击 **新插件**，选择以下任一种输入：

- 插件压缩包：`.tar.gz`、`.tgz`、`.tar`、`.zip`
- 已解包插件的 `metadata.json`

插件会安装到 `~/.local/share/dde-shell/<插件Id>/`。管理器只列出
`Category: DesktopWidget` 的 DApplet；不再按 `org.deepin.ds.*` /
`org.deepin.dde.*` Id 前缀过滤，系统 `Category: DDE` applet 仍不会列出。

一个压缩包可以包含多个标准插件目录，这时会作为“组件包”整体安装。卸载其中任意一个
组件时，管理器会提示并删除整个组件包、所有组件目录及桌面上的相关实例。

### 卸载

- 卡片右上角的 **卸载** 按钮：删除该插件包及桌面上所有相关实例。
- 管理器只能删除用户目录中的第三方插件；系统目录中的插件由软件包提供，点击
  “卸载”会提示“这个插件由软件包提供，请删除软件包。”，不会删除插件目录。
- 桌面编辑模式中每个实例右上角的 × 只删除该桌面实例，不会删除插件包。

### 手动安装示例包

示例安装包内提供：

```bash
./install.sh                        # 安装当前安装包内的全部插件到用户目录
./install.sh org.example.dtkcontrols  # 只安装指定插件
./install.sh --system               # 安装到系统目录，需要 root
./install.sh --help                 # 查看安装帮助
./uninstall.sh                      # 卸载当前安装包内的全部插件
./uninstall.sh --system             # 卸载系统目录版本
```

源码树中的 `./scripts/install.sh` 会安装仓库里的两个示例插件；每个可分发插件包装着
一个插件，安装脚本默认只处理包内的插件。安装完成后，插件不会自己出现在桌面：
必须在管理器中把卡片拖到桌面创建实例。

## 3. 桌面实例与编辑模式

### 创建实例

从管理器卡片按住并拖到桌面，松开鼠标即可创建一个实例。同一个插件可以拖出多个彼此
独立的实例，每个实例有自己的位置、尺寸和配置：

```
~/.config/dde-plugin-manager/instances/<uuid>.json
```

### 进入编辑模式

- 在管理器标题栏点击 **编辑模式**；或
- 执行 `dde-plugin-manager --edit`

编辑模式下：

- 按住组件可拖动；位置实时写入该实例状态文件。
- 拖动组件四边或四角可调整大小；右下角显示斜线尺寸柄。最小尺寸优先取插件
  `metadata.json` 的 `MinWidth`/`MinHeight`，未声明时按 `Width`/`Height` 的一半兜底；
  最大范围为当前屏幕。
- 点击 **配置<组件名>** 打开标准 DTK `DSettingsDialog` 设置窗口；不同实例的配置
  互相独立。
- 点击组件右上角 × 删除该实例。
- 点击顶部 **完成** 或按 Esc 退出编辑模式。

当前版本不再显示悬浮实例名称标签；卡片上的描述和底部拖动提示也已移除，改为显示
插件预览图。

## 4. 插件包结构

标准桌面小组件目录：

```
<插件Id>/
├── metadata.json      # 必需
├── main.qml           # 必需（由 Plugin.Url 指向）
├── settings.json      # 可选：DTK DSettings 设置描述
├── preview.png        # 可选：管理器卡片预览图
└── translations/      # 可选：翻译文件
```

### metadata.json

`Plugin` 对象中至少包含：

```json
{
  "Plugin": {
    "Version": "1.0",
    "Id": "org.example.clock",
    "Url": "main.qml",
    "ContainmentType": "Panel",
    "Category": "DesktopWidget",
    "Visibility": "Public",
    "Name": "时钟",
    "Description": "可选的说明文字（卡片不再显示）",
    "Width": 300,
    "Height": 128,
    "MinWidth": 220,
    "MinHeight": 96,
    "Preview": "preview.png"
  }
}
```

关键约定：

- `Id` 建议与插件目录名一致；不限制 `org.deepin.ds.`、`org.deepin.dde.` 前缀，
  管理器按 `Category` 而不是 Id 前缀识别桌面组件。
- `Category` 必须是 `DesktopWidget`，**不要使用 `DDE`**：`dde-shell -C DDE`
  会把 `Category: DDE` 的包当作系统 applet 自动加载，绕过管理器。
- `Url` 指向包内 QML 入口，例如 `main.qml`。
- `Width` / `Height` 是新实例的初始尺寸，缺省 300×128。
- `MinWidth` / `MinHeight` 可选，声明编辑模式缩放的最小尺寸。
- `Preview` 可选，指向包内预览图；未声明时自动查找 `preview.png`、`preview.jpg`、
  `preview.jpeg`、`preview.webp`、`preview.svg`。

### QML 窗口

组件由常驻在 `dde-shell@DDE` 中的 `org.deepin.ds.widgetshost` 宿主加载。宿主通过
`DPluginLoader`/`DApplet`/`DQmlEngine` 为每个实例创建一个独立窗口，并在根对象创建
后注入本实例状态。没有 `hostManaged`/`hostState` 且没有旧实例参数的窗口应保持隐藏。
QML 根窗口应保持透明；是否需要接收鼠标输入决定窗口标志和所在的层：

```qml
import org.deepin.ds 1.0
import org.deepin.dtk 1.0 as D

Window {
    // 交互型组件（按钮/开关/面板）：不要加 WindowTransparentForInput
    flags: Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus
    color: "transparent"
    // ...
}
```

点击穿透组件（如时钟）可以加上 `Qt.WindowTransparentForInput` 并放在
`DLayerShellWindow.LayerBackground`；需要点击的组件去掉该 flag，并使用
`DLayerShellWindow.LayerButtom`（桌面图标之上、普通应用窗口之下）。两者都可以用
`Qt.WindowDoesNotAcceptFocus` 避免抢焦点；确实需要键盘输入时再调整
`DLayerShellWindow.keyboardInteractivity`。

编辑、拖动、缩放都由管理器负责，插件 QML 不包含编辑逻辑。

### 宿主实例协议

宿主为每个实例创建一个 `DAppletData`（包含唯一实例 ID），通过 QML 根对象上的两个
属性传递状态：

```qml
property bool hostManaged: false
property var hostState: ({})
```

宿主创建根窗口后会设置 `hostManaged = true` 和 `hostState`，并在实例状态文件变化时
更新 `hostState`。`hostState` 的字段为：

```json
{
  "id": "<uuid>",
  "pluginId": "org.example.clock",
  "x": 500,
  "y": 300,
  "width": 300,
  "height": 128,
  "config": {}
}
```

- `x` / `y` 是组件外框中心，单位是逻辑像素。
- `width` / `height` 是当前尺寸；编辑模式拖动、缩放会更新它们。
- `config` 是按实例保存的配置对象，结构由 `settings.json` 的 group 路径决定。
- 宿主方式不需要 `QML_XHR_ALLOW_FILE_READ`，也不需要 QML 访问文件。
- 兼容旧版 `dde-shell -p <插件Id> dde-plugin-manager-instance=file:///...` 时，可从
  `Qt.application.arguments` 读取参数并用 XMLHttpRequest 读取状态文件；该旧方式需要
  `QML_XHR_ALLOW_FILE_READ=1`。
- 没有 `hostManaged`/`hostState` 且没有 `dde-plugin-manager-instance=` 参数时，
  组件应保持隐藏且不读取任何文件。

示例读取逻辑：

```qml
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

function readPlacement() {
    if (hostManaged)
        return hostState
    if (stateUrl.length === 0)
        return null
    var xhr = new XMLHttpRequest()
    xhr.open("GET", root.stateUrl, false)
    xhr.send()
    if (xhr.status !== 200)
        return null
    return JSON.parse(xhr.responseText)
}
```

要让拖动和缩放真正生效，QML 必须把状态文件中的 `width` / `height` 应用到窗口，
并根据中心点更新层壳窗口位置。完整示例见 `org.example.dtkwidget/main.qml`
（点击穿透 + 设置页）和 `org.example.dtkcontrols/main.qml`
（亮暗模式开关 + 可展开选项面板）。

### 设置页（settings.json）

设置页使用 DTK 的 `DSettings` JSON：

```json
{
  "groups": [
    {
      "key": "mywidget",
      "name": "我的组件",
      "groups": [
        {
          "key": "general",
          "name": "通用",
          "options": [
            {
              "key": "showTitle",
              "name": "显示标题",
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

管理器编辑模式中的“配置<组件名>”会使用 DTK 标准 `DSettingsDialog` 渲染该文件，
支持的常用类型包括 `switchbutton`、`checkbox`、`lineedit`、`combobox`、
`spinbutton`、`slider` 等。值按 group 路径保存到实例状态的 `config` 中，例如
`config.mywidget.general.showTitle`。只有 settings.json 中的 group 路径与 QML
读取的路径一致，配置才会生效。

### 预览图

管理器卡片显示标题和插件预览图，不再显示 Description 和底部拖动提示。把
`preview.png` 放在插件根目录即可；也可以在 `Plugin.Preview` 中指定。没有预览图时
管理器会显示占位图。

## 5. 构建、验证和分发

本示例的完整源码包包含打包脚本：

```bash
cd dde-desktop-widget-demo
./scripts/validate_plugin.py org.example.dtkwidget
./scripts/build-dist.sh
```

`build-dist.sh` 在 `dist/` 生成：

- `org.example.dtkwidget-<版本>.tar.gz` / `.zip`：可交给管理器或 `install.sh` 安装的插件包
- `dde-desktop-widget-demo-<版本>.tar.gz`：源码包
- `SHA256SUMS`：校验和

手工制作一个最简插件包，只需把插件目录压缩：

```bash
tar -czf my-widget.tar.gz org.example.mywidget/
```

然后在管理器中点击“新插件”选择该压缩包即可。安装包内的 `install.sh --help`
也会打印安装与使用摘要。

## 6. 常见问题

- **插件没有出现在管理器**：检查目录名与 `Id` 是否一致；`Category` 是否为
  `DesktopWidget`；`Url` 指向的 QML 是否存在。
- **插件拖出后看不到窗口**：根窗口应声明 `hostManaged`/`hostState`，并兼容旧
  `dde-plugin-manager-instance=...` 参数；确认是由管理器/宿主创建的实例。
- **拖动/缩放后窗口没变化**：QML 必须读取并应用状态文件中的 `x`/`y`/`width`/
  `height`；插件自身没有编辑逻辑。
- **配置不生效**：检查 `settings.json` 的 group 路径是否与 QML 读取的 `config`
  路径一致，以及插件包内是否包含该文件。
- **卡片没有预览图**：添加 `preview.png` 或设置 `Plugin.Preview`；否则显示占位图。
- **桌面右键菜单没有“编辑小组件”**：确认包内的文件管理器扩展已安装并重启桌面进程。

更多细节可查看源码包中的 `README.md` 和 `docs/PACKAGING.md`。
