# dde-plugin-manager

基于 **dde-clipboard 项目源码改造** 的 DDE 桌面插件管理器（C++/DTK Widgets）。
前端完全复用剪切板的 MainWindow / ListView / ItemDelegate / ItemWidget / TipsWidget /
IconButton 源码与交互，只把卡片内容换成**桌面插件条目**与启用开关；**不管理 dde-shell 系统 applet**。

## 与 dde-clipboard 的关系（源码复用清单）

从 `https://gitee.com/deepin-community/dde-clipboard` 复制并改造：

| 文件 | 复用方式 |
|---|---|
| `src/mainwindow.cpp/.h` | 原样复用：右侧全高毛玻璃面板、标题栏、提示条、列表、D-Bus Toggle/Show/Hide、失活隐藏、DRegionMonitor 点窗外隐藏、层壳定位；仅改标题/按钮文案、按钮行为（刷新）、模型类型 |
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
- **拖拽放置**：按住卡片拖出面板，松开鼠标时在落点位置放置该小组件——管理器把落点
  写入插件目录的 `placement.json`，并重启该小组件的 `dde-shell -p <id>` 进程，
  小组件 QML 读取 `placement.json` 后用 `DLayerShellWindow` 定位到桌面落点
- **编辑模式（对标 KDE Plasma 桌面编辑模式）**：点击标题栏“编辑模式”后管理器隐藏，
  在所有屏幕显示一层全屏桌面编辑层（`LayerButtom`，高于桌面图标/小组件、低于普通
  应用窗口）；每个已放置的小组件显示外框，顶部出现“拖动桌面小组件调整位置”工具条。
  直接按住小组件拖动：管理器接管输入并实时把新位置写入该插件的 `placement.json`，
  小组件只负责读取并应用位置，**不重启小组件、也不在小组件里写任何编辑/拖动代码**。
  点击“完成”或按 Esc 退出并回到管理器面板。
  命中检测与编辑框大小取自插件 `metadata.json` 的 `Plugin.Width` / `Plugin.Height`
  （缺省 300×128）。
- **生命周期**：管理器启动时（登录自启动 `--hidden`）会按插件目录是否存在
  `placement.json` 自动拉起已放置的小组件，并带上 `QML_XHR_ALLOW_FILE_READ=1`；
  未放置的插件不启动。因此 `dde-desktop-widget-demo` 的安装脚本在检测到本管理器后
  不再写插件自启动，避免登录后出现两个小组件实例。
- **位置协议**：`placement.json` 为 `{"x": <中心x>, "y": <中心y>}`（逻辑像素），
  其余字段管理器会原样保留；本管理器不再使用 `editMode` 字段，
  旧版本写入的该字段会在首次拖动时被清理。插件需设置
  `QML_XHR_ALLOW_FILE_READ=1` 才能用 QML 的 XMLHttpRequest 读取该文件
  （安装脚本的自启动条目和 `scripts/run-demo.sh` 已带上）。

## 界面与行为

- 右侧贴边全高面板：宽 300，Top/Right/Bottom 锚定，LayerOverlay，边距 10（与剪切板一致）
- 标题栏高 56，标题 T3，右侧“刷新”按钮（36 高、圆角 8、backOpacity 200）
- 提示条 280×30（可关闭）；列表卡片 280×200，悬停 alpha 80→200
- 启动显示面板；窗口失活自动隐藏；再次启动通过 D-Bus `org.deepin.dde.PluginManager1.Show` 重新弹出
- 自启动参数 `--hidden`（仅驻留，不显示面板）

## 构建

依赖（Deepin 27）：`qt6-base-dev qt6-base-private-dev qt6-declarative-dev qt6-wayland-dev
qt6-wayland-private-dev qt6-tools-dev libdtk6core-dev libdtk6gui-dev libdtk6widget-dev
libdde-shell-dev libgio-qt-dev extra-cmake-modules cmake pkg-config`。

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
- 未包含多语言翻译（沿用源项目 tr() 占位，未生成 qm）

## License

MIT（复用的 dde-clipboard 源码文件保留其原 GPL-3.0-or-later 声明与版权头）
