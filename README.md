# dde-plugin-manager

基于 **dde-clipboard 项目源码改造** 的 DDE 桌面插件管理器（C++/DTK Widgets）。
前端完全复用剪切板的 MainWindow / ListView / ItemDelegate / ItemWidget / TipsWidget /
IconButton 源码与交互，只把卡片内容换成**桌面插件条目**与启用开关；**不管理 dde-shell 系统 applet**。

## 与 dde-clipboard 的关系（源码复用清单）

从 `https://gitee.com/deepin-community/dde-clipboard` 复制并改造：

| 文件 | 复用方式 |
|---|---|
| `src/mainwindow.cpp/.h` | 原样复用：右侧全高毛玻璃面板、标题栏、提示条、列表、D-Bus Toggle/Show/Hide、失活隐藏、DRegionMonitor 点窗外隐藏、层壳定位；仅改标题/按钮文案、按钮行为（新插件安装）、模型类型 |
| `src/listview.cpp/.h` | 复用：滚动/键盘切换/显示动画；去掉剪贴板拖拽 MIME 逻辑 |
| `src/itemdelegate.cpp/.h` | 基本原样复用：`ItemWidget` 创建、尺寸 280×200+10、Tab 焦点切换 |
| `src/itemwidget.cpp/.h` | 复用其 initUI 布局与 paintEvent 绘制（圆角 8、Base alpha 80/200、标题区 alpha 80）；数据绑定改为插件信息，右侧关闭按钮改为 `DSwitchButton` |
| `src/tipswidget.cpp/.h`、`src/iconbutton.cpp/.h` | 原样复用，仅替换提示文案 |
| `src/displaymanager/*`、`dbus/*.xml`、`src/constants.h` | 原样复用（屏幕/dock 几何、层壳边距常量） |
| `src/pluginmodel.cpp/.h` | 由 `clipboardmodel` 改造：数据源从剪贴板历史替换为扫描 dde-shell 插件包目录 |
| `src/itemdata.cpp/.h` | 由 `itemdata` 改造：字段替换为插件元数据（id/version/parent/category/source/path/isRoot/enabled） |

## 管理范围（只管理桌面插件）

- 扫描 dde-shell 包目录（与 `DPluginLoaderPrivate::builtinPackagePaths` 一致）：
  `DDE_SHELL_PACKAGE_PATH`、`~/.local/share/dde-shell`、`/usr/local/share/dde-shell`、
  `/usr/share/dde-shell`、linglong 目录
- **过滤掉 `org.deepin.ds.*` / `org.deepin.dde.*` 系统 applet**，只列出第三方桌面插件
  （例如 `dde-desktop-widget-demo` 的 `org.example.dtkwidget`）
- 卡片展示的是**可放置到桌面的小组件**（读取插件 metadata 的 `Name` / `Description`），
  不是插件 ID/版本/路径等描述
- **拖拽放置 / 多实例**：按住卡片拖出面板，松开鼠标时在落点**新建一个**小组件实例；
  同一插件类型可以多次拖出，得到多个互相独立的小组件（对应 KDE 可重复添加同一个
  插件）。每个实例有独立 UUID 和状态文件
  `~/.config/dde-plugin-manager/instances/<uuid>.json`，管理器以
  `dde-shell -p <pluginId> dde-plugin-manager-instance=file:///.../<uuid>.json`
  启动该实例的进程，实例之间互不影响。
  从卡片开始拖动时右侧栏位立即收起；放下插件（或取消拖拽）后重新展开，拖放释放
  本身不会触发失焦/外部点击自动隐藏。
- **编辑模式（对标 KDE Plasma 桌面编辑模式）**：点击标题栏“编辑模式”后管理器隐藏，
  在所有屏幕显示一层全屏桌面编辑层（`LayerButtom`，高于桌面图标/小组件、低于普通
  应用窗口）；顶部出现“拖动桌面小组件调整位置”工具条。直接按住组件拖动：
  管理器接管输入并实时把新位置写入该实例的
  状态文件，小组件只负责读取并应用位置，**不重启小组件、也不在小组件里写任何
  编辑/拖动代码**。每个实例始终显示名字标签和右上角默认移除按钮（×），可直接
  删除该实例（等价于 KDE 编辑模式下移除组件）。编辑层不绘制组件外框/蓝边。
  每个实例下方还会显示“配置<组件名>”入口（下方空间不足时放到组件上方）；点击后
  打开标准设置界面，按插件目录里的 `settings.json`（DTK DSettings JSON）自动生成
  DTK 原生设置项（开关、输入框、下拉框、滑块、数值框），修改结果按实例写入状态
  文件的 `config` 对象，类型为按分组的嵌套对象。没有 `settings.json` 的组件会
  提示“这个组件没有可配置项”。插件 QML 从实例状态文件读取 `config` 即可实时
  应用设置。
  “配置<组件名>”入口自身使用与顶部“完成”工具条一致的 DBlurEffectWidget 面板底
  （同样的模糊/底色、透明度和圆角），文字按钮为 DTK 原生 DCommandLinkButton；
  该框体是独立的小顶层窗口（和“完成”工具条同样的 layer-shell 小窗口），只模糊
  自身范围，不会把全屏编辑层打开模糊；按钮本身保持原样，只更换外框；
  设置窗口直接使用 DTK 标准 `DSettingsDialog` 和标配控件工厂，标题栏、对话框
  按钮、翻译和布局均沿用 DTK，不在其内部自绘设置控件。
  点击“完成”或按 Esc 退出并回到管理器面板。
  编辑层 UI 使用 DTK 原生控件：顶部“完成”工具条是独立的顶层
  `DBlurEffectWidget` 小窗口（`BehindWindowBlend` + `AutoColor`，蒙层透明度/圆角
  与右侧管理器面板一致）——它是唯一使用毛玻璃材质的编辑元素，全屏编辑层本身
  不模糊。工具条文字是 `DLabel`，“完成”按钮使用与右侧管理器标题栏按钮同款的
  `IconButton`（backOpacity 200、控件默认圆角）；工具条/标签/按钮都不写死宽高，
  由布局、字体度量和控件 sizeHint 自适应。实例名标签是常驻 `DLabel`，
  移除按钮是常驻的默认 `DIconButton` 关闭按钮。命中检测尺寸取自插件
  `metadata.json` 的 `Plugin.Width` / `Plugin.Height`
  （缺省 300×128）。
