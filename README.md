# dde-widgets-manager

基于 **dde-clipboard 项目源码改造** 的 DDE 桌面小组件管理器（C++/DTK Widgets）。
前端完全复用剪切板的 MainWindow / ListView / ItemDelegate / ItemWidget / TipsWidget /
IconButton 源码与交互，只把卡片内容换成**桌面插件预览图**与插件条目；**不管理 dde-shell 系统 applet**。

完整的用户操作与插件构建帮助见 [HELP.md](HELP.md)；deb 安装后在
`/usr/share/doc/dde-widgets-manager/HELP.md`，插件安装包内也附带同一份帮助。

管理器还提供 Deepin 帮助格式的《小组件管理器》手册，源文件在 `manual/` 下，
安装后位于 `/usr/share/deepin-manual/manual-assets/application/dde-plugin-manager/`；
在管理器界面按 **F1** 由 `deepin-manual` 打开。包内以 `Recommends: deepin-manual`
声明帮助查看器依赖。

## 小U同学插件创建知识库

deb 包把小U同学（UOS AI）的系统默认技能 `dde-plugin-creator` 安装到
`/usr/lib/uos-ai-assistant/skills-default/dde-plugin-creator/`，所有用户的小U同学
都会默认发现它，不需要再运行用户级安装脚本。

- 技能 `dde-plugin-creator`（**DDE 桌面小组件插件创建**）：带上脚手架脚本
  `new_plugin.py`、校验脚本 `validate_plugin.py` 和完整参考文档。
- 参考文档《DDE 桌面小组件插件快速创建指南》位于技能的 `references/` 目录，
  小U可以直接读取；AI知识库按用户保存，如需在 **AI知识库** 中检索，把它添加进去即可。

小U同学按以下优先级查找技能：`~/.uos-ai/skills/`（用户级） >
`~/.config/deepin/uos-ai-assistant/skills.conf` 中的自定义路径 >
`/usr/lib/uos-ai-assistant/skills-default/`（系统默认）。如果之前用源码树脚本装过
用户级副本，它会覆盖系统版本；要使用系统版本，删除
`~/.uos-ai/skills/dde-plugin-creator/`。

源码树中的 `integrations/uos-ai/install.sh` 保留用于开发，或按用户安装/覆盖技能，
以及把快速创建指南导入当前用户的 AI知识库：

```bash
./integrations/uos-ai/install.sh                # 当前用户技能 + 知识库
./integrations/uos-ai/install.sh --skill-only   # 只安装到用户技能目录
./integrations/uos-ai/install.sh --kb-only      # 只把指南导入 AI知识库
```

导入通过小U的 D-Bus 接口 `org.deepin.copilot.chat.sendToKnowledgeBase` 完成
（文档会复制到
`~/.local/share/deepin/deepin-ai-daemon/embedding/uos-ai-assistant/Docs/`）；
向量检索需要等待嵌入完成。

如果导入失败，安装脚本会打印手动导入的文档路径：在小U中打开
**AI知识库 → 添加文档** 选择该文件即可。已安装的技能不会因此丢失。

这项能力也可以单独打包成 UOS AI 可直接导入的 `.skill` 包，不依赖小组件管理器 deb：

```bash
./integrations/uos-ai/make-package.sh
# 默认输出到工作空间根目录：dde-plugin-creator.skill
```

在小U同学的 **设置 → 智能体 Skills → 导入 Skill** 中选择该 `.skill` 文件，
技能会安装到 `~/.uos-ai/skills/dde-plugin-creator/`。

技能的使用与打包步骤见
[integrations/uos-ai/README.md](integrations/uos-ai/README.md)。

## 与 dde-clipboard 的关系（源码复用清单）

从 `https://gitee.com/deepin-community/dde-clipboard` 复制并改造：

| 文件 | 复用方式 |
|---|---|
| `src/mainwindow.cpp/.h` | 原样复用：右侧全高毛玻璃面板、标题栏、提示条、列表、D-Bus Toggle/Show/Hide、失活隐藏、DRegionMonitor 点窗外隐藏、层壳定位；仅改标题/按钮文案、按钮行为（新插件安装）、模型类型 |
| `src/listview.cpp/.h` | 复用：滚动/键盘切换/显示动画；去掉剪贴板拖拽 MIME 逻辑 |
| `src/itemdelegate.cpp/.h` | 基本原样复用：`ItemWidget` 创建、尺寸 280×200+10、Tab 焦点切换 |
| `src/itemwidget.cpp/.h` | 复用其 initUI 布局与 paintEvent 绘制（圆角 8、Base alpha 80/200、标题区 alpha 80）；数据绑定改为插件信息，卡片内容改为插件预览图，右上角为卸载按钮 |
| `src/tipswidget.cpp/.h`、`src/iconbutton.cpp/.h` | 原样复用，仅替换提示文案 |
| `src/displaymanager/*`、`dbus/*.xml`、`src/constants.h` | 原样复用（屏幕/dock 几何、层壳边距常量） |
| `src/pluginmodel.cpp/.h` | 由 `clipboardmodel` 改造：数据源从剪贴板历史替换为扫描 dde-shell 插件包目录 |
| `src/itemdata.cpp/.h` | 由 `itemdata` 改造：字段替换为插件元数据（id/version/parent/category/source/path/isRoot/enabled） |

