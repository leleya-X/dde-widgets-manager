# 小组件管理器|dde-plugin-manager|

## 概述

小组件管理器是 DDE 桌面小组件的宿主。它扫描已安装的 dde-shell 桌面插件，在右侧面板中显示插件卡片；用户可以安装、卸载插件，把插件卡片拖到桌面创建实例，并在编辑模式中调整实例的位置、尺寸和配置。

本手册介绍小组件管理器的使用方法、插件包规范，以及如何创建一个自己的桌面小组件插件。

> 管理器的插件能力由 dde-plugin-manager 提供，运行时依托 dde-shell 和 DTK。

## 使用入门

### 打开小组件管理器

您可以通过以下方式打开小组件管理器：

1. 在桌面空白处单击右键，选择 **编辑小组件**。
2. 在启动器中搜索“小组件管理器”并运行。
3. 在终端执行 `dde-plugin-manager`。

管理器以右侧面板形式显示，失去焦点时会自动收起。管理器面板的标题栏提供 **新插件** 和 **编辑模式** 入口。

### 管理器界面

- **新插件**：选择标准插件包或已解包的 `metadata.json` 安装插件。
- **编辑模式**：进入桌面小组件编辑模式。
- **插件卡片**：显示插件名称和预览图；卡片右上角的 **卸载** 按钮用于删除插件。
- 卡片不再显示描述文字和底部拖动提示。
- 没有插件时，列表显示“暂无插件”占位提示。

### 打开帮助

在管理器界面按 **F1** 打开 Deepin 帮助中的本手册。

## 安装和管理插件

### 安装插件

1. 单击管理器标题栏的 **新插件**。
2. 选择以下任一种输入：
   - 插件压缩包：`.tar.gz`、`.tgz`、`.tar`、`.tar.xz`、`.tar.bz2`、`.zip`
   - 已解包插件的 `metadata.json`
3. 管理器校验后把插件安装到用户目录：

```
~/.local/share/dde-shell/<插件Id>/
```

管理器只列出 `Category: DesktopWidget` 的 DApplet；不再按 `org.deepin.ds.*` / `org.deepin.dde.*` Id 前缀过滤。系统 `Category: DDE` applet 不会出现在列表中。

一个压缩包如果包含多个标准插件目录，会作为 **组件包** 一起安装。卸载其中任意一个组件时，管理器会提示并删除整个组件包、所有组件目录和桌面上的相关实例。

### 卸载插件

- 单击卡片右上角的 **卸载**，删除该插件包和桌面上的所有相关实例。
- 管理器只能删除用户目录中的第三方插件；系统目录中的插件由软件包提供，点击
  “卸载”会提示“这个插件由软件包提供，请删除软件包。”，不会删除插件目录。
- 删除桌面上的单个实例：在编辑模式中单击该实例右上角的 **×**；这不会删除插件包。
- 删除组件包中的任意一个组件，会按组件包规则删除整个组件包。

### 手动安装示例包

插件安装包内提供安装和卸载脚本：

```bash
./install.sh                    # 安装当前包内的全部插件
./install.sh <插件Id>           # 只安装指定插件
./install.sh --system           # 安装到系统目录，需要 root
./install.sh --help             # 查看安装、使用和插件构建帮助
./uninstall.sh                  # 卸载当前包内的插件
./uninstall.sh --system         # 卸载系统目录版本
```

在源码树中执行 `./scripts/install.sh` 会安装树内全部示例插件；也可以用插件 Id 指定只安装一个。

安装完成后，插件不会自动出现在桌面。实例必须由小组件管理器创建：打开管理器，把卡片拖到桌面。

## 使用桌面小组件

### 创建实例

从管理器卡片按住并拖到桌面，松开鼠标即可创建一个实例。同一个插件可以创建多个彼此独立的实例。

每个实例有一个独立的状态文件：