- **桌面右键菜单**：管理器包内包含一个 dde-file-manager 扩展插件
  （`libdde-plugin-manager-dfm-extension.so`，安装到
  `/usr/lib/<arch>/dde-file-manager/plugins/extensions/`）。在桌面空白处右键
  会出现无图标的“编辑小组件”，点击后启动或显示管理器主界面。扩展由
  dde-file-manager 加载，安装/更新后需要重启桌面进程或重新登录才会出现。
- **生命周期**：管理器启动时（登录自启动 `--hidden`）扫描实例目录，为每个实例补齐
  `dde-shell -p` 进程（带该实例的状态文件参数和 `QML_XHR_ALLOW_FILE_READ=1`）；
  只会清理属于受管插件、但缺少实例参数/读取权限/对应实例文件的残留进程，不会重启
  仍有效的实例。没有实例的插件类型不会启动。插件安装脚本不再写插件自启动，
  **所有桌面插件实例只由本管理器创建/启动**。
- **插件包要求**：第三方桌面插件的 `metadata.json` 不要使用
  `Category: DDE`。dde-shell 的 `-C DDE` 服务会把该分类的 root 插件当作系统 applet
  自动加载，绕过管理器生命周期（旧版 demo 因此出现不受管理的实例，并因缺少
  `QML_XHR_ALLOW_FILE_READ` 反复刷 XMLHttpRequest 警告）。管理器扫描插件类型不
  依赖 `Category`；demo 现使用 `DesktopWidget`。
- **安装新插件**：标题栏的“新插件”按钮打开文件选择器，支持标准插件包
  （`.tar.gz` / `.tgz` / `.tar` / `.zip`）以及已解包插件的 `metadata.json` /
  `main.qml`。校验 metadata（必填字段、`Plugin.Id`、`Url` 入口、根级 `Panel`、
  非 `DDE` 分类）通过后安装到 `~/.local/share/dde-shell/<Plugin.Id>/`，不写插件
  自启动，并立即刷新插件列表。一个压缩包里有多个标准插件目录时，会全部安装并
  记录为一个**组件包**（包名取压缩包文件名）。同 ID 插件已存在时先确认覆盖；
  覆盖后该插件正在运行的实例会用新 QML 重新拉起。没有插件时“新插件”按钮仍然显示。
  “新插件”文件选择器（以及后续提示框）关闭后，如果管理器没有重新获得焦点，
  主界面会自动隐藏。
- **卸载组件**：每个卡片左上角有“卸载”按钮。按下后删除该插件的插件包以及桌面上
  已摆放的所有实例。若该组件属于一个多组件包，会先弹出确认框，显示包名以及
  确认后还会一起删除的其它组件；确认后删除整个组件包记录、所有组件目录和所有
  相关桌面实例。没有组件包归属的插件直接卸载。只能卸载用户目录
  `~/.local/share/dde-shell/` 中的插件，系统目录中的第三方插件会提示无法卸载。
  组件包记录保存在 `~/.config/dde-plugin-manager/packages/`。
- **实例状态协议**：`~/.config/dde-plugin-manager/instances/<uuid>.json`，例如
  `{"id":"<uuid>","pluginId":"org.example.dtkwidget","x":1189,"y":216,"width":300,"height":128,"config":{}}`。
  `x`/`y` 是中心（逻辑像素），`width`/`height` 是管理器做命中检测用的尺寸，
  `config` 预留给按实例配置。管理器用 QSaveFile 原子更新 x/y 并保留其他字段。
  插件 QML 从 `Qt.application.arguments` 中取出 `dde-plugin-manager-instance=` 参数
  （file URL）用 XMLHttpRequest 读取，每 30 ms 应用一次；未带该参数时插件应保持
  隐藏且不读文件（demo 已这样实现），避免被其他入口加载成不受管理的窗口。读取需要
  `QML_XHR_ALLOW_FILE_READ=1`，管理器启动插件时会设置。
- **旧数据迁移**：首次启动会把插件目录里的旧单实例 `placement.json` 迁移为一个实例
  状态文件，并把旧文件改名为 `placement.json.migrated`。
- **D-Bus 管理接口**：`Toggle` / `Show` / `Hide`、`SetEditMode(bool)`、
  `AddInstance(pluginId, x, y)`（x/y 为中心，逻辑像素）、
  `RemoveInstance(instanceId)`（关闭对应进程并删除状态文件）。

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

# 打包 deb（输出 dist/dde-plugin-manager_<ver>_<arch>.deb）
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
- 命中尺寸取插件 metadata 的 `Plugin.Width` / `Plugin.Height`，插件 QML
  的 `width`/`height` 需要与之一致
- 跨屏拖动暂不支持（管理器把实例限制在当前屏内）
- 插件 QML 需要读取 `Qt.application.arguments` 中的
  `dde-plugin-manager-instance=...` 参数才显示；旧版 demo 不兼容，应升级
- 未包含多语言翻译（沿用源项目 tr() 占位，未生成 qm）

## License

MIT（复用的 dde-clipboard 源码文件保留其原 GPL-3.0-or-later 声明与版权头）