## 管理范围（只管理桌面插件）

- 扫描 dde-shell 包目录（与 `DPluginLoaderPrivate::builtinPackagePaths` 一致）：
  `DDE_SHELL_PACKAGE_PATH`、`~/.local/share/dde-shell`、`/usr/local/share/dde-shell`、
  `/usr/share/dde-shell`、linglong 目录
- **只识别 `Category: DesktopWidget` 的 DApplet**；不再按 `org.deepin.ds.*` /
  `org.deepin.dde.*` Id 前缀过滤。官方 `Category: DDE` 系统 applet 仍不会出现在
  列表中（例如 `dde-desktop-widget-demo` 的 `org.example.dtkwidget` 会正常显示）。
- 卡片展示的是**可放置到桌面的小组件**（标题读取 metadata 的 `Name`，主体显示
  `Preview` 预览图；不再显示 Description 和底部拖动提示），不是插件 ID/版本/路径等描述
- **拖拽放置 / 多实例**：按住卡片拖出面板，松开鼠标时在落点**新建一个**小组件实例；
  同一插件类型可以多次拖出，得到多个互相独立的小组件（对应 KDE 可重复添加同一个
  插件）。每个实例有独立 UUID 和状态文件
  `~/.config/dde-plugin-manager/instances/<uuid>.json`；实例窗口由常驻在现有
  `dde-shell@DDE` 进程中的 `org.deepin.ds.widgetshost` 宿主插件创建，实例之间
  通过不同的 `DAppletData` 和状态文件互不影响。管理器不再为实例启动
  `dde-shell` 或 systemd 服务。
  从卡片开始拖动时右侧栏位立即收起；放下插件（或取消拖拽）后重新展开，拖放释放
  本身不会触发失焦/外部点击自动隐藏。
- **编辑模式（对标 KDE Plasma 桌面编辑模式）**：点击标题栏“编辑模式”后管理器隐藏，
  在所有屏幕显示一层全屏桌面编辑层（`LayerButtom`，高于桌面图标/小组件、低于普通
  应用窗口）；顶部出现“拖动桌面小组件调整位置”工具条。直接按住组件拖动：
  管理器接管输入并实时把新位置写入该实例的
  状态文件，小组件只负责读取并应用位置，**不重启小组件、也不在小组件里写任何
  编辑/拖动代码**。每个实例显示右上角默认移除按钮（×），可直接删除该实例
  （等价于 KDE 编辑模式下移除组件）。编辑层不绘制组件外框/蓝边，也不再显示
  悬浮在组件上的实例名称标签。
  组件可调整大小：拖动任意一条边或四个角可改尺寸，右下角有斜线尺寸柄提示；
  鼠标移到边缘会显示对应方向的光标。缩放期间实时更新实例状态文件的中心点与
  `width`/`height`，插件 QML 读取后应用。最小尺寸取插件 `metadata.json` 的
  `MinWidth`/`MinHeight`（未声明时按 `Width`/`Height` 的一半兜底），最大到当前
  屏幕范围。尺寸调整和拖动一样由管理器完成，插件不承担编辑逻辑。
  每个实例下方还会显示“配置<组件名>”入口（下方空间不足时放到组件上方）；点击后
  打开标准设置界面，按插件目录里的 `settings.json`（DTK DSettings JSON）自动生成
  DTK 原生设置项（开关、输入框、下拉框、滑块、数值框），修改结果按实例写入状态
  文件的 `config` 对象，类型为按分组的嵌套对象。没有 `settings.json` 的组件会
  提示“这个组件没有可配置项”。插件 QML 从实例状态文件读取 `config` 即可实时
  应用设置。
  “配置<组件名>”入口的外框层级和右上角 X 按钮相同，都是全屏编辑层的普通子控件，
  不是悬浮顶层窗口；它只按顶部“完成”工具条的 `DBlurEffectWidget` 面板配色、
  透明度和圆角绘制，看起来一致，不启用窗口级模糊。文字按钮仍是原来的 DTK
  `DCommandLinkButton`，按钮本身没有改动；设置窗口直接使用 DTK 标准
  `DSettingsDialog` 和标配控件工厂，标题栏、对话框按钮、翻译和布局均沿用 DTK，
  不在其内部自绘设置控件。
  点击“完成”或按 Esc 退出并回到管理器面板。
  编辑层 UI 使用 DTK 原生控件：顶部“完成”工具条是独立的顶层
  `DBlurEffectWidget` 小窗口（`BehindWindowBlend` + `AutoColor`，蒙层
  透明度/圆角与右侧管理器面板一致）；配置入口框体是编辑层子控件，只复刻它的
  配色/透明度/圆角，不参与窗口模糊，因此全屏编辑层本身不模糊。工具条文字是
  `DLabel`，“完成”按钮使用与右侧管理器标题栏按钮同款的 `IconButton`
  （backOpacity 200、控件默认圆角）；工具条/按钮都不写死宽高，由布局、字体度量
  和控件 sizeHint 自适应。移除按钮是常驻的默认 `DIconButton` 关闭按钮。命中
  命中/编辑尺寸取实例状态文件当前的中心点和 `width`/`height`；新实例的初始尺寸
  来自插件 `metadata.json` 的 `Plugin.Width` / `Plugin.Height`（缺省 300×128）。