```
~/.config/dde-plugin-manager/instances/<uuid>.json
```

状态文件由小组件管理器写入，包含 `id`、`pluginId`、`x`、`y`、`width`、`height` 和 `config` 字段。其中 `x`、`y` 是实例中心点，单位是逻辑像素。

### 进入编辑模式

在管理器标题栏单击 **编辑模式**，或在终端执行：

```bash
dde-plugin-manager --edit
```

编辑模式下：

- 按住组件拖动，可改变实例位置。
- 拖动组件四边或四角可调整大小；右下角显示尺寸柄。
- 最小尺寸优先取插件 `metadata.json` 的 `MinWidth`/`MinHeight`；未声明时按默认宽高的一半兜底。
- 最大范围为当前屏幕。
- 单击 **配置<组件名>** 打开组件的设置界面。
- 单击实例右上角的 **×** 只删除该实例。
- 单击顶部 **完成** 或按 Esc 退出编辑模式。

当前版本不再显示悬浮的实例名称标签。

### 按实例保存配置

如果插件提供 `settings.json`，管理器使用 DTK 的 `DSettingsDialog` 显示设置界面。设置按 group 路径保存到实例状态的 `config` 中，每个实例的配置互相独立。

例如配置路径：

```
config.clock.display.showSeconds
```

没有 `settings.json` 的插件不会显示“配置”入口。

## 插件包规范

### 标准目录结构

```
<插件Id>/
├── metadata.json      # 必需：插件元数据
├── main.qml           # 必需：入口 QML（由 Plugin.Url 指向）
├── settings.json      # 可选：DTK DSettings 设置描述
├── preview.png        # 可选：管理器卡片预览图
└── translations/      # 可选：翻译文件
```

### metadata.json

示例：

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
    "Width": 300,
    "Height": 128,
    "MinWidth": 260,
    "MinHeight": 96,
    "Preview": "preview.png"
  }
}
```

字段说明：

| 字段 | 说明 |
|---|---|
| `Version` | 插件包版本 |
| `Id` | 插件唯一 Id，必须与插件目录名一致 |
| `Url` | 入口 QML 文件，例如 `main.qml` |
| `ContainmentType` | 使用 `Panel` |
| `Category` | 桌面小组件使用 `DesktopWidget`；不要使用 `DDE` |
| `Visibility` | 使用 `Public` |
| `Name` | 卡片和设置界面显示的名称 |
| `Width` / `Height` | 新实例的默认尺寸 |
| `MinWidth` / `MinHeight` | 编辑模式缩放的最小尺寸，可选 |
| `Preview` | 卡片预览图路径，可选 |

关键约定：

- `Id` 建议与 DApplet 目录名一致；不再按 `org.deepin.ds.` 或 `org.deepin.dde.` 前缀过滤。
- `Category` 不要使用 `DDE`：`dde-shell -C DDE` 会把它当作系统 applet 自动加载，绕过小组件管理器。
- `Url` 必须指向插件包内实际存在的 QML 文件。
- `Preview` 未声明时，管理器自动查找 `preview.png`、`preview.jpg`、`preview.jpeg`、`preview.webp`、`preview.svg`。

### 预览图

预览图显示在插件卡片主体区域。管理器按比例缩放预览图，不会拉伸变形；没有预览图时显示占位图。

建议宽高比接近卡片预览区域（约 5:3），例如 600×360。

## 创建插件

### QML 窗口

插件由常驻在 `dde-shell@DDE` 中的 `org.deepin.ds.widgetshost` 宿主加载。QML 根窗口应保持透明，并使用 dtk 的 `DWindow` 绘制圆角、阴影和模糊背景。

展示型插件和交互型插件的窗口设置不同：

展示型（点击穿透，例如时钟）：

```qml
import QtQuick
import org.deepin.ds 1.0
import org.deepin.dtk 1.0 as D

Window {
    flags: Qt.FramelessWindowHint
         | Qt.WindowTransparentForInput
         | Qt.WindowDoesNotAcceptFocus

    DLayerShellWindow.layer: DLayerShellWindow.LayerBackground
    DLayerShellWindow.keyboardInteractivity:
        DLayerShellWindow.KeyboardInteractivityNone
    // ...
}
```

交互型（按钮、开关或面板需要点击）：

```qml
Window {
    flags: Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus

    DLayerShellWindow.layer: DLayerShellWindow.LayerButtom
    DLayerShellWindow.keyboardInteractivity:
        DLayerShellWindow.KeyboardInteractivityNone
    // ...
}
```

交互型插件不能设置 `WindowTransparentForInput`，否则鼠标事件不会到达按钮。需要键盘输入时可以再调整 `keyboardInteractivity`。

编辑模式中的拖动、缩放和输入捕获全部由小组件管理器完成，插件 QML 不应包含编辑逻辑。

### 实例状态协议

宿主为每个实例创建一个 `DAppletData`（唯一实例 ID），并在根窗口中注入两个属性：

```qml
property bool hostManaged: false
property var hostState: ({})
```

宿主创建根窗口后设置 `hostManaged = true` 和 `hostState`，状态文件变化时更新 `hostState`。`hostState` 的字段为：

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

- `x` / `y`：组件外框中心的逻辑像素坐标。
- `width` / `height`：当前尺寸。
- `config`：按实例保存的配置对象。
- 宿主方式不需要 `QML_XHR_ALLOW_FILE_READ`，也不需要 QML 访问文件。
- 兼容旧版 `dde-shell -p <插件Id> dde-plugin-manager-instance=file:///...` 时，可从 `Qt.application.arguments` 读取参数并用 XMLHttpRequest 读取状态文件；该旧方式需要 `QML_XHR_ALLOW_FILE_READ=1`。
- 没有 `hostManaged`/`hostState` 且没有 `dde-plugin-manager-instance=` 参数时，插件应保持隐藏且不读取任何文件。

插件 QML 应把 `hostState` 中的 `width`/`height` 应用到窗口，并根据中心点更新层壳窗口位置，才能让管理器的编辑拖动和缩放生效。

### settings.json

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

管理器使用 DTK 标准 `DSettingsDialog` 显示设置，并把值保存到实例状态的 `config` 中，例如 `config.mywidget.general.showHint`。QML 需要读取对应路径才能让设置生效。

### 构建和验证

示例源码包中提供以下脚本：

```bash
./scripts/validate_plugin.py <插件目录>
./scripts/build-dist.sh
```

`build-dist.sh` 会校验所有插件，并在 `dist/` 中为每个插件生成 `.tar.gz` 和 `.zip` 安装包，同时生成源码包和 `SHA256SUMS`。

也可以直接压缩插件目录：

```bash
tar -czf my-widget.tar.gz org.example.mywidget/
```

然后在小组件管理器中单击 **新插件** 选择该压缩包。

## 示例插件

示例源码包包含两个可以直接安装体验的插件。

### 时钟

插件 Id：`org.example.dtkwidget`

时钟插件显示当前时间、日期和星期，位于桌面背景层，点击穿透、不抢焦点。它提供显示日期、显示秒、12/24 小时制、日期格式和窗口圆角等设置。

![时钟插件预览](fig/clock-preview.png)

### 控件演示

插件 Id：`org.example.dtkcontrols`

控件演示插件展示 DTK 的亮暗模式开关、底部选项按钮和可展开面板。选项面板是独立的层壳窗口，可以从组件窗口下方展开，屏幕下方空间不足时会自动翻到组件上方。

面板中包含三个互斥单选项和一个复选项，选择结果会立即反映到主界面的强调色和提示文字。

![控件演示插件预览](fig/controls-preview.png)

## 使用小U同学快速创建插件