- **桌面右键菜单**：管理器包内包含一个 dde-file-manager 扩展插件
  （`libdde-plugin-manager-dfm-extension.so`，安装到
  `/usr/lib/<arch>/dde-file-manager/plugins/extensions/`）。在桌面空白处右键
  会出现无图标的“编辑小组件”，点击后启动或显示管理器主界面。扩展由
  dde-file-manager 加载，安装/更新后需要重启桌面进程或重新登录才会出现。
- **生命周期**：管理器启动时（登录自启动 `--hidden`）只维护实例状态文件；管理器
  退出后，常驻宿主仍由 dde-shell 持有，组件继续显示。管理器不再直接持有、扫描、
  启动或终止任何 `dde-shell` 子进程。
- **常驻宿主插件**：管理器包同时安装 `org.deepin.ds.widgetshost` 到
  `/usr/lib/<arch>/dde-shell/` 和 `/usr/share/dde-shell/`，该插件使用
  `Category: DDE`，由现有 `dde-shell@DDE.service` 加载。宿主读取实例状态文件，
  通过 `DPluginLoader`、`DApplet` 和 `DQmlEngine` 为每个实例创建完整的 DApplet，
  并周期扫描组件包目录；新增/更新实例或组件包不需要重启 dde-shell。宿主提供
  `org.deepin.dde.WidgetsHost1` 的 `listHosted()` D-Bus 方法用于诊断。
- **安装/升级后重启一次**：宿主插件本身只在 dde-shell 启动时被发现，因此首次
  安装或升级管理器包后需要重启一次 `dde-shell@DDE.service` 或重新登录。之后
  组件包和实例的热增删由宿主处理。升级自旧 systemd 版本时，管理器在检测到宿主
  已加载后会停止遗留的 `dde-widget-*` 单元，避免旧进程和新宿主重复显示。
- **插件包要求**：桌面小组件的 `metadata.json` 必须使用
  `Category: DesktopWidget`，不能使用 `Category: DDE`。dde-shell 的 `-C DDE`
  服务会把 `DDE` 分类的 root 插件当作系统 applet 自动加载，绕过管理器生命周期
  （旧版 demo 因此出现不受管理的实例，并因缺少 `QML_XHR_ALLOW_FILE_READ` 反复刷
  XMLHttpRequest 警告）。管理器现在只按 `Category` 识别卡片，不再限制 Id 前缀。
- **安装新插件**：标题栏的“新插件”按钮打开文件选择器，支持标准插件包
  （`.tar.gz` / `.tgz` / `.tar` / `.zip`）以及已解包插件的 `metadata.json` /
  `main.qml`。校验 metadata（必填字段、`Plugin.Id`、`Url` 入口、根级 `Panel`、
  `Category` 必须为 `DesktopWidget`）通过后安装到 `~/.local/share/dde-shell/<Plugin.Id>/`，不写插件
  自启动，并立即刷新插件列表。一个压缩包里有多个标准插件目录时，会全部安装并
  记录为一个**组件包**（包名取压缩包文件名）。同 ID 插件已存在时先确认覆盖；
  覆盖后该插件正在运行的实例会用新 QML 重新拉起。没有插件时“新插件”按钮仍然显示。
  “新插件”文件选择器（以及后续提示框）关闭后，如果管理器没有重新获得焦点，
  主界面会自动隐藏。