小组件管理器会把 DDE 桌面小组件插件创建技能安装到小U同学的系统默认技能目录
`/usr/lib/uos-ai-assistant/skills-default/dde-plugin-creator/`。该目录中的技能对本机所有用户可用。

- **技能**：在 **MCP&Skills** 中启用 **dde-plugin-creator** 技能（DDE 桌面小组件插件创建）后，可以直接描述想要的插件，例如“创建一个显示天气的桌面小组件”，让小U同学帮助生成插件包。
- **参考文档**：技能目录的 `references/` 下提供《DDE 桌面小组件插件快速创建指南》。AI知识库按用户保存；如需在 **AI知识库** 中检索，可在其中添加这份指南，或使用小组件管理器源码仓库的 `integrations/uos-ai/install.sh --kb-only`。

如果此前为当前用户单独安装过同名技能（`~/.uos-ai/skills/dde-plugin-creator/`），用户级技能优先于系统默认技能；删除用户级目录即可改用系统版本。

建议在描述需求时说明：

1. 插件名称和插件 Id。
2. 需要显示的内容和交互方式。
3. 是否需要设置页、预览图和最小尺寸。
4. 是否要直接生成可安装的 `.tar.gz` 包。

生成的插件仍应通过本手册中的规范进行校验，并在小组件管理器中安装测试。

## 常见问题

**插件没有出现在管理器列表中**

检查插件目录名是否与 `Id` 一致，`Category` 是否为 `DesktopWidget`，以及 `metadata.json` 和入口 QML 是否存在。

**插件拖到桌面后看不到**

实例必须由小组件管理器/常驻宿主创建。根窗口需声明 `hostManaged`/`hostState`（并可兼容旧 `dde-plugin-manager-instance=...` 参数）；没有这两个属性和旧参数时，规范要求插件保持隐藏。

**按钮或开关点击没有反应**

检查 QML 是否使用了 `Qt.WindowTransparentForInput`；交互型插件需要去掉该 flag，并把窗口放在 `LayerButtom` 层。

**编辑模式中拖动或缩放不生效**

检查 QML 是否读取状态文件中的 `x`、`y`、`width`、`height`，并把 `width`/`height` 应用到窗口。

**点击配置后没有设置项**

检查插件目录中是否存在 `settings.json`，以及其中的 `groups` 结构是否正确。

**卡片没有预览图**

在插件根目录添加 `preview.png`，或在 `metadata.json` 的 `Preview` 中指定图片路径；未找到预览图时管理器显示占位图。

**按 F1 没有打开帮助**

确认系统已安装 Deepin 帮助查看器 `deepin-manual`，并确认小组件管理器的帮助手册位于 `/usr/share/deepin-manual/manual-assets/application/dde-plugin-manager/`。

## 文件位置

| 内容 | 位置 |
|---|---|
| 小组件管理器程序 | `/usr/bin/dde-plugin-manager` |
| 用户插件目录 | `~/.local/share/dde-shell/<插件Id>/` |
| 系统插件目录 | `/usr/share/dde-shell/<插件Id>/` |
| 实例状态文件 | `~/.config/dde-plugin-manager/instances/<uuid>.json` |
| 管理器帮助文档 | `/usr/share/doc/dde-plugin-manager/HELP.md` |
| Deepin 帮助手册 | `/usr/share/deepin-manual/manual-assets/application/dde-plugin-manager/plugin-manager/zh_CN/` |
| 小U同学系统默认技能 | `/usr/lib/uos-ai-assistant/skills-default/dde-plugin-creator/` |
| 小U同学用户级技能（可选覆盖） | `~/.uos-ai/skills/dde-plugin-creator/` |

## 参考

- 小组件管理器帮助：`/usr/share/doc/dde-plugin-manager/HELP.md`
- 示例源码仓库中的 `README.md`、`HELP.md`、`docs/PACKAGING.md`
- Deepin 帮助查看器：`deepin-manual`