- **卸载组件**：每个卡片右上角有“卸载”按钮。按下后删除该插件的插件包以及桌面上
  已摆放的所有实例。若该组件属于一个多组件包，会先弹出确认框，显示包名以及
  确认后还会一起删除的其它组件；确认后删除整个组件包记录、所有组件目录和所有
  相关桌面实例。没有组件包归属的插件直接卸载。只能卸载用户目录
  `~/.local/share/dde-shell/` 中的插件。
  组件包记录保存在 `~/.config/dde-plugin-manager/packages/`。系统目录中由软件包
  提供的小组件同样会被识别并列出；这类组件由软件包管理，点击“卸载”会提示
  “这个插件由软件包提供，请删除软件包。”，不会删除插件目录。
- **实例状态协议**：`~/.config/dde-plugin-manager/instances/<uuid>.json`，例如
  `{"id":"<uuid>","pluginId":"org.example.dtkwidget","x":1189,"y":216,"width":300,"height":128,"config":{}}`。
  `x`/`y` 是中心（逻辑像素），`width`/`height` 是当前外框尺寸（编辑模式
  拖动/缩放时会更新），`config` 预留给按实例配置。管理器用 QSaveFile 原子更新
  位置/尺寸并保留其他字段。
  插件 QML 在宿主模式下通过属性 `hostManaged=true`、`hostState`（当前状态对象）
  读取；兼容旧 `dde-shell -p` 启动方式时，仍可从 `Qt.application.arguments` 中
  取出 `dde-plugin-manager-instance=` 参数（file URL）用 XMLHttpRequest 读取。
  未带宿主属性且未带该参数时插件应保持隐藏且不读文件。旧方式读取需要
  `QML_XHR_ALLOW_FILE_READ=1`；宿主方式不需要。
- **旧数据迁移**：首次启动会把插件目录里的旧单实例 `placement.json` 迁移为一个实例
  状态文件，并把旧文件改名为 `placement.json.migrated`。
- **D-Bus 管理接口**：`Toggle` / `Show` / `Hide`、`SetEditMode(bool)`、
  `AddInstance(pluginId, x, y)`（x/y 为中心，逻辑像素）、
  `RemoveInstance(instanceId)`（删除状态文件，宿主自动销毁对应窗口）。

## 界面与行为

- 右侧贴边全高面板：宽 300，Top/Right/Bottom 锚定，LayerOverlay，边距 10（与剪切板一致）
- 标题栏高 56，标题 T3，右侧“新插件”和“编辑模式”按钮（36 高、圆角 8、backOpacity 200）；
  没有插件时只隐藏“编辑模式”
- 提示条 280×30（可关闭）；列表卡片 280×200，悬停 alpha 80→200
- 启动显示面板；窗口失活自动隐藏；再次启动通过 D-Bus `org.deepin.dde.PluginManager1.Show` 重新弹出
- 自启动参数 `--hidden`（仅驻留，不显示面板）
- `dde-plugin-manager --hidden --edit`：不显示面板，直接进入桌面小组件编辑模式
  （命令行入口，可供脚本使用）

## 构建

依赖（Deepin 27）：`qt6-base-dev qt6-base-private-dev qt6-declarative-dev qt6-wayland-dev
qt6-wayland-private-dev qt6-tools-dev libdtk6core-dev libdtk6gui-dev libdtk6widget-dev
libdde-shell-dev libdfm-extension-dev libgio-qt-dev extra-cmake-modules cmake pkg-config`。

```bash
# 开发构建并运行
./scripts/run-demo.sh

# 打包 deb（输出 dist/dde-widgets-manager_<ver>_<arch>.deb）
./scripts/build-deb.sh
```

## 目录结构

```
.
├── CMakeLists.txt
├── src/                  # 基于 dde-clipboard 改造的 C++ 源码
├── dbus/                 # 从 dde-clipboard 复制的 D-Bus 接口 XML 与类型
├── debian/               # deb 打包（control/rules/changelog/desktop）
├── scripts/              # run-demo.sh / build-deb.sh
├── docs/                 # 设计与 DConfig 说明
└── LICENSE (MIT)
```

## 已知限制

- 仅管理第三方桌面插件，不列出也不修改系统 applet
- 编辑模式拖动/缩放时，管理器会写实例状态的 `x`/`y`/`width`/`height`；插件 QML
  需要读取并应用这些字段，否则宿主外框与实际窗口会不同步（旧版 demo 不兼容，
  应升级）。`Plugin.Width` / `Plugin.Height` 只是新实例的初始尺寸
- 跨屏拖动暂不支持（管理器把实例限制在当前屏内）
- 插件 QML 需要支持宿主注入的 `hostManaged`/`hostState`（并可兼容
  `Qt.application.arguments` 中的旧 `dde-plugin-manager-instance=...` 参数）才显示；
  旧版 demo 不兼容，应升级
- 未包含多语言翻译（沿用源项目 tr() 占位，未生成 qm）

## License

MIT（复用的 dde-clipboard 源码文件保留其原 GPL-3.0-or-later 声明与版权头）
